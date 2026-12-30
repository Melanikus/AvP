// The test for avpx/game/weather-water/water_ready_places.h: A MOVER'S PLACES MADE READY. What must hold: a content is written into the card's lists whole, where
// its cells are and nowhere else, or not at all; any step can follow any other; a cell two movers change takes the content of the pair of their steps; and a record
// with one length, cell, place, step or count that is not what it says is refused before anything is written. Written 2026-12-30 for the AvP port. tests/build.ps1
// compiles every tests/*_test.cpp file by itself and runs it; main() returns a non-zero result if any check failed. It runs none of the game.

#include <stdio.h>

#include <functional>
#include <string>
#include <vector>

#include "water_ready_places.h"

static int checksRun = 0, checksFailed = 0;

static void Check(bool good, std::string const &what)
{
	checksRun++;
	printf("  %s  %s\n", good ? "ok" : "FAILED", what.c_str());

	if (!good)
	{
		checksFailed++;
	}
}

static int const kCellsX = 4, kCellsZ = 2, kSheets = 2;
static size_t const kCells = 8;

// a content every number of which is `mark` plus where it lies in its list, so a number written to the wrong place shows
static AvPxReadyContent Content(size_t cells, float mark)
{
	AvPxReadyContent content;
	int const sheets[kAvPxReadyLists] = { kSheets, kSheets, kSheets, 0, kSheets, 0, 1, 1 };

	for (int l = 0; l < kAvPxReadyLists; l++)
	{
		for (size_t i = 0; i < (size_t)sheets[l] * cells * AvPxReady_Stride(l); i++)
		{
			content.lists[l].push_back(mark + (float)i);
		}
	}

	return content;
}

static AvPxReadyPlaces Ready()
{
	AvPxReadyPlaces ready;
	int const sheets[kAvPxReadyLists] = { kSheets, kSheets, kSheets, 0, kSheets, 0, 1, 1 };
	AvPxReadySet alone, both;

	ready.made = true;
	ready.cellsX = kCellsX;
	ready.cellsZ = kCellsZ;
	ready.sheets = kSheets;

	for (int l = 0; l < kAvPxReadyLists; l++)
	{
		ready.listSheets[l] = sheets[l];
	}

	// mover 0 alone: cells 1 and 6, three steps, the last two of which make the same
	alone.cells = { 1, 6 };
	alone.movers[0] = 0;
	alone.steps[0] = 3;
	alone.contentOf = { 0, 1, 1 };
	alone.contents = { Content(2, 1000.0f), Content(2, 2000.0f) };
	alone.contents[1].heirs.push_back({ (int32_t)(kCells + 1), 1 });
	alone.contents[0].tops.push_back({ (int32_t)(kCells + 1), 0 });
	// movers 0 and 1 together: cell 2, three steps by two
	both.cells = { 2 };
	both.movers[0] = 0;
	both.movers[1] = 1;
	both.steps[0] = 3;
	both.steps[1] = 2;
	both.contentOf = { 0, 1, 2, 3, 4, 5 };

	for (int i = 0; i < 6; i++)
	{
		both.contents.push_back(Content(1, 10000.0f * (float)(i + 1)));
	}

	ready.sets = { alone, both };

	for (AvPxReadySet const &set : ready.sets)
	{
		for (AvPxReadyContent const &content : set.contents)
		{
			for (int l = 0; l < kAvPxReadyLists; l++)
			{
				ready.numbers += (long long)content.lists[l].size();
			}
		}
	}

	return ready;
}

struct Lists
{
	std::vector<std::vector<float> > of[kAvPxReadyLists];

	explicit Lists(AvPxReadyPlaces const &ready)
	{
		for (int l = 0; l < kAvPxReadyLists; l++)
		{
			of[l].assign((size_t)ready.listSheets[l], std::vector<float>(kCells * AvPxReady_Stride(l), -7.0f));
		}
	}

