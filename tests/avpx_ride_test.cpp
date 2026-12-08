// avpx_ride_test.cpp: A TRACK OBJECT THAT CARRIES ITS RIDERS (avpx_ride.h): its frame cut into steps, a rider's place and facing turned with it. Written
// 2026-12-02 by Melanikus (Frost) for the AvP port (the owner's riders, AvP #323), with the turning runs' findings as rows:
//   - Drake's 18:48 film: a rider 124 mm from the pivot didn't go round at all through an 87 degree turn, because each step moved it less than half a
//     unit and the rounding threw that away. Now what is left over is kept (AvPxRide_TurnPointKeeping, AvPxRide_TurnPoint's rider);
//   - the 18:09 run: the rider faced round the opposite way to the track. Now its own matrix turns as the carrier's does;
//   - Drake's question: two equal orientations must give no turn at all.
// The game's matrices here are made as the game makes a turn round the vertical (maths.cpp CreateEulerMatrix: rows cy 0 sy / 0 1 0 / -sy 0 cy).

#include "3dc.h"
#include "avpx_ride.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>

// A stand-in for what avpx_ride.cpp takes from the rest of the game: MatrixToEuler, whose angles no row here reads
void MatrixToEuler(MATRIXCH *, EULER *)
{
}

static int checks = 0, checksFailed = 0;

static void Check(bool ok, std::string const &what)
{
	checks++;

	if (!ok)
	{
		checksFailed++;
	}

	printf("%s  %s\n", ok ? "ok    " : "FAILED", what.c_str());
}

// A turn round the vertical, as the game's matrix; scale above 1 makes its rows a hair longer than one, as the game's own are in the middle of a
// track's turn (track.cpp TrackSlerp and maths.cpp QuatToMat, in whole 65536ths: rows up to 1.000012 long)
static MATRIXCH Yaw(double degrees, double scale = 1.0)
{
	double const a = degrees * 3.14159265358979323846 / 180.0;
	int const c = (int)lround(cos(a) * 65536.0 * scale), s = (int)lround(sin(a) * 65536.0 * scale);
	MATRIXCH m;

	m.mat11 = c;  m.mat12 = 0;      m.mat13 = s;
	m.mat21 = 0;  m.mat22 = 65536;  m.mat23 = 0;
	m.mat31 = -s; m.mat32 = 0;      m.mat33 = c;
	return m;
}

static VECTORCH At(int x, int y, int z)
{
	VECTORCH v;

	v.vx = x;
	v.vy = y;
	v.vz = z;
	return v;
}

