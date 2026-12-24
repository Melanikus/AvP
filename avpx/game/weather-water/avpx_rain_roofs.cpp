// avpx_rain_roofs.cpp: the rule that says where AvPx's rain can fall inside a module (avpx_rain_roofs.h says what a roof map is).
//
// WHAT IT IS FOR. Rain must stop under a roof instead of falling through ceilings. For each module this file cuts the floor plan into square
// cells, drops a line straight down at each cell's middle against the level's polygons, and keeps the height of the first polygon it meets: that
// is where a drop over that cell dies. It holds no game state (the level's part is avpx_rain_roofs_level.cpp), so tests/avpx_rain_roofs_test.cpp
// can run it on hand-made worlds. Every number that comes from the level is held to what it can be before it is used.
//
// READ FIRST: RoofsMake (the rule), then AvPxRoofs_MakeAll (every module of a level under one cap on cells).

#include "alien_ways_map.h"
#include "avpx_rain_roofs.h"

#include <math.h>

// The rule's helpers, private to this file: what a polygon's facing means, whether a place is under a polygon, the polygon's height there,
// and the walk over the cells a polygon covers.
namespace
{
	// Whether a polygon is a floor: it faces up enough to stop a falling drop, by the alien ways' kind of its "up" number (-1 to 1).
	bool RoofFacesUp(AlienWaysPolygon const &p)
	{
		return AlienWays_KindOf(p.up) == kAlienWaysFloor;
	}

	// Whether a polygon is a ceiling: it faces down enough, by the alien ways' kind of its "up" number. A drop that meets one from above has
	// come in under a roof.
	bool RoofFacesDown(AlienWaysPolygon const &p)
	{
		return AlienWays_KindOf(p.up) == kAlienWaysCeiling;
	}

	// Whether (x, z), in world units, lies inside the polygon's corners seen from above (the crossing count: either winding, any corner count
	// from 3 to 8; the caller has checked the count). It divides only where the two corners of a side differ in z.
	bool RoofInsideFromAbove(AlienWaysPolygon const &p, double x, double z)
	{
		bool inside = false;

		for (int i = 0, j = p.corners - 1; i < p.corners; j = i++)
		{
			double const zi = p.z[i], zj = p.z[j], xi = p.x[i], xj = p.x[j];

			if ((zi > z) != (zj > z) && x < (xj - xi) * (z - zi) / (zj - zi) + xi)
			{
				inside = !inside;
			}
		}

		return inside;
	}

	// The polygon's height (y) straight above or below (x, z), on the plane of its first three corners that make one. Gives true and *y; false
	// when they make none, or the plane stands on its edge seen from above (it divides only when the plane is not that steep).
	bool RoofHeightAt(AlienWaysPolygon const &p, double x, double z, double *y)
	{
		double const ax = p.x[0], ay = p.y[0], az = p.z[0];

		for (int k = 2; k < p.corners; k++)
		{
			double const ux = p.x[1] - ax, uy = p.y[1] - ay, uz = p.z[1] - az;
			double const vx = p.x[k] - ax, vy = p.y[k] - ay, vz = p.z[k] - az;
			double const nx = uy * vz - uz * vy, ny = uz * vx - ux * vz, nz = ux * vy - uy * vx;
			double const length = sqrt(nx * nx + ny * ny + nz * nz);

			if (length > 0.0 && fabs(ny) > 1e-3 * length)
			{
				*y = ay - (nx * (x - ax) + nz * (z - az)) / ny;
				return true;
			}
		}

		return false;
	}

