// The test of avpx/engine/files/png_write.h: a picture made into a PNG file's bytes with nothing but our own code. Written 2026-12-15 for the AvP port (the OpenGL build's screenshot).
//
// WHAT IT'S FOR. The Linux build has no D3DX to save a screenshot, so the file's bytes are made by png_write.h. A file that is a little wrong is not opened by
// anything, and a wrong sum looks like a good file to a program that does not check it. So this reads the bytes back the way a PNG reader does, with its own
// code (the chunks, their CRC-32, the zlib stored blocks, the Adler-32) and checks every part against the picture that was put in: the sums with their published
// test values, the blocks at their edges (65535 bytes), and what comes in from outside (a side of 0 or 16384 and one, a row narrower than the pixels, no picture).
// (A decoder of another make read the same bytes once, by hand, when this was written: the pixels came back as they went in.)
#include "png_write.h"

#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>

static int checksRun = 0;
static int checksFailed = 0;

static void Check(bool passed, const char *what)
{
	checksRun++;
	printf("  %s  %s\n", passed ? "ok    " : "FAILED", what);

	if (!passed)
	{
		checksFailed++;
	}
}

static uint32_t BigEnd(const uint8_t *at)
{
	return ((uint32_t)at[0] << 24) | ((uint32_t)at[1] << 16) | ((uint32_t)at[2] << 8) | at[3];
}

// What a reader finds in the bytes of a file, or why it is not a good one
struct Found
{
	bool good;
	std::string why;
	uint32_t width, height;
	uint8_t depth, colourType, compression, filter, interlace;
	int chunks;
	int idatChunks;
	bool endsWithIend;
	std::vector<uint8_t> rows;   // what the zlib stream holds (the rows with their filter bytes)
	size_t storedBlocks;
};

static Found Read(const std::vector<uint8_t> &png)
{
	Found f;
	f.good = false;
	f.width = f.height = 0;
	f.depth = f.colourType = f.compression = f.filter = f.interlace = 0;
	f.chunks = f.idatChunks = 0;
	f.endsWithIend = false;
	f.storedBlocks = 0;

	static const uint8_t signature[8] = { 0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A };

	if (png.size() < 8 || memcmp(&png[0], signature, 8) != 0)
	{
		f.why = "no signature";
		return f;
	}

	size_t at = 8;
	std::vector<uint8_t> zlib;

	while (at < png.size())
	{
		if (at + 12 > png.size())
		{
			f.why = "a chunk is cut short";
			return f;
		}

		uint32_t const length = BigEnd(&png[at]);

		if ((uint64_t)at + 12 + length > png.size())
		{
			f.why = "a chunk is longer than the file";
			return f;
		}

		char name[5] = { (char)png[at + 4], (char)png[at + 5], (char)png[at + 6], (char)png[at + 7], 0 };
		uint32_t const crc = BigEnd(&png[at + 8 + length]);

		if (PngWrite_Crc32(0, &png[at + 4], 4 + length) != crc)
		{
			f.why = std::string("the CRC of ") + name + " is wrong";
			return f;
		}

		if (f.chunks == 0 && strcmp(name, "IHDR") != 0)
		{
			f.why = "the first chunk is not IHDR";
			return f;
		}

		if (strcmp(name, "IHDR") == 0)
		{
			if (length != 13)
			{
				f.why = "IHDR is not 13 bytes";
				return f;
			}

			f.width = BigEnd(&png[at + 8]);
			f.height = BigEnd(&png[at + 12]);
			f.depth = png[at + 16];
			f.colourType = png[at + 17];
			f.compression = png[at + 18];
			f.filter = png[at + 19];
			f.interlace = png[at + 20];
		}
		else if (strcmp(name, "IDAT") == 0)
		{
			f.idatChunks++;
			zlib.insert(zlib.end(), png.begin() + at + 8, png.begin() + at + 8 + length);
		}

		f.chunks++;
		f.endsWithIend = strcmp(name, "IEND") == 0;
		at += 12 + length;
	}

	// the zlib stream: the header, stored blocks, the sum
	if (zlib.size() < 2 + 5 + 4 || zlib[0] != 0x78 || ((zlib[0] << 8) | zlib[1]) % 31 != 0)
	{
		f.why = "the zlib header is wrong";
		return f;
	}

	size_t z = 2;
	bool last = false;

	while (!last)
	{
		if (z + 5 > zlib.size())
		{
			f.why = "a stored block's head is cut short";
			return f;
		}

		last = (zlib[z] & 1) != 0;

		if ((zlib[z] & 0xFE) != 0)
		{
			f.why = "a block that is not stored";
			return f;
		}

		uint32_t const length = zlib[z + 1] | (zlib[z + 2] << 8);
		uint32_t const complement = zlib[z + 3] | (zlib[z + 4] << 8);

		if ((length ^ 0xFFFF) != complement)
		{
			f.why = "a block's length and its complement do not agree";
			return f;
		}

		if (z + 5 + length + (last ? 4 : 0) > zlib.size())
		{
			f.why = "a stored block is longer than the stream";
			return f;
		}

		f.rows.insert(f.rows.end(), zlib.begin() + z + 5, zlib.begin() + z + 5 + length);
		f.storedBlocks++;
		z += 5 + length;
	}

	if (z + 4 != zlib.size())
	{
		f.why = "the stream has something after the last block, or the sum is cut short";
		return f;
	}

	if (BigEnd(&zlib[z]) != PngWrite_Adler32(1, f.rows.empty() ? 0 : &f.rows[0], f.rows.size()))
	{
		f.why = "the Adler-32 sum is wrong";
		return f;
	}

	f.good = true;
	return f;
}

