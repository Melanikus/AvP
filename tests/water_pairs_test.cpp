// The test for avpx/game/weather-water/water_pairs.h: THE ONE RULE OF NEIGHBOURS of the water's field.
// What must hold: two places in cells side by side pass water when their floors meet along the cells' common side, and the length they share is the
// way's width; a wall stops them only where it rises above the higher of the two grounds (a riser between them is the step itself, a lintel hangs over
// the way); within one cell of rise they are a level pair, further apart a fall from the higher to the lower, which fills back only when the lower
// place's own room reaches the higher floor; stacked floors pair with their own storey; a place can be given water from one side by two places, and
// both are counted; and whatever a level gives that is no number or no place of the map is refused alone (Tao 3). Written 2026-12-29 for the AvP
// port. The program gives back a non-zero result if any check failed. It runs none of the game.

#include <math.h>
#include <stdio.h>

#include <limits>
#include <string>
#include <vector>

#include "water_pairs.h"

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

// the sides, in the table's order
static int const kPlusX = 0, kMinusX = 1, kPlusZ = 2, kMinusZ = 3;
static double const kCell = 1000.0;

// a place of a cell at a height, open to the sky, with one stretch on each side named (from, to along that side, mm)
static AvPxPairsPlace Place(int cell, double ground)
{
	AvPxPairsPlace p;

	p.cell = cell;
	p.ground = ground;
	return p;
}

static AvPxPairsPlace &Reaches(AvPxPairsPlace &p, int side, float from = 0.0f, float to = 1000.0f)
{
	AvPxPairsStretch s;

	s.from = from;
	s.to = to;
	p.side[side].push_back(s);
	return p;
}

static AvPxPairsWall Wall(int cell, int side, float from, float to, double top, double foot)
{
	AvPxPairsWall w;

	w.cell = cell;
	w.side = side;
	w.from = from;
	w.to = to;
	w.top = top;
	w.foot = foot;
	return w;
}

// a map of two cells side by side along x: cell 0 and cell 1; the places given, and the walls
static bool Make(std::vector<AvPxPairsPlace> const &places, std::vector<AvPxPairsWall> const &walls, AvPxPairsMade *made)
{
	return AvPxPairs_Make(2, 1, kCell, places, walls, made);
}

