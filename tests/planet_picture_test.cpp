// The test for a planet's or a moon's picture: avpx/game/weather-water/planet_picture_file.h, what the file has to be, and avpx/game/weather-water/planet_picture.cpp, which reads it
// into a texture. Written 2026-12-08 for the AvP port.
//
// WHAT IT TESTS
//
// The name: a body's picture name becomes a file in the one folder only when star_system.h's check takes it, and never otherwise, whatever
// its bytes are. The file: a good one of every width from 4 x 2 to 2048 x 1024 is taken, twice as wide as high (it is worn round the ball,
// longitude across and latitude down), one of 4096 is refused for its size alone, a square one is refused, and each other
// way a file can be wrong is refused with its own words. The copy into the card: exactly each copy's own rows of blocks are written, at the
// card's pitch, and not a byte past them. The loader, with files on the disk and a stand-in for the card: a good picture arrives byte for
// byte; each picture is looked for once a level and said once; the level's allowance of 16 runs out, says so once, and starts again at the
// level's end; every refusal leaves nothing behind on the card; and the size is asked before a byte of a file is read. The second folder
// (added 2026-12-14): the editor's own copy is read only when the game's folder has none, said as the editor's own and checked the same way;
// with none named, as the game names none, it is never read; and only our own names, and only a whole folder, are taken (a name or a folder
// ending in a '.', or a "." folder, is not ours: Windows would read another name). The clouds' words never hold the editor's folder. Then, read from
// the game's own source, as only the real game runs it: the star system's drawing asks for each planet's or moon's picture as it draws
// it and as the level's system is put on, it is the body's wrap: the sky's pass puts it on s3, and the shader wears it round the ball.
//
// HOW IT RUNS
//
// tests/build.ps1 compiles this with planet_picture.cpp and FileStream.cpp (tests/planet_picture_test.args). It writes its files in a folder
// of its own in the temporary folder, and takes them away after. The program gives back a non-zero result if anything failed.

#include <direct.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "planet_picture.h"
#include "planet_picture_file.h"
#include "star_picture_nearest.h"
#include "star_system.h"
#include "FastFile.h"
#include "FileStream.h"
#include "utilities.h"

// With the standard library's own bounds checks, a read past the end of a list stops the program at once, rather than passing by luck
#ifdef _WIN32
#if !defined(_MSVC_STL_HARDENING_VECTOR) || !_MSVC_STL_HARDENING_VECTOR
#error "planet_picture_test needs the standard library's bounds checks: build it with /D_MSVC_STL_HARDENING=1"
#endif
#elif !defined(_GLIBCXX_ASSERTIONS)   // on Linux, gcc's own bounds checks (tests/every_test/every_test.h; modified 2026-12-15 for the AvP port)
#error "planet_picture_test needs the standard library's bounds checks: on Linux, build it with -D_GLIBCXX_ASSERTIONS (tests/build-linux.sh does)"
#endif

static int checksFailed = 0;

static void Check(bool good, std::string const &what)
{
	printf("  %s  %s\n", good ? "ok    " : "FAILED", what.c_str());

	if (!good)
	{
		checksFailed++;
	}
}

typedef std::vector<uint8_t> Bytes;

// ---- Stand-ins for the game

texID_t NO_TEXTURE = 0;        // the same starting numbers as the game's
texID_t MISSING_TEXTURE = 1;

static std::vector<std::string> logLines;

void LogString(const std::string &text)
{
	logLines.push_back(text);
}

static int LogCount(std::string const &words)
{
	int count = 0;

	for (std::string const &line : logLines)
	{
		count += (line.find(words) != std::string::npos) ? 1 : 0;
	}

	return count;
}

// The stand-in card keeps each copy with its rows kExtraPitch bytes longer than a row of blocks, the extra bytes and kAfterRows more after the
// last row filled with kUntouched, so a write past a row, or past the last one, shows.
static uint32_t const kExtraPitch = 7;
static uint32_t const kAfterRows = 64;
static uint8_t const kUntouched = 0xEE;

struct StandInPicture
{
	std::string name;
	uint32_t width, height;
	std::vector<Bytes> levels;
	bool alive;
};

static std::vector<StandInPicture> pictures;     // by texture number, less 2: the game's two special textures have the first two
static int createsToFail = 0;
static int lockToFail = -1;                      // the level whose lock fails, or -1
static uint32_t pitchShortBy = 0;                // how much shorter than a row of blocks the stand-in card's rows are
static int locks = 0, unlocks = 0, releases = 0;

static StandInPicture &PictureFor(texID_t id)
{
	return pictures.at(id - 2);
}

static uint32_t StandInPitch(uint32_t levelWidth)
{
	return ReliefMap_DxtRows(levelWidth) * 16 + kExtraPitch - pitchShortBy;
}

texID_t Tex_CreateDxt5WithCopies(const std::string &textureName, uint32_t width, uint32_t height, uint32_t levels)
{
	if (createsToFail > 0)
	{
		createsToFail--;
		return MISSING_TEXTURE;
	}

	StandInPicture made;
	made.name = textureName;
	made.width = width;
	made.height = height;
	made.alive = true;

	for (uint32_t level = 0; level < levels; level++)
	{
		uint32_t const levelWidth = PlanetPicture_LevelSide(width, level);
		uint32_t const levelHeight = PlanetPicture_LevelSide(height, level);
		made.levels.push_back(Bytes((size_t)StandInPitch(levelWidth) * ReliefMap_DxtRows(levelHeight) + kAfterRows, kUntouched));
	}

	pictures.push_back(made);
	return pictures.size() + 1;
}

bool Tex_LockCopy(texID_t textureID, uint32_t level, uint8_t **data, uint32_t *pitch)
{
	if ((int)level == lockToFail)
	{
		return false;
	}

	locks++;
	StandInPicture &picture = PictureFor(textureID);
	*data = &picture.levels.at(level)[0];
	*pitch = StandInPitch(PlanetPicture_LevelSide(picture.width, level));
	return true;
}

bool Tex_UnlockCopy(texID_t, uint32_t)
{
	unlocks++;
	return true;
}

void Tex_Release(texID_t textureID)
{
	releases++;
	PictureFor(textureID).alive = false;
}

// What FileStream.cpp needs from the fast files: the test's files are all loose on the disk. A file opened that isn't there would ask
// FF_Find, which is what writes the game's own error for it, so how often it's asked is how many errors the game would write.
static int errorsAFileWouldWrite = 0;
static int filesLookedFor = 0;

