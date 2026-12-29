// water_pairs.h: THE ONE RULE OF NEIGHBOURS of the water's field: which place passes water to which. Written 2026-12-29 for the AvP port.
//
// WHY. The water's field is places (a floor's piece in a cell of the map) and a table that says which place passes water to which. That table was
// made by kinds: ground under the sky by one rule, ground under a cover by another, the way in between them by a third, the falls under cover by a
// fourth (water_under_cover.h), so the same floor could pass water or not by which kind its cell happened to be. Here there is ONE rule for every two
// places, from the geometry alone.
//
//   WHERE TWO FLOORS MEET. Each place says which stretches of each side of its cell its floor reaches (in mm along that side, from the cell's low
//   corner). Seen from above, a stretch of one place may lie along the stretches of several places of the cell beyond: floors stacked over one
//   another, rooms side by side. So a side is taken A PIECE AT A TIME (cut wherever a stretch or a wall begins or ends), and on each piece each place
//   has ONE place across it:
//     the nearest in height of those within ONE CELL OF RISE of it (the cell's own size: its floor goes on there, by a step up or down; of two as
//     near, the lower, since water runs down);
//     with none so near, the highest of those under it (the first floor under its brink).
//   Places further over it than a cell of rise are not its to choose: it is theirs, where their fall lands. TWO PLACES HAVE A WAY where either is the
//   other's place across. So a storey passes to its own storey and never through the floor to the one under it, and a corridor passes to each of two
//   rooms that open on it side by side.
//
//   THE CREST of a way is the height water must reach to pass. On a piece with no wall it is the higher of the two grounds. A WALL standing there (its
//   foot at or under that height, its top over it) lifts the crest to the wall's top, and so does a wall standing on that one, as far as they go. So a
//   kerb, a door's sill and a parapet are weirs: the way is there, and water passes once it stands over them. A face that only spans from the lower
//   ground up to the higher is the step itself (a riser) and lifts nothing; a face whose foot hangs over the water (a lintel) leaves the way under
//   it open.
//
//   WALLS SHUT A PIECE when they leave no opening: when the crest they lift it to is at or over THE TOP OF THE OPENING, which is the lower of the two
//   places' ceilings. A ceiling that is not over the higher ground is no measure of the opening and is left out (a fall may land on a floor whose
//   ceiling is under the brink: the way is there, one way for ever). Under open sky on both sides there is no top, and every wall is a weir.
//
//   A WAY'S CREST is the lowest of its open pieces', and ITS WIDTH the length of the pieces at that crest. (A kerb beside a gap: the way is the gap.
//   Once the water stands over the kerb too this is too narrow; it is right for when the water first passes, which is what decides where it goes.)
//   EACH WAY SAYS WHO CAN SEND OVER IT: each end whose room reaches the crest (a place open above reaches any height; one under a ceiling, up to it).
//   The higher place always can. The lower can only when its ceiling is at or over the crest: a pool can rise no higher than its ceiling.
//
//   LEVEL OR FALL: a way between grounds within one cell of rise is LEVEL; further apart it is a FALL.
//
// THE LIST OF WAYS IS THE TRUTH. What walks the field (water_reach.h) reads the list.
//
// THE FOUR SLOTS are the card's table as it is today: one partner for each place on each side of its cell. They are made from the list, and they
// may not hold it all:
//   LEVEL PAIRS first: nearest in height first; of two as near, the wider way; only last the order the places were given in, so the same level
//   always gives the same table. A place is in ONE level pair a side, and its partner's partner back is the place itself.
//   EVERY OTHER WAY goes into ONE slot: the higher place's, which then PASSES TO the lower (a fall; and where a place's near partner was taken by
//   another, a short fall of less than a cell: tests/water_pairs_test.cpp, row 6b); where the higher place's slot is taken, into the lower place's,
//   which then names the higher (two rooms at a corridor's own height: the second room's slot names the corridor, row 10).
//   A WAY THAT FITS NO SLOT IS COUNTED (ways left out), with the most ways of one place on one side, and the most ways that end at one place's
//   side while held in the other place's slot (its landings). With none left out the four slots hold the field; with any, the card's table must
//   become a list. The count decides, level by level.
//   WHAT THE SLOTS LEAVE OUT ARE WAYS, AND THAT IS ALL THIS SAYS. A place in one level pair a side still passes water there; a way left out is one the
//   card's table cannot name. Whether any water is lost by it on a real level is not told here: the counts and a run with both tables tell it.
// NOTHING OF THE CARD READS THE CREST YET: until the piece that sends this table to the card, the card's table is the older one.
//
// Heights are in mm with y growing DOWN, as everywhere in the level: the higher of two grounds is the smaller number, and so is a ceiling over a floor.
//
// A LEVEL IS OUTSIDE INPUT (Tao 3). A place whose cell is not the map's, or whose ground or room is no number, or whose room is less than none; a
// stretch that is no number, runs backwards or lies past its side's ends; a wall that is no number, in no cell, on no side, whose stretch runs
// backwards or whose top lies under its foot: each is refused ALONE and counted, and the rest is made. A wall on a side at the map's own edge stands
// between no two cells and is passed over. Every list here is as long as the places, the stretches and the walls given need, counted first: nothing
// is as long as the map, and nothing has a picked most. Nothing of the game is in here, so a test reaches it (tests/water_pairs_test.cpp).
//
// THE WORK IS COUNTED BEFORE IT IS DONE. On a level as levels are, the making is near to a step a place. A level built to hurt can stack many floors
// in two cells side by side, each reaching the side in many stretches, with many walls between: the making is then the pieces of that side times the
// places that reach it, times those places and the walls again. So, once the places and walls are in their order and before any side is cut, the work of
// every side is added up from its own counts (AvPxPairsMade::work says the sum), and when it passes THE BUDGET THE CALLER GIVES, NOTHING is made: false,
// with the sum and the refusal said. The budget is no figure of this rule's: it is the level loader's one bound of work, given in. The count is in
// steps, never in time, so the same level is taken or refused on every machine. It is an upper count: what the making then does is never more.

