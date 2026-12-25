// platform_gl_win32.cpp: platform_gl.h's Windows body, an OpenGL context on the game's own window with WGL. Written 2026-12-15 for the AvP port
// (OpenGL sub-MVP 1: a context that clears one colour and swaps every frame; the renderer's own drawing comes after it).
//
// WHAT IS USED. opengl32.dll from the Windows SDK, and the Khronos header in dependencies/khronos-opengl (glcorearb.h, for the types and the names of the
// functions of OpenGL 1.0 and 1.1 that this file calls). Nothing else.
//
// WHICH CONTEXT. A CORE PROFILE 3.3 one ("Let's not do 1995 opengl": no fixed pipeline, shaders and buffers only). Windows makes a window's pixel format once, and the function that
// makes a core profile context is only found through a context. So the window's format is set, an ordinary context is made on it to ask the driver for that function
// (wglCreateContextAttribsARB, wglext.h in the same folder), the core 3.3 context is made on the same window, and the ordinary one is let go. A driver that won't give a
// core 3.3 context is refused: nothing is left made, and the log says so; there is no older context to fall back on.

#ifdef USE_D3D9

// THE DIRECT3D 9 PROGRAM (AvPx.exe) HAS NO OPENGL IN IT (added 2026-12-18 for the AvP port). A player's AvPx.exe may load only the system libraries that
// tools/check-package-imports.ps1 lists, and opengl32.dll is not one of them: it is the OpenGL program's (AvPxGL.exe, AvPGL.vcxproj), which is built without USE_D3D9
// and gets the real body below. Here the names platform_gl.h gives are answered with "there is no OpenGL window", and no OpenGL or WGL function is called, so nothing of
// opengl32.dll is imported (AvPx.exe imported it from the day this file was first built into it, 2026-12-15, until this change). The launch word -rendergl is told so in
// winmain.cpp and does nothing.
#include "platform_gl.h"

// No context is made in the Direct3D 9 program: false
bool PlatformGL_MakeContext(void)
{
	return false;
}

// No words about a context: empty
const char *PlatformGL_Describe(void)
{
	return "";
}

// Why there is no context: this program carries no OpenGL
const char *PlatformGL_WhyNot(void)
{
	return "this is the Direct3D 9 program, which carries no OpenGL; OpenGL is AvPxGL.exe";
}

// Whether OpenGL was asked for: never, here
bool PlatformGL_Asked(void)
{
	return false;
}

// Does nothing: the launch word -rendergl has no effect in this program
void PlatformGL_Ask(void)
{
}

// There is never a context: false
bool PlatformGL_IsReady(void)
{
	return false;
}

// There is no OpenGL window to measure: false
bool PlatformGL_Size(int *, int *)
{
	return false;
}

// There is no OpenGL desktop to measure: false
bool PlatformGL_DesktopSize(int *, int *)
{
	return false;
}

// There is nothing to swap: false
bool PlatformGL_SwapBuffers(void)
{
	return false;
}

// No function is found: 0
void *PlatformGL_ProcAddress(const char *)
{
	return 0;
}

// Does nothing: there is no window to clear
void PlatformGL_ClearAndSwap(void)
{
}

// Does nothing: no renderer swaps here
void PlatformGL_RendererSwaps(bool)
{
}

// False: no renderer swaps here
bool PlatformGL_TheRendererSwaps(void)
{
	return false;
}

// Does nothing: no context was made
void PlatformGL_FreeContext()
{
}

#else

#define GL_GLEXT_PROTOTYPES 1
#include "platform_gl.h"
#include "os_header.h"
#include "logstring.h"
#include "ConfigFile.h"   // Config_GetBool: the one setting both renderers wait for the screen by ([VideoMode] UseVSync)

#include <GL/glcorearb.h>
#include <GL/wglext.h>

#include <stdio.h>
#include <string>

extern HWND hWndMain;   // the game's own window (win_proj.cpp)

