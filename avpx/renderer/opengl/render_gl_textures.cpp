// render_gl_textures.cpp: the game's R_ texture calls (renderer.h) answered with OpenGL 1.1. Written 2026-12-15 for the AvP port.
//
// WHAT IT IS. The game makes its pictures with R_CreateTexture and the rest, writes their pixels by locking them in Direct3D's byte order, and sets them for
// drawing with R_SetTexture. avpx/renderer/direct3d9/d3_func.cpp answers all that with Direct3D 9; this answers it with gl_picture.h's pictures (the bytes kept, sent to an
// OpenGL texture when the game unlocks), through the same calls, so the game's own files are built once for both. What a call does, it does as d3_func.cpp's
// does: the same numbers in Texture, the same refusals, the same messages. Where OpenGL 1.1 can't, the call says so and gives back false, which the game
// handles as it does a card that can't: a picture drawn into (TextureUsage_RenderTarget) and a picture from an image file are not made yet (the picture
// is then the missing picture, or none). A picture in DXT5 (a planet's or a moon's) is made as gl_picture.h's GLPicture_MakeDxt5 says.
//
// WHAT COMES IN IS CHECKED (Tao 3). Every size, bit count and number of copies comes from level files and is checked by GLPicture_Make before a byte is
// made; a font picture's and a game picture's own sizes are checked here against the bytes they come with before one is read.
//
// STAGES. A core profile context has no fixed pipeline, so a stage is only a record here: the renderer that draws binds the pictures it needs from RenderGL_StagePictureName
// (stage 0 is also bound in OpenGL, so a draw with one picture finds it there).

#ifdef _WIN32
#include <windows.h>   // Windows' own GL/gl.h needs its names (APIENTRY, WINGDIAPI)
#endif
#include <GL/gl.h>

#include "3dc.h"
#include "renderer.h"
#include "TextureManager.h"
#include "renderStates.h"
#include "aw.h"
#include "console.h"
#include "logstring.h"
#include "frame_timing.h"
#include "menu_gfx.hpp"
#include "gl_picture.h"
#include "platform_gl.h"
#include "render_gl_textures.h"
#include "render_gl_binds.h"   // RenderGL_ForgetTheBinds: stage 0 is bound here behind the renderer's back
#include "render_gl_passes.h"  // RenderGL_SetStagePicture, RenderGL_TakeStagePictureOff: the level editor's plain picture is a picture set on stage 0 itself

#ifndef GL_CLAMP_TO_EDGE
#define GL_CLAMP_TO_EDGE 0x812F   // what Windows' OpenGL 1.1 header doesn't name: a core profile context has no GL_CLAMP
#endif

#include <string>
#include <vector>

// Whether the game running is the demo (the game's own answer)
extern bool IsDemoVersion();
// The font of the intro screens, whose picture is made here from its bytes
extern AVPIndexedFont IntroFont_Light;

// What the pictures' file keeps for itself: the picture on each stage, how each stage wraps, and how many pictures were made
namespace
{
	// The most stages a picture may be set on
	const uint32_t kMaxTextureStages = 8;
	// The picture number that means "not known": what a stage holds before anything is set on it, or after it is forgotten
	texID_t const kTextureNotKnown = (texID_t)-1;

	// byte order of an A8R8G8B8 picture in memory, as the game writes it
	enum
	{
		BO_BLUE,
		BO_GREEN,
		BO_RED,
		BO_ALPHA
	};

	// The picture the game last set on each stage
	texID_t setTexture[kMaxTextureStages] = { kTextureNotKnown, kTextureNotKnown, kTextureNotKnown, kTextureNotKnown, kTextureNotKnown, kTextureNotKnown, kTextureNotKnown, kTextureNotKnown };
	// How each stage's picture wraps at its edges: repeated or clamped
	TEXTURE_ADDRESS_MODE wrapOfStage[kMaxTextureStages] = { TEXTURE_WRAP, TEXTURE_WRAP, TEXTURE_WRAP, TEXTURE_WRAP, TEXTURE_WRAP, TEXTURE_WRAP, TEXTURE_WRAP, TEXTURE_WRAP };

	// How many pictures were made and how many bytes they hold, said in the log every 64 pictures, so a log shows the level's pictures reached OpenGL
	uint32_t picturesMade = 0;
	// The bytes of the pictures made so far
	uint64_t bytesMade = 0;
	// How many pictures were refused
	uint32_t picturesRefused = 0;

