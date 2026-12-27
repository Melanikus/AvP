// The test of finding the custom maps for single player. Written 2026-11-07 by Melanikus for the AvP port. Credit: Melanikus and Bobblen (the
// custom single-player maps follow Bobblen's avp-forever, rewritten).
//
// WHAT IT TESTS
//
// custom_maps.cpp, the game's own file, with real files. The test writes a small avp_rifs/Custom folder beside itself and runs the
// game's code on it. In the folder:
// - two good single-player maps, one plain and one packed the way the game packs its levels;
// - a multiplayer map;
// - a file that isn't a level;
// - a file too short to be one;
// - a file larger than any level;
// - a packed file that claims it unpacks to more than any level;
// - a name that breaks the rule;
// - a folder with a level's name.
// Each must be listed, or left out with the right words in the log, once however often the list is made. The pictures come from a
// stand-in for the game's picture reader, so one can be too big without making a real picture.
// Added 2026-12-12 for the AvP port: a map checked once isn't read again while the game runs, unless its file changed (the Custom maps
// page read every map each time it opened, 1.9 s with a player's 207 maps). The stand-in for the game's file opening counts the maps
// opened. And the page's own way: the maps checked before listed at once, the rest as the checking thread checks them, and the main
// menus' check ahead.
//
// HOW IT RUNS
//
// tests/build.ps1 compiles this with tests/custom_maps_test.args, and the program gives back a non-zero result if any check
// failed. It needs no game files: it makes its own. tests/takeouts/custom_maps_test.json proves each check can fail.

#include <direct.h>
#include <corecrt_io.h> // the C library's file listing. Its usual name, io.h, is also the name of a game header, which comes first
#include <stdio.h>
#include <stdlib.h>

#include <atomic>
#include <chrono>
#include <exception>
#include <map>
#include <new>
#include <string>
#include <thread>
#include <vector>

#include "custom_maps.h"
#include "huffman.hpp"
#include "md5.h"

#include <windows.h>
#include "held_bytes.h" // how much memory the program holds (TestMemoryRunningOut)

// This test is built with the standard library's own bounds checks on (/D_MSVC_STL_HARDENING=1 in tests/custom_maps_test.args). With
// them, looking past the end of the list of maps stops the program at once. Without them, it reads whatever happens to be in memory
// there, and "a number past the end of the list has none" can pass by luck. That's how take-out row 16, which takes out the list's own
// bounds check, went unnoticed on GitHub's machine (#124). So the test refuses to build without the checks, as texture_relief_test does.
#ifdef _WIN32
#if !defined(_MSVC_STL_HARDENING_VECTOR) || !_MSVC_STL_HARDENING_VECTOR
#error "custom_maps_test needs the standard library's bounds checks: build it with /D_MSVC_STL_HARDENING=1"
#endif
#elif !defined(_GLIBCXX_ASSERTIONS)   // on Linux, gcc's own bounds checks (tests/every_test/every_test.h; modified 2026-12-15 for the AvP port)
#error "custom_maps_test needs the standard library's bounds checks: on Linux, build it with -D_GLIBCXX_ASSERTIONS (tests/build-linux.sh does)"
#endif

static int checksFailed = 0;

static void Check(bool good, const std::string &what)
{
	printf("  %s  %s\n", good ? "ok" : "FAILED", what.c_str());

	if (!good)
	{
		checksFailed++;
	}
}

// ---- Stand-ins for the parts of the game custom_maps.cpp uses

char LevelName[MAX_PATH] = "unchanged";
texID_t MISSING_TEXTURE = 0;

static std::vector<std::string> logLines;
static std::string folder; // the test's own game folder, beside the program, ending in a backslash. The test works from inside it.

void LogString(const std::string &line)
{
	logLines.push_back(line);
}

extern "C" void *AllocMem(size_t size)
{
	void *memory = malloc(size);

	if (!memory)
	{
		printf("  FAILED  the test ran out of memory\n");
		exit(1);
	}

	return memory;
}

// ---- A game that runs out of memory at a chosen allocation (added 2026-12-14 for the AvP port; TestMemoryRunningOut)
//
// The program's own operator new, which every vector and string of the game's code asks for room through. While a size is chosen, an
// allocation of that size (or up to 128 bytes more, which the standard library adds to its large ones) is refused with the std::bad_alloc a
// real game short of memory gets, so the failure comes from the reader's own vectors, where the game's memory really runs out. Everything
// else is the plain malloc.
static std::atomic<size_t> noRoomFrom(0);   // the least size refused, 0 for none refused
static std::atomic<bool> noRoomOnce(false); // refuse only the first
static std::atomic<int> noRoomGiven(0);     // how many were refused

static void NoRoomFor(size_t least, bool once)
{
	noRoomGiven = 0;
	noRoomOnce = once;
	noRoomFrom = least;
}

void *operator new(size_t size)
{
	size_t const from = noRoomFrom.load();

	if (from != 0 && size >= from && size <= from + 128)
	{
		if (noRoomOnce)
		{
			noRoomFrom = 0;
		}

		noRoomGiven++;
		throw std::bad_alloc();
	}

	void *const memory = malloc(size ? size : 1);

	if (!memory)
	{
		throw std::bad_alloc();
	}

	return memory;
}

// The one way a block is given back: the standard library's deletes with a size pass the block on to this one, as the language says they do
void operator delete(void *memory) noexcept
{
	free(memory);
}

