// card_window.h: A WINDOW OF THE CARD'S PICTURES SENT AGAIN WITHOUT THE REST, AND THE WATER RE-PLACED WHERE A CELL'S PLACES CHANGED. Written 2026-12-29 for the
// AvP port.
//
// WHY. A mover (a door, a lift) is part of the level's geometry, and when it moves the map's maker makes again only the cells it covers (and their border, and
// the cells a changed fall lands on), writing the same lists in place and saying which window changed (avpx_weather_buildup.h AvPxCardWindow). The card then
// sends only those texels (snow_card_draw.cpp), not its whole pictures, and the water it holds goes with the places: a cell whose places changed gives each old
// place's water to the place that now holds that height (AvPxCardMove). Nothing is made or lost, and the card is never read back.
//
// WHAT, each a sum here with its rows in tests/card_window_test.cpp. Nothing of the game is in here.
//   1. AvPxCardWindow_Texels: a window's texels, exactly as the whole picture holds them when sent (snow_card_draw.cpp SendTall): laid from the sheets' lists,
//      a number that may not be sent laid as no cell (card_sent_sound.h), the places' numbers named (water_tall.h).
//   2. AvPxCardWindow_Replace: the water of each move's place given to its new place, all moves at once from the water as it was; a move whose names are not
//      places of the picture is refused and its water kept where it was.
//
// A MOVE AND A WINDOW ARE THE GAME'S, AND STILL NOT TRUSTED (Tao 3): a window off the map or turned round sends nothing; a name that is none, past the picture
// or in an empty row moves nothing.

#ifndef CARD_WINDOW_H
#define CARD_WINDOW_H

#include <math.h>
#include <stddef.h>
#include <stdint.h>

#include <vector>

#include "card_sent_sound.h"
#include "real_numbers.h"   // a number told by its bits: the game is built with /fp:fast, where a comparison with a number that is none says nothing
#include "water_tall.h"

// A window of the map's cells, both ends in (in every sheet's rows)
struct AvPxCardRect
{
	int x0 = 0, z0 = 0, x1 = -1, z1 = -1;
};

// A place's water given to another: each a place's name on the card (its texel's row x kAvPxTallNameAcross + x)
struct AvPxCardMoveOf
{
	float from = -1.0f, to = -1.0f;
};

// THE TEXELS OF A WINDOW: for each sheet in turn, the window's rows top to bottom, each row its cells x0..x1 (numbersACell numbers a texel), exactly as the whole
// picture holds them there when sent: laid from the sheets' lists (filler for a sheet with no list), every cell holding a number that may not be sent laid as no
// cell (noCell), then the places' numbers named (names: which of a cell's numbers are places; fallsToo: the table of neighbours). laid (may be null) adds the
// cells laid as no cell. False, and out empty, for a window off the map or turned round, a filler of another length, or a list not the map's size
inline bool AvPxCardWindow_Texels(std::vector<std::vector<float> const *> const &lists, int cellsX, int cellsZ, int sheets, size_t numbersACell,
	std::vector<float> const &filler, float const *noCell, unsigned names, bool fallsToo, AvPxCardRect const &w, std::vector<float> *out, long long *laid)
{
	if (!out)
	{
		return false;
	}

	out->clear();

	if (!AvPxTall_Fits(cellsX, cellsZ, sheets) || numbersACell < 1u || numbersACell > 4u || filler.size() != numbersACell || !noCell
		|| w.x0 < 0 || w.z0 < 0 || w.x1 < w.x0 || w.z1 < w.z0 || w.x1 >= cellsX || w.z1 >= cellsZ)
	{
		return false;
	}

	size_t const whole = (size_t)cellsX * (size_t)cellsZ * numbersACell;

	for (std::vector<float> const *list : lists)
	{
		if (list && list->size() != whole)
		{
			return false;
		}
	}

	size_t const across = (size_t)(w.x1 - w.x0 + 1), down = (size_t)(w.z1 - w.z0 + 1);

	out->reserve((size_t)sheets * across * down * numbersACell);

	for (int s = 0; s < sheets; s++)
	{
		std::vector<float> const *const list = (size_t)s < lists.size() ? lists[(size_t)s] : nullptr;

		for (int z = w.z0; z <= w.z1; z++)
		{
			for (int x = w.x0; x <= w.x1; x++)
			{
				for (size_t k = 0; k < numbersACell; k++)
				{
					out->push_back(list ? (*list)[((size_t)z * (size_t)cellsX + (size_t)x) * numbersACell + k] : filler[k]);
				}
			}
		}
	}

	long long const laidHere = AvPxSent_LayNoCell(out->data(), out->size() / numbersACell, (int)numbersACell, noCell, nullptr);

	if (laid)
	{
		*laid += laidHere;
	}

	if (names != 0u && !AvPxTall_NameThePlaces(cellsX, cellsZ, sheets, numbersACell, names, out, fallsToo))
	{
		out->clear();
		return false;
	}

	return true;
}