	// Calls visit(the cell's place in the map, the polygon's height over that middle) for each cell of the grid whose middle the polygon covers
	// seen from above, between the line's start and the box's bottom. The caller has checked the polygon's corner count (3 to 8). Shared by the
	// stops and the doors' faces, so both read a polygon the same way. Every cell number it gives is inside the grid.
	template <typename Visit>
	void RoofFaceCells(AlienWaysPolygon const &p, int const box[6], int start, int cell, long long cellsX, long long cellsZ, Visit visit)
	{
		int least[3] = { p.x[0], p.y[0], p.z[0] }, most[3] = { p.x[0], p.y[0], p.z[0] };

		for (int c = 1; c < p.corners; c++)
		{
			int const at[3] = { p.x[c], p.y[c], p.z[c] };

			for (int k = 0; k < 3; k++)
			{
				least[k] = at[k] < least[k] ? at[k] : least[k];
				most[k] = at[k] > most[k] ? at[k] : most[k];
			}
		}

		// only what lies over the box, between the line's start and the box's bottom
		if (most[0] < box[0] || least[0] > box[3] || most[2] < box[2] || least[2] > box[5] || most[1] < start || least[1] > box[4])
		{
			return;
		}

		// the cells whose middles its x, z can hold: from its least to its most, held inside the grid (64 bits: corners lie within 64 km)
		long long i0 = ((long long)least[0] - box[0]) / cell, i1 = ((long long)most[0] - box[0]) / cell;
		long long j0 = ((long long)least[2] - box[2]) / cell, j1 = ((long long)most[2] - box[2]) / cell;

		i0 = i0 < 0 ? 0 : i0;
		j0 = j0 < 0 ? 0 : j0;
		i1 = i1 >= cellsX ? cellsX - 1 : i1;
		j1 = j1 >= cellsZ ? cellsZ - 1 : j1;

		for (long long j = j0; j <= j1; j++)
		{
			for (long long i = i0; i <= i1; i++)
			{
				double const x = (double)box[0] + ((double)i + 0.5) * cell, z = (double)box[2] + ((double)j + 0.5) * cell;
				double y = 0.0;

				if (!RoofInsideFromAbove(p, x, z) || !RoofHeightAt(p, x, z, &y))
				{
					continue;
				}

				visit((size_t)(j * cellsX + i), y);
			}
		}
	}
}

