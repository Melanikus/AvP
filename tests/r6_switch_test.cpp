// The R6 switch test: an R6 switch strategy is written back with every byte it was read from.
// Written 2026-12-06 for the AvP port.
//
// WHAT IT TESTS
//
// A strategy (an AVPSTRAT chunk, strategy_chunk.cpp) has to be exactly the size its kind says it is (GetStrategySize), or the level is
// refused. An R6 switch said 44 bytes: its kind and two numbers (12 bytes), a target (8), and six numbers more (24). But it read and
// wrote only 4 of those six: 36 bytes. So the strategy every file holds, 44 bytes, loaded with its last 8 bytes dropped, and Open
// Inteng saved the level with zeros there instead. It now reads and writes all six, so the 44 bytes come back as they went in.
// Nothing else in the game uses an R6 switch, and none of the game's own 93 level files has one.
//
// 1. An R6 switch of 44 bytes, each byte different: read with no error, and written back byte for byte.
// 2. One of 36 bytes, the size it used to read: still refused, as a strategy whose size doesn't match its kind.
// The bytes are built in memory. No level file is written or read.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <memory>
#include <vector>

#include "chunk.hpp"
#include "mishchnk.hpp"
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

// An AVPSTRAT chunk's bytes after its header: its index and a spare number, then an R6 switch of strategyBytes: its kind, then
// bytes that each differ from the one before, so a byte that is dropped or moved is seen
static std::vector<char> R6SwitchBytes(size_t strategyBytes)
{
	std::vector<char> bytes(8 + strategyBytes);
	int const index = 3;
	int const spare = 0;
	int const kind = StratR6Switch;

	memcpy(&bytes[0], &index, 4);
	memcpy(&bytes[4], &spare, 4);
	memcpy(&bytes[8], &kind, 4);

	for (size_t at = 12; at < bytes.size(); at++)
	{
		bytes[at] = (char)(0x21 + at);
	}

	return bytes;
}

int main()
{
	puts("The R6 switch test");

	{
		puts("1. an R6 switch of 44 bytes, each byte different");

		File_Chunk file;
		Parent_File = &file;

		std::vector<char> const bytes = R6SwitchBytes(44);

		// Held here, after the file: it is deleted first, and takes itself off the file's list as it goes (Chunk::~Chunk)
		std::unique_ptr<AVP_Strategy_Chunk> const strategy(new AVP_Strategy_Chunk(&file, bytes.data(), bytes.size()));

		Check(file.error_code == 0, "read with no error");
		Check(strategy->size_chunk() == ChunkHeaderBytes + bytes.size(), "its size is its header and the bytes it was read from");

		char * const written = strategy->make_data_block_from_chunk();
		int size = 0;

		memcpy(&size, written + 8, sizeof(size));
		Check(memcmp(written, "AVPSTRAT", 8) == 0 && size == (int)(ChunkHeaderBytes + bytes.size()), "written with its name and size");
		Check(memcmp(written + ChunkHeaderBytes, bytes.data(), bytes.size() - 8) == 0, "the first 36 bytes of the strategy written back as they were");
		Check(memcmp(written + ChunkHeaderBytes + bytes.size() - 8, bytes.data() + bytes.size() - 8, 8) == 0,
			"and its last 8 bytes too, not zeros");
		delete[] written;

		Parent_File = 0;
	}

	{
		puts("2. an R6 switch of 36 bytes");

		File_Chunk file;
		Parent_File = &file;

		std::vector<char> const bytes = R6SwitchBytes(36);
		std::unique_ptr<AVP_Strategy_Chunk> const strategy(new AVP_Strategy_Chunk(&file, bytes.data(), bytes.size()));

		Check(file.error_code == CHUNK_FAILED_ON_LOAD_NOT_RECOGNISED, "refused: its size doesn't match its kind");

		Parent_File = 0;
	}

	printf("%d checks, %d failed\n", checksRun, checksFailed);
	return checksFailed ? 1 : 0;
}
