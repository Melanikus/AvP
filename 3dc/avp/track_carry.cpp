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

bool TrackCarry_AboardInTheAir(bool airborne, bool aboveFloor, int64_t trackTime)
{
	if (!airborne || !aboveFloor)
	{
		return false;
	}

	// only in the track's first second (riders placed aboard as the level loads drop onto it); anyone else in the air keeps his own motion
	return trackTime >= 0 && trackTime < kTrackCarryStartTime;
}

// A velocity made at most kTrackCarryMostSpeed long, its way kept. The parts come in 64 bits, as a level's track can make them large;
// the length is worked out in double, and the scaled parts are cut toward zero, so the result is never longer than the cap
static void CapSpeed(int64_t const v[3], int32_t out[3])
{
	double const length = sqrt((double)v[0] * v[0] + (double)v[1] * v[1] + (double)v[2] * v[2]);
	double const scale = length > kTrackCarryMostSpeed ? kTrackCarryMostSpeed / length : 1.0;

	for (int k = 0; k < 3; k++)
	{
		out[k] = (int32_t)((double)v[k] * scale);
	}
}

bool TrackCarry_Velocity(int32_t const carry[3], int frameTime, int32_t velocity[3])
{
	if (frameTime <= 0)
	{
		velocity[0] = velocity[1] = velocity[2] = 0;
		return false;
	}

	// units this frame over the frame's time: units a second
	int64_t const v[3] = { (int64_t)carry[0] * 65536 / frameTime, (int64_t)carry[1] * 65536 / frameTime, (int64_t)carry[2] * 65536 / frameTime };

	CapSpeed(v, velocity);
	return true;
}

void TrackCarry_Kick(int32_t const last[3], int32_t const now[3], bool motion, int32_t kick[3])
{
	if (!motion)
	{
		kick[0] = kick[1] = kick[2] = 0;
		return;
	}

	// the velocity he had with the track, less the one it has now: what he keeps going with, as the track changes under him
	int64_t const change[3] = { (int64_t)last[0] - now[0], (int64_t)last[1] - now[1], (int64_t)last[2] - now[2] };

	CapSpeed(change, kick);
}

void TrackCarry_FloorKick(int32_t const kick[3], int32_t const floorNormal[3], int32_t out[3])
{
	// how far the kick goes along the floor's normal, times the normal's length: above 0 it lifts him off the floor, below 0 it drives him
	// into it. In double: the products can pass 32 bits, and a normal of any length is divided out exactly
	double const along = (double)kick[0] * floorNormal[0] + (double)kick[1] * floorNormal[1] + (double)kick[2] * floorNormal[2];
	double const normalSquared = (double)floorNormal[0] * floorNormal[0] + (double)floorNormal[1] * floorNormal[1] +
		(double)floorNormal[2] * floorNormal[2];
	int64_t v[3];

	for (int k = 0; k < 3; k++)
	{
		// off the floor (or along it), or no normal at all: all of it; into it: the part along the normal taken out, over its length squared
		v[k] = along < 0.0 && normalSquared > 0.0 ? kick[k] - (int64_t)(along / normalSquared * floorNormal[k]) : kick[k];
	}

	CapSpeed(v, out);
}

TrackCarryHandover TrackCarry_Handover(bool standing, bool stoodLastFrame, bool flying, int64_t sinceTakeoff, bool motion)
{
	if (standing && stoodLastFrame)
	{
		// standing on all along: the change of the track's velocity at him, on a frame of motion
		return motion ? TrackCarryHandover::Kick : TrackCarryHandover::None;
	}

	if (standing)
	{
		// back on its floor: a landing after a takeoff from it within a jump's time; otherwise his first carried frame, nothing handed
		return flying && sinceTakeoff >= 0 && sinceTakeoff <= kTrackCarryAboardTime ? TrackCarryHandover::Land : TrackCarryHandover::None;
	}

	// off its floor: a takeoff if he stood on it last frame
	return stoodLastFrame ? TrackCarryHandover::TakeOff : TrackCarryHandover::None;
}

TrackCarryOutcome TrackCarry_IfDead(TrackCarryOutcome outcome, bool dead)
{
	// a body is never pushed or crushed: the track goes through it
	if (dead && (outcome == TrackCarryOutcome::Pushed || outcome == TrackCarryOutcome::Crushed))
	{
		return TrackCarryOutcome::Clipped;
	}

	return outcome;
}

bool TrackCarry_Dead(bool gameSaysDead, bool dyingXenoborg, bool dyingFacehugger)
{
	return gameSaysDead || dyingXenoborg || dyingFacehugger;
}

