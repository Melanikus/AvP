// THE SCENE'S LIGHTS AT A VERTEX, BY THE GAME COMPILER'S OWN CODE. Written 2026-12-24 for the AvP port.
//
// surfaceScene.vsh lights each corner of the level by the lights near it: a light's strength falls with its distance, and is turned down by how the face
// looks away from it, "turned over the distance". The source guards the division: `if (distance > 0)`. But a vertex shader has no instruction that picks one
// of two numbers, and the game's compiler writes that small `if` as both sides worked out and mixed by 0 or 1: 1 over the distance is worked out always.
// For a light that sits exactly on a corner the distance is nothing. Where 1 over nothing is the largest number (as Microsoft describes Direct3D 9) the mix
// still comes out right; where it is endless, nothing times endless is no number at all, and the corner is drawn black instead of lit.
// So the shader is compiled by that compiler, exactly as the game's are (tests/compiled_shader_listing.h), and its code is RUN (tests/shader_listing_run.h)
// with one light on the corner, beside it and away from it, under both readings of 1 over nothing: both must give the same colour.
//
// Must be run from the top of the repository. Each check prints "ok" or "FAILED"; the last line says "<n> checks, <m> failed", and the test gives back 1
// when any failed.

#include <math.h>
#include <stdio.h>

#include <map>
#include <string>

#include "compiled_shader_listing.h"

static int checks = 0, checksFailed = 0;

static void Check(bool good, std::string const &what)
{
	checks++;
	printf("  %s  %s\n", good ? "ok    " : "FAILED", what.c_str());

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

// The corner's colour (the listing's o1: red, green, blue) with ONE light `off` units over a corner whose face looks up at it (facing) or away. False when
// the listing does not run. The numbers are the shader's own settings: the view and the projection plain (c0 to c6), the gamma's (c7), the lights from c8
// (a light's place and reach, then its colour), their count (i0); the corner's place, picture place, normal and colour (v0 to v3: a colour's fourth number
// over a half says "lit by the lights")
static bool CornerColour(ShaderListing const &code, float off, bool facing, float reach, bool harder, float colour[3])
{
	std::map<std::string, ListingNumbers> numbers, out;
	std::string why;
	ListingSample const noPictures = [](int, float, float, float four[4]) { four[0] = four[1] = four[2] = four[3] = 0.0f; };

	numbers["c0"] = ListingNumbers{ 1.0f, 0.0f, 0.0f, 0.0f };
	numbers["c1"] = ListingNumbers{ 0.0f, 1.0f, 0.0f, 0.0f };
	numbers["c2"] = ListingNumbers{ 0.0f, 0.0f, 1.0f, 0.0f };
	numbers["c3"] = ListingNumbers{ 1.0f, 0.0f, 0.0f, 0.0f };
	numbers["c4"] = ListingNumbers{ 0.0f, 1.0f, 0.0f, 0.0f };
	numbers["c5"] = ListingNumbers{ 0.0f, 0.0f, 1.0f, 0.0f };
	numbers["c6"] = ListingNumbers{ 0.0f, 0.0f, 1.0f, 0.0f };
	numbers["c7"] = ListingNumbers{ 0.5f, 0.0f, 0.0f, 0.0f };
	numbers["c8"] = ListingNumbers{ 1000.0f, 2000.0f - off, 3000.0f, reach };              // (y grows down: the light is over the corner)
	numbers["c9"] = ListingNumbers{ 0.00008f, 0.00006f, 0.00004f, 1.0f };                  // (dim: 5000 of reach times this stays under 1, so nothing is cut off at white)
	numbers["i0"] = ListingNumbers{ 1.0f, 0.0f, 0.0f, 0.0f };
	numbers["v0"] = ListingNumbers{ 1000.0f, 2000.0f, 3000.0f, 1.0f };
	numbers["v1"] = ListingNumbers{ 0.5f, 0.5f, 0.0f, 0.0f };
	numbers["v2"] = ListingNumbers{ 0.0f, facing ? -1.0f : 1.0f, 0.0f, 0.0f };
	numbers["v3"] = ListingNumbers{ 0.1f, 0.1f, 0.1f, 1.0f };

	if (!ShaderListing_Run(code, numbers, noPictures, &out, &why, harder, harder) || out.count("o1") == 0)
	{
		printf("the listing did not run: %s\n", why.c_str());
		return false;
	}

	for (int i = 0; i < 3; i++)
	{
		colour[i] = out["o1"][(size_t)i];
	}

	return true;
}

int main()
{
	if (!CompiledShader_Load())
	{
		return 1;
	}

	printf("the scene's vertex shader, one light on a corner, beside it and away from it\n");

	ShaderListing code;
	bool const listed = CompiledShader_ListingOfFile("surfaceScene.vsh", "vs_main", "vs_3_0", &code);

	Check(listed, "the game's own compiler makes code of surfaceScene.vsh, and that code can be read");

	static float const offs[6] = { 0.0f, 0.0005f, 1.0f, 100.0f, 4000.0f, 6000.0f };   // units from the corner (the last is past the light's reach of 5000)
	int cases = 0, apart = 0, notAShade = 0;
	float lit[3] = { 0.0f, 0.0f, 0.0f }, unlit[3] = { 0.0f, 0.0f, 0.0f }, most = 0.0f;
	bool ran = listed;

	for (int o = 0; ran && o < 6; o++)
	{
		for (int facing = 0; ran && facing < 2; facing++)
		{
			float plain[3], hard[3];

			ran = CornerColour(code, offs[o], facing == 1, 5000.0f, false, plain) && CornerColour(code, offs[o], facing == 1, 5000.0f, true, hard);

			for (int i = 0; ran && i < 3; i++)
			{
				float const d = fabsf(plain[i] - hard[i]);

				notAShade += (plain[i] >= 0.0f && plain[i] <= 1.0f && hard[i] >= 0.0f && hard[i] <= 1.0f) ? 0 : 1;
				apart += d <= 1.0e-6f ? 0 : 1;   // (a number that is none is apart from everything)
				most = d > most ? d : most;
			}

			cases++;

			if (ran && facing == 1 && (o == 0 || o == 5))
			{
				float *const into = o == 0 ? lit : unlit;

				into[0] = hard[0]; into[1] = hard[1]; into[2] = hard[2];
			}
		}
	}

	Check(ran && cases == 12 && notAShade == 0 && apart == 0, Num((double)cases, 0) + " cases (the light on the corner, half a thousandth of a unit off it, 1, 100, 4000 and past its reach; the face toward it and away): "
		"of their 36 numbers of colour, " + Num((double)apart, 0) + " differ between a card where 1 over nothing is endless and one where it is the largest number (by " + Num((double)most, 4)
		+ " at most), and " + Num((double)notAShade, 0) + " are no shade from 0 to 1");
	Check(ran && lit[0] > unlit[0] + 0.05f && lit[1] > unlit[1] + 0.05f && lit[2] > unlit[2] + 0.05f, "and the row can tell: a light ON the corner lights it (red " + Num((double)lit[0], 3) + ") over the same corner with the light past its reach ("
		+ Num((double)unlit[0], 3) + "), where 1 over nothing is endless");

	printf("%d checks, %d failed\n", checks, checksFailed);
	return checksFailed ? 1 : 0;
}