FastFileHandle *FF_Find(const std::string &)
{
	errorsAFileWouldWrite++;
	return 0;
}

bool FF_FileIsThere(const std::string &fileName)
{
	filesLookedFor++;
	return DoesFileExist(fileName);
}

const std::string &FF_GetFastFileName(int32_t)
{
	static std::string const none;
	return none;
}

namespace Util
{
	void FtoBslash(std::string &text)
	{
		for (size_t i = 0; i < text.size(); i++)
		{
			text[i] = (text[i] == '/') ? '\\' : text[i];
		}
	}
}

static void StartAgain()
{
	planetPictures.ReleaseAll();
	pictures.clear();
	logLines.clear();
	createsToFail = 0;
	lockToFail = -1;
	pitchShortBy = 0;
	locks = unlocks = releases = 0;
	errorsAFileWouldWrite = filesLookedFor = 0;
}

// ---- Files

static void Put32(Bytes &file, size_t at, uint32_t value)
{
	file[at] = (uint8_t)value;
	file[at + 1] = (uint8_t)(value >> 8);
	file[at + 2] = (uint8_t)(value >> 16);
	file[at + 3] = (uint8_t)(value >> 24);
}

// A good picture: the heading as tools write it, and every byte of the copies different from the ones near it, so a copy put in the wrong
// place shows
static Bytes GoodDds(uint32_t side)
{
	Bytes file((size_t)kReliefMapDdsHeadingBytes + (size_t)ReliefMap_DxtBytes(side), 0);
	memcpy(&file[0], "DDS ", 4);
	Put32(file, 4, 124);
	Put32(file, 8, 0x000A1007);
	Put32(file, 12, side);
	Put32(file, 16, side);
	Put32(file, 28, ReliefMap_Levels(side));
	Put32(file, 76, 32);
	Put32(file, 80, 4);
	memcpy(&file[84], "DXT5", 4);
	Put32(file, 108, 0x00401008);

	uint32_t number = side * 2654435761u;

	for (size_t i = kReliefMapDdsHeadingBytes; i < file.size(); i++)
	{
		number = number * 1664525u + 1013904223u;
		file[i] = (uint8_t)(number >> 24);
	}

	return file;
}

// A picture's DXT5 bytes at w x h, every copy down to 1 x 1 (each side halved, never under 1; a copy under 4 still a whole block of 16). Summed
// here on its own, not with the reader's sums, so the reader's numbers are checked against it
static uint64_t WrapBytes(uint32_t width, uint32_t height)
{
	uint64_t bytes = 0;

	for (uint32_t w = width, h = height; ; w = (w > 1) ? w / 2 : 1, h = (h > 1) ? h / 2 : 1)
	{
		bytes += (uint64_t)((w + 3) / 4) * ((h + 3) / 4) * 16;

		if (w == 1 && h == 1)
		{
			return bytes;
		}
	}
}

// A good wrap, width across and half that down, as tools/rimpng's toplanet makes one
static Bytes GoodWrap(uint32_t width)
{
	uint32_t const height = width / 2;
	Bytes file((size_t)kReliefMapDdsHeadingBytes + (size_t)WrapBytes(width, height), 0);
	memcpy(&file[0], "DDS ", 4);
	Put32(file, 4, 124);
	Put32(file, 8, 0x000A1007);
	Put32(file, 12, height);
	Put32(file, 16, width);
	Put32(file, 28, ReliefMap_Levels(width));
	Put32(file, 76, 32);
	Put32(file, 80, 4);
	memcpy(&file[84], "DXT5", 4);
	Put32(file, 108, 0x00401008);

	uint32_t number = width * 2654435761u;

	for (size_t i = kReliefMapDdsHeadingBytes; i < file.size(); i++)
	{
		number = number * 1664525u + 1013904223u;
		file[i] = (uint8_t)(number >> 24);
	}

	return file;
}

static char const *Problem(Bytes const &file, uint32_t *width = 0, uint32_t *height = 0)
{
	uint32_t ignoredWidth = 0, ignoredHeight = 0;
	return PlanetPicture_Check(file.empty() ? (uint8_t const *)"" : &file[0], file.size(), width ? width : &ignoredWidth, height ? height : &ignoredHeight);
}

static void CheckRefused(Bytes const &file, std::string const &words, std::string const &what)
{
	char const *const said = Problem(file);
	Check(said && words == said, what + ": refused because \"" + words + "\"" + ((said && words == said) ? "" : " (said: \"" + std::string(said ? said : "nothing") + "\")"));
}

// A body's picture name field: these letters, then zeros
static std::vector<unsigned char> Field(char const *letters, size_t count = (size_t)-1)
{
	std::vector<unsigned char> field(StarSystem::kPictureNameBytes, 0);
	size_t const length = (count == (size_t)-1) ? strlen(letters) : count;

	for (size_t i = 0; i < length && i < field.size(); i++)
	{
		field[i] = (unsigned char)letters[i];
	}

	return field;
}

// ---- The tests