// How many times the game's code opened a map's file, to check it or to sum it (custom_maps.cpp opens nothing else through avp_fopen).
// Counted so that two threads can count at once.
static std::atomic<int> mapFilesOpened(0);


FILE *avp_fopen(const char *name, const char *mode)
{
	mapFilesOpened++;

	// A slow disk, for the maps named so: the checking thread is still at them when the menus close (TestTheMenusClosing)
	if (std::string(name).find("Slow") != std::string::npos)
	{
		std::this_thread::sleep_for(std::chrono::milliseconds(40));
	}

	return fopen(name, mode);
}

struct Picture
{
	texID_t id;
	uint32_t width, height;
};

static std::map<std::string, Picture> pictures;
static std::map<texID_t, int> releases;

// The same parameters as the game's own (TextureManager.h): a custom map's picture is a single picture, so edgeCell is 0, and unused here
texID_t Tex_CreateFromRIM(const std::string &name, uint32_t edgeCell)
{
	(void)edgeCell;

	std::map<std::string, Picture>::const_iterator found = pictures.find(name);

	return found == pictures.end() ? MISSING_TEXTURE : found->second.id;
}

void Tex_GetDimensions(texID_t id, uint32_t &width, uint32_t &height)
{
	width = height = 0;

	for (std::map<std::string, Picture>::const_iterator p = pictures.begin(); p != pictures.end(); ++p)
	{
		if (p->second.id == id)
		{
			width = p->second.width;
			height = p->second.height;
		}
	}
}

void Tex_Release(texID_t id)
{
	releases[id]++;
}

// Puts a picture where the stand-in picture reader will find it, by name
static void AddPicture(const std::string &name, texID_t id, uint32_t width, uint32_t height)
{
	Picture picture;

	picture.id = id;
	picture.width = width;
	picture.height = height;
	pictures[name] = picture;
}

// ---- Making the folder

typedef std::vector<unsigned char> Bytes;

static void PutNumber(Bytes &out, uint32_t value)
{
	for (int i = 0; i < 4; i++)
	{
		out.push_back((unsigned char)(value >> (8 * i)));
	}
}

static Bytes Chunk(const char *name, const Bytes &body)
{
	Bytes out(name, name + 8);

	PutNumber(out, (uint32_t)(12 + body.size()));
	out.insert(out.end(), body.begin(), body.end());

	return out;
}

// A level file with one generator, which is a multiplayer start or not
static Bytes Level(bool multiplayerStart)
{
	Bytes generator;

	for (int i = 0; i < 4; i++)
	{
		PutNumber(generator, 0);
	}

	PutNumber(generator, 0);
	PutNumber(generator, multiplayerStart ? 0x40000800 : 0x800);
	PutNumber(generator, 0);

	return Chunk("REBINFF2", Chunk("REBENVDT", Chunk("SPECLOBJ", Chunk("AVPGENER", generator))));
}

static void Write(const std::string &name, const void *data, size_t size)
{
	FILE *file = fopen(name.c_str(), "wb");

	if (!file)
	{
		printf("  FAILED  the test couldn't write %s\n", name.c_str());
		exit(1);
	}

	fwrite(data, 1, size, file);
	fclose(file);
}

static void Write(const std::string &name, const Bytes &data)
{
	Write(name, data.data(), data.size());
}

// The level, packed the way the game packs its levels, as one file: the package and what follows it
static Bytes Packed(const Bytes &level)
{
	Bytes copy(level);
	HuffmanPackage *const package = HuffmanCompression(copy.data(), (int)copy.size());
	unsigned char const *const start = (unsigned char const *)package;
	Bytes out(start, start + sizeof(HuffmanPackage) + package->CompressedDataSize);

	free(package);

	return out;
}

static const char *const kFiles[] = { "Ab.rif", "A_b.rif", "Gamma.rif", "Delta.rif", "Short.rif", "Huge.rif", "Bigpack.rif", "a.b.rif",
	"Epsilon.rif", "Zeta.rif", "Eta.rif", "Nomemory.rif", "Nomemory1.rif", "Nomemory2.rif", "Nomemory3.rif", "Nomemory4.rif", "Nomemory5.rif",
	"Nomemory6.rif", "Aaa.rif", "Bee.rif", "Cee.rif", "Dee.rif", "Eee.rif", "Zzz.rif", "A0a.rif", "Omega.rif" };

// The folder is made beside the program, wherever that is (the program's own path is the first thing it's given), and the test
// works from inside it, as the game works from inside its own folder.
static void MakeTheFolder(const char *program)
{
	std::string here = program ? program : "";
	size_t const slash = here.find_last_of("\\/");
	here = (slash == std::string::npos ? std::string(".\\") : here.substr(0, slash + 1)) + "custom_maps_test_files\\";
	folder = here;

	_mkdir(folder.c_str());

	if (_chdir(folder.c_str()) != 0)
	{
		printf("  FAILED  the test can't work from its own folder %s\n", folder.c_str());
		exit(1);
	}

	_mkdir("avp_rifs");
	_mkdir("avp_rifs\\Custom");
	_mkdir("avp_rifs\\Custom\\Dir.rif");

	for (size_t i = 0; i < sizeof(kFiles) / sizeof(kFiles[0]); i++)
	{
		remove((std::string("avp_rifs\\Custom\\") + kFiles[i]).c_str());
	}

	std::string const custom = "avp_rifs\\Custom\\";

	Write(custom + "Ab.rif", Level(false));
	Write(custom + "A_b.rif", Packed(Level(false)));
	Write(custom + "Gamma.rif", Level(true));
	Write(custom + "Delta.rif", "this is not a level file at all", 31);
	Write(custom + "Short.rif", "REBIN", 5);
	Write(custom + "a.b.rif", Level(false));

	// A packed level whose package claims it unpacks to 100 MB
	Bytes bigPack = Packed(Level(false));
	((HuffmanPackage *)bigPack.data())->UncompressedDataSize = 100 << 20;
	Write(custom + "Bigpack.rif", bigPack);

	// A file one byte past the 32 MB a level may be, all zeros: an empty file, made that long
	FILE *const huge = fopen((custom + "Huge.rif").c_str(), "wb");

	if (!huge || _chsize_s(_fileno(huge), (32LL << 20) + 1) != 0)
	{
		printf("  FAILED  the test couldn't make its large file\n");
		exit(1);
	}

	fclose(huge);
}

