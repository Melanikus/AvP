// A test for avpx/game/weather-water/water_step.h, THE WATER'S STEP: the two ends of a pair, and nothing made or lost.
// What must hold HERE (the step's physics has its own rows, tests/water_step_test.cpp): on the card each cell works out its pairs' flows ALONE, from what it and
// its partner sent last step. So the two ends of a pair must come to the same flow TO THE BIT, whichever end asks, for any water, ground and flows, or water is
// made or lost at every pair; a line of cells stepped that way (each cell alone, then "never more than it has") must keep its water; no depth may go under 0 and
// no number may stop being one, on an uneven street with a stair, a floor and a pit. Written 2026-12-23 for the AvP port. tests/build.ps1 compiles this, and the
// program gives back a non-zero result if any check failed. It runs none of the game.

#include <math.h>
#include <stdio.h>
#include <string.h>

#include <fstream>
#include <limits>
#include <sstream>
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

// One of the game's source files as text, found from this file's own place, with Windows line ends made plain. A file that can't be read is empty, and the checks on it fail
static std::string ReadSourceFile(char const *name)
{
	std::string const path = __FILE__;
	std::string::size_type const tests = path.rfind("tests");
	std::string plain;

	if (tests != std::string::npos)
	{
		std::ifstream file((path.substr(0, tests) + name).c_str(), std::ios::binary);
		std::stringstream all;
		all << file.rdbuf();

		for (char const letter : all.str())
		{
			if (letter != '\r')
			{
				plain += letter;
			}
		}
	}

	return plain;
}