static void CheckTheName()
{
	printf("A body's picture name, and its file:\n");

	std::string fileName = "unchanged";
	Check(!PlanetPicture_FileName(&Field("")[0], &fileName) && fileName == "unchanged", "no picture: no file, and nothing made");
	Check(PlanetPicture_FileName(&Field("m1")[0], &fileName) && fileName == "graphics/AvPx/planets/m1.dds", "\"m1\" is graphics/AvPx/planets/m1.dds");

	// ONLY OUR OWN NAMES (star_picture_nearest.h, Tao 3): each picture the game ships gives its file, and the file's name is made from our copy
	bool everyOne = StarPictureNearest::kShippedCount == 42;

	for (int i = 0; i < StarPictureNearest::kShippedCount; i++)
	{
		char const *const ours = StarPictureNearest::kShippedNames[i];
		everyOne = everyOne && StarPictureNearest::ShippedName(&Field(ours)[0]) == ours && PlanetPicture_FileName(&Field(ours)[0], &fileName)
			&& fileName == std::string("graphics/AvPx/planets/") + ours + ".dds";
	}

	Check(everyOne, "each of the 42 pictures the game ships (p1 to p5, m1 to m4, the 31 of the kinds of several, c1 and c4) gives its file, by our own copy of its name");

	// each of these must make no file at all, and leave the name as it was: names that aren't good, and good names that aren't ours
	std::string const longest(31, 'z');
	char const *const refused[] = { "../moon", "..", "a/b", "a\\b", "c:moon", "moon.dds", "Moon", "a b", "nul", "com1", "lpt9", "con", "aux", "prn",
		"moon", "gas-giant-2", "p6", "m0", "c2", "p1-1", "p", "P1", longest.c_str() };

	for (char const *letters : refused)
	{
		fileName = "unchanged";
		Check(!PlanetPicture_FileName(&Field(letters)[0], &fileName) && fileName == "unchanged", std::string("\"") + letters + "\" is refused, and no file is made from it");
	}

	fileName = "unchanged";
	std::string const tooLong(32, 'z');
	Check(!PlanetPicture_FileName(&Field(tooLong.c_str(), 32)[0], &fileName) && fileName == "unchanged", "32 letters, with no 0 to end them, are refused");

	std::vector<unsigned char> field = Field("m1");
	field[20] = 'x';
	fileName = "unchanged";
	Check(!PlanetPicture_FileName(&field[0], &fileName) && fileName == "unchanged", "a letter after the name's end is refused");

	field = Field("");
	field[5] = 'x';
	fileName = "unchanged";
	Check(!PlanetPicture_FileName(&field[0], &fileName) && fileName == "unchanged", "a name that starts with its end, with a letter after, is refused");

	// every byte there is, in every place, alone: none is one of our names, so none makes a file
	int wrong = 0;

	for (int place = 0; place < StarSystem::kPictureNameBytes; place++)
	{
		for (int byte = 1; byte < 256; byte++)
		{
			std::vector<unsigned char> one(StarSystem::kPictureNameBytes, 0);
			one[place] = (unsigned char)byte;
			wrong += PlanetPicture_FileName(&one[0], &fileName) ? 1 : 0;
		}
	}

	Check(wrong == 0, "each byte from 1 to 255 alone, at each of the 32 places: none makes a file");

	// A BODY'S PICTURE (StarPictureNearest::PictureOf): its record's name only when it is ours; any other name is as no name, and a planet or a
	// moon then wears a type's picture, never the record's bytes
	StarSystem::Body body = {};
	body.kind = StarSystem::kPlanet;
	body.sizeKm = 139820;
	body.red = 210;
	body.green = 170;
	body.blue = 130;
	unsigned char wears[StarSystem::kPictureNameBytes];
	memcpy(body.picture, &Field("p2")[0], StarSystem::kPictureNameBytes);
	StarPictureNearest::PictureOf(body, wears);
	Check(memcmp(wears, &Field("p2")[0], StarSystem::kPictureNameBytes) == 0, "a planet whose record names p2 wears p2");

	bool neverTheirs = true;

	for (char const *letters : { "", "moon", "../p1", "p6", "nul" })
	{
		memcpy(body.picture, &Field(letters)[0], StarSystem::kPictureNameBytes);
		StarPictureNearest::PictureOf(body, wears);
		neverTheirs = neverTheirs && StarPictureNearest::ShippedName(wears) != 0;
	}

	Check(neverTheirs, "a planet with no name, or a name that isn't ours, wears one of ours");

	body.kind = StarSystem::kStar;
	memcpy(body.picture, &Field("p2")[0], StarSystem::kPictureNameBytes);
	StarPictureNearest::PictureOf(body, wears);
	Check(StarSystem::NoPicture(wears), "a star wears none, whatever its record says");
}

static void CheckTheFile()
{
	printf("The file:\n");

	// A PICTURE WORN ROUND A BALL (skyBodyLook.fxh BodyWears) is laid out by longitude across and latitude down: twice as wide as high. Ours
	// (2026-12-14): 4 x 2 to 2048 x 1024, so the largest with its copies is the most a file may be, read before a byte of it is
	Check(kPlanetPictureMostFileBytes == kReliefMapDdsHeadingBytes + WrapBytes(2048, 1024) && kPlanetPictureMostFileBytes == 2796368
		&& PlanetPicture_DxtBytes(2048, 1024) == WrapBytes(2048, 1024),
		"the most bytes are the heading and every copy of a 2048 x 1024 picture: " + std::to_string(kPlanetPictureMostFileBytes));

	for (uint32_t width = 4; width <= 2048; width *= 2)
	{
		uint32_t found = 0, foundHeight = 0;
		Bytes const file = GoodWrap(width);
		Check(Problem(file, &found, &foundHeight) == 0 && found == width && foundHeight == width / 2, "a good one " + std::to_string(width) + " x " + std::to_string(width / 2) + " is taken");
	}

	char const *const kTooLong = "it's longer than a planet's picture can be: 2048 x 1024 with its smaller copies is the largest, 2796368 bytes";

	CheckRefused(GoodWrap(4096), kTooLong, "a good one 4096 x 2048, for its size alone");
	Check(PlanetPicture_CheckSize(kPlanetPictureMostFileBytes) == 0, "the size alone: the most bytes may be read");
	Check(PlanetPicture_CheckSize(kPlanetPictureMostFileBytes + 1) && std::string(PlanetPicture_CheckSize(kPlanetPictureMostFileBytes + 1)) == kTooLong, "and a byte more may not");
	Check(PlanetPicture_CheckSize(0xFFFFFFFFFFFFFFFFull) && std::string(PlanetPicture_CheckSize(0xFFFFFFFFFFFFFFFFull)) == kTooLong, "nor the most a size can say");

	Bytes file = GoodWrap(2048);
	file.push_back(0);
	CheckRefused(file, kTooLong, "a good 2048 x 1024 with a byte after it, for its size alone");

	// the shape: twice as wide as high, a power of two across, 4 to 2048
	CheckRefused(GoodDds(64), "it isn't twice as wide as it is high", "a square one, 64 x 64");

	file = GoodWrap(64);
	Put32(file, 12, 16);
	CheckRefused(file, "it isn't twice as wide as it is high", "64 across and 16 down");

	file = GoodWrap(64);
	Put32(file, 12, 64);
	Put32(file, 16, 32);
	CheckRefused(file, "it isn't twice as wide as it is high", "32 across and 64 down: higher than wide");

	file = GoodWrap(64);
	Put32(file, 12, 24);
	Put32(file, 16, 48);
	CheckRefused(file, "its width isn't a power of two", "48 x 24");

	file = GoodWrap(4);
	Put32(file, 12, 1);
	Put32(file, 16, 2);
	CheckRefused(file, "it's under 4 across", "2 x 1");

	file = GoodWrap(4);
	Put32(file, 12, 0);
	Put32(file, 16, 0);
	CheckRefused(file, "it's under 4 across", "0 x 0");

	file = GoodWrap(4);
	Put32(file, 12, 2048);
	Put32(file, 16, 4096);
	CheckRefused(file, "it's over 2048 across", "a heading that says 4096 x 2048");

	file = GoodWrap(4);
	Put32(file, 12, 0x80000000u);
	Put32(file, 16, 0);
	CheckRefused(file, "it's under 4 across", "a heading whose height is twice nothing, 2^31: its width 0 can't be twice it");

	file = GoodWrap(4);
	Put32(file, 12, 512);
	Put32(file, 16, 1024);
	CheckRefused(file, "it doesn't have the full set of smaller copies", "a heading that says 1024 x 512, in a short file: its copies are wrong for it");

	file = GoodWrap(4);
	Put32(file, 12, 512);
	Put32(file, 16, 1024);
	Put32(file, 28, ReliefMap_Levels(1024));
	CheckRefused(file, "it isn't exactly as long as its heading says", "and with its count of copies right, the file is too short for it");

	// the relief maps' checks, with their words, which are the same here
	CheckRefused(Bytes(), "it's shorter than its heading", "no bytes");
	Bytes const four = GoodWrap(4);
	CheckRefused(Bytes(four.begin(), four.begin() + 127), "it's shorter than its heading", "127 bytes of a heading");

	file = GoodWrap(64);
	file[0] = 'X';
	CheckRefused(file, "it doesn't start the way a DDS file does", "a first letter changed");

	file = GoodWrap(64);
	Put32(file, 4, 123);
	CheckRefused(file, "its heading isn't laid out as a DDS heading is", "a heading's own size of 123");

	file = GoodWrap(64);
	memcpy(&file[84], "DXT1", 4);
	CheckRefused(file, "it isn't DXT5", "DXT1");

	file = GoodWrap(64);
	Put32(file, 80, 0x40);
	CheckRefused(file, "it isn't DXT5", "its format said as plain pixels, not as four letters");

	file = GoodWrap(64);
	Put32(file, 112, 0x200);
	CheckRefused(file, "it's a cube or a volume, not a flat picture", "a cube");

	file = GoodWrap(64);
	Put32(file, 24, 2);
	CheckRefused(file, "it's a cube or a volume, not a flat picture", "a volume 2 deep");

	file = GoodWrap(64);
	Put32(file, 28, 1);
	CheckRefused(file, "it doesn't have the full set of smaller copies", "no smaller copies");

	file = GoodWrap(64);
	Put32(file, 28, 0);
	CheckRefused(file, "it doesn't have the full set of smaller copies", "a count of 0 copies");

	file = GoodWrap(64);
	file.pop_back();
	CheckRefused(file, "it isn't exactly as long as its heading says", "a byte short");
}