int main()
{
	MATRIXCH const level = Yaw(0.0), quarter = Yaw(90.0);
	AvPxRideStep steps[kAvPxRideMostSubSteps];
	int count = -1;

	// THE STEPS
	{
		VECTORCH const here = At(1000, 2000, 3000);

		Check(AvPxRide_Steps(&here, &level, &here, &level, steps, &count) && count == 1, "a carrier that stays where it was: one step");
		Check(steps[0].move.vx == 0 && steps[0].move.vy == 0 && steps[0].move.vz == 0 && !memcmp(&steps[0].from, &steps[0].to, sizeof(MATRIXCH)),
		      "and it moves nothing and turns nothing: its `to` is its `from` (Drake: equal orientations give no turn)");

		MATRIXCH const turned = Yaw(37.0);

		Check(AvPxRide_Steps(&here, &turned, &here, &turned, steps, &count) && count == 1 && !memcmp(&steps[0].to, &turned, sizeof(MATRIXCH)),
		      "and so does one standing still at a level's own turned orientation");

		VECTORCH const ahead = At(1000, 2000, 6000);

		Check(AvPxRide_Steps(&here, &level, &ahead, &level, steps, &count) && count == 3 && steps[0].move.vz == 1000 && steps[2].pivot.vz == 6000,
		      "3 m straight ahead: three steps of 1 m, the last ending where the carrier is now");

		Check(AvPxRide_Steps(&here, &level, &here, &quarter, steps, &count) && count == 6 && !memcmp(&steps[5].to, &quarter, sizeof(MATRIXCH)),
		      "a quarter turn in place: six steps of 15 degrees, the last ending at its orientation now");

		VECTORCH const distant = At(1000, 2000, 3000 + 16001);

		Check(!AvPxRide_Steps(&here, &level, &distant, &level, steps, &count) && count == 0, "16 m and a unit in one frame: a jump, no step, nothing carried");
		MATRIXCH const half = Yaw(180.0);

		// no turn between two orientations is more than half a turn, so a turn alone always fits in 16 steps of 15 degrees
		Check(AvPxRide_Steps(&here, &level, &here, &half, steps, &count) && count == 12, "a half turn in one frame: twelve steps, not a jump");
	}

	// A RIDER CLOSE TO THE PIVOT GOES ROUND (Drake's 18:48 film): 124 mm out, the trolley's quarter turn in 10 s at 60 frames a second, 600 steps of
	// 0.15 degrees, each moving it about 0.3 mm: less than half a unit, which rounding to whole units throws away
	{
		VECTORCH rider = At(0, 0, 124);
		double rest[3] = { 0.0, 0.0, 0.0 };

		for (int k = 1; k <= 600; k++)
		{
			AvPxRideStep step;

			step.move = At(0, 0, 0);
			step.pivot = At(0, 0, 0);
			step.from = Yaw(0.15 * (k - 1));
			step.to = Yaw(0.15 * k);
			AvPxRide_TurnPointKeeping(&step, &rider, rest);
		}

		// the world turn from Yaw(0) to Yaw(90) takes +z to -x (the carrier's own forward, its third row, -sin 0 cos)
		Check(abs(rider.vx + 124) <= 1 && abs(rider.vz) <= 1, "a rider 124 mm out, turned a quarter in 0.15 degree steps, ends 124 mm out at the quarter: "
		      + std::to_string(rider.vx) + ", " + std::to_string(rider.vz));

		// the same steps through AvPxRide_TurnPoint with two riders named, each 124 out, their turns taken in turn, and every eighth frame turning
		// nothing (in the game about one frame in eight has no turn, and nothing is called for it): each keeps its own leftover through it all
		// (Dietrich's run 191214: a6ea34c1 forgot it after such a frame, and the rider drifted out to 133 and ahead of the turn)
		VECTORCH named = At(0, 0, 124), other = At(0, 0, 124);
		int const someone = 0, someoneElse = 0;

		for (int k = 1; k <= 600; k++)
		{
			AvPxRideStep step;

			step.move = At(0, 0, 0);
			step.pivot = At(0, 0, 0);
			step.from = Yaw(0.15 * (k - 1));
			step.to = Yaw(0.15 * k);
			AvPxRide_TurnPoint(&step, &named, &someone);
			AvPxRide_TurnPoint(&step, &other, &someoneElse);

			if (k % 8 == 0)
			{
				step.from = step.to;
				AvPxRide_TurnPoint(&step, &named, &someone);
			}
		}

		Check(named.vx == rider.vx && named.vz == rider.vz && other.vx == rider.vx && other.vz == rider.vz,
		      "and the same through AvPxRide_TurnPoint, two riders named and every eighth frame turning nothing: " + std::to_string(named.vx) + ", "
		      + std::to_string(named.vz) + " and " + std::to_string(other.vx) + ", " + std::to_string(other.vz));

		// THE CONTROL: rounding every step with nothing kept (as before the fix) leaves it where it was, so the rows above test the keeping
		VECTORCH plain = At(0, 0, 124);

		for (int k = 1; k <= 600; k++)
		{
			AvPxRideStep step;
			double none[3] = { 0.0, 0.0, 0.0 };

			step.move = At(0, 0, 0);
			step.pivot = At(0, 0, 0);
			step.from = Yaw(0.15 * (k - 1));
			step.to = Yaw(0.15 * k);
			AvPxRide_TurnPointKeeping(&step, &plain, none);
		}

		Check(abs(plain.vx + 124) > 10, "the control: with nothing kept, the same rider never gets round: " + std::to_string(plain.vx) + ", " + std::to_string(plain.vz));
	}

	// A RIDER KEEPS ITS DISTANCE WHEN THE GAME'S MATRICES ARE A HAIR LONGER THAN ONE (Dietrich's run 193303: 520 out grew to 521.5 by 27 degrees): the
	// turn between two of them would carry their extra length into the rider every step, so each is first made an exact turn
	{
		VECTORCH outer = At(0, 0, 520);
		double rest[3] = { 0.0, 0.0, 0.0 };

		for (int k = 1; k <= 600; k++)
		{
			AvPxRideStep step;

			step.move = At(0, 0, 0);
			step.pivot = At(0, 0, 0);
			step.from = Yaw(0.15 * (k - 1), 1.00002);
			step.to = Yaw(0.15 * k, 1.00002);
			AvPxRide_TurnPointKeeping(&step, &outer, rest);
		}

		double const distance = sqrt((double)outer.vx * outer.vx + (double)outer.vz * outer.vz);

		Check(fabs(distance - 520.0) <= 1.0, "a rider 520 out, turned a quarter by matrices 1.00002 long, is still 520 out: " + std::to_string(outer.vx) + ", "
		      + std::to_string(outer.vz));
	}

	// A RIDER FACES ROUND WITH THE CARRIER (the 18:09 run): a rider facing as the level does, on a carrier turning a quarter, faces as the carrier then does
	{
		AvPxRideStep step;
		MATRIXCH facing = level;
		EULER angles = {};

		step.move = At(0, 0, 0);
		step.pivot = At(0, 0, 0);
		step.from = level;
		step.to = quarter;
		AvPxRide_TurnFacing(&step, &angles, &facing);

		Check(abs(facing.mat31 - quarter.mat31) <= 2 && abs(facing.mat33 - quarter.mat33) <= 2 && abs(facing.mat13 - quarter.mat13) <= 2,
		      "a rider on a carrier turning a quarter faces as the carrier does, the same way round: forward " + std::to_string(facing.mat31) + ", "
		      + std::to_string(facing.mat33));

		MATRIXCH still = quarter;
		AvPxRideStep none;

		none.move = At(0, 0, 0);
		none.pivot = At(0, 0, 0);
		none.from = quarter;
		none.to = quarter;
		AvPxRide_TurnFacing(&none, &angles, &still);
		Check(!memcmp(&still, &quarter, sizeof(MATRIXCH)), "and a step with no turn leaves its facing exactly as it was");
	}

	printf("%d checks, %d failed\n", checks, checksFailed);
	return checksFailed ? 1 : 0;
}
