// The test for avpx/game/weather-water/water_film.h: THE WATER ON A FACE. The film down a face is the step's own friction law solved for the depth, so the
// rows hold it against that law itself (water_step.h AvPxStep_FrictionFlow): a film of the thickness given passes the very flow it was worked out from, at
// every slope and flow, under the ceiling and at it. Then the throw off a free brink (the speed water leaves at, how far out it stands, how it thins), the
// blend between clinging and springing, where a face's corner stands out, and the hostile numbers: a flow that is no number or under nothing is no flow.
// Written 2026-12-24 for the AvP port. tests/build.ps1 compiles this with the game's own /O2 /fp:fast, and the program gives back a non-zero result if any
// check failed. It runs none of the game.

#include <math.h>
#include <stdio.h>
#include <string.h>

#include <string>

#include "water_film.h"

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

// A number that is no number, made from its bits (under /fp:fast the compiler may fold sqrt(-1) or 0/0 as it likes)
static float NoNumber()
{
	unsigned const bits = 0x7FC00000u;
	float f;

	memcpy(&f, &bits, sizeof(f));
	return f;
}

static bool Near(float a, float b, float share)
{
	return fabsf(a - b) <= share * (fabsf(a) > fabsf(b) ? fabsf(a) : fabsf(b));
}

