// The test for avpx/game/weather-water/water_movers.h and the movers' marks in water_under_cover.h's floors' table: A MOVING THING ACROSS A DOORWAY HOLDS THE
// WATER. What must hold: how open a mover is, from its place between its track's two ends (0 at its shut end, 1 at the other, a half halfway, held to 0..1),
// or from its controller's share where it turns; every hostile track reads shut; the three lines with movers give the rule's own answer and width where no
// mover stands, and the movers' share where one does; and the floors' table MAKES a pair a mover closes and marks both its ends with the mover's slot, first
// for a double door on open ground (two first faces side by side, the door across the doorway between them), while a wall on the same side still stops the pair.
// Written 2026-12-29 for the AvP port. tests/build.ps1 compiles this, and the program gives back a non-zero result if any check failed. It runs none of the game.

#include <math.h>
#include <stdio.h>

#include <limits>
#include <string>
#include <vector>

#include "water_movers.h"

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

static bool Near(double a, double b)
{
	return fabs(a - b) < 1e-5;
}

// a mover sliding from `start` to `end`, shut at `shutEnd`, now at `now`
static AvPxMoverTrack Slide(double const now[3], double const start[3], double const end[3], int shutEnd)
{
	AvPxMoverTrack t;

	for (int k = 0; k < 3; k++)
	{
		t.now[k] = now[k];
		t.start[k] = start[k];
		t.end[k] = end[k];
	}

	t.shutEnd = shutEnd;
	return t;
}

// a map of `cells` cells in a row, each with one floor (a first face under the sky) at height y on sheet 0, and, where under >= 0, a floor under cover at
// that height on sheet 1
static AvPxUnderCoverFloors Row(int cells, float y, float under)
{
	AvPxUnderCoverFloors floors;

	floors.sheets = under >= 0.0f ? 2 : 1;
	floors.has.assign((size_t)floors.sheets, std::vector<uint8_t>((size_t)cells, 1));
	floors.ground.assign((size_t)floors.sheets, std::vector<float>((size_t)cells, y));
	floors.part.assign((size_t)floors.sheets, std::vector<int32_t>((size_t)cells, 0));
	floors.sky.assign((size_t)cells, 0);

	if (floors.sheets == 2)
	{
		floors.ground[1].assign((size_t)cells, under);
		floors.part[1].assign((size_t)cells, 1);
	}

	return floors;
}

// the partner of place (sheet, cell) toward `side`, and the mover marked there
static int32_t NextOf(AvPxUnderCoverLinks const &links, int cells, int sheet, int cell, int side)
{
	size_t const at = ((size_t)sheet * (size_t)cells + (size_t)cell) * 4u + (size_t)side;
	return at < links.next.size() ? links.next[at] : -99;
}

static int32_t MoverOf(AvPxUnderCoverLinks const &links, int cells, int sheet, int cell, int side)
{
	size_t const at = ((size_t)sheet * (size_t)cells + (size_t)cell) * 4u + (size_t)side;
	return at < links.mover.size() ? links.mover[at] : -99;
}

