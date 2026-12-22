// The weather's launch words, read in one place. Written 2026-12-22 for the AvP port (the rain and snow proof of concept).
//
//   -renderweather=rain      every module of the level is a raining module, a level record or not
//   -renderweather=snow      every module is a snowing module
//   -renderweatherbuildup=N  the build-up multiplier, a whole number 1 to 3600: x1 takes 3600 seconds to reach full depth, xN takes 3600 / N (x120: 30 seconds)
//   -renderweatherdensity=N  drops or flakes for each 100 square metres of open sky, a whole number 1 to 1000 (1000 for snow and 150 for rain when not said); anything else
//                            leaves it at that and says so; with no kind it does nothing
//   -renderweathercrystals=N for snow: the share of the flakes that are single crystals, a whole number 0 to 100, the rest clumps (30 when not said: heavy snow); anything else
//                            leaves it at 30 and says so; it does nothing for rain, and the log says that
//
// Both need -dev (winmain.cpp's devNumber says in the log when a word was asked for without it). A kind that isn't "rain" or "snow" leaves the weather off and says so;
// a multiplier outside 1 to 3600, or not a whole number, leaves it at x1 and says so; the multiplier with no kind does nothing, and the log says that too.
// Nothing here touches the game: Read gives back what the words ask for, and winmain.cpp puts it into AvPxWeather_AskToSet().

#ifndef WEATHER_LAUNCH_WORDS_H
#define WEATHER_LAUNCH_WORDS_H

#include <string.h>

#include <string>
#include <vector>

#include "avpx_weather_ask.h"
#include "command_line_word.h"

namespace WeatherLaunchWords
{
	struct Answer
	{
		AvPxWeatherAsk ask;
		std::vector<std::string> lines;   // what the log says, in the order read
	};

	static const int kMostBuildUp = 3600;

	// `find` gives back where a switch starts on the command line, or 0 when it isn't there (winmain.cpp's devNumber)
	template <typename Find>
	inline Answer Read(const Find &find)
	{
		Answer answer;

		char const *const kindName = "-renderweather=";
		char const *const kindSwitch = find(kindName);

		if (kindSwitch)
		{
			char const *const value = kindSwitch + strlen(kindName);
			size_t length = 0;

			while (value[length] != 0 && !CommandLineIsGap(value[length]))
			{
				length++;
			}

			if (CommandLineWordIs(value, length, "rain"))
			{
				answer.ask.kind = AvPxWeatherAsk::Rain;
				answer.lines.push_back("weather: rain on every module of the level (-renderweather=rain)");
			}
			else if (CommandLineWordIs(value, length, "snow"))
			{
				answer.ask.kind = AvPxWeatherAsk::Snow;
				answer.lines.push_back("weather: snow on every module of the level (-renderweather=snow)");
			}
			else
			{
				answer.lines.push_back("weather: -renderweather= takes rain or snow, so no weather is added");
			}
		}

		char const *const buildName = "-renderweatherbuildup=";
		char const *const buildSwitch = find(buildName);

		if (buildSwitch)
		{
			long number = 0;

			if (!CommandLineWholeNumber(buildSwitch + strlen(buildName), &number) || number < 1 || number > kMostBuildUp)
			{
				answer.lines.push_back("weather: -renderweatherbuildup= takes a whole number, 1 to " + std::to_string(kMostBuildUp) + ", so the build-up stays x1");
			}
			else if (answer.ask.kind == AvPxWeatherAsk::None)
			{
				answer.lines.push_back("weather: -renderweatherbuildup= has no weather to speed up (it goes with -renderweather=), so it does nothing");
			}
			else
			{
				answer.ask.buildUp = (int)number;
				answer.lines.push_back("weather: the build-up is x" + std::to_string(number) + ", full depth in " + std::to_string(3600 / number) + " seconds (-renderweatherbuildup)");
			}
		}

		char const *const densityName = "-renderweatherdensity=";
		char const *const densitySwitch = find(densityName);

		if (densitySwitch)
		{
			long number = 0;

			if (!CommandLineWholeNumber(densitySwitch + strlen(densityName), &number) || number < 1 || number > 1000)
			{
				answer.lines.push_back("weather: -renderweatherdensity= takes a whole number, 1 to 1000, so the weather keeps its own density");
			}
			else if (answer.ask.kind == AvPxWeatherAsk::None)
			{
				answer.lines.push_back("weather: -renderweatherdensity= has no weather to thicken (it goes with -renderweather=), so it does nothing");
			}
			else
			{
				answer.ask.density = (int)number;
				answer.lines.push_back("weather: " + std::to_string(number) + " for each 100 square metres of open sky (-renderweatherdensity)");
			}
		}

		char const *const crystalName = "-renderweathercrystals=";
		char const *const crystalSwitch = find(crystalName);

		if (crystalSwitch)
		{
			long number = 0;

			if (!CommandLineWholeNumber(crystalSwitch + strlen(crystalName), &number) || number < 0 || number > 100)
			{
				answer.lines.push_back("weather: -renderweathercrystals= takes a whole number, 0 to 100, so the crystals stay at " + std::to_string(answer.ask.crystalShare) + " in every hundred flakes");
			}
			else if (answer.ask.kind != AvPxWeatherAsk::Snow)
			{
				answer.lines.push_back("weather: -renderweathercrystals= is for snow (-renderweather=snow), so it does nothing");
			}
			else
			{
				answer.ask.crystalShare = (int)number;
				answer.lines.push_back("weather: " + std::to_string(number) + " in every hundred flakes are single crystals, the rest clumps (-renderweathercrystals)");
			}
		}

		return answer;
	}
}

#endif
