// weather_look_test.cpp: WHAT THE LEVEL'S WEATHER RECORD SETS AND WHAT A LAUNCH WORD KEEPS (avpx/game/weather-water/weather_look.h). Written 2026-12-24 for the AvP port.
// The rule held here: every switch the record can set is made afresh at a level's start, from the launch word where a word was given and else from the record (the game's own look
// where the level has none, or the record's field is at its default); a launch word wins, switch by switch; "floods" turns on the cut, the card, the water material and the
// sheet a floor, for rain only (the kind the run really has); the flood's four water numbers mean something only while it floods.
//
// Each check prints "ok" or "FAILED"; the last line says "<n> checks, <m> failed", and the test gives back 1 when any failed.

#include <stdio.h>
#include <string.h>

#include <string>

#include "weather_look.h"
#include "weather_settings.h"

using WeatherLook::Given;
using WeatherLook::Look;
using WeatherSettings::Settings;

static int checks = 0, checksFailed = 0;

static void Check(bool ok, std::string const &what)
{
	checks++;
	checksFailed += ok ? 0 : 1;
	printf("  %s  %s\n", ok ? "ok    " : "FAILED", what.c_str());
}

// a look as one line, so that a row says what it wants in a few words
static std::string Say(Look const &look)
{
	return std::string("cut ") + (look.cut ? "1" : "0") + " material " + std::to_string(look.material) + " floors " + (look.floors ? "1" : "0") + " clear " + std::to_string((int)look.clear) + " mirror "
		+ std::to_string((int)look.mirror) + " shake " + std::to_string((int)look.shake) + " wave " + std::to_string((int)look.wave) + " line " + (look.edgeLine ? "1" : "0") + " under "
		+ (look.underwater ? "1" : "0") + " fog " + (look.heightFog ? "1" : "0") + " balls " + (look.snowEdgeBalls ? "1" : "0");
}

// SOURCE rows: a game file's text, read from the top of the repository (the run's folder), with its line ends as plain \n
static std::string TextOf(char const *path)
{
	std::string text;
	FILE *const file = fopen(path, "rb");

	if (!file)
	{
		return text;
	}

	char buffer[4096];
	size_t got = 0;

	while ((got = fread(buffer, 1, sizeof(buffer), file)) > 0)
	{
		text.append(buffer, got);
	}

	fclose(file);

	std::string plain;

	for (char c : text)
	{
		if (c != '\r')
		{
			plain += c;
		}
	}

	return plain;
}

static int CountOf(std::string const &text, std::string const &part)
{
	int count = 0;

	for (size_t at = text.find(part); at != std::string::npos; at = text.find(part, at + 1))
	{
		count++;
	}

	return count;
}

static void Row(char const *name, Look const &launch, Given const &given, bool recordRead, Settings const &record, int kind, char const *wanted)
{
	std::string const got = Say(WeatherLook::Made(launch, given, recordRead, record, kind));

	Check(got == wanted, std::string(name) + (got == wanted ? "" : ": got [" + got + "], wanted [" + wanted + "]"));
}

static Settings Flood()
{
	Settings s;

	s.kind = WeatherSettings::kRain;
	s.floods = 1;
	return s;
}

