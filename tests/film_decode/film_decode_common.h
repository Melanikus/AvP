// film_decode_common.h: what the film decode probe's three files share. Written 2026-12-15 for the AvP port (the Linux build's films).
//
// The two decoders have a FileStream.h and a BitReader.h each, with the same names, so a file can include one decoder or the other and never both: the Bink decoding is in
// film_decode_bink.cpp, the Smacker decoding in film_decode_smacker.cpp, and film_decode_probe.cpp (the main) asks each by these two calls.
// The film each is asked for is a plain file name in the folder the probe runs in (plain_file_here.h): the probe never makes a path of what it is given on its command line.

#ifndef FILM_DECODE_COMMON_H
#define FILM_DECODE_COMMON_H

#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>

void DecodeBink(const std::string &path);
void DecodeSmacker(const std::string &path);

// 64-bit FNV-1a, over the bytes in the order they came
struct Fnv
{
	uint64_t value;

	Fnv() : value(14695981039346656037ull) {}

	void Add(const uint8_t *bytes, size_t count)
	{
		for (size_t i = 0; i < count; i++)
		{
			value ^= bytes[i];
			value *= 1099511628211ull;
		}
	}
};


#endif