int main()
{
	double const none = std::numeric_limits<double>::quiet_NaN(), endless = std::numeric_limits<double>::infinity();
	double const origin[3] = { 0.0, 0.0, 0.0 }, along[3] = { 2000.0, 0.0, 0.0 };

	printf("HOW OPEN A MOVER IS, from its place between its track's two ends:\n");
	{
		double const half[3] = { 1000.0, 0.0, 0.0 }, past[3] = { 3000.0, 0.0, 0.0 }, before[3] = { -500.0, 0.0, 0.0 }, aside[3] = { 1000.0, 0.0, 700.0 };
		double const quarter[3] = { 500.0, 0.0, 0.0 };

		Check(AvPxMovers_HowOpen(Slide(origin, origin, along, kAvPxMoverShutAtStart)) == 0.0f, "a sliding door at its shut end (its track's first point): shut, 0");
		Check(AvPxMovers_HowOpen(Slide(along, origin, along, kAvPxMoverShutAtStart)) == 1.0f, "at its other end: open, 1");
		Check(Near(AvPxMovers_HowOpen(Slide(half, origin, along, kAvPxMoverShutAtStart)), 0.5), "halfway along: a half");
		Check(AvPxMovers_HowOpen(Slide(past, origin, along, kAvPxMoverShutAtStart)) == 1.0f && AvPxMovers_HowOpen(Slide(before, origin, along, kAvPxMoverShutAtStart)) == 0.0f,
			"past its ends: held to 1 and to 0");
		Check(Near(AvPxMovers_HowOpen(Slide(aside, origin, along, kAvPxMoverShutAtStart)), 0.5), "off the line between its ends: taken where it lies across from it");
		Check(AvPxMovers_HowOpen(Slide(along, origin, along, kAvPxMoverShutAtEnd)) == 0.0f && AvPxMovers_HowOpen(Slide(origin, origin, along, kAvPxMoverShutAtEnd)) == 1.0f
			&& Near(AvPxMovers_HowOpen(Slide(quarter, origin, along, kAvPxMoverShutAtEnd)), 0.75),
			"shut at its track's LAST point: 0 there, 1 at its first, three quarters a quarter of the way along");

		AvPxMoverTrack turns = Slide(origin, origin, origin, kAvPxMoverShutAtStart);

		turns.controllerShare = 0.25;
		AvPxMoverTrack turnsBack = turns;
		turnsBack.shutEnd = kAvPxMoverShutAtEnd;
		Check(Near(AvPxMovers_HowOpen(turns), 0.25) && Near(AvPxMovers_HowOpen(turnsBack), 0.75),
			"a mover whose two ends are one place (it turns): its controller's share, from its shut end (a quarter; three quarters shut at the end)");
	}

	printf("A HOSTILE MOVER READS SHUT:\n");
	{
		double const noPlace[3] = { none, 0.0, 0.0 }, endlessPlace[3] = { 0.0, endless, 0.0 }, farPlace[3] = { 3.0e9, 0.0, 0.0 }, half[3] = { 1000.0, 0.0, 0.0 };
		char const *why = nullptr;

		Check(AvPxMovers_HowOpen(Slide(noPlace, origin, along, kAvPxMoverShutAtStart), &why) == 0.0f && why != nullptr, "its place now no number: shut, and why is said");
		why = nullptr;
		Check(AvPxMovers_HowOpen(Slide(half, endlessPlace, along, kAvPxMoverShutAtStart), &why) == 0.0f && why != nullptr, "an end that is endless: shut");
		Check(AvPxMovers_HowOpen(Slide(half, origin, farPlace, kAvPxMoverShutAtStart)) == 0.0f, "an end past the world's range: shut");

		AvPxMoverTrack badEnd = Slide(half, origin, along, 7);
		Check(AvPxMovers_HowOpen(badEnd) == 0.0f, "no end it is shut at: shut");

		AvPxMoverTrack turns = Slide(origin, origin, origin, kAvPxMoverShutAtStart);
		bool allShut = true;

		for (double share : { -1.0, 1.5, none, endless })
		{
			turns.controllerShare = share;
			allShut = allShut && AvPxMovers_HowOpen(turns) == 0.0f;
		}

		Check(allShut, "a turning mover whose controller's share is -1 (its track told nothing), past 1, no number or endless: shut");
	}

	printf("THE TRACK CONTROLLER'S SHARE OF THE WAY:\n");
	{
		double const times[2] = { 1000.0, 3000.0 };

		Check(Near(AvPxMovers_TrackShare(times, 2, 0, 0.0), 0.0) && Near(AvPxMovers_TrackShare(times, 2, 0, 500.0), 0.125) && Near(AvPxMovers_TrackShare(times, 2, 1, 1000.0), 0.5)
			&& Near(AvPxMovers_TrackShare(times, 2, 1, 3000.0), 1.0),
			"two sections of 1000 and 3000: 0 at the start, an eighth 500 in, a half 1000 into the second, 1 at its end");

		double const zero[2] = { 1000.0, 0.0 }, below[2] = { -1.0, 3000.0 }, noTime[2] = { none, 3000.0 }, tooLong[2] = { 1000.0, 3.0e9 };
		bool allTold = true;

		allTold = allTold && AvPxMovers_TrackShare(nullptr, 2, 0, 0.0) == -1.0 && AvPxMovers_TrackShare(times, 0, 0, 0.0) == -1.0;
		allTold = allTold && AvPxMovers_TrackShare(zero, 2, 0, 0.0) == -1.0 && AvPxMovers_TrackShare(below, 2, 1, 0.0) == -1.0 && AvPxMovers_TrackShare(noTime, 2, 1, 0.0) == -1.0
			&& AvPxMovers_TrackShare(tooLong, 2, 0, 0.0) == -1.0;
		allTold = allTold && AvPxMovers_TrackShare(times, 2, 2, 0.0) == -1.0 && AvPxMovers_TrackShare(times, 2, -1, 0.0) == -1.0;
		allTold = allTold && AvPxMovers_TrackShare(times, 2, 1, -1.0) == -1.0 && AvPxMovers_TrackShare(times, 2, 1, 3500.0) == -1.0 && AvPxMovers_TrackShare(times, 2, 1, none) == -1.0;
		Check(allTold, "no list, no section, a section's time of 0, under 0, no number or past the longest, a section outside the track, a time into it under 0, past it or "
			"no number: -1, which reads shut");
	}

	printf("THE THREE LINES WITH MOVERS:\n");
	{
		int const answers[6] = { kAvPxUnderCoverClear, kAvPxUnderCoverKerb, kAvPxUnderCoverWall, kAvPxUnderCoverDoor, kAvPxUnderCoverNotAsked, 9 };
		bool same = true;

		for (int a : answers)
		{
			for (int b : answers)
			{
				for (int c : answers)
				{
					float width = 0.0f;
					int const rule = AvPxUnderCover_OfThreeLines(a, b, c, &width);
					AvPxMoverSide const side = AvPxMovers_OfThreeLines(a, b, c);

					same = same && side.stands == rule && side.width == width && side.moverShare == 0.0f && side.mover == -1;
				}
			}
		}

		Check(same, "with no mover on any line (every one of the 216 ways of the five answers and one unknown): the rule's own answer and width, no share, no mover");

		AvPxMoverSide side = AvPxMovers_OfThreeLines(AvPxMovers_Answer(3), AvPxMovers_Answer(3), AvPxMovers_Answer(3));
		Check(side.stands == AvPxMovers_Answer(3) && side.width == 1.0f && side.moverShare == 1.0f && side.mover == 3,
			"a mover across all three lines: told the mover, the whole side with it away, the whole side its to close");

		side = AvPxMovers_OfThreeLines(kAvPxUnderCoverWall, AvPxMovers_Answer(1), kAvPxUnderCoverClear);
		Check(side.stands == AvPxMovers_Answer(1) && Near(side.width, 2.0 / 3.0) && Near(side.moverShare, 1.0 / 3.0) && side.mover == 1,
			"a wall on the middles' line, a mover on one beside and the other clear: two thirds with the mover away, a third its to close, told the mover");

		side = AvPxMovers_OfThreeLines(kAvPxUnderCoverWall, kAvPxUnderCoverWall, AvPxMovers_Answer(2));
		Check(side.stands == AvPxMovers_Answer(2) && Near(side.width, 1.0 / 3.0) && Near(side.moverShare, 1.0 / 3.0) && side.mover == 2,
			"walls on two lines and a mover on the third: a third, all of it the mover's");

		side = AvPxMovers_OfThreeLines(AvPxMovers_Answer(5), kAvPxUnderCoverNotAsked, kAvPxUnderCoverNotAsked);
		Check(side.stands == AvPxMovers_Answer(5) && side.width == 1.0f && side.moverShare == 1.0f && side.mover == 5,
			"a mover on the middles' line and the lines beside not asked: the middles' line decides, the whole side the mover's");

		side = AvPxMovers_OfThreeLines(kAvPxUnderCoverNotAsked, AvPxMovers_Answer(1), AvPxMovers_Answer(1));
		Check(side.stands == kAvPxUnderCoverNotAsked && side.mover == -1 && side.moverShare == 0.0f, "the middles' line not asked: the pair keeps its older answer, no mover");

		side = AvPxMovers_OfThreeLines(AvPxMovers_Answer(2), AvPxMovers_Answer(6), kAvPxUnderCoverClear);
		Check(side.mover == 2, "two movers on one side: the middles' line's is the one marked");

		side = AvPxMovers_OfThreeLines(AvPxMovers_Answer(kAvPxMoversMost), kAvPxMoverFirst + kAvPxMoversMost, AvPxMovers_Answer(-1));
		Check(side.stands == kAvPxUnderCoverWall && side.width == 0.0f && side.mover == -1,
			"a slot past the most, an answer past the movers' range and a slot under 0: none is a mover, each reads as a wall");
	}

	printf("THE FLOORS' TABLE MAKES A PAIR A MOVER CLOSES, AND MARKS IT (a door on open ground first):\n");
	{
		AvPxUnderCoverLinks links;
		auto mover7 = [](int, size_t, int, size_t) { return AvPxMovers_Answer(7); };
		auto wall = [](int, size_t, int, size_t) { return (int)kAvPxUnderCoverWall; };

		// TWO FIRST FACES SIDE BY SIDE, a double door across the doorway between them (the bunker's main door, on open ground in front of the cover's line)
		bool const made = AvPxUnderCover_LinkFloors(2, 1, Row(2, 0.0f, -1.0f), 1000.0, mover7, &links, nullptr);
		Check(made && NextOf(links, 2, 0, 0, 0) == 1 && NextOf(links, 2, 0, 1, 1) == 0 && links.openPairs == 1,
			"two first faces with a mover across the side between them: the pair is MADE, each naming the other");
		Check(links.mover.size() == links.next.size() && MoverOf(links, 2, 0, 0, 0) == 7 && MoverOf(links, 2, 0, 1, 1) == 7 && links.openMoverPairs == 1,
			"and both its ends are marked with the mover's slot, 7, and counted");
		Check(MoverOf(links, 2, 0, 0, 1) == kAvPxUnderCoverNone && MoverOf(links, 2, 0, 1, 0) == kAvPxUnderCoverNone, "the sides with no pair carry no mark");

		// A WALL ON THE SAME SIDE wins: nothing is made and nothing is marked
		Check(AvPxUnderCover_LinkFloors(2, 1, Row(2, 0.0f, -1.0f), 1000.0, wall, &links, nullptr) && NextOf(links, 2, 0, 0, 0) == kAvPxUnderCoverNone
			&& MoverOf(links, 2, 0, 0, 0) == kAvPxUnderCoverNone && links.openStoppedByWall == 1 && links.openMoverPairs == 0,
			"a wall between the two first faces: no pair, no mark");

		// UNDER COVER: two floors under a roof, a mover between them; the first faces over them are clear
		auto underOnly = [](int sheetA, size_t, int sheetB, size_t) { return (sheetA == 1 && sheetB == 1) ? AvPxMovers_Answer(4) : (int)kAvPxUnderCoverClear; };
		Check(AvPxUnderCover_LinkFloors(2, 1, Row(2, 0.0f, 3000.0f), 1000.0, underOnly, &links, nullptr) && NextOf(links, 2, 1, 0, 0) == 1 * 2 + 1
			&& MoverOf(links, 2, 1, 0, 0) == 4 && MoverOf(links, 2, 1, 1, 1) == 4 && MoverOf(links, 2, 0, 0, 0) == kAvPxUnderCoverNone && links.moverPairs == 1,
			"two floors under a roof with a mover between them: made and marked 4; the first faces' pair over them is made and not marked");

		// NO MOVER ANYWHERE: the marks are all none, as long as the table
		auto clear = [](int, size_t, int, size_t) { return (int)kAvPxUnderCoverClear; };
		bool allNone = AvPxUnderCover_LinkFloors(3, 2, Row(6, 0.0f, 3000.0f), 1000.0, clear, &links, nullptr) && links.mover.size() == links.next.size();

		for (int32_t m : links.mover)
		{
			allNone = allNone && m == kAvPxUnderCoverNone;
		}

		Check(allNone && links.openMoverPairs == 0 && links.moverPairs == 0, "no mover on the level: every mark is none, and the list is as long as the table");
	}

	printf("%d checks, %d failed\n", checksRun, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
