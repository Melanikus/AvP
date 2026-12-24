// water_under_cover.h: WATER UNDER COVER: which cell the water passes to, when a place has a ground under its roof. Written 2026-12-23 for the AvP port (the rain and snow proof of concept).
//
// Asked for in these words, relayed: "water has maps on all rooms right, may not rain there but it still has a map so water can flow under a bridge (or the inside of the bunker)".
// The card's water (card_material.h) has one ground a cell: the first face under the sky. Under a bridge's deck, or a bunker's roof, there is a second ground the rain never
// reaches and the yard's water should run onto. So a cell can have TWO grounds, on two SHEETS:
//   sheet 0: the ground under the sky, as always (open: it takes rain);
//   sheet 1: the ground under that one's cover, where there is one (it takes no rain; it only receives).
// Water moves between a cell and the cell beside it. With two sheets, "the cell beside it" is a choice: beside a bridge, the yard's neighbour is the ground UNDER the deck (the
// same height), not the deck (metres up). This file makes that choice, once, for every cell, sheet and way: a TABLE of neighbours. Nothing here knows a polygon or a picture: it
// takes the two sheets' grounds as plain numbers and asks its caller whether a wall stands between two places, so its rule is tested on its own (tests/water_under_cover_test.cpp).
//
// THE RULE, for each pair of cells side by side (each side of the pair has up to two grounds), in this order:
//   1. Both open under the sky and their grounds within the pipe's limit of each other: they are a pair, as they always were. (Today's water is never rerouted.)
//   2. Both have a ground under cover, within the limit, and no wall between: a pair (under the deck, along the room's floor).
//   3. A ground under the sky on one side and a ground under cover on the other, both still without a partner on this side, within the limit, no wall between: a pair. This is the
//      way IN: the yard's cell and the ground under the deck's edge; the yard's cell and the room's first cell at a doorway.
//   F. THE FALLS UNDER COVER (2026-12-23, asked about in these words, relayed: "the water choose to go down one set of stairs and not the other"): two grounds side by
//      side FURTHER apart than the limit, at least one of them under cover, both still without a partner on this side, no wall between: a pair all the same. The card's
//      pipes pass water between a pair with a ground under cover whatever the step (snowCardFlux.psh): down it while the pool below lies under the step, both ways once
//      that pool has risen over it. So water runs down a stair and off a ledge indoors, and a lower hall fills from the upper one. Three kinds:
//        both under cover: a step or a stair inside;
//        under cover high, open ground low: off a covered ledge into the yard;
//        open ground high, under cover low, ONLY WITH HEADROOM: the low ground's own cover (that cell's ground under the sky) stands more than
//        kAvPxUnderCoverHeadroom over the high ground, so water at the yard's level can run in under it: the yard into a sunken room, down a stairwell. Without it the
//        pair is a roof's edge and the room under that same roof, and the roof's water does not fall through the ceiling.
//   4. Both open under the sky, further apart than the limit, and both still without a partner on this side: a pair, as they always were (the card itself decides what passes
//      such a step: a lip's fall, or a pool risen over it).
// A place has AT MOST ONE partner on each side, and the partner's partner back is that place: what one sends the other gets, so nothing is made or lost.
// What rule 3 takes from today: a deck's cell whose yard neighbour is paired with the ground under the deck has no partner on that side. Its water still falls off the deck
// by its lip (a lip names its low cell itself), but a pool in the yard risen over the deck no longer runs back onto it there.
// A WALL is asked only for pairs with a ground under cover (rules 2 and 3): open ground keeps today's rule, which asks for none.

#ifndef WATER_UNDER_COVER_H
#define WATER_UNDER_COVER_H

#include <math.h>
#include <stddef.h>
#include <stdint.h>

#include <vector>

#include "real_numbers.h"   // IsNaN: a number told to be a none by its bits (the game is built with /fp:fast, where no comparison is promised to catch one)

