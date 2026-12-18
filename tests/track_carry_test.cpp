// The test of a flagged track object's rules, avpx/game/level-objects/track_carry.h. Written 2026-12-02 by Melanikus (Dietrich) for the AvP port.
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

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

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
		"standing on it, and its floor rising into it with no room above (a ceiling): crushed, as a lift squashes (Drake's review of b4242c99)");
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

static void TestRise()
{
	printf("2b. A rider's rise with his floor alone:\n");

	auto const within1 = [](int32_t a, int32_t b) { return a - b <= 1 && b - a <= 1; };
	int32_t const up[3] = { 0, -65536, 0 };
	int32_t r[3];

	int32_t const lift[3] = { 0, -1000, 0 };
	Check(TrackCarry_Rise(lift, up, r) && r[0] == 0 && r[1] == -1000 && r[2] == 0, "a step 1 m up off a flat floor: he rises 1 m");
	int32_t const slant[3] = { 300, -400, 0 };
	Check(TrackCarry_Rise(slant, up, r) && r[0] == 0 && r[1] == -400 && r[2] == 0, "a step up and along: only its up part");
	int32_t const down[3] = { 0, 500, 0 }, along[3] = { 500, 0, 0 };
	Check(!TrackCarry_Rise(down, up, r) && !TrackCarry_Rise(along, up, r) && r[0] == 0 && r[1] == 0 && r[2] == 0,
		"a step down, or along the floor: no rise");

	int32_t const twoLong[3] = { 0, -131072, 0 };
	Check(TrackCarry_Rise(lift, twoLong, r) && r[0] == 0 && r[1] == -1000 && r[2] == 0,
		"HOSTILE: a level's normal 2 long: still 1 m, never 4 (Drake's MUST)");
	int32_t const longest[3] = { 131072, -131072, 131072 };   // the loader's most: 3.46 long
	Check(TrackCarry_Rise(lift, longest, r) && within1(r[0], 333) && within1(r[1], -333) && within1(r[2], 333),
		"HOSTILE: a normal 3.46 long, tilted: the move's part along it, 577 mm, never 12 m");
	int32_t const zero[3] = { 0, 0, 0 };
	Check(!TrackCarry_Rise(lift, zero, r) && r[0] == 0 && r[1] == 0 && r[2] == 0, "HOSTILE: a normal that is all zero: no rise, no division");
}

static void TestAboardInTheAir()
{
	printf("5. Who in the air is carried:\n");

	int64_t const second = 65536, old = 10 * 65536;

	Check(TrackCarry_AboardInTheAir(true, true, second / 2), "in the track's first second (placed aboard at load, dropping in): carried");
	Check(!TrackCarry_AboardInTheAir(true, true, kTrackCarryStartTime), "the track a second old: its own motion");
	Check(!TrackCarry_AboardInTheAir(true, true, old),
		"later, in the air above its floor (a jumper, an alien leaping over it): its own motion, never dragged (rule 9 hands a jumper his velocity)");
	Check(!TrackCarry_AboardInTheAir(false, true, 0) && !TrackCarry_AboardInTheAir(true, false, 0), "on the ground, or no floor of the track below: never");
}

// a vector's length, in 64 bits
static double Length(int32_t const v[3])
{
	return sqrt((double)v[0] * v[0] + (double)v[1] * v[1] + (double)v[2] * v[2]);
}

