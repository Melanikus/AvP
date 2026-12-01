// avpx_rain_world.h: WHERE ONE OF AvPx's RAIN DROPS STOPS, in the world (Frost, 2026-11-30; the owner: "I want it absolute-space"). Pure, so
// tests/avpx_rain_world_test.cpp can try it at its edges; d3d_render.cpp RainWorld_Make uses it once a level for every drop, and shaders/rain.vsh then
// moves each drop down its own column by the time alone.
//
// A drop starts at its module's top (its smallest y: y grows downwards) at x0, z0, and falls along its slant: for each unit it falls it drifts `slant`
// in x, as stock's rain drifts (5 metres a second in x against 15 to 23 down). Following that line down, it stops at the first of:
// - the stop of the roof map's cell it is over (Drake's avpx_rain_roofs.h: a roof's top, a ledge, the floor). A covered cell's stop is above the drop,
//   so one drifting in under a roof stops at the roof's edge;
// - the module's box, left in x (the drift is only ever towards +x);
// - the box's bottom.
// The line is followed in steps of half a cell (StepFor), never more than kMostSteps of them, so a hostile box as tall as the reader takes (2^25) costs
// no more than any other (Tao 3). Every sum is in 64 bits: a box is within +-2^24 (the reader's bounds).
#pragma once

#include <cmath>

#include "avpx_data_rules.h"
#include "avpx_rain_roofs.h"

namespace AvPxRainWorld
{
	int const kMostSteps = 256;   // a drop's line is followed in at most this many steps

	// A module's box, as the reader keeps it (avpx_data.h AvPxRainModule): x, y, z min and max, each within +-2^24, every side more than 0
	struct Box
	{
		long long xMin = 0, yMin = 0, zMin = 0, xMax = 0, yMax = 0, zMax = 0;
	};

	// The step down a box's height: half a cell (the roof map's, or 500 with none), but never so small that the height takes more than kMostSteps of them
	inline long long StepFor(long long height, int cell)
	{
		long long const half = cell > 1 ? cell / 2 : 500;
		long long const most = height > 0 ? height / kMostSteps + 1 : 1;

		return half > most ? half : most;
	}

	// The y a drop starting at (x0, the box's top, z0) stops at, falling along its slant (0 or more) through the roof map `roofs` (none: the box alone)
	inline long long StopOf(Box const &box, long long x0, long long z0, double slant, AvPxRoofMap const *roofs)
	{
		long long const height = box.yMax - box.yMin;
		long long const step = StepFor(height, roofs && roofs->cellsX > 0 ? roofs->cell : 0);

		slant = slant > 0.0 ? slant : 0.0;

		for (int k = 1; k <= kMostSteps + 1; k++)
		{
			long long const y = box.yMin + (long long)k * step;
			long long const reached = y < box.yMax ? y : box.yMax;
			long long const before = reached - step > box.yMin ? reached - step : box.yMin;
			long long const x = x0 + (long long)(slant * (double)(reached - box.yMin));

			if (x >= box.xMax)
			{
				return before;   // it left the box in x within this step: it stops where the step began
			}

			if (roofs && roofs->cellsX > 0 && roofs->cellsZ > 0 && roofs->cell > 0
			    && roofs->stop.size() >= (size_t)roofs->cellsX * (size_t)roofs->cellsZ)
			{
				long long i = (x - box.xMin) / roofs->cell, j = (z0 - box.zMin) / roofs->cell;

				i = i < 0 ? 0 : (i < roofs->cellsX ? i : roofs->cellsX - 1);
				j = j < 0 ? 0 : (j < roofs->cellsZ ? j : roofs->cellsZ - 1);

				long long const cellStop = roofs->stop[(size_t)j * (size_t)roofs->cellsX + (size_t)i];

				if (reached > cellStop)
				{
					// it passed its cell's stop within this step: at the stop, or, a covered cell's being above where the step began, there
					return cellStop > before ? cellStop : before;
				}
			}

			if (reached >= box.yMax)
			{
				return box.yMax;
			}
		}

		return box.yMax;   // never reached: kMostSteps steps cover the height (StepFor)
	}