int const kAvPxUnderCoverWays = 4;            // a cell's four sides, in the flux's order (snowCardFlux.psh): toward +x, -x, +z, -z
int32_t const kAvPxUnderCoverNone = -1;       // no partner on that side
int const kAvPxUnderCoverMostCells = 1 << 21; // the most cells a map has (the build-up's own cap, avpx_weather_buildup.h kAvPxBuildUpMostCells): past it no table is made
double const kAvPxUnderCoverHeadroom = 500.0; // mm (ours): open ground falls in under a cover only when that cover stands more than this over it (rule F)

// What stands between two places side by side, as the caller finds it from the level
enum AvPxUnderCoverBetween
{
	kAvPxUnderCoverClear = 0,   // nothing: water passes
	kAvPxUnderCoverKerb = 1,    // something low: water passes over it
	kAvPxUnderCoverWall = 2,    // a wall: nothing passes
	kAvPxUnderCoverDoor = 3     // a door's face where it stands shut: nothing passes (counted apart: a door can open)
};

// A DOOR'S CELL (2026-12-23): a cell whose ground under the sky is a door's moving face, with a second ground under it. While that door is open the face is gone
// and what stood on it falls to the ground under (snowCardDoors.psh). The door's number for such a cell, 1 to most; 0 for every other cell: one that is not open
// to the sky, one with no second ground (nothing to fall to: its water stays where it is), one whose floor is no door's, a door's number that is none
inline int AvPxUnderCover_DoorOfCell(bool openToTheSky, bool hasSecondGround, int doorOfItsFloor, int most)
{
	return (openToTheSky && hasSecondGround && doorOfItsFloor >= 1 && doorOfItsFloor <= most) ? doorOfItsFloor : 0;
}

// The table and what was counted while it was made. A PLACE is a ground's number: sheet x cells + cell
struct AvPxUnderCoverLinks
{
	std::vector<int32_t> next;        // for each place and each of its four sides (place x 4 + side): the place the water passes to, or kAvPxUnderCoverNone
	long long openPairs = 0;          // rule 1: open ground side by side within the limit
	long long openFarPairs = 0;       // rule 4: open ground side by side past the limit, kept as a pair
	long long underPairs = 0;         // rule 2
	long long crossPairs = 0;         // rule 3: the ways in
	long long openFarLost = 0;        // open pairs past the limit that rule 3 took a side from (see the top)
	long long stoppedByWall = 0;      // pairs of rules 2 and 3 a wall stopped
	long long stoppedByDoor = 0;      // and a shut door's face
	long long kerbsOver = 0;          // pairs of rules 2 and 3 made over something low
	long long underPastLimit = 0;     // grounds under cover side by side, further apart than the limit, both free: a step inside a room (rule F asks for a wall, then pairs them)
	long long underFalls = 0;         // rule F: of those, the pairs made: a fall under cover
	long long fallsIn = 0;            // rule F: open ground high, a ground under cover low, with headroom
	long long fallsOut = 0;           // rule F: a ground under cover high, open ground low
	long long noHeadroom = 0;         // rule F: open ground high and a ground under cover low, refused for headroom (a roof and the room under it)
};

// The side that looks back: +x and -x are each other's, +z and -z too
inline int AvPxUnderCover_Back(int side)
{
	return side ^ 1;
}

