// eclipse_test.cpp: THE ECLIPSE'S SUMS (avpx/game/weather-water/eclipse_sums.h), tried with no game running. Written 2026-12-08 for the AvP port (star system
// slice 4: a body in front of a star system's sun, asked for that day with pictures of real eclipses). Each row says what it asks.
//
// WHAT THIS CAN'T TEST: how an eclipse looks. The body's pass (avpx/shaders/hlsl/lightSkyBody.psh) and the frame it reads (avpx/renderer/direct3d9/pixel_lights.cpp)
// are proved by films measured in pixels (the eclipse proof's runs, AvP-docs); shader_test compiles the shader and counts its slots.

#include <math.h>
#include <stdio.h>
#include <string.h>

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

// THE BODY THAT GETS THE ECLIPSE'S LOOK, drawn by its own pass once a frame: of the bodies on the sky, the one nearer than the sun whose
// disc as it covers reaches the sun's drawn disc, with its middle nearest the sun's; on a tie the first in the list, the same every time;
// none for a body that covers nothing (the pulsar, 0 wide as a coverer) or numbers that are not real ones
static double const kInfinite = std::numeric_limits<double>::infinity();

static void CoveringBody()
{
	// the sun is the first in each list: 6 degrees wide as drawn, a billion km off. Each row: how far its middle is from the sun's
	// (degrees), how wide it covers, how far off it is (km)
	double const sunWidth = 6.0, sunKm = 1.0e9;
	EclipseSums::CoverCandidate const one[2] = { { 0.0, 6.0, sunKm }, { 2.0, 7.5, 1.0e6 } };
	EclipseSums::CoverCandidate const farther[2] = { { 0.0, 6.0, sunKm }, { 2.0, 7.5, 2.0e9 } };
	EclipseSums::CoverCandidate const clear[2] = { { 0.0, 6.0, sunKm }, { 6.8, 7.5, 1.0e6 } };
	EclipseSums::CoverCandidate const two[3] = { { 0.0, 6.0, sunKm }, { 3.0, 7.5, 5.0e6 }, { 1.0, 0.5, 1.0e5 } };
	EclipseSums::CoverCandidate const tie[3] = { { 0.0, 6.0, sunKm }, { 1.5, 7.5, 5.0e6 }, { 1.5, 7.5, 1.0e6 } };
	EclipseSums::CoverCandidate const pulsar[2] = { { 0.0, 6.0, sunKm }, { 0.0, 0.0, 1.0e6 } };

	Check(EclipseSums::CoveringBody(one, 2, 0, sunWidth, sunKm) == 1, "a body nearer than the sun whose disc reaches the sun's gets the eclipse's look");
	Check(EclipseSums::CoveringBody(farther, 2, 0, sunWidth, sunKm) == -1, "one farther than the sun doesn't");
	Check(EclipseSums::CoveringBody(clear, 2, 0, sunWidth, sunKm) == -1, "nor one whose disc doesn't reach the sun's (6.8 degrees apart, 6.75 reach)");
	Check(EclipseSums::CoveringBody(two, 3, 0, sunWidth, sunKm) == 2, "of two that reach it, the one whose middle is nearest the sun's, however small");

	int const first = EclipseSums::CoveringBody(tie, 3, 0, sunWidth, sunKm);

	Check(first == 1 && EclipseSums::CoveringBody(tie, 3, 0, sunWidth, sunKm) == first,
		  "on a tie, the first in the list (the farther: the sky's list is the farthest first), the same every frame");
	Check(EclipseSums::CoveringBody(pulsar, 2, 0, sunWidth, sunKm) == -1, "the pulsar, 0 wide as a coverer, never gets it, even dead in front of the sun");
	Check(EclipseSums::CoveringBody(one, 2, 1, sunWidth, sunKm) == -1, "the sun itself never: with the body counted as the sun, nothing is in front");

	EclipseSums::CoverCandidate const notApart[2] = { { 0.0, 6.0, sunKm }, { kNotANumber, 7.5, 1.0e6 } };
	EclipseSums::CoverCandidate const notWide[2] = { { 0.0, 6.0, sunKm }, { 2.0, kNotANumber, 1.0e6 } };
	EclipseSums::CoverCandidate const notOff[2] = { { 0.0, 6.0, sunKm }, { 2.0, 7.5, kNotANumber } };
	EclipseSums::CoverCandidate const endlessApart[2] = { { 0.0, 6.0, sunKm }, { kInfinite, 7.5, 1.0e6 } };
	EclipseSums::CoverCandidate const endlessWide[2] = { { 0.0, 6.0, sunKm }, { 2.0, kInfinite, 1.0e6 } };
	EclipseSums::CoverCandidate const beside[3] = { { 0.0, 6.0, sunKm }, { kNotANumber, kInfinite, kNotANumber }, { 2.0, 7.5, 1.0e6 } };

	Check(EclipseSums::CoveringBody(notApart, 2, 0, sunWidth, sunKm) == -1 && EclipseSums::CoveringBody(notWide, 2, 0, sunWidth, sunKm) == -1 &&
			EclipseSums::CoveringBody(notOff, 2, 0, sunWidth, sunKm) == -1,
		  "hostile: a body whose distance from the sun, width or distance off is not a number is passed over");
	Check(EclipseSums::CoveringBody(endlessApart, 2, 0, sunWidth, sunKm) == -1 && EclipseSums::CoveringBody(endlessWide, 2, 0, sunWidth, sunKm) == -1,
		  "hostile: an endless distance from the sun or an endless width is passed over");
	Check(EclipseSums::CoveringBody(beside, 3, 0, sunWidth, sunKm) == 2, "hostile: and a real body beside such a one still gets it");
	Check(EclipseSums::CoveringBody(one, 2, 0, kNotANumber, sunKm) == -1 && EclipseSums::CoveringBody(one, 2, 0, kInfinite, sunKm) == -1 &&
			EclipseSums::CoveringBody(one, 2, 0, 0.0, sunKm) == -1 && EclipseSums::CoveringBody(one, 2, 0, sunWidth, kNotANumber) == -1,
		  "hostile: a sun whose width is not a number, endless or none, or whose distance is not a number, gives no body the look");
	Check(EclipseSums::CoveringBody(one, 2, 2, sunWidth, sunKm) == -1 && EclipseSums::CoveringBody(one, 2, -1, sunWidth, sunKm) == -1 &&
			EclipseSums::CoveringBody(0, 2, 0, sunWidth, sunKm) == -1 && EclipseSums::CoveringBody(one, -1, 0, sunWidth, sunKm) == -1,
		  "hostile: a sun out of the list, no list, or a count under 0 gives none");
}

