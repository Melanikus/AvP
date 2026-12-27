// spelled_path.h: a path as the disk spells it (written 2026-12-15 for the AvP port).
//
// WHY. Windows finds "FMVs/marineintro.bik" when the disk says "MarineIntro.bik": it ignores capital letters itself. Linux tells them apart, and Steam's files are never renamed,
// so the game's own spelling of a file name has to be looked up against what the disk holds, one part of the path at a time, ignoring the capitals A to Z (the name finder,
// avpx/platform/linux/platform_name_finder.h, used by avpx/platform/linux/os_compat_posix.cpp). Every open of the game's own (avp_fopen, avp_CreateFile, FileStream, FindFirstFile, the writing files of
// plain_write_posix.h) goes through it. Two libraries do not: Barry's film decoders (dependencies/libbinkdec, libsmackerdec) open their file with a standard stream, in code of
// their own that knows nothing of the game, so the film players (video/BinkPlayback.cpp, SmackerPlayback.cpp) spell the name with this before they hand it over.
//
// WHAT IT ANSWERS. On Windows the path as it is. On Linux the path the disk spells (or, for a part the disk doesn't have, the path as given from that part on: the open then fails
// by itself, as it should). FALSE when the name is REFUSED, and then nothing may open under any spelling of it: a folder that holds two names which differ only in capitals
// ("Foo.rif" and "foo.rif": a map pack can ship both, and a level file's names are hostile input) is ambiguous, and the game never guesses which is meant. The refusal is said on
// stderr and in the game's log by the finder's caller (os_compat_posix.cpp), once for each such folder and pair of names. The same answer is false for an empty path or one longer than
// the system's own limit, which no file could be opened by either.

#ifndef SPELLED_PATH_H
#define SPELLED_PATH_H

#include <string>

#ifndef _WIN32
#include <stddef.h>

// avpx/platform/linux/os_compat_posix.cpp (declared the same in avpx/platform/linux/include/windows.h)
extern bool Posix_SpellPath(const char *path, char *spelled, size_t room);
#endif

// Gives a path as the disk spells it. On Windows that is the path as it is. Elsewhere a name the disk holds twice in different capitals is refused, and false is given.
inline bool SpelledPath(const std::string &path, std::string *spelled)
{
#ifdef _WIN32
	*spelled = path;
	return true;
#else
	char made[4096];

	if (!Posix_SpellPath(path.c_str(), made, sizeof(made)))
	{
		return false;
	}

	*spelled = made;
	return true;
#endif
}

#endif   // SPELLED_PATH_H
