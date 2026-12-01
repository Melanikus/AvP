// avpx_rain_doors_test.cpp: AvPx's RAIN AND THE LEVEL'S DOORS, the pure rules (3dc/avp/avpx_rain_doors.h; Dietrich, 2026-11-30; the owner,
// on Stranded's bunker: "I want it to pass if it's open"). Every number is worked out by hand, and the door is Stranded's own: the module "base", its
// morph of one frame pair (mph_maxframes 65,536), its iris's 60 moving corners of 120.
// Tried: how shut a door is at its ends, half way, past its ends and with frames that can't be real; the slot a door number takes; the shader's
// hiding rule at, above and below the shut door's stop; which corners and which faces move, with frames that can't be compared, and a face naming
// a corner past the shape.
//
// Each check prints "ok" or "FAILED"; the last line says "<n> checks, <m> failed", and the test gives back 1 when any failed.

#include <stdio.h>

#include <string>
#include <vector>

#include "avpx_rain_doors.h"

using namespace AvPxRainDoors;

static int checks = 0, checksFailed = 0;

static void Check(bool ok, std::string const &what)
{
	checks++;
	checksFailed += ok ? 0 : 1;
	printf("  %s  %s\n", ok ? "ok    " : "FAILED", what.c_str());
}

// A shape's corners, 3 numbers each: an iris like the bunker's, `corners` corners in all, the first half still (a ring at radius 3,000, y 2,921)
// and the second half its petals, at radius `petals` (y 3,500)
static std::vector<int32_t> Iris(size_t corners, int petals)
{
	std::vector<int32_t> out;

	for (size_t c = 0; c < corners; c++)
	{
		bool const petal = c >= corners / 2;

		out.push_back(petal ? petals : 3000);
		out.push_back(petal ? 3500 : 2921);
		out.push_back((int32_t)c);
	}

	return out;
}

int main()
{
	printf("How shut a door is (frame 0 open, the last frame shut; the bunker's morph: mph_maxframes 65,536):\n");
	Check(ShutFraction(0, 65536) == 0.0f, "frame 0: open, 0");
	Check(ShutFraction(65535, 65536) == 1.0f, "frame 65,535, the last: shut, 1");
	Check(ShutFraction(32767, 65536) > 0.49f && ShutFraction(32767, 65536) < 0.51f, "half way: 0.5");
	Check(ShutFraction(-5, 65536) == 0.0f && ShutFraction(-0x7fffffffLL, 65536) == 0.0f, "a frame below 0 is held at 0, open");
	Check(ShutFraction(70000, 65536) == 1.0f && ShutFraction(0x7fffffffLL, 65536) == 1.0f, "a frame past the last is held at the last, shut");
	Check(ShutFraction(0, 1) == 1.0f && ShutFraction(0, 0) == 1.0f && ShutFraction(0, -65536) == 1.0f, "frames that can't be real (1, 0, below 0) read as shut, as every door starts");
	Check(ShutFraction(0x7fffffffLL, 0x7fffffffLL) == 1.0f && ShutFraction(1, 0x7fffffffLL) < 0.001f, "the largest numbers: no sum wraps");

	printf("The slot a door number takes (1 to %d, or 0, no door):\n", kMost);
	Check(Slot(1) == 1 && Slot(kMost) == kMost, "doors 1 and 32: slots 1 and 32");
	Check(Slot(0) == 0 && Slot(-1) == 0, "0 and -1: no door");
	Check(Slot(kMost + 1) == 0 && Slot(0x100000000LL) == 0, "33, and a number past 32 bits: no door");

	printf("The shader's hiding rule (y grows downwards; the bunker's shut iris at y -3,335):\n");
	Check(!HiddenBelowDoor(1.0f, -3335, -3335), "shut, at the door's stop: drawn (the rain ends on the door)");
	Check(!HiddenBelowDoor(1.0f, -3400, -3335), "shut, above the door: drawn");
	Check(HiddenBelowDoor(1.0f, -376, -3335), "shut, below the door (at the bunker's floor): not drawn");
	Check(HiddenBelowDoor(0.5f, -3000, -3335), "half shut, below the door: not drawn");
	Check(!HiddenBelowDoor(0.49f, -376, -3335) && !HiddenBelowDoor(0.0f, -376, -3335), "less than half shut, or open: drawn all the way down");

	printf("Which corners move (the bunker's iris: 120 corners, 60 of them petals, 1,637 out open and 15 shut):\n");
	{
		std::vector<int32_t> const open = Iris(120, 1637), shut = Iris(120, 15);
		std::vector<bool> moving;
		size_t count = 0;

		bool const compared = MovingCorners(open.data(), shut.data(), 120, 65536, &moving);

		for (size_t c = 0; c < moving.size(); c++)
		{
			count += moving[c] ? 1 : 0;
		}

		Check(compared && moving.size() == 120, "120 corners compared");
		Check(count == 60 && !moving[0] && !moving[59] && moving[60] && moving[119], "the 60 petals move, the 60 of the ring don't");

		Check(!MovingCorners(open.data(), shut.data(), 0, 65536, &moving) && moving.empty(), "no corners: not compared, no flags");
		Check(!MovingCorners(open.data(), shut.data(), 120, 100, &moving) && moving.empty(), "more corners than are compared (120 of at most 100): not compared");
		Check(!MovingCorners(0, shut.data(), 120, 65536, &moving) && !MovingCorners(open.data(), 0, 120, 65536, &moving), "a frame missing: not compared");
		Check(!MovingCorners(open.data(), shut.data(), 120, 65536, 0), "no list for the flags: not compared");

		printf("Which faces move (a face of the ring, one of a petal, one across both):\n");
		MovingCorners(open.data(), shut.data(), 120, 65536, &moving);

		int const ring[4] = { 0, 1, 2, 3 }, petal[3] = { 60, 61, 62 }, both[4] = { 58, 59, 60, 61 }, past[3] = { 1, 2, 120 }, negative[3] = { 1, -2, 3 };

		Check(!PolygonMoves(ring, 4, moving), "a face of the ring: still, a face like any other");
		Check(PolygonMoves(petal, 3, moving), "a face of a petal: the door");
		Check(PolygonMoves(both, 4, moving), "a face with one corner on a petal: the door");
		Check(!PolygonMoves(past, 3, moving), "a face naming corner 120 of 0..119: not a door face, it can't be checked");
		Check(!PolygonMoves(negative, 3, moving), "a face naming corner -2: not a door face");
		Check(!PolygonMoves(petal, 0, moving) && !PolygonMoves(0, 3, moving), "a face with no corners, or none given: not a door face");
	}

	printf("%d checks, %d failed\n", checks, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
