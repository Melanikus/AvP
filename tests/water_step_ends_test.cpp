// A test for avpx/game/weather-water/water_step.h, THE WATER'S STEP WITH A FLOW THAT KEEPS GOING: the two ends of a pair, and nothing made or lost.
// What must hold HERE (the step's physics has its own rows, tests/water_step_test.cpp): on the card each cell works out its pairs' flows ALONE, from what it and
// its partner sent last step. So the two ends of a pair must come to the same flow TO THE BIT, whichever end asks, for any water, ground and flows, or water is
// made or lost at every pair; a line of cells stepped that way (each cell alone, then "never more than it has") must keep its water; no depth may go under 0 and
// no number may stop being one, on an uneven street with a stair, a floor and a pit. Written 2026-12-23 for the AvP port. tests/build.ps1 compiles this, and the
// program gives back a non-zero result if any check failed. It runs none of the game.

#include <math.h>
#include <stdio.h>
#include <string.h>

#include <limits>
#include <string>
#include <vector>

#include "water_step.h"

static int checksRun = 0, checksFailed = 0;

static void Check(bool good, std::string const &what)
{
	checksRun++;
	printf("  %s  %s\n", good ? "ok" : "FAILED", what.c_str());

	if (!good)
	{
		checksFailed++;
	}
}

// the water's own numbers (card_material.h): cells of a metre, steps of a sixtieth, n 0.025, 10 m/s at most; the weighting's most a tenth
static AvPxStepNumbers Numbers()
{
	AvPxStepNumbers const n = { 1000.0f, 1.0f / 60.0f, 0.025f, 10000.0f, 0.1f };
	return n;
}

// a number from 0 to 1, the same every time (so a failing case can be found again)
static unsigned long long chance = 88172645463325252ULL;

static float Chance()
{
	chance ^= chance << 13;
	chance ^= chance >> 7;
	chance ^= chance << 17;
	return (float)((chance >> 11) & 0xFFFFFFULL) / (float)0x1000000;
}

static bool SameBits(float a, float b)
{
	return memcmp(&a, &b, sizeof(float)) == 0 || (a == 0.0f && b == 0.0f);   // (0 and -0 are the same flow)
}

// A LINE OF CELLS stepped as the card would: every cell works out what it sends toward -x and +x alone (AvPxStep_Pair, from its own side), scales them to what
// it has (AvPxStep_Scale), and then every cell takes what its neighbours sent it. sent[i][0]: toward -x, [1]: toward +x, mm of depth
struct Line
{
	std::vector<float> ground, depth;
	std::vector<float> sentBack, sentOn;   // what each cell sent toward -x and toward +x in the last step
};

static Line MakeLine(size_t cells)
{
	Line line;
	line.ground.assign(cells, 0.0f);
	line.depth.assign(cells, 0.0f);
	line.sentBack.assign(cells, 0.0f);
	line.sentOn.assign(cells, 0.0f);
	return line;
}

static AvPxStepCell CellOf(Line const &line, long long i)
{
	AvPxStepCell c = { 0.0f, 0.0f, false };

	if (i >= 0 && (size_t)i < line.ground.size())
	{
		c.ground = line.ground[(size_t)i];
		c.depth = line.depth[(size_t)i];
		c.has = true;
	}

	return c;
}

// the flow of the pair between cells i and i + 1 after the last step, + toward +x (0 off the line)
static float PairFlow(Line const &line, long long i)
{
	return (i >= 0 && (size_t)(i + 1) < line.ground.size()) ? line.sentOn[(size_t)i] - line.sentBack[(size_t)(i + 1)] : 0.0f;
}

