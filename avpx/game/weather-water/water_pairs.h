// water_pairs.h: THE ONE RULE OF NEIGHBOURS of the water's field: which place passes water to which. Written 2026-12-29 for the AvP port.
//
// WHY. The water's field is places (a floor's piece in a cell of the map) and WAYS between them. Before this the ways were made by kinds: ground under
// the sky by one rule, ground under a cover by another, the way in between them by a third, the falls under cover by a fourth (water_under_cover.h),
// each asked along three lines between two cells' middles, so the same floor passed water or not by which kind its cell happened to be, and a wall that
// was not on the map's grid let water through. Here there is ONE rule for every two places, from the geometry alone.
//
//   WHERE TWO FLOORS MEET. Each place says which stretches of each side of its cell its floor reaches (in mm along that side, from the cell's low
//   corner) and THE HEIGHT OF ITS OWN EDGE at each stretch's two ends. Seen from above, a stretch of one place may lie along the stretches of several
//   places of the cell beyond: floors stacked over one another, rooms side by side. So a side is taken A PIECE AT A TIME (cut wherever a stretch or
//   something standing begins or ends, and where two edges cross in height), and on each piece each place has ONE place across it, told by THE
//   DIFFERENCE BETWEEN THE TWO EDGES' HEIGHTS there (its mean over the piece):
//     the nearest of those within ONE CELL OF RISE of it (the cell's own size: its floor goes on there, by a step up or down; of two as near, the
//     lower, since water runs down);
//     with none so near, the highest of those under it (the first floor under its brink).
//   Places further over it than a cell of rise are not its to choose: it is theirs, where their fall lands. TWO PLACES HAVE A WAY where either is the
//   other's place across. A SIDE IS NOT CUT WHERE TWO EDGES OF ONE CELL CROSS (two flights of one cell crossing on it): which of them a place beyond
//   takes as nearest can change there, and the piece's mean decides it for the whole piece. Two edges of one cell that cross also cross, near the same
//   point, the edges of the cell beyond that meet them, and that crossing does cut the piece; what is left between the two is said here, not hidden.
//   So a storey passes to its own storey and never through the floor to the one under it; a corridor passes to each of two rooms
//   that open on it side by side; and two cells of one ramp are level with one another all along, whatever their mean grounds, because their edges are.
//
//   AN EDGE INSIDE A CELL is handed in already paired: a floor's end, a brink over a floor of the same cell, the two sides of a wall that stands on a
//   floor, a seam. It names its two places, its length, each place's height at its two ends, and what stands on it. It is made a way as a side's piece is.
//
//   THE CREST of a way is the height water must reach to pass, SAID AS THE CARD STEPS WATER: a place is its mean ground and a depth (on a ramp, a film
//   lying along the slope), so the crest is THE HIGHER OF THE TWO PLACES' MEAN GROUNDS, LIFTED by what STANDS on the edge over the higher floor's own
//   edge there. With nothing standing it is the higher ground itself. A thing stands where its foot is at or under where the water has come to (to the
//   level's unit) and its top is over it; so does a thing standing on that one, as far as they go. So a kerb, a door's sill and a parapet are weirs.
//   A face that only spans from the lower edge up to the higher is the step itself (a riser) and lifts nothing; a face whose foot hangs over the water
//   (a lintel) leaves the way under it open, and its foot is THE TOP OF THE OPENING. A thing whose top is not level with the floor under it lifts by its
//   LOWER end, its length whole (water first passes there: it errs wet).
//
//   THE TOP OF THE OPENING, said the same way: the crest lifted by the clear height up to the lowest foot that hangs over it, or the lower of the two
//   places' ceilings (a ceiling is its place's mean ground less its room), whichever is lower. A ceiling that is not over the higher ground is no measure
//   of the opening and is left out (a fall may land on a floor whose ceiling is under the brink: the way is there, one way for ever). With no ceiling and
//   nothing hanging the way is open above. WALLS SHUT A PIECE when the crest they lift it to is at or over that top, or when neither place has room up
//   to it.
//
//   A WAY'S CREST is the lowest of its open pieces', ITS WIDTH the length of the pieces at that crest, its top the highest top among those (a kerb
//   beside a gap: the way is the gap). EACH WAY SAYS WHO CAN SEND OVER IT: each end whose room reaches the crest (a place open above reaches any height;
//   one under a ceiling, up to it). LEVEL OR FALL: by the mean of how far apart the two edges are over its pieces: within one cell of rise it is LEVEL.
//
//   A DOOR'S FACE lifts nothing and shuts nothing here: the pieces it stands on make A WAY OF THEIR OWN between the same two places, marked with the
//   door. Whoever steps the water passes that way by how open the door is; whoever asks where water can come to takes it as open.
//
//   EACH END'S SHARE of its place is the way's width over the widths of all that place's ways. It is fixed when the level is made, and is what lets a
//   step hold every way to its part of what a place can give or take, with no sum over a list.
//
// THE LIST OF WAYS IS ALL THAT IS MADE. (Two earlier forms of this rule also made a table of one partner a side for the older card; that is gone with it.)
//
// Heights are in mm with y growing DOWN, as everywhere in the level: the higher of two grounds is the smaller number, and so is a ceiling over a floor.
//
// A LEVEL IS OUTSIDE INPUT (Tao 3). A place whose cell is not the map's, or whose ground or room is no number, or whose room is less than none; a
// stretch that is no number, runs backwards or lies past its side's ends; a thing standing that is no number, in no cell, on no side, whose stretch
// runs backwards or whose top lies under its foot; an edge inside a cell whose places are not two good places of one cell, or that has no length: each
// is refused ALONE and counted, and the rest is made. A thing on a side at the map's own edge stands between no two cells and is passed over. Every
// list here is as long as what is given needs, counted first: nothing is as long as the map, and nothing has a picked most. EVERY HEIGHT IS ASKED TO
// BE WITHIN ANY LEVEL'S RANGE at the door too (kAvPxPairsFarthest): a number can be real and still far past any corner a level has, and two such make an
// endless one, or none, inside a sum; that would then reach a sort, which must be given an order that is one.
//
// THE WORK IS COUNTED BEFORE IT IS DONE. On a level as levels are, the making is near to a step a place. A level built to hurt can stack many floors
// in two cells side by side, each reaching the side in many stretches, with many things standing between. So, once the places and what stands are in
// their order and before any side is cut, the work of every side and of every edge inside a cell is added up from its own counts
// (AvPxPairsMade::work), and when it passes THE BUDGET THE CALLER GIVES, NOTHING is made: false, with the sum and the refusal said. The budget is no
// figure of this rule's: it is the level loader's one bound of work, given in. The count is in steps, never in time, so the same level is taken or
// refused on every machine. It is an upper count: what the making then does is never more. (It counts the steps of asking; the sorts of each side's
// cuts, pieces and ways are of lists the count already holds, each times the bits of its length.) Nothing of the game is in here, so a test reaches it
// (tests/water_pairs_test.cpp).

