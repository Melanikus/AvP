// The test for avpx/game/weather-water/water_floor_sheets.h: THE WATER'S SHEETS BY FLOORS. What must hold: every floor under a cell with a metre of room
// over it is found, highest first, and the highest is the one the older rule picked alone; floor faces joined edge to edge are one part, and a face that
// would lay its part over itself starts a new one, the same way every time; two parts with floors over one cell never share a sheet; taken by height, the
// sheets come to the tallest stack's own number where another order makes one more; a part past the most sheets is left out and counted; and lists that
// are not what they say (Tao 3: a level makes them) put nothing on a sheet. Written 2026-12-24 for the AvP port. tests/build.ps1 compiles every
// tests/*_test.cpp file by itself and runs it; main() returns a non-zero result if any check failed. It runs none of the game.

#include <math.h>
#include <stdio.h>
#include <time.h>

#include <limits>
#include <string>
#include <vector>

#include "water_floor_sheets.h"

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

static AvPxSheetsOver Over(double y, bool up, int face = 0)
{
	AvPxSheetsOver o;

	o.y = y;
	o.up = up;
	o.face = face;
	return o;
}

// a level square floor face over the cell (x, z) of a map of 1000 mm cells, at the height y
static AvPxSheetsFace Square(int x, int z, int y)
{
	AvPxSheetsFace f;

	f.corners = 4;
	f.x[0] = x * 1000;       f.z[0] = z * 1000;
	f.x[1] = x * 1000 + 1000; f.z[1] = z * 1000;
	f.x[2] = x * 1000 + 1000; f.z[2] = z * 1000 + 1000;
	f.x[3] = x * 1000;       f.z[3] = z * 1000 + 1000;
	f.y[0] = f.y[1] = f.y[2] = f.y[3] = y;
	return f;
}

static AvPxSheetsPlace Place(int cell, int face, double y)
{
	AvPxSheetsPlace p;

	p.cell = cell;
	p.face = face;
	p.y = y;
	return p;
}

