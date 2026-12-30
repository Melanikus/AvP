// card_sent_sound.h: THE NUMBERS SENT TO THE CARD ARE LOOKED AT WHERE THEY ENTER IT. Written 2026-12-24 for the AvP port (the rain and snow proof of concept).
//
// The card's build-up (snow_card_draw.cpp, snowCard*.psh) steps the snow and the water from pictures of 32-bit numbers the game sends it: each cell's ground, its
// table of neighbours, its lips, its doors. Those numbers are worked out from the level's file, and a level is input from outside: it is treated as hostile. A 32-bit
// number can be NO NUMBER (the result of a sum that has no answer, such as 0 / 0) or ENDLESS (a sum that ran past the largest number). Either one, read by a pass
// on the card, spreads: every sum it enters comes out as no number too, and a "less than" against it can come out true where it should not (snowSound.fxh). The
// passes guard what they read, but twenty shaders each guarding every read is twenty places to forget one. So the sent numbers are looked at ONCE, here, before
// the card has them:
//   A CELL HOLDING A NUMBER THAT IS NONE OR ENDLESS IS SENT AS "NO CELL": in every picture of that cell, the numbers that picture uses for a cell that is not there
//   (the caller gives them: no ground, no neighbour, no lip, no door). The passes already leave such a cell alone: nothing stands on it, nothing is sent to it.
//   SO IS A CELL HOLDING A NUMBER PAST WHAT THE LEVEL CAN HOLD. A number can be a real one and still absurd (a ground at 1e30), and a pass that subtracts or
//   squares it makes an endless one of it on the card. So each number has its RANGE, worked out from the level itself: a ground's y lies between the level's own
//   lowest and highest corner (and a margin); a cell holds over nothing and no more than a cap; a share of the rain or the snow is -1 to 4; a table names a place of the map,
//   as a whole number, or none; a door is one of the game's doors or none. Outside its range: no cell.
//   NOBODY NAMES A CELL THAT IS NO CELL. Other cells' lists name it: a lip's high cell names the low cell its water falls to, a low cell names the high cells
//   that land in it, the table of neighbours names its partners. The lips' pass does not ask whether the cell it sheds into has a ground, so a name left
//   standing would shed water into nowhere every step, or land a cell's hold that is not there. Every such name is made "none", and a lip over a cell that is
//   no cell is no lip.
//   IT IS COUNTED, and the log says how many, so a level that does this is seen and not silently mended.
// Then no picture the game sends can hold such a number, whatever the level's file says and whichever shader reads it.
//
// These are sums only (no card, no file), so a test can run them: tests/card_sent_sound_test.cpp.

#ifndef CARD_SENT_SOUND_H
#define CARD_SENT_SOUND_H

#include <math.h>     // floorf: whether a number is whole
#include <stddef.h>
#include <stdint.h>

#include <vector>

#include "real_numbers.h"   // IsRealNumber: whether a number is a real one (neither none nor endless), told from its bits: the game's one test of it

// Whether every one of `count` numbers is a real one (a pass's own numbers, sent each frame: snow_card_draw.cpp Pass). No numbers at all: yes; a count with no list: no
inline bool AvPxSent_AllNumbers(float const *numbers, size_t count)
{
	if (!numbers)
	{
		return count == 0;
	}

	for (size_t k = 0; k < count; k++)
	{
		if (!IsRealNumber(numbers[k]))
		{
			return false;
		}
	}

	return true;
}

int const kAvPxSentMostNumbersACell = 4;   // a picture holds 1 to 4 numbers a cell

// THE LIMITS (ours, 2026-12-24; each is far past anything a level holds, so no real cell is near one):
float const kAvPxSentMostAnyNumber = 4.0e9f;     // no number sent in any picture is larger than this, either sign: a level's file holds 32-bit whole numbers (to
                                                 // 2,147,483,647), and everything sent is made of those and of millimetres, so nothing real is past it
