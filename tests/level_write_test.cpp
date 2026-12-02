// A test of how the game writes a level file: File_Chunk::write_file (3dc/win95/mishchnk.cpp).
// Written 2026-12-01 by Melanikus (Drake) for the AvP port, AvP issue #255.
//
// WHAT IT TESTS
//
// Two rules for a level file the game writes:
// - Every byte of it is one the game meant to write. A chunk's block starts as zeros (Chunk::make_data_block_from_chunk, 3dc/win95/chunk.cpp),
//   so the bytes after a name that round it up to 4, which no chunk's writer touches, are written as 0.
// - The old level is replaced only once the new one is written whole and flushed to the disk, in one step, the same way a saved game is
//   (SaveFile_WriteSafely, 3dc/save_file_write.h). If anything goes wrong on the way, the old level is still there as it was, write_file says
//   so (FALSE), and nothing new is left beside it. TRUE means the new level is in place.
//
// HOW IT WORKS
//
// It writes real files, in a folder of its own beside where it runs, and takes it away again at the end:
// - a level written over an old one;
// - the same with the old one held open by another program that lets others read and write it, but not delete it (as a viewer or a virus
//   scanner can), so it can't be replaced;
// - the same with the old one held open by one that does let others delete it;
// - an old level marked read-only;
// - the new file's own place already taken by a folder.
// After each, the file at the level's name is either the new level (TRUE) or the old one, byte for byte (FALSE), and the folder holds nothing else.
// A chunk of the test's own, with a one-letter name, has the 2 bytes of rounding the test reads back.
//
// HOW IT RUNS
//
// tests/build.ps1 compiles it with the settings in tests/level_write_test.args, the game's own, and with the game's real chunk code. It prints a
// line for each check and ends "N checks, M failed", with a non-zero result if any failed.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>

#include <windows.h>

#include "chunk.hpp"
#include "mishchnk.hpp"
#include "huffman.hpp"

// The game's memory code stops the game through these if the computer runs out of memory. Here that stops the test.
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

// The memory code tells the game's sounds about memory that's about to go. There are no sounds in this test.
void Sound_ForgetAddressesInside(const void *, size_t)
{
}

// The game's own file calls put the game's folder in front of a name (3dc/utilities.cpp). Here every name is already the whole path, so
// they go to Windows as they are.
HANDLE avp_CreateFile(const char *name, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES security, DWORD disposition, DWORD flags, HANDLE templateFile)
{
	return ::CreateFileA(name, access, share, security, disposition, flags, templateFile);
}

DWORD avp_GetFileAttributes(const char *name)
{
	return ::GetFileAttributesA(name);
}

// -----------------------------------------------------------------------------------------------------------------
// The checks
// -----------------------------------------------------------------------------------------------------------------

static int checksFailed = 0;
static int checksMade = 0;

static void Check(bool passed, const char *what)
{
	printf("%s: %s\n", passed ? "ok" : "FAILED", what);
	checksMade++;

	if (!passed)
	{
		checksFailed++;
	}
}

// -----------------------------------------------------------------------------------------------------------------
// A chunk with a one-letter name
// -----------------------------------------------------------------------------------------------------------------

// 12 bytes of header (its name and its size), then the letter and the 0 after it, then 2 bytes that round it up to 16. Its writer leaves
// those 2 alone, as the game's own chunks with names do.
class OneLetterChunk : public Chunk
{
public:
	explicit OneLetterChunk(Chunk_With_Children *parent) : Chunk(parent, "ONELETTR") {}

	size_t size_chunk() override
	{
		return chunk_size = 16;
	}

	void fill_data_block(char *data_start) override
	{
		strncpy(data_start, identifier, 8);
		*(int *)(data_start + 8) = (int)chunk_size;
		data_start[12] = 'A';
		data_start[13] = 0;
	}
};

// Many blocks of the chunk's size, each filled with 0xA5 and given back, so the next block of that size is most likely one of them: a block
// that isn't cleared then shows 0xA5 where its writer wrote nothing
static void LeaveUsedBlocks(size_t size)
{
	std::vector<char *> blocks;

	for (int n = 0; n < 1000; n++)
	{
		char *block = new char[size];
		memset(block, 0xA5, size);
		blocks.push_back(block);
	}

	for (char *block : blocks)
	{
		delete[] block;
	}
}

