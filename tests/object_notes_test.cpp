// The object notes test: writing an object's notes (an OBJNOTES chunk) reads only the notes it holds.
// Written 2026-12-06 for the AvP port.
//
// WHAT IT TESTS
//
// An object's notes are kept exactly as the level file had them: data_size bytes, any number (chunk_object.cpp, Object_Notes_Chunk). A
// chunk written back to a file is a whole number of 4-byte steps long, so size_chunk rounds the notes' size up to the next 4. The writer
// (fill_data_block) copied that rounded size from the notes: with 5 bytes of notes, it read 3 bytes past their end, from whatever memory
// came after them, and wrote them into the file. Open Inteng saves a level through this writer. It now copies the notes and writes zeros
// for the rounding.
//
// 1. Notes of 5 bytes: the chunk is 20 bytes, its notes as they were, then 3 zeros, whatever lies after the notes in memory.
// 2. Notes of 8 bytes: the chunk is 20 bytes, its notes as they were, nothing rounded.
// 3. No notes: the chunk is its 12-byte header alone.
// Each is written both the game's way (make_data_block_from_chunk, a block that starts as zeros) and into a block full of another byte,
// so the zeros are seen to be the writer's own.
//
// HOW IT SEES PAST THE END. Every block this program asks for with new[] gets kGuardBytes more after it, set to kGuard. Bytes read
// past the end of the notes are then kGuard, never a lucky zero, so the old writer fails the same way on every machine. The bytes are
// built in memory. No level file is written or read.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <memory>
#include <new>

#include "chunk.hpp"
#include "chunk_object.hpp"
#include "mishchnk.hpp"

// GUARDED BLOCKS: each new[] block is followed by kGuardBytes of kGuard, so a read past its end is seen
static size_t const kGuardBytes = 8;
static unsigned char const kGuard = 0xAB;

void *operator new[](size_t bytes)
{
	unsigned char *const block = (unsigned char *)malloc(bytes + kGuardBytes);

	if (!block)
	{
		throw std::bad_alloc();
	}

	memset(block + bytes, kGuard, kGuardBytes);
	return block;
}

// The one way such a block is given back. The library's own delete[] with a size passes the block on to this one.
void operator delete[](void *block) noexcept
{
	free(block);
}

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

// Whether a written chunk is: its name, its size, the notes, then zeros up to its size
static bool WrittenAsTheNotes(char const * block, size_t chunkBytes, char const * notes, size_t notesBytes)
{
	int size = 0;

	memcpy(&size, block + 8, sizeof(size));

	if (memcmp(block, "OBJNOTES", 8) != 0 || size != (int)chunkBytes || memcmp(block + ChunkHeaderBytes, notes, notesBytes) != 0)
	{
		return false;
	}

	for (size_t at = ChunkHeaderBytes + notesBytes; at < chunkBytes; at++)
	{
		if (block[at] != 0)
		{
			return false;
		}
	}

	return true;
}

static void TestNotes(char const * title, char const * notes, size_t notesBytes, size_t chunkBytes)
{
	puts(title);

	File_Chunk file;
	Parent_File = &file;

	// Held here, after the file: it is deleted first, and takes itself off the file's list as it goes (Chunk::~Chunk)
	std::unique_ptr<Object_Notes_Chunk> const chunk(new Object_Notes_Chunk(&file, notes, notesBytes));

	Check(chunk->size_chunk() == chunkBytes, "the chunk's size is its header and its notes, rounded up to 4");

	// the game's way: a block that starts as zeros
	char * const zeroed = chunk->make_data_block_from_chunk();

	Check(zeroed && WrittenAsTheNotes(zeroed, chunkBytes, notes, notesBytes),
		"written the game's way: the notes as they were, then zeros, nothing from past the notes' end");
	delete[] zeroed;

	// into a block full of another byte: every byte of the chunk is the writer's own
	char filled[64];

	memset(filled, 0x5C, sizeof(filled));
	chunk->fill_data_block(filled);
	Check(WrittenAsTheNotes(filled, chunkBytes, notes, notesBytes) && (unsigned char)filled[chunkBytes] == 0x5C,
		"written into a full block: the same, and nothing past the chunk's size");

	Parent_File = 0;
}

int main()
{
	puts("The object notes test");

	TestNotes("1. notes of 5 bytes", "notes", 5, 20);
	TestNotes("2. notes of 8 bytes", "8 bytes!", 8, 20);
	TestNotes("3. no notes", "", 0, 12);

	printf("%d checks, %d failed\n", checksRun, checksFailed);
	return checksFailed ? 1 : 0;
}
