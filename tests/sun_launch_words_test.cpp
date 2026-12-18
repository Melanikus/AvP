// The test for avpx/game/weather-water/sun_launch_words.h, which reads the sun's five launch words: -rendersun, -rendersuntime=, -rendersunat=,
// -rendersuncolour= and -rendersunshare=. Written 2026-12-07 for the AvP port.
//
// WHY IT WAS WRITTEN: in a black hole run of 2026-12-06 the launch line said -rendersun -rendersunat=90,8 -rendersuncolour=255237222
// -rendersunshare=10, and the log said the colour and the share took, and then that -rendersunat= put up a human's sun at full strength
// in a human's colour. The sun the run showed had lost its tenth of the light: -rendersunat= was read after the two words that change the
// sun, and put a new sun up in place of the one they had changed. It put back a human's colour too, which that run didn't show only
// because the colour it asked for, 255 237 222, is a human's sun's own; a green star loses its green the same way. So here every word is
// tried alone, and then the words that put a sun up beside the words that change it, in several orders on the line, and each must keep
// what the other did.
//
// Tried:
// - ALONE: no word changes nothing; each word alone does what it says, and a word whose numbers are wrong is refused and says so
//   (Tao 3: the launch line is typed, so it is hostile until each character has been looked at).
// - TOGETHER: the 2026-12-06 run's own four words; -rendersunat= with the share and with the colour; the share and the colour on the
//   sun of each word that puts one up; and the same words in other orders on the line give the same sun.
// - ONE PLACE WINS: -rendersuntime= and -rendersunat= both put a sun up at a place; -rendersunat= is read after it, so its place stands.
//
// tests/build.ps1 compiles this, and the program gives back a non-zero result if any check failed. It uses no files, no graphics card
// and none of the game.

#include <stdio.h>
#include <string.h>

#include <string>
#include <vector>

#include "sun_launch_words.h"

static int checksDone = 0;
static int checksFailed = 0;

static void Check(bool good, const std::string &what)
{
	checksDone++;
	printf("  %s  %s\n", good ? "ok" : "FAILED", what.c_str());

	if (!good)
	{
		checksFailed++;
	}
}

// The words as a run's launch line would give them. The finder is the test's own: winmain.cpp's devNumber also says when a word was asked
// for without -dev, which isn't tried here
static SunLaunchWords::Answer ReadLine(const char *line, const SunSums::Sun &before)
{
	auto const find = [line](const char *name) { return CommandLineFindSwitch(line, name); };
	return SunLaunchWords::Read(before, find);
}

// The sun as it stands before any word, in sun_light.cpp: a human's sun's place and colour, at no strength
static SunSums::Sun NoSun()
{
	SunSums::Sun sun = SunSums::HumanSun();
	sun.strength = 0;
	return sun;
}

static bool SameSun(const SunSums::Sun &a, const SunSums::Sun &b)
{
	return a.direction == b.direction && a.height == b.height && a.strength == b.strength && a.red == b.red && a.green == b.green &&
		a.blue == b.blue;
}

static std::string Said(const SunSums::Sun &sun)
{
	return "at " + std::to_string(sun.direction) + " degrees, " + std::to_string(sun.height) + " high, strength " + std::to_string(sun.strength) +
		", colour " + std::to_string(sun.red) + " " + std::to_string(sun.green) + " " + std::to_string(sun.blue);
}

static bool Took(const SunLaunchWords::Answer &answer, const char *word)
{
	for (const std::string &taken : answer.took)
	{
		if (taken == word)
		{
			return true;
		}
	}
	return false;
}

static bool LogSays(const SunLaunchWords::Answer &answer, const char *words)
{
	for (const std::string &line : answer.lines)
	{
		if (line.find(words) != std::string::npos)
		{
			return true;
		}
	}
	return false;
}

// ---- Each word alone