// -----------------------------------------------------------------------------------------------------------------
// Files
// -----------------------------------------------------------------------------------------------------------------

// This run's own folder, beside where the test runs, named by nothing but this program's number
static std::string TestFolder()
{
	return "level_write_test_" + std::to_string(::GetCurrentProcessId());
}

static std::string ReadWholeFile(const std::string &path)
{
	std::string out;
	FILE *file = fopen(path.c_str(), "rb");

	if (!file)
	{
		return out;
	}

	char buffer[4096];
	size_t got;

	while ((got = fread(buffer, 1, sizeof buffer, file)) > 0)
	{
		out.append(buffer, got);
	}

	fclose(file);
	return out;
}

static bool WriteWholeFile(const std::string &path, const std::string &bytes)
{
	FILE *file = fopen(path.c_str(), "wb");

	if (!file)
	{
		return false;
	}

	bool const ok = fwrite(bytes.data(), 1, bytes.size(), file) == bytes.size();
	return fclose(file) == 0 && ok;
}

// The names in a folder, files and folders alike, but not . and ..
static std::vector<std::string> NamesIn(const std::string &folder)
{
	std::vector<std::string> names;
	WIN32_FIND_DATAA found;
	HANDLE const search = ::FindFirstFileA((folder + "\\*").c_str(), &found);

	if (search == INVALID_HANDLE_VALUE)
	{
		return names;
	}

	do
	{
		if (strcmp(found.cFileName, ".") != 0 && strcmp(found.cFileName, "..") != 0)
		{
			names.push_back(found.cFileName);
		}
	}
	while (::FindNextFileA(search, &found));

	::FindClose(search);
	return names;
}

// Whether the folder holds the level's file and nothing else
static bool OnlyTheLevelIn(const std::string &folder)
{
	std::vector<std::string> const names = NamesIn(folder);
	return names.size() == 1 && names[0] == "level.rif";
}

// Takes away everything in the folder (files, and folders with nothing in them), then the folder
static void TakeAway(const std::string &folder)
{
	for (std::string const &name : NamesIn(folder))
	{
		std::string const path = folder + "\\" + name;
		::SetFileAttributesA(path.c_str(), FILE_ATTRIBUTE_NORMAL);

		if (!::DeleteFileA(path.c_str()))
		{
			::RemoveDirectoryA(path.c_str());
		}
	}

	::RemoveDirectoryA(folder.c_str());
}

// What's in a level file the game wrote: the package, unpacked, if it is one; else nothing
static std::string Unpacked(const std::string &bytes)
{
	if (bytes.size() < sizeof(HuffmanPackage) || memcmp(bytes.data(), COMPRESSED_RIF_IDENTIFIER, 8) != 0)
	{
		return std::string();
	}

	HuffmanPackage const *package = (HuffmanPackage const *)bytes.data();
	char *data = HuffmanDecompressChecked(package, (int)bytes.size());

	if (!data)
	{
		return std::string();
	}

	std::string out(data, (size_t)package->UncompressedDataSize);
	free(data);
	return out;
}

// Whether an unpacked level holds the one-letter chunk, whole, with 0 in both bytes of its rounding
static bool HoldsTheLetterWithZeros(const std::string &level)
{
	size_t const at = level.find("ONELETTR");

	return at != std::string::npos && at + 16 <= level.size() && *(int const *)(level.data() + at + 8) == 16 && level[at + 12] == 'A' &&
		level[at + 13] == 0 && level[at + 14] == 0 && level[at + 15] == 0;
}

// -----------------------------------------------------------------------------------------------------------------
// The tests
// -----------------------------------------------------------------------------------------------------------------

static std::string const oldLevel = "the old level, as it was";

// A level of the test's own: the file chunk the game makes for an empty level, and the one-letter chunk in it
class TestLevel
{
public:
	TestLevel() : letter(new OneLetterChunk(&file)) {}

	File_Chunk file;
	OneLetterChunk *letter;   // the file chunk deletes it with its other children
};

static void TestTheRounding()
{
	TestLevel level;

	level.letter->size_chunk();
	LeaveUsedBlocks(16);
	char *block = level.letter->make_data_block_from_chunk();
	Check(block && block[12] == 'A' && block[13] == 0 && block[14] == 0 && block[15] == 0,
		"a chunk's block starts as zeros: the 2 bytes that round a one-letter name up to 4 are 0, not what the memory held before");
	delete[] block;
}

