// The test for tools/rimpng/png_read.h, the PNG reader that tools/rimpng uses on pictures from image generators and the internet. Written
// 2026-12-08 for the AvP port.
//
// WHAT IT TESTS
//
// Good files of every kind it reads, built byte by byte here, with their pixels checked: each colour kind and depth, every row filter, the
// three kinds of packed block (stored, fixed codes and the file's own codes), copies from earlier bytes, pixels split over several parts, a
// part it has no use for, and the largest sides. Then a file for every reason there is to refuse one, each checked for its exact words,
// because a check further on could otherwise hide one that's missing: the parts of the file, its heading, the packing round the pixels,
// every way the packed bytes can lie, and the rows. Then the limit on how many packed bytes a file may hold for its size, on both sides of
// it. Then a great many damaged copies of good files: each one must be read whole and right, or refused with words of the reader's own.
//
// HOW IT RUNS
//
// tests/build.ps1 compiles this on its own. It uses no files. The program gives back a non-zero result if anything failed.

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <set>
#include <string>
#include <utility>
#include <vector>

#include "png_read.h"

static int checksFailed = 0;

static void Check(bool passed, std::string const &what)
{
	printf("  %s  %s\n", passed ? "ok    " : "FAILED", what.c_str());

	if (!passed)
	{
		checksFailed++;
	}
}

typedef std::vector<uint8_t> Bytes;

// ---- Writing bits as the packed format reads them: numbers from their lowest bit, codes from their highest

struct BitWriter
{
	Bytes bytes;
	uint32_t held = 0;
	int count = 0;

	void Bit(uint32_t bit)
	{
		held |= (bit & 1u) << count;

		if (++count == 8)
		{
			bytes.push_back((uint8_t)held);
			held = 0;
			count = 0;
		}
	}

	void Number(uint32_t value, int bits)
	{
		for (int i = 0; i < bits; i++)
		{
			Bit(value >> i);
		}
	}

	void Code(uint32_t code, int bits)
	{
		for (int i = bits - 1; i >= 0; i--)
		{
			Bit(code >> i);
		}
	}

	void ToByte()
	{
		while (count)
		{
			Bit(0);
		}
	}

	Bytes Done()
	{
		ToByte();
		return bytes;
	}
};

// The codes a set of lengths stands for, made the way the format says (RFC 1951, 3.2.2)
static std::vector<uint32_t> CodesFor(std::vector<int> const &lengths)
{
	int countOf[16] = { 0 };
	uint32_t next[16] = { 0 };

	for (int length : lengths)
	{
		countOf[length]++;
	}

	countOf[0] = 0;
	uint32_t code = 0;

	for (int bits = 1; bits <= 15; bits++)
	{
		code = (code + (uint32_t)countOf[bits - 1]) << 1;
		next[bits] = code;
	}

	std::vector<uint32_t> codes(lengths.size(), 0);

	for (size_t i = 0; i < lengths.size(); i++)
	{
		if (lengths[i])
		{
			codes[i] = next[lengths[i]]++;
		}
	}

	return codes;
}

static int const kLengthBase[29] = { 3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258 };
static int const kLengthExtra[29] = { 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0 };
static int const kDistanceBase[30] = { 1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577 };
static int const kDistanceExtra[30] = { 0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13 };

// ---- The format's fixed codes

static void FixedSymbol(BitWriter &bits, int symbol)
{
	if (symbol < 144)
	{
		bits.Code(0x30 + symbol, 8);
	}
	else if (symbol < 256)
	{
		bits.Code(0x190 + (symbol - 144), 9);
	}
	else if (symbol < 280)
	{
		bits.Code(symbol - 256, 7);
	}
	else
	{
		bits.Code(0xC0 + (symbol - 280), 8);
	}
}

// A copy of `length` bytes from `distance` back, with the fixed codes
static void FixedCopy(BitWriter &bits, int length, int distance)
{
	int lengthCode = 28;

	while (kLengthBase[lengthCode] > length)
	{
		lengthCode--;
	}

	int distanceCode = 29;

	while (kDistanceBase[distanceCode] > distance)
	{
		distanceCode--;
	}

	FixedSymbol(bits, 257 + lengthCode);
	bits.Number((uint32_t)(length - kLengthBase[lengthCode]), kLengthExtra[lengthCode]);
	bits.Code((uint32_t)distanceCode, 5);
	bits.Number((uint32_t)(distance - kDistanceBase[distanceCode]), kDistanceExtra[distanceCode]);
}

// ---- Whole packed parts

static uint32_t Adler(Bytes const &bytes)
{
	uint32_t a = 1, b = 0;

	for (uint8_t byte : bytes)
	{
		a = (a + byte) % 65521;
		b = (b + a) % 65521;
	}

	return (b << 16) | a;
}

static void AddBig32(Bytes &to, uint32_t value)
{
	to.push_back((uint8_t)(value >> 24));
	to.push_back((uint8_t)(value >> 16));
	to.push_back((uint8_t)(value >> 8));
	to.push_back((uint8_t)value);
}

// The wrapper round the packed bytes: its two bytes at the start (packing 8, a window of 32 KB, no dictionary) and the check number of what
// they unpack to at the end
static Bytes Wrapped(Bytes const &deflate, Bytes const &unpacked)
{
	Bytes packed = { 0x78, 0x01 };
	packed.insert(packed.end(), deflate.begin(), deflate.end());
	AddBig32(packed, Adler(unpacked));
	return packed;
}

// One stored block, the last
static Bytes Stored(Bytes const &data)
{
	BitWriter bits;
	bits.Number(1, 1);
	bits.Number(0, 2);
	Bytes out = bits.Done();
	uint32_t const length = (uint32_t)data.size();
	out.push_back((uint8_t)length);
	out.push_back((uint8_t)(length >> 8));
	out.push_back((uint8_t)~length);
	out.push_back((uint8_t)(~length >> 8));
	out.insert(out.end(), data.begin(), data.end());
	return out;
}

// One block with the fixed codes, the last: every byte as itself, except that a byte the same as the one before it is a copy of it
static Bytes Fixed(Bytes const &data)
{
	BitWriter bits;
	bits.Number(1, 1);
	bits.Number(1, 2);

	for (size_t i = 0; i < data.size(); i++)
	{
		size_t run = 0;

		while (i > 0 && i + run < data.size() && data[i + run] == data[i - 1] && run < 258)
		{
			run++;
		}

		if (run >= 3)
		{
			FixedCopy(bits, (int)run, 1);
			i += run - 1;
		}
		else
		{
			FixedSymbol(bits, data[i]);
		}
	}

	FixedSymbol(bits, 256);
	return bits.Done();
}

