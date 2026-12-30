// water_map.cpp: THE WATER'S MAP, made in one place, for the game (and, at piece 4, the editor). Written 2026-12-27 for the AvP port: these functions were
// avpx_weather_buildup.cpp's and moved here line for line (the water's sheets plan, piece 2). water_map.h says what is here and why. The map is made from the level
// as the build-up lists it, its doors shut; the snow's work reads it after (avpx_weather_buildup.cpp).
#include "water_map.h"
#include "3dc.h"
#include "module.h"
#include "logstring.h"
#include "alien_ways_level.h"
#include "alien_ways_map.h"
#include "avpx_data.h"
#include "avpx_rain_roofs.h"
#include "avpx_rain_world.h"
#include "avpx_weather_ask.h"
#include "avpx_weather_buildup.h"
#include "card_material.h"   // the card build-up's material, snow or water: the steps' numbers
#include "sky_volumes.h"   // AvPxSkyLevelPolygons: the level with its doors shut, read by the build-up as by the volumes and the cut
#include "rock_bodies.h"   // which rock-rule faces are a boulder's (the ground's) and which a cliff's (walls)
#include "module_lid.h"    // a module's lid, and which modules can have one
#include "avpx_rain_doors.h"   // AvPxRainDoors::kMost: the doors a level's weather follows
#include "flood_snow_view.h"   // kFloodSnowMostCellsAside: the most cells a side the drawing (and so the card) takes
#include "snow_card.h"   // AvPxSnowCard_On: whether the card is stepped too, so the trails send it their presses
#include "snow_cover.h"   // AvPxSnowCover_Cut: water on the card needs the cut
#include "snow_tint.h"    // AvPxSnowProbe: -rendersnowprobe=x,z, the place the water twin's log looks round when it is given, and the walls left in the air near it
#include "water_under_cover.h"   // the table of neighbours when a cell has a ground under its cover
#include "water_taps.h"          // the water sources and drains a run asked: their cells and what each is sent
#include "water_column.h"        // the column of water drawn from each source to its floor: where each stands, from what laying the taps found
#include "water_map_near.h"     // the faces near each cell, counted before any is put: a map past the most is refused whole
#include "water_floor_sheets.h"  // sheets by floors: every floor under a cell, its part and its sheet (counted at the level's start, for the log)
#include "water_floor_places.h"  // a floor has a place in every cell it lies in: the places by the square, counted beside the middle line's (for the log alone)
#include "water_field_handover.h"   // the places handed to the rule of neighbours (for the log alone)
#include "water_reach.h"         // the places water can reach over the ways between them (for the log alone)
#include "sha256_stream.h"       // the map's sum, a developer's measure (AvPxBuildUp_MapSumAsked)
#include "strategy_def.h"   // the characters that leave prints: the active strategy blocks
#include "dynblock.h"
#include "gamedef.h"        // Player
#include "inline.h"         // RotateVector: an object's shape turned as it lies
#include "platform_time.h"   // Platform_Ticks: the log's times
#include <algorithm>
#include <climits>
#include <iterator>   // std::back_inserter: a cell's own faces, the movers' left out
#include <cmath>
#include <cstdio>   // snprintf: the map's sum in hex
#include <deque>
#include <map>
#include <cstring>   // memcpy: a height's bits, the key of what was asked between two cells
#include <set>
#include <string>
#include "real_numbers.h"   // IsNaN: a number told to be a none by its bits (the game is built with /fp:fast, where no comparison is promised to catch one)

using namespace WaterMap;   // the map's own names, in its own file

namespace
{
	// THE BUILD-UP'S SETTINGS AND OUTPUTS, as this file's own: the moved lines name them as they did. MakeTheMap sets the two settings from *made at its start, makes the
	// four outputs afresh, and hands them back in *made at its end; the build-up keeps its own of the same names (avpx_weather_buildup.cpp)
	int cardMaterialKind = kAvPxCardMaterialSnow;   // which material this level's card build-up has (card_material.h): snow unless water was asked for and could be had
	bool waterMaterial = false;              // the card's material is water this level (card_material.h): snow's machinery for the card (its maps, inputs and ground pass); the processor steps neither flood nor snow for it
	double kSnowSpread = 0.02;
	std::vector<std::vector<float> > relief;                  // per module, per cell: the ground's small unevenness for the water, -50 to +50 units, fixed
	// AND WHAT A WINDOW MADE AGAIN NEEDS OF THE MAKE (RemakeWindow, 2026-12-29): each cell's first-face answer, the sky line's start and the level's lowest height
	std::vector<uint8_t> keptNothingUnder;
	std::vector<float> keptFirstFaceY;
	double keptLineStart = 0.0, keptYHigh = 0.0;
	size_t levelOwnFaces = (size_t)-1;   // how many of the polygons are the level's own (MapMade levelFaces); the rest, at the list's end, are the movers'
	std::vector<size_t> moversFirst;     // and where each mover's faces start on the list, in the list's order (MapMade moversFirst)
	// THE LEVEL'S OWN PLACES, NAMED ONCE with no mover in the level (water_floor_sheets.h AvPxSheets_Freeze says why): made with the whole map, read by every window;
	// and each mover's face's part, by its place after the level's own faces. Only on a level with movers
	AvPxSheetsFrozen floorsFrozen;
	std::vector<int> moverPartOf;
	int moverParts = 0;                  // how many parts the movers' faces have
	std::vector<int> moverFirstPart;     // and where each mover's start among them, in the list's order
}

namespace
{
	double const kSnowSpreadAtAMetre = 0.02;   // the share of a depth difference a thicker cell passes to a thinner neighbour in one step, with 1 m cells:
	                                           // the spots grow and join. Finer cells pass more, so the spots grow as fast in metres (held under 0.25: stable)

}

namespace WaterMap
{
	// A number from 0 to 1 for a whole-number place, always the same for the same place (a hash: no game state, the same on every machine)
	double Hash01(long long i, long long j)
	{
		unsigned long long h = (unsigned long long)i * 0x9E3779B97F4A7C15ULL ^ (unsigned long long)j * 0xC2B2AE3D27D4EB4FULL;
		h ^= h >> 31;
		h *= 0xBF58476D1CE4E5B9ULL;
		h ^= h >> 29;
		return (double)(h >> 11) / (double)(1ULL << 53);
	}

	// A smooth noise from 0 to 1 over the world's x, z, with bumps about size units apart (corners hashed, blended smoothly between them)
	double Smooth01(double x, double z, double size)
	{
		double const u = x / size, v = z / size;
		long long const i = (long long)std::floor(u), j = (long long)std::floor(v);
		double fu = u - (double)i, fv = v - (double)j;
		fu = fu * fu * (3.0 - 2.0 * fu);
		fv = fv * fv * (3.0 - 2.0 * fv);
		double const a = Hash01(i, j), b = Hash01(i + 1, j), c = Hash01(i, j + 1), d = Hash01(i + 1, j + 1);
		return (a + (b - a) * fu) + ((c + (d - c) * fu) - (a + (b - a) * fu)) * fv;
	}

	// The way a polygon faces (Newell's sum over its corners), made unit; zero if it has no area
	void FaceOf(AlienWaysPolygon const &p, double n[3])
	{
		n[0] = n[1] = n[2] = 0.0;

		for (int i = 0; i < p.corners; i++)
		{
			int const j = (i + 1) % p.corners;
			n[0] += (double)(p.y[i] - p.y[j]) * (double)(p.z[i] + p.z[j]);
			n[1] += (double)(p.z[i] - p.z[j]) * (double)(p.x[i] + p.x[j]);
			n[2] += (double)(p.x[i] - p.x[j]) * (double)(p.y[i] + p.y[j]);
		}

		double const length = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);

		if (length > 0.0)
		{
			n[0] /= length;
			n[1] /= length;
			n[2] /= length;
		}
	}

	// Whether the point (x, z) is inside the polygon as seen from above (its corners' x and z)
	bool InsideFromAbove(AlienWaysPolygon const &p, double x, double z)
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

	// Where a line from start along way (unit) first meets the polygon, as a distance, or -1. The polygon's plane is met, then the point is
	// tested inside it, seen along the axis the polygon faces most
	double LineMeets(AlienWaysPolygon const &p, double const start[3], double const way[3])
	{
		double n[3];
		FaceOf(p, n);
		double const across = n[0] * way[0] + n[1] * way[1] + n[2] * way[2];

		if (std::fabs(across) < 1e-6)
		{
			return -1.0;
		}

		double const t = (n[0] * (p.x[0] - start[0]) + n[1] * (p.y[0] - start[1]) + n[2] * (p.z[0] - start[2])) / across;

		if (t < 0.0)
		{
			return -1.0;
		}

		double const hit[3] = { start[0] + way[0] * t, start[1] + way[1] * t, start[2] + way[2] * t };
		int const drop = std::fabs(n[0]) >= std::fabs(n[1]) && std::fabs(n[0]) >= std::fabs(n[2]) ? 0 : (std::fabs(n[1]) >= std::fabs(n[2]) ? 1 : 2);
		int const a = drop == 0 ? 1 : 0, b = drop == 2 ? 1 : 2;
		bool inside = false;

		for (int i = 0, j = p.corners - 1; i < p.corners; j = i++)
		{
			double const ci[3] = { (double)p.x[i], (double)p.y[i], (double)p.z[i] };
			double const cj[3] = { (double)p.x[j], (double)p.y[j], (double)p.z[j] };

			if ((ci[b] > hit[b]) != (cj[b] > hit[b]) && hit[a] < (cj[a] - ci[a]) * (hit[b] - ci[b]) / (cj[b] - ci[b]) + ci[a])
			{
				inside = !inside;
			}
		}

		return inside ? t : -1.0;
	}

}

namespace
{
	// The cells a drawn polygon's box covers, seen from above (water_map_near.h: in 64 bits, held to the map): 0 for a polygon that is not drawn or covers none
	long long CellsNear(AlienWaysPolygon const &p, AvPxBuildUpModule const &m, long long *cx0, long long *cx1, long long *cz0, long long *cz1)
	{
		if (p.corners < 3 || p.corners > kAlienWaysMostCorners || p.invisible)
		{
			return 0;
		}

		int xLow = p.x[0], xHigh = p.x[0], zLow = p.z[0], zHigh = p.z[0];

		for (int i = 1; i < p.corners; i++)
		{
			xLow = std::min(xLow, p.x[i]);
			xHigh = std::max(xHigh, p.x[i]);
			zLow = std::min(zLow, p.z[i]);
			zHigh = std::max(zHigh, p.z[i]);
		}

		return AvPxMapNear_Cells(xLow, xHigh, zLow, zHigh, m.originX, m.originZ, m.cellSize, m.cellsX, m.cellsZ, cx0, cx1, cz0, cz1);
	}

	// The polygons near each cell of one map: each polygon is put in every cell its box covers, seen from above. THE LEVEL'S FACES ARE OUTSIDE INPUT
	// (water_map_near.h): the cells all their boxes cover are COUNTED FIRST, and past the most a map holds nothing is put and false is given (*count: the count,
	// held at one past the most): the map is refused whole. Else each cell's list is made its own size, then filled
	bool Bucket(std::vector<AlienWaysPolygon> const &polygons, AvPxBuildUpModule const &m, std::vector<std::vector<int> > *buckets, long long *count)
	{
		long long cx0 = 0, cx1 = -1, cz0 = 0, cz1 = -1;

		buckets->clear();
		*count = 0;

		for (size_t k = 0; k < polygons.size() && AvPxMapNear_Fits(*count); k++)
		{
			*count = AvPxMapNear_Add(*count, CellsNear(polygons[k], m, &cx0, &cx1, &cz0, &cz1));
		}

		if (!AvPxMapNear_Fits(*count))
		{
			return false;
		}

		size_t const cells = (size_t)m.cellsX * (size_t)m.cellsZ;
		std::vector<int> perCell(cells, 0);

		for (size_t k = 0; k < polygons.size(); k++)
		{
			if (CellsNear(polygons[k], m, &cx0, &cx1, &cz0, &cz1) > 0)
			{
				for (long long cz = cz0; cz <= cz1; cz++)
				{
					for (long long cx = cx0; cx <= cx1; cx++)
					{
						perCell[(size_t)cz * (size_t)m.cellsX + (size_t)cx]++;
					}
				}
			}
		}

		buckets->assign(cells, std::vector<int>());

		for (size_t c = 0; c < cells; c++)
		{
			(*buckets)[c].reserve((size_t)perCell[c]);
		}

		for (size_t k = 0; k < polygons.size(); k++)
		{
			if (CellsNear(polygons[k], m, &cx0, &cx1, &cz0, &cz1) > 0)
			{
				for (long long cz = cz0; cz <= cz1; cz++)
				{
					for (long long cx = cx0; cx <= cx1; cx++)
					{
						(*buckets)[(size_t)cz * (size_t)m.cellsX + (size_t)cx].push_back((int)k);
					}
				}
			}
		}

		return true;
	}

}

namespace WaterMap
{
	// A CELL WHOSE LINE SLIPPED THROUGH A CRACK. The roof map drops its line at the cell's exact middle and tests each polygon with a strict crossing
	// count; where triangulated ground has an edge or a corner right under that middle, both triangles sharing it can each be missed by a rounding
	// hair, and the line falls to the box's bottom though the ground is plainly there (a checker of bare cells). This drops the line again a few
	// units off the middle and takes the first face it meets from lineStart down to the box's bottom: a floor, or the back of a one-sided roof; a face
	// up wins at the same height. Its place in polygons, with its height, its facing and fromBelow; -1 when it meets nothing there either
	// A MODULE'S LID (2026-12-22): a flat face looking down that lies on the box top of a module the level's own record makes rain, over this point. A level
	// closes some modules with one (kens-co-op's bunker modules have one each, 14 m over the roof), and from the sky it was met first: the snow went on the lid,
	// not on the roof under it. Such a face is the box's lid, not ground; the line goes on down past it. A face looking up there is a real roof's top. A module
	// that has weather only because it was put on every module has no lid: its top face is a room's ceiling (module_lid.h has the rule and says why)
	bool IsModuleLid(double x, double z, double y, bool up)
	{
		if (up)
		{
			return false;
		}

		int const makers = AvPxModuleLid_Makers(AvPxRainModulesByRecord, AvPxRainModuleCount);

		for (int r = 0; r < makers; r++)
		{
			AvPxRainModule const &rain = AvPxRainModules[r];

			if (AvPxModuleLid_OnTop(rain.xMin, rain.zMin, rain.xMax, rain.zMax, rain.yMin, x, z, y))
			{
				return true;
			}
		}

		return false;
	}

	// A FACE'S FACING AS THE MAP KEEPS IT: turned to face up (y grows down, so a facing with its y over 0 faces down and is turned), in thousandths. n is the
	// facing FaceOf gives. The map's cells and their floors' entries take it from here, and so does a mover's floor entry made again (RemakeWindow)
	static void FacingUp(double const n[3], int16_t face[3])
	{
		double const s = n[1] > 0.0 ? -1.0 : 1.0;
		face[0] = (int16_t)std::lround(s * n[0] * 1000.0);
		face[1] = (int16_t)std::lround(s * n[1] * 1000.0);
		face[2] = (int16_t)std::lround(s * n[2] * 1000.0);
	}

	int TopFaceAt(std::vector<AlienWaysPolygon> const &polygons, std::vector<int> const &nearby, double x, double z, double lineStart, double bottom,
		double *groundY, int16_t face[3], bool *fromBelow, long long *lids)
	{
		int found = -1;
		bool foundUp = false;
		double best = 0.0;

		for (int k : nearby)
		{
			AlienWaysPolygon const &p = polygons[(size_t)k];

			if (p.invisible || AlienWays_KindOf(p.up) == kAlienWaysWall || !InsideFromAbove(p, x, z))
			{
				continue;
			}

			double n[3];
			FaceOf(p, n);

			if (std::fabs(n[1]) < 1e-6)
			{
				continue;
			}

			double const y = p.y[0] - (n[0] * (x - p.x[0]) + n[2] * (z - p.z[0])) / n[1];
			bool const up = p.up > 0.0f;

			if (y < lineStart - 2.0 || y > bottom)
			{
				continue;
			}

			if (IsModuleLid(x, z, y, up))
			{
				(*lids)++;
				continue;
			}

			if (found < 0 || y < best - 0.5 || (std::fabs(y - best) <= 0.5 && up && !foundUp))
			{
				FacingUp(n, face);
				found = k;
				foundUp = up;
				best = y;
			}
		}

		if (found >= 0)
		{
			*groundY = best;
			*fromBelow = !foundUp;
		}

		return found;
	}

}

namespace
{
	// WATER UNDER COVER: FOUND AT THE LEVEL'S START, KEPT FOR THE CARD (water_under_cover.h says what it is for).
	// THE SECOND GROUND of a cell is the highest face looking up that lies under the first face the sky's line met there, with at least kUnderCoverRoom of
	// room over it up to the next face above (whichever way that one looks): the ground under a bridge's deck, a room's floor. The room is
	// what tells a floor from a beam's top under a ceiling or a shelf: those have a face close over them.
	// WITH NO SUCH FLOOR, the highest with at least kUnderCoverLeastGap over it is taken: the ground under a low beam. Water needs no head room to run under a
	// thing, and a run showed the first rule alone left it out (a beam 1.4 m over a yard, its underside under a metre up: no second ground, 162 cells like it on
	// that level). The numbers are ours; the log's counts say how a level's cover reads with them
	int const kUnderCoverRoom = 1000;          // mm
	int const kUnderCoverLeastGap = 150;       // mm: past what the exact cut takes for "the same ground" (12 cm)
	int const kUnderCoverMostFaces = 64;       // the most faces over one cell's middle that are looked through (Tao 3: a level is outside input); with more, the cell gets no second ground

	struct SecondGround
	{
		bool found;            // there is one
		double y, room;        // its height, and the room over it up to the next face above
		int polygon;           // the level's polygon it lies on (its place in the list), -1 with none
		bool lowRoom;          // taken with under kUnderCoverRoom over it, for want of a floor with more
		bool passedForRoom;    // a face looking up under the first was passed over for less than kUnderCoverLeastGap of room
		bool moreBelow;        // another floor with room lies under the one taken: left out (two grounds a cell, no more)
		bool crowded;          // more than kUnderCoverMostFaces faces over the middle: none taken
	};

	SecondGround SecondGroundAt(std::vector<AlienWaysPolygon> const &polygons, std::vector<int> const &nearby, double x, double z, double firstY)
	{
		SecondGround s = { false, 0.0, 0.0, -1, false, false, false, false };
		double heights[kUnderCoverMostFaces];
		bool ups[kUnderCoverMostFaces];
		int which[kUnderCoverMostFaces];
		int count = 0;

		// every face over this point from the first face down, as the sky's line reads them (TopFaceAt: no wall, no face the game never draws, no module's lid)
		for (int k : nearby)
		{
			AlienWaysPolygon const &p = polygons[(size_t)k];

			if (p.invisible || AlienWays_KindOf(p.up) == kAlienWaysWall || !InsideFromAbove(p, x, z))
			{
				continue;
			}

			double n[3];
			FaceOf(p, n);

			if (std::fabs(n[1]) < 1e-6)
			{
				continue;
			}

			double const y = p.y[0] - (n[0] * (x - p.x[0]) + n[2] * (z - p.z[0])) / n[1];
			bool const up = p.up > 0.0f;

			if (y < firstY - 2.0 || IsModuleLid(x, z, y, up))
			{
				continue;
			}

			if (count == kUnderCoverMostFaces)
			{
				s.crowded = true;
				return s;
			}

			heights[count] = y;
			ups[count] = up;
			which[count] = k;
			count++;
		}

		// first the highest floor with a room's height over it; with none, the highest with a real gap over it
		for (int pass = 0; pass < 2 && !s.found; pass++)
		{
			double const least = pass == 0 ? (double)kUnderCoverRoom : (double)kUnderCoverLeastGap;

			s.moreBelow = false;

			for (int i = 0; i < count; i++)
			{
				if (!ups[i] || heights[i] <= firstY + 2.0)
				{
					continue;   // a face looking down, or the first face itself (and whatever lies in its own plane)
				}

				double room = heights[i] - firstY;   // the first face is over it, whether or not it is in the list

				for (int j = 0; j < count; j++)
				{
					if (heights[j] < heights[i] - 2.0)
					{
						room = std::min(room, heights[i] - heights[j]);
					}
				}

				if (room < least)
				{
					s.passedForRoom = s.passedForRoom || room < (double)kUnderCoverLeastGap;
					continue;
				}

				if (!s.found || heights[i] < s.y - 2.0)
				{
					s.moreBelow = s.moreBelow || s.found;   // the one taken before is under this one: it becomes the one left out
					s.found = true;
					s.y = heights[i];
					s.room = room;
					s.polygon = which[i];
					s.lowRoom = pass == 1;
				}
				else if (heights[i] > s.y + 2.0)
				{
					s.moreBelow = true;
				}
			}
		}

		return s;
	}

	// WHAT STANDS BETWEEN TWO CELLS' MIDDLES, for a pair with a ground under cover (water_under_cover.h AvPxUnderCoverBetween). A level line is drawn from one
	// middle (a) to the other (b) at two heights over the HIGHER of the two grounds (top; y grows down), and the level's upright faces near the two cells are
	// asked whether they cross it (LineMeets): crossed at both heights, a WALL (a shut DOOR when it takes a door's face to close either height); crossed
	// only at the foot, something low, a KERB the water passes over; crossed only higher up, a lintel or a pipe the water passes under: clear. The heights are
	// ours: the foot at 5 cm, and 30 cm for what counts as a wall. Past the most tests of a whole level the answer is a wall (nothing passes untested), counted.
	// ONLY UPRIGHT FACES ARE ASKED (the level's own kind: AlienWays_KindOf). A steep face that is neither upright nor a floor the snow lies on (a buttress, a
	// rock's flank) stops nothing here; steepMet counts the pairs where such a face crosses the line at both heights and no wall does, so a run says how often
	int const kUnderCoverFoot = 50, kUnderCoverKerb = 300;   // mm
	long long const kUnderCoverMostWallTests = 1LL << 26;    // faces asked, for the whole level (Tao 3)

