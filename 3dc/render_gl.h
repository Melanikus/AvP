// render_gl.h: the game's OpenGL context, on whatever system it runs on. Written 2026-12-15 for the AvP port (proof of concept: a context that clears
// one colour and swaps every frame, nothing drawn yet).
//
// -rendergl (needs -dev) asks for it. The game then makes an OpenGL context on its own window in place of the Direct3D 9 device: the Direct3D
// stand-in of a run with no screen (render_tripwire.h) takes the device's place, so the game runs as a run with no screen does, and the window shows
// what OpenGL gives it. Without the switch none of this is touched, and nothing here is called but the question RenderGL_Asked.
//
// One name for what each system's window code gives; no system's own names (WGL, GLX) are in them. Windows' is win32/gl_context_win32.cpp.
//
// THE WINDOW is the game's own, as the system's window code made it: its handle is given as it is (a Windows window handle, HWND, on Windows).

#ifndef RENDER_GL_H
#define RENDER_GL_H

// Whether -rendergl was given, and the launch word saying so (winmain.cpp)
inline bool &RenderGL_AskedFlag()
{
	static bool asked = false;
	return asked;
}

inline bool RenderGL_Asked()
{
	return RenderGL_AskedFlag();
}

inline void RenderGL_Ask()
{
	RenderGL_AskedFlag() = true;
}

// Makes the context on the window and makes it the one in use (a core profile 3.3 context if the driver gives one, else the driver's own, and
// the log says which). False, with the log saying why, if it can't be made; nothing is left half made. A context already made is let go first.
bool RenderGL_MakeContext(void *window);

// One frame: clears the whole window to one colour and shows it. Nothing before a context is made, nor after it is let go.
void RenderGL_ShowFrame();

// The window's drawing area, in pixels. False before a context is made.
bool RenderGL_WindowSize(int *width, int *height);

// Lets the context go, and what was taken from the window for it. Safe to ask twice, or with none made.
void RenderGL_FreeContext();

#endif
