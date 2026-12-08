// Turns a colour picture into a planet's or a moon's picture file, for tools/rimpng. Written 2026-12-08 for the AvP port.
//
// STUBS, so the test's rows fail first: the making comes in the next commit.

#ifndef PLANET_MAKER_H
#define PLANET_MAKER_H

#include <stdint.h>
#include <string.h>

#include <string>
#include <vector>

#include "relief_map_file.h"
#include "planet_picture_file.h"
#include "star_system.h"
#include "png_read.h"
#include "map_maker.h"

inline bool Planet_NameFromPath(std::string const &path, std::string *name)
{
	(void)path;
	(void)name;
	return false;
}

inline char const *Planet_MakeTop(PngPicture const &image, uint32_t wantedSide, uint32_t *side, MapBytes *top)
{
	(void)image;
	(void)wantedSide;
	(void)side;
	(void)top;
	return "it isn't made yet";
}

inline std::vector<MapBytes> Planet_MakeAllCopies(MapBytes const &top, uint32_t side)
{
	(void)side;
	return std::vector<MapBytes>(1, top);
}

inline void Planet_EncodeBlock(uint8_t const *pixels, uint32_t levelSide, uint32_t blockX, uint32_t blockY, uint8_t *block)
{
	(void)pixels;
	(void)levelSide;
	(void)blockX;
	(void)blockY;
	memset(block, 0, 16);
}

inline void Planet_DecodePixel(uint8_t const *block, uint32_t place, uint32_t *rgb, uint32_t *alpha)
{
	(void)block;
	(void)place;
	rgb[0] = rgb[1] = rgb[2] = 0;
	*alpha = 0;
}

inline char const *Planet_CheckDds(MapBytes const &file, std::vector<MapBytes> const &copies, uint32_t side, uint32_t *largestError)
{
	(void)file;
	(void)copies;
	(void)side;
	*largestError = 255;
	return "it isn't made yet";
}

#endif
