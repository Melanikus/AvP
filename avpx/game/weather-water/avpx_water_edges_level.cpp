// avpx_water_edges_level.cpp: the game's half of the water's edges, made when a level starts, from the loaded level.
//
// WHAT IT IS FOR. The rule that works out where a water surface meets the walls, the roofs and the rooms (avpx_water_edges.cpp) has no game state,
// so something has to hand it the game's facts: the water surfaces, the level's polygons as the alien ways list them, the doors in their shut
// places and the level's sky. This file does that once at a level's start, keeps the answers for the drawing (AvPxWaterEdgesMade), plans the
// water's stream from them (AvPxWater_PlanStream) and writes one log line a surface, so that a run shows what was made. A level whose polygons
// cannot be listed gets no edges, and its water is drawn as if it had no walls. READ FIRST: AvPxWater_BuildEdges.

#include "3dc.h"
#include "module.h"
#include "logstring.h"

#include "alien_ways_level.h"
#include "alien_ways_map.h"
#include "avpx_data.h"
#include "avpx_rain_doors.h"
#include "avpx_water_edges.h"
#include "avpx_water_stream.h"

#include "platform_time.h"   // Platform_Ticks: the log's time

#include <math.h>
#include <stdio.h>

#include <map>
#include <string>

// The level's edges: one AvPxWaterEdges for each water surface, in the surfaces' order. Made at a level's start by AvPxWater_BuildEdges (which empties
// it first); read by the stream's plan and the drawing.
std::vector<AvPxWaterEdges> AvPxWaterEdgesMade;
// Whether -renderwaterdump was asked (winmain.cpp, a test build's look): then each surface's lines, calm and rooms are also written to the log.
bool AvPxWaterEdges_DumpAsked = false;

// Helpers of the level's part, private to this file: a clock reading, the hex rows and the picture of the doors' columns for the dump.
namespace
{
	// Milliseconds from the tick count started to now, given the ticks in a second.
	double WaterMsSince(int64_t const started, int64_t const perSecond)
	{
		int64_t ended;

		ended = Platform_Ticks();
		return 1000.0 * (double)(ended - started) / (double)perSecond;
	}

	// A list of bytes as two hex digits each, for the dump
	std::string WaterHexRow(unsigned char const *bytes, size_t count)
	{
		static char const digits[] = "0123456789abcdef";
		std::string row;

		row.reserve(count * 2);

		for (size_t k = 0; k < count; k++)
		{
			row += digits[bytes[k] >> 4];
			row += digits[bytes[k] & 15];
		}

		return row;
	}

	// THE DOORS' COLUMNS (the dump only): whether polygon p lies over (x, z), seen from above, and its height there (*y). One standing on its edge (a
	// wall) lies over nothing. Its corners are checked first (Tao 3)
	bool WaterOver(AlienWaysPolygon const &p, double x, double z, double *y)
	{
		if (p.corners < 3 || p.corners > kAlienWaysMostCorners)
		{
			return false;
		}

		// its plane (Newell's sums), and whether (x, z) is inside its outline seen from above: a line from it towards +x crosses the outline an odd
		// number of times
		double nx = 0.0, ny = 0.0, nz = 0.0;
		bool inside = false;

		for (int c = 0; c < p.corners; c++)
		{
			int const d = (c + 1) % p.corners;
			double const xc = p.x[c], yc = p.y[c], zc = p.z[c], xd = p.x[d], yd = p.y[d], zd = p.z[d];

			nx += (yc - yd) * (zc + zd);
			ny += (zc - zd) * (xc + xd);
			nz += (xc - xd) * (yc + yd);

			if ((zc > z) != (zd > z) && x < xc + (z - zc) * (xd - xc) / (zd - zc))
			{
				inside = !inside;
			}
		}

		double const size = sqrt(nx * nx + ny * ny + nz * nz);

		if (!inside || size <= 0.0 || fabs(ny) < 1e-3 * size)
		{
			return false;
		}

		*y = p.y[0] - (nx * (x - p.x[0]) + nz * (z - p.z[0])) / ny;
		return true;
	}

