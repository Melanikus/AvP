// level_sky.h: a level's own sun, turned into a plan for the sun's setters, with the launch words kept on top of the level's choices.
//
// WHAT IT IS FOR. A level can choose its own sun (its AVPXSUNS record). The choices go on through the game's own setters when the level loads, the
// launch words the player gave stay on top of them choice by choice, and the log names each choice they override. This file decides which choices
// are used and what each setter is to be given; without it every setter call in the loader would decide for itself who wins.
//
// What a level chose (SunSettings::Settings, read from its AVPXSUNS record by SunSettings::Read alone, sun_settings.h) is turned here into
// a PLAN: what each of the sun's setters is to be given, and which choices the launch words keep instead. projload.cpp carries the plan
// out (AvPxData_ReadLevel at a load, AvPxData_ReadSkyAgain after the level editor's edits). Plain C++ with nothing of the renderer, so a
// unit test reaches every rule (tests/level_sky_test.cpp).
//
// THE LAUNCH WORDS ON TOP. Each choice's row names the launch words that set the same thing (SunSettings::Row, launchWords). A launch word
// that TOOK (winmain.cpp: it was given and its numbers were good, LevelSky_LaunchWordTook) keeps what it set, and the level's choice is left
// unused and named in the log. A launch word refused for its numbers set nothing, so it overrides nothing. The show of suns
// (-rendersunshow=, or the console's SUNSHOW) changes the star, the air and the day by itself: while it runs, the level's own sun is not
// put on at all, and the log says so.
//
// WHAT EACH CHOICE GIVES (sun_settings.h, THE STAR and the table's rows):
//   - THE STAR: a kind's colour (SunSums::StarNumber), the pulsar's (kPulsarRed, Green, Blue) and its turns, a black hole in the human
//     sun's colour, or a colour of its own. A star that isn't a pulsar, or isn't a hole, stops either from before.
//   - ITS STRENGTH: strength x share / 100, never under 1 (0 would be no sun), and the level's own sky left the same share
//     (SunLight_SetSkyLeft), as -rendersunshare= does. A black hole lights nothing at any share (sun_light.cpp, SunLight_ForThisFrame): its share
//     and strength are how bright it is DRAWN.
//   - ITS PATH: a day that runs (SunLight_RunDay), the sun standing at an hour (SunSums::SunByTheClock: an hour with it down is night, and
//     no sun), or standing where put. A day or a show running from before is stopped first.
//   - the air, the lattice's thickness and kind, the dots (only under CDSE-QDOT), the banks, a pulsar's jets, the label.
//   - A BLACK HOLE'S TILT, TURNS AND BENDS: the game draws sun_light.h's own (kHoleTilt, kHoleTurnsAMinute, kHoleBends) whatever is chosen,
//     until it has setters for them; a level that chose others is told so in the log.
#pragma once

#include <string>
#include <vector>

#include "sun_settings.h"

// Each launch word that took, as the sun's launch words are read (winmain.cpp), kept for the level's own sun (projload.cpp, which defines both): the first
// adds one word (an empty word or none is ignored), the second gives the list in the order they were taken.
void LevelSky_LaunchWordTook(const char *word);
const std::vector<std::string> &LevelSky_LaunchWordsTaken();

// Everything the plan needs is in this namespace: the word match, the table lookup, the Plan and the sum that makes it. No game state is read or
// written.
namespace LevelSky
{
	// The first of a row's launch words (one, or several between ", ") that took at this run's launch, or "" for none
	inline std::string OverriddenBy(const char *launchWords, const std::vector<std::string> &taken)
	{
		if (!launchWords)
		{
			return std::string();
		}

		std::string const all = launchWords;
		size_t from = 0;

		for (;;)
		{
			size_t const comma = all.find(", ", from);
			std::string const word = all.substr(from, (comma == std::string::npos) ? std::string::npos : comma - from);

			for (const std::string &one : taken)
			{
				if (one == word)
				{
					return word;
				}
			}

			if (comma == std::string::npos)
			{
				return std::string();
			}

			from = comma + 2;
		}
	}

