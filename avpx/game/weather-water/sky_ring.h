// sky_ring.h: A PLANET'S RING ON THE SKY (added 2026-12-29 for the AvP port). Drawn by avpx/shaders/hlsl/lightSkyRing.psh inside the sky bodies' pass
// (avpx/renderer/direct3d9/pixel_lights.cpp, PixelLights_AddSkyBodies): the ring's far half before its planet's ball, so the ball hides it where it is behind,
// and its near half after, over the ball. avpx/game/weather-water/sun_light.cpp says which drawn bodies wear one.
//
// WHERE A RING COMES FROM: the planet's own numbers in the level's star system (AVPXSYST layout 7, star_system.h Ring), set in the level editor's Sky Map from one
// of the MATERIALS below and tuned there. This file turns those numbers into the bands drawn (DrawnFrom), for the game and the editor alike.
//
// A DEVELOPER'S WORD can put one round a planet of any level, over its own: -dev -renderskyring=<body>,<inner>,<outer>,<density>
//   <body>     the body's place in the level's star system's list, from 0 (star_system.h); only a planet wears a ring, any other kind none;
//   <inner>    the ring's inner edge, in the planet's radii, a decimal number over 1 (the ring never touches the ball);
//   <outer>    its outer edge, over <inner> and at most kMostRadius;
//   <density>  how much of its bands' own density it has, 0 (none) to 255 (all), a whole number;
// and -renderskyringlook=<1 to kMaterials> picks its material, the first when the word is not said.
// It is outside input (Tao 3): anything else, a number out of its range included, draws no ring and the log says why.
//
// NOT DRAWN YET: the ring's shadow on its planet. The planet's shadow on the ring is, by the ring's own leaned plane.

#pragma once

#include "star_system.h"

#include <cmath>
#include <cstring>

namespace SkyRing
{
	double const kMostRadius = 20.0;       // ours: no ring reaches past 20 of its planet's radii (Saturn's bright rings end near 2.3)
	float const kNearest = 0.0001f;          // the nearest the ring's bound may be, in its planet's radii, for LightReach_Box: only one behind the eye is left out

	// THE MATERIALS a map maker picks from (ours, picked by eye from what Saturn's and other rings are like). Each is a whole Ring of the record, copied into the
	// planet when picked. The id is what a level keeps: never renamed. The words are the editor's list's. Changing a material changes no saved level
	struct Material
	{
		char const *id;
		char const *words;
		StarSystem::Ring ring;   // all but its id's bytes, which MaterialRing puts in
	};

	int const kMaterials = 3;

	inline Material const &MaterialNumber(int which)
	{
		static Material const materials[kMaterials] =
		{
			// a dim inner sheet, a broad bright band, a clear dark gap, a middling outer band with a hair-thin gap near its end
			{ "saturn", "Saturn's", { {}, 1400, 2400, 0, 0, 0xFFFFFF, 100, 100, 6, 100, 45, 7, 8, {
				{ 0, 36, 0x857566, false }, { 1300, 71, 0x998773, false }, { 2700, 204, 0xDBC299, false }, { 4400, 247, 0xFFE8BF, false },
				{ 6600, 8, 0x665E59, true }, { 7500, 179, 0xC7B59E, false }, { 9200, 10, 0x665E59, true }, { 9450, 128, 0xB8AB99, false } } } },
			// ice: a few narrow bright rings, blue-white, with wide clear gaps between, and a faint band at the outer edge
			{ "narrow-ice", "Narrow ice rings", { {}, 1400, 2400, 0, 0, 0xFFFFFF, 100, 100, 5, 100, 30, 23, 8, {
				{ 0, 140, 0xB8D6FF, false }, { 900, 5, 0x8099B3, true }, { 2400, 217, 0xDBF0FF, false }, { 3800, 13, 0x8099B3, true },
				{ 5200, 242, 0xF2FAFF, false }, { 7200, 8, 0x8099B3, true }, { 8600, 179, 0xBDDBFF, false }, { 9700, 31, 0x8099B3, false } } } },
			// dust: broad and full, rust within to pale outside, one narrow gap, and a faint band at the outer edge
			{ "broad-dust", "Broad dust", { {}, 1400, 2400, 0, 0, 0xFFFFFF, 100, 100, 7, 100, 60, 41, 8, {
				{ 0, 89, 0x80452B, false }, { 1200, 191, 0xBD663D, false }, { 3000, 140, 0x8F573D, false }, { 4200, 235, 0xF29E66, false },
				{ 5800, 10, 0x664D40, true }, { 6400, 204, 0xEBB885, false }, { 8000, 115, 0xC2A180, false }, { 9200, 46, 0xA89480, false } } } },
		};

		return materials[(which >= 0 && which < kMaterials) ? which : 0];
	}

