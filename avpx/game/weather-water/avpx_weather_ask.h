// avpx_weather_ask.h: WHAT THE RUN ASKED OF THE FALLING WEATHER, kept in one place. Written 2026-12-22 for the AvP port (the rain and snow proof of concept).
//
// Two launch words (weather_launch_words.h reads them once, in winmain.cpp, before the first level loads) say that every module of the level has weather and how fast
// it builds up:
//   -renderweather=rain | snow    every module is a weathered module, whether or not the level has a rain record
//   -renderweatherbuildup=N       the build-up multiplier, 1 to 3600: x1 reaches full depth in 3600 seconds, xN in 3600 / N seconds (x120: 30 seconds)
//   -renderweatherdensity=N       drops or flakes for each 100 square metres of open sky, 1 to 1000 (when not said: 1000 for snow, a storm, shrunk alike by the pool; 150 for rain)
//   -renderweathercrystals=N      for snow: the share of the flakes that are single crystals, 0 to 100, the rest clumps (30 when not said: heavy snow)
// Everything that needs to know asks AvPxWeather_Ask() here: the falling rain and snow, the build-up maps and the flood and snow layers. Nothing else reads the
// command line for weather.

#ifndef AVPX_WEATHER_ASK_H
#define AVPX_WEATHER_ASK_H

struct AvPxWeatherAsk
{
	enum Kind { None = 0, Rain = 1, Snow = 2 };

	Kind kind;
	int buildUp;    // the multiplier, 1 to 3600; 1 when none was asked for
	int density;        // drops or flakes for each 100 square metres of open sky, 1 to 1000; 0 when none was asked for (then the kind's own: 1000 for snow, 150 for rain)
	int crystalShare;   // snow only: the share of the flakes that are single crystals, 0 to 100 (the rest are clumps); 30 when none was asked for
	AvPxWeatherAsk() : kind(None), buildUp(1), density(0), crystalShare(30) {}
};

// The launch words' ask (winmain.cpp puts it here once). None until they have been read, and when no weather word was said.
inline AvPxWeatherAsk &AvPxWeather_AskToSet()
{
	static AvPxWeatherAsk ask;
	return ask;
}

// The level's own ask: its AVPXWTHR record (weather_settings.h; projload.cpp TakeWeather puts it here, and the level's end takes it off). None for a level with no record.
inline AvPxWeatherAsk &AvPxWeather_LevelToSet()
{
	static AvPxWeatherAsk ask;
	return ask;
}

// What the run asks of the weather: the launch words' when they asked for any (a word overrides the level, all its choices together), else the level's own record's.
inline const AvPxWeatherAsk &AvPxWeather_Ask()
{
	return AvPxWeather_AskToSet().kind != AvPxWeatherAsk::None ? AvPxWeather_AskToSet() : AvPxWeather_LevelToSet();
}

// Drops or flakes for each 100 square metres of open sky: the ask's own, or the kind's (1000 flakes, a storm that the pool then shrinks to fit; 150 drops)
inline int AvPxWeather_DensityPer100(const AvPxWeatherAsk &ask)
{
	return ask.density > 0 ? ask.density : (ask.kind == AvPxWeatherAsk::Snow ? 1000 : 150);
}

// The seconds a build-up takes to reach its full depth, at this multiplier (3600 for x1)
inline double AvPxWeather_SecondsToFull(const AvPxWeatherAsk &ask)
{
	return 3600.0 / (double)(ask.buildUp < 1 ? 1 : ask.buildUp);
}

#endif