#ifndef WATER_PAIRS_H
#define WATER_PAIRS_H

#include <math.h>
#include <stddef.h>
#include <stdint.h>

#include <algorithm>
#include <vector>

#include "real_numbers.h"   // IsRealNumber: a number told to be one by its bits (the game is built with /fp:fast, where no comparison is promised to catch a none)

int const kAvPxPairsSides = 4;           // a cell's four sides, in order: toward +x, -x, +z, -z (a side's opposite is the side with its last bit turned)
int32_t const kAvPxPairsNone = -1;       // no place, no door
double const kAvPxPairsUnit = 1.0;       // mm: the level's own unit (its corners are whole mm). A thing whose foot hangs less than this over where the water stands, stands there
double const kAvPxPairsFarthest = 2147483648.0;   // mm: 2 to the 31st. A level's corners are 32-bit whole numbers of mm, so no height it tells, and no cell's side, is further
                                                   // from 0; a room is the difference of two heights, so no more than twice this
int const kAvPxPairsAlongX = 0, kAvPxPairsAlongZ = 1, kAvPxPairsInACell = 2;   // where a way is: between a cell and the next toward +x, toward +z, or inside one cell

// A STRETCH of one side of a cell that a place's floor reaches: from and to, in mm along the side from the cell's low corner (0 to the cell's size),
// and the height of the floor's own edge at those two ends
struct AvPxPairsStretch
{
	float from = 0.0f, to = 0.0f;
	double yFrom = 0.0, yTo = 0.0;
};

// A PLACE: a floor's piece in one cell. Its cell (z x the cells across + x), its mean ground, whether a ceiling stands over it and how much room it has
// under that ceiling, and the stretches of each side of its cell that its floor reaches
struct AvPxPairsPlace
{
	int cell = -1;
	double ground = 0.0;
	bool roofed = false;   // false: open above (its room is endless, and `room` is not read)
	double room = 0.0;     // mm from its ground up to the ceiling over it, when roofed
	std::vector<AvPxPairsStretch> side[kAvPxPairsSides];
};

// WHAT STANDS ON A SIDE of a cell: the stretch of that side it stands on, the height of its top and of its foot (y down: the top is the smaller
// number), and the door it is a face of (none: a wall). On the side two cells share it may be named from either of them
struct AvPxPairsWall
{
	int cell = -1;
	int side = 0;
	float from = 0.0f, to = 0.0f;
	double top = 0.0, foot = 0.0;
	int32_t door = kAvPxPairsNone;
};

// WHAT STANDS ON AN EDGE INSIDE A CELL: from and to in mm along the edge from its first end
struct AvPxPairsOn
{
	float from = 0.0f, to = 0.0f;
	double top = 0.0, foot = 0.0;
	int32_t door = kAvPxPairsNone;
};

// AN EDGE INSIDE A CELL between two places of that cell (each boundary given once): its length, each place's height at its two ends, what stands on it
struct AvPxPairsInside
{
	int32_t a = kAvPxPairsNone, b = kAvPxPairsNone;
	float length = 0.0f;
	double aFrom = 0.0, aTo = 0.0, bFrom = 0.0, bTo = 0.0;
	std::vector<AvPxPairsOn> on;
};

// A WAY between two places
struct AvPxPairsWay
{
	int32_t a = kAvPxPairsNone, b = kAvPxPairsNone;   // on a side: a the place in the cell nearer the map's low corner, b the place in the cell beyond; inside a cell: as given
	uint8_t where = 0;              // kAvPxPairsAlongX, kAvPxPairsAlongZ or kAvPxPairsInACell
	uint8_t level = 0;              // 1: the two edges are within one cell of rise of one another; 0: a fall
	uint8_t fromA = 0, fromB = 0;   // 1: that place's room reaches the crest, so water can pass from it
	uint8_t hasTop = 0;             // 1: the opening has a top (`top`); 0: open above
	int32_t door = kAvPxPairsNone;  // the door whose face stands on it, or none
	float width = 0.0f;             // mm: the length of its pieces at the crest
	double crest = 0.0;             // the height water must reach to pass, as the card steps water (the top of this file)
	double top = 0.0;               // the top of its opening, when it has one
	float shareA = 0.0f, shareB = 0.0f;   // its width over the widths of all the ways of a, and of b
};

// WHAT IS MADE: the list of ways, and the counts for the log
struct AvPxPairsMade
{
	std::vector<AvPxPairsWay> ways;    // every way: the sides' first (in the order of a's cell, then toward +x before toward +z, then a, then b, then the door), then those inside cells as given