	// A material as a ring for the record, its id in it: number which, 0 to kMaterials - 1 (any other: the first)
	inline StarSystem::Ring MaterialRing(int which)
	{
		Material const &material = MaterialNumber(which);
		StarSystem::Ring ring = material.ring;

		std::memcpy(ring.material, material.id, std::strlen(material.id));
		return ring;
	}

	// Which material a ring's id names, or -1 for one this AvPx doesn't know
	inline int MaterialOf(StarSystem::Ring const &ring)
	{
		for (int which = 0; which < kMaterials; which++)
		{
			if (std::memcmp(ring.material, MaterialRing(which).material, sizeof(ring.material)) == 0)
			{
				return which;
			}
		}

		return -1;
	}

	// THE BANDS DRAWN: the material's table as the map maker tuned it. Each: where it starts (0 the ring's inner edge, 1 its outer; it ends where the next
	// starts), how much it hides, 0 to 1, and its colour. At most kMostShown bands with a gap between each two, one before the first and one after the last
	int const kMostDrawn = 2 * StarSystem::kMostRingShown + 1;   // 17

	struct DrawnBand
	{
		double start;
		double density;
		double red, green, blue;
	};

	struct Drawn
	{
		int count;
		DrawnBand bands[kMostDrawn];
	};

	// ours: gaps made wider never take more than this much of the ring between them (a material whose own gaps take more keeps its own share), and the gap
	// between two copies of a band in a material that has no gaps is this wide before it is halved
	double const kMostGaps = 0.6;
	double const kPlainGap = 0.02;

	// FROM A RECORD'S RING TO THE BANDS DRAWN, for one StarSystem::RingProblem finds nothing wrong with. With as many bands shown as the material has and its gaps
	// at 100 percent it is the table as it stands. Otherwise:
	//   - shown band k of n is the material's band floor((2k + 1) m / 2n), m being how many it has: a sum in whole numbers, so every program picks the same;
	//   - the material's gaps go with the band before them (gaps at the inner edge stay there); between two copies of one band goes half its gap, or half the
	//     mean gap when it has none, or half kPlainGap when the material has none;
	//   - the gaps are then made wider or narrower, and held together to kMostGaps of the ring; what is left is shared by the bands in their own proportions.
	// So the bands always fill the ring and every start is past the one before it
	inline Drawn DrawnFrom(StarSystem::Ring const &ring)
	{
		Drawn drawn = {};
		int const count = (ring.count >= 1 && ring.count <= StarSystem::kMostRingBands) ? ring.count : 0;
		int own = 0;

		for (int i = 0; i < count; i++)
		{
			own += ring.bands[i].gap ? 0 : 1;
		}

		if (own < 1 || own > StarSystem::kMostRingShown || ring.shown < 1 || ring.shown > StarSystem::kMostRingShown)
		{
			return drawn;
		}

		auto add = [&](double start, int entry)
		{
			StarSystem::RingBand const &band = ring.bands[entry];
			double const hides = (double)(band.density * ring.density) / 25500.0;   // 255 times 100 percent, divided once: at 100 percent it is the table's own number exactly
			DrawnBand &to = drawn.bands[drawn.count++];

			to.start = start;
			to.density = (hides < 1.0) ? hides : 1.0;
			to.red = (double)((band.colour >> 16) & 255) / 255.0 * (double)((ring.colour >> 16) & 255) / 255.0;
			to.green = (double)((band.colour >> 8) & 255) / 255.0 * (double)((ring.colour >> 8) & 255) / 255.0;
			to.blue = (double)(band.colour & 255) / 255.0 * (double)(ring.colour & 255) / 255.0;
		};
		auto widthOf = [&](int entry)
		{
			return (double)(((entry + 1 < count) ? ring.bands[entry + 1].start : 10000) - ring.bands[entry].start) / 10000.0;
		};

		if (ring.shown == own && ring.gapWidth == 100 && count <= kMostDrawn)
		{
			for (int i = 0; i < count; i++)
			{
				add((double)ring.bands[i].start / 10000.0, i);
			}

			return drawn;
		}

		// the material's bands, each with the gap after it: how wide, and the entry whose dust it holds (gaps one after another are one); then the inner edge's
		int band[StarSystem::kMostRingShown], gapEntry[StarSystem::kMostRingShown];
		double gap[StarSystem::kMostRingShown];
		double innerGap = 0.0, ownGaps = 0.0;
		int innerEntry = -1, anyGap = -1, gaps = 0, seen = 0;

		for (int i = 0; i < count; i++)
		{
			if (!ring.bands[i].gap)
			{
				band[seen] = i;
				gapEntry[seen] = -1;
				gap[seen] = 0.0;
				seen++;
				continue;
			}

			double &width = (seen > 0) ? gap[seen - 1] : innerGap;
			int &entry = (seen > 0) ? gapEntry[seen - 1] : innerEntry;

			gaps += (entry < 0) ? 1 : 0;
			entry = (entry < 0) ? i : entry;
			anyGap = (anyGap < 0) ? i : anyGap;
			width += widthOf(i);
			ownGaps += widthOf(i);
		}

		// what is drawn: the band each shown one is, and the gap after it
		int const n = ring.shown;
		int pick[StarSystem::kMostRingShown];
		double after[StarSystem::kMostRingShown];
		double bandsWide = 0.0, gapsWide = innerGap;

		for (int k = 0; k < n; k++)
		{
			pick[k] = (2 * k + 1) * own / (2 * n);
		}

		for (int k = 0; k < n; k++)
		{
			bool const copyNext = k + 1 < n && pick[k + 1] == pick[k];
			double const whole = (gap[pick[k]] > 0.0) ? gap[pick[k]] : (gaps > 0) ? ownGaps / (double)gaps : kPlainGap;

			after[k] = copyNext ? 0.5 * whole : gap[pick[k]];
			bandsWide += widthOf(band[pick[k]]);
			gapsWide += after[k];
		}

		// the gaps' width as tuned, and no more than their most
		double const most = (ownGaps > kMostGaps) ? ownGaps : kMostGaps;
		double wider = (double)ring.gapWidth / 100.0;

		wider = (gapsWide * wider > most) ? most / gapsWide : wider;

		double const bandsScale = (1.0 - gapsWide * wider) / bandsWide;
		double at = 0.0;

		if (innerGap * wider > 0.0)
		{
			add(0.0, innerEntry);
			at = innerGap * wider;
		}

		for (int k = 0; k < n; k++)
		{
			add(at, band[pick[k]]);
			at += widthOf(band[pick[k]]) * bandsScale;

			if (after[k] * wider > 0.0)
			{
				int const dust = (gapEntry[pick[k]] >= 0) ? gapEntry[pick[k]] : anyGap;

				add(at, (dust >= 0) ? dust : band[pick[k]]);

				if (dust < 0)
				{
					drawn.bands[drawn.count - 1].density = 0.0;   // a material with no gaps: a clear one
				}

				at += after[k] * wider;
			}
		}

		return drawn;
	}