	// The renderer's picture a game Texture holds
	GLPicture *PictureOf(const Texture &texture)
	{
		return reinterpret_cast<GLPicture *>(texture.texture);
	}

	// A picture's name for a number the texture manager may or may not have. Numbers it doesn't have give 0.
	GLPicture *PictureOfNumber(texID_t number)
	{
		if (number == kTextureNotKnown)
		{
			return 0;
		}

		return reinterpret_cast<GLPicture *>(Tex_GetTexture(number));
	}

	// OpenGL can't be asked for anything without a context: the game makes its pictures after the window, and says so if it doesn't
	bool TheContextIsThere(const char *forWhat)
	{
		if (!PlatformGL_IsReady())
		{
			Con_PrintError(std::string("There is no OpenGL context to make a picture with: ") + forWhat);
			return false;
		}

		return true;
	}

	// Makes a picture of the kind the game asked for and fills Texture in as d3_func.cpp does. False, with the message, if it can't be made. dxt5: a picture in
	// DXT5 (GLPicture_MakeDxt5), which says 8 bits a pixel as d3_func.cpp's does.
	bool MakeInto(uint32_t width, uint32_t height, uint32_t bitsPerPixel, uint32_t levels, bool exactSize, enum TextureUsage usage, Texture &texture, bool dxt5 = false)
	{
		std::string why;
		GLPicture *const picture = dxt5 ? GLPicture_MakeDxt5(width, height, levels, &why) : GLPicture_Make(width, height, bitsPerPixel, levels, exactSize, &why);

		if (!picture)
		{
			picturesRefused++;
			Con_PrintError("This OpenGL can't hold texture " + texture.name + " at " + std::to_string(width) + " x " + std::to_string(height) + ", so it's left out: " + why);
			return false;
		}

		texture.bitsPerPixel = (uint8_t)bitsPerPixel;
		texture.width = (uint16_t)width;
		texture.height = (uint16_t)height;
		texture.realWidth = (uint16_t)GLPicture_RealWidth(picture);
		texture.realHeight = (uint16_t)GLPicture_RealHeight(picture);
		texture.usage = usage;
		texture.texture = reinterpret_cast<r_Texture>(picture);
		texture.isValid = true;

		picturesMade++;
		bytesMade += (uint64_t)texture.realWidth * texture.realHeight * (bitsPerPixel / 8);

		if (picturesMade % 64 == 0)
		{
			LogString("OpenGL: " + std::to_string(picturesMade) + " pictures made so far, " + std::to_string(bytesMade / (1024 * 1024)) + " MB of them, " + std::to_string(picturesRefused) + " refused");
		}

		return true;
	}

	// THE LEVEL EDITOR'S PLAIN PICTURE (R_SetPlainPicture): one pixel of one colour, made the first time it is asked for and written again when its colour changes. It is
	// put on stage 0 as a picture the renderer holds itself (RenderGL_SetStagePicture), so the next picture the game sets on stage 0 takes it off (BindOnStage), as a
	// Direct3D SetTexture takes the plain texture off.
	GLPicture *plainPicture = 0;
	// The colour (0xAARRGGBB, plus 1) the plain picture was last written with; 0 before it is made
	uint32_t plainColour = 0;
	// Whether the plain picture is what stage 0 holds now
	bool plainIsOnStageZero = false;

	// OpenGL's own wrap word for the game's
	GLint WrapWord(TEXTURE_ADDRESS_MODE mode)
	{
		return mode == TEXTURE_WRAP ? GL_REPEAT : GL_CLAMP_TO_EDGE;
	}

	// Binds a picture on stage 0 and gives it the wrap the stage has. The other stages are kept, not bound.
	void BindOnStage(uint32_t stage, texID_t number)
	{
		setTexture[stage] = number;

		if (stage == 0 && plainIsOnStageZero)
		{
			plainIsOnStageZero = false;
			RenderGL_TakeStagePictureOff(0);   // the game's picture is read on stage 0 again
		}

		if (stage != 0 || !PlatformGL_IsReady())
		{
			return;
		}

		GLPicture *const picture = PictureOfNumber(number);
		GLuint const name = GLPicture_Name(picture);

		glBindTexture(GL_TEXTURE_2D, name);
		RenderGL_NoteStageZeroPicture(name);   // stage 0 is bound here, past the renderer: it notes the picture (render_gl_binds.h)

		if (name != 0)
		{
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, WrapWord(wrapOfStage[0]));
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, WrapWord(wrapOfStage[0]));
		}
	}
}

