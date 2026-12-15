// platform_window_x11.cpp: the game's window on Linux, made with X11 and GLX, and nothing else. Written 2026-12-15 for the AvP port (GL sub-MVP 1).
//
// WHAT IT DOES. Opens a window with an OpenGL context on it, tells the game's side (platform_window_x11_game.cpp) what happens to the window as plain
// events (platform_x11.h), clears the window to one colour and shows it (PlatformGL_ClearAndSwap), and gives the renderer the swap, the size and the address of a GL function (the names of 3dc/platform_gl.h, the same on every system).
// Closing it frees the context, the window, the colour map and the connection to the X server, each once.
//
// WHAT IT USES. libX11 and libGL, the system's own, and no other library (the owner's choice, 12-15: "No dependencies other than opengl, we write our own
// stuff to run in the most basic linux interface that can render possible"). The calls are Xlib's, GLX 1.2's (glXChooseVisual, glXCreateContext) and OpenGL
// 1.1's (glClear): the oldest and most widely there. A newer GLX that asks for a core profile comes with the renderer that needs it.
//
// WHAT IT DOES NOT KNOW. The game. It includes none of the game's headers, because X11 and Windows' names both take names like Bool, Status and None, and
// the game has the Windows ones. The game's side is the other two x11 files.
//
// WHAT IT DOES NOT TRUST. Every event is checked before it is passed on (platform_x11.h says to what): a key code a keyboard has, a button 1 to 9, a position
// X11 can say, a size from 1 to 16384. A flood of events can't fill the memory: the queue holds a few hundred, a motion that is not yet taken is replaced by
// the next one, and the rest of a flood is left in X11's own queue for the next frame (X11 is not read while the queue has no room for what one event can
// make, so no event is ever dropped: a close sent after a flood still comes).
//
// THE KEYS' PLACES. X11's key codes are the keys' places when the server uses the evdev rules (every Linux X server does: XWayland, Xorg, Xvfb), the Linux
// key number plus 8. The input file turns them into the game's keys by place (as DirectInput's scan codes did in 1999). A server with other rules gives other
// numbers, and keys that go to the wrong game key; nothing is read out of range because of it.

#include "platform_gl.h"
#include "platform_x11.h"

