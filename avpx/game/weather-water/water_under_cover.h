// water_under_cover.h: WATER UNDER COVER: which cell the water passes to, when a place has a ground under its roof. Written 2026-12-23 for the AvP port (the rain and snow proof of concept).
//
// THE WANT: every room has a water map, rained on or not, so that water can flow under a bridge or into a bunker.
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
//   F. THE FALLS UNDER COVER (2026-12-23): two grounds side by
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

#include <algorithm>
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
	kAvPxUnderCoverDoor = 3,    // a door's face where it stands shut: nothing passes (counted apart: a door can open)
	kAvPxUnderCoverNotAsked = 4 // it could not be asked (the asker's budget of tests is spent): the pair keeps the answer it had before walls were asked of it: two
	                            // first faces pass, and a pair with a floor under cover does not. Never a reason of its own to stop water, and counted by the asker
};

// A LINE A MOVER CLOSES (water_movers.h: a track object or a morph door across a doorway is a dam, shut it passes nothing, open it passes as if it were not
// there): answered kAvPxUnderCoverMoverFirst + the mover's slot, past every answer above. The table MAKES a pair so answered and marks both its ends with the
// slot (links->mover); the water's step passes the share the mover closes by how open the mover is. A reader that does not know movers reads such an answer as
// a wall (AvPxUnderCover_OfThreeLines's own rule for an answer it does not know). A fall is never made across one in this version: it is counted as stopped
int const kAvPxUnderCoverMoverFirst = 64;
int const kAvPxUnderCoverMoversMost = 1000;   // movers a level can have: one a strategy block at most, as the game holds them (system.h maxstblocks)

// The mover's slot an answer names, or -1 for an answer that is no mover's
inline int AvPxUnderCover_MoverOf(int answer)
{
	return (answer >= kAvPxUnderCoverMoverFirst && answer < kAvPxUnderCoverMoverFirst + kAvPxUnderCoverMoversMost) ? answer - kAvPxUnderCoverMoverFirst : -1;
}

// WHAT A PAIR IS TOLD, OF THREE LINES ACROSS ITS SIDE (2026-12-24). Two places side by side share a side one cell wide. One line through the two cells'
// middles says little of it: a wall that closes half the side and not its middle stopped nothing, and a post on the middles' line stopped the whole side. So
// the asker draws three lines across the side (the middles', and one to either side of it), and this says what the pair is told of them:
//   - a line is CLEAR where nothing stands on it, or only something low. Water passes where at least one line is clear, and the pair's WIDTH is the clear
//     lines' share of the side: a third, two thirds, or all of it;
//   - what stands: the middles' line's answer where that line is clear, else the first clear line's beside it; with no clear line, the middles' (a wall or
//     a shut door);
//   - a line beside that could not be asked settles nothing: the pair is told what the middles' line alone says, at the whole width where that is clear;
//   - with the middles' line itself not asked, kAvPxUnderCoverNotAsked, and the whole width for a pair that is let pass so.
// A value that is none of the five reads as a wall. width: the share of the side the water has, 0 where nothing passes
inline int AvPxUnderCover_OfThreeLines(int middle, int oneSide, int otherSide, float *width)
{
	auto known = [](int v)
	{
		return (v == kAvPxUnderCoverClear || v == kAvPxUnderCoverKerb || v == kAvPxUnderCoverDoor || v == kAvPxUnderCoverNotAsked) ? v : (int)kAvPxUnderCoverWall;
	};
	auto clear = [](int v) { return v == kAvPxUnderCoverClear || v == kAvPxUnderCoverKerb; };
	int const lines[3] = { known(middle), known(oneSide), known(otherSide) };

	if (lines[0] == kAvPxUnderCoverNotAsked)
	{
		*width = 1.0f;
		return kAvPxUnderCoverNotAsked;
	}

	if (lines[1] == kAvPxUnderCoverNotAsked || lines[2] == kAvPxUnderCoverNotAsked)
	{
		*width = clear(lines[0]) ? 1.0f : 0.0f;
		return lines[0];
	}

	int const clearLines = (clear(lines[0]) ? 1 : 0) + (clear(lines[1]) ? 1 : 0) + (clear(lines[2]) ? 1 : 0);

	*width = (float)clearLines / 3.0f;
	return (clear(lines[0]) || clearLines == 0) ? lines[0] : (clear(lines[1]) ? lines[1] : lines[2]);
}

// A DOOR'S CELL (2026-12-23): a cell whose ground under the sky is a door's moving face, with a second ground under it. While that door is open the face is gone
// and what stood on it falls to the ground under (snowCardDoors.psh). The door's number for such a cell, 1 to most; 0 for every other cell: one that is not open
// to the sky, one with no second ground (nothing to fall to: its water stays where it is), one whose floor is no door's, a door's number that is none
inline int AvPxUnderCover_DoorOfCell(bool openToTheSky, bool hasSecondGround, int doorOfItsFloor, int most)
{
	return (openToTheSky && hasSecondGround && doorOfItsFloor >= 1 && doorOfItsFloor <= most) ? doorOfItsFloor : 0;
}

// THE MOST A COVERED CELL HOLDS (2026-12-28): its water stands no higher than the cover over its ground. The room over a second ground is measured at the level's
// start (water_map.cpp SecondGroundAt: from the ground up to the nearest face over it), and the card holds the cell to the smaller of that room and the
// material's own cap; a full cell takes no more (snowCardFlux.psh StepTakes), so the water that would have run in stays where it is. A cell with no second
// ground, or a room that is no number, keeps the material's cap; a room under a millimetre is a millimetre (a cap is never 0: the card divides by it)
inline float AvPxUnderCover_CapOfCovered(bool hasSecondGround, float room, float materialCap)
{
	if (!hasSecondGround || !IsRealNumber(room))
	{
		return materialCap;
	}

	return room < 1.0f ? 1.0f : (room < materialCap ? room : materialCap);
}

