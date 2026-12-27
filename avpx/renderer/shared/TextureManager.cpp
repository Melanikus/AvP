// AvP port by Barry Duncan.
//
// TextureManager.cpp: see TextureManager.h. The list of pictures itself (textureList) and what is done to it: making a picture (from a size, a .RIM file, an image file, a
// .BMP or the game's own data) and filling in its record, finding a free slot, locking and unlocking, letting go, and holding the card-only pictures across a device reset.
// WITHOUT IT no picture would have a number. READ FIRST: Tex_GetFreeID, Tex_Create, then CreateFromRIM.
//
// Modified 2026-11-18 for the AvP port:
//   Tex_CreateFromBMP: a .BMP picture read and checked by bmp_picture.h, for the level editor's Prefer .BMP over .RIM (the game never asks for one)
// Modified 2026-11-11 for the AvP port:
//   on a sheet of small pictures, a see-through texel takes colour only from its own small picture, so the light flare's glow has no
//   white line along its bottom
// Modified 2026-11-08 for the AvP port:
//   a picture's see-through texels take their solid neighbours' colour, so smooth filtering draws no outline round its holes (#148)
// Modified 2026-11-05 for the AvP port:
//   a square picture with all its smaller copies, for a hand-made relief map
//   a level past its limit for pictures gets one line in the log, not one for every picture it names
// Modified 2026-11-04 for the AvP port:
//   a texture's size can be asked for with a number that isn't trusted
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

// Modified 2026-11-03 for the AvP port:
//   releasing the textures is safe if the game stops before Direct3D has started
// Modified 2026-11-04 for the AvP port:
//   a picture whose texture can't be locked lets go of the texture
// Modified 2026-11-05 for the AvP port:
//   a picture that ends before it should isn't kept, and one that's refused says why;
//   letting a texture go also lets go of its relief pictures, so a number used again doesn't bring them with it
// Modified 2026-11-23 for the AvP port:
//   a texture number never comes to mean another texture across a lost device (tests/texture_manager_test.cpp): a slot released only for the reset is kept
//   apart from a free one (Texture::heldForReset), never given to another texture, and made again only while its owner keeps it; the reset makes every
//   such texture again even when one of them can't be

#include <sstream>
#include "renderer.h"
#include "console.h"
#include <assert.h>
#include "RimLoader.h"
#include "rim_edges.h"
#include "bmp_picture.h"
#include "FileStream.h"
#include "texture_relief.h"

// Every picture the game knows, by number: a number is a place in this list
std::vector<Texture> textureList;
// A place in the list, used while the loops below go through it
std::vector<Texture>::iterator texIt;

// The total bytes of valid pictures at the last look (Tex_CheckMemoryUsage)
size_t lastBytesUsed = 0;
// Declared here so the creating functions can call it before it is defined below
void Tex_CheckMemoryUsage();

// THE STAND-IN ENTRY: what the getters that hand back a reference into the list (Tex_GetName, Tex_GetTexture, Tex_GetTextureDetails) give for
// a number that isn't on it, rather than reading past the list's end: not valid, no texture, no name, 0 x 0 (Texture's own constructor). It's
// put back as it was each time it's handed out, so nothing written into it before is seen. Added 2026-12-03 for the AvP port
// (tests/texture_manager_test.cpp, (H)).
static Texture standInEntry;

// Gives the stand-in entry, made empty again each time, so nothing written into it earlier is seen
static Texture &StandInEntry()
{
	standInEntry = Texture();
	return standInEntry;
}