static void CheckTheCopies()
{
	printf("Where each copy is, and the copy into the card:\n");

	bool allFit = true;

	for (uint32_t width = 4; width <= 2048; width *= 2)
	{
		uint32_t const height = width / 2;
		uint32_t const levels = PlanetPicture_Levels(width);
		uint64_t const last = PlanetPicture_CopyAt(width, height, levels - 1);
		allFit = allFit && PlanetPicture_CopyAt(width, height, 0) == kReliefMapDdsHeadingBytes && last + 16 == kReliefMapDdsHeadingBytes + WrapBytes(width, height)
			&& PlanetPicture_LevelSide(width, levels - 1) == 1 && PlanetPicture_LevelSide(height, levels - 1) == 1;

		for (uint32_t level = 1; level < levels; level++)
		{
			allFit = allFit && PlanetPicture_CopyAt(width, height, level) == PlanetPicture_CopyAt(width, height, level - 1) + PlanetPicture_LevelBytes(width, height, level - 1);
		}
	}

	Check(allFit, "every width's copies start after the heading, follow each other, and the last 1 x 1 block ends the file");
	Check(PlanetPicture_CopyAt(2048, 1024, 1) == 128 + 2048 * 1024, "the 1024 x 512 copy of a 2048 x 1024 picture starts 2 MB after the heading");
	Check(PlanetPicture_Levels(2048) == 12 && PlanetPicture_LevelSide(1024, 10) == 1 && PlanetPicture_LevelSide(1024, 11) == 1 && PlanetPicture_LevelSide(2048, 11) == 1,
		"a 2048 x 1024 picture has 12 copies: its height reaches 1 a copy before its width, and stays 1");

	// four rows of blocks, 64 bytes each, at a pitch of 100
	Bytes from(4 * 64);

	for (size_t i = 0; i < from.size(); i++)
	{
		from[i] = (uint8_t)(i + 1);
	}

	Bytes to(4 * 100 + 50, kUntouched);
	bool good = PlanetPicture_CopyBlocks(&from[0], 16, 16, &to[0], 100);

	for (size_t row = 0; row < 4; row++)
	{
		good = good && memcmp(&to[row * 100], &from[row * 64], 64) == 0;

		for (size_t i = row * 100 + 64; i < row * 100 + 100; i++)
		{
			good = good && to[i] == kUntouched;
		}
	}

	for (size_t i = 400; i < to.size(); i++)
	{
		good = good && to[i] == kUntouched;
	}

	Check(good, "16 a side at a pitch of 100: four rows of 64, each in its place, and not a byte between them or after");

	for (uint32_t levelSide : { 1u, 2u, 4u })
	{
		Bytes one(16, 0x42), room(16 + 16, kUntouched);
		bool const copied = PlanetPicture_CopyBlocks(&one[0], levelSide, levelSide, &room[0], 16);
		Check(copied && memcmp(&room[0], &one[0], 16) == 0 && room[16] == kUntouched && room[31] == kUntouched, std::to_string(levelSide) + " a side is one block of 16 bytes, and no more");
	}

	Bytes room(4 * 64 + 16, kUntouched);
	Check(PlanetPicture_CopyBlocks(&from[0], 16, 16, &room[0], 64) && memcmp(&room[0], &from[0], 4 * 64) == 0 && room[4 * 64] == kUntouched, "a pitch exactly a row: the rows back to back");

	Bytes untouched(4 * 64 + 16, kUntouched);
	room = untouched;
	Check(!PlanetPicture_CopyBlocks(&from[0], 16, 16, &room[0], 63) && room == untouched, "a pitch a byte under a row is refused, with nothing written");
	Check(!PlanetPicture_CopyBlocks(&from[0], 16, 16, &room[0], 0) && room == untouched, "and a pitch of 0");

	// twice as wide as high: 16 x 8 is two rows of blocks, each 4 blocks of 16 bytes
	Bytes wide(2 * 64);

	for (size_t i = 0; i < wide.size(); i++)
	{
		wide[i] = (uint8_t)(i * 7 + 3);
	}

	Bytes wideRoom(2 * 100 + 20, kUntouched);
	bool wideGood = PlanetPicture_CopyBlocks(&wide[0], 16, 8, &wideRoom[0], 100);
	wideGood = wideGood && memcmp(&wideRoom[0], &wide[0], 64) == 0 && memcmp(&wideRoom[100], &wide[64], 64) == 0;

	for (size_t i = 0; i < wideRoom.size(); i++)
	{
		wideGood = wideGood && ((i < 64 || (i >= 100 && i < 164)) || wideRoom[i] == kUntouched);
	}

	Check(wideGood, "16 x 8 at a pitch of 100: two rows of 64, each in its place, and not a byte between them or after");
	Check(!PlanetPicture_CopyBlocks(&wide[0], 16, 8, &wideRoom[0], 63), "and a pitch a byte under its row of 64 is refused");
}