	// The roof map's open cells' area inside the box, in square units: each open cell's x and z cut to the box (a box's last cells can be narrower).
	// With no roof map, the whole box is open. At most the box's own area, inside 64 bits (2^25 x 2^25)
	inline long long OpenArea(Box const &box, AvPxRoofMap const *roofs)
	{
		if (!roofs || roofs->cellsX <= 0 || roofs->cellsZ <= 0 || roofs->cell <= 0)
		{
			return (box.xMax - box.xMin) * (box.zMax - box.zMin);
		}

		long long area = 0;

		for (int const k : roofs->open)
		{
			if (k < 0 || k >= roofs->cellsX * roofs->cellsZ)
			{
				continue;
			}

			long long const x0 = box.xMin + (long long)(k % roofs->cellsX) * roofs->cell, z0 = box.zMin + (long long)(k / roofs->cellsX) * roofs->cell;
			long long const x1 = x0 + roofs->cell < box.xMax ? x0 + roofs->cell : box.xMax, z1 = z0 + roofs->cell < box.zMax ? z0 + roofs->cell : box.zMax;

			area += x1 > x0 && z1 > z0 ? (x1 - x0) * (z1 - z0) : 0;
		}

		return area;
	}

	// Every raining module's share of the level's pool, PER OPEN SKY (Vasquez's S1 on 8ef6db3a): its open area at its intensity, every share shrunk
	// alike when the level asks for more than the pool, so two rooms of one intensity rain alike under their skies whatever their roofs. None for a
	// module with no cell open to the sky. boxes, roofs (none: the whole box open) and intensities have one for each module.
	inline std::vector<int> SharesPerOpenSky(std::vector<Box> const &boxes, std::vector<AvPxRoofMap const *> const &roofs, std::vector<int> const &intensities,
	                                         int pool)
	{
		std::vector<long long> opens;
		std::vector<int> openIntensities, which;
		std::vector<int> shares(boxes.size(), 0);

		for (size_t m = 0; m < boxes.size(); m++)
		{
			long long const open = OpenArea(boxes[m], m < roofs.size() ? roofs[m] : nullptr);

			if (open > 0)
			{
				opens.push_back(open);
				openIntensities.push_back(m < intensities.size() ? intensities[m] : 0);
				which.push_back((int)m);
			}
		}

		// the readers' own sum (version 1's Colony density, at least one, every share shrunk alike past the pool), over the open areas alone
		std::vector<int> const open = AvPxRules::RainDrops(opens, openIntensities, pool);

		for (size_t i = 0; i < which.size() && i < open.size(); i++)
		{
			shares[(size_t)which[i]] = open[i];
		}

		return shares;
	}

	// A drop's place over open cell k of its module's roof map: (offsetX, offsetZ) inside the cell, 0 to cell - 1. True, with the place in *x and *z, when
	// it is inside the box; false when the cell is cut by the box's edge and the place falls past it (Vasquez's S2 on 8ef6db3a: clamped onto the edge,
	// such places made a sheet of rain on that face), or k isn't one of the map's cells: then the drop tries again.
	inline bool PointInOpenCell(Box const &box, AvPxRoofMap const &roofs, int k, int offsetX, int offsetZ, long long *x, long long *z)
	{
		if (roofs.cellsX <= 0 || roofs.cellsZ <= 0 || roofs.cell <= 0 || k < 0 || k >= roofs.cellsX * roofs.cellsZ)
		{
			return false;
		}

		long long const px = box.xMin + (long long)(k % roofs.cellsX) * roofs.cell + offsetX, pz = box.zMin + (long long)(k / roofs.cellsX) * roofs.cell + offsetZ;

		if (px < box.xMin || px >= box.xMax || pz < box.zMin || pz >= box.zMax)
		{
			return false;
		}

		*x = px;
		*z = pz;
		return true;
	}

