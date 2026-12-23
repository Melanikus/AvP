// The custom maps you can play in single player: see custom_maps.h. Written 2026-11-07 by Melanikus for the AvP port. Credit: Melanikus and
// Bobblen (the custom single-player maps follow Bobblen's avp-forever, rewritten).
// Modified 2026-11-08 by Melanikus for the AvP port:
//   the largest file listed is the largest the level loader reads, one number for both (level_file_sum.h)
// Modified 2026-12-23 for the AvP port:
//   a test run started with the -dev word may name one map with multiplayer starts, which is then listed too (custom_maps.h, A TEST RUN'S MAP
//   WITH MULTIPLAYER STARTS; CustomMaps_ATestRunAlsoLists, ListTheMap)
// Modified 2026-12-14 for the AvP port:
//   the page's choice is kept by the map's name, not its number, as the list is made again (CustomMaps_StartFindingKeeping, CustomMaps_RememberChoice,
//   and the player's move of the slider while the list still fills: CustomMaps_ChoiceIs)
//   a map the game has no memory to read is left out, with a line in the log, and never ends the game: the maps are read at each main-menu
//   start now, on a thread of their own, where a failure nothing catches ends the program (CheckTheMap, CustomMapsChecker::Run); and the
//   file and the unpacked bytes the reader held are let go however it ends, a failure for want of memory included (ReadLevel)
// Modified 2026-12-12 for the AvP port:
//   a map checked once isn't read again while the game runs, unless its file changed (its size or time of writing); and the Custom maps
//   page's list is made while the page is up, the maps not checked yet on a thread of their own (custom_maps.h, THE LIST MADE WHILE THE PAGE
//   IS UP). Opening the page stood still for 1.9 s with 207 maps before, each time

#include "3dc.h"
#include "custom_maps.h"
#include "custom_map_name.h"
#include "level_file_sum.h"
#include "level_kind.h"
#include "test_run_start.h"   // kTestRunStarted...: where a test run's map started its player
#include "huffman.hpp"
#include "utilities.h"
#include "logstring.h"
#include "md5.h"

#include <corecrt_io.h> // the C library's file listing. Its usual name, io.h, is also the name of a game header, which comes first
#include <stdio.h>

#include <algorithm>
#include <atomic>
#include <map>
#include <memory>
#include <mutex>
#include <new>
#include <string>
#include <system_error>
#include <thread>
#include <vector>

extern char LevelName[MAX_PATH];
extern texID_t MISSING_TEXTURE;

// The largest custom level file that's read, and the largest it may unpack to. The largest stock level is 2.6 MB packed and 5.1 MB
// unpacked (Vaults, measured 2026-11-07), so these leave plenty of room for a real map and none for a file made to fill memory.
// Both are the level loader's own (level_file_sum.h, A PACKED LEVEL IS HELD TO THE SAME SIZES UNPACKED), so a map is never listed
// that the loader would refuse for its size. Modified 2026-12-06 for the AvP port: the unpacked limit was 64 MB of its own, and the
// loader had none.
static const long long kCustomMapMostFileBytes = kLevelFileMostBytes;
static const int kCustomMapMostLevelBytes = (int)kLevelFileMostBytes;

// The largest picture shown with a map. It goes between the page's title and its rows, which leaves room for this much
static const uint32_t kCustomMapPictureMostWide = 200;
static const uint32_t kCustomMapPictureMostHigh = 100;

static const int kCustomMapSumBytes = 16;

// The list has a name for each map. The names are kept, never the files' own names, so nothing found in the folder is used unchecked.
struct CustomMapEntry
{
	char name[kCustomMapNameMost + 1];
	texID_t picture;
	bool pictureTried;

	// The size of its file and its sum, once something has asked for them
	bool sumTried;
	bool sumIsGood;
	unsigned int fileBytes;
	unsigned char sum[kCustomMapSumBytes];
};

static std::vector<CustomMapEntry> customMaps;
static bool playingACustomMap = false;
static char playingName[kCustomMapNameMost + 1] = { 0 };   // CustomMaps_PlayingName: the one CustomMaps_SetLevelToLoad last started

// Each thing is said once, so a map that's broken stays one line in the log however often the menu opens
static std::vector<std::string> mapsAlreadySaidLeftOut;

