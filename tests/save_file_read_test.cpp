// The test for reading a saved game's file: every size is checked before it is used. Written 2026-12-06 for the AvP port.
//
// THE BUG. A save file is input from outside the game. The loader (LoadSavedGame, savegame.cpp) took the file's size from GetFileSize,
// which gives only its lower 32 bits, kept it in an int, asked for that much memory and read the file without looking at how much it
// got. So a file of 4 GB or more was read as its first few bytes; one of 2 GB to 4 GB gave a size below zero, which asked for more
// memory than there is and stopped the game; nothing said how big a save may be; and a short read left memory unset that the loader then
// read as the save. What a save's packed part said it unpacks to was held only by the unpacker's own limit, eight times the packed data.
// The list of saves (GetHeaderInfoForSaveSlot, menus.cpp) read each save's first block the same way. None of these read or wrote outside
// the memory set aside: the loader's own checks keep it inside.
//
// WHAT IT TESTS
//
// save_file_read.h, on real files made in a folder of the run's own and taken away afterwards:
//   1. a save's size is the file's whole size as a 64-bit number: for a small file, and for files of 4 GB and more and of 2 GB to 4 GB,
//      which the old way read as the lower 32 bits (a small number, and one below zero). Those two are sparse files: Windows keeps no
//      bytes for them, so they take no room on the disk, and Windows takes them away when the test closes them, even if it stops;
//   2. the sizes a save may be: more than none and up to 32 MB, which the largest save measured is far inside;
//   3. a read has to get every byte: asking for more than the file holds (a read that comes back short) fails, and so does reading a
//      file opened only for writing;
//   4. the lines for the log, which never name the file;
// and, by reading the source, because the loader and the list of saves need the whole game to run:
//   5. LoadSavedGame takes the size through SaveFile_SizeOf, holds it to SaveFile_SizeIsUsable before it sets memory aside, reads
//      through SaveFile_ReadAll, and a refused size or a short read is a broken save; GetFileSize and a bare ReadFile are gone;
//   6. it holds what the packed part says it unpacks to before HuffmanDecompressChecked sets memory aside for it;
//   7. the list of saves takes each one's size and first block the same way.
//
// HOW IT RUNS
//
// tests/build.ps1 compiles this, and the program gives back a non-zero result if any check failed. Run it from the top of the
// repository: that's where the source it reads is found from. It makes its files in a folder of its own under Windows' folder for
// temporary files (GetTempPathA), so a run that stops halfway leaves them there, never in the repository. It needs no game files.
//
// RED FIRST: with save_file_read.h holding the old way (the size from GetFileSize as an int, any size but 0 taken, a read taken
// whatever it got) and savegame.cpp and menus.cpp as they were, checks 1, 2, 3, 5, 6 and 7 fail.
#include "save_file_read.h"

#include <winioctl.h>
#include <stdio.h>
#include <string.h>
#include <fstream>
#include <limits>
#include <sstream>
#include <string>

#include "source_slice.h"

static int checksFailed = 0;

static void Check(bool passed, std::string const &what)
{
	printf("  %s  %s\n", passed ? "ok" : "FAILED", what.c_str());

	if (!passed)
	{
		checksFailed++;
	}
}

static std::string ReadSourceFile(const char *name)
{
	std::ifstream file(name, std::ios::binary);
	std::stringstream all;
	all << file.rdbuf();

	std::string const text = all.str();
	std::string plain;
	plain.reserve(text.size());

	for (char const letter : text)
	{
		if (letter != '\r')
		{
			plain += letter;
		}
	}

	return plain;
}

// The text from one marker up to the next (source_slice.h). A marker that isn't there is a failed check of its own, named by the marker.
static std::string Between(std::string const &text, const char *from, const char *to)
{
	return SourceSlice(text, from, to, kSliceEndAfterTheStart, [](const std::string &why) { Check(false, why.c_str()); });
}

static bool Has(std::string const &text, const char *words)
{
	return text.find(words) != std::string::npos;
}

static bool ComesBefore(std::string const &text, const char *first, const char *second)
{
	size_t const a = text.find(first);
	size_t const b = text.find(second);

	return a != std::string::npos && b != std::string::npos && a < b;
}

