// render_null_headless.cpp: the parts of the renderer that draws nothing (USE_NULL_RENDERER) that only the headless game has: its start and its
// frames, its buffers, its shaders, its draws, and what it sets straight on the card. Written 2026-12-15 for the AvP port.
//
// THE BUFFERS. The game keeps the corners of what it draws in buffers (VertexBuffer, IndexBuffer), each with a layout (VertexDeclaration), and hands
// the renderer the matrix it draws them with (R_SetVertexShaderConstant). A run with no screen has no card to keep any of it, so here, as with the
// Direct3D 9 renderer and -renderheadless (avpx/renderer/direct3d9/d3_func.cpp, which asks its stand-in device, render_tripwire.h), nothing is made:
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
// sizes to list, so, as with -renderheadless on Windows (avpx/renderer/direct3d9/d3_func.cpp): the fill does nothing, a screenshot says in the log that there is no picture to take, and the
// list of sizes is empty: no size to choose, the name of the card is empty and choosing a size says there is none. (render_gl_screen.cpp has the real ones, for avp_gl.)
//
// THE PICTURES (renderer.h's R_ texture calls). A run with no screen has no card to hold a picture, but the game still makes the pictures its files are read into, and
// checks them. So, as avpx/renderer/direct3d9/d3_func.cpp does with -renderheadless (render_tripwire.h's memory picture), each is made in memory at the size asked: it holds nothing
// until the game locks it, when it is given a buffer of width x height x bytes a pixel, and the buffer goes when the game unlocks. What a card does that this can't, it
// refuses, as the stand-in device does: a picture with its smaller copies, a picture from an image file, and setting a picture to draw with.
//
// The OpenGL renderer (render_gl.cpp, render_gl_textures.cpp) has its own of all of these for avp_gl. This file is only built into avp_headless
// (cmake/avp_sources.cmake, AVP_SOURCES_RENDERER_NULL); the Windows game builds its Direct3D 9 renderer instead.

#include "3dc.h"
#include "vdb.h"               // ScreenDescriptorBlock: the screen's size, which the game reads
#include "renderer.h"
#include "TextureManager.h"
#include "ConfigFile.h"
#include "screen_size.h"   // the settings' screen size, held to what a screen can be
#include "console.h"
#include "logstring.h"
#include "frame_timing.h"
#include "render_common.h"   // d3d: the renderer's record, which the start-up fills
#include "render_start.h"    // what every renderer makes at its start (render_start.cpp)
#include "VertexBuffer.h"
#include "IndexBuffer.h"
#include "VertexDeclaration.h"
#include "texture_relief.h"   // textureRelief
#include "avpx_fall_card.h"   // the waterfall sheets' card side, which this renderer answers with nothing
#include "avpx_rain_card.h"   // the rain's card side, which this renderer answers with nothing
#include "avpx_water_draw.h"   // the water's card side, which this renderer answers with nothing
#include "render_gl_underwater.h"   // the look under the water's OpenGL side, which this renderer answers with nothing
#include "star_globe.h"   // the star globe, which this renderer draws nothing of
#include "editor_sky_map.h"   // the level editor's Sky Map, which this renderer draws nothing of

#include <new>
#include <stdint.h>
#include <string>

// ---- STARTING, EACH FRAME, STOPPING (moved here unchanged from render_null.cpp, 2026-12-15) ----

// The start. What avpx/renderer/direct3d9/d3_func.cpp does with no screen, less what needs Direct3D: the screen's size from the settings file, the two
// pictures' ids, and yes.
bool InitialiseDirect3D()
{
	Con_PrintMessage("Starting the renderer that draws nothing (render_null.cpp): a run with no screen");

	// The size the player chose, as the Direct3D 9 renderer reads it. Nothing is drawn at it, but the game reads it back: where the
	// middle of the screen is, how far the view reaches to each side.
	// The settings file is outside input: a size no screen can have (0, a minus number, too large) is refused here and 800 x 600 is used (screen_size.h)
	int heldWidth = 0, heldHeight = 0;

	if (!ScreenSize_FromSettings(Config_GetInt("[VideoMode]", "Width", kScreenWidthByDefault), Config_GetInt("[VideoMode]", "Height", kScreenHeightByDefault), &heldWidth, &heldHeight))
	{
		LogErrorString("The renderer that draws nothing can't use the screen size in the settings, so it uses 800 x 600");
	}

	uint32_t const width  = (uint32_t)heldWidth;
	uint32_t const height = (uint32_t)heldHeight;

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
	// avpx/renderer/direct3d9/d3_func.cpp's kDefaultFOV), the screen's shape, and a card that has no shader and no dynamic picture, as the stand-in device of a Windows run with no screen has none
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

	// Relief pictures are only ever read by the surface pictures, and a card that can't draw those turns them off (MakeTheSurfacePictures in avpx/renderer/direct3d9/d3_func.cpp). This one
	// draws nothing, so it does too: without it the relief's flat picture was made here, one picture more than the Direct3D game makes with no screen (105 against 104).
	textureRelief.TurnOff();

	Con_PrintMessage("\t Resolution set: " + std::to_string(width) + " x " + std::to_string(height) + ", and nothing is drawn at it");

	return true;
}

