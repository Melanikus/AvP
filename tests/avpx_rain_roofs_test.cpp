// avpx_rain_roofs_test: AvPx's rule for where its rain falls inside a ticked module (3dc/avp/avpx_rain_roofs.h AvPxRoofs_Make), on made-up worlds whose answer is
// worked out by hand. Written 2026-11-29 by Melanikus (Drake) for the AvP port (Bishop: the roof map as proper code for AvPx beta.3, red first).
//
// Every world is one module's box, 4 x 4 m and 5 m tall (x 0..4000, y -5000..0, z 0..4000; y grows downwards, so -5000 is its top), cut into 1 m cells, and a few
// polygons in the world's numbers as the alien ways list them. A cell's place in the map is z * 4 + x.

#include <math.h>
#include <stdio.h>
#include <string.h>

#include <algorithm>
#include <string>
#include <vector>

#include "alien_ways_map.h"
#include "avpx_rain_roofs.h"

static int checksMade = 0, checksFailed = 0;

static void Check(bool good, std::string const &what)
{
	printf("  %s  %s\n", good ? "ok" : "FAILED", what.c_str());
	checksMade++;

	if (!good)
	{
		checksFailed++;
	}
}

float const kFacesUp = 1.0f, kFacesDown = -1.0f, kStandsUp = 0.0f;
int const kBox[6] = { 0, -5000, 0, 4000, 0, 4000 };

// A flat four-cornered polygon from (x0, z0) to (x1, z1) at height y, facing up (a floor, a roof's top) or down (a ceiling, a roof's underside)
static AlienWaysPolygon Flat(int x0, int z0, int x1, int z1, int y, float up)
{
	AlienWaysPolygon p;

	memset(&p, 0, sizeof(p));
	p.corners = 4;
	p.x[0] = x0; p.z[0] = z0;
	p.x[1] = x1; p.z[1] = z0;
	p.x[2] = x1; p.z[2] = z1;
	p.x[3] = x0; p.z[3] = z1;
	p.y[0] = p.y[1] = p.y[2] = p.y[3] = y;
	p.up = up;
	return p;
}

// A wall standing at x, from z0 to z1, from height top down to bottom
static AlienWaysPolygon Wall(int x, int z0, int z1, int top, int bottom)
{
	AlienWaysPolygon p;

	memset(&p, 0, sizeof(p));
	p.corners = 4;
	p.x[0] = x; p.y[0] = top;    p.z[0] = z0;
	p.x[1] = x; p.y[1] = bottom; p.z[1] = z0;
	p.x[2] = x; p.y[2] = bottom; p.z[2] = z1;
	p.x[3] = x; p.y[3] = top;    p.z[3] = z1;
	p.up = kStandsUp;
	return p;
}

static bool IsOpen(AvPxRoofMap const &map, int cell)
{
	return std::find(map.open.begin(), map.open.end(), cell) != map.open.end();
}

// Whether every cell of the 4 x 4 map whose x is below xSplit is (open, stop) = (leftOpen, leftStop), and every other one (rightOpen, rightStop)
static bool Halves(AvPxRoofMap const &map, int xSplit, bool leftOpen, int leftStop, bool rightOpen, int rightStop)
{
	if (map.cellsX != 4 || map.cellsZ != 4 || map.stop.size() != 16)
	{
		return false;
	}

	for (int k = 0; k < 16; k++)
	{
		bool const left = k % 4 < xSplit;

		if (IsOpen(map, k) != (left ? leftOpen : rightOpen) || map.stop[(size_t)k] != (left ? leftStop : rightStop))
		{
			return false;
		}
	}

	return true;
}

static AvPxRoofMap Made(std::vector<AlienWaysPolygon> const &polygons, int const box[6] = kBox, int cell = kAvPxRoofCell)
{
	AvPxRoofMap map;

	AvPxRoofs_Make(polygons, box, cell, &map);
	return map;
}

static void OpenGround()
{
	AvPxRoofMap const map = Made({ Flat(-1000, -1000, 5000, 5000, -100, kFacesUp) });

	Check(map.cell == 1000 && map.cellsX == 4 && map.cellsZ == 4, "a 4 x 4 m module is 4 x 4 cells of 1 m");
	Check(map.open.size() == 16 && Halves(map, 4, true, -100, true, -100), "OPEN: ground under the whole module: every cell open, its drops dying on the ground (y -100)");
}

