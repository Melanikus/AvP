// The test for avpx/shaders/hlsl/waterFaces.fxh: THE WATER ON A FACE, BY THE GAME COMPILER'S OWN CODE. The file's lines are the sums of
// avpx/game/weather-water/water_film.h (the film down a face by the step's own friction law, the throw off a free brink), and they are called from a vertex
// shader, where every "this or that" is both sides worked out and mixed by 0 or 1. Reading the source does not show what the game's compiler (Microsoft's old
// D3DX) makes of that, so here the lines are compiled BY THAT COMPILER (tests/compiled_shader_listing.h), the code it made is run on numbers
// (tests/shader_listing_run.h), and each result is held against water_film.h's own sum: as a vertex shader and as a pixel shader, under the plain reading of
// what a card does and under the two harder ones (a none spreads through min and max; 1 over nothing is endless). Then what the code does with nothing coming
// over the brink, with the largest numbers, and with a flow that is no number.
// Written 2026-12-24 for the AvP port. tests/build.ps1 compiles this; it must be run from the top of the repository (it loads D3DX from where the build puts
// it), and it gives back a non-zero result if any check failed.

#include <math.h>
#include <stdio.h>
#include <string.h>

#include <limits>
#include <map>
#include <string>

#include "compiled_shader_listing.h"
#include "water_film.h"

static int checks = 0, checksFailed = 0;

static void Check(bool good, std::string const &what)
{
	checks++;
	printf("  %s  %s\n", good ? "ok" : "FAILED", what.c_str());

	if (!good)
	{
		checksFailed++;
	}
}

static std::string Num(double v, int decimals = 1)
{
	char text[64];

	snprintf(text, sizeof(text), "%.*f", decimals, v);
	return text;
}

// The file's sums, each called once. c0: the flow, the fall, the slope, 1 for a wall under the brink; c1: the roughness, the ceiling, the way out (x, z);
// c2: a place's four sends; c3: the cell, the step's seconds. Which: c4.x picks what the four numbers given back are
//   0: the film's thickness, its speed, where the corner stands out, how thick the water is there
//   1: the brink's flow from the sends, the brink's speed, its depth, how much springs
//   2: the throw's distance, the thrown sheet's thickness, 0, 0
static char const *const kWrapper =
	"#include \"waterFaces.fxh\"\n"
	"float4 A : register(c0);\n"
	"float4 B : register(c1);\n"
	"float4 Sends : register(c2);\n"
	"float4 Cell : register(c3);\n"
	"float4 Film() { return float4(WaterFilmThick(A.x, A.z, B.x, B.y), WaterFilmSpeed(A.x, A.z, B.x, B.y), WaterFaceStandsOut(A.x, A.y, A.z, A.w, B.x, B.y), WaterFaceThickAt(A.x, A.y, A.z, A.w, B.x, B.y)); }\n"
	"float4 Brink() { return float4(WaterBrinkFlow(Sends, B.zw, Cell.x, Cell.y), WaterBrinkSpeed(A.x), WaterBrinkDepth(A.x), WaterSprings(A.x, A.w)); }\n"
	"float4 Throw() { return float4(WaterThrowOut(A.x, A.y), WaterThrowThick(A.x, A.y, B.y), 0.0f, 0.0f); }\n"
	"float4 vs_film(float4 p : POSITION) : POSITION { return Film(); }\n"
	"float4 vs_brink(float4 p : POSITION) : POSITION { return Brink(); }\n"
	"float4 vs_throw(float4 p : POSITION) : POSITION { return Throw(); }\n"
	"float4 ps_film(float2 uv : TEXCOORD0) : COLOR0 { return Film(); }\n"
	"float4 ps_brink(float2 uv : TEXCOORD0) : COLOR0 { return Brink(); }\n"
	"float4 ps_throw(float2 uv : TEXCOORD0) : COLOR0 { return Throw(); }\n";

struct Case
{
	float flow, fall, slope, hasWall, roughness, cap, outX, outZ, sends[4], cellMm, stepSeconds;
};

