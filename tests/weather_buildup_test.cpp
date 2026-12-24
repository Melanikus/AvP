// weather_buildup_test.cpp: THE BUILD-UP'S MAKING AND ITS FORGETTING (avpx/game/weather-water/avpx_weather_buildup.cpp, AvPxBuildUp_Make and AvPxBuildUp_Forget). Written 2026-12-24 for the AvP port.
// The file is built whole, with the little of the rest of the game it asks for (the level's list of polygons, the weathered modules' boxes, the log, a clock) made here: a level of one
// module with one floor, so the making can be run, and what it leaves behind looked at.
//   - Make with snow made (the card's inputs, the trails, the balls, the lists), then Make with no weather: the first making is given back whole (the card's inputs made false,
//     the trails and balls empty, the lists empty). Before AvPxBuildUp_Forget, a level made after one with weather kept the old card inputs "made" and the card stepped them.
//   - Forget after Make: every table the file exports is empty, the card's inputs are not made, and the layers say none.
//   - The card's version goes up when what it held is given back (a drawer that remembers the last version it saw sees the change), and it does not when nothing was made.
//
// Each check prints "ok" or "FAILED"; the last line says "<n> checks, <m> failed", and the test gives back 1 when any failed.

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <string>
#include <vector>

#include "avpx_data.h"
#include "alien_ways_level.h"
#include "alien_ways_map.h"
#include "avpx_rain_roofs.h"
#include "avpx_weather_ask.h"
#include "avpx_weather_buildup.h"
#include "sky_volumes.h"

// ---- what the file asks the rest of the game for, made here ----
struct displayblock;
struct strategyblock;
struct vectorch;
struct matrixch;

displayblock *Player = nullptr;
strategyblock *ActiveStBlockList[1] = { nullptr };   // (the game's is a longer array of pointers; the file reads only the first NumActiveStBlocks of it)
int NumActiveStBlocks = 0;
AvPxRainModule AvPxRainModules[kAvPxRainMostModules];
int AvPxRainModuleCount = 0;
int AvPxRainModulesByRecord = 0;
long long AvPxRainSky = 0;
bool AvPxRainSkyKnown = false;

static std::vector<std::string> logged;
static std::vector<AlienWaysPolygon> theLevel;

void LogString(std::string const &line)
{
	logged.push_back(line);
}

int64_t Platform_Ticks()
{
	static int64_t now = 0;
	return now += 1000;
}

int64_t Platform_TicksPerSecond()
{
	return 1000000;
}

void _RotateVector(vectorch *, matrixch *)
{
}

AlienWaysKind AlienWays_KindOf(float up)
{
	return up >= 0.7f ? kAlienWaysFloor : (up <= -0.7f ? kAlienWaysCeiling : kAlienWaysWall);
}

char const *AlienWaysLevel_List(std::vector<AlienWaysPolygon> *polygons, std::vector<AlienWaysRange> *modules, std::vector<AlienWaysLevelDoor> *doors, AlienWaysLevelCounts *counts)
{
	*polygons = theLevel;
	modules->assign(1, AlienWaysRange{ 0, theLevel.size() });
	doors->clear();
	memset(counts, 0, sizeof(*counts));
	counts->modules = 1;
	counts->polygons = (int)theLevel.size();
	return nullptr;
}

std::vector<AlienWaysPolygon> const &AvPxSkyLevelPolygons()
{
	static std::vector<AlienWaysPolygon> none;
	return none;
}

// ---- the tests ----
static int checks = 0, checksFailed = 0;

static void Check(bool ok, std::string const &what)
{
	checks++;
	checksFailed += ok ? 0 : 1;
	printf("  %s  %s\n", ok ? "ok    " : "FAILED", what.c_str());
}

// A flat floor, 8 m by 8 m, facing up, at y 0 (y grows down), in the one module whose box is 12 m by 12 m and 5 m high
static void MakeTheLevel()
{
	AlienWaysPolygon floor;

	memset(&floor, 0, sizeof(floor));
	floor.corners = 4;
	floor.x[0] = 1000; floor.z[0] = 1000;
	floor.x[1] = 9000; floor.z[1] = 1000;
	floor.x[2] = 9000; floor.z[2] = 9000;
	floor.x[3] = 1000; floor.z[3] = 9000;
	floor.up = 1.0f;
	floor.facing[1] = -1.0f;
	theLevel.assign(1, floor);

	memset(AvPxRainModules, 0, sizeof(AvPxRainModules[0]));
	AvPxRainModules[0].xMin = 0;
	AvPxRainModules[0].xMax = 12000;
	AvPxRainModules[0].zMin = 0;
	AvPxRainModules[0].zMax = 12000;
	AvPxRainModules[0].yMin = -5000;
	AvPxRainModules[0].yMax = 1000;
	AvPxRainModuleCount = 1;
	AvPxRainSkyKnown = false;
}

