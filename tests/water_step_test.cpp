// The test for the water's step (avpx/game/weather-water/water_step.h: one pair's flow kept from step to step, a fall passing its edge's own flow, a run that
// gains no more speed than its drop gives, a calming weight where the water is slow for its depth and its surface next to level). Written 2026-12-23 for the AvP port (the rain and snow proof of concept).
// The rows run the header's sums on ONE LINE OF CELLS, each cell 1 m, each step 1/60 s, as the card would: every pair's flow from the header, each cell's two
// sides scaled so it never sends more than it has, then moved. Tried: a pool that stays still; the two ends of a pair agreeing to the bit; the speed a sheet ends
// at on a slope when it arrives running (Manning's), and that from still water it gathers speed only as it falls; a fall as a weir, whatever its height, and a stream that comes down a fall going over at its own flow; a doorway between two pools; when a stair's pair is a fall; a stair as a chute; a river over a bump; four pairs at the ceiling; a film; A POOL THAT LIES CALM under
// an uneven fall (and that it does not without the weight: so the row can fail); a front down a tunnel; hard cases; no water and no number.
// Heights are y in mm, y grows DOWN as in the level: a higher ground is a smaller number.
//
// Each check prints "ok" or "FAILED"; the last line says "<n> checks, <m> failed", and the test gives back 1 when any failed.

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <functional>
#include <string>
#include <vector>

#include "water_step.h"
#include "water_movers.h"   // AvPxMovers_GroundNow: a mover's top as a place's ground

static int checks = 0, checksFailed = 0;
double const kCrestAsItWas = 0.3219;   // m2/s a metre: what CrestFlow gave with the step as it was (run and written down before the zigzag's tell was added)

static void Check(bool ok, std::string const &what)
{
	checks++;
	checksFailed += ok ? 0 : 1;
	printf("  %s  %s\n", ok ? "ok    " : "FAILED", what.c_str());
}

static std::string Num(double v, int decimals = 0)
{
	char text[64];

	snprintf(text, sizeof(text), "%.*f", decimals, v);

	return text;
}

// calm: 0.1 as the table will have it; 0 for the step with no calming (the control the calm row is held against)
static AvPxStepNumbers Numbers(float calm)
{
	AvPxStepNumbers const n = { 1000.0f, 1.0f / 60.0f, 0.025f, 10000.0f, calm };
	return n;
}

// A LINE OF CELLS, stepped as the card would step it. flow[e]: the pair between cell e - 1 and cell e, + toward the higher number, mm of depth a step
struct Line
{
	std::vector<float> ground, depth;   // y down, mm; mm
	std::vector<float> flow;            // one more than the cells: the two ends are walls (always 0)
	std::vector<float> width;           // each pair's share of its side that is open (1 unless a row says); as long as flow
	bool keptReadAsItIs = false;        // FOR A CONTROL ONLY: the kept flow of a narrow pair read without its width (what the width's row must turn red on)
	// A WAY THAT NARROWS WHILE THE WATER RUNS (water_step.h): the width each pair's kept flow was sent through, last step's (taken from width when a run
	// starts, so a row that sets its widths before stepping is stepped as before); and the table's width of each pair, when a row moves a door: a pair
	// narrower than its table's width this step is a gap a mover narrows, and squirts (AvPxStep_Narrowed). Empty: nothing moves.
	std::vector<float> widthSent, tableWidth;
	bool keptOverWidthNow = false;      // FOR A CONTROL ONLY: the kept flow read over this step's width, not the one it was sent through (what the shutting door's row must turn red on)
	bool squirtOff = false;             // FOR A CONTROL ONLY: no pair taken as narrowed
};

static Line MakeLine(size_t cells)
{
	Line line;

	line.ground.assign(cells, 0.0f);
	line.depth.assign(cells, 0.0f);
	line.flow.assign(cells + 1, 0.0f);
	line.width.assign(cells + 1, 1.0f);

	return line;
}

static AvPxStepCell CellOf(Line const &line, size_t i)
{
	AvPxStepCell const cell = { line.ground[i], line.depth[i], true };
	return cell;
}

static long long jumpPairSteps = 0;   // how many pair-steps the jump's tell asked for some of the weighting (counted by the rows that say it fired, or never did)

static void Step(Line *line, AvPxStepNumbers const &n)
{
	size_t const cells = line->ground.size();
	std::vector<float> next(cells + 1, 0.0f);

	if (line->widthSent.size() != line->width.size())
	{
		line->widthSent = line->width;
	}

	for (size_t e = 1; e < cells; e++)
	{
		// AS THE CARD IS WIRED (snowCardFlux.psh): of each pair it keeps one number, the water standing at it with the kind as its sign (AvPxStep_PairStands: over
		// 0 a wet pair, under 0 a fall); the weighting's three wet pairs in line, the two falls and the water standing at the two pairs in line all come from it.
		// (A line's end that is told a flow from outside, "arriving running", is told it at the end pair's own water.)
		float const standsHere = AvPxStep_PairStands(CellOf(*line, e - 1), CellOf(*line, e));
		float const standsBefore = e >= 2 ? AvPxStep_PairStands(CellOf(*line, e - 2), CellOf(*line, e - 1)) : 0.0f, standsAfter = e + 1 < cells ? AvPxStep_PairStands(CellOf(*line, e), CellOf(*line, e + 1)) : 0.0f;
		bool const inLine = standsBefore > 0.0f && standsHere > 0.0f && standsAfter > 0.0f;
		float const headBefore = e >= 2 ? fabsf(standsBefore) : (line->flow[0] != 0.0f ? AvPxStep_Head(CellOf(*line, 0), CellOf(*line, 1)) : 0.0f);
		float const headAfter = e + 1 < cells ? fabsf(standsAfter) : (line->flow[cells] != 0.0f ? AvPxStep_Head(CellOf(*line, cells - 2), CellOf(*line, cells - 1)) : 0.0f);

		// (each pair's kept flow for a mm of its OPEN side, and what the pair sends through its width: water_step.h A WAY IS AS WIDE AS ITS CLEAR LINES)
		// (read over the width it was SENT through: water_step.h A WAY THAT NARROWS WHILE THE WATER RUNS)
		auto const kept = [line](size_t pair) { return line->keptReadAsItIs ? line->flow[pair] : AvPxStep_PerOpenSide(line->flow[pair], line->keptOverWidthNow ? line->width[pair] : line->widthSent[pair]); };
		bool const narrowed = !line->squirtOff && line->tableWidth.size() == line->width.size() && AvPxStep_Narrowed(line->width[e], line->tableWidth[e]);

		next[e] = AvPxStep_ThroughWidth(AvPxStep_Pair(CellOf(*line, e - 1), CellOf(*line, e), kept(e), kept(e - 1), kept(e + 1), headBefore, headAfter, inLine, n, standsBefore < 0.0f, standsAfter < 0.0f, narrowed), line->width[e]);

		if (inLine && AvPxStep_JumpWeight(AvPxStep_ToFlow(kept(e), n), AvPxStep_ToFlow(kept(e - 1), n), AvPxStep_ToFlow(kept(e + 1), n), headBefore, headAfter, n) > 0.0f)
		{
			jumpPairSteps++;
		}
	}

	for (size_t i = 0; i < cells; i++)
	{
		float sends[4] = { next[i] < 0.0f ? -next[i] : 0.0f, next[i + 1] > 0.0f ? next[i + 1] : 0.0f, 0.0f, 0.0f };   // what it sends toward the lower number and toward the higher; a line has no other sides

		AvPxStep_Scale(sends, line->depth[i]);

		if (next[i] < 0.0f)
		{
			next[i] = -sends[0];
		}

		if (next[i + 1] > 0.0f)
		{
			next[i + 1] = sends[1];
		}
	}

	for (size_t i = 0; i < cells; i++)
	{
		line->depth[i] += next[i] - next[i + 1];
	}

	line->flow = next;
	line->widthSent = line->width;
}

static double Water(Line const &line)
{
	double all = 0.0;

	for (float d : line.depth)
	{
		all += (double)d;
	}

	return all;
}

static bool Sound(Line const &line)
{
	for (float d : line.depth)
	{
		if (!(d == d) || d < -0.001f || d > 1.0e7f)
		{
			return false;
		}
	}

	return true;
}

// THE SPEED A SHEET ENDS AT on a slope of fall mm a cell, deep mm deep, both ends open (the depth kept there), after seconds: mm a second. The water ARRIVES
// ALREADY RUNNING and leaves as it runs: each end's pair carries what the pair beside it carries (a slope with no beginning; from still water: SlopeFromStill)
static double SlopeSpeed(float fall, float deep, int seconds, float calm)
{
	Line line = MakeLine(60);
	AvPxStepNumbers const n = Numbers(calm);

	for (size_t i = 0; i < 60; i++)
	{
		line.ground[i] = (float)i * fall;   // y down: falling toward the higher number
		line.depth[i] = deep;
	}

	for (int s = 0; s < seconds * 60; s++)
	{
		line.flow[0] = line.flow[1];
		line.flow[60] = line.flow[59];
		Step(&line, n);
		line.depth[0] = line.depth[1] = line.depth[58] = line.depth[59] = deep;
	}

	return (double)line.flow[30] / (double)deep * 1000.0 * 60.0;
}

// THE SAME SLOPE FED FROM STILL WATER (its top two cells kept deep, nothing arriving). Gives back the most, over its pairs, of the water's speed against the
// speed its fall from the still pool's surface gives it, sqrt(2 g x that fall): 1 says a pair runs as fast as its fall gives. *firstPair: the speed of the
// pair between the two kept cells, mm a second; *mouth: what leaves the kept cells, m2/s a metre of side
static double SlopeFromStill(float fall, float deep, int seconds, double *firstPair, double *mouth)
{
	Line line = MakeLine(60);
	AvPxStepNumbers const n = Numbers(0.1f);
	double most = 0.0;

	for (size_t i = 0; i < 60; i++)
	{
		line.ground[i] = (float)i * fall;
		line.depth[i] = deep;
	}

	for (int s = 0; s < seconds * 60; s++)
	{
		Step(&line, n);
		line.depth[0] = line.depth[1] = line.depth[58] = line.depth[59] = deep;
	}

	double const poolsTop = (double)deep;   // heights up from the top cell's ground

	for (size_t e = 2; e < 58; e++)
	{
		double const fallen = poolsTop - ((double)line.depth[e] - (double)line.ground[e]);

		if (line.depth[e - 1] > 1.0f && line.flow[e] > 0.0f && fallen > 0.0)
		{
			double const speed = (double)line.flow[e] / (double)line.depth[e - 1] * 1000.0 * 60.0;

			most = fmax(most, speed / sqrt(2.0 * 9810.0 * fallen));
		}
	}

	*firstPair = (double)line.flow[1] / (double)line.depth[0] * 1000.0 * 60.0;
	*mouth = (double)line.flow[2] * 60.0 * 1000.0 * 1.0e-6;
	return most;
}

