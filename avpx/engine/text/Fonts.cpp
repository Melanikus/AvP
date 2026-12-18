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

// Modified 2026-11-05 by Melanikus for the AvP port:
//   a font whose .dat file is the wrong size, or whose cells can't be found in its picture, is refused
// Modified 2026-12-01 by Melanikus (Dietrich) for the AvP port (AvPx issue #256):
//   each letter finds its width by its value as 0..255, whatever the compiler makes of a plain char, and this file stops compiling
//   without /J; the dead width calculator (#if 0) and the commented-out .dat writer in Font_Load are gone

/*
 * this code is written to use fonts created with Codehead's Bitmap Font Generator
 * from http://www.codehead.co.uk/cbfg/
 */

#include "Fonts.h"
#include "font_cells.h"
#include "TextureManager.h"
#include "FileStream.h"
#include "console.h"

const int kFontDATsize = 273; // size in bytes of a font .dat file
const int kNumChars = 256;    // number of ASCII characters

// A letter's width is looked up in charWidths, a table of 256, by the letter's value. The game (AvP.vcxproj) and Open Inteng build with /J,
// which makes a plain char unsigned, 0..255. Without /J a letter from 128 up would be a negative number: it would look before the table,
// and a width from 128 up would turn into about 4 billion. So each lookup below turns the letter into 0..255 itself (uint8_t), and this
// line stops the build if /J is ever taken away, so nobody has to remember it (AvPx issue #256).
static_assert(static_cast<char>(-1) > 0, "avpx/engine/text/Fonts.cpp needs /J, as AvP.vcxproj builds the game: a plain char has to be unsigned (0..255)");

struct Font
{
	bool isValid;
	enum eFontTypes  type;
	texID_t  textureID;
	uint32_t mapWidth;
	uint32_t mapHeight;
	uint32_t cellWidth;
	uint32_t cellHeight;
	char     startChar;
	char     charWidths[kNumChars];
};

static Font Fonts[kNumFontTypes];

void Font_Release()
{
	for (uint32_t i = 0; i < kNumFontTypes; i++)
	{
		Tex_Release(Fonts[i].textureID);
		Fonts[i].isValid = false;
	}
}

bool Font_Load(const std::string &fontFile, enum eFontTypes fontType)
{
	// initially set to false
	Fonts[fontType].isValid = false;

	Fonts[fontType].textureID = Tex_CreateFromFile(fontFile + ".tga");

	if (Fonts[fontType].textureID == MISSING_TEXTURE)
	{
		Con_PrintError("Couldn't load font texture file '" + fontFile + ".tga'");
		return false;
	}

	memset(Fonts[fontType].charWidths, 0, kNumChars);
	
	// see if there's a font description file
	FileStream file;
	file.Open(fontFile + ".dat", FileStream::FileRead);

	if (!file.IsGood())
	{
		Con_PrintError("Can't open font data file '" + fontFile + ".dat'");
		Tex_Release(Fonts[fontType].textureID);
		return false;
	}

	size_t fileLength = file.GetFileSize();

	// Without this file there's no telling where a letter is
	if (kFontDATsize != fileLength)
	{
		Con_PrintError("Font data file '" + fontFile + ".dat' is the wrong size");
		Tex_Release(Fonts[fontType].textureID);
		return false;
	}

	Fonts[fontType].mapWidth   = file.GetUint32LE();
	Fonts[fontType].mapHeight  = file.GetUint32LE();
	Fonts[fontType].cellWidth  = file.GetUint32LE();
	Fonts[fontType].cellHeight = file.GetUint32LE();
	Fonts[fontType].startChar  = file.GetByte();

	for (int i = 0; i < kNumChars; i++) {
		Fonts[fontType].charWidths[i] = file.GetByte();
	}

	// get the font texture width and height
	Tex_GetDimensions(Fonts[fontType].textureID, Fonts[fontType].mapWidth, Fonts[fontType].mapHeight);

	if (!Font_CellsFit(Fonts[fontType].mapWidth, Fonts[fontType].mapHeight, Fonts[fontType].cellWidth, Fonts[fontType].cellHeight))
	{
		Con_PrintError("Font data file '" + fontFile + ".dat' has cells that can't be found in its picture");
		Tex_Release(Fonts[fontType].textureID);
		return false;
	}

	Fonts[fontType].isValid = true;

	return true;
}