// The OpenGL texture name of one of the game's pictures by its number; 0 for a number it does not have
unsigned int RenderGL_PictureName(texID_t picture)
{
	return GLPicture_Name(PictureOfNumber(picture));
}

// The OpenGL texture name of the picture set on a stage; 0 for none or a stage that is not one
unsigned int RenderGL_StagePictureName(uint32_t stage)
{
	return stage < kMaxTextureStages ? GLPicture_Name(PictureOfNumber(setTexture[stage])) : 0;
}

// Whether the picture on a stage is clamped at its edges (true) or repeated (false)
bool RenderGL_StageIsClamped(uint32_t stage)
{
	return stage < kMaxTextureStages && wrapOfStage[stage] == TEXTURE_CLAMP;
}

// For the stall list: the first time a texture is used is when the card gets its copy of it
void NoteTextureUse(texID_t textureID)
{
	if (FrameTiming_TextureIsNew(textureID))
	{
		uint32_t width = 0, height = 0;
		Tex_GetDimensions(textureID, width, height);
		FrameTiming_NoteNewTexture(Tex_GetName(textureID).c_str(), width * height * 4);
	}
}

// Sets a picture on a stage (0 to 7); false, and says so on the console, for a stage that is not one. Does nothing when it is set already.
bool R_SetTexture(uint32_t stage, texID_t textureID)
{
	if (stage > kMaxTextureStages - 1)
	{
		Con_PrintError("Invalid texture stage: " + std::to_string(stage) + " set for texture: " + Tex_GetName(textureID));
		return false;
	}

	// already set
	if (setTexture[stage] == textureID)
	{
		return true;
	}

	NoteTextureUse(textureID);
	BindOnStage(stage, textureID);
	return true;
}

// For a stage other code draws with directly, past R_SetTexture: what is remembered of it can't be trusted, so the next R_SetTexture on it gives its picture
void R_ForgetTexture(uint32_t stage)
{
	if (stage < kMaxTextureStages)
	{
		setTexture[stage] = kTextureNotKnown;
	}
}

// Takes a picture off every stage that holds it, because the picture is going
void R_UnsetTexture(texID_t textureID)
{
	for (uint32_t stage = 0; stage < kMaxTextureStages; stage++)
	{
		if (setTexture[stage] == textureID)
		{
			setTexture[stage] = NO_TEXTURE;
		}
	}
}

// A picture on a stage, wrapped or clamped both ways, past the record R_SetTexture keeps (RenderList.cpp puts the card back itself)
void R_StraightSetPicture(uint32_t stage, texID_t textureID, enum TEXTURE_ADDRESS_MODE addressing)
{
	if (stage >= kMaxTextureStages)
	{
		return;
	}

	wrapOfStage[stage] = addressing;
	BindOnStage(stage, textureID);
}

// Changes how a stage wraps its picture; the picture on stage 0 takes the new wrap at once
void ChangeTextureAddressMode(uint32_t samplerIndex, enum TEXTURE_ADDRESS_MODE textureAddressMode)
{
	if (samplerIndex >= kMaxTextureStages || wrapOfStage[samplerIndex] == textureAddressMode)
	{
		return;
	}

	wrapOfStage[samplerIndex] = textureAddressMode;

	// the picture on the stage takes the new wrap at once (stage 0 is the one OpenGL 1.1 has)
	if (samplerIndex == 0 && PlatformGL_IsReady() && setTexture[0] != kTextureNotKnown)
	{
		BindOnStage(0, setTexture[0]);
	}
}

// Makes a picture of 8, 16 or 32 bits a pixel for the game to write. A picture drawn into (render target) is not made here. False, with a message, for a usage or a bit count that is not one, when there is no context, or when the picture is refused.
bool R_CreateTexture(uint32_t width, uint32_t height, uint32_t bitsPerPixel, enum TextureUsage usageType, Texture &texture)
{
	// ensure this will be 0 unless we successfully create it
	texture.texture = 0;

	switch (usageType)
	{
		case TextureUsage_Normal:
		case TextureUsage_Dynamic:
			break;

		// A picture drawn into on the card is not made in OpenGL 1.1 yet: the level editor's panes are Direct3D's
		case TextureUsage_RenderTarget:
			Con_PrintError("A texture drawn into (" + texture.name + ") is not made by the OpenGL renderer yet, so it's left out");
			return false;

		default:
			Con_PrintError("Invalid texture usageType value in R_CreateTexture()");
			return false;
	}

	if (bitsPerPixel != 32 && bitsPerPixel != 16 && bitsPerPixel != 8)
	{
		Con_PrintError("Invalid bitsPerPixel value in R_CreateTexture()");
		return false;
	}

	return TheContextIsThere("R_CreateTexture") && MakeInto(width, height, bitsPerPixel, 1, false, usageType, texture);
}

