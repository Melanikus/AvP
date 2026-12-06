// The bit number test: a number from a level file that picks one bit of a 32-bit number has to be 0 to 31.
// Written 2026-12-06 for the AvP port.
//
// WHAT IT TESTS
//
// A switch's security level (an AVPSTRAT chunk's binary or multi switch, strategy_chunk.cpp) picks one bit of the player's clearances,
// a 32-bit number: the game asks for 1<<level (inventory.cpp, ReturnPlayerSecurityClearance), whose only check was a GLOBALASSERT, which
// a release build leaves out. A shift by less than 0, or by 32 or more, is undefined in C++. Every one of the 1,174 switches in the
// game's own 93 level files has level 0, which means it needs no clearance. So a level is refused if a switch's level isn't 0 to 31.
//
// A placed hierarchy's point number is the same: each of its points picks one bit of a keyframe's flags, as 1<<point
// (object_setup.cpp), and both of the game's own are 0. A track's point numbers are only compared with the point it has reached, so a
// track keeps any (the game's own run from 0 to 4).
//
// 1. A binary switch of level 0 and one of level 31 are read with no error.
// 2. One of level 32 and one of level -1 are refused.
// 3. The same for a multi switch: 31 is read, 32 and -1 are refused.
// 4. A hierarchy with a point at 0, and one at 31, is read; one at 32, and one at -1, is refused.
// 5. A track with a point at 40 is still read.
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

// Puts a number at the end of the bytes
static void PutNumber(std::vector<char> & bytes, int number)
{
	size_t const at = bytes.size();

	bytes.resize(at + sizeof(number));
	memcpy(&bytes[at], &number, sizeof(number));
}

// An AVPSTRAT chunk's bytes after its header: its index and a spare number, then a strategy of this kind, with its two other numbers 0
static std::vector<char> StrategyBytes(int kind)
{
	std::vector<char> bytes;

	PutNumber(bytes, 3);
	PutNumber(bytes, 0);
	PutNumber(bytes, kind);
	PutNumber(bytes, 0);
	PutNumber(bytes, 0);

	return bytes;
}

// A binary switch of this security level: its flags, mode and time, its level, and the one switch it sets off (an ID and a request),
// 40 bytes in all (BinSwitchStrategy)
static std::vector<char> BinarySwitch(int level)
{
	std::vector<char> bytes = StrategyBytes(StratBinSwitch);

	PutNumber(bytes, 0);
	PutNumber(bytes, 0);
	PutNumber(bytes, 0);
	PutNumber(bytes, level);
	PutNumber(bytes, 0);
	PutNumber(bytes, 0);
	PutNumber(bytes, 0);

	return bytes;
}

// A multi switch of this security level: its rest state, mode and time, its level, no switches to set off and none linked, and its
// last two numbers, 44 bytes in all (MultiSwitchStrategy). Its flags say it's in the format of today, so nothing is converted.
static std::vector<char> MultiSwitch(int level)
{
	std::vector<char> bytes = StrategyBytes(StratMultiSwitch);

	PutNumber(bytes, 0);
	PutNumber(bytes, 0);
	PutNumber(bytes, 0);
	PutNumber(bytes, level);
	PutNumber(bytes, 0);
	PutNumber(bytes, 0);
	PutNumber(bytes, 0);
	PutNumber(bytes, MultiSwitchFlag_SwitchUpdated);

	return bytes;
}

// A hierarchy or a track (kind) with one point, at this number, that sets nothing off: the list of points, the point's number, a spare
// number and its empty list of what it sets off, then two spare numbers, 36 bytes in all (HierarchyStrategy, TrackStrategy)
static std::vector<char> OnePoint(int kind, int point)
{
	std::vector<char> bytes = StrategyBytes(kind);

	PutNumber(bytes, 1);
	PutNumber(bytes, point);
	PutNumber(bytes, 0);
	PutNumber(bytes, 0);
	PutNumber(bytes, 0);
	PutNumber(bytes, 0);

	return bytes;
}

// Reads the bytes as an AVPSTRAT chunk of a file of its own, and says whether the file is still whole afterwards
static bool ReadWithNoError(std::vector<char> const & bytes)
{
	File_Chunk file;
	Parent_File = &file;

	{
		// Held here, after the file: it is deleted first, and takes itself off the file's list as it goes (Chunk::~Chunk)
		std::unique_ptr<AVP_Strategy_Chunk> const strategy(new AVP_Strategy_Chunk(&file, bytes.data(), bytes.size()));
	}

	bool const whole = file.error_code == 0;

	Parent_File = 0;
	return whole;
}

int main()
{
	puts("The bit number test");

	puts("1. a binary switch of level 0, and of 31");
	Check(ReadWithNoError(BinarySwitch(0)), "level 0, the level of every switch in the game's own levels, is read with no error");
	Check(ReadWithNoError(BinarySwitch(31)), "and so is 31, the last bit there is");

	puts("2. a binary switch of level 32, and of -1");
	Check(!ReadWithNoError(BinarySwitch(32)), "level 32 is refused: 1<<32 is undefined");
	Check(!ReadWithNoError(BinarySwitch(-1)), "and so is -1");

	puts("3. a multi switch of level 31, 32 and -1");
	Check(ReadWithNoError(MultiSwitch(31)), "level 31 is read with no error");
	Check(!ReadWithNoError(MultiSwitch(32)), "level 32 is refused");
	Check(!ReadWithNoError(MultiSwitch(-1)), "and so is -1");

	puts("4. a hierarchy with a point at 0, 31, 32 and -1");
	Check(ReadWithNoError(OnePoint(StratHierarchy, 0)), "a point at 0, as in the game's own levels, is read with no error");
	Check(ReadWithNoError(OnePoint(StratHierarchy, 31)), "and so is one at 31");
	Check(!ReadWithNoError(OnePoint(StratHierarchy, 32)), "a point at 32 is refused: 1<<32 is undefined");
	Check(!ReadWithNoError(OnePoint(StratHierarchy, -1)), "and so is one at -1");

	puts("5. a track with a point at 40");
	Check(ReadWithNoError(OnePoint(StratTrack, 40)), "a track's point numbers aren't bits, so one at 40 is still read");

	printf("%d checks, %d failed\n", checksRun, checksFailed);
	return checksFailed ? 1 : 0;
}
