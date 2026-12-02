// See track_carry.h. Written 2026-12-02 by Melanikus (Dietrich) for the AvP port.

#include "track_carry.h"

#include <math.h>

TrackCarryOutcome TrackCarry_Decide(bool met, bool standing, bool room, bool floorComes)
{
	if (met)
	{
		return room ? TrackCarryOutcome::Pushed : TrackCarryOutcome::Crushed;
	}

	if (standing)
	{
		if (room)
		{
			return TrackCarryOutcome::Carried;
		}

		// no room: its own floor rising into it (a ceiling above) crushes it; a track only sliding from under it leaves it be
		return floorComes ? TrackCarryOutcome::Crushed : TrackCarryOutcome::Stayed;
	}

	return TrackCarryOutcome::Untouched;
}

bool TrackCarry_Rise(int32_t const move[3], int32_t const floorNormal[3], int32_t rise[3])
{
	// in double: the products of two whole numbers this size can pass 32 bits, and a normal of any length is divided out exactly
	double const normalSquared = (double)floorNormal[0] * floorNormal[0] + (double)floorNormal[1] * floorNormal[1] +
		(double)floorNormal[2] * floorNormal[2];
	double const along = (double)move[0] * floorNormal[0] + (double)move[1] * floorNormal[1] + (double)move[2] * floorNormal[2];

	rise[0] = rise[1] = rise[2] = 0;

	// no normal, or a move that isn't up off the floor: nothing (a number that isn't one fails both tests)
	if (!(normalSquared > 0.0) || !(along > 0.0))
	{
		return false;
	}

	// the move's part along the normal, cut back to the move's own length if rounding ever made it longer
	double part[3];
	double partSquared = 0.0, moveSquared = 0.0;

	for (int k = 0; k < 3; k++)
	{
		part[k] = along / normalSquared * floorNormal[k];
		partSquared += part[k] * part[k];
		moveSquared += (double)move[k] * move[k];
	}

	double const scale = partSquared > moveSquared ? sqrt(moveSquared / partSquared) : 1.0;

	for (int k = 0; k < 3; k++)
	{
		rise[k] = (int32_t)(part[k] * scale);   // toward zero: never longer
	}

	return rise[0] != 0 || rise[1] != 0 || rise[2] != 0;
}

void TrackCarry_Push(int32_t const direction[3], int distanceLeft, int distanceToHit, int granularity, int32_t push[3])
{
	push[0] = push[1] = push[2] = 0;

	if (distanceToHit < 0 || distanceToHit > distanceLeft || granularity < 0)
	{
		return;
	}

	// at most the longest swept move and the granularity, so the products below stay far inside 64 bits
	int64_t const length = (int64_t)distanceLeft - distanceToHit + granularity;

	for (int k = 0; k < 3; k++)
	{
		push[k] = (int32_t)((int64_t)direction[k] * length / 65536);
	}
}

bool TrackCarry_AboardInTheAir(bool airborne, bool aboveFloor, int64_t sinceStood, int64_t trackTime)
{
	if (!airborne || !aboveFloor)
	{
		return false;
	}

	// it stood on the track within a jump's time, or the track is in its first second (riders placed aboard as the level loads)
	return (sinceStood >= 0 && sinceStood <= kTrackCarryAboardTime) || (trackTime >= 0 && trackTime < kTrackCarryStartTime);
}

int TrackCarry_CrushScale(int normalFrameTime)
{
	if (normalFrameTime <= 0)
	{
		return 0;
	}

	int const frame = normalFrameTime > 65536 ? 65536 : normalFrameTime;   // the game caps a frame at a quarter of a second (io.cpp); this at a whole one

	return kTrackCarryCrushPerSecond * frame;
}
