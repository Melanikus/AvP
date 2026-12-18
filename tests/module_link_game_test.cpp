// The Link with AVP test: a Debug build of the game reads module.aaa, the level editor's module links, as the file from outside that it
// is. Written 2026-12-06 for the AvP port.
//
// WHAT IT TESTS
//
// The level editor's Module Linking > Misc > Link with AVP lets a level's module links be tried in the game while it runs. The editor writes
// avp_rifs/module.aaa, and a Debug build of the game, once Shift and F7 have been pressed, reads it every frame and puts its links in place
// (LoadModuleData, avpx/game/levels/module_link_game.cpp). Whoever wrote it, module.aaa comes from outside the game, so nothing in it may be
// trusted. These checks give the game module.aaa files, right and wrong, and look at what it does with each:
// - a right file links the module it names to the modules it names, and changes nothing else. Its first link branches to the second.
//   Each new link's flags, direction and angle are 0, as the level loader makes them. A second right file branches from its first link
//   to place 2, the end of its list of 2, and that branch lands on the end. A file for another level changes nothing.
// - a wrong file changes no module at all, fires no assert, says on the screen why it was refused, and is deleted, so it isn't read again
//   next frame. The wrong files:
//   - a link to an object that isn't a module, or to an index number no object has;
//   - a module whose object isn't a module, or whose index number no object has;
//   - a count of links that runs past the end of the file, one below 0, one so big that the size of its list wraps round, and one
//     longer than the level's list of modules;
//   - a link that branches back, to its own place or below 0, or past the end of its list: the level's own lists are held to forward
//     branches, as far as the end (chunk_object.cpp, VModule_Array_Chunk);
//   - a file shorter than its name, and files that end part of the way through a module's numbers and through a link's.
// - a file read while the game runs without -keeprif changes nothing either, the screen says why, and it is left for a game that runs
//   with -keeprif. In that run the modules' lists are memory AllocMem didn't give out, as the level's pool's is, so freeing one shows.
// - the level loader makes every module's list from AllocateMem when a Debug build runs with -keeprif, as new links free the old list,
//   and a Release build keeps a module with no links of its own in the level's pool, as it always did. That is read from its source,
//   projload.cpp, as a Debug build compiles it; no # line (an #else, an #elif) may stand between the #if debug and that choice.
// The right file and the file for another level are the controls: the code from before this fix passed both.
//
// HOW IT RUNS
//
// Each file is tried in a run of its own. This program starts itself again for each one, in a folder of its own, and reads what that run
// gives back. A run that stops, as the code from before this fix did on some of the wrong files, fails that file only.
//
// Each run builds the same level in memory: 3 modules, whose objects have the index numbers 0, 1 and 2, an object that isn't a module (3),
// and no object numbered 4. The modules are laid out as the game lays them out once a level is loaded (projload.cpp, copy_rif_data), and
// each starts with a list of links of its own, so any change to it shows.
//
// The memory the code asks for (AllocMem) comes from this test, with 16 marked bytes on each side of each block, so a write past either
// end of a list shows, and so does giving back memory AllocMem didn't give out. New memory is filled with 0xAB, as memory nobody has
// written to would be.
//
// Its .args build the code as the Debug build does: AVP_DEBUG_VERSION, which turns the game's asserts on, and no NDEBUG, which leaves the
// C library's on. The game's asserts call GlobalAssertFired, which counts them here, says which it was, and lets the code go on.

#include <direct.h>
#include <process.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "3dc.h"
#include "mem3dc.h"
#include "module.h"
#include "chunk_load.hpp"
#include "mishchnk.hpp"
#include "chunk_object.hpp"
#include "fail.h"

extern void LoadModuleData();

// WHAT THE CODE TAKES FROM THE REST OF THE GAME. The level, its modules and the camera are set up by each run (RunOneFile, below).
RIFFHANDLE env_rif = INVALID_RIFFHANDLE;
SCENEMODULE MainScene;
VIEWDESCRIPTORBLOCK *Global_VDB_Ptr = 0;
BOOL KeepMainRifFile = TRUE;   // the game's -keeprif; one run is without it