int main()
{
	printf("the floors of a cell (y grows down: the first face at 0, floors under it at larger numbers)\n");
	{
		int floors[8] = {};
		bool lowRoom = true, crowded = true;

		std::vector<AvPxSheetsOver> two = { Over(6000.0, true), Over(3000.0, true) };
		Check(AvPxSheets_FloorsOfACell(two, 0.0, floors, 8, &lowRoom, &crowded) == 2 && floors[0] == 1 && floors[1] == 0 && !lowRoom && !crowded,
			"two floors 3 m and 6 m under the first face: both are floors, the higher first (the older rule kept that one and dropped the other)");
		Check(AvPxSheets_FloorsOfACell(two, 0.0, floors, 1) == 1 && floors[0] == 1, "asked for one, the highest: the older rule's own pick");

		std::vector<AvPxSheetsOver> lowCeiling = { Over(3000.0, true), Over(6000.0, true), Over(5500.0, false) };
		Check(AvPxSheets_FloorsOfACell(lowCeiling, 0.0, floors, 8) == 1 && floors[0] == 0, "a ceiling half a metre over the lower floor: it has no room, and is no floor");

		std::vector<AvPxSheetsOver> shelf = { Over(700.0, true), Over(5000.0, true) };
		Check(AvPxSheets_FloorsOfACell(shelf, 0.0, floors, 8, &lowRoom) == 1 && floors[0] == 1 && !lowRoom, "a shelf 700 mm under the first face has no room; the floor 5 m down has (4.3 m to the shelf)");

		std::vector<AvPxSheetsOver> onlyShelf = { Over(700.0, true) };
		Check(AvPxSheets_FloorsOfACell(onlyShelf, 0.0, floors, 8, &lowRoom) == 1 && floors[0] == 0 && lowRoom, "a cell whose one floor has 700 mm of room keeps it by the second look (150 mm), and says so");

		std::vector<AvPxSheetsOver> twoShelves = { Over(900.0, true), Over(300.0, true) };
		Check(AvPxSheets_FloorsOfACell(twoShelves, 0.0, floors, 8, &lowRoom) == 1 && floors[0] == 1 && lowRoom, "two low floors, neither with a metre: the second look keeps the HIGHEST alone, as the older rule did");

		std::vector<AvPxSheetsOver> crawl = { Over(100.0, true) };
		Check(AvPxSheets_FloorsOfACell(crawl, 0.0, floors, 8) == 0, "100 mm under the first face is no floor by either look");

		std::vector<AvPxSheetsOver> seam = { Over(3000.0, true, 7), Over(3001.0, true, 8), Over(-500.0, true), Over(1.0, true) };
		Check(AvPxSheets_FloorsOfACell(seam, 0.0, floors, 8) == 1 && floors[0] == 0, "two faces a millimetre apart are one floor (the first given); a face over the first face, and one at its own height, are none");

		std::vector<AvPxSheetsOver> down = { Over(3000.0, false) };
		Check(AvPxSheets_FloorsOfACell(down, 0.0, floors, 8) == 0, "a face that looks down is no floor");

		std::vector<AvPxSheetsOver> many(65u, Over(3000.0, true));
		Check(AvPxSheets_FloorsOfACell(many, 0.0, floors, 8, nullptr, &crowded) == 0 && crowded, "65 faces over one cell are more than are looked through: no floors, and said");

		std::vector<AvPxSheetsOver> bad = { Over(std::numeric_limits<double>::quiet_NaN(), true), Over(4000.0, true) };
		Check(AvPxSheets_FloorsOfACell(bad, 0.0, floors, 8) == 1 && floors[0] == 1 && AvPxSheets_FloorsOfACell(two, std::numeric_limits<double>::quiet_NaN(), floors, 8) == 0
			&& AvPxSheets_FloorsOfACell(two, 0.0, nullptr, 8) == 0 && AvPxSheets_FloorsOfACell(two, 0.0, floors, 0) == 0, "a height that is no number is no floor; a first face that is none, nowhere to write, or none asked: nothing");
	}

	printf("parts: floor faces joined edge to edge\n");
	{
		// a strip of three squares, and a fourth that touches the strip's end by one corner only
		std::vector<AvPxSheetsFace> faces = { Square(0, 0, 0), Square(1, 0, 0), Square(2, 0, 0), Square(3, 1, 0) };
		std::vector<AvPxSheetsPlace> places = { Place(0, 0, 0.0), Place(1, 1, 0.0), Place(2, 2, 0.0), Place(7, 3, 0.0) };   // (a map 4 by 2: the cell is z x 4 + x)
		AvPxSheetsMade made;

		Check(AvPxSheets_Make(8, faces, places, kAvPxSheetsMost, &made) && made.parts == 2 && made.partOfFace[0] == made.partOfFace[1] && made.partOfFace[1] == made.partOfFace[2]
			&& made.partOfFace[3] != made.partOfFace[0], "three squares in a row are one part; a square that touches by one corner is another");
		Check(made.sheets == 1 && made.sheetOfPlace[0] == 0 && made.sheetOfPlace[3] == 0 && made.tallestStack == 1 && made.cuts == 0 && made.placesLeftOut == 0 && made.placesRefused == 0,
			"both on the one sheet: no cell has two floors");

		// a face with no place of its own still joins the faces beside it; and three faces on one edge are one part
		std::vector<AvPxSheetsFace> bridge = { Square(0, 0, 0), Square(1, 0, 0), Square(2, 0, 0) };
		std::vector<AvPxSheetsPlace> ends = { Place(0, 0, 0.0), Place(2, 2, 0.0) };

		Check(AvPxSheets_Make(3, bridge, ends, kAvPxSheetsMost, &made) && made.parts == 1 && made.sheetOfPlace[0] == 0 && made.sheetOfPlace[1] == 0, "a face that is no cell's floor (too small for a cell's middle) still joins its neighbours into one part");

		AvPxSheetsFace fin = Square(1, 0, 0);   // a third face on the edge between the first two squares, standing off it
		fin.x[2] = 1000; fin.z[2] = 1000; fin.y[2] = -500;
		fin.x[3] = 1000; fin.z[3] = 0; fin.y[3] = -500;
		fin.x[0] = 1000; fin.z[0] = 0; fin.y[0] = 0;
		fin.x[1] = 1000; fin.z[1] = 1000; fin.y[1] = 0;

		std::vector<AvPxSheetsFace> tee = { Square(0, 0, 0), Square(1, 0, 0), fin };

		Check(AvPxSheets_Make(3, tee, ends, kAvPxSheetsMost, &made) && made.partOfFace[0] == made.partOfFace[1] && made.partOfFace[1] == made.partOfFace[2], "three faces on one edge are one part");
	}

	printf("two storeys, and the order of the sheets\n");
	{
		// the lower storey given FIRST: the higher one still takes the first sheet
		std::vector<AvPxSheetsFace> faces = { Square(0, 0, 4000), Square(0, 0, 0) };
		std::vector<AvPxSheetsPlace> places = { Place(0, 0, 4000.0), Place(0, 1, 0.0) };
		AvPxSheetsMade made;

		Check(AvPxSheets_Make(1, faces, places, kAvPxSheetsMost, &made) && made.parts == 2 && made.sheets == 2 && made.sheetOfPlace[1] == 0 && made.sheetOfPlace[0] == 1 && made.tallestStack == 2,
			"two floors over one cell are two parts on two sheets, the higher on the first whatever the order they are given in");

		// FOUR PARTS IN A CHAIN, each over the next at one cell (heights 0, 3, 6 and 9 m), given in the order first, last, second, third. By height they need
		// TWO sheets, the tallest stack's own number; taken in the order given, the first and the last would share a sheet and the third would need a third
		std::vector<AvPxSheetsFace> chain = { Square(0, 0, 0), Square(2, 0, 9000), Square(0, 0, 3000), Square(1, 0, 3000), Square(1, 0, 6000), Square(2, 0, 6000) };
		std::vector<AvPxSheetsPlace> chainPlaces = { Place(0, 0, 0.0), Place(2, 1, 9000.0), Place(0, 2, 3000.0), Place(1, 3, 3000.0), Place(1, 4, 6000.0), Place(2, 5, 6000.0) };

		Check(AvPxSheets_Make(3, chain, chainPlaces, kAvPxSheetsMost, &made) && made.parts == 4 && made.tallestStack == 2 && made.sheets == 2
			&& made.sheetOfPlace[0] == 0 && made.sheetOfPlace[2] == 1 && made.sheetOfPlace[3] == 1 && made.sheetOfPlace[4] == 0 && made.sheetOfPlace[5] == 0 && made.sheetOfPlace[1] == 1,
			"four parts each over the next: by height two sheets, the tallest stack's own number (0, 1, 0, 1 going down), whatever order the level gives them in");

		// a tie in height: the part whose first face comes first in the level takes the lower sheet... two parts at one height never lie over one cell,
		// so a tie shows only in which is asked first: both end on the first sheet
		std::vector<AvPxSheetsFace> level = { Square(0, 0, 0), Square(2, 0, 0) };
		std::vector<AvPxSheetsPlace> levelPlaces = { Place(0, 0, 0.0), Place(2, 1, 0.0) };

		Check(AvPxSheets_Make(3, level, levelPlaces, kAvPxSheetsMost, &made) && made.sheets == 1 && made.parts == 2, "two parts at one height that share no cell are on the one sheet");
	}

	printf("a part that would pass over itself is cut where it first does\n");
	{
		// a ramp: a flat square over cell 0, a sloping one over cell 1 joined to it, and a third joined to the slope's far edge that comes back OVER cell 0,
		// three metres under the first (the faces need only say which edges they share and which cell's floor they are)
		AvPxSheetsFace slope = Square(1, 0, 0), back = Square(1, 0, 1500);

		slope.y[1] = slope.y[2] = 1500;                                  // its far edge (x 2000) is 1.5 m down
		back.x[0] = 2000; back.x[3] = 2000; back.x[1] = 3000; back.x[2] = 3000;   // joined on that edge
		back.y[1] = back.y[2] = 3000;

		std::vector<AvPxSheetsFace> faces = { Square(0, 0, 0), slope, back };
		std::vector<AvPxSheetsPlace> places = { Place(0, 0, 0.0), Place(1, 1, 750.0), Place(0, 2, 3000.0) };
		AvPxSheetsMade made, again;

		Check(AvPxSheets_Make(2, faces, places, kAvPxSheetsMost, &made) && made.parts == 2 && made.cuts == 1 && made.partOfFace[0] == made.partOfFace[1] && made.partOfFace[2] != made.partOfFace[0],
			"the face that comes back over the part's own first cell is not taken in: it starts a part of its own (1 cut)");
		Check(made.sheets == 2 && made.sheetOfPlace[0] == 0 && made.sheetOfPlace[1] == 0 && made.sheetOfPlace[2] == 1, "and lies on the next sheet, under the part it was cut from");
		Check(AvPxSheets_Make(2, faces, places, kAvPxSheetsMost, &again) && again.partOfFace == made.partOfFace && again.sheetOfPlace == made.sheetOfPlace && again.cuts == made.cuts,
			"the same level gives the same parts and sheets twice");
	}

	printf("more floors over a cell than there are sheets\n");
	{
		std::vector<AvPxSheetsFace> faces;
		std::vector<AvPxSheetsPlace> places;

		for (int k = 0; k < 9; k++)
		{
			faces.push_back(Square(0, 0, k * 3000));
			places.push_back(Place(0, k, (double)(k * 3000)));
		}

		AvPxSheetsMade made;
		bool const done = AvPxSheets_Make(1, faces, places, kAvPxSheetsMost, &made);
		bool inOrder = done;

		for (int k = 0; done && k < 8; k++)
		{
			inOrder = inOrder && made.sheetOfPlace[(size_t)k] == k;
		}

		Check(done && inOrder && made.sheets == 8 && made.sheetOfPlace[8] == -1 && made.placesLeftOut == 1 && made.tallestStack == 9,
			"nine floors over one cell and eight sheets: the eight highest take them in order, the lowest is left out and counted");
		Check(AvPxSheets_Make(1, faces, places, 2, &made) && made.sheets == 2 && made.placesLeftOut == 7, "with two sheets allowed, the two highest, and seven left out");
	}

	printf("lists that are not what they say (Tao 3)\n");
	{
		AvPxSheetsFace two, nine = Square(0, 0, 0);

		two.corners = 2;
		nine.corners = 9;

		std::vector<AvPxSheetsFace> faces = { Square(0, 0, 0), two, nine };
		std::vector<AvPxSheetsPlace> places = { Place(0, 0, 0.0), Place(-1, 0, 0.0), Place(4, 0, 0.0), Place(1, 3, 0.0), Place(1, 0, std::numeric_limits<double>::quiet_NaN()), Place(2, 1, 0.0), Place(3, 2, 0.0), Place(1, -1, 0.0) };
		AvPxSheetsMade made;

		Check(AvPxSheets_Make(4, faces, places, kAvPxSheetsMost, &made) && made.placesRefused == 7 && made.sheetOfPlace[0] == 0 && made.parts == 1 && made.partOfFace[1] == -1 && made.partOfFace[2] == -1,
			"a place with a cell under 0 or past the map, a face past the last or under 0, a height that is no number, or on a face of two corners or nine: on no sheet (7 counted); the one good place is");

		bool none = true;

		for (size_t p = 1; p < places.size(); p++)
		{
			none = none && made.sheetOfPlace[p] == -1;
		}

		Check(none, "and none of the seven has a sheet");
		Check(!AvPxSheets_Make(0, faces, places, kAvPxSheetsMost, &made) && !AvPxSheets_Make(4, faces, places, 9, &made) && !AvPxSheets_Make(4, faces, places, 0, &made)
			&& !AvPxSheets_Make(4, faces, places, kAvPxSheetsMost, nullptr) && !AvPxSheets_Make(512 * 512 + 1, faces, places, kAvPxSheetsMost, &made) && made.sheetOfPlace.empty(),
			"a map of no cells or of more than 512 by 512, nine sheets or none allowed, nowhere to write: nothing made");

		// THOUSANDS OF FACES ON ONE EDGE (a level's file can say so): joined as a chain they are one part, made at once. Each joined to every other, 20,000
		// such faces are four hundred million entries and the level's start with them
		std::vector<AvPxSheetsFace> fan;

		for (int k = 0; k < 20000; k++)
		{
			AvPxSheetsFace f;

			f.corners = 3;
			f.x[0] = 0; f.y[0] = 0; f.z[0] = 0;
			f.x[1] = 1000; f.y[1] = 0; f.z[1] = 0;
			f.x[2] = 500; f.y[2] = k; f.z[2] = 1000 + k;
			fan.push_back(f);
		}

		std::vector<AvPxSheetsPlace> fanPlaces = { Place(0, 0, 0.0), Place(1, 19999, 0.0) };
		clock_t const began = clock();
		bool const fanMade = AvPxSheets_Make(4, fan, fanPlaces, kAvPxSheetsMost, &made);
		double const seconds = (double)(clock() - began) / (double)CLOCKS_PER_SEC;
		bool onePart = fanMade;

		for (size_t f = 0; fanMade && f < made.partOfFace.size(); f++)
		{
			onePart = onePart && made.partOfFace[f] == made.partOfFace[0];
		}

		Check(fanMade && onePart && made.parts == 1 && made.sheetOfPlace[0] == 0 && made.sheetOfPlace[1] == 0 && seconds < 5.0, "20,000 faces that all share one edge are one part, made in " + std::to_string(seconds) + " s (under 5)");

		// more places over one cell than are looked through: the 65th is refused
		std::vector<AvPxSheetsPlace> crowd(65u, Place(0, 0, 0.0));

		Check(AvPxSheets_Make(4, faces, crowd, kAvPxSheetsMost, &made) && made.placesRefused == 1, "a 65th place over one cell is refused");
	}

	printf("the first faces keep the first sheet\n");
	{
		// a yard and a room side by side on one slab, the room under a roof: cells 0 and 1 the yard (the slab is their first face), cells 2 and 3 the room
		// (the roof 3 m up is their first face, the slab under it). ONE part for the slab, one for the roof
		std::vector<AvPxSheetsFace> faces = { Square(0, 0, 0), Square(1, 0, 0), Square(2, 0, 0), Square(3, 0, 0), Square(2, 0, -3000), Square(3, 0, -3000) };
		std::vector<AvPxSheetsPlace> places = { Place(0, 0, 0.0), Place(1, 1, 0.0), Place(2, 2, 0.0), Place(3, 3, 0.0), Place(2, 4, -3000.0), Place(3, 5, -3000.0) };
		AvPxSheetsMade byParts, firstFirst;

		places[0].first = places[1].first = places[4].first = places[5].first = true;

		bool const made = AvPxSheets_Make(4, faces, places, kAvPxSheetsMost, &byParts) && AvPxSheets_Make(4, faces, places, kAvPxSheetsMost, &firstFirst, true);

		Check(made && byParts.sheets == 2 && byParts.sheetOfPlace[4] == 0 && byParts.sheetOfPlace[5] == 0 && byParts.sheetOfPlace[0] == 1 && byParts.sheetOfPlace[1] == 1 && byParts.sheetOfPlace[2] == 1,
			"by parts alone the roof takes the first sheet and the whole slab, yard and room, the second: the yard's ground under the sky is on sheet 1");
		Check(made && firstFirst.sheets == 2 && firstFirst.sheetOfPlace[0] == 0 && firstFirst.sheetOfPlace[1] == 0 && firstFirst.sheetOfPlace[4] == 0 && firstFirst.sheetOfPlace[5] == 0
			&& firstFirst.sheetOfPlace[2] == 1 && firstFirst.sheetOfPlace[3] == 1 && firstFirst.parts == 2 && firstFirst.partOfFace[0] == firstFirst.partOfFace[3] && firstFirst.placesLeftOut == 0,
			"with the first faces first, every first face is on sheet 0 (the yard and the roof) and the slab under the roof on sheet 1: today's lay, and the slab is still one part");

		// three floors over the room's cells: the roof, a gallery 1.5 m under it, the slab. The gallery and the slab are two parts under cover: sheets 1 and 2,
		// the higher first, and each is one sheet along its length
		faces.push_back(Square(2, 0, -1500));
		faces.push_back(Square(3, 0, -1500));
		places.push_back(Place(2, 6, -1500.0));
		places.push_back(Place(3, 7, -1500.0));

		AvPxSheetsMade three;

		Check(AvPxSheets_Make(4, faces, places, kAvPxSheetsMost, &three, true) && three.sheets == 3 && three.sheetOfPlace[6] == 1 && three.sheetOfPlace[7] == 1 && three.sheetOfPlace[2] == 2 && three.sheetOfPlace[3] == 2
			&& three.sheetOfPlace[0] == 0 && three.sheetOfPlace[4] == 0 && three.tallestStack == 3,
			"a third floor: the first faces on sheet 0, the gallery under the roof on sheet 1 and the slab under it on sheet 2, each floor on one sheet along its length");

		// a part with no place but first faces takes no sheet from the floors under cover: the cap of sheets is theirs alone. Two sheets allowed: the roof and
		// yard on 0, ONE floor under cover on 1, the second left out and counted
		AvPxSheetsMade capped;

		Check(AvPxSheets_Make(4, faces, places, 2, &capped, true) && capped.sheets == 2 && capped.sheetOfPlace[0] == 0 && capped.sheetOfPlace[4] == 0 && capped.sheetOfPlace[6] == 1 && capped.sheetOfPlace[2] == -1
			&& capped.placesLeftOut == 2, "past the most sheets a floor under cover is left out and counted; a first face never is");

		// two places marked first in one cell: the second is refused, on no sheet
		std::vector<AvPxSheetsPlace> twice = { Place(0, 0, 0.0), Place(0, 4, -3000.0) };
		AvPxSheetsMade refused;

		twice[0].first = twice[1].first = true;

		Check(AvPxSheets_Make(4, faces, twice, kAvPxSheetsMost, &refused, true) && refused.placesRefused == 1 && refused.sheetOfPlace[0] == 0 && refused.sheetOfPlace[1] == -1,
			"a second place marked as its cell's first face is refused: one cell has one first face");

		// not asked for, the mark is not read: the lay is the one by parts
		AvPxSheetsMade plain;

		Check(AvPxSheets_Make(4, faces, places, kAvPxSheetsMost, &plain) && plain.sheetOfPlace[4] == 0 && plain.sheetOfPlace[6] == 1 && plain.sheetOfPlace[0] == 2 && plain.sheetOfPlace[2] == 2 && plain.sheets == 3,
			"without the asking the marks are not read: the roof, the gallery and the slab take sheets 0, 1 and 2 by their heights, the yard with the slab");
	}

	printf("the second grounds first: the cap cuts no cell's ground under cover\n");
	{
		// two cells under one roof (6 m up, their first faces; y grows down). Cell 1 has three floors under it: Q 4 m up (2 m under the roof: its SECOND GROUND,
		// the highest under its first face), P1 3 m up and P2 1 m up; cell 0 has P2 alone (its second ground). P2 is one part across both cells. By height Q, P1, P2 take sheets 1, 2, 3; with
		// three sheets allowed P2 is cut, and cell 0 loses the ground the two-sheet way gave it. Taken second grounds first, Q and P2 are laid first and P1 is cut,
		// a floor that lies under another floor of its own cell
		std::vector<AvPxSheetsFace> const faces = { Square(0, 0, -6000), Square(1, 0, -6000), Square(1, 0, -4000), Square(1, 0, -3000), Square(0, 0, -1000), Square(1, 0, -1000) };
		std::vector<AvPxSheetsPlace> places = { Place(0, 0, -6000.0), Place(1, 1, -6000.0), Place(1, 2, -4000.0), Place(1, 3, -3000.0), Place(0, 4, -1000.0), Place(1, 5, -1000.0) };
		AvPxSheetsMade byHeight, secondsFirst;

		places[0].first = places[1].first = true;
		places[2].second = places[4].second = true;

		bool const made = AvPxSheets_Make(2, faces, places, 3, &byHeight, true) && AvPxSheets_Make(2, faces, places, 3, &secondsFirst, true, true);

		Check(made && byHeight.sheetOfPlace[2] == 1 && byHeight.sheetOfPlace[3] == 2 && byHeight.sheetOfPlace[4] == -1 && byHeight.sheetOfPlace[5] == -1,
			"by height alone, three sheets: Q on 1, P1 on 2, and P2 cut: cell 0's ground under cover is on no sheet");
		Check(made && secondsFirst.sheetOfPlace[0] == 0 && secondsFirst.sheetOfPlace[1] == 0 && secondsFirst.sheetOfPlace[2] == 1 && secondsFirst.sheetOfPlace[4] == 2
			&& secondsFirst.sheetOfPlace[5] == 2 && secondsFirst.sheetOfPlace[3] == -1 && secondsFirst.placesLeftOut == 1,
			"second grounds first: Q on 1 and P2 on 2, whole; P1 is cut, a floor under another floor of its own cell; the first faces on 0");
	}

	printf("the level's own places keep their sheets however the movers stand\n");
	{
		// four cells in a row. The yard (y 0) under the sky in 0 and 1; a roof (y -4000) over a room (y 0) in 2 and 3: the first faces on sheet 0, the room on 1.
		// A shut door's top (y -2500) stands over the yard's cell 1 and in the room's cell 2 under its roof
		std::vector<AvPxSheetsFace> const faces = { Square(0, 0, 0), Square(1, 0, 0), Square(2, 0, 0), Square(3, 0, 0), Square(2, 0, -4000), Square(3, 0, -4000) };
		std::vector<AvPxSheetsPlace> level = { Place(0, 0, 0.0), Place(1, 1, 0.0), Place(2, 4, -4000.0), Place(2, 2, 0.0), Place(3, 5, -4000.0), Place(3, 3, 0.0) };
		AvPxSheetsMade made;
		AvPxSheetsFrozen frozen;

		level[0].first = level[1].first = level[2].first = level[4].first = true;
		level[3].second = level[5].second = true;

		bool const kept = AvPxSheets_Make(4, faces, level, kAvPxSheetsMost, &made, true, true) && AvPxSheets_Freeze(4, level, made, &frozen);

		Check(kept && frozen.sheets == 2 && made.sheetOfPlace[1] == 0 && made.sheetOfPlace[3] == 1, "the level alone: the yard on sheet 0, the room on sheet 1");

		// the door shut: its top is cell 1's first face now, and the yard under it is no first face any more; the room's cell 2 has the top between roof and floor
		std::vector<AvPxSheetsPlace> shut = { Place(0, 0, 0.0), Place(1, 6, -2500.0), Place(1, 1, 0.0), Place(2, 4, -4000.0), Place(2, 7, -2500.0), Place(2, 2, 0.0), Place(3, 5, -4000.0), Place(3, 3, 0.0) };
		std::vector<int> partOfMover = { -1, frozen.parts, -1, -1, frozen.parts, -1, -1, -1 };
		AvPxSheetsWithMovers with;

		shut[0].first = shut[1].first = shut[3].first = shut[6].first = true;

		bool const named = AvPxSheets_NameWithMovers(frozen, shut, partOfMover, kAvPxSheetsMost, &with);

		Check(named && with.sheetOfPlace[0] == 0 && with.sheetOfPlace[2] == 0 && with.sheetOfPlace[3] == 0 && with.sheetOfPlace[5] == 1 && with.sheetOfPlace[6] == 0 && with.sheetOfPlace[7] == 1,
			"the door shut: every place of the level keeps its sheet, the yard's under the door too");
		Check(named && with.sheetOfPlace[1] == 1 && with.sheetOfPlace[4] == 2 && with.sheets == 3 && with.tops == 2 && with.topsLeftOut == 0 && with.notNamed == 0,
			"the door's top takes the lowest sheet past the first that its own cell has free: 1 over the yard, 2 in the room");
		Check(named && with.partOfPlace[1] == frozen.parts && with.partOfPlace[4] == frozen.parts && with.partOfPlace[2] == made.partOfFace[1] && with.partOfPlace[5] == made.partOfFace[2],
			"a top has its mover's part, and the level's places their own");

		// two tops in one cell: highest first, whatever order they are given in
		std::vector<AvPxSheetsPlace> const two = { Place(0, 8, -1000.0), Place(0, 9, -3000.0) };

		Check(AvPxSheets_NameWithMovers(frozen, two, { frozen.parts, frozen.parts + 1 }, kAvPxSheetsMost, &with) && with.sheetOfPlace[0] == 2 && with.sheetOfPlace[1] == 1,
			"two tops over one cell: the higher takes the lower sheet, whatever order they come in");

		// no sheet left: with two sheets in all, the room's cell has both taken by the level
		Check(AvPxSheets_NameWithMovers(frozen, shut, partOfMover, 2, &with) && with.sheetOfPlace[1] == 1 && with.sheetOfPlace[4] == -1 && with.topsLeftOut == 1 && with.sheetOfPlace[5] == 1 && with.sheets == 2,
			"a cell with every sheet taken has none for a top: left out and counted, and the level's own places lose nothing");

		// a place the level alone has not there: on no sheet, counted; a top at a height of the level's is still a top
		std::vector<AvPxSheetsPlace> const strange = { Place(3, 3, -1500.0), Place(3, 9, 0.0) };

		Check(AvPxSheets_NameWithMovers(frozen, strange, { -1, frozen.parts }, kAvPxSheetsMost, &with) && with.sheetOfPlace[0] == -1 && with.notNamed == 1 && with.sheetOfPlace[1] == 2,
			"a floor the level alone has not at that cell and height is on no sheet, and counted");

		// lists that are not what they say (Tao 3)
		std::vector<AvPxSheetsPlace> const wrong = { Place(-1, 0, 0.0), Place(4, 0, 0.0), Place(0, 0, std::numeric_limits<double>::quiet_NaN()) };
		AvPxSheetsFrozen none, tooFewCells = frozen;

		tooFewCells.ofCell.pop_back();

		Check(AvPxSheets_NameWithMovers(frozen, wrong, { frozen.parts, frozen.parts, frozen.parts }, kAvPxSheetsMost, &with) && with.notNamed == 3 && with.tops == 0,
			"a cell off the map or a height that is no number is on no sheet, a mover's too");
		Check(!AvPxSheets_NameWithMovers(none, shut, partOfMover, kAvPxSheetsMost, &with) && !AvPxSheets_NameWithMovers(frozen, shut, { -1 }, kAvPxSheetsMost, &with)
			&& !AvPxSheets_NameWithMovers(tooFewCells, shut, partOfMover, kAvPxSheetsMost, &with) && !AvPxSheets_NameWithMovers(frozen, shut, partOfMover, 1, &with)
			&& !AvPxSheets_NameWithMovers(frozen, shut, partOfMover, kAvPxSheetsMost + 1, &with) && !AvPxSheets_Freeze(4, wrong, made, &none) && !none.made,
			"nothing kept, lists of other lengths, fewer sheets than the level's own or more than the most: refused whole");
	}

	printf("%d checks, %d failed\n", checksRun, checksFailed);
	return checksFailed ? 1 : 0;
}
