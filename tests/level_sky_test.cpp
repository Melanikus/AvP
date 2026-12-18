// The plan that puts a level's own sun on (avpx/game/weather-water/level_sky.h): what each choice gives the sun's setters, which ones the launch words keep
// instead, and which levels put nothing on. Written 2026-12-06 for the AvP port.
//
// What it checks: a level of every default gives the sun the films had (G, OUR SUN at 90, a day of 24 seconds from 5 in the morning at
// latitude 32, Earth's air), but with no label, as a saved level has; NO SUN, a star past the table, and a show of suns running put
// nothing on; each kind of star its own colour, the pulsar its turns and jets, a black hole the human sun's colour and the level's
// strength and share (it lights nothing at any share, sun_light.cpp: they are how bright it is drawn); strength x
// share / 100, never under 1; the three paths, and an hour with the sun down being night; the dots only under CDSE-QDOT; each launch
// word keeping its own choices and no others, a refused one (never taken) keeping none, and the log's list of them in the table's order;
// and a black hole's numbers the game doesn't draw yet named, and its own not.

#include <stdio.h>
#include <string.h>

#include <string>
#include <vector>

#include "level_sky.h"

static int checksDone = 0;
static int checksFailed = 0;

static void Check(bool good, const char *what)
{
	checksDone++;
	printf("  %s  %s\n", good ? "ok" : "FAILED", what);

	if (!good)
	{
		checksFailed++;
	}
}

// The game's two launch word stores are projload.cpp's; this test hands PlanFor its own lists, so they are only stand-ins here
void LevelSky_LaunchWordTook(const char *)
{
}

const std::vector<std::string> &LevelSky_LaunchWordsTaken()
{
	static const std::vector<std::string> none;

	return none;
}

static const std::vector<std::string> kNoneTaken;

static SunSums::Sun Off()
{
	SunSums::Sun sun = SunSums::HumanSun();

	sun.strength = 0;
	return sun;
}

static LevelSky::Plan PlanOf(const SunSettings::Settings &level, const std::vector<std::string> &taken = kNoneTaken, float skyLeft = 1.0f)
{
	return LevelSky::PlanFor(level, taken, Off(), skyLeft, false);
}

static void TestTheDefaults()
{
	SunSettings::Settings const level = SunSettings::Defaults();
	LevelSky::Plan const plan = PlanOf(level);
	SunSums::Star const &g = SunSums::StarNumber(SunSettings::kOurSun - SunSettings::kFirstKind);

	Check(plan.putOn && plan.why.empty() && plan.overridden.empty() && plan.notDrawn.empty(), "a level of every default puts its sun on, with nothing kept by a launch word");
	Check(plan.starSet && plan.red == g.red && plan.green == g.green && plan.blue == g.blue && plan.pulsarTurns == 0 && !plan.hole, "G, OUR SUN's colour, steady, no hole");
	Check(plan.strengthSet && plan.strength == 90 && plan.skyLeftSet && plan.skyLeft == 1.0f, "at 90, all of its light, and all of the level's sky");
	Check(plan.pathSet && plan.dayRuns && plan.daySeconds == 24.0f && plan.startMinutes == 300 && plan.latitude == 32 && !plan.night, "a day of 24 seconds from 5 in the morning at latitude 32");
	Check(plan.airSet && plan.air == 0 && plan.thicknessSet && plan.thickness == -1 && plan.mirrorSet && !plan.mirror && plan.banksSet && plan.banks == 1,
		"Earth's air, a lattice as thick as its cargo bears, not the mirror kind, the game's banks");
	Check(!plan.dotsSet && !plan.jetsSet && plan.labelSet && !plan.label, "no dots (not CDSE-QDOT), no jets (not a pulsar), and no label (a saved level shows none)");
}

static void TestNothingPutOn()
{
	SunSettings::Settings level = SunSettings::Defaults();

	level.star = SunSettings::kNoSun;
	Check(!PlanOf(level).putOn && !PlanOf(level).starSet && !PlanOf(level).strengthSet, "NO SUN puts nothing on: the level plays as before");

	level.star = SunSettings::kStarChoices;
	Check(!PlanOf(level).putOn, "a star past the table puts nothing on");

	level.star = -5;
	Check(!PlanOf(level).putOn, "and so does one under it");

	level = SunSettings::Defaults();
	Check(!LevelSky::PlanFor(level, kNoneTaken, Off(), 1.0f, true).putOn, "a show of suns running puts nothing on");
}

