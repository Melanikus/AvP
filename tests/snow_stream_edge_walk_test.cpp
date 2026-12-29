// snow_stream_edge_walk_test: the dusty stream's edge walk (snow_stream.h, AvPxSnowStream_WalkToTheEdge). Written 2026-12-22 for the AvP port.
//
// WHY: a lip on its own stretch sits on its 1 m cell's side, and the hard-angle test asks the ground 20 mm in from that side. Where the high floor ends INSIDE
// the cell that point is already on the low ground, so a real drop failed the test. The walk looks for the edge from the cell's middle, a step at a time.
// It is pure (the ground and the test are handed in), so it is tried here on made-up ground whose answers are worked out by hand.
//
// WHAT THIS TESTS: the edge is the step before the first fall that passes the test, at its own height; a kerb (a fall the test refuses) is walked on past, to the
// real drop behind it; ground that is not found counts as a fall; no passing fall leaves the lip as it was; a start that is not on the high ground walks
// nothing; going up is never a fall; the steps are 50 mm apart and never more than the cap, whatever the cell's size says; numbers that are not numbers walk
// no steps; and, by reading, that MakeStreamLips uses it before the drift, the foot and the rest, and tells what it found in one log line.
// Run it from the top of the repository, because that is where the source it reads is found from.
#include <math.h>
#include <stdio.h>
#include <string.h>

#include <fstream>
#include <functional>
#include <sstream>
#include <string>
#include <vector>

#include "snow_stream.h"

static int checksFailed = 0;

static void Check(bool passed, const char *what)
{
	printf("  %s  %s\n", passed ? "ok    " : "FAILED", what);

	if (!passed)
	{
		checksFailed++;
	}
}

static bool Near(double a, double b)
{
	return fabs(a - b) < 1e-6;
}

// A way out along +x from (0, 0): the ground at a distance d out (mm) is given by a function; the test is the real one's rule on that same ground: the ground
// 300 mm out lies 450 mm or more below the edge
struct Way
{
	std::function<bool(double, double *)> ground;
	int groundAsked = 0;
	int testAsked = 0;
	std::vector<double> asked;   // the distances the ground was asked at

	AvPxSnowEdgeWalk Walk(double startDistance, double highY, double reach)
	{
		return AvPxSnowStream_WalkToTheEdge(
			startDistance, 0.0, highY, 1.0, 0.0, reach,
			[&](double x, double z, double *y) { groundAsked++; asked.push_back(x); return z == 0.0 && ground(x, y); },
			[&](double x, double z, double y, double ox, double oz) { testAsked++; double foot = 0.0; return z == 0.0 && ox == 1.0 && oz == 0.0 && ground(x + 300.0 * ox, &foot) && foot - y >= 450.0; });
	}
};

static void TestTheEdgeIsTheStepBeforeTheFall()
{
	printf("The edge is the step before the fall:\n");

	// the high floor at y 1000 ends 225 mm out (the start is the cell's middle: 0); below it the ground is at y 1600
	Way way;
	way.ground = [](double d, double *y) { *y = d < 225.0 ? 1000.0 : 1600.0; return true; };
	AvPxSnowEdgeWalk walk = way.Walk(0.0, 1000.0, 542.7);
	Check(walk.found && !walk.startOffGround && Near(walk.x, 200.0) && Near(walk.z, 0.0) && Near(walk.y, 1000.0) && walk.refusedFalls == 0, "the floor ends 225 mm out: the edge is the step before the fall, 200 mm out, at the high floor's height");
	Check(way.groundAsked == 1 + 5 && way.testAsked == 1 && Near(way.asked[1], 50.0) && Near(way.asked[5], 250.0), "the start, then steps of 50 mm out to the first one on the low ground, and the test asked once");

	// the floor's end right at the middle: the first step is the fall, and the edge is the start itself
	way = Way();
	way.ground = [](double d, double *y) { *y = d < 25.0 ? 1000.0 : 1700.0; return true; };
	walk = way.Walk(0.0, 1000.0, 542.7);
	Check(walk.found && Near(walk.x, 0.0) && Near(walk.y, 1000.0), "a floor that ends at once: the edge is the start");

	// a drop of exactly kAvPxSnowEdgeFall is no fall (more than 100 below is), and a drop of 101 is
	way = Way();
	way.ground = [](double d, double *y) { *y = d < 125.0 ? 1000.0 : 1100.0; return true; };
	walk = way.Walk(0.0, 1000.0, 542.7);
	Check(!walk.found && walk.refusedFalls == 0, "a step of exactly 100 mm down is not a fall");
	way = Way();
	way.ground = [](double d, double *y) { *y = d < 125.0 ? 1000.0 : 1101.0; return true; };
	walk = way.Walk(0.0, 1000.0, 542.7);
	Check(walk.refusedFalls == 1 && !walk.found, "a step of 101 mm down is a fall: the test is asked, and a slope that long does not pass it");

	// a way out that is not along x: the edge is on the way out
	AvPxSnowEdgeWalk diagonal = AvPxSnowStream_WalkToTheEdge(
		100.0, 200.0, 1000.0, 0.6, 0.8, 450.0,
		[](double x, double z, double *y) { double d = (x - 100.0) * 0.6 + (z - 200.0) * 0.8; *y = d < 140.0 ? 1000.0 : 1700.0; return true; },
		[](double x, double z, double y, double ox, double oz) { double d = (x + 300.0 * ox - 100.0) * 0.6 + (z + 300.0 * oz - 200.0) * 0.8; return (d < 140.0 ? 1000.0 : 1700.0) - y >= 450.0; });
	Check(diagonal.found && Near(diagonal.x, 100.0 + 0.6 * 100.0) && Near(diagonal.z, 200.0 + 0.8 * 100.0), "along a way out that is not an axis, the steps follow it (the floor ends 140 mm out: the edge is 100 mm out)");
}