// Runs one function's code on a case; false when the listing does not run
static bool ByTheCode(ShaderListing const &code, bool asVertex, Case const &c, bool hard, float four[4])
{
	std::map<std::string, ListingNumbers> numbers, out;
	std::string why;
	ListingSample const noPictures = [](int, float, float, float texel[4]) { texel[0] = texel[1] = texel[2] = texel[3] = 0.0f; };

	numbers["c0"] = ListingNumbers{ c.flow, c.fall, c.slope, c.hasWall };
	numbers["c1"] = ListingNumbers{ c.roughness, c.cap, c.outX, c.outZ };
	numbers["c2"] = ListingNumbers{ c.sends[0], c.sends[1], c.sends[2], c.sends[3] };
	numbers["c3"] = ListingNumbers{ c.cellMm, c.stepSeconds, 0.0f, 0.0f };

	if (!ShaderListing_Run(code, numbers, noPictures, &out, &why, hard, hard))
	{
		return false;
	}

	ListingNumbers const &got = out[asVertex ? "o0" : "oC0"];

	four[0] = got[0];
	four[1] = got[1];
	four[2] = got[2];
	four[3] = got[3];
	return true;
}

// The same twelve numbers by water_film.h
static void ByTheSums(Case const &c, float film[4], float brink[4], float thrown[2])
{
	film[0] = AvPxFilm_Thick(c.flow, c.slope, c.roughness, c.cap);
	film[1] = AvPxFilm_Speed(c.flow, c.slope, c.roughness, c.cap);
	film[2] = AvPxFilm_StandsOut(c.flow, c.fall, c.slope, c.hasWall, c.roughness, c.cap);
	film[3] = AvPxFilm_ThickAt(c.flow, c.fall, c.slope, c.hasWall, c.roughness, c.cap);
	brink[0] = AvPxFilm_BrinkFlow(c.sends, c.outX, c.outZ, c.cellMm, c.stepSeconds);
	brink[1] = AvPxFilm_BrinkSpeed(c.flow);
	brink[2] = AvPxFilm_BrinkDepth(c.flow);
	brink[3] = AvPxFilm_Springs(c.flow, c.hasWall);
	thrown[0] = AvPxFilm_ThrowOut(c.flow, c.fall);
	thrown[1] = AvPxFilm_ThrowThick(c.flow, c.fall, c.cap);
}

// Two numbers the same to 2 parts in 10,000, or both within a hundredth of nothing (the code's power is an exp of a log; the sums' is powf)
static bool Same(float a, float b)
{
	float const larger = fabsf(a) > fabsf(b) ? fabsf(a) : fabsf(b);

	return IsRealNumber(a) && IsRealNumber(b) && (fabsf(a - b) <= 0.0002f * larger || larger < 0.01f);
}

static unsigned long long chance = 88172645463325252ULL;

static float Chance()
{
	chance ^= chance << 13;
	chance ^= chance >> 7;
	chance ^= chance << 17;
	return (float)((chance >> 11) & 0xFFFFFFull) / (float)0x1000000;
}

