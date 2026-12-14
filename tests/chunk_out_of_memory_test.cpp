// The out-of-memory test of the level loader: when the computer has no memory left part way through loading a level, the loader
// gives back everything it took, so the next load works as if nothing had happened.
// Written 2026-12-12 for the AvP port.
//
// WHY
//
// When the computer has no memory left to give, "new" doesn't give back nothing: it throws (std::bad_alloc), and the code that asked
// stops right there, on its way out to whoever catches it. The level editor catches it, says the level couldn't be opened, and goes on
// running, so a load that stops part way through has to leave nothing behind: anything it held and didn't give back stays held for as
// long as the program runs.
//
// WHAT IT TESTS
//
// Every block of memory in this program comes from the test's own "new" (below), which counts the blocks out and can refuse one.
//
// 1. The count of chunks being made comes back down (chunk.cpp, Chunk_With_Children::DynCreate). Each chunk is made inside its parent's
//    making, and the loader counts how many are being made inside each other, so a file can't nest them deep enough to run the program
//    out of stack: past 64, a chunk is kept as plain bytes and the file is refused. Here a version chunk (RIFVERIN) is made 1000 times,
//    each time with the block for the chunk itself refused, so every making ends with a throw. Then one more is made with memory to
//    spare: it has to be made as a version chunk, and the file not refused. (Until 2026-12-12 each throw left the count one higher for
//    good, so after 64 of them every chunk of every later file was kept as plain bytes and every file refused, until the program
//    started again.) Once the file is let go, every block it took has been given back.
// 2. A load that runs out of memory part way through leaves its file free, and gives back its memory (mishchnk.cpp, File_Chunk's
//    constructor, which opens the file for itself alone, reads it whole, makes the level's chunks from it, and joins each object to its
//    shape). A small level, and a packed one that unpacks to 2 MB, each with one shape and one object of it, are each loaded once with
//    memory to spare, counting the blocks the load asks for. Then the load is
//    made again once for each of those blocks, with that block refused, each time from a copy of the file of its own, so a copy left open
//    can't spoil the next load. After each: nothing holds the copy (it opens with no sharing at all, which Windows refuses while any other
//    handle on it is open), and every block the load took has been given back. For the packed level, the program's private bytes don't
//    grow by the unpacked level either: that one comes from malloc (huffman.cpp), which the test's "new" doesn't see. (Until 2026-12-12 a
//    throw in the load left the file open until the program ended, so it couldn't be opened again or deleted, and left the memory holding
//    its bytes and its name taken; and a throw while the objects were joined to their shapes left the list of shapes by number taken.) At
//    the end every copy is deleted, which a copy still held would refuse.
//
// Part 1 builds its bytes in memory. Part 2 writes its files in a folder of its own, which it makes inside the folder it runs in and names
// by its own process number, and deletes them all at the end, each by its own name.
//
// HOW IT RUNS
//
// tests/build.ps1 compiles this with tests/chunk_out_of_memory_test.args, and the program gives back a non-zero result if any check
// failed. It needs no game files: it makes its own.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include <psapi.h>   // K32GetProcessMemoryInfo, the program's private bytes (in kernel32 itself: no other library)

#include <exception>
#include <new>
#include <string>
#include <vector>

#include "chunk.hpp"
#include "chunk_object.hpp"
#include "chunk_shape.hpp"
#include "mishchnk.hpp"
#include "huffman.hpp"

static int checksRun = 0;
static int checksFailed = 0;

static void Check(bool passed, const std::string &what)
{
	printf("  %s  %s\n", passed ? "ok    " : "FAILED", what.c_str());
	checksRun++;

	if (!passed)
	{
		checksFailed++;
	}
}

// ---- Stand-ins for the parts of the game the chunk code uses

// The loader opens its file through this. Here it's Windows' own CreateFile, as it is in the game (utilities.cpp).
HANDLE avp_CreateFile(const char *name, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES security, DWORD creation, DWORD flags, HANDLE model)
{
	return CreateFileA(name, access, share, security, creation, flags, model);
}

