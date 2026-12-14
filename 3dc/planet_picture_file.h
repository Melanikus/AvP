// What a planet's or a moon's picture file has to be, and where the game looks for it. Written 2026-12-08 for the AvP port.
//
// A level's star system (star_system.h) can give each body a picture name. The picture is a file anyone could have made, so nothing in it is
// trusted (Tao 3). This is all sums on bytes already in memory, with nothing of the game and no graphics card, so a test can throw anything at
// it. The game (planet_picture.cpp) and tools/rimpng both use it, so a picture the tool makes passes the same checks in the game.
//
// WHERE: graphics/AvPx/planets/<name>.dds, in that one folder. <name> is the body's picture name, and it's used only if star_system.h's
// PictureNameIsGood takes it: 1 to 31 of a-z, 0-9 and -, so it can only ever name a file in that folder.
//
// WHAT: the one layout a relief map's .dds has (relief_map_file.h, ReliefMap_CheckDds): DXT5, square, a power of two, with the full set of
// smaller copies, and exactly as long as its heading says. The graphics card unpacks DXT5 itself, so any bytes at all are safe inside the
// copies, and all there is to check is the heading and the length. Here the side is 4 to 1024, not 2048: sixteen bodies at 1024 already take
// about 22 MB, and a body on the sky never covers more of the screen than that.
//
// HOW IT'S DRAWN: the whole picture on the body's disc, edge to edge (shaders/lightSkyBody.psh), so a picture is the body seen face-on with
// its disc touching all four edges, and its top is the body's north: the picture turns with the way its spin axis points on the sky. There's no number in the record for how much of the picture the disc fills: tools/rimpng's toplanet
// --disc cuts a picture of a disc on black down to the disc before it packs it.
//
// THE FILE'S SIZE IS CHECKED BEFORE A BYTE OF IT IS READ: 1024 with its copies is 1,398,256 bytes, and no longer file can pass. Since a file
// must be exactly as long as its heading says, that size alone also keeps out every side over 1024.

#ifndef PLANET_PICTURE_FILE_H
#define PLANET_PICTURE_FILE_H

#include <stdint.h>
#include <string.h>

#include <string>

#include "relief_map_file.h"
#include "star_system.h"

uint32_t const kPlanetPictureLargestSide = 1024;

// kReliefMapDdsHeadingBytes + ReliefMap_DxtBytes(kPlanetPictureLargestSide): the heading and every copy of the largest picture
// (tests/planet_picture_test.cpp checks the sum)
uint64_t const kPlanetPictureMostFileBytes = 1398256;

char const kPlanetPictureFolder[] = "graphics/AvPx/planets/";

// The file a body's picture name names (StarSystem::kPictureNameBytes bytes, as its record holds them), or false when the body has no picture
// or its name isn't a good one. The record's reader checked the name already. It's checked again here, with the same function, because this is
// where it becomes a path.
inline bool PlanetPicture_FileName(unsigned char const *nameField, std::string *fileName)
{
	if (StarSystem::NoPicture(nameField) || !StarSystem::PictureNameIsGood(nameField))
	{
		return false;
	}

	// a good name ends with a 0 inside its bytes, so it can be read as words
	*fileName = std::string(kPlanetPictureFolder) + reinterpret_cast<char const *>(nameField) + ".dds";
	return true;
}

// 0 when a file of this size may be read; otherwise words to follow "this picture isn't used, because". It's asked with the size alone,
// before a byte of the file is read.
inline char const *PlanetPicture_CheckSize(uint64_t fileBytes)
{
	return (fileBytes > kPlanetPictureMostFileBytes) ? "it's longer than a planet's picture can be: 1024 x 1024 with its smaller copies is the largest, 1398256 bytes" : 0;
}

// 0 when the file can be used, with its side; otherwise words to follow "this picture isn't used, because"
inline char const *PlanetPicture_Check(uint8_t const *file, uint64_t fileBytes, uint32_t *side)
{
	char const *const tooLong = PlanetPicture_CheckSize(fileBytes);

	if (tooLong)
	{
		return tooLong;
	}

	ReliefMapProblem const problem = ReliefMap_CheckDds(file, fileBytes, side);

	// a heading that says a side over the relief maps' own limit is over this one too: these words say the limit that matters here
	if (problem == kMapSideTooLarge)
	{
		return "its side is over 1024";
	}

	return (problem == kMapFine) ? 0 : ReliefMap_ProblemWords(problem);
}

// Where a copy starts in a file that passed the check, for a level under ReliefMap_Levels(side). The copies follow the heading, largest first.
inline uint64_t PlanetPicture_CopyAt(uint32_t side, uint32_t level)
{
	uint64_t at = kReliefMapDdsHeadingBytes;

	for (uint32_t before = 0; before < level; before++)
	{
		at += ReliefMap_DxtLevelBytes(ReliefMap_LevelSide(side, before));
	}

	return at;
}

// Copies one copy's blocks from the file into a level of a texture the card has locked. A DXT5 copy is rows of 4 x 4 blocks, 16 bytes a block;
// the card's rows are `pitch` bytes apart, which can be more than a row of blocks, never less. Exactly the copy's own rows of blocks are
// written, each exactly its own length, and nothing past them. False, with nothing written, if the card's rows are shorter than a row of
// blocks: that card's texture isn't the one asked for.
inline bool PlanetPicture_CopyBlocks(uint8_t const *from, uint32_t levelSide, uint8_t *to, uint32_t pitch)
{
	uint32_t const rows = ReliefMap_DxtRows(levelSide);
	uint32_t const rowBytes = rows * 16;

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
