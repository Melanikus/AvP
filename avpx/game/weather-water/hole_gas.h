// hole_gas.h: the gas that turns round a black hole, as a picture made in code, read by shaders/holeGas.fxh.
//
// WHAT IT IS FOR. A black hole's disc of gas should look like gas falling in and going round, with streaks and knots that never make the whole hole
// flash as they turn. The picture is made once from this code, the same on every run, so no image is stored and its size, rings and look are named in
// one place. READ FIRST: WHAT IT IS, THE PICTURE, WHY RINGS and NO BLINKING, below.
//
// WHAT IT IS. Round a black hole, gas falls in on a flat disc and glows. It goes round, and the gas near the hole goes round far
// faster than the gas further out (as the planets near the sun do). So any lump in it is torn out round the disc into long thin
// streaks, with brighter knots riding in them and dark gaps between. From our side we see the disc's near half in front of the hole
// and its far half, its light bent over the top, as an arch: the near half goes one way across the screen and the far half the
// other, because they are the two sides of one disc turning.
//
// THE PICTURE. kAround texels round the disc (it wraps: past one edge it goes on from the other, so the gas goes round and round) by
// kAcross rows from the disc's inside to its outside. The rows are kRings rings of kRowsARing rows each. Red holds the streaks, with
// 128 for none; green holds the knots, with 0 for none; blue is 0 and alpha 255. holeGas.fxh reads it at a place round the disc and a
// place out across it, and moves round as the gas turns.
//
// WHY RINGS. The game says how far the gas has turned, from 0 to just under 1, and starts again at 0 each turn (c20, sun_light.h, A
// BLACK HOLE FOR A SUN). If every ring goes round a whole number of times in one turn, the picture is back exactly where it started at
// each new turn, and nothing jumps. So the gas is cut into kRings rings, each going round a whole number of times a turn, the inside
// ones many times and the outside ones a few (holeGas.fxh works out how many, by the law the planets keep). The streaks run round the
// disc, along the cuts, and where two rings meet the picture has a lane with no streaks or knots in it (Lane), so a ring sliding past
// its neighbour shows no edge.
//
// NO BLINKING. A whole part of the screen must never brighten and dim together several times a second, however fast the gas turns
// (a bright lump going round would do it). So the picture is made with no large lumps: each ring's rows add up to the same at every
// place round it, and each row has its slow swells taken out (the mean over kEvenOver texels round it, taken away). Then as the gas
// turns, the light of the whole hole, of each half and of each quarter stays within a few hundredths of where it was
// (tests/hole_gas_test.cpp measures it at every turn, so at any speed).
//
// Real versus picked: that inner gas goes round faster, by the law the planets keep, that it is torn into streaks along the disc, and
// that the near and far halves move opposite ways are real. Whole numbers of turns a ring (the law, rounded), the rings and their lanes,
// the streaks' and knots' sizes, how many knots there are and how strong both look are picked.
//
// Plain sums with no graphics card in them, so tests/hole_gas_test.cpp can check them on their own.

#pragma once

#include <math.h>
#include <stdint.h>
#include <vector>

// Everything about the gas picture is in this namespace: its size, its limits and the sums that make it. It holds no game state; the one entry point
// is Make.
namespace HoleGas
{
	int const kAround = 256;                      // texels round the disc
	int const kRings = 12;                        // rings from the inside out, each going round its own whole number of times a turn
	int const kRowsARing = 8;                     // rows across each ring
	int const kAcross = kRings * kRowsARing;      // rows across the whole picture, 96

	int const kStreakLong = 32;                   // the long streaks: texels round the disc from one of their steps to the next
	double const kStreakThin = 1.5;               // and rows across
	int const kFineLong = 8;                      // the fine streaks laid over them, the same
	double const kFineThin = 1.0;
	double const kFineShare = 0.35;               // how much of the streaks the fine ones are; the long ones are the rest, 0.65
	int const kEvenOver = 32;                     // each row has its mean over this many texels round it taken away
	double const kStreakGain = 2.2;               // how far the streaks reach from 128: the picture's middle times this

