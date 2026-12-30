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

#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include <functional>
#include <map>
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
	// and four the card is not sent, for the build-up, the drawing and what the card's own side makes of the rest
	kAvPxReadyReal,             // 1: each floor's height without the water's unevenness
	kAvPxReadyPart,             // 1, whole numbers: the part each floor belongs to, -1 none
	kAvPxReadyTopOf,            // 1, whole numbers: the mover (its number on the build-up's list) whose top the place is, -1 for a floor of the level's and for no floor
	kAvPxReadySky,              // 1, whole numbers, the first sheet alone: the sheet of the cell's first face under the sky, -1 none
	kAvPxReadyLists
};

inline size_t AvPxReady_Stride(int list)
{
	return list <= kAvPxReadyTaps ? 4u : 1u;
}

// one list for the whole map, not one a sheet
inline bool AvPxReady_OneSheet(int list)
{
	return list == kAvPxReadyDoors || list == kAvPxReadyDoorUnder || list == kAvPxReadySky;
}

// a list of whole numbers where it is written to (a content holds them as the same numbers, exact: all are far under 2^24)
inline bool AvPxReady_WholeNumbers(int list)
{
	return list == kAvPxReadyPart || list == kAvPxReadyTopOf || list == kAvPxReadySky;
}

// where the water of a place goes that is not there at this step: to a place that is. Places as sheet x cells + cell
struct AvPxReadyHeir
{
	int32_t place = -1, heir = -1;
};

struct AvPxReadyContent
{
	// each list's numbers: sheet by sheet, in a sheet the set's cells in their order, its stride of numbers a cell. So a list's length is
	// its sheets x the set's cells x the stride, or 0
	std::vector<float> lists[kAvPxReadyLists];
	std::vector<AvPxReadyHeir> heirs;   // for every place of these cells that holds a floor at some step and none at this one, where one was found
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
	std::vector<float *> lists[kAvPxReadyLists];         // (the lists of whole numbers are given in `whole`, and have none here)
	std::vector<int32_t *> whole[kAvPxReadyLists];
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
		if (ready.listSheets[l] != 0 && ready.listSheets[l] != (AvPxReady_OneSheet(l) ? 1 : ready.sheets))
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

			if (numbers > kAvPxReadyMostNumbers || content.heirs.size() > set.cells.size() * (size_t)ready.sheets)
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

			for (float const n : content.lists[kAvPxReadyTopOf])
			{
				if (IsNaN(n) || !(n == -1.0f || (n >= 0.0f && (n == (float)set.movers[0] || n == (float)set.movers[1]))))
				{
					return false;
				}
			}