	int BetweenCells(std::vector<AlienWaysPolygon> const &polygons, std::vector<int> const &nearA, std::vector<int> const &nearB, double const a[2], double const b[2],
		double top, long long *testsLeft, long long *untested, long long *steepMet)
	{
		double const dx = b[0] - a[0], dz = b[1] - a[1];
		double const distance = std::sqrt(dx * dx + dz * dz);

		if (IsNaN(distance) || !(distance > 0.0))
		{
			return kAvPxUnderCoverClear;
		}

		double const way[3] = { dx / distance, 0.0, dz / distance };
		double const heights[2] = { top - (double)kUnderCoverFoot, top - (double)kUnderCoverKerb };
		bool wall[2] = { false, false }, door[2] = { false, false }, steep[2] = { false, false };
		std::vector<int> const *const lists[2] = { &nearA, &nearB };

		for (int which = 0; which < 2; which++)
		{
			for (int k : *lists[which])
			{
				AlienWaysPolygon const &p = polygons[(size_t)k];

				bool const upright = AlienWays_KindOf(p.up) == kAlienWaysWall;

				if (p.invisible || (!upright && std::fabs(p.up) * 1000.0f >= (float)kSteepUp))
				{
					continue;   // a face the game never draws, or a floor or a ceiling
				}

				if (*testsLeft <= 0)
				{
					(*untested)++;
					return kAvPxUnderCoverWall;
				}

				(*testsLeft)--;

				for (int h = 0; h < 2; h++)
				{
					double const start[3] = { a[0], heights[h], a[1] };
					double const met = LineMeets(p, start, way);

					if (met >= 0.0 && met <= distance)
					{
						if (!upright)
						{
							steep[h] = true;
						}
						else if (p.door != 0)
						{
							door[h] = true;
						}
						else
						{
							wall[h] = true;
						}
					}
				}
			}
		}

		if (wall[0] && wall[1])
		{
			return kAvPxUnderCoverWall;
		}

		if ((wall[0] || door[0]) && (wall[1] || door[1]))
		{
			return kAvPxUnderCoverDoor;
		}

		*steepMet += (steep[0] && steep[1]) ? 1 : 0;
		return (wall[0] || door[0]) ? kAvPxUnderCoverKerb : kAvPxUnderCoverClear;
	}

}

namespace WaterMap
{
}

namespace
{
	UnderCoverKept underCover;

}

namespace WaterMap
{
}

namespace
{
	FloorsKept floorsKept;

}

namespace WaterMap
{
	// WHAT THE WATER'S TWO SHEETS ARE AT A PLACE, in the log: the cell there, its grounds and where each one's water passes to; then the same for the cell on each
	// of its four sides, with what was found there (a wall, a shut door's face, a third floor), so that "the water does not go there" can be named from the log
	// alone; then a little map of the cells round it. From the level's start for the probe's place (-dev -rendersnowprobe=x,z) and, while playing, for the place
	// the player stands on (the console's WATERPROBE). whose: "the probe" or "the player". False, and one line saying so, when there is nothing to tell
	bool TellUnderCoverAt(UnderCoverKept const &k, AvPxBuildUpModule const &m, double atX, double atZ, char const *whose)
	{
		size_t const cells = (size_t)(m.cellsX > 0 ? m.cellsX : 0) * (size_t)(m.cellsZ > 0 ? m.cellsZ : 0);

		if (cells == 0 || m.cellSize <= 0 || m.open.size() != cells || m.groundY.size() != cells || k.has1.size() != cells || k.nothingUnder.size() != cells || k.stopped.size() != cells
			|| k.moreBelow.size() != cells || k.firstFaceY.size() != cells || k.second.size() != cells || k.roomOver.size() != cells || k.links.next.size() != cells * 8u)
		{
			LogString(std::string("AvPx under cover: nothing to tell at ") + whose + "'s place: this level's water has no table of neighbours (no water on the card, or its map was refused)");
			return false;
		}

		int const px = (int)std::floor((atX - m.originX) / m.cellSize), pz = (int)std::floor((atZ - m.originZ) / m.cellSize);

		if (IsNaN(atX) || IsNaN(atZ) || px < 0 || pz < 0 || px >= m.cellsX || pz >= m.cellsZ)
		{
			LogString(std::string("AvPx under cover: ") + whose + "'s place is off the map");
			return false;
		}

		// a place's neighbours on its four sides, as text: the sheet and the cell's x and z, or - for none
		auto sides = [&](int sheet, size_t c)
		{
			std::string text;
			char const *const names[4] = { " +x ", " -x ", " +z ", " -z " };

			for (int side = 0; side < kAvPxUnderCoverWays; side++)
			{
				int32_t const to = k.links.next[((size_t)sheet * cells + c) * 4u + (size_t)side];
				text += names[side];
				text += to == kAvPxUnderCoverNone ? std::string("-")
					: std::string((size_t)to >= cells ? "under " : "open ") + std::to_string((size_t)to % cells % (size_t)m.cellsX) + "," + std::to_string((size_t)to % cells / (size_t)m.cellsX);
			}

			return text;
		};
		// a cell's two grounds and where each one's water passes to
		auto cellSays = [&](size_t c)
		{
			return k.nothingUnder[c] ? std::string("nothing under the sky")
				: "the first face at y " + std::to_string((long long)k.firstFaceY[c]) + (m.open[c] ? ", open ground:" + sides(0, c) : ", no open ground")
					+ (k.has1[c] ? "; a second ground at y " + std::to_string((long long)k.second[c]) + " with " + std::to_string((long long)k.roomOver[c]) + " mm of room:" + sides(1, c)
						: "; no second ground")
					+ (k.moreBelow[c] ? "; another floor lies under the second (left out: no water there)" : "")
					+ ((k.stopped[c] & 1) ? "; a wall stopped a pair of this cell's" : "") + ((k.stopped[c] & 2) ? "; a shut door's face stopped a pair of this cell's" : "");
		};
		size_t const pc = (size_t)pz * (size_t)m.cellsX + (size_t)px;

		LogString(std::string("AvPx under cover at ") + whose + ", cell " + std::to_string(px) + "," + std::to_string(pz) + ": " + cellSays(pc));

		// the four cells beside it, each as fully: a pair that is not there shows as a "-" on one of these lines, beside what was found in that cell
		{
			int const stepX[4] = { 1, -1, 0, 0 }, stepZ[4] = { 0, 0, 1, -1 };
			char const *const names[4] = { "+x", "-x", "+z", "-z" };

			for (int side = 0; side < 4; side++)
			{
				int const nx = px + stepX[side], nz = pz + stepZ[side];

				LogString(std::string("AvPx under cover beside ") + whose + ", toward " + names[side] + ", cell " + std::to_string(nx) + "," + std::to_string(nz) + ": "
					+ ((nx < 0 || nz < 0 || nx >= m.cellsX || nz >= m.cellsZ) ? std::string("off the map") : cellSays((size_t)nz * (size_t)m.cellsX + (size_t)nx)));
			}
		}

		LogString(std::string("AvPx under cover: the cells round ") + whose + ", a row for each z from low to high, x from low to high (its cell in the middle). Blank: off the map. "
			"~ nothing under the sky. . open ground only. # a face that is no open ground, nothing under it. o open ground with a neighbour under cover. "
			"I a second ground with a neighbour on open ground (a way in). u a second ground with neighbours under cover only. D a second ground a shut door's face cut off. "
			"W one a wall cut off. x one with no neighbour and nothing standing by it");

		for (int z = pz - 10; z <= pz + 10; z++)
		{
			std::string row;

			for (int x = px - 10; x <= px + 10; x++)
			{
				if (x < 0 || z < 0 || x >= m.cellsX || z >= m.cellsZ)
				{
					row += ' ';
					continue;
				}

				size_t const c = (size_t)z * (size_t)m.cellsX + (size_t)x;
				bool openToUnder = false, underToOpen = false, underToUnder = false;

				for (int side = 0; side < kAvPxUnderCoverWays; side++)
				{
					int32_t const from0 = k.links.next[c * 4u + (size_t)side], from1 = k.links.next[(cells + c) * 4u + (size_t)side];
					openToUnder = openToUnder || (from0 != kAvPxUnderCoverNone && (size_t)from0 >= cells);
					underToOpen = underToOpen || (from1 != kAvPxUnderCoverNone && (size_t)from1 < cells);
					underToUnder = underToUnder || (from1 != kAvPxUnderCoverNone && (size_t)from1 >= cells);
				}

				row += k.nothingUnder[c] ? '~'
					: k.has1[c] ? (underToOpen ? 'I' : (underToUnder ? 'u' : ((k.stopped[c] & 2) ? 'D' : ((k.stopped[c] & 1) ? 'W' : 'x'))))
					: (openToUnder ? 'o' : (m.open[c] ? '.' : '#'));
			}

			LogString("AvPx under cover: z " + std::to_string(z) + " |" + row + "|");
		}

		return true;
	}

}

namespace
{
	// For the level's one map: each cell's second ground, the table of neighbours over both sheets (water_under_cover.h), kept (underCover), and what was
	// found, in the log. With the probe set (-dev -rendersnowprobe=x,z), a little map of the cells round that place too, so a bridge or a bunker can be
	// read cell by cell. firstFaceY: per cell, the height of the first face the sky's line met (any face: open ground or not); nothingUnder: 1 where it met
	// none; uneven: the water's own small unevenness of each cell's ground (the card adds it to the ground it sends)
	// The map keeps which cells have a second ground and its height (m.under, m.underY: the ground's mesh under cover is laid by them); *secondPolygon gets, per
	// cell, the level's polygon the second ground lies on (-1 for none), for the caller to list those floors
	// SHEETS BY FLOORS (water_floor_sheets.h says what and why), made at the start of every water level but the older two grounds' (-dev -rendercardtwogrounds):
	// the floors of every cell are found (all of them, not the highest alone), given their parts and their sheets, the table of neighbours is made over them,
	// and they are kept (floorsKept) for the card's lists and the drawing. The log says what a level's own floors come to (the parts, the sheets and how many
	// cells each holds, the tallest stack, what is cut and what is left out), what the kept lists hold, and how the floors' table stands against the two
	// grounds' table: of the two grounds' pairs, how many the floors' table has too. With the probe's place given (-dev -rendersnowprobe=x,z) it also says the
	// stack of floors there, each with its sheet and its four partners. has1, second, today: the second ground and the table of the two grounds, as the
	// under-cover pass made them just before
	// WHAT STANDS BETWEEN TWO PLACES SIDE BY SIDE, as TellFloors asks it along three lines (below)
	struct SideAsked
	{
		int stands = kAvPxUnderCoverClear;   // what the pair was told
		float width = 0.0f;                  // the share of its side the water has
		float widthLevel = 0.0f;             // the same share with no mover in the level: asked of the level's own faces alone where a mover's face is near, else width
		bool middleStopped = false;          // a wall or a shut door's face stands on the middles' line: a way made here is made by a line beside it
		bool lineNotAsked = false;           // one of its three lines was past its budget
		bool steep = false;                  // a steep face that is no wall crosses one of its lines at both heights, where no wall does
	};

	// THE FLOORS' MAKING, KEPT for the map made again over a window (2026-12-29; RemakeWindow): per cell, its places as TellFloors found them (its first face
	// under the sky, then the floors under it; a square that stood for a first face is named kFloorsSquare and kept beside them), and what was asked between two
	// cells side by side, by the two cells and the height the lines were asked over. A window made again takes every cell outside it from here, and asks its
	// own cells, and every side with an end in it, again. Made again with the map: always the making of the map as it stands
	int const kFloorsSquare = -2;
	struct SideAskedKey
	{
		size_t a = 0, b = 0;
		uint32_t top = 0;   // the height's bits
		bool operator<(SideAskedKey const &o) const { return a != o.a ? a < o.a : (b != o.b ? b < o.b : top < o.top); }
	};
	struct FloorsMaking
	{
		bool made = false;
		long long pastBudget = 0;   // the sides the whole making left not asked for want of tests (a window asks its own with a budget of its own: RemakeWindow says so)
		std::vector<std::vector<AvPxSheetsPlace> > placesOf;
		std::vector<AvPxSheetsFace> squareOf;
		std::vector<uint8_t> hasSquare;
		std::map<SideAskedKey, SideAsked> asked;
	};
	FloorsMaking floorsMaking;
	// WHAT THE LAST WINDOW CHANGED, kept to put back (RemakeWindow on a refusal, UndoWindow after it, when the card's lists cannot be made from it): the window's
	// cells as they were, the floors' list's length, the mover's floor entries as they were, and the floors' making it replaced. Let go by KeepWindow
	struct CellBefore
	{
		bool tookOne = false;   // the window took this cell off its floor's count (a count already at 0 is not taken from, and so not given back)
		uint8_t open = 0, nothingUnder = 0;
		int32_t groundY = 0, floor = -1;
		int16_t face[3] = { 0, 0, 0 };
		float firstFaceY = 0.0f;
	};
	struct WindowUndo
	{
		bool kept = false, makingKept = false;
		int x0 = 0, z0 = 0, x1 = -1, z1 = -1;
		std::vector<CellBefore> cells;   // the window's, row by row
		size_t floors = 0;               // AvPxBuildUpFloors' length before: the entries past it are the window's own, and go
		std::vector<std::pair<int, AvPxBuildUpFloor> > entries;   // the mover's floor entries as they were
		FloorsMaking making;
	};
	WindowUndo windowUndo;
	bool pastBudgetSaid = false;   // a window on a level whose whole making ran out of tests: said once a level (LetGo)
	// A WINDOW OF CELLS, both ends in, set by RemakeWindow for its own call of TellFloors: cells outside it are taken from floorsMaking, and nothing is said
	struct FloorsWindow
	{
		int x0 = 0, z0 = 0, x1 = -1, z1 = -1;
	};
	FloorsWindow const *floorsWindow = nullptr;

	// the floors' lines in the log, said only when the whole map is made (a window made again says nothing of its own)
	void FloorsSay(std::string const &line)
	{
		if (!floorsWindow)
		{
			LogString(line);
		}
	}

	// WHAT THE SKY'S LINE MEETS OVER ONE CELL, by the level's faces given (a cell's bucket, or a part of it): nothing, a face in no weathered module's box, or ground.
	// The face's place in polygons, its height, its facing and whether it is the back of a one-sided roof are given back
	int const kSkyMeetsNothing = 0, kSkyMeetsAnother = 1, kSkyMeetsGround = 2;

	int SkyOfACell(std::vector<AlienWaysPolygon> const &polygons, std::vector<int> const &bucket, AvPxBuildUpModule const &m, int cx, int cz, double lineStart, double yHigh, int count,
		int *met, double *ground, int16_t face[3], bool *fromBelow, long long *lidsPassed)
	{
		double const x = m.originX + (cx + 0.5) * m.cellSize + 7.3, z = m.originZ + (cz + 0.5) * m.cellSize + 3.1;

		*met = TopFaceAt(polygons, bucket, x, z, lineStart, yHigh, ground, face, fromBelow, lidsPassed);

		if (*met < 0)
		{
			return kSkyMeetsNothing;   // nothing under the sky here: outside the level's ground
		}

		// only weather where the face is inside a weathered module's box (with every module weathered, that is the whole level)
		for (int r = 0; r < count; r++)
		{
			AvPxRainModule const &rain = AvPxRainModules[r];

			if (x >= rain.xMin && x <= rain.xMax && z >= rain.zMin && z <= rain.zMax && *ground >= rain.yMin - 2.0 && *ground <= rain.yMax + 2.0)
			{
				return kSkyMeetsGround;
			}
		}

		return kSkyMeetsAnother;
	}

	struct PlacesCounts
	{
		long long crowded = 0, skyWithNoFace = 0, floorsUnder = 0, cellsWithFloors = 0;
	};

	// ONE CELL'S PLACES: its first face under the sky where it is open ground, and every floor under it. bucket: the faces near the cell; nothing, open and
	// firstFaceY: the sky's line's answer there; faces: the floor faces, each under its place in polygons, and past them the squares made for a first face that is
	// none of them. Out: the places, put after those there, and which of them are the cell's first face and the highest floor under it
	void PlacesOfACell(std::vector<AlienWaysPolygon> const &polygons, std::vector<int> const &bucket, AvPxBuildUpModule const &m, int cx, int cz, bool nothing, bool open, float firstFaceY,
		std::vector<AvPxSheetsFace> &faces, std::vector<AvPxSheetsPlace> &places, std::vector<int> &skyPlace, std::vector<int> &firstUnderPlace, PlacesCounts &counts)
	{
		size_t const c = (size_t)cz * (size_t)m.cellsX + (size_t)cx;

		if (nothing)
		{
			return;
		}

		// (the sky's line's own place in the cell, and the faces over it from the first face down: as SecondGroundAt reads them)
		double const x = m.originX + (cx + 0.5) * m.cellSize + 7.3, z = m.originZ + (cz + 0.5) * m.cellSize + 3.1, firstY = (double)firstFaceY;
		std::vector<AvPxSheetsOver> over;
		int skyFace = -1;
		bool tooMany = false;

		for (int k : bucket)
		{
			AlienWaysPolygon const &p = polygons[(size_t)k];

			if (p.invisible || AlienWays_KindOf(p.up) == kAlienWaysWall || !InsideFromAbove(p, x, z))
			{
				continue;
			}

			double n[3];
			FaceOf(p, n);

			if (std::fabs(n[1]) < 1e-6)
			{
				continue;
			}

			double const y = p.y[0] - (n[0] * (x - p.x[0]) + n[2] * (z - p.z[0])) / n[1];
			bool const up = p.up > 0.0f;

			if (y < firstY - 2.0 || IsModuleLid(x, z, y, up))
			{
				continue;
			}

			if (over.size() == (size_t)kAvPxSheetsMostFacesOverACell)
			{
				tooMany = true;
				break;
			}

			AvPxSheetsOver one;

			one.y = y;
			one.up = up;
			one.face = k;
			over.push_back(one);

			if (up && skyFace < 0 && std::fabs(y - firstY) <= 2.0 && faces[(size_t)k].corners >= 3)
			{
				skyFace = k;
			}
		}

		if (open)
		{
			// (open ground whose first face is not among the floor faces: a square of its own, the cell's, so it is a part by itself)
			if (skyFace < 0)
			{
				AvPxSheetsFace square;
				int const x0 = (int)std::lround(m.originX + cx * m.cellSize), z0 = (int)std::lround(m.originZ + cz * m.cellSize), side = (int)std::lround(m.cellSize), y0 = (int)std::lround(firstY);

				square.corners = 4;
				square.x[0] = x0;        square.z[0] = z0;
				square.x[1] = x0 + side; square.z[1] = z0;
				square.x[2] = x0 + side; square.z[2] = z0 + side;
				square.x[3] = x0;        square.z[3] = z0 + side;
				square.y[0] = square.y[1] = square.y[2] = square.y[3] = y0;
				faces.push_back(square);
				skyFace = (int)faces.size() - 1;
				counts.skyWithNoFace++;
			}

			AvPxSheetsPlace sky;

			sky.cell = (int)c;
			sky.face = skyFace;
			sky.y = firstY;
			sky.first = true;   // (the first faces keep the first sheet)
			skyPlace[c] = (int)places.size();
			places.push_back(sky);
		}

		if (tooMany)
		{
			counts.crowded++;
			return;
		}

		int floorsHere[kAvPxSheetsMost];
		int const count = AvPxSheets_FloorsOfACell(over, firstY, floorsHere, kAvPxSheetsMost);

		for (int i = 0; i < count; i++)
		{
			AvPxSheetsPlace floor;

			floor.cell = (int)c;
			floor.face = over[(size_t)floorsHere[i]].face;
			floor.y = over[(size_t)floorsHere[i]].y;

			if (i == 0)
			{
				firstUnderPlace[c] = (int)places.size();
				floor.second = true;   // (the highest floor under the cell's first face: the two-sheet way's second ground, laid first)
			}

			places.push_back(floor);
		}

		counts.floorsUnder += count;
		counts.cellsWithFloors += count > 0 ? 1 : 0;
	}

	// A PLACE'S PART WHERE THE FLOOR IS A MOVER'S, or -1 for the level's own: a mover's face has its part; a square that stands for a first face (made for a cell whose
	// first face is no floor face) is a mover's when a mover is near and the level alone has no place at its height there, and is a part by itself
	int PartOfAMoversPlace(AvPxSheetsPlace const &place, size_t polygonCount, std::vector<int> const &bucket)
	{
		if (place.face < 0 || place.cell < 0)
		{
			return -1;
		}

		size_t const face = (size_t)place.face;

		if (face >= levelOwnFaces && face < polygonCount)
		{
			return face - levelOwnFaces < moverPartOf.size() ? floorsFrozen.parts + moverPartOf[face - levelOwnFaces] : floorsFrozen.parts + moverParts + place.cell;
		}

		if (face < polygonCount || (size_t)place.cell >= floorsFrozen.ofCell.size() || std::none_of(bucket.begin(), bucket.end(), [](int k) { return k >= 0 && (size_t)k >= levelOwnFaces; }))
		{
			return -1;
		}

		std::vector<AvPxSheetsNamed> const &own = floorsFrozen.ofCell[(size_t)place.cell];

		return std::any_of(own.begin(), own.end(), [&place](AvPxSheetsNamed const &n) { return std::fabs(n.y - place.y) <= kAvPxSheetsSameHeight; }) ? -1
			: floorsFrozen.parts + moverParts + place.cell;
	}

