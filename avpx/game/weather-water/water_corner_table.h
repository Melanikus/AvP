// water_corner_table.h: THE CORNER TABLE: the four cells round a place, found once. Written 2026-12-24 for the AvP port (the rain and snow proof of concept).
//
// WHY. The drawing blends the water of the four cells round a place. On one sheet those are the four texels round it. But the water lies on SHEETS (the
// ground under the sky, the ground under a cover: water_tall.h), and where two sheets meet (a doorway, a deck's edge) the cell beside a place is on the
// OTHER sheet, and behind a wall's end there is a cell that belongs to the place's water and is no neighbour of it at all. Which cell lies beside which is
// what the table of neighbours knows (water_under_cover.h: the place each place's water passes to on each of its four sides). Asked of that table in a
// shader it is three reads deep for every corner; so it is asked HERE, once, at the level's start, and written down.
//
// WHAT. For each place and each QUARTER of its cell (toward -x or +x, toward -z or +z: the quarter a reader stands in), three more cells:
//   - THE ONE TOWARD x: the place's partner on that side. With none (a wall), the one found THE LONG WAY ROUND THE CORNER: the partner toward z, its partner
//     toward x, and that one's partner back toward the place's own row. It lies where the missing partner would, reached round the wall's end;
//   - THE ONE TOWARD z: the same, the other way about;
//   - THE DIAGONAL, by BOTH orders: the x partner's partner toward z, and the z partner's partner toward x. Mostly one cell; where sheets part round a
//     corner, two.
// Every one of them lies at a place in plan the reader knows already (beside the place, or across its corner). What it does not know is the SHEET. So a
// quarter is told in one whole number, AvPxCorner_Code: for x and for z a sheet (or none) and whether it was found the long way, and for the diagonal two
// sheets (or none). Under 2^18, so a 32-bit number holds it exactly, and a shader takes it apart by powers of two. A place's four quarters are four numbers:
// one texel.
// The rule is the one worked through on numbers at a doorway's jamb before this was written (a room wider than its door: the lines beside the jamb stand
// 1.1 and 2.4 mm apart without the long way, and 0.000 with it); tests/water_corner_table_test.cpp runs those six cells through the table.
//
// THE TABLE OF NEIGHBOURS IS READ, NOT TRUSTED (Tao 3: a level makes it): a partner must be a whole place of the map and lie SIDE BY SIDE with the place it
// is a partner of, on the side asked (on any sheet). One that does not is no partner, and is counted. And every line a reader crosses reads one height
// only because its two sides find the SAME cells: that rests on each pair naming the other back (A's partner toward +x is B, and B's toward -x is A). A
// pair that names one way only is still followed (the table is the level's water's, and says where water passes), and counted, so a step at such a place
// can be traced. Nothing of the game is in here.

#ifndef WATER_CORNER_TABLE_H
#define WATER_CORNER_TABLE_H

#include <stddef.h>
#include <vector>

#include "water_map_side.h"   // the capacity, and the side a map is taken with

int const kAvPxCornerMostSheets = 8;          // ours: as the tall picture's (water_tall.h kAvPxTallMostSheets)
int const kAvPxCornerMostCellsAside = kAvPxMapMostCellsAside;   // the capacity (water_map_side.h), as the tall picture's

// ONE QUARTER'S CORNERS: for each, the sheet its cell is on, or -1 for none
struct AvPxCornerQuarter
{
	int towardX = -1, towardZ = -1;            // the cell toward x, the cell toward z
	bool xTheLongWay = false, zTheLongWay = false;   // found round the corner, not as a partner
	int diagonalByX = -1, diagonalByZ = -1;    // the diagonal: the x partner's partner toward z, and the z partner's partner toward x
};

// A QUARTER AS ONE WHOLE NUMBER: (x's sheet + 1) + 16 x (x the long way) + 32 x (z's sheet + 1) + 512 x (z the long way) + 1024 x (the first diagonal's
// sheet + 1) + 16384 x (the second's + 1). A sheet that is none, or no sheet at all (under -1, 8 or more), is written none. At most 140,056
inline float AvPxCorner_Code(AvPxCornerQuarter const &q)
{
	auto const part = [](int sheet) { return (sheet >= 0 && sheet < kAvPxCornerMostSheets) ? sheet + 1 : 0; };
	int const x = part(q.towardX), z = part(q.towardZ);

	return (float)(x + ((x > 0 && q.xTheLongWay) ? 16 : 0) + 32 * z + ((z > 0 && q.zTheLongWay) ? 512 : 0) + 1024 * part(q.diagonalByX) + 16384 * part(q.diagonalByZ));
}