// A block with its own codes. The heading's three counts, the lengths of the codes that say lengths (in the format's order of them), and
// the sequence of those codes, each with its extra number for 16, 17 and 18
struct OwnCodes
{
	int lengthsWanted;            // 257 to 286 (the heading holds it less 257, in 5 bits, so up to 288 can be written)
	int distancesWanted;          // 1 to 30 (held less 1, in 5 bits, so up to 32)
	int codeLengthsGiven;         // 4 to 19
	int codeLengthLengths[19];    // by symbol, 0 to 18
	std::vector<std::pair<int, int>> sequence;
};

static int const kCodeLengthOrder[19] = { 16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15 };

static void PutOwnCodesHeading(BitWriter &bits, OwnCodes const &own)
{
	bits.Number(1, 1);
	bits.Number(2, 2);
	bits.Number((uint32_t)(own.lengthsWanted - 257), 5);
	bits.Number((uint32_t)(own.distancesWanted - 1), 5);
	bits.Number((uint32_t)(own.codeLengthsGiven - 4), 4);

	for (int i = 0; i < own.codeLengthsGiven; i++)
	{
		bits.Number((uint32_t)own.codeLengthLengths[kCodeLengthOrder[i]], 3);
	}

	std::vector<int> const lengths(own.codeLengthLengths, own.codeLengthLengths + 19);
	std::vector<uint32_t> const codes = CodesFor(lengths);

	for (std::pair<int, int> const &each : own.sequence)
	{
		bits.Code(codes[each.first], own.codeLengthLengths[each.first]);

		if (each.first == 16)
		{
			bits.Number((uint32_t)each.second, 2);
		}
		else if (each.first == 17)
		{
			bits.Number((uint32_t)each.second, 3);
		}
		else if (each.first == 18)
		{
			bits.Number((uint32_t)each.second, 7);
		}
	}
}

// The sequence that says these lengths one by one
static std::vector<std::pair<int, int>> OneByOne(std::vector<int> const &lengths)
{
	std::vector<std::pair<int, int>> sequence;

	for (int length : lengths)
	{
		sequence.push_back({ length, 0 });
	}

	return sequence;
}

// THE GOOD SET OF ITS OWN CODES: every byte 9 bits, the end 2, a copy of 3 or of 4 bytes 3 each (half + a quarter + two eighths: a complete
// set); two distances, 1 and 2, of 1 bit each. The lengths are said with the codes for 1, 2, 3 and 9, 2 bits each.
static std::vector<int> GoodLengths()
{
	std::vector<int> lengths(259, 9);
	lengths[256] = 2;
	lengths[257] = 3;
	lengths[258] = 3;
	return lengths;
}

static OwnCodes GoodOwnCodes()
{
	OwnCodes own = {};
	own.lengthsWanted = 259;
	own.distancesWanted = 2;
	own.codeLengthsGiven = 18;          // up to symbol 1, the 18th in the format's order
	own.codeLengthLengths[1] = 2;
	own.codeLengthLengths[2] = 2;
	own.codeLengthLengths[3] = 2;
	own.codeLengthLengths[9] = 2;

	std::vector<int> lengths = GoodLengths();
	lengths.push_back(1);
	lengths.push_back(1);
	own.sequence = OneByOne(lengths);
	return own;
}

// The data with the good set of its own codes: a byte the same as the one before it, three or four times, is a copy of it
static Bytes WithOwnCodes(Bytes const &data)
{
	OwnCodes const own = GoodOwnCodes();
	BitWriter bits;
	PutOwnCodesHeading(bits, own);

	std::vector<int> const lengths = GoodLengths();
	std::vector<uint32_t> const codes = CodesFor(lengths);

	for (size_t i = 0; i < data.size(); i++)
	{
		size_t run = 0;

		while (i > 0 && i + run < data.size() && data[i + run] == data[i - 1] && run < 4)
		{
			run++;
		}

		if (run >= 3)
		{
			int const symbol = (run == 3) ? 257 : 258;
			bits.Code(codes[symbol], lengths[symbol]);
			bits.Code(0, 1);     // distance code 0: 1 back
			i += run - 1;
		}
		else
		{
			bits.Code(codes[data[i]], 9);
		}
	}

	bits.Code(codes[256], 2);
	return bits.Done();
}

// ---- Whole files

static Bytes Part(char const *type, Bytes const &body)
{
	Bytes part;
	AddBig32(part, (uint32_t)body.size());
	Bytes typeAndBody(type, type + 4);
	typeAndBody.insert(typeAndBody.end(), body.begin(), body.end());
	part.insert(part.end(), typeAndBody.begin(), typeAndBody.end());
	AddBig32(part, PngRead_Crc(&typeAndBody[0], typeAndBody.size()));
	return part;
}

static Bytes Heading(uint32_t width, uint32_t height, uint8_t depth, uint8_t colourType, uint8_t packing = 0, uint8_t filtering = 0, uint8_t interlace = 0)
{
	Bytes body;
	AddBig32(body, width);
	AddBig32(body, height);
	body.push_back(depth);
	body.push_back(colourType);
	body.push_back(packing);
	body.push_back(filtering);
	body.push_back(interlace);
	return body;
}

static Bytes const kSignature = { 0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A };

// A file of these parts in this order, with the signature first and the end last
static Bytes File(std::vector<Bytes> const &parts, bool withEnd = true)
{
	Bytes file = kSignature;

	for (Bytes const &part : parts)
	{
		file.insert(file.end(), part.begin(), part.end());
	}

	if (withEnd)
	{
		Bytes const end = Part("IEND", Bytes());
		file.insert(file.end(), end.begin(), end.end());
	}

	return file;
}

// THE GOOD PICTURE: 4 x 3, red, green and blue, 8 bits each; rows unfiltered, with a run in the middle row for the copies
static uint32_t const kWidth = 4, kHeight = 3;

static Bytes GoodRgb()
{
	Bytes rgb;

	for (uint32_t y = 0; y < kHeight; y++)
	{
		for (uint32_t x = 0; x < kWidth; x++)
		{
			bool const run = (y == 1);
			rgb.push_back(run ? 200 : (uint8_t)(10 + 40 * x + y));
			rgb.push_back(run ? 200 : (uint8_t)(250 - 30 * x - 7 * y));
			rgb.push_back(run ? 200 : (uint8_t)(3 * x * y + 1));
		}
	}

	return rgb;
}