	// THE LEVEL'S PLACES WITH NO MOVER IN IT, named once (floorsFrozen), and each mover's parts. faces: the floor faces, a slot a polygon; nothingUnder and firstFaceY:
	// the sky's line's answers with the movers where they stand, which hold in every cell with no mover near; a cell with one is asked again of the level's own
	// faces. *alone: what the sheets' maker gave, for its counts. False: none could be made
	bool FreezeTheLevel(std::vector<AlienWaysPolygon> const &polygons, std::vector<std::vector<int> > const &buckets, std::vector<uint8_t> const &nothingUnder, std::vector<float> const &firstFaceY,
		AvPxBuildUpModule const &m, std::vector<AvPxSheetsFace> const &faces, AvPxSheetsMade *alone)
	{
		size_t const cells = (size_t)m.cellsX * (size_t)m.cellsZ;
		std::vector<AvPxSheetsFace> own(faces);
		std::vector<AvPxSheetsPlace> places;
		std::vector<int> skyPlace(cells, -1), firstUnderPlace(cells, -1);
		PlacesCounts counts;

		floorsFrozen = AvPxSheetsFrozen();
		moverPartOf.clear();
		moverParts = 0;
		moverFirstPart.clear();

		if (buckets.size() != cells || nothingUnder.size() != cells || firstFaceY.size() != cells || m.open.size() != cells || faces.size() != polygons.size() || levelOwnFaces > polygons.size())
		{
			return false;
		}

		for (size_t k = levelOwnFaces; k < own.size(); k++)
		{
			own[k] = AvPxSheetsFace();
		}

		for (int cz = 0; cz < m.cellsZ; cz++)
		{
			for (int cx = 0; cx < m.cellsX; cx++)
			{
				size_t const c = (size_t)cz * (size_t)m.cellsX + (size_t)cx;
				std::vector<int> levels;

				std::copy_if(buckets[c].begin(), buckets[c].end(), std::back_inserter(levels), [](int k) { return k >= 0 && (size_t)k < levelOwnFaces; });

				if (levels.size() == buckets[c].size())
				{
					PlacesOfACell(polygons, levels, m, cx, cz, nothingUnder[c] != 0, m.open[c] != 0, firstFaceY[c], own, places, skyPlace, firstUnderPlace, counts);
					continue;
				}

				int met = -1;
				double ground = 0.0;
				int16_t face[3] = { 0, 0, 0 };
				bool fromBelow = false;
				long long lids = 0;
				int const sky = SkyOfACell(polygons, levels, m, cx, cz, keptLineStart, keptYHigh, AvPxRainModuleCount, &met, &ground, face, &fromBelow, &lids);

				PlacesOfACell(polygons, levels, m, cx, cz, sky == kSkyMeetsNothing, sky == kSkyMeetsGround, (float)ground, own, places, skyPlace, firstUnderPlace, counts);
			}
		}

		// (a level all of whose ground is its movers' has no place of its own: one sheet, empty)
		if (!AvPxSheets_Make((int)cells, own, places, kAvPxSheetsMost, alone, true, true) || !AvPxSheets_Freeze((int)cells, places, *alone, &floorsFrozen))
		{
			floorsFrozen = AvPxSheetsFrozen();
			return false;
		}

		// THE MOVERS' PARTS, each mover by itself (two leaves of a door that meet when shut are two parts always): its faces joined edge to edge, as the level's
		// are; a face that is no floor where it stands now is a part by itself, for it may be one where it goes
		moverPartOf.assign(polygons.size() - levelOwnFaces, -1);

		for (size_t i = 0; i < moversFirst.size(); i++)
		{
			size_t const first = moversFirst[i], last = i + 1u < moversFirst.size() ? moversFirst[i + 1u] : polygons.size();

			if (first < levelOwnFaces || last < first || last > polygons.size())
			{
				floorsFrozen = AvPxSheetsFrozen();
				return false;
			}

			std::vector<AvPxSheetsFace> const its(faces.begin() + (std::ptrdiff_t)first, faces.begin() + (std::ptrdiff_t)last);
			AvPxSheetsMade joined;
			bool const made = AvPxSheets_Make(1, its, std::vector<AvPxSheetsPlace>(), 1, &joined) && joined.partOfFace.size() == its.size();
			int const parts = made ? (int)joined.sheetOfPart.size() : 0;

			moverFirstPart.push_back(moverParts);

			for (size_t k = 0; k < its.size(); k++)
			{
				moverPartOf[first - levelOwnFaces + k] = moverParts + (made && joined.partOfFace[k] >= 0 ? joined.partOfFace[k] : parts + (int)k);
			}

			moverParts += parts + (int)its.size();
		}

		// (a face in no mover's run has no part: nothing is kept then, so nothing reads a half of it)
		if (std::any_of(moverPartOf.begin(), moverPartOf.end(), [](int part) { return part < 0; }))
		{
			floorsFrozen = AvPxSheetsFrozen();
			return false;
		}

		return true;
	}

