// snow_stream.h: THE DUSTY STREAM'S LIPS, one list for the cut's maker and the drawing. Written 2026-12-22 for the AvP port (the rain and snow proof of
// concept).
//
// Asked for in these words, relayed: "put a little particle system on the edge (will work for water) and drip pixels to the next layer intesnifying with
// how many (pixels!) are transfered right, let's replace the huge dropping balls with a little dusty stream". Where snow is shed over an edge to the
// ground below (the build-up's lips, avpx_weather_buildup.h AvPxBuildUpLip), a veil of dust falls, as thick as the snow crossing that
// stretch each second (the card's own shed: snowCardShed.psh), and lands on the snow's drawn top below (floodSnowCurtain.vsh). It was first drawn as
// specks, small squares falling one by one; the curtain was picked over them in these words, relayed: "Let's remove specs and leave curtain, yes".
//
// ONLY ON HARD ANGLES (asked for in these words, relayed 2026-12-22: "We only want it on hard angles"; "Top of the bunker down yes, but no "rolling" dust for particles
// falling on shallow angles"): a lip gets a curtain only where the floor really drops away at its stretch (dropsAway). Where the map's 1 m cells only step
// down a slope, the snow still moves down on the card, but no curtain hangs.
//
// THE LIST is made once a level, after the cut (it needs the cut's outline for the foot's v): one record per lip, each a stretch on the floor's real
// edge with what the curtain's pass needs to fall from it and land. That pass (flood_snow_draw.cpp) builds its fixed buffer from it once, and reads only
// the shed after that; nothing is read back. A record that doesn't hold together (a stretch of no length, a cell outside the map, a fall of no time) is
// left out by that pass and counted.

#ifndef SNOW_STREAM_H
#define SNOW_STREAM_H

#include <math.h>

#include <vector>

struct AvPxSnowStreamLip
{
	float ax, ay, az;       // the stretch's start, on the high floor's real edge (world mm, y down: y is the high ground's there)
	float bx, by, bz;       // its end
	float outX, outZ;       // the unit way out, flat, from the high floor over the drop
	float footY;            // the y of the ground below the stretch's middle (the low cell's floor), more than ay (below it)
	float footV;            // the foot's distance to the cut's outline, mm (as a ground corner's v: SetOutlineDistances), for the snow's shoulder there
	float footHold;         // the foot's hold, 0 to 1 (PlaceHold), as a ground corner's u
	float fallSeconds;      // how long the snow takes from the lip to the foot (the build-up's lip.fallSeconds)
	int highCell;           // the lip's high cell in the map (z * cellsX + x): the card's shed there is the stream's flow
	int lowCell;            // the low cell, where the snow lands: the card's depth there is the landing's snow
	int dropsAway;          // 1: a HARD ANGLE, the floor really drops away at the stretch (AvPxBuildUp_DropsAway, or a lip found past closed cells): only these get a curtain
	float drift;            // mm the fall drifts out over the drop, along (outX, outZ); it lands there (kAvPxSnowStreamDrift, or more past a flared side)
	int onARock;            // 1: a boulder's face lies within kAvPxSnowStreamRockReach of the edge (NO VEIL ON A ROCK, below): no curtain
};

// NO VEIL ON A ROCK (ours, 2026-12-23). A boulder's snow is one sheet from its top over its rim down to its foot (avpx_weather_buildup.h THE ROCK): the snow that
// leaves an edge onto a boulder's face slides down it as that sheet, so a veil of dust falling in front of it would show the same snow twice. A lip whose edge,
// or whose high cell's own ground, lies within this many mm of a listed rock face (in all three directions) gets no curtain. A cliff's faces are walls and are
// not listed, so the veil off a cliff's top stays
static const float kAvPxSnowStreamRockReach = 400.0f;

// HOW FAR THE FALL DRIFTS OUT over an ordinary drop (mm, ours). Off a top whose sides flare out under it (a lip found past closed cells,
// avpx_weather_buildup.h kAvPxLipReach) it drifts as far as the cell it lands in, so it falls clear of the sides, not through them
static const float kAvPxSnowStreamDrift = 120.0f;

