// The test for avpx/game/weather-water/water_ready_places.h: A MOVER'S PLACES MADE READY. What must hold: a content is written into the card's lists whole, where
// its cells are and nowhere else, or not at all; any step can follow any other; a cell two movers change takes the content of the pair of their steps; and a record
// with one length, cell, place, step or count that is not what it says is refused before anything is written. Written 2026-12-30 for the AvP port. tests/build.ps1
// compiles every tests/*_test.cpp file by itself and runs it; main() returns a non-zero result if any check failed. It runs none of the game.

#include <stdio.h>

#include <functional>
#include <limits>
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
	int const sheets[kAvPxReadyLists] = { kSheets, kSheets, kSheets, 0, kSheets, 0, 1, 1, kSheets, kSheets, kSheets, 1 };

	for (int l = 0; l < kAvPxReadyLists; l++)
	{
		for (size_t i = 0; i < (size_t)sheets[l] * cells * AvPxReady_Stride(l); i++)
		{
			content.lists[l].push_back(l == kAvPxReadyTopOf ? -1.0f : mark + (float)i);
		}
	}

	return content;
}

static AvPxReadyPlaces Ready()
{
	AvPxReadyPlaces ready;
	int const sheets[kAvPxReadyLists] = { kSheets, kSheets, kSheets, 0, kSheets, 0, 1, 1, kSheets, kSheets, kSheets, 1 };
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
	alone.contents[0].lists[kAvPxReadyTopOf][2] = 0.0f;   // (cell 1 on the second sheet: mover 0's top)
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
	std::vector<std::vector<int32_t> > whole[kAvPxReadyLists];

	explicit Lists(AvPxReadyPlaces const &ready)
	{
		for (int l = 0; l < kAvPxReadyLists; l++)
		{
			of[l].assign(AvPxReady_WholeNumbers(l) ? 0u : (size_t)ready.listSheets[l], std::vector<float>(kCells * AvPxReady_Stride(l), -7.0f));
			whole[l].assign(AvPxReady_WholeNumbers(l) ? (size_t)ready.listSheets[l] : 0u, std::vector<int32_t>(kCells * AvPxReady_Stride(l), -7));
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

			for (std::vector<int32_t> &list : whole[l])
			{
				into.whole[l].push_back(list.data());
				into.lengths[l].push_back(list.size());
			}
		}

		return into;
	}

	bool operator==(Lists const &o) const
	{
		for (int l = 0; l < kAvPxReadyLists; l++)
		{
			if (of[l] != o.of[l] || whole[l] != o.whole[l])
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
			&& lists.of[kAvPxReadyCells][1][6 * 4 + 3] == 1015.0f && lists.of[kAvPxReadyDoors][0][6] == 1001.0f && lists.whole[kAvPxReadyPart][1][6] == 1003
			&& lists.whole[kAvPxReadyTopOf][1][1] == 0 && lists.whole[kAvPxReadySky][0][1] == 1000, "each number where its sheet, cell and place say");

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

		for (int l = 0; l < kAvPxReadyLists; l++)
		{
			for (std::vector<int32_t> const &list : lists.whole[l])
			{
				for (int32_t const n : list)
				{
					touched += n != -7 ? 1 : 0;
				}
			}
		}

		Check(touched == (long long)(4 * kSheets * 2 * 4 + 2 * 2 + 3 * kSheets * 2 + 2), "and not one number of another cell");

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
			{ "a top of a mover that is not the set's", [](AvPxReadyPlaces &r) { r.sets[0].contents[0].lists[kAvPxReadyTopOf][2] = 1.0f; } },
			{ "a part that is no whole number", [](AvPxReadyPlaces &r) { r.sets[0].contents[0].lists[kAvPxReadyPart][0] = 0.5f; } },
			{ "a number that is none", [](AvPxReadyPlaces &r) { r.sets[0].contents[0].lists[kAvPxReadyWidth][3] = std::numeric_limits<float>::quiet_NaN(); } },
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

	printf("the sets found from the makings\n");
	{
		// two movers of two steps each on a row of four cells: cell 0 turns with the first, 1 with both, 2 with the second; 3 is the same in every making
		AvPxReadyPlaces found = Ready();
		size_t const each = AvPxReady_NumbersOfACell(found);
		AvPxReadyCells start;
		std::vector<AvPxReadyCells> makings(4);
		int32_t const movers[2] = { 4, 7 }, steps[2] = { 2, 2 };

		found.sets.clear();
		found.numbers = 0;

		for (int32_t c = 0; c < 4; c++)
		{
			start[c] = std::vector<float>(each, -1.0f);
		}

		for (int32_t a = 0; a < 2; a++)
		{
			for (int32_t b = 0; b < 2; b++)
			{
				AvPxReadyCells &making = makings[(size_t)(a * 2 + b)];

				if (a > 0) { making[0] = std::vector<float>(each, 1.0f); }
				if (a > 0 || b > 0) { making[1] = std::vector<float>(each, (float)(a * 2 + b)); }
				if (b > 0) { making[2] = std::vector<float>(each, 2.0f); }
				making[3] = std::vector<float>(each, 9.0f);
			}
		}

		bool const sorted = AvPxReady_AddSets(&found, movers, steps, start, makings, { 0, 1, 2, 3 });

		Check(sorted && found.sets.size() == 3 && found.sets[0].cells == std::vector<int32_t>{ 0 } && found.sets[0].movers[0] == 4 && found.sets[0].movers[1] == -1 && found.sets[0].contents.size() == 2
			&& found.sets[1].cells == std::vector<int32_t>{ 2 } && found.sets[1].movers[0] == 7 && found.sets[1].steps[0] == 2 && found.sets[2].cells == std::vector<int32_t>{ 1 }
			&& found.sets[2].movers[0] == 4 && found.sets[2].movers[1] == 7 && found.sets[2].contents.size() == 4,
			"a cell goes to the mover it turns with, or to both, and one that never turns to none");
		Check(sorted && found.numbers == (long long)each * 8 && found.sets[1].contents[0].lists[kAvPxReadyNext][0] == -1.0f && found.sets[1].contents[1].lists[kAvPxReadyNext][0] == 2.0f
			&& found.sets[2].contents[3].lists[kAvPxReadyNext][0] == 3.0f, "with the numbers of each making, the start's where a making changed nothing");

		// one mover of three steps, two of which are one making
		int32_t const one[2] = { 4, -1 }, three[2] = { 3, 1 };
		AvPxReadyPlaces single = found;

		single.sets.clear();
		single.numbers = 0;
		Check(AvPxReady_AddSets(&single, one, three, start, makings, { 0, 2, 2 }) && single.sets.size() == 1 && single.sets[0].cells == std::vector<int32_t>({ 0, 1 }) && single.sets[0].contentOf == std::vector<int32_t>({ 0, 1, 1 }),
			"one mover by itself: its cells in one set, and steps that make the same share a content");

		std::vector<AvPxReadyCells> shorter = makings, strange = makings;

		shorter[1].begin()->second.pop_back();
		strange[0][5] = std::vector<float>(each, 0.0f);
		Check(!AvPxReady_AddSets(&single, movers, steps, start, makings, { 0, 1, 2 }) && !AvPxReady_AddSets(&single, movers, steps, start, makings, { 0, 1, 2, 4 }) && !AvPxReady_AddSets(&single, movers, steps, start, shorter, { 0, 1, 2, 3 })
			&& !AvPxReady_AddSets(&single, movers, steps, start, strange, { 0, 1, 2, 3 }) && single.sets.size() == 1, "makings that are not what they say put nothing");
	}

	printf("where the water goes\n");
	{
		// a map of three cells on three sheets, and one door whose set is cell 0 and cell 2. Open: cell 0 has a roof (sheet 0, y -4000) and a floor (sheet 1, y 0), cell 2 a yard
		// (sheet 0, y 0). Shut: its top stands in cell 0 on sheet 2 at y -300, with no room for the floor under it, and over cell 2, on sheet 1 at y -2500, the yard still there
		int const names[kAvPxReadyLists] = { 3, 3, 3, 0, 3, 0, 0, 0, 3, 3, 3, 1 };
		AvPxReadyPlaces doors;
		AvPxReadySet set;

		doors.made = true;
		doors.cellsX = 3;
		doors.cellsZ = 1;
		doors.sheets = 3;

		for (int l = 0; l < kAvPxReadyLists; l++)
		{
			doors.listSheets[l] = names[l];
		}

		set.cells = { 0, 2 };
		set.movers[0] = 0;
		set.steps[0] = 2;
		set.contentOf = { 0, 1 };

		auto const blank = [&]()
		{
			AvPxReadyContent content;

			for (int l = 0; l < kAvPxReadyLists; l++)
			{
				content.lists[l].assign((size_t)names[l] * 2u * AvPxReady_Stride(l), (l == kAvPxReadyCells || l == kAvPxReadyWidth || l == kAvPxReadyReal) ? 0.0f : -1.0f);
			}

			return content;
		};
		auto const floorAt = [](AvPxReadyContent &content, size_t sheet, size_t k, float y, float mover)
		{
			content.lists[kAvPxReadyCells][(sheet * 2u + k) * 4u] = 1.0f;
			content.lists[kAvPxReadyCells][(sheet * 2u + k) * 4u + 3u] = y;
			content.lists[kAvPxReadyTopOf][sheet * 2u + k] = mover;
		};
		AvPxReadyContent open = blank(), shut = blank();

		floorAt(open, 0, 0, -4000.0f, -1.0f);
		floorAt(open, 1, 0, 0.0f, -1.0f);
		floorAt(open, 0, 1, 0.0f, -1.0f);
		floorAt(shut, 0, 0, -4000.0f, -1.0f);
		floorAt(shut, 2, 0, -300.0f, 0.0f);
		floorAt(shut, 0, 1, 0.0f, -1.0f);
		floorAt(shut, 1, 1, -2500.0f, 0.0f);
		set.contents = { open, shut };
		doors.sets = { set };

		auto const noOther = [](int32_t, float *) { return false; };

		AvPxReady_FindHeirs(&doors, 1000.0, noOther);

		std::vector<AvPxReadyHeir> const &opened = doors.sets[0].contents[0].heirs, &closed = doors.sets[0].contents[1].heirs;

		Check(closed.size() == 1 && closed[0].place == 1 * 3 + 0 && closed[0].heir == 2 * 3 + 0, "the door shuts over a floor with no room left: its water goes to the door's top");
		Check(opened.size() == 2 && opened[0].place == 2 * 3 + 0 && opened[0].heir == 1 * 3 + 0, "the door opens under a roof: the top's water falls to the floor under it, NOT up to the roof");
		Check(opened.size() == 2 && opened[1].place == 1 * 3 + 2 && opened[1].heir == 0 * 3 + 2, "and in the yard, to the yard");

		// a top over a cell with nothing under it (a gap): to the place beside it that it passed its water to, if that stands and is near enough in height
		AvPxReadyPlaces gap = doors;

		gap.sets[0].contents[0].lists[kAvPxReadyCells][1u * 4u] = 0.0f;   // (cell 2 has no yard, open or shut)
		gap.sets[0].contents[1].lists[kAvPxReadyCells][1u * 4u] = 0.0f;
		gap.sets[0].contents[1].lists[kAvPxReadyNext][(1u * 2u + 1u) * 4u + 1u] = 1.0f;   // its top passes its water toward -x, to cell 1's place on the first sheet
		AvPxReadyPlaces deep = gap;

		AvPxReady_FindHeirs(&gap, 1000.0, [](int32_t place, float *y) { *y = -2400.0f; return place == 1; });
		AvPxReady_FindHeirs(&deep, 1000.0, [](int32_t place, float *y) { *y = 5000.0f; return place == 1; });
		Check(gap.sets[0].contents[0].heirs.size() == 2 && gap.sets[0].contents[0].heirs[1].heir == 1 && gap.sets[0].contents[0].heirless == 0, "a top over a gap: its water goes to the place beside that it passed it to");
		Check(deep.sets[0].contents[0].heirs.size() == 1 && deep.sets[0].contents[0].heirless == 1, "but not past the pipe's limit: then it has no heir, and is counted");
	}

	printf("%d checks, %d failed\n", checksRun, checksFailed);
	return checksFailed ? 1 : 0;
}
