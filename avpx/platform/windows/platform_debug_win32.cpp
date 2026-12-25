// platform_debug_win32.cpp: the Windows body of platform_debug.h. Written 2026-12-15 for the AvP port. It makes the very call the game's
// call sites made before this file existed (OutputDebugString, which this game, built for multi-byte text, reads as OutputDebugStringA).

#include "platform_debug.h"
#include "os_header.h"

// Sends a line of text to a debugger, if one is attached
void Platform_DebugText(const char *text)
{
	OutputDebugStringA(text);
}
