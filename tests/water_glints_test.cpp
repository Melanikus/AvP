// water_glints_test.cpp: THE LIGHTS THAT GLINT ON THE CARD'S WATER, the choosing (avpx/game/weather-water/water_glints.h). Written 2026-12-23 for the AvP port.
// Tried: none; one; the nearest four of six, nearest first; a light's colour times its strength; numbers held to 0..1; lights with no strength or with a number
// that is none passed over; an eye that is no number; no list.
//
// Each check prints "ok" or "FAILED"; the last line says "<n> checks, <m> failed", and the test gives back 1 when any failed.

#include <stdio.h>

#include <limits>
#include <string>

// Windows' own headers define these two words away to nothing, and the game reads them before this header: so does this test, or a name in the header that is
// one of them compiles here and nowhere else (it did once)
#define far
#define near

#include "water_glints.h"

static int checks = 0, checksFailed = 0;

static void Check(bool ok, std::string const &what)
{
	checks++;
	checksFailed += ok ? 0 : 1;
	printf("  %s  %s\n", ok ? "ok    " : "FAILED", what.c_str());
}

static bool Near(double a, double b)
{
	return fabs(a - b) < 1e-4;
}

int main()
{
	double const none = std::numeric_limits<double>::quiet_NaN();
	AvPxWaterGlint out[kAvPxWaterMostGlints] = {};

	printf("The lights that glint on the water\n");
	Check(AvPxWaterGlints_Choose(nullptr, 3, 0, 0, 0, out) == 0, "no list: none");

	AvPxWaterGlintLight const one[1] = { { 1000.0, -500.0, 2000.0, 0.5, 1.0, 0.8, 1.0 } };

	Check(AvPxWaterGlints_Choose(one, 0, 0, 0, 0, out) == 0 && AvPxWaterGlints_Choose(one, -4, 0, 0, 0, out) == 0, "a list of none, or of fewer than none: none");
	Check(AvPxWaterGlints_Choose(one, 1, 0, 0, 0, out) == 1 && Near(out[0].x, 1000.0) && Near(out[0].y, -500.0) && Near(out[0].z, 2000.0) && Near(out[0].reach, kAvPxWaterGlintReach),
		"one flare: chosen, at its own place, with the glint's reach");
	Check(Near(out[0].r, 0.5) && Near(out[0].g, 0.4) && Near(out[0].b, 0.5), "its colour times its strength");

	// six lights along x, their distances from an eye at the middle 3000, 1000, 5000, 2000, 6000, 4000
	AvPxWaterGlintLight const six[6] = { { 3000, 0, 0, 1, 1, 0, 0 }, { 1000, 0, 0, 1, 0, 1, 0 }, { 5000, 0, 0, 1, 0, 0, 1 }, { -2000, 0, 0, 1, 1, 1, 0 }, { 6000, 0, 0, 1, 1, 1, 1 }, { 0, 4000, 0, 1, 0, 1, 1 } };

	Check(AvPxWaterGlints_Choose(six, 6, 0, 0, 0, out) == kAvPxWaterMostGlints, "six lights: four are chosen");
	Check(Near(out[0].x, 1000.0) && Near(out[1].x, -2000.0) && Near(out[2].x, 3000.0) && Near(out[3].y, 4000.0), "the four nearest the eye, the nearest first");
	Check(AvPxWaterGlints_Choose(six, 6, 6000, 0, 0, out) == 4 && Near(out[0].x, 6000.0) && Near(out[1].x, 5000.0) && Near(out[2].x, 3000.0) && Near(out[3].x, 1000.0), "and from another eye, the four nearest that one");

	printf("\nNumbers that can't be real\n");
	AvPxWaterGlintLight const odd[6] = { { none, 0, 0, 1, 1, 1, 1 }, { 100, 0, 0, 0.0, 1, 1, 1 }, { 200, 0, 0, -3.0, 1, 1, 1 }, { 300, 0, 0, 1, none, 1, 1 },
		{ 400, 0, 0, 9.0, 7.0, -2.0, 0.5 }, { 1e300, 0, 0, 1, 1, 1, 1 } };

	Check(AvPxWaterGlints_Choose(odd, 6, 0, 0, 0, out) == 1 && Near(out[0].x, 400.0), "a place or a colour that is no number, no strength, a strength under none, a place past any world: each passed over");
	Check(Near(out[0].r, 1.0) && Near(out[0].g, 0.0) && Near(out[0].b, 0.5), "a strength and a colour past 1 are held to 1, a colour under 0 to 0");
	Check(AvPxWaterGlints_Choose(six, 6, none, 0, 0, out) == 0 && AvPxWaterGlints_Choose(six, 6, 0, std::numeric_limits<double>::infinity(), 0, out) == 0, "an eye that is no number, or without end: none");

	AvPxWaterGlintLight many[kAvPxWaterGlintsLookedAt + 1];

	for (int i = 0; i <= kAvPxWaterGlintsLookedAt; i++)
	{
		AvPxWaterGlintLight const farOff = { 1000000.0 - (double)i, 0, 0, 1, 1, 1, 1 };
		many[i] = farOff;
	}

	many[kAvPxWaterGlintsLookedAt].x = 1.0;   // the nearest of all, one past what is looked at

	Check(AvPxWaterGlints_Choose(many, kAvPxWaterGlintsLookedAt + 1, 0, 0, 0, out) == 4 && out[0].x > 100.0f, "past the most looked at, a light is not looked at, however near");

	printf("\n%d checks, %d failed\n", checks, checksFailed);
	return checksFailed ? 1 : 0;
}