#include <X11/XKBlib.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <GL/gl.h>
#include <GL/glx.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace
{
	struct WindowState
	{
		Display *display = NULL;
		Window window = 0;
		Colormap colormap = 0;
		GLXContext context = NULL;
		Atom closeMessage = 0;
		Atom protocols = 0;
		int width = 0;
		int height = 0;
		bool open = false;
		bool shown = false;
		bool rendererSwaps = false;
		bool exitHandlerSet = false;
		int errors = 0;
		unsigned long swaps = 0;
		char why[200] = "";
	};

	WindowState state;

	// Events waiting for the game's side: a few hundred, as many as one frame of a fast keyboard and mouse makes
	int const kMostWaiting = 256;
	X11Event waiting[kMostWaiting];
	int firstWaiting = 0;
	int countWaiting = 0;

	// The most events taken from X11 in one call, so that a flood is spread over the frames and never held onto
	int const kMostTakenAtOnce = 512;

	// What one X11 event can make: a key down is the key and up to 15 letters. X11 is not read while there is less room than that, so that nothing is ever
	// left out of the queue for want of room (a close, in particular, is never lost behind a flood): what is not read waits in X11's own queue.
	int const kRoomOneEventNeeds = 24;

	void SayWhy(const char *words)
	{
		snprintf(state.why, sizeof(state.why), "%s", words);
	}

	// X11 errors that don't end the program (a request for a window that has just gone): said a few times, and the game goes on. A broken connection is not
	// this kind: Xlib ends the program itself then, and nothing here can stop it.
	int OnXError(Display *, XErrorEvent *error)
	{
		state.errors++;

		if (state.errors <= 5)
		{
			fprintf(stderr, "X11: an error (request %u, code %u) that the game goes on after\n", (unsigned)error->request_code, (unsigned)error->error_code);
		}

		return 0;
	}

	void Push(X11EventKind kind, unsigned int code, int x, int y, bool down)
	{
		// A motion that has not been taken yet is replaced by the next one: only where the pointer is now matters
		if (kind == kX11Motion && countWaiting > 0)
		{
			X11Event &last = waiting[(firstWaiting + countWaiting - 1) % kMostWaiting];

			if (last.kind == kX11Motion)
			{
				last.x = x;
				last.y = y;
				return;
			}
		}

		if (countWaiting >= kMostWaiting)
		{
			return;   // full: the newest is left out, the oldest are kept (a close or a focus is more likely among them than in a flood's tail)
		}

		X11Event &slot = waiting[(firstWaiting + countWaiting) % kMostWaiting];
		slot.kind = kind;
		slot.code = code;
		slot.x = x;
		slot.y = y;
		slot.down = down;
		countWaiting++;
	}

	bool InRange(int value, int least, int most)
	{
		return value >= least && value <= most;
	}

	// What X11 sent, as events for the game's side. Everything that comes in is checked here.
	void Translate(XEvent &event)
	{
		switch (event.type)
		{
			case KeyPress:
			case KeyRelease:
			{
				unsigned int const keyCode = event.xkey.keycode;

				if (keyCode < 8 || keyCode > 255)
				{
					break;
				}

				bool const down = event.type == KeyPress;
				Push(kX11Key, keyCode, 0, 0, down);

				if (down)
				{
					char typed[16];
					KeySym symbol = 0;
					int const count = XLookupString(&event.xkey, typed, (int)sizeof(typed), &symbol, NULL);

					for (int i = 0; i < count && i < (int)sizeof(typed); i++)
					{
						unsigned char const letter = (unsigned char)typed[i];

						if (letter >= 1 && letter <= 127)
						{
							Push(kX11Character, letter, (int)keyCode, 0, true);
						}
					}
				}

				break;
			}

			case ButtonPress:
			case ButtonRelease:
			{
				unsigned int const button = event.xbutton.button;

				if (button >= 1 && button <= 9)
				{
					Push(kX11Button, button, 0, 0, event.type == ButtonPress);
				}

				break;
			}

			case MotionNotify:
			{
				int const x = event.xmotion.x;
				int const y = event.xmotion.y;

				if (InRange(x, -32768, 32767) && InRange(y, -32768, 32767))
				{
					Push(kX11Motion, 0, x, y, false);
				}

				break;
			}

			case LeaveNotify:
				Push(kX11PointerLeft, 0, 0, 0, false);
				break;

			case FocusIn:
			case FocusOut:
				// A focus that only changes hands for a moment (a grab) is not the window losing the keyboard
				if (event.xfocus.mode != NotifyGrab && event.xfocus.mode != NotifyUngrab)
				{
					Push(kX11Focus, 0, 0, 0, event.type == FocusIn);
				}

				break;

			case ConfigureNotify:
			{
				int const width = event.xconfigure.width;
				int const height = event.xconfigure.height;

				if (InRange(width, 1, kX11MostWindowSide) && InRange(height, 1, kX11MostWindowSide))
				{
					state.width = width;
					state.height = height;
					Push(kX11Resized, 0, width, height, false);
				}

				break;
			}

			case ClientMessage:
				// The window manager's close: a message of the protocols kind, in 32-bit words, whose first word is the close atom
				if (event.xclient.message_type == state.protocols && event.xclient.format == 32 && (Atom)event.xclient.data.l[0] == state.closeMessage)
				{
					Push(kX11CloseAsked, 0, 0, 0, false);
				}

				break;

			case DestroyNotify:
				Push(kX11CloseAsked, 0, 0, 0, false);
				break;

			default:
				break;
		}
	}

	// Takes what X11 has waiting, up to kMostTakenAtOnce, and turns it into events
	void TakeFromX11(void)
	{
		if (!state.open || state.display == NULL)
		{
			return;
		}

		int taken = 0;

		while (taken < kMostTakenAtOnce && countWaiting + kRoomOneEventNeeds <= kMostWaiting && XPending(state.display) > 0)
		{
			XEvent event;
			XNextEvent(state.display, &event);
			Translate(event);
			taken++;
		}
	}
}

bool X11Window_IsOpen(void)
{
	return state.open;
}

const char *X11Window_Why(void)
{
	return state.why;
}

unsigned long X11Window_Id(void)
{
	return state.open ? (unsigned long)state.window : 0;
}

