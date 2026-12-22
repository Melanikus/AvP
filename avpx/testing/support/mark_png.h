// A tester's mark carries its own words inside its picture: text chunks (PNG's tEXt) put into the picture's bytes, so a picture sent alone, in a message
// or a post, still says which build, level, place and way of looking it was. Written 2026-12-22 for the AvP port.
//
// WHY: testers send a picture and a few words, and nobody sends logs. The mark's line is in the log too (mark_files.h), but a picture cannot be
// asked "where was this?". Some chat programs strip the text chunks of a picture they re-save: for those, the same numbers are also written on the
// picture itself, where it cannot be taken off (mark_key.cpp).
//
// WHAT IT DOES: puts a few "key = value" lines into a PNG in memory, right after its header chunk (IHDR), each as a tEXt chunk with its own CRC-32, and
// reads them back. It only ever adds chunks: the picture's own bytes after the header are copied whole, never looked into or changed.
//
// THE INPUT IS HOSTILE: the picture comes from the card's saver, but this reads it as bytes anyway: the PNG signature and a header chunk of exactly 13 bytes
// must be there first, and every length is checked against the bytes left before it is used. The words are cut to fixed caps (kMarkPngMost...), and
// anything that is not printable plain ASCII is turned into a "?", so a name or a path that got into a value cannot carry control characters or
// bytes that mean something else. No pointer into the picture is kept, and nothing here writes a file or reads one.
//
// tests/mark_files_test.cpp tries all of it, including a picture cut short, a chunk that claims more bytes than there are, and values over the caps.
#ifndef MARK_PNG_H
#define MARK_PNG_H

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include <string>
#include <utility>
#include <vector>

// The most text chunks one mark adds, and the longest key (PNG's own limit is 79) and value, in bytes. Together they keep what is added under 16 KB.
static const size_t kMarkPngMostChunks = 16;
static const size_t kMarkPngMostKeyBytes = 79;
static const size_t kMarkPngMostValueBytes = 900;

// The biggest picture a mark is put into. A picture of a 2560 x 1440 screen is about 8 MB; the cap leaves room, and a surprise is left alone.
static const size_t kMarkPngMostPictureBytes = 128u * 1024u * 1024u;

// The most chunks looked through when reading words back, so a picture of a million small chunks cannot hold anything up
static const size_t kMarkPngMostChunksLookedAt = 4096;

// PNG's CRC-32 (the polynomial 0xEDB88320, the same as zlib's), of the bytes given
inline uint32_t MarkPng_Crc32(const uint8_t *bytes, size_t count)
{
	static uint32_t table[256];
	static bool made = false;

	if (!made)
	{
		for (uint32_t n = 0; n < 256; n++)
		{
			uint32_t c = n;

			for (int k = 0; k < 8; k++)
			{
				c = (c & 1u) ? (0xEDB88320u ^ (c >> 1)) : (c >> 1);
			}

			table[n] = c;
		}

		made = true;
	}

	uint32_t crc = 0xFFFFFFFFu;

	for (size_t i = 0; i < count; i++)
	{
		crc = table[(crc ^ bytes[i]) & 0xFFu] ^ (crc >> 8);
	}

	return crc ^ 0xFFFFFFFFu;
}

inline uint32_t MarkPng_ReadBigEndian(const uint8_t *at)
{
	return ((uint32_t)at[0] << 24) | ((uint32_t)at[1] << 16) | ((uint32_t)at[2] << 8) | (uint32_t)at[3];
}

inline void MarkPng_WriteBigEndian(std::vector<uint8_t> *out, uint32_t value)
{
	out->push_back((uint8_t)(value >> 24));
	out->push_back((uint8_t)(value >> 16));
	out->push_back((uint8_t)(value >> 8));
	out->push_back((uint8_t)value);
}

// Printable plain ASCII only, as a key or a value: anything else is a "?". A key also cannot start or end with a space (PNG's rule).
inline std::string MarkPng_Plain(const std::string &words, size_t most)
{
	std::string plain;

	for (size_t i = 0; i < words.size() && plain.size() < most; i++)
	{
		unsigned char const c = (unsigned char)words[i];
		plain.push_back((c >= 32 && c <= 126) ? (char)c : '?');
	}

	return plain;
}