// What the OpenGL window keeps for itself: the window and its drawing places, the context, what was said and what was asked
namespace
{
	// The game's window
	HWND window = NULL;
	// The window's drawing place (a device context)
	HDC windowDC = NULL;
	// The OpenGL context made on it; NULL until it is made
	HGLRC context = NULL;
	// Whether the log has said OpenGL objected to something
	bool saidAnError = false;
	// Whether the renderer swaps the buffers itself (then PlatformGL_ClearAndSwap does nothing)
	bool rendererSwaps = false;

	// -rendergl: the launch word was given (winmain.cpp)
	bool asked = false;

	// Words for a person: why the last try at a context did not work (empty when it did), and one line about the context made
	std::string whyNot;
	// One line about the context made
	std::string described;

	// What the driver says of itself, kept to a line of plain characters before it goes in the log: the driver is not ours.
	std::string DriverWords(GLenum which)
	{
		const char *const words = (const char *)glGetString(which);
		std::string said;

		for (size_t at = 0; words && words[at] && at < 120; at++)
		{
			said += (words[at] >= 32 && words[at] < 127) ? words[at] : '?';
		}

		return said.empty() ? "not said" : said;
	}

	// A refusal: said in the log, and kept for PlatformGL_WhyNot
	void Refused(const std::string &words)
	{
		whyNot = words;
		LogErrorString(words);
	}

	// Lets go of everything taken so far, last taken first
	void LetGo()
	{
		if (context)
		{
			if (wglGetCurrentContext() == context)
			{
				wglMakeCurrent(NULL, NULL);
			}

			wglDeleteContext(context);
			context = NULL;
		}

		if (windowDC)
		{
			ReleaseDC(window, windowDC);
			windowDC = NULL;
		}

		window = NULL;
	}
}

