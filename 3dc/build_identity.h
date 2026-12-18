// Which build of the game is running, for the top of the log. Written 2026-11-07 by Melanikus for the AvP port.
//
// A tester's log is only useful if it says which program wrote it. So the log starts with the version and the commit it was built from,
// when the build script said them, and always with the program file's own size and fingerprint, which tells two builds apart even when
// nobody wrote their version down.
#ifndef BUILD_IDENTITY_H
#define BUILD_IDENTITY_H

#include <stddef.h>
#include <stdint.h>
#include <string>

// Three lines, with no line end after the last: "build: version ..., commit ...", "build: this program is ... bytes, MD5 ..." and
// "build: running on Windows 10.0, build 26200".
std::string BuildIdentity_Lines();

// The last of those lines alone
std::string BuildIdentity_Windows();

// The size and MD5 of a file, read in pieces of a fixed size: what the second of those lines says about the program itself (added 2026-12-18 for the AvP port, so a test can try it
// on files of known sizes and sums). Done: *size is the file's size in bytes and hex its MD5 as 32 lowercase hex digits and an end. NotOpened: the file couldn't be opened. NotAllRead:
// it was opened and couldn't all be read; *size is how many bytes were read. hex is only written when it is Done.
enum class BuildFingerprint
{
	Done,
	NotOpened,
	NotAllRead
};

BuildFingerprint BuildIdentity_FileFingerprint(wchar_t const *path, unsigned long long *size, char hex[33]);

// Whether this build is a beta, or an alpha, which counts as one (both are test releases): see beta_build.h. In a beta or an alpha the
// console's debug and cheat commands are there, and using them doesn't count as cheating.
bool BuildIdentity_IsABeta();

// (Removed 2026-11-10 by Melanikus for the AvP port, #175 PR 3a: the commit as a number, which only the v2 draft's same-commit rule used.)

#endif