static bool LogSays(const std::string &what, const std::string &words)
{
	for (size_t i = 0; i < logLines.size(); i++)
	{
		if (logLines[i].find(what) != std::string::npos && logLines[i].find(words) != std::string::npos)
		{
			return true;
		}
	}

	return false;
}

static bool LogMentions(const std::string &what)
{
	return LogSays(what, "");
}

static void TestTheList()
{
	puts("The maps listed for single player:");

	CustomMaps_Find();

	Check(CustomMaps_Count() == 2, "two maps: the plain one and the packed one");
	Check(CustomMaps_Name(0) && std::string(CustomMaps_Name(0)) == "A_b" && CustomMaps_Name(1) && std::string(CustomMaps_Name(1)) == "Ab",
	      "sorted by name, in any case, whatever order Windows finds them in");
	Check(CustomMaps_Name(2) == NULL && CustomMaps_Name(-1) == NULL, "and no name for a number that isn't one of them");

	puts("The files left out, and what the log says:");

	Check(!LogMentions("Gamma"), "a multiplayer map is left out without a word, as it isn't broken");
	Check(LogSays("Delta", "isn't a level file"), "a file that isn't a level is left out, and the log says so");
	Check(LogSays("Short", "too small"), "a file too short to be a level");
	Check(LogSays("Huge", "larger than any level"), "a file larger than any level, which is never read");
	Check(LogSays("Bigpack", "would unpack to more"), "a packed file claiming more than any level, which is never unpacked");
	Check(LogSays("a.b.rif", "breaks the rule"), "a name that breaks the rule");
	Check(!LogMentions("Dir"), "a folder with a level's name is passed over");

	size_t const linesBefore = logLines.size();
	CustomMaps_Find();
	Check(logLines.size() == linesBefore && CustomMaps_Count() == 2, "making the list again says nothing more, and finds the same two");
}

static void TestNamesAndLoading()
{
	puts("A map named, and loaded:");

	Check(CustomMaps_Named("ab", 3) == 1 && CustomMaps_Named("A_B", 4) == 0, "a map is found by its name in any case, as Windows finds the file");
	Check(CustomMaps_Named("Gamma", 6) == -1, "a multiplayer map isn't one of them");
	Check(CustomMaps_Named("..\\Ab", 6) == -1 && CustomMaps_Named("Ab.rif", 7) == -1, "a name that breaks the rule is never one of them");

	Check(CustomMaps_SetLevelToLoad(1) && std::string(LevelName) == "Custom/Ab", "loading one puts Custom/<name> where the game loads from");

	strcpy(LevelName, "unchanged");
	Check(!CustomMaps_SetLevelToLoad(2) && !CustomMaps_SetLevelToLoad(-1) && std::string(LevelName) == "unchanged",
	      "and a number that isn't one of them changes nothing");
}

static void TestSizeAndSum()
{
	puts("A map's size and sum, for comparing with another player's:");

	Bytes const level = Level(false);
	char expected[16];
	unsigned char sum[16];
	unsigned int size = 0;

	md5_buffer((char const *)level.data(), (unsigned int)level.size(), expected);

	Check(CustomMaps_SizeAndSum(1, &size, sum), "a map on the list has them");
	Check(size == level.size(), "its size is the size of its file");
	Check(memcmp(sum, expected, 16) == 0, "and its sum is the MD5 of everything in the file");

	unsigned char packedSum[16];
	unsigned int packedSize = 0;

	Check(CustomMaps_SizeAndSum(0, &packedSize, packedSum) && memcmp(sum, packedSum, 16) != 0, "another file has another sum");

	// Changing the file proves the second answer didn't read it again
	Write("avp_rifs\\Custom\\Ab.rif", "changed", 7);

	Check(CustomMaps_SizeAndSum(1, &size, sum) && size == level.size() && memcmp(sum, expected, 16) == 0, "a map's file is only read once");

	Write("avp_rifs\\Custom\\Ab.rif", level);

	Check(!CustomMaps_SizeAndSum(2, &size, sum), "a number past the end of the list has none");
	Check(!CustomMaps_SizeAndSum(-1, &size, sum), "and nor does a number before it");

	CustomMaps_Find();
	remove("avp_rifs\\Custom\\Ab.rif");

	Check(!CustomMaps_SizeAndSum(1, &size, sum), "a file that has gone since the list was made has none");

	Write("avp_rifs\\Custom\\Ab.rif", level);
	// A fresh list, made with the file as a level should be, so its sum hasn't been tried yet. Then the file grows, as a file can after the
	// list is made, and the first look at it has to read it.
	CustomMaps_Find();

	FILE *const huge = fopen("avp_rifs\\Custom\\Ab.rif", "wb");

	if (!huge || _chsize_s(_fileno(huge), (32LL << 20) + 1) != 0)
	{
		printf("  FAILED  the test couldn't make its large file\n");
		exit(1);
	}

	fclose(huge);

	Check(!CustomMaps_SizeAndSum(1, &size, sum), "and nor does one that has grown past the most a level may be");

	Write("avp_rifs\\Custom\\Ab.rif", level);
	CustomMaps_Find();
}