// AND TAKEN APART AGAIN, as a shader does it (a division by a power of two and a floor, each exact). False, and a quarter with no corners, for a number
// that is no code: not whole, under 0, past the largest, or a sheet past the last
inline bool AvPxCorner_OfCode(float code, AvPxCornerQuarter *q)
{
	if (!q)
	{
		return false;
	}

	*q = AvPxCornerQuarter();

	if (!(code >= 0.0f) || !(code < 262144.0f) || code != (float)(int)code)
	{
		return false;
	}

	int const whole = (int)code;
	int const x = whole % 16, xLong = (whole / 16) % 2, z = (whole / 32) % 16, zLong = (whole / 512) % 2, byX = (whole / 1024) % 16, byZ = whole / 16384;

	if (x > kAvPxCornerMostSheets || z > kAvPxCornerMostSheets || byX > kAvPxCornerMostSheets || byZ > kAvPxCornerMostSheets || (x == 0 && xLong) || (z == 0 && zLong))
	{
		return false;
	}

	q->towardX = x - 1;
	q->towardZ = z - 1;
	q->xTheLongWay = xLong != 0;
	q->zTheLongWay = zLong != 0;
	q->diagonalByX = byX - 1;
	q->diagonalByZ = byZ - 1;
	return true;
}

// what making a table found, for the log
struct AvPxCornerCounts
{
	long long places = 0;            // places with any partner at all
	long long acrossSheets = 0;      // quarters with a corner on another sheet than the place's
	long long theLongWay = 0;        // quarters with a corner found the long way round
	long long twoDiagonals = 0;      // quarters whose diagonal is two cells
	long long notBeside = 0;         // partners the table of neighbours names that are no place (no number at all among them), or do not lie beside: taken for none
	long long oneWay = 0;            // partners that do not name the place back on the opposite side: followed, and counted
};

// THE PARTNER OF A PLACE ON ONE SIDE (0 toward +x, 1 toward -x, 2 toward +z, 3 toward -z), by the table of neighbours (four numbers a place, a place's number
// sheet x the cells in a sheet + z x cellsX + x; under 0 for none). -1 for none, and for one that is no whole place of the map or does not lie side by side
// with the place on that side (*notBeside counts those when given)
inline long long AvPxCorner_Partner(int cellsX, int cellsZ, int sheets, std::vector<float> const &neighbours, long long place, int side, long long *notBeside = nullptr)
{
	long long const inASheet = (long long)cellsX * (long long)cellsZ, places = inASheet * (long long)sheets;

	if (place < 0 || place >= places || side < 0 || side > 3 || neighbours.size() != (size_t)places * 4u)
	{
		return -1;
	}

	float const named = neighbours[(size_t)place * 4u + (size_t)side];

	if (named < 0.0f)   // none
	{
		return -1;
	}

	if (!(named >= 0.0f))   // (asked this way round: a number that is none. A table that holds one is wrong: counted with the bad partners)
	{
		if (notBeside)
		{
			(*notBeside)++;
		}

		return -1;
	}

	static int const stepX[4] = { 1, -1, 0, 0 }, stepZ[4] = { 0, 0, 1, -1 };
	long long const cell = place % inASheet, x = cell % cellsX + stepX[side], z = cell / cellsX + stepZ[side];
	long long const partner = named < (float)places ? (long long)named : -1;
	bool const whole = partner >= 0 && (float)partner == named;

	if (!whole || x < 0 || x >= cellsX || z < 0 || z >= cellsZ || partner % inASheet != z * cellsX + x)
	{
		if (notBeside)
		{
			(*notBeside)++;
		}

		return -1;
	}

	return partner;
}

