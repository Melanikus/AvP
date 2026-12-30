// The test for the level a place reads from the card's water (avpx/game/weather-water/water_level_read.h: the sums of avpx/shaders/hlsl/snowPools.fxh
// ReadCardWaterTopWithin again, line for line, so that a program can run them). What must hold, each for the picture or the words it was written for:
// a pool stands level; a channel beside a platform that runs off into it keeps its own level to the wall; a dry floor under a sill is never lifted to the sill's
// water, whether that water stands or runs off; a stair in thin water is lifted nowhere, wherever the cells' middles fell along its treads; a stair's cell with a
// pool's depth is no slab at one level; deep running water lifts a stair onto ONE sloping sheet with no step from cell to cell; a hall's water comes down to the
// run over its last cell with no wall; at a stair's foot the sheet meets the pool with no wall; a basin's side keeps its level. And the shader holds the same
// numbers and the same sums' key lines as the header.
// Written 2026-12-23 for the AvP port. tests/build.ps1 compiles this, and the program gives back a non-zero result if any check failed. It runs none of the game.

#include <math.h>
#include <stdio.h>

#include <fstream>
#include <sstream>
#include <string>

#include "water_level_read.h"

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

static bool Near(float a, float b, float within)
{
	return fabsf(a - b) <= within;
}

// One of the game's source files as text, found from this file's own place, with Windows line ends made plain
static std::string ReadSourceFile(char const *name)
{
	std::string const path = __FILE__;
	std::string::size_type const tests = path.rfind("tests");
	std::string plain;

	if (tests != std::string::npos)
	{
		std::ifstream file((path.substr(0, tests) + name).c_str(), std::ios::binary);
		std::stringstream all;
		all << file.rdbuf();

		for (char const letter : all.str())
		{
			if (letter != '\r')
			{
				plain += letter;
			}
		}
	}

	return plain;
}

static bool Has(std::string const &text, std::string const &part)
{
	return text.find(part) != std::string::npos;
}

// A cell: its ground (y, mm, y grows down), its water, whether a pool may stand in it; with a ground on the sheet
static AvPxLevelCell Cell(float ground, float depth, bool stands)
{
	AvPxLevelCell const c = { 0.0f, depth, ground, true, stands ? 1.0f : 0.0f };
	return c;
}

// The copy of the first sheet's cell that the second sheet holds across a way in: no ground of the second sheet, the yard's own ground, water and second number
static AvPxLevelCell Ghost(AvPxLevelCell yard)
{
	yard.hasGround = false;
	yard.ghost = true;
	return yard;
}

// A cell with no ground on the sheet and no copy either: its numbers are whatever the pictures carry there
static AvPxLevelCell NoGround(float ground, float depth)
{
	AvPxLevelCell c = Cell(ground, depth, true);
	c.hasGround = false;
	return c;
}

// The lift of a ground corner whose floor is at floorY, a share `toB` of the way from cell a's middle to cell b's (the other two cells of the four have no share)
static float LiftBetween(AvPxLevelCell a, AvPxLevelCell b, float toB, float floorY)
{
	AvPxLevelCell cells[4] = { a, b, a, b };

	cells[0].across = 1.0f - toB;
	cells[1].across = toB;
	cells[2].across = 0.0f;
	cells[3].across = 0.0f;
	return AvPxLevel_Lift(cells, toB >= 0.5f ? 1 : 0, floorY);
}

