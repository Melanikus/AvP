// The test for avpx/game/weather-water/water_movers_frame.h: WHICH MOVER'S WINDOW OF THE WATER'S MAP IS MADE AGAIN THIS FRAME. What must hold: a mover that
// has gone a quarter of the map's cell from where its window was made, by its place or by what its turn does to its farthest corner, has moved, and one that
// sways less has not; at most one window is made a frame, the movers that moved
// taking their turns round from the one after the last made; a mover that moved by one cell is made once and then, standing where it was made, never again; none
// moved, none made. Written 2026-12-29 for the AvP port.
// tests/build.ps1 compiles every tests/*_test.cpp file by itself and runs it; main() returns a non-zero result if any check failed. It runs none of the game.

#include <stdio.h>

#include <string>
#include <vector>

#include "water_movers_frame.h"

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

// A STUB MOVER, as the build-up keeps one: where it stands and how it is turned now, and where and how its window was made
struct StubMover
{
	int place[3], turn[9];
	int madePlace[3], madeTurn[9];
	double radius;
	int lastPlace[3], lastTurn[9], kept;   // the frame before, and the frames running it kept them (at rest)
};

static StubMover StandingStill(int x, int y, int z)
{
	StubMover m = { { x, y, z }, { 65536, 0, 0, 0, 65536, 0, 0, 0, 65536 }, { x, y, z }, { 65536, 0, 0, 0, 65536, 0, 0, 0, 65536 }, 2000.0, { x, y, z }, { 65536, 0, 0, 0, 65536, 0, 0, 0, 65536 }, 0 };
	return m;
}

// ONE FRAME of the build-up's call, on stubs: the movers that moved, the one made again (its window made: it now stands where it was made), and how many were made
static int Frame(std::vector<StubMover> *movers, int *lastMade)
{
	std::vector<bool> moved(movers->size(), false);

	for (size_t i = 0; i < movers->size(); i++)
	{
		StubMover &m = (*movers)[i];

		// (as the build-up does: at rest after kAvPxMoversFrameRestFrames frames keeping place and turn, and then any difference from the window's is a move)
		m.kept = AvPxMoversFrame_Kept(m.place, m.turn, m.lastPlace, m.lastTurn) ? (m.kept + 1 < kAvPxMoversFrameRestFrames ? m.kept + 1 : kAvPxMoversFrameRestFrames) : 0;
		for (int k = 0; k < 3; k++) { m.lastPlace[k] = m.place[k]; }
		for (int k = 0; k < 9; k++) { m.lastTurn[k] = m.turn[k]; }
		moved[i] = AvPxMoversFrame_Moved(m.place, m.turn, m.madePlace, m.madeTurn, m.radius, AvPxMoversFrame_Reach(1000.0))
			|| (m.kept >= kAvPxMoversFrameRestFrames && AvPxMoversFrame_Moved(m.place, m.turn, m.madePlace, m.madeTurn, m.radius, 0.0));
	}

	int const next = AvPxMoversFrame_Next(moved, *lastMade);

	if (next < 0)
	{
		return 0;
	}

	StubMover &made = (*movers)[(size_t)next];

	for (int i = 0; i < 3; i++) { made.madePlace[i] = made.place[i]; }
	for (int i = 0; i < 9; i++) { made.madeTurn[i] = made.turn[i]; }
	*lastMade = next;
	return 1;
}

