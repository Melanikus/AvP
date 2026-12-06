// The plain bytes child test: a chunk kept as plain bytes is never read as the kind its name says.
// Written 2026-12-05 for the AvP port.
//
// WHAT IT TESTS
//
// A level file is a tree of chunks, each named by 8 letters. A chunk of a known name isn't always made as its kind: one too small for what
// its kind reads (KeepIfItHoldsTooLittle, chunk.cpp), or one more than 64 chunks deep (Chunk_With_Children::DynCreate), is kept as plain
// bytes, a Miscellaneous_Chunk, and the level is refused. It keeps its name, though, so looking for a child by name
// (lookup_single_child) still finds it. An animation (an ANIMSEQU chunk) gathers its parts as it is made, before anything looks at the
// refusal: its data (ANISEQDT), and each frame's data (ANIFRADT), points and normals. It took what the name lookup found and read it as
// that kind. A Miscellaneous_Chunk is smaller than those kinds, so this read past the end of it, and kept what it found there as the
// animation's name, which the game later gives back to the memory code: a pointer the game never made.
//
// 1. An animation whose data chunk is too small is thrown away, the level is refused, and the log says which chunk.
// 2. The same for a frame whose data chunk is too small.
// 3. The same for an animation so deep that its frame's parts, or its own data, are kept as plain bytes.
// 4. A list of images (BMPNAMES) that gives a version number writes it into the version chunk beside it (BMNAMVER) as it is made, one
//    it finds by name. A version chunk too small for its number is kept as plain bytes, and the number was written into those: into
//    the plain bytes' own count of how many they are. It isn't, now, and the level is still refused.
// 5. An animation that can't be used (one with no data chunk) is thrown away as it's made, and the level isn't refused for that. The
//    function that made it gave back the memory it had been in; it gives back no chunk now, and a whole one as the chunk it is (added
//    2026-12-06 for the AvP port).
// Each next to the same chunks whole, which are kept: so the test makes what it means to make.
//
// The bytes are built in memory. No level file is written or read.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "chunk.hpp"
#include "chunk_type.hpp"
#include "chunk_shape.hpp"
#include "mishchnk.hpp"
#include "bitmap_names.hpp"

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

// An animation's data chunk and a frame's data chunk each hold 5 numbers and an empty name; their kinds read at least 20 bytes
static size_t const WholeDataBytes = 24;
static size_t const NoDataBytes = 0;

// Writes a chunk's header and gives back where its data goes. The data starts as all zeros. A chunk that holds chunks gets its size
// once they're all in (EndChunk).
static char * PutChunk(char * where, char const * name, size_t dataBytes)
{
	int const chunkBytes = (int)(ChunkHeaderBytes + dataBytes);

	memset(where, 0, chunkBytes);
	memcpy(where, name, 8);
	memcpy(where + 8, &chunkBytes, sizeof(chunkBytes));

	return where + ChunkHeaderBytes;
}

static void EndChunk(char * chunk, char const * end)
{
	int const chunkBytes = (int)(end - chunk);

	memcpy(chunk + 8, &chunkBytes, sizeof(chunkBytes));
}

// An animation, its data chunk holding this many bytes; with a frame (frame 0, of 4 points and 1 normal) whose data chunk holds
// frameDataBytes, or with no frame when frameDataBytes is below 0
static char * PutAnimation(char * where, size_t sequenceDataBytes, int frameDataBytes)
{
	char * sequence = where;
	char * at = PutChunk(sequence, "ANIMSEQU", 0);

	at = PutChunk(at, "ANISEQDT", sequenceDataBytes) + sequenceDataBytes;

	if (frameDataBytes >= 0)
	{
		char * frame = at;
		at = PutChunk(frame, "ANIMFRAM", 0);
		at = PutChunk(at, "ANIFRADT", (size_t)frameDataBytes) + frameDataBytes;
		at = PutChunk(at, "SHPRAWVT", 48) + 48;
		at = PutChunk(at, "SHPPNORM", 12) + 12;
		EndChunk(frame, at);
	}

	EndChunk(sequence, at);
	return at;
}