// ONE QUARTER OF ONE PLACE (plusX, plusZ: the quarter toward +x, toward +z): the top of this file
inline AvPxCornerQuarter AvPxCorner_Quarter(int cellsX, int cellsZ, int sheets, std::vector<float> const &neighbours, long long place, bool plusX, bool plusZ, long long *notBeside = nullptr)
{
	long long const inASheet = (long long)cellsX * (long long)cellsZ;
	int const toX = plusX ? 0 : 1, toZ = plusZ ? 2 : 3, backX = plusX ? 1 : 0, backZ = plusZ ? 3 : 2;
	auto const partner = [&](long long from, int side) { return from < 0 ? -1LL : AvPxCorner_Partner(cellsX, cellsZ, sheets, neighbours, from, side, notBeside); };
	auto const sheetOf = [&](long long p) { return p < 0 ? -1 : (int)(p / inASheet); };
	long long const x = partner(place, toX), z = partner(place, toZ);
	long long const byX = partner(x, toZ), byZ = partner(z, toX);
	AvPxCornerQuarter q;

	// (the long way round: only for a side with no partner, through the diagonal the OTHER side leads to, and back toward the place's own row or column)
	long long const xLong = x < 0 ? partner(byZ, backZ) : -1, zLong = z < 0 ? partner(byX, backX) : -1;

	q.towardX = sheetOf(x >= 0 ? x : xLong);
	q.xTheLongWay = x < 0 && xLong >= 0;
	q.towardZ = sheetOf(z >= 0 ? z : zLong);
	q.zTheLongWay = z < 0 && zLong >= 0;
	q.diagonalByX = sheetOf(byX);
	q.diagonalByZ = sheetOf(byZ);
	return q;
}

// THE WHOLE TABLE: four codes a place (the quarter toward -x and -z, toward +x and -z, toward -x and +z, toward +x and +z), in the places' own order, so it
// is laid into a tall picture as any other list of a sheet's cells is (water_tall.h). False, and the table left empty, for a map or a table of neighbours
// that is not the size said, or a map past the most
inline bool AvPxCorner_Make(int cellsX, int cellsZ, int sheets, std::vector<float> const &neighbours, std::vector<float> *codes, AvPxCornerCounts *counts = nullptr)
{
	if (!codes)
	{
		return false;
	}

	codes->clear();

	if (counts)
	{
		*counts = AvPxCornerCounts();
	}

	if (cellsX < 1 || cellsZ < 1 || cellsX > AvPxMap_CellsAsideAllowed() || cellsZ > AvPxMap_CellsAsideAllowed() || sheets < 1 || sheets > kAvPxCornerMostSheets
		|| neighbours.size() != (size_t)cellsX * (size_t)cellsZ * (size_t)sheets * 4u)
	{
		return false;
	}

	long long const inASheet = (long long)cellsX * (long long)cellsZ, places = inASheet * (long long)sheets;
	AvPxCornerCounts found;

	codes->assign((size_t)places * 4u, 0.0f);

	for (long long place = 0; place < places; place++)
	{
		int const sheet = (int)(place / inASheet);
		bool any = false;

		for (int quarter = 0; quarter < 4; quarter++)
		{
			// (the bad partners are counted once a place, by its first quarter's own two sides and not again by every path that passes them)
			AvPxCornerQuarter const q = AvPxCorner_Quarter(cellsX, cellsZ, sheets, neighbours, place, (quarter & 1) != 0, (quarter & 2) != 0, nullptr);

			(*codes)[(size_t)place * 4u + (size_t)quarter] = AvPxCorner_Code(q);
			any = any || q.towardX >= 0 || q.towardZ >= 0;
			found.acrossSheets += ((q.towardX >= 0 && q.towardX != sheet) || (q.towardZ >= 0 && q.towardZ != sheet) || (q.diagonalByX >= 0 && q.diagonalByX != sheet)
				|| (q.diagonalByZ >= 0 && q.diagonalByZ != sheet)) ? 1 : 0;
			found.theLongWay += (q.xTheLongWay || q.zTheLongWay) ? 1 : 0;
			found.twoDiagonals += (q.diagonalByX >= 0 && q.diagonalByZ >= 0 && q.diagonalByX != q.diagonalByZ) ? 1 : 0;
		}

		for (int side = 0; side < 4; side++)
		{
			static int const opposite[4] = { 1, 0, 3, 2 };
			long long const partner = AvPxCorner_Partner(cellsX, cellsZ, sheets, neighbours, place, side, &found.notBeside);

			found.oneWay += (partner >= 0 && AvPxCorner_Partner(cellsX, cellsZ, sheets, neighbours, partner, opposite[side]) != place) ? 1 : 0;
		}

		found.places += any ? 1 : 0;
	}

	if (counts)
	{
		*counts = found;
	}

	return true;
}

#endif