static void Alone()
{
	SunSums::Sun const human = SunSums::HumanSun();

	SunLaunchWords::Answer const none = ReadLine("-dev -level genshd1", NoSun());
	Check(!none.sunChanged && SameSun(none.sun, NoSun()) && none.took.empty() && none.lines.empty() && !none.skyLeftAsked,
		"with no sun word on the line, the sun is left as it was and nothing is said");

	SunLaunchWords::Answer const sun = ReadLine("-dev -rendersun", NoSun());
	Check(sun.sunChanged && SameSun(sun.sun, human) && LogSays(sun, "(-rendersun;"), "-rendersun alone puts a human's sun up: " + Said(sun.sun));

	SunLaunchWords::Answer const at = ReadLine("-dev -rendersunat=90,8", NoSun());
	Check(at.sunChanged && at.sun.direction == 90 && at.sun.height == 8 && at.sun.strength == human.strength && at.sun.red == human.red &&
		at.sun.green == human.green && at.sun.blue == human.blue && Took(at, "-rendersunat="),
		"-rendersunat=90,8 alone puts a human's sun up at 90 degrees, 8 high: " + Said(at.sun));

	SunLaunchWords::Answer const time = ReadLine("-dev -rendersuntime=073032", NoSun());
	Check(time.sunChanged && time.sun.strength == human.strength && time.sun.height >= SunSums::kLowestHeight && Took(time, "-rendersuntime="),
		"-rendersuntime=073032 alone puts a human's sun up where half past seven at latitude 32 puts it: " + Said(time.sun));

	// a colour with no sun up keeps the place it was given, and a human's sun's strength
	SunSums::Sun placed = NoSun();
	placed.direction = 100;
	placed.height = 20;
	SunLaunchWords::Answer const colour = ReadLine("-dev -rendersuncolour=090255110", placed);
	Check(colour.sunChanged && colour.sun.direction == 100 && colour.sun.height == 20 && colour.sun.strength == human.strength &&
		colour.sun.red == 90 && colour.sun.green == 255 && colour.sun.blue == 110 && Took(colour, "-rendersuncolour="),
		"-rendersuncolour=090255110 alone colours a sun of a human's strength where the sun stood: " + Said(colour.sun));

	SunLaunchWords::Answer const share = ReadLine("-dev -rendersunshare=10", NoSun());
	Check(!share.sunChanged && SameSun(share.sun, NoSun()) && !share.skyLeftAsked && share.took.empty() && LogSays(share, "needs a sun already up"),
		"-rendersunshare=10 with no sun up is refused, and says it needs one");

	SunLaunchWords::Answer const least = ReadLine("-dev -rendersun -rendersunshare=1", NoSun());
	Check(least.sun.strength == 1 && least.skyLeftAsked && least.skyLeft > 0.0099f && least.skyLeft < 0.0101f,
		"-rendersunshare=1 leaves a strength of 1, never 0, since 0 is no sun: " + Said(least.sun));
}

// ---- Wrong numbers: refused, and the log says why (Tao 3)

static void Refused()
{
	struct Wrong
	{
		const char *line;
		const char *logSays;
		const char *why;
	};
	Wrong const wrongs[] = {
		{ "-dev -rendersunat=360,30", "-rendersunat= takes", "-rendersunat= with a direction past 359" },
		{ "-dev -rendersunat=90,0", "-rendersunat= takes", "-rendersunat= with a height of 0, where every shadow is endless" },
		{ "-dev -rendersunat=90", "-rendersunat= takes", "-rendersunat= with one number" },
		{ "-dev -rendersunat=", "-rendersunat= takes", "-rendersunat= with nothing after it" },
		{ "-dev -rendersuntime=0730", "-rendersuntime= takes HHMMLL", "-rendersuntime= with four digits" },
		{ "-dev -rendersuntime=253032", "-rendersuntime= takes HHMMLL", "-rendersuntime= at hour 25" },
		{ "-dev -rendersuntime=000032", "names a time with the sun down", "-rendersuntime= at midnight, with the sun down" },
		{ "-dev -rendersuncolour=256000000", "-rendersuncolour= takes RRRGGGBBB", "-rendersuncolour= with a red past 255" },
		{ "-dev -rendersuncolour=25500000", "-rendersuncolour= takes RRRGGGBBB", "-rendersuncolour= with eight digits" },
	};

	for (const Wrong &wrong : wrongs)
	{
		SunLaunchWords::Answer const answer = ReadLine(wrong.line, NoSun());
		Check(!answer.sunChanged && SameSun(answer.sun, NoSun()) && answer.took.empty() && LogSays(answer, wrong.logSays),
			std::string(wrong.why) + " is refused, the sun left as it was, and the log says so");
	}

	char const *const shares[] = { "-dev -rendersun -rendersunshare=0", "-dev -rendersun -rendersunshare=101", "-dev -rendersun -rendersunshare=10x",
		"-dev -rendersun -rendersunshare=" };
	char const *const shareWhy[] = { "a share of 0", "a share of 101", "a share of 10x", "a share of nothing" };

	for (int i = 0; i < 4; i++)
	{
		SunLaunchWords::Answer const answer = ReadLine(shares[i], NoSun());
		Check(SameSun(answer.sun, SunSums::HumanSun()) && !answer.skyLeftAsked && !Took(answer, "-rendersunshare=") &&
			LogSays(answer, "-rendersunshare= takes a whole number from 1 to 100"),
			std::string("-rendersunshare= with ") + shareWhy[i] + " is refused, and the human's sun keeps all its light");
	}
}

// ---- The words together: no word undoes another

