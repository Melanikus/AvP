// The gas that turns round a black hole (avpx/game/weather-water/hole_gas.h, avpx/shaders/hlsl/holeGas.fxh): the picture is the same every time and holds what the
// shader expects, its rings go round whole numbers of times by Kepler's law so nothing jumps when the turn comes round, the shader's
// numbers and lines are this test's, the near half and the far half go opposite ways, and no large part of the hole ever brightens
// and dims together, at any speed. Written 2026-12-06 for the AvP port.

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#include <algorithm>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "hole_gas.h"

static int checksDone = 0;
static int checksFailed = 0;

static void Check(bool good, const char *what, const char *firstWrong = "")
{
	bool const sayWhich = !good && firstWrong && *firstWrong;

	checksDone++;
	printf("  %s  %s%s%s\n", good ? "ok" : "FAILED", what, sayWhich ? ": first wrong " : "", sayWhich ? firstWrong : "");

	if (!good)
	{
		checksFailed++;
	}
}

struct FirstWrong
{
	bool any = false;
	char said[200] = "";

	void Note(bool good, const char *firstName, double first, const char *secondName, double second)
	{
		if (!good && !any)
		{
			any = true;
			snprintf(said, sizeof(said), "%s %g, %s %g", firstName, first, secondName, second);
		}
	}
};

// The picture, made once for every test below
static std::vector<uint32_t> const &Picture()
{
	static std::vector<uint32_t> made;

	if (made.empty())
	{
		HoleGas::Make(made);
	}

	return made;
}

static int Red(int x, int y)
{
	return (int)((Picture()[(size_t)y * HoleGas::kAround + x] >> 16) & 255U);
}

static int Green(int x, int y)
{
	return (int)((Picture()[(size_t)y * HoleGas::kAround + x] >> 8) & 255U);
}

// THE SAME EVERY TIME. Four texels and a sum over the whole picture's bytes (FNV-1a, blue, green, red, alpha, row by row from the
// inside), as worked out apart from this code (the same picture made again in JavaScript, 2026-12-06), so a change to any step of the
// making shows here; and the picture made twice is the same twice.
static void TestTheSameEveryTime()
{
	std::vector<uint32_t> const &picture = Picture();
	uint32_t sum = 0x811c9dc5U;

	for (uint32_t texel : picture)
	{
		for (int shift = 0; shift < 32; shift += 8)
		{
			sum ^= (texel >> shift) & 255U;
			sum *= 0x01000193U;
		}
	}

	Check(picture.size() == (size_t)HoleGas::kAround * HoleGas::kAcross, "the picture is kAround x kAcross texels");
	Check(picture[0] == 0xFF4F0000U && picture[3 * HoleGas::kAround + 100] == 0xFF8C2700U && picture[44 * HoleGas::kAround + 255] == 0xFF9A0C00U &&
		picture[95 * HoleGas::kAround + 37] == 0xFF610000U, "four texels are the ones worked out apart from this code");
	Check(sum == 0x808226F8U, "the whole picture's bytes add up as they were worked out apart from this code");

	std::vector<uint32_t> again;

	HoleGas::Make(again);
	Check(again == picture, "the picture made twice is the same twice");
}

// WHAT IT HOLDS. Alpha 1 and blue 0 everywhere. The streaks reach well either side of 128, and every row's mean is 128 (so a row going
// round adds no light of its own). Every ring has knots. Where two rings meet, the two rows each side are bare (red 128, green 0), so a
// ring sliding past its neighbour shows no edge; the picture's own inside and outside rows are not bare.
static void TestWhatItHolds()
{
	bool alphaAndBlue = true;
	int redLeast = 255;
	int redMost = 0;
	FirstWrong rowMeans;
	FirstWrong bare;
	int knotsInRing[HoleGas::kRings] = {};

	for (int y = 0; y < HoleGas::kAcross; y++)
	{
		double redSum = 0.0;
		bool const meeting = (y % HoleGas::kRowsARing == 0 && y > 0) || (y % HoleGas::kRowsARing == HoleGas::kRowsARing - 1 && y < HoleGas::kAcross - 1);

		for (int x = 0; x < HoleGas::kAround; x++)
		{
			uint32_t const texel = Picture()[(size_t)y * HoleGas::kAround + x];

			alphaAndBlue = alphaAndBlue && (texel >> 24) == 255U && (texel & 255U) == 0U;
			redLeast = (Red(x, y) < redLeast) ? Red(x, y) : redLeast;
			redMost = (Red(x, y) > redMost) ? Red(x, y) : redMost;
			redSum += Red(x, y);
			knotsInRing[HoleGas::RingOfRow(y)] += (Green(x, y) > 128) ? 1 : 0;

			if (meeting)
			{
				bare.Note(Red(x, y) == 128 && Green(x, y) == 0, "row", y, "texel", x);
			}
		}

		rowMeans.Note(fabs(redSum / HoleGas::kAround - 128.0) < 0.5, "row", y, "mean", redSum / HoleGas::kAround);
	}

	bool edgesKept = false;
	FirstWrong knotted;

	for (int x = 0; x < HoleGas::kAround; x++)
	{
		edgesKept = edgesKept || Red(x, 0) != 128 || Red(x, HoleGas::kAcross - 1) != 128;
	}

	for (int ring = 0; ring < HoleGas::kRings; ring++)
	{
		knotted.Note(knotsInRing[ring] > 0, "ring", ring, "bright texels", knotsInRing[ring]);
	}

	Check(alphaAndBlue, "alpha is 255 and blue 0 at every texel");
	Check(redLeast <= 40 && redMost >= 215, "the streaks reach well either side of 128 (at least 88 each way)");
	Check(!rowMeans.any, "every row's streaks have a mean of 128, within a half", rowMeans.said);
	Check(!knotted.any, "every ring has bright knots", knotted.said);
	Check(!bare.any, "the two rows each side of where two rings meet are bare: red 128 and green 0", bare.said);
	Check(edgesKept, "the picture's own inside and outside rows keep their streaks");
}