static void TestTheStars()
{
	SunSettings::Settings level = SunSettings::Defaults();

	level.star = SunSettings::kPulsar;
	level.pulsarTurns = 33;
	level.jets = 2;

	LevelSky::Plan plan = PlanOf(level);

	Check(plan.red == SunSums::kPulsarRed && plan.green == SunSums::kPulsarGreen && plan.blue == SunSums::kPulsarBlue && plan.pulsarTurns == 33 && !plan.hole,
		"a pulsar: its own colour and its turns");
	Check(plan.jetsSet && plan.jets == 2, "and its jets");

	level.star = SunSettings::kBlackHole;
	plan = PlanOf(level);

	SunSums::Sun const human = SunSums::HumanSun();

	Check(plan.hole && plan.pulsarTurns == 0 && plan.red == human.red && plan.green == human.green && plan.blue == human.blue && !plan.jetsSet,
		"a black hole: the human sun's colour, no pulsar, no jets");
	Check(plan.strength == 90 && plan.skyLeft == 1.0f, "a black hole: its strength and share as the level chose them (how bright it is drawn)");

	level.star = SunSettings::kOwnColour;
	level.red = 7;
	level.green = 8;
	level.blue = 9;
	plan = PlanOf(level);
	Check(plan.red == 7 && plan.green == 8 && plan.blue == 9 && plan.pulsarTurns == 0 && !plan.hole, "its own colour");

	for (int kind = 0; kind < SunSums::kStars; kind++)
	{
		level.star = SunSettings::kFirstKind + kind;
		plan = PlanOf(level);

		SunSums::Star const &star = SunSums::StarNumber(kind);

		if (!(plan.red == star.red && plan.green == star.green && plan.blue == star.blue))
		{
			Check(false, "every kind of star its own colour");
			return;
		}
	}

	Check(true, "every kind of star its own colour");
}

static void TestTheStrength()
{
	SunSettings::Settings level = SunSettings::Defaults();

	level.strength = 200;
	level.share = 25;
	Check(PlanOf(level).strength == 50 && PlanOf(level).skyLeft == 0.25f, "strength 200 at a share of 25: 50, and a quarter of the sky");

	level.strength = 1;
	level.share = 1;
	Check(PlanOf(level).strength == 1, "never under 1, since 0 is no sun");
}

static void TestThePaths()
{
	SunSettings::Settings level = SunSettings::Defaults();

	level.path = SunSettings::kStandsWherePut;
	level.direction = 270;
	level.height = 55;

	LevelSky::Plan plan = PlanOf(level);

	Check(plan.pathSet && !plan.dayRuns && plan.direction == 270 && plan.height == 55 && !plan.night, "standing where put");

	level.path = SunSettings::kStandsAtAnHour;
	level.startMinutes = 15 * 60;
	level.latitude = 32;
	plan = PlanOf(level);

	int direction = 0;
	int height = 0;

	SunSums::SunByTheClock(15 * 60, 32, &direction, &height);
	Check(plan.pathSet && !plan.dayRuns && plan.direction == direction && plan.height == height && !plan.night && plan.strength == 90, "standing at 3 in the afternoon: where the clock has it");

	level.startMinutes = 0;
	plan = PlanOf(level);
	Check(plan.night && plan.strengthSet && plan.strength == 0, "standing at midnight: night, no sun");
}

static void TestTheDots()
{
	SunSettings::Settings level = SunSettings::Defaults();
	int dotsAir = -1;

	for (int air = 0; air < SunSums::kAirs; air++)
	{
		if (strcmp(SunSums::AirOf(air).name, SunSums::kDotsAir) == 0)
		{
			dotsAir = air;
		}
	}

	level.dots = 40;
	Check(!PlanOf(level).dotsSet, "dots under Earth's air: not used");

	level.air = dotsAir;
	Check(dotsAir >= 0 && PlanOf(level).dotsSet && PlanOf(level).dots == 40, "dots under CDSE-QDOT: used");
}

