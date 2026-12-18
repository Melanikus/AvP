// Turns a picture into the sky's cloud picture, for tools/rimpng. Written 2026-12-14 for the AvP port.
//
// WHAT IT'S FOR: a level whose sky has no stars draws moving clouds (avpx/renderer/shared/kshape.cpp RenderSky): one small picture, tiled over and over across
// the sky in three layers, each drifting its own way. AvPx and the level editor draw OUR picture there (avpx/game/hud/d3d_hud.h says where it lives),
// so this makes it. It is grey on black: the sky adds it over what is behind (glowing), so black is clear sky and white is the thickest cloud.
//
// HOW:
//   - THE SIZE: square, 128 x 128 unless asked (--side). The sky's sums are made for 128 texels a side (kshape.cpp, HELD TO 30 BITS: the
//     drift dropped there is whole widths of a 128 picture). The picture it's made from must be square too, a whole number of times as wide;
//     each pixel made is the plain average of the pixels it covers, in grey (0.299 red + 0.587 green + 0.114 blue).
//   - THE EDGES JOINED: the picture is tiled, so its right edge sits against its left one and its bottom against its top. Whatever the edges
//     differ by, row by row (and then column by column), is spread evenly across the whole row: the left edge is raised by half of it, the
//     right one lowered by half, and every pixel between by its share. So the two edges come out the same, the seam is gone at the size the
//     game draws, and nothing moves by more than half of what the edges differed by. It is done after the shrinking, so it holds exactly
//     at that size.
//   - THE FILE: a .rim (an IFF ILBM picture, as the game's own are): 8 planes, a colour table of 256 greys, not packed. The game's own
//     RimLoader reads it back before it is kept (rimpng.cpp ToSky), so only a file the game takes is ever written.

#ifndef SKY_MAKER_H
#define SKY_MAKER_H

#include <math.h>
#include <stdint.h>

#include <vector>

#include "png_read.h"
#include "map_maker.h"   // MapBytes, Map_AddBig32

uint32_t const kSkySmallestSide = 4;
uint32_t const kSkyLargestSide = 1024;
uint32_t const kSkyDefaultSide = 128;

// The grey picture, side x side, one byte a pixel, from a square picture a whole number of times as wide. Gives back 0 if it worked, or words
// saying why it didn't
inline char const *Sky_MakeGrey(PngPicture const &image, uint32_t side, std::vector<uint8_t> *grey)
{
	if (side < kSkySmallestSide || side > kSkyLargestSide || (side & (side - 1)) != 0)
	{
		return "the cloud picture's side has to be a power of two, from 4 to 1024";
	}

	if (image.width != image.height)
	{
		return "it isn't square";
	}

	if (image.width < side || image.width % side != 0)
	{
		return "it isn't a whole number of times as wide as the cloud picture is to be";
	}

	uint32_t const each = image.width / side;
	grey->assign((size_t)side * side, 0);

	for (uint32_t y = 0; y < side; y++)
	{
		for (uint32_t x = 0; x < side; x++)
		{
			double sum = 0.0;

			for (uint32_t dy = 0; dy < each; dy++)
			{
				uint8_t const *row = &image.rgb[((size_t)(y * each + dy) * image.width + (size_t)x * each) * 3];

				for (uint32_t dx = 0; dx < each; dx++)
				{
					sum += 0.299 * row[dx * 3] + 0.587 * row[dx * 3 + 1] + 0.114 * row[dx * 3 + 2];
				}
			}

			double const mean = sum / ((double)each * each);
			(*grey)[(size_t)y * side + x] = (uint8_t)(mean < 0.0 ? 0 : mean > 255.0 ? 255 : (uint32_t)(mean + 0.5));
		}
	}

	return 0;
}

// THE EDGES JOINED (above), across and then down. Gives back the most any pixel moved, out of 255
inline uint32_t Sky_JoinEdges(std::vector<uint8_t> *grey, uint32_t side)
{
	std::vector<double> value(grey->begin(), grey->end());

	// pass 0: each row's right edge against its left one; pass 1: each column's bottom edge against its top one
	for (int pass = 0; pass < 2; pass++)
	{
		for (uint32_t line = 0; line < side; line++)
		{
			auto at = [&](uint32_t i) -> double & { return pass == 0 ? value[(size_t)line * side + i] : value[(size_t)i * side + line]; };
			double const apart = at(side - 1) - at(0);

			for (uint32_t i = 0; i < side; i++)
			{
				at(i) += apart * (0.5 - (double)i / (double)(side - 1));
			}
		}
	}

	uint32_t most = 0;

	for (size_t i = 0; i < value.size(); i++)
	{
		double const v = value[i] < 0.0 ? 0.0 : value[i] > 255.0 ? 255.0 : value[i];
		uint8_t const made = (uint8_t)(v + 0.5);
		uint32_t const moved = (made > (*grey)[i]) ? made - (*grey)[i] : (*grey)[i] - made;
		most = moved > most ? moved : most;
		(*grey)[i] = made;
	}

	return most;
}

// THE FILE (above): 8 planes, lowest bit first, and a colour table of 256 greys, colour n being n, n, n
inline MapBytes Sky_MakeRim(std::vector<uint8_t> const &grey, uint32_t side)
{
	uint32_t const planes = 8;
	uint32_t const rowBytes = (side + 7) / 8;
	uint32_t const bodyBytes = rowBytes * planes * side;
	uint32_t const tableBytes = 256 * 3;
	MapBytes file;

	file.insert(file.end(), { 'F', 'O', 'R', 'M' });
	Map_AddBig32(file, 4 + 8 + 20 + 8 + tableBytes + 8 + bodyBytes);
	file.insert(file.end(), { 'I', 'L', 'B', 'M', 'B', 'M', 'H', 'D' });
	Map_AddBig32(file, 20);
	file.push_back((uint8_t)(side >> 8));
	file.push_back((uint8_t)side);
	file.push_back((uint8_t)(side >> 8));
	file.push_back((uint8_t)side);
	Map_AddBig32(file, 0);                               // where it goes on a page, which means nothing here
	file.push_back((uint8_t)planes);
	file.push_back(0);                                   // no see-through colour
	file.push_back(0);                                   // not packed
	file.push_back(0);
	file.push_back(0);                                   // the see-through colour, which it doesn't have
	file.push_back(0);
	file.push_back(1);                                   // pixels are square
	file.push_back(1);
	file.push_back((uint8_t)(side >> 8));
	file.push_back((uint8_t)side);
	file.push_back((uint8_t)(side >> 8));
	file.push_back((uint8_t)side);
	file.insert(file.end(), { 'C', 'M', 'A', 'P' });
	Map_AddBig32(file, tableBytes);

	for (uint32_t n = 0; n < 256; n++)
	{
		file.insert(file.end(), { (uint8_t)n, (uint8_t)n, (uint8_t)n });
	}

	file.insert(file.end(), { 'B', 'O', 'D', 'Y' });
	Map_AddBig32(file, bodyBytes);

	size_t place = file.size();
	file.resize(place + bodyBytes, 0);

	for (uint32_t y = 0; y < side; y++)
	{
		for (uint32_t plane = 0; plane < planes; plane++, place += rowBytes)
		{
			for (uint32_t x = 0; x < side; x++)
			{
				if ((grey[(size_t)y * side + x] >> plane) & 1)
				{
					file[place + x / 8] |= (uint8_t)(128u >> (x % 8));
				}
			}
		}
	}

	return file;
}

#endif
