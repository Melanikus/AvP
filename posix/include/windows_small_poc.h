// The small Windows calls the game still makes outside the platform files, for the Linux proof of concept (written 2026-12-15 by Melanikus for the AvP
// port). windows.h includes this at its end. Each is a stand-in: when its use moves behind a platform_*.h function, its line goes from here.
//
// OutputDebugString and the message box write to the error output (no debugger, no window, in a headless run). The byte swaps are the compiler's own.
// GetLocalTime and CompareFileTime are what the game's user profile needs for the time of a save. CoCreateGuid makes a random 16-byte id.

#ifndef POSIX_WINDOWS_SMALL_POC_H
#define POSIX_WINDOWS_SMALL_POC_H

#include <stdio.h>
#include <string.h>
#include <time.h>
#include <sys/time.h>

// ---- Output and message box (a headless run has no window: the words go to the error output)
#define MB_OK 0x00000000L
#define MB_OKCANCEL 0x00000001L
#define MB_YESNO 0x00000004L
#define MB_ICONERROR 0x00000010L
#define MB_ICONWARNING 0x00000030L
#define MB_ICONINFORMATION 0x00000040L
#define MB_SYSTEMMODAL 0x00001000L
#define MB_TOPMOST 0x00040000L
#define IDOK 1
#define IDCANCEL 2
#define IDYES 6
#define IDNO 7

static inline void OutputDebugStringA(const char *words)
{
	if (words)
	{
		fputs(words, stderr);
	}
}

#define OutputDebugString OutputDebugStringA

static inline int MessageBoxA(HWND, const char *words, const char *title, unsigned int)
{
	fprintf(stderr, "[message box] %s: %s\n", title ? title : "", words ? words : "");
	return IDOK;
}

#define MessageBox MessageBoxA

// ---- Byte swaps (Microsoft's names; on a 32-bit build an unsigned long is 32 bits, as on Windows)
static inline unsigned short _byteswap_ushort(unsigned short value) { return __builtin_bswap16(value); }
static inline unsigned long _byteswap_ulong(unsigned long value) { return static_cast<unsigned long>(__builtin_bswap32(static_cast<unsigned int>(value))); }
static inline unsigned long long _byteswap_uint64(unsigned long long value) { return __builtin_bswap64(value); }

// ---- Time
static inline void GetLocalTime(LPSYSTEMTIME out)
{
	struct timeval now;
	gettimeofday(&now, NULL);
	time_t const seconds = now.tv_sec;
	struct tm local;
	localtime_r(&seconds, &local);
	out->wYear = static_cast<WORD>(local.tm_year + 1900);
	out->wMonth = static_cast<WORD>(local.tm_mon + 1);
	out->wDayOfWeek = static_cast<WORD>(local.tm_wday);
	out->wDay = static_cast<WORD>(local.tm_mday);
	out->wHour = static_cast<WORD>(local.tm_hour);
	out->wMinute = static_cast<WORD>(local.tm_min);
	out->wSecond = static_cast<WORD>(local.tm_sec);
	out->wMilliseconds = static_cast<WORD>(now.tv_usec / 1000);
}

// -1 when the first is earlier, 0 when they are the same time, 1 when it is later
static inline LONG CompareFileTime(const FILETIME *first, const FILETIME *second)
{
	unsigned long long const a = (static_cast<unsigned long long>(first->dwHighDateTime) << 32) | first->dwLowDateTime;
	unsigned long long const b = (static_cast<unsigned long long>(second->dwHighDateTime) << 32) | second->dwLowDateTime;
	return a < b ? -1 : (a > b ? 1 : 0);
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