DWORD avp_GetFileAttributes(const char *)
{
	return INVALID_FILE_ATTRIBUTES;
}

// The memory code stops the game through these if the computer runs out of memory. Here that stops the test.
void avp_MessageBox(const char *message, int)
{
	puts(message);
}

void avp_exit(int code)
{
	exit(code);
}

// What the loader writes in the log as an error. Only the last line is kept, in a fixed place, so keeping it never asks for memory.
static char lastLogLine[512] = { 0 };

void LogErrorStringC(const char *line)
{
	memset(lastLogLine, 0, sizeof(lastLogLine));
	snprintf(lastLogLine, sizeof(lastLogLine) - 1, "%s", line ? line : "");
}

// The memory code tells the game's sounds about memory that's about to go. There are no sounds in this test.
void Sound_ForgetAddressesInside(const void *, size_t)
{
}

// ---- The test's own "new"

// Every new in this program comes here: the library's own new[] passes the size on to this one, as the language says it does. The
// blocks themselves come from malloc, and are counted, so a test can see that every block it took was given back.
//
// A test can have blocks refused, and a refused block throws std::bad_alloc, as new does when the computer has no memory left:
// - refusedSize: every block of exactly that many bytes (0: none);
// - refusedAt: one block, by its place among the blocks asked for since blocksAsked was last set to 0, counting from 0 (-1: none).
static long long blocksOut = 0;
static size_t refusedSize = 0;
static long long blocksAsked = 0;
static long long refusedAt = -1;

void *operator new(size_t size)
{
	long long const asked = blocksAsked++;

	if ((refusedSize != 0 && size == refusedSize) || asked == refusedAt)
	{
		throw std::bad_alloc();
	}

	void *const block = malloc(size ? size : 1);

	if (!block)
	{
		throw std::bad_alloc();
	}

	blocksOut++;
	return block;
}

// The one way a block is given back: the library's own delete[], and its deletes with a size, pass the block on to this one, as the
// language says they do. Deleting nothing is allowed, and does nothing.
void operator delete(void *block) noexcept
{
	if (!block)
	{
		return;
	}

	blocksOut--;
	free(block);
}

// ---- Making chunks

static int const ChunkHeaderBytes = 12;

// A version chunk (RIFVERIN): its 8 letters, its size with this 12-byte heading included, then the file's version number
static void PutVersionChunk(char *where, int version)
{
	int const size = ChunkHeaderBytes + 4;

	memcpy(where, "RIFVERIN", 8);
	memcpy(where + 8, &size, 4);
	memcpy(where + 12, &version, 4);
}

// ---- 1. The count of chunks being made comes back down

static void TestTheCountComesBackDown()
{
	printf("1. A chunk whose making runs out of memory (chunk.cpp, Chunk_With_Children::DynCreate):\n");

	long long const outBefore = blocksOut;

	{
		// An empty file, made with no file read. The loader marks the file it is reading through Parent_File when it refuses one, so it
		// is this file here.
		File_Chunk file;

		Parent_File = &file;

		alignas(int) char version[ChunkHeaderBytes + 4];

		PutVersionChunk(version, 1);

		// Far more makings than chunk.cpp's most_chunks_inside_chunks (64), each ending with a throw: the block for the version chunk
		// itself is refused, and that block is asked for inside the making (RIF_IMPLEMENT_DYNCREATE_HOLDING_AT_LEAST, chunk.hpp)
		int const makings = 1000;
		int thrown = 0;

		refusedSize = sizeof(RIF_Version_Num_Chunk);

		for (int i = 0; i < makings; i++)
		{
			try
			{
				file.DynCreate(version);
			}
			catch (std::bad_alloc const &)
			{
				thrown++;
			}
		}

		refusedSize = 0;

		Check(thrown == makings, "each of the " + std::to_string(makings) + " makings ran out of memory in the version chunk's own making (" +
		      std::to_string(thrown) + " did)");

		// Then one more, with memory to spare
		Chunk *const made = file.DynCreate(version);

		Check(made != 0 && !made->r_u_miscellaneous(), "then, with memory to spare, a version chunk is made as a version chunk, not kept as plain bytes");
		Check(file.error_code == 0, "and the file isn't refused (its error is " + std::to_string(file.error_code) + ")");

		Parent_File = 0;
	}

	// Counted first: the words of a check are built with blocks of their own, and may be built before its test is worked out
	long long const stillOut = blocksOut - outBefore;

	Check(stillOut == 0, "once the file is let go, every block it took has been given back (" + std::to_string(stillOut) + " still out)");
}