	// RAIN FROM THE SKY (the owner, 2026-11-30: "Fall from the sky height"). A module's drops start at the level's sky (its highest module top,
	// AvPxRainSky), held to between kAvPxRoofMostSky above the module's own top and that top (Tao 3: a hostile box can't put the sky kilometres up);
	// the roof map's lines start there too. y grows downwards: the smaller, the higher
	inline long long SkyStart(long long levelSky, long long boxTop)
	{
		long long const highest = boxTop - kAvPxRoofMostSky;

		return levelSky < highest ? highest : (levelSky > boxTop ? boxTop : levelSky);
	}

	// Where a drop that lands at `land` starts: upwind by its drift (units across for each unit down, in that axis) over its fall. It lands first and
	// then starts upwind, so a long fall never drifts out of its module before it lands
	inline long long StartUpwind(long long land, double drift, long long fall)
	{
		return land - (long long)(drift * (double)fall);
	}

	// A module's rain column box: from its sky to its floor, reaching upwind (against towardX, towardZ, the drift's unit direction) by the most drift a
	// drop of it can have over the longest fall. Its rain is drawn while this box is near the camera (WithinReach), on AvP's screen list or not
	inline Box RainReach(Box const &box, long long sky, double mostDrift, double towardX, double towardZ)
	{
		double const upwind = mostDrift * (double)(box.yMax - sky);
		Box reach = box;

		reach.yMin = sky;
		reach.xMin = box.xMin - (long long)(upwind * (towardX > 0.0 ? towardX : 0.0));
		reach.xMax = box.xMax + (long long)(upwind * (towardX < 0.0 ? -towardX : 0.0));
		reach.zMin = box.zMin - (long long)(upwind * (towardZ > 0.0 ? towardZ : 0.0));
		reach.zMax = box.zMax + (long long)(upwind * (towardZ < 0.0 ? -towardZ : 0.0));
		return reach;
	}

	// Whether a camera at (x, y, z) is within `most` of a box (its edge counts): the sky over a module AvP doesn't draw still rains
	inline bool WithinReach(Box const &reach, long long x, long long y, long long z, long long most)
	{
		double const dx = (double)(x < reach.xMin ? reach.xMin - x : (x > reach.xMax ? x - reach.xMax : 0));
		double const dy = (double)(y < reach.yMin ? reach.yMin - y : (y > reach.yMax ? y - reach.yMax : 0));
		double const dz = (double)(z < reach.zMin ? reach.zMin - z : (z > reach.zMax ? z - reach.zMax : 0));

		return dx * dx + dy * dy + dz * dz <= (double)most * (double)most;
	}

	// THE OTHER ROOMS (Vasquez's Q2): off its own map a drop's path is read in the other raining rooms' maps, so another room's roof or ledge on its way
	// ends it. RoomGrid finds the rooms over an x, z at once: the level's raining boxes cut into at most kRoomGridMost x kRoomGridMost cells (Tao 3:
	// however wide the boxes, at most 4096 cells, each listing the rooms whose box reaches it)
	int const kRoomGridMost = 64;

	// THE COST'S BOUND (Tao 3; Vasquez's MUST and SHOULD on 75801a12): the room reads one whole make may take, 67.1 million: the overlap rule's
	// (PointOwner, FirstBoxHolding) and the drops' walks off their own maps (Others) together. ColonyStormAll, the densest stock level, took 11.4
	// million under the rule of 2bee7795, two thirds of the 16.7 million first set here, so it was raised fourfold
	long long const kMostRoomReads = 1LL << 26;

	struct RoomGrid
	{
		long long x0 = 0, z0 = 0, cell = 1;
		int nx = 0, nz = 0;
		std::vector<std::vector<int> > rooms;