static void TestMomentum()
{
	printf("6. Momentum: the track's velocity at a rider, and what its change kicks him with:\n");

	int32_t v[3], k[3];
	int const sixtieth = 65536 / 60, twentieth = 65536 / 20;

	int32_t const step60[3] = { 0, 0, 67 };   // 4 m/s at 60 frames a second, as whole units a frame
	int32_t const step20[3] = { 0, 0, 200 };  // and at 20
	Check(TrackCarry_Velocity(step60, sixtieth, v) && v[2] > 3950 && v[2] < 4100, "67 units in a sixtieth of a second: about 4 m/s");
	int32_t v20[3];
	Check(TrackCarry_Velocity(step20, twentieth, v20) && abs(v20[2] - v[2]) < 100, "the same speed at 20 frames a second reads the same (the slow PC)");
	Check(!TrackCarry_Velocity(step60, 0, v) && v[0] == 0 && v[1] == 0 && v[2] == 0, "a frame with no time (a pause, a load): no velocity");

	int32_t const edge[3] = { 10472, 0, 0 };  // a hull 100 m across, a whole turn a second: 628 m/s at its edge, as one sixtieth's move
	Check(TrackCarry_Velocity(edge, sixtieth, v) && Length(v) <= kTrackCarryMostSpeed + 1 && v[0] > 0,
		"HOSTILE: a huge hull's edge at 628 m/s reads at most kTrackCarryMostSpeed (50 m/s), the way kept (Tao 3)");

	int32_t const run[3] = { 0, 0, 12000 }, still[3] = { 0, 0, 0 };
	TrackCarry_Kick(run, run, true, k);
	Check(k[0] == 0 && k[1] == 0 && k[2] == 0, "a steady ride: no kick");
	TrackCarry_Kick(run, still, true, k);
	Check(k[2] == 12000 && k[0] == 0 && k[1] == 0, "a 12 m/s stop (Drake's 9): he is thrown on forward at 12 m/s");
	TrackCarry_Kick(still, run, true, k);
	Check(k[2] == -12000, "a start from still: he is left behind at 12 m/s, for his friction to take up");
	TrackCarry_Kick(run, still, false, k);
	Check(k[0] == 0 && k[1] == 0 && k[2] == 0, "a frame that isn't motion (a loop's snap-back, his first carried frame): no kick (Bishop)");

	int32_t const ahead[3] = { 0, 0, 40000 }, back[3] = { 0, 0, -40000 };
	TrackCarry_Kick(ahead, back, true, k);
	Check(Length(k) <= kTrackCarryMostSpeed + 1 && k[2] > 0, "HOSTILE: an 80 m/s reversal kicks at most kTrackCarryMostSpeed, the way kept");

	// a whole turn a second at 1 m: 6283 mm/s, its way turned 6 degrees a sixtieth of a second; the change is about w * w * r / 60 = 658 mm/s
	int32_t const before[3] = { 0, 0, 6283 }, after[3] = { 657, 0, 6249 };
	TrackCarry_Kick(before, after, true, k);
	Check(Length(k) > 600 && Length(k) < 720, "a spin of a whole turn a second at 1 m: about 0.66 m/s a frame, the centrifugal kick");
}

static void TestFloorPushes()
{
	printf("7. The floor only pushes:\n");

	int32_t const up[3] = { 0, -65536, 0 };
	int32_t o[3];

	int32_t const along[3] = { 30, 0, 40 };
	TrackCarry_FloorKick(along, up, o);
	Check(o[0] == 30 && o[1] == 0 && o[2] == 40, "along a flat floor (a hard stop): the whole kick, he slides on");
	int32_t const offFloor[3] = { 0, -50, 40 };
	TrackCarry_FloorKick(offFloor, up, o);
	Check(o[0] == 0 && o[1] == -50 && o[2] == 40,
		"up, off the floor (it dropped away faster than he falls): the whole kick, he floats on what he had (Frost's free fall)");
	int32_t const intoFloor[3] = { 0, 50, 40 };
	TrackCarry_FloorKick(intoFloor, up, o);
	Check(o[0] == 0 && o[1] == 0 && o[2] == 40, "down, into the floor (it came up under him): along it only, the floor takes the rest and lifts him");
	int32_t const slope[3] = { 0, -46341, 46341 };   // a floor tilted 45 degrees, facing up and +z
	int32_t const intoSlope[3] = { 0, 40, -40 };      // down and -z: straight into it
	TrackCarry_FloorKick(intoSlope, slope, o);
	Check(abs(o[0]) <= 1 && abs(o[1]) <= 1 && abs(o[2]) <= 1, "straight into a tilted floor: nothing, the floor takes it all");

	int32_t const twoLong[3] = { 0, -131072, 0 };
	int32_t const hardIn[3] = { 0, 50000, 0 };
	TrackCarry_FloorKick(hardIn, twoLong, o);
	Check(abs(o[0]) <= 1 && abs(o[1]) <= 1 && abs(o[2]) <= 1,
		"HOSTILE: a level's normal 2 long, 50 m/s straight into it: nothing, never bounced back up at 150 m/s (Drake's MUST)");
	int32_t const longest[3] = { 131072, -131072, 131072 };   // the loader's most: 3.46 long
	TrackCarry_FloorKick(hardIn, longest, o);
	// what is left going into the floor, in mm/s along its unit normal: whole numbers leave at most a millimetre or two a second
	double const intoLongest = ((double)o[0] * longest[0] + (double)o[1] * longest[1] + (double)o[2] * longest[2]) / Length(longest);
	Check(intoLongest > -2.0 && intoLongest < 2.0 && Length(o) <= 50000 + 1,
		"HOSTILE: a normal 3.46 long: the kick's part into it goes, the rest kept, never reversed or made faster (never 550 m/s)");
	int32_t const zero[3] = { 0, 0, 0 };
	TrackCarry_FloorKick(hardIn, zero, o);
	Check(o[0] == 0 && o[1] == 50000 && o[2] == 0, "HOSTILE: a normal that is all zero: the kick as it is, no division");
	int32_t const tooFast[3] = { 80000, 0, 0 };
	TrackCarry_FloorKick(tooFast, up, o);
	Check(Length(o) <= kTrackCarryMostSpeed + 1 && o[0] > 0, "HOSTILE: whatever it is handed, never faster than kTrackCarryMostSpeed");
}

