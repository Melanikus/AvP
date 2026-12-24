// The test for avpx/shaders/hlsl/waterFaces.fxh: THE WATER ON A FACE, BY THE GAME COMPILER'S OWN CODE. The file's lines are the sums of
// avpx/game/weather-water/water_film.h (the film down a face by the step's own friction law, the throw off a free brink), and they are called from a vertex
// shader, where every "this or that" is both sides worked out and mixed by 0 or 1. Reading the source does not show what the game's compiler (Microsoft's old
// D3DX) makes of that, so here the lines are compiled BY THAT COMPILER (tests/compiled_shader_listing.h), the code it made is run on numbers
// (tests/shader_listing_run.h), and each result is held against water_film.h's own sum: as a vertex shader and as a pixel shader, under the plain reading of
// what a card does and under the two harder ones (a none spreads through min and max; 1 over nothing is endless). Then what the code does with nothing coming
// over the brink, with the largest numbers, and with a flow that is no number. Last, the water surface's whole vertex shader (waterSurface.vsh) on corners of a
// face: where it puts them against the same sums, and that a corner whose sums came out as no number is drawn where it rests; and a RISER's row, which is
// never drawn under the water standing at its foot.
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

	// A FLOW THAT IS NO NUMBER, through the sums' code under both readings of what a card does. WHAT IS TRUE, and held here so nobody reads more into the
	// sums than they do: on the plain reading (min and max take the other number) the flow's hold makes it nothing; on the harder one (a none goes through min
	// and max) a none comes out. The sums cannot stop a none; the shader that calls them does, by a test and a branch (the last rows below).
	// (Until 2026-12-24 this row said "numbers on both". It passed because the runner told a none by "a != a", which this test's own build folds away:
	// tests/shader_listing_run.h ListingIsNone says how it is told now.)
	{
		Case none = { std::numeric_limits<float>::quiet_NaN(), 3000.0f, 1.0f, 1.0f, 0.025f, 10000.0f, 1.0f, 0.0f, { 0.0f, 0.0f, 0.0f, 0.0f }, 1000.0f, 1.0f / 60.0f };
		float plain[4], hard[4];
		bool const ran = ByTheCode(code[0][0], true, none, false, plain) && ByTheCode(code[0][0], true, none, true, hard);

		Check(ran && plain[0] == 0.0f && plain[2] == 0.0f, "a flow that is no number, on a plain card: the sums' code gives nothing (the film " + Num(ran ? plain[0] : -1.0f, 4) + " mm, the corner " +
		      Num(ran ? plain[2] : -1.0f, 4) + " mm out)");
		Check(ran && IsNaN(hard[0]) && IsNaN(hard[2]), "and on the harder card it gives a none: no sum stops one, so the shader that calls these must (it does: below)");
	}

	// THE WATER SURFACE'S OWN VERTEX SHADER (waterSurface.vsh), whole, as the game's compiler makes it: where it puts a corner that is on a FACE. Its registers
	// are the listing's own, in the order the file declares them: in, v0 the place, v2 the floor's slope, v3 the names, v4 the shares and the way out, v5 the
	// kind; out, o2 the world place, o4 the pool, o6 the water (its thickness first, then its flow along x and z, the kind last). The view is set to nothing (every corner drawn where it stands), the
	// floor is flat, no water stands (so a surface corner is lifted by nothing), and every place sends the same four numbers
	printf("the water surface's vertex shader: a corner on a face\n");
	{
		ShaderListing whole;
		bool const made = CompiledShader_ListingOfFile("waterSurface.vsh", "vs_main", "vs_3_0", &whole);

		Check(made, "waterSurface.vsh compiles by the game's compiler with the faces' lines in it");

		struct Corner
		{
			float x, y, z, names[4], shareX, shareZ, outX, outZ, kind, sends[4], roughness, cap;
			float stands;   // the water standing at its places, mm (0 unless said)
			float foot;     // how far under the corner its places' ground lies, mm (0, unsaid: 8, the builder's lift over a floor)
		};

		float const kCell = 1000.0f, kStep = 1.0f / 60.0f;

		auto const run = [&](Corner const &c, bool hard, float world[4], float water[4], float *pool = nullptr) -> bool
		{
			std::map<std::string, ListingNumbers> numbers, out;
			std::string why;
			ListingSample const pictures = [&c](int sampler, float, float, float texel[4])
			{
				texel[0] = texel[1] = texel[2] = texel[3] = 0.0f;

				if (sampler == 0)   // what a place sends
				{
					texel[0] = c.sends[0];
					texel[1] = c.sends[1];
					texel[2] = c.sends[2];
					texel[3] = c.sends[3];
				}
				else if (sampler == 2)   // the water standing (none, unless the corner says); a pool may
				{
					texel[0] = c.stands;
					texel[1] = 1.0f;
				}
				else if (sampler == 3)   // a ground is there, at the corner's floor
				{
					texel[0] = 1.0f;
					texel[3] = c.y + (c.foot > 0.0f ? c.foot : 8.0f);
				}
			};

			numbers["c0"] = ListingNumbers{ 1.0f, 0.0f, 0.0f, 0.0f };
			numbers["c1"] = ListingNumbers{ 0.0f, 1.0f, 0.0f, 0.0f };
			numbers["c2"] = ListingNumbers{ 0.0f, 0.0f, 1.0f, 0.0f };
			numbers["c3"] = ListingNumbers{ 1.0f, 0.0f, 0.0f, 0.0f };
			numbers["c4"] = ListingNumbers{ 0.0f, 1.0f, 0.0f, 0.0f };
			numbers["c5"] = ListingNumbers{ 0.0f, 0.0f, 1.0f, 0.0f };
			numbers["c6"] = ListingNumbers{ 0.0f, 0.0f, 0.0f, 1.0f };
			numbers["c7"] = ListingNumbers{ c.x, c.y, c.z, 0.0f };   // (the eye at the corner: the pull toward the eye is then nothing)
			numbers["c12"] = ListingNumbers{ 1000.0f, 0.0f, 0.0f, 0.0f };
			numbers["c13"] = ListingNumbers{ 0.0f, 8.0f, 0.0f, 0.0f };
			numbers["c18"] = ListingNumbers{ 0.0f, 30.0f, 20.0f, 0.0f };
			numbers["c19"] = ListingNumbers{ 0.0f, 0.0f, 0.0f, 0.0f };
			numbers["c21"] = ListingNumbers{ 1.0f / 1024.0f, 1.0f / 64.0f, 33.0f, 0.0f };
			numbers["c22"] = ListingNumbers{ 0.0f, 0.0f, kCell, 0.0f };
			numbers["c23"] = ListingNumbers{ kStep, c.roughness, c.cap, 0.0f };
			numbers["v0"] = ListingNumbers{ c.x, c.y, c.z, 1.0f };
			numbers["v1"] = ListingNumbers{ 1.0f, 0.0f, 0.5f, 0.5f };
			numbers["v2"] = ListingNumbers{ 0.0f, 0.0f, 0.0f, 0.0f };
			numbers["v3"] = ListingNumbers{ c.names[0], c.names[1], c.names[2], c.names[3] };
			numbers["v4"] = ListingNumbers{ c.shareX, c.shareZ, c.outX, c.outZ };
			numbers["v5"] = ListingNumbers{ c.kind, 0.0f, 0.0f, 0.0f };

			if (!made || !ShaderListing_Run(whole, numbers, pictures, &out, &why, hard, hard))
			{
				return false;
			}

			for (int k = 0; k < 4; k++)
			{
				world[k] = out["o2"][(size_t)k];
				water[k] = out["o6"][(size_t)k];
			}

			if (pool)
			{
				*pool = out["o4"][0];
			}

			return true;
		};

		// where the sums put it: out along the way, by what the first place sends toward the sides the face looks to
		auto const bySums = [&](Corner const &c, float *standsOut, float *thick)
		{
			bool const row = c.kind > 1.5f;
			float const slope = sqrtf(c.outX * c.outX + c.outZ * c.outZ);
			float const over = c.names[0] >= 0.0f ? AvPxFilm_BrinkFlow(c.sends, c.outX, c.outZ, kCell, kStep) : 0.0f;
			float const below = row ? c.shareZ : 0.0f, hasWall = (row && c.kind < 2.5f) ? 1.0f : 0.0f;

			*standsOut = AvPxFilm_StandsOut(over, below, slope, hasWall, c.roughness, c.cap);
			*thick = AvPxFilm_ThickAt(over, below, slope, hasWall, c.roughness, c.cap);
		};

		int const kCorners = 1000;
		int ran = 0, apartRows = 0, apartBrinks = 0, notNumbers = 0;
		double worst = 0.0;

		for (int t = 0; t < kCorners; t++)
		{
			float const turn = 6.2831853f * Chance(), slope = 0.3f + 0.7f * Chance();
			bool const row = t % 2 == 0;
			Corner c = { 20000.0f * Chance() - 10000.0f, 6000.0f * Chance() - 3000.0f, 20000.0f * Chance() - 10000.0f, { 5.0f, 5.0f, 2057.0f, 2057.0f },
			             row ? 0.0f : 0.5f * Chance(), row ? 6000.0f * Chance() * Chance() : 0.5f * Chance(), cosf(turn) * slope, sinf(turn) * slope,
			             row ? (t % 4 == 0 ? 2.0f : 3.0f) : (t % 4 == 1 ? 1.0f : 0.0f),
			             { 40.0f * Chance() * Chance(), 40.0f * Chance() * Chance(), 40.0f * Chance() * Chance(), 40.0f * Chance() * Chance() }, 0.01f + 0.05f * Chance(), 2000.0f + 8000.0f * Chance() };

			if (t % 10 == 9)
			{
				c.sends[0] = c.sends[1] = c.sends[2] = c.sends[3] = 0.0f;   // (a dry face among them)
			}

			for (int hard = 0; hard < 2; hard++)
			{
				float world[4], water[4], pool = -1.0f, standsOut = 0.0f, thick = 0.0f;

				if (!run(c, hard == 1, world, water, &pool))
				{
					continue;
				}

				ran++;
				bySums(c, &standsOut, &thick);

				float const expectedX = c.x + c.outX / slope * standsOut, expectedZ = c.z + c.outZ / slope * standsOut;
				// (a place is told to a hundredth of a millimetre, or to 2 parts in 10,000 of how far it moved: the code's power is an exp of a log)
				bool const there = IsRealNumber(world[0]) && IsRealNumber(world[2]) && fabsf(world[0] - expectedX) <= 0.01f + 0.0002f * standsOut && fabsf(world[2] - expectedZ) <= 0.01f + 0.0002f * standsOut;
				// (a row's flow for the pixels: what goes over the brink, along the way out, as mm of depth a step: over the thickness, the sheet's speed)
				float const over = AvPxFilm_BrinkFlow(c.sends, c.outX, c.outZ, kCell, kStep) * kStep / kCell;
				bool const itsThickness = !row || (Same(water[0], thick) && Same(pool, thick) && Same(water[1], c.outX / slope * over) && Same(water[2], c.outZ / slope * over) && water[3] == c.kind && world[1] == c.y);

				notNumbers += (IsRealNumber(world[0]) && IsRealNumber(world[1]) && IsRealNumber(world[2]) && IsRealNumber(water[0])) ? 0 : 1;
				(row ? apartRows : apartBrinks) += (there && itsThickness) ? 0 : 1;
				double const offX = (double)fabsf(world[0] - expectedX), offZ = (double)fabsf(world[2] - expectedZ), off = offX > offZ ? offX : offZ;

				worst = off > worst ? off : worst;
			}
		}

		Check(ran == kCorners * 2, "every corner runs, on a plain card and on a harder one (" + Num((double)ran, 0) + " runs)");
		Check(apartRows == 0, "A FALL'S ROW stands out along its way by water_film.h's own sum for its height under the brink, with a wall and with none, stays at its own height, and hands the pixels its thickness (as its depth and as its pool), what goes over its brink as its flow, and its kind: apart in " +
		      Num((double)apartRows, 0) + " of " + Num((double)kCorners, 0));
		Check(apartBrinks == 0, "A SURFACE CORNER ON A FACE (a brink's, a riser's) stands out by the film alone: apart in " + Num((double)apartBrinks, 0) + " (the farthest any corner was from its sum: " + Num(worst, 4) + " mm)");
		Check(notNumbers == 0, "and no corner is given a place that is no number, on either card");

		// the three that must not move, and the none
		Corner const plainFloor = { 1000.0f, 0.0f, 2000.0f, { 5.0f, 6.0f, 37.0f, 38.0f }, 0.2f, 0.3f, 0.0f, 0.0f, 1.0f, { 30.0f, 30.0f, 30.0f, 30.0f }, 0.025f, 10000.0f };
		Corner const dryFace = { 1000.0f, 500.0f, 2000.0f, { 5.0f, 5.0f, 2057.0f, 2057.0f }, 0.0f, 3000.0f, 1.0f, 0.0f, 2.0f, { 0.0f, 0.0f, 0.0f, 0.0f }, 0.025f, 10000.0f };
		Corner const noBrinkPlace = { 1000.0f, 500.0f, 2000.0f, { -1.0f, -1.0f, 2057.0f, 2057.0f }, 0.0f, 3000.0f, 1.0f, 0.0f, 3.0f, { 30.0f, 30.0f, 30.0f, 30.0f }, 0.025f, 10000.0f };
		Corner sendsBack = dryFace;
		Corner noneSent = dryFace, noneStands = plainFloor, endlessSent = dryFace;

		sendsBack.sends[1] = 30.0f;   // (its place sends toward -x only: away from the face, which looks +x)
		noneSent.sends[0] = std::numeric_limits<float>::quiet_NaN();
		noneStands.stands = std::numeric_limits<float>::quiet_NaN();
		endlessSent.sends[0] = std::numeric_limits<float>::infinity();

		bool stays = true, atRest = true, held = true;

		for (int hard = 0; hard < 2; hard++)
		{
			float world[4], water[4];

			Corner const *const still[4] = { &plainFloor, &dryFace, &noBrinkPlace, &sendsBack };

			for (Corner const *c : still)
			{
				stays = stays && run(*c, hard == 1, world, water) && world[0] == c->x && world[2] == c->z;
			}

			// a none in what its place sends (the faces' lines), and a none in the water standing there (the level's and the film's lines): on either card
			// the corner is drawn exactly where it rests
			atRest = atRest && run(noneSent, hard == 1, world, water) && world[0] == noneSent.x && world[1] == noneSent.y && world[2] == noneSent.z;
			atRest = atRest && run(noneStands, hard == 1, world, water) && world[0] == noneStands.x && world[1] == noneStands.y && world[2] == noneStands.z;
			// and a place that sends an endless flow: the flow is held to its most, so the corner's place is a number within the world
			held = held && run(endlessSent, hard == 1, world, water) && IsRealNumberFrom(world[0], -1.0e9f, 1.0e9f) && IsRealNumberFrom(world[1], -1.0e9f, 1.0e9f) && IsRealNumberFrom(world[2], -1.0e9f, 1.0e9f);
		}

		bool branches = false;

		for (ListingOp const &op : whole.ops)
		{
			branches = branches || op.name == "if";
		}

		Check(stays, "a plain floor's corner whatever its place sends, a face with nothing coming over, a fall's row whose brink has no place, and a face its place sends AWAY from: each stays exactly where it rests, seen from above");
		Check(atRest, "A NONE in what a place sends, or in the water standing there: on a plain card and on the harder one the corner is drawn exactly where it rests");
		Check(held, "a place that sends an endless flow: the corner's place is a number within the world, on either card");
		Check(branches, "and the compiled code holds a real branch for it (a test and an if: mixing the two sides by 0 or 1 would let the none through)");

		// A RISER'S ROW IS NEVER DRAWN UNDER THE WATER AT ITS FOOT (water_faces.h, 4): a row marked for it (its first share 1) lies no lower than the top of the
		// water of the place it lands in, and its thickness and its stand-out are those of the fall down to there. The same row unmarked (a free fall's), or
		// with no landing place, stays where it rests
		int const kRows = 600;
		int rowsRan = 0, heldRows = 0, apartHeld = 0, movedFree = 0;

		for (int t = 0; t < kRows; t++)
		{
			float const turn = 6.2831853f * Chance(), below = 3000.0f * Chance();
			Corner c = { 20000.0f * Chance() - 10000.0f, 6000.0f * Chance() - 3000.0f, 20000.0f * Chance() - 10000.0f, { 5.0f, 5.0f, 2057.0f, 2057.0f }, 1.0f, below, cosf(turn), sinf(turn), 2.0f,
			             { 40.0f * Chance() * Chance(), 40.0f * Chance() * Chance(), 40.0f * Chance() * Chance(), 40.0f * Chance() * Chance() }, 0.01f + 0.05f * Chance(), 2000.0f + 8000.0f * Chance() };

			c.foot = 8.0f + 3000.0f * Chance() * Chance();
			c.stands = t % 3 == 0 ? 0.0f : 4000.0f * Chance() * Chance();

			// by the sums: the landing's top is the ground under the row less the water standing on it; the row is held up to it, never over its brink
			float const top = c.y + c.foot - c.stands, room = top - (c.y - below) > 0.0f ? top - (c.y - below) : 0.0f, heldUp = below - (below < room ? below : room);
			float const over = AvPxFilm_BrinkFlow(c.sends, c.outX, c.outZ, kCell, kStep);
			float const standsOut = AvPxFilm_StandsOut(over, below - heldUp, 1.0f, 1.0f, c.roughness, c.cap), thick = AvPxFilm_ThickAt(over, below - heldUp, 1.0f, 1.0f, c.roughness, c.cap);
			float const freeOut = AvPxFilm_StandsOut(over, below, 1.0f, 1.0f, c.roughness, c.cap);
			Corner free = c, noLanding = c;

			free.shareX = 0.0f;
			noLanding.names[2] = noLanding.names[3] = -1.0f;
			heldRows += heldUp > 1.0f ? 1 : 0;

			for (int hard = 0; hard < 2; hard++)
			{
				float world[4], water[4], pool = -1.0f, freeWorld[4], freeWater[4], bareWorld[4], bareWater[4];

				if (!run(c, hard == 1, world, water, &pool) || !run(free, hard == 1, freeWorld, freeWater) || !run(noLanding, hard == 1, bareWorld, bareWater))
				{
					continue;
				}

				rowsRan++;
				apartHeld += (fabsf(world[1] - (c.y - heldUp)) <= 0.01f + 0.00001f * fabsf(c.y) && fabsf(world[0] - (c.x + c.outX * standsOut)) <= 0.01f + 0.0002f * standsOut &&
				              fabsf(world[2] - (c.z + c.outZ * standsOut)) <= 0.01f + 0.0002f * standsOut && Same(water[0], thick) && Same(pool, thick)) ? 0 : 1;
				movedFree += (freeWorld[1] == c.y && bareWorld[1] == c.y && fabsf(freeWorld[0] - (c.x + c.outX * freeOut)) <= 0.01f + 0.0002f * freeOut &&
				              fabsf(bareWorld[0] - (c.x + c.outX * freeOut)) <= 0.01f + 0.0002f * freeOut) ? 0 : 1;
			}
		}

		Check(rowsRan == kRows * 2 && heldRows > kRows / 4, "a riser's rows run, on a plain card and on a harder one, and the water at their foot stands over " + Num((double)heldRows, 0) + " of the " + Num((double)kRows, 0));
		Check(apartHeld == 0, "A RISER'S ROW lies no lower than the top of the water it lands in, and its thickness and its stand-out are the fall's down to there: apart in " + Num((double)apartHeld, 0));
		Check(movedFree == 0, "the same row unmarked (a free fall's), or with no landing place, stays at its own height and stands out by its whole fall: moved in " + Num((double)movedFree, 0));

		Corner riserNone = { 1000.0f, 500.0f, 2000.0f, { 5.0f, 5.0f, 2057.0f, 2057.0f }, 1.0f, 3000.0f, 1.0f, 0.0f, 2.0f, { 30.0f, 0.0f, 0.0f, 0.0f }, 0.025f, 10000.0f };
		bool riserAtRest = true;

		riserNone.stands = std::numeric_limits<float>::quiet_NaN();

		for (int hard = 0; hard < 2; hard++)
		{
			float world[4], water[4];

			riserAtRest = riserAtRest && run(riserNone, hard == 1, world, water) && IsRealNumberFrom(world[0], -1.0e9f, 1.0e9f) && IsRealNumberFrom(world[1], -1.0e9f, 1.0e9f) && IsRealNumberFrom(world[2], -1.0e9f, 1.0e9f);
		}

		Check(riserAtRest, "a riser's row whose landing's water is no number: its place is a number within the world, on either card");
	}

	if (checksFailed)
	{
		printf("SOME CHECKS FAILED: %d\n", checksFailed);
		return 1;
	}

	printf("All %d checks passed\n", checks);
	return 0;
}