		void Build(std::vector<Box> const &boxes)
		{
			rooms.clear();
			nx = nz = 0;

			if (boxes.empty())
			{
				return;
			}

			long long xMin = boxes[0].xMin, xMax = boxes[0].xMax, zMin = boxes[0].zMin, zMax = boxes[0].zMax;

			for (Box const &b : boxes)
			{
				xMin = b.xMin < xMin ? b.xMin : xMin;
				xMax = b.xMax > xMax ? b.xMax : xMax;
				zMin = b.zMin < zMin ? b.zMin : zMin;
				zMax = b.zMax > zMax ? b.zMax : zMax;
			}

			long long const span = xMax - xMin > zMax - zMin ? xMax - xMin : zMax - zMin;

			x0 = xMin;
			z0 = zMin;
			cell = span / kRoomGridMost + 1;   // so that at most kRoomGridMost cells cover the span
			nx = (int)((xMax - xMin) / cell + 1);
			nz = (int)((zMax - zMin) / cell + 1);
			rooms.assign((size_t)nx * (size_t)nz, std::vector<int>());

			for (int q = 0; q < (int)boxes.size(); q++)
			{
				Box const &b = boxes[(size_t)q];
				long long const i0 = (b.xMin - x0) / cell, i1 = (b.xMax - 1 - x0) / cell, j0 = (b.zMin - z0) / cell, j1 = (b.zMax - 1 - z0) / cell;

				for (long long j = j0; j <= j1 && j < nz; j++)
				{
					for (long long i = i0; i <= i1 && i < nx; i++)
					{
						rooms[(size_t)(j * nx + i)].push_back(q);
					}
				}
			}
		}

		// The rooms whose box reaches the grid cell over x, z (nullptr: none, or outside the grid)
		std::vector<int> const *At(long long x, long long z) const
		{
			if (nx <= 0 || nz <= 0 || x < x0 || z < z0)
			{
				return nullptr;
			}

			long long const i = (x - x0) / cell, j = (z - z0) / cell;

			if (i >= nx || j >= nz)
			{
				return nullptr;
			}

			std::vector<int> const &list = rooms[(size_t)(j * nx + i)];

			return list.empty() ? nullptr : &list;
		}
	};

	struct Others
	{
		std::vector<Box> const *boxes = nullptr;
		std::vector<AvPxRoofMap const *> const *maps = nullptr;
		RoomGrid const *grid = nullptr;
		int self = -1;   // the walking drop's own room, never read as an other

		// THE COST'S BOUND (Tao 3; Vasquez's MUST on 75801a12): a grid cell can list every raining room, and an off-map step looks at each one it
		// lists, so a hostile level (a thousand thin rooms over one cell, a raining room leaning into them) would cost about 131,072 drops x 8 tries x
		// 256 steps x 1,023 rooms at its load. readsLeft (when given) is the room reads left for the whole make, one taken for each room a walk
		// looks at; at 0 an off-map point is read as no room's (unread, as before the walk read the others), and pastBudget counts those points
		long long *readsLeft = nullptr;
		long long *pastBudget = nullptr;
	};

	// The first room, in the level's order, whose box holds the point (its y from 2 above the box's top, the roof map's own tolerance, to its floor);
	// -1: none. With a grid, only the rooms it lists over x, z are read: the same answer, as a box that holds x, z reaches that grid cell and each cell
	// lists its rooms in the level's order. Each room read takes one from *readsLeft when given (Tao 3, Vasquez's SHOULD on 75801a12: a cell's
	// list can hold every room); with none left, -2: not known
	inline int FirstBoxHolding(std::vector<Box> const &boxes, long long x, long long y, long long z, RoomGrid const *grid, long long *readsLeft)
	{
		std::vector<int> const *const listed = grid ? grid->At(x, z) : nullptr;
		size_t const many = grid ? (listed ? listed->size() : 0) : boxes.size();

		for (size_t n = 0; n < many; n++)
		{
			int const q = listed ? (*listed)[n] : (int)n;

			if (q < 0 || (size_t)q >= boxes.size())
			{
				continue;
			}

			if (readsLeft)
			{
				if (*readsLeft <= 0)
				{
					return -2;
				}

				--*readsLeft;
			}

			Box const &b = boxes[(size_t)q];

			if (x >= b.xMin && x < b.xMax && z >= b.zMin && z < b.zMax && y >= b.yMin - 2 && y <= b.yMax)
			{
				return q;
			}
		}

		return -1;
	}

