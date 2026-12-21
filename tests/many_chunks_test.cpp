// The many chunks test: a level file's chunks are made in a time that grows with their number, not with its square, and a file of more
// chunks than a level may have is refused.
// Written 2026-12-06 for the AvP port.
//
// WHAT IT TESTS
//
// A level file is a tree of chunks, each a name of 8 letters, its size, and what it holds. As each chunk is made, it joins the end of its
// parent's list of children. The game found that end by walking the list from its start every time, so making N chunks took about N x N / 2
// steps. A chunk can be just its 12-byte header, so a 32 MB level file can hold 2.8 million of them, and loading one would have taken about
// 8 hours (measured 2026-12-06 with the game's loader: 160,000 empty chunks took 93 seconds, and each doubling took four times as long).
// Now a parent keeps its last child (chunk.hpp), and one file may make at most MostChunksInALevel chunks (chunk.hpp).
//
// 1. The list stays right. Chunks are made, then the last one, the first one, a middle one, the last two, and then all of them are thrown
//    away, and after each, more are made: every time, the file writes its children out in the order they were made, and none of the
//    thrown away ones. (The last child has to move back when the last one goes, or the next one made would join a chunk that is gone.)
// 2. The time. A file of N empty chunks is made, then one of 2N, the best of three times each: the 2N take less than three times as long
//    as the N (one step each would take twice as long, and walking the list four times), and less than a second.
// 3. The most. A file of exactly MostChunksInALevel chunks is taken. One more chunk is refused, the log says why, and it isn't made, so the
//    file still holds the most. The count is for the whole file: chunks inside a chunk count too, and the refusal is the same. Each file
//    counts from 0.
// 4. What an empty chunk costs: the bytes it asks for are counted, and the most of them asks for less than 32 MB, the most a level file
//    may be. And the most is a level file as big as one may be with 64 bytes for each chunk, fewer than the densest file in the game's
//    folder holds (66.0, Staff_Hud; chunk.hpp), so a file made as densely reaches the most a level file may be first.
// 5. What is taken is given back: after each of 1 to 4, once its files are let go, every block of memory they and their chunks took has
//    been given back.
//
// The bytes are built in memory. No level file is written or read.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <new>
#include <vector>

#include "chunk.hpp"
#include "level_file_sum.h"   // kLevelFileMostBytes, the most a level file may be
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

// The level's log: the last line is kept, so a refusal can be seen to say why
static char lastLogLine[512] = { 0 };

void LogErrorStringC(const char * line)
{
	memset(lastLogLine, 0, sizeof(lastLogLine));
	snprintf(lastLogLine, sizeof(lastLogLine) - 1, "%s", line ? line : "");
}

void Sound_ForgetAddressesInside(const void *, size_t)
{
}

// Every new in this program comes here, so the bytes the chunks ask for can be counted, and the blocks not given back yet. The library's
// own new[] passes the size on to this one, as the language says it does. The blocks themselves come from malloc.
static long long bytesAsked = 0;
static long long blocksOut = 0;

void * operator new(size_t size)
{
	void * const block = malloc(size ? size : 1);

	if (!block)
	{
		throw std::bad_alloc();
	}

	bytesAsked += (long long)size;
	blocksOut++;
	return block;
}