bool TrackCarry_StepHappens(TrackCarryOutcome outcomes[], int count)
{
	bool crushed = false;

	if (!outcomes || count <= 0)
	{
		return true;
	}

	for (int i = 0; i < count; i++)
	{
		crushed = crushed || outcomes[i] == TrackCarryOutcome::Crushed;
	}

	if (!crushed)
	{
		return true;
	}

	// the track holds: whatever would have moved with this step stays where it is
	for (int i = 0; i < count; i++)
	{
		if (outcomes[i] == TrackCarryOutcome::Carried || outcomes[i] == TrackCarryOutcome::Pushed || outcomes[i] == TrackCarryOutcome::Stayed)
		{
			outcomes[i] = TrackCarryOutcome::Held;
		}
	}

	return false;
}

bool TrackCarry_IsSolid(bool movingThing, bool living, bool carriedWithHim, bool insideVehicle)
{
	// the level, a prop, a parked vehicle; or a living body inside the vehicle, not moving with him
	return !movingThing || (living && !carriedWithHim && insideVehicle);
}

bool TrackCarry_CreaturePins(bool pusherLiving, bool riderLiving, bool riderOfThisVehicle, bool vehicleWallInReach)
{
	return pusherLiving && riderLiving && riderOfThisVehicle && vehicleWallInReach;
}

bool TrackCarry_MovesWithHim(bool carriedThisStep, bool flyingFromThisVehicle, int64_t sinceTakeoff, bool insideItsBox)
{
	// carried this step; or flying since it left this vehicle's floor, no longer ago than a jump may last, and still inside its box
	return carriedThisStep || (flyingFromThisVehicle && sinceTakeoff >= 0 && sinceTakeoff <= kTrackCarryAboardTime && insideItsBox);
}

bool TrackCarry_InsideTurnedBox(int32_t const point[3], int32_t const localMin[3], int32_t const localMax[3], int32_t const turn[9],
	int32_t const at[3])
{
	// its offset from the box's place, in 64 bits (two places far apart can't overflow)
	int64_t const offset[3] = { (int64_t)point[0] - at[0], (int64_t)point[1] - at[1], (int64_t)point[2] - at[2] };

	for (int axis = 0; axis < 3; axis++)
	{
		// how far along the shape's own axis: the offset onto that axis's row, 65536 long (the rows are at right angles, so this undoes the turn)
		int64_t const along = (offset[0] * turn[axis * 3] + offset[1] * turn[axis * 3 + 1] + offset[2] * turn[axis * 3 + 2]) / 65536;

		if (along < localMin[axis] || along > localMax[axis])
		{
			return false;
		}
	}

	return true;
}

bool TrackCarry_FloorLeaves(int32_t const last[3], int32_t const now[3], int32_t const floorNormal[3], int gravityAlongNormal)
{
	// how much the floor's speed up along its normal fell this frame: (last - now) onto the normal, over its length (in double: any length,
	// and products past 32 bits)
	double const normalSquared = (double)floorNormal[0] * floorNormal[0] + (double)floorNormal[1] * floorNormal[1] +
		(double)floorNormal[2] * floorNormal[2];

	if (!(normalSquared > 0.0))
	{
		return false;
	}

	double const fell = ((double)(last[0] - (double)now[0]) * floorNormal[0] + ((double)last[1] - now[1]) * floorNormal[1] +
		((double)last[2] - now[2]) * floorNormal[2]) / sqrt(normalSquared);

	// more than gravity can make him follow in the frame: the floor goes from under him
	return fell > (double)gravityAlongNormal;
}

bool TrackCarry_Stands(int height, bool floorLeftHim)
{
	return height >= -kTrackCarryRiderProbeMm && height <= (floorLeftHim ? kTrackCarryTouchMm : kTrackCarryRiderProbeMm);
}

int TrackCarry_RestLift(int32_t const cornerHeights[4])
{
	int32_t const lowest = TrackCarry_LowestCorner(cornerHeights);

	// resting on it or above: nothing; deeper than any box sinks on a floor: not his deck, never a teleport
	if (lowest >= 0 || lowest < -kTrackCarryRestMostMm)
	{
		return 0;
	}

	return -lowest;
}

int TrackCarry_LowestCorner(int32_t const cornerHeights[4])
{
	int32_t lowest = cornerHeights[0];

	for (int c = 1; c < 4; c++)
	{
		lowest = cornerHeights[c] < lowest ? cornerHeights[c] : lowest;
	}

	return lowest;
}

bool TrackCarry_StaysInLevel(bool insideAfter)
{
	return insideAfter;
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
