// What the input-size tests share (input_file_size_test, bink_file_size_test, smacker_file_size_test): their checks, and the big files they
// open. Written 2026-12-18 for the AvP port (Windows x64, AvP #471). avpx/engine/files/input_file_size.h says what the tests are about.
//
// THE FILES. Each test makes three files in the folder it runs in, named after the test so tests run side by side never share one: one of
// 2147483647 bytes (the most the game reads), one of 2147483648 (one more), and one of 4 GB and 100 bytes, which a 32-bit size reads as 100.
// They are sparse: the system keeps none of their bytes, so they take no room on the disk. A file that can't be made so fails the checks
// that use it, and is never made the ordinary way (that would take its whole size on the disk): a check that can't run is a failed one.

#ifndef INPUT_FILE_SIZE_FILES_H
#define INPUT_FILE_SIZE_FILES_H

#include <stdio.h>
#include <string>

#ifdef _WIN32
#include <windows.h>
#include <winioctl.h>
#else
#include <fcntl.h>
#include <unistd.h>
#endif

static int checksRun = 0;
static int checksFailed = 0;

static void Check(bool passed, const std::string &what)
{
	printf("  %s  %s\n", passed ? "ok    " : "FAILED", what.c_str());
	checksRun++;

	if (!passed)
	{
		checksFailed++;
	}
}

static const long long kMostReadable = 2147483647LL;
static const long long kOneTooMany = 2147483648LL;
static const long long kFourGigabytesAnd100 = (4LL << 30) + 100;

// Takes the file away, if it's there
static void RemoveFile(const std::string &path)
{
	remove(path.c_str());
}

// A new file of this many bytes that holds none of them (see THE FILES, above). False if it couldn't be made.
static bool MakeSparseFile(const std::string &path, long long bytes)
{
	RemoveFile(path);

#ifdef _WIN32
	HANDLE const file = ::CreateFileA(path.c_str(), GENERIC_READ | GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);

	if (file == INVALID_HANDLE_VALUE)
	{
		return false;
	}

	DWORD returned = 0;
	LARGE_INTEGER end;
	end.QuadPart = bytes;

	// Only once it's sparse is the end moved, so a file system that can't make it sparse never sets aside the bytes for real
	bool const made = ::DeviceIoControl(file, FSCTL_SET_SPARSE, NULL, 0, NULL, 0, &returned, NULL) &&
		::SetFilePointerEx(file, end, NULL, FILE_BEGIN) && ::SetEndOfFile(file);

	::CloseHandle(file);
#else
	// On Linux a file made longer by ftruncate holds no bytes for what it added: it is sparse by itself
	int const file = open(path.c_str(), O_RDWR | O_CREAT | O_EXCL, 0600);

	if (file < 0)
	{
		return false;
	}

	bool const made = ftruncate(file, (off_t)bytes) == 0;
	close(file);
#endif

	if (!made)
	{
		RemoveFile(path);
	}

	return made;
}

// The three files of one test, made once at its start and taken away at its end
struct BigFiles
{
	std::string most;         // 2147483647 bytes
	std::string oneTooMany;   // 2147483648 bytes
	std::string fourGigabytes;   // 4 GB and 100 bytes
	bool made;
};

static BigFiles MakeBigFiles(const std::string &testName)
{
	BigFiles files;
	files.most = testName + "_most.tmp";
	files.oneTooMany = testName + "_one_too_many.tmp";
	files.fourGigabytes = testName + "_four_gigabytes.tmp";

	bool const most = MakeSparseFile(files.most, kMostReadable);
	bool const tooMany = MakeSparseFile(files.oneTooMany, kOneTooMany);
	bool const four = MakeSparseFile(files.fourGigabytes, kFourGigabytesAnd100);

	Check(most && tooMany && four, "sparse files of 2147483647 bytes, 2147483648 bytes, and 4 GB and 100 bytes can be made here, for the checks that open them");
	files.made = most && tooMany && four;
	return files;
}

static void RemoveBigFiles(const BigFiles &files)
{
	RemoveFile(files.most);
	RemoveFile(files.oneTooMany);
	RemoveFile(files.fourGigabytes);
}

static int EndOfTest()
{
	printf("%d checks, %d failed\n", checksRun, checksFailed);
	printf("%s\n", checksFailed ? "SOME CHECKS FAILED" : "all checks passed");
	return checksFailed ? 1 : 0;
}

#endif