	// The row of the table for one choice, found by the choice itself, so nothing here hangs on the table's order
	inline const SunSettings::Row *RowFor(int SunSettings::Settings::*field)
	{
		for (int which = 0; which < SunSettings::kRows; which++)
		{
			if (SunSettings::RowOf(which).field == field)
			{
				return &SunSettings::RowOf(which);
			}
		}

		return nullptr;
	}

	// What putting a level's sun on does: for each part of the sun, a `...Set` flag (done only when true; the rest is left as it was) and the numbers its
	// setter is to be given. `overridden` and `notDrawn` are the texts for the log. A plan with putOn false puts nothing on and says why.
	struct Plan
	{
		bool putOn;                // false: nothing is put on, and nothing kept. why says why
		std::string why;
		bool starSet;              // the star: its colour, a pulsar's turns (0: steady) and whether it is a black hole
		int red, green, blue;
		int pulsarTurns;
		bool hole;
		bool strengthSet;          // its strength, 0 at night (no sun)
		int strength;
		bool skyLeftSet;           // the share of the level's own sky left, 0.01 to 1
		float skyLeft;
		bool pathSet;              // its path: a day that runs from startMinutes, or standing at direction and height
		bool dayRuns;
		float daySeconds;
		int latitude;
		int startMinutes;
		int direction;
		int height;
		bool night;                // standing at an hour with the sun down
		bool airSet;
		int air;
		bool thicknessSet;
		int thickness;
		bool mirrorSet;
		bool mirror;
		bool dotsSet;
		int dots;
		bool banksSet;
		int banks;
		bool jetsSet;
		int jets;
		bool labelSet;
		bool label;
		std::string overridden;    // each choice a launch word keeps instead, like "air (-renderair=)", between ", "
		std::string notDrawn;      // a black hole's numbers the game doesn't draw yet, when they aren't its own
	};

