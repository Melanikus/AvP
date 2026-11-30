// avpx_rain_world_test.cpp: WHERE ONE OF AvPx's RAIN DROPS STOPS IN THE WORLD (3dc/avp/avpx_rain_world.h; Frost, 2026-11-30, the owner: "I want it
// absolute-space"). Every number here is worked out by hand: a 10 m box (x, y, z 0 to 10,000; y grows downwards, so its top is 0), cut into 1 m cells.
// Tried: the step down a box (and at the reader's tallest box), a drop falling to the bottom, one leaving the box in x along its slant, one landing on a
// roof's top, one drifting in under a covered cell, a slant below 0, a roof map too short to read, and a drop that leaves the box at once.
//
// Each check prints "ok" or "FAILED"; the last line says "<n> checks, <m> failed", and the test gives back 1 when any failed.

#include <stdio.h>

#include <string>

#include "avpx_rain_world.h"

static int checks = 0, checksFailed = 0;

static void Check(bool ok, std::string const &what)
{
	checks++;
	checksFailed += ok ? 0 : 1;
	printf("  %s  %s\n", ok ? "ok    " : "FAILED", what.c_str());
}

// A 10 x 10 roof map of 1 m cells, every cell open to the box's bottom (10,000) but the column of cells x 5000 to 6000, whose stop is `column`
static AvPxRoofMap Roofs(int column)
{
	AvPxRoofMap roofs;

	roofs.cell = 1000;
	roofs.cellsX = 10;
	roofs.cellsZ = 10;
	roofs.stop.assign(100, 10000);

	for (int j = 0; j < 10; j++)
	{
		roofs.stop[(size_t)j * 10 + 5] = column;
	}

	return roofs;
}

// One room's share, per open sky, of a pool of `pool` drops (SharesPerOpenSky for a level of that room alone)
static int One(AvPxRainWorld::Box const &box, AvPxRoofMap const *roofs, int pool, int intensity)
{
	std::vector<int> const shares = AvPxRainWorld::SharesPerOpenSky({ box }, { roofs }, { intensity }, pool);

	return shares.size() == 1 ? shares[0] : -1;
}

