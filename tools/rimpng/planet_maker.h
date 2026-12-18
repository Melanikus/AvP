// Turns a colour picture into a planet's or a moon's picture file, for tools/rimpng. Written 2026-12-08 for the AvP port.
//
// avpx/game/weather-water/planet_picture_file.h says what the file has to be: a picture wrapped round the body's ball, longitude across and latitude down, so twice
// as wide as high (since 2026-12-14; before, a square picture of the disc). This only makes one. Unlike a relief map (map_maker.h), its
// pixels are colours, so a smaller copy is the plain average of the four pixels it's made from.
//
// DXT5 HERE: a block of 4 x 4 pixels takes 16 bytes. The first 8 are alpha, which is 255 for every pixel. The other 8 are colour: two 16-bit
// colours (5 bits of red, 6 of green, 5 of blue), and two bits for each pixel saying which of four colours it is: the two, or one of the two
// between them. The two are picked along the line the block's colours spread out on most, so the four lie where its pixels are.

#ifndef PLANET_MAKER_H
#define PLANET_MAKER_H

#include <math.h>
#include <stdint.h>
#include <string.h>

#include <string>
#include <vector>

#include "relief_map_file.h"
#include "planet_picture_file.h"
#include "star_system.h"
#include "png_read.h"
#include "map_maker.h"

// The body's picture name a planet picture's file has to be named for, from the path it's to be written to: the file's own name, less ".dds".
// False if that isn't a good picture name (star_system.h's PictureNameIsGood), because the game would never look for the file.
inline bool Planet_NameFromPath(std::string const &path, std::string *name)
{
	size_t const slash = path.find_last_of("/\\");
	std::string const file = (slash == std::string::npos) ? path : path.substr(slash + 1);

	if (file.size() < 5 || file.compare(file.size() - 4, 4, ".dds") != 0 || file.size() - 4 >= (size_t)StarSystem::kPictureNameBytes)
	{
		return false;
	}

	unsigned char field[StarSystem::kPictureNameBytes] = { 0 };
	memcpy(field, file.data(), file.size() - 4);

	if (!StarSystem::PictureNameIsGood(field))
	{
		return false;
	}

	*name = file.substr(0, file.size() - 4);
	return true;
}

// The picture's largest copy, four bytes a pixel: red, green, blue and 255. wantedWidth 0 keeps the image's own size, which must be twice as
// wide as high, as the game takes it; another shrinks or stretches it to wantedWidth x wantedWidth / 2. Gives back 0 if it worked, or words
// saying why it didn't (planet_picture_file.h's own words).
inline char const *Planet_MakeTop(PngPicture const &image, uint32_t wantedWidth, uint32_t *width, uint32_t *height, MapBytes *top)
{
	uint32_t const wide = wantedWidth ? wantedWidth : image.width;
	uint32_t const high = wantedWidth ? wantedWidth / 2 : image.height;
	char const *const shape = PlanetPicture_CheckShape(wide, high);

	if (shape)
	{
		return shape;
	}

	*width = wide;
	*height = high;
	top->resize((size_t)wide * high * 4);

	for (uint32_t y = 0; y < high; y++)
	{
		uint32_t const fromY0 = (uint32_t)((uint64_t)y * image.height / high);
		uint32_t const nextY = (uint32_t)(((uint64_t)y + 1) * image.height / high);
		uint32_t const fromY1 = (nextY > fromY0) ? nextY : fromY0 + 1;

		for (uint32_t x = 0; x < wide; x++)
		{
			uint32_t const fromX0 = (uint32_t)((uint64_t)x * image.width / wide);
			uint32_t const nextX = (uint32_t)(((uint64_t)x + 1) * image.width / wide);
			uint32_t const fromX1 = (nextX > fromX0) ? nextX : fromX0 + 1;

			// the image's pixels this one covers, averaged; when stretching, that's the one it falls on
			uint64_t sum[3] = { 0, 0, 0 };
			uint64_t const count = (uint64_t)(fromY1 - fromY0) * (fromX1 - fromX0);

			for (uint32_t fromY = fromY0; fromY < fromY1; fromY++)
			{
				uint8_t const *from = &image.rgb[((size_t)fromY * image.width + fromX0) * 3];

				for (uint32_t fromX = fromX0; fromX < fromX1; fromX++, from += 3)
				{
					sum[0] += from[0];
					sum[1] += from[1];
					sum[2] += from[2];
				}
			}

			uint8_t *pixel = &(*top)[((size_t)y * wide + x) * 4];

			for (int channel = 0; channel < 3; channel++)
			{
				pixel[channel] = (uint8_t)((sum[channel] + count / 2) / count);
			}

			pixel[3] = 255;
		}
	}

	return 0;
}

