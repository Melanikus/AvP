// The test for SET PARENT's stored place and turn (avpx/game/level-objects/avpx_parent.h; avpx_data_rules.h ParentRecordWhy). Written 2026-12-08 for the AvP
// port.
//
// WHAT IT PINS. A link stores the child's place and turn in its parent's own frame, as the parent stands at its track's start, and the game
// puts the child back from them every frame (avpx_parent.cpp Place): its turn is M(stored turn) times P, its place the stored place turned
// by P, from the parent's place. Two different sums make the two matrices, and this test pins how they meet, with the game's own maths:
//   - P, A TRACK OBJECT'S TURN: the track's quaternion (its x, y and z negated, object_setup.cpp setup_track_controller) to a matrix by
//     QuatToMat (track.cpp TrackSlerp, at the start of its first section);
//   - M, A PLACED OBJECT'S TURN, which the stored turn also goes through (projload.cpp TakeParent): the quaternion (its x, y and z negated)
//     to a matrix by QuatToMat, to angles by MatrixToEuler, back to a matrix by CreateEulerMatrix, then transposed (object_setup.cpp and
//     pvisible.cpp InitInanimateObject).
// Part 1 says which of the two M is: QuatToMat's own matrix, or its transpose. Part 2 gives rows a level editor mirrors: a parent's and a
// child's quaternion and places, the stored turn and place the editor must write, and the game's check that they put the child back
// where it was placed. The stored turn is found here by a plain matrix-to-quaternion sum (a model of the editor's own, in doubles); it is
// the game's maths that checks it.
//
// tests/build.ps1 compiles this with the game's maths files; the program gives back a non-zero result if any check failed.

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <string>

#include "3dc.h"
#include "inline.h"

static int checks = 0;
static int checksFailed = 0;

static void Check(bool good, std::string const &what)
{
	checks++;
	checksFailed += good ? 0 : 1;
	printf("  %s  %s\n", good ? "ok" : "FAILED", what.c_str());
}

// A quaternion as a level file holds it (x, y, z, w, floats), the game's way in: x, y and z negated, in 65536ths
static QUAT GameQuat(double x, double y, double z, double w)
{
	QUAT q;

	q.quatx = (int)-(x * ONE_FIXED);
	q.quaty = (int)-(y * ONE_FIXED);
	q.quatz = (int)-(z * ONE_FIXED);
	q.quatw = (int)(w * ONE_FIXED);
	return q;
}

// P: a track object's turn at its track's start
static MATRIXCH TrackTurn(double const q[4])
{
	QUAT g = GameQuat(q[0], q[1], q[2], q[3]);
	MATRIXCH m;

	QuatToMat(&g, &m);
	return m;
}

// M: a placed object's turn, and a stored turn's
static MATRIXCH PlacedTurn(double const q[4])
{
	QUAT g = GameQuat(q[0], q[1], q[2], q[3]);
	MATRIXCH m;
	EULER angles;

	QuatToMat(&g, &m);
	MatrixToEuler(&m, &angles);
	CreateEulerMatrix(&angles, &m);
	TransposeMatrixCH(&m);
	return m;
}

