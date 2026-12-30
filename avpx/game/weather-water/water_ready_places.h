// water_ready_places.h: A MOVER'S PLACES ON THE WATER'S MAP, MADE READY WHEN THE LEVEL STARTS. Written 2026-12-30 for the AvP port.
//
// WHY. A door is part of the water's map where it stands: its panel holds the water back, and its top holds water of its own. Making the map again where a door
// moves costs the processor many frames' time in one frame. But a door goes along a track the level gives it, so where it can stand is known when the level
// starts. The map is made then for each STEP of the track, and what each step makes of the cells it changes is kept here. While the game runs, a door that comes
// to another step has those numbers written into the card's lists, and the few cells are sent: no map is made in a frame.
//
// CONTENTS, NEVER DIFFERENCES. What is kept for a step is what its cells hold at that step, whole. So any step can follow any other, a step skipped harms nothing,
// and after a lost device the lists as they stand are simply sent whole.
//
// BY THE CELL, NOT BY THE MOVER. A cell one mover alone can change has one content a step of that mover. A cell two movers can change has one for each pair of
// their steps, and only those cells are multiplied. The cells of both kinds are SETS here: a set is cells, the one or two movers that change them, and a content for
// every step or pair. Three movers on one cell are past what is made: they stay on the map as the level starts, and the log says so.
//
// A PLACE KEEPS ITS NUMBER (water_floor_sheets.h THE LEVEL'S OWN PLACES KEEP THEIR SHEETS), so a content says of each place of its cells whether a floor is there
// at that step and what it is like. WHERE THE WATER GOES when a place is there no more is in the content of the step that has it not: its HEIR.
//
// Every length is said and held to what it should be (AvPxReady_Whole) before anything is written, and a content is written whole or not at all. The lists are the
// caller's; nothing of the game is in here. Its rows: tests/water_ready_places_test.cpp.

#ifndef WATER_READY_PLACES_H
#define WATER_READY_PLACES_H

#include <stddef.h>
#include <stdint.h>

#include <vector>

#include "real_numbers.h"

int const kAvPxReadyMostSteps = 64;          // (ours) steps of one mover: a longer track's mover stays on the map as the level starts
int const kAvPxReadyMostSets = 256;          // (ours)
int const kAvPxReadyMostCells = 4096;        // (ours) cells of one set
int const kAvPxReadyMostSheets = 8;          // water_floor_sheets.h kAvPxSheetsMost
long long const kAvPxReadyMostNumbers = 16LL * 1024 * 1024;   // (ours) numbers in all the contents of a level (64 MB): past it nothing is kept

// THE CARD'S LISTS A CONTENT IS WRITTEN INTO, laid as AvPxBuildUpCard has them: a list a sheet, numbers a cell beside each. A list a level has none of is empty
// (doors on a level with none), and then empty in every content too
enum AvPxReadyList
{
	kAvPxReadyCells = 0,        // 4 a cell: has a ground, share, hold, height
	kAvPxReadyNext,             // 4: the table, places (sheet x cells + cell), -1 none, -(low place + 2) a fall
	kAvPxReadyWidth,            // 4
	kAvPxReadyWidthLevel,       // 4
	kAvPxReadyLips,             // 4: a list a sheet here too (AvPxBuildUpCard lips has the sheets one after another)
	kAvPxReadyTaps,             // 4
	kAvPxReadyDoors,            // 1, the first sheet alone
	kAvPxReadyDoorUnder,        // 1, the first sheet alone
	kAvPxReadyLists
};

inline size_t AvPxReady_Stride(int list)
{
	return (list == kAvPxReadyDoors || list == kAvPxReadyDoorUnder) ? 1u : 4u;
}

// where the water of a place goes that is not there at this step: to a place that is. Places as sheet x cells + cell
struct AvPxReadyHeir
{
	int32_t place = -1, heir = -1;
};

// a place that is a mover's top at this step, and the mover (its number on the build-up's list of movers)
struct AvPxReadyTop
{
	int32_t place = -1, mover = -1;
};