// Lets a picture go and takes it off any stage that holds it
void R_ReleaseTexture(Texture &texture)
{
	if (texture.texture)
	{
		// a picture let go is no longer on any stage
		for (uint32_t stage = 0; stage < kMaxTextureStages; stage++)
		{
			if (setTexture[stage] != kTextureNotKnown && PictureOfNumber(setTexture[stage]) == PictureOf(texture))
			{
				setTexture[stage] = kTextureNotKnown;
			}
		}

		if (PlatformGL_IsReady())
		{
			GLPicture_Free(PictureOf(texture));
		}

		texture.texture = 0;
	}
}

// Opens the picture's bytes for writing: gives the bytes and the pitch. False, with a message, for a lock type that is not one or a picture already open.
bool R_LockTexture(Texture &texture, uint8_t **data, uint32_t *pitch, enum TextureLock lockType)
{
	if (lockType != TextureLock_Normal && lockType != TextureLock_Discard)
	{
		Con_PrintError("Unknown texture lock type");
		return false;
	}

	if (!texture.texture || !GLPicture_Lock(PictureOf(texture), 0, data, pitch))
	{
		Con_PrintError("Unable to lock texture");
		*data = 0;
		*pitch = 0;
		return false;
	}

	return true;
}

// Closes the picture and sends its bytes to the card. False, with a message, when the picture is not open or the card refused.
bool R_UnlockTexture(Texture &texture)
{
	if (!texture.texture || !PlatformGL_IsReady() || !GLPicture_Unlock(PictureOf(texture), 0))
	{
		Con_PrintError("Unable to unlock texture");
		return false;
	}

	return true;
}

// A picture with all its smaller copies (square for a relief map): the sizes come from a stranger's file, so GLPicture_Make holds them to its ranges, and a size
// that isn't a power of two is given back, since the copies are written as they are
bool R_CreateTextureWithCopies(uint32_t side, uint32_t levels, Texture &texture)
{
	texture.texture = 0;
	return PlatformGL_IsReady() && MakeInto(side, side, 32, levels, true, TextureUsage_Normal, texture);
}

// A planet's or a moon's picture, in DXT5 with all its smaller copies (planet_picture.cpp). The sizes come from a stranger's file, so GLPicture_MakeDxt5 holds
// them to its ranges. It says 8 bits a pixel, as d3_func.cpp's does (DXT5 takes a byte a pixel). The card holds the blocks as they are when it takes DXT5,
// or each copy unpacked to 32 bits a pixel when it doesn't (gl_picture.h); the log says which, once for each picture made.
bool R_CreateDxt5TextureWithCopies(uint32_t width, uint32_t height, uint32_t levels, Texture &texture)
{
	texture.texture = 0;

	if (!TheContextIsThere("R_CreateDxt5TextureWithCopies") || !MakeInto(width, height, 8, levels, true, TextureUsage_Normal, texture, true))
	{
		return false;
	}

	LogString("OpenGL: " + texture.name + (GLPicture_KeptAsDxt5(PictureOf(texture))
		? " is held in DXT5 as it is, as the card takes it (GL_EXT_texture_compression_s3tc)"
		: " is unpacked from DXT5 to 32 bits a pixel, as this card doesn't take DXT5 (no GL_EXT_texture_compression_s3tc)"));
	return true;
}

// Opens one smaller copy of a picture for writing: its bytes and pitch. False when the copy is not there or is open already.
bool R_LockTextureCopy(Texture &texture, uint32_t level, uint8_t **data, uint32_t *pitch)
{
	if (!texture.texture || !GLPicture_Lock(PictureOf(texture), level, data, pitch))
	{
		LogErrorString("OpenGL: couldn't lock a copy of texture " + texture.name);
		return false;
	}

	return true;
}

