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
//    (floorComes: a ceiling above), which CRUSHES it as a lift does (Drake's review of b4242c99). Neither: untouched.
// 3. HOW FAR A PUSH GOES (TrackCarry_Push): what was left of the track's move when the sweep met the object, plus the dynamics' collision
//    granularity, along the track's own direction (the platform lift's own sum, only up and down there).
// 4. HOW HARD A CRUSH IS (TrackCarry_CrushScale): the game's own squash, the platform lift's (bh_platform_lift.cpp, SquashingSomething): the
//    falling damage profile, 100 times the frame's time, each frame it is crushed. So 100 falling-damage units a second, the game's own number.
#pragma once

#include <stdint.h>

// How far below an object the track's top may be for the object to be standing on it, in millimetres (its sweep down; rule 2's riders)
int const kTrackCarryRiderProbeMm = 50;

// How far below an object in the air one of the track's floors may be for the object to be aboard in the track's first second (rule 5), in
// millimetres: riders placed aboard as the level loads are carried as they drop onto its floor. The object must also be inside the box
// the track's step sweeps, so one above an open flatbed is aboard only within the probe of its top. Later, one in the air flies by his own
// motion: a marine jumping in a moving trolley by the velocity rule 9 hands him as he leaves its floor
int const kTrackCarryAboardMm = 2000;

// How long a jump from the track may last and still be a landing back on it (rule 9: the velocity it handed him taken back out), in the
// game's time, 65536 a second: a second and a half. And how young the track is while anything in the air above it is aboard (rule 5:
// riders placed aboard as the level loads drop onto its floor in its first second). Anything else in the air keeps its own motion: an
// alien leaping over a moving platform isn't dragged with it (Drake's review of 9ad05699)
int const kTrackCarryAboardTime = 65536 * 3 / 2;
int const kTrackCarryStartTime = 65536;

// The platform lift's squash: the falling damage profile at 100 times the frame's time (rule 4)
int const kTrackCarryCrushPerSecond = 100;

// The fastest a rider's kept velocity, or any one kick, may be, in units (mm) a second: avpx_data_rules.h's kRideMostSpeed, the fastest a
// flagged track may move (dynamics.cpp checks the two agree). A level file describes the track (Tao 3), and a hull 100 m across turning a
// whole turn a second moves 628 m/s at its edge: nobody is flung faster than this, however it spins
int const kTrackCarryMostSpeed = 50000;

// How far above its floor a rider the floor has left (rule 14) may be and stand on it again, in millimetres: he has come back down onto it
int const kTrackCarryTouchMm = 4;

// The deepest a rider's box may be found in his deck and still be lifted out onto it (rule 15), in millimetres: a box 900 wide on the steepest
// floor the game calls a floor (about 63 degrees) sinks about 870 at its low corner. Deeper than this, it isn't his deck: he is never lifted
int const kTrackCarryRestMostMm = 1000;

enum class TrackCarryOutcome
{
	Untouched,   // neither met by the sweep nor standing on the track
	Pushed,      // met, and moved out of the way
	Crushed,     // met, and no room to move: damage, it stays, the track holds still this frame
	Carried,     // standing on the track, moved with it
	Stayed,      // standing on the track, but a wall stops its move: left where it is, unhurt
	Clipped,     // dead, where it would be pushed or crushed: the track goes through it, no damage, no push, no hold (rule 10)
	Held,        // the step crushes something else: nothing moves, it stays where it is with the held track (rule 11)
	Pinned,      // a creature pins it against the track's own wall: crushed, the track goes on (rule 13)
};

// Rule 2: what happens to one object. met: the sweep met it this frame. standing: it stands on the track. room: there is room for its move
// (the push when met, the track's move when standing) among what rule 12 calls solid. floorComes: standing, its floor rises into it, and
// there is no room even to rise with it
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

// Rule 5: whether an object in the air above one of the track's floors (within kTrackCarryAboardMm) is carried with it: only in the track's
// first second (trackTime, the track's time since the level began, under kTrackCarryStartTime), so riders placed aboard as the level loads
// drop onto its floor with it. Anyone else in the air keeps his own motion: one who jumps flies by the velocity rule 9 hands him at
// takeoff, and an alien leaping over a moving platform it never stood on isn't dragged (Drake's review of 9ad05699)
bool TrackCarry_AboardInTheAir(bool airborne, bool aboveFloor, int64_t trackTime);

