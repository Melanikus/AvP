// water_pairs.h: THE ONE RULE OF NEIGHBOURS of the water's field: which place passes water to which. Written 2026-12-29 for the AvP port.
//
// WHY. The water's field is places (a floor's piece in a cell of the map) and a table that says which place passes water to which. That table was
// made by kinds: ground under the sky by one rule, ground under a cover by another, the way in between them by a third, the falls under cover by a
// fourth (water_under_cover.h), so the same floor could pass water or not by which kind its cell happened to be. Here there is ONE rule for every two
// places, from the geometry alone.
//
//   WHERE TWO FLOORS MEET. Each place says which stretches of each side of its cell its floor reaches (in mm along that side, from the cell's low
//   corner). Seen from above, a stretch of one place may lie along the stretches of several places of the cell beyond: floors stacked over one
//   another, rooms side by side. So a side is taken A PIECE AT A TIME (cut wherever a stretch or a wall begins or ends), and on each piece each place
//   has ONE place across it:
//     the nearest in height of those within ONE CELL OF RISE of it (the cell's own size: its floor goes on there, by a step up or down; of two as
//     near, the lower, since water runs down);
//     with none so near, the highest of those under it (the first floor under its brink).
//   Places further over it than a cell of rise are not its to choose: it is theirs, where their fall lands. TWO PLACES HAVE A WAY where either is the
//   other's place across. So a storey passes to its own storey and never through the floor to the one under it, and a corridor passes to each of two
//   rooms that open on it side by side.
//
//   THE CREST of a way is the height water must reach to pass. On a piece with no wall it is the higher of the two grounds. A WALL standing there (its
//   foot at or under that height, its top over it) lifts the crest to the wall's top, and so does a wall standing on that one, as far as they go. So a
//   kerb, a door's sill and a parapet are weirs: the way is there, and water passes once it stands over them. A face that only spans from the lower
//   ground up to the higher is the step itself (a riser) and lifts nothing; a face whose foot hangs over the water (a lintel) leaves the way under
//   it open.
//
//   WALLS SHUT A PIECE when they leave no opening: when the crest they lift it to is at or over THE TOP OF THE OPENING, which is the lower of the two
//   places' ceilings. A ceiling that is not over the higher ground is no measure of the opening and is left out (a fall may land on a floor whose
//   ceiling is under the brink: the way is there, one way for ever). Under open sky on both sides there is no top, and every wall is a weir.
//
//   A WAY'S CREST is the lowest of its open pieces', and ITS WIDTH the length of the pieces at that crest. (A kerb beside a gap: the way is the gap.
//   Once the water stands over the kerb too this is too narrow; it is right for when the water first passes, which is what decides where it goes.)
//   EACH WAY SAYS WHO CAN SEND OVER IT: each end whose room reaches the crest (a place open above reaches any height; one under a ceiling, up to it).
//   The higher place always can. The lower can only when its ceiling is at or over the crest: a pool can rise no higher than its ceiling.
//
//   LEVEL OR FALL: a way between grounds within one cell of rise is LEVEL; further apart it is a FALL.
//
// THE LIST OF WAYS IS THE TRUTH. What walks the field (water_reach.h) reads the list.
//
// THE FOUR SLOTS are the card's table as it is today: one partner for each place on each side of its cell. They are made from the list, and they
// may not hold it all:
//   LEVEL PAIRS first: nearest in height first; of two as near, the wider way; only last the order the places were given in, so the same level
//   always gives the same table. A place is in ONE level pair a side, and its partner's partner back is the place itself.
//   EVERY OTHER WAY goes into ONE slot: the higher place's, which then PASSES TO the lower (a fall; and where a place's near partner was taken by
//   another, a short fall of less than a cell: tests/water_pairs_test.cpp, row 6b); where the higher place's slot is taken, into the lower place's,
//   which then names the higher (two rooms at a corridor's own height: the second room's slot names the corridor, row 10).
//   A WAY THAT FITS NO SLOT IS COUNTED (ways left out), with the most ways of one place on one side, and the most ways that end at one place's
//   side while held in the other place's slot (its landings). With none left out the four slots hold the field; with any, the card's table must
//   become a list. The count decides, level by level.
// NOTHING OF THE CARD READS THE CREST YET: until the piece that sends this table to the card, the card's table is the older one.
//
// Heights are in mm with y growing DOWN, as everywhere in the level: the higher of two grounds is the smaller number, and so is a ceiling over a floor.
//
// A LEVEL IS OUTSIDE INPUT (Tao 3). A place whose cell is not the map's, or whose ground or room is no number, or whose room is less than none; a
// stretch that is no number, runs backwards or lies past its side's ends; a wall that is no number, in no cell, on no side, whose stretch runs
// backwards or whose top lies under its foot: each is refused ALONE and counted, and the rest is made. A wall on a side at the map's own edge stands
// between no two cells and is passed over. Every list here is as long as the places, the stretches and the walls given need, counted first: nothing
// is as long as the map, and nothing has a picked most. Nothing of the game is in here, so a test reaches it (tests/water_pairs_test.cpp).