float const kAvPxSentGroundMarginMm = 1000.0f;   // a ground may lie this far past the level's lowest and highest corner (its unevenness is 50 mm; the rest is room)
float const kAvPxSentLeastHoldMm = 0.001f;       // a cell holds over nothing (the snow's spread divides by it)
float const kAvPxSentMostHoldMm = 100000.0f;     // and 100 m at most: ten times the water's cap, far over any drift of snow
float const kAvPxSentLeastShare = -1.0f;         // a share of the rain or the snow: -1 is the mark of a ceiling's back (card_material.h); the rain's is 1 or 0
float const kAvPxSentMostShare = 4.0f;           // the snow's goes to 3.75: 0.5 to 1.5 by the place (SnowShareAt), times up to 2.5 in a drift against a wall
                                                 // (avpx_weather_buildup.cpp: 1 + 1.5 x the drift). A first limit of 2 took 1012 real drift cells of one level off
                                                 // the card (found by a run, 2026-12-24); tests/card_sent_sound_test.cpp reads the build-up's own sums for this one

// Whether a number may be sent at all: a real one, and no larger than the largest anything sent can be
inline bool AvPxSent_MayBeSent(float value)
{
	return IsRealNumber(value) && value >= -kAvPxSentMostAnyNumber && value <= kAvPxSentMostAnyNumber;
}

// ONE NUMBER'S RANGE: the least and the most it may be, and whether it must be whole (a cell's or a place's number, a door's)
struct AvPxSentRange
{
	float least = 0.0f, most = 0.0f;
	bool whole = false;
};

inline bool AvPxSent_InRange(float value, AvPxSentRange const &range)
{
	return IsRealNumber(value) && value >= range.least && value <= range.most && (!range.whole || value == floorf(value));
}

// THE RANGES OF EACH PICTURE'S NUMBERS, from what the level itself is (each fills the four, or the one, that picture has a cell).
// THE CELLS: whether there is a ground (0 or 1), its share, what it holds, its ground's y. leastY and mostY are the level's own lowest and highest corner (y grows
// down; of every polygon of the level, not only those under the sky: a floor under cover lies where no weather reaches). The range takes in 0 as well: a cell
// with no ground is laid with a y of 0, whatever the level's height. A level whose corners are not known (least over most) leaves only that
inline void AvPxSent_CellsRanges(double leastY, double mostY, AvPxSentRange *four)
{
	bool const known = leastY <= mostY && leastY >= -(double)kAvPxSentMostAnyNumber && mostY <= (double)kAvPxSentMostAnyNumber;
	double const least = known && leastY < 0.0 ? leastY : 0.0, most = known && mostY > 0.0 ? mostY : 0.0;

	four[0] = { 0.0f, 1.0f, true };
	four[1] = { kAvPxSentLeastShare, kAvPxSentMostShare, false };
	four[2] = { kAvPxSentLeastHoldMm, kAvPxSentMostHoldMm, false };
	four[3] = { (float)least - kAvPxSentGroundMarginMm, (float)most + kAvPxSentGroundMarginMm, false };
}

// THE TABLE OF NEIGHBOURS: each of the four names a place of the map (0 to places - 1; a place is sheet x cells + cell), as a whole number, or is -1 for none.
// fallsOfTheirOwn: the table may also mark a fall of its own, written -(place + 2) (water_under_cover.h), so down to -(places + 1)
inline void AvPxSent_TableRanges(size_t places, bool fallsOfTheirOwn, AvPxSentRange *four)
{
	float const most = places > 0u ? (float)(places - 1u) : -1.0f, least = (fallsOfTheirOwn && places > 0u) ? -(float)(places + 1u) : -1.0f;

	for (int k = 0; k < 4; k++)
	{
		four[k] = { least, most, true };
	}
}

// THE LIPS: the last three name the high places that land in this one (a place of the map, whole, or -1). The first is, for WATER, the low place this one's
// water falls to (the same), and for snow what a lip's high cell holds, mm (or -1 for no lip)
inline void AvPxSent_LipsRanges(size_t places, bool water, AvPxSentRange *four)
{
	float const most = places > 0u ? (float)(places - 1u) : -1.0f;

	four[0] = water ? AvPxSentRange{ -1.0f, most, true } : AvPxSentRange{ -1.0f, kAvPxSentMostHoldMm, false };

	for (int k = 1; k < 4; k++)
	{
		four[k] = { -1.0f, most, true };
	}
}

// A DOOR'S CELL: the door's number, 1 to the most doors the game keeps, or 0 for none
inline AvPxSentRange AvPxSent_DoorRange(int mostDoors)
{
	return { 0.0f, (float)(mostDoors > 0 ? mostDoors : 0), true };
}