// The animation inside this many SHPFRAGS chunks, one inside the next (a SHPFRAGS chunk can be inside any chunk)
static void PutDeepAnimation(char * where, int holders, size_t sequenceDataBytes, int frameDataBytes)
{
	char * at = where;

	for (int i = 0; i < holders; i++)
	{
		at = PutChunk(at, "SHPFRAGS", 0);
	}

	char * const end = PutAnimation(at, sequenceDataBytes, frameDataBytes);

	for (int i = holders - 1; i >= 0; i--)
	{
		EndChunk(where + ChunkHeaderBytes * i, end);
	}
}

alignas(int) static char levelBytes[4096];

struct WhatWasMade
{
	int errorCode;     // 0 is a level taken
	bool kept;         // the animation is still there: it wasn't thrown away as it was made
	int frames;        // and how many frames it gathered
};

// Makes the chunks in levelBytes in a file of their own, and looks for the animation under this many SHPFRAGS chunks
static WhatWasMade Make(int holders)
{
	File_Chunk file;
	Parent_File = &file;

	memset(lastLogLine, 0, sizeof(lastLogLine));
	file.DynCreate(levelBytes);

	Chunk_With_Children * holder = &file;

	for (int i = 0; i < holders && holder; i++)
	{
		holder = dynamic_cast<Chunk_With_Children *>(holder->lookup_single_child("SHPFRAGS"));
	}

	Anim_Shape_Sequence_Chunk * const sequence = holder ? dynamic_cast<Anim_Shape_Sequence_Chunk *>(holder->lookup_single_child("ANIMSEQU")) : 0;
	WhatWasMade const what = { file.error_code, sequence != 0, sequence ? sequence->sequence_data.NumFrames : 0 };

	Parent_File = 0;
	return what;
}

static void TestSmallSequenceData()
{
	puts("1. an animation whose data chunk is too small");

	PutAnimation(levelBytes, WholeDataBytes, -1);
	WhatWasMade const whole = Make(0);
	Check(whole.errorCode == 0 && whole.kept, "an animation with its whole data chunk is kept");

	PutAnimation(levelBytes, NoDataBytes, -1);
	WhatWasMade const small = Make(0);
	Check(small.errorCode == CHUNK_FAILED_ON_LOAD_NOT_RECOGNISED, "with its data chunk too small, the level is refused");
	Check(!small.kept, "and the animation is thrown away, never reading the plain bytes as its data");
	Check(strstr(lastLogLine, "ANISEQDT") != 0, "the level's log says which chunk");
}

static void TestSmallFrameData()
{
	puts("2. a frame whose data chunk is too small");

	PutAnimation(levelBytes, WholeDataBytes, (int)WholeDataBytes);
	WhatWasMade const whole = Make(0);
	Check(whole.errorCode == 0 && whole.kept && whole.frames == 1, "an animation with a whole frame is kept, with its frame");

	PutAnimation(levelBytes, WholeDataBytes, (int)NoDataBytes);
	WhatWasMade const small = Make(0);
	Check(small.errorCode == CHUNK_FAILED_ON_LOAD_NOT_RECOGNISED, "with the frame's data chunk too small, the level is refused");
	Check(!small.kept, "and the animation is thrown away, never reading the plain bytes as the frame's data");
	Check(strstr(lastLogLine, "ANIFRADT") != 0, "the level's log says which chunk");
}

// A chunk 64 down is the deepest made as its kind; what's inside it is kept as plain bytes. Under h holders the animation is chunk h + 1
// down, its data and its frame h + 2, and the frame's parts h + 3.
static void TestDeepAnimation()
{
	puts("3. an animation so deep that its parts are kept as plain bytes");

	PutDeepAnimation(levelBytes, 61, WholeDataBytes, (int)WholeDataBytes);
	WhatWasMade const deepest = Make(61);
	Check(deepest.errorCode == 0 && deepest.kept && deepest.frames == 1, "an animation whose frame's parts are 64 chunks down is kept whole");

	PutDeepAnimation(levelBytes, 62, WholeDataBytes, (int)WholeDataBytes);
	WhatWasMade const framePartsDeep = Make(62);
	Check(framePartsDeep.errorCode == CHUNK_FAILED_ON_LOAD_NOT_RECOGNISED, "one chunk deeper, its frame's parts are plain bytes, and the level is refused");
	Check(!framePartsDeep.kept, "and the animation is thrown away, never reading them as its frame's parts");

	PutDeepAnimation(levelBytes, 63, WholeDataBytes, (int)WholeDataBytes);
	WhatWasMade const dataDeep = Make(63);
	Check(dataDeep.errorCode == CHUNK_FAILED_ON_LOAD_NOT_RECOGNISED, "two chunks deeper, its own data is plain bytes, and the level is refused");
	Check(!dataDeep.kept, "and the animation is thrown away, never reading them as its data");
}

