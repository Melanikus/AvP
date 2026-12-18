// The test of the layout stamp in a saved game (avpx/game/levels/save_layout.h). Written 2026-12-15 by Melanikus for the AvP port (the Linux build: a save
// from a build that doesn't match is refused whole, with a plain message).
//
// WHAT IT TESTS
//
// - save_layout.h on its own: the layout id this build gets from its own types (and, on the Windows 32-bit build, that it is the number every
//   save made before the stamp stands for), the stamp as bytes (lowest first), a stamp read from a save as hostile input (its size), who writes
//   one, and the decision a load makes (SaveLayout_Judge): a save with no stamp is a Windows 32-bit save and loads only on a build that is
//   one; a stamp of this build's layout loads and is passed over; a stamp of another layout, or one that isn't the size of a stamp, refuses
//   the WHOLE save, passes over nothing, and the log line says why with the two numbers.
// - By reading the game's source: a new save writes the stamp right after the level record, and only on a build that writes one; a load
//   reads it before any block, and a refusal stops the load; a stamp anywhere else stops the load; the block's number is the last, so every
//   block an older save holds keeps its number.
//
// HOW IT RUNS
//
// tests/build.ps1 compiles this with tests/save_layout_test.args, and the program gives back a non-zero result if any check failed. It needs
// no game files.

#include <stdio.h>
#include <string.h>

#include <string>

#include "save_layout.h"
#include "source_slice.h"

static int checksFailed = 0;
static int checksRun = 0;

static void Check(bool passed, const char *what)
{
	checksRun++;
	printf("  %s  %s\n", passed ? "ok    " : "FAILED", what);

	if (!passed)
	{
		checksFailed++;
	}
}

static void Check(bool passed, const std::string &what)
{
	Check(passed, what.c_str());
}

static bool HasIn(const std::string &text, const char *piece)
{
	return text.find(piece) != std::string::npos;
}

// ---- The id, the bytes, who writes one

static void TestTheId()
{
	puts("1. the layout id, the stamp's bytes, who writes one");

	uint32_t const mine = SaveLayout_ThisBuildsId();

	// Each bit says what this build's types are like, worked out here again straight from the types, not from the header's own words
	struct DoubleAfterChar { char c; double d; };
	struct MixedBits { unsigned short a : 12; unsigned char b : 1; unsigned short c : 3; };
	Check((mine >> 16) == kSaveLayoutFormat, "the format is in the top half");
	Check(((mine & 0x01) != 0) == (sizeof(void *) == 8), "bit 0 says a pointer is 8 bytes");
	Check(((mine & 0x02) != 0) == (sizeof(long) == 8), "bit 1 says a long is 8 bytes");
	Check(((mine & 0x04) != 0) == (offsetof(DoubleAfterChar, d) == 8), "bit 2 says a double sits on a multiple of 8 in a struct");
	Check(((mine & 0x08) != 0) == (sizeof(MixedBits) > 2), "bit 3 says bit-fields of two types are not packed together");
	Check(((mine & 0x10) != 0) == (static_cast<char>(-1) > 0), "bit 4 says a plain char is unsigned");
	Check(((mine & 0x20) != 0) == (sizeof(SaveLayoutProbe::PlainEnum) == 4), "bit 5 says an enum is 4 bytes");
	Check((mine & 0xFFC0) == 0, "no other bit is set");

	// The number every save made before the stamp stands for: the Windows 32-bit game (MSVC x86, built with /J, as the game is)
	Check(kSaveLayoutWindows32Id == 0x0001003C, "the Windows 32-bit layout id is 0001003C: a pointer 4, a long 4, a double on 8, bit-fields apart, an unsigned char, an enum 4");
#if defined(_MSC_VER) && defined(_M_IX86)
	Check(mine == kSaveLayoutWindows32Id, "and the Windows 32-bit build has it as its own");
	Check(!SaveLayout_WritesAStamp(mine), "so it writes no stamp, and its saves are the bytes they always were");
#else
	Check(true, "(this is not the Windows 32-bit build: its own id is not held to the Windows 32-bit number)");
#endif

	// A build of another layout writes one
	Check(SaveLayout_WritesAStamp(0x0001003F), "a 64-bit build with the same rules otherwise (0001003F) writes a stamp");
	Check(SaveLayout_WritesAStamp(0x0001002C), "so does a Windows 32-bit build with a signed plain char (0001002C)");
	Check(!SaveLayout_WritesAStamp(kSaveLayoutWindows32Id), "only the Windows 32-bit layout writes none");

	// The bytes: the lowest first, whatever the machine
	SaveLayoutRecord record;
	SaveLayout_Make(0x0001003F, &record);
	Check(record.id[0] == 0x3F && record.id[1] == 0x00 && record.id[2] == 0x01 && record.id[3] == 0x00, "a stamp is the id's bytes, the lowest first");
	uint32_t back = 0;
	Check(SaveLayout_Read(&record, sizeof(record), &back) == kSaveLayoutRead && back == 0x0001003F, "and reads back as the same number");
}