// MARK THE CELLS OF ONE LIST THAT HOLD A NUMBER OUTSIDE ITS RANGE (one that is none or endless is outside every range). numbers: `cells` cells of
// `numbersACell` numbers each; ranges: one for each number of a cell; mark: one byte a cell, set to 1 where the cell holds such a number (a mark already set
// stays, so several lists of the same cells are marked into one). Gives back how many NUMBERS were outside; with nothing to read (no list, no ranges, no marks,
// a count of numbers a cell that is not 1 to 4) nothing is marked and it gives back 0
inline long long AvPxSent_MarkOutside(float const *numbers, size_t cells, int numbersACell, AvPxSentRange const *ranges, uint8_t *mark)
{
	long long found = 0;

	if (!numbers || !ranges || !mark || numbersACell < 1 || numbersACell > kAvPxSentMostNumbersACell)
	{
		return 0;
	}

	for (size_t c = 0; c < cells; c++)
	{
		for (int k = 0; k < numbersACell; k++)
		{
			if (!AvPxSent_InRange(numbers[c * (size_t)numbersACell + (size_t)k], ranges[k]))
			{
				mark[c] = 1;
				found++;
			}
		}
	}

	return found;
}

// LAY "NO CELL" IN ONE LIST: every cell that is marked, and every cell that itself holds a number that may not be sent (none, endless, or past the largest
// anything sent can be: so a list with no marks is still made safe), gets the picture's own numbers for a cell that is not there (noCell: numbersACell of them).
// mark may be left out (null). Gives back how many CELLS were laid; with nothing to write (no list, no numbers for no cell, a count of numbers a cell that is
// not 1 to 4) nothing is changed and it gives back 0
inline long long AvPxSent_LayNoCell(float *numbers, size_t cells, int numbersACell, float const *noCell, uint8_t const *mark)
{
	long long laid = 0;

	if (!numbers || !noCell || numbersACell < 1 || numbersACell > kAvPxSentMostNumbersACell)
	{
		return 0;
	}

	for (size_t c = 0; c < cells; c++)
	{
		bool bad = mark && mark[c] != 0;

		for (int k = 0; k < numbersACell && !bad; k++)
		{
			bad = !AvPxSent_MayBeSent(numbers[c * (size_t)numbersACell + (size_t)k]);
		}

		if (bad)
		{
			for (int k = 0; k < numbersACell; k++)
			{
				numbers[c * (size_t)numbersACell + (size_t)k] = noCell[k];
			}

			laid++;
		}
	}

	return laid;
}

// WHAT "NO CELL" IS IN EACH PICTURE THE CARD IS SENT (the same numbers the build-up lays for a cell that has nothing):
//   the cells: no ground (the first number 0: every pass leaves the cell alone and sends it nothing), no share of the rain or the snow, a hold of 1 (never 0: the
//   snow's spread divides by it), a ground's y of 0;
//   the table of neighbours and the lips: -1 in each place, "none";
//   the doors, the processor's snow sent for the check, the trails' change: 0, "no door", "no snow", "no change".
float const kAvPxSentNoCell[4] = { 0.0f, 0.0f, 1.0f, 0.0f };
float const kAvPxSentNone[4] = { -1.0f, -1.0f, -1.0f, -1.0f };
float const kAvPxSentNothing[4] = { 0.0f, 0.0f, 0.0f, 0.0f };

// THE MAP'S LISTS AS THE CARD IS SENT THEM, a list a sheet (the ground under the sky is the first; a level with no cover has one). A PLACE is sheet x cells + cell
struct AvPxSentLists
{
	std::vector<std::vector<float> > cells;   // a sheet each, four numbers a cell: whether it has a ground, its share, what it holds, its ground's y
	std::vector<std::vector<float> > next;    // THE TABLE OF NEIGHBOURS, a sheet each, four a cell: the place toward +x, -x, +z, -z, or -1; no lists at all: no table (snow)
	std::vector<std::vector<float> > lips;    // a sheet each, four a cell (AvPxSent_LipsRanges says which): a lip lies on the sheet of its cell's first face
	std::vector<float> doors;                 // one a cell: the door whose face is the cell's first face, over a ground on another sheet; empty: no doors
	std::vector<int32_t> face;                // one a cell: THE SHEET of the cell's first face under the sky (AvPxSent_FirstFaces), -1 for none; empty: the first sheet in every cell
};

