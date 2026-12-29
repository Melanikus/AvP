// The test for avpx/game/weather-water/water_reach.h: ONLY WHAT WATER CAN REACH IS A PLACE OF THE FIELD.
// What must hold: from the places where water can begin, the walk passes a way from an end that can send over it: down a fall and across level ground
// always, over a kerb, and up a fall only where the lower place's room reaches the brink; a place behind walls up to its ceiling, or over a brink the
// pool under it cannot rise to, is not reached; the ways are given with the doors open, so a room behind a door is reached; what is reached is the same
// whatever order the seeds come in, and is exactly what a slow sum of the same step finds; the places reached only over ways one end alone can send
// over are counted; and a seed or a way that names no place is refused alone (Tao 3). The ways are made by the rule of neighbours itself
// (water_pairs.h) from floors and walls, so each row reads as a room. Written 2026-12-29 for the AvP port. The program gives back a non-zero result
// if any check failed. It runs none of the game.

#include <stdio.h>

#include <limits>
#include <string>
#include <vector>

#include "water_reach.h"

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

static int const kPlusX = 0, kMinusX = 1;
static double const kCell = 1000.0;
static long long const kPlenty = std::numeric_limits<long long>::max();   // a budget of work no level here comes near (water_pairs.h: the work is counted first)

// a floor's place in a cell at a height (y grows down), reaching the whole of its cell's two sides along x; open to the sky unless a room is given
static AvPxPairsPlace Floor(int cell, double ground, double room = -1.0)
{
	AvPxPairsPlace p;
	AvPxPairsStretch whole;

	whole.from = 0.0f;
	whole.to = 1000.0f;
	whole.yFrom = whole.yTo = ground;   // (its edge at its own ground)
	p.cell = cell;
	p.ground = ground;
	p.roofed = room >= 0.0;
	p.room = room >= 0.0 ? room : 0.0;
	p.side[kPlusX].push_back(whole);
	p.side[kMinusX].push_back(whole);
	return p;
}

// a wall over the whole side of a cell toward +x, from its foot at y 0 up to a top
static AvPxPairsWall WallBeyond(int cell, double top)
{
	AvPxPairsWall w;

	w.cell = cell;
	w.side = kPlusX;
	w.from = 0.0f;
	w.to = 1000.0f;
	w.top = top;
	w.foot = 0.0;
	return w;
}

// the walk over a row of cells along x made from these floors and walls
static bool Walk(int cells, std::vector<AvPxPairsPlace> const &places, std::vector<AvPxPairsWall> const &walls, std::vector<int32_t> const &seeds, AvPxReachMade *made)
{
	AvPxPairsMade table;

	return AvPxPairs_Make(cells, 1, kCell, places, walls, {}, kPlenty, &table) && AvPxReach_Walk(places.size(), table.ways, seeds, made);
}

// which places were reached, as text: "1101"
static std::string Reached(AvPxReachMade const &made)
{
	std::string text;

	for (uint8_t const r : made.reached)
	{
		text += r ? '1' : '0';
	}

	return text;
}