// One step. *worstEnds: the largest difference found between the two ends' answers for one pair (must stay 0)
static void StepLine(Line *line, AvPxStepNumbers const &n, float *worstEnds)
{
	size_t const cells = line->ground.size();
	std::vector<float> back(cells, 0.0f), on(cells, 0.0f);

	for (size_t i = 0; i < cells; i++)
	{
		long long const at = (long long)i;
		AvPxStepCell const me = CellOf(*line, at), left = CellOf(*line, at - 1), right = CellOf(*line, at + 1);
		bool const lineRight = AvPxStep_WetPair(left, me) && AvPxStep_WetPair(me, right) && AvPxStep_WetPair(right, CellOf(*line, at + 2));
		bool const lineLeft = AvPxStep_WetPair(right, me) && AvPxStep_WetPair(me, left) && AvPxStep_WetPair(left, CellOf(*line, at - 2));
		// toward +x: this pair is (i, i + 1); behind me the pair (i - 1, i); past my partner the pair (i + 1, i + 2)
		float const toRight = AvPxStep_Pair(me, right, PairFlow(*line, at), PairFlow(*line, at - 1), PairFlow(*line, at + 1), lineRight, n);
		// toward -x: this pair is (i - 1, i) seen from its far end, so every flow changes sign: behind me the pair (i, i + 1), past my partner (i - 2, i - 1)
		float const toLeft = AvPxStep_Pair(me, left, -PairFlow(*line, at - 1), -PairFlow(*line, at), -PairFlow(*line, at - 2), lineLeft, n);

		// the other end's answer for the pair toward +x, asked as the cell i + 1 would ask it: it must be this one with the other sign
		if (right.has)
		{
			bool const lineFromRight = AvPxStep_WetPair(CellOf(*line, at + 2), right) && AvPxStep_WetPair(right, me) && AvPxStep_WetPair(me, left);
			float const fromRight = AvPxStep_Pair(right, me, -PairFlow(*line, at), -PairFlow(*line, at + 1), -PairFlow(*line, at - 1), lineFromRight, n);
			float const apart = SameBits(fromRight, -toRight) ? 0.0f : (fabsf(fromRight + toRight) > 0.0f ? fabsf(fromRight + toRight) : 1.0e-30f);

			*worstEnds = apart > *worstEnds ? apart : *worstEnds;
		}

		float sends[4] = { toLeft > 0.0f ? toLeft : 0.0f, toRight > 0.0f ? toRight : 0.0f, 0.0f, 0.0f };

		AvPxStep_Scale(sends, line->depth[i]);
		back[i] = sends[0];
		on[i] = sends[1];
	}

	for (size_t i = 0; i < cells; i++)
	{
		float const gets = (i > 0 ? on[i - 1] : 0.0f) + (i + 1 < cells ? back[i + 1] : 0.0f);

		line->depth[i] = line->depth[i] + gets - (back[i] + on[i]);
	}

	line->sentBack = back;
	line->sentOn = on;
}

static double Water(Line const &line)
{
	double all = 0.0;

	for (float const d : line.depth)
	{
		all += (double)d;
	}

	return all;
}

