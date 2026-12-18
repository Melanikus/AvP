// avpx_parent_track.h: SET PARENT for a small TRACK OBJECT that rides a carrying track object and keeps moving along its own track.
// Written 2026-12-17 for the AvP port (AvP #468). Needs 3dc.h and inline.h first (VECTORCH, MATRIXCH, RotateVector, MatrixMultiply).
//
// WHY IT IS NEEDED. Every other child of a link stands still on its carrier: the link stores its place and turn in the carrier's frame, and each
// frame the game puts it there again (avpx_parent.cpp Place). A track object is different: its own track writes its own place and turn every
// frame (track.cpp Update_Track_Position_Only), so a child that is a track object keeps that motion and rides the carrier with it.
//
// THE RULE (ours, 2026-12-17: a mapper draws the child's track where it should run while the carrier stands at the start of its own track).
// The child's own place and turn W, as its own track gives them, are where it stands while the carrier is at its start. As the carrier moves, W
// is carried with it as a child that stands still at W would be: its place and turn in the carrier's frame at the carrier's start are kept, and
// the carrier's place and turn now carry them to the world. Where the carrier stands at its start, the child is at W exactly.
//
//   in the carrier's frame:  place = (W place - carrier start place) turned by (carrier start turn)^T      turn = (W turn) x (carrier start turn)^T
//   in the world:            place = carrier place + (place turned by the carrier's turn)                   turn = turn x (carrier turn)
//
// The two lines of the world are avpx_parent.cpp Place's own sums, and the two lines of the carrier's frame are what the editor writes for a
// link (a still child's stored place and turn, tests/parent_transform_test.cpp), so a child that does not move on its track is put exactly where
// its link puts any other child.
#pragma once

inline void AvPxParent_TrackChildInWorld(VECTORCH const &carrierStartPlace, MATRIXCH const &carrierStartTurn, VECTORCH const &carrierPlace,
                                         MATRIXCH const &carrierTurn, VECTORCH const &ownPlace, MATRIXCH const &ownTurn, VECTORCH *place, MATRIXCH *turn)
{
	MATRIXCH startUndone = carrierStartTurn;
	MATRIXCH carrier = carrierTurn;
	MATRIXCH own = ownTurn;
	MATRIXCH inFrame;

	TransposeMatrixCH(&startUndone);

	// in the carrier's frame at its start
	VECTORCH way = { ownPlace.vx - carrierStartPlace.vx, ownPlace.vy - carrierStartPlace.vy, ownPlace.vz - carrierStartPlace.vz };

	RotateVector(&way, &startUndone);
	MatrixMultiply(&own, &startUndone, &inFrame);

	// in the world, from where the carrier is now
	RotateVector(&way, &carrier);
	place->vx = carrierPlace.vx + way.vx;
	place->vy = carrierPlace.vy + way.vy;
	place->vz = carrierPlace.vz + way.vz;
	MatrixMultiply(&inFrame, &carrier, turn);
}