static void TestAKerbIsWalkedPast()
{
	printf("A kerb never hides the real drop behind it:\n");

	// y 1000, up to a kerb 150 mm lower at 75 mm out that goes on flat to 400 mm, and then a drop of 750: the test at the kerb looks 300 mm out and finds the
	// kerb's own ground, 150 mm lower: refused. The real drop is the step 350 mm out
	Way way;
	way.ground = [](double d, double *y) { *y = d < 75.0 ? 1000.0 : (d < 400.0 ? 1150.0 : 1900.0); return true; };
	AvPxSnowEdgeWalk walk = way.Walk(0.0, 1000.0, 542.7);
	Check(walk.found && Near(walk.x, 350.0) && Near(walk.y, 1150.0) && walk.refusedFalls == 1, "the kerb is refused by the test and walked past: the edge is the real drop's, 350 mm out, at the kerb's height");
	Check(way.testAsked == 2, "the test is asked at the kerb and at the drop: twice");
}

static void TestNoGroundCountsAsAFall()
{
	printf("Ground that is not found counts as a fall:\n");

	// the high floor ends at 200 mm and there is no ground beyond the step 250 mm out, but 300 mm out from the edge there is the low ground (the test is handed
	// a ground that is found there): nothing found at the step is a fall, and the edge is the step before it
	Way way;
	way.ground = [](double d, double *y) { if (d < 225.0) { *y = 1000.0; return true; } if (d >= 475.0) { *y = 1600.0; return true; } return false; };
	AvPxSnowEdgeWalk walk = way.Walk(0.0, 1000.0, 542.7);
	Check(walk.found && Near(walk.x, 200.0) && Near(walk.y, 1000.0), "no ground at the step: a fall, the edge is the step before");

	// no ground at all beyond: the test finds no ground out there either, so it says no drop: no passing fall
	way = Way();
	way.ground = [](double d, double *y) { *y = 1000.0; return d < 225.0; };
	walk = way.Walk(0.0, 1000.0, 542.7);
	Check(!walk.found && walk.refusedFalls == 1 && way.testAsked == 1 && !walk.startOffGround, "no ground beyond and none out there: the lip is left as it was, and the test is asked ONCE at the last ground, not at every void step");
}

static void TestAVoidIsAskedOnce()
{
	printf("A void is asked once:\n");

	// ground at y 1000 to 200 mm out, then no ground for 150 mm, then the low ground at 1600: the fall is the void; the test at the last ground (200 mm out) passes
	// at once (the ground 300 mm further out is found, 600 lower), so the walk stops there and asks once
	Way way;
	way.ground = [](double d, double *y) { if (d < 225.0) { *y = 1000.0; return true; } if (d < 400.0) { return false; } *y = 1600.0; return true; };
	AvPxSnowEdgeWalk walk = way.Walk(0.0, 1000.0, 542.7);
	Check(walk.found && Near(walk.x, 200.0) && way.testAsked == 1, "a void then low ground: the edge is the last ground before the void, asked once");

	// the same, but the ask refuses (the ground 300 mm out of the edge is a void too): several void steps are asked once, the low ground after them is not asked again
	way = Way();
	way.ground = [](double d, double *y) { if (d < 225.0) { *y = 1000.0; return true; } if (d < 520.0) { return false; } *y = 1600.0; return true; };
	walk = way.Walk(0.0, 1000.0, 1042.7);
	Check(!walk.found && walk.refusedFalls == 1 && way.testAsked == 1, "five void steps then low ground: refused once, the test asked once at the same place");
}

