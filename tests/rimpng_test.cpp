// The test of tools/rimpng, the tool for making hand-made maps. Written 2026-11-05 by Melanikus for the AvP port.
//
// WHAT IT TESTS
//
// That the tool still builds, because the automatic checks build this with it, and nothing else would notice if it stopped. Then a whole trip through it, the way someone making a map would go:
// a picture to a PNG, and the PNG to a map, which is then checked with the same code the game checks it with. And what it does when it's asked for something it can't do, or runs out of memory.
// The same trip for a planet's or a moon's picture (planet_maker.h): its file name must be a body's picture name, its copies are averages,
// and every pixel of every copy comes back near its colour, through the game's own check.
//
// HOW IT RUNS
//
// tests/build.ps1 compiles this with the tool's own source, which leaves its main out when RIMPNG_TEST is set. The program gives back a non-zero result if anything failed.

#include "rimpng.cpp"
#include "planet_maker.h"

#include <new>

static int checksFailed = 0;

static void Check(bool passed, std::string const &what)
{
	printf("  %s  %s\n", passed ? "ok    " : "FAILED", what.c_str());

	if (!passed)
	{
		checksFailed++;
	}
}

// A function's words, or "" for none, so a comparison never reads from nothing
static std::string Words(char const *said)
{
	return said ? said : "";
}

// Runs the tool as if from the command line
static int Run(std::vector<std::string> words)
{
	words.insert(words.begin(), "rimpng");

	std::vector<char *> argv;

	for (size_t i = 0; i < words.size(); i++)
	{
		argv.push_back(&words[i][0]);
	}

	return RunTool((int)argv.size(), &argv[0]);
}

static std::string Folder()
{
	static std::string folder;

	if (folder.empty())
	{
		char *name = _tempnam(NULL, "rimpngtest");
		folder = name ? name : "rimpngtest";
		free(name);
		_mkdir(folder.c_str());

		for (size_t i = 0; i < folder.size(); i++)
		{
			folder[i] = (folder[i] == '\\') ? '/' : folder[i];
		}
	}

	return folder;
}

static void Add(std::vector<uint8_t> &to, char const *text)
{
	to.insert(to.end(), text, text + strlen(text));
}

static void Add32(std::vector<uint8_t> &to, uint32_t value)
{
	for (int shift = 24; shift >= 0; shift -= 8)
	{
		to.push_back((uint8_t)(value >> shift));
	}
}

// A picture of one colour, plain, with one plane and a table of two colours, so every pixel is the second colour
static std::vector<uint8_t> PictureOfOneColour(uint32_t width, uint32_t height, uint8_t red, uint8_t green, uint8_t blue, uint32_t packing)
{
	std::vector<uint8_t> file;
	uint32_t const rowBytes = (width + 7) / 8;

	Add(file, "FORM");
	Add32(file, 0);
	Add(file, "ILBMBMHD");
	Add32(file, 20);
	file.push_back((uint8_t)(width >> 8));
	file.push_back((uint8_t)width);
	file.push_back((uint8_t)(height >> 8));
	file.push_back((uint8_t)height);
	Add32(file, 0);
	file.push_back(1);
	file.push_back(0);
	file.push_back((uint8_t)packing);
	file.push_back(0);
	Add32(file, 0);
	Add32(file, 0);
	Add(file, "CMAP");
	Add32(file, 6);
	file.insert(file.end(), 3, 0);
	file.push_back(red);
	file.push_back(green);
	file.push_back(blue);
	Add(file, "BODY");

	if (packing == 0)
	{
		Add32(file, rowBytes * height);
		file.insert(file.end(), (size_t)rowBytes * height, 0xFF);
	}
	else
	{
		// the longest run there is, as few as can make each row: 2 bytes for each 128
		uint32_t const pairs = (rowBytes + 127) / 128;
		Add32(file, pairs * 2 * height);

		for (uint32_t i = 0; i < pairs * height; i++)
		{
			file.push_back((uint8_t)(int8_t)-127);
			file.push_back(0xFF);
		}
	}

	return file;
}

static int ThrowsOutOfMemory(int, char **)
{
	throw std::bad_alloc();
}

static int GivesBackSeven(int, char **)
{
	return 7;
}