static void TestHandover()
{
	printf("9. Takeoff and landing:\n");

	int64_t const jump = kTrackCarryAboardTime;

	Check(TrackCarry_Handover(true, true, false, -1, true) == TrackCarryHandover::Kick, "standing on, a frame of motion: the change kicks him (rule 6)");
	Check(TrackCarry_Handover(true, true, false, -1, false) == TrackCarryHandover::None, "standing on, a frame that isn't motion (a snap-back): nothing");
	Check(TrackCarry_Handover(true, false, false, -1, true) == TrackCarryHandover::None,
		"his first carried frame (stepped on, or placed aboard): nothing handed over, carried from the start (Bishop)");
	Check(TrackCarry_Handover(false, true, false, -1, true) == TrackCarryHandover::TakeOff, "stood last frame, not now (a jump, the floor dropping away): takeoff");
	Check(TrackCarry_Handover(false, true, false, -1, false) == TrackCarryHandover::TakeOff, "takeoff even on a frame that isn't motion: he leaves with what he had");
	Check(TrackCarry_Handover(true, false, true, jump / 2, true) == TrackCarryHandover::Land, "back on its floor half a second after a takeoff from it: landing");
	Check(TrackCarry_Handover(true, false, true, jump / 2, false) == TrackCarryHandover::Land,
		"landing even on a frame that isn't motion (the engine hands back nothing on a frame with no time)");
	Check(TrackCarry_Handover(true, false, true, jump + 1, true) == TrackCarryHandover::None,
		"back on it longer after than a jump lasts: his first carried frame again, nothing taken back");
	Check(TrackCarry_Handover(false, false, true, jump / 2, true) == TrackCarryHandover::None, "still in the air: nothing");
}

static void TestInLevel()
{
	printf("8. Never out of the level:\n");

	Check(TrackCarry_StaysInLevel(true), "a move that keeps him in a room of the level is made");
	Check(!TrackCarry_StaysInLevel(false), "HOSTILE: a carry, push or clip that would leave him outside every room is not made (Tao 1): he stays");
}

static void TestDead()
{
	printf("10. The dead never hold a vehicle:\n");

	Check(TrackCarry_IfDead(TrackCarryOutcome::Crushed, true) == TrackCarryOutcome::Clipped,
		"a body where the living would be crushed: clipped, no damage, the track goes on through it (the owner: \"body clips\")");
	Check(TrackCarry_IfDead(TrackCarryOutcome::Crushed, false) == TrackCarryOutcome::Crushed, "the living: still crushed, the track holds");
	Check(TrackCarry_IfDead(TrackCarryOutcome::Pushed, true) == TrackCarryOutcome::Clipped, "a body with room: clipped too, never pushed");
	Check(TrackCarry_IfDead(TrackCarryOutcome::Pushed, false) == TrackCarryOutcome::Pushed, "the living with room: pushed");
	Check(TrackCarry_IfDead(TrackCarryOutcome::Carried, true) == TrackCarryOutcome::Carried, "a body lying on the floor: carried");
	Check(TrackCarry_IfDead(TrackCarryOutcome::Stayed, true) == TrackCarryOutcome::Stayed &&
		TrackCarry_IfDead(TrackCarryOutcome::Untouched, true) == TrackCarryOutcome::Untouched, "a body the track slides from under, or never touches: as rule 2 says");
}