	AvPxReadyInto Into()
	{
		AvPxReadyInto into;

		into.cells = kCells;

		for (int l = 0; l < kAvPxReadyLists; l++)
		{
			for (std::vector<float> &list : of[l])
			{
				into.lists[l].push_back(list.data());
				into.lengths[l].push_back(list.size());
			}
		}

		return into;
	}

	bool operator==(Lists const &o) const
	{
		for (int l = 0; l < kAvPxReadyLists; l++)
		{
			if (of[l] != o.of[l])
			{
				return false;
			}
		}

		return true;
	}
};

int main()
{
	AvPxReadyPlaces const ready = Ready();

	printf("the content of a step, written\n");
	{
		Check(AvPxReady_Whole(ready), "the record is whole");

		Lists lists(ready);
		AvPxReadyContent const *const at = AvPxReady_ContentOf(ready.sets[0], { 0, 0 });

		Check(at == &ready.sets[0].contents[0] && AvPxReady_Write(ready, ready.sets[0], *at, lists.Into()), "a set's content by its mover's step");

		// cell 6 is the set's second cell; on the second sheet its numbers start after a sheet of two cells
		Check(lists.of[kAvPxReadyCells][0][1 * 4] == 1000.0f && lists.of[kAvPxReadyCells][0][6 * 4 + 3] == 1007.0f && lists.of[kAvPxReadyCells][1][1 * 4] == 1008.0f
			&& lists.of[kAvPxReadyCells][1][6 * 4 + 3] == 1015.0f && lists.of[kAvPxReadyDoors][0][6] == 1001.0f, "each number where its sheet, cell and place say");

		long long touched = 0;

		for (int l = 0; l < kAvPxReadyLists; l++)
		{
			for (std::vector<float> const &list : lists.of[l])
			{
				for (float const n : list)
				{
					touched += n != -7.0f ? 1 : 0;
				}
			}
		}

		Check(touched == (long long)(4 * kSheets * 2 * 4 + 2 * 2), "and not one number of another cell");

		// any step after any other: 0, 2, 0 leaves what 0 alone leaves
		Lists again(ready);

		AvPxReady_Write(ready, ready.sets[0], *AvPxReady_ContentOf(ready.sets[0], { 0, 0 }), again.Into());
		AvPxReady_Write(ready, ready.sets[0], *AvPxReady_ContentOf(ready.sets[0], { 2, 0 }), again.Into());
		Check(!(again == lists), "another step is another content");
		AvPxReady_Write(ready, ready.sets[0], *AvPxReady_ContentOf(ready.sets[0], { 0, 0 }), again.Into());
		Check(again == lists, "any step can follow any other: back at the first, the lists are the first's");
	}

	printf("the steps\n");
	{
		Check(AvPxReady_ContentOf(ready.sets[0], { 1, 0 }) == AvPxReady_ContentOf(ready.sets[0], { 2, 1 }), "two steps that make the same share a content, whatever the other mover does");
		Check(AvPxReady_ContentOf(ready.sets[1], { 2, 1 }) == &ready.sets[1].contents[5] && AvPxReady_ContentOf(ready.sets[1], { 1, 0 }) == &ready.sets[1].contents[2], "a cell two movers change has the content of the pair of their steps");
		Check(!AvPxReady_ContentOf(ready.sets[0], { 3, 0 }) && !AvPxReady_ContentOf(ready.sets[0], { -1, 0 }) && !AvPxReady_ContentOf(ready.sets[1], { 0 }), "a step that is none, or a mover with none told: no content");
	}

	printf("what is not whole is not used\n");
	{
		struct Wrong
		{
			char const *what;
			std::function<void(AvPxReadyPlaces &)> make;
		};

		std::vector<Wrong> const wrongs = {
			{ "not made", [](AvPxReadyPlaces &r) { r.made = false; } },
			{ "a list a number short", [](AvPxReadyPlaces &r) { r.sets[0].contents[1].lists[kAvPxReadyNext].pop_back(); r.numbers--; } },
			{ "a list the level has none of", [](AvPxReadyPlaces &r) { r.sets[0].contents[0].lists[kAvPxReadyTaps].push_back(0.0f); r.numbers++; } },
			{ "a cell off the map", [](AvPxReadyPlaces &r) { r.sets[0].cells[1] = (int32_t)kCells; } },
			{ "a cell under none", [](AvPxReadyPlaces &r) { r.sets[0].cells[0] = -1; } },
			{ "a cell twice", [](AvPxReadyPlaces &r) { r.sets[0].cells[0] = 6; } },
			{ "a cell in two sets", [](AvPxReadyPlaces &r) { r.sets[1].cells[0] = 6; } },
			{ "a pair with no content", [](AvPxReadyPlaces &r) { r.sets[1].contentOf.pop_back(); } },
			{ "a pair naming a content past the last", [](AvPxReadyPlaces &r) { r.sets[1].contentOf[3] = 6; } },
			{ "no steps", [](AvPxReadyPlaces &r) { r.sets[0].steps[0] = 0; r.sets[0].contentOf.clear(); } },
			{ "one mover twice", [](AvPxReadyPlaces &r) { r.sets[1].movers[1] = 0; } },
			{ "steps of a second mover that is none", [](AvPxReadyPlaces &r) { r.sets[1].movers[1] = -1; } },
			{ "an heir off the map", [](AvPxReadyPlaces &r) { r.sets[0].contents[1].heirs[0].heir = (int32_t)(kCells * kSheets); } },
			{ "a place its own heir", [](AvPxReadyPlaces &r) { r.sets[0].contents[1].heirs[0].heir = r.sets[0].contents[1].heirs[0].place; } },
			{ "a top of a mover that is not the set's", [](AvPxReadyPlaces &r) { r.sets[0].contents[0].tops[0].mover = 1; } },
			{ "a top that names no mover", [](AvPxReadyPlaces &r) { r.sets[0].contents[0].tops[0].mover = -1; } },
			{ "another count of numbers than it says", [](AvPxReadyPlaces &r) { r.numbers++; } },
			{ "nine sheets", [](AvPxReadyPlaces &r) { r.sheets = 9; } },
			{ "a list on another count of sheets", [](AvPxReadyPlaces &r) { r.listSheets[kAvPxReadyNext] = 1; } },
			{ "a map past 512 cells a side", [](AvPxReadyPlaces &r) { r.cellsX = 513; } } };

		for (Wrong const &wrong : wrongs)
		{
			AvPxReadyPlaces bad = Ready();

			wrong.make(bad);
			Check(!AvPxReady_Whole(bad), std::string("refused: ") + wrong.what);
		}

		// and at the write, whole or not at all
		Lists lists(ready);
		Lists const untouched = lists;
		AvPxReadyInto shorter = lists.Into(), fewer = lists.Into(), nowhere = lists.Into(), otherMap = lists.Into();
		AvPxReadyContent const &content = ready.sets[0].contents[0];

		shorter.lengths[kAvPxReadyDoorUnder][0]--;
		fewer.lists[kAvPxReadyLips].pop_back();
		nowhere.lists[kAvPxReadyDoors][0] = nullptr;
		otherMap.cells = kCells + 1u;

		Check(!AvPxReady_Write(ready, ready.sets[0], content, shorter) && !AvPxReady_Write(ready, ready.sets[0], content, fewer) && !AvPxReady_Write(ready, ready.sets[0], content, nowhere)
			&& !AvPxReady_Write(ready, ready.sets[0], content, otherMap) && !AvPxReady_Write(ready, ready.sets[1], content, lists.Into()) && lists == untouched,
			"a list shorter than it is said, a sheet missing, a list that is nowhere, another map's, another set's content: refused, and not one number written");
	}

	printf("%d checks, %d failed\n", checksRun, checksFailed);
	return checksFailed ? 1 : 0;
}
