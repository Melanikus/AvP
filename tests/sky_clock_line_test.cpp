// The test for avpx/game/weather-water/sky_clock_line.h: the developer's word -dev -renderskyclock, the star system's clock as a line of the log. Written 2026-12-28 for the AvP port. Pure: no renderer, no game state.

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <algorithm>
#include <fstream>
#include <sstream>
#include <string>

#include "sky_clock_line.h"

static int checks = 0;
static int failed = 0;

static void Check(bool good, char const *what)
{
	printf("  %s  %s\n", good ? "ok" : "FAILED", what);
	checks++;
	failed += good ? 0 : 1;
}

static std::string ReadSourceFile(char const *name)
{
	// /FC in this test's settings makes __FILE__ the whole path of this file, so the repository's top is found from it
	std::string path = __FILE__;
	std::string::size_type const tests = path.rfind("tests");

	if (tests == std::string::npos)
	{
		return "";
	}

	std::ifstream file((path.substr(0, tests) + name).c_str(), std::ios::binary);
	std::stringstream all;

	all << file.rdbuf();

	std::string text = all.str();

	text.erase(std::remove(text.begin(), text.end(), '\r'), text.end());
	return text;
}

// The text of a function: from its signature to the first line that is a lone closing brace
static std::string BodyOf(std::string const &text, char const *signature)
{
	std::string::size_type const from = text.find(signature);
	std::string::size_type const to = from == std::string::npos ? std::string::npos : text.find("\n}", from);

	return to == std::string::npos ? std::string() : text.substr(from, to - from);
}