// Every copy, largest first, each pixel the average of the four above it. Each side halves, never under 1: once the height is 1, a pixel is
// the average of the two beside each other above it (each counted twice, so the sum is still of four)
inline std::vector<MapBytes> Planet_MakeAllCopies(MapBytes const &top, uint32_t width, uint32_t height)
{
	std::vector<MapBytes> copies(1, top);
	uint32_t const levels = PlanetPicture_Levels(width);

	for (uint32_t level = 1; level < levels; level++)
	{
		uint32_t const levelWidth = PlanetPicture_LevelSide(width, level);
		uint32_t const levelHeight = PlanetPicture_LevelSide(height, level);
		uint32_t const aboveWidth = PlanetPicture_LevelSide(width, level - 1);
		uint32_t const aboveHeight = PlanetPicture_LevelSide(height, level - 1);
		MapBytes const &above = copies[level - 1];
		MapBytes smaller((size_t)levelWidth * levelHeight * 4);

		for (uint32_t y = 0; y < levelHeight; y++)
		{
			uint32_t const y0 = (y * 2 < aboveHeight) ? y * 2 : aboveHeight - 1;
			uint32_t const y1 = (y * 2 + 1 < aboveHeight) ? y * 2 + 1 : aboveHeight - 1;

			for (uint32_t x = 0; x < levelWidth; x++)
			{
				uint32_t const x0 = (x * 2 < aboveWidth) ? x * 2 : aboveWidth - 1;
				uint32_t const x1 = (x * 2 + 1 < aboveWidth) ? x * 2 + 1 : aboveWidth - 1;
				uint8_t const *const four[4] =
				{
					&above[((size_t)y0 * aboveWidth + x0) * 4], &above[((size_t)y0 * aboveWidth + x1) * 4],
					&above[((size_t)y1 * aboveWidth + x0) * 4], &above[((size_t)y1 * aboveWidth + x1) * 4],
				};

				for (int channel = 0; channel < 4; channel++)
				{
					uint32_t const sum = (uint32_t)four[0][channel] + four[1][channel] + four[2][channel] + four[3][channel];
					smaller[((size_t)y * levelWidth + x) * 4 + channel] = (uint8_t)((sum + 2) / 4);
				}
			}
		}

		copies.push_back(smaller);
	}

	return copies;
}

// ---- DXT5's colours

inline uint32_t Planet_To565(float const *colour)
{
	uint32_t numbers[3];

	for (int channel = 0; channel < 3; channel++)
	{
		float const clamped = (colour[channel] < 0.0f) ? 0.0f : (colour[channel] > 255.0f) ? 255.0f : colour[channel];
		uint32_t const most = (channel == 1) ? 63 : 31;
		numbers[channel] = (uint32_t)(clamped * most / 255.0f + 0.5f);
	}

	return (numbers[0] << 11) | (numbers[1] << 5) | numbers[2];
}

// A 16-bit colour as 8 bits a colour, the way a card widens it: the top bits copied into the bottom
inline void Planet_From565(uint32_t colour, uint32_t *rgb)
{
	uint32_t const red = (colour >> 11) & 31, green = (colour >> 5) & 63, blue = colour & 31;

	rgb[0] = (red << 3) | (red >> 2);
	rgb[1] = (green << 2) | (green >> 4);
	rgb[2] = (blue << 3) | (blue >> 2);
}

