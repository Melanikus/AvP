// water_places_apart.h: WHETHER TWO MAKINGS OF THE WATER'S MAP ARE THE SAME WATER, whatever sheets their floors lie on. Written 2026-12-30 for the AvP port.
//
// WHY. A place of the water's map is a floor of a cell, and its number is sheet x cells + cell. The sheet is only a name: two makings may lay the same floors on
// other sheets, and held number by number they look apart where the water is the same. So the two are held by what the water meets: each cell's floors BY THEIR
// HEIGHTS, and each floor's ways BY THE FLOOR THEY JOIN. A developer's check (the build-up's window check) holds the map laid with a mover's floors after the
// level's own against the same map laid with every floor together.
//
// WHAT, one sum here with its rows in tests/water_places_apart_test.cpp, where a wrong join and a wrong height are planted and must both be found. Nothing of the
// game is in here.

#ifndef WATER_PLACES_APART_H
#define WATER_PLACES_APART_H

#include <math.h>
#include <stddef.h>

#include <vector>

#include "real_numbers.h"

// ONE MAKING'S LISTS, as the card is handed them (avpx_weather_buildup.h AvPxBuildUpCard): a list a sheet, four numbers a cell. cells: has a ground, its share of
// the rain, what it holds, its height; next: the place each side passes to, -1 for none, -(the low place + 2) for a fall; width: each way's share of its side
struct AvPxPlacesLists
{
	std::vector<std::vector<float> > const *cells = nullptr, *next = nullptr, *width = nullptr;
};

struct AvPxPlacesApart
{
	bool held = false;             // false: the lists are not two makings of one map, and nothing was held
	long long places = 0;          // the first making's floors
	long long floorsMissing = 0;   // floors of either making with none of the other's at that height in that cell
	long long floorsOther = 0;     // floors at one height whose rain or hold differ
	long long joinsOther = 0;      // sides that pass to another floor, or to none, or fall where the other joins
	long long widthsOther = 0;     // sides that pass to the same floor through another share of the side
	long long firstCell = -1;      // the first cell anything was found in

	long long All() const { return floorsMissing + floorsOther + joinsOther + widthsOther; }
};

double const kAvPxPlacesSameHeight = 0.5;   // mm (ours): the two makings have each height from the same face; no two floors of a cell lie within 2 mm

namespace AvPxPlacesDetail
{
	inline bool Whole(AvPxPlacesLists const &lists, size_t cells)
	{
		if (!lists.cells || !lists.next || !lists.width || lists.cells->empty() || lists.cells->size() > 8u || lists.next->size() != lists.cells->size() || lists.width->size() != lists.cells->size())
		{
			return false;
		}

		for (size_t s = 0; s < lists.cells->size(); s++)
		{
			if ((*lists.cells)[s].size() != cells * 4u || (*lists.next)[s].size() != cells * 4u || (*lists.width)[s].size() != cells * 4u)
			{
				return false;
			}
		}

		return true;
	}

	inline bool Holds(AvPxPlacesLists const &lists, size_t s, size_t c)
	{
		return (*lists.cells)[s][c * 4u] > 0.5f;
	}

	// the sheet of b's floor at that height in the cell, or -1
	inline int SheetAt(AvPxPlacesLists const &b, size_t c, float height)
	{
		for (size_t s = 0; s < b.cells->size(); s++)
		{
			if (Holds(b, s, c) && fabs((double)(*b.cells)[s][c * 4u + 3u] - (double)height) <= kAvPxPlacesSameHeight)
			{
				return (int)s;
			}
		}

		return -1;
	}

	// what a side of a place comes to, by its number in the table: none (0), a floor joined (1) or a floor fallen to (2), and that floor's cell and height.
	// A number that names no place, or a place with no floor: a join to nothing (3), the same as no other side
	struct Way
	{
		int kind = 0;
		size_t cell = 0;
		float height = 0.0f;
	};

	inline Way WayOf(AvPxPlacesLists const &lists, size_t cells, float number)
	{
		Way way;

		if (IsNaN(number))   // (first: under /fp:fast no comparison is promised to catch one)
		{
			way.kind = 3;
			return way;
		}

		if (number == -1.0f)
		{
			return way;
		}

		bool const fall = number <= -1.5f;
		double const named = fall ? -(double)number - 2.0 : (double)number;

		if (!(named >= 0.0) || !(named < (double)(cells * lists.cells->size())) || named != floor(named))
		{
			way.kind = 3;
			return way;
		}

		size_t const place = (size_t)named;

		way.cell = place % cells;

		if (!Holds(lists, place / cells, way.cell))
		{
			way.kind = 3;
			return way;
		}

		way.kind = fall ? 2 : 1;
		way.height = (*lists.cells)[place / cells][way.cell * 4u + 3u];
		return way;
	}
}

// HOLDS two makings of a map of so many cells against each other
inline AvPxPlacesApart AvPxPlaces_Apart(size_t cells, AvPxPlacesLists const &a, AvPxPlacesLists const &b)
{
	using namespace AvPxPlacesDetail;

	AvPxPlacesApart apart;

	if (cells < 1 || cells > 512u * 512u || !Whole(a, cells) || !Whole(b, cells))
	{
		return apart;
	}

	apart.held = true;

	for (size_t c = 0; c < cells; c++)
	{
		long long const before = apart.All();

		for (size_t s = 0; s < b.cells->size(); s++)
		{
			apart.floorsMissing += (Holds(b, s, c) && SheetAt(a, c, (*b.cells)[s][c * 4u + 3u]) < 0) ? 1 : 0;
		}

		for (size_t s = 0; s < a.cells->size(); s++)
		{
			if (!Holds(a, s, c))
			{
				continue;
			}

			float const *const mine = &(*a.cells)[s][c * 4u];
			int const at = SheetAt(b, c, mine[3]);

			apart.places++;

			if (at < 0)
			{
				apart.floorsMissing++;
				continue;
			}

			float const *const theirs = &(*b.cells)[(size_t)at][c * 4u];

			apart.floorsOther += (mine[1] == theirs[1] && mine[2] == theirs[2]) ? 0 : 1;

			for (size_t side = 0; side < 4u; side++)
			{
				Way const one = WayOf(a, cells, (*a.next)[s][c * 4u + side]), other = WayOf(b, cells, (*b.next)[(size_t)at][c * 4u + side]);
				bool const same = one.kind == other.kind && one.kind != 3
					&& (one.kind == 0 || (one.cell == other.cell && fabs((double)one.height - (double)other.height) <= kAvPxPlacesSameHeight));

				apart.joinsOther += same ? 0 : 1;
				apart.widthsOther += (same && one.kind != 0 && (*a.width)[s][c * 4u + side] != (*b.width)[(size_t)at][c * 4u + side]) ? 1 : 0;
			}
		}

		apart.firstCell = (apart.firstCell < 0 && apart.All() > before) ? (long long)c : apart.firstCell;
	}

	return apart;
}

#endif