static void TestDeadKinds()
{
	printf("10b. Who is dead:\n");

	Check(TrackCarry_Dead(true, false, false), "what the game's NPC_IsDead calls dead (the player, a corpse, a dying marine): dead");
	Check(TrackCarry_Dead(false, true, false), "a dying xenoborg, which NPC_IsDead leaves out: dead, it never holds a vehicle (Drake's NIT)");
	Check(TrackCarry_Dead(false, false, true), "a dying facehugger, which NPC_IsDead leaves out too: dead");
	Check(!TrackCarry_Dead(false, false, false), "anything else: alive, crushed as the living are");
}

static void TestStepHappens()
{
	printf("11. A step that crushes moves nobody:\n");

	TrackCarryOutcome held[] = { TrackCarryOutcome::Carried, TrackCarryOutcome::Crushed, TrackCarryOutcome::Pushed, TrackCarryOutcome::Stayed,
		TrackCarryOutcome::Untouched, TrackCarryOutcome::Clipped };
	bool const happens = TrackCarry_StepHappens(held, 6);

	Check(!happens, "one crushed: the step doesn't happen, the track holds");
	Check(held[0] == TrackCarryOutcome::Held, "a rider decided before the crush: held, never carried ahead of the vehicle");
	Check(held[1] == TrackCarryOutcome::Crushed, "the crushed: still crushed (its damage)");
	Check(held[2] == TrackCarryOutcome::Held && held[3] == TrackCarryOutcome::Held, "one it would push, or a rider it would lift: held");
	Check(held[4] == TrackCarryOutcome::Untouched && held[5] == TrackCarryOutcome::Clipped, "the untouched and a clipped body: as they were");

	TrackCarryOutcome goes[] = { TrackCarryOutcome::Carried, TrackCarryOutcome::Pushed, TrackCarryOutcome::Clipped };

	Check(TrackCarry_StepHappens(goes, 3) && goes[0] == TrackCarryOutcome::Carried && goes[1] == TrackCarryOutcome::Pushed &&
		goes[2] == TrackCarryOutcome::Clipped, "nobody crushed (a body clipped): the step happens, every outcome as decided");
	Check(TrackCarry_StepHappens(nullptr, 3) && TrackCarry_StepHappens(goes, -1) && TrackCarry_StepHappens(goes, 0),
		"HOSTILE: no list, or a count that isn't one: it happens, nothing read");
}

static void TestSqueeze()
{
	printf("12. Any squeeze kills:\n");

	Check(TrackCarry_IsSolid(false, false, false, true) && TrackCarry_IsSolid(false, false, false, false),
		"the level, a prop, a parked vehicle: solid, inside the vehicle's box or out");
	bool const alienSolid = TrackCarry_IsSolid(true, true, false, true);
	Check(alienSolid && TrackCarry_Decide(true, false, !alienSolid, false) == TrackCarryOutcome::Crushed,
		"an alien the hull pins him against, no room left: solid, he is crushed (the owner: \"any squeeze kills\")");
	Check(TrackCarry_Decide(true, false, true, false) == TrackCarryOutcome::Pushed, "the same alien with room left: pushed, never hurt (the flicker he liked)");
	bool const riderSolid = TrackCarry_IsSolid(true, true, true, true);
	Check(!riderSolid && TrackCarry_Decide(false, true, !riderSolid, false) == TrackCarryOutcome::Carried,
		"two riders carried together through a turn: never solid to each other, both carried (8f7d21d9)");
	Check(TrackCarry_IsSolid(true, true, false, true), "a rider that stayed where it is: in the way like anyone");
	Check(!TrackCarry_IsSolid(true, false, false, true), "a dead body or an inanimate thing: never solid (rule 10)");
	Check(!TrackCarry_IsSolid(true, true, false, false),
		"a living marine outside the vehicle's box (standing under the ramp, run 214513): never solid, the rider passes (the owner's rule)");
}