static void TestPictures()
{
	puts("A map's own picture:");

	AddPicture("avp_rifs/Custom/Ab.rim", 11, 200, 100);
	AddPicture("graphics/Menus/A_b_briefing.rim", 12, 201, 100);

	CustomMaps_Find();

	Check(CustomMaps_Picture(1) == 11, "a picture beside the map is shown, up to 200 by 100");
	Check(CustomMaps_Picture(0) == MISSING_TEXTURE, "one where Bobblen's avp-forever keeps them is looked for too, and one too wide isn't shown");
	Check(releases[12] == 1, "and the one too wide is let go at once");
	Check(LogSays("A_b_briefing.rim", "bigger than 200 by 100"), "and the log says why it isn't shown");
	Check(CustomMaps_Picture(5) == MISSING_TEXTURE, "a number that isn't one of the maps has no picture");

	CustomMaps_ForgetPictures();
	Check(releases[11] == 1 && releases[12] == 1, "forgetting the pictures lets go of each shown one, once");
}

// THE SESSION'S CHECKS (added 2026-12-12 for the AvP port): the Custom maps page read and unpacked every map each time it opened, and stood
// still 1.9 s with a player's 207 maps (measured 2026-12-12). A map checked once isn't read again while the game runs, unless its file
// changed: another size or time of writing.
static void TestTheSessionsChecks()
{
	puts("A map checked once isn't read again while the game runs:");

	CustomMaps_Find();
	mapFilesOpened = 0;
	CustomMaps_Find();

	Check(mapFilesOpened == 0 && CustomMaps_Count() == 2,
	      "making the list again reads no map, and finds the same two (" + std::to_string(mapFilesOpened.load()) + " opened)");

	// Gamma, a multiplayer map, becomes one for single player, packed: another size
	Write("avp_rifs\\Custom\\Gamma.rif", Packed(Level(false)));
	mapFilesOpened = 0;
	CustomMaps_Find();

	Check(mapFilesOpened == 1 && CustomMaps_Count() == 3 && CustomMaps_Named("Gamma", 6) >= 0,
	      "a map whose file changed is read again, alone, and listed as it is now (" + std::to_string(mapFilesOpened.load()) + " opened)");

	Write("avp_rifs\\Custom\\Gamma.rif", Level(true));
	CustomMaps_Find();

	Check(CustomMaps_Count() == 2 && CustomMaps_Named("Gamma", 6) == -1, "and changed back, it's left out again");
}

// A TEST RUN'S MAP WITH MULTIPLAYER STARTS (custom_maps.h). Last of the tests: nothing switches it off again.
static void TestATestRunsMap()
{
	puts("A test run's map with multiplayer starts:");

	CustomMaps_Find();
	int const before = CustomMaps_Count();

	Check(CustomMaps_Named("Gamma", 6) == -1 && !CustomMaps_PlayingATestRunsMap(), "before any test run asks, a multiplayer map isn't listed and none is played");

	Check(!CustomMaps_ATestRunAlsoLists("Gamma", 6, false), "without the -dev word the ask is refused");
	CustomMaps_Find();
	Check(CustomMaps_Count() == before && CustomMaps_Named("Gamma", 6) == -1, "and the list is what it was");

	Check(!CustomMaps_ATestRunAlsoLists("..\\Gamma", 9, true) && !CustomMaps_ATestRunAlsoLists("Gamma.rif", 10, true) && !CustomMaps_ATestRunAlsoLists("", 1, true),
	      "a name that breaks the rule is refused, with the -dev word too");
	CustomMaps_Find();
	Check(CustomMaps_Count() == before && CustomMaps_Named("Gamma", 6) == -1, "and the list is what it was");

	// a second multiplayer map, never named, and a named one that can't be read
	Write("avp_rifs\\Custom\\Omega.rif", Level(true));

	Check(CustomMaps_ATestRunAlsoLists("gamma", 6, true), "with the -dev word and a good name, in any case, the ask is taken");
	mapFilesOpened = 0;
	CustomMaps_Find();

	int const gamma = CustomMaps_Named("Gamma", 6);

	Check(CustomMaps_Count() == before + 1 && gamma >= 0, "the named map is listed with the rest, and nothing else is added");
	Check(CustomMaps_Named("Omega", 6) == -1 && !LogMentions("Omega"), "another multiplayer map, not named, is still left out without a word");
	Check(LogSays("Gamma", "is listed for this test run alone"), "the log says the named map is listed for the test run");
	Check(mapFilesOpened == 1, "only the new file was read: the named map was listed from the check made of it before (" + std::to_string(mapFilesOpened.load()) + " opened)");

	size_t const linesBefore = logLines.size();
	CustomMaps_Find();
	Check(logLines.size() == linesBefore, "and it says so once, however often the list is made");

	Check(CustomMaps_SetLevelToLoad(gamma) && std::string(LevelName) == "Custom/Gamma", "it is started as any listed map is");
	CustomMaps_SetPlaying(true);
	Check(CustomMaps_PlayingATestRunsMap(), "and while it's played the level loader is told it is the test run's map");
	CustomMaps_SetPlaying(false);
	Check(!CustomMaps_PlayingATestRunsMap(), "and not once nothing is played");

	Check(CustomMaps_ATestRunsMapStart() == 0, "where the map started its player: nowhere yet, until the loader says");
	CustomMaps_ATestRunsMapStartedAt(4);
	Check(CustomMaps_ATestRunsMapStart() == 4, "what the loader says is kept for the run's result");
	CustomMaps_ATestRunsMapStartedAt(77);
	Check(CustomMaps_ATestRunsMapStart() == 0, "and a number that is no start is kept as nowhere");

	Check(CustomMaps_SetLevelToLoad(CustomMaps_Named("Ab", 3)), "another map started");
	CustomMaps_SetPlaying(true);
	Check(!CustomMaps_PlayingATestRunsMap(), "is not the test run's map");
	CustomMaps_SetPlaying(false);

	// the named map's file is now one that isn't a level: it is left out like any other, with its line
	static const char notALevel[] = "this is not a level file at all, though a test run named it";

	Write("avp_rifs\\Custom\\Gamma.rif", notALevel, sizeof(notALevel) - 1);
	CustomMaps_Find();
	Check(CustomMaps_Named("Gamma", 6) == -1 && CustomMaps_Count() == before && LogSays("Gamma", "isn't a level file"),
	      "a named map that can't be read is left out like any other, and the log says why");

	Write("avp_rifs\\Custom\\Gamma.rif", Level(true));
	remove("avp_rifs\\Custom\\Omega.rif");
}