#ifndef WATER_PAIRS_H
#define WATER_PAIRS_H

#include <math.h>
#include <stddef.h>
#include <stdint.h>

#include <algorithm>
#include <vector>

#include "real_numbers.h"   // IsRealNumber: a number told to be one by its bits (the game is built with /fp:fast, where no comparison is promised to catch a none)

int const kAvPxPairsSides = 4;           // a cell's four sides, in the table's order: toward +x, -x, +z, -z (a side's opposite is the side with its last bit turned)
int32_t const kAvPxPairsNone = -1;       // no place, no way
double const kAvPxPairsUnit = 1.0;       // mm: the level's own unit (its corners are whole mm). A wall whose foot hangs less than this over where the water stands, stands there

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

// A WAY between two places in cells side by side
struct AvPxPairsWay
{
	int32_t a = kAvPxPairsNone, b = kAvPxPairsNone;   // a: the place in the cell nearer the map's low corner; b: the place in the cell beyond it
	uint8_t alongZ = 0;             // 0: b's cell is the next toward +x (the way is on a's side +x and b's side -x); 1: the next toward +z
	uint8_t level = 0;              // 1: their grounds are within one cell of rise; 0: a fall
	uint8_t fromA = 0, fromB = 0;   // 1: that place's room reaches the crest, so water can pass from it
	float width = 0.0f;             // mm: the length of its pieces at the crest
	double crest = 0.0;             // the height water must reach to pass
};

// WHAT IS MADE: the list of ways, and the four slots (place x 4 + side)
struct AvPxPairsMade
{
	std::vector<AvPxPairsWay> ways;    // every way: in the order of a's cell, then toward +x before toward +z, then a, then b, as the places were given

	std::vector<int32_t> level;        // the slot's level partner, or none
	std::vector<int32_t> passTo;       // the place the slot passes to when it has no level partner (a fall; or the higher place, where that one's slot was taken), or none
	std::vector<int32_t> wayOf;        // which of `ways` the slot holds (its width, its crest, who can send), or none

