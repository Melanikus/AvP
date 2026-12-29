// water_open_edges.h: THE OPEN EDGES OF THE ONE WATER SURFACE'S MESH, found without sorting every edge. Written 2026-12-29 for the AvP port.
//
// An OPEN EDGE is an edge of one triangle only: where the mesh ends. The one water surface's maker asks for them to hang its falls from the brinks
// (water_faces.h). The finder it used (flood_snow_view.h FindOpenEdges) sorts every edge of the mesh, about three million on a level of a million
// triangles: measured at a ninth of a second a time, of the level's load. Here is the same answer by counting, six times sooner on the same levels.
//
// "The same" is exact: the same edges, in the same order, each as the same three numbers. The surface's falls are made in the order of this list, so
// another order would be another mesh; the test holds the two finders to one another, entry for entry (tests/water_open_edges_test.cpp).
//
// Pure: it reads the list it is handed and nothing of the game. No table here is sized by a number out of the list (Tao 3): every corner's number is asked
// against the corners' count first, and a list that fails is given no answer, so the caller keeps the sorting finder, which takes any number as it comes.

#ifndef WATER_OPEN_EDGES_H
#define WATER_OPEN_EDGES_H

#include <stddef.h>
#include <stdint.h>

#include <algorithm>
#include <vector>

// indices: three a triangle; cornerCount: how many corners the mesh has. OpenEdge: three numbers in this order: the edge's two corners in its triangle's own
// turn (a, then b), and where its triangle begins in the list (flood_snow_view.h SnowOpenEdge is one).
//
// HOW IT IS THE SORT'S OWN ORDER. The sorting finder makes, for every edge, a pair: its two corners' numbers with the lower first, and its place in the
// list; it sorts all the pairs and keeps the edges that stand alone, in the sorted order. No two pairs are equal (each has its own place), so that order is
// one order and no other: by the lower corner, then the higher, then the place. Here the edges are counted by their lower corner (one walk), laid out by it (a
// second, which leaves each lower corner's edges in the order of their place), and each lower corner's few are put in order by their other corner, keeping
// the order of place among equals. An edge whose two corners are one corner is passed over, as there.
//
// False, and nothing made, when the list is not three a triangle, is as long as 2^32 or longer, or names a corner at or past cornerCount; and with nowhere to put the answer.
template <class OpenEdge>
inline bool AvPxSurface_OpenEdges(const uint32_t *indices, size_t indexCount, size_t cornerCount, std::vector<OpenEdge> *open)
{
	if (!open)
	{
		return false;
	}

	open->clear();

	if (!indices || indexCount % 3u != 0u || cornerCount == 0 || cornerCount >= (size_t)0xFFFFFFFFu || indexCount >= (size_t)0xFFFFFFFFu)
	{
		return false;
	}

	for (size_t i = 0; i < indexCount; i++)
	{
		if ((size_t)indices[i] >= cornerCount)
		{
			return false;
		}
	}

	// 1. how many edges each corner is the lower corner of, then where each corner's edges begin
	std::vector<uint32_t> start(cornerCount + 1u, 0u);

	for (size_t t = 0; t + 2u < indexCount; t += 3u)
	{
		for (size_t e = 0; e < 3u; e++)
		{
			uint32_t const a = indices[t + e], b = indices[t + (e + 1u) % 3u];

			if (a != b)
			{
				start[(size_t)(a < b ? a : b) + 1u]++;
			}
		}
	}

	for (size_t c = 0; c < cornerCount; c++)
	{
		start[c + 1u] += start[c];
	}

	// 2. laid out by the lower corner: each edge's other corner and its place in the list. The list is walked in its own order, so within one lower corner the
	// edges lie in the order of their place
	struct Half
	{
		uint32_t other;
		uint32_t place;
	};

	std::vector<Half> halves(start[cornerCount]);
	std::vector<uint32_t> next(start.begin(), start.end() - 1);

	for (size_t t = 0; t + 2u < indexCount; t += 3u)
	{
		for (size_t e = 0; e < 3u; e++)
		{
			uint32_t const a = indices[t + e], b = indices[t + (e + 1u) % 3u];

			if (a != b)
			{
				Half const half = { a < b ? b : a, (uint32_t)(t + e) };

				halves[next[a < b ? a : b]++] = half;
			}
		}
	}

	// 3. each lower corner's edges in order by the other corner, the order of place kept among equals: the library's STABLE sort, which keeps that order by
	// its own promise. A corner has a handful of edges on a level as levels are; a level built to hurt can weld one corner into a fan of a hundred thousand
	// slivers, and a plain way of putting them in order would then cost the square of that. (Among equals, one lower corner and one other corner, the group
	// is two or more and none of them is open, so the order among equals never reaches the list; it is kept only so the order is the sort's, whole.) Then the
	// edges that stand alone
	for (size_t c = 0; c < cornerCount; c++)
	{
		uint32_t const from = start[c], to = start[c + 1u];

		std::stable_sort(halves.begin() + from, halves.begin() + to, [](Half const &a, Half const &b) { return a.other < b.other; });

		for (uint32_t i = from; i < to;)
		{
			uint32_t j = i + 1u;

			while (j < to && halves[j].other == halves[i].other)
			{
				j++;
			}

			if (j - i == 1u)
			{
				size_t const at = (size_t)halves[i].place, t = at - at % 3u;
				OpenEdge const edge = { indices[at], indices[t + (at - t + 1u) % 3u], t };

				open->push_back(edge);
			}

			i = j;
		}
	}

	return true;
}

#endif   // WATER_OPEN_EDGES_H