void X11Window_Close(void)
{
	if (state.display != NULL)
	{
		// Nothing of the context is current any more, then the context, the window, the colour map and the connection go, in that order
		glXMakeCurrent(state.display, None, NULL);

		if (state.context != NULL)
		{
			glXDestroyContext(state.display, state.context);
		}

		if (state.window != 0)
		{
			XDestroyWindow(state.display, state.window);
		}

		if (state.colormap != 0)
		{
			XFreeColormap(state.display, state.colormap);
		}

		XCloseDisplay(state.display);
	}

	state.display = NULL;
	state.window = 0;
	state.colormap = 0;
	state.context = NULL;
	state.open = false;
	state.shown = false;
	state.swaps = 0;
	firstWaiting = 0;
	countWaiting = 0;
}

bool X11Window_Open(int width, int height, bool show, const char *title)
{
	if (state.open)
	{
		SayWhy("the window is already open");
		return false;
	}

	width = width < kX11LeastWindowSide ? kX11LeastWindowSide : (width > kX11MostWindowSide ? kX11MostWindowSide : width);
	height = height < kX11LeastWindowSide ? kX11LeastWindowSide : (height > kX11MostWindowSide ? kX11MostWindowSide : height);

	state.display = XOpenDisplay(NULL);

	if (state.display == NULL)
	{
		SayWhy("no X display: DISPLAY is not set, or no X server is there");
		return false;
	}

	XSetErrorHandler(OnXError);

	int errorBase = 0;
	int eventBase = 0;

	if (!glXQueryExtension(state.display, &errorBase, &eventBase))
	{
		SayWhy("this X server has no GLX (no OpenGL through X11)");
		X11Window_Close();
		return false;
	}

	// A double-buffered true-colour visual with a depth buffer; one with a smaller depth buffer if there is none of 24 bits
	int const wanted24[] = { GLX_RGBA, GLX_DOUBLEBUFFER, GLX_DEPTH_SIZE, 24, None };
	int const wanted16[] = { GLX_RGBA, GLX_DOUBLEBUFFER, GLX_DEPTH_SIZE, 16, None };
	int const screen = DefaultScreen(state.display);
	XVisualInfo *visual = glXChooseVisual(state.display, screen, const_cast<int *>(wanted24));

	if (visual == NULL)
	{
		visual = glXChooseVisual(state.display, screen, const_cast<int *>(wanted16));
	}

	if (visual == NULL)
	{
		SayWhy("this X server has no double-buffered RGB visual with a depth buffer");
		X11Window_Close();
		return false;
	}

	state.colormap = XCreateColormap(state.display, RootWindow(state.display, visual->screen), visual->visual, AllocNone);

	XSetWindowAttributes attributes;
	memset(&attributes, 0, sizeof(attributes));
	attributes.colormap = state.colormap;
	attributes.border_pixel = 0;
	attributes.event_mask = KeyPressMask | KeyReleaseMask | ButtonPressMask | ButtonReleaseMask | PointerMotionMask | LeaveWindowMask | StructureNotifyMask |
		FocusChangeMask | ExposureMask;

	state.window = XCreateWindow(state.display, RootWindow(state.display, visual->screen), 0, 0, (unsigned int)width, (unsigned int)height, 0, visual->depth,
		InputOutput, visual->visual, CWColormap | CWBorderPixel | CWEventMask, &attributes);

	if (state.window == 0)
	{
		XFree(visual);
		SayWhy("the X server would not make the window");
		X11Window_Close();
		return false;
	}

	XStoreName(state.display, state.window, (title != NULL && title[0] != 0) ? title : "AvPx");

	XClassHint classHint;
	char name[] = "avpx";
	char className[] = "AvPx";
	classHint.res_name = name;
	classHint.res_class = className;
	XSetClassHint(state.display, state.window, &classHint);

	// The window manager's close is asked of the game, and is not the end of the connection
	state.protocols = XInternAtom(state.display, "WM_PROTOCOLS", False);
	state.closeMessage = XInternAtom(state.display, "WM_DELETE_WINDOW", False);
	XSetWMProtocols(state.display, state.window, &state.closeMessage, 1);

	// A key held down sends its key-down once, not a key-up and a key-down for each repeat (the typed letters still repeat: they come from the key-downs)
	Bool supported = False;
	XkbSetDetectableAutoRepeat(state.display, True, &supported);

	state.context = glXCreateContext(state.display, visual, NULL, True);
	XFree(visual);

	if (state.context == NULL)
	{
		SayWhy("OpenGL would not make a context for the window");
		X11Window_Close();
		return false;
	}

	if (!glXMakeCurrent(state.display, state.window, state.context))
	{
		SayWhy("OpenGL would not use its context on the window");
		X11Window_Close();
		return false;
	}

	if (show)
	{
		XMapWindow(state.display, state.window);
		state.shown = true;
	}

	XSync(state.display, False);

	state.width = width;
	state.height = height;
	state.open = true;
	SayWhy("");

	if (!state.exitHandlerSet)
	{
		// The game may end through exit() and not through its own shutdown: the window and the connection are let go then too
		atexit(X11Window_Close);
		state.exitHandlerSet = true;
	}

	return true;
}