	// THE OVERLAP RULE (Bishop, 2026-11-30; Vasquez's Q1): a landing point belongs to the FIRST room, in the level's order, whose box holds it, earlier
	// or later; a landing in no room's box stays with the room whose column it is. LandingOwner is that room. So no face is rained on by two rooms.
	// A LANDING THAT MET NOTHING (metNothing: the line reached its own box's bottom, kAvPxRoofLandsBottom) is no surface: the drop would fall on into
	// the room below, whose own line goes on to its real landing, so it is judged just below that bottom and belongs to that room (Frost's measure by
	// area, 2026-12-01: ColonyStormAll's LargeSpace, the air over the yard, ended its drops 3.9 m above the ground while the yard's rooms rained the
	// same column to it: 17,803 m2 rained twice, 1,113 on StrandedWeather). With no room below, it is judged where it is, as any landing. With the
	// bound spent (FirstBoxHolding's -2), the point is the module's own
	inline int LandingOwner(std::vector<Box> const &boxes, int module, long long x, long long y, long long z, bool metNothing = false, RoomGrid const *grid = nullptr,
	                        long long *readsLeft = nullptr)
	{
		if (metNothing)
		{
			int const below = FirstBoxHolding(boxes, x, y + 1, z, grid, readsLeft);

			if (below != -1)
			{
				return below >= 0 ? below : module;
			}
		}

		int const here = FirstBoxHolding(boxes, x, y, z, grid, readsLeft);

		return here >= 0 ? here : module;
	}

	inline bool LandingOwnedByAnother(std::vector<Box> const &boxes, int module, long long x, long long y, long long z, bool metNothing = false,
	                                  RoomGrid const *grid = nullptr, long long *readsLeft = nullptr)
	{
		return LandingOwner(boxes, module, x, y, z, metNothing, grid, readsLeft) != module;
	}

	// THE OWNER OF A POINT (Frost's measure by area on 2bee7795, 2026-12-01): the raining rooms' maps can disagree over one spot, as each reads its
	// cells at its own middles and from its own sky. One met a roof's edge there and the next only its floor beside it, and judged each by its own map,
	// both rained there (1,123 m2 on ColonyStormAll, 58 on StrandedWeather). So over a point, rain lands on the HIGHEST face any raining room's map
	// meets there (*landing), or, where none meets anything, at the deepest of their bottoms; and that landing belongs to LandingOwner's room (a face
	// in no room's box: the first room whose map met it). One owner and one landing for every point, whichever room asks. -1: no raining room's map
	// holds the point; -2: the bound spent (Tao 3: each room the grid lists over the point is one read), so not known. *landing is written only for an
	// owner
	inline int PointOwner(Others const &o, long long x, long long z, long long *landing)
	{
		if (!o.boxes || !o.maps)
		{
			return -1;
		}

		std::vector<int> const *const listed = o.grid ? o.grid->At(x, z) : nullptr;
		size_t const many = o.grid ? (listed ? listed->size() : 0) : o.boxes->size();
		long long highest = 0, deepest = 0;
		int highRoom = -1, deepRoom = -1;

		for (size_t n = 0; n < many; n++)
		{
			int const q = listed ? (*listed)[n] : (int)n;

			if (q < 0 || (size_t)q >= o.boxes->size() || (size_t)q >= o.maps->size())
			{
				continue;
			}

			if (o.readsLeft)
			{
				if (*o.readsLeft <= 0)
				{
					return -2;
				}

				--*o.readsLeft;
			}

			Box const &b = (*o.boxes)[(size_t)q];
			AvPxRoofMap const *const m = (*o.maps)[(size_t)q];

			if (!m || m->cell <= 0 || m->cellsX <= 0 || m->cellsZ <= 0 || x < b.xMin || x >= b.xMax || z < b.zMin || z >= b.zMax)
			{
				continue;   // a room with no map rains its whole box, and tells nothing about the faces here
			}

			long long const i = (x - b.xMin) / m->cell, j = (z - b.zMin) / m->cell;

			if (i >= m->cellsX || j >= m->cellsZ || (size_t)(j * m->cellsX + i) >= m->stop.size())
			{
				continue;
			}

			size_t const c = (size_t)(j * m->cellsX + i);
			long long const stop = m->stop[c];

			if (c < m->lands.size() && m->lands[c] == kAvPxRoofLandsBottom)
			{
				if (deepRoom < 0 || stop > deepest)
				{
					deepest = stop;   // nothing met: this room's bottom
					deepRoom = q;
				}
			}
			else if (highRoom < 0 || stop < highest)
			{
				highest = stop;   // a face met (y grows downwards: the smallest is the highest; a tie stays with the first in the level's order)
				highRoom = q;
			}
		}

		if (highRoom < 0 && deepRoom < 0)
		{
			return -1;
		}

		bool const met = highRoom >= 0;
		long long const y = met ? highest : deepest;
		int const owner = LandingOwner(*o.boxes, met ? highRoom : deepRoom, x, y, z, !met, o.grid, o.readsLeft);

		*landing = y;
		return owner;
	}