// Closes one smaller copy and sends its bytes to the card
bool R_UnlockTextureCopy(Texture &texture, uint32_t level)
{
	if (!texture.texture || !PlatformGL_IsReady() || !GLPicture_Unlock(PictureOf(texture), level))
	{
		LogErrorString("OpenGL: couldn't unlock a copy of texture " + texture.name);
		return false;
	}

	return true;
}

// A picture from an image file by name (the font's .tga files) needs a decoder this renderer doesn't have yet: the picture is then the missing one
bool R_CreateTextureFromFile(const std::string &fileName, Texture &texture)
{
	texture.texture = 0;
	LogErrorString("OpenGL: pictures from image files are not made yet, so " + fileName + " is left out");
	return false;
}

// 32 bits a pixel from the game's own red, green, blue, alpha bytes: written as the game writes a locked picture, blue, green, red, alpha
bool R_CreateTextureFromAvPTexture(AVPTEXTURE &AvPTexture, enum TextureUsage usageType, Texture &texture)
{
	texture.texture = 0;

	if (usageType != TextureUsage_Normal && usageType != TextureUsage_Dynamic)
	{
		Con_PrintError("Invalid texture usageType value in R_CreateTextureFromAvPTexture()");
		return false;
	}

	if (!AvPTexture.buffer || AvPTexture.width == 0 || AvPTexture.height == 0 || !TheContextIsThere("R_CreateTextureFromAvPTexture"))
	{
		return false;
	}

	if (!MakeInto(AvPTexture.width, AvPTexture.height, 32, 1, false, usageType, texture))
	{
		return false;
	}

	uint8_t *data = 0;
	uint32_t pitch = 0;
	GLPicture *const picture = PictureOf(texture);

	if (!GLPicture_Lock(picture, 0, &data, &pitch))
	{
		GLPicture_Free(picture);
		texture.texture = 0;
		return false;
	}

	for (uint32_t y = 0; y < AvPTexture.height; y++)
	{
		const uint8_t *from = AvPTexture.buffer + (size_t)y * AvPTexture.width * 4;
		uint8_t *to = data + (size_t)y * pitch;

		for (uint32_t x = 0; x < AvPTexture.width; x++)
		{
			to[BO_BLUE] = from[2];
			to[BO_GREEN] = from[1];
			to[BO_RED] = from[0];
			to[BO_ALPHA] = from[3];
			from += 4;
			to += 4;
		}
	}

	if (!GLPicture_Unlock(picture, 0))
	{
		GLPicture_Free(picture);
		texture.texture = 0;
		return false;
	}

	return true;
}