int main()
{
	printf("only what water can reach\n");

	// 1. a closed box: the floor inside it is no place of the field
	{
		std::vector<AvPxPairsPlace> const places = { Floor(0, 0.0, 2500.0), Floor(1, 0.0, 2500.0), Floor(2, 0.0, 2500.0) };
		AvPxReachMade made;
		bool const ok = Walk(3, places, { WallBeyond(1, -3000.0) }, { 0 }, &made);

		Check(ok && Reached(made) == "110" && made.reachedCount == 2, "a room behind a wall up to its ceiling on every way in is not reached; the rooms before it are");
	}

	// 1b. the walk goes both ways across level ground
	{
		std::vector<AvPxPairsPlace> const places = { Floor(0, 0.0), Floor(1, 300.0), Floor(2, 0.0), Floor(3, -300.0) };
		AvPxReachMade made;
		bool const ok = Walk(4, places, {}, { 2 }, &made);

		Check(ok && Reached(made) == "1111" && made.onlyOverOneWayWays == 0 && made.oneWayWays == 0, "from a seed in the middle of a floor, the walk goes across level ground to both ends, over ways both ends can send over");
	}

	// 2. a basement under a stair from the yard: reached, down
	{
		std::vector<AvPxPairsPlace> const places = { Floor(0, 0.0), Floor(1, 700.0), Floor(2, 1400.0), Floor(3, 4400.0, 2500.0) };
		AvPxReachMade made;
		bool const ok = Walk(4, places, {}, { 0 }, &made);

		Check(ok && Reached(made) == "1111", "a basement under a stair and a 3 m drop from the yard is reached: down a fall always");
		Check(ok && made.oneWayWays == 1 && made.onlyOverOneWayWays == 1, "its ceiling is under the brink, so it is reached over a way one end alone can send over, and that is counted");
	}

	// 3. an upper room over a 3 m step from a hall
	{
		std::vector<AvPxPairsPlace> places = { Floor(0, 0.0, 2000.0), Floor(1, -3000.0, 2500.0), Floor(2, -3000.0, 2500.0) };
		AvPxReachMade made;

		Check(Walk(3, places, {}, { 0 }, &made) && Reached(made) == "100", "an upper room over a 3 m step from a hall whose ceiling is 2 m up is not reached: the hall's pool stops at its ceiling");

		places[0].room = 3000.0;
		Check(Walk(3, places, {}, { 0 }, &made) && Reached(made) == "111" && made.onlyOverOneWayWays == 0, "with the hall's room up to the step, the upper room is reached, and the room beyond it across level ground");

		places[0].roofed = false;
		Check(Walk(3, places, {}, { 0 }, &made) && Reached(made) == "111", "and so it is from a yard open to the sky under the step");

		places[0].roofed = true;
		places[0].room = 2000.0;
		Check(Walk(3, places, {}, { 2 }, &made) && Reached(made) == "111" && made.onlyOverOneWayWays == 1, "from the upper room the hall is reached whatever its ceiling: down the fall");
	}

	// 4. doors: the ways are made with the doors open
	{
		std::vector<AvPxPairsPlace> const places = { Floor(0, 0.0, 2500.0), Floor(1, 0.0, 2500.0), Floor(2, 0.0, 2500.0) };
		AvPxReachMade made;

		Check(Walk(3, places, {}, { 0 }, &made) && Reached(made) == "111", "a room whose only way in is a door in a doorway is reached: the door's face is no wall of the ways the walk is given");
		Check(Walk(3, places, { WallBeyond(0, -3000.0) }, { 0 }, &made) && Reached(made) == "100", "(the same doorway walled up to the ceiling: not reached)");
		Check(Walk(3, places, { WallBeyond(0, -3000.0) }, { 0, 2 }, &made) && Reached(made) == "111", "a room under a door's face that lies over its floor is reached from that face's seed, and the floor beside it in the room too");
	}

	// 4b. weirs: a kerb is passed, a wall under open sky is passed, a street does not reach a room behind a wall taller than the room
	{
		std::vector<AvPxPairsPlace> places = { Floor(0, 0.0, 2500.0), Floor(1, 0.0, 2500.0) };
		AvPxReachMade made;

		Check(Walk(2, places, { WallBeyond(0, -100.0) }, { 0 }, &made) && Reached(made) == "11", "a room behind a kerb 100 mm high is reached: the water passes once it stands over it");

		places[0].roofed = false;
		Check(Walk(2, places, { WallBeyond(0, -9000.0) }, { 0 }, &made) && Reached(made) == "10", "a street does not reach a room behind a wall taller than the room's ceiling");

		places[1].roofed = false;
		Check(Walk(2, places, { WallBeyond(0, -9000.0) }, { 0 }, &made) && Reached(made) == "11", "two yards under open sky with a 9 m wall between them: reached (the rule errs wet, and says so: the far yard is the rain's own)");
	}

	// 5. a source in a sealed room
	{
		std::vector<AvPxPairsPlace> const places = { Floor(0, 0.0, 2500.0), Floor(1, 0.0, 2500.0), Floor(2, 0.0, 2500.0), Floor(3, 0.0, 2500.0) };
		AvPxReachMade made;
		bool const ok = Walk(4, places, { WallBeyond(1, -3000.0) }, { 3 }, &made);

		Check(ok && Reached(made) == "0011" && made.reachedCount == 2, "a source in a sealed room reaches that room and nothing else");
	}

	// 5b. no seed, and a seed given more than once
	{
		std::vector<AvPxPairsPlace> const places = { Floor(0, 0.0), Floor(1, 0.0) };
		AvPxReachMade made;

		Check(Walk(2, places, {}, {}, &made) && Reached(made) == "00" && made.reachedCount == 0, "with no seed nothing is reached, and that is an answer, not a failure");
		Check(Walk(2, places, {}, { 1, 1, 1 }, &made) && Reached(made) == "11" && made.reachedCount == 2 && made.seedsRefused == 0, "a seed given three times is one place reached once");
	}

	// 6. hostile: seeds and ways that name no place; nowhere to put the answer
	{
		std::vector<AvPxPairsPlace> const places = { Floor(0, 0.0), Floor(1, 0.0), Floor(2, 5000.0, 1000.0) };
		AvPxPairsMade table;
		AvPxReachMade made;
		bool const tableOk = AvPxPairs_Make(3, 1, kCell, places, {}, {}, kPlenty, &table) && table.ways.size() == 2;

		Check(tableOk && AvPxReach_Walk(3, table.ways, { -1, 3, std::numeric_limits<int32_t>::max(), std::numeric_limits<int32_t>::min(), 0 }, &made) && made.seedsRefused == 4 && Reached(made) == "111",
			"seeds that name no place (under 0, one past the last, the largest and the smallest number) are refused alone and counted once each; the good one is walked");

		std::vector<AvPxPairsWay> broken = table.ways, asMade = table.ways;

		broken.resize(2);   // (two ways when the table was made; when it was not, the rows under fail and the test goes on)
		asMade.resize(2);

		broken[0].b = 3;                                        // one past the last place
		broken.push_back(asMade[1]);
		broken.back().a = -7;
		broken.push_back(asMade[1]);
		broken.back().b = std::numeric_limits<int32_t>::max();
		broken.push_back(asMade[1]);
		broken.back().b = broken.back().a;                      // one place twice
		Check(tableOk && AvPxReach_Walk(3, broken, { 1 }, &made) && made.waysRefused == 4 && Reached(made) == "011", "ways that name a place past the count, or one place twice, are not walked and are counted; the good way is");
		Check(tableOk && AvPxReach_Walk(2, table.ways, { 0 }, &made) && made.waysRefused == 1 && Reached(made) == "11" && made.reached.size() == 2, "with fewer places told than the ways name, the ways past them are refused and the rest walked");
		Check(tableOk && AvPxReach_Walk(0, table.ways, { 0 }, &made) && made.reached.empty() && made.waysRefused == 2 && made.seedsRefused == 1, "and with no place at all, every way and every seed is refused: nothing reached, no failure");
		Check(!AvPxReach_Walk(3, table.ways, { 0 }, nullptr), "with nowhere to put the answer there is none");
	}

	// 6b. the floor inside a pillar: the walls cut it out of the floor round it, nothing opens into it and no rain reaches it
	{
		std::vector<AvPxPairsPlace> places = { Floor(0, 0.0), Floor(1, 0.0), Floor(0, 0.0, 3000.0) };
		AvPxPairsInside pillar;
		AvPxPairsOn face;
		AvPxPairsMade table;
		AvPxReachMade made;

		places[2].side[kPlusX].clear();    // (the floor inside the pillar reaches no side of its cell)
		places[2].side[kMinusX].clear();
		face.from = 0.0f;
		face.to = 1600.0f;
		face.top = -3000.0;
		face.foot = 0.0;
		pillar.a = 0;
		pillar.b = 2;
		pillar.length = 1600.0f;   // (the pillar's four faces, round it)
		pillar.on.push_back(face);

		bool const ok = AvPxPairs_Make(2, 1, kCell, places, {}, { pillar }, kPlenty, &table) && AvPxReach_Walk(places.size(), table.ways, { 0, 1 }, &made);

		Check(ok && Reached(made) == "110" && table.shutByWalls == 1, "the floor inside a pillar's four faces is not reached: it is no place of the field, and nothing draws there");
	}

	// 7. a field of chance: the same whatever the order of the seeds, and exactly what a slow sum of the step finds
	{
		unsigned state = 20261229u;
		auto const next = [&state]() { state = state * 1664525u + 1013904223u; return state >> 8; };
		int const across = 8, along = 6;
		std::vector<AvPxPairsPlace> places;
		std::vector<AvPxPairsWall> walls;

		for (int c = 0; c < across * along; c++)
		{
			int const stack = 1 + (int)(next() % 3u);

			for (int s = 0; s < stack; s++)
			{
				AvPxPairsPlace p;

				p.cell = c;
				p.ground = -(double)(next() % 5u) * 700.0 - (double)s * 3000.0;
				p.roofed = next() % 3u != 0u;
				p.room = 500.0 + (double)(next() % 2400u);

				for (int side = 0; side < 4; side++)
				{
					if (next() % 3u != 0u)
					{
						AvPxPairsStretch stretch;

						stretch.from = (float)(next() % 600u);
						stretch.to = stretch.from + 1.0f + (float)(next() % 400u);
				stretch.yFrom = stretch.yTo = p.ground;
						p.side[side].push_back(stretch);
					}
				}

				places.push_back(p);
			}

			if (next() % 2u == 0u)
			{
				AvPxPairsWall w;

				w.cell = c;
				w.side = (int)(next() % 4u);
				w.from = 0.0f;
				w.to = 1000.0f;
				w.top = -90000.0;
				w.foot = 90000.0;
				walls.push_back(w);
			}
		}

		AvPxPairsMade table;
		bool const tableOk = AvPxPairs_Make(across, along, kCell, places, walls, {}, kPlenty, &table);
		std::vector<int32_t> seeds, seedsBack;

		for (size_t p = 0; p < places.size(); p += 17)
		{
			seeds.push_back((int32_t)p);
		}

		seedsBack.assign(seeds.rbegin(), seeds.rend());

		AvPxReachMade forth, back;
		bool const ok = tableOk && AvPxReach_Walk(places.size(), table.ways, seeds, &forth) && AvPxReach_Walk(places.size(), table.ways, seedsBack, &back);

		// the slow sum: over and over, every place reached passes it on over every way it can send over, until a whole pass changes nothing. Once for the
		// rule, once passing only the ways both ends can send over
		long long slowCount[2] = { 0, 0 };
		std::vector<uint8_t> slow[2];

		for (int both = 0; both < 2; both++)
		{
			slow[both].assign(places.size(), 0);

			for (int32_t const s : seeds)
			{
				slow[both][(size_t)s] = 1;
			}

			for (bool changed = tableOk; changed;)
			{
				changed = false;

				for (AvPxPairsWay const &way : table.ways)
				{
					bool const fromA = way.fromA && (!both || way.fromB), fromB = way.fromB && (!both || way.fromA);

					if (fromA && slow[both][(size_t)way.a] && !slow[both][(size_t)way.b])
					{
						slow[both][(size_t)way.b] = 1;
						changed = true;
					}

					if (fromB && slow[both][(size_t)way.b] && !slow[both][(size_t)way.a])
					{
						slow[both][(size_t)way.a] = 1;
						changed = true;
					}
				}
			}

			for (uint8_t const r : slow[both])
			{
				slowCount[both] += r;
			}
		}

		Check(ok && forth.reached == back.reached && forth.reachedCount == back.reachedCount && forth.onlyOverOneWayWays == back.onlyOverOneWayWays,
			"a field of chance (48 cells, up to three floors each, walls): the same places reached, and the same count, whatever the order of the seeds");
		Check(ok && forth.reached == slow[0] && forth.reachedCount == slowCount[0], "and exactly the places a slow sum of the same step reaches");
		Check(ok && forth.onlyOverOneWayWays == slowCount[0] - slowCount[1] && forth.onlyOverOneWayWays > 0, "the places reached only over ways one end alone can send over are the slow sum's too");
		Check(ok && forth.reachedCount > (long long)seeds.size() + 5 && forth.reachedCount < (long long)places.size() - 5 && forth.oneWayWays > 3,
			"(the field is no easy one: the walk reaches more than its seeds and fewer than all, and some ways are one end's alone)");
	}

	printf("%d checks, %d failed\n", checksRun, checksFailed);
	return checksFailed ? 1 : 0;
}