	// A CELL of a room's map is left to another room only when the owner of every point of it the rule reads is another room (PointOwner): the middle
	// of its part inside the box and that part's four corners (Vasquez on 75801a12: a cell the box cuts has its middle past the box, in the
	// neighbour's, and judged there it was given away while its drops land at home). A kept cell can still be partly another's: each of its drops is
	// judged at its own landing place (RainWorld_Make)
	inline bool CellOwnedByAnother(Others const &o, int module, AvPxRoofMap const &map, int k)
	{
		if (!o.boxes || module < 0 || (size_t)module >= o.boxes->size() || map.cell <= 0 || map.cellsX <= 0 || k < 0 || k >= map.cellsX * map.cellsZ
		    || (size_t)k >= map.stop.size())
		{
			return false;
		}

		Box const &box = (*o.boxes)[(size_t)module];
		long long const x0 = box.xMin + (long long)(k % map.cellsX) * map.cell, z0 = box.zMin + (long long)(k / map.cellsX) * map.cell;
		long long const x1 = x0 + map.cell < box.xMax ? x0 + map.cell : box.xMax, z1 = z0 + map.cell < box.zMax ? z0 + map.cell : box.zMax;

		if (x1 <= x0 || z1 <= z0)
		{
			return false;
		}

		long long const xs[5] = { (x0 + x1) / 2, x0, x1 - 1, x0, x1 - 1 }, zs[5] = { (z0 + z1) / 2, z0, z0, z1 - 1, z1 - 1 };

		for (int s = 0; s < 5; s++)
		{
			long long landing = 0;
			int const owner = PointOwner(o, xs[s], zs[s], &landing);

			if (owner < 0 || owner == module)
			{
				return false;   // a point of its own (or not known): kept
			}
		}

		return true;
	}

