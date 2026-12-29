// water_pairs.h: THE ONE RULE OF NEIGHBOURS of the water's field: which place passes water to which. Written 2026-12-29 for the AvP port.
//
// WHY. The water's field is places (a floor's piece in a cell of the map) and a table that says, for each place and each side of its cell, the place it
// passes water to. That table was made by kinds: ground under the sky by one rule, ground under a cover by another, the way in between them by a
// third, the falls under cover by a fourth (water_under_cover.h), so the same floor could pass water or not by which kind its cell happened to be.
// Here there is ONE rule for every pair of places, from the geometry alone:
//
//   TWO PLACES IN CELLS SIDE BY SIDE PASS WATER WHEN THEIR FLOORS MEET ALONG THE CELLS' COMMON SIDE. Each place says which stretches of each side of its
//   cell its floor reaches (in mm along that side, from the cell's low corner). Where a stretch of one overlaps a stretch of the other, they meet, and
//   the length they share is THE WAY'S WIDTH.
//
//   A WALL STOPS THEM where it stands on that side and RISES ABOVE THE HIGHER of the two grounds, with its foot at or under that ground. A face that
//   only spans from the lower ground up to the higher is the step itself (a riser) and stops nothing; a face whose foot hangs over the higher ground (a
//   lintel) leaves the way under it open. The wall's own stretch is taken out of the width; with none left there is no pair.
//
//   BY THEIR HEIGHTS: within ONE CELL OF RISE (the cell's own size: a slope of one in one over the cell) they are a LEVEL PAIR, and water passes both
//   ways. Further apart it is a FALL, from the higher place to the lower. The lower place FILLS BACK up a fall only when its own room reaches the higher
//   floor's height: a pool can rise no higher than its ceiling.
//
//   WHO IS WHOSE PARTNER where floors are stacked: level pairs are made nearest in height first; of two equally near, the one that shares the longer
//   stretch; and only last the order the places were given in, so the same level always gives the same table. A place is in ONE level pair a side at
//   most, and its partner's partner back is the place itself with the same width: what one sends the other gets. A place with no level partner on a
//   side falls onto the HIGHEST lower place it meets there (the first floor under its brink).
//
//   A PLACE CAN BE GIVEN WATER FROM ONE SIDE BY MORE THAN ONE PLACE: its level partner there, and a floor over that partner whose brink is on the same
//   side (a balcony over a doorway). The table says each giver's own way; the most givers of one place on one side are counted, since whatever is sent
//   to the card must name them all.
//
// Heights are in mm with y growing DOWN, as everywhere in the level: the higher of two grounds is the smaller number.
//
// A LEVEL IS OUTSIDE INPUT (Tao 3). A place whose cell is not the map's, or whose ground or room is no number, or whose room is less than none; a
// stretch that is no number, runs backwards or lies past its side's ends; a wall that is no number, in no cell, on no side, whose stretch runs
// backwards or whose top lies under its foot: each is refused ALONE and counted, and the rest is made. A wall on a side at the map's own edge stands
// between no two cells and is passed over. Every list here is sized from a count made first: nothing has a picked most. Nothing of the game is in here, so a test reaches it
// (tests/water_pairs_test.cpp).

#ifndef WATER_PAIRS_H
#define WATER_PAIRS_H

#include <math.h>
#include <stddef.h>
#include <stdint.h>

#include <algorithm>
#include <vector>

#include "real_numbers.h"   // IsRealNumber: a number told to be one by its bits (the game is built with /fp:fast, where no comparison is promised to catch a none)

int const kAvPxPairsSides = 4;           // a cell's four sides, in the table's order: toward +x, -x, +z, -z (a side's opposite is the side with its last bit turned)
int32_t const kAvPxPairsNone = -1;       // no partner on that side

// A STRETCH of one side of a cell that a place's floor reaches: from and to, in mm along the side from the cell's low corner (0 to the cell's size)
struct AvPxPairsStretch
{
	float from = 0.0f, to = 0.0f;
};