static void TestTheLaunchWords()
{
	SunSettings::Settings level = SunSettings::Defaults();
	LevelSky::Plan plan = PlanOf(level, { "-renderair=" });

	Check(!plan.airSet && plan.thicknessSet && plan.starSet && plan.pathSet && plan.overridden == "air (-renderair=)", "-renderair= keeps the air alone, and the log names it");

	plan = PlanOf(level, { "-rendersunday=" });
	Check(!plan.pathSet && plan.starSet && plan.strengthSet && plan.overridden == "path (-rendersunday=), day_seconds (-rendersunday=)",
		"-rendersunday= keeps the path and the day's length, named in the table's order");

	plan = PlanOf(level, { "-renderhole", "-renderlatticemirror", "-rendersunlabel" });
	Check(!plan.starSet && !plan.mirrorSet && !plan.labelSet && plan.strengthSet && plan.airSet && plan.overridden == "star (-renderhole), label (-rendersunlabel), mirror (-renderlatticemirror)",
		"three launch words keep three choices, and the strength, the air and the rest are the level's");

	plan = PlanOf(level, { "-rendersunshare=" }, 0.10f);
	Check(!plan.skyLeftSet && plan.strengthSet && plan.strength == 9, "-rendersunshare= keeps its share: the level's 90 at its tenth is 9, and the sky as it left it");

	plan = PlanOf(level, { "-rendersun", "-rendersunat" });
	Check(plan.overridden.empty() && plan.pathSet && plan.starSet, "a word that is only the start of another, or another word, keeps nothing");

	level.star = SunSettings::kPulsar;
	plan = PlanOf(level, { "-renderjets=" });
	Check(plan.starSet && plan.pulsarTurns == 20 && !plan.jetsSet && plan.overridden == "jets (-renderjets=)", "-renderjets= keeps a pulsar's jets alone");

	plan = PlanOf(SunSettings::Defaults(), { "-renderjets=" });
	Check(plan.overridden.empty() && !plan.jetsSet, "and a star that isn't a pulsar has no jets for it to keep");

	Check(LevelSky::OverriddenBy("-rendersunday=, -rendersuntime=, -rendersunat=", { "-rendersunat=" }) == "-rendersunat=" &&
		LevelSky::OverriddenBy("-rendersunday=, -rendersuntime=, -rendersunat=", { "-rendersuntime" }).empty() &&
		LevelSky::OverriddenBy(nullptr, { "-renderair=" }).empty() && LevelSky::OverriddenBy("-renderair=", {}).empty(),
		"a row's words are matched whole, each between \", \"");
}

static void TestTheHolesNumbers()
{
	SunSettings::Settings level = SunSettings::Defaults();

	level.star = SunSettings::kBlackHole;
	Check(PlanOf(level).notDrawn.empty(), "a black hole of the defaults: its numbers are the game's own");

	// one more than what is drawn, so each differs whatever sun_light.h's numbers are; the words are made from them, not typed
	int const tiltDrawn = (int)(SunSums::kHoleTilt * 100.0f + 0.5f);

	level.holeTilt = tiltDrawn + 1;
	level.holeTurns = SunSums::kHoleTurnsAMinute + 1;

	std::string const named = "hole_tilt " + std::to_string(tiltDrawn + 1) + " (drawn as " + std::to_string(tiltDrawn) + "), hole_turns "
		+ std::to_string(SunSums::kHoleTurnsAMinute + 1) + " (drawn as " + std::to_string(SunSums::kHoleTurnsAMinute) + ")";

	Check(PlanOf(level).notDrawn == named, "others are named, with what is drawn instead");

	level.star = SunSettings::kOurSun;
	Check(PlanOf(level).notDrawn.empty(), "and a star that isn't a hole has none");
}

int main()
{
	TestTheDefaults();
	TestNothingPutOn();
	TestTheStars();
	TestTheStrength();
	TestThePaths();
	TestTheDots();
	TestTheLaunchWords();
	TestTheHolesNumbers();

	printf("%d checks, %d failed\n", checksDone, checksFailed);
	return (checksFailed == 0) ? 0 : 1;
}