// The four colours a block's two give, as a card works them out: with the first above the second, the two and two between them; otherwise the
// two, the one halfway, and black. This makes the first above the second, or the two the same with every pixel the first, so either way gives
// the same, and a card that always takes four colours for DXT5 does too.
inline void Planet_BlockColours(uint32_t colour0, uint32_t colour1, uint32_t (*colours)[3])
{
	Planet_From565(colour0, colours[0]);
	Planet_From565(colour1, colours[1]);

	for (int channel = 0; channel < 3; channel++)
	{
		uint32_t const first = colours[0][channel], second = colours[1][channel];

		if (colour0 > colour1)
		{
			colours[2][channel] = (2 * first + second) / 3;
			colours[3][channel] = (first + 2 * second) / 3;
		}
		else
		{
			colours[2][channel] = (first + second) / 2;
			colours[3][channel] = 0;
		}
	}
}

inline uint32_t Planet_DistanceSquared(uint32_t const *a, uint8_t const *b)
{
	uint32_t sum = 0;

	for (int channel = 0; channel < 3; channel++)
	{
		uint32_t const apart = Map_Distance(a[channel], b[channel]);
		sum += apart * apart;
	}

	return sum;
}

inline void Planet_EncodeBlock(uint8_t const *pixels, uint32_t levelWidth, uint32_t levelHeight, uint32_t blockX, uint32_t blockY, uint8_t *block)
{
	uint8_t colour[16][3];

	// a copy smaller than a block repeats its last pixels to fill it
	for (uint32_t y = 0; y < 4; y++)
	{
		for (uint32_t x = 0; x < 4; x++)
		{
			uint32_t const atX = (blockX * 4 + x < levelWidth) ? blockX * 4 + x : levelWidth - 1;
			uint32_t const atY = (blockY * 4 + y < levelHeight) ? blockY * 4 + y : levelHeight - 1;
			memcpy(colour[y * 4 + x], pixels + ((size_t)atY * levelWidth + atX) * 4, 3);
		}
	}

	// alpha: 255 and 255, and every pixel the first of them
	memset(block, 0, 16);
	block[0] = 255;
	block[1] = 255;

	// The line the colours spread out on most: the middle of them, and how each colour varies with the others. Multiplying a line by that
	// again and again turns it toward the way they spread most.
	float middle[3] = { 0.0f, 0.0f, 0.0f };

	for (int i = 0; i < 16; i++)
	{
		for (int channel = 0; channel < 3; channel++)
		{
			middle[channel] += colour[i][channel] / 16.0f;
		}
	}

	float spread[3][3] = { { 0.0f } };

	for (int i = 0; i < 16; i++)
	{
		float const away[3] = { colour[i][0] - middle[0], colour[i][1] - middle[1], colour[i][2] - middle[2] };

		for (int row = 0; row < 3; row++)
		{
			for (int column = 0; column < 3; column++)
			{
				spread[row][column] += away[row] * away[column];
			}
		}
	}

	float line[3] = { 1.0f, 1.0f, 1.0f };

	for (int round = 0; round < 8; round++)
	{
		float const next[3] =
		{
			spread[0][0] * line[0] + spread[0][1] * line[1] + spread[0][2] * line[2],
			spread[1][0] * line[0] + spread[1][1] * line[1] + spread[1][2] * line[2],
			spread[2][0] * line[0] + spread[2][1] * line[1] + spread[2][2] * line[2],
		};
		float const length = sqrtf(next[0] * next[0] + next[1] * next[1] + next[2] * next[2]);

		// a block of one colour doesn't spread at all: any line will do
		if (length < 0.0001f)
		{
			break;
		}

		for (int channel = 0; channel < 3; channel++)
		{
			line[channel] = next[channel] / length;
		}
	}

	// the two ends: the colours furthest along the line each way
	float nearest = 1e30f, furthest = -1e30f;

	for (int i = 0; i < 16; i++)
	{
		float const along = (colour[i][0] - middle[0]) * line[0] + (colour[i][1] - middle[1]) * line[1] + (colour[i][2] - middle[2]) * line[2];
		nearest = (along < nearest) ? along : nearest;
		furthest = (along > furthest) ? along : furthest;
	}

	float const end0[3] = { middle[0] + line[0] * furthest, middle[1] + line[1] * furthest, middle[2] + line[2] * furthest };
	float const end1[3] = { middle[0] + line[0] * nearest, middle[1] + line[1] * nearest, middle[2] + line[2] * nearest };
	uint32_t colour0 = Planet_To565(end0);
	uint32_t colour1 = Planet_To565(end1);

	if (colour0 < colour1)
	{
		uint32_t const swap = colour0;
		colour0 = colour1;
		colour1 = swap;
	}

	block[8] = (uint8_t)colour0;
	block[9] = (uint8_t)(colour0 >> 8);
	block[10] = (uint8_t)colour1;
	block[11] = (uint8_t)(colour1 >> 8);

	// two the same: every pixel the first, which is all the block's bits left at 0
	if (colour0 == colour1)
	{
		return;
	}

	uint32_t colours[4][3];
	Planet_BlockColours(colour0, colour1, colours);

	uint32_t bits = 0;

	for (int i = 0; i < 16; i++)
	{
		uint32_t best = 0, bestDistance = Planet_DistanceSquared(colours[0], colour[i]);

		for (uint32_t index = 1; index < 4; index++)
		{
			uint32_t const distance = Planet_DistanceSquared(colours[index], colour[i]);

			if (distance < bestDistance)
			{
				best = index;
				bestDistance = distance;
			}
		}

		bits |= best << (i * 2);
	}

	for (int i = 0; i < 4; i++)
	{
		block[12 + i] = (uint8_t)(bits >> (i * 8));
	}
}