	int const kKnotsARing = 28;                   // knots in each ring
	double const kKnotShortest = 1.5;             // a knot's length round the disc, in texels: from this to this plus kKnotLonger
	double const kKnotLonger = 2.0;
	double const kKnotThin = 0.9;                 // and its width across, in rows
	double const kKnotFaintest = 0.4;             // a knot's brightness: from this to this plus kKnotBrighter
	double const kKnotBrighter = 0.6;
	int const kKnotClear = 2;                     // rows kept clear of knot middles at each side of a ring, beside its lanes

	static_assert(kAround % kStreakLong == 0 && kAround % kFineLong == 0, "a streak's steps fit round the disc a whole number of times, so it wraps with no seam");
	static_assert(kEvenOver % 2 == 0 && kEvenOver <= kAround, "the mean taken away is over an even run, half each side, no longer than a row");
	static_assert(2 * kKnotClear < kRowsARing, "a ring has rows left for its knots' middles");

	// A whole number scrambled so its bits look like chance: every bit of the answer hangs on every bit of the question, and the same
	// question always gets the same answer. (A well-known mix of shifts and multiplies, "lowbias32", whose two numbers were found by a
	// search for the mix whose answers look most like chance.)
	inline uint32_t Scrambled(uint32_t number)
	{
		number ^= number >> 16;
		number *= 0x7feb352dU;
		number ^= number >> 15;
		number *= 0x846ca68bU;
		number ^= number >> 16;
		return number;
	}

	// A number from 0 to just under 1 for three whole numbers, the same every time
	inline double Chance(uint32_t seed, uint32_t first, uint32_t second)
	{
		return (double)Scrambled(Scrambled(seed * 7919U + first) + second * 104729U) / 4294967296.0;
	}

	// 0 at 0 and 1 at 1, flat at both ends, so steps joined with it have no corners
	inline double Smooth(double t)
	{
		return t * t * (3.0 - 2.0 * t);
	}

	// Smooth noise from 0 to 1: a number by Chance at every step of `longStep` texels round and `thinStep` rows across, and smoothly
	// between. The steps round are taken round the disc, so it wraps
	inline double Noise(uint32_t seed, double round, double across, int longStep, double thinStep)
	{
		int const steps = kAround / longStep;
		double const iRound = floor(round / longStep);
		double const iAcross = floor(across / thinStep);
		double const fRound = Smooth(round / longStep - iRound);
		double const fAcross = Smooth(across / thinStep - iAcross);
		int const r0 = (((int)iRound % steps) + steps) % steps;
		int const r1 = (r0 + 1) % steps;
		uint32_t const a0 = (uint32_t)iAcross;
		double const near0 = Chance(seed, (uint32_t)r0, a0) * (1.0 - fRound) + Chance(seed, (uint32_t)r1, a0) * fRound;
		double const near1 = Chance(seed, (uint32_t)r0, a0 + 1U) * (1.0 - fRound) + Chance(seed, (uint32_t)r1, a0 + 1U) * fRound;

		return near0 * (1.0 - fAcross) + near1 * fAcross;
	}

	// How much of the streaks and knots a row keeps, 0 to 1: 0 on the two rows each side of where two rings meet, rising smoothly to 1
	// two rows away. The picture's own inside and outside edges are no meeting, and keep it all
	inline double Lane(int row)
	{
		double nearest = 1e9;

		for (int ring = 1; ring < kRings; ring++)
		{
			double const off = fabs(row + 0.5 - ring * kRowsARing);

			nearest = (off < nearest) ? off : nearest;
		}

		double const t = (nearest - 0.5) / 1.5;

		return Smooth(t < 0.0 ? 0.0 : (t > 1.0 ? 1.0 : t));
	}

	// The ring a row is in, 0 at the inside
	inline int RingOfRow(int row)
	{
		return row / kRowsARing;
	}

