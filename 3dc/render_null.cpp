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
#include "TextureManager.h"
#include "ConfigFile.h"
#include "console.h"
#include "frame_timing.h"
#include "render_tripwire.h"   // Headless
#include "sun_light.h"
#include "shader_built_in.h"
#include "render_common.h"   // d3d: the renderer's record, which the start-up fills
#include "render_start.h"   // the vertex declarations, the effects, the buffers and the render lists every renderer makes at its start (added 2026-12-15 for the AvP port)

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

// The start. What win32/d3_func.cpp does with no screen, less what needs Direct3D: the screen's size from the settings file, the two
// pictures' ids, and yes.
bool InitialiseDirect3D()
{
	Con_PrintMessage("Starting the renderer that draws nothing (render_null.cpp): a run with no screen");

	// The size the player chose, as the Direct3D 9 renderer reads it. Nothing is drawn at it, but the game reads it back: where the
	// middle of the screen is, how far the view reaches to each side.
	uint32_t const width  = Config_GetInt("[VideoMode]", "Width", 800);
	uint32_t const height = Config_GetInt("[VideoMode]", "Height", 600);

	ScreenDescriptorBlock.SDB_Width     = width;
	ScreenDescriptorBlock.SDB_Height    = height;
	ScreenDescriptorBlock.SDB_Size      = width * height;
	ScreenDescriptorBlock.SDB_CentreX   = width / 2;
	ScreenDescriptorBlock.SDB_CentreY   = height / 2;

	ScreenDescriptorBlock.SDB_ProjX     = width / 2;
	ScreenDescriptorBlock.SDB_ProjY     = height / 2;

	ScreenDescriptorBlock.SDB_ClipLeft  = 0;
	ScreenDescriptorBlock.SDB_ClipRight = width;
	ScreenDescriptorBlock.SDB_ClipUp    = 0;
	ScreenDescriptorBlock.SDB_ClipDown  = height;

	ScreenDescriptorBlock.SDB_SafeZoneWidthOffset  = 0;
	ScreenDescriptorBlock.SDB_SafeZoneHeightOffset = 0;

	// The two pictures' ids, with no picture behind them, in the same order as on Windows, so every later picture gets the same id too
	MISSING_TEXTURE = Tex_AddTexture("missing", NULL, 1, 1, 32, TextureUsage_Normal);
	NO_TEXTURE = Tex_AddTexture("white", NULL, 1, 1, 32, TextureUsage_Normal);

	// What Windows' start gives d3d before it makes the matrices (SetTransforms, the first thing the start-up below does): the field of view the game starts with (75 degrees, as
	// win32/d3_func.cpp's kDefaultFOV), the screen's shape, and a card that has no shader and no dynamic picture, as the stand-in device of a Windows run with no screen has none
	d3d.fieldOfView = 75;
	d3d.aspectRatio = (float)width / (float)height;
	d3d.supportsShaders = false;
	d3d.supportsDynamicTextures = false;

	// What every renderer makes at its start, in the order Windows makes it, with no screen: the vertex declarations, the effects (each answers no: there is no shader here to make), the
	// lists' buffers and the render lists. The pictures are made already, so none is asked of it (render_start.cpp; added 2026-12-15 for the AvP port)
	if (!RenderStart_Make(0, false))
	{
		return false;
	}

	Con_PrintMessage("\t Resolution set: " + std::to_string(width) + " x " + std::to_string(height) + ", and nothing is drawn at it");

	return true;
}

// A frame is finished. Nothing is shown and no screen is saved: only the frame's timing goes on, as for a frame shown, as on Windows with
// no screen.
void FlipBuffers()
{
	FrameTiming_FrameShown();
}

// The end. The pictures' records go, as on Windows; there is nothing else to let go of.
void ReleaseDirect3D()
{
	Tex_DeInit();
}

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
