// The test for avpx/game/weather-water/water_pairs.h: THE ONE RULE OF NEIGHBOURS of the water's field.
// What must hold: two places in cells side by side have a way where, on a piece of the cells' common side, either is the other's place across, told by
// how far apart their two EDGES are there (so a storey passes to its own storey, a corridor to each of two rooms, and two cells of one ramp are level
// whatever their mean grounds); an edge inside a cell is a way too; a way's crest is said as the card steps water, the higher mean ground lifted by what
// stands on the edge (a kerb, a sill and a parapet are weirs; a riser and a lintel lift nothing, and a lintel's foot is the top of the opening); walls
// shut a piece only when they leave no opening; each way says who can send over it and what share of each of its places it is; a door's face makes a way
// of its own; the work is counted before it is done; and whatever a level gives that is no number or no place of the map is refused alone (Tao 3).
// Written 2026-12-29 for the AvP port. The program gives back a non-zero result if any check failed. It runs none of the game.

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

// the sides, in order
static int const kPlusX = 0, kMinusX = 1, kPlusZ = 2, kMinusZ = 3;
static double const kCell = 1000.0;
static long long const kPlenty = std::numeric_limits<long long>::max();   // a budget of work no level here comes near: the rows of the rule are not about it

// a place of a cell at a height, open to the sky
static AvPxPairsPlace Place(int cell, double ground)
{
	AvPxPairsPlace p;

	p.cell = cell;
	p.ground = ground;
	return p;
}

// the same place under a ceiling, with so much room
static AvPxPairsPlace Roofed(int cell, double ground, double room)
{
	AvPxPairsPlace p = Place(cell, ground);

	p.roofed = true;
	p.room = room;
	return p;
}

// a stretch of a side its floor reaches, its edge at its own ground
static AvPxPairsPlace &Reaches(AvPxPairsPlace &p, int side, float from = 0.0f, float to = 1000.0f)
{
	AvPxPairsStretch s;

	s.from = from;
	s.to = to;
	s.yFrom = s.yTo = p.ground;
	p.side[side].push_back(s);
	return p;
}

// the same with the edge's own heights at its two ends
static AvPxPairsPlace &ReachesAt(AvPxPairsPlace &p, int side, float from, float to, double yFrom, double yTo)
{
	AvPxPairsStretch s;

	s.from = from;
	s.to = to;
	s.yFrom = yFrom;
	s.yTo = yTo;
	p.side[side].push_back(s);
	return p;
}

static AvPxPairsWall Wall(int cell, int side, float from, float to, double top, double foot, int32_t door = kAvPxPairsNone)
{
	AvPxPairsWall w;

	w.cell = cell;
	w.side = side;
	w.from = from;
	w.to = to;
	w.top = top;
	w.foot = foot;
	w.door = door;
	return w;
}

static AvPxPairsOn On(float from, float to, double top, double foot, int32_t door = kAvPxPairsNone)
{
	AvPxPairsOn on;

	on.from = from;
	on.to = to;
	on.top = top;
	on.foot = foot;
	on.door = door;
	return on;
}

// an edge inside a cell between two places, each level along it
static AvPxPairsInside Inside(int32_t a, int32_t b, float length, double aHeight, double bHeight, std::vector<AvPxPairsOn> const &on = {})
{
	AvPxPairsInside in;

	in.a = a;
	in.b = b;
	in.length = length;
	in.aFrom = in.aTo = aHeight;
	in.bFrom = in.bTo = bHeight;
	in.on = on;
	return in;
}

// a map of two cells side by side along x: cell 0 and cell 1; the places given, and what stands
static bool Make(std::vector<AvPxPairsPlace> const &places, std::vector<AvPxPairsWall> const &walls, AvPxPairsMade *made)
{
	return AvPxPairs_Make(2, 1, kCell, places, walls, {}, kPlenty, made);
}

// two places across the side between cell 0 and cell 1, each reaching all of it: the first in cell 0, the second in cell 1
static std::vector<AvPxPairsPlace> Two(AvPxPairsPlace a, AvPxPairsPlace b)
{
	Reaches(a, kPlusX);
	Reaches(b, kMinusX);
	return { a, b };
}

// the one way made, when there is exactly one; else a way that is none
static AvPxPairsWay OnlyWay(AvPxPairsMade const &made)
{
	return made.ways.size() == 1 ? made.ways[0] : AvPxPairsWay();
}

// the way between two places with that door (none: no door), or a way that is none
static AvPxPairsWay WayOf(AvPxPairsMade const &made, int32_t a, int32_t b, int32_t door = kAvPxPairsNone)
{
	for (AvPxPairsWay const &way : made.ways)
	{
		if (way.a == a && way.b == b && way.door == door)
		{
			return way;
		}
	}

	return AvPxPairsWay();
}

static bool Near(float a, float b)
{
	return fabsf(a - b) < 1.0e-5f;
}