// Writes the level over the old one with the old one as hold() leaves it, then lets it go with release(), and checks the rule: TRUE means the new
// level is in place, FALSE means the old one is, byte for byte, and either way nothing else is in the folder
template <typename Hold, typename Release>
static void WriteOver(const char *what, bool mustReplace, bool mustKeep, Hold hold, Release release)
{
	std::string const folder = TestFolder();
	std::string const path = folder + "/level.rif";   // with /, as the game names its levels (avp_rifs/...)

	TakeAway(folder);
	::CreateDirectoryA(folder.c_str(), NULL);
	bool const madeOld = WriteWholeFile(path, oldLevel);
	hold(folder, path);

	BOOL written;
	{
		TestLevel level;
		LeaveUsedBlocks(level.file.size_chunk());
		written = level.file.write_file(path.c_str());
	}

	release(folder, path);

	std::string const now = ReadWholeFile(path);
	bool const replaced = HoldsTheLetterWithZeros(Unpacked(now));
	bool const kept = now == oldLevel;
	char line[512];

	snprintf(line, sizeof line, "%s: write_file says %s, and the level's file is %s", what, written ? "TRUE" : "FALSE",
		replaced ? "the new level" : kept ? "the old level, as it was" : ::GetFileAttributesA(path.c_str()) == INVALID_FILE_ATTRIBUTES ? "GONE" : "something else");
	Check(madeOld && ((written && replaced) || (!written && kept)), line);

	if (mustReplace)
	{
		Check(written && replaced, "and it's the new level, its padding 0");
	}

	if (mustKeep)
	{
		Check(!written && kept, "and it's the old level, as it was");
	}

	release(folder, path);   // a second time does nothing; the folder's own things go next
	std::vector<std::string> const names = NamesIn(folder);
	std::string left;

	for (std::string const &name : names)
	{
		left += (left.empty() ? "" : ", ") + name;
	}

	snprintf(line, sizeof line, "and the folder holds nothing but level.rif (it holds: %s)", left.c_str());
	Check(OnlyTheLevelIn(folder), line);
	TakeAway(folder);
}

static HANDLE held = INVALID_HANDLE_VALUE;

static void LetGo(const std::string &, const std::string &)
{
	if (held != INVALID_HANDLE_VALUE)
	{
		::CloseHandle(held);
		held = INVALID_HANDLE_VALUE;
	}
}

int main()
{
	TestTheRounding();

	WriteOver("a level written over the old one", true, false,
		[](const std::string &, const std::string &) {}, [](const std::string &, const std::string &) {});

	WriteOver("the old level held open, with reading and writing shared but not deleting", false, true,
		[](const std::string &, const std::string &path) {
			held = ::CreateFileA(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
		}, LetGo);

	WriteOver("the old level held open, with deleting shared too", false, false,
		[](const std::string &, const std::string &path) {
			held = ::CreateFileA(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING,
				FILE_ATTRIBUTE_NORMAL, NULL);
		}, LetGo);

	WriteOver("the old level marked read-only", false, true,
		[](const std::string &, const std::string &path) { ::SetFileAttributesA(path.c_str(), FILE_ATTRIBUTE_READONLY); },
		[](const std::string &, const std::string &path) { ::SetFileAttributesA(path.c_str(), FILE_ATTRIBUTE_NORMAL); });

	// The new file's place, before it takes the level's: a folder there means it can't be made. (Both names: the one write_file used for it
	// before #255, ~temp~level.rif, and the one saves use, level.rif.new.)
	WriteOver("the new file's place already taken by a folder", false, true,
		[](const std::string &folder, const std::string &) {
			::CreateDirectoryA((folder + "\\~temp~level.rif").c_str(), NULL);
			::CreateDirectoryA((folder + "\\level.rif.new").c_str(), NULL);
		},
		[](const std::string &folder, const std::string &) {
			::RemoveDirectoryA((folder + "\\~temp~level.rif").c_str());
			::RemoveDirectoryA((folder + "\\level.rif.new").c_str());
		});

	printf("%d checks, %d failed\n", checksMade, checksFailed);

	if (checksFailed)
	{
		printf("The level write test FAILED: %d check(s)\n", checksFailed);
		return 1;
	}

	puts("The level write test passed");
	return 0;
}