// The rows as a PNG holds them: each with its filter's number first (0 here)
static Bytes Rows(Bytes const &pixels, uint32_t width, uint32_t height, uint32_t bytesPerPixel)
{
	Bytes rows;
	size_t const rowBytes = (size_t)width * bytesPerPixel;

	for (uint32_t y = 0; y < height; y++)
	{
		rows.push_back(0);
		rows.insert(rows.end(), pixels.begin() + (ptrdiff_t)(y * rowBytes), pixels.begin() + (ptrdiff_t)((y + 1) * rowBytes));
	}

	return rows;
}

static Bytes GoodFile(Bytes (*pack)(Bytes const &))
{
	Bytes const rows = Rows(GoodRgb(), kWidth, kHeight, 3);
	return File({ Part("IHDR", Heading(kWidth, kHeight, 8, 2)), Part("IDAT", Wrapped(pack(rows), rows)) });
}

// THE PICTURE OF BANDS: 16 x 16, for packing with codes of its own. The heading of a block with codes of its own takes about 80 bytes here,
// more than the good picture's 39 bytes can need packed (PngRead_MostPacked), so a real packer would never write one for it, and the reader
// refuses it. This picture can need over 900. Its bands are grey, 4 pixels wide, so each is a run of 12 bytes the same, mostly copies.
static uint32_t const kBandsSide = 16;

static Bytes BandsRgb()
{
	Bytes rgb;

	for (uint32_t y = 0; y < kBandsSide; y++)
	{
		for (uint32_t x = 0; x < kBandsSide; x++)
		{
			uint8_t const grey = (uint8_t)(30 + 90 * ((x / 4 + y / 4) % 3));
			rgb.insert(rgb.end(), 3, grey);
		}
	}

	return rgb;
}

static Bytes BandsFile(Bytes (*pack)(Bytes const &))
{
	Bytes const rows = Rows(BandsRgb(), kBandsSide, kBandsSide, 3);
	return File({ Part("IHDR", Heading(kBandsSide, kBandsSide, 8, 2)), Part("IDAT", Wrapped(pack(rows), rows)) });
}

// What the reader made of a file: its words, or "" with the picture
static std::string Read(Bytes const &file, PngPicture *picture = 0)
{
	PngPicture ignored;
	char const *problem = Png_Read(file.empty() ? (uint8_t const *)"" : &file[0], file.size(), picture ? picture : &ignored);
	return problem ? problem : "";
}

static bool ReadsAs(Bytes const &file, uint32_t width, uint32_t height, Bytes const &rgb)
{
	PngPicture picture;
	return Read(file, &picture).empty() && picture.width == width && picture.height == height && picture.rgb == rgb;
}

// ---- The tests

static void CheckGoodFiles()
{
	printf("Good files, and what they hold:\n");

	Bytes const rgb = GoodRgb();
	Check(ReadsAs(GoodFile(Stored), kWidth, kHeight, rgb), "red, green and blue at 8 bits, in a stored block");
	Check(ReadsAs(GoodFile(Fixed), kWidth, kHeight, rgb), "the same packed with the fixed codes, with copies of the byte before");
	Check(ReadsAs(BandsFile(WithOwnCodes), kBandsSide, kBandsSide, BandsRgb()), "16 x 16 in bands, packed with codes of its own, with copies of the byte before");
	Check(Read(GoodFile(WithOwnCodes)) == "its packed parts are longer than an image of its size can need",
		"the small picture with codes of its own is refused: their heading alone is more than its 39 bytes can need packed");

	// 16 bits a colour: the first byte of each is the one kept
	{
		Bytes pixels;

		for (uint8_t byte : rgb)
		{
			pixels.push_back(byte);
			pixels.push_back((uint8_t)(255 - byte));
		}

		Bytes const rows = Rows(pixels, kWidth, kHeight, 6);
		Check(ReadsAs(File({ Part("IHDR", Heading(kWidth, kHeight, 16, 2)), Part("IDAT", Wrapped(Fixed(rows), rows)) }), kWidth, kHeight, rgb),
			"red, green and blue at 16 bits: the first byte of each is kept");
	}

	// with alpha, at 8 and at 16 bits: alpha is left out
	for (int depth : { 8, 16 })
	{
		Bytes pixels;
		uint32_t const step = depth / 8;

		for (size_t i = 0; i < rgb.size(); i += 3)
		{
			for (int channel = 0; channel < 4; channel++)
			{
				pixels.push_back(channel < 3 ? rgb[i + channel] : 77);

				if (step == 2)
				{
					pixels.push_back(9);
				}
			}
		}

		Bytes const rows = Rows(pixels, kWidth, kHeight, 4 * step);
		Check(ReadsAs(File({ Part("IHDR", Heading(kWidth, kHeight, depth, 6)), Part("IDAT", Wrapped(Stored(rows), rows)) }), kWidth, kHeight, rgb),
			"with alpha at " + std::to_string(depth) + " bits: red, green and blue are kept");
	}

	// a colour list
	{
		Bytes const palette = { 1, 2, 3, 250, 251, 252, 7, 8, 9 };
		Bytes const indices = { 0, 1, 2, 1, 2, 0, 0, 0, 2, 1, 1, 0 };
		Bytes expected;

		for (uint8_t index : indices)
		{
			expected.insert(expected.end(), palette.begin() + index * 3, palette.begin() + index * 3 + 3);
		}

		Bytes const rows = Rows(indices, kWidth, kHeight, 1);
		Check(ReadsAs(File({ Part("IHDR", Heading(kWidth, kHeight, 8, 3)), Part("PLTE", palette), Part("IDAT", Wrapped(Stored(rows), rows)) }), kWidth, kHeight, expected),
			"a colour list of 3, each pixel its colour from the list");
	}

	// every filter: each row worked out from the pixels with that sum taken off, as an encoder does
	for (uint8_t filter = 0; filter <= 4; filter++)
	{
		Bytes rows;
		size_t const rowBytes = kWidth * 3;

		for (uint32_t y = 0; y < kHeight; y++)
		{
			rows.push_back(filter);

			for (size_t i = 0; i < rowBytes; i++)
			{
				int const here = rgb[y * rowBytes + i];
				int const left = (i >= 3) ? rgb[y * rowBytes + i - 3] : 0;
				int const up = (y > 0) ? rgb[(y - 1) * rowBytes + i] : 0;
				int const upLeft = (y > 0 && i >= 3) ? rgb[(y - 1) * rowBytes + i - 3] : 0;
				int const taken = (filter == 1) ? left : (filter == 2) ? up : (filter == 3) ? (left + up) / 2 : (filter == 4) ? PngRead_Paeth(left, up, upLeft) : 0;
				rows.push_back((uint8_t)(here - taken));
			}
		}

		Check(ReadsAs(File({ Part("IHDR", Heading(kWidth, kHeight, 8, 2)), Part("IDAT", Wrapped(Stored(rows), rows)) }), kWidth, kHeight, rgb),
			"every row filtered with filter " + std::to_string(filter) + ", and put back");
	}

	// the packed bytes split over three parts, with a part it has no use for between them, and bytes after the end
	{
		Bytes const rows = Rows(rgb, kWidth, kHeight, 3);
		Bytes const packed = Wrapped(Fixed(rows), rows);
		Bytes const first(packed.begin(), packed.begin() + 5), second(packed.begin() + 5, packed.begin() + 11), third(packed.begin() + 11, packed.end());
		Bytes file = File({ Part("IHDR", Heading(kWidth, kHeight, 8, 2)), Part("IDAT", first), Part("tEXt", Bytes({ 'a', 0, 'b' })), Part("IDAT", second), Part("IDAT", third) });
		file.insert(file.end(), { 1, 2, 3 });
		Check(ReadsAs(file, kWidth, kHeight, rgb), "packed bytes in three parts, a text part between them, and bytes after the end");
	}

	// the largest sides: 8192 x 1 and 1 x 8192
	for (int across = 0; across < 2; across++)
	{
		uint32_t const width = across ? 8192 : 1;
		uint32_t const height = across ? 1 : 8192;
		Bytes pixels((size_t)width * height * 3, 0);

		for (size_t i = 0; i < pixels.size(); i++)
		{
			pixels[i] = (uint8_t)(i * 7);
		}

		Bytes const rows = Rows(pixels, width, height, 3);
		Check(ReadsAs(File({ Part("IHDR", Heading(width, height, 8, 2)), Part("IDAT", Wrapped(Fixed(rows), rows)) }), width, height, pixels),
			std::to_string(width) + " x " + std::to_string(height) + ", a side as long as can be");
	}
}