static std::string onScreen;

void NewOnScreenMessage(char *messagePtr)
{
	onScreen = messagePtr ? messagePtr : "";
	printf("    (on the screen: %s)\n", onScreen.c_str());
}

// Files are opened as the game opens them, in the folder this run is in
HANDLE avp_CreateFile(const char *name, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES security, DWORD disposition, DWORD flags, HANDLE copyFrom)
{
	return CreateFileA(name, access, share, security, disposition, flags, copyFrom);
}

DWORD avp_GetFileAttributes(const char *name)
{
	return GetFileAttributesA(name);
}

void avp_MessageBox(const char *message, int)
{
	puts(message);
}

void avp_exit(int code)
{
	exit(code);
}

void LogErrorStringC(const char *)
{
}

void Sound_ForgetAddressesInside(const void *, size_t)
{
}

// THE ASSERTS' COUNT. In this build, an assert of the game's that fails calls one of these, and exit is ExitFired (ourasert.h).
static int assertsFired = 0;

int GlobalAssertFired(char *file, int line, char *condition)
{
	assertsFired++;
	printf("    (a Debug build of the game stops here: %s, at line %d of %s)\n", condition, line, file);
	return 0;
}

int LocalAssertFired(char *file, int line, char *condition)
{
	return GlobalAssertFired(file, line, condition);
}

void ExitFired(char *file, int line, int code)
{
	printf("    (the game would stop here, with code %d, at line %d of %s)\n", code, line, file);
	(exit)(code);
}

// The Debug build's lists stop the game through fail when they're misused, and its memory code waits for a key before it stops
[[noreturn]] void fail(const char *format, ...)
{
	printf("    (the game would stop here: %s)\n", format);
	(exit)(EXIT_FAILURE);
}

void WaitForReturn()
{
}

int textprint(const char *, ...)
{
	return 0;
}

// THE MEMORY (above): each block has GuardBytes marked bytes before it and after it, and every block given out and not yet given back is
// kept in a list, so that each block's marks can be checked at the end.
static size_t const GuardBytes = 16;
static unsigned char const GuardByte = 0xFD;
static unsigned char const NewByte = 0xAB;

struct Block
{
	unsigned char *start;
	size_t size;
};

static std::vector<Block> &LiveBlocks()
{
	static std::vector<Block> blocks;
	return blocks;
}

static int marksBroken = 0;

static bool MarksWhole(Block const &block)
{
	for (size_t i = 0; i < GuardBytes; i++)
	{
		if (block.start[i] != GuardByte || block.start[GuardBytes + block.size + i] != GuardByte)
		{
			return false;
		}
	}

	return true;
}

void *AllocMem(size_t size)
{
	if (size > (size_t)-1 - 2 * GuardBytes)
	{
		puts("    (the game would stop here: there isn't that much memory)");
		(exit)(3);
	}

	unsigned char *const start = (unsigned char *)malloc(size + 2 * GuardBytes);

	if (!start)
	{
		puts("    (the game would stop here: there isn't that much memory)");
		(exit)(3);
	}

	memset(start, GuardByte, GuardBytes);
	memset(start + GuardBytes, NewByte, size);
	memset(start + GuardBytes + size, GuardByte, GuardBytes);

	Block const block = { start, size };
	LiveBlocks().push_back(block);
	return start + GuardBytes;
}

void DeallocMem(void *pointer)
{
	if (!pointer)
	{
		return;
	}

	unsigned char *const start = (unsigned char *)pointer - GuardBytes;
	std::vector<Block> &blocks = LiveBlocks();

	for (size_t i = 0; i < blocks.size(); i++)
	{
		if (blocks[i].start == start)
		{
			if (!MarksWhole(blocks[i]))
			{
				marksBroken++;
			}

			blocks.erase(blocks.begin() + i);
			free(start);
			return;
		}
	}

	// not a block this gave out: given back twice, or never asked for
	marksBroken++;
}