static void SayOnce(std::string const &line)
{
	if (std::find(mapsAlreadySaidLeftOut.begin(), mapsAlreadySaidLeftOut.end(), line) == mapsAlreadySaidLeftOut.end())
	{
		mapsAlreadySaidLeftOut.push_back(line);
		LogString(line);
	}
}

static void SayLeftOut(const char *fileName, const char *why)
{
	SayOnce(std::string("custom maps: ") + fileName + " isn't listed for single player: " + why);
}

static const char *RefusalWords(LevelKindRefusal why)
{
	switch (why)
	{
		case kLevelRefusedTooShort: return "it's shorter than a level file's heading";
		case kLevelRefusedNotALevel: return "it isn't a level file";
		case kLevelRefusedWrongSize: return "its heading gives the wrong size";
		case kLevelRefusedChunkTooSmall: return "a part of it is smaller than its own heading";
		case kLevelRefusedChunkPastTheEnd: return "a part of it goes on past the end";
		case kLevelRefusedNoEnvironment: return "it holds no level";
		case kLevelRefusedShortGenerator: return "a generator in it is too short";
		default: return "it can't be read";
	}
}

// Reads the whole level file at path into level, unpacked. why is told what's wrong when it gives back false.
//
// Everything held here is let go on every way out, a std::bad_alloc included (CheckTheMap catches it, and the game goes on): the file by a
// guard that closes it, the unpacked bytes by a guard that frees them. A file left open stays open for the rest of the run of the game, and
// whoever made the map can't delete or replace it; bytes left unpacked are up to 32 MB lost when memory is shortest.
static bool ReadLevel(const std::string &path, std::vector<unsigned char> &level, const char **why)
{
	std::unique_ptr<FILE, int (*)(FILE *)> file(avp_fopen(path.c_str(), "rb"), &fclose);

	if (!file)
	{
		*why = "it can't be opened";
		return false;
	}

	// Its size, from the end. A size the C library can't give is -1, which is refused with the files too small.
	long long size = -1;

	if (_fseeki64(file.get(), 0, SEEK_END) == 0)
	{
		size = _ftelli64(file.get());
	}

	if (size < 12 || size > kCustomMapMostFileBytes || _fseeki64(file.get(), 0, SEEK_SET) != 0)
	{
		*why = size > kCustomMapMostFileBytes ? "it's larger than any level the game can use" : "it's too small to be a level";
		return false;
	}

	// Zeros after what's read, as the game's own level loader has (huffman.hpp)
	std::vector<unsigned char> bytes((size_t)size + HUFFMAN_SPARE_BYTES, 0);
	bool const good = fread(bytes.data(), 1, (size_t)size, file.get()) == (size_t)size;

	file.reset();   // closed as soon as it's read, before the level is unpacked

	if (!good)
	{
		*why = "it can't be read to the end";
		return false;
	}

	int const fileBytes = (int)size;

	if (memcmp(bytes.data(), COMPRESSED_RIF_IDENTIFIER, 8) == 0)
	{
		if ((size_t)fileBytes < sizeof(HuffmanPackage))
		{
			*why = "it's too short to be a packed level";
			return false;
		}

		HuffmanPackage const *const package = (HuffmanPackage const *)bytes.data();

		if (package->UncompressedDataSize < 12 || package->UncompressedDataSize > kCustomMapMostLevelBytes)
		{
			*why = "it would unpack to more than any level the game can use";
			return false;
		}

		// The checked unpacker knows the file's size, and refuses a package that doesn't add up
		std::unique_ptr<char, void (*)(void *)> const unpacked(HuffmanDecompressChecked(package, fileBytes), &free);

		if (!unpacked)
		{
			*why = "it can't be unpacked";
			return false;
		}

		level.assign((unsigned char *)unpacked.get(), (unsigned char *)unpacked.get() + package->UncompressedDataSize);
	}
	else
	{
		bytes.resize((size_t)fileBytes);
		level.swap(bytes);
	}

	return true;
}

static bool ByName(const CustomMapEntry &a, const CustomMapEntry &b)
{
	return _stricmp(a.name, b.name) < 0;
}

