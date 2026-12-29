// The test for avpx/game/weather-water/water_pairs.h: THE ONE RULE OF NEIGHBOURS of the water's field.
// What must hold: two places in cells side by side have a way where, on a piece of the cells' common side, either is the other's place across (the
// nearest within a cell of rise, else the first floor under the brink), so a storey passes to its own storey and never through a floor, and a
// corridor passes to each of two rooms side by side; a way's crest is the height water must reach, lifted by the walls that stand in it (a kerb, a
// sill and a parapet are weirs; a riser and a lintel lift nothing); walls shut a piece only when they leave no opening under the lower of the two
// ceilings; each way says who can send over it; the four slots are made from the ways, and a way that fits no slot is counted; and whatever a level
// gives that is no number or no place of the map is refused alone (Tao 3). Written 2026-12-29 for the AvP port. The program gives back a non-zero
// result if any check failed. It runs none of the game.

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
	return AvPxPairs_Make(2, 1, kCell, places, walls, kPlenty, made);
}

// two places across the side between cell 0 and cell 1, each reaching all of it: the first in cell 0, the second in cell 1
static std::vector<AvPxPairsPlace> Two(AvPxPairsPlace a, AvPxPairsPlace b)
{
	Reaches(a, kPlusX);
	Reaches(b, kMinusX);
	return { a, b };
}

// the way a slot holds, or a way that is none (no places, no width)
static AvPxPairsWay WayOf(AvPxPairsMade const &made, int place, int side)
{
	size_t const slot = (size_t)place * 4u + (size_t)side;
	int32_t const w = slot < made.wayOf.size() ? made.wayOf[slot] : kAvPxPairsNone;

	return (w >= 0 && (size_t)w < made.ways.size()) ? made.ways[(size_t)w] : AvPxPairsWay();
}

// the one way made between cell 0 and cell 1, when there is exactly one; else a way that is none
static AvPxPairsWay OnlyWay(AvPxPairsMade const &made)
{
	return made.ways.size() == 1 ? made.ways[0] : AvPxPairsWay();
}

