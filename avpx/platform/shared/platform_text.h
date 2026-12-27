// platform_text.h: the text functions of Microsoft's C library that the game calls by their Microsoft names, with Microsoft's answers on every
// system. Written 2026-12-15 for the AvP port (the platform interface, step 1: names).
//
// WHY: the game writes and compares text with _snprintf, _vsnprintf, _stricmp, _strnicmp and stricmp in about 50 files. Windows' C library has
// them. Other systems' C libraries don't, and their nearest functions answer differently:
// - When the text doesn't fit, C's snprintf ends what it wrote with a 0 and answers how long the whole text would have been. Microsoft's
//   _snprintf writes as much as fits with no 0 after it, and answers -1. The game counts on that: some callers check the answer for "< 0" to
//   see that the text was cut, and some use the answer as the length written. With C's answer a cut text would pass the check, and a length
//   would point past the end of the space.
// - strcasecmp follows the machine's language settings, and Microsoft's _stricmp, in the C library's own settings, only treats A to Z as
//   the same as a to z.
// So on any system that isn't Windows, these are real functions with Microsoft's behaviour (avpx/platform/linux/platform_text_posix.cpp), never the C
// library's under another name. On Windows the C library's own are used, as always, and nothing changes.

#ifndef PLATFORM_TEXT_H
#define PLATFORM_TEXT_H

#include <stdarg.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#ifndef _WIN32

// C's way of naming them, so a .c file can call them too, as it can on Windows
#ifdef __cplusplus
extern "C" {
#endif

// Writes the text made from format into buffer, which has room for size bytes, as Microsoft's _snprintf does:
// - the text is shorter than size: it's written with a 0 after it, and the answer is its length;
// - the text is exactly size long: it's written with NO 0 after it, and the answer is size;
// - the text is longer: its first size bytes are written with NO 0 after them, and the answer is -1.
// A format the C library can't use answers -1 too.
int _snprintf(char *buffer, size_t size, const char *format, ...) __attribute__((format(printf, 3, 4)));
// Microsoft's _snprintf for a list of arguments already made, with the same answers
int _vsnprintf(char *buffer, size_t size, const char *format, va_list arguments) __attribute__((format(printf, 3, 0)));

// Microsoft's "safe" one, which always ends what it wrote with a 0. The game only ever calls it with count _TRUNCATE: as much of the text as
// fits in size - 1 bytes, then a 0; the answer is the text's length, or -1 when it was cut. With any other count, at most count bytes of
// the text are written, then a 0, and the answer is -1 when that cut it; and when even that doesn't fit, or there's no room at all, Microsoft's
// C library ends the program, so this does too (abort), with nothing written but a 0 at the start where there's room for one.
#define _TRUNCATE ((size_t)-1)
// Microsoft's safe _snprintf_s: always ends what it wrote with a 0; the game calls it with count _TRUNCATE
int _snprintf_s(char *buffer, size_t size, size_t count, const char *format, ...) __attribute__((format(printf, 4, 5)));

// Compares two texts as Microsoft's _stricmp does: A to Z count as a to z, and every other byte is itself. The answer is below 0, 0, or above
// 0, as the first one comes before, is the same as, or comes after the second. stricmp is the same function by its older name.
int _stricmp(const char *first, const char *second);
// The older name of _stricmp
int stricmp(const char *first, const char *second);

// The same, for at most count bytes of each
int _strnicmp(const char *first, const char *second, size_t count);

#ifdef __cplusplus
}
#endif

#endif

#endif
