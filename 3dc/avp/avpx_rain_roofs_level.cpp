// See avpx_rain_roofs.h: the roof maps of THE LEVEL THAT'S LOADED, made at its start: the part that reads the game (its raining modules, the level's
// polygons as the alien ways list them) and writes the log. The rule itself, with no game state, is avpx_rain_roofs.cpp, so a unit test can reach it.
// Written 2026-11-29 by Melanikus (Drake) for the AvP port.

#include "3dc.h"
#include "module.h"
#include "logString.h"

#include "alien_ways_level.h"
#include "alien_ways_map.h"
#include "avpx_data.h"
#include "avpx_rain_roofs.h"

#include <windows.h>   // QueryPerformanceCounter: the log's time

#include <string>

std::vector<AvPxRoofMap> AvPxRainRoofs;

void AvPxRain_BuildRoofs()
{
	AvPxRainRoofs.clear();

	if (AvPxRainModuleCount <= 0)
	{
		return;
	}

	LARGE_INTEGER perSecond, started, ended;
	QueryPerformanceFrequency(&perSecond);
	QueryPerformanceCounter(&started);

	std::vector<AlienWaysPolygon> polygons;
	std::vector<AlienWaysRange> modules;
	std::vector<AlienWaysLevelDoor> doors;
	AlienWaysLevelCounts counts;
	char const *const why = AlienWaysLevel_List(&polygons, &modules, &doors, &counts);

	QueryPerformanceCounter(&ended);
	double const listMs = 1000.0 * (double)(ended.QuadPart - started.QuadPart) / (double)perSecond.QuadPart;

	if (why)
	{
		LogString(std::string("AvPx rain: no roof maps, as the level's polygons can't be listed (") + why + "): each raining module rains in its whole box");
		return;
	}

	int const count = AvPxRainModuleCount < kAvPxRainMostModules ? AvPxRainModuleCount : kAvPxRainMostModules;
	std::vector<std::vector<int> > boxes((size_t)count);
	std::vector<bool> kept;

	for (int r = 0; r < count; r++)
	{
		AvPxRainModule const &rain = AvPxRainModules[r];

		boxes[(size_t)r] = { rain.xMin, rain.yMin, rain.zMin, rain.xMax, rain.yMax, rain.zMax };
	}

	QueryPerformanceCounter(&started);
	AvPxRoofs_MakeAll(polygons, boxes, kAvPxRoofCell, kAvPxRoofMostCellsAll, &AvPxRainRoofs, &kept);
	QueryPerformanceCounter(&ended);
	double const makeMs = 1000.0 * (double)(ended.QuadPart - started.QuadPart) / (double)perSecond.QuadPart;

	LogString("AvPx rain: roof maps from " + std::to_string(polygons.size()) + " of the level's polygons (listed in " + std::to_string(listMs) + " ms), "
	          + std::to_string(count) + " made in " + std::to_string(makeMs) + " ms");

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

		LogString("AvPx rain: " + named + ": a roof map of " + std::to_string(map.cellsX) + " x " + std::to_string(map.cellsZ) + " cells of "
		          + std::to_string(map.cell) + " units, " + std::to_string(counts.open) + " open to the rain (" + std::to_string(counts.raised)
		          + " of them land more than 1 m above the module's floor: a roof's top or a ledge), " + std::to_string(counts.shut)
		          + " under a roof or with under 1 m to fall");
	}
}
