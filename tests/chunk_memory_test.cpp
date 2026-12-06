// A test that level chunks give back exactly the memory they took, in the right way.
// Written 2026-11-04 by Melanikus for the AvP port.
//
// WHAT IT TESTS
//
// C++ has two ways to ask for memory: new, for one thing, and new[], for a list. Each has its own way back: delete and
// delete[]. Mixing them is against the rules of the language. It can pass unnoticed for years, because on many
// compilers a list of plain numbers goes back the same way as a single thing, and then a new compiler or a new kind of
// data turns it into damaged memory.
//
// Some level chunks mixed the two, and one kept two lists and never gave them back. This test gives the game's real
// chunks the bytes a level file would, destroys them, and checks two things: every block came back, and each came back
// the way it was asked for.
//
// A shape's lists are checked the same way (added 2026-12-06). A shape keeps its points, polygons, normals, texture coordinates and
// texture names in lists of its own (ChunkShape, chunk_type.hpp), made by the chunks that read them (chunk_shape.cpp). The list of
// texture names came back only name by name, never the list itself; a second chunk of one kind of list put a list of its own in
// place of the first, which then never came back, and an animation frame's second list the same; and a shape given another shape's
// lists never gave back the names it had. A shape, a part of a shape (a sub-shape) and an animation are read from bytes as a level
// file holds them, each in a file of its own, and let go with the file.
//
// And the time a shape of many list chunks of one kind takes to read (added 2026-12-06). Every one after the first is kept as plain
// bytes, and finding whether its shape already had one walked all the shape's chunks each time, so the time grew with the square of
// their number. It is timed against a shape of as many chunks of a name nothing reads. So are as many list chunks after as many chunks
// nothing reads, the case where each would look past all those for the first of its kind: the look stops once the level is refused.
//
// And an animation's frames (added 2026-12-06). A frame's chunks make its lists of points and normals, and its name, and the
// animation takes them as each frame is made. An animation that stops before the last frame, or is thrown away, never took the rest,
// and nothing gave them back: nor a second data chunk's name, in an animation or in a frame, which the animation never takes.
//
// HOW IT WORKS
//
// A C++ program may supply its own new and delete, and then all of it uses those. The ones below ask the computer for a
// little more than was wanted and write down, in that extra space, which way the block was asked for. So when a block
// comes back, they can see at once if it came back the wrong way. It needs no game files and opens no file at all.
//
// HOW IT RUNS
//
// tests/build.ps1 compiles this file with the settings in tests/chunk_memory_test.args, which are the game's own, and
// with the game's real chunk code. The program prints a line for each check, and gives back a non-zero result if any
// check failed.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <chrono>
#include <new>
#include <vector>

#include "chunk.hpp"
#include "strategy_chunk.hpp"
#include "avp_chunk.hpp"
#include "chunk_type.hpp"
#include "chunk_shape.hpp"
#include "mishchnk.hpp"

// The chunk code asks for its lists through the game's memory code, which stops the game through these if the computer
// runs out of memory. Here that stops the test, and what it says is the last line of the output.
void avp_MessageBox(const char *message, int)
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

// The memory code tells the game's sounds about memory that's about to go (DeallocMem in our_mem.cpp, since net-fixes). There are no
// sounds in this test, so there's nothing to tell.
void Sound_ForgetAddressesInside(const void *, size_t)
{
}

// The chunk code can open files, through these two functions from another part of the game. This test only gives it
// bytes in memory, so they are never meant to run, and they answer that there is no such file.
HANDLE avp_CreateFile(const char *, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE)
{
	return INVALID_HANDLE_VALUE;
}

DWORD avp_GetFileAttributes(const char *)
{
	return INVALID_FILE_ATTRIBUTES;
}

// -----------------------------------------------------------------------------------------------------------------
// Our own new and delete
// -----------------------------------------------------------------------------------------------------------------

enum AskedWith { AskedWithNew = 0x4E455721, AskedWithNewList = 0x4C495354 };

// This sits in front of each block. It's 16 bytes so that the block itself stays lined up the way memory has to be.
struct BlockNote
{
	int askedWith;
	int spare[3];
};

