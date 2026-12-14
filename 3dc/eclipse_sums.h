// eclipse_sums.h: THE ECLIPSE'S SUMS, for a body in front of a star system's sun (star system slice 4; asked for 2026-12-08 with pictures
// of real eclipses, written that day for the AvP port). Plain sums with nothing of the renderer or the game, so tests/eclipse_test.cpp tries
// them with no game running; 3dc/sun_light.cpp uses them every frame, and shaders/lightSkyBody.psh draws what they give.
//
// WHAT AN ECLIPSE IS HERE. A body nearer than a star hides the part of the star's disc it covers ON THE SCREEN: the star's disc is drawn
// wider than it is (by the square root of its width, DrawnWidth), a planet or a moon at its true width, and the cover is measured on those
// drawn discs (StarSystem::SunCovered given the drawn widths). So the bright sliver at the body's edge and the light on the map always agree,
// and a total eclipse is when the drawn body covers the drawn disc. The star is never drawn black: the body's face is drawn over it.

#pragma once

#include "star_system.h"
#include "sun_light.h"

namespace EclipseSums
{
	// 0 at from or under, 1 at to or over, and a smooth curve between (as a shader's smoothstep). A number that is not a number gives 0
	inline double SmoothBetween(double from, double to, double x)
	{
		double const t = (x - from) / (to - from);
		double const held = (t > 0.0) ? ((t < 1.0) ? t : 1.0) : 0.0;

		return held * held * (3.0 - 2.0 * held);
	}

	// HOW WIDE A BODY IS DRAWN, in degrees, from its true width. A star as the sun's disc is: by the square root of its true width
	// (SunSums::DiscDrawnFor), from under a lattice wider by how much closer the world sits (closer: SunSums::CloserUnderThickness, 1 under
	// no lattice), never under kSmallestDisc or over kWidestDisc of ours, and to the middle of its soft edge, 1.65 times that each side
	// (lightSun.psh's disc reaches 1.5 to 1.8). A planet or a moon at its true width. A star whose width is not a number gets the smallest
	inline double DrawnWidth(double trueWidth, bool star, float closer)
	{
		if (!star)
		{
			return trueWidth;
		}

		float const curved = SunSums::DiscDrawnFor((float)(trueWidth / StarSystem::kOurSunDegrees) * closer);
		float const drawn = !(curved > SunSums::kSmallestDisc) ? SunSums::kSmallestDisc : (curved > SunSums::kWidestDisc) ? SunSums::kWidestDisc : curved;

		return 2.0 * 1.65 * (double)drawn;
	}

	// THE CORONA: shown as the cover reaches the whole drawn disc, from 98%, and only for a body at least as wide as the star as drawn
	// (coversWhole): a narrower one never covers it whole, an annular eclipse, with a ring of the star round it and no corona. Picked
	inline float CoronaStrength(double cover, bool coversWhole)
	{
		return coversWhole ? (float)SmoothBetween(0.98, 1.0, cover) : 0.0f;
	}

	// THE DIAMOND RING: the last point of the disc's edge flares as the cover nears the whole, from 90%, whole from 97.5% to 99%, and gone at
	// the whole, the corona's moment; the same each way. None in an annular eclipse. Picked
	inline float RingStrength(double cover, bool coversWhole)
	{
		return coversWhole ? (float)(SmoothBetween(0.90, 0.975, cover) * (1.0 - SmoothBetween(0.99, 1.0, cover))) : 0.0f;
	}

	// THE SUN'S OWN GLOW round its middle, kept while the cover is small and gone by 15%, where the glare round what is left of the disc has
	// taken over (lightSkyBody.psh, THE GLARE). A cover that is not a number keeps it, as nothing covered. Picked
	inline float GlowKept(double cover)
	{
		return 1.0f - (float)SmoothBetween(0.0, 0.15, cover);
	}

