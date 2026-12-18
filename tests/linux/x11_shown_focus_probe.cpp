// x11_shown_focus_probe.cpp: opens the game's X11 window (avpx/platform/linux/platform_window_x11.cpp) SHOWN, for a few seconds, and says what X11 and the window manager did with it. Written 2026-12-15 for the AvP port, after a
// person ran the game in a shown window under WSLg and could press nothing.
//
// WHAT IT SAYS, once a second and at the end: which window has X11's keyboard focus (asked on a second connection to the X server, so the window's own code is not what answers), whether the window was
// given WM_HINTS and what its input hint says, which window the window manager calls active (_NET_ACTIVE_WINDOW), and the focus events the window was sent. Nobody clicks or types: this tells whether a NEW window
// is given the keyboard by the window manager by itself. It cannot say what a key does (that needs a person, or XTest, which this does not use).
//
// A SHOWN WINDOW appears on the screen for the seconds it runs: run it only through the lane (laneg-take.sh ... --screen). Needs DISPLAY.
//   x11_shown_focus_probe [seconds, default 5]
// The window file is the one compiled with it, so the same probe can be built against an older copy of the file to see what it did before a change.

#include "platform_gl.h"
#include "platform_x11.h"

#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <X11/Xutil.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <time.h>

static double Now()
{
	timespec t;

	clock_gettime(CLOCK_MONOTONIC, &t);
	return (double)t.tv_sec + (double)t.tv_nsec / 1e9;
}

// Asks the X server, on a connection of this probe's own, about the window
static void SayWhatXSays(Display *second, Window ours, const char *when)
{
	Window focus = 0;
	int revertTo = 0;

	XGetInputFocus(second, &focus, &revertTo);

	char focusWords[100];

	if (focus == ours)
	{
		snprintf(focusWords, sizeof(focusWords), "THIS window has the keyboard");
	}
	else if (focus == None)
	{
		snprintf(focusWords, sizeof(focusWords), "nobody (None)");
	}
	else if (focus == PointerRoot)
	{
		snprintf(focusWords, sizeof(focusWords), "whichever window the pointer is in (PointerRoot)");
	}
	else
	{
		snprintf(focusWords, sizeof(focusWords), "another window, number %lu", (unsigned long)focus);
	}

	// the hints this window gave the window manager
	char hintWords[120];
	XWMHints *const hints = XGetWMHints(second, ours);

	if (hints == NULL)
	{
		snprintf(hintWords, sizeof(hintWords), "no WM_HINTS at all");
	}
	else
	{
		snprintf(hintWords, sizeof(hintWords), "WM_HINTS flags %lx, input hint %s, input %s", (unsigned long)hints->flags, (hints->flags & InputHint) ? "set" : "NOT set", hints->input ? "True" : "False");
		XFree(hints);
	}

	// the window manager's own idea of the active window
	char activeWords[120] = "no _NET_ACTIVE_WINDOW on the root";
	Atom const activeAtom = XInternAtom(second, "_NET_ACTIVE_WINDOW", True);

	if (activeAtom != None)
	{
		Atom type = 0;
		int format = 0;
		unsigned long count = 0;
		unsigned long after = 0;
		unsigned char *data = NULL;

		if (XGetWindowProperty(second, DefaultRootWindow(second), activeAtom, 0, 1, False, AnyPropertyType, &type, &format, &count, &after, &data) == Success && data != NULL && count > 0)
		{
			unsigned long const active = *(unsigned long *)data;

			snprintf(activeWords, sizeof(activeWords), "_NET_ACTIVE_WINDOW is %s (%lu)", active == (unsigned long)ours ? "THIS window" : "another window", active);
		}

		if (data != NULL)
		{
			XFree(data);
		}
	}

	printf("  [%s] keyboard focus: %s | %s | %s\n", when, focusWords, hintWords, activeWords);
}

int main(int argc, char **argv)
{
	double const seconds = argc > 1 ? atof(argv[1]) : 5.0;

	if (!X11Window_Open(800, 600, true, "AvPx focus probe"))
	{
		printf("the window could not be made: %s\n", X11Window_Why());
		return 2;
	}

	Display *const second = XOpenDisplay(NULL);

	if (second == NULL)
	{
		printf("no second connection to the X server\n");
		X11Window_Close();
		return 2;
	}

	Window const ours = (Window)X11Window_Id();
	unsigned long events = 0, keys = 0, buttons = 0, motions = 0, focusIn = 0, focusOut = 0, resized = 0;
	double const start = Now();
	double lastSaid = -10.0;

	printf("window %lu opened shown, 800 x 600; looking for %.1f seconds\n", (unsigned long)ours, seconds);

	while (Now() - start < seconds)
	{
		X11Event event;

		while (X11Window_NextEvent(&event))
		{
			events++;

			switch (event.kind)
			{
				case kX11Key: keys++; break;
				case kX11Button: buttons++; break;
				case kX11Motion: motions++; break;
				case kX11Focus: (event.down ? focusIn : focusOut)++; break;
				case kX11Resized: resized++; break;
				default: break;
			}
		}

		PlatformGL_SwapBuffers();

		if (Now() - lastSaid >= 1.0)
		{
			char when[24];

			snprintf(when, sizeof(when), "%.1f s", Now() - start);
			SayWhatXSays(second, ours, when);
			lastSaid = Now();
		}

		usleep(8000);
	}

	SayWhatXSays(second, ours, "end");
	printf("  the window was sent: %lu events in all; keys %lu, buttons %lu, motion %lu, focus in %lu, focus out %lu, resized %lu\n", events, keys, buttons, motions, focusIn, focusOut, resized);

	XCloseDisplay(second);
	X11Window_Close();
	return 0;
}
