// corecrt_io.h (POSIX stand-in): the C library's file listing, _findfirst64 and its friends, which the game's custom map list uses (custom_maps.cpp).
// They are answered with the stand-in's own folder lister (FindFirstFileA and the name finder), so a folder is read in the same order and spelling
// rules as on Windows. A proof-of-concept stand-in: see avpx/platform/linux/POC-SHIMS.md.
#ifndef AVPX_POSIX_CORECRT_IO_H
#define AVPX_POSIX_CORECRT_IO_H

#include <windows.h>
#include <stdint.h>
#include <time.h>

#define _A_NORMAL 0x00
#define _A_RDONLY 0x01
#define _A_HIDDEN 0x02
#define _A_SYSTEM 0x04
#define _A_SUBDIR 0x10
#define _A_ARCH 0x20

// What the C library's folder search finds: attributes, times, size and name
struct __finddata64_t
{
	unsigned attrib;
	int64_t time_create;
	int64_t time_access;
	int64_t time_write;
	int64_t size;
	char name[260];
};

// -1 if nothing is found, and then errno is not set (as Windows' own leaves it set; the game only tests for -1)
extern intptr_t _findfirst64(const char *mask, struct __finddata64_t *found);
// The next match of a search; -1 at the end
extern int _findnext64(intptr_t search, struct __finddata64_t *found);
// Lets a search go
extern int _findclose(intptr_t search);

#endif