static void Together()
{
	SunSums::Sun const human = SunSums::HumanSun();

	// The 2026-12-06 black hole run's own words, in its own order: a sun at 90 degrees, 8 high, in its colour, with a tenth of the light
	SunLaunchWords::Answer const run = ReadLine("-dev -renderair=0 -renderhole -rendersun -rendersunat=90,8 -rendersuncolour=255237222 -rendersunshare=10",
		NoSun());
	Check(run.sun.direction == 90 && run.sun.height == 8, "the black hole run's words: the sun stands where -rendersunat= put it: " + Said(run.sun));
	// (that run's colour is a human's sun's own, so this holds either way; the green star below is the colour's real test)
	Check(run.sun.red == 255 && run.sun.green == 237 && run.sun.blue == 222, "the black hole run's words: -rendersuncolour='s colour is kept: " + Said(run.sun));
	Check(run.sun.strength == human.strength * 10 / 100 && run.skyLeftAsked && run.skyLeft > 0.099f && run.skyLeft < 0.101f,
		"the black hole run's words: -rendersunshare=10's tenth of the light is kept, strength " + std::to_string(human.strength * 10 / 100) + ": " + Said(run.sun));
	Check(Took(run, "-rendersunat=") && Took(run, "-rendersuncolour=") && Took(run, "-rendersunshare="),
		"the black hole run's words: -rendersunat=, -rendersuncolour= and -rendersunshare= all took");

	// -rendersunat= with the share alone: the share needs a sun up, and -rendersunat= puts one up
	SunLaunchWords::Answer const atShare = ReadLine("-dev -rendersunat=270,55 -rendersunshare=10", NoSun());
	Check(atShare.sun.direction == 270 && atShare.sun.height == 55 && atShare.sun.strength == human.strength * 10 / 100 && Took(atShare, "-rendersunshare="),
		"-rendersunat=270,55 -rendersunshare=10: the sun at 270 degrees, 55 high, keeps a tenth of its light: " + Said(atShare.sun));

	// -rendersunat= with the colour alone
	SunLaunchWords::Answer const atColour = ReadLine("-dev -rendersunat=270,55 -rendersuncolour=090255110", NoSun());
	Check(atColour.sun.direction == 270 && atColour.sun.height == 55 && atColour.sun.strength == human.strength && atColour.sun.red == 90 &&
		atColour.sun.green == 255 && atColour.sun.blue == 110,
		"-rendersunat=270,55 -rendersuncolour=090255110: the sun at 270 degrees, 55 high, is green: " + Said(atColour.sun));

	// the share on -rendersuntime='s sun: its place, a half of its light
	SunLaunchWords::Answer const timeAlone = ReadLine("-dev -rendersuntime=073032", NoSun());
	SunLaunchWords::Answer const timeShare = ReadLine("-dev -rendersuntime=073032 -rendersunshare=50", NoSun());
	Check(timeShare.sun.direction == timeAlone.sun.direction && timeShare.sun.height == timeAlone.sun.height && timeShare.sun.strength == human.strength / 2,
		"-rendersuntime=073032 -rendersunshare=50: the clock's place, half the light: " + Said(timeShare.sun));

	// the same words in other orders on the line give the same sun: the order they are read in is the header's, not the line's
	char const *const orders[] = {
		"-dev -rendersunshare=10 -rendersuncolour=255237222 -rendersunat=90,8 -rendersun",
		"-dev -rendersuncolour=255237222 -rendersun -rendersunshare=10 -rendersunat=90,8",
		"-dev -rendersunat=90,8 -rendersunshare=10 -rendersun -rendersuncolour=255237222",
	};

	for (const char *order : orders)
	{
		SunLaunchWords::Answer const answer = ReadLine(order, NoSun());
		Check(SameSun(answer.sun, run.sun) && answer.skyLeftAsked && answer.skyLeft == run.skyLeft,
			std::string("the same four words as \"") + order + "\" give the same sun: " + Said(answer.sun));
	}
}

// ---- Two words that each put a sun up at a place: the one read last stands

static void OnePlaceWins()
{
	SunLaunchWords::Answer const answer = ReadLine("-dev -rendersuntime=073032 -rendersunat=270,55", NoSun());
	Check(answer.sun.direction == 270 && answer.sun.height == 55 && Took(answer, "-rendersuntime=") && Took(answer, "-rendersunat="),
		"-rendersuntime= and -rendersunat= together: -rendersunat= is read after it, so the sun stands at 270 degrees, 55 high: " + Said(answer.sun));
}

int main()
{
	Alone();
	Refused();
	Together();
	OnePlaceWins();

	printf("%d checks, %d failed\n", checksDone, checksFailed);
	return checksFailed ? 1 : 0;
}