int main()
{
	printf("the one rule of neighbours\n");

	// 1. two flat cells of one floor
	{
		std::vector<AvPxPairsPlace> places = { Place(0, 0.0), Place(1, 0.0) };
		AvPxPairsMade made;

		Reaches(places[0], kPlusX);
		Reaches(places[1], kMinusX);

		bool const ok = Make(places, {}, &made);

		Check(ok && made.level.size() == 8 && made.level[0 * 4 + kPlusX] == 1 && made.level[1 * 4 + kMinusX] == 0, "two flat cells of one floor are a level pair, each the other's partner");
		Check(ok && made.width.size() == 8 && made.width[0 * 4 + kPlusX] == 1000.0f && made.width[1 * 4 + kMinusX] == 1000.0f, "and the way is as wide as the whole side");
		Check(ok && made.levelPairs == 1 && made.falls == 0 && made.stoppedByWall == 0, "one level pair, no fall, nothing stopped");
		Check(ok && made.level[0 * 4 + kMinusX] == kAvPxPairsNone && made.level[0 * 4 + kPlusZ] == kAvPxPairsNone, "and a side with no cell beyond it has no partner");
	}

	// 2. a doorway 600 mm wide in a wall on the cells' side
	{
		std::vector<AvPxPairsPlace> places = { Place(0, 0.0), Place(1, 0.0) };
		std::vector<AvPxPairsWall> walls = { Wall(0, kPlusX, 0.0f, 200.0f, -3000.0, 0.0), Wall(1, kMinusX, 800.0f, 1000.0f, -3000.0, 0.0) };
		AvPxPairsMade made;

		Reaches(places[0], kPlusX);
		Reaches(places[1], kMinusX);

		bool const ok = Make(places, walls, &made);

		Check(ok && made.level[0 * 4 + kPlusX] == 1 && made.width[0 * 4 + kPlusX] == 600.0f, "a doorway 600 mm wide in a wall: a level pair of width 600 (a wall named from either cell's side counts)");
	}

	// 3. a wall along the whole side
	{
		std::vector<AvPxPairsPlace> places = { Place(0, 0.0), Place(1, 0.0) };
		AvPxPairsMade made;

		Reaches(places[0], kPlusX);
		Reaches(places[1], kMinusX);

		bool const ok = Make(places, { Wall(0, kPlusX, 0.0f, 1000.0f, -3000.0, 0.0) }, &made);

		Check(ok && made.level[0 * 4 + kPlusX] == kAvPxPairsNone && made.fallTo[0 * 4 + kPlusX] == kAvPxPairsNone && made.levelPairs == 0, "a wall along the whole side between two open floors: no pair");
		Check(ok && made.stoppedByWall == 1, "and it is counted as stopped by a wall");
	}

	// 3b. what is no wall: the riser of a step, and a lintel
	{
		std::vector<AvPxPairsPlace> places = { Place(0, -300.0), Place(1, 0.0) };
		AvPxPairsMade made;

		Reaches(places[0], kPlusX);
		Reaches(places[1], kMinusX);

		// the riser spans from the lower ground (0) up to the higher (-300); the lintel hangs from -3000 down to -2000, over both
		bool const ok = Make(places, { Wall(0, kPlusX, 0.0f, 1000.0f, -300.0, 0.0), Wall(0, kPlusX, 0.0f, 1000.0f, -3000.0, -2000.0) }, &made);

		Check(ok && made.level[0 * 4 + kPlusX] == 1 && made.width[0 * 4 + kPlusX] == 1000.0f && made.stoppedByWall == 0,
			"a face that only spans from the lower ground to the higher (a riser) and one whose foot hangs over the way (a lintel) stop nothing");
	}

	// 4. a step, a drop, and the filling back
	{
		std::vector<AvPxPairsPlace> places = { Place(0, -300.0), Place(1, 0.0) };
		AvPxPairsMade made;

		Reaches(places[0], kPlusX);
		Reaches(places[1], kMinusX);
		Check(Make(places, {}, &made) && made.level[0 * 4 + kPlusX] == 1 && made.falls == 0, "a step of 300 mm is a level pair (within one cell of rise)");

		places[0].ground = -1000.0;
		Check(Make(places, {}, &made) && made.level[0 * 4 + kPlusX] == 1, "a step of exactly one cell of rise is still a level pair");

		places[0].ground = -3000.0;

		bool const ok = Make(places, {}, &made);

		Check(ok && made.level[0 * 4 + kPlusX] == kAvPxPairsNone && made.fallTo[0 * 4 + kPlusX] == 1 && made.falls == 1, "a drop of 3 m is a fall from the higher place to the lower");
		Check(ok && made.fallTo[1 * 4 + kMinusX] == kAvPxPairsNone && made.level[1 * 4 + kMinusX] == kAvPxPairsNone, "and the lower place has no way up it of its own");
		Check(ok && made.fillsBack[0 * 4 + kPlusX] == 1, "the lower place open to the sky fills back up the fall once its pool has risen (its room reaches the brink)");

		places[1].roofed = true;
		places[1].room = 2000.0;
		Check(Make(places, {}, &made) && made.fallTo[0 * 4 + kPlusX] == 1 && made.fillsBack[0 * 4 + kPlusX] == 0, "with a ceiling 2 m over the lower floor, under the brink: one way for ever");

		places[1].room = 3000.0;
		Check(Make(places, {}, &made) && made.fillsBack[0 * 4 + kPlusX] == 1, "with its room up to the brink exactly: it fills back");
	}

	// 5. a balcony over a doorway: the room's floor takes from the yard (level) and from the balcony over the yard (a fall), on one side
	{
		std::vector<AvPxPairsPlace> places = { Place(0, 0.0), Place(0, -3000.0), Place(1, 0.0) };
		AvPxPairsMade made;

		Reaches(places[0], kPlusX);
		Reaches(places[1], kPlusX);
		Reaches(places[2], kMinusX);

		bool const ok = Make(places, {}, &made);

		Check(ok && made.level[0 * 4 + kPlusX] == 2 && made.level[2 * 4 + kMinusX] == 0, "a balcony over a doorway: the yard and the room are the level pair");
		Check(ok && made.fallTo[1 * 4 + kPlusX] == 2, "and the balcony falls onto the room's floor on the same side");
		Check(ok && made.mostGivers == 2 && made.placesWithTwoGivers == 1, "so one place is given water from one side by two places, and that is counted");
	}

	// 5b. a brink over two floors: the fall lands on the first floor under it, whatever order the places come in
	{
		std::vector<AvPxPairsPlace> places = { Place(0, -6000.0), Place(1, 0.0), Place(1, -3000.0) };
		AvPxPairsMade made;

		Reaches(places[0], kPlusX);
		Reaches(places[1], kMinusX);
		Reaches(places[2], kMinusX);

		bool const ok = Make(places, {}, &made);

		Check(ok && made.fallTo[0 * 4 + kPlusX] == 2 && made.falls == 1, "a brink over two floors falls onto the higher of them (the first floor under it), not the one given first");
		Check(ok && made.mostGivers == 1 && made.placesWithTwoGivers == 0, "and the floor under that one is given nothing by it");
	}

	// 6. stacked floors on both sides: each storey pairs with its own
	{
		std::vector<AvPxPairsPlace> places = { Place(0, 0.0), Place(0, -3000.0), Place(1, -3000.0), Place(1, 0.0) };
		AvPxPairsMade made;

		Reaches(places[0], kPlusX);
		Reaches(places[1], kPlusX);
		Reaches(places[2], kMinusX);
		Reaches(places[3], kMinusX);

		bool const ok = Make(places, {}, &made);

		Check(ok && made.level[0 * 4 + kPlusX] == 3 && made.level[1 * 4 + kPlusX] == 2 && made.level[2 * 4 + kMinusX] == 1 && made.level[3 * 4 + kMinusX] == 0,
			"a corridor of two storeys: each storey pairs with its own, in whatever order the places come");
		Check(ok && made.levelPairs == 2 && made.falls == 0 && made.mostGivers == 1, "two level pairs, no fall, no place with two givers on a side");
		Check(ok && made.tried == 4, "and four pairs of places were looked at for it: the two of one cell against the two of the other");
	}

	// 6b. two places equally near in height: the longer overlap wins
	{
		std::vector<AvPxPairsPlace> places = { Place(0, 0.0), Place(1, 100.0), Place(1, -100.0) };
		AvPxPairsMade made;

		Reaches(places[0], kPlusX);
		Reaches(places[1], kMinusX, 0.0f, 300.0f);
		Reaches(places[2], kMinusX, 300.0f, 1000.0f);

		bool const ok = Make(places, {}, &made);

		Check(ok && made.level[0 * 4 + kPlusX] == 2, "two places equally near in height across a side: the partner is the one whose stretch overlaps the longer");
	}

	// 7. a sliver's way, and floors that do not meet
	{
		std::vector<AvPxPairsPlace> places = { Place(0, 0.0), Place(1, 0.0) };
		AvPxPairsMade made;

		Reaches(places[0], kPlusX, 0.0f, 3.0f);
		Reaches(places[1], kMinusX);
		Check(Make(places, {}, &made) && made.level[0 * 4 + kPlusX] == 1 && made.width[0 * 4 + kPlusX] == 3.0f, "a sliver's way is as wide as its own stretch, 3 mm");

		places[1].side[kMinusX].clear();
		Reaches(places[1], kMinusX, 500.0f, 1000.0f);
		Check(Make(places, {}, &made) && made.level[0 * 4 + kPlusX] == kAvPxPairsNone && made.stoppedByWall == 0, "two floors whose stretches on the common side do not overlap are no pair (and no wall stopped them)");
	}

	// 7b. along z as along x, and a map of one row and one column
	{
		std::vector<AvPxPairsPlace> places = { Place(0, 0.0), Place(1, 0.0) };
		AvPxPairsMade made;

		Reaches(places[0], kPlusZ);
		Reaches(places[1], kMinusZ);

		bool const ok = AvPxPairs_Make(1, 2, kCell, places, {}, &made);

		Check(ok && made.level[0 * 4 + kPlusZ] == 1 && made.level[1 * 4 + kMinusZ] == 0, "two cells side by side along z pair as two along x do");

		Reaches(places[0], kPlusX);
		Reaches(places[1], kMinusX);
		Check(AvPxPairs_Make(2, 1, kCell, places, {}, &made) && made.level[0 * 4 + kPlusZ] == kAvPxPairsNone && made.level[0 * 4 + kPlusX] == 1,
			"the same two places on a map two across: the pair is the x one, and the z stretches reach no cell");
	}

	// 8. hostile input: refused alone, counted, the rest made
	{
		float const none = std::numeric_limits<float>::quiet_NaN();
		std::vector<AvPxPairsPlace> places = { Place(0, 0.0), Place(1, 0.0), Place(1, (double)none), Place(7, 0.0), Place(1, 0.0) };
		AvPxPairsMade made;

		Reaches(places[0], kPlusX);
		Reaches(places[1], kMinusX);
		Reaches(places[2], kMinusX);
		Reaches(places[3], kMinusX);
		Reaches(places[4], kMinusX, 700.0f, 200.0f);   // (from past to: no stretch)
		Reaches(places[4], kMinusX, none, 500.0f);
		Reaches(places[4], kMinusX, -5.0f, 2000.0f);   // (past the side's ends: no stretch)

		bool const ok = Make(places, { Wall(0, kPlusX, none, 1000.0f, -3000.0, 0.0), Wall(9, kPlusX, 0.0f, 1000.0f, -3000.0, 0.0), Wall(0, 5, 0.0f, 1000.0f, -3000.0, 0.0) }, &made);

		Check(ok && made.level[0 * 4 + kPlusX] == 1 && made.levelPairs == 1, "with hostile places and walls beside them the good pair is still made");
		Check(ok && made.placesRefused == 2, "a place whose ground is no number and a place in a cell off the map are refused alone, and counted");
		Check(ok && made.stretchesRefused == 3, "a stretch that runs backwards, one that is no number and one past the side's ends are refused alone, and counted");
		Check(ok && made.wallsRefused == 3, "a wall that is no number, one in a cell off the map and one on a side that is none are refused alone, and counted");
		Check(ok && made.level[2 * 4 + kMinusX] == kAvPxPairsNone && made.level[3 * 4 + kMinusX] == kAvPxPairsNone && made.level[4 * 4 + kMinusX] == kAvPxPairsNone, "and none of the refused has a partner");
	}

	// 8b. a map that is none
	{
		std::vector<AvPxPairsPlace> places = { Place(0, 0.0) };
		AvPxPairsMade made;

		Check(!AvPxPairs_Make(0, 1, kCell, places, {}, &made) && !AvPxPairs_Make(2, -1, kCell, places, {}, &made), "a map with no cells across or along makes nothing");
		Check(!AvPxPairs_Make(2, 1, 0.0, places, {}, &made) && !AvPxPairs_Make(2, 1, (double)std::numeric_limits<float>::quiet_NaN(), places, {}, &made), "nor does a cell with no size, or one that is no number");
		Check(!AvPxPairs_Make(2, 1, kCell, places, {}, nullptr), "nor a call with nowhere to put the table");
	}

	// 9. what one sends the other gets: on a field of chance every level partner's partner back is the place itself, and no place falls onto a higher one
	{
		unsigned seed = 12345u;
		auto const next = [&seed]() { seed = seed * 1664525u + 1013904223u; return (seed >> 8) & 0xffffu; };
		int const across = 6, along = 5;
		std::vector<AvPxPairsPlace> places;
		std::vector<AvPxPairsWall> walls;

		for (int c = 0; c < across * along; c++)
		{
			int const stack = 1 + (int)(next() % 3u);

			for (int s = 0; s < stack; s++)
			{
				AvPxPairsPlace p = Place(c, -(double)(next() % 5u) * 700.0 - (double)s * 3000.0);

				for (int side = 0; side < 4; side++)
				{
					float const from = (float)(next() % 600u);

					Reaches(p, side, from, from + 1.0f + (float)(next() % 400u));
				}

				p.roofed = next() % 2u == 0u;
				p.room = 500.0 + (double)(next() % 4000u);
				places.push_back(p);
			}

			if (next() % 3u == 0u)
			{
				walls.push_back(Wall(c, (int)(next() % 4u), (float)(next() % 500u), 500.0f + (float)(next() % 500u), -9000.0, 0.0));
			}
		}

		AvPxPairsMade made;
		bool const ok = AvPxPairs_Make(across, along, kCell, places, walls, &made);
		int notBack = 0, fallsUp = 0, levelTooFar = 0, widthsApart = 0;

		for (size_t p = 0; ok && p < places.size(); p++)
		{
			for (int side = 0; side < 4; side++)
			{
				int const back = side ^ 1;
				int32_t const q = made.level[p * 4 + (size_t)side], f = made.fallTo[p * 4 + (size_t)side];

				if (q >= 0)
				{
					notBack += made.level[(size_t)q * 4 + (size_t)back] == (int32_t)p ? 0 : 1;
					levelTooFar += fabs(places[p].ground - places[(size_t)q].ground) <= kCell ? 0 : 1;
					widthsApart += made.width[p * 4 + (size_t)side] == made.width[(size_t)q * 4 + (size_t)back] ? 0 : 1;
				}

				if (f >= 0)
				{
					fallsUp += places[(size_t)f].ground > places[p].ground ? 0 : 1;
				}
			}
		}

		Check(ok && made.levelPairs > 10 && made.falls > 10, "a field of chance (30 cells, up to three floors each, walls) makes level pairs and falls");
		Check(ok && notBack == 0 && widthsApart == 0, "every level partner's partner back is the place itself, with the same width both ways");
		Check(ok && levelTooFar == 0 && fallsUp == 0, "no level pair is further apart than a cell of rise, and no place falls onto a higher one");
	}

	printf("%d checks, %d failed\n", checksRun, checksFailed);
	return checksFailed ? 1 : 0;
}