// ---- THE SESSION'S CHECKS, AND THE LIST MADE WHILE THE PAGE IS UP (added 2026-12-12 for the AvP port; custom_maps.h says why)
//
// WHO TOUCHES WHAT. The checking thread only ever touches its own list of files to check (filled before it starts, and never touched by the
// game's thread while it runs) and the checks it hands back, under a lock that's held only to add one or to take them all. It reads and checks
// each file with CheckTheMap, the same code CustomMaps_Find runs, which touches nothing but the check it's given (the unpacker keeps no table
// between two unpackings: huffman.cpp). It never writes the log, the list or a picture: the game's thread does that, as it takes the checks.
//
//      game's thread                                      the checking thread
//      -------------                                      -------------------
//      StartFinding: looks in the folder; the maps
//      checked before go on the list; the rest -- starts --> reads and checks each, one at a time
//      KeepFinding, each frame: takes the checks  <-------- hands each check back, under the lock
//      made since, says the ones left out, puts the            |
//      ones for single player on the list                     says it's done, last
//
//      CheckAhead, as the main menus come up: the same thread for the maps not checked yet, with no list made; StartFinding
//      or Find takes its checks
//
//      a new StartFinding or Find, the main menus closing (StopChecking), or the game's end: asks it to stop after the map it's on,
//      and waits for it
//
// IF NO THREAD CAN BE STARTED, the maps are checked there and then, as CustomMaps_Find does.

// One .rif file found in the folder, and what checking it found
struct CustomMapCheck
{
	char name[kCustomMapNameMost + 1];   // its name, checked against the rule (custom_map_name.h)
	long long fileBytes;                 // its size and its time of writing, as the folder's listing gave them: the same name, size and time
	__time64_t written;                  // are taken for the same file
	LevelKind kind;                      // what it is, once checked
	const char *why;                     // why it's left out, when it can't be used: words that never change, never a copy
};

// Reads one map and tells what it is. Touches nothing but the check it's given, so it can run on the checking thread.
//
// A GAME SHORT OF MEMORY (added 2026-12-14). A map is held whole while it's read, and a packed one twice: up to 96 MB at once in a 32-bit game.
// When that room can't be had, the vectors give a std::bad_alloc. The maps are read at each main-menu start, on the checking thread, and an
// exception nothing catches there ends the whole game. So it's caught here, and the map is left out like any map that can't be read, with one
// line in the log. That holds for this run of the game: the check is kept (THE SESSION'S CHECKS), and the next run reads the map again.
static void CheckTheMap(CustomMapCheck *check)
{
	check->kind = kLevelKindUnreadable;
	check->why = "";

	try
	{
		std::vector<unsigned char> level;
		const char *why = "";

		if (!ReadLevel(std::string("avp_rifs/Custom/") + check->name + ".rif", level, &why))
		{
			check->why = why;
			return;
		}

		LevelKindRefusal refusal = kLevelRefusedNot;

		check->kind = LevelKind_Of(level.data(), level.size(), &refusal);
		check->why = check->kind == kLevelKindUnreadable ? RefusalWords(refusal) : "";
	}
	catch (const std::bad_alloc &)
	{
		check->kind = kLevelKindUnreadable;
		check->why = "there wasn't memory to read it (the next run of the game reads it again)";
	}
}

// The folder's .rif files, each with its checked name, its size and its time of writing. A file whose name breaks the rule is said, and left out.
static std::vector<CustomMapCheck> LookInTheFolder(void)
{
	std::vector<CustomMapCheck> files;
	struct __finddata64_t found;
	intptr_t const search = _findfirst64("avp_rifs/Custom/*.rif", &found);

	if (search == -1)
	{
		return files;
	}

	do
	{
		if (found.attrib & (_A_SUBDIR | _A_SYSTEM | _A_HIDDEN))
		{
			continue;
		}

		CustomMapCheck file;

		// The file name ends within its own room in the found data, as the C library promises, and is checked against the rule anyway
		if (!CustomMapName_FromFileName(found.name, sizeof(found.name), file.name, sizeof(file.name)))
		{
			found.name[sizeof(found.name) - 1] = 0;
			SayLeftOut(found.name, "its name breaks the rule for a map's name (see custom_map_name.h)");
			continue;
		}

		file.fileBytes = found.size;
		file.written = found.time_write;
		file.kind = kLevelKindUnreadable;
		file.why = "";
		files.push_back(file);
	}
	while (_findnext64(search, &found) == 0);

	_findclose(search);

	return files;
}

