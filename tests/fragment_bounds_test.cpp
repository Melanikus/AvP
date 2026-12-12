// The fragment bounds test: a level can't make one break throw more pieces than the game can hold, can't give a sound a range the sound
// code can't add up, and a fragment type made in code writes no bytes it never set.
// Written 2026-12-05 for the AvP port.
// Modified 2026-12-12 by Melanikus for the AvP port:
//   4: a sound's range past FarthestPlace loads, held to it, where it refused the level (R-RIF-2; sound_range_test checks the value)
//   1: a fragment type's piece with a count no break can make loads, left out, where it refused the level (R-RIF-2 item 7); 6 counts
//   its lines on a shape's own pieces (FRAGDATA), which still refuse
//
// WHAT IT TESTS
//
// A shape that breaks (glass, a light, a crate) throws pieces: its own pieces (each a SUBSHAPE inside its SHPFRAGS chunk, made as many
// times as its FRAGDATA count says, once when it has none), or a fragment type's (each a FRGTYPSC chunk inside a FRAGTYPE chunk, with its
// count). Each piece takes one of the game's display blocks, 750 in all, for the second or so it lives, and the game made every piece the
// level asked for until the blocks ran out. So a level could make one break take every block, and nothing else could be made meanwhile
// (no shot, no other piece), on every machine that sees it. A break now makes at most MostPiecesFromOneBreak (chunk.hpp) pieces: each
// count is 0 to that, and so are a shape's own pieces in all and a type's pieces in all. The most in the game's own levels is 95.
//
// A sound placed in a level (SOUNDOB2, INDSOUND), a track's sound (TRAKSOUN) and a break's sound (FRGSOUND) each give the distance
// their sound starts to fade at and the distance it's heard to. The sound code keeps them as whole numbers and adds other distances to
// them, so one past about two thousand million came out wrong, and a sum with it can be past what a whole number holds. Each range is now
// 0 to FarthestPlace (chunk.hpp), like a place. The largest in the game's own levels is 1,000,000.
//
// 1. One piece's count, in FRAGDATA and in FRGTYPSC: 0 and 100 are kept. In FRAGDATA, 101 and -1 refuse the level; in FRGTYPSC, they
//    and a community map's 1,735,550,571 (DerelictB.RIF) leave the piece out, making none, and the level loads. The log says which.
// 2. A shape's own pieces in all (SHPFRAGS): 100 pieces of one each are kept, 101 refuse; so do two pieces of 60 each.
// 3. A fragment type's pieces in all (FRAGTYPE): four pieces of 25 each are kept; four of 26 each refuse.
// 4. The four sound chunks: ranges of FarthestPlace are kept; one past it, or the largest number the file can give, loads, held to
//    FarthestPlace, and the log says which chunk.
// 5. A fragment type made in code (SHPFRGTP, an editor's): the two spare numbers it writes are 0. Its maker set one of them from the
//    other before the other was set, so a file saved with one carried whatever had been in that memory. The test makes it over
//    memory that isn't 0, so that shows.
// 6. The lines one file writes to say why it's refused (added 2026-12-06 for the AvP port): a shape of MostRefusalLinesPerFile
//    (chunk.hpp) bad pieces of its own writes a line for each; one of 128 bad pieces writes as many and then one line that says how
//    many more there were; and the next file writes its own lines again.
//
// The bytes are built in memory. No level file is written or read.

#include <new>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "chunk.hpp"
#include "chunk_shape.hpp"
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

// The level's log: the last line is kept, so a refusal can be seen to say why, and the lines are counted, so a file's can be seen to stop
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

static size_t const ChunkHeaderBytes = 12;

alignas(int) static char levelBytes[16384];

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

static void PutInt(char * where, int value)
{
	memcpy(where, &value, sizeof(value));
}

// Makes the chunks from levelBytes in a file of their own, then runs the step after reading as the loader does when nothing went wrong
// (mishchnk.cpp), and gives back the file's error: 0 is a level taken
static int Load()
{
	File_Chunk file;
	Parent_File = &file;

	memset(lastLogLine, 0, sizeof(lastLogLine));
	logLines = 0;
	file.DynCreate(levelBytes);

	if (file.error_code == 0)
	{
		file.post_input_processing();
	}

	int const error = file.error_code;

	Parent_File = 0;
	return error;
}

// A shape's own pieces: a SHPFRAGS chunk holding one SUBSHAPE for each count given, each with its FRAGDATA (one count, three spare
// numbers: 16 bytes); or, without data, pieces with no FRAGDATA, which are made once each
static void PutOwnPieces(int const * counts, int pieces, bool withData = true)
{
	char * const fragments = levelBytes;
	char * at = PutChunk(fragments, "SHPFRAGS", 0);

	for (int i = 0; i < pieces; i++)
	{
		char * const piece = at;
		at = PutChunk(piece, "SUBSHAPE", 0);

		if (withData)
		{
			char * const data = PutChunk(at, "FRAGDATA", 16);
			PutInt(data, counts[i]);
			at = data + 16;
		}

		EndChunk(piece, at);
	}

	EndChunk(fragments, at);
}

