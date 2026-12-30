// sky_ring.h: A PLANET'S RING ON THE SKY, A PROOF (added 2026-12-29 for the AvP port). Drawn by avpx/shaders/hlsl/lightSkyRing.psh inside the sky bodies' pass
// (avpx/renderer/direct3d9/pixel_lights.cpp, PixelLights_AddSkyBodies): the ring's far half before its planet's ball, so the ball hides it where it is behind,
// and its near half after, over the ball. avpx/game/weather-water/sun_light.cpp says which drawn body wears it.
//
// FOR NOW A DEVELOPER'S WORD asks for it: -dev -renderskyring=<body>,<inner>,<outer>,<density>
//   <body>     the body's place in the level's star system's list, from 0 (star_system.h); only a planet wears a ring, any other kind none;
//   <inner>    the ring's inner edge, in the planet's radii, a decimal number over 1 (the ring never touches the ball);
//   <outer>    its outer edge, over <inner> and at most kMostRadius;
//   <density>  how much of what is behind it the ring hides, 0 (none) to 255 (all), a whole number.
// It is outside input (Tao 3): anything else, a number out of its range included, draws no ring and the log says why.
// The ring lies over the planet's equator, square to its spin axis, so it leans as the axis does. Its bands are one of kLooks,
// picked by -dev -renderskyringlook=<1 to kLookCount>, the first when the word is not said.
// LATER the level's own record carries the numbers (AVPXSUNS, a layout step), set in the level editor's Sky Map.

#pragma once

#include "star_system.h"

#include <cmath>

namespace SkyRing
{
	double const kMostRadius = 20.0;
	float const kNearest = 0.0001f;                    // the nearest the ring's bound may be, in its planet's radii, for LightReach_Box: only one behind the eye is left out                     // ours: no ring reaches past 20 of its planet's radii (Saturn's bright rings end near 2.3)

	// THE BANDS. A ring is a table of up to kMostBands of them, from its inner edge out. Each: where it starts (0 the ring's inner edge, 1 its outer; it ends
	// where the next starts), how much it hides, 0 (a gap, the sky and the planet seen through it) to 1, and its colour. Over them lie FINE RINGLETS: kWaves
	// waves across the ring, each finer than the last, which thicken and thin the bands by `ringlets` of themselves; the seed says where each wave stands.
	// Both follow the distance from the planet's middle alone, so they are the same on every frame. The shader averages the bands over the width a pixel
	// covers, and lets a wave go as it nears two pixels, so what is finer than a pixel fades to its mean and never shimmers
	int const kMostBands = 8;
	int const kWaves = 6;
	int const kNumbers = 4 * (2 + 2 * kMostBands + 2);   // lightSkyRing.psh's c40 to c59

	struct Band
	{
		float start, density;
		float red, green, blue;
	};

	struct Look
	{
		char const *name;
		float ringlets;
		unsigned int seed;
		int bands;
		Band band[kMostBands];
	};

	// THREE LOOKS for the proof (ours, picked by eye from what Saturn's and other rings are like)
	int const kLookCount = 3;
	static Look const kLooks[kLookCount] =
	{
		// a dim inner sheet, a broad bright band, a clear dark gap, a middling outer band with a hair-thin gap near its end
		{ "Saturn's", 0.45f, 7u, 8, {
			{ 0.00f, 0.14f, 0.52f, 0.46f, 0.40f }, { 0.13f, 0.28f, 0.60f, 0.53f, 0.45f }, { 0.27f, 0.80f, 0.86f, 0.76f, 0.60f }, { 0.44f, 0.97f, 1.00f, 0.91f, 0.75f },
			{ 0.66f, 0.03f, 0.40f, 0.37f, 0.35f }, { 0.75f, 0.70f, 0.78f, 0.71f, 0.62f }, { 0.92f, 0.04f, 0.40f, 0.37f, 0.35f }, { 0.945f, 0.50f, 0.72f, 0.67f, 0.60f } } },
		// ice: a few narrow bright rings, blue-white, with wide clear gaps between
		{ "narrow ice rings", 0.30f, 23u, 8, {
			{ 0.00f, 0.55f, 0.72f, 0.84f, 1.00f }, { 0.09f, 0.02f, 0.50f, 0.60f, 0.70f }, { 0.24f, 0.85f, 0.86f, 0.94f, 1.00f }, { 0.38f, 0.05f, 0.50f, 0.60f, 0.70f },
			{ 0.52f, 0.95f, 0.95f, 0.98f, 1.00f }, { 0.72f, 0.03f, 0.50f, 0.60f, 0.70f }, { 0.86f, 0.70f, 0.74f, 0.86f, 1.00f }, { 0.97f, 0.12f, 0.50f, 0.60f, 0.70f } } },
		// dust: broad and full, rust within to pale outside, one narrow gap
		{ "broad dust", 0.60f, 41u, 8, {
			{ 0.00f, 0.35f, 0.50f, 0.27f, 0.17f }, { 0.12f, 0.75f, 0.74f, 0.40f, 0.24f }, { 0.30f, 0.55f, 0.56f, 0.34f, 0.24f }, { 0.42f, 0.92f, 0.95f, 0.62f, 0.40f },
			{ 0.58f, 0.04f, 0.40f, 0.30f, 0.25f }, { 0.64f, 0.80f, 0.92f, 0.72f, 0.52f }, { 0.80f, 0.45f, 0.76f, 0.63f, 0.50f }, { 0.92f, 0.18f, 0.66f, 0.58f, 0.50f } } },
	};

