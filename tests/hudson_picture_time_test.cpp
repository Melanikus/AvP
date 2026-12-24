// hudson_picture_time_test.cpp: THE LOG LINE A HUDSON PICTURE GETS, WITH ITS BUILD-UP TIME (avpx/testing/hudson/hudson_picture_time.h). Written 2026-12-24 for the AvP port.
// INTENT held here: no picture is read without its time. Every picture the runner keeps is followed in the log by one line with its name and the seconds the weather's build-up had
// been stepped when it was taken; a picture younger than the wait the run asked for says so in capitals. Two kinds of row:
//   - THE LINE: what it says for a picture with a build-up, with none, with a wait asked and not yet kept, with a clock that is no number;
//   - THE WIRING (SOURCE rows, read from the game's own files): both places that keep a picture say the line right after "hudson: saved"; the build-up counts the seconds it is stepped and
//     the step reports it prints, starts them again with the level, and gives them out; and a "hudson: saved" with no line after it cannot be added without a row going red (the count of
//     the places that keep a picture is held to the count of the lines).
//
// Each check prints "ok" or "FAILED"; the last line says "<n> checks, <m> failed", and the test gives back 1 when any failed.

#include <math.h>
#include <stdio.h>
#include <string.h>

#include <string>

#include "hudson_picture_time.h"

static int checks = 0, checksFailed = 0;

static void Check(bool ok, std::string const &what)
{
	checks++;
	checksFailed += ok ? 0 : 1;
	printf("  %s  %s\n", ok ? "ok    " : "FAILED", what.c_str());
}

static void Same(std::string const &got, std::string const &wanted, std::string const &what)
{
	Check(got == wanted, what + (got == wanted ? "" : ": got [" + got + "], wanted [" + wanted + "]"));
}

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
		for (size_t i = 0; i < got; i++)
		{
			if (buffer[i] != '\r')
			{
				text += buffer[i];
			}
		}
	}

	fclose(file);
	return text;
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

int main()
{
	using namespace HudsonPictureTime;

	printf("the line\n");
	Same(Line("walk-2s.png", true, 129.84, 26, 120), "hudson: picture walk-2s.png at 129.8 s of build-up, 26 step reports before it, the run asked for a wait of 120 s", "a picture after its wait");
	Same(Line("walk-2s.png", true, 120.0, 24, 120), "hudson: picture walk-2s.png at 120.0 s of build-up, 24 step reports before it, the run asked for a wait of 120 s", "exactly the wait: not young");
	Same(Line("walk-2s.png", true, 119.95, 23, 120), "hudson: picture walk-2s.png at 120.0 s of build-up, 23 step reports before it, the run asked for a wait of 120 s: TOO YOUNG: THIS PICTURE IS 120.0 s OF BUILD-UP AND THE RUN ASKED FOR 120 s",
		"a picture a twentieth of a second short of its wait is young, and the line shows it rounded: the capitals say it");
	Same(Line("walk-b01.png", true, 4.8, 0, 120), "hudson: picture walk-b01.png at 4.8 s of build-up, 0 step reports before it, the run asked for a wait of 120 s: TOO YOUNG: THIS PICTURE IS 4.8 s OF BUILD-UP AND THE RUN ASKED FOR 120 s",
		"the picture of 12-24 that was read at under 5 s: 0 reports, young");
	Same(Line("room1-view1.png", true, 7.25, 0, 0), "hudson: picture room1-view1.png at 7.3 s of build-up, 0 step reports before it", "no wait asked: the time alone, never young");
	Same(Line("room1-view1.png", false, 0.0, 0, 0), "hudson: picture room1-view1.png at no build-up: this level has none running", "no build-up running");
	Same(Line("walk-2s.png", false, 0.0, 0, 120), "hudson: picture walk-2s.png at no build-up: this level has none running, and the run asked for a wait of 120 s that nothing counts", "a wait asked and nothing to count it by: said, not called young");
	Same(Line("walk-2s.png", true, NAN, 3, 120), "hudson: picture walk-2s.png at no number s of build-up, 3 step reports before it, the run asked for a wait of 120 s", "a clock that is no number is said so, and is never called young or old");
	Same(Line("walk-2s.png", true, -3.0, 0, 0), "hudson: picture walk-2s.png at no number s of build-up, 0 step reports before it", "a clock below 0 is no clock");
	Same(Line(nullptr, true, 1.0, 0, 0), "hudson: picture ? at 1.0 s of build-up, 0 step reports before it", "no name");
	Same(Line("a.png", true, 1234567.0, 4000, 0), "hudson: picture a.png at 1234567.0 s of build-up, 4000 step reports before it", "a long run");
	Check(IsYoung(true, 4.8, 120) && !IsYoung(true, 130.0, 120) && !IsYoung(false, 0.0, 120) && !IsYoung(true, 4.8, 0) && !IsYoung(true, NAN, 120), "young: only with a wait asked, a build-up running and a real clock under it");

	printf("the wiring: the places that keep a picture, and the build-up's clock\n");
	{
		std::string const hudson = TextOf("avpx/testing/hudson/hudson.cpp");
		std::string const buildup = TextOf("avpx/game/weather-water/avpx_weather_buildup.cpp");
		std::string const header = TextOf("avpx/game/weather-water/avpx_weather_buildup.h");

		int const saved = CountOf(hudson, "LogString(std::string(\"hudson: saved \") + name");
		int const said = CountOf(hudson, "SayThePictureTime(name);");

		Check(saved == 2, "hudson.cpp has two places that keep a picture and say so: " + std::to_string(saved));
		Check(said == saved, "each of them is followed by the picture-time line (the count of lines is the count of the places): " + std::to_string(said) + " of " + std::to_string(saved));
		Check(CountOf(hudson, "HudsonPictureTime::Line(") == 1 && CountOf(hudson, "AvPxBuildUp_SecondsStepped()") == 1 && CountOf(hudson, "AvPxBuildUp_ReportsPrinted()") == 1 && CountOf(hudson, "AvPxBuildUp_IsStepping()") == 1,
			"the line is made in one place, from the build-up's three answers");
		Check(CountOf(hudson, "plan.walkSaid ? plan.walkDwellSeconds : 0") == 1, "the wait a picture is held to is the walk's walkdwell=, and none for a run with no walk");
		Check(CountOf(header, "double AvPxBuildUp_SecondsStepped();") == 1 && CountOf(header, "int AvPxBuildUp_ReportsPrinted();") == 1 && CountOf(header, "bool AvPxBuildUp_IsStepping();") == 1, "the build-up gives out its three answers");
		Check(CountOf(buildup, "steppedSeconds += seconds;") == 1 && CountOf(buildup, "reportsPrinted++;") == 1 && CountOf(buildup, "steppedSeconds = 0.0;") >= 1 && CountOf(buildup, "reportsPrinted = 0;") >= 1,
			"the build-up adds each frame's seconds as it steps, counts each report it prints, and starts both again with the level");
	}

	printf("%d checks, %d failed\n", checks, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
