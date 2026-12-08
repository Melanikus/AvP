// eclipse_test.cpp: THE ECLIPSE'S SUMS (3dc/eclipse_sums.h), tried with no game running. Written 2026-12-08 for the AvP port (star system
// slice 4: a body in front of a star system's sun, asked for that day with pictures of real eclipses). Each row says what it asks.
//
// WHAT THIS CAN'T TEST: how an eclipse looks. The body's pass (shaders/lightSkyBody.psh) and the frame it reads (3dc/pixel_lights.cpp)
// are proved by films measured in pixels (the eclipse proof's runs, AvP-docs); shader_test compiles the shader and counts its slots.

#include <math.h>
#include <stdio.h>

#include <limits>
#include <string>

#include "eclipse_sums.h"

static int checksDone = 0;
static int checksFailed = 0;

static void Check(bool good, const std::string &what)
{
	checksDone++;
	printf("  %s  %s\n", good ? "ok" : "FAILED", what.c_str());

	if (!good)
	{
		checksFailed++;
	}
}

static bool Near(double a, double b)
{
	return fabs(a - b) <= 1e-6 * (fabs(a) + fabs(b) + 1.0);
}

static double const kNotANumber = std::numeric_limits<double>::quiet_NaN();

// HOW WIDE A BODY IS DRAWN: a star by the square root of its width, as the sun's disc is, to the middle of its soft edge; a planet or a moon
// at its true width
static void DrawnWidths()
{
	double const ours = 2.0 * 1.65 * (double)SunSums::DiscDrawnFor(1.0f);

	Check(Near(EclipseSums::DrawnWidth(StarSystem::kOurSunDegrees, true, 1.0f), ours), "a star our sun's width is drawn as the sun's disc is");

	double const red = EclipseSums::DrawnWidth(4.0, true, 1.0f);

	Check(Near(red, 2.0 * 1.65 * (double)SunSums::DiscDrawnFor((float)(4.0 / StarSystem::kOurSunDegrees))),
		  "a red giant 4 degrees across is drawn by the square root of its width");
	Check(red < 4.0 * 1.65 && red > 4.0, "so it is drawn wider than it is, but less than in step with its width");
	Check(Near(EclipseSums::DrawnWidth(7.5, false, 1.0f), 7.5), "a planet is drawn at its true width");
	Check(EclipseSums::DrawnWidth(4.0, true, 2.0f) > red, "under a lattice that brings the world closer, a star is drawn wider");
	Check(Near(EclipseSums::DrawnWidth(1e-9, true, 1.0f), 2.0 * 1.65 * (double)SunSums::kSmallestDisc), "a star too small to see is drawn at the smallest disc");
	Check(Near(EclipseSums::DrawnWidth(1e9, true, 1.0f), 2.0 * 1.65 * (double)SunSums::kWidestDisc), "a star wider than the widest disc is held to it");
	Check(Near(EclipseSums::DrawnWidth(kNotANumber, true, 1.0f), 2.0 * 1.65 * (double)SunSums::kSmallestDisc),
		  "hostile: a star whose width is not a number is drawn at the smallest disc");
}

// THE CORONA AND THE DIAMOND RING, from how much of the sun's drawn disc is covered, and only for a body that can cover it whole
static void CoronaAndRing()
{
	Check(EclipseSums::CoronaStrength(0.97, true) == 0.0f, "no corona before the cover reaches 98%");
	Check(Near(EclipseSums::CoronaStrength(0.99, true), 0.5), "the corona half shown at 99%");
	Check(EclipseSums::CoronaStrength(1.0, true) == 1.0f, "the whole corona at totality");
	Check(EclipseSums::CoronaStrength(1.0, false) == 0.0f, "an annular eclipse (a body narrower than the star) has no corona");
	Check(EclipseSums::RingStrength(0.89, true) == 0.0f, "no diamond ring before 90%");
	Check(EclipseSums::RingStrength(0.98, true) == 1.0f, "the whole diamond ring between 97.5% and 99%");
	Check(EclipseSums::RingStrength(1.0, true) == 0.0f, "the diamond ring gone at totality, which is the corona's");
	Check(EclipseSums::RingStrength(0.98, false) == 0.0f, "an annular eclipse has no diamond ring");
	Check(EclipseSums::CoronaStrength(kNotANumber, true) == 0.0f && EclipseSums::RingStrength(kNotANumber, true) == 0.0f,
		  "hostile: a cover that is not a number shows neither");
}

// THE SUN'S OWN GLOW, kept while the cover is small and handed over to the glare round the crescent by 15%
static void GlowKept()
{
	Check(EclipseSums::GlowKept(0.0) == 1.0f, "the whole glow with nothing covered");
	Check(Near(EclipseSums::GlowKept(0.075), 0.5), "half of it at 7.5%");
	Check(EclipseSums::GlowKept(0.15) == 0.0f && EclipseSums::GlowKept(1.0) == 0.0f, "none from 15% on");
	Check(EclipseSums::GlowKept(kNotANumber) == 1.0f, "hostile: a cover that is not a number keeps the glow, as nothing covered");
}

