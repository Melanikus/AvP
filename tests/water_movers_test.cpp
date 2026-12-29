// The test for avpx/game/weather-water/water_movers.h: A MOVING THING ACROSS A DOORWAY HOLDS THE WATER, the sums the movers' photograph is drawn by. What must
// hold: an upright face's foot is the line it stands on, with its bottom and top; a door across a corridor closes all four lines of the side between the two
// places it parts, and the side is shut; moved half open, half; a door hanging over the water closes nothing, and over deep water or as a low weir only the
// share of the pair's height span it covers; a face along the way, past the partner's middle, or through the middle toward the other side closes nothing;
// two faces on the same lines (a thick door) count once; a door between two heights is closed from both ends alike; a face that is no wall, or no number,
// has no foot; what cannot be read reads shut; and an upward face's top is its plane's height and slope where it lies. Written 2026-12-29 for the AvP
// port. tests/build.ps1 compiles this, and the program gives back a non-zero result if any check failed. It runs none of the game.

#include <math.h>
#include <stdio.h>

#include <limits>
#include <string>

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
	return fabs(a - b) < 1e-6;
}

// an upright face standing on the line (x0, z0) to (x1, z1), from y bottom up to y top (y down: top is the smaller)
static bool Wall(double x0, double z0, double x1, double z1, double bottom, double top, AvPxMoverFoot *foot)
{
	double const x[4] = { x0, x1, x1, x0 }, y[4] = { bottom, bottom, top, top }, z[4] = { z0, z1, z1, z0 };
	return AvPxMovers_FootOf(x, y, z, 4, foot);
}