// Makes the table. cellsX x cellsZ cells; open0[c] 1 where cell c has open ground under the sky and ground0[c] its height; has1[c] 1 where it has a ground under cover and
// ground1[c] its height (heights in mm, y down, each with the water's own small unevenness, as the card has them); limit: the pipe's limit, mm (card_material.h pipeLimit).
// between(sheetA, cellA, sheetB, cellB): what stands between those two places (an AvPxUnderCoverBetween); asked only for pairs with a ground under cover.
// False, and an empty table, when the sizes are not a map's (Tao 3: the numbers come from a level): no cells, more than kAvPxUnderCoverMostCells, an array of another length, or a limit
// that is no number over 0
template <class Between>
bool AvPxUnderCover_Link(int cellsX, int cellsZ, std::vector<uint8_t> const &open0, std::vector<float> const &ground0, std::vector<uint8_t> const &has1,
	std::vector<float> const &ground1, double limit, Between between, AvPxUnderCoverLinks *links)
{
	*links = AvPxUnderCoverLinks();

	if (cellsX < 1 || cellsZ < 1 || (long long)cellsX * (long long)cellsZ > (long long)kAvPxUnderCoverMostCells || IsNaN(limit) || !(limit > 0.0) || !(limit < 1e9))
	{
		return false;
	}

	size_t const cells = (size_t)cellsX * (size_t)cellsZ;

	if (open0.size() != cells || ground0.size() != cells || has1.size() != cells || ground1.size() != cells)
	{
		return false;
	}

	links->next.assign(cells * 2u * (size_t)kAvPxUnderCoverWays, kAvPxUnderCoverNone);
	std::vector<int32_t> &next = links->next;

	for (int cz = 0; cz < cellsZ; cz++)
	{
		for (int cx = 0; cx < cellsX; cx++)
		{
			size_t const c = (size_t)cz * (size_t)cellsX + (size_t)cx;

			// each pair once: this cell with the one toward +x (side 0), then with the one toward +z (side 2)
			for (int side = 0; side < kAvPxUnderCoverWays; side += 2)
			{
				if ((side == 0 && cx + 1 >= cellsX) || (side == 2 && cz + 1 >= cellsZ))
				{
					continue;
				}

				size_t const n = side == 0 ? c + 1u : c + (size_t)cellsX;
				int const back = AvPxUnderCover_Back(side);
				bool const there[2][2] = { { open0[c] != 0, has1[c] != 0 }, { open0[n] != 0, has1[n] != 0 } };   // [this cell or the next][sheet]
				// (THE DOOR: each height's bits asked once, here: one that is no number is held as 0 and marked unsure, and every comparison of a height below asks the mark
				// first, so none compares a none: the game is built with /fp:fast, where that may come out either way)
				bool const sure[2][2] = { { IsRealNumber(ground0[c]), IsRealNumber(ground1[c]) }, { IsRealNumber(ground0[n]), IsRealNumber(ground1[n]) } };
				double const height[2][2] = { { sure[0][0] ? (double)ground0[c] : 0.0, sure[0][1] ? (double)ground1[c] : 0.0 }, { sure[1][0] ? (double)ground0[n] : 0.0, sure[1][1] ? (double)ground1[n] : 0.0 } };

				// whether a ground of this cell (sheet a) and one of the next (sheet b) are both there, both without a partner on this side, and within the limit
				// (a height that is no number is within nothing)
				auto bothFree = [&](int a, int b)
				{
					return there[0][a] && there[1][b] && next[((size_t)a * cells + c) * 4u + (size_t)side] == kAvPxUnderCoverNone
						&& next[((size_t)b * cells + n) * 4u + (size_t)back] == kAvPxUnderCoverNone;
				};
				auto within = [&](int a, int b)
				{
					return sure[0][a] && sure[1][b] && fabs(height[0][a] - height[1][b]) <= limit;
				};
				auto join = [&](int a, int b)
				{
					next[((size_t)a * cells + c) * 4u + (size_t)side] = (int32_t)((size_t)b * cells + n);
					next[((size_t)b * cells + n) * 4u + (size_t)back] = (int32_t)((size_t)a * cells + c);
				};
				// a pair with a ground under cover: made unless something stands between
				auto joinUnderCover = [&](int a, int b)
				{
					int const stands = between(a, c, b, n);

					if (stands == kAvPxUnderCoverWall)
					{
						links->stoppedByWall++;
						return false;
					}

					if (stands == kAvPxUnderCoverDoor)
					{
						links->stoppedByDoor++;
						return false;
					}

					links->kerbsOver += stands == kAvPxUnderCoverKerb ? 1 : 0;
					join(a, b);
					return true;
				};

				// 1. open ground within the limit: today's pair
				bool const openNear = bothFree(0, 0) && within(0, 0);

				if (openNear)
				{
					join(0, 0);
					links->openPairs++;
				}

				// 2. under cover on both sides
				if (bothFree(1, 1))
				{
					if (!within(1, 1))
					{
						links->underPastLimit++;

						if (joinUnderCover(1, 1))   // F: a step or a stair inside
						{
							links->underFalls++;
						}
					}
					else if (joinUnderCover(1, 1))
					{
						links->underPairs++;
					}
				}

				// 3. the ways in: open ground on one side, ground under cover on the other
				if (bothFree(0, 1) && within(0, 1) && joinUnderCover(0, 1))
				{
					links->crossPairs++;
				}

				if (bothFree(1, 0) && within(1, 0) && joinUnderCover(1, 0))
				{
					links->crossPairs++;
				}

				// F. the falls between open ground and a ground under cover, further apart than the limit. a: this cell's sheet, b: the next cell's
				auto fall = [&](int a, int b)
				{
					if (!bothFree(a, b) || within(a, b) || !sure[0][a] || !sure[1][b] || !(fabs(height[0][a] - height[1][b]) < 1e9))   // (a height that is no number is no fall)
					{
						return;
					}

					int const openEnd = a == 0 ? 0 : 1, underEnd = 1 - openEnd;                  // which cell of the two has the open ground of this pair
					bool const openIsHigh = height[openEnd][0] < height[underEnd][1];           // y grows down: higher is less

					if (openIsHigh)
					{
						// the low ground's own cover is its cell's ground under the sky; with none known there is no headroom to tell
						if (!there[underEnd][0] || !sure[underEnd][0] || !(height[openEnd][0] - height[underEnd][0] > kAvPxUnderCoverHeadroom))
						{
							links->noHeadroom++;
							return;
						}
					}

					if (joinUnderCover(a, b))
					{
						links->fallsIn += openIsHigh ? 1 : 0;
						links->fallsOut += openIsHigh ? 0 : 1;
					}
				};

				fall(0, 1);
				fall(1, 0);

				// 4. open ground past the limit: today's pair still, where rules 3 and F took neither side
				if (there[0][0] && there[1][0] && !openNear)
				{
					if (bothFree(0, 0))
					{
						join(0, 0);
						links->openFarPairs++;
					}
					else
					{
						links->openFarLost++;
					}
				}
			}
		}
	}

	return true;
}

