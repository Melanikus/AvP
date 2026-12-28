// The test for avpx/game/weather-water/water_cover_area.h: WATER UNDER COVER, the cut's pieces shared out between the water's sheets (WaterCover::SplitBySheets),
// asked first on today's two grounds as the drawing asks it (sheet 0 the ground under the sky, sheet 1 the second ground: WaterCover::SheetsOfTwoGrounds), then on
// three sheets. What must hold on the two grounds: every
// part of a covered piece goes to at most one sheet, the one that holds its floor's water (sheet 1 where its cell's second ground is its floor; else sheet 0 where
// its cell's ground under the sky is; else the sheet on which its cell has NO ground and a cell beside it has its floor for one; else neither, counted), so the two
// areas never hold a place twice and no sheet is given a part whose cell has another ground on it (a roof's top, a sill); the open pieces go to sheet 0 as they are;
// with no second ground anywhere and the floor itself under the sky the whole floor is sheet 0's (no hole is left under a beam); every edge of sheet 1's parts lies
// along ONE of the stretches handed to both areas (the ground's builder leaves an edge out of the outline only then); and a cut without its covered pieces, or a map
// that is none, is refused.
// Written 2026-12-23 for the AvP port. tests/build.ps1 compiles this, and the program gives back a non-zero result if any check failed. It runs none of the game.

#include <math.h>
#include <stdio.h>

#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "water_cover_area.h"

static int checksRun = 0, checksFailed = 0;

// One of the game's source files as text, found from this file's own place, with Windows line ends made plain. A file that can't be read is empty, and the checks on it fail
static std::string ReadSourceFile(char const *name)
{
	std::string const path = __FILE__;
	std::string::size_type const tests = path.rfind("tests");
	std::string plain;

	if (tests != std::string::npos)
	{
		std::ifstream file((path.substr(0, tests) + name).c_str(), std::ios::binary);
		std::stringstream all;
		all << file.rdbuf();

		for (char const letter : all.str())
		{
			if (letter != '\r')
			{
				plain += letter;
			}
		}
	}

	return plain;
}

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

static bool SamePieces(std::vector<FloodSnow::SnowPoly> const &a, std::vector<FloodSnow::SnowPoly> const &b)
{
	if (a.size() != b.size())
	{
		return false;
	}

	for (size_t p = 0; p < a.size(); p++)
	{
		if (a[p].n != b[p].n)
		{
			return false;
		}

		for (int k = 0; k < a[p].n; k++)
		{
			if (a[p].x[k] != b[p].x[k] || a[p].z[k] != b[p].z[k])
			{
				return false;
			}
		}
	}

	return true;
}

static bool SameFeet(FloodSnow::SnowWallFoot const *a, FloodSnow::SnowWallFoot const *b, size_t count)
{
	for (size_t w = 0; w < count; w++)
	{
		if (a[w].ax != b[w].ax || a[w].az != b[w].az || a[w].bx != b[w].bx || a[w].bz != b[w].bz || a[w].floor != b[w].floor || a[w].height != b[w].height)
		{
			return false;
		}
	}

	return true;
}

static bool SameArea(FloodSnow::SnowCutArea const &a, FloodSnow::SnowCutArea const &b, size_t wallsCount)
{
	return a.start == b.start && a.cut == b.cut && SamePieces(a.pieces, b.pieces) && a.walls.size() >= wallsCount && b.walls.size() == wallsCount && SameFeet(a.walls.data(), b.walls.data(), wallsCount);
}

// TODAY'S TWO GROUNDS, SHARED OUT AS THE DRAWING ASKS IT: the map's own lists made into two sheets (WaterCover::SheetsOfTwoGrounds; one sheet with no list of second
// grounds) and shared out by the many-sheet split, with sheet 1's lines handed to both areas after the cut's own feet, as the drawing hands them (avpx_rain_roofs_level.cpp
// AvPxSnowCut_Make). The scenes below were written for the two-sheet split this replaced (SplitByCells, taken out 2026-12-24 once the drawing asked the many-sheet split
// instead): every call of it was asked of both, and the two gave the same areas, counts, stretches and floors of cells, piece for piece. What each call gave is
// WRITTEN DOWN below (kWritten, a line a call, in the order of the calls), so the many-sheet split stays held to it: whether it made the split, the pieces of each sheet,
// the parts given to each and to neither, the stretches, and each sheet's area to 16 mm2.
struct TwoSheetSplit
{
	FloodSnow::SnowCutArea sheet0, sheet1;   // each with the cut's own feet, then sheet 1's lines
	long long parts0 = 0, parts1 = 0, partsNone = 0, partsOver = 0, floorsLeftOut = 0, narrowOpen = 0, wideOpenCut = 0, openParts1 = 0, wideOpenWhole = 0, uncutFloorsCut = 0;
	long long lines = 0;                     // sheet 1's stretches
	size_t firstLine = 0;                    // where they start in each area's feet: after the cut's own
	std::vector<int32_t> floor1;             // per cell: the floor sheet 1's ground lies on, or -1 (empty with one sheet)
};

struct Written
{
	bool made;
	size_t pieces0, pieces1;
	long long parts0, parts1, partsNone, lines;
	double area0, area1;   // mm2
};

static Written const kWritten[] = {
	{ true, 4, 14, 0, 14, 0, 39, 8000000, 8000000 },
	{ true, 19, 10, 17, 10, 0, 21, 12000000, 4000000 },
	{ true, 18, 0, 14, 0, 0, 0, 16000000, 0 },
	{ true, 18, 0, 14, 0, 0, 0, 16000000, 0 },
	{ true, 4, 0, 0, 0, 14, 0, 8000000, 0 },
	{ true, 4, 14, 0, 14, 0, 39, 8000000, 8000000 },
	{ true, 4, 0, 0, 0, 14, 0, 8000000, 0 },
	{ true, 4, 14, 0, 14, 0, 39, 8000000, 8000000 },
	{ true, 4, 0, 0, 0, 14, 0, 8000000, 0 },
	{ true, 4, 7, 0, 7, 7, 20, 8000000, 4000000 },
	{ true, 18, 0, 14, 0, 0, 0, 16000000, 0 },
	{ true, 4, 0, 0, 0, 14, 0, 8000000, 0 },
	{ true, 4, 14, 0, 14, 0, 39, 8000000, 8000000 },
	{ true, 11, 7, 7, 7, 0, 19, 12000000, 4000000 },
	{ true, 4, 7, 0, 7, 7, 19, 8000000, 4000000 },
	{ true, 4, 14, 0, 14, 0, 39, 8000000, 8000000 },
	{ true, 4, 14, 0, 14, 0, 39, 8000000, 8000000 },
	{ true, 0, 43, 0, 43, 0, 87, 0, 15999999 },
	{ true, 0, 0, 0, 0, 43, 0, 0, 0 },
	{ true, 0, 0, 0, 0, 0, 0, 0, 0 },
	{ true, 19, 0, 17, 0, 10, 0, 12000000, 0 },
	{ true, 2, 21, 0, 16, 0, 43, 8000000, 8000000 },
	{ true, 2, 0, 0, 0, 16, 0, 9600000, 0 },
	{ true, 2, 0, 0, 0, 16, 0, 9600000, 0 },
	{ true, 1, 23, 0, 19, 0, 58, 8000000, 8000000 },
	{ true, 0, 0, 0, 0, 19, 0, 0, 0 },
	{ false, 0, 0, 0, 0, 0, 0, 0, 0 },
	{ false, 0, 0, 0, 0, 0, 0, 0, 0 },
	{ false, 0, 0, 0, 0, 0, 0, 0, 0 },
	{ true, 18, 0, 14, 0, 0, 0, 16000000, 0 },
	{ false, 0, 0, 0, 0, 0, 0, 0, 0 },
	{ false, 0, 0, 0, 0, 0, 0, 0, 0 },
	{ false, 0, 0, 0, 0, 0, 0, 0, 0 },
	{ false, 0, 0, 0, 0, 0, 0, 0, 0 },
	{ true, 120, 0, 120, 0, 0, 0, 100000000, 0 },
};