static void TestCreaturePin()
{
	printf("13. A creature's pin:\n");

	Check(TrackCarry_CreaturePins(true, true, true, true),
		"a living alien pins a rider against his vehicle's wall, no room left: crushed (the owner: \"An alien pinning him kills too\")");
	Check(!TrackCarry_CreaturePins(true, true, true, false), "the same shove with room left: not hurt (the flicker he liked)");
	Check(!TrackCarry_CreaturePins(true, true, false, false), "shoved against a wall of the level, not his vehicle's: as in 1999, no damage");
	Check(!TrackCarry_CreaturePins(false, true, true, true), "a dead pusher, or an inanimate thing: pins nobody");
	Check(!TrackCarry_CreaturePins(true, true, false, true), "one who isn't riding this vehicle: not its pin");
	Check(!TrackCarry_CreaturePins(true, false, true, true), "a dead rider: never pinned, never hurt again (rule 10; Drake's MUST, run 214309)");

	int64_t const jump = kTrackCarryAboardTime;

	Check(TrackCarry_MovesWithHim(true, false, -1, true), "a rider carried this step: moves with him");
	Check(TrackCarry_MovesWithHim(false, true, jump / 2, true),
		"an alien that jumped from this vehicle half a second ago, still inside it: moves with him, never solid to him (Bishop, Drake's R4)");
	Check(!TrackCarry_MovesWithHim(false, false, -1, true), "a creature standing in his path, or walking into him: solid");
	Check(!TrackCarry_MovesWithHim(false, true, jump + 1, true), "in the air longer than a jump lasts: solid");
	Check(!TrackCarry_MovesWithHim(false, true, jump / 2, false), "flown out of the vehicle's box: solid");
	Check(!TrackCarry_MovesWithHim(false, true, -1, true), "HOSTILE: flying with no takeoff time: solid");
}

static void TestInsideVehicle()
{
	printf("12b. Inside the vehicle's own box:\n");

	// a trolley as tall as 8d-ramp-guard-under's: from 2400 above its origin to 80 below (y grows down), at the crest (Drake, run 220012). Its x and
	// z here are a longer box's, 1400 by 2400, so a quarter turn shows; 8d's Bag11 is 2080 square (Drake's NIT). The guard row holds by y alone
	int32_t const low[3] = { -700, -2400, -1200 }, high[3] = { 700, 80, 1200 };
	int32_t const level[9] = { 65536, 0, 0, 0, 65536, 0, 0, 0, 65536 };
	int32_t const at[3] = { 94000, 18937, 40500 };

	int32_t const guard[3] = { 93568, 18937 + 859, 41427 };   // his middle, 859 below the floor
	Check(!TrackCarry_InsideTurnedBox(guard, low, high, level, at),
		"a guard standing under the ramp, his middle 859 mm below the trolley's floor: outside, never solid (the owner's rule; R5, 220012)");
	int32_t const aboard[3] = { 94000, 18937 - 975, 40500 };   // a marine standing on its floor: his middle 975 above it
	Check(TrackCarry_InsideTurnedBox(aboard, low, high, level, at), "one standing on its floor: inside");

	// turned a quarter about the up axis: its length lies along the world's x
	int32_t const quarter[9] = { 0, 0, -65536, 0, 65536, 0, 65536, 0, 0 };
	int32_t const beside[3] = { 94000 + 1100, 18937 - 975, 40500 };
	Check(TrackCarry_InsideTurnedBox(beside, low, high, quarter, at) && !TrackCarry_InsideTurnedBox(beside, low, high, level, at),
		"1.1 m to its side: inside it turned a quarter (along its length), outside it unturned (across its width)");
}

static void TestFloorLeaves()
{
	printf("14. The floor leaves him:\n");

	int32_t const up[3] = { 0, -65536, 0 };
	int const gravity = 417;   // the game's 25000 mm/s a second over a sixtieth

	// 7b, run 215037: the trolley's speed down at the player, frame by frame (mm/s; the game's y grows down)
	int32_t const f121[3] = { 0, 924, 0 }, f122[3] = { 0, 2151, 0 }, f124[3] = { 0, 2800, 0 }, f125[3] = { 0, 4127, 0 };
	Check(TrackCarry_FloorLeaves(f121, f122, up, gravity),
		"7b: the floor's speed down grows by 1227 mm/s in a frame, gravity gives 417: it leaves him, he floats (the owner's ruling)");
	Check(TrackCarry_FloorLeaves(f124, f125, up, gravity), "and again at 1327 in a frame");
	int32_t const steady[3] = { 0, 1000, 0 };
	Check(!TrackCarry_FloorLeaves(steady, steady, up, gravity), "a lift going down at a steady 1 m/s: never leaves him, he rides it down");
	int32_t const gentle[3] = { 0, 1300, 0 };
	Check(!TrackCarry_FloorLeaves(steady, gentle, up, gravity), "a lift speeding up downward by 300 a frame, less than gravity: he stays on it");
	int32_t const rising[3] = { 0, -2000, 0 }, risingFaster[3] = { 0, -4000, 0 };
	Check(!TrackCarry_FloorLeaves(rising, risingFaster, up, gravity), "a floor speeding up upward pushes him: never leaves him");
	Check(TrackCarry_FloorLeaves(risingFaster, steady, up, gravity), "a lift going up at 4 m/s, going down at 1 m/s the next frame: it leaves him");
	int32_t const along[3] = { 12000, 0, 0 }, stopped[3] = { 0, 0, 0 };
	Check(!TrackCarry_FloorLeaves(along, stopped, up, gravity), "a hard stop along the floor (the 9 stop): the floor never leaves him, he's thrown on");
	int32_t const twoLong[3] = { 0, -131072, 0 }, zero[3] = { 0, 0, 0 };
	Check(TrackCarry_FloorLeaves(f121, f122, twoLong, gravity) && !TrackCarry_FloorLeaves(f121, f122, zero, gravity),
		"HOSTILE: a normal 2 long reads as one long; an all-zero normal never leaves him");

	Check(TrackCarry_Stands(30, false) && TrackCarry_Stands(-30, false), "within the probe of his floor: standing, as ever");
	Check(!TrackCarry_Stands(30, true), "30 mm above a floor that left him: not standing, he flies on (the probe would catch him again)");
	Check(TrackCarry_Stands(2, true) && TrackCarry_Stands(-20, true), "back down on it (2 mm above, or into it): standing again, he lands");
	Check(!TrackCarry_Stands(80, false), "80 mm above: not standing");
}