static int blocksOut = 0;           // blocks taken and not yet given back
static int blocksMixedUp = 0;       // blocks given back the wrong way

// The blocks come from this space of the test's own, not from malloc, so nothing it hands out is left behind for the computer to
// tidy up: the space goes with the program. A block given back isn't used again, which a test this short has no need of. The timed
// shapes at the end read 312,000 chunks in all, which take about 45 MB of it, so the space is 64 MB.
alignas(16) static unsigned char blockSpace[64 * 1024 * 1024];
static size_t blockSpaceUsed = 0;

static void *TakeBlock(size_t size, AskedWith askedWith)
{
	// Each block with its note in front, rounded up to 16 bytes so the next one is lined up too
	if (size > sizeof(blockSpace) - sizeof(BlockNote) - 15 || ((sizeof(BlockNote) + size + 15) & ~(size_t)15) > sizeof(blockSpace) - blockSpaceUsed)
	{
		puts("FAILED: the test's own space for memory is full");
		exit(1);
	}

	BlockNote *note = (BlockNote *)(blockSpace + blockSpaceUsed);
	blockSpaceUsed += (sizeof(BlockNote) + size + 15) & ~(size_t)15;
	note->askedWith = askedWith;
	blocksOut++;
	return note + 1;
}

static void GiveBackBlock(void *block, AskedWith givenBackWith)
{
	// Deleting nothing is allowed, and does nothing.
	if (!block)
	{
		return;
	}
	BlockNote *note = (BlockNote *)block - 1;
	if (note->askedWith != givenBackWith)
	{
		blocksMixedUp++;
	}
	blocksOut--;
}

void *operator new(size_t size) { return TakeBlock(size, AskedWithNew); }
void *operator new[](size_t size) { return TakeBlock(size, AskedWithNewList); }
void operator delete(void *block) noexcept { GiveBackBlock(block, AskedWithNew); }
void operator delete[](void *block) noexcept { GiveBackBlock(block, AskedWithNewList); }
void operator delete(void *block, size_t) noexcept { GiveBackBlock(block, AskedWithNew); }
void operator delete[](void *block, size_t) noexcept { GiveBackBlock(block, AskedWithNewList); }

// -----------------------------------------------------------------------------------------------------------------
// The checks
// -----------------------------------------------------------------------------------------------------------------

static int checksFailed = 0;
static int checksMade = 0;   // every check made, so the end can say "N checks, M failed", the words run-units counts (2026-11-29)

static void Check(bool passed, const char *what)
{
	printf("%s: %s\n", passed ? "ok" : "FAILED", what);
	checksMade++;
	if (!passed)
	{
		checksFailed++;
	}
}

// Stands in for a level file: a chunk has to have a parent.
class TestFile : public Chunk_With_Children
{
public:
	TestFile() : Chunk_With_Children(0, "REBINFF2") {}
};

// Everything in these chunks is a whole number, so the test writes its level data as a list of them.
typedef std::vector<int> Bytes;

// The start of every strategy chunk: two spare numbers, the kind of strategy, then its two fixed values.
static Bytes StrategyStart(int kind)
{
	Bytes bytes = { 0, 0, kind, 0, 0 };
	return bytes;
}

// Runs one chunk from start to finish, and checks the books.
static void CheckChunk(TestFile &file, Bytes const &bytes, const char *blocksBack, const char *rightWay)
{
	int const outBefore = blocksOut, mixedUpBefore = blocksMixedUp;

	AVP_Strategy_Chunk *chunk = new AVP_Strategy_Chunk(&file, (const char *)bytes.data(), bytes.size() * sizeof(int));
	Check(chunk->Strategy != 0 && blocksOut > outBefore, "the chunk took memory");
	delete chunk;

	Check(blocksOut == outBefore, blocksBack);
	Check(blocksMixedUp == mixedUpBefore, rightWay);
}

