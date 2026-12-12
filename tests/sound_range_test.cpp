// The sound range test: a sound's inner and outer range, as a level file gives them, are held to FarthestPlace (2^24) as they're read,
// and the level loads, with the log saying so once for each range held; at the level's scale, a sound's range is held to the same, and a
// light's range still to 2^28. Written 2026-12-12 by Melanikus for the AvP port (R-RIF-2 item 8, as narrowed 2026-12-12).
//
// WHAT IT TESTS
//
// A sound's two ranges, how far off it starts to fade and how far off it's heard, in millimetres, come in four kinds of chunk: a placed
// sound (SOUNDOB2), a sound by number (INDSOUND), a track's sound (TRAKSOUN) and a break's sound (FRGSOUND). A range past FarthestPlace
// refused the level (CheckSoundRange, 2026-12-05); now FixSoundRange (chunk.hpp) puts it at FarthestPlace before anything uses it, and the
// level loads. A range is kept as a whole number with no sign, so -1 in the file reads as 4294967295, and is held too.
//
// 1-4. Each kind in turn (SOUNDOB2, INDSOUND, TRAKSOUN, FRGSOUND): an inner range one past FarthestPlace loads as FarthestPlace, and the
//    log says so once, naming the kind, and so does an outer one; 2^28, the bound first written, and -1 load as FarthestPlace too; the
//    game's own largest, 1,000,000, and FarthestPlace itself load as they are, with nothing logged.
// 5. At the level's scale (level_scale.h): a sound's range of FarthestPlace at a scale of 10 is held to FarthestPlace, and logged; a
//    light's range is held to 2^28 only, as before; a sound's range of 1,000,000 at a scale of 0.45 is 450,000, with nothing logged.
// 6. A break's sound (FRGSOUND) of 20 bytes, its numbers and no file name after them, as ten maps in the community's pack give it
//    (FuryB.RIF and TheRut.rif among them), loads with no sound, and the log says so once; written back, it is 36 bytes, the same 20
//    and no name as 4 zero bytes; and read again, it loads with no sound and nothing logged. It refused the level. (Added 2026-12-12.)
// The bytes are built in memory. No level file is written or read.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <memory>
#include <string>
#include <vector>

#include "chunk.hpp"
#include "mishchnk.hpp"
#include "chunk_sound.hpp"
#include "chunk_object.hpp"
#include "chunk_fragments.hpp"
#include "level_scale.h"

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

// The log's last line, and how many lines it has had since ForgetTheLog: a range held is written here (ReportFixedValue, chunk.cpp)
static std::string lastLine;
static int lines = 0;

void LogErrorStringC(const char * line)
{
	lastLine = line ? line : "";
	lines++;
}

static void ForgetTheLog()
{
	lastLine.clear();
	lines = 0;
}