static void TestLeavesTheLipAsItWasAndTheStart()
{
	printf("No passing fall, and a start that is not on the high ground:\n");

	Way way;
	way.ground = [](double d, double *y) { *y = 1000.0; (void)d; return true; };
	AvPxSnowEdgeWalk walk = way.Walk(0.0, 1000.0, 542.7);
	Check(!walk.found && !walk.startOffGround && walk.refusedFalls == 0 && way.groundAsked == 1 + 10, "flat ground all the way: no fall, nothing found, and 10 steps walked (a reach of 542.7 mm)");

	way = Way();
	way.ground = [](double d, double *y) { *y = 1000.0 - d * 0.2; return true; };   // going up
	walk = way.Walk(0.0, 1000.0, 542.7);
	Check(!walk.found && walk.refusedFalls == 0, "ground going up is never a fall");

	way = Way();
	way.ground = [](double d, double *y) { *y = 1000.0; (void)d; return false; };
	walk = way.Walk(0.0, 1000.0, 542.7);
	Check(walk.startOffGround && !walk.found && way.groundAsked == 1 && way.testAsked == 0, "no ground at the start: nothing is walked, and it is told");

	way = Way();
	way.ground = [](double d, double *y) { *y = 1006.0; (void)d; return true; };
	walk = way.Walk(0.0, 1000.0, 542.7);
	Check(walk.startOffGround && way.groundAsked == 1, "a start's ground 6 mm from the lip's height is off the high ground");
	way = Way();
	way.ground = [](double d, double *y) { *y = 1005.0; (void)d; return true; };
	walk = way.Walk(0.0, 1000.0, 542.7);
	Check(!walk.startOffGround && way.groundAsked > 1, "and 5 mm is on it");
}

static void TestTheCapAndBadNumbers()
{
	printf("The cap, and numbers that are not numbers:\n");

	Way way;
	way.ground = [](double d, double *y) { *y = 1000.0; (void)d; return true; };
	AvPxSnowEdgeWalk walk = way.Walk(0.0, 1000.0, 1.0e9);
	Check(way.groundAsked == 1 + kAvPxSnowEdgeMostSteps && kAvPxSnowEdgeMostSteps == 64, "a reach of a billion mm walks at most 64 steps (65 asks)");

	double const notANumber = nan("");
	way = Way();
	way.ground = [](double d, double *y) { *y = 1000.0; (void)d; return true; };
	walk = way.Walk(0.0, 1000.0, notANumber);
	Check(!walk.found && way.groundAsked == 1, "a reach that is not a number: no steps");
	way = Way();
	way.ground = [](double d, double *y) { *y = 1000.0; (void)d; return true; };
	walk = way.Walk(0.0, 1000.0, -100.0);
	Check(!walk.found && way.groundAsked == 1, "a reach under 0: no steps");
	way = Way();
	way.ground = [](double d, double *y) { *y = 1000.0; (void)d; return true; };
	walk = way.Walk(0.0, 1000.0, INFINITY);
	Check(way.groundAsked == 1 + kAvPxSnowEdgeMostSteps, "an infinite reach: the cap");
	way = Way();
	way.ground = [](double d, double *y) { *y = 1000.0; (void)d; return true; };
	walk = way.Walk(0.0, notANumber, 542.7);
	Check(walk.startOffGround, "a lip height that is not a number: off the high ground");
}

// ---- By reading -----------------------------------------------------------------------------------------------------------------------------

static std::string ReadSource(const char *name)
{
	std::ifstream file(name, std::ios::binary);
	std::stringstream text;
	text << file.rdbuf();

	std::string out;

	for (char c : text.str())
	{
		if (c != '\r')
		{
			out += c;
		}
	}

	return out;
}

static bool Has(const std::string &text, const char *what)
{
	return text.find(what) != std::string::npos;
}

static bool ComesBefore(const std::string &text, const char *first, const char *second)
{
	size_t const a = text.find(first), b = text.find(second);
	return a != std::string::npos && b != std::string::npos && a < b;
}