// Takes the maps the checking thread has checked, as the page does each frame (here each millisecond), until it's done, for at most
// 10 s: true when the list changed
static bool KeepFindingUntilDone()
{
	bool changed = false;

	for (int frame = 0; frame < 10000 && CustomMaps_StillFinding(); frame++)
	{
		changed = CustomMaps_KeepFinding() || changed;
		std::this_thread::sleep_for(std::chrono::milliseconds(1));
	}

	return CustomMaps_KeepFinding() || changed;
}

// Waits, for at most 10 s, until the game's code has opened this many map files: the checking thread has begun its last map, which a stop
// lets it finish
static void WaitForOpened(int opened)
{
	for (int wait = 0; wait < 10000 && mapFilesOpened < opened; wait++)
	{
		std::this_thread::sleep_for(std::chrono::milliseconds(1));
	}
}

// THE LIST MADE WHILE THE PAGE IS UP (added 2026-12-12 for the AvP port; custom_maps.h): the maps checked before are listed at once, the
// rest join the list as the checking thread checks them, and the main menus check the new ones ahead
static void TestThePageList()
{
	puts("The Custom maps page's list, made while the page is up:");

	CustomMaps_Find();
	mapFilesOpened = 0;
	CustomMaps_StartFinding();

	Check(mapFilesOpened == 0 && CustomMaps_Count() == 2 && !CustomMaps_StillFinding(),
	      "with every map checked before, the whole list is there at once, and no map is read");

	// A new map: listed once the thread has checked it, and the list says it changed
	Write("avp_rifs\\Custom\\Epsilon.rif", Level(false));
	mapFilesOpened = 0;
	CustomMaps_StartFinding();

	bool const changed = KeepFindingUntilDone();

	Check(changed && CustomMaps_Count() == 3 && CustomMaps_Named("Epsilon", 8) == 2 && !CustomMaps_StillFinding(),
	      "a map not checked yet joins the list, in its place by name, once the thread has checked it");
	Check(mapFilesOpened == 1, "and only it is read (" + std::to_string(mapFilesOpened.load()) + " opened)");
	Check(!KeepFindingUntilDone(), "with nothing more to check, the list doesn't change");

	// A Find while the thread checks: it stops the thread after the map it's on, keeps what it checked, and gives the whole list
	Write("avp_rifs\\Custom\\Zeta.rif", Level(false));
	mapFilesOpened = 0;
	CustomMaps_StartFinding();
	CustomMaps_Find();

	Check(CustomMaps_Count() == 4 && CustomMaps_Named("Zeta", 5) >= 0 && !CustomMaps_StillFinding() && mapFilesOpened == 1,
	      "a Find while the thread checks gives the whole list, each map read once (" + std::to_string(mapFilesOpened.load()) + " opened)");

	// Checked ahead, as the main menus come up: the list is left as it is, and the page then has the new map at once
	Write("avp_rifs\\Custom\\Eta.rif", Level(false));
	mapFilesOpened = 0;
	CustomMaps_CheckAhead();

	Check(CustomMaps_Count() == 4, "checking ahead leaves the list as it is");

	WaitForOpened(1);
	CustomMaps_StartFinding();

	Check(CustomMaps_Count() == 5 && CustomMaps_Named("Eta", 4) >= 0 && !CustomMaps_StillFinding() && mapFilesOpened == 1,
	      "and the page lists the map checked ahead at once, read once (" + std::to_string(mapFilesOpened.load()) + " opened)");

	remove("avp_rifs\\Custom\\Epsilon.rif");
	remove("avp_rifs\\Custom\\Zeta.rif");
	remove("avp_rifs\\Custom\\Eta.rif");
	CustomMaps_Find();

	Check(CustomMaps_Count() == 2, "and the maps taken away are gone from the next list");
}

