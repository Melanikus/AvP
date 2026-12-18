// The test for SET PARENT's TRACK CHILD (avpx/game/level-objects/avpx_parent_track.h). Written 2026-12-17 for the AvP port (AvP #468).
//
// WHAT IT PINS. A small track object that follows a carrying track object still moves along its own track. Its own place and turn W (what its
// own track writes) are where it stands while the carrier is at the start of its own track; as the carrier moves, W is carried with it as a
// child standing still at W would be. The three things that must hold, each checked against sums that don't share the function's own steps:
//   1. The carrier at its start: the child is at W exactly.
//   2. The same as a still child: the place and turn the editor stores for a still child standing at W (tests/parent_transform_test.cpp), put
//      in the world by the game's Place sums (avpx_parent.cpp), are the child's place and turn, for every carrier turn.
//   3. Carried rigidly: the child's distance from the carrier, and its turn from the carrier's turn, stay what they were at the start.
//
// tests/build.ps1 compiles this with the game's maths files; the program gives back a non-zero result if any check failed.

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <string>

#include "3dc.h"
#include "inline.h"
#include "avpx_parent_track.h"

static int checks = 0;
static int checksFailed = 0;

static void Check(bool good, std::string const &what)
{
	checks++;
	checksFailed += good ? 0 : 1;
	printf("  %s  %s\n", good ? "ok" : "FAILED", what.c_str());
}

// A quaternion as a level file holds it (x, y, z, w), the game's way in: x, y and z negated, in 65536ths. Its turn as a track object has it
static MATRIXCH TrackTurn(double x, double y, double z, double w)
{
	QUAT q;
	MATRIXCH m;

	q.quatx = (int)-(x * ONE_FIXED);
	q.quaty = (int)-(y * ONE_FIXED);
	q.quatz = (int)-(z * ONE_FIXED);
	q.quatw = (int)(w * ONE_FIXED);
	QuatToMat(&q, &m);
	return m;
}

static MATRIXCH Transposed(MATRIXCH m)
{
	TransposeMatrixCH(&m);
	return m;
}

static MATRIXCH Times(MATRIXCH a, MATRIXCH b)
{
	MATRIXCH out;

	MatrixMultiply(&a, &b, &out);
	return out;
}

static VECTORCH Turned(VECTORCH v, MATRIXCH m)
{
	RotateVector(&v, &m);
	return v;
}

static VECTORCH Plus(VECTORCH a, VECTORCH b)
{
	return VECTORCH{ a.vx + b.vx, a.vy + b.vy, a.vz + b.vz };
}

static VECTORCH Minus(VECTORCH a, VECTORCH b)
{
	return VECTORCH{ a.vx - b.vx, a.vy - b.vy, a.vz - b.vz };
}

// The most any element of two matrices differ by, in 65536ths
static int Apart(MATRIXCH const &a, MATRIXCH const &b)
{
	int const ea[9] = { a.mat11, a.mat12, a.mat13, a.mat21, a.mat22, a.mat23, a.mat31, a.mat32, a.mat33 };
	int const eb[9] = { b.mat11, b.mat12, b.mat13, b.mat21, b.mat22, b.mat23, b.mat31, b.mat32, b.mat33 };
	int most = 0;

	for (int i = 0; i < 9; i++)
	{
		most = abs(ea[i] - eb[i]) > most ? abs(ea[i] - eb[i]) : most;
	}

	return most;
}

static int PlaceApart(VECTORCH const &a, VECTORCH const &b)
{
	int const dx = abs(a.vx - b.vx), dy = abs(a.vy - b.vy), dz = abs(a.vz - b.vz);

	return dx > dy ? (dx > dz ? dx : dz) : (dy > dz ? dy : dz);
}

static double Length(VECTORCH const &v)
{
	return sqrt((double)v.vx * v.vx + (double)v.vy * v.vy + (double)v.vz * v.vz);
}

// Where a link puts a child in the world: avpx_parent.cpp Place's own sums
static void PutInTheWorld(VECTORCH const &linkPlace, MATRIXCH const &linkTurn, VECTORCH const &parentPlace, MATRIXCH const &parentTurn, VECTORCH *place,
                          MATRIXCH *turn)
{
	*place = Plus(parentPlace, Turned(linkPlace, parentTurn));
	*turn = Times(linkTurn, parentTurn);
}