// One file, refused for these words
static void CheckRefused(Bytes const &file, std::string const &words, std::string const &what)
{
	std::string const said = Read(file);
	Check(said == words, what + ": refused because \"" + words + "\"" + (said == words ? "" : " (said: \"" + said + "\")"));
}

// The good picture's file with this packed part in place of its own
static Bytes WithPacked(Bytes const &packed)
{
	return File({ Part("IHDR", Heading(kWidth, kHeight, 8, 2)), Part("IDAT", packed) });
}

static Bytes GoodRows()
{
	return Rows(GoodRgb(), kWidth, kHeight, 3);
}

static void CheckTheFile()
{
	printf("The file and its parts:\n");

	Bytes const good = GoodFile(Stored);
	Bytes const heading = Part("IHDR", Heading(kWidth, kHeight, 8, 2));
	Bytes const pixels = Part("IDAT", Wrapped(Stored(GoodRows()), GoodRows()));

	CheckRefused(Bytes(), "it doesn't start the way a PNG does", "no bytes at all");
	CheckRefused(Bytes(kSignature.begin(), kSignature.begin() + 7), "it doesn't start the way a PNG does", "7 bytes of the signature");

	Bytes changed = good;
	changed[1] = 'p';
	CheckRefused(changed, "it doesn't start the way a PNG does", "a signature with a letter changed");

	CheckRefused(File({ heading, pixels }, false), "the file ends in the middle of a part", "no end part");
	CheckRefused(Bytes(good.begin(), good.end() - 1), "the file ends in the middle of a part", "the end part a byte short");
	CheckRefused(kSignature, "the file ends in the middle of a part", "the signature alone");

	changed = good;
	changed[8] = 0x7F;    // the heading's length: far past the file
	CheckRefused(changed, "a part says it's longer than the file", "the heading says 2 GB");

	changed = good;
	changed[8 + 3] = 14;
	CheckRefused(changed, "a part is damaged: its check number doesn't match", "the heading says 14 bytes, so its check number is read from the next part");

	changed = good;
	changed[8 + 8 + 13] ^= 1;    // the heading's check number
	CheckRefused(changed, "a part is damaged: its check number doesn't match", "the heading's check number a bit wrong");

	changed = good;
	changed[8 + 8 + 2] ^= 1;     // the heading's width, under its check number
	CheckRefused(changed, "a part is damaged: its check number doesn't match", "a bit of the width changed");

	CheckRefused(File({ Part("tEXt", Bytes({ 'a', 0, 'b' })), heading, pixels }), "it doesn't start with its heading", "a text part before the heading");
	CheckRefused(File({ pixels }), "it doesn't start with its heading", "the pixels with no heading");
	CheckRefused(File({ heading, heading, pixels }), "it has two headings", "two headings");
	CheckRefused(File({ heading, pixels, heading }), "it has two headings", "a second heading after the pixels");

	Bytes shortHeading = Heading(kWidth, kHeight, 8, 2);
	shortHeading.pop_back();
	CheckRefused(File({ Part("IHDR", shortHeading), pixels }), "its heading is the wrong size", "a heading of 12 bytes");
	shortHeading = Heading(kWidth, kHeight, 8, 2);
	shortHeading.push_back(0);
	CheckRefused(File({ Part("IHDR", shortHeading), pixels }), "its heading is the wrong size", "a heading of 14 bytes");
}