	// A BLACK HOLE HAS NO ECLIPSE (2026-12-08: under a hole for a sun, the glare round a body crossing it lit the hole's black shadow). A
	// hole's shadow is no disc of light to cover, and a hole gives no light to take. So the cover of the sun as the eclipse uses it (the
	// light, the sky, the glare, the corona and the ring) is the cover worked out (StarSystem::SunCovered) held to 0 to 1, none for one
	// that is not a number, and none at all under a black hole
	inline double SunCoverShown(double cover, bool sunIsAHole)
	{
		return (!sunIsAHole && cover > 0.0) ? ((cover < 1.0) ? cover : 1.0) : 0.0;
	}

	// THE BODY THAT GETS THE ECLIPSE'S LOOK (2026-12-08). The look (lightSkyEclipse.psh: the corona, the chromosphere, the diamond ring, the
	// glare and the sky under the body) is drawn by its own pass, and its full numbers (c19, c20) go to one body: of the bodies on the sky,
	// the one nearer than the sun whose disc as it covers reaches the sun's drawn disc (their half widths added), with its middle nearest the
	// sun's. Each body as the sky's list has it (StarSystem::SkyAt, the farthest first): how far its middle is from the sun's, in degrees;
	// how wide it covers, in degrees (as it is drawn, and 0 for one that covers nothing, as a star system's pulsar); how far off it is, in
	// km. On a tie the first in the list wins, the farther, and the list's order is the same every frame, so the pick is too. sunAt is the
	// sun's own place in the list, sunWidth its drawn width and sunKm its distance. -1 for none. A body whose numbers are not numbers, or
	// endless, is passed over; a sun whose are, or one outside the list, gives none
	struct CoverCandidate
	{
		double apart;
		double coverWidth;
		double distanceKm;
	};

	inline int CoveringBody(const CoverCandidate *bodies, int count, int sunAt, double sunWidth, double sunKm)
	{
		if (!bodies || sunAt < 0 || sunAt >= count || !(sunWidth > 0.0 && sunWidth < 1e30) || !(sunKm > 0.0 && sunKm < 1e300))
		{
			return -1;
		}

		int best = -1;

		for (int which = 0; which < count; which++)
		{
			CoverCandidate const &body = bodies[which];
			// every test written so a number that isn't one fails it
			bool const reaches = which != sunAt && body.distanceKm < sunKm && body.coverWidth > 0.0 && body.coverWidth < 1e30 && body.apart >= 0.0 &&
				body.apart < (body.coverWidth + sunWidth) / 2.0;

			if (reaches && (best < 0 || body.apart < bodies[best].apart))
			{
				best = which;
			}
		}

		return best;
	}

	// THE LOOK'S PASS AFTER EVERY BODY ON THE SUN'S DISC (2026-12-08, a review on the card). The sky on a body's face over the sun's disc
	// (underBody) is drawn by the look's pass, so the pass follows the body covering the sun most (coversMost), and every other body in front
	// of the sun (inFrontOfSun: the sun's disc is in its numbers) whose drawn disc reaches the sun's: their middles apart, in degrees, under
	// the body's drawn half-width and the sun's reach as drawn (to where its disc's soft edge starts) added. For any but the covering-most
	// body the look's numbers are 0, so the pass adds only that sky, as the one pass did; where the two discs can't share a pixel it would add
	// nothing and isn't drawn. Numbers that are not numbers, or endless, draw it: it never adds more than the one pass did
	inline bool LookPassAfter(bool coversMost, bool inFrontOfSun, double apart, double bodyHalf, double sunReach)
	{
		if (coversMost)
		{
			return true;
		}

		if (!inFrontOfSun)
		{
			return false;
		}

		bool const real = apart > -1e300 && apart < 1e300 && bodyHalf > -1e300 && bodyHalf < 1e300 && sunReach > -1e300 && sunReach < 1e300;

		return !real || apart < bodyHalf + sunReach;
	}