	// FINE RINGLETS lie over the bands: kWaves waves across the ring, each finer than the last, which thicken and thin the bands by the ring's `ringlets`
	// of themselves; the seed says where each wave stands. Bands and ringlets follow the distance from the planet's middle alone, so they are the same on
	// every frame. The shader averages the bands over the width a pixel covers, and lets a wave go as it nears two pixels, so what is finer than a pixel
	// fades to its mean
	int const kWaves = 6;
	int const kStartRows = (kMostDrawn + 1 + 3) / 4;                    // the bands' starts, four to a row, and one past the last: 5
	int const kNumbers = 4 * (2 + kMostDrawn + kStartRows + 2 + 1);     // lightSkyRing.psh's c40 to c66

	struct Ask
	{
		bool asked = false;
		int body = -1;          // its place in the system's list
		int look = 0;           // which material, from 0
		float inner = 0.0f;     // in the planet's radii
		float outer = 0.0f;
		float density = 0.0f;   // 0 to 1 (the word's 0 to 255 over 255)
		StarSystem::Ring ring = {};   // the ring all of these make (RingAsked), filled by winmain.cpp once
	};

	// The word's ring: its material with the word's edges and density
	inline StarSystem::Ring RingAsked(Ask const &ask)
	{
		StarSystem::Ring ring = MaterialRing(ask.look);

		ring.inner = (int)(ask.inner * 1000.0f + 0.5f);
		ring.outer = (int)(ask.outer * 1000.0f + 0.5f);
		// (the word's numbers have a figure more than the record's: rounded, two edges near each other or near the most may meet or pass it)
		ring.inner = (ring.inner < StarSystem::kLeastRingInner) ? StarSystem::kLeastRingInner : (ring.inner > StarSystem::kMostRingOuter - 1) ? StarSystem::kMostRingOuter - 1 : ring.inner;
		ring.outer = (ring.outer <= ring.inner) ? ring.inner + 1 : (ring.outer > StarSystem::kMostRingOuter) ? StarSystem::kMostRingOuter : ring.outer;
		ring.density = (int)(ask.density * 100.0f + 0.5f);
		return ring;
	}

