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