	// THE STARS' LIGHT LEFT: for count stars, each one's light on the map now (light: its share of the sun's, times what of its rays reach
	// the map) and how much of it is covered (0 to 1), and its own colour. Gives the share of all their light left uncovered (1 when they give
	// none: nothing to take), which the level's sky keeps, and the colour that light mixes to, its brightest part at 255 (0s for none).
	// A light that is not a number, under 0 or past any real one (1e30) counts as none; a cover that is not a number as nothing covered, one over 1 as all of it
	struct LightLeft
	{
		double share;
		int colour[3];
	};

	inline LightLeft StarsLightLeft(const double *light, const double *covered, const int (*colours)[3], int count)
	{
		LightLeft left = { 1.0, { 0, 0, 0 } };
		double all = 0.0, kept = 0.0, mixed[3] = { 0.0, 0.0, 0.0 };

		for (int which = 0; which < count && light && covered && colours; which++)
		{
			double const one = (light[which] > 0.0 && light[which] < 1e30) ? light[which] : 0.0;
			double const part = (covered[which] > 0.0) ? ((covered[which] < 1.0) ? covered[which] : 1.0) : 0.0;
			double const lit = one * (1.0 - part);

			all += one;
			kept += lit;

			for (int c = 0; c < 3; c++)
			{
				mixed[c] += lit * (double)colours[which][c];
			}
		}

		left.share = (all > 0.0) ? kept / all : 1.0;

		double const brightest = (mixed[0] > mixed[1]) ? ((mixed[0] > mixed[2]) ? mixed[0] : mixed[2]) : ((mixed[1] > mixed[2]) ? mixed[1] : mixed[2]);

		for (int c = 0; c < 3 && brightest > 0.0; c++)
		{
			left.colour[c] = (int)(mixed[c] / brightest * 255.0 + 0.5);
		}

		return left;
	}

	// THE NIGHT SKY'S STARS COME OUT BEHIND A BODY, AND AT DUSK, BY ONE SUM (added 2026-12-14 for the AvP port). Asked that day, relayed by
	// the lead, in his words: "Change this to only happen when it's 100% covered and the star is within 80% of the planet's area so a fast
	// moving moon won't "flash" stars", then "Maybe it should be more 10%? ... I don't want stars to "flash" on a lunar eclipse, this is for
	// when the planet moon is much much larger than the the sun, same goes for us being in a moon behind a planet right (slighty after
	// sunset the stars start showing, this is the same concept)", and "light from the sun* is an inverse function of the star's brightness".
	// What the sums below make of that is OURS (the lead's reading and ours, 2026-12-14), each part named where it is written:
	// - a star counts as behind a body only when its drawn disc is whole inside the body's drawn disc (his "100% covered"), and only when
	//   the star's drawn area is a tenth of the body's or less (kStarsOutGate, his "10%"; drawn sizes, not true ones, the lead's pick:
	//   "apparent size" is what is drawn). So a moon about the sun's size never brings the stars out, however exactly it covers it;
	// - how far in it is, its depth, is measured in the body's own drawn radius, from 0 at the body's edge (ours, the lead's: so it scales
	//   with any pair, a small moon or a huge giant), and the stars are all out at kStarsOutDeepest of the radius deep (ours);
	// - the sunset and the eclipse are one sum: the light left in the sky (the dusk's light, SunSums::Twilight, times the stars' light the
	//   covers that count leave) gives how much of the stars show (StarsShownFor), as the inverse of that light. All of them show where the
	//   dusk has lost as many decades as it has 3 degrees under (StarsFullDecades; the lead's pick of a fade "from 0 at the edge to full at
	//   3 degrees deep", which made the old step at 3 degrees under a fade)
	double const kStarsOutGate = 0.1;      // the star's drawn area to the body's, at most (his "10%")
	double const kStarsOutDeepest = 0.5;   // how deep, in the body's drawn radius, the cover alone takes the stars all the way out (ours)