int main()
{
	double const none = std::numeric_limits<double>::quiet_NaN();
	// the side between the place whose middle is (500, 500) and its partner toward +x, whose middle is (1500, 500); cells of 1000; its floor at y 0, its water's
	// top at y -300 (300 mm deep)
	double const ax = 500.0, az = 500.0, bx = 1500.0, bz = 500.0, cell = 1000.0, floorY = 0.0, waterTop = -300.0;

	printf("A FACE'S FOOT:\n");
	{
		AvPxMoverFoot foot;

		Check(Wall(1000.0, 0.0, 1000.0, 1000.0, 0.0, -2000.0, &foot) && Near(foot.x0, 1000.0) && Near(foot.x1, 1000.0) && Near(fabs(foot.z1 - foot.z0), 1000.0)
			&& Near(foot.top, -2000.0) && Near(foot.bottom, 0.0), "an upright face 1 m wide and 2 m tall: its foot is the line it stands on, its top -2000, its bottom 0");

		double const x[4] = { 0.0, 1000.0, 1000.0, 0.0 }, y[4] = { -500.0, -500.0, -500.0, -500.0 }, z[4] = { 0.0, 0.0, 1000.0, 1000.0 };
		Check(!AvPxMovers_FootOf(x, y, z, 4, &foot), "a flat face (a lift's floor, a crate's top) is no wall: no foot");

		double const bad[4] = { 1000.0, none, 1000.0, 1000.0 }, far[4] = { 1000.0, 3.0e9, 1000.0, 1000.0 }, y2[4] = { 0.0, 0.0, -2000.0, -2000.0 }, z2[4] = { 0.0, 1000.0, 1000.0, 0.0 };
		Check(!AvPxMovers_FootOf(bad, y2, z2, 4, &foot) && !AvPxMovers_FootOf(far, y2, z2, 4, &foot) && !AvPxMovers_FootOf(x, y2, z2, 2, &foot)
			&& !AvPxMovers_FootOf(x, y2, z2, 9, &foot) && !AvPxMovers_FootOf(nullptr, y2, z2, 4, &foot),
			"a corner that is no number or past the world's range, two corners, nine corners, no corners: no foot, not sent");
	}

	printf("THE SHARE OF EACH LINE A FOOT CLOSES:\n");
	{
		AvPxMoverFoot door, half, hanging, low, along, past, back, front, middle;
		double s[kAvPxMoverLines], s2[kAvPxMoverLines];
		auto shareOf = [&](AvPxMoverFoot const &f, double fromX, double fromZ, double toX, double toZ, double floor, double top)
		{
			AvPxMovers_LineShares(f, fromX, fromZ, toX, toZ, cell, floor, top, s);
			return AvPxMovers_Share(s);
		};

		Wall(1000.0, 0.0, 1000.0, 1000.0, 0.0, -2000.0, &door);
		Check(Near(shareOf(door, ax, az, bx, bz, floorY, waterTop), 1.0), "a door across the corridor, from the floor to over the water: every line wholly closed, the side shut");

		Wall(1000.0, 0.0, 1000.0, 500.0, 0.0, -2000.0, &half);
		Check(Near(shareOf(half, ax, az, bx, bz, floorY, waterTop), 0.5), "the door moved half open: half the side");

		Wall(1000.0, 0.0, 1000.0, 1000.0, -1000.0, -2000.0, &hanging);
		Check(Near(shareOf(hanging, ax, az, bx, bz, floorY, waterTop), 0.0), "a door hanging a metre over the floor, 600 mm over the water's top and its margin: closes nothing");
		Check(Near(shareOf(hanging, ax, az, bx, bz, floorY, -950.0), 50.0 / 1050.0),
			"the same door over water 950 mm deep: it covers 50 mm of the 1050 from the floor to 100 mm over the water's top, so it closes that share of each line");

		Wall(1000.0, 0.0, 1000.0, 1000.0, 0.0, -150.0, &low);
		Check(Near(shareOf(low, ax, az, bx, bz, floorY, waterTop), 150.0 / 400.0), "a low door 150 mm tall in water 300 mm deep: the water runs over it, it closes 150 of the 400 mm");

		Wall(600.0, 500.0, 1400.0, 500.0, 0.0, -2000.0, &along);
		Check(Near(shareOf(along, ax, az, bx, bz, floorY, waterTop), 0.0), "a face along the way, between the lines: closes nothing");

		Wall(1600.0, 0.0, 1600.0, 1000.0, 0.0, -2000.0, &past);
		Check(Near(shareOf(past, ax, az, bx, bz, floorY, waterTop), 0.0), "a door past the partner's middle: closes none of this side's lines");

		Wall(500.0, 0.0, 500.0, 1000.0, 0.0, -2000.0, &middle);
		Check(Near(shareOf(middle, ax, az, bx, bz, floorY, waterTop), 1.0) && Near(shareOf(middle, -500.0, 500.0, ax, az, floorY, waterTop), 0.0),
			"a face lying through the place's middle: it closes the side toward +x (the line starts there) and not the side toward -x (the line ends there)");

		Wall(990.0, 0.0, 990.0, 500.0, 0.0, -2000.0, &back);
		Wall(1010.0, 0.0, 1010.0, 500.0, 0.0, -2000.0, &front);
		AvPxMovers_LineShares(back, ax, az, bx, bz, cell, floorY, waterTop, s);
		AvPxMovers_LineShares(front, ax, az, bx, bz, cell, floorY, waterTop, s2);

		for (int i = 0; i < kAvPxMoverLines; i++)
		{
			s[i] = s[i] > s2[i] ? s[i] : s2[i];   // (the card's MAX)
		}

		Check(Near(AvPxMovers_Share(s), 0.5), "a thick door's two faces, half open: half the side, counted once (the larger of the two on each line)");

		AvPxMoverFoot across;
		Wall(0.0, 1000.0, 1000.0, 1000.0, 0.0, -2000.0, &across);
		Check(Near(shareOf(across, 500.0, 500.0, 500.0, 1500.0, floorY, waterTop), 1.0), "a door across the way toward +z, between (500, 500) and (500, 1500): wholly closed");

		double pairFloor = 0.0, pairTop = 0.0;
		AvPxMovers_PairSpan(0.0, -300.0, 500.0, 200.0, &pairFloor, &pairTop);
		Check(Near(pairFloor, 500.0) && Near(pairTop, -300.0), "the pair's span: down to the lower of the two floors (y 500), up to the higher of the two waters' tops (y -300)");

		AvPxMoverFoot step;
		Wall(1000.0, 0.0, 1000.0, 1000.0, 500.0, -1200.0, &step);
		Check(Near(shareOf(step, ax, az, bx, bz, pairFloor, pairTop), 1.0) && Near(shareOf(step, bx, bz, ax, az, pairFloor, pairTop), 1.0),
			"a door between a room and a step down half a metre, over the pair's span: closed from both ends alike");

		Check(Near(shareOf(door, ax, az, bx, bz, none, waterTop), 1.0) && Near(shareOf(door, none, az, bx, bz, floorY, waterTop), 1.0)
			&& Near(shareOf(door, ax, az, ax, az, floorY, waterTop), 1.0),
			"a floor that is no number, a middle that is no number, a place that is its own partner: every line wholly closed, read shut");

		double badShares[kAvPxMoverLines] = { 0.0, none, -1.0, 2.0 };
		Check(Near(AvPxMovers_Share(badShares), (0.0 + 1.0 + 1.0 + 1.0) / 4.0), "a line's share that is no number or under 0 reads shut, one over 1 reads 1");
	}

	printf("A FACE'S TOP:\n");
	{
		double height = 0.0, slopeX = 0.0, slopeZ = 0.0;
		double const x[4] = { 0.0, 1000.0, 1000.0, 0.0 }, flat[4] = { -500.0, -500.0, -500.0, -500.0 }, z[4] = { 0.0, 0.0, 1000.0, 1000.0 };

		Check(AvPxMovers_TopAt(x, flat, z, 4, 500.0, 500.0, &height, &slopeX, &slopeZ) && Near(height, -500.0) && Near(slopeX, 0.0) && Near(slopeZ, 0.0),
			"a lift's platform 500 mm up: its top there is -500, level");
		Check(!AvPxMovers_TopAt(x, flat, z, 4, 1500.0, 500.0, &height, &slopeX, &slopeZ), "a point not over it: no top");

		double const ramp[4] = { 0.0, -1000.0, -1000.0, 0.0 };
		Check(AvPxMovers_TopAt(x, ramp, z, 4, 500.0, 500.0, &height, &slopeX, &slopeZ) && Near(height, -500.0) && Near(slopeX, -1.0) && Near(slopeZ, 0.0),
			"a ramp rising a metre along x: half way up at its middle, its slope -1 along x (y down) and 0 along z");

		double const wx[4] = { 1000.0, 1000.0, 1000.0, 1000.0 }, wy[4] = { 0.0, 0.0, -2000.0, -2000.0 }, wz[4] = { 0.0, 1000.0, 1000.0, 0.0 };
		Check(!AvPxMovers_TopAt(wx, wy, wz, 4, 1000.0, 500.0, &height, &slopeX, &slopeZ), "an upright face is no top (it is the slice's)");

		double const bad[4] = { 0.0, none, 1000.0, 0.0 };
		Check(!AvPxMovers_TopAt(bad, flat, z, 4, 500.0, 500.0, &height, &slopeX, &slopeZ) && !AvPxMovers_TopAt(x, flat, z, 4, none, 500.0, &height, &slopeX, &slopeZ),
			"a corner or a point that is no number: no top");
	}

	printf("THE GROUND NOW: a mover's top is ground:\n");
	{
		float const noNumber = std::numeric_limits<float>::quiet_NaN();
		// a place: it has a ground, its share of the rain, the most it holds (its room), its ground's y (y down); the card's Cells numbers
		float const floorUnderARoof[4] = { 1.0f, 0.0f, 2847.0f, -376.0f }, yard[4] = { 1.0f, 1.0f, 10000.0f, 250.0f }, threeMetreRoom[4] = { 1.0f, 0.0f, 3000.0f, 0.0f };
		float now[4];
		auto Is = [&now](float a, float b, float c, float d) { return now[0] == a && now[1] == b && now[2] == c && now[3] == d; };

		AvPxMovers_GroundNow(floorUnderARoof, -1576.0f, 0.0f, now);
		Check(Is(1.0f, 0.0f, 1647.0f, -1576.0f), "a door's sloped panel 1.2 m over a dry floor under a roof: the floor's ground is the panel's, and its room 1.2 m less");
		AvPxMovers_GroundNow(yard, -950.0f, 0.0f, now);
		Check(Is(1.0f, 1.0f, 8800.0f, -950.0f), "the same panel 1.2 m over a yard under the sky: the yard's ground rises 1.2 m");
		AvPxMovers_GroundNow(yard, 250.0f, 0.0f, now);
		bool const atTheFloor = Is(1.0f, 1.0f, 10000.0f, 250.0f);
		AvPxMovers_GroundNow(yard, 900.0f, 0.0f, now);
		Check(atTheFloor && Is(1.0f, 1.0f, 10000.0f, 250.0f), "a top at the floor, or under it: the place keeps its own ground");
		AvPxMovers_GroundNow(yard, 250.0f - 3500.0f, 0.0f, now);
		Check(Is(1.0f, 1.0f, 6500.0f, -3250.0f), "a door 3.5 m tall standing on its sill over a yard: the ground rises 3.5 m, the doorway is dammed (no reach: what is ground is the movers' list's to say)");
		AvPxMovers_GroundNow(floorUnderARoof, -3224.0f, 0.0f, now);
		bool const pastByOne = Is(1.0f, 0.0f, 0.0f, -3223.0f);
		AvPxMovers_GroundNow(floorUnderARoof, -3300.0f, 0.0f, now);
		Check(pastByOne && Is(1.0f, 0.0f, 0.0f, -3223.0f), "a door whose top lies 1 mm, or 77 mm, past its room's cover: the ground raised to the cover, the room nothing: the doorway is shut");
		AvPxMovers_GroundNow(threeMetreRoom, -2000.0f, 1500.0f, now);
		bool const keeps = Is(1.0f, 0.0f, 1500.0f, -2000.0f);
		AvPxMovers_GroundNow(threeMetreRoom, -3500.0f, 400.0f, now);
		Check(keeps && Is(1.0f, 0.0f, 400.0f, -3000.0f), "a top rising 2 m under 1.5 m of water in a 3 m room: the room is kept at the 1.5 m the place holds, so the card cuts none of it; a door as tall as the room over 400 mm keeps those 400 mm");
		AvPxMovers_GroundNow(threeMetreRoom, -2000.0f, noNumber, now);
		bool const noWater = Is(1.0f, 0.0f, 1000.0f, -2000.0f);
		AvPxMovers_GroundNow(threeMetreRoom, -2000.0f, 9000.0f, now);
		Check(noWater && Is(1.0f, 0.0f, 3000.0f, -2000.0f), "water that is no number is none; water past the level's room is held to that room as it is read");
		AvPxMovers_GroundNow(yard, 1.0e30f, 0.0f, now);
		bool const none = Is(1.0f, 1.0f, 10000.0f, 250.0f);
		AvPxMovers_GroundNow(yard, noNumber, 0.0f, now);
		Check(none && Is(1.0f, 1.0f, 10000.0f, 250.0f), "no top (the picture's 1.0e30) or a top that is no number: the yard keeps its ground");
		float const emptyRow[4] = { 0.0f, 0.0f, -1.0f, 0.0f }, noGround[4] = { 0.0f, 1.0f, 10000.0f, 250.0f }, badGround[4] = { 1.0f, 1.0f, 10000.0f, noNumber }, badRoom[4] = { 1.0f, 0.0f, noNumber, -376.0f };
		AvPxMovers_GroundNow(emptyRow, -500.0f, 0.0f, now);
		bool const empty = Is(0.0f, 0.0f, -1.0f, 0.0f);
		AvPxMovers_GroundNow(noGround, -500.0f, 0.0f, now);
		bool const ghost = Is(0.0f, 1.0f, 10000.0f, 250.0f);
		AvPxMovers_GroundNow(badGround, -500.0f, 0.0f, now);
		bool const bad = Is(0.0f, 0.0f, -1.0f, 0.0f);
		AvPxMovers_GroundNow(badRoom, -500.0f, 0.0f, now);
		bool const badToo = Is(0.0f, 0.0f, -1.0f, 0.0f);
		float const endless[4] = { 1.0f, 1.0f, std::numeric_limits<float>::infinity(), 250.0f };
		AvPxMovers_GroundNow(endless, -500.0f, 0.0f, now);
		Check(empty && ghost && bad && badToo && Is(0.0f, 0.0f, -1.0f, 0.0f), "an empty row's cell and a place with no ground kept as they are; a ground or a room that is no number, or endless: the cell refused whole, written as no cell");
	}

	printf("%d checks, %d failed\n", checksRun, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