// THE SHADER'S NUMBERS: holeGas.fxh's own and those it takes from holeLook.fxh (the hole's own look, lightHole.psh's and the level
// editor's Sky Map's; moved there out of lightHole.psh on 2026-12-08), read from their lines there, so the test works with the shader as
// it is drawn.
struct GasNumbers
{
	double rings = 12.0;
	double ringsUnder = 11.999;
	double across = 0.2326;
	double outerAt = 5.4201;
	double outerTurns = 3.0;
	double streak = 0.85;
	double knot = 1.2;
};

struct HoleNumbers
{
	double holeFlat = 0.17;
	double gasFrom = 1.3;
	double gasTo = 5.6;
	double gasBright = 2.6;
	double lightBent = 1.15;
};

static GasNumbers const kGas = {};
static HoleNumbers const kHole = {};

// How many times a ring goes round while the gas turns once, as holeGas.fxh works it out, before it is rounded: Kepler's law from the
// ring's middle, in shadow radii
static double TurnsUnrounded(int ring)
{
	double const middle = kHole.gasFrom + (ring + 0.5) / (kGas.rings * kGas.across);

	return kGas.outerTurns * pow(middle / kGas.outerAt, -1.5);
}

static int Turns(int ring)
{
	return (int)floor(TurnsUnrounded(ring) + 0.5);
}

// The ring holeGas.fxh works out from a place out across the picture
static int ShaderRing(double across)
{
	return (int)floor(across * kGas.ringsUnder);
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

	// A Windows checkout ends each line with \r\n and a Linux one with \n: the \r is dropped, so a line this test copies is the same
	// text on both
	std::string text = all.str();
	text.erase(std::remove(text.begin(), text.end(), '\r'), text.end());
	return text;
}

// The number after "static const float <name>" and its "=", or NAN if the line isn't there
static double ShaderNumber(std::string const &text, char const *name)
{
	std::string const opening = std::string("static const float ") + name + " ";
	std::string::size_type const at = text.find(opening);

	if (at == std::string::npos)
	{
		return NAN;
	}

	std::string::size_type const equals = text.find('=', at + opening.size());

	return (equals == std::string::npos) ? NAN : strtod(text.c_str() + equals + 1, NULL);
}

struct Named
{
	char const *name;
	double value;
};

// Each number is on its line in the text and is the same; the first that isn't is said by its place in the list, from 0
static void CheckNumbers(std::string const &text, Named const *numbers, int count, char const *what)
{
	FirstWrong same;

	for (int i = 0; i < count; i++)
	{
		double const there = ShaderNumber(text, numbers[i].name);

		same.Note(fabs(there - numbers[i].value) < 1e-6, "number", i, "in the shader", there);
	}

	Check(!same.any, what, same.said);
}

// Each line is in the text exactly as this test copies it; the first that isn't is said by its place in the list, from 0
static void CheckLines(std::string const &text, char const *const *lines, int count, char const *what)
{
	FirstWrong copied;

	for (int i = 0; i < count; i++)
	{
		copied.Note(text.find(lines[i]) != std::string::npos, "line", i, "of", count);
	}

	Check(!copied.any, what, copied.said);
}

