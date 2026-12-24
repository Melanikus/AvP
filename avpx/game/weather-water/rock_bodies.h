// rock_bodies.h: WHICH ROCK FACES ARE A BOULDER'S, AND HOW FAR A PLACE LIES FROM A FACE. Written 2026-12-23 for the AvP port (the rain and snow proof of concept).
//
// THE BOULDER AND THE CLIFF. The rock's snow was asked for in these words, relayed: "the whole rock should be one mesh around it sliding down". The build-up's rock
// rule (avpx_weather_buildup.h: a face that faces up, from 1 degree off upright to the floors' 55 degrees) takes a boulder's sides, but it also takes every cliff: a
// mesa's walls, a canyon's, a hill's side. Those are walls: their snow is the side snow with its pattern, and the dusty veil falls from their top. So the rule is
// kept to short rocks, in these words, relayed 2026-12-23: "only short stuff".
//   - STEEP faces that SHARE A CORNER are ONE ROCK (the same x, y and z, to the unit: the level's faces meet at their corners). Steep is every face the side snow
//     looks at: the rule's, and the upright and overhanging ones beside them. So a slanted run with an upright band over it, in a tall wall, is part of that wall.
//   - A rock's height is from its highest corner to its lowest.
//   - A rock no taller than kAvPxBoulderMost is a BOULDER: its faces that the rule takes join the ground as one sheet of snow.
//   - A taller one is a CLIFF, whole: every face of it stays a wall. So a sheet never meets a wall's coat inside one rock (a boulder that shares a corner with a
//     cliff is part of that cliff).
// One rock, not one face, decides: a tall rock made of small faces is still a cliff, and all of it looks alike.
//
// This file reads no game data of its own: the build-up hands it corners (avpx_weather_buildup.cpp) and so does its test (tests/rock_bodies_test.cpp).

#ifndef ROCK_BODIES_H
#define ROCK_BODIES_H

#include <math.h>
#include <stddef.h>
#include <stdint.h>

#include <unordered_map>
#include <vector>

#include "real_numbers.h"   // IsRealNumber: a place told to be a number by its bits (the game is built with /fp:fast, where a comparison with a none promises nothing)

// The tallest a boulder stands, mm (ours, 2026-12-23: on the level it was picked on, the rocks up to 2.5 m were the boulders, the ramps and the chamfers, and the
// walls of rock began at 3.2 m). The build-up's log says each level's tallest boulder and lowest cliff, so the line can be read against another level
static const int kAvPxBoulderMost = 3000;
static const int kAvPxRockMostCorners = 8;   // the most corners of a face that are read (the level list's own most: alien_ways_map.h kAlienWaysMostCorners)

// One face for the grouping: how many corners, and where they are (world mm; y grows down). The arrays are the caller's and must outlive the call
struct AvPxRockFaceCorners
{
	int corners;
	const int *x, *y, *z;
};

// The faces grouped into rocks
struct AvPxRockBodies
{
	std::vector<int> rockOf;         // for each face: its rock's number, from 0; -1 for a face that could not be read (under 3 corners, over the most, no arrays)
	std::vector<long long> top;      // for each rock: its highest corner's y (the least: y grows down)
	std::vector<long long> bottom;   // for each rock: its lowest corner's y
	std::vector<int> faces;          // for each rock: how many faces it has
};

// How tall a rock stands, mm (0 for a number that is no rock's)
inline long long AvPxRock_Height(AvPxRockBodies const &bodies, int rock)
{
	return rock >= 0 && (size_t)rock < bodies.top.size() ? bodies.bottom[(size_t)rock] - bodies.top[(size_t)rock] : 0;
}

// Is this face a boulder's? (A face that could not be read is no boulder's: it stays what it was, a wall)
inline bool AvPxRock_FaceIsABoulders(AvPxRockBodies const &bodies, size_t face)
{
	int const rock = face < bodies.rockOf.size() ? bodies.rockOf[face] : -1;
	return rock >= 0 && AvPxRock_Height(bodies, rock) <= (long long)kAvPxBoulderMost;
}