static void TestMultiSwitch(TestFile &file)
{
	Bytes bytes = StrategyStart(StratMultiSwitch);
	int const fixedPart[] = { 0, 0, 0, 0 };                     // rest state, mode, time, security
	bytes.insert(bytes.end(), fixedPart, fixedPart + 4);
	int const targets[] = { 2, 1, 1, 0, 2, 2, 1 };              // two targets: an ID in two numbers, and a request
	bytes.insert(bytes.end(), targets, targets + 7);
	int const links[] = { 1, 3, 3 };                            // one linked switch: an ID in two numbers
	bytes.insert(bytes.end(), links, links + 3);
	bytes.push_back(0);                                         // spare
	bytes.push_back(MultiSwitchFlag_SwitchUpdated);             // flags

	CheckChunk(file, bytes, "a multi-switch gives back all its memory", "a multi-switch gives its lists back with delete[]");
}

static void TestMissionObjective(TestFile &file)
{
	Bytes bytes = StrategyStart(StratMissionObjective);
	int const fixedPart[] = { 0, 0, 0, 0, 0 };                  // two texts, mission number, flags, completion effect
	bytes.insert(bytes.end(), fixedPart, fixedPart + 5);
	int const missions[] = { 2, 1, 1, 0, 2, 2, 0 };             // two missions: an ID in two numbers, and an effect
	bytes.insert(bytes.end(), missions, missions + 7);
	int const requests[] = { 1, 3, 3, 1 };                      // one request: an ID in two numbers, and a request
	bytes.insert(bytes.end(), requests, requests + 4);
	bytes.push_back(0);                                         // spare
	bytes.push_back(0);                                         // spare

	CheckChunk(file, bytes, "a mission objective gives back all its memory", "a mission objective gives its lists back with delete[]");
}

static void TestHierarchy(TestFile &file)
{
	Bytes bytes = StrategyStart(StratHierarchy);
	bytes.push_back(2);                                         // two point effects
	int const first[] = { 0, 0, 1, 1, 1, 0, 0 };                // point, spare, one target: ID, request, flags
	bytes.insert(bytes.end(), first, first + 7);
	int const second[] = { 1, 0, 0 };                           // point, spare, no targets
	bytes.insert(bytes.end(), second, second + 3);
	bytes.push_back(0);                                         // spare
	bytes.push_back(0);                                         // spare

	CheckChunk(file, bytes, "a hierarchy gives back all its memory", "a hierarchy gives its list back with delete[]");
}

// The settings chunk can be read from a file, or made from nothing. Both must end the same way.
static void TestEnvironmentSettings(TestFile &file)
{
	int const outBefore = blocksOut, mixedUpBefore = blocksMixedUp;

	int const saved[] = { 16, 10, 20, 30 };                     // the size of this data, then the sky's three colours
	AVP_Environment_Settings_Chunk *read = new AVP_Environment_Settings_Chunk(&file, (const char *)saved, sizeof(saved));
	Check(read->settings != 0 && read->settings->sky_colour_green == 20, "settings read from a level keep their values");
	delete read;
	Check(blocksOut == outBefore, "settings read from a level give back all their memory");
	Check(blocksMixedUp == mixedUpBefore, "and give it back the way it was asked for");

	AVP_Environment_Settings_Chunk *made = new AVP_Environment_Settings_Chunk(&file);
	Check(made->settings != 0 && made->settings->sky_colour_red == 200, "settings made from nothing start with the default sky");
	delete made;
	Check(blocksOut == outBefore, "settings made from nothing give back all their memory");
	Check(blocksMixedUp == mixedUpBefore, "and give it back the way it was asked for");
}

// The test has to be able to see a mistake, or a pass means nothing.
static void TestTheBookkeeping()
{
	int const outBefore = blocksOut, mixedUpBefore = blocksMixedUp;

	int *list = new int[4];
	Check(blocksOut == outBefore + 1, "the books see a block go out");
	delete list;
	Check(blocksOut == outBefore, "and see it come back");
	Check(blocksMixedUp == mixedUpBefore + 1, "and see a list come back the wrong way");

	blocksMixedUp = mixedUpBefore;
}

// -----------------------------------------------------------------------------------------------------------------
// A shape's lists
// -----------------------------------------------------------------------------------------------------------------

static size_t const ChunkHeaderBytes = 12;
alignas(int) static char levelBytes[4096];