static bool TwoGrounds(FloodSnowFloorView const *floors, int floorCount, FloodSnow::SnowCutArea const &cut, int cellsX, int cellsZ, float originX, float originZ, float cell,
                       uint8_t const *under, int32_t const *underY, uint8_t const *open, int32_t const *floorOf, TwoSheetSplit *out, uint8_t const *leftOut = nullptr)
{
	static size_t calls = 0;
	size_t const call = calls++;
	WaterCover::TwoGroundSheets sheets;
	WaterCover::SheetsSplit two;

	*out = TwoSheetSplit();

	bool const made = WaterCover::SheetsOfTwoGrounds(floors, floorCount, cellsX, cellsZ, originX, originZ, cell, open, floorOf, under, underY, &sheets)
		&& WaterCover::SplitBySheets(floors, floorCount, cut, cellsX, cellsZ, originX, originZ, cell, sheets.sheets, sheets.has.data(), sheets.y.data(), sheets.sky.data(), 2u, &two, leftOut);
	bool twoSheetFacts = true;

	if (made)
	{
		bool const second = two.area.size() >= 2;
		std::vector<FloodSnow::SnowWallFoot> const noLines;
		std::vector<FloodSnow::SnowWallFoot> const &lines = second ? two.lines[1] : noLines;

		out->sheet0 = two.area[0];
		out->sheet1 = second ? two.area[1] : FloodSnow::SnowCutArea();
		out->firstLine = two.firstLine;
		out->sheet0.walls.insert(out->sheet0.walls.end(), lines.begin(), lines.end());
		out->sheet1.walls.insert(out->sheet1.walls.end(), lines.begin(), lines.end());
		out->lines = (long long)lines.size();
		out->parts0 = two.parts[0];
		out->parts1 = second ? two.parts[1] : 0;
		out->partsNone = two.partsNone;
		out->partsOver = second ? two.partsOver[1] : 0;
		out->floorsLeftOut = two.floorsLeftOut;
		out->narrowOpen = two.narrowOpen;
		out->wideOpenCut = two.wideOpenCut;
		out->openParts1 = second ? two.openParts[1] : 0;
		out->wideOpenWhole = two.wideOpenWhole;
		out->uncutFloorsCut = two.uncutFloorsCut;
		out->floor1 = second ? two.floorOf[1] : std::vector<int32_t>();
		// (what is true of two sheets laid this way: no lines asked of the first, nothing moved off it, no part of it standing over its ground, and sheet 1's area has the cut's feet alone)
		twoSheetFacts = two.lines[0].empty() && two.uncutFloorsMoved == 0 && two.openParts[0] == 0 && two.partsOver[0] == 0 && two.firstLine == cut.walls.size()
			&& (!second || two.area[1].walls.size() == cut.walls.size());
	}

	Written const got = { made, out->sheet0.pieces.size(), out->sheet1.pieces.size(), out->parts0, out->parts1, out->partsNone, out->lines, AreaOfAll(out->sheet0.pieces), AreaOfAll(out->sheet1.pieces) };
	std::string const name = "call " + std::to_string(call + 1) + " of the two grounds";

	bool const written = call < sizeof kWritten / sizeof kWritten[0];
	Written const w = written ? kWritten[call] : Written();
	bool const same = written && got.made == w.made && got.pieces0 == w.pieces0 && got.pieces1 == w.pieces1 && got.parts0 == w.parts0 && got.parts1 == w.parts1
		&& got.partsNone == w.partsNone && got.lines == w.lines && Near(got.area0, w.area0, 16.0) && Near(got.area1, w.area1, 16.0);

	if (!same)   // (what it gave, in the table's own words, for whoever looks into why)
	{
		printf("  gave  { %s, %zu, %zu, %lld, %lld, %lld, %lld, %.0f, %.0f },\n", got.made ? "true" : "false", got.pieces0, got.pieces1, got.parts0, got.parts1, got.partsNone, got.lines, got.area0, got.area1);
	}

	Check(same && twoSheetFacts, name + ": " + (got.made ? "made, " + std::to_string(got.pieces0) + " and " + std::to_string(got.pieces1) + " pieces, " + std::to_string(got.parts0) + " and "
		+ std::to_string(got.parts1) + " parts, " + std::to_string(got.partsNone) + " to neither, " + std::to_string(got.lines) + " stretches" : std::string("refused")) + (same ? ", as written down" : ", NOT AS WRITTEN DOWN")
		+ (twoSheetFacts ? "" : " (and two sheets' facts do not hold)"));
	return made;
}