int main()
{
	puts("the word: off until it is asked");
	{
		Check(!SkyClockLine::Asked(), "nothing is asked at the start");
		Check(!SkyClockLine::Due(SkyClockLine::Asked(), 5000, 0), "so no line is due, even on a first frame");
		SkyClockLine::Ask(true);
		Check(SkyClockLine::Asked(), "asked");
		SkyClockLine::Ask(false);
		Check(!SkyClockLine::Asked(), "and taken back");
	}

	puts("when a line is due while a system is on");
	{
		Check(SkyClockLine::Due(true, 5000, 0), "the first frame after a put-on (the last line's time is 0) is due");
		Check(!SkyClockLine::Due(true, 5000 + 9999, 5000), "9.999 s after the last line, none");
		Check(SkyClockLine::Due(true, 5000 + 10000, 5000), "10 s after it, one");
		Check(SkyClockLine::Due(true, 4000, 5000), "a machine clock that went back is due, never held back");
		Check(SkyClockLine::kEverySeconds == 10, "the interval is 10 s");
	}

	puts("the line's words");
	{
		Check(SkyClockLine::Line(true, 12345, false, "PULSAR PAIR", 16, "every 10 s") == "sky clock: 12345 running, system PULSAR PAIR (every 10 s)", "a running clock, the system's name, and where the line is from");
		Check(SkyClockLine::Line(true, 0, true, "SOL", 16, "put on") == "sky clock: 0 held, system SOL (put on)", "a held clock at 0 says held");
		Check(SkyClockLine::Line(false, 99, true, "SOL", 16, "unload") == "sky clock: off, no system (unload)", "no system on: off, whatever the other numbers are");
		Check(SkyClockLine::Line(true, 7, false, "AB", 16, "unload").find("system AB (") != std::string::npos, "a name stops at its first 0");
		char const twisted[8] = { 'A', '\n', 'B', (char)0xC3, 'C', 0, 'X', 'Y' };
		Check(SkyClockLine::SafeName(twisted, sizeof(twisted)) == "A?B?C", "a byte a log line cannot hold is a '?' (a new line, a byte over 126)");
		char const noEnd[4] = { 'W', 'X', 'Y', 'Z' };
		Check(SkyClockLine::SafeName(noEnd, sizeof(noEnd)) == "WXYZ", "a name with no 0 is read no further than its own bytes");
		Check(SkyClockLine::SafeName(nullptr, 4).empty(), "no name is no letters");
	}

	puts("SOURCE: sun_light.cpp says the line at the unload, the put-on and every 10 s");
	{
		std::string const sun = ReadSourceFile("avpx/game/weather-water/sun_light.cpp");
		std::string const set = BodyOf(sun, "void SunLight_SetSystem(");
		std::string const place = BodyOf(sun, "static void PlaceFromTheSystem()");
		std::string::size_type const take = set.find("StarClockKeep::Take(");
		std::string::size_type const unload = set.find("SunLight_SayTheSkyClock(system ? \"taken off by the next put-on\" : \"unload\");");
		std::string::size_type const putOn = set.rfind("SunLight_SayTheSkyClock(\"put on\");");
		std::string::size_type const keepRestore = set.find("if (keep.KeepsFor(systemNow))");

		Check(!set.empty() && !place.empty(), "sun_light.cpp is read and holds SunLight_SetSystem and PlaceFromTheSystem");
		Check(unload != std::string::npos && take != std::string::npos && unload < take, "SetSystem says the old system's clock first, before anything is zeroed");
		Check(unload != std::string::npos && set.find("if (system == nullptr || systemOn)") != std::string::npos && set.find("if (system == nullptr || systemOn)") < unload, "and only for an unload or when a system was on");
		Check(putOn != std::string::npos && keepRestore != std::string::npos && putOn > keepRestore, "SetSystem says the put-on's clock last, after the editor's kept clock is put back");
		Check(set.find("SunLight_SayTheSkyClock(\"put-on refused: no sun\");") != std::string::npos, "and says when a system is refused");
		Check(set.find("skyClockLoggedAt = 0;") != std::string::npos, "a set makes the next frame say the clock again");
		std::string::size_type const due = place.find("SkyClockLine::Due(SkyClockLine::Asked(), now, skyClockLoggedAt)");
		std::string::size_type const early = place.find("if (systemSkyAt == now && systemSkyCount > 0)");

		Check(due != std::string::npos && early != std::string::npos && due < early, "PlaceFromTheSystem asks whether a line is due before its early return");
		Check(place.find("SunLight_SayTheSkyClock(\"every 10 s\");") != std::string::npos, "and says it as 'every 10 s'");
		std::string const say = BodyOf(sun, "void SunLight_SayTheSkyClock(");

		Check(!say.empty() && say.find("if (!SkyClockLine::Asked())") != std::string::npos && say.find("LogString(SkyClockLine::Line(") != std::string::npos, "SunLight_SayTheSkyClock writes nothing without the word");
		Check(say.find("systemOn ? SystemClockAt(SkyClockNow()) : 0") != std::string::npos && say.find("systemOn && systemClockHeld") != std::string::npos, "and reads the clock and its hold only with a system on");
	}

	puts("SOURCE: savegame.cpp says the line right after a saved game is loaded; winmain.cpp reads the word once");
	{
		std::string const save = ReadSourceFile("avpx/game/levels/savegame.cpp");
		std::string const load = BodyOf(save, "void LoadSavedGame()");
		std::string::size_type const loaded = load.find("LogString(\"save: loaded\");");
		std::string::size_type const say = load.find("SunLight_SayTheSkyClock(\"right after the saved game was loaded\");");

		Check(!load.empty() && loaded != std::string::npos, "savegame.cpp is read and LoadSavedGame ends with 'save: loaded'");
		Check(say != std::string::npos && loaded != std::string::npos && say > loaded, "the clock is said after 'save: loaded', when the load has ended");
		std::string const main = ReadSourceFile("avpx/game/main/winmain.cpp");
		std::string::size_type const word = main.find("if (devSwitch(\"-renderskyclock\"))");
		std::string const after = word == std::string::npos ? std::string() : main.substr(word, 400);

		Check(word != std::string::npos, "winmain.cpp reads -renderskyclock through devSwitch, so it needs -dev");
		Check(after.find("SkyClockLine::Ask(true);") != std::string::npos && after.find("LogString(") != std::string::npos, "and asks the word and says so once in the log");
		Check(main.find("SkyClockLine::Ask(") != std::string::npos && main.find("SkyClockLine::Ask(") == main.rfind("SkyClockLine::Ask("), "nothing else in winmain.cpp asks it");
	}

	printf("%d checks, %d failed\n", checks, failed);

	return failed == 0 ? 0 : 1;
}
