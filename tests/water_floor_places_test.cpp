// The test for avpx/game/weather-water/water_floor_places.h: A FLOOR HAS A PLACE IN EVERY CELL IT LIES IN. What must hold: a face cut to a cell's square
// keeps its area and its mean height there; a floor over a whole cell is one place there and nowhere else; a ledge that does not pass under a cell's middle
// has its place (today's line down the middle gives it none); a stair through one cell is ONE place at its treads' mean when the same ground is told seen
// from above as well (rule ii), and four places side by side when it is told in space alone (rule i); a switchback's two flights in one cell are two places of
// one part; two floors meeting at a T are one part, and the same T with a 300 mm step is two parts in space and one from above; a ledge 3 m up is never the
// same ground; two floors one over another are two places, stacked, on two sheets; two faces at one height joined at an edge are one place; a sliver of
// 10 mm2 is a place; a face that is no face (a corner that is no number or no whole number, one past the guard, no area, corners out of order) is refused
// alone and counted, a name in a cell's list that names no face is skipped and counted, and the rest are made; and the places made are exactly the places
// counted. Written 2026-12-29 for the AvP port. tests/build.ps1 compiles every tests/*_test.cpp file by itself and runs it; main() returns a non-zero result
// if any check failed. It runs none of the game.

#include <math.h>
#include <stdio.h>

#include <string>
#include <vector>

#include "water_floor_places.h"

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

static bool Near(double a, double b, double within)
{
	return fabs(a - b) <= within;
}

// a face of corners given as x, y, z each (y down)
static AvPxPlacesFace Face(std::vector<double> const &corners)
{
	AvPxPlacesFace f;

	f.corners = (int)(corners.size() / 3);

	for (int k = 0; k < f.corners && k < kAvPxPlacesCorners; k++)
	{
		f.x[k] = corners[(size_t)k * 3];
		f.y[k] = corners[(size_t)k * 3 + 1];
		f.z[k] = corners[(size_t)k * 3 + 2];
	}

	return f;
}

// a flat rectangle from (x0, z0) to (x1, z1) at height y
static AvPxPlacesFace Flat(double x0, double z0, double x1, double z1, double y)
{
	return Face({ x0, y, z0, x1, y, z0, x1, y, z1, x0, y, z1 });
}

// a map of cells of a metre from (0, 0), and each cell's list of the faces whose box covers it (as water_map_near.h makes them: the box's cells, rounded down)
struct Level
{
	AvPxPlacesMap map;
	std::vector<AvPxPlacesFace> faces;
	std::vector<std::vector<int> > nearFaces;
};

static Level Make(int cellsX, int cellsZ, std::vector<AvPxPlacesFace> const &faces)
{
	Level l;

	l.map.cell = 1000;
	l.map.cellsX = cellsX;
	l.map.cellsZ = cellsZ;
	l.faces = faces;
	l.nearFaces.assign((size_t)cellsX * (size_t)cellsZ, std::vector<int>());

	for (size_t f = 0; f < faces.size(); f++)
	{
		double lx = 1e18, hx = -1e18, lz = 1e18, hz = -1e18;

		for (int k = 0; k < faces[f].corners; k++)
		{
			lx = std::min(lx, faces[f].x[k]); hx = std::max(hx, faces[f].x[k]);
			lz = std::min(lz, faces[f].z[k]); hz = std::max(hz, faces[f].z[k]);
		}

		if (!(lx <= hx) || !(lz <= hz))
		{
			continue;   // (a face with a corner that is no number has no box: it is listed nowhere, as water_map_near.h would put it nowhere)
		}

		int const x0 = std::max(0, (int)floor(lx / 1000.0)), x1 = std::min(cellsX - 1, (int)floor(hx / 1000.0));
		int const z0 = std::max(0, (int)floor(lz / 1000.0)), z1 = std::min(cellsZ - 1, (int)floor(hz / 1000.0));

		for (int cz = z0; cz <= z1; cz++)
		{
			for (int cx = x0; cx <= x1; cx++)
			{
				l.nearFaces[(size_t)cz * (size_t)cellsX + (size_t)cx].push_back((int)f);
			}
		}
	}

	return l;
}

static AvPxPlacesMade Places(Level const &l, bool fromAbove)
{
	AvPxPlacesMade made;
	bool const ok = AvPxPlaces_Make(l.map, l.faces, l.nearFaces, fromAbove, &made);

	Check(ok && (long long)made.places.size() == made.counted, std::string("  (made, and the places made are the places counted: ") + std::to_string(made.places.size()) + " of " + std::to_string(made.counted) + ")");
	return made;
}

// the places of one cell
static std::vector<AvPxPlace> In(AvPxPlacesMade const &m, int cell)
{
	std::vector<AvPxPlace> here;

	for (AvPxPlace const &p : m.places)
	{
		if (p.cell == cell)
		{
			here.push_back(p);
		}
	}

	return here;
}