// THE MENUS CLOSING FOR A LEVEL (added 2026-12-12): the thread checking ahead is stopped, and nothing is read while the level plays; the page,
// opened again, checks the rest
static void TestTheMenusClosing()
{
	char const *const slow[] = { "Slow1.rif", "Slow2.rif", "Slow3.rif", "Slow4.rif", "Slow5.rif", "Slow6.rif", "Slow7.rif", "Slow8.rif" };
	int const slowCount = (int)(sizeof(slow) / sizeof(slow[0]));
	int const before = CustomMaps_Count();

	for (int i = 0; i < slowCount; i++)
	{
		Write(std::string("avp_rifs\\Custom\\") + slow[i], Level(false));
	}

	mapFilesOpened = 0;
	CustomMaps_CheckAhead();
	WaitForOpened(1);

	// the menus close for a level, while the thread is at its first map
	CustomMaps_StopChecking();

	int const atTheStart = mapFilesOpened.load();

	std::this_thread::sleep_for(std::chrono::milliseconds(400));

	Check(mapFilesOpened.load() == atTheStart && atTheStart < slowCount && !CustomMaps_StillFinding(),
	      "the menus closing for a level stop the checking: no map is read while the level plays (" + std::to_string(atTheStart) +
	      " opened as it started, " + std::to_string(mapFilesOpened.load()) + " after 0.4 s)");

	CustomMaps_StartFinding();
	KeepFindingUntilDone();

	Check(CustomMaps_Count() == before + slowCount && CustomMaps_Named("Slow8", 6) >= 0 && !CustomMaps_StillFinding(),
	      "and the page, opened after the level, lists them all (" + std::to_string(CustomMaps_Count()) + " listed)");

	for (int i = 0; i < slowCount; i++)
	{
		remove((std::string("avp_rifs\\Custom\\") + slow[i]).c_str());
	}

	CustomMaps_Find();
}

// A GAME SHORT OF MEMORY (added 2026-12-14 for the AvP port): the maps are read at each main-menu start, so a map that can't be read for want of
// memory (a std::bad_alloc from the reader's vectors, up to 96 MB held at once in a 32-bit game) must never end the game there. It ended it
// from the checking thread, where an exception nothing catches ends the program. The map is left out, with a line in the log, and the others
// are listed as they were. And what the reader held when the failure came is let go: the file it had open (a file left open can't be deleted
// or replaced by the one who made the map, while the game runs), and the bytes it had unpacked (up to 32 MB, lost when memory is shortest).
// The failures come from the allocations themselves (NoRoomFor), after the file is open and after the map is unpacked.

static void TestMemoryRunningOut()
{
	puts("A map that can't be read for want of memory:");

	int const before = CustomMaps_Count();

	// No room for the bytes of the file, once it is open, on the game's thread, as CustomMaps_Find reads it. The file is a thousand bytes of
	// nothing: the read never gets as far as looking at them. (the size is the room the reader asks for: the file and its spare bytes)
	Write("avp_rifs\\Custom\\Nomemory.rif", Bytes(1000, 7));
	NoRoomFor(1000 + HUFFMAN_SPARE_BYTES, true);

	bool gotOut = false;

	try
	{
		CustomMaps_Find();
	}
	catch (const std::exception &)
	{
		gotOut = true;
	}

	Check(noRoomGiven == 1, "the failure comes where the test puts it: the room for the open file's bytes");
	Check(!gotOut, "the list made on the game's thread doesn't let the failure out");
	Check(CustomMaps_Count() == before && CustomMaps_Named("Nomemory", 9) == -1, "the map is left out, and the others are listed as they were");
	Check(LogSays("Nomemory", "isn't listed") && LogSays("Nomemory", "memory"), "and the log says it was for want of memory");
	Check(remove("avp_rifs\\Custom\\Nomemory.rif") == 0, "and the file was let go: it can be deleted while the game runs");

	// The same on the checking thread, as the main menus and the page read it: the file is made another size so that it's read again. What
	// the thread is given can't be caught here, only survived: the test ends at the next line if the failure gets out of the thread.
	Write("avp_rifs\\Custom\\Nomemory.rif", Bytes(1500, 7));
	puts("  (the checking thread reads it now; the test ends here if the failure gets out of the thread)");
	fflush(stdout);
	NoRoomFor(1500 + HUFFMAN_SPARE_BYTES, true);
	CustomMaps_StartFinding();
	KeepFindingUntilDone();

	Check(noRoomGiven == 1 && CustomMaps_Count() == before && !CustomMaps_StillFinding(),
	      "the checking thread goes on to its end and hands back the others, the map left out");
	Check(remove("avp_rifs\\Custom\\Nomemory.rif") == 0, "and it let the file go too");

	// No room for the unpacked map to be kept, after it is unpacked: six maps of 8 MB unpacked. What was unpacked must be let go each time,
	// or six of them hold 48 MB for the rest of the game.
	{
		Bytes big(8 << 20);

		for (size_t i = 0; i < big.size(); i++)
		{
			big[i] = (unsigned char)(i & 3);
		}

		Bytes const packed = Packed(big);

		for (int map = 1; map <= 6; map++)
		{
			Write("avp_rifs\\Custom\\Nomemory" + std::to_string(map) + ".rif", packed);
		}
	}

	long long const held = HeldBytes();

	NoRoomFor(8 << 20, false);
	CustomMaps_Find();

	int const refused = noRoomGiven.load();
	long long const grew = HeldBytes() - held;

	NoRoomFor(0, false);

	Check(refused == 6 && CustomMaps_Count() == before, "six maps that can't be unpacked into the room are left out, the others listed as they were");
	Check(grew < (24LL << 20), "and what they unpacked was let go: the program holds " + std::to_string(grew >> 20) + " MB more (48 if each had been lost)");

	// Memory comes back, and a file changed: it's read, and listed
	Write("avp_rifs\\Custom\\Nomemory.rif", Level(false));
	CustomMaps_Find();

	Check(CustomMaps_Count() == before + 1 && CustomMaps_Named("Nomemory", 9) >= 0, "a map whose file changed is read again, and listed once there is memory");

	for (int map = 1; map <= 6; map++)
	{
		remove(("avp_rifs\\Custom\\Nomemory" + std::to_string(map) + ".rif").c_str());
	}

	remove("avp_rifs\\Custom\\Nomemory.rif");
	CustomMaps_Find();

	Check(CustomMaps_Count() == before, "and taken away, they're gone from the next list");
}

