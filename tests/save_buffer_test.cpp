// The test for the buffer a saved game is built in (avpx/game/levels/save_buffer.h). Written 2026-12-18 for the AvP port.
//
// THE BUG. Each part of the game that saves something asks GetPointerForSaveBlock (savegame.cpp) for room for its block, and writes its
// whole block where the pointer it gets says, without looking any further. The buffer's growth was worked out in int: a block size that,
// added to what the buffer already held, went past what an int holds wrapped round to a small number, the buffer grew too little, and
// the pointer came back with less room after it than the block, which was then written past the buffer's end. A buffer of nearly 2 GB was
// rounded up past what an int holds, and handed to ReallocMem as a size below zero. And what ReallocMem gave back was used unchecked.
//
// WHAT IT TESTS
//
// save_buffer.h's SaveBuffer_Take, with the test's own allocator (below), which uses realloc, counts what it is asked for, and refuses
// when the test says so, and the test's own StopGameOutOfMemory, which notes that it was called and comes back (the game's never does):
//   1. ordinary growth: a first block grows the buffer to one step (100,000 bytes); blocks that fit take no new memory; the next block
//      that doesn't fit grows it by a step, and what was written before is still there; a block bigger than a step grows it past it;
//   2. a block size that wraps an int round once added to what the buffer holds (0xFFFFFF00, as an unsigned int, after 1,000 bytes)
//      stops the game, and no pointer comes back;
//   3. a block that would take the buffer to the most (2^31 - 1 bytes) asks the allocator for no more than the most; refused, the game
//      stops, and the buffer is as it was;
//   4. one byte past the most stops the game before the allocator is asked at all;
//   5. an allocator that refuses an ordinary growth: the game stops, no pointer comes back, and the buffer is as it was;
//   6. after every pointer that comes back, the buffer holds at least the size asked for after it;
// and, by reading the source, because savegame.cpp needs the whole game to run:
//   7. GetPointerForSaveBlock hands over to SaveBuffer_Take, savegame.cpp's buffer is a SaveBuffer, and nothing else in savegame.cpp
//      grows it.
//
// HOW IT RUNS
//
// tests/build.ps1 compiles this, and the program gives back a non-zero result if any check failed. Run it from the top of the repository:
// that's where the source it reads is found from. It asks for no more than 300,000 bytes of real memory: every bigger size is refused.
//
// RED FIRST: with save_buffer.h holding savegame.cpp's old GetPointerForSaveBlock (its int arithmetic, ReallocMem's answer unchecked)
// and savegame.cpp as it was, checks 2, 3, 5, 6 and 7 fail. Check 4 too: the old code asked the allocator for a size it got from an int
// below zero.
#include "save_buffer.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fstream>
#include <sstream>
#include <string>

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

// ---- The test's own allocator and stop, in place of our_mem.cpp's (mem3dc.h declares both)

// What the allocator was asked for last, how many times, and whether it refuses: a refused ask gives back NULL, as realloc does
static size_t lastAsked = 0;
static int timesAsked = 0;
static bool refuse = false;

// Sizes above this are always refused: the test never takes real memory that big
static const size_t kMostRealBytes = 300000;

void *ReallocMem(void *block, size_t size)
{
	lastAsked = size;
	timesAsked++;

	if (refuse || size > kMostRealBytes)
	{
		return NULL;
	}

	return realloc(block, size);
}

// Whether the game would have stopped, and for how many bytes. The game's never comes back; this one does, so the test can look.
static int timesStopped = 0;
static size_t stoppedFor = 0;

void StopGameOutOfMemory(size_t size)
{
	timesStopped++;
	stoppedFor = size;
}

static void StartAgain(SaveBuffer &buffer)
{
	free(buffer.BufferStart);
	memset(&buffer, 0, sizeof(buffer));
	lastAsked = 0;
	timesAsked = 0;
	refuse = false;
	timesStopped = 0;
	stoppedFor = 0;
}