#ifndef WATER_PAIRS_H
#define WATER_PAIRS_H

#include <math.h>
#include <stddef.h>
#include <stdint.h>

#include <algorithm>
#include <vector>

#include "real_numbers.h"   // IsRealNumber: a number told to be one by its bits (the game is built with /fp:fast, where no comparison is promised to catch a none)

int const kAvPxPairsSides = 4;           // a cell's four sides, in the table's order: toward +x, -x, +z, -z (a side's opposite is the side with its last bit turned)
int32_t const kAvPxPairsNone = -1;       // no place, no way
double const kAvPxPairsUnit = 1.0;       // mm: the level's own unit (its corners are whole mm). A wall whose foot hangs less than this over where the water stands, stands there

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

// A WAY between two places in cells side by side
struct AvPxPairsWay
{
	int32_t a = kAvPxPairsNone, b = kAvPxPairsNone;   // a: the place in the cell nearer the map's low corner; b: the place in the cell beyond it
	uint8_t alongZ = 0;             // 0: b's cell is the next toward +x (the way is on a's side +x and b's side -x); 1: the next toward +z
	uint8_t level = 0;              // 1: their grounds are within one cell of rise; 0: a fall
	uint8_t fromA = 0, fromB = 0;   // 1: that place's room reaches the crest, so water can pass from it
	float width = 0.0f;             // mm: the length of its pieces at the crest
	double crest = 0.0;             // the height water must reach to pass
};

// WHAT IS MADE: the list of ways, and the four slots (place x 4 + side)
struct AvPxPairsMade
{
	std::vector<AvPxPairsWay> ways;    // every way: in the order of a's cell, then toward +x before toward +z, then a, then b, as the places were given

	std::vector<int32_t> level;        // the slot's level partner, or none
	std::vector<int32_t> passTo;       // the place the slot passes to when it has no level partner (a fall; or the higher place, where that one's slot was taken), or none
	std::vector<int32_t> wayOf;        // which of `ways` the slot holds (its width, its crest, who can send), or none

	long long levelPairs = 0;          // ways held in both places' slots
	long long falls = 0;               // ways held in the higher place's slot
	long long heldByLower = 0;         // ways held in the slot of the place that is not the higher (the higher place's slot was taken)
	long long waysLeftOut = 0;         // ways that fit no slot: over 0, the four slots do not hold the field
	long long shutByWalls = 0;         // two places each other's place across with no piece left open
	long long waysOverAWall = 0;       // ways whose crest is a wall's top (kerbs, sills, parapets)
	long long placesRefused = 0, stretchesRefused = 0, wallsRefused = 0;
	int mostWays = 0;                  // the most ways of one place on one side
	long long sidesWithTwoWays = 0;    // places' sides with two ways or more
	int mostLandings = 0;              // the most ways that end at one place's side while held in the other place's slot
	long long mostWallsOnASide = 0;    // the most walls standing between two cells
	long long piecesAsked = 0;         // pieces of sides looked at, each once for every place that reaches it (what the making costs)
};

