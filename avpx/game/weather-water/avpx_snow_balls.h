// avpx_snow_balls.h: the snow's edge as balls: the lists, limits and developer switches the build-up and the 3D drawing share.
//
// WHAT IT IS FOR. The snow's edge is drawn in 3D as small balls along the edges that grow with the snow and are joined into one smooth bubbling
// edge. The build-up (avpx_weather_buildup.cpp) makes and steps the balls; the drawing (flood_snow_draw.cpp) reads them and never writes them. This
// file is the one place that names the balls, their stretches, their limits and the two switches, so the two sides cannot disagree. A ball's drawn
// centre is (x, y, z) + (outX, 0, outZ) x lean.
#pragma once

#include <vector>

// THE SNOW'S EDGE AS BALLS: small balls along the edges that grow, joined into one smooth bubbling edge, drawn in 3D by marching their field in a
// small box per stretch of edge. Made once at the level's start; their sizes follow the snow each frame (AvPxBuildUp_Step)
//   - a LIP ball sits on a real drop (a lip falling 45 cm or more) and leans out over it as the snow builds (the snow that falls off the lip is the
//     dusty stream, snow_stream.h, drawn on its own: no ball falls);
//   - an END ball sits where the snow ends without a drop (the sky closing over it, the 25 cm open mask's boundary) and only rounds it.
// The two caps of the lists, as counts: the most balls in one stretch of edge and the most stretches in a level. Set here, read by the build-up when it
// makes the lists and by the drawing, which holds every list it reads to them.
int const kAvPxSnowBallsPerStretch = 24;   // the drawing cuts a stretch into boxes of 12 (flood_snow_draw.cpp); 16 at first
int const kAvPxSnowMostStretches = 16384;    // every stretch of the level (the drawing takes the nearest it can); four times the first 4096, with the denser edge

// HOW DENSE THE EDGE IS: balls a metre along an edge, big and small in turn, so the edge bubbles at two scales; the sky-closing ends take as many a
// metre. One knob, -dev -rendersnowballs=N (winmain.cpp), held to kAvPxSnowBallsLeastPerMetre .. kAvPxSnowBallsMostPerMetre (balls a metre); read
// once a level, when the balls are made (avpx_weather_buildup.cpp)
int const kAvPxSnowBallsLeastPerMetre = 2;
int const kAvPxSnowBallsMostPerMetre = 16;
int const kAvPxSnowBallsPerMetreFirst = 8;    // without the knob (the first edge had 4): 12.5 cm apart, far enough for a small ball between two big ones to show

// The balls a metre along an edge now: one number, set once at launch by the knob above (winmain.cpp) and read once a level by the build-up. A
// reference to a static that starts at kAvPxSnowBallsPerMetreFirst.
inline int &AvPxSnowBallsPerMetre()
{
	static int perMetre = kAvPxSnowBallsPerMetreFirst;
	return perMetre;
}

// WHETHER THE BALLS ARE DRAWN: off, the edge is drawn without them, and the list is still made and stepped, so nothing else changes.
// -dev -rendersnowballs=0 starts with them off (winmain.cpp); the console's SNOWBALLS turns them off while playing, and on again (d3d_render.cpp
// SnowBallsCommand); the drawing reads it each frame (flood_snow_draw.cpp). A reference to a static that starts true.
inline bool &AvPxSnowBallsDrawn()
{
	static bool drawn = true;
	return drawn;
}
// The most balls of a level: every stretch full. A count, made from the two caps above; no list is held larger.
int const kAvPxSnowMostBalls = kAvPxSnowBallsPerStretch * kAvPxSnowMostStretches;
// The two kinds of ball (AvPxSnowBall::kind), as the comment at the top says: a lip ball and an end ball.
int const kAvPxSnowBallLip = 0;
int const kAvPxSnowBallEnd = 1;

// One ball of the snow's edge. Made by the build-up at a level's start, its radius and lean then follow the snow each frame; read by the drawing.
struct AvPxSnowBall
{
	float x, y, z;        // its centre, world units (y down): at the edge, on the snow's ground there
	float radius;         // mm; 0 until snow lies there
	float outX, outZ;     // the way out over the edge, flat, unit
	float lean;           // mm it leans out along (outX, outZ) (a lip ball's overhang; 0 for an end ball)
	int kind;             // kAvPxSnowBallLip or kAvPxSnowBallEnd
	int stretch;          // its stretch, its place in AvPxSnowStretches
};

// One stretch of the snow's edge: a run of count balls from firstBall in AvPxSnowBalls, and a box holding all of them as they are now. The drawing
// reads them to choose which stretches to draw; a reader must test firstBall and count against AvPxSnowBalls before it indexes it.
struct AvPxSnowStretch
{
	int firstBall, count;                // its balls, in AvPxSnowBalls
	float x0, y0, z0, x1, y1, z1;        // a box holding all of them as they are now (their radius and lean), world units
};

// The level's lists: every ball and every stretch (made at a level's start, their sizes stepped each frame; defined in avpx_weather_buildup.cpp), and
// a number the build-up raises each time it changes the balls (no reader of it is found at this head).
extern std::vector<AvPxSnowBall> AvPxSnowBalls;
extern std::vector<AvPxSnowStretch> AvPxSnowStretches;
extern unsigned AvPxSnowBallsVersion;