// Opens a picture for writing. False for a number that is not on the list, a picture drawn into by the card, a picture not valid or one with nothing made; *data is then 0.
bool Tex_Lock(texID_t textureID, uint8_t **data, uint32_t *pitch, enum TextureLock lockType)
{
	// A number that isn't on the list is refused, rather than read past the list's end (a 1-pixel picture the card wouldn't lock kept a
	// default number that could be). The same in Tex_Unlock, Tex_LockCopy and Tex_UnlockCopy. Added 2026-12-03 for the AvP port
	// (tests/texture_manager_test.cpp, (H)).
	if (textureID >= textureList.size())
	{
		*data = 0;
		return false;
	}

	// a texture drawn into on the card is never locked: the card draws into it, nothing is written into it from here (and one on the card alone can't be)
	if (textureList[textureID].usage == TextureUsage_RenderTarget)
	{
		*data = 0;
		return false;
	}

	// return if texture isn't valid
	if (textureList[textureID].isValid == false)
	{
		*data = 0;
		pitch = 0;
		return false;
	}

	// return if we have no actual texture data to read
	if (!textureList[textureID].texture) {
		*data = 0;
		pitch = 0;
		return false;
	}

	return R_LockTexture(textureList[textureID], data, pitch, lockType);
}

// Closes a picture opened with Tex_Lock and sends its bytes on. False for a number that is not on the list, a picture not valid or one with nothing made.
bool Tex_Unlock(texID_t textureID)
{
	// a number that isn't on the list (Tex_Lock says why)
	if (textureID >= textureList.size())
	{
		return false;
	}

	// check if it's valid
	if (textureList[textureID].isValid == false) {
		return false;
	}

	if (!textureList[textureID].texture) {
		return false;
	}

	return R_UnlockTexture(textureList[textureID]);
}

// The names of the valid textures, in slot order, and nothing else: a texture's place in this list is not its number once any slot before it is empty
// (Tex_GetNamesAndIDs gives each its own). The level editor's words about a level's video screens read it (AVP_OpenInteng fmv_preview.cpp)
void Tex_GetNamesVector(std::vector<std::string> &namesArray)
{
	for (size_t i = 0; i < textureList.size(); i++)
	{
		// only add valid textures
		if (textureList[i].isValid) {
			namesArray.push_back(textureList[i].name);
		}
	}
}

// Every valid texture with its own number: its slot in the list, which is what every other Tex_ call takes (TextureManager.h)
void Tex_GetNamesAndIDs(std::vector<Tex_NamedTexture> &named)
{
	named.clear();

	for (size_t i = 0; i < textureList.size(); i++)
	{
		if (textureList[i].isValid)
		{
			Tex_NamedTexture one;
			one.textureID = i;
			one.name = textureList[i].name;
			named.push_back(one);
		}
	}
}

// The number the next picture takes: the first slot that is not valid and not held for a reset, else the end of the list
static texID_t Tex_GetFreeID()
{
	for (size_t i = 0; i < textureList.size(); i++)
	{
		// a slot with no texture is free, unless its texture was released only for a reset of the device: that one is still its owner's
		if (textureList[i].isValid == false && textureList[i].heldForReset == false)
		{
			return i; // this slot has no texture, return the ID so we can reuse it
		}
	}

	// no free slots in the vector, we'll be adding to the end
	return textureList.size();
}

// The number of the valid picture of this name, or MISSING_TEXTURE when there is none
texID_t Tex_CheckExists(const std::string &textureName)
{
	for (uint32_t i = 0; i < textureList.size(); i++)
	{
		if ((textureList[i].name == textureName) && (textureList[i].isValid)) {
			return i;
		}
	}

	return MISSING_TEXTURE;
}

// Puts a Texture already filled in on the list, in the first free slot or at the end, and gives its number
texID_t Tex_AddExistingTexture(Texture &texture)
{
	// get the next available ID
	texID_t textureID = Tex_GetFreeID();

	// store it
	if (textureID < textureList.size()) // we're reusing a slot in this case
	{
		textureList[textureID] = texture; // replace in the old unused slot
	}
	else // adding on to the end
	{
		textureList.push_back(texture);
	}

	return textureID;
}

// Puts a picture the renderer has made on the list as valid, named and sized as given, and gives its number
texID_t Tex_AddTexture(const std::string &textureName, r_Texture texture, uint32_t width, uint32_t height, uint32_t bitsPerPixel, enum TextureUsage usage)
{
	// get the next available ID
	texID_t textureID = Tex_GetFreeID();

	Texture newTexture;
	newTexture.name = textureName;
	newTexture.texture = texture;
	newTexture.width  = width;
	newTexture.height = height;
	newTexture.bitsPerPixel = bitsPerPixel;
	newTexture.usage   = usage;
	newTexture.isValid = true;

	// store it
	if (textureID < textureList.size()) // we're reusing a slot in this case
	{
		textureList[textureID] = newTexture; // replace in the old unused slot
	}
	else // adding on to the end
	{
		textureList.push_back(newTexture);
	}

	return textureID;
}