// Whether exactly one line was logged since ForgetTheLog, and it says this
static bool LoggedOnce(char const * says)
{
	return lines == 1 && lastLine.find(says) != std::string::npos;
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

// The four kinds of chunk a sound's ranges come in
enum SoundKind
{
	kPlacedSound,
	kSoundByNumber,
	kTrackSound,
	kBreakSound,
	kSoundKinds
};

// Where each kind keeps its two ranges (the outer right after the inner), and its size with every name empty (a name takes 4 bytes, all
// zero, when there is none): a placed sound has its place first (12 bytes), then the ranges, a loudness, a pitch, its flags and two names
// (chunk_sound.cpp); a sound by number its number and its file's name first, and a count of extra numbers last; a track's sound and a
// break's sound start with the ranges (chunk_object.cpp, chunk_fragments.cpp), and a break's sound's file is named "a"
struct SoundLayout
{
	char const * name;
	size_t bytes;
	size_t innerAt;
};

static SoundLayout const layouts[kSoundKinds] = { { "SOUNDOB2", 44, 12 }, { "INDSOUND", 32, 8 }, { "TRAKSOUN", 28, 0 }, { "FRGSOUND", 24, 0 } };

// The two ranges a sound of this kind has once its chunk is read, every other byte 0; false when the level is refused. 64 bytes of zeros
// follow the chunk, as a level's padding would. The log is forgotten first, so a check can read what this one said.
template <class Kind>
static bool Read(char const * data, size_t bytes, unsigned long * inner, unsigned long * outer)
{
	File_Chunk file;
	Parent_File = &file;

	std::unique_ptr<Kind> const made(new Kind(&file, data, bytes));
	bool const loaded = (file.error_code == 0);

	*inner = made->inner_range;
	*outer = made->outer_range;
	Parent_File = 0;
	return loaded;
}

static bool RangesLoadAs(SoundKind kind, uint32_t inner, uint32_t outer, unsigned long * innerNow, unsigned long * outerNow)
{
	SoundLayout const & layout = layouts[kind];
	std::vector<char> data(layout.bytes + 64, 0);

	memcpy(&data[layout.innerAt], &inner, sizeof(inner));
	memcpy(&data[layout.innerAt + 4], &outer, sizeof(outer));

	if (kind == kBreakSound)
	{
		data[20] = 'a';
	}

	ForgetTheLog();

	switch (kind)
	{
	case kPlacedSound:
		return Read<Sound_Object_Chunk>(&data[0], layout.bytes, innerNow, outerNow);
	case kSoundByNumber:
		return Read<Indexed_Sound_Chunk>(&data[0], layout.bytes, innerNow, outerNow);
	case kTrackSound:
		return Read<Object_Track_Sound_Chunk>(&data[0], layout.bytes, innerNow, outerNow);
	default:
		return Read<Fragment_Type_Sound_Chunk>(&data[0], layout.bytes, innerNow, outerNow);
	}
}

int main()
{
	puts("The sound range test");

	uint32_t const farthest = (uint32_t)FarthestPlace;
	unsigned long inner = 0, outer = 0;

	for (int k = 0; k < kSoundKinds; k++)
	{
		SoundKind const kind = (SoundKind)k;
		std::string const name = layouts[k].name;

		printf("%d. %s\n", k + 1, name.c_str());

		bool loaded = RangesLoadAs(kind, farthest + 1, farthest, &inner, &outer);
		Check(loaded && inner == farthest && outer == farthest && LoggedOnce("was 16777217 and is now 16777216") && LoggedOnce(name.c_str()),
			(name + ": an inner range one past FarthestPlace loads as FarthestPlace, and the log says so once, naming the kind").c_str());

		loaded = RangesLoadAs(kind, 1000, farthest + 1, &inner, &outer);
		Check(loaded && inner == 1000 && outer == farthest && LoggedOnce("is now 16777216") && LoggedOnce("outer range"),
			(name + ": and so does an outer range").c_str());

		loaded = RangesLoadAs(kind, 1000, 1u << 28, &inner, &outer);
		Check(loaded && outer == farthest && LoggedOnce("was 268435456 and is now 16777216"),
			(name + ": 2^28, the bound first written, loads as FarthestPlace too").c_str());

		loaded = RangesLoadAs(kind, 1000, 0xffffffffu, &inner, &outer);
		Check(loaded && outer == farthest && LoggedOnce("is now 16777216"), (name + ": and so does -1 in the file, read as 4294967295").c_str());

		loaded = RangesLoadAs(kind, 1000000, farthest, &inner, &outer);
		Check(loaded && inner == 1000000 && outer == farthest && lines == 0,
			(name + ": the game's own largest, 1,000,000, and FarthestPlace itself load as they are, with nothing logged").c_str());
	}

	puts("5. at the level's scale");
	ForgetTheLog();
	Check(ScaledSoundRangeWithin(16777216.0, 10.0, "a sound's range, at the level's scale") == 16777216ul && LoggedOnce("is now 16777216"),
		"a sound's range of FarthestPlace at a scale of 10 is held to FarthestPlace, and the log says so");
	ForgetTheLog();
	Check(ScaledRangeWithin(16777216.0, 10.0, "a light's range, at the level's scale") == 167772160ul && lines == 0,
		"a light's range of FarthestPlace at a scale of 10 is 167,772,160, under 2^28, with nothing logged");
	ForgetTheLog();
	Check(ScaledRangeWithin(268435456.0, 10.0, "a light's range, at the level's scale") == 268435456ul && LoggedOnce("is now 268435456"),
		"a light's range is still held to 2^28");
	ForgetTheLog();
	Check(ScaledSoundRangeWithin(1000000.0, 0.45, "a sound's range, at the level's scale") == 450000ul && lines == 0,
		"a sound's range of 1,000,000 at a scale of 0.45 is 450,000, with nothing logged");

	puts("6. a break's sound with no file name");
	{
		// its ranges 5000 and 40000, a loudness of 127, a pitch and a spare number of 0, and the chunk ends: 20 bytes, 64 of padding after
		std::vector<char> data(20 + 64, 0);
		uint32_t const numbers[] = { 5000, 40000, 127, 0, 0 };

		memcpy(&data[0], numbers, sizeof(numbers));
		ForgetTheLog();

		File_Chunk file;
		Parent_File = &file;

		std::unique_ptr<Fragment_Type_Sound_Chunk> const sound(new Fragment_Type_Sound_Chunk(&file, &data[0], 20));
		Check(file.error_code == 0 && !sound->wav_name && sound->inner_range == 5000 && sound->outer_range == 40000 &&
		      LoggedOnce("a break's sound (FRGSOUND)") && LoggedOnce("has no file name, so the break plays no sound"),
		      "20 bytes with no file name load, with no sound and its numbers as the file gives them, and the log says so once");

		// written back: the 12-byte heading, the same 20 bytes, and 4 zero bytes for no name
		size_t const size = sound->size_chunk();
		std::unique_ptr<char[]> const written(sound->make_data_block_from_chunk());
		char const noName[4] = {};
		bool const back = size == 36 && written && memcmp(&written[0], "FRGSOUND", 8) == 0 && memcmp(&written[12], &data[0], 20) == 0 &&
		                  memcmp(&written[32], noName, 4) == 0;

		Check(back, "written back, it is 36 bytes: the same 20, and no name as 4 zero bytes");

		if (back)
		{
			ForgetTheLog();

			std::unique_ptr<Fragment_Type_Sound_Chunk> const again(new Fragment_Type_Sound_Chunk(&file, &written[12], 24));
			Check(file.error_code == 0 && !again->wav_name && lines == 0, "and read again, it loads with no sound, and nothing logged");
		}

		Parent_File = 0;
	}

	printf("%d checks, %d failed\n", checksRun, checksFailed);
	return checksFailed ? 1 : 0;
}