	// THE DUMP (-renderwaterdump, a test build's look: winmain.cpp): everything one surface's edges hold, in the log, one item a line, for a picture
	// made from the log after the run. Its lines start "AvPx water dump: <surface> "
	void WaterDump(int s, AvPxWaterEdges const &e, std::vector<AlienWaysPolygon> const &polygons, std::vector<AlienWaysPolygon> const &doorFaces)
	{
		std::string const head = "AvPx water dump: " + std::to_string(s) + " ";
		char text[400];

		LogString(head + "area " + std::to_string(e.area.xMin) + " " + std::to_string(e.area.zMin) + " " + std::to_string(e.area.xMax) + " " +
		          std::to_string(e.area.zMax) + " " + std::to_string(e.area.y) + " " + std::to_string(e.area.square));

		for (size_t l = 0; l < e.cut.lines.size(); l++)
		{
			AvPxWaterEdgeLine const &line = e.cut.lines[l];

			snprintf(text, sizeof(text), "line %d %.1f %.1f %.1f %.1f %.4f %.4f %.4f %.3f %d %d %d %d", (int)l, line.x0, line.z0, line.x1, line.z1, line.facing[0],
			         line.facing[1], line.facing[2], line.runPerRise, line.door, line.invisible ? 1 : 0, line.eitherSide ? 1 : 0, line.polygon);
			LogString(head + text);
		}

		// the doors' faces where they stand shut, met with the still water: the rooms' only (the same fields, door the door's number)
		for (size_t l = 0; l < e.doorLines.size(); l++)
		{
			AvPxWaterEdgeLine const &line = e.doorLines[l];

			snprintf(text, sizeof(text), "doorline %d %.1f %.1f %.1f %.1f %.4f %.4f %.4f %.3f %d %d %d %d", (int)l, line.x0, line.z0, line.x1, line.z1,
			         line.facing[0], line.facing[1], line.facing[2], line.runPerRise, line.door, line.invisible ? 1 : 0, line.eitherSide ? 1 : 0, line.polygon);
			LogString(head + text);
		}

		LogString(head + "calm " + std::to_string(e.calm.cell) + " " + std::to_string(e.calm.cellsX) + " " + std::to_string(e.calm.cellsZ) + " " +
		          std::to_string(e.calm.x0) + " " + std::to_string(e.calm.z0));

		for (int j = 0; j < e.calm.cellsZ && e.calm.calm.size() == (size_t)e.calm.cellsX * (size_t)e.calm.cellsZ; j++)
		{
			LogString(head + "calmrow " + std::to_string(j) + " " + WaterHexRow(&e.calm.calm[(size_t)j * (size_t)e.calm.cellsX], (size_t)e.calm.cellsX));
		}

		LogString(head + "rooms " + std::to_string(e.rooms.spacing) + " " + std::to_string(e.rooms.cornersX) + " " + std::to_string(e.rooms.cornersZ) + " " +
		          std::to_string(e.rooms.rooms) + " " + (e.rooms.tooMany ? "1" : "0") + " " + std::to_string(e.rooms.outside) + " " +
		          std::to_string(e.rooms.narrow) + " " + std::to_string(e.rooms.gap) + " " + std::to_string(e.rooms.wallRooms) + " " +
		          std::to_string(e.rooms.shutByDoors));

		for (int j = 0; j < e.rooms.cornersZ && e.rooms.room.size() == (size_t)e.rooms.cornersX * (size_t)e.rooms.cornersZ; j++)
		{
			LogString(head + "roomrow " + std::to_string(j) + " " + WaterHexRow(&e.rooms.room[(size_t)j * (size_t)e.rooms.cornersX], (size_t)e.rooms.cornersX));
		}

		// THE DOORS' COLUMNS: for each door with faces where it stands shut, the middle of those faces seen from above (of their box), when it lies on
		// the surface's rectangle; then every polygon of the level's list ("level", the doors as it holds them) and every shut face ("shut") over that
		// place, with its height there. A drawn face above the water there (a y below the surface's) would cover it. At most 64 doors, 64 polygons each
		std::map<int, std::vector<double> > middles;

		for (AlienWaysPolygon const &p : doorFaces)
		{
			for (int c = 0; c < p.corners && c < kAlienWaysMostCorners; c++)
			{
				std::vector<double> &box = middles[p.door];

				if (box.empty())
				{
					box = { (double)p.x[c], (double)p.z[c], (double)p.x[c], (double)p.z[c] };
				}

				box[0] = p.x[c] < box[0] ? p.x[c] : box[0];
				box[1] = p.z[c] < box[1] ? p.z[c] : box[1];
				box[2] = p.x[c] > box[2] ? p.x[c] : box[2];
				box[3] = p.z[c] > box[3] ? p.z[c] : box[3];
			}
		}

		int doorsDumped = 0;

		for (auto const &door : middles)
		{
			double const x = (door.second[0] + door.second[2]) / 2.0, z = (door.second[1] + door.second[3]) / 2.0;

			if (x < e.area.xMin || x > e.area.xMax || z < e.area.zMin || z > e.area.zMax || ++doorsDumped > 64)
			{
				continue;
			}

			int found = 0;

			for (int list = 0; list < 2; list++)
			{
				std::vector<AlienWaysPolygon> const &from = list == 0 ? polygons : doorFaces;

				for (size_t k = 0; k < from.size() && found < 64; k++)
				{
					double y = 0.0;

					if (WaterOver(from[k], x, z, &y))
					{
						snprintf(text, sizeof(text), "column %d %.0f %.0f %s %d %.1f %d %d", door.first, x, z, list == 0 ? "level" : "shut", (int)k, y,
						         from[k].invisible, from[k].door);
						LogString(head + text);
						found++;
					}
				}
			}
		}
	}
}