// A picture in the game's order: blue, green, red, one not used. Every pixel is different, so a place mixed up shows.
static std::vector<uint8_t> Picture(uint32_t width, uint32_t height, size_t rowBytes, uint8_t unused)
{
	std::vector<uint8_t> bytes((size_t)rowBytes * height, 0xEE);

	for (uint32_t y = 0; y < height; y++)
	{
		for (uint32_t x = 0; x < width; x++)
		{
			uint8_t *pixel = &bytes[(size_t)y * rowBytes + x * 4];

			pixel[0] = (uint8_t)(x * 7 + y * 3);          // blue
			pixel[1] = (uint8_t)(x * 5 + y * 11 + 1);     // green
			pixel[2] = (uint8_t)(x * 13 + y * 2 + 2);     // red
			pixel[3] = unused;
		}
	}

	return bytes;
}

// What the rows of that picture should be in the file: a 0, then red, green and blue of each pixel
static std::vector<uint8_t> ExpectedRows(uint32_t width, uint32_t height)
{
	std::vector<uint8_t> rows;

	for (uint32_t y = 0; y < height; y++)
	{
		rows.push_back(0);

		for (uint32_t x = 0; x < width; x++)
		{
			rows.push_back((uint8_t)(x * 13 + y * 2 + 2));
			rows.push_back((uint8_t)(x * 5 + y * 11 + 1));
			rows.push_back((uint8_t)(x * 7 + y * 3));
		}
	}

	return rows;
}

static void TestSums()
{
	printf("the sums, with their published test values\n");

	const uint8_t nine[] = { '1', '2', '3', '4', '5', '6', '7', '8', '9' };
	const uint8_t wikipedia[] = { 'W', 'i', 'k', 'i', 'p', 'e', 'd', 'i', 'a' };

	Check(PngWrite_Crc32(0, nine, 9) == 0xCBF43926u, "the CRC-32 of \"123456789\" is CBF43926 (the check value of the PNG standard)");
	Check(PngWrite_Crc32(0, nine, 0) == 0, "the CRC-32 of nothing is 0");
	Check(PngWrite_Crc32(PngWrite_Crc32(0, nine, 4), nine + 4, 5) == 0xCBF43926u, "a CRC made in two runs is the same as in one");
	Check(PngWrite_Adler32(1, wikipedia, 9) == 0x11E60398u, "the Adler-32 of \"Wikipedia\" is 11E60398 (the example of RFC 1950's Wikipedia page)");
	Check(PngWrite_Adler32(1, wikipedia, 0) == 1, "the Adler-32 of nothing is 1");
	Check(PngWrite_Adler32(PngWrite_Adler32(1, wikipedia, 3), wikipedia + 3, 6) == 0x11E60398u, "a sum made in two runs is the same as in one");

	// the IEND chunk's CRC is a known number: AE 42 60 82
	std::vector<uint8_t> iend;

	PngWrite_PutChunk(&iend, "IEND", 0, 0);
	Check(iend.size() == 12 && iend[8] == 0xAE && iend[9] == 0x42 && iend[10] == 0x60 && iend[11] == 0x82, "an IEND chunk ends in AE 42 60 82, as every PNG's does");
}

static void TestSmall()
{
	printf("a small picture\n");

	std::vector<uint8_t> const picture = Picture(3, 2, 12, 0x11);
	std::vector<uint8_t> png;
	const char *why = 0;

	Check(PngWrite_Encode(&picture[0], 3, 2, 12, &png, &why), "a 3 x 2 picture is made");

	Found const f = Read(png);

	Check(f.good, "and the file reads as a good one (signature, every chunk's CRC, the zlib stream, the Adler-32)");
	Check(f.width == 3 && f.height == 2, "it says 3 x 2");
	Check(f.depth == 8 && f.colourType == 2 && f.compression == 0 && f.filter == 0 && f.interlace == 0, "8 bits, colour type 2 (red, green, blue), the standard compression and filter, not interlaced");
	Check(f.chunks == 3 && f.idatChunks == 1 && f.endsWithIend, "three chunks: IHDR, one IDAT, IEND");
	Check(f.rows == ExpectedRows(3, 2), "the rows are a 0 and red, green, blue of each pixel: blue and red are not swapped, the top row is first");
	Check(f.rows.size() == 2 * (3 * 3 + 1), "and are 20 bytes");

	// the byte not used does not get into the file
	std::vector<uint8_t> const other = Picture(3, 2, 12, 0xFE);
	std::vector<uint8_t> pngOther;

	Check(PngWrite_Encode(&other[0], 3, 2, 12, &pngOther, &why) && pngOther == png, "the byte of each pixel that is not used makes no difference to the file");

	// a row that is longer than its pixels (the bytes after them are not read)
	std::vector<uint8_t> const wide = Picture(3, 2, 40, 0x11);
	std::vector<uint8_t> pngWide;

	Check(PngWrite_Encode(&wide[0], 3, 2, 40, &pngWide, &why) && pngWide == png, "rows 40 bytes apart, with something between them, give the same file");

	// the smallest picture
	std::vector<uint8_t> const one = Picture(1, 1, 4, 0);
	std::vector<uint8_t> pngOne;

	Check(PngWrite_Encode(&one[0], 1, 1, 4, &pngOne, &why) && Read(pngOne).good && Read(pngOne).rows == ExpectedRows(1, 1), "a picture of one pixel is made, and reads back");
}