int main()
{
	char const *const own = "cut 0 material 0 floors 0 clear -1 mirror -1 shake -1 wave -1 line 0 under 1 fog 0 balls 1";
	char const *const flooded = "cut 1 material 1 floors 1 clear -1 mirror -1 shake -1 wave -1 line 0 under 1 fog 0 balls 1";
	Look const none;
	Given const nothing;

	printf("a level with no record plays as the game does\n");
	Row("no record, no word: the game's own look", none, nothing, false, Settings(), WeatherSettings::kNone, own);
	Row("no record, rain from a launch word: still the game's own look (the record is what floods)", none, nothing, false, Flood(), WeatherSettings::kRain, own);
	{
		Look launch;
		Given given;

		launch.heightFog = true;
		given.word[WeatherLook::kHeightFog] = true;
		launch.cut = true;
		given.word[WeatherLook::kCover] = true;
		Row("no record, fog and the cut from words: kept as the words left them", launch, given, false, Settings(), WeatherSettings::kNone,
			"cut 1 material 0 floors 0 clear -1 mirror -1 shake -1 wave -1 line 0 under 1 fog 1 balls 1");
	}

	printf("floods: rain only, and the kind of the run\n");
	Row("a record that floods, rain: the cut, the water material and a sheet a floor", none, nothing, true, Flood(), WeatherSettings::kRain, flooded);
	{
		Settings s = Flood();

		s.floods = 0;
		Row("a record of rain that does not flood: the game's own rain", none, nothing, true, s, WeatherSettings::kRain, own);
	}
	{
		Settings s = Flood();

		s.kind = WeatherSettings::kSnow;
		Row("floods on a record of snow: no flood", none, nothing, true, s, WeatherSettings::kSnow, own);
		Row("floods, the record says rain, but a launch word made the run's weather snow: no flood", none, nothing, true, Flood(), WeatherSettings::kSnow, own);
		Row("floods, the record says nothing, a launch word made it rain: floods", none, nothing, true, Flood(), WeatherSettings::kRain, flooded);
		Row("floods, no weather at all: no flood", none, nothing, true, Flood(), WeatherSettings::kNone, own);
	}

	printf("the flood's water, as the record means it\n");
	{
		Settings s = Flood();

		s.hidesFloor = 20;
		s.mirror = 50;
		s.floorShake = 250;
		s.waveMm = 100;
		Row("hides 20 percent, mirror 50, shake 250 percent (100 pixels), wave 100 mm", none, nothing, true, s, WeatherSettings::kRain,
			"cut 1 material 1 floors 1 clear 20 mirror 50 shake 100 wave 100 line 0 under 1 fog 0 balls 1");

		s.hidesFloor = 5;
		s.mirror = 100;
		s.floorShake = 100;
		s.waveMm = 40;
		Row("each at its default: the table's own, not a number", none, nothing, true, s, WeatherSettings::kRain, flooded);

		s.floorShake = 0;
		s.mirror = 0;
		s.waveMm = 0;
		Row("shake 0, mirror 0 and wave 0 are asked for, and are not the table's", none, nothing, true, s, WeatherSettings::kRain, "cut 1 material 1 floors 1 clear -1 mirror 0 shake 0 wave 0 line 0 under 1 fog 0 balls 1");

		s.floorShake = 1;
		Row("shake 1 percent is 0.4 of a pixel: whole pixels, 0", none, nothing, true, s, WeatherSettings::kRain, "cut 1 material 1 floors 1 clear -1 mirror 0 shake 0 wave 0 line 0 under 1 fog 0 balls 1");

		s.floorShake = 500;
		s.hidesFloor = 90;
		s.waveMm = 3000;
		s.mirror = 100;
		Row("the most of each: 500 percent is 200 pixels, 90, 3000 mm", none, nothing, true, s, WeatherSettings::kRain, "cut 1 material 1 floors 1 clear 90 mirror -1 shake 200 wave 3000 line 0 under 1 fog 0 balls 1");
	}
	{
		Settings s = Flood();

		s.floods = 0;
		s.hidesFloor = 20;
		s.mirror = 50;
		s.floorShake = 250;
		s.waveMm = 100;
		Row("the water's four numbers mean nothing while the level does not flood", none, nothing, true, s, WeatherSettings::kRain, own);
	}

	printf("the look of every water and of the air: the record sets it with or without a flood\n");
	{
		Settings s;

		s.edgeLine = 1;
		s.underwaterLook = 0;
		s.heightFog = 1;
		s.snowEdgeBalls = 0;
		Row("edge line on, look under the water off, fog on, snow's balls off: no weather asked", none, nothing, true, s, WeatherSettings::kNone, "cut 0 material 0 floors 0 clear -1 mirror -1 shake -1 wave -1 line 1 under 0 fog 1 balls 0");
	}

	printf("a launch word wins, switch by switch\n");
	{
		Settings s = Flood();
		Look launch;
		Given given;

		s.hidesFloor = 20;
		s.heightFog = 1;
		given.word[WeatherLook::kCover] = true;           // -rendersnowcover=map was said: the cut stays off
		Row("the cover word kept: the rest of the flood is still the record's", launch, given, true, s, WeatherSettings::kRain, "cut 0 material 1 floors 1 clear 20 mirror -1 shake -1 wave -1 line 0 under 1 fog 1 balls 1");

		given = Given();
		launch.material = WeatherLook::kMaterialSnow;
		given.word[WeatherLook::kMaterial] = true;        // -rendercardmaterial=snow was said
		Row("the material word kept (snow)", launch, given, true, s, WeatherSettings::kRain, "cut 1 material 0 floors 1 clear 20 mirror -1 shake -1 wave -1 line 0 under 1 fog 1 balls 1");

		given = Given();
		launch.clear = 33.0;
		given.word[WeatherLook::kClear] = true;           // -rendercardclear=33
		Row("a clear word (33) kept over the record's 20", launch, given, true, s, WeatherSettings::kRain, "cut 1 material 1 floors 1 clear 33 mirror -1 shake -1 wave -1 line 0 under 1 fog 1 balls 1");

		given = Given();
		launch = Look();
		launch.heightFog = false;
		given.word[WeatherLook::kHeightFog] = true;
		given.word[WeatherLook::kUnderwater] = true;
		launch.underwater = false;
		given.word[WeatherLook::kEdgeLine] = true;
		launch.edgeLine = true;
		given.word[WeatherLook::kSnowBalls] = true;
		launch.snowEdgeBalls = false;
		s.edgeLine = 0;
		s.underwaterLook = 1;
		s.heightFog = 1;
		s.snowEdgeBalls = 1;
		Row("fog, the look under the water, the edge line and the balls all said by words: kept against a record that says the opposite", launch, given, true, s, WeatherSettings::kRain,
			"cut 1 material 1 floors 1 clear 20 mirror -1 shake -1 wave -1 line 1 under 0 fog 0 balls 0");
	}

	printf("a launch word wins on EVERY level, not only the first\n");
	{
		// three levels in turn with the same words given once at launch: a level that floods, a level with a record of another look, a level with no record. The word (the cut said no, the
		// fog said off) holds in each; the switches no word set follow each level's own record
		Look launch;
		Given given;

		given.word[WeatherLook::kCover] = true;        // -rendersnowcover=map: the cut stays off
		given.word[WeatherLook::kHeightFog] = true;    // the fog word given, its value (off) kept
		Settings flood = Flood();
		Settings fogged;

		flood.heightFog = 1;
		fogged.heightFog = 1;
		fogged.edgeLine = 1;

		Row("level 1, a flood whose record asks for fog: the words keep the cut off and the fog off, the rest of the flood is the record's", launch, given, true, flood, WeatherSettings::kRain, "cut 0 material 1 floors 1 clear -1 mirror -1 shake -1 wave -1 line 0 under 1 fog 0 balls 1");
		Row("level 2, a record with fog and the edge line: the fog word still wins, the edge line is the record's", launch, given, true, fogged, WeatherSettings::kNone, "cut 0 material 0 floors 0 clear -1 mirror -1 shake -1 wave -1 line 1 under 1 fog 0 balls 1");
		Row("level 3, no record: the launch look again", launch, given, false, Settings(), WeatherSettings::kNone, own);
		Row("level 4, a flood again after all that: as level 1", launch, given, true, flood, WeatherSettings::kRain, "cut 0 material 1 floors 1 clear -1 mirror -1 shake -1 wave -1 line 0 under 1 fog 0 balls 1");

		// the game's side of it: the given words and the launch look are kept for the run and never cleared or taken again, and every level's start puts the looks
		std::string const switches = TextOf("avpx/game/weather-water/weather_look_switches.h");
		std::string const game = TextOf("avpx/game/main/game.cpp");

		Check(CountOf(switches, ".word[which] = true;") == 1 && CountOf(switches, "word[which] = false") == 0 && CountOf(switches, "AvPxLook_GivenWords() = ") == 0 && CountOf(switches, "AvPxLook_Launch() = ") == 0 && CountOf(switches, "launch.taken = true;") == 1 && CountOf(switches, "taken = false") == 1 && CountOf(switches, "if (launch.taken)") == 1,
			"the given words are only ever set, never cleared; the launch look is taken once, then kept");
		Check(CountOf(game, "AvPxLook_Put();") == 1, "game.cpp puts the looks at every level's start (it is the level's start function, not a first-level one)");
	}

	printf("nothing carries over from the last level\n");
	{
		Look const first = WeatherLook::Made(none, nothing, true, Flood(), WeatherSettings::kRain);
		Look const second = WeatherLook::Made(none, nothing, false, Settings(), WeatherSettings::kNone);

		Check(first.cut && first.floors && WeatherLook::Same(second, none), "a level that floods, then one with no record: the second is the launch words' look again, made from them and the record alone");
	}

	printf("the log's line for each switch says where it came from\n");
	{
		Settings s = Flood();
		Given given;
		std::string says[WeatherLook::kSwitchCount];

		given.word[WeatherLook::kHeightFog] = true;
		s.hidesFloor = 20;
		WeatherLook::Made(none, given, true, s, WeatherSettings::kRain, says);
		Check(says[WeatherLook::kHeightFog] == "height fog off (the launch word)", "a switch a word set says so: [" + says[WeatherLook::kHeightFog] + "]");
		Check(says[WeatherLook::kClear] == "floor hidden 20 (the level's record)", "a switch the record set says so: [" + says[WeatherLook::kClear] + "]");
		Check(says[WeatherLook::kMirror] == "sky mirror the game's own (the level's record)", "a number at the record's default is the game's own: [" + says[WeatherLook::kMirror] + "]");
		WeatherLook::Made(none, nothing, false, Settings(), WeatherSettings::kNone, says);
		Check(says[WeatherLook::kCover] == "cut off (the game's own)" && says[WeatherLook::kSnowBalls] == "snow edge balls on (the game's own)", "a level with no record says the game's own: [" + says[WeatherLook::kCover] + "] [" + says[WeatherLook::kSnowBalls] + "]");

		bool every = true;

		for (int i = 0; i < WeatherLook::kSwitchCount; i++)
		{
			every = every && !says[i].empty() && WeatherLook::kSwitchNames[i][0];
		}

		Check(every, "every switch has a line and a name");
	}

	printf("the game's side: every launch word says so, and the level's start makes the looks afresh before anything reads them\n");
	{
		std::string const winmain = TextOf("avpx/game/main/winmain.cpp");
		std::string const game = TextOf("avpx/game/main/game.cpp");
		std::string const projload = TextOf("avpx/game/levels/projload.cpp");
		std::string const switches = TextOf("avpx/game/weather-water/weather_look_switches.h");
		bool everyWord = !winmain.empty();

		// each switch the record can set has a launch word that says it was given (winmain.cpp), so that the word wins
		for (int i = 0; i < WeatherLook::kSwitchCount; i++)
		{
			static char const *const names[WeatherLook::kSwitchCount] = { "kCover", "kMaterial", "kFloors", "kClear", "kMirror", "kShake", "kWave", "kEdgeLine", "kUnderwater", "kHeightFog", "kSnowBalls" };

			everyWord = everyWord && CountOf(winmain, std::string("AvPxLook_WordGiven(WeatherLook::") + names[i] + ");") >= 1;
		}

		Check(everyWord, "winmain.cpp says a launch word was given for each of the " + std::to_string((int)WeatherLook::kSwitchCount) + " switches");
		Check(CountOf(winmain, "AvPxLook_WordGiven(WeatherLook::kCover);") == 3 && CountOf(winmain, "AvPxLook_WordGiven(WeatherLook::kMaterial);") == 3, "the cover word (cut, stencil, map) and the material word (water, waterpairs, snow) each say it in all three of their branches");

		size_t const put = game.find("AvPxLook_Put();");
		size_t const make = game.find("AvPxBuildUp_Make();");

		Check(put != std::string::npos && make != std::string::npos && put < make && CountOf(game, "AvPxLook_Put();") == 1, "game.cpp makes the looks at the level's start, once, before the build-up reads them");
		Check(CountOf(projload, "levelWeather = WeatherSettings::Settings();") == 1 && CountOf(projload, "levelWeather = read;") == 1, "projload.cpp keeps the record's settings when it reads them and forgets them with the level");
		Check(CountOf(switches, "AvPxLook_TakeLaunch();") == 1 && CountOf(switches, "UnderwaterLine_Set(made.edgeLine);") == 1 && CountOf(switches, "Underwater_Set(made.underwater);") == 1 && CountOf(switches, "HeightFog_On() = made.heightFog;") == 1
			&& CountOf(switches, "AvPxSnowCover_Cut() = made.cut;") == 1 && CountOf(switches, "AvPxCardMaterial_Asked() = made.material;") == 1 && CountOf(switches, "AvPxCardFloors_Asked() = made.floors;") == 1,
			"the glue puts every switch it takes");
	}

	printf("%d checks, %d failed\n", checks, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