void *ReallocMem(void *pointer, size_t size)
{
	void *const moved = AllocMem(size);

	if (pointer)
	{
		unsigned char *const start = (unsigned char *)pointer - GuardBytes;
		std::vector<Block> const &blocks = LiveBlocks();

		for (size_t i = 0; i < blocks.size(); i++)
		{
			if (blocks[i].start == start)
			{
				memcpy(moved, pointer, blocks[i].size < size ? blocks[i].size : size);
				break;
			}
		}

		DeallocMem(pointer);
	}

	return moved;
}

void *AllocArrayMem(size_t count, size_t size)
{
	if (size && count > (size_t)-1 / size)
	{
		puts("    (the game would stop here: there isn't that much memory)");
		(exit)(3);
	}

	return AllocMem(count * size);
}

void StopGameIfNewFails(void)
{
}

// How many blocks have had a mark written over, those given back and those still out
static int MarksBroken()
{
	int broken = marksBroken;
	std::vector<Block> const &blocks = LiveBlocks();

	for (size_t i = 0; i < blocks.size(); i++)
	{
		if (!MarksWhole(blocks[i]))
		{
			broken++;
		}
	}

	return broken;
}

static int checksFailed = 0;

static void Check(bool passed, std::string const &what)
{
	printf("  %s  %s\n", passed ? "ok    " : "FAILED", what.c_str());

	if (!passed)
	{
		checksFailed++;
	}
}

// THE FILES
//
// module.aaa as the level editor writes it (its src/host/module_link_avp.h): the level's file name in 60 bytes, then for each module with
// links its object's index number and how many links it has, then for each link the linked object's index number and its branch number.
// Every number is 4 bytes.
static size_t const NameBytes = 60;
static char const LevelName[] = "avp_rifs/Linked.rif";

struct OneFile
{
	char const *what;
	char const *level;
	std::vector<int32_t> numbers;
	size_t partNumberBytes;   // bytes of one more number, at the end, when the file stops part of the way through it
	bool rightFile;           // the right file: module 0 linked to 1 and to 2, the first link branching to the second (place 1)
	bool otherLevel;          // a file for another level, which changes nothing and says nothing
	bool withoutKeepRif;      // read while the game runs without -keeprif, so the lists come from the level's pool (false unless given)
	size_t cutTo;             // when not 0, the file holds only its first cutTo bytes (0 unless given)
	bool branchToEnd;         // the right file's links, the first branching to place 2, the end of the list (false unless given)
};

// (count + 1) * sizeof(VMODULE), with this count, is 2^31 times a size that is even, so a whole number of times 2^32: in 32 bits it is 0
static int32_t const CountThatWraps = 0x7FFFFFFF;

static std::vector<OneFile> TheFiles()
{
	std::vector<OneFile> files;
	files.push_back({ "the right file: module 0 linked to modules 1 and 2", LevelName, { 0, 2, 1, 1, 2, 0 }, 0, true, false });
	files.push_back({ "a file for another level", "avp_rifs/Other.rif", { 0, 1, 1, 0 }, 0, false, true });
	files.push_back({ "a link to an object that isn't a module (3)", LevelName, { 0, 2, 1, 0, 3, 0 }, 0, false, false });
	files.push_back({ "a link to an index number no object has (4)", LevelName, { 0, 1, 4, 0 }, 0, false, false });
	files.push_back({ "a module whose object isn't a module (3)", LevelName, { 3, 1, 0, 0 }, 0, false, false });
	files.push_back({ "a module whose index number no object has (4)", LevelName, { 4, 1, 0, 0 }, 0, false, false });
	files.push_back({ "a count of 3 links, in a file that holds 1", LevelName, { 0, 3, 1, 0 }, 0, false, false });
	files.push_back({ "a count of 5 links, more than the level's list of 4 modules", LevelName, { 0, 5, 0, 0, 1, 0, 2, 0, 0, 0, 1, 0 }, 0,
		false, false });
	files.push_back({ "a right file whose first link branches to place 2, the end of its list", LevelName, { 0, 2, 1, 2, 2, 0 }, 0, false,
		false, false, 0, true });
	files.push_back({ "a link that branches back, to its own place (1)", LevelName, { 0, 2, 1, 0, 2, 1 }, 0, false, false });
	files.push_back({ "a link that branches to place -1, below 0", LevelName, { 0, 2, 1, -1, 2, 0 }, 0, false, false });
	files.push_back({ "a link that branches to place 3, one past the end of its list of 2", LevelName, { 0, 2, 1, 3, 2, 0 }, 0, false, false });
	files.push_back({ "a link that branches to place 7, past the end of its list of 2", LevelName, { 0, 2, 1, 7, 2, 0 }, 0, false, false });
	files.push_back({ "a count of links below 0", LevelName, { 0, -1 }, 0, false, false });
	files.push_back({ "a count of links so big that the size of its list wraps round", LevelName, { 0, CountThatWraps, 1, 0 }, 0, false, false });
	files.push_back({ "a file that ends 2 bytes into a link", LevelName, { 0, 1, 1 }, 2, false, false });
	files.push_back({ "a file that ends 2 bytes into a module", LevelName, { 0, 0 }, 2, false, false });
	files.push_back({ "a file of 30 bytes, shorter than its name", LevelName, {}, 0, false, false, false, 30 });
	files.push_back({ "the right file, read while the game runs without -keeprif", LevelName, { 0, 2, 1, 1, 2, 0 }, 0, false, false, true });
	return files;
}