static void NothingMet()
{
	AvPxRoofMap const map = Made({});

	Check(map.open.size() == 16 && Halves(map, 4, true, 0, true, 0), "nothing under the module: every cell open, its drops falling to the module's bottom (y 0)");
}

static void Covered()
{
	AvPxRoofMap const map = Made({ Flat(-1000, -1000, 5000, 5000, -100, kFacesUp), Flat(0, 0, 2000, 4000, -3000, kFacesDown) });

	Check(map.open.size() == 8 && Halves(map, 2, false, -3000, true, -100),
		"COVERED: a ceiling over the half x 0..2000 at y -3000: those 8 cells covered (none born there; a drop drifting in dies at -3000), the other 8 open to the ground");
}

static void RoofTop()
{
	AvPxRoofMap const map = Made({ Flat(-1000, -1000, 5000, 5000, -100, kFacesUp), Flat(0, 0, 2000, 4000, -3000, kFacesUp) });

	Check(map.open.size() == 16 && Halves(map, 2, true, -3000, true, -100),
		"A ROOF'S TOP: a floor-facing roof over the half x 0..2000 at y -3000: rain lands on it (stop -3000), and none falls under it; the other half lands on the ground");
}

static void UnderOneMetre()
{
	AvPxRoofMap const shortFall = Made({ Flat(-1000, -1000, 5000, 5000, -4500, kFacesUp) });

	Check(shortFall.open.empty() && Halves(shortFall, 4, false, -4500, false, -4500), "UNDER 1 M: ground 0.5 m below the module's top: no cell open (no drop would be seen falling)");

	AvPxRoofMap const oneMetre = Made({ Flat(-1000, -1000, 5000, 5000, -4000, kFacesUp) });

	Check(oneMetre.open.size() == 16 && Halves(oneMetre, 4, true, -4000, true, -4000), "exactly 1 m to fall (kAvPxRoofLeastFall): every cell open");
}

static void WallStopsNothing()
{
	AvPxRoofMap const map = Made({ Flat(-1000, -1000, 5000, 5000, -100, kFacesUp), Wall(1500, -1000, 5000, -5000, 0) });

	Check(map.open.size() == 16 && Halves(map, 4, true, -100, true, -100), "a wall standing through the module stops no falling drop");

	// a steep slope the alien ways call a wall (facing up by 0.3, under their floor's 0.458): from y -5000 at x 0 down to y 0 at x 1500. Seen from above it has
	// a height at every cell it spans, so only its kind keeps it from stopping a drop
	AlienWaysPolygon slope;

	memset(&slope, 0, sizeof(slope));
	slope.corners = 4;
	slope.x[0] = 0;    slope.y[0] = -5000; slope.z[0] = -1000;
	slope.x[1] = 1500; slope.y[1] = 0;     slope.z[1] = -1000;
	slope.x[2] = 1500; slope.y[2] = 0;     slope.z[2] = 5000;
	slope.x[3] = 0;    slope.y[3] = -5000; slope.z[3] = 5000;
	slope.up = 0.3f;

	AvPxRoofMap const sloped = Made({ Flat(-1000, -1000, 5000, 5000, -100, kFacesUp), slope });

	Check(sloped.open.size() == 16 && Halves(sloped, 4, true, -100, true, -100), "a steep slope of the walls' kind stops no falling drop either");
}

static void EmptyModule()
{
	int const flatBox[6] = { 0, -5000, 0, 0, 0, 4000 };
	int const noHeight[6] = { 0, 0, 0, 4000, 0, 4000 };
	int const upsideDown[6] = { 0, 0, 0, 4000, -5000, 4000 };
	std::vector<AlienWaysPolygon> const ground = { Flat(-1000, -1000, 5000, 5000, -100, kFacesUp) };

	Check(Made(ground, flatBox).cellsX == 0 && Made(ground, flatBox).stop.empty() && Made(ground, flatBox).open.empty(), "AN EMPTY MODULE: no width: no map (the box rule's own refusal)");
	Check(Made(ground, noHeight).cellsX == 0 && Made(ground, upsideDown).cellsX == 0, "no height, or a top below its bottom: no map");
	Check(Made(ground, kBox, 0).cellsX == 0 && Made(ground, kBox, -1000).cellsX == 0, "a cell of no size or less: no map");
}