// Is this the start of a PNG, with a header chunk of 13 bytes first? Then the size of that chunk with its length and CRC (25 bytes) is the offset after it.
inline bool MarkPng_HasHeader(const uint8_t *png, size_t size)
{
	static const uint8_t signature[8] = { 0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A };

	return png && size >= 8 + 25 && size <= kMarkPngMostPictureBytes && memcmp(png, signature, 8) == 0 && MarkPng_ReadBigEndian(png + 8) == 13 && memcmp(png + 12, "IHDR", 4) == 0;
}

// Puts the key and value pairs into the picture as tEXt chunks right after its header, into out. False (and out left empty) when the bytes are not a PNG
// with a header first, or are bigger than the cap; the pairs past kMarkPngMostChunks, and a pair with an empty key, are left out. Keys and values are cut and
// made plain as above.
inline bool MarkPng_AddText(const uint8_t *png, size_t size, const std::vector<std::pair<std::string, std::string> > &words, std::vector<uint8_t> *out)
{
	out->clear();

	if (!MarkPng_HasHeader(png, size))
	{
		return false;
	}

	size_t const afterHeader = 8 + 25;
	std::vector<uint8_t> added;
	size_t chunks = 0;

	for (size_t i = 0; i < words.size() && chunks < kMarkPngMostChunks; i++)
	{
		std::string key = MarkPng_Plain(words[i].first, kMarkPngMostKeyBytes);

		while (!key.empty() && key[0] == ' ')
		{
			key.erase(0, 1);
		}

		while (!key.empty() && key[key.size() - 1] == ' ')
		{
			key.erase(key.size() - 1, 1);
		}

		if (key.empty())
		{
			continue;
		}

		std::string const value = MarkPng_Plain(words[i].second, kMarkPngMostValueBytes);
		std::vector<uint8_t> data;
		data.insert(data.end(), key.begin(), key.end());
		data.push_back(0);
		data.insert(data.end(), value.begin(), value.end());

		std::vector<uint8_t> typeAndData;
		typeAndData.push_back('t');
		typeAndData.push_back('E');
		typeAndData.push_back('X');
		typeAndData.push_back('t');
		typeAndData.insert(typeAndData.end(), data.begin(), data.end());

		MarkPng_WriteBigEndian(&added, (uint32_t)data.size());
		added.insert(added.end(), typeAndData.begin(), typeAndData.end());
		MarkPng_WriteBigEndian(&added, MarkPng_Crc32(typeAndData.data(), typeAndData.size()));
		chunks++;
	}

	out->reserve(size + added.size());
	out->insert(out->end(), png, png + afterHeader);
	out->insert(out->end(), added.begin(), added.end());
	out->insert(out->end(), png + afterHeader, png + size);
	return true;
}

// The value of the first tEXt chunk whose key is exactly key, if the picture has one and it is whole (its CRC right). False if not. At most
// kMarkPngMostChunksLookedAt chunks are looked at.
inline bool MarkPng_ReadText(const uint8_t *png, size_t size, const std::string &key, std::string *value)
{
	if (!MarkPng_HasHeader(png, size))
	{
		return false;
	}

	size_t at = 8;

	for (size_t looked = 0; looked < kMarkPngMostChunksLookedAt && at + 12 <= size; looked++)
	{
		uint32_t const length = MarkPng_ReadBigEndian(png + at);

		if ((size_t)length > size - at - 12)
		{
			return false;   // it claims more bytes than there are
		}

		const uint8_t *const type = png + at + 4;
		const uint8_t *const data = png + at + 8;

		if (memcmp(type, "tEXt", 4) == 0 && length >= 2)
		{
			const uint8_t *const stop = (const uint8_t *)memchr(data, 0, length);

			if (stop && (size_t)(stop - data) == key.size() && memcmp(data, key.data(), key.size()) == 0 &&
				MarkPng_ReadBigEndian(data + length) == MarkPng_Crc32(type, (size_t)length + 4))
			{
				value->assign((const char *)stop + 1, (size_t)(data + length - (stop + 1)));
				return true;
			}
		}

		if (memcmp(type, "IEND", 4) == 0)
		{
			return false;
		}

		at += (size_t)length + 12;
	}

	return false;
}

#endif