static void WriteTheFile(OneFile const &file, char const *path)
{
	std::vector<unsigned char> bytes(NameBytes, 0);
	memcpy(&bytes[0], file.level, strlen(file.level));

	for (size_t i = 0; i < file.numbers.size(); i++)
	{
		unsigned char number[4];
		memcpy(number, &file.numbers[i], 4);
		bytes.insert(bytes.end(), number, number + 4);
	}

	bytes.insert(bytes.end(), file.partNumberBytes, 0);

	if (file.cutTo)
	{
		bytes.resize(file.cutTo);
	}

	FILE *out = fopen(path, "wb");

	if (out)
	{
		fwrite(&bytes[0], 1, bytes.size(), out);
		fclose(out);
	}
}

static long FileBytes(char const *path)
{
	FILE *in = fopen(path, "rb");

	if (!in)
	{
		return -1;
	}

	fseek(in, 0, SEEK_END);
	long const bytes = ftell(in);
	fclose(in);
	return bytes;
}

// THE LEVEL
static int const ModuleCount = 3;
static MODULE modules[ModuleCount + 3];
static MODULE *moduleList[ModuleCount + 2];
static VMODULE *ownLinks[ModuleCount];
static VMODULE poolLinks[ModuleCount][2];
static int const OwnName = 77;

// Writes one object's chunk: an RBOBJECT holding an OBJHEAD1 of 60 bytes of fixed data, with the index number at byte 48, and a 4-byte name.
// Gives back how many bytes it takes.
static size_t PutObject(char *where, int indexNumber)
{
	int const headerBytes = 12 + 60 + 4;
	int const objectBytes = 12 + headerBytes;

	memset(where, 0, objectBytes);
	memcpy(where, "RBOBJECT", 8);
	memcpy(where + 8, &objectBytes, 4);
	memcpy(where + 12, "OBJHEAD1", 8);
	memcpy(where + 20, &headerBytes, 4);
	memcpy(where + 24 + 48, &indexNumber, 4);
	where[24 + 60] = 'O';
	where[24 + 61] = (char)('0' + indexNumber);
	return objectBytes;
}