	void TellFloors(std::vector<AlienWaysPolygon> const &polygons, std::vector<std::vector<int> > const &buckets, std::vector<uint8_t> const &nothingUnder,
		std::vector<float> const &firstFaceY, AvPxBuildUpModule const &m, std::vector<float> const &uneven, double limit, std::vector<uint8_t> const &has1,
		std::vector<float> const &second, AvPxUnderCoverLinks const &today)
	{
		static_assert(kAlienWaysMostCorners <= kAvPxSheetsMostCorners, "a level's face has no more corners than a floor face of the sheets holds");

		floorsKept = FloorsKept();

		// (a whole making keeps no making from before it: a map that comes to no floors leaves none for a window to take, not the last level's)
		if (!floorsWindow)
		{
			floorsMaking = FloorsMaking();
		}

		int64_t const started = Platform_Ticks();
		size_t const cells = (size_t)m.cellsX * (size_t)m.cellsZ;

		if (cells < 1 || cells > (size_t)kAvPxSheetsMostCells || has1.size() != cells || second.size() != cells || today.next.size() != cells * 8u || polygons.size() > (size_t)kAvPxSheetsMostFaces / 2u)
		{
			FloorsSay("AvPx floors: not counted (the map or the level's faces are past what the sheets are made for)");
			return;
		}

		// THE FLOOR FACES, each under its own place in the level's list (a face that is no floor keeps no corners: it joins nothing)
		std::vector<AvPxSheetsFace> faces(polygons.size());

		for (size_t k = 0; k < polygons.size(); k++)
		{
			AlienWaysPolygon const &p = polygons[k];

			if (p.invisible || AlienWays_KindOf(p.up) == kAlienWaysWall || IsNaN(p.up) || !(p.up > 0.0f) || p.corners < 3 || p.corners > kAlienWaysMostCorners)
			{
				continue;
			}

			faces[k].corners = p.corners;

			for (int i = 0; i < p.corners; i++)
			{
				faces[k].x[i] = p.x[i];
				faces[k].y[i] = p.y[i];
				faces[k].z[i] = p.z[i];
			}
		}

		// THE PLACES: each cell's first face under the sky where it is open ground, and every floor under it
		std::vector<AvPxSheetsPlace> places;
		std::vector<int> skyPlace(cells, -1), firstUnderPlace(cells, -1);
		PlacesCounts counts;
		long long hadSecond = 0, sameAsToday = 0;
		size_t const levelFaces = faces.size();   // (the level's own faces; a square made for an open cell whose first face is none of them lies past them)
		FloorsMaking making;

		making.placesOf.assign(cells, std::vector<AvPxSheetsPlace>());
		making.squareOf.assign(cells, AvPxSheetsFace());
		making.hasSquare.assign(cells, 0);

		for (int cz = 0; cz < m.cellsZ; cz++)
		{
			for (int cx = 0; cx < m.cellsX; cx++)
			{
				size_t const c = (size_t)cz * (size_t)m.cellsX + (size_t)cx;
				size_t const placesBefore = places.size();

				// A WINDOW MADE AGAIN (RemakeWindow): a cell outside it keeps its places as the making kept them, a square for its first face put back on the faces' list
				if (floorsWindow && (cx < floorsWindow->x0 || cx > floorsWindow->x1 || cz < floorsWindow->z0 || cz > floorsWindow->z1) && floorsMaking.made
					&& floorsMaking.placesOf.size() == cells)
				{
					int square = -1;

					if (floorsMaking.hasSquare[c])
					{
						faces.push_back(floorsMaking.squareOf[c]);
						square = (int)faces.size() - 1;
					}

					for (AvPxSheetsPlace place : floorsMaking.placesOf[c])
					{
						place.face = place.face == kFloorsSquare ? square : place.face;
						skyPlace[c] = place.first ? (int)places.size() : skyPlace[c];
						firstUnderPlace[c] = place.second ? (int)places.size() : firstUnderPlace[c];
						places.push_back(place);
					}
				}
				else
				{
					PlacesOfACell(polygons, buckets[c], m, cx, cz, nothingUnder[c] != 0, m.open[c] != 0, firstFaceY[c], faces, places, skyPlace, firstUnderPlace, counts);

					if (has1[c])
					{
						hadSecond++;
						sameAsToday += (firstUnderPlace[c] >= 0 && std::fabs(places[(size_t)firstUnderPlace[c]].y - (double)second[c]) <= 2.0) ? 1 : 0;
					}
				}

				// (kept for a window made again later: the cell's places, its square named as such)
				for (size_t i = placesBefore; i < places.size(); i++)
				{
					AvPxSheetsPlace place = places[i];

					if (place.face >= (int)levelFaces && (size_t)place.face < faces.size())
					{
						making.hasSquare[c] = 1;
						making.squareOf[c] = faces[(size_t)place.face];
						place.face = kFloorsSquare;
					}

					making.placesOf[c].push_back(place);
				}
			}
		}

		// THEIR SHEETS AND THEIR PARTS. A level with no mover: all of them laid together. A level with movers: the level's own places have the sheets they were given
		// with no mover in it, once, and the movers' tops take theirs after them (water_floor_sheets.h says why)
		AvPxSheetsMade made;
		std::vector<int> partOfPlace(places.size(), -1);
		bool const withMovers = levelOwnFaces < polygons.size() && !FloorsLaidTogether();
		bool sheetsMade = false;

		if (!withMovers)
		{
			sheetsMade = AvPxSheets_Make((int)cells, faces, places, kAvPxSheetsMost, &made, true, true) && made.sheets >= 1;

			for (size_t i = 0; sheetsMade && i < places.size(); i++)
			{
				partOfPlace[i] = (places[i].face >= 0 && (size_t)places[i].face < made.partOfFace.size()) ? made.partOfFace[(size_t)places[i].face] : -1;
			}
		}
		else
		{
			std::vector<AvPxSheetsFace> const slots(faces.begin(), faces.begin() + (std::ptrdiff_t)levelFaces);   // (without the squares made above)
			bool const frozen = floorsWindow ? floorsFrozen.made : FreezeTheLevel(polygons, buckets, nothingUnder, firstFaceY, m, slots, &made);
			std::vector<int> partOfMoverPlace(places.size(), -1);
			AvPxSheetsWithMovers with;

			for (size_t i = 0; frozen && i < places.size(); i++)
			{
				partOfMoverPlace[i] = (places[i].cell >= 0 && (size_t)places[i].cell < cells) ? PartOfAMoversPlace(places[i], polygons.size(), buckets[(size_t)places[i].cell]) : -1;
			}

			sheetsMade = frozen && AvPxSheets_NameWithMovers(floorsFrozen, places, partOfMoverPlace, kAvPxSheetsMost, &with);

			if (sheetsMade)
			{
				floorsFrozen.sheets = std::max(floorsFrozen.sheets, with.sheets);   // (a sheet more renames nothing: a place is sheet x cells + cell)
				made.sheets = with.sheets;
				made.sheetOfPlace = with.sheetOfPlace;
				partOfPlace = with.partOfPlace;
				FloorsSay("AvPx floors: the level's own floors keep the sheets they have with no mover in the level (" + std::to_string(floorsFrozen.parts) + " parts of its floor faces); the movers' tops take "
					+ std::to_string(with.tops) + " places after them, on " + std::to_string(with.sheets) + " sheets in all; " + std::to_string(with.topsLeftOut) + " tops in cells with all "
					+ std::to_string(kAvPxSheetsMost) + " sheets taken have none (no water lies on them), and " + std::to_string(with.notNamed) + " floors the level alone has not are on none");
			}
		}

		if (!sheetsMade)
		{
			FloorsSay("AvPx floors: no sheets were made of " + std::to_string(places.size()) + " places");
			return;
		}

		long long onSheet[kAvPxSheetsMost] = {}, onNone = 0, secondsLost = 0;

		// (the second grounds that the cap left on no sheet: laid first, none should be: a cell with ground under cover the two-sheet way gave it, and none now)
		for (size_t c = 0; c < cells; c++)
		{
			secondsLost += (firstUnderPlace[c] >= 0 && made.sheetOfPlace[(size_t)firstUnderPlace[c]] < 0) ? 1 : 0;
		}

		for (size_t i = 0; i < places.size(); i++)
		{
			int const s = made.sheetOfPlace[i];

			if (s >= 0 && s < kAvPxSheetsMost) { onSheet[s]++; } else { onNone++; }
		}

		std::string perSheet;

		for (int s = 0; s < made.sheets; s++)
		{
			perSheet += (s ? " / " : "") + std::to_string(onSheet[s]);
		}

		FloorsSay("AvPx floors: " + std::to_string(places.size()) + " floors of " + std::to_string(cells) + " cells (" + std::to_string(counts.floorsUnder) + " of them under a first face, in "
			+ std::to_string(counts.cellsWithFloors) + " cells; the two grounds' second ground is the highest of those in " + std::to_string(sameAsToday) + " of the " + std::to_string(hadSecond) + " cells that have one): "
			+ std::to_string(made.parts) + " parts (floor faces joined edge to edge; " + std::to_string(made.cuts) + " cut where a part would pass over itself) on " + std::to_string(made.sheets)
			+ " sheets (the first faces on the first, the floors under cover on the others by their parts), cells a sheet " + perSheet + "; the tallest stack " + std::to_string(made.tallestStack) + " floors; " + std::to_string(made.placesLeftOut) + " floors left out past the "
			+ std::to_string(kAvPxSheetsMost) + " sheets, " + std::to_string(made.placesRefused) + " refused, " + std::to_string(onNone) + " on no sheet in all (" + std::to_string(secondsLost)
			+ " of them a cell's highest floor under its first face, the second grounds laid first: 0 is right); " + std::to_string(counts.crowded)
			+ " cells with more faces over them than are looked through; " + std::to_string(counts.skyWithNoFace) + " open cells whose first face is no floor face (a square of the cell stands for it; squares side by side at one height join)");

		// THE PLACES BY THE SQUARE, COUNTED BESIDE THE MIDDLE LINE'S (water_floor_places.h; the field from the geometry, step A's count). Every face that looks up, cut to
		// every cell's square it reaches: the parts, the places, the most places in one cell, the cells with more than one by kind (stacked, or side by side: the new
		// cost) and the sheets the places would need, under rule (i) (the same ground: one line in space) and under rule (i) or (ii) (or one line seen from above
		// with a step of a cell at most), each with the time its cutting took. NOTHING READS THEM: the card, its table and the one surface are made as before.
		// MADE ONLY WHEN ASKED, -dev -rendercardfield (card_material.h): these counts, the field and what is made from it cost a water level's load their time for
		// lines nothing reads yet, so without the word none of it is made. The last line says the time all of it took
		if (AvPxCardField_Asked() && !floorsWindow)
		{
			int64_t const countsFrom = Platform_Ticks();
			std::vector<AvPxPlacesFace> upFaces(polygons.size());   // (a slot left with no corners is a face that is no floor: passed over)

			for (size_t k = 0; k < polygons.size(); k++)
			{
				AvPxPlacesFace &f = upFaces[k];

				f.corners = faces[k].corners;   // (the floor faces the sheets were given: the same faces, the same test)

				for (int i = 0; i < f.corners && i < kAvPxPlacesCorners; i++)
				{
					f.x[i] = (double)polygons[k].x[i];
					f.y[i] = (double)polygons[k].y[i];
					f.z[i] = (double)polygons[k].z[i];
				}
			}

			AvPxPlacesMap placesMap;

			placesMap.originX = m.originX;
			placesMap.originZ = m.originZ;
			placesMap.cell = m.cellSize;
			placesMap.cellsX = m.cellsX;
			placesMap.cellsZ = m.cellsZ;

			// (the middle line's cells with more than one floor: one over another on its one line, so all of them stacked)
			std::vector<int> floorsOfCell(cells, 0);
			long long middleMore = 0;

			for (AvPxSheetsPlace const &p : places)
			{
				if (p.cell >= 0 && (size_t)p.cell < cells && ++floorsOfCell[(size_t)p.cell] == 2)
				{
					middleMore++;
				}
			}

			// (THE LOG'S OWN BUDGET, in steps, for every count below: no loader's bound is named yet; this one keeps a level built to hurt from holding the log for long)
			long long const kAvPxFloorsLogWorkBudget = 1LL << 36;
			std::string bySquare;
			AvPxPlacesMade fromAbove;   // (rule (i) or (ii)'s, kept for the middle line's crowded cells, below)
			bool fromAboveMade = false;

			for (int rule = 0; rule < 3; rule++)   // (0: rule (i); 1: rule (i) or (ii); 2: the same within rounding, water_floor_places.h ONE LINE WITHIN ROUNDING)
			{
				AvPxPlacesMade cut;
				int64_t const from = Platform_Ticks();
				bool const made = AvPxPlaces_Make(placesMap, upFaces, buckets, rule >= 1, kAvPxFloorsLogWorkBudget, &cut, rule == 2);
				double const ms = 1000.0 * (double)(Platform_Ticks() - from) / (double)std::max<int64_t>(1, Platform_TicksPerSecond());

				bySquare += std::string(rule == 2 ? "; BY THE SQUARE, rule (i) or (ii) WITHIN ROUNDING (in space within 1.7321 mm, seen from above within 1.4143 mm): " : (rule == 1 ? "; BY THE SQUARE, rule (i) or (ii): " : "; BY THE SQUARE, rule (i): ")) + (!made ? (cut.refusedForWork ? "refused for its work: " + std::to_string(cut.work) + " steps counted before any pair (the log's budget " + std::to_string(kAvPxFloorsLogWorkBudget) + ")" : std::string("not made (the map or its lists are none)"))
					: std::to_string(cut.parts) + " parts, " + std::to_string(cut.places.size()) + " places (" + std::to_string(cut.counted) + " counted), the most in a cell " + std::to_string(cut.mostInACell)
					+ ", cells with more than one " + std::to_string(cut.cellsWithMore) + " (stacked " + std::to_string(cut.cellsStacked) + ", side by side " + std::to_string(cut.cellsSideBySide) + "), "
					+ std::to_string(cut.sheets) + " sheets (" + std::to_string(cut.cuts) + " places cut to a part's next layer, " + std::to_string(cut.sharing) + " sharing a sheet in a cell: 0 is right), "
					+ std::to_string(cut.pieces) + " pieces, faces refused " + std::to_string(cut.refusedNoNumber + cut.refusedFar + cut.refusedCorners + cut.refusedNoArea + cut.refusedOrder) + " (no number "
					+ std::to_string(cut.refusedNoNumber) + ", past the guard " + std::to_string(cut.refusedFar) + ", corners " + std::to_string(cut.refusedCorners) + ", no area " + std::to_string(cut.refusedNoArea)
					+ ", out of order " + std::to_string(cut.refusedOrder) + "), names of no face " + std::to_string(cut.nearRefused) + ", cut in " + std::to_string(ms) + " ms");

				// (the cells by how many places they hold, and the places by area: to see the level, no rule is made of them)
				if (made)
				{
					bySquare += "; the cells holding 1 / 2 / 3 / 4 / 5 to 8 / 9 to 16 / over 16 places: " + std::to_string(cut.cellsByPlaces[0]) + " / " + std::to_string(cut.cellsByPlaces[1]) + " / "
						+ std::to_string(cut.cellsByPlaces[2]) + " / " + std::to_string(cut.cellsByPlaces[3]) + " / " + std::to_string(cut.cellsByPlaces[4]) + " / " + std::to_string(cut.cellsByPlaces[5]) + " / "
						+ std::to_string(cut.cellsByPlaces[6]) + ", " + std::to_string(cut.placesInCellsOverEight) + " places in cells of more than 8; the places by area, under 1,000 mm2 / under 10,000 / under 100,000 / the rest: "
						+ std::to_string(cut.placesByArea[0]) + " / " + std::to_string(cut.placesByArea[1]) + " / " + std::to_string(cut.placesByArea[2]) + " / " + std::to_string(cut.placesByArea[3]) + ", the smallest "
						+ std::to_string(cut.smallestArea) + " mm2, the median " + std::to_string(cut.medianArea) + " mm2";
				}

				if (rule == 1 && made)
				{
					fromAbove = cut;
					fromAboveMade = true;
				}
			}

			FloorsSay("AvPx field (counted; nothing reads it yet): the places BY THE MIDDLE LINE (the floors' own): " + std::to_string(made.parts) + " parts, " + std::to_string(places.size()) + " places, the most in a cell "
				+ std::to_string(made.tallestStack) + ", cells with more than one " + std::to_string(middleMore) + " (all stacked: one line), " + std::to_string(made.sheets) + " sheets (the first faces on the first)" + bySquare
				+ "; the " + std::to_string(counts.skyWithNoFace) + " squares the middle line gives open cells whose first face is no floor face are not among the faces cut by the square");

			// THE FIELD, BY THE PLACES' MAKER (water_floor_places.h AvPxPlaces_MakeField): the places with the walls' cut, (a3) as torn, made as they will be kept, and
			// said in one line: the level's upright faces by the 1999 game's own line (neither floor nor ceiling), not invisible, a slot each as the faces are, a door's
			// moving face among them; its floor and ceiling faces, a slot each, asked over which floor a wall counts. The work is counted before any cut, held to the
			// log's own budget, and said beside the steps taken. Nothing reads what is made
			{
				std::vector<AvPxWallFace> walls(polygons.size());
				std::vector<AvPxPlacesFace> flatFaces(polygons.size());

				for (size_t k = 0; k < polygons.size(); k++)
				{
					AlienWaysPolygon const &p = polygons[k];

					if (p.invisible || IsNaN(p.up) || p.corners < 3 || p.corners > kAlienWaysMostCorners)
					{
						continue;
					}

					bool const isWall = AlienWays_KindOf(p.up) == kAlienWaysWall;

					if (isWall)
					{
						walls[k].corners = p.corners;
						walls[k].door = p.door != 0;
					}
					else
					{
						flatFaces[k].corners = p.corners;
					}

					for (int i = 0; i < p.corners; i++)
					{
						(isWall ? walls[k].x[i] : flatFaces[k].x[i]) = (double)p.x[i];
						(isWall ? walls[k].y[i] : flatFaces[k].y[i]) = (double)p.y[i];
						(isWall ? walls[k].z[i] : flatFaces[k].z[i]) = (double)p.z[i];
					}
				}

				AvPxFieldMade field;
				int64_t const from = Platform_Ticks();
				bool const fieldMade = AvPxPlaces_MakeField(placesMap, upFaces, walls, flatFaces, buckets, kAvPxFloorsLogWorkBudget, &field);
				double const ms = 1000.0 * (double)(Platform_Ticks() - from) / (double)std::max<int64_t>(1, Platform_TicksPerSecond());
				std::string const workSaid = "THE WORK counted before any cut " + std::to_string(field.work) + " steps (the log's budget " + std::to_string(kAvPxFloorsLogWorkBudget) + "), the steps taken "
					+ std::to_string(field.workDone);

				if (!fieldMade)
				{
					FloorsSay(std::string("AvPx field (counted; nothing reads it yet): THE FIELD, (a3) as torn, by the places' maker: ") + (field.refusedForWork ? "refused for its work: " + workSaid
						: std::string("not made (the map or its lists are none, or its parts could pass a 32-bit number)")));
				}
				else
				{
					std::vector<int> placesOfCell(cells, 0);
					int mostInACell = 0;
					long long cellsByPlaces[7] = {}, standing = 0, doorsOn = 0;

					for (AvPxFieldPlace const &p : field.places)
					{
						if (p.cell >= 0 && (size_t)p.cell < cells)
						{
							mostInACell = std::max(mostInACell, ++placesOfCell[(size_t)p.cell]);
						}
					}

					for (size_t c = 0; c < cells; c++)
					{
						int const n = placesOfCell[c];

						if (n > 0)   // (a cell with no place is in no count: its place in the list would be under the first)
						{
							cellsByPlaces[n <= 4 ? n - 1 : (n <= 8 ? 4 : (n <= 16 ? 5 : 6))]++;
						}
					}

					for (AvPxFieldBetween const &b : field.between)
					{
						bool door = false;

						for (AvPxFieldStands const &s : b.on)
						{
							door = door || s.door >= 0;
						}

						standing += b.on.empty() ? 0 : 1;
						doorsOn += door ? 1 : 0;
					}

					FloorsSay("AvPx field (counted; nothing reads it yet): THE FIELD, (a3) as torn, by the places' maker: " + std::to_string(field.places.size()) + " places of " + std::to_string(field.parts.size())
						+ " parts, the most in a cell " + std::to_string(mostInACell) + ", the cells holding 1 / 2 / 3 / 4 / 5 to 8 / 9 to 16 / over 16: " + std::to_string(cellsByPlaces[0]) + " / "
						+ std::to_string(cellsByPlaces[1]) + " / " + std::to_string(cellsByPlaces[2]) + " / " + std::to_string(cellsByPlaces[3]) + " / " + std::to_string(cellsByPlaces[4]) + " / "
						+ std::to_string(cellsByPlaces[5]) + " / " + std::to_string(cellsByPlaces[6]) + "; " + std::to_string(field.between.size()) + " edges between two places of a cell (with something standing on them "
						+ std::to_string(standing) + ", with a door " + std::to_string(doorsOn) + "), " + std::to_string(field.onEdges.size()) + " feet on a part's side, " + std::to_string(field.joins.size())
						+ " joins kept, " + std::to_string(field.hangingFacesCut) + " hanging faces cut, " + std::to_string(field.partsOutOfRoom) + " parts out of room (0 is right); refused: floor and flat faces "
						+ std::to_string(field.facesRefused) + ", wall faces with no foot " + std::to_string(field.wallsRefused) + ", names of no face " + std::to_string(field.nearRefused) + "; " + workSaid
						+ "; made in " + std::to_string(ms) + " ms");

					// THE FIELD HANDED TO THE RULE OF NEIGHBOURS, AND WHAT WATER CAN REACH OVER ITS WAYS (water_field_handover.h, water_pairs.h, water_reach.h), said
					// in one line beside the field's. The seeds are the places open to the sky, where the rain falls (the sources and the doors' faces are not
					// asked yet: a place they alone would wet is counted as not reached). Each held to the log's budget. Nothing reads what is made
					AvPxHanded handed;
					AvPxPairsMade ways;
					AvPxReachMade reached;
					std::vector<int32_t> seeds;
					int64_t const handFrom = Platform_Ticks();
					bool const handedMade = AvPxHandover_Make(placesMap, field, flatFaces, buckets, kAvPxFloorsLogWorkBudget, &handed);
					int64_t const waysFrom = Platform_Ticks();
					bool const waysMade = handedMade && AvPxPairs_Make(m.cellsX, m.cellsZ, (double)m.cellSize, handed.places, handed.walls, handed.insides, kAvPxFloorsLogWorkBudget, &ways);
					int64_t const walkFrom = Platform_Ticks();

					for (size_t p = 0; waysMade && p < handed.places.size(); p++)
					{
						if (handed.places[p].cell >= 0 && !handed.places[p].roofed)
						{
							seeds.push_back((int32_t)p);
						}
					}

					bool const walked = waysMade && AvPxReach_Walk(handed.places.size(), ways.ways, seeds, &reached);
					int64_t const walkTo = Platform_Ticks();
					double const perSecond = (double)std::max<int64_t>(1, Platform_TicksPerSecond());
					long long levelWays = 0, falls = 0, inCells = 0;

					for (AvPxPairsWay const &way : ways.ways)
					{
						levelWays += way.level ? 1 : 0;
						falls += way.level ? 0 : 1;
						inCells += way.where == kAvPxPairsInACell ? 1 : 0;
					}

					if (!handedMade || !waysMade || !walked)
					{
						FloorsSay(std::string("AvPx field (counted; nothing reads it yet): THE FIELD HANDED to the rule of neighbours: not made (")
							+ (!handedMade ? (handed.refusedForWork ? "the hand-over refused for its work, " + std::to_string(handed.work) + " steps" : std::string("the hand-over's lists are none"))
								: (!waysMade ? (ways.refusedForWork ? "the ways refused for their work, " + std::to_string(ways.work) + " steps" : std::string("the ways' map is none")) : std::string("the walk had no lists")))
							+ ")");
					}
					else
					{
						FloorsSay("AvPx field (counted; nothing reads it yet): THE FIELD HANDED to the rule of neighbours: " + std::to_string(handed.places.size()) + " places (roofed " + std::to_string(handed.placesRoofed)
							+ ", open " + std::to_string(handed.placesOpen) + "), " + std::to_string(handed.stretches) + " stretches on the cells' sides from the parts' own edges, " + std::to_string(handed.wallsOnSides)
							+ " walls on the cells' sides, " + std::to_string(handed.betweens) + " edges between two places and " + std::to_string(handed.openAcross) + " open edges with a place met across them ("
							+ std::to_string(handed.openStretches) + " open stretches inside cells, " + std::to_string(handed.openToASide) + " carried onto a cell's side, " + std::to_string(handed.openNoLength)
							+ " with no length there); refused: places " + std::to_string(handed.placesRefused) + ", parts " + std::to_string(handed.partsRefused) + ", edges " + std::to_string(handed.betweensRefused)
							+ ", feet " + std::to_string(handed.onEdgesRefused) + "; its work " + std::to_string(handed.work) + " steps counted, " + std::to_string(handed.workDone) + " taken, in "
							+ std::to_string(1000.0 * (double)(waysFrom - handFrom) / perSecond) + " ms. THE WAYS: " + std::to_string(ways.ways.size()) + " (level " + std::to_string(levelWays) + ", falls "
							+ std::to_string(falls) + ", inside cells " + std::to_string(inCells) + ", over something standing " + std::to_string(ways.waysOverAWall) + ", doors' " + std::to_string(ways.waysOfDoors)
							+ "), " + std::to_string(ways.shutByWalls) + " pairs shut by walls, the most ways of one place " + std::to_string(ways.mostWaysOfAPlace) + ", places with no way " + std::to_string(ways.placesWithNoWay)
							+ "; refused: places " + std::to_string(ways.placesRefused) + ", stretches " + std::to_string(ways.stretchesRefused) + ", walls " + std::to_string(ways.wallsRefused) + ", edges "
							+ std::to_string(ways.insidesRefused) + "; their work " + std::to_string(ways.work) + " steps counted, " + std::to_string(ways.workDone) + " taken, in "
							+ std::to_string(1000.0 * (double)(walkFrom - waysFrom) / perSecond) + " ms. WHAT WATER CAN REACH from the " + std::to_string(seeds.size()) + " places open to the sky: "
							+ std::to_string(reached.reachedCount) + " places, " + std::to_string(reached.onlyOverOneWayWays) + " of them only over ways one end alone can send over, in "
							+ std::to_string(1000.0 * (double)(walkTo - walkFrom) / perSecond) + " ms");
					}
				}
			}

			if (fromAboveMade)
			{
				// THE MIDDLE LINE'S CROWDED CELLS AGAINST THE SQUARE'S: the cells the middle line gives more than one place and the square (rule (i) or (ii)) one or none,
				// and of those, the ones whose first face under the sky is a square the middle line made (no floor face), and the ones with the same count of floors
				// under the first face as the square has places; and the other way round
				std::vector<int> squareOfCell(cells, 0);

				for (AvPxPlace const &p : fromAbove.places)
				{
					squareOfCell[(size_t)p.cell]++;
				}

				long long moreByLine = 0, moreByLineSquareSky = 0, moreByLineOnlySky = 0, moreBySquare = 0;

				for (size_t c = 0; c < cells; c++)
				{
					bool const skyIsMade = skyPlace[c] >= 0 && places[(size_t)skyPlace[c]].face >= (int)polygons.size();

					if (floorsOfCell[c] > 1 && squareOfCell[c] <= 1)
					{
						moreByLine++;
						moreByLineSquareSky += skyIsMade ? 1 : 0;
						moreByLineOnlySky += (skyPlace[c] >= 0 && floorsOfCell[c] - 1 == squareOfCell[c]) ? 1 : 0;
					}

					moreBySquare += (squareOfCell[c] > 1 && floorsOfCell[c] <= 1) ? 1 : 0;
				}

				FloorsSay("AvPx field (counted; nothing reads it yet): the middle line against the square, rule (i) or (ii): " + std::to_string(moreByLine) + " cells have more than one place by the middle line and one or none"
					+ " by the square; of them " + std::to_string(moreByLineSquareSky) + " have a first face under the sky that is a square the middle line made (no floor face), and " + std::to_string(moreByLineOnlySky)
					+ " have, under their first face, as many floors as the square has places (the first face is the difference); " + std::to_string(moreBySquare)
					+ " cells have more than one place by the square and one or none by the middle line");
			}

			FloorsSay("AvPx field (counted; nothing reads it yet): the field's counts above (-rendercardfield) took " + std::to_string(1000.0 * (double)(Platform_Ticks() - countsFrom)
				/ (double)std::max<int64_t>(1, Platform_TicksPerSecond())) + " ms in all");
		}
		else
		{
			FloorsSay("AvPx floors: the field from the geometry is not counted (-dev -rendercardfield counts it; nothing reads it yet)");
		}

		// WHAT EACH SHEET HOLDS: its parts and the heights they lie between; and the three largest parts of the LAST sheet with a cell of each, so the floors that
		// cost a level its last sheet can be looked at (a sheet is as many texels again in every picture of the map, every step)
		{
			struct OnASheet
			{
				long long cells = 0;
				double least = 0.0, most = 0.0;
				int aCell = -1;
			};

			std::map<int, OnASheet> partsOf[kAvPxSheetsMost];

			for (size_t i = 0; i < places.size(); i++)
			{
				int const s = made.sheetOfPlace[i];

				if (s < 0 || s >= kAvPxSheetsMost)
				{
					continue;
				}

				OnASheet &part = partsOf[s][partOfPlace[i]];

				part.least = part.cells == 0 ? places[i].y : std::min(part.least, places[i].y);
				part.most = part.cells == 0 ? places[i].y : std::max(part.most, places[i].y);
				part.aCell = part.cells == 0 ? places[i].cell : part.aCell;
				part.cells++;
			}

			std::string sheetsSaid;

			for (int s = 0; s < made.sheets; s++)
			{
				double least = 0.0, most = 0.0;
				bool any = false;

				for (std::map<int, OnASheet>::const_iterator it = partsOf[s].begin(); it != partsOf[s].end(); ++it)
				{
					least = any ? std::min(least, it->second.least) : it->second.least;
					most = any ? std::max(most, it->second.most) : it->second.most;
					any = true;
				}

				sheetsSaid += std::string(s ? "; " : "") + "sheet " + std::to_string(s) + ": " + std::to_string(partsOf[s].size()) + " parts, y " + std::to_string((long long)std::lround(least)) + " to "
					+ std::to_string((long long)std::lround(most));
			}

			std::vector<std::pair<long long, int> > largest;   // (cells, part) of the last sheet

			for (std::map<int, OnASheet>::const_iterator it = partsOf[made.sheets - 1].begin(); it != partsOf[made.sheets - 1].end(); ++it)
			{
				largest.push_back(std::make_pair(-it->second.cells, it->first));
			}

			std::sort(largest.begin(), largest.end());

			std::string lastSaid;

			for (size_t k = 0; k < largest.size() && k < 3u; k++)
			{
				OnASheet const &part = partsOf[made.sheets - 1][largest[k].second];

				lastSaid += std::string(k ? "; " : "") + "part " + std::to_string(largest[k].second) + " of " + std::to_string(part.cells) + " cells, y " + std::to_string((long long)std::lround(part.least)) + " to "
					+ std::to_string((long long)std::lround(part.most)) + ", one of them cell " + std::to_string(part.aCell % m.cellsX) + ", " + std::to_string(part.aCell / m.cellsX)
					+ " (its middle at x " + std::to_string((long long)m.originX + (long long)(part.aCell % m.cellsX) * (long long)m.cellSize + (long long)m.cellSize / 2) + ", z "
					+ std::to_string((long long)m.originZ + (long long)(part.aCell / m.cellsX) * (long long)m.cellSize + (long long)m.cellSize / 2) + ")";
			}

			FloorsSay("AvPx floors: what each sheet holds: " + sheetsSaid + ". The last sheet's largest parts: " + (lastSaid.empty() ? std::string("none") : lastSaid));
		}

		// THE TABLE OVER THOSE SHEETS, and the two grounds' pairs looked for in it
		AvPxUnderCoverFloors floors;
		std::vector<std::vector<float> > real((size_t)made.sheets, std::vector<float>(cells, 0.0f));   // the grounds themselves, without the water's unevenness: where a wall is looked for

		floors.sheets = made.sheets;
		floors.has.assign((size_t)made.sheets, std::vector<uint8_t>(cells, 0));
		floors.ground.assign((size_t)made.sheets, std::vector<float>(cells, 0.0f));
		floors.part.assign((size_t)made.sheets, std::vector<int32_t>(cells, -1));
		floors.sky.assign(cells, -1);

		for (size_t i = 0; i < places.size(); i++)
		{
			int const s = made.sheetOfPlace[i];

			if (s < 0)
			{
				continue;
			}

			size_t const c = (size_t)places[i].cell;

			floors.has[(size_t)s][c] = 1;
			floors.ground[(size_t)s][c] = (float)places[i].y + uneven[c];
			real[(size_t)s][c] = (float)places[i].y;
			floors.part[(size_t)s][c] = partOfPlace[i];
		}

		for (size_t c = 0; c < cells; c++)
		{
			floors.sky[c] = skyPlace[c] >= 0 ? made.sheetOfPlace[(size_t)skyPlace[c]] : -1;
		}

		// WHAT STANDS BETWEEN TWO PLACES SIDE BY SIDE is asked along THREE LINES across their side: the two cells' middles' line, and a quarter of a cell to
		// either side of it, each at the same two heights over the higher ground (BetweenCells). What the pair is told of the three, and the share of its side
		// the water has, are AvPxUnderCover_OfThreeLines's. Each answer is kept by its two places (the lower cell's first, as the table asks), for the ways'
		// widths below. TWO BUDGETS OF TESTS: the middles' lines have the level's most to themselves, as they had while they were the only lines, and the
		// lines beside have as many again. A line past its budget is a line NOT ASKED, never a wall: a level too large for the lines beside is told what its
		// middles' lines alone say, and past the middles' budget a pair keeps the answer it had before walls were asked of it (kAvPxUnderCoverNotAsked)
		std::map<std::pair<size_t, size_t>, SideAsked> sidesAsked;
		long long testsLeft = kUnderCoverMostWallTests, untested = 0, steepMet = 0;
		long long besideTestsLeft = kUnderCoverMostWallTests, besideUntested = 0, besideSteep = 0;
		// (and the same side asked of the level's own faces alone where a mover's face is near either cell, for the width it has with no mover: budgets of their own,
		// so the asks above are as they ever were)
		long long levelTestsLeft = kUnderCoverMostWallTests, levelBesideTestsLeft = kUnderCoverMostWallTests, levelUntested = 0, levelSteep = 0, sidesNearAMover = 0;
		auto nearAMover = [&](std::vector<int> const &bucket) { return std::any_of(bucket.begin(), bucket.end(), [](int k) { return k >= 0 && (size_t)k >= levelOwnFaces; }); };
		auto between = [&](int sheetA, size_t a, int sheetB, size_t b)
		{
			std::pair<size_t, size_t> const key((size_t)sheetA * cells + a, (size_t)sheetB * cells + b);
			auto const kept = sidesAsked.find(key);

			if (kept != sidesAsked.end())
			{
				return kept->second.stands;
			}

			// (the two cells are side by side: along x when they share a row, and then "across" is along z; else the other way)
			bool const alongX = a / (size_t)m.cellsX == b / (size_t)m.cellsX;
			double const top = std::min((double)real[(size_t)sheetA][a], (double)real[(size_t)sheetB][b]);
			float const topAsked = (float)top;
			SideAskedKey heightKey;

			heightKey.a = a;
			heightKey.b = b;
			memcpy(&heightKey.top, &topAsked, sizeof(heightKey.top));

			// (a window made again: a side with neither end in the window is told what it was told when the map was made)
			auto const inWindow = [&](size_t cell) { int const cx = (int)(cell % (size_t)m.cellsX), cz = (int)(cell / (size_t)m.cellsX);
				return cx >= floorsWindow->x0 && cx <= floorsWindow->x1 && cz >= floorsWindow->z0 && cz <= floorsWindow->z1; };

			if (floorsWindow && !inWindow(a) && !inWindow(b))
			{
				auto const old = floorsMaking.asked.find(heightKey);

				if (old != floorsMaking.asked.end())
				{
					sidesAsked[key] = old->second;
					making.asked[heightKey] = old->second;
					return old->second.stands;
				}
			}

			int lines[3] = { kAvPxUnderCoverNotAsked, kAvPxUnderCoverNotAsked, kAvPxUnderCoverNotAsked };
			int levelLines[3] = { kAvPxUnderCoverNotAsked, kAvPxUnderCoverNotAsked, kAvPxUnderCoverNotAsked };
			SideAsked asked;
			bool const moverNear = nearAMover(buckets[a]) || nearAMover(buckets[b]);
			std::vector<int> ownA, ownB;   // (the two cells' faces near them that are the level's own)

			if (moverNear)
			{
				std::copy_if(buckets[a].begin(), buckets[a].end(), std::back_inserter(ownA), [](int k) { return k >= 0 && (size_t)k < levelOwnFaces; });
				std::copy_if(buckets[b].begin(), buckets[b].end(), std::back_inserter(ownB), [](int k) { return k >= 0 && (size_t)k < levelOwnFaces; });
				sidesNearAMover++;
			}

			for (int line = 0; line < 3; line++)
			{
				double const across = (line == 0 ? 0.0 : (line == 1 ? -0.25 : 0.25)) * m.cellSize, offX = alongX ? 0.0 : across, offZ = alongX ? across : 0.0;
				double const fromA[2] = { m.originX + ((double)(a % (size_t)m.cellsX) + 0.5) * m.cellSize + 7.3 + offX, m.originZ + ((double)(a / (size_t)m.cellsX) + 0.5) * m.cellSize + 3.1 + offZ };
				double const toB[2] = { m.originX + ((double)(b % (size_t)m.cellsX) + 0.5) * m.cellSize + 7.3 + offX, m.originZ + ((double)(b / (size_t)m.cellsX) + 0.5) * m.cellSize + 3.1 + offZ };
				long long &left = line == 0 ? testsLeft : besideTestsLeft, &notAsked = line == 0 ? untested : besideUntested, &steepLines = line == 0 ? steepMet : besideSteep;
				long long const notAskedBefore = notAsked, steepBefore = steepLines;

				lines[line] = BetweenCells(polygons, buckets[a], buckets[b], fromA, toB, top, &left, &notAsked, &steepLines);

				if (notAsked > notAskedBefore)
				{
					lines[line] = kAvPxUnderCoverNotAsked;   // (BetweenCells answers a wall past its budget, and counts it: here that is a line not asked)
					asked.lineNotAsked = true;
				}

				asked.steep = asked.steep || steepLines > steepBefore;

				if (moverNear)
				{
					long long &levelLeft = line == 0 ? levelTestsLeft : levelBesideTestsLeft;
					long long const levelNotAskedBefore = levelUntested;

					levelLines[line] = BetweenCells(polygons, ownA, ownB, fromA, toB, top, &levelLeft, &levelUntested, &levelSteep);
					levelLines[line] = levelUntested > levelNotAskedBefore ? kAvPxUnderCoverNotAsked : levelLines[line];
				}
			}

			asked.stands = AvPxUnderCover_OfThreeLines(lines[0], lines[1], lines[2], &asked.width);
			asked.widthLevel = asked.width;

			if (moverNear)
			{
				AvPxUnderCover_OfThreeLines(levelLines[0], levelLines[1], levelLines[2], &asked.widthLevel);
			}

			asked.middleStopped = lines[0] == kAvPxUnderCoverWall || lines[0] == kAvPxUnderCoverDoor;
			sidesAsked[key] = asked;
			making.asked[heightKey] = asked;
			return asked.stands;
		};
		AvPxUnderCoverLinks byFloors;
		std::vector<int32_t> falls;
		long long fallsStopped = 0;

		if (!AvPxUnderCover_LinkFloors(m.cellsX, m.cellsZ, floors, limit, between, &byFloors, &falls, &fallsStopped))
		{
			FloorsSay("AvPx floors: no table of neighbours could be made over the sheets");
			return;
		}

		// THE WAYS' WIDTHS: for every way the table made (a pair, at both its ends; a fall of its own, at its high place), the share of its side the water has, as
		// its three lines said when the table asked (between, above). The log says how many ways have which width, what the lines beside the middles' changed,
		// and where a steep face that is no wall crosses a way's line (only upright faces stop water here: BetweenCells)
		std::vector<float> width(byFloors.next.size(), 0.0f), widthLevel(byFloors.next.size(), 0.0f);
		{
			size_t const placeCount = cells * (size_t)floors.sheets;
			long long pairsMade = 0, fallsMade = 0, notBeside = 0, noLineAsked = 0, ofThirds[4] = { 0, 0, 0, 0 }, byALineBeside = 0, byTheMiddlesAlone = 0, waysWithASteepFace = 0;
			int steepSaid = 0;
			std::string steepPlaces;
			// one way's width, counted; placeA and placeB are side by side
			auto widthOf = [&](size_t placeA, size_t placeB)
			{
				bool const inOrder = placeA % cells < placeB % cells;   // (kept as the table asked: the lower cell's place first)
				auto const kept = sidesAsked.find(std::make_pair(inOrder ? placeA : placeB, inOrder ? placeB : placeA));

				if (kept == sidesAsked.end())
				{
					noLineAsked++;   // (the table asks every way it makes: counted, so a run says if it ever did not)
					return 1.0f;
				}

				SideAsked const &asked = kept->second;
				int const thirds = asked.width >= 0.99f ? 3 : (asked.width >= 0.6f ? 2 : (asked.width >= 0.3f ? 1 : 0));

				ofThirds[thirds]++;
				byALineBeside += asked.middleStopped ? 1 : 0;
				byTheMiddlesAlone += asked.lineNotAsked ? 1 : 0;

				// (a way with a steep face that is no wall across one of its lines: counted, and the first eight said by their two cells' middles and grounds)
				if (asked.steep)
				{
					waysWithASteepFace++;

					if (steepSaid < 8)
					{
						size_t const a = placeA % cells, b = placeB % cells;

						steepSaid++;
						steepPlaces += std::string(steepPlaces.empty() ? "" : "; ") + std::to_string((long long)(m.originX + ((double)(a % (size_t)m.cellsX) + 0.5) * m.cellSize)) + " "
							+ std::to_string((long long)real[placeA / cells][a]) + " " + std::to_string((long long)(m.originZ + ((double)(a / (size_t)m.cellsX) + 0.5) * m.cellSize)) + " to "
							+ std::to_string((long long)(m.originX + ((double)(b % (size_t)m.cellsX) + 0.5) * m.cellSize)) + " " + std::to_string((long long)real[placeB / cells][b]) + " "
							+ std::to_string((long long)(m.originZ + ((double)(b / (size_t)m.cellsX) + 0.5) * m.cellSize)) + (thirds == 3 ? " (whole)" : (thirds == 2 ? " (two thirds)" : " (a third)"));
					}
				}

				return asked.width;
			};
			// (and the same way's width with no mover in the level, not counted again; a way no line was asked of has its whole side, as above)
			auto widthLevelOf = [&](size_t placeA, size_t placeB)
			{
				bool const inOrder = placeA % cells < placeB % cells;
				auto const kept = sidesAsked.find(std::make_pair(inOrder ? placeA : placeB, inOrder ? placeB : placeA));

				return kept == sidesAsked.end() ? 1.0f : kept->second.widthLevel;
			};
			long long narrowedByAMover = 0;

			for (size_t place = 0; place < placeCount && byFloors.next.size() == placeCount * (size_t)kAvPxUnderCoverWays; place++)
			{
				// each pair once: by its side toward +x (0), then toward +z (2); a pair is two places that name each other
				for (int side = 0; side < kAvPxUnderCoverWays; side += 2)
				{
					int32_t const other = byFloors.next[place * (size_t)kAvPxUnderCoverWays + (size_t)side];

					if (other >= 0 && (size_t)other < placeCount && byFloors.next[(size_t)other * (size_t)kAvPxUnderCoverWays + (size_t)(side ^ 1)] == (int32_t)place)
					{
						float const share = widthOf(place, (size_t)other), shareLevel = widthLevelOf(place, (size_t)other);

						pairsMade++;
						narrowedByAMover += share < shareLevel ? 1 : 0;
						width[place * (size_t)kAvPxUnderCoverWays + (size_t)side] = share;
						width[(size_t)other * (size_t)kAvPxUnderCoverWays + (size_t)(side ^ 1)] = share;
						widthLevel[place * (size_t)kAvPxUnderCoverWays + (size_t)side] = shareLevel;
						widthLevel[(size_t)other * (size_t)kAvPxUnderCoverWays + (size_t)(side ^ 1)] = shareLevel;
					}
				}
			}

			for (size_t k = 0; k + 1 < falls.size() && width.size() == placeCount * (size_t)kAvPxUnderCoverWays; k += 2)
			{
				if (falls[k] < 0 || falls[k + 1] < 0 || (size_t)falls[k] >= placeCount || (size_t)falls[k + 1] >= placeCount)
				{
					continue;
				}

				// the side of the high place its landing lies on: +x, -x, +z, -z as the table's sides are numbered
				size_t const high = (size_t)falls[k], low = (size_t)falls[k + 1], a = high % cells, b = low % cells, across = (size_t)m.cellsX;
				int const side = (b == a + 1 && b % across != 0) ? 0 : ((a == b + 1 && a % across != 0) ? 1 : (b == a + across ? 2 : (a == b + across ? 3 : -1)));

				if (side < 0)
				{
					notBeside++;   // a landing that is not the cell beside: no one side to give a width
					continue;
				}

				fallsMade++;
				width[high * (size_t)kAvPxUnderCoverWays + (size_t)side] = widthOf(high, low);
				widthLevel[high * (size_t)kAvPxUnderCoverWays + (size_t)side] = widthLevelOf(high, low);
			}

			FloorsSay("AvPx floors: the ways' widths with no mover in the level: " + std::to_string(sidesNearAMover) + " sides with a mover's face near asked again of the level's"
				" own faces alone (" + std::to_string(kUnderCoverMostWallTests - levelTestsLeft) + " faces asked on the middles' lines and " + std::to_string(kUnderCoverMostWallTests - levelBesideTestsLeft)
				+ " beside, " + std::to_string(levelUntested) + " lines not asked); " + std::to_string(narrowedByAMover) + " pairs narrower with the movers where they are than with none");

			FloorsSay("AvPx floors: the ways' widths: " + std::to_string(sidesAsked.size()) + " sides asked along three lines (the two cells' middles', and " + std::to_string((long long)(m.cellSize * 0.25))
				+ " mm to either side of it); of the ways the table made, " + std::to_string(pairsMade) + " pairs and " + std::to_string(fallsMade) + " falls of their own ("
				+ std::to_string(notBeside) + " more to a cell that is not the cell beside, " + std::to_string(noLineAsked) + " made with no line asked), " + std::to_string(ofThirds[3])
				+ " have their whole side, " + std::to_string(ofThirds[2]) + " two thirds, " + std::to_string(ofThirds[1]) + " a third and " + std::to_string(ofThirds[0])
				+ " none (the table at fault if over 0); " + std::to_string(byALineBeside) + " of them are made by a line beside the middles', which is stopped; "
				+ std::to_string(byTheMiddlesAlone) + " are told by fewer than three lines for want of tests (" + std::to_string(untested) + " middles' lines and " + std::to_string(besideUntested)
				+ " lines beside not asked); between two first faces " + std::to_string(byFloors.openStoppedByWall) + " pairs are stopped by a wall and " + std::to_string(byFloors.openStoppedByDoor)
				+ " by a shut door's face; faces asked: " + std::to_string(kUnderCoverMostWallTests - testsLeft) + " on the middles' lines and " + std::to_string(kUnderCoverMostWallTests - besideTestsLeft)
				+ " beside, of " + std::to_string(kUnderCoverMostWallTests) + " each; " + std::to_string(steepMet + besideSteep) + " lines crossed by a steep face that is no wall, on "
				+ std::to_string(waysWithASteepFace) + " ways made (the first, each as x y z of its two places: " + (steepPlaces.empty() ? std::string("none") : steepPlaces) + ")");
		}

		// KEPT, for the card and the drawing, and the making for a window made again
		making.made = true;
		making.pastBudget = floorsWindow ? floorsMaking.pastBudget : untested + besideUntested;

		if (floorsWindow)
		{
			windowUndo.making = std::move(floorsMaking);   // (the making a window replaces, until the window is kept or put back)
			windowUndo.makingKept = true;
		}

		floorsMaking = std::move(making);
		floorsKept.made = true;
		floorsKept.floors = floors;
		floorsKept.links = byFloors;
		floorsKept.falls = falls;
		floorsKept.width = width;
		floorsKept.widthLevel = widthLevel;
		floorsKept.real = real;
		floorsKept.underSheet.assign(cells, -1);

		{
			std::vector<uint8_t> named(polygons.size(), 0);

			for (size_t i = 0; i < places.size() && i < made.sheetOfPlace.size(); i++)
			{
				// (a place's face is the level's polygon of that number; a square made for an open cell with no floor face lies past them, and is no polygon)
				// (after the first sheet, or on it under a mover's top, where it is no first face now)
				if (made.sheetOfPlace[i] >= 0 && (made.sheetOfPlace[i] >= 1 || !places[i].first) && places[i].face >= 0 && (size_t)places[i].face < polygons.size() && !named[(size_t)places[i].face])
				{
					named[(size_t)places[i].face] = 1;
					floorsKept.underPolygons.push_back(places[i].face);
				}
			}
		}

		for (size_t c = 0; c < cells; c++)
		{
			floorsKept.underSheet[c] = firstUnderPlace[c] >= 0 ? made.sheetOfPlace[(size_t)firstUnderPlace[c]] : -1;
		}

		// whether every open cell's first face has its sheet, and no other cell has one (a first face refused by a cap would leave an open cell with no floor on it;
		// a mover's top with no sheet left in its cell is no such fault: the cell takes no rain and holds none on that top, and is marked), and the floors as the
		// drawing takes them
		floorsKept.namedAlone = withMovers;
		floorsKept.topLeftOut.assign(withMovers ? cells : 0u, 0);
		floorsKept.fits = true;
		floorsKept.viewHas.assign(cells * (size_t)made.sheets, 0);
		floorsKept.viewY.assign(cells * (size_t)made.sheets, kAvPxUnderCoverNoFloor);   // (no floor there: the has-list says so, and the height is held, never a none)
		floorsKept.viewSky.assign(cells, -1);

		for (size_t c = 0; c < cells; c++)
		{
			if (withMovers && skyPlace[c] >= 0 && floors.sky[c] < 0 && PartOfAMoversPlace(places[(size_t)skyPlace[c]], polygons.size(), buckets[c]) >= 0)
			{
				floorsKept.topLeftOut[c] = 1;
			}

			floorsKept.fits = floorsKept.fits && (floors.sky[c] >= 0 || (withMovers && floorsKept.topLeftOut[c] != 0)) == (m.open[c] != 0);
			floorsKept.viewSky[c] = floors.sky[c];

			for (size_t s = 0; s < (size_t)made.sheets; s++)
			{
				if (floors.has[s][c] != 0)
				{
					floorsKept.viewHas[s * cells + c] = 1;
					floorsKept.viewY[s * cells + c] = real[s][c];
				}
			}
		}

		// WHAT THE KEPT FLOORS COST, in the log: the bytes their lists hold (each list's length times its element's size), for the measure of making them on every
		// water level (the lists kept after TellFloors returns; what it works with and lets go is not counted)
		{
			unsigned long long bytes = 0;
			auto const add = [&bytes](auto const &list) { bytes += (unsigned long long)list.size() * (unsigned long long)sizeof(list[0]); };
			auto const addEach = [&add](auto const &lists) { for (auto const &list : lists) { add(list); } };

			addEach(floorsKept.floors.has);
			addEach(floorsKept.floors.ground);
			addEach(floorsKept.floors.part);
			add(floorsKept.floors.sky);
			add(floorsKept.links.next);
			add(floorsKept.falls);
			add(floorsKept.width);
			add(floorsKept.underSheet);
			addEach(floorsKept.real);
			add(floorsKept.underPolygons);
			add(floorsKept.viewHas);
			add(floorsKept.viewY);
			add(floorsKept.viewSky);
			FloorsSay("AvPx floors: the floors kept for the card and the drawing hold " + std::to_string(bytes) + " B in their lists, " + std::to_string(cells > 0 ? (bytes + cells / 2u) / (unsigned long long)cells : 0ull)
				+ " B a cell (" + std::to_string(cells) + " cells, " + std::to_string(made.sheets) + " sheets)");
		}

		// (a place of the two grounds', sheet 0 the first face and sheet 1 the second ground, as the place it is by floors; -1 when it has none)
		auto byFloorsPlaceOf = [&](int32_t todaysPlace)
		{
			size_t const cell = (size_t)todaysPlace % cells;
			int const place = (size_t)todaysPlace < cells ? skyPlace[cell] : firstUnderPlace[cell];
			int const s = place >= 0 ? made.sheetOfPlace[(size_t)place] : -1;

			return s >= 0 ? (long long)((size_t)s * cells + cell) : -1LL;
		};
		long long todays = 0, kept = 0, notKept = 0, pairsByFloors = 0;
		// WHY A PAIR OF THE TWO GROUNDS' IS NOT IN THE FLOORS' TABLE, each such pair under one reason, by its kind of pair (0 both first faces, 1 both second grounds, 2 one of each):
		//   0 an end of it has no floor on any sheet now; 1 it is a fall of its own now (one way); 2 that side now passes to another floor of the SAME cell;
		//   3 that side now passes to another cell; 4 that side has no partner now (a wall found between, or a fall refused)
		long long lost[3][5] = {};
		// of reason 2: the floor that side passes to now is one the two grounds' table does not have at all (neither that cell's first face nor its second ground: a
		// third floor or a deeper one, which only the floors know), and it lies nearer in height than the two grounds' partner did
		long long toAFloorTodayHasNot = 0, nearerThanTodays = 0;
		// of reason 4: the other end's side is taken now (by another floor of this cell: a way in that the two grounds' table did not make)
		long long otherEndTaken = 0;
		std::string lostSaid;
		int lostExamples = 0;
		std::vector<long long> fallsSorted;
		size_t const placesByFloors = cells * (size_t)made.sheets;

		for (size_t i = 0; i + 1u < falls.size(); i += 2u)
		{
			fallsSorted.push_back((long long)falls[i] * (long long)placesByFloors + (long long)falls[i + 1u]);
		}

		std::sort(fallsSorted.begin(), fallsSorted.end());

		for (size_t place = 0; place < cells * 2u; place++)
		{
			for (int side = 0; side < kAvPxUnderCoverWays; side += 2)
			{
				int32_t const to = today.next[place * 4u + (size_t)side];

				if (to == kAvPxUnderCoverNone || (size_t)to >= cells * 2u)
				{
					continue;
				}

				long long const a = byFloorsPlaceOf((int32_t)place), b = byFloorsPlaceOf(to);

				todays++;

				if (a >= 0 && b >= 0 && (long long)byFloors.next[(size_t)a * 4u + (size_t)side] == b)
				{
					kept++;
				}
				else
				{
					notKept++;

					int const kind = (place < cells && (size_t)to < cells) ? 0 : ((place >= cells && (size_t)to >= cells) ? 1 : 2);
					int why = 4;

					if (a < 0 || b < 0)
					{
						why = 0;
					}
					else if (std::binary_search(fallsSorted.begin(), fallsSorted.end(), a * (long long)placesByFloors + b) || std::binary_search(fallsSorted.begin(), fallsSorted.end(), b * (long long)placesByFloors + a))
					{
						why = 1;
					}
					else if (byFloors.next[(size_t)a * 4u + (size_t)side] != kAvPxUnderCoverNone)
					{
						why = ((size_t)byFloors.next[(size_t)a * 4u + (size_t)side] % cells == (size_t)b % cells) ? 2 : 3;
					}

					lost[kind][why]++;

					std::string nowSaid;

					if (why == 2)
					{
						size_t const now = (size_t)byFloors.next[(size_t)a * 4u + (size_t)side], cellB = (size_t)to % cells;
						bool const todayHasIt = (long long)now == byFloorsPlaceOf((int32_t)cellB) || (long long)now == byFloorsPlaceOf((int32_t)(cells + cellB));
						double const yA = (double)real[(size_t)a / cells][(size_t)a % cells], yNow = (double)real[now / cells][now % cells], yTodays = (double)real[(size_t)b / cells][(size_t)b % cells];

						toAFloorTodayHasNot += todayHasIt ? 0 : 1;
						nearerThanTodays += std::fabs(yNow - yA) < std::fabs(yTodays - yA) ? 1 : 0;
						nowSaid = ", now to that cell's floor at y " + std::to_string((long long)std::lround(yNow)) + (todayHasIt ? " (one the two grounds' table has)" : " (one the two grounds' table has not)");
					}
					else if (why == 4 && byFloors.next[(size_t)b * 4u + (size_t)AvPxUnderCover_Back(side)] != kAvPxUnderCoverNone)
					{
						size_t const taker = (size_t)byFloors.next[(size_t)b * 4u + (size_t)AvPxUnderCover_Back(side)];

						otherEndTaken++;
						nowSaid = ", whose side is taken now by this cell's floor at y " + std::to_string((long long)std::lround((double)real[taker / cells][taker % cells]));
					}

					if (lostExamples < 6 && why != 1)
					{
						size_t const cellA = place % cells, cellB = (size_t)to % cells;

						lostSaid += std::string(lostExamples ? "; " : "") + "cell " + std::to_string(cellA % (size_t)m.cellsX) + ", " + std::to_string(cellA / (size_t)m.cellsX) + (place < cells ? " (first face" : " (second ground")
							+ ", y " + std::to_string((long long)std::lround(place < cells ? firstFaceY[cellA] : second[cellA])) + ") with cell " + std::to_string(cellB % (size_t)m.cellsX) + ", " + std::to_string(cellB / (size_t)m.cellsX)
							+ ((size_t)to < cells ? " (first face" : " (second ground") + ", y " + std::to_string((long long)std::lround((size_t)to < cells ? firstFaceY[cellB] : second[cellB])) + "): reason " + std::to_string(why) + nowSaid;
						lostExamples++;
					}
				}
			}
		}

		if (notKept > 0)
		{
			char const *const kinds[3] = { "both first faces", "both second grounds", "a first face and a second ground" };
			std::string byKind;

			for (int k = 0; k < 3; k++)
			{
				byKind += std::string(k ? "; " : "") + kinds[k] + ": " + std::to_string(lost[k][0]) + " / " + std::to_string(lost[k][1]) + " / " + std::to_string(lost[k][2]) + " / " + std::to_string(lost[k][3]) + " / " + std::to_string(lost[k][4]);
			}

			FloorsSay("AvPx floors: the two grounds' " + std::to_string(notKept) + " pairs that the floors' table has not, by their kind, each as: (0) an end has no floor now / (1) a fall of its own now / "
				"(2) that side passes to another floor of the same cell / (3) to another cell / (4) no partner there now: " + byKind + ". Of reason 2, " + std::to_string(toAFloorTodayHasNot)
				+ " pass to a floor the two grounds' table has not (a third floor or a deeper one), and " + std::to_string(nearerThanTodays) + " to one nearer in height than the two grounds' partner; of reason 4, in "
				+ std::to_string(otherEndTaken) + " the other end's side is taken now by another floor of this cell. Some of them (never a fall of its own): " + (lostSaid.empty() ? std::string("none") : lostSaid));
		}

		for (size_t i = 0; i < byFloors.next.size(); i += 2u)   // (sides 0 and 2 of every place: each pair once)
		{
			pairsByFloors += byFloors.next[i] != kAvPxUnderCoverNone ? 1 : 0;
		}

		// how many falls of their own land on one place
		std::map<int32_t, int> landings;
		long long landingsOf[4] = { 0, 0, 0, 0 };

		for (size_t i = 1; i < falls.size(); i += 2u)
		{
			landings[falls[i]]++;
		}

		for (std::map<int32_t, int>::const_iterator it = landings.begin(); it != landings.end(); ++it)
		{
			landingsOf[it->second > 3 ? 3 : it->second - 1]++;
		}

		FloorsSay("AvPx floors: the table of neighbours over the sheets has " + std::to_string(pairsByFloors) + " pairs (" + std::to_string(byFloors.openPairs + byFloors.openFarPairs)
			+ " of first faces, " + std::to_string(byFloors.underPairs) + " under cover, " + std::to_string(byFloors.crossPairs) + " ways in, " + std::to_string(byFloors.underFalls + byFloors.fallsIn + byFloors.fallsOut)
			+ " falls; " + std::to_string(byFloors.stoppedByWall) + " stopped by a wall, " + std::to_string(byFloors.stoppedByDoor) + " by a shut door's face); of the two grounds' " + std::to_string(todays)
			+ " pairs, " + std::to_string(kept) + " are in it and " + std::to_string(notKept) + " are not; " + std::to_string(falls.size() / 2u) + " falls of their own (a floor with no partner on a side, onto the floor under it next door; "
			+ std::to_string(fallsStopped) + " more stopped by a wall or a door): places with 1 / 2 / 3 / more landings " + std::to_string(landingsOf[0]) + " / " + std::to_string(landingsOf[1]) + " / "
			+ std::to_string(landingsOf[2]) + " / " + std::to_string(landingsOf[3]) + "; " + std::to_string(untested) + " pairs left unasked for walls (the cap); "
			+ std::to_string((Platform_Ticks() - started) * 1000 / std::max<int64_t>(1, Platform_TicksPerSecond())) + " ms");

		// THE STACK AT THE PROBE
		AvPxSnowProbePlace const &probe = AvPxSnowProbe();
		double const inX = ((double)probe.x - m.originX) / m.cellSize, inZ = ((double)probe.z - m.originZ) / m.cellSize;

		if (probe.set && inX >= 0.0 && inZ >= 0.0 && inX < (double)m.cellsX && inZ < (double)m.cellsZ)
		{
			size_t const c = (size_t)inZ * (size_t)m.cellsX + (size_t)inX;
			std::string stack;

			for (int s = 0; s < made.sheets; s++)
			{
				if (!floors.has[(size_t)s][c])
				{
					continue;
				}

				stack += std::string(stack.empty() ? "" : "; ") + "sheet " + std::to_string(s) + (floors.sky[c] == s ? " (the first face)" : "") + " y " + std::to_string((long long)std::lround(real[(size_t)s][c])) + " part "
					+ std::to_string(floors.part[(size_t)s][c]) + " partners";

				for (int side = 0; side < kAvPxUnderCoverWays; side++)
				{
					int32_t const to = byFloors.next[((size_t)s * cells + c) * 4u + (size_t)side];

					stack += to == kAvPxUnderCoverNone ? " -" : " " + std::to_string((size_t)to / cells) + ":" + std::to_string((size_t)to % cells % (size_t)m.cellsX) + "," + std::to_string((size_t)to % cells / (size_t)m.cellsX);
				}
			}

			FloorsSay("AvPx floors: at the probe (cell " + std::to_string((size_t)inX) + ", " + std::to_string((size_t)inZ) + "), the floors, each with its partners toward +x, -x, +z, -z as sheet:x,z: "
				+ (stack.empty() ? std::string("none") : stack));
		}
	}