// A DOORWAY: two pools of 1400 and 1250 mm on one level floor, joined by a line of cells and kept full from back cells off the middle pair on each side (0: at
// the pair itself). The middle pair's flow after 180 s, m2/s a metre of side; *speed: that flow over the water standing at the pair, mm a second
static double Doorway(int back, double *speed, int stepsAFrame = 1, float doorWidth = 1.0f, bool keptReadAsItIs = false)
{
	Line line = MakeLine((size_t)(2 * back + 22));
	AvPxStepNumbers n = Numbers(0.1f);
	size_t const door = line.ground.size() / 2;

	line.width[door] = doorWidth;   // (the pair at the door: its side open by this share)
	line.keptReadAsItIs = keptReadAsItIs;

	n.stepSeconds /= (float)stepsAFrame;   // (the card's launch word for more steps a frame: each step that much shorter)

	for (int s = 0; s < 180 * 60 * stepsAFrame; s++)
	{
		for (size_t i = 0; i < line.ground.size(); i++)
		{
			if (s == 0 || i + (size_t)back < door || i >= door + (size_t)back)
			{
				line.depth[i] = i < door ? 1400.0f : 1250.0f;
			}
		}

		Step(&line, n);
	}

	*speed = (double)line.flow[door] / (0.5 * ((double)line.depth[door - 1] + (double)line.depth[door])) * 1000.0 * 60.0 * (double)stepsAFrame;
	return (double)line.flow[door] * 60.0 * (double)stepsAFrame * 1000.0 * 1.0e-6;
}

// OVER A FALL of drop mm fed from a pool kept at head mm ten cells back: m2/s a metre of edge, once it is steady
static double OverAFall(float drop, float head)
{
	Line line = MakeLine(20);
	AvPxStepNumbers const n = Numbers(0.1f);
	double crossed = 0.0;

	for (size_t i = 0; i < 20; i++)
	{
		line.ground[i] = i < 14 ? 0.0f : drop;
		line.depth[i] = i < 14 ? head : 0.0f;
	}

	for (int s = 0; s < 3600; s++)
	{
		Step(&line, n);

		if (s >= 3000)
		{
			crossed += (double)line.flow[14];
		}

		for (size_t i = 0; i < 4; i++)
		{
			line.depth[i] = head;
		}

		for (size_t i = 14; i < 20; i++)
		{
			line.depth[i] = 0.0f;
		}
	}

	return crossed / 600.0 * 60.0 * 1000.0 * 1.0e-6;
}

// A POOL deep mm deep, 20 m long, with an UNEVEN FALL into its first cell (0 to 4.6 mm a step, the same numbers each time): how far a cell 14 m off moves from one
// step to the next, in the mean, once the pool's own steady rise is taken out, over the last 15 of 60 seconds: mm a step
static double PoolsMotion(float deep, float calm)
{
	Line line = MakeLine(20);
	AvPxStepNumbers const n = Numbers(calm);
	uint32_t seed = 3;
	double sum = 0.0;
	float last = deep;
	int counted = 0;

	for (size_t i = 0; i < 20; i++)
	{
		line.depth[i] = deep;
	}

	for (int s = 0; s < 3600; s++)
	{
		Step(&line, n);
		seed = seed * 1103515245u + 12345u;
		line.depth[0] += 4.6f * (float)((seed >> 8) & 0xffffu) / 65535.0f;

		if (s >= 2700)
		{
			sum += fabs((double)line.depth[14] - (double)last - 2.3 / 20.0);
			counted++;
		}

		last = line.depth[14];
	}

	return sum / (double)counted;
}

// A DRY LEVEL TUNNEL 100 m long fed at one end by water kept 500 mm deep: the seconds until 100 mm stands at its far end (0: not in ten minutes). *fed: what
// crosses out of the kept part between its 10th and 20th second, in the mean, m2/s a metre of side
static double TunnelSeconds(float calm, double *fed)
{
	Line line = MakeLine(110);
	AvPxStepNumbers const n = Numbers(calm);

	*fed = 0.0;

	for (int s = 0; s < 36000; s++)
	{
		for (size_t i = 0; i < 10; i++)
		{
			line.depth[i] = 500.0f;
		}

		Step(&line, n);

		if (s >= 600 && s < 1200)
		{
			*fed += (double)line.flow[10] / 600.0 * 60.0 * 1000.0 * 1.0e-6;
		}

		if (line.depth[109] >= 100.0f)
		{
			return (double)(s + 1) / 60.0;
		}
	}

	return 0.0;
}

// A CORRIDOR ENDING AT A FALL WHOSE FOOT FILLS: a pool kept at 1476 mm, six level cells dry at the start, a fall of fall mm, a foot of two cells and then cells
// kept empty. With a fall of 900 mm the foot's first cell stands at about the ledge's height with the corridor's flow through it; with 3000 mm it stays far
// under. Gives back how far the corridor's LAST cell's water ranges over the last 20 of 120 seconds, mm; *flow: what the fall passes in the mean, m2/s
static double LedgeAtItsPool(float fall, double *flow)
{
	Line line = MakeLine(18);
	AvPxStepNumbers const n = Numbers(0.1f);
	float least = 1.0e9f, most = 0.0f;

	*flow = 0.0;

	for (size_t i = 12; i < 18; i++)
	{
		line.ground[i] = fall;
	}

	for (int s = 0; s < 120 * 60; s++)
	{
		for (size_t i = 0; i < 6; i++)
		{
			line.depth[i] = 1476.0f;
		}

		for (size_t i = 14; i < 18; i++)
		{
			line.depth[i] = 0.0f;
		}

		Step(&line, n);

		if (s >= 100 * 60)
		{
			least = fminf(least, line.depth[11]);
			most = fmaxf(most, line.depth[11]);
			*flow += (double)line.flow[12] / 1200.0 * 60.0 * 1000.0 * 1.0e-6;
		}
	}

	return (double)most - (double)least;
}

// A CHUTE'S FOOT INTO A POOL: 1 m2/s running down 20 cells of 1 in 10 at the depth friction gives it there (218 mm at 4.6 m/s: three times its wave's speed),
// then a level floor to a pool kept at 700 mm at its far end: water that SLOWS. Over the last 20 of 240 seconds (the pool takes two minutes to find its level): *range: how far the water of the level
// floor's third cell ranges, mm; *least: the least water any cell of the level floor held, mm; *flow: what passes that third cell in the mean, m2/s
static void ChutesFoot(double *range, double *least, double *flow)
{
	Line line = MakeLine(60);
	AvPxStepNumbers const n = Numbers(0.1f);
	float const arrives = 1.0e6f / 1000.0f / 60.0f;   // 1 m2/s as mm of depth a step
	float low = 1.0e9f, high = 0.0f, driest = 1.0e9f;

	*flow = 0.0;

	for (size_t i = 0; i < 60; i++)
	{
		line.ground[i] = i < 20 ? 100.0f * (float)i : 2000.0f;
		line.depth[i] = i < 20 ? 218.0f : 700.0f;
	}

	for (size_t e = 0; e <= 20; e++)
	{
		line.flow[e] = arrives;
	}

	for (int s = 0; s < 240 * 60; s++)
	{
		line.flow[0] = arrives;
		line.flow[60] = line.flow[59];
		Step(&line, n);
		line.depth[0] = line.depth[1] = 218.0f;
		line.depth[58] = line.depth[59] = 700.0f;

		if (s >= 220 * 60)
		{
			low = fminf(low, line.depth[22]);
			high = fmaxf(high, line.depth[22]);
			*flow += (double)line.flow[23] / 1200.0 * 60.0 * 1000.0 * 1.0e-6;

			for (size_t i = 20; i < 58; i++)
			{
				driest = fminf(driest, line.depth[i]);
			}
		}
	}

	*range = (double)high - (double)low;
	*least = (double)driest;
}

// A ZIGZAG ON DEEP STILL WATER: a walled line of 24 cells, `deep` mm of water, every other cell `kick` mm higher and the ones between as much lower. How far
// apart two cells side by side stand after `seconds`, mm. *most: the most they stood apart at any step on the way (a zigzag that grows before it dies);
// *water: what the line holds at the end, less what it held at the start, mm of depth in all
static double ZigzagApart(float deep, float kick, int seconds, double *most, double *water)
{
	Line line = MakeLine(24);
	AvPxStepNumbers const n = Numbers(0.1f);

	for (size_t i = 0; i < 24; i++)
	{
		line.depth[i] = deep + ((i & 1) ? kick : -kick);
	}

	double const held = Water(line);
	double apart = 0.0;

	*most = 0.0;

	for (int s = 0; s <= seconds * 60; s++)
	{
		apart = 0.0;

		for (size_t i = 0; i + 1 < 24; i++)
		{
			apart = fmax(apart, fabs((double)line.depth[i] - (double)line.depth[i + 1]));
		}

		*most = fmax(*most, apart);

		if (s < seconds * 60)
		{
			Step(&line, n);
		}
	}

	*water = Water(line) - held;
	return apart;
}

// WATER THAT IS KICKED IN ONE PLACE, AND A ZIGZAG THAT ENDS IN STILL WATER: a walled line of 25 cells, 3 m of water. `shape`: 0 one cell `kick` mm higher
// (under 0: lower) in the middle; 1 a zigzag of `kick` either way over the first twelve cells, the other thirteen still. How far apart two cells side by side
// stand after `seconds`, mm (the most anywhere along the line); *most: the most at any step on the way
static double KickedApart(int shape, float kick, int seconds, double *most)
{
	Line line = MakeLine(25);
	AvPxStepNumbers const n = Numbers(0.1f);

	for (size_t i = 0; i < 25; i++)
	{
		line.depth[i] = 3000.0f + (shape == 0 ? (i == 12 ? kick : 0.0f) : (i < 12 ? ((i & 1) ? kick : -kick) : 0.0f));
	}

	double apart = 0.0;

	*most = 0.0;

	for (int s = 0; s <= seconds * 60; s++)
	{
		apart = 0.0;

		for (size_t i = 0; i + 1 < 25; i++)
		{
			apart = fmax(apart, fabs((double)line.depth[i] - (double)line.depth[i + 1]));
		}

		*most = fmax(*most, apart);

		if (s < seconds * 60)
		{
			Step(&line, n);
		}
	}

	return apart;
}

// ONE CELL OF A DEEP POOL FED EVERY STEP (what a fall landing in it does): a line of 25 cells of 3 m of water, its two ends kept at 3 m, its middle cell
// given `fed` mm a step. How far the fed cell stands over the cell beside it after `seconds`, mm
static double FedCellStands(float fed, int seconds)
{
	Line line = MakeLine(25);
	AvPxStepNumbers const n = Numbers(0.1f);

	for (size_t i = 0; i < 25; i++)
	{
		line.depth[i] = 3000.0f;
	}

	for (int s = 0; s < seconds * 60; s++)
	{
		line.depth[12] += fed;
		line.depth[0] = line.depth[24] = 3000.0f;
		Step(&line, n);
	}

	return (double)line.depth[12] - (double)line.depth[13];
}

