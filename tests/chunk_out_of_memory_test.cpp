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
//
// The bytes are built in memory. No file is written or read.
//
// HOW IT RUNS
//
// tests/build.ps1 compiles this with tests/chunk_out_of_memory_test.args, and the program gives back a non-zero result if any check
// failed. It needs no game files.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include <exception>
#include <new>
#include <string>

#include "chunk.hpp"
#include "mishchnk.hpp"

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
static long long blocksOut = 0;
static size_t refusedSize = 0;

void *operator new(size_t size)
{
	if (refusedSize != 0 && size == refusedSize)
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

int main()
{
	// Every line goes out as soon as it's printed, so if the program stops, the last line shown is the last step reached
	setvbuf(stdout, NULL, _IONBF, 0);

	TestTheCountComesBackDown();

	printf("%d checks, %d failed\n", checksRun, checksFailed);
	return checksFailed ? 1 : 0;
}