// The file: the heading, then every copy's blocks, largest copy first, each row of blocks left to right. The heading is a relief map's
// (map_maker.h, Map_MakeDds), but as wide and as high as the picture is
inline MapBytes Planet_MakeDds(std::vector<MapBytes> const &copies, uint32_t width, uint32_t height)
{
	MapBytes file((size_t)kReliefMapDdsHeadingBytes + (size_t)PlanetPicture_DxtBytes(width, height), 0);

	memcpy(&file[0], "DDS ", 4);
	Map_PutLittle32(file, 4, 124);
	Map_PutLittle32(file, 8, 0x000A1007);       // says which of these numbers mean anything: the ones below
	Map_PutLittle32(file, 12, height);
	Map_PutLittle32(file, 16, width);
	Map_PutLittle32(file, 20, (uint32_t)PlanetPicture_LevelBytes(width, height, 0));
	Map_PutLittle32(file, 28, PlanetPicture_Levels(width));
	Map_PutLittle32(file, 76, 32);
	Map_PutLittle32(file, 80, 4);
	memcpy(&file[84], "DXT5", 4);
	Map_PutLittle32(file, 108, 0x00401008);     // a texture with smaller copies

	size_t place = kReliefMapDdsHeadingBytes;

	for (uint32_t level = 0; level < copies.size(); level++)
	{
		uint32_t const levelWidth = PlanetPicture_LevelSide(width, level);
		uint32_t const levelHeight = PlanetPicture_LevelSide(height, level);

		for (uint32_t blockY = 0; blockY < ReliefMap_DxtRows(levelHeight); blockY++)
		{
			for (uint32_t blockX = 0; blockX < ReliefMap_DxtRows(levelWidth); blockX++, place += 16)
			{
				Planet_EncodeBlock(&copies[level][0], levelWidth, levelHeight, blockX, blockY, &file[place]);
			}
		}
	}

	return file;
}

