// water_level_read.h: THE LEVEL A PLACE READS FROM THE CARD'S WATER, as plain sums. Written 2026-12-23 for the AvP port (the rain and snow proof of concept).
//
// The card's shaders read the water's level at a place from the four cells round it (avpx/shaders/hlsl/snowPools.fxh ReadCardWaterTopWithin; its comments say why
// each rule is there): a pool on the place's own floor decides alone; else, with the place's own floor among the four, only pools no higher than it; else the
// reach, when the cell the place lies in has a ground; and where water runs off, no pool but the run's incline. That file is the one that draws. This one is THE
// SAME SUMS, line for line, for a test to run (tests/water_level_read_test.cpp): a rule proven only by reading it was drawn wrong three times in one day. Whoever
// changes one changes the other; the test holds the numbers they share and runs the cases each rule was written for.
// Nothing of the game is in here.

#ifndef WATER_LEVEL_READ_H
#define WATER_LEVEL_READ_H

#include <math.h>

float const kAvPxLevelPoolFrom = 40.0f, kAvPxLevelPoolWhole = 120.0f;   // mm: a cell holds a pool's water from the first, wholly at the second
float const kAvPxLevelPoolUnder = 3000.0f;                               // mm: the ground's corners' reach
float const kAvPxLevelPoolOwn = 250.0f;                                  // mm: "the place's own floor": whole this near, none by twice
float const kAvPxLevelSkimFrom = 100.0f, kAvPxLevelSkimWhole = 300.0f;   // mm: running water rides over the steps under it from the first, wholly by the second
float const kAvPxLevelRunWater = 0.5f;                                   // mm: a cell holding less gives nothing to a run's incline

// One of the four cells round a place: its share of the place (the four add up to 1), its water (mm), its ground (y, mm, y grows down), whether it has a ground on
// the sheet, and whether a pool may stand in it (false: its water runs off)
struct AvPxLevelCell
{
	float across, depth, ground;
	bool hasGround, stands;
};

inline float AvPxLevel_Saturate(float v)
{
	return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v);
}

inline float AvPxLevel_Smoothstep(float from, float to, float v)
{
	float const t = AvPxLevel_Saturate((v - from) / (to - from));
	return t * t * (3.0f - 2.0f * t);
}

