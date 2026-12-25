// platform_gl.h: the OpenGL window, as the game's renderer sees it: the same names on every system. Written 2026-12-15 for the AvP port (GL sub-MVP 1).
//
// WHY. The renderer that draws with OpenGL has to ask the window for four things: that there is a context to draw with, the buffers' swap, the size of what it
// draws into, and the address of a GL function it wants that the system's own library does not export. Those four are asked by the same names on Windows
// (where the context is WGL's, on the game's own window) and on Linux (GLX's, on a window X11 makes: avpx/platform/linux/platform_window_x11.cpp), so the renderer is written
// once. Nothing in this file, or in a name the renderer calls, says X11, GLX, WGL or Windows: it is plain types only.
//
// WHEN THE CONTEXT IS MADE. On Linux a GLX context is made with the window (a window has to be made with the visual its context will use), so
// PlatformGL_MakeContext finds it made and says so. On Windows it is made on the window the game already has. Either way, once PlatformGL_MakeContext
// answers true, GL calls from the game's thread draw into the window, until the window is closed.
//
// ONLY THE GAME'S MAIN THREAD calls any of these.

#ifndef PLATFORM_GL_H
#define PLATFORM_GL_H

// There is a window with an OpenGL context on it, current on this thread: GL calls work. False before the window is made and after it is closed.
bool PlatformGL_MakeContext(void);

// The same answer without making anything
bool PlatformGL_IsReady(void);

// The size of the window's picture now, in pixels. False (and nothing written) when there is no window.
bool PlatformGL_Size(int *width, int *height);

// The size of the desktop (the screen the window is on), in pixels, for the list of sizes the player can choose. False, with nothing written, when there is no window or the
// system gives a size no screen has (under 1 or over 16384 a side).
bool PlatformGL_DesktopSize(int *width, int *height);

// Shows what has been drawn and starts the next picture. False when there is no window.
bool PlatformGL_SwapBuffers(void);

// The address of a GL function by its name ("glGenBuffers"), or NULL for no name, a name that is not a letter, digit or _ word, or no context. A driver may
// give an address for a name it has not got (the system's GL library hands out stand-ins for what it does not know), so a renderer asks the driver for the
// extension (glGetString(GL_EXTENSIONS) or a version) before it calls a function that needs one. Needs a context made.
void *PlatformGL_ProcAddress(const char *name);

// The sub-MVP's frame: the whole window cleared to one colour and shown. Until the renderer draws and swaps the buffers itself, the game's message pump calls
// this once a frame, so a window that is alive shows it. The renderer says it has taken over with PlatformGL_RendererSwaps(true), which turns that off.
void PlatformGL_ClearAndSwap(void);
// Says the renderer swaps the buffers itself now, which turns off the clear-and-show frame above
void PlatformGL_RendererSwaps(bool yes);
// Whether the renderer swaps the buffers itself
bool PlatformGL_TheRendererSwaps(void);

// THE CONTEXT IS OPENGL 3.3 CORE OR LATER, on every system (no fixed pipeline: shaders and buffers only). A window that cannot give one is not made, and there is no
// fallback to an older OpenGL: a renderer written for 3.3 core must never run on something it does not understand.
// PlatformGL_Describe: one line of words about the context, for the log: the version and profile the system gave, the renderer's name and the vendor. Empty before the
// window is made and after it is closed. PlatformGL_WhyNot: in words, why the last try at a window or a context did not work (empty when it did): the renderer
// that is refused a context says this in its own message. Both are text for a person; neither is to be parsed.
const char *PlatformGL_Describe(void);
// The reason the last try at a window or context did not work, in words; empty when it did
const char *PlatformGL_WhyNot(void);

// WHAT WINDOWS NEEDS THAT LINUX DOES NOT. Windows picks OpenGL when the game runs (the launch word -rendergl), and its window is the game's own, made before any
// context, so a context made on it is let go by a call of its own when the renderer is. On Linux OpenGL is the only renderer and the context goes with the window,
// so there PlatformGL_Asked says yes, and PlatformGL_Ask and PlatformGL_FreeContext do nothing: the game's calls read the same on both systems.
bool PlatformGL_Asked(void);
// Notes that OpenGL was asked for (the launch word -rendergl on Windows); does nothing on Linux
void PlatformGL_Ask(void);
// Lets the context go when the renderer ends (Windows); does nothing on Linux
void PlatformGL_FreeContext(void);

// A CONTEXT OF ITS OWN, FOR A THREAD THAT IS NOT THE GAME'S (Linux only; added 2026-12-20 for the editor's AutoLink). These three are the exception to "only the
// game's main thread" above. A GL context can be current on one thread at a time, and the window's is the main thread's, so a worker that draws pictures while the
// main thread goes on drawing the view needs a context of its own. (On Windows the editor's AutoLink worker has a Direct3D 9 device of its own instead, so none of
// this is built there.)
// PlatformGL_OpenWorkerContext is called ON the worker. It opens a connection of its own to the X server and makes an OpenGL 3.3 core context there, on a 1 x 1
// surface that is never on any screen (a pbuffer: no window is made). The context shares nothing with the window's, and is made current on the calling thread.
// The worker draws into framebuffer objects of its own. It gives NULL when it cannot, with the reason in why (at most whyRoom bytes, with the end).
// PlatformGL_CloseWorkerContext, on the same thread, lets it all go (given NULL, it does nothing).
// PlatformGL_WorkerProcAddress gives a GL function's address for that context. It gives NULL for a name that is not a letter, digit or _ word.
#if !defined(_WIN32)
#include <stddef.h>

struct PlatformGLWorkerContext;

// Opens a context for a worker thread: its own connection to the X server and a 3.3 core context on a surface that is never on any screen. NULL, with the reason in why, when it cannot.
struct PlatformGLWorkerContext *PlatformGL_OpenWorkerContext(char *why, size_t whyRoom);
// Lets the worker's context go; does nothing for NULL
void PlatformGL_CloseWorkerContext(struct PlatformGLWorkerContext *context);
// The address of a GL function for the worker's context; NULL for a name that is not a letter, digit or _ word
void *PlatformGL_WorkerProcAddress(const char *name);
#endif

#endif