static void TestDeck()
{
	printf("15. A rider rests on his deck, not in it:\n");

	int32_t const sunk[4] = { -8, 2, 3, 5 };
	Check(TrackCarry_RestLift(sunk) == 8, "a box 8 mm into a flat deck (every carry line's +8): lifted 8, it rests on it");
	int32_t const tilted[4] = { -210, -210, 210, 210 };
	Check(TrackCarry_RestLift(tilted) == 210, "on a 25-degree deck, its low corners 210 in (run 224531: -198): lifted 210, it rests on its low corner");
	int32_t const resting[4] = { 2, 4, 5, 3 }, onIt[4] = { 0, 0, 0, 0 };
	Check(TrackCarry_RestLift(resting) == 0 && TrackCarry_RestLift(onIt) == 0, "a box resting on it, or just above: never lifted");
	int32_t const deep[4] = { -5000, -4000, -4500, -4200 }, edge[4] = { -1000, 0, 0, 0 };
	Check(TrackCarry_RestLift(deep) == 0 && TrackCarry_RestLift(edge) == 1000,
		"HOSTILE: 5 m into a deck: not his deck, never lifted (no teleport); 1000 deep, the most: lifted");
	int32_t const mixed[4] = { 5, -3, 7, 2 };
	Check(TrackCarry_LowestCorner(mixed) == -3 && TrackCarry_LowestCorner(resting) == 2, "how high it stands: its lowest corner");

	// Bishop's row: a deck tilting 0 to 25 degrees over 10 frames about the rider; his box (900 wide, never turning) is carried rigidly, its
	// middle kept at its height above the deck, then rested. After every frame no corner is in the deck, and no frame's lift is past the probe
	bool everyFrameResting = true, liftsSmall = true;
	double middle = 0.0;   // the middle of his box's bottom above the deck's plane under it

	for (int frame = 1; frame <= 10; frame++)
	{
		double const slope = tan(2.5 * frame * 3.14159265358979 / 180.0);
		int32_t corners[4];

		for (int c = 0; c < 4; c++)
		{
			corners[c] = (int32_t)floor(middle + ((c & 1) ? 450.0 : -450.0) * slope);
		}

		int const lift = TrackCarry_RestLift(corners);

		liftsSmall = liftsSmall && lift <= kTrackCarryRiderProbeMm;
		middle += lift;

		for (int c = 0; c < 4; c++)
		{
			everyFrameResting = everyFrameResting && corners[c] + lift >= 0;
		}
	}

	Check(everyFrameResting && liftsSmall && middle > 200.0,
		"a deck tilting 0 to 25 degrees over 10 frames: every corner at or above it after each frame, each lift within the probe (Bishop)");
}

int main()
{
	TestDecide();
	TestRise();
	TestPush();
	TestCrush();
	TestAboardInTheAir();
	TestMomentum();
	TestFloorPushes();
	TestHandover();
	TestInLevel();
	TestDead();
	TestDeadKinds();
	TestStepHappens();
	TestSqueeze();
	TestInsideVehicle();
	TestCreaturePin();
	TestFloorLeaves();
	TestDeck();

	printf("%d checks, %d failed\n", checks, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
