// The sprite action test: a sprite action's counts of yaws, pitches and frames, as the level reader takes them.
// Written 2026-12-06 for the AvP port.
//
// WHAT IT TESTS
//
// A sprite action (a SPRACTIO chunk, chunk_sprites.cpp) holds its frames in three lists, one inside the next: a list for each yaw,
// holding a list for each pitch, holding the frames. The reader measures the three counts against the chunk together, each with the
// size of what it holds. With no yaws, that size is 0, so any number of pitches and frames passed, and with no pitches any number
// of frames. Writing the chunk back (size_chunk) then multiplied counts straight from the file, which can overflow a whole number:
// undefined behaviour. A list inside an empty list holds nothing, so now with no yaws there can be no pitches or frames, and with
// no pitches no frames, or the level is refused. None of the game's own 93 level files has a sprite action at all.
//
// 1. One yaw, one pitch, one frame: read with no error, 80 bytes long, and written back as it was read.
// 2. No yaws, no pitches, no frames: read with no error, 36 bytes long.
// 3. No yaws, but 65536 pitches and 65536 frames: refused, and its counts emptied.
// 4. Two yaws, no pitches, but 5 frames: refused, and its counts emptied.
// The bytes are built in memory. No level file is written or read.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <memory>
#include <vector>

#include "chunk.hpp"
#include "chunk_sprites.hpp"
#include "mishchnk.hpp"

// The chunk code can open files and stop the game through these, from other parts of the game. This test only gives it bytes in memory.
HANDLE avp_CreateFile(const char *, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE)
{
	return INVALID_HANDLE_VALUE;
}

DWORD avp_GetFileAttributes(const char *)
{
	return INVALID_FILE_ATTRIBUTES;
}

void avp_MessageBox(const char * message, int)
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

static int checksRun = 0;
static int checksFailed = 0;

static void Check(bool passed, char const * what)
{
	printf("  %s  %s\n", passed ? "ok    " : "FAILED", what);
	checksRun++;

	if (!passed)
	{
		checksFailed++;
	}
}

static size_t const ChunkHeaderBytes = 12;
static int const NumbersInAFrame = 11;

// A sprite action's bytes after its header: its action, the three counts, its flags and its frame time, then framesHeld frames of
// 11 numbers each
static std::vector<char> ActionBytes(int yaws, int pitches, int frames, int framesHeld)
{
	std::vector<int> numbers = { 7, yaws, pitches, frames, 1, 200 };

	for (int i = 0; i < framesHeld * NumbersInAFrame; i++)
	{
		numbers.push_back(100 + i);
	}

	std::vector<char> bytes(numbers.size() * sizeof(int));

	memcpy(bytes.data(), numbers.data(), bytes.size());
	return bytes;
}

static void TestAction(char const * title, int yaws, int pitches, int frames, int framesHeld, bool refused)
{
	puts(title);

	File_Chunk file;
	Parent_File = &file;

	std::vector<char> const bytes = ActionBytes(yaws, pitches, frames, framesHeld);

	// Held here, after the file: it is deleted first, and takes itself off the file's list as it goes (Chunk::~Chunk)
	std::unique_ptr<Sprite_Action_Chunk> const action(new Sprite_Action_Chunk(&file, bytes.data(), bytes.size()));

	if (refused)
	{
		Check(file.error_code == CHUNK_FAILED_ON_LOAD_NOT_RECOGNISED, "the level is refused");
		Check(action->NumYaw == 0 && action->NumPitch == 0 && action->NumFrames == 0,
			"and its counts are emptied, so nothing goes on to multiply them");
	}
	else
	{
		Check(file.error_code == 0, "read with no error");
		Check(action->size_chunk() == ChunkHeaderBytes + bytes.size(), "its size is its header and the bytes it was read from");

		char * const written = action->make_data_block_from_chunk();
		int size = 0;

		memcpy(&size, written + 8, sizeof(size));
		Check(memcmp(written, "SPRACTIO", 8) == 0 && size == (int)(ChunkHeaderBytes + bytes.size()) &&
			memcmp(written + ChunkHeaderBytes, bytes.data(), bytes.size()) == 0, "written back as it was read");
		delete[] written;
	}

	Parent_File = 0;
}

int main()
{
	puts("The sprite action test");

	TestAction("1. one yaw, one pitch, one frame", 1, 1, 1, 1, false);
	TestAction("2. no yaws, no pitches, no frames", 0, 0, 0, 0, false);
	TestAction("3. no yaws, but 65536 pitches and 65536 frames", 0, 65536, 65536, 0, true);
	TestAction("4. two yaws, no pitches, but 5 frames", 2, 0, 5, 2, true);

	printf("%d checks, %d failed\n", checksRun, checksFailed);
	return checksFailed ? 1 : 0;
}