	// How many decades of light the dusk has lost where all the stars show: 3 degrees under, half way to night (ours; about 1.3)
	inline double StarsFullDecades()
	{
		return -log10((double)SunSums::Twilight(-SunSums::kTwilightEnds * 0.5f));
	}

	// How deep a star is behind a body that counts for the stars, in the body's drawn radius, 0 at its edge to 1 at its middle; -1 when it
	// does not count: the star's drawn disc is not whole inside the body's, its drawn area is more than kStarsOutGate of the body's, or any
	// number is not a number or out of its range. apart is the angle between their middles; starHalf and bodyHalf their drawn half-widths,
	// all in the same unit
	inline double StarsOutDepth(double apart, double starHalf, double bodyHalf)
	{
		if (!(bodyHalf > 0.0 && bodyHalf < 1e30) || !(starHalf >= 0.0) || !(apart >= 0.0))
		{
			return -1.0;
		}

		double const ratio = starHalf / bodyHalf;

		if (!(ratio * ratio <= kStarsOutGate))
		{
			return -1.0;
		}

		double const depth = (bodyHalf - (apart + starHalf)) / bodyHalf;

		return (depth >= 0.0) ? depth : -1.0;
	}

	// The share of a star's light the stars' rule counts as left behind that cover: all of it for a cover that does not count (a depth
	// under 0, or not a number), and less the deeper it is, by fullDecades decades at kStarsOutDeepest of the radius deep and no more, so
	// the cover alone fades the stars in as the dusk does (the same decades over the same smoothstep in StarsShownFor)
	inline double StarsOutLightLeft(double depthInRadii, double fullDecades)
	{
		if (!(depthInRadii >= 0.0) || !(fullDecades > 0.0 && fullDecades < 1e30))
		{
			return 1.0;
		}

		double const part = depthInRadii / kStarsOutDeepest;

		return pow(10.0, -fullDecades * ((part < 1.0) ? part : 1.0));
	}

	// How much of the night sky's stars show, 0 to 1, for the light left in the sky (1 for the full day): none by day, all of them where
	// fullDecades decades are lost, on a smoothstep between. None or less light shows them all; a light that is not a number shows none
	inline double StarsShownFor(double light, double fullDecades)
	{
		if (!(light > 0.0))
		{
			return (light == light) ? 1.0 : 0.0;
		}

		return SmoothBetween(0.0, fullDecades, -log10(light));
	}

	// A BODY HIDES A STAR OF THE LEVEL'S NIGHT SKY BEHIND IT: every one of those stars is farther than any body, so one whose way from the
	// eye is within the body's drawn half-width (degrees) of the way to the body is behind its disc. Each way in the game's world, of any
	// length: only its direction counts. A way of no length or with a part that is not a number, no way at all, or a half-width that is
	// not a number, 0 or less, or past a half turn hides nothing, so the star is drawn
	inline bool HidesTheStar(const float *starWay, const float *bodyWay, double halfDegrees)
	{
		if (!starWay || !bodyWay || !(halfDegrees > 0.0 && halfDegrees < 180.0))
		{
			return false;
		}

		double const along = (double)starWay[0] * bodyWay[0] + (double)starWay[1] * bodyWay[1] + (double)starWay[2] * bodyWay[2];
		double const starLong = (double)starWay[0] * starWay[0] + (double)starWay[1] * starWay[1] + (double)starWay[2] * starWay[2];
		double const bodyLong = (double)bodyWay[0] * bodyWay[0] + (double)bodyWay[1] * bodyWay[1] + (double)bodyWay[2] * bodyWay[2];
		double const lengths = sqrt(starLong * bodyLong);

		// a length that is not a number fails the first test, and an along that is not a number the last
		return lengths > 0.0 && lengths < 1e300 && along / lengths > cos(halfDegrees * 3.14159265358979 / 180.0);
	}
}