// THE SESSION'S CHECKS: each map checked while the game runs, by its name in capitals (Windows takes Map.rif and map.rif for one file). Only
// the game's thread touches them. Never written to a file: a new run of the game checks every map again.
static std::map<std::string, CustomMapCheck> checksThisSession;

static std::string SessionKey(const char *name)
{
	std::string key(name);

	for (size_t i = 0; i < key.size(); i++)
	{
		key[i] = CustomMapName_Upper(key[i]);
	}

	return key;
}

// Fills in what the file was found to be, when it was checked before in this run of the game and hasn't changed since (the same size and
// time of writing). False for one never checked, or changed.
static bool CheckedBefore(CustomMapCheck *file)
{
	const auto found = checksThisSession.find(SessionKey(file->name));   // const first (CODING-STANDARD.md rule 1): Snyk Code reads this form

	if (found == checksThisSession.end() || found->second.fileBytes != file->fileBytes || found->second.written != file->written)
	{
		return false;
	}

	file->kind = found->second.kind;
	file->why = found->second.why;

	return true;
}

static void KeepTheCheck(const CustomMapCheck &check)
{
	checksThisSession[SessionKey(check.name)] = check;
}

// A TEST RUN'S MAP WITH MULTIPLAYER STARTS (custom_maps.h): its name, which passed the rule, or nothing for none. Only the game's thread touches it.
static char testRunsMap[kCustomMapNameMost + 1] = { 0 };

bool CustomMaps_ATestRunAlsoLists(const char *name, size_t room, bool devWordGiven)
{
	if (!devWordGiven || !CustomMapName_IsSafe(name, room))
	{
		return false;
	}

	// a name that passed the rule is at most kCustomMapNameMost letters, so it fits with its end
	strncpy(testRunsMap, name, kCustomMapNameMost);
	testRunsMap[kCustomMapNameMost] = 0;

	return true;
}

// In any case, because Windows takes Map.rif and map.rif for the same file
static bool IsTheTestRunsMap(const char *name)
{
	return testRunsMap[0] != 0 && _stricmp(testRunsMap, name) == 0;
}

bool CustomMaps_PlayingATestRunsMap(void)
{
	return playingACustomMap && IsTheTestRunsMap(playingName);
}

static int testRunsMapStarted = kTestRunStartedNowhereYet;

void CustomMaps_ATestRunsMapStartedAt(int started)
{
	testRunsMapStarted = started >= kTestRunStartedAtItsOwn && started <= kTestRunStartedAtNone ? started : kTestRunStartedNowhereYet;
}

int CustomMaps_ATestRunsMapStart(void)
{
	return testRunsMapStarted;
}

// A checked map goes on the list when it's made for single player. One that can't be used is said in the log, once however often it's checked.
static void ListTheMap(const CustomMapCheck &check)
{
	if (check.kind == kLevelKindUnreadable)
	{
		SayLeftOut(check.name, check.why);
		return;
	}

	if (check.kind == kLevelKindMultiplayer)
	{
		if (!IsTheTestRunsMap(check.name))
		{
			return; // a multiplayer map, which is listed where multiplayer maps are, and isn't worth a line here
		}

		// the one map a test run named: listed, and said, so no log of such a run reads as a player's list
		SayOnce(std::string("custom maps: ") + check.name + " has multiplayer starts, and is listed for this test run alone (mapstarts=any)");
	}

	CustomMapEntry entry;

	memcpy(entry.name, check.name, sizeof(entry.name));
	entry.picture = MISSING_TEXTURE;
	entry.pictureTried = false;
	entry.sumTried = false;
	entry.sumIsGood = false;
	customMaps.push_back(entry);
}

// THE CHECKING THREAD, and everything it touches, in one: at the game's end its going stops the thread, and waits for it, before any of its
// parts are let go.
class CustomMapsChecker
{
public:
	CustomMapsChecker() : stop(false), done(false) {}