static MATRIXCH Transposed(MATRIXCH m)
{
	TransposeMatrixCH(&m);
	return m;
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

// THE EDITOR'S SUM, a model: the quaternion whose QuatToMat is this matrix (QuatToMat's layout: mat32 - mat23 = 4wx, mat13 - mat31 = 4wy,
// mat21 - mat12 = 4wz), in doubles, its w kept at 0 or more; then back to a level file's quaternion (x, y and z negated)
static void FileQuatOf(MATRIXCH const &m, double out[4])
{
	double const a[3][3] = { { m.mat11 / 65536.0, m.mat12 / 65536.0, m.mat13 / 65536.0 },
	                         { m.mat21 / 65536.0, m.mat22 / 65536.0, m.mat23 / 65536.0 },
	                         { m.mat31 / 65536.0, m.mat32 / 65536.0, m.mat33 / 65536.0 } };
	double const trace = a[0][0] + a[1][1] + a[2][2];
	double x, y, z, w;

	if (trace > 0.0)
	{
		double const s = sqrt(trace + 1.0) * 2.0;

		w = 0.25 * s;
		x = (a[2][1] - a[1][2]) / s;
		y = (a[0][2] - a[2][0]) / s;
		z = (a[1][0] - a[0][1]) / s;
	}
	else if (a[0][0] > a[1][1] && a[0][0] > a[2][2])
	{
		double const s = sqrt(1.0 + a[0][0] - a[1][1] - a[2][2]) * 2.0;

		w = (a[2][1] - a[1][2]) / s;
		x = 0.25 * s;
		y = (a[0][1] + a[1][0]) / s;
		z = (a[0][2] + a[2][0]) / s;
	}
	else if (a[1][1] > a[2][2])
	{
		double const s = sqrt(1.0 + a[1][1] - a[0][0] - a[2][2]) * 2.0;

		w = (a[0][2] - a[2][0]) / s;
		x = (a[0][1] + a[1][0]) / s;
		y = 0.25 * s;
		z = (a[1][2] + a[2][1]) / s;
	}
	else
	{
		double const s = sqrt(1.0 + a[2][2] - a[0][0] - a[1][1]) * 2.0;

		w = (a[1][0] - a[0][1]) / s;
		x = (a[0][2] + a[2][0]) / s;
		y = (a[1][2] + a[2][1]) / s;
		z = 0.25 * s;
	}

	double const length = sqrt(x * x + y * y + z * z + w * w);
	double const sign = (w < 0.0) ? -1.0 : 1.0;

	out[0] = -x / length * sign;
	out[1] = -y / length * sign;
	out[2] = -z / length * sign;
	out[3] = w / length * sign;
}

int main()
{
	// Unit quaternions as a level file holds them (x, y, z, w): none, 90 degrees about y, 30 about x, -60 about z, 45 about y, and one turned
	// about all three
	double const kTurns[][4] = {
		{ 0.0, 0.0, 0.0, 1.0 },
		{ 0.0, 0.70710678, 0.0, 0.70710678 },
		{ 0.25881905, 0.0, 0.0, 0.96592583 },
		{ 0.0, 0.0, -0.5, 0.86602540 },
		{ 0.0, 0.38268343, 0.0, 0.92387953 },
		{ 0.10050378, 0.30151134, -0.20100756, 0.92614197 },
	};
	int const kTurnCount = (int)(sizeof(kTurns) / sizeof(kTurns[0]));

	// the most two matrices may differ by and still be one turn: the angles MatrixToEuler makes are in 4096ths of a turn, so the round trip
	// moves an element by up to about 2 * pi / 4096 of 65536, about 100; 256 is well past that and far below any real difference
	int const kSame = 256;

	// PART 1: WHICH M IS. For every turn, M (a placed object's) against QuatToMat's own matrix and its transpose
	printf("Part 1: a placed object's turn (M) against the track's (QuatToMat)\n");

	int sameAsTrack = 0;
	int transposed = 0;

	for (int i = 0; i < kTurnCount; i++)
	{
		MATRIXCH const m = PlacedTurn(kTurns[i]);
		MATRIXCH const p = TrackTurn(kTurns[i]);
		int const asIs = Apart(m, p);
		int const flipped = Apart(m, Transposed(p));

		printf("    turn %d: M differs from QuatToMat by %d, from its transpose by %d\n", i, asIs, flipped);
		sameAsTrack += (asIs <= kSame) ? 1 : 0;
		transposed += (flipped <= kSame) ? 1 : 0;
	}

	// the turn of none and the turns about one axis by 180 degrees are their own transposes; the others say which
	bool const mIsTransposed = transposed == kTurnCount;
	bool const mIsTheSame = sameAsTrack == kTurnCount;

	Check(mIsTransposed != mIsTheSame, std::string("M is one of the two for every turn: ") + (mIsTransposed ? "QuatToMat's TRANSPOSE" : mIsTheSame ? "QuatToMat's own" : "neither"));

	// PART 2: THE ROWS. For each parent turn and each child turn: the stored turn S with M(S) x P = C (C the child's placed turn, P the parent's
	// track turn), so S's matrix is C x P transposed; and the stored place, the child's place less the parent's turned by P transposed
	printf("Part 2: the stored turn and place a level editor writes, checked by the game's own maths\n");

	int const parentAt[3] = { 1000, -2000, 3000 };
	int const childAt[3] = { 1500, -2500, 4200 };
	int worst = 0;
	int worstPlace = 0;

	for (int pi = 0; pi < kTurnCount; pi++)
	{
		for (int ci = 0; ci < kTurnCount; ci++)
		{
			MATRIXCH const p = TrackTurn(kTurns[pi]);
			MATRIXCH const c = PlacedTurn(kTurns[ci]);
			MATRIXCH pt = Transposed(p);
			MATRIXCH cc = c;
			MATRIXCH want;

			MatrixMultiply(&cc, &pt, &want);

			// S: M(S) is want. M is QuatToMat's matrix or its transpose (part 1), so QuatToMat's own of S' is want or want transposed
			double stored[4];

			FileQuatOf(mIsTransposed ? Transposed(want) : want, stored);

			// the game's check: M(S) x P is the child's turn
			MATRIXCH s = PlacedTurn(stored);
			MATRIXCH pp = p;
			MATRIXCH back;

			MatrixMultiply(&s, &pp, &back);

			int const apart = Apart(back, c);

			worst = apart > worst ? apart : worst;

			// the place: stored = (child - parent) turned by P transposed (the particle generator's sum); back = stored turned by P, plus the parent
			VECTORCH place = { childAt[0] - parentAt[0], childAt[1] - parentAt[1], childAt[2] - parentAt[2] };
			MATRIXCH undo = pt;

			RotateVector(&place, &undo);

			VECTORCH again = place;

			RotateVector(&again, &pp);

			int const placeApart = abs(again.vx + parentAt[0] - childAt[0]) + abs(again.vy + parentAt[1] - childAt[1]) + abs(again.vz + parentAt[2] - childAt[2]);

			worstPlace = placeApart > worstPlace ? placeApart : worstPlace;

			printf("    parent %d, child %d: stored turn %.6f %.6f %.6f %.6f, stored place %d %d %d; the child put back %d off in turn, %d units in place\n",
			       pi, ci, stored[0], stored[1], stored[2], stored[3], place.vx, place.vy, place.vz, apart, placeApart);
		}
	}

	Check(worst <= kSame, "every stored turn, through the game's M and the parent's P, gives back the child's own turn (worst " + std::to_string(worst) +
	                      " of 65536, at most " + std::to_string(kSame) + ")");
	// the place's bound: P is QuatToMat of a quaternion in 65536ths, so it is not quite a pure turn, and a place turned by its transpose and back
	// moves by up to about 0.6% of its length (measured: 8 units on this 1393-unit offset, 2026-12-08). 1% of it is allowed: 14 units here
	int const kPlaceSame = 14;

	Check(worstPlace <= kPlaceSame, "every stored place, turned back by the parent's P, gives back the child's own place (worst " + std::to_string(worstPlace) +
	                                " units, at most " + std::to_string(kPlaceSame) + ")");

	// an unturned parent: the stored turn is the child's own and the stored place its place less the parent's (the proof maps' case)
	{
		double stored[4];
		MATRIXCH const c = PlacedTurn(kTurns[4]);

		FileQuatOf(mIsTransposed ? Transposed(c) : c, stored);
		Check(fabs(stored[0] - kTurns[4][0]) < 0.002 && fabs(stored[1] - kTurns[4][1]) < 0.002 && fabs(stored[2] - kTurns[4][2]) < 0.002 &&
		      fabs(stored[3] - kTurns[4][3]) < 0.002, "under an unturned parent the stored turn is the child's own quaternion");
	}

	printf("%d checks, %d failed\n", checks, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
