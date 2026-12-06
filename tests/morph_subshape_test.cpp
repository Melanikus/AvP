// The morph sub-shape test: a morph's sub-shape with no header is refused as the level is read, so the level editor's save never meets one.
// Written 2026-12-06 for the AvP port.
//
// WHAT IT TESTS
//
// A shape that changes, a door for one, holds a morph (SHPMORPH): the sub-shapes it changes between (SUBSHAPE) and its frames (FRMMORPH),
// which name their sub-shapes by the number in each sub-shape's header (SUBSHPHD). Writing a level file starts by numbering a morph's
// sub-shapes (Shape_Morphing_Data_Chunk::prepare_for_output, chunk_shape.cpp), and that read every one's header with no check for none.
// The game never writes a level file, but the level editor saves one that way: it reads the level with the game's loader, then runs
// that step on the whole level. So a file of 140 bytes, a morph holding one sub-shape with no header, was read without a word and then
// stopped the editor at its save, with an access violation. The game's own levels have none: every one of their 12,035 sub-shapes, in
// 91 files, has its header.
//
// 1. That file, built here byte for byte as it was made for the finding: the loader refuses it, and the level's log says why.
// 2. The same file with the sub-shape's header (196 bytes): the loader takes it, and the save's first step numbers it and returns.
//
// If the loader ever takes the first file again, the test runs the save's first step on it too, with a crash caught, and says whether
// it crashed: so a failing run shows the crash itself, not only the missing refusal.
//
// HOW IT RUNS
//
// tests/build.ps1 compiles this with tests/morph_subshape_test.args, and the program gives back a non-zero result if any check failed.
// It needs no game files: it writes its own two, in a folder of its own that it makes inside the folder it runs in, named by its own
// process number, and deletes them when it's done.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include <string>
#include <vector>

#include "chunk.hpp"
#include "chunk_shape.hpp"
#include "mishchnk.hpp"

static int checksFailed = 0;

static void Check(bool good, const char *what)
{
	printf("  %s  %s\n", good ? "ok    " : "FAILED", what);

	if (!good)
	{
		checksFailed++;
	}
}

// ---- Stand-ins for the parts of the game the chunk code uses

// The loader opens its file through this. Here it's Windows' own CreateFile, as it is in the game (utilities.cpp), so the loader reads
// a real file, with the same settings the game gives.
HANDLE avp_CreateFile(const char *name, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES security, DWORD creation, DWORD flags, HANDLE model)
{
	return CreateFileA(name, access, share, security, creation, flags, model);
}

DWORD avp_GetFileAttributes(const char *)
{
	return INVALID_FILE_ATTRIBUTES;
}

// The memory code stops the game through these if the computer runs out of memory. Here that stops the test.
void avp_MessageBox(const char *message, int)
{
	puts(message);
}

void avp_exit(int code)
{
	exit(code);
}

// What the loader writes in the level's log, kept so the test can read why a file was refused
static std::vector<std::string> logLines;

void LogErrorStringC(const char *line)
{
	logLines.push_back(line ? line : "");
}

// The memory code tells the game's sounds about memory that's about to go. There are no sounds in this test.
void Sound_ForgetAddressesInside(const void *, size_t)
{
}

// ---- The two files

// Bytes of a level file, one chunk at a time: a chunk is its 8-letter name, then its size in bytes, header included, then what it holds
class Bytes
{
public:
	void Put(const char *name, const void *data, int dataBytes)
	{
		int const at = Open(name);
		bytes.insert(bytes.end(), (const char *)data, (const char *)data + dataBytes);
		Close(at);
	}

	int Open(const char *name)
	{
		int const at = (int)bytes.size();
		bytes.resize(bytes.size() + 12);
		memcpy(bytes.data() + at, name, 8);
		return at;
	}

	void Close(int at)
	{
		int const size = (int)bytes.size() - at;
		memcpy(bytes.data() + at + 8, &size, sizeof(size));
	}

	std::vector<char> bytes;
};

// A file holding an empty level environment (every file has to hold one, mishchnk.cpp) and a shape: its header, all zeros, and a morph
// holding one sub-shape, with or without its header. The header is 44 bytes: its flags, then its number (1), then all zeros.
static std::vector<char> MorphFile(bool subShapeHasHeader)
{
	Bytes file;
	int const whole = file.Open("REBINFF2");
	file.Close(file.Open("REBENVDT"));
	int const shape = file.Open("REBSHAPE");
	std::vector<char> const shapeHeader(68, 0);
	file.Put("SHPHEAD1", shapeHeader.data(), (int)shapeHeader.size());
	int const morph = file.Open("SHPMORPH");
	int const subShape = file.Open("SUBSHAPE");

	if (subShapeHasHeader)
	{
		std::vector<char> header(44, 0);
		int const number = 1;
		memcpy(header.data() + 4, &number, sizeof(number));
		file.Put("SUBSHPHD", header.data(), (int)header.size());
	}

	file.Close(subShape);
	file.Close(morph);
	file.Close(shape);
	file.Close(whole);
	return file.bytes;
}

