// water_pairs.h: THE ONE RULE OF NEIGHBOURS of the water's field: which place passes water to which. Written 2026-12-29 for the AvP port.
//
// WHY. The water's field is places (a floor's piece in a cell of the map) and a table that says, for each place and each side of its cell, the place it
// passes water to. That table was made by kinds: ground under the sky by one rule, ground under a cover by another, the way in between them by a
// third, the falls under cover by a fourth (water_under_cover.h), so the same floor could pass water or not by which kind its cell happened to be.
// Here there is ONE rule for every pair of places, from the geometry alone:
//
//   TWO PLACES IN CELLS SIDE BY SIDE PASS WATER WHEN THEIR FLOORS MEET ALONG THE CELLS' COMMON SIDE. Each place says which stretches of each side of its
//   cell its floor reaches (in mm along that side, from the cell's low corner). Where a stretch of one overlaps a stretch of the other, they meet, and
//   the length they share is THE WAY'S WIDTH.
//
//   A WALL STOPS THEM where it stands on that side and RISES ABOVE THE HIGHER of the two grounds, with its foot at or under that ground. A face that
//   only spans from the lower ground up to the higher is the step itself (a riser) and stops nothing; a face whose foot hangs over the higher ground (a
//   lintel) leaves the way under it open. The wall's own stretch is taken out of the width; with none left there is no pair.
//
//   BY THEIR HEIGHTS: within ONE CELL OF RISE (the cell's own size: a slope of one in one over the cell) they are a LEVEL PAIR, and water passes both
//   ways. Further apart it is a FALL, from the higher place to the lower. The lower place FILLS BACK up a fall only when its own room reaches the higher
//   floor's height: a pool can rise no higher than its ceiling.
//
//   WHO IS WHOSE PARTNER where floors are stacked: level pairs are made nearest in height first; of two equally near, the one that shares the longer
//   stretch; and only last the order the places were given in, so the same level always gives the same table. A place is in ONE level pair a side at
//   most, and its partner's partner back is the place itself with the same width: what one sends the other gets. A place with no level partner on a
//   side falls onto the HIGHEST lower place it meets there (the first floor under its brink).
//
//   A PLACE CAN BE GIVEN WATER FROM ONE SIDE BY MORE THAN ONE PLACE: its level partner there, and a floor over that partner whose brink is on the same
//   side (a balcony over a doorway). The table says each giver's own way; the most givers of one place on one side are counted, since whatever is sent
//   to the card must name them all.
//
// Heights are in mm with y growing DOWN, as everywhere in the level: the higher of two grounds is the smaller number.
//
// A LEVEL IS OUTSIDE INPUT (Tao 3). A place whose cell is not the map's, or whose ground or room is no number; a stretch that is no number, runs
// backwards or lies past its side's ends; a wall that is no number, in no cell, on no side: each is refused ALONE and counted, and the rest is made.
// Every list here is sized from a count made first: nothing has a picked most. Nothing of the game is in here, so a test reaches it
// (tests/water_pairs_test.cpp).

#ifndef WATER_PAIRS_H
#define WATER_PAIRS_H

#include <math.h>
#include <stddef.h>
#include <stdint.h>

#include <algorithm>
#include <vector>

#include "real_numbers.h"   // IsRealNumber: a number told to be one by its bits (the game is built with /fp:fast, where no comparison is promised to catch a none)

int const kAvPxPairsSides = 4;           // a cell's four sides, in the table's order: toward +x, -x, +z, -z (a side's opposite is the side with its last bit turned)
int32_t const kAvPxPairsNone = -1;       // no partner on that side

// A STRETCH of one side of a cell that a place's floor reaches: from and to, in mm along the side from the cell's low corner (0 to the cell's size)
struct AvPxPairsStretch
{
	float from = 0.0f, to = 0.0f;
};

// A PLACE: a floor's piece in one cell. Its cell (z x the cells across + x), its ground's height, whether a ceiling stands over it and how much room it
// has under that ceiling, and the stretches of each side of its cell that its floor reaches
struct AvPxPairsPlace
{
	int cell = -1;
	double ground = 0.0;
	bool roofed = false;   // false: open above (its room is endless, and `room` is not read)
	double room = 0.0;     // mm from its ground up to the ceiling over it, when roofed
	std::vector<AvPxPairsStretch> side[kAvPxPairsSides];
};

// A WALL on one side of a cell: the stretch of that side it stands on, the height of its top and of its foot (y down: the top is the smaller number). A
// wall on the side two cells share may be named from either of them
struct AvPxPairsWall
{
	int cell = -1;
	int side = 0;
	float from = 0.0f, to = 0.0f;
	double top = 0.0, foot = 0.0;
};

// THE TABLE: for each place and side (place x 4 + side)
struct AvPxPairsMade
{
	std::vector<int32_t> level;        // its level partner there, or none
	std::vector<int32_t> fallTo;       // the place it falls onto there, or none (never both with a level partner)
	std::vector<float> width;          // the way's width, mm, of whichever of the two it has; 0 with neither
	std::vector<uint8_t> fillsBack;    // 1 when the place it falls onto can fill back up the fall
	long long levelPairs = 0, falls = 0;
	long long stoppedByWall = 0;       // pairs of places that meet along a side and have no way left once the walls are taken out
	long long placesRefused = 0, stretchesRefused = 0, wallsRefused = 0;
	long long placesWithTwoGivers = 0; // places given water from one side by two places or more
	int mostGivers = 0;                // the most givers of one place on one side
};

// THE TABLE MADE (the rule: the top of this file). cellsX, cellsZ: the map's cells across and along; cellSize: a cell's side in mm, which is also the most
// two grounds may differ for a level pair. False, and nothing made, for a map or a cell's size that is none
inline bool AvPxPairs_Make(int cellsX, int cellsZ, double cellSize, std::vector<AvPxPairsPlace> const &places, std::vector<AvPxPairsWall> const &walls, AvPxPairsMade *made)
{
	(void)cellsX; (void)cellsZ; (void)cellSize; (void)places; (void)walls;

	if (made)
	{
		*made = AvPxPairsMade();
	}

	return false;   // (not written yet: the rows come first)
}

#endif