// THE EDGE WALK (asked for in these words, relayed: "It doesn't get the drip everywhere it should"). A lip on its own stretch sits on its 1 m cell's SIDE, and
// the hard-angle test asks the ground 20 mm in from that side; where the high floor really ends inside its cell, or just past the side, that point is on the
// low ground or the edge is not at the side, so a real drop could fail the test. So the lip's edge is looked for by walking out from where the build-up
// took the cell's ground: a step at a time along the way out, a FALL is a step whose ground lies more than kAvPxSnowEdgeFall below the step before it (y grows
// down), or where no ground is found; the edge is the step BEFORE the fall, at its own height; if the hard-angle test passes there, that is the edge. If it
// does not (a kerb: the ground goes down a little, and on), the walk goes on, so a kerb never hides the real drop behind it. No fall that passes: the lip stays
// as it was (the old test at the cell's side). A slope cell never passes: a drop of 10 cm in 5 cm is over 63 degrees, which no floor is.
// The numbers are ours (2026-12-22). The walk is pure (the ground and the test are handed in), so a test can try it on made-up ground.
static const double kAvPxSnowEdgeStep = 50.0;         // mm: how far each step goes out
static const double kAvPxSnowEdgeFall = 100.0;        // mm: a step this much below the one before is a fall
static const double kAvPxSnowEdgeReachCells = 0.5;    // how far out the walk goes past the cell's side, in cells: to the low cell's middle, where the build-up took its ground
static const double kAvPxSnowEdgeStartWithin = 5.0;   // mm: the start's ground must lie within this of the lip's own (high) height
static const double kAvPxSnowEdgeStartX = 7.3;        // mm: the start is the cell's middle plus this and kAvPxSnowEdgeStartZ, where the build-up took the cell's ground
static const double kAvPxSnowEdgeStartZ = 3.1;
static const int kAvPxSnowEdgeMostSteps = 64;         // the most steps, whatever a cell's size says (a map from a hostile level)

struct AvPxSnowEdgeWalk
{
	bool startOffGround;   // the start's ground was not found, or not at the lip's height: nothing was walked
	bool found;            // a fall that passes the test was found: x, z and y are the edge (the step before the fall, at its own height)
	int refusedFalls;      // falls found that the test refused (kerbs), on the way
	double x, z, y;
};

// startX, startZ: where the walk starts; highY: the lip's own height there; outX, outZ: the unit way out; reach: how far out it goes (mm).
// groundAt(x, z, &y): the ground's height there, false when there is none. dropsAway(x, z, y, outX, outZ): the hard-angle test at an edge (x, z) of height y.
// The ground is asked at most 1 + kAvPxSnowEdgeMostSteps times; a reach that is not a number or under 0 walks no steps. The test is asked once at each place
// the walk stood: where there is no ground for several steps running, it is not asked again at the same place.
template <class GroundAt, class DropsAway>
inline AvPxSnowEdgeWalk AvPxSnowStream_WalkToTheEdge(double startX, double startZ, double highY, double outX, double outZ, double reach, GroundAt &&groundAt, DropsAway &&dropsAway)
{
	AvPxSnowEdgeWalk walk = {};
	double startY = 0.0;

	if (!groundAt(startX, startZ, &startY) || !(fabs(startY - highY) <= kAvPxSnowEdgeStartWithin))
	{
		walk.startOffGround = true;
		return walk;
	}

	int steps = 0;

	if (reach > 0.0)
	{
		steps = reach / kAvPxSnowEdgeStep >= (double)kAvPxSnowEdgeMostSteps ? kAvPxSnowEdgeMostSteps : (int)(reach / kAvPxSnowEdgeStep);
	}

	double beforeX = startX, beforeZ = startZ, beforeY = startY;
	bool askedHere = false;   // the test has been asked at the place the walk last stood on ground

	for (int step = 1; step <= steps; step++)
	{
		double const x = startX + outX * kAvPxSnowEdgeStep * (double)step, z = startZ + outZ * kAvPxSnowEdgeStep * (double)step;
		double y = 0.0;
		bool const onGround = groundAt(x, z, &y);

		if ((!onGround || y - beforeY > kAvPxSnowEdgeFall) && !askedHere)
		{
			askedHere = true;

			if (dropsAway(beforeX, beforeZ, beforeY, outX, outZ))
			{
				walk.found = true;
				walk.x = beforeX;
				walk.z = beforeZ;
				walk.y = beforeY;
				return walk;
			}

			walk.refusedFalls++;
		}

		if (onGround)
		{
			beforeX = x;
			beforeZ = z;
			beforeY = y;
			askedHere = false;
		}
	}

	return walk;
}

// The list (empty when there is no snow or no cut). Made by AvPxSnowStream_MakeLips (avpx_rain_roofs_level.cpp), at the end of the cut's making
inline std::vector<AvPxSnowStreamLip> &AvPxSnowStreamLips()
{
	static std::vector<AvPxSnowStreamLip> lips;
	return lips;
}

// A number that moves each time the list is made again (a new level), so the drawing knows to make its buffer again
inline unsigned &AvPxSnowStreamLipsVersion()
{
	static unsigned version = 0;
	return version;
}

#endif