static void TestBlocks()
{
	printf("the stored blocks, at their edges\n");

	// the rows' size is height x (3 x width + 1)
	struct { uint32_t width, height; } const sizes[] =
	{
		{ 5460, 4 },     // 4 x 16381 = 65524 bytes: one block
		{ 28, 771 },     // 771 x 85 = 65535 bytes, exactly one full block: and no empty block after it
		{ 5461, 4 },     // 4 x 16384 = 65536 bytes: a block of 65535 and one of 1
		{ 16, 1365 },    // 1365 x 49 = 66885: two blocks
		{ 100, 300 },    // 300 x 301 = 90300: two blocks
		{ 3, 13108 },    // 13108 x 10 = 131080: 65535 + 65535 + 10, three blocks
		{ 64, 1 }
	};

	for (size_t i = 0; i < sizeof(sizes) / sizeof(sizes[0]); i++)
	{
		uint32_t const width = sizes[i].width;
		uint32_t const height = sizes[i].height;
		std::vector<uint8_t> const picture = Picture(width, height, (size_t)width * 4, 0);
		std::vector<uint8_t> png;
		const char *why = 0;
		char what[160];
		bool const made = PngWrite_Encode(&picture[0], width, height, (size_t)width * 4, &png, &why);
		Found const f = Read(png);
		size_t const rowsSize = (size_t)height * (width * 3 + 1);
		size_t const expectedBlocks = (rowsSize + 65534) / 65535;

		snprintf(what, sizeof(what), "%u x %u (%zu bytes of rows) is made, reads as a good file with %zu stored block(s), and its rows come back as they went in", width, height, rowsSize, expectedBlocks);
		Check(made && f.good && f.storedBlocks == expectedBlocks && f.rows == ExpectedRows(width, height), what);
	}

}

static void TestRefusals()
{
	printf("what comes in from outside\n");

	std::vector<uint8_t> const picture = Picture(4, 4, 16, 0);
	std::vector<uint8_t> png;
	const char *why = 0;

	png.push_back(0x55);   // something in the answer already: a refusal must leave it as it was

	Check(!PngWrite_Encode(NULL, 4, 4, 16, &png, &why) && why != 0, "no picture is refused, with a reason");
	Check(!PngWrite_Encode(&picture[0], 4, 4, 16, NULL, &why), "nowhere to put the file is refused");
	Check(!PngWrite_Encode(&picture[0], 0, 4, 16, &png, &why), "a width of 0 is refused");
	Check(!PngWrite_Encode(&picture[0], 4, 0, 16, &png, &why), "a height of 0 is refused");
	Check(!PngWrite_Encode(&picture[0], 16385, 4, 70000, &png, &why), "a width of 16385 is refused");
	Check(!PngWrite_Encode(&picture[0], 4, 16385, 16, &png, &why), "a height of 16385 is refused");
	Check(!PngWrite_Encode(&picture[0], 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, &png, &why), "the largest numbers there are are refused, not wrapped round");
	Check(!PngWrite_Encode(&picture[0], 4, 4, 15, &png, &why), "a row narrower than its pixels is refused");
	Check(!PngWrite_Encode(&picture[0], 16384, 16384, (size_t)16384 * 4, &png, &why), "a picture whose rows would be over the most bytes (268 million) is refused before anything is made");
	Check(png.size() == 1 && png[0] == 0x55, "and each refusal left the answer as it was");

	// 16384 across is allowed in itself (the most): a picture of one row
	std::vector<uint8_t> const row = Picture(16384, 1, (size_t)16384 * 4, 0);

	Check(PngWrite_Encode(&row[0], 16384, 1, (size_t)16384 * 4, &png, &why) && Read(png).good && Read(png).width == 16384, "a row of 16384 pixels, the most across, is made");
}

int main()
{
	TestSums();
	TestSmall();
	TestBlocks();
	TestRefusals();

	if (checksRun == 0)
	{
		printf("FAILED: nothing was tested\n");
		return 1;
	}

	printf("%d checks, %d failed\n", checksRun, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
