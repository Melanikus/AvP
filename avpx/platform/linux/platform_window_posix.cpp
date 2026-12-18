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

// ---- The names the OpenGL window answers (platform_gl.h, platform_gl_readback.h): this program has no window, so there is no context and no frame to read.
// (Modified 2026-12-15 for the AvP port.) The program with a window answers them in avpx/platform/linux/platform_window_x11.cpp and avpx/renderer/opengl/platform_gl_readback.cpp.

#include "platform_gl.h"
#include "platform_gl_readback.h"

bool PlatformGL_IsReady(void)
{
	return false;
}

bool PlatformGL_Size(int *, int *)
{
	return false;
}

bool PlatformGL_ReadFrame(int, int, uint8_t *)
{
	return false;
}

// The launch word -rendergl (winmain.cpp calls PlatformGL_Ask for it): this program has no OpenGL, so it is never asked for, the word asks for nothing, and there is
// no context to let go (added 2026-12-15 for the AvP port)
bool PlatformGL_Asked(void)
{
	return false;
}

void PlatformGL_Ask(void)
{
}

void PlatformGL_FreeContext(void)
{
}