int main()
{
	printf("whether a mover moved\n");
	{
		double const reach = AvPxMoversFrame_Reach(1000.0);   // a quarter of a metre's cell
		StubMover still = StandingStill(1000, -500, 2000), slid = still, nudged = still, turned = still, swayed = still;

		slid.place[0] += 1000;          // one cell along x (a cell is a metre)
		nudged.place[2] += 249;         // under a quarter of the cell
		turned.turn[0] = 60000;         // a swinging door: its place is the same, its far corner 2 m out
		turned.turn[2] = 26000;
		swayed.radius = 3000.0;         // a palm's crown 3 m out, its turn wavering a little
		swayed.turn[0] = 65500;
		swayed.turn[2] = 200;

		Check(reach == 250.0 && AvPxMoversFrame_Reach(0.0) == 0.0, "the reach is a quarter of the map's cell: 250 of a metre; a cell that is no size has none");
		Check(!AvPxMoversFrame_Moved(still.place, still.turn, still.madePlace, still.madeTurn, still.radius, reach), "one standing and turned as its window was made has not moved");
		Check(AvPxMoversFrame_Moved(slid.place, slid.turn, slid.madePlace, slid.madeTurn, slid.radius, reach), "one a cell along has moved");
		Check(!AvPxMoversFrame_Moved(nudged.place, nudged.turn, nudged.madePlace, nudged.madeTurn, nudged.radius, reach)
			&& AvPxMoversFrame_Moved(nudged.place, nudged.turn, nudged.madePlace, nudged.madeTurn, nudged.radius, 0.0), "one nudged 249 of a 1000 cell has not moved far enough; with no reach any change counts");
		Check(AvPxMoversFrame_Moved(turned.place, turned.turn, turned.madePlace, turned.madeTurn, turned.radius, reach), "one turned where it stands (a swinging door) has moved");
		Check(!AvPxMoversFrame_Moved(swayed.place, swayed.turn, swayed.madePlace, swayed.madeTurn, swayed.radius, reach), "a crown swaying a little in the wind has not moved far enough (its far corner carried about 27 of 250)");
	}

	printf("how far a turn carries a corner, the names, and the movers asked for by name\n");
	{
		// A TURN OF 0.1 RADIAN about the upright axis, 3,000 out: the true way of the far corner is 2 sin(0.05) x 3,000 = 299.9 (the bound before it said 899)
		int const straight[9] = { 65536, 0, 0, 0, 65536, 0, 0, 0, 65536 }, tenth[9] = { 65209, 0, -6543, 0, 65536, 0, 6543, 0, 65209 };
		int const here[3] = { 0, 0, 0 };
		double const carried = AvPxMoversFrame_Carried(tenth, straight, 3000.0);

		// (the farthest any corner of that circle really goes along an axis, walked a degree at a time by the matrix itself, both ways round)
		double walked = 0.0;

		for (int degree = 0; degree < 360; degree++)
		{
			double const x = 3000.0 * cos(degree * 3.14159265358979 / 180.0), z = 3000.0 * sin(degree * 3.14159265358979 / 180.0);

			for (int way = 0; way < 2; way++)
			{
				double const side = (way ? -6543.0 : 6543.0) / 65536.0, kept = (65209.0 - 65536.0) / 65536.0;
				double const dx = fabs(kept * x + side * z), dz = fabs(kept * z - side * x);

				walked = dx > walked ? dx : walked;
				walked = dz > walked ? dz : walked;
			}
		}

		Check(carried >= walked - 0.001 && carried < walked * 1.01, "a turn of a tenth of a radian carries a corner 3,000 out by what it truly does: " + std::to_string(carried) + " held, " + std::to_string(walked) + " walked");
		Check(!AvPxMoversFrame_Moved(here, tenth, here, straight, 2000.0, 250.0) && AvPxMoversFrame_Moved(here, tenth, here, straight, 3000.0, 250.0),
			"so 2,000 out it is carried 200 and has not moved a reach of 250; 3,000 out it has");
		Check(AvPxMoversFrame_Carried(tenth, straight, sqrt(-1.0)) == 0.0 && AvPxMoversFrame_Carried(straight, straight, 3000.0) == 0.0, "a radius that is no number, or no change of turn: carried nowhere");

		Check(AvPxMoversFrame_NameForTheLog(nullptr) == "(no name)" && AvPxMoversFrame_NameForTheLog("Door\n01") == "Door?01" && AvPxMoversFrame_NameForTheLog(std::string(90, 'a').c_str()).size() == 40u,
			"a name for the log: plain characters, at most 40, and none said so");
		Check(AvPxMoversFrame_Named("Door 01", "Door_01/Door_02") && AvPxMoversFrame_Named("Door 02", "Door_01/Door_02"), "each of two movers asked for by name is one of them");
		Check(!AvPxMoversFrame_Named("Door 0", "Door_01/Door_02") && !AvPxMoversFrame_Named("Door 011", "Door_01/Door_02") && !AvPxMoversFrame_Named("palm2", "Door_01/Door_02")
			&& !AvPxMoversFrame_Named("", "Door_01//") && !AvPxMoversFrame_Named(nullptr, "") && !AvPxMoversFrame_Named("Door 01", ""), "part of a name, a longer one, another, no name, or nothing asked: not one of them");
	}

	printf("one window a frame, the movers taking their turns round\n");
	{
		Check(AvPxMoversFrame_Next(std::vector<bool>(), -1) == -1 && AvPxMoversFrame_Next(std::vector<bool>(4, false), 2) == -1, "no movers, or none moved: none made");

		std::vector<bool> const all(3, true);

		Check(AvPxMoversFrame_Next(all, -1) == 0 && AvPxMoversFrame_Next(all, 0) == 1 && AvPxMoversFrame_Next(all, 1) == 2 && AvPxMoversFrame_Next(all, 2) == 0,
			"three that moved: the first, then the one after the last made, round to the first again");
		Check(AvPxMoversFrame_Next(all, 7) == 0 && AvPxMoversFrame_Next(all, -5) == 0, "a last made that is no mover of the list starts from the first");

		std::vector<bool> const oneOfFour = { false, false, true, false };

		Check(AvPxMoversFrame_Next(oneOfFour, -1) == 2 && AvPxMoversFrame_Next(oneOfFour, 2) == 2 && AvPxMoversFrame_Next(oneOfFour, 3) == 2, "one that moved of four: it, whichever was last");
	}

	printf("a stub mover moved by one cell is made once, a still one never\n");
	{
		std::vector<StubMover> movers = { StandingStill(0, 0, 0), StandingStill(5000, 0, 5000) };
		int lastMade = -1, made = 0, madeOfTheStill = 0;

		movers[1].place[2] += 1000;   // the second slides a cell along z

		for (int frame = 0; frame < 10; frame++)
		{
			int const before = lastMade;

			made += Frame(&movers, &lastMade);
			madeOfTheStill += (lastMade == 0 && before != 0) ? 1 : 0;
		}

		Check(made == 1 && lastMade == 1 && madeOfTheStill == 0, "over ten frames: one window made, of the mover that moved (" + std::to_string(made) + " made), and none of the still one");

		// a crown that sways every frame by less than the reach: never made
		std::vector<StubMover> palm = { StandingStill(0, 0, 0) };
		int palmLast = -1, palmMade = 0;

		palm[0].radius = 3000.0;

		for (int frame = 0; frame < 60; frame++)
		{
			palm[0].turn[2] = (frame % 2) ? 150 : -150;   // swaying to and fro
			palm[0].place[0] = (frame % 3) - 1;          // and its place by a unit
			palmMade += Frame(&palm, &palmLast);
		}

		Check(palmMade == 0, "a crown swaying every frame by less than a quarter cell: no window over 60 frames (" + std::to_string(palmMade) + " made)");

		// A DOOR THAT RESTS 20 PAST ITS LAST WINDOW: a slide of 1,520 a quarter cell a frame (windows at 250 ... 1,500), then 20 more, then still: one last window, at
		// 1,520, once it has kept its place kAvPxMoversFrameRestFrames frames; and one that rests just on its last window makes no more
		for (int pastIt = 20; pastIt >= 0; pastIt -= 20)
		{
			std::vector<StubMover> door = { StandingStill(0, 0, 0) };
			int doorLast = -1, doorMade = 0, madeAtRest = 0;

			for (int frame = 0; frame < 40; frame++)
			{
				door[0].place[0] = frame < 6 ? 250 * (frame + 1) : 1500 + pastIt;

				int const madeNow = Frame(&door, &doorLast);

				doorMade += madeNow;
				madeAtRest += (frame >= 6 && madeNow) ? 1 : 0;
			}

			Check(pastIt == 20 ? (doorMade == 7 && madeAtRest == 1 && door[0].madePlace[0] == 1520) : (doorMade == 6 && madeAtRest == 0),
				pastIt == 20 ? "a door resting 20 past its last window: one last window at rest, so the map holds it where it stays (" + std::to_string(doorMade) + " made, the last at " + std::to_string(door[0].madePlace[0]) + ")"
					: "a door resting just on its last window makes no more (" + std::to_string(doorMade) + " made)");
		}

		// two that keep moving each frame: each made in turn, never two in one frame
		int turnsOfEach[2] = { 0, 0 }, mostAFrame = 0;

		for (int frame = 0; frame < 10; frame++)
		{
			movers[0].place[0] += 300;   // (past the reach each frame)
			movers[1].place[0] += 300;

			int const madeNow = Frame(&movers, &lastMade);

			mostAFrame = madeNow > mostAFrame ? madeNow : mostAFrame;
			turnsOfEach[lastMade] += madeNow;
		}

		Check(mostAFrame == 1 && turnsOfEach[0] == 5 && turnsOfEach[1] == 5, "two that move every frame: one window a frame at most, each mover made in turn (" + std::to_string(turnsOfEach[0])
			+ " and " + std::to_string(turnsOfEach[1]) + " of ten)");
	}

	printf("%d checks, %d failed\n", checksRun, checksFailed);
	return checksFailed ? 1 : 0;
}
