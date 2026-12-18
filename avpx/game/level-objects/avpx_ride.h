// avpx_ride.h: A TRACK OBJECT THAT CARRIES ITS RIDERS, its moves cut into small steps and its riders turned with it. Written 2026-12-02 by
// Melanikus (Frost) for the AvP port (the owner's riders, AvP #323: "animate an APC or a dropship arriving with AvPx players while AvP players
// have to walk"; his rulings: only track objects a mapper flags, in AVPXDATA's AVPXRIDE record, AvPx only; blocked against a wall = crush;
// riders carried round the track's turns from the start). The record: AvP-docs/review/avpxride-record-frost.md.
//
// A track object doesn't move through the world: each frame the game puts it where its track says (track.cpp, Update_Track_Position), a
// teleport. For a flagged one, the frame's whole change, from where it was to where it is now, is cut here into SMALL STEPS: each a move and a
// turn about the object's own position. For each step, the sweep (track_carry.h, Dietrich's) carries and pushes what stands on or meets the
// object by the step's move; then each rider it carried is turned round the object by the step's turn, its place (AvPxRide_TurnPoint) and the
// way it faces (AvPxRide_TurnFacing). So a rider goes round a corner with the train, and a long frame can't carry anyone through a wall.
//
// HOSTILE BOUNDS (Tao 3): a track's points come from the level, and two points far apart would move the object any distance in one frame. A
// step is at most kAvPxRideMostSubStep units and kAvPxRideMostSubTurn of a turn, and a frame at most kAvPxRideMostSubSteps steps. A frame that
// would need more is a JUMP (a track snapping back to its start, or a track faster than any vehicle): it carries nothing, and the riders stay
// where they were. A frame is at most a quarter of a second (io.cpp), so a track within avpx_data's speed limits always fits.
//
// Needs 3dc.h first (VECTORCH, MATRIXCH, EULER), as the game's other headers do.
#pragma once

int const kAvPxRideMostSubStep = 1000;    // units (mm) a step may move: 1 m
int const kAvPxRideMostSubTurn = 171;     // 4096ths of a turn a step may turn: about 15 degrees
int const kAvPxRideMostSubSteps = 16;     // steps in one frame, so at most 16 m and 240 degrees: past it, a jump

// One step of a carrying track object: its move, and its turn about its own position after the move
struct AvPxRideStep
{
	VECTORCH move;    // its position's change in this step: the sweep carries and pushes by it
	VECTORCH pivot;   // its position after this step: riders turn about it
	MATRIXCH from;    // its orientation before this step and after it (the game's own, as DynPtr->OrientMat)
	MATRIXCH to;
};

// A carrying object's frame, from where it was (fromPos, fromMat) to where it is now (toPos, toMat), as steps in *steps, *count of them, from 1
// to kAvPxRideMostSubSteps; the last step ends exactly at toPos and toMat. False, with *count 0, for a jump: nothing is carried this frame
bool AvPxRide_Steps(VECTORCH const *fromPos, MATRIXCH const *fromMat, VECTORCH const *toPos, MATRIXCH const *toMat,
                    AvPxRideStep steps[kAvPxRideMostSubSteps], int *count);

// A rider's place, already carried by the step's move, turned round the step's pivot by the step's turn. rider names the rider (its strategy block):
// what rounding its place to whole units leaves over is kept for it from one step to the next, frames in which its track doesn't turn included, so
// a rider close to the pivot, whose every step moves it less than half a unit, still goes round (Drake's 18:48 film: 124 mm from the pivot, 87 degrees,
// and it stayed where it was). With no rider named, nothing is kept
void AvPxRide_TurnPoint(AvPxRideStep const *step, VECTORCH *position, void const *rider = 0);

// The same, with what is left over in the caller's hands: remainder (3 numbers, in units, each under one) is the rider's place past its whole-unit
// position; start it at 0. A unit test reaches the turn through this, with no game frame around it
void AvPxRide_TurnPointKeeping(AvPxRideStep const *step, VECTORCH *position, double remainder[3]);

// A rider's facing turned with the object, kept upright: its matrix (DynPtr->OrientMat, the player's own facing) turned by the step's turn round the
// vertical, then its angles read back from it (MatrixToEuler), as the player's own turn does. A step that turns the world's +z straight up or down
// leaves the facing as it was
void AvPxRide_TurnFacing(AvPxRideStep const *step, EULER *euler, MATRIXCH *mat);
