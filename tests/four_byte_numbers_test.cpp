// The four-byte numbers test: numbers a level keeps as 4 bytes are read as 4 bytes, and written back byte for byte. Written 2026-12-06
// for the AvP port.
//
// WHAT IT TESTS
//
// A level file keeps a track's sound ranges (TRAKSOUN), a break's sound ranges (FRGSOUND) and a lighting strategy's six numbers as 4 bytes
// each. Their readers once read them through an unsigned long, and their writers wrote them through one. Windows makes an unsigned long 4
// bytes, but some other 64-bit systems make it 8, and there each read would take in the next number's bytes too. For each of the three,
// this gives the reader bytes in which every number is different, then checks:
// - that each number comes back as the file gave it. With an 8-byte read, a range would hold the next number in its top 4 bytes, and the
//   sound would be refused as too far away;
// - that, written back, the chunk is the same bytes, one for one.
// The numbers are checked as well as the bytes because a round trip on its own can't tell: a PC keeps a number's smallest byte first, so
// an 8-byte read and an 8-byte write put the same bytes back. The control shows the number check can tell: it reads the first range of the
// track's sound as 8 bytes, as such a system would, and that number is not the file's.
// On Windows the code from before this test passes those checks too, as there an unsigned long is 4 bytes. They are here for a build where
// it isn't. So that a step back shows on Windows as well, the last checks read the three readers' own source: none of them may read or
// write a number through an unsigned long's address, written (unsigned long*), (unsigned long *) or (unsigned long const *). At the code
// from before this test they fail.
//
// The bytes are built in memory. No level file is written or read; the last checks read the game's source, from the folder this file is
// in (/FC in its settings makes __FILE__ its whole path).

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <fstream>
#include <sstream>
#include <string>

#include "chunk.hpp"
#include "mishchnk.hpp"
#include "chunk_object.hpp"
#include "chunk_fragments.hpp"
#include "strategy_chunk.hpp"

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

// Writes a chunk's header and gives back where its data goes. The data starts as all zeros.
static char * PutChunk(char * where, char const * name, size_t dataBytes)
{
	int const chunkBytes = (int)(ChunkHeaderBytes + dataBytes);

	memset(where, 0, chunkBytes);
	memcpy(where, name, 8);
	memcpy(where + 8, &chunkBytes, sizeof(chunkBytes));

	return where + ChunkHeaderBytes;
}

// One of the game's source files, from the repository this test is in. Empty if it can't be read.
static std::string ReadSourceFile(char const * name)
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

// How many times the text is in the file
static int TimesIn(std::string const & text, char const * words)
{
	int count = 0;

	for (std::string::size_type at = text.find(words); at != std::string::npos; at = text.find(words, at + 1))
	{
		count++;
	}

	return count;
}

// The reader's own source reads and writes its numbers as 4 bytes: it was read (it has the marker), and no number goes through an
// unsigned long's address, in any of the three ways it can be written
static void ReadsFourBytes(char const * file, char const * marker)
{
	std::string const source = ReadSourceFile(file);
	int const casts = TimesIn(source, "(unsigned long*)") + TimesIn(source, "(unsigned long *)") + TimesIn(source, "(unsigned long const *)");

	Check(TimesIn(source, marker) > 0 && casts == 0,
	      (std::string(file) + " was read, and takes no number through an unsigned long's address (" + std::to_string(casts) + " found)").c_str());
}

// Whether the chunk, written back as the game writes a level, is these bytes, one for one
static bool SameBytesBack(Chunk * chunk, char const * bytes, size_t chunkBytes)
{
	if (chunk->size_chunk() != chunkBytes)
	{
		return false;
	}

	char * const written = chunk->make_data_block_from_chunk();
	bool const same = written && memcmp(written, bytes, chunkBytes) == 0;

	delete[] written;
	return same;
}