// Check 6, after every pointer that comes back: it is inside the buffer, with at least size bytes of the buffer after it
static bool RoomIsThere(const SaveBuffer &buffer, const void *room, size_t size)
{
	const char *const at = (const char *)room;

	if (!at || !buffer.BufferStart || at < buffer.BufferStart || at > buffer.BufferStart + buffer.BufferSize)
	{
		return false;
	}

	return (size_t)(buffer.BufferStart + buffer.BufferSize - at) >= size;
}

// Whether two buffers are the same, field by field (a whole-struct compare would read the padding a 64-bit build puts after the ints)
static bool SameBuffer(const SaveBuffer &a, const SaveBuffer &b)
{
	return a.BufferStart == b.BufferStart && a.BufferPos == b.BufferPos && a.BufferSize == b.BufferSize && a.BufferSpaceLeft == b.BufferSpaceLeft &&
		a.BufferSpaceUsed == b.BufferSpaceUsed;
}

static void TestOrdinaryGrowth()
{
	printf("1. ordinary growth\n");
	SaveBuffer buffer = {0, 0, 0, 0, 0};

	void *const first = SaveBuffer_Take(buffer, 10);
	Check(first != NULL && first == buffer.BufferStart, "a first block of 10 bytes comes back at the buffer's start");
	Check(RoomIsThere(buffer, first, 10), "with its 10 bytes there");
	Check(buffer.BufferSize == 100000 && buffer.BufferSpaceUsed == 10 && buffer.BufferSpaceLeft == 99990, "the buffer grew to one step, 10 used");

	if (first)
	{
		memset(first, 'A', 10);
	}

	const int askedBefore = timesAsked;
	void *const filling = SaveBuffer_Take(buffer, 99990);
	Check(timesAsked == askedBefore, "a block that fits takes no new memory");
	Check(filling == buffer.BufferStart + 10 && buffer.BufferSpaceLeft == 0, "and comes back right after the first, filling the buffer");
	Check(RoomIsThere(buffer, filling, 99990), "with its 99,990 bytes there");

	void *const next = SaveBuffer_Take(buffer, 1);
	Check(lastAsked == 200000 && buffer.BufferSize == 200000, "the next byte grows the buffer by a step, to 200,000");
	Check(next == buffer.BufferStart + 100000 && RoomIsThere(buffer, next, 1), "and comes back where the full buffer ended");
	Check(buffer.BufferStart && memcmp(buffer.BufferStart, "AAAAAAAAAA", 10) == 0, "what was written before is still there");
	Check(timesStopped == 0, "and nothing stopped the game");
	StartAgain(buffer);

	void *const big = SaveBuffer_Take(buffer, 250000);
	Check(lastAsked == 300000 && buffer.BufferSize == 300000 && RoomIsThere(buffer, big, 250000), "a block of 250,000 bytes grows a new buffer to 300,000");
	StartAgain(buffer);
}

static void TestASizeThatWrapsRound()
{
	printf("2. a size that wraps an int round\n");
	SaveBuffer buffer = {0, 0, 0, 0, 0};
	SaveBuffer_Take(buffer, 1000);
	const SaveBuffer before = buffer;

	// What GetPointerForSaveBlock is handed is an unsigned int; this one, added to 1,000 in 32 bits, comes to 744
	const unsigned int wraps = 0xFFFFFF00u;
	void *const room = SaveBuffer_Take(buffer, wraps);
	Check(timesStopped == 1, "the game stops");
	Check(room == NULL, "and no pointer comes back");
	Check(room == NULL || RoomIsThere(buffer, room, wraps), "(6) no pointer comes back with less room after it than 0xFFFFFF00 bytes");
	Check(SameBuffer(buffer, before), "the buffer is as it was");
	StartAgain(buffer);
}