// The rule itself: fills *out from the level's polygons for one box (x, y, z minimum then maximum; y grows downwards), with each line starting
// at start (the box's top, or its sky: see AvPxRoofs_Make below), a grid cell of the given side that grows until the cells fit
// kAvPxRoofMostCells, and, if doorFaces is given, the doors' moving faces at their shut places. fromTheSky: the first face met is where the
// drop lands, whichever way it faces (a line from above cannot start inside a closed room, so a face down met first is the outside of a
// one-sided roof); from the top, a face down met first covers the cell. A box or cell it refuses gives no map (cellsX 0).
static void RoofsMake(std::vector<AlienWaysPolygon> const &polygons, std::vector<AlienWaysPolygon> const *doorFaces, int const box[6], int start, bool fromTheSky,
	int cell, AvPxRoofMap *out)
{
	*out = AvPxRoofMap();

	// HOSTILE NUMBERS (Tao 3): every place of the box within AvPx's own bound, as its readers hold one
	for (int k = 0; k < 6; k++)
	{
		if (box[k] < -kAvPxRoofFarthest || box[k] > kAvPxRoofFarthest)
		{
			return;   // no map: past the world AvPx reads
		}
	}

	long long const width = (long long)box[3] - box[0], height = (long long)box[4] - box[1], depth = (long long)box[5] - box[2];

	if (width <= 0 || height <= 0 || depth <= 0 || cell <= 0)
	{
		return;   // no box: no map, the box rule stands
	}

	// Cells across and along, growing (each twice as wide) until the module's fit: at most 2^25 across (the bound above), so the side stays far inside an int
	long long side = cell;
	long long cellsX = (width + side - 1) / side, cellsZ = (depth + side - 1) / side;

	while (cellsX * cellsZ > kAvPxRoofMostCells)
	{
		side *= 2;
		cellsX = (width + side - 1) / side;
		cellsZ = (depth + side - 1) / side;
	}

	cell = (int)side;
	out->cell = cell;
	out->cellsX = (int)cellsX;
	out->cellsZ = (int)cellsZ;
	out->stop.assign((size_t)(cellsX * cellsZ), box[4]);   // nothing met yet: the module's bottom
	out->lands.assign((size_t)(cellsX * cellsZ), kAvPxRoofLandsBottom);
	out->doorStop.assign((size_t)(cellsX * cellsZ), 0);   // no door over any cell yet (doorSlot 0)
	out->doorSlot.assign((size_t)(cellsX * cellsZ), 0);
	std::vector<signed char> facing((size_t)(cellsX * cellsZ), 0);   // the first polygon met: +1 up, -1 down, 0 none

	for (AlienWaysPolygon const &p : polygons)
	{
		// HOSTILE NUMBERS (Tao 3): only the corners its record holds; a polygon of fewer than 3 or more than 8 is passed over, nothing past them read
		if (p.corners < 3 || p.corners > kAlienWaysMostCorners)
		{
			continue;
		}

		// a face the game never draws (a lid on a module) stops no drop, as the line of sight passes it
		if (p.invisible)
		{
			continue;
		}

		bool const up = RoofFacesUp(p), down = RoofFacesDown(p);

		if (!up && !down)
		{
			continue;   // a wall stops no falling drop
		}

		RoofFaceCells(p, box, start, cell, cellsX, cellsZ, [&](size_t k, double y)
		{
			// below the line's start (a polygon a little above it, lying on it, still counts) and no lower than the stop met so far
			if (y < (double)start - 2.0 || y > (double)out->stop[k])
			{
				return;
			}

			// held from the line's start to the box's bottom, so the cast can't overflow (y above the bottom, the stop's first value)
			int const at = (int)(y < (double)start ? (double)start : y);

			// A SLAB'S TWO FACES: at a height met already, only a face up takes the place of a face down (a drop from above lands on the top), so the list's
			// order never decides
			if (at > out->stop[k] || (at == out->stop[k] && !(up && facing[k] < 0)))
			{
				return;
			}

			out->stop[k] = at;
			facing[k] = up ? 1 : -1;
		});
	}

	// THE DOORS: a door's MOVING faces at their SHUT places (the level's part picks them: the faces whose corners differ between the door's open
	// and shut frames, see avpx_rain_doors.h). The stops above are the level with every door open (the listing lists each door as it stands
	// open). For each cell, the first moving face a line straight down meets above the cell's stop, and its door: the rain hides a drop past
	// it while that door is shut. Walls and faces the game never draws are passed, as above; a face of no door (0) or a number past the map's
	// doors is left out. A tie in height goes to the smaller door number, so the list's order never decides
	if (doorFaces)
	{
		for (AlienWaysPolygon const &p : *doorFaces)
		{
			if (p.corners < 3 || p.corners > kAlienWaysMostCorners || p.invisible || p.door <= 0 || p.door > kAlienWaysMostDoors)
			{
				continue;
			}

			if (!RoofFacesUp(p) && !RoofFacesDown(p))
			{
				continue;
			}

			RoofFaceCells(p, box, start, cell, cellsX, cellsZ, [&](size_t k, double y)
			{
				// above the cell's stop (one at or under it is never reached here) and not above the line's start
				if (y < (double)start - 2.0 || y >= (double)out->stop[k])
				{
					return;
				}

				int const at = (int)(y < (double)start ? (double)start : y);

				if (out->doorSlot[k] != 0 && (at > out->doorStop[k] || (at == out->doorStop[k] && p.door >= out->doorSlot[k])))
				{
					return;
				}

				out->doorStop[k] = at;
				out->doorSlot[k] = p.door;
			});
		}
	}

	for (size_t k = 0; k < out->stop.size(); k++)
	{
		// where it lands for this module: on nothing (its bottom), above its box's top (a roof over its column), or inside its box
		out->lands[k] = facing[k] == 0 ? kAvPxRoofLandsBottom : ((long long)out->stop[k] < (long long)box[1] - 2 ? kAvPxRoofLandsAbove : kAvPxRoofLandsInside);

		if ((fromTheSky || facing[k] >= 0) && (long long)out->stop[k] - start >= kAvPxRoofLeastFall)
		{
			out->open.push_back((int)k);
		}
	}
}

// The six-number form: each cell's line starts at the box's top. Takes the level's polygons, the box (x, y, z minimum then maximum), the cell's
// side and gives *out (no map for a box or cell it refuses).
void AvPxRoofs_Make(std::vector<AlienWaysPolygon> const &polygons, int const box[6], int cell, AvPxRoofMap *out)
{
	RoofsMake(polygons, nullptr, box, box[1], false, cell, out);
}

// The from-the-sky form: each cell's line starts at skyY (y grows down), held to at most kAvPxRoofMostSky above the box's top and never
// below it. The faces above the top count, so a real ceiling over the box covers it.
void AvPxRoofs_Make(std::vector<AlienWaysPolygon> const &polygons, int const box[6], int skyY, int cell, AvPxRoofMap *out)
{
	AvPxRoofs_Make(polygons, nullptr, box, skyY, cell, out);
}

