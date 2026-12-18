// The sequence places test: whether a hierarchy's animation sequence can be played is asked without trusting its frames' places.
// Written 2026-12-06 for the AvP port.
//
// WHAT IT TESTS
//
// A sequence (OBANSEQC) holds its frames (OBASEQFR), and each frame says which place it takes in the sequence: the game puts it straight
// in that place, in a list just big enough to hold them all. The check as the level is read (post_input_processing) refuses a level where
// a place is outside the list or taken twice. Before the game builds a model, it asks each sequence whether it can be played
// (can_be_played), and that used to write each frame's start time into its place with no look at the place: it was safe only because the
// check had run first. Here can_be_played is asked of sequences the check never saw, as a model would be if that check were ever skipped:
// - two frames in their places, in either order the file holds them, can be played;
// - a frame one place past the list's end, one before its start, and two frames in one place can't, and nothing is written outside the
//   list.
// And the check as the level is read still refuses the same three.
//
// The game builds a model's sequences from the same frames (build_hierarchy, projload.cpp). It used to put each frame straight into the
// place the frame names, leaning on the same check. It now asks the sequence for its frames in their places (get_frames_by_place, the
// same FramesByPlace). Each sequence here is asked that too: the two that can be played give their frames in place order, and the three
// that can't give none. The last check reads projload.cpp to see that it does so: it asks get_frames_by_place, and indexes nothing by a
// frame's frame_ref_no itself. /FC in the .args makes __FILE__ this file's whole path, so it can find projload.cpp.
//
// HOW IT SEES A WRITE OUTSIDE A LIST
//
// A C++ program may supply its own new[] and delete[], and then all of it uses those. The ones below put 16 bytes of a known value on each
// side of every list, and when a list comes back, count it if any of them changed. Inside a new list, each 4 bytes hold 200, so a place
// nothing was put in reads as a start of 200: one that would fit after the frames here, so the old code took a sequence with a place
// left empty for one it could play. At 621d25ae, the code before this check, this test fails with the guards written, so they see a write.
// Since the fix, the list is a std::vector, which takes its bytes through operator new, not the new[] here, so these guards don't wrap it:
// a write past it is stopped by the STL's own checks, which the .args turns on (_MSVC_STL_HARDENING), as a crash (0xC0000409) with no
// check named.
//
// The bytes are built in memory. No level file is written or read.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <fstream>
#include <memory>
#include <new>
#include <sstream>
#include <string>

#include "chunk.hpp"
#include "mishchnk.hpp"
#include "animation_objects.hpp"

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

// THE LISTS' GUARDS (above). A list's block: its size in the first 16 bytes, a guard in the next 16, the list, and a guard after it
static size_t const GuardBytes = 16;
static unsigned char const GuardByte = 0xA5;
static int guardsWritten = 0;

static bool GuardHolds(unsigned char const * guard)
{
	for (size_t at = 0; at < GuardBytes; at++)
	{
		if (guard[at] != GuardByte)
		{
			return false;
		}
	}

	return true;
}

void * operator new[](size_t size)
{
	size_t const head = 2 * GuardBytes;
	unsigned char * const block = (unsigned char *)malloc(head + size + GuardBytes);

	if (!block)
	{
		throw std::bad_alloc();
	}

	memcpy(block, &size, sizeof(size));
	memset(block + GuardBytes, GuardByte, GuardBytes);

	// each 4 bytes of the list hold 200 (in the order the processor keeps a number's bytes, the smallest first)
	for (size_t at = 0; at < size; at++)
	{
		block[head + at] = (at % 4 == 0) ? 200 : 0;
	}

	memset(block + head + size, GuardByte, GuardBytes);
	return block + head;
}

void operator delete[](void * list) noexcept
{
	if (!list)
	{
		return;
	}

	unsigned char * const block = (unsigned char *)list - 2 * GuardBytes;
	size_t size = 0;

	memcpy(&size, block, sizeof(size));

	if (!GuardHolds(block + GuardBytes) || !GuardHolds(block + 2 * GuardBytes + size))
	{
		guardsWritten++;
	}

	free(block);
}