// Makes the tall font's picture from the game's own texture data, once: a valid picture of that name is given back as it is; MISSING_TEXTURE when the renderer cannot
texID_t Tex_CreateTallFontTexture(const std::string &textureName, AVPTEXTURE &AvPTexure, enum TextureUsage usageType)
{
	Texture newTexture;
	texID_t textureID;
	newTexture.name = textureName;

	// see if it exists already
	textureID = Tex_CheckExists(textureName);
	if ((textureID != MISSING_TEXTURE) && (textureList[textureID].isValid))
	{
		return textureID;
	}

	if (!R_CreateTallFontTexture(AvPTexure, usageType, newTexture))
	{
		// log error
		return MISSING_TEXTURE;
	}

	// get the next available ID
	textureID = Tex_GetFreeID();

	// set as valid
	newTexture.isValid = true;

	// add texture to manager
	if (textureID < textureList.size()) // we're reusing a slot in this case
	{
		textureList[textureID] = newTexture; // replace in the old unused slot
	}
	else // adding on to the end
	{
		textureList.push_back(newTexture);
	}

	return textureID;
}

// A square picture with all its smaller copies, made on the card by `make`, and put on the list
static texID_t Tex_AddWithCopies(const std::string &textureName, uint32_t width, uint32_t height, uint32_t levels, bool (*make)(uint32_t, uint32_t, uint32_t, Texture &))
{
	Texture newTexture;
	newTexture.name = textureName;

	if (!make(width, height, levels, newTexture))
	{
		return MISSING_TEXTURE;
	}

	texID_t textureID = Tex_GetFreeID();

	if (textureID < textureList.size()) // we're reusing a slot in this case
	{
		textureList[textureID] = newTexture;
	}
	else
	{
		textureList.push_back(newTexture);
	}

	Tex_CheckMemoryUsage();

	return textureID;
}

// At four bytes a pixel. See R_CreateTextureWithCopies.
// (a relief map is square: its width and height are both its side)
static bool SquareWithCopies(uint32_t width, uint32_t height, uint32_t levels, Texture &texture)
{
	return width == height && R_CreateTextureWithCopies(width, levels, texture);
}

// Makes a square picture with all its smaller copies and puts it on the list
texID_t Tex_CreateWithCopies(const std::string &textureName, uint32_t side, uint32_t levels)
{
	return Tex_AddWithCopies(textureName, side, side, levels, SquareWithCopies);
}

// In DXT5. See R_CreateDxt5TextureWithCopies.
texID_t Tex_CreateDxt5WithCopies(const std::string &textureName, uint32_t width, uint32_t height, uint32_t levels)
{
	return Tex_AddWithCopies(textureName, width, height, levels, R_CreateDxt5TextureWithCopies);
}

// Opens one smaller copy of a picture for writing. False for a number that is not on the list, a picture not valid or one with nothing made.
bool Tex_LockCopy(texID_t textureID, uint32_t level, uint8_t **data, uint32_t *pitch)
{
	// a number that isn't on the list (Tex_Lock says why)
	if (textureID >= textureList.size() || !textureList[textureID].isValid || !textureList[textureID].texture)
	{
		return false;
	}

	return R_LockTextureCopy(textureList[textureID], level, data, pitch);
}

// Closes a smaller copy and sends its bytes on. False for a number that is not on the list, a picture not valid or one with nothing made.
bool Tex_UnlockCopy(texID_t textureID, uint32_t level)
{
	// a number that isn't on the list (Tex_Lock says why)
	if (textureID >= textureList.size())
	{
		return false;
	}

	return R_UnlockTextureCopy(textureList[textureID], level);
}

