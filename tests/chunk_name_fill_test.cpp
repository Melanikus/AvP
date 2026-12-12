// The chunk name fill test: a chunk that writes a name writes exactly the bytes its size step counted for it, every one of them.
// Written 2026-12-06 for the AvP port.
// Modified 2026-12-12 by Melanikus for the AvP port:
//   a particle generator's turn is no turn, (0,0,0,1), as its reader keeps one of next to no length (R-RIF-2, FixTurn)
//
// WHAT IT TESTS
//
// A level file keeps a name as its letters, a zero byte, and up to 3 more bytes to bring it to a multiple of 4. Five kinds of chunk
// write a name that way when the game or Open Inteng writes a level, all through CHUNK_FILL_STRING (chunk.hpp): a particle generator
// (PARGENDA), a dummy object (DUMOBJDT) and its text (DUMOBJTX), a sound by number (INDSOUND), and a set of random textures (RANTEXID).
// Each one's size step (size_chunk) counts NameBytesInChunk(name) for the name, and CHUNK_FILL_STRING writes it with FillNameInChunk.
//
// CHUNK_FILL_STRING used to copy the name with strcpy, which copies up to whatever zero byte it finds, and it wrote only the first
// byte after the letters: up to 3 bytes of the name's room were left as they were in the block. The game's own way of writing starts
// each block as zeros (make_data_block_from_chunk), so a saved level came out right, but only because of that.
//
// For each kind, with no name (an empty one, which the reader takes for none) and with names of 1 to 5 letters, so every remainder
// of a length divided by 4 is seen:
//   1. the chunk is made by its own reader from bytes holding the name as a level file keeps it, rounding zeros included;
//   2. its size step says the chunk is its header and exactly those bytes;
//   3. written the game's way, it is those bytes again, byte for byte;
//   4. written into a block full of another byte, it is those bytes again, byte for byte, and the byte after its size is untouched,
//      so every byte of the name's room is the writer's own and none past it is.
// A set of random textures with no name refuses the level (environment_chunk.cpp), so it is never written, and it's tried only with
// names.
//
// RED FIRST: with CHUNK_FILL_STRING's strcpy, check 4 fails for every name whose letters don't end one byte before a multiple of 4.
//
// HOW IT RUNS: tests/build.ps1 builds it from chunk_name_fill_test.args, with the game's own chunk code. The bytes are built in
// memory: no level file is written or read. Every check prints a line, and the program gives back 0 only if they all pass.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <memory>
#include <string>
#include <vector>

#include "chunk.hpp"
#include "mishchnk.hpp"
#include "chunk_dummy.hpp"
#include "chunk_sound.hpp"
#include "environment_chunk.hpp"
#include "avp_chunk.hpp"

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

static void Check(bool passed, std::string const & what)
{
	printf("  %s  %s\n", passed ? "ok    " : "FAILED", what.c_str());
	checksRun++;

	if (!passed)
	{
		checksFailed++;
	}
}

static size_t const ChunkHeaderBytes = 12;

// A kind of chunk that writes a name: where the name sits among its numbers, all of which are written here as 0 (a 0 fits each of them:
// a particle generator of kind 0, places and turns of 0, a sound's ranges of 0, a list of none; a particle generator's turn is the one
// that isn't, see ChunkData)
struct Kind
{
	char const * id;              // its name in a level file
	char const * what;            // what it is, for the output
	size_t bytesBefore;           // its numbers before the name
	size_t bytesAfter;            // its numbers after the name
	bool needsAName;              // one with no name refuses the level, so it is never written
	Chunk * (*make)(File_Chunk * file, char const * data, size_t bytes);
};

template <class T>
static Chunk * Make(File_Chunk * file, char const * data, size_t bytes)
{
	return new T(file, data, bytes);
}