// WHAT THE LEVEL IS, for the ranges
struct AvPxSentLevel
{
	size_t cells = 0;                    // the cells in one sheet
	double leastY = 1.0, mostY = 0.0;    // its own lowest and highest corner (least over most: not known)
	bool water = false;                  // the lips' first number names a cell (water) or is a hold (snow)
	int mostDoors = 0;                   // the most doors the game keeps
	bool fallsOfTheirOwn = false;        // the table may mark a fall of its own, -(place + 2)
};

struct AvPxSentFound
{
	long long numbers = 0;   // numbers outside what the level can hold (none and endless among them)
	long long grounds = 0;   // places made no cell for them
	long long names = 0;     // names of those places in other cells' lists, made none (a lip over one is counted here too)
};

int const kAvPxSentMostSheets = 8;                 // ours: as the tall picture's
size_t const kAvPxSentMostCells = 512u * 512u;     // ours: the build-up's own cap on a map

// THE SHEET OF EACH CELL'S FIRST FACE UNDER THE SKY, read from the cells' own numbers, which are the one place that says it: a first face is a ground with a share of the
// rain (1 on real ground, -1 on a ceiling's back), and a floor under cover has none (0). The first such sheet; -1 for a cell with none. A list that is not the
// map's size holds no face. sheets: the first so many alone (those a card steps)
inline std::vector<int32_t> AvPxSent_FirstFaces(std::vector<std::vector<float> > const &cellsOfSheets, size_t cells, size_t sheets = (size_t)kAvPxSentMostSheets)
{
	std::vector<int32_t> face(cells, -1);

	for (size_t s = 0; s < cellsOfSheets.size() && s < sheets; s++)
	{
		for (size_t c = 0; cellsOfSheets[s].size() == cells * 4u && c < cells; c++)
		{
			float const share = cellsOfSheets[s][c * 4u + 1u];

			if (face[c] < 0 && cellsOfSheets[s][c * 4u] > 0.5f && !(share >= -0.5f && share <= 0.5f))
			{
				face[c] = (int32_t)s;
			}
		}
	}

	return face;
}

