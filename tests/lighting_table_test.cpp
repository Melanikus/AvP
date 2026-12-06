// The lighting table test: a texture lighting table (ENVTXLIT) that doesn't fit in its chunk refuses the level, and the chunk is
// measured and written back as the bytes it really holds. Written 2026-12-06 for the AvP port.
//
// WHAT IT TESTS
//
// A texture lighting table's chunk (Environment_TLT_Chunk, chunk_palette.cpp) gives a width and a number of levels, 24 bytes of other
// numbers, and then a table of width times levels bytes. Both numbers come from the file. A table that didn't fit was left out, but the
// two numbers were kept, and the chunk's writers use them: size_chunk said the chunk was 44 + width x levels bytes, and fill_data_block
// wrote that many zeros where the table would be. With a width of -1 that loop starts at -1 and counts down, writing zeros about 4
// billion bytes past the end of its block.
//
// 1. A whole table (4 x 2) loads, and its chunk measures and writes back exactly the bytes it was read from.
// 2. A table that doesn't fit (8 x 8, in a chunk with room for 4 bytes of it) refuses the level, the log says why, and the chunk
//    measures 44 bytes, the heading and the numbers it really holds, written back with a width and a number of levels of 0.
// 3. The same for a width of -1, a number of levels of -1, and 65,536 x 65,536, whose product doesn't fit in a whole number.
// 4. The lines one file writes to say why it's refused (added 2026-12-06 for the AvP port): a file goes on being read after a table
//    refuses it, so a file of many tables that don't fit wrote a line for each. A file of MostRefusalLinesPerFile (chunk.hpp) and 12
//    more writes as many lines as that most, and then one that says how many more there were, as the level's other refusals do.
// The writer is only run on a chunk that measures 44 bytes: on the old code, a width of -1 would make it write past its block.
//
// The bytes are built in memory. No level file is written or read.
//
// HOW IT RUNS
//
// tests/build.ps1 compiles it with tests/lighting_table_test.args, the game's own settings and its real chunk code. It prints a line for
// each check and ends "N checks, M failed", with a non-zero result if any failed.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "chunk.hpp"
#include "chunk_palette.hpp"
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

// The level's log: the last line is kept, so a refusal can be seen to say why, and the lines are counted
static char lastLogLine[512] = { 0 };
static int logLines = 0;