// THE LOOK'S PASS AFTER EVERY BODY ON THE SUN'S DISC: the sky on a body's face over the sun's disc (underBody) is drawn by the look's pass, so
// it follows the body covering the sun most, and every other body in front of the sun whose disc reaches the sun's drawn disc. Where they
// can't share a pixel it would add nothing, and isn't drawn. Numbers that are not numbers draw it: it adds only what the one pass did
static void LookPassAfter()
{
	// a body 8 degrees wide (4 its half), the sun reaching 3 degrees from its middle as drawn
	Check(EclipseSums::LookPassAfter(true, true, 0.5, 4.0, 3.0), "the body covering the sun most has it");
	Check(EclipseSums::LookPassAfter(false, true, 5.0, 4.0, 3.0), "and so does a second body in front of the sun whose disc reaches the sun's (5 < 4 + 3)");
	Check(EclipseSums::LookPassAfter(false, true, 6.99, 4.0, 3.0), "however little: 6.99 degrees apart");
	Check(!EclipseSums::LookPassAfter(false, true, 7.0, 4.0, 3.0), "not one whose disc only touches the sun's from outside (7 = 4 + 3): no pixel is on both");
	Check(!EclipseSums::LookPassAfter(false, true, 20.0, 4.0, 3.0), "nor one in front of the sun but well clear of it");
	Check(!EclipseSums::LookPassAfter(false, false, 0.5, 4.0, 3.0), "nor one not in front of the sun (behind it, or under a black hole: no sun's disc to hide)");
	Check(EclipseSums::LookPassAfter(false, true, kNotANumber, 4.0, 3.0) && EclipseSums::LookPassAfter(false, true, 5.0, kNotANumber, 3.0) &&
			EclipseSums::LookPassAfter(false, true, 5.0, 4.0, kNotANumber),
		  "hostile: a body in front of the sun whose numbers are not numbers has it: it adds only what the one pass did");
	Check(EclipseSums::LookPassAfter(false, true, kInfinite, 4.0, kInfinite), "hostile: and endless ones too");
}

// A LIGHT THAT IS NO NUMBER shows no stars (2026-12-24), as StarsShownFor's comment says. This test is built with the game's release flags
// (/O2 /fp:fast), under which the old guard, a light compared with itself, said "a number" and showed them all
static void StarsForALightThatIsNoNumber()
{
	puts("stars for a light that is no number");
	unsigned long long const noNumberBits = 0x7FF8000000000000ull;
	double noNumber = 0.0;
	memcpy(&noNumber, &noNumberBits, sizeof(noNumber));
	volatile double const held = noNumber;
	Check(EclipseSums::StarsShownFor(held, 3.0) == 0.0, "a light that is no number shows no stars");
	Check(EclipseSums::StarsShownFor(0.0, 3.0) == 1.0, "and no light at all shows them all");
}

int main()
{
	StarsForALightThatIsNoNumber();
	DrawnWidths();
	CoronaAndRing();
	GlowKept();
	LightLeft();
	HidesTheStar();
	BlackHoleHasNoEclipse();
	CoveringBody();
	LookPassAfter();

	printf("%d checks, %d failed\n", checksDone, checksFailed);
	return checksFailed ? 1 : 0;
}