	~CustomMapsChecker()
	{
		Stop();
	}

	// Starts checking these files on a thread of its own, after stopping one that's running. False when no thread can be had: nothing is checked
	bool Start(const std::vector<CustomMapCheck> &files)
	{
		Stop();
		toCheck = files;
		done.store(false, std::memory_order_release);

		try
		{
			thread = std::thread(&CustomMapsChecker::Run, this);
			return true;
		}
		catch (const std::system_error &)
		{
			toCheck.clear();
			done.store(true, std::memory_order_release);
			return false;
		}
	}

	// Asks the thread to stop after the map it's checking, and waits for it to end. Its checks wait to be taken. Safe at any time, as often as wanted.
	void Stop()
	{
		stop.store(true, std::memory_order_release);

		if (thread.joinable())
		{
			thread.join();
		}

		stop.store(false, std::memory_order_release);
		toCheck.clear();
	}

	// The checks made since the last time, in the order they were made
	std::vector<CustomMapCheck> TakeTheChecks()
	{
		std::vector<CustomMapCheck> taken;
		std::lock_guard<std::mutex> hold(lock);

		taken.swap(checked);

		return taken;
	}

	// Whether the thread is still checking
	bool Running() const
	{
		return thread.joinable() && !done.load(std::memory_order_acquire);
	}

	// Whether the thread is still checking, or has checks not taken yet
	bool Busy()
	{
		if (Running())
		{
			return true;
		}

		std::lock_guard<std::mutex> hold(lock);

		return !checked.empty();
	}

private:
	void Run()
	{
		// Nothing may get out of this function: an exception that leaves a thread ends the game. CheckTheMap catches the failure a map's own
		// reading can meet. The other place that asks for memory here is the list of checks handed back: if it can't grow, the thread stops
		// where it is, and the maps it hadn't checked are checked the next time a list is made.
		try
		{
			for (size_t i = 0; i < toCheck.size() && !stop.load(std::memory_order_acquire); i++)
			{
				CustomMapCheck check = toCheck[i];

				CheckTheMap(&check);

				std::lock_guard<std::mutex> hold(lock);

				checked.push_back(check);
			}
		}
		catch (const std::bad_alloc &)
		{
		}

		// Last of all, so that every check is handed back before the game's thread can see it's done
		done.store(true, std::memory_order_release);
	}

	std::vector<CustomMapCheck> toCheck;   // the thread's own while it runs
	std::vector<CustomMapCheck> checked;   // handed back, under the lock
	std::mutex lock;
	std::thread thread;
	std::atomic<bool> stop;
	std::atomic<bool> done;
};

static CustomMapsChecker checker;

// Stops the checking thread, and keeps what it checked for the session. None of it goes on the list: the list is made again after this.
static void StopChecking(void)
{
	checker.Stop();

	std::vector<CustomMapCheck> const taken = checker.TakeTheChecks();

	for (size_t i = 0; i < taken.size(); i++)
	{
		KeepTheCheck(taken[i]);
	}
}

void CustomMaps_Find(void)
{
	StopChecking();
	CustomMaps_ForgetPictures();
	customMaps.clear();

	std::vector<CustomMapCheck> files = LookInTheFolder();

	for (size_t i = 0; i < files.size(); i++)
	{
		if (!CheckedBefore(&files[i]))
		{
			CheckTheMap(&files[i]);
			KeepTheCheck(files[i]);
		}

		ListTheMap(files[i]);
	}

	std::sort(customMaps.begin(), customMaps.end(), ByName);
}

void CustomMaps_StartFinding(void)
{
	StopChecking();
	CustomMaps_ForgetPictures();
	customMaps.clear();

	std::vector<CustomMapCheck> files = LookInTheFolder();
	std::vector<CustomMapCheck> toCheck;

	for (size_t i = 0; i < files.size(); i++)
	{
		if (CheckedBefore(&files[i]))
		{
			ListTheMap(files[i]);
		}
		else
		{
			toCheck.push_back(files[i]);
		}
	}

	// No thread to be had: they're checked here, as CustomMaps_Find does
	if (!toCheck.empty() && !checker.Start(toCheck))
	{
		for (size_t i = 0; i < toCheck.size(); i++)
		{
			CheckTheMap(&toCheck[i]);
			KeepTheCheck(toCheck[i]);
			ListTheMap(toCheck[i]);
		}
	}

	std::sort(customMaps.begin(), customMaps.end(), ByName);
}

