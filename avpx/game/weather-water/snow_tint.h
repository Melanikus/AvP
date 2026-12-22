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

// THE SNOW'S ALPHA TEST (-dev -rendersnowalphatest; added 2026-12-22, to prove where the snow is see-through): the level is painted flat pure RED just
// before the snow is drawn (its depth kept, so the snow is still hidden where the level is in front of it), every snow pass is drawn flat pure BLUE
// with its OWN alpha and blend unchanged, and nothing drawn after the snow shows (the fog, the flakes, the drips, the particles, the gun, the HUD): the
// frame as it stood right after the snow is put back at the frame's end. So a picture reads blue where the snow is solid, red where there is none,
// and magenta where it is see-through. Off, nothing changes.
inline bool &AvPxSnowAlphaTest_On()
{
	static bool on = false;
	return on;
}

// -rendersnowalphatest=N: the test for the first N seconds of play only (from the first frame the snow is drawn), then the normal view in the same run,
// so a picture of each can be taken from the same place (asked for in these words, relayed: "show me the picture for 2 seconds and then switch to
// normal view"). 0: on for the whole run (plain -rendersnowalphatest)
inline long &AvPxSnowAlphaTest_Seconds()
{
	static long seconds = 0;
	return seconds;
}

#ifdef USE_D3D9
void AvPxSnowAlphaTest_PaintTheLevelRed();    // d3d_render.cpp, just before the snow (flood_snow_draw.cpp)
void AvPxSnowAlphaTest_KeepTheFrame();        // just after the snow
void AvPxSnowAlphaTest_PutTheFrameBack();     // d3_func.cpp R_EndScene, before the scene ends
#else
inline void AvPxSnowAlphaTest_PaintTheLevelRed() {}
inline void AvPxSnowAlphaTest_KeepTheFrame() {}
inline void AvPxSnowAlphaTest_PutTheFrameBack() {}
#endif

#endif