static void TestTheShaderAsDrawn()
{
	std::string const gas = ReadSourceFile("avpx/shaders/hlsl/holeGas.fxh");
	std::string const hole = ReadSourceFile("avpx/shaders/hlsl/holeLook.fxh");
	Named const gasNumbers[] = { { "kGasRings", (double)HoleGas::kRings }, { "kGasRings", kGas.rings }, { "kGasRingsUnder", kGas.ringsUnder },
		{ "kGasAcross", kGas.across }, { "kGasOuterAt", kGas.outerAt }, { "kGasOuterTurns", kGas.outerTurns }, { "kGasStreak", kGas.streak },
		{ "kGasKnot", kGas.knot } };
	Named const holeNumbers[] = { { "kHoleFlat", kHole.holeFlat }, { "kGasFrom", kHole.gasFrom }, { "kGasTo", kHole.gasTo },
		{ "kGasBright", kHole.gasBright }, { "kLightBent", kHole.lightBent } };
	// holeGas.fxh's working lines, which GasAt below copies
	char const *const gasLines[] = {
		"float  around = atan2(bent.y / kHoleFlat, bent.x) * 0.15915494f;",
		"float  across = saturate((onDisc - kGasFrom) * kGasAcross);",
		"float  ring   = floor(across * kGasRingsUnder);",
		"float  turns  = floor(kGasOuterTurns * pow((kGasFrom + (ring + 0.5f) / (kGasRings * kGasAcross)) / kGasOuterAt, -1.5f) + 0.5f);",
		"float4 gas    = tex2Dlod(HoleGas, float4(around - turned * turns, across, 0.0f, 0.0f));",
		"return dot(gas, float4(2.0f * kGasStreak, kGasKnot, 0.0f, 1.0f - kGasStreak * (256.0f / 255.0f)));" };
	// holeLook.fxh's lines that ShapeAt below copies, to weigh each place on the hole by its light as the shader draws it
	char const *const holeLines[] = {
		"float  holeR  = max(length(onHole), 0.001f);",
		"float  farSide = saturate(0.5f + 2.0f * onHole.y / holeR);",
		"float  inShadow = (1.0f - smoothstep(0.97f, 1.03f, holeR)) * step(0.0f, toward);",
		"float2 bent   = onHole * (1.0f - kLightBent * farSide * (1.0f - inShadow) / (holeR * holeR));",
		"float  onDisc = length(float2(bent.x, bent.y / kHoleFlat));",
		"float  gas    = smoothstep(kGasFrom - 0.3f, kGasFrom, onDisc) * exp(-(onDisc - kGasFrom) / 1.5f) * (1.0f - smoothstep(kGasTo - 1.0f, kGasTo, onDisc));",
		"gas *= 1.0f - inShadow * step(0.0f, onHole.y);",
		"float  offRim = (holeR - 1.04f) / 0.03f;",
		"float  offUnder = (holeR - 1.2f) / 0.07f;",
		"float  beam   = 1.0f - 0.5f * clamp(bent.x / max(onDisc, 0.001f), -1.0f, 1.0f);",
		"exp(-offRim * offRim) + 0.6f * (1.0f - farSide) * exp(-offUnder * offUnder) * (1.0f - gas) + kGasBright * gas * beam",
		"static const float3 kGasHot  = float3(1.0f, 0.706f, 0.420f);",
		"static const float3 kGasCool = float3(1.0f, 0.427f, 0.000f);",
		"lerp(kGasHot, kGasCool, saturate((onDisc - kGasFrom) / 3.0f))" };

	Check(!gas.empty() && !hole.empty(), "avpx/shaders/hlsl/holeGas.fxh and avpx/shaders/hlsl/holeLook.fxh are read");
	CheckNumbers(gas, gasNumbers, (int)(sizeof(gasNumbers) / sizeof(gasNumbers[0])),
		"holeGas.fxh's numbers are this test's, and its rings are hole_gas.h's kRings (numbers counted from 0 as listed here)");
	CheckNumbers(hole, holeNumbers, (int)(sizeof(holeNumbers) / sizeof(holeNumbers[0])), "the numbers it takes from holeLook.fxh are this test's");
	CheckLines(gas, gasLines, (int)(sizeof(gasLines) / sizeof(gasLines[0])), "holeGas.fxh's six working lines are the ones this test copies (lines from 0)");
	CheckLines(hole, holeLines, (int)(sizeof(holeLines) / sizeof(holeLines[0])),
		"holeLook.fxh's shape is the one this test weighs the hole by (lines from 0; a new shape needs this test's ShapeAt and its measure again)");
	Check(fabs(kGas.ringsUnder - (kGas.rings - 0.001)) < 1e-9 && fabs(kGas.outerAt - (kHole.gasFrom + (kGas.rings - 0.5) / kGas.rings / kGas.across)) < 1e-3,
		"kGasRingsUnder is a hair under kGasRings, and kGasOuterAt is the outside ring's middle");
	Check(fabs(kHole.gasFrom + 1.0 / kGas.across - kHole.gasTo) < 0.01,
		"the picture reaches out to kGasTo, so its streaks run to the gas's outside edge (short of it, its last row would be stretched outward)");
}