// The menu's font: the letters of the font picture laid in rows on a picture of 512 x 512 (256 x 256 in the demo), the black of a letter's picture made see-through
bool R_CreateTallFontTexture(AVPTEXTURE &tex, enum TextureUsage usageType, Texture &texture)
{
	texture.texture = 0;

	if (usageType != TextureUsage_Normal && usageType != TextureUsage_Dynamic)
	{
		Con_PrintError("Invalid texture usageType value in R_CreateTallFontTexture");
		return false;
	}

	uint32_t width, height, padWidth, padHeight, charWidth, charHeight;

	if (IsDemoVersion())
	{
		width = 240;
		height = 160;
		padWidth = 256;
		padHeight = 256;
		charWidth = 30;
		charHeight = 21;
	}
	else
	{
		width = 450;
		height = 495;
		padWidth = 512;
		padHeight = 512;
		charWidth = 30;
		charHeight = 33;
	}

	// the letters are read one after the other, a letter's width at a time: so the font picture has to be that wide
	if (!tex.buffer || tex.width != charWidth || tex.height < charHeight)
	{
		Con_PrintError("The menu font's picture is not one letter wide, so it's left out");
		return false;
	}

	uint32_t numTotalChars = tex.height / charHeight;
	const uint32_t maxChars = IntroFont_Light.nRows * (padHeight / charHeight);

	if (numTotalChars > maxChars)
	{
		Con_PrintError("The menu font has more letters than its texture can hold. Leaving the last ones out");
		numTotalChars = maxChars;
	}

	if (!TheContextIsThere("R_CreateTallFontTexture") || !MakeInto(padWidth, padHeight, 32, 1, false, usageType, texture))
	{
		return false;
	}

	GLPicture *const picture = PictureOf(texture);
	uint8_t *data = 0;
	uint32_t pitch = 0;

	if (!GLPicture_Lock(picture, 0, &data, &pitch))
	{
		GLPicture_Free(picture);
		texture.texture = 0;
		return false;
	}

	// pad the whole thing with magenta first (blue 255, green 0, red 255, alpha 255)
	for (uint32_t y = 0; y < padHeight; y++)
	{
		uint8_t *to = data + (size_t)y * pitch;

		for (uint32_t x = 0; x < padWidth; x++)
		{
			to[BO_BLUE] = 255;
			to[BO_GREEN] = 0;
			to[BO_RED] = 255;
			to[BO_ALPHA] = 255;
			to += 4;
		}
	}

	const uint8_t *source = tex.buffer;

	for (uint32_t i = 0; i < numTotalChars; i++)
	{
		uint32_t const row = i / IntroFont_Light.nRows;
		uint32_t const column = i % IntroFont_Light.nColumns;

		// a letter that doesn't fit in the picture is left out, and its bytes of the font picture are passed over
		bool const fits = (column + 1) * charWidth <= padWidth && (row + 1) * charHeight <= padHeight;

		for (uint32_t y = 0; y < charHeight; y++)
		{
			uint8_t *to = data + (size_t)(row * charHeight + y) * pitch + (size_t)column * charWidth * 4;

			for (uint32_t x = 0; x < charWidth; x++)
			{
				if (fits)
				{
					bool const black = source[0] == 0x00 && source[1] == 0x00 && source[2] == 0x00;

					to[BO_BLUE] = source[2];
					to[BO_GREEN] = source[1];
					to[BO_RED] = source[0];
					to[BO_ALPHA] = black ? 0x00 : 0xFF;
					to += 4;
				}

				source += 4;
			}
		}
	}

	if (!GLPicture_Unlock(picture, 0))
	{
		GLPicture_Free(picture);
		texture.texture = 0;
		return false;
	}

	texture.bitsPerPixel = 32;
	texture.width = (uint16_t)width;
	texture.height = (uint16_t)height;
	texture.realWidth = (uint16_t)padWidth;
	texture.realHeight = (uint16_t)padHeight;
	texture.usage = usageType;
	return true;
}

// removes pure red colour from a texture. used to remove the red outline grid on the small font texture: it can bleed onto text when texture filtering is used
void DeRedTexture(Texture &texture)
{
	uint8_t *srcPtr = NULL;
	uint8_t *destPtr = NULL;
	uint32_t pitch = 0;

	if (!R_LockTexture(texture, &srcPtr, &pitch, TextureLock_Normal))
	{
		Con_PrintError("DeRedTexture call failed - can't lock texture");
		return;
	}

	for (uint32_t y = 0; y < texture.height; y++)
	{
		destPtr = srcPtr + (size_t)y * pitch;

		for (uint32_t x = 0; x < texture.width; x++)
		{
			if ((destPtr[BO_RED] == 255) && (destPtr[BO_BLUE] == 0) && (destPtr[BO_GREEN] == 0))
			{
				destPtr[BO_RED] = 0;   // set to black
			}

			destPtr += sizeof(uint32_t);
		}
	}

	R_UnlockTexture(texture);
}

// THE LEVEL EDITOR'S OWN PICTURES (R_SetEditorPictureOnStage): the card's copy of each picture the editor handed over as numbers (0xAARRGGBB, top row first), kept by its number with the version it
// was made from, made again when the version moves. Each is put on stage 0 as a picture the renderer holds itself (the same mark as the plain picture's), so the game's next picture on stage 0 takes it off.
namespace
{
	// One of the level editor's own pictures on the card, and the version of the editor's picture it was made from
	struct EditorCardPicture
	{
		GLPicture *picture = 0;
		unsigned int version = 0;
	};

	// The editor's pictures on the card, by their number
	EditorCardPicture editorOnCard[kEditorMostPictures];
}