// A CREST THAT POURS BOTH WAYS: a level line of 21 cells, its middle cell kept 300 mm deep, its two ends kept at 100 mm: the water runs off the middle
// toward both ends. What leaves the middle cell toward the higher numbers after two minutes, m2/s a metre of side (the two sides are the same water mirrored)
static double CrestFlow()
{
	Line line = MakeLine(21);
	AvPxStepNumbers const n = Numbers(0.1f);

	for (size_t i = 0; i < 21; i++)
	{
		line.depth[i] = 100.0f;
	}

	for (int s = 0; s < 120 * 60; s++)
	{
		line.depth[10] = 300.0f;
		line.depth[0] = line.depth[20] = 100.0f;
		Step(&line, n);
	}

	return (double)AvPxStep_ToFlow(line.flow[11], n) * 1.0e-6;
}

// THE FOOT OF A FLOODED STAIR (mark 113, "like broken glass"; a hall as wide as three identical cells is the same sums as this one line): a hall of 8 cells
// fed a STEADY `fed` m2/s a metre (its first two cells take it), 14 treads of 430 mm down, a flat floor of 30 cells, and two cells at the end that are a free fall (900 mm lower,
// kept dry: the water runs on and away). Stepped at `stepsASecond` for 240 s; read every fifth of a second from 120 s on. The game's own yardstick (water_flow_tell.h): the pairs on the
// FLAT that stand in one water (the lower surface over the higher ground) with both cells 500 mm deep or more, those over 100 mm apart, and each reading's most apart
struct StairFoot
{
	double pairs, rough, mostApart, mostApartEveryReading;   // means over the readings (pairs, rough pairs, the most apart of a reading), and the most of any reading
	int readings;
};

static StairFoot StairFootAt(float fed, int stepsASecond)
{
	int const hall = 8, treads = 14, flat = 30, cells = hall + treads + flat + 2;
	Line line = MakeLine((size_t)cells);
	AvPxStepNumbers n = Numbers(0.1f);
	StairFoot result = { 0.0, 0.0, 0.0, 0.0, 0 };
	double pairs = 0.0, rough = 0.0, mostSum = 0.0;

	n.stepSeconds = 1.0f / (float)stepsASecond;

	for (int z = 0; z < cells; z++)
	{
		int const down = z < hall ? 0 : (z < hall + treads ? z - hall + 1 : treads);

		line.ground[(size_t)z] = 430.0f * (float)down + (z >= hall + treads + flat ? 900.0f : 0.0f);
	}

	for (int step = 0; step < 240 * stepsASecond; step++)
	{
		Step(&line, n);
		line.depth[0] += fed * 1000.0f / (float)stepsASecond / 2.0f;
		line.depth[1] += fed * 1000.0f / (float)stepsASecond / 2.0f;
		line.depth[(size_t)(cells - 1)] = 0.0f;
		line.depth[(size_t)(cells - 2)] = 0.0f;

		if (step >= 120 * stepsASecond && step % (stepsASecond / 5) == 0)
		{
			float most = 0.0f;

			result.readings++;

			for (int z = hall + treads - 1; z < hall + treads + flat - 1; z++)
			{
				float const surfaceA = line.ground[(size_t)z] - line.depth[(size_t)z], surfaceB = line.ground[(size_t)z + 1] - line.depth[(size_t)z + 1];   // y grows down
				bool const one = fmaxf(surfaceA, surfaceB) < fminf(line.ground[(size_t)z], line.ground[(size_t)z + 1]);

				if (one && line.depth[(size_t)z] >= 500.0f && line.depth[(size_t)z + 1] >= 500.0f)
				{
					float const apart = fabsf(surfaceA - surfaceB);

					pairs += 1.0;
					rough += apart > 100.0f ? 1.0 : 0.0;
					most = fmaxf(most, apart);
				}
			}

			mostSum += (double)most;
			result.mostApartEveryReading = fmax(result.mostApartEveryReading, (double)most);
		}
	}

	result.pairs = pairs / (double)result.readings;
	result.rough = rough / (double)result.readings;
	result.mostApart = mostSum / (double)result.readings;
	return result;
}