// ---- Real files, in a folder of this run's own

static std::string folder;

static void WriteWhole(std::string const &path, const char *bytes, DWORD size)
{
	HANDLE const file = ::CreateFileA(path.c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
	DWORD written = 0;

	if (file != INVALID_HANDLE_VALUE)
	{
		::WriteFile(file, bytes, size, &written, NULL);
		::CloseHandle(file);
	}
}

static HANDLE Open(std::string const &path, DWORD access)
{
	return ::CreateFileA(path.c_str(), access, 0, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
}

// A file of this many bytes that holds none of them: a sparse file, which Windows takes away when it's closed. INVALID_HANDLE_VALUE if it
// couldn't be made, which fails the checks that use it: a check that can't run is a failed one.
static HANDLE SparseFileOf(std::string const &path, long long bytes)
{
	HANDLE const file = ::CreateFileA(path.c_str(), GENERIC_READ | GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
		FILE_ATTRIBUTE_NORMAL | FILE_FLAG_DELETE_ON_CLOSE, NULL);

	if (file == INVALID_HANDLE_VALUE)
	{
		return file;
	}

	DWORD returned = 0;
	LARGE_INTEGER end;
	end.QuadPart = bytes;

	// Only once it's sparse is the end moved, so a file system that can't make it sparse never sets aside the bytes for real
	if (!::DeviceIoControl(file, FSCTL_SET_SPARSE, NULL, 0, NULL, 0, &returned, NULL) ||
		!::SetFilePointerEx(file, end, NULL, FILE_BEGIN) || !::SetEndOfFile(file))
	{
		::CloseHandle(file);
		return INVALID_HANDLE_VALUE;
	}

	return file;
}

static long long const kFourGigabytesAnd100 = (4LL << 30) + 100;
static long long const kThreeGigabytes = 3LL << 30;

static void TestTheSize()
{
	puts("1. a save's size is the whole file's, as a 64-bit number");

	std::string const fiveBytes = folder + "/five.sav";
	WriteWhole(fiveBytes, "abcde", 5);
	HANDLE const five = Open(fiveBytes, GENERIC_READ);
	Check(SaveFile_SizeOf(five) == 5, "a file of 5 bytes is 5 bytes");
	::CloseHandle(five);

	HANDLE const huge = SparseFileOf(folder + "/huge.sav", kFourGigabytesAnd100);
	Check(huge != INVALID_HANDLE_VALUE, "a sparse file of 4 GB and 100 bytes can be made here, for the next two checks");
	Check(huge != INVALID_HANDLE_VALUE && ::GetFileSize(huge, NULL) == 100,
		"its lower 32 bits alone, as the game used to read it, say 100 bytes (the control: the old way is fooled by this file)");
	Check(huge != INVALID_HANDLE_VALUE && SaveFile_SizeOf(huge) == kFourGigabytesAnd100, "SaveFile_SizeOf gives all 4,294,967,396 bytes");
	Check(huge != INVALID_HANDLE_VALUE && !SaveFile_SizeIsUsable(SaveFile_SizeOf(huge)), "and that size is refused");
	::CloseHandle(huge);

	HANDLE const below = SparseFileOf(folder + "/below.sav", kThreeGigabytes);
	Check(below != INVALID_HANDLE_VALUE && (int)::GetFileSize(below, NULL) < 0,
		"a file of 3 GB, kept in an int as the game used to, is a size below zero (the control)");
	Check(below != INVALID_HANDLE_VALUE && SaveFile_SizeOf(below) == kThreeGigabytes && !SaveFile_SizeIsUsable(SaveFile_SizeOf(below)),
		"SaveFile_SizeOf gives all 3 GB of it, and that is refused");
	::CloseHandle(below);

	Check(SaveFile_SizeOf(INVALID_HANDLE_VALUE) == -1, "a size Windows can't give is -1");
}

static void TestTheSizesASaveMayBe()
{
	puts("2. the sizes a save may be");

	Check(SaveFile_SizeIsUsable(1) && SaveFile_SizeIsUsable(151244) && SaveFile_SizeIsUsable(350459),
		"1 byte, the largest save measured (151,244 bytes) and the most one unpacked to (350,459) may be loaded");
	Check(SaveFile_SizeIsUsable(32LL << 20), "and so may 32 MB, the most");
	Check(!SaveFile_SizeIsUsable((32LL << 20) + 1), "but not a byte more");
	Check(!SaveFile_SizeIsUsable(0), "an empty file is refused");
	Check(!SaveFile_SizeIsUsable(-1) && !SaveFile_SizeIsUsable((std::numeric_limits<long long>::min)()), "and so is a size below zero");
	Check(!SaveFile_SizeIsUsable((std::numeric_limits<long long>::max)()), "and the largest size there is");
}

static void TestReadingIt()
{
	puts("3. a read has to get every byte");

	std::string const fiveBytes = folder + "/five.sav";
	WriteWhole(fiveBytes, "abcde", 5);

	char got[16];
	memset(got, 'x', sizeof(got));
	HANDLE const whole = Open(fiveBytes, GENERIC_READ);
	Check(SaveFile_ReadAll(whole, got, 5) && memcmp(got, "abcde", 5) == 0 && got[5] == 'x', "all 5 bytes of a file of 5 are read, and no more");
	::CloseHandle(whole);

	HANDLE const shortOne = Open(fiveBytes, GENERIC_READ);
	Check(!SaveFile_ReadAll(shortOne, got, 10), "asking for 10 bytes of a file of 5 comes back short, and fails");
	::CloseHandle(shortOne);

	HANDLE const writeOnly = Open(fiveBytes, GENERIC_WRITE);
	Check(writeOnly != INVALID_HANDLE_VALUE && !SaveFile_ReadAll(writeOnly, got, 5), "a file that can't be read fails");
	::CloseHandle(writeOnly);

	::DeleteFileA(fiveBytes.c_str());
}

static void TestTheLines()
{
	puts("4. the lines for the log");

	Check(SaveFile_SizeRefusalLine(-1) == "save: not loaded: its file's size can't be found", "a size that can't be found");
	Check(SaveFile_SizeRefusalLine(0) == "save: not loaded: its file is empty", "an empty file");
	Check(SaveFile_SizeRefusalLine(kFourGigabytesAnd100) == "save: not loaded: its file is 4294967396 bytes, larger than any save the game makes",
		"a file too big, with its whole size");
	Check(SaveFile_ShortReadLine(151244) == "save: not loaded: its file of 151244 bytes couldn't be read whole", "a short read");
	Check(SaveFile_UnpackedRefusalLine(0) == "save: not loaded: it says it unpacks to 0 bytes, which no save does", "a package that unpacks to nothing");
	Check(SaveFile_UnpackedRefusalLine((32LL << 20) + 1) == "save: not loaded: it says it unpacks to 33554433 bytes, larger than any save the game makes",
		"a package that unpacks to too much");
}

// ---- The game's own code, read

static void TestTheLoader()
{
	std::string const saves = ReadSourceFile("avpx/game/levels/savegame.cpp");
	std::string const loading = Between(saves, "void LoadSavedGame()\n{", "\n}\n");

	puts("5. LoadSavedGame takes the size and the bytes through save_file_read.h");

	Check(Has(saves, "#include \"save_file_read.h\""), "savegame.cpp includes save_file_read.h");
	Check(Has(loading, "\t\tlong long const bytes = SaveFile_SizeOf(file);\n\n\t\tif (!SaveFile_SizeIsUsable(bytes))\n\t\t{\n"
		"\t\t\tLogString(SaveFile_SizeRefusalLine(bytes));\n\t\t\tterminal_error = TRUE;\n\t\t}"),
		"the size comes from SaveFile_SizeOf, and one a save may not be is refused, with its line, as a broken save");
	Check(ComesBefore(loading, "if (!SaveFile_SizeIsUsable(bytes))", "AllocateMem(LoadInfo.BufferSize)"),
		"the size is held before any memory is set aside for it");
	Check(Has(loading, "\t\t\tif (!SaveFile_ReadAll(file, LoadInfo.BufferStart, (DWORD)LoadInfo.BufferSize))\n\t\t\t{\n"
		"\t\t\t\tLogString(SaveFile_ShortReadLine(bytes));\n\t\t\t\tterminal_error = TRUE;\n\t\t\t}"),
		"the file is read through SaveFile_ReadAll, and a read that doesn't get every byte is a broken save, with its line");
	Check(!Has(loading, "GetFileSize(") && !Has(loading, "ReadFile(") && !Has(loading, "bytes_read"),
		"GetFileSize's lower 32 bits and a read whose amount nobody looks at are gone");
	Check(Has(loading, "\t// attempt to access level header\n\tif (!terminal_error)\n\t{"), "the save is looked at only when it was read whole");

	puts("6. what the packed part says it unpacks to is held first");

	Check(Has(loading, "long long const unpacked = ((HuffmanPackage const *)LoadInfo.BufferPos)->UncompressedDataSize;") &&
		Has(loading, "\t\t\tif (!SaveFile_SizeIsUsable(unpacked))\n\t\t\t{\n\t\t\t\tLogString(SaveFile_UnpackedRefusalLine(unpacked));\n"
			"\t\t\t\tterminal_error = TRUE;\n\t\t\t}"),
		"the number the package gives is held to the sizes a save may be, and one too big is refused, with its line");
	Check(ComesBefore(loading, "if (!SaveFile_SizeIsUsable(unpacked))", "HuffmanDecompressChecked("),
		"before the unpacker sets any memory aside for it");
}

static void TestTheListOfSaves()
{
	puts("7. the list of saves reads each one's first block the same way");

	std::string const menus = ReadSourceFile("avpx/game/menus/menus.cpp");
	std::string const slot = Between(menus, "static void GetHeaderInfoForSaveSlot(SAVE_SLOT_HEADER* save_slot, const char* filename)\n{", "\n}\n");

	Check(Has(menus, "#include \"save_file_read.h\""), "menus.cpp includes save_file_read.h");
	Check(Has(slot, "long long const file_size = SaveFile_SizeOf(file);") &&
		Has(slot, "if (file_size < (long long)sizeof(LEVEL_SAVE_BLOCK) || !SaveFile_SizeIsUsable(file_size))"),
		"a slot's file has its whole size, held to the sizes a save may be, or the slot is listed as empty");
	Check(Has(slot, "bool const read = SaveFile_ReadAll(file, &block, sizeof(block));") && Has(slot, "if (!read)\n\t{\n\t\treturn;\n\t}") &&
		ComesBefore(slot, "if (!read)", "block.header.type != SaveBlock_MainHeader"),
		"its first block is read whole before it's looked at, or the slot is listed as empty");
	Check(!Has(slot, "GetFileSize(") && !Has(slot, "ReadFile(") && !Has(slot, "bytes_read"), "GetFileSize and the unchecked read are gone");
}

int main()
{
	// A folder of this run's own under Windows' folder for temporary files. GetTempPathA gives that folder's name, which ends with a
	// '\' and is at most MAX_PATH + 1 letters long, and answers with its length, or 0 if it can't. The call and the check both take the
	// buffer's size from sizeof(temporary), so the two can't come apart: an answer as long as the buffer or longer means it didn't fit
	char temporary[MAX_PATH + 2] = {};
	DWORD const length = ::GetTempPathA((DWORD)sizeof(temporary), temporary);

	Check(length > 0 && length < sizeof(temporary), "Windows gives its folder for temporary files, where this run makes a folder of its own");
	folder = std::string(temporary) + "save_file_read_test_files_" + std::to_string(::GetCurrentProcessId());
	::CreateDirectoryA(folder.c_str(), NULL);

	TestTheSize();
	TestTheSizesASaveMayBe();
	TestReadingIt();
	TestTheLines();
	TestTheLoader();
	TestTheListOfSaves();

	::DeleteFileA((folder + "/five.sav").c_str());
	::RemoveDirectoryA(folder.c_str());

	printf("%s\n", checksFailed ? "SOME CHECKS FAILED" : "all checks passed");
	return checksFailed ? 1 : 0;
}
