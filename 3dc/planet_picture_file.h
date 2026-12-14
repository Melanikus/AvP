// What a planet's or a moon's picture file has to be, and where the game looks for it. Written 2026-12-08 for the AvP port.
//
// A level's star system (star_system.h) can give each body a picture name. The picture is a file anyone could have made, so nothing in it is
// trusted (Tao 3). This is all sums on bytes already in memory, with nothing of the game and no graphics card, so a test can throw anything at
// it. The game (planet_picture.cpp) and tools/rimpng both use it, so a picture the tool makes passes the same checks in the game.
//
// WHERE: graphics/AvPx/planets/<name>.dds, in that one folder. <name> is one of the pictures the game ships (star_picture_nearest.h
// kShippedNames, since 2026-12-14): a body's picture name only selects one of them, and the path is made from our own copy of the name,
// never from the record's bytes. A name must first pass star_system.h's PictureNameIsGood (1 to 31 of a-z, 0-9 and -) as well.
//
// HOW IT'S DRAWN (since 2026-12-14): wrapped round the body's ball, as the level editor's Sky Map wraps one (shaders/skyBodyLook.fxh,
// BodyWears): longitude across, from 180 degrees west at the left edge round to 180 east at the right, and latitude down, the north pole
// along the top and the south pole along the bottom. So a picture is twice as wide as it is high, as a map of the whole world is.
//
// WHAT: DXT5, as a relief map's .dds is (relief_map_file.h), but twice as wide as high: 4 x 2 to 2048 x 1024 (ours, 2026-12-14: the editor's
// own pictures are 1024 x 512, and the largest keeps a body that fills the sky as sharp as a 1024 square did), a power of two across, with the
// full set of smaller copies down to 1 x 1, and exactly as long as its heading says. The graphics card unpacks DXT5 itself, so any bytes at all
// are safe inside the copies, and all there is to check is the heading and the length.
//
// THE FILE'S SIZE IS CHECKED BEFORE A BYTE OF IT IS READ: 2048 x 1024 with its copies is 2,796,368 bytes, and no longer file can pass. Since a
// file must be exactly as long as its heading says, that size alone also keeps out every picture over 2048 across.

#ifndef PLANET_PICTURE_FILE_H
#define PLANET_PICTURE_FILE_H

#include <stdint.h>
#include <string.h>

#include <string>

#include "relief_map_file.h"
#include "star_picture_nearest.h"
#include "star_system.h"

uint32_t const kPlanetPictureSmallestWidth = 4;
uint32_t const kPlanetPictureLargestWidth = 2048;

// kReliefMapDdsHeadingBytes + PlanetPicture_DxtBytes(2048, 1024): the heading and every copy of the largest picture (tests/planet_picture_test.cpp
// checks the sum with one of its own)
uint64_t const kPlanetPictureMostFileBytes = 2796368;

char const kPlanetPictureFolder[] = "graphics/AvPx/planets/";

// The file a body's picture name names (StarSystem::kPictureNameBytes bytes, as its record holds them), or false when the body has no picture,
// its name isn't a good one, or it isn't one of the pictures the game ships. The record's reader checked the name already. It's checked again
// here, with the same function, because this is where a path is made: from our own copy of the name (StarPictureNearest::ShippedName).
inline bool PlanetPicture_FileName(unsigned char const *nameField, std::string *fileName)
{
	if (StarSystem::NoPicture(nameField) || !StarSystem::PictureNameIsGood(nameField))
	{
		return false;
	}

	char const *const ours = StarPictureNearest::ShippedName(nameField);

	if (!ours)
	{
		return false;
	}

	*fileName = std::string(kPlanetPictureFolder) + ours + ".dds";
	return true;
}

// 0 when a file of this size may be read; otherwise words to follow "this picture isn't used, because". It's asked with the size alone,
// before a byte of the file is read.
inline char const *PlanetPicture_CheckSize(uint64_t fileBytes)
{
	return (fileBytes > kPlanetPictureMostFileBytes) ? "it's longer than a planet's picture can be: 2048 x 1024 with its smaller copies is the largest, 2796368 bytes" : 0;
}

// 0 when a picture this wide and this high may be one; otherwise words. The width is checked first, so the height is only ever compared with
// a width already 4 to 2048, and twice the height is worked out in 64 bits, where no height can wrap round to look like half of it.
inline char const *PlanetPicture_CheckShape(uint32_t width, uint32_t height)
{
	if (width < kPlanetPictureSmallestWidth)
	{
		return "it's under 4 across";
	}

	if (width > kPlanetPictureLargestWidth)
	{
		return "it's over 2048 across";
	}

	if (width & (width - 1))
	{
		return "its width isn't a power of two";
	}

	return ((uint64_t)height * 2 != width) ? "it isn't twice as wide as it is high" : 0;
}

