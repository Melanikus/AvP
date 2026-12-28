// water_tall.h: THE TALL PICTURE, where every sheet of the water lies. Written 2026-12-24 for the AvP port (the rain and snow proof of concept).
//
// WHY. The water lies on SHEETS: the ground under the sky, the ground under a cover, and (to come) one for every floor stacked over a cell. Each sheet had
// its own set of pictures on the card, and every pass and every reader a "mine" and an "other" picture, run once a sheet: a third sheet in that style is every
// shader written a third time.
//
// WHAT. Each of the card's pictures holds ALL the sheets, one under the other: the map's cells across, and along z the map's cells TIMES the sheets, with ONE
// EMPTY ROW between two sheets. Sheet s lies in rows s x (cellsZ + 1) to s x (cellsZ + 1) + cellsZ - 1. An empty row's cells are no cells: no ground, no
// water, nothing sent; so a read one row past a sheet's edge reads nothing, and two sheets never blend into each other.
//
// A PLACE is numbered in the game as the table of neighbours has always numbered it: sheet x (the cells in a sheet) + z x cellsX + x. Its texel is
// (x, z + the sheet's first row). These are the sums for both ways, for the game (the pictures it sends, the measure's read-back). Every number is checked
// (Tao 3: a level gives the map's size, a table gives a place): what does not fit gives nothing. Nothing of the game is in here.
//
// A PLACE'S NAME ON THE CARD. In the tables SENT to the card (the neighbours, the lips) a place is named by its texel: row x 2048 + x (AvPxTall_NameOfPlace,
// AvPxTall_NameThePlaces, as the pictures are sent). The card's passes take a name apart with one multiplication by 1 over 2048 and a floor, and both are
// exact for every whole number a 32-bit number holds (2048 is a power of two): no pass can take a place for the one beside it, whatever the map's size, and
// none has to work out a sheet to find a neighbour. Named by the game's own number, a pass divided by the cells across (264, say: 1 over it is not exact)
// and then had to find the sheet by seven compares for every neighbour it read. 2048 is at least the most cells a map has across (water_map_side.h), so an
// x never reaches the next row; and a 32-bit number counts by ones only to 16,777,216, so a map whose largest name would pass that is not laid out
// (AvPxTall_Fits). In the default game the largest name is 4102 x 2048 + 511 (512 by 512, eight sheets), half of that.

#ifndef WATER_TALL_H
#define WATER_TALL_H

#include <stddef.h>

#include <vector>

#include "water_map_side.h"   // the capacity, and the side a map is taken with

int const kAvPxTallMostSheets = 8;          // ours: the most sheets one tall picture holds
int const kAvPxTallMostCellsAside = kAvPxMapMostCellsAside;   // a map's cells across or along at most, what the names are made for (water_map_side.h: one
                                                              // number; snow_card_draw.cpp holds it with flood_snow_view.h kFloodSnowMostCellsAside)
int const kAvPxTallNameAcross = 2048;       // a place's name on the card is row x this + x: a power of two, at least the most cells across
long long const kAvPxTallMostName = 16777215;   // the largest whole number a 32-bit number holds with no gap below it: 2^24 - 1

// whether a map of cellsX by cellsZ cells with that many sheets is one this file lays out: each side within the side a map is taken with (water_map_side.h), the
// sheets within the most, and the largest name, its last row's last texel, a whole number a 32-bit number holds exactly
inline bool AvPxTall_Fits(int cellsX, int cellsZ, int sheets)
{
	if (!(cellsX >= 1 && cellsZ >= 1 && cellsX <= AvPxMap_CellsAsideAllowed() && cellsZ <= AvPxMap_CellsAsideAllowed() && sheets >= 1 && sheets <= kAvPxTallMostSheets))
	{
		return false;
	}

	long long const rows = (long long)cellsZ * (long long)sheets + (long long)(sheets - 1);

	return (rows - 1) * (long long)kAvPxTallNameAcross + (long long)(cellsX - 1) <= kAvPxTallMostName;
}

// THE TALL PICTURE'S ROWS: every sheet's, and an empty row between each two. 0 for a map that does not fit
inline int AvPxTall_Rows(int cellsZ, int sheets)
{
	return AvPxTall_Fits(1, cellsZ, sheets) ? cellsZ * sheets + (sheets - 1) : 0;
}

// the first row of a sheet; -1 for a sheet that is none
inline int AvPxTall_FirstRow(int cellsZ, int sheets, int sheet)
{
	return (AvPxTall_Fits(1, cellsZ, sheets) && sheet >= 0 && sheet < sheets) ? sheet * (cellsZ + 1) : -1;
}