// THE STARS' LIGHT LEFT: the share of all their light on the map left uncovered, and the colour that light mixes to
static void LightLeft()
{
	int const colours[2][3] = { { 255, 80, 40 }, { 130, 165, 255 } };
	double const light[2] = { 1.0, 1.0 };
	double const redCovered[2] = { 1.0, 0.0 };
	EclipseSums::LightLeft left = EclipseSums::StarsLightLeft(light, redCovered, colours, 2);

	Check(Near(left.share, 0.5), "two suns of equal light, one wholly covered: half the light left");
	Check(left.colour[0] == 130 && left.colour[1] == 165 && left.colour[2] == 255, "and that light's colour is the uncovered star's");

	double const noneCovered[2] = { 0.0, 0.0 };

	left = EclipseSums::StarsLightLeft(light, noneCovered, colours, 2);
	Check(Near(left.share, 1.0), "nothing covered: all the light left");
	Check(left.colour[0] == 255 && left.colour[1] == 162 && left.colour[2] == 195, "and the colour is the two mixed, its brightest part at 255");

	double const allCovered[2] = { 1.0, 1.0 };

	left = EclipseSums::StarsLightLeft(light, allCovered, colours, 2);
	Check(Near(left.share, 0.0), "both covered: no light left");

	double const dark[2] = { 0.0, 0.0 };

	left = EclipseSums::StarsLightLeft(dark, redCovered, colours, 2);
	Check(Near(left.share, 1.0), "stars giving the map no light (both under the horizon): nothing to take, all of it left");

	left = EclipseSums::StarsLightLeft(light, redCovered, colours, 0);
	Check(Near(left.share, 1.0), "no stars at all: all of it left");

	double const hostile[2] = { kNotANumber, 2.0 };

	left = EclipseSums::StarsLightLeft(light, hostile, colours, 2);
	Check(Near(left.share, 0.5), "hostile: a cover that is not a number counts as nothing covered, one over 1 as all of it");

	double const hostileLight[2] = { kNotANumber, -1.0 };

	left = EclipseSums::StarsLightLeft(hostileLight, noneCovered, colours, 2);
	Check(Near(left.share, 1.0), "hostile: a light that is not a number, or under 0, counts as none");
}

// A BODY HIDES THE LEVEL'S STARS BEHIND ITS DISC: every star of the night sky is farther than any body, so a star whose way is within the
// body's drawn half-width of the way to the body is behind it, and is not drawn
static void WayOff(double degrees, float length, float *way)
{
	double const off = degrees * 3.14159265358979 / 180.0;

	way[0] = (float)sin(off) * length;
	way[1] = 0.0f;
	way[2] = (float)cos(off) * length;
}

static void HidesTheStar()
{
	float const body[3] = { 0.0f, 0.0f, 1.0f };
	float star[3];

	WayOff(4.0, 1.0f, star);
	Check(EclipseSums::HidesTheStar(star, body, 5.0), "a star 4 degrees from a body's middle, inside its drawn half-width of 5, is hidden");
	WayOff(6.0, 1.0f, star);
	Check(!EclipseSums::HidesTheStar(star, body, 5.0), "one 6 degrees from it, past its edge, is not");
	WayOff(4.0, 65536.0f, star);
	Check(EclipseSums::HidesTheStar(star, body, 5.0), "a way of any length counts by its direction (the starfield's are 65536 long)");

	float const farBody[3] = { 0.0f, 0.0f, 3.0f };

	WayOff(4.0, 1.0f, star);
	Check(EclipseSums::HidesTheStar(star, farBody, 5.0), "and so does the body's");
	WayOff(180.0, 1.0f, star);
	Check(!EclipseSums::HidesTheStar(star, body, 5.0), "a star on the other side of the sky is not hidden");
	WayOff(0.0, 1.0f, star);
	Check(!EclipseSums::HidesTheStar(star, body, 0.0), "a body with no width hides nothing");

	float const notANumber[3] = { (float)kNotANumber, 0.0f, 1.0f };
	float const none[3] = { 0.0f, 0.0f, 0.0f };

	Check(!EclipseSums::HidesTheStar(notANumber, body, 5.0) && !EclipseSums::HidesTheStar(star, notANumber, 5.0),
		  "hostile: a way with a part that is not a number hides nothing");
	Check(!EclipseSums::HidesTheStar(none, body, 5.0) && !EclipseSums::HidesTheStar(star, none, 5.0), "hostile: a way of no length hides nothing");
	Check(!EclipseSums::HidesTheStar(star, body, kNotANumber) && !EclipseSums::HidesTheStar(star, body, -5.0),
		  "hostile: a half-width that is not a number, or under 0, hides nothing");
	Check(!EclipseSums::HidesTheStar(0, body, 5.0) && !EclipseSums::HidesTheStar(star, 0, 5.0), "hostile: no way at all hides nothing");
}

// A BLACK HOLE HAS NO ECLIPSE: the cover of the sun as the eclipse uses it is the cover worked out, held to 0 to 1, and none at all under
// a black hole, whose shadow is no disc of light to cover
static void BlackHoleHasNoEclipse()
{
	Check(Near(EclipseSums::SunCoverShown(0.42, false), 0.42), "a star 42% covered is 42% covered");
	Check(EclipseSums::SunCoverShown(0.42, true) == 0.0, "a black hole a body crosses is covered by none: no glare, corona or ring round it");
	Check(EclipseSums::SunCoverShown(1.0, true) == 0.0, "not even wholly");
	Check(EclipseSums::SunCoverShown(1.5, false) == 1.0 && EclipseSums::SunCoverShown(-0.2, false) == 0.0, "a cover past 1 is held to 1, one under 0 to 0");
	Check(EclipseSums::SunCoverShown(kNotANumber, false) == 0.0, "hostile: a cover that is not a number is none");
}

int main()
{
	DrawnWidths();
	CoronaAndRing();
	GlowKept();
	LightLeft();
	HidesTheStar();
	BlackHoleHasNoEclipse();

	printf("%d checks, %d failed\n", checksDone, checksFailed);
	return checksFailed ? 1 : 0;
}