// ---- The loader, with files on the disk

static std::string testFolder;

static void WritePictureBytes(std::string const &name, Bytes const &bytes)
{
	FILE *file = fopen(("graphics/AvPx/planets/" + name).c_str(), "wb");

	if (file)
	{
		if (!bytes.empty())
		{
			fwrite(&bytes[0], 1, bytes.size(), file);
		}

		fclose(file);
	}
}

static bool ArrivedWhole(texID_t picture, Bytes const &file)
{
	if (picture < 2 || picture - 2 >= pictures.size())
	{
		return false;
	}

	StandInPicture const &made = PictureFor(picture);
	uint32_t const levels = PlanetPicture_Levels(made.width);
	bool good = made.alive && made.levels.size() == levels;

	for (uint32_t level = 0; good && level < levels; level++)
	{
		uint32_t const levelWidth = PlanetPicture_LevelSide(made.width, level);
		uint32_t const rows = ReliefMap_DxtRows(PlanetPicture_LevelSide(made.height, level));
		uint32_t const rowBytes = ReliefMap_DxtRows(levelWidth) * 16;
		uint32_t const pitch = StandInPitch(levelWidth);
		Bytes const &copy = made.levels[level];
		size_t const at = (size_t)PlanetPicture_CopyAt(made.width, made.height, level);

		for (uint32_t row = 0; good && row < rows; row++)
		{
			good = memcmp(&copy[(size_t)row * pitch], &file[at + (size_t)row * rowBytes], rowBytes) == 0;

			for (uint32_t i = rowBytes; good && i < pitch; i++)
			{
				good = copy[(size_t)row * pitch + i] == kUntouched;
			}
		}

		for (size_t i = (size_t)pitch * rows; good && i < copy.size(); i++)
		{
			good = copy[i] == kUntouched;
		}
	}

	return good;
}

