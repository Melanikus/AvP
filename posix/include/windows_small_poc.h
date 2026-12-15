// The small Windows calls the game still makes outside the platform files, for the Linux proof of concept (written 2026-12-15 by Melanikus for the AvP
// port). windows.h includes this at its end. Each is a stand-in: when its use moves behind a platform_*.h function, its line goes from here.
//
// What was here before is gone because each has its own home now: the byte swaps (platform_bytes.h), GetLocalTime and CompareFileTime (windows.h and
// os_compat_posix.cpp), the message box flags (os_header.h). What is left is what nobody has moved yet.
//
// OutputDebugString and the message box write to the error output (no debugger, no window, in a headless run). CoCreateGuid makes a random 16-byte id.

#ifndef POSIX_WINDOWS_SMALL_POC_H
#define POSIX_WINDOWS_SMALL_POC_H

#include <stdio.h>

static inline void OutputDebugStringA(const char *words)
{
	if (words)
	{
		fputs(words, stderr);
	}
}

#ifndef OutputDebugString
#define OutputDebugString OutputDebugStringA
#endif

// IDOK is 1 on Windows
static inline int MessageBoxA(HWND, const char *words, const char *title, unsigned int)
{
	fprintf(stderr, "[message box] %s: %s\n", title ? title : "", words ? words : "");
	return 1;
}

#ifndef MessageBox
#define MessageBox MessageBoxA
#endif

// Overwrites a secret in memory in a way the compiler may not leave out
static inline void SecureZeroMemory(void *where, size_t size)
{
	volatile unsigned char *p = static_cast<volatile unsigned char *>(where);

	while (size--)
	{
		*p++ = 0;
	}
}

// ---- A random id (the session's)
static inline HRESULT CoCreateGuid(GUID *out)
{
	FILE *random = fopen("/dev/urandom", "rb");

	if (!random)
	{
		return -1;
	}

	size_t const got = fread(out, 1, sizeof(*out), random);
	fclose(random);
	return got == sizeof(*out) ? 0 : -1;
}

#endif