// ---- A stamp read from a save is hostile input

static void TestReading()
{
	puts("2. a stamp read from a save");

	uint8_t bytes[16];
	memset(bytes, 0xAB, sizeof(bytes));
	uint32_t id = 0x12345678;

	Check(SaveLayout_Read(bytes, 4, &id) == kSaveLayoutRead && id == 0xABABABABu, "exactly 4 bytes are read, whatever they say");

	size_t const refusedSizes[] = { 0, 1, 3, 5, 8, 12, 16 };
	bool allRefused = true;

	for (size_t i = 0; i < sizeof(refusedSizes) / sizeof(refusedSizes[0]); i++)
	{
		id = 0x12345678;
		allRefused = allRefused && SaveLayout_Read(bytes, refusedSizes[i], &id) == kSaveLayoutWrongSize && id == 0;
	}

	Check(allRefused, "any other size is refused, and the number is 0 then");
	id = 0x12345678;
	Check(SaveLayout_Read(NULL, 4, &id) == kSaveLayoutWrongSize && id == 0, "no bytes at all are refused");
	Check(SaveLayout_Read(bytes, 4, NULL) == kSaveLayoutWrongSize, "so is nowhere to put the number");
	Check(SaveLayout_RefusalWords(kSaveLayoutWrongSize) != SaveLayout_RefusalWords(kSaveLayoutRead) &&
		!SaveLayout_RefusalWords(static_cast<SaveLayoutRefusal>(99)).empty(), "each refusal has words of its own, and a value that isn't one still has words");
}

// ---- What a load does

static bool OnlyHexAndOurWords(const std::string &words)
{
	// The log's words are the game's own, plus numbers made as 8 hex digits: nothing else may be in them, so no text of a save ever is
	return words.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789ABCDEF ,.()':-") == std::string::npos;
}

