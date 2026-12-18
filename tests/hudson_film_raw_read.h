// hudson_film_raw_read.h: the reading half of the raw film file (avpx/testing/hudson/hudson_film_raw.h): what checks a raw film's header and length before any picture is read.
// Written 2026-12-18 for the AvP port, by moving these two functions out of hudson_film_raw.h unchanged.
//
// WHY IT IS HERE, IN tests. The game only WRITES a raw film (avpx/platform/linux/hudson_film_raw_posix.cpp). Nothing in the game reads one back: the program that does is the
// converter to an MP4, tests/avpx_raw_to_mp4_test.cpp, which is a tool of ours and not a part of the game, and the tests of the format. The release's check of new
// functions (tools/check-new-functions.ps1) refuses a function the game doesn't use, so what only the converter and the tests use lives beside them.

#ifndef HUDSON_FILM_RAW_READ_H
#define HUDSON_FILM_RAW_READ_H

#include "hudson_film_raw.h"

inline uint32_t HudsonFilmRaw_Get32(const uint8_t *at)
{
	return (uint32_t)at[0] | ((uint32_t)at[1] << 8) | ((uint32_t)at[2] << 16) | ((uint32_t)at[3] << 24);
}

// Why a header can't be used, or 0 if it can (and it is read into *header). The 32 bytes are all there: the caller read that many.
inline const char *HudsonFilmRaw_WhyNotHeader(const uint8_t *in, HudsonFilmRawHeader *header)
{
	if (memcmp(in, "AVPXRAW1", 8) != 0)
	{
		return "the file doesn't begin with AVPXRAW1, so it isn't one of the game's raw films";
	}

	uint32_t const width = HudsonFilmRaw_Get32(in + 8);
	uint32_t const height = HudsonFilmRaw_Get32(in + 12);

	if (width < 1 || height < 1 || width > kHudsonFilmRawMostSide || height > kHudsonFilmRawMostSide)
	{
		return "the picture's size is outside 1 to 16384 a side";
	}

	uint32_t const perSecond = HudsonFilmRaw_Get32(in + 16);

	if (perSecond < 1 || perSecond > kHudsonFilmRawMostPerSecond)
	{
		return "the film's rate is outside 1 to 120 pictures a second";
	}

	uint32_t const pictures = HudsonFilmRaw_Get32(in + 20);

	// no more than an hour of film
	if (pictures > perSecond * 3600)
	{
		return "the file says it holds more pictures than an hour of film";
	}

	uint32_t const flags = HudsonFilmRaw_Get32(in + 24);

	if ((flags & ~(kHudsonFilmRawFlagBottomUp | kHudsonFilmRawFlagContinues)) != 0)
	{
		return "the file's flags say something this reader doesn't know";
	}

	if (HudsonFilmRaw_Get32(in + 28) != 0)
	{
		return "the file says something this reader doesn't know";
	}

	header->width = width;
	header->height = height;
	header->perSecond = perSecond;
	header->pictures = pictures;
	header->flags = flags;
	return 0;
}

// Whether the length of the file agrees with the header, and how many pictures it holds: the whole ones that are there. A file the game ended properly says
// how many it holds, and the length has to be the header and exactly that many; one it didn't (a count of 0) is the whole pictures that are there. Gives
// back why it doesn't agree, or 0.
inline const char *HudsonFilmRaw_WhyNotLength(const HudsonFilmRawHeader &header, uint64_t fileBytes, uint32_t *pictures)
{
	if (fileBytes < kHudsonFilmRawHeaderBytes)
	{
		return "the file is shorter than its header";
	}

	uint64_t const each = HudsonFilmRaw_PictureBytes(header.width, header.height);
	uint64_t const there = (fileBytes - kHudsonFilmRawHeaderBytes) / each;

	if (header.pictures != 0)
	{
		if (there * each != fileBytes - kHudsonFilmRawHeaderBytes || there != header.pictures)
		{
			return "the length of the file doesn't agree with the number of pictures it says it holds";
		}
	}
	else if (there > (uint64_t)header.perSecond * 3600)
	{
		return "the file holds more than an hour of film";
	}

	*pictures = (uint32_t)there;
	return 0;
}

#endif
