// x11_send_keys.cpp: presses keys in a game window that is not shown (written 2026-12-15 by Melanikus for the AvP port).
//
//   x11_send_keys window=<the window's number> <step> ...
//
// A step is the name of a key (the X11 keysym's own name: Return, space, a, Escape, Down ...), which is pressed and let go, or wait=<milliseconds>. The keys go to the window with
// XSendEvent as key presses and releases, the way a keyboard's would arrive, so the game reads them as it reads a player's. The window is named by its NUMBER, which the Linux game says
// when it makes its window ("[window] X11 window 6291458 opened"), and never by a title: other people's games run on the same X server, and keys must reach only the one run being
// tested. The window need not be on the screen: the game's window in a test run is never shown (AVPX_WINDOW_HIDDEN=1), and a window that is not shown can't be reached by a tool
// that sends the keyboard's own events to the focus (XTest, xdotool), which is why this sends them to the window itself. The number must be a window of this X server that has a
// name starting "AvPx" (so a wrong number never sends keys to some other program). Says what it found and pressed on stdout. Exit code 1 if there is no such window, or a key name is
// not one X11 has.

#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static void Sleep(long milliseconds)
{
	timespec t;

	t.tv_sec = milliseconds / 1000;
	t.tv_nsec = (milliseconds % 1000) * 1000000L;
	nanosleep(&t, NULL);
}

static bool IsAGameWindow(Display *display, Window window)
{
	char *name = NULL;
	bool is = false;

	if (XFetchName(display, window, &name) && name != NULL)
	{
		is = strncmp(name, "AvPx", 4) == 0;
		XFree(name);
	}

	return is;
}

static void Press(Display *display, Window window, KeyCode code, bool down)
{
	XKeyEvent event;

	memset(&event, 0, sizeof(event));
	event.type = down ? KeyPress : KeyRelease;
	event.display = display;
	event.window = window;
	event.root = DefaultRootWindow(display);
	event.subwindow = None;
	event.time = CurrentTime;
	event.same_screen = True;
	event.keycode = code;
	XSendEvent(display, window, True, down ? KeyPressMask : KeyReleaseMask, reinterpret_cast<XEvent *>(&event));
	XFlush(display);
}

int main(int argc, char **argv)
{
	if (argc < 3)
	{
		fprintf(stderr, "usage: x11_send_keys window=<number> <key name | wait=<milliseconds>> ...\n");
		return 2;
	}

	Display *const display = XOpenDisplay(NULL);

	if (display == NULL)
	{
		fprintf(stderr, "x11_send_keys: no X server (DISPLAY)\n");
		return 1;
	}

	Window const window = strncmp(argv[1], "window=", 7) == 0 ? (Window)strtoul(argv[1] + 7, NULL, 10) : 0;

	if (window == 0 || !IsAGameWindow(display, window))
	{
		fprintf(stderr, "x11_send_keys: \"%s\" is not window=<the number of a window whose name starts AvPx>\n", argv[1]);
		XCloseDisplay(display);
		return 1;
	}

	printf("window %lu found\n", (unsigned long)window);

	for (int step = 2; step < argc; step++)
	{
		if (strncmp(argv[step], "wait=", 5) == 0)
		{
			Sleep(atol(argv[step] + 5));
			continue;
		}

		KeySym const symbol = XStringToKeysym(argv[step]);
		KeyCode const code = symbol == NoSymbol ? 0 : XKeysymToKeycode(display, symbol);

		if (code == 0)
		{
			fprintf(stderr, "x11_send_keys: \"%s\" is not a key this keyboard has\n", argv[step]);
			XCloseDisplay(display);
			return 1;
		}

		Press(display, window, code, true);
		Sleep(60);
		Press(display, window, code, false);
		Sleep(140);
		printf("pressed %s\n", argv[step]);
	}

	XCloseDisplay(display);
	return 0;
}