int main()
{
	printf("a pool stands level\n");
	{
		AvPxLevelCell const a = Cell(0.0f, 300.0f, true), b = Cell(40.0f, 340.0f, true);   // one pool over two cells: the second's ground 40 lower, its water 40 deeper
		Check(Near(LiftBetween(a, b, 0.0f, 0.0f), 300.0f, 0.01f) && Near(LiftBetween(a, b, 0.5f, 20.0f), 320.0f, 0.01f) && Near(LiftBetween(a, b, 1.0f, 40.0f), 340.0f, 0.01f),
			"a corner on the pool's floor rises to the one level, from either cell and between them");
		Check(Near(LiftBetween(Cell(0.0f, 20.0f, true), Cell(0.0f, 20.0f, true), 0.5f, 0.0f), 0.0f, 0.01f), "water under a pool's depth says no level: the film's own business");
	}

	printf("a channel beside a platform that runs off into it (the surface once climbed to the platform's)\n");
	{
		AvPxLevelCell const channel = Cell(0.0f, 300.0f, true), platform = Cell(-1000.0f, 100.0f, false);
		bool flat = true;

		for (int k = 0; k <= 20; k++)
		{
			flat = flat && Near(LiftBetween(channel, platform, (float)k / 21.0f, 0.0f), 300.0f, 0.01f);
		}

		Check(flat, "a corner on the channel's floor keeps the channel's own level all the way to the platform's wall: no climb");

		bool noSlab = true;

		for (int k = 1; k <= 20; k++)
		{
			noSlab = noSlab && LiftBetween(channel, platform, (float)k / 21.0f, -1000.0f) < 2.0f;
		}

		Check(noSlab, "and a corner on the platform beside its running-off edge is lifted by no level (under 2 mm, the incline's own trace where the channel's depth blends in): its water is a film");
	}

	printf("a dry floor under a sill\n");
	{
		AvPxLevelCell const floorCell = Cell(0.0f, 0.0f, true);
		bool dry = true;

		for (int k = 0; k <= 20; k++)
		{
			dry = dry && (k == 20 || LiftBetween(floorCell, Cell(-1400.0f, 60.0f, true), (float)k / 20.0f, 0.0f) <= 0.001f);   // the sill's water stands (the floor's own cell among the four)
			dry = dry && LiftBetween(floorCell, Cell(-1400.0f, 60.0f, false), (float)k / 20.0f, 0.0f) <= 0.001f;   // it runs off into the room
			dry = dry && LiftBetween(floorCell, Cell(-1400.0f, 400.0f, false), (float)k / 20.0f, 0.0f) <= 0.001f;  // a river off the sill
		}

		Check(dry, "the floor is lifted to the sill's water nowhere, whether that water stands, trickles off or pours off: no sheet on end");
		Check(LiftBetween(floorCell, Cell(-1400.0f, 60.0f, true), 1.0f, 0.0f) > 1000.0f,
			"(what the reader cannot tell, held here so that nobody leans on it: a place at the very middle of the sill's own cell, with standing water on the sill and none of its own floor among the four, reads as a pit and rises; the ground's meshes lay no floor there: water_cover_area.h)");
	}

	printf("a stair: cells a metre apart and a metre down, treads between them\n");
	{
		// THIN WATER: wherever the cells' middles fell along their treads, the treads lie up to a riser over or under the line through the cells' grounds
		bool hugs = true;

		for (int k = 0; k <= 20; k++)
		{
			float const toB = (float)k / 20.0f, line = 1000.0f * toB;

			for (float off = -250.0f; off <= 250.0f; off += 125.0f)
			{
				hugs = hugs && LiftBetween(Cell(0.0f, 5.0f, false), Cell(1000.0f, 5.0f, false), toB, line + off) <= 0.001f;
				hugs = hugs && LiftBetween(Cell(0.0f, 60.0f, false), Cell(1000.0f, 60.0f, false), toB, line + off) <= 0.001f;
			}
		}

		Check(hugs, "in 5 mm and in 60 mm of running water no tread is lifted, a riser over the line or a riser under it: the water follows the steps");
		Check(LiftBetween(Cell(0.0f, 80.0f, false), Cell(1000.0f, 80.0f, false), 0.0f, 150.0f) <= 0.001f && LiftBetween(Cell(0.0f, 80.0f, true), Cell(1000.0f, 80.0f, true), 0.0f, 150.0f) > 200.0f,
			"a tread 150 mm under its cell's ground in 80 mm of water: no slab at the cell's one level when the water runs off (and there was one while it read as a pool)");

		// DEEP WATER: one sloping sheet, the same from either side of a cell's border, rising with the depth
		bool sheet = true, smooth = true;
		float last = -1.0f;

		for (int k = 0; k <= 40; k++)
		{
			float const toB = (float)k / 40.0f, line = 1000.0f * toB;
			float const onLine = LiftBetween(Cell(0.0f, 400.0f, false), Cell(1000.0f, 400.0f, false), toB, line);
			float const under = LiftBetween(Cell(0.0f, 400.0f, false), Cell(1000.0f, 400.0f, false), toB, line + 200.0f);
			float const over = LiftBetween(Cell(0.0f, 400.0f, false), Cell(1000.0f, 400.0f, false), toB, line - 200.0f);

			sheet = sheet && Near(onLine, 400.0f, 0.5f) && Near(under, 600.0f, 0.5f) && Near(over, 200.0f, 0.5f);
			smooth = smooth && (last < 0.0f || fabsf(onLine - last) < 1.0f);
			last = onLine;
		}

		Check(sheet, "in 400 mm of running water every tread, on the line, 200 under it or 200 over it, rises to ONE sheet 400 over the line: the nosings are under it");
		Check(smooth, "and the sheet has no step from one cell to the next");

		float const half = LiftBetween(Cell(0.0f, 200.0f, false), Cell(1000.0f, 200.0f, false), 0.5f, 500.0f);
		Check(half > 50.0f && half < 150.0f, "at 200 mm it has risen part of the way (half of its 200): the steps still show as bumps");
		Check(kAvPxLevelSkimFrom == 100.0f && kAvPxLevelSkimWhole == 300.0f, "it starts to ride at 100 mm and rides wholly by 300 (ours)");
	}

	printf("where the run meets standing water\n");
	{
		// A HALL'S EDGE: the hall's cells hold 300 mm standing; its last cell before the stair runs off, 250 deep, on the same floor
		AvPxLevelCell const hall = Cell(0.0f, 300.0f, true), outlet = Cell(0.0f, 250.0f, false);
		bool down = true, noWall = true;
		float last = LiftBetween(hall, outlet, 0.0f, 0.0f);

		Check(Near(last, 300.0f, 0.01f), "in the hall the water stands at its level");

		for (int k = 1; k <= 200; k++)
		{
			float const now = LiftBetween(hall, outlet, (float)k / 200.0f, 0.0f);

			down = down && now <= last + 0.1f;
			noWall = noWall && last - now < 15.0f;
			last = now;
		}

		Check(down && noWall && last > 100.0f && last < 260.0f, "over its last cell the surface comes down to the run's, never up by a tenth of a millimetre, with no wall of water (under 15 mm between places 5 mm apart)");

		// A STAIR'S FOOT: the last stair cell runs off 300 deep a metre over the pool's floor; the pool stands 500 deep. Treads between them at the line's own height
		AvPxLevelCell const stair = Cell(-1000.0f, 300.0f, false), pool = Cell(0.0f, 500.0f, true);
		bool meets = true;
		float lastTop = 0.0f;

		for (int k = 0; k <= 200; k++)
		{
			float const toPool = (float)k / 200.0f, floorY = -1000.0f + 1000.0f * toPool;
			float const top = floorY - LiftBetween(stair, pool, toPool, floorY);   // the surface's y

			meets = meets && (k == 0 || fabsf(top - lastTop) < 30.0f) && top <= floorY + 0.001f;
			lastTop = top;
		}

		Check(meets, "down the last metre of a stair into a pool the surface has no wall of water (under 30 mm between places 5 mm apart) and is never under the floor");
		Check(Near(lastTop, -500.0f, 0.5f), "and it ends at the pool's own level");
	}

	printf("a basin's steep side keeps its level\n");
	{
		// a corner 2 m under the grounds of its cells, which hold one pool 2.5 m deep at the corner; one of them spills (runs off) beside it
		AvPxLevelCell cells[4] = { Cell(0.0f, 500.0f, true), Cell(0.0f, 500.0f, true), Cell(0.0f, 500.0f, true), Cell(0.0f, 480.0f, false) };

		for (int i = 0; i < 4; i++)
		{
			cells[i].across = 0.25f;
		}

		Check(Near(AvPxLevel_Lift(cells, 0, 2000.0f), 2500.0f, 1.0f), "it rises to the pool's level though a cell beside it runs off: a level said by the reach is kept");

		cells[0].hasGround = false;
		Check(AvPxLevel_Lift(cells, 0, 2000.0f) <= 0.001f, "and a place lying in a cell with no ground on the sheet takes no level by the reach, as before");
	}

	printf("a raised pool beside a floor that drains (found in review, by running these sums)\n");
	{
		// a basin standing H over a floor with a pool D deep in it; the floor beside it runs off under a film. The place is on the floor
		float const cases[4][2] = { { 1000.0f, 500.0f }, { 600.0f, 400.0f }, { 1000.0f, 1500.0f }, { 3000.0f, 300.0f } };
		bool dry = true;

		for (int c = 0; c < 4; c++)
		{
			for (int k = 0; k <= 20; k++)
			{
				dry = dry && LiftBetween(Cell(0.0f, 1.0f, false), Cell(-cases[c][0], cases[c][1], true), (float)k / 40.0f, 0.0f) <= 0.001f;
				dry = dry && LiftBetween(Cell(0.0f, 0.2f, false), Cell(-cases[c][0], cases[c][1], true), (float)k / 40.0f, 0.0f) <= 0.001f;
			}
		}

		Check(dry, "the floor is lifted nowhere toward the basin, whatever the basin's height and depth: a pool's depth is not the run's");
	}

	printf("how much a pool may stand in a cell\n");
	{
		Check(AvPxLevel_Stands(0.0f, 1000.0f, 50.0f) == 0.0f && AvPxLevel_Stands(0.0f, 100.0f, 55.0f) == 0.0f, "a neighbour whose surface lies well under this cell's ground: none, the water runs off (a stair's next cell; a dip deeper than its water)");
		Check(AvPxLevel_Stands(0.0f, 1000.0f, 1000.0f) == 1.0f && AvPxLevel_Stands(0.0f, 1000.0f, 1300.0f) == 1.0f && AvPxLevel_Stands(0.0f, 0.0f, 0.0f) == 1.0f && AvPxLevel_Stands(0.0f, -200.0f, 0.0f) == 1.0f,
			"a neighbour whose water has risen to this ground or over it, a level dry neighbour, a higher one: wholly");
		Check(Near(AvPxLevel_Stands(0.0f, 1000.0f, 980.0f), 0.5f, 0.001f) && Near(AvPxLevel_Stands(0.0f, 1000.0f, 990.0f), 0.75f, 0.001f) && kAvPxLevelStandsOver == 40.0f,
			"and evenly between over the last 40 mm the pool below rises: half with 20 mm to go");

		// A TREAD GOING UNDER: its cell holds 50 mm; as the pool below rises past its ground the lift comes in by degrees, with no jump
		bool even = true;
		float last = 0.0f;

		for (int k = 0; k <= 40; k++)
		{
			AvPxLevelCell cells[4] = { Cell(0.0f, 50.0f, true), Cell(0.0f, 50.0f, true), Cell(0.0f, 50.0f, true), Cell(0.0f, 50.0f, true) };

			for (int i = 0; i < 4; i++)
			{
				cells[i].across = 0.25f;
				cells[i].stands = AvPxLevel_Stands(0.0f, 1000.0f, 1000.0f - 40.0f + (float)k);   // the pool below from 40 mm under this ground up to it
			}

			float const now = AvPxLevel_Lift(cells, 0, 0.0f);

			even = even && now >= last - 0.001f && now - last < 5.0f;
			last = now;
		}

		Check(even && Near(last, 50.0f, 0.01f), "a tread's 50 mm goes from a film to a pool's level by under 5 mm for each millimetre the pool below rises, ending at its level");

		// A LANDING FILLING BESIDE A STAIR: the landing's cell may hold a pool and its water deepens from 35 to 50 mm; the stair's cell beside it runs off under a film
		bool gentle = true;
		float before = LiftBetween(Cell(0.0f, 35.0f, true), Cell(1000.0f, 5.0f, false), 0.3f, 0.0f);

		Check(before <= 0.001f, "a landing holding 35 mm beside a stair's top says no level yet");

		for (int k = 1; k <= 150; k++)
		{
			float const now = LiftBetween(Cell(0.0f, 35.0f + 0.1f * (float)k, true), Cell(1000.0f, 5.0f, false), 0.3f, 0.0f);

			gentle = gentle && now >= before - 0.001f && now - before < 2.0f;
			before = now;
		}

		Check(gentle && Near(before, 50.0f, 0.01f), "as it deepens past a pool's depth its level comes in over the next few millimetres (under 2 mm for each tenth of a millimetre: 46 mm over the 6 mm past a pool's depth, as it always came in), not in one jump, and stands at its 50 mm by then");
	}

	printf("a floor standing over its cell's ground (the water's ground under cover)\n");
	{
		// the bed's cell (ground 0), all four cells alike; the depth the ground under cover reads (use 2) for floors at several heights over the bed
		auto reads = [](float depth, bool stands, float floorOver, int use)
		{
			AvPxLevelCell cells[4] = { Cell(0.0f, depth, stands), Cell(0.0f, depth, stands), Cell(0.0f, depth, stands), Cell(0.0f, depth, stands) };

			for (int i = 0; i < 4; i++)
			{
				cells[i].across = 0.25f;
			}

			return AvPxLevel_DepthOnGround(cells, -floorOver, use);
		};

		Check(Near(reads(100.0f, true, 0.0f, 2), 100.0f, 0.01f) && Near(reads(100.0f, true, 50.0f, 2), 100.0f, 0.01f) && Near(reads(100.0f, true, -50.0f, 2), 100.0f, 0.01f),
			"the bed itself, and a floor within the ground's own unevenness of it either way, reads the cell's water whole");
		Check(reads(100.0f, true, 532.0f, 2) <= 0.001f && reads(400.0f, true, 532.0f, 2) <= 0.001f && reads(100.0f, true, 798.0f, 2) <= 0.001f,
			"a rail's top 532 mm over the bed is dry in 100 mm and in 400 mm of standing water (and one 798 over): the water has not risen over it");
		Check(Near(reads(600.0f, true, 532.0f, 2), 600.0f - 472.0f, 0.01f) && Near(reads(1000.0f, true, 798.0f, 2), 1000.0f - 738.0f, 0.01f),
			"once the pool stands over the rail its top has what stands over it: it floods then, not before");
		Check(Near(reads(20.0f, false, 300.0f, 2), 20.0f, 0.01f) && Near(reads(20.0f, false, 150.0f, 2), 20.0f, 0.01f) && Near(reads(20.0f, false, 532.0f, 2), 20.0f, 0.01f),
			"where the cell's water runs off (a stair), a tread 150, 300 or 532 mm over the cell's ground has the running film as it is");
		Check(Near(reads(300.0f, true, 150.0f, 2), 300.0f - 90.0f, 0.01f), "a tread 150 mm over the ground of a cell that has gone under a pool 300 deep has the 210 that stand over it");
		Check(Near(reads(100.0f, true, 532.0f, 1), 100.0f, 0.01f) && Near(reads(100.0f, true, 532.0f, 0), 100.0f, 0.01f) && kAvPxLevelGroundUneven == 60.0f && kAvPxLevelSameGround == 500.0f,
			"and it is not asked of the ground under the sky or of snow (use 1, use 0): those read as they always did");
	}

	printf("the join of the two sheets at a way in: on the line the two surfaces are one\n");
	{
		// The four cells round a place near a doorway whose line runs along z at fx = 0.5: the yard's two cells toward -x (0 and 2), the building's two toward +x (1 and 3).
		// ON THE FIRST SHEET the building's cells are the roof's own, 3 m up, with a film of rain; ON THE SECOND they are the room's floor and the yard's two are ghosts.
		// The yard's mesh (first sheet) and the room's (second) meet on the line: there the two must read the same height and the same depth
		struct Case
		{
			char const *name;
			AvPxLevelCell yardA, yardB, room;
		};
		Case const cases[5] = {
			{ "a pool in the yard, a film in the room", Cell(0.0f, 300.0f, true), Cell(20.0f, 320.0f, true), Cell(0.0f, 30.0f, true) },
			{ "a pool in both", Cell(0.0f, 300.0f, true), Cell(20.0f, 320.0f, true), Cell(0.0f, 100.0f, true) },
			{ "a film in both", Cell(0.0f, 20.0f, true), Cell(0.0f, 25.0f, true), Cell(0.0f, 5.0f, true) },
			{ "the yard running off into the room, deep", Cell(0.0f, 300.0f, false), Cell(0.0f, 280.0f, false), Cell(150.0f, 200.0f, false) },
			{ "the yard running off into the room, half deep", Cell(0.0f, 150.0f, false), Cell(0.0f, 170.0f, false), Cell(150.0f, 60.0f, false) } };
		AvPxLevelCell const roof = Cell(-3000.0f, 5.0f, true);

		for (Case const &c : cases)
		{
			AvPxLevelCell const first[4] = { c.yardA, roof, c.yardB, roof }, second[4] = { Ghost(c.yardA), c.room, Ghost(c.yardB), c.room };
			bool sameLift = true, sameDepth = true, someWater = false;

			for (int k = 0; k <= 10; k++)
			{
				float const fz = (float)k / 10.0f;
				float const liftFirst = AvPxLevel_LiftAt(first, 0.5f, fz, 0.0f), liftSecond = AvPxLevel_LiftAt(second, 0.5f, fz, 0.0f);
				float const depthFirst = AvPxLevel_DepthOnGroundAt(first, 0.5f, fz, 0.0f, 1), depthSecond = AvPxLevel_DepthOnGroundAt(second, 0.5f, fz, 0.0f, 2);

				sameLift = sameLift && Near(liftFirst, liftSecond, 0.01f);
				sameDepth = sameDepth && Near(depthFirst, depthSecond, 0.01f);
				someWater = someWater || depthFirst > 1.0f;
			}

			Check(sameLift && sameDepth && someWater, std::string(c.name) + ": all along the line the second sheet reads the yard's level and depth to a hundredth of a mm, as the yard's own mesh does");
		}

		// what the run case is, said by a number: the yard pours in 300 mm deep and both meshes ride at its full depth on the line (before the run's reach the roof's wet
		// cells pulled the first sheet's line metres up and its incline died beside every cover)
		{
			AvPxLevelCell const first[4] = { cases[3].yardA, roof, cases[3].yardB, roof };
			Check(Near(AvPxLevel_LiftAt(first, 0.5f, 0.0f, 0.0f), 300.0f, 0.5f), "a yard pouring in 300 mm deep is drawn 300 mm deep at the line, the roof's wet cells beside it or not");
		}

		// half a cell in and further, the second sheet is itself: the same as with no ghost at all
		{
			Case const &c = cases[1];
			AvPxLevelCell const second[4] = { Ghost(c.yardA), c.room, Ghost(c.yardB), c.room };
			AvPxLevelCell const alone[4] = { NoGround(c.yardA.ground, 100.0f), c.room, NoGround(c.yardB.ground, 100.0f), c.room };
			Check(Near(AvPxLevel_LiftAt(second, 1.0f, 0.3f, 0.0f), AvPxLevel_LiftAt(alone, 1.0f, 0.3f, 0.0f), 0.01f)
				&& Near(AvPxLevel_DepthOnGroundAt(second, 1.0f, 0.3f, 0.0f, 2), 100.0f, 0.01f), "at the room's first cell middle the second sheet reads its own water alone");

			// and between the line and there the surface comes from the yard's to the room's with no step
			bool smooth = true, falls = true;
			float last = AvPxLevel_LiftAt(second, 0.5f, 0.3f, 0.0f), lastDepth = AvPxLevel_DepthOnGroundAt(second, 0.5f, 0.3f, 0.0f, 2);

			for (int k = 1; k <= 100; k++)
			{
				float const fx = 0.5f + 0.5f * (float)k / 100.0f;
				float const lift = AvPxLevel_LiftAt(second, fx, 0.3f, 0.0f), depth = AvPxLevel_DepthOnGroundAt(second, fx, 0.3f, 0.0f, 2);

				smooth = smooth && fabsf(lift - last) < 12.0f && fabsf(depth - lastDepth) < 12.0f;
				falls = falls && lift <= last + 0.01f && depth <= lastDepth + 0.01f;
				last = lift;
				lastDepth = depth;
			}

			Check(smooth && falls, "from the line to half a cell in, a 300 mm yard comes down to a 100 mm room evenly: never more than 12 mm in a hundredth of a cell, never back up");
		}

		// A DOOR ONE CELL WIDE, at its jamb: the yard's cell in front of the door is a ghost (0), the yard's cell in front of the wall is not (2: no pair through a wall),
		// the door's own room cell (1) and the room's cell behind the wall (3). At the jamb's own point the second sheet still reads the door's yard cell alone
		{
			AvPxLevelCell const yard = Cell(0.0f, 300.0f, true), room = Cell(0.0f, 100.0f, true);
			AvPxLevelCell const second[4] = { Ghost(yard), room, NoGround(0.0f, 100.0f), room };
			Check(Near(AvPxLevel_LiftAt(second, 0.5f, 0.5f, 0.0f), 300.0f, 0.01f) && Near(AvPxLevel_DepthOnGroundAt(second, 0.5f, 0.5f, 0.0f, 2), 300.0f, 0.01f),
				"at a jamb (one ghost of the four, at a corner of its square) the second sheet reads the yard's cell alone, as on a straight line");
			Check(Near(AvPxLevel_LiftAt(second, 0.5f, 1.0f, 0.0f), 100.0f, 0.01f), "half a cell along the wall from the jamb the room's floor is at the room's own level: no water through the wall");
		}

		// A GHOST ON ANOTHER FLOOR takes nothing: a pooled yard 3 m over a stairwell's floor (a fall's top). The floor below keeps its own reading, to the bit
		{
			AvPxLevelCell const yard = Cell(-3000.0f, 300.0f, true), well = Cell(0.0f, 20.0f, true);
			AvPxLevelCell const second[4] = { Ghost(yard), well, Ghost(yard), well }, alone[4] = { NoGround(-3000.0f, 20.0f), well, NoGround(-3000.0f, 20.0f), well };
			bool same = true;

			for (int k = 0; k <= 10; k++)
			{
				float const fx = 0.5f + 0.05f * (float)k;
				same = same && AvPxLevel_LiftAt(second, fx, 0.5f, 0.0f) == AvPxLevel_LiftAt(alone, fx, 0.5f, 0.0f) && AvPxLevel_LiftAt(second, fx, 0.5f, 0.0f) <= 0.001f
					&& Near(AvPxLevel_DepthOnGroundAt(second, fx, 0.5f, 0.0f, 2), 20.0f, 0.01f);
			}

			Check(same, "a stairwell's floor 3 m under a pooled yard does not rise and keeps its own 20 mm, right up to the line: a ghost on another floor holds nothing back");
		}

		Check(kAvPxLevelRunReach == 1500.0f && kAvPxLevelRunPast == 2000.0f, "a cell counts whole for a place's run within 1.5 m of its floor and not at all from 2 m (ours)");
	}

	printf("the water's flow at a way in: read by the shares the depth is read by\n");
	{
		// The same doorway: the yard's two cells toward -x (0 and 2) run toward the door at an angle, the room's two (1 and 3) run straight on, and the roof's
		// own cells on the first sheet carry the rain's film running another way altogether. Net outflow, mm of depth a step, along x and along z
		auto const with = [](AvPxLevelCell c, float x, float z) { c.flowX = x; c.flowZ = z; return c; };
		AvPxLevelCell const yardA = with(Cell(0.0f, 300.0f, true), 30.0f, -8.0f), yardB = with(Cell(0.0f, 300.0f, true), 26.0f, 6.0f), room = with(Cell(0.0f, 200.0f, true), 50.0f, 0.0f);
		AvPxLevelCell const roof = with(Cell(-3000.0f, 5.0f, true), -3.0f, 7.0f);
		AvPxLevelCell const first[4] = { yardA, roof, yardB, roof }, second[4] = { Ghost(yardA), room, Ghost(yardB), room };
		bool oneOnTheLine = true, theYardsOwn = true, plainDiffers = false, itselfInside = true, between = true;

		for (int k = 0; k <= 10; k++)
		{
			float const fz = (float)k / 10.0f;
			float firstX = 0.0f, firstZ = 0.0f, secondX = 0.0f, secondZ = 0.0f, plainX = 0.0f, plainZ = 0.0f, insideX = 0.0f, insideZ = 0.0f, midX = 0.0f, midZ = 0.0f;

			AvPxLevel_FlowOnGroundAt(first, 0.5f, fz, 0.0f, 1, &firstX, &firstZ);
			AvPxLevel_FlowOnGroundAt(second, 0.5f, fz, 0.0f, 2, &secondX, &secondZ);
			AvPxLevel_FlowOnGroundAt(first, 0.5f, fz, 0.0f, 0, &plainX, &plainZ);
			AvPxLevel_FlowOnGroundAt(second, 1.0f, fz, 0.0f, 2, &insideX, &insideZ);
			AvPxLevel_FlowOnGroundAt(second, 0.75f, fz, 0.0f, 2, &midX, &midZ);

			float const yardX = yardA.flowX + (yardB.flowX - yardA.flowX) * fz, yardZ = yardA.flowZ + (yardB.flowZ - yardA.flowZ) * fz;

			oneOnTheLine = oneOnTheLine && Near(firstX, secondX, 0.001f) && Near(firstZ, secondZ, 0.001f);
			theYardsOwn = theYardsOwn && Near(firstX, yardX, 0.001f) && Near(firstZ, yardZ, 0.001f);
			plainDiffers = plainDiffers || fabsf(plainX - yardX) > 5.0f;
			itselfInside = itselfInside && Near(insideX, room.flowX, 0.001f) && Near(insideZ, room.flowZ, 0.001f);
			between = between && midX > yardX && midX < room.flowX;
		}

		Check(oneOnTheLine, "on the line where the two meshes meet, the second sheet reads the first sheet's flow as the first sheet's own mesh does: one flow, along and across");
		Check(theYardsOwn && plainDiffers, "and that is the yard's own cells' alone: the roof's cell beside the doorway counts for nothing (blended plain, as the flow was read, it is 5 mm a step off and more)");
		Check(itselfInside && between, "half a cell in, the second sheet's flow is its own; between the two it comes from the one to the other");

		// the shares add up to 1, and blending the depth by them is the depth's own read
		AvPxLevelCell const mixed[4] = { Ghost(yardA), room, Cell(0.0f, 310.0f, true), Cell(-3000.0f, 5.0f, true) };
		float share[4];
		bool whole = true, theDepths = true;

		for (int k = 0; k <= 10; k++)
		{
			float const fx = 0.05f + 0.09f * (float)k, fz = 0.95f - 0.09f * (float)k;

			AvPxLevel_SharesAt(mixed, fx, fz, 0.0f, 1, share);
			whole = whole && Near(share[0] + share[1] + share[2] + share[3], 1.0f, 0.0001f);
			theDepths = theDepths && Near(share[0] * mixed[0].depth + share[1] * mixed[1].depth + share[2] * mixed[2].depth + share[3] * mixed[3].depth, AvPxLevel_DepthOnGroundAt(mixed, fx, fz, 0.0f, 1), 0.01f);
		}

		Check(whole && theDepths, "the four shares add up to 1, and the depth blended by them is the depth's own read");

		std::string const pools = ReadSourceFile("avpx/shaders/hlsl/snowPools.fxh"), ground = ReadSourceFile("avpx/shaders/hlsl/floodSnowSnow.psh"), flowPass = ReadSourceFile("avpx/shaders/hlsl/snowCardFlow.psh");
		std::string const read = ReadSourceFile("avpx/shaders/hlsl/snowCardRead.psh"), shared = ReadSourceFile("avpx/shaders/hlsl/snowCard.fxh");

		Check(Has(pools, "share = sum > 0.001f ? weight / max(sum, 0.001f) : across;") && Has(pools, "return share.x * a + share.y * b + share.z * c + share.w * d;")
			&& Has(ground, "flow = ReadCardFlowByShares(Flux, flowCorner, CardSizeOf(MapSize, CardRows), CardRows, flowShare);") && !Has(pools, "ReadFluxNet") && !Has(ground, "ReadFluxNet"),
			"the shader blends the flow by the shares the depth was read by, and the plain blend of the flux is gone");
		// EVERY READ IS HELD TO ITS SHEET (snowPools.fxh HoldToSheet): each reader of the tall picture holds the v of its taps between the middles of the sheet's first and last row, so
		// the empty row between two sheets is read by nobody (tests/compiled_shader_rows_test.cpp runs the hold itself). The twin above takes the four cells as it is handed them: it reads no picture and has no edge to hold
		size_t held = 0;

		for (size_t at = pools.find("HoldToSheet(low.y + size.w, rows)"); at != std::string::npos; at = pools.find("HoldToSheet(low.y + size.w, rows)", at + 1))
		{
			held++;
		}

		Check(Has(pools, "return min(max(v, (rows.y + 0.5f) * rows.z), (rows.y + rows.x - 0.5f) * rows.z);") && held == 3 && Has(pools, "HoldToSheet(corner.y + size.w, rows)")
			&& !Has(pools, "float4(low + float2(0.0f, size.w), 0.0f, 0.0f)") && !Has(pools, "float4(corner + float2(0.0f, size.w), 0.0f, 0.0f)"),
			"the depth's, the depth on the ground's, the pool's level's and the flow's readers each hold their taps to the sheet, by the middles of its first and last row, and none reads a tap past it unheld");
		Check(Has(flowPass, "bool ghost = Ask.x > 0.5f && named && Same(its.x, cell.x) && ground < 0.5f && tex2Dlod(Cells, AtTexel(its)).r > 0.5f;")
			&& Has(read, "return Ring.x > 0.5f && Ring.z > 0.5f && named && Same(its.x, cell.x) && tex2Dlod(Cells, AtTexel(cell)).r < 0.5f && tex2Dlod(Cells, AtTexel(its)).r > 0.5f;")
			&& Has(flowPass, "float source = tex2Dlod(Ghosts, at).r;") && Has(read, "float source = tex2Dlod(Ghosts, AtTexel(cell)).r;") && shared.find("CardGhostAt") == std::string::npos,
			"which cells are ghosts is one test for the pass that copies the level and the pass that copies the flow");
	}

	printf("the shader holds the same numbers and sums (snowPools.fxh, snowCardRead.psh, read as text)\n");
	{
		std::string const pools = ReadSourceFile("avpx/shaders/hlsl/snowPools.fxh"), read = ReadSourceFile("avpx/shaders/hlsl/snowCardRead.psh");

		Check(Has(pools, "static const float kPoolFrom = 40.0f, kPoolWhole = 120.0f;") && Has(pools, "static const float kPoolUnder = 3000.0f;") && Has(pools, "static const float kPoolOwn = 250.0f;")
			&& Has(pools, "static const float kSkimFrom = 100.0f, kSkimWhole = 300.0f;") && Has(pools, "static const float kRunWater = 0.5f;"), "the shader's seven numbers are the header's");
		Check(kAvPxLevelPoolFrom == 40.0f && kAvPxLevelPoolWhole == 120.0f && kAvPxLevelPoolUnder == 3000.0f && kAvPxLevelPoolOwn == 250.0f && kAvPxLevelRunWater == 0.5f, "and the header's are those");
		Check(Has(pools, "float4 holdsAPool = across * itsOwn * stands * smoothstep(kPoolFrom, kPoolWhole, depth);"), "a cell that runs off holds no pool");
		Check(Has(pools, "float4 weight = dot(onItsOwnFloor, 1.0f) > 0.0001f ? onItsOwnFloor : (itsOwnFloorIsHere > 0.0001f ? noHigherThanIt : withinTheReach * itsCellHasAGround);"), "the three tiers");
		Check(Has(pools, "float inclineLift = max(floorY - (lineGround - lineDepth), 0.0f) * smoothstep(kSkimFrom, kSkimWhole, runDepth) * nearTheLine;")
			&& Has(pools, "float runDepth = dot(wet * (1.0f - stands), depth) / max(runs, 0.000001f);")
			&& Has(pools, "float nearTheLine = saturate(2.0f - abs(floorY - lineGround) / kPoolOwn);"), "the incline, its share by the depth, and its gate by the place's own floor");
		Check(Has(pools, "float poolComesIn = saturate(64.0f * onItsFloor / max(dot(across * itsOwn * stands, nearItsFloor), 0.000001f));") && Has(pools, "max(floorY - top, 0.0f) * poolComesIn")
			&& Has(pools, "float4 poolHere = across * itsOwn * stands * step(kPoolFrom, depth);") && Has(pools, "saturate(dot(poolHere, nearItsFloor) / max(dot(poolHere, 1.0f) + runsOnItsFloor, 0.000001f))")
			&& Has(pools, "float lift = max(anothersLevel, lerp(inclineLift, itsOwnLevel, poolsShare));") && Has(pools, "bool rides = runs > 0.0001f && abs(lift - levelLift) > 0.001f;"),
			"how a pool on the place's own floor and the incline are told apart and blended");
		Check(Has(pools, "static const float kSameGround = 500.0f;") && Has(pools, "static const float kGroundUneven = 60.0f;") && Has(pools, "float4 over = max(ground - expected - kGroundUneven, 0.0f);")
			&& Has(pools, "depth = lerp(depth, max(depth - over, 0.0f), stands);") && Has(pools, "if (use > 1.5f)"), "the depth read's rule for a floor standing over its cell's ground, asked only with use 2");
		Check(Has(pools, "static const float kRunReach = 1500.0f, kRunPast = 2000.0f;")
			&& Has(pools, "float4 wet = across * itsOwn * step(kRunWater, depth) * saturate((kRunPast - abs(floorY - ground)) / (kRunPast - kRunReach));"), "a run's cells are those within the run's reach of the place's floor, by the header's two numbers");
		Check(Has(pools, "return step(0.25f, third) * step(third, 0.75f);") && Has(read, "copy = float4(water, stands, 0.5f, 0.0f);")
			&& Has(ReadSourceFile("avpx/game/weather-water/water_under_cover.h"), "bool const allowed = (fromSky && !partnerSky) || (fromSky == partnerSky && (fromSize > partnerSize || (fromSize == partnerSize && from < s)));"),
			"a ghost is the read picture's third number at 0.5, written by the read pass for a cell the game names a source for (a picture of one number reads 1 there: no ghost)");
		Check(Has(pools, "away.w = saturate(2.0f * max(max(highX, highZ), 0.0f));") && Has(pools, "float4 each = lerp(1.0f, away, ghost * saturate(nearness));")
			&& Has(pools, "return across * lerp(own, 1.0f, ghost);"), "the join's sum: the cells that are no ghost keep none of their share on a ghost's square and all of it half a cell off, the ghosts keep theirs");
		Check(Has(pools, "float4 itsOwn = max(step(0.5f, float4(cell0.r, cell1.r, cell2.r, cell3.r)), ghost);")
			&& Has(pools, "float4 across = AcrossAtAJoin(float4((1.0f - f.x) * (1.0f - f.y), f.x * (1.0f - f.y), (1.0f - f.x) * f.y, f.x * f.y), f, ghost, nearItsFloor);")
			&& Has(pools, "across = AcrossAtAJoin(across, f, GhostCells(float4(read0.b, read1.b, read2.b, read3.b)), saturate(2.0f - abs(ground - expected) / kPoolOwn));"),
			"both readers take the join, the level's and the depth's, each by the ghost's nearness to the place's own floor");
		Check(Has(ReadSourceFile("avpx/renderer/shared/snow_card_draw.cpp"), "{ { 0, card.scratch }, { 1, card.cells }, { 2, card.state }, { 3, card.next }, { 4, card.ghosts }, { 5, card.widths }, { 6, readsLevel } }, 2, secondRing, 1);")
			&& Has(read, "float water = max(Sound(tex2Dlod(From, AtTexel(its)).r), 0.0f), stands = saturate(SoundOr(Stands(its), 1.0f));"),
			"and a ghost is written in the one draw that writes its source's own cell, from the first ring's water there and the second number worked out for that cell");
		Check(Has(ReadSourceFile("avpx/renderer/shared/flood_snow_draw.cpp"), "float const underGroundRead[4] = { 2.0f, groundRead[1], groundRead[2], groundRead[3] };"),
			"and use 2 is what the second sheet's ground is drawn with, the first sheet's put back after it");
		// THE WALL'S CARD ROWS ARE THE SNOW'S REGISTER, NOT THE LAMP'S: c26 and c27 belong to the lamp's cone and fall (lightShapes.fxh; tests/shoulder_lamp_test.cpp counts them), and the
		// wall pass that set c26 for its own rows overwrote the lamp's look for whatever drew next. floodSnowWall.psh reads CardRows from c31, where floodSnowSnow.psh reads its own, and the draw sets that one
		Check(Has(ReadSourceFile("avpx/shaders/hlsl/floodSnowWall.psh"), "float4 CardRows : register(c31);") && Has(ReadSourceFile("avpx/shaders/hlsl/floodSnowSnow.psh"), "float4 CardRows : register(c31);")
			&& Has(ReadSourceFile("avpx/renderer/shared/flood_snow_draw.cpp"), "device->SetPixelShaderConstantF(31, wallCardRows, 1);")
			&& !Has(ReadSourceFile("avpx/renderer/shared/flood_snow_draw.cpp"), "SetPixelShaderConstantF(26, wallCardRows"),
			"SOURCE: the wall's card rows are in c31, the snow's own register, and set there: c26 and c27 stay the lamp's");
		Check(Has(read, "stands = other.r > 0.5f ? min(stands, 1.0f - saturate((otherSurface - me.a) / kStandsOver)) : stands;") && Has(read, "static const float kStandsOver = 40.0f;")
			&& Has(pools, "float4 stands = saturate(float4(read0.g, read1.g, read2.g, read3.g));"), "the read pass's second number is the same sum with the same 40 mm, the least over the neighbours, and the reader takes it as a share");
	}

	printf("the join's four distances are four separate sums (snowPools.fxh, read as text: the game's own compiler dropped the fourth of a vector of them)\n");
	{
		std::string const pools = ReadSourceFile("avpx/shaders/hlsl/snowPools.fxh");
		size_t const from = pools.find("float4 AcrossAtAJoin("), to = pools.find("// THE CARD'S DEPTH ON ITS OWN GROUND", from == std::string::npos ? 0 : from);
		std::string const join = (from != std::string::npos && to != std::string::npos) ? pools.substr(from, to - from) : std::string();

		Check(!join.empty() && Has(join, "float lowX = abs(f.x) - 0.5f, highX = abs(f.x - 1.0f) - 0.5f, lowZ = abs(f.y) - 0.5f, highZ = abs(f.y - 1.0f) - 0.5f;"), "the place's distance to the low and the high cells, each way, as four numbers");
		Check(Has(join, "away.x = saturate(2.0f * max(max(lowX, lowZ), 0.0f));") && Has(join, "away.y = saturate(2.0f * max(max(highX, lowZ), 0.0f));") &&
		      Has(join, "away.z = saturate(2.0f * max(max(lowX, highZ), 0.0f));") && Has(join, "away.w = saturate(2.0f * max(max(highX, highZ), 0.0f));"),
			"each of the four cells' distances is its own sum, in the cells' order (low, +x, +z, both)");
		Check(!Has(join, "float4(0.0f, 1.0f, 0.0f, 1.0f)") && !Has(join, "max(max(offX, offZ)"), "and not the greater of two vectors of four, which the game's compiler made three of");
	}

	printf("the bodies' waves at the line where the two sheets meet (flood_snow_draw.cpp, read as text)\n");
	{
		std::string const draw = ReadSourceFile("avpx/renderer/shared/flood_snow_draw.cpp");
		size_t const from = draw.find("// THE GROUND UNDER COVER (water under cover: water_under_cover.h)"), to = draw.find("if (!toldUnder[sheet])");
		std::string const under = (from != std::string::npos && to != std::string::npos && to > from) ? draw.substr(from, to - from) : std::string();

		Check(!under.empty() && Has(under, "DrawRange(device, underGroundLayer, range.firstIndex, range.indexCount);"), "the part that draws the ground under cover (each later sheet by its range) is found");
		Check(!Has(under, "noWaves") && !Has(under, "SetTexture(6,") && !Has(under, "SetPixelShaderConstantF(12,") && !Has(under, "SetVertexShaderConstantF(19,"),
			"it leaves the waves' picture and its two places as the first sheet's draw set them: a corner of either sheet on the line reads the same rise, so a wave does not tear the surface there");
	}

	printf("a floor's part standing over its cell's ground (a platform's corner in a cell whose middle is over the track bed 2.1 m below; water_cover_area.h lays it)\n");
	{
		// the place on the platform (y 1477), lying in a bed cell (ground y 3605); two of its four cells the bed's, two the platform's
		auto const four = [](float bedDepth, bool bedStands, float platformDepth, bool platformStands)
		{
			struct Four { AvPxLevelCell cells[4]; } f = { { Cell(3605.0f, bedDepth, bedStands), Cell(1477.0f, platformDepth, platformStands), Cell(3605.0f, bedDepth, bedStands), Cell(1477.0f, platformDepth, platformStands) } };

			f.cells[0].across = 0.4f;
			f.cells[1].across = 0.3f;
			f.cells[2].across = 0.2f;
			f.cells[3].across = 0.1f;
			return f;
		};

		auto a = four(500.0f, true, 5.0f, false);

		Check(AvPxLevel_Lift(a.cells, 0, 1477.0f) <= 0.001f, "a film running on the platform, the bed under 500 mm of pool: the place is not lifted (the bed's water stands 1.6 m under it)");
		Check(Near(AvPxLevel_DepthOnGround(a.cells, 1477.0f, 2), 5.0f, 0.01f), "and its water is the platform's film, 5 mm: none of the bed's 500 mm");

		auto b = four(500.0f, true, 200.0f, true);

		Check(Near(AvPxLevel_Lift(b.cells, 0, 1477.0f), 200.0f, 1.0f), "the platform under 200 mm of its own pool: lifted to the platform's level, not the bed's");

		auto c = four(2500.0f, true, 372.0f, true);

		Check(Near(AvPxLevel_Lift(c.cells, 0, 1477.0f), 372.0f, 1.0f), "the hall flooded past the platform (the bed's water 2.5 m deep, 372 mm over the platform): the place is under that one pool's level");

		auto d = four(2500.0f, true, 0.0f, false);

		Check(Near(AvPxLevel_Lift(d.cells, 0, 1477.0f), 372.0f, 1.0f), "and it is under it even while the platform's own cells say nothing yet: a lower ground's water reaches a floor over it only once it has risen past it, which is then true");
	}

	printf("%d checks, %d failed\n", checksRun, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
