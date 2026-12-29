// water_map_near.h: THE FACES NEAR EACH CELL OF THE WATER'S MAP, COUNTED BEFORE ANY IS PUT. Added 2026-12-28 for the AvP port. Pure: water_map.cpp's Bucket
// asks it, and tests/water_map_near_test.cpp pins it.
//
// WHY. The map keeps, for each of its cells, the level's faces whose box covers that cell seen from above: the sky's line through the cell is tried against
// them. A LEVEL'S FACES ARE OUTSIDE INPUT: one face's box may cover the whole map, so a level of many such faces would put the map's cells times their number
// into the lists (a thousand over a map of 512 x 512 cells: 2.6 x 10^8 numbers, 1 GiB), and running out of memory there ends the game. So the cells every
// face covers are counted first, from each face's box alone, in 64 bits, and past kAvPxMapMostNearEntries the map is refused whole and said, before anything
// is put. A corner's place is taken in 64 bits too, so no distance from the map's origin overflows, however far out a hostile corner lies.
#pragma once

#include <algorithm>

// THE MOST, in all (ours, 2026-12-28): 2^25 numbers, 128 MiB of them, far over what the stock levels put (their counts in each run's log: "the faces near
// each cell"), and a bound a 32-bit game can hold beside the rest of the map
long long const kAvPxMapMostNearEntries = 1ll << 25;

// THE CELLS A FACE'S BOX COVERS along one side of a map: from the cell of `low` to the cell of `high` (rounded down: a place before the origin is in a cell
// under 0), held to the map's cells 0 to cells - 1. False when the box lies wholly outside the map, a cell is under 1, or the box is empty
inline bool AvPxMapNear_Side(long long low, long long high, long long origin, long long cell, long long cells, long long *first, long long *last)
{
	if (cell < 1 || cells < 1 || high < low)
	{
		return false;
	}

	auto const cellOf = [cell](long long d) -> long long
	{
		return d >= 0 ? d / cell : -((-d + cell - 1) / cell);
	};

	*first = (std::max)(0ll, cellOf(low - origin));
	*last = (std::min)(cells - 1, cellOf(high - origin));
	return *first <= *last;
}

// THE CELLS A FACE'S BOX COVERS on the map, across and along (each held to the map, above), and how many: 0 when it covers none
inline long long AvPxMapNear_Cells(long long lowX, long long highX, long long lowZ, long long highZ, long long originX, long long originZ, long long cell,
	long long cellsX, long long cellsZ, long long *x0, long long *x1, long long *z0, long long *z1)
{
	if (!AvPxMapNear_Side(lowX, highX, originX, cell, cellsX, x0, x1) || !AvPxMapNear_Side(lowZ, highZ, originZ, cell, cellsZ, z0, z1))
	{
		return 0;
	}

	return (*x1 - *x0 + 1) * (*z1 - *z0 + 1);
}

// a running count with one face's cells added, held at one past the most so no sum of any number of faces can overflow
inline long long AvPxMapNear_Add(long long count, long long cells)
{
	return count > kAvPxMapMostNearEntries || cells > kAvPxMapMostNearEntries - count ? kAvPxMapMostNearEntries + 1 : count + cells;
}

// whether the map can hold that many in all
inline bool AvPxMapNear_Fits(long long count)
{
	return count >= 0 && count <= kAvPxMapMostNearEntries;
}