// A PLACE: a floor's piece in one cell. Its cell (z x the cells across + x), its ground's height, whether a ceiling stands over it and how much room it
// has under that ceiling, and the stretches of each side of its cell that its floor reaches
struct AvPxPairsPlace
{
	int cell = -1;
	double ground = 0.0;
	bool roofed = false;   // false: open above (its room is endless, and `room` is not read)
	double room = 0.0;     // mm from its ground up to the ceiling over it, when roofed
	std::vector<AvPxPairsStretch> side[kAvPxPairsSides];
};

// A WALL on one side of a cell: the stretch of that side it stands on, the height of its top and of its foot (y down: the top is the smaller number). A
// wall on the side two cells share may be named from either of them
struct AvPxPairsWall
{
	int cell = -1;
	int side = 0;
	float from = 0.0f, to = 0.0f;
	double top = 0.0, foot = 0.0;
};

// THE TABLE: for each place and side (place x 4 + side)
struct AvPxPairsMade
{
	std::vector<int32_t> level;        // its level partner there, or none
	std::vector<int32_t> fallTo;       // the place it falls onto there, or none (never both with a level partner)
	std::vector<float> width;          // the way's width, mm, of whichever of the two it has; 0 with neither
	std::vector<uint8_t> fillsBack;    // 1 when the place it falls onto can fill back up the fall
	long long levelPairs = 0, falls = 0;
	long long stoppedByWall = 0;       // pairs of places that meet along a side and have no way left once the walls are taken out
	long long placesRefused = 0, stretchesRefused = 0, wallsRefused = 0;
	long long placesWithTwoGivers = 0; // places given water from one side by two places or more
	int mostGivers = 0;                // the most givers of one place on one side
	long long tried = 0;               // pairs of places looked at: for each two cells side by side, the places of one times the places of the other
};

// Whether a stretch is one the rule can use: two numbers, running forwards, inside its side's ends
inline bool AvPxPairs_GoodStretch(AvPxPairsStretch const &s, double cellSize)
{
	return IsRealNumber(s.from) && IsRealNumber(s.to) && s.from >= 0.0f && (double)s.to <= cellSize && s.from < s.to;
}

// The stretches list[from .. to) put in order and made one where they touch or overlap, so a length is never counted twice. Gives back where they end
// now (they are fewer or as many). A span that is not the list's own is left alone
inline size_t AvPxPairs_InOrder(std::vector<AvPxPairsStretch> *list, size_t from, size_t to)
{
	if (from > to || to > list->size())
	{
		return from;
	}

	std::sort(list->begin() + (ptrdiff_t)from, list->begin() + (ptrdiff_t)to, [](AvPxPairsStretch const &a, AvPxPairsStretch const &b) { return a.from < b.from || (a.from == b.from && a.to < b.to); });

	size_t kept = from;

	for (size_t i = from; i < to; i++)
	{
		if (kept > from && (*list)[i].from <= (*list)[kept - 1].to)
		{
			(*list)[kept - 1].to = std::max((*list)[kept - 1].to, (*list)[i].to);
		}
		else
		{
			(*list)[kept++] = (*list)[i];
		}
	}

	return kept;
}

// Where the stretches list[aFrom .. aTo) and list[bFrom .. bTo) overlap (each span in order, none of a span touching another of its own)
inline void AvPxPairs_Shared(std::vector<AvPxPairsStretch> const &list, size_t aFrom, size_t aTo, size_t bFrom, size_t bTo, std::vector<AvPxPairsStretch> *shared)
{
	shared->clear();

	if (aTo > list.size() || bTo > list.size())
	{
		return;
	}

	for (size_t i = aFrom, j = bFrom; i < aTo && j < bTo;)
	{
		AvPxPairsStretch both;

		both.from = std::max(list[i].from, list[j].from);
		both.to = std::min(list[i].to, list[j].to);

		if (both.from < both.to)
		{
			shared->push_back(both);
		}

		if (list[i].to < list[j].to)
		{
			i++;
		}
		else
		{
			j++;
		}
	}
}

