// hudson_film_raw.h: the raw frame file the Linux game films itself into. Written 2026-12-15 for the AvP port. What reads it back, and checks it, is in
// tests/hudson_film_raw_read.h (moved there 2026-12-18: the game only writes a film, and the converter and the tests read it).
//
// WHY A FILE OF OUR OWN. On Windows a Hudson run films itself with Media Foundation (hudson_video_writer.cpp) into an MP4. Linux has no such writer in the
// system and the game takes no library for one (it depends on nothing but OpenGL, and writes the rest itself), so a Linux run writes the pictures as they are
// (avpx/platform/linux/hudson_film_raw_posix.cpp), and a small program on Windows (tests/avpx_raw_to_mp4_test.cpp) hands them to the game's own film writer to make the MP4.
//
// THE FILE (film.avpxraw; the format is fixed by the lead). A header of 32 bytes, then frameCount pictures one after another. Every number is 4 bytes, the
// least significant first.
//   header:  "AVPXRAW1" (8 bytes), width, height, frames a second, frameCount, flags, 0
//            flags bit 0: the rows of every picture run from the bottom up, as glReadPixels gives them (clear: the top row first)
//   picture: width x height x 3 bytes, red, green, blue, a byte each
// A moment the game drew no picture for (it ran slower than the film's rate) is held: the writer writes the picture before it again, so the film plays at
// real speed. A picture is 3 bytes a pixel: 640 x 480 is 0.9 MB and 1280 x 720 is 2.8 MB, so 30 a second fills a disk quickly. The writer stops at the limits
// hudson_video.h names, and says how big the file came out. frameCount is written when the film ends; it is 0 in a file the game died before ending, and then
// the whole pictures that are there are the film.
//
// A FILE IS FROM OUTSIDE. What reads it checks what the header says before any of the pictures is read (tests/hudson_film_raw_read.h): the magic, every size
// (1 to 16384), the rate, the flags, a count no larger than an hour of film, and that the length of the file agrees with the count and with the size of a picture.

#ifndef HUDSON_FILM_RAW_H
#define HUDSON_FILM_RAW_H

#include <stdint.h>
#include <string.h>
#include <string>

// The size of a raw film file's header, in bytes.
static const uint32_t kHudsonFilmRawHeaderBytes = 32;
// The most pixels a raw film's picture may have across or down. A header that claims more is refused.
static const uint32_t kHudsonFilmRawMostSide = 16384;
// The most pictures a second a raw film may say it has.
static const uint32_t kHudsonFilmRawMostPerSecond = 120;
// Flag bit 0: the pictures' rows go from the bottom up, as the card gives them.
static const uint32_t kHudsonFilmRawFlagBottomUp = 1;
// flags bit 1 (added 2026-12-15 for a film too long for one file): the film goes on in the next file, named by HudsonFilmRaw_PartPath. Every file of a film made in parts
// has it set but the last, and each file's header counts that file's own pictures. The Linux writer makes parts only when it is asked to (AVPX_FILM_PARTS).
static const uint32_t kHudsonFilmRawFlagContinues = 2;

// What a raw film's header says: the size of its pictures, how many a second, how many there are (0 for not said), and the flags.
struct HudsonFilmRawHeader
{
	uint32_t width, height;
	uint32_t perSecond;
	uint32_t pictures;   // 0: not said
	uint32_t flags;
};

// Writes a number as four bytes, the smallest part first.
inline void HudsonFilmRaw_Put32(uint8_t *at, uint32_t value)
{
	at[0] = (uint8_t)(value & 0xFF);
	at[1] = (uint8_t)((value >> 8) & 0xFF);
	at[2] = (uint8_t)((value >> 16) & 0xFF);
	at[3] = (uint8_t)((value >> 24) & 0xFF);
}

// Writes a header of kHudsonFilmRawHeaderBytes bytes: the file's marker, then the numbers, then a last word of 0.
inline void HudsonFilmRaw_PutHeader(uint8_t *out, const HudsonFilmRawHeader &header)
{
	memcpy(out, "AVPXRAW1", 8);
	HudsonFilmRaw_Put32(out + 8, header.width);
	HudsonFilmRaw_Put32(out + 12, header.height);
	HudsonFilmRaw_Put32(out + 16, header.perSecond);
	HudsonFilmRaw_Put32(out + 20, header.pictures);
	HudsonFilmRaw_Put32(out + 24, header.flags);
	HudsonFilmRaw_Put32(out + 28, 0);
}

// The bytes of one picture
inline uint64_t HudsonFilmRaw_PictureBytes(uint32_t width, uint32_t height)
{
	return (uint64_t)width * height * 3;
}

// The name of the n'th file of a film made in parts (n from 1): the first file's name with "-part<n>" before its ".avpxraw"; the first file keeps its own name. An
// empty answer if the first file's name doesn't end in .avpxraw, or n is under 1.
inline std::string HudsonFilmRaw_PartPath(const std::string &firstPath, int part)
{
	static const char kEnd[] = ".avpxraw";
	size_t const endLength = sizeof(kEnd) - 1;

	if (part < 1 || firstPath.size() <= endLength || firstPath.compare(firstPath.size() - endLength, endLength, kEnd) != 0)
	{
		return std::string();
	}

	if (part == 1)
	{
		return firstPath;
	}

	return firstPath.substr(0, firstPath.size() - endLength) + "-part" + std::to_string(part) + kEnd;
}

#endif
