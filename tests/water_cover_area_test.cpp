// The test for avpx/game/weather-water/water_cover_area.h: WATER UNDER COVER, the cut's pieces shared out between the water's two ground meshes. What must hold: every
// part of a covered piece goes to exactly one sheet, by the cell it lies in (sheet 1 where the cell has a second ground on that floor, sheet 0 elsewhere), so the two
// areas together are the floor with nothing twice; the open pieces go to sheet 0 as they are; with no second ground anywhere the whole floor is sheet 0's (no hole is
// left under a beam); a cell whose second ground is on another floor's height gives its part to sheet 0; every edge of sheet 1's parts lies along ONE of the stretches
// handed to both areas (the ground's builder leaves an edge out of the outline only then); and a cut without its covered pieces, or a map that is none, is refused.
// Written 2026-12-23 for the AvP port. tests/build.ps1 compiles this, and the program gives back a non-zero result if any check failed. It runs none of the game.

#include <math.h>
#include <stdio.h>

#include <string>
#include <vector>

#include "water_cover_area.h"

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

// A flat floor facing up: a rectangle from (x0, z0) to (x1, z1) at height y (mm, y down)
static FloodSnowFloorView Floor(int x0, int z0, int x1, int z1, int y)
{
	FloodSnowFloorView f = {};

	f.module = 0;
	f.corners = 4;
	f.x[0] = x0; f.z[0] = z0;
	f.x[1] = x1; f.z[1] = z0;
	f.x[2] = x1; f.z[2] = z1;
	f.x[3] = x0; f.z[3] = z1;

	for (int k = 0; k < 4; k++)
	{
		f.y[k] = y;
	}

	f.faceX = 0;
	f.faceY = -1000;
	f.faceZ = 0;
	return f;
}

// A flat thing lying over the floors: a rectangle at height y, as the cut takes an occluder
static SnowArea::Occluder Over(float x0, float z0, float x1, float z1, float y)
{
	SnowArea::Occluder o;
	float const corners[4][2] = { { x0, z0 }, { x1, z0 }, { x1, z1 }, { x0, z1 } };
	int const order[2][3] = { { 0, 1, 2 }, { 0, 2, 3 } };

	o.nx = 0.0;
	o.ny = 1.0;
	o.nz = 0.0;
	o.d = (double)y;
	o.area = (x1 - x0) * (z1 - z0);
	o.up = 1.0f;
	o.low[0] = x0;
	o.low[1] = z0;
	o.high[0] = x1;
	o.high[1] = z1;

	for (int t = 0; t < 2; t++)
	{
		float tri[6];

		for (int k = 0; k < 3; k++)
		{
			tri[2 * k] = corners[order[t][k]][0];
			tri[2 * k + 1] = corners[order[t][k]][1];
		}

		if (SnowArea::Turn(tri[0], tri[1], tri[2], tri[3], tri[4], tri[5]) < 0.0f)
		{
			float const sx = tri[2], sz = tri[3];

			tri[2] = tri[4];
			tri[3] = tri[5];
			tri[4] = sx;
			tri[5] = sz;
		}

		o.tris.insert(o.tris.end(), tri, tri + 6);
	}

	return o;
}

static double AreaOfAll(std::vector<FloodSnow::SnowPoly> const &pieces)
{
	double all = 0.0;

	for (FloodSnow::SnowPoly const &p : pieces)
	{
		all += (double)fabsf(SnowArea::AreaOf(p));
	}

	return all;
}

static bool Near(double a, double b, double within)
{
	return fabs(a - b) <= within;
}

static float FromLine(float x, float z, FloodSnow::SnowWallFoot const &w)
{
	float const dx = w.bx - w.ax, dz = w.bz - w.az;
	float const length = sqrtf(dx * dx + dz * dz);
	float const t = length > 0.0f ? ((x - w.ax) * dx + (z - w.az) * dz) / (length * length) : 0.0f;
	float const held = t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t);
	float const px = w.ax + dx * held - x, pz = w.az + dz * held - z;

	return sqrtf(px * px + pz * pz);
}

