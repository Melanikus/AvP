// The renderer that draws nothing (USE_NULL_RENDERER), for the headless game on any system. Written 2026-12-15 for the AvP port.
//
// WHAT IT IS. The game asks a renderer to start, to make its pictures, buffers and shaders, to draw, and to show each frame (renderer.h).
// A headless run has no screen, so this renderer answers each of those the way the Direct3D 9 renderer answers them with no screen
// (-renderheadless, win32/d3_func.cpp and render_tripwire.h): it starts and says yes, it keeps the numbers the game reads back (the size of
// the screen, the ids of the two pictures every renderer has), and it makes and draws nothing. The game itself runs exactly as with a
// screen: the same levels, the same frames, the same rules.
//
// WHY ITS ANSWERS ARE THE HEADLESS ONES. A headless run on Windows and one here must play the same game, frame by frame: the sim checksum
// lines of the two runs are compared (sim_checksum.h). So where -renderheadless keeps a number, this keeps the same number; where it makes
// nothing, this makes nothing. Any difference between the two runs is a bug to find by running them, named by where it first shows.
//
// WHAT IS NOT HERE YET. d3d_render.cpp, the code that fills the render lists and draws them, is built on Linux too: its parts that talk
// to Direct3D 9 itself are only built with USE_D3D9. The rest of the drawing code (sun_light.cpp and the others) still talks to Direct3D 9
// itself, so it isn't built on Linux. Its names come here one group at a time, each with what it does in a headless run on Windows.
//
// Built only by the CMake build (cmake/avp_sources.cmake, AVP_SOURCES_POSIX); the Windows game builds its Direct3D 9 renderer instead.

#include "3dc.h"
#include "vdb.h"               // ScreenDescriptorBlock: the screen's size, which the game reads
#include "renderer.h"
#include "render_tripwire.h"   // Headless
#include "sun_light.h"
#include "render_seam.h"       // R_SolidsBlendForTheCheats
#include "user_profile.h"      // the cheat modes (TRIPTASTIC_CHEATMODE, MOTIONBLUR_CHEATMODE)
#include "shader_built_in.h"

// ---- A RUN WITH NO SCREEN (render_tripwire.h) ----

// This renderer has no screen, so every run is a run with no screen, with or without -renderheadless. The game's own code that asks
// (the Hudson runs, the start) then goes the way it goes on Windows with -renderheadless.
bool Headless = true;

// -renderheadlesscontrol makes one deliberate call to the Direct3D 9 renderer's stand-in device, to show that its count works. This
// renderer has no device to call, so the switch does nothing here.
bool HeadlessControl = false;

// ---- THE TWO PICTURES EVERY RENDERER HAS (renderer.h) ----

// The white picture sampled where nothing is textured, and the one shown for a picture that can't be loaded. InitialiseDirect3D gives
// both their ids, with no picture behind them, as a run with no screen does on Windows.
texID_t NO_TEXTURE = 0;
texID_t MISSING_TEXTURE = 1;

// ---- STARTING AND STOPPING (renderer.h, platform.h) ----

// The game's built-in shaders (shader_built_in.h). This renderer compiles no shader, so the build bakes none into it: the list is empty.
const BuiltInShader *BuiltInShaders(size_t *count)
{
	if (count)
	{
		*count = 0;
	}

	return 0;
}

// The game hands the list above to the renderer at its start. There are no shaders here to use it for.
void R_SetBuiltInShaders(const BuiltInShader *shaders, size_t count)
{
	(void)shaders;
	(void)count;
}

// The screen's width, as the game keeps it (the start sets it), as win32/d3_func.cpp answers. Both Linux programs, with either renderer.
uint32_t R_GetScreenWidth()
{
	return ScreenDescriptorBlock.SDB_Width;
}

// For the render seam's walk (render_seam.cpp): the game's cheat modes that draw even solid polygons blended, the same answer as
// win32/d3_func.cpp gives. Both Linux programs, with either renderer.
bool R_SolidsBlendForTheCheats()
{
	return TRIPTASTIC_CHEATMODE || MOTIONBLUR_CHEATMODE;
}

// The start (InitialiseDirect3D), the end of a frame (FlipBuffers) and the end (ReleaseDirect3D) are each program's own: render_null_headless.cpp
// has the ones with no screen, for avp_headless, and render_gl.cpp the OpenGL ones, for avp_gl. Moved there 2026-12-15 for the AvP port.

// ---- THE SUN (sun_light.h) ----

// The level's sun, as sun_light.cpp keeps it: the level reads it while it loads, and sets it (projload.cpp). This renderer draws no sun,
// so this is only kept. The starting value is sun_light.cpp's own: the human sun's place and colour, at no strength.
static SunSums::Sun sunNow = { 242, 37, 0, 255, 237, 222 };

SunSums::Sun SunLight_Now()
{
	return sunNow;
}

void SunLight_Set(const SunSums::Sun &sun)
{
	sunNow = sun;
}

// The other stars' light and the pulsar asked for at the start (winmain.cpp's launch words). Only their drawing reads them, and this
// renderer draws no sky.
void SunLight_SetOtherStars(bool light, bool shadows, float boost)
{
	(void)light;
	(void)shadows;
	(void)boost;
}

void SunLight_SetPulsarStandIn(bool asked, const char *name, int turns)
{
	(void)asked;
	(void)name;
	(void)turns;
}