// A version chunk (BMNAMVER) holding this many bytes, then a list of images (BMPNAMES) with no images that gives version 7
static int const GivenVersion = 7;

static void TestSmallVersionChunk()
{
	puts("4. a version chunk too small, beside a list of images that gives a version");

	// first whole (4 bytes, its version 0), then too small (0 bytes)
	size_t const versionBytesTried[] = { 4, 0 };

	for (size_t const versionBytes : versionBytesTried)
	{
		char * at = PutChunk(levelBytes, "BMNAMVER", versionBytes) + versionBytes;
		char * const images = at;
		at = PutChunk(images, "BMPNAMES", 4);

		int const countAndVersion = GivenVersion << 16;   // no images, and the version in the top half
		memcpy(at, &countAndVersion, sizeof(countAndVersion));

		File_Chunk file;
		Parent_File = &file;
		file.DynCreate(levelBytes);
		file.DynCreate(images);

		Chunk * const version = file.lookup_single_child("BMNAMVER");
		Global_BMP_Name_Chunk * const list = dynamic_cast<Global_BMP_Name_Chunk *>(file.lookup_single_child("BMPNAMES"));

		if (versionBytes)
		{
			Check(file.error_code == 0 && dynamic_cast<BMP_Names_Version_Chunk *>(version) && list && list->get_version_num() == GivenVersion,
				"with its version chunk whole, the list of images gives the version it holds");
		}
		else
		{
			Miscellaneous_Chunk * const plain = dynamic_cast<Miscellaneous_Chunk *>(version);

			Check(file.error_code == CHUNK_FAILED_ON_LOAD_NOT_RECOGNISED, "with its version chunk too small, the level is refused");
			Check(plain && plain->data_size == 0, "and the version chunk, kept as plain bytes, still says it holds 0 bytes: no version was written into it");
		}

		Parent_File = 0;
	}
}

// An animation that can't be used deleted itself inside its own constructor, so the function that made it (DynCreate, through the
// function its kind is made by) gave back the memory it had been in. Nothing used that, but nothing may: it's thrown away once it's whole
// now, and making it gives back no chunk. Only the pointer given back is compared; the test never reads through it. (Added 2026-12-06 for
// the AvP port.)
static void TestWhatMakingAnAnimationGivesBack()
{
	puts("5. what making an animation gives back");

	File_Chunk file;
	Parent_File = &file;

	// An animation with nothing in it: with no data chunk it can't be used, and it's thrown away, but the level isn't refused for that
	char * const end = PutChunk(levelBytes, "ANIMSEQU", 0);
	EndChunk(levelBytes, end);

	Chunk * const empty = file.DynCreate(levelBytes);
	Check(file.error_code == 0 && file.lookup_single_child("ANIMSEQU") == 0, "an animation with no data chunk is thrown away, and the level isn't refused for it");
	Check(empty == 0, "and making it gives back no chunk, not the memory it was in");

	PutAnimation(levelBytes, WholeDataBytes, (int)WholeDataBytes);
	Chunk * const whole = file.DynCreate(levelBytes);
	Check(whole != 0 && whole == file.lookup_single_child("ANIMSEQU"), "a whole one is given back as the chunk it is, the file's child");

	Parent_File = 0;
}

int main()
{
	puts("The plain bytes child test");

	TestSmallSequenceData();
	TestSmallFrameData();
	TestDeepAnimation();
	TestSmallVersionChunk();
	TestWhatMakingAnAnimationGivesBack();

	printf("%d checks, %d failed\n", checksRun, checksFailed);

	if (checksFailed)
	{
		printf("The plain bytes child test FAILED: %d check(s)\n", checksFailed);
		return 1;
	}

	puts("The plain bytes child test passed");
	return 0;
}
