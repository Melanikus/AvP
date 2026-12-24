// weather_look_switches.h: THE GAME'S SWITCHES THE WEATHER RECORD SETS, put at each level's start. Written 2026-12-24 for the AvP port (the record's layout 2, weather_settings.h).
//
// weather_look.h says, as plain numbers, what the look of a level is made of: what the launch words left, what the record says, and which wins (a word wins). This is the game's half:
// it reads the real switches after the launch words (the first level's start, once), remembers which words were given (winmain.cpp tells it as each word is taken), and at EVERY
// level's start (game.cpp, before the build-up is made) puts the switches back to what that rule makes, and says in the log where each one came from. So nothing a level's record
// set stays on in the next level, and a level with no record plays as the launch words say.
//
// A console command that switches one of these looks while playing (HEIGHTFOG, SNOWBALLS, UNDERWATER, UNDERWATERLINE) lasts until the next level starts.

#ifndef WEATHER_LOOK_SWITCHES_H
#define WEATHER_LOOK_SWITCHES_H

#include <string>

#include "avpx_data.h"
#include "avpx_snow_balls.h"
#include "avpx_weather_ask.h"
#include "card_material.h"
#include "height_fog.h"
#include "logstring.h"
#include "snow_card.h"
#include "snow_cover.h"
#include "underwater_view.h"
#include "weather_look.h"

// the launch words that were given, switch by switch (winmain.cpp: each word, when it was taken, says so)
inline WeatherLook::Given &AvPxLook_GivenWords()
{
	static WeatherLook::Given given;
	return given;
}

inline void AvPxLook_WordGiven(WeatherLook::Switch which)
{
	AvPxLook_GivenWords().word[which] = true;
}

// what the launch words left the switches at, taken once, at the first level's start (every word has been read by then, and nothing has put a level's look on yet)
struct AvPxLookLaunch
{
	WeatherLook::Look look;
	bool cardOn = false;   // the card on, by the cut's word or by -rendersnowcard
	bool taken = false;
};

inline AvPxLookLaunch &AvPxLook_Launch()
{
	static AvPxLookLaunch launch;
	return launch;
}

inline void AvPxLook_TakeLaunch()
{
	AvPxLookLaunch &launch = AvPxLook_Launch();

	if (launch.taken)
	{
		return;
	}

	WeatherLook::Given const &given = AvPxLook_GivenWords();
	WeatherLook::Look &look = launch.look;

	look.cut = AvPxSnowCover_Cut();
	look.material = AvPxCardMaterial_Asked();
	look.floors = AvPxCardFloors_Asked();
	look.clear = AvPxCardMaterial_ClearAsked();
	look.mirror = AvPxCardMaterial_MirrorAsked();
	look.shake = AvPxCardMaterial_ShakeAsked();
	look.wave = AvPxCardMaterial_WaveAsked();
	look.edgeLine = given.word[WeatherLook::kEdgeLine];        // off unless -renderwaterline said so
	look.underwater = !given.word[WeatherLook::kUnderwater];   // on unless -renderunderwateroff said so
	look.heightFog = HeightFog_On();
	look.snowEdgeBalls = AvPxSnowBallsDrawn();
	launch.cardOn = AvPxSnowCard_On();
	launch.taken = true;
}

// A level starts (game.cpp StartGame, before AvPxBuildUp_Make): every switch the record can set is made afresh, and the log says where each came from
inline void AvPxLook_Put()
{
	AvPxLook_TakeLaunch();

	AvPxLookLaunch const &launch = AvPxLook_Launch();
	WeatherSettings::Settings record;
	bool const recordRead = AvPxData_WeatherRecord(&record);
	AvPxWeatherAsk::Kind const runKind = AvPxWeather_Ask().kind;
	int const kind = runKind == AvPxWeatherAsk::Rain ? WeatherSettings::kRain : (runKind == AvPxWeatherAsk::Snow ? WeatherSettings::kSnow : WeatherSettings::kNone);
	std::string says[WeatherLook::kSwitchCount];
	WeatherLook::Look const made = WeatherLook::Made(launch.look, AvPxLook_GivenWords(), recordRead, record, kind, says);

	AvPxSnowCover_Cut() = made.cut;
	AvPxSnowCard_On() = launch.cardOn || made.cut;   // the cut builds its snow on the card (winmain.cpp)
	AvPxCardMaterial_Asked() = made.material;
	AvPxCardFloors_Asked() = made.floors;
	AvPxCardMaterial_ClearAsked() = made.clear;
	AvPxCardMaterial_MirrorAsked() = made.mirror;
	AvPxCardMaterial_ShakeAsked() = made.shake;
	AvPxCardMaterial_WaveAsked() = made.wave;
	UnderwaterLine_Set(made.edgeLine);
	Underwater_Set(made.underwater);
	HeightFog_On() = made.heightFog;
	AvPxSnowBallsDrawn() = made.snowEdgeBalls;

	std::string line = std::string("weather look: ") + (recordRead ? "the level's record is read" : "the level has no weather record") + (kind == WeatherSettings::kRain ? ", rain" : (kind == WeatherSettings::kSnow ? ", snow" : ", no weather")) + ": ";

	for (int i = 0; i < WeatherLook::kSwitchCount; i++)
	{
		line += (i ? "; " : "") + says[i];
	}

	LogString(line);
}

#endif