// THE RINGS. Each goes round a whole number of times while the gas turns once, at least once, never more than the ring inside it, and
// the inside one over four times as often as the outside one; each unrounded number is at least a hundredth from a half, so the card's
// own power sum rounds it the same as this test does. The ring the shader works out at each row's middle is that row's ring, from
// the inside edge (0) to the outside edge (1).
static void TestTheRings()
{
	FirstWrong turns;

	for (int ring = 0; ring < HoleGas::kRings; ring++)
	{
		double const unrounded = TurnsUnrounded(ring);
		double const fromHalf = fabs(unrounded - floor(unrounded) - 0.5);

		turns.Note(Turns(ring) >= 1 && (ring == 0 || Turns(ring) <= Turns(ring - 1)) && fromHalf >= 0.01, "ring", ring, "turns unrounded", unrounded);
	}

	FirstWrong shader;

	for (int row = 0; row < HoleGas::kAcross; row++)
	{
		double const middle = (row + 0.5) / HoleGas::kAcross;

		shader.Note(ShaderRing(middle) == HoleGas::RingOfRow(row), "row", row, "the shader's ring", ShaderRing(middle));
	}

	char said[120];

	snprintf(said, sizeof(said), "inside %d, outside %d", Turns(0), Turns(HoleGas::kRings - 1));
	Check(!turns.any, "every ring goes round a whole number of times a turn, at least once, none faster than the ring inside it", turns.said);
	Check(Turns(0) > 4 * Turns(HoleGas::kRings - 1), "the inside ring races: over four times as often as the outside one", said);
	Check(!shader.any, "the shader's ring at every row's middle is that row's", shader.said);
	Check(ShaderRing(0.0) == 0 && ShaderRing(1.0) == HoleGas::kRings - 1, "the inside edge is the inside ring and the outside edge the outside one");
}

static double Saturate(double v)
{
	return v < 0.0 ? 0.0 : (v > 1.0 ? 1.0 : v);
}

static double SmoothStep(double from, double to, double v)
{
	double const t = Saturate((v - from) / (to - from));

	return t * t * (3.0 - 2.0 * t);
}

// A place on the hole as holeLook.fxh draws it (the lines held above): where its look meets the disc, how much light stays as it is
// there (the rim and the arch under) and how much is the gas's, all in the brightness of the disc's colour there
struct Shape
{
	double acrossDisc;
	double deepDisc;
	double onDisc;
	double still;
	double gasLight;
	double beam;
};

static Shape ShapeAt(double x, double y)
{
	Shape shape;
	double const holeR = fmax(sqrt(x * x + y * y), 0.001);
	double const farSide = Saturate(0.5 + 2.0 * y / holeR);
	double const inShadow = 1.0 - SmoothStep(0.97, 1.03, holeR);   // the shader's, for a look toward the hole
	double const bending = 1.0 - kHole.lightBent * farSide * (1.0 - inShadow) / (holeR * holeR);
	double gas;

	shape.acrossDisc = x * bending;
	shape.deepDisc = y * bending / kHole.holeFlat;
	shape.onDisc = sqrt(shape.acrossDisc * shape.acrossDisc + shape.deepDisc * shape.deepDisc);
	gas = SmoothStep(kHole.gasFrom - 0.3, kHole.gasFrom, shape.onDisc) * exp(-(shape.onDisc - kHole.gasFrom) / 1.5) * (1.0 - SmoothStep(kHole.gasTo - 1.0, kHole.gasTo, shape.onDisc));
	gas *= 1.0 - inShadow * (y >= 0.0 ? 1.0 : 0.0);

	double const offRim = (holeR - 1.04) / 0.03;
	double const offUnder = (holeR - 1.2) / 0.07;
	double const sideways = shape.acrossDisc / fmax(shape.onDisc, 0.001);
	double const hotness = Saturate((shape.onDisc - kHole.gasFrom) / 3.0);
	// the brightness of the colour between kGasHot and kGasCool (0.2126 red, 0.7152 green and 0.0722 blue, as screens weigh them)
	double const colour = (0.2126 + 0.7152 * 0.706 + 0.0722 * 0.420) * (1.0 - hotness) + (0.2126 + 0.7152 * 0.427 + 0.0722 * 0.000) * hotness;

	shape.beam = 1.0 - 0.5 * (sideways < -1.0 ? -1.0 : (sideways > 1.0 ? 1.0 : sideways));
	shape.still = colour * (exp(-offRim * offRim) + 0.6 * (1.0 - farSide) * exp(-offUnder * offUnder) * (1.0 - gas));
	shape.gasLight = colour * kHole.gasBright * gas * shape.beam;
	return shape;
}

// The picture read as the card reads it: smoothed between the four nearest texels, round the disc tiled, across held at the edges
static void Read(double round, double across, double &red, double &green)
{
	double const x = round * HoleGas::kAround - 0.5;
	double y = across * HoleGas::kAcross - 0.5;

	y = (y < 0.0) ? 0.0 : (y > HoleGas::kAcross - 1 ? HoleGas::kAcross - 1 : y);

	double const x0 = floor(x);
	double const y0 = floor(y);
	double const fx = x - x0;
	double const fy = y - y0;
	int const row0 = (int)y0;
	int const row1 = (row0 + 1 < HoleGas::kAcross) ? row0 + 1 : row0;
	int const left = (int)(((long long)x0 % HoleGas::kAround + HoleGas::kAround) % HoleGas::kAround);
	int const right = (left + 1) % HoleGas::kAround;

	red = ((Red(left, row0) * (1.0 - fx) + Red(right, row0) * fx) * (1.0 - fy) + (Red(left, row1) * (1.0 - fx) + Red(right, row1) * fx) * fy) / 255.0;
	green = ((Green(left, row0) * (1.0 - fx) + Green(right, row0) * fx) * (1.0 - fy) + (Green(left, row1) * (1.0 - fx) + Green(right, row1) * fx) * fy) / 255.0;
}