static bool Has(std::string const &text, std::string const &part)
{
	return text.find(part) != std::string::npos;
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
		// WHAT THE CARD KEEPS OF EACH PAIR (AvPxStep_PairStands: the water standing at it, over 0 a wet pair, under 0 a fall): the weighting's three wet pairs
		// in line, the falls and the water standing are all read from it, as snowCardFlux.psh reads them
		AvPxStepCell const left2 = CellOf(*line, at - 2), right2 = CellOf(*line, at + 2);
		float const standsLeft2 = AvPxStep_PairStands(left2, left), standsLeft = AvPxStep_PairStands(left, me), standsRight = AvPxStep_PairStands(me, right), standsRight2 = AvPxStep_PairStands(right, right2);
		bool const lineRight = standsLeft > 0.0f && standsRight > 0.0f && standsRight2 > 0.0f;
		bool const lineLeft = standsRight > 0.0f && standsLeft > 0.0f && standsLeft2 > 0.0f;
		// toward +x: this pair is (i, i + 1); behind me the pair (i - 1, i); past my partner the pair (i + 1, i + 2)
		float const toRight = AvPxStep_Pair(me, right, PairFlow(*line, at), PairFlow(*line, at - 1), PairFlow(*line, at + 1), fabsf(standsLeft), fabsf(standsRight2), lineRight, n, standsLeft < 0.0f, standsRight2 < 0.0f);
		// toward -x: this pair is (i - 1, i) seen from its far end, so every flow changes sign: behind me the pair (i, i + 1), past my partner (i - 2, i - 1)
		float const toLeft = AvPxStep_Pair(me, left, -PairFlow(*line, at - 1), -PairFlow(*line, at), -PairFlow(*line, at - 2), fabsf(standsRight), fabsf(standsLeft2), lineLeft, n, standsRight < 0.0f, standsLeft2 < 0.0f);

		// the other end's answer for the pair toward +x, asked as the cell i + 1 would ask it: it must be this one with the other sign
		if (right.has)
		{
			bool const lineFromRight = standsRight2 > 0.0f && standsRight > 0.0f && standsLeft > 0.0f;
			float const fromRight = AvPxStep_Pair(right, me, -PairFlow(*line, at), -PairFlow(*line, at + 1), -PairFlow(*line, at - 1), fabsf(standsRight2), fabsf(standsLeft), lineFromRight, n, standsRight2 < 0.0f, standsLeft < 0.0f);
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
			bool const inLine = Chance() < 0.5f, beforeFalls = Chance() < 0.5f, afterFalls = Chance() < 0.5f;
			float const headBefore = Chance() < 0.2f ? 0.0f : (Chance() < 0.3f ? 0.5f * Chance() : 3000.0f * Chance()), headAfter = Chance() < 0.2f ? 0.0f : (Chance() < 0.3f ? 0.5f * Chance() : 3000.0f * Chance());
			float const one = AvPxStep_Pair(a, b, last, before, after, headBefore, headAfter, inLine, n, beforeFalls, afterFalls), other = AvPxStep_Pair(b, a, -last, -after, -before, headAfter, headBefore, inLine, n, afterFalls, beforeFalls);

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
		Check(AvPxStep_Pair(still, still, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, true, n) == 0.0f, "two cells level with each other and at rest pass nothing");

		// what the card keeps of a pair is one number for both ends; a wet pair is never a fall; its sign is the kind and its size the water standing
		long long standsApart = 0, both = 0, wrongSign = 0, wrongSize = 0;

		for (int k = 0; k < 100000; k++)
		{
			AvPxStepCell const a = { 4000.0f * Chance() - 2000.0f, Chance() < 0.3f ? 0.0f : 3000.0f * Chance(), Chance() < 0.95f };
			AvPxStepCell const b = { Chance() < 0.6f ? a.ground + 200.0f * Chance() - 100.0f : 4000.0f * Chance() - 2000.0f, Chance() < 0.3f ? 0.0f : 3000.0f * Chance(), Chance() < 0.95f };
			float const stands = AvPxStep_PairStands(a, b);

			standsApart += !SameBits(stands, AvPxStep_PairStands(b, a)) ? 1 : 0;
			both += (AvPxStep_WetPair(a, b) && AvPxStep_IsAFall(a, b)) ? 1 : 0;
			wrongSign += ((stands > 0.0f) != (AvPxStep_WetPair(a, b) && AvPxStep_Head(a, b) > 0.0f) || (stands < 0.0f) != (AvPxStep_IsAFall(a, b) && AvPxStep_Head(a, b) > 0.0f)) ? 1 : 0;
			wrongSize += (stands != 0.0f && fabsf(stands) != AvPxStep_Head(a, b)) ? 1 : 0;
		}

		Check(standsApart == 0 && both == 0 && wrongSign == 0 && wrongSize == 0, "what the card keeps of a pair is the same number from either end; over 0 for a wet pair and under 0 for a fall, never both; and its size is the water standing at the pair (100,000 pairs)");

		AvPxStepCell const high = { 0.0f, 200.0f, true }, lowFar = { 3000.0f, 0.0f, true };
		Check(AvPxStep_IsAFall(high, lowFar) && AvPxStep_IsAFall(lowFar, high) && !AvPxStep_IsAFall(still, still), "a fall is a fall from either end, and a level pool is none");
		Check(AvPxStep_Pair(high, lowFar, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, false, n) > 0.0f && AvPxStep_Pair(lowFar, high, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, false, n) < 0.0f, "over a fall the water goes down, whichever end asks");
	}

	printf("what is refused (Tao 3)\n");
	{
		float const none = std::numeric_limits<float>::quiet_NaN(), endless = std::numeric_limits<float>::infinity();
		AvPxStepCell const wet = { 0.0f, 300.0f, true }, dry = { 0.0f, 0.0f, true }, gone = { 0.0f, 300.0f, false };
		AvPxStepCell const noDepth = { 0.0f, none, true }, noGround = { none, 300.0f, true };

		Check(AvPxStep_Pair(wet, gone, 5.0f, 0.0f, 0.0f, 0.0f, 0.0f, false, n) == 0.0f && AvPxStep_Pair(gone, wet, 5.0f, 0.0f, 0.0f, 0.0f, 0.0f, false, n) == 0.0f, "a cell that is not there passes nothing and takes nothing");
		Check(AvPxStep_Pair(dry, dry, 5.0f, 5.0f, 5.0f, 0.0f, 0.0f, true, n) == 0.0f, "two dry cells pass nothing, whatever flow they are said to have had");

		float const withNone[5] = { AvPxStep_Pair(wet, noDepth, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, false, n), AvPxStep_Pair(wet, noGround, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, false, n), AvPxStep_Pair(wet, dry, none, none, none, 0.0f, 0.0f, true, n),
			AvPxStep_Pair(wet, dry, endless, -endless, endless, 0.0f, 0.0f, true, n), AvPxStep_Pair(noGround, noDepth, none, 0.0f, 0.0f, 0.0f, 0.0f, false, n) };
		bool numbers = true;

		for (float const v : withNone)
		{
			numbers = numbers && v == v && fabsf(v) < 1.0e9f;
		}

		Check(numbers, "a depth, a ground or a flow that is no number, or is endless, still gives a number");

		AvPxStepNumbers noCell = n, noStep = n;
		noCell.cellMm = 0.0f;
		noStep.stepSeconds = 0.0f;
		Check(AvPxStep_Pair(wet, dry, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, false, noCell) == 0.0f && AvPxStep_Pair(wet, dry, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, false, noStep) == 0.0f, "a cell or a step of no size passes nothing");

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

	printf("the card's shader holds the same numbers and sums (snowCardFlux.psh, read as text)\n");
	{
		std::string const flux = ReadSourceFile("avpx/shaders/hlsl/snowCardFlux.psh"), card = ReadSourceFile("avpx/renderer/shared/snow_card_draw.cpp");
		std::string const pairs = ReadSourceFile("avpx/shaders/hlsl/snowCardPairs.psh");

		Check(Has(flux, "static const float kStepGravity = 9810.0f;") && Has(flux, "static const float kStepCalmDrop = 30.0f;") && Has(flux, "static const float kStepLeast = 0.01f;")
			&& Has(flux, "static const float kStepPast = 0.5f;") && kAvPxStepGravity == 9810.0f && kAvPxStepCalmDrop == 30.0f && kAvPxStepLeast == 0.01f && kAvPxStepPast == 0.5f,
			"the shader's four numbers are the header's");
		Check(Has(flux, "float head = max(topMe, topPartner) - ledge;") && Has(flux, "float edgeFlow = head * sqrt(kStepGravity * head);")
			&& Has(flux, "float arrives = (down > 0.0f ? beforeIsAFall : afterIsAFall) ? came : 0.0f;")
			&& Has(flux, "float carried = min(max(edgeFlow, arrives), StepFrictionFlow(head, drop));") && Has(flux, "flow = down * carried;"),
			"a fall carries the edge's own flow or what comes down a fall to it, whichever is more, never more than friction lets through, and keeps none of its own");
		Check(Has(flux, "float calm = saturate(Weigh.y * stepSeconds * kStepCalmASecond);") && Has(flux, "static const float kStepCalmASecond = 60.0f;") && kAvPxStepCalmASecond == 60.0f
			&& Has(flux, "bool against = q * before < 0.0f && q * after < 0.0f;") && Has(flux, "float byDrop = against ? 1.0f : saturate(1.0f - drop / kStepCalmDrop);")
			&& Has(flux, "float weight = calm * saturate(1.0f - 2.0f * abs(q) / edgeFlow) * byDrop;") && Has(flux, "float jumpWeight = StepJumpWeight(q, before, after, headBefore, headAfter);")
			&& Has(flux, "float theta = inLine ? 1.0f - max(weight, jumpWeight) : 1.0f;") && Has(flux, "float old = theta * q + (1.0f - theta) * 0.5f * (before + after);")
			&& Has(flux, "float friction = 1.0f + (kStepGravity * 0.001f) * stepSeconds * Step.z * Step.z * (abs(q) * 1.0e-6f) / pow(abs(head * 0.001f), 7.0f / 3.0f);"),
			"a run keeps its flow: gravity by the depth, friction in the division, the weighting only where the water is slow for its depth; a pair's own drop excuses it unless it runs against both pairs in line");
		Check(Has(flux, "static const float kStepJumpFrom = 0.65f;") && Has(flux, "static const float kStepJumpTo = 1.05f;") && Has(flux, "static const float kStepJumpSlowed = 0.3f;")
			&& kAvPxStepJumpFrom == 0.65f && kAvPxStepJumpTo == 1.05f && kAvPxStepJumpSlowed == 0.3f && kAvPxStepJumpShare == 0.5f,
			"the shader's three jump numbers are the header's (the share, the fourth, is sent: no power in the shader)");
		Check(Has(flux, "float way = q > 0.0f ? 1.0f : -1.0f;") && Has(flux, "float standsIn = q > 0.0f ? headBefore : headAfter, standsOut = q > 0.0f ? headAfter : headBefore;")
			&& Has(flux, "float speedIn = standsIn > kStepLeast ? way * (q > 0.0f ? before : after) / max(standsIn, kStepLeast) : 0.0f;")
			&& Has(flux, "float speedOut = standsOut > kStepLeast ? way * (q > 0.0f ? after : before) / max(standsOut, kStepLeast) : 0.0f;")
			&& Has(flux, "float froudeIn = standsIn > kStepLeast ? speedIn / sqrt(kStepGravity * max(standsIn, kStepLeast)) : 0.0f;")
			&& Has(flux, "float slowed = speedIn > 0.0f ? (speedIn - speedOut) / max(speedIn, kStepLeast) : 0.0f;")
			&& Has(flux, "float jump = q != 0.0f ? saturate((froudeIn - kStepJumpFrom) / (kStepJumpTo - kStepJumpFrom)) * saturate(slowed / kStepJumpSlowed) : 0.0f;")
			&& Has(flux, "return saturate(Sound(Weigh.z)) * jump;") && Has(flux, "THIS FUNCTION IS NOT THE GUARD AGAINST A NUMBER THAT IS NONE"),
			"the jump's tell is the header's AvPxStep_JumpWeight line for line: every divisor held by the least, both ramps saturated, the share read from the constant the sender fills, and the function says it is not the guard against a none");
		Check(Has(card, "inputs.fluxSpeedCap, 0.0f, inputs.fluxCalm, AvPxStep_JumpShare(inputs.stepSeconds), inputs.stepUp };") && !Has(flux, "pow(1.0f - ") && !Has(flux, "kStepJumpShare"),
			"the sender fills the third number of c2 with the header's AvPxStep_JumpShare of the card's step, and the shader has no power for it");
		Check(Has(flux, "float speedHere = clamp(q / max(head, kStepLeast), -Step.w, Step.w);") && Has(flux, "float speedBefore = headBefore > kStepLeast ? clamp(before / max(headBefore, kStepLeast), -Step.w, Step.w) : 0.0f;")
			&& Has(flux, "float speedAfter = headAfter > kStepLeast ? clamp(after / max(headAfter, kStepLeast), -Step.w, Step.w) : 0.0f;") && Has(flux, "float speedFrom = q > 0.0f ? speedBefore : speedAfter;")
			&& Has(flux, "bool gathers = q != 0.0f && speedHere * speedFrom >= 0.0f && abs(speedHere) > abs(speedFrom);")
			&& Has(flux, "float carry = gathers ? (q > 0.0f ? 1.0f : -1.0f) * head * (speedHere * speedHere - speedFrom * speedFrom) * stepSeconds / (2.0f * cellMm) : 0.0f;")
			&& Has(flux, "flow = (old - carry - kStepGravity * head * stepSeconds * (topPartner - topMe) / cellMm) / friction;") && !Has(flux, "mostByItsDrop"),
			"where it gathers speed it loses the speed's height, each speed a flow over the water standing at its pair and held to the ceiling; the hold on a run's gain is gone");
		Check(Has(flux, "float down = topMe > topPartner ? 1.0f : (topMe < topPartner ? -1.0f : 0.0f);") && Has(flux, "float came = down > 0.0f ? max(before, 0.0f) : (down < 0.0f ? max(-after, 0.0f) : 0.0f);"),
			"two surfaces that are level say so to both ends, and nothing arrives then");
		Check(Has(flux, "abs(kindMe[kBack[k]]), isPartner ? abs(kindSide[k]) : 0.0f, inLine, kindMe[kBack[k]] < 0.0f, isPartner && kindSide[k] < 0.0f, widthMe[k] < levelMe[k]), 0.0f) : 0.0f;"), "whether the pair behind and the pair past the partner are falls, and the water standing at each, are read from the number the card keeps of them");
		Check(Has(flux, "sampler2D WidthsLevel : register(s7);") && Has(flux, "p.widthsLevel = saturate(float4(Sound(level.x), Sound(level.y), Sound(level.z), Sound(level.w)));")
			&& Has(flux, "float jet = h * sqrt(2.0f * kStepGravity * d);") && Has(flux, "return clamp(Sound(flow), -jet, jet);") && Has(flux, "flow = narrowed ? StepSquirt(flow, head, drop) : flow;")
			&& Has(flux, "float levelMe[4] = { me.widthsLevel.x, me.widthsLevel.y, me.widthsLevel.z, me.widthsLevel.w };"),
			"through a side narrower now than with no mover in the level the flow is held to the jet, the header's AvPxStep_Squirt and AvPxStep_Narrowed line for line");
		Check(Has(flux, "if (past < 1.0f && flow * down > carried)") && !Has(flux, "carried / (1.0f - past)") && Has(flux, "flow = clamp(flow, -head * Step.w, head * Step.w);"),
			"just past a fall the flow is held to what the fall itself carries, whole, and nowhere faster than the ceiling");
		Check(Has(pairs, "float flow = piped ? mine - theirs : 0.0f;") && Has(pairs, "static const int kBack[4] = { 1, 0, 3, 2 };") && Has(pairs, "told[k] = Sound(Which.x > 0.5f ? kind : flow);")
			&& Has(flux, "float before = -flowMe[kBack[k]];") && Has(flux, "float after = isPartner ? flowSide[k] : 0.0f;") && Has(flux, "static const int kBack[4] = { 1, 0, 3, 2 };"),
			"a pair's flow of the last step is what one end sent less what the other sent back, written for each cell's four sides by the pass before; the pair behind is the cell's own, the pair past the partner the partner's own");
		Check(Has(pairs, "bool wet = has && depth > 0.0f && otherDepth > 0.0f && me.a - depth < other.a && other.a - otherDepth < me.a;")
			&& Has(pairs, "bool fall = has && max(me.a - depth, other.a - otherDepth) > min(me.a, other.a);") && Has(pairs, "float head = max(bedMe + depth, bedOther + otherDepth) - max(bedMe, bedOther);")
			&& Has(pairs, "float kind = (has && head > 0.01f) ? (wet ? head : (fall ? -head : 0.0f)) : 0.0f;")
			&& Has(flux, "bool inLine = isPartner && kindMe[kBack[k]] > 0.0f && kindMe[k] > 0.0f && kindSide[k] > 0.0f;"),
			"what the card keeps of a pair is the header's (the water standing at it, over 0 a wet pair, under 0 a fall), and the weighting asks three wet pairs in line of those numbers");
		Check(Has(flux, "static const float kStepRoomShare = 0.125f;") && kAvPxStepRoomShare == 0.125f && Has(flux, "p.most = Sound(cells.b);") && Has(flux, "float room = cell.most - cell.depth;")
			&& Has(flux, "return (cell.most > 0.0f && room > 0.0f) ? room * kStepRoomShare : 0.0f;") && Has(flux, "float takenThere = StepTakes(partner), takenHere = StepTakes(me);")
			&& Has(flux, "return sends > 0.0f ? min(sends, takenThere) : (-sends < takenHere ? sends : -takenHere);"),
			"a full cell refuses: the pair's flow is held to a share of the room its taker has left, the header's line, with both numbers held before they are compared");
		Check(Has(flux, "float scale = inAll > me.depth ? me.depth / inAll : 1.0f;") && Has(flux, "return TheStep(floor(pixel));") && !Has(flux, "OldFlux") && !Has(flux, "Keeps"),
			"never more than the cell has; and it is the pass's ONE step: no other is left in the file, and the last step's flux is not read by it");
		Check(Has(card, "|| !Pass(d3d.snowCardFluxEffect, card.flux, { { 0, card.state }, { 1, card.cells }, { 2, card.widths }, { 3, card.next }, { 4, card.pairs }, { 5, card.kinds }, { 6, widthsSent }, { 7, widthsNoMover } }, 1, flow, 2))")
			&& Has(card, "card.fluxOn = inputs.flux && card.flux && card.pairs && card.kinds && card.next && card.widths;"),
			"the flux pass is given the pairs, the kinds and the ways' widths (every sheet's, in the one picture of each), and the flux is on only when all of them are there");
		Check(Has(flux, "return width > 0.0f ? kept / max(width, 0.01f) : 0.0f;") && Has(flux, "float flowMe[4] = { StepPerOpenSide(me.flows.x, me.widthsSent.x), StepPerOpenSide(me.flows.y, me.widthsSent.y), StepPerOpenSide(me.flows.z, me.widthsSent.z), StepPerOpenSide(me.flows.w, me.widthsSent.w) };")
			&& Has(flux, "float flowSide[4] = { StepPerOpenSide(side.flows.x, side.widthsSent.x), StepPerOpenSide(side.flows.y, side.widthsSent.y), StepPerOpenSide(side.flows.z, side.widthsSent.z), StepPerOpenSide(side.flows.w, side.widthsSent.w) };")
			&& Has(flux, "amount *= widthMe[k];") && Has(flux, "p.widths = saturate(float4(Sound(widths.x), Sound(widths.y), Sound(widths.z), Sound(widths.w)));")
			&& Has(flux, "sampler2D WidthsSent : register(s6);") && Has(flux, "p.widthsSent = saturate(float4(Sound(sent.x), Sound(sent.y), Sound(sent.z), Sound(sent.w)));"),
			"a way is as wide as its clear lines: every kept flow is read over the width its way had when the last step sent it (mine, and the partner's for the pair past it), what is sent goes through this step's, and a width is held from nothing to all");
		{
			std::string::size_type const helper = card.find("Pass(d3d.snowCardPairsEffect, card.pairs,"), kinds = card.find("Pass(d3d.snowCardPairsEffect, card.kinds,"), step = card.find("Pass(d3d.snowCardFluxEffect, card.flux, { { 0, card.state }, { 1, card.cells }, { 2, card.widths }, { 3, card.next }, { 4,");
			Check(helper != std::string::npos && kinds != std::string::npos && step != std::string::npos && helper < step && kinds < step,
				"and the pairs are written before the step that reads them: it writes its sends over the last step's, which the pairs' pass has read by then");
		}
	}

	printf("%d checks, %d failed\n", checksRun, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
