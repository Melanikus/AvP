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
float const kAvPxLevelRunReach = 1500.0f, kAvPxLevelRunPast = 2000.0f;   // mm (ours): a cell whose ground lies further than the first off the place's floor counts less for the place's run, and from the second not at all

// One of the four cells round a place: its share of the place (the four add up to 1), its water (mm), its ground (y, mm, y grows down), whether it has a ground on
// the sheet, and how much a pool may stand in it: 1 it may, 0 its water runs off, between the two while the pool below is rising past its ground (the read
// picture's second number, AvPxLevel_Stands below); and whether it is A GHOST: on the second sheet, the copy of the first sheet's cell across a way in (THE JOIN,
// below): no ground of this sheet, but the other sheet's ground, water and second number, so the two sheets' surfaces can be one
struct AvPxLevelCell
{
	float across, depth, ground;
	bool hasGround;
	float stands;
	bool ghost;
	float flowX, flowZ;   // the cell's net outflow in the last step along x and along z, mm of depth (the flow picture's two numbers: snowCardFlow.psh; a ghost's are the first sheet's)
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

// THE JOIN OF THE TWO SHEETS (snowPools.fxh AcrossAtAJoin says why; the same sums). The four cells' shares of a place that lies a fraction (fx, fz) of the way
// between their middles (the low cell at 0 0, then +x, +z, both), changed where a GHOST is among them: every cell that is no ghost keeps only a share of its
// share, 0 while the place lies on the ghost's own square (half a cell round its middle), whole from half a cell off it, evenly between; the ghosts keep
// theirs. nearness[i]: how much ghost i lies on the place's own floor, 0 to 1 (the reader's own gate): a ghost on another floor takes nothing from the others
inline void AvPxLevel_AtAJoin(AvPxLevelCell cells[4], float fx, float fz, float const nearness[4])
{
	float own = 1.0f;

	for (int i = 0; i < 4; i++)
	{
		if (cells[i].ghost)
		{
			float const dx = fabsf(fx - (float)(i & 1)) - 0.5f, dz = fabsf(fz - (float)(i >> 1)) - 0.5f;
			float const away = AvPxLevel_Saturate(2.0f * (dx > dz ? (dx > 0.0f ? dx : 0.0f) : (dz > 0.0f ? dz : 0.0f)));
			float const each = 1.0f + (away - 1.0f) * AvPxLevel_Saturate(nearness[i]);

			own = each < own ? each : own;
		}
	}

	for (int i = 0; i < 4; i++)
	{
		cells[i].across *= cells[i].ghost ? 1.0f : own;
	}
}

// The level at a place whose floor is at floorY, from its four cells (in the order the shader reads them: the low cell, then +x, +z, both). liesIn: which of the
// four the place lies in (0 to 3; any other number: none has a ground). reach: how far under a cell's ground the place may lie and still take its level when
// nothing nearer says one. *pooled: over 0 when there is a level. Gives back the surface's y; the place's own y when there is none
inline float AvPxLevel_Read(AvPxLevelCell const cells[4], int liesIn, float floorY, float reach, float *pooled)
{
	float holdsAPool[4], onItsOwnFloor[4], noHigherThanIt[4], withinTheReach[4], nearFloor[4];
	float sumOwn = 0.0f, itsOwnFloorIsHere = 0.0f, standsOnItsFloor = 0.0f;

	for (int i = 0; i < 4; i++)
	{
		float const own = (cells[i].hasGround || cells[i].ghost) ? 1.0f : 0.0f, stands = AvPxLevel_Saturate(cells[i].stands);
		float const under = floorY - cells[i].ground > 0.0f ? floorY - cells[i].ground : 0.0f;
		float const nearItsFloor = AvPxLevel_Saturate(2.0f - fabsf(floorY - cells[i].ground) / kAvPxLevelPoolOwn);

		nearFloor[i] = nearItsFloor;
		holdsAPool[i] = cells[i].across * own * stands * AvPxLevel_Smoothstep(kAvPxLevelPoolFrom, kAvPxLevelPoolWhole, cells[i].depth);
		onItsOwnFloor[i] = holdsAPool[i] * nearItsFloor;
		noHigherThanIt[i] = holdsAPool[i] * AvPxLevel_Saturate(2.0f - under / kAvPxLevelPoolOwn);
		withinTheReach[i] = holdsAPool[i] * AvPxLevel_Saturate(2.0f - under / (reach > 1.0f ? reach : 1.0f));
		itsOwnFloorIsHere += cells[i].across * own * nearItsFloor;
		sumOwn += onItsOwnFloor[i];
		standsOnItsFloor += cells[i].across * own * stands * nearItsFloor;
	}

	float const itsCellHasAGround = (liesIn >= 0 && liesIn < 4 && (cells[liesIn].hasGround || cells[liesIn].ghost)) ? 1.0f : 0.0f;
	float weightSum = 0.0f, weightedTop = 0.0f;

	for (int i = 0; i < 4; i++)
	{
		float const weight = sumOwn > 0.0001f ? onItsOwnFloor[i] : (itsOwnFloorIsHere > 0.0001f ? noHigherThanIt[i] : withinTheReach[i] * itsCellHasAGround);

		weightSum += weight;
		weightedTop += weight * (cells[i].ground - cells[i].depth);
	}

	float const top = weightSum > 0.0001f ? weightedTop / weightSum : floorY;

	// the run's incline
	float wetSum = 0.0f, runs = 0.0f, lineGround = 0.0f, lineDepth = 0.0f, runsOnItsFloor = 0.0f, runDepth = 0.0f, poolHereSum = 0.0f, poolHereOnFloor = 0.0f;

	for (int i = 0; i < 4; i++)
	{
		// (only cells within the run's reach of the place's floor: a roof's own cell, wet in any rain and metres over the yard beside it, is not of the yard's run.
		// A stair as steep as 45 degrees has its next cell a metre off and a tread 200 over the line 1.2 m: within it)
		float const wet = cells[i].across * ((cells[i].hasGround || cells[i].ghost) ? 1.0f : 0.0f) * (cells[i].depth >= kAvPxLevelRunWater ? 1.0f : 0.0f)
			* AvPxLevel_Saturate((kAvPxLevelRunPast - fabsf(floorY - cells[i].ground)) / (kAvPxLevelRunPast - kAvPxLevelRunReach));

		wetSum += wet;
		runs += wet * (1.0f - AvPxLevel_Saturate(cells[i].stands));
		runsOnItsFloor += wet * (1.0f - AvPxLevel_Saturate(cells[i].stands)) * nearFloor[i];
		runDepth += wet * (1.0f - AvPxLevel_Saturate(cells[i].stands)) * cells[i].depth;

		float const poolHere = cells[i].across * ((cells[i].hasGround || cells[i].ghost) ? 1.0f : 0.0f) * AvPxLevel_Saturate(cells[i].stands) * (cells[i].depth >= kAvPxLevelPoolFrom ? 1.0f : 0.0f);

		poolHereSum += poolHere;
		poolHereOnFloor += poolHere * nearFloor[i];
		lineGround += wet * cells[i].ground;
		lineDepth += wet * cells[i].depth;
	}

	float const wetOver = wetSum > 0.000001f ? wetSum : 0.000001f;

	lineGround /= wetOver;
	lineDepth /= wetOver;

	float const nearTheLine = AvPxLevel_Saturate(2.0f - fabsf(floorY - lineGround) / kAvPxLevelPoolOwn);
	float const over = floorY - (lineGround - lineDepth);
	// (the share by depth is by the RUN's own depth: how deep the running water is says whether it rides over its steps; a pool standing beside it says nothing of that)
	float const inclineLift = (over > 0.0f ? over : 0.0f) * AvPxLevel_Smoothstep(kAvPxLevelSkimFrom, kAvPxLevelSkimWhole, runDepth / (runs > 0.000001f ? runs : 0.000001f)) * nearTheLine;
	float const levelLift = (floorY - top > 0.0f ? floorY - top : 0.0f) * AvPxLevel_Saturate(weightSum * 64.0f);
	float const shareOver = poolHereSum + runsOnItsFloor > 0.000001f ? poolHereSum + runsOnItsFloor : 0.000001f;
	float const poolsShare = sumOwn > 0.0001f ? AvPxLevel_Saturate(poolHereOnFloor / shareOver) : 0.0f;
	float const poolComesIn = AvPxLevel_Saturate(64.0f * sumOwn / (standsOnItsFloor > 0.000001f ? standsOnItsFloor : 0.000001f));
	float const itsOwnLevel = sumOwn > 0.0001f ? (floorY - top > 0.0f ? floorY - top : 0.0f) * poolComesIn : 0.0f, anothersLevel = sumOwn > 0.0001f ? 0.0f : levelLift;
	float const between = inclineLift + (itsOwnLevel - inclineLift) * poolsShare;
	float const lift = anothersLevel > between ? anothersLevel : between;
	bool const rides = runs > 0.0001f && fabsf(lift - levelLift) > 0.001f;

	*pooled = rides ? 1.0f : weightSum;
	return rides ? floorY - lift : top;
}

// The same for a place a fraction (fx, fz) of the way between the four cells' middles, as the shader reads it: the shares are the place's own (the four cells'
// `across` are worked out here), THE JOIN is taken (a ghost by its nearness to the place's own floor), and the cell the place lies in is the nearest
inline float AvPxLevel_ReadAt(AvPxLevelCell const from[4], float fx, float fz, float floorY, float reach, float *pooled)
{
	AvPxLevelCell cells[4] = { from[0], from[1], from[2], from[3] };
	float nearness[4];

	for (int i = 0; i < 4; i++)
	{
		cells[i].across = ((i & 1) ? fx : 1.0f - fx) * ((i >> 1) ? fz : 1.0f - fz);
		nearness[i] = AvPxLevel_Saturate(2.0f - fabsf(floorY - cells[i].ground) / kAvPxLevelPoolOwn);
	}

	AvPxLevel_AtAJoin(cells, fx, fz, nearness);
	return AvPxLevel_Read(cells, (fx >= 0.5f ? 1 : 0) + (fz >= 0.5f ? 2 : 0), floorY, reach, pooled);
}

// What a ground corner there is lifted by for the level
inline float AvPxLevel_LiftAt(AvPxLevelCell const cells[4], float fx, float fz, float floorY)
{
	float pooled = 0.0f;
	float const top = AvPxLevel_ReadAt(cells, fx, fz, floorY, kAvPxLevelPoolUnder, &pooled);

	return (floorY - top > 0.0f ? floorY - top : 0.0f) * AvPxLevel_Saturate(pooled * 64.0f);
}

// What a ground corner is lifted by for the level (snowPools.fxh WaterGroundLift's pool part, with nothing covering it)
inline float AvPxLevel_Lift(AvPxLevelCell const cells[4], int liesIn, float floorY)
{
	float pooled = 0.0f;
	float const top = AvPxLevel_Read(cells, liesIn, floorY, kAvPxLevelPoolUnder, &pooled);

	return (floorY - top > 0.0f ? floorY - top : 0.0f) * AvPxLevel_Saturate(pooled * 64.0f);
}

// THE CARD'S DEPTH AT A PLACE ON ITS OWN GROUND (snowPools.fxh ReadCardDepthOnGround, with a flat floor: its plane's y is floorY at every cell): each of the four
// cells counts as much as its ground lies near the place's floor (none from kAvPxLevelSameGround off it); with none on it, the plain blend. use 0: the plain blend
// alone. use 2 (the water's ground under cover): where a pool may stand in a cell, a floor standing over that cell's ground (by more than the ground's own
// unevenness, kAvPxLevelGroundUneven) has only what stands over the floor too; where the cell's water runs off, its film as it is
float const kAvPxLevelSameGround = 500.0f, kAvPxLevelGroundUneven = 60.0f;   // mm

inline float AvPxLevel_DepthOnGround(AvPxLevelCell const cells[4], float floorY, int use)
{
	float depth[4], plain = 0.0f, sum = 0.0f, weighted = 0.0f;

	for (int i = 0; i < 4; i++)
	{
		depth[i] = cells[i].depth;

		if (use > 1)
		{
			float const stands = AvPxLevel_Saturate(cells[i].stands);
			float const over = cells[i].ground - floorY - kAvPxLevelGroundUneven > 0.0f ? cells[i].ground - floorY - kAvPxLevelGroundUneven : 0.0f;
			float const overIt = depth[i] - over > 0.0f ? depth[i] - over : 0.0f;

			depth[i] = depth[i] + (overIt - depth[i]) * stands;
		}

		plain += cells[i].across * depth[i];
	}

	if (use < 1)
	{
		plain = 0.0f;

		for (int i = 0; i < 4; i++)
		{
			plain += cells[i].across * cells[i].depth;
		}

		return plain;
	}

	for (int i = 0; i < 4; i++)
	{
		float const weight = cells[i].across * AvPxLevel_Saturate(1.0f - fabsf(cells[i].ground - floorY) / kAvPxLevelSameGround);

		sum += weight;
		weighted += weight * depth[i];
	}

	return sum > 0.001f ? weighted / sum : plain;
}

// The same depth for a place a fraction (fx, fz) of the way between the four cells' middles, with THE JOIN taken (a ghost by how near its ground lies to the
// place's floor: "its own floor" as the level's read has it, kAvPxLevelPoolOwn). use as above; with use 0 the plain blend, no join
inline float AvPxLevel_DepthOnGroundAt(AvPxLevelCell const from[4], float fx, float fz, float floorY, int use)
{
	AvPxLevelCell cells[4] = { from[0], from[1], from[2], from[3] };
	float nearness[4];

	for (int i = 0; i < 4; i++)
	{
		cells[i].across = ((i & 1) ? fx : 1.0f - fx) * ((i >> 1) ? fz : 1.0f - fz);
		nearness[i] = AvPxLevel_Saturate(2.0f - fabsf(cells[i].ground - floorY) / kAvPxLevelPoolOwn);   // (whole within the ground's own unevenness and a step's riser, as the level's read: a gate that fell off from the first millimetre left a share of the room's water on the line)
	}

	if (use >= 1)
	{
		AvPxLevel_AtAJoin(cells, fx, fz, nearness);
	}

	return AvPxLevel_DepthOnGround(cells, floorY, use);
}

// THE SHARES THE FOUR CELLS ARE COUNTED BY when the depth is read at a place (snowPools.fxh ReadCardDepthOnGroundShares): the join taken, then each cell as much
// as its ground lies near the place's floor, made to add up to 1; with none on the floor, or use 0, the plain blend's
inline void AvPxLevel_SharesAt(AvPxLevelCell const from[4], float fx, float fz, float floorY, int use, float share[4])
{
	AvPxLevelCell cells[4] = { from[0], from[1], from[2], from[3] };
	float nearness[4], weight[4], sum = 0.0f;

	for (int i = 0; i < 4; i++)
	{
		cells[i].across = ((i & 1) ? fx : 1.0f - fx) * ((i >> 1) ? fz : 1.0f - fz);
		nearness[i] = AvPxLevel_Saturate(2.0f - fabsf(cells[i].ground - floorY) / kAvPxLevelPoolOwn);
		share[i] = cells[i].across;
	}

	if (use < 1)
	{
		return;
	}

	AvPxLevel_AtAJoin(cells, fx, fz, nearness);

	for (int i = 0; i < 4; i++)
	{
		weight[i] = cells[i].across * AvPxLevel_Saturate(1.0f - fabsf(cells[i].ground - floorY) / kAvPxLevelSameGround);
		sum += weight[i];
	}

	for (int i = 0; i < 4; i++)
	{
		share[i] = sum > 0.001f ? weight[i] / sum : cells[i].across;
	}
}

// THE WATER'S FLOW AT A PLACE (snowPools.fxh ReadCardFlowByShares): the four cells' net outflows blended by the very shares their depth is read by. So where the
// depth comes from a ghost the flow does (on the line where the two sheets' meshes meet the second sheet reads the first sheet's flow, as the first sheet's own
// mesh does), and a cell that counts for nothing in the depth (a roof's cell beside a doorway, metres off the place's floor) counts for nothing in the flow
inline void AvPxLevel_FlowOnGroundAt(AvPxLevelCell const from[4], float fx, float fz, float floorY, int use, float *flowX, float *flowZ)
{
	float share[4];

	AvPxLevel_SharesAt(from, fx, fz, floorY, use, share);
	*flowX = 0.0f;
	*flowZ = 0.0f;

	for (int i = 0; i < 4; i++)
	{
		*flowX += share[i] * from[i].flowX;
		*flowZ += share[i] * from[i].flowZ;
	}
}

// HOW MUCH A POOL MAY STAND IN A CELL, by one neighbour the table gives it (snowCardRead.psh's second number is the least of this over its neighbours): 0 while that
// neighbour's SURFACE lies kAvPxLevelStandsOver or more under this cell's GROUND (the water runs off freely: the flux's own test for a step the pool below has not
// drowned, snowCardFlux.psh), 1 once the surface has risen to the ground, evenly between: a pool rising up a stair takes each tread from running to standing over
// those millimetres of water, not in one frame. groundY and the neighbour's ground and depth in mm, y grows down
float const kAvPxLevelStandsOver = 40.0f;   // mm (ours)

inline float AvPxLevel_Stands(float groundY, float neighbourGround, float neighbourDepth)
{
	return 1.0f - AvPxLevel_Saturate((neighbourGround - neighbourDepth - groundY) / kAvPxLevelStandsOver);
}

#endif