// Where holeGas.fxh reads, before the turn: round the disc (in turns) and out across it
static double Around(Shape const &shape)
{
	return atan2(shape.deepDisc, shape.acrossDisc) * 0.15915494;
}

static double Across(Shape const &shape)
{
	return Saturate((shape.onDisc - kHole.gasFrom) * kGas.across);
}

// HoleGasHere, as holeGas.fxh works it out
static double GasAt(Shape const &shape, double turned)
{
	double const across = Across(shape);
	double red;
	double green;

	Read(Around(shape) - turned * Turns(ShaderRing(across)), across, red, green);
	return 2.0 * kGas.streak * red + kGas.knot * green + 1.0 - kGas.streak * (256.0 / 255.0);
}

// THE WAY IT GOES. Nothing jumps when the turn comes round: at every place on the hole the gas at a turn of 1 is the gas at 0. The gas
// slides toward a larger angle round the disc as it turns, so on the disc's near half (deep below 0) the angle grows going right and
// the gas goes right, and on its far half, the arch, it falls going right and the gas goes left; on the left the gas comes from the far
// half to the near one, toward us, and that is the side lightHole.psh's beam makes brighter.
static void TestTheWayItGoes()
{
	FirstWrong comesRound;

	for (double x = -6.0; x <= 6.0; x += 0.05)
	{
		for (double y = -2.0; y <= 2.5; y += 0.05)
		{
			Shape const shape = ShapeAt(x, y);

			comesRound.Note(fabs(GasAt(shape, 1.0) - GasAt(shape, 0.0)) < 1e-9, "x", x, "y", y);
		}
	}

	FirstWrong ways;

	for (double across = -4.0; across <= 4.0; across += 0.5)
	{
		for (double deep = -4.0; deep <= 4.0; deep += 1.0)
		{
			if (deep == 0.0)
			{
				continue;
			}

			Shape here = {};
			Shape right = {};

			here.acrossDisc = across;
			here.deepDisc = deep;
			right.acrossDisc = across + 0.01;
			right.deepDisc = deep;
			ways.Note((deep < 0.0) == (Around(right) > Around(here)), "across", across, "deep", deep);
		}
	}

	Shape farLeft = {};
	Shape nearLeft = {};

	farLeft.acrossDisc = -2.0;
	farLeft.deepDisc = 0.1;
	nearLeft.acrossDisc = -2.0;
	nearLeft.deepDisc = -0.1;

	// going from the far half to the near one on the left, the angle grows by a little, once taken round the whole turn
	double const step = Around(nearLeft) - Around(farLeft) - floor(Around(nearLeft) - Around(farLeft));

	Check(!comesRound.any, "nothing jumps when the turn comes round: the gas at a turn of 1 is the gas at 0, everywhere", comesRound.said);
	Check(!ways.any, "the near half's gas goes right and the far half's goes left", ways.said);
	Check(step > 0.0 && step < 0.05 && ShapeAt(-3.0, -0.2).beam > ShapeAt(3.0, -0.2).beam,
		"on the left the gas comes toward us, from the far half to the near one, and the left is the brighter side");
}