// Tex_CreateFromRIM and Tex_CreateFromRIMAt (TextureManager.h): the file opened at path, the texture named name, and its words saying said
static texID_t CreateFromRIM(const std::string &path, const std::string &name, const std::string &said, uint32_t edgeCell)
{
	texID_t textureID;
	
	textureID = Tex_CheckExists(name);
	if (textureID != MISSING_TEXTURE)
	{
		return textureID;
	}

	RimLoader newRim;

	Texture newTexture;
	newTexture.name = name;

	uint32_t width, height;
	uint32_t bitsPerPixel = 32;

	if (!newRim.Open(path))
	{
		// A file that isn't there is nothing new. One that is, and can't be used, was made for a reason, and whoever made it needs to know what's wrong with it.
		if (newRim.Problem() != kRimNoFile && (newRim.Problem() != kRimLevelHasTooMany || RimLoader_SayLevelIsFull()))
		{
			Con_PrintError("The picture " + said + " isn't used, because " + RimLoader_ProblemWords(newRim.Problem()));
		}

		return MISSING_TEXTURE;
	}

	newRim.GetDimensions(width, height);

	TextureUsage usage = TextureUsage_Normal;

	// TODO - FMV textures must be dynamic. Try handle this some other way
	size_t found = name.find("graphics/FMVs");
	if (found != std::string::npos)
	{
		usage = TextureUsage_Dynamic;
	}

	if (!R_CreateTexture(width, height, bitsPerPixel, usage, newTexture))
	{
		// log error
		return MISSING_TEXTURE;
	}

	// lock texture and decode RIM data into it
	uint8_t *dest = 0;
	uint32_t pitch = 0;
	if (!R_LockTexture(newTexture, &dest, &pitch, TextureLock_Normal))
	{
		// log error
		R_ReleaseTexture(newTexture);
		return MISSING_TEXTURE;
	}

	bool const decoded = newRim.Decode(dest, pitch);

	// Modified 2026-11-08 for the AvP port: each see-through texel takes its solid neighbours' colour, so smooth filtering
	// doesn't draw a line of the picture's hidden "transparent colour" round every hole and cut-out (#148). In memory only. See rim_edges.h
	// A film's texture is drawn over by every frame of the film, so it's left as it is.
	// Modified 2026-11-11 for the AvP port: on a sheet of small pictures (edgeCell), a see-through texel takes colour only from
	// its own small picture, never the next one's: across that line, the light flare's glow had taken a white line (rim_edges.h).
	if (decoded && usage == TextureUsage_Normal)
	{
		RimEdges_ColourTheHoles(dest, width, height, pitch, edgeCell);
	}

	R_UnlockTexture(newTexture);

	// A file can say it's larger than what it holds, and that only shows when it's unpacked.
	if (!decoded)
	{
		Con_PrintError("The picture " + said + " isn't used, because " + RimLoader_ProblemWords(newRim.Problem()));
		R_ReleaseTexture(newTexture);
		return MISSING_TEXTURE;
	}

	// get the next available ID
	textureID = Tex_GetFreeID();

	// set as valid
	newTexture.isValid = true;

	// add texture to manager
	if (textureID < textureList.size()) // we're reusing a slot in this case
	{
		textureList[textureID] = newTexture; // replace in the old unused slot
	}
	else // adding on to the end
	{
		textureList.push_back(newTexture);
	}

	return textureID;
}

// Makes a picture from a .RIM file by name (edgeCell: the squares of a sheet of small pictures, 0 for a single one)
texID_t Tex_CreateFromRIM(const std::string &fileName, uint32_t edgeCell)
{
	return CreateFromRIM(fileName, fileName, fileName, edgeCell);
}

// Added 2026-12-14 for the AvP port (TextureManager.h says why)
texID_t Tex_CreateFromRIMAt(const std::string &path, const std::string &name, const std::string &said)
{
	return CreateFromRIM(path, name, said, 0);
}