// ---- 2. A load that runs out of memory part way through leaves its file free, and gives back its memory

typedef std::vector<unsigned char> Bytes;

static void PutNumber(Bytes &out, unsigned int value)
{
	for (int i = 0; i < 4; i++)
	{
		out.push_back((unsigned char)(value >> (8 * i)));
	}
}

// A chunk: its 8 letters, its size with this 12-byte heading included, then what it holds. A whole level file is one of these, named REBINFF2.
static Bytes MakeChunk(const char *name, const Bytes &body)
{
	Bytes out(name, name + 8);

	PutNumber(out, (unsigned int)(ChunkHeaderBytes + body.size()));
	out.insert(out.end(), body.begin(), body.end());

	return out;
}

// A level the loader takes whole: its version, a level environment with nothing in it (every file the game loads has to hold one), a shape
// and an object of that shape, and `plain` bytes in a chunk of a kind the game doesn't know, which it keeps as plain bytes.
// - The shape (REBSHAPE) is its heading (SHPHEAD1) alone: 68 bytes of zeros, which make it shape number 0, with no points and no polygons.
// - The object (RBOBJECT) is its heading (OBJHEAD1): 60 bytes of numbers, all 0 but two, then its name. Its index is -1 (none yet, as the
//   original tools could leave it), and the number of its shape is 0.
// The load joins each object to its shape once every chunk is made (File_Chunk::post_input_processing), and that asks for memory of its own.
static Bytes Level(size_t plain)
{
	Bytes version;

	PutNumber(version, 1);

	Bytes objectHeading;
	char const name[8] = "OOMTEST";   // its 7 letters and an end, 8 bytes: a name is kept in whole 4-byte steps

	objectHeading.resize(48, 0);
	PutNumber(objectHeading, (unsigned int)-1);   // at 48: its index, -1
	objectHeading.resize(56, 0);
	PutNumber(objectHeading, 0);                  // at 56: the number of its shape
	objectHeading.insert(objectHeading.end(), name, name + sizeof(name));

	Bytes body = MakeChunk("RIFVERIN", version);
	Bytes const environment = MakeChunk("REBENVDT", Bytes());
	Bytes const shape = MakeChunk("REBSHAPE", MakeChunk("SHPHEAD1", Bytes(68, 0)));
	Bytes const object = MakeChunk("RBOBJECT", MakeChunk("OBJHEAD1", objectHeading));
	Bytes const kept = MakeChunk("OOMTESTX", Bytes(plain, 0));

	body.insert(body.end(), environment.begin(), environment.end());
	body.insert(body.end(), shape.begin(), shape.end());
	body.insert(body.end(), object.begin(), object.end());
	body.insert(body.end(), kept.begin(), kept.end());

	return MakeChunk("REBINFF2", body);
}

// The level, packed the way the game packs its levels, as one file: the package and what follows it. Empty if it couldn't be packed.
static Bytes Packed(const Bytes &level)
{
	Bytes copy(level);
	HuffmanPackage *const package = HuffmanCompression(copy.data(), (int)copy.size());

	if (!package)
	{
		return Bytes();
	}

	unsigned char const *const start = (unsigned char const *)package;
	Bytes const out(start, start + sizeof(HuffmanPackage) + package->CompressedDataSize);

	free(package);
	return out;
}

static bool WriteWhole(const std::string &path, const Bytes &bytes)
{
	FILE *file = 0;

	if (fopen_s(&file, path.c_str(), "wb") != 0 || !file)
	{
		return false;
	}

	bool const whole = fwrite(bytes.data(), 1, bytes.size(), file) == bytes.size();

	return fclose(file) == 0 && whole;
}