	long long levelPairs = 0;          // ways held in both places' slots
	long long falls = 0;               // ways held in the higher place's slot
	long long heldByLower = 0;         // ways held in the slot of the place that is not the higher (the higher place's slot was taken)
	long long waysLeftOut = 0;         // ways that fit no slot: over 0, the four slots do not hold the field
	long long shutByWalls = 0;         // two places each other's place across with no piece left open
	long long waysOverAWall = 0;       // ways whose crest is a wall's top (kerbs, sills, parapets)
	long long placesRefused = 0, stretchesRefused = 0, wallsRefused = 0;
	int mostWays = 0;                  // the most ways of one place on one side
	long long sidesWithTwoWays = 0;    // places' sides with two ways or more
	int mostLandings = 0;              // the most ways that end at one place's side while held in the other place's slot
	long long mostWallsOnASide = 0;    // the most walls standing between two cells
	long long piecesAsked = 0;         // pieces of sides looked at, each once for every place that reaches it (what the making costs)
	long long work = 0;                // THE WORK COUNTED FIRST: the steps the making may take at most, from the sides' own counts
	long long workDone = 0;            // the steps it then took (never more than the work counted)
	bool refusedForWork = false;       // the work counted passed the budget given: nothing was made
};

// Two counts added, and two multiplied, held at the largest number there is: a count made from a level's own numbers must not wrap round to a small one
inline long long AvPxPairs_Plus(long long a, long long b)
{
	return (a < 0 || b < 0 || a > INT64_MAX - b) ? INT64_MAX : a + b;
}

inline long long AvPxPairs_Times(long long a, long long b)
{
	return (a < 0 || b < 0) ? INT64_MAX : ((a == 0 || b == 0) ? 0 : (a > INT64_MAX / b ? INT64_MAX : a * b));
}

// Whether a stretch is one the rule can use: two numbers, running forwards, inside its side's ends
inline bool AvPxPairs_GoodStretch(AvPxPairsStretch const &s, double cellSize)
{
	return IsRealNumber(s.from) && IsRealNumber(s.to) && s.from >= 0.0f && (double)s.to <= cellSize && s.from < s.to;
}

