// pulsar_lens_test: THE SUMS OF A PULSAR'S OWN LENS (avpx/game/weather-water/pulsar_lens.h). Written 2026-12-08 for the AvP port as pulsar_stand_in_test, which also tried the two launch words
// that named the pulsar (retired 2026-12-17: a launch line's words are no longer read, so there is nothing to try; the record's own pulsar is star_system_test's).
//
// THE SUMS: a pulsar going round a hole on a flat circle reaches, at the most, its circle's radius behind the hole along a line in the circle's
// plane, and nothing along the line square to it (each to the sampling's share); f is behind over most, held to 0 to 1, 0 for no most or a
// sum that is not a number; the cover rises smoothly from nothing at f 0 to all at kCoverRamp; a beam's slope has the sign of where it
// points, grows as it shows less across the sky, and is 0 when it shows nothing or a number is none, never past kMostF.
// THE TURNS: the most a pulsar turns a minute is a pulsar sun's most, 120.

#include <math.h>
#include <stdio.h>
#include <string.h>

#include <string>

#include "pulsar_lens.h"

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

static void TheSums()
{
	StarSystem::System const system = PairSystem();
	StarSystem::Way const ways[3] = { { 1.0, 0.0, 0.0 }, { 0.0, 1.0, 0.0 }, { 0.0, 0.0, 1.0 } };
	double most[3];

	for (int way = 0; way < 3; way++)
	{
		most[way] = PulsarLens::MostBehindKm(system, 0, 1, 0, ways[way]);
	}

	double const largest = fmax(most[0], fmax(most[1], most[2]));
	double const smallest = fmin(most[0], fmin(most[1], most[2]));

	Check(largest > 7000000.0 * cos(3.14159265358979 / PulsarLens::kSamples) - 1.0 && largest <= 7000000.0 + 1.0,
		"along a line in its circle's plane, the most behind the hole is the circle's radius, to the sampling's share");
	Check(smallest < 1.0, "along the line square to its circle's plane it is never behind the hole");
	Check(fabs(PulsarLens::BehindKm(system, 12345, 1, 0, ways[0])) <= 7000000.0 + 1.0, "at any clock it is no farther behind than its radius");

	Check(PulsarLens::F(3.0, 6.0) == 0.5 && PulsarLens::F(9.0, 6.0) == 1.0 && PulsarLens::F(-3.0, 6.0) == 0.0, "f is behind over most, held to 0 to 1");
	Check(PulsarLens::F(3.0, 0.0) == 0.0 && PulsarLens::F(NAN, 6.0) == 0.0 && PulsarLens::F(3.0, NAN) == 0.0 && PulsarLens::FBefore(-1.0e12, 1.0) ==
		-PulsarLens::kMostF, "f is 0 with no most or a sum that is not a number, and never past kMostF before it is held");
	Check(PulsarLens::Hidden(0.0) == 0.0 && PulsarLens::Hidden(PulsarLens::kCoverRamp) == 1.0 && PulsarLens::Hidden(1.0) == 1.0 &&
		fabs(PulsarLens::Hidden(PulsarLens::kCoverRamp / 2.0) - 0.5) < 1e-12 && PulsarLens::Hidden(-1.0) == 0.0,
		"the shadow and gas hide it from nothing at f 0 to all of it at kCoverRamp, half at half way");

	double const away = PulsarLens::BeamSlope(0.5, 0.5, 1.0e8, 0.05, 7.0e6);
	double const toward = PulsarLens::BeamSlope(-0.5, 0.5, 1.0e8, 0.05, 7.0e6);
	double const lessAcross = PulsarLens::BeamSlope(0.5, 0.25, 1.0e8, 0.05, 7.0e6);
	Check(away > 0.0 && toward == -away && fabs(lessAcross - 2.0 * away) < 1e-9 * away,
		"a beam pointing away from us goes deeper (+), one at us comes out (-), and one showing half as much across the sky twice as fast");
	Check(fabs(away - 0.5 * 1.0e8 * 0.05 / (0.5 * 7.0e6)) < 1e-9, "its slope: away x distance x the shadow's radius over shows x the most behind");
	Check(PulsarLens::BeamSlope(1.0, 0.0, 1.0e8, 0.05, 7.0e6) == 0.0 && PulsarLens::BeamSlope(0.5, 0.5, 1.0e8, 0.05, 0.0) == 0.0 &&
		PulsarLens::BeamSlope(NAN, 0.5, 1.0e8, 0.05, 7.0e6) == 0.0 && PulsarLens::BeamSlope(0.5, NAN, 1.0e8, 0.05, 7.0e6) == 0.0,
		"0 for a beam showing nothing across the sky, no most, or a number that is none");
	Check(PulsarLens::BeamSlope(1.0, 0.001, 1.0e12, 1.0, 1.0) == PulsarLens::kMostF, "never past kMostF");
}

static void TheTurns()
{
	Check(PulsarLens::kMostTurns == 120, "the most turns a minute is a pulsar sun's most (sun_light.h kMostPulsarTurns, 120)");
	Check(PulsarLens::kDefaultTurns >= 1 && PulsarLens::kDefaultTurns <= PulsarLens::kMostTurns, "the default turns a minute is within 1 to the most");
}

int main()
{
	printf("The sums of a pulsar's own lens\n");
	TheTurns();
	TheSums();

	printf("%d checks, %d failed\n", checksDone, checksFailed);
	return checksFailed ? 1 : 0;
}
