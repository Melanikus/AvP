// Which build of the game is running, for the top of the log. Written 2026-11-07 by Melanikus for the AvP port. build_identity.h says why.
#include "build_identity.h"
#include "beta_build.h"
#include "md5.h"

#include "os_header.h"
#include <stdio.h>
#include <string.h>
#include "platform_time.h"

#ifndef _WIN32
#include <sys/utsname.h>
#endif

// tools/build-and-package.ps1 writes this file before it builds the game, for every pull request's build, test build and release. It isn't
// in the repository. A build made any other way, such as in Visual Studio on someone's own machine, doesn't have it, and says so.
#if __has_include("build_version.h")
#include "build_version.h"
#endif

#ifndef AVP_RELEASE_VERSION
#define AVP_RELEASE_VERSION "not known (not built by tools/build-and-package.ps1)"
#endif

#ifndef AVP_RELEASE_COMMIT
#define AVP_RELEASE_COMMIT "not known"
#endif

// A file's size and MD5, read in pieces of a fixed size (build_identity.h says what it gives back). MD5 is only a fingerprint here, to tell builds apart, not a security check.
BuildFingerprint BuildIdentity_FileFingerprint(wchar_t const *path, unsigned long long *size, char hex[33])
{
	*size = 0;

	HANDLE const file = ::CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, NULL);

	if (file == INVALID_HANDLE_VALUE)
	{
		return BuildFingerprint::NotOpened;
	}

	struct MD5Context md5;
	MD5Init(&md5);

	static unsigned char piece[65536];
	DWORD read = 0;
	bool readAll = true;

	for (;;)
	{
		if (!::ReadFile(file, piece, sizeof(piece), &read, NULL))
		{
			readAll = false;
			break;
		}

		if (read == 0)
		{
			break;
		}

		MD5Update(&md5, piece, read);
		*size += read;
	}

	::CloseHandle(file);

	if (!readAll)
	{
		return BuildFingerprint::NotAllRead;
	}

	unsigned char digest[16];
	MD5Final(digest, &md5);

	for (int i = 0; i < 16; i++)
	{
		_snprintf(hex + i * 2, 3, "%02x", digest[i]);
	}

	hex[32] = '\0';
	return BuildFingerprint::Done;
}

// The program file's size and MD5. Only the numbers go in the log: the program's folder holds the player's Windows user name, so it's never written.
static std::string Fingerprint()
{
	wchar_t path[MAX_PATH];
	DWORD const length = ::GetModuleFileNameW(NULL, path, MAX_PATH);

	if (length == 0 || length >= MAX_PATH)
	{
		return "build: this program's file couldn't be found, so it has no fingerprint";
	}

	int64_t started, finished, ticksPerSecond;
	ticksPerSecond = Platform_TicksPerSecond();
	started = Platform_Ticks();

	unsigned long long size = 0;
	char hex[33];
	BuildFingerprint const result = BuildIdentity_FileFingerprint(path, &size, hex);

	finished = Platform_Ticks();

	if (result == BuildFingerprint::NotOpened)
	{
		return "build: this program's file couldn't be read, so it has no fingerprint";
	}

	double const milliseconds = (double)(finished - started) * 1000.0 / (double)ticksPerSecond;
	char line[200];

	if (result == BuildFingerprint::NotAllRead)
	{
		_snprintf(line, sizeof(line) - 1, "build: this program's file couldn't all be read, after %llu bytes", size);
	}
	else
	{
		_snprintf(line, sizeof(line) - 1, "build: this program is %llu bytes, MD5 %s (worked out in %.1f ms)", size, hex, milliseconds);
	}

	line[sizeof(line) - 1] = '\0';
	return line;
}

// Which Windows this is, from Windows itself. GetVersionEx can't be used: it gives the version the program was marked for, not the one it's
// running on. It's written as "10.0, build 26200", never as four numbers with dots between, which the log would take for a network
// address and leave out (log_files.h).
std::string BuildIdentity_Windows()
{
#ifdef _WIN32
	typedef LONG(WINAPI *GetVersionFunction)(OSVERSIONINFOW *);

	HMODULE const ntdll = ::GetModuleHandleW(L"ntdll.dll");
	GetVersionFunction const getVersion = ntdll ? (GetVersionFunction)::GetProcAddress(ntdll, "RtlGetVersion") : NULL;

	OSVERSIONINFOW version;
	memset(&version, 0, sizeof(version));
	version.dwOSVersionInfoSize = sizeof(version);

	char line[100];

	if (!getVersion || getVersion(&version) != 0)
	{
		_snprintf(line, sizeof(line) - 1, "build: running on a Windows whose version couldn't be found");
	}
	else
	{
		_snprintf(line, sizeof(line) - 1, "build: running on Windows %lu.%lu, build %lu", version.dwMajorVersion, version.dwMinorVersion, version.dwBuildNumber);
	}

	line[sizeof(line) - 1] = '\0';
	return line;
#else
	// Not Windows: the system's own name and the first two numbers of its version (every number after them is left out, as the log would take
	// four with dots between for a network address)
	struct utsname system;
	char line[100];
	int major = 0, minor = 0;

	if (uname(&system) != 0)
	{
		return "build: running on a system whose name couldn't be found";
	}

	sscanf(system.release, "%d.%d", &major, &minor);
	snprintf(line, sizeof(line), "build: running on %.20s %d.%d", system.sysname, major, minor);
	return line;
#endif
}

std::string BuildIdentity_Lines()
{
	return std::string("build: version ") + AVP_RELEASE_VERSION + ", commit " + AVP_RELEASE_COMMIT + "\n" + Fingerprint() + "\n" + BuildIdentity_Windows();
}

// An alpha counts as a beta here: both are test releases, built for testers before their version (the owner, 2026-12-01: releases start
// again from alpha.0). Modified 2026-12-01 by Melanikus (Dietrich) for the AvP port.
bool BuildIdentity_IsABeta()
{
	return BetaBuild_VersionIsABeta(AVP_RELEASE_VERSION) || BetaBuild_VersionIsAnAlpha(AVP_RELEASE_VERSION);
}