static void CheckTheLoader()
{
	printf("The loader:\n");

	StartAgain();
	Bytes const moon = GoodWrap(32);
	WritePictureBytes("m1.dds", moon);

	texID_t const first = planetPictures.For(&Field("m1")[0]);
	Check(first != MISSING_TEXTURE && ArrivedWhole(first, moon), "a good 32 x 16 arrives byte for byte in each of its 6 copies, at the card's pitch, with nothing past a row");
	Check(pictures.size() == 1 && PictureFor(first).name == "graphics/AvPx/planets/m1.dds" && PictureFor(first).width == 32 && PictureFor(first).height == 16,
		"as one DXT5 texture of 32 x 16, named for its file");
	Check(locks == 6 && unlocks == 6, "each copy locked once and let go once");
	Check(LogCount("planet pictures: using graphics/AvPx/planets/m1.dds, 32 x 16, with 6 copies and " + std::to_string(moon.size()) + " bytes") == 1, "and the log says so");

	int const looked = filesLookedFor;
	Check(planetPictures.For(&Field("m1")[0]) == first && pictures.size() == 1 && filesLookedFor == looked && locks == 6, "asked again: the same picture, with nothing looked for or read");

	WritePictureBytes("p5.dds", GoodWrap(2048));
	texID_t const largest = planetPictures.For(&Field("p5")[0]);
	Check(largest != MISSING_TEXTURE && largest != first && ArrivedWhole(largest, GoodWrap(2048)), "a good 2048 x 1024 arrives whole too");

	// no picture
	logLines.clear();
	Check(planetPictures.For(&Field("")[0]) == MISSING_TEXTURE && logLines.empty() && filesLookedFor == looked + 1, "no picture: nothing, nothing said and nothing looked for");

	// the refusals, each said once, with nothing left on the card
	StartAgain();
	WritePictureBytes("p1.dds", [] { Bytes file = GoodWrap(32); memcpy(&file[84], "DXT1", 4); return file; }());
	Bytes tooLong = GoodWrap(2048);
	tooLong.push_back(0);
	WritePictureBytes("p2.dds", tooLong);
	WritePictureBytes("m2.dds", Bytes());
	WritePictureBytes("m3.dds", GoodDds(64));

	for (int time = 0; time < 3; time++)
	{
		Check(planetPictures.For(&Field("p1")[0]) == MISSING_TEXTURE && planetPictures.For(&Field("p2")[0]) == MISSING_TEXTURE && planetPictures.For(&Field("p3")[0]) == MISSING_TEXTURE
			&& planetPictures.For(&Field("m2")[0]) == MISSING_TEXTURE && planetPictures.For(&Field("m3")[0]) == MISSING_TEXTURE,
			"time " + std::to_string(time + 1) + ": a DXT1 file, one a byte too long, one not there, an empty one and a square one give no picture");
	}

	Check(LogCount("planet pictures: graphics/AvPx/planets/p1.dds isn't used, because it isn't DXT5") == 1, "the DXT1 one is said once, with why");
	Check(LogCount("planet pictures: graphics/AvPx/planets/p2.dds isn't used, because it's longer than a planet's picture can be") == 1, "the one too long is said once, with why");
	Check(LogCount("planet pictures: graphics/AvPx/planets/p3.dds isn't used, because it isn't there") == 1 && errorsAFileWouldWrite == 0,
		"the one not there is said once, and the game's own error for a missing file is never written");
	Check(LogCount("planet pictures: graphics/AvPx/planets/m2.dds isn't used, because it's shorter than its heading") == 1, "the empty one is said once, with why");
	Check(LogCount("planet pictures: graphics/AvPx/planets/m3.dds isn't used, because it isn't twice as wide as it is high") == 1, "the square one is said once, with why");
	Check(pictures.empty() && filesLookedFor == 5, "nothing was made on the card, and each was looked for once");

	// names that aren't good: refused before any path is made from them
	StartAgain();

	for (char const *letters : { "nul", "com1", "../moon", "Moon", "moon" })
	{
		Check(planetPictures.For(&Field(letters)[0]) == MISSING_TEXTURE && planetPictures.For(&Field(letters)[0]) == MISSING_TEXTURE, std::string("\"") + letters + "\" gives no picture, asked twice");
	}

	Check(filesLookedFor == 0 && pictures.empty(), "and nothing was looked for on the disk or made on the card");
	Check(LogCount("planet pictures: a body's picture isn't used, because its picture name isn't one of the planet pictures the game has") == 5, "each said once, without the name");

	// the card
	StartAgain();
	createsToFail = 1;
	Check(planetPictures.For(&Field("m1")[0]) == MISSING_TEXTURE && LogCount("because the graphics card can't make a DXT5 texture 32 x 16 with smaller copies") == 1,
		"a card that can't make it: no picture, said once");

	StartAgain();
	lockToFail = 2;
	Check(planetPictures.For(&Field("m1")[0]) == MISSING_TEXTURE && pictures.size() == 1 && !pictures[0].alive && releases == 1 && locks == 2 && unlocks == 2
		&& LogCount("because the graphics card wouldn't let it be written") == 1, "a card that won't lock the third copy: the texture let go, every lock undone, said once");

	StartAgain();
	pitchShortBy = kExtraPitch + 1;
	Check(planetPictures.For(&Field("m1")[0]) == MISSING_TEXTURE && pictures.size() == 1 && !pictures[0].alive && releases == 1 && locks == 1 && unlocks == 1
		&& LogCount("because the graphics card made rows shorter than the picture's") == 1, "a card whose rows are a byte short: nothing written, the texture let go, said once");

	{
		bool untouched = !pictures.empty();

		for (Bytes const &copy : pictures.empty() ? std::vector<Bytes>() : pictures[0].levels)
		{
			for (uint8_t byte : copy)
			{
				untouched = untouched && byte == kUntouched;
			}
		}

		Check(untouched, "and not a byte of it was written");
	}

	// the level's allowance
	StartAgain();

	for (uint32_t i = 0; i < kPlanetPicturesMostTries; i++)
	{
		planetPictures.For(&Field(("gone-" + std::to_string(i)).c_str())[0]);
	}

	Check(filesLookedFor == 0 && LogCount("isn't one of the planet pictures the game has") == 16, "16 names tried, none of them ours, and no file looked for");
	Check(planetPictures.For(&Field("m1")[0]) == MISSING_TEXTURE && filesLookedFor == 0 && pictures.empty(), "the 17th isn't looked for, though its file is good");
	Check(planetPictures.For(&Field("p5")[0]) == MISSING_TEXTURE && filesLookedFor == 0, "nor the 18th");
	Check(LogCount("planet pictures: no more are read in this level, because it has looked for 16 of them") == 1, "and that is said once");
	Check(planetPictures.For(&Field("gone-3")[0]) == MISSING_TEXTURE && filesLookedFor == 0, "a name already tried gives what it gave, without trying again");

	planetPictures.ReleaseAll();
	logLines.clear();
	texID_t const again = planetPictures.For(&Field("m1")[0]);
	Check(again != MISSING_TEXTURE && ArrivedWhole(again, moon), "at the level's end the allowance starts again: the good one is read");

	// the level's end lets go of every picture made, and only those
	StartAgain();
	texID_t const one = planetPictures.For(&Field("m1")[0]);
	texID_t const two = planetPictures.For(&Field("p5")[0]);
	planetPictures.For(&Field("p3")[0]);
	planetPictures.ReleaseAll();
	Check(one != MISSING_TEXTURE && two != MISSING_TEXTURE && !PictureFor(one).alive && !PictureFor(two).alive && releases == 2, "the level's end lets go of the two pictures made, and nothing else");
	planetPictures.ReleaseAll();
	Check(releases == 2, "and a second end lets go of nothing more");

	StartAgain();
}

// ---- The second folder (planet_picture.h, THE SECOND FOLDER: the editor's own copy, read only when the game's folder has none)

static void WriteAt(std::string const &path, Bytes const &bytes)
{
	FILE *file = fopen(path.c_str(), "wb");

	if (file)
	{
		if (!bytes.empty())
		{
			fwrite(&bytes[0], 1, bytes.size(), file);
		}

		fclose(file);
	}
}