	// THE WALK FROM THE SKY (the owner's morph door, 2026-11-30; Dietrich's case). A drop starts at (x0, sky, z0) and falls drifting driftX, driftZ
	// for each unit down toward the landing chosen for it (its cell's stop, `stop`). Its path is followed through its own module's map, half a cell a
	// step and never more than kMostSteps steps (Tao 3): the first cell whose stop it passes ends it, at that stop, or where that step began when the
	// surface was above it (it came in from the side), as StopOf does; and the first cell with a door (doorSlot) whose shut face (doorStop) it falls
	// past, above where it ends, is its door. A map without door fields has no doors. Off its own map, `others` (when given) are read the same way:
	// the other raining rooms whose box holds that point, each on its own map, so another room's roof or ledge in its way ends it there and a shut
	// door there is its door (Vasquez's Q2). Where no room's map holds the point, or the bound in `others` is spent (Tao 3), it can't be read:
	// deepestOffMap is the lowest such y (-1: never), so the caller can count the drops whose door, if any, wasn't read
	struct PathEnd
	{
		long long stop = 0;           // where it really lands
		int doorStop = 0, doorSlot = 0;   // the door it passes, if any (doorSlot 0: none)
		long long deepestOffMap = -1;
		int steps = 0;
	};

	inline PathEnd WalkFromSky(Box const &box, AvPxRoofMap const &roofs, long long x0, long long z0, double driftX, double driftZ, long long sky, long long stop,
	                           Others const *others = nullptr)
	{
		PathEnd end;
		long long const cells = (long long)roofs.cellsX * roofs.cellsZ;

		end.stop = stop;

		if (roofs.cellsX <= 0 || roofs.cellsZ <= 0 || roofs.cell <= 0 || (long long)roofs.stop.size() < cells || stop <= sky)
		{
			return end;
		}

		bool const doors = (long long)roofs.doorSlot.size() >= cells && (long long)roofs.doorStop.size() >= cells;
		long long const fall = stop - sky;
		long long const half = roofs.cell / 2 > 0 ? roofs.cell / 2 : 1;
		long long const step = half > fall / kMostSteps + 1 ? half : fall / kMostSteps + 1;

		for (long long y = sky + step; y < stop && end.steps < kMostSteps; y += step)
		{
			end.steps++;

			long long const x = x0 + (long long)(driftX * (double)(y - sky)), z = z0 + (long long)(driftZ * (double)(y - sky));
			long long const i = x >= box.xMin ? (x - box.xMin) / roofs.cell : -1, j = z >= box.zMin ? (z - box.zMin) / roofs.cell : -1;

			if (i < 0 || i >= roofs.cellsX || j < 0 || j >= roofs.cellsZ)
			{
				// Off its own map: the other rooms whose box holds x, z (and this y, at or above its floor), each read on its own map. Past a cell's
				// stop there, the drop has met that room's roof, ledge or floor: it ends there, as on its own map; a shut door there is its door
				std::vector<int> const *const roomsHere = others && others->grid && others->boxes && others->maps ? others->grid->At(x, z) : nullptr;
				bool met = false, read = false, spent = false;

				for (size_t n = 0; roomsHere && n < roomsHere->size() && !met; n++)
				{
					int const q = (*roomsHere)[n];

					if (q == others->self || q < 0 || (size_t)q >= others->boxes->size() || (size_t)q >= others->maps->size())
					{
						continue;
					}

					// THE COST'S BOUND: one read from the make's bound for each room looked at; with none left, the rest of this point is unread
					if (others->readsLeft)
					{
						if (*others->readsLeft <= 0)
						{
							spent = true;
							break;
						}

						--*others->readsLeft;
					}

					Box const &b = (*others->boxes)[(size_t)q];
					AvPxRoofMap const *const m = (*others->maps)[(size_t)q];

					if (!m || m->cellsX <= 0 || m->cellsZ <= 0 || m->cell <= 0 || (long long)m->stop.size() < (long long)m->cellsX * m->cellsZ
					    || x < b.xMin || x >= b.xMax || z < b.zMin || z >= b.zMax || y > b.yMax)
					{
						continue;
					}

					size_t const c = (size_t)((z - b.zMin) / m->cell) * (size_t)m->cellsX + (size_t)((x - b.xMin) / m->cell);

					read = true;

					bool const theirDoors = (long long)m->doorSlot.size() >= (long long)m->cellsX * m->cellsZ && (long long)m->doorStop.size() >= (long long)m->cellsX * m->cellsZ;

					if (theirDoors && end.doorSlot == 0 && m->doorSlot[c] != 0 && y >= m->doorStop[c])
					{
						end.doorSlot = m->doorSlot[c];
						end.doorStop = m->doorStop[c];
					}

					if (y >= m->stop[c])
					{
						end.stop = m->stop[c] > y - step ? m->stop[c] : y - step;
						met = true;
					}
				}

				if (spent && others->pastBudget)
				{
					++*others->pastBudget;
				}

				if (!read)
				{
					end.deepestOffMap = y;   // no room's map holds this point, or the bound was spent: a door here isn't read
				}

				if (met)
				{
					break;
				}

				continue;
			}

			size_t const c = (size_t)j * (size_t)roofs.cellsX + (size_t)i;

			if (doors && end.doorSlot == 0 && roofs.doorSlot[c] != 0 && y >= roofs.doorStop[c])
			{
				end.doorSlot = roofs.doorSlot[c];
				end.doorStop = roofs.doorStop[c];
			}

			if (y >= roofs.stop[c])
			{
				end.stop = roofs.stop[c] > y - step ? roofs.stop[c] : y - step;
				break;
			}
		}

		if (end.doorSlot != 0 && end.doorStop >= end.stop)
		{
			end.doorSlot = 0;   // a door only above where it ends
			end.doorStop = 0;
		}

		return end;
	}