// THE GROUPING: every face that shares a corner with another is in that one's rock, and so on through the faces they share corners with. Each corner is looked
// up once in a table of the corners seen so far, so the work grows with the number of faces, never with its square (a level's list is outside input, Tao 3).
// The rocks are numbered in the order their first face comes
inline AvPxRockBodies AvPxRock_Group(const AvPxRockFaceCorners *faces, size_t count)
{
	AvPxRockBodies out;
	out.rockOf.assign(count, -1);

	if (!faces || count == 0)
	{
		return out;
	}

	// each face points at another face of its rock, or at itself when it is the one the rock is known by
	std::vector<size_t> knownBy(count);

	for (size_t i = 0; i < count; i++)
	{
		knownBy[i] = i;
	}

	// the face a rock is known by, found by following the pointers; each one passed is moved a step nearer, so the next search is shorter
	auto const rockKnownBy = [&knownBy](size_t face) -> size_t
	{
		while (knownBy[face] != face)
		{
			knownBy[face] = knownBy[knownBy[face]];
			face = knownBy[face];
		}

		return face;
	};

	auto const readable = [](AvPxRockFaceCorners const &f) -> bool
	{
		return f.corners >= 3 && f.corners <= kAvPxRockMostCorners && f.x && f.y && f.z;
	};

	struct Corner
	{
		int x, y, z;

		bool operator==(Corner const &other) const
		{
			return x == other.x && y == other.y && z == other.z;
		}
	};

	// a number made of a corner's three, well mixed, for the table (two corners with the same number are still told apart by their own three)
	struct CornerNumber
	{
		size_t operator()(Corner const &c) const
		{
			uint64_t mixed = (uint64_t)(uint32_t)c.x * 0x9E3779B97F4A7C15ull;
			mixed ^= (uint64_t)(uint32_t)c.y * 0xC2B2AE3D27D4EB4Full + (mixed << 6) + (mixed >> 2);
			mixed ^= (uint64_t)(uint32_t)c.z * 0x165667B19E3779F9ull + (mixed << 6) + (mixed >> 2);
			return (size_t)(mixed ^ (mixed >> 32));
		}
	};

	std::unordered_map<Corner, size_t, CornerNumber> firstFaceAt;   // a corner -> the first face that had it

	for (size_t i = 0; i < count; i++)
	{
		if (!readable(faces[i]))
		{
			continue;
		}

		for (int c = 0; c < faces[i].corners; c++)
		{
			Corner const corner = { faces[i].x[c], faces[i].y[c], faces[i].z[c] };
			auto const seen = firstFaceAt.find(corner);

			if (seen == firstFaceAt.end())
			{
				firstFaceAt.emplace(corner, i);
			}
			else
			{
				knownBy[rockKnownBy(i)] = rockKnownBy(seen->second);   // the two faces' rocks are one
			}
		}
	}

	std::unordered_map<size_t, int> numberOf;   // the face a rock is known by -> the rock's number

	for (size_t i = 0; i < count; i++)
	{
		if (!readable(faces[i]))
		{
			continue;
		}

		size_t const known = rockKnownBy(i);
		auto const numbered = numberOf.find(known);
		int rock = 0;

		if (numbered == numberOf.end())
		{
			rock = (int)out.top.size();
			numberOf.emplace(known, rock);
			out.top.push_back((long long)faces[i].y[0]);
			out.bottom.push_back((long long)faces[i].y[0]);
			out.faces.push_back(0);
		}
		else
		{
			rock = numbered->second;
		}

		out.rockOf[i] = rock;
		out.faces[(size_t)rock]++;

		for (int c = 0; c < faces[i].corners; c++)
		{
			long long const y = (long long)faces[i].y[c];

			out.top[(size_t)rock] = y < out.top[(size_t)rock] ? y : out.top[(size_t)rock];
			out.bottom[(size_t)rock] = y > out.bottom[(size_t)rock] ? y : out.bottom[(size_t)rock];
		}
	}

	return out;
}

// HOW FAR A PLACE LIES FROM A FACE, squared (mm2), in all three directions: where the place is over the face (seen straight along the way the face looks), its
// distance to the face's plane; else its distance to the face's nearest edge. The face is flat and its corners go round it one way (a level's polygon). A face
// that can't be read, or a place that is no number, is as far as can be (1e30): told by the bits first, as under /fp:fast "a none <= reach" came out true at 64 bits
inline double AvPxRock_FaceDistance2(int corners, const int *x, const int *y, const int *z, double px, double py, double pz)
{
	if (corners < 3 || corners > kAvPxRockMostCorners || !x || !y || !z || !IsRealNumber(px) || !IsRealNumber(py) || !IsRealNumber(pz))
	{
		return 1.0e30;
	}

	// the way the face looks (Newell's sum over its corners), not yet of length 1
	double nx = 0.0, ny = 0.0, nz = 0.0;

	for (int i = 0; i < corners; i++)
	{
		int const j = (i + 1) % corners;

		nx += ((double)y[i] - (double)y[j]) * ((double)z[i] + (double)z[j]);
		ny += ((double)z[i] - (double)z[j]) * ((double)x[i] + (double)x[j]);
		nz += ((double)x[i] - (double)x[j]) * ((double)y[i] + (double)y[j]);
	}

	double const length = sqrt(nx * nx + ny * ny + nz * nz);

	if (length > 0.0)
	{
		nx /= length;
		ny /= length;
		nz /= length;

		// the place carried straight onto the plane, and which side of each edge it falls on there: all on one side is inside
		double const off = (px - (double)x[0]) * nx + (py - (double)y[0]) * ny + (pz - (double)z[0]) * nz;
		double const onX = px - off * nx, onY = py - off * ny, onZ = pz - off * nz;
		int oneSide = 0, otherSide = 0;

		for (int i = 0; i < corners; i++)
		{
			int const j = (i + 1) % corners;
			double const ex = (double)x[j] - (double)x[i], ey = (double)y[j] - (double)y[i], ez = (double)z[j] - (double)z[i];
			double const wx = onX - (double)x[i], wy = onY - (double)y[i], wz = onZ - (double)z[i];
			double const side = (ey * wz - ez * wy) * nx + (ez * wx - ex * wz) * ny + (ex * wy - ey * wx) * nz;

			oneSide += side > 0.0 ? 1 : 0;
			otherSide += side < 0.0 ? 1 : 0;
		}

		if (oneSide == 0 || otherSide == 0)
		{
			return off * off;
		}
	}

	double best = 1.0e30;

	for (int i = 0; i < corners; i++)
	{
		int const j = (i + 1) % corners;
		double const ex = (double)x[j] - (double)x[i], ey = (double)y[j] - (double)y[i], ez = (double)z[j] - (double)z[i];
		double const length2 = ex * ex + ey * ey + ez * ez;
		double t = length2 > 0.0 ? ((px - (double)x[i]) * ex + (py - (double)y[i]) * ey + (pz - (double)z[i]) * ez) / length2 : 0.0;

		t = t < 0.0 ? 0.0 : (t > 1.0 ? 1.0 : t);

		double const dx = (double)x[i] + t * ex - px, dy = (double)y[i] + t * ey - py, dz = (double)z[i] + t * ez - pz;
		double const d2 = dx * dx + dy * dy + dz * dz;

		best = d2 < best ? d2 : best;
	}

	return best;
}

#endif