// The table and what was counted while it was made. A PLACE is a ground's number: sheet x cells + cell
struct AvPxUnderCoverLinks
{
	std::vector<int32_t> next;        // for each place and each of its four sides (place x 4 + side): the place the water passes to, or kAvPxUnderCoverNone
	std::vector<int32_t> mover;       // as long as next (AvPxUnderCover_LinkFloors): the slot of the mover that closes a share of that way, or kAvPxUnderCoverNone
	long long openMoverPairs = 0;     // pairs of two first faces made across a mover (rule 1 or 4), marked with its slot
	long long moverPairs = 0;         // and pairs with a floor under cover (rules 2, 3, F)
	long long fallsAcrossMovers = 0;  // falls a mover's line crossed: not made in this version (counted with the falls stopped too)
	long long openPairs = 0;          // rule 1: open ground side by side within the limit
	long long openFarPairs = 0;       // rule 4: open ground side by side past the limit, kept as a pair
	long long underPairs = 0;         // rule 2
	long long crossPairs = 0;         // rule 3: the ways in
	long long openFarLost = 0;        // open pairs past the limit that rule 3 took a side from (see the top)
	long long stoppedByWall = 0;      // pairs of rules 2 and 3 a wall stopped
	long long stoppedByDoor = 0;      // and a shut door's face
	long long openStoppedByWall = 0;  // pairs of two first faces (rules 1 and 4) a wall stopped: asked since 2026-12-24 (before, water passed through a wall under the sky)
	long long openStoppedByDoor = 0;  // and a shut door's face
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

// THE SAME TABLE OVER ANY NUMBER OF SHEETS: SHEETS BY FLOORS (2026-12-24; water_floor_sheets.h says why and gives each floor its sheet). A cell has a stack
// of floors, each on a sheet of its own; the first face under the sky is one of them (sky[cell] names its sheet), and every other one lies UNDER COVER. The
// rule is the one at the top of this file, said of stacks, with one thing more: A WALL IS ASKED OF EVERY PAIR, the two first faces' too (the older maker
// asks none of those, so its water passes through a wall under the sky). On a map of two grounds a cell with nothing standing between two first faces it
// makes the very table AvPxUnderCover_Link makes, pair for pair and count for count (tests/water_under_cover_test.cpp holds that on maps by the thousand).
// For two cells side by side, in this order:
//   1. the two first faces, within the limit: a pair, unless a wall or a shut door's face stands between;
//   2. the floors under cover of the one with those of the other: the pairs of ONE PART first (a floor from wall to wall), then the nearest in height; a
//      pipe within the limit, a fall past it. ONE PART EXCUSES THE HEIGHT, NEVER THE WALL: one slab runs under several rooms, with the walls standing on it;
//   3. a first face with a floor under cover, within the limit, the nearest first: the ways in;
//   F. the falls between a first face and a floor under cover, the nearest first. The first face high: only with headroom, where a floor's COVER is the
//      floor over it in its own cell (for the highest floor under cover, the cell's first face: as it always was);
//   4. the two first faces past the limit, where rules 3 and F took neither side and no wall or shut door's face stands between.
// A PLACE HAS ONE PARTNER A SIDE, and every pair is made from both ends at once, never asked of each end by itself: with a limit as large as a floor's room
// two floors of the next cell can lie within it, and each end asked alone could answer differently. So a partner always names the place back.
// MORE FALLS THAN A FOOT HAS SIDES. A cell of three floors beside an atrium's one sends three waters to one side of that floor, which has one partner
// there. The nearest takes it (rule 2). Each other one is written down as A FALL OF ITS OWN (`falls`: the high place, then the low): one way, for the
// lips' pass, which keeps water as the pipes do. Such a fall is asked of a place left with NO partner on that side, at least one of the two under cover
// (two first faces are the lips' own finder's): onto the highest floor of the next cell that lies under it by more than the limit, when nothing stands
// between and that floor's cover, if it has one, stands more than the headroom over the high place.
struct AvPxUnderCoverFloors
{
	int sheets = 0;                                // the sheets (water_floor_sheets.h)
	std::vector<std::vector<uint8_t> > has;        // [sheet][cell]: 1 where the cell has a floor on that sheet
	std::vector<std::vector<float> > ground;       // its height (mm, y down, with the water's own small unevenness)
	std::vector<std::vector<int32_t> > part;       // the part it belongs to: two floors side by side of one part are one floor
	std::vector<int32_t> sky;                      // [cell]: the sheet of the cell's first face under the sky; under 0 for a cell with none
};

// THE FLOORS' HEIGHTS MADE SOUND AT A READER'S DOOR. The game is built with /fp:fast, where a comparison with a none may come out either way, so a reader that
// compares heights asks each one's bits once, here: a height that is no number is held as 0 and marked unsure, and every comparison of heights asks the marks
// first. What an unsure height gives is what a none gave under precise floating point: within no limit, as far apart as anything, over or under nothing
struct AvPxUnderCoverSoundGrounds
{
	std::vector<std::vector<float> > ground;     // [sheet][cell]: the height, or 0 where it was no number
	std::vector<std::vector<uint8_t> > sure;     // [sheet][cell]: 1 where the height is a number
};

inline AvPxUnderCoverSoundGrounds AvPxUnderCover_SoundGrounds(AvPxUnderCoverFloors const &floors)
{
	AvPxUnderCoverSoundGrounds sound;

	sound.ground = floors.ground;
	sound.sure.resize(floors.ground.size());

	for (size_t s = 0; s < floors.ground.size(); s++)
	{
		sound.sure[s].assign(floors.ground[s].size(), 0);

		for (size_t c = 0; c < floors.ground[s].size(); c++)
		{
			sound.sure[s][c] = IsRealNumber(floors.ground[s][c]) ? 1 : 0;
			sound.ground[s][c] = sound.sure[s][c] ? floors.ground[s][c] : 0.0f;
		}
	}

	return sound;
}

int const kAvPxUnderCoverMostSheets = 8;           // ours: as the tall picture's and the sheets' own (water_floor_sheets.h kAvPxSheetsMost)
// THE HEIGHT HELD WHERE A SHEET HAS NO FLOOR IN A CELL, in place of a none (the game is built with /fp:fast, where a comparison with a none may come out either way,
// so no list holds one as a marker): y grows down, so this is far over every floor, and no place is ever under it. A reader tells "no floor" by it alone
float const kAvPxUnderCoverNoFloor = -1.0e30f;

// (links->next is then cells x sheets x 4 long, a place's number sheet x cells + cell. falls: two numbers a fall, the high place and the low. The counts are
// the same ones, read of stacks: "open" is a first face. between(sheetA, cellA, sheetB, cellB) as above: asked for every pair or fall with an end under cover)
template <class Between>
bool AvPxUnderCover_LinkFloors(int cellsX, int cellsZ, AvPxUnderCoverFloors const &floors, double limit, Between between, AvPxUnderCoverLinks *links, std::vector<int32_t> *falls,
	long long *fallsStopped = nullptr)
{
	*links = AvPxUnderCoverLinks();

	if (falls)
	{
		falls->clear();
	}

	if (fallsStopped)
	{
		*fallsStopped = 0;
	}

	if (cellsX < 1 || cellsZ < 1 || (long long)cellsX * (long long)cellsZ > (long long)kAvPxUnderCoverMostCells || IsNaN(limit) || !(limit > 0.0) || !(limit < 1e9) || floors.sheets < 1
		|| floors.sheets > kAvPxUnderCoverMostSheets)
	{
		return false;
	}

	size_t const cells = (size_t)cellsX * (size_t)cellsZ, sheets = (size_t)floors.sheets;

	if (floors.has.size() != sheets || floors.ground.size() != sheets || floors.part.size() != sheets || floors.sky.size() != cells)
	{
		return false;
	}

	for (size_t s = 0; s < sheets; s++)
	{
		if (floors.has[s].size() != cells || floors.ground[s].size() != cells || floors.part[s].size() != cells)
		{
			return false;
		}
	}

	// (THE DOOR: the heights made sound once, here: no comparison below meets a none)
	AvPxUnderCoverSoundGrounds const sound = AvPxUnderCover_SoundGrounds(floors);

	links->next.assign(cells * sheets * (size_t)kAvPxUnderCoverWays, kAvPxUnderCoverNone);
	links->mover.assign(cells * sheets * (size_t)kAvPxUnderCoverWays, kAvPxUnderCoverNone);
	std::vector<int32_t> &next = links->next;

	// a cell's first face, if it has one that is there
	auto skyOf = [&](size_t cell)
	{
		int32_t const s = floors.sky[cell];

		return (s >= 0 && (size_t)s < sheets && floors.has[(size_t)s][cell] != 0) ? (int)s : -1;
	};
	// a floor's cover: the sheet of the floor over it in its own cell (the lowest of those higher than it); -1 with none
	auto coverOf = [&](size_t cell, int sheet)
	{
		int cover = -1;

		for (size_t s = 0; s < sheets; s++)
		{
			if (floors.has[s][cell] != 0 && sound.sure[s][cell] && sound.sure[(size_t)sheet][cell] && sound.ground[s][cell] < sound.ground[(size_t)sheet][cell]
				&& (cover < 0 || sound.ground[s][cell] > sound.ground[(size_t)cover][cell]))
			{
				cover = (int)s;
			}
		}

		return cover;
	};

	struct Pair
	{
		int a, b;        // the sheet of this cell's floor, and of the next cell's
		bool onePart;
		double apart;
	};

	for (int cz = 0; cz < cellsZ; cz++)
	{
		for (int cx = 0; cx < cellsX; cx++)
		{
			size_t const c = (size_t)cz * (size_t)cellsX + (size_t)cx;

			// each pair of cells once: this cell with the one toward +x (side 0), then with the one toward +z (side 2)
			for (int side = 0; side < kAvPxUnderCoverWays; side += 2)
			{
				if ((side == 0 && cx + 1 >= cellsX) || (side == 2 && cz + 1 >= cellsZ))
				{
					continue;
				}

				size_t const n = side == 0 ? c + 1u : c + (size_t)cellsX;
				int const back = AvPxUnderCover_Back(side), skyC = skyOf(c), skyN = skyOf(n);
				auto yOf = [&](size_t cell, int sheet) { return (double)sound.ground[(size_t)sheet][cell]; };
				auto sureOf = [&](size_t cell, int sheet) { return sheet >= 0 && sound.sure[(size_t)sheet][cell] != 0; };
				auto freeBoth = [&](int a, int b)
				{
					return next[((size_t)a * cells + c) * 4u + (size_t)side] == kAvPxUnderCoverNone && next[((size_t)b * cells + n) * 4u + (size_t)back] == kAvPxUnderCoverNone;
				};
				// (a height that is no number is within nothing)
				auto within = [&](int a, int b) { return sureOf(c, a) && sureOf(n, b) && fabs(yOf(c, a) - yOf(n, b)) <= limit; };
				auto join = [&](int a, int b)
				{
					next[((size_t)a * cells + c) * 4u + (size_t)side] = (int32_t)((size_t)b * cells + n);
					next[((size_t)b * cells + n) * 4u + (size_t)back] = (int32_t)((size_t)a * cells + c);
				};
				// (a pair a mover closes a share of: made, and both its ends marked with the mover's slot)
				auto joinMarked = [&](int a, int b, int slot)
				{
					join(a, b);
					links->mover[((size_t)a * cells + c) * 4u + (size_t)side] = (int32_t)slot;
					links->mover[((size_t)b * cells + n) * 4u + (size_t)back] = (int32_t)slot;
				};
				// a pair with a floor under cover: made unless something stands between
				auto joinUnderCover = [&](int a, int b)
				{
					int const stands = between(a, c, b, n);
					int const slot = AvPxUnderCover_MoverOf(stands);

					if (slot >= 0)
					{
						links->moverPairs++;
						joinMarked(a, b, slot);
						return true;
					}

					if (stands == kAvPxUnderCoverWall || stands == kAvPxUnderCoverNotAsked)   // (not asked: nothing passes untested under cover, as it never did)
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
				// the pairs of two lists of floors, in the order they are tried: one part first, then the nearest in height, then as the sheets are numbered
				auto inOrder = [&](std::vector<Pair> &pairs)
				{
					std::stable_sort(pairs.begin(), pairs.end(), [](Pair const &l, Pair const &r)
					{
						return l.onePart != r.onePart ? l.onePart : (l.apart != r.apart ? l.apart < r.apart : (l.a != r.a ? l.a < r.a : l.b < r.b));
					});
				};

				// a pair of two first faces: made unless a wall or a shut door stands between. (Until 2026-12-24 no wall was asked of these, so water passed through a
				// wall under the sky. A pair that could not be asked keeps that older answer and passes: kAvPxUnderCoverNotAsked says why)
				auto joinOpen = [&](int a, int b)
				{
					int const stands = between(a, c, b, n);
					int const slot = AvPxUnderCover_MoverOf(stands);

					if (slot >= 0)
					{
						links->openMoverPairs++;
						joinMarked(a, b, slot);
						return true;
					}

					if (stands == kAvPxUnderCoverWall)
					{
						links->openStoppedByWall++;
						return false;
					}

					if (stands == kAvPxUnderCoverDoor)
					{
						links->openStoppedByDoor++;
						return false;
					}

					join(a, b);
					return true;
				};

				// 1. the two first faces within the limit
				bool const openNear = skyC >= 0 && skyN >= 0 && freeBoth(skyC, skyN) && within(skyC, skyN);

				if (openNear && joinOpen(skyC, skyN))
				{
					links->openPairs++;
				}

				// 2. under cover on both sides
				std::vector<Pair> under;

				for (size_t a = 0; a < sheets; a++)
				{
					for (size_t b = 0; b < sheets; b++)
					{
						if ((int)a != skyC && (int)b != skyN && floors.has[a][c] != 0 && floors.has[b][n] != 0)
						{
							double const apart = sureOf(c, (int)a) && sureOf(n, (int)b) ? fabs(yOf(c, (int)a) - yOf(n, (int)b)) : 1e30;   // (an unsure height: as far as anything)

							under.push_back(Pair{ (int)a, (int)b, floors.part[a][c] >= 0 && floors.part[a][c] == floors.part[b][n], apart });
						}
					}
				}

				inOrder(under);

				for (Pair const &pair : under)
				{
					if (!freeBoth(pair.a, pair.b))
					{
						continue;
					}

					if (!within(pair.a, pair.b))
					{
						links->underPastLimit++;

						if (joinUnderCover(pair.a, pair.b))   // F: a step or a stair inside
						{
							links->underFalls++;
						}
					}
					else if (joinUnderCover(pair.a, pair.b))
					{
						links->underPairs++;
					}
				}

				// 3. the ways in: a first face on one side, a floor under cover on the other, within the limit
				// F. and the falls between the two, past it. (cross: every such pair, this cell's first face with the next cell's floors first)
				std::vector<Pair> cross;

				for (size_t b = 0; skyC >= 0 && b < sheets; b++)
				{
					if ((int)b != skyN && floors.has[b][n] != 0)
					{
						double const apart = sureOf(c, skyC) && sureOf(n, (int)b) ? fabs(yOf(c, skyC) - yOf(n, (int)b)) : 1e30;

						cross.push_back(Pair{ skyC, (int)b, false, apart });
					}
				}

				size_t const fromTheNext = cross.size();

				for (size_t a = 0; skyN >= 0 && a < sheets; a++)
				{
					if ((int)a != skyC && floors.has[a][c] != 0)
					{
						double const apart = sureOf(c, (int)a) && sureOf(n, skyN) ? fabs(yOf(c, (int)a) - yOf(n, skyN)) : 1e30;

						cross.push_back(Pair{ (int)a, skyN, false, apart });
					}
				}

				// (the two halves keep their order, this cell's first face first, as the two rules always ran; inside each, the nearest first)
				{
					std::vector<Pair> first(cross.begin(), cross.begin() + (ptrdiff_t)fromTheNext), second(cross.begin() + (ptrdiff_t)fromTheNext, cross.end());

					inOrder(first);
					inOrder(second);
					cross = first;
					cross.insert(cross.end(), second.begin(), second.end());
				}

				for (Pair const &pair : cross)
				{
					if (freeBoth(pair.a, pair.b) && within(pair.a, pair.b) && joinUnderCover(pair.a, pair.b))
					{
						links->crossPairs++;
					}
				}

				for (Pair const &pair : cross)
				{
					if (!freeBoth(pair.a, pair.b) || within(pair.a, pair.b) || IsNaN(pair.apart) || !(pair.apart < 1e9))   // (a height that is no number is no fall)
					{
						continue;
					}

					bool const openIsThis = pair.a == skyC;                                  // which of the two is the first face
					double const openY = openIsThis ? yOf(c, pair.a) : yOf(n, pair.b), underY = openIsThis ? yOf(n, pair.b) : yOf(c, pair.a);
					bool const openIsHigh = openY < underY;                                  // y grows down: higher is less

					if (openIsHigh)
					{
						// the low floor's own cover is the floor over it in its cell; with none known there is no headroom to tell
						size_t const underCell = openIsThis ? n : c;
						int const cover = coverOf(underCell, openIsThis ? pair.b : pair.a);

						if (cover < 0 || !(openY - yOf(underCell, cover) > kAvPxUnderCoverHeadroom))
						{
							links->noHeadroom++;
							continue;
						}
					}

					if (joinUnderCover(pair.a, pair.b))
					{
						links->fallsIn += openIsHigh ? 1 : 0;
						links->fallsOut += openIsHigh ? 0 : 1;
					}
				}

				// 4. the two first faces past the limit: today's pair still, where rules 3 and F took neither side
				if (skyC >= 0 && skyN >= 0 && !openNear)
				{
					if (!freeBoth(skyC, skyN))
					{
						links->openFarLost++;
					}
					else if (joinOpen(skyC, skyN))
					{
						links->openFarPairs++;
					}
				}

				// THE FALLS OF THEIR OWN: a floor left with no partner on this side, onto the highest floor of the other cell under it by more than the limit
				for (int way = 0; falls && way < 2; way++)
				{
					size_t const from = way == 0 ? c : n, onto = way == 0 ? n : c;
					int const fromSky = way == 0 ? skyC : skyN, ontoSky = way == 0 ? skyN : skyC, fromSide = way == 0 ? side : back;

					for (size_t a = 0; a < sheets; a++)
					{
						if (floors.has[a][from] == 0 || next[(a * cells + from) * 4u + (size_t)fromSide] != kAvPxUnderCoverNone)
						{
							continue;
						}

						int low = -1;

						for (size_t b = 0; b < sheets; b++)
						{
							if (floors.has[b][onto] != 0 && yOf(onto, (int)b) - yOf(from, (int)a) > limit && (low < 0 || yOf(onto, (int)b) < yOf(onto, low)))
							{
								low = (int)b;
							}
						}

						if (low < 0 || ((int)a == fromSky && low == ontoSky))   // (two first faces: the lips' own finder's)
						{
							continue;
						}

						int const cover = coverOf(onto, low);

						if (cover >= 0 && !(yOf(from, (int)a) - yOf(onto, cover) > kAvPxUnderCoverHeadroom))
						{
							continue;   // (a floor, and the room under the floor beside it: nothing falls through a ceiling)
						}

						int const stands = way == 0 ? between((int)a, c, low, n) : between(low, c, (int)a, n);

						// (not asked: one of the two lies under cover, where nothing passes untested; a mover's line: no fall across one in this version)
						links->fallsAcrossMovers += AvPxUnderCover_MoverOf(stands) >= 0 ? 1 : 0;

						if (stands == kAvPxUnderCoverWall || stands == kAvPxUnderCoverDoor || stands == kAvPxUnderCoverNotAsked || AvPxUnderCover_MoverOf(stands) >= 0)
						{
							if (fallsStopped)
							{
								(*fallsStopped)++;
							}

							continue;
						}

						falls->push_back((int32_t)(a * cells + from));
						falls->push_back((int32_t)((size_t)low * cells + onto));
					}
				}
			}
		}
	}

	return true;
}

// THE GHOSTS' SOURCES (snowPools.fxh THE JOIN OF THE WATER'S TWO SHEETS says what a ghost is for: where two sheets meet, the mesh of the one reads the
// other's cell across the way in, so the two are one surface on the line). A GHOST is a cell of a sheet where that cell has NO floor, written each frame as
// the copy of another sheet's floor at that same cell. Which one, found here once (until 2026-12-24 the card's read pass found it, for a second sheet copying
// the first; with a sheet a floor a search over the sheets does not fit a pass): a floor of ANOTHER sheet at that cell that is a pair's PARTNER of a floor
// of this sheet (lying beside it on the side its slot says; never a fall of its own: no surface is shared down a fall), and
//   - is the cell's first face under the sky while that partner lies under cover: the ground under a cover reads the yard across the way in, as it always
//     has (and the yard never reads the room: the join has one side);
//   - or is of the same kind as its partner (both first faces, or both under cover) and of the LARGER part of the two (by its cells; a tie: on the lower
//     sheet): the smaller part reads the larger, as the room reads the yard: a corridor reads the hall it opens on, whatever their sheets' numbers. (By
//     floors the ground under the sky lies on several sheets too, so two first faces that are partners on two sheets make a ghost: a lip between two
//     parts of open ground has one, where today all open ground is one sheet and has none. Far apart, the reader's nearness makes it count for nothing.)
// WITH SEVERAL, the one the ghost is for: a partner within the limit before one past it (a way in before a fall's foot many metres off: the reader would
// drop that copy by its height, and the way in that needed one would have none), then the least apart in height from its partner, then the lowest sheet.
// sources: for each place (sheet x cells + cell), the place it copies, or -1. counts, when given: the ghosts by kind, and the cells that had more than one
// floor to copy. False, and the list empty, for lists that are not the map's (the table is cells x sheets x 4 long, as AvPxUnderCover_LinkFloors makes it)
struct AvPxUnderCoverGhostCounts
{
	long long skyUnderCover = 0;     // a first face copied onto a sheet under cover (today's ghost: a way in)
	long long underUnder = 0;        // a floor under cover copied onto another's sheet (two floors under cover that meet on two sheets)
	long long skySky = 0;            // a first face copied onto another first face's sheet (two parts of open ground on two sheets)
	long long several = 0;           // ghosts that had more than one floor to copy
};

inline bool AvPxUnderCover_GhostSources(int cellsX, int cellsZ, AvPxUnderCoverFloors const &floors, std::vector<int32_t> const &next, double limit, std::vector<int32_t> *sources,
	AvPxUnderCoverGhostCounts *counts = nullptr)
{
	if (!sources)
	{
		return false;
	}

	sources->clear();

	if (counts)
	{
		*counts = AvPxUnderCoverGhostCounts();
	}

	if (cellsX < 1 || cellsZ < 1 || (long long)cellsX * (long long)cellsZ > (long long)kAvPxUnderCoverMostCells || floors.sheets < 1 || floors.sheets > kAvPxUnderCoverMostSheets
		|| IsNaN(limit) || !(limit > 0.0) || !(limit < 1e9))
	{
		return false;
	}

	size_t const cells = (size_t)cellsX * (size_t)cellsZ, sheets = (size_t)floors.sheets;

	if (floors.has.size() != sheets || floors.ground.size() != sheets || floors.part.size() != sheets || floors.sky.size() != cells || next.size() != cells * sheets * (size_t)kAvPxUnderCoverWays)
	{
		return false;
	}

	for (size_t s = 0; s < sheets; s++)
	{
		if (floors.has[s].size() != cells || floors.ground[s].size() != cells || floors.part[s].size() != cells)
		{
			return false;
		}
	}

	// (THE DOOR: the heights made sound once, here: no comparison below meets a none)
	AvPxUnderCoverSoundGrounds const sound = AvPxUnderCover_SoundGrounds(floors);

	// how many cells each part has (a part's number is whatever the caller gave: counted by a sorted list, not by a table as long as the largest number)
	std::vector<int32_t> partsSeen;

	for (size_t s = 0; s < sheets; s++)
	{
		for (size_t c = 0; c < cells; c++)
		{
			if (floors.has[s][c] != 0 && floors.part[s][c] >= 0)
			{
				partsSeen.push_back(floors.part[s][c]);
			}
		}
	}

	std::sort(partsSeen.begin(), partsSeen.end());

	auto sizeOf = [&](int32_t part)
	{
		return part < 0 ? (long long)0 : (long long)(std::upper_bound(partsSeen.begin(), partsSeen.end(), part) - std::lower_bound(partsSeen.begin(), partsSeen.end(), part));
	};
	// (whether a place is its cell's first face under the sky)
	auto isSky = [&](size_t sheet, size_t cell) { return floors.sky[cell] >= 0 && (size_t)floors.sky[cell] == sheet; };
	static int const stepX[4] = { 1, -1, 0, 0 }, stepZ[4] = { 0, 0, 1, -1 };

	sources->assign(cells * sheets, kAvPxUnderCoverNone);

	for (size_t s = 0; s < sheets; s++)
	{
		for (size_t c = 0; c < cells; c++)
		{
			if (floors.has[s][c] != 0)
			{
				continue;   // (a cell with a floor of its own on this sheet is no ghost)
			}

			int best = -1, floorsToCopy = 0;
			bool bestWithin = false, bestSky = false, bestPartnerSky = false;
			double bestApart = 0.0;

			for (size_t from = 0; from < sheets; from++)
			{
				if (from == s || floors.has[from][c] == 0)
				{
					continue;
				}

				bool counted = false;

				for (int side = 0; side < kAvPxUnderCoverWays; side++)
				{
					int32_t const partner = next[(from * cells + c) * 4u + (size_t)side];
					long long const x = (long long)(c % (size_t)cellsX) + stepX[side], z = (long long)(c / (size_t)cellsX) + stepZ[side];

					// (a partner on THIS sheet, a place of the map with a floor, lying beside on the side asked: the table is the level's, and read with care)
					if (partner < 0 || (size_t)partner >= cells * sheets || (size_t)partner / cells != s || x < 0 || x >= cellsX || z < 0 || z >= cellsZ
						|| (size_t)partner % cells != (size_t)z * (size_t)cellsX + (size_t)x || floors.has[s][(size_t)partner % cells] == 0)
					{
						continue;
					}

					size_t const partnerCell = (size_t)partner % cells;
					bool const fromSky = isSky(from, c), partnerSky = isSky(s, partnerCell);
					long long const fromSize = sizeOf(floors.part[from][c]), partnerSize = sizeOf(floors.part[s][partnerCell]);
					bool const allowed = (fromSky && !partnerSky) || (fromSky == partnerSky && (fromSize > partnerSize || (fromSize == partnerSize && from < s)));

					if (!allowed)
					{
						continue;
					}

					bool const bothSure = sound.sure[from][c] && sound.sure[s][partnerCell];
					double const apart = bothSure ? fabs((double)sound.ground[from][c] - (double)sound.ground[s][partnerCell]) : 1e30;
					bool const within = bothSure && apart <= limit;   // (a height that is no number is within nothing, and last)

					floorsToCopy += counted ? 0 : 1;
					counted = true;

					// better: within the limit before past it; then the nearer; then (the sheets are walked upward) the one found first
					if (best < 0 || (within && !bestWithin) || (within == bestWithin && apart < bestApart))
					{
						best = (int)from;
						bestWithin = within;
						bestApart = apart;   // (past the door it is a number: an unsure height made it 1e30)
						bestSky = fromSky;
						bestPartnerSky = partnerSky;
					}
				}
			}

			if (best >= 0)
			{
				(*sources)[s * cells + c] = (int32_t)((size_t)best * cells + c);

				if (counts)
				{
					counts->skyUnderCover += (bestSky && !bestPartnerSky) ? 1 : 0;
					counts->underUnder += (!bestSky && !bestPartnerSky) ? 1 : 0;
					counts->skySky += (bestSky && bestPartnerSky) ? 1 : 0;
					counts->several += floorsToCopy > 1 ? 1 : 0;
				}
			}
		}
	}

	return true;
}

// A GHOST'S GROUND IS ITS SOURCE'S. The drawing counts each of the cells round a place by how near that cell's GROUND lies to the place's own floor
// (snowPools.fxh), and reads the ground from the cells' picture at the cell's own texel. At a ghost that texel belongs to a cell with no floor on its sheet,
// so what stands there must be the ground of the floor it copies: with two sheets the build-up wrote the first sheet's there, which was always the source;
// with a sheet a floor the source can be any sheet's, and a copy judged by another floor's height (the roof's, for a ghost that copies the room under it)
// would be dropped or kept wrongly. cellsOfSheets: each sheet's cells as the card is sent them, four numbers a cell, the fourth the ground's y. For every
// place with a source the fourth number becomes its source's. *changed: how many were not that already. False, nothing changed, for lists not the map's
inline bool AvPxUnderCover_GhostGrounds(size_t cells, std::vector<int32_t> const &sources, std::vector<std::vector<float> > *cellsOfSheets, long long *changed = nullptr)
{
	if (changed)
	{
		*changed = 0;
	}

	if (!cellsOfSheets || cells < 1u || cellsOfSheets->empty() || cellsOfSheets->size() > (size_t)kAvPxUnderCoverMostSheets || sources.size() != cells * cellsOfSheets->size())
	{
		return false;
	}

	for (std::vector<float> const &sheet : *cellsOfSheets)
	{
		if (sheet.size() != cells * 4u)
		{
			return false;
		}
	}

	for (size_t place = 0; place < sources.size(); place++)
	{
		int32_t const source = sources[place];

		// (a source that is no place of these sheets, or the place itself, gives nothing)
		if (source < 0 || (size_t)source >= sources.size() || (size_t)source == place)
		{
			continue;
		}

		float &ground = (*cellsOfSheets)[place / cells][(place % cells) * 4u + 3u];
		float const its = (*cellsOfSheets)[(size_t)source / cells][((size_t)source % cells) * 4u + 3u];

		if (changed && !(ground == its))
		{
			(*changed)++;
		}

		ground = its;
	}

	return true;
}

// A CELL'S FLOORS, A SHEET EACH, as the one rule of the sheet of a place reads them (AvPxUnderCover_SheetOfAPlace, below): each sheet's floor's real height
// (y grows down), or kAvPxUnderCoverNoFloor where the cell has none on that sheet; and whether that floor is a ceiling's back (a floor seen from above whose water the card drains,
// card_material.h). A height that is no number is taken as no floor, at the rule's door
struct AvPxCellFloors
{
	int sheets = 0;
	float y[kAvPxUnderCoverMostSheets] = {};
	bool back[kAvPxUnderCoverMostSheets] = {};
};

// WHAT A MAKER ASKS OF THE RULE, said by each caller at its call (each its own: none is hidden in the rule): the slack (a floor this far over the place, y grows down, is still the place's own);
// whether a place under every floor is in the lowest one's water, or in none; whether a ceiling's back counts as a floor, or is passed over
struct AvPxPlaceAsk
{
	double slack = 0.0;
	bool underAllTakesLowest = false;
	bool backsCount = false;
};

// THE ASK OF A BODY IN THE WATER, ONE FOR EVERY READER OF WHERE A BODY STANDS: the eye's (underwater_view.cpp: the look under the water) and the player's feet's (avpx_weather_buildup.cpp: the
// sheet the waves lie on), so the two never read the water round a body by two rules. 50 mm of slack: the ground's own unevenness inside a cell, NOT a reader's reach (where a ceiling is one
// polygon thick the roof's top and the room's ceiling are one plane, and with the reach, 300 mm, an eye at the top of a room flooded to its ceiling was handed the roof's back and read dry);
// a body under every floor is in the lowest one's water; a ceiling's back is passed over (what reaches one drains away, card_material.h)
inline AvPxPlaceAsk AvPxPlaceAsk_OfABody()
{
	AvPxPlaceAsk ask;

	ask.slack = 50.0;
	ask.underAllTakesLowest = true;
	ask.backsCount = false;
	return ask;
}

// THE SHEET OF A PLACE, ONE RULE FOR EVERY MAKER: going down from the highest floor of the cell, the first floor the place is not under by more than the slack (under: lower than the
// floor by more than it); a ceiling's back is passed over unless the ask counts backs; a place under every floor is in the lowest floor's water when the ask says so, else in none. -1
// for none: a cell with no floor (after the backs passed over), and a place, a slack or a count of sheets that is no number or out of range.
// THE SLACK IS A FLOOR'S OWN UNEVENNESS INSIDE A CELL (a few tens of mm), NOT the card's reader's reach: where a ceiling is one polygon thick, the roof's top and the room's
// ceiling are one plane, and a wider slack hands the top of a flooded room to the pool on the roof's back (seen 2026-12-23: a flooded corridor looked dry from inside the water)
inline int AvPxUnderCover_SheetOfAPlace(AvPxCellFloors const &cell, double placeY, AvPxPlaceAsk const &ask)
{
	int const sheets = cell.sheets;

	if (sheets < 1 || sheets > kAvPxUnderCoverMostSheets || !IsRealNumber(placeY) || !IsRealNumber(ask.slack))
	{
		return -1;
	}

	// (THE DOOR: each height's bits asked once, here: one that is no number is held as no floor, and so is a ceiling's back the ask passes over, so the plain
	// comparisons below never meet a none)
	float floorY[kAvPxUnderCoverMostSheets];

	for (int s = 0; s < sheets; s++)
	{
		floorY[s] = (IsRealNumber(cell.y[s]) && (ask.backsCount || !cell.back[s])) ? cell.y[s] : kAvPxUnderCoverNoFloor;
	}

	int answer = -1, lowest = -1;

	// (the floors from the highest down: each time the highest not yet looked at)
	for (int looked = 0; looked < sheets; looked++)
	{
		int next = -1;

		for (int s = 0; s < sheets; s++)
		{
			bool const there = floorY[s] > kAvPxUnderCoverNoFloor;
			bool const afterLast = lowest < 0 || floorY[s] > floorY[lowest] || (floorY[s] == floorY[lowest] && s > lowest);

			if (there && afterLast && (next < 0 || floorY[s] < floorY[next]))
			{
				next = s;
			}
		}

		if (next < 0)
		{
			break;
		}

		lowest = next;

		if (answer < 0 && !(placeY > (double)floorY[next] + ask.slack))
		{
			answer = next;
		}
	}

	return answer >= 0 ? answer : (ask.underAllTakesLowest ? lowest : -1);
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

// (the side of a cell on which the cell `to` lies beside it: 0 toward +x, 1 toward -x, 2 toward +z, 3 toward -z; -1 when the two are not side by side)
inline int AvPxUnderCover_SideToward(int cellsX, int cellsZ, size_t from, size_t to)
{
	size_t const cells = (size_t)(cellsX > 0 ? cellsX : 0) * (size_t)(cellsZ > 0 ? cellsZ : 0);

	if (from >= cells || to >= cells)
	{
		return -1;
	}

	size_t const fx = from % (size_t)cellsX, tx = to % (size_t)cellsX, fz = from / (size_t)cellsX, tz = to / (size_t)cellsX;

	return (fz == tz && tx == fx + 1u) ? 0 : (fz == tz && fx == tx + 1u) ? 1 : (fx == tx && tz == fz + 1u) ? 2 : (fx == tx && fz == tz + 1u) ? 3 : -1;
}

// THE CARD'S LISTS FROM THE FLOORS, A LIST A SHEET (the build-up hands these to the card: avpx_weather_buildup.h AvPxBuildUpCard cells and next).
// firstCells: the first sheet's cells as the build-up lays them, four numbers a cell (whether it has a ground, its share, what it holds, its ground's y): kept
// as they are. THE FIRST FACES ARE THE FIRST SHEET'S (water_floor_sheets.h, the first faces first): a cell has a ground on sheet 0 by the floors exactly where
// firstCells says it has one, or nothing is made. Each later sheet's cells: 1 where the cell has a floor on it, no share of the rain (under cover it only
// receives), holdMm, the floor's y; where it has none, the first sheet's y (a read blended across the edge stays on one ground: as the second sheet always was).
// THE TABLE, a sheet each, as numbers: a partner's place, -1 for none, and A FALL OF ITS OWN written -(the low place + 2) on the high place's side toward the
// low cell. A fall whose two cells are not side by side, or whose side has a partner already, is not written (counted: the maker promises neither happens).
// False, and the lists left empty, for floors or a table that are not the map's
inline bool AvPxUnderCover_CardLists(int cellsX, int cellsZ, AvPxUnderCoverFloors const &floors, AvPxUnderCoverLinks const &links, std::vector<int32_t> const &falls,
	std::vector<float> const &firstCells, float holdMm, std::vector<std::vector<float> > *cells, std::vector<std::vector<float> > *next, long long *fallsMarked, long long *fallsNotMarked)
{
	if (!cells || !next || !fallsMarked || !fallsNotMarked)
	{
		return false;
	}

	cells->clear();
	next->clear();
	*fallsMarked = *fallsNotMarked = 0;

	if (cellsX < 1 || cellsZ < 1 || floors.sheets < 1 || floors.sheets > kAvPxUnderCoverMostSheets)
	{
		return false;
	}

	size_t const count = (size_t)cellsX * (size_t)cellsZ, sheets = (size_t)floors.sheets, places = count * sheets;

	if (floors.has.size() != sheets || floors.ground.size() != sheets || firstCells.size() != count * 4u || links.next.size() != places * 4u || falls.size() % 2u != 0u)
	{
		return false;
	}

	for (size_t s = 0; s < sheets; s++)
	{
		if (floors.has[s].size() != count || floors.ground[s].size() != count)
		{
			return false;
		}
	}

	for (size_t c = 0; c < count; c++)
	{
		if ((floors.has[0][c] != 0) != (firstCells[c * 4u] > 0.5f))
		{
			return false;   // (the first faces are not the first sheet's: these floors were not laid for this map's cells)
		}
	}

	cells->assign(sheets, std::vector<float>(count * 4u, 0.0f));
	next->assign(sheets, std::vector<float>(count * 4u, -1.0f));
	(*cells)[0] = firstCells;

	for (size_t s = 0; s < sheets; s++)
	{
		for (size_t c = 0; c < count; c++)
		{
			if (s > 0u)
			{
				(*cells)[s][c * 4u + 0u] = floors.has[s][c] != 0 ? 1.0f : 0.0f;
				(*cells)[s][c * 4u + 1u] = 0.0f;
				(*cells)[s][c * 4u + 2u] = holdMm;
				(*cells)[s][c * 4u + 3u] = floors.has[s][c] != 0 ? floors.ground[s][c] : firstCells[c * 4u + 3u];
			}

			for (size_t side = 0; side < 4u; side++)
			{
				int32_t const to = links.next[(s * count + c) * 4u + side];

				// (a partner off these sheets is none: the table is the maker's, and still not trusted)
				(*next)[s][c * 4u + side] = (to >= 0 && (size_t)to < places) ? (float)to : -1.0f;
			}
		}
	}

	for (size_t i = 0; i + 1u < falls.size(); i += 2u)
	{
		int32_t const high = falls[i], low = falls[i + 1u];
		int const side = (high >= 0 && low >= 0 && (size_t)high < places && (size_t)low < places) ? AvPxUnderCover_SideToward(cellsX, cellsZ, (size_t)high % count, (size_t)low % count) : -1;

		if (side < 0 || (*next)[(size_t)high / count][((size_t)high % count) * 4u + (size_t)side] != -1.0f)
		{
			(*fallsNotMarked)++;
			continue;
		}

		(*next)[(size_t)high / count][((size_t)high % count) * 4u + (size_t)side] = -(float)(low + 2);
		(*fallsMarked)++;
	}

	return true;
}

int const kAvPxUnderCoverMostLandings = 3;   // the falls of their own a place takes: the card's landings picture has three names a place (snowCardFall.psh)

// THE LANDINGS, FROM THE TABLE ITSELF (the card sends them beside the table; snowCardFall.psh adds what each named high place sent). next: the table a sheet
// each, as the card takes it (above); it is CHANGED where a fall has no room. For every side written as a fall of its own, -(low place + 2), the low place is
// given a landing: the high place's number and the side the high place sends on. A place takes kAvPxUnderCoverMostLandings; a fall past that, one onto a place
// that is no place of the map, or onto a cell that does not lie on that side of the high cell, is MADE NONE in the table (counted in *dropped): a high place
// must never send to a foot that does not add it, or the water is lost every step. So every fall left in the table has its landing, and every landing its fall.
// landings: a sheet each, four numbers a place: the three high places (-1 for none) and, in the fourth, their sides: the first's + 4 x the second's + 16 x the
// third's. False, and the landings left empty, for lists that are not the map's
inline bool AvPxUnderCover_Landings(int cellsX, int cellsZ, std::vector<std::vector<float> > *next, std::vector<std::vector<float> > *landings, long long *made, long long *dropped)
{
	if (!next || !landings || !made || !dropped)
	{
		return false;
	}

	landings->clear();
	*made = *dropped = 0;

	size_t const sheets = next->size();

	if (cellsX < 1 || cellsZ < 1 || sheets < 1u || sheets > (size_t)kAvPxUnderCoverMostSheets)
	{
		return false;
	}

	size_t const count = (size_t)cellsX * (size_t)cellsZ, places = count * sheets;

	for (size_t s = 0; s < sheets; s++)
	{
		if ((*next)[s].size() != count * 4u)
		{
			return false;
		}
	}

	std::vector<uint8_t> taken(places, 0);

	landings->assign(sheets, std::vector<float>(count * 4u, -1.0f));

	for (size_t s = 0; s < sheets; s++)
	{
		for (size_t c = 0; c < count; c++)
		{
			(*landings)[s][c * 4u + 3u] = 0.0f;
		}
	}

	for (size_t s = 0; s < sheets; s++)
	{
		for (size_t c = 0; c < count; c++)
		{
			for (size_t side = 0; side < 4u; side++)
			{
				float &slot = (*next)[s][c * 4u + side];

				if (IsNaN(slot) || !(slot <= -2.0f))   // (a partner, none, or a number that is none: no fall)
				{
					continue;
				}

				float const named = -(slot + 2.0f);
				bool const aPlace = named >= 0.0f && named < (float)places && named == floorf(named);
				size_t const low = aPlace ? (size_t)named : 0u;

				if (!aPlace || AvPxUnderCover_SideToward(cellsX, cellsZ, c, low % count) != (int)side || taken[low] >= (uint8_t)kAvPxUnderCoverMostLandings)
				{
					slot = -1.0f;
					(*dropped)++;
					continue;
				}

				std::vector<float> &at = (*landings)[low / count];
				size_t const cell = low % count;
				float const weight = taken[low] == 0 ? 1.0f : (taken[low] == 1 ? 4.0f : 16.0f);

				at[cell * 4u + (size_t)taken[low]] = (float)(s * count + c);
				at[cell * 4u + 3u] += weight * (float)side;
				taken[low]++;
				(*made)++;
			}
		}
	}

	return true;
}

#endif