static void CheckTheSecondFolder()
{
	printf("The second folder:\n");

	// the editor's folder, beside the game's (a whole path, as the editor's own folder always is), with our pictures' folders in it
	std::string const tools = testFolder + "\\tools\\";

	if (_mkdir(tools.c_str()) != 0 || _mkdir((tools + "graphics").c_str()) != 0 || _mkdir((tools + "graphics/AvPx").c_str()) != 0
		|| _mkdir((tools + "graphics/AvPx/planets").c_str()) != 0)
	{
		Check(false, "the editor's folder can be made: " + tools);
		return;
	}

	Bytes const toolsCopy = GoodWrap(16);
	Bytes const gameCopy = GoodWrap(8);
	std::string const p4 = "graphics/AvPx/planets/p4.dds";
	WriteAt(tools + p4, toolsCopy);

	// THE GAME NAMES NONE: a picture only in the editor's folder is never read
	StartAgain();
	AvPxPictures_SetSecondFolder("");
	Check(planetPictures.For(&Field("p4")[0]) == MISSING_TEXTURE && LogCount("planet pictures: " + p4 + " isn't used, because it isn't there") == 1 && pictures.empty(),
		"with no second folder named (the game's way), the editor's copy is never read: the picture isn't there");

	// THE EDITOR'S COPY, when the game's folder has none: read as the game's is, and said
	StartAgain();
	AvPxPictures_SetSecondFolder(tools);
	texID_t const own = planetPictures.For(&Field("p4")[0]);
	Check(own != MISSING_TEXTURE && ArrivedWhole(own, toolsCopy) && PictureFor(own).width == 16, "the editor's copy, when the game's folder has none: it arrives byte for byte");
	Check(PictureFor(own).name == p4, "named for our own name, never the whole path");
	Check(LogCount("planet pictures: using " + p4 + " (the editor's own copy), 16 x 8, with 5 copies and " + std::to_string(toolsCopy.size()) + " bytes") == 1,
		"and the log says it's the editor's own copy, by our own name");
	Check(filesLookedFor == 1 && errorsAFileWouldWrite == 0, "the game's folder looked in once, and no error a missing file writes");

	// BOTH: the game's folder's copy, as before
	WritePictureBytes("p4.dds", gameCopy);
	StartAgain();
	texID_t const game = planetPictures.For(&Field("p4")[0]);
	Check(game != MISSING_TEXTURE && ArrivedWhole(game, gameCopy) && PictureFor(game).width == 8, "both there: the game's folder's copy, the 8 x 4, not the editor's 16 x 8");
	Check(LogCount("planet pictures: using " + p4 + ", 8 x 4") == 1 && LogCount("own copy") == 0, "and the log says the game's words alone");
	remove(p4.c_str());

	// A COPY THAT ISN'T GOOD, in the editor's folder: the same checks, refused with its own words
	Bytes dxt1 = GoodWrap(16);
	memcpy(&dxt1[84], "DXT1", 4);
	WriteAt(tools + "graphics/AvPx/planets/m4.dds", dxt1);
	StartAgain();
	Check(planetPictures.For(&Field("m4")[0]) == MISSING_TEXTURE && pictures.empty()
		&& LogCount("planet pictures: graphics/AvPx/planets/m4.dds (the editor's own copy) isn't used, because it isn't DXT5") == 1,
		"a DXT1 file in the editor's folder is refused as the game's would be, with nothing on the card");

	// NOT OUR NAME, NEVER LOOKED FOR THERE: each of these would find a file in the editor's folder if it were let through (Windows takes the
	// case, a \ for a / and a doubled /, and drops a '.' that ends a name or a folder's name, and a "." folder), and none is
	WriteAt(tools + "graphics/x.dds", toolsCopy);
	AvPxPictureFile const ours = AvPxPictures_Where(p4);
	Check(ours.editorsOwn && ours.there && ours.path == tools + p4, "our own name, the game's folder without it: the editor's copy, by its whole path");

	char const *const notOurs[] = { "graphics/AvPx/../x.dds", "graphics/avpx/planets/p4.dds", "graphics/AvPx/planets\\p4.dds", "graphics/AvPx//planets/p4.dds",
		"graphics/AvPx/planets/p4.dds/", "graphics/AvPx/planets/p4.dds ", "graphics/AvPx/planets/p4.dds:x", "graphics/AvPx/", "graphics/AvP", "",
		"graphics/AvPx/planets/p4.dds.", "graphics/AvPx/planets./p4.dds", "graphics/AvPx/./planets/p4.dds" };
	bool noneThere = true;

	for (char const *name : notOurs)
	{
		AvPxPictureFile const where = AvPxPictures_Where(name);
		noneThere = noneThere && !where.editorsOwn && where.path == name;
	}

	Check(noneThere, "a .. part, another case, a \\, a doubled /, a closing /, a space, a colon, the folder alone or less, a closing '.' on the name or on "
		"a folder, a \".\" folder: none is looked for in the editor's folder");

	// A FOLDER THAT ISN'T WHOLE, or has a letter Windows couldn't give: no second folder at all, and the one before is forgotten
	char const *const notWhole[] = { "tools\\", "\\tools\\", "C:tools\\", "", "C:\\" };
	bool noneTaken = true;

	for (char const *folder : notWhole)
	{
		AvPxPictures_SetSecondFolder(tools);
		AvPxPictures_SetSecondFolder(folder);
		noneTaken = noneTaken && !AvPxPictures_Where(p4).editorsOwn;
	}

	AvPxPictures_SetSecondFolder(tools.substr(0, tools.size() - 1));
	bool const noSlash = !AvPxPictures_Where(p4).editorsOwn;
	AvPxPictures_SetSecondFolder(tools.substr(0, 3) + "?" + tools.substr(3));
	bool const questionMark = !AvPxPictures_Where(p4).editorsOwn;
	Check(noneTaken && noSlash && questionMark, "a folder not whole (no drive, no colon and slash, or none), without its closing slash, or with a '?': none taken, the last one forgotten");

	AvPxPictures_SetSecondFolder("");
	StartAgain();

	remove((tools + "graphics/x.dds").c_str());
	remove((tools + "graphics/AvPx/planets/m4.dds").c_str());
	remove((tools + p4).c_str());
	_rmdir((tools + "graphics/AvPx/planets").c_str());
	_rmdir((tools + "graphics/AvPx").c_str());
	_rmdir((tools + "graphics").c_str());
	_rmdir(tools.c_str());
}

static std::string ReadSourceFile(char const *name)
{
	// /FC in this test's settings makes __FILE__ the whole path of this file, so the repository's top is found from it
	std::string path = __FILE__;
	std::string::size_type const tests = path.rfind("tests");

	if (tests == std::string::npos)
	{
		return "";
	}

	std::ifstream file((path.substr(0, tests) + name).c_str(), std::ios::binary);
	std::stringstream all;
	all << file.rdbuf();
	return all.str();
}