int main()
{
	printf("a face cut to a cell's square\n");
	{
		double const sx[4] = { 0.0, 1000.0, 1000.0, 0.0 }, sz[4] = { 0.0, 0.0, 1000.0, 1000.0 };
		double const tx[3] = { 0.0, 2000.0, 0.0 }, tz[3] = { 0.0, 0.0, 2000.0 };
		double const ox[8] = { 300, 700, 1000, 1000, 700, 300, 0, 0 }, oz[8] = { 0, 0, 300, 700, 1000, 1000, 700, 300 };
		AvPxPlacesPoly piece;

		Check(Near(AvPxPlaces_CutToSquare(sx, sz, 4, 0, 0, 1000, 1000, &piece), 1.0e6, 1e-6) && piece.n == 4, "a square that is the cell: all of it, 1 m2");
		Check(Near(AvPxPlaces_CutToSquare(tx, tz, 3, 1000, 0, 2000, 1000, &piece), 5.0e5, 1e-6), "a triangle of 2 m sides, in the cell beside its right angle: half a square metre");
		Check(Near(AvPxPlaces_CutToSquare(ox, oz, 8, 0, 0, 500, 500, &piece), 250000.0 - 0.5 * 300.0 * 300.0, 1e-6) && piece.n <= kAvPxPlacesPieceCorners, "an octagon of 8 corners cut to a quarter of itself: the quarter, less its cut corner");
		Check(AvPxPlaces_CutToSquare(sx, sz, 4, 1000, 0, 2000, 1000, &piece) == 0.0, "a square that only touches the cell along its side: nothing (exactly 0)");

		AvPxPlacesFace const ramp = Face({ 0, 0, 0, 2000, -1000, 0, 2000, -1000, 1000, 0, 0, 1000 });   // (rising half a millimetre a millimetre of x: y = -x / 2)
		double mx = 0.0, mz = 0.0;
		double const rx[4] = { 0, 2000, 2000, 0 }, rz[4] = { 0, 0, 1000, 1000 };

		AvPxPlaces_CutToSquare(rx, rz, 4, 1000, 0, 2000, 1000, &piece);
		AvPxPlaces_Middle(piece, &mx, &mz);
		Check(Near(AvPxPlaces_HeightAt(ramp, mx, mz), -750.0, 1e-6), "a ramp's mean height in its second cell is its height at the piece's middle (-750 mm)");
	}

	for (int rule = 0; rule < 2; rule++)
	{
		bool const fromAbove = rule == 1;
		std::string const said = fromAbove ? " (rule i or ii)" : " (rule i alone)";

		printf("the rows%s\n", said.c_str());

		{
			// 1. a flat floor over the whole middle cell of 3 by 3
			AvPxPlacesMade const m = Places(Make(3, 3, { Flat(1000, 1000, 2000, 2000, 0) }), fromAbove);
			std::vector<AvPxPlace> const here = In(m, 4);
			Check(m.places.size() == 1 && here.size() == 1 && Near(here[0].area, 1.0e6, 1e-3) && here[0].y == 0.0, "1. a flat floor over a whole cell: one place there, 1 m2, its own height; none in the cells it only touches" + said);
		}

		{
			// 2. a ledge over one corner of the middle cell, far from its middle
			AvPxPlacesMade const m = Places(Make(3, 3, { Flat(1000, 1000, 1300, 1300, -2000) }), fromAbove);
			Check(m.places.size() == 1 && m.places[0].cell == 4 && Near(m.places[0].area, 90000.0, 1e-3) && m.places[0].y == -2000.0, "2. a ledge over one corner of a cell, not under its middle: a place of its own area, 300 by 300" + said);
		}

		{
			// 3 and 3d. a stair of four treads through cell 1 (a riser of 150 mm each), the floor before it in cell 0 and the floor after it in cell 2
			std::vector<AvPxPlacesFace> faces = { Flat(0, 0, 1000, 1000, 0) };

			for (int t = 0; t < 4; t++)
			{
				faces.push_back(Flat(1000 + 250 * t, 0, 1250 + 250 * t, 1000, -150.0 * (t + 1)));
			}

			faces.push_back(Flat(2000, 0, 3000, 1000, -600));

			AvPxPlacesMade const m = Places(Make(3, 1, faces), fromAbove);
			std::vector<AvPxPlace> const stair = In(m, 1), before = In(m, 0), after = In(m, 2);

			if (fromAbove)
			{
				Check(stair.size() == 1 && Near(stair[0].y, -375.0, 1e-6) && Near(stair[0].area, 1.0e6, 1e-3) && m.parts == 1,
					"3. a stair of four treads through one cell: one place at their mean (-375 mm), the whole cell; the stair and the floors either side one part");
				Check(before.size() == 1 && before[0].y == 0.0 && after.size() == 1 && after[0].y == -600.0, "3. the cells below and above it have theirs, at their own floors' heights");
			}
			else
			{
				Check(stair.size() == 4 && m.cellsSideBySide == 1 && m.cellsStacked == 0 && m.parts == 5,
					"3d. the same stair told in space alone: four places side by side in its cell, five parts (the last tread and the floor after it are one line)");
			}
		}

		{
			// 3b. a switchback: the up flight in the near half of three cells, a landing in the fourth, the down flight in the far half coming back, a storey over
			AvPxPlacesFace const up = Face({ 0, 0, 0, 3000, -1500, 0, 3000, -1500, 400, 0, 0, 400 });
			AvPxPlacesFace const landing = Flat(3000, 0, 4000, 1000, -1500);
			AvPxPlacesFace const back = Face({ 0, -3000, 600, 3000, -1500, 600, 3000, -1500, 1000, 0, -3000, 1000 });
			AvPxPlacesMade const m = Places(Make(4, 1, { up, landing, back }), fromAbove);
			std::vector<AvPxPlace> const first = In(m, 0);
			bool const twoHeights = first.size() == 2 && ((Near(first[0].y, -250.0, 1e-6) && Near(first[1].y, -2750.0, 1e-6)) || (Near(first[1].y, -250.0, 1e-6) && Near(first[0].y, -2750.0, 1e-6)));

			Check(m.parts == 1 && twoHeights && first[0].part == first[1].part, "3b. a switchback's two flights in one cell, joined by the landing two cells away: one part, two places there, each at its own flight's height" + said);
			Check(m.cuts == 3 && m.sheets == 2 && m.sharing == 0, "3b. the part is cut in the three cells where it has two places (3 cuts), and takes two sheets, no place sharing one" + said);
		}

		{
			// 3c. two floors of two modules meeting at a T at one height, the seam inside cell (1, 1); and the same T with a 300 mm step
			AvPxPlacesFace const yard = Flat(0, 0, 2000, 1500, 0);
			AvPxPlacesMade const level = Places(Make(3, 3, { yard, Flat(1200, 1500, 1800, 3000, 0) }), fromAbove);
			AvPxPlacesMade const step = Places(Make(3, 3, { yard, Flat(1200, 1500, 1800, 3000, -300) }), fromAbove);

			Check(level.parts == 1 && In(level, 4).size() == 1, "3c. a T at one height, no corner shared: one part, one place in the seam's cell" + said);

			if (fromAbove)
			{
				Check(step.parts == 1 && In(step, 4).size() == 1, "3c. the same T with a 300 mm step: one ground seen from above (the step under a cell's size)");
			}
			else
			{
				Check(step.parts == 2 && In(step, 4).size() == 2, "3c. the same T with a 300 mm step: two parts in space, two places in the seam's cell");
			}
		}

		{
			// a ledge 3 m over the floor beside it, their edges one line seen from above: never the same ground
			AvPxPlacesMade const m = Places(Make(2, 1, { Flat(0, 0, 1000, 1000, 0), Flat(1000, 0, 2000, 1000, -3000) }), fromAbove);
			Check(m.parts == 2, "a ledge 3 m over the floor beside it is another part (3 m is over a 1 m cell)" + said);

			// two parts that meet inside one cell, a storey apart: two places side by side there, two sheets
			AvPxPlacesMade const halves = Places(Make(1, 1, { Flat(0, 0, 500, 1000, 0), Flat(500, 0, 1000, 1000, -3000) }), fromAbove);
			Check(halves.places.size() == 2 && halves.cellsSideBySide == 1 && halves.sheets == 2 && halves.mostInACell == 2, "two parts meeting inside one cell a storey apart: two places side by side, two sheets" + said);
		}

		{
			// 4. two floors one over the other; two faces at one height joined at an edge
			AvPxPlacesMade const stacked = Places(Make(3, 3, { Flat(1000, 1000, 2000, 2000, 0), Flat(1000, 1000, 2000, 2000, -3000) }), fromAbove);
			AvPxPlacesMade const joined = Places(Make(3, 3, { Flat(1000, 1000, 1500, 2000, 0), Flat(1500, 1000, 2000, 2000, 0) }), fromAbove);

			Check(In(stacked, 4).size() == 2 && stacked.cellsStacked == 1 && stacked.sheets == 2 && stacked.sharing == 0, "4. two floors one over the other in a cell: two places, stacked, two sheets" + said);
			Check(In(joined, 4).size() == 1 && Near(In(joined, 4)[0].area, 1.0e6, 1e-3) && joined.parts == 1 && joined.sheets == 1, "4. two faces at one height joined at an edge: one place, the whole cell, one sheet" + said);
		}

		{
			// 5. a sliver of 10 mm2
			AvPxPlacesMade const m = Places(Make(3, 3, { Face({ 1100, 0, 1100, 1105, 0, 1100, 1100, 0, 1104 }) }), fromAbove);
			Check(m.places.size() == 1 && Near(m.places[0].area, 10.0, 1e-9), "5. a sliver of 10 mm2: a place, its area said (" + (m.places.empty() ? std::string("none") : std::to_string(m.places[0].area)) + " mm2)" + said);
		}

		{
			// 7. what a level may hold that is no face; and a face over the whole map, cut like any other
			std::vector<AvPxPlacesFace> faces = { Flat(1000, 1000, 2000, 2000, 0) };
			AvPxPlacesFace noNumber = Flat(0, 0, 500, 500, 0), notWhole = Flat(0, 0, 500, 500, 0), far = Flat(0, 0, 500, 500, 0), tooMany;

			noNumber.y[2] = NAN;
			notWhole.x[1] = 500.5;
			far.x[1] = (double)kAvPxPlacesFarthest + 1000.0;
			far.x[2] = (double)kAvPxPlacesFarthest + 1000.0;
			tooMany.corners = kAvPxPlacesCorners + 1;
			faces.push_back(noNumber);
			faces.push_back(notWhole);
			faces.push_back(far);
			faces.push_back(Face({ 0, 0, 0, 500, 0, 500, 1000, 0, 1000 }));                    // no area seen from above: three corners on one line
			faces.push_back(Face({ 0, 0, 0, 1000, 0, 800, 1000, 0, 0, 0, 0, 400 }));          // corners out of order: a bow tie, its two halves of unequal size (a bow tie of equal halves has no area)
			faces.push_back(tooMany);
			faces.push_back(AvPxPlacesFace());   // (a slot left empty, no corners: one of the level's faces that is no floor; passed over, not counted)

			Level l = Make(3, 3, faces);
			AvPxPlacesFace const wholeMap = Flat(-500, -500, 3500, 3500, -9000);

			l.faces.push_back(wholeMap);

			for (std::vector<int> &list : l.nearFaces)
			{
				list.push_back((int)l.faces.size() - 1);   // (the whole map's face, in every cell's list)
			}

			l.nearFaces[0].push_back(-1);
			l.nearFaces[0].push_back(12345);

			AvPxPlacesMade const m = Places(l, fromAbove);
			bool everyCell = true;

			for (int c = 0; c < 9; c++)
			{
				bool found = false;

				for (AvPxPlace const &p : In(m, c))
				{
					found = found || (p.y == -9000.0 && Near(p.area, 1.0e6, 1e-3));
				}

				everyCell = everyCell && found;
			}

			Check(m.refusedNoNumber == 2 && m.refusedFar == 1 && m.refusedNoArea == 1 && m.refusedOrder == 1 && m.refusedCorners == 1,
				"7. refused alone and counted: a corner that is no number and one that is no whole number (2), one past the guard (1), no area (1), corners out of order (1), too many corners (1)" + said + " [got " + std::to_string(m.refusedNoNumber) + ", " + std::to_string(m.refusedFar) + ", " + std::to_string(m.refusedNoArea) + ", " + std::to_string(m.refusedOrder) + ", " + std::to_string(m.refusedCorners) + "]");
			Check(m.nearRefused == 2, "7. two names in a cell's list that name no face: skipped and counted" + said);
			Check(In(m, 4).size() == 2 && everyCell && m.places.size() == 10, "7. the rest made: the floor in the middle cell, and the face over the whole map a place in every one of the nine cells (10 places)" + said);
		}
	}

	printf("the busy cells and the places' areas, counted\n");
	{
		// cell 0: three floors one over another and a sliver of 10 mm2 above them; cell 1: one floor; cell 2: nine floors one over another
		std::vector<AvPxPlacesFace> faces = { Flat(0, 0, 1000, 1000, 0), Flat(0, 0, 1000, 1000, -3000), Flat(0, 0, 1000, 1000, -6000), Face({ 100, -9000, 100, 105, -9000, 100, 100, -9000, 104 }),
			Flat(1000, 0, 2000, 1000, 0) };

		for (int k = 0; k < 9; k++)
		{
			faces.push_back(Flat(2000, 0, 3000, 1000, -3000.0 * k));
		}

		AvPxPlacesMade const m = Places(Make(3, 1, faces), true);

		Check(m.cellsByPlaces[0] == 1 && m.cellsByPlaces[1] == 0 && m.cellsByPlaces[2] == 0 && m.cellsByPlaces[3] == 1 && m.cellsByPlaces[4] == 0 && m.cellsByPlaces[5] == 1 && m.cellsByPlaces[6] == 0,
			"the cells by how many places they hold: one of 1, one of 4, one of 9 to 16");
		Check(m.placesInCellsOverEight == 9 && m.busiestCell == 2 && m.mostInACell == 9, "the places in cells of more than 8: the 9 of cell 2, the busiest cell");
		Check(m.placesByArea[0] == 1 && m.placesByArea[1] == 0 && m.placesByArea[2] == 0 && m.placesByArea[3] == 13, "the places by area: the sliver under 1,000 mm2, the 13 floors of a square metre");
		Check(Near(m.smallestArea, 10.0, 1e-9) && Near(m.medianArea, 1.0e6, 1e-3), "the smallest place 10 mm2, the median a square metre");

		AvPxPlacesMade const none = Places(Make(2, 1, {}), true);
		Check(none.busiestCell == -1 && none.smallestArea == 0.0 && none.medianArea == 0.0 && none.cellsByPlaces[0] == 0, "no place at all: no busiest cell, no areas");
	}

	printf("the unit check: edges beside one another, the nearest edges of two places, the near misses of the exact line\n");
	{
		AvPxPlacesBeside const s = AvPxPlaces_Beside(0, 0, 0, 1000, 0, 0, 200, -300, 1, 700, -300, 1);
		Check(Near(s.length, 500.0, 1e-9) && Near(s.apartLow, 1.0, 1e-9) && Near(s.apartHigh, 1.0, 1e-9) && Near(s.step, 300.0, 1e-9) && Near(s.angle, 0.0, 1e-9),
			"two edges 1 mm apart seen from above, 300 mm apart in height, side by side over 500 mm: as said");
		Check(AvPxPlaces_Beside(0, 0, 0, 1000, 0, 0, 1200, 0, 5, 1500, 0, 5).length == 0.0, "two edges on no common stretch: none");

		// two floors with a gap of 30 mm between them (z 0 to 500, z 530 to 1000), each its own place
		std::vector<AvPxPlacesFace> const gap = { Flat(0, 0, 1000, 500, 0), Flat(0, 530, 1000, 1000, -200) };
		int af = -1, ae = -1, bf = -1, be = -1;
		AvPxPlacesBeside closest;
		bool const found = AvPxPlaces_NearestEdges(gap, { 0 }, { 1 }, &af, &ae, &bf, &be, &closest);
		Check(found && af == 0 && bf == 1 && Near(std::max(closest.apartLow, closest.apartHigh), 30.0, 1e-9) && Near(closest.length, 1000.0, 1e-9) && Near(closest.step, 200.0, 1e-9),
			"the nearest edges of two floors 30 mm apart: the near side of each, 30 mm apart, along 1000 mm, a step of 200");

		// two floors that meet only at a corner: no two edges lie along one another (a corner is no stretch)
		std::vector<AvPxPlacesFace> const corner = { Flat(0, 0, 500, 500, 0), Flat(500, 500, 1000, 1000, -200) };
		Check(!AvPxPlaces_NearestEdges(corner, { 0 }, { 1 }, &af, &ae, &bf, &be, &closest), "two floors meeting only at a corner: no nearest edges along one another");

		AvPxPlacesMade const m = Places(Make(1, 1, gap), true);
		bool facesKept = m.places.size() == 2 && m.placeFacesStart.size() == 3 && m.placeFaces.size() == 2;

		for (size_t i = 0; facesKept && i < m.places.size(); i++)
		{
			facesKept = m.placeFacesStart[i + 1] - m.placeFacesStart[i] == 1;
		}

		Check(facesKept, "each place keeps its faces: one face each here");

		// the near misses: a floor meeting another along z 500 but 1 mm off (z 501: not one line told exactly), one with a gap of 5 mm, and one exact
		// (each pair in a cell of its own and 100 mm from the next, so no pair is joined to another through a cell's side)
		Level l = Make(3, 1, { Flat(50, 0, 950, 500, 0), Flat(50, 501, 950, 1000, 0), Flat(1050, 0, 1950, 500, 0), Flat(1050, 505, 1950, 1000, 0), Flat(2050, 0, 2950, 500, 0), Flat(2050, 500, 2950, 1000, 0) });
		AvPxPlacesMade const made = Places(l, true);
		AvPxPlacesNearMisses misses;
		bool const counted = AvPxPlaces_CountNearMisses(l.map, l.faces, l.nearFaces, made, &misses);

		Check(counted && misses.withinOne == 1 && misses.withinTwo == 1 && misses.withinTen == 2,
			"near misses: the 1 mm one within 1 mm, the 5 mm one within 10 alone, the exact one (one part) not at all [got " + std::to_string(misses.withinOne) + ", " + std::to_string(misses.withinTwo) + ", " + std::to_string(misses.withinTen) + "]");
	}

	printf("one line within rounding (the third way, beside the exact two)\n");
	{
		auto const rounded = [](Level const &l)
		{
			AvPxPlacesMade made;
			bool const ok = AvPxPlaces_Make(l.map, l.faces, l.nearFaces, true, &made, true);

			Check(ok && (long long)made.places.size() == made.counted, std::string("  (made within rounding, the places made the places counted: ") + std::to_string(made.places.size()) + ")");
			return made;
		};
		// a floor x 0 to 500, and beside it one whose shared edge's far corner is `off` mm off in x
		auto const beside = [](int off)
		{
			return Make(1, 1, { Flat(0, 0, 500, 1000, 0), Face({ 500, 0, 0, 1000, 0, 0, 1000, 0, 1000, 500.0 + off, 0, 1000 }) });
		};

		AvPxPlacesMade const one = rounded(beside(1)), two = rounded(beside(2)), four = rounded(beside(4));
		AvPxPlacesMade const oneExactI = Places(beside(1), false), oneExactII = Places(beside(1), true);

		Check(one.parts == 1 && one.places.size() == 1, "a shared edge 1 mm off at one end: one part, one place within rounding");
		Check(oneExactI.parts == 2 && oneExactII.parts == 2, "the same under the exact rules: two parts");
		Check(two.parts == 2, "2 mm off: two parts (over the root of 2)");
		Check(four.parts == 2, "a seam 4 mm off: two parts (a slip of the maker, no rule of lines joins it)");

		// edges that cross at 30 degrees, sharing a corner: the second floor's edge from (500, 0) to (1077, 1000)
		AvPxPlacesMade const crossing = rounded(Make(2, 1, { Flat(0, 0, 500, 1000, 0), Face({ 500, 0, 0, 1100, 0, 0, 1077, 0, 1000 }) }));
		Check(crossing.parts == 2, "edges crossing at 30 degrees, sharing a corner: two parts");

		// two edges 1 mm apart seen from above, a step of 1.5 m: neither rule within rounding
		AvPxPlacesMade const stepped = rounded(Make(1, 1, { Flat(0, 0, 500, 1000, 0), Flat(501, 0, 1000, 1000, -1500) }));
		Check(stepped.parts == 2, "two edges 1 mm apart seen from above with a step of 1.5 m: two parts (not within a cell's step seen from above, nor within the root of 3 in space)");

		// the test itself: a stretch of exactly the unit joins nothing; the roots are the limits
		double const a[6] = { 500, 0, 0, 500, 0, 1000 };
		double const unitLong[6] = { 500, 0, 999, 500, 0, 2000 }, rootTwo[6] = { 501.414, 0, 0, 501.414, -500, 1000 }, overRootTwo[6] = { 501.42, 0, 0, 501.42, -500, 1000 };
		double const inSpace[6] = { 501, 1, 0, 501, 1, 1000 }, overInSpace[6] = { 501.3, 1.3, 0, 501.3, 1.3, 1000 };

		Check(!AvPxPlaces_OneLineWithinRounding(a, unitLong, 1000.0), "a stretch of exactly the unit: no join");
		Check(AvPxPlaces_OneLineWithinRounding(a, rootTwo, 1000.0) && !AvPxPlaces_OneLineWithinRounding(a, overRootTwo, 1000.0), "seen from above: 1.414 mm apart joins, 1.42 does not");
		Check(AvPxPlaces_OneLineWithinRounding(a, inSpace, 0.0) && !AvPxPlaces_OneLineWithinRounding(a, overInSpace, 0.0), "in space (no step allowed seen from above): 1 mm across and 1 mm up (1.414 in space) joins; 1.3 and 1.3 (1.84) does not");
	}

	printf("the places with the walls' cut (water_floor_walls.h): the rows of the design's second piece\n");
	{
		// a level of floors and walls, a slot each in one list as the game's polygons are (a floor's slot has no wall, a wall's no floor), and each cell's list
		// of the slots whose box covers it
		struct Walled
		{
			Level level;
			std::vector<AvPxWallFace> walls;
			std::vector<AvPxPlacesFace> between;   // (the floor and ceiling faces, a slot each as the faces are) and which of them look down
			std::vector<char> looksDown;
		};

		auto const wall = [](std::vector<double> const &corners, bool door)
		{
			AvPxWallFace w;

			w.corners = (int)(corners.size() / 3);
			w.door = door;

			for (int k = 0; k < w.corners && k < kAvPxWallCorners; k++)
			{
				w.x[k] = corners[(size_t)k * 3];
				w.y[k] = corners[(size_t)k * 3 + 1];
				w.z[k] = corners[(size_t)k * 3 + 2];
			}

			return w;
		};
		// an upright wall from (xa, za) to (xb, zb), its foot at y foot and its top at y top (y down)
		auto const upright = [&](double xa, double za, double xb, double zb, double foot, double top, bool door = false)
		{
			return wall({ xa, foot, za, xb, foot, zb, xb, top, zb, xa, top, za }, door);
		};
		auto const make = [](int cellsX, int cellsZ, std::vector<AvPxPlacesFace> const &floors, std::vector<AvPxWallFace> const &walls, std::vector<AvPxPlacesFace> const &overhead = {})
		{
			Walled w;
			std::vector<AvPxPlacesFace> faces = floors;
			std::vector<AvPxPlacesFace> boxes = floors;   // (the near lists: a wall's slot listed by its own box)

			for (AvPxWallFace const &wf : walls)
			{
				AvPxPlacesFace box;

				box.corners = wf.corners;

				for (int k = 0; k < wf.corners; k++)
				{
					box.x[k] = wf.x[k];
					box.y[k] = wf.y[k];
					box.z[k] = wf.z[k];
				}

				faces.push_back(AvPxPlacesFace());
				boxes.push_back(box);
			}

			for (AvPxPlacesFace const &c : overhead)
			{
				faces.push_back(AvPxPlacesFace());
				boxes.push_back(c);
			}

			Level const listed = Make(cellsX, cellsZ, boxes);

			w.level = listed;
			w.level.faces = faces;
			w.walls.assign(floors.size(), AvPxWallFace());
			w.walls.insert(w.walls.end(), walls.begin(), walls.end());
			w.walls.resize(faces.size());

			w.between = floors;
			w.between.resize(floors.size() + walls.size());
			w.between.insert(w.between.end(), overhead.begin(), overhead.end());
			w.looksDown.assign(floors.size() + walls.size(), 0);
			w.looksDown.resize(faces.size(), 1);

			return w;
		};
		auto const cut = [](Walled const &w, int form)
		{
			AvPxPlacesMade base;
			AvPxPlacesWalled walled;
			bool const ok = AvPxPlaces_Make(w.level.map, w.level.faces, w.level.nearFaces, true, &base, true) && AvPxPlaces_CountWithWalls(w.level.map, w.level.faces, w.walls, w.level.nearFaces, base, form, &walled, &w.between, &w.looksDown);

			Check(ok, std::string("  (counted with the walls, form ") + (form == kAvPxPlacesWallsFooted ? "a1)" : (form == kAvPxPlacesWallsEvery ? "a2)" : "a2 up to 100 mm)")));
			return walled;
		};

		// 5. a wall at 45 degrees through six cells, one floor under it: two places in each cell it crosses, the wall on the edge between them, whole
		Walled const diagonal = make(6, 6, { Flat(0, 0, 6000, 6000, 0) }, { upright(0, 0, 6000, 6000, 0, -3000) });

		for (int form = 0; form < 2; form++)
		{
			AvPxPlacesWalled const w = cut(diagonal, form == 1);

			Check(w.places == 42 && w.cellsByPlaces[0] == 30 && w.cellsByPlaces[1] == 6 && w.edgesInCells == 6 && w.edgesWithWall == 6,
				std::string("5. a wall at 45 degrees through six cells: two places in each of the six, the wall on the one edge between them, 42 places in all (form ") + (form ? "a1)" : "a2)"));
		}

		// the same wall one degree off the grid, across one row of six cells
		Walled const slant = make(6, 6, { Flat(0, 0, 6000, 6000, 0) }, { upright(0, 2500, 6000, 2605, 0, -3000) });
		AvPxPlacesWalled const slanted = cut(slant, false);
		Check(slanted.places == 42 && slanted.cellsByPlaces[1] == 6 && slanted.edgesWithWall == 6, "5. the same wall one degree off the grid: two places in each of the six cells it crosses");

		// 6. a wall that ends in the middle of a floor: one place (the halves meet past its end)
		AvPxPlacesWalled const ends = cut(make(1, 1, { Flat(0, 0, 1000, 1000, 0) }, { upright(0, 500, 500, 500, 0, -3000) }), false);
		Check(ends.places == 1 && ends.piecesBefore == 1 && ends.piecesAfter == 2 && ends.feetInAll == 1, "6. a wall that ends in the middle of a floor: cut in two, one place (the water goes round its end)");

		// A WALL ON THE EDGE TWO FLOORS SHARE (the walls' finder says ON A SIDE of both): it cuts neither and blocks the join along it, both forms; 1 mm inside one
		// of them, the same; with no wall the two floors are one place
		std::vector<AvPxPlacesFace> const twoFloors = { Flat(0, 0, 500, 1000, 0), Flat(500, 0, 1000, 1000, 0) };
		Walled const onTheEdge = make(1, 1, twoFloors, { upright(500, 0, 500, 1000, 0, -3000) }), inside = make(1, 1, twoFloors, { upright(501, 0, 501, 1000, 0, -3000) }), noWall = make(1, 1, twoFloors, {});
		Check(cut(onTheEdge, kAvPxPlacesWallsEvery).places == 2 && cut(onTheEdge, kAvPxPlacesWallsFooted).places == 2 && cut(inside, kAvPxPlacesWallsEvery).places == 2 && cut(inside, kAvPxPlacesWallsFooted).places == 2
			&& cut(noWall, kAvPxPlacesWallsFooted).places == 1 && cut(onTheEdge, kAvPxPlacesWallsFooted).feetInAll == 0, "a wall on the edge two floors share, or 1 mm inside one: two places in both forms, cut by nothing; no wall: one");

		// 7. a doorway with a lintel over it: two places, the gap an edge with the lintel over it, both forms
		Walled const doorway = make(1, 1, { Flat(0, 0, 1000, 1000, 0) }, { upright(0, 500, 400, 500, 0, -3000), upright(600, 500, 1000, 500, 0, -3000), upright(400, 500, 600, 500, -2000, -3000) });
		AvPxPlacesWalled const doorA2 = cut(doorway, false), doorA1 = cut(doorway, true);
		Check(doorA2.places == 2 && doorA1.places == 2 && doorA2.edgesWithWall == 1 && doorA1.edgesWithWall == 1, "7. a doorway with a lintel: two places in both forms, the one edge between them with walls on it");

		// 7. a kerb 100 mm high across a floor: two places
		AvPxPlacesWalled const kerb = cut(make(1, 1, { Flat(0, 0, 1000, 1000, 0) }, { upright(0, 500, 1000, 500, 0, -100) }), true);
		Check(kerb.places == 2 && kerb.hang[0] == 1, "7. a kerb 100 mm high across a floor: two places (its foot on the floor)");

		// 7. a wall hung 5 mm over the floor along its whole length: two places under a2, one under a1
		Walled const hung = make(1, 1, { Flat(0, 0, 1000, 1000, 0) }, { upright(0, 500, 1000, 500, -5, -3000) });
		AvPxPlacesWalled const hungA2 = cut(hung, false), hungA1 = cut(hung, true);
		Check(hungA2.places == 2 && hungA1.places == 1 && hungA2.hang[1] == 1, "7. a wall hung 5 mm over the floor: two places under a2 (a lintel over a 5 mm opening), one under a1 (it cuts nothing); its foot counted 5 mm up");

		// 7. a door: its face cuts as a wall's does, so the places are the same whether it is open or shut (its face is the same face)
		AvPxPlacesWalled const door = cut(make(1, 1, { Flat(0, 0, 1000, 1000, 0) }, { upright(0, 500, 1000, 500, 0, -3000, true) }), false);
		Check(door.places == 2 && door.doorFaces == 1 && door.edgesWithDoor == 1 && door.wallFaces == 1, "7. a door across a floor: two places as a wall makes, the door counted apart, the edge with a door on it");

		// THE PRICE OF (a2): a beam whose foot hangs 500 mm over the floor parts it only under (a2); a wall hung 5 mm parts it under (a2) and (a2) up to 100 mm,
		// and is named among the faces a little off their floor
		Walled const beam = make(1, 1, { Flat(0, 0, 1000, 1000, 0) }, { upright(0, 500, 1000, 500, -500, -800) });
		AvPxPlacesWalled const beamA2 = cut(beam, kAvPxPlacesWallsEvery), beamLittle = cut(beam, kAvPxPlacesWallsHangingLittle), beamA1 = cut(beam, kAvPxPlacesWallsFooted);
		Check(beamA2.places == 2 && beamLittle.places == 1 && beamA1.places == 1 && beamA2.facesByHang[3] == 1 && beamA2.hangingLittle.empty(), "a beam hanging 500 mm: two places under a2 alone (its price), one under a2 up to 100 mm and under a1");
		AvPxPlacesWalled const hungLittle = cut(hung, kAvPxPlacesWallsHangingLittle);
		Check(hungLittle.places == 2 && hungLittle.facesByHang[1] == 1 && hungLittle.hangingLittle.size() == 1 && Near(hungLittle.hangingLittle[0][3], 5.0, 1e-9) && hungLittle.partsOutOfRoom == 0,
			"the wall hung 5 mm: two places under a2 up to 100 mm, named among the faces a little off their floor (5 mm), no part out of room");

		// (a3) A HANGING FACE CUTS WHEN IT CLOSES MORE OF THE HEIGHT THAN IT LEAVES OPEN: a wall 2.4 m tall floating 5 mm cuts; a lamp box 0.3 m tall 2.5 m up does not;
		// a lintel 0.5 m tall 2 m up does not by itself, and the doorway under it is kept by the footed walls' line
		Walled const floating = make(1, 1, { Flat(0, 0, 1000, 1000, 0) }, { upright(0, 500, 1000, 500, -5, -2405) });
		AvPxPlacesWalled const floatA3 = cut(floating, kAvPxPlacesWallsCloseMore), floatA1 = cut(floating, kAvPxPlacesWallsFooted);
		Check(floatA3.places == 2 && floatA1.places == 1 && floatA3.hangingCut[0] == 1, "(a3) a wall 2.4 m tall floating 5 mm: it cuts (two places; one under a1), counted among the hanging faces that cut, up to 10 mm");
		AvPxPlacesWalled const lamp = cut(make(1, 1, { Flat(0, 0, 1000, 1000, 0) }, { upright(0, 500, 1000, 500, -2500, -2800) }), kAvPxPlacesWallsCloseMore);
		Check(lamp.places == 1 && lamp.hangingCut[0] + lamp.hangingCut[1] + lamp.hangingCut[2] == 0, "(a3) a lamp box 0.3 m tall hanging 2.5 m up: it does not cut (one place)");
		AvPxPlacesWalled const lintel = cut(make(1, 1, { Flat(0, 0, 1000, 1000, 0) }, { upright(0, 500, 400, 500, 0, -3000), upright(600, 500, 1000, 500, 0, -3000), upright(400, 500, 600, 500, -2000, -2500) }), kAvPxPlacesWallsCloseMore);
		Check(lintel.places == 2 && lintel.edgesWithWall == 1, "(a3) a lintel 0.5 m tall 2 m up over a doorway: it cuts nothing by itself, and the doorway stays one edge with the lintel over it (two places)");

		// (a3) AS TORN: (1) the stack: a wall of ten bands 100 mm tall floating 150 mm cuts as one, a band alone hanging more than it is tall does not;
		// (2) over which floor: a hall's wall 4 m tall standing 3.2 m over a basement, with the slab between, cuts nothing in the basement; nor with no ceiling face
		// under the hall's floor (a cave, a roof drawn from one side): the floor it stands on is between, and asking only the faces that look down would have let it
		std::vector<AvPxWallFace> bands;

		for (int k = 0; k < 10; k++)
		{
			bands.push_back(upright(0, 500, 1000, 500, -150.0 - 100.0 * k, -250.0 - 100.0 * k));
		}

		Walled const banded = make(1, 1, { Flat(0, 0, 1000, 1000, 0) }, bands);
		AvPxPlacesWalled const bandsTorn = cut(banded, kAvPxPlacesWallsCloseMoreStacked), bandsFirst = cut(banded, kAvPxPlacesWallsCloseMore);
		Check(bandsTorn.places == 2 && bandsFirst.places == 1, "(a3) as torn: a wall of ten bands 100 mm tall floating 150 mm cuts as one stack (two places); as first written none of its bands cut (one)");
		AvPxPlacesWalled const oneBand = cut(make(1, 1, { Flat(0, 0, 1000, 1000, 0) }, { bands[0] }), kAvPxPlacesWallsCloseMoreStacked);
		Check(oneBand.places == 1, "(a3) as torn: one band alone, hanging 150 mm and 100 mm tall, does not cut");

		std::vector<AvPxPlacesFace> const storeys = { Flat(0, 0, 1000, 1000, 0), Flat(0, 0, 1000, 1000, -3200) };
		AvPxWallFace const hallWall = upright(0, 500, 1000, 500, -3200, -7200);
		AvPxPlacesWalled const withSlab = cut(make(1, 1, storeys, { hallWall }, { Flat(0, 0, 1000, 1000, -3000) }), kAvPxPlacesWallsCloseMoreStacked);
		AvPxPlacesWalled const slabFirst = cut(make(1, 1, storeys, { hallWall }, { Flat(0, 0, 1000, 1000, -3000) }), kAvPxPlacesWallsCloseMore);
		AvPxPlacesWalled const noCeiling = cut(make(1, 1, storeys, { hallWall }), kAvPxPlacesWallsCloseMoreStacked);
		Check(withSlab.places == 3 && slabFirst.places == 4, "(a3) as torn: the hall's wall cuts the hall (two places) and nothing in the basement under the slab (one): three places; as first written it cut the basement too (four)");
		Check(noCeiling.places == 3 && noCeiling.droppedFaces == 0 && noCeiling.droppedOver == 1 && withSlab.droppedOver == 0,
			"(a3) as torn: the same wall on a floor with no ceiling face under it cuts nothing below (three places); only the faces that look down would have let it cut there (dropped over one piece; not wholly: it still counts over the hall)");

		// THE WORK, COUNTED FIRST: three walls across one cell, each over the floor
		AvPxPlacesWalled const three = cut(make(1, 1, { Flat(0, 0, 1000, 1000, 0) }, { upright(0, 250, 1000, 250, 0, -3000), upright(0, 500, 1000, 500, 0, -3000), upright(0, 750, 1000, 750, 0, -3000) }), false);
		Check(three.feetInAll == 3 && three.mostFeetOnAPiece == 3 && three.work == 7 && three.piecesAfter == 4 && three.places == 4, "the work counted first: three feet on one piece, at most 3 x 4 / 2 + 1 = 7 parts; 4 made, 4 places");
		// THE PLACES' MAKER (AvPxPlaces_MakeField): what it keeps, by the design's rows
		auto const field = [](Walled const &w, long long budget)
		{
			AvPxFieldMade made;
			bool const ok = AvPxPlaces_MakeField(w.level.map, w.level.faces, w.walls, w.between, w.level.nearFaces, budget, &made);

			Check(ok || made.refusedForWork, "  (the field made, or refused for its work)");
			return made;
		};
		long long const plenty = 1000000000LL;

		AvPxFieldMade const meeting = field(noWall, plenty);
		Check(meeting.places.size() == 1 && meeting.parts.size() == 2 && meeting.places[0].partCount == 2 && meeting.joins.size() == 1 && meeting.between.empty() && Near(meeting.places[0].area, 1.0e6, 1e-6)
			&& Near(meeting.joins[0].x0, 500.0, 1e-6) && Near(meeting.joins[0].x1, 500.0, 1e-6), "the field: two floors meeting inside a cell are one place of two parts, the join kept where they meet");

		AvPxFieldMade const onEdge = field(onTheEdge, plenty);
		bool const onEdgeRight = onEdge.places.size() == 2 && onEdge.between.size() == 1 && onEdge.between[0].on.size() == 1 && onEdge.joins.empty() && onEdge.onEdges.size() == 2
			&& Near(onEdge.between[0].x0, 500.0, 1e-6) && Near(onEdge.between[0].x1, 500.0, 1e-6) && Near(fabs(onEdge.between[0].z1 - onEdge.between[0].z0), 1000.0, 1e-6)
			&& Near(onEdge.between[0].on[0].from, 0.0, 1e-3) && Near(onEdge.between[0].on[0].to, 1000.0, 1e-3) && Near(onEdge.between[0].on[0].top, -3000.0, 1e-6) && Near(onEdge.between[0].on[0].foot, 0.0, 1e-6)
			&& onEdge.between[0].on[0].door == -1;
		Check(onEdgeRight, "the field: a wall on two floors' shared edge: two places, one edge between them with the wall on all of it (from 0 to 1000, top 3 m up, foot at the floor), and on a side of each part");

		AvPxFieldMade const across = field(make(1, 1, { Flat(0, 0, 1000, 1000, 0) }, { upright(0, 500, 1000, 500, 0, -3000) }), plenty);
		Check(across.places.size() == 2 && across.between.size() == 1 && across.between[0].on.size() == 1 && Near(across.between[0].z0, 500.0, 1e-6) && Near(across.between[0].z1, 500.0, 1e-6)
			&& Near(fabs(across.between[0].x1 - across.between[0].x0), 1000.0, 1e-6), "the field: a wall across one floor through the cell: two places, the edge between them along the cut");

		AvPxFieldMade const ending = field(make(1, 1, { Flat(0, 0, 1000, 1000, 0) }, { upright(0, 500, 500, 500, 0, -3000) }), plenty);
		Check(ending.places.size() == 1 && ending.parts.size() == 2 && ending.between.empty() && !ending.joins.empty(), "the field: a wall that ends inside a floor: one place of two parts, joined past its end");

		AvPxFieldMade const doorOn = field(make(1, 1, twoFloors, { upright(500, 0, 500, 1000, 0, -3000, true) }), plenty);
		Check(doorOn.between.size() == 1 && doorOn.between[0].on.size() == 1 && doorOn.between[0].on[0].door == 2, "the field: a door's face on an edge: the edge between with the door on it, named by its face (slot 2)");

		// (a wall exactly on the side between two cells is in the high cell's list alone: the cells' lists round a box down, water_map_near.h)
		AvPxFieldMade const onASide = field(make(2, 1, { Flat(0, 0, 2000, 1000, 0) }, { upright(1000, 0, 1000, 1000, 0, -3000) }), plenty);
		bool onASideRight = onASide.places.size() == 2 && onASide.onEdges.size() == 1 && onASide.onEdges[0].part == 1 && Near(onASide.onEdges[0].from, 0.0, 1e-3) && Near(onASide.onEdges[0].to, 1000.0, 1e-3)
			&& Near(onASide.onEdges[0].top, -3000.0, 1e-6) && Near(onASide.onEdges[0].foot, 0.0, 1e-6) && onASide.onEdges[0].door == -1;

		if (onASideRight)
		{
			AvPxWallPiece const &q = onASide.parts[1].poly;
			int const e = onASide.onEdges[0].edge, e1 = (e + 1) % q.n;

			onASideRight = Near(q.x[e], 1000.0, 1e-6) && Near(q.x[e1], 1000.0, 1e-6);
		}

		Check(onASideRight, "the field: a wall on the side between two cells: on the side of the high cell's part that lies on it (x 1000), from 0 to 1000");

		AvPxFieldMade const ledge = field(make(1, 1, { Flat(0, 0, 500, 1000, 0), Flat(500, 0, 1000, 1000, -500) }, { upright(500, 0, 500, 1000, 0, -500) }), plenty);
		Check(ledge.places.size() == 2 && ledge.between.size() == 1 && Near(ledge.between[0].aFrom, 0.0, 1e-6) && Near(ledge.between[0].bFrom, -500.0, 1e-6) && Near(ledge.between[0].bTo, -500.0, 1e-6)
			&& ledge.between[0].on.size() == 1 && Near(ledge.between[0].on[0].top, -500.0, 1e-6) && Near(ledge.between[0].on[0].foot, 0.0, 1e-6) && ledge.onEdges.size() == 1 && ledge.onEdges[0].part == 0,
			"the field: a ledge 500 mm over a floor of the same cell, its riser at the ledge's foot: two places, the edge between with the step (0 and 500 mm up) and the riser on it (on the lower floor's side alone: it is under the ledge)");

		AvPxFieldMade const stack = field(banded, plenty);
		Check(stack.places.size() == 2 && stack.hangingFacesCut == 10, "the field: ten bands 100 mm tall floating 150 mm cut as one stack: two places, ten hanging faces cut");

		AvPxFieldMade const sloping = field(make(1, 1, { Face({ 0, 0, 0, 1000, -100, 0, 1000, -100, 1000, 0, 0, 1000 }) }, { wall({ 0, 0, 500, 1000, -100, 500, 1000, -3000, 500, 0, -3000, 500 }, false) }), plenty);
		Check(sloping.places.size() == 2 && sloping.between.size() == 1 && Near(sloping.parts[0].planeX, -0.1, 1e-9) && Near(sloping.parts[0].planeZ, 0.0, 1e-9) && Near(sloping.parts[0].planeY, 0.0, 1e-6)
			&& Near(sloping.between[0].aFrom, -0.1 * sloping.between[0].x0, 1e-6) && Near(sloping.between[0].aTo, -0.1 * sloping.between[0].x1, 1e-6) && Near(fabs(sloping.between[0].aFrom - sloping.between[0].aTo), 100.0, 1e-6),
			"the field: a floor rising 100 mm over the cell, a wall across it: each part's plane gives the edge's heights (0 and 100 mm up at its two ends)");

		AvPxFieldMade const slopedTop = field(make(1, 1, twoFloors, { wall({ 500, 0, 0, 500, 0, 1000, 500, -3000, 1000, 500, -1000, 0 }, false) }), plenty);
		Check(slopedTop.between.size() == 1 && slopedTop.between[0].on.size() == 1 && Near(slopedTop.between[0].on[0].top, -1000.0, 1e-6),
			"the field: a wall whose top runs from 1 m up to 3 m up over the edge: the top that stands for certain there, 1 m (not its highest corner, 3 m)");

		// THE GUARD'S ONE ROW: sixty walls crossing one floor in one cell, every way: the cut and the join counted first, past the budget, and nothing cut
		std::vector<AvPxWallFace> star;

		for (int k = 0; k < 60; k++)
		{
			double const a = 3.14159265358979323846 * (double)k / 60.0;

			star.push_back(upright(500.0 + 800.0 * cos(a), 500.0 + 800.0 * sin(a), 500.0 - 800.0 * cos(a), 500.0 - 800.0 * sin(a), 0, -3000));
		}

		AvPxFieldMade const hurt = field(make(1, 1, { Flat(0, 0, 1000, 1000, 0) }, star), 1000000LL);
		Check(hurt.refusedForWork && hurt.places.empty() && hurt.parts.empty() && hurt.work > 1000000LL && hurt.workDone == 0,
			"the field: sixty walls crossing one floor in one cell: the work counted before any cut passes the budget, and nothing is made or cut");
	}

	printf("what is not a map\n");
	{
		AvPxPlacesMade made;
		AvPxPlacesMap none;
		std::vector<AvPxPlacesFace> const faces;

		Check(!AvPxPlaces_Make(none, faces, std::vector<std::vector<int> >(), false, &made) && made.places.empty(), "a map of no cells: refused, nothing made");

		AvPxPlacesMap two;

		two.cell = 1000;
		two.cellsX = 2;
		two.cellsZ = 1;
		Check(!AvPxPlaces_Make(two, faces, std::vector<std::vector<int> >(3), false, &made) && !AvPxPlaces_Make(two, faces, std::vector<std::vector<int> >(2), false, nullptr), "lists that are not the map's cells, or nowhere to put what is made: refused");
	}

	printf("%d checks, %d failed\n", checksRun, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
