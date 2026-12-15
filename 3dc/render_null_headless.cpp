// render_null_headless.cpp: the parts of the renderer that draws nothing (USE_NULL_RENDERER) that only the headless game has: its start and its
// frames, its buffers, its shaders, its draws, and what it sets straight on the card. Written 2026-12-15 for the AvP port.
//
// THE BUFFERS. The game keeps the corners of what it draws in buffers (VertexBuffer, IndexBuffer), each with a layout (VertexDeclaration), and hands
// the renderer the matrix it draws them with (R_SetVertexShaderConstant). A run with no screen has no card to keep any of it, so here, as with the
// Direct3D 9 renderer and -renderheadless (win32/d3_func.cpp, which asks its stand-in device, render_tripwire.h), nothing is made:
// - making a buffer or a layout says no, as a card that refused one;
// - letting go of one says yes, because there is nothing to let go of;
// - filling one (Lock) and finishing (Unlock) say no, because there is no buffer, and none was ever opened;
// - choosing one to draw with (Set) says no, as the stand-in device refuses every call made to it;
// - the matrix is taken and not kept: no shader was made to take it.
// The Direct3D 9 renderer also writes a line to the log when a choice (Set) fails. A headless run never asks for one (a Windows run of the colony
// with -renderheadless wrote no such line), so none is written here; if one is ever asked for, the two runs' logs say so by differing.
//
// STRAIGHT TO THE CARD (renderer.h's R_Straight* and R_SetPlainPicture). The Direct3D 9 renderer sets these on the card at once; with
// -renderheadless the stand-in device refuses each one, and nothing changes. So here they change nothing, and the plain picture is never made.
//
// THE SCREEN AS A WHOLE (ColourFillBackBuffer, CreateScreenShotImage and the video modes). A run with no screen has no picture to fill or to save and no adapter with
// sizes to list, so, as with -renderheadless on Windows (win32/d3_func.cpp): the fill does nothing, a screenshot says in the log that there is no picture to take, and the
// list of sizes is empty: no size to choose, the name of the card is empty and choosing a size says there is none. (render_gl_screen.cpp has the real ones, for avp_gl.)
//
// The OpenGL renderer (render_gl.cpp, render_gl_textures.cpp) has its own of all of these for avp_gl. This file is only built into avp_headless
// (cmake/avp_sources.cmake, AVP_SOURCES_RENDERER_NULL); the Windows game builds its Direct3D 9 renderer instead.

#include "3dc.h"
#include "vdb.h"               // ScreenDescriptorBlock: the screen's size, which the game reads
#include "renderer.h"
#include "TextureManager.h"
#include "ConfigFile.h"
#include "console.h"
#include "logstring.h"
#include "frame_timing.h"
#include "render_common.h"   // d3d: the renderer's record, which the start-up fills
#include "render_start.h"    // what every renderer makes at its start (render_start.cpp)
#include "VertexBuffer.h"
#include "IndexBuffer.h"
#include "VertexDeclaration.h"

// ---- STARTING, EACH FRAME, STOPPING (moved here unchanged from render_null.cpp, 2026-12-15) ----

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

// ---- THE CORNERS (VertexBuffer) ----

bool R_CreateVertexBuffer(class VertexBuffer &)
{
	return false;
}

bool R_ReleaseVertexBuffer(class VertexBuffer &)
{
	return true;
}

bool R_LockVertexBuffer(class VertexBuffer &, uint32_t, uint32_t, void **data, enum R_USAGE)
{
	// Whoever asked gets no place to write to, not an old one
	if (data)
	{
		*data = 0;
	}

	return false;
}

bool R_UnlockVertexBuffer(class VertexBuffer &)
{
	return false;
}

bool R_SetVertexBuffer(class VertexBuffer &)
{
	return false;
}

// ---- THE ORDER THE CORNERS ARE DRAWN IN (IndexBuffer) ----

bool R_CreateIndexBuffer(class IndexBuffer &)
{
	return false;
}

bool R_ReleaseIndexBuffer(class IndexBuffer &)
{
	return true;
}

bool R_LockIndexBuffer(class IndexBuffer &, uint32_t, uint32_t, uint16_t **data, enum R_USAGE)
{
	if (data)
	{
		*data = 0;
	}

	return false;
}

