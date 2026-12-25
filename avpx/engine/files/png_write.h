// png_write.h: a picture made into a PNG file's bytes, with nothing but this file. Written 2026-12-15 for the AvP port (the OpenGL build's screenshot).
//
// WHY. On Windows the game's screenshot is saved by D3DX (a Windows library). The Linux build has no such library, and the rule for it is "no dependencies other
// than OpenGL", so a picture file has to be made by our own code. PNG is the one a person can open anywhere; its standard allows a picture to be stored WITHOUT
// squeezing it (a "stored" block of the zlib format), which is what this does. The file is bigger than a squeezed one (a 1920 x 1080 picture is 6 MB) and the code
// is short enough to read through: a signature, three chunks, and a few sums.
//
// THE PICTURE IT TAKES is the one the renderer reads back (platform_gl_readback.h): four bytes a pixel, blue, green, red and one that is not used, the top row
// first. It is written as 8 bits each of red, green and blue (colour type 2), no alpha, no interlacing, no filter.
//
// WHAT COMES IN IS CHECKED. The sides come from the window and the rows' width from the caller, and a screen can be anything. A side of 0 or over 16384, a row
// narrower than the pixels in it, or a picture whose bytes would pass kPngWriteMostBytes (sums made in 64 bits, so no number can wrap) is refused, with the
// reason, and nothing is written to the answer.
//
// THE BYTES, IN ORDER (the file's standard is https://www.w3.org/TR/png/, and the zlib format's is RFC 1950 and 1951):
//   8 bytes   the signature 89 50 4E 47 0D 0A 1A 0A
//   IHDR      width, height (4 bytes each, big end first), depth 8, colour type 2, compression 0, filter 0, interlace 0
//   IDAT      one chunk: the zlib header 78 01, then the rows ("0" and the row's red, green, blue for each pixel) in stored blocks of at most 65535 bytes (each: 1 byte
//             that is 1 for the last block and 0 for the rest, then the block's length and its complement as 2 bytes each, little end first, then the bytes), then the
//             Adler-32 sum of all the row bytes, big end first
//   IEND      nothing
// Each chunk is its length (4 bytes), its name (4), its bytes, and the CRC-32 of the name and the bytes (4).

#ifndef PNG_WRITE_H
#define PNG_WRITE_H

#include <stddef.h>
#include <stdint.h>
#include <vector>

// The most pixels a picture written as a PNG may have on a side.
uint32_t const kPngWriteMostSide = 16384;
uint64_t const kPngWriteMostBytes = 256ull * 1024 * 1024;   // the rows' bytes, before they are put in blocks: 8192 x 8192 pixels is 192 MiB

// The CRC-32 of the PNG standard (the polynomial 0xEDB88320, as zip and gzip use), of a run of bytes after what came before it (start 0 for the first run)
inline uint32_t PngWrite_Crc32(uint32_t crc, const uint8_t *bytes, size_t count)
{
	static uint32_t table[256];
	static bool made = false;

	if (!made)
	{
		for (uint32_t n = 0; n < 256; n++)
		{
			uint32_t c = n;

			for (int bit = 0; bit < 8; bit++)
			{
				c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
			}

			table[n] = c;
		}

		made = true;
	}

	uint32_t c = crc ^ 0xFFFFFFFFu;

	for (size_t i = 0; i < count; i++)
	{
		c = table[(c ^ bytes[i]) & 0xFF] ^ (c >> 8);
	}

	return c ^ 0xFFFFFFFFu;
}

// The Adler-32 sum of RFC 1950, of a run of bytes after what came before it (start 1 for the first run)
inline uint32_t PngWrite_Adler32(uint32_t adler, const uint8_t *bytes, size_t count)
{
	uint32_t a = adler & 0xFFFF;
	uint32_t b = (adler >> 16) & 0xFFFF;

	for (size_t i = 0; i < count; i++)
	{
		a = (a + bytes[i]) % 65521;
		b = (b + a) % 65521;
	}

	return (b << 16) | a;
}

// Adds a 32-bit number to the end of a byte list, the biggest byte first, as a PNG writes it.
inline void PngWrite_PutBigEnd(std::vector<uint8_t> *to, uint32_t value)
{
	to->push_back((uint8_t)(value >> 24));
	to->push_back((uint8_t)(value >> 16));
	to->push_back((uint8_t)(value >> 8));
	to->push_back((uint8_t)value);
}

// One chunk: its length, its name, its bytes and the CRC of the name and the bytes
inline void PngWrite_PutChunk(std::vector<uint8_t> *to, const char *name, const uint8_t *bytes, size_t count)
{
	size_t const start = to->size() + 4;   // where the name begins

	PngWrite_PutBigEnd(to, (uint32_t)count);
	to->insert(to->end(), name, name + 4);

	if (count > 0)
	{
		to->insert(to->end(), bytes, bytes + count);
	}

	PngWrite_PutBigEnd(to, PngWrite_Crc32(0, &(*to)[start], 4 + count));
}

