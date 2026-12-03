// avpx_ride.cpp: A TRACK OBJECT THAT CARRIES ITS RIDERS, its moves cut into small steps and its riders turned with it (avpx_ride.h says why and
// how). Written 2026-12-02 by Melanikus (Frost) for the AvP port.
//
// The sums are done in doubles: a turn is worked out from two of the game's matrices, cut into equal parts, and handed back as the game's own
// matrices. The game's matrices are whole numbers, 65536 for one (ONE_FIXED). A game matrix's rows are its object's own three axes as the world
// sees them: the game's RotateVector (maths.cpp, _RotateVector) takes a vector in the object's own frame to the world's as
// world[i] = m[0][i] * v[0] + m[1][i] * v[1] + m[2][i] * v[2], where m[r][c] is mat11 .. mat33 (mat12 is row 0, column 1).

#include "3dc.h"
#include "avpx_ride.h"

#include <math.h>
#include <string.h>

namespace
{
	double const kPi = 3.14159265358979323846;
	double const kOne = 65536.0;   // the game's ONE_FIXED

	// A game matrix as numbers, m[row][column]
	struct Rows
	{
		double m[3][3];
	};

	Rows FromGame(MATRIXCH const *g)
	{
		Rows r;

		r.m[0][0] = g->mat11 / kOne;  r.m[0][1] = g->mat12 / kOne;  r.m[0][2] = g->mat13 / kOne;
		r.m[1][0] = g->mat21 / kOne;  r.m[1][1] = g->mat22 / kOne;  r.m[1][2] = g->mat23 / kOne;
		r.m[2][0] = g->mat31 / kOne;  r.m[2][1] = g->mat32 / kOne;  r.m[2][2] = g->mat33 / kOne;
		return r;
	}

	// A carrier's matrix made an exact turn: each row of length one and square to the others. The game's own are a hair off, being whole 65536ths
	// (track.cpp TrackSlerp, maths.cpp QuatToMat: rows up to 1.000012 long in the middle of a turn), and the turn between two of them would carry that
	// extra length into a rider every step: in Dietrich's run 193303 a rider 520 out had grown to 521.5 by 27 degrees, and a replay of the game's sums
	// has it 522.6 at 45. Made exact, from the third row (forward) back to the first, so a matrix that is turned the other way round stays so. A row
	// of no length leaves the matrix as it was; a track's matrix never has one (QuatToMat of even an all-zero quaternion gives the matrix of no turn)
	Rows Exact(MATRIXCH const *g)
	{
		Rows r = FromGame(g), e;
		double const *const z = r.m[2];
		double const zLength = sqrt(z[0] * z[0] + z[1] * z[1] + z[2] * z[2]);

		if (!(zLength > 1e-9))
		{
			return r;
		}

		for (int i = 0; i < 3; i++)
		{
			e.m[2][i] = z[i] / zLength;
		}

		// the second row, less its part along the third; then the first, less its parts along both
		for (int row = 1; row >= 0; row--)
		{
			double v[3] = { r.m[row][0], r.m[row][1], r.m[row][2] };

			for (int done = row + 1; done <= 2; done++)
			{
				double const along = v[0] * e.m[done][0] + v[1] * e.m[done][1] + v[2] * e.m[done][2];

				for (int i = 0; i < 3; i++)
				{
					v[i] -= along * e.m[done][i];
				}
			}

			double const length = sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);

			if (!(length > 1e-9))
			{
				return r;
			}

			for (int i = 0; i < 3; i++)
			{
				e.m[row][i] = v[i] / length;
			}
		}