// Rule 6, MOMENTUM (the owner, 2026-12-02: "Real world: keep momentum"): a rider standing on the track moves with it, and what the track's
// motion at him CHANGES is his to feel, through his own impulse, friction and gravity: a hard stop throws him forward, a fast spin flings
// him out, a gentle ride's small changes die at once in his friction.
// The track's velocity at a rider, in units a second, from what it carried him this frame (carry, units) and the frame's time (65536 a
// second), at most kTrackCarryMostSpeed long. False, with none, for a frame with no time (a pause, a load, a restored save)
bool TrackCarry_Velocity(int32_t const carry[3], int frameTime, int32_t velocity[3]);

// Rule 6: the kick a rider feels when the track's velocity at him goes from last to now: last - now, at most kTrackCarryMostSpeed long.
// motion false (a jump, his first carried frame, a frame with no time) gives none: only real motion's change is felt, so a loop's
// snap-back isn't a 50 m/s stop (Bishop's order)
void TrackCarry_Kick(int32_t const last[3], int32_t const now[3], bool motion, int32_t kick[3]);

// Rule 7, THE FLOOR ONLY PUSHES: of a standing rider's kick (rule 6), the part along his floor is kept, and the part along the floor's
// normal (up, 65536 long) only when it lifts him off it: a floor dropping away faster than he falls (or stopping as it rises) leaves him
// floating on what he had, to fall by his own gravity (Frost's free fall). A kick into the floor (it comes up under him, or speeds up
// downhill) is the floor's to take: it pushes him along with it. The carry itself is never cut: cut each frame, a floor going gently down
// would leave him 16 mm up and falling every frame at 1 m/s, where stock gravity puts 417 mm/s a frame on him; carried, a gentle ride
// feels as it always did. floorNormal is the track shape's own polygon normal, which a level file may make any length (up to 3.46 long:
// Tao 3), so the part into the floor is taken over the normal's length squared, none for a normal that is all zero, and what comes out is
// never faster than kTrackCarryMostSpeed (Drake's review: as 65536 long, a 2-long normal bounced a 50 m/s kick back up at 150 m/s)
void TrackCarry_FloorKick(int32_t const kick[3], int32_t const floorNormal[3], int32_t out[3]);

// Rule 8, NEVER OUT OF THE LEVEL (Tao 1, Bishop 2026-12-02): a move (a carry, a push, a clip) that would leave the object outside every room
// of the level is not made: false then. insideAfter: whether some room of the level holds the place the move would take it to
bool TrackCarry_StaysInLevel(bool insideAfter);

// Rule 9, TAKEOFF AND LANDING: what a rider's momentum gets as he stands, leaves the track's floor or comes back to it.
//   Kick:    standing now and last frame, on a frame of motion: the change of the track's velocity at him (rule 6). Only Kick asks for
//            motion: on a frame that isn't (a jump, a frame with no time) a rider standing on is handed nothing.
//   TakeOff: stood last frame, not now (a jump, a floor dropping away), on any frame: the track's last real velocity at him (the last
//            frame he stood with time in it; none if there was none) goes into his own, and he flies by it.
//   Land:    standing now, flying since a takeoff from this track no longer ago than a jump may last (kTrackCarryAboardTime), on any
//            frame: the track's velocity at him comes back out, so he slides by the difference (none on a frame with no time).
//   None:    anything else: standing on on a frame that isn't motion, his first carried frame (one who steps on, or was placed aboard,
//            is carried from the start, nothing handed over: Bishop's order), or still in the air.
enum class TrackCarryHandover
{
	None,
	Kick,
	TakeOff,
	Land,
};

TrackCarryHandover TrackCarry_Handover(bool standing, bool stoodLastFrame, bool flying, int64_t sinceTakeoff, bool motion);

// Rule 10, THE DEAD NEVER HOLD A VEHICLE (the owner, 2026-12-02, on Drake's test 6: "Carry on, body clips"): what rule 2 would push or
// crush, if it is already dead (TrackCarry_Dead, below), is CLIPPED
// instead: no damage, no push, no hold, and the track finishes its move through the body (he chose "body clips" over "push the body
// along"). A corpse never stalls a vehicle (a dropship landing on a dead alien), and a body isn't crushed again once a second (run 203843:
// the trolley held at 33 degrees on the marine's body for the rest of the run). A body lying on its floor is carried, and one it slides
// from under stays, as the living do
TrackCarryOutcome TrackCarry_IfDead(TrackCarryOutcome outcome, bool dead);