	// The plan for a level's choices (as SunSettings::Read gave them), given the launch words that took, the sun as it is now (live), its sky's share left
	// now (for a share a launch word keeps), and whether the show of suns runs. Gives the whole plan; a star that is no sun, or a show that runs, gives
	// a plan that puts nothing on.
	inline Plan PlanFor(const SunSettings::Settings &level, const std::vector<std::string> &taken, const SunSums::Sun &live, float liveSkyLeft, bool showRuns)
	{
		using namespace SunSettings;

		Plan plan{};

		if (level.star < kFirstKind || level.star > kOwnColour)
		{
			plan.why = "its star is NO SUN, so the level plays with the sky as it was";
			return plan;
		}

		if (showRuns)
		{
			plan.why = "the show of suns runs (-rendersunshow=, or the console's SUNSHOW) and chooses the star, the air and the day itself";
			return plan;
		}

		plan.putOn = true;

		// Which choices are used: those that apply to the level's own (its star, its path, its air) and that no launch word keeps. Every
		// one a launch word keeps is named, in the table's order
		bool used[kRows] = {};

		for (int which = 0; which < kRows; which++)
		{
			const Row &row = RowOf(which);

			if (!Applies(row, level))
			{
				continue;
			}

			std::string const word = OverriddenBy(row.launchWords, taken);

			if (word.empty())
			{
				used[which] = true;
			}
			else
			{
				plan.overridden += std::string(plan.overridden.empty() ? "" : ", ") + row.key + " (" + word + ")";
			}
		}

		auto const uses = [&](int Settings::*field) -> bool
		{
			const Row *const row = RowFor(field);

			return row && used[row - &RowOf(0)];
		};

		// THE STAR
		if (uses(&Settings::star))
		{
			plan.starSet = true;

			if (level.star == kPulsar)
			{
				plan.red = SunSums::kPulsarRed;
				plan.green = SunSums::kPulsarGreen;
				plan.blue = SunSums::kPulsarBlue;
				plan.pulsarTurns = level.pulsarTurns;
			}
			else if (level.star == kBlackHole)
			{
				SunSums::Sun const human = SunSums::HumanSun();

				plan.red = human.red;
				plan.green = human.green;
				plan.blue = human.blue;
				plan.hole = true;
			}
			else if (level.star == kOwnColour)
			{
				plan.red = level.red;
				plan.green = level.green;
				plan.blue = level.blue;
			}
			else
			{
				SunSums::Star const &kind = SunSums::StarNumber(level.star - kFirstKind);

				plan.red = kind.red;
				plan.green = kind.green;
				plan.blue = kind.blue;
			}
		}

		// ITS STRENGTH, AND THE SHARE OF IT LEFT. A share a launch word keeps is the one it left the level's sky
		int share = (int)(liveSkyLeft * 100.0f + 0.5f);

		if (uses(&Settings::share))
		{
			share = level.share;
			plan.skyLeftSet = true;
			plan.skyLeft = (float)share / 100.0f;
		}

		share = (share < 1) ? 1 : (share > 100) ? 100 : share;

		if (uses(&Settings::strength))
		{
			int const left = level.strength * share / 100;

			plan.strengthSet = true;
			plan.strength = (left < 1) ? 1 : left;
		}

		// ITS PATH
		if (uses(&Settings::path))
		{
			plan.pathSet = true;
			plan.latitude = level.latitude;
			plan.startMinutes = level.startMinutes;
			plan.direction = live.direction;
			plan.height = live.height;

			if (level.path == kDayRuns)
			{
				plan.dayRuns = true;
				plan.daySeconds = (float)level.daySeconds;
			}
			else if (level.path == kStandsAtAnHour)
			{
				int direction = 0;
				int height = 0;

				SunSums::SunByTheClock(level.startMinutes, level.latitude, &direction, &height);

				if (height < SunSums::kLowestHeight)
				{
					plan.night = true;
					plan.strengthSet = true;
					plan.strength = 0;
				}
				else
				{
					plan.direction = direction;
					plan.height = (height > SunSums::kHighestHeight) ? SunSums::kHighestHeight : height;
				}
			}
			else
			{
				plan.direction = level.direction;
				plan.height = level.height;
			}
		}

		// THE AIR AND THE REST
		plan.airSet = uses(&Settings::air);
		plan.air = level.air;
		plan.thicknessSet = uses(&Settings::thickness);
		plan.thickness = level.thickness;
		plan.mirrorSet = uses(&Settings::mirror);
		plan.mirror = level.mirror == 1;
		plan.dotsSet = uses(&Settings::dots);
		plan.dots = level.dots;
		plan.banksSet = uses(&Settings::banks);
		plan.banks = level.banks;
		plan.jetsSet = uses(&Settings::jets);
		plan.jets = level.jets;
		plan.labelSet = uses(&Settings::label);
		plan.label = level.label == 1;

		// A BLACK HOLE'S NUMBERS the game doesn't draw yet: named when they aren't its own
		struct HoleNumber
		{
			int Settings::*field;
			int drawn;
		};

		HoleNumber const holeNumbers[] = {
			{ &Settings::holeTilt, (int)(SunSums::kHoleTilt * 100.0f + 0.5f) },
			{ &Settings::holeTurns, SunSums::kHoleTurnsAMinute },
			{ &Settings::holeBends, (int)(SunSums::kHoleBends * 100.0f + 0.5f) },
		};

		for (HoleNumber const &number : holeNumbers)
		{
			if (uses(number.field) && level.*number.field != number.drawn)
			{
				plan.notDrawn += std::string(plan.notDrawn.empty() ? "" : ", ") + RowFor(number.field)->key + " " + std::to_string(level.*number.field)
					+ " (drawn as " + std::to_string(number.drawn) + ")";
			}
		}

		return plan;
	}
}