// NO BLINKING. Light that flashes can bring on a seizure. The measure used for screens (WCAG 2) counts a flash as a pair of opposite
// changes in a large area's light of a tenth or more. Here the hole is laid out as lightHole.psh draws it, from 6 shadow radii left to
// 6 right and 2 down to 2.5 up, a point every fortieth of a radius, each weighed by its light; and the gas is turned to 1024 places
// through one turn, and to 1. At each place the light of the whole hole, of each half (left, right, top, bottom) and of each quarter
// is added up. If none of them moves by a tenth between its least and its most, none can flash, however fast the gas turns: a frame
// at any speed sees the gas at one of those turns, give or take a step, and the fastest ring moves five and a quarter texels a step.
static void TestNoBlinking()
{
	struct Point
	{
		double x;
		double y;
		Shape shape;
	};
	std::vector<Point> points;

	for (int i = 0; i <= 480; i++)
	{
		for (int j = 0; j <= 180; j++)
		{
			double const x = -6.0 + i * 0.025;
			double const y = -2.0 + j * 0.025;
			Shape const shape = ShapeAt(x, y);

			if (shape.gasLight > 1e-4)
			{
				points.push_back({ x, y, shape });
			}
		}
	}

	int const kParts = 9;
	char const *const partNames[kParts] = { "the whole hole", "its left half", "its right half", "its top half", "its bottom half",
		"its top left quarter", "its top right quarter", "its bottom left quarter", "its bottom right quarter" };
	double least[kParts];
	double most[kParts];

	for (int part = 0; part < kParts; part++)
	{
		least[part] = 1e300;
		most[part] = 0.0;
	}

	for (int stepNumber = 0; stepNumber <= 1024; stepNumber++)
	{
		double const turned = stepNumber / 1024.0;
		double sums[kParts] = {};

		for (Point const &point : points)
		{
			double const light = point.shape.still + point.shape.gasLight * GasAt(point.shape, turned);
			bool const left = point.x < 0.0;
			bool const top = point.y >= 0.0;

			sums[0] += light;
			sums[left ? 1 : 2] += light;
			sums[top ? 3 : 4] += light;
			sums[top ? (left ? 5 : 6) : (left ? 7 : 8)] += light;
		}

		for (int part = 0; part < kParts; part++)
		{
			least[part] = (sums[part] < least[part]) ? sums[part] : least[part];
			most[part] = (sums[part] > most[part]) ? sums[part] : most[part];
		}
	}

	double worst = 0.0;
	int worstPart = 0;

	for (int part = 0; part < kParts; part++)
	{
		double const change = most[part] / least[part] - 1.0;

		printf("     %s: its light moves by %.1f%% as the gas turns\n", partNames[part], change * 100.0);

		if (change > worst)
		{
			worst = change;
			worstPart = part;
		}
	}

	char said[160];

	snprintf(said, sizeof(said), "%s moves by %.1f%%", partNames[worstPart], worst * 100.0);
	Check(points.size() > 10000, "the hole is laid out with over 10000 lit points");
	Check(worst < 0.10, "no large part of the hole brightens and dims by a tenth as the gas turns, so it can't flash at any speed", said);
}

// THE HOLE AS A STAR SYSTEM'S SUN (2026-12-08; the hole of the black hole and pulsar proof, made proper). Three lines of
// the hole's lens and gas, and its colour kept:
//   - lightBend.fxh, ONE LOOK, NOT TWO and NOTHING WHERE IT CAN'T SEE: only the pull fades out, the one bent look is shown whole, and
//     where it lands on a wall or off the screen nothing is shown, over the whole reach of the bend.
//   - lightHole.psh, THE GAS COVERS WHAT IS BEHIND IT, by its density; and no ring of ice round a hole (a stated limit).
//   - sun_light.cpp SunLight_SetSystem: under a black hole the sun keeps the colour the level's own sun record gave it (its gas's), not
//     its body's in the system.
// Each a line as written, as this test's others are: a change to one is looked at here again.
static void TestTheHoleInAStarSystem()
{
	std::string const bend = ReadSourceFile("avpx/shaders/hlsl/lightBend.fxh");
	std::string const hole = ReadSourceFile("avpx/shaders/hlsl/lightHole.psh");
	std::string const sun = ReadSourceFile("avpx/game/weather-water/sun_light.cpp");
	char const *const bendLines[] = {
		"float  reach   = step(kBendLeastShown, fade) * step(kBendLeastRadius, strength);",
		"float  shown   = reach * inside * (1.0f - wall);",
		"float  open    = 1.0f - saturate(inShadow) * side;",
		"return float4(sky * (shown * open), 1.0f - open * (1.0f - reach));" };
	char const *const holeLines[] = {
		"float3 crystals = float3(0.0f, 0.0f, 0.0f);",
		"float  covers = 1.0f - exp(-kGasThick * saturate(gas));",
		"bentSky.rgb * (1.0f - covers), 1.0f - (1.0f - bentSky.a) * (1.0f - covers));" };

	Check(!bend.empty() && !hole.empty() && !sun.empty(), "avpx/shaders/hlsl/lightBend.fxh, avpx/shaders/hlsl/lightHole.psh and avpx/game/weather-water/sun_light.cpp are read");
	CheckLines(bend, bendLines, (int)(sizeof(bendLines) / sizeof(bendLines[0])),
		"lightBend.fxh shows one bent look, and nothing where it can't see (lines from 0)");
	CheckLines(hole, holeLines, (int)(sizeof(holeLines) / sizeof(holeLines[0])),
		"lightHole.psh's gas covers what is behind it by its density, with no ring of ice (lines from 0)");

	std::string::size_type const from = sun.find("void SunLight_SetSystem(");
	std::string::size_type const to = (from == std::string::npos) ? std::string::npos : sun.find("\n}", from);
	std::string const setSystem = (to == std::string::npos) ? std::string() : sun.substr(from, to - from);

	Check(setSystem.find("if (!holeAsked || holeByRecord)") != std::string::npos,
		"SunLight_SetSystem gives the sun its body's colour unless it is a black hole the level's own sun record asked for, which keeps that record's (a hole of"
		" the record's own kind has its gas's colour as its body's: layout 3)");

	// A SKY GIVEN BACK IS NEVER A RECORD'S HOLE (added 2026-12-11 for the AvP port): a level's end gives the sky back (PutChoices), then takes its system
	// off (SunLight_SetSystem(0), which returns before its own clear). So the sky given back says the hole is no record's: else, after a level whose
	// system's sun is a black hole, a later level's system took away a black hole the player had asked for
	std::string::size_type const putFrom = sun.find("static void PutChoices(");
	std::string::size_type const putTo = (putFrom == std::string::npos) ? std::string::npos : sun.find("\n}", putFrom);
	std::string const putChoices = (putTo == std::string::npos) ? std::string() : sun.substr(putFrom, putTo - putFrom);

	Check(putChoices.find("holeByRecord = false;") != std::string::npos, "the sky given back (PutChoices) is never a black hole a level's own sun record asked for");

	// THE EDITOR'S READ AGAIN FOLDS THE HOLE AS THE LOAD DOES (added 2026-12-11 for the AvP port): the editor reads a level's sun again when it first
	// sees the level and at each edit of its sun record (projload.cpp AvPxData_ReadSkyAgain). A level whose own sun record is a BLACK HOLE and that
	// has a star system is folded there too, before the sun is put on, so the editor's game view shows the system the game plays
	std::string const load = ReadSourceFile("avpx/game/levels/projload.cpp");
	std::string::size_type const againFrom = load.find("void AvPxData_ReadSkyAgain(char const *data, int bytes)");
	std::string::size_type const againTo = (againFrom == std::string::npos) ? std::string::npos : load.find("\n}", againFrom);
	std::string const again = (againTo == std::string::npos) ? std::string() : load.substr(againFrom, againTo - againFrom);
	std::string::size_type const folds = again.find("FoldTheLevelsHole(file);"), putsTheSun = again.find("PutOnTheLevelsSun(file);");

	Check(!again.empty() && folds != std::string::npos && putsTheSun != std::string::npos && folds < putsTheSun,
		"the editor's read again of a level's sun folds its black hole into its star system before the sun is put on, as the load does");
}

