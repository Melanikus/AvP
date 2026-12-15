// platform_gl_win32.h: what Windows adds to platform_gl.h (the names the renderer asks of the window, the same on every system). Written 2026-12-15 for
// the AvP port (OpenGL sub-MVP 1).
//
// Two things are Windows' alone. The game picks its renderer when it runs, by a launch word (-rendergl, which needs -dev), so Windows has the
// question "was it asked for". And the window is the game's own, made before any context, so a context made on it is let go by a call of its own when
// the game lets its renderer go; on Linux the context goes with the window (posix/platform_window_x11.cpp).

#ifndef PLATFORM_GL_WIN32_H
#define PLATFORM_GL_WIN32_H

// Whether -rendergl was given, and the launch word saying so (winmain.cpp)
inline bool &PlatformGL_AskedFlag()
{
	static bool asked = false;
	return asked;
}

inline bool PlatformGL_Asked()
{
	return PlatformGL_AskedFlag();
}

inline void PlatformGL_Ask()
{
	PlatformGL_AskedFlag() = true;
}

// Lets the context go, and what was taken from the window for it. Safe to ask twice, or with none made.
void PlatformGL_FreeContext();

#endif
