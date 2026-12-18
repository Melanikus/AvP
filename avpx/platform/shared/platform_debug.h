// platform_debug.h: a line of text for whoever is debugging the game. Written 2026-12-15 for the AvP port (the platform interface).
//
// WHY: a few places in the game (from 1999) send a line to the debugger with Windows' OutputDebugString. Only a debugger attached to the
// game sees it; a player never does. Those places now call Platform_DebugText, so another system needs only another body:
// - Windows (avpx/platform/windows/platform_debug_win32.cpp): OutputDebugStringA, the very call the game made before, so nothing changes;
// - POSIX (avpx/platform/linux/platform_debug_posix.cpp): the line goes to the standard error stream, which is where a program run from a terminal
//   shows such lines, since these systems have no debugger channel of their own.

#ifndef PLATFORM_DEBUG_H
#define PLATFORM_DEBUG_H

// Sends the text as it is (put a \n at its end for a line of its own)
void Platform_DebugText(const char *text);

#endif