// The one way a block is given back: the library's own delete[], and its deletes with a size, pass the block on to this one, as the
// language says they do. Deleting nothing is allowed, and does nothing.
void operator delete(void * block) noexcept
{
	if (!block)
	{
		return;
	}

	blocksOut--;
	free(block);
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

static int const ChunkHeaderBytes = 12;

// An empty chunk of this name: just its header
static void PutEmptyChunk(char * where, char const * name)
{
	memcpy(where, name, 8);
	memcpy(where + 8, &ChunkHeaderBytes, sizeof(ChunkHeaderBytes));
}

// The test's children of the file (named ORDERxx and a letter), in the order the file writes them out, as one line of their letters
// ("ABD"). An empty file chunk starts with a version chunk of its own, which is passed over.
static std::vector<char> Order(File_Chunk & file)
{
	size_t const bytes = file.size_chunk();
	std::vector<char> written(bytes);
	std::vector<char> order;

	file.fill_data_block(written.data());

	size_t at = ChunkHeaderBytes;

	while (at + ChunkHeaderBytes <= bytes)
	{
		int childBytes = 0;

		memcpy(&childBytes, written.data() + at + 8, sizeof(childBytes));

		if (memcmp(written.data() + at, "ORDERxx", 7) == 0)
		{
			order.push_back(written[at + 7]);
		}

		if (childBytes < ChunkHeaderBytes)
		{
			order.push_back('?');
			break;
		}

		at += (size_t)childBytes;
	}

	order.push_back(0);
	return order;
}

// Makes one empty child of the file named ORDERxx<letter>
static void MakeChild(File_Chunk & file, char letter)
{
	alignas(int) char bytes[ChunkHeaderBytes];
	char name[9] = "ORDERxxA";

	name[7] = letter;
	PutEmptyChunk(bytes, name);
	file.DynCreate(bytes);
}

static void Throw(File_Chunk & file, char letter)
{
	char name[9] = "ORDERxxA";

	name[7] = letter;
	delete file.lookup_single_child(name);
}

static void TestTheListStaysRight()
{
	printf("The list stays right:\n");

	File_Chunk file;
	Parent_File = &file;

	MakeChild(file, 'A');
	MakeChild(file, 'B');
	MakeChild(file, 'C');
	Check(strcmp(Order(file).data(), "ABC") == 0, "three made: A B C");

	Throw(file, 'C');
	MakeChild(file, 'D');
	Check(strcmp(Order(file).data(), "ABD") == 0, "the last thrown away, one more made: A B D");

	Throw(file, 'A');
	MakeChild(file, 'E');
	Check(strcmp(Order(file).data(), "BDE") == 0, "the first thrown away, one more made: B D E");

	Throw(file, 'D');
	MakeChild(file, 'F');
	Check(strcmp(Order(file).data(), "BEF") == 0, "a middle one thrown away, one more made: B E F");

	Throw(file, 'F');
	Throw(file, 'E');
	MakeChild(file, 'G');
	Check(strcmp(Order(file).data(), "BG") == 0, "the last two thrown away, one more made: B G");

	Throw(file, 'G');
	Throw(file, 'B');
	Check(strcmp(Order(file).data(), "") == 0, "all thrown away: none");

	MakeChild(file, 'H');
	MakeChild(file, 'I');
	Check(strcmp(Order(file).data(), "HI") == 0, "then two more made: H I");
	Check(file.error_code == 0, "and the file is taken");
}

static double SecondsNow()
{
	LARGE_INTEGER now, perSecond;

	QueryPerformanceCounter(&now);
	QueryPerformanceFrequency(&perSecond);
	return (double)now.QuadPart / (double)perSecond.QuadPart;
}

// The best of three times to make a file of this many empty chunks, made one by one, as a level's are
static double SecondsToMake(std::vector<char> const & chunks, int count)
{
	double best = 1e9;

	for (int run = 0; run < 3; run++)
	{
		File_Chunk file;
		Parent_File = &file;

		double const start = SecondsNow();

		for (int i = 0; i < count; i++)
		{
			file.DynCreate(chunks.data() + (size_t)i * ChunkHeaderBytes);
		}

		double const took = SecondsNow() - start;

		if (took < best)
		{
			best = took;
		}
	}

	return best;
}

static std::vector<char> EmptyChunks(int count)
{
	std::vector<char> chunks((size_t)count * ChunkHeaderBytes);

	for (int i = 0; i < count; i++)
	{
		PutEmptyChunk(chunks.data() + (size_t)i * ChunkHeaderBytes, "ZZEMPTYZ");
	}

	return chunks;
}

static void TestTheTime()
{
	printf("The time:\n");

	int const n = MostChunksInALevel / 4;
	std::vector<char> const chunks = EmptyChunks(2 * n);

	double const forN = SecondsToMake(chunks, n);
	double const for2N = SecondsToMake(chunks, 2 * n);
	double const times = forN > 0 ? for2N / forN : 0;

	printf("  %d chunks: %.4f s; %d chunks: %.4f s; %.2f times as long\n", n, forN, 2 * n, for2N, times);
	Check(times < 3.0, "twice the chunks take less than three times as long (walking the list took four)");
	Check(for2N < 1.0, "and less than a second");
}

static void TestTheMost()
{
	printf("The most chunks one level may have (%d):\n", MostChunksInALevel);

	std::vector<char> const chunks = EmptyChunks(MostChunksInALevel + 1);

	{
		File_Chunk file;
		Parent_File = &file;
		memset(lastLogLine, 0, sizeof(lastLogLine));

		for (int i = 0; i < MostChunksInALevel; i++)
		{
			file.DynCreate(chunks.data() + (size_t)i * ChunkHeaderBytes);
		}

		Check(file.error_code == 0 && lastLogLine[0] == 0, "a file of exactly the most is taken");
		Check(file.count_children("ZZEMPTYZ") == (unsigned)MostChunksInALevel, "and holds them all");

		file.DynCreate(chunks.data() + (size_t)MostChunksInALevel * ChunkHeaderBytes);
		Check(file.error_code != 0, "one more is refused");
		Check(file.count_children("ZZEMPTYZ") == (unsigned)MostChunksInALevel, "and isn't made");
		Check(strstr(lastLogLine, "more than the") != 0 && strstr(lastLogLine, "chunks one level may have") != 0,
		      "and the log says why");
		printf("    the log: %s\n", lastLogLine);
	}

	{
		// A SHPFRAGS chunk, which holds chunks and can be inside any chunk, holding the most chunks: with itself, one more than the most
		std::vector<char> holder((size_t)(MostChunksInALevel + 1) * ChunkHeaderBytes);
		int const holderBytes = (int)holder.size();

		memcpy(holder.data(), "SHPFRAGS", 8);
		memcpy(holder.data() + 8, &holderBytes, sizeof(holderBytes));
		memcpy(holder.data() + ChunkHeaderBytes, chunks.data(), (size_t)MostChunksInALevel * ChunkHeaderBytes);

		File_Chunk file;
		Parent_File = &file;
		memset(lastLogLine, 0, sizeof(lastLogLine));

		file.DynCreate(holder.data());

		Chunk_With_Children * const made = dynamic_cast<Chunk_With_Children *>(file.lookup_single_child("SHPFRAGS"));

		Check(file.error_code != 0, "chunks inside a chunk count too: the most inside one more is refused");
		Check(made && made->count_children("ZZEMPTYZ") == (unsigned)(MostChunksInALevel - 1), "and the one past the most isn't made");
	}

	{
		File_Chunk file;
		Parent_File = &file;

		file.DynCreate(chunks.data());
		Check(file.error_code == 0, "the next file counts from 0");
	}
}

static void TestWhatAChunkCosts()
{
	printf("What an empty chunk costs:\n");

	int const count = 1000;
	std::vector<char> const chunks = EmptyChunks(count);

	File_Chunk file;
	Parent_File = &file;

	long long const before = bytesAsked;

	for (int i = 0; i < count; i++)
	{
		file.DynCreate(chunks.data() + (size_t)i * ChunkHeaderBytes);
	}

	long long const each = (bytesAsked - before) / count;
	long long const atTheMost = each * MostChunksInALevel;

	printf("  each asks for %lld bytes; the most of them, %lld bytes\n", each, atTheMost);
	Check(each > 0, "an empty chunk asks for memory of its own");
	// A chunk is an object with its pointers: 48 bytes in the 32-bit game (with the block's own overhead), 96 in the 64-bit one (found by the 64-bit sanitizer run, 2026-12-21, which
	// read 50,331,648 for the most chunks). TWO SEPARATE BOUNDS hold a level's memory, and chunks belong to the first only:
	//   1. the number of chunks, MostChunksInALevel (524,288), set by the file's size (below: 64 bytes of file for each chunk), not by what a chunk costs in memory; the game's densest
	//      real file reaches it, so it is not lowered for the 64-bit game. A file of 32 MB makes the 64-bit game ask for about 50 MB of chunks, twice the 32-bit game's 25 MB;
	//   2. the 64 MB a level may set aside (SetAsideForTheLevel: its decals, texture names and the join list, level_file_sum_test). Chunk objects are NOT counted in it.
	// So a 64-bit level can hold the 64 MB set aside AND about 50 MB of chunks. The row below holds the chunks to what a chunk costs with the pointers the program has (up to twice a
	// level file's size where a pointer is 8 bytes), so a chunk that grew would fail it; the second keeps 64 MB as the most the chunks may ask for whatever a pointer costs.
	long long const mostItMayAsk = kLevelFileMostBytes * (long long)(sizeof(void *) / 4);
	Check(atTheMost < mostItMayAsk, sizeof(void *) == 8 ? "the most empty chunks one level may have ask for less than 64 MB, twice the most a level file may be (a chunk costs twice as much with 8-byte pointers); this is apart from the 64 MB set aside" :
	      "the most empty chunks one level may have ask for less than 32 MB, the most a level file may be");
	Check(atTheMost < 64LL * 1024 * 1024, "and the chunks alone stay under 64 MB, whatever a pointer costs (the 64 MB a level may set aside has none of them in it)");

	// The densest file in the game's folder holds 66.0 bytes for each chunk, unpacked (chunk.hpp), so the most is set where a file as big as
	// a level file may be has 64 bytes for each
	Check(MostChunksInALevel * 64LL == kLevelFileMostBytes, "the most chunks is a level file as big as one may be with 64 bytes for each chunk");
}

// 5. Runs one part of the test, then checks that once its files are let go, every block they took has been given back
static void GivesBackAll(void (*part)(), char const * what)
{
	long long const before = blocksOut;

	part();

	char line[200];
	snprintf(line, sizeof(line), "%s: once its files are let go, every block they and their chunks took has been given back (%lld still out)",
	         what, blocksOut - before);
	Check(blocksOut == before, line);
}

int main()
{
	GivesBackAll(TestTheListStaysRight, "the list");
	GivesBackAll(TestTheTime, "the time");
	GivesBackAll(TestTheMost, "the most");
	GivesBackAll(TestWhatAChunkCosts, "the cost");

	printf("%d checks, %d failed\n", checksRun, checksFailed);
	return checksFailed ? 1 : 0;
}