// Makes the OpenGL 3.3 core profile context on the game's window: sets the window's pixel format, makes an ordinary context to ask the driver for the function that makes a core one, makes the core context, lets the ordinary one go, and says in the log what the driver is. False, with nothing left made and the reason kept, when any step fails.
bool PlatformGL_MakeContext(void)
{
	// one already made on the window the game has is the answer; one made on a window that is gone is let go and made again
	if (context && window == hWndMain && IsWindow(window))
	{
		return true;
	}

	LetGo();
	saidAnError = false;
	whyNot.clear();
	described.clear();

	if (!hWndMain || !IsWindow(hWndMain))
	{
		Refused("OpenGL: there is no window to make a context on");
		return false;
	}

	HDC const dc = GetDC(hWndMain);

	if (!dc)
	{
		Refused("OpenGL: the window has no device context to draw on");
		return false;
	}

	PIXELFORMATDESCRIPTOR format;
	ZeroMemory(&format, sizeof(format));
	format.nSize = sizeof(format);
	format.nVersion = 1;
	format.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
	format.iPixelType = PFD_TYPE_RGBA;
	format.cColorBits = 32;
	format.cDepthBits = 24;
	format.cStencilBits = 8;
	format.iLayerType = PFD_MAIN_PLANE;

	int const chosen = ChoosePixelFormat(dc, &format);

	if (chosen == 0 || !SetPixelFormat(dc, chosen, &format))
	{
		Refused("OpenGL: the window won't take a double-buffered 32-bit format");
		ReleaseDC(hWndMain, dc);
		return false;
	}

	// the driver's ordinary context, only to find the function that makes the core profile one
	HGLRC const ordinary = wglCreateContext(dc);

	if (!ordinary || !wglMakeCurrent(dc, ordinary))
	{
		Refused("OpenGL: the driver won't make a context");

		if (ordinary)
		{
			wglDeleteContext(ordinary);
		}

		ReleaseDC(hWndMain, dc);
		return false;
	}

	PFNWGLCREATECONTEXTATTRIBSARBPROC const makeCore = (PFNWGLCREATECONTEXTATTRIBSARBPROC)wglGetProcAddress("wglCreateContextAttribsARB");
	HGLRC core = NULL;

	if (makeCore)
	{
		int const wishes[] =
		{
			WGL_CONTEXT_MAJOR_VERSION_ARB, 3,
			WGL_CONTEXT_MINOR_VERSION_ARB, 3,
			WGL_CONTEXT_PROFILE_MASK_ARB, WGL_CONTEXT_CORE_PROFILE_BIT_ARB,
			0
		};

		core = makeCore(dc, NULL, wishes);
	}

	// the ordinary one has done what it was made for
	wglMakeCurrent(NULL, NULL);
	wglDeleteContext(ordinary);

	if (!core || !wglMakeCurrent(dc, core))
	{
		Refused(makeCore ? "OpenGL: this driver won't give a core profile 3.3 context, and the game draws with nothing older"
			: "OpenGL: this driver has no way to make a core profile context (no wglCreateContextAttribsARB), and the game draws with nothing older");

		if (core)
		{
			wglDeleteContext(core);
		}

		ReleaseDC(hWndMain, dc);
		return false;
	}

	window = hWndMain;
	windowDC = dc;
	context = core;
	described = "OpenGL " + DriverWords(GL_VERSION) + " core: " + DriverWords(GL_RENDERER);

	// WHETHER A FRAME WAITS FOR THE SCREEN: by the setting Direct3D 9's present interval reads (d3_func.cpp, [VideoMode] UseVSync: on unless a settings file or the run tool's vsync=off, or a run on no screen,
	// says off), so one switch decides it for both renderers. Until this the window never said, and the driver's own default held every frame to the screen's 60 or 30 a second, whatever was asked.
	// A driver with no wglSwapIntervalEXT keeps its default, and the log says so when the wait was to be off.
	{
		bool const waits = Config_GetBool("[VideoMode]", "UseVSync", true);
		PFNWGLSWAPINTERVALEXTPROC const swapInterval = reinterpret_cast<PFNWGLSWAPINTERVALEXTPROC>(wglGetProcAddress("wglSwapIntervalEXT"));

		if (swapInterval != NULL && swapInterval(waits ? 1 : 0))
		{
			LogString(waits ? "OpenGL: a frame waits for the screen ([VideoMode] UseVSync is on)" : "OpenGL: a frame does not wait for the screen ([VideoMode] UseVSync is off)");
		}
		else if (!waits)
		{
			LogString("OpenGL: [VideoMode] UseVSync is off, but this driver has no wglSwapIntervalEXT, so a frame waits for the screen as the driver's own default has it");
		}
	}

	// What the window was granted, not what was asked for (the pixel format asks for 24 bits of depth and 8 of stencil): the shadows' stencil needs its 8, and a log that says it
	// proves it, as the Linux window's line does
	PIXELFORMATDESCRIPTOR granted = {};
	int const grantedFormat = GetPixelFormat(dc);
	std::string const bits = (grantedFormat > 0 && DescribePixelFormat(dc, grantedFormat, sizeof granted, &granted) > 0)
		? ", depth " + std::to_string((int)granted.cDepthBits) + ", stencil " + std::to_string((int)granted.cStencilBits)
		: std::string(", depth and stencil bits not known");

	LogString("OpenGL: a core profile 3.3 context on the game's window: version " + DriverWords(GL_VERSION) + ", made by " + DriverWords(GL_VENDOR) + ", on " + DriverWords(GL_RENDERER) + bits);
	return true;
}

// One line about the context made, for the console and the log; empty when there is none
const char *PlatformGL_Describe(void)
{
	return context ? described.c_str() : "";
}

// The reason the last try at a context did not work; empty when it did
const char *PlatformGL_WhyNot(void)
{
	return whyNot.c_str();
}

// -rendergl (needs -dev) asks for OpenGL in place of Direct3D 9; the window is the game's own, made before any context, so the context is let go by a call of its own
bool PlatformGL_Asked(void)
{
	return asked;
}

// Notes that OpenGL was asked for (the launch word -rendergl)
void PlatformGL_Ask(void)
{
	asked = true;
}

// True when a context is made
bool PlatformGL_IsReady(void)
{
	return context != NULL;
}

// The size of the window's drawing area in pixels; false with no context
bool PlatformGL_Size(int *width, int *height)
{
	RECT area;

	if (!context || !width || !height || !GetClientRect(window, &area))
	{
		return false;
	}

	*width = area.right - area.left;
	*height = area.bottom - area.top;
	return true;
}