// A BODY IN FRONT OF A BLACK HOLE HIDES ALL BEHIND ITS DISC (2026-12-08). The sky under a hole is a night at every hour (sun_light.cpp,
// AirColourLeft and SunLight_HidesTheStars), so no sky's glow lies in front of a body there. DrawTheSystemsBodies gives lightSkyBody.psh
// that share of the sky's light in front of a body (its dayShare, c6.w), and the shader hides less of what is behind the body the more of
// it there is (kDayHides). Gone by the hole's height alone, a hole high in the sky made every body there see-through: the hole's gas and
// shadow, and the stars, showed through a body in front of them. So under a hole the share is 0 at every hour: a line as written (the hole asked
// first; a lone pulsar sun, 2026-12-14, gives only its flash)
static void TestABodyInFrontOfAHole()
{
	std::string const sun = ReadSourceFile("avpx/game/weather-water/sun_light.cpp");
	std::string::size_type const from = sun.find("static void DrawTheSystemsBodies(");
	std::string::size_type const to = (from == std::string::npos) ? std::string::npos : sun.find("\n}", from);
	std::string const bodies = (to == std::string::npos) ? std::string() : sun.substr(from, to - from);

	Check(!bodies.empty(), "sun_light.cpp's DrawTheSystemsBodies is read");
	Check(bodies.find("float const dayShare = (!SunLight_IsOn() || holeAsked || HomeShipNow() >= 0) ? 0.0f : pulsarIsSun ? PulsarSunFlashNow() : (sunUp > 1.0f) ? 1.0f : (sunUp > 0.0f) ? sunUp : 0.0f;")
			!= std::string::npos,
		"under a black hole no sky's light lies in front of a body, at any hour, so a body in front of the hole hides all behind its disc");
}

