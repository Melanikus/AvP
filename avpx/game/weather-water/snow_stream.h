// snow_stream.h: THE DUSTY STREAM'S LIPS, one list for the cut's maker and the drawing. Written 2026-12-22 for the AvP port (the rain and snow proof of
// concept).
//
// Asked for in these words, relayed: "put a little particle system on the edge (will work for water) and drip pixels to the next layer intesnifying with
// how many (pixels!) are transfered right, let's replace the huge dropping balls with a little dusty stream". Where snow is shed over an edge to the
// ground below (the build-up's lips, avpx_weather_buildup.h AvPxBuildUpLip), a thin stream of small specks falls, as thick as the snow crossing that
// stretch each second (the card's own shed: snowCardShed.psh), and lands on the snow's drawn top below (floodSnowStream.vsh).
//
// ONLY ON HARD ANGLES (asked for in these words, relayed 2026-12-22: "We only want it on hard angles"; "Top of the bunker down yes, but no "rolling" dust for particles
// falling on shallow angles"): a lip gets specks only where the floor really drops away at its stretch (dropsAway). Where the map's 1 m cells only step
// down a slope, the snow still moves down on the card, but no specks fall.
//
// THE LIST is made once a level, after the cut (it needs the cut's outline for the foot's v): one record per lip, each a stretch on the floor's real
// edge with what the speck pass needs to fall from it and land. The speck pass (flood_snow_draw.cpp) builds its fixed buffer from it once, and reads only
// the shed after that; nothing is read back. A record that doesn't hold together (a stretch of no length, a cell outside the map, a fall of no time) is
// left out by the speck pass and counted.

#ifndef SNOW_STREAM_H
#define SNOW_STREAM_H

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
	int dropsAway;          // 1: a HARD ANGLE, the floor really drops away at the stretch (AvPxBuildUp_DropsAway, or a lip found past closed cells): only these get specks
	float drift;            // mm a speck drifts out over the drop in its fall, along (outX, outZ); it lands there (kAvPxSnowStreamDrift, or more past a flared side)
};

// HOW FAR A SPECK DRIFTS OUT over an ordinary drop in its fall (mm, ours). Off a top whose sides flare out under it (a lip found past closed cells,
// avpx_weather_buildup.h kAvPxLipReach) it drifts as far as the cell it lands in, so it falls clear of the sides, not through them
static const float kAvPxSnowStreamDrift = 120.0f;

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
