// track_carry.h: A FLAGGED TRACK OBJECT CARRIES WHAT STANDS ON IT AND PUSHES WHAT IT MEETS, and what it pushes against a wall is crushed. Written
// 2026-12-02 by Melanikus (Dietrich) for the AvP port.
//
// THE OWNER'S GOAL (2026-12-02, through Bishop): a dropship or an APC arriving with AvPx's players aboard. His rulings: only a track object a
// mapper flags in Open Inteng does this (AvPx's own AVPXDATA, which Steam's game ignores, so every stock level plays as before); something it
// pushes against a wall is CRUSHED (it takes damage); and a track that turns carries its riders round too (Frost's part, on top of this).
//
// HOW (dynamics.cpp, MoveCarryingTrack): a track object is teleported each frame to its place on the track (track.cpp, Update_Track_Position),
// so nothing it moves into is touched, and a track object is static, which the dynamics never move. A flagged one is made like a platform
// lift instead, the one moving thing in the game that pushes and carries (dynamics.cpp, MovePlatformLift): its behaviour keeps where the
// track put it, and the dynamics take it there in small steps, sweeping its own polygons along each against every moving object. The lift
// does that only up and down; this does it in any direction. The rules each object is held to are here, apart from the game, so a test can
// try every one, except the first:
// 1. A CHANGE TOO BIG FOR ONE FRAME IS A JUMP: Frost's avpx_ride.h (AvPxRide_Steps), the one rule for it. A track's points come from the level
//    (Tao 3): a frame is cut into steps of at most 1 m and 15 degrees, at most 16 of them; a change bigger than that and the track goes
//    there as it always did, carrying and pushing nothing for that frame. Each step is swept on its own, so a long frame can't throw a
//    rider through a wall.
// 2. WHAT HAPPENS TO EACH OBJECT (TrackCarry_Decide): met by the sweep, it is PUSHED out of the way; if there's no room for it there, it is
//    CRUSHED: it stays, takes damage, and the track holds still this frame, as a platform lift does when it squashes something, its place
//    on its track put back to where the frame began so it never runs ahead of where it is. Standing on
//    the track (looked for first, so its own vehicle's walls never push it), it is CARRIED by the track's own move; if a wall stops that, it
//    STAYS where it is, unhurt (the track slides from under it), unless the floor it stands on rises into it with no room even for that
//    (floorComes: a ceiling above), which CRUSHES it as a lift does (Drake's review of 2c3ea017). Neither: untouched.
// 3. HOW FAR A PUSH GOES (TrackCarry_Push): what was left of the track's move when the sweep met the object, plus the dynamics' collision
//    granularity, along the track's own direction (the platform lift's own sum, only up and down there).
// 4. HOW HARD A CRUSH IS (TrackCarry_CrushScale): the game's own squash, the platform lift's (bh_platform_lift.cpp, SquashingSomething): the
//    falling damage profile, 100 times the frame's time, each frame it is crushed. So 100 falling-damage units a second, the game's own number.
#pragma once

#include <stdint.h>

// How far below an object the track's top may be for the object to be standing on it, in millimetres (its sweep down; rule 2's riders)
int const kTrackCarryRiderProbeMm = 50;

// How far below an object in the air one of the track's floors may be for the object to be aboard, in millimetres: it keeps the vehicle's
// motion, as anything in the air inside a moving vehicle does (a marine jumping in a moving trolley, an NPC dropping onto its floor). The
// object must also be inside the box the track's step sweeps, so one above an open flatbed is aboard only within the probe of its top
int const kTrackCarryAboardMm = 2000;

// Who in the air is aboard (rule 5): one that stood on the track within this long (a jump, in the game's time, 65536 a second: a second and
// a half), or anything while the track is this young (riders placed aboard as the level loads drop onto its floor in its first second).
// Anything else in the air keeps its own motion: an alien leaping over a moving platform isn't dragged with it (Drake's review of ce7fb927)
int const kTrackCarryAboardTime = 65536 * 3 / 2;
int const kTrackCarryStartTime = 65536;

// The platform lift's squash: the falling damage profile at 100 times the frame's time (rule 4)
int const kTrackCarryCrushPerSecond = 100;

enum class TrackCarryOutcome
{
	Untouched,   // neither met by the sweep nor standing on the track
	Pushed,      // met, and moved out of the way
	Crushed,     // met, and no room to move: damage, it stays, the track holds still this frame
	Carried,     // standing on the track, moved with it
	Stayed,      // standing on the track, but a wall stops its move: left where it is, unhurt
};

// Rule 2: what happens to one object. met: the sweep met it this frame. standing: it stands on the track. room: there is room for its move
// (the push when met, the track's move when standing). floorComes: standing, its floor rises into it, and there is no room even to rise with it
TrackCarryOutcome TrackCarry_Decide(bool met, bool standing, bool room, bool floorComes);

// Rule 2's RISE: how far a rider with no room for the track's whole step rises with its floor alone (if it has no room even for that, its
// floor comes into it: floorComes). The part of the step's move along the floor's normal, when that part lifts him off the floor.
// floorNormal is the track shape's own polygon normal, which a level file may make any length (the loader takes each number from -2 to 2,
// so up to 3.46 long: Tao 3), so the part is taken over the normal's length squared: a long normal never lifts him further, and the rise
// is never longer than the move itself (Drake's review: as 65536 long, a 2-long normal lifted 4 times the move, a 3.46-long one 12).
// False, and nothing, for a move that doesn't lift him (down, along the floor, or under a millimetre) or a normal that is all zero
bool TrackCarry_Rise(int32_t const move[3], int32_t const floorNormal[3], int32_t rise[3]);

// Rule 3: the push, along direction (a unit vector, 65536 long) by distanceLeft - distanceToHit + granularity millimetres. Nothing for a
// distance that isn't one (a hit beyond what is left, or a negative one).
void TrackCarry_Push(int32_t const direction[3], int distanceLeft, int distanceToHit, int granularity, int32_t push[3]);

// Rule 4: the multiple the falling damage profile is applied with this frame (the frame's time, 65536 a second), never more than a whole second's
int TrackCarry_CrushScale(int normalFrameTime);

// Rule 5: whether an object in the air above one of the track's floors (within kTrackCarryAboardMm) is aboard, keeping the vehicle's motion.
// sinceStood: the game's time since it last stood on this track, negative for never; trackTime: the track's time since the level began
bool TrackCarry_AboardInTheAir(bool airborne, bool aboveFloor, int64_t sinceStood, int64_t trackTime);