bool R_UnlockIndexBuffer(class IndexBuffer &)
{
	return false;
}

bool R_SetIndexBuffer(class IndexBuffer &)
{
	return false;
}

// ---- THE LAYOUT OF A CORNER (VertexDeclaration) ----

bool R_CreateVertexDeclaration(class VertexDeclaration *)
{
	return false;
}

bool R_SetVertexDeclaration(class VertexDeclaration &)
{
	return false;
}

bool R_ReleaseVertexDeclaration(class VertexDeclaration &)
{
	return true;
}

// ---- THE SHADERS ----
// None is made in a run with no screen (Direct3D 9: "nothing is compiled"), so every effect is kNullEffectID and the game never sets one. Each
// call still answers as the stand-in device does: making, setting and a number say no; unsetting says yes, as there is nothing to unset; letting
// go lets go of nothing.

bool R_CreateVertexShader(const std::string &, r_VertexShader &, VertexDeclaration *)
{
	return false;
}

bool R_CreatePixelShader(const std::string &, r_PixelShader &)
{
	return false;
}

bool R_SetVertexShader(r_VertexShader &)
{
	return false;
}

bool R_SetPixelShader(r_PixelShader &)
{
	return false;
}

bool R_UnsetVertexShader()
{
	return true;
}

bool R_UnsetPixelShader()
{
	return true;
}

void R_ReleaseVertexShader(r_VertexShader &)
{
}

void R_ReleasePixelShader(r_PixelShader &)
{
}

bool R_SetVertexShaderConstant(r_VertexShader &, uint32_t, enum SHADER_CONSTANT, const void *)
{
	return false;
}

bool R_SetPixelShaderConstant(r_PixelShader &, uint32_t, enum SHADER_CONSTANT, const void *)
{
	return false;
}

// ---- THE FRAME AND THE DRAWS ----
// A frame starts and ends with nothing to clear or close, as Direct3D 9's R_BeginScene and R_EndScene with no screen. Nothing is drawn: no list
// has buffers (above), so the game never asks, and a draw asked for anyway says no. The field of view is kept, because the game's own sums read it
// (the projection SetTransforms makes), and a run with no screen must work them out as one with a screen does.

bool R_BeginScene()
{
	return true;
}

bool R_EndScene()
{
	return true;
}

void R_ClearZBuffer()
{
}

void R_SetFov(uint32_t fov)
{
	d3d.fieldOfView = fov;
}

// The stand-in device can't be asked its count, so this is the one Direct3D 9 falls back on
uint32_t R_MostTrianglesInOneDraw()
{
	return 65535;
}

bool R_DrawIndexedPrimitive(uint32_t, uint32_t, uint32_t, uint32_t, uint32_t)
{
	return false;
}

bool R_DrawStripFromMemory(VertexDeclaration &, const void *, uint32_t, uint32_t)
{
	return false;
}

// ---- STRAIGHT TO THE CARD ----

void R_StraightSetPicture(uint32_t, texID_t, enum TEXTURE_ADDRESS_MODE)
{
}

void R_StraightSetFiltering(uint32_t, enum FILTERING_MODE_ID)
{
}

void R_StraightTakePictureOff(uint32_t)
{
}

void R_StraightSetTint(uint32_t)
{
}

void R_StraightTintFilled(bool)
{
}

void R_StraightDrawLines(bool)
{
}

// The level editor's plain picture: the card makes none, so nothing is set, and the answer is no (renderer.h)
bool R_SetPlainPicture(uint32_t)
{
	return false;
}

// ---- THE SCREEN AS A WHOLE (render_gl_screen.cpp is the OpenGL renderer's) ----

void ColourFillBackBuffer(int)
{
}

void CreateScreenShotImage()
{
	LogErrorString("Couldn't make a screenshot: a run with no screen has no picture to take");
}

uint32_t R_GetNumVideoModes()
{
	return 0;
}

void R_NextVideoMode()
{
}

void R_PreviousVideoMode()
{
}

std::string& R_GetVideoModeDescription()
{
	static std::string none = "no display mode";

	return none;
}

char* R_GetDeviceName()
{
	static char none[1] = { 0 };

	return none;
}

void R_SetCurrentVideoMode()
{
	Con_PrintError("No display mode to change to: a run with no screen lists none");
}