// The form with the doors: the same from the sky, and each cell's doorStop and doorSlot from doorFaces (the doors' moving faces at their shut
// places, each with its door's number); with no list (nullptr) every cell has no door. A box top past kAvPxRoofFarthest makes no map; skyY is held between kAvPxRoofMostSky above the top and the top.
void AvPxRoofs_Make(std::vector<AlienWaysPolygon> const &polygons, std::vector<AlienWaysPolygon> const *doorFaces, int const box[6], int skyY, int cell,
	AvPxRoofMap *out)
{
	// HOSTILE NUMBERS (Tao 3): a top past AvPx's bound makes no map (RoofsMake refuses it too); the start is worked out in 64 bits and held between
	// kAvPxRoofMostSky above the top and the top itself, so whatever skyY is given, it stays a number an int holds
	if (box[1] < -kAvPxRoofFarthest || box[1] > kAvPxRoofFarthest)
	{
		*out = AvPxRoofMap();
		return;
	}

	long long const top = box[1];
	long long start = skyY;

	start = start > top ? top : start;
	start = start < top - kAvPxRoofMostSky ? top - kAvPxRoofMostSky : start;
	RoofsMake(polygons, doorFaces, box, (int)start, true, cell, out);
}

// Every module's map, in the boxes' order (each box 6 numbers, or 7 with its sky y last), under one cap on all the cells made: a module whose
// cells would pass mostCellsAll gets no map (it rains in its whole box) and the ones after it are still made if they fit. kept, if given, says
// which got one.
void AvPxRoofs_MakeAll(std::vector<AlienWaysPolygon> const &polygons, std::vector<std::vector<int> > const &boxes, int cell, long long mostCellsAll,
	std::vector<AvPxRoofMap> *maps, std::vector<bool> *kept, std::vector<AlienWaysPolygon> const *doorFaces)
{
	maps->assign(boxes.size(), AvPxRoofMap());

	if (kept)
	{
		kept->assign(boxes.size(), false);
	}

	long long cellsAll = 0;

	for (size_t m = 0; m < boxes.size(); m++)
	{
		if (boxes[m].size() != 6 && boxes[m].size() != 7)
		{
			continue;   // no box: no map
		}

		AvPxRoofMap made;

		// 7 numbers: the 7th is the box's sky y, and its lines start there (FROM THE SKY); 6: from its top, as before
		if (boxes[m].size() == 7)
		{
			AvPxRoofs_Make(polygons, doorFaces, boxes[m].data(), boxes[m][6], cell, &made);
		}
		else
		{
			AvPxRoofs_Make(polygons, boxes[m].data(), cell, &made);
		}

		long long const cells = (long long)made.cellsX * made.cellsZ;

		// past every module's cap, this one keeps the box rule; a later, smaller one may still fit
		if (made.cellsX <= 0 || cellsAll + cells > mostCellsAll)
		{
			continue;
		}

		cellsAll += cells;
		(*maps)[m] = made;

		if (kept)
		{
			(*kept)[m] = true;
		}
	}
}

// What a map says, for the log: its cells, the open ones, the shut ones, and those open ones whose drops land above the box's bottom or above
// its top. Every cell number it reads is tested against the map's arrays first.
AvPxRoofCounts AvPxRoofs_Count(AvPxRoofMap const &map, int const box[6])
{
	AvPxRoofCounts counts;

	counts.cells = (long long)map.cellsX * map.cellsZ;
	counts.open = (long long)map.open.size();
	counts.shut = counts.cells - counts.open;

	for (int const k : map.open)
	{
		// a stop more than 1 m above the box's bottom (y grows downwards): a roof's top or a ledge, not the module's floor
		if (k >= 0 && (size_t)k < map.stop.size() && (long long)box[4] - map.stop[(size_t)k] > kAvPxRoofLeastFall)
		{
			counts.raised++;
		}

		// FROM THE SKY: one that lands above the box's top (a roof over its column)
		if (k >= 0 && (size_t)k < map.lands.size() && map.lands[(size_t)k] == kAvPxRoofLandsAbove)
		{
			counts.above++;
		}
	}

	return counts;
}