int main()
{
	AvPxStepNumbers const n = Numbers(0.1f);

	printf("a pool stays still\n");
	{
		Line line = MakeLine(30);
		uint32_t seed = 11;
		bool still = true;

		for (size_t i = 0; i < 30; i++)
		{
			seed = seed * 1103515245u + 12345u;
			line.ground[i] = (float)((seed >> 8) % 400u);   // an uneven floor, whole millimetres
			line.depth[i] = line.ground[i] + 600.0f;   // the surface at y -600 everywhere
		}

		std::vector<float> const before = line.depth;

		for (int s = 0; s < 1000; s++)
		{
			Step(&line, n);
		}

		for (size_t i = 0; i < 30; i++)
		{
			still = still && memcmp(&before[i], &line.depth[i], sizeof(float)) == 0 && line.flow[i] == 0.0f;
		}

		Check(still, "a level surface over an uneven floor: after 1000 steps every depth is what it was, to the bit, and every pair's flow is 0");
	}

	printf("the two ends of a pair work out the same flow\n");
	{
		uint32_t seed = 5;
		bool same = true, someFall = false, someRun = false;
		auto const next = [&seed](float most) { seed = seed * 1103515245u + 12345u; return most * (float)((seed >> 8) & 0xffffu) / 65535.0f; };

		for (int t = 0; t < 2000; t++)
		{
			AvPxStepCell const a = { next(3000.0f), next(1500.0f), true }, b = { next(3000.0f), next(1500.0f), true };
			float const last = next(20.0f) - 10.0f, before = next(20.0f) - 10.0f, after = next(20.0f) - 10.0f;
			bool const inLine = (t & 1) != 0;
			bool const beforeFall = (t & 2) != 0, afterFall = (t & 4) != 0;
			float const headBefore = (t & 8) != 0 ? next(1500.0f) : 0.0f, headAfter = (t & 16) != 0 ? next(1500.0f) : 0.0f;
			float const fromA = AvPxStep_Pair(a, b, last, before, after, headBefore, headAfter, inLine, n, beforeFall, afterFall), fromB = AvPxStep_Pair(b, a, -last, -after, -before, headAfter, headBefore, inLine, n, afterFall, beforeFall), back = -fromB;

			same = same && memcmp(&fromA, &back, sizeof(float)) == 0;
			someFall = someFall || AvPxStep_IsAFall(a, b) || AvPxStep_IsAFall(b, a);
			someRun = someRun || (!AvPxStep_IsAFall(a, b) && !AvPxStep_IsAFall(b, a) && fromA != 0.0f);
		}

		Check(same, "2000 pairs of every kind, asked from each end with the flows of the line turned round: the one is the other with its sign changed, to the bit (nothing is made or lost)");
		Check(someFall && someRun, "(falls and runs were both among them)");
	}

	printf("a sheet on a slope ends at the speed the friction gives it (Manning)\n");
	{
		double const a = SlopeSpeed(10.0f, 200.0f, 180, 0.1f), b = SlopeSpeed(10.0f, 1000.0f, 180, 0.1f), c = SlopeSpeed(1.0f, 200.0f, 600, 0.1f), d = SlopeSpeed(1.0f, 1000.0f, 600, 0.1f);

		Check(fabs(a - 1368.0) < 30.0 && fabs(b - 4000.0) < 80.0, "the water arriving already running, on 1 in 100 after 180 s: 200 mm deep " + Num(a) + " mm/s (1368), a metre deep " + Num(b) + " (4000)");
		Check(fabs(c - 433.0) < 10.0 && fabs(d - 1265.0) < 40.0, "on 1 in 1000 after 600 s: 200 mm deep " + Num(c) + " mm/s (433), a metre deep " + Num(d) + " (1265)");
		Check(fabs(SlopeSpeed(10.0f, 1000.0f, 60, 0.0f) - SlopeSpeed(10.0f, 1000.0f, 60, 0.1f)) < 4.0, "and the weight changes an even flow by nothing (a metre on 1 in 100 after 60 s, with it and without, within 4 mm/s)");
		Check(b > 3200.0, "no hold on a run that arrives running: a metre of water is not stopped at its wave's speed (3132 mm/s)");

		// FROM STILL WATER IT GATHERS SPEED ONLY AS IT FALLS. Without the carried speed the first pair under a still pool ran up to Manning's speed for its depth
		// where it stood (4 m/s with 10 mm of fall behind it), and a doorway with 150 mm of head ran at the ceiling
		double firstPair = 0.0, mouth = 0.0;
		double const most = SlopeFromStill(10.0f, 1000.0f, 180, &firstPair, &mouth), mouthsWeir = 1.70;

		Check(fabs(firstPair - sqrt(2.0 * 9810.0 * 10.0)) < 5.0, "fed from STILL water, the first pair of a metre-deep 1 in 100 runs at what its own 10 mm of drop gives: " + Num(firstPair) + " mm/s (443)");
		// THE LIMIT THAT WAS (a hold on the run's gain told a pair's flow by the deeper water on its upper side: the kept pool gave the slope 2.265 m2/s for its
		// weir's 1.700, and the thinner water below ran at 1.298 of what its fall gave). With the speed carried along the pool's mouth passes its weir within a
		// tenth, and no pair under it runs faster than its fall from the pool's surface gives
		Check(mouth > 0.9 * mouthsWeir && mouth < 1.1 * mouthsWeir && most > 0.9 && most <= 1.0, "a kept pool gives the slope under it " + Num(mouth, 3) + " m2/s for its weir's 1.700 (within a tenth), and the fastest pair under it runs at " + Num(most, 3) + " of what its fall gives: never more");
	}

	printf("a doorway between two pools runs as its head gives\n");
	{
		// 150 mm of head gives water sqrt(2 g x 0.15 m) = 1.72 m/s, and 1.3 m of it 2.2 m2/s. The pools are kept 5 and 10 cells back from the pair: kept AT the
		// pair the line is a channel forced full, where the water arrives running through cells whose level never drops, and with its speed's height counted it
		// passes more (3.0 m2/s; 4.8 by the same sums on paper), which is no doorway. Without the carried speed the pair ran at the ceiling (14 m2/s at 10 m/s)
		double const fair = 1.3 * sqrt(2.0 * 9.81 * 0.15);
		bool all = true;
		std::string said;

		for (int back = 5; back <= 10; back += 5)
		{
			double speed = 0.0;
			double const flow = Doorway(back, &speed);

			all = all && fabs(flow - fair) < fair / 3.0 && speed > 0.0 && speed < 2500.0;
			said += std::string(back > 5 ? "; " : " ") + Num(flow, 2) + " m2/s at " + Num(speed) + " mm/s kept " + Num(back) + " cells back";
		}

		Check(all, "pools of 1400 and 1250 mm after 180 s:" + said + " (each within a third of " + Num(fair, 2) + " m2/s, and under 2.5 m/s)");

		// THE SAME WATER WHATEVER THE STEP'S LENGTH. The card can be asked for more, shorter steps a frame. Everything in the step is told in metres and
		// seconds but one thing was not: the weighting mixed a pair with the two in line by a share A STEP, so four steps a frame mixed four times as much
		// a second, and this doorway passed 2.80 m2/s for 2.50 (sixteen steps: 2.98). The share is a second's now (0.1 a sixtieth of a second)
		double speedAtOne = 0.0, speedAtFour = 0.0;
		double const atOne = Doorway(5, &speedAtOne, 1), atFour = Doorway(5, &speedAtFour, 4);

		Check(fabs(atFour - atOne) < 0.01 * atOne && fabs(speedAtFour - speedAtOne) < 0.01 * speedAtOne, "the doorway passes the same water with one step a frame and with four: " + Num(atOne, 3) + " and " + Num(atFour, 3) + " m2/s, at " + Num(speedAtOne) + " and " + Num(speedAtFour) + " mm/s (within 1 in 100)");

		// THE CARRIED SPEED ON ONE PAIR, BY HAND: a metre of water beside 900 mm on a level floor; 30 mm of depth a step arrives through the pair behind (a metre
		// standing at it: 1.8 m/s) and 30 leaves through the pair ahead (900 mm at it: 2 m/s). Friction's division: 1 + g x dt x n^2 x |q| / h^(7/3), m and s
		AvPxStepCell const upper = { 0.0f, 1000.0f, true }, lower = { 0.0f, 900.0f, true };
		double const dt = 1.0 / 60.0, drive = 9810.0 * 1000.0 * dt * 100.0 / 1000.0;   // gravity's push on a metre of water over 100 mm of drop, mm2 a second a step

		// said to run at 60 mm a step, 3.6 m/s: FASTER than the water behind it, so it gathers speed, and that costs it the speed's height:
		// 1000 x (3600^2 - 1800^2) x dt / (2 x 1000) = 81,000 mm2/s
		double const gathering = (3.6e6 - 1000.0 * (3600.0 * 3600.0 - 1800.0 * 1800.0) * dt / 2000.0 + drive) / (1.0 + 9.81 * dt * 0.025 * 0.025 * 3.6) / 60000.0;
		float const fromAbove = AvPxStep_Pair(upper, lower, 60.0f, 30.0f, 30.0f, 1000.0f, 900.0f, false, n, false, false), fromUnder = AvPxStep_Pair(lower, upper, -60.0f, -30.0f, -30.0f, 900.0f, 1000.0f, false, n, false, false);

		Check(fabs((double)fromAbove - gathering) < 0.01 && fromUnder == -fromAbove, "one pair faster than the water behind it pays the speed's height for what it gathers: it passes " + Num(fromAbove, 2) + " mm a step (" + Num(gathering, 2) + " by hand), asked from above and from under");

		// said to run at 20 mm a step, 1.2 m/s: SLOWER than the water behind it: the term takes nothing, and the pair is the paper's own sum
		double const slowing = (1.2e6 + drive) / (1.0 + 9.81 * dt * 0.025 * 0.025 * 1.2) / 60000.0;
		float const slowAbove = AvPxStep_Pair(upper, lower, 20.0f, 30.0f, 30.0f, 1000.0f, 900.0f, false, n, false, false), slowUnder = AvPxStep_Pair(lower, upper, -20.0f, -30.0f, -30.0f, 900.0f, 1000.0f, false, n, false, false);

		Check(fabs((double)slowAbove - slowing) < 0.01 && slowUnder == -slowAbove, "one pair slower than the water behind it takes nothing from the term: " + Num(slowAbove, 2) + " mm a step (" + Num(slowing, 2) + " by hand), from both ends");

		// A SPEED IS NEVER PAST THE CEILING: the pair is said to have run at 40 mm a step, and 0.02 mm stands at it now (a front's thin edge, a cell emptied, a
		// wrong number off the card): flow over water would be 120 km/s, and the term takes its square. Behind it stands a metre, running at 2.4 m/s: so the pair
		// "gathers speed", and unheld the speed's height it would pay is a thousand times its flow: the pair would turn round and run BACKWARD at the ceiling's
		// half. Each speed is held to the ceiling first: the pair keeps its way, and passes no more than the ceiling's flow of the water it has
		AvPxStepCell const thin = { 0.0f, 0.02f, true }, thinner = { 0.0f, 0.012f, true };
		float const fromThin = AvPxStep_Pair(thin, thinner, 40.0f, 40.0f, 0.0f, 1000.0f, 0.0f, false, n, false, false), fromThinner = AvPxStep_Pair(thinner, thin, -40.0f, 0.0f, -40.0f, 0.0f, 1000.0f, false, n, false, false);
		float const ceilingOfIt = 0.02f * 10000.0f / 60.0f / 1000.0f;

		Check(fromThin == fromThin && fromThin >= 0.0f && fromThin <= ceilingOfIt * 1.001f && fromThinner == -fromThin,
			"a pair said to have run at 40 mm a step with 0.02 mm now standing at it gives a number, keeps its way, and passes no more than the ceiling's flow of that water (" + Num(fromThin * 1000.0f, 4) + " thousandths of a mm a step, the ceiling " + Num(ceilingOfIt * 1000.0f, 4) + "), from both ends");
	}

	printf("a way is as wide as its clear lines\n");
	{
		// the same doorway with a third of its side open, and with two thirds: each passes about that share of what the whole doorway does (a little more for
		// each mm of it: a narrower door draws its pool down less). And the control: with a narrow pair's kept flow read as it was kept, it never gets up to speed
		double speed = 0.0;
		double const whole = Doorway(5, &speed), third = Doorway(5, &speed, 1, 1.0f / 3.0f), twoThirds = Doorway(5, &speed, 1, 2.0f / 3.0f), control = Doorway(5, &speed, 1, 1.0f / 3.0f, true);

		Check(third > 0.30 * whole && third < 0.50 * whole && twoThirds > 0.62 * whole && twoThirds < 0.85 * whole && twoThirds > third,
		      "a doorway a third open passes " + Num(third, 2) + " m2/s and one two thirds open " + Num(twoThirds, 2) + ", of the whole door's " + Num(whole, 2) + ": about their shares");
		Check(control < 0.15 * whole, "and with the kept flow of the narrow pair read as it was kept (not over its width) the same door passes " + Num(control, 3) + " m2/s: it never gets up to speed, which is why the width stands at both ends of the sums");
		Check(AvPxStep_Width(0.5f) == 0.5f && AvPxStep_Width(7.0f) == 1.0f && AvPxStep_Width(0.0f) == 0.0f && AvPxStep_Width(-1.0f) == 0.0f && AvPxStep_Width(sqrtf(-1.0f)) == 0.0f
		      && AvPxStep_ThroughWidth(6.0f, 0.5f) == 3.0f && AvPxStep_PerOpenSide(3.0f, 0.5f) == 6.0f && AvPxStep_PerOpenSide(3.0f, 0.0f) == 0.0f && AvPxStep_ThroughWidth(sqrtf(-1.0f), 1.0f) == 0.0f,
		      "a width is held from nothing to all; none, under nothing or no number is no way; through half a side passes half, and what was kept of it reads double");
	}

	printf("a fall is a weir\n");
	{
		double const low = OverAFall(1000.0f, 200.0f), high = OverAFall(5000.0f, 200.0f), weirOfThePool = 1.70 * pow(0.2, 1.5);

		Check(fabs(low - high) < 0.002, "over a fall fed from a pool kept at 200 mm the flow is the same for a drop of 1 m and of 5 m: " + Num(low, 3) + " and " + Num(high, 3) + " m2/s a metre of edge");
		// (ten metres of floor lie between the kept cells and the edge, and 200 mm of water running over them loses about 26 mm of its head to friction:
		// the weir of what reaches the edge is 0.123. So: under the still pool's weir, and no less than three quarters of it)
		Check(low >= 0.75 * weirOfThePool && low <= 1.0 * weirOfThePool, "and it is the weir of the pool's own head (" + Num(weirOfThePool, 3) + ") less what ten metres of floor take: never over it, never under three quarters of it");

		// A DEEPER POOL THE SAME. (When the edge passed the weir's number for its own water, or whatever had run up along the floor behind it, a pool kept at
		// 500 mm passed up to twice its weir)
		double const deep = OverAFall(3000.0f, 500.0f), weirOfTheDeep = 1.70 * pow(0.5, 1.5);

		Check(deep >= 0.85 * weirOfTheDeep && deep <= 1.15 * weirOfTheDeep, "a pool kept at 500 mm beside a drop passes " + Num(deep, 3) + " m2/s for its weir's " + Num(weirOfTheDeep, 3) + ": within 15 in 100 too");
		Check(fabs((double)AvPxStep_Weir(200.0f, n) * 60.0 * 1000.0 * 1.0e-6 - weirOfThePool) < 0.001, "the weir's own sum: 1.70 x the head (m) to the power 1.5: " + Num(weirOfThePool, 3) + " m2/s for 200 mm");

		AvPxStepCell const tread = { 0.0f, 50.0f, true }, belowThin = { 420.0f, 100.0f, true }, belowDeep = { 420.0f, 430.0f, true };

		Check(AvPxStep_IsAFall(tread, belowThin) && AvPxStep_IsAFall(belowThin, tread) && !AvPxStep_IsAFall(tread, belowDeep) && !AvPxStep_IsAFall(belowDeep, tread),
			"a stair's pair is a fall while the water below is thinner than the cell's drop (100 mm under a 420 mm drop), and is none once it is deeper (430 mm); asked either way round");

		// A STREAM THAT COMES DOWN A FALL GOES OVER AT ITS OWN FLOW: the upper cell 100 mm deep (its edge's own flow 0.099 m2/s: 1.65 mm of depth a step), the pair behind it bringing 5 mm of depth a step (0.3 m2/s)
		AvPxStepCell const edge = { 0.0f, 100.0f, true }, pit = { 3000.0f, 0.0f, true };
		float const still = AvPxStep_Pair(edge, pit, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, false, n), running = AvPxStep_Pair(edge, pit, 0.0f, 5.0f, 0.0f, 0.0f, 0.0f, false, n), fromBelow = AvPxStep_Pair(pit, edge, 0.0f, 0.0f, -5.0f, 0.0f, 0.0f, false, n);

		float const edgesOwn = 100.0f * sqrtf(9810.0f * 100.0f) / 60.0f / 1000.0f;   // 100 mm of water at the speed a wave travels in it, as mm of depth a step

		Check(fabsf(still - edgesOwn) < 0.001f, "still water at an edge goes over at the edge's own flow: its water at the speed a wave travels in it (" + Num(edgesOwn, 3) + " mm a step for 100 mm)");
		Check(fabsf(running - 5.0f) < 0.0001f && fabsf(fromBelow + 5.0f) < 0.0001f, "a stream arriving DOWN A FALL at the edge faster than that goes over at its own flow (5 mm of depth a step), asked from above and from below");

		// the same 5 mm a step arriving ALONG A FLOOR adds nothing: water cannot reach an edge along a floor faster than a wave travels in the depth standing there
		float const alongAFloor = AvPxStep_Pair(edge, pit, 0.0f, 5.0f, 0.0f, 0.0f, 0.0f, false, n, false, false), fromBelowAlong = AvPxStep_Pair(pit, edge, 0.0f, 0.0f, -5.0f, 0.0f, 0.0f, false, n, false, false);

		Check(alongAFloor == still && fromBelowAlong == -still, "the same stream arriving ALONG A FLOOR goes over at the edge's own flow and no more, asked from above and from below");
		Check(AvPxStep_Pair(edge, pit, 0.0f, 1.2f, 0.0f, 0.0f, 0.0f, false, n, false, false) == still && AvPxStep_Pair(edge, pit, 0.0f, 1.2f, 0.0f, 0.0f, 0.0f, false, n) == still, "and a stream slower than the edge's flow changes nothing, along a floor or down a fall");
		Check(AvPxStep_Pair(edge, pit, 0.0f, 500.0f, 0.0f, 0.0f, 0.0f, false, n) <= AvPxStep_Friction(100.0f, 2900.0f, n) + 0.0001f && AvPxStep_Friction(100.0f, 2900.0f, n) <= 100.0f / 6.0f + 0.001f,
			"but never more than friction lets that depth run down that drop, which is never more than the ceiling's sixth of the cell");
		Check(AvPxStep_Pair(edge, pit, 40.0f, 0.0f, 0.0f, 0.0f, 0.0f, false, n) == still, "and a fall keeps no flow of its own from the last step");

		// A RIVER OVER A BUMP IS NOT HELD: a metre of water on both sides of a ledge 50 mm high, running at 3 mm of depth a step
		AvPxStepCell const upRiver = { 0.0f, 1000.0f, true }, downRiver = { 50.0f, 1040.0f, true }, levelDown = { 0.0f, 990.0f, true };

		Check(fabsf(AvPxStep_Pair(upRiver, downRiver, 3.0f, 3.0f, 3.0f, 0.0f, 0.0f, true, n) - AvPxStep_Pair(upRiver, levelDown, 3.0f, 3.0f, 3.0f, 0.0f, 0.0f, true, n)) < 0.02f,
			"a river a metre deep over a 50 mm bump of its bed runs as it does over a level bed with the same surfaces: no hold");

		// JUST PAST A FALL NOTHING JUMPS: the water below rising through the ledge's height in tenths of a millimetre
		float lastFlow = AvPxStep_Pair(edge, pit, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, false, n), mostJump = 0.0f;

		for (int tenth = -20; tenth <= 600; tenth++)
		{
			AvPxStepCell const rising = { 3000.0f, 3000.0f + (float)tenth * 0.1f, true };   // its surface from 2 mm under the ledge to 60 mm over it
			float const flow = AvPxStep_Pair(edge, rising, lastFlow, 0.0f, 0.0f, 0.0f, 0.0f, false, n);

			mostJump = fmaxf(mostJump, fabsf(flow - lastFlow));
			lastFlow = flow;
		}

		Check(mostJump < 0.05f * AvPxStep_Weir(100.0f, n) + 0.01f, "as the pool below rises past the ledge, the pair's flow never moves by more than a twentieth of the weir in a tenth of a millimetre (" + Num(mostJump, 4) + " mm a step)");
	}

	printf("just past a fall the flow is still held\n");
	{
		// the upper cell 100 mm deep on a ledge; the water below standing 5 mm over the ledge (a tenth of half the head), then 60 mm over it (past half): the pair
		// run for ten seconds with nothing arriving, its own last flow given back to it each step
		AvPxStepCell const edge = { 0.0f, 100.0f, true }, justOver = { 3000.0f, 3005.0f, true }, wellOver = { 3000.0f, 3060.0f, true };
		float held = 0.0f, free = 0.0f;

		for (int s = 0; s < 600; s++)
		{
			held = AvPxStep_Pair(edge, justOver, held, 0.0f, 0.0f, 0.0f, 0.0f, false, n);
			free = AvPxStep_Pair(edge, wellOver, free, 0.0f, 0.0f, 0.0f, 0.0f, false, n);
		}

		float const own = 100.0f * sqrtf(9810.0f * 100.0f) / 60.0f / 1000.0f;             // the edge's own flow for its 100 mm, mm of depth a step
		// 100 mm of water at the speed 40 mm of drop gives it from rest, less friction over the one cell: v^2 = g x drop / cell / (1 / (2 cell) + g n^2 / h^(4/3)), m and s
		float const byItsDrop = (float)(0.1 * sqrt(9.81 * 0.04 / (0.5 + 9.81 * 0.025 * 0.025 / pow(0.1, 4.0 / 3.0))) * 1.0e6 / 60000.0);

		Check(fabsf(held - own) <= own * 0.001f, "the pool below 5 mm over the ledge: after ten seconds the pair still passes " + Num(held, 3) + " mm a step, the edge's own " + Num(own, 3) + ", whole: a ledge passes no more for the pool below having reached it");
		Check(fabsf(free - byItsDrop) < 0.01f, "60 mm over it (past half the head) the fall's hold is gone, and the run passes what its own 40 mm of drop gives 100 mm of water from rest, less friction: " + Num(free, 3) + " mm a step (" + Num(byItsDrop, 3) + ")");
	}

	printf("a stair is a chute\n");
	{
		Line line = MakeLine(42);
		double foot = 0.0;

		for (size_t i = 0; i < 42; i++)
		{
			line.ground[i] = i < 15 ? 0.0f : (i < 22 ? 420.0f * (float)(i - 14) : 2940.0f);
			line.depth[i] = i < 15 ? 200.0f : 0.0f;
		}

		for (int s = 0; s < 1200; s++)
		{
			for (size_t i = 0; i < 5; i++)
			{
				line.depth[i] = 200.0f;
			}

			Step(&line, n);

			if (foot == 0.0 && line.depth[22] >= 10.0f)
			{
				foot = (double)(s + 1) / 60.0;
			}
		}

		double const flow = (double)line.flow[19] * 60.0 * 1000.0 * 1.0e-6, speed = line.depth[18] > 0.0f ? (double)line.flow[19] / (double)line.depth[18] * 1000.0 * 60.0 : 0.0;

		Check(fabs(flow - 1.70 * pow(0.2, 1.5)) < 0.25 * 1.70 * pow(0.2, 1.5), "a 7 m stair fed by a street kept at 200 mm passes the street's weir: " + Num(flow, 3) + " m2/s (0.152), within a quarter");
		Check(speed > 2000.0 && speed < 4000.0, "and runs at " + Num(speed) + " mm/s on its middle tread (between 2 and 4 m/s: a chute, not a cascade)");
		Check(foot > 0.0 && foot < 5.0, "its foot wet after " + Num(foot, 1) + " s");
	}

	printf("a ledge whose pool has reached it passes no more than a free one, and does not pulse\n");
	{
		// (the row's corridor is six cells from a pool kept at 1476 mm; its flow is a tenth over that pool's weir, 3.06, as a pool's mouth is in these sums)
		// Held to the fall's flow DIVIDED by (1 - how far the pool below had risen), a just-drowned ledge passed more than the free fall: the cell above drained,
		// the pool below sank under the ledge, the fall's rule came back: the corridor's last cell went from 757 to 1024 mm and back about once a second
		double atItsPool = 0.0, free = 0.0;
		double const range = LedgeAtItsPool(900.0f, &atItsPool), rangeFree = LedgeAtItsPool(3000.0f, &free);

		Check(range < 5.0 && rangeFree < 5.0, "a corridor's last cell before a fall of 900 mm whose foot stands at the ledge: its water ranges " + Num(range, 1) + " mm over 20 s (" + Num(rangeFree, 1) + " before a fall of 3 m)");
		Check(free > 2.5 && atItsPool <= free * 1.01, "and the ledge passes " + Num(atItsPool, 3) + " m2/s, no more than the free fall's " + Num(free, 3));
	}

	printf("water that slows: a chute's foot into a pool\n");
	{
		double range = 0.0, least = 0.0, flow = 0.0;
		long long const firedBefore = jumpPairSteps;

		ChutesFoot(&range, &least, &flow);

		Check(jumpPairSteps - firedBefore > 1000, "and the jump's tell fires in it (" + Num((double)(jumpPairSteps - firedBefore)) + " pair-steps over 20 s): the row holds the jump, not a calm that was always there");
		Check(range < 10.0 && least > 100.0, "1 m2/s down 1 in 10 into a level floor before a pool kept at 700 mm: the floor's third cell ranges " + Num(range, 1) + " mm over 20 s and no cell of the floor falls under " + Num(least)
			+ " mm: the pool stands against the chute, no surge");
		Check(fabs(flow - 1.0) < 0.05, "and what arrives passes: " + Num(flow, 3) + " m2/s");
	}

	printf("a zigzag on deep still water dies, and does not grow first\n");
	{
		// Found on a level, at a flooded stair's foot: 2 to 3 m of water whose cells side by side stood up to 1.9 m apart, high and low in turn, and never
		// settled. The weighting is what kills such a zigzag, and it was switched off on any pair with a drop of its own over 30 mm: so a zigzag over 30 mm
		// switched off the one thing that kills it, and grew. A pair that runs against BOTH the pairs in line with it is no longer excused by its drop
		double most = 0.0, water = 0.0;
		long long const firedBefore = jumpPairSteps;
		double const metre = ZigzagApart(3000.0f, 1000.0f, 5, &most, &water);

		Check(jumpPairSteps == firedBefore, "the still pit kicked has no fast water, so the jump's tell never asks for any of the weighting there (" + Num((double)(jumpPairSteps - firedBefore)) + " pair-steps)");

		Check(metre < 100.0 && most <= 2000.5, "a metre either way on 3 m of water: after 5 s two cells side by side stand " + Num(metre, 1) + " mm apart (under 100), and at no step more than they began with ("
			+ Num(most, 0) + " of 2000)");
		Check(fabs(water) < 0.5, "and the water is kept (" + Num(water, 3) + " mm of depth in all, of 72 m)");

		double const third = ZigzagApart(3000.0f, 300.0f, 5, &most, &water);

		Check(third < 30.0 && most <= 600.5, "300 mm either way: after 5 s " + Num(third, 1) + " mm apart (under 30), never over its 600 (" + Num(most, 0) + ")");

		double const small = ZigzagApart(3000.0f, 10.0f, 2, &most, &water);

		Check(small < 5.0, "10 mm either way (under the drop's 30 mm, where the weighting always was on): after 2 s " + Num(small, 2) + " mm apart, as before");

		double const shallow = ZigzagApart(400.0f, 150.0f, 5, &most, &water);

		Check(shallow < 30.0 && most <= 300.5, "150 mm either way on 400 mm of water: after 5 s " + Num(shallow, 1) + " mm apart (under 30), never over its 300 (" + Num(most, 0) + ")");

		// ONE CELL KICKED is no zigzag (each of its two pairs runs against one pair and has still water on its other side), and neither is THE LAST TOOTH of a
		// zigzag that ends in still water: the tell does not take them. They must die all the same, by the water's own spreading, and not ring
		double const high = KickedApart(0, 1000.0f, 5, &most);

		Check(high < 100.0 && most <= 1000.5, "one cell a metre high on 3 m of still water: after 5 s two cells side by side stand " + Num(high, 1) + " mm apart at most (under 100), never over its 1000 (" + Num(most, 0) + ")");

		double const low = KickedApart(0, -1000.0f, 5, &most);

		Check(low < 100.0 && most <= 1000.5, "one cell a metre low: after 5 s " + Num(low, 1) + " mm apart (under 100), never over its 1000 (" + Num(most, 0) + ")");

		double const ends = KickedApart(1, 300.0f, 5, &most);

		Check(ends < 30.0 && most <= 600.5, "a zigzag of 300 mm that ends in still water: after 5 s " + Num(ends, 1) + " mm apart anywhere along it, its end too (under 30), never over its 600 (" + Num(most, 0) + ")");

		// a cell fed every step (17 mm a step is a cubic metre a second into one square metre): a mound that stands, not one that grows
		double const moundAt30 = FedCellStands(17.0f, 30), moundAt60 = FedCellStands(17.0f, 60), moundAt120 = FedCellStands(17.0f, 120);

		Check(moundAt60 > 0.0 && moundAt60 < 300.0 && fabs(moundAt120 - moundAt60) < 0.05 * moundAt60 + 1.0, "one cell of a deep pool fed a cubic metre a second stands " + Num(moundAt30, 1) + ", " + Num(moundAt60, 1)
			+ " and " + Num(moundAt120, 1) + " mm over the cell beside it after 30, 60 and 120 s: a mound that stands (under 300 mm, the last two within 5 in 100)");

		// and a pair that runs against ONE pair in line without being a zigzag: a crest pouring both ways (its two pairs run against each other, each with the
		// pair beyond). It must pass what it passed: told as "against either", it passed 0.1013, a third
		double const crest = CrestFlow();

		Check(crest > 0.0 && fabs(crest - kCrestAsItWas) <= 0.03 * kCrestAsItWas, "a crest kept at 300 mm pouring both ways into 100 mm passes " + Num(crest, 4) + " m2/s a metre each way (it passed "
			+ Num(kCrestAsItWas, 4) + " before the zigzag's tell: within 3 in 100)");
	}

	printf("the foot of a flooded stair does not stand in steps (mark 113, \"like broken glass\")\n");
	{
		// a hall fed steadily, 14 treads of 430 mm, a flat floor of 30 cells and a free fall (StairFootAt). The water runs down the stair faster than its own wave and meets
		// the slower water of the flat: a jump. Without a treatment it stood in steps a metre apart between cells side by side, and a second state of the sums
		StairFoot const four = StairFootAt(4.0f, 60);

		Check(four.pairs > 20.0 && four.rough == 0.0 && four.mostApartEveryReading <= 100.0, "fed 4 m2/s: on the flat " + Num(four.pairs, 1) + " pairs stand in one water, both 500 mm deep or more, from 120 s to 240 s, and none stands over 100 mm apart (" + Num(four.rough, 1)
			+ " a reading; the most of any reading " + Num(four.mostApartEveryReading, 0) + " mm)");

		StairFoot const five = StairFootAt(5.5f, 60);

		Check(five.pairs > 20.0 && five.mostApart < 700.0, "fed 5.5 m2/s: the most apart of each reading, mean over 120 s to 240 s, is " + Num(five.mostApart, 0) + " mm (under 700; " + Num(five.rough, 1) + " rough pairs a reading of " + Num(five.pairs, 1) + ")");
	}

	printf("the jump's tell, by hand numbers: water 1000 mm deep behind and ahead, a step of a sixtieth\n");
	{
		// The ramps were tuned on the same sums, so every other row would pass with the Froude number off by a constant: these are worked by hand. sqrt(9810 x 1000) = 3132.1
		// mm/s is Froude 1.00 at 1000 mm of water. A flow is the speed x the water standing (mm/s x mm). The share at a sixtieth of a second is 0.5, so a whole jump asks for 0.5
		AvPxStepNumbers const n = Numbers(0.1f);
		float const wave = sqrtf(9810.0f * 1000.0f);
		struct ByHand
		{
			double comingFroude, slowedBy, share;
			char const *what;
		};
		ByHand const cases[] = {
			{ 0.65, 0.30, 0.0, "arriving at Froude 0.65 (2035.9 mm/s), slowed by 3 tenths (leaving at 1425.1): the ramp's low end, none" },
			{ 1.05, 0.30, 0.5, "arriving at Froude 1.05 (3288.7 mm/s), slowed by 3 tenths (leaving at 2302.1): the ramp's high end, whole" },
			{ 1.00, 0.30, 0.4375, "arriving at Froude 1.00 (3132.1 mm/s), slowed by 3 tenths: (1.00 - 0.65) / 0.40 = 0.875 of it" },
			{ 1.05, 0.00, 0.0, "arriving at 3288.7 mm/s and leaving at the same speed (slowed by 0): none" },
			{ 1.05, 0.15, 0.25, "arriving at 3288.7 mm/s, leaving at 2795.4 (slowed by 0.15): half of it" },
		};

		for (ByHand const &c : cases)
		{
			float const speedIn = (float)(c.comingFroude * (double)wave), speedOut = (float)((double)speedIn * (1.0 - c.slowedBy));
			float const flowIn = speedIn * 1000.0f, flowOut = speedOut * 1000.0f;
			float const toward = AvPxStep_JumpWeight(flowIn, flowIn, flowOut, 1000.0f, 1000.0f, n);
			float const back = AvPxStep_JumpWeight(-flowIn, -flowOut, -flowIn, 1000.0f, 1000.0f, n);   // the same pair seen from its other end: before and after swapped and turned

			Check(fabs((double)toward - c.share) <= 0.001 && fabs((double)back - c.share) <= 0.001, std::string(c.what) + ": " + Num((double)toward, 4) + " and " + Num((double)back, 4) + " from the other end, by hand " + Num(c.share, 4));
		}

		Check(AvPxStep_JumpWeight(0.0f, 2.0e6f, 1.0e6f, 1000.0f, 1000.0f, n) == 0.0f, "a pair with no flow of its own asks nothing (the way it would run is not known)");
		Check(AvPxStep_JumpWeight(3.0e6f, 3.0e6f, 1.0e6f, 0.0f, 1000.0f, n) == 0.0f, "water arriving through a pair that has none standing counts as no water arriving");
	}

	printf("the jump's share by the step's length, and a step that is no number\n");
	{
		double const sixtieth = AvPxStep_JumpShare(1.0f / 60.0f), fortieth = AvPxStep_JumpShare(1.0f / 240.0f);

		Check(fabs(sixtieth - 0.5) < 1.0e-6, "a step of a sixtieth of a second gives the told share, 0.5: " + Num(sixtieth, 6));
		Check(fabs(fortieth - (1.0 - pow(0.5, 0.25))) < 1.0e-6, "a step of a two hundred and fortieth gives 1 - 0.5 ^ 0.25: " + Num(fortieth, 6));
		Check(fabs(pow(1.0 - fortieth, 4.0) - 0.5) < 1.0e-5, "and four such steps keep exactly half: " + Num(pow(1.0 - fortieth, 4.0), 6));
		Check(AvPxStep_JumpShare(0.0f) == 0.0f && AvPxStep_JumpShare(-1.0f / 60.0f) == 0.0f && AvPxStep_JumpShare(NAN) == 0.0f && AvPxStep_JumpShare(INFINITY) == 0.0f, "a step that is none long, under 0, no number or endless gives 0");
		Check(AvPxStep_JumpShare(1.0f) >= 0.0f && AvPxStep_JumpShare(1.0f) <= 1.0f, "and a long step is held to 0 to 1: " + Num((double)AvPxStep_JumpShare(1.0f), 6));
	}

	printf("the jump's tell reads the same from either end of a pair\n");
	{
		AvPxStepNumbers const n = Numbers(0.1f);
		int swapped = 0, tried = 0, asked = 0;

		for (float q : { 3.5e6f, 1.0e6f, 6.0e5f, -3.5e6f, -1.0e6f, 0.0f })
		{
			for (float before : { 3.0e6f, 2.0e6f, 5.0e5f, 0.0f, -1.0e6f })
			{
				for (float after : { 3.0e6f, 2.0e6f, 5.0e5f, 0.0f, -1.0e6f })
				{
					for (float headBefore : { 1000.0f, 700.0f })
					{
						for (float headAfter : { 1000.0f, 400.0f })
						{
							float const one = AvPxStep_JumpWeight(q, before, after, headBefore, headAfter, n);
							float const other = AvPxStep_JumpWeight(-q, -after, -before, headAfter, headBefore, n);

							tried++;
							asked += one > 0.0f ? 1 : 0;
							swapped += fabsf(one - other) <= 1.0e-6f ? 0 : 1;
						}
					}
				}
			}
		}

		Check(swapped == 0 && asked > 20, "(q, before, after, headBefore, headAfter) and (-q, -after, -before, headAfter, headBefore) give the same share in " + Num((double)tried) + " cases, q of both signs and a pair ahead running back among them (" + Num((double)asked) + " of them ask for some)");
	}

	printf("the foot of a flooded stair holds across the step's length\n");
	{
		// The share is told for a sixtieth of a second and taken to the step's length by its power, so the water is smoothed as much in each sixtieth whatever the step: the same
		// scene stepped at 1/60 and at 1/240 gives the flat's rough pairs and the most apart within a fifth of each other
		for (float fed : { 4.0f, 5.5f })
		{
			StairFoot const slow = StairFootAt(fed, 60), fast = StairFootAt(fed, 240);
			double const roughSlack = 0.2 * fmax(slow.rough, fast.rough) + 0.5, apartSlack = 0.2 * fmax(slow.mostApart, fast.mostApart) + 1.0;

			Check(fabs(slow.rough - fast.rough) <= roughSlack && fabs(slow.mostApart - fast.mostApart) <= apartSlack, "fed " + Num((double)fed, 1) + " m2/s at 1/60 and at 1/240: rough pairs a reading " + Num(slow.rough, 1) + " and " + Num(fast.rough, 1) + ", the most apart (mean) " + Num(slow.mostApart, 0)
				+ " and " + Num(fast.mostApart, 0) + " mm (within a fifth)");
		}
	}

	printf("never more than a cell has\n");
	{
		float atTheCeiling[4] = { 1000.0f / 6.0f, 1000.0f / 6.0f, 1000.0f / 6.0f, 1000.0f / 6.0f }, tooMuch[4] = { 400.0f, 300.0f, -50.0f, 800.0f };   // (what a cell SENDS is never under nothing: a number under it is nothing)

		AvPxStep_Scale(atTheCeiling, 1000.0f);
		AvPxStep_Scale(tooMuch, 1000.0f);
		Check(atTheCeiling[0] == 1000.0f / 6.0f && atTheCeiling[3] == 1000.0f / 6.0f, "four pairs at the ceiling (10 m/s: a sixth of the cell each) ask for two thirds: all sent");
		Check(fabsf(tooMuch[0] + tooMuch[1] + tooMuch[3] - 1000.0f) < 0.01f && tooMuch[2] == 0.0f && fabsf(tooMuch[0] / tooMuch[1] - 400.0f / 300.0f) < 0.0001f,
			"three sides asking for 1500 mm of a cell that has 1000: scaled to what it has, in the same shares; a side asked for less than nothing sends nothing");

		float fromNothing[4] = { 5.0f, 5.0f, 5.0f, 5.0f };

		AvPxStep_Scale(fromNothing, 0.0f);
		Check(fromNothing[0] == 0.0f && fromNothing[1] == 0.0f && fromNothing[2] == 0.0f && fromNothing[3] == 0.0f, "a dry cell sends nothing whatever was asked");
	}

	printf("a film\n");
	{
		double const speed = SlopeSpeed(10.0f, 1.0f, 60, 0.1f);

		Check(speed > 20.0 && speed < 60.0, "a 1 mm film on 1 in 100 runs at " + Num(speed) + " mm/s (the friction's 40): under a thousandth of a cell a step");
	}

	printf("A POOL LIES CALM (the flicker that was taken out with damp 0.9 must not come back)\n");
	{
		double const calm = PoolsMotion(1000.0f, 0.1f), plain = PoolsMotion(1000.0f, 0.0f), shallow = PoolsMotion(200.0f, 0.1f);

		Check(calm < 0.05, "a metre-deep pool under an uneven fall: a cell 14 m off moves " + Num(calm, 4) + " mm a step in the mean (under 0.05)");
		Check(shallow < 0.05, "the same pool 200 mm deep: " + Num(shallow, 4) + " mm a step");
		Check(plain > 10.0 * calm, "and WITHOUT the weight it moves " + Num(plain, 4) + ": over ten times that (so this row can fail: the weight is what keeps the pool calm)");
	}

	printf("a front down a tunnel\n");
	{
		double fed = 0.0, fedPlain = 0.0;
		double const weighted = TunnelSeconds(0.1f, &fed), plain = TunnelSeconds(0.0f, &fedPlain), mouth = 1.70 * pow(0.5, 1.5);

		Check(weighted > 0.0 && plain > 0.0 && weighted < 90.0, "a dry level tunnel 100 m long fed 500 mm: 100 mm stands at its end after " + Num(weighted) + " s (the pipes' step took 173)");
		Check(weighted <= plain * 1.1, "and the weight does not slow the front: without it " + Num(plain) + " s");
		// WHAT THE HOLD BY THE DROP COSTS, held so that it is known: before it the kept pool gave 0.89 m2/s, one and a half times what its mouth can pass, and
		// the front ran on the surplus (the tunnel's end after 42 s)
		Check(fabs(fed - mouth) < 0.1 * mouth, "the kept pool gives the tunnel what its mouth can pass: " + Num(fed, 3) + " m2/s for its weir's " + Num(mouth, 3) + " (within a tenth)");
	}

	printf("hard cases: every number stays a number, no cell goes under nothing, the water is kept\n");
	{
		struct Case
		{
			const char *name;
			std::function<void(Line *)> make;
			float rain;
			int steps;
		};

		Case const cases[4] = {
			{ "rain on a ledge that falls 3 m into a metre of pool, a minute", [](Line *l) { *l = MakeLine(30); for (size_t i = 10; i < 30; i++) { l->ground[i] = 3000.0f; l->depth[i] = 1000.0f; } }, 0.115f, 3600 },
			{ "a 5 mm film on a street, down a stair and along a platform, a minute", [](Line *l) { *l = MakeLine(30); for (size_t i = 0; i < 30; i++) { l->ground[i] = i < 8 ? 0.0f : (i < 15 ? 420.0f * (float)(i - 7) : 2940.0f); l->depth[i] = 5.0f; } }, 0.00023f, 3600 },
			{ "a floor of bumps to 400 mm under heavy rain until it drowns, two minutes", [](Line *l) { *l = MakeLine(40); uint32_t seed = 7; for (size_t i = 0; i < 40; i++) { seed = seed * 1103515245u + 12345u; l->ground[i] = (float)((seed >> 8) % 400u); } }, 0.115f, 7200 },
			{ "three metres of water let go on a flat floor between walls, two minutes", [](Line *l) { *l = MakeLine(30); for (size_t i = 0; i < 3; i++) { l->depth[i] = 3000.0f; } }, 0.0f, 7200 },
		};

		for (Case const &c : cases)
		{
			Line line;
			bool sound = true;

			c.make(&line);

			double put = Water(line);

			for (int s = 0; s < c.steps; s++)
			{
				Step(&line, n);

				for (float &d : line.depth)
				{
					d += c.rain;
					put += (double)c.rain;
				}

				sound = sound && Sound(line);
			}

			double const kept = Water(line);

			Check(sound && fabs(kept - put) <= put * 2.0e-4, std::string(c.name) + ": sound, and the water kept to " + Num(fabs(kept - put) / put * 1.0e6, 1) + " parts in a million");
		}
	}

	printf("no water, no cell, no number\n");
	{
		AvPxStepCell const wet = { 0.0f, 300.0f, true }, dry = { 0.0f, 0.0f, true }, none = { 0.0f, 300.0f, false };
		float const noNumber = nanf("");
		AvPxStepCell const broken = { 0.0f, noNumber, true }, under = { 0.0f, -50.0f, true };

		Check(AvPxStep_Pair(dry, dry, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, true, n) == 0.0f && AvPxStep_Pair(dry, dry, 7.0f, 7.0f, 7.0f, 0.0f, 0.0f, true, n) == 0.0f, "two dry cells pass nothing, whatever flow they are said to have had");
		Check(AvPxStep_Pair(wet, none, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, false, n) == 0.0f && AvPxStep_Pair(none, wet, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, false, n) == 0.0f, "a cell that is no cell takes none and gives none");

		float const fromBroken = AvPxStep_Pair(broken, wet, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, false, n), lastBroken = AvPxStep_Pair(wet, dry, noNumber, 0.0f, 0.0f, 0.0f, 0.0f, false, n), lineBroken = AvPxStep_Pair(wet, wet, 0.0f, noNumber, noNumber, 0.0f, 0.0f, true, n);

		Check(fromBroken == fromBroken && lastBroken == lastBroken && lineBroken == lineBroken, "a depth or a last flow that is no number never gives a flow that is none");
		Check(AvPxStep_Pair(under, under, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, false, n) == 0.0f, "a depth under nothing is nothing");
		Check(AvPxStep_Weir(0.0f, n) == 0.0f && AvPxStep_Weir(-5.0f, n) == 0.0f && AvPxStep_Weir(noNumber, n) == 0.0f && AvPxStep_Friction(noNumber, 100.0f, n) == 0.0f && AvPxStep_Friction(100.0f, noNumber, n) == 0.0f && AvPxStep_Friction(100.0f, -5.0f, n) == 0.0f,
			"a weir with no head, a head under nothing, or one that is no number, passes nothing; nor does friction's sum with no depth, no drop or no number");

		float const most = AvPxStep_Pair(wet, dry, 1.0e30f, 0.0f, 0.0f, 0.0f, 0.0f, false, n);

		Check(most == most && fabsf(most) <= 300.0f * 10000.0f / 60.0f / 1000.0f + 0.01f, "a last flow past any real one is held to the ceiling (10 m/s of the water standing at the pair)");
	}

	printf("a cell that is full refuses what is sent to it\n");
	{
		AvPxStepNumbers const n = Numbers(0.1f);
		// a pool 2 m deep beside a cell on the same ground that holds 1 m at most: empty, 4 mm under its most, and full
		AvPxStepCell const pool = { 0.0f, 2000.0f, true };
		AvPxStepCell empty = { 0.0f, 0.0f, true }, nearly = { 0.0f, 996.0f, true }, full = { 0.0f, 1000.0f, true }, over = { 0.0f, 1200.0f, true };

		empty.most = nearly.most = full.most = over.most = 1000.0f;

		float const free = AvPxStep_Pair(pool, AvPxStepCell{ 0.0f, 0.0f, true }, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, false, n);
		float const toEmpty = AvPxStep_Pair(pool, empty, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, false, n), toNearly = AvPxStep_Pair(pool, nearly, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, false, n);
		float const toFull = AvPxStep_Pair(pool, full, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, false, n), toOver = AvPxStep_Pair(pool, over, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, false, n);

		Check(free > 1.0f && toEmpty == free, "into a cell with room to spare the pair sends what it sent with no most said: " + Num(free, 3) + " mm a step");
		Check(fabsf(toNearly - 0.5f) < 0.0001f, "into a cell 4 mm under its most it sends an eighth of that room, 0.5 mm, however much stands behind it (" + Num(toNearly, 4) + ")");
		Check(toFull == 0.0f && toOver == 0.0f, "into a full cell, and into one over its most, it sends nothing: the sender keeps its water");
		Check(AvPxStep_Pair(nearly, pool, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, false, n) == -toNearly && AvPxStep_Pair(full, pool, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, false, n) == 0.0f,
		      "the other end of the pair works out the same number");

		// a fall: the upper cell 3 m over a pit that is full to its most
		AvPxStepCell const brink = { -3000.0f, 200.0f, true };
		AvPxStepCell pit = { 0.0f, 500.0f, true };

		pit.most = 500.0f;
		Check(AvPxStep_Pair(brink, pit, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, false, n) == 0.0f, "a fall into a pit that is full sends nothing down");
		pit.most = 2000.0f;
		Check(AvPxStep_Pair(brink, pit, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, false, n) > 1.0f, "and with room in the pit it falls");

		unsigned const bits = 0x7FC00000u;
		float none;

		memcpy(&none, &bits, sizeof(none));

		AvPxStepCell broken = { 0.0f, 0.0f, true };

		broken.most = none;
		Check(AvPxStep_Pair(pool, broken, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, false, n) == 0.0f && AvPxStep_Takes(broken) == 0.0f, "a most that is no number is no room: nothing is sent there");
		broken.most = -5.0f;
		Check(AvPxStep_Takes(broken) == 0.0f && AvPxStep_Takes(nearly) == 0.5f && AvPxStep_Takes(AvPxStepCell{ 0.0f, 50.0f, true }) > 1.0e28f,
		      "a most under nothing is no room; 4 mm of room takes 0.5 mm from one giver; a cell with no most said takes anything");
	}

	printf("a mover's top as ground: a sloped door across a doorway holds the flood below its crest\n");
	{
		AvPxStepNumbers const n = Numbers(0.1f);
		// A yard of 10 cells, a doorway of 4 under a sloped door's panel (its top 500, 1000, 1500 and 2000 mm over the floor), a room of 16; all on one floor.
		// The doorway's grounds are made by water_movers.h AvPxMovers_GroundNow from the level's and the panel's, as the card makes them each frame
		auto const Doorway = [&n](float yardDepth, bool shut, int steps, double *room, double *made, float *lowest)
		{
			Line line = MakeLine(30);
			for (size_t i = 0; i < 30; i++) { line.depth[i] = i < 10 ? yardDepth : 0.0f; }
			for (size_t i = 10; i < 14; i++)
			{
				float const level[4] = { 1.0f, 1.0f, 10000.0f, 0.0f };
				float now[4];
				AvPxMovers_GroundNow(level, shut ? -500.0f * (float)(i - 9) : 1.0e30f, 0.0f, now);
				line.ground[i] = now[3];
			}
			double const put = Water(line);
			for (int s = 0; s < steps; s++) { Step(&line, n); }
			*room = 0.0; *lowest = 1.0e9f;
			for (size_t i = 14; i < 30; i++) { *room += line.depth[i]; }
			for (size_t i = 0; i < 30; i++) { *lowest = line.depth[i] < *lowest ? line.depth[i] : *lowest; }
			*made = Water(line) - put;
		};
		double room, made, roomOver, madeOver, roomOpen, madeOpen;
		float lowest, lowestOver, lowestOpen;
		Doorway(1500.0f, true, 1200, &room, &made, &lowest);
		Doorway(2600.0f, true, 1200, &roomOver, &madeOver, &lowestOver);
		Doorway(1500.0f, false, 1200, &roomOpen, &madeOpen, &lowestOpen);
		Check(room == 0.0 && fabs(made) <= 10.0 * 1500.0 * 1.0e-5, "the door shut, a yard 1.5 m deep against a crest 2 m up: the room stays dry for 20 s (" + Num(room, 3) + " mm in it), nothing made or lost");
		Check(roomOver > 1000.0 && roomOpen > 1000.0, "and the row can fail: a yard 2.6 m deep pours over the crest (" + Num(roomOver, 0) + " mm in the room), and the door gone the water goes through (" + Num(roomOpen, 0) + ")");
		Check(fabs(madeOver) <= 10.0 * 2600.0 * 1.0e-5 && fabs(madeOpen) <= 10.0 * 1500.0 * 1.0e-5 && lowest >= 0.0f && lowestOver >= 0.0f && lowestOpen >= 0.0f,
			"over the crest and through the open door alike, nothing is made or lost, and no cell goes under nothing");

		// a ground that rises under standing water: the water is kept as a depth over it, so it rides up and runs off; nothing is made or lost
		Line pool = MakeLine(12);
		for (size_t i = 0; i < 12; i++) { pool.depth[i] = 400.0f; }
		double const before = Water(pool);
		float const level[4] = { 1.0f, 1.0f, 10000.0f, 0.0f };
		float now[4];
		AvPxMovers_GroundNow(level, -300.0f, 400.0f, now);
		pool.ground[5] = now[3];
		pool.ground[6] = now[3];
		double const raised = Water(pool);
		for (int s = 0; s < 600; s++) { Step(&pool, n); }
		Check(raised == before && fabs(Water(pool) - before) <= before * 1.0e-5 && pool.depth[5] < 400.0f && pool.depth[0] > 400.0f,
			"a ground raised 300 mm under 400 mm of standing water: the same water, riding up then running off to the cells beside (" + Num(pool.depth[5], 1) + " mm left on the raised cell, "
			+ Num(pool.depth[0], 1) + " at the far end)");
	}

	printf("a door that shuts while the water runs: the kept flow read over the width it was sent through, and a squirt through the gap\n");
	{
		AvPxStepNumbers const n = Numbers(0.1f);
		float const noNumber = std::numeric_limits<float>::quiet_NaN();

		Check(AvPxStep_Narrowed(0.5f, 1.0f) && AvPxStep_Narrowed(0.0f, 1.0f / 3.0f) && !AvPxStep_Narrowed(1.0f, 1.0f) && !AvPxStep_Narrowed(1.0f / 3.0f, 1.0f / 3.0f) && !AvPxStep_Narrowed(1.0f, 1.0f / 3.0f)
			&& AvPxStep_Narrowed(noNumber, 1.0f) && !AvPxStep_Narrowed(0.5f, noNumber),
			"a side is narrowed when its width this step is under its table's: half of a whole one is, a third of a third is not, nor a side wider than its table's (a width that is no number is none)");

		// the jet's speed: the root of 2 g times the drop. 2 m standing at a gap with a drop of 800 mm across it: 2000 x sqrt(2 x 9810 x 800) mm2 a second
		float const jet = 2000.0f * sqrtf(2.0f * kAvPxStepGravity * 800.0f);
		Check(AvPxStep_Squirt(2.0e7f, 2000.0f, 800.0f) == jet && AvPxStep_Squirt(-2.0e7f, 2000.0f, 800.0f) == -jet && AvPxStep_Squirt(1.0e6f, 2000.0f, 800.0f) == 1.0e6f,
			"the flow a mm of a narrowed gap is held to the water standing at it times the root of 2 g times its drop (" + Num(jet / 1.0e6, 3) + " m2/s at 2 m and 800 mm), either way; a slower flow is its own");
		Check(AvPxStep_Squirt(5.0e6f, 0.0f, 800.0f) == 0.0f && AvPxStep_Squirt(5.0e6f, 2000.0f, 0.0f) == 0.0f && AvPxStep_Squirt(5.0e6f, noNumber, 800.0f) == 0.0f && AvPxStep_Squirt(5.0e6f, 2000.0f, noNumber) == 0.0f
			&& AvPxStep_Squirt(noNumber, 2000.0f, 800.0f) == 0.0f, "no water at the gap, no drop across it, or a number that is none: nothing passes");

		// a full room beside a yard 1.2 m deep on the same ground, its last flow at the ceiling: through a narrowed side it squirts at the jet's speed, through an
		// open one the run keeps its own flow
		AvPxStepCell const room = { 0.0f, 2000.0f, true }, yard = { 0.0f, 1200.0f, true };
		float const lastFast = AvPxStep_ToSends(2.0e7f, n);
		float const squirts = AvPxStep_Pair(room, yard, lastFast, lastFast, lastFast, 2000.0f, 1200.0f, false, n, false, false, true);
		float const runs = AvPxStep_Pair(room, yard, lastFast, lastFast, lastFast, 2000.0f, 1200.0f, false, n, false, false, false);
		Check(fabsf(AvPxStep_ToFlow(squirts, n) - jet) <= jet * 1.0e-5f && runs > squirts * 1.5f && AvPxStep_Pair(yard, room, -lastFast, -lastFast, -lastFast, 1200.0f, 2000.0f, false, n, false, false, true) == -squirts,
			"a full room beside a yard: through a narrowed side the pair passes the jet (" + Num(AvPxStep_ToFlow(squirts, n) / 1.0e6, 3) + " m2/s), through an open one its own run (" + Num(AvPxStep_ToFlow(runs, n) / 1.0e6, 3)
			+ "); the other end works out the same with the other sign");

		// THE DOOR SHUTS ON A FULL ROOM: 10 cells of 2 m of water, the door between cell 9 and cell 10, 20 cells of yard 300 mm deep beyond it. The door opens wide
		// for 2 s, then shuts over 2 s (its width 1 down to nothing, a step at a time). Read each step: the speed a mm of the door's gap (its flow over the water
		// standing at it) against the jet's speed for the drop across it, and how much passes the door in the first and the last half second of the shutting
		auto const DoorShuts = [&n](bool rightWay, double *fastest, double *firstHalf, double *lastHalf, double *made, double *lowest)
		{
			Line line = MakeLine(30);
			for (size_t i = 0; i < 30; i++) { line.depth[i] = i < 10 ? 2000.0f : 300.0f; }
			line.tableWidth.assign(31, 1.0f);
			line.keptOverWidthNow = !rightWay;
			line.squirtOff = !rightWay;
			double const put = Water(line);
			int const open = 120, shut = 120;
			*fastest = 0.0; *firstHalf = 0.0; *lastHalf = 0.0; *lowest = 1.0e9;

			for (int s = 0; s < open + shut; s++)
			{
				line.width[10] = s < open ? 1.0f : 1.0f - (float)(s - open + 1) / (float)shut;

				// (the water standing at the door and the drop across it as the step finds them, before it moves any)
				AvPxStepCell const a = CellOf(line, 9), b = CellOf(line, 10);
				float const head = AvPxStep_Head(a, b), drop = fabsf(a.depth - b.depth);

				Step(&line, n);

				float const passed = line.flow[10];

				if (s >= open && line.width[10] > 0.05f && head > kAvPxStepLeast)
				{
					double const speed = fabs((double)AvPxStep_ToFlow(AvPxStep_PerOpenSide(passed, line.width[10]), n)) / (double)head;
					double const jetSpeed = sqrt(2.0 * (double)kAvPxStepGravity * (double)drop);
					*fastest = speed / (jetSpeed > 1.0 ? jetSpeed : 1.0) > *fastest ? speed / (jetSpeed > 1.0 ? jetSpeed : 1.0) : *fastest;
				}

				*firstHalf += (s >= open && s < open + 30) ? passed : 0.0;
				*lastHalf += (s >= open + shut - 30) ? passed : 0.0;

				for (size_t i = 0; i < 30; i++) { *lowest = line.depth[i] < *lowest ? line.depth[i] : *lowest; }
			}

			*made = Water(line) - put;
		};
		double fastest, firstHalf, lastHalf, made, lowest, wrongFastest, wrongFirst, wrongLast, wrongMade, wrongLowest;
		DoorShuts(true, &fastest, &firstHalf, &lastHalf, &made, &lowest);
		DoorShuts(false, &wrongFastest, &wrongFirst, &wrongLast, &wrongMade, &wrongLowest);
		printf("    (the door shutting: fastest %.3f of the jet's speed, first half second %.1f mm, last %.1f; read the old way: fastest %.3f, first %.1f, last %.1f)\n", fastest, firstHalf, lastHalf, wrongFastest, wrongFirst, wrongLast);
		Check(fastest <= 1.001 && lastHalf < firstHalf * 0.5 && lastHalf > 0.0, "a door shutting on a full room: the water through its gap never runs faster than the jet's speed for the drop across it ("
			+ Num(fastest, 3) + " of it at most), and thinner as it shuts: " + Num(lastHalf, 1) + " mm passed in the last half second against " + Num(firstHalf, 1) + " in the first");
		Check(fabs(made) <= 30.0 * 2000.0 * 1.0e-5 && lowest >= 0.0, "and never more water than was there: " + Num(made, 3) + " mm made or lost over the 30 cells, no cell under nothing (the least " + Num(lowest, 1) + " mm)");
		Check(wrongFastest > 1.5, "and the row can fail: read over this step's width and with no squirt, the gap's water runs at " + Num(wrongFastest, 2) + " times the jet's speed");
	}

	printf("%d checks, %d failed\n", checks, checksFailed);

	return checksFailed ? 1 : 0;
}