// At a level's start (game.cpp, right after the rain's roof maps): works out the edges of every water surface (at most kAvPxWaterMostSurfaces) from
// the loaded level and keeps them in AvPxWaterEdgesMade. It lists the level's polygons, finds the doors' moving faces at their shut places and the
// level's sky, calls AvPxWaterEdges_Make for each surface and logs one line a surface. A level whose polygons cannot be listed gets none, with a log line.
void AvPxWater_BuildEdges()
{
	AvPxWaterEdgesMade.clear();

	int const count = AvPxWaterSurfaceCount < 0 ? 0 : (AvPxWaterSurfaceCount < kAvPxWaterMostSurfaces ? AvPxWaterSurfaceCount : kAvPxWaterMostSurfaces);

	if (count == 0)
	{
		return;
	}

	int64_t perSecond, started;
	perSecond = Platform_TicksPerSecond();
	started = Platform_Ticks();

	std::vector<AlienWaysPolygon> polygons;
	std::vector<AlienWaysRange> modules;
	std::vector<AlienWaysLevelDoor> doors;
	AlienWaysLevelCounts counts;
	char const *const why = AlienWaysLevel_List(&polygons, &modules, &doors, &counts);
	double const listMs = WaterMsSince(started, perSecond);

	if (why)
	{
		LogString(std::string("AvPx water: no edges, as the level's polygons can't be listed (") + why + "): its waves run up to every wall, and its rings pass them");
		return;
	}

	// THE DOORS' FACES WHERE THEY STAND SHUT, for the rooms (a door counted shut: avpx_water_edges.h (c)): the faces whose corners differ between a
	// door's open and shut frames, at their shut place, read by the rain's reader (avpx_rain_doors.h; its own log lines say "AvPx rain"), each with its
	// door's number in the listing (its place in doors, from 1)
	std::vector<AlienWaysPolygon> doorFaces;
	int doorsWithFaces = 0;

	for (size_t d = 0; d < doors.size(); d++)
	{
		int openShape = 0, shutShape = 0;
		std::vector<bool> moving;

		if (!AvPxRainDoors_MovingPolygonsOf(doors[d].module, &openShape, &shutShape, &moving))
		{
			continue;
		}

		size_t const before = doorFaces.size();

		AlienWaysLevel_ModuleShapePolygons(doors[d].module, shutShape, &moving, &doorFaces);

		for (size_t p = before; p < doorFaces.size(); p++)
		{
			doorFaces[p].door = (int)d + 1;
		}

		doorsWithFaces += doorFaces.size() > before ? 1 : 0;
	}

	// THE LEVEL'S SKY, worked out as the rain's roof maps work it out (avpx_rain_roofs_level.cpp, which does it only in a level with rain): the highest
	// module top of the scene (the smallest y: y grows down), the infinite module left out, held to AvPx's bound on a place. The scene's list of modules
	// ends at a null, as the level's loader writes it (projload.cpp) and the game walks it (module.cpp)
	long long sky = 0;
	bool haveSky = false;
	MODULE **const scene = MainSceneArray[0] ? MainSceneArray[0]->sm_marray : 0;

	for (int m = 0; scene && scene[m]; m++)
	{
		MODULE const *const module = scene[m];

		if (module->m_flags & m_flag_infinite)
		{
			continue;
		}

		long long const top = (long long)module->m_world.vy + module->m_miny;

		if (top >= -kAvPxRoofFarthest && top <= kAvPxRoofFarthest && (!haveSky || top < sky))
		{
			sky = top;
			haveSky = true;
		}
	}

	// no sky (no module with a top): the lines start at most kAvPxRoofMostSky above the water, as AvPxRoofs_Make holds them (worked out in 64 bits, and
	// held to AvPx's bound: a height past it makes no calm anyway)
	AvPxWaterEdgesMade.assign((size_t)count, AvPxWaterEdges());

	for (int s = 0; s < count; s++)
	{
		AvPxWaterSurface const &surface = AvPxWaterSurfaces[s];
		AvPxWaterArea area;

		area.xMin = surface.xMin;
		area.zMin = surface.zMin;
		area.xMax = surface.xMax;
		area.zMax = surface.zMax;
		area.y = surface.y;
		area.square = surface.square;

		started = Platform_Ticks();

		AvPxWaterEdges &e = AvPxWaterEdgesMade[(size_t)s];
		long long const noSky = (long long)area.y - kAvPxRoofMostSky;

		// the surface's modules' boxes seen from above (avpx_data.h: the modules it lies in), from their own numbers in 64 bits
		std::vector<AvPxWaterBox> boxes;

		for (struct module const *m : surface.modules)
		{
			if (!m)
			{
				continue;
			}

			AvPxWaterBox box;

			box.xMin = (long long)m->m_world.vx + m->m_minx;
			box.zMin = (long long)m->m_world.vz + m->m_minz;
			box.xMax = (long long)m->m_world.vx + m->m_maxx;
			box.zMax = (long long)m->m_world.vz + m->m_maxz;
			boxes.push_back(box);
		}

		AvPxWaterLevelCuts level;

		level.doorFaces = &doorFaces;
		level.modules = &boxes;
		level.gap = kAvPxWaterRoomGap;
		AvPxWaterEdges_Make(polygons, area, haveSky ? (int)sky : (noSky < -kAvPxRoofFarthest ? -kAvPxRoofFarthest : (int)noSky), &e, level);

		double const makeMs = WaterMsSince(started, perSecond);

		LogString("AvPx water: surface " + std::to_string(s) + " (x " + std::to_string(area.xMin) + " to " + std::to_string(area.xMax) + ", z " +
		          std::to_string(area.zMin) + " to " + std::to_string(area.zMax) + ", at y " + std::to_string(area.y) + "): its edges from " +
		          std::to_string(polygons.size()) + " of the level's polygons (listed in " + std::to_string(listMs) + " ms), made in " + std::to_string(makeMs) +
		          " ms. THE CUT: " + std::to_string(e.cut.lines.size()) + " lines where a polygon crosses the still water (" + std::to_string(e.cut.counts.doors) +
		          " of doors, " + std::to_string(e.cut.counts.invisible) + " of polygons never drawn, " + std::to_string(e.cut.counts.eitherSide) +
		          " with no facing stored), " + std::to_string(e.cut.counts.touching) + " polygons only touching it, " + std::to_string(e.cut.counts.passedOver) +
		          " passed over (corners), " + std::to_string(e.cut.counts.pastCap) + " past the cap of " + std::to_string(kAvPxWaterEdgeMostLines) +
		          "; buckets of " + std::to_string(e.cut.bucket) + " units. THE CALM: " + std::to_string(e.calm.cellsX) + " x " + std::to_string(e.calm.cellsZ) +
		          " cells of " + std::to_string(e.calm.cell) + " units, " + std::to_string(e.calm.open) + " open to the sky (from y " +
		          std::to_string(haveSky ? sky : 0LL) + "), " + std::to_string(e.calm.covered) + " covered (" +
		          std::to_string(e.calm.coveredByDoors) + " by a door's face where it stands shut, and by nothing else); " +
		          (e.calm.band > 0 ? "the band " + std::to_string(e.calm.band) + " units wide, round " + std::to_string(e.calm.bandShut) +
		                                 " links shut by drawn lines (" + std::to_string(e.calm.bandTests) + " steps of work)"
		                           : "the old rule, no band (" + std::to_string(e.calm.bandTests) + " steps of work, the cap is " +
		                                 std::to_string(kAvPxWaterRoomMostTests) + ")") +
		          ". THE ROOMS: " +
		          (e.rooms.spacing <= 0 ? std::string("none made (") + std::to_string(e.rooms.tests) + " steps of work, the cap is " +
		                                      std::to_string(kAvPxWaterRoomMostTests) + ")"
		                                : std::to_string(e.rooms.rooms) + " over " + std::to_string(e.rooms.cornersX) + " x " + std::to_string(e.rooms.cornersZ) +
		                                      " corners every " + std::to_string(e.rooms.spacing) + " units (and " + std::to_string(e.rooms.alone) +
		                                      " corners walled in alone, four lines round each, in no room; " + std::to_string(e.rooms.single) +
		                                      " of the rooms a single corner not walled in; " + std::to_string(e.rooms.wallRooms) + " by the walls and the shut doors alone, before the gaps), " +
		                                      std::to_string(e.rooms.shut) + " links shut (" + std::to_string(e.rooms.shutByDoors) + " by a shut door alone: " +
		                                      std::to_string(e.doorLines.size()) + " lines from " + std::to_string(doorFaces.size()) + " shut faces of " +
		                                      std::to_string(doorsWithFaces) + " doors), " + std::to_string(e.rooms.outside) + " corners in none of its " +
		                                      std::to_string(boxes.size()) + " modules, " + std::to_string(e.rooms.narrow) + " nearer a line than half the gap of " +
		                                      std::to_string(e.rooms.gap) + " units; " + std::to_string(e.rooms.tests) + " steps of work" +
		                                      (e.rooms.tooMany ? ", past " + std::to_string(kAvPxWaterMostRooms) + ": every corner in a room is room 0 (one walled in alone stays in none), rings aren't cut"
		                                                       : std::string())));

		if (AvPxWaterEdges_DumpAsked)
		{
			WaterDump(s, e, polygons, doorFaces);
		}
	}
}