static bool WriteTheFile(const std::string &path, const std::vector<char> &bytes)
{
	FILE *const out = fopen(path.c_str(), "wb");

	if (!out)
	{
		return false;
	}

	bool const written = fwrite(bytes.data(), 1, bytes.size(), out) == bytes.size();
	return fclose(out) == 0 && written;
}

// ---- Loading and saving

// The save's first step (prepare_for_output) on a loaded file, with a crash caught: gives back Windows' code for the crash, or 0 when
// it returned. Nothing in here has to be cleaned up when a crash jumps out of it, which is what lets it catch one.
static DWORD PrepareCaught(File_Chunk *file)
{
	__try
	{
		file->prepare_for_output();
	}
	__except (EXCEPTION_EXECUTE_HANDLER)
	{
		return GetExceptionCode();
	}

	return 0;
}

// What one file came to: whether the loader took it, whether its log has a line naming a header (SUBSHPHD), and, when the loader took
// it, what the save's first step did (a crash's code, or 0 when it returned)
struct Outcome
{
	bool loaded;
	bool logSaysHeader;
	DWORD crash;
};

// Writes a file, loads it through the game's loader as load_rif does, runs the save's first step when it was taken, and deletes it
static Outcome LoadAndSave(const std::string &path, const std::vector<char> &bytes)
{
	Outcome outcome = { false, false, 0 };

	if (!WriteTheFile(path, bytes))
	{
		printf("  FAILED  the test couldn't write %s\n", path.c_str());
		checksFailed++;
		return outcome;
	}

	logLines.clear();
	File_Chunk *const file = new File_Chunk(path.c_str());
	outcome.loaded = file->error_code == 0;

	for (const std::string &line : logLines)
	{
		if (line.find("SUBSHPHD") != std::string::npos)
		{
			outcome.logSaysHeader = true;
		}
	}

	if (outcome.loaded)
	{
		outcome.crash = PrepareCaught(file);

		if (outcome.crash)
		{
			printf("  (the save's first step crashed: exception 0x%08lX%s)\n", outcome.crash,
				outcome.crash == EXCEPTION_ACCESS_VIOLATION ? ", an access violation" : "");
		}
	}

	// A file whose save crashed may be half-way through a change, so it's left as it is rather than let go
	if (!outcome.crash)
	{
		delete file;
	}

	Parent_File = 0;
	DeleteFileA(path.c_str());
	return outcome;
}

static void TestAMorphsSubShapeNeedsItsHeader(const std::string &folder)
{
	puts("A morph's sub-shape with no header (chunk_shape.cpp Shape_Sub_Shape_Chunk::post_input_processing):");

	std::vector<char> const without = MorphFile(false);
	std::vector<char> const with = MorphFile(true);

	Check(without.size() == 140 && with.size() == 196, "the files are the finding's, 140 bytes without the header and 196 with it");

	Outcome const refused = LoadAndSave(folder + "WithoutTheHeader.rif", without);
	Check(!refused.loaded, "the loader refuses a morph's sub-shape with no header: it has no number, and the save numbers them by it");
	Check(refused.logSaysHeader, "and the level's log says why, naming the header (SUBSHPHD)");
	Check(refused.crash == 0, "and the save's first step never crashes on it (it isn't run on a refused file)");

	Outcome const taken = LoadAndSave(folder + "WithTheHeader.rif", with);
	Check(taken.loaded, "the same sub-shape with its header is taken");
	Check(taken.crash == 0, "and the save's first step numbers its sub-shapes and returns");
}

// The folder for this run's files, ending in a backslash. It's inside the folder the test runs in, and named by nothing but this program's
// number, as level_file_sum_test's is: nothing from outside can point it anywhere else.
static std::string TestFolder()
{
	return "morph_subshape_test_files_" + std::to_string(GetCurrentProcessId()) + "\\";
}

int main()
{
	// Every line goes out as soon as it's printed, so the last line shown is always the last step reached
	setvbuf(stdout, NULL, _IONBF, 0);

	std::string const folder = TestFolder();

	if (!CreateDirectoryA(folder.c_str(), NULL))
	{
		printf("  FAILED  the test couldn't make its own folder %s (a folder of that name may be left from an earlier run)\n", folder.c_str());
		return 1;
	}

	TestAMorphsSubShapeNeedsItsHeader(folder);

	RemoveDirectoryA(folder.c_str());

	puts(checksFailed ? "SOME CHECKS FAILED" : "All checks passed");
	return checksFailed ? 1 : 0;
}