// Writes a chunk's header and gives back where its data goes. The data starts as all zeros. A chunk that holds chunks gets its size
// once they're all in (EndChunk).
static char *PutChunk(char *where, char const *name, size_t dataBytes)
{
	int const chunkBytes = (int)(ChunkHeaderBytes + dataBytes);

	memset(where, 0, chunkBytes);
	memcpy(where, name, 8);
	memcpy(where + 8, &chunkBytes, sizeof(chunkBytes));

	return where + ChunkHeaderBytes;
}

static void EndChunk(char *chunk, char const *end)
{
	int const chunkBytes = (int)(end - chunk);

	memcpy(chunk + 8, &chunkBytes, sizeof(chunkBytes));
}

// The six kinds of list a shape keeps
static char const *const ListKinds[] = { "SHPRAWVT", "SHPVNORM", "SHPPNORM", "SHPPOLYS", "SHPUVCRD", "SHPTEXFN" };

// One chunk of a list of this kind, holding what a real one does, and gives back where the next chunk goes
static char *PutList(char *where, char const *kind)
{
	if (!strcmp(kind, "SHPRAWVT") || !strcmp(kind, "SHPVNORM"))
	{
		// four points, or a normal for each, every number 0 (a normal of all 0s is allowed)
		return PutChunk(where, kind, 48) + 48;
	}

	if (!strcmp(kind, "SHPPNORM"))
	{
		// one polygon's normal
		return PutChunk(where, kind, 12) + 12;
	}

	if (!strcmp(kind, "SHPPOLYS"))
	{
		// one triangle: its four numbers, then its corners, points 0, 1 and 2, ended by -1
		int const polygon[9] = { 0, 0, 0, 0, 0, 1, 2, -1, -1 };
		char *const data = PutChunk(where, kind, sizeof(polygon));
		memcpy(data, polygon, sizeof(polygon));
		return data + sizeof(polygon);
	}

	if (!strcmp(kind, "SHPUVCRD"))
	{
		// one list of texture coordinates, 3 corners, each at 0, 0
		int const counts[2] = { 1, 3 };
		size_t const corners = 3 * 2 * sizeof(float);
		char *const data = PutChunk(where, kind, sizeof(counts) + corners);
		memcpy(data, counts, sizeof(counts));
		return data + sizeof(counts) + corners;
	}

	// SHPTEXFN: two texture names, each ended by a 0
	char const names[] = "a.bmp\0b.bmp";
	int const count = 2;
	char *const data = PutChunk(where, kind, sizeof(count) + sizeof(names));
	memcpy(data, &count, sizeof(count));
	memcpy(data + sizeof(count), names, sizeof(names));
	return data + sizeof(count) + sizeof(names);
}

// What reading levelBytes in a file of its own, as the game reads a level, and then letting it all go, gave back
struct WhatCameBack
{
	int errorCode;   // the file's: not 0 when the level is refused
	int leftOut;     // blocks not given back
	int mixedUp;     // blocks given back the wrong way
};

static WhatCameBack ReadAndLetGo()
{
	int const outBefore = blocksOut, mixedUpBefore = blocksMixedUp;
	WhatCameBack what = { 0, 0, 0 };

	{
		File_Chunk file;
		Parent_File = &file;
		file.DynCreate(levelBytes);
		what.errorCode = file.error_code;
		Parent_File = 0;
	}

	what.leftOut = blocksOut - outBefore;
	what.mixedUp = blocksMixedUp - mixedUpBefore;
	return what;
}