int main()
{
	printf("the one rule of neighbours\n");

	// 1. two flat cells of one floor
	{
		std::vector<AvPxPairsPlace> const places = Two(Place(0, 0.0), Place(1, 0.0));
		AvPxPairsMade made;
		bool const ok = Make(places, {}, &made);

		Check(ok && made.level.size() == 8 && made.level[0 * 4 + kPlusX] == 1 && made.level[1 * 4 + kMinusX] == 0, "two flat cells of one floor are a level pair, each the other's partner");
		Check(ok && made.ways.size() == 1 && OnlyWay(made).a == 0 && OnlyWay(made).b == 1 && OnlyWay(made).alongZ == 0 && OnlyWay(made).level == 1, "and that is the one way of the list, a level one, along x");
		Check(ok && OnlyWay(made).width == 1000.0f && OnlyWay(made).crest == 0.0 && OnlyWay(made).fromA == 1 && OnlyWay(made).fromB == 1, "as wide as the whole side, its crest the floor itself, and either end can send over it");
		Check(ok && WayOf(made, 0, kPlusX).width == 1000.0f && WayOf(made, 1, kMinusX).width == 1000.0f, "both slots hold that way");
		Check(ok && made.levelPairs == 1 && made.falls == 0 && made.shutByWalls == 0 && made.waysLeftOut == 0 && made.waysOverAWall == 0, "one level pair, no fall, nothing shut, nothing left out");
		Check(ok && made.level[0 * 4 + kMinusX] == kAvPxPairsNone && made.level[0 * 4 + kPlusZ] == kAvPxPairsNone && made.wayOf[0 * 4 + kMinusX] == kAvPxPairsNone, "and a side with no cell beyond it has no partner");
	}

	// 2. a doorway 600 mm wide in a wall on the cells' side
	{
		std::vector<AvPxPairsPlace> const places = Two(Roofed(0, 0.0, 2500.0), Roofed(1, 0.0, 2500.0));
		std::vector<AvPxPairsWall> const walls = { Wall(0, kPlusX, 0.0f, 200.0f, -3000.0, 0.0), Wall(1, kMinusX, 800.0f, 1000.0f, -3000.0, 0.0) };
		AvPxPairsMade made;
		bool const ok = Make(places, walls, &made);

		Check(ok && made.level[0 * 4 + kPlusX] == 1 && OnlyWay(made).width == 600.0f && OnlyWay(made).crest == 0.0, "a doorway 600 mm wide in a wall: a level pair of width 600 (a wall named from either cell's side counts)");
	}

	// 3. a wall along the whole side, up to the ceiling
	{
		std::vector<AvPxPairsPlace> const places = Two(Roofed(0, 0.0, 2500.0), Roofed(1, 0.0, 2500.0));
		AvPxPairsMade made;
		bool const ok = Make(places, { Wall(0, kPlusX, 0.0f, 1000.0f, -3000.0, 0.0) }, &made);

		Check(ok && made.ways.empty() && made.level[0 * 4 + kPlusX] == kAvPxPairsNone && made.passTo[0 * 4 + kPlusX] == kAvPxPairsNone, "a wall along the whole side between two rooms, up past their ceilings: no way");
		Check(ok && made.shutByWalls == 1, "and it is counted as shut by walls");
	}

	// 3a. the same wall under open sky is a weir; between a street and a room it shuts the room
	{
		std::vector<AvPxPairsPlace> places = Two(Place(0, 0.0), Place(1, 0.0));
		std::vector<AvPxPairsWall> const walls = { Wall(0, kPlusX, 0.0f, 1000.0f, -3000.0, 0.0) };
		AvPxPairsMade made;

		Check(Make(places, walls, &made) && OnlyWay(made).crest == -3000.0 && OnlyWay(made).width == 1000.0f && OnlyWay(made).fromA == 1 && OnlyWay(made).fromB == 1 && made.waysOverAWall == 1,
			"between two floors under open sky the same wall is a weir: a way, its crest the wall's top");

		places[1].roofed = true;
		places[1].room = 2500.0;
		Check(Make(places, walls, &made) && made.ways.empty() && made.shutByWalls == 1, "between a street and a room whose ceiling is under the wall's top: no way (the room is shut, whatever stands in the street)");
		Check(Make(places, { Wall(0, kPlusX, 0.0f, 1000.0f, -2000.0, 0.0) }, &made) && OnlyWay(made).crest == -2000.0 && OnlyWay(made).fromA == 1 && OnlyWay(made).fromB == 1,
			"with the wall's top under the room's ceiling (an opening over it): a way, its crest the wall's top");

		places[0].roofed = true;
		places[0].room = 4000.0;
		places[1].room = 2000.0;
		Check(Make(places, walls, &made) && made.ways.empty() && made.shutByWalls == 1, "a wall whose top is over one room's ceiling and under the other's leaves no opening: the lower ceiling is the top of it");
	}

	// 3b. what is no wall: the riser of a step, and a lintel
	{
		std::vector<AvPxPairsPlace> const places = Two(Roofed(0, -300.0, 2500.0), Roofed(1, 0.0, 2500.0));
		AvPxPairsMade made;

		// the riser spans from the lower ground (0) up to the higher (-300); the lintel hangs from -3000 down to -2000, over both
		bool const ok = Make(places, { Wall(0, kPlusX, 0.0f, 1000.0f, -300.0, 0.0), Wall(0, kPlusX, 0.0f, 1000.0f, -3000.0, -2000.0) }, &made);

		Check(ok && made.level[0 * 4 + kPlusX] == 1 && OnlyWay(made).width == 1000.0f && OnlyWay(made).crest == -300.0 && made.shutByWalls == 0 && made.waysOverAWall == 0,
			"a face that only spans from the lower ground to the higher (a riser) and one whose foot hangs over the way (a lintel) lift nothing: the crest is the higher floor");
	}

	// 3c. low walls are weirs: a kerb, a sill, a kerb beside a gap
	{
		std::vector<AvPxPairsPlace> const places = Two(Roofed(0, 0.0, 2500.0), Roofed(1, 0.0, 2500.0));
		AvPxPairsMade made;

		Check(Make(places, { Wall(0, kPlusX, 0.0f, 1000.0f, -100.0, 0.0) }, &made) && made.level[0 * 4 + kPlusX] == 1 && OnlyWay(made).crest == -100.0 && OnlyWay(made).width == 1000.0f
			&& OnlyWay(made).fromA == 1 && OnlyWay(made).fromB == 1 && made.waysOverAWall == 1, "a kerb 100 mm high along the whole side between two level floors: a level pair, its crest 100 mm over them");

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
		Check(Make(places, { kerb, Wall(0, kPlusX, 0.0f, 1000.0f, -400.0, -160.0) }, &made) && OnlyWay(made).crest == -100.0, "one whose foot hangs 60 mm over the kerb leaves the way between them: the crest is the kerb's top");
		Check(Make(places, { kerb, Wall(0, kPlusX, 0.0f, 1000.0f, -2500.0, -100.0) }, &made) && made.ways.empty() && made.shutByWalls == 1, "and a wall on the kerb up to the ceiling exactly shuts it");
		Check(Make(Two(Roofed(0, 0.0, 0.0), Roofed(1, 0.0, 0.0)), { kerb }, &made) && made.ways.empty() && made.shutByWalls == 1, "two places with no room at all under their ceilings and a kerb between them: neither can send over it, so it is no way");
	}

	// 4. by their heights: a step, a drop, and who can send
	{
		std::vector<AvPxPairsPlace> places = Two(Place(0, -300.0), Place(1, 0.0));
		AvPxPairsMade made;

		Check(Make(places, {}, &made) && made.level[0 * 4 + kPlusX] == 1 && OnlyWay(made).level == 1 && OnlyWay(made).crest == -300.0, "a step of 300 mm is a level pair, its crest the higher floor");

		places[0].ground = -1000.0;
		Check(Make(places, {}, &made) && made.level[0 * 4 + kPlusX] == 1 && made.levelPairs == 1, "a step of exactly one cell of rise is still a level pair");

		places[0].ground = -3000.0;

		bool const ok = Make(places, {}, &made);

		Check(ok && made.level[0 * 4 + kPlusX] == kAvPxPairsNone && made.passTo[0 * 4 + kPlusX] == 1 && made.falls == 1 && OnlyWay(made).level == 0, "a drop of 3 m is a fall: the higher place's slot passes to the lower");
		Check(ok && made.passTo[1 * 4 + kMinusX] == kAvPxPairsNone && made.level[1 * 4 + kMinusX] == kAvPxPairsNone && made.wayOf[1 * 4 + kMinusX] == kAvPxPairsNone && made.mostLandings == 1,
			"and the lower place's own slot holds nothing: the fall is one landing on its side");
		Check(ok && OnlyWay(made).crest == -3000.0 && OnlyWay(made).fromA == 1 && OnlyWay(made).fromB == 1, "its crest is the brink; the lower place open to the sky can send back up it once its pool has risen");

		places[1].roofed = true;
		places[1].room = 2000.0;
		Check(Make(places, {}, &made) && made.passTo[0 * 4 + kPlusX] == 1 && OnlyWay(made).fromA == 1 && OnlyWay(made).fromB == 0, "with a ceiling 2 m over the lower floor, under the brink: the way is there, one way for ever");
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

		Check(ok && made.level[0 * 4 + kPlusX] == 2 && made.level[2 * 4 + kMinusX] == 0, "a balcony over a doorway: the yard and the room are the level pair");
		Check(ok && made.passTo[1 * 4 + kPlusX] == 2 && made.ways.size() == 2, "and the balcony passes to the room's floor on the same side: two ways");
		Check(ok && made.mostWays == 2 && made.sidesWithTwoWays == 1 && made.mostLandings == 1 && made.waysLeftOut == 0, "so one side of one place has two ways, one of them a landing, and the four slots still hold both");
	}

	// 5b. a brink over two floors: the fall lands on the first floor under it, whatever order the places come in
	{
		std::vector<AvPxPairsPlace> places = { Place(0, -6000.0), Place(1, 0.0), Place(1, -3000.0) };
		AvPxPairsMade made;

		Reaches(places[0], kPlusX);
		Reaches(places[1], kMinusX);
		Reaches(places[2], kMinusX);

		bool const ok = Make(places, {}, &made);

		Check(ok && made.passTo[0 * 4 + kPlusX] == 2 && made.falls == 1, "a brink over two floors falls onto the higher of them (the first floor under it), not the one given first");
		Check(ok && made.ways.size() == 1 && made.mostWays == 1, "and there is no way from it to the floor under that one");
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
		Check(ok && made.ways.size() == 2 && made.levelPairs == 2 && made.falls == 0 && made.mostWays == 1 && made.waysLeftOut == 0, "two ways and no more: no way through the floor from a storey to the one under it");
	}

	// 6b. two places as near in height on one side: the wider way is the level pair, and the other still has its way
	{
		std::vector<AvPxPairsPlace> places = { Place(0, 0.0), Place(1, -100.0), Place(1, 100.0) };
		AvPxPairsMade made;

		Reaches(places[0], kPlusX);
		Reaches(places[1], kMinusX, 0.0f, 300.0f);
		Reaches(places[2], kMinusX, 300.0f, 1000.0f);

		bool ok = Make(places, {}, &made);

		Check(ok && made.level[0 * 4 + kPlusX] == 2 && WayOf(made, 0, kPlusX).width == 700.0f, "two places equally near in height across a side: the level partner is the one with the wider way");
		Check(ok && made.passTo[1 * 4 + kMinusX] == 0 && made.falls == 1 && WayOf(made, 1, kMinusX).width == 300.0f && WayOf(made, 1, kMinusX).level == 1 && made.waysLeftOut == 0,
			"the other, 100 mm higher, passes to it all the same: a short fall of less than a cell, held in its own slot");

		places[1].ground = 100.0;
		places[2].ground = -100.0;
		ok = Make(places, {}, &made);
		Check(ok && made.level[0 * 4 + kPlusX] == 2 && made.passTo[1 * 4 + kMinusX] == 0 && made.falls == 0 && made.heldByLower == 1 && WayOf(made, 1, kMinusX).fromA == 1 && made.waysLeftOut == 0,
			"and where the other is 100 mm lower, its slot names the place over it, which sends down that way");
	}

	// 7. a sliver's way, and floors that do not meet
	{
		std::vector<AvPxPairsPlace> places = { Place(0, 0.0), Place(1, 0.0) };
		AvPxPairsMade made;

		Reaches(places[0], kPlusX, 0.0f, 3.0f);
		Reaches(places[1], kMinusX);
		Check(Make(places, {}, &made) && made.level[0 * 4 + kPlusX] == 1 && OnlyWay(made).width == 3.0f, "a sliver's way is as wide as its own stretch, 3 mm");

		places[1].side[kMinusX].clear();
		Reaches(places[1], kMinusX, 500.0f, 1000.0f);
		Check(Make(places, {}, &made) && made.level[0 * 4 + kPlusX] == kAvPxPairsNone && made.ways.empty() && made.shutByWalls == 0, "two floors whose stretches on the common side do not overlap have no way (and no wall shut them)");

		places[0].side[kPlusX].clear();
		Reaches(places[0], kPlusX, 600.0f, 700.0f);
		Reaches(places[0], kPlusX, 650.0f, 900.0f);   // (two stretches that overlap: one length, counted once)
		Check(Make(places, {}, &made) && OnlyWay(made).width == 300.0f && made.piecesAsked == 2, "a floor's stretches that overlap one another are one length, counted once, and one piece of the side to look at");
	}

	// 7b. along z as along x, and a map of one row and one column
	{
		std::vector<AvPxPairsPlace> places = { Place(0, 0.0), Place(1, 0.0) };
		AvPxPairsMade made;

		Reaches(places[0], kPlusZ);
		Reaches(places[1], kMinusZ);

		bool const ok = AvPxPairs_Make(1, 2, kCell, places, {}, kPlenty, &made);

		Check(ok && made.level[0 * 4 + kPlusZ] == 1 && made.level[1 * 4 + kMinusZ] == 0 && OnlyWay(made).alongZ == 1, "two cells side by side along z pair as two along x do");

		Reaches(places[0], kPlusX);
		Reaches(places[1], kMinusX);
		Check(AvPxPairs_Make(2, 1, kCell, places, {}, kPlenty, &made) && made.level[0 * 4 + kPlusZ] == kAvPxPairsNone && made.level[0 * 4 + kPlusX] == 1 && made.ways.size() == 1,
			"the same two places on a map two across: the pair is the x one, and the z stretches reach no cell");
	}

	// 8. hostile input: refused alone, counted, the rest made
	{
		float const none = std::numeric_limits<float>::quiet_NaN();
		std::vector<AvPxPairsPlace> places = { Place(0, 0.0), Place(1, 0.0), Place(1, (double)none), Place(7, 0.0), Place(1, 0.0), Roofed(1, 0.0, -5.0), Roofed(1, 0.0, (double)none), Place(-1, 0.0) };
		AvPxPairsMade made;

		Reaches(places[0], kPlusX);
		Reaches(places[1], kMinusX);
		Reaches(places[2], kMinusX);
		Reaches(places[3], kMinusX);
		Reaches(places[4], kMinusX, 700.0f, 200.0f);   // (from past to: no stretch)
		Reaches(places[4], kMinusX, none, 500.0f);
		Reaches(places[4], kMinusX, -5.0f, 2000.0f);   // (past the side's ends: no stretch)
		Reaches(places[5], kMinusX);
		Reaches(places[6], kMinusX);
		Reaches(places[7], kMinusX);

		bool const ok = Make(places, { Wall(0, kPlusX, none, 1000.0f, -3000.0, 0.0), Wall(9, kPlusX, 0.0f, 1000.0f, -3000.0, 0.0), Wall(0, 5, 0.0f, 1000.0f, -3000.0, 0.0),
			Wall(0, kPlusX, 0.0f, 1000.0f, 0.0, -3000.0), Wall(0, kPlusX, 600.0f, 600.0f, -3000.0, 0.0), Wall(0, kPlusX, 0.0f, 1000.0f, (double)none, 0.0), Wall(0, -1, 0.0f, 1000.0f, -3000.0, 0.0) }, &made);

		Check(ok && made.level[0 * 4 + kPlusX] == 1 && made.levelPairs == 1 && made.ways.size() == 1 && OnlyWay(made).crest == 0.0 && OnlyWay(made).width == 1000.0f, "with hostile places and walls beside them the good pair is still made, whole");
		Check(ok && made.placesRefused == 5, "a place whose ground or room is no number, one whose room is less than none and those in a cell off the map are refused alone, and counted");
		Check(ok && made.stretchesRefused == 3, "a stretch that runs backwards, one that is no number and one past the side's ends are refused alone, and counted");
		Check(ok && made.wallsRefused == 7, "walls that are no number, in a cell off the map, on a side that is none, upside down or with no length are refused alone, and counted");
		Check(ok && made.level[2 * 4 + kMinusX] == kAvPxPairsNone && made.level[3 * 4 + kMinusX] == kAvPxPairsNone && made.level[4 * 4 + kMinusX] == kAvPxPairsNone && made.wayOf[5 * 4 + kMinusX] == kAvPxPairsNone,
			"and none of the refused has a partner");
		Check(Make(Two(Place(0, 0.0), Place(1, 0.0)), { Wall(0, kMinusX, 0.0f, 1000.0f, -3000.0, 0.0), Wall(1, kPlusX, 0.0f, 1000.0f, -3000.0, 0.0), Wall(0, kPlusZ, 0.0f, 1000.0f, -3000.0, 0.0) }, &made)
			&& made.wallsRefused == 0 && OnlyWay(made).crest == 0.0 && made.mostWallsOnASide == 0, "walls on the map's own edge stand between no two cells: passed over, not refused");
	}

	// 8b. a map that is none
	{
		std::vector<AvPxPairsPlace> places = { Place(0, 0.0) };
		AvPxPairsMade made;

		Check(!AvPxPairs_Make(0, 1, kCell, places, {}, kPlenty, &made) && !AvPxPairs_Make(2, -1, kCell, places, {}, kPlenty, &made), "a map with no cells across or along makes nothing");
		Check(!AvPxPairs_Make(2, 1, 0.0, places, {}, kPlenty, &made) && !AvPxPairs_Make(2, 1, (double)std::numeric_limits<float>::quiet_NaN(), places, {}, kPlenty, &made), "nor does a cell with no size, or one that is no number");
		Check(!AvPxPairs_Make(2, 1, kCell, places, {}, kPlenty, nullptr), "nor a call with nowhere to put the table");
		Check(!AvPxPairs_Make(65536, 65536, kCell, places, {}, kPlenty, &made) && made.level.empty(), "nor a map of more cells than a 32-bit number names");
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

		bool const ok = AvPxPairs_Make(side, side, kCell, places, {}, kPlenty, &made);

		Check(ok && made.level[0 * 4 + kPlusX] == 1 && made.level[0 * 4 + kMinusZ] == 2 && made.level[2 * 4 + kPlusZ] == 0 && made.ways.size() == 2 && made.level.size() == 12,
			"three places in the far corner of a map of 1,600,000,000 cells pair as on a small one, and the table is as long as the places");
	}

	// 9. what one sends the other gets: on a field of chance the slots and the ways agree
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
				walls.push_back(Wall(c, (int)(next() % 4u), (float)(next() % 500u), 500.0f + (float)(next() % 500u), -(double)(next() % 9000u), 0.0));
			}
		}

		AvPxPairsMade made;
		bool const ok = AvPxPairs_Make(across, along, kCell, places, walls, kPlenty, &made);
		int notBack = 0, notTheSlotsWay = 0, wrongKind = 0, nobodySends = 0, notSideBySide = 0, passedUp = 0;
		long long held = 0;

		for (size_t p = 0; ok && p < places.size(); p++)
		{
			for (int side = 0; side < 4; side++)
			{
				int const back = side ^ 1;
				size_t const slot = p * 4 + (size_t)side;
				int32_t const q = made.level[slot], to = made.passTo[slot], w = made.wayOf[slot];
				int32_t const other = q >= 0 ? q : to;

				notTheSlotsWay += (other >= 0) != (w >= 0) ? 1 : 0;
				notTheSlotsWay += (q >= 0 && to >= 0) ? 1 : 0;

				if (w >= 0 && other >= 0)
				{
					AvPxPairsWay const &way = made.ways[(size_t)w];

					notTheSlotsWay += ((way.a == (int32_t)p && way.b == other) || (way.b == (int32_t)p && way.a == other)) ? 0 : 1;
					held += q >= 0 ? 1 : 2;   // (a level pair is met from both its slots: two halves)
				}

				if (q >= 0)
				{
					notBack += (made.level[(size_t)q * 4 + (size_t)back] == (int32_t)p && made.wayOf[(size_t)q * 4 + (size_t)back] == w) ? 0 : 1;
				}

				if (to >= 0 && places[(size_t)to].ground < places[p].ground)
				{
					passedUp += made.wayOf[(size_t)to * 4 + (size_t)back] >= 0 ? 0 : 1;   // (a slot names a higher place only where that one's slot was taken)
				}
			}
		}

		for (AvPxPairsWay const &way : made.ways)
		{
			bool const near = fabs(places[(size_t)way.a].ground - places[(size_t)way.b].ground) <= kCell;

			wrongKind += (way.level != 0) == near ? 0 : 1;
			nobodySends += (way.fromA || way.fromB) ? 0 : 1;
			notSideBySide += places[(size_t)way.b].cell - places[(size_t)way.a].cell == (way.alongZ ? across : 1) ? 0 : 1;
			wrongKind += (way.width > 0.0f && way.crest <= std::min(places[(size_t)way.a].ground, places[(size_t)way.b].ground)) ? 0 : 1;   // (a crest is never under the higher floor)
		}

		Check(ok && made.levelPairs > 10 && made.falls > 10 && made.waysOverAWall > 0 && made.shutByWalls > 0, "a field of chance (30 cells, up to three floors each, walls) makes level pairs, falls, weirs and shut sides");
		Check(ok && made.work > 0 && made.workDone > 0 && made.workDone <= made.work, "and the work counted before it is no less than the steps it then took");
		Check(ok && notBack == 0, "every level partner's partner back is the place itself, by the same way");
		Check(ok && notTheSlotsWay == 0 && passedUp == 0, "every slot's partner is an end of the way the slot holds, and a slot names a higher place only where that one's own slot was taken");
		Check(ok && wrongKind == 0 && nobodySends == 0 && notSideBySide == 0, "every way is level or a fall by the cell's size, has an end that can send, a crest at or over the higher floor, and joins two cells side by side");
		Check(ok && (long long)made.ways.size() == made.levelPairs + made.falls + made.heldByLower + made.waysLeftOut && held == 2 * ((long long)made.ways.size() - made.waysLeftOut),
			"and the ways are the level pairs, the falls, those held by the lower place and those left out, each counted once");
	}

	// 10. two rooms side by side that open on one corridor at its own height
	{
		std::vector<AvPxPairsPlace> places = { Place(0, 0.0), Place(1, 0.0), Place(1, 0.0) };
		AvPxPairsMade made;

		Reaches(places[0], kPlusX);
		Reaches(places[1], kMinusX, 0.0f, 400.0f);
		Reaches(places[2], kMinusX, 600.0f, 1000.0f);

		bool ok = Make(places, {}, &made);

		Check(ok && made.ways.size() == 2 && made.mostWays == 2, "a corridor's place meets two rooms on one side, on different stretches: a way to each");
		Check(ok && made.level[0 * 4 + kPlusX] == 1 && made.level[1 * 4 + kMinusX] == 0, "the first room given is its level partner (the ways are as wide)");
		Check(ok && made.passTo[2 * 4 + kMinusX] == 0 && made.heldByLower == 1 && made.waysLeftOut == 0 && WayOf(made, 2, kMinusX).width == 400.0f && WayOf(made, 2, kMinusX).fromA == 1 && WayOf(made, 2, kMinusX).fromB == 1,
			"the second room's own slot names the corridor, and either can send: no way is left out");

		places[2].ground = 5.0;
		ok = Make(places, {}, &made);
		Check(ok && made.passTo[2 * 4 + kMinusX] == 0 && made.waysLeftOut == 0 && made.ways.size() == 2, "the same with the second room a hair under the corridor");
	}

	// 11. a way that fits no slot is counted
	{
		std::vector<AvPxPairsPlace> places = { Place(0, 0.0), Place(0, 400.0), Place(1, 0.0), Place(1, 300.0) };
		AvPxPairsMade made;

		Reaches(places[0], kPlusX);
		Reaches(places[1], kPlusX, 600.0f, 800.0f);
		Reaches(places[2], kMinusX, 0.0f, 400.0f);
		Reaches(places[3], kMinusX, 600.0f, 1000.0f);

		bool const ok = Make(places, {}, &made);

		Check(ok && made.ways.size() == 3 && made.level[0 * 4 + kPlusX] == 2 && made.level[1 * 4 + kPlusX] == 3, "a place with a level partner that also meets a place whose own slot is taken: three ways, two of them level pairs");
		Check(ok && made.waysLeftOut == 1 && made.levelPairs == 2 && made.falls == 0 && made.heldByLower == 0, "the third fits no slot and is counted as left out: the four slots do not hold this field");
	}

	// 12. of two places as near in height on one piece, a place's place across is the lower
	{
		// (the place in hand is the first; the two across it are 100 mm over and 100 mm under it, and each of those has a nearer place of its own)
		std::vector<AvPxPairsPlace> places = { Place(0, 0.0), Place(0, -150.0), Place(0, 150.0), Place(1, -100.0), Place(1, 100.0) };
		AvPxPairsMade made;

		for (int p = 0; p < 5; p++)
		{
			Reaches(places[(size_t)p], p < 3 ? kPlusX : kMinusX);
		}

		bool const ok = Make(places, {}, &made);
		int toTheLower = 0, toTheHigher = 0;

		for (AvPxPairsWay const &way : made.ways)
		{
			toTheLower += (way.a == 0 && way.b == 4) ? 1 : 0;
			toTheHigher += (way.a == 0 && way.b == 3) ? 1 : 0;
		}

		Check(ok && made.ways.size() == 3 && toTheLower == 1 && toTheHigher == 0, "of two places as near in height across one piece, a place's way is to the lower: water runs down");
	}

	// 13. THE WORK IS COUNTED BEFORE IT IS DONE, and a level built to hurt is refused whole
	{
		// two flat cells: one side, at most three pieces of it (four ends of stretches), two places reaching it, no wall: 3 x 2 x (1 + 2 + 0) steps
		AvPxPairsMade made;

		Check(Make(Two(Place(0, 0.0), Place(1, 0.0)), {}, &made) && made.work == 18 && !made.refusedForWork, "two flat cells: the work counted first is 18 steps, from the side's own counts");
		Check(made.workDone > 0 && made.workDone <= made.work, "and what the making then took is no more than that");
		Check(AvPxPairs_Make(2, 1, kCell, Two(Place(0, 0.0), Place(1, 0.0)), {}, 18, &made) && made.ways.size() == 1, "a budget of exactly the work counted makes the table");
		Check(!AvPxPairs_Make(2, 1, kCell, Two(Place(0, 0.0), Place(1, 0.0)), {}, 17, &made) && made.refusedForWork && made.work == 18 && made.ways.empty() && made.level.empty() && made.workDone == 0,
			"one step under it: nothing is made, and the count and the refusal are said");

		std::vector<AvPxPairsPlace> apart = { Place(0, 0.0), Place(2, 0.0) };

		Reaches(apart[0], kPlusX);
		Reaches(apart[1], kMinusX);
		Check(AvPxPairs_Make(3, 1, kCell, apart, {}, 0, &made) && made.work == 0 && made.ways.empty(), "places with no cell side by side cost no work: made even on a budget of none");
		Check(!AvPxPairs_Make(2, 1, kCell, Two(Place(0, 0.0), Place(1, 0.0)), {}, -5, &made) && made.refusedForWork, "a budget under nothing takes no side at all");

		// a level built to hurt: 300 floors stacked in each of two cells, each reaching the side in 10 stretches, and 100 walls between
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

		bool const refused = !AvPxPairs_Make(2, 1, kCell, hurt, hurtWalls, 100000000LL, &made);

		// (6,000 stretches and 100 walls: at most 12,199 pieces; 600 places reach the side: 12,199 x 600 x (1 + 600 + 100))
		Check(refused && made.refusedForWork && made.work == 12199LL * 600LL * 701LL && made.workDone == 0 && made.piecesAsked == 0 && made.ways.empty(),
			"a level built to hurt (600 floors in two cells, 6,000 stretches, 100 walls): its work is counted as 5,130,899,400 steps and it is refused whole on a budget of 100,000,000, before a side is cut");

		// counts that would wrap round are held at the largest number
		Check(AvPxPairs_Times(INT64_MAX / 2, 3) == INT64_MAX && AvPxPairs_Plus(INT64_MAX - 1, 5) == INT64_MAX && AvPxPairs_Times(0, INT64_MAX) == 0 && AvPxPairs_Times(-1, 2) == INT64_MAX && AvPxPairs_Plus(7, 8) == 15,
			"a count past the largest number is the largest number, never a small one");
	}

	printf("%d checks, %d failed\n", checksRun, checksFailed);
	return checksFailed ? 1 : 0;
}