// THE PAGE'S CHOICE, KEPT BY NAME (added 2026-12-14): the page holds its choice as a number, and the list is made again each time it opens,
// so a map taken away or added since moves the numbers. The choice must stay the map it was.
static std::string NameAt(int number)
{
	char const *const name = CustomMaps_Name(number);

	return name ? name : "(none)";
}

static void TestTheChoiceKept()
{
	puts("The Custom maps page's choice, kept by the map's name:");

	Write("avp_rifs\\Custom\\Bee.rif", Level(false));
	Write("avp_rifs\\Custom\\Cee.rif", Level(false));
	Write("avp_rifs\\Custom\\Dee.rif", Level(false));
	CustomMaps_Find();

	int const cee = CustomMaps_Named("Cee", 4);

	Check(cee >= 0 && CustomMaps_Count() == 5, "five maps listed, Cee among them");

	// the map before the chosen one is taken away: every number after it moves down
	remove("avp_rifs\\Custom\\Bee.rif");
	int const afterTakingOne = CustomMaps_StartFindingKeeping(cee);

	Check(NameAt(afterTakingOne) == "Cee", "a map before the chosen one taken away: the choice is still Cee (the number named " + NameAt(afterTakingOne) + ")");

	// a new map comes in before it, and isn't checked yet: the list is partial, and the choice is still Cee
	Write("avp_rifs\\Custom\\Aaa.rif", Level(false));
	int const whileChecking = CustomMaps_StartFindingKeeping(afterTakingOne);

	Check(NameAt(whileChecking) == "Cee", "with a new map still being checked, the choice is still Cee (" + NameAt(whileChecking) + ")");

	KeepFindingUntilDone();

	Check(NameAt(CustomMaps_Named("Cee", 4)) == "Cee" && CustomMaps_Count() == 5, "and the new map joins the list when checked");

	// the chosen map itself is taken away
	int const chosenBeforeTakingIt = CustomMaps_Named("Cee", 4);

	remove("avp_rifs\\Custom\\Cee.rif");

	Check(CustomMaps_StartFindingKeeping(chosenBeforeTakingIt) == 0, "the chosen map taken away: the first map is chosen");

	// a number that isn't one of the list the page left
	CustomMaps_Find();

	Check(CustomMaps_StartFindingKeeping(-1) == 0 && CustomMaps_StartFindingKeeping(CustomMaps_Count()) == 0 && CustomMaps_StartFindingKeeping(999) == 0,
	      "a number that isn't one of the list gives the first map");

	remove("avp_rifs\\Custom\\Aaa.rif");
	remove("avp_rifs\\Custom\\Dee.rif");
	CustomMaps_Find();

	Check(CustomMaps_Count() == 2, "and the maps taken away are gone from the next list");
}

// THE PAGE'S CHOICE, KEPT AS A NAME OF ITS OWN (added 2026-12-14): the co-op host page and a saved game's load make the list again
// (CustomMaps_Find) while the page isn't up, so the number the page holds can name another map when it opens again. The page keeps its choice's
// name (CustomMaps_RememberChoice), and the list it opens with is looked in for that name.
static void TestTheChoiceRemembered()
{
	puts("The page's choice, kept as a name while another page makes the list again:");

	Write("avp_rifs\\Custom\\Bee.rif", Level(false));
	Write("avp_rifs\\Custom\\Cee.rif", Level(false));
	Write("avp_rifs\\Custom\\Dee.rif", Level(false));
	CustomMaps_Find();

	int const cee = CustomMaps_Named("Cee", 4);

	Check(cee >= 0 && CustomMaps_Count() == 5, "five maps listed, Cee among them");
	CustomMaps_RememberChoice(cee);

	// the page is left; another page makes the list again, with a map before the chosen one taken away: the page's number now names Dee
	remove("avp_rifs\\Custom\\Bee.rif");
	CustomMaps_Find();

	Check(NameAt(cee) == "Dee", "the list made again by another page puts another map at the page's number (" + NameAt(cee) + ")");
	Check(NameAt(CustomMaps_StartFindingKeeping(cee)) == "Cee", "the page, opened again, has Cee: the name it kept, not the name at its number");

	// a number that isn't one of the list leaves the kept name as it was
	CustomMaps_RememberChoice(-1);
	CustomMaps_RememberChoice(999);

	Check(NameAt(CustomMaps_StartFindingKeeping(0)) == "Cee", "a number that isn't one of the list changes nothing kept");

	// the player moves to Dee, and it is kept
	CustomMaps_RememberChoice(CustomMaps_Named("Dee", 4));

	Check(NameAt(CustomMaps_StartFindingKeeping(0)) == "Dee", "a later choice is the one kept");

	// the kept map is taken away, with the checking done: it is let go, and a map of the same name put back later isn't chosen
	remove("avp_rifs\\Custom\\Dee.rif");

	Check(CustomMaps_StartFindingKeeping(3) == 0 && !CustomMaps_StillFinding(), "the kept map taken away: the first map is chosen");

	Write("avp_rifs\\Custom\\Dee.rif", Level(false));

	Check(NameAt(CustomMaps_StartFindingKeeping(1)) == NameAt(1), "and a map of its name put back later isn't chosen for it: the number given is used");

	remove("avp_rifs\\Custom\\Cee.rif");
	remove("avp_rifs\\Custom\\Dee.rif");
	CustomMaps_Find();

	Check(CustomMaps_Count() == 2, "and the maps taken away are gone from the next list");
}