	void FindUnderCover(std::vector<AlienWaysPolygon> const &polygons, std::vector<std::vector<int> > const &buckets, std::vector<uint8_t> const &nothingUnder,
		std::vector<float> const &firstFaceY, AvPxBuildUpModule &m, std::vector<float> const &uneven, double limit, std::vector<int> *secondPolygon)
	{
		secondPolygon->clear();
		m.under.clear();
		m.underY.clear();

		// (the second sheet has pictures of its own, each the map's size, so the map's own cap a side is the only one: the card takes no map past it either)
		if (m.cellsX < 1 || m.cellsZ < 1 || m.cellsX > kFloodSnowMostCellsAside || m.cellsZ > kFloodSnowMostCellsAside)
		{
			LogString("AvPx under cover: no second sheet, as the map (" + std::to_string(m.cellsX) + " x " + std::to_string(m.cellsZ) + " cells) is past the card's "
				+ std::to_string(kFloodSnowMostCellsAside) + " a side: the water stays under the sky");
			return;
		}

		size_t const cells = (size_t)m.cellsX * (size_t)m.cellsZ;

		if (buckets.size() != cells || nothingUnder.size() != cells || firstFaceY.size() != cells || uneven.size() != cells || m.open.size() != cells || m.groundY.size() != cells)
		{
			LogString("AvPx under cover: no second sheet, as the map's arrays are not its size");
			return;
		}

		int64_t const started = Platform_Ticks();
		std::vector<uint8_t> has1(cells, 0);
		std::vector<float> ground0(cells, 0.0f), ground1(cells, 0.0f), second(cells, 0.0f), roomOver(cells, 0.0f);
		long long found = 0, underOpen = 0, rooms[3] = { 0, 0, 0 }, passedForRoom = 0, moreBelow = 0, crowded = 0, lowRoom = 0;
		std::vector<uint8_t> moreBelowAt(cells, 0);   // per cell, for the probe: another floor lies under the second ground taken

		secondPolygon->assign(cells, -1);
		m.under.assign(cells, 0);
		m.underY.assign(cells, 0);

		for (int cz = 0; cz < m.cellsZ; cz++)
		{
			for (int cx = 0; cx < m.cellsX; cx++)
			{
				size_t const c = (size_t)cz * (size_t)m.cellsX + (size_t)cx;
				ground0[c] = (float)m.groundY[c] + uneven[c];

				if (nothingUnder[c])
				{
					continue;
				}

				// the sky's line's own place in the cell (Make: a little off the middle, clear of the cracks between triangles)
				double const x = m.originX + (cx + 0.5) * m.cellSize + 7.3, z = m.originZ + (cz + 0.5) * m.cellSize + 3.1;
				SecondGround const s = SecondGroundAt(polygons, buckets[c], x, z, (double)firstFaceY[c]);
				passedForRoom += s.passedForRoom ? 1 : 0;
				moreBelow += s.moreBelow ? 1 : 0;
				moreBelowAt[c] = (s.found && s.moreBelow) ? 1 : 0;
				crowded += s.crowded ? 1 : 0;

				if (s.found)
				{
					has1[c] = 1;
					second[c] = (float)s.y;
					ground1[c] = (float)s.y + uneven[c];
					roomOver[c] = (float)s.room;
					(*secondPolygon)[c] = s.polygon;
					m.under[c] = 1;
					m.underY[c] = (int32_t)std::lround(s.y);
					lowRoom += s.lowRoom ? 1 : 0;
					found++;
					underOpen += m.open[c] ? 1 : 0;
					rooms[s.room < 2000.0 ? 0 : (s.room < 4000.0 ? 1 : 2)]++;
				}
			}
		}

		long long testsLeft = kUnderCoverMostWallTests, untested = 0, steepMet = 0;
		std::vector<uint8_t> stopped(cells, 0);   // per cell, for the probe's map: 1 a wall stopped a pair of this cell's, 2 a shut door's face did
		auto between = [&](int sheetA, size_t a, int sheetB, size_t b)
		{
			double const middleA[2] = { m.originX + ((double)(a % (size_t)m.cellsX) + 0.5) * m.cellSize + 7.3, m.originZ + ((double)(a / (size_t)m.cellsX) + 0.5) * m.cellSize + 3.1 };
			double const middleB[2] = { m.originX + ((double)(b % (size_t)m.cellsX) + 0.5) * m.cellSize + 7.3, m.originZ + ((double)(b / (size_t)m.cellsX) + 0.5) * m.cellSize + 3.1 };
			double const top = std::min(sheetA == 0 ? (double)m.groundY[a] : (double)second[a], sheetB == 0 ? (double)m.groundY[b] : (double)second[b]);   // the real grounds, without the unevenness
			int const stands = BetweenCells(polygons, buckets[a], buckets[b], middleA, middleB, top, &testsLeft, &untested, &steepMet);
			uint8_t const mark = stands == kAvPxUnderCoverWall ? 1 : (stands == kAvPxUnderCoverDoor ? 2 : 0);
			stopped[a] |= mark;
			stopped[b] |= mark;
			return stands;
		};
		AvPxUnderCoverLinks links;

		if (!AvPxUnderCover_Link(m.cellsX, m.cellsZ, m.open, ground0, has1, ground1, limit, between, &links))
		{
			LogString("AvPx under cover: no table of neighbours could be made for this map (its size, or the pipe's limit of " + std::to_string((long long)limit) + " mm)");
			return;
		}

		// OPEN GROUND, FOR THE LOG ONLY: how many pairs of open cells within the limit have a wall, a shut door's face or something low between their middles. Today's
		// rule asks for no wall between open cells and the table keeps it, so a wall thinner than a cell that both cells' sky lines miss lets water through: this
		// number sizes that. Asked after the table, so the pairs under cover had the tests first
		long long const underCoverSteep = steepMet;
		long long openWalled = 0, openDoored = 0, openKerbed = 0;

		for (size_t c = 0; c < cells; c++)
		{
			for (int side = 0; side < kAvPxUnderCoverWays; side += 2)
			{
				int32_t const to = links.next[c * 4u + (size_t)side];

				if (to == kAvPxUnderCoverNone || (size_t)to >= cells || std::fabs(ground0[c] - ground0[(size_t)to]) > limit)
				{
					continue;   // no partner on open ground that side, or one past the limit (a step: the lip's own business)
				}

				size_t const n = (size_t)to;
				double const middleA[2] = { m.originX + ((double)(c % (size_t)m.cellsX) + 0.5) * m.cellSize + 7.3, m.originZ + ((double)(c / (size_t)m.cellsX) + 0.5) * m.cellSize + 3.1 };
				double const middleB[2] = { m.originX + ((double)(n % (size_t)m.cellsX) + 0.5) * m.cellSize + 7.3, m.originZ + ((double)(n / (size_t)m.cellsX) + 0.5) * m.cellSize + 3.1 };
				int const stands = BetweenCells(polygons, buckets[c], buckets[n], middleA, middleB, std::min((double)m.groundY[c], (double)m.groundY[n]), &testsLeft, &untested, &steepMet);
				openWalled += stands == kAvPxUnderCoverWall ? 1 : 0;
				openDoored += stands == kAvPxUnderCoverDoor ? 1 : 0;
				openKerbed += stands == kAvPxUnderCoverKerb ? 1 : 0;
			}
		}

		// SHEETS BY FLOORS, laid and kept on every water level (this pass runs for water alone), unless the older two grounds are asked (-dev -rendercardtwogrounds,
		// card_material.h). They are read by the card's lists by the floors, by AvPxBuildUp_FloorSheets and what reads through it (the one surface, the flood's source,
		// the floors' neighbours), and by the eye's floors; each of them asks the two grounds' switch, or what the card's lists were laid by. What their lists hold is
		// said in the log (TellFloors). WHAT THEY COST, measured 2026-12-29 at 7dce99ecba (x64, the water's launch words, the roll pinned, four loads a level in the
		// order floors, two grounds, two grounds, floors): their kept lists hold 412 B a cell on Invasion and on Temple, the two stock levels whose maps the default
		// game takes (27.6 and 33.3 MB), and 262 and 212 B a cell on two custom levels of 45,144 and 102,600 cells (11.8 and 21.8 MB). The load's longest frame
		// grows by 0.7 to 2.7 s. Most of it is the one water surface's making (1.9 to 3.9 s, leaving out two loads the machine slowed); part of it is paid back by
		// the grounds a sheet the cut no longer lays (the cut's other work 0.7 to 2.3 s, against 1.8 to 3.7 s with the two grounds); this pass's own time grows from
		// 10 to 50 ms to 80 to 390 ms
		if (!AvPxCardTwoGrounds_Asked())
		{
			TellFloors(polygons, buckets, nothingUnder, firstFaceY, m, uneven, limit, has1, second, links);
		}
		else
		{
			LogString("AvPx floors: the sheets by floors are not made (-rendercardtwogrounds: the water lies on the older two grounds, and nothing reads the floors)");
		}

		underCover.made = found > 0;   // (with no second ground anywhere the table is the one sheet's own, and the card keeps one sheet)
		underCover.has1 = has1;
		underCover.ground1 = ground1;
		underCover.links = links;
		underCover.nothingUnder = nothingUnder;
		underCover.stopped = stopped;
		underCover.moreBelow = moreBelowAt;
		underCover.firstFaceY = firstFaceY;
		underCover.second = second;
		underCover.roomOver = roomOver;

		LogString("AvPx under cover: " + std::to_string(found) + " of " + std::to_string(cells)
			+ " cells have a second ground under the first face the sky's line met (" + std::to_string(underOpen) + " under open ground, " + std::to_string(found - underOpen)
			+ " under a face that is no open ground), the highest floor with " + std::to_string(kUnderCoverRoom) + " mm of room over it or, with none, with " + std::to_string(kUnderCoverLeastGap)
			+ " mm: " + std::to_string(rooms[0]) + " with under 2 m (" + std::to_string(lowRoom) + " of them under 1 m: the ground under a low beam), "
			+ std::to_string(rooms[1]) + " with 2 to 4 m, " + std::to_string(rooms[2]) + " with more; " + std::to_string(passedForRoom) + " cells passed a floor over for less room, "
			+ std::to_string(moreBelow) + " have another floor under the second (left out), " + std::to_string(crowded) + " had over " + std::to_string(kUnderCoverMostFaces)
			+ " faces over their middle (no second ground taken)");
		LogString("AvPx under cover: the neighbours: " + std::to_string(links.openPairs) + " pairs of open ground within the pipe's " + std::to_string((long long)limit) + " mm and "
			+ std::to_string(links.openFarPairs) + " past it (both as today), " + std::to_string(links.underPairs) + " pairs under cover, " + std::to_string(links.crossPairs)
			+ " between open ground and ground under cover (the ways in), " + std::to_string(links.openFarLost) + " far open pairs given up to those; stopped: "
			+ std::to_string(links.stoppedByWall) + " by a wall, " + std::to_string(links.stoppedByDoor) + " by a shut door's face; THE FALLS (a step past the limit with a ground under cover, paired all the same: water runs down it): "
			+ std::to_string(links.underFalls) + " of " + std::to_string(links.underPastLimit) + " steps under cover, " + std::to_string(links.fallsIn) + " from open ground in under a cover, "
			+ std::to_string(links.fallsOut) + " from under cover out to open ground, " + std::to_string(links.noHeadroom) + " refused for headroom (the low ground's cover not "
			+ std::to_string((long long)kAvPxUnderCoverHeadroom) + " mm over the open ground: a roof and what is under it); " + std::to_string(links.kerbsOver) + " made over something lower than " + std::to_string(kUnderCoverKerb) + " mm; "
			+ std::to_string(AvPxUnderCover_Alone(links, has1)) + " second grounds with no neighbour at all; " + std::to_string(kUnderCoverMostWallTests - testsLeft)
			+ " faces asked (" + std::to_string(untested) + " pairs past the most, read as walls); " + std::to_string(underCoverSteep)
			+ " pairs under cover crossed by a steep face that is no wall (it stops nothing); OPEN GROUND, counted only (today's rule asks for no wall): of the pairs within the limit "
			+ std::to_string(openWalled) + " have a wall between their middles, " + std::to_string(openDoored) + " a shut door's face, " + std::to_string(openKerbed) + " something low, "
			+ std::to_string(steepMet - underCoverSteep) + " a steep face; "
			+ std::to_string((Platform_Ticks() - started) * 1000 / std::max<int64_t>(1, Platform_TicksPerSecond())) + " ms");

		AvPxSnowProbePlace const &probe = AvPxSnowProbe();

		if (probe.set)
		{
			TellUnderCoverAt(underCover, m, (double)probe.x, (double)probe.z, "the probe");
		}
	}

