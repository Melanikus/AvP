// gl_context_win32.cpp: render_gl.h's Windows body, an OpenGL context on the game's own window with WGL. Written 2026-12-15 for the AvP port
// (proof of concept: it clears one colour and swaps every frame, and draws nothing).
//
// WHAT IS USED. opengl32.dll from the Windows SDK and the Khronos headers in dependencies/khronos-opengl (glcorearb.h, wglext.h), and nothing else.
// The functions of OpenGL 1.0 and 1.1 (glClear, glViewport, glGetString) come from opengl32.lib; the one function that makes a newer context,
// wglCreateContextAttribsARB, is asked of the driver by name, as Windows allows no other way to a core profile context.
//
// HOW THE CONTEXT IS MADE. Windows lets a window's pixel format be set once, and the function that makes a core profile context is only
// found through a context. So the window's format is set, an ordinary context is made on it to ask for that function, and the core profile 3.3
// context is made on the same window; the ordinary one is then let go. If the driver has no core profile 3.3 (or won't make one), the ordinary
// context stays and the log says so.

#define GL_GLEXT_PROTOTYPES 1
#include "render_gl.h"
#include "os_header.h"
#include "logstring.h"

#include <GL/glcorearb.h>
#include <GL/wglext.h>

#include <stdio.h>
#include <string>

namespace
{
	HWND window = NULL;
	HDC windowDC = NULL;
	HGLRC context = NULL;
	bool saidAnError = false;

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

bool RenderGL_MakeContext(void *windowHandle)
{
	LetGo();
	saidAnError = false;

	HWND const wanted = (HWND)windowHandle;

	if (!wanted || !IsWindow(wanted))
	{
		LogErrorString("OpenGL: there is no window to make a context on");
		return false;
	}

	HDC const dc = GetDC(wanted);

	if (!dc)
	{
		LogErrorString("OpenGL: the window has no device context to draw on");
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
		LogErrorString("OpenGL: the window won't take a double-buffered 32-bit format");
		ReleaseDC(wanted, dc);
		return false;
	}

	// the ordinary context, to find the function that makes the core profile one
	HGLRC const ordinary = wglCreateContext(dc);

	if (!ordinary || !wglMakeCurrent(dc, ordinary))
	{
		LogErrorString("OpenGL: the driver won't make a context");

		if (ordinary)
		{
			wglDeleteContext(ordinary);
		}

		ReleaseDC(wanted, dc);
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

	if (core && wglMakeCurrent(dc, core))
	{
		wglDeleteContext(ordinary);
		context = core;
		LogString("OpenGL: a core profile 3.3 context on the game's window");
	}
	else
	{
		if (core)
		{
			wglDeleteContext(core);
		}

		context = ordinary;
		wglMakeCurrent(dc, ordinary);
		LogString("OpenGL: no core profile 3.3 context from this driver, so the driver's own context on the game's window");
	}

	window = wanted;
	windowDC = dc;
	LogString("OpenGL: version " + DriverWords(GL_VERSION) + ", made by " + DriverWords(GL_VENDOR) + ", on " + DriverWords(GL_RENDERER));
	return true;
}

bool RenderGL_WindowSize(int *width, int *height)
{
	RECT area;

	if (!context || !GetClientRect(window, &area))
	{
		return false;
	}

	*width = area.right - area.left;
	*height = area.bottom - area.top;
	return true;
}

void RenderGL_ShowFrame()
{
	if (!context)
	{
		return;
	}

	// the context is the one in use on this thread, which the game's drawing never changes; if anything else took it, it is taken back
	if (wglGetCurrentContext() != context)
	{
		wglMakeCurrent(windowDC, context);
	}

	int width = 0;
	int height = 0;

	if (RenderGL_WindowSize(&width, &height) && width > 0 && height > 0)
	{
		glViewport(0, 0, width, height);
	}

	glClearColor(0.05f, 0.25f, 0.35f, 1.0f);
	glClear(GL_COLOR_BUFFER_BIT);

	if (!SwapBuffers(windowDC) && !saidAnError)
	{
		saidAnError = true;
		LogErrorString("OpenGL: the window's buffers couldn't be swapped");
	}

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

void RenderGL_FreeContext()
{
	if (context)
	{
		LetGo();
		LogString("OpenGL: the context and the window's device context are let go");
	}
}