// A fragment type: a FRAGTYPE chunk holding one FRGTYPSC for each count given (a piece's name "p", its count, its place, three spare
// numbers: 32 bytes)
static void PutTypePieces(int const * counts, int pieces)
{
	char * const type = levelBytes;
	char * at = PutChunk(type, "FRAGTYPE", 0);

	for (int i = 0; i < pieces; i++)
	{
		char * const data = PutChunk(at, "FRGTYPSC", 32);
		data[0] = 'p';
		PutInt(data + 4, counts[i]);
		at = data + 32;
	}

	EndChunk(type, at);
}

static int counts[128];

static void FillCounts(int value)
{
	for (int i = 0; i < 128; i++)
	{
		counts[i] = value;
	}
}

static void TestOnePiecesCount()
{
	puts("1. one piece's count");

	int const kept[2] = { 0, 100 };
	int const refused[2] = { 101, -1 };

	for (int i = 0; i < 2; i++)
	{
		char what[160];

		PutOwnPieces(&kept[i], 1);
		snprintf(what, sizeof(what), "a shape's own piece (FRAGDATA) made %d times is kept", kept[i]);
		Check(Load() == 0, what);

		PutTypePieces(&kept[i], 1);
		snprintf(what, sizeof(what), "a fragment type's piece (FRGTYPSC) made %d times is kept", kept[i]);
		Check(Load() == 0, what);

		PutOwnPieces(&refused[i], 1);
		snprintf(what, sizeof(what), "a shape's own piece (FRAGDATA) made %d times refuses the level", refused[i]);
		Check(Load() == CHUNK_FAILED_ON_LOAD_NOT_RECOGNISED, what);
		Check(strstr(lastLogLine, "FRAGDATA") != 0, "  and the level's log says which chunk");

		PutTypePieces(&refused[i], 1);
		snprintf(what, sizeof(what), "a fragment type's piece (FRGTYPSC) made %d times loads, left out", refused[i]);
		Check(Load() == 0, what);
		Check(strstr(lastLogLine, "FRGTYPSC") != 0 && strstr(lastLogLine, "so it makes none") != 0, "  and the level's log says which chunk");
	}

	// as a community map, DerelictB.RIF, has one (added 2026-12-12)
	int const derelict = 1735550571;

	PutTypePieces(&derelict, 1);
	Check(Load() == 0 && strstr(lastLogLine, "FRGTYPSC") != 0,
	      "a fragment type's piece made 1,735,550,571 times, as a community map has, loads, left out");
}

static void TestOwnPiecesInAll()
{
	puts("2. a shape's own pieces in all");

	PutOwnPieces(counts, 100, false);
	Check(Load() == 0, "100 own pieces, each made once (no FRAGDATA), are kept");

	PutOwnPieces(counts, 101, false);
	Check(Load() == CHUNK_FAILED_ON_LOAD_NOT_RECOGNISED, "101 own pieces, each made once, refuse the level");
	Check(strstr(lastLogLine, "SHPFRAGS") != 0, "  and the level's log says which chunk");

	FillCounts(60);
	PutOwnPieces(counts, 2);
	Check(Load() == CHUNK_FAILED_ON_LOAD_NOT_RECOGNISED, "two own pieces made 60 times each refuse the level");
}

static void TestTypePiecesInAll()
{
	puts("3. a fragment type's pieces in all");

	FillCounts(25);
	PutTypePieces(counts, 4);
	Check(Load() == 0, "four type pieces made 25 times each are kept");

	FillCounts(26);
	PutTypePieces(counts, 4);
	Check(Load() == CHUNK_FAILED_ON_LOAD_NOT_RECOGNISED, "four type pieces made 26 times each refuse the level");
	Check(strstr(lastLogLine, "FRAGTYPE") != 0, "  and the level's log says which chunk");
}

// One sound chunk of each kind with ranges, as its reader takes it: where its two ranges are, and its whole size (names included)
struct SoundKind
{
	char const * name;
	size_t innerAt;
	size_t bytes;
	char const * names;      // its names, each ended by a 0, put after its numbers
	size_t namesBytes;
	size_t namesAt;
	int const * otherInts;   // numbers it must give to be kept: { at, value }, ended by an at of 0
};

static int const trackIndex[] = { 20, 1, 0 };   // TRAKSOUN: which of a track's three sounds (0 to 2)

static SoundKind const soundKinds[] = {
	{ "FRGSOUND", 0, 24, "w", sizeof("w"), 20, 0 },                   // inner, outer, volume, pitch, spare; the sound's file
	{ "TRAKSOUN", 0, 28, "w", sizeof("w"), 24, trackIndex },          // inner, outer, volume, pitch, flags, which; the sound's file
	{ "SOUNDOB2", 12, 44, "s\0w", sizeof("s\0w"), 40, 0 },               // place; inner, outer, volume, pitch, flags, chance, spare; its name, its file
	{ "INDSOUND", 8, 32, "w", sizeof("w"), 4, 0 },                     // number; its file; inner, outer, volume, pitch, flags; a list of none
};

