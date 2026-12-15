// platform_window_posix.cpp: the window of a game that has none. Written 2026-12-15 for the AvP port (proof of concept: the headless game on Linux).
//
// On Windows win_proj.cpp makes the window, its message procedure and the raw input, and win_func.cpp pumps its messages. The headless game on Linux
// draws nothing and needs none of that, so this file gives the names the rest of the game asks of the window layer, and each does nothing (a window
// that is never made is, as far as the game is told, one that worked). The Linux window comes later, with the Linux renderer.

#include <windows.h>

#include <stdint.h>

HWND hWndMain = NULL;           // no window
bool bActive = true;            // the game is always the one in front
bool bRunning = true;           // cleared by whoever ends the run
int16_t MouseWheelStatus = 0;
long xPosRelative = 0;
long yPosRelative = 0;
bool mouseMoved = false;
int inpcalls = 0;

bool InitialiseWindowsSystem(HINSTANCE, int, int)
{
	return true;
}

void ChangeWindowsSize(uint32_t, uint32_t)
{
}

void InitialiseRawInput()
{
}

BOOL ExitWindowsSystem(void)
{
	return TRUE;
}

void CheckForWindowsMessages(void)
{
}