			for (int l = 0; l < kAvPxReadyLists; l++)
			{
				for (float const n : content.lists[l])
				{
					// (a whole number is one, and no number is none: checked here once, so the write need not)
					if (IsNaN(n) || (AvPxReady_WholeNumbers(l) && !(n >= -1.0f && n < 16777216.0f && n == floorf(n))))
					{
						return false;
					}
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

		bool const whole = AvPxReady_WholeNumbers(l);

		if (into.lists[l].size() != (whole ? 0u : sheets) || into.whole[l].size() != (whole ? sheets : 0u) || into.lengths[l].size() != sheets || content.lists[l].size() != sheets * set.cells.size() * AvPxReady_Stride(l))
		{
			return false;
		}

		for (size_t s = 0; s < sheets; s++)
		{
			if (!(whole ? (void const *)into.whole[l][s] : (void const *)into.lists[l][s]) || into.lengths[l][s] != into.cells * AvPxReady_Stride(l))
			{
				return false;
			}
		}
	}

	for (int l = 0; l < kAvPxReadyLists; l++)
	{
		size_t const stride = AvPxReady_Stride(l);
		size_t from = 0;

		for (size_t s = 0; s < (size_t)ready.listSheets[l]; s++)
		{
			for (int32_t const c : set.cells)
			{
				for (size_t i = 0; i < stride; i++, from++)
				{
					if (AvPxReady_WholeNumbers(l))
					{
						into.whole[l][s][(size_t)c * stride + i] = (int32_t)content.lists[l][from];
					}
					else
					{
						into.lists[l][s][(size_t)c * stride + i] = content.lists[l][from];
					}
				}
			}
		}
	}

	return true;
}

// ONE CELL'S NUMBERS, all its lists' on all their sheets, list by list, sheet by sheet: how many there are, and where one list's sheet starts among them
inline size_t AvPxReady_NumbersOfACell(AvPxReadyPlaces const &ready, int upTo = kAvPxReadyLists)
{
	size_t count = 0;

	for (int l = 0; l < upTo; l++)
	{
		count += (size_t)ready.listSheets[l] * AvPxReady_Stride(l);
	}

	return count;
}

typedef std::map<int32_t, std::vector<float> > AvPxReadyCells;   // a cell, and its numbers as above

// THE SETS OF ONE MOVER, OR OF TWO THAT STAND NEAR EACH OTHER, from the maps made at their steps, put after the sets there. start: the numbers, as the level starts,
// of every cell any of the makings changed; makings: the cells each changed from the start, with their numbers; makingOf: for each pair of steps (a, b), at
// a x steps[1] + b, its making. Which mover a cell depends on is FOUND here, by comparing the makings, never supposed: a cell goes to the set of the first mover,
// of the second, or of both, and one that turns out the same at every step goes to none. False, and nothing put, for makings that are not what they say or past
// what a level may keep
inline bool AvPxReady_AddSets(AvPxReadyPlaces *ready, int32_t const movers[2], int32_t const steps[2], AvPxReadyCells const &start, std::vector<AvPxReadyCells> const &makings,
	std::vector<int32_t> const &makingOf)
{
	if (!ready || steps[0] < 1 || steps[1] < 1 || steps[0] > kAvPxReadyMostSteps || steps[1] > kAvPxReadyMostSteps || makings.empty() || makingOf.size() != (size_t)steps[0] * (size_t)steps[1])
	{
		return false;
	}

	size_t const each = AvPxReady_NumbersOfACell(*ready);

	for (int32_t const making : makingOf)
	{
		if (making < 0 || (size_t)making >= makings.size())
		{
			return false;
		}
	}

	for (AvPxReadyCells::value_type const &cell : start)
	{
		if (cell.second.size() != each)
		{
			return false;
		}
	}

	for (AvPxReadyCells const &making : makings)
	{
		for (AvPxReadyCells::value_type const &cell : making)
		{
			if (cell.second.size() != each || start.find(cell.first) == start.end())
			{
				return false;
			}
		}
	}

	auto const numbersAt = [&](int32_t cell, int32_t a, int32_t b) -> const std::vector<float> *
	{
		AvPxReadyCells const &making = makings[(size_t)makingOf[(size_t)a * (size_t)steps[1] + (size_t)b]];
		auto const changed = making.find(cell);

		return changed != making.end() ? &changed->second : &start.find(cell)->second;
	};
	auto const same = [each](std::vector<float> const *x, std::vector<float> const *y) { return x == y || memcmp(x->data(), y->data(), each * sizeof(float)) == 0; };

	std::vector<int32_t> cellsOf[3];   // of the first mover, of the second, of both

	for (AvPxReadyCells::value_type const &cell : start)
	{
		bool byFirst = false, bySecond = false;

		for (int32_t a = 0; a < steps[0]; a++)
		{
			for (int32_t b = 0; b < steps[1]; b++)
			{
				byFirst = byFirst || (a > 0 && !same(numbersAt(cell.first, a, b), numbersAt(cell.first, a - 1, b)));
				bySecond = bySecond || (b > 0 && !same(numbersAt(cell.first, a, b), numbersAt(cell.first, a, b - 1)));
			}
		}

		if (byFirst || bySecond)
		{
			cellsOf[byFirst && bySecond ? 2 : (byFirst ? 0 : 1)].push_back(cell.first);   // (rising, as the map's keys are)
		}
	}

	std::vector<AvPxReadySet> sets;
	long long numbers = ready->numbers;

	for (int kind = 0; kind < 3; kind++)
	{
		if (cellsOf[kind].empty())
		{
			continue;
		}

		AvPxReadySet set;

		set.cells = cellsOf[kind];
		set.movers[0] = kind == 1 ? movers[1] : movers[0];
		set.movers[1] = kind == 2 ? movers[1] : -1;
		set.steps[0] = kind == 1 ? steps[1] : steps[0];
		set.steps[1] = kind == 2 ? steps[1] : 1;

		for (int32_t p = 0; p < set.steps[0]; p++)
		{
			for (int32_t q = 0; q < set.steps[1]; q++)
			{
				int32_t const a = kind == 1 ? 0 : p, b = kind == 1 ? p : q;
				AvPxReadyContent content;
				size_t at = 0;

				for (int l = 0; l < kAvPxReadyLists; l++)
				{
					size_t const stride = AvPxReady_Stride(l);

					for (int32_t s = 0; s < ready->listSheets[l]; s++, at += stride)
					{
						for (int32_t const cell : set.cells)
						{
							float const *const from = numbersAt(cell, a, b)->data() + at;

							content.lists[l].insert(content.lists[l].end(), from, from + stride);
						}
					}
				}

				size_t known = 0;

				for (; known < set.contents.size(); known++)
				{
					bool all = true;

					for (int l = 0; l < kAvPxReadyLists && all; l++)
					{
						std::vector<float> const &x = set.contents[known].lists[l], &y = content.lists[l];

						all = x.size() == y.size() && (x.empty() || memcmp(x.data(), y.data(), x.size() * sizeof(float)) == 0);
					}

					if (all)
					{
						break;
					}
				}

				if (known == set.contents.size())
				{
					numbers += (long long)(each * set.cells.size());

					if (numbers > kAvPxReadyMostNumbers)
					{
						return false;
					}

					set.contents.push_back(content);
				}

				set.contentOf.push_back((int32_t)known);
			}
		}

		sets.push_back(set);
	}

	if (ready->sets.size() + sets.size() > (size_t)kAvPxReadyMostSets)
	{
		return false;
	}

	ready->sets.insert(ready->sets.end(), sets.begin(), sets.end());
	ready->numbers = numbers;
	return true;
}

// THE HEIRS, for every content of every set: of each place of its cells that holds a floor at another step and none at this one,
//   - a floor of THE LEVEL'S (a mover's top came over it and left it no room): the nearest mover's top over it in its cell, for that is what stands in the water;
//     else the nearest floor under it;
//   - A MOVER'S TOP (it went from over the cell): the nearest floor under it: the water falls. Never a floor over it, which is a roof's;
//   - with none of those in its cell, the first place beside it that it passed its water to where it was there, holds a floor now, and lies within the pipe's limit.
// startHolds: whether a place of a cell in no set holds a floor (it does at every step or at none), and its height. A place that finds no heir is counted
inline void AvPxReady_FindHeirs(AvPxReadyPlaces *ready, double pipeLimit, std::function<bool(int32_t place, float *y)> const &startHolds)
{
	int32_t const cells = ready->cellsX * ready->cellsZ;
	std::vector<int32_t> setOf((size_t)cells, -1);

	for (size_t i = 0; i < ready->sets.size(); i++)
	{
		for (int32_t const c : ready->sets[i].cells)
		{
			setOf[(size_t)c] = (int32_t)i;
		}
	}

	for (size_t i = 0; i < ready->sets.size(); i++)
	{
		AvPxReadySet &set = ready->sets[i];
		size_t const count = set.cells.size();
		std::map<int32_t, size_t> placeInSet;

		for (size_t k = 0; k < count; k++)
		{
			placeInSet[set.cells[k]] = k;
		}

		// (number n of the list's four or one, for the set's k-th cell on sheet s)
		auto const at = [count](AvPxReadyContent const &content, int list, size_t s, size_t k, size_t n)
		{
			size_t const stride = AvPxReady_Stride(list);
			return content.lists[list][(s * count + k) * stride + n];
		};
		auto const holds = [&](AvPxReadyContent const &content, size_t s, size_t k) { return at(content, kAvPxReadyCells, s, k, 0) > 0.5f; };

		for (AvPxReadyContent &content : set.contents)
		{
			content.heirs.clear();
			content.heirless = 0;

			for (size_t k = 0; k < count; k++)
			{
				for (size_t s = 0; s < (size_t)ready->sheets; s++)
				{
					if (holds(content, s, k))
					{
						continue;
					}

					// what it is where it is there: whose, its height (a top's: the highest it stands over this cell), and where it passes its water
					bool there = false, top = false;
					float y = 0.0f;
					int32_t beside = -1;

					for (AvPxReadyContent const &other : set.contents)
					{
						if (!holds(other, s, k))
						{
							continue;
						}

						float const otherY = at(other, kAvPxReadyCells, s, k, 3);

						top = top || at(other, kAvPxReadyTopOf, s, k, 0) >= 0.0f;
						y = there ? (otherY < y ? otherY : y) : otherY;
						there = true;
					}

					if (!there)
					{
						continue;
					}

					int over = -1, under = -1;

					for (size_t t = 0; t < (size_t)ready->sheets; t++)
					{
						if (!holds(content, t, k))
						{
							continue;
						}

						float const y2 = at(content, kAvPxReadyCells, t, k, 3);

						if (!top && y2 < y && at(content, kAvPxReadyTopOf, t, k, 0) >= 0.0f && (over < 0 || y2 > at(content, kAvPxReadyCells, (size_t)over, k, 3)))
						{
							over = (int)t;
						}

						if (y2 >= y && (under < 0 || y2 < at(content, kAvPxReadyCells, (size_t)under, k, 3)))
						{
							under = (int)t;
						}
					}

					int const inCell = over >= 0 ? over : under;

					for (size_t o = 0; inCell < 0 && beside < 0 && o < set.contents.size() && ready->listSheets[kAvPxReadyNext] == ready->sheets; o++)
					{
						for (size_t side = 0; holds(set.contents[o], s, k) && beside < 0 && side < 4u; side++)
						{
							float const way = at(set.contents[o], kAvPxReadyNext, s, k, side);

							if (!(way >= 0.0f && way < (float)cells * (float)ready->sheets))
							{
								continue;
							}

							int32_t const place = (int32_t)way, cell = place % cells;
							float besideY = 0.0f;
							bool standing = false;

							if (setOf[(size_t)cell] == (int32_t)i)
							{
								size_t const k2 = placeInSet[cell];

								standing = holds(content, (size_t)(place / cells), k2);
								besideY = at(content, kAvPxReadyCells, (size_t)(place / cells), k2, 3);
							}
							else if (setOf[(size_t)cell] < 0)
							{
								standing = startHolds(place, &besideY);
							}

							beside = (standing && fabs((double)besideY - (double)y) <= pipeLimit) ? place : beside;
						}
					}

					AvPxReadyHeir heir;

					heir.place = (int32_t)s * cells + set.cells[k];
					heir.heir = inCell >= 0 ? (int32_t)inCell * cells + set.cells[k] : beside;

					if (heir.heir >= 0)
					{
						content.heirs.push_back(heir);
					}
					else
					{
						content.heirless++;
					}
				}
			}
		}
	}
}

#endif
