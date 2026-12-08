// pulsar_stand_in_test: THE PULSAR'S STAND-IN and the sums of its own lens (3dc/pulsar_stand_in.h). Written 2026-12-08 for the AvP port.
//
// WORDS: no word asks for nothing; a name is read with _ for each space, up to the record's 31 letters, and a longer one, an empty one or one
// with a letter that is not printable is refused and said; the turns are a whole number from 1 to kMostTurns, anything else refused and said,
// with kDefaultTurns kept.
// PULSAR IN: the named body when it is a star of the system and not its sun; else -1, and why: not named, no such body, not a star, the sun.
// THE SUMS: a pulsar going round a hole on a flat circle reaches, at the most, its circle's radius behind the hole along a line in the circle's
// plane, and nothing along the line square to it (each to the sampling's share); f is behind over most, held to 0 to 1, 0 for no most or a
// sum that is not a number; the cover rises smoothly from nothing at f 0 to all at kCoverRamp; a beam's slope has the sign of where it
// points, grows as it shows less across the sky, and is 0 when it shows nothing or a number is none, never past kMostF.

#include <math.h>
#include <stdio.h>
#include <string.h>

#include <string>

#include "pulsar_stand_in.h"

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

static PulsarStandIn::Words ReadLine(const char *line)
{
	auto const find = [line](const char *name) { return CommandLineFindSwitch(line, name); };
	return PulsarStandIn::Read(find);
}

static void Words()
{
	PulsarStandIn::Words const none = ReadLine("-dev -hudson");
	Check(!none.asked && none.turns == PulsarStandIn::kDefaultTurns && none.lines.empty(), "no word: no pulsar asked for, its default turns, nothing said");

	PulsarStandIn::Words const named = ReadLine("-dev -rendersystempulsar=THE_BLUE_STAR -hudson");
	Check(named.asked && named.name == "THE BLUE STAR" && named.lines.size() == 1, "a name is read with _ for each space, and said");

	std::string const longest(31, 'A');
	std::string const tooLong(32, 'A');
	PulsarStandIn::Words const fits = ReadLine(("-dev -rendersystempulsar=" + longest).c_str());
	PulsarStandIn::Words const over = ReadLine(("-dev -rendersystempulsar=" + tooLong).c_str());
	Check(fits.asked && fits.name == longest, "a name of 31 letters, the record's most, is read");
	Check(!over.asked && over.lines.size() == 1 && over.lines[0].find("1 to 31") != std::string::npos, "a name of 32 letters is refused, and said");

	PulsarStandIn::Words const empty = ReadLine("-dev -rendersystempulsar= -hudson");
	PulsarStandIn::Words const unprintable = ReadLine("-dev -rendersystempulsar=PUL\x7fSAR");
	Check(!empty.asked && empty.lines.size() == 1 && !unprintable.asked && unprintable.lines.size() == 1,
		"an empty name, and one with a letter that is not printable, are refused and said");

	PulsarStandIn::Words const slow = ReadLine("-dev -rendersystempulsarturns=1");
	PulsarStandIn::Words const fast = ReadLine("-dev -rendersystempulsarturns=120");
	Check(slow.turns == 1 && fast.turns == PulsarStandIn::kMostTurns && slow.lines.size() == 1, "turns of 1 and of 120 are read, and said");

	char const *const refused[] = { "-dev -rendersystempulsarturns=0", "-dev -rendersystempulsarturns=121", "-dev -rendersystempulsarturns=abc",
		"-dev -rendersystempulsarturns=5x", "-dev -rendersystempulsarturns=-60" };
	bool allRefused = true;

	for (char const *const line : refused)
	{
		PulsarStandIn::Words const words = ReadLine(line);
		allRefused = allRefused && words.turns == PulsarStandIn::kDefaultTurns && words.lines.size() == 1;
	}

	Check(allRefused, "turns of 0, 121, a word, a number with a letter after it, or under 0, are refused and said; the default kept");
	Check(PulsarStandIn::kMostTurns == 120, "the most turns a minute is a pulsar sun's most (sun_light.h kMostPulsarTurns, 120)");
}

static StarSystem::Body MakeBody(int kind, const char *name, int parent, int radiusThousandsKm, int turn)
{
	StarSystem::Body body;

	memset(&body, 0, sizeof(body));
	body.kind = kind;
	memcpy(body.name, name, strlen(name));
	body.parent = parent;
	body.sizeKm = 10000;
	body.closest = radiusThousandsKm;   // the record keeps an orbit in thousands of km (star_system.h OrbitOf)
	body.farthest = radiusThousandsKm;
	body.turn = turn;
	body.realTurn = (radiusThousandsKm > 0) ? turn : 0;
	body.heat = (kind == StarSystem::kStar) ? StarSystem::kOurSunHeat : 0;
	body.used = true;
	return body;
}

// A hole at the middle, a pulsar round it on a flat circle of 7,000,000 km (7,000 thousand), a planet and a second star round the hole farther out
static StarSystem::System PairSystem()
{
	StarSystem::System system;

	memset(&system, 0, sizeof(system));
	system.count = 4;
	system.standsOn = 2;
	system.pace = 3000;
	system.bodies[0] = MakeBody(StarSystem::kStar, "BLACK HOLE", -1, 0, 0);
	system.bodies[1] = MakeBody(StarSystem::kStar, "PULSAR", 0, 7000, 2000);
	system.bodies[2] = MakeBody(StarSystem::kPlanet, "THE GIANT", 0, 100000, 40000);
	system.bodies[3] = MakeBody(StarSystem::kStar, "THE BLUE STAR", 0, 200000, 90000);
	return system;
}

