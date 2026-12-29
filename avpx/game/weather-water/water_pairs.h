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
//   other's place across. So a storey passes to its own storey and never through the floor to the one under it; a corridor passes to each of two rooms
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
// list here is as long as what is given needs, counted first: nothing is as long as the map, and nothing has a picked most.
//
// THE WORK IS COUNTED BEFORE IT IS DONE. On a level as levels are, the making is near to a step a place. A level built to hurt can stack many floors
// in two cells side by side, each reaching the side in many stretches, with many things standing between. So, once the places and what stands are in
// their order and before any side is cut, the work of every side and of every edge inside a cell is added up from its own counts
// (AvPxPairsMade::work), and when it passes THE BUDGET THE CALLER GIVES, NOTHING is made: false, with the sum and the refusal said. The budget is no
// figure of this rule's: it is the level loader's one bound of work, given in. The count is in steps, never in time, so the same level is taken or
// refused on every machine. It is an upper count: what the making then does is never more. Nothing of the game is in here, so a test reaches it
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
	return IsRealNumber(s.from) && IsRealNumber(s.to) && IsRealNumber(s.yFrom) && IsRealNumber(s.yTo) && s.from >= 0.0f && (double)s.to <= cellSize && s.from < s.to;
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
inline void AvPxPairs_Gather(std::vector<AvPxPairsGathered> *gathered, int32_t door, AvPxPairsPiece const &piece, double length, double apart)
{
	size_t g = 0;

	while (g < gathered->size() && (*gathered)[g].door != door)
	{
		g++;
	}

	if (g == gathered->size())
	{
		AvPxPairsGathered one;

		one.door = door;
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
	(void)cellsX; (void)cellsZ; (void)cellSize; (void)places; (void)walls; (void)insides; (void)workBudget;

	if (made)
	{
		*made = AvPxPairsMade();
	}

	return false;   // (the third form is not written yet: its rows come first)
}

#endif