		return e;
	}

	int Whole(double v)
	{
		return (int)lround(v);
	}

	void ToGame(Rows const &r, MATRIXCH *g)
	{
		g->mat11 = Whole(r.m[0][0] * kOne);  g->mat12 = Whole(r.m[0][1] * kOne);  g->mat13 = Whole(r.m[0][2] * kOne);
		g->mat21 = Whole(r.m[1][0] * kOne);  g->mat22 = Whole(r.m[1][1] * kOne);  g->mat23 = Whole(r.m[1][2] * kOne);
		g->mat31 = Whole(r.m[2][0] * kOne);  g->mat32 = Whole(r.m[2][1] * kOne);  g->mat33 = Whole(r.m[2][2] * kOne);
	}

	// The turn of the world that takes an object from orientation a to orientation b: a point of the object at w from its position goes to
	// sum over k of t[i][k] * w[k]. The object's own frame from the world's is the matrix's inverse, as it is a rotation: own[j] = sum over k of
	// a[j][k] * w[k]; then the world's from b's: world[i] = sum over j of b[j][i] * own[j]
	void TurnBetween(Rows const &a, Rows const &b, double t[3][3])
	{
		for (int i = 0; i < 3; i++)
		{
			for (int k = 0; k < 3; k++)
			{
				t[i][k] = b.m[0][i] * a.m[0][k] + b.m[1][i] * a.m[1][k] + b.m[2][i] * a.m[2][k];
			}
		}
	}

	void Turn(double const t[3][3], double const v[3], double out[3])
	{
		for (int i = 0; i < 3; i++)
		{
			out[i] = t[i][0] * v[0] + t[i][1] * v[1] + t[i][2] * v[2];
		}
	}

	// A turn's angle, 0 to pi, and its axis (of length 1; straight up for no turn). The axis comes from the turn's skew part, which is
	// 2 sin(angle) times it; at a half turn that part is 0, so the axis comes from the diagonal instead
	void AngleAxis(double const t[3][3], double *angle, double axis[3])
	{
		double c = (t[0][0] + t[1][1] + t[2][2] - 1.0) / 2.0;

		c = c > 1.0 ? 1.0 : (c < -1.0 ? -1.0 : c);
		*angle = acos(c);

		double const x = t[2][1] - t[1][2], y = t[0][2] - t[2][0], z = t[1][0] - t[0][1];
		double const s = sqrt(x * x + y * y + z * z);

		axis[0] = 0.0;
		axis[1] = 1.0;
		axis[2] = 0.0;

		if (s > 1e-9)
		{
			axis[0] = x / s;
			axis[1] = y / s;
			axis[2] = z / s;
		}
		else if (c < 0.0)
		{
			// a half turn: the axis is the largest of sqrt((t[i][i] + 1) / 2), the others from the symmetric part beside it
			int i = 0;

			if (t[1][1] > t[i][i])
			{
				i = 1;
			}

			if (t[2][2] > t[i][i])
			{
				i = 2;
			}

			double const big = sqrt((t[i][i] + 1.0) / 2.0);

			if (big > 1e-9)
			{
				for (int j = 0; j < 3; j++)
				{
					axis[j] = j == i ? big : (t[i][j] + t[j][i]) / (4.0 * big);
				}
			}
		}
		else
		{
			*angle = 0.0;
		}
	}

	// v turned about the axis by the angle (Rodrigues' formula, the same sense as TurnBetween's turns)
	void Rotate(double const axis[3], double angle, double const v[3], double out[3])
	{
		double const c = cos(angle), s = sin(angle);
		double const dot = axis[0] * v[0] + axis[1] * v[1] + axis[2] * v[2];
		double const cross[3] = { axis[1] * v[2] - axis[2] * v[1], axis[2] * v[0] - axis[0] * v[2], axis[0] * v[1] - axis[1] * v[0] };

		for (int i = 0; i < 3; i++)
		{
			out[i] = v[i] * c + cross[i] * s + axis[i] * dot * (1.0 - c);
		}
	}

	bool Same(MATRIXCH const *a, MATRIXCH const *b)
	{
		return !memcmp(a, b, sizeof(MATRIXCH));
	}
}