void LogErrorStringC(const char * line)
{
	logLines++;
	memset(lastLogLine, 0, sizeof(lastLogLine));
	snprintf(lastLogLine, sizeof(lastLogLine) - 1, "%s", line ? line : "");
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

// A lighting table's chunk: its 12-byte heading, then the width, the number of levels, 5 numbers kept for later, the flags (0: the
// table is in the chunk, not in a file of its own), and tableBytes bytes of table, 1, 2, 3 and on
static size_t const HeadingBytes = 12;
static size_t const NumbersBytes = 32;

alignas(int) static char chunkBytes[256];

static size_t PutTable(int width, int levels, size_t tableBytes)
{
	int const size = (int)(HeadingBytes + NumbersBytes + tableBytes);
	int const numbers[8] = { width, levels, 0, 0, 0, 0, 0, 0 };

	memset(chunkBytes, 0, sizeof(chunkBytes));
	memcpy(chunkBytes, "ENVTXLIT", 8);
	memcpy(chunkBytes + 8, &size, sizeof(size));
	memcpy(chunkBytes + HeadingBytes, numbers, sizeof(numbers));

	for (size_t i = 0; i < tableBytes; i++)
	{
		chunkBytes[HeadingBytes + NumbersBytes + i] = (char)(i + 1);
	}

	return (size_t)size;
}

// The heading and numbers alone: what a chunk whose table doesn't fit really holds
static size_t const LeastBytes = HeadingBytes + NumbersBytes;

// Makes the chunk in a file of its own, as the loader does, and says what came of it: whether the level was refused, how many bytes the
// chunk measures, and, if that's what it should be (the size it was read from for a whole table, 44 for one that isn't), whether
// writing it back gives exactly what's expected: the bytes it was read from, or its heading with a size of 44
struct WhatWasMade
{
	int errorCode;
	size_t measured;
	bool writtenAsExpected;
	int widthWritten;
	int levelsWritten;
};

static WhatWasMade Make(size_t readBytes, bool whole)
{
	File_Chunk file;
	Parent_File = &file;

	memset(lastLogLine, 0, sizeof(lastLogLine));
	file.DynCreate(chunkBytes);

	WhatWasMade what = { file.error_code, 0, false, -99, -99 };
	Environment_TLT_Chunk * const table = dynamic_cast<Environment_TLT_Chunk *>(file.lookup_single_child("ENVTXLIT"));

	if (table)
	{
		what.measured = table->size_chunk();

		if (what.measured == (whole ? readBytes : LeastBytes))
		{
			char * const block = table->make_data_block_from_chunk();

			memcpy(&what.widthWritten, block + HeadingBytes, sizeof(int));
			memcpy(&what.levelsWritten, block + HeadingBytes + 4, sizeof(int));

			if (whole)
			{
				what.writtenAsExpected = memcmp(block, chunkBytes, readBytes) == 0;
			}
			else
			{
				int const size = (int)LeastBytes;

				what.writtenAsExpected = memcmp(block, "ENVTXLIT", 8) == 0 && memcmp(block + 8, &size, sizeof(size)) == 0;
			}

			delete[] block;
		}
	}

	Parent_File = 0;
	return what;
}

static void TestAWholeTable()
{
	puts("1. a whole table");

	size_t const bytes = PutTable(4, 2, 8);
	WhatWasMade const made = Make(bytes, true);

	Check(made.errorCode == 0, "a table of 4 x 2 in a chunk that holds it loads");
	Check(made.measured == bytes && made.writtenAsExpected, "and its chunk measures and writes back exactly the 52 bytes it was read from");
}

static void TestATableThatDoesNotFit(int width, int levels, size_t tableBytes, char const * refused, char const * measured)
{
	size_t const bytes = PutTable(width, levels, tableBytes);
	WhatWasMade const made = Make(bytes, false);

	Check(made.errorCode == CHUNK_FAILED_ON_LOAD_NOT_RECOGNISED && strstr(lastLogLine, "ENVTXLIT") != 0, refused);
	Check(made.measured == LeastBytes && made.writtenAsExpected && made.widthWritten == 0 && made.levelsWritten == 0, measured);
}

// 4. The lines one file writes to say why it's refused. Every table that doesn't fit refuses the level, and the file's other chunks
// go on being read after it
static void TestManyTablesThatDoNotFit()
{
	puts("4. the lines one file writes to say why it's refused");

	int const most = MostRefusalLinesPerFile;
	int const many = most + 12;
	int errorCode = 0;

	PutTable(-1, 1, 0);
	memset(lastLogLine, 0, sizeof(lastLogLine));
	logLines = 0;

	{
		File_Chunk file;
		Parent_File = &file;

		for (int i = 0; i < many; i++)
		{
			file.DynCreate(chunkBytes);
		}

		errorCode = file.error_code;
		Parent_File = 0;
	}   // the file is let go here, as the loader lets go of a refused file, and that's when it says how many more there were

	char what[160];
	char rest[32];

	snprintf(what, sizeof(what), "a file of %d tables that don't fit refuses the level", many);
	Check(errorCode == CHUNK_FAILED_ON_LOAD_NOT_RECOGNISED, what);
	snprintf(what, sizeof(what), "  and writes %d lines and one more, not %d (it wrote %d)", most, many, logLines);
	Check(logLines == most + 1, what);
	snprintf(rest, sizeof(rest), "%d more", many - most);
	snprintf(what, sizeof(what), "  the last of them saying %s weren't written", rest);
	Check(strstr(lastLogLine, rest) != 0, what);
}

int main()
{
	puts("The lighting table test");

	TestAWholeTable();

	puts("2. a table that doesn't fit");
	TestATableThatDoesNotFit(8, 8, 4, "a table of 8 x 8 in a chunk with room for 4 bytes of it refuses the level, and the log says why",
		"and the chunk measures the 44 bytes it holds, written back with a width and a number of levels of 0");

	puts("3. numbers no table can have");
	TestATableThatDoesNotFit(-1, 1, 0, "a width of -1 refuses the level, and the log says why",
		"and the chunk measures 44 bytes, so its writer never counts down from -1");
	TestATableThatDoesNotFit(1, -1, 0, "a number of levels of -1 refuses the level, and the log says why",
		"and the chunk measures 44 bytes");
	TestATableThatDoesNotFit(65536, 65536, 0, "65,536 x 65,536, whose product doesn't fit in a whole number, refuses the level",
		"and the chunk measures 44 bytes");

	TestManyTablesThatDoNotFit();

	printf("%d checks, %d failed\n", checksRun, checksFailed);

	if (checksFailed)
	{
		printf("The lighting table test FAILED: %d check(s)\n", checksFailed);
		return 1;
	}

	puts("The lighting table test passed");
	return 0;
}