	long long shutByWalls = 0;         // two places each other's place across (or an edge inside a cell) with no piece left open
	long long waysOverAWall = 0;       // ways whose crest is lifted by something standing (kerbs, sills, parapets)
	long long waysWithATop = 0;        // ways whose opening has a top
	long long waysOfDoors = 0;         // ways marked with a door
	long long slopingSills = 0;        // pieces where what stands lifts the crest by more at one end than at the other (their lower end is taken)
	long long placesRefused = 0, stretchesRefused = 0, wallsRefused = 0, insidesRefused = 0;
	int mostWaysOfAPlace = 0;          // the most ways one place has
	long long placesWithNoWay = 0;     // good places that have none
	long long mostWallsOnASide = 0;    // the most things standing between two cells
	long long work = 0;                // THE WORK COUNTED FIRST: the steps the making may take at most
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

// Whether a stretch is one the rule can use: four numbers, running forwards, inside its side's ends
inline bool AvPxPairs_GoodStretch(AvPxPairsStretch const &s, double cellSize)
{
	return IsRealNumber(s.from) && IsRealNumber(s.to) && IsRealNumberFrom(s.yFrom, -kAvPxPairsFarthest, kAvPxPairsFarthest) && IsRealNumberFrom(s.yTo, -kAvPxPairsFarthest, kAvPxPairsFarthest)
		&& s.from >= 0.0f && (double)s.to <= cellSize && s.from < s.to;
}

// Whether a height is one a level can tell (a real number within kAvPxPairsFarthest of 0)
inline bool AvPxPairs_GoodHeight(double y)
{
	return IsRealNumberFrom(y, -kAvPxPairsFarthest, kAvPxPairsFarthest);
}

// Whether a place's room reaches a height: open above it reaches any; under a ceiling, up to the ceiling
inline bool AvPxPairs_RoomReaches(AvPxPairsPlace const &place, double height)
{
	return !place.roofed || place.ground - place.room <= height;
}

// A stretch's edge height at a point of its side (between its two ends; the point is held to the stretch)
inline double AvPxPairs_EdgeAt(AvPxPairsStretch const &s, double at)
{
	double const length = (double)s.to - (double)s.from;
	double const part = length > 0.0 ? std::max(0.0, std::min(1.0, (at - (double)s.from) / length)) : 0.0;

	return s.yFrom + part * (s.yTo - s.yFrom);
}

// ONE THING STANDING OVER A PIECE, as the climb asks it: its top and its foot, and its door (none: a wall)
struct AvPxPairsStands
{
	double top = 0.0, foot = 0.0;
	int32_t door = kAvPxPairsNone;
};

// WHAT A PIECE COMES TO: whether it is open, the crest (as the card steps water), whether the opening has a top and that top, and whether what stands
// lifted it by more at one end than the other
struct AvPxPairsPiece
{
	bool open = false, hasTop = false, lifted = false, sloping = false;
	double crest = 0.0, top = 0.0;
};

// THE CREST'S CLIMB AT ONE END of a piece: from the higher edge's height there, over each wall that stands where the water has come to. `stands` is
// in the order of the feet, the lowest first, so a wall whose foot hangs over the water ends it: every later one hangs higher. Gives the lift (mm, 0
// or more) and the clear height from where the climb ends up to the lowest foot that hangs over it (*clear; *hangs false when none does)
inline double AvPxPairs_Climb(std::vector<AvPxPairsStands> const &stands, double higherEdge, bool *hangs, double *clear)
{
	double height = higherEdge;
	size_t at = 0;

	for (; at < stands.size(); at++)
	{
		if (stands[at].foot < height - kAvPxPairsUnit)
		{
			break;
		}

		height = std::min(height, stands[at].top);
	}

	*hangs = false;
	*clear = 0.0;

	// the lowest foot that hangs over where the climb ended (the feet are in order, so it is the next one whose top is over that height)
	for (; at < stands.size(); at++)
	{
		if (stands[at].top < height)
		{
			*hangs = true;
			*clear = height - stands[at].foot;
			break;
		}
	}

	return higherEdge - height;
}

// A PIECE OF AN EDGE between two places: the two places, each one's edge height at the piece's two ends, and the walls that stand over it (no door's
// face among them), the lowest foot first. The top of this file says the rule
inline AvPxPairsPiece AvPxPairs_PieceOf(AvPxPairsPlace const &placeA, AvPxPairsPlace const &placeB, double a0, double a1, double b0, double b1, std::vector<AvPxPairsStands> const &stands)
{
	AvPxPairsPiece piece;
	double const higherGround = std::min(placeA.ground, placeB.ground);
	bool hangs[2] = { false, false };
	double clear[2] = { 0.0, 0.0 };
	double const lift[2] = { AvPxPairs_Climb(stands, std::min(a0, b0), &hangs[0], &clear[0]), AvPxPairs_Climb(stands, std::min(a1, b1), &hangs[1], &clear[1]) };
	int const lower = lift[1] < lift[0] ? 1 : 0;   // (the end where what stands lifts the crest less: water first passes there)

	piece.sloping = fabs(lift[0] - lift[1]) > kAvPxPairsUnit;
	piece.lifted = lift[lower] > 0.0;
	piece.crest = higherGround - lift[lower];

	// THE TOP OF THE OPENING: the lowest foot that hangs over the crest, or the lower of the two ceilings (of those over the higher ground)
	if (hangs[lower])
	{
		piece.hasTop = true;
		piece.top = piece.crest - clear[lower];
	}

	for (AvPxPairsPlace const *place : { &placeA, &placeB })
	{
		double const ceiling = place->ground - place->room;

		if (place->roofed && ceiling < higherGround && (!piece.hasTop || ceiling > piece.top))
		{
			piece.hasTop = true;
			piece.top = ceiling;
		}
	}

	if (piece.lifted && piece.hasTop && piece.crest <= piece.top)
	{
		return piece;   // shut: what stands leaves no opening under the top
	}

	if (!AvPxPairs_RoomReaches(placeA, piece.crest) && !AvPxPairs_RoomReaches(placeB, piece.crest))
	{
		return piece;   // shut: neither place has room up to it
	}

	piece.open = true;
	return piece;
}

// THE PLACE ACROSS (the top of this file): of the places `across`, each with how far its edge lies UNDER this place's edge over the piece (`under`,
// the mean; under nothing: over it), the nearest within a cell of rise (of two as near, the lower; then the first given); with none so near, the
// highest of those under it; else none
inline int32_t AvPxPairs_Across(double cellSize, std::vector<int32_t> const &across, std::vector<double> const &under)
{
	int32_t nearest = kAvPxPairsNone, below = kAvPxPairsNone;   // (not "near": the Windows headers make that word nothing)
	double nearestApart = 0.0, nearestUnder = 0.0, belowUnder = 0.0;

	for (size_t i = 0; i < across.size() && i < under.size(); i++)
	{
		double const apart = fabs(under[i]);

		if (apart <= cellSize)
		{
			if (nearest == kAvPxPairsNone || apart < nearestApart || (apart == nearestApart && under[i] > nearestUnder))
			{
				nearest = across[i];
				nearestApart = apart;
				nearestUnder = under[i];
			}
		}
		else if (under[i] > 0.0 && (below == kAvPxPairsNone || under[i] < belowUnder))
		{
			below = across[i];
			belowUnder = under[i];
		}
	}

	return nearest != kAvPxPairsNone ? nearest : below;
}

// THE WAYS OF ONE PAIR OF PLACES, GATHERED A DOOR AT A TIME: a pair's pieces under no door are one way, and its pieces under each door another
struct AvPxPairsGathered
{
	int32_t door = kAvPxPairsNone;
	bool open = false, lifted = false, everyTop = true;
	double crest = 0.0, top = 0.0, apart = 0.0, length = 0.0;
	float width = 0.0f;
};

// One piece's answer taken into its pair's gathering (by its door): the lowest crest wins, the pieces at it add their lengths, and their tops' highest
// is the way's (a piece at the crest with no top leaves the way open above)
inline void AvPxPairs_Gather(std::vector<AvPxPairsGathered> *gathered, int32_t ofDoor, AvPxPairsPiece const &piece, double length, double apart)
{
	size_t g = 0;

	while (g < gathered->size() && (*gathered)[g].door != ofDoor)
	{
		g++;
	}

	if (g == gathered->size())
	{
		AvPxPairsGathered one;

		one.door = ofDoor;
		gathered->push_back(one);
	}

	AvPxPairsGathered &into = (*gathered)[g];

	if (!piece.open)
	{
		return;
	}

	into.apart += apart * length;
	into.length += length;

	if (!into.open || piece.crest > into.crest)
	{
		into.open = true;
		into.crest = piece.crest;
		into.width = (float)length;
		into.lifted = piece.lifted;
		into.everyTop = piece.hasTop;
		into.top = piece.top;
	}
	else if (piece.crest == into.crest)
	{
		into.width += (float)length;
		into.lifted = into.lifted || piece.lifted;
		into.top = (into.everyTop && piece.hasTop) ? std::min(into.top, piece.top) : into.top;
		into.everyTop = into.everyTop && piece.hasTop;
	}
}

// The gathered ways of one pair written into the list, a door at a time in the doors' order (no door first). Gives back whether any was open
inline bool AvPxPairs_Write(std::vector<AvPxPairsGathered> *gathered, int32_t a, int32_t b, int where, double cellSize, std::vector<AvPxPairsPlace> const &places, AvPxPairsMade *made)
{
	bool any = false;

	std::sort(gathered->begin(), gathered->end(), [](AvPxPairsGathered const &g, AvPxPairsGathered const &o) { return g.door < o.door; });

	for (AvPxPairsGathered const &g : *gathered)
	{
		if (!g.open)
		{
			continue;
		}

		AvPxPairsWay way;

		way.a = a;
		way.b = b;
		way.where = (uint8_t)where;
		way.level = (g.length > 0.0 && g.apart / g.length <= cellSize) ? 1 : 0;
		way.fromA = AvPxPairs_RoomReaches(places[(size_t)a], g.crest) ? 1 : 0;
		way.fromB = AvPxPairs_RoomReaches(places[(size_t)b], g.crest) ? 1 : 0;
		way.hasTop = g.everyTop ? 1 : 0;
		way.door = g.door;
		way.width = g.width;
		way.crest = g.crest;
		way.top = g.everyTop ? g.top : 0.0;
		made->ways.push_back(way);
		made->waysOverAWall += g.lifted ? 1 : 0;
		made->waysWithATop += g.everyTop ? 1 : 0;
		made->waysOfDoors += g.door != kAvPxPairsNone ? 1 : 0;
		any = true;
	}

	return any;
}

// THE WAYS MADE. `cellsX` by `cellsZ` cells of `cellSize` mm; the places in any order; what stands on the cells' sides in any order; the edges inside
// cells; `workBudget` the most steps the making may take (the level loader's one bound of work). False (and nothing made) when the map itself is none
// (no cells, a cell size that is no size, or more cells or places than a 32-bit number names), and when the work counted passes the budget
// (made->refusedForWork, with made->work the count)
inline bool AvPxPairs_Make(int cellsX, int cellsZ, double cellSize, std::vector<AvPxPairsPlace> const &places, std::vector<AvPxPairsWall> const &walls, std::vector<AvPxPairsInside> const &insides,
	long long workBudget, AvPxPairsMade *made)
{
	if (!made)
	{
		return false;
	}

	*made = AvPxPairsMade();

	if (cellsX < 1 || cellsZ < 1 || !IsRealNumberFrom(cellSize, 0.0, kAvPxPairsFarthest) || cellSize <= 0.0 || (long long)cellsX * (long long)cellsZ > (long long)INT32_MAX || places.size() > (size_t)INT32_MAX / 4u)
	{
		return false;
	}

	long long const cells = (long long)cellsX * (long long)cellsZ;
	size_t const count = places.size();

	// THE DOOR (Tao 3): each place's numbers asked once, here; past it every place is of the map and every number is one. The stretches that pass are
	// counted for each place and side, so one list holds them all
	std::vector<uint8_t> good(count, 0);
	std::vector<size_t> reachFrom(count * 4u + 1u, 0);
	size_t goodPlaces = 0;

	for (size_t p = 0; p < count; p++)
	{
		AvPxPairsPlace const &place = places[p];

		if (place.cell < 0 || (long long)place.cell >= cells || !AvPxPairs_GoodHeight(place.ground) || (place.roofed && (!IsRealNumberFrom(place.room, 0.0, 2.0 * kAvPxPairsFarthest))))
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

	// each place's stretches on each side, in the order they begin: reach[reachFrom[slot] .. reachFrom[slot + 1]). (They are not made one where they
	// touch: each keeps its own edge's heights)
	std::vector<AvPxPairsStretch> reach(reachFrom[count * 4u]);

	for (size_t p = 0; p < count; p++)
	{
		for (int side = 0; side < kAvPxPairsSides; side++)
		{
			size_t const slot = p * 4u + (size_t)side;
			size_t next = reachFrom[slot];

			if (!good[p])
			{
				continue;
			}

			for (AvPxPairsStretch const &s : places[p].side[side])
			{
				if (AvPxPairs_GoodStretch(s, cellSize) && next < reachFrom[slot + 1u])
				{
					reach[next++] = s;
				}
			}

			std::sort(reach.begin() + (ptrdiff_t)reachFrom[slot], reach.begin() + (ptrdiff_t)reachFrom[slot + 1u],
				[](AvPxPairsStretch const &a, AvPxPairsStretch const &b) { return a.from < b.from || (a.from == b.from && a.to < b.to); });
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

	// WHAT STANDS ON THE SIDES, each on the side two cells share, named from the cell nearer the map's low corner: that cell x 2, + 1 when the side is
	// toward +z. In the order of that name, and on one side from the lowest foot up, which is the order the crest's climb asks them in
	struct OnASide
	{
		long long name;
		float from, to;
		double top, foot;
		int32_t door;
	};
	std::vector<OnASide> onSide;

	{
		size_t between = 0;

		for (int pass = 0; pass < 2; pass++)   // (counted, then laid)
		{
			for (AvPxPairsWall const &wall : walls)
			{
				if (wall.cell < 0 || (long long)wall.cell >= cells || wall.side < 0 || wall.side >= kAvPxPairsSides || !IsRealNumber(wall.from) || !IsRealNumber(wall.to) || wall.from >= wall.to
					|| !AvPxPairs_GoodHeight(wall.top) || !AvPxPairs_GoodHeight(wall.foot) || wall.top > wall.foot)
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
					OnASide const one = { low * 2ll + (alongZ ? 1ll : 0ll), wall.from, wall.to, wall.top, wall.foot, wall.door < 0 ? kAvPxPairsNone : wall.door };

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
		if (w.to != o.to) { return w.to < o.to; }
		return w.door < o.door;
	});

	// THE EDGES INSIDE CELLS, asked at the door: two good places of one cell, a length, heights that are numbers. What stands on one is asked as it is used
	std::vector<uint8_t> goodInside(insides.size(), 0);

	for (size_t i = 0; i < insides.size(); i++)
	{
		AvPxPairsInside const &in = insides[i];

		if (in.a < 0 || in.b < 0 || (size_t)in.a >= count || (size_t)in.b >= count || in.a == in.b || !good[(size_t)in.a] || !good[(size_t)in.b] || places[(size_t)in.a].cell != places[(size_t)in.b].cell
			|| !IsRealNumberFrom((double)in.length, 0.0, kAvPxPairsFarthest) || in.length <= 0.0f || !AvPxPairs_GoodHeight(in.aFrom) || !AvPxPairs_GoodHeight(in.aTo) || !AvPxPairs_GoodHeight(in.bFrom)
			|| !AvPxPairs_GoodHeight(in.bTo))
		{
			made->insidesRefused++;
			continue;
		}

		goodInside[i] = 1;
	}

	auto const goodOn = [](AvPxPairsOn const &on, float length)
	{
		return IsRealNumber(on.from) && IsRealNumber(on.to) && AvPxPairs_GoodHeight(on.top) && AvPxPairs_GoodHeight(on.foot) && on.from < on.to && on.to > 0.0f && on.from < length && on.top <= on.foot;
	};

	// one side's two cells, and what stands between them: found the same way by the count and by the making
	struct Side
	{
		size_t beyond = 0, wallsFrom = 0, wallsTo = 0;
		bool there = false;
	};
	auto const sideOf = [&](size_t held, int way) -> Side
	{
		Side side;
		int const c = heldCell[held], x = c % cellsX, z = c / cellsX;

		if (way == 0 ? x + 1 >= cellsX : z + 1 >= cellsZ)
		{
			return side;
		}

		int const n = way == 0 ? c + 1 : c + cellsX;

		side.beyond = (size_t)(std::lower_bound(heldCell.begin() + (ptrdiff_t)held, heldCell.end(), n) - heldCell.begin());

		if (side.beyond >= heldCell.size() || heldCell[side.beyond] != n)
		{
			return side;   // no place in the cell beyond
		}

		long long const sideName = (long long)c * 2ll + (long long)way;
		OnASide const probe = { sideName, 0.0f, 0.0f, 0.0, 0.0, kAvPxPairsNone };

		side.wallsFrom = (size_t)(std::lower_bound(onSide.begin(), onSide.end(), probe, [](OnASide const &w, OnASide const &o) { return w.name < o.name; }) - onSide.begin());
		side.wallsTo = side.wallsFrom;

		while (side.wallsTo < onSide.size() && onSide[side.wallsTo].name == sideName)
		{
			side.wallsTo++;
		}

		side.there = true;
		return side;
	};

	// THE WORK, COUNTED BEFORE ANY SIDE IS CUT (the top of this file). A side: the places of its two cells that reach it (n in all, r of one and s of
	// the other) and their stretches, and what stands on it (w). It has at most one piece fewer than the ends of those stretches and things, and each
	// piece may be cut once more for each two places whose edges cross in height on it (r x s). The side is walked twice. The first walk, to find those
	// crossings: each piece asks each place whether it reaches it (n) and each two that do whether they cross (r x s): pieces x (n + r x s). The second,
	// over the pieces as cut: each asks each place (n), each place that reaches it asks the places across for its one (n x n at most), and each two so
	// chosen ask what stands (n x w at most): pieces x (1 + r x s) x n x (1 + n + w). An edge inside a cell: its pieces (two for each thing on it,
	// and three) times one and those things
	{
		long long work = 0;

		for (size_t held = 0; held < heldCell.size(); held++)
		{
			for (int way = 0; way < 2; way++)
			{
				Side const side = sideOf(held, way);

				if (!side.there)
				{
					continue;
				}

				long long reaching[2] = { 0, 0 }, ends = 0;

				for (int end = 0; end < 2; end++)
				{
					size_t const of = end == 0 ? held : side.beyond;

					for (size_t i = heldFrom[of]; i < heldFrom[of + 1u]; i++)
					{
						size_t const slot = (size_t)byCell[i] * 4u + (size_t)(way * 2 + end);

						reaching[end] += reachFrom[slot] < reachFrom[slot + 1u] ? 1 : 0;
						ends = AvPxPairs_Plus(ends, 2ll * (long long)(reachFrom[slot + 1u] - reachFrom[slot]));
					}
				}

				if (reaching[0] == 0 || reaching[1] == 0)
				{
					continue;   // (no place of one of the two reaches the side: nothing is cut there)
				}

				long long const wallsHere = (long long)(side.wallsTo - side.wallsFrom), n2 = reaching[0] + reaching[1];
				long long const crossMost = AvPxPairs_Times(reaching[0], reaching[1]), piecesFirst = AvPxPairs_Plus(ends, 2ll * wallsHere) - 1;
				long long const piecesMost = AvPxPairs_Times(piecesFirst, AvPxPairs_Plus(1, crossMost));

				made->mostWallsOnASide = std::max(made->mostWallsOnASide, wallsHere);
				work = AvPxPairs_Plus(work, AvPxPairs_Times(piecesFirst, AvPxPairs_Plus(n2, crossMost)));
				work = AvPxPairs_Plus(work, AvPxPairs_Times(AvPxPairs_Times(piecesMost, n2), AvPxPairs_Plus(1 + n2, wallsHere)));
			}
		}

		for (size_t i = 0; i < insides.size(); i++)
		{
			if (goodInside[i])
			{
				long long const on = (long long)insides[i].on.size();

				work = AvPxPairs_Plus(work, AvPxPairs_Times(AvPxPairs_Plus(AvPxPairs_Times(2, on), 3), 1 + on));
			}
		}

		made->work = work;

		if (work > workBudget)
		{
			long long const refusedPlaces = made->placesRefused, refusedStretches = made->stretchesRefused, refusedWalls = made->wallsRefused, refusedInsides = made->insidesRefused;

			*made = AvPxPairsMade();
			made->work = work;
			made->refusedForWork = true;
			made->placesRefused = refusedPlaces;
			made->stretchesRefused = refusedStretches;
			made->wallsRefused = refusedWalls;
			made->insidesRefused = refusedInsides;
			return false;   // (nothing is made: a level whose ways would cost more than the loader's bound has none)
		}
	}

	// what one side's work is done in: lists that grow to the busiest side's need and are used again for the next
	struct Piece
	{
		int32_t low, beyond;   // two places, one of each cell, either of them the other's place across on this piece
		float from, to;
		double a0, a1, b0, b1; // each one's own edge height at the piece's two ends
	};
	std::vector<Piece> pieces;
	std::vector<float> cuts, crossings;
	std::vector<int32_t> onA, onB, overA, overB;   // the two cells' places that reach this side at all, and those that reach the piece in hand
	std::vector<double> edgeA, edgeB, under;       // the edge heights of those that reach the piece (two a place: at its start and at its end), and one place's view of those across
	std::vector<size_t> atA, atB;                  // each place's stretch in hand
	std::vector<AvPxPairsStands> stands;
	std::vector<AvPxPairsGathered> gathered;

	// EVERY TWO CELLS SIDE BY SIDE that both hold places
	for (size_t held = 0; held < heldCell.size(); held++)
	{
		for (int way = 0; way < 2; way++)
		{
			Side const side = sideOf(held, way);

			if (!side.there)
			{
				continue;
			}

			int const sideA = way * 2, sideB = way * 2 + 1;

			onA.clear();
			onB.clear();

			for (size_t i = heldFrom[held]; i < heldFrom[held + 1u]; i++)
			{
				size_t const slot = (size_t)byCell[i] * 4u + (size_t)sideA;

				if (reachFrom[slot] < reachFrom[slot + 1u])
				{
					onA.push_back(byCell[i]);
				}
			}

			for (size_t i = heldFrom[side.beyond]; i < heldFrom[side.beyond + 1u]; i++)
			{
				size_t const slot = (size_t)byCell[i] * 4u + (size_t)sideB;

				if (reachFrom[slot] < reachFrom[slot + 1u])
				{
					onB.push_back(byCell[i]);
				}
			}

			if (onA.empty() || onB.empty())
			{
				continue;
			}

			// THE PIECES: the side cut wherever a stretch or a thing standing begins or ends, so over one piece nothing changes but the edges' heights
			cuts.clear();

			for (int end = 0; end < 2; end++)
			{
				for (int32_t const p : end == 0 ? onA : onB)
				{
					size_t const slot = (size_t)p * 4u + (size_t)(end == 0 ? sideA : sideB);

					for (size_t s = reachFrom[slot]; s < reachFrom[slot + 1u]; s++)
					{
						cuts.push_back(reach[s].from);
						cuts.push_back(reach[s].to);
					}
				}
			}

			for (size_t w = side.wallsFrom; w < side.wallsTo; w++)
			{
				cuts.push_back(onSide[w].from);
				cuts.push_back(onSide[w].to);
			}

			// The side is walked twice. The first time only to find where two edges CROSS in height on a piece: the piece is cut there too, so that over
			// every piece each two places keep one of them the higher. The second time the pieces are made
			for (int walk = 0; walk < 2; walk++)
			{
				std::sort(cuts.begin(), cuts.end());
				cuts.erase(std::unique(cuts.begin(), cuts.end()), cuts.end());
				crossings.clear();
				pieces.clear();
				atA.assign(onA.size(), 0);
				atB.assign(onB.size(), 0);

				for (size_t i = 0; i < onA.size(); i++)
				{
					atA[i] = reachFrom[(size_t)onA[i] * 4u + (size_t)sideA];
				}

				for (size_t i = 0; i < onB.size(); i++)
				{
					atB[i] = reachFrom[(size_t)onB[i] * 4u + (size_t)sideB];
				}

				for (size_t cut = 0; cut + 1u < cuts.size(); cut++)
				{
					float const from = cuts[cut], to = cuts[cut + 1u];

					// who reaches this piece, and each one's edge height at its two ends: each place's stretches are in order, and so are the pieces,
					// so each place only ever moves on
					overA.clear();
					overB.clear();
					edgeA.clear();
					edgeB.clear();

					for (int end = 0; end < 2; end++)
					{
						std::vector<int32_t> const &on = end == 0 ? onA : onB;
						std::vector<int32_t> &over = end == 0 ? overA : overB;
						std::vector<double> &edge = end == 0 ? edgeA : edgeB;
						std::vector<size_t> &at = end == 0 ? atA : atB;

						for (size_t i = 0; i < on.size(); i++)
						{
							size_t const last = reachFrom[(size_t)on[i] * 4u + (size_t)(end == 0 ? sideA : sideB) + 1u];

							while (at[i] < last && reach[at[i]].to <= from)
							{
								at[i]++;
							}

							if (at[i] < last && reach[at[i]].from <= from)
							{
								over.push_back(on[i]);
								edge.push_back(AvPxPairs_EdgeAt(reach[at[i]], (double)from));
								edge.push_back(AvPxPairs_EdgeAt(reach[at[i]], (double)to));
							}
						}
					}

					made->workDone += (long long)(onA.size() + onB.size());   // (each place of the two cells was asked whether it reaches this piece)

					if (overA.empty() || overB.empty())
					{
						continue;
					}

					if (walk == 0)
					{
						made->workDone += (long long)overA.size() * (long long)overB.size();

						// where an edge of one cell crosses an edge of the other in height, inside this piece
						for (size_t i = 0; i < overA.size(); i++)
						{
							for (size_t j = 0; j < overB.size(); j++)
							{
								double const d0 = edgeB[j * 2u] - edgeA[i * 2u], d1 = edgeB[j * 2u + 1u] - edgeA[i * 2u + 1u];

								if ((d0 > 0.0 && d1 < 0.0) || (d0 < 0.0 && d1 > 0.0))
								{
									float const at = (float)((double)from + ((double)to - (double)from) * (d0 / (d0 - d1)));

									if (at > from && at < to)
									{
										crossings.push_back(at);
									}
								}
							}
						}

						continue;
					}

					made->workDone += (long long)overA.size() * (long long)overB.size() + (long long)overB.size() * (long long)(overA.size() + overB.size());   // (each asks the places across for its one)

					// each place's one place across, by how far the other's edge lies under its own over the piece; a pair chosen from both ends is
					// one piece, not two
					auto const acrossOf = [&](bool fromA, size_t mine) -> size_t
					{
						std::vector<int32_t> const &others = fromA ? overB : overA;
						std::vector<double> const &theirs = fromA ? edgeB : edgeA, &own = fromA ? edgeA : edgeB;

						under.clear();

						for (size_t o = 0; o < others.size(); o++)
						{
							under.push_back(0.5 * ((theirs[o * 2u] - own[mine * 2u]) + (theirs[o * 2u + 1u] - own[mine * 2u + 1u])));
						}

						int32_t const chosen = AvPxPairs_Across(cellSize, others, under);

						for (size_t o = 0; o < others.size(); o++)
						{
							if (others[o] == chosen)
							{
								return o;
							}
						}

						return others.size();   // none
					};

					for (size_t i = 0; i < overA.size(); i++)
					{
						size_t const j = acrossOf(true, i);

						if (j < overB.size())
						{
							Piece const one = { overA[i], overB[j], from, to, edgeA[i * 2u], edgeA[i * 2u + 1u], edgeB[j * 2u], edgeB[j * 2u + 1u] };

							pieces.push_back(one);
						}
					}

					for (size_t j = 0; j < overB.size(); j++)
					{
						size_t const i = acrossOf(false, j);

						if (i < overA.size() && acrossOf(true, i) != j)
						{
							Piece const one = { overA[i], overB[j], from, to, edgeA[i * 2u], edgeA[i * 2u + 1u], edgeB[j * 2u], edgeB[j * 2u + 1u] };

							pieces.push_back(one);
						}
					}
				}

				cuts.insert(cuts.end(), crossings.begin(), crossings.end());
			}

			// the pieces by their two places, along the side
			std::sort(pieces.begin(), pieces.end(), [](Piece const &p, Piece const &o) { return p.low < o.low || (p.low == o.low && (p.beyond < o.beyond || (p.beyond == o.beyond && p.from < o.from))); });

			for (size_t first = 0; first < pieces.size();)
			{
				int32_t const a = pieces[first].low, b = pieces[first].beyond;
				size_t last = first;

				gathered.clear();

				for (; last < pieces.size() && pieces[last].low == a && pieces[last].beyond == b; last++)
				{
					Piece const &piece = pieces[last];

					// what stands over this piece: the walls, the lowest foot first (they are kept so), and the door whose face stands on it, if one does
					int32_t door = kAvPxPairsNone;

					stands.clear();
					made->workDone += (long long)(side.wallsTo - side.wallsFrom);

					for (size_t w = side.wallsFrom; w < side.wallsTo; w++)
					{
						if (onSide[w].from > piece.from || onSide[w].to < piece.to)
						{
							continue;   // it does not stand on this piece
						}

						if (onSide[w].door != kAvPxPairsNone)
						{
							door = (door == kAvPxPairsNone || onSide[w].door < door) ? onSide[w].door : door;
							continue;
						}

						AvPxPairsStands const one = { onSide[w].top, onSide[w].foot, kAvPxPairsNone };

						stands.push_back(one);
					}

					AvPxPairsPiece const answer = AvPxPairs_PieceOf(places[(size_t)a], places[(size_t)b], piece.a0, piece.a1, piece.b0, piece.b1, stands);

					made->slopingSills += answer.sloping ? 1 : 0;
					AvPxPairs_Gather(&gathered, door, answer, (double)piece.to - (double)piece.from, 0.5 * (fabs(piece.b0 - piece.a0) + fabs(piece.b1 - piece.a1)));
				}

				first = last;
				made->shutByWalls += AvPxPairs_Write(&gathered, a, b, way == 0 ? kAvPxPairsAlongX : kAvPxPairsAlongZ, cellSize, places, made) ? 0 : 1;
			}
		}
	}

	// THE EDGES INSIDE CELLS, each already between its two places: cut where something on it begins or ends and where the two edges cross in height
	std::vector<AvPxPairsOn> onIt;

	for (size_t i = 0; i < insides.size(); i++)
	{
		if (!goodInside[i])
		{
			continue;
		}

		AvPxPairsInside const &in = insides[i];
		double const length = (double)in.length;

		onIt.clear();
		cuts.clear();
		cuts.push_back(0.0f);
		cuts.push_back(in.length);

		for (AvPxPairsOn const &on : in.on)
		{
			if (!goodOn(on, in.length))
			{
				made->wallsRefused++;
				continue;
			}

			onIt.push_back(on);
			cuts.push_back(std::max(on.from, 0.0f));
			cuts.push_back(std::min(on.to, in.length));
		}

		std::sort(onIt.begin(), onIt.end(), [](AvPxPairsOn const &w, AvPxPairsOn const &o)
		{
			if (w.foot != o.foot) { return w.foot > o.foot; }
			if (w.top != o.top) { return w.top < o.top; }
			if (w.from != o.from) { return w.from < o.from; }
			if (w.to != o.to) { return w.to < o.to; }
			return w.door < o.door;
		});

		{
			double const d0 = in.bFrom - in.aFrom, d1 = in.bTo - in.aTo;

			if ((d0 > 0.0 && d1 < 0.0) || (d0 < 0.0 && d1 > 0.0))
			{
				cuts.push_back((float)(length * (d0 / (d0 - d1))));
			}
		}

		std::sort(cuts.begin(), cuts.end());
		cuts.erase(std::unique(cuts.begin(), cuts.end()), cuts.end());
		gathered.clear();

		for (size_t cut = 0; cut + 1u < cuts.size(); cut++)
		{
			float const from = cuts[cut], to = cuts[cut + 1u];

			if (from < 0.0f || to > in.length)
			{
				continue;
			}

			double const p0 = (double)from / length, p1 = (double)to / length;
			double const a0 = in.aFrom + p0 * (in.aTo - in.aFrom), a1 = in.aFrom + p1 * (in.aTo - in.aFrom), b0 = in.bFrom + p0 * (in.bTo - in.bFrom), b1 = in.bFrom + p1 * (in.bTo - in.bFrom);
			int32_t door = kAvPxPairsNone;

			stands.clear();
			made->workDone += 1 + (long long)onIt.size();

			for (AvPxPairsOn const &on : onIt)
			{
				if (on.from > from || on.to < to)
				{
					continue;
				}

				if (on.door >= 0)
				{
					door = (door == kAvPxPairsNone || on.door < door) ? on.door : door;
					continue;
				}

				AvPxPairsStands const one = { on.top, on.foot, kAvPxPairsNone };

				stands.push_back(one);
			}

			AvPxPairsPiece const answer = AvPxPairs_PieceOf(places[(size_t)in.a], places[(size_t)in.b], a0, a1, b0, b1, stands);

			made->slopingSills += answer.sloping ? 1 : 0;
			AvPxPairs_Gather(&gathered, door, answer, (double)to - (double)from, 0.5 * (fabs(b0 - a0) + fabs(b1 - a1)));
		}

		made->shutByWalls += AvPxPairs_Write(&gathered, in.a, in.b, kAvPxPairsInACell, cellSize, places, made) ? 0 : 1;
	}

	// EACH END'S SHARE of its place: the way's width over the widths of all that place's ways; and how many ways each place has
	{
		std::vector<double> widths(count, 0.0);
		std::vector<int32_t> waysOf(count, 0);

		for (AvPxPairsWay const &way : made->ways)
		{
			widths[(size_t)way.a] += (double)way.width;
			widths[(size_t)way.b] += (double)way.width;
			waysOf[(size_t)way.a]++;
			waysOf[(size_t)way.b]++;
		}

		for (AvPxPairsWay &way : made->ways)
		{
			way.shareA = widths[(size_t)way.a] > 0.0 ? (float)((double)way.width / widths[(size_t)way.a]) : 0.0f;
			way.shareB = widths[(size_t)way.b] > 0.0 ? (float)((double)way.width / widths[(size_t)way.b]) : 0.0f;
		}

		for (size_t p = 0; p < count; p++)
		{
			made->mostWaysOfAPlace = std::max(made->mostWaysOfAPlace, (int)waysOf[p]);
			made->placesWithNoWay += (good[p] && waysOf[p] == 0) ? 1 : 0;
		}
	}

	return true;
}

#endif