// Nothing else holds the file: it opens with no sharing at all, which Windows refuses while any other handle on it is open
static bool NothingHolds(const std::string &path)
{
	HANDLE const file = CreateFileA(path.c_str(), GENERIC_READ, 0, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);

	if (file == INVALID_HANDLE_VALUE)
	{
		return false;
	}

	CloseHandle(file);
	return true;
}

// The program's private bytes, as Windows counts them (-1 if it won't say)
static long long PrivateBytes()
{
	PROCESS_MEMORY_COUNTERS_EX counters = {};

	counters.cb = sizeof(counters);

	return K32GetProcessMemoryInfo(GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS *)&counters, sizeof(counters)) ? (long long)counters.PrivateUsage : -1;
}

// What came of one load
struct Loaded
{
	bool threw;          // it ended with bad_alloc
	bool made;           // the file chunk was made (the load came back, the level taken or refused)
	int error;           // its error, when made
	long long asked;     // the blocks it asked for
	size_t shapes;       // when made: its shapes,
	size_t objects;      // its objects,
	bool joined;         // and whether its one object was joined to its one shape
};

// One load of path, with the block at `refuse` among those it asks for refused (-1: none)
static Loaded LoadRefusing(const std::string &path, long long refuse)
{
	Loaded loaded = { false, false, 0, 0, 0, 0, false };
	File_Chunk *file = 0;

	blocksAsked = 0;
	refusedAt = refuse;

	try
	{
		file = new File_Chunk(path.c_str());
	}
	catch (std::bad_alloc const &)
	{
		loaded.threw = true;
	}

	refusedAt = -1;
	loaded.asked = blocksAsked;

	if (file)
	{
		loaded.made = true;
		loaded.error = file->error_code;

		{
			List<Chunk *> shapes, objects;

			file->lookup_child("REBSHAPE", shapes);
			file->lookup_child("RBOBJECT", objects);
			loaded.shapes = (size_t)shapes.size();
			loaded.objects = (size_t)objects.size();
			loaded.joined = shapes.size() == 1 && objects.size() == 1 &&
			                (Chunk *)((Object_Chunk *)objects.first_entry())->get_assoc_shape() == shapes.first_entry();
		}

		delete file;
	}

	Parent_File = 0;   // the loader points this at the file it reads; that file is gone now, and the next load sets it again
	return loaded;
}