// THE WAVES' SHEETS FOR A STEP (snowCardWaves.psh Sheet): the waves bodies make lie on one sheet's water, the player's (sheetNow), and the card keeps the
// sheet of the last step TAKEN (sheetStepped): a change waits until a waves step runs with it, so a frame that takes no step, or two changes before a step,
// still compare the water the waves were last made on with the newest. now: the first row of the sheet they lie on (the first sheet's, 0, when the card
// does not hold the player's; held says which); was: the first row to compare with, now's when nothing changed; changed: the step compares the two water a
// texel at a time; restart: the stepped sheet is no longer the card's, nothing to compare, the waves start again at rest. Before the waves are started
// nothing is compared: they are made at rest on the sheet now
struct AvPxTallWavesSheets
{
	float now = 0.0f, was = 0.0f;
	bool held = false, changed = false, restart = false;
};

inline AvPxTallWavesSheets AvPxTall_WavesSheetsForAStep(int cellsZ, int sheets, int sheetNow, int sheetStepped, bool started)
{
	AvPxTallWavesSheets s;
	int const nowRow = AvPxTall_FirstRow(cellsZ, sheets, sheetNow);
	int const effective = nowRow >= 0 ? sheetNow : 0;
	int const steppedRow = AvPxTall_FirstRow(cellsZ, sheets, sheetStepped);

	s.held = nowRow >= 0;
	s.now = nowRow >= 0 ? (float)nowRow : 0.0f;
	s.restart = started && effective != sheetStepped && steppedRow < 0;
	s.changed = started && !s.restart && effective != sheetStepped;
	s.was = s.changed ? (float)steppedRow : s.now;
	return s;
}

// THE SHEETS A CARD CAN HOLD: how many of a map's sheets, the first ones, fit one under the other (with their empty rows) in a picture mostRows tall at most,
// the card's own most (the device says it: D3DCAPS9 MaxTextureHeight). K sheets take K x (cellsZ + 1) - 1 rows. 0 when not even the first fits, or the map
// or the count of sheets is none this file lays out. No taller picture is ever made: the sheets past these are left out, and the caller counts them
inline int AvPxTall_SheetsThatFit(int cellsZ, int sheets, int mostRows)
{
	if (!AvPxTall_Fits(1, cellsZ, sheets) || mostRows < cellsZ)
	{
		return 0;
	}

	long long const fit = ((long long)mostRows + 1) / ((long long)cellsZ + 1);   // (in 64 bits: the most a number holds, plus one, is no harm)

	return fit < (long long)sheets ? (int)fit : sheets;
}

// THE SHEET A ROW BELONGS TO; -1 for an empty row or a row off the picture
inline int AvPxTall_SheetOfRow(int cellsZ, int sheets, int row)
{
	if (!AvPxTall_Fits(1, cellsZ, sheets) || row < 0 || row >= AvPxTall_Rows(cellsZ, sheets))
	{
		return -1;
	}

	return (row % (cellsZ + 1)) < cellsZ ? row / (cellsZ + 1) : -1;
}

// THE TEXEL OF A PLACE. False, and nothing written, for a place that is none
inline bool AvPxTall_TexelOfPlace(int cellsX, int cellsZ, int sheets, long long place, int *x, int *row)
{
	if (!AvPxTall_Fits(cellsX, cellsZ, sheets) || !x || !row)
	{
		return false;
	}

	long long const inASheet = (long long)cellsX * (long long)cellsZ;

	if (place < 0 || place >= inASheet * (long long)sheets)
	{
		return false;
	}

	int const sheet = (int)(place / inASheet);
	long long const cell = place % inASheet;

	*x = (int)(cell % cellsX);
	*row = (int)(cell / cellsX) + sheet * (cellsZ + 1);
	return true;
}

// THE PLACE OF A TEXEL; -1 for a texel in an empty row or off the picture
inline long long AvPxTall_PlaceOfTexel(int cellsX, int cellsZ, int sheets, int x, int row)
{
	int const sheet = AvPxTall_SheetOfRow(cellsZ, sheets, row);

	if (!AvPxTall_Fits(cellsX, cellsZ, sheets) || sheet < 0 || x < 0 || x >= cellsX)
	{
		return -1;
	}

	return (long long)sheet * (long long)cellsX * (long long)cellsZ + (long long)(row - sheet * (cellsZ + 1)) * (long long)cellsX + (long long)x;
}

// A PLACE'S NAME ON THE CARD (the top of this file): its texel's row x kAvPxTallNameAcross + x. -1 for a place that is none
inline float AvPxTall_NameOfPlace(int cellsX, int cellsZ, int sheets, long long place)
{
	int x = 0, row = 0;

	return AvPxTall_TexelOfPlace(cellsX, cellsZ, sheets, place, &x, &row) ? (float)(row * kAvPxTallNameAcross + x) : -1.0f;
}

