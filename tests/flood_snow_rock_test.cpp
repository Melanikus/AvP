// The test for avpx/game/weather-water/flood_snow_view.h: THE ROCK'S SEAM. A rock's face is a floor of the cut and the ground (module -1) in the slope form of its
// facing; the snow runs over a plateau's rim onto it, so a stretch of a floor's edge that lies along another laid floor's edge is a seam, never a rim. Checked:
// the slope form keeps a face a degree off upright to the millimetre at every corner; a stretch on another floor's edge (the rock's top edge on the plateau's rim,
// the rock's faces on each other, a T-join) is a seam; a stretch with another height, across by more than 2 mm, or only half along an edge is none; and the rims of
// a plateau with a rock at its side are made on the three free edges and not on the shared one. Written 2026-12-23 for the AvP port. tests/build.ps1 compiles this,
// and the program gives back a non-zero result if any check failed. It runs none of the game.

#include <math.h>
#include <stdio.h>

#include <string>
#include <vector>

#include "flood_snow_view.h"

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

// A four-cornered floor of the corners given, facing up in the slope form: slopeX and slopeZ are the change of y over a metre (mm); module -1 for a rock
static FloodSnowFloorView Quad(int const x[4], int const y[4], int const z[4], int slopeX, int slopeZ, int module)
{
	FloodSnowFloorView f = {};
	f.module = module;
	f.corners = 4;

	for (int i = 0; i < 4; i++)
	{
		f.x[i] = x[i];
		f.y[i] = y[i];
		f.z[i] = z[i];
	}

	f.faceX = slopeX;
	f.faceY = -1000;
	f.faceZ = slopeZ;
	return f;
}

// The cells a test uses: 6 x 6 of 1 m, with every floor laid in every cell (the cut's way), and none in the map's own lists (a rock is never in them)
struct Cells
{
	FloodSnow::SnowCellFloors inCell;
	FloodSnowModuleView m = {};
};

static Cells MakeCells(int floorCount)
{
	Cells c;
	c.m.cellsX = 6;
	c.m.cellsZ = 6;
	c.m.originX = -1000;
	c.m.originZ = -1000;
	c.m.cellSize = 1000;
	size_t const cells = 36;
	c.inCell.start.assign(cells + 1, 0);
	c.inCell.laidStart.assign(cells + 1, 0);

	for (size_t i = 0; i < cells; i++)
	{
		c.inCell.laidStart[i] = (int)c.inCell.laid.size();

		for (int f = 0; f < floorCount; f++)
		{
			c.inCell.laid.push_back(f);
		}
	}

	c.inCell.laidStart[cells] = (int)c.inCell.laid.size();
	c.inCell.cellsX = 6;
	c.inCell.cellsZ = 6;
	c.inCell.originX = -1000;
	c.inCell.originZ = -1000;
	c.inCell.floorCount = floorCount;
	c.inCell.made = true;
	return c;
}

