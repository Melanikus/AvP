// flood_survey_test.cpp: THE FLOOD SURVEY (avpx/game/weather-water/flood_survey.cpp, AvPxFlood_Survey). Written 2026-12-24 for the AvP port.
// The build-up's file is built whole, with the little of the rest of the game it asks for made here (as tests/weather_buildup_test.cpp does): a level of one module of 12 m by 12 m, with
//   - an OPEN FLOOR, 4 m by 8 m, at y 0 (y grows down), under the sky;
//   - a COVERED FLOOR, 3 m by 8 m, at y 0, with a ROOF 3 m over it (a polygon facing up at y -3000: the sky's line meets it first, and the floor is under it).
// The rows:
//   - the survey of that level says what the game says: the grid, the sky's share, the floors of an open cell and of a covered one, highest first, which the rain falls on;
//   - the same asking twice gives the same answer;
//   - the survey's floors are the game's own: its floors and cells equal what AvPxBuildUp_FloorSheets gives for the same level, floor for floor, to the digit;
//   - after it nothing is left: every table the build-up exports is empty, the card's inputs are not made, the sky's list was given back, and every global it set reads as before;
//   - it asks the roofs first, and gives the sky's list back once;
//   - it refuses what it must: no weather asked, and a build-up the game made (which it must leave alone);
//   - the snow's survey (no floors by sheets) gives the first ground and the one under it, as the game takes them.
//
// Each check prints "ok" or "FAILED"; the last line says "<n> checks, <m> failed", and the test gives back 1 when any failed.

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <algorithm>
#include <string>
#include <vector>

#include "avpx_data.h"
#include "avpx_rain_doors.h"
#include "alien_ways_level.h"
#include "alien_ways_map.h"
#include "avpx_rain_roofs.h"
#include "avpx_weather_ask.h"
#include "avpx_weather_buildup.h"
#include "card_material.h"
#include "flood_survey.h"
#include "sky_volumes.h"
#include "snow_card.h"
#include "snow_cover.h"

// ---- what the files ask for from the rest of the game, made here ----
struct displayblock;
struct strategyblock;
struct vectorch;
struct matrixch;

displayblock *Player = nullptr;
strategyblock *ActiveStBlockList[1] = { nullptr };
int NumActiveStBlocks = 0;
AvPxRainModule AvPxRainModules[kAvPxRainMostModules];
std::vector<AvPxRoofMap> AvPxRainRoofs;
static std::vector<AlienWaysLevelDoor> keptDoors;
int AvPxRainModuleCount = 0;
int AvPxRainModulesByRecord = 0;
long long AvPxRainSky = 0;
bool AvPxRainSkyKnown = false;

static std::vector<std::string> logged;
static std::vector<AlienWaysPolygon> theLevel;
static int roofsBuilt = 0, skyForgotten = 0;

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

// (the roofs are made by the level's start in the game; here the level is set by hand, so asking for them is counted and does nothing)
// the doors the roofs' making keeps (the game's is avpx_rain_doors.cpp)
void AvPxRainDoors_Keep(std::vector<AlienWaysLevelDoor> const &doors)
{
	keptDoors = doors;
}

std::vector<AlienWaysLevelDoor> AvPxRainDoors_Kept()
{
	return keptDoors;
}

void AvPxRain_BuildRoofs()
{
	roofsBuilt++;

	// what the game's makes: the roof maps (it starts by clearing them), the sky and the doors
	AvPxRainRoofs.assign(1, AvPxRoofMap());
	AvPxRainSky = -9000;
	AvPxRainSkyKnown = true;
	AvPxRainDoors_Keep(std::vector<AlienWaysLevelDoor>(1, AlienWaysLevelDoor{ 3, (AlienWaysDoorKind)0 }));
}

void AvPxSkyLevel_Forget()
{
	skyForgotten++;
}

// ---- the tests ----
static int checks = 0, checksFailed = 0;

static void Check(bool ok, std::string const &what)
{
	checks++;
	checksFailed += ok ? 0 : 1;
	printf("  %s  %s\n", ok ? "ok    " : "FAILED", what.c_str());
}