static void TestJudging()
{
	puts("3. what a load does with a save");

	uint32_t const windows32 = kSaveLayoutWindows32Id;   // 0001003C
	uint32_t const linux64 = 0x0001003F;

	// No stamp: a Windows 32-bit save
	SaveLayoutVerdict v = SaveLayout_Judge(false, 0, NULL, 0, windows32);
	Check(v.loads && v.consumed == 0 && HasIn(v.words, "has no layout stamp") && HasIn(v.words, "Windows 32-bit") && HasIn(v.words, "0001003C"),
		"a save with no stamp loads on the Windows 32-bit build, as every save always did, and the log says so");

	v = SaveLayout_Judge(false, 0, NULL, 0, linux64);
	Check(!v.loads && v.consumed == 0 && HasIn(v.words, "not loaded") && HasIn(v.words, "another layout") && HasIn(v.words, "0001003C") &&
		HasIn(v.words, "0001003F") && HasIn(v.words, "as it has no stamp"),
		"the same save is refused whole on a 64-bit build, and the log says why, with both numbers");

	// A stamp of this build's own layout
	SaveLayoutRecord record;
	SaveLayout_Make(linux64, &record);
	v = SaveLayout_Judge(true, 12, &record, sizeof(record), linux64);
	Check(v.loads && v.consumed == 12 && HasIn(v.words, "its layout stamp is this build's") && HasIn(v.words, "0001003F"),
		"a stamp of this build's layout loads, and its block (12 bytes) is passed over");

	// A stamp of another layout
	SaveLayout_Make(linux64, &record);
	v = SaveLayout_Judge(true, 12, &record, sizeof(record), windows32);
	Check(!v.loads && v.consumed == 0 && HasIn(v.words, "not loaded") && HasIn(v.words, "another layout") && HasIn(v.words, "the save's is 0001003F") &&
		HasIn(v.words, "this build's is 0001003C") && !HasIn(v.words, "as it has no stamp"),
		"a stamp of another layout refuses the WHOLE save: nothing is passed over, and the log gives the save's number and this build's");

	SaveLayout_Make(0x00000000, &record);
	v = SaveLayout_Judge(true, 12, &record, sizeof(record), windows32);
	Check(!v.loads && v.consumed == 0, "a stamp of 0, which no build has, refuses it too");
	SaveLayout_Make(0xFFFFFFFF, &record);
	v = SaveLayout_Judge(true, 12, &record, sizeof(record), linux64);
	Check(!v.loads && v.consumed == 0 && HasIn(v.words, "FFFFFFFF"), "and so does a stamp of all ones, named in the log in hex");

	// A stamp that isn't the size of one
	uint8_t bytes[16];
	memset(bytes, 0x41, sizeof(bytes));
	bool allRefused = true;
	bool wordsAreOurs = true;

	for (size_t size = 0; size <= 16; size++)
	{
		if (size == 4)
		{
			continue;
		}

		v = SaveLayout_Judge(true, size + 8, bytes, size, windows32);
		allRefused = allRefused && !v.loads && v.consumed == 0 && HasIn(v.words, "not loaded") && HasIn(v.words, "isn't the size a stamp is");
		wordsAreOurs = wordsAreOurs && OnlyHexAndOurWords(v.words);
	}

	Check(allRefused, "a stamp block of any size but 4 refuses the whole save, whatever is in it");
	v = SaveLayout_Judge(true, 12, NULL, 4, windows32);
	Check(!v.loads && v.consumed == 0, "a stamp with no bytes to read refuses it");

	// The words never carry text of a save
	SaveLayout_Make(0x41414141, &record);
	v = SaveLayout_Judge(true, 12, &record, sizeof(record), windows32);
	Check(!v.loads && OnlyHexAndOurWords(v.words) && wordsAreOurs && HasIn(v.words, "41414141"),
		"the log's words are the game's own and numbers it made itself in hex: a save's bytes are never copied into them");
	Check(SaveLayout_Hex(0) == "00000000" && SaveLayout_Hex(0x0001003C) == "0001003C" && SaveLayout_Hex(0xABCDEF01u) == "ABCDEF01", "a number is 8 hex digits");
}

// ---- Where the game writes and reads it (read, not run: a save needs the whole game)

static std::string ReadSource(const char *name)
{
	FILE *file = fopen(name, "rb");
	std::string text;

	if (!file)
	{
		return text;
	}

	char block[4096];
	size_t got = 0;

	while ((got = fread(block, 1, sizeof(block), file)) > 0)
	{
		for (size_t i = 0; i < got; i++)
		{
			if (block[i] != '\r')
			{
				text += block[i];
			}
		}
	}

	fclose(file);
	return text;
}

static void FailedSlice(const std::string &why)
{
	Check(false, why);
}

