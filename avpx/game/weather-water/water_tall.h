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
// A PLACE is numbered as the table of neighbours has always numbered it: sheet x (the cells in a sheet) + z x cellsX + x. Its texel is (x, z + the sheet's
// first row). These are the sums for both ways, for the game (the pictures it sends, the measure's read-back) and, written again in the shaders' own
// language, for the card's passes (snowCard.fxh). Every number is checked (Tao 3: a level gives the map's size, a table gives a place): what does not fit
// gives nothing. Nothing of the game is in here.

#ifndef WATER_TALL_H
#define WATER_TALL_H

#include <stddef.h>

#include <vector>

int const kAvPxTallMostSheets = 8;          // ours: the most sheets one tall picture holds
int const kAvPxTallMostCellsAside = 4096;   // ours: a map's cells across or along at most (far past any map the game makes)

// whether a map of cellsX by cellsZ cells with that many sheets is one this file lays out
inline bool AvPxTall_Fits(int cellsX, int cellsZ, int sheets)
{
	return cellsX >= 1 && cellsZ >= 1 && cellsX <= kAvPxTallMostCellsAside && cellsZ <= kAvPxTallMostCellsAside && sheets >= 1 && sheets <= kAvPxTallMostSheets;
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