static AlienWaysPolygon Flat(int x0, int z0, int x1, int z1, int y, float up)
{
	AlienWaysPolygon p;

	memset(&p, 0, sizeof(p));
	p.corners = 4;
	p.x[0] = x0; p.z[0] = z0;
	p.x[1] = x1; p.z[1] = z0;
	p.x[2] = x1; p.z[2] = z1;
	p.x[3] = x0; p.z[3] = z1;
	p.y[0] = p.y[1] = p.y[2] = p.y[3] = y;
	p.up = up;
	p.facing[1] = -up;
	return p;
}

static void MakeTheLevel()
{
	theLevel.clear();
	theLevel.push_back(Flat(1000, 1000, 5000, 9000, 0, 1.0f));      // the open floor
	theLevel.push_back(Flat(6000, 1000, 9000, 9000, 0, 1.0f));      // the covered floor
	theLevel.push_back(Flat(5500, 500, 9500, 9500, -3000, 1.0f));   // and the roof over it: a face the sky's line meets first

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

static bool Same(AvPxFloodSurvey const &a, AvPxFloodSurvey const &b)
{
	if (a.made != b.made || a.listedFloors != b.listedFloors || a.cellMm != b.cellMm || a.x0 != b.x0 || a.z0 != b.z0 || a.cellsX != b.cellsX || a.cellsZ != b.cellsZ
		|| a.skyPercent != b.skyPercent || a.firstFloor != b.firstFloor || a.floors.size() != b.floors.size() || a.floorsLeftOut != b.floorsLeftOut || a.floorsRefused != b.floorsRefused)
	{
		return false;
	}

	for (size_t i = 0; i < a.floors.size(); i++)
	{
		if (a.floors[i].y != b.floors[i].y || a.floors[i].underSky != b.floors[i].underSky)
		{
			return false;
		}
	}

	return true;
}

static size_t FloorsIn(AvPxFloodSurvey const &s, int x, int z)
{
	size_t const c = (size_t)z * (size_t)s.cellsX + (size_t)x;

	return s.firstFloor[c + 1] - s.firstFloor[c];
}

static AvPxFloodFloor const &FloorOf(AvPxFloodSurvey const &s, int x, int z, size_t n)
{
	return s.floors[s.firstFloor[(size_t)z * (size_t)s.cellsX + (size_t)x] + n];
}

int main()
{
	WeatherSettings::Settings rain;

	rain.kind = WeatherSettings::kRain;
	rain.buildUp = 500;

	MakeTheLevel();

	printf("the survey of a small level, rain\n");
	AvPxFloodSurvey first;
	std::string why;
	{
		AvPxSnowCover_Cut() = false;
		AvPxSnowCard_On() = false;
		AvPxCardFloors_Asked() = false;
		AvPxCardMaterial_Asked() = kAvPxCardMaterialSnow;
		AvPxWeather_AskToSet() = AvPxWeatherAsk();

		bool const done = AvPxFlood_Survey(rain, &first, &why);

		Check(done && first.made && why.empty(), "a level with rain is surveyed: " + why);
		Check(first.cellMm == 1000 && first.cellsX >= 12 && first.cellsZ >= 12 && first.skyPercent.size() == (size_t)first.cellsX * (size_t)first.cellsZ
			&& first.firstFloor.size() == first.skyPercent.size() + 1u && first.firstFloor[0] == 0u && first.firstFloor.back() == (uint32_t)first.floors.size(),
			"the grid is 1 m cells over the module, one share a cell, and the floors' index runs from 0 to the end of the list");
		Check(first.listedFloors, "the floors are the level's own, a sheet a floor (asked for by the survey, not by the one who asks)");

		int const ox = (3000 - first.x0) / first.cellMm, oz = (5000 - first.z0) / first.cellMm;   // a cell in the middle of the open floor
		int const cx = (7000 - first.x0) / first.cellMm, cz = (5000 - first.z0) / first.cellMm;   // and one in the middle of the covered floor

		Check(FloorsIn(first, ox, oz) == 1 && FloorOf(first, ox, oz, 0).y == 0 && FloorOf(first, ox, oz, 0).underSky == 1,
			"an open cell holds one floor, at y 0, which the rain falls on");
		Check(first.skyPercent[(size_t)oz * (size_t)first.cellsX + (size_t)ox] == 100, "and the sky sees all of it");
		Check(FloorsIn(first, cx, cz) == 2 && FloorOf(first, cx, cz, 0).y == -3000 && FloorOf(first, cx, cz, 0).underSky == 1 && FloorOf(first, cx, cz, 1).y == 0 && FloorOf(first, cx, cz, 1).underSky == 0,
			"a covered cell holds two floors, the roof (y -3000, which the rain falls on) over the floor (y 0, under cover), highest first");
		bool noneLeftOff = first.leftOff.size() == first.skyPercent.size();

		for (uint8_t n : first.leftOff)
		{
			noneLeftOff = noneLeftOff && n == 0;
		}

		Check(first.floorsLeftOut == 0 && first.floorsRefused == 0 && noneLeftOff, "and none was left off or refused, by cell too");

		int const ex = (11000 - first.x0) / first.cellMm, ez = (5000 - first.z0) / first.cellMm;   // and a cell with no floor at all

		Check(FloorsIn(first, ex, ez) == 0 && first.skyPercent[(size_t)ez * (size_t)first.cellsX + (size_t)ex] == 0, "a cell with no floor holds none, and the sky sees none of it");
	}

	printf("asked twice, and what is left\n");
	{
		AvPxFloodSurvey second;

		AvPxFlood_Survey(rain, &second, &why);

		Check(Same(first, second), "the same asking gives the same answer, floor for floor");
		Check(EverythingIsEmpty(), "after it every table the build-up exports is empty, the trails and balls too, the card's inputs are not made");
		Check(!AvPxSnowCover_Cut() && !AvPxSnowCard_On() && !AvPxCardFloors_Asked() && AvPxCardMaterial_Asked() == kAvPxCardMaterialSnow && AvPxWeather_AskToSet().kind == AvPxWeatherAsk::None,
			"and every global it set reads as before");
		Check(roofsBuilt == 2 && skyForgotten == 2, "and each asking made the roofs once and gave the sky's list back once (" + std::to_string(roofsBuilt) + ", " + std::to_string(skyForgotten) + ")");
	}

	printf("what the roofs' making fills is given back\n");
	{
		// as a level in the editor might hold them: three roof maps, a sky, two doors
		AvPxRainRoofs.assign(3, AvPxRoofMap());
		AvPxRainRoofs[1].cellsX = 7;
		AvPxRainSky = 777;
		AvPxRainSkyKnown = true;
		keptDoors.assign(2, AlienWaysLevelDoor{ 9, (AlienWaysDoorKind)0 });

		AvPxFloodSurvey again;

		AvPxFlood_Survey(rain, &again, &why);

		Check(again.made && AvPxRainRoofs.size() == 3 && AvPxRainRoofs[1].cellsX == 7 && AvPxRainSky == 777 && AvPxRainSkyKnown && keptDoors.size() == 2 && keptDoors[0].module == 9,
			"after the survey the rain's roof maps, its sky and its doors are as they were, though the survey asked for the roofs and the stand-in for them wrote its own");
		AvPxRainRoofs.clear();
		AvPxRainSky = 0;
		AvPxRainSkyKnown = false;
		keptDoors.clear();
	}

	printf("the game's own floors, to the digit\n");
	{
		AvPxSnowCover_Cut() = true;
		AvPxSnowCard_On() = true;
		AvPxCardFloors_Asked() = true;
		AvPxCardMaterial_Asked() = kAvPxCardMaterialWater;
		AvPxWeather_AskToSet() = AvPxWeatherAsk();
		AvPxWeather_AskToSet().kind = AvPxWeatherAsk::Rain;
		AvPxWeather_AskToSet().buildUp = 500;
		AvPxBuildUp_Make();

		int sheets = 0;
		uint8_t const *has = nullptr;
		float const *y = nullptr;
		int32_t const *sky = nullptr;
		bool const given = AvPxBuildUp_FloorSheets(&sheets, &has, &y, &sky);
		size_t const cells = AvPxBuildUpModules.empty() ? 0u : (size_t)AvPxBuildUpModules[0].cellsX * (size_t)AvPxBuildUpModules[0].cellsZ;
		size_t floorsTheGameHas = 0, cellsWithFloors = 0, sameCells = 0;
		bool byCell = given && cells == first.skyPercent.size();

		for (size_t c = 0; given && c < cells; c++)
		{
			size_t here = 0;
			bool same = true;

			for (int s = 0; s < sheets; s++)
			{
				if (has[(size_t)s * cells + c])
				{
					here++;
					same = same && (first.firstFloor[c] + here <= first.firstFloor[c + 1]);
				}
			}

			// (the survey sorts a cell's floors highest first; the sheets are not in that order, so the heights are compared as sets of the cell's floors)
			std::vector<int32_t> gameHeights, surveyHeights;

			for (int s = 0; s < sheets; s++)
			{
				if (has[(size_t)s * cells + c])
				{
					gameHeights.push_back((int32_t)lroundf(y[(size_t)s * cells + c]));
				}
			}

			for (uint32_t k = first.firstFloor[c]; k < first.firstFloor[c + 1]; k++)
			{
				surveyHeights.push_back(first.floors[k].y);
			}

			std::sort(gameHeights.begin(), gameHeights.end());
			std::sort(surveyHeights.begin(), surveyHeights.end());
			floorsTheGameHas += here;
			cellsWithFloors += here ? 1u : 0u;
			sameCells += (same && gameHeights == surveyHeights) ? 1u : 0u;
			byCell = byCell && here == (size_t)(first.firstFloor[c + 1] - first.firstFloor[c]);
		}

		AvPxBuildUp_Forget();
		AvPxSkyLevel_Forget();

		Check(given && floorsTheGameHas == first.floors.size() && floorsTheGameHas > 0, "the survey lists as many floors as the game has: " + std::to_string(floorsTheGameHas) + " and " + std::to_string(first.floors.size()));
		Check(byCell && sameCells == cells, "and cell for cell the same number of floors at the same heights (" + std::to_string(sameCells) + " of " + std::to_string(cells) + " cells)");
		Check(cellsWithFloors > 0 && first.cellsX * first.cellsZ == (int)cells, "over the game's own " + std::to_string(cells) + " cells (" + std::to_string(cellsWithFloors) + " with a floor)");
		AvPxSnowCover_Cut() = false;
		AvPxSnowCard_On() = false;
		AvPxCardFloors_Asked() = false;
		AvPxCardMaterial_Asked() = kAvPxCardMaterialSnow;
		AvPxWeather_AskToSet() = AvPxWeatherAsk();
	}

	printf("what the survey refuses\n");
	{
		AvPxFloodSurvey none;
		WeatherSettings::Settings nothing;
		std::string whyNot;

		Check(!AvPxFlood_Survey(nothing, &none, &whyNot) && !none.made && !whyNot.empty(), "with no weather asked: nothing is found, and the words say why (" + whyNot + ")");

		AvPxWeather_AskToSet().kind = AvPxWeatherAsk::Snow;
		AvPxBuildUp_Make();
		Check(AvPxBuildUpCardInputs.made && !AvPxBuildUpModules.empty(), "a build-up the game made");

		size_t const modules = AvPxBuildUpModules.size();
		int const roofsBefore = roofsBuilt;

		Check(!AvPxFlood_Survey(rain, &none, &whyNot) && !none.made && !whyNot.empty(), "is refused by the survey: it would give it back (" + whyNot + ")");
		Check(AvPxBuildUpCardInputs.made && AvPxBuildUpModules.size() == modules && roofsBuilt == roofsBefore && AvPxWeather_AskToSet().kind == AvPxWeatherAsk::Snow,
			"and left alone: the game's map is still there and made, its weather ask is the game's, and the roofs were not asked for again");

		AvPxBuildUp_Forget();
		AvPxWeather_AskToSet() = AvPxWeatherAsk();
	}

	printf("the survey of snow\n");
	{
		WeatherSettings::Settings snow;
		AvPxFloodSurvey s;

		snow.kind = WeatherSettings::kSnow;

		bool const done = AvPxFlood_Survey(snow, &s, &why);

		Check(done && s.made && !s.listedFloors, "snow is surveyed with no floors by sheets: " + why);

		int const ox = (3000 - s.x0) / s.cellMm, oz = (5000 - s.z0) / s.cellMm;

		Check(FloorsIn(s, ox, oz) == 1 && FloorOf(s, ox, oz, 0).y == 0 && FloorOf(s, ox, oz, 0).underSky == 1, "an open cell holds its first ground");
		Check(EverythingIsEmpty() && AvPxWeather_AskToSet().kind == AvPxWeatherAsk::None, "and after it nothing is left, here too");
	}

	printf("what the game says about the level\n");
	{
		Check(first.warnings.empty() && first.warningsPast == 0, "a level that makes a whole map says nothing");

		// the kinds and their words: each kind has a key and a map maker's words, no two alike, and a number that is no kind has none
		bool whole = true;
		size_t kinds = 0;

		for (AvPxBuildUpWarnWords const &row : kAvPxBuildUpWarnTable)
		{
			kinds++;
			whole = whole && row.key && row.key[0] && row.words && strlen(row.words) > 20 && std::string(AvPxBuildUp_WarnWords(row.kind)) == row.words;

			for (AvPxBuildUpWarnWords const &other : kAvPxBuildUpWarnTable)
			{
				whole = whole && (&other == &row || (other.kind != row.kind && strcmp(other.key, row.key) != 0 && strcmp(other.words, row.words) != 0));
			}
		}

		Check(kinds == 5 && whole && std::string(AvPxBuildUp_WarnWords(0)).empty() && std::string(AvPxBuildUp_WarnWords(99)).empty(), "the five kinds each have a key and words of their own; a number that is no kind has none");

		// a level with no module that has weather: no map, and the survey carries what the game said
		int const modulesBefore = AvPxRainModuleCount;
		AvPxFloodSurvey none;

		AvPxRainModuleCount = 0;
		logged.clear();

		bool const done = AvPxFlood_Survey(rain, &none, &why);
		bool noMap = false, inLog = false;

		for (AvPxFloodWarning const &w : none.warnings)
		{
			noMap = noMap || (w.kind == kAvPxWarnNoMap && !w.words.empty() && w.detail.find("no module has weather") != std::string::npos);
		}

		for (std::string const &line : logged)
		{
			inLog = inLog || line.find("no map, as no module has weather") != std::string::npos;
		}

		Check(!done && !none.made && !why.empty(), "a level with no module that has weather is not surveyed, and says why: " + why);
		Check(noMap && inLog, "and the game's say comes with it: the kind, the words, and the log's line, which the log still has");
		Check(EverythingIsEmpty() && AvPxBuildUpWarnings.empty() && AvPxBuildUpWarningsPast == 0, "and it is given back with the rest: no table, no warning is left");
		AvPxRainModuleCount = modulesBefore;

		// the list's own cap
		for (int i = 0; i < kAvPxBuildUpMostWarnings + 6; i++)
		{
			AvPxBuildUp_Warn(kAvPxWarnTooBig, i, "a warning");
		}

		Check(AvPxBuildUpWarnings.size() == (size_t)kAvPxBuildUpMostWarnings && AvPxBuildUpWarningsPast == 6 && AvPxBuildUpWarnings[0].count == 0, "the list holds the most it may and counts what is past it");
		AvPxBuildUp_Forget();
		Check(AvPxBuildUpWarnings.empty() && AvPxBuildUpWarningsPast == 0, "and Forget gives it back");
		Check(AvPxBuildUp_FloorsLeftOffByCell(nullptr) == nullptr, "and the left-off list, asked for with nowhere to say how long it is, gives none and writes nothing");
	}

	printf("%d checks, %d failed\n", checks, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