// A LIST'S PLACES MADE NAMES, where it stands (a tall picture's numbers, or one sheet's, about to be sent): numbersACell numbers a cell; which: bit k set when
// a cell's k-th number is a place's number (a number not marked is left as it is: a lip's hold in mm). A number under 0 stays none; a number that is no whole
// place of this map (past the last sheet, not a number at all) becomes none: the table is the game's own, and still not trusted. False, and nothing changed,
// for a map that does not fit or a list that is not whole cells.
// fallsToo: the list is the table of neighbours, where a number under -1 is A FALL OF ITS OWN, written -(place + 2) (water_under_cover.h MORE FALLS THAN A
// FOOT HAS SIDES): it is sent as -(the place's name + 2), the same mark on the name (snowCard.fxh A SLOT OF THE TABLE). In any other list such a number is none
inline bool AvPxTall_NameThePlaces(int cellsX, int cellsZ, int sheets, size_t numbersACell, unsigned which, std::vector<float> *numbers, bool fallsToo = false)
{
	if (!numbers || !AvPxTall_Fits(cellsX, cellsZ, sheets) || numbersACell < 1u || numbersACell > 4u || (numbers->size() % numbersACell) != 0u)
	{
		return false;
	}

	float const places = (float)((long long)cellsX * (long long)cellsZ * (long long)sheets);   // (at most 2,097,152: a whole number a float holds)

	for (size_t i = 0; i < numbers->size(); i++)
	{
		if ((which >> (i % numbersACell)) & 1u)
		{
			float const number = (*numbers)[i];
			bool const aFall = fallsToo && number <= -2.0f;
			float const placed = aFall ? -(number + 2.0f) : number;
			// (asked this way round, a number that is none is no place)
			bool const aPlace = placed >= 0.0f && placed < places;
			float const name = aPlace ? AvPxTall_NameOfPlace(cellsX, cellsZ, sheets, (long long)(placed + 0.5f)) : -1.0f;

			(*numbers)[i] = (aFall && name >= 0.0f) ? -(name + 2.0f) : name;
		}
	}

	return true;
}

// A TALL PICTURE'S NUMBERS, EVERY CELL THE SAME: numbersACell numbers a texel, each texel holding `filler`'s (what an EMPTY ROW keeps: a cell that is no cell).
// False, and the picture left empty, for a map that does not fit or a filler of another length
inline bool AvPxTall_Start(int cellsX, int cellsZ, int sheets, std::vector<float> const &filler, std::vector<float> *tall)
{
	if (!tall)
	{
		return false;
	}

	tall->clear();

	if (!AvPxTall_Fits(cellsX, cellsZ, sheets) || filler.empty() || filler.size() > 4u)
	{
		return false;
	}

	size_t const texels = (size_t)cellsX * (size_t)AvPxTall_Rows(cellsZ, sheets);

	tall->resize(texels * filler.size());

	for (size_t t = 0; t < texels; t++)
	{
		for (size_t k = 0; k < filler.size(); k++)
		{
			(*tall)[t * filler.size() + k] = filler[k];
		}
	}

	return true;
}

// ONE SHEET'S NUMBERS LAID INTO A TALL PICTURE's (numbersACell a cell, the sheet's cells in their own order: z x cellsX + x). False, and nothing changed, when
// the sheet is none, or either list is not the size its map says
inline bool AvPxTall_Lay(std::vector<float> const &sheetsNumbers, int cellsX, int cellsZ, int sheets, int sheet, size_t numbersACell, std::vector<float> *tall)
{
	int const first = AvPxTall_FirstRow(cellsZ, sheets, sheet);

	if (!tall || first < 0 || !AvPxTall_Fits(cellsX, cellsZ, sheets) || numbersACell < 1u || numbersACell > 4u
		|| sheetsNumbers.size() != (size_t)cellsX * (size_t)cellsZ * numbersACell || tall->size() != (size_t)cellsX * (size_t)AvPxTall_Rows(cellsZ, sheets) * numbersACell)
	{
		return false;
	}

	size_t const before = (size_t)first * (size_t)cellsX * numbersACell;

	for (size_t i = 0; i < sheetsNumbers.size(); i++)
	{
		(*tall)[before + i] = sheetsNumbers[i];
	}

	return true;
}

// AND ONE SHEET'S TAKEN BACK OUT (the developer's measure reads a tall picture back and asks for each sheet's). False, and the list left empty, as above
inline bool AvPxTall_Take(std::vector<float> const &tall, int cellsX, int cellsZ, int sheets, int sheet, size_t numbersACell, std::vector<float> *sheetsNumbers)
{
	int const first = AvPxTall_FirstRow(cellsZ, sheets, sheet);

	if (!sheetsNumbers)
	{
		return false;
	}

	sheetsNumbers->clear();

	if (first < 0 || !AvPxTall_Fits(cellsX, cellsZ, sheets) || numbersACell < 1u || numbersACell > 4u || tall.size() != (size_t)cellsX * (size_t)AvPxTall_Rows(cellsZ, sheets) * numbersACell)
	{
		return false;
	}

	size_t const before = (size_t)first * (size_t)cellsX * numbersACell, count = (size_t)cellsX * (size_t)cellsZ * numbersACell;

	sheetsNumbers->assign(tall.begin() + (ptrdiff_t)before, tall.begin() + (ptrdiff_t)(before + count));
	return true;
}

#endif
