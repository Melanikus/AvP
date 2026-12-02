// The test of a flagged track object's rules, 3dc/avp/track_carry.h. Written 2026-12-02 by Melanikus (Dietrich) for the AvP port.
//
// WHAT IT TESTS
//
// The rules the dynamics hold each object to when a flagged track object moves (dynamics.cpp, MoveCarryingTrack), apart from the first, the
// jump, which is avpx_ride.h's: what happens to each object (pushed, crushed, carried, stays, untouched); how far a push
// goes; and how hard a crush is, the platform lift's own squash. The sweep itself needs the game's level and its dynamics, so it is proved in
// the game, on a level of its own.
//
// HOW IT RUNS
//
// tests/build.ps1 compiles this on its own. The program gives back a non-zero result if anything failed.

#include <stdint.h>
#include <stdio.h>

#include <string>

#include "track_carry.h"

static int checks = 0;
static int checksFailed = 0;

static void Check(bool passed, std::string const &what)
{
	checks++;
	printf("  %s  %s\n", passed ? "ok    " : "FAILED", what.c_str());

	if (!passed)
	{
		checksFailed++;
	}
}

static void TestDecide()
{
	printf("2. What happens to each object:\n");

	Check(TrackCarry_Decide(true, false, true, false) == TrackCarryOutcome::Pushed, "met by the sweep, with room: pushed");
	Check(TrackCarry_Decide(true, false, false, false) == TrackCarryOutcome::Crushed, "met, against a wall: crushed");
	Check(TrackCarry_Decide(true, true, true, false) == TrackCarryOutcome::Pushed, "met while standing on it (a lift going up): pushed, the push being the move");
	Check(TrackCarry_Decide(true, true, false, false) == TrackCarryOutcome::Crushed, "met while standing on it, against a ceiling: crushed");
	Check(TrackCarry_Decide(false, true, true, false) == TrackCarryOutcome::Carried, "standing on it, not met (it slides or sinks under): carried");
	Check(TrackCarry_Decide(false, true, false, false) == TrackCarryOutcome::Stayed, "standing on it, a wall in the way of the track sliding on: it stays, unhurt");
	Check(TrackCarry_Decide(false, true, false, true) == TrackCarryOutcome::Crushed,
		"standing on it, and its floor rising into it with no room above (a ceiling): crushed, as a lift squashes (Drake's review of 2c3ea017)");
	Check(TrackCarry_Decide(false, true, true, true) == TrackCarryOutcome::Carried, "standing on it with room for the whole move: carried, whatever the floor does");
	Check(TrackCarry_Decide(false, false, true, false) == TrackCarryOutcome::Untouched && TrackCarry_Decide(false, false, false, true) == TrackCarryOutcome::Untouched,
		"neither met nor standing on it: untouched, room or not");
}

static void TestPush()
{
	printf("3. How far a push goes:\n");

	int32_t const east[3] = { 65536, 0, 0 };
	int32_t push[3] = { 7, 7, 7 };

	TrackCarry_Push(east, 300, 100, 10, push);
	Check(push[0] == 210 && push[1] == 0 && push[2] == 0, "met 100 mm into a 300 mm move: pushed the 200 left, plus the 10 mm granularity, along the move");

	int32_t const up[3] = { 0, -65536, 0 };
	TrackCarry_Push(up, 64, 0, 10, push);
	Check(push[0] == 0 && push[1] == -74 && push[2] == 0, "a lift going up 64 mm, met at once: pushed up all 64 and the granularity, the platform lift's own sum");

	int32_t const diagonal[3] = { 46341, 0, 46341 };
	TrackCarry_Push(diagonal, 1000, 0, 0, push);
	Check(push[0] == 707 && push[1] == 0 && push[2] == 707, "along a diagonal, the push splits as the direction does: 707 and 707 for 1 m");

	TrackCarry_Push(east, 100, 200, 10, push);
	Check(push[0] == 0 && push[1] == 0 && push[2] == 0, "a hit beyond what was left of the move: no push");
	TrackCarry_Push(east, 100, -1, 10, push);
	Check(push[0] == 0 && push[1] == 0 && push[2] == 0, "and none for a distance that isn't one (below 0)");
}

static void TestCrush()
{
	printf("4. How hard a crush is:\n");

	Check(TrackCarry_CrushScale(65536 / 30) == 100 * (65536 / 30), "at 30 frames a second: 100 times the frame's time, the platform lift's squash");
	Check(TrackCarry_CrushScale(16384) == 100 * 16384, "at the game's longest frame (a quarter of a second, io.cpp)");
	Check(TrackCarry_CrushScale(0) == 0 && TrackCarry_CrushScale(-5) == 0, "no time, or a time that isn't one: no damage");
	Check(TrackCarry_CrushScale(INT32_MAX) == 100 * 65536, "never more than a whole second's, so a frame's time can't overflow it");
}

static void TestAboardInTheAir()
{
	printf("5. Who in the air is aboard:\n");

	int64_t const second = 65536, old = 10 * 65536;

	Check(TrackCarry_AboardInTheAir(true, true, second / 2, old), "jumped half a second ago from the track: aboard, it keeps the vehicle's motion");
	Check(TrackCarry_AboardInTheAir(true, true, kTrackCarryAboardTime, old), "jumped exactly as long ago as a jump may last: still aboard");
	Check(!TrackCarry_AboardInTheAir(true, true, kTrackCarryAboardTime + 1, old), "longer ago than that: its own motion");
	Check(!TrackCarry_AboardInTheAir(true, true, -1, old),
		"never stood on it, an old track (an alien leaping over a moving platform): its own motion, not dragged (Drake's review)");
	Check(TrackCarry_AboardInTheAir(true, true, -1, second / 2), "never stood on it, in the track's first second (placed aboard at load, dropping in): aboard");
	Check(!TrackCarry_AboardInTheAir(true, true, -1, kTrackCarryStartTime), "never stood on it, the track a second old: its own motion");
	Check(!TrackCarry_AboardInTheAir(false, true, 0, 0) && !TrackCarry_AboardInTheAir(true, false, 0, 0),
		"on the ground, or no floor of the track below it: never aboard in the air");
}

int main()
{
	TestDecide();
	TestPush();
	TestCrush();
	TestAboardInTheAir();

	printf("%d checks, %d failed\n", checks, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
