// See avpx_rain_roofs.h: the roof maps of THE LEVEL THAT'S LOADED, made at its start: the part that reads the game (its raining modules, the level's
// polygons as the alien ways list them) and writes the log. The rule itself, with no game state, is avpx_rain_roofs.cpp, so a unit test can reach it.
// Written 2026-11-29 by Melanikus (Drake) for the AvP port.

#include "game_clock.h"   // the game's one clock (added 2026-12-03 for the AvP port)
#include "3dc.h"
#include "module.h"
#include "logString.h"

#include "alien_ways_level.h"
#include "alien_ways_map.h"
#include "avpx_data.h"
#include "avpx_rain_doors.h"
#include "avpx_rain_roofs.h"

#include <windows.h>   // QueryPerformanceCounter: the log's time

#include <string>

std::vector<AvPxRoofMap> AvPxRainRoofs;
long long AvPxRainSky = 0;
bool AvPxRainSkyKnown = false;

void AvPxRain_BuildRoofs()
{
	// The last level's doors are dropped first, before any return below can end the build early: a list kept from another level would hold that
	// level's module numbers (avpx_rain_doors.h, AvPxRainDoors_Keep). This level's doors are kept once its polygons are listed
	AvPxRainDoors_Keep({});
	AvPxRainRoofs.clear();
	AvPxRainSkyKnown = false;

	if (AvPxRainModuleCount <= 0)
	{
		return;
	}

	LARGE_INTEGER perSecond, started, ended;
	GameClock_CounterPerSecond(&perSecond.QuadPart);
	GameClock_Counter(&started.QuadPart);

	std::vector<AlienWaysPolygon> polygons;
	std::vector<AlienWaysRange> modules;
	std::vector<AlienWaysLevelDoor> doors;
	AlienWaysLevelCounts counts;
	char const *const why = AlienWaysLevel_List(&polygons, &modules, &doors, &counts);

	GameClock_Counter(&ended.QuadPart);
	double const listMs = 1000.0 * (double)(ended.QuadPart - started.QuadPart) / (double)perSecond.QuadPart;

	if (why)
	{
		LogString(std::string("AvPx rain: no roof maps, as the level's polygons can't be listed (") + why + "): each raining module rains in its whole box");
		return;
	}

	// THE DOORS (the owner, 2026-11-30: "it's a morph door and I want it to pass if it's open"; Dietrich's avpx_rain_doors.h): the level's doors kept
	// in the listing's order, so a door's slot is the number its polygons carry; and each door's MOVING faces at their SHUT place (the faces whose
	// corners differ between its open and shut frames), each with its slot, for the roof maps' doorStop / doorSlot. A door past the rain's kMost slots,
	// or with no moving faces (logged by AvPxRainDoors_MovingPolygonsOf), gives none: the rain there is as with every door open
	AvPxRainDoors_Keep(doors);
	std::vector<AlienWaysPolygon> doorFaces;
	int doorsWithFaces = 0;

	for (size_t d = 0; d < doors.size(); d++)
	{
		int const slot = AvPxRainDoors::Slot((long long)d + 1);
		int openShape = 0, shutShape = 0;
		std::vector<bool> moving;

		if (slot == 0 || !AvPxRainDoors_MovingPolygonsOf(doors[d].module, &openShape, &shutShape, &moving))
		{
			continue;
		}

		// the shut shape's polygons, read as the listing reads a module's, only the moving ones: the flags are one per polygon of that same shape
		size_t const before = doorFaces.size();

		AlienWaysLevel_ModuleShapePolygons(doors[d].module, shutShape, &moving, &doorFaces);

		for (size_t p = before; p < doorFaces.size(); p++)
		{
			doorFaces[p].door = slot;
		}

		doorsWithFaces += doorFaces.size() > before ? 1 : 0;
	}

	int const count = AvPxRainModuleCount < kAvPxRainMostModules ? AvPxRainModuleCount : kAvPxRainMostModules;
	std::vector<std::vector<int> > boxes((size_t)count);
	std::vector<bool> kept;

	// FROM THE SKY (the owner, 2026-11-30: "Fall from the sky height"; Frost's design): the level's sky is its highest module box top (the smallest
	// y: y grows down), every module of the scene but the infinite one; each raining box's lines start there, at most kAvPxRoofMostSky above its own top
	// (AvPxRoofs_Make holds it so). Worked out in 64 bits from the modules' own numbers, and held to AvPx's bound on a place. The scene's list of
	// modules ends at a null, as the level's loader writes it (projload.cpp: sm_marray[mod_pos] = 0) and the game walks it (module.cpp)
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

	AvPxRainSky = sky;
	AvPxRainSkyKnown = haveSky;

	for (int r = 0; r < count; r++)
	{
		AvPxRainModule const &rain = AvPxRainModules[r];

		boxes[(size_t)r] = { rain.xMin, rain.yMin, rain.zMin, rain.xMax, rain.yMax, rain.zMax, haveSky ? (int)sky : rain.yMin };
	}

	GameClock_Counter(&started.QuadPart);
	AvPxRoofs_MakeAll(polygons, boxes, kAvPxRoofCell, kAvPxRoofMostCellsAll, &AvPxRainRoofs, &kept, &doorFaces);
	GameClock_Counter(&ended.QuadPart);
	double const makeMs = 1000.0 * (double)(ended.QuadPart - started.QuadPart) / (double)perSecond.QuadPart;

	LogString("AvPx rain: roof maps from " + std::to_string(polygons.size()) + " of the level's polygons (listed in " + std::to_string(listMs) + " ms), "
	          + std::to_string(count) + " made in " + std::to_string(makeMs) + " ms, from the sky at y " + std::to_string(haveSky ? sky : 0LL)
	          + " (the level's highest module top; each module's lines start at most 64 m above its own), invisible faces passed; "
	          + std::to_string(doorFaces.size()) + " moving door faces at their shut place, from " + std::to_string(doorsWithFaces) + " of the level's "
	          + std::to_string(doors.size()) + " doors");

	// One line a module: where its rain lands (AvPxRoofs_Count: "raised" is measured from the module's own floor, the box's bottom)
	for (int r = 0; r < count; r++)
	{
		AvPxRainModule const &rain = AvPxRainModules[r];
		std::string const named = "module #" + std::to_string(rain.index) + " \"" + std::string(rain.module && rain.module->name ? rain.module->name : "") + "\"";
		AvPxRoofMap const &map = AvPxRainRoofs[(size_t)r];

		if (!kept[(size_t)r])
		{
			LogString("AvPx rain: " + named + ": no roof map (its box can't be cut into cells, or every raining module's together would pass "
			          + std::to_string(kAvPxRoofMostCellsAll) + " cells): it rains in its whole box");
			continue;
		}

		AvPxRoofCounts const counts = AvPxRoofs_Count(map, boxes[(size_t)r].data());
		long long doorCells = 0;   // the cells with a door's moving face, shut, above their stop

		for (int const slot : map.doorSlot)
		{
			doorCells += slot != 0 ? 1 : 0;
		}

		LogString("AvPx rain: " + named + ": a roof map of " + std::to_string(map.cellsX) + " x " + std::to_string(map.cellsZ) + " cells of "
		          + std::to_string(map.cell) + " units, " + std::to_string(counts.open) + " open to the rain (" + std::to_string(counts.raised)
		          + " of them land more than 1 m above the module's floor: a roof's top or a ledge, " + std::to_string(counts.above)
		          + " above its box's top: a roof over its column), " + std::to_string(counts.shut)
		          + " under a roof or with under 1 m to fall, " + std::to_string(doorCells) + " under a door's moving face while it is shut");
	}
}