// The sweep for one level (see 2. at the top). *copies gets the names of the copies it made, for the end to delete.
static void Sweep(const std::string &folder, const char *kind, const Bytes &bytes, std::vector<std::string> *copies, long long *privateGrowth)
{
	std::string const whole = folder + kind + "-whole.rif";

	copies->push_back(whole);

	bool const written = !bytes.empty() && WriteWhole(whole, bytes);
	long long const outBefore = blocksOut;
	Loaded const first = LoadRefusing(whole, -1);
	long long const firstLeft = blocksOut - outBefore;

	Check(written && first.made && !first.threw && first.error == 0 && first.asked > 0 && firstLeft == 0,
	      std::string(kind) + " level (" + std::to_string(bytes.size()) + " bytes), loaded with memory to spare: taken whole (error " +
	      std::to_string(first.error) + "), asking for " + std::to_string(first.asked) + " blocks, " + std::to_string(firstLeft) + " of them still out after");
	Check(first.shapes == 1 && first.objects == 1 && first.joined,
	      std::string(kind) + ": its " + std::to_string(first.shapes) + " shape and " + std::to_string(first.objects) + " object are loaded, the object " +
	      (first.joined ? "joined" : "NOT joined") + " to its shape (so the sweep refuses the blocks of the joining too)");

	long long const loads = first.asked;
	long long threw = 0, held = 0, leftBlocks = 0, notCopied = 0;
	long long firstHeld = -1, firstLeftBlocks = -1;
	long long const privateBefore = PrivateBytes();

	for (long long k = 0; k < loads; k++)
	{
		std::string const copy = folder + kind + "-" + std::to_string(k) + ".rif";

		if (!CopyFileA(whole.c_str(), copy.c_str(), TRUE))
		{
			notCopied++;
			continue;
		}

		copies->push_back(copy);

		long long const before = blocksOut;
		Loaded const loaded = LoadRefusing(copy, k);
		long long const left = blocksOut - before;   // counted first: the words below are built with blocks of their own

		threw += loaded.threw ? 1 : 0;

		if (!NothingHolds(copy))
		{
			held++;
			firstHeld = firstHeld < 0 ? k : firstHeld;
		}

		if (left != 0)
		{
			leftBlocks++;
			firstLeftBlocks = firstLeftBlocks < 0 ? k : firstLeftBlocks;
		}
	}

	*privateGrowth = PrivateBytes() - privateBefore;

	std::string const each = std::string(kind) + ": each of the " + std::to_string(loads) + " loads with one of its blocks refused";

	Check(notCopied == 0, std::string(kind) + ": a copy of the file is made for each of the " + std::to_string(loads) + " loads (" +
	      std::to_string(notCopied) + " couldn't be)");
	Check(threw == loads, each + " ended with the throw on its way out, bad_alloc (" + std::to_string(threw) + " did)");
	Check(held == 0, each + " leaves its copy free: it opens with no sharing (" + std::to_string(held) + " left it held" +
	      (firstHeld >= 0 ? ", the first with block " + std::to_string(firstHeld) + " refused)" : ")"));
	Check(leftBlocks == 0, each + " gives back every block it took (" + std::to_string(leftBlocks) + " left blocks out" +
	      (firstLeftBlocks >= 0 ? ", the first with block " + std::to_string(firstLeftBlocks) + " refused)" : ")"));
}

static void TestALoadLeavesNothingBehind(const std::string &folder)
{
	printf("2. A load that runs out of memory part way through (mishchnk.cpp, File_Chunk's constructor):\n");

	std::vector<std::string> copies;
	long long plainGrowth = 0, packedGrowth = 0;
	size_t const unpacked = 2 * 1024 * 1024;

	Sweep(folder, "plain", Level(100), &copies, &plainGrowth);
	Sweep(folder, "packed", Packed(Level(unpacked)), &copies, &packedGrowth);

	// Less than half the level unpacked: one load left holding it would add all of it, and a sweep refuses a block after the unpacking many times.
	// Only a rise is checked: the growth may be under 0, as the program gives back memory of its own while the loads run (-44 to -356 KB seen), and
	// memory falling is no load keeping the level
	Check(packedGrowth < (long long)unpacked / 2, "packed: over its loads, the program's private bytes grew " + std::to_string(packedGrowth / 1024) +
	      " KB, less than half the level unpacked (" + std::to_string(unpacked / 1024) + " KB), so no load kept the unpacked level");

	// Every copy deleted by its own name: a copy a load still held couldn't be
	long long notDeleted = 0;

	for (std::string const &copy : copies)
	{
		notDeleted += DeleteFileA(copy.c_str()) ? 0 : 1;
	}

	bool const folderGone = RemoveDirectoryA(folder.c_str()) != 0;

	Check(notDeleted == 0 && folderGone, "the test's " + std::to_string(copies.size()) + " files and its folder are deleted (" + std::to_string(notDeleted) +
	      " files couldn't be)");
}

int main()
{
	// Every line goes out as soon as it's printed, so if the program stops, the last line shown is the last step reached
	setvbuf(stdout, NULL, _IONBF, 0);

	TestTheCountComesBackDown();

	std::string const folder = "chunk_out_of_memory_test_files_" + std::to_string(GetCurrentProcessId()) + "\\";

	if (CreateDirectoryA(folder.c_str(), NULL))
	{
		TestALoadLeavesNothingBehind(folder);
	}
	else
	{
		Check(false, "the test makes its own folder " + folder + " (a folder of that name may be left from an earlier run)");
	}

	printf("%d checks, %d failed\n", checksRun, checksFailed);
	return checksFailed ? 1 : 0;
}
