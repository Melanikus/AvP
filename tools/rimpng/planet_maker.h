// Turns a colour picture into a planet's or a moon's picture file, for tools/rimpng. Written 2026-12-08 for the AvP port.
//
// 3dc/planet_picture_file.h says what the file has to be. This only makes one. Unlike a relief map (map_maker.h), its pixels are colours, so a
// smaller copy is the plain average of the four pixels it's made from.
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

// The picture's largest copy, four bytes a pixel: red, green, blue and 255. wantedSide 0 keeps the image's own size, which must be square;
// another shrinks or stretches it to that. Gives back 0 if it worked, or words saying why it didn't.
inline char const *Planet_MakeTop(PngPicture const &image, uint32_t wantedSide, uint32_t *side, MapBytes *top)
{
	uint32_t const wanted = wantedSide ? wantedSide : image.width;
	ReliefMapProblem const problem = wantedSide ? ReliefMap_CheckSide(wanted, wanted) : ReliefMap_CheckSide(image.width, image.height);

	if (problem == kMapSideTooLarge || (problem == kMapFine && wanted > kPlanetPictureLargestSide))
	{
		return "its side is over 1024";
	}

	if (problem != kMapFine)
	{
		return ReliefMap_ProblemWords(problem);
	}

	*side = wanted;
	top->resize((size_t)wanted * wanted * 4);

	for (uint32_t y = 0; y < wanted; y++)
	{
		uint32_t const fromY0 = (uint32_t)((uint64_t)y * image.height / wanted);
		uint32_t const nextY = (uint32_t)(((uint64_t)y + 1) * image.height / wanted);
		uint32_t const fromY1 = (nextY > fromY0) ? nextY : fromY0 + 1;

		for (uint32_t x = 0; x < wanted; x++)
		{
			uint32_t const fromX0 = (uint32_t)((uint64_t)x * image.width / wanted);
			uint32_t const nextX = (uint32_t)(((uint64_t)x + 1) * image.width / wanted);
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

			uint8_t *pixel = &(*top)[((size_t)y * wanted + x) * 4];

			for (int channel = 0; channel < 3; channel++)
			{
				pixel[channel] = (uint8_t)((sum[channel] + count / 2) / count);
			}

			pixel[3] = 255;
		}
	}

	return 0;
}

// THE DISC (toplanet --disc). The game lays a body's picture on the body's disc edge to edge (planet_picture_file.h). A picture of a planet
// as one disc on black, as an image generator makes one, has black round its disc, which would show as a dark ring round the body. This
// cuts the picture down to the square round the disc. A row or a column is part of the disc when at least 1 pixel in 100 of it is brighter
// than kPlanetDiscDarkest in any colour, so a few specks in the black don't count. Measured on four such pictures: the black round them is
// never over 8, and the discs come out 952, 978, 943 and 952 of 1024 across, each centred to within a pixel. The square is as wide as the
// disc is at its widest, round the disc's middle; any of it past the picture's edge is black. Gives back 0 if it found a disc, or words.
uint8_t const kPlanetDiscDarkest = 16;

inline char const *Planet_CropToDisc(PngPicture const &image, PngPicture *disc)
{
	std::vector<uint32_t> rows(image.height, 0), columns(image.width, 0);

	for (uint32_t y = 0; y < image.height; y++)
	{
		uint8_t const *pixel = &image.rgb[(size_t)y * image.width * 3];

		for (uint32_t x = 0; x < image.width; x++, pixel += 3)
		{
			if (pixel[0] > kPlanetDiscDarkest || pixel[1] > kPlanetDiscDarkest || pixel[2] > kPlanetDiscDarkest)
			{
				rows[y]++;
				columns[x]++;
			}
		}
	}

	int64_t top = -1, bottom = -1, left = -1, right = -1;

	for (uint32_t y = 0; y < image.height; y++)
	{
		if ((uint64_t)rows[y] * 100 >= image.width)
		{
			top = (top < 0) ? y : top;
			bottom = y;
		}
	}

	for (uint32_t x = 0; x < image.width; x++)
	{
		if ((uint64_t)columns[x] * 100 >= image.height)
		{
			left = (left < 0) ? x : left;
			right = x;
		}
	}

	if (top < 0 || left < 0)
	{
		return "there's no disc in it: nothing is brighter than the black round it";
	}

	int64_t const across = right - left + 1;
	int64_t const down = bottom - top + 1;
	int64_t const side = (across > down) ? across : down;

	// the square's corner, so the disc's box sits in its middle
	int64_t const fromLeft = left - (side - across) / 2;
	int64_t const fromTop = top - (side - down) / 2;

	disc->width = (uint32_t)side;
	disc->height = (uint32_t)side;
	disc->rgb.assign((size_t)side * side * 3, 0);

	for (int64_t y = 0; y < side; y++)
	{
		int64_t const fromY = fromTop + y;

		if (fromY < 0 || fromY >= image.height)
		{
			continue;
		}

		for (int64_t x = 0; x < side; x++)
		{
			int64_t const fromX = fromLeft + x;

			if (fromX >= 0 && fromX < image.width)
			{
				memcpy(&disc->rgb[((size_t)y * side + x) * 3], &image.rgb[((size_t)fromY * image.width + fromX) * 3], 3);
			}
		}
	}

	return 0;
}