// A frame is finished. Nothing is shown and no screen is saved: only the frame's timing goes on, as for a frame shown, as on Windows with
// no screen.
void FlipBuffers()
{
	FrameTiming_FrameShown();
}

void HeadlessPictures_Report();   // below, with the pictures

// The end. The pictures' records go, as on Windows; there is nothing else to let go of.
void ReleaseDirect3D()
{
	// The same line, in the same words, as the Direct3D 9 run with no screen writes (render_tripwire.cpp, Tripwire_Report)
	HeadlessPictures_Report();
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

// The second and third vertex stream (renderer.h): nothing is drawn here, so nothing is kept
bool R_SetVertexStream(uint32_t stream, class VertexBuffer *)
{
	return stream >= 1 && stream <= 2;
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

void R_StraightTintLit(bool)
{
}

void R_BeginEditorTintPass(bool, float)
{
}

void R_EndEditorTintPass()
{
}

void R_BeginEditorFlatPass(float)
{
}

void R_EndEditorFlatPass()
{
}

void R_BeginEditorOrthoPass(int, int, int, int)
{
}

void R_EditorOrthoScissor(int, int, int, int)
{
}

void R_EndEditorOrthoPass()
{
}

bool R_DrawLinesFromMemory(VertexDeclaration &, const void *, uint32_t, uint32_t)
{
	return false;
}

bool R_DrawListFromMemory(VertexDeclaration &, const void *, uint32_t, uint32_t)
{
	return false;
}

void R_EditorGroupPixelsCollect(void (*)(int, int))
{
}

void R_EditorGroupPixelsBegin(int)
{
}

void R_EditorGroupPixelsEnd()
{
}

void R_StraightDrawLines(bool)
{
}

void R_StraightBoxViewport(int, int, int, int)
{
}

void R_StraightWholeViewport()
{
}

void R_StraightClearBox(int, int, int, int, unsigned int, bool)
{
}

// The level editor's plain picture: the card makes none, so nothing is set, and the answer is no (renderer.h)
bool R_SetPlainPicture(uint32_t)
{
	return false;
}

// The level editor's pictures on stage 0: the card makes none (renderer.h)
bool R_SetEditorPictureOnStage(int, unsigned int, const unsigned int *, int, int)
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

// ---- THE PICTURES (the R_ texture calls; the header comment says how) ----

// What an r_Texture points at in this program: a picture of this size, with its pixels only while the game has it locked
struct RendererThing
{
	uint32_t width;
	uint32_t height;
	uint32_t bytesPerPixel;
	uint8_t *pixels;
};

namespace
{
	uint32_t const kMostPictureSide = 16384;   // the most a card takes on a side: a picture asked bigger is refused, as a card refuses it (render_tripwire.cpp)
	uint32_t const kMaxTextureStages = 8;
	uint64_t picturesMade = 0;
	uint64_t picturesLetGo = 0;

	// A picture of this size in memory, or 0 for a side of 0 or past 16384, a count of bytes a pixel that isn't 1, 2 or 4, or no memory. Nothing is held until it is locked.
	RendererThing *MakeAPicture(uint32_t width, uint32_t height, uint32_t bytesPerPixel)
	{
		if (width == 0 || height == 0 || width > kMostPictureSide || height > kMostPictureSide || (bytesPerPixel != 1 && bytesPerPixel != 2 && bytesPerPixel != 4))
		{
			return 0;
		}

		RendererThing *const picture = new (std::nothrow) RendererThing;

		if (picture)
		{
			picture->width = width;
			picture->height = height;
			picture->bytesPerPixel = bytesPerPixel;
			picture->pixels = 0;
			picturesMade++;
		}

		return picture;
	}

	// Gives the picture back, with whatever the game left locked in it
	void LetGoOfAPicture(RendererThing *picture)
	{
		delete[] picture->pixels;
		delete picture;
		picturesLetGo++;
	}

	// The buffer of a lock: the picture's whole size, once at a time, zeroed so nothing the game reads from it is whatever the memory held before. 16384 x 16384 x 4 bytes at
	// the most, worked out in 64 bits so the sum can't wrap. False when it is locked already or there is no memory, as a card refuses.
	bool LockAPicture(RendererThing *picture, uint8_t **data, uint32_t *pitch)
	{
		if (!picture || picture->pixels)
		{
			return false;
		}

		uint64_t const size = (uint64_t)picture->width * picture->height * picture->bytesPerPixel;

		picture->pixels = new (std::nothrow) uint8_t[(size_t)size]();

		if (!picture->pixels)
		{
			return false;
		}

		*data = picture->pixels;
		*pitch = picture->width * picture->bytesPerPixel;
		return true;
	}
}

// The count of pictures, in the words of the Direct3D 9 run with no screen (render_tripwire.cpp), so the two logs can be set side by side
void HeadlessPictures_Report()
{
	LogString("headless: pictures made in memory " + std::to_string(picturesMade) + ", let go of " + std::to_string(picturesLetGo) + " (the rest are still held as the game ends)");
}

// For the stall list: the first time a texture is used is when the card would get its copy of it (as avpx/renderer/direct3d9/d3_func.cpp)
void NoteTextureUse(texID_t textureID)
{
	if (FrameTiming_TextureIsNew(textureID))
	{
		uint32_t width = 0, height = 0;
		Tex_GetDimensions(textureID, width, height);
		FrameTiming_NoteNewTexture(Tex_GetName(textureID).c_str(), width * height * 4);
	}
}

// Setting a picture to draw with: nothing is drawn, so the stand-in device refuses it, and says so as the Direct3D 9 run does
bool R_SetTexture(uint32_t stage, texID_t textureID)
{
	if (stage > kMaxTextureStages - 1)
	{
		Con_PrintError("Invalid texture stage: " + std::to_string(stage) + " set for texture: " + Tex_GetName(textureID));
		return false;
	}

	NoteTextureUse(textureID);
	Con_PrintError("Unable to set texture: " + Tex_GetName(textureID));
	return false;
}

// No picture is ever set, so there is none to forget or to take off a stage
void R_ForgetTexture(uint32_t)
{
}

void R_UnsetTexture(texID_t)
{
}

bool R_LockTexture(Texture &texture, uint8_t **data, uint32_t *pitch, enum TextureLock lockType)
{
	if (lockType != TextureLock_Normal && lockType != TextureLock_Discard)
	{
		Con_PrintError("Unknown texture lock type");
		return false;
	}

	if (!data || !pitch || !LockAPicture(texture.texture, data, pitch))
	{
		Con_PrintError("Unable to lock texture");

		if (data)
		{
			*data = 0;
		}

		if (pitch)
		{
			*pitch = 0;
		}

		return false;
	}

	return true;
}

bool R_UnlockTexture(Texture &texture)
{
	if (!texture.texture || !texture.texture->pixels)
	{
		Con_PrintError("Unable to unlock texture");
		return false;
	}

	delete[] texture.texture->pixels;
	texture.texture->pixels = 0;
	return true;
}

// A picture with all its smaller copies, and its locks: a card has to be asked what it can hold, and the stand-in device refuses. Whoever asked gets no place to write to.
bool R_CreateTextureWithCopies(uint32_t, uint32_t, Texture &texture)
{
	texture.texture = 0;
	return false;
}

bool R_CreateDxt5TextureWithCopies(uint32_t, uint32_t, uint32_t, Texture &texture)
{
	texture.texture = 0;
	return false;
}

bool R_LockTextureCopy(Texture &, uint32_t, uint8_t **data, uint32_t *pitch)
{
	if (data)
	{
		*data = 0;
	}

	if (pitch)
	{
		*pitch = 0;
	}

	return false;
}

bool R_UnlockTextureCopy(Texture &, uint32_t)
{
	return false;
}

// A picture from an image file: the decoder is the card's (D3DX), so a run with no screen makes none, as the stand-in device refuses it
bool R_CreateTextureFromFile(const std::string &, Texture &texture)
{
	texture.texture = 0;
	return false;
}

// A picture at the size asked, as avpx/renderer/direct3d9/d3_func.cpp makes one with no screen: the same refusals, the same numbers in Texture
bool R_CreateTexture(uint32_t width, uint32_t height, uint32_t bitsPerPixel, enum TextureUsage usageType, Texture &texture)
{
	// ensure this will be 0 unless we successfully create it
	texture.texture = 0;

	switch (usageType)
	{
		case TextureUsage_Normal:
		case TextureUsage_Dynamic:
		{
			break;
		}
		// A picture drawn into keeps its see-through, so it is 32 bits a pixel only
		case TextureUsage_RenderTarget:
		{
			if (bitsPerPixel != 32)
			{
				Con_PrintError("A texture drawn into (" + texture.name + ") is 32 bits a pixel only, so it's left out");
				return false;
			}

			break;
		}
		default:
		{
			Con_PrintError("Invalid texture usageType value in R_CreateTexture()");
			return false;
		}
	}

	if (bitsPerPixel != 32 && bitsPerPixel != 16 && bitsPerPixel != 8)
	{
		Con_PrintError("Invalid bitsPerPixel value in R_CreateTexture()");
		return false;
	}

	RendererThing *const picture = MakeAPicture(width, height, bitsPerPixel / 8);

	if (!picture)
	{
		Con_PrintError("A run with no screen can't hold texture " + texture.name + " at " + std::to_string(width) + " x " + std::to_string(height) + ", so it's left out");
		return false;
	}

	texture.bitsPerPixel = bitsPerPixel;
	texture.width  = width;
	texture.height = height;
	texture.realWidth  = width;
	texture.realHeight = height;
	texture.usage   = usageType;
	texture.texture = picture;
	texture.isValid = true;

	return true;
}

void R_ReleaseTexture(Texture &texture)
{
	if (texture.texture)
	{
		LetGoOfAPicture(texture.texture);
		texture.texture = 0;
	}
}

// The menu's big font picture: made at its size (the game's own, or the demo's), four bytes a pixel. Its letters are not written into it: nothing reads them back.
extern bool IsDemoVersion();

bool R_CreateTallFontTexture(AVPTEXTURE &, enum TextureUsage usageType, Texture &texture)
{
	texture.texture = 0;

	if (usageType != TextureUsage_Normal && usageType != TextureUsage_Dynamic)
	{
		Con_PrintError("Invalid texture usageType value in R_CreateTallFontTexture");
		return false;
	}

	// the size of the font's letters as the game has them, and of the square picture they are rearranged into (avpx/renderer/direct3d9/d3_func.cpp)
	uint32_t const width = IsDemoVersion() ? 240 : 450;
	uint32_t const height = IsDemoVersion() ? 160 : 495;
	uint32_t const padSide = IsDemoVersion() ? 256 : 512;

	RendererThing *const picture = MakeAPicture(padSide, padSide, 4);

	if (!picture)
	{
		LogErrorString("A run with no screen can't hold the menu font's picture");
		return false;
	}

	texture.texture = picture;
	texture.bitsPerPixel = 32;
	texture.width  = width;
	texture.height = height;
	texture.realWidth  = padSide;
	texture.realHeight = padSide;
	texture.usage = usageType;

	return true;
}

// Takes the pure red out of a picture, as avpx/renderer/direct3d9/d3_func.cpp does: to take away the red grid round the small font's letters
void DeRedTexture(Texture &texture)
{
	uint8_t *srcPtr = NULL;
	uint32_t pitch = 0;

	if (texture.bitsPerPixel != 32 || !R_LockTexture(texture, &srcPtr, &pitch, TextureLock_Normal))
	{
		Con_PrintError("DeRedTexture call failed - can't lock texture");
		return;
	}

	// byte order of an A8R8G8B8 picture in memory, as the game writes it
	enum
	{
		BO_BLUE,
		BO_GREEN,
		BO_RED
	};

	for (uint32_t y = 0; y < texture.height; y++)
	{
		uint8_t *destPtr = srcPtr + (size_t)y * pitch;

		for (uint32_t x = 0; x < texture.width; x++)
		{
			if ((destPtr[BO_RED] == 255) && (destPtr[BO_BLUE] == 0) && (destPtr[BO_GREEN] == 0))
			{
				destPtr[BO_RED] = 0;   // set to black
			}

			destPtr += sizeof(uint32_t);   // move over an entire 4 byte pixel
		}
	}

	R_UnlockTexture(texture);
}

// ---- AvPx'S RAIN, WATERFALLS AND WATER on the card: a run with no screen draws none ----

// The drops are made for the card by the game (d3d_render.cpp) into whatever sink the renderer gives, and drawn when a renderer asks; with no screen there is no card to
// hold them, as the Direct3D 9 game with -renderheadless makes none (its draws are Direct3D's own and are not run with the stand-in device).
void AvPxRainGL_Make(int)
{
}

void AvPxRainGL_Draw(const char *, size_t, int, double)
{
}

void AvPxRainGL_Forget()
{
}

// The star globe (star_globe.h; Direct3D 9's is star_globe.cpp, OpenGL's render_gl_star_globe.cpp): this renderer draws nothing, so nothing is drawn and nothing is held
bool StarGlobe_Draw(IDirect3DDevice9 *, unsigned int, bool)
{
	return false;
}

void StarGlobe_LetGo()
{
}

// The level editor's Sky Map (editor_sky_map.h; Direct3D 9's is direct3d9/editor_sky_map.cpp, OpenGL's render_gl_editor_sky_map.cpp): this renderer draws nothing, so the editor's balls and
// star globe are not kept, a ball's picture is refused, and R_EditorSkyMapDrawable says false, which sky_map_balls.cpp asks at every frame (it then draws no balls and says so)
void R_SetEditorStarGlobe(bool, unsigned int)
{
}

void R_SetEditorBalls(const EditorBall *, int)
{
}

bool R_SetEditorBallWrap(int, const unsigned char *, size_t)
{
	return false;
}

bool R_EditorSkyMapDrawable(void)
{
	return false;
}

void EditorSkyMap_Draw(int)
{
}

void AvPxFallGL_Draw(const AvPxFallSheet *, size_t)
{
}

bool AvPxWaterGL_MakeGrid(const int *, int)
{
	return false;
}

uint32_t AvPxWaterGL_MakeStream(const void *, size_t)
{
	return 0;
}

void AvPxWaterGL_ReleaseStream(uint32_t)
{
}

bool AvPxWaterGL_LitReady()
{
	return false;
}

bool AvPxWaterGL_SunReady()
{
	return false;
}

bool AvPxWaterGL_Begin(const AvPxWaterLitFrame *)
{
	return false;
}

bool AvPxWaterGL_Surface(const AvPxWaterSurfaceNumbers &)
{
	return false;
}

bool AvPxWaterGL_Tile(uint32_t, const AvPxWaterTileNumbers &, const AvPxWaterLitTile *)
{
	return false;
}

bool AvPxWaterGL_Area(const float *, int, uint32_t, uint32_t)
{
	return false;
}

void AvPxWaterGL_End()
{
}

// ---- THE LOOK UNDER THE WATER on the card: a run with no screen draws none (underwater_view.cpp asks Ready first and does nothing more while it is false) ----

namespace UnderwaterGL
{
	bool Ready()
	{
		return false;
	}

	bool LookMade()
	{
		return false;
	}

	bool CopyFrame(int *, int *)
	{
		return false;
	}

	bool MakePlaceTone(double)
	{
		return false;
	}

	bool PictureAverage(texID_t, float *)
	{
		return false;
	}

	bool DepthUsable(const void *)
	{
		return false;
	}

	void Draw(const Look &)
	{
	}

	void LookStartsAgain()
	{
	}

	void LetGo()
	{
	}
}

// ---- THE SURFACE PICTURES (surface_pictures.h): Relief and the per-pixel lights read them. None is made, as nothing is drawn (the OpenGL renderer's are render_gl_surface_pictures.cpp) ----

#include "surface_pictures.h"

bool SurfacePictures_CardCanDrawThem(LPDIRECT3DDEVICE9)
{
	return false;
}

bool SurfacePictures_Ready(LPDIRECT3DDEVICE9)
{
	return false;
}

bool SurfacePictures_ReliefCouldRun()
{
	return false;
}

bool SurfacePictures_ReliefCanRun()
{
	return false;
}

bool SurfacePictures_LastDrawWasFromBuffer()
{
	return false;
}

void SurfacePictures_Release()
{
}

bool SurfacePictures_Draw(LPDIRECT3DDEVICE9, IDirect3DSurface9 *, const float *, bool, bool, bool, bool, bool)
{
	return false;
}

void SurfacePictures_SetReliefConstants(LPDIRECT3DDEVICE9, const float *, bool)
{
}

void SurfacePictures_ShowNormals(LPDIRECT3DDEVICE9)
{
}

bool SurfacePictures_DrawWalls(LPDIRECT3DDEVICE9, IDirect3DSurface9 *, bool)
{
	return false;
}

IDirect3DTexture9 *SurfacePictures_Normal()
{
	return 0;
}

IDirect3DTexture9 *SurfacePictures_Colour()
{
	return 0;
}

// The words surface_pictures.cpp gives before its first frame
const char *SurfacePictures_ShaderUsedLast()
{
	return "nothing yet";
}

// ---- THE PICTURES THE OPENGL RENDERER DRAWS INTO (render_gl_targets.h, render_gl_surface_pictures.h): the game's shared code names them, so a program that draws nothing answers them: none is made ----

#include "render_gl_surface_pictures.h"
#include "render_gl_passes.h"

GLTargetId GLTarget_Create(const GLTargetSpec &)
{
	return 0;
}

GLTargetId GLTarget_CreateDistancePicture(int, int)
{
	return 0;
}

GLTargetId GLTarget_CreateSurfacePictures(int, int, GLTargetId)
{
	return 0;
}

GLTargetId GLTarget_CreateShadowMask(int, int)
{
	return 0;
}

GLTargetId GLTarget_CreateLightTotal(int, int)
{
	return 0;
}

bool GLTarget_CanDrawInto(GLTargetColour)
{
	return false;
}

void GLTarget_Release(GLTargetId)
{
}

void GLTarget_ReleaseAll(void)
{
}

bool GLTarget_Bind(GLTargetId id)
{
	return id == 0;
}

void GLTarget_BindScreen(void)
{
}

GLTargetId GLTarget_Bound(void)
{
	return 0;
}

unsigned int GLTarget_Colour(GLTargetId, int)
{
	return 0;
}

void *GLTarget_PictureHandle(GLTargetId, int)
{
	return 0;
}

unsigned int GLTarget_TextureOfHandle(const void *)
{
	return 0;
}

bool GLTarget_WhichPicture(const void *, GLTargetId *, int *)
{
	return false;
}

bool GLTarget_Size(GLTargetId, int *, int *)
{
	return false;
}

bool GLTarget_ClearColour(GLTargetId, int, float, float, float, float)
{
	return false;
}

bool GLTarget_CopyWorldDepth(GLTargetId)
{
	return false;
}

bool GLTarget_CopyScreenToColour(GLTargetId, int, bool)
{
	return false;
}

bool GLTarget_Copy(GLTargetId, GLTargetId, bool)
{
	return false;
}

void GLSurfacePictures_Start(void)
{
}

void GLSurfacePictures_End(void)
{
}

bool GLSurfacePictures_MakeTargets(void)
{
	return false;
}

GLTargetId GLSurfacePictures_DistanceTarget(void)
{
	return 0;
}

GLTargetId GLSurfacePictures_Target(void)
{
	return 0;
}

IDirect3DTexture9 *GLSurfacePictures_DistanceHandle(void)
{
	return 0;
}

bool GLSurfacePictures_ClearDistance(void)
{
	return false;
}

bool GLSurfacePictures_Empty(void)
{
	return false;
}

// The shaders' registers (render_gl_passes.h), which the game's shared code sets for the solids drawn through the heights: no shader here, nothing to set
bool RenderGL_SetVertexRegisters(uint32_t, const float *, uint32_t)
{
	return false;
}

void RenderGL_SetStageReadsSmallerCopies(uint32_t, bool)
{
}

// The card's clock (frame_timing.h's CardClock_*; added 2026-12-15 for the AvP port): there is no card here, so no clock, and nothing is timed on one
bool CardClock_Make(int)
{
	return false;
}

void CardClock_Mark(int)
{
}

int CardClock_Read(int, uint64_t *)
{
	return -1;
}

void CardClock_Release()
{
}