int main()
{
	// the most a place or a turn may differ by and still be the same: the engine's matrices are 16.16 numbers, each sum rounds, and a place of a few
	// thousand units turned a few times moves by a few units (a turn and its transpose give back a place within about 0.6% of its length,
	// parent_transform_test.cpp); 40 units and 200 of 65536 are far above that and far below any real difference
	int const kPlaceSame = 40;
	int const kTurnSame = 200;

	// the carrier: two start turns (none, and one about all three axes), and where it stands later (turned and moved: three of those)
	MATRIXCH const startTurn[2] = { TrackTurn(0, 0, 0, 1), TrackTurn(0.10050378, 0.30151134, -0.20100756, 0.92614197) };
	VECTORCH const startPlace = { 1000, -2000, 3000 };
	MATRIXCH const nowTurn[3] = { TrackTurn(0, 0, 0, 1), TrackTurn(0, 0.38268343, 0, 0.92387953), TrackTurn(0.25881905, 0, 0, 0.96592583) };
	VECTORCH const nowPlace[3] = { { 1000, -2000, 3000 }, { 4200, -1500, 3900 }, { -800, 600, 2500 } };

	// the child's own track poses: where it stands at the start (near the carrier), then three places on its track (each turned a different way)
	VECTORCH const ownPlace[4] = { { 1800, -2300, 3450 }, { 2700, -2200, 2150 }, { 1800, -2300, 4450 }, { 600, -1900, 3450 } };
	MATRIXCH const ownTurn[4] = { TrackTurn(0.25881905, 0, 0, 0.96592583), TrackTurn(0, 0.70710678, 0, 0.70710678),
	                              TrackTurn(0.10050378, 0.30151134, -0.20100756, 0.92614197), TrackTurn(0, 0, -0.5, 0.86602540) };

	// PART 1: THE CARRIER AT ITS START. The child is at W
	printf("Part 1: the carrier at its start: the child is where its own track puts it\n");

	for (int s = 0; s < 2; s++)
	{
		int worstPlace = 0;
		int worstTurn = 0;

		for (int i = 0; i < 4; i++)
		{
			VECTORCH place;
			MATRIXCH turn;

			AvPxParent_TrackChildInWorld(startPlace, startTurn[s], startPlace, startTurn[s], ownPlace[i], ownTurn[i], &place, &turn);
			worstPlace = PlaceApart(place, ownPlace[i]) > worstPlace ? PlaceApart(place, ownPlace[i]) : worstPlace;
			worstTurn = Apart(turn, ownTurn[i]) > worstTurn ? Apart(turn, ownTurn[i]) : worstTurn;
		}

		Check(worstPlace <= kPlaceSame && worstTurn <= kTurnSame,
		      "carrier start turn " + std::to_string(s) + ": the child is at most " + std::to_string(worstPlace) + " units and " + std::to_string(worstTurn) +
		          " of 65536 from its own pose, over its four poses");
	}

	// PART 2: THE SAME AS A STILL CHILD. The place and turn the editor stores for a child standing still at W, put in the world by Place's sums
	printf("Part 2: the same as a still child standing at its own pose\n");

	for (int s = 0; s < 2; s++)
	{
		for (int n = 0; n < 3; n++)
		{
			int worstPlace = 0;
			int worstTurn = 0;

			for (int i = 0; i < 4; i++)
			{
				// what the editor writes for a still child at W under a carrier at its start: its place less the carrier's, turned by the carrier's
				// turn transposed; its turn times the carrier's turn transposed (parent_transform_test.cpp Part 2)
				VECTORCH const storedPlace = Turned(Minus(ownPlace[i], startPlace), Transposed(startTurn[s]));
				MATRIXCH const storedTurn = Times(ownTurn[i], Transposed(startTurn[s]));
				VECTORCH wantPlace;
				MATRIXCH wantTurn;
				VECTORCH place;
				MATRIXCH turn;

				PutInTheWorld(storedPlace, storedTurn, nowPlace[n], nowTurn[n], &wantPlace, &wantTurn);
				AvPxParent_TrackChildInWorld(startPlace, startTurn[s], nowPlace[n], nowTurn[n], ownPlace[i], ownTurn[i], &place, &turn);
				worstPlace = PlaceApart(place, wantPlace) > worstPlace ? PlaceApart(place, wantPlace) : worstPlace;
				worstTurn = Apart(turn, wantTurn) > worstTurn ? Apart(turn, wantTurn) : worstTurn;
			}

			Check(worstPlace <= kPlaceSame && worstTurn <= kTurnSame,
			      "carrier start turn " + std::to_string(s) + ", later " + std::to_string(n) + ": at most " + std::to_string(worstPlace) + " units and " +
			          std::to_string(worstTurn) + " of 65536 from a still child's");
		}
	}

	// PART 3: CARRIED RIGIDLY. Its distance from the carrier and its turn from the carrier's turn stay what they were at the start
	printf("Part 3: carried rigidly\n");

	for (int s = 0; s < 2; s++)
	{
		for (int n = 1; n < 3; n++)
		{
			double worstLength = 0;
			int worstTurn = 0;

			for (int i = 0; i < 4; i++)
			{
				VECTORCH place;
				MATRIXCH turn;

				AvPxParent_TrackChildInWorld(startPlace, startTurn[s], nowPlace[n], nowTurn[n], ownPlace[i], ownTurn[i], &place, &turn);

				double const was = Length(Minus(ownPlace[i], startPlace));
				double const is = Length(Minus(place, nowPlace[n]));

				worstLength = fabs(is - was) > worstLength ? fabs(is - was) : worstLength;

				// its turn from the carrier's: (child turn) x (carrier turn)^T is the same at the start and later
				int const apart = Apart(Times(turn, Transposed(nowTurn[n])), Times(ownTurn[i], Transposed(startTurn[s])));

				worstTurn = apart > worstTurn ? apart : worstTurn;
			}

			Check(worstLength <= kPlaceSame && worstTurn <= kTurnSame,
			      "carrier start turn " + std::to_string(s) + ", later " + std::to_string(n) + ": its distance from the carrier is off by at most " +
			          std::to_string((int)worstLength) + " units and its turn from the carrier's by " + std::to_string(worstTurn) + " of 65536");
		}
	}

	printf("%d checks, %d failed\n", checks, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