// The size of the desktop: the main screen, which is the one the game opens its window on. Windows says it in pixels; what it says is input, so a screen of no size,
// or one that is too big to be one (the same limit as the X11 body: 1 to 16384 a side), is not given.
bool PlatformGL_DesktopSize(int *width, int *height)
{
	if (!context || !width || !height)
	{
		return false;
	}

	int const wide = GetSystemMetrics(SM_CXSCREEN);
	int const high = GetSystemMetrics(SM_CYSCREEN);

	if (wide < 1 || wide > 16384 || high < 1 || high > 16384)
	{
		return false;
	}

	*width = wide;
	*height = high;
	return true;
}

// Shows the frame: swaps the window's buffers, first taking the context back if something took it; the first failure is said once in the log
bool PlatformGL_SwapBuffers(void)
{
	if (!context)
	{
		return false;
	}

	// the context is the one in use on this thread, which the game's drawing never changes; if anything else took it, it is taken back
	if (wglGetCurrentContext() != context)
	{
		wglMakeCurrent(windowDC, context);
	}

	if (!SwapBuffers(windowDC))
	{
		if (!saidAnError)
		{
			saidAnError = true;
			LogErrorString("OpenGL: the window's buffers couldn't be swapped");
		}

		return false;
	}

	return true;
}

// The address of an OpenGL function by name. The name is held to letters, digits and _ of a sensible length before it goes to the driver; the answers a driver gives for a name it does not have (0 to 3 and -1) are not taken, and a function of OpenGL 1.1 is found in opengl32.dll itself.
void *PlatformGL_ProcAddress(const char *name)
{
	if (!context || !name || !name[0])
	{
		return NULL;
	}

	// a name of letters, digits and _ only, of a sensible length: it is handed to the driver as it is
	for (size_t at = 0; name[at]; at++)
	{
		char const c = name[at];

		if (at >= 128 || !((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_'))
		{
			return NULL;
		}
	}

	void *address = (void *)wglGetProcAddress(name);

	// Some drivers answer a small number for a name they have not got; a function of OpenGL 1.1 is not given by wglGetProcAddress at all, but is
	// exported by opengl32.dll itself
	if (address == NULL || address == (void *)1 || address == (void *)2 || address == (void *)3 || address == (void *)-1)
	{
		HMODULE const library = GetModuleHandleA("opengl32.dll");

		address = library ? (void *)GetProcAddress(library, name) : NULL;
	}

	return address;
}

// Clears the window to one colour and swaps, unless the renderer swaps for itself; the first thing OpenGL objects to is said once
void PlatformGL_ClearAndSwap(void)
{
	// the renderer swaps for itself once it draws: then this has nothing to do
	if (!context || rendererSwaps)
	{
		return;
	}

	if (wglGetCurrentContext() != context)
	{
		wglMakeCurrent(windowDC, context);
	}

	int width = 0;
	int height = 0;

	if (PlatformGL_Size(&width, &height) && width > 0 && height > 0)
	{
		glViewport(0, 0, width, height);
	}

	glClearColor(0.05f, 0.25f, 0.35f, 1.0f);
	glClear(GL_COLOR_BUFFER_BIT);
	PlatformGL_SwapBuffers();

	// the first thing OpenGL objected to is said once; asking on every frame would make a log line of every frame
	GLenum const error = glGetError();

	if (error != GL_NO_ERROR && !saidAnError)
	{
		saidAnError = true;

		char line[80];

		snprintf(line, sizeof(line), "OpenGL: the driver reported error 0x%04X", (unsigned int)error);
		LogErrorString(line);
	}
}

// Says whether the renderer swaps the buffers itself
void PlatformGL_RendererSwaps(bool yes)
{
	rendererSwaps = yes;
}

// Whether the renderer swaps the buffers itself
bool PlatformGL_TheRendererSwaps(void)
{
	return rendererSwaps;
}

// Lets the context, the window's drawing place and the window go, and forgets the line about the context
void PlatformGL_FreeContext()
{
	described.clear();

	if (context)
	{
		LetGo();
		LogString("OpenGL: the context and the window's device context are let go");
	}
}

#endif
