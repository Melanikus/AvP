// snow_tint.h: THE SNOW'S DEVELOPER TINT, on or off. Written 2026-12-22 for the AvP port (the rain and snow proof of concept).
//
// With the tint on, every layer of the snow is drawn in a flat colour of its own instead of its look, so a test (or a person) can tell which
// layer draws what, near and far: the ground's snow blue (on a steep floor orange, in a footprint yellow), the cornices red, the side snow
// green, the flood cyan. Only for developers: -dev -rendersnowtint turns it on from the start (winmain.cpp), and nothing else changes when it is
// off. The renderer (flood_snow_draw.cpp) reads it each frame and hands each layer's pixel shader its colour (c30: x 1 when on, y z w the colour).

#ifndef SNOW_TINT_H
#define SNOW_TINT_H

inline bool &AvPxSnowTint_On()
{
	static bool on = false;
	return on;
}

#endif
