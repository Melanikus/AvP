// water_rings.cpp: when something makes rings on the water (water_rings.h). Added 2026-12-05 for the AvP port.

#include "water_rings.h"

bool WaterRings_MovedThrough(DYNAMICSBLOCK const *dynPtr, int radius, int minX, int maxX, int minZ, int maxZ, int averageY)
{
	VECTORCH const &now = dynPtr->Position;
	VECTORCH const &was = dynPtr->PrevPosition;

	// a thing that hasn't moved this frame makes no rings
	if (now.vx == was.vx && now.vy == was.vy && now.vz == was.vz)
	{
		return false;
	}

	// UP AND DOWN: the ball, from where it was to where it is, reaches across the surface's height. Each of the three tests is stock's, the one
	// way when it moved one way and the other way when it moved the other. Every place and its radius are added in 64 bits (2026-12-06, Tao 3):
	// in 32, a place near the edge of the numbers plus its radius would wrap round to the far side and miss the water
	bool overlapInY = false;

	if (now.vy > was.vy)
	{
		overlapInY = (long long)now.vy + radius > averageY && (long long)was.vy - radius < averageY;
	}
	else
	{
		overlapInY = (long long)was.vy + radius > averageY && (long long)now.vy - radius < averageY;
	}

	if (!overlapInY)
	{
		return false;
	}

	// ACROSS, in x: the swept ball meets the water's rectangle
	bool overlapInX = false;

	if (now.vx > was.vx)
	{
		overlapInX = (long long)now.vx + radius > minX && (long long)was.vx - radius < maxX;
	}
	else
	{
		overlapInX = (long long)was.vx + radius > minX && (long long)now.vx - radius < maxX;
	}

	if (!overlapInX)
	{
		return false;
	}

	// and in z
	bool overlapInZ = false;

	if (now.vz > was.vz)
	{
		overlapInZ = (long long)now.vz + radius > minZ && (long long)was.vz - radius < maxZ;
	}
	else
	{
		overlapInZ = (long long)was.vz + radius > minZ && (long long)now.vz - radius < maxZ;
	}

	return overlapInZ;
}

void WaterRings_StaticFrameBegins(DYNAMICSBLOCK *dynPtr)
{
	if (dynPtr && dynPtr->IsStatic)
	{
		dynPtr->PrevPosition = dynPtr->Position;
	}
}

// A RING A METRE (water_rings.h): where each thing last rang
namespace
{
	struct LastRing
	{
		DYNAMICSBLOCK const *thing;    // whose place this is; null: a free place
		int x, z;                      // where it last rang
		unsigned long long when;       // the rings counted when it last rang: the smallest is the one that rang longest ago
	};

	LastRing lastRings[kWaterRingsMostThings];
	unsigned long long ringsCounted = 0;   // 64 bits: a ring a frame for every place would take millions of years to wrap
}

void WaterRings_Forget(void)
{
	for (LastRing &place : lastRings)
	{
		place.thing = nullptr;
		place.x = 0;
		place.z = 0;
		place.when = 0;
	}

	ringsCounted = 0;
}

void WaterRings_ForgetThing(DYNAMICSBLOCK const *dynPtr)
{
	if (!dynPtr)
	{
		return;
	}

	// its place, if it has one, becomes a free place; every other thing's stays as it was
	for (LastRing &place : lastRings)
	{
		if (place.thing == dynPtr)
		{
			place.thing = nullptr;
			place.x = 0;
			place.z = 0;
			place.when = 0;
		}
	}
}

// Does a ball at height y reach across the surface at averageY: past it, not just to it, as WaterRings_MovedThrough tests it. In 64 bits, so a
// place at the edge of the numbers can't wrap round
static bool ReachesAcross(int y, int radius, int averageY)
{
	return (long long)y + radius > averageY && (long long)y - radius < averageY;
}

bool WaterRings_RingNow(DYNAMICSBLOCK const *dynPtr, int radius, int averageY)
{
	if (!dynPtr)
	{
		return true;
	}

	VECTORCH const &now = dynPtr->Position;

	// a splash: its ball came into the surface this frame, or left it
	bool const splash = ReachesAcross(dynPtr->PrevPosition.vy, radius, averageY) != ReachesAcross(now.vy, radius, averageY);

	// its place in the table; or a free one; or, the table full, the place of the thing that rang longest ago
	LastRing *mine = nullptr, *empty = nullptr, *oldest = nullptr;

	for (LastRing &place : lastRings)
	{
		if (place.thing == dynPtr)
		{
			mine = &place;
			break;
		}

		if (!place.thing)
		{
			empty = empty ? empty : &place;
		}
		else if (!oldest || place.when < oldest->when)
		{
			oldest = &place;
		}
	}

	// a metre from its last ring, across the water. The differences in 64 bits (two places at the edges of the numbers can be 2^32 apart), and
	// squared only when both are under a metre, so the sum stays small
	bool farEnough = true;

	if (mine)
	{
		long long const dx = (long long)now.vx - mine->x;
		long long const dz = (long long)now.vz - mine->z;
		bool const withinSquare = dx > -kWaterRingsEvery && dx < kWaterRingsEvery && dz > -kWaterRingsEvery && dz < kWaterRingsEvery;

		farEnough = !withinSquare || dx * dx + dz * dz >= (long long)kWaterRingsEvery * kWaterRingsEvery;
	}

	if (!splash && !farEnough)
	{
		return false;
	}

	LastRing *const place = mine ? mine : (empty ? empty : oldest);

	place->thing = dynPtr;
	place->x = now.vx;
	place->z = now.vz;
	place->when = ++ringsCounted;
	return true;
}