void operator delete[](void * list, size_t) noexcept
{
	operator delete[](list);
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

// A sequence's insides: its header (OBASEQHD: how many frames, the sequence's number, its sub-number and no extra numbers), then a frame for each place and
// start given, in that order (OBASEQFR: a turn of none, a move of none, the start, the place, no flags and no extra numbers). Gives back the
// bytes used
static size_t const HeaderBytes = 16;
static size_t const FrameBytes = 44;

static size_t PutSequence(char * where, int const * places, int const * starts, int frames)
{
	char * at = PutChunk(where, "OBASEQHD", HeaderBytes);
	memcpy(at, &frames, sizeof(frames));
	at += HeaderBytes;

	for (int i = 0; i < frames; i++)
	{
		char * const frame = PutChunk(at, "OBASEQFR", FrameBytes);
		float const noTurn = 1.0f;

		memcpy(frame + 12, &noTurn, sizeof(noTurn));   // the turn's w: x, y and z are 0
		memcpy(frame + 28, &starts[i], sizeof(int));
		memcpy(frame + 32, &places[i], sizeof(int));
		at = frame + FrameBytes;
	}

	return (size_t)(at - where);
}

// One of the game's source files, from the repository this test is in. Empty if it can't be read.
static std::string ReadSourceFile(char const * name)
{
	std::string const path = __FILE__;
	std::string::size_type const tests = path.rfind("tests");

	if (tests == std::string::npos)
	{
		return "";
	}

	std::ifstream file((path.substr(0, tests) + name).c_str(), std::ios::binary);
	std::stringstream all;
	all << file.rdbuf();
	return all.str();
}

// How many times the words are in the text
static int TimesIn(std::string const & text, char const * words)
{
	int count = 0;

	for (std::string::size_type at = text.find(words); at != std::string::npos; at = text.find(words, at + 1))
	{
		count++;
	}

	return count;
}

// The text with every space, tab and line end taken out
static std::string WithoutSpaces(std::string const & text)
{
	std::string kept;

	for (size_t i = 0; i < text.size(); i++)
	{
		if (text[i] != ' ' && text[i] != '\t' && text[i] != '\r' && text[i] != '\n')
		{
			kept += text[i];
		}
	}

	return kept;
}

// The game's model building (build_hierarchy, projload.cpp) gets each sequence's frames in their places from get_frames_by_place, and
// indexes no list by a frame's own frame_ref_no. When there are none, or they don't fit, it builds nothing (it gives back 0), and the
// model's loader stops the game on that 0, saying why, instead of writing through it.
static void ModelBuildingUsesThePlaces()
{
	std::string const loader = ReadSourceFile("avpx/game/levels/projload.cpp");
	int const asked = TimesIn(loader, "get_frames_by_place(");
	int const byOwnPlace = TimesIn(loader, "frame_ref_no");
	char what[300];
	snprintf(what, sizeof(what), "the game's model building (projload.cpp) asks get_frames_by_place (%d times) and uses no frame_ref_no "
		"itself (%d found)", asked, byOwnPlace);
	Check(!loader.empty() && asked > 0 && byOwnPlace == 0, what);

	std::string const squeezed = WithoutSpaces(loader);
	Check(TimesIn(squeezed, "if(!seqi()->get_frames_by_place(&frame_array)||frame_array.empty()){return0;}") == 1,
		"and when a sequence's frames don't fit their places, or there are none, it builds nothing: it gives back 0");
	Check(TimesIn(squeezed, "if(!hd->hierarchy_root){Stop_On_Model(riffname,hd->hierarchy_name,"
		"\"asequencehasnoframes,ortheydon'tfittheirplaces") == 1,
		"and the model's loader stops the game on that 0, saying why, before it writes through it");
}

int main()
{
	puts("The sequence places test");

	struct Row { int places[2]; int starts[2]; bool played; char const * what; };
	Row const rows[] =
	{
		{ { 0, 1 }, { 0, 100 }, true, "two frames in places 0 and 1, starting at 0 and 100, can be played" },
		{ { 1, 0 }, { 100, 0 }, true, "the same two held in the other order can too: each frame's place counts, not where the file holds it" },
		{ { 0, 2 }, { 0, 100 }, false, "a frame in place 2 of 2, one past the list's end, can't be played" },
		{ { -1, 0 }, { 0, 100 }, false, "a frame in place -1, before the list's start, can't" },
		{ { 0, 0 }, { 0, 100 }, false, "two frames in one place can't: place 1 would be read with nothing put in it" },
	};

	alignas(int) static char bytes[512];

	for (size_t i = 0; i < sizeof(rows) / sizeof(rows[0]); i++)
	{
		Row const & row = rows[i];
		File_Chunk file;
		Parent_File = &file;

		size_t const used = PutSequence(bytes, row.places, row.starts, 2);
		std::unique_ptr<Object_Animation_Sequence_Chunk> const sequence(new Object_Animation_Sequence_Chunk(&file, bytes, used));

		// asked as the game asks it before it builds a model, with no check run before
		int const before = guardsWritten;
		bool const played = sequence->can_be_played();

		Check(file.error_code == 0, "  its chunks are made, nothing refused as they are");
		Check(played == row.played, row.what);
		Check(guardsWritten == before, "  and nothing is written outside a list");

		// the game's model building asks for the frames in their places
		std::vector <Object_Animation_Sequence_Frame_Chunk *> placed;
		bool const inPlace = sequence->get_frames_by_place(&placed);
		bool const inOrder = placed.size() == 2 && placed[0] && placed[0]->frame_ref_no == 0 && placed[1] && placed[1]->frame_ref_no == 1;
		Check(inPlace == row.played && (!inPlace || inOrder),
		      row.played ? "  and the game's model building gets its frames in place order" : "  and the game's model building gets no frames from it");

		// the check as the level is read refuses the same ones
		sequence->post_input_processing();
		Check((file.error_code == 0) == row.played, row.played ? "  and the check as the level is read takes it" : "  and the check as the level is read refuses it");

		Parent_File = 0;
	}

	// the game's model building, read from its source
	ModelBuildingUsesThePlaces();

	printf("%d checks, %d failed\n", checksRun, checksFailed);
	return checksFailed ? 1 : 0;
}