	// THE LEVEL'S SEED (the owner, 2026-11-30: rain he "could Sync with a seed and the proper algorithm across multiplayer"). The drops' own random
	// numbers, never the game's FastRandom (it starts from the clock, so no two runs or machines match): splitmix64, one stream for each module, seeded
	// from the FNV-1a hash of the level's rain data (every module's index, box and intensity, the same on every machine with the same level) and the
	// module's index. Both are the published algorithms, so a stranger can check them against their references (avpx_rain_world_test)
	struct SeedStream
	{
		unsigned long long state = 0;

		unsigned long long Next()
		{
			unsigned long long z = (state += 0x9E3779B97F4A7C15ULL);

			z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
			z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
			return z ^ (z >> 31);
		}

		int Int()   // 0 to 2^31 - 1, as FastRandom's
		{
			return (int)(Next() >> 33);
		}
	};

	// FNV-1a 64 over some bytes, from h (its offset basis is 0xCBF29CE484222325)
	inline unsigned long long RainFnv64(unsigned long long h, void const *data, size_t bytes)
	{
		unsigned char const *const p = (unsigned char const *)data;

		for (size_t i = 0; i < bytes; i++)
		{
			h ^= p[i];
			h *= 0x100000001B3ULL;
		}

		return h;
	}

	// WIND PER ROOM (the owner, 2026-11-30: "Wind is same as rain, apply to all option but have a module setup", "30º max"). A drop's drift for each unit
	// it falls, in x and z. Versions 1 and 2 (windLean -1): stock's, toward +x, its own slant ((5000 + 0..255) / its speed) exactly. Version 3: its
	// module's lean toward its direction (degrees 0-359 from +z toward +x), stock's spread kept as a factor on the lean (its slant over the mean slant,
	// kStockMeanSlant: 0.80 to 1.30), held at kRainMostLean
	double const kStockMeanSlant = 0.2685;

	inline void Drift(int windDirection, int windLean, double stockSlant, double *driftX, double *driftZ)
	{
		if (windLean < 0)
		{
			*driftX = stockSlant;
			*driftZ = 0.0;
			return;
		}

		double const lean = (double)windLean * stockSlant / kStockMeanSlant;
		double const held = lean < (double)AvPxRules::kRainMostLean ? lean : (double)AvPxRules::kRainMostLean;
		double const magnitude = tan(held * 3.14159265358979 / 180.0);
		double const toward = (double)windDirection * 3.14159265358979 / 180.0;

		*driftX = magnitude * sin(toward);
		*driftZ = magnitude * cos(toward);
	}
}
