// The sun's launch words, read in one place. Written 2026-12-07 for the AvP port, from winmain.cpp, where each word was read on its own
// (the words were added there 2026-12-05 and 2026-12-06).
//
// Five words put a sun up, or change it, before the first level loads, for a test run's pictures (a run can't type the console's SUN):
//   -rendersun                    a human's sun
//   -rendersuntime=HHMMLL         a human's sun where the clock puts it, at the hour, the minutes and the latitude given
//   -rendersunat=<direction>,<height>   a human's sun where it is wanted
//   -rendersuncolour=RRRGGGBBB    the star's own colour
//   -rendersunshare=<1 to 100>    a share of the star's light, in hundredths
//
// THE ORDER THEY ARE READ IN, so that no word undoes another (fixed 2026-12-07 for the AvP port). The first three PUT A SUN UP, each in
// place of the one before, so with two of them the later one's place stands: -rendersunat='s over -rendersuntime='s. The last two CHANGE
// the sun that is up, so they are read after all three and keep what those did. Until 2026-12-07 -rendersunat= was read last of all, after
// the colour and the share, and put a human's sun up in their place: a run with -rendersunat= and -rendersunshare= lost the share's light,
// and a colour was lost the same way. Where the words stand on the launch line makes no difference: they are read in this file's order.
//
// Nothing here touches the graphics card or the game: Read gives back what the words ask for, and winmain.cpp puts it up. That way a test
// (tests/sun_launch_words_test.cpp) can try the words, alone and together, with no game running.

#ifndef SUN_LAUNCH_WORDS_H
#define SUN_LAUNCH_WORDS_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <string>
#include <vector>

#include "command_line_word.h"
#include "sun_light.h"

namespace SunLaunchWords
{
	// What the words ask for
	struct Answer
	{
		SunSums::Sun sun;                     // the sun after the words: the one given to Read if none of them took
		bool sunChanged = false;              // a word put the sun up or changed it, so it is to be put up (SunLight_Set)
		bool skyLeftAsked = false;            // -rendersunshare= took, so the level's own sky keeps the same share of its colour
		float skyLeft = 1.0f;                 // that share, 0.01 to 1 (SunLight_SetSkyLeft)
		std::vector<std::string> took;        // each word that took, in the order read: the level's own choice under it is left unused (level_sky.h)
		std::vector<std::string> lines;       // what the log says about them, in the order read
	};