struct AvPxReadyContent
{
	// each list's numbers: sheet by sheet, in a sheet the set's cells in their order, its stride of numbers a cell. So a list's length is
	// its sheets x the set's cells x the stride, or 0
	std::vector<float> lists[kAvPxReadyLists];
	std::vector<AvPxReadyHeir> heirs;   // for every place of these cells that holds a floor at some step and none at this one, where one was found
	std::vector<AvPxReadyTop> tops;
	int32_t heirless = 0;               // those places with nowhere to go: their water stays where it is, unseen, till they are there again
};

struct AvPxReadySet
{
	std::vector<int32_t> cells;                // each a cell of the map, rising
	int32_t movers[2] = { -1, -1 };            // the second -1 where one mover alone changes the cells
	int32_t steps[2] = { 1, 1 };               // how many steps each has
	std::vector<int32_t> contentOf;            // steps[0] x steps[1] long: the content of the pair (a, b) at a x steps[1] + b (steps that make the same share one)
	std::vector<AvPxReadyContent> contents;
};

struct AvPxReadyPlaces
{
	bool made = false;
	int32_t cellsX = 0, cellsZ = 0, sheets = 0;
	int32_t listSheets[kAvPxReadyLists] = {};   // how many sheets each list has on this level: 0 (none), 1 or `sheets`
	std::vector<AvPxReadySet> sets;
	long long numbers = 0;                      // in all the contents
};

// THE CARD'S LISTS, for a content to be written into: listSheets[l] lists of cells x stride numbers each
struct AvPxReadyInto
{
	size_t cells = 0;
	std::vector<float *> lists[kAvPxReadyLists];
	std::vector<size_t> lengths[kAvPxReadyLists];
};

// WHETHER THE READY PLACES ARE WHOLE: every count held to its most, every length to its counts, every cell, place and content a real one, no cell in two sets, no
// cell twice. Asked once when they are made, and by whoever takes them. False: none is used
inline bool AvPxReady_Whole(AvPxReadyPlaces const &ready)
{
	if (!ready.made || ready.cellsX < 1 || ready.cellsZ < 1 || ready.cellsX > 512 || ready.cellsZ > 512 || ready.sheets < 1 || ready.sheets > kAvPxReadyMostSheets
		|| ready.sets.size() > (size_t)kAvPxReadyMostSets)
	{
		return false;
	}

	size_t const cells = (size_t)ready.cellsX * (size_t)ready.cellsZ, places = cells * (size_t)ready.sheets;
	std::vector<uint8_t> taken(cells, 0);
	long long numbers = 0;

	for (int l = 0; l < kAvPxReadyLists; l++)
	{
		bool const aCellAlone = l == kAvPxReadyDoors || l == kAvPxReadyDoorUnder;

		if (ready.listSheets[l] != 0 && ready.listSheets[l] != (aCellAlone ? 1 : ready.sheets))
		{
			return false;
		}
	}

	if (ready.listSheets[kAvPxReadyCells] != ready.sheets)
	{
		return false;
	}

	for (AvPxReadySet const &set : ready.sets)
	{
		if (set.cells.empty() || set.cells.size() > (size_t)kAvPxReadyMostCells || set.movers[0] < 0 || set.movers[1] < -1 || set.movers[0] == set.movers[1] || set.steps[0] < 1
			|| set.steps[1] < 1 || set.steps[0] > kAvPxReadyMostSteps || set.steps[1] > kAvPxReadyMostSteps || (set.movers[1] < 0 && set.steps[1] != 1)
			|| set.contentOf.size() != (size_t)set.steps[0] * (size_t)set.steps[1] || set.contents.empty() || set.contents.size() > set.contentOf.size())
		{
			return false;
		}

		for (size_t i = 0; i < set.cells.size(); i++)
		{
			int32_t const c = set.cells[i];

			if (c < 0 || (size_t)c >= cells || (i > 0 && c <= set.cells[i - 1u]) || taken[(size_t)c])
			{
				return false;
			}

			taken[(size_t)c] = 1;
		}

		for (int32_t const content : set.contentOf)
		{
			if (content < 0 || (size_t)content >= set.contents.size())
			{
				return false;
			}
		}

		for (AvPxReadyContent const &content : set.contents)
		{
			for (int l = 0; l < kAvPxReadyLists; l++)
			{
				if (content.lists[l].size() != (size_t)ready.listSheets[l] * set.cells.size() * AvPxReady_Stride(l))
				{
					return false;
				}

				numbers += (long long)content.lists[l].size();
			}

			if (numbers > kAvPxReadyMostNumbers || content.heirs.size() > set.cells.size() * (size_t)ready.sheets || content.tops.size() > set.cells.size() * (size_t)ready.sheets)
			{
				return false;
			}

			for (AvPxReadyHeir const &h : content.heirs)
			{
				if (h.place < 0 || (size_t)h.place >= places || h.heir < 0 || (size_t)h.heir >= places || h.place == h.heir)
				{
					return false;
				}
			}

			for (AvPxReadyTop const &t : content.tops)
			{
				if (t.place < 0 || (size_t)t.place >= places || (t.mover != set.movers[0] && t.mover != set.movers[1]) || t.mover < 0)
				{
					return false;
				}
			}
		}
	}

	return numbers == ready.numbers;
}