// A shape, or a sub-shape in a shape, with copies chunks of each kind of list. With one, it's read, and all of it comes back. With two,
// the second can't put a list of its own in place of the first, so it's kept as plain bytes and the level is refused as it's read,
// and all of it comes back, the first list too.
static void TestShapeLists()
{
	char line[256];

	for (int inSubShape = 0; inSubShape < 2; inSubShape++)
	{
		char const *const holder = inSubShape ? "a sub-shape" : "a shape";

		for (char const *const kind : ListKinds)
		{
			for (int copies = 1; copies <= 2; copies++)
			{
				char *const shape = levelBytes;
				char *at = PutChunk(shape, "REBSHAPE", 0);
				char *const subShape = at;

				if (inSubShape)
				{
					at = PutChunk(subShape, "SUBSHAPE", 0);
				}

				for (int i = 0; i < copies; i++)
				{
					at = PutList(at, kind);
				}

				if (inSubShape)
				{
					EndChunk(subShape, at);
				}

				EndChunk(shape, at);

				WhatCameBack const what = ReadAndLetGo();

				if (copies == 1)
				{
					snprintf(line, sizeof(line), "%s with a %s chunk is read (error %d), and all its memory comes back the way it was asked for "
					         "(%d blocks not back, %d the wrong way)", holder, kind, what.errorCode, what.leftOut, what.mixedUp);
					Check(what.errorCode == 0 && what.leftOut == 0 && what.mixedUp == 0, line);
				}
				else
				{
					snprintf(line, sizeof(line), "%s with two %s chunks is refused as it's read", holder, kind);
					Check(what.errorCode != 0, line);
					snprintf(line, sizeof(line), "  and all its memory comes back, the first list too, the way it was asked for (%d blocks not back, "
					         "%d the wrong way)", what.leftOut, what.mixedUp);
					Check(what.leftOut == 0 && what.mixedUp == 0, line);
				}
			}
		}
	}
}

// An animation with one frame, whose lists are these. Its data chunk and its frame's each hold 5 numbers and an empty name, so frame
// 0 of 1. The frame's points list and its normals list are its own, and the animation takes the first of each as it's made.
static void PutAnimation(char const *const *frameLists, int count)
{
	size_t const dataBytes = 24;
	char *const sequence = levelBytes;
	char *at = PutChunk(sequence, "ANIMSEQU", 0);

	at = PutChunk(at, "ANISEQDT", dataBytes) + dataBytes;

	char *const frame = at;
	at = PutChunk(frame, "ANIMFRAM", 0);
	at = PutChunk(at, "ANIFRADT", dataBytes) + dataBytes;

	for (int i = 0; i < count; i++)
	{
		at = PutList(at, frameLists[i]);
	}

	EndChunk(frame, at);
	EndChunk(sequence, at);
}

// A frame with one list of each kind is read and all of it comes back; one with two of a kind is refused, and all of it comes back too
static void TestAnimationFrameLists()
{
	char line[256];
	char const *const whole[] = { "SHPRAWVT", "SHPPNORM" };
	char const *const twoPointLists[] = { "SHPRAWVT", "SHPRAWVT", "SHPPNORM" };
	char const *const twoNormalLists[] = { "SHPRAWVT", "SHPPNORM", "SHPPNORM" };

	PutAnimation(whole, 2);
	WhatCameBack const read = ReadAndLetGo();
	snprintf(line, sizeof(line), "an animation frame with a list of points and one of normals is read (error %d), and all its memory comes "
	         "back the way it was asked for (%d blocks not back, %d the wrong way)", read.errorCode, read.leftOut, read.mixedUp);
	Check(read.errorCode == 0 && read.leftOut == 0 && read.mixedUp == 0, line);

	char const *const *const twoOfAKind[] = { twoPointLists, twoNormalLists };
	char const *const which[] = { "points", "normals" };

	for (int i = 0; i < 2; i++)
	{
		PutAnimation(twoOfAKind[i], 3);
		WhatCameBack const what = ReadAndLetGo();
		snprintf(line, sizeof(line), "an animation frame with two lists of %s is refused as it's read", which[i]);
		Check(what.errorCode != 0, line);
		snprintf(line, sizeof(line), "  and all its memory comes back, the second list too, the way it was asked for (%d blocks not back, "
		         "%d the wrong way)", what.leftOut, what.mixedUp);
		Check(what.leftOut == 0 && what.mixedUp == 0, line);
	}
}

// One frame of an animation as a level file holds it: its data chunks (ANIFRADT), each with its frame number, 4 more numbers and the
// name "f", then its lists
struct FrameBytes
{
	int frameNumber;
	int dataChunks;
	char const *const *lists;
	int listCount;
};

