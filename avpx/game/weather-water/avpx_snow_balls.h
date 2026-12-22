// avpx_snow_balls.h: the snow's edge as balls, for the 3D drawing of the rain and snow proof (2026-12-22). Written 2026-12-22 by Melanikus for the
// AvP port. The balls are made and moved by the build-up maps (avpx_weather_buildup.cpp: made at the level's start, sized each frame); the drawing reads
// them and never writes them. A ball's drawn centre is (x, y, z) + (outX, 0, outZ) x lean.
#pragma once

#include <vector>

// THE SNOW'S EDGE AS BALLS (2026-12-22: small balls along the edges that grow, joined into one smooth bubbling edge, drawn in 3D by marching their field
// in a small box per stretch of edge). Made once at the level's start; their sizes follow the snow each frame (AvPxBuildUp_Step)
//   - a LIP ball sits on a real drop (a lip falling 45 cm or more), leans out over it as the snow builds, and when the lip's snow falls off as a clump,
//     the ball there swells, stretches and drops: a falling ball (AvPxSnowDrop) that lands where that snow lands, when it lands;
//   - an END ball sits where the snow ends without a drop (the sky closing over it, the 25 cm open mask's boundary) and only rounds it.
int const kAvPxSnowBallsPerStretch = 24;   // the drawing cuts a stretch into boxes of 12 (flood_snow_draw.cpp); 16 at first
int const kAvPxSnowMostStretches = 16384;    // every stretch of the level (the drawing takes the nearest it can); four times the first 4096, with the denser edge

// HOW DENSE THE EDGE IS (2026-12-22, asked for in these words: "We need moar ballz in those metaballz"): balls a metre along an edge, big and small in
// turn, so the edge bubbles at two scales; the sky-closing ends take as many a metre. One knob, -dev -rendersnowballs=N (winmain.cpp), held to
// kAvPxSnowBallsLeastPerMetre .. kAvPxSnowBallsMostPerMetre; read once a level, when the balls are made (avpx_weather_buildup.cpp)
int const kAvPxSnowBallsLeastPerMetre = 2;
int const kAvPxSnowBallsMostPerMetre = 16;
int const kAvPxSnowBallsPerMetreFirst = 8;    // without the knob (the first edge had 4): 12.5 cm apart, far enough for a small ball between two big ones to show

inline int &AvPxSnowBallsPerMetre()
{
	static int perMetre = kAvPxSnowBallsPerMetreFirst;
	return perMetre;
}

// WHETHER THE BALLS ARE DRAWN (asked for in these words: "can we draw without metaballz for a second?"): off, the edge is drawn without them, and the
// list is still made and stepped, so nothing else changes. -dev -rendersnowballs=0 starts with them off (winmain.cpp); J's SNOW NO BALLS place turns
// them off while playing, and on again (d3d_render.cpp); the drawing reads it each frame (flood_snow_draw.cpp)
inline bool &AvPxSnowBallsDrawn()
{
	static bool drawn = true;
	return drawn;
}
int const kAvPxSnowMostBalls = kAvPxSnowBallsPerStretch * kAvPxSnowMostStretches;
int const kAvPxSnowMostDrops = 64;
int const kAvPxSnowBallLip = 0;
int const kAvPxSnowBallEnd = 1;

struct AvPxSnowBall
{
	float x, y, z;        // its centre, world units (y down): at the edge, on the snow's ground there
	float radius;         // mm; 0 until snow lies there
	float outX, outZ;     // the way out over the edge, flat, unit
	float lean;           // mm it leans out along (outX, outZ) (a lip ball's overhang; 0 for an end ball)
	int kind;             // kAvPxSnowBallLip or kAvPxSnowBallEnd
	int stretch;          // its stretch, its place in AvPxSnowStretches
};

struct AvPxSnowDrop
{
	float x, y, z;        // its centre now, falling
	float radius;         // mm
	float stretchY;       // its neck, mm long upward from its centre (stretched as it pinches off, then shortening as it falls)
	float speed;          // mm a second, downward
	float footY;          // where it lands
	int fromBall;         // the ball it came from
	float hold;           // seconds it still hangs from the lip, its neck stretching, before it lets go (0: falling)
	float topY;           // where its neck is fixed at the lip while it hangs (its centre then sags below it as the neck stretches)
	float age;            // seconds since it began to pinch off
	int number;           // which drop of the level it is (1 the first), for the log
};

struct AvPxSnowStretch
{
	int firstBall, count;                // its balls, in AvPxSnowBalls
	float x0, y0, z0, x1, y1, z1;        // a box holding all of them as they are now (their radius and lean), world units
};

extern std::vector<AvPxSnowBall> AvPxSnowBalls;
extern std::vector<AvPxSnowDrop> AvPxSnowDrops;
extern std::vector<AvPxSnowStretch> AvPxSnowStretches;
extern unsigned AvPxSnowBallsVersion;