	// ONE CELL OF THE MAP (2026-12-29: MakeTheMap's own loop, and the window's: RemakeWindow): the first face the sky's line meets over cell (cx, cz), and what the
	// map keeps of it: open ground with its ground's height and facing, and the level's floor it lies on (listed once in AvPxBuildUpFloors, by floorOf).
	// nothingUnder and firstFaceY get the line's answer for the cell; the counts are MakeTheMap's, for its log. The cell must be as a new map holds it (closed,
	// no floor) before it is asked
	void TopOfACell(std::vector<AlienWaysPolygon> const &polygons, std::vector<int> const &bucket, AvPxBuildUpModule &m, int cx, int cz, double lineStart, double yHigh,
		int count, std::map<int, int> &floorOf, std::vector<uint8_t> &nothingUnder, std::vector<float> &firstFaceY, long long &totalOpen, long long &leftToAnother,
		long long &noFloorNothing, int &floorsFromBelow, long long &lidsPassed, long long &steepCells)
	{
		size_t const c = (size_t)cz * (size_t)m.cellsX + (size_t)cx;
		double ground = 0.0;
		int16_t face[3];
		bool fromBelow = false;
		int k = -1;
		int const sky = SkyOfACell(polygons, bucket, m, cx, cz, lineStart, yHigh, count, &k, &ground, face, &fromBelow, &lidsPassed);

		if (sky == kSkyMeetsNothing)
		{
			noFloorNothing++;   // nothing under the sky here: outside the level's ground
			nothingUnder[c] = 1;
			return;
		}

		firstFaceY[c] = (float)ground;

		if (sky != kSkyMeetsGround)
		{
			leftToAnother++;   // a face in no weathered module's box
			return;
		}

		// A STEEP FACE (more than about 37 degrees: its facing's up part under 0.8) is no floor to lay snow on: the snow on it is the side snow, drawn on the
		// face itself (it is in the wall list, below). The cell still holds its depth, which the side snow reads; it gives the ground's drawing no floor
		if (face[1] > -kSteepUp)
		{
			m.open[c] = 1;
			m.groundY[c] = (int32_t)std::lround(ground);
			m.faceX[c] = face[0];
			m.faceY[c] = face[1];
			m.faceZ[c] = face[2];
			steepCells++;
			totalOpen++;
			return;
		}

		const std::map<int, int>::iterator known = floorOf.find(k);
		int entry;

		if (known != floorOf.end())
		{
			entry = known->second;
		}
		else
		{
			AlienWaysPolygon const &p = polygons[(size_t)k];
			AvPxBuildUpFloor f;
			f.module = 0;
			f.corners = std::min(p.corners, kAvPxBuildUpFloorMostCorners);

			for (int i = 0; i < kAvPxBuildUpFloorMostCorners; i++)
			{
				f.x[i] = i < f.corners ? p.x[i] : 0;
				f.y[i] = i < f.corners ? p.y[i] : 0;
				f.z[i] = i < f.corners ? p.z[i] : 0;
			}

			f.faceX = face[0];
			f.faceY = face[1];
			f.faceZ = face[2];
			f.cells = 0;
			f.door = p.door;   // a door's moving face at its shut place is a floor like any other while the door is shut; the card lets its water fall when it opens
			f.seenFromBelow = fromBelow ? 1 : 0;
			floorsFromBelow += fromBelow ? 1 : 0;
			entry = (int)AvPxBuildUpFloors.size();
			floorOf[k] = entry;
			AvPxBuildUpFloors.push_back(f);
		}

		AvPxBuildUpFloors[(size_t)entry].cells++;
		m.floor[c] = entry;
		m.open[c] = 1;
		m.groundY[c] = (int32_t)std::lround(ground);
		m.faceX[c] = face[0];
		m.faceY[c] = face[1];
		m.faceZ[c] = face[2];
		totalOpen++;
	}
}

