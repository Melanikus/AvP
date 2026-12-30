// The test for avpx/game/weather-water/water_movers_frame.h: WHICH MOVER'S WINDOW OF THE WATER'S MAP IS MADE AGAIN THIS FRAME. What must hold: a mover that
// stands or turns otherwise than its window was made with has moved, and one that does neither has not; at most one window is made a frame, the movers that moved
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
};

static StubMover StandingStill(int x, int y, int z)
{
	StubMover m = { { x, y, z }, { 65536, 0, 0, 0, 65536, 0, 0, 0, 65536 }, { x, y, z }, { 65536, 0, 0, 0, 65536, 0, 0, 0, 65536 } };
	return m;
}

// ONE FRAME of the build-up's call, on stubs: the movers that moved, the one made again (its window made: it now stands where it was made), and how many were made
static int Frame(std::vector<StubMover> *movers, int *lastMade)
{
	std::vector<bool> moved(movers->size(), false);

	for (size_t i = 0; i < movers->size(); i++)
	{
		StubMover const &m = (*movers)[i];
		moved[i] = AvPxMoversFrame_Moved(m.place, m.turn, m.madePlace, m.madeTurn);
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
		StubMover still = StandingStill(1000, -500, 2000), slid = still, turned = still;

		slid.place[0] += 1000;          // one cell along x (a cell is a metre)
		turned.turn[0] = 60000;         // a swinging door: its place is the same
		turned.turn[2] = 26000;

		Check(!AvPxMoversFrame_Moved(still.place, still.turn, still.madePlace, still.madeTurn), "one standing and turned as its window was made has not moved");
		Check(AvPxMoversFrame_Moved(slid.place, slid.turn, slid.madePlace, slid.madeTurn), "one a cell along has moved");
		Check(AvPxMoversFrame_Moved(turned.place, turned.turn, turned.madePlace, turned.madeTurn), "one turned where it stands (a swinging door) has moved");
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

		// two that keep moving each frame: each made in turn, never two in one frame
		int turnsOfEach[2] = { 0, 0 }, mostAFrame = 0;

		for (int frame = 0; frame < 10; frame++)
		{
			movers[0].place[0] += 100;
			movers[1].place[0] += 100;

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
