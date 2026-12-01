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

// The overlap rule's verdict on cell k of room `module`'s map (CellOwnedByAnother), with every raining room's box and map, through their grid
static bool CellLeft(std::vector<AvPxRainWorld::Box> const &boxes, std::vector<AvPxRoofMap const *> const &maps, int module, int k)
{
	AvPxRainWorld::RoomGrid grid;
	AvPxRainWorld::Others o;

	grid.Build(boxes);
	o.boxes = &boxes;
	o.maps = &maps;
	o.grid = &grid;
	return AvPxRainWorld::CellOwnedByAnother(o, module, *maps[(size_t)module], k);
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

	printf("RAIN FROM THE SKY (the owner, 2026-11-30: \"Fall from the sky height\")\n");
	{
		Check(SkyStart(-60614, -13670) == -60614, "Stranded: its rooms' top at 13.7 m, the level's sky at 60.6 m: they start at the sky");
		Check(SkyStart(-292625, -13670) == -77670, "Colony's sky at 292.6 m over a 13.7 m top: held 64 m above the top, 77.7 m");
		Check(SkyStart(-5000, -13670) == -13670, "a sky below the top (never made): the top");
		Check(StartUpwind(5000, 0.25, 4000) == 4000, "a drop landing at 5000 after a 4 m fall drifting 0.25: starts 1 m upwind, at 4000");
		Check(StartUpwind(5000, -0.5, 2000) == 6000, "drifting the other way, 0.5 over 2 m: starts at 6000");

		Box a, b;

		a.xMax = a.yMax = a.zMax = 10000;
		b.xMin = b.zMin = 5000;
		b.xMax = b.zMax = 15000;
		b.yMax = 10000;

		std::vector<Box> const both = { a, b };

		Check(LandingOwnedByAnother(both, 1, 6000, 5000, 6000), "THE OVERLAP RULE: B's landing inside A's box is A's (A comes first)");
		Check(!LandingOwnedByAnother(both, 0, 6000, 5000, 6000), "A's own landing there is its own");
		Check(!LandingOwnedByAnother(both, 1, 12000, 5000, 12000), "B's landing outside A is B's");
		Check(LandingOwnedByAnother(both, 1, 6000, -2, 6000) && !LandingOwnedByAnother(both, 1, 6000, -3, 6000),
		      "2 units above A's top counts as in it (the roof map's own tolerance), 3 doesn't");

		// Vasquez's Q1 (the order gap): A's landing ABOVE its own box, inside a room over it that comes later. C, x and z 0 to 10000, y -20000 to
		// -1000, lies over A (y 0 to 10000): a face at -5000 over A's column is in C's box, so it is C's, and A leaves it (else both rain on it). A
		// landing in no box at all stays with its own room
		Box overA = a;

		overA.yMin = -20000;
		overA.yMax = -1000;

		std::vector<Box> const stacked = { a, overA };

		Check(LandingOwnedByAnother(stacked, 0, 6000, -5000, 6000) && !LandingOwnedByAnother(stacked, 1, 6000, -5000, 6000),
		      "A's landing above its own box, inside a LATER room's over it (C's): C's, not A's");
		Check(!LandingOwnedByAnother(both, 0, 20000, 5000, 20000) && !LandingOwnedByAnother(both, 1, 20000, 5000, 20000),
		      "a landing in no room's box: its own room keeps it");

		Box const reach = RainReach(a, -50000, 0.3504, 1.0, 0.0);

		Check(reach.xMin == -21024 && reach.xMax == 10000 && reach.zMin == 0 && reach.zMax == 10000 && reach.yMin == -50000 && reach.yMax == 10000,
		      "the column box of stock's drift (0.3504 toward +x) over a 60 m fall: 21.0 m upwind in x, from the sky to the floor");

		Box const leaning = RainReach(a, -50000, 0.3504, 0.6, -0.8);

		Check(leaning.xMin == -12614 && leaning.xMax == 10000 && leaning.zMin == 0 && leaning.zMax == 26819,
		      "toward +x and -z (0.6, -0.8): upwind is -x and +z, 12.6 m and 16.8 m (+z past its own 10 m: 26.8 m)");
		Check(WithinReach(reach, 5000, 5000, 5000, 120000), "a camera inside the column box: drawn");
		Check(WithinReach(reach, 130000, 5000, 5000, 120000) && !WithinReach(reach, 130001, 5000, 5000, 120000),
		      "120 m past its edge: drawn; 1 unit more: not");
	}

	printf("THE WALK FROM THE SKY (its real landing, and the door it passes)\n");
	{
		// The 10 m box of 1 m cells, its top at 0 (the sky here), the floor at 10000. A door's shut face over the column of cells x 5000 to 6000, 3 m down
		AvPxRoofMap map = Roofs(10000);

		map.doorStop.assign(100, 0);
		map.doorSlot.assign(100, 0);

		for (int j = 0; j < 10; j++)
		{
			map.doorStop[(size_t)j * 10 + 5] = 3000;
			map.doorSlot[(size_t)j * 10 + 5] = 1;
		}

		// Dietrich's case: a drop landing at x 6200 (no door over that cell), drifting 0.2, starts at 4200; it enters the door's column at x 5000, 4 m down,
		// below the shut face: that door is its door, though its landing cell has none
		PathEnd end = WalkFromSky(box, map, 4200, 5500, 0.2, 0.0, 0, 10000);

		Check(end.stop == 10000 && end.doorSlot == 1 && end.doorStop == 3000, "a drop crossing a shut door's cell and landing in the next: door 1, at 3000 (the landing cell says none)");

		// A roof upwind: the column x 3000 to 4000 stops at 4000. A drop landing at x 4500 drifting 0.2 starts at 2500, enters that column at y 2500
		// (above its roof) and passes the roof's 4000 there: it lands on that roof
		AvPxRoofMap roof = Roofs(10000);

		for (int j = 0; j < 10; j++)
		{
			roof.stop[(size_t)j * 10 + 3] = 4000;
		}

		end = WalkFromSky(box, roof, 2500, 5500, 0.2, 0.0, 0, 10000);
		Check(end.stop == 4000 && end.doorSlot == 0, "an upwind roof on its way (x 3000 to 4000 at 4000): it lands on that roof, 4000, not its own landing");

		// The same column as a block 8 m high (its top 2000): the drop enters it from the side at y 2500, below its top: it stops where that step began
		for (int j = 0; j < 10; j++)
		{
			roof.stop[(size_t)j * 10 + 3] = 2000;
		}

		end = WalkFromSky(box, roof, 2500, 5500, 0.2, 0.0, 0, 10000);
		Check(end.stop == 2000, "a block entered from the side (its top 2000, met at 2500): it stops where that step began, 2000");

		AvPxRoofMap const plain = Roofs(10000);   // no door fields at all

		end = WalkFromSky(box, plain, 4200, 5500, 0.2, 0.0, 0, 10000);
		Check(end.stop == 10000 && end.doorSlot == 0, "a map with no door fields: no door, its landing as chosen");
		end = WalkFromSky(box, map, 2500, 5500, 0.0, 0.0, 0, 10000);
		Check(end.stop == 10000 && end.doorSlot == 0, "straight down beside the door's column: its own landing, no door");

		Box tall = box;

		tall.yMin = -(1LL << 24);
		end = WalkFromSky(tall, plain, 5000, 5000, 0.0, 0.0, -(1LL << 24), 10000);
		Check(end.stop == 10000 && end.steps <= kMostSteps, "a fall of 33.5 km (the reader's tallest): at most 256 steps (Tao 3)");
	}

	printf("THE WALK OFF ITS OWN MAP (Vasquez's Q2: another room's roof upwind stops a drop)\n");
	{
		// Room A, x 0 to 10000, with a roof at 4000 over x 6000 to 10000 (its floor 10000 elsewhere); room B beside it, x 10000 to 20000, all floor.
		// A drop of B lands at x 11000 drifting 0.4: it starts at 7000, over A's roof, and falls into it at y 4000 (x 8600)
		Box a = box, b = box;

		b.xMin = 10000;
		b.xMax = 20000;

		AvPxRoofMap roofA = Roofs(10000), floorB = Roofs(10000);

		for (int j = 0; j < 10; j++)
		{
			for (int i = 6; i < 10; i++)
			{
				roofA.stop[(size_t)j * 10 + (size_t)i] = 4000;
			}
		}

		std::vector<Box> const rooms = { a, b };
		std::vector<AvPxRoofMap const *> const maps = { &roofA, &floorB };
		RoomGrid grid;

		grid.Build(rooms);

		Others others;

		others.boxes = &rooms;
		others.maps = &maps;
		others.grid = &grid;
		others.self = 1;

		PathEnd end = WalkFromSky(b, floorB, 7000, 5500, 0.4, 0.0, 0, 10000, &others);

		Check(end.stop == 4000, "a drop of B starting over A's roof: it ends on A's roof at 4000, not through it on B's floor");
		end = WalkFromSky(b, floorB, 7000, 5500, 0.4, 0.0, 0, 10000);
		Check(end.stop == 10000, "with no other rooms given: B's own map alone, as before");
		end = WalkFromSky(b, floorB, 8000, 5500, 0.2, 0.0, 0, 10000, &others);
		Check(end.stop == 4000, "starting over A's roof at 8000 drifting 0.2: on A's roof at 4000 as well");
		end = WalkFromSky(b, floorB, 9000, 5500, 0.4, 0.0, 0, 10000, &others);
		Check(end.stop == 10000, "starting at 9000 drifting 0.4: it crosses into B at y 2500, above A's roof (4000), and lands on B's floor");
		Check(end.deepestOffMap == -1, "its path off B's map lies in A's box and is read on A's map: no unread point (deepestOffMap -1)");
		end = WalkFromSky(b, floorB, 9000, 5500, 0.4, 0.0, 0, 10000);
		Check(end.deepestOffMap >= 0, "with no other rooms given, that path off B's map is unread");
		Check(grid.At(15000, 5000) && !grid.At(-50000, 5000), "the grid finds the rooms over an x, z, and none far outside them");
	}

	printf("THE COST'S BOUND OFF ITS OWN MAP (Vasquez's MUST on 75801a12, Tao 3: a thousand rooms over one grid cell)\n");
	{
		// Room 0 (x 0 to 10000, all floor) is the drop's own. Rooms 1 to 1000 lie beside it, x 10000 to 20000, each a thin box far below (y 20000 to
		// 20000 + its number) whose map is one 10 m cell roofed at its top: each holds the drop's x, z off its own map and lies below it, so an
		// off-map step looks at all thousand and none stops it. A drop of room 0 landing at x 9000 drifting -0.4 starts at 13000: its steps at y 500
		// to 7500 (half a cell each) are off its map, 15 steps of 1000 room reads
		std::vector<Box> rooms(1001, box);
		AvPxRoofMap thin;

		thin.cell = 10000;
		thin.cellsX = thin.cellsZ = 1;
		thin.stop.assign(1, 20000);

		AvPxRoofMap const floor0 = Roofs(10000);
		std::vector<AvPxRoofMap const *> maps(1001, &thin);

		maps[0] = &floor0;

		for (int q = 1; q <= 1000; q++)
		{
			rooms[(size_t)q].xMin = 10000;
			rooms[(size_t)q].xMax = 20000;
			rooms[(size_t)q].yMin = 20000;
			rooms[(size_t)q].yMax = 20000 + q;
		}

		RoomGrid grid;

		grid.Build(rooms);

		Others others;
		long long readsLeft = 1LL << 20, pastBudget = 0;

		others.boxes = &rooms;
		others.maps = &maps;
		others.grid = &grid;
		others.self = 0;
		others.readsLeft = &readsLeft;
		others.pastBudget = &pastBudget;

		PathEnd end = WalkFromSky(box, floor0, 13000, 5500, -0.4, 0.0, 0, 10000, &others);

		Check(end.stop == 10000 && end.deepestOffMap == -1, "a thousand rooms below its path: none stops it, and every off-map point is read");
		Check((1LL << 20) - readsLeft == 15000 && pastBudget == 0, "its 15 off-map steps take 15,000 room reads from the bound, every one counted");

		readsLeft = 2500;
		end = WalkFromSky(box, floor0, 13000, 5500, -0.4, 0.0, 0, 10000, &others);
		Check(readsLeft == 0 && pastBudget == 13, "with 2,500 reads left: 1000, 1000, then 500 and the bound is spent; steps 3 to 15 are past it (13)");
		Check(end.stop == 10000 && end.deepestOffMap == 7500, "past the bound an off-map point is unread (no room's), the last at y 7500");

		pastBudget = 0;
		end = WalkFromSky(box, floor0, 13000, 5500, -0.4, 0.0, 0, 10000, &others);
		Check(readsLeft == 0 && pastBudget == 15 && end.deepestOffMap == 7500, "with the bound spent: no room read at all, all 15 off-map points unread");
	}

	printf("THE OVERLAP RULE BY AREA (Bishop's order on #329, 2026-12-01: stacked rooms, cut cells, the grid and its bound)\n");
	{
		// STACKED ROOMS (ColonyStormAll's LargeSpace, the air over the yard): A, x and z 0 to 10000, y -10000 to -2000, over B, the same x and z, y
		// -2000 to 10000. A's line meets nothing, so its stop is its box's bottom, -2000: no surface. The drop falls on into B, whose own line lands
		// on B's floor, so that landing is B's (judged just below A's bottom), else both rain the same air and A's drops end in it
		Box upper = box, lower = box;

		upper.yMin = -10000;
		upper.yMax = -2000;
		lower.yMin = -2000;

		std::vector<Box> const stack = { upper, lower };

		Check(LandingOwnedByAnother(stack, 0, 5000, -2000, 5000, true), "a landing of A's that met nothing (its box's bottom, -2000) is B's, the room it falls into");
		Check(!LandingOwnedByAnother(stack, 0, 5000, -2000, 5000, false), "a face met at A's bottom is A's: A comes first and holds it");
		Check(!LandingOwnedByAnother(stack, 1, 5000, 10000, 5000, true), "B's own landing at its floor, nothing below it: B keeps it");
		Check(!LandingOwnedByAnother({ upper }, 0, 5000, -2000, 5000, true), "with no room below, A keeps its bottom");
		Check(!LandingOwnedByAnother({ upper, upper }, 0, 5000, -2000, 5000, true) && LandingOwnedByAnother({ upper, upper }, 1, 5000, -2000, 5000, true),
		      "two boxes over one bottom, nothing below: the first keeps it, the second leaves it (not both)");

		// A CUT CELL (Vasquez on 75801a12): A, x 0 to 10500 (its last cell, 10000 to 11000, cut at 10500: its middle is past A's box), beside B, x 10500
		// to 20000, which comes first. Judged at that middle, A gave the cell to B, whose drops never land in A: a strip 0.5 m wide stayed dry
		Box cutA = box, nextB = box;

		cutA.xMax = 10500;
		nextB.xMin = 10500;
		nextB.xMax = 20000;

		AvPxRoofMap mapA;

		mapA.cell = 1000;
		mapA.cellsX = 11;
		mapA.cellsZ = 10;
		mapA.stop.assign(110, 10000);

		Check(!CellLeft({ nextB, cutA }, { nullptr, &mapA }, 1, 10), "A's cut cell (10000 to 10500 inside its box) is A's: judged inside its box, not at a middle past it");

		Box overB = nextB, halfB = nextB;

		overB.xMin = 9000;
		halfB.xMin = 9500;
		Check(CellLeft({ overB, cutA }, { nullptr, &mapA }, 1, 9) && CellLeft({ overB, cutA }, { nullptr, &mapA }, 1, 10) && !CellLeft({ overB, cutA }, { nullptr, &mapA }, 1, 8),
		      "cells wholly inside a box that comes first are left to it, the one beside it kept");

		// A cell half inside B (B from 9500; A's cell 9, 9000 to 10000): kept, and each of its drops judged at its own landing
		std::vector<Box> const half = { halfB, cutA };

		Check(!CellLeft(half, { nullptr, &mapA }, 1, 9), "a cell half inside a box that comes first: kept (A's half is A's)");
		Check(LandingOwnedByAnother(half, 1, 9700, 10000, 5000) && !LandingOwnedByAnother(half, 1, 9300, 10000, 5000), "and a drop of it in B's half is B's, one in A's half A's");

		// THE GRID AND ITS BOUND (Vasquez's SHOULD and MUST on 75801a12): the judge reads only the rooms the grid lists over x, z (in the level's
		// order, so the same answer), each taking one read from the bound; with none left, the point is the module's own
		RoomGrid grid;
		long long left = 100;

		grid.Build(half);

		bool const atB = LandingOwnedByAnother(half, 1, 9700, 10000, 5000, false, &grid, &left), atA = LandingOwnedByAnother(half, 1, 9300, 10000, 5000, false, &grid, &left);

		Check(atB && !atA && left == 98, "with the grid: the same answers, one room read for each (B listed first at 9700, only A at 9300)");

		RoomGrid stackGrid;

		stackGrid.Build(stack);
		left = 100;
		Check(LandingOwnedByAnother(stack, 0, 5000, -2000, 5000, true, &stackGrid, &left) && left == 98,
		      "stacked, with the grid: A's bottom is B's, two rooms read (A, then B, just below the bottom)");
		left = 0;
		Check(!LandingOwnedByAnother(half, 1, 9700, 10000, 5000, false, &grid, &left) && left == 0, "with the bound spent: no room read, the point is the module's own");
	}

	printf("THE OWNER OF A POINT (the measure by area on 2bee7795: two rooms' maps disagree over one spot)\n");
	{
		// The air over a yard (A, x and z 0 to 10000, y -10000 to -2000, first in the level's order) and the yard (B, the same x and z, y -2000 to
		// 10000). Each map reads its cells at its own middles and from its own sky, so two can disagree over one spot. Here A's map meets a roof at
		// -6000 over the column x 5000 to 6000 and nothing elsewhere (its bottom, -2000), and B's map meets only B's floor, 10000. Judged each by its
		// own map, A kept the roof and B the floor under it: both rained there, and B's drops fell through the roof
		Box air = box, yard = box;

		air.yMin = -10000;
		air.yMax = -2000;
		yard.yMin = -2000;

		AvPxRoofMap airMap = Roofs(-6000), yardMap = Roofs(10000);

		airMap.lands.assign(100, kAvPxRoofLandsBottom);
		yardMap.lands.assign(100, kAvPxRoofLandsInside);

		for (int j = 0; j < 10; j++)
		{
			for (int i = 0; i < 10; i++)
			{
				if (i == 5)
				{
					airMap.lands[(size_t)j * 10 + (size_t)i] = kAvPxRoofLandsInside;   // the roof, met
				}
				else
				{
					airMap.stop[(size_t)j * 10 + (size_t)i] = -2000;   // nothing met: A's bottom
				}
			}
		}

		std::vector<Box> const rooms = { air, yard };
		std::vector<AvPxRoofMap const *> const maps = { &airMap, &yardMap };
		RoomGrid grid;
		Others o;

		grid.Build(rooms);
		o.boxes = &rooms;
		o.maps = &maps;
		o.grid = &grid;

		long long landing = 0;
		int owner = PointOwner(o, 5500, 5500, &landing);

		Check(owner == 0 && landing == -6000, "over the roof: the highest face any raining room's map meets there (A's roof, -6000) is A's");
		owner = PointOwner(o, 2500, 5500, &landing);
		Check(owner == 1 && landing == 10000, "beside it: A's map meets nothing (its bottom), so B's floor, 10000, is B's");
		Check(CellLeft(rooms, maps, 1, 55) && !CellLeft(rooms, maps, 1, 54) && CellLeft(rooms, maps, 0, 54) && !CellLeft(rooms, maps, 0, 55),
		      "B's cell under the roof is A's, B's beside it its own; A's beside it (nothing met) is B's, A's over the roof its own");

		// The other way round: B's map meets the roof (above B's box) and A's, read at its own middles, meets nothing there. The roof is still A's
		// (inside A's box), and its rain lands on the roof
		AvPxRoofMap airBlind = airMap, yardRoof = Roofs(-6000);

		yardRoof.lands.assign(100, kAvPxRoofLandsInside);

		for (int j = 0; j < 10; j++)
		{
			airBlind.stop[(size_t)j * 10 + 5] = -2000;
			airBlind.lands[(size_t)j * 10 + 5] = kAvPxRoofLandsBottom;
			yardRoof.lands[(size_t)j * 10 + 5] = kAvPxRoofLandsAbove;
		}

		std::vector<AvPxRoofMap const *> const swapped = { &airBlind, &yardRoof };

		o.maps = &swapped;
		owner = PointOwner(o, 5500, 5500, &landing);
		Check(owner == 0 && landing == -6000, "B's map meets the roof and A's doesn't: the roof is still A's (in A's box), and its rain lands on it");

		// STACKED WITH A GAP (StrandedWeather's #58 over #59): A, y -10000 to -6000, meets nothing; B's box begins 4 m lower, at -2000. A's bottom
		// is no landing, and the floor under it is B's
		Box high = air;

		high.yMax = -6000;

		AvPxRoofMap highMap = airBlind;

		highMap.stop.assign(100, -6000);

		std::vector<Box> const gap = { high, yard };
		std::vector<AvPxRoofMap const *> const gapMaps = { &highMap, &yardMap };
		RoomGrid gapGrid;
		Others g;

		gapGrid.Build(gap);
		g.boxes = &gap;
		g.maps = &gapMaps;
		g.grid = &gapGrid;
		owner = PointOwner(g, 2500, 5500, &landing);
		Check(owner == 1 && landing == 10000, "a gap between two stacked boxes: the upper one's bottom is no landing, the floor under it is the lower one's");

		// THE BOUND (Tao 3): each room the grid lists over the point is one read; with none left, the owner is not known (-2) and the caller keeps it
		long long left = 0;

		o.maps = &maps;
		o.readsLeft = &left;
		Check(PointOwner(o, 5500, 5500, &landing) == -2 && left == 0, "with the bound spent: not known (-2), no room read");
	}

	printf("THE LEVEL'S SEED (the owner, 2026-11-30: rain he \"could Sync with a seed ... across multiplayer\")\n");
	{
		SeedStream s;   // splitmix64's published reference: from 0, these two first

		unsigned long long const first = s.Next(), second = s.Next();

		Check(first == 0xE220A8397B1DCDAFULL && second == 0x6E789E6AA1B965F4ULL, "splitmix64 from 0: e220a8397b1dcdaf, then 6e789e6aa1b965f4 (its reference)");

		SeedStream t;

		Check(t.Int() == (int)(0xE220A8397B1DCDAFULL >> 33), "Int: the top 31 bits, 0 to 2^31 - 1, as FastRandom's");
		Check(RainFnv64(0xCBF29CE484222325ULL, "a", 1) == 0xAF63DC4C8601EC8CULL && RainFnv64(0xCBF29CE484222325ULL, "", 0) == 0xCBF29CE484222325ULL,
		      "FNV-1a 64: \"a\" is af63dc4c8601ec8c, nothing is its offset basis (its reference)");

		int const level[8] = { 5, -17351, -13670, -52053, 17351, 212, -17351, 100000 };   // grd7 at 1000: index, box, intensity
		int changed[8] = { 5, -17351, -13670, -52053, 17351, 212, -17351, 99999 };

		unsigned long long const a = RainFnv64(0xCBF29CE484222325ULL, level, sizeof level), b = RainFnv64(0xCBF29CE484222325ULL, level, sizeof level);
		unsigned long long const c = RainFnv64(0xCBF29CE484222325ULL, changed, sizeof changed);

		Check(a == b && a != c && a != 0xCBF29CE484222325ULL, "the same rain data: the same hash; one intensity changed by one: another");
	}

	printf("WIND PER ROOM (the owner, 2026-11-30: \"Wind is same as rain, apply to all option but have a module setup\", \"30º max\")\n");
	{
		double dx = -9.0, dz = -9.0;
		auto near = [](double a, double b) { return a - b < 0.0001 && b - a < 0.0001; };

		Drift(90, -1, 0.3, &dx, &dz);
		Check(near(dx, 0.3) && near(dz, 0.0), "versions 1 and 2 (no wind): stock's drift exactly, toward +x");
		Drift(90, 30, 0.2685, &dx, &dz);
		Check(near(dx, 0.57735) && near(dz, 0.0), "toward 90 (+x) leaning 30, a mean drop: tan 30, 0.5774 in x");
		Drift(135, 30, 0.2685, &dx, &dz);
		Check(near(dx, 0.40825) && near(dz, -0.40825), "toward 135 (+x and -z) leaning 30: 0.4082 and -0.4082");
		Drift(0, 20, 0.2685, &dx, &dz);
		Check(near(dx, 0.0) && near(dz, 0.36397), "toward 0 (+z) leaning 20: tan 20, 0.3640 in z");
		Drift(0, 30, 0.35, &dx, &dz);
		Check(near(dz, 0.57735), "a steep drop of stock's spread (0.35 against the mean 0.2685: 39 degrees) is held at 30");
		Drift(45, 0, 0.3, &dx, &dz);
		Check(near(dx, 0.0) && near(dz, 0.0), "lean 0: straight down");
	}

	printf("%d checks, %d failed\n", checks, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