int main()
{
	AvPxStepNumbers const n = { 1000.0f, 1.0f / 60.0f, 0.025f, 10000.0f, 0.1f };

	printf("the film is the step's own friction law, solved for the depth\n");
	{
		// at every slope and flow: a film of this thickness, run through the step's friction line at this slope, passes the flow it came from
		int tried = 0, apart = 0, atCeiling = 0;
		float worst = 0.0f;

		for (float slope = 0.1f; slope <= 1.0001f; slope += 0.1f)
		{
			for (float flow = 1.0f; flow <= 2.0e7f; flow *= 1.7f)
			{
				float const thick = AvPxFilm_Thick(flow, slope, n.roughness, n.speedCapMms);
				float const back = AvPxStep_FrictionFlow(thick, slope * n.cellMm, n);
				float const off = fabsf(back - flow) / flow;

				tried++;
				worst = off > worst ? off : worst;
				apart += off > 0.0005f ? 1 : 0;
				atCeiling += Near(AvPxFilm_Speed(flow, slope, n.roughness, n.speedCapMms), n.speedCapMms, 0.0001f) ? 1 : 0;
			}
		}

		Check(tried > 300 && apart == 0, "at 10 slopes and " + std::to_string(tried / 10) + " flows a slope, a film of the thickness given passes its own flow by the step's friction line (the worst " +
		      std::to_string(worst * 1.0e6f) + " parts in a million)");
		Check(atCeiling > 10 && atCeiling < tried, "some of those flows run at the ceiling and some under it (" + std::to_string(atCeiling) + " of " + std::to_string(tried) + " at it)");
	}

	Check(Near(AvPxFilm_Thick(1000.0f, 1.0f, 0.025f, 10000.0f), 1.733f, 0.001f) && Near(AvPxFilm_Speed(1000.0f, 1.0f, 0.025f, 10000.0f), 577.0f, 0.002f),
	      "a litre a second over a metre of brink, down an upright face: a film 1.73 mm thick at 0.58 m/s");
	Check(Near(AvPxFilm_Thick(100000.0f, 1.0f, 0.025f, 10000.0f), 27.47f, 0.001f) && Near(AvPxFilm_Speed(100000.0f, 1.0f, 0.025f, 10000.0f), 3640.0f, 0.002f),
	      "a hundred litres: 27.5 mm at 3.6 m/s");
	Check(AvPxFilm_Thick(1000.0f, 0.25f, 0.025f, 10000.0f) > AvPxFilm_Thick(1000.0f, 1.0f, 0.025f, 10000.0f), "the same flow down a gentler face is thicker and slower");
	Check(Near(AvPxFilm_Thick(5.0e6f, 1.0f, 0.025f, 10000.0f), 500.0f, 0.0001f) && Near(AvPxFilm_Speed(5.0e6f, 1.0f, 0.025f, 10000.0f), 10000.0f, 0.0001f),
	      "a flow friction would run faster than the ceiling is as thick as the ceiling makes it: 5 m2 a second is 500 mm at 10 m/s");
	Check(AvPxFilm_Thick(1000.0f, 0.0f, 0.025f, 10000.0f) == AvPxFilm_Thick(1000.0f, kAvPxFilmLeastSlope, 0.025f, 10000.0f) &&
	      AvPxFilm_Thick(1000.0f, 7.0f, 0.025f, 10000.0f) == AvPxFilm_Thick(1000.0f, 1.0f, 0.025f, 10000.0f), "a slope is held from the least to 1");

	printf("no flow, no film\n");
	Check(AvPxFilm_Thick(0.0f, 1.0f, 0.025f, 10000.0f) == 0.0f && AvPxFilm_Speed(0.0f, 1.0f, 0.025f, 10000.0f) == 0.0f && AvPxFilm_ThrowOut(0.0f, 3000.0f) == 0.0f &&
	      AvPxFilm_ThrowThick(0.0f, 3000.0f, 10000.0f) == 0.0f && AvPxFilm_StandsOut(0.0f, 3000.0f, 1.0f, 1.0f, 0.025f, 10000.0f) == 0.0f,
	      "with nothing coming over the brink there is no film, no throw, and a face's corner stands where it rests");
	Check(AvPxFilm_Thick(-50.0f, 1.0f, 0.025f, 10000.0f) == 0.0f && AvPxFilm_StandsOut(-50.0f, 3000.0f, 1.0f, 0.0f, 0.025f, 10000.0f) == 0.0f, "a flow under nothing is no flow");

	printf("hostile numbers\n");
	{
		float const none = NoNumber();

		Check(AvPxFilm_Thick(none, 1.0f, 0.025f, 10000.0f) == 0.0f && AvPxFilm_Speed(none, 1.0f, 0.025f, 10000.0f) == 0.0f && AvPxFilm_ThrowOut(none, 3000.0f) == 0.0f &&
		      AvPxFilm_ThrowThick(none, 3000.0f, 10000.0f) == 0.0f && AvPxFilm_StandsOut(none, 3000.0f, 1.0f, 1.0f, 0.025f, 10000.0f) == 0.0f &&
		      AvPxFilm_ThickAt(none, 3000.0f, 1.0f, 1.0f, 0.025f, 10000.0f) == 0.0f, "a flow that is no number is no flow, in every sum");
		Check(IsRealNumber(AvPxFilm_Thick(1000.0f, none, 0.025f, 10000.0f)) && IsRealNumber(AvPxFilm_Thick(1000.0f, 1.0f, none, 10000.0f)) &&
		      IsRealNumber(AvPxFilm_Thick(1000.0f, 1.0f, 0.025f, none)) && IsRealNumber(AvPxFilm_ThrowOut(1000.0f, none)) && IsRealNumber(AvPxFilm_ThrowThick(1000.0f, none, none)) &&
		      IsRealNumber(AvPxFilm_StandsOut(1000.0f, none, none, none, none, none)) && IsRealNumber(AvPxFilm_ThickAt(1000.0f, none, none, none, none, none)),
		      "a slope, a roughness, a ceiling, a fall or a wall that is no number still gives a number");
		Check(IsRealNumber(AvPxFilm_Thick(3.0e38f, 1.0f, 0.025f, 10000.0f)) && IsRealNumber(AvPxFilm_StandsOut(3.0e38f, 3.0e38f, 1.0f, 0.0f, 0.025f, 10000.0f)),
		      "the largest flow and fall a float holds give a number (both are held to a most)");
		Check(AvPxFilm_Flow(3.0e38f) == kAvPxFilmMostFlow && AvPxFilm_Fall(3.0e38f) == kAvPxFilmMostFall && AvPxFilm_Flow(1000.0f) == 1000.0f && AvPxFilm_Fall(3000.0f) == 3000.0f,
		      "a flow is held to a thousand m2 a second a metre and a fall to a kilometre; under those each is itself");
		Check(AvPxFilm_Thick(1000.0f, 1.0f, 0.0f, 10000.0f) > 0.0f && AvPxFilm_Thick(1000.0f, 1.0f, 0.025f, 0.0f) > 0.0f, "a roughness or a ceiling of nothing is held to its least");
	}

	printf("the throw off a free brink\n");
	Check(Near(AvPxFilm_BrinkSpeed(1000.0f), 214.0f, 0.002f) && Near(AvPxFilm_BrinkDepth(1000.0f), 4.67f, 0.003f),
	      "a litre a second a metre leaves its brink at 0.21 m/s, 4.7 mm deep (the speed of its own wave there)");
	Check(Near(AvPxFilm_ThrowOut(1000.0f, 3000.0f), 167.4f, 0.003f), "and stands 0.17 m out after falling 3 m");
	Check(Near(AvPxFilm_ThrowOut(100000.0f, 3000.0f), 777.0f, 0.003f), "a hundred litres stands 0.78 m out after 3 m");
	Check(AvPxFilm_ThrowOut(1000.0f, 0.0f) == 0.0f && AvPxFilm_ThrowOut(1000.0f, -5.0f) == 0.0f, "on the brink itself, and above it, nothing is thrown");
	Check(Near(AvPxFilm_ThrowThick(100000.0f, 0.0f, 10000.0f), AvPxFilm_BrinkDepth(100000.0f), 0.001f), "thrown water is as thick as the brink's own depth where it leaves");
	Check(AvPxFilm_ThrowThick(100000.0f, 3000.0f, 10000.0f) < AvPxFilm_ThrowThick(100000.0f, 500.0f, 10000.0f), "and thins as it falls and speeds up");
	Check(Near(AvPxFilm_ThrowThick(100000.0f, 30000.0f, 10000.0f), 10.0f, 0.0001f), "until the ceiling: 30 m down it runs at 10 m/s and is its flow over that");

	printf("clings or springs\n");
	Check(AvPxFilm_Springs(1000.0f, 1.0f) == 0.0f, "a litre a second (4.7 mm at its brink) clings to its wall whole");
	Check(AvPxFilm_Springs(100000.0f, 1.0f) == 1.0f, "a hundred litres (100 mm at its brink) springs free whole");
	Check(AvPxFilm_Springs(8000.0f, 1.0f) > 0.0f && AvPxFilm_Springs(8000.0f, 1.0f) < 1.0f, "between the two depths it is eased (8 litres: 18.7 mm at its brink)");
	Check(AvPxFilm_Springs(1000.0f, 0.0f) == 1.0f && AvPxFilm_Springs(0.0f, 0.0f) == 1.0f, "with no wall under its brink it springs whatever its depth");

	printf("where a face's corner stands out, and how thick the water is there\n");
	Check(AvPxFilm_StandsOut(1000.0f, 3000.0f, 1.0f, 1.0f, 0.025f, 10000.0f) == AvPxFilm_Thick(1000.0f, 1.0f, 0.025f, 10000.0f),
	      "clinging water stands its own film's thickness out, at any height down the face");
	Check(Near(AvPxFilm_StandsOut(100000.0f, 3000.0f, 1.0f, 1.0f, 0.025f, 10000.0f), AvPxFilm_ThrowOut(100000.0f, 3000.0f), 0.0001f),
	      "springing water stands its throw out");
	Check(AvPxFilm_StandsOut(100000.0f, 0.0f, 1.0f, 1.0f, 0.025f, 10000.0f) == AvPxFilm_Thick(100000.0f, 1.0f, 0.025f, 10000.0f),
	      "on the brink itself it is the film's thickness alone, clinging or springing: the sheet leaves the brink where the floor's water ends");
	Check(AvPxFilm_ThickAt(1000.0f, 3000.0f, 1.0f, 1.0f, 0.025f, 10000.0f) == AvPxFilm_Thick(1000.0f, 1.0f, 0.025f, 10000.0f) &&
	      Near(AvPxFilm_ThickAt(100000.0f, 3000.0f, 1.0f, 1.0f, 0.025f, 10000.0f), AvPxFilm_ThrowThick(100000.0f, 3000.0f, 10000.0f), 0.0001f),
	      "the water's thickness there is the film's while it clings and the thrown sheet's as it springs");

	{
		// a sheet never folds back on itself: the further down, the further out, at every flow
		int folds = 0;

		for (float flow = 1.0f; flow <= 2.0e7f; flow *= 2.3f)
		{
			float last = AvPxFilm_StandsOut(flow, 0.0f, 1.0f, 1.0f, 0.025f, 10000.0f);

			for (float fall = 50.0f; fall <= 30000.0f; fall *= 1.5f)
			{
				float const here = AvPxFilm_StandsOut(flow, fall, 1.0f, 1.0f, 0.025f, 10000.0f);

				folds += here < last ? 1 : 0;
				last = here;
			}
		}

		Check(folds == 0, "at every flow a corner further down its fall stands no nearer the wall than the one above it");
	}

	if (checksFailed)
	{
		printf("SOME CHECKS FAILED: %d\n", checksFailed);
		return 1;
	}

	printf("All %d checks passed\n", checksRun);
	return 0;
}