// THE PAGE'S CHOICE, by name, kept here apart from every list (CustomMaps_RememberChoice); empty for none. Only the game's thread touches it.
static std::string chosenMap;

// The number the page was last given, or said it put on its slider itself: -1 for none. A number the slider holds that isn't this is the player's
// (CustomMaps_ChoiceIs)
static int placeGiven = -1;

void CustomMaps_RememberChoice(int which)
{
	char const *const name = CustomMaps_Name(which);

	if (name && chosenMap != name)
	{
		chosenMap = name;
	}
}

int CustomMaps_StartFindingKeeping(int chosen)
{
	// The chosen map's name: the one the page kept; only for want of one, the name at the number in the list as it stands, which another page may
	// have made again since the page was left (StartFinding makes it again here)
	if (chosenMap.empty())
	{
		char const *const left = CustomMaps_Name(chosen);
		chosenMap = left ? left : "";
	}

	std::string const name = chosenMap;

	CustomMaps_StartFinding();

	int const place = name.empty() ? -1 : CustomMaps_Named(name.c_str(), name.size() + 1);

	// A map not on the list once every map is checked is gone, and is let go; while maps are still being checked it may only be one of them
	if (place < 0 && !CustomMaps_StillFinding())
	{
		chosenMap.clear();
	}

	placeGiven = place >= 0 ? place : 0;

	return placeGiven;
}

void CustomMaps_PlaceGiven(int number)
{
	placeGiven = number;
}

void CustomMaps_ChoiceIs(int number)
{
	if (number == placeGiven)
	{
		return;
	}

	placeGiven = number;
	CustomMaps_RememberChoice(number);
}

bool CustomMaps_KeepFinding(void)
{
	std::vector<CustomMapCheck> const taken = checker.TakeTheChecks();
	size_t const listed = customMaps.size();

	for (size_t i = 0; i < taken.size(); i++)
	{
		KeepTheCheck(taken[i]);
		ListTheMap(taken[i]);
	}

	if (customMaps.size() == listed)
	{
		return false;
	}

	std::sort(customMaps.begin(), customMaps.end(), ByName);

	return true;
}

bool CustomMaps_StillFinding(void)
{
	return checker.Busy();
}

void CustomMaps_CheckAhead(void)
{
	if (checker.Running())
	{
		return;
	}

	StopChecking();

	std::vector<CustomMapCheck> files = LookInTheFolder();
	std::vector<CustomMapCheck> toCheck;

	for (size_t i = 0; i < files.size(); i++)
	{
		if (!CheckedBefore(&files[i]))
		{
			toCheck.push_back(files[i]);
		}
	}

	// No thread to be had: none is checked ahead, and the page checks them as it opens
	if (!toCheck.empty())
	{
		checker.Start(toCheck);
	}
}

void CustomMaps_StopChecking(void)
{
	StopChecking();
}

// Reads the whole file a piece at a time, and stops at the most a level may be: a file can have grown since the list was made.
static bool SumTheFile(const char *name, unsigned int *fileBytes, unsigned char *sum)
{
	FILE *const file = avp_fopen((std::string("avp_rifs/Custom/") + name + ".rif").c_str(), "rb");

	if (!file)
	{
		return false;
	}

	std::vector<unsigned char> piece(64 * 1024);
	struct MD5Context context;
	long long total = 0;
	size_t got;

	MD5Init(&context);

	while (total <= kCustomMapMostFileBytes && (got = fread(piece.data(), 1, piece.size(), file)) > 0)
	{
		MD5Update(&context, piece.data(), (unsigned int)got);
		total += (long long)got;
	}

	bool const readItAll = !ferror(file) && total <= kCustomMapMostFileBytes;

	fclose(file);
	MD5Final(sum, &context);
	*fileBytes = (unsigned int)total;

	return readItAll;
}