static void CheckTheHeading()
{
	printf("The heading:\n");

	Bytes const pixels = Part("IDAT", Wrapped(Stored(GoodRows()), GoodRows()));
	char const *const kSize = "the image is too big, or says it has no size";

	CheckRefused(File({ Part("IHDR", Heading(0, kHeight, 8, 2)), pixels }), kSize, "a width of 0");
	CheckRefused(File({ Part("IHDR", Heading(kWidth, 0, 8, 2)), pixels }), kSize, "a height of 0");
	CheckRefused(File({ Part("IHDR", Heading(8193, 1, 8, 2)), pixels }), kSize, "a width of 8193");
	CheckRefused(File({ Part("IHDR", Heading(1, 8193, 8, 2)), pixels }), kSize, "a height of 8193");
	CheckRefused(File({ Part("IHDR", Heading(0xFFFFFFFFu, 0xFFFFFFFFu, 8, 2)), pixels }), kSize, "the largest sides a heading can say");
	CheckRefused(File({ Part("IHDR", Heading(4096, 4097, 8, 2)), pixels }), kSize, "4096 x 4097, past 16 million pixels");

	char const *const kGrey = "it's grey, which is a height or depth picture, not a normal map";
	CheckRefused(File({ Part("IHDR", Heading(kWidth, kHeight, 8, 0)), pixels }), kGrey, "grey");
	CheckRefused(File({ Part("IHDR", Heading(kWidth, kHeight, 8, 4)), pixels }), kGrey, "grey with alpha");

	char const *const kKind = "it's a kind of PNG this doesn't read: use 8 or 16 bits a colour, red, green and blue";
	CheckRefused(File({ Part("IHDR", Heading(kWidth, kHeight, 8, 1)), pixels }), kKind, "colour kind 1, which doesn't exist");
	CheckRefused(File({ Part("IHDR", Heading(kWidth, kHeight, 8, 5)), pixels }), kKind, "colour kind 5, which doesn't exist");
	CheckRefused(File({ Part("IHDR", Heading(kWidth, kHeight, 8, 7)), pixels }), kKind, "colour kind 7, which doesn't exist");
	CheckRefused(File({ Part("IHDR", Heading(kWidth, kHeight, 4, 2)), pixels }), kKind, "red, green and blue at 4 bits");
	CheckRefused(File({ Part("IHDR", Heading(kWidth, kHeight, 0, 6)), pixels }), kKind, "with alpha at 0 bits");
	CheckRefused(File({ Part("IHDR", Heading(kWidth, kHeight, 16, 3)), pixels }), kKind, "a colour list at 16 bits");
	CheckRefused(File({ Part("IHDR", Heading(kWidth, kHeight, 4, 3)), pixels }), kKind, "a colour list at 4 bits");

	char const *const kMethod = "it's packed or filtered in a way that doesn't exist";
	CheckRefused(File({ Part("IHDR", Heading(kWidth, kHeight, 8, 2, 1)), pixels }), kMethod, "packing kind 1");
	CheckRefused(File({ Part("IHDR", Heading(kWidth, kHeight, 8, 2, 0, 1)), pixels }), kMethod, "filtering kind 1");
	CheckRefused(File({ Part("IHDR", Heading(kWidth, kHeight, 8, 2, 0, 0, 1)), pixels }), "it's interlaced, which this doesn't read", "interlaced");
	CheckRefused(File({ Part("IHDR", Heading(kWidth, kHeight, 8, 2, 0, 0, 2)), pixels }), "it's interlaced, which this doesn't read", "interlace kind 2");
}

static void CheckColourLists()
{
	printf("Colour lists:\n");

	Bytes const heading = Part("IHDR", Heading(kWidth, kHeight, 8, 3));
	Bytes const indices = { 0, 1, 0, 1, 1, 0, 1, 0, 0, 0, 1, 1 };
	Bytes const rows = Rows(indices, kWidth, kHeight, 1);
	Bytes const pixels = Part("IDAT", Wrapped(Stored(rows), rows));
	char const *const kList = "its colour list is the wrong size";

	CheckRefused(File({ heading, Part("PLTE", Bytes()), pixels }), kList, "a colour list of no colours");
	CheckRefused(File({ heading, Part("PLTE", Bytes(4, 1)), pixels }), kList, "a colour list of 4 bytes, not a whole number of colours");
	CheckRefused(File({ heading, Part("PLTE", Bytes(257 * 3, 1)), pixels }), kList, "a colour list of 257 colours");
	Check(Read(File({ heading, Part("PLTE", Bytes(256 * 3, 1)), pixels })).empty(), "a colour list of 256 colours is read");

	CheckRefused(File({ heading, pixels }), "it uses a colour list it doesn't have", "a picture of a colour list with no list");

	Bytes past = indices;
	past[5] = 2;
	Bytes const pastRows = Rows(past, kWidth, kHeight, 1);
	CheckRefused(File({ heading, Part("PLTE", Bytes(2 * 3, 1)), Part("IDAT", Wrapped(Stored(pastRows), pastRows)) }), "a pixel uses a colour past the end of its list",
		"a pixel of colour 2 in a list of 2");
}

static void CheckThePacking()
{
	printf("The wrapper round the packed bytes:\n");

	Bytes const rows = GoodRows();
	Bytes const good = Wrapped(Stored(rows), rows);

	CheckRefused(File({ Part("IHDR", Heading(kWidth, kHeight, 8, 2)) }), "it has no pixels in it", "no pixel part at all");
	CheckRefused(WithPacked(Bytes(good.begin(), good.begin() + 5)), "it has no pixels in it", "5 packed bytes");

	char const *const kStart = "the packed part doesn't start as it should";
	Bytes changed = good;
	changed[0] = 0x77;     // packing 7
	changed[1] = (uint8_t)(31 - (0x77 * 256) % 31);
	CheckRefused(WithPacked(changed), kStart, "packing kind 7");

	changed = good;
	changed[0] = 0x88;     // a window of 64 KB
	changed[1] = (uint8_t)(31 - (0x88 * 256) % 31);
	CheckRefused(WithPacked(changed), kStart, "a window too large");

	changed = good;
	changed[1] = 0x20 + (uint8_t)(31 - ((0x78 * 256 + 0x20) % 31));    // a dictionary asked for, with the two bytes still adding up
	CheckRefused(WithPacked(changed), kStart, "a dictionary asked for");

	changed = good;
	changed[1] = 0x02;
	CheckRefused(WithPacked(changed), kStart, "the first two bytes not adding up");
}

