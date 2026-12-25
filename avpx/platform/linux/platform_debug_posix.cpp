// platform_debug_posix.cpp: the POSIX body of platform_debug.h. Written 2026-12-15 for the AvP port. It is built by the Linux build only;
// the Windows build never sees this folder.

#include "platform_debug.h"

#include <stdio.h>

// Writes a line of text for a debugger on stderr; nothing for no text
void Platform_DebugText(const char *text)
{
	if (text != NULL)
	{
		fputs(text, stderr);
	}
}