#if 0
// Not built: inside #if 0, the way the game once made a picture from its own texture data
texID_t Tex_CreateFromAvPTexture(const std::string &textureName, AVPTEXTURE &AvPTexure, enum TextureUsage usageType)
{
	Texture newTexture;
	newTexture.name = textureName;

	if (!R_CreateTextureFromAvPTexture(AvPTexure, usageType, newTexture))
	{
		// log error
		return MISSING_TEXTURE;
	}

	// get the next available ID
	texID_t textureID = Tex_GetFreeID();

	// set as valid
	newTexture.isValid = true;

	// add texture to manager
	if (textureID < textureList.size()) // we're reusing a slot in this case
	{
		textureList[textureID] = newTexture; // replace in the old unused slot
	}
	else // adding on to the end
	{
		textureList.push_back(newTexture);
	}

	return textureID;
}
#endif

// Makes a picture of the size and bits given and puts it on the list, valid, under its name; MISSING_TEXTURE when the renderer refuses. A name with a backslash stops a debug build.
texID_t Tex_Create(const std::string &textureName, uint32_t width, uint32_t height, uint32_t bitsPerPixel, enum TextureUsage usageType)
{
	Texture newTexture;
	newTexture.name = textureName;

	// check path for backslashes
	std::string::size_type pos = textureName.find("\\");
	if (std::string::npos != pos)
	{
		assert(0);
	}

	if (!R_CreateTexture(width, height, bitsPerPixel, usageType, newTexture))
	{
		// log error
		return MISSING_TEXTURE;
	}

	// get the next available ID
	texID_t textureID = Tex_GetFreeID();

	// set as valid
	newTexture.isValid = true;

	// add texture to manager
	if (textureID < textureList.size()) // we're reusing a slot in this case
	{
		textureList[textureID] = newTexture; // replace in the old unused slot
	}
	else // adding on to the end
	{
		textureList.push_back(newTexture);
	}

	Tex_CheckMemoryUsage();

	return textureID;
}

// A .BMP picture (TextureManager.h): the file read whole, at most what bmp_picture.h takes, and decoded there, so nothing of it reaches D3DX
texID_t Tex_CreateFromBMP(const std::string &fileName)
{
	texID_t const kept = Tex_CheckExists(fileName);

	if (kept != MISSING_TEXTURE)
	{
		return kept;
	}

	FileStream file;

	if (!file.Open(fileName, FileStream::FileRead) || !file.IsGood())
	{
		return MISSING_TEXTURE;
	}

	uint32_t const size = file.GetFileSize();

	if (size == INVALID_FILE_SIZE || size > kBmpPictureMostBytes + 2048)
	{
		Con_PrintError("The picture " + fileName + " isn't used, because its size can't be a picture's");
		return MISSING_TEXTURE;
	}

	std::vector<uint8_t> bytes(size);

	if (size == 0 || file.ReadBytes(&bytes[0], size) != size || file.RanOutOfData())
	{
		Con_PrintError("The picture " + fileName + " isn't used, because it couldn't be read");
		return MISSING_TEXTURE;
	}

	uint32_t width = 0, height = 0;
	std::vector<uint8_t> texels;
	char const *why = 0;

	if (!BmpPicture_Decode(&bytes[0], bytes.size(), &width, &height, &texels, &why))
	{
		Con_PrintError("The picture " + fileName + " isn't used, because " + (why ? why : "it isn't a picture"));
		return MISSING_TEXTURE;
	}

	Texture newTexture;
	newTexture.name = fileName;

	if (!R_CreateTexture(width, height, 32, TextureUsage_Normal, newTexture))
	{
		return MISSING_TEXTURE;
	}

	uint8_t *dest = 0;
	uint32_t pitch = 0;

	if (!R_LockTexture(newTexture, &dest, &pitch, TextureLock_Normal) || !dest || pitch < width * 4)
	{
		R_ReleaseTexture(newTexture);
		return MISSING_TEXTURE;
	}

	for (uint32_t y = 0; y < height; y++)
	{
		memcpy(dest + (size_t)y * pitch, &texels[(size_t)y * width * 4], (size_t)width * 4);
	}

	R_UnlockTexture(newTexture);

	texID_t const textureID = Tex_GetFreeID();
	newTexture.isValid = true;

	if (textureID < textureList.size())
	{
		textureList[textureID] = newTexture;
	}
	else
	{
		textureList.push_back(newTexture);
	}

	return textureID;
}

