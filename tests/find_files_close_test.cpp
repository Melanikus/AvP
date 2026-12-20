// FindFiles lets go of its search handle. Written 2026-12-20 for the AvP port (gate 12, memory safety on Linux).
//
// WHAT WENT WRONG: FindFiles (FileStream.cpp) opens a search with FindFirstFile, reads every name, and returned without FindClose. On Windows that is one
// kernel handle left open each time; on Linux the search is an object holding the whole folder's names (about 41 KB for the game's folder), and the sanitizer
// reported one of those left at the end of every run. The game calls it at start (FastFile.cpp lists the *.FFL files) and when it lists the profiles.
//
// WHAT THIS TESTS, in a folder made here and taken away afterwards:
//   - FindFiles finds the files that match, none for a pattern that matches nothing (the controls, so a fix can't be a function that finds nothing);
//   - kRounds calls of FindFiles leave the process holding what it held before: the handle count on Windows (GetProcessHandleCount, as plain_write_test
//     measures), the heap's bytes in use on Linux (mallinfo2);
//   - POSITIVE CONTROL: the same number of FindFirstFile searches left open DO make that measure grow, by far more than the allowed slack, so a "no growth"
//     above can't be a measure that reads nothing. They are closed afterwards.
// Run this from the top of the repository. Non-zero if any check failed.
#include "FileStream.h"
#include "FastFile.h"

#include <windows.h>
#include <stdio.h>

#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#ifndef _WIN32
#include <malloc.h>
#endif

// FileStream can also read from the game's archives and says in the game's log why a file is too big to read. This test does neither: these are stand-ins that are
// never asked for anything (as plain_write_test's are).
FastFileHandle* FF_Find(const std::string &)
{
	return 0;
}

const std::string & FF_GetFastFileName(int32_t)
{
	static const std::string noName;
	return noName;
}

void LogString(const std::string &)
{
}

static int checksFailed = 0;

static void Check(bool passed, const std::string &what)
{
	printf("  %s  %s\n", passed ? "ok" : "FAILED", what.c_str());

	if (!passed)
	{
		checksFailed++;
	}
}

// What the process holds that a search left open would add to: kernel handles on Windows, heap bytes in use on Linux
static size_t Held()
{
#ifdef _WIN32
	DWORD count = 0;

	GetProcessHandleCount(GetCurrentProcess(), &count);
	return (size_t)count;
#else
	return (size_t)mallinfo2().uordblks;
#endif
}

#ifdef _WIN32
static size_t const kSlack = 8;               // handles the runtime may open for itself in between
static size_t const kControlLeast = 150;      // of 300 searches left open
static char const *const kUnit = "handles";
#else
static size_t const kSlack = 64 * 1024;       // bytes the heap may move by in between
static size_t const kControlLeast = 200 * 1024;   // of 300 searches left open: each holds its folder's names
static char const *const kUnit = "bytes";
#endif

int main()
{
	namespace fs = std::filesystem;

	int const kRounds = 300;
	const fs::path top = fs::current_path() / "find-files-close-test-run";
	std::error_code ignored;

	fs::remove_all(top, ignored);
	fs::create_directories(top, ignored);

	for (char const *name : { "one.txt", "two.txt", "three.txt", "other.dat" })
	{
		std::ofstream(top / name) << "x";
	}

	std::string const folder = top.generic_string() + "/";
	std::string const pattern = folder + "*.txt";

	std::vector<std::string> found;
	bool const foundSome = FindFiles(pattern, found);

	Check(foundSome && found.size() == 3, "FindFiles finds the 3 files that match *.txt (found " + std::to_string(found.size()) + ")");

	std::vector<std::string> none;

	Check(!FindFiles(folder + "*.nothing", none) && none.empty(), "and none for a pattern that matches nothing");

	// warm up what the first call may set up for good (a lock, a buffer), so only what each call leaves is measured
	for (int i = 0; i < 5; i++)
	{
		std::vector<std::string> again;

		FindFiles(pattern, again);
	}

	size_t const before = Held();

	for (int i = 0; i < kRounds; i++)
	{
		std::vector<std::string> again;

		FindFiles(pattern, again);
	}

	size_t const after = Held();
	size_t const grew = after > before ? after - before : 0;

	Check(grew <= kSlack, std::string(std::to_string(kRounds) + " calls of FindFiles leave the process holding ") + std::to_string(grew) + " more " + kUnit + " (at most " + std::to_string(kSlack) + ")");

	// the control: the same searches left open make the measure grow
	std::vector<HANDLE> open;
	WIN32_FIND_DATAA data;
	size_t const controlBefore = Held();

	for (int i = 0; i < kRounds; i++)
	{
		HANDLE const search = FindFirstFileA(pattern.c_str(), &data);

		if (search != INVALID_HANDLE_VALUE)
		{
			open.push_back(search);
		}
	}

	size_t const controlAfter = Held();
	size_t const controlGrew = controlAfter > controlBefore ? controlAfter - controlBefore : 0;

	Check(open.size() == (size_t)kRounds, "control: the searches opened by hand are all there (" + std::to_string(open.size()) + ")");
	Check(controlGrew >= kControlLeast, std::string("control: ") + std::to_string(kRounds) + " searches left open DO make it grow, by " + std::to_string(controlGrew) + " " + kUnit + " (at least " + std::to_string(kControlLeast) + ")");

	for (HANDLE const search : open)
	{
		FindClose(search);
	}

	fs::remove_all(top, ignored);

	printf("%d check(s) failed\n", checksFailed);
	return checksFailed ? 1 : 0;
}