// How many copies a picture has, counting itself: each copy half the one before, each side never under 1, down to 1 x 1. The width is the
// longer side, so it's the width that counts. Only for a shape that's passed the check above.
inline uint32_t PlanetPicture_Levels(uint32_t width)
{
	return ReliefMap_Levels(width);
}

// One side of one copy: half the one before, never under 1
inline uint32_t PlanetPicture_LevelSide(uint32_t side, uint32_t level)
{
	uint32_t const halved = side >> level;
	return halved ? halved : 1;
}

// One copy's bytes: DXT5 keeps 16 bytes for every block of 4 x 4 pixels, and a copy under 4 on a side still takes whole blocks
inline uint64_t PlanetPicture_LevelBytes(uint32_t width, uint32_t height, uint32_t level)
{
	return (uint64_t)ReliefMap_DxtRows(PlanetPicture_LevelSide(width, level)) * ReliefMap_DxtRows(PlanetPicture_LevelSide(height, level)) * 16;
}

// All the copies, as DXT5
inline uint64_t PlanetPicture_DxtBytes(uint32_t width, uint32_t height)
{
	uint64_t bytes = 0;

	for (uint32_t level = 0; level < PlanetPicture_Levels(width); level++)
	{
		bytes += PlanetPicture_LevelBytes(width, height, level);
	}

	return bytes;
}

// 0 when the file can be used, with its width and height; otherwise words to follow "this picture isn't used, because". Its heading is read
// as a relief map's is (relief_map_file.h, ReliefMap_CheckDds), with the same words, but for the picture's shape.
inline char const *PlanetPicture_Check(uint8_t const *file, uint64_t fileBytes, uint32_t *width, uint32_t *height)
{
	char const *const tooLong = PlanetPicture_CheckSize(fileBytes);

	if (tooLong)
	{
		return tooLong;
	}

	if (fileBytes < kReliefMapDdsHeadingBytes)
	{
		return ReliefMap_ProblemWords(kMapShorterThanItsHeading);
	}

	if (memcmp(file, "DDS ", 4) != 0)
	{
		return ReliefMap_ProblemWords(kMapNotADds);
	}

	// these two are the sizes of parts of the heading, which never change
	if (ReliefMap_Little32(file + 4) != 124 || ReliefMap_Little32(file + 76) != 32)
	{
		return ReliefMap_ProblemWords(kMapHeadingWrong);
	}

	uint32_t const high = ReliefMap_Little32(file + 12);
	uint32_t const wide = ReliefMap_Little32(file + 16);
	char const *const shape = PlanetPicture_CheckShape(wide, high);

	if (shape)
	{
		return shape;
	}

	// 4 is the flag that says the format is named by the four letters that follow
	if (!(ReliefMap_Little32(file + 80) & 4) || memcmp(file + 84, "DXT5", 4) != 0)
	{
		return ReliefMap_ProblemWords(kMapFormatWrong);
	}

	if (ReliefMap_Little32(file + 24) > 1 || ReliefMap_Little32(file + 112) != 0)
	{
		return ReliefMap_ProblemWords(kMapNotAFlatPicture);
	}

	if (ReliefMap_Little32(file + 28) != PlanetPicture_Levels(wide))
	{
		return ReliefMap_ProblemWords(kMapSmallerCopiesWrong);
	}

	if (fileBytes != kReliefMapDdsHeadingBytes + PlanetPicture_DxtBytes(wide, high))
	{
		return ReliefMap_ProblemWords(kMapLengthWrong);
	}

	*width = wide;
	*height = high;
	return 0;
}

// Where a copy starts in a file that passed the check, for a level under PlanetPicture_Levels(width). The copies follow the heading, largest first.
inline uint64_t PlanetPicture_CopyAt(uint32_t width, uint32_t height, uint32_t level)
{
	uint64_t at = kReliefMapDdsHeadingBytes;

	for (uint32_t before = 0; before < level; before++)
	{
		at += PlanetPicture_LevelBytes(width, height, before);
	}

	return at;
}

// Copies one copy's blocks from the file into a level of a texture the card has locked. A DXT5 copy is rows of 4 x 4 blocks, 16 bytes a block;
// the card's rows are `pitch` bytes apart, which can be more than a row of blocks, never less. Exactly the copy's own rows of blocks are
// written, each exactly its own length, and nothing past them. False, with nothing written, if the card's rows are shorter than a row of
// blocks: that card's texture isn't the one asked for.
inline bool PlanetPicture_CopyBlocks(uint8_t const *from, uint32_t levelWidth, uint32_t levelHeight, uint8_t *to, uint32_t pitch)
{
	uint32_t const rows = ReliefMap_DxtRows(levelHeight);
	uint32_t const rowBytes = ReliefMap_DxtRows(levelWidth) * 16;

	if (pitch < rowBytes)
	{
		return false;
	}

	for (uint32_t row = 0; row < rows; row++)
	{
		memcpy(to + (size_t)row * pitch, from + (size_t)row * rowBytes, rowBytes);
	}

	return true;
}

#endif