	// The whole picture into `texels`, kAround x kAcross of them, row by row from the inside, each as the card holds a 32-bit picture
	// with alpha (D3DFMT_A8R8G8B8): alpha, red, green, blue from the top byte down
	inline void Make(std::vector<uint32_t> &texels)
	{
		std::vector<double> streaks((size_t)kAround * kAcross);
		std::vector<double> ringMiddles((size_t)kAround * kRings);
		std::vector<double> knots((size_t)kAround * kAcross, 0.0);

		texels.assign((size_t)kAround * kAcross, 0U);

		for (int row = 0; row < kAcross; row++)
		{
			for (int x = 0; x < kAround; x++)
			{
				streaks[(size_t)row * kAround + x] = (1.0 - kFineShare) * Noise(1U, x + 0.5, row + 0.5, kStreakLong, kStreakThin) +
					kFineShare * Noise(2U, x + 0.5, row + 0.5, kFineLong, kFineThin);
			}
		}

		// each ring's middle at each place round it, weighed as its rows are kept, so the ring can be made the same all round
		for (int ring = 0; ring < kRings; ring++)
		{
			for (int x = 0; x < kAround; x++)
			{
				double sum = 0.0;
				double weights = 0.0;

				for (int row = ring * kRowsARing; row < (ring + 1) * kRowsARing; row++)
				{
					double const kept = Lane(row);

					sum += kept * streaks[(size_t)row * kAround + x];
					weights += kept;
				}

				ringMiddles[(size_t)ring * kAround + x] = sum / weights;
			}
		}

		std::vector<double> line(kAround);

		for (int row = 0; row < kAcross; row++)
		{
			for (int x = 0; x < kAround; x++)
			{
				line[x] = streaks[(size_t)row * kAround + x] - (ringMiddles[(size_t)RingOfRow(row) * kAround + x] - 0.5);
			}

			double const kept = Lane(row);

			for (int x = 0; x < kAround; x++)
			{
				double run = 0.0;

				for (int off = -kEvenOver / 2; off < kEvenOver / 2; off++)
				{
					run += line[(size_t)(((x + off) % kAround + kAround) % kAround)];
				}

				double const red = floor(128.0 + 255.0 * kStreakGain * kept * (line[x] - run / kEvenOver) + 0.5);

				texels[(size_t)row * kAround + x] = (uint32_t)(red < 0.0 ? 0.0 : (red > 255.0 ? 255.0 : red)) << 16;
			}
		}

		for (int ring = 0; ring < kRings; ring++)
		{
			for (int knot = 0; knot < kKnotsARing; knot++)
			{
				uint32_t const seed = 10U + (uint32_t)ring;
				double const round = Chance(seed, (uint32_t)knot, 0U) * kAround;
				double const across = ring * kRowsARing + kKnotClear + Chance(seed, (uint32_t)knot, 1U) * (kRowsARing - 2 * kKnotClear);
				double const length = kKnotShortest + kKnotLonger * Chance(seed, (uint32_t)knot, 2U);
				double const bright = kKnotFaintest + kKnotBrighter * Chance(seed, (uint32_t)knot, 3U);
				int const firstRow = (int)floor(across - 4.0) < 0 ? 0 : (int)floor(across - 4.0);
				int const pastRow = (int)ceil(across + 4.0) > kAcross ? kAcross : (int)ceil(across + 4.0);

				for (int row = firstRow; row < pastRow; row++)
				{
					for (int x = 0; x < kAround; x++)
					{
						// the way round to the knot, whichever way is shorter, so a knot near the edge wraps
						double roundOff = fabs(x + 0.5 - round);

						roundOff = (kAround - roundOff < roundOff) ? kAround - roundOff : roundOff;

						double const acrossOff = row + 0.5 - across;

						knots[(size_t)row * kAround + x] += bright * exp(-(roundOff * roundOff) / (length * length) - (acrossOff * acrossOff) / (kKnotThin * kKnotThin));
					}
				}
			}
		}

		for (int row = 0; row < kAcross; row++)
		{
			double const kept = Lane(row);

			for (int x = 0; x < kAround; x++)
			{
				double const knot = knots[(size_t)row * kAround + x];
				uint32_t const green = (uint32_t)floor(255.0 * (knot > 1.0 ? 1.0 : knot) * kept + 0.5);

				texels[(size_t)row * kAround + x] |= (255U << 24) | (green << 8);
			}
		}
	}
}
