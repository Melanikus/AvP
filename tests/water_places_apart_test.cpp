// The test for avpx/game/weather-water/water_places_apart.h: WHETHER TWO MAKINGS OF THE WATER'S MAP ARE THE SAME WATER. What must hold: the same floors on other
// sheets are nothing apart; A WRONG JOIN AND A WRONG HEIGHT, planted here in the second making's lists, are both found (the check that uses it is worth nothing
// without that); so are a floor missing on either side, another share of the rain, another width, and a fall where the other joins; and lists that are not two
// makings of one map are not held at all. Written 2026-12-30 for the AvP port. tests/build.ps1 compiles every tests/*_test.cpp file by itself and runs it; main()
// returns a non-zero result if any check failed. It runs none of the game.

#include <stdio.h>

#include <limits>
#include <string>
#include <vector>

#include "water_places_apart.h"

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

static size_t const kCells = 3;

// a making of three cells in a row, so many sheets of it, empty
struct Making
{
	std::vector<std::vector<float> > cells, next, width;

	explicit Making(size_t sheets) : cells(sheets, std::vector<float>(kCells * 4u, 0.0f)), next(sheets, std::vector<float>(kCells * 4u, -1.0f)), width(sheets, std::vector<float>(kCells * 4u, 0.0f)) {}

	void Floor(size_t s, size_t c, float y, float share)
	{
		cells[s][c * 4u] = 1.0f;
		cells[s][c * 4u + 1u] = share;
		cells[s][c * 4u + 2u] = 10000.0f;
		cells[s][c * 4u + 3u] = y;
	}

	// a pair along x: cell c on sheet s with cell c + 1 on sheet t
	void Join(size_t s, size_t c, size_t t, float wide)
	{
		next[s][c * 4u] = (float)(t * kCells + c + 1u);
		next[t][(c + 1u) * 4u + 1u] = (float)(s * kCells + c);
		width[s][c * 4u] = width[t][(c + 1u) * 4u + 1u] = wide;
	}

	AvPxPlacesLists Lists() const
	{
		AvPxPlacesLists lists;

		lists.cells = &cells;
		lists.next = &next;
		lists.width = &width;
		return lists;
	}
};

// a yard in cells 0 and 1, a door's top over cell 1, and a ledge in cell 2 the top falls to. top and yard: the sheets the door's top and the yard under it lie on
static Making Yard(size_t sheets, size_t top, size_t yard)
{
	Making m(sheets);

	m.Floor(0, 0, 0.0f, 1.0f);
	m.Floor(yard, 1, 5.0f, 0.0f);
	m.Floor(top, 1, -2500.0f, 1.0f);
	m.Floor(0, 2, 10.0f, 1.0f);
	m.Join(0, 0, yard, 1.0f);
	m.Join(yard, 1, 0, 2.0f / 3.0f);
	m.next[top][1u * 4u + 1u] = -2.0f;   // the top falls onto the yard's cell 0: place 0
	m.width[top][1u * 4u + 1u] = 1.0f;
	return m;
}

int main()
{
	Making const together = Yard(2, 0, 1), after = Yard(3, 2, 0);   // (every floor laid together: the top on the first sheet; the level's own first: the top after)
	AvPxPlacesApart const same = AvPxPlaces_Apart(kCells, after.Lists(), together.Lists());

	printf("the same water on other sheets\n");
	Check(same.held && same.places == 4 && same.All() == 0 && same.firstCell == -1, "the same floors, joined the same, on other sheets and on more of them: nothing apart");

	printf("the planted faults\n");
	{
		Making wrongJoin = after;

		wrongJoin.next[0][0u * 4u] = (float)(2u * kCells + 1u);   // the yard's cell 0 joined to the door's top, not to the yard under it
		AvPxPlacesApart const found = AvPxPlaces_Apart(kCells, wrongJoin.Lists(), together.Lists());

		Check(found.held && found.joinsOther == 1 && found.floorsMissing == 0 && found.firstCell == 0, "A WRONG JOIN, one side naming another floor of the same cell: found, and where");

		Making wrongHeight = after;

		wrongHeight.cells[0][1u * 4u + 3u] += 1.0f;
		AvPxPlacesApart const high = AvPxPlaces_Apart(kCells, wrongHeight.Lists(), together.Lists());

		Check(high.held && high.floorsMissing == 2 && high.joinsOther >= 1 && high.firstCell == 0, "A WRONG HEIGHT, one floor 1 mm off: no floor of either answers the other, and its neighbours join another floor");
	}

	printf("and the rest\n");
	{
		Making gone = after, rain = after, narrow = after, joined = after, nowhere = after;

		gone.cells[2][1u * 4u] = 0.0f;
		Check(AvPxPlaces_Apart(kCells, gone.Lists(), together.Lists()).floorsMissing == 1 && AvPxPlaces_Apart(kCells, together.Lists(), gone.Lists()).floorsMissing == 1, "a floor one of them has not: found from either side");
		rain.cells[0][1u * 4u + 1u] = 1.0f;
		Check(AvPxPlaces_Apart(kCells, rain.Lists(), together.Lists()).floorsOther == 1, "rain on a floor under cover: found");
		narrow.width[0][0u * 4u] = 1.0f / 3.0f;
		Check(AvPxPlaces_Apart(kCells, narrow.Lists(), together.Lists()).widthsOther == 1 && AvPxPlaces_Apart(kCells, narrow.Lists(), together.Lists()).joinsOther == 0, "the same join through a narrower side: found");
		joined.next[2][1u * 4u + 1u] = 0.0f;
		Check(AvPxPlaces_Apart(kCells, joined.Lists(), together.Lists()).joinsOther == 1, "a join where the other has a fall to the same floor: found");
		nowhere.next[0][2u * 4u] = 100.0f;
		Check(AvPxPlaces_Apart(kCells, nowhere.Lists(), nowhere.Lists()).joinsOther == 1, "a side that names a place off the map is wrong even against itself");
		nowhere.next[0][2u * 4u] = std::numeric_limits<float>::quiet_NaN();
		Check(AvPxPlaces_Apart(kCells, nowhere.Lists(), nowhere.Lists()).joinsOther == 1, "and so is one that is no number");
	}

	printf("what is not held\n");
	{
		Making shorter = after;
		AvPxPlacesLists none;

		shorter.width.pop_back();
		Check(!AvPxPlaces_Apart(kCells, shorter.Lists(), together.Lists()).held && !AvPxPlaces_Apart(kCells + 1u, after.Lists(), together.Lists()).held && !AvPxPlaces_Apart(kCells, none, together.Lists()).held
			&& !AvPxPlaces_Apart(0, after.Lists(), together.Lists()).held, "lists of other lengths, of another map, or none: not held, which is no agreement");
	}

	printf("%d checks, %d failed\n", checksRun, checksFailed);
	return checksFailed ? 1 : 0;
}