int main()
{
	printf("the one rule of neighbours\n");

	// 1. two flat cells of one floor
	{
		AvPxPairsMade made;
		bool const ok = Make(Two(Place(0, 0.0), Place(1, 0.0)), {}, &made);

		Check(ok && made.ways.size() == 1 && OnlyWay(made).a == 0 && OnlyWay(made).b == 1 && OnlyWay(made).where == kAvPxPairsAlongX && OnlyWay(made).level == 1, "two flat cells of one floor have one way, a level one, along x");
		Check(ok && OnlyWay(made).width == 1000.0f && OnlyWay(made).crest == 0.0 && OnlyWay(made).fromA == 1 && OnlyWay(made).fromB == 1, "as wide as the whole side, its crest the floor itself, and either end can send over it");
		Check(ok && OnlyWay(made).hasTop == 0 && OnlyWay(made).door == kAvPxPairsNone && Near(OnlyWay(made).shareA, 1.0f) && Near(OnlyWay(made).shareB, 1.0f), "open above, no door's, and the whole of each place's ways");
		Check(ok && made.shutByWalls == 0 && made.waysOverAWall == 0 && made.mostWaysOfAPlace == 1 && made.placesWithNoWay == 0, "nothing shut, nothing over a wall, one way a place");
	}

	// 2. a doorway 600 mm wide in a wall on the cells' side
	{
		std::vector<AvPxPairsWall> const walls = { Wall(0, kPlusX, 0.0f, 200.0f, -3000.0, 0.0), Wall(1, kMinusX, 800.0f, 1000.0f, -3000.0, 0.0) };
		AvPxPairsMade made;
		bool const ok = Make(Two(Roofed(0, 0.0, 2500.0), Roofed(1, 0.0, 2500.0)), walls, &made);

		Check(ok && OnlyWay(made).width == 600.0f && OnlyWay(made).crest == 0.0 && OnlyWay(made).level == 1, "a doorway 600 mm wide in a wall: a level way of width 600 (a wall named from either cell's side counts)");
		Check(ok && OnlyWay(made).hasTop == 1 && OnlyWay(made).top == -2500.0 && made.waysWithATop == 1, "and its opening's top is the two rooms' ceiling");
	}

	// 3. a wall along the whole side, up to the ceiling
	{
		AvPxPairsMade made;
		bool const ok = Make(Two(Roofed(0, 0.0, 2500.0), Roofed(1, 0.0, 2500.0)), { Wall(0, kPlusX, 0.0f, 1000.0f, -3000.0, 0.0) }, &made);

		Check(ok && made.ways.empty() && made.shutByWalls == 1 && made.placesWithNoWay == 2, "a wall along the whole side between two rooms, up past their ceilings: no way, counted as shut");
	}

	// 3a. the same wall under open sky is a weir; between a street and a room it shuts the room
	{
		std::vector<AvPxPairsPlace> places = Two(Place(0, 0.0), Place(1, 0.0));
		std::vector<AvPxPairsWall> const walls = { Wall(0, kPlusX, 0.0f, 1000.0f, -3000.0, 0.0) };
		AvPxPairsMade made;

		Check(Make(places, walls, &made) && OnlyWay(made).crest == -3000.0 && OnlyWay(made).width == 1000.0f && OnlyWay(made).fromA == 1 && OnlyWay(made).fromB == 1 && made.waysOverAWall == 1 && OnlyWay(made).hasTop == 0,
			"between two floors under open sky the same wall is a weir: a way, its crest the wall's top, open above");

		places[1].roofed = true;
		places[1].room = 2500.0;
		Check(Make(places, walls, &made) && made.ways.empty() && made.shutByWalls == 1, "between a street and a room whose ceiling is under the wall's top: no way (the room is shut, whatever stands in the street)");
		Check(Make(places, { Wall(0, kPlusX, 0.0f, 1000.0f, -2000.0, 0.0) }, &made) && OnlyWay(made).crest == -2000.0 && OnlyWay(made).fromA == 1 && OnlyWay(made).fromB == 1 && OnlyWay(made).top == -2500.0,
			"with the wall's top under the room's ceiling (an opening over it): a way, its crest the wall's top, its top the ceiling");

		places[0].roofed = true;
		places[0].room = 4000.0;
		places[1].room = 2000.0;
		Check(Make(places, walls, &made) && made.ways.empty() && made.shutByWalls == 1, "a wall whose top is over one room's ceiling and under the other's leaves no opening: the lower ceiling is the top of it");
	}

	// 3b. what is no wall: the riser of a step, and a lintel
	{
		AvPxPairsMade made;

		// the riser spans from the lower ground (0) up to the higher (-300); the lintel hangs from -3000 down to -2000, over both
		bool const ok = Make(Two(Roofed(0, -300.0, 2500.0), Roofed(1, 0.0, 2500.0)), { Wall(0, kPlusX, 0.0f, 1000.0f, -300.0, 0.0), Wall(0, kPlusX, 0.0f, 1000.0f, -3000.0, -2000.0) }, &made);

		Check(ok && OnlyWay(made).level == 1 && OnlyWay(made).width == 1000.0f && OnlyWay(made).crest == -300.0 && made.shutByWalls == 0 && made.waysOverAWall == 0,
			"a face that only spans from the lower floor to the higher (a riser) and one whose foot hangs over the way (a lintel) lift nothing: the crest is the higher floor");
		Check(ok && OnlyWay(made).hasTop == 1 && OnlyWay(made).top == -2000.0, "and the lintel's foot is the top of the opening (it hangs lower than the ceilings)");
	}

	// 3c. low walls are weirs: a kerb, a sill, a kerb beside a gap
	{
		std::vector<AvPxPairsPlace> const places = Two(Roofed(0, 0.0, 2500.0), Roofed(1, 0.0, 2500.0));
		AvPxPairsMade made;

		Check(Make(places, { Wall(0, kPlusX, 0.0f, 1000.0f, -100.0, 0.0) }, &made) && OnlyWay(made).level == 1 && OnlyWay(made).crest == -100.0 && OnlyWay(made).width == 1000.0f
			&& OnlyWay(made).fromA == 1 && OnlyWay(made).fromB == 1 && made.waysOverAWall == 1, "a kerb 100 mm high along the whole side between two level floors: a level way, its crest 100 mm over them");

		Check(Make(places, { Wall(0, kPlusX, 0.0f, 200.0f, -3000.0, 0.0), Wall(0, kPlusX, 800.0f, 1000.0f, -3000.0, 0.0), Wall(1, kMinusX, 200.0f, 800.0f, -50.0, 0.0) }, &made)
			&& OnlyWay(made).crest == -50.0 && OnlyWay(made).width == 600.0f, "a doorway with a sill 50 mm high: a way 600 wide, the sill's top its crest");

		Check(Make(places, { Wall(0, kPlusX, 0.0f, 500.0f, -100.0, 0.0) }, &made) && OnlyWay(made).crest == 0.0 && OnlyWay(made).width == 500.0f && made.waysOverAWall == 0,
			"a kerb along half the side: the way is the gap beside it, its crest the floor");
	}

	// 3d. a wall standing on a wall, and one whose foot hangs over it
	{
		std::vector<AvPxPairsPlace> const places = Two(Roofed(0, 0.0, 2500.0), Roofed(1, 0.0, 2500.0));
		AvPxPairsWall const kerb = Wall(0, kPlusX, 0.0f, 1000.0f, -100.0, 0.0);
		AvPxPairsMade made;

		Check(Make(places, { Wall(0, kPlusX, 0.0f, 1000.0f, -400.0, -100.0), kerb }, &made) && OnlyWay(made).crest == -400.0, "a wall standing on a kerb lifts the crest to its own top, in whatever order they are given");
		Check(Make(places, { kerb, Wall(0, kPlusX, 0.0f, 1000.0f, -400.0, -100.5) }, &made) && OnlyWay(made).crest == -400.0, "so does one whose foot is half a mm over the kerb (under the level's unit)");
		Check(Make(places, { kerb, Wall(0, kPlusX, 0.0f, 1000.0f, -400.0, -160.0) }, &made) && OnlyWay(made).crest == -100.0 && OnlyWay(made).hasTop == 1 && OnlyWay(made).top == -160.0,
			"one whose foot hangs 60 mm over the kerb leaves the way between them: the crest is the kerb's top, the opening's top that foot");
		Check(Make(places, { kerb, Wall(0, kPlusX, 0.0f, 1000.0f, -2500.0, -100.0) }, &made) && made.ways.empty() && made.shutByWalls == 1, "and a wall on the kerb up to the ceiling exactly shuts it");
		Check(Make(Two(Roofed(0, 0.0, 0.0), Roofed(1, 0.0, 0.0)), { kerb }, &made) && made.ways.empty() && made.shutByWalls == 1, "two places with no room at all under their ceilings and a kerb between them: neither can send over it, so it is no way");
	}

	// 4. by their heights: a step, a drop, and who can send
	{
		AvPxPairsMade made;

		Check(Make(Two(Place(0, -300.0), Place(1, 0.0)), {}, &made) && OnlyWay(made).level == 1 && OnlyWay(made).crest == -300.0, "a step of 300 mm is a level way, its crest the higher floor");
		Check(Make(Two(Place(0, -1000.0), Place(1, 0.0)), {}, &made) && OnlyWay(made).level == 1, "a step of exactly one cell of rise is still level");

		std::vector<AvPxPairsPlace> places = Two(Place(0, -3000.0), Place(1, 0.0));

		Check(Make(places, {}, &made) && OnlyWay(made).level == 0 && OnlyWay(made).crest == -3000.0 && OnlyWay(made).fromA == 1 && OnlyWay(made).fromB == 1,
			"a drop of 3 m is a fall, its crest the brink; the lower place open to the sky can send back up it once its pool has risen");

		places[1].roofed = true;
		places[1].room = 2000.0;
		Check(Make(places, {}, &made) && OnlyWay(made).fromA == 1 && OnlyWay(made).fromB == 0 && OnlyWay(made).hasTop == 0, "with a ceiling 2 m over the lower floor, under the brink: the way is there, one way for ever, and that ceiling is no top of it");
		Check(Make(places, { Wall(0, kPlusX, 0.0f, 1000.0f, -3050.0, -3000.0) }, &made) && OnlyWay(made).crest == -3050.0 && OnlyWay(made).fromA == 1 && OnlyWay(made).fromB == 0,
			"a kerb 50 mm high on that brink does not shut it: a ceiling under the higher floor is no measure of the opening");

		places[1].room = 3000.0;
		Check(Make(places, {}, &made) && OnlyWay(made).fromB == 1, "with its room up to the brink exactly: it can send back");
	}

	// 5. a balcony over a doorway: the room's floor takes from the yard (level) and from the balcony over the yard (a fall), on one side
	{
		std::vector<AvPxPairsPlace> places = { Place(0, 0.0), Place(0, -3000.0), Place(1, 0.0) };
		AvPxPairsMade made;

		Reaches(places[0], kPlusX);
		Reaches(places[1], kPlusX);
		Reaches(places[2], kMinusX);

		bool const ok = Make(places, {}, &made);

		Check(ok && made.ways.size() == 2 && WayOf(made, 0, 2).level == 1 && WayOf(made, 1, 2).level == 0 && WayOf(made, 1, 2).width == 1000.0f, "a balcony over a doorway: the yard and the room have a level way, the balcony and the room a fall");
		Check(ok && made.mostWaysOfAPlace == 2 && Near(WayOf(made, 0, 2).shareB, 0.5f) && Near(WayOf(made, 1, 2).shareB, 0.5f) && Near(WayOf(made, 0, 2).shareA, 1.0f),
			"the room has two ways, each half of its ways; the yard's one way is all of its");
	}

	// 5b. a brink over two floors: the fall lands on the first floor under it, whatever order the places come in
	{
		std::vector<AvPxPairsPlace> places = { Place(0, -6000.0), Place(1, 0.0), Place(1, -3000.0) };
		AvPxPairsMade made;

		Reaches(places[0], kPlusX);
		Reaches(places[1], kMinusX);
		Reaches(places[2], kMinusX);

		bool const ok = Make(places, {}, &made);

		Check(ok && made.ways.size() == 1 && OnlyWay(made).a == 0 && OnlyWay(made).b == 2 && made.placesWithNoWay == 1, "a brink over two floors falls onto the higher of them (the first floor under it); there is no way from it to the floor under that one");
	}

	// 6. stacked floors on both sides: each storey with its own
	{
		std::vector<AvPxPairsPlace> places = { Place(0, 0.0), Place(0, -3000.0), Place(1, -3000.0), Place(1, 0.0) };
		AvPxPairsMade made;

		Reaches(places[0], kPlusX);
		Reaches(places[1], kPlusX);
		Reaches(places[2], kMinusX);
		Reaches(places[3], kMinusX);

		bool const ok = Make(places, {}, &made);

		Check(ok && made.ways.size() == 2 && WayOf(made, 0, 3).level == 1 && WayOf(made, 1, 2).level == 1 && made.mostWaysOfAPlace == 1,
			"a corridor of two storeys: each storey has its way to its own, in whatever order the places come, and no way through the floor between them");
	}

	// 6b. two places as near in height on one side, on different stretches: a way to each
	{
		std::vector<AvPxPairsPlace> places = { Place(0, 0.0), Place(1, -100.0), Place(1, 100.0) };
		AvPxPairsMade made;

		Reaches(places[0], kPlusX);
		Reaches(places[1], kMinusX, 0.0f, 300.0f);
		Reaches(places[2], kMinusX, 300.0f, 1000.0f);

		bool const ok = Make(places, {}, &made);

		Check(ok && made.ways.size() == 2 && WayOf(made, 0, 1).width == 300.0f && WayOf(made, 0, 2).width == 700.0f && WayOf(made, 0, 1).crest == -100.0 && WayOf(made, 0, 2).crest == 0.0,
			"a floor that meets a floor 100 mm higher on one stretch and one 100 mm lower on the rest: a way to each, as wide as its stretch, each crest its higher floor");
		Check(ok && Near(WayOf(made, 0, 1).shareA, 0.3f) && Near(WayOf(made, 0, 2).shareA, 0.7f), "and its two ways are three tenths and seven tenths of its ways");
	}

	// 7. a sliver's way, and floors that do not meet
	{
		std::vector<AvPxPairsPlace> places = { Place(0, 0.0), Place(1, 0.0) };
		AvPxPairsMade made;

		Reaches(places[0], kPlusX, 0.0f, 3.0f);
		Reaches(places[1], kMinusX);
		Check(Make(places, {}, &made) && OnlyWay(made).width == 3.0f, "a sliver's way is as wide as its own stretch, 3 mm");

		places[1].side[kMinusX].clear();
		Reaches(places[1], kMinusX, 500.0f, 1000.0f);
		Check(Make(places, {}, &made) && made.ways.empty() && made.shutByWalls == 0, "two floors whose stretches on the common side do not overlap have no way (and no wall shut them)");

		places[0].side[kPlusX].clear();
		Reaches(places[0], kPlusX, 600.0f, 700.0f);
		Reaches(places[0], kPlusX, 650.0f, 900.0f);   // (two stretches that overlap: one length, counted once)
		Check(Make(places, {}, &made) && OnlyWay(made).width == 300.0f, "a floor's stretches that overlap one another are one length, counted once");
	}

	// 7b. along z as along x, and a map of one row and one column
	{
		std::vector<AvPxPairsPlace> places = { Place(0, 0.0), Place(1, 0.0) };
		AvPxPairsMade made;

		Reaches(places[0], kPlusZ);
		Reaches(places[1], kMinusZ);
		Check(AvPxPairs_Make(1, 2, kCell, places, {}, {}, kPlenty, &made) && OnlyWay(made).where == kAvPxPairsAlongZ && OnlyWay(made).a == 0 && OnlyWay(made).b == 1, "two cells side by side along z have their way as two along x do");

		Reaches(places[0], kPlusX);
		Reaches(places[1], kMinusX);
		Check(AvPxPairs_Make(2, 1, kCell, places, {}, {}, kPlenty, &made) && made.ways.size() == 1 && OnlyWay(made).where == kAvPxPairsAlongX,
			"the same two places on a map two across: the way is the x one, and the z stretches reach no cell");
	}

	// 8. the door (Tao 3): refused alone, counted, the rest made
	{
		float const none = std::numeric_limits<float>::quiet_NaN();
		std::vector<AvPxPairsPlace> places = { Place(0, 0.0), Place(1, 0.0), Place(1, (double)none), Place(7, 0.0), Place(1, 0.0), Roofed(1, 0.0, -5.0), Roofed(1, 0.0, (double)none), Place(-1, 0.0), Place(0, 0.0) };
		AvPxPairsMade made;

		Reaches(places[0], kPlusX);
		Reaches(places[1], kMinusX);
		Reaches(places[2], kMinusX);
		Reaches(places[3], kMinusX);
		Reaches(places[4], kMinusX, 700.0f, 200.0f);   // (from past to: no stretch)
		Reaches(places[4], kMinusX, none, 500.0f);
		Reaches(places[4], kMinusX, -5.0f, 2000.0f);   // (past the side's ends: no stretch)
		ReachesAt(places[4], kMinusX, 0.0f, 500.0f, (double)none, 0.0);   // (an edge's height that is no number: no stretch)
		Reaches(places[5], kMinusX);
		Reaches(places[6], kMinusX);
		Reaches(places[7], kMinusX);

		std::vector<AvPxPairsInside> const insides = { Inside(0, 0, 500.0f, 0.0, 0.0), Inside(0, 99, 500.0f, 0.0, 0.0), Inside(0, 1, 500.0f, 0.0, 0.0), Inside(0, 8, 0.0f, 0.0, 0.0), Inside(0, 8, 500.0f, (double)none, 0.0),
			Inside(0, 2, 500.0f, 0.0, 0.0), Inside(0, 8, 500.0f, 0.0, 0.0, { On(none, 100.0f, -3000.0, 0.0), On(200.0f, 100.0f, -3000.0, 0.0) }) };
		bool const ok = AvPxPairs_Make(2, 1, kCell, places, { Wall(0, kPlusX, none, 1000.0f, -3000.0, 0.0), Wall(9, kPlusX, 0.0f, 1000.0f, -3000.0, 0.0), Wall(0, 5, 0.0f, 1000.0f, -3000.0, 0.0),
			Wall(0, kPlusX, 0.0f, 1000.0f, 0.0, -3000.0), Wall(0, kPlusX, 600.0f, 600.0f, -3000.0, 0.0), Wall(0, kPlusX, 0.0f, 1000.0f, (double)none, 0.0), Wall(0, -1, 0.0f, 1000.0f, -3000.0, 0.0) }, insides, kPlenty, &made);

		Check(ok && made.ways.size() == 2 && WayOf(made, 0, 1).crest == 0.0 && WayOf(made, 0, 1).width == 1000.0f && WayOf(made, 0, 8).where == kAvPxPairsInACell && WayOf(made, 0, 8).width == 500.0f,
			"with places, walls and edges that are none beside them, the good way on the side and the good edge inside the cell are still made, whole");
		Check(ok && made.placesRefused == 5, "a place whose ground or room is no number, one whose room is less than none and those in a cell off the map are refused alone, and counted");
		Check(ok && made.stretchesRefused == 4, "a stretch that runs backwards, one that is no number, one past the side's ends and one whose edge has no height are refused alone, and counted");
		Check(ok && made.wallsRefused == 9, "things standing that are no number, in a cell off the map, on a side that is none, upside down or with no length are refused alone, and counted, on a side and on an edge inside a cell");
		Check(ok && made.insidesRefused == 6, "an edge inside a cell from a place to itself, to no place, to a place of another cell, with no length, with a height that is none or to a place refused is refused alone, and counted");
		Check(Make(Two(Place(0, 0.0), Place(1, 0.0)), { Wall(0, kMinusX, 0.0f, 1000.0f, -3000.0, 0.0), Wall(1, kPlusX, 0.0f, 1000.0f, -3000.0, 0.0), Wall(0, kPlusZ, 0.0f, 1000.0f, -3000.0, 0.0) }, &made)
			&& made.wallsRefused == 0 && OnlyWay(made).crest == 0.0 && made.mostWallsOnASide == 0, "walls on the map's own edge stand between no two cells: passed over, not refused");
	}

	// 8d. heights that are numbers but past any level's (a level's corners are 32-bit whole numbers of mm): refused alone at every door, so no sum
	// meets an endless number on the way to a sort
	{
		double const far = 1.0e300;
		std::vector<AvPxPairsPlace> places = { Place(0, 0.0), Place(1, 0.0), Place(1, far), Roofed(1, 0.0, far), Place(1, 0.0), Place(0, 0.0) };
		AvPxPairsMade made;

		Reaches(places[0], kPlusX);
		Reaches(places[1], kMinusX);
		Reaches(places[2], kMinusX);
		Reaches(places[3], kMinusX);
		ReachesAt(places[4], kMinusX, 0.0f, 1000.0f, far, -far);   // (an edge from past the top of any level to past its bottom)

		bool const ok = AvPxPairs_Make(2, 1, kCell, places, { Wall(0, kPlusX, 0.0f, 1000.0f, -far, 0.0), Wall(0, kPlusX, 0.0f, 1000.0f, -3000.0, far) },
			{ Inside(0, 5, 500.0f, far, 0.0), Inside(0, 5, 500.0f, 0.0, -far) }, kPlenty, &made);

		Check(ok && made.placesRefused == 2 && made.stretchesRefused == 1 && made.wallsRefused == 2 && made.insidesRefused == 2,
			"a ground, a room, an edge's heights, a wall's top and foot and an edge inside a cell past any level's heights are refused alone, and counted");
		Check(ok && made.ways.size() == 1 && OnlyWay(made).crest == 0.0 && OnlyWay(made).width == 1000.0f, "and the good way beside them is made, whole");
		Check(!AvPxPairs_Make(2, 1, 1.0e300, { Place(0, 0.0) }, {}, {}, kPlenty, &made), "a cell past any level's size is no map");
	}

	// 8b. a map that is none
	{
		std::vector<AvPxPairsPlace> places = { Place(0, 0.0) };
		AvPxPairsMade made;

		Check(!AvPxPairs_Make(0, 1, kCell, places, {}, {}, kPlenty, &made) && !AvPxPairs_Make(2, -1, kCell, places, {}, {}, kPlenty, &made), "a map with no cells across or along makes nothing");
		Check(!AvPxPairs_Make(2, 1, 0.0, places, {}, {}, kPlenty, &made) && !AvPxPairs_Make(2, 1, (double)std::numeric_limits<float>::quiet_NaN(), places, {}, {}, kPlenty, &made), "nor does a cell with no size, or one that is no number");
		Check(!AvPxPairs_Make(2, 1, kCell, places, {}, {}, kPlenty, nullptr), "nor a call with nowhere to put the ways");
		Check(!AvPxPairs_Make(65536, 65536, kCell, places, {}, {}, kPlenty, &made) && made.ways.empty(), "nor a map of more cells than a 32-bit number names");
	}

	// 8c. a map far larger than its places: nothing made is as long as the map
	{
		int const side = 40000, last = (side - 1) * side + side - 2;   // (1,600,000,000 cells; the places in its far corner)
		std::vector<AvPxPairsPlace> places = { Place(last, 0.0), Place(last + 1, 0.0), Place(last - side, 0.0) };
		AvPxPairsMade made;

		Reaches(places[0], kPlusX);
		Reaches(places[1], kMinusX);
		Reaches(places[0], kMinusZ);
		Reaches(places[2], kPlusZ);

		bool const ok = AvPxPairs_Make(side, side, kCell, places, {}, {}, kPlenty, &made);

		Check(ok && made.ways.size() == 2 && WayOf(made, 0, 1).where == kAvPxPairsAlongX && WayOf(made, 2, 0).where == kAvPxPairsAlongZ, "three places in the far corner of a map of 1,600,000,000 cells have their ways as on a small one");
	}

	// 9. a field of chance: what every way must be
	{
		unsigned seed = 12345u;
		auto const next = [&seed]() { seed = seed * 1664525u + 1013904223u; return (seed >> 8) & 0xffffu; };
		int const across = 6, along = 5;
		std::vector<AvPxPairsPlace> places;
		std::vector<AvPxPairsWall> walls;
		std::vector<AvPxPairsInside> insides;

		for (int c = 0; c < across * along; c++)
		{
			int const stack = 1 + (int)(next() % 3u);
			int const firstOfCell = (int)places.size();

			for (int s = 0; s < stack; s++)
			{
				AvPxPairsPlace p = Place(c, -(double)(next() % 5u) * 700.0 - (double)s * 3000.0);

				for (int side = 0; side < 4; side++)
				{
					float const from = (float)(next() % 600u);
					double const tilt = (double)(next() % 5u) * 150.0 - 300.0;

					ReachesAt(p, side, from, from + 1.0f + (float)(next() % 400u), p.ground + tilt, p.ground - tilt);
				}

				p.roofed = next() % 2u == 0u;
				p.room = 500.0 + (double)(next() % 4000u);
				places.push_back(p);
			}

			if (next() % 3u == 0u)
			{
				walls.push_back(Wall(c, (int)(next() % 4u), (float)(next() % 500u), 500.0f + (float)(next() % 500u), -(double)(next() % 9000u), 0.0, next() % 5u == 0u ? (int32_t)(next() % 4u) : kAvPxPairsNone));
			}

			if (stack >= 2)
			{
				insides.push_back(Inside(firstOfCell, firstOfCell + 1, 100.0f + (float)(next() % 800u), places[(size_t)firstOfCell].ground, places[(size_t)firstOfCell + 1].ground,
					next() % 2u == 0u ? std::vector<AvPxPairsOn>{ On(0.0f, 50.0f + (float)(next() % 300u), -(double)(next() % 9000u), 100000.0) } : std::vector<AvPxPairsOn>{}));
			}
		}

		AvPxPairsMade made;
		bool const ok = AvPxPairs_Make(across, along, kCell, places, walls, insides, kPlenty, &made);
		int wrongEnds = 0, nobodySends = 0, underTheGround = 0, noWidth = 0, topUnderCrest = 0, wrongPlace = 0, inCells = 0, levels = 0, falls = 0;
		std::vector<double> shares(places.size(), 0.0);
		std::vector<int> has(places.size(), 0);

		for (AvPxPairsWay const &way : made.ways)
		{
			if (way.a < 0 || way.b < 0 || (size_t)way.a >= places.size() || (size_t)way.b >= places.size() || way.a == way.b)
			{
				wrongEnds++;
				continue;
			}

			int const cellA = places[(size_t)way.a].cell, cellB = places[(size_t)way.b].cell;

			wrongPlace += (way.where == kAvPxPairsInACell ? cellA == cellB : cellB - cellA == (way.where == kAvPxPairsAlongZ ? across : 1)) ? 0 : 1;
			nobodySends += (way.fromA || way.fromB) ? 0 : 1;
			underTheGround += way.crest <= std::min(places[(size_t)way.a].ground, places[(size_t)way.b].ground) ? 0 : 1;   // (a crest is never under the higher mean ground)
			noWidth += way.width > 0.0f ? 0 : 1;
			topUnderCrest += (!way.hasTop || way.top < way.crest) ? 0 : 1;
			inCells += way.where == kAvPxPairsInACell ? 1 : 0;
			levels += way.level ? 1 : 0;
			falls += way.level ? 0 : 1;
			shares[(size_t)way.a] += (double)way.shareA;
			shares[(size_t)way.b] += (double)way.shareB;
			has[(size_t)way.a] = has[(size_t)way.b] = 1;
		}

		int sharesOff = 0;

		for (size_t p = 0; p < places.size(); p++)
		{
			sharesOff += (has[p] && fabs(shares[p] - 1.0) > 1.0e-4) ? 1 : 0;
		}

		Check(ok && levels > 10 && falls > 10 && inCells > 3 && made.waysOverAWall > 0 && made.shutByWalls > 0 && made.waysOfDoors > 0 && made.waysWithATop > 0,
			"a field of chance (30 cells, up to three floors each, sloping edges, walls, doors, edges inside cells) makes level ways, falls, weirs, doors' ways, ways inside cells and shut pairs");
		Check(ok && wrongEnds == 0 && wrongPlace == 0 && noWidth == 0, "every way joins two places, of two cells side by side or of one cell as it says, over some width");
		Check(ok && nobodySends == 0 && underTheGround == 0 && topUnderCrest == 0, "every way has an end that can send, a crest at or over the higher mean ground, and a top (if it has one) over its crest");
		Check(ok && sharesOff == 0, "and the shares of every place's ways add to one");
		Check(ok && made.work > 0 && made.workDone > 0 && made.workDone <= made.work, "and the work counted before it is no less than the steps it then took");
	}

	// 10. two rooms side by side that open on one corridor at its own height
	{
		std::vector<AvPxPairsPlace> places = { Place(0, 0.0), Place(1, 0.0), Place(1, 0.0) };
		AvPxPairsMade made;

		Reaches(places[0], kPlusX);
		Reaches(places[1], kMinusX, 0.0f, 400.0f);
		Reaches(places[2], kMinusX, 600.0f, 1000.0f);

		bool ok = Make(places, {}, &made);

		Check(ok && made.ways.size() == 2 && made.mostWaysOfAPlace == 2 && WayOf(made, 0, 1).width == 400.0f && WayOf(made, 0, 2).width == 400.0f && WayOf(made, 0, 2).fromA == 1 && WayOf(made, 0, 2).fromB == 1,
			"a corridor's place meets two rooms on one side, on different stretches: a way to each, either end sending");

		places[2].ground = 5.0;
		places[2].side[kMinusX].clear();
		Reaches(places[2], kMinusX, 600.0f, 1000.0f);
		ok = Make(places, {}, &made);
		Check(ok && made.ways.size() == 2 && WayOf(made, 0, 2).level == 1, "the same with the second room a hair under the corridor");
	}

	// 12. of two places as near on one piece, a place's place across is the lower
	{
		// (the place in hand is the first; the two across it are 100 mm over and 100 mm under it, and each of those has a nearer place of its own)
		std::vector<AvPxPairsPlace> places = { Place(0, 0.0), Place(0, -150.0), Place(0, 150.0), Place(1, -100.0), Place(1, 100.0) };
		AvPxPairsMade made;

		for (int p = 0; p < 5; p++)
		{
			Reaches(places[(size_t)p], p < 3 ? kPlusX : kMinusX);
		}

		bool const ok = Make(places, {}, &made);

		Check(ok && made.ways.size() == 3 && WayOf(made, 0, 4).width == 1000.0f && WayOf(made, 0, 3).width == 0.0f, "of two places as near in height across one piece, a place's way is to the lower: water runs down");
	}

	// 13. THE WORK IS COUNTED BEFORE IT IS DONE, and a level built to hurt is refused whole
	{
		// two flat cells: one side, at most three pieces of it (four ends of stretches), one place of each cell reaching it, nothing standing:
		// the first walk 3 x (2 + 1 x 1), the second 3 x (1 + 1 x 1) x 2 x (1 + 2 + 0)
		AvPxPairsMade made;

		Check(Make(Two(Place(0, 0.0), Place(1, 0.0)), {}, &made) && made.work == 9 + 36 && !made.refusedForWork, "two flat cells: the work counted first is 45 steps, from the side's own counts");
		Check(made.workDone > 0 && made.workDone <= made.work, "and what the making then took is no more than that");
		Check(AvPxPairs_Make(2, 1, kCell, Two(Place(0, 0.0), Place(1, 0.0)), {}, {}, 45, &made) && made.ways.size() == 1, "a budget of exactly the work counted makes the ways");
		Check(!AvPxPairs_Make(2, 1, kCell, Two(Place(0, 0.0), Place(1, 0.0)), {}, {}, 44, &made) && made.refusedForWork && made.work == 45 && made.ways.empty() && made.workDone == 0,
			"one step under it: nothing is made, and the count and the refusal are said");

		std::vector<AvPxPairsPlace> apart = { Place(0, 0.0), Place(2, 0.0) };

		Reaches(apart[0], kPlusX);
		Reaches(apart[1], kMinusX);
		Check(AvPxPairs_Make(3, 1, kCell, apart, {}, {}, 0, &made) && made.work == 0 && made.ways.empty(), "places with no cell side by side cost no work: made even on a budget of none");
		Check(!AvPxPairs_Make(2, 1, kCell, Two(Place(0, 0.0), Place(1, 0.0)), {}, {}, -5, &made) && made.refusedForWork, "a budget under nothing takes no side at all");

		// an edge inside a cell with two things on it: (2 x 2 + 3) x (1 + 2) = 21 steps
		std::vector<AvPxPairsPlace> const inOne = { Place(0, 0.0), Place(0, 0.0) };

		Check(AvPxPairs_Make(1, 1, kCell, inOne, {}, { Inside(0, 1, 1000.0f, 0.0, 0.0, { On(0.0f, 400.0f, -3000.0, 0.0), On(600.0f, 1000.0f, -3000.0, 0.0) }) }, kPlenty, &made) && made.work == 21 && made.workDone <= 21,
			"an edge inside a cell with two walls on it is counted as 21 steps");

		// THE GUARD'S ONE ROW: a level built to hurt: 300 floors stacked in each of two cells, each reaching the side in 10 stretches, and 100 walls between
		std::vector<AvPxPairsPlace> hurt;
		std::vector<AvPxPairsWall> hurtWalls;

		for (int p = 0; p < 600; p++)
		{
			AvPxPairsPlace place = Place(p < 300 ? 0 : 1, -(double)(p % 300) * 37.0);

			for (int s = 0; s < 10; s++)
			{
				Reaches(place, p < 300 ? kPlusX : kMinusX, (float)(s * 100 + p % 7), (float)(s * 100 + 50 + p % 11));
			}

			hurt.push_back(place);
		}

		for (int w = 0; w < 100; w++)
		{
			hurtWalls.push_back(Wall(0, kPlusX, (float)(w * 9), (float)(w * 9 + 40), -(double)(w * 50), 0.0));
		}

		// (6,000 stretches and 100 walls: at most 12,199 pieces; 300 places of each cell reach the side)
		long long const counted = 12199LL * (600LL + 300LL * 300LL) + 12199LL * (1LL + 300LL * 300LL) * 600LL * (1LL + 600LL + 100LL);
		bool const refused = !AvPxPairs_Make(2, 1, kCell, hurt, hurtWalls, {}, 100000000LL, &made);

		Check(refused && made.refusedForWork && made.work == counted && made.workDone == 0 && made.ways.empty(),
			"a level built to hurt (600 floors in two cells, 6,000 stretches, 100 walls) is counted from its own numbers and refused whole on a budget of 100,000,000 steps, before a side is cut");

		// counts that would wrap round are held at the largest number
		Check(AvPxPairs_Times(INT64_MAX / 2, 3) == INT64_MAX && AvPxPairs_Plus(INT64_MAX - 1, 5) == INT64_MAX && AvPxPairs_Times(0, INT64_MAX) == 0 && AvPxPairs_Times(-1, 2) == INT64_MAX && AvPxPairs_Plus(7, 8) == 15,
			"a count past the largest number is the largest number, never a small one");
	}

	// 14. A RAMP: the card steps a place as its mean ground and a depth, so the crest is said by the mean grounds and the edges only say which floors meet
	{
		// two cells of one ramp side by side: one mean ground, and a shared edge that rises a whole cell from end to end
		std::vector<AvPxPairsPlace> places = { Place(0, 0.0), Place(1, 0.0) };
		AvPxPairsMade made;

		ReachesAt(places[0], kPlusX, 0.0f, 1000.0f, 500.0, -500.0);
		ReachesAt(places[1], kMinusX, 0.0f, 1000.0f, 500.0, -500.0);
		Check(Make(places, {}, &made) && OnlyWay(made).level == 1 && OnlyWay(made).crest == 0.0 && OnlyWay(made).width == 1000.0f && made.waysOverAWall == 0 && made.slopingSills == 0,
			"two cells of one ramp of one in one, side by side: a level way whose crest is their own mean ground, so a film passes by its own depth as on a flat floor");

		// one cell up the slope from the other: their mean grounds a cell apart, their edges on the common side at one height
		std::vector<AvPxPairsPlace> slope = { Place(0, -500.0), Place(1, 500.0) };

		ReachesAt(slope[0], kPlusX, 0.0f, 1000.0f, 0.0, 0.0);
		ReachesAt(slope[1], kMinusX, 0.0f, 1000.0f, 0.0, 0.0);
		Check(Make(slope, {}, &made) && OnlyWay(made).level == 1 && OnlyWay(made).crest == -500.0 && OnlyWay(made).fromA == 1, "one cell up the slope from the other: level (their edges meet), its crest the upper one's mean ground");

		// a ramp twice as steep: mean grounds two cells apart, the edges still meet: level by the edges, where the mean grounds alone would say a fall
		std::vector<AvPxPairsPlace> steep = { Place(0, -1000.0), Place(1, 1000.0) };

		ReachesAt(steep[0], kPlusX, 0.0f, 1000.0f, 0.0, 0.0);
		ReachesAt(steep[1], kMinusX, 0.0f, 1000.0f, 0.0, 0.0);
		Check(Make(steep, {}, &made) && OnlyWay(made).level == 1 && OnlyWay(made).crest == -1000.0, "on a slope of two in one the two cells are still level with one another: their floors meet edge to edge");
	}

	// 15. scissor stairs: two flights that cross on a side seen from above
	{
		std::vector<AvPxPairsPlace> places = { Place(0, 0.0), Place(1, 0.0) };
		AvPxPairsMade made;

		ReachesAt(places[0], kPlusX, 0.0f, 1000.0f, -1500.0, 1500.0);
		ReachesAt(places[1], kMinusX, 0.0f, 1000.0f, 1500.0, -1500.0);
		Check(Make(places, {}, &made) && made.ways.size() == 1 && OnlyWay(made).level == 0 && OnlyWay(made).width == 1000.0f,
			"two flights that cross on a side (one mean ground, their edges a cell and a half apart on either hand of the crossing): a fall, never a level way");

		ReachesAt(places[0], kPlusZ, 0.0f, 1000.0f, -400.0, 400.0);   // (the same crossing, shallow: within a cell of rise all along)
		places.push_back(Place(2, 0.0));
		ReachesAt(places[2], kMinusZ, 0.0f, 1000.0f, 400.0, -400.0);
		Check(AvPxPairs_Make(2, 2, kCell, places, {}, {}, kPlenty, &made) && WayOf(made, 0, 2).level == 1 && WayOf(made, 0, 2).width == 1000.0f, "the same crossing 400 mm apart at its ends is level: the mean of how far apart the edges are, on either hand");
	}

	// 16. a thing standing whose top is not level with the floor under it
	{
		// a floor that rises 200 mm along the side, both cells alike, and a kerb whose top is level, 300 mm over the floor's low end
		std::vector<AvPxPairsPlace> places = { Roofed(0, -100.0, 2500.0), Roofed(1, -100.0, 2500.0) };
		AvPxPairsMade made;

		ReachesAt(places[0], kPlusX, 0.0f, 1000.0f, 0.0, -200.0);
		ReachesAt(places[1], kMinusX, 0.0f, 1000.0f, 0.0, -200.0);
		Check(Make(places, { Wall(0, kPlusX, 0.0f, 1000.0f, -300.0, 0.0) }, &made) && OnlyWay(made).crest == -200.0 && made.slopingSills == 1 && made.waysOverAWall == 1,
			"a kerb level on a sloping floor stands 300 mm over the floor at one end and 100 mm at the other: the crest is lifted by the lesser, and the piece is counted as a sloping sill");
	}

	// 17. an arch between two open yards
	{
		AvPxPairsMade made;

		Check(Make(Two(Place(0, 0.0), Place(1, 0.0)), { Wall(0, kPlusX, 0.0f, 1000.0f, -3000.0, -1000.0) }, &made) && OnlyWay(made).crest == 0.0 && OnlyWay(made).hasTop == 1 && OnlyWay(made).top == -1000.0
			&& made.waysOverAWall == 0 && made.waysWithATop == 1, "an arch 1 m high between two yards under open sky: the way's crest is the floor and its opening's top the arch's underside");
	}

	// 18. edges inside a cell
	{
		AvPxPairsMade made;

		// a ledge 2 m over a floor of the same cell
		Check(AvPxPairs_Make(1, 1, kCell, { Place(0, -2000.0), Place(0, 0.0) }, {}, { Inside(0, 1, 800.0f, -2000.0, 0.0) }, kPlenty, &made) && OnlyWay(made).where == kAvPxPairsInACell && OnlyWay(made).level == 0
			&& OnlyWay(made).width == 800.0f && OnlyWay(made).crest == -2000.0 && OnlyWay(made).fromA == 1 && OnlyWay(made).fromB == 1, "a ledge inside a cell over a floor of the same cell: a fall inside the cell, as wide as the ledge's edge");

		// the two sides of a wall that stands on a floor, with a doorway in it
		Check(AvPxPairs_Make(1, 1, kCell, { Roofed(0, 0.0, 2500.0), Roofed(0, 0.0, 2500.0) }, {}, { Inside(0, 1, 1000.0f, 0.0, 0.0, { On(0.0f, 400.0f, -3000.0, 0.0), On(600.0f, 1000.0f, -3000.0, 0.0) }) }, kPlenty, &made)
			&& OnlyWay(made).width == 200.0f && OnlyWay(made).crest == 0.0 && OnlyWay(made).level == 1 && OnlyWay(made).top == -2500.0, "the two sides of a wall inside a cell with a doorway in it: one way, as wide as the gap");
		Check(AvPxPairs_Make(1, 1, kCell, { Roofed(0, 0.0, 2500.0), Roofed(0, 0.0, 2500.0) }, {}, { Inside(0, 1, 1000.0f, 0.0, 0.0, { On(0.0f, 1000.0f, -3000.0, 0.0) }) }, kPlenty, &made)
			&& made.ways.empty() && made.shutByWalls == 1 && made.placesWithNoWay == 2, "with no doorway in it: no way, and the two sides are two places with nothing between them");

		// a seam: two floors of one cell 4 mm apart in height
		Check(AvPxPairs_Make(1, 1, kCell, { Place(0, 0.0), Place(0, 4.0) }, {}, { Inside(0, 1, 500.0f, 0.0, 4.0) }, kPlenty, &made) && OnlyWay(made).level == 1 && OnlyWay(made).width == 500.0f && OnlyWay(made).crest == 0.0,
			"a seam inside a cell is a level way");

		// a kerb across a floor
		Check(AvPxPairs_Make(1, 1, kCell, { Place(0, 0.0), Place(0, 0.0) }, {}, { Inside(0, 1, 700.0f, 0.0, 0.0, { On(0.0f, 700.0f, -100.0, 0.0) }) }, kPlenty, &made) && OnlyWay(made).crest == -100.0 && made.waysOverAWall == 1,
			"a kerb across a floor inside a cell: a weir, its crest the kerb's top");
	}

	// 19. a door's face makes a way of its own
	{
		std::vector<AvPxPairsPlace> const places = Two(Roofed(0, 0.0, 2500.0), Roofed(1, 0.0, 2500.0));
		AvPxPairsMade made;

		Check(Make(places, { Wall(0, kPlusX, 0.0f, 200.0f, -3000.0, 0.0), Wall(0, kPlusX, 800.0f, 1000.0f, -3000.0, 0.0), Wall(0, kPlusX, 200.0f, 800.0f, -2200.0, 0.0, 3) }, &made)
			&& made.ways.size() == 1 && OnlyWay(made).door == 3 && OnlyWay(made).width == 600.0f && OnlyWay(made).crest == 0.0 && made.waysOfDoors == 1 && made.shutByWalls == 0,
			"a door standing in a doorway shuts nothing here: the doorway is a way marked with the door, whole, for whoever steps the water to pass by how open it is");
		Check(Make(places, { Wall(0, kPlusX, 200.0f, 800.0f, -2200.0, 0.0, 3) }, &made) && made.ways.size() == 2 && made.ways[0].door == kAvPxPairsNone && made.ways[0].width == 400.0f && made.ways[1].door == 3 && made.ways[1].width == 600.0f,
			"a door with open side beside it: two ways between the same two places, the one beside the door first, then the door's");
		Check(AvPxPairs_Make(1, 1, kCell, { Place(0, 0.0), Place(0, 0.0) }, {}, { Inside(0, 1, 900.0f, 0.0, 0.0, { On(0.0f, 900.0f, -2200.0, 0.0, 5) }) }, kPlenty, &made) && OnlyWay(made).door == 5 && OnlyWay(made).width == 900.0f,
			"and a door on an edge inside a cell marks that way the same");
	}

	// 20. each end's share of its place
	{
		// a place with a way of 250 mm toward +x, one of 250 mm toward +z and an edge of 500 mm inside its own cell
		std::vector<AvPxPairsPlace> places = { Place(0, 0.0), Place(1, 0.0), Place(2, 0.0), Place(0, 0.0) };
		AvPxPairsMade made;

		Reaches(places[0], kPlusX, 0.0f, 250.0f);
		Reaches(places[1], kMinusX);
		Reaches(places[0], kPlusZ, 0.0f, 250.0f);
		Reaches(places[2], kMinusZ);

		bool const ok = AvPxPairs_Make(2, 2, kCell, places, {}, { Inside(0, 3, 500.0f, 0.0, 0.0) }, kPlenty, &made);

		Check(ok && made.ways.size() == 3 && made.mostWaysOfAPlace == 3 && Near(WayOf(made, 0, 1).shareA, 0.25f) && Near(WayOf(made, 0, 2).shareA, 0.25f) && Near(WayOf(made, 0, 3).shareA, 0.5f),
			"three ways of one place, 250, 250 and 500 mm wide: a quarter, a quarter and a half of its ways");
		Check(ok && Near(WayOf(made, 0, 1).shareB, 1.0f) && Near(WayOf(made, 0, 3).shareB, 1.0f), "and each is the whole of the place at its other end");
	}

	printf("%d checks, %d failed\n", checksRun, checksFailed);
	return checksFailed ? 1 : 0;
}
