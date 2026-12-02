// See track_carry.h. Written 2026-12-02 by Melanikus (Dietrich) for the AvP port.

#include "track_carry.h"

bool TrackCarry_IsJump(int64_t dx, int64_t dy, int64_t dz)
{
	// Each part of a level's move fits in 32 bits, so its square fits in 63, but three of them may not: each is compared on its own first, and
	// the sum is made only of parts already known to be short
	int64_t const most = kTrackCarryMostStepMm;

	if (dx > most || dx < -most || dy > most || dy < -most || dz > most || dz < -most)
	{
		return true;
	}

	return dx * dx + dy * dy + dz * dz > most * most;
}

TrackCarryOutcome TrackCarry_Decide(bool met, bool standing, bool room)
{
	if (met)
	{
		return room ? TrackCarryOutcome::Pushed : TrackCarryOutcome::Crushed;
	}

	if (standing)
	{
		return room ? TrackCarryOutcome::Carried : TrackCarryOutcome::Stayed;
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

int TrackCarry_CrushScale(int normalFrameTime)
{
	if (normalFrameTime <= 0)
	{
		return 0;
	}

	int const frame = normalFrameTime > 65536 ? 65536 : normalFrameTime;   // the game caps a frame at a quarter of a second (io.cpp); this at a whole one

	return kTrackCarryCrushPerSecond * frame;
}
