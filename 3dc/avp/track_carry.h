// track_carry.h: A FLAGGED TRACK OBJECT CARRIES WHAT STANDS ON IT AND PUSHES WHAT IT MEETS, and what it pushes against a wall is crushed. Written
// 2026-12-02 by Melanikus (Dietrich) for the AvP port.
//
// THE OWNER'S GOAL (2026-12-02, through Bishop): a dropship or an APC arriving with AvPx's players aboard. His rulings: only a track object a
// mapper flags in Open Inteng does this (AvPx's own AVPXDATA, which Steam's game ignores, so every stock level plays as before); something it
// pushes against a wall is CRUSHED (it takes damage); and a track that turns carries its riders round too (Frost's part, on top of this).
//
// HOW (dynamics.cpp, MoveCarryingTrack): a track object is teleported each frame to its place on the track (track.cpp, Update_Track_Position),
// so nothing it moves into is touched, and a track object is static, which the dynamics never move. A flagged one is made like a platform
// lift instead, the one moving thing in the game that pushes and carries (dynamics.cpp, MovePlatformLift): its behaviour turns the frame's
// teleport into a displacement, and the dynamics sweep its own polygons along it against every moving object. The lift does that only up
// and down; this does it in any direction. The rules each object is held to are here, apart from the game, so a test can try every one:
// 1. A MOVE TOO LONG FOR ONE FRAME IS A JUMP (TrackCarry_IsJump). A track's points come from the level (Tao 3): two points far apart make one
//    frame's move as long as the level allows, and a sweep that long costs time and could throw a rider through a wall. Longer than
//    kTrackCarryMostStepMm, the track goes there as it always did, carrying and pushing nothing for that frame.
// 2. WHAT HAPPENS TO EACH OBJECT (TrackCarry_Decide): met by the sweep, it is PUSHED out of the way; if there's no room for it there, it is
//    CRUSHED: it stays, takes damage, and the track holds still this frame, as a platform lift does when it squashes something. Standing on
//    the track and not met, it is CARRIED by the track's own move; if a wall stops that, it STAYS where it is, unhurt (the track slides from
//    under it). Neither: untouched.
// 3. HOW FAR A PUSH GOES (TrackCarry_Push): what was left of the track's move when the sweep met the object, plus the dynamics' collision
//    granularity, along the track's own direction (the platform lift's own sum, only up and down there).
// 4. HOW HARD A CRUSH IS (TrackCarry_CrushScale): the game's own squash, the platform lift's (bh_platform_lift.cpp, SquashingSomething): the
//    falling damage profile, 100 times the frame's time, each frame it is crushed. So 100 falling-damage units a second, the game's own number.
#pragma once

#include <stdint.h>

// The longest move a track object is swept along in one frame, in millimetres. Past it the frame's move is a jump (rule 1).
int const kTrackCarryMostStepMm = 4000;

// How far below an object the track's top may be for the object to be standing on it, in millimetres (its sweep down; rule 2's riders)
int const kTrackCarryRiderProbeMm = 50;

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

// Rule 1: whether a frame's move (millimetres along x, y and z) is too long to sweep. A move whose length can't even be counted is one too.
bool TrackCarry_IsJump(int64_t dx, int64_t dy, int64_t dz);

// Rule 2: what happens to one object. met: the sweep met it this frame. standing: it stands on the track. room: there is room for its move
// (the push when met, the track's move when standing)
TrackCarryOutcome TrackCarry_Decide(bool met, bool standing, bool room);

// Rule 3: the push, along direction (a unit vector, 65536 long) by distanceLeft - distanceToHit + granularity millimetres. Nothing for a
// distance that isn't one (a hit beyond what is left, or a negative one).
void TrackCarry_Push(int32_t const direction[3], int distanceLeft, int distanceToHit, int granularity, int32_t push[3]);

// Rule 4: the multiple the falling damage profile is applied with this frame (the frame's time, 65536 a second), never more than a whole second's
int TrackCarry_CrushScale(int normalFrameTime);