// Makes a picture from an image file named by a path, with the path as its name; MISSING_TEXTURE when the renderer cannot
texID_t Tex_CreateFromFile(const std::string &filePath)
{
	// get the next available ID
	texID_t textureID = Tex_GetFreeID();

	Texture	newTexture;
	newTexture.name = filePath; // use file path as name

	// check path for backslashes
	std::string::size_type pos = filePath.find("\\");
	if (std::string::npos != pos)
	{
		assert(0);
	}

	if (!R_CreateTextureFromFile(filePath, newTexture))
	{
		// return a reference to our missing texture texture
		return MISSING_TEXTURE;
	}

	// set as valid
	newTexture.isValid = true;

	// store it
	if (textureID < textureList.size()) // we're reusing a slot in this case
	{
		textureList[textureID] = newTexture; // replace in the old unused slot
	}
	else // adding on to the end
	{
		textureList.push_back(newTexture);
	}

	return textureID;
}

// The name of a picture; a number that is not on the list gives the stand-in entry's (empty) name
std::string& Tex_GetName(texID_t textureID)
{
	// a number that isn't on the list: the stand-in entry's name, which is none
	if (textureID >= textureList.size())
	{
		return StandInEntry().name;
	}

	return textureList[textureID].name;
}

// The renderer's handle of a picture. A number that is not on the list or not valid gives the missing picture's handle, or the stand-in's (none) when that is not on the list either.
const r_Texture& Tex_GetTexture(texID_t textureID)
{
	// if the texture requested isn't valid, return a reference to our "missing texture" texture. A number that isn't on the list counts as one
	// that isn't valid; and if the missing texture isn't on the list either, the stand-in entry's texture, which is none
	if (textureID >= textureList.size() || textureList[textureID].isValid == false)
	{
		if (MISSING_TEXTURE >= textureList.size())
		{
			return StandInEntry().texture;
		}

		return textureList[MISSING_TEXTURE].texture;
	}

	return (textureList[textureID].texture);
}

// The record of a picture; a number that is not on the list gives the stand-in entry, which is not valid
const Texture& Tex_GetTextureDetails(texID_t textureID)
{
	// a number that isn't on the list: the stand-in entry, not valid
	if (textureID >= textureList.size())
	{
		return StandInEntry();
	}

	return (textureList[textureID]);
}

// Before the device is reset: every texture that lives on the card alone (a Dynamic one, and one drawn into: TextureUsage_RenderTarget) is released, its
// slot held for its owner (Texture::heldForReset)
void Tex_ReleaseDynamicTextures()
{
	for (texIt = textureList.begin(); texIt != textureList.end(); ++texIt)
	{
		if ((texIt->isValid) && (texIt->usage == TextureUsage_Dynamic || texIt->usage == TextureUsage_RenderTarget))
		{
			R_ReleaseTexture(*texIt);
			texIt->isValid = false;
			texIt->heldForReset = true;
		}
	}
}

// After the reset: each held texture made again. One that can't be (the card is out of memory, say) is said, and stays held and not valid, so its
// owner's number still means only it (a lock or a draw of it is refused, as of any texture not valid), and the next reset tries it again; the others are
// made all the same.
void Tex_ReloadDynamicTextures()
{
	for (texIt = textureList.begin(); texIt != textureList.end(); ++texIt)
	{
		if (texIt->heldForReset)
		{
			assert(texIt->isValid == false);

			if (!R_CreateTexture(texIt->width, texIt->height, texIt->bitsPerPixel, texIt->usage, (*texIt)))
			{
				Con_PrintError("Couldn't reload texture " + texIt->name);
				texIt->isValid = false;
				continue;
			}

			// set as valid, its own again
			texIt->isValid = true;
			texIt->heldForReset = false;

			std::stringstream ss;
			ss << "reloaded texture with name " << texIt->name << " width: " << texIt->width << " height: " << texIt->height << std::endl;
			OutputDebugString(ss.str().c_str());
		}
	}
}