// An animation: its own data chunks (ANISEQDT), each with 5 numbers and the name "s", then these frames
static void PutAnimationOf(int sequenceDataChunks, FrameBytes const *frames, int frameCount)
{
	size_t const dataBytes = 24;
	char *const sequence = levelBytes;
	char *at = PutChunk(sequence, "ANIMSEQU", 0);

	for (int i = 0; i < sequenceDataChunks; i++)
	{
		char *const data = PutChunk(at, "ANISEQDT", dataBytes);
		data[20] = 's';
		at = data + dataBytes;
	}

	for (int f = 0; f < frameCount; f++)
	{
		char *const frame = at;
		at = PutChunk(frame, "ANIMFRAM", 0);

		for (int i = 0; i < frames[f].dataChunks; i++)
		{
			char *const data = PutChunk(at, "ANIFRADT", dataBytes);
			memcpy(data, &frames[f].frameNumber, sizeof(int));
			data[20] = 'f';
			at = data + dataBytes;
		}

		for (int i = 0; i < frames[f].listCount; i++)
		{
			at = PutList(at, frames[f].lists[i]);
		}

		EndChunk(frame, at);
	}

	EndChunk(sequence, at);
}

// Animations that stop before every frame is made, or are thrown away, or hold a second data chunk: all their memory comes back,
// the lists and names of the frames never made too
static void TestAnimationsThatStop()
{
	char const *const whole[] = { "SHPRAWVT", "SHPPNORM" };
	char const *const noNormals[] = { "SHPRAWVT" };

	struct OneAnimation
	{
		char const *what;
		int sequenceDataChunks;
		FrameBytes frames[2];
		int frameCount;
	};

	OneAnimation const animations[] = {
		{ "an animation whose second frame has the first one's number", 1, { { 0, 1, whole, 2 }, { 0, 1, whole, 2 } }, 2 },
		{ "an animation whose one frame has no list of normals", 1, { { 0, 1, noNormals, 1 } }, 1 },
		{ "an animation whose first frame has no list of normals, before a whole one", 1, { { 0, 1, noNormals, 1 }, { 1, 1, whole, 2 } }, 2 },
		{ "an animation with two data chunks of its own", 2, { { 0, 1, whole, 2 } }, 1 },
		{ "an animation whose frame has two data chunks", 1, { { 0, 2, whole, 2 } }, 1 },
	};

	char line[256];

	for (OneAnimation const &animation : animations)
	{
		PutAnimationOf(animation.sequenceDataChunks, animation.frames, animation.frameCount);
		WhatCameBack const what = ReadAndLetGo();
		snprintf(line, sizeof(line), "%s: all its memory comes back the way it was asked for (%d blocks not back, %d the wrong way)",
		         animation.what, what.leftOut, what.mixedUp);
		Check(what.leftOut == 0 && what.mixedUp == 0, line);
	}
}

// Gives a shape of its own four points and two texture names, as the game's lists are made
static void GiveItLists(ChunkShape &shape)
{
	char const *const names[] = { "a.bmp", "b.bmp" };

	shape.num_verts = 4;
	shape.v_list = new ChunkVectorInt[4]();
	shape.num_texfiles = 2;
	shape.texture_fns = new char *[2];

	for (int i = 0; i < 2; i++)
	{
		shape.texture_fns[i] = new char[strlen(names[i]) + 1];
		memcpy(shape.texture_fns[i], names[i], strlen(names[i]) + 1);
	}
}

// A shape given another shape's lists gives back its own first, names and all; a shape given itself keeps its own lists
static void TestShapeGivenAnother()
{
	int const outBefore = blocksOut, mixedUpBefore = blocksMixedUp;

	{
		ChunkShape first;
		ChunkShape second;
		GiveItLists(first);
		GiveItLists(second);

		// the first time, second's own lists go back; the second time, the copies it was given
		second = first;
		second = first;
		Check(second.v_list != 0 && second.v_list != first.v_list && second.texture_fns != 0 && second.texture_fns != first.texture_fns &&
		      second.num_texfiles == 2 && !strcmp(second.texture_fns[1], "b.bmp"), "a shape given another's lists has copies of its own");

		ChunkVectorInt const *const points = first.v_list;
		char **const names = first.texture_fns;
		ChunkShape &same = first;
		first = same;
		Check(first.v_list == points && first.texture_fns == names && first.num_texfiles == 2 && !strcmp(first.texture_fns[1], "b.bmp"),
		      "a shape given itself keeps its own lists");
	}

	char line[256];
	snprintf(line, sizeof(line), "shapes given another's lists and their own give back all their memory, the way it was asked for (%d "
	         "blocks not back, %d the wrong way)", blocksOut - outBefore, blocksMixedUp - mixedUpBefore);
	Check(blocksOut == outBefore && blocksMixedUp == mixedUpBefore, line);
}