static bool EverythingIsEmpty()
{
	return AvPxBuildUpModules.empty() && AvPxBuildUpLips.empty() && AvPxBuildUpFloors.empty() && AvPxBuildUpWalls.empty() && AvPxBuildUpWallTops.empty() && AvPxBuildUpBareFaces.empty()
		&& AvPxBuildUpDoorBoxes.empty() && AvPxSnowBalls.empty() && AvPxSnowStretches.empty() && AvPxTrail.size == 0 && AvPxTrail.top.empty() && !AvPxBuildUpCardInputs.made
		&& AvPxBuildUpLayers == kAvPxBuildUpNone && AvPxBuildUpTime == 0.0;
}

int main()
{
	MakeTheLevel();
	printf("making a level with snow, then one with no weather\n");
	{
		AvPxWeather_AskToSet().kind = AvPxWeatherAsk::Snow;
		AvPxBuildUp_Make();

		Check(!AvPxBuildUpModules.empty() && !AvPxBuildUpFloors.empty() && AvPxBuildUpLayers != kAvPxBuildUpNone, "a level with snow is made: its module's map, its floor and the snow layer");
		Check(AvPxBuildUpCardInputs.made, "and the card's inputs are made (the first sheet's cells and lips for the card's passes)");
		Check(AvPxTrail.size > 0 && !AvPxTrail.top.empty(), "and the trails' window");

		unsigned const versionBefore = AvPxBuildUpCardInputs.version;

		AvPxWeather_AskToSet().kind = AvPxWeatherAsk::None;
		AvPxBuildUp_Make();

		Check(!AvPxBuildUpCardInputs.made, "then a level with no weather is made: the card's inputs are NOT made (the old level's were kept made, and the card stepped them every frame)");
		Check(EverythingIsEmpty(), "and every table, the trails, the balls and the layers are empty or none");
		Check(AvPxBuildUpCardInputs.version == versionBefore + 1u, "and the card's version went up by one when what it held was given back: " + std::to_string(versionBefore) + " to " + std::to_string(AvPxBuildUpCardInputs.version));
	}

	printf("forgetting after a making\n");
	{
		AvPxWeather_AskToSet().kind = AvPxWeatherAsk::Snow;
		AvPxBuildUp_Make();
		Check(AvPxBuildUpCardInputs.made && !AvPxBuildUpModules.empty(), "a level with snow, made again, has everything");

		unsigned const versionBefore = AvPxBuildUpCardInputs.version;

		AvPxBuildUp_Forget();

		Check(EverythingIsEmpty(), "Forget: every table, the trails, the balls and the layers are empty or none, and the card's inputs are not made");
		Check(AvPxBuildUpCardInputs.version == versionBefore + 1u, "and the card's version went up by one");

		unsigned const again = AvPxBuildUpCardInputs.version;

		AvPxBuildUp_Forget();

		Check(EverythingIsEmpty() && AvPxBuildUpCardInputs.version == again, "a second Forget changes nothing, the version least of all (nothing was made to be given back)");

		int sheets = -1;
		uint8_t const *has = nullptr;
		float const *y = nullptr;
		int32_t const *sky = nullptr;

		Check(!AvPxBuildUp_FloorSheets(&sheets, &has, &y, &sky), "and the floors' sheets are not there to be read");
	}

	printf("the first making logs what it always did\n");
	{
		AvPxBuildUp_Forget();
		AvPxBuildUpCardInputs = AvPxBuildUpCard();
		logged.clear();
		AvPxWeather_AskToSet().kind = AvPxWeatherAsk::Snow;
		AvPxBuildUp_Make();

		bool versionOne = false;

		for (std::string const &line : logged)
		{
			versionOne = versionOne || line.find("version 1") != std::string::npos;
		}

		Check(versionOne, "a card never made, made for the first time, is version 1 as before (Make's own call of Forget does not count a version for nothing)");
	}

	printf("%d checks, %d failed\n", checks, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