// The size the game asked for; 0 x 0 for a number that is not on the list
void Tex_GetDimensions(texID_t textureID, uint32_t &width, uint32_t &height)
{
	// a number that isn't on the list: 0 x 0, as the stand-in entry is (added 2026-12-03 for the AvP port)
	if (textureID >= textureList.size())
	{
		width  = 0;
		height = 0;
		return;
	}

	width  = textureList[textureID].width;
	height = textureList[textureID].height;
}

// Tex_GetDimensions trusts the number it's given. This one is for a number that came from a level file: false means there's no such texture.
bool Tex_GetRealSize(texID_t textureID, uint32_t *width, uint32_t *height)
{
	if (textureID >= textureList.size() || !textureList[textureID].isValid)
	{
		return false;
	}

	*width  = textureList[textureID].width;
	*height = textureList[textureID].height;

	return true;
}

// Does nothing: it returns at once, and the sum of the pictures' bytes under that line is never reached
void Tex_CheckMemoryUsage()
{
	return;

	#define MB	(1024*1024)

	size_t bytesUsed = 0;

	for (texIt = textureList.begin(); texIt != textureList.end(); ++texIt)
	{
		if (texIt->isValid)
		{
			bytesUsed += (texIt->width * texIt->height) * (texIt->bitsPerPixel / 8);
		}
	}

	if (bytesUsed == lastBytesUsed)
	{
		return;
	}
/*
	float MBused = (float)bytesUsed / float(MB);

	std::stringstream ss;
	ss << "MB of textures used: " << MBused << std::endl;
	OutputDebugString(ss.str().c_str());
*/
	lastBytesUsed = bytesUsed;
}

// Lets a picture go and frees its slot: its renderer picture, its place on the stages and its relief picture. The missing picture and the white one are kept (Tex_DeInit lets them go). A number not on the list is refused with a message.
void Tex_Release(texID_t textureID)
{
	if ((textureID == MISSING_TEXTURE) || (textureID == NO_TEXTURE))
	{
		// hold onto these (will be released on game exit in Tex_DeInit() )
		return;
	}

	// A number that isn't on the list is refused in words, on the console, rather than thrown about (.at() threw, and nothing caught it). Added
	// 2026-12-03 for the AvP port (tests/texture_manager_test.cpp, (H)).
	if (textureID >= textureList.size())
	{
		Con_PrintError("Tex_Release: texture number " + std::to_string((unsigned long long)textureID) + " isn't on the list, so nothing is let go of");
		return;
	}

	// only release a valid texture, or one held for a reset of the device (it has nothing on the card: R_ReleaseTexture lets go of nothing then), whose slot
	// is freed now, so the reset doesn't make it again
	if (textureList[textureID].isValid || textureList[textureID].heldForReset)
	{
		textureList[textureID].heldForReset = false;
		R_ReleaseTexture(textureList[textureID]);
		R_UnsetTexture(textureID);
/*
		std::stringstream ss;
		ss << "releasing texture at ID: " << textureID << " with name " << textureList[textureID].name << " width: " << textureList[textureID].width << " height: " << textureList[textureID].height << std::endl;
		OutputDebugString(ss.str().c_str());
*/
		// set as invalid
		textureList[textureID].isValid = false;
		textureList[textureID].name.clear();

		textureRelief.ForgetPicture(textureID);

//		Tex_CheckMemoryUsage();
	}
}

// Lets every picture go, then the missing and the white ones (when they were made)
void Tex_DeInit()
{
	for (size_t i = 0; i < textureList.size(); i++)
	{
		Tex_Release(i);
		textureList[i].isValid = false;
	}

	// Special case releases. If the game stops before Direct3D has started (it ran out of memory very early, say), these
	// two have not been made yet, so there is nothing to release, and the list has no places for them.
	if (MISSING_TEXTURE < textureList.size())
	{
		R_ReleaseTexture(textureList[MISSING_TEXTURE]);
		R_UnsetTexture(MISSING_TEXTURE);
	}

	if (NO_TEXTURE < textureList.size())
	{
		R_ReleaseTexture(textureList[NO_TEXTURE]);
		R_UnsetTexture(NO_TEXTURE);
	}
}