// Rule 10's DEAD: what the game's own NPC_IsDead says (bh_ais.cpp: the player's IsAlive; a dying marine, predator, alien or
// predator-alien; a dead queen; every corpse; a dead network ghost; a disabled autogun; anything about to be destroyed), and the two dying
// kinds it leaves out: a dying xenoborg (XS_Dying) and a dying facehugger (FHNS_Dying). Added here, not there: NPC_IsDead is shared with
// the AI's choice of targets (Drake's NIT)
bool TrackCarry_Dead(bool gameSaysDead, bool dyingXenoborg, bool dyingFacehugger);

// Rule 11, A STEP THAT CRUSHES MOVES NOBODY (Bishop, 2026-12-02): every object's outcome in a step is decided before anything moves. If any
// is Crushed the step doesn't happen: the crushed take their damage, the track holds, and every other one that would have moved (Carried,
// Pushed, Stayed: a rider's rise) is Held where it is. Untouched and Clipped are left as they are. Before, the riders decided ahead of the
// crush were carried by a step the track never took: a step a frame (30-46 mm, about 2 m/s at 60 fps), so they crept ahead of the held
// vehicle until they walked out through its front. Rewrites outcomes[0..count); true when the step happens. None (count 0 or less, or no
// list): it happens, nothing read
bool TrackCarry_StepHappens(TrackCarryOutcome outcomes[], int count);

// Rule 12, ANY SQUEEZE KILLS (the owner, 2026-12-02, after Drake's alien run 205708: "I liked him flickering on the space he had but he
// needs to die if squished"; his pick, "Any squeeze kills"): what is solid for an object's room. Solid: the level, its static objects
// (props and parked vehicles squash: "Yes, props squash"), and every living body: an alien, a predator, a marine, the player. Never solid:
// a dead body (rule 10), an inanimate thing, and, for a rider, another rider carried with it this step (they move together: two riders
// through a turn never squeeze each other, 8f7d21d9); a rider that stays where it is is in the way like anyone. So a man the hull pins
// against a living body with no room left is crushed, as against a wall; with room left he isn't (the flicker he liked).
// movingThing: it moves on its own (not the level, a prop or a parked vehicle); living: a body not dead (and not an inanimate thing);
// carriedWithHim: moving with this rider this step (TrackCarry_MovesWithHim).
// A SQUEEZE BETWEEN BODIES ONLY INSIDE THE VEHICLE (the owner, 2026-12-02, on run 214513: "The marine bounding box killed the floating
// player, squish between entities only happens when they are inside the bounding box of the floating shape"): a moving body is solid only
// with its middle inside the box the vehicle sweeps this step (insideVehicle). The log of that run: a marine NPC standing on the hangar
// floor, the trolley carrying the player up the ramp over its head; his feet would have reached 134 mm into the top of its box, and the
// player was crushed for it. Its middle was below the trolley's floor. The level and its props are solid wherever they are
bool TrackCarry_IsSolid(bool movingThing, bool living, bool carriedWithHim, bool insideVehicle);

// Inside the vehicle (rule 12's insideVehicle): a point inside the vehicle's OWN box, its shape's extents (localMin..localMax, the shape's
// own axes) placed at "at" and turned by "turn" (the game's matrix by rows, 65536 long: a point's place in the world is at + x row 1 +
// y row 2 + z row 3, as RotateVector does). Not the box its step sweeps for the collision code, a cube as far every way as the shape's
// largest reach (about 4.5 m for the trolley): a guard standing under the ramp, his middle 859 mm below the trolley's floor, counted as
// inside it and solid, and the player was crushed again (Drake's R5 on 6e3bc8cd, run 220012)
bool TrackCarry_InsideTurnedBox(int32_t const point[3], int32_t const localMin[3], int32_t const localMax[3], int32_t const turn[9],
	int32_t const at[3]);