// Puts one of the level editor's pictures (numbers 0xAARRGGBB, top row first) on stage 0, stretched over the card's power-of-two sides and made again when its version changes. False for no window, a number that is not one or a size under 1, or when the picture cannot be made.
bool R_SetEditorPictureOnStage(int number, unsigned int version, const unsigned int *argb, int width, int height)
{
	if (!PlatformGL_IsReady() || number < 0 || number >= kEditorMostPictures || !argb || width <= 0 || height <= 0)
	{
		return false;
	}

	EditorCardPicture &card = editorOnCard[number];

	if (!card.picture || card.version != version)
	{
		GLPicture_Free(card.picture);
		card.picture = 0;

		std::string why;
		card.picture = GLPicture_Make((uint32_t)width, (uint32_t)height, 32, 1, false, &why);

		if (!card.picture)
		{
			Con_PrintError("The level editor's picture " + std::to_string(number) + " can't be made: " + why);
			return false;
		}

		uint8_t *data = NULL;
		uint32_t pitch = 0;

		if (!GLPicture_Lock(card.picture, 0, &data, &pitch))
		{
			GLPicture_Free(card.picture);
			card.picture = 0;
			return false;
		}

		// the card's sides are powers of two: each of its pixels reads the picture's pixel it falls on (the picture is stretched over the whole texture)
		uint32_t const realWidth = GLPicture_RealWidth(card.picture);
		uint32_t const realHeight = GLPicture_RealHeight(card.picture);

		for (uint32_t y = 0; y < realHeight; y++)
		{
			size_t const from = (size_t)((uint64_t)y * (uint64_t)height / realHeight) * (size_t)width;

			for (uint32_t x = 0; x < realWidth; x++)
			{
				unsigned int const colour = argb[from + (size_t)((uint64_t)x * (uint64_t)width / realWidth)];
				uint8_t *const pixel = data + (size_t)y * pitch + (size_t)x * sizeof(uint32_t);

				pixel[BO_BLUE] = (uint8_t)(colour & 0xFFu);
				pixel[BO_GREEN] = (uint8_t)((colour >> 8) & 0xFFu);
				pixel[BO_RED] = (uint8_t)((colour >> 16) & 0xFFu);
				pixel[BO_ALPHA] = (uint8_t)((colour >> 24) & 0xFFu);
			}
		}

		if (!GLPicture_Unlock(card.picture, 0, true))
		{
			GLPicture_Free(card.picture);
			card.picture = 0;
			return false;
		}

		card.version = version;
	}

	if (!RenderGL_SetStagePicture(0, GLPicture_Name(card.picture), true, false))
	{
		return false;
	}

	plainIsOnStageZero = true;
	return true;
}

// The level editor's plain picture: one pixel of colour (0xAARRGGBB), on stage 0 until the game sets a picture there. False, and nothing set, when OpenGL has no
// context or can't make it, as renderer.h says for a card that won't.
bool R_SetPlainPicture(uint32_t colour)
{
	if (!PlatformGL_IsReady())
	{
		return false;
	}

	if (!plainPicture)
	{
		std::string why;

		plainPicture = GLPicture_Make(1, 1, 32, 1, false, &why);

		if (!plainPicture)
		{
			Con_PrintError("The level editor's plain picture can't be made: " + why);
			return false;
		}

		plainColour = colour + 1;   // (a colour that isn't the one asked for, so it is written below)
	}

	if (plainColour != colour)
	{
		uint8_t *data = NULL;
		uint32_t pitch = 0;

		if (!GLPicture_Lock(plainPicture, 0, &data, &pitch))
		{
			return false;
		}

		data[BO_BLUE] = (uint8_t)(colour & 0xFFu);
		data[BO_GREEN] = (uint8_t)((colour >> 8) & 0xFFu);
		data[BO_RED] = (uint8_t)((colour >> 16) & 0xFFu);
		data[BO_ALPHA] = (uint8_t)((colour >> 24) & 0xFFu);

		if (!GLPicture_Unlock(plainPicture, 0, true))
		{
			return false;
		}

		plainColour = colour;
	}

	if (!RenderGL_SetStagePicture(0, GLPicture_Name(plainPicture), false, false))
	{
		return false;
	}

	plainIsOnStageZero = true;
	return true;
}

// The plain picture given back, with the context still there (ReleaseDirect3D)
void RenderGL_ReleasePlainPicture()
{
	if (plainIsOnStageZero)
	{
		plainIsOnStageZero = false;
		RenderGL_TakeStagePictureOff(0);
	}

	if (plainPicture)
	{
		GLPicture_Free(plainPicture);
		plainPicture = 0;
	}

	for (EditorCardPicture &card : editorOnCard)   // and the editor's own pictures' copies
	{
		GLPicture_Free(card.picture);
		card.picture = 0;
	}
}