static void PutSound(SoundKind const & kind, unsigned int inner, unsigned int outer)
{
	char * const data = PutChunk(levelBytes, kind.name, kind.bytes);

	memcpy(data + kind.namesAt, kind.names, kind.namesBytes);
	memcpy(data + kind.innerAt, &inner, 4);
	memcpy(data + kind.innerAt + 4, &outer, 4);

	for (int const * other = kind.otherInts; other && other[0]; other += 2)
	{
		PutInt(data + other[0], other[1]);
	}
}

static void TestSoundRanges()
{
	puts("4. the sound chunks' ranges");

	unsigned int const farthest = (unsigned int)FarthestPlace;

	for (SoundKind const & kind : soundKinds)
	{
		char what[160];

		PutSound(kind, farthest, farthest);
		snprintf(what, sizeof(what), "%s with both ranges at %u is kept", kind.name, farthest);
		Check(Load() == 0, what);

		PutSound(kind, farthest + 1, farthest);
		snprintf(what, sizeof(what), "%s with its inner range at %u loads, held to FarthestPlace", kind.name, farthest + 1);
		Check(Load() == 0, what);
		Check(strstr(lastLogLine, kind.name) != 0, "  and the level's log says which chunk");

		PutSound(kind, 0, 0xFFFFFFFFu);
		snprintf(what, sizeof(what), "%s with its outer range at 4294967295 loads, held to FarthestPlace too", kind.name);
		Check(Load() == 0, what);
	}
}

alignas(Shape_Fragment_Type_Chunk) static unsigned char typeMemory[sizeof(Shape_Fragment_Type_Chunk)];

static void TestTypeMadeInCode()
{
	puts("5. a fragment type made in code");

	File_Chunk file;
	Parent_File = &file;

	memset(typeMemory, 0xAB, sizeof(typeMemory));
	Shape_Fragment_Type_Chunk * const made = new (typeMemory) Shape_Fragment_Type_Chunk(&file, "glass");

	// its 12-byte header, "glass" and its 0 in 8 bytes, then its two spare numbers
	alignas(int) char written[64];

	memset(written, 0x5A, sizeof(written));
	made->size_chunk();
	made->fill_data_block(written);

	int spare1 = -1;
	int spare2 = -1;

	memcpy(&spare1, written + 20, 4);
	memcpy(&spare2, written + 24, 4);
	Check(spare1 == 0 && spare2 == 0, "a SHPFRGTP made in code writes 0 in both of its spare numbers");

	made->~Shape_Fragment_Type_Chunk();
	Parent_File = 0;
}

// 6. The lines one file writes to say why it's refused. One bad piece of a shape's own writes one line, and its pieces go on being
// read after it, so a shape of many bad pieces is many lines. (A fragment type's bad piece is left out since 2026-12-12, R-RIF-2.)
static void TestRefusalLines()
{
	puts("6. the lines one file writes to say why it's refused");

	int const most = MostRefusalLinesPerFile;
	int const many = (int)(sizeof(counts) / sizeof(counts[0]));   // more bad pieces than the lines a file writes
	char what[160];
	char rest[32];

	FillCounts(-1);

	PutOwnPieces(counts, most);
	snprintf(what, sizeof(what), "a shape of %d bad pieces of its own refuses the level", most);
	Check(Load() == CHUNK_FAILED_ON_LOAD_NOT_RECOGNISED, what);
	snprintf(what, sizeof(what), "  and writes %d lines, one for each (it wrote %d)", most, logLines);
	Check(logLines == most, what);
	Check(strstr(lastLogLine, "FRAGDATA") != 0, "  the last of them saying which chunk: no line of a count follows");

	PutOwnPieces(counts, many);
	snprintf(what, sizeof(what), "a shape of %d bad pieces of its own refuses the level", many);
	Check(Load() == CHUNK_FAILED_ON_LOAD_NOT_RECOGNISED, what);
	snprintf(what, sizeof(what), "  and writes %d lines and one more, not %d (it wrote %d)", most, many, logLines);
	Check(logLines == most + 1, what);
	snprintf(rest, sizeof(rest), "%d more", many - most);
	snprintf(what, sizeof(what), "  the last of them saying %s weren't written", rest);
	Check(strstr(lastLogLine, rest) != 0, what);

	// the count is each file's own: the file read next writes its line
	PutOwnPieces(counts, 1);
	Check(Load() == CHUNK_FAILED_ON_LOAD_NOT_RECOGNISED && logLines == 1, "the file read next, with one bad piece, writes its one line");
}

int main()
{
	TestOnePiecesCount();
	TestOwnPiecesInAll();
	TestTypePiecesInAll();
	TestSoundRanges();
	TestTypeMadeInCode();
	TestRefusalLines();

	printf("%d checks, %d failed\n", checksRun, checksFailed);

	if (checksFailed)
	{
		printf("The fragment bounds test FAILED: %d check(s)\n", checksFailed);
		return 1;
	}

	puts("The fragment bounds test passed");
	return 0;
}