bool AvPxRide_Steps(VECTORCH const *fromPos, MATRIXCH const *fromMat, VECTORCH const *toPos, MATRIXCH const *toMat,
                    AvPxRideStep steps[kAvPxRideMostSubSteps], int *count)
{
	*count = 0;

	if (!fromPos || !fromMat || !toPos || !toMat || !steps)
	{
		return false;
	}

	Rows const a = Exact(fromMat), b = Exact(toMat);
	double t[3][3];
	double angle = 0.0, axis[3] = { 0.0, 1.0, 0.0 };

	if (!Same(fromMat, toMat))
	{
		TurnBetween(a, b, t);
		AngleAxis(t, &angle, axis);
	}

	// The move, in 64 bits: two positions far apart can't overflow
	long long const dx = (long long)toPos->vx - fromPos->vx, dy = (long long)toPos->vy - fromPos->vy, dz = (long long)toPos->vz - fromPos->vz;
	double const length = sqrt((double)dx * dx + (double)dy * dy + (double)dz * dz);
	double const mostTurn = kAvPxRideMostSubTurn * 2.0 * kPi / 4096.0;
	double const byMove = ceil(length / kAvPxRideMostSubStep), byTurn = ceil(angle / mostTurn);
	double const needed = byMove > byTurn ? byMove : byTurn;

	// More steps than a frame may have: a jump (and a number that isn't one, from matrices that aren't turns, is one too)
	if (!(needed <= kAvPxRideMostSubSteps))
	{
		return false;
	}

	int const n = needed < 1.0 ? 1 : (int)needed;
	VECTORCH before = *fromPos;
	MATRIXCH beforeMat = *fromMat;

	for (int k = 1; k <= n; k++)
	{
		VECTORCH at = *toPos;
		MATRIXCH atMat = *toMat;

		// Every step but the last at its share of the way, the last exactly where the object is now, so nothing is lost to rounding
		if (k < n)
		{
			at.vx = (int)(fromPos->vx + dx * k / n);
			at.vy = (int)(fromPos->vy + dy * k / n);
			at.vz = (int)(fromPos->vz + dz * k / n);

			if (Same(fromMat, toMat))
			{
				atMat = *fromMat;
			}
			else
			{
				// each of the object's axes (a row) turned by this share of the turn
				Rows r;

				for (int row = 0; row < 3; row++)
				{
					Rotate(axis, angle * k / n, a.m[row], r.m[row]);
				}

				ToGame(r, &atMat);
			}
		}

		AvPxRideStep &step = steps[k - 1];

		step.move.vx = at.vx - before.vx;
		step.move.vy = at.vy - before.vy;
		step.move.vz = at.vz - before.vz;
		step.pivot = at;
		step.from = beforeMat;
		step.to = atMat;
		before = at;
		beforeMat = atMat;
	}

	*count = n;
	return true;
}

void AvPxRide_TurnPointKeeping(AvPxRideStep const *step, VECTORCH *position, double remainder[3])
{
	// no turn in this step: the place stays exactly as the move left it, and so does what was left over
	if (!step || !position || !remainder || Same(&step->from, &step->to))
	{
		return;
	}

	double t[3][3];

	TurnBetween(Exact(&step->from), Exact(&step->to), t);

	// the rider's place as it really is, its whole units and what was left over, from the pivot
	double const w[3] = { (double)position->vx + remainder[0] - step->pivot.vx, (double)position->vy + remainder[1] - step->pivot.vy,
	                      (double)position->vz + remainder[2] - step->pivot.vz };
	double turned[3];

	Turn(t, w, turned);

	double const exact[3] = { step->pivot.vx + turned[0], step->pivot.vy + turned[1], step->pivot.vz + turned[2] };

	position->vx = Whole(exact[0]);
	position->vy = Whole(exact[1]);
	position->vz = Whole(exact[2]);
	remainder[0] = exact[0] - position->vx;
	remainder[1] = exact[1] - position->vy;
	remainder[2] = exact[2] - position->vz;
}