// Rule 14, THE FLOOR LEAVES HIM (the owner, 2026-12-02: "a floor dropping faster than he falls leaves him floating"). The carry decides it,
// not the stock collision, which held him on a trolley falling at 1.6 g every frame (7b, run 215037: his own move ended where it began,
// its upward speed taken by his collision with the floor he rode). Standing on it last frame and this, when the floor's speed away from
// him along its normal (up, any length) grows in this one frame by more than gravity can give him in it (gravityAlongNormal: the game's
// own gravity for the frame, along the normal), the floor leaves him: this frame he isn't carried, and rule 9's takeoff hands him the
// velocity he had. last, now: the track's velocity at him last frame and planned for this one
bool TrackCarry_FloorLeaves(int32_t const last[3], int32_t const now[3], int32_t const floorNormal[3], int gravityAlongNormal);

// Whether one whose feet are height above the track's floor (below 0: into it) stands on it: within rule 2's probe as ever; but one the
// floor has left (rule 14) only once he is back down on it, no higher than kTrackCarryTouchMm, so a floor falling away is never caught up
// with by the probe and him carried down with it again
bool TrackCarry_Stands(int height, bool floorLeftHim);

// Rule 15, A RIDER RESTS ON HIS DECK, NOT IN IT (Bishop's slope card, choice A; the owner: "a steep tilt slides him, by the game's own
// friction"). The game's boxes never turn, so as a deck tilts under a rider his box's low corners sink into it (25 degrees: about 210 mm;
// my diagnostic 18, run 224531, -198), and a box already inside a floor's polygons can't move into any of them: MoveObject's
// InterferenceAt stops every move with a part into a face. Held so, stock's friction and gravity never moved him against the deck: on
// Frost's ramp 6 m/s piled up unseen and was let go at the crest, and in 7b he never rose off a falling floor (its two-sided underside).
// So each frame a standing rider's box is lifted straight up until its deepest bottom corner rests on his deck's plane, as a box rests on
// any floor: cornerHeights, each bottom corner's height above the plane (below 0: into it). Gives the lift: none for a box resting or
// above; none for one deeper than kTrackCarryRestMostMm (not his deck, never a teleport)
int TrackCarry_RestLift(int32_t const cornerHeights[4]);

// The lowest of a box's bottom corners above its floor: how high it stands on it (rules 2 and 14 measure standing by it, not by the middle
// of its feet, which on a 25-degree deck is 210 mm above where its low corner rests)
int TrackCarry_LowestCorner(int32_t const cornerHeights[4]);

// Rule 12's CARRIED TOGETHER: what moves with a rider this step, so is never solid to him. A rider carried this step; and one that took off
// from THIS vehicle no longer ago than a jump may last (kTrackCarryAboardTime) and is still inside the box its step sweeps: rule 9 handed
// it the vehicle's velocity, so it flies along with him and his carry isn't closing on it (Bishop, on Drake's R4, run 214309: an alien
// jumping inside the trolley counted as solid, and the player was carried into it and crushed 19 times). A creature standing in his
// path, or walking into him, is solid; so is one in the air from anywhere else, or for longer. sinceTakeoff: the game's time since it left
// this vehicle's floor, negative for never
bool TrackCarry_MovesWithHim(bool carriedThisStep, bool flyingFromThisVehicle, int64_t sinceTakeoff, bool insideItsBox);

// Rule 13, A CREATURE'S PIN (the owner, 2026-12-02, after Drake's alien run 205708: "An alien pinning him kills too"): a living creature
// (an alien, a predator, any NPC) pushing a rider against his VEHICLE's wall with no room left crushes him, with the carry's damage. Only
// the vehicle's walls: an alien shoving him against a wall of the level is as in 1999, no damage. While he has room he isn't hurt (the
// flicker he liked), and a dead pusher pins nobody. It never holds the vehicle (Bishop's call, from the owner's "a corpse can never stall
// a dropship": the vehicle isn't what squeezes him). pusherLiving: the creature that pushed him is alive and not an inanimate thing;
// riderLiving: he is alive (a body is never crushed again: rule 10; Drake's MUST on f1a835a2, run 214309, armour 12 -> 11 after his
// death); riderOfThisVehicle: he stands on this vehicle; vehicleWallInReach: one of its walls stops him within the collision granularity
// along the push
bool TrackCarry_CreaturePins(bool pusherLiving, bool riderLiving, bool riderOfThisVehicle, bool vehicleWallInReach);