// The modules as the game lays them out once a level is loaded: the infinite module first, then an end, then the level's modules, then an
// end; and the list of them points at the infinite module, then at each of the level's, and ends with 0. The object with index number n is
// module n (its program_object_index), which is in the list at n + 1 and in the modules at n + 2. Each module's list of links is from
// AllocMem, as the loader makes it with -keeprif; without -keeprif the level's pool gives it, and here that is memory of this test's own.
static void SetUpModules(bool fromPool)
{
	memset(modules, 0, sizeof(modules));
	modules[0].m_type = mtype_module;
	modules[0].m_flags = m_flag_infinite;
	modules[1].m_type = mtype_term;
	modules[ModuleCount + 2].m_type = mtype_term;
	moduleList[0] = &modules[0];

	for (int i = 0; i < ModuleCount; i++)
	{
		MODULE &module = modules[i + 2];
		module.m_type = mtype_module;

		// its own links: one, to itself, named 77 + n, and the end
		VMODULE *const links = fromPool ? poolLinks[i] : (VMODULE *)AllocMem(2 * sizeof(VMODULE));
		memset(links, 0, 2 * sizeof(VMODULE));
		links[0].vmod_type = vmtype_vmodule;
		*(int *)links[0].vmod_name = OwnName + i;
		links[0].vmod_mref.mref_ptr = &module;
		links[1].vmod_type = vmtype_term;
		module.m_vmptr = links;
		ownLinks[i] = links;
		moduleList[i + 1] = &module;
	}

	moduleList[ModuleCount + 1] = 0;
	MainScene.sm_module = modules;
	MainScene.sm_marray = moduleList;
}

static bool KeepsItsOwnLinks(int i)
{
	VMODULE const *const links = modules[i + 2].m_vmptr;
	return links == ownLinks[i] && links[0].vmod_type == vmtype_vmodule && *(int const *)links[0].vmod_name == OwnName + i &&
		links[0].vmod_mref.mref_ptr == &modules[i + 2] && links[1].vmod_type == vmtype_term;
}