// The side a cut-out disc is made at, unless one is asked for: the next power of two up from its own, so no detail is lost, from 4 to 1024
inline uint32_t Planet_SideFor(uint32_t discSide)
{
	uint32_t side = kReliefMapSmallestSide;

	while (side < discSide && side < kPlanetPictureLargestSide)
	{
		side *= 2;
	}

	return side;
}

// Every copy, largest first, each pixel the average of the four above it
inline std::vector<MapBytes> Planet_MakeAllCopies(MapBytes const &top, uint32_t side)
{
	std::vector<MapBytes> copies(1, top);
	uint32_t const levels = ReliefMap_Levels(side);

	for (uint32_t level = 1; level < levels; level++)
	{
		uint32_t const levelSide = ReliefMap_LevelSide(side, level);
		uint32_t const aboveSide = levelSide * 2;
		MapBytes const &above = copies[level - 1];
		MapBytes smaller((size_t)levelSide * levelSide * 4);

		for (uint32_t y = 0; y < levelSide; y++)
		{
			for (uint32_t x = 0; x < levelSide; x++)
			{
				uint8_t const *first = &above[((size_t)y * 2 * aboveSide + x * 2) * 4];
				uint8_t const *below = first + (size_t)aboveSide * 4;

				for (int channel = 0; channel < 4; channel++)
				{
					uint32_t const sum = (uint32_t)first[channel] + first[4 + channel] + below[channel] + below[4 + channel];
					smaller[((size_t)y * levelSide + x) * 4 + channel] = (uint8_t)((sum + 2) / 4);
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

inline void Planet_EncodeBlock(uint8_t const *pixels, uint32_t levelSide, uint32_t blockX, uint32_t blockY, uint8_t *block)
{
	uint8_t colour[16][3];

	// a copy smaller than a block repeats its last pixels to fill it
	for (uint32_t y = 0; y < 4; y++)
	{
		for (uint32_t x = 0; x < 4; x++)
		{
			uint32_t const atX = (blockX * 4 + x < levelSide) ? blockX * 4 + x : levelSide - 1;
			uint32_t const atY = (blockY * 4 + y < levelSide) ? blockY * 4 + y : levelSide - 1;
			memcpy(colour[y * 4 + x], pixels + ((size_t)atY * levelSide + atX) * 4, 3);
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
inline char const *Planet_CheckDds(MapBytes const &file, std::vector<MapBytes> const &copies, uint32_t side, uint32_t *largestError)
{
	uint32_t readSide = 0;
	char const *const problem = PlanetPicture_Check(file.empty() ? (uint8_t const *)"" : &file[0], file.size(), &readSide);

	if (problem)
	{
		return problem;
	}

	if (readSide != side || copies.size() != ReliefMap_Levels(side))
	{
		return "it came back a different size";
	}

	*largestError = 0;

	for (uint32_t level = 0; level < copies.size(); level++)
	{
		uint32_t const levelSide = ReliefMap_LevelSide(side, level);
		uint32_t const across = ReliefMap_DxtRows(levelSide);
		uint8_t const *blocks = &file[(size_t)PlanetPicture_CopyAt(side, level)];

		for (uint32_t y = 0; y < levelSide; y++)
		{
			for (uint32_t x = 0; x < levelSide; x++)
			{
				uint32_t rgb[3], alpha;
				Planet_DecodePixel(blocks + ((size_t)(y / 4) * across + x / 4) * 16, (y % 4) * 4 + (x % 4), rgb, &alpha);

				if (alpha != 255)
				{
					return "its alpha came back other than 255";
				}

				uint8_t const *pixel = &copies[level][((size_t)y * levelSide + x) * 4];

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