// THE CONTENT A SET HAS NOW, by its movers' steps (stepOf: a step a mover, the build-up's list's order); null for a step that is none
inline AvPxReadyContent const *AvPxReady_ContentOf(AvPxReadySet const &set, std::vector<int32_t> const &stepOf)
{
	int32_t at[2] = { 0, 0 };

	for (int i = 0; i < 2; i++)
	{
		if (set.movers[i] < 0)
		{
			continue;
		}

		if ((size_t)set.movers[i] >= stepOf.size() || stepOf[(size_t)set.movers[i]] < 0 || stepOf[(size_t)set.movers[i]] >= set.steps[i])
		{
			return nullptr;
		}

		at[i] = stepOf[(size_t)set.movers[i]];
	}

	size_t const pair = (size_t)at[0] * (size_t)set.steps[1] + (size_t)at[1];

	if (pair >= set.contentOf.size() || set.contentOf[pair] < 0 || (size_t)set.contentOf[pair] >= set.contents.size())
	{
		return nullptr;
	}

	return &set.contents[(size_t)set.contentOf[pair]];
}

// A CONTENT WRITTEN INTO THE CARD'S LISTS, whole or not at all: false, and nothing written, when any list is not the length it is said to be or any cell is none
inline bool AvPxReady_Write(AvPxReadyPlaces const &ready, AvPxReadySet const &set, AvPxReadyContent const &content, AvPxReadyInto const &into)
{
	if (into.cells != (size_t)ready.cellsX * (size_t)ready.cellsZ)
	{
		return false;
	}

	for (int32_t const c : set.cells)
	{
		if (c < 0 || (size_t)c >= into.cells)
		{
			return false;
		}
	}

	for (int l = 0; l < kAvPxReadyLists; l++)
	{
		size_t const sheets = (size_t)ready.listSheets[l];

		if (into.lists[l].size() != sheets || into.lengths[l].size() != sheets || content.lists[l].size() != sheets * set.cells.size() * AvPxReady_Stride(l))
		{
			return false;
		}

		for (size_t s = 0; s < sheets; s++)
		{
			if (!into.lists[l][s] || into.lengths[l][s] != into.cells * AvPxReady_Stride(l))
			{
				return false;
			}
		}
	}

	for (int l = 0; l < kAvPxReadyLists; l++)
	{
		size_t const stride = AvPxReady_Stride(l);
		size_t from = 0;

		for (float *const list : into.lists[l])
		{
			for (int32_t const c : set.cells)
			{
				for (size_t i = 0; i < stride; i++)
				{
					list[(size_t)c * stride + i] = content.lists[l][from++];
				}
			}
		}
	}

	return true;
}

#endif
