// render_null_headless.cpp: the parts of the renderer that draws nothing (USE_NULL_RENDERER) that only the headless game has: its buffers, and what
// it sets straight on the card. Written 2026-12-15 for the AvP port.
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

#include "renderer.h"
#include "console.h"
#include "logstring.h"
#include "VertexBuffer.h"
#include "IndexBuffer.h"
#include "VertexDeclaration.h"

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

// ---- THE MATRIX (a vertex shader's numbers) ----

bool R_SetVertexShaderConstant(r_VertexShader &, uint32_t, enum SHADER_CONSTANT, const void *)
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