// WHICH SHEET HOLDS THE WATER ROUND A PLACE (2026-12-23, asked about in these words, relayed: "The underwater shader doesn't work indoors too"). The look under
// the water asks the card for the pool's level where the eye is, and it asked the first sheet alone: in a room the eye lies metres under that sheet's ground
// (the roof's top), so it found no pool and a flooded corridor looked dry from inside the water. The second sheet's water is the one round a place when the
// place's cell has a ground under cover and the place lies under the cell's first ground by more than `margin` (y grows down: under is a larger y), or the
// cell has no first ground at all; else the first sheet's. margin: the first ground's own unevenness inside a cell, a few tens of mm: an eye is never under a
// ground it stands on, so a place under the first ground at all is in the room. It is NOT the reader's reach: where a ceiling is one polygon thick the roof's
// top and the room's ceiling are one plane, and a wider margin hands the top of a flooded room to the pool on the roof's back. 0 the first sheet, 1 the second
inline int AvPxUnderCover_SheetOfPlace(bool hasFirst, double firstGroundY, bool hasSecond, double placeY, double margin)
{
	if (!hasSecond || IsNaN(placeY) || IsNaN(margin))
	{
		return 0;
	}

	return (!hasFirst || IsNaN(firstGroundY) || placeY > firstGroundY + margin) ? 1 : 0;
}

// How many grounds under cover have no partner on any side: found by the second line, but no water can reach them (a shelf, a ledge in a room, a room behind walls)
inline long long AvPxUnderCover_Alone(AvPxUnderCoverLinks const &links, std::vector<uint8_t> const &has1)
{
	size_t const cells = has1.size();
	long long alone = 0;

	if (links.next.size() != cells * 2u * (size_t)kAvPxUnderCoverWays)
	{
		return 0;
	}

	for (size_t c = 0; c < cells; c++)
	{
		if (has1[c])
		{
			size_t const at = (cells + c) * 4u;
			alone += (links.next[at] == kAvPxUnderCoverNone && links.next[at + 1u] == kAvPxUnderCoverNone && links.next[at + 2u] == kAvPxUnderCoverNone
				&& links.next[at + 3u] == kAvPxUnderCoverNone) ? 1 : 0;
		}
	}

	return alone;
}

#endif