bool CustomMaps_SizeAndSum(int which, unsigned int *fileBytes, unsigned char sum[kCustomMapSumBytes])
{
	if (which < 0 || which >= (int)customMaps.size())
	{
		return false;
	}

	CustomMapEntry &entry = customMaps[which];

	// Only once for each map, so a host changing its mind over and over costs a joiner nothing more
	if (!entry.sumTried)
	{
		entry.sumTried = true;
		entry.sumIsGood = SumTheFile(entry.name, &entry.fileBytes, entry.sum);
	}

	if (!entry.sumIsGood)
	{
		return false;
	}

	*fileBytes = entry.fileBytes;
	memcpy(sum, entry.sum, sizeof(entry.sum));

	return true;
}

int CustomMaps_Count(void)
{
	return (int)customMaps.size();
}

const char *CustomMaps_Name(int which)
{
	if (which < 0 || which >= (int)customMaps.size())
	{
		return NULL;
	}

	return customMaps[which].name;
}

int CustomMaps_Named(const char *name, size_t room)
{
	if (!CustomMapName_IsSafe(name, room))
	{
		return -1;
	}

	// In any case, because Windows takes Map.rif and map.rif for the same file
	for (size_t i = 0; i < customMaps.size(); i++)
	{
		if (_stricmp(customMaps[i].name, name) == 0)
		{
			return (int)i;
		}
	}

	return -1;
}

bool CustomMaps_SetLevelToLoad(int which)
{
	const char *const name = CustomMaps_Name(which);

	if (!name)
	{
		return false;
	}

	// The name is at most 39 letters, so "Custom/" and it always fit LevelName's 260 bytes
	_snprintf(LevelName, MAX_PATH - 1, "Custom/%s", name);
	LevelName[MAX_PATH - 1] = 0;

	// and kept, for a save made on it to name it (CustomMaps_PlayingName); the list's names all passed the rule, so it fits
	strncpy(playingName, name, kCustomMapNameMost);
	playingName[kCustomMapNameMost] = 0;

	return true;
}

texID_t CustomMaps_Picture(int which)
{
	if (which < 0 || which >= (int)customMaps.size())
	{
		return MISSING_TEXTURE;
	}

	CustomMapEntry &entry = customMaps[which];

	if (!entry.pictureTried)
	{
		entry.pictureTried = true;

		// Beside the map first, then where Bobblen's avp-forever keeps a map's briefing picture. A picture that isn't there is
		// nothing to say; one that's there and can't be read is said by the picture reader.
		std::string const places[2] = {
			std::string("avp_rifs/Custom/") + entry.name + ".rim",
			std::string("graphics/Menus/") + entry.name + "_briefing.rim",
		};

		for (size_t p = 0; p < 2 && entry.picture == MISSING_TEXTURE; p++)
		{
			entry.picture = Tex_CreateFromRIM(places[p]);

			// The menu draws a picture at its own size, so a bigger one would cover the rows
			uint32_t width = 0, height = 0;

			if (entry.picture != MISSING_TEXTURE)
			{
				Tex_GetDimensions(entry.picture, width, height);

				if (width > kCustomMapPictureMostWide || height > kCustomMapPictureMostHigh)
				{
					SayOnce("custom maps: " + places[p] + " is bigger than 200 by 100, so it isn't shown. The map is still listed.");
					Tex_Release(entry.picture);
					entry.picture = MISSING_TEXTURE;
				}
			}
		}
	}

	return entry.picture;
}

void CustomMaps_ForgetPictures(void)
{
	for (size_t i = 0; i < customMaps.size(); i++)
	{
		if (customMaps[i].pictureTried && customMaps[i].picture != MISSING_TEXTURE)
		{
			Tex_Release(customMaps[i].picture);
		}

		customMaps[i].picture = MISSING_TEXTURE;
		customMaps[i].pictureTried = false;
	}
}

void CustomMaps_SetPlaying(bool playing)
{
	playingACustomMap = playing;

	// nothing played: no name kept, so a custom map played with others later (started without SetLevelToLoad) never takes this one's
	if (!playing)
	{
		playingName[0] = 0;
	}
}

bool CustomMaps_Playing(void)
{
	return playingACustomMap;
}

const char *CustomMaps_PlayingName(void)
{
	return playingACustomMap ? playingName : "";
}