// One of the game's source files, from the repository this test is in (/FC in its settings makes __FILE__ its whole path). Empty if it
// can't be read.
static std::string ReadSourceFile(char const *name)
{
	std::string const path = __FILE__;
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

// The text with every // comment, every line that starts with # (#if debug, #endif), and every space, tab and line end taken out: what a
// Debug build compiles, when the # lines it reads are #if debug
static std::string Squeezed(std::string const &text)
{
	std::string squeezed;
	bool inComment = false;
	bool lineStart = true;

	for (size_t i = 0; i < text.size(); i++)
	{
		char const c = text[i];

		if (inComment)
		{
			inComment = c != '\n';
		}
		else if ((c == '/' && i + 1 < text.size() && text[i + 1] == '/') || (c == '#' && lineStart))
		{
			inComment = true;
		}
		else if (c != ' ' && c != '\t' && c != '\r' && c != '\n')
		{
			squeezed += c;
		}

		lineStart = c == '\n' || (lineStart && (c == ' ' || c == '\t' || c == '\r'));
	}

	return squeezed;
}

// Whether a line of the text starts with # (spaces and tabs before it allowed): an #else, an #elif, an #if, an #endif, any of them
static bool HasHashLine(std::string const &text)
{
	bool lineStart = true;

	for (char const c : text)
	{
		if (lineStart && c == '#')
		{
			return true;
		}

		lineStart = c == '\n' || (lineStart && (c == ' ' || c == '\t' || c == '\r'));
	}

	return false;
}

// The level loader (projload.cpp, copy_rif_data) makes each module's list of links from the level's pool or from AllocateMem. With -keeprif
// every one must be from AllocateMem, as Link with AVP frees a list to replace it. So each list it makes from the pool must be the else of
// an if(KeepMainRifFile) whose one line makes the list from AllocateMem.
static void LoaderListsAreOwnMemory()
{
	std::string const loader = ReadSourceFile("avpx/game/levels/projload.cpp");
	char const *const fromPool = "MainScene.sm_module[i].m_vmptr = (VMODULE *)PoolAllocateMem(";
	std::string const ownFirst = Squeezed("if(KeepMainRifFile) { MainScene.sm_module[i].m_vmptr = (VMODULE *)AllocateMem(");
	std::string const ownLast = Squeezed("); } else {");
	int found = 0;
	int notKept = 0;

	for (std::string::size_type at = loader.find(fromPool); at != std::string::npos; at = loader.find(fromPool, at + 1))
	{
		found++;
		std::string::size_type const keep = loader.rfind("if(KeepMainRifFile)", at);
		std::string const before = keep == std::string::npos ? "" : Squeezed(loader.substr(keep, at - keep));
		bool const kept = before.size() > ownFirst.size() + ownLast.size() && before.compare(0, ownFirst.size(), ownFirst) == 0 &&
			before.compare(before.size() - ownLast.size(), ownLast.size(), ownLast) == 0 &&
			before.find(';') == before.size() - ownLast.size() + 1;

		if (!kept)
		{
			notKept++;
		}
	}

	Check(found > 0 && notKept == 0, "  with -keeprif, each of its " + std::to_string(found) + " lists from the pool is made from AllocateMem instead (" +
		std::to_string(notKept) + " aren't)");

	// A Release build has no Link with AVP, and nothing in it frees a list from AllocateMem when the level ends, so the choice for a
	// module with no links of its own is inside #if debug: Release keeps that list in the pool, as it always did. No # line may stand
	// between the #if debug and the choice: an #else there would give the choice to Release and the pool back to Debug.
	std::string::size_type const own = loader.find("MainScene.sm_module[i].m_vmptr = (VMODULE *)AllocateMem(sizeof(VMODULE) * (2));");
	std::string::size_type const opened = own == std::string::npos ? own : loader.rfind("#if debug", own);
	std::string::size_type const openedEnd = opened == std::string::npos ? opened : loader.find('\n', opened);
	bool const inside = openedEnd != std::string::npos && openedEnd < own && !HasHashLine(loader.substr(openedEnd, own - openedEnd));
	Check(inside, "  a Release build keeps a module with no links of its own in the pool: the AllocateMem choice for it is inside #if debug, "
		"with no # line between them");
}

// One file, in this run: the level is built, the file read as a Debug game reads it, and what it did checked
static int RunOneFile(int which, char const *folder)
{
	if (_chdir(folder) != 0)
	{
		printf("  FAILED  this run can't go into its folder %s\n", folder);
		return 1;
	}

	OneFile const file = TheFiles()[which];
	printf("%s:\n", file.what);

	File_Chunk *const level = new File_Chunk();
	Parent_File = level;
	level->filename = new char[sizeof(LevelName)];
	memcpy(level->filename, LevelName, sizeof(LevelName));

	alignas(int) static char objectBytes[128];
	bool objectsMade = true;

	for (int n = 0; n < 4; n++)
	{
		PutObject(objectBytes, n);
		Object_Chunk *const object = (Object_Chunk *)level->DynCreate(objectBytes);
		objectsMade = objectsMade && object && !object->r_u_miscellaneous() && object->object_data.index_num == n;

		if (object)
		{
			object->program_object_index = n < ModuleCount ? n : -1;
		}
	}

	if (!objectsMade || level->error_code != 0)
	{
		printf("  FAILED  this run couldn't build its level\n");
		return 1;
	}

	_RifHandle handle;
	handle.fc = level;
	env_rif = &handle;

	KeepMainRifFile = file.withoutKeepRif ? FALSE : TRUE;
	SetUpModules(file.withoutKeepRif);

	static VIEWDESCRIPTORBLOCK view;
	view.VDB_World.vx = 1000;
	view.VDB_World.vy = 2000;
	view.VDB_World.vz = 3000;
	Global_VDB_Ptr = &view;

	LoadModuleData();

	Check(assertsFired == 0, "  no assert fires");
	Check(MarksBroken() == 0, "  nothing is written past either end of a list, and only memory AllocMem gave out is given back");

	if (file.withoutKeepRif)
	{
		Check(FileBytes("avp_rifs/module.aaa") > 0, "  module.aaa is left as it is, for a game that runs with -keeprif");
	}
	else
	{
		Check(FileBytes("avp_rifs/module.aaa") < 0, "  module.aaa is deleted, so it isn't read again");
	}

	Check(FileBytes("avp_rifs/module.bbb") == 48, "  module.bbb holds the game's camera, 48 bytes, for the editor");
	Check(modules[0].m_vmptr == 0 && modules[1].m_vmptr == 0 && modules[ModuleCount + 2].m_vmptr == 0,
		"  the infinite module and the two ends are given no links");
	Check(KeepsItsOwnLinks(1) && KeepsItsOwnLinks(2), "  modules 1 and 2 keep their own links");

	if (file.rightFile || file.branchToEnd)
	{
		VMODULE const *const links = modules[2].m_vmptr;
		bool const linked = links && links != ownLinks[0] && links[0].vmod_type == vmtype_vmodule && links[1].vmod_type == vmtype_vmodule &&
			links[2].vmod_type == vmtype_term && links[0].vmod_mref.mref_ptr == &modules[3] && links[1].vmod_mref.mref_ptr == &modules[4];
		Check(linked, "  module 0 is linked to modules 1 and 2, and to nothing else");

		// new memory here is 0xAB, so a part nobody set shows
		bool zeroed = linked;

		for (int n = 0; n < 2 && zeroed; n++)
		{
			zeroed = links[n].vmod_flags == 0 && links[n].vmod_angle == 0 && links[n].vmod_dir.vx == 0 && links[n].vmod_dir.vy == 0 &&
				links[n].vmod_dir.vz == 0;
		}

		Check(zeroed, "  each new link's flags, direction and angle are 0, as the level loader makes them");

		if (file.rightFile)
		{
			Check(linked && links[0].vmod_instr == vmodi_bra_vc && links[0].vmod_data.vmodidata_ptr == &links[1] && links[1].vmod_instr == vmodi_null,
				"  the first link branches, to the second, and the second doesn't");
		}
		else
		{
			Check(linked && links[0].vmod_instr == vmodi_bra_vc && links[0].vmod_data.vmodidata_ptr == &links[2] && links[1].vmod_instr == vmodi_null,
				"  the branch to place 2 lands on the end of the list");
		}

		Check(onScreen.empty(), "  nothing is said on the screen");
	}
	else
	{
		Check(KeepsItsOwnLinks(0), "  module 0 keeps its own links");

		if (file.otherLevel)
		{
			Check(onScreen.empty(), "  nothing is said on the screen");
		}
		else
		{
			Check(!onScreen.empty(), "  the screen says why the file was refused");
		}
	}

	return checksFailed ? 1 : 0;
}

int main(int argc, char **argv)
{
	if (argc == 4 && strcmp(argv[1], "--file") == 0)
	{
		// written as it goes, so that a run that stops has said all it got to
		setvbuf(stdout, 0, _IONBF, 0);
		return RunOneFile(atoi(argv[2]), argv[3]);
	}

	puts("The Link with AVP test");

	char program[MAX_PATH];
	char temp[MAX_PATH];

	if (!GetModuleFileNameA(0, program, sizeof(program)) || !GetTempPathA(sizeof(temp), temp))
	{
		puts("  FAILED  this program can't find itself, or a folder for its files");
		return 1;
	}

	std::string const top = std::string(temp) + "module_link_game_test_" + std::to_string(GetCurrentProcessId());
	_mkdir(top.c_str());

	std::vector<OneFile> const files = TheFiles();
	int failed = 0;

	for (size_t i = 0; i < files.size(); i++)
	{
		std::string const folder = top + "\\" + std::to_string(i);
		std::string const rifs = folder + "\\avp_rifs";
		std::string const aaa = rifs + "\\module.aaa";
		std::string const bbb = rifs + "\\module.bbb";
		_mkdir(folder.c_str());
		_mkdir(rifs.c_str());
		WriteTheFile(files[i], aaa.c_str());

		std::string const number = std::to_string(i);
		fflush(stdout);
		intptr_t const result = _spawnl(_P_WAIT, program, program, "--file", number.c_str(), folder.c_str(), (char *)0);

		if (result != 0)
		{
			failed++;

			if (result != 1)
			{
				printf("  FAILED  the run for %s stopped, with code 0x%08X\n", files[i].what, (unsigned)result);
			}
		}

		DeleteFileA(aaa.c_str());
		DeleteFileA(bbb.c_str());
		_rmdir(rifs.c_str());
		_rmdir(folder.c_str());
	}

	_rmdir(top.c_str());
	printf("%d files, %d failed\n", (int)files.size(), failed);

	puts("the level loader, read from projload.cpp:");
	LoaderListsAreOwnMemory();
	return (failed || checksFailed) ? 1 : 0;
}