// THE MAP, MADE IN ONE PLACE (piece 2 of the water's sheets plan, step 2a, 2026-12-27; water_map.cpp is its next place). Its parts were AvPxBuildUp_Make's, and are
// moved here in their order, line for line: the one map and the floors near its cells; the floors' outer edges (map work: the floors under cover, listed at its end,
// come after them, so none of their edges is an end of the snow); the fine open mask and its taper; the ground lists kept; the water's unevenness; the water under
// cover; the unevenness and the map kept (AvPxBuildUpModules). The snow's work, which ran between those parts, reads none of what they make after it and writes
// none of it, so it runs after them, as the proof says (T1, -renderwatermapsum: the same sums before and after on every level). In: the level's polygons with the
// doors shut, and the counters AvPxBuildUp_Make keeps for its log, by reference, under their own names. Out: the map in AvPxBuildUpModules, the floors in
// AvPxBuildUpFloors, the ground lists, and the numbers the snow reads after it (*made). False: no map, the log has said why, and AvPxBuildUp_Make returns
bool WaterMap::MakeTheMap(std::vector<AlienWaysPolygon> const &polygons, bool const doorsShut, long long const doorFacesListed, long long &totalOpen,
                          long long &leftToAnother, long long &noFloorNothing, int &floorsFromBelow, long long &lidsPassed, long long &steepCells,
                          std::map<int, int> &floorOf, std::vector<std::vector<std::vector<int> > > &allBuckets, std::vector<std::vector<uint8_t> > &allNothingUnder,
                          MapMade *made)
{
	// the settings this level was made with, and the outputs made afresh (the build-up cleared its own at its start)
	waterMaterial = made->waterMaterial;
	cardMaterialKind = made->cardMaterialKind;
	levelOwnFaces = made->levelFaces;
	moversFirst = made->moversFirst;
	floorsFrozen = AvPxSheetsFrozen();
	moverPartOf.clear();
	moverParts = 0;
	moverFirstPart.clear();
	relief.clear();
	underCover = UnderCoverKept();
	floorsKept = FloorsKept();

	// ONE MAP FOR THE WHOLE LEVEL (2026-12-22: the spots must run across two floors, and the build-up be one connected thing, not a map per module
	// with seams between them). World-aligned cells over every weathered module's x, z. Each cell holds the first face its line meets from the
	// level's sky, whichever module that face belongs to, when the face lies inside a weathered module's box: a floor, a roof's top, or the back of
	// a one-sided roof. The line is dropped 7.3 and 3.1 units off the cell's middle (no grid of the level's lines up with that), so it never falls
	// through the crack between two triangles of the ground
	int const count = AvPxRainModuleCount;
	long long xLow = 0, xHigh = 0, zLow = 0, zHigh = 0, yLow = 0, yHigh = 0;
	int weathered = 0;

	for (int r = 0; r < count; r++)
	{
		AvPxRainModule const &rain = AvPxRainModules[r];

		if (rain.xMax <= rain.xMin || rain.zMax <= rain.zMin || rain.yMax <= rain.yMin)
		{
			continue;
		}

		xLow = weathered ? std::min<long long>(xLow, rain.xMin) : rain.xMin;
		xHigh = weathered ? std::max<long long>(xHigh, rain.xMax) : rain.xMax;
		zLow = weathered ? std::min<long long>(zLow, rain.zMin) : rain.zMin;
		zHigh = weathered ? std::max<long long>(zHigh, rain.zMax) : rain.zMax;
		yLow = weathered ? std::min<long long>(yLow, rain.yMin) : rain.yMin;
		yHigh = weathered ? std::max<long long>(yHigh, rain.yMax) : rain.yMax;
		weathered++;
	}

	if (weathered == 0)
	{
		LogString("AvPx build-up: no map, as no module has weather");
		return false;
	}

	// the cells: 1 m, twice as wide each time until the map fits its cap (as the roof maps grow theirs), lined up with the world's own metres
	long long cell = kAvPxBuildUpCell, originX = 0, originZ = 0, cellsX = 0, cellsZ = 0;

	for (;;)
	{
		originX = (long long)std::floor((double)xLow / (double)cell) * cell;
		originZ = (long long)std::floor((double)zLow / (double)cell) * cell;
		cellsX = (xHigh - originX + cell - 1) / cell;
		cellsZ = (zHigh - originZ + cell - 1) / cell;

		if (cellsX * cellsZ <= kAvPxBuildUpMostCells || cell >= (1LL << 22))
		{
			break;
		}

		cell *= 2;
	}

	if (cellsX <= 0 || cellsZ <= 0 || cellsX * cellsZ > kAvPxBuildUpMostCells)
	{
		LogString("AvPx build-up: no map, as the weathered modules cover too wide a place");
		return false;
	}

	double const lineStart = AvPxRainSkyKnown ? (double)AvPxRainSky : (double)yLow;
	keptLineStart = lineStart;
	keptYHigh = (double)yHigh;
	kSnowSpread = std::min(0.2, kSnowSpreadAtAMetre * (1000.0 / (double)cell) * (1000.0 / (double)cell));
	size_t const cells = (size_t)(cellsX * cellsZ);
	AvPxBuildUpModule m;
	m.module = -1;   // the whole level
	m.cellsX = (int)cellsX;
	m.cellsZ = (int)cellsZ;
	m.originX = (int)originX;
	m.originZ = (int)originZ;
	m.cellSize = (int)cell;
	m.groundY.assign(cells, 0);
	m.faceX.assign(cells, 0);
	m.faceY.assign(cells, -1000);
	m.faceZ.assign(cells, 0);
	m.water.assign(cells, 0);
	m.snow.assign(cells, 0);
	m.open.assign(cells, 0);
	m.floor.assign(cells, -1);
	m.version = 1;
	m.changedX0 = 0;
	m.changedZ0 = 0;
	m.changedX1 = m.cellsX - 1;
	m.changedZ1 = m.cellsZ - 1;

	std::vector<std::vector<int> > buckets;
	long long nearCount = 0;

	if (!Bucket(polygons, m, &buckets, &nearCount))
	{
		LogString("AvPx build-up: no map, as the level's faces would fill more than " + std::to_string(kAvPxMapMostNearEntries)
			+ " places in the lists of the faces near each cell, the most a map holds (water_map_near.h)");
		return false;
	}

	LogString("AvPx build-up: the faces near each cell: " + std::to_string(nearCount) + " in all, of the most " + std::to_string(kAvPxMapMostNearEntries));
	std::vector<uint8_t> nothingUnder(cells, 0);
	std::vector<float> firstFaceY(cells, 0.0f);   // per cell: the height of the first face the sky's line met, open ground or not (the second ground is looked for under it: TellUnderCover)

	for (int cz = 0; cz < m.cellsZ; cz++)
	{
		for (int cx = 0; cx < m.cellsX; cx++)
		{
			TopOfACell(polygons, buckets[(size_t)cz * (size_t)m.cellsX + (size_t)cx], m, cx, cz, lineStart, (double)yHigh, count, floorOf, nothingUnder, firstFaceY, totalOpen,
				leftToAnother, noFloorNothing, floorsFromBelow, lidsPassed, steepCells);
		}
	}

	// EVERY FLOOR NEAR AN OPEN CELL, hit or not: a polygon narrower than a cell (a kerb, a strip between tiles) is often missed by the one line a
	// cell drops, and the drawing would leave it bare. Each floor-facing polygon whose plane, over an open cell's middle, lies within kNearFloor of
	// that cell's ground is listed too, with no cells of its own; its depth is read from the cells under it (AvPxBuildUp_DepthAt)
	double const kNearFloor = 600.0;
	int floorsNearOnly = 0;

	for (int cz = 0; cz < m.cellsZ; cz++)
	{
		for (int cx = 0; cx < m.cellsX; cx++)
		{
			size_t const c = (size_t)cz * (size_t)m.cellsX + (size_t)cx;

			if (!m.open[c])
			{
				continue;
			}

			double const x = m.originX + (cx + 0.5) * m.cellSize, z = m.originZ + (cz + 0.5) * m.cellSize;

			for (int k : buckets[c])
			{
				AlienWaysPolygon const &p = polygons[(size_t)k];

				if (p.invisible || AlienWays_KindOf(p.up) != kAlienWaysFloor || p.up < kSteepUp / 1000.0f || floorOf.count(k))
				{
					continue;
				}

				double n[3];
				FaceOf(p, n);

				if (std::fabs(n[1]) < 1e-6)
				{
					continue;
				}

				double const y = p.y[0] - (n[0] * (x - p.x[0]) + n[2] * (z - p.z[0])) / n[1];

				if (std::fabs(y - m.groundY[c]) > kNearFloor)
				{
					continue;
				}

				AvPxBuildUpFloor f;
				f.module = 0;
				f.corners = std::min(p.corners, kAvPxBuildUpFloorMostCorners);

				for (int i = 0; i < kAvPxBuildUpFloorMostCorners; i++)
				{
					f.x[i] = i < f.corners ? p.x[i] : 0;
					f.y[i] = i < f.corners ? p.y[i] : 0;
					f.z[i] = i < f.corners ? p.z[i] : 0;
				}

				double const s = n[1] > 0.0 ? -1.0 : 1.0;
				f.faceX = (int)std::lround(s * n[0] * 1000.0);
				f.faceY = (int)std::lround(s * n[1] * 1000.0);
				f.faceZ = (int)std::lround(s * n[2] * 1000.0);
				f.cells = 0;
				f.seenFromBelow = 0;
				floorOf[k] = (int)AvPxBuildUpFloors.size();
				AvPxBuildUpFloors.push_back(f);
				floorsNearOnly++;
			}
		}
	}

	// which doors' moving faces became floors with snow on them (a shut hatch's top), for the log: so every run says what state its doors were read in
	{
		long long doorFloors = 0;

		for (std::map<int, int>::const_iterator it = floorOf.begin(); it != floorOf.end(); ++it)
		{
			doorFloors += (it->first >= 0 && (size_t)it->first < polygons.size() && polygons[(size_t)it->first].door != 0) ? 1 : 0;
		}

		LogString(doorsShut
			? "AvPx build-up: the level read with its doors SHUT, as every door starts (the sky's list): " + std::to_string(polygons.size()) + " polygons, "
				+ std::to_string(doorFacesListed) + " of them doors' moving faces at their shut place, " + std::to_string(doorFloors) + " of those floors with snow on them; "
				"a door that opens later keeps its shut place in the build-up"
			: "AvPx build-up: the sky's list of the level with its doors shut was empty, so the doors are read as listed, OPEN (" + std::to_string(doorFacesListed)
				+ " door polygons): a shut hatch reads as a hole");
	}

	// THE FLOORS' OUTER EDGES (2026-12-22, for the snow as one mesh rounded at its rims): an edge of a listed floor is a SEAM when it lies along another
	// floor's edge (points a quarter, half and three quarters along it within 2 cm of one, across, and 5 cm in height: shared edges and T-joins alike),
	// and OUTER otherwise, where the snow really ends. Each floor keeps a flag per edge; the log says how many of each and how long
	{
		int64_t const edgesStarted = Platform_Ticks();
		struct Segment
		{
			double x0, y0, z0, x1, y1, z1;
			int floor;
		};

		std::vector<Segment> segments;
		double const gridCell = 2000.0;
		std::map<std::pair<long long, long long>, std::vector<int> > grid;   // the segments near each 2 m square

		for (size_t fi = 0; fi < AvPxBuildUpFloors.size(); fi++)
		{
			AvPxBuildUpFloor const &f = AvPxBuildUpFloors[fi];

			for (int i = 0; i < f.corners; i++)
			{
				int const j = (i + 1) % f.corners;
				Segment s = { (double)f.x[i], (double)f.y[i], (double)f.z[i], (double)f.x[j], (double)f.y[j], (double)f.z[j], (int)fi };
				int const k = (int)segments.size();
				segments.push_back(s);
				long long const gx0 = (long long)std::floor(std::min(s.x0, s.x1) / gridCell), gx1 = (long long)std::floor(std::max(s.x0, s.x1) / gridCell);
				long long const gz0 = (long long)std::floor(std::min(s.z0, s.z1) / gridCell), gz1 = (long long)std::floor(std::max(s.z0, s.z1) / gridCell);

				for (long long gz = gz0; gz <= gz1 && gz - gz0 < 64; gz++)
				{
					for (long long gx = gx0; gx <= gx1 && gx - gx0 < 64; gx++)
					{
						grid[std::make_pair(gx, gz)].push_back(k);
					}
				}
			}
		}

		// how far a point is from a segment, across (in x, z) and in height at the nearest place along it
		auto nearSegment = [](Segment const &s, double x, double y, double z) -> bool
		{
			double const dx = s.x1 - s.x0, dz = s.z1 - s.z0, length2 = dx * dx + dz * dz;

			if (length2 < 1.0)
			{
				return false;
			}

			double t = ((x - s.x0) * dx + (z - s.z0) * dz) / length2;
			t = t < 0.0 ? 0.0 : (t > 1.0 ? 1.0 : t);
			double const px = s.x0 + dx * t, pz = s.z0 + dz * t, py = s.y0 + (s.y1 - s.y0) * t;
			return (x - px) * (x - px) + (z - pz) * (z - pz) <= 20.0 * 20.0 && std::fabs(y - py) <= 50.0;
		};

		long long seams = 0, outers = 0;
		double seamLength = 0.0, outerLength = 0.0;
		size_t k = 0;   // the segments were listed floor by floor, edge by edge: k walks them in that order

		for (AvPxBuildUpFloor &f : AvPxBuildUpFloors)
		{
			for (int i = 0; i < kAvPxBuildUpFloorMostCorners; i++)
			{
				f.outer[i] = 0;
			}

			for (int i = 0; i < f.corners && k < segments.size(); i++, k++)
			{
				Segment const &s = segments[k];
				double const length = std::sqrt((s.x1 - s.x0) * (s.x1 - s.x0) + (s.z1 - s.z0) * (s.z1 - s.z0));
				bool shared = true;

				for (double t : { 0.25, 0.5, 0.75 })
				{
					double const x = s.x0 + (s.x1 - s.x0) * t, y = s.y0 + (s.y1 - s.y0) * t, z = s.z0 + (s.z1 - s.z0) * t;
					bool found = false;
					auto const at = grid.find(std::make_pair((long long)std::floor(x / gridCell), (long long)std::floor(z / gridCell)));

					if (at != grid.end())
					{
						for (int other : at->second)
						{
							if (segments[(size_t)other].floor != s.floor && nearSegment(segments[(size_t)other], x, y, z))
							{
								found = true;
								break;
							}
						}
					}

					shared = shared && found;
				}

				f.outer[i] = shared ? 0 : 1;
				(shared ? seams : outers)++;
				(shared ? seamLength : outerLength) += length;
			}
		}

		LogString("AvPx build-up: the floors' edges: " + std::to_string(seams + outers) + " in all (" + std::to_string((long long)((seamLength + outerLength) / 1000.0))
			+ " m), " + std::to_string(seams) + " seams along another floor (" + std::to_string((long long)(seamLength / 1000.0)) + " m), " + std::to_string(outers)
			+ " outer, where the snow ends (" + std::to_string((long long)(outerLength / 1000.0)) + " m); found in "
			+ std::to_string(1000.0 * (double)(Platform_Ticks() - edgesStarted) / (double)Platform_TicksPerSecond()) + " ms");
	}

	// THE FINE OPEN MASK (2026-12-22): each cell cut in fine x fine subcells (25 cm), each with its own sky line at its middle (a little off it, as the
	// cells' are), open where it meets a face inside a weathered module's box. The snow's edge follows it, so a diagonal roof's outline is no staircase
	// of whole cells. Made once; it moves no depth
	int const fine = 4;
	int64_t const fineStarted = Platform_Ticks();
	long long fineOpen = 0;
	m.fine = fine;
	m.openFine.assign(cells * (size_t)(fine * fine), 0);

	for (int cz = 0; cz < m.cellsZ; cz++)
	{
		for (int cx = 0; cx < m.cellsX; cx++)
		{
			size_t const c = (size_t)cz * (size_t)m.cellsX + (size_t)cx;

			for (int j = 0; j < fine; j++)
			{
				for (int i = 0; i < fine; i++)
				{
					double const x = m.originX + (cx + (i + 0.5) / fine) * m.cellSize + 1.3, z = m.originZ + (cz + (j + 0.5) / fine) * m.cellSize + 0.7;
					double ground = 0.0;
					int16_t face[3];
					bool fromBelow = false;
					long long lidsHere = 0;

					if (TopFaceAt(polygons, buckets[c], x, z, lineStart, (double)yHigh, &ground, face, &fromBelow, &lidsHere) < 0)
					{
						continue;
					}

					bool inside = false;

					for (int r = 0; r < count && !inside; r++)
					{
						AvPxRainModule const &rain = AvPxRainModules[r];
						inside = x >= rain.xMin && x <= rain.xMax && z >= rain.zMin && z <= rain.zMax && ground >= rain.yMin - 2.0 && ground <= rain.yMax + 2.0;
					}

					if (inside)
					{
						m.openFine[((size_t)cz * fine + j) * (size_t)m.cellsX * fine + (size_t)cx * fine + i] = 255;
						fineOpen++;
					}
				}
			}
		}
	}

	LogString("AvPx build-up: the fine open mask: " + std::to_string(fineOpen) + " of " + std::to_string(cells * (size_t)(fine * fine)) + " subcells of "
		+ std::to_string(m.cellSize / fine) + " units open, made in " + std::to_string(1000.0 * (double)(Platform_Ticks() - fineStarted) / (double)Platform_TicksPerSecond()) + " ms");

	// THE TAPER (2026-12-22, for the stencil cover): for every subcell of the fine mask, how far it lies from the nearest closed one, so the snow's
	// thickness can fall smoothly to nothing at every cover line. The mask itself is 0 or 1, and read at a triangle's corners it steps somewhere inside
	// the triangle, in teeth along a beam; a distance changes at most a subcell's width from one subcell to the next, so read the same way it never
	// steps. Two passes over the grid (a chamfer: each subcell takes its already-measured neighbours' distance plus the step to them, 1 subcell
	// straight or 1.414 across; within a few percent of the true distance), forward then back. Beyond the map counts as closed. The distance is
	// measured to the line between an open subcell and a closed one (half a subcell less than between their middles), and kept 0 to 255 over
	// kAvPxSnowTaper. Made once; it moves no depth
	{
		int64_t const taperStarted = Platform_Ticks();
		int const rowLength = m.cellsX * fine, rows = m.cellsZ * fine;
		size_t const subcells = (size_t)rowLength * (size_t)rows;
		float const unmeasured = 1.0e9f;
		std::vector<float> steps(subcells, unmeasured);   // in subcells, to the middle of the nearest closed one

		for (size_t s = 0; s < subcells; s++)
		{
			steps[s] = m.openFine[s] ? unmeasured : 0.0f;
		}

		// a subcell's neighbour, or beyond the map (closed: 0)
		auto stepsAt = [&](int x, int z) -> float
		{
			return x < 0 || z < 0 || x >= rowLength || z >= rows ? 0.0f : steps[(size_t)z * (size_t)rowLength + (size_t)x];
		};

		float const across = 1.41421356f;

		for (int z = 0; z < rows; z++)
		{
			for (int x = 0; x < rowLength; x++)
			{
				float &here = steps[(size_t)z * (size_t)rowLength + (size_t)x];
				here = std::min(here, std::min(std::min(stepsAt(x - 1, z) + 1.0f, stepsAt(x, z - 1) + 1.0f), std::min(stepsAt(x - 1, z - 1) + across, stepsAt(x + 1, z - 1) + across)));
			}
		}

		for (int z = rows - 1; z >= 0; z--)
		{
			for (int x = rowLength - 1; x >= 0; x--)
			{
				float &here = steps[(size_t)z * (size_t)rowLength + (size_t)x];
				here = std::min(here, std::min(std::min(stepsAt(x + 1, z) + 1.0f, stepsAt(x, z + 1) + 1.0f), std::min(stepsAt(x + 1, z + 1) + across, stepsAt(x - 1, z + 1) + across)));
			}
		}

		double const subMm = (double)m.cellSize / fine;
		long long tapered = 0;
		m.openTaper.assign(subcells, 0);

		for (size_t s = 0; s < subcells; s++)
		{
			double const toLine = steps[s] > 0.0f ? ((double)steps[s] - 0.5) * subMm : 0.0;   // to the cover line, not to the closed subcell's middle
			double const share = std::min(1.0, std::max(0.0, toLine / (double)kAvPxSnowTaper));
			m.openTaper[s] = (uint8_t)std::lround(255.0 * share);
			tapered += m.openFine[s] && share < 1.0 ? 1 : 0;
		}

		LogString("AvPx build-up: the taper (" + std::to_string(kAvPxSnowTaper) + " mm from every cover line): " + std::to_string(tapered)
			+ " open subcells thinned toward a cover line, made in " + std::to_string(1000.0 * (double)(Platform_Ticks() - taperStarted) / (double)Platform_TicksPerSecond()) + " ms");
	}

	allBuckets.push_back(std::move(buckets));
	keptNothingUnder = nothingUnder;
	keptFirstFaceY = firstFaceY;
	allNothingUnder.push_back(std::move(nothingUnder));

	// PUDDLES FIRST IN THE LOW PLACES (2026-12-22): the level's floors are flat at the scale of a puddle, so rain falling evenly would rise as one even
	// sheet. Each cell's ground has a small fixed unevenness for the water alone (a smooth world noise, bumps about 3 m and 1 m apart, -50 to +50
	// units; y grows down, so + is lower): the water runs into the small hollows first, and the puddles grow and join as it floods. It moves no
	// drawn ground and nothing else reads it
	std::vector<float> uneven(cells, 0.0f);

	for (int cz = 0; cz < m.cellsZ; cz++)
	{
		for (int cx = 0; cx < m.cellsX; cx++)
		{
			double const x = originX + (cx + 0.5) * (double)cell, z = originZ + (cz + 0.5) * (double)cell;
			double const n = 0.65 * Smooth01(x - 2311.0, z + 977.0, 3000.0) + 0.35 * Smooth01(x + 4561.0, z - 1213.0, 1000.0);
			uneven[(size_t)cz * (size_t)cellsX + (size_t)cx] = (float)((n - 0.5) * 100.0);
		}
	}

	// WATER UNDER COVER (FindUnderCover): with water on the card, each cell's second ground and the table of neighbours are worked out, kept for the card's inputs, and logged
	if (waterMaterial && !allBuckets.empty() && !allNothingUnder.empty())
	{
		std::vector<int> secondPolygon;

		FindUnderCover(polygons, allBuckets.back(), allNothingUnder.back(), firstFaceY, m, uneven, AvPxCardMaterial_Numbers(cardMaterialKind).pipeLimit, &secondPolygon);

		// THE FLOORS UNDER COVER ARE LISTED TOO, for water only: the polygons second grounds lie on (a room's floor, which no line from the sky ever met) join the
		// level's floors, and the one water surface lays every floor whole (avpx_rain_roofs_level.cpp MakeWaterSurface). With snow they are not listed, and snow's floors, their ends and their seams are what they were. A steep face is no floor to lay on, as under
		// the sky. Listed after the floors' edges were worked out: none of their edges is an end of the snow
		long long const kMostFloorsUnderCover = 65536;   // (Tao 3) past it the rest are not listed, counted
		long long listed = 0, alreadyFloors = 0, steepUnder = 0, pastTheMost = 0, listedBeside = 0, listedByFloors = 0;

		// lists the level's polygon k as a floor of the water's ground under cover, unless it is one already, too steep to lay on, or past the most. True when listed
		auto listFloorUnderCover = [&](int k, bool counted)
		{
			if (k < 0 || (size_t)k >= polygons.size())
			{
				return false;
			}

			if (floorOf.find(k) != floorOf.end())
			{
				alreadyFloors += counted ? 1 : 0;
				return false;
			}

			AlienWaysPolygon const &p = polygons[(size_t)k];
			double n[3];
			FaceOf(p, n);
			double const s = n[1] > 0.0 ? -1.0 : 1.0;

			if (p.corners < 3 || s * n[1] * 1000.0 > -(double)kSteepUp)
			{
				steepUnder += counted ? 1 : 0;
				return false;
			}

			if (listed + listedBeside + listedByFloors >= kMostFloorsUnderCover)
			{
				pastTheMost++;
				return false;
			}

			AvPxBuildUpFloor f = {};
			f.module = 0;
			f.corners = std::min(p.corners, kAvPxBuildUpFloorMostCorners);

			for (int i = 0; i < kAvPxBuildUpFloorMostCorners; i++)
			{
				f.x[i] = i < f.corners ? p.x[i] : 0;
				f.y[i] = i < f.corners ? p.y[i] : 0;
				f.z[i] = i < f.corners ? p.z[i] : 0;
			}

			f.faceX = (int)std::lround(s * n[0] * 1000.0);
			f.faceY = (int)std::lround(s * n[1] * 1000.0);
			f.faceZ = (int)std::lround(s * n[2] * 1000.0);
			floorOf[k] = (int)AvPxBuildUpFloors.size();
			AvPxBuildUpFloors.push_back(f);
			return true;
		};

		for (size_t c = 0; c < secondPolygon.size(); c++)
		{
			listed += listFloorUnderCover(secondPolygon[c], true) ? 1 : 0;
		}

		// AND THE OTHER FLOORS OF THE SAME GROUND IN EACH SUCH CELL (2026-12-23). A cell's second ground is ONE polygon, the one under the cell's middle. A stair has three or four treads to a cell, each a polygon of
		// its own: only the tread under the middle was a floor of the water's ground, so it alone was laid, one slab of water a metre, and the treads between were
		// bare. So every polygon looking up that lies in the cell under its first face, with its plane at the cell's middle within the ground builder's own "the
		// same ground" of the second ground (FloodSnow::kSameGround, the figure the sharing-out gives a part to the second sheet by), is listed too: the other
		// treads, the floor's other polygons a cell's middle misses. What comes with it, said: a thing's flat top that near the floor (a low crate, a kerb) is
		// such a floor too, and is wet with its cell's water
		std::vector<std::vector<int> > const &underBuckets = allBuckets.back();

		for (size_t c = 0; c < m.under.size() && c < underBuckets.size() && c < firstFaceY.size(); c++)
		{
			if (!m.under[c])
			{
				continue;
			}

			double const x = originX + ((double)(c % (size_t)cellsX) + 0.5) * (double)cell, z = originZ + ((double)(c / (size_t)cellsX) + 0.5) * (double)cell;
			double const low = originX + (double)(c % (size_t)cellsX) * (double)cell, lowZ = originZ + (double)(c / (size_t)cellsX) * (double)cell;

			for (int k : underBuckets[c])
			{
				if (k < 0 || (size_t)k >= polygons.size())
				{
					continue;
				}

				AlienWaysPolygon const &p = polygons[(size_t)k];

				if (p.invisible || AlienWays_KindOf(p.up) == kAlienWaysWall || IsNaN(p.up) || !(p.up > 0.0f) || p.corners < 3)
				{
					continue;   // as the second ground itself is chosen: a face looking up that the game draws
				}

				// it reaches into the cell's own square (its box does), and its plane at the cell's middle is the second ground's, under the first face
				double boxLow[2] = { (double)p.x[0], (double)p.z[0] }, boxHigh[2] = { (double)p.x[0], (double)p.z[0] };

				for (int i = 1; i < p.corners && i < kAlienWaysMostCorners; i++)
				{
					boxLow[0] = std::min(boxLow[0], (double)p.x[i]);
					boxHigh[0] = std::max(boxHigh[0], (double)p.x[i]);
					boxLow[1] = std::min(boxLow[1], (double)p.z[i]);
					boxHigh[1] = std::max(boxHigh[1], (double)p.z[i]);
				}

				if (boxHigh[0] <= low || boxLow[0] >= low + (double)cell || boxHigh[1] <= lowZ || boxLow[1] >= lowZ + (double)cell)
				{
					continue;
				}

				double n[3];
				FaceOf(p, n);

				if (std::fabs(n[1]) < 1e-6)
				{
					continue;
				}

				double const y = (double)p.y[0] - (n[0] * (x - (double)p.x[0]) + n[2] * (z - (double)p.z[0])) / n[1];

				if (!(std::fabs(y - (double)m.underY[c]) <= (double)FloodSnow::kSameGround) || y < (double)firstFaceY[c] + 2.0)
				{
					continue;
				}

				listedBeside += listFloorUnderCover(k, false) ? 1 : 0;
			}
		}

		// AND, WITH THE FLOORS (every water level but the older two grounds'), EVERY FLOOR THAT HOLDS A PLACE ON A LATER SHEET: a sheet a floor gives a floor its sheet whether or not
		// it is some cell's second ground, and the one water surface lays every listed floor. A floor that is only ever the third of its cells (a floor under the
		// room under the cover) would not be listed otherwise, and the surface would have no mesh of it, though the card held its water.
		// DECIDED HERE, BEFORE THE CARD'S LISTS ARE MADE (MakeCardInputs): if those are then refused, the card holds two sheets and the one water surface is not
		// laid, so no water is drawn. MakeCardInputs' log says when that happens
		bool const floorsByPlace = !AvPxCardTwoGrounds_Asked() && floorsKept.made && floorsKept.fits;

		for (int k : floorsByPlace ? floorsKept.underPolygons : std::vector<int>())
		{
			listedByFloors += listFloorUnderCover(k, false) ? 1 : 0;
		}

		LogString("AvPx under cover: the floors second grounds lie on: " + std::to_string(listed) + " listed for the water's ground under cover (no line from the sky met them), "
			+ std::to_string(alreadyFloors) + " cells on a floor already listed, " + std::to_string(steepUnder) + " on a face too steep to lay on, " + std::to_string(pastTheMost) + " past the most; and "
			+ std::to_string(listedBeside) + " more floors of the same ground in those cells that no cell's middle lies on (a stair's other treads, a floor's other polygons)"
			+ (floorsByPlace ? "; and " + std::to_string(listedByFloors) + " more that hold a place on a sheet after the first, of " + std::to_string(floorsKept.underPolygons.size())
				+ " such (a sheet a floor: a third floor, a deeper one)" : std::string("")));
	}

	relief.push_back(std::move(uneven));
	AvPxBuildUpModules.push_back(std::move(m));

	made->count = count;
	made->yLow = yLow;
	made->yHigh = yHigh;
	made->weathered = weathered;
	made->cell = cell;
	made->originX = originX;
	made->originZ = originZ;
	made->cellsX = cellsX;
	made->cellsZ = cellsZ;
	made->cells = cells;
	made->floorsNearOnly = floorsNearOnly;
	made->fine = fine;
	made->kSnowSpread = kSnowSpread;
	made->relief = std::move(relief);
	made->underCover = std::move(underCover);
	made->floorsKept = std::move(floorsKept);
	return true;
}

