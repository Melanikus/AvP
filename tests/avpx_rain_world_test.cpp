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

	printf("%d checks, %d failed\n", checks, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