	// What the launch line asked for (winmain.cpp reads the word); not asked: no ring
	inline Ask &Asked()
	{
		static Ask ask;
		return ask;
	}

	// THE RING A BODY WEARS on the sky: the one the developer's word puts round it, else its own; null for none. Only a planet's is drawn
	inline StarSystem::Ring const *WornBy(StarSystem::Body const &body, int which)
	{
		if (!body.used || body.kind != StarSystem::kPlanet)
		{
			return nullptr;
		}

		return (Asked().asked && Asked().body == which) ? &Asked().ring : !StarSystem::NoRing(body.ring) ? &body.ring : nullptr;
	}

	// HOW FAR A RING REACHES on the sky from its planet's middle, in degrees: ballHalf is the planet's own half-width there, in degrees, and outer the ring's
	// outer edge, in thousandths of its radius. Leaned as it may be, the ring lies in the ball of that radius round the planet. 90 when the eye is inside that
	// ball: the ring may then be anywhere, and nothing is ever more than 90 degrees under the horizon. 0 for a half-width that is no number or not over 0
	inline double ReachDegrees(int outer, double ballHalf)
	{
		double const degree = 3.14159265358979 / 180.0;

		if (!(ballHalf > 0.0))
		{
			return 0.0;
		}

		double const sine = (double)outer / 1000.0 * std::sin((ballHalf < 90.0 ? ballHalf : 90.0) * degree);

		return (sine < 1.0) ? std::asin(sine) / degree : 90.0;
	}

	// Whether any of a ring may be over the horizon: height is its planet's middle's, in degrees (under 0: below), and the one degree more is what
	// every body of the sky has (sun_light.cpp DrawTheSystemsBodies)
	inline bool IsUp(StarSystem::Ring const &ring, double ballHalf, double height)
	{
		return height >= -ReachDegrees(ring.outer, ballHalf) - 1.0;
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

		into->asked = true;   // (the material is another word's: left as it was)
		into->body = (int)body;
		into->inner = (float)inner;
		into->outer = (float)outer;
		into->density = (float)(density / 255.0);
		return true;
	}

	// THE RING'S NUMBERS, their one written layout: lightSkyRing.psh and its OpenGL twin both read it, and both renderers send it as it is.
	// kNumbers of them for c40 on: c40 its edges in the planet's radii, and in .w the half (set by the
	// renderer); c41 how strong its ringlets are, and in .w how bright it is; c42 to c58 the bands drawn, each its colour and how much it hides; c59 to c63
	// where each starts, four to a row (one not there, and the one past the last: 2, past the ring); c64 and c65 where each wave of the ringlets stands, 0
	// to 1; c66 the way square to the ring's plane, on the planet's face (across, up, toward the eye), axisOnFace
	inline void Numbers(StarSystem::Ring const &ring, float const axisOnFace[3], float *numbers)
	{
		Drawn const drawn = DrawnFrom(ring);
		float *const bands = numbers + 8;
		float *const starts = bands + 4 * kMostDrawn;
		float *const waves = starts + 4 * kStartRows;
		float *const axis = waves + 8;
		unsigned int roll = (unsigned int)ring.seed;

		for (int i = 0; i < kNumbers; i++)
		{
			numbers[i] = 0.0f;
		}

		numbers[0] = (float)ring.inner / 1000.0f;
		numbers[1] = (float)ring.outer / 1000.0f;
		numbers[4] = (float)ring.ringlets / 100.0f;
		numbers[7] = (float)ring.brightness / 100.0f;

		for (int i = 0; i < 4 * kStartRows; i++)
		{
			starts[i] = (i < drawn.count) ? (float)drawn.bands[i].start : 2.0f;
		}

		for (int i = 0; i < drawn.count; i++)
		{
			bands[4 * i] = (float)drawn.bands[i].red;
			bands[4 * i + 1] = (float)drawn.bands[i].green;
			bands[4 * i + 2] = (float)drawn.bands[i].blue;
			bands[4 * i + 3] = (float)drawn.bands[i].density;
		}

		for (int i = 0; i < kWaves; i++)
		{
			roll = roll * 1664525u + 1013904223u;
			waves[i] = (float)(roll >> 16) / 65536.0f;
		}

		for (int i = 0; i < 3; i++)
		{
			axis[i] = axisOnFace[i];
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