static void CheckThePackedBytes()
{
	printf("The packed bytes:\n");

	Bytes const rows = GoodRows();
	char const *const kSoon = "the packed part ends too soon";
	char const *const kMore = "it unpacks to more than the image needs";

	// block kind 3
	{
		BitWriter bits;
		bits.Number(1, 1);
		bits.Number(3, 2);
		CheckRefused(WithPacked(Wrapped(bits.Done(), rows)), "the packed part uses a kind of block that doesn't exist", "a block of kind 3");
	}

	// stored blocks
	{
		Bytes stored = Stored(rows);
		stored[3] ^= 1;     // its length's check
		CheckRefused(WithPacked(Wrapped(stored, rows)), "a stored block's length is damaged", "a stored block whose length and its check differ");

		// the wrapper's two bytes, the block's first byte and three of its four length bytes: the fewest bytes that are still pixels
		Bytes packed = { 0x78, 0x01 };
		packed.insert(packed.end(), stored.begin(), stored.begin() + 4);
		CheckRefused(WithPacked(packed), kSoon, "a stored block whose length is cut short");

		Bytes const whole = Stored(rows);
		packed = { 0x78, 0x01 };
		packed.insert(packed.end(), whole.begin(), whole.end() - 4);
		CheckRefused(WithPacked(packed), kSoon, "a stored block with 4 bytes less than it says");

		Bytes longer = rows;
		longer.push_back(0);
		CheckRefused(WithPacked(Wrapped(Stored(longer), longer)), kMore, "a stored block a byte longer than the image");

		Bytes shorter = rows;
		shorter.pop_back();
		CheckRefused(WithPacked(Wrapped(Stored(shorter), shorter)), "it unpacks to less than the image needs", "a stored block a byte shorter than the image");
	}

	// with the fixed codes
	{
		BitWriter bits;
		bits.Number(1, 1);
		bits.Number(1, 2);

		for (uint8_t byte : rows)
		{
			FixedSymbol(bits, byte);
		}

		FixedSymbol(bits, 0);    // one more byte than the image has
		FixedSymbol(bits, 256);
		CheckRefused(WithPacked(Wrapped(bits.Done(), rows)), kMore, "a byte more than the image, with the fixed codes");
	}

	{
		BitWriter bits;
		bits.Number(1, 1);
		bits.Number(1, 2);
		FixedSymbol(bits, rows[0]);
		FixedCopy(bits, (int)rows.size(), 1);     // a copy that runs a byte past the image
		FixedSymbol(bits, 256);
		CheckRefused(WithPacked(Wrapped(bits.Done(), rows)), kMore, "a copy that runs past the image");
	}

	{
		BitWriter bits;
		bits.Number(1, 1);
		bits.Number(1, 2);
		FixedSymbol(bits, 286);
		bits.Code(0, 5);
		CheckRefused(WithPacked(Wrapped(bits.Done(), rows)), "the packed part has a length that doesn't exist", "copy length code 286");
	}

	{
		BitWriter bits;
		bits.Number(1, 1);
		bits.Number(1, 2);
		FixedSymbol(bits, rows[0]);
		FixedSymbol(bits, 257);
		bits.Code(30, 5);
		bits.Code(0, 16);
		CheckRefused(WithPacked(Wrapped(bits.Done(), rows)), "the packed part has a distance that doesn't exist", "distance code 30");
	}

	{
		BitWriter bits;
		bits.Number(1, 1);
		bits.Number(1, 2);
		FixedCopy(bits, 3, 1);
		FixedSymbol(bits, 256);
		CheckRefused(WithPacked(Wrapped(bits.Done(), rows)), "the packed part copies from before its start", "a copy before any byte");
	}

	{
		BitWriter bits;
		bits.Number(1, 1);
		bits.Number(1, 2);
		FixedSymbol(bits, rows[0]);
		FixedSymbol(bits, rows[1]);
		FixedCopy(bits, 3, 3);
		FixedSymbol(bits, 256);
		CheckRefused(WithPacked(Wrapped(bits.Done(), rows)), "the packed part copies from before its start", "a copy from 3 back after 2 bytes");
	}

	{
		Bytes const fixed = Fixed(rows);
		Bytes packed = { 0x78, 0x01 };
		packed.insert(packed.end(), fixed.begin(), fixed.begin() + (ptrdiff_t)fixed.size() / 2);
		CheckRefused(WithPacked(packed), kSoon, "fixed codes cut off half way, with no check number after");
	}

	// the wrapper's check number
	{
		Bytes packed = Wrapped(Fixed(rows), rows);
		packed.pop_back();
		CheckRefused(WithPacked(packed), kSoon, "the wrapper's check number a byte short");

		packed = Wrapped(Fixed(rows), rows);
		packed.back() ^= 1;
		CheckRefused(WithPacked(packed), "the unpacked image is damaged: its check number doesn't match", "the wrapper's check number a bit wrong");
	}

	// a row's filter
	{
		Bytes bad = rows;
		bad[13] = 5;     // the second row's filter
		CheckRefused(WithPacked(Wrapped(Stored(bad), bad)), "a row says it was filtered in a way that doesn't exist", "a row of filter 5");
	}
}

// The heading of a block with these codes of its own, then 1s, wrapped, as the picture of bands, which can need that many packed bytes
static Bytes OwnCodesFile(OwnCodes const &own)
{
	BitWriter bits;
	PutOwnCodesHeading(bits, own);
	Bytes deflate = bits.Done();
	deflate.insert(deflate.end(), 8, 0xFF);    // plenty of bits after, so a refusal is for what's in the heading, not for running out
	Bytes const rows = Rows(BandsRgb(), kBandsSide, kBandsSide, 3);
	return File({ Part("IHDR", Heading(kBandsSide, kBandsSide, 8, 2)), Part("IDAT", Wrapped(deflate, rows)) });
}

