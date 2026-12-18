// x11_probe_helpers.cpp: the parts of the window probe that speak X11 and OpenGL themselves, so that x11_window_probe.cpp (which has the game's headers, and
// their names that clash with X11's) never includes them. Written 2026-12-15 for the AvP port. See x11_window_probe.cpp.
//
// The sender is a SECOND connection to the X server, which sends events to the game's window as a keyboard, a mouse and a window manager would.

#include <X11/Xlib.h>
#include <GL/gl.h>

#include <dirent.h>
#include <stdlib.h>
#include <string.h>

#include "x11_probe_helpers.h"

static Display *sender = NULL;
static Window target = 0;

bool Probe_Connect(unsigned long window)
{
	sender = XOpenDisplay(NULL);
	target = (Window)window;
	return sender != NULL;
}

void Probe_Disconnect(void)
{
	if (sender != NULL)
	{
		XCloseDisplay(sender);
		sender = NULL;
	}
}

static void Send(XEvent *event)
{
	// an event mask of 0 sends it to the client that made the window, whatever that client asked to be told of
	XSendEvent(sender, target, False, 0, event);
}

void Probe_Key(unsigned int keyCode, bool down)
{
	XEvent event;
	memset(&event, 0, sizeof(event));
	event.xkey.type = down ? KeyPress : KeyRelease;
	event.xkey.display = sender;
	event.xkey.window = target;
	event.xkey.root = DefaultRootWindow(sender);
	event.xkey.keycode = keyCode;
	event.xkey.same_screen = True;
	Send(&event);
}

void Probe_Button(unsigned int button, bool down)
{
	XEvent event;
	memset(&event, 0, sizeof(event));
	event.xbutton.type = down ? ButtonPress : ButtonRelease;
	event.xbutton.display = sender;
	event.xbutton.window = target;
	event.xbutton.root = DefaultRootWindow(sender);
	event.xbutton.button = button;
	event.xbutton.same_screen = True;
	Send(&event);
}

void Probe_Motion(int x, int y)
{
	XEvent event;
	memset(&event, 0, sizeof(event));
	event.xmotion.type = MotionNotify;
	event.xmotion.display = sender;
	event.xmotion.window = target;
	event.xmotion.root = DefaultRootWindow(sender);
	event.xmotion.x = x;
	event.xmotion.y = y;
	event.xmotion.same_screen = True;
	Send(&event);
}

void Probe_Focus(bool in)
{
	XEvent event;
	memset(&event, 0, sizeof(event));
	event.xfocus.type = in ? FocusIn : FocusOut;
	event.xfocus.display = sender;
	event.xfocus.window = target;
	event.xfocus.mode = NotifyNormal;
	event.xfocus.detail = NotifyAncestor;
	Send(&event);
}

void Probe_PointerLeaves(void)
{
	XEvent event;
	memset(&event, 0, sizeof(event));
	event.xcrossing.type = LeaveNotify;
	event.xcrossing.display = sender;
	event.xcrossing.window = target;
	event.xcrossing.mode = NotifyNormal;
	Send(&event);
}

void Probe_AskToClose(void)
{
	XEvent event;
	memset(&event, 0, sizeof(event));
	event.xclient.type = ClientMessage;
	event.xclient.display = sender;
	event.xclient.window = target;
	event.xclient.message_type = XInternAtom(sender, "WM_PROTOCOLS", False);
	event.xclient.format = 32;
	event.xclient.data.l[0] = (long)XInternAtom(sender, "WM_DELETE_WINDOW", False);
	event.xclient.data.l[1] = CurrentTime;
	Send(&event);
}

// A client message of the protocols kind that is NOT the close: some other atom
void Probe_SendOtherMessage(void)
{
	XEvent event;
	memset(&event, 0, sizeof(event));
	event.xclient.type = ClientMessage;
	event.xclient.display = sender;
	event.xclient.window = target;
	event.xclient.message_type = XInternAtom(sender, "WM_PROTOCOLS", False);
	event.xclient.format = 32;
	event.xclient.data.l[0] = (long)XInternAtom(sender, "_NET_WM_PING", False);
	Send(&event);
}

void Probe_Flush(void)
{
	// XSync waits until the server has taken everything sent, so the window's connection finds the events waiting
	XSync(sender, False);
}

// ---- OpenGL: what is on the window's front buffer (the window file's context is current on this thread)
bool Probe_ReadFrontPixel(int x, int y, unsigned char rgb[3])
{
	unsigned char pixel[4] = { 0, 0, 0, 0 };

	glFinish();
	glReadBuffer(GL_FRONT);
	glReadPixels(x, y, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel);

	if (glGetError() != GL_NO_ERROR)
	{
		return false;
	}

	rgb[0] = pixel[0];
	rgb[1] = pixel[1];
	rgb[2] = pixel[2];
	return true;
}

// What GL has been told: the colour it clears to and the viewport it draws in, and that it has no error waiting
bool Probe_ClearColour(float rgba[4])
{
	glGetFloatv(GL_COLOR_CLEAR_VALUE, rgba);
	return glGetError() == GL_NO_ERROR;
}

bool Probe_Viewport(int xywh[4])
{
	glGetIntegerv(GL_VIEWPORT, xywh);
	return glGetError() == GL_NO_ERROR;
}

bool Probe_GLVersion(int *major, int *minor, int *coreProfile)
{
	// OpenGL 3's names for the version and the profile mask (glcorearb.h): 0x821B, 0x821C and 0x9126, where bit 1 of the mask is the core profile
	GLint maj = 0;
	GLint min = 0;
	GLint mask = 0;

	glGetIntegerv(0x821B, &maj);
	glGetIntegerv(0x821C, &min);
	glGetIntegerv(0x9126, &mask);

	if (glGetError() != GL_NO_ERROR)
	{
		return false;
	}

	*major = (int)maj;
	*minor = (int)min;
	*coreProfile = (mask & 1) ? 1 : 0;
	return true;
}

bool Probe_GLIsWell(void)
{
	return glGetError() == GL_NO_ERROR;
}

// ---- Open files: the connection to the X server is one, and is closed when the window is
int Probe_OpenDescriptors(void)
{
	DIR *folder = opendir("/proc/self/fd");
	int count = 0;

	if (folder != NULL)
	{
		while (readdir(folder) != NULL)
		{
			count++;
		}

		closedir(folder);
	}

	return count;
}
