// Copyright (C) 2010 Barry Duncan. All Rights Reserved.
// The original author of this code can be contacted at: bduncan22@hotmail.com

// Redistribution and use in source and binary forms, with or without
// modification, are permitted provided that the following conditions are met:
//
// 1. Redistributions of source code must retain the above copyright notice,
//    this list of conditions and the following disclaimer.
//
// 2. Redistributions in binary form must reproduce the above copyright notice,
//    this list of conditions and the following disclaimer in the documentation
//    and/or other materials provided with the distribution.
//
// THIS SOFTWARE IS PROVIDED ``AS IS'' AND ANY EXPRESS OR IMPLIED WARRANTIES,
// INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND
// FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE
// DEVELOPERS AND CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
// SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
// PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS;
// OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
// WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR
// OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF
// ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

// TextureManager.h: the list of every picture the game has, found by its number (texID_t).
//
// WHAT IT IS FOR. The game and the renderer name a picture by a number. This is where a number means a picture: its name, its size, the renderer's own handle to it,
// and whether it is valid. A picture is made here (from a size, a file or the game's own data), written by locking it, drawn by number, and let go.
// WITHOUT IT a picture could not be named, found again by its name, or let go of, and two parts of the game could not share one.
// READ FIRST: struct Texture, then Tex_Create, Tex_Lock and Tex_Release.
// WHERE A VALUE FROM OUTSIDE ENTERS: a picture's number often comes from a level file. A number not on the list is never read past the list's end: a lock or an unlock is
// refused, and the getters answer with an empty stand-in. Sizes are handed to the renderer, which checks them before a byte is made.
//
// Modified 2026-11-05 for the AvP port:
//   a square picture with all its smaller copies
// Modified 2026-11-23 for the AvP port:
//   heldForReset: a texture released only so the device can be reset keeps its slot, apart from a free one (tests/texture_manager_test.cpp)
// Modified 2026-12-01 for the AvP port:
//   Tex_GetNamesAndIDs: every texture there is with its own number, so the video screens draw into the texture they named
// Modified 2026-12-18 for the AvP port:
//   Tex_ListTextures is gone with the console command that ran it, r_texlist (the console was never shown)

#ifndef _TextureManager_h_
#define _TextureManager_h_

#include "renderer.h"
#include "stdint.h"
#include <string>
#include <vector>

// TextureUsage and TextureLock are in renderer.h, which names them first (Modified 2026-12-15 for the AvP port: gcc refuses an enum named before it
// is declared, which Visual C++ lets through)

// One picture the game knows: its name, how it is used, whether it is valid, whether it is held for a device reset, the size the game asked for and the size the card made, the bits a pixel, and the renderer's own handle to it
struct Texture
{
	std::string		name;
	TextureUsage	usage;
	bool			isValid;

	// RELEASED ONLY FOR A RESET OF THE DEVICE: a texture that lives on the card alone (TextureUsage_Dynamic) is released before the device can be reset, and
	// made again after (Tex_ReleaseDynamicTextures, Tex_ReloadDynamicTextures). All that while its owner keeps its number, so its slot is still its owner's:
	// never given to another texture, and made again by the reset only while this is true. Its owner releasing it (Tex_Release) frees the slot then.
	bool			heldForReset;

	// width and height of textures before adjustment (eg 640x480)
	uint16_t		width;
	uint16_t		height;

	// what the graphics card really made, which can be larger than was asked for (eg 1024x512), or smaller, if the card has a limit
	uint16_t		realWidth;
	uint16_t		realHeight;

	uint8_t			bitsPerPixel;
	r_Texture		texture;

	// constructor
	Texture()
	{
		usage = TextureUsage_Normal;
		isValid = false;
		heldForReset = false;
		width  = 0;
		height = 0;
		realWidth  = 1;
		realHeight = 1;
		bitsPerPixel = 0;
		texture = 0;
	}
};