int main()
{
	double const whole = 4000.0 * 4000.0;      // a floor 4 m by 4 m, on a map of 4 by 4 cells of a metre from (0, 0)
	double const slivers = 4.0 * 50.0 * 16.0;  // what the cuts may drop: pieces under the least area (50 mm2 each)
	std::vector<FloodSnowFloorView> const floors = { Floor(0, 0, 4000, 4000, 0) };
	std::vector<uint8_t> const sky(16, 1);        // every cell has a ground under the sky,
	std::vector<int32_t> const skyFloor(16, 0);   // and it is the floor itself (the covers in the first blocks are no floors: a beam, a deck of planks)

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
		TwoSheetSplit split;
		bool const made = TwoGrounds(floors.data(), 1, cut, 4, 4, 0.0f, 0.0f, 1000.0f, under.data(), underY.data(), sky.data(), skyFloor.data(), &split);
		Check(made && split.sheet0.start.size() == 2 && split.sheet1.start.size() == 2 && split.sheet1.cut.size() == 1 && split.sheet1.cut[0] == 1 && split.sheet0.cut == cut.cut,
			"made: both areas fit the cut's floors, sheet 0 cut as the cut says, sheet 1 with every floor marked cut");
		Check(Near(AreaOfAll(split.sheet1.pieces), 2000.0 * 4000.0, slivers) && Near(AreaOfAll(split.sheet0.pieces), whole - 2000.0 * 4000.0, slivers) && split.parts0 == 0 && split.parts1 > 0,
			"sheet 1 has the ground under the deck (2 m by 4 m), sheet 0 the open ground, and no covered part went to sheet 0");
		Check(split.lines > 0 && split.sheet0.walls.size() == (size_t)split.lines && split.sheet1.walls.size() == (size_t)split.lines,
			"the stretches where the two meet are handed to both areas");
		Check(!cut.edges.empty() && split.sheet0.edges.empty() && split.sheet1.edges.empty(), "neither area is given the cut's cover edges: for water a cover's line is no rim");
		Check(split.firstLine == cut.walls.size() && split.sheet0.walls.size() - split.firstLine == (size_t)split.lines, "and it says where the stretches start among each area's feet: after the cut's own");
		Check(EveryEdgeAlongOne(split.sheet1.pieces, split.sheet1.walls, 0), "every edge of sheet 1's parts lies along ONE stretch, both ends within 2 mm");

		bool floorsNamed = split.floor1.size() == 16;

		for (size_t c = 0; floorsNamed && c < 16; c++)
		{
			floorsNamed = split.floor1[c] == ((c % 4 == 1 || c % 4 == 2) ? 0 : -1);
		}

		Check(floorsNamed, "each cell under the deck names the floor its second ground lies on (floor 0), every other cell none: the second sheet's own floor of the cell");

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
		TwoSheetSplit split;
		bool const made = TwoGrounds(floors.data(), 1, cut, 4, 4, 0.0f, 0.0f, 1000.0f, under.data(), underY.data(), sky.data(), skyFloor.data(), &split);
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
		TwoSheetSplit split;
		bool const made = TwoGrounds(floors.data(), 1, cut, 4, 4, 0.0f, 0.0f, 1000.0f, under.data(), underY.data(), sky.data(), skyFloor.data(), &split);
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
		TwoSheetSplit split;
		bool const made = TwoGrounds(floors.data(), 1, cut, 4, 4, 0.0f, 0.0f, 1000.0f, under.data(), underY.data(), sky.data(), skyFloor.data(), &split);
		Check(made && split.sheet1.pieces.empty() && Near(AreaOfAll(split.sheet0.pieces), whole, slivers), "its covered part reads sheet 0: all of the floor is sheet 0's");
	}

	printf("a roof that is a floor itself: the cells under it have the ROOF for their ground under the sky\n");
	{
		// floor 0 is the room's floor, floor 1 the roof 3 m over it, x 1000 to 3000: the cells 1 and 2 across have their middle under it, so the sky's line lands on the roof there
		std::vector<FloodSnowFloorView> const two = { Floor(0, 0, 4000, 4000, 0), Floor(1000, 0, 3000, 4000, -3000) };
		std::vector<SnowArea::Occluder> const over = { Over(1000.0f, -500.0f, 3000.0f, 4500.0f, -3000.0f) };
		SnowArea::Area cut;
		std::vector<uint8_t> none(16, 0), underRoof(16, 0);
		std::vector<int32_t> const underY(16, 0);
		std::vector<int32_t> roofCells(16, 0);

		for (int cz = 0; cz < 4; cz++)
		{
			roofCells[(size_t)(cz * 4 + 1)] = 1;
			roofCells[(size_t)(cz * 4 + 2)] = 1;
			underRoof[(size_t)(cz * 4 + 1)] = 1;
			underRoof[(size_t)(cz * 4 + 2)] = 1;
		}

		SnowArea::Build(two.data(), 2, over, &cut, nullptr, nullptr, true);
		TwoSheetSplit split;
		bool made = TwoGrounds(two.data(), 2, cut, 4, 4, 0.0f, 0.0f, 1000.0f, none.data(), underY.data(), sky.data(), roofCells.data(), &split);
		auto roomFloors = [&split](FloodSnow::SnowCutArea const &area)
		{
			std::vector<FloodSnow::SnowPoly> own;

			if (area.start.size() == 3 && area.start[0] >= 0 && area.start[0] <= area.start[1] && (size_t)area.start[1] <= area.pieces.size())
			{
				own.assign(area.pieces.begin() + area.start[0], area.pieces.begin() + area.start[1]);
			}

			return own;
		};

		Check(made && split.sheet1.pieces.empty() && split.partsNone > 0 && split.parts0 == 0 && Near(AreaOfAll(roomFloors(split.sheet0)), whole - 2000.0 * 4000.0, slivers),
			"with no second ground there, the room's floor under the roof goes to NEITHER sheet (the cells' water under the sky is the roof's): sheet 0 keeps only its open ground");

		made = TwoGrounds(two.data(), 2, cut, 4, 4, 0.0f, 0.0f, 1000.0f, underRoof.data(), underY.data(), sky.data(), roofCells.data(), &split);
		Check(made && split.partsNone == 0 && split.parts0 == 0 && Near(AreaOfAll(roomFloors(split.sheet1)), 2000.0 * 4000.0, slivers) && Near(AreaOfAll(roomFloors(split.sheet0)), whole - 2000.0 * 4000.0, slivers),
			"with the room's floor as those cells' second ground it is sheet 1's, as before: the second ground is asked first");

		std::vector<int32_t> const sill(16, -1400);   // a second ground there, but a window's sill 1.4 m over the room's floor
		made = TwoGrounds(two.data(), 2, cut, 4, 4, 0.0f, 0.0f, 1000.0f, underRoof.data(), sill.data(), sky.data(), roofCells.data(), &split);
		Check(made && split.partsNone > 0 && split.parts0 == 0 && split.parts1 == 0 && roomFloors(split.sheet1).empty() && Near(AreaOfAll(roomFloors(split.sheet0)), whole - 2000.0 * 4000.0, slivers),
			"with a sill for those cells' second ground the room's floor there is neither's: it is not drawn at the level of the water on the sill");

		// A PART STANDING OVER ITS CELL'S SECOND GROUND: one column of those cells has the room's floor for its second ground, the column beside it a floor 2.1 m
		// UNDER the room's (a platform's corner in a cell whose middle is over the track bed)
		std::vector<int32_t> bedBeside(16, 0);

		for (int cz = 0; cz < 4; cz++)
		{
			bedBeside[(size_t)(cz * 4 + 2)] = 2100;
		}

		made = TwoGrounds(two.data(), 2, cut, 4, 4, 0.0f, 0.0f, 1000.0f, underRoof.data(), bedBeside.data(), sky.data(), roofCells.data(), &split);
		Check(made && split.partsNone == 0 && split.partsOver > 0 && Near(AreaOfAll(roomFloors(split.sheet1)), 2000.0 * 4000.0, slivers),
			"where a cell's second ground is another floor's 2.1 m UNDER this one and a cell beside holds this floor, the part is the second sheet's: no hole (" + std::to_string(split.partsOver) + " such parts)");

		std::vector<int32_t> const bedEverywhere(16, 2100);
		made = TwoGrounds(two.data(), 2, cut, 4, 4, 0.0f, 0.0f, 1000.0f, underRoof.data(), bedEverywhere.data(), sky.data(), roofCells.data(), &split);
		Check(made && split.partsOver == 0 && split.partsNone > 0 && roomFloors(split.sheet1).empty(), "with no cell beside it holding this floor it is still neither's: nothing would feed it");

		std::vector<int32_t> sillBeside(16, 0);

		for (int cz = 0; cz < 4; cz++)
		{
			sillBeside[(size_t)(cz * 4 + 2)] = -1400;
		}

		made = TwoGrounds(two.data(), 2, cut, 4, 4, 0.0f, 0.0f, 1000.0f, underRoof.data(), sillBeside.data(), sky.data(), roofCells.data(), &split);
		Check(made && split.partsOver == 0 && split.partsNone > 0 && Near(AreaOfAll(roomFloors(split.sheet1)), 1000.0 * 4000.0, slivers),
			"and a part UNDER its cell's second ground (a sill 1.4 m over it) is neither's as before, though a cell beside it holds its floor: it would rise to the sill's water");

		std::vector<uint8_t> closed(16, 1);
		std::vector<int32_t> wild(roofCells);

		for (int cz = 0; cz < 4; cz++)
		{
			closed[(size_t)(cz * 4 + 1)] = 0;
			closed[(size_t)(cz * 4 + 2)] = 0;
			wild[(size_t)(cz * 4 + 1)] = 2;     // one past the last floor
			wild[(size_t)(cz * 4 + 2)] = -1;    // none
		}

		made = TwoGrounds(two.data(), 2, cut, 4, 4, 0.0f, 0.0f, 1000.0f, none.data(), underY.data(), closed.data(), roofCells.data(), &split);
		Check(made && split.partsNone == 0 && split.parts0 > 0 && Near(AreaOfAll(roomFloors(split.sheet0)), whole, slivers),
			"cells with NO ground under the sky, beside cells whose ground is the floor, give their part to sheet 0 (the open sheet's water is carried into them)");
		made = TwoGrounds(two.data(), 2, cut, 4, 4, 0.0f, 0.0f, 1000.0f, none.data(), underY.data(), sky.data(), wild.data(), &split);
		Check(made && split.partsNone > 0 && split.parts0 == 0 && Near(AreaOfAll(roomFloors(split.sheet0)), whole - 2000.0 * 4000.0, slivers),
			"an open cell whose floor's number is no floor of the list has a ground nobody knows: no part is laid on it, and nothing is read past the list (Tao 3)");

		// THE STRIP ALONG A WALL: the cells 1 across have their middle inside the wall (nothing under the sky, no second ground); the cells 2 across are the room (the roof under
		// the sky, the room's floor for their second ground). The floor's strip lying in the cells 1 is the room's, so it is sheet 1's
		std::vector<uint8_t> wall(16, 1), room(16, 0);
		std::vector<int32_t> roomY(16, 0);

		for (int cz = 0; cz < 4; cz++)
		{
			wall[(size_t)(cz * 4 + 1)] = 0;
			room[(size_t)(cz * 4 + 2)] = 1;
		}

		made = TwoGrounds(two.data(), 2, cut, 4, 4, 0.0f, 0.0f, 1000.0f, room.data(), roomY.data(), wall.data(), roofCells.data(), &split);
		Check(made && split.floor1.size() == 16 && split.floor1[1] == -1 && split.floor1[2] == 0, "the wall's cell names no floor of its own (its strip takes its own floor's hold), the room's cell names the room's floor");
		Check(made && split.partsNone == 0 && split.parts0 == 0 && Near(AreaOfAll(roomFloors(split.sheet1)), 2000.0 * 4000.0, slivers) && EveryEdgeAlongOne(roomFloors(split.sheet1), split.sheet1.walls, split.firstLine),
			"a strip of the room's floor in cells with no ground of either kind, beside the room's cells, is sheet 1's with the room (asked before sheet 0), each edge along one stretch");

		for (int cz = 0; cz < 4; cz++)
		{
			room[(size_t)(cz * 4 + 1)] = 1;      // now those cells have a second ground of their own,
			roomY[(size_t)(cz * 4 + 1)] = -1400;  // a sill 1.4 m over the room's floor
		}

		made = TwoGrounds(two.data(), 2, cut, 4, 4, 0.0f, 0.0f, 1000.0f, room.data(), roomY.data(), wall.data(), roofCells.data(), &split);
		Check(made && split.partsNone == 0 && split.parts0 > 0 && Near(AreaOfAll(roomFloors(split.sheet1)), 1000.0 * 4000.0, slivers) && Near(AreaOfAll(roomFloors(split.sheet0)), whole - 1000.0 * 4000.0, slivers),
			"with a sill for those cells' second ground the strip is never sheet 1's; having no ground under the sky and the yard beside them, it is sheet 0's");

		for (int cz = 0; cz < 4; cz++)
		{
			wall[(size_t)(cz * 4 + 1)] = 1;      // and with the roof for their ground under the sky as well
		}

		made = TwoGrounds(two.data(), 2, cut, 4, 4, 0.0f, 0.0f, 1000.0f, room.data(), roomY.data(), wall.data(), roofCells.data(), &split);
		Check(made && split.partsNone > 0 && split.parts0 == 0 && Near(AreaOfAll(roomFloors(split.sheet1)), 1000.0 * 4000.0, slivers) && Near(AreaOfAll(roomFloors(split.sheet0)), whole - 2000.0 * 4000.0, slivers),
			"and it is neither's: both sheets have another ground in its cells (the roof's top, the sill), whatever lies beside");
	}

	printf("a floor left out whole: a ceiling's back\n");
	{
		// the room's floor and the roof over it, as above; the roof is named as a floor nothing of which is laid
		std::vector<FloodSnowFloorView> const two = { Floor(0, 0, 4000, 4000, 0), Floor(1000, 0, 3000, 4000, -3000) };
		std::vector<SnowArea::Occluder> const over = { Over(1000.0f, -500.0f, 3000.0f, 4500.0f, -3000.0f) };
		SnowArea::Area cut;
		std::vector<uint8_t> underRoof(16, 0);
		std::vector<int32_t> const underY(16, 0);
		std::vector<int32_t> roofCells(16, 0);
		std::vector<uint8_t> const roofOut = { 0, 1 }, noneOut = { 0, 0 };

		for (int cz = 0; cz < 4; cz++)
		{
			roofCells[(size_t)(cz * 4 + 1)] = 1;
			roofCells[(size_t)(cz * 4 + 2)] = 1;
			underRoof[(size_t)(cz * 4 + 1)] = 1;
			underRoof[(size_t)(cz * 4 + 2)] = 1;
		}

		SnowArea::Build(two.data(), 2, over, &cut, nullptr, nullptr, true);
		TwoSheetSplit kept, left;
		bool const madeKept = TwoGrounds(two.data(), 2, cut, 4, 4, 0.0f, 0.0f, 1000.0f, underRoof.data(), underY.data(), sky.data(), roofCells.data(), &kept, noneOut.data());
		bool const madeLeft = TwoGrounds(two.data(), 2, cut, 4, 4, 0.0f, 0.0f, 1000.0f, underRoof.data(), underY.data(), sky.data(), roofCells.data(), &left, roofOut.data());

		Check(madeKept && kept.floorsLeftOut == 0 && kept.sheet0.cut.size() == 2 && kept.sheet0.cut == cut.cut, "with no floor named, nothing is left out and sheet 0 is cut as the cut says");
		Check(madeLeft && left.floorsLeftOut == 1 && left.sheet0.cut.size() == 2 && left.sheet0.cut[1] == 1 && left.sheet0.start.size() == 3 && left.sheet0.start[1] == left.sheet0.start[2]
			&& left.sheet1.start[1] == left.sheet1.start[2], "the roof named: it is marked cut with no piece in either sheet, so the builder lays nothing of it (unmarked, an uncut floor is laid whole)");
		Check(madeLeft && madeKept && left.sheet0.start[1] - left.sheet0.start[0] == kept.sheet0.start[1] - kept.sheet0.start[0] && left.sheet1.start[1] - left.sheet1.start[0] == kept.sheet1.start[1] - kept.sheet1.start[0]
			&& left.parts1 == kept.parts1 && left.lines == kept.lines, "and the room's floor under it is shared out exactly as before: the second sheet's ground and the lines where the meshes meet are untouched");
	}

	printf("a crack between two covers: the strip under it is no ground under the sky\n");
	{
		// the room's floor under two roofs that stop 10 mm short of each other (x 2290 to 2300): the cut calls that strip open. Every cell's ground under the sky
		// is a roof (floors 1 and 2); the room's floor is every cell's second ground
		std::vector<FloodSnowFloorView> const three = { Floor(0, 0, 4000, 4000, 0), Floor(0, 0, 2290, 4000, -3000), Floor(2300, 0, 4000, 4000, -3000) };
		std::vector<SnowArea::Occluder> const over = { Over(-500.0f, -500.0f, 2290.0f, 4500.0f, -3000.0f), Over(2300.0f, -500.0f, 4500.0f, 4500.0f, -3000.0f) };
		SnowArea::Area cut;
		std::vector<uint8_t> const room(16, 1), noRoom(16, 0);
		std::vector<int32_t> const roomY(16, 0);
		std::vector<int32_t> roofs(16, 1);

		for (int cz = 0; cz < 4; cz++)
		{
			roofs[(size_t)(cz * 4 + 2)] = 2;
			roofs[(size_t)(cz * 4 + 3)] = 2;
		}

		SnowArea::Build(three.data(), 3, over, &cut, nullptr, nullptr, true);

		double openOfTheFloor = 0.0;

		for (int p = cut.start.size() == 4 ? cut.start[0] : 0; cut.start.size() == 4 && p < cut.start[1]; p++)
		{
			openOfTheFloor += (double)fabsf(SnowArea::AreaOf(cut.pieces[(size_t)p]));
		}

		Check(Near(openOfTheFloor, 10.0 * 4000.0, 400.0), "the cut calls the 10 mm strip under the crack an open piece of the room's floor (40,000 mm2)");

		auto ofTheFloor = [](FloodSnow::SnowCutArea const &area)
		{
			double all = 0.0;

			for (int p = area.start.size() == 4 ? area.start[0] : 0; area.start.size() == 4 && p < area.start[1] && (size_t)p < area.pieces.size(); p++)
			{
				all += (double)fabsf(SnowArea::AreaOf(area.pieces[(size_t)p]));
			}

			return all;
		};
		TwoSheetSplit split;
		bool made = TwoGrounds(three.data(), 3, cut, 4, 4, 0.0f, 0.0f, 1000.0f, room.data(), roomY.data(), sky.data(), roofs.data(), &split);

		Check(made && split.narrowOpen >= 1 && ofTheFloor(split.sheet0) <= 1.0 && Near(ofTheFloor(split.sheet1), whole, slivers) && split.partsNone == 0,
			"the strip goes to the second sheet with the floor round it: nothing of the room's floor is laid under the sky's sheet, whose ground there is the roofs' tops");

		made = TwoGrounds(three.data(), 3, cut, 4, 4, 0.0f, 0.0f, 1000.0f, noRoom.data(), roomY.data(), sky.data(), roofs.data(), &split);
		Check(made && ofTheFloor(split.sheet0) <= 1.0 && ofTheFloor(split.sheet1) <= 1.0 && split.partsNone > 0, "and with no second ground there it goes to neither, with the covered floor round it");
	}

	printf("a narrow piece that is under the sky stays the sky's\n");
	{
		// a kerb's top 600 mm wide beside nothing: every cell's ground under the sky is the floor itself (the first blocks' map)
		std::vector<FloodSnowFloorView> const kerb = { Floor(0, 0, 600, 4000, 0) };
		std::vector<SnowArea::Occluder> const nothingOver;
		SnowArea::Area cut;
		std::vector<uint8_t> const none(16, 0);
		std::vector<int32_t> const noneY(16, 0);

		SnowArea::Build(kerb.data(), 1, nothingOver, &cut, nullptr, nullptr, true);
		TwoSheetSplit split;
		bool const made = TwoGrounds(kerb.data(), 1, cut, 4, 4, 0.0f, 0.0f, 1000.0f, none.data(), noneY.data(), sky.data(), skyFloor.data(), &split);

		Check(made && split.sheet1.pieces.empty() && split.partsNone == 0 && (cut.pieces.empty() || Near(AreaOfAll(split.sheet0.pieces), 600.0 * 4000.0, slivers)),
			"a strip 600 mm wide whose cells' ground under the sky is itself is laid whole in sheet 0 (when the cut gives pieces for it at all)");
	}

	printf("a roof whose edges fall inside cells\n");
	{
		// the roof covers x 1600 to 3400: only the cells 2 across have their middle under it and the roof for their ground; the strips beside lie in cells whose ground is the room's floor
		std::vector<FloodSnowFloorView> const two = { Floor(0, 0, 4000, 4000, 0), Floor(1600, 0, 3400, 4000, -3000) };
		std::vector<SnowArea::Occluder> const over = { Over(1600.0f, -500.0f, 3400.0f, 4500.0f, -3000.0f) };
		SnowArea::Area cut;
		std::vector<uint8_t> const none(16, 0);
		std::vector<int32_t> const underY(16, 0);
		std::vector<int32_t> roofCells(16, 0);

		for (int cz = 0; cz < 4; cz++)
		{
			roofCells[(size_t)(cz * 4 + 2)] = 1;
		}

		SnowArea::Build(two.data(), 2, over, &cut, nullptr, nullptr, true);
		TwoSheetSplit split;
		bool const made = TwoGrounds(two.data(), 2, cut, 4, 4, 0.0f, 0.0f, 1000.0f, none.data(), underY.data(), sky.data(), roofCells.data(), &split);
		double room = 0.0;

		for (int p = split.sheet0.start.size() == 3 ? split.sheet0.start[0] : 0; split.sheet0.start.size() == 3 && p < split.sheet0.start[1] && (size_t)p < split.sheet0.pieces.size(); p++)
		{
			room += (double)fabsf(SnowArea::AreaOf(split.sheet0.pieces[(size_t)p]));
		}

		Check(made && split.parts0 > 0 && split.partsNone > 0 && Near(room, whole - 1000.0 * 4000.0, slivers),
			"the strips under the roof's edges stay sheet 0's (their cells' ground is the room's floor); only the column whose ground is the roof is left out");
	}

	printf("a roof's line inside the cells under it: the two meshes meet on the cells' sides\n");
	{
		// the roof covers x from 2400 on: the cells 2 and 3 across have their middle under it and a second ground (the same floor, under the roof). The OPEN ground
		// runs to x 2400: its strip 2000 to 2400 lies in cells whose second ground is on its floor
		std::vector<SnowArea::Occluder> const over = { Over(2400.0f, -500.0f, 4500.0f, 4500.0f, -3000.0f) };
		SnowArea::Area cut;
		std::vector<uint8_t> under(16, 0);
		std::vector<int32_t> underY(16, 0), roofOrFloor(16, 0);
		std::vector<uint8_t> skyHere(16, 1);

		for (int cz = 0; cz < 4; cz++)
		{
			under[(size_t)(cz * 4 + 2)] = 1;
			under[(size_t)(cz * 4 + 3)] = 1;
			roofOrFloor[(size_t)(cz * 4 + 2)] = -1;   // (those cells' ground under the sky is the roof, which is no floor of the list)
			roofOrFloor[(size_t)(cz * 4 + 3)] = -1;
		}

		SnowArea::Build(floors.data(), 1, over, &cut, nullptr, nullptr, true);
		TwoSheetSplit split;
		bool const made = TwoGrounds(floors.data(), 1, cut, 4, 4, 0.0f, 0.0f, 1000.0f, under.data(), underY.data(), skyHere.data(), roofOrFloor.data(), &split);
		Check(made && split.wideOpenCut >= 1 && split.openParts1 >= 4 && split.wideOpenWhole == 0, "the open ground is cut along the sides of the cells whose second ground is on its floor");
		Check(Near(AreaOfAll(split.sheet1.pieces), 2000.0 * 4000.0, slivers), "sheet 1 has both columns of cells under the roof WHOLE: the open strip between the roof's line and the cells' side is its own");
		Check(Near(AreaOfAll(split.sheet0.pieces), 2000.0 * 4000.0, slivers), "sheet 0 has the two columns of the yard, and ends on the cells' side");

		bool onTheSide = true;

		for (FloodSnow::SnowPoly const &p : split.sheet0.pieces)
		{
			for (int k = 0; k < p.n; k++)
			{
				onTheSide = onTheSide && p.x[k] <= 2000.5f && p.n <= SnowArea::kMostCorners;
			}
		}

		for (FloodSnow::SnowPoly const &p : split.sheet1.pieces)
		{
			for (int k = 0; k < p.n; k++)
			{
				onTheSide = onTheSide && p.x[k] >= 1999.5f && p.n <= SnowArea::kMostCorners;
			}
		}

		Check(onTheSide, "no part of either mesh crosses x 2000: the line where they meet is the cells' side, not the roof's shadow line at 2400");
		Check(EveryEdgeAlongOne(split.sheet1.pieces, split.sheet1.walls, 0) && split.lines > 0, "and every edge of sheet 1's parts, the new ones too, lies along one stretch handed to both");

		// the second ground 3 m under the open ground (a cellar under the roof, not this floor): the open ground is asked nothing and stays whole
		std::vector<int32_t> cellar(16, 3000);
		TwoSheetSplit apart;
		bool const madeApart = TwoGrounds(floors.data(), 1, cut, 4, 4, 0.0f, 0.0f, 1000.0f, under.data(), cellar.data(), skyHere.data(), roofOrFloor.data(), &apart);
		Check(madeApart && apart.wideOpenCut == 0 && apart.openParts1 == 0 && Near(AreaOfAll(apart.sheet0.pieces), 2400.0 * 4000.0, slivers),
			"where the cells' second ground is another floor (3 m lower) the open ground stays the sky's to the roof's line, as it was");

		// no second ground at all: every open piece as it is, piece for piece
		std::vector<uint8_t> const noUnder(16, 0);
		TwoSheetSplit plain;
		bool const madePlain = TwoGrounds(floors.data(), 1, cut, 4, 4, 0.0f, 0.0f, 1000.0f, noUnder.data(), underY.data(), skyHere.data(), roofOrFloor.data(), &plain);
		Check(madePlain && plain.wideOpenCut == 0 && plain.sheet0.pieces.size() >= cut.pieces.size() && Near(AreaOfAll(plain.sheet0.pieces) - AreaOfAll(cut.pieces), 0.0, 2400.0 * 4000.0),
			"with no second ground anywhere no open piece is cut");
	}

	printf("a yard's floor that ends at the roof's edge, another floor going on under the roof: no cover lies over the yard's floor at all\n");
	{
		// the yard: x 0 to 2400 (nothing over it); the room: x 2400 to 4000 under a roof; the cells 2 and 3 across have their middle under the roof and the room's
		// floor for a second ground (the same height as the yard's). The yard's strip 2000 to 2400 lies in cells whose second ground is on its floor
		std::vector<FloodSnowFloorView> const two = { Floor(0, 0, 2400, 4000, 0), Floor(2400, 0, 4000, 4000, 0) };
		std::vector<SnowArea::Occluder> const over = { Over(2400.0f, -500.0f, 4500.0f, 4500.0f, -3000.0f) };
		SnowArea::Area cut;
		std::vector<uint8_t> under(16, 0);
		std::vector<int32_t> underY(16, 0), skyOf(16, 0);
		std::vector<uint8_t> skyHere(16, 1);

		for (int cz = 0; cz < 4; cz++)
		{
			under[(size_t)(cz * 4 + 2)] = 1;
			under[(size_t)(cz * 4 + 3)] = 1;
			skyOf[(size_t)(cz * 4 + 2)] = -1;   // (their ground under the sky is the roof, no floor of the list)
			skyOf[(size_t)(cz * 4 + 3)] = -1;
		}

		SnowArea::Build(two.data(), 2, over, &cut, nullptr, nullptr, true);
		Check(cut.cut.size() == 2 && cut.cut[0] == 0 && cut.start[0] == cut.start[1], "the cut holds no piece for the yard's floor: nothing lies over it (the control)");

		TwoSheetSplit split;
		bool const made = TwoGrounds(two.data(), 2, cut, 4, 4, 0.0f, 0.0f, 1000.0f, under.data(), underY.data(), skyHere.data(), skyOf.data(), &split);
		Check(made && split.uncutFloorsCut == 1 && split.sheet0.cut.size() == 2 && split.sheet0.cut[0] == 1, "the yard's floor is cut along the cells' side and becomes a cut floor of sheet 0, laid from its parts");
		Check(Near(AreaOfAll(split.sheet0.pieces), 2000.0 * 4000.0, slivers) && Near(AreaOfAll(split.sheet1.pieces), 2000.0 * 4000.0, slivers),
			"sheet 0 keeps the yard to x 2000 and sheet 1 has both columns under the roof whole, the yard's strip with them");

		// with the room's floor 3 m lower (a second ground that is not the yard's floor) nothing is cut: the yard stays uncut, laid whole as it was
		std::vector<int32_t> cellar(16, 3000);
		TwoSheetSplit apart;
		bool const madeApart = TwoGrounds(two.data(), 2, cut, 4, 4, 0.0f, 0.0f, 1000.0f, under.data(), cellar.data(), skyHere.data(), skyOf.data(), &apart);
		Check(madeApart && apart.uncutFloorsCut == 0 && apart.sheet0.cut[0] == 0 && apart.sheet0.start[0] == apart.sheet0.start[1],
			"where no cell's second ground is on it the floor is left exactly as it was: uncut, no piece, laid whole");
	}

	printf("three sheets: the many-sheet split (WaterCover::SplitBySheets)\n");
	{
		// the floor's own piece area on one sheet: the pieces of floor i in sheet s's area
		auto onSheet = [](WaterCover::SheetsSplit const &split, int sheet, int floor)
		{
			std::vector<FloodSnow::SnowPoly> own;
			FloodSnow::SnowCutArea const &area = split.area[(size_t)sheet];

			if ((size_t)floor + 1 < area.start.size() && area.start[(size_t)floor] >= 0 && area.start[(size_t)floor] <= area.start[(size_t)floor + 1] && (size_t)area.start[(size_t)floor + 1] <= area.pieces.size())
			{
				own.assign(area.pieces.begin() + area.start[(size_t)floor], area.pieces.begin() + area.start[(size_t)floor + 1]);
			}

			return own;
		};
		float const nan = NAN;

		// THE SHEETS OF TODAY'S TWO GROUNDS (WaterCover::SheetsOfTwoGrounds): what the drawing is given in place of the lists, written down
		{
			std::vector<FloodSnowFloorView> const flat = { Floor(0, 0, 4000, 4000, 0), Floor(0, 0, 4000, 4000, 700) };
			std::vector<uint8_t> open(16, 0), under(16, 0);
			std::vector<int32_t> floorOf(16, -1), underY(16, 0);

			for (size_t c = 0; c < 8; c++)
			{
				open[c] = 1;
				floorOf[c] = c < 4 ? 0 : 1;
			}

			open[7] = 1;
			floorOf[7] = -1;     // open, but its floor is none: the ground is there and lies on no plane
			floorOf[6] = 9;      // and a floor that is not of the list: the same
			under[5] = under[6] = 1;
			underY[5] = -2500;
			underY[6] = 3100;

			WaterCover::TwoGroundSheets two, one;
			bool const madeTwo = WaterCover::SheetsOfTwoGrounds(flat.data(), 2, 4, 4, 0.0f, 0.0f, 1000.0f, open.data(), floorOf.data(), under.data(), underY.data(), &two);
			bool const madeOne = WaterCover::SheetsOfTwoGrounds(flat.data(), 2, 4, 4, 0.0f, 0.0f, 1000.0f, open.data(), floorOf.data(), nullptr, nullptr, &one);
			bool values = madeTwo && two.sheets == 2 && two.has.size() == 32 && two.y.size() == 32 && two.sky.size() == 16;

			for (size_t c = 0; values && c < 16; c++)
			{
				bool const known = floorOf[c] >= 0 && floorOf[c] < 2;
				float const planeY = floorOf[c] == 1 ? 700.0f : 0.0f;

				values = values && two.has[c] == open[c] && two.has[16 + c] == under[c] && two.sky[c] == (open[c] ? 0 : -1) && (known ? two.y[c] == planeY : two.y[c] == kAvPxUnderCoverNoFloor)
					&& two.y[16 + c] == (float)underY[c];
			}

			Check(values && two.y[7] == kAvPxUnderCoverNoFloor && two.y[6] == kAvPxUnderCoverNoFloor && two.y[4] == 700.0f && two.y[0] == 0.0f && two.y[16 + 5] == -2500.0f && two.y[16 + 6] == 3100.0f,
				"two grounds make two sheets: the first has a ground where the cell is open, at its floor's plane (the held kAvPxUnderCoverNoFloor where the floor is none or not of the list, never a none), the second where there is one, at its height; the first face of an open cell is sheet 0's");
			Check(madeOne && one.sheets == 1 && one.has.size() == 16 && one.y.size() == 16 && one.sky.size() == 16 && one.has == std::vector<uint8_t>(two.has.begin(), two.has.begin() + 16),
				"with no second ground to tell there is the one sheet: the first's, the same");
			WaterCover::TwoGroundSheets none;
			Check(!WaterCover::SheetsOfTwoGrounds(flat.data(), 2, 4, 4, 0.0f, 0.0f, 1000.0f, nullptr, floorOf.data(), nullptr, nullptr, &none) && none.sheets == 0 && none.has.empty()
				&& !WaterCover::SheetsOfTwoGrounds(flat.data(), 2, 0, 4, 0.0f, 0.0f, 1000.0f, open.data(), floorOf.data(), nullptr, nullptr, &none)
				&& !WaterCover::SheetsOfTwoGrounds(flat.data(), 2, 4, 4, 0.0f, 0.0f, 1.0f, open.data(), floorOf.data(), nullptr, nullptr, &none), "no list of open cells, no cells, or cells of a millimetre: refused, nothing made");
		}

		// A CORRIDOR UNDER A FLOOR UNDER A SLAB: three floors over one place, 3 m apart, each the ground of its own sheet. The slab's top is under the sky (sheet 0)
		{
			std::vector<FloodSnowFloorView> const three = { Floor(0, 0, 4000, 4000, 0), Floor(0, 0, 4000, 4000, 3000), Floor(0, 0, 4000, 4000, 6000) };
			std::vector<SnowArea::Occluder> const over = { Over(-500.0f, -500.0f, 4500.0f, 4500.0f, 1000.0f), Over(-500.0f, -500.0f, 4500.0f, 4500.0f, 4000.0f) };
			SnowArea::Area cut;
			std::vector<uint8_t> const has(3 * 16, 1);
			std::vector<float> y(3 * 16);
			std::vector<int32_t> const sky(16, 0);

			for (size_t c = 0; c < 16; c++)
			{
				y[c] = 0.0f;
				y[16 + c] = 3000.0f;
				y[32 + c] = 6000.0f;
			}

			SnowArea::Build(three.data(), 3, over, &cut, nullptr, nullptr, true);
			WaterCover::SheetsSplit split;
			bool const made = WaterCover::SplitBySheets(three.data(), 3, cut, 4, 4, 0.0f, 0.0f, 1000.0f, 3, has.data(), y.data(), sky.data(), 7u, &split);
			Check(made && split.area.size() == 3 && split.area[0].start.size() == 4 && split.area[2].start.size() == 4, "made: three areas, each fitting the cut's three floors");
			Check(Near(AreaOfAll(onSheet(split, 1, 1)), whole, slivers) && onSheet(split, 0, 1).empty() && onSheet(split, 2, 1).empty(), "the middle floor, covered, is wholly the middle sheet's and nobody else's");
			Check(Near(AreaOfAll(onSheet(split, 2, 2)), whole, slivers) && onSheet(split, 0, 2).empty() && onSheet(split, 1, 2).empty(), "the corridor under it is wholly the third sheet's and nobody else's");
			Check(split.area[0].cut[0] == 0 && split.area[0].cut[1] == 1 && split.area[0].cut[2] == 1 && split.uncutFloorsMoved == 0 && split.parts[1] > 0 && split.parts[2] > 0 && split.parts[0] == 0 && split.partsNone == 0,
				"the slab's top, no cover over it, is laid whole by sheet 0 as before; the two under cover are laid from their parts; no part is none's");

			bool floorsNamed = true, linesRight = !split.lines[1].empty() && !split.lines[2].empty() && split.lines[0].empty();

			for (size_t c = 0; c < 16; c++)
			{
				floorsNamed = floorsNamed && split.floorOf[1][c] == 1 && split.floorOf[2][c] == 2 && split.floorOf[0][c] == -1;
			}

			for (FloodSnow::SnowWallFoot const &w : split.lines[1])
			{
				linesRight = linesRight && w.floor == 1 && w.height >= 1.0e8f;
			}

			for (FloodSnow::SnowWallFoot const &w : split.lines[2])
			{
				linesRight = linesRight && w.floor == 2 && w.height >= 1.0e8f;
			}

			Check(floorsNamed, "each cell names the floor of its ground on each sheet: 1 on the middle sheet, 2 on the third, none on sheet 0 (the slab's top is not laid by cells)");
			Check(linesRight && EveryEdgeAlongOne(split.area[1].pieces, split.lines[1], 0) && EveryEdgeAlongOne(split.area[2].pieces, split.lines[2], 0),
				"each sheet's stretches name that sheet's own floor, and every edge of that sheet's parts lies along one of them; sheet 0, laying nothing by cells, has none");
			Check(split.firstLine == cut.walls.size() && split.area[1].walls.size() == cut.walls.size(), "the areas keep the cut's own wall feet and say where the stretches would start");

			// only the sheets asked for have lines
			WaterCover::SheetsSplit someLines;
			bool const madeSome = WaterCover::SplitBySheets(three.data(), 3, cut, 4, 4, 0.0f, 0.0f, 1000.0f, 3, has.data(), y.data(), sky.data(), 4u, &someLines);
			Check(madeSome && someLines.lines[0].empty() && someLines.lines[1].empty() && someLines.lines[2].size() == split.lines[2].size() && SamePieces(someLines.area[2].pieces, split.area[2].pieces),
				"asked for the third sheet's lines alone, it has them and the others none; the pieces are the same");
		}

		// A YARD RUNNING ON UNDER A DECK AS ONE FLOOR, ONE SHEET: the yard (floor 0) is the ground of sheet 0 everywhere, the deck's top (floor 1, 3 m over it, x 1000 to 3000) the ground of sheet 1;
		// where the deck stands the cell's first face is the deck's top (sheet 1)
		{
			std::vector<FloodSnowFloorView> const yardAndDeck = { Floor(0, 0, 4000, 4000, 0), Floor(1000, 0, 3000, 4000, -3000) };
			std::vector<SnowArea::Occluder> const over = { Over(1000.0f, -500.0f, 3000.0f, 4500.0f, -3000.0f) };
			SnowArea::Area cut;
			std::vector<uint8_t> has(2 * 16, 0);
			std::vector<float> y(2 * 16, 0.0f);
			std::vector<int32_t> sky(16, 0);

			for (size_t c = 0; c < 16; c++)
			{
				bool const deck = c % 4 == 1 || c % 4 == 2;

				has[c] = 1;
				y[c] = 0.0f;
				has[16 + c] = deck ? 1 : 0;
				y[16 + c] = deck ? -3000.0f : nan;
				sky[c] = deck ? 1 : 0;
			}

			SnowArea::Build(yardAndDeck.data(), 2, over, &cut, nullptr, nullptr, true);
			WaterCover::SheetsSplit split;
			bool const made = WaterCover::SplitBySheets(yardAndDeck.data(), 2, cut, 4, 4, 0.0f, 0.0f, 1000.0f, 2, has.data(), y.data(), sky.data(), 3u, &split);
			Check(made && Near(AreaOfAll(onSheet(split, 0, 0)), whole, slivers) && onSheet(split, 1, 0).empty(), "the yard, under the deck as well as outside it, is wholly sheet 0's: nothing of it on the deck's sheet");
			Check(Near(AreaOfAll(onSheet(split, 1, 1)), 2000.0 * 4000.0, slivers) && onSheet(split, 0, 1).empty() && split.area[0].cut[1] == 1 && split.uncutFloorsMoved == 1,
				"the deck's top, no cover over it and the first face of its cells, is the deck's sheet's, laid from its outline there (sheet 0 would have laid it whole)");
			Check(split.parts[0] > 0 && split.parts[1] == 0 && split.partsNone == 0 && split.lines[1].empty(), "the covered parts of the yard went to sheet 0 by its ground; the deck's top, laid whole, carries no stretch");

			bool yardCells = true;

			for (size_t c = 0; c < 16; c++)
			{
				bool const deck = c % 4 == 1 || c % 4 == 2;

				yardCells = yardCells && split.floorOf[0][c] == (deck ? 0 : -1) && split.floorOf[1][c] == -1;
			}

			Check(yardCells, "the yard's floor of a cell is named only where covered parts were laid by that ground (under the deck); the open yard has no part and no name");
			bool alongDeckEdge = false;

			for (FloodSnow::SnowWallFoot const &w : split.lines[0])
			{
				alongDeckEdge = alongDeckEdge || (fabsf(w.ax - 1000.0f) < 1.0f && fabsf(w.bx - 1000.0f) < 1.0f);
			}

			Check(alongDeckEdge, "so the yard's stretches DO run along the deck's edge (x 1000): the edges of its covered parts are listed whole, as the two-sheet split lists them; the drawing says what to do with a line between two parts of one sheet");
		}

		// TWO FLOORS UNDER COVER THAT MEET, ON TWO SHEETS: a roof (floor 0, the first face of every cell, sheet 0), under it the west half's floor (x 0 to 2000, 3 m down, sheet 1) and the east half's (x 2000 to 4000, 6 m down, sheet 2)
		{
			std::vector<FloodSnowFloorView> const roofAndTwo = { Floor(0, 0, 4000, 4000, 0), Floor(0, 0, 2000, 4000, 3000), Floor(2000, 0, 4000, 4000, 6000) };
			std::vector<SnowArea::Occluder> const over = { Over(-500.0f, -500.0f, 4500.0f, 4500.0f, 1000.0f) };
			SnowArea::Area cut;
			std::vector<uint8_t> has(3 * 16, 0);
			std::vector<float> y(3 * 16, 0.0f);
			std::vector<int32_t> const sky(16, 0);

			for (size_t c = 0; c < 16; c++)
			{
				bool const west = c % 4 < 2;

				has[c] = 1;
				has[16 + c] = west ? 1 : 0;
				has[32 + c] = west ? 0 : 1;
				y[16 + c] = west ? 3000.0f : nan;
				y[32 + c] = west ? nan : 6000.0f;
			}

			SnowArea::Build(roofAndTwo.data(), 3, over, &cut, nullptr, nullptr, true);
			WaterCover::SheetsSplit split;
			bool const made = WaterCover::SplitBySheets(roofAndTwo.data(), 3, cut, 4, 4, 0.0f, 0.0f, 1000.0f, 3, has.data(), y.data(), sky.data(), 6u, &split);
			Check(made && Near(AreaOfAll(onSheet(split, 1, 1)), 2000.0 * 4000.0, slivers) && Near(AreaOfAll(onSheet(split, 2, 2)), 2000.0 * 4000.0, slivers) && onSheet(split, 2, 1).empty() && onSheet(split, 1, 2).empty() && split.partsNone == 0,
				"the west floor is the second sheet's, the east floor the third's, each wholly");

			bool westMeets = false, eastMeets = false;

			for (FloodSnow::SnowWallFoot const &w : split.lines[1])
			{
				westMeets = westMeets || (fabsf(w.ax - 2000.0f) < 1.0f && fabsf(w.bx - 2000.0f) < 1.0f && w.floor == 1);
			}

			for (FloodSnow::SnowWallFoot const &w : split.lines[2])
			{
				eastMeets = eastMeets || (fabsf(w.ax - 2000.0f) < 1.0f && fabsf(w.bx - 2000.0f) < 1.0f && w.floor == 2);
			}

			std::vector<FloodSnow::SnowWallFoot> both = split.lines[1];

			both.insert(both.end(), split.lines[2].begin(), split.lines[2].end());
			Check(westMeets && eastMeets, "the line where they meet (x 2000) is in each sheet's stretches, each naming its own floor");
			Check(EveryEdgeAlongOne(split.area[1].pieces, both, 0) && EveryEdgeAlongOne(split.area[2].pieces, both, 0), "handed both lists together (as the drawing hands them to both areas), every edge of each sheet's parts lies along one stretch");
		}

		// TWO GROUNDS BOTH ON THE FLOOR'S PLANE: today's split gives the part to the second ground; this one to the nearer (and to the later if as near)
		{
			std::vector<FloodSnowFloorView> const one = { Floor(0, 0, 4000, 4000, 0) };
			std::vector<SnowArea::Occluder> const over = { Over(-500.0f, -500.0f, 4500.0f, 4500.0f, -3000.0f) };
			SnowArea::Area cut;
			std::vector<uint8_t> const has(2 * 16, 1);
			std::vector<float> y(2 * 16, 0.0f);
			std::vector<int32_t> const sky(16, 0);

			SnowArea::Build(one.data(), 1, over, &cut, nullptr, nullptr, true);

			for (size_t c = 0; c < 16; c++)
			{
				y[c] = 100.0f;      // the first sheet's ground is 10 cm off the floor, the second's 400 mm: the first is nearer
				y[16 + c] = 400.0f;
			}

			WaterCover::SheetsSplit nearer;
			bool made = WaterCover::SplitBySheets(one.data(), 1, cut, 4, 4, 0.0f, 0.0f, 1000.0f, 2, has.data(), y.data(), sky.data(), 0u, &nearer);
			Check(made && Near(AreaOfAll(onSheet(nearer, 0, 0)), whole, slivers) && onSheet(nearer, 1, 0).empty(), "two grounds both within 600 mm of the floor: the nearer has the part");

			for (size_t c = 0; c < 16; c++)
			{
				y[c] = 200.0f;      // as near as each other: the later
				y[16 + c] = -200.0f;
			}

			WaterCover::SheetsSplit tie;
			made = WaterCover::SplitBySheets(one.data(), 1, cut, 4, 4, 0.0f, 0.0f, 1000.0f, 2, has.data(), y.data(), sky.data(), 0u, &tie);
			Check(made && Near(AreaOfAll(onSheet(tie, 1, 0)), whole, slivers) && onSheet(tie, 0, 0).empty(), "as near as each other: the later sheet has it");
		}

		// refused: more sheets than a map holds, none, a list of none
		{
			std::vector<FloodSnowFloorView> const one = { Floor(0, 0, 4000, 4000, 0) };
			SnowArea::Area cut;
			std::vector<uint8_t> const has(16, 1);
			std::vector<float> const y(16, 0.0f);
			std::vector<int32_t> const sky(16, 0);
			WaterCover::SheetsSplit split;

			SnowArea::Build(one.data(), 1, std::vector<SnowArea::Occluder>(), &cut, nullptr, nullptr, true);
			Check(!WaterCover::SplitBySheets(one.data(), 1, cut, 4, 4, 0.0f, 0.0f, 1000.0f, 0, has.data(), y.data(), sky.data(), 0u, &split) && split.area.empty(), "no sheets: refused, nothing left");
			Check(!WaterCover::SplitBySheets(one.data(), 1, cut, 4, 4, 0.0f, 0.0f, 1000.0f, WaterCover::kMostSheetsSplit + 1, has.data(), y.data(), sky.data(), 0u, &split) && split.area.empty(), "more sheets than the most: refused");
			Check(!WaterCover::SplitBySheets(one.data(), 1, cut, 4, 4, 0.0f, 0.0f, 1000.0f, 1, nullptr, y.data(), sky.data(), 0u, &split)
				&& !WaterCover::SplitBySheets(one.data(), 1, cut, 4, 4, 0.0f, 0.0f, 1000.0f, 1, has.data(), nullptr, sky.data(), 0u, &split)
				&& !WaterCover::SplitBySheets(one.data(), 1, cut, 4, 4, 0.0f, 0.0f, 1000.0f, 1, has.data(), y.data(), nullptr, 0u, &split), "no list of grounds, of heights, or of first faces: refused");
		}
	}

	printf("a ground whose height is a none, in the game's own floating point (this test is built with the game's /fp:fast)\n");
	{
		// NO HEIGHT IS COMPARED UNTIL ITS BITS SAY IT IS ONE (real_numbers.h IsRealNumber, tested in tests/real_numbers_test.cpp). This build cannot show the fault (its compiler happened to compare a none rightly); the game's did:
		// on one level 51 parts in cells open on a floor that is not known went to the sky's sheet. So the source itself is held to the guard: both of the
		// split's comparisons of a height ask IsRealNumber of both sides first
		std::string const header = ReadSourceFile("avpx/game/weather-water/water_cover_area.h");
		Check(header.find("auto onGround = [&](int s, size_t c, float planeY) { return hasGround(s, c) && IsRealNumber(planeY) && IsRealNumber(groundY(s, c)) && fabsf(planeY - groundY(s, c)) <= kSameGround; };") != std::string::npos
			&& header.find("const bool coverable = !hasGround(t, c) || (t != first && IsRealNumber(ownY) && IsRealNumber(groundY(t, c)) && ownY < groundY(t, c) - kSameGround);") != std::string::npos,
			"water_cover_area.h: the split compares a ground's height with a floor's plane only when the bits of both say they are numbers (on the ground, and under it)");

		// THE CASE THE GAME MET (2026-12-24, three floors of one level): an open cell whose floor is not one of the list has a ground under the sky with no height
		// (SheetsOfTwoGrounds writes a none there). Built with /fp:fast, as the game is, a comparison with a none is not to be trusted, and the cell took every
		// floor's parts as lying on its ground. Here: a floor of 2 m by 1 m all under a cover over cells 0 and 1 of a row of three; cell 0 is open on that floor,
		// cell 1 is open on a floor that is not known, cell 2 is not open. The part in cell 0 is the sky's; the part in cell 1 is no sheet's (its cell's ground
		// under the sky is not this floor, as far as anyone can tell, and the cell is open, so a neighbour's ground does not give it the sky's sheet either)
		std::vector<FloodSnowFloorView> const one = { Floor(0, 0, 2000, 1000, 0) };
		std::vector<SnowArea::Occluder> const over = { Over(-500.0f, -500.0f, 2500.0f, 1500.0f, -3000.0f) };
		SnowArea::Area cut;
		std::vector<uint8_t> const open = { 1, 1, 0 }, under = { 0, 0, 0 };
		std::vector<int32_t> const floorOf = { 0, -1, -1 }, underY = { 0, 0, 0 };
		WaterCover::TwoGroundSheets sheets;
		WaterCover::SheetsSplit split;

		SnowArea::Build(one.data(), 1, over, &cut, nullptr, nullptr, true);
		bool const made = WaterCover::SheetsOfTwoGrounds(one.data(), 1, 3, 1, 0.0f, 0.0f, 1000.0f, open.data(), floorOf.data(), under.data(), underY.data(), &sheets)
			&& WaterCover::SplitBySheets(one.data(), 1, cut, 3, 1, 0.0f, 0.0f, 1000.0f, sheets.sheets, sheets.has.data(), sheets.y.data(), sheets.sky.data(), 2u, &split);

		Check(made && sheets.y[1] == kAvPxUnderCoverNoFloor && split.area.size() == 2 && Near(AreaOfAll(split.area[0].pieces), 1000.0 * 1000.0, 100.0) && split.area[1].pieces.empty() && split.parts[0] > 0
			&& split.partsNone > 0, "an open cell whose floor is not known takes no part: the sky's sheet holds only the cell open on the floor itself (1 m2), and the other part is no sheet's");

		// and the same none as a LATER sheet's height (the floors' sheets give one wherever a sheet has no ground, and a ground with a none height is no floor's plane)
		std::vector<uint8_t> const has2 = { 1, 1, 0, 0, 1, 0 };
		std::vector<float> const y2 = { 0.0f, NAN, 0.0f, 0.0f, NAN, 0.0f };
		std::vector<int32_t> const sky2 = { 0, 0, -1 };
		WaterCover::SheetsSplit later;
		bool const madeLater = WaterCover::SplitBySheets(one.data(), 1, cut, 3, 1, 0.0f, 0.0f, 1000.0f, 2, has2.data(), y2.data(), sky2.data(), 2u, &later);

		Check(madeLater && later.area.size() == 2 && Near(AreaOfAll(later.area[0].pieces), 1000.0 * 1000.0, 100.0) && later.area[1].pieces.empty() && later.partsNone > 0,
			"a second sheet's ground with a none for its height takes no part either");
	}

	printf("what is refused (Tao 3)\n");
	{
		std::vector<SnowArea::Occluder> const over = { Over(1000.0f, -500.0f, 3000.0f, 4500.0f, -3000.0f) };
		SnowArea::Area withCovered, without;
		std::vector<uint8_t> const under(16, 0);
		std::vector<int32_t> const underY(16, 0);

		SnowArea::Build(floors.data(), 1, over, &withCovered, nullptr, nullptr, true);
		SnowArea::Build(floors.data(), 1, over, &without, nullptr);
		TwoSheetSplit split;
		Check(!TwoGrounds(floors.data(), 1, without, 4, 4, 0.0f, 0.0f, 1000.0f, under.data(), underY.data(), sky.data(), skyFloor.data(), &split) && split.sheet0.pieces.empty() && split.sheet1.pieces.empty(),
			"a cut made without its covered pieces: refused, both areas empty");
		Check(!TwoGrounds(floors.data(), 1, withCovered, 0, 4, 0.0f, 0.0f, 1000.0f, under.data(), underY.data(), sky.data(), skyFloor.data(), &split), "a map with no cells across: refused");
		Check(!TwoGrounds(floors.data(), 1, withCovered, 4, 4, 0.0f, 0.0f, 1.0f, under.data(), underY.data(), sky.data(), skyFloor.data(), &split), "cells of a millimetre: refused");
		Check(TwoGrounds(floors.data(), 1, withCovered, 4, 4, 0.0f, 0.0f, 1000.0f, nullptr, underY.data(), sky.data(), skyFloor.data(), &split) && split.sheet1.pieces.empty() && split.parts1 == 0
			&& Near(AreaOfAll(split.sheet0.pieces), whole, slivers), "no list of second grounds: the one sheet, the ground under the sky, holds the whole floor (the two-sheet split refused this)");
		Check(!TwoGrounds(floors.data(), 1, withCovered, 4, 4, 0.0f, 0.0f, 1000.0f, under.data(), underY.data(), nullptr, skyFloor.data(), &split)
			&& !TwoGrounds(floors.data(), 1, withCovered, 4, 4, 0.0f, 0.0f, 1000.0f, under.data(), underY.data(), sky.data(), nullptr, &split), "no list of the grounds under the sky, or of their floors: refused");
		Check(!TwoGrounds(floors.data(), 2, withCovered, 4, 4, 0.0f, 0.0f, 1000.0f, under.data(), underY.data(), sky.data(), skyFloor.data(), &split), "a cut of another number of floors: refused");

		// a covered piece over more cells than one piece may lie in (a 10 m by 10 m roof over cells of 10 cm: 10,000 cells): nothing is shared out
		std::vector<FloodSnowFloorView> const wide = { Floor(0, 0, 10000, 10000, 0) };
		std::vector<SnowArea::Occluder> const roof = { Over(-500.0f, -500.0f, 10500.0f, 10500.0f, -3000.0f) };
		SnowArea::Area roofed;
		std::vector<uint8_t> const underMany(128u * 128u, 0);
		std::vector<int32_t> const underYMany(128u * 128u, 0);
		std::vector<uint8_t> const skyMany(128u * 128u, 1);
		std::vector<int32_t> const skyFloorMany(128u * 128u, 0);

		SnowArea::Build(wide.data(), 1, roof, &roofed, nullptr, nullptr, true);
		Check(!roofed.covered.empty() && !TwoGrounds(wide.data(), 1, roofed, 128, 128, 0.0f, 0.0f, 100.0f, underMany.data(), underYMany.data(), skyMany.data(), skyFloorMany.data(), &split) && split.sheet0.pieces.empty(),
			"a covered piece lying in more cells than the most: refused whole, both areas empty");
		Check(TwoGrounds(wide.data(), 1, roofed, 16, 16, 0.0f, 0.0f, 1000.0f, underMany.data(), underYMany.data(), skyMany.data(), skyFloorMany.data(), &split) && Near(AreaOfAll(split.sheet0.pieces), 1.0e8, 8000.0),
			"the same roof over cells of a metre: shared out, the whole floor to sheet 0");
	}

	printf("the cut says what each of its parts took (the start's measure), by reading\n");
	{
		// THE START WITH A SHEET A FLOOR is long, and nearly all of it is in the cut: its one line says the whole, so each of its parts says its own time, for
		// the level as a whole: the covered pieces shared out to the water's sheets (this file's SplitBySheets), the first sheet's ground, the later sheets'
		// grounds (the one water surface says its own time in its own line)
		std::string const level = ReadSourceFile("avpx/game/weather-water/avpx_rain_roofs_level.cpp");

		Check(level.find("splitTicks += Platform_Ticks() - splitFrom;") != std::string::npos && level.find("firstGroundTicks += Platform_Ticks() - groundFrom;") != std::string::npos
			&& level.find("laterGroundTicks += Platform_Ticks() - laterFrom;") != std::string::npos, "the sharing out, the first sheet's ground and the later sheets' are each timed");
		Check(level.find("\"AvPx snow cut: its parts, ms: the covered pieces shared out to the water's sheets \"") != std::string::npos, "and said in one line, after the cut's own");

		// THE LATER SHEETS' GROUNDS ARE BUILT ONLY WHEN THEY CAN BE DRAWN: with the one water surface made they are drawn by nothing but the one-sheet test word
		Check(level.find("bool const laterGroundsDrawn = !surfaceMadeHere || AvPxCardView_OnlySheet() >= 0 || !AvPxWaterSurface_CanDraw();") != std::string::npos
			&& level.find("for (int sheet = 1; shared && laterGroundsDrawn && sheet < (int)split.area.size(); sheet++)") != std::string::npos,
			"the later sheets' grounds are built when the one surface was not made, the one-sheet word asks to draw one sheet alone, or this machine cannot draw the surface");
		std::string const draw = ReadSourceFile("avpx/renderer/shared/flood_snow_draw.cpp");
		Check(draw.find("return AvPxFloodSnow_CanDraw() && d3d.waterSurfaceEffect != kNullEffectID && d3d.waterSurfaceDecl != nullptr;") != std::string::npos,
			"the machine can draw the surface when the flood can be drawn and the surface's own shaders and layout were made (a folder without them draws the grounds a sheet, as before)");
		Check(draw.find("surfaceFramesWaiting++;") != std::string::npos && draw.find("\"AvPx water surface: first drawn after \"") != std::string::npos,
			"the frames at the start in which the surface is made but not yet drawn are counted, and said when it first draws");
		Check(level.find("bool const surfaceMadeHere = madeTheSurface && !AvPxWaterSurfaceIndices.empty();") != std::string::npos, "the surface counts as made only when its mesh is there");
		Check(level.find("(laterGroundsNotBuilt > 0 ? \", \" + std::to_string(laterGroundsNotBuilt) + \" not built: the one surface draws every floor\" : std::string())") != std::string::npos,
			"and the parts line says how many were not built, and why, only when some were not");
	}

	printf("%d checks, %d failed\n", checksRun, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