	// Reads the five words. `before` is the sun as it stands before them (SunLight_Now). `find` gives back where a word is on the command
	// line, or 0 when it isn't there: winmain.cpp's devNumber, which also says in the log when a word was asked for without -dev
	template <typename Find>
	inline Answer Read(const SunSums::Sun &before, const Find &find)
	{
		Answer answer;
		answer.sun = before;

		// -rendersun: a human's sun up from the start (avpx/game/weather-water/sun_light.h; added 2026-12-05 for the AvP port); the console's SUN changes it
		if (find("-rendersun"))
		{
			answer.sun = SunSums::HumanSun();
			answer.sunChanged = true;
			answer.lines.push_back("sun: a human's sun up from the start (-rendersun; the console's SUN changes it)");
		}

		// -rendersuntime=<HHMMLL>, the sun by the clock: the hour, the minutes and the latitude north, two digits each, like
		// -rendersuntime=073032 for half past seven at latitude 32 (the console's SUNTIME; added 2026-12-05 for the AvP port). Anything
		// else, or a time with the sun down, leaves the sun as it was and says so
		if (char const *const timeSwitch = find("-rendersuntime="))
		{
			char const *const digits = timeSwitch + strlen("-rendersuntime=");
			char *afterNumber = 0;
			long const asked = strtol(digits, &afterNumber, 10);
			bool const sixDigits = afterNumber == digits + 6 && (*afterNumber == 0 || *afterNumber == ' ');
			int const hour = (int)(asked / 10000), minutes = (int)((asked / 100) % 100), latitude = (int)(asked % 100);
			int direction = 0, height = 0;

			if (!sixDigits || asked < 0 || hour > 23 || minutes > 59 || latitude > 90)
			{
				answer.lines.push_back("sun: -rendersuntime= takes HHMMLL, the hour to 23, the minutes to 59 and the latitude to 90, so the sun is left as it was");
			}
			else
			{
				SunSums::SunByTheClock(hour * 60 + minutes, latitude, &direction, &height);

				if (height < SunSums::kLowestHeight)
				{
					answer.lines.push_back("sun: -rendersuntime= names a time with the sun down, so the sun is left as it was");
				}
				else
				{
					SunSums::Sun sun = SunSums::HumanSun();
					char line[160] = { 0 };

					sun.direction = direction;
					sun.height = (height > SunSums::kHighestHeight) ? SunSums::kHighestHeight : height;
					answer.sun = sun;
					answer.sunChanged = true;
					answer.took.push_back("-rendersuntime=");
					snprintf(line, sizeof(line), "sun: up from the start by the clock, %d:%02d at latitude %d: at %d degrees, %d high (-rendersuntime)", hour, minutes, latitude, sun.direction, sun.height);
					answer.lines.push_back(line);
				}
			}
		}

		// -rendersunat=<direction>,<height> like -rendersunat=270,55: the sun up where it is wanted, with a human's sun's strength and
		// colour, for a run's pictures of a shadow's edge or a glint where the human's sun puts none (added 2026-12-05 for the AvP port).
		// It is read here, with the words that put a sun up and before the two that change it, so -rendersuncolour= and -rendersunshare=
		// change the sun it puts up (moved here 2026-12-07; it was read last, and undid them). SunSums::PlaceFromLaunchWord checks the
		// numbers: anything else puts no sun up, and the log says so. The console's SUN changes it
		if (char const *const sunSwitch = find("-rendersunat="))
		{
			char const *const switchName = "-rendersunat=";
			char const *at = sunSwitch;
			char const *start = 0;
			size_t length = 0;
			size_t const nameLength = strlen(switchName);
			bool const found = CommandLineNextWord(&at, &start, &length) && start == sunSwitch && length >= nameLength;
			SunSums::Sun sun = SunSums::HumanSun();

			if (found && SunSums::PlaceFromLaunchWord(sunSwitch + nameLength, length - nameLength, &sun.direction, &sun.height))
			{
				answer.sun = sun;
				answer.sunChanged = true;
				answer.took.push_back("-rendersunat=");
				answer.lines.push_back("sun: up from the start at " + std::to_string(sun.direction) + " degrees, " + std::to_string(sun.height) +
					" high, a human's sun's strength and colour (-rendersunat; the console's SUN changes it)");
			}
			else
			{
				answer.lines.push_back("sun: -rendersunat= takes <direction>,<height> like -rendersunat=270,55 (0 to 359, 1 to 90), so it puts no sun up");
			}
		}

		// -rendersuncolour=<RRRGGGBBB>, the star's own colour: red, green and blue, three digits each from 000 to 255, like
		// -rendersuncolour=090255110 for a green star (the colour the console's SUN takes; added 2026-12-05 for the AvP port). It colours
		// the sun the words above put up; with none, it puts up a human's sun in this colour. Anything else leaves the sun as it was and
		// says so
		if (char const *const colourSwitch = find("-rendersuncolour="))
		{
			char const *const digits = colourSwitch + strlen("-rendersuncolour=");
			char *afterNumber = 0;
			long const asked = strtol(digits, &afterNumber, 10);
			bool const nineDigits = afterNumber == digits + 9 && (*afterNumber == 0 || *afterNumber == ' ');
			int const red = (int)(asked / 1000000), green = (int)((asked / 1000) % 1000), blue = (int)(asked % 1000);

			if (!nineDigits || asked < 0 || red > 255 || green > 255 || blue > 255)
			{
				answer.lines.push_back("sun: -rendersuncolour= takes RRRGGGBBB, three digits each from 000 to 255, so the sun is left as it was");
			}
			else
			{
				SunSums::Sun sun = answer.sun;
				char line[160] = { 0 };

				sun.strength = sun.strength ? sun.strength : SunSums::HumanSun().strength;
				sun.red = red;
				sun.green = green;
				sun.blue = blue;
				answer.sun = sun;
				answer.sunChanged = true;
				answer.took.push_back("-rendersuncolour=");
				snprintf(line, sizeof(line), "sun: the star's colour from the start is %d %d %d, at %d degrees, %d high (-rendersuncolour)", red, green, blue, sun.direction, sun.height);
				answer.lines.push_back(line);
			}
		}

		// -rendersunshare=<1 to 100>, a share of the star's light, in hundredths (added 2026-12-06 for the AvP port; asked for: a black
		// hole shown at "10% of its light"). It leaves the sun the words above put up that share of its strength, never under 1, since 0
		// is no sun, and the level's own sky the same share of its colour. With no sun up it does nothing and says so; so does anything
		// that is not a whole number from 1 to 100
		if (char const *const shareSwitch = find("-rendersunshare="))
		{
			long share = 0;
			SunSums::Sun sun = answer.sun;

			if (!CommandLineWholeNumber(shareSwitch + strlen("-rendersunshare="), &share) || share < 1 || share > 100 || sun.strength <= 0)
			{
				answer.lines.push_back("sun: -rendersunshare= takes a whole number from 1 to 100 and needs a sun already up, so the sun is left as it was");
			}
			else
			{
				int const left = sun.strength * (int)share / 100;

				sun.strength = (left < 1) ? 1 : left;
				answer.sun = sun;
				answer.sunChanged = true;
				answer.skyLeftAsked = true;
				answer.skyLeft = (float)share / 100.0f;
				answer.took.push_back("-rendersunshare=");
				answer.lines.push_back("sun: the star keeps " + std::to_string(share) + " hundredths of its light, strength " + std::to_string(sun.strength) + " (-rendersunshare)");
			}
		}

		return answer;
	}
}

#endif
