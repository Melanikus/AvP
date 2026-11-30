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

	LogString("AvPx rain: roof maps from " + std::to_string(polygons.size()) + " of the level's polygons, listed in " + std::to_string(listMs) + " ms");

	int const count = AvPxRainModuleCount < kAvPxRainMostModules ? AvPxRainModuleCount : kAvPxRainMostModules;
	long long cellsAll = 0;

	AvPxRainRoofs.resize((size_t)count);

	for (int r = 0; r < count; r++)
	{
		AvPxRainModule const &rain = AvPxRainModules[r];
		int const box[6] = { rain.xMin, rain.yMin, rain.zMin, rain.xMax, rain.yMax, rain.zMax };
		std::string const named = "module #" + std::to_string(rain.index) + " \"" + std::string(rain.module && rain.module->name ? rain.module->name : "") + "\"";

		QueryPerformanceCounter(&started);
		AvPxRoofs_Make(polygons, box, kAvPxRoofCell, &AvPxRainRoofs[(size_t)r]);
		QueryPerformanceCounter(&ended);

		AvPxRoofMap &map = AvPxRainRoofs[(size_t)r];
		long long const cells = (long long)map.cellsX * map.cellsZ;

		if (cellsAll + cells > kAvPxRoofMostCellsAll)
		{
			map = AvPxRoofMap();   // past every module's cap: this one keeps the box rule
			LogString("AvPx rain: " + named + ": no roof map, as the level's raining modules have " + std::to_string(kAvPxRoofMostCellsAll)
			          + " cells already: it rains in its whole box");
			continue;
		}

		cellsAll += cells;

		// Where its open cells' drops land: the ground is the lowest stop of all (the biggest y); an open cell whose stop is more than 1 m above it
		// lands on something higher, a roof's top or a ledge, so no drop of it falls on below
		int ground = rain.yMin, landsHigh = 0;

		for (int k : map.open)
		{
			ground = map.stop[(size_t)k] > ground ? map.stop[(size_t)k] : ground;
		}

		for (int k : map.open)
		{
			landsHigh += (long long)ground - map.stop[(size_t)k] > kAvPxRoofLeastFall ? 1 : 0;
		}

		LogString("AvPx rain: " + named + ": a roof map of " + std::to_string(map.cellsX) + " x " + std::to_string(map.cellsZ) + " cells of "
		          + std::to_string(map.cell) + " units, " + std::to_string(map.open.size()) + " open to the rain (" + std::to_string(landsHigh)
		          + " of them land more than 1 m above the ground at y " + std::to_string(ground) + ": a roof's top or a ledge), "
		          + std::to_string(cells - (long long)map.open.size()) + " under a roof or with under 1 m to fall, made in "
		          + std::to_string(1000.0 * (double)(ended.QuadPart - started.QuadPart) / (double)perSecond.QuadPart) + " ms");
	}
}