	struct Ask
	{
		int look = 0;           // which of kLooks, from 0
		bool asked = false;
		int body = -1;          // its place in the system's list
		float inner = 0.0f;     // in the planet's radii
		float outer = 0.0f;
		float density = 0.0f;   // 0 to 1 (the word's 0 to 255 over 255)
	};

	// What the launch line asked for (winmain.cpp reads the word); not asked: no ring
	inline Ask &Asked()
	{
		static Ask ask;
		return ask;
	}

	// ONE NUMBER from text: up to 6 figures, and for a decimal one a point and 1 to 4 figures after it. *end is where it stopped.
	// False, and nothing written, for anything else: no figure, a sign, a comma for the point, too many figures
	inline bool ReadNumber(char const *text, bool decimal, double *number, char const **end)
	{
		if (!text || !number || !end)
		{
			return false;
		}

		double value = 0.0;
		int figures = 0;
		char const *at = text;

		while (*at >= '0' && *at <= '9' && figures < 7)
		{
			value = value * 10.0 + (double)(*at - '0');
			figures++;
			at++;
		}

		if (figures < 1 || figures > 6)
		{
			return false;
		}

		if (decimal && *at == '.')
		{
			at++;
			double scale = 0.1;
			int after = 0;

			while (*at >= '0' && *at <= '9' && after < 5)
			{
				value += scale * (double)(*at - '0');
				scale /= 10.0;
				after++;
				at++;
			}

			if (after < 1 || after > 4)
			{
				return false;
			}
		}

		*number = value;
		*end = at;
		return true;
	}

	// THE WORD'S NUMBERS: "<body>,<inner>,<outer>,<density>", then the word's end (nothing, a space or a tab). True, and *into filled, only when every
	// number is there and in its range (above); false, and *into left as it was, for anything else
	inline bool Read(char const *text, Ask *into)
	{
		double body = 0.0, inner = 0.0, outer = 0.0, density = 0.0;
		char const *at = text;

		if (!into || !ReadNumber(at, false, &body, &at) || *at != ',' || !ReadNumber(at + 1, true, &inner, &at) || *at != ','
			|| !ReadNumber(at + 1, true, &outer, &at) || *at != ',' || !ReadNumber(at + 1, false, &density, &at) || !(*at == '\0' || *at == ' ' || *at == '\t'))
		{
			return false;
		}

		if (body >= (double)StarSystem::kMostBodies || !(inner > 1.0) || !(outer > inner) || outer > kMostRadius || density > 255.0)
		{
			return false;
		}

		into->asked = true;   // (the look is another word's: left as it was)
		into->body = (int)body;
		into->inner = (float)inner;
		into->outer = (float)outer;
		into->density = (float)(density / 255.0);
		return true;
	}

	// THE RING'S NUMBERS as lightSkyRing.psh reads them, kNumbers of them for c40 on: c40 its edges, how much of its bands' density it has, and the half (set
	// by the renderer); c41 how strong its ringlets are, and in .w how bright it is; c42 to c57 its bands, two rows each: the start and the density, then the
	// colour (a band not there starts past the ring); c58 and c59 where each wave of the ringlets stands, 0 to 1
	inline void Numbers(Ask const &ask, float *numbers)
	{
		Look const &look = kLooks[(ask.look >= 0 && ask.look < kLookCount) ? ask.look : 0];
		unsigned int roll = look.seed;

		for (int i = 0; i < kNumbers; i++)
		{
			numbers[i] = 0.0f;
		}

		numbers[0] = ask.inner;
		numbers[1] = ask.outer;
		numbers[2] = ask.density;
		numbers[4] = look.ringlets;
		numbers[7] = 1.0f;

		for (int i = 0; i < kMostBands; i++)
		{
			float *const row = numbers + 8 + 8 * i;
			bool const there = i < look.bands;

			row[0] = there ? look.band[i].start : 2.0f;
			row[1] = there ? look.band[i].density : 0.0f;
			row[4] = there ? look.band[i].red : 0.0f;
			row[5] = there ? look.band[i].green : 0.0f;
			row[6] = there ? look.band[i].blue : 0.0f;
		}

		for (int i = 0; i < kWaves; i++)
		{
			roll = roll * 1664525u + 1013904223u;
			numbers[8 + 8 * kMostBands + i] = (float)(roll >> 16) / 65536.0f;
		}
	}

	// THE RING'S BOUNDS, for the scissor that keeps each half's pass to its part of the screen (two passes over the whole
	// screen for a speck of sky cost for nothing): the ball round the planet's middle as wide as the ring's outer edge, in the camera's space the
	// planet's numbers use. bodyWay: its c1, the way to it, one unit long, and in [3] its radius on the card. The planet's radius is 1 and its middle
	// sqrt(1 + 1 / w^2) along its way (lightSkyRing.psh, WHERE THE RING IS), so that ball holds the ring however it leans. False, and nothing written,
	// for a way or a radius on the card that is no number, a radius outside its range, or an outer edge outside the word's (Read, above)
	inline bool Bound(const float *bodyWay, float outer, float centre[3], float *radius)
	{
		if (!bodyWay || !centre || !radius || !(bodyWay[3] > 0.0001f && bodyWay[3] < 1000.0f) || !(outer > 1.0f && outer <= (float)kMostRadius))
		{
			return false;
		}

		float const distance = std::sqrt(1.0f + 1.0f / (bodyWay[3] * bodyWay[3]));

		for (int i = 0; i < 3; i++)
		{
			if (!std::isfinite(bodyWay[i]))
			{
				return false;
			}
		}

		for (int i = 0; i < 3; i++)
		{
			centre[i] = bodyWay[i] * distance;
		}

		*radius = outer;
		return true;
	}
}