int main()
{
	using namespace AvPxRainWorld;

	Box box;

	box.xMax = box.yMax = box.zMax = 10000;

	printf("THE STEP DOWN A BOX\n");
	{
		Check(StepFor(10000, 1000) == 500, "a 10 m box, 1 m cells: half a cell, 500");
		Check(StepFor(10000, 0) == 500, "no roof map: 500 as well");
		Check(StepFor(1LL << 25, 1000) == (1LL << 25) / kMostSteps + 1, "the reader's tallest box (2^25): 131,073, so 256 steps cover it");
		Check(StepFor(0, 1000) == 500 && StepFor(-5, 1000) == 500, "no height (never made by the reader): still a step");
	}

	printf("A DROP WITH NO ROOF MAP\n");
	{
		Check(StopOf(box, 5000, 5000, 0.0, nullptr) == 10000, "straight down from the middle: the bottom");
		Check(StopOf(box, 5000, 5000, 1.0, nullptr) == 4500, "a slant of 1 from x 5000: it leaves the box at y 5000, so it stops where that step began, 4500");
		Check(StopOf(box, 5000, 5000, -1.0, nullptr) == 10000, "a slant below 0 counts as 0: the bottom");
		Check(StopOf(box, 9999, 5000, 0.3, nullptr) == 0, "at the box's last x with a slant: it leaves at once, no fall");

		Box tall;

		tall.xMax = tall.zMax = 10000;
		tall.yMin = -(1LL << 24);
		tall.yMax = 1LL << 24;
		Check(StopOf(tall, 5000, 5000, 0.0, nullptr) == (1LL << 24), "the reader's tallest box (2^25): the bottom, in at most 256 steps");

		Box level;

		level.xMin = 181764;
		level.xMax = 193198;
		level.yMin = -13670;
		level.yMax = 212;
		level.zMin = 83951;
		level.zMax = 89711;
		Check(StopOf(level, 185000, 85000, 0.0, nullptr) == 212, "Stranded's canyon 16 box, top below 0: its bottom, 212");
	}

	printf("A DROP AND THE ROOF MAP\n");
	{
		AvPxRoofMap const roof = Roofs(3000);   // the x 5000 to 6000 column: a roof's top at y 3000

		Check(StopOf(box, 5500, 5000, 0.0, &roof) == 3000, "straight down onto the roof: it stops on its top, 3000");
		Check(StopOf(box, 2500, 5000, 0.0, &roof) == 10000, "beside it: the bottom");

		AvPxRoofMap const covered = Roofs(0);   // the column covered: its stop at the box's top

		Check(StopOf(box, 4600, 5000, 0.2, &covered) == 1500,
		      "drifting in under the covered column (x reaches 5000 at y 2000): it stops where that step began, 1500, at the roof's edge");
		Check(StopOf(box, 3000, 5000, 0.2, &covered) == 9500,
		      "from x 3000 it reaches the column only at y 10000: it stops where that last step began, 9500");

		AvPxRoofMap shortMap = Roofs(3000);

		shortMap.stop.resize(50);
		Check(StopOf(box, 5500, 5000, 0.0, &shortMap) == 10000, "a roof map whose stops are too few for its cells is not read: the box alone");
	}

	printf("PER OPEN SKY (the owner, 2026-11-30: what he types is what falls under the sky)\n");
	{
		AvPxRoofMap half = Roofs(10000), quarter = Roofs(10000), dry = Roofs(10000), whole = Roofs(10000);

		half.open.clear();
		quarter.open.clear();
		whole.open.clear();

		for (int k = 0; k < 100; k++)
		{
			whole.open.push_back(k);

			if (k % 10 < 5)
			{
				half.open.push_back(k);   // the five columns x 0 to 5000 open, the rest under a roof
			}

			if (k % 10 < 5 && k / 10 < 5)
			{
				quarter.open.push_back(k);
			}
		}

		dry.open.clear();

		Check(OpenArea(box, nullptr) == 100000000LL, "no roof map: the whole 10 m box is open, 100 m2");
		Check(OpenArea(box, &half) == 50000000LL && OpenArea(box, &quarter) == 25000000LL, "half the cells open: 50 m2; a quarter: 25 m2");

		Box narrow = box;

		narrow.xMax = 9500;
		Check(OpenArea(narrow, &whole) == 95000000LL, "a box ending inside its last column of cells: that column counts only its 0.5 m, 95 m2");

		// A room alone, its pool the drops it may have at most; under the sky it is the number he typed
		Check(One(box, &half, 100, 10000) == 50, "HALF UNDER A ROOF, at 100 per 100 m2: 50 drops over its 50 m2 of sky, exactly 100 per 100 m2");
		Check(One(box, &quarter, 100, 10000) == 25, "a quarter open: 25 drops over its 25 m2");
		Check(One(box, &whole, 100, 10000) == 100 && One(box, nullptr, 100, 10000) == 100, "all open, or no roof map: the whole stretch, 100");
		Check(One(box, &half, 30, 10000) == 30, "a pool of 30: never more than it");
		Check(One(box, &half, 2, 244) == 1, "at 2.44 per 100 m2: 50 m2 of sky makes 1.22, so 1");
		Check(One(box, &half, 3, 0) == 1, "a version 1 room (Colony's density, one per 41 m2): 50 m2 makes 1");
		Check(One(box, &dry, 100, 10000) == 0, "no cell open to the sky: none");
		Check(One(box, &half, 0, 10000) == 0 && One(box, &half, -5, 10000) == 0, "no pool, or one below 0: none");
	}

	printf("THE POOL SHARED PER OPEN SKY (Vasquez's S1 on 8ef6db3a)\n");
	{
		// Vasquez's two rooms at 1000 per 100 m2, the pool's 131,072: A 100 m x 100 m all open, B the same, half under a roof (its 50 columns x 0 to 50 m)
		Box a, b;

		a.xMax = a.zMax = b.xMax = b.zMax = 100000;
		a.yMax = b.yMax = 10000;

		AvPxRoofMap bHalf;

		bHalf.cell = 1000;
		bHalf.cellsX = bHalf.cellsZ = 100;
		bHalf.stop.assign(10000, 10000);

		for (int k = 0; k < 10000; k++)
		{
			if (k % 100 < 50)
			{
				bHalf.open.push_back(k);
			}
		}

		std::vector<int> const shares = SharesPerOpenSky({ a, b }, { nullptr, &bHalf }, { 100000, 100000 }, 131072);
		Check(shares.size() == 2 && shares[0] == 87381 && shares[1] == 43691,
		      "OVER THE CAP: 100,000 and 50,000 wanted; one kept for each, the 131,070 left shared alike: 87,381 and 43,691, the pool full, both 873.8 per 100 m2");

		AvPxRoofMap half = Roofs(10000), dry = Roofs(10000);

		half.open.clear();
		dry.open.clear();

		for (int k = 0; k < 100; k++)
		{
			if (k % 10 < 5)
			{
				half.open.push_back(k);
			}
		}

		std::vector<int> under = SharesPerOpenSky({ box }, { &half }, { 10000 }, 1000);
		Check(under.size() == 1 && under[0] == 50, "under the cap: half of a 100 m2 room open, at 100 per 100 m2: its 50");
		under = SharesPerOpenSky({ box, box }, { &dry, nullptr }, { 10000, 10000 }, 1000);
		Check(under.size() == 2 && under[0] == 0 && under[1] == 100, "a room with no open cell gets none, and the open one beside it its whole 100");
		under = SharesPerOpenSky({ box, box }, { nullptr, &half }, { 10000, 10000 }, 0);
		Check(under.size() == 2 && under[0] == 0 && under[1] == 0, "no pool: none");
	}

	printf("A DROP'S PLACE OVER AN OPEN CELL (Vasquez's S2 on 8ef6db3a)\n");
	{
		AvPxRoofMap const cells = Roofs(10000);   // 10 x 10 cells of 1 m
		Box cut = box;

		cut.xMax = 9500;   // the last column and the last row of cells are cut to 0.5 m by the box
		cut.zMax = 9500;

		long long x = -1, z = -1;

		Check(PointInOpenCell(cut, cells, 95, 200, 300, &x, &z) && x == 5200 && z == 9300, "cell 95 (x 5 m, z 9 m): 0.2 m and 0.3 m into it, inside the box");
		x = z = -1;
		Check(!PointInOpenCell(cut, cells, 95, 200, 700, &x, &z), "0.7 m into the last row, past the box's 9.5 m: no place (it tries again), not a curtain on the edge");
		Check(!PointInOpenCell(cut, cells, 9, 700, 200, &x, &z), "0.7 m into the last column, past the box in x: no place");
		Check(!PointInOpenCell(cut, cells, 150, 0, 0, &x, &z) && !PointInOpenCell(cut, cells, -1, 0, 0, &x, &z), "a cell the map hasn't (150, -1): no place");
	}

	printf("%d checks, %d failed\n", checks, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