// THE PLAYER'S MOVE WHILE THE LIST FILLS (added 2026-12-14): a choice made on a list that is not whole yet is kept at once, so the page left
// before its list is whole still reopens on it; and the page's own first row, taken for want of the kept map on the list, is never a choice.
static void TestTheChoiceMovedWhileFilling()
{
	puts("The page's choice made while its list is still filling:");

	Write("avp_rifs\\Custom\\Bee.rif", Level(false));
	Write("avp_rifs\\Custom\\Cee.rif", Level(false));
	Write("avp_rifs\\Custom\\Dee.rif", Level(false));
	CustomMaps_Find();
	CustomMaps_RememberChoice(CustomMaps_Named("Ab", 3));

	// a new map not checked yet: the page opens on a list that isn't whole, on the kept map
	Write("avp_rifs\\Custom\\Eee.rif", Level(false));

	int const opened = CustomMaps_StartFindingKeeping(0);

	Check(NameAt(opened) == "Ab" && CustomMaps_StillFinding(), "the page opens on the kept map, with its list still filling (" + NameAt(opened) + ")");

	// the player moves the slider to Dee, and leaves before the list is whole; another page makes the list again, with Bee taken away
	CustomMaps_ChoiceIs(CustomMaps_Named("Dee", 4));
	CustomMaps_StopChecking();
	remove("avp_rifs\\Custom\\Bee.rif");
	CustomMaps_Find();

	Check(NameAt(CustomMaps_StartFindingKeeping(0)) == "Dee", "the choice made while the list filled is the one the page reopens on");

	// a kept map whose file changed since is not on the list at open (it is being checked again), and a new map sorts before every other
	Write("avp_rifs\\Custom\\Zzz.rif", Level(false));
	CustomMaps_Find();
	CustomMaps_RememberChoice(CustomMaps_Named("Zzz", 4));
	Write("avp_rifs\\Custom\\Zzz.rif", Packed(Level(false)));
	Write("avp_rifs\\Custom\\A0a.rif", Level(false));

	int const first = CustomMaps_StartFindingKeeping(0);

	Check(first == 0 && NameAt(0) != "Zzz" && CustomMaps_StillFinding(), "a kept map not on the list yet: the page takes its first row (" + NameAt(first) + ")");

	CustomMaps_ChoiceIs(first);
	KeepFindingUntilDone();

	// the list changed under the page: the map it held is further down, and it says it put that number there itself
	int const held = CustomMaps_Named("A_b", 4);

	Check(held > 0 && NameAt(0) == "A0a", "the new map joined first, and the first row moved down (" + NameAt(0) + ", then " + NameAt(held) + ")");

	CustomMaps_PlaceGiven(held);
	CustomMaps_ChoiceIs(held);

	Check(NameAt(CustomMaps_StartFindingKeeping(0)) == "Zzz", "the page's own first row was not taken for a choice: it reopens on the kept map");

	remove("avp_rifs\\Custom\\Cee.rif");
	remove("avp_rifs\\Custom\\Dee.rif");
	remove("avp_rifs\\Custom\\Eee.rif");
	remove("avp_rifs\\Custom\\Zzz.rif");
	remove("avp_rifs\\Custom\\A0a.rif");
	CustomMaps_Find();

	Check(CustomMaps_Count() == 2, "and the maps taken away are gone from the next list");
}

int main(int argc, char **argv)
{
	HeldBytes_Start(); // first, before any thread starts (held_bytes.h)

	(void)argc;

	MakeTheFolder(argv[0]);

	TestTheList();
	TestNamesAndLoading();
	TestSizeAndSum();
	TestPictures();
	TestTheSessionsChecks();
	TestThePageList();
	TestTheMenusClosing();
	TestMemoryRunningOut();
	TestTheChoiceKept();
	TestTheChoiceRemembered();
	TestTheChoiceMovedWhileFilling();
	TestATestRunsMap();

	Check(!CustomMaps_Playing(), "nothing is being played until a map is started");
	CustomMaps_SetPlaying(true);
	Check(CustomMaps_Playing(), "and then a custom map is");

	// The large file is 32 MB, so nothing is left behind
	for (size_t i = 0; i < sizeof(kFiles) / sizeof(kFiles[0]); i++)
	{
		remove((std::string("avp_rifs\\Custom\\") + kFiles[i]).c_str());
	}

	puts(checksFailed ? "SOME CHECKS FAILED" : "All checks passed");
	return checksFailed ? 1 : 0;
}
