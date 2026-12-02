// See track_carry.h. Written 2026-12-02 by Melanikus (Dietrich) for the AvP port.

#include "track_carry.h"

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

bool TrackCarry_Velocity(int32_t const carry[3], int frameTime, int32_t velocity[3])
{
	(void)carry; (void)frameTime; // RED: not yet
	velocity[0] = velocity[1] = velocity[2] = 0;
	return false;
}

void TrackCarry_Kick(int32_t const last[3], int32_t const now[3], bool motion, int32_t kick[3])
{
	(void)last; (void)now; (void)motion; // RED: not yet
	kick[0] = kick[1] = kick[2] = 0;
}

void TrackCarry_FloorCarry(int32_t const carry[3], int32_t const floorNormal[3], int32_t out[3])
{
	(void)floorNormal; // RED: not yet
	out[0] = carry[0];
	out[1] = carry[1];
	out[2] = carry[2];
}

bool TrackCarry_StaysInLevel(bool insideAfter)
{
	(void)insideAfter; // RED: not yet
	return true;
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