static void CheckCodesOfItsOwn()
{
	printf("Codes of its own:\n");

	char const *const kMany = "the packed part asks for more codes than there are";
	char const *const kImpossible = "the packed part's codes are impossible";

	OwnCodes own = GoodOwnCodes();
	own.lengthsWanted = 287;
	CheckRefused(OwnCodesFile(own), kMany, "287 copy and byte codes");

	own = GoodOwnCodes();
	own.distancesWanted = 31;
	CheckRefused(OwnCodesFile(own), kMany, "31 distance codes");

	// Cut off in its counts: the wrapper needs 4 bytes after its first 2, more than a heading's counts, so an empty stored block comes
	// first, and the block with its own codes has only the byte that holds its first count.
	{
		BitWriter bits;
		bits.Number(0, 1);
		bits.Number(0, 2);
		Bytes deflate = bits.Done();
		deflate.insert(deflate.end(), { 0x00, 0x00, 0xFF, 0xFF });

		BitWriter more;
		more.Number(1, 1);
		more.Number(2, 2);
		more.Number(2, 5);
		Bytes const counts = more.Done();
		deflate.insert(deflate.end(), counts.begin(), counts.end());

		Bytes packed = { 0x78, 0x01 };
		packed.insert(packed.end(), deflate.begin(), deflate.end());
		CheckRefused(WithPacked(packed), "the packed part ends too soon", "a heading cut off in its counts, after an empty stored block");
	}

	// Cut off in the lengths of the codes that say lengths: 19 of them, 57 bits, with 15 bits left
	{
		BitWriter bits;
		bits.Number(1, 1);
		bits.Number(2, 2);
		bits.Number(0, 5);
		bits.Number(0, 5);
		bits.Number(15, 4);
		bits.Number(0, 15);
		Bytes packed = { 0x78, 0x01 };
		Bytes const deflate = bits.Done();
		packed.insert(packed.end(), deflate.begin(), deflate.end());
		CheckRefused(WithPacked(packed), "the packed part ends too soon", "a heading cut off in the lengths of its codes for lengths");
	}

	own = GoodOwnCodes();
	own.codeLengthLengths[1] = own.codeLengthLengths[2] = own.codeLengthLengths[3] = own.codeLengthLengths[9] = 1;
	CheckRefused(OwnCodesFile(own), kImpossible, "four codes of 1 bit for the lengths");

	own = GoodOwnCodes();
	own.codeLengthLengths[1] = 0;
	own.sequence.clear();
	CheckRefused(OwnCodesFile(own), kImpossible, "three codes of 2 bits for the lengths, with a gap");

	// the repeats
	own = GoodOwnCodes();
	own.codeLengthLengths[16] = 2;
	own.codeLengthLengths[1] = 3;
	own.codeLengthLengths[2] = 3;
	own.sequence.insert(own.sequence.begin(), std::make_pair(16, 0));
	CheckRefused(OwnCodesFile(own), "the packed part repeats a length before there is one", "a repeat of the length before, first");

	own = GoodOwnCodes();
	own.codeLengthLengths[18] = 2;
	own.codeLengthLengths[2] = 3;
	own.codeLengthLengths[3] = 3;
	own.sequence.resize(255);
	own.sequence.push_back({ 18, 127 });     // 138 more lengths, with only 6 left to say
	CheckRefused(OwnCodesFile(own), "the packed part repeats a length too many times", "138 lengths of 0 with 6 left");

	// the end
	{
		own = GoodOwnCodes();
		std::vector<int> lengths(256, 9);
		lengths.push_back(0);
		lengths.push_back(2);
		lengths.push_back(2);
		lengths.push_back(1);
		lengths.push_back(1);
		own.codeLengthLengths[3] = 0;
		own.codeLengthLengths[0] = 2;
		own.sequence = OneByOne(lengths);
		CheckRefused(OwnCodesFile(own), "the packed part has no way of saying where it ends", "no code for the end");
	}

	// the copy and byte codes, and the distances
	{
		own = GoodOwnCodes();
		std::vector<int> lengths(256, 8);
		lengths.push_back(2);
		lengths.push_back(0);
		lengths.push_back(0);
		lengths.push_back(1);
		lengths.push_back(1);
		own.codeLengthLengths[9] = 0;
		own.codeLengthLengths[3] = 0;
		own.codeLengthLengths[8] = 2;
		own.codeLengthLengths[0] = 2;
		own.sequence = OneByOne(lengths);
		CheckRefused(OwnCodesFile(own), kImpossible, "bytes of 8 bits and an end of 2: more codes than bits");
	}

	{
		own = GoodOwnCodes();
		std::vector<int> lengths(256, 9);
		lengths.push_back(2);
		lengths.push_back(0);
		lengths.push_back(0);
		lengths.push_back(1);
		lengths.push_back(1);
		own.codeLengthLengths[3] = 0;
		own.codeLengthLengths[0] = 2;
		own.sequence = OneByOne(lengths);
		CheckRefused(OwnCodesFile(own), kImpossible, "bytes of 9 bits and an end of 2 with nothing else: a gap");
	}

	{
		own = GoodOwnCodes();
		own.distancesWanted = 3;
		own.sequence.push_back({ 1, 0 });     // three distances of 1 bit
		CheckRefused(OwnCodesFile(own), kImpossible, "three distance codes of 1 bit");
	}

	// one code alone is allowed, and a code with nothing behind it means nothing
	{
		own = {};
		own.lengthsWanted = 257;
		own.distancesWanted = 1;
		own.codeLengthsGiven = 18;
		own.codeLengthLengths[0] = 1;
		own.codeLengthLengths[1] = 1;
		std::vector<int> lengths(256, 0);
		lengths.push_back(1);    // the end, alone
		lengths.push_back(1);    // one distance, alone
		own.sequence = OneByOne(lengths);

		// the 1s straight after the heading, in the same byte: the end's code is 0, so a 0 left there to fill the byte would be read as it
		BitWriter notIt;
		PutOwnCodesHeading(notIt, own);
		notIt.Number(0xFFFF, 16);
		CheckRefused(WithPacked(Wrapped(notIt.Done(), GoodRows())), "the packed part has a code that means nothing", "the end as the only code, and then a code that isn't it");

		BitWriter bits;
		PutOwnCodesHeading(bits, own);
		bits.Code(0, 1);    // the end at once
		Bytes const packed = Wrapped(bits.Done(), Bytes());
		CheckRefused(WithPacked(packed), "it unpacks to less than the image needs", "the end as the only code, used at once: a single code is allowed");
	}
}

static void CheckTheLimit()
{
	printf("How many packed bytes a file may hold for its size:\n");

	Bytes const rows = GoodRows();
	uint64_t const most = PngRead_MostPacked(rows.size());

	Check(most == rows.size() + (rows.size() + 7) / 8 + (rows.size() + 63) / 64 + 11,
		"the most for " + std::to_string(rows.size()) + " bytes is zlib's bound for any settings and the wrapper's 6: " + std::to_string(most));
	Check(PngRead_MostPacked(0) == 11, "and for nothing, 11");
	Check(PngRead_MostPacked((uint64_t)16 * 1024 * 1024 * 8 + 8192) > (uint64_t)16 * 1024 * 1024 * 8, "and the largest image's sum doesn't wrap round");

	// the good packed bytes with nothing but zeros after them, which the reader doesn't look at, up to the limit and one past it
	Bytes packed = Wrapped(Fixed(rows), rows);
	Check(packed.size() < most, "the good packed bytes are under it");
	packed.resize((size_t)most, 0);
	Check(ReadsAs(WithPacked(packed), kWidth, kHeight, GoodRgb()), "packed parts exactly as long as the most are read");

	char const *const kLong = "its packed parts are longer than an image of its size can need";
	packed.push_back(0);
	CheckRefused(WithPacked(packed), kLong, "a byte more than the most");

	// the same over three parts: counted together
	if (packed.size() > 20)
	{
		Bytes const first(packed.begin(), packed.begin() + 10), second(packed.begin() + 10, packed.begin() + 20), third(packed.begin() + 20, packed.end());
		CheckRefused(File({ Part("IHDR", Heading(kWidth, kHeight, 8, 2)), Part("IDAT", first), Part("IDAT", second), Part("IDAT", third) }), kLong,
			"a byte more than the most, over three parts");
	}
	else
	{
		Check(false, "a byte more than the most, over three parts: the most is too few bytes to split in three");
	}

	// a single part far past it, which is refused before it's added: a small image can't make the reader hold a large one's bytes
	CheckRefused(WithPacked(Bytes((size_t)most * 4, 0x78)), kLong, "four times the most in one part");

	// the limit follows the image's own size: the same bytes are fine for a larger image
	Bytes const bigRows = Rows(Bytes((size_t)kWidth * 40 * 3, 9), kWidth, 40, 3);
	Bytes bigPacked = Wrapped(Stored(bigRows), bigRows);
	Check(bigPacked.size() > most && Read(File({ Part("IHDR", Heading(kWidth, 40, 8, 2)), Part("IDAT", bigPacked) })).empty(),
		"the same number of bytes is read for an image 40 rows tall");
}