// THE PULSAR HAS ITS OWN SHADER, AND COVERS NOTHING (2026-12-08). The bodies' shader, lightSkyBody.psh, with the eclipse's look in it, and
// the pulsar's disc, beams, small ball and own picture together were past the card's 512 steps, so the pulsar is drawn by a shader of its
// own, lightSkyPulsar.psh, in every drawing of it, and lightSkyBody.psh holds none of it. That shader has no eclipse's look: the pulsar, a
// star about 20 km across, hides no disc behind it and draws no eclipse's light. The cover is the drawn one (eclipse_sums.h), so the pulsar
// is 0 wide wherever a cover is measured: the stars' covers (drawnSky, and the stars' mask's halves from them), the body covering the sun
// most, and whether that cover is whole. Each a line as written
static void TestThePulsarHasItsOwnShaderAndCoversNothing()
{
	std::string const sun = ReadSourceFile("avpx/game/weather-water/sun_light.cpp");
	std::string const lights = ReadSourceFile("avpx/renderer/direct3d9/pixel_lights.cpp");
	std::string const card = ReadSourceFile("avpx/renderer/direct3d9/d3_func.cpp") + ReadSourceFile("avpx/renderer/shared/render_start.cpp");   // the effects are made in render_start.cpp, which d3_func.cpp's start calls
	std::string const body = ReadSourceFile("avpx/shaders/hlsl/lightSkyBody.psh");
	std::string const pulsar = ReadSourceFile("avpx/shaders/hlsl/lightSkyPulsar.psh");
	char const *const sunLines[] = {
		"return IsSkyPulsar(sky.body) ? 0.0 : DrawnWidthOf(sky);",
		"drawnSky[which].width = CoverWidthOf(systemSky[which]);\n\t\tsystemDrawnHalf[which] = drawnSky[which].width / 2.0;",
		"double const half = systemDrawnHalf[which];",
		"candidates[which] = { apart, CoverWidthOf(sky), sky.distanceKm };",
		"bool const coversWhole = coverBody >= 0 && sunAtHere >= 0 && CoverWidthOf(systemSky[coverBody]) >=" };

	Check(!sun.empty() && !lights.empty() && !card.empty() && !body.empty() && !pulsar.empty(),
		"sun_light.cpp, pixel_lights.cpp, d3_func.cpp, lightSkyBody.psh and lightSkyPulsar.psh are read");
	CheckLines(sun, sunLines, (int)(sizeof(sunLines) / sizeof(sunLines[0])), "the pulsar is 0 wide in every cover and in the stars' mask (lines from 0)");
	Check(card.find("d3d.skyPulsarEffect = d3d.effectSystem->Add(\"lightSkyPulsar\", \"shadowBlur.vsh\", \"lightSkyPulsar.psh\", d3d.mainDecl);")
			!= std::string::npos,
		"the card loads the pulsar's own shader");
	Check(lights.find("d3d.effectSystem->SetActive(hole ? d3d.skyHoleBodyEffect : pulsar ? d3d.skyPulsarEffect : d3d.skyBodyEffect);") != std::string::npos,
		"the bodies' pass draws the pulsar with its own shader, a black hole that is not the sun with its own, and every other body with the bodies'");
	Check(pulsar.find("return float4(light * (shown * ownDisc) + onMap, hides * (shown * ownDisc));") != std::string::npos &&
			pulsar.find("SunDisc") == std::string::npos && pulsar.find("eclipseLight") == std::string::npos,
		"the pulsar's shader draws its disc, beams and light on the map, and no eclipse's look");
	Check(body.find("OwnPicture") == std::string::npos && body.find("kJetLength") == std::string::npos && body.find("BallNoise") == std::string::npos,
		"the bodies' shader holds nothing of the pulsar: no own picture, no beams, no small ball");
}

// THE PULSAR IS STILL COVERED (2026-12-08). The pulsar is 0 wide only as a coverer: a body in front of it still takes its light, as it takes
// any star's ("each star's cover"). Its own cover is measured with its drawn width put back for that one measure (StarSystem::SunCovered
// never counts the star it measures as one of its own coverers), so every other star still sees it 0 wide. And when the pulsar's own shader
// can't be made, the pulsar isn't drawn, and the log says so once. Lines as written
static void TestThePulsarIsStillCovered()
{
	std::string const sun = ReadSourceFile("avpx/game/weather-water/sun_light.cpp");
	std::string const lights = ReadSourceFile("avpx/renderer/direct3d9/pixel_lights.cpp");

	Check(!sun.empty() && !lights.empty(), "sun_light.cpp and pixel_lights.cpp are read");
	Check(sun.find("double const asCoverer = drawnSky[which].width;\n\n\t\tdrawnSky[which].width = DrawnWidthOf(systemSky[which]);\n"
			"\t\tsystemCovered[which] = (which == sunEntry) ? systemSunCovered : StarSystem::SunCovered(drawnSky, systemSkyCount, which);\n"
			"\t\tdrawnSky[which].width = asCoverer;") != std::string::npos,
		"each star's own cover is measured at its drawn width, the pulsar's too, and it is 0 wide again for every other star's");
	Check(lights.find("LogString(\"sky bodies: the pulsar's shader (lightSkyPulsar.psh) couldn't be made, so the pulsar isn't drawn (said once)\");")
			!= std::string::npos,
		"a pulsar left undrawn for want of its shader is said in the log, once");
}

int main()
{
	printf("The gas turning round a black hole\n");
	TestTheSameEveryTime();
	TestWhatItHolds();
	TestTheShaderAsDrawn();
	TestTheRings();
	TestTheWayItGoes();
	TestNoBlinking();
	TestTheHoleInAStarSystem();
	TestABodyInFrontOfAHole();
	TestThePulsarHasItsOwnShaderAndCoversNothing();
	TestThePulsarIsStillCovered();

	printf("%d checks, %d failed\n", checksDone, checksFailed);
	return (checksFailed == 0) ? 0 : 1;
}