// Every edge of every piece lies along one of the stretches: both its ends within 2 mm of that one (the ground builder's own rule for an edge it leaves out of the outline)
static bool EveryEdgeAlongOne(std::vector<FloodSnow::SnowPoly> const &pieces, std::vector<FloodSnow::SnowWallFoot> const &walls, size_t firstLine)
{
	for (FloodSnow::SnowPoly const &p : pieces)
	{
		for (int k = 0; k < p.n; k++)
		{
			int const j = (k + 1) % p.n;
			bool along = false;

			for (size_t w = firstLine; w < walls.size() && !along; w++)
			{
				along = FromLine(p.x[k], p.z[k], walls[w]) <= 2.0f && FromLine(p.x[j], p.z[j], walls[w]) <= 2.0f;
			}

			if (!along)
			{
				return false;
			}
		}
	}

	return true;
}

int main()
{
	double const whole = 4000.0 * 4000.0;      // a floor 4 m by 4 m, on a map of 4 by 4 cells of a metre from (0, 0)
	double const slivers = 4.0 * 50.0 * 16.0;  // what the cuts may drop: pieces under the least area (50 mm2 each)
	std::vector<FloodSnowFloorView> const floors = { Floor(0, 0, 4000, 4000, 0) };

	printf("a deck whose edges fall on the cells' sides\n");
	{
		// the deck covers x 1000 to 3000: the cells 1 and 2 across, whose middles are under it, and those have a second ground at the floor's own height
		std::vector<SnowArea::Occluder> const over = { Over(1000.0f, -500.0f, 3000.0f, 4500.0f, -3000.0f) };
		SnowArea::Area cut;
		std::vector<uint8_t> under(16, 0);
		std::vector<int32_t> underY(16, 0);

		for (int cz = 0; cz < 4; cz++)
		{
			under[(size_t)(cz * 4 + 1)] = 1;
			under[(size_t)(cz * 4 + 2)] = 1;
		}

		SnowArea::Build(floors.data(), 1, over, &cut, nullptr, nullptr, true);
		WaterCover::Split split;
		bool const made = WaterCover::SplitByCells(floors.data(), 1, cut, 4, 4, 0.0f, 0.0f, 1000.0f, under.data(), underY.data(), &split);
		Check(made && split.sheet0.start.size() == 2 && split.sheet1.start.size() == 2 && split.sheet1.cut.size() == 1 && split.sheet1.cut[0] == 1 && split.sheet0.cut == cut.cut,
			"made: both areas fit the cut's floors, sheet 0 cut as the cut says, sheet 1 with every floor marked cut");
		Check(Near(AreaOfAll(split.sheet1.pieces), 2000.0 * 4000.0, slivers) && Near(AreaOfAll(split.sheet0.pieces), whole - 2000.0 * 4000.0, slivers) && split.parts0 == 0 && split.parts1 > 0,
			"sheet 1 has the ground under the deck (2 m by 4 m), sheet 0 the open ground, and no covered part went to sheet 0");
		Check(split.lines > 0 && split.sheet0.walls.size() == (size_t)split.lines && split.sheet1.walls.size() == (size_t)split.lines,
			"the stretches where the two meet are handed to both areas");
		Check(!cut.edges.empty() && split.sheet0.edges.empty() && split.sheet1.edges.empty(), "neither area is given the cut's cover edges: for water a cover's line is no rim");
		Check(split.firstLine == cut.walls.size() && split.sheet0.walls.size() - split.firstLine == (size_t)split.lines, "and it says where the stretches start among each area's feet: after the cut's own");
		Check(EveryEdgeAlongOne(split.sheet1.pieces, split.sheet1.walls, 0), "every edge of sheet 1's parts lies along ONE stretch, both ends within 2 mm");

		bool tall = true, inCell = true;

		for (FloodSnow::SnowWallFoot const &w : split.sheet1.walls)
		{
			tall = tall && w.height >= 1.0e8f && w.floor == 0;
			inCell = inCell && sqrtf((w.bx - w.ax) * (w.bx - w.ax) + (w.bz - w.az) * (w.bz - w.az)) <= 1415.0f;
		}

		Check(tall && inCell, "each stretch is taller than any wall, names its floor, and is no longer than a cell from corner to corner");

		// THE STRETCHES ARE MADE ONE: a cell wholly under the deck is tiled by several parts (the deck is two triangles), so a side of its square is several parts'
		// edges end to end. The other mesh's edge along that side is one edge, and must find ONE stretch that holds both its ends
		bool sidesWhole = true;

		for (int cz = 0; cz < 4; cz++)
		{
			for (int cx = 1; cx <= 2; cx++)
			{
				float const x0 = (float)cx * 1000.0f, z0 = (float)cz * 1000.0f, x1 = x0 + 1000.0f, z1 = z0 + 1000.0f;
				float const sides[4][4] = { { x0, z0, x1, z0 }, { x1, z0, x1, z1 }, { x1, z1, x0, z1 }, { x0, z1, x0, z0 } };

				for (int s = 0; s < 4; s++)
				{
					bool along = false;

					for (FloodSnow::SnowWallFoot const &w : split.sheet1.walls)
					{
						along = along || (FromLine(sides[s][0], sides[s][1], w) <= 2.0f && FromLine(sides[s][2], sides[s][3], w) <= 2.0f);
					}

					sidesWhole = sidesWhole && along;
				}
			}
		}

		Check(sidesWhole, "each whole side of each cell under the deck lies along ONE stretch: edges end to end on one line were made one");
	}

	printf("a deck whose edges fall inside cells\n");
	{
		// the deck covers x 1600 to 3400: only the cells 2 across have their middle (2500) under it; the strips 1600 to 2000 and 3000 to 3400 lie in cells whose middle is outside
		std::vector<SnowArea::Occluder> const over = { Over(1600.0f, -500.0f, 3400.0f, 4500.0f, -3000.0f) };
		SnowArea::Area cut;
		std::vector<uint8_t> under(16, 0);
		std::vector<int32_t> underY(16, 0);

		for (int cz = 0; cz < 4; cz++)
		{
			under[(size_t)(cz * 4 + 2)] = 1;
		}

		SnowArea::Build(floors.data(), 1, over, &cut, nullptr, nullptr, true);
		WaterCover::Split split;
		bool const made = WaterCover::SplitByCells(floors.data(), 1, cut, 4, 4, 0.0f, 0.0f, 1000.0f, under.data(), underY.data(), &split);
		double const open = whole - 1800.0 * 4000.0;
		Check(made && Near(AreaOfAll(split.sheet1.pieces), 1000.0 * 4000.0, slivers), "sheet 1 has the one column of cells under the deck's middle (1 m by 4 m)");
		Check(Near(AreaOfAll(split.sheet0.pieces), open + 2.0 * 400.0 * 4000.0, slivers) && split.parts0 > 0, "sheet 0 has the open ground AND the two strips under the deck's edges: no bare strip is left");
		Check(Near(AreaOfAll(split.sheet0.pieces) + AreaOfAll(split.sheet1.pieces), whole, slivers), "the two together are the floor, nothing twice");
		Check(EveryEdgeAlongOne(split.sheet1.pieces, split.sheet1.walls, 0), "every edge of sheet 1's parts lies along one stretch");

		bool cellsOnly = true;

		for (FloodSnow::SnowPoly const &p : split.sheet1.pieces)
		{
			for (int k = 0; k < p.n; k++)
			{
				cellsOnly = cellsOnly && p.x[k] >= 1999.0f && p.x[k] <= 3001.0f && p.n <= SnowArea::kMostCorners;
			}
		}

		Check(cellsOnly, "sheet 1's parts lie in their cells and have no more corners than a piece may");
	}

	printf("no second ground anywhere: a beam over open water\n");
	{
		std::vector<SnowArea::Occluder> const over = { Over(-500.0f, 1800.0f, 4500.0f, 2200.0f, -500.0f) };
		SnowArea::Area cut;
		std::vector<uint8_t> const under(16, 0);
		std::vector<int32_t> const underY(16, 0);

		SnowArea::Build(floors.data(), 1, over, &cut, nullptr, nullptr, true);
		WaterCover::Split split;
		bool const made = WaterCover::SplitByCells(floors.data(), 1, cut, 4, 4, 0.0f, 0.0f, 1000.0f, under.data(), underY.data(), &split);
		Check(made && Near(AreaOfAll(split.sheet0.pieces), whole, slivers) && split.sheet1.pieces.empty() && split.lines == 0 && split.sheet0.walls.size() == cut.walls.size(),
			"the whole floor is sheet 0's, the strip under the beam with it: no hole, no part for sheet 1, no stretch listed");
	}

	printf("a second ground on another height\n");
	{
		// the cells under the deck have a second ground, but 3 m under this floor: this floor's covered part is not on it
		std::vector<SnowArea::Occluder> const over = { Over(1000.0f, -500.0f, 3000.0f, 4500.0f, -3000.0f) };
		SnowArea::Area cut;
		std::vector<uint8_t> const under(16, 1);
		std::vector<int32_t> const underY(16, 3000);

		SnowArea::Build(floors.data(), 1, over, &cut, nullptr, nullptr, true);
		WaterCover::Split split;
		bool const made = WaterCover::SplitByCells(floors.data(), 1, cut, 4, 4, 0.0f, 0.0f, 1000.0f, under.data(), underY.data(), &split);
		Check(made && split.sheet1.pieces.empty() && Near(AreaOfAll(split.sheet0.pieces), whole, slivers), "its covered part reads sheet 0: all of the floor is sheet 0's");
	}

	printf("what is refused (Tao 3)\n");
	{
		std::vector<SnowArea::Occluder> const over = { Over(1000.0f, -500.0f, 3000.0f, 4500.0f, -3000.0f) };
		SnowArea::Area withCovered, without;
		std::vector<uint8_t> const under(16, 0);
		std::vector<int32_t> const underY(16, 0);

		SnowArea::Build(floors.data(), 1, over, &withCovered, nullptr, nullptr, true);
		SnowArea::Build(floors.data(), 1, over, &without, nullptr);
		WaterCover::Split split;
		Check(!WaterCover::SplitByCells(floors.data(), 1, without, 4, 4, 0.0f, 0.0f, 1000.0f, under.data(), underY.data(), &split) && split.sheet0.pieces.empty() && split.sheet1.pieces.empty(),
			"a cut made without its covered pieces: refused, both areas empty");
		Check(!WaterCover::SplitByCells(floors.data(), 1, withCovered, 0, 4, 0.0f, 0.0f, 1000.0f, under.data(), underY.data(), &split), "a map with no cells across: refused");
		Check(!WaterCover::SplitByCells(floors.data(), 1, withCovered, 4, 4, 0.0f, 0.0f, 1.0f, under.data(), underY.data(), &split), "cells of a millimetre: refused");
		Check(!WaterCover::SplitByCells(floors.data(), 1, withCovered, 4, 4, 0.0f, 0.0f, 1000.0f, nullptr, underY.data(), &split), "no list of second grounds: refused");
		Check(!WaterCover::SplitByCells(floors.data(), 2, withCovered, 4, 4, 0.0f, 0.0f, 1000.0f, under.data(), underY.data(), &split), "a cut of another number of floors: refused");

		// a covered piece over more cells than one piece may lie in (a 10 m by 10 m roof over cells of 10 cm: 10,000 cells): nothing is shared out
		std::vector<FloodSnowFloorView> const wide = { Floor(0, 0, 10000, 10000, 0) };
		std::vector<SnowArea::Occluder> const roof = { Over(-500.0f, -500.0f, 10500.0f, 10500.0f, -3000.0f) };
		SnowArea::Area roofed;
		std::vector<uint8_t> const underMany(128u * 128u, 0);
		std::vector<int32_t> const underYMany(128u * 128u, 0);

		SnowArea::Build(wide.data(), 1, roof, &roofed, nullptr, nullptr, true);
		Check(!roofed.covered.empty() && !WaterCover::SplitByCells(wide.data(), 1, roofed, 128, 128, 0.0f, 0.0f, 100.0f, underMany.data(), underYMany.data(), &split) && split.sheet0.pieces.empty(),
			"a covered piece lying in more cells than the most: refused whole, both areas empty");
		Check(WaterCover::SplitByCells(wide.data(), 1, roofed, 16, 16, 0.0f, 0.0f, 1000.0f, underMany.data(), underYMany.data(), &split) && Near(AreaOfAll(split.sheet0.pieces), 1.0e8, 8000.0),
			"the same roof over cells of a metre: shared out, the whole floor to sheet 0");
	}

	printf("%d checks, %d failed\n", checksRun, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
