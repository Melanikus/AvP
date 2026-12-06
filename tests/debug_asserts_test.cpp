// The Debug asserts test: a level file can't stop a Debug build of the game through an assert. Written 2026-12-06 for the AvP port.
//
// WHAT IT TESTS
//
// The game has a Debug build as well as the one players run. There, an assert whose condition is false stops the game: the game's own
// asserts (GLOBALASSERT, ourasert.h) log it and exit, and the C library's own (assert.h) stop it with a message. An assert is meant for a
// mistake in the code. A level is something from outside, which anyone can write, so nothing in it may be able to make an assert false.
// These checks give the chunk code levels that are odd but harmless, and count every assert it fires:
// - a palette's table settings (TLTCONFG), a model's bounding box (HIERBBOX) and a shape's centre (SHPCENTR) with more bytes than their
//   kind reads: the extra bytes are never read, and the game players run loads them;
// - a level with two level environments (REBENVDT), and a model file with two hierarchies at its top (OBJCHIER), where the game asks for
//   one: the game players run takes the first. 8 of the game's own files hold two hierarchies or more at their top (MelPyth_MarHUD.RIF,
//   MelPyth_MarWep.rif, alien_hud.RIF, hnpc_civvie.RIF, hnpcmarine.RIF, hnpcpredator.rif, marwep.rif, pred_hud.RIF), and File_Chunk asks
//   for one as it loads them (mishchnk.cpp), so a Debug build stopped on all 8.
// The same chunks of the size their kind reads, and a level with one of each, are the controls: they never fired an assert.
//
// HOW IT SEES AN ASSERT
//
// Its .args build the chunk code as the Debug build does: AVP_DEBUG_VERSION, which turns the game's asserts on, and no NDEBUG, which leaves
// the C library's on. The game's asserts call GlobalAssertFired, which the game has in dxlog.cpp; this test has its own, below, which counts
// the assert and says which it was, then lets the code go on. The first check fires one on purpose, to show the counting works. The C
// library's asserts can't be counted: one stops this whole test, with "Assertion failed" and the assert, and that is a failure too. So the
// one check that could reach one (two hierarchies at the top, which chunk.cpp's lookup_single_child stopped on) comes last. At 55b37524,
// the code before this fix, every check with extra bytes or a second chunk fails, and the last one stops the test.
//
// The bytes are built in memory. No level file is written or read.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "chunk.hpp"
#include "mishchnk.hpp"
#include "environment_chunk.hpp"
#include "fail.h"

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

// THE ASSERTS' COUNT (above). In this build, an assert of the game's that fails calls one of these, and exit is ExitFired (ourasert.h)
static int assertsFired = 0;

int GlobalAssertFired(char * file, int line, char * condition)
{
	assertsFired++;
	printf("    (a Debug build of the game stops here: %s, at line %d of %s)\n", condition, line, file);
	return 0;
}

int LocalAssertFired(char * file, int line, char * condition)
{
	return GlobalAssertFired(file, line, condition);
}

void ExitFired(char * file, int line, int code)
{
	printf("    (the game would stop here, with code %d, at line %d of %s)\n", code, line, file);
	(exit)(code);
}

// The Debug build's lists stop the game through fail when they're misused, and its memory code waits for a key before it stops
[[noreturn]] void fail(const char * format, ...)
{
	printf("    (the game would stop here: %s)\n", format);
	(exit)(EXIT_FAILURE);
}

void WaitForReturn()
{
}