namespace
{
	// WHAT EACH RIDER'S ROUNDING LEFT OVER: one entry a rider, named by the caller, kept for as long as the table has room. It must outlive frames
	// in which its track doesn't turn: the game's track turns in steps of 1/2048 of a turn (track.cpp's slerp reads a 4096-step sine table), so at
	// 60 frames a second about one frame in eight has no step, and TurnPoint isn't called in it. ae62e9f5 kept an entry only for the frame it was
	// used in and the next, so the leftover was lost about every eighth frame: in Dietrich's run 191214 a rider 124 out drifted to 133 out and ran
	// 2 to 3 degrees ahead of the turn. When all kMostKept entries are in use, the one used longest ago is taken for a new rider. A rider that rides
	// again after a while finds a leftover from before, which is less than a unit on each axis, so it is never more than that out
	int const kMostKept = 64;

	struct Kept
	{
		void const *rider;
		unsigned long long used;   // when it was last used, counted in calls to KeptFor: the smallest was used longest ago; never used is 0
		double rest[3];
	};

	Kept kept[kMostKept];
	unsigned long long uses = 0;

	double *KeptFor(void const *rider)
	{
		int oldest = 0;

		uses++;

		for (int i = 0; i < kMostKept; i++)
		{
			if (kept[i].rider == rider)
			{
				kept[i].used = uses;
				return kept[i].rest;
			}

			if (kept[i].used < kept[oldest].used)
			{
				oldest = i;
			}
		}

		kept[oldest].rider = rider;
		kept[oldest].used = uses;
		kept[oldest].rest[0] = kept[oldest].rest[1] = kept[oldest].rest[2] = 0.0;
		return kept[oldest].rest;
	}
}

void AvPxRide_TurnPoint(AvPxRideStep const *step, VECTORCH *position, void const *rider)
{
	if (!step || !position || Same(&step->from, &step->to))
	{
		return;
	}

	double none[3] = { 0.0, 0.0, 0.0 };

	AvPxRide_TurnPointKeeping(step, position, rider ? KeptFor(rider) : none);
}

void AvPxRide_TurnFacing(AvPxRideStep const *step, EULER *euler, MATRIXCH *mat)
{
	if (!step || !euler || !mat || Same(&step->from, &step->to))
	{
		return;
	}

	double t[3][3];

	TurnBetween(Exact(&step->from), Exact(&step->to), t);

	// How far the step turns round the vertical: where it takes the world's +z, from +z toward +x. A turn that takes +z straight up or down
	// has no way round, so the rider keeps its facing
	double const ahead[3] = { 0.0, 0.0, 1.0 };
	double turned[3];

	Turn(t, ahead, turned);

	if (turned[0] * turned[0] + turned[2] * turned[2] < 1e-6)
	{
		return;
	}

	double const round = atan2(turned[0], turned[2]);
	double const c = cos(round), s = sin(round);
	double const yaw[3][3] = { { c, 0.0, s }, { 0.0, 1.0, 0.0 }, { -s, 0.0, c } };   // takes +z to (sin, 0, cos): the same turn, round the vertical only

	// THE RIDER'S OWN MATRIX turned by it, each of its axes (a row) as the carrier's own turned (TurnBetween), so the rider stays upright and faces
	// round with the carrier. Then its angles are read back from the matrix, as the player's own turn does (pmove.cpp:872-899: OrientMat turned, then
	// MatrixToEuler). (Modified 2026-12-02 by Melanikus (Frost), the 18:09 run: this made the matrix from EulerY with CreateEulerMatrix, but the
	// player's matrix is that one transposed (pmove.cpp:1271-1272), so the player faced round the opposite way: 359 to 278 degrees while the track
	// went 0 to 82.)
	Rows rider = FromGame(mat), now;

	for (int row = 0; row < 3; row++)
	{
		Turn(yaw, rider.m[row], now.m[row]);
	}

	ToGame(now, mat);
	MatrixToEuler(mat, euler);
}