// ALL OF A MAP'S LISTS MADE SOUND TOGETHER, in place (the caller hands over its own copies, and sends those):
//   1. every number is held to its range; a place with a number outside it, in ANY of its lists, is marked (a door's number goes with the place of its cell's first face);
//   2. nobody names a marked place: such a name in the table or the lips is made -1; a lip whose LOW cell is marked is no lip (its high cell would shed into a
//      cell that gathers nothing); a door's cell over or under a marked place is no door;
//   3. every marked place is laid as no cell in each of its lists.
// marked (may be left out): a sheet each, one byte a cell, 1 where the place was made no cell. False, and nothing changed, when a list is not the size the map says
inline bool AvPxSent_MakeSound(AvPxSentLevel const &level, AvPxSentLists *lists, AvPxSentFound *found, std::vector<std::vector<uint8_t> > *marked = nullptr)
{
	if (!lists || !found)
	{
		return false;
	}

	*found = AvPxSentFound();

	size_t const cells = level.cells, sheets = lists->cells.size();

	if (cells < 1u || cells > kAvPxSentMostCells || sheets < 1u || sheets > (size_t)kAvPxSentMostSheets || (!lists->next.empty() && lists->next.size() != sheets)
		|| lists->lips.size() != sheets || (!lists->doors.empty() && lists->doors.size() != cells) || (!lists->face.empty() && lists->face.size() != cells))
	{
		return false;
	}

	for (size_t s = 0; s < sheets; s++)
	{
		if (lists->cells[s].size() != cells * 4u || lists->lips[s].size() != cells * 4u || (!lists->next.empty() && lists->next[s].size() != cells * 4u))
		{
			return false;
		}
	}

	// (a first face on a sheet the level does not have: refused whole, as a list of another size is)
	for (int32_t face : lists->face)
	{
		if (face < -1 || face >= (int32_t)sheets)
		{
			return false;
		}
	}

	size_t const places = cells * sheets;
	bool const table = !lists->next.empty();
	AvPxSentRange cellsIn[4], tableIn[4], lipsIn[4];
	AvPxSentRange const doorIn = AvPxSent_DoorRange(level.mostDoors);
	AvPxSentRange const aPlace = { 0.0f, (float)(places - 1u), true };
	std::vector<std::vector<uint8_t> > mark(sheets, std::vector<uint8_t>(cells, 0));

	AvPxSent_CellsRanges(level.leastY, level.mostY, cellsIn);
	AvPxSent_TableRanges(places, level.fallsOfTheirOwn, tableIn);
	AvPxSent_LipsRanges(places, level.water, lipsIn);

	// 1. the ranges
	for (size_t s = 0; s < sheets; s++)
	{
		found->numbers += AvPxSent_MarkOutside(lists->cells[s].data(), cells, 4, cellsIn, mark[s].data());
		found->numbers += table ? AvPxSent_MarkOutside(lists->next[s].data(), cells, 4, tableIn, mark[s].data()) : 0;
		found->numbers += AvPxSent_MarkOutside(lists->lips[s].data(), cells, 4, lipsIn, mark[s].data());
	}

	// (a door of a cell with no first face has no face: it is made no door below, and a number the game does not keep marks the first sheet's place)
	auto const faceOf = [&](size_t c) { return (lists->face.empty() || lists->face[c] < 0) ? (size_t)0 : (size_t)lists->face[c]; };

	for (size_t c = 0; c < lists->doors.size(); c++)
	{
		if (!AvPxSent_InRange(lists->doors[c], doorIn))
		{
			mark[faceOf(c)][c] = 1;
			found->numbers++;
		}
	}

	// 2. nobody names a marked place. THE LIPS: a marked low cell's high cells are no lips (the low cell's own three name them; for water the high cell names
	// its low cell itself, and that name goes below); then every name of a marked cell
	for (size_t low = 0; low < places; low++)
	{
		for (size_t k = 1; mark[low / cells][low % cells] && k < 4u; k++)
		{
			float const high = lists->lips[low / cells][(low % cells) * 4u + k];

			if (!AvPxSent_InRange(high, aPlace))
			{
				continue;
			}

			float &itsLip = lists->lips[(size_t)high / cells][((size_t)high % cells) * 4u];

			if (itsLip >= 0.0f)
			{
				itsLip = -1.0f;
				found->names++;
			}
		}
	}

	for (size_t place = 0; place < places; place++)
	{
		for (size_t k = level.water ? 0u : 1u; k < 4u; k++)
		{
			float &name = lists->lips[place / cells][(place % cells) * 4u + k];

			if (AvPxSent_InRange(name, aPlace) && mark[(size_t)name / cells][(size_t)name % cells])
			{
				name = -1.0f;
				found->names += mark[place / cells][place % cells] ? 0 : 1;   // (a marked cell's own names go with it: not counted twice)
			}
		}
	}

	// THE TABLE: a partner, or the foot of a fall of its own
	for (size_t s = 0; table && s < sheets; s++)
	{
		for (size_t i = 0; i < cells * 4u; i++)
		{
			float &name = lists->next[s][i];

			if (name == -1.0f || !AvPxSent_InRange(name, tableIn[0]))
			{
				continue;
			}

			size_t const place = name >= 0.0f ? (size_t)name : (size_t)(-(name + 2.0f));

			if (place < places && mark[place / cells][place % cells])
			{
				name = -1.0f;
				found->names += mark[s][i / 4u] ? 0 : 1;
			}
		}
	}

	// A DOOR'S CELL: its face is the cell's first face; with no faces named, the first sheet's, and its water falls to the second sheet's under it. With either no
	// cell, no door (where the faces are named the ground under one may be on any sheet: whoever sends the doors asks that one, snow_card_draw.cpp)
	for (size_t c = 0; c < lists->doors.size(); c++)
	{
		if (mark[faceOf(c)][c] || (!lists->face.empty() && lists->face[c] < 0) || (lists->face.empty() && sheets > 1u && mark[1][c]))
		{
			lists->doors[c] = 0.0f;
		}
	}

	// 3. no cell
	for (size_t s = 0; s < sheets; s++)
	{
		AvPxSent_LayNoCell(lists->cells[s].data(), cells, 4, kAvPxSentNoCell, mark[s].data());

		if (table)
		{
			AvPxSent_LayNoCell(lists->next[s].data(), cells, 4, kAvPxSentNone, mark[s].data());
		}

		AvPxSent_LayNoCell(lists->lips[s].data(), cells, 4, kAvPxSentNone, mark[s].data());

		for (size_t c = 0; c < cells; c++)
		{
			found->grounds += mark[s][c] ? 1 : 0;
		}
	}

	if (marked)
	{
		*marked = mark;
	}

	return true;
}

#endif