int main()
{
	// the plateau: 0..2000 in x and z, flat at y 0; the rock's face beside it from x 2000 down to y 5000 at x 2085 (a degree off upright: 5000 over 85 is 58.8 a mm)
	int const px[4] = { 0, 2000, 2000, 0 }, py[4] = { 0, 0, 0, 0 }, pz[4] = { 0, 0, 2000, 2000 };
	int const rx[4] = { 2000, 2085, 2085, 2000 }, ry[4] = { 0, 5000, 5000, 0 }, rz[4] = { 0, 0, 2000, 2000 };
	int const slope = 58824;   // 5000 / 85 * 1000
	FloodSnowFloorView plateau = Quad(px, py, pz, 0, 0, 0), rock = Quad(rx, ry, rz, slope, 0, -1);

	printf("the rock's plane in its slope form\n");
	Check(FloodSnow::FloorFacesUp(rock), "a rock face a degree off upright is a floor that faces up (faceY -1000)");
	Check(FloodSnow::FloorIsRock(rock) && !FloodSnow::FloorIsRock(plateau), "module -1 is a rock, a map floor is not");

	bool corners = true;

	for (int i = 0; i < 4; i++)
	{
		corners = corners && fabsf(FloodSnow::FloorPlaneY(rock, (float)rx[i], (float)rz[i]) - (float)ry[i]) <= 1.0f;
	}

	Check(corners, "the plane passes every corner of the face to the millimetre");
	Check(fabsf(FloodSnow::FloorHold(rock)) < 0.0001f && FloodSnow::FloorHold(plateau) > 0.9999f, "the rock holds no lifted snow (hold 0), the flat plateau holds it all");

	// two floors: the plateau (0) and the rock (1)
	std::vector<FloodSnowFloorView> floors = { plateau, rock };
	Cells cells = MakeCells(2);
	auto const seam = [&](std::vector<FloodSnowFloorView> const &list, Cells const &c, int self, float ax, float ay, float az, float bx, float by, float bz)
	{
		return FloodSnow::StretchIsSeam(c.m, list.data(), (int)list.size(), c.inCell, self, ax, ay, az, bx, by, bz);
	};

	printf("a stretch along another floor's edge\n");
	Check(seam(floors, cells, 0, 2000, 0, 500, 2000, 0, 1000), "the plateau's edge along the rock's top edge is a seam");
	Check(seam(floors, cells, 1, 2000, 0, 300, 2000, 0, 700), "the rock's top edge along the plateau's edge is a seam, whichever floor is asked");
	Check(!seam(floors, cells, 0, 0, 0, 500, 0, 0, 1000), "the plateau's far edge, with no floor along it, is none");
	Check(seam(floors, cells, 0, 2000, 0, 1900, 2000, 0, 2000), "a stretch to the very end of the edge is a seam");
	Check(!seam(floors, cells, 0, 2000, 0, 1500, 2000, 0, 2400), "a stretch that runs past the end of the other edge is none");
	Check(!seam(floors, cells, 0, 2000, 6, 500, 2000, 6, 1000), "the same edge 6 mm lower is a step, not a seam");
	Check(seam(floors, cells, 0, 2000, 4, 500, 2000, 4, 1000), "the same edge 4 mm lower is the same edge (within 5 mm)");
	Check(seam(floors, cells, 0, 2001.5f, 0, 500, 2001.5f, 0, 1000), "an edge 1.5 mm across is the same edge (within 2 mm)");
	Check(!seam(floors, cells, 0, 2004, 0, 500, 2004, 0, 1000), "an edge 4 mm across is none");
	Check(!seam(floors, cells, 0, 1990, 0, 500, 1990, 0, 1000), "a stretch inside the plateau, 10 mm in from the rock's edge, is none");
	// a place no float can make a cell of (no number, or past an int's range): no seam, and the cell is never cast from it (that cast is undefined in C++)
	float const noNumber = sqrtf(-1.0f), pastInts = 1.0e30f;
	Check(!seam(floors, cells, 0, noNumber, 0, 500, 2000, 0, 1000) && !seam(floors, cells, 0, 2000, 0, noNumber, 2000, 0, 1000), "a stretch with an end that is no number is none");
	Check(!seam(floors, cells, 0, pastInts, 0, 500, 2000, 0, 1000) && !seam(floors, cells, 0, 2000, 0, -pastInts, 2000, 0, 1000), "a stretch with an end past what a cell number can hold is none");

	// a floor is no seam to itself: the plateau alone has none
	std::vector<FloodSnowFloorView> alone = { plateau };
	Cells cellsAlone = MakeCells(1);
	Check(!seam(alone, cellsAlone, 0, 2000, 0, 500, 2000, 0, 1000), "a floor alone has no seam along its own edge");

	// a T-join: the rock's top edge is two faces (a short one 0..1000 in z and a longer one) and the plateau's edge runs along both; a stretch over the join is a seam
	int const ax[4] = { 2000, 2085, 2085, 2000 }, ay[4] = { 0, 5000, 5000, 0 }, az[4] = { 0, 0, 1000, 1000 };
	int const bx[4] = { 2000, 2085, 2085, 2000 }, by[4] = { 0, 5000, 5000, 0 }, bz[4] = { 1000, 1000, 2000, 2000 };
	std::vector<FloodSnowFloorView> split = { plateau, Quad(ax, ay, az, slope, 0, -1), Quad(bx, by, bz, slope, 0, -1) };
	Cells cellsSplit = MakeCells(3);
	Check(seam(split, cellsSplit, 0, 2000, 0, 700, 2000, 0, 1300), "the plateau's edge over the join of two rock faces is a seam");
	Check(seam(split, cellsSplit, 1, 2017, 1000, 1000, 2051, 3000, 1000), "the side edge two rock faces share is a seam");
	Check(!seam(split, cellsSplit, 1, 2085, 5000, 200, 2085, 5000, 800), "a rock face's foot edge, with no floor along it, is none");

	printf("the rims of a plateau with a rock at its side\n");
	FloodSnow::SnowRims rims;
	FloodSnow::BuildSnowRims(cells.m, floors.data(), 2, cells.inCell, &rims);
	int onShared = 0, onFree = 0, rockRims = 0;

	for (FloodSnow::SnowRimSeg const &g : rims.segs)
	{
		if (g.floor == 0)
		{
			(g.ax > 1990.0f && g.bx > 1990.0f ? onShared : onFree)++;
		}
		else
		{
			rockRims++;
		}
	}

	Check(onShared == 0, "no rim along the plateau's edge the rock shares");
	Check(onFree > 0, "the plateau's three free edges keep their rim");
	Check(rockRims > 0, "the rock's own free edges (its foot, its sides) keep theirs, as nothing lies beside them");

	printf("the cells' floors: a cell under cover lays its floors for the water\n");
	{
		// a floor 4 m long over four cells in a row; only the first cell is open to the sky on it, so the first two have a ground (the cell's own, or an open
		// neighbour's) and the last two have none
		int const fx[4] = { 0, 4000, 4000, 0 }, fy[4] = { 0, 0, 0, 0 }, fz[4] = { 0, 0, 1000, 1000 };
		FloodSnowFloorView const floor = Quad(fx, fy, fz, 0, 0, 0);
		uint8_t const open[4] = { 1, 0, 0, 0 };
		int const floorOf[4] = { 0, -1, -1, -1 };
		uint8_t const places[4] = { 1, 1, 1, 0 };
		FloodSnowModuleView view = {};

		view.cellsX = 4;
		view.cellsZ = 1;
		view.cellSize = 1000;
		view.open = open;
		view.floor = floorOf;

		FloodSnow::SnowCellFloors snows, waters;

		FloodSnow::MakeSnowCellFloors(view, &floor, 1, &snows, true);
		FloodSnow::MakeSnowCellFloors(view, &floor, 1, &waters, true, places);

		auto laidIn = [](FloodSnow::SnowCellFloors const &c, int cell) { return c.laidStart[(size_t)cell + 1u] - c.laidStart[(size_t)cell]; };

		Check(laidIn(snows, 0) == 1 && laidIn(snows, 1) == 1 && laidIn(snows, 2) == 0 && laidIn(snows, 3) == 0,
		      "for the snow a cell more than one in from the sky lays nothing: the floor is laid in the open cell and the one beside it");
		Check(laidIn(waters, 0) == 1 && laidIn(waters, 1) == 1 && laidIn(waters, 2) == 1 && laidIn(waters, 3) == 0,
		      "with the water's places a cell that has a place lays the floor too, however far in from the sky; a cell with no place still lays none");
		Check(snows.list == waters.list && snows.start == waters.start, "and the cells' same-ground lists are the same either way");
	}

	printf("the highest ground under a point\n");
	{
		// three floors over one cell: a roof at -3000, a deck at 0 and a yard at 2500 (y grows down), each a 2 m square over the map's first cells
		int const sx[4] = { 0, 2000, 2000, 0 }, sz[4] = { 0, 0, 2000, 2000 };
		int const roofY[4] = { -3000, -3000, -3000, -3000 }, deckY[4] = { 0, 0, 0, 0 }, yardY[4] = { 2500, 2500, 2500, 2500 };
		FloodSnowFloorView const three[3] = { Quad(sx, roofY, sz, 0, 0, 0), Quad(sx, deckY, sz, 0, 0, 0), Quad(sx, yardY, sz, 0, 0, 0) };
		Cells const c = MakeCells(3);
		float y = 0.0f;

		Check(FloodSnow::HighestGroundUnder(c.m, three, 3, c.inCell, 500.0f, 500.0f, -10000.0f, &y) && y == -3000.0f, "from far over all three: the roof");
		Check(FloodSnow::HighestGroundUnder(c.m, three, 3, c.inCell, 500.0f, 500.0f, -3000.0f, &y) && y == 0.0f, "under the roof's own height: the deck (a floor at the height asked is not under it)");
		Check(FloodSnow::HighestGroundUnder(c.m, three, 3, c.inCell, 500.0f, 500.0f, 5.0f, &y) && y == 2500.0f, "under the deck: the yard");
		Check(!FloodSnow::HighestGroundUnder(c.m, three, 3, c.inCell, 500.0f, 500.0f, 2500.0f, &y), "under the yard: none");

		int which = -7, roof = -7, untouched = -7;

		Check(FloodSnow::HighestGroundUnder(c.m, three, 3, c.inCell, 500.0f, 500.0f, -3000.0f, &y, &which) && FloodSnow::HighestGroundUnder(c.m, three, 3, c.inCell, 500.0f, 500.0f, -10000.0f, &y, &roof) &&
		      which >= 0 && which < 3 && roof >= 0 && roof < 3 && which != roof && FloodSnow::FloorPlaneY(three[which], 500.0f, 500.0f) == 0.0f && FloodSnow::FloorPlaneY(three[roof], 500.0f, 500.0f) == -3000.0f &&
		      !FloodSnow::HighestGroundUnder(c.m, three, 3, c.inCell, 500.0f, 500.0f, 2500.0f, &y, &untouched) && untouched == -7,
		      "and it says WHICH floor that ground is (the deck's own number, the roof's own); with none found the number is left as it was");
		Check(!FloodSnow::HighestGroundUnder(c.m, three, 3, c.inCell, 2500.0f, 500.0f, -10000.0f, &y), "beside the three floors, in a cell they are laid in: none (the place is over no floor)");
		Check(!FloodSnow::HighestGroundUnder(c.m, three, 3, c.inCell, 1.0e30f, 500.0f, -10000.0f, &y) && !FloodSnow::HighestGroundUnder(c.m, three, 3, c.inCell, sqrtf(-1.0f), 500.0f, 0.0f, &y) &&
		      !FloodSnow::HighestGroundUnder(c.m, three, 3, c.inCell, 500.0f, 500.0f, sqrtf(-1.0f), &y), "a place off the map, a place that is no number and a height that is no number: none");
	}

	printf("%d checks, %d failed\n", checksRun, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