// THE DAMAGED FILES. Good files, each with 1 to 8 bytes changed at random, half of them with their parts' check numbers made right again so
// the changes reach the packed bytes. Each must be read whole and right, or refused with words the reader has.
static std::set<std::string> const &AllWords()
{
	static std::set<std::string> const words =
	{
		"it doesn't start the way a PNG does", "the file ends in the middle of a part", "a part says it's longer than the file",
		"a part is damaged: its check number doesn't match", "it has two headings", "it doesn't start with its heading", "its heading is the wrong size",
		"the image is too big, or says it has no size", "it's grey, which is a height or depth picture, not a normal map",
		"it's a kind of PNG this doesn't read: use 8 or 16 bits a colour, red, green and blue", "it's packed or filtered in a way that doesn't exist",
		"it's interlaced, which this doesn't read", "its colour list is the wrong size", "it has no pixels in it", "it uses a colour list it doesn't have",
		"the packed part doesn't start as it should", "it unpacks to less than the image needs", "the packed part ends too soon",
		"the unpacked image is damaged: its check number doesn't match", "a row says it was filtered in a way that doesn't exist",
		"a pixel uses a colour past the end of its list", "the packed part uses a kind of block that doesn't exist", "a stored block's length is damaged",
		"it unpacks to more than the image needs", "the packed part has a code that means nothing", "the packed part has a length that doesn't exist",
		"the packed part has a distance that doesn't exist", "the packed part copies from before its start", "the packed part asks for more codes than there are",
		"the packed part's codes are impossible", "the packed part repeats a length before there is one", "the packed part repeats a length too many times",
		"the packed part has no way of saying where it ends", "its packed parts are longer than an image of its size can need",
	};
	return words;
}

// The parts' check numbers worked out again, for a file whose parts' lengths still lead from one to the next
static void MendCheckNumbers(Bytes &file)
{
	size_t place = 8;

	while (file.size() - place >= 12)
	{
		uint32_t const length = PngRead_Big32(&file[place]);

		if (length > file.size() - place - 12)
		{
			return;
		}

		uint32_t const crc = PngRead_Crc(&file[place + 4], (size_t)length + 4);
		file[place + 8 + length] = (uint8_t)(crc >> 24);
		file[place + 9 + length] = (uint8_t)(crc >> 16);
		file[place + 10 + length] = (uint8_t)(crc >> 8);
		file[place + 11 + length] = (uint8_t)crc;
		place += (size_t)length + 12;
	}
}

static void CheckDamagedFiles()
{
	printf("Damaged files:\n");

	Bytes const palette = { 1, 2, 3, 250, 251, 252 };
	Bytes const indices = { 0, 1, 0, 1, 1, 0, 1, 0, 0, 0, 1, 1 };
	Bytes const paletteRows = Rows(indices, kWidth, kHeight, 1);
	std::vector<Bytes> const good =
	{
		GoodFile(Stored), GoodFile(Fixed), BandsFile(WithOwnCodes),
		File({ Part("IHDR", Heading(kWidth, kHeight, 8, 3)), Part("PLTE", palette), Part("IDAT", Wrapped(Fixed(paletteRows), paletteRows)) }),
	};

	uint32_t seed = 20261208;
	auto next = [&seed]() { seed = seed * 1664525u + 1013904223u; return seed >> 8; };
	int read = 0, refused = 0, wrong = 0;
	std::string firstWrong;

	for (int round = 0; round < 20000; round++)
	{
		Bytes file = good[round % good.size()];
		int const changes = 1 + (int)(next() % 8);

		for (int i = 0; i < changes; i++)
		{
			file[next() % file.size()] = (uint8_t)next();
		}

		if (next() & 1)
		{
			MendCheckNumbers(file);
		}

		PngPicture picture;
		std::string const said = Read(file, &picture);

		if (said.empty())
		{
			read++;
			uint32_t const width = (file.size() >= 24) ? PngRead_Big32(&file[16]) : 0;
			uint32_t const height = (file.size() >= 24) ? PngRead_Big32(&file[20]) : 0;

			if (picture.width != width || picture.height != height || picture.rgb.size() != (size_t)width * height * 3)
			{
				wrong++;
				firstWrong = firstWrong.empty() ? "a picture read at another size than its heading says" : firstWrong;
			}
		}
		else
		{
			refused++;

			if (!AllWords().count(said))
			{
				wrong++;
				firstWrong = firstWrong.empty() ? "words the reader doesn't have: " + said : firstWrong;
			}
		}
	}

	Check(wrong == 0, "20,000 damaged files: " + std::to_string(read) + " read, " + std::to_string(refused) + " refused, each the size its heading says or with the reader's own words"
		+ (firstWrong.empty() ? "" : " (first wrong: " + firstWrong + ")"));
	Check(read > 0 && refused > 0, "and both happened, so both ways were tried");
}

int main()
{
	// each line out at once, so a test that stops the program shows the last row it got to
	setvbuf(stdout, NULL, _IONBF, 0);

	CheckGoodFiles();
	CheckTheFile();
	CheckTheHeading();
	CheckColourLists();
	CheckThePacking();
	CheckThePackedBytes();
	CheckCodesOfItsOwn();
	CheckTheLimit();
	CheckDamagedFiles();

	if (checksFailed)
	{
		printf("%d checks FAILED\n", checksFailed);
		return 1;
	}

	printf("All checks passed\n");
	return 0;
}