uint32_t Font_GetCharWidth(char c, enum eFontTypes fontType)
{
	return Fonts[fontType].charWidths[static_cast<uint8_t>(c)];
}

uint32_t Font_GetCharHeight(enum eFontTypes fontType)
{
	return Fonts[fontType].cellHeight;
}

uint32_t Font_GetStringWidth(const std::string &text, enum eFontTypes fontType)
{	
	if (!Fonts[fontType].isValid) {
		return 0;
	}

	uint32_t width = 0;

	for (size_t i = 0; i < text.size(); i++) {
		width += Fonts[fontType].charWidths[static_cast<uint8_t>(text[i])];
	}

	return width;
}

uint32_t Font_DrawCenteredText(const std::string &text, enum eFontTypes fontType)
{
	if (!Fonts[fontType].isValid) {
		return 0;
	}

	uint32_t textWidth = Font_GetStringWidth(text, fontType);

	int x = (R_GetScreenWidth()/2) - (textWidth/2);
	int y = 40;

	return Font_DrawText(text, x, y, RCOLOR_XRGB(255, 255, 255), fontType);   // white (Modified 2026-12-15 for the AvP port: aw.h's RCOLOR_XRGB, not Direct3D's, the same number)
}

uint32_t Font_DrawText(const std::string &text, uint32_t x, uint32_t y, RCOLOR colour, enum eFontTypes fontType)
{
	if (!Fonts[fontType].isValid) {
		return 0;
	}

	float RecipW = (1.0f / Fonts[fontType].mapWidth);
	float RecipH = (1.0f / Fonts[fontType].mapHeight);

	uint32_t currentChar = 0;
	uint32_t charHeight = Font_GetCharHeight(fontType);

	while (currentChar < text.size())
	{
		// the letter's place in the font's picture, 0..255: a letter before startChar wraps round to the end, and stays inside the table
		uint8_t const c = static_cast<uint8_t>(text[currentChar] - Fonts[fontType].startChar);
		uint32_t charWidth = Fonts[fontType].charWidths[c];

		uint32_t nRowChars    = Fonts[fontType].mapWidth  / Fonts[fontType].cellWidth;
		uint32_t nColumnChars = Fonts[fontType].mapHeight / Fonts[fontType].cellHeight;

		uint32_t row = (uint32_t)(c / nRowChars);  // get row
		uint32_t column = c % nColumnChars;        // get column from remainder value

		uint32_t tex_x = column * Fonts[fontType].cellWidth;
		uint32_t tex_y = row * Fonts[fontType].cellHeight;

		// generate the texture UVs for this character
		float uvArray[8];

		// bottom left
		uvArray[0] = RecipW * tex_x;
		uvArray[1] = RecipH * (tex_y + charHeight);

		// top left
		uvArray[2] = RecipW * tex_x;
		uvArray[3] = RecipH * tex_y;

		// bottom right
		uvArray[4] = RecipW * (tex_x + charWidth);
		uvArray[5] = RecipH * (tex_y + charHeight);

		// top right
		uvArray[6] = RecipW * (tex_x + charWidth);
		uvArray[7] = RecipH * tex_y;

		DrawFontQuad(x, y, charWidth, charHeight, Fonts[fontType].textureID, uvArray, colour, TRANSLUCENCY_NORMAL);

		bool fixedWidth = false;

		if (fixedWidth) {
			x += Fonts[fontType].cellWidth;
		}
		else {
			x += charWidth;
		}

		currentChar++;
	}

	return 0;
}