// What a card would read back for one pixel of a block: its colour, and its alpha
inline void Planet_DecodePixel(uint8_t const *block, uint32_t place, uint32_t *rgb, uint32_t *alpha)
{
	uint64_t alphaBits = 0;

	for (int i = 0; i < 6; i++)
	{
		alphaBits |= (uint64_t)block[2 + i] << (i * 8);
	}

	uint32_t const alphaIndex = (uint32_t)(alphaBits >> (place * 3)) & 7;
	uint32_t const alpha0 = block[0], alpha1 = block[1];

	// with the first alpha above the second, eight places between them; otherwise six, then 0 and 255
	if (alpha0 > alpha1)
	{
		*alpha = Map_AlphaAt(alpha0, alpha1, alphaIndex);
	}
	else
	{
		*alpha = (alphaIndex == 0) ? alpha0 : (alphaIndex == 1) ? alpha1 : (alphaIndex == 6) ? 0 : (alphaIndex == 7) ? 255 : ((6 - alphaIndex) * alpha0 + (alphaIndex - 1) * alpha1) / 5;
	}

	uint32_t colours[4][3];
	Planet_BlockColours(block[8] | ((uint32_t)block[9] << 8), block[10] | ((uint32_t)block[11] << 8), colours);

	uint32_t const bits = block[12] | ((uint32_t)block[13] << 8) | ((uint32_t)block[14] << 16) | ((uint32_t)block[15] << 24);
	memcpy(rgb, colours[(bits >> (place * 2)) & 3], 3 * sizeof(uint32_t));
}

// Reads back what was made, with the same check the game uses, and every pixel of every copy. Gives back 0 if it's good, or words saying why
// not, and the most any colour of a pixel of the full-size copy came out different by: that copy is the one seen close up. A smaller copy's
// blocks cover more of the picture, and a block's two colours and the two between them lie on one line, so they can't follow a picture
// that changes two ways at once across the block: in the 4 x 4 copy of a smooth picture of every colour, one block holds the whole picture,
// and some of its pixels come back over 100 out. That is DXT itself, seen only from far off, so those copies are read back but not counted.
inline char const *Planet_CheckDds(MapBytes const &file, std::vector<MapBytes> const &copies, uint32_t width, uint32_t height, uint32_t *largestError)
{
	uint32_t readWidth = 0, readHeight = 0;
	char const *const problem = PlanetPicture_Check(file.empty() ? (uint8_t const *)"" : &file[0], file.size(), &readWidth, &readHeight);

	if (problem)
	{
		return problem;
	}

	if (readWidth != width || readHeight != height || copies.size() != PlanetPicture_Levels(width))
	{
		return "it came back a different size";
	}

	*largestError = 0;

	for (uint32_t level = 0; level < copies.size(); level++)
	{
		uint32_t const levelWidth = PlanetPicture_LevelSide(width, level);
		uint32_t const levelHeight = PlanetPicture_LevelSide(height, level);
		uint32_t const across = ReliefMap_DxtRows(levelWidth);
		uint8_t const *blocks = &file[(size_t)PlanetPicture_CopyAt(width, height, level)];

		for (uint32_t y = 0; y < levelHeight; y++)
		{
			for (uint32_t x = 0; x < levelWidth; x++)
			{
				uint32_t rgb[3], alpha;
				Planet_DecodePixel(blocks + ((size_t)(y / 4) * across + x / 4) * 16, (y % 4) * 4 + (x % 4), rgb, &alpha);

				if (alpha != 255)
				{
					return "its alpha came back other than 255";
				}

				uint8_t const *pixel = &copies[level][((size_t)y * levelWidth + x) * 4];

				for (int channel = 0; level == 0 && channel < 3; channel++)
				{
					uint32_t const error = Map_Distance(rgb[channel], pixel[channel]);
					*largestError = (error > *largestError) ? error : *largestError;
				}
			}
		}
	}

	return 0;
}

#endif