int main()
{
	puts("The four-byte numbers test");

	// a track's sound (TRAKSOUN): its ranges 1193046 and 6636321, a loudness, a pitch, flags, which of the track's 3 sounds it is, and its
	// file. Each range has 3 bytes that aren't 0, so a read of 2 bytes would be wrong too, and both are inside the level (FarthestPlace).
	{
		File_Chunk file;
		Parent_File = &file;

		alignas(int) char bytes[ChunkHeaderBytes + 32];
		char * const data = PutChunk(bytes, "TRAKSOUN", 32);
		uint32_t const numbers[] = { 0x00123456, 0x00654321, 100, 0xFFFFFFFD, 0x00010002, 2 };
		memcpy(data, numbers, sizeof(numbers));
		memcpy(data + 24, "a.wav", 6);

		// the control: the first range read as 8 bytes, as a system with an 8-byte unsigned long would, takes in the second range too
		uint64_t eightBytes = 0;
		memcpy(&eightBytes, data, sizeof(eightBytes));
		Check(eightBytes == 0x0065432100123456ull, "the control: the track's first range read as 8 bytes is 0x0065432100123456, not 0x00123456");

		Object_Track_Sound_Chunk * const sound = (Object_Track_Sound_Chunk *)file.DynCreate(bytes);
		bool const made = sound && !sound->r_u_miscellaneous() && file.error_code == 0;
		Check(made, "a track's sound (TRAKSOUN) is made, and nothing is refused");

		if (made)
		{
			Check(sound->inner_range == 0x00123456 && sound->outer_range == 0x00654321, "  its two ranges are the file's 4 bytes each: 1193046 and 6636321");
			Check(sound->max_volume == 100 && sound->pitch == -3 && sound->flags == 0x00010002 && sound->index == 2,
			      "  the numbers after them are the ones the file gives");
			Check(SameBytesBack(sound, bytes, sizeof(bytes)), "  and written back, it is the same 44 bytes");
		}

		Parent_File = 0;
	}

	// a break's sound (FRGSOUND): its ranges 1193046 and 6636321, a loudness, a pitch, a spare number and its file
	{
		File_Chunk file;
		Parent_File = &file;

		alignas(int) char bytes[ChunkHeaderBytes + 28];
		char * const data = PutChunk(bytes, "FRGSOUND", 28);
		uint32_t const numbers[] = { 0x00123456, 0x00654321, 100, 0xFFFFFFFD, 7 };
		memcpy(data, numbers, sizeof(numbers));
		memcpy(data + 20, "b.wav", 6);

		Fragment_Type_Sound_Chunk * const sound = (Fragment_Type_Sound_Chunk *)file.DynCreate(bytes);
		bool const made = sound && !sound->r_u_miscellaneous() && file.error_code == 0;
		Check(made, "a break's sound (FRGSOUND) is made, and nothing is refused");

		if (made)
		{
			Check(sound->inner_range == 0x00123456 && sound->outer_range == 0x00654321, "  its two ranges are the file's 4 bytes each: 1193046 and 6636321");
			Check(sound->max_volume == 100 && sound->pitch == -3 && sound->pad == 7, "  the numbers after them are the ones the file gives");
			Check(SameBytesBack(sound, bytes, sizeof(bytes)), "  and written back, it is the same 40 bytes");
		}

		Parent_File = 0;
	}

	// a lighting strategy: what kind of strategy it is and two numbers every strategy has, then its six numbers and three spare ones.
	// The game reads it from a copy of the strategy's bytes with room to spare (strategy_chunk.cpp), as here.
	{
		alignas(int) char bytes[48 + 512] = {};
		uint32_t const numbers[] = { StratLighting, 5, 6, 3, 1, 0x11112222, 0x33334444, 0x55556666, 0x77778888, 9, 10, 11 };
		memcpy(bytes, numbers, sizeof(numbers));

		LightingStrategy light(bytes, 48);
		Check(light.GetStrategySize() == 48, "a lighting strategy takes 48 bytes");
		Check(light.LightData.type == 3 && light.LightData.init_state == 1, "  its kind of light and how it starts are the file's 4 bytes each");
		Check(light.LightData.fade_up_speed == 0x11112222 && light.LightData.fade_down_speed == 0x33334444,
		      "  and so are its two fade speeds");
		Check(light.LightData.post_fade_up_delay == 0x55556666 && light.LightData.post_fade_down_delay == 0x77778888,
		      "  and its two delays");
		Check(light.pad1 == 9 && light.pad2 == 10 && light.pad3 == 11, "  the spare numbers after them are the ones the file gives");

		alignas(int) char back[48] = {};
		light.fill_data_block(back);
		Check(memcmp(back, bytes, sizeof(back)) == 0, "  and written back, it is the same 48 bytes");
	}

	// the three readers' own source
	ReadsFourBytes("avpx/engine/files/chunk_object.cpp", "Object_Track_Sound_Chunk::Object_Track_Sound_Chunk");
	ReadsFourBytes("avpx/engine/files/chunk_fragments.cpp", "Fragment_Type_Sound_Chunk::Fragment_Type_Sound_Chunk");
	ReadsFourBytes("avpx/engine/files/strategy_chunk.cpp", "LightingStrategy::LightingStrategy");

	printf("%d checks, %d failed\n", checksRun, checksFailed);
	return checksFailed ? 1 : 0;
}