// Whether a stretch is one the rule can use: two numbers, running forwards, inside its side's ends
inline bool AvPxPairs_GoodStretch(AvPxPairsStretch const &s, double cellSize)
{
	return IsRealNumber(s.from) && IsRealNumber(s.to) && s.from >= 0.0f && (double)s.to <= cellSize && s.from < s.to;
}

// Whether a place's room reaches a height: open above it reaches any; under a ceiling, up to the ceiling
inline bool AvPxPairs_RoomReaches(AvPxPairsPlace const &place, double height)
{
	return !place.roofed || place.ground - place.room <= height;
}

// The stretches list[from .. to) put in order and made one where they touch or overlap, so a length is never counted twice. Gives back where they end
// now (they are fewer or as many). A span that is not the list's own is left alone
inline size_t AvPxPairs_InOrder(std::vector<AvPxPairsStretch> *list, size_t from, size_t to)
{
	if (from > to || to > list->size())
	{
		return from;
	}

	std::sort(list->begin() + (ptrdiff_t)from, list->begin() + (ptrdiff_t)to, [](AvPxPairsStretch const &a, AvPxPairsStretch const &b) { return a.from < b.from || (a.from == b.from && a.to < b.to); });

	size_t kept = from;

	for (size_t i = from; i < to; i++)
	{
		if (kept > from && (*list)[i].from <= (*list)[kept - 1].to)
		{
			(*list)[kept - 1].to = std::max((*list)[kept - 1].to, (*list)[i].to);
		}
		else
		{
			(*list)[kept++] = (*list)[i];
		}
	}

	return kept;
}

// THE PLACE ACROSS: of the places `across` (each a place's number) the one a place at `ground` passes to on a piece. The nearest in height of those
// within a cell of rise (of two as near, the lower; then the first given); with none so near, the highest of those under it; else none
inline int32_t AvPxPairs_Across(double ground, double cellSize, std::vector<AvPxPairsPlace> const &places, std::vector<int32_t> const &across)
{
	int32_t near = kAvPxPairsNone, under = kAvPxPairsNone;
	double nearApart = 0.0, nearDown = 0.0, underGround = 0.0;

	for (int32_t const q : across)
	{
		if (q < 0 || (size_t)q >= places.size())
		{
			continue;
		}

		double const down = places[(size_t)q].ground - ground, apart = fabs(down);   // (down: how far under this place the other lies)

		if (apart <= cellSize)
		{
			if (near == kAvPxPairsNone || apart < nearApart || (apart == nearApart && down > nearDown))
			{
				near = q;
				nearApart = apart;
				nearDown = down;
			}
		}
		else if (down > 0.0 && (under == kAvPxPairsNone || places[(size_t)q].ground < underGround))
		{
			under = q;
			underGround = places[(size_t)q].ground;
		}
	}

	return near != kAvPxPairsNone ? near : under;
}

// THE TABLE MADE. `cellsX` by `cellsZ` cells of `cellSize` mm; the places in any order; the walls in any order. False (and nothing made) only when the
// map itself is none: no cells, a cell size that is no size, or more cells, places or ways than a 32-bit number names
inline bool AvPxPairs_Make(int cellsX, int cellsZ, double cellSize, std::vector<AvPxPairsPlace> const &places, std::vector<AvPxPairsWall> const &walls, AvPxPairsMade *made)
{
	(void)cellsX; (void)cellsZ; (void)cellSize; (void)places; (void)walls;

	if (made)
	{
		*made = AvPxPairsMade();
	}

	return false;   // (the rule by pieces, crests and ways is not written yet: its rows come first)
}

#endif