int textprint(const char *, ...)
{
	return 0;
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

// A palette's table settings (TLTCONFG, chunk_palette.cpp): 4 numbers and 3 kept spare, all 0 here, the name "tl" brought to 4 bytes, and
// a count of 0 blocks: 36 bytes, then extraBytes more
static void PutTableSettings(char * where, size_t extraBytes)
{
	char * const data = PutChunk(where, "TLTCONFG", 36 + extraBytes);
	memcpy(data + 28, "tl", 2);
}

// A model's bounding box (HIERBBOX, hierarchy_chunk.cpp): its two corners, 24 bytes, all 0 here, then extraBytes more
static void PutBoundingBox(char * where, size_t extraBytes)
{
	PutChunk(where, "HIERBBOX", 24 + extraBytes);
}

// A part of a shape (SUBSHAPE, chunk_shape.cpp) holding only its centre (SHPCENTR): a place and a radius, 16 bytes, all 0 here, then
// extraBytes more
static void PutShapeCentre(char * where, size_t extraBytes)
{
	char * const part = PutChunk(where, "SUBSHAPE", ChunkHeaderBytes + 16 + extraBytes);
	PutChunk(part, "SHPCENTR", 16 + extraBytes);
}

// Makes the chunk in bytes at the top of a level, as a level file's own would be, and checks no assert fired and it was made as its kind
static void MadeWithNoAssert(char const * bytes, char const * what)
{
	File_Chunk file;
	Parent_File = &file;

	int const before = assertsFired;
	Chunk * const made = file.DynCreate(bytes);

	Check(assertsFired == before, what);
	Check(made && !made->r_u_miscellaneous() && file.error_code == 0, "  and it is made as its kind, and nothing is refused");

	Parent_File = 0;
}

int main()
{
	puts("The Debug asserts test");

	// A C library assert that fires says so on the error output and ends the test, with no box on the screen
	_set_error_mode(_OUT_TO_STDERR);
	_set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);

	// the control: this test's own count sees an assert
	GLOBALASSERT(checksRun < 0);
	Check(assertsFired == 1, "the count sees an assert the game's code fires (one fired on purpose, just above)");
	assertsFired = 0;

	alignas(int) static char bytes[256];

	PutTableSettings(bytes, 0);
	MadeWithNoAssert(bytes, "a palette's table settings (TLTCONFG) of exactly the size its name and blocks give fire no assert");
	PutTableSettings(bytes, 4);
	MadeWithNoAssert(bytes, "nor with 4 bytes more after its blocks, which are never read");

	PutBoundingBox(bytes, 0);
	MadeWithNoAssert(bytes, "a model's bounding box (HIERBBOX) of 24 bytes fires no assert");
	PutBoundingBox(bytes, 4);
	MadeWithNoAssert(bytes, "nor one of 28, whose last 4 are never read");

	PutShapeCentre(bytes, 0);
	MadeWithNoAssert(bytes, "a shape's centre (SHPCENTR) of 16 bytes fires no assert");
	PutShapeCentre(bytes, 4);
	MadeWithNoAssert(bytes, "nor one of 20, whose last 4 are never read");

	// a level with one level environment, then with two
	{
		File_Chunk file;
		Parent_File = &file;

		alignas(int) char environment[ChunkHeaderBytes];
		PutChunk(environment, "REBENVDT", 0);

		Chunk * const first = file.DynCreate(environment);
		int before = assertsFired;
		Check(file.get_env_data() == first && assertsFired == before, "a level's one environment (REBENVDT) is found, and no assert fires");

		file.DynCreate(environment);
		before = assertsFired;
		Environment_Data_Chunk * const found = file.get_env_data();
		Check(assertsFired == before, "with a second environment, asking for it fires no assert");
		Check(found == first, "  and the first one is the one used, as in the game players run");

		Parent_File = 0;
	}

	// a model file with one hierarchy at its top, then with two. LAST: at the code before this fix, a C library assert stops the test here
	{
		File_Chunk file;
		Parent_File = &file;

		alignas(int) char hierarchy[ChunkHeaderBytes];
		PutChunk(hierarchy, "OBJCHIER", 0);

		Chunk * const first = file.DynCreate(hierarchy);
		Check(file.lookup_single_child("OBJCHIER") == first, "a model's one hierarchy (OBJCHIER) at its top is found");

		file.DynCreate(hierarchy);
		int const before = assertsFired;
		Chunk * const found = file.lookup_single_child("OBJCHIER");
		Check(assertsFired == before, "with a second one, as 8 of the game's own files hold, asking for one fires no assert");
		Check(found == first, "  and the first one is the one used, as in the game players run");

		Parent_File = 0;
	}

	printf("%d checks, %d failed\n", checksRun, checksFailed);
	return checksFailed ? 1 : 0;
}