static void OutsideAndAbove()
{
	AvPxRoofMap const map = Made({ Flat(-1000, -1000, 5000, 5000, -100, kFacesUp), Flat(10000, 10000, 12000, 12000, -3000, kFacesDown),
		Flat(0, 0, 4000, 4000, -6000, kFacesDown) });

	Check(map.open.size() == 16 && Halves(map, 4, true, -100, true, -100), "a ceiling outside the module's x, z, and one 1 m above its top, change nothing");
}

static void CellCap()
{
	int const huge[6] = { 0, -5000, 0, 1 << 24, 0, 1 << 24 };
	AvPxRoofMap const map = Made({}, huge);
	long long const cells = (long long)map.cellsX * map.cellsZ;
	bool twoPower = map.cell >= kAvPxRoofCell && map.cell % kAvPxRoofCell == 0;

	for (int c = map.cell / kAvPxRoofCell; twoPower && c > 1; c /= 2)
	{
		twoPower = c % 2 == 0;
	}

	Check(cells > 0 && cells <= kAvPxRoofMostCells && twoPower && (long long)map.cellsX * map.cell >= (1 << 24) && (long long)map.cellsZ * map.cell >= (1 << 24),
		"THE CELL CAP: a module 16.8 km across has at most kAvPxRoofMostCells cells, each 1 m times a power of two, still covering it all (" + std::to_string(cells) + " cells of " +
		std::to_string(map.cell) + ")");
}

static void Deterministic()
{
	std::vector<AlienWaysPolygon> const world = { Flat(-1000, -1000, 5000, 5000, -100, kFacesUp), Flat(0, 0, 2000, 4000, -3000, kFacesDown), Flat(2000, 0, 3000, 4000, -2000, kFacesUp) };
	AvPxRoofMap const a = Made(world), b = Made(world);

	Check(a.stop == b.stop && a.open == b.open && a.cell == b.cell, "the same world gives the same map, every time");
}

// RED on 4965842c: a ceiling and a floor in the same plane (a slab's two faces), the ceiling listed first. A drop from above meets the floor-facing top, so the cell
// is open and the drop lands there, whichever face the list gives first
static void TieGoesToTheTop()
{
	AvPxRoofMap const ceilingFirst = Made({ Flat(-1000, -1000, 5000, 5000, -100, kFacesUp), Flat(0, 0, 4000, 4000, -3000, kFacesDown), Flat(0, 0, 4000, 4000, -3000, kFacesUp) });
	AvPxRoofMap const floorFirst = Made({ Flat(-1000, -1000, 5000, 5000, -100, kFacesUp), Flat(0, 0, 4000, 4000, -3000, kFacesUp), Flat(0, 0, 4000, 4000, -3000, kFacesDown) });

	Check(ceilingFirst.open.size() == 16 && Halves(ceilingFirst, 4, true, -3000, true, -3000),
		"A SLAB'S TWO FACES at one height, the ceiling listed first: the drop lands on its top (open, stop -3000), not taken as covered");
	Check(floorFirst.stop == ceilingFirst.stop && floorFirst.open == ceilingFirst.open, "the same slab with its floor listed first: the same map (the list's order changes nothing)");
}

// RED on 4965842c: HOSTILE NUMBERS (Tao 3). AvPx's readers hold every place within +-2^24 (kFarthest); a box past that is refused here too, so nothing past it is
// ever cut into cells
static void BoxPastTheWorld()
{
	int const past[6] = { 0, -5000, 0, (1 << 24) + 1, 0, 4000 };
	int const below[6] = { -(1 << 24) - 1, -5000, 0, 4000, 0, 4000 };
	int const deep[6] = { 0, -5000, 0, 4000, (1 << 24) + 1, 4000 };

	Check(Made({}, past).cellsX == 0 && Made({}, below).cellsX == 0 && Made({}, deep).cellsX == 0, "a box past +-2^24 (AvPx's own bound on a place): no map");
}