// The building of the file's bytes, once the picture has been checked. It may run out of memory (std::bad_alloc), which PngWrite_Encode answers.
inline void PngWrite_Build(const uint8_t *bgrx, uint32_t width, uint32_t height, size_t rowBytes, uint64_t rawBytes, std::vector<uint8_t> *result)
{
	std::vector<uint8_t> out;
	std::vector<uint8_t> raw;

	raw.reserve((size_t)rawBytes);
	out.reserve((size_t)rawBytes + (size_t)(rawBytes / 65535 + 1) * 5 + 128);

	// the rows: a 0 (no filter), then red, green and blue of each pixel
	for (uint32_t y = 0; y < height; y++)
	{
		const uint8_t *row = bgrx + (size_t)y * rowBytes;

		raw.push_back(0);

		for (uint32_t x = 0; x < width; x++)
		{
			raw.push_back(row[x * 4 + 2]);
			raw.push_back(row[x * 4 + 1]);
			raw.push_back(row[x * 4 + 0]);
		}
	}

	static const uint8_t signature[8] = { 0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A };

	out.insert(out.end(), signature, signature + 8);

	uint8_t header[13];
	std::vector<uint8_t> headerBytes;

	PngWrite_PutBigEnd(&headerBytes, width);
	PngWrite_PutBigEnd(&headerBytes, height);
	headerBytes.push_back(8);   // bits to a colour
	headerBytes.push_back(2);   // colour type 2: red, green, blue
	headerBytes.push_back(0);   // compression 0: the one the standard has
	headerBytes.push_back(0);   // filter 0
	headerBytes.push_back(0);   // not interlaced

	for (size_t i = 0; i < 13; i++)
	{
		header[i] = headerBytes[i];
	}

	PngWrite_PutChunk(&out, "IHDR", header, 13);

	// the one IDAT chunk: the zlib header, the stored blocks, the sum
	std::vector<uint8_t> idat;
	size_t const blocks = raw.size() / 65535 + 1;

	idat.reserve(raw.size() + blocks * 5 + 6);
	idat.push_back(0x78);
	idat.push_back(0x01);

	size_t at = 0;

	while (true)
	{
		size_t const left = raw.size() - at;
		size_t const length = left > 65535 ? 65535 : left;
		bool const last = (length == left);

		idat.push_back(last ? 1 : 0);
		idat.push_back((uint8_t)(length & 0xFF));
		idat.push_back((uint8_t)(length >> 8));
		idat.push_back((uint8_t)(~length & 0xFF));
		idat.push_back((uint8_t)((~length >> 8) & 0xFF));

		if (length > 0)
		{
			idat.insert(idat.end(), raw.begin() + at, raw.begin() + at + length);
		}

		at += length;

		if (last)
		{
			break;
		}
	}

	PngWrite_PutBigEnd(&idat, PngWrite_Adler32(1, &raw[0], raw.size()));
	PngWrite_PutChunk(&out, "IDAT", &idat[0], idat.size());
	PngWrite_PutChunk(&out, "IEND", 0, 0);

	result->swap(out);
}

// Makes the file's bytes of a picture of width x height pixels, 4 bytes a pixel (blue, green, red, one not used), the top row first, rowBytes from one row to the
// next. On false nothing is put in *png, and *why (if given) says why in words.
inline bool PngWrite_Encode(const uint8_t *bgrx, uint32_t width, uint32_t height, size_t rowBytes, std::vector<uint8_t> *png, const char **why)
{
	const char *ignored = 0;
	const char *&say = why ? *why : ignored;

	if (!bgrx || !png)
	{
		say = "no picture or nowhere to put the file";
		return false;
	}

	if (width < 1 || height < 1 || width > kPngWriteMostSide || height > kPngWriteMostSide)
	{
		say = "a side of the picture is 0 or over 16384";
		return false;
	}

	if ((uint64_t)rowBytes < (uint64_t)width * 4)
	{
		say = "a row of the picture is narrower than the pixels in it";
		return false;
	}

	uint64_t const rawBytes = (uint64_t)height * ((uint64_t)width * 3 + 1);

	if (rawBytes > kPngWriteMostBytes)
	{
		say = "the picture is too big to make a file of";
		return false;
	}

	try
	{
		std::vector<uint8_t> made;

		PngWrite_Build(bgrx, width, height, rowBytes, rawBytes, &made);
		png->swap(made);
	}
	catch (...)
	{
		say = "there is not enough memory for the picture's file";
		return false;
	}

	return true;
}

#endif