// Makes a picture of width x height at 8, 16 or 32 bits a pixel and gives its number; MISSING_TEXTURE when the renderer cannot make it. A picture of that name that is valid already is not made twice.
texID_t Tex_Create         (const std::string &textureName, uint32_t width, uint32_t height, uint32_t bitsPerPixel, enum TextureUsage usageType);
// Puts a picture the renderer has already made on the list under a name and gives its number
texID_t Tex_AddTexture     (const std::string &textureName, r_Texture texture, uint32_t width, uint32_t height, uint32_t bitsPerPixel, enum TextureUsage usage);
// edgeCell: for a sheet of small pictures, the size of its squares, so a see-through texel never takes a colour from the next one
// (rim_edges.h). 0, for every single picture. Added 2026-11-11 for the AvP port.
texID_t Tex_CreateFromRIM  (const std::string &fileName, uint32_t edgeCell = 0);
// The same for a file that has to be opened by a whole path (the level editor's own copy of our pictures, planet_picture.h THE SECOND FOLDER): it is
// opened at path, but the texture is named name, and its words, if it is refused, say said. A whole path holds folder names of the player's own (the
// Windows user's name among them), and players paste the log, so the words never hold it. Added 2026-12-14 for the AvP port.
texID_t Tex_CreateFromRIMAt(const std::string &path, const std::string &name, const std::string &said);
// Makes a square picture with all its smaller copies (levels of them), at 32 bits a pixel, for a relief map; MISSING_TEXTURE when the renderer refuses
texID_t Tex_CreateWithCopies (const std::string &textureName, uint32_t side, uint32_t levels);
// Makes a planet's or a moon's picture in DXT5 with all its smaller copies; MISSING_TEXTURE when the renderer refuses
texID_t Tex_CreateDxt5WithCopies (const std::string &textureName, uint32_t width, uint32_t height, uint32_t levels);
// Opens one smaller copy of a picture for writing: its bytes and the bytes from one row to the next. False for a number that is not a valid picture.
bool Tex_LockCopy   (texID_t textureID, uint32_t level, uint8_t **data, uint32_t *pitch);
// Closes a smaller copy opened with Tex_LockCopy and sends it on to the renderer
bool Tex_UnlockCopy (texID_t textureID, uint32_t level);
// Makes a picture from an image file named by a path (a name with a backslash stops a debug build); MISSING_TEXTURE when the renderer cannot
texID_t Tex_CreateFromFile (const std::string &filePath);
// A .BMP picture read by bmp_picture.h (never handed to D3DX: it comes from anyone), opaque; MISSING_TEXTURE when there's no such file or it isn't one
// bmp_picture.h takes. For the level editor's Prefer .BMP over .RIM (projload.cpp). Added 2026-11-18 for the AvP port.
texID_t Tex_CreateFromBMP  (const std::string &fileName);
// The number of the valid picture of this name, or MISSING_TEXTURE when there is none
texID_t Tex_CheckExists    (const std::string &textureName);

// Puts a Texture already filled in on the list, in the first free slot or at the end, and gives its number
texID_t Tex_AddExistingTexture(Texture &texture);
// The record of a picture; a number that is not on the list gives an empty record that is not valid
const Texture& Tex_GetTextureDetails(texID_t textureID);

// texID_t Tex_CreateFromAvPTexture  (const std::string &textureName, AVPTEXTURE &AvPTexure, enum TextureUsage usageType);
texID_t Tex_CreateTallFontTexture (const std::string &textureName, AVPTEXTURE &AvPTexure, enum TextureUsage usageType);

// The name of a picture; a number that is not on the list gives an empty name
std::string& Tex_GetName	(texID_t textureID);
// The renderer's handle of a picture; the missing picture's for one that is not valid
const r_Texture& Tex_GetTexture	(texID_t textureID);
// Every valid picture's name, in slot order
void Tex_GetNamesVector		(std::vector<std::string> &namesArray);

// EVERY TEXTURE THERE IS, WITH ITS OWN NUMBER: the name and the slot of each valid texture, in slot order. A released texture leaves its slot empty until
// Tex_GetFreeID gives it again, so a texture's place in a list of the valid ones alone is not its number: this gives the number. The video screens take their
// pictures' numbers from it (ScanImagesForFMVs).
struct Tex_NamedTexture
{
	texID_t     textureID;
	std::string name;
};
// Every valid picture's number and name, in slot order
void Tex_GetNamesAndIDs		(std::vector<Tex_NamedTexture> &named);
// The size the game asked for; 0 x 0 for a number that is not on the list
void Tex_GetDimensions		(texID_t textureID, uint32_t &width, uint32_t &height);
// The size the game asked for, for a number that came from a level file: false when there is no such valid picture
bool Tex_GetRealSize		(texID_t textureID, uint32_t *width, uint32_t *height);

// Opens a picture for writing: gives its bytes and the bytes from one row to the next. False for a number that is not on the list, one not valid, one drawn into by the card, or one with nothing made.
bool Tex_Lock	(texID_t textureID, uint8_t **data, uint32_t *pitch, enum TextureLock lockType = TextureLock_Normal);
// Closes a picture opened with Tex_Lock and sends its bytes on to the renderer
bool Tex_Unlock	(texID_t textureID);

// Lets a picture go, and frees its slot. The missing picture and the white one are kept until Tex_DeInit; a number that is not on the list is refused with a message.
void Tex_Release(texID_t textureID);
// Lets every picture go, the missing one and the white one last
void Tex_DeInit();
// Before the device is reset: lets go of every picture that lives on the card alone, holding its slot for its owner
void Tex_ReleaseDynamicTextures();
// After the reset: makes each held picture again; one that cannot be made is said and stays held
void Tex_ReloadDynamicTextures();
// Does nothing: it returns at once (what is under that line is the old total of the pictures' bytes)
void Tex_CheckMemoryUsage();

#endif