// THE STREAM'S PLAN (avpx_water_stream.h), made right after the edges at the level's start (game.cpp): which buffer each tile of each surface reads,
// and one log line saying how many tiles have a buffer of their own, how many share one, how many read the neutral one (and how many of those are past
// a cap), and what the buffers take on the card
// The plan itself (written at a level's start, read by the card) and how many plans have been made, so the card knows a new one from the last.
AvPxWaterStreamPlan AvPxWaterStreamPlanMade;
long long AvPxWaterStreamPlanCount = 0;

// Surface s as the card draws it (its rectangle, square and tile counts), or all 0 for a surface number outside the level's (below 0, at the surface
// count or at kAvPxWaterMostSurfaces).
AvPxWaterStreamSurface AvPxWater_StreamSurfaceOf(int s)
{
	AvPxWaterStreamSurface drawn;

	if (s < 0 || s >= AvPxWaterSurfaceCount || s >= kAvPxWaterMostSurfaces)
	{
		return drawn;
	}

	AvPxWaterSurface const &surface = AvPxWaterSurfaces[s];

	drawn.xMin = surface.xMin;
	drawn.zMin = surface.zMin;
	drawn.xMax = surface.xMax;
	drawn.zMax = surface.zMax;
	drawn.square = surface.square;
	drawn.tilesX = surface.tilesX;
	drawn.tilesZ = surface.tilesZ;
	return drawn;
}