int main()
{
	if (!CompiledShader_Load())
	{
		return 1;
	}

	static char const *const kNames[2][3] = { { "vs_film", "vs_brink", "vs_throw" }, { "ps_film", "ps_brink", "ps_throw" } };
	ShaderListing code[2][3];
	bool listed = true;

	for (int kind = 0; kind < 2; kind++)
	{
		for (int f = 0; f < 3; f++)
		{
			listed = listed && CompiledShader_ListingOfText(kWrapper, kNames[kind][f], kind == 0 ? "vs_3_0" : "ps_3_0", &code[kind][f]);
		}
	}

	printf("the game compiler's code of the film's law and the throw, against the sums\n");
	Check(listed, "waterFaces.fxh's sums compile by the game's compiler, as a vertex shader and as a pixel shader");

	if (!listed)
	{
		printf("SOME CHECKS FAILED: %d\n", checksFailed);
		return 1;
	}

	// ANY SOUND CASE: flows from a drip to past the ceiling, falls to 40 m, faces from 1 in 20 to upright, with and without a wall, sends each way
	{
		int const kTries = 2000;
		int ran = 0, apart[2][2] = { { 0, 0 }, { 0, 0 } }, notNumbers = 0;
		std::string first;

		for (int t = 0; t < kTries; t++)
		{
			Case c;

			c.flow = t % 9 == 0 ? 0.0f : powf(10.0f, -2.0f + 9.5f * Chance());           // 0.01 mm2/s to about 3 m2 a second a mm
			c.fall = t % 7 == 0 ? 0.0f : 40000.0f * Chance() * Chance();
			c.slope = t % 5 == 0 ? 1.0f : 0.02f + 1.1f * Chance();
			c.hasWall = t % 3 == 0 ? 0.0f : (t % 3 == 1 ? 1.0f : Chance());
			c.roughness = 0.010f + 0.090f * Chance();
			c.cap = t % 11 == 0 ? 10000.0f : 2000.0f + 18000.0f * Chance();
			c.outX = t % 13 == 0 ? 0.0f : 2.0f * Chance() - 1.0f;
			c.outZ = t % 17 == 0 ? 0.0f : 2.0f * Chance() - 1.0f;

			for (int side = 0; side < 4; side++)
			{
				c.sends[side] = Chance() < 0.3f ? 0.0f : 40.0f * Chance() * Chance();
			}

			c.cellMm = 1000.0f;
			c.stepSeconds = t % 2 == 0 ? 1.0f / 60.0f : 1.0f / 240.0f;

			float film[4], brink[4], thrown[2];

			ByTheSums(c, film, brink, thrown);

			for (int kind = 0; kind < 2; kind++)
			{
				for (int hard = 0; hard < 2; hard++)
				{
					float gotFilm[4], gotBrink[4], gotThrow[4];
					bool const all = ByTheCode(code[kind][0], kind == 0, c, hard == 1, gotFilm) && ByTheCode(code[kind][1], kind == 0, c, hard == 1, gotBrink) &&
					                 ByTheCode(code[kind][2], kind == 0, c, hard == 1, gotThrow);

					if (!all)
					{
						continue;
					}

					ran++;

					bool same = true;

					for (int i = 0; i < 4; i++)
					{
						same = same && Same(gotFilm[i], film[i]) && Same(gotBrink[i], brink[i]);
						notNumbers += (IsRealNumber(gotFilm[i]) && IsRealNumber(gotBrink[i])) ? 0 : 1;
					}

					same = same && Same(gotThrow[0], thrown[0]) && Same(gotThrow[1], thrown[1]);

					if (!same)
					{
						apart[kind][hard]++;

						if (first.empty())
						{
							first = std::string(kind == 0 ? "vertex" : "pixel") + (hard ? ", the harder card" : "") + ": flow " + Num(c.flow, 4) + " fall " + Num(c.fall) + " slope " + Num(c.slope, 3) +
							        " wall " + Num(c.hasWall, 2) + " n " + Num(c.roughness, 4) + " cap " + Num(c.cap) + ": the code's film " + Num(gotFilm[0], 4) + " / " + Num(gotFilm[1], 2) + " / " +
							        Num(gotFilm[2], 3) + " / " + Num(gotFilm[3], 4) + " against " + Num(film[0], 4) + " / " + Num(film[1], 2) + " / " + Num(film[2], 3) + " / " + Num(film[3], 4) +
							        "; brink " + Num(gotBrink[0], 2) + " / " + Num(gotBrink[1], 2) + " / " + Num(gotBrink[2], 3) + " / " + Num(gotBrink[3], 4) + " against " + Num(brink[0], 2) + " / " +
							        Num(brink[1], 2) + " / " + Num(brink[2], 3) + " / " + Num(brink[3], 4) + "; throw " + Num(gotThrow[0], 2) + " / " + Num(gotThrow[1], 4) + " against " +
							        Num(thrown[0], 2) + " / " + Num(thrown[1], 4);
						}
					}
				}
			}
		}

		Check(ran == kTries * 4, "every case runs, as a vertex shader and as a pixel shader, on a plain card and on a harder one (" + Num((double)ran, 0) + " runs of the three functions)");
		Check(apart[0][0] == 0 && apart[0][1] == 0, "THE VERTEX SHADER'S CODE gives water_film.h's ten numbers in every one of " + Num((double)kTries, 0) + " cases: apart in " +
		      Num((double)apart[0][0], 0) + " on a plain card and " + Num((double)apart[0][1], 0) + " on a harder one" + (first.empty() ? "" : " (the first: " + first + ")"));
		Check(apart[1][0] == 0 && apart[1][1] == 0, "and the pixel shader's: apart in " + Num((double)apart[1][0], 0) + " and " + Num((double)apart[1][1], 0));
		Check(notNumbers == 0, "no case writes a number that is no number, on either card");
	}

	// NOTHING COMING OVER, and the largest numbers
	{
		Case nothing = { 0.0f, 3000.0f, 1.0f, 1.0f, 0.025f, 10000.0f, 1.0f, 0.0f, { 0.0f, 0.0f, 0.0f, 0.0f }, 1000.0f, 1.0f / 60.0f };
		Case largest = { 3.0e38f, 3.0e38f, 1.0f, 0.0f, 0.025f, 10000.0f, 1.0f, 1.0f, { 1.0e30f, 1.0e30f, 1.0e30f, 1.0e30f }, 1000.0f, 1.0f / 60.0f };
		Case noWayOut = { 1000.0f, 0.0f, 1.0f, 1.0f, 0.025f, 10000.0f, 0.0f, 0.0f, { 5.0f, 5.0f, 5.0f, 5.0f }, 1000.0f, 1.0f / 60.0f };
		bool still = true, numbers = true, noFlow = true;

		for (int kind = 0; kind < 2; kind++)
		{
			for (int hard = 0; hard < 2; hard++)
			{
				float film[4], brink[4], thrown[4];

				still = still && ByTheCode(code[kind][0], kind == 0, nothing, hard == 1, film) && ByTheCode(code[kind][2], kind == 0, nothing, hard == 1, thrown) &&
				        film[0] == 0.0f && film[1] == 0.0f && film[2] == 0.0f && film[3] == 0.0f && thrown[0] == 0.0f && thrown[1] == 0.0f;
				numbers = numbers && ByTheCode(code[kind][0], kind == 0, largest, hard == 1, film) && ByTheCode(code[kind][1], kind == 0, largest, hard == 1, brink) &&
				          ByTheCode(code[kind][2], kind == 0, largest, hard == 1, thrown) && IsRealNumber(film[0]) && IsRealNumber(film[1]) && IsRealNumber(film[2]) && IsRealNumber(film[3]) &&
				          IsRealNumber(brink[1]) && IsRealNumber(brink[2]) && IsRealNumber(brink[3]) && IsRealNumber(thrown[0]) && IsRealNumber(thrown[1]);
				noFlow = noFlow && ByTheCode(code[kind][1], kind == 0, noWayOut, hard == 1, brink) && brink[0] == 0.0f;
			}
		}

		Check(still, "with nothing coming over the brink the code gives exactly 0 for the film, its speed, where the corner stands and the throw: a dry face's corner stays where it rests");
		Check(numbers, "the largest flow and fall a float holds give numbers (both are held to a most before any sum)");
		Check(noFlow, "a corner with no way out (a plain floor's) reads no flow over a brink, whatever its place sends");
	}

	// A FLOW THAT IS NO NUMBER, through the vertex shader's code under both readings of what a card does: the corner must still be given a place that is a number
	{
		Case none = { std::numeric_limits<float>::quiet_NaN(), 3000.0f, 1.0f, 1.0f, 0.025f, 10000.0f, 1.0f, 0.0f, { 0.0f, 0.0f, 0.0f, 0.0f }, 1000.0f, 1.0f / 60.0f };
		float plain[4], hard[4];
		bool const ran = ByTheCode(code[0][0], true, none, false, plain) && ByTheCode(code[0][0], true, none, true, hard);

		Check(ran && IsRealNumber(plain[0]) && IsRealNumber(plain[2]) && IsRealNumber(hard[0]) && IsRealNumber(hard[2]),
		      "a flow that is no number: the vertex shader's code gives numbers on a plain card (the film " + Num(ran ? plain[0] : -1.0f, 4) + " mm, the corner " + Num(ran ? plain[2] : -1.0f, 4) +
		      " mm out) and on a harder one (" + Num(ran ? hard[0] : -1.0f, 4) + " and " + Num(ran ? hard[2] : -1.0f, 4) + ")");
	}

	if (checksFailed)
	{
		printf("SOME CHECKS FAILED: %d\n", checksFailed);
		return 1;
	}

	printf("All %d checks passed\n", checks);
	return 0;
}
