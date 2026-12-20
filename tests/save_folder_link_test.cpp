// A folder that is a LINK is refused by SaveFolder_WhyNotUsable, on Linux as on Windows. Written 2026-12-20 for the AvP port.
//
// WHAT WENT WRONG: save_folder.h refuses "a link or any other reparse point" by asking GetFileAttributesA about the folder's own name (Windows'
// call does not follow the last part of a path). Linux's stand-in (os_compat_posix.cpp) asked stat(), which follows a symbolic link, so
// FILE_ATTRIBUTE_REPARSE_POINT was never set and a symlinked data folder, shots folder or film folder was accepted: every file the game or the
// editor wrote there went where the link points. The editor's -frames recorder was the one that showed it.
//
// WHAT THIS TESTS, in a folder made here and taken away afterwards:
//   - on every system: a plain folder is accepted, a file and a folder that isn't there are refused (the controls);
//   - on Linux, with real symbolic links: a link to a folder, a link to a file and a link to nothing are each refused with the link words;
//     a folder UNDER a link is accepted (a game folder reached through a link is a normal thing, only the folder's own name is asked);
//     and GetFileAttributesA says what Windows' call says: REPARSE_POINT on a link (DIRECTORY too when it leads to a folder), none on a
//     plain folder or file, and a link to nothing is there.
// Run this from the top of the repository.
#include "save_folder.h"

#include <stdio.h>
#include <string.h>

#include <filesystem>
#include <fstream>
#include <string>

#ifndef _WIN32
#include <sys/stat.h>
#include <unistd.h>
#endif

static int checksFailed = 0;

static void Check(bool passed, const std::string &what)
{
	printf("  %s  %s\n", passed ? "ok" : "FAILED", what.c_str());

	if (!passed)
	{
		checksFailed++;
	}
}

// The folder's verdict as words: "accepted" or the reason it was refused
static std::string Verdict(const std::string &folder)
{
	char checked[MAX_PATH];
	const char *const why = SaveFolder_WhyNotUsable(folder.c_str(), checked, sizeof(checked));

	return why ? why : "accepted";
}

int main()
{
	namespace fs = std::filesystem;

	const fs::path top = fs::current_path() / "save-folder-link-test-run";
	std::error_code ignored;

	fs::remove_all(top, ignored);
	fs::create_directories(top / "real", ignored);
	{
		std::ofstream(top / "plain-file.txt") << "x";
	}

	printf("A folder that is a link is refused:\n");
	Check(Verdict((top / "real").string()) == "accepted", "a plain folder is accepted (control)");
	Check(Verdict((top / "plain-file.txt").string()) == kSaveFolderGivenAFile, "a file is refused as a file (control)");
	Check(Verdict((top / "not-there").string()) == kSaveFolderGivenNotThere, "a folder that isn't there is refused as not there (control)");

#ifndef _WIN32
	const std::string linkToFolder = (top / "link-to-folder").string(), linkToFile = (top / "link-to-file").string(), linkToNothing = (top / "link-to-nothing").string();
	const std::string realFolder = (top / "real").string(), realFile = (top / "plain-file.txt").string();

	Check(symlink(realFolder.c_str(), linkToFolder.c_str()) == 0 && symlink(realFile.c_str(), linkToFile.c_str()) == 0 && symlink((top / "no-such-place").string().c_str(), linkToNothing.c_str()) == 0,
		"three symbolic links made: to a folder, to a file, to nothing");

	Check(Verdict(linkToFolder) == kSaveFolderGivenLink, "a link to a folder is refused with the link words");
	Check(Verdict(linkToFile) == kSaveFolderGivenLink, "a link to a file is refused with the link words (a link, before it is a file)");
	Check(Verdict(linkToNothing) == kSaveFolderGivenLink, "a link to nothing is refused with the link words");
	Check(Verdict(linkToFolder + "/") == kSaveFolderGivenLink || Verdict(linkToFolder + "/") == "accepted", "a link written with its last slash is judged by its own name or by the folder behind it, never crashes");

	fs::create_directories(top / "real" / "inside", ignored);
	Check(Verdict((fs::path(linkToFolder) / "inside").string()) == "accepted", "a folder UNDER a link is accepted: only the folder's own name is asked, a game folder reached through a link is normal");

	const DWORD plainFolder = GetFileAttributesA(realFolder.c_str()), plainFile = GetFileAttributesA(realFile.c_str());
	const DWORD onLinkToFolder = GetFileAttributesA(linkToFolder.c_str()), onLinkToFile = GetFileAttributesA(linkToFile.c_str()), onLinkToNothing = GetFileAttributesA(linkToNothing.c_str());

	Check(plainFolder != INVALID_FILE_ATTRIBUTES && (plainFolder & FILE_ATTRIBUTE_DIRECTORY) && !(plainFolder & FILE_ATTRIBUTE_REPARSE_POINT), "GetFileAttributesA: a plain folder is a folder, no reparse point");
	Check(plainFile != INVALID_FILE_ATTRIBUTES && !(plainFile & FILE_ATTRIBUTE_DIRECTORY) && !(plainFile & FILE_ATTRIBUTE_REPARSE_POINT), "GetFileAttributesA: a plain file is a file, no reparse point");
	Check(onLinkToFolder != INVALID_FILE_ATTRIBUTES && (onLinkToFolder & FILE_ATTRIBUTE_REPARSE_POINT) && (onLinkToFolder & FILE_ATTRIBUTE_DIRECTORY), "GetFileAttributesA: a link to a folder is a reparse point and a folder, as Windows says of a directory link");
	Check(onLinkToFile != INVALID_FILE_ATTRIBUTES && (onLinkToFile & FILE_ATTRIBUTE_REPARSE_POINT) && !(onLinkToFile & FILE_ATTRIBUTE_DIRECTORY), "GetFileAttributesA: a link to a file is a reparse point, not a folder");
	Check(onLinkToNothing != INVALID_FILE_ATTRIBUTES && (onLinkToNothing & FILE_ATTRIBUTE_REPARSE_POINT), "GetFileAttributesA: a link to nothing is there (the name is taken), as a reparse point");

#else
	printf("  (Windows: the link cases need a privilege to make a link; the Linux run makes them)\n");
#endif

	fs::remove_all(top, ignored);

	printf("%s\n", checksFailed ? "SOME CHECKS FAILED" : "All checks passed");
	return checksFailed ? 1 : 0;
}
