// avpx_rain_card.h: AvPx's rain on the card, for every renderer. Written 2026-12-15 for the AvP port.
//
// The rain's drops are made once a level (d3d_render.cpp, RainWorld_Make: where each drop starts, how fast it falls, which door it is under) as plain numbers, one record a
// corner of a drop. What the card keeps them in, and how it draws them, is the renderer's: Direct3D 9's own code is in d3d_render.cpp, OpenGL's is render_gl_rain.cpp. A
// renderer gives the maker a sink: a place to write the drops into, and a call when it has written them.

#ifndef AVPX_RAIN_CARD_H
#define AVPX_RAIN_CARD_H

#include <stddef.h>
#include <stdint.h>

// One corner of one drop, as rain.vsh takes it: its column (x and z at its top, the top's y, the y it stops at) and its fall (speed down a second, phase, rank plus which
// corner, slant)
struct RainWorldCorner
{
	float x, z, top, stop;
	float speed, phase, rankAndCorner, slant;
	float doorStop, doorSlot;   // the shut door the drop passes, the y it stops at on it and its slot (1 to 32; 0: none)
	float driftZ;               // its drift in z for each unit it falls (wind per room; slant is its drift in x)
};

static_assert(sizeof(RainWorldCorner) == 44, "rain.vsh's two float4s and its float3 (the door, the drift in z)");

// Where the drops are written
class AvPxRainSink
{
public:
	virtual ~AvPxRainSink() {}   // nothing of its own to let go

	// room for this many bytes of corners, or 0 when the card will not have them
	virtual RainWorldCorner *Begin(uint32_t bytes) = 0;

	// every corner is written
	virtual void End() = 0;
};

// Makes the level's drops into the sink (d3d_render.cpp). False when none could be made.
bool AvPxRain_MakeThrough(AvPxRainSink &sink);

// What the OpenGL renderer does (render_gl_rain.cpp; the program with no screen has an empty answer of each, render_null_headless.cpp)
void AvPxRainGL_Make(int pool);                                                          // the level's drops (pool of them) onto the card, if not already
void AvPxRainGL_Draw(const char *onScreen, size_t modules, int pool, double rainTime);   // the frame's drops: each module that is on screen
void AvPxRainGL_Forget();                                                                // the level's drops let go of

#endif