// HOSTILE NUMBERS (Tao 3): a polygon of fewer than 3 or more than 8 corners is passed over, its corners never read past the 8 its record holds
static void CornersOutOfRange()
{
	AlienWaysPolygon nine = Flat(0, 0, 4000, 4000, -3000, kFacesDown), two = Flat(0, 0, 4000, 4000, -3000, kFacesDown);

	nine.corners = 9;
	two.corners = 2;

	AvPxRoofMap const map = Made({ Flat(-1000, -1000, 5000, 5000, -100, kFacesUp), nine, two });

	Check(map.open.size() == 16 && Halves(map, 4, true, -100, true, -100), "a ceiling of 9 corners, and one of 2, are passed over: the ground's map, as if they weren't there");
}

// EVERY MODULE'S CAP (AvPxRoofs_MakeAll): the maps are made in order while their cells together fit; the one that would pass gets none (the box rule), and a later
// one that fits still gets its map
static void AllModulesCap()
{
	std::vector<AlienWaysPolygon> const ground = { Flat(-1000, -1000, 9000, 9000, -100, kFacesUp) };
	std::vector<std::vector<int> > const boxes = { { 0, -5000, 0, 4000, 0, 4000 }, { 0, -5000, 0, 8000, 0, 8000 }, { 0, -5000, 0, 2000, 0, 2000 }, { 0, -5000, 0, 0, 0, 4000 } };
	std::vector<AvPxRoofMap> maps;
	std::vector<bool> kept;

	AvPxRoofs_MakeAll(ground, boxes, kAvPxRoofCell, 24, &maps, &kept);

	Check(maps.size() == 4 && kept.size() == 4, "a map for every box, in their order");
	Check(kept.size() == 4 && kept[0] && !kept[1] && kept[2] && !kept[3],
		"a cap of 24 cells: the first (16) made, the second (64) left out to the box rule, the third (4: 20 in all) still made, the fourth (no width) none");
	Check(maps.size() == 4 && maps[0].cellsX == 4 && maps[1].cellsX == 0 && maps[2].cellsX == 2 && maps[3].cellsX == 0, "a module left out has no map: it rains in its whole box");
	Check(maps.size() == 4 && maps[0].stop == Made(ground).stop && maps[0].open == Made(ground).open, "a module made by MakeAll has the map AvPxRoofs_Make gives it");
}

// THE LOG'S MEASURE (AvPxRoofs_Count), the proof's made proper: "raised" is measured from the module's own floor, the box's bottom, so a roof over every open
// cell reads as raised (on 4965842c's log, base's roof read as "the ground", none raised)
static void Counts()
{
	AvPxRoofMap const roof = Made({ Flat(-1000, -1000, 5000, 5000, -100, kFacesUp), Flat(0, 0, 4000, 4000, -3000, kFacesUp) });
	AvPxRoofCounts const onRoof = AvPxRoofs_Count(roof, kBox);

	Check(onRoof.cells == 16 && onRoof.open == 16 && onRoof.shut == 0 && onRoof.raised == 16,
		"a roof's top over the whole module, 3 m above its floor: 16 cells, 16 open, all 16 raised (base on his StrandedRain)");

	AvPxRoofMap const mixed = Made({ Flat(-1000, -1000, 5000, 5000, -100, kFacesUp), Flat(0, 0, 2000, 4000, -3000, kFacesDown), Flat(2000, 0, 3000, 4000, -2000, kFacesUp) });
	AvPxRoofCounts const half = AvPxRoofs_Count(mixed, kBox);

	Check(half.cells == 16 && half.open == 8 && half.shut == 8 && half.raised == 4,
		"a ceiling over x 0..2000 and a ledge over x 2000..3000: 8 shut, 8 open, of them 4 raised (the ledge) and 4 on the floor 0.1 m above the bottom");

	AvPxRoofCounts const none = AvPxRoofs_Count(AvPxRoofMap(), kBox);

	Check(none.cells == 0 && none.open == 0 && none.shut == 0 && none.raised == 0, "no map: nothing counted");
}

int main()
{
	OpenGround();
	NothingMet();
	Covered();
	RoofTop();
	UnderOneMetre();
	WallStopsNothing();
	EmptyModule();
	OutsideAndAbove();
	CellCap();
	Deterministic();
	TieGoesToTheTop();
	BoxPastTheWorld();
	CornersOutOfRange();
	AllModulesCap();
	Counts();

	printf("%d checks, %d failed\n", checksMade, checksFailed);
	return checksFailed ? 1 : 0;
}