static void TestTheLipsUseIt()
{
	printf("Where MakeStreamLips uses it, by reading:\n");

	std::string const level = ReadSource("avpx/game/weather-water/avpx_rain_roofs_level.cpp");
	Check(Has(level, "if (lip.walked == 0)") && Has(level, "AvPxSnowStream_WalkToTheEdge(") && Has(level, "toSide + kAvPxSnowEdgeReachCells * cell,"), "only a lip on its own stretch with no closed cells past it is walked, out to the low cell's middle");
	Check(ComesBefore(level, "AvPxSnowStream_WalkToTheEdge(", "// THE DRIFT (snow_stream.h kAvPxSnowStreamDrift)") && ComesBefore(level, "AvPxSnowStream_WalkToTheEdge(", "float const midX = 0.5f * (r.ax + r.bx)"),
	      "it is before the drift, the foot and the rest, which then read the moved stretch");
	Check(Has(level, "r.ay = r.by = (float)walk.y;") && Has(level, "edgeFound = found || edgeWalked ||") && Has(level, "(lip.walked > 0 || edgeWalked || (edgeFound &&"), "a stretch moved takes the edge's height, and is a hard angle");
	Check(Has(level, "the edge walk: \" + std::to_string(walkFound) + \" lips found their edge inside the cell, \" + std::to_string(walkStartOff) + \" started off the high ground, \""), "what it found is told in one log line");
}

// NO VEIL OFF THE BACK OF A CEILING: the veils and the water's ground ask one question, by reading
static void TestNoVeilOffACeilingsBack()
{
	printf("No veil off the back of a ceiling, by reading:\n");

	std::string const level = ReadSource("avpx/game/weather-water/avpx_rain_roofs_level.cpp");
	std::string const buildUp = ReadSource("avpx/game/weather-water/avpx_weather_buildup.cpp");

	Check(Has(level, "if (waterVeils && AvPxBuildUp_FloorIsACeilingsBack(highFloor))\n\t\t{\n\t\t\tleftOut++;\n\t\t\toffACeilingsBack++;\n\t\t\tcontinue;"),
	      "a lip whose high floor is the back of a ceiling is left out, and counted");
	Check(ComesBefore(level, "if (waterVeils && AvPxBuildUp_FloorIsACeilingsBack(highFloor))", "found = SnowArea::SnapToFloorEnd("), "before any stretch is made for it");
	Check(Has(level, "bool const waterVeils = AvPxCardWater_On();"), "only the card's water: snow's streams off a roof are as they were");
	Check(Has(level, "\t\tif (AvPxBuildUp_FloorIsACeilingsBack((int)f))\n\t\t{\n\t\t\twhole.cut[f] = 1;") && !Has(level, "].seenFromBelow"),
	      "the one water surface asks the same question for the floors it does not lay, and nothing in the file reads the mark itself");
	Check(Has(buildUp, "return floor >= 0 && (size_t)floor < AvPxBuildUpFloors.size() && AvPxModuleLid_BackIsHidden(AvPxBuildUpFloors[(size_t)floor].seenFromBelow != 0, AvPxRainModulesByRecord);"),
		"the question holds the number to the floors there are, and asks the rule that also looks at the level's own rain records (module_lid.h; module_lid_test runs it)");
	Check(Has(level, "if (waterVeils && AvPxBuildUp_FloorIsACeilingsBack(lowFloor))\n\t\t{\n\t\t\tleftOut++;\n\t\t\tontoACeilingsBack++;\n\t\t\tcontinue;"),
	      "nor one whose foot lands on the back of a ceiling: the same question, asked of the floor under the foot");
	Check(ComesBefore(level, "if (lowFloor < 0 || lowFloor >= source->floorCount)", "AvPxBuildUp_FloorIsACeilingsBack(lowFloor)") &&
	      ComesBefore(level, "AvPxBuildUp_FloorIsACeilingsBack(lowFloor)", "found = SnowArea::SnapToFloorEnd("), "asked after the foot's floor is known to be one, and before any stretch is made");
	Check(Has(level, "std::to_string(offACeilingsBack) + \" off the back of a ceiling, \" + std::to_string(ontoACeilingsBack) + \" landing on one)"), "the log says how many lips were left out for each");
}

int main()
{
	setvbuf(stdout, NULL, _IONBF, 0);

	TestTheEdgeIsTheStepBeforeTheFall();
	TestAKerbIsWalkedPast();
	TestNoGroundCountsAsAFall();
	TestAVoidIsAskedOnce();
	TestLeavesTheLipAsItWasAndTheStart();
	TestTheCapAndBadNumbers();
	TestTheLipsUseIt();
	TestNoVeilOffACeilingsBack();

	if (checksFailed)
	{
		printf("SOME CHECKS FAILED: %d\n", checksFailed);
		return 1;
	}

	puts("All checks passed");
	return 0;
}
