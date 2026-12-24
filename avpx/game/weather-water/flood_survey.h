// flood_survey.h: WHAT THE GAME FINDS IN A LEVEL, asked for in one call (avpx/game/weather-water/flood_survey.cpp). Written 2026-12-24 for the AvP port.
//
// THE QUESTION. A map maker setting a level's weather wants to see, before the level is played, where the rain and the water will lie: which cells the sky sees,
// which floors are under them, which the game holds water on. Only the game can say: it makes its map, its floors and its cover from the level's own polygons, and
// a second copy of those rules would drift from it. So the editor asks the game, here, and draws what comes back.
//
// THE ANSWER holds only what a map maker can see, in whole numbers: the grid it is given on, and for each cell the sky's share and the floors the game holds water
// on, highest first. No sheet, step or weight of the game's sums is in it, so the game's sums can be rewritten and the editor does not change.
//
// WHAT THE CALL DOES, all of it inside it: it keeps every global it is about to set (the weather ask, the cut, the card, the water material and the floors) and what the
// roofs' making fills (the rain's roof maps, its sky, its doors), sets them from the settings it was given, makes the level's roofs and then the build-up exactly as the game's
// level start does, copies out the answer, gives the build-up and the sky's list back (AvPxBuildUp_Forget, AvPxSkyLevel_Forget) and puts every global back as it found it. It writes
// the log's lines as the making does (about fifty on a large level): a quiet word for the log is for later. It is for the editor, and for a developer's check: it refuses when the
// game's own build-up is made, because giving that back would take the level's weather away from the game that is playing it.
#pragma once

#include <stdint.h>
#include <string>
#include <vector>

#include "weather_settings.h"

// One floor the game holds water on, in a cell
struct AvPxFloodFloor
{
	int32_t y;           // its height, world units (1 mm), y down: the lower the number the higher the floor
	uint8_t underSky;    // 1: the sky's line meets this floor first, so the rain falls on it; 0: it is under cover and only receives what runs to it
};

// One thing the game says about the level it made a map of (avpx_weather_buildup.h AvPxBuildUpWarnKind): the kind, how many places or floors it is about (0 when it has no count), the
// map maker's words for that kind, and the log's own line for whoever reads the game's log
struct AvPxFloodWarning
{
	int kind;
	long long count;
	std::string words;
	std::string detail;
};

struct AvPxFloodSurvey
{
	bool made = false;            // the game made a map for this level (the numbers below are for it); false: nothing below means anything
	bool listedFloors = false;    // the floors are the level's own, every one under a cell (-rendercardfloors' way); false: the cell's first ground and the one under it, as the
	                              // game takes them when a level's floors do not fit its map
	int cellMm = 0;               // a cell's side, world units
	int x0 = 0, z0 = 0;           // world x, z of the low corner of cell (0, 0)
	int cellsX = 0, cellsZ = 0;
	std::vector<uint8_t> skyPercent;      // a cell: how much of its area the sky sees, 0 to 100 (the game's own fine mask of open sky); 0: nothing under the sky
	std::vector<uint32_t> firstFloor;     // cellsX x cellsZ + 1 numbers: cell c holds floors[firstFloor[c]] to floors[firstFloor[c + 1] - 1], highest first
	std::vector<AvPxFloodFloor> floors;
	long long floorsLeftOut = 0;  // floors the game left off its sheets (more under a cell than the most it holds, 8): counted, not listed
	std::vector<uint8_t> leftOff;         // a cell: how many floors under it the game left off (more than it holds, or refused), to 255; as long as skyPercent when made
	long long floorsRefused = 0;  // floors with a cell or a height that is no number: counted, not listed
	std::vector<AvPxFloodWarning> warnings;   // what the game said while it made the map, with a map not made too (kinds, not log lines)
	long long warningsPast = 0;   // and how many more it said past the most it keeps
};

// Asks the game about the level now loaded, as the settings would have it. True with `out->made` when a map was made; false, and `*why` in a map maker's words, when it was not
// (no weather asked, the game's own build-up is made, or the level has no weathered module to make a map of)
bool AvPxFlood_Survey(WeatherSettings::Settings const &asked, AvPxFloodSurvey *out, std::string *why);