int main()
{
	AvPxStepNumbers const n = Numbers();

	printf("the two ends of a pair work out one flow\n");
	{
		// any two cells, any flows: a run, a fall either way, a dry end, a film, a deep pool, the weighting on and off
		long long different = 0, tried = 0;
		float worst = 0.0f;

		for (int k = 0; k < 200000; k++)
		{
			float const kind = Chance();
			AvPxStepCell const a = { 4000.0f * Chance() - 2000.0f, kind < 0.2f ? 0.0f : (kind < 0.5f ? 20.0f * Chance() : 3000.0f * Chance()), true };
			AvPxStepCell const b = { kind < 0.6f ? a.ground + 100.0f * Chance() - 50.0f : 4000.0f * Chance() - 2000.0f, Chance() < 0.2f ? 0.0f : (Chance() < 0.5f ? 20.0f * Chance() : 3000.0f * Chance()), true };
			float const last = 80.0f * Chance() - 40.0f, before = 80.0f * Chance() - 40.0f, after = 80.0f * Chance() - 40.0f;
			bool const inLine = Chance() < 0.5f;
			float const one = AvPxStep_Pair(a, b, last, before, after, inLine, n), other = AvPxStep_Pair(b, a, -last, -after, -before, inLine, n);

			tried++;

			if (!SameBits(one, -other))
			{
				different++;
				worst = fabsf(one + other) > worst ? fabsf(one + other) : worst;
			}
		}

		printf("  (%lld pairs tried, %lld different, the worst by %g mm a step)\n", tried, different, (double)worst);
		Check(different == 0, "for 200,000 pairs of every kind, the end that asks changes only the sign of the answer, to the bit");

		AvPxStepCell const still = { 0.0f, 500.0f, true };
		Check(AvPxStep_Pair(still, still, 0.0f, 0.0f, 0.0f, true, n) == 0.0f, "two cells level with each other and at rest pass nothing");

		AvPxStepCell const high = { 0.0f, 200.0f, true }, lowFar = { 3000.0f, 0.0f, true };
		Check(AvPxStep_IsAFall(high, lowFar) && AvPxStep_IsAFall(lowFar, high) && !AvPxStep_IsAFall(still, still), "a fall is a fall from either end, and a level pool is none");
		Check(AvPxStep_Pair(high, lowFar, 0.0f, 0.0f, 0.0f, false, n) > 0.0f && AvPxStep_Pair(lowFar, high, 0.0f, 0.0f, 0.0f, false, n) < 0.0f, "over a fall the water goes down, whichever end asks");
	}

	printf("what is refused (Tao 3)\n");
	{
		float const none = std::numeric_limits<float>::quiet_NaN(), endless = std::numeric_limits<float>::infinity();
		AvPxStepCell const wet = { 0.0f, 300.0f, true }, dry = { 0.0f, 0.0f, true }, gone = { 0.0f, 300.0f, false };
		AvPxStepCell const noDepth = { 0.0f, none, true }, noGround = { none, 300.0f, true };

		Check(AvPxStep_Pair(wet, gone, 5.0f, 0.0f, 0.0f, false, n) == 0.0f && AvPxStep_Pair(gone, wet, 5.0f, 0.0f, 0.0f, false, n) == 0.0f, "a cell that is not there passes nothing and takes nothing");
		Check(AvPxStep_Pair(dry, dry, 5.0f, 5.0f, 5.0f, true, n) == 0.0f, "two dry cells pass nothing, whatever flow they are said to have had");

		float const withNone[5] = { AvPxStep_Pair(wet, noDepth, 1.0f, 0.0f, 0.0f, false, n), AvPxStep_Pair(wet, noGround, 1.0f, 0.0f, 0.0f, false, n), AvPxStep_Pair(wet, dry, none, none, none, true, n),
			AvPxStep_Pair(wet, dry, endless, -endless, endless, true, n), AvPxStep_Pair(noGround, noDepth, none, 0.0f, 0.0f, false, n) };
		bool numbers = true;

		for (float const v : withNone)
		{
			numbers = numbers && v == v && fabsf(v) < 1.0e9f;
		}

		Check(numbers, "a depth, a ground or a flow that is no number, or is endless, still gives a number");

		AvPxStepNumbers noCell = n, noStep = n;
		noCell.cellMm = 0.0f;
		noStep.stepSeconds = 0.0f;
		Check(AvPxStep_Pair(wet, dry, 0.0f, 0.0f, 0.0f, false, noCell) == 0.0f && AvPxStep_Pair(wet, dry, 0.0f, 0.0f, 0.0f, false, noStep) == 0.0f, "a cell or a step of no size passes nothing");

		float sends[4] = { 100.0f, 200.0f, none, -50.0f };
		AvPxStep_Scale(sends, 150.0f);
		Check(sends[2] == 0.0f && sends[3] == 0.0f && fabsf(sends[0] + sends[1] - 150.0f) < 0.001f && fabsf(sends[1] - 2.0f * sends[0]) < 0.001f, "four sends are held to what the cell has, in their own shares; one that is no number or under 0 is none");

		float fromNothing[4] = { 5.0f, 5.0f, 5.0f, 5.0f };
		AvPxStep_Scale(fromNothing, 0.0f);
		Check(fromNothing[0] == 0.0f && fromNothing[1] == 0.0f && fromNothing[2] == 0.0f && fromNothing[3] == 0.0f, "a dry cell sends nothing");
	}

	printf("a line of cells stepped as the card steps it: each cell alone\n");
	{
		// an uneven street 3 m up, a stair of seven cells down, a floor, a pit 1.5 m deep, a floor; 300 mm on the street let go
		Line line = MakeLine(60);

		for (size_t i = 0; i < 60; i++)
		{
			float const base = i < 20 ? -3000.0f : (i < 27 ? -3000.0f + 420.0f * (float)(i - 19) : (i < 40 ? 0.0f : (i < 45 ? 1500.0f : 0.0f)));   // y grows down

			line.ground[i] = base - 50.0f * Chance();
			line.depth[i] = i < 20 ? 300.0f : 0.0f;
		}

		double const before = Water(line);
		float worstEnds = 0.0f, least = 0.0f;
		bool numbers = true;

		for (int step = 0; step < 7200; step++)   // two minutes
		{
			StepLine(&line, n, &worstEnds);

			for (float const d : line.depth)
			{
				numbers = numbers && d == d;
				least = d < least ? d : least;
			}
		}

		double const after = Water(line);

		printf("  (the water %.3f mm x cells before, %.3f after; the least depth %g mm; the pit holds %.1f mm in its middle)\n", before, after, (double)least, (double)line.depth[42]);
		Check(worstEnds == 0.0f, "through 7,200 steps every pair's two ends came to the same flow, to the bit");
		Check(numbers && least > -0.01f, "no depth went under 0 by more than a rounding and none stopped being a number");
		Check(fabs(after - before) < before * 1.0e-4, "the water is all still there (to a part in ten thousand: 32-bit sums over two minutes)");
		Check(line.depth[42] > 500.0f && line.depth[5] < 100.0f, "and it went where it should: off the street, down the stair, into the pit");
	}

	printf("%d checks, %d failed\n", checksRun, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