// The parts only the real game has, so only reading them can check
static void CheckTheGame()
{
	printf("The game's own parts:\n");

	std::string const loader = ReadSourceFile("avpx/game/weather-water/planet_picture.cpp");
	size_t const sizeAsked = loader.find("PlanetPicture_CheckSize(fileBytes)");
	size_t const read = loader.find("file.ReadBytes(bytes.get()");
	Check(sizeAsked != std::string::npos && read != std::string::npos && sizeAsked < read, "a file's size is asked before a byte of it is read: a file too long and one read whole say the same words, so only the order can show it");

	std::string const card = ReadSourceFile("avpx/renderer/direct3d9/d3_func.cpp");
	size_t const dxt5 = card.find("bool R_CreateDxt5TextureWithCopies(uint32_t width, uint32_t height, uint32_t levels, Texture &texture)");
	Check(dxt5 != std::string::npos && card.find("CreateWithCopies(width, height, levels, D3DFMT_DXT5, 8, texture);", dxt5) != std::string::npos, "the card makes it as DXT5, as wide and as high as the file");
	Check(card.find("width > caps.MaxTextureWidth || height > caps.MaxTextureHeight") != std::string::npos && card.find("made->GetLevelCount() != levels") != std::string::npos
		&& card.find("description.Width != width || description.Height != height") != std::string::npos,
		"the card is asked first, and what it made is looked at after: its copies, its width and its height");

	std::string const level = ReadSourceFile("avpx/game/levels/projload.cpp");
	size_t const releaseLevel = level.find("void release_rif_bitmaps()");
	size_t const planets = (releaseLevel == std::string::npos) ? releaseLevel : level.find("planetPictures.ReleaseAll();", releaseLevel);
	Check(planets != std::string::npos && planets < level.find("}", releaseLevel), "a level's end lets go of its planet pictures, with its other pictures");

	// our sky's clouds are read in the same order as the planets' pictures (THE SECOND FOLDER): the game's folder's copy, else the editor's own
	std::string const hud = ReadSourceFile("avpx/game/hud/d3d_hud.cpp");
	Check(hud.find("AvPxPictures_Where(kSkyCloudsFile)") != std::string::npos && hud.find("Tex_CreateFromRIM(kSkyCloudsFile)") == std::string::npos,
		"our sky's clouds are read in the same order, the game's folder's copy first, and never by their name alone");
	// and the words a refused copy gets name it by our own name: the editor's copy's whole path holds the Windows user's own folder names, and players
	// paste the log (texture_manager_test makes Tex_CreateFromRIMAt refuse one and reads its words)
	Check(hud.find("Tex_CreateFromRIMAt(clouds.path, kSkyCloudsFile, ") != std::string::npos && hud.find("Tex_CreateFromRIM(clouds.path") == std::string::npos,
		"the clouds are opened by their path but named, and said, by our own name: a refused copy's words never hold the editor's folder");

	// THE DRAWING (the star system's bodies on the sky: avpx/game/weather-water/sun_light.cpp, avpx/renderer/direct3d9/pixel_lights.cpp, avpx/shaders/hlsl/lightSkyBody.psh)
	std::string const sun = ReadSourceFile("avpx/game/weather-water/sun_light.cpp");
	size_t const draw = sun.find("static void DrawTheSystemsBodies(");
	size_t const drawEnd = (draw == std::string::npos) ? draw : sun.find("\n}", draw);
	size_t const asked = (draw == std::string::npos) ? draw : sun.find("StarPictureNearest::PictureOf(body, wears);", draw);
	Check(asked != std::string::npos && asked < drawEnd, "the drawing asks for each body's picture as it draws it");

	size_t const setSystem = sun.find("void SunLight_SetSystem(const StarSystem::System *system)");
	size_t const warmed = (setSystem == std::string::npos) ? setSystem : sun.find("planetPictures.For(", setSystem);
	Check(warmed != std::string::npos && warmed < sun.find("\n}", setSystem), "and asks for them as the level's star system is put on, so the first frame reads no file");

	// the body the map stands on is never on its own sky, so a picture named on it would cost a try and its bytes, and never be drawn
	size_t const skipped = (setSystem == std::string::npos) ? setSystem : sun.find("which != systemNow.standsOn", setSystem);
	Check(skipped != std::string::npos && skipped < warmed, "but not for the body the map stands on, which is never on its own sky");

	// the picture is worn round the body as the editor's Sky Map wears one (skyBodyLook.fxh BodyWears): the record's own picture becomes its wrap
	// where the editor gives none, and the game has no editor
	size_t const worn = (draw == std::string::npos) ? draw : sun.find("wrap = (wrap == NoBodyPicture() && pictured) ? BodyPictureOf(picture) : wrap;", draw);
	size_t const handed = (draw == std::string::npos) ? draw : sun.find("wraps[count] = wrap;", draw);
	Check(worn != std::string::npos && handed != std::string::npos && asked < worn && worn < handed && handed < drawEnd, "the picture it gets is the body's wrap, handed to the sky's pass");

	std::string const lights = ReadSourceFile("avpx/renderer/direct3d9/pixel_lights.cpp");
	size_t const pass = lights.find("void PixelLights_AddSkyBodies(");
	size_t const passEnd = (pass == std::string::npos) ? pass : lights.find("\n}", pass);
	size_t const bound = (pass == std::string::npos) ? pass : lights.find("device->SetTexture(sampler, (sampler == kSamplerBodyWrap) ? wraps[body] : clouds[body]);", pass);
	size_t const forgot = (pass == std::string::npos) ? pass : lights.find("R_ForgetTexture(kSamplerBodyWrap);", pass);
	Check(lights.find("int const kSamplerBodyWrap = 3, kSamplerCloudWrap = 5;", pass) < passEnd && bound < passEnd && forgot < passEnd,
		"the sky's pass puts each body's wrap on s3, and tells the game's own texture setter it did");

	std::string const shader = ReadSourceFile("avpx/shaders/hlsl/lightSkyBody.psh");
	std::string const look = ReadSourceFile("avpx/shaders/hlsl/skyBodyLook.fxh");
	Check(shader.find("sampler2D BodyWrap  : register(s3);") != std::string::npos && shader.find("light = BodyWears(light, onDisc, fromMiddle, inside, 1.0f, 1.0f, WrapMiddle, WrapEast, BodyWrap,") != std::string::npos
		&& look.find("float3 picture = tex2Dgrad(bodyWrap, at, stepX, stepY).rgb * shade;") != std::string::npos,
		"the shader reads it on s3, wrapped round the ball by longitude and latitude, as the editor's balls do (BodyWears)");
}

int main()
{
	// each line out at once, so a test that stops the program shows the last row it got to
	setvbuf(stdout, NULL, _IONBF, 0);

	CheckTheName();
	CheckTheFile();
	CheckTheCopies();
	CheckTheGame();

	// the loader's files, in a folder of the test's own
	char *name = _tempnam(NULL, "planetpic");
	testFolder = name ? name : "planetpictest";
	free(name);
	_mkdir(testFolder.c_str());

	if (_chdir(testFolder.c_str()) != 0 || _mkdir("graphics") != 0 || _mkdir("graphics/AvPx") != 0 || _mkdir("graphics/AvPx/planets") != 0)
	{
		Check(false, "the test's own folder for its files can be made: " + testFolder);
	}
	else
	{
		CheckTheLoader();
		CheckTheSecondFolder();

		char const *const files[] = { "moon.dds", "ice-giant.dds", "dxt1.dds", "too-long.dds", "empty.dds", "square.dds" };

		for (char const *file : files)
		{
			remove((std::string("graphics/AvPx/planets/") + file).c_str());
		}

		_rmdir("graphics/AvPx/planets");
		_rmdir("graphics/AvPx");
		_rmdir("graphics");
		_chdir("..");
		_rmdir(testFolder.c_str());
	}

	if (checksFailed)
	{
		printf("%d checks FAILED\n", checksFailed);
		return 1;
	}

	printf("All checks passed\n");
	return 0;
}
