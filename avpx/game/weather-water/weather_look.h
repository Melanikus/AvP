// weather_look.h: WHAT THE LEVEL'S WEATHER RECORD SETS, and what a launch word keeps for itself. Written 2026-12-24 for the AvP port (the record's layout 2, weather_settings.h).
//
// A map maker sets the level's look in the record, in words of the world (floods, how much of its floor the shallowest water hides, the height fog...). The game has these
// looks as switches, which a launch word of a developer sets at the start of a run (winmain.cpp). This is the one place that says how the two meet, for the game and for its
// tests, as plain C++ with nothing of the renderer:
//   - every switch the record can set is made AFRESH at each level's start: the launch word's value where a word was given, else what the record says (the game's own look when
//     the level has no record, or the record's field is at its default), so nothing carries over from the last level;
//   - a LAUNCH WORD WINS over the record, switch by switch (a developer's override), and the log says which of the two each switch came from.
// "floods" (rain only: the kind the run really has, a launch word's or the record's) turns on what the flood needs: the cut, the card, the water material and the sheet a floor.
// The record's four numbers for the flood's water look are held as shares of the game's own look and mean something only while it floods.

#ifndef WEATHER_LOOK_H
#define WEATHER_LOOK_H

#include <math.h>
#include <string>

#include "weather_settings.h"

namespace WeatherLook
{
	enum Switch
	{
		kCover = 0,     // the cut, and the card with it
		kMaterial,      // the card's material: snow, water or water without the flux
		kFloors,        // the card is handed the level's own floors
		kClear,         // percent of its floor the shallowest water hides (-1: the table's)
		kMirror,        // percent of the sky's reflection (-1: the table's)
		kShake,         // pixels the floor seen through moving water wobbles (-1: the table's)
		kWave,          // mm a body moving through the water pushes it up (-1: the table's)
		kEdgeLine,      // the bright line on the water's edge
		kUnderwater,    // the look under the water
		kHeightFog,     // the height fog
		kSnowBalls,     // the soft balls along the snow's edge
		kSwitchCount
	};

	char const *const kSwitchNames[kSwitchCount] = { "cut", "material", "floors", "clear", "mirror", "shake", "wave", "edgeLine", "underwaterLook", "heightFog", "snowEdgeBalls" };

	// the card material's own order (card_material.h AvPxCardMaterialKind), so that the glue's numbers are these
	int const kMaterialSnow = 0, kMaterialWater = 1;

	// the game's own wobble of the floor seen through moving water, in pixels (card_material.h's table for the water: a record's 100 percent)
	double const kGameShakePixels = 40.0;

	struct Look
	{
		bool cut = false;
		int material = kMaterialSnow;
		bool floors = false;
		double clear = -1.0, mirror = -1.0, shake = -1.0, wave = -1.0;
		bool edgeLine = false;
		bool underwater = true;
		bool heightFog = false;
		bool snowEdgeBalls = true;
	};

	struct Given
	{
		bool word[kSwitchCount] = {};    // a launch word set this switch, so the record leaves it
	};

	inline bool Same(Look const &a, Look const &b)
	{
		return a.cut == b.cut && a.material == b.material && a.floors == b.floors && a.clear == b.clear && a.mirror == b.mirror && a.shake == b.shake && a.wave == b.wave
			&& a.edgeLine == b.edgeLine && a.underwater == b.underwater && a.heightFog == b.heightFog && a.snowEdgeBalls == b.snowEdgeBalls;
	}

	// THE LOOK A LEVEL STARTS WITH. launch: what the launch words left the switches at (the game's own look where none was given); given: which switches a word set; recordRead: the level
	// has a weather record, record its settings; kindOfRun: the kind of weather the run really has (WeatherSettings::kRain, kSnow or kNone: a launch word's, else the record's). says, when
	// given, gets one line for each switch: its value and where it came from.
	inline Look Made(Look const &launch, Given const &given, bool recordRead, WeatherSettings::Settings const &record, int kindOfRun, std::string *says = nullptr)
	{
		Look made = launch;
		bool const floods = recordRead && kindOfRun == WeatherSettings::kRain && record.floods == 1;
		std::string from[kSwitchCount];

		for (int i = 0; i < kSwitchCount; i++)
		{
			from[i] = given.word[i] ? "the launch word" : (recordRead ? "the level's record" : "the game's own");
		}

		if (recordRead)
		{
			if (!given.word[kCover])
			{
				made.cut = floods;
			}

			if (!given.word[kMaterial])
			{
				made.material = floods ? kMaterialWater : kMaterialSnow;
			}

			if (!given.word[kFloors])
			{
				made.floors = floods;
			}

			if (!given.word[kClear])
			{
				made.clear = (floods && record.hidesFloor != WeatherSettings::kDefaultHidesFloor) ? (double)record.hidesFloor : -1.0;
			}

			if (!given.word[kMirror])
			{
				made.mirror = (floods && record.mirror != WeatherSettings::kMostMirror) ? (double)record.mirror : -1.0;
			}

			if (!given.word[kShake])
			{
				// the record's share of the game's own wobble, as whole pixels (the launch word's own unit)
				made.shake = (floods && record.floorShake != 100) ? floor((double)record.floorShake * kGameShakePixels / 100.0 + 0.5) : -1.0;
			}

			if (!given.word[kWave])
			{
				made.wave = (floods && record.waveMm != WeatherSettings::kDefaultWaveMm) ? (double)record.waveMm : -1.0;
			}

			if (!given.word[kEdgeLine])
			{
				made.edgeLine = record.edgeLine == 1;
			}

			if (!given.word[kUnderwater])
			{
				made.underwater = record.underwaterLook == 1;
			}

			if (!given.word[kHeightFog])
			{
				made.heightFog = record.heightFog == 1;
			}

			if (!given.word[kSnowBalls])
			{
				made.snowEdgeBalls = record.snowEdgeBalls == 1;
			}
		}

		if (says)
		{
			auto const number = [](double value) { return value < 0.0 ? std::string("the game's own") : std::to_string((int)value); };

			says[kCover] = std::string("cut ") + (made.cut ? "on" : "off") + " (" + from[kCover] + ")";
			says[kMaterial] = std::string("material ") + (made.material == kMaterialWater ? "water" : (made.material == kMaterialSnow ? "snow" : "water without the flux")) + " (" + from[kMaterial] + ")";
			says[kFloors] = std::string("a sheet a floor ") + (made.floors ? "on" : "off") + " (" + from[kFloors] + ")";
			says[kClear] = "floor hidden " + number(made.clear) + " (" + from[kClear] + ")";
			says[kMirror] = "sky mirror " + number(made.mirror) + " (" + from[kMirror] + ")";
			says[kShake] = "floor wobble " + number(made.shake) + " pixels (" + from[kShake] + ")";
			says[kWave] = "wave " + number(made.wave) + " mm (" + from[kWave] + ")";
			says[kEdgeLine] = std::string("edge line ") + (made.edgeLine ? "on" : "off") + " (" + from[kEdgeLine] + ")";
			says[kUnderwater] = std::string("look under the water ") + (made.underwater ? "on" : "off") + " (" + from[kUnderwater] + ")";
			says[kHeightFog] = std::string("height fog ") + (made.heightFog ? "on" : "off") + " (" + from[kHeightFog] + ")";
			says[kSnowBalls] = std::string("snow edge balls ") + (made.snowEdgeBalls ? "on" : "off") + " (" + from[kSnowBalls] + ")";
		}

		return made;
	}
}

#endif