static void TestTheGame()
{
	puts("4. where the game writes the stamp and holds a load to it (by reading the source)");

	std::string const savegame = ReadSource("avpx/game/levels/savegame.cpp");
	std::string const header = ReadSource("avpx/game/levels/savegame.h");
	Check(savegame.size() > 20000 && !header.empty(), "savegame.cpp and savegame.h were found and read");

	// The block's number is the last, so every block an older save holds keeps its number
	Check(HasIn(header.c_str(), "\tSaveBlock_LevelIdentity,\n") && HasIn(header.c_str(), "\tSaveBlock_LayoutStamp,\n}SAVE_BLOCK_TYPE;"),
		"the stamp's block is the last kind, after every kind an older save can hold, the level record's too");

	// A new save writes it right after the level record, and only a build that isn't the Windows 32-bit one
	std::string const saving = SourceSlice(savegame, "void SaveGame()\n{", "\n}\n", kSliceEndAfterTheStart, FailedSlice);
	size_t const record = saving.find("SaveLevelIdentity();");
	size_t const stamp = saving.find("SaveLayoutStamp();");
	size_t const others = saving.find("SaveDeadStrategies();");
	Check(record != std::string::npos && stamp != std::string::npos && others != std::string::npos && record < stamp && stamp < others,
		"a new save writes the stamp right after the level record, before any other block");

	std::string const writing = SourceSlice(savegame, "static void SaveLayoutStamp(void)\n{", "\n}\n", kSliceEndAfterTheStart, FailedSlice);
	Check(HasIn(writing.c_str(), "if (!SaveLayout_WritesAStamp(mine))\n\t{\n\t\treturn;\n\t}") && HasIn(writing.c_str(), "SaveLayout_ThisBuildsId()") &&
		HasIn(writing.c_str(), "block->header.type = SaveBlock_LayoutStamp;") && HasIn(writing.c_str(), "block->header.size = sizeof(*block);") &&
		HasIn(writing.c_str(), "SaveLayout_Make(mine, &block->record);"),
		"it's this build's own id, in a block of exactly its size, and the Windows 32-bit build writes none");

	// A load reads it right after the level record, before any block, and a refusal stops the load
	std::string const loading = SourceSlice(savegame, "void LoadSavedGame()\n{", "\n}\n", kSliceEndAfterTheStart, FailedSlice);
	size_t const level = loading.find("if (!terminal_error && !TheSaveIsForThisLevel(save_slot->CustomMapName[0] != 0))");
	size_t const layout = loading.find("if (!terminal_error && !TheSaveIsOfThisLayout())\n\t{\n\t\tterminal_error = TRUE;\n\t}");
	size_t const blocks = loading.find("while(LoadInfo.BufferSpaceLeft && !terminal_error)");
	Check(level != std::string::npos && layout != std::string::npos && blocks != std::string::npos && level < layout && layout < blocks,
		"a load is held to the stamp right after the level record, before any block is loaded, and a refusal stops the load");
	Check(HasIn(loading.c_str(), "case SaveBlock_LayoutStamp :\n\t\t\t\tLogString(\"save: not loaded: its layout stamp isn't where the game writes it\");\n\t\t\t\tterminal_error = TRUE;"),
		"a stamp anywhere else stops the load");

	std::string const holding = SourceSlice(savegame, "static bool TheSaveIsOfThisLayout(void)\n{", "\n}\n", kSliceEndAfterTheStart, FailedSlice);
	Check(HasIn(holding.c_str(), "header->type == SaveBlock_LayoutStamp") && HasIn(holding.c_str(), "SaveLayout_Judge(stampIsNext,") &&
		HasIn(holding.c_str(), "SaveLayout_ThisBuildsId()"), "the load asks save_layout.h, with this build's own id");
	Check(HasIn(holding.c_str(), "LogString(verdict.words);\n\n\tif (!verdict.loads)\n\t{\n\t\treturn false;\n\t}"),
		"the verdict's line goes to the log, and a refusal is the whole save refused");
	Check(HasIn(holding.c_str(), "if (stampIsNext && (header->size < (int)sizeof(SAVE_BLOCK_HEADER) || header->size > LoadInfo.BufferSpaceLeft))"),
		"a stamp block whose size doesn't fit in the save is refused before it is read");
}

int main()
{
	TestTheId();
	TestReading();
	TestJudging();
	TestTheGame();

	printf("%d checks, %d failed\n", checksRun, checksFailed);

	if (checksFailed)
	{
		return 1;
	}

	puts("All checks passed");
	return 0;
}