// At a level's start, right after the edges: plans which tile of each surface reads which buffer (AvPxWaterStream_Plan) and writes one log line with the
// counts; nothing is said for a level with no water.
void AvPxWater_PlanStream()
{
	int const count = AvPxWaterSurfaceCount < 0 ? 0 : (AvPxWaterSurfaceCount < kAvPxWaterMostSurfaces ? AvPxWaterSurfaceCount : kAvPxWaterMostSurfaces);
	std::vector<AvPxWaterStreamSurface> surfaces;
	int64_t perSecond, started;

	perSecond = Platform_TicksPerSecond();
	started = Platform_Ticks();

	for (int s = 0; s < count; s++)
	{
		surfaces.push_back(AvPxWater_StreamSurfaceOf(s));
	}

	AvPxWaterStream_Plan(AvPxWaterEdgesMade, surfaces, &AvPxWaterStreamPlanMade);
	AvPxWaterStreamPlanCount++;

	if (count == 0)
	{
		return;   // no water: nothing to say
	}

	AvPxWaterStreamPlan const &plan = AvPxWaterStreamPlanMade;
	long long const bytes = (long long)plan.buffers.size() * kAvPxWaterStreamCorners * (long long)sizeof(AvPxWaterCorner);

	LogString("AvPx water stream: " + std::to_string(plan.tiles) + " tiles of " + std::to_string(count) + " surfaces, planned in " +
	          std::to_string(WaterMsSince(started, perSecond)) + " ms: " + std::to_string(plan.own) + " with a buffer of their own (at most " +
	          std::to_string(kAvPxWaterStreamMostOwn) + "), " + std::to_string(plan.sharing) + " sharing one (" + std::to_string(plan.outside) +
	          " of them wholly in no module or walled in alone), " + std::to_string(plan.neutral) + " reading the neutral one, the water as it was (" + std::to_string(plan.pastCap) +
	          " of them past a cap); " + std::to_string(plan.buffers.size()) + " buffers of " + std::to_string(kAvPxWaterStreamCorners) + " corners, " +
	          std::to_string(bytes / 1024) + " KB on the card");
}