// A wall's stretch taken out of a list of stretches (what is left of each, on either side of the wall). `left` is only the room to work in
inline void AvPxPairs_TakeOut(std::vector<AvPxPairsStretch> *open, float from, float to, std::vector<AvPxPairsStretch> *left)
{
	left->clear();

	for (AvPxPairsStretch const &s : *open)
	{
		if (to <= s.from || from >= s.to)
		{
			left->push_back(s);
			continue;
		}

		if (s.from < from)
		{
			AvPxPairsStretch before;

			before.from = s.from;
			before.to = from;
			left->push_back(before);
		}

		if (to < s.to)
		{
			AvPxPairsStretch after;

			after.from = to;
			after.to = s.to;
			left->push_back(after);
		}
	}

	open->swap(*left);
}

// THE TABLE MADE. `cellsX` by `cellsZ` cells of `cellSize` mm; the places in any order; the walls in any order. False (and an empty table) only when the
// map itself is none: no cells, a cell size that is no size, or more cells or places than a 32-bit number names
inline bool AvPxPairs_Make(int cellsX, int cellsZ, double cellSize, std::vector<AvPxPairsPlace> const &places, std::vector<AvPxPairsWall> const &walls, AvPxPairsMade *made)
{
	if (!made)
	{
		return false;
	}

	*made = AvPxPairsMade();

	if (cellsX < 1 || cellsZ < 1 || !IsRealNumber(cellSize) || cellSize <= 0.0 || (long long)cellsX * (long long)cellsZ > (long long)INT32_MAX || places.size() > (size_t)INT32_MAX / 4u)
	{
		return false;
	}

	size_t const cells = (size_t)cellsX * (size_t)cellsZ, count = places.size();

	made->level.assign(count * 4u, kAvPxPairsNone);
	made->fallTo.assign(count * 4u, kAvPxPairsNone);
	made->width.assign(count * 4u, 0.0f);
	made->fillsBack.assign(count * 4u, 0);

	// THE DOOR (Tao 3): each place's numbers asked once, here; past it every place is of the map and every number is one. The stretches that pass are
	// counted for each place and side, so one list holds them all
	std::vector<uint8_t> good(count, 0);
	std::vector<size_t> firstOfCell(cells + 1u, 0), reachFrom(count * 4u + 1u, 0);

	for (size_t p = 0; p < count; p++)
	{
		AvPxPairsPlace const &place = places[p];

		if (place.cell < 0 || (size_t)place.cell >= cells || !IsRealNumber(place.ground) || (place.roofed && (!IsRealNumber(place.room) || place.room < 0.0)))
		{
			made->placesRefused++;
			continue;
		}

		good[p] = 1;
		firstOfCell[(size_t)place.cell + 1u]++;

		for (int side = 0; side < kAvPxPairsSides; side++)
		{
			for (AvPxPairsStretch const &s : place.side[side])
			{
				if (AvPxPairs_GoodStretch(s, cellSize))
				{
					reachFrom[p * 4u + (size_t)side + 1u]++;
				}
				else
				{
					made->stretchesRefused++;
				}
			}
		}
	}

	for (size_t slot = 0; slot < count * 4u; slot++)
	{
		reachFrom[slot + 1u] += reachFrom[slot];
	}

	// each place's stretches on each side, in order and made one where they touch: reach[reachFrom[slot] .. reachTo[slot])
	std::vector<AvPxPairsStretch> reach(reachFrom[count * 4u]);
	std::vector<size_t> reachTo(count * 4u, 0);

	for (size_t p = 0; p < count; p++)
	{
		for (int side = 0; side < kAvPxPairsSides; side++)
		{
			size_t const slot = p * 4u + (size_t)side;
			size_t next = reachFrom[slot];

			if (good[p])
			{
				for (AvPxPairsStretch const &s : places[p].side[side])
				{
					if (AvPxPairs_GoodStretch(s, cellSize) && next < reachFrom[slot + 1u])
					{
						reach[next++] = s;
					}
				}
			}

			reachTo[slot] = AvPxPairs_InOrder(&reach, reachFrom[slot], next);
		}
	}

	// the places of each cell, in the order they were given: counted above, so the list is exactly as long as it must be
	for (size_t c = 0; c < cells; c++)
	{
		firstOfCell[c + 1u] += firstOfCell[c];
	}

	std::vector<int32_t> inCell(firstOfCell[cells]);

	{
		std::vector<size_t> next(firstOfCell.begin(), firstOfCell.end() - 1);

		for (size_t p = 0; p < count; p++)
		{
			if (good[p])
			{
				inCell[next[(size_t)places[p].cell]++] = (int32_t)p;
			}
		}
	}

	// THE WALLS, each on the side two cells share, named from the lower of the two cells: toward +x (way 0) or toward +z (way 1). A wall on a side of
	// the map's own edge stands between no two cells and is passed over
	struct OnASide
	{
		float from, to;
		double top, foot;
	};
	std::vector<size_t> firstOfSide(cells * 2u + 1u, 0);
	std::vector<size_t> sideOfWall(walls.size(), cells * 2u);   // (cells x 2: none)

	for (size_t w = 0; w < walls.size(); w++)
	{
		AvPxPairsWall const &wall = walls[w];

		if (wall.cell < 0 || (size_t)wall.cell >= cells || wall.side < 0 || wall.side >= kAvPxPairsSides || !IsRealNumber(wall.from) || !IsRealNumber(wall.to) || wall.from >= wall.to
			|| !IsRealNumber(wall.top) || !IsRealNumber(wall.foot) || wall.top > wall.foot)
		{
			made->wallsRefused++;
			continue;
		}

		size_t const x = (size_t)wall.cell % (size_t)cellsX, z = (size_t)wall.cell / (size_t)cellsX;
		bool const alongZ = wall.side >= 2, toLow = (wall.side & 1) != 0;

		if (toLow ? (alongZ ? z == 0 : x == 0) : (alongZ ? z + 1u >= (size_t)cellsZ : x + 1u >= (size_t)cellsX))
		{
			continue;
		}

		size_t const low = toLow ? (size_t)wall.cell - (alongZ ? (size_t)cellsX : 1u) : (size_t)wall.cell;

		sideOfWall[w] = low * 2u + (alongZ ? 1u : 0u);
		firstOfSide[sideOfWall[w] + 1u]++;
	}

	for (size_t s = 0; s < cells * 2u; s++)
	{
		firstOfSide[s + 1u] += firstOfSide[s];
	}

	std::vector<OnASide> onSide(firstOfSide[cells * 2u]);

	{
		std::vector<size_t> next(firstOfSide.begin(), firstOfSide.end() - 1);

		for (size_t w = 0; w < walls.size(); w++)
		{
			if (sideOfWall[w] < cells * 2u)
			{
				OnASide const one = { walls[w].from, walls[w].to, walls[w].top, walls[w].foot };

				onSide[next[sideOfWall[w]]++] = one;
			}
		}
	}

	// EVERY TWO CELLS SIDE BY SIDE: the places of one against the places of the other
	struct Meeting
	{
		int32_t a, b;      // the place of the lower cell and the place of the cell beyond it
		float width;
		double apart;      // how far their grounds are apart
	};
	std::vector<Meeting> meetings;
	std::vector<AvPxPairsStretch> shared, room;
	std::vector<int32_t> givers(count * 4u, 0);

	for (size_t c = 0; c < cells; c++)
	{
		size_t const x = c % (size_t)cellsX, z = c / (size_t)cellsX;

		for (int way = 0; way < 2; way++)
		{
			if (way == 0 ? x + 1u >= (size_t)cellsX : z + 1u >= (size_t)cellsZ)
			{
				continue;
			}

			size_t const n = way == 0 ? c + 1u : c + (size_t)cellsX;
			int const sideA = way * 2, sideB = way * 2 + 1;

			meetings.clear();
			made->tried += (long long)(firstOfCell[c + 1u] - firstOfCell[c]) * (long long)(firstOfCell[n + 1u] - firstOfCell[n]);

			for (size_t i = firstOfCell[c]; i < firstOfCell[c + 1u]; i++)
			{
				int32_t const a = inCell[i];
				size_t const slotA = (size_t)a * 4u + (size_t)sideA;

				if (reachFrom[slotA] == reachTo[slotA])
				{
					continue;   // its floor reaches nothing of this side
				}

				for (size_t j = firstOfCell[n]; j < firstOfCell[n + 1u]; j++)
				{
					int32_t const b = inCell[j];
					size_t const slotB = (size_t)b * 4u + (size_t)sideB;

					AvPxPairs_Shared(reach, reachFrom[slotA], reachTo[slotA], reachFrom[slotB], reachTo[slotB], &shared);

					if (shared.empty())
					{
						continue;   // their floors do not meet on this side
					}

					// a wall stops them where it rises above the HIGHER ground (the smaller number: y grows down) with its foot at or under it
					double const higher = std::min(places[(size_t)a].ground, places[(size_t)b].ground);

					for (size_t w = firstOfSide[c * 2u + (size_t)way]; w < firstOfSide[c * 2u + (size_t)way + 1u]; w++)
					{
						if (onSide[w].top < higher && onSide[w].foot >= higher)
						{
							AvPxPairs_TakeOut(&shared, onSide[w].from, onSide[w].to, &room);
						}
					}

					float width = 0.0f;

					for (AvPxPairsStretch const &s : shared)
					{
						width += s.to - s.from;
					}

					if (width > 0.0f)
					{
						Meeting const one = { a, b, width, fabs(places[(size_t)a].ground - places[(size_t)b].ground) };

						meetings.push_back(one);
					}
					else
					{
						made->stoppedByWall++;
					}
				}
			}

			// LEVEL PAIRS: nearest in height first; of two as near, the longer stretch shared; only last the order the places were given in
			std::sort(meetings.begin(), meetings.end(), [](Meeting const &m, Meeting const &o)
			{
				return m.apart < o.apart || (m.apart == o.apart && (m.width > o.width || (m.width == o.width && (m.a < o.a || (m.a == o.a && m.b < o.b)))));
			});

			for (Meeting const &m : meetings)
			{
				size_t const slotA = (size_t)m.a * 4u + (size_t)sideA, slotB = (size_t)m.b * 4u + (size_t)sideB;

				if (m.apart <= cellSize && made->level[slotA] == kAvPxPairsNone && made->level[slotB] == kAvPxPairsNone)
				{
					made->level[slotA] = m.b;
					made->level[slotB] = m.a;
					made->width[slotA] = made->width[slotB] = m.width;
					made->levelPairs++;
				}
			}

			// FALLS: a place with no level partner on this side falls onto the HIGHEST lower place it meets there (of two as high, the longer stretch, then
			// the order given). The meetings are looked through from the highest lower ground down, so the first that fits each place is that one
			std::sort(meetings.begin(), meetings.end(), [&places](Meeting const &m, Meeting const &o)
			{
				double const lowM = std::max(places[(size_t)m.a].ground, places[(size_t)m.b].ground), lowO = std::max(places[(size_t)o.a].ground, places[(size_t)o.b].ground);

				return lowM < lowO || (lowM == lowO && (m.width > o.width || (m.width == o.width && (m.a < o.a || (m.a == o.a && m.b < o.b)))));
			});

			for (Meeting const &m : meetings)
			{
				double const groundA = places[(size_t)m.a].ground, groundB = places[(size_t)m.b].ground;

				if (groundA == groundB)
				{
					continue;   // neither is lower: nothing falls
				}

				bool const aIsHigher = groundA < groundB;
				int32_t const high = aIsHigher ? m.a : m.b, low = aIsHigher ? m.b : m.a;
				size_t const slot = (size_t)high * 4u + (size_t)(aIsHigher ? sideA : sideB);

				if (made->level[slot] != kAvPxPairsNone || made->fallTo[slot] != kAvPxPairsNone)
				{
					continue;
				}

				AvPxPairsPlace const &onto = places[(size_t)low];

				made->fallTo[slot] = low;
				made->width[slot] = m.width;
				made->fillsBack[slot] = (!onto.roofed || onto.ground - onto.room <= places[(size_t)high].ground) ? 1 : 0;   // its ceiling stands at or over the brink
				made->falls++;
				givers[(size_t)low * 4u + (size_t)(aIsHigher ? sideB : sideA)]++;
			}
		}
	}

	// THE GIVERS of each place on each side: its level partner there, and every place that falls onto it from there
	for (size_t slot = 0; slot < count * 4u; slot++)
	{
		int const all = givers[slot] + (made->level[slot] != kAvPxPairsNone ? 1 : 0);

		made->mostGivers = std::max(made->mostGivers, all);
		made->placesWithTwoGivers += all >= 2 ? 1 : 0;
	}

	return true;
}

#endif