static Kind const kinds[] =
{
	// type, flags, 4 shorts, 2 spare numbers, 2 IDs of 8 bytes, a place, a turn: 68 bytes (avp_chunk.cpp)
	{ "PARGENDA", "a particle generator", 68, 0, false, Make<AVP_Particle_Generator_Data_Chunk> },
	// a place, two corners of a box and a turn: 52 bytes (chunk_dummy.cpp)
	{ "DUMOBJDT", "a dummy object", 52, 0, false, Make<Dummy_Object_Data_Chunk> },
	// the text alone
	{ "DUMOBJTX", "a dummy object's text", 0, 0, false, Make<Dummy_Object_Text_Chunk> },
	// its number; after its file's name, two ranges, a volume, a pitch, flags and a list of no extra numbers (chunk_sound.cpp)
	{ "INDSOUND", "a sound by number", 4, 24, false, Make<Indexed_Sound_Chunk> },
	// after its name, a list of no kinds and 2 spare numbers (environment_chunk.cpp)
	{ "RANTEXID", "a set of random textures", 0, 12, true, Make<Random_Texture_ID_Chunk> },
};

// The chunk's data as a level file keeps it: its numbers, the name's letters, a zero byte and the zeros up to a multiple of 4, then
// its numbers after the name
static std::vector<char> ChunkData(Kind const & kind, size_t letters)
{
	size_t const nameBytes = (letters + 4) & ~(size_t)3;
	std::vector<char> data(kind.bytesBefore + nameBytes + kind.bytesAfter, 0);

	for (size_t i = 0; i < letters; i++)
	{
		data[kind.bytesBefore + i] = (char)('a' + i);
	}

	// A particle generator's turn of all zeros has next to no length, and its reader makes it no turn, (0,0,0,1), saying so (R-RIF-2,
	// FixTurn in chunk.hpp), so it would be written back as no turn, not as the zeros it was read from. Its turn here is no turn itself:
	// the turn is the last 16 bytes of the 68, and its w the last 4.
	if (memcmp(kind.id, "PARGENDA", 8) == 0)
	{
		float const noTurn = 1.0f;

		memcpy(&data[64], &noTurn, sizeof(noTurn));
	}

	return data;
}

// Whether a written chunk is its kind's name, its size, and then the data it was made from, byte for byte
static bool WrittenAsRead(char const * block, Kind const & kind, std::vector<char> const & data)
{
	int size = 0;

	memcpy(&size, block + 8, sizeof(size));

	return memcmp(block, kind.id, 8) == 0 && size == (int)(ChunkHeaderBytes + data.size()) &&
		memcmp(block + ChunkHeaderBytes, data.data(), data.size()) == 0;
}

static void TestOne(Kind const & kind, size_t letters)
{
	std::vector<char> const data = ChunkData(kind, letters);
	std::string const named = std::string(kind.what) +
		(letters ? " named with " + std::to_string(letters) + (letters == 1 ? " letter" : " letters") : " with no name");

	File_Chunk file;
	Parent_File = &file;

	// Held here, after the file: it is deleted first, and takes itself off the file's list as it goes (Chunk::~Chunk)
	std::unique_ptr<Chunk> const chunk(kind.make(&file, data.data(), data.size()));

	Check(file.error_code == 0, named + ": made by its reader, and the level isn't refused");
	Check(chunk->size_chunk() == ChunkHeaderBytes + data.size(), "its size step counts its header and the bytes it was made from");

	// the game's way: a block that starts as zeros
	char * const zeroed = chunk->make_data_block_from_chunk();

	Check(zeroed && WrittenAsRead(zeroed, kind, data), "written the game's way, it is those bytes again");
	delete[] zeroed;

	// into a block full of another byte: every byte of the name's room is the writer's own, and none past the chunk's size is touched
	char filled[256];

	memset(filled, 0x5C, sizeof(filled));
	chunk->fill_data_block(filled);
	Check(WrittenAsRead(filled, kind, data) && (unsigned char)filled[ChunkHeaderBytes + data.size()] == 0x5C,
		"written into a block full of another byte, it is those bytes again, zeros after the name included, and nothing past its size");

	Parent_File = 0;
}

int main()
{
	puts("The chunk name fill test");

	for (Kind const & kind : kinds)
	{
		for (size_t letters = kind.needsAName ? 1 : 0; letters <= 5; letters++)
		{
			TestOne(kind, letters);
		}
	}

	printf("%d checks, %d failed\n", checksRun, checksFailed);
	return checksFailed ? 1 : 0;
}