namespace
{
	// THE MAP'S LISTS ARE THE WINDOW'S OWN: one map, and every per-cell list of it and of the kept answers as long as its cells (the window's bounds are the caller's)
	bool MapListsWhole(AvPxBuildUpModule const &m, size_t cells)
	{
		return cells > 0 && m.open.size() == cells && m.groundY.size() == cells && m.faceX.size() == cells && m.faceY.size() == cells && m.faceZ.size() == cells
			&& m.floor.size() == cells && keptNothingUnder.size() == cells && keptFirstFaceY.size() == cells;
	}

	// THE LAST WINDOW PUT BACK as it was before it (windowUndo): its cells, each floor's count of cells, the floors' list and floorOf without the window's own
	// entries, the mover's floor entries, and the floors' making it replaced (when it got that far). The caller has checked the map's lists are whole
	void PutTheWindowBack(AvPxBuildUpModule &m, std::map<int, int> &floorOf)
	{
		WindowUndo &u = windowUndo;
		size_t i = 0;

		for (int cz = u.z0; cz <= u.z1; cz++)
		{
			for (int cx = u.x0; cx <= u.x1 && i < u.cells.size(); cx++, i++)
			{
				size_t const c = (size_t)cz * (size_t)m.cellsX + (size_t)cx;
				CellBefore const &b = u.cells[i];

				// (the floor the window gave it counts one cell less, the one it had one more: the reverse of the window's own counting)
				if (m.floor[c] >= 0 && (size_t)m.floor[c] < AvPxBuildUpFloors.size() && AvPxBuildUpFloors[(size_t)m.floor[c]].cells > 0)
				{
					AvPxBuildUpFloors[(size_t)m.floor[c]].cells--;
				}

				m.open[c] = b.open;
				m.groundY[c] = b.groundY;
				m.faceX[c] = b.face[0];
				m.faceY[c] = b.face[1];
				m.faceZ[c] = b.face[2];
				m.floor[c] = b.floor;
				keptNothingUnder[c] = b.nothingUnder;
				keptFirstFaceY[c] = b.firstFaceY;

				if (b.tookOne && b.floor >= 0 && (size_t)b.floor < u.floors && (size_t)b.floor < AvPxBuildUpFloors.size())
				{
					AvPxBuildUpFloors[(size_t)b.floor].cells++;
				}
			}
		}

		for (std::map<int, int>::iterator it = floorOf.begin(); it != floorOf.end();)
		{
			it = (it->second >= 0 && (size_t)it->second >= u.floors) ? floorOf.erase(it) : ++it;
		}

		if (AvPxBuildUpFloors.size() > u.floors)
		{
			AvPxBuildUpFloors.resize(u.floors);
		}

		for (std::pair<int, AvPxBuildUpFloor> const &entry : u.entries)
		{
			if (entry.first >= 0 && (size_t)entry.first < AvPxBuildUpFloors.size())
			{
				AvPxBuildUpFloors[(size_t)entry.first] = entry.second;
			}
		}

		if (u.makingKept)
		{
			floorsMaking = std::move(u.making);
		}

		windowUndo = WindowUndo();
	}
}

bool WaterMap::RemakeWindow(std::vector<AlienWaysPolygon> const &polygons, std::vector<std::vector<int> > const &buckets, int x0, int z0, int x1, int z1, int movedFirst,
                            int movedLast, std::map<int, int> &floorOf, std::vector<float> const &uneven, double limit, FloorsKept *floors)
{
	windowUndo = WindowUndo();   // (a window before this one is kept: only this one can be put back)

	if (!floors || AvPxBuildUpModules.size() != 1 || !floorsMaking.made)
	{
		return false;
	}

	AvPxBuildUpModule &m = AvPxBuildUpModules[0];
	size_t const cells = (size_t)(m.cellsX > 0 ? m.cellsX : 0) * (size_t)(m.cellsZ > 0 ? m.cellsZ : 0);

	if (!MapListsWhole(m, cells) || buckets.size() != cells || uneven.size() != cells || x0 < 0 || z0 < 0 || x1 >= m.cellsX || z1 >= m.cellsZ || x1 < x0 || z1 < z0
		|| movedFirst < 0 || movedLast < movedFirst || (size_t)movedLast > polygons.size())
	{
		return false;
	}

	// (a level whose whole making ran out of tests: a window asks the sides with an end in it with a budget of its own, so there it can differ from a whole make)
	if (floorsMaking.pastBudget > 0 && !pastBudgetSaid)
	{
		pastBudgetSaid = true;
		LogString("AvPx floors, a window made again: the whole map left " + std::to_string(floorsMaking.pastBudget) + " sides not asked for want of tests; a window asks the"
			" sides with an end in it with a budget of its own, so there it can differ from the whole map made again (said once)");
	}

	// WHAT IT CHANGES, KEPT FIRST, to put back on a refusal here or by UndoWindow: the window's cells, the floors' list's length, and below the mover's floor entries
	windowUndo.x0 = x0;
	windowUndo.z0 = z0;
	windowUndo.x1 = x1;
	windowUndo.z1 = z1;
	windowUndo.floors = AvPxBuildUpFloors.size();
	windowUndo.cells.reserve((size_t)(x1 - x0 + 1) * (size_t)(z1 - z0 + 1));

	for (int cz = z0; cz <= z1; cz++)
	{
		for (int cx = x0; cx <= x1; cx++)
		{
			size_t const c = (size_t)cz * (size_t)m.cellsX + (size_t)cx;
			CellBefore b;

			b.open = m.open[c];
			b.groundY = m.groundY[c];
			b.face[0] = m.faceX[c];
			b.face[1] = m.faceY[c];
			b.face[2] = m.faceZ[c];
			b.floor = m.floor[c];
			b.nothingUnder = keptNothingUnder[c];
			b.firstFaceY = keptFirstFaceY[c];
			windowUndo.cells.push_back(b);
		}
	}

	// THE MOVER'S FLOOR ENTRIES take its faces' corners and facing where they are now: an entry keeps the face's corners as it was listed (by TopOfACell, the
	// first time a cell landed on it), and the drawing and the snow read them
	for (int k = movedFirst; k < movedLast; k++)
	{
		auto const known = floorOf.find(k);

		if (known == floorOf.end() || known->second < 0 || (size_t)known->second >= AvPxBuildUpFloors.size())
		{
			continue;
		}

		AvPxBuildUpFloor &f = AvPxBuildUpFloors[(size_t)known->second];
		AlienWaysPolygon const &p = polygons[(size_t)k];
		double n[3];
		int16_t face[3];

		windowUndo.entries.push_back(std::pair<int, AvPxBuildUpFloor>(known->second, f));
		f.corners = std::min(p.corners, kAvPxBuildUpFloorMostCorners);

		for (int i = 0; i < kAvPxBuildUpFloorMostCorners; i++)
		{
			f.x[i] = i < f.corners ? p.x[i] : 0;
			f.y[i] = i < f.corners ? p.y[i] : 0;
			f.z[i] = i < f.corners ? p.z[i] : 0;
		}

		FaceOf(p, n);
		FacingUp(n, face);
		f.faceX = face[0];
		f.faceY = face[1];
		f.faceZ = face[2];
	}

	// THE WINDOW'S CELLS, each as a new map holds it, then asked again by MakeTheMap's own rule (its counts are its log's: kept here and let go)
	long long totalOpen = 0, leftToAnother = 0, noFloorNothing = 0, lidsPassed = 0, steepCells = 0;
	int floorsFromBelow = 0;

	size_t asked = 0;   // (the window's cells in the order they were kept)

	for (int cz = z0; cz <= z1; cz++)
	{
		for (int cx = x0; cx <= x1; cx++, asked++)
		{
			size_t const c = (size_t)cz * (size_t)m.cellsX + (size_t)cx;

			if (m.floor[c] >= 0 && (size_t)m.floor[c] < AvPxBuildUpFloors.size() && AvPxBuildUpFloors[(size_t)m.floor[c]].cells > 0)
			{
				AvPxBuildUpFloors[(size_t)m.floor[c]].cells--;
				if (asked < windowUndo.cells.size())
				{
					windowUndo.cells[asked].tookOne = true;
				}
			}

			m.open[c] = 0;
			m.groundY[c] = 0;
			m.faceX[c] = 0;
			m.faceY[c] = -1000;
			m.faceZ[c] = 0;
			m.floor[c] = -1;
			keptNothingUnder[c] = 0;
			keptFirstFaceY[c] = 0.0f;
			TopOfACell(polygons, buckets[c], m, cx, cz, keptLineStart, keptYHigh, AvPxRainModuleCount, floorOf, keptNothingUnder, keptFirstFaceY, totalOpen, leftToAnother,
				noFloorNothing, floorsFromBelow, lidsPassed, steepCells);
		}
	}

	// THE FLOORS, made again over the whole map from the window's places and every other cell's kept ones (TellFloors' window mode: it says nothing). The two
	// grounds' second ground and table, which it only counts against for its log, are given as none
	std::vector<uint8_t> const noSecond(cells, 0);
	std::vector<float> const noHeight(cells, 0.0f);
	AvPxUnderCoverLinks noTable;
	FloorsWindow const window = { x0, z0, x1, z1 };

	noTable.next.assign(cells * 8u, -1);
	floorsWindow = &window;
	TellFloors(polygons, buckets, keptNothingUnder, keptFirstFaceY, m, uneven, limit, noSecond, noHeight, noTable);
	floorsWindow = nullptr;

	if (!floorsKept.made)
	{
		PutTheWindowBack(m, floorOf);
		return false;
	}

	windowUndo.kept = true;
	*floors = std::move(floorsKept);
	floorsKept = FloorsKept();
	return true;
}

bool WaterMap::UndoWindow(std::map<int, int> &floorOf)
{
	if (!windowUndo.kept || AvPxBuildUpModules.size() != 1)
	{
		return false;
	}

	AvPxBuildUpModule &m = AvPxBuildUpModules[0];
	size_t const cells = (size_t)(m.cellsX > 0 ? m.cellsX : 0) * (size_t)(m.cellsZ > 0 ? m.cellsZ : 0);

	if (!MapListsWhole(m, cells) || windowUndo.x0 < 0 || windowUndo.z0 < 0 || windowUndo.x1 >= m.cellsX || windowUndo.z1 >= m.cellsZ
		|| windowUndo.cells.size() != (size_t)(windowUndo.x1 - windowUndo.x0 + 1) * (size_t)(windowUndo.z1 - windowUndo.z0 + 1))
	{
		windowUndo = WindowUndo();
		return false;
	}

	PutTheWindowBack(m, floorOf);
	return true;
}

void WaterMap::KeepWindow()
{
	windowUndo = WindowUndo();
}

std::vector<uint8_t> const &WaterMap::KeptNothingUnder()
{
	return keptNothingUnder;
}

bool &WaterMap::FloorsLaidTogether()
{
	static bool together = false;
	return together;
}

long long WaterMap::LetGo()
{
	long long bytes = (long long)keptNothingUnder.capacity() * (long long)sizeof(uint8_t) + (long long)keptFirstFaceY.capacity() * (long long)sizeof(float);

	for (std::vector<AvPxSheetsPlace> const &places : floorsMaking.placesOf)
	{
		bytes += (long long)places.capacity() * (long long)sizeof(AvPxSheetsPlace);
	}

	bytes += (long long)floorsMaking.squareOf.capacity() * (long long)sizeof(AvPxSheetsFace) + (long long)floorsMaking.hasSquare.capacity()
		+ (long long)floorsMaking.asked.size() * (long long)(sizeof(SideAskedKey) + sizeof(SideAsked));
	floorsMaking = FloorsMaking();
	windowUndo = WindowUndo();
	pastBudgetSaid = false;
	std::vector<uint8_t>().swap(keptNothingUnder);
	std::vector<float>().swap(keptFirstFaceY);
	keptLineStart = 0.0;
	keptYHigh = 0.0;
	levelOwnFaces = (size_t)-1;

	for (std::vector<AvPxSheetsNamed> const &named : floorsFrozen.ofCell)
	{
		bytes += (long long)named.capacity() * (long long)sizeof(AvPxSheetsNamed);
	}

	floorsFrozen = AvPxSheetsFrozen();
	std::vector<int>().swap(moverPartOf);
	std::vector<size_t>().swap(moversFirst);
	std::vector<int>().swap(moverFirstPart);
	moverParts = 0;
	return bytes;
}

int WaterMap::MoverOfPart(int part, std::vector<int> const &bucket)
{
	if (!floorsFrozen.made || part < floorsFrozen.parts)
	{
		return -1;
	}

	int const among = part - floorsFrozen.parts;

	if (among < moverParts)
	{
		// (the last mover whose parts start at or before it)
		return (int)(std::upper_bound(moverFirstPart.begin(), moverFirstPart.end(), among) - moverFirstPart.begin()) - 1;
	}

	int nearest = -1;

	for (int const k : bucket)
	{
		if (k >= 0 && (size_t)k >= levelOwnFaces)
		{
			int const mover = (int)(std::upper_bound(moversFirst.begin(), moversFirst.end(), (size_t)k) - moversFirst.begin()) - 1;

			nearest = (nearest < 0 || mover < nearest) ? mover : nearest;
		}
	}

	return nearest;
}