bool X11Window_NextEvent(X11Event *event)
{
	if (event == NULL)
	{
		return false;
	}

	if (countWaiting == 0)
	{
		TakeFromX11();
	}

	if (countWaiting == 0)
	{
		return false;
	}

	*event = waiting[firstWaiting];
	firstWaiting = (firstWaiting + 1) % kMostWaiting;
	countWaiting--;
	return true;
}

void X11Window_Resize(int width, int height)
{
	if (!state.open)
	{
		return;
	}

	width = width < kX11LeastWindowSide ? kX11LeastWindowSide : (width > kX11MostWindowSide ? kX11MostWindowSide : width);
	height = height < kX11LeastWindowSide ? kX11LeastWindowSide : (height > kX11MostWindowSide ? kX11MostWindowSide : height);

	XResizeWindow(state.display, state.window, (unsigned int)width, (unsigned int)height);
	XSync(state.display, False);
	state.width = width;
	state.height = height;
}

bool PlatformGL_IsReady(void)
{
	return state.open && state.context != NULL;
}

// The context was made with the window, and is current on this thread (X11Window_Open): there is nothing left to make
bool PlatformGL_MakeContext(void)
{
	return PlatformGL_IsReady() && glXGetCurrentContext() == state.context;
}

void *PlatformGL_ProcAddress(const char *name)
{
	if (!PlatformGL_IsReady() || name == NULL || name[0] == 0)
	{
		return NULL;
	}

	// a function's name is letters, digits and underscores, from a renderer that is ours: anything else is no function
	for (const char *at = name; *at != 0; at++)
	{
		bool const word = (*at >= 'a' && *at <= 'z') || (*at >= 'A' && *at <= 'Z') || (*at >= '0' && *at <= '9') || *at == '_';

		if (!word)
		{
			return NULL;
		}
	}

	return reinterpret_cast<void *>(glXGetProcAddressARB(reinterpret_cast<const GLubyte *>(name)));
}

bool PlatformGL_Size(int *width, int *height)
{
	if (!state.open || width == NULL || height == NULL)
	{
		return false;
	}

	*width = state.width;
	*height = state.height;
	return true;
}

void PlatformGL_ClearAndSwap(void)
{
	if (!state.open)
	{
		return;
	}

	glViewport(0, 0, state.width, state.height);
	glClearColor(0.07f, 0.13f, 0.30f, 1.0f);
	glClear(GL_COLOR_BUFFER_BIT);
	glXSwapBuffers(state.display, state.window);
	state.swaps++;
}

bool PlatformGL_SwapBuffers(void)
{
	if (!state.open)
	{
		return false;
	}

	glXSwapBuffers(state.display, state.window);
	state.swaps++;
	return true;
}

unsigned long X11Window_Swaps(void)
{
	return state.swaps;
}

void PlatformGL_RendererSwaps(bool yes)
{
	state.rendererSwaps = yes;
}

bool PlatformGL_TheRendererSwaps(void)
{
	return state.rendererSwaps;
}

// Linux has one renderer chosen when the game is built, and the context goes with the window (X11Window_Close), so these three stand in for what Windows needs
bool PlatformGL_Asked(void)
{
	return true;
}

void PlatformGL_Ask(void)
{
}

void PlatformGL_FreeContext(void)
{
}