// Whether a place's room reaches a height: open above it reaches any; under a ceiling, up to the ceiling
inline bool AvPxPairs_RoomReaches(AvPxPairsPlace const &place, double height)
{
	return !place.roofed || place.ground - place.room <= height;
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

// THE PLACE ACROSS: of the places `across` (each a place's number) the one a place at `ground` passes to on a piece. The nearest in height of those
// within a cell of rise (of two as near, the lower; then the first given); with none so near, the highest of those under it; else none
inline int32_t AvPxPairs_Across(double ground, double cellSize, std::vector<AvPxPairsPlace> const &places, std::vector<int32_t> const &across)
{
	int32_t nearest = kAvPxPairsNone, under = kAvPxPairsNone;   // (not "near": the Windows headers make that word nothing)
	double nearApart = 0.0, nearDown = 0.0, underGround = 0.0;

	for (int32_t const q : across)
	{
		if (q < 0 || (size_t)q >= places.size())
		{
			continue;
		}

		double const down = places[(size_t)q].ground - ground, apart = fabs(down);   // (down: how far under this place the other lies)

		if (apart <= cellSize)
		{
			if (nearest == kAvPxPairsNone || apart < nearApart || (apart == nearApart && down > nearDown))
			{
				nearest = q;
				nearApart = apart;
				nearDown = down;
			}
		}
		else if (down > 0.0 && (under == kAvPxPairsNone || places[(size_t)q].ground < underGround))
		{
			under = q;
			underGround = places[(size_t)q].ground;
		}
	}

	return nearest != kAvPxPairsNone ? nearest : under;
}

// THE TABLE MADE. `cellsX` by `cellsZ` cells of `cellSize` mm; the places in any order; the walls in any order; `workBudget` the most steps the making
// may take (the level loader's one bound of work). False (and nothing made) when the map itself is none (no cells, a cell size that is no size, or more
// cells, places or ways than a 32-bit number names), and when the work counted passes the budget (made->refusedForWork, with made->work the count)
inline bool AvPxPairs_Make(int cellsX, int cellsZ, double cellSize, std::vector<AvPxPairsPlace> const &places, std::vector<AvPxPairsWall> const &walls, long long workBudget, AvPxPairsMade *made)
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

	long long const cells = (long long)cellsX * (long long)cellsZ;
	size_t const count = places.size();

	made->level.assign(count * 4u, kAvPxPairsNone);
	made->passTo.assign(count * 4u, kAvPxPairsNone);
	made->wayOf.assign(count * 4u, kAvPxPairsNone);

	// THE DOOR (Tao 3): each place's numbers asked once, here; past it every place is of the map and every number is one. The stretches that pass are
	// counted for each place and side, so one list holds them all
	std::vector<uint8_t> good(count, 0);
	std::vector<size_t> reachFrom(count * 4u + 1u, 0);
	size_t goodPlaces = 0;

	for (size_t p = 0; p < count; p++)
	{
		AvPxPairsPlace const &place = places[p];

		if (place.cell < 0 || (long long)place.cell >= cells || !IsRealNumber(place.ground) || (place.roofed && (!IsRealNumber(place.room) || place.room < 0.0)))
		{
			made->placesRefused++;
			continue;
		}

		good[p] = 1;
		goodPlaces++;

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

	// THE PLACES BY CELL: the good places in the order of their cells (in a cell, as they were given), and each cell that holds any with where its
	// places begin. As long as the places, never as the map
	std::vector<int32_t> byCell;

	byCell.reserve(goodPlaces);

	for (size_t p = 0; p < count; p++)
	{
		if (good[p])
		{
			byCell.push_back((int32_t)p);
		}
	}

	std::sort(byCell.begin(), byCell.end(), [&places](int32_t p, int32_t q) { return places[(size_t)p].cell < places[(size_t)q].cell || (places[(size_t)p].cell == places[(size_t)q].cell && p < q); });

	std::vector<int32_t> heldCell;      // the cells that hold places, in order
	std::vector<size_t> heldFrom;       // where each one's places begin in byCell, and at the end where the last one's end

	for (size_t i = 0; i < byCell.size(); i++)
	{
		if (i == 0 || places[(size_t)byCell[i]].cell != places[(size_t)byCell[i - 1]].cell)
		{
			heldCell.push_back(places[(size_t)byCell[i]].cell);
			heldFrom.push_back(i);
		}
	}

	heldFrom.push_back(byCell.size());

	// THE WALLS, each on the side two cells share, named from the cell nearer the map's low corner: that cell x 2, + 1 when the side is toward +z. In
	// the order of that name, and on one side from the lowest foot up, which is the order the crest's climb asks them in
	struct OnASide
	{
		long long name;
		float from, to;
		double top, foot;
	};
	std::vector<OnASide> onSide;

	{
		size_t between = 0;

		for (int pass = 0; pass < 2; pass++)   // (counted, then laid)
		{
			for (AvPxPairsWall const &wall : walls)
			{
				if (wall.cell < 0 || (long long)wall.cell >= cells || wall.side < 0 || wall.side >= kAvPxPairsSides || !IsRealNumber(wall.from) || !IsRealNumber(wall.to) || wall.from >= wall.to
					|| !IsRealNumber(wall.top) || !IsRealNumber(wall.foot) || wall.top > wall.foot)
				{
					made->wallsRefused += pass == 0 ? 1 : 0;
					continue;
				}

				int const x = wall.cell % cellsX, z = wall.cell / cellsX;
				bool const alongZ = wall.side >= 2, toLow = (wall.side & 1) != 0;

				if (toLow ? (alongZ ? z == 0 : x == 0) : (alongZ ? z + 1 >= cellsZ : x + 1 >= cellsX))
				{
					continue;   // (the map's own edge)
				}

				if (pass == 0)
				{
					between++;
				}
				else if (onSide.size() < between)
				{
					long long const low = (long long)wall.cell - (toLow ? (alongZ ? (long long)cellsX : 1ll) : 0ll);
					OnASide const one = { low * 2ll + (alongZ ? 1ll : 0ll), wall.from, wall.to, wall.top, wall.foot };

					onSide.push_back(one);
				}
			}

			if (pass == 0)
			{
				onSide.reserve(between);
			}
		}
	}

	std::sort(onSide.begin(), onSide.end(), [](OnASide const &w, OnASide const &o)
	{
		if (w.name != o.name) { return w.name < o.name; }
		if (w.foot != o.foot) { return w.foot > o.foot; }
		if (w.top != o.top) { return w.top < o.top; }
		if (w.from != o.from) { return w.from < o.from; }
		return w.to < o.to;
	});

	// THE WORK, COUNTED BEFORE ANY SIDE IS CUT (the top of this file). For each two cells side by side that both hold places: the places of each that
	// reach the side (n of them in all) and their stretches there, and the side's walls (w). The side has at most one piece fewer than the ends of those
	// stretches and walls. Each piece asks each place whether it reaches it (n), each place that does asks the places across for its one (n x n at most),
	// and each two so chosen ask the walls (n x w at most): pieces x n x (1 + n + w) steps
	{
		long long work = 0;

		for (size_t held = 0; held < heldCell.size(); held++)
		{
			int const c = heldCell[held], x = c % cellsX, z = c / cellsX;

			for (int way = 0; way < 2; way++)
			{
				if (way == 0 ? x + 1 >= cellsX : z + 1 >= cellsZ)
				{
					continue;
				}

				int const n = way == 0 ? c + 1 : c + cellsX;
				size_t const beyond = (size_t)(std::lower_bound(heldCell.begin() + (ptrdiff_t)held, heldCell.end(), n) - heldCell.begin());

				if (beyond >= heldCell.size() || heldCell[beyond] != n)
				{
					continue;
				}

				long long reaching[2] = { 0, 0 }, ends = 0;

				for (int end = 0; end < 2; end++)
				{
					size_t const of = end == 0 ? held : beyond;

					for (size_t i = heldFrom[of]; i < heldFrom[of + 1u]; i++)
					{
						size_t const slot = (size_t)byCell[i] * 4u + (size_t)(way * 2 + end);

						reaching[end] += reachFrom[slot] < reachTo[slot] ? 1 : 0;
						ends = AvPxPairs_Plus(ends, 2ll * (long long)(reachTo[slot] - reachFrom[slot]));
					}
				}

				if (reaching[0] == 0 || reaching[1] == 0)
				{
					continue;   // (no place of one of the two reaches the side: nothing is cut there)
				}

				long long const sideName = (long long)c * 2ll + (long long)way;
				OnASide const probe = { sideName, 0.0f, 0.0f, 0.0, 0.0 };
				size_t at = (size_t)(std::lower_bound(onSide.begin(), onSide.end(), probe, [](OnASide const &w, OnASide const &o) { return w.name < o.name; }) - onSide.begin());
				long long wallsHere = 0;

				for (; at < onSide.size() && onSide[at].name == sideName; at++)
				{
					wallsHere++;
				}

				long long const n2 = reaching[0] + reaching[1], piecesMost = AvPxPairs_Plus(ends, 2ll * wallsHere) - 1;

				work = AvPxPairs_Plus(work, AvPxPairs_Times(AvPxPairs_Times(piecesMost, n2), AvPxPairs_Plus(1 + n2, wallsHere)));
			}
		}

		made->work = work;

		if (work > workBudget)
		{
			long long const refusedPlaces = made->placesRefused, refusedStretches = made->stretchesRefused, refusedWalls = made->wallsRefused;

			*made = AvPxPairsMade();
			made->work = work;
			made->refusedForWork = true;
			made->placesRefused = refusedPlaces;
			made->stretchesRefused = refusedStretches;
			made->wallsRefused = refusedWalls;
			return false;   // (nothing is made: a level whose table would cost more than the loader's bound has no table)
		}
	}

	// what one side's work is done in: lists that grow to the busiest side's need and are used again for the next
	struct Piece
	{
		int32_t low, beyond;   // two places, one of each cell, either of them the other's place across on this piece
		float from, to;
	};
	std::vector<Piece> pieces;
	std::vector<float> cuts;
	std::vector<int32_t> onA, onB, overA, overB;   // the two cells' places that reach this side at all, and those that reach the piece in hand
	std::vector<size_t> atA, atB;                  // each such place's stretch in hand
	std::vector<size_t> order;
	std::vector<int32_t> waysOn(count * 4u, 0), landings(count * 4u, 0);

	// EVERY TWO CELLS SIDE BY SIDE that both hold places
	for (size_t held = 0; held < heldCell.size(); held++)
	{
		int const c = heldCell[held], x = c % cellsX, z = c / cellsX;

		for (int way = 0; way < 2; way++)
		{
			if (way == 0 ? x + 1 >= cellsX : z + 1 >= cellsZ)
			{
				continue;
			}

			int const n = way == 0 ? c + 1 : c + cellsX;
			size_t const beyond = (size_t)(std::lower_bound(heldCell.begin() + (ptrdiff_t)held, heldCell.end(), n) - heldCell.begin());

			if (beyond >= heldCell.size() || heldCell[beyond] != n)
			{
				continue;   // no place in the cell beyond
			}

			int const sideA = way * 2, sideB = way * 2 + 1;

			onA.clear();
			onB.clear();

			for (size_t i = heldFrom[held]; i < heldFrom[held + 1u]; i++)
			{
				size_t const slot = (size_t)byCell[i] * 4u + (size_t)sideA;

				if (reachFrom[slot] < reachTo[slot])
				{
					onA.push_back(byCell[i]);
				}
			}

			for (size_t i = heldFrom[beyond]; i < heldFrom[beyond + 1u]; i++)
			{
				size_t const slot = (size_t)byCell[i] * 4u + (size_t)sideB;

				if (reachFrom[slot] < reachTo[slot])
				{
					onB.push_back(byCell[i]);
				}
			}

			if (onA.empty() || onB.empty())
			{
				continue;
			}

			// this side's walls
			long long const sideName = (long long)c * 2ll + (long long)way;
			OnASide const probe = { sideName, 0.0f, 0.0f, 0.0, 0.0 };
			size_t const wallsFrom = (size_t)(std::lower_bound(onSide.begin(), onSide.end(), probe, [](OnASide const &w, OnASide const &o) { return w.name < o.name; }) - onSide.begin());
			size_t wallsTo = wallsFrom;

			while (wallsTo < onSide.size() && onSide[wallsTo].name == sideName)
			{
				wallsTo++;
			}

			made->mostWallsOnASide = std::max(made->mostWallsOnASide, (long long)(wallsTo - wallsFrom));

			// THE PIECES: the side cut wherever a stretch or a wall begins or ends, so over one piece nothing changes
			cuts.clear();
			atA.clear();
			atB.clear();

			for (int32_t const a : onA)
			{
				size_t const slot = (size_t)a * 4u + (size_t)sideA;

				atA.push_back(reachFrom[slot]);

				for (size_t s = reachFrom[slot]; s < reachTo[slot]; s++)
				{
					cuts.push_back(reach[s].from);
					cuts.push_back(reach[s].to);
				}
			}

			for (int32_t const b : onB)
			{
				size_t const slot = (size_t)b * 4u + (size_t)sideB;

				atB.push_back(reachFrom[slot]);

				for (size_t s = reachFrom[slot]; s < reachTo[slot]; s++)
				{
					cuts.push_back(reach[s].from);
					cuts.push_back(reach[s].to);
				}
			}

			for (size_t w = wallsFrom; w < wallsTo; w++)
			{
				cuts.push_back(onSide[w].from);
				cuts.push_back(onSide[w].to);
			}

			std::sort(cuts.begin(), cuts.end());
			cuts.erase(std::unique(cuts.begin(), cuts.end()), cuts.end());
			pieces.clear();

			for (size_t cut = 0; cut + 1u < cuts.size(); cut++)
			{
				float const from = cuts[cut], to = cuts[cut + 1u];

				// who reaches this piece: each place's stretches are in order, and so are the pieces, so each place only ever moves on
				overA.clear();
				overB.clear();

				for (size_t i = 0; i < onA.size(); i++)
				{
					size_t const end = reachTo[(size_t)onA[i] * 4u + (size_t)sideA];

					while (atA[i] < end && reach[atA[i]].to <= from)
					{
						atA[i]++;
					}

					if (atA[i] < end && reach[atA[i]].from <= from)
					{
						overA.push_back(onA[i]);
					}
				}

				for (size_t i = 0; i < onB.size(); i++)
				{
					size_t const end = reachTo[(size_t)onB[i] * 4u + (size_t)sideB];

					while (atB[i] < end && reach[atB[i]].to <= from)
					{
						atB[i]++;
					}

					if (atB[i] < end && reach[atB[i]].from <= from)
					{
						overB.push_back(onB[i]);
					}
				}

				made->workDone += (long long)(onA.size() + onB.size());   // (each place of the two cells was asked whether it reaches this piece)

				if (overA.empty() || overB.empty())
				{
					continue;
				}

				made->workDone += (long long)overA.size() * (long long)overB.size() + (long long)overB.size() * (long long)(overA.size() + overB.size());   // (each asks the places across for its one)

				made->piecesAsked += (long long)(overA.size() + overB.size());

				// each place's one place across; a pair chosen from both ends is one piece, not two
				for (int32_t const a : overA)
				{
					int32_t const b = AvPxPairs_Across(places[(size_t)a].ground, cellSize, places, overB);

					if (b != kAvPxPairsNone)
					{
						Piece const one = { a, b, from, to };

						pieces.push_back(one);
					}
				}

				for (int32_t const b : overB)
				{
					int32_t const a = AvPxPairs_Across(places[(size_t)b].ground, cellSize, places, overA);

					if (a != kAvPxPairsNone && AvPxPairs_Across(places[(size_t)a].ground, cellSize, places, overB) != b)
					{
						Piece const one = { a, b, from, to };

						pieces.push_back(one);
					}
				}
			}

			// the pieces by their two places, along the side
			std::sort(pieces.begin(), pieces.end(), [](Piece const &p, Piece const &o) { return p.low < o.low || (p.low == o.low && (p.beyond < o.beyond || (p.beyond == o.beyond && p.from < o.from))); });

			size_t const waysFrom = made->ways.size();

			for (size_t first = 0; first < pieces.size();)
			{
				int32_t const a = pieces[first].low, b = pieces[first].beyond;
				AvPxPairsPlace const &placeA = places[(size_t)a], &placeB = places[(size_t)b];
				double const higher = std::min(placeA.ground, placeB.ground);

				// THE TOP OF THE OPENING: the lower of the two ceilings, of those that are over the higher ground
				bool hasTop = false;
				double top = 0.0;

				for (AvPxPairsPlace const *place : { &placeA, &placeB })
				{
					double const ceiling = place->ground - place->room;

					if (place->roofed && ceiling < higher && (!hasTop || ceiling > top))
					{
						hasTop = true;
						top = ceiling;
					}
				}

				bool open = false;
				double crest = 0.0;
				float width = 0.0f;
				size_t last = first;

				for (; last < pieces.size() && pieces[last].low == a && pieces[last].beyond == b; last++)
				{
					// THE CREST'S CLIMB on this piece: from the higher ground, over each wall that stands where the water has come to. The walls are
					// asked from the lowest foot up, so one whose foot hangs over the water ends it: every later one hangs higher
					double height = higher;

					made->workDone += (long long)(wallsTo - wallsFrom);

					for (size_t w = wallsFrom; w < wallsTo; w++)
					{
						if (onSide[w].from > pieces[last].from || onSide[w].to < pieces[last].to)
						{
							continue;   // it does not stand on this piece
						}

						if (onSide[w].foot < height - kAvPxPairsUnit)
						{
							break;
						}

						height = std::min(height, onSide[w].top);
					}

					if (height < higher && hasTop && height <= top)
					{
						continue;   // shut: the walls leave no opening under the ceiling
					}

					if (!AvPxPairs_RoomReaches(placeA, height) && !AvPxPairs_RoomReaches(placeB, height))
					{
						continue;   // shut: neither place has room up to it (a place with no room at all under its ceiling)
					}

					float const length = pieces[last].to - pieces[last].from;

					if (!open || height > crest)
					{
						open = true;
						crest = height;
						width = length;
					}
					else if (height == crest)
					{
						width += length;
					}
				}

				first = last;

				if (!open)
				{
					made->shutByWalls++;
					continue;
				}

				if (made->ways.size() >= (size_t)INT32_MAX)
				{
					*made = AvPxPairsMade();
					return false;   // (a slot names its way by a 32-bit number)
				}

				AvPxPairsWay one;

				one.a = a;
				one.b = b;
				one.alongZ = (uint8_t)way;
				one.level = fabs(placeA.ground - placeB.ground) <= cellSize ? 1 : 0;
				one.fromA = AvPxPairs_RoomReaches(placeA, crest) ? 1 : 0;
				one.fromB = AvPxPairs_RoomReaches(placeB, crest) ? 1 : 0;
				one.width = width;
				one.crest = crest;
				made->ways.push_back(one);
				made->waysOverAWall += crest < higher ? 1 : 0;
				waysOn[(size_t)a * 4u + (size_t)sideA]++;
				waysOn[(size_t)b * 4u + (size_t)sideB]++;
			}

			// THE FOUR SLOTS, from this side's ways. LEVEL PAIRS: nearest in height first; of two as near, the wider; only last the order made
			size_t const waysTo = made->ways.size();
			std::vector<AvPxPairsWay> const &ways = made->ways;

			order.clear();

			for (size_t w = waysFrom; w < waysTo; w++)
			{
				order.push_back(w);
			}

			std::sort(order.begin(), order.end(), [&ways, &places](size_t m, size_t o)
			{
				double const apartM = fabs(places[(size_t)ways[m].a].ground - places[(size_t)ways[m].b].ground), apartO = fabs(places[(size_t)ways[o].a].ground - places[(size_t)ways[o].b].ground);

				return apartM < apartO || (apartM == apartO && (ways[m].width > ways[o].width || (ways[m].width == ways[o].width && m < o)));
			});

			for (size_t const w : order)
			{
				size_t const slotA = (size_t)ways[w].a * 4u + (size_t)sideA, slotB = (size_t)ways[w].b * 4u + (size_t)sideB;

				if (ways[w].level && made->level[slotA] == kAvPxPairsNone && made->level[slotB] == kAvPxPairsNone)
				{
					made->level[slotA] = ways[w].b;
					made->level[slotB] = ways[w].a;
					made->wayOf[slotA] = made->wayOf[slotB] = (int32_t)w;
					made->levelPairs++;
				}
			}

			// EVERY OTHER WAY into one slot: the higher place's, else the lower place's, else it is left out and counted. They are taken from the
			// highest lower ground down, so a place's slot goes to the first floor under its brink
			std::sort(order.begin(), order.end(), [&ways, &places](size_t m, size_t o)
			{
				double const lowM = std::max(places[(size_t)ways[m].a].ground, places[(size_t)ways[m].b].ground), lowO = std::max(places[(size_t)ways[o].a].ground, places[(size_t)ways[o].b].ground);

				return lowM < lowO || (lowM == lowO && (ways[m].width > ways[o].width || (ways[m].width == ways[o].width && m < o)));
			});

			for (size_t const w : order)
			{
				size_t const slotA = (size_t)ways[w].a * 4u + (size_t)sideA, slotB = (size_t)ways[w].b * 4u + (size_t)sideB;

				if (made->wayOf[slotA] == (int32_t)w)
				{
					continue;   // a level pair already
				}

				bool const aIsHigher = places[(size_t)ways[w].a].ground <= places[(size_t)ways[w].b].ground;   // (at one height, a stands for the higher)
				size_t const slotHigh = aIsHigher ? slotA : slotB, slotLow = aIsHigher ? slotB : slotA;
				int32_t const high = aIsHigher ? ways[w].a : ways[w].b, low = aIsHigher ? ways[w].b : ways[w].a;

				if (made->wayOf[slotHigh] == kAvPxPairsNone)
				{
					made->passTo[slotHigh] = low;
					made->wayOf[slotHigh] = (int32_t)w;
					made->falls++;
					landings[slotLow]++;
				}
				else if (made->wayOf[slotLow] == kAvPxPairsNone)
				{
					made->passTo[slotLow] = high;
					made->wayOf[slotLow] = (int32_t)w;
					made->heldByLower++;
					landings[slotHigh]++;
				}
				else
				{
					made->waysLeftOut++;
				}
			}
		}
	}

	for (size_t slot = 0; slot < count * 4u; slot++)
	{
		made->mostWays = std::max(made->mostWays, (int)waysOn[slot]);
		made->sidesWithTwoWays += waysOn[slot] >= 2 ? 1 : 0;
		made->mostLandings = std::max(made->mostLandings, (int)landings[slot]);
	}

	return true;
}

#endif
