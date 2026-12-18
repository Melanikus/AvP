// spelled_path_probe.cpp: does a file name in the game's own spelling find Steam's file, and are two names that differ only in capitals refused? (written 2026-12-15 by Melanikus for the AvP port)
//
//   spelled_path_probe
//
// It makes a folder of its own under the system's temporary folder, with the files the checks need, runs the checks on it, and takes it away (only the files and folders it made, by their
// own names). It checks avpx/engine/files/spelled_path.h and avpx/platform/linux/os_compat_posix.cpp, the two things every open of the game's own files goes through:
//  - a name in lower case finds the file the disk spells in capitals, in the file and in each folder of the path ("fmvs/menubackground.bik" is "FMVs/Menubackground.bik");
//  - a file that is not there is not made up: the answer is true (the open then fails by itself) and the name keeps the spelling given from the first part that is missing;
//  - a folder that holds two names that differ only in capitals REFUSES a name that is either of them, in any spelling: the answer is false, nothing is opened, and the refusal is said;
//    a name in another folder, and a name in the same folder that is neither, are not refused;
//  - the same through the game's own open calls (CreateFileA, and std::ifstream of the spelled name, which is how the film decoders open), so a refused name opens nothing by that road either.
// On Windows the path is as it is, and the checks of the other three are not made.

#include "spelled_path.h"

#ifndef _WIN32
#include <windows.h>
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <fstream>
#include <string>

#ifndef _WIN32
#include <sys/stat.h>
#include <unistd.h>
#endif

static int checksFailed = 0;

static void Check(bool passed, const std::string &what)
{
	printf("  %s  %s\n", passed ? "ok    " : "FAILED", what.c_str());

	if (!passed)
	{
		checksFailed++;
	}
}

#ifdef _WIN32

int main()
{
	std::string spelled;

	Check(SpelledPath("fmvs/menubackground.bik", &spelled) && spelled == "fmvs/menubackground.bik", "on Windows a path is as it is");
	return checksFailed == 0 ? 0 : 1;
}

#else

static void Make(const std::string &path, bool folder)
{
	if (folder)
	{
		mkdir(path.c_str(), 0755);
		return;
	}

	FILE *const file = fopen(path.c_str(), "wb");

	if (file != NULL)
	{
		fputs("x", file);
		fclose(file);
	}
}

int main()
{
	char pattern[] = "/tmp/avp_spelled_path_probe_XXXXXX";
	char *const made = mkdtemp(pattern);

	if (made == NULL)
	{
		printf("FAILED  no temporary folder\n");
		return 1;
	}

	std::string const top = made;

	// the tree: FMVs/Menubackground.bik, Maps/Dup.rif and Maps/dup.rif (two names that differ only in capitals), Maps/Other.rif, Other/dup.rif
	Make(top + "/FMVs", true);
	Make(top + "/FMVs/Menubackground.bik", false);
	Make(top + "/Maps", true);
	Make(top + "/Maps/Dup.rif", false);
	Make(top + "/Maps/dup.rif", false);
	Make(top + "/Maps/Other.rif", false);
	Make(top + "/Other", true);
	Make(top + "/Other/dup.rif", false);

	std::string spelled;

	Check(SpelledPath(top + "/fmvs/menubackground.bik", &spelled) && spelled == top + "/FMVs/Menubackground.bik", "lower case finds the disk's capitals, in the folder and in the file");
	Check(SpelledPath(top + "/FMVS/MENUBACKGROUND.BIK", &spelled) && spelled == top + "/FMVs/Menubackground.bik", "upper case finds them too");
	Check(SpelledPath(top + "\\fmvs\\menubackground.bik", &spelled) && spelled == top + "/FMVs/Menubackground.bik", "a path with Windows' slashes is the same path");
	Check(SpelledPath(top + "/fmvs/nothere.bik", &spelled) && spelled == top + "/FMVs/nothere.bik", "a file that is not there is kept as given, in the folder that is");
	Check(SpelledPath(top + "/nofolder/menubackground.bik", &spelled) && spelled == top + "/nofolder/menubackground.bik", "a folder that is not there is kept as given");
	Check(SpelledPath(top + "/maps/other.rif", &spelled) && spelled == top + "/Maps/Other.rif", "a name that is not one of the two in a folder that holds two is found");
	Check(SpelledPath(top + "/other/DUP.rif", &spelled) && spelled == top + "/Other/dup.rif", "the same name in a folder that holds it once is found");

	// REFUSED: either of the two, in any spelling, and the folder's own name inside a longer path
	Check(!SpelledPath(top + "/Maps/Dup.rif", &spelled), "Dup.rif is refused: the folder holds Dup.rif and dup.rif");
	Check(!SpelledPath(top + "/Maps/dup.rif", &spelled), "dup.rif is refused too, not the one that happens to match");
	Check(!SpelledPath(top + "/maps/DUP.RIF", &spelled), "DUP.RIF is refused");

	// through the game's own open calls: nothing is opened under a refused name, and the others open
	{
		std::string through;

		Check(!SpelledPath(top + "/Maps/dup.rif", &through) && CreateFileA((top + "/Maps/dup.rif").c_str(), GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL) == INVALID_HANDLE_VALUE,
			"CreateFileA of dup.rif opens nothing");

		HANDLE const handle = CreateFileA((top + "/fmvs/menubackground.bik").c_str(), GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);

		Check(handle != INVALID_HANDLE_VALUE, "CreateFileA of fmvs/menubackground.bik opens the file");

		if (handle != INVALID_HANDLE_VALUE)
		{
			CloseHandle(handle);
		}

		// the film decoders open with a standard stream, of the name the film players spell first
		std::ifstream byTheDecoder;
		bool spelledOk = SpelledPath(top + "/fmvs/menubackground.bik", &through);

		byTheDecoder.open(through.c_str(), std::ifstream::in | std::ifstream::binary);
		Check(spelledOk && byTheDecoder.is_open(), "a standard stream opens the spelled name, as the film decoders do");

		std::ifstream notTheSpelled;

		notTheSpelled.open((top + "/fmvs/menubackground.bik").c_str(), std::ifstream::in | std::ifstream::binary);
		Check(!notTheSpelled.is_open(), "(for contrast) the same stream does not open the name as the game spells it: that was the bug");
	}

	// take away what was made, each by its own name
	unlink((top + "/FMVs/Menubackground.bik").c_str());
	rmdir((top + "/FMVs").c_str());
	unlink((top + "/Maps/Dup.rif").c_str());
	unlink((top + "/Maps/dup.rif").c_str());
	unlink((top + "/Maps/Other.rif").c_str());
	rmdir((top + "/Maps").c_str());
	unlink((top + "/Other/dup.rif").c_str());
	rmdir((top + "/Other").c_str());
	rmdir(top.c_str());

	if (checksFailed != 0)
	{
		printf("%d checks FAILED\n", checksFailed);
		return 1;
	}

	printf("all checks passed\n");
	return 0;
}

#endif
