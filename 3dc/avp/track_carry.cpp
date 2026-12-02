// See track_carry.h. Written 2026-12-02 by Melanikus (Dietrich) for the AvP port.

#include "track_carry.h"

bool TrackCarry_IsJump(int64_t dx, int64_t dy, int64_t dz)
{
	(void)dx;
	(void)dy;
	(void)dz;
	return false;
}

TrackCarryOutcome TrackCarry_Decide(bool met, bool standing, bool room)
{
	(void)met;
	(void)standing;
	(void)room;
	return TrackCarryOutcome::Untouched;
}

void TrackCarry_Push(int32_t const direction[3], int distanceLeft, int distanceToHit, int granularity, int32_t push[3])
{
	(void)direction;
	(void)distanceLeft;
	(void)distanceToHit;
	(void)granularity;
	push[0] = push[1] = push[2] = 0;
}

int TrackCarry_CrushScale(int normalFrameTime)
{
	(void)normalFrameTime;
	return 0;
}