static void TestTheMost()
{
	printf("3. a block that takes the buffer to the most\n");
	SaveBuffer buffer = {0, 0, 0, 0, 0};
	SaveBuffer_Take(buffer, 10);
	const SaveBuffer before = buffer;

	void *const room = SaveBuffer_Take(buffer, (size_t)INT_MAX - 10);
	Check(timesAsked == 2 && lastAsked == (size_t)INT_MAX, "the allocator is asked for the most, 2,147,483,647 bytes, and no more");
	Check(timesStopped == 1 && stoppedFor == (size_t)INT_MAX, "refused, the game stops, for that many bytes");
	Check(room == NULL, "no pointer comes back");
	Check(room == NULL || RoomIsThere(buffer, room, (size_t)INT_MAX - 10), "(6) no pointer comes back with less room after it than it asked for");
	Check(SameBuffer(buffer, before), "the buffer is as it was, its memory still its own");
	StartAgain(buffer);

	printf("4. one byte past the most\n");
	SaveBuffer_Take(buffer, 10);
	const int askedBefore = timesAsked;
	void *const past = SaveBuffer_Take(buffer, (size_t)INT_MAX - 9);
	Check(timesStopped == 1 && timesAsked == askedBefore, "the game stops before the allocator is asked");
	Check(past == NULL, "and no pointer comes back");
	StartAgain(buffer);
}

static void TestARefusingAllocator()
{
	printf("5. an allocator that refuses\n");
	SaveBuffer buffer = {0, 0, 0, 0, 0};
	refuse = true;

	void *const room = SaveBuffer_Take(buffer, 10);
	Check(timesStopped == 1 && stoppedFor == 100000, "a first block the allocator refuses stops the game, for the step it asked for");
	Check(room == NULL, "no pointer comes back");
	Check(buffer.BufferStart == NULL && buffer.BufferSize == 0 && buffer.BufferSpaceLeft == 0 && buffer.BufferSpaceUsed == 0, "the buffer is as it was: empty, with no room it doesn't have");
	StartAgain(buffer);

	SaveBuffer_Take(buffer, 99999);
	const SaveBuffer before = buffer;
	refuse = true;
	void *const growing = SaveBuffer_Take(buffer, 2);
	Check(timesStopped == 1 && growing == NULL, "a growth the allocator refuses stops the game, and no pointer comes back");
	Check(SameBuffer(buffer, before), "the buffer is as it was, its memory still its own");
	StartAgain(buffer);
}

static std::string ReadSource(const char *path)
{
	std::ifstream file(path, std::ios::binary);
	std::stringstream text;
	text << file.rdbuf();
	return text.str();
}

static void TestTheSaveUsesIt()
{
	printf("7. savegame.cpp grows its buffer only through SaveBuffer_Take\n");
	const std::string source = ReadSource("avpx/game/levels/savegame.cpp");
	Check(!source.empty(), "avpx/game/levels/savegame.cpp is read (the test runs from the top of the repository)");

	const size_t function = source.find("void* GetPointerForSaveBlock(unsigned int size)\r\n{");
	const size_t functionLf = source.find("void* GetPointerForSaveBlock(unsigned int size)\n{");
	const size_t at = function != std::string::npos ? function : functionLf;
	const size_t end = at == std::string::npos ? std::string::npos : source.find("\n}", at);
	const std::string body = end == std::string::npos ? std::string() : source.substr(at, end - at);

	Check(body.find("return SaveBuffer_Take(SaveInfo, size);") != std::string::npos, "GetPointerForSaveBlock hands over to SaveBuffer_Take");
	Check(source.find("static SaveBuffer SaveInfo") != std::string::npos, "savegame.cpp's buffer is a SaveBuffer");
	Check(source.find("ReallocMem(SaveInfo") == std::string::npos && source.find("SaveInfo.BufferSize =") == std::string::npos, "nothing else in savegame.cpp grows it");
}

int main()
{
	TestOrdinaryGrowth();
	TestASizeThatWrapsRound();
	TestTheMost();
	TestARefusingAllocator();
	TestTheSaveUsesIt();

	printf("%d checks, %d failed\n", checksRun, checksFailed);
	printf("%s\n", checksFailed ? "SOME CHECKS FAILED" : "all checks passed");
	return checksFailed ? 1 : 0;
}