int main()
{
	std::string const folder = Folder();
	std::string const picture = folder + "/wall.rim";
	std::string const png = folder + "/wall.png";
	std::string const normalMap = folder + "/wall_Normal.rim";
	std::string const depthMap = folder + "/wall_Depth.rim";
	std::vector<uint8_t> const pictureBytes = PictureOfOneColour(8, 8, 128, 128, 255, 0);

	printf("A trip through it:\n");

	Check(WriteWholeFile(picture, &pictureBytes[0], pictureBytes.size()), "a picture to start from");
	Check(Run({ "topng", picture, png }) == 0, "a picture becomes a PNG");

	std::vector<uint8_t> bytes;
	Check(ReadWholeFile(png, bytes) && bytes.size() > 8 && bytes[0] == 0x89 && bytes[1] == 'P' && bytes[2] == 'N' && bytes[3] == 'G', "and it really is one");

	Check(Run({ "tomap", png, normalMap }) == 0, "a PNG becomes a relief map");
	bytes.clear();
	Check(ReadWholeFile(normalMap, bytes), "which is there");

	ReliefMapRim rim;
	ReliefMapProblem problem = bytes.empty() ? kMapNoHeading : ReliefMap_FindRimParts(&bytes[0], bytes.size(), &rim);
	Check(problem == kMapFine && rim.side == 8, "and the game's own check takes it, at its own size");

	std::vector<uint8_t> pixels((size_t)8 * 8 * 4);
	Check(problem == kMapFine && ReliefMap_DecodeRim(rim, &pixels[0]) == kMapFine, "all the way through");

	Check(Run({ "tomap", png, depthMap }) == 0, "a PNG becomes a depth map");
	bytes.clear();
	Check(ReadWholeFile(depthMap, bytes), "which is there");
	problem = bytes.empty() ? kMapNoHeading : ReliefMap_FindRimParts(&bytes[0], bytes.size(), &rim);
	Check(problem == kMapFine && rim.side == 8, "and the game's own check takes that too");

	printf("A planet's picture:\n");

	std::string const planet = folder + "/blue-moon.dds";
	Check(Run({ "toplanet", png, planet }) == 0, "a PNG becomes a planet's picture");
	bytes.clear();
	Check(ReadWholeFile(planet, bytes), "which is there");

	uint32_t planetSide = 0;
	char const *planetProblem = bytes.empty() ? "it's empty" : PlanetPicture_Check(&bytes[0], bytes.size(), &planetSide);
	Check(planetProblem == 0 && planetSide == 8, "and the game's own check takes it, at its own size");

	{
		// the picture was 128, 128, 255 everywhere: five bits of red and blue and six of green come within 4 of that
		bool allNear = planetProblem == 0;

		for (uint32_t level = 0; allNear && level < ReliefMap_Levels(8); level++)
		{
			uint32_t const levelSide = ReliefMap_LevelSide(8, level);
			uint32_t const across = ReliefMap_DxtRows(levelSide);

			for (uint32_t y = 0; allNear && y < levelSide; y++)
			{
				for (uint32_t x = 0; allNear && x < levelSide; x++)
				{
					uint32_t rgb[3], alpha;
					Planet_DecodePixel(&bytes[(size_t)PlanetPicture_CopyAt(8, level) + ((size_t)(y / 4) * across + x / 4) * 16], (y % 4) * 4 + x % 4, rgb, &alpha);
					allNear = alpha == 255 && Map_Distance(rgb[0], 128) <= 4 && Map_Distance(rgb[1], 128) <= 2 && Map_Distance(rgb[2], 255) <= 4;
				}
			}
		}

		Check(allNear, "every copy comes back as its colour, within what 16 bits a colour can hold, with alpha 255");
	}

	std::string name = "unchanged";
	Check(Planet_NameFromPath("out/rust-moon.dds", &name) && name == "rust-moon", "the file's own name is the body's picture name: out/rust-moon.dds is rust-moon");
	Check(Planet_NameFromPath("C:\\planets\\gas-giant-2.dds", &name) && name == "gas-giant-2", "after a backslash too");

	std::string const longest(31, 'z');
	Check(Planet_NameFromPath(longest + ".dds", &name) && name == longest, "31 letters are taken");

	char const *const notNames[] = { "Moon.dds", "nul.dds", "com1.dds", "moon.DDS", "moon.png", ".dds", "a.b.dds", "a b.dds", "moon.dds/" };

	for (char const *path : notNames)
	{
		name = "unchanged";
		Check(!Planet_NameFromPath(path, &name) && name == "unchanged", std::string(path) + " isn't a body's picture name, so the game would never look for it");
	}

	Check(!Planet_NameFromPath(std::string(32, 'z') + ".dds", &name), "nor are 32 letters");

	Check(Run({ "toplanet", png, folder + "/Red-Moon.dds" }) == 1 && !ReadWholeFile(folder + "/Red-Moon.dds", bytes), "a file named as no picture name can be is refused, and nothing is written");
	Check(Run({ "toplanet", png, folder + "/nul.dds" }) == 1, "and a name Windows keeps for a device");
	Check(Run({ "toplanet", folder + "/not-there.png", planet }) == 1, "a PNG that isn't there fails");
	Check(Run({ "toplanet", png, planet, "--side", "2048" }) == 1, "a side over 1024 is refused");
	Check(Run({ "toplanet", png, planet, "--side", "nonsense" }) == 1, "and a side that isn't a number");
	Check(Run({ "toplanet", png, planet, "--flip-green" }) == 1, "and an option it doesn't take");

	{
		// a picture twice as wide as it's tall, made square at 16
		PngPicture wide;
		wide.width = 32;
		wide.height = 16;
		wide.rgb.assign((size_t)32 * 16 * 3, 200);
		uint32_t side = 0;
		MapBytes top;
		Check(Words(Planet_MakeTop(wide, 0, &side, &top)) == "it isn't square", "a picture that isn't square is refused as it is");
		Check(Planet_MakeTop(wide, 16, &side, &top) == 0 && side == 16 && top.size() == 16 * 16 * 4 && top[0] == 200 && top[3] == 255, "and made square with a side asked for");
		Check(Words(Planet_MakeTop(wide, 2048, &side, &top)) == "its side is over 1024", "but not over 1024");
		Check(Words(Planet_MakeTop(wide, 24, &side, &top)) == "its side isn't a power of two", "nor at a side that isn't a power of two");
	}

	{
		// the smaller copies are averages: a 4 x 4 of four squares of colour becomes those four, then their average
		MapBytes top((size_t)4 * 4 * 4, 255);
		uint8_t const corners[4][3] = { { 0, 0, 0 }, { 200, 0, 0 }, { 0, 100, 0 }, { 0, 0, 40 } };

		for (uint32_t y = 0; y < 4; y++)
		{
			for (uint32_t x = 0; x < 4; x++)
			{
				memcpy(&top[(y * 4 + x) * 4], corners[(y / 2) * 2 + x / 2], 3);
			}
		}

		std::vector<MapBytes> const copies = Planet_MakeAllCopies(top, 4);
		bool good = copies.size() == 3 && copies[1].size() == 16 && copies[2].size() == 4;

		for (int corner = 0; good && corner < 4; corner++)
		{
			good = memcmp(&copies[1][corner * 4], corners[corner], 3) == 0 && copies[1][corner * 4 + 3] == 255;
		}

		Check(good && copies[2][0] == 50 && copies[2][1] == 25 && copies[2][2] == 10 && copies[2][3] == 255, "each smaller copy is the average of the one above it, rounded");
	}

	{
		// a smooth picture of every colour: each block's colours come back close
		PngPicture smooth;
		smooth.width = smooth.height = 64;

		for (uint32_t y = 0; y < 64; y++)
		{
			for (uint32_t x = 0; x < 64; x++)
			{
				smooth.rgb.push_back((uint8_t)(x * 4));
				smooth.rgb.push_back((uint8_t)(255 - y * 4));
				smooth.rgb.push_back((uint8_t)((x + y) * 2));
			}
		}

		uint32_t side = 0, largestError = 999;
		MapBytes top;
		Planet_MakeTop(smooth, 0, &side, &top);
		std::vector<MapBytes> const copies = Planet_MakeAllCopies(top, side);
		MapBytes const file = Map_MakeDds(copies, side, Planet_EncodeBlock);
		// checked first, on its own line: what's said comes from what it found
		char const *const said = Planet_CheckDds(file, copies, side, &largestError);
		Check(said == 0 && largestError <= 16,
			"a smooth picture of every colour: every pixel of the full-size copy within 16 of its colour (" + (said ? std::string(said) : std::to_string(largestError)) + ")");

		// one colour alone, as 16 bits holds it: back exactly
		PngPicture flat;
		flat.width = flat.height = 4;
		flat.rgb.assign(4 * 4 * 3, 0);

		for (size_t i = 0; i < flat.rgb.size(); i += 3)
		{
			flat.rgb[i] = 0xFF;
			flat.rgb[i + 1] = 0x82;
			flat.rgb[i + 2] = 0x08;
		}

		Planet_MakeTop(flat, 0, &side, &top);
		std::vector<MapBytes> const flatCopies = Planet_MakeAllCopies(top, side);
		Check(Planet_CheckDds(Map_MakeDds(flatCopies, side, Planet_EncodeBlock), flatCopies, side, &largestError) == 0 && largestError == 0, "a colour 16 bits holds exactly comes back exactly");

		// a file the check refuses is refused here too
		MapBytes broken = file;
		broken.pop_back();
		Check(Words(Planet_CheckDds(broken, copies, side, &largestError)) == "it isn't exactly as long as its heading says", "a file the game's check refuses is refused here, with its words");
	}

	printf("A picture of a disc on black (--disc):\n");

	{
		// 256 x 192, black with a little noise (0 to 8, as the black round the pictures tried), a disc of radius 50 at 150, 90 in one colour,
		// and three specks of white in the black
		PngPicture sky;
		sky.width = 256;
		sky.height = 192;
		sky.rgb.assign((size_t)256 * 192 * 3, 0);

		for (uint32_t y = 0; y < 192; y++)
		{
			for (uint32_t x = 0; x < 256; x++)
			{
				uint8_t *pixel = &sky.rgb[((size_t)y * 256 + x) * 3];
				double const dx = x + 0.5 - 150.0, dy = y + 0.5 - 90.0;
				bool const disc = dx * dx + dy * dy <= 50.0 * 50.0;

				pixel[0] = disc ? 200 : (uint8_t)((x * 7 + y * 3) % 9);
				pixel[1] = disc ? 100 : (uint8_t)((x * 5 + y) % 9);
				pixel[2] = disc ? 50 : (uint8_t)((x + y * 11) % 9);
			}
		}

		uint32_t const specks[3][2] = { { 10, 10 }, { 250, 180 }, { 5, 150 } };

		for (auto const &speck : specks)
		{
			memset(&sky.rgb[((size_t)speck[1] * 256 + speck[0]) * 3], 255, 3);
		}

		PngPicture disc;
		Check(Planet_CropToDisc(sky, &disc) == 0 && disc.width == 100 && disc.height == 100, "the disc is found, 100 across, and cut out square: the specks in the black don't count");

		bool const middle = disc.rgb.size() == (size_t)100 * 100 * 3 && disc.rgb[((size_t)50 * 100 + 50) * 3] == 200 && disc.rgb[((size_t)50 * 100 + 50) * 3 + 1] == 100;
		bool const leftEdge = disc.rgb.size() == (size_t)100 * 100 * 3 && disc.rgb[((size_t)50 * 100 + 0) * 3] == 200 && disc.rgb[((size_t)50 * 100 + 99) * 3] == 200;
		bool const corner = disc.rgb.size() == (size_t)100 * 100 * 3 && disc.rgb[0] < 9 && disc.rgb[((size_t)99 * 100 + 99) * 3] < 9;
		Check(middle && leftEdge && corner, "its middle in the middle, its edges at the square's edges, and black in the corners");

		// the same disc half off the picture's left edge: the square goes past it, and what's past it is black
		PngPicture offEdge = sky;

		for (uint32_t y = 0; y < 192; y++)
		{
			for (uint32_t x = 0; x < 256; x++)
			{
				double const dx = x + 0.5 - 20.0, dy = y + 0.5 - 90.0;
				bool const inDisc = dx * dx + dy * dy <= 50.0 * 50.0;
				uint8_t *pixel = &offEdge.rgb[((size_t)y * 256 + x) * 3];
				pixel[0] = inDisc ? 200 : 0;
				pixel[1] = inDisc ? 100 : 0;
				pixel[2] = inDisc ? 50 : 0;
			}
		}

		Check(Planet_CropToDisc(offEdge, &disc) == 0 && disc.width == 100 && disc.height == 100 && disc.rgb[((size_t)50 * 100 + 0) * 3] == 0
			&& disc.rgb[((size_t)50 * 100 + 35) * 3] == 200 && disc.rgb[((size_t)50 * 100 + 99) * 3] == 0,
			"a disc past the picture's edge: the square is as tall as the disc, centred on what shows, black past the edge");

		PngPicture dark = sky;

		for (size_t i = 0; i < dark.rgb.size(); i++)
		{
			dark.rgb[i] = (uint8_t)(i % 17);
		}

		Check(Words(Planet_CropToDisc(dark, &disc)) == "there's no disc in it: nothing is brighter than the black round it", "a picture with nothing over 16 has no disc");

		Check(Planet_SideFor(100) == 128 && Planet_SideFor(952) == 1024 && Planet_SideFor(1024) == 1024 && Planet_SideFor(512) == 512 && Planet_SideFor(3) == 4
			&& Planet_SideFor(2000) == 1024, "the side a cut-out disc is made at: the next power of two up, from 4 to 1024");

		// the whole trip: the picture as a PNG, toplanet --disc, and the game's check
		std::vector<uint8_t> rgba;

		for (size_t i = 0; i < sky.rgb.size(); i += 3)
		{
			rgba.insert(rgba.end(), { sky.rgb[i], sky.rgb[i + 1], sky.rgb[i + 2], 255 });
		}

		std::vector<uint8_t> const skyPng = MakePng(&rgba[0], 256, 192);
		std::string const skyName = folder + "/disc.png";
		std::string const moonName = folder + "/orange-moon.dds";
		Check(WriteWholeFile(skyName, &skyPng[0], skyPng.size()), "the picture as a PNG");
		Check(Run({ "toplanet", skyName, moonName, "--disc" }) == 0, "toplanet --disc makes it");

		bytes.clear();
		uint32_t moonSide = 0;
		Check(ReadWholeFile(moonName, bytes) && !bytes.empty() && PlanetPicture_Check(&bytes[0], bytes.size(), &moonSide) == 0 && moonSide == 128,
			"and the game's check takes it, at 128: the disc's 100, up to the next power of two");

		if (moonSide == 128)
		{
			uint32_t rgb[3], alpha;
			Planet_DecodePixel(&bytes[(size_t)PlanetPicture_CopyAt(128, 0) + ((size_t)(64 / 4) * 32 + 64 / 4) * 16], 0, rgb, &alpha);
			Check(Map_Distance(rgb[0], 200) <= 8 && Map_Distance(rgb[1], 100) <= 8 && Map_Distance(rgb[2], 50) <= 8, "and its middle is the disc's colour");
		}

		Check(Run({ "toplanet", skyName, moonName, "--disc", "--side", "64" }) == 0 && ReadWholeFile(moonName, bytes) && !bytes.empty() && PlanetPicture_Check(&bytes[0], bytes.size(), &moonSide) == 0
			&& moonSide == 64, "--side still says the size");

		remove(skyName.c_str());
		remove(moonName.c_str());
	}

	printf("What it can't do:\n");

	Check(Run({}) == 1, "with nothing asked, it says how to use it, and gives back a failure");
	Check(Run({ "nonsense", "a", "b" }) == 1, "and with something it doesn't know");
	Check(Run({ "topng", folder + "/not-there.rim", png }) == 1, "a picture that isn't there fails");
	Check(Run({ "tomap", folder + "/not-there.png", normalMap }) == 1, "and so does a PNG that isn't there");
	Check(Run({ "tomap", png, folder + "/wall.txt" }) == 1, "a map that isn't named as one is refused");
	Check(Run({ "tomap", png, folder + "/wall_Depth.dds" }) == 1, "and so is a depth map as a .dds, which the game doesn't read");
	Check(Run({ "tomap", png, normalMap, "--nonsense" }) == 1, "and an option it doesn't know");
	Check(Run({ "tomap", png, normalMap, "--side", "nonsense" }) == 1, "and a side that isn't a number");

	printf("Running out of memory:\n");

	char word[] = "rimpng";
	char *argv[] = { word };
	Check(RunWithMemoryCheck(GivesBackSeven, 1, argv) == 7, "what the tool gives back comes through");
	Check(RunWithMemoryCheck(ThrowsOutOfMemory, 1, argv) == 1, "and running out of memory says so and fails, where it used to stop with no word");

	printf("Reading many pictures:\n");

	// A level's limit on its pictures means nothing here, so use it all up, and the tool should still work
	std::vector<uint8_t> const large = PictureOfOneColour(2048, 2048, 1, 2, 3, 1);
	std::string const largeName = folder + "/large.rim";
	Check(WriteWholeFile(largeName, &large[0], large.size()), "a picture as large as there can be");

	RimLoader_NewLevel();

	for (int i = 0; i < 17; i++)
	{
		RimLoader spent;
		spent.Open(largeName);
	}

	Check(RimLoader_BytesThisLevel() == (uint64_t)256 * 1024 * 1024, "uses up a level's allowance");
	Check(Run({ "topng", picture, png }) == 0, "and the tool still reads a picture after that, because its work isn't a level");

	remove(picture.c_str());
	remove(png.c_str());
	remove(normalMap.c_str());
	remove(depthMap.c_str());
	remove(planet.c_str());
	remove(largeName.c_str());
	_rmdir(folder.c_str());

	if (checksFailed)
	{
		printf("%d checks FAILED\n", checksFailed);
		return 1;
	}

	printf("All checks passed\n");
	return 0;
}