// The level at a place whose floor is at floorY, from its four cells (in the order the shader reads them: the low cell, then +x, +z, both). liesIn: which of the
// four the place lies in (0 to 3; any other number: none has a ground). reach: how far under a cell's ground the place may lie and still take its level when
// nothing nearer says one. *pooled: over 0 when there is a level. Gives back the surface's y; the place's own y when there is none
inline float AvPxLevel_Read(AvPxLevelCell const cells[4], int liesIn, float floorY, float reach, float *pooled)
{
	float holdsAPool[4], onItsOwnFloor[4], noHigherThanIt[4], withinTheReach[4], nearFloor[4];
	float sumOwn = 0.0f, sumHolds = 0.0f, itsOwnFloorIsHere = 0.0f;

	for (int i = 0; i < 4; i++)
	{
		float const own = cells[i].hasGround ? 1.0f : 0.0f, stands = cells[i].stands ? 1.0f : 0.0f;
		float const under = floorY - cells[i].ground > 0.0f ? floorY - cells[i].ground : 0.0f;
		float const nearItsFloor = AvPxLevel_Saturate(2.0f - fabsf(floorY - cells[i].ground) / kAvPxLevelPoolOwn);

		nearFloor[i] = nearItsFloor;
		holdsAPool[i] = cells[i].across * own * stands * AvPxLevel_Smoothstep(kAvPxLevelPoolFrom, kAvPxLevelPoolWhole, cells[i].depth);
		onItsOwnFloor[i] = holdsAPool[i] * nearItsFloor;
		noHigherThanIt[i] = holdsAPool[i] * AvPxLevel_Saturate(2.0f - under / kAvPxLevelPoolOwn);
		withinTheReach[i] = holdsAPool[i] * AvPxLevel_Saturate(2.0f - under / (reach > 1.0f ? reach : 1.0f));
		itsOwnFloorIsHere += cells[i].across * own * nearItsFloor;
		sumOwn += onItsOwnFloor[i];
		sumHolds += holdsAPool[i];
	}

	float const itsCellHasAGround = (liesIn >= 0 && liesIn < 4 && cells[liesIn].hasGround) ? 1.0f : 0.0f;
	float weightSum = 0.0f, weightedTop = 0.0f;

	for (int i = 0; i < 4; i++)
	{
		float const weight = sumOwn > 0.0001f ? onItsOwnFloor[i] : (itsOwnFloorIsHere > 0.0001f ? noHigherThanIt[i] : withinTheReach[i] * itsCellHasAGround);

		weightSum += weight;
		weightedTop += weight * (cells[i].ground - cells[i].depth);
	}

	float const top = weightSum > 0.0001f ? weightedTop / weightSum : floorY;

	// the run's incline
	float wetSum = 0.0f, runs = 0.0f, lineGround = 0.0f, lineDepth = 0.0f, runsOnItsFloor = 0.0f;

	for (int i = 0; i < 4; i++)
	{
		float const wet = cells[i].across * (cells[i].hasGround ? 1.0f : 0.0f) * (cells[i].depth >= kAvPxLevelRunWater ? 1.0f : 0.0f);

		wetSum += wet;
		runs += wet * (cells[i].stands ? 0.0f : 1.0f);
		runsOnItsFloor += wet * (cells[i].stands ? 0.0f : 1.0f) * nearFloor[i];
		lineGround += wet * cells[i].ground;
		lineDepth += wet * cells[i].depth;
	}

	float const wetOver = wetSum > 0.000001f ? wetSum : 0.000001f;

	lineGround /= wetOver;
	lineDepth /= wetOver;

	float const nearTheLine = AvPxLevel_Saturate(2.0f - fabsf(floorY - lineGround) / kAvPxLevelPoolOwn);
	float const over = floorY - (lineGround - lineDepth);
	float const inclineLift = (over > 0.0f ? over : 0.0f) * AvPxLevel_Smoothstep(kAvPxLevelSkimFrom, kAvPxLevelSkimWhole, lineDepth) * nearTheLine;
	float const levelLift = (floorY - top > 0.0f ? floorY - top : 0.0f) * AvPxLevel_Saturate(weightSum * 64.0f);
	float const shareOver = sumHolds + runsOnItsFloor > 0.000001f ? sumHolds + runsOnItsFloor : 0.000001f;
	float const poolsShare = sumOwn > 0.0001f ? AvPxLevel_Saturate(sumOwn / shareOver) : 0.0f;
	float const itsOwnLevel = sumOwn > 0.0001f ? levelLift : 0.0f, anothersLevel = sumOwn > 0.0001f ? 0.0f : levelLift;
	float const between = inclineLift + (itsOwnLevel - inclineLift) * poolsShare;
	float const lift = anothersLevel > between ? anothersLevel : between;
	bool const rides = runs > 0.0001f && fabsf(lift - levelLift) > 0.001f;

	*pooled = rides ? 1.0f : weightSum;
	return rides ? floorY - lift : top;
}

// What a ground corner is lifted by for the level (snowPools.fxh WaterGroundLift's pool part, with nothing covering it)
inline float AvPxLevel_Lift(AvPxLevelCell const cells[4], int liesIn, float floorY)
{
	float pooled = 0.0f;
	float const top = AvPxLevel_Read(cells, liesIn, floorY, kAvPxLevelPoolUnder, &pooled);

	return (floorY - top > 0.0f ? floorY - top : 0.0f) * AvPxLevel_Saturate(pooled * 64.0f);
}

// WHETHER WATER RUNS OFF A CELL (snowCardRead.psh's second number, 0 when this is true): some neighbour the table gives it has its SURFACE under this cell's GROUND
// (the flux's own test for a step the pool below has not drowned, snowCardFlux.psh). groundY and each neighbour's ground and depth in mm, y grows down
inline bool AvPxLevel_RunsOffTo(float groundY, float neighbourGround, float neighbourDepth)
{
	return neighbourGround - neighbourDepth > groundY;
}

#endif
