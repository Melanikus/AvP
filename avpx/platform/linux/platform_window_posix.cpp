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
// How far the wheel turned this frame: never, there is no window
int16_t MouseWheelStatus = 0;
// How far the mouse moved across: never
long xPosRelative = 0;
// How far the mouse moved down: never
long yPosRelative = 0;
// Whether the mouse moved: never
bool mouseMoved = false;
// A count of mouse readings: 0
int inpcalls = 0;

// There is no window to make; says it worked so the game goes on
bool InitialiseWindowsSystem(HINSTANCE, int, int)
{
	return true;
}

// There is no window to size
void ChangeWindowsSize(uint32_t, uint32_t)
{
}

// There is no raw input to ask for
void InitialiseRawInput()
{
}

// There is no window to close; says it worked
BOOL ExitWindowsSystem(void)
{
	return TRUE;
}

// There are no messages to take
void CheckForWindowsMessages(void)
{
}

// ---- The names the OpenGL window answers (platform_gl.h, platform_gl_readback.h): this program has no window, so there is no context and no frame to read.
// (Modified 2026-12-15 for the AvP port.) The program with a window answers them in avpx/platform/linux/platform_window_x11.cpp and avpx/renderer/opengl/platform_gl_readback.cpp.

#include "platform_gl.h"
#include "platform_gl_readback.h"

// There is no OpenGL window: false
bool PlatformGL_IsReady(void)
{
	return false;
}

// There is no window to measure: false
bool PlatformGL_Size(int *, int *)
{
	return false;
}

// There is no frame to read back: false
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

// Does nothing: OpenGL was not asked for
void PlatformGL_Ask(void)
{
}

// Does nothing: there is no context to let go
void PlatformGL_FreeContext(void)
{
}