// ---- the time a shape of many list chunks takes ----

// A shape holding first some chunks of a name nothing reads (before of them), then count chunks with this name, each holding what one
// list of texture coordinates holds, read in a file of its own and let go. Gives back the seconds that took, the best of three.
static double SecondsToReadAShapeOf(char const *name, int count, int before = 0)
{
	char oneList[64];
	size_t const listBytes = (size_t)(PutList(oneList, "SHPUVCRD") - oneList);
	std::vector<char> bytes(ChunkHeaderBytes + listBytes * (size_t)(before + count));
	char *at = PutChunk(bytes.data(), "REBSHAPE", 0);

	for (int i = 0; i < before + count; i++)
	{
		memcpy(at, oneList, listBytes);
		memcpy(at, i < before ? "ZZEMPTYZ" : name, 8);
		at += listBytes;
	}

	EndChunk(bytes.data(), at);

	double best = 0;

	for (int run = 0; run < 3; run++)
	{
		std::chrono::steady_clock::time_point const start = std::chrono::steady_clock::now();

		{
			File_Chunk file;
			Parent_File = &file;
			file.DynCreate(bytes.data());
			Parent_File = 0;
		}

		double const seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();

		if (run == 0 || seconds < best)
		{
			best = seconds;
		}
	}

	return best;
}

// A shape of 20,000 chunks of texture coordinates: the second refuses the level, and each after it is kept as plain bytes. That takes
// about the time of 20,000 chunks of a name nothing reads, which are kept as plain bytes too: less than twice as long, and 20 ms more
// for a busy machine. Each chunk is 44 bytes, so a 32 MB level file can hold about 760,000 of them in one shape.
static void TestManyListChunks()
{
	int const count = 20000;
	double const lists = SecondsToReadAShapeOf("SHPUVCRD", count);
	double const plain = SecondsToReadAShapeOf("ZZEMPTYZ", count);
	char line[256];

	snprintf(line, sizeof(line), "a shape of %d chunks of texture coordinates is read in about the time of %d chunks nothing reads "
	         "(%.3f s against %.3f s)", count, count, lists, plain);
	Check(lists < 2 * plain + 0.02, line);

	// The same, after as many chunks nothing reads: here each list chunk after the second would look past all of those for the first of
	// its kind, unless it stops once the level is refused (KeepIfItsParentHasOne, chunk.cpp). Against as many chunks nothing reads in
	// all, so both shapes take the same time to join their chunks to the shape's list. That joining alone takes a time that grows with
	// the square of the chunks' number until a chunk joins its parent's list in one step; till then the look's own time is too small
	// against it for this check to see the look taken out.
	int const after = 16000;
	double const listsAfter = SecondsToReadAShapeOf("SHPUVCRD", after, after);
	double const plainAll = SecondsToReadAShapeOf("ZZEMPTYZ", 2 * after);

	snprintf(line, sizeof(line), "a shape of %d chunks nothing reads, then %d of texture coordinates, is read in about the time of %d "
	         "chunks nothing reads (%.3f s against %.3f s)", after, after, 2 * after, listsAfter, plainAll);
	Check(listsAfter < 2 * plainAll + 0.02, line);
}

int main()
{
	TestTheBookkeeping();

	{
		TestFile file;
		TestMultiSwitch(file);
		TestMissionObjective(file);
		TestHierarchy(file);
		TestEnvironmentSettings(file);
	}

	TestShapeLists();
	TestAnimationFrameLists();
	TestAnimationsThatStop();
	TestShapeGivenAnother();
	TestManyListChunks();

	printf("%d checks, %d failed\n", checksMade, checksFailed);

	if (checksFailed)
	{
		printf("The chunk memory test FAILED: %d check(s)\n", checksFailed);
		return 1;
	}

	puts("The chunk memory test passed");
	return 0;
}