// THE TEXEL OF A NAME (row x kAvPxTallNameAcross + x), when it is a place of the picture: a whole number, inside the picture, in a sheet's rows (not an empty row)
inline bool AvPxCardWindow_TexelOfName(float name, int cellsX, int cellsZ, int sheets, int *x, int *row)
{
	if (!x || !row || !AvPxTall_Fits(cellsX, cellsZ, sheets) || !IsRealNumberFrom(name, 0.0f, 16777215.0f) || name != floorf(name))
	{
		return false;
	}

	long long const whole = (long long)name;
	int const r = (int)(whole / (long long)kAvPxTallNameAcross), c = (int)(whole % (long long)kAvPxTallNameAcross);

	if (c >= cellsX || AvPxTall_SheetOfRow(cellsZ, sheets, r) < 0)
	{
		return false;
	}

	*x = c;
	*row = r;
	return true;
}

// THE WATER RE-PLACED: water is the tall picture's water (one number a texel, mm, the same size as the picture). Each move gives all of `from`'s water to `to`,
// taken all at once from the water as it was, so their order does not matter: a place that gives its water away keeps only what it is given. A move whose from or
// to is no place of the picture is refused (counted in refused) and its water stays where it was; a place given away twice gives it once, to the first move's.
// Water that is no number, or under nothing, moves as none. Nothing is made or lost: the water's sum is the same after
inline void AvPxCardWindow_Replace(std::vector<float> *water, int cellsX, int cellsZ, int sheets, std::vector<AvPxCardMoveOf> const &moves, int *refused)
{
	int bad = 0;

	if (refused)
	{
		*refused = 0;
	}

	if (!water || !AvPxTall_Fits(cellsX, cellsZ, sheets) || water->size() != (size_t)cellsX * (size_t)AvPxTall_Rows(cellsZ, sheets))
	{
		if (refused)
		{
			*refused = (int)moves.size();
		}

		return;
	}

	std::vector<float> const was = *water;
	std::vector<uint8_t> given(was.size(), 0);   // (a place given away once already)

	for (AvPxCardMoveOf const &m : moves)
	{
		int fx = 0, fr = 0, tx = 0, tr = 0;

		if (!AvPxCardWindow_TexelOfName(m.from, cellsX, cellsZ, sheets, &fx, &fr) || !AvPxCardWindow_TexelOfName(m.to, cellsX, cellsZ, sheets, &tx, &tr))
		{
			bad++;
			continue;
		}

		size_t const from = (size_t)fr * (size_t)cellsX + (size_t)fx, to = (size_t)tr * (size_t)cellsX + (size_t)tx;

		if (from == to || given[from])
		{
			continue;
		}

		float const v = was[from];
		float const moved = (IsRealNumber(v) && v > 0.0f) ? v : 0.0f;   // (water that is no number, endless or under nothing moves as none)

		given[from] = 1;
		(*water)[from] = IsRealNumber((*water)[from]) ? (*water)[from] - moved : 0.0f;   // (a giver that held none holds none, a number)
		(*water)[to] += moved;
	}

	if (refused)
	{
		*refused = bad;
	}
}

#endif