static void PulsarIn()
{
	StarSystem::System const system = PairSystem();
	std::string why;

	Check(PulsarStandIn::PulsarIn(system, 0, ReadLine("-dev -rendersystempulsar=PULSAR"), &why) == 1 && why.empty(), "the named star is the pulsar");
	Check(PulsarStandIn::PulsarIn(system, 0, ReadLine("-dev -rendersystempulsar=THE_BLUE_STAR"), &why) == 3, "a name with spaces, given with _, is found");
	Check(PulsarStandIn::PulsarIn(system, 0, ReadLine("-dev -rendersystempulsar=THE_GIANT"), &why) == -1 && why.find("not a star") != std::string::npos,
		"a planet is refused: not a star");
	Check(PulsarStandIn::PulsarIn(system, 0, ReadLine("-dev -rendersystempulsar=BLACK_HOLE"), &why) == -1 &&
		why.find("the system's sun") != std::string::npos, "the system's sun is refused");
	Check(PulsarStandIn::PulsarIn(system, 0, ReadLine("-dev -rendersystempulsar=NOBODY"), &why) == -1 && why.find("no body named") != std::string::npos,
		"a name no body has is refused");
	Check(PulsarStandIn::PulsarIn(system, 0, ReadLine("-dev"), &why) == -1 && why == "no body was named", "with no name asked for, none");
	Check(PulsarStandIn::PulsarIn(system, 0, ReadLine("-dev -rendersystempulsar=pulsar"), &why) == -1, "the name is matched exactly, capitals too");
}

static void TheSums()
{
	StarSystem::System const system = PairSystem();
	StarSystem::Way const ways[3] = { { 1.0, 0.0, 0.0 }, { 0.0, 1.0, 0.0 }, { 0.0, 0.0, 1.0 } };
	double most[3];

	for (int way = 0; way < 3; way++)
	{
		most[way] = PulsarStandIn::MostBehindKm(system, 0, 1, 0, ways[way]);
	}

	double const largest = fmax(most[0], fmax(most[1], most[2]));
	double const smallest = fmin(most[0], fmin(most[1], most[2]));

	Check(largest > 7000000.0 * cos(3.14159265358979 / PulsarStandIn::kSamples) - 1.0 && largest <= 7000000.0 + 1.0,
		"along a line in its circle's plane, the most behind the hole is the circle's radius, to the sampling's share");
	Check(smallest < 1.0, "along the line square to its circle's plane it is never behind the hole");
	Check(fabs(PulsarStandIn::BehindKm(system, 12345, 1, 0, ways[0])) <= 7000000.0 + 1.0, "at any clock it is no farther behind than its radius");

	Check(PulsarStandIn::F(3.0, 6.0) == 0.5 && PulsarStandIn::F(9.0, 6.0) == 1.0 && PulsarStandIn::F(-3.0, 6.0) == 0.0, "f is behind over most, held to 0 to 1");
	Check(PulsarStandIn::F(3.0, 0.0) == 0.0 && PulsarStandIn::F(NAN, 6.0) == 0.0 && PulsarStandIn::F(3.0, NAN) == 0.0 && PulsarStandIn::FBefore(-1.0e12, 1.0) ==
		-PulsarStandIn::kMostF, "f is 0 with no most or a sum that is not a number, and never past kMostF before it is held");
	Check(PulsarStandIn::Hidden(0.0) == 0.0 && PulsarStandIn::Hidden(PulsarStandIn::kCoverRamp) == 1.0 && PulsarStandIn::Hidden(1.0) == 1.0 &&
		fabs(PulsarStandIn::Hidden(PulsarStandIn::kCoverRamp / 2.0) - 0.5) < 1e-12 && PulsarStandIn::Hidden(-1.0) == 0.0,
		"the shadow and gas hide it from nothing at f 0 to all of it at kCoverRamp, half at half way");

	double const away = PulsarStandIn::BeamSlope(0.5, 0.5, 1.0e8, 0.05, 7.0e6);
	double const toward = PulsarStandIn::BeamSlope(-0.5, 0.5, 1.0e8, 0.05, 7.0e6);
	double const lessAcross = PulsarStandIn::BeamSlope(0.5, 0.25, 1.0e8, 0.05, 7.0e6);
	Check(away > 0.0 && toward == -away && fabs(lessAcross - 2.0 * away) < 1e-9 * away,
		"a beam pointing away from us goes deeper (+), one at us comes out (-), and one showing half as much across the sky twice as fast");
	Check(fabs(away - 0.5 * 1.0e8 * 0.05 / (0.5 * 7.0e6)) < 1e-9, "its slope: away x distance x the shadow's radius over shows x the most behind");
	Check(PulsarStandIn::BeamSlope(1.0, 0.0, 1.0e8, 0.05, 7.0e6) == 0.0 && PulsarStandIn::BeamSlope(0.5, 0.5, 1.0e8, 0.05, 0.0) == 0.0 &&
		PulsarStandIn::BeamSlope(NAN, 0.5, 1.0e8, 0.05, 7.0e6) == 0.0 && PulsarStandIn::BeamSlope(0.5, NAN, 1.0e8, 0.05, 7.0e6) == 0.0,
		"0 for a beam showing nothing across the sky, no most, or a number that is none");
	Check(PulsarStandIn::BeamSlope(1.0, 0.001, 1.0e12, 1.0, 1.0) == PulsarStandIn::kMostF, "never past kMostF");
}

int main()
{
	printf("The pulsar's stand-in and the sums of its own lens\n");
	Words();
	PulsarIn();
	TheSums();

	printf("%d checks, %d failed\n", checksDone, checksFailed);
	return checksFailed ? 1 : 0;
}
