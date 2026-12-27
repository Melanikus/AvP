// platform_window_x11.cpp: the game's window on Linux, made with X11 and GLX, and nothing else. Written 2026-12-15 for the AvP port (GL sub-MVP 1).
//
// WHAT IT DOES. Opens a window with an OpenGL context on it, tells the game's side (platform_window_x11_game.cpp) what happens to the window as plain
// events (platform_x11.h), clears the window to one colour and shows it (PlatformGL_ClearAndSwap), and gives the renderer the swap, the size and the address of a GL function (the names of avpx/platform/shared/platform_gl.h, the same on every system).
// Closing it frees the context, the window, the colour map and the connection to the X server, each once.
//
// WHAT IT USES. libX11 and libGL, the system's own, and no other library, so the game runs on the most basic Linux interface that can render. The calls are Xlib's and GLX's.
//
// THE CONTEXT IS OPENGL 3.3 CORE, and nothing older (no fixed pipeline: shaders and buffers only). It is asked for with GLX_ARB_create_context_profile
// (glXCreateContextAttribsARB, found through glXGetProcAddressARB) on a framebuffer configuration (glXChooseFBConfig, GLX 1.3), version 3.3, core profile. If the
// server cannot give that, the window is not made: the reason is in words (X11Window_Why) with the version the server did give, and there is no fallback to an older
// OpenGL, so a renderer written for 3.3 never runs on something it does not understand. A server that gives MORE (Mesa's llvmpipe gives 4.5 core) is taken: a core
// context of 3.3 or later has everything a 3.3 renderer needs and nothing it has been told to leave. The version, the renderer's name and the vendor are kept
// (PlatformGL_Describe) for the log.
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

#include "platform_drop_uri.h"
#include "platform_gl.h"
#include "platform_x11.h"

#include <X11/XKBlib.h>
#include <X11/Xatom.h>
#include <X11/cursorfont.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <GL/gl.h>
#include <GL/glx.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include <atomic>
#include <new>

// What the window keeps for itself: its state, the drag and drop in progress, the events waiting, and the numbers of GLX and OpenGL it asks the server with
namespace
{
	// The window's state: the connection to the server, the window, its colour map and OpenGL context, its size, whether it is open or shown, what the framebuffer really has, and the words about it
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
		bool acceptDrops = false;   // X11Window_AcceptDrops: files dropped on the window are taken (the editor asks; the game never does)
		std::atomic<int> errors{ 0 };   // counted by OnXError, which a worker's connection may call too (PlatformGL_OpenWorkerContext)
		unsigned long swaps = 0;
		int depthBits = 0;     // what the framebuffer configuration the window was made with really has: the log says them (a stencil of 8 is what the shadows need)
		int stencilBits = 0;
		char describe[420] = "";
		char why[200] = "";
	};

	// The one window's state
	WindowState state;

	// ---- Files dropped on the window: X11's drag and drop protocol (XDND, version 5), taken only after X11Window_AcceptDrops(true)
	// The way it goes: the program dragged from sends XdndEnter (what it offers), XdndPosition (the pointer moves) and XdndDrop (let go); the window answers each position
	// with XdndStatus (yes, a copy of files), asks for the list at the drop (XConvertSelection of "text/uri-list"), and when the list has come (SelectionNotify) says XdndFinished.
	// EVERY STEP IS HOSTILE INPUT (Tao 3): any program on the X server can send these messages and answer the request. Only one drag is followed at a time, from the window
	// its XdndEnter named, and its XdndPosition and XdndDrop are taken only from that window; the list is asked for once per drop and waited for at most kDropSecondsToWait; it is read
	// at most kDropMostListBytes long (a longer one, or one sent in pieces, INCR, is refused); and what is read is checked line by line (platform_drop_uri.h).
	struct DndState
	{
		Atom aware = 0, enter = 0, position = 0, status = 0, leave = 0, drop = 0, finished = 0, selection = 0, actionCopy = 0, typeList = 0, uriList = 0, incr = 0, property = 0;
		Window source = 0;          // the window the drag is from (its XdndEnter), 0 when no drag is followed
		int version = 0;            // the protocol's version the drag speaks, 3 to 5
		bool offersFiles = false;   // the drag offers a list of files (text/uri-list)
		bool converting = false;    // the list was asked for, and has not come
		timespec askedAt = {};
		bool news = false;          // an answer waits for the game's side (X11Window_TakeDrop)
		std::string text;           // the names, each ended by a new line (an empty one where a name was refused); empty when the whole list was refused
		std::string why;            // the first refusal's words, empty when there was none
	};

	// The drag that is being followed, if any
	DndState dnd;
	int const kMostTypeAtoms = 256;   // the types read from a drag that offers more than three
	// How many seconds a list of dropped files is waited for before it is given up
	long const kDropSecondsToWait = 5;

	// What X11 sent, by kind (platform_x11.h, X11EventCounts)
	X11EventCounts counts;

	// Counts one event X11 sent, by its kind
	void CountEvent(const XEvent &event)
	{
		counts.total++;

		switch (event.type)
		{
			case KeyPress: counts.keyPress++; break;
			case KeyRelease: counts.keyRelease++; break;
			case ButtonPress: counts.buttonPress++; break;
			case ButtonRelease: counts.buttonRelease++; break;
			case MotionNotify: counts.motion++; break;
			case FocusIn: counts.focusIn++; break;
			case FocusOut: counts.focusOut++; break;
			case EnterNotify: counts.enter++; break;
			case LeaveNotify: counts.leave++; break;
			case MapNotify: counts.map++; break;
			case UnmapNotify: counts.unmap++; break;
			case Expose: counts.expose++; break;
			case ConfigureNotify: counts.configure++; break;
			case ClientMessage: counts.clientMessage++; break;
			case DestroyNotify: counts.destroy++; break;
			default: counts.other++; break;
		}
	}

	// Events waiting for the game's side: a few hundred, as many as one frame of a fast keyboard and mouse makes
	int const kMostWaiting = 256;
	// The events waiting for the game's side, a ring of a few hundred
	X11Event waiting[kMostWaiting];
	// Where the first waiting event is in the ring
	int firstWaiting = 0;
	// How many events are waiting
	int countWaiting = 0;

	// The most events taken from X11 in one call, so that a flood is spread over the frames and never held onto
	int const kMostTakenAtOnce = 512;

	// What one X11 event can make: a key down is the key and up to 15 letters. X11 is not read while there is less room than that, so that nothing is ever
	// left out of the queue for want of room (a close, in particular, is never lost behind a flood): what is not read waits in X11's own queue.
	int const kRoomOneEventNeeds = 24;

	// Keeps the words that say why the last try at a window did not work
	void SayWhy(const char *words)
	{
		snprintf(state.why, sizeof(state.why), "%s", words);
	}

	// The GLX tokens of GLX_ARB_create_context and GLX_ARB_create_context_profile, and OpenGL 3's own, as the Khronos headers (glxext.h, glcorearb.h) give them.
	// They are here because the pinned folder of those headers has no glxext.h yet; the values are the standard's and are checked against the pinned download.
	int const kGlxContextMajorVersion = 0x2091;
	// GLX's number for the context's minor version (GLX_ARB_create_context)
	int const kGlxContextMinorVersion = 0x2092;
	// GLX's number for the context's profile mask
	int const kGlxContextProfileMask = 0x9126;
	// GLX's bit for a core profile
	int const kGlxContextCoreProfileBit = 0x00000001;
	// OpenGL's number for asking the context's major version
	unsigned int const kGlMajorVersion = 0x821B;
	// OpenGL's number for asking the context's minor version
	unsigned int const kGlMinorVersion = 0x821C;
	// OpenGL's number for asking the context's profile mask
	unsigned int const kGlContextProfileMask = 0x9126;
	// OpenGL's bit for a core profile
	int const kGlContextCoreProfileBit = 0x00000001;

	// The type of glXCreateContextAttribsARB, the call that makes a core profile context
	typedef GLXContext (*CreateContextAttribsFunction)(Display *, GLXFBConfig, GLXContext, Bool, const int *);

	// Text from a driver, held to what a person can read on a line: printable ASCII, at most 'room' bytes with the end, anything else a ?
	void CopyDriverText(char *to, size_t room, const char *from)
	{
		size_t at = 0;

		if (from == NULL)
		{
			from = "";
		}

		for (; from[at] != 0 && at + 1 < room; at++)
		{
			to[at] = (from[at] >= 32 && from[at] < 127) ? from[at] : '?';
		}

		to[at] = 0;
	}

	// A framebuffer configuration (GLX 1.3) for a window: double-buffered, true colour, 8 bits to each colour, a depth buffer, as much of a stencil and an alpha as
	// the server has. Tried from the best to the least that will do: depth 24 with a stencil of 8 and an alpha of 8 (the game's Direct3D 9 target is a 24 bit depth
	// and an 8 bit stencil), then without the alpha, then without the stencil, then a depth of 16. One that is not multisampled is taken first. NULL when none.
	GLXFBConfig ChooseFramebufferConfig(Display *display, int screen)
	{
		static const int tries[][3] = { { 24, 8, 8 }, { 24, 8, 0 }, { 24, 0, 0 }, { 16, 0, 0 } };   // depth, stencil, alpha

		for (size_t i = 0; i < sizeof(tries) / sizeof(tries[0]); i++)
		{
			int const wanted[] =
			{
				GLX_X_RENDERABLE, True,
				GLX_DRAWABLE_TYPE, GLX_WINDOW_BIT,
				GLX_RENDER_TYPE, GLX_RGBA_BIT,
				GLX_X_VISUAL_TYPE, GLX_TRUE_COLOR,
				GLX_RED_SIZE, 8,
				GLX_GREEN_SIZE, 8,
				GLX_BLUE_SIZE, 8,
				GLX_ALPHA_SIZE, tries[i][2],
				GLX_DEPTH_SIZE, tries[i][0],
				GLX_STENCIL_SIZE, tries[i][1],
				GLX_DOUBLEBUFFER, True,
				None
			};
			int count = 0;
			GLXFBConfig *configs = glXChooseFBConfig(display, screen, wanted, &count);

			if (configs == NULL || count <= 0)
			{
				if (configs != NULL)
				{
					XFree(configs);
				}

				continue;
			}

			GLXFBConfig chosen = configs[0];

			for (int c = 0; c < count; c++)
			{
				int samples = 0;

				if (glXGetFBConfigAttrib(display, configs[c], GLX_SAMPLE_BUFFERS, &samples) == Success && samples == 0)
				{
					chosen = configs[c];
					break;
				}
			}

			XFree(configs);
			return chosen;
		}

		return NULL;
	}

	// The X error of a request for a context that the server refuses comes later, not as the answer to the call: this notes that it came, for the call's caller
	bool contextRequestFailed = false;

	// Notes that the request for a context was refused by the server, whose error comes later than the call
	int OnContextXError(Display *, XErrorEvent *)
	{
		contextRequestFailed = true;
		return 0;
	}

	// X11 errors that don't end the program (a request for a window that has just gone): said a few times, and the game goes on. A broken connection is not
	// this kind: Xlib ends the program itself then, and nothing here can stop it.
	int OnXError(Display *, XErrorEvent *error)
	{
		int const count = ++state.errors;

		if (count <= 5)
		{
			fprintf(stderr, "X11: an error (request %u, code %u) that the game goes on after\n", (unsigned)error->request_code, (unsigned)error->error_code);
		}

		return 0;
	}

	// Puts one event on the ring; a motion not yet taken is replaced by the next one, since only where the pointer is now matters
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

	// True when value lies between least and most
	bool InRange(int value, int least, int most)
	{
		return value >= least && value <= most;
	}

	// One message to the window the drag is from: our window first, then the four numbers the message kind has
	void SendToSource(Atom kind, long second, long third, long fourth, long fifth)
	{
		XEvent reply;

		memset(&reply, 0, sizeof(reply));
		reply.xclient.type = ClientMessage;
		reply.xclient.display = state.display;
		reply.xclient.window = dnd.source;
		reply.xclient.message_type = kind;
		reply.xclient.format = 32;
		reply.xclient.data.l[0] = (long)state.window;
		reply.xclient.data.l[1] = second;
		reply.xclient.data.l[2] = third;
		reply.xclient.data.l[3] = fourth;
		reply.xclient.data.l[4] = fifth;
		XSendEvent(state.display, dnd.source, False, NoEventMask, &reply);
		XFlush(state.display);
	}

	// Nothing of a drag or of a drop is held any more (the protocol's names are kept)
	void ForgetDrops(void)
	{
		dnd.source = 0;
		dnd.version = 0;
		dnd.offersFiles = false;
		dnd.converting = false;
		dnd.news = false;
		dnd.text.clear();
		dnd.why.clear();
	}

	// The drag is over for us: the source is told (took the files or not), and nothing of it is followed any more. A news item, if the caller made one, stays.
	void FinishDrag(bool took)
	{
		if (dnd.source != 0 && dnd.version >= 2)
		{
			SendToSource(dnd.finished, took ? 1 : 0, took ? (long)dnd.actionCopy : (long)None, 0, 0);
		}

		dnd.source = 0;
		dnd.version = 0;
		dnd.offersFiles = false;
		dnd.converting = false;
	}

	// A drag that took too long to give its list is let go
	void DropGaveUpWaiting(void)
	{
		if (!dnd.converting)
		{
			return;
		}

		timespec now = {};

		clock_gettime(CLOCK_MONOTONIC, &now);

		if (now.tv_sec - dnd.askedAt.tv_sec > kDropSecondsToWait)
		{
			dnd.news = true;
			dnd.text.clear();
			dnd.why = "the program the file was dragged from did not give its name";
			FinishDrag(false);
		}
	}

	// A drag enters the window: follows it only when no list is being fetched, reading what it offers and the protocol version (3 to 5)
	void OnDndEnter(const XClientMessageEvent &message)
	{
		if (dnd.converting)
		{
			return;   // a list is being fetched: the next drag waits for it (or for the time limit)
		}

		dnd.source = 0;
		dnd.version = 0;
		dnd.offersFiles = false;

		Window const source = (Window)message.data.l[0];
		int const version = (int)((message.data.l[1] >> 24) & 0xff);

		if (source == 0 || version < 3)
		{
			return;
		}

		bool offers = false;

		if ((message.data.l[1] & 1) != 0)
		{
			// more than three types: the whole list is a property of the source's window, read at most kMostTypeAtoms long
			Atom type = None;
			int format = 0;
			unsigned long count = 0, after = 0;
			unsigned char *data = NULL;

			if (XGetWindowProperty(state.display, source, dnd.typeList, 0, kMostTypeAtoms, False, XA_ATOM, &type, &format, &count, &after, &data) == Success && data != NULL &&
				type == XA_ATOM && format == 32)
			{
				for (unsigned long i = 0; i < count && i < (unsigned long)kMostTypeAtoms; i++)
				{
					offers = offers || (Atom)((long *)data)[i] == dnd.uriList;
				}
			}

			if (data != NULL)
			{
				XFree(data);
			}
		}
		else
		{
			for (int i = 2; i <= 4; i++)
			{
				offers = offers || (Atom)message.data.l[i] == dnd.uriList;
			}
		}

		dnd.source = source;
		dnd.version = version > 5 ? 5 : version;
		dnd.offersFiles = offers;
	}

	// The drag's pointer moves: answers whether files are wanted, but only for the window the drag came from
	void OnDndPosition(const XClientMessageEvent &message)
	{
		if (dnd.source == 0 || (Window)message.data.l[0] != dnd.source)
		{
			return;
		}

		bool const accept = dnd.offersFiles && !dnd.news && !dnd.converting;

		SendToSource(dnd.status, accept ? 1 : 0, 0, 0, accept ? (long)dnd.actionCopy : (long)None);
	}

	// The drag is dropped: asks for the list of files once, and waits for it for at most kDropSecondsToWait
	void OnDndDrop(const XClientMessageEvent &message)
	{
		if (dnd.source == 0 || (Window)message.data.l[0] != dnd.source)
		{
			return;
		}

		if (!dnd.offersFiles || dnd.news || dnd.converting)
		{
			FinishDrag(false);   // no files in it, or the last drop has not been taken yet
			return;
		}

		XConvertSelection(state.display, dnd.selection, dnd.uriList, dnd.property, state.window, (Time)message.data.l[2]);
		XFlush(state.display);
		clock_gettime(CLOCK_MONOTONIC, &dnd.askedAt);
		dnd.converting = true;
	}

	// WHAT THE ANSWER IS, LOOKED AT WITHOUT TAKING IT (a read of no length that deletes nothing). False, with the words in *why, when it is not a list of files to read: a list sent in pieces (INCR) is
	// LEFT ON THE WINDOW, because the ICCCM's signal that starts such a transfer is the requestor deleting the property, and a refusal must not start what it refuses; anything else that is not
	// a text/uri-list of the size allowed is taken off the window without being read
	bool PeekedAsAList(std::string *why)
	{
		Atom type = None;
		int format = 0;
		unsigned long count = 0, after = 0;
		unsigned char *data = NULL;

		if (XGetWindowProperty(state.display, state.window, dnd.property, 0, 0, False, AnyPropertyType, &type, &format, &count, &after, &data) != Success)
		{
			*why = "the dropped name could not be read";
			return false;
		}

		if (data != NULL)
		{
			XFree(data);
		}

		if (type == dnd.incr)
		{
			*why = "the program the file was dragged from gives its name in pieces, which the editor does not take";
			return false;
		}

		if (type != dnd.uriList || format != 8)
		{
			XDeleteProperty(state.display, state.window, dnd.property);
			*why = "the dropped name is not a list of files";
			return false;
		}

		if (after > kDropMostListBytes)
		{
			XDeleteProperty(state.display, state.window, dnd.property);
			*why = "a dropped list that is too long";
			return false;
		}

		return true;
	}

	// The list of dropped files has come: reads it (at most kDropMostListBytes, no pieces) and checks it line by line with platform_drop_uri.h; keeps the names or the first refusal's words
	void OnSelectionNotify(const XSelectionEvent &answer)
	{
		if (!dnd.converting || answer.requestor != state.window || answer.selection != dnd.selection)
		{
			return;
		}

		dnd.text.clear();
		dnd.why.clear();

		Atom type = None;
		int format = 0;
		unsigned long count = 0, after = 0;
		unsigned char *data = NULL;
		bool taken = false;

		if (answer.property == None || answer.property != dnd.property || answer.target != dnd.uriList)
		{
			dnd.why = "the program the file was dragged from would not give its name";
		}
		else if (!PeekedAsAList(&dnd.why))
		{
			// (the words are in dnd.why: nothing was read, and a list sent in pieces was left alone, below)
		}
		else if (XGetWindowProperty(state.display, state.window, dnd.property, 0, (long)(kDropMostListBytes / 4 + 1), True, AnyPropertyType, &type, &format, &count, &after, &data) != Success)
		{
			dnd.why = "the dropped name could not be read";
		}
		else if (type != dnd.uriList || format != 8 || data == NULL)
		{
			dnd.why = "the dropped name is not a list of files";
		}
		else if (after != 0 || count > kDropMostListBytes)
		{
			dnd.why = "a dropped list that is too long";
		}
		else
		{
			std::vector<std::string> names;

			if (DropUri_Parse((const char *)data, (size_t)count, &names, &dnd.why) && !names.empty())
			{
				for (size_t i = 0; i < names.size(); i++)
				{
					dnd.text += names[i];
					dnd.text += '\n';
					taken = taken || !names[i].empty();   // the source is told "taken" only when a name came through (the words of the others are given all the same)
				}
			}
			else if (dnd.why.empty())
			{
				dnd.why = "nothing in the dropped list";
			}
		}

		if (data != NULL)
		{
			XFree(data);
		}

		if (after != 0)
		{
			XDeleteProperty(state.display, state.window, dnd.property);   // (a read that is not the whole one leaves it)
		}

		dnd.news = true;
		FinishDrag(taken);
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
				else if (state.acceptDrops && event.xclient.format == 32)
				{
					if (event.xclient.message_type == dnd.enter)
					{
						OnDndEnter(event.xclient);
					}
					else if (event.xclient.message_type == dnd.position)
					{
						OnDndPosition(event.xclient);
					}
					else if (event.xclient.message_type == dnd.drop)
					{
						OnDndDrop(event.xclient);
					}
					else if (event.xclient.message_type == dnd.leave && dnd.source != 0 && (Window)event.xclient.data.l[0] == dnd.source && !dnd.converting)
					{
						dnd.source = 0;
						dnd.version = 0;
						dnd.offersFiles = false;
					}
				}

				break;

			case SelectionNotify:
				if (state.acceptDrops)
				{
					OnSelectionNotify(event.xselection);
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
			CountEvent(event);
			Translate(event);
			taken++;
		}
	}
}

// Whether the window is open
bool X11Window_IsOpen(void)
{
	return state.open;
}

// Why the last try at a window did not work, in words
const char *X11Window_Why(void)
{
	return state.why;
}

// The window's number as X11 gives it; 0 when there is none
unsigned long X11Window_Id(void)
{
	return state.open ? (unsigned long)state.window : 0;
}

// The pointer picture and the desktop's settings the window keeps, forgotten with it
namespace
{
	// THE WINDOW'S POINTER PICTURE (X11Window_SetBusyPointer, at the end of this file): X11's "watch" pointer, made once for the connection it was made on, and what the window was last given. Declared here
	// because X11Window_Close forgets them: a window opened again in the same program is a new connection that may get the old one's address, and its first window may get the old one's number, so a
	// cursor number or a "given already" kept from before would be used for a window it was never made for
	Cursor busyCursor = 0;
	// The connection the busy pointer was made on
	Display *busyCursorOn = NULL;
	// Whether the busy pointer is shown
	bool busyShown = false;
	// The window the busy pointer was last given to
	Window busyShownOn = 0;
	unsigned long pointerChanges = 0;   // how many times the pointer was really changed on the server (X11Window_PointerChanges): kept for the whole run

	// THE DESKTOP'S SETTINGS, KEPT TWO SECONDS (X11Window_DesktopSettings, at the end of this file): declared here for the same reason, X11Window_Close forgets them. An answer kept from the window before
	// would be given to a window opened again within two seconds (its connection may have the old one's address), whatever the desktop says now
	X11DesktopSettings desktopKept = { 0, 0 };
	// When the desktop's settings were last asked for
	timespec desktopKeptAt = { 0, 0 };
	// Whether they were asked for at all
	bool desktopKeptOnce = false;
	// The connection they were asked of
	Display *desktopKeptFor = NULL;
}

// Closes the window, its OpenGL context and the connection to the server, each once; forgets the pointer pictures and the settings kept; safe to call again and when nothing was opened
void X11Window_Close(void)
{
	busyCursor = 0;
	busyCursorOn = NULL;
	busyShown = false;
	busyShownOn = 0;
	desktopKeptOnce = false;
	desktopKeptFor = NULL;
	desktopKept.doubleClickMilliseconds = 0;
	desktopKept.dragThreshold = 0;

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
	dnd = DndState();
	state.open = false;
	state.shown = false;
	state.swaps = 0;
	state.describe[0] = 0;
	firstWaiting = 0;
	countWaiting = 0;
}

// Whether an extension's name is in a list of names (GLX's string is names with a space between): the whole name, not a part of a longer one
bool X11Window_HasExtension(const char *list, const char *name)
{
	if (list == NULL || name == NULL || name[0] == 0)
	{
		return false;
	}

	size_t const length = strlen(name);

	for (const char *at = list; (at = strstr(at, name)) != NULL; at += length)
	{
		bool const startsName = (at == list) || at[-1] == ' ';
		bool const endsName = at[length] == 0 || at[length] == ' ';

		if (startsName && endsName)
		{
			return true;
		}
	}

	return false;
}

// OpenGL 3.3 or later, and the core profile: what the numbers the server gave must say for its context to be taken
bool X11Window_ContextIsEnough(int major, int minor, int profileMask)
{
	bool const version = major > 3 || (major == 3 && minor >= 3);

	return version && (profileMask & kGlContextCoreProfileBit) != 0;
}

// Opens a window of this size with an OpenGL 3.3 core context on it (made current), unmapped when show is false. Refused, with the reason in words, when the server will not give a core 3.3 or later context; there is no older one to fall back on.
bool X11Window_Open(int width, int height, bool show, const char *title)
{
	if (state.open)
	{
		SayWhy("the window is already open");
		return false;
	}

	width = width < kX11LeastWindowSide ? kX11LeastWindowSide : (width > kX11MostWindowSide ? kX11MostWindowSide : width);
	height = height < kX11LeastWindowSide ? kX11LeastWindowSide : (height > kX11MostWindowSide ? kX11MostWindowSide : height);

	// Xlib is told first that more than one thread may call it (the editor's AutoLink worker has a connection of its own: PlatformGL_OpenWorkerContext). It must
	// come before any other Xlib call; a libX11 of 1.8 or later does it by itself, and a second call does nothing.
	XInitThreads();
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

	// GLX 1.3 or later: its framebuffer configurations are what an OpenGL 3.3 core context is made on
	int glxMajor = 0;
	int glxMinor = 0;

	if (!glXQueryVersion(state.display, &glxMajor, &glxMinor) || glxMajor < 1 || (glxMajor == 1 && glxMinor < 3))
	{
		SayWhy("this X server's GLX is older than 1.3, so it has no framebuffer configurations, which an OpenGL 3.3 core context needs");
		X11Window_Close();
		return false;
	}

	int const screen = DefaultScreen(state.display);
	GLXFBConfig const config = ChooseFramebufferConfig(state.display, screen);

	if (config == NULL)
	{
		SayWhy("this X server has no double-buffered RGB framebuffer configuration with a depth buffer");
		X11Window_Close();
		return false;
	}

	state.depthBits = 0;
	state.stencilBits = 0;
	glXGetFBConfigAttrib(state.display, config, GLX_DEPTH_SIZE, &state.depthBits);
	glXGetFBConfigAttrib(state.display, config, GLX_STENCIL_SIZE, &state.stencilBits);

	XVisualInfo *visual = glXGetVisualFromFBConfig(state.display, config);

	if (visual == NULL)
	{
		SayWhy("this X server has no visual for its framebuffer configuration");
		X11Window_Close();
		return false;
	}

	state.colormap = XCreateColormap(state.display, RootWindow(state.display, visual->screen), visual->visual, AllocNone);

	XSetWindowAttributes attributes;
	memset(&attributes, 0, sizeof(attributes));
	attributes.colormap = state.colormap;
	attributes.border_pixel = 0;
	attributes.event_mask = KeyPressMask | KeyReleaseMask | ButtonPressMask | ButtonReleaseMask | PointerMotionMask | EnterWindowMask | LeaveWindowMask | StructureNotifyMask |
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

	memset(&counts, 0, sizeof(counts));
	XStoreName(state.display, state.window, (title != NULL && title[0] != 0) ? title : "AvPx");

	XClassHint classHint;
	char name[] = "avpx";
	char className[] = "AvPx";
	classHint.res_name = name;
	classHint.res_class = className;
	XSetClassHint(state.display, state.window, &classHint);

	// The window manager is told the window takes the keyboard (the input hint of WM_HINTS, ICCCM 4.1.7: the "passive" model), as a window should say. It was not the fault of the 2026-12-15 report (the window
	// manager of WSLg gave a window with no hints the keyboard all the same, as tests/linux/x11_shown_focus_probe.cpp showed), but a window with no hints is one a window manager may treat as taking none.
	XWMHints *const hints = XAllocWMHints();

	if (hints != NULL)
	{
		hints->flags = InputHint | StateHint;
		hints->input = True;
		hints->initial_state = NormalState;
		XSetWMHints(state.display, state.window, hints);
		XFree(hints);
	}

	// The window manager's close is asked of the game, and is not the end of the connection
	state.protocols = XInternAtom(state.display, "WM_PROTOCOLS", False);
	state.closeMessage = XInternAtom(state.display, "WM_DELETE_WINDOW", False);
	XSetWMProtocols(state.display, state.window, &state.closeMessage, 1);

	// The drag and drop protocol's names, and (when the caller asked for it) the window says it takes files
	dnd.aware = XInternAtom(state.display, "XdndAware", False);
	dnd.enter = XInternAtom(state.display, "XdndEnter", False);
	dnd.position = XInternAtom(state.display, "XdndPosition", False);
	dnd.status = XInternAtom(state.display, "XdndStatus", False);
	dnd.leave = XInternAtom(state.display, "XdndLeave", False);
	dnd.drop = XInternAtom(state.display, "XdndDrop", False);
	dnd.finished = XInternAtom(state.display, "XdndFinished", False);
	dnd.selection = XInternAtom(state.display, "XdndSelection", False);
	dnd.actionCopy = XInternAtom(state.display, "XdndActionCopy", False);
	dnd.typeList = XInternAtom(state.display, "XdndTypeList", False);
	dnd.uriList = XInternAtom(state.display, "text/uri-list", False);
	dnd.incr = XInternAtom(state.display, "INCR", False);
	dnd.property = XInternAtom(state.display, "AVPX_DROPPED_FILES", False);

	if (state.acceptDrops)
	{
		long const version = 5;

		XChangeProperty(state.display, state.window, dnd.aware, XA_ATOM, 32, PropModeReplace, (const unsigned char *)&version, 1);
	}

	// A key held down sends its key-down once, not a key-up and a key-down for each repeat (the typed letters still repeat: they come from the key-downs)
	Bool supported = False;
	XkbSetDetectableAutoRepeat(state.display, True, &supported);

	XFree(visual);

	// The context: OpenGL 3.3, core profile (glXCreateContextAttribsARB), or no window. The extension is looked for by name first: a server without it answers a
	// request for the function with a stand-in (libglvnd's), and a stand-in is not something to call.
	const char *glxExtensions = glXQueryExtensionsString(state.display, screen);

	if (!X11Window_HasExtension(glxExtensions, "GLX_ARB_create_context") || !X11Window_HasExtension(glxExtensions, "GLX_ARB_create_context_profile"))
	{
		SayWhy("this X server cannot make an OpenGL core context (GLX_ARB_create_context_profile is missing), and this game needs OpenGL 3.3 core");
		X11Window_Close();
		return false;
	}

	CreateContextAttribsFunction const createContext = reinterpret_cast<CreateContextAttribsFunction>(glXGetProcAddressARB(reinterpret_cast<const GLubyte *>("glXCreateContextAttribsARB")));

	if (createContext == NULL)
	{
		SayWhy("this X server lists GLX_ARB_create_context but gives no glXCreateContextAttribsARB, and this game needs OpenGL 3.3 core");
		X11Window_Close();
		return false;
	}

	int const contextAttributes[] =
	{
		kGlxContextMajorVersion, 3,
		kGlxContextMinorVersion, 3,
		kGlxContextProfileMask, kGlxContextCoreProfileBit,
		None
	};

	// a refusal can come as an error a moment later: a handler of our own sees it, and XSync makes it come now
	contextRequestFailed = false;
	XSetErrorHandler(OnContextXError);
	state.context = createContext(state.display, config, NULL, True, contextAttributes);
	XSync(state.display, False);
	XSetErrorHandler(OnXError);

	if (state.context == NULL || contextRequestFailed)
	{
		if (state.context != NULL)
		{
			glXDestroyContext(state.display, state.context);
			state.context = NULL;
		}

		SayWhy("this X server would not make an OpenGL 3.3 core context for the window, and this game needs one (there is no fallback to an older OpenGL)");
		X11Window_Close();
		return false;
	}

	if (!glXMakeCurrent(state.display, state.window, state.context))
	{
		SayWhy("OpenGL would not use its context on the window");
		X11Window_Close();
		return false;
	}

	// What the server gave. Asked in the two ways: OpenGL 3's own numbers, and the text a person reads. A core context of 3.3 or later is what is wanted.
	{
		GLint major = 0;
		GLint minor = 0;
		GLint profile = 0;

		glGetIntegerv(kGlMajorVersion, &major);
		glGetIntegerv(kGlMinorVersion, &minor);
		glGetIntegerv(kGlContextProfileMask, &profile);
		(void)glGetError();   // an older OpenGL does not know these names and says so; that is not an error of ours

		char version[96];
		char renderer[96];
		char vendor[96];

		CopyDriverText(version, sizeof(version), reinterpret_cast<const char *>(glGetString(GL_VERSION)));
		CopyDriverText(renderer, sizeof(renderer), reinterpret_cast<const char *>(glGetString(GL_RENDERER)));
		CopyDriverText(vendor, sizeof(vendor), reinterpret_cast<const char *>(glGetString(GL_VENDOR)));

		snprintf(state.describe, sizeof(state.describe), "OpenGL %d.%d %s: %s, %s (version string: %s); depth %d bits, stencil %d bits", (int)major, (int)minor, (profile & kGlContextCoreProfileBit) ? "core" : "not core",
			renderer, vendor, version, state.depthBits, state.stencilBits);

		if (!X11Window_ContextIsEnough((int)major, (int)minor, (int)profile))
		{
			char why[200];

			snprintf(why, sizeof(why), "this game needs OpenGL 3.3 core and the server gave %d.%d %s (%s, %s); there is no fallback to an older OpenGL", (int)major, (int)minor,
				(profile & kGlContextCoreProfileBit) ? "core" : "not core", renderer, vendor);
			SayWhy(why);
			X11Window_Close();
			return false;
		}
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

// Switches the taking of dropped files on or off (the editor asks; the game never does)
void X11Window_AcceptDrops(bool accept)
{
	state.acceptDrops = accept;

	if (!state.open)
	{
		return;   // (the window says so when it is opened)
	}

	if (accept)
	{
		long const version = 5;

		XChangeProperty(state.display, state.window, dnd.aware, XA_ATOM, 32, PropModeReplace, (const unsigned char *)&version, 1);
	}
	else
	{
		XDeleteProperty(state.display, state.window, dnd.aware);
		ForgetDrops();
	}

	XFlush(state.display);
}

// Gives the names of a dropped list of files, one to a line, in text; false when none came. why holds the first refusal's words.
bool X11Window_TakeDrop(char *text, size_t room, size_t *bytes, char *why, size_t whyRoom)
{
	if (bytes != NULL)
	{
		*bytes = 0;
	}

	if (!dnd.news || text == NULL || room == 0 || bytes == NULL)
	{
		return false;
	}

	bool const fits = dnd.text.size() + 1 <= room;

	if (fits)
	{
		memcpy(text, dnd.text.data(), dnd.text.size());
		*bytes = dnd.text.size();
		text[dnd.text.size()] = 0;
	}

	if (why != NULL && whyRoom > 0)
	{
		CopyDriverText(why, whyRoom, fits ? dnd.why.c_str() : "a dropped list that does not fit the room given for it");
	}

	dnd.news = false;
	dnd.text.clear();
	dnd.why.clear();
	return true;
}

// Takes the next event for the game's side from the ring, reading X11's own queue first when there is room; false when there is none
bool X11Window_NextEvent(X11Event *event)
{
	if (event == NULL)
	{
		return false;
	}

	DropGaveUpWaiting();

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

// Resizes the window to this size, held between the least and most side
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

// True when the window is open and its context is made
bool PlatformGL_IsReady(void)
{
	return state.open && state.context != NULL;
}

// The context was made with the window, and is current on this thread (X11Window_Open): there is nothing left to make
bool PlatformGL_MakeContext(void)
{
	return PlatformGL_IsReady() && glXGetCurrentContext() == state.context;
}

// What the GL functions share: finding an address by name
namespace
{
	// A GL function's address by its name. The name is letters, digits and underscores, from a renderer that is ours: anything else is no function (NULL).
	// GLX gives the same address for every context of the driver, so the window's context and a worker's ask the same way.
	void *FunctionAddress(const char *name)
	{
		if (name == NULL || name[0] == 0)
		{
			return NULL;
		}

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
}

// The address of a GL function by name, for the window's context; NULL with no window or for a name that is not letters, digits and _
void *PlatformGL_ProcAddress(const char *name)
{
	if (!PlatformGL_IsReady())
	{
		return NULL;
	}

	return FunctionAddress(name);
}

// The window's size in pixels; false when it is not open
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

// The desktop's size in pixels, from the server; false when the window is not open or the size is not one the game can use
bool PlatformGL_DesktopSize(int *width, int *height)
{
	if (!state.open || width == NULL || height == NULL)
	{
		return false;
	}

	int const screen = DefaultScreen(state.display);
	int const wide = DisplayWidth(state.display, screen);
	int const high = DisplayHeight(state.display, screen);

	// what the server says is input: a screen of no size, or one that is too big to be one, is not given
	if (!InRange(wide, 1, kX11MostWindowSide) || !InRange(high, 1, kX11MostWindowSide))
	{
		return false;
	}

	*width = wide;
	*height = high;
	return true;
}

// Clears the window to one colour and shows it (the first frame of the first sub-MVP): views it whole, clears, swaps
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

// Shows the frame: swaps the window's buffers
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

// How many times the buffers were swapped
unsigned long X11Window_Swaps(void)
{
	return state.swaps;
}

// What X11 sent the window, counted by kind
void X11Window_EventCounts(X11EventCounts *out)
{
	if (out != NULL)
	{
		*out = counts;
	}
}

// In words, who has the keyboard focus just now (this window, another one, nobody, or the window the pointer is in); asks the server, so it is for the log every few seconds, not each frame
const char *X11Window_FocusWords(void)
{
	static char words[96];

	if (!state.open || state.display == NULL)
	{
		return "no window";
	}

	Window focus = 0;
	int revertTo = 0;

	XGetInputFocus(state.display, &focus, &revertTo);

	if (focus == state.window)
	{
		return "this window has the keyboard";
	}

	if (focus == None)
	{
		return "nobody has the keyboard (None)";
	}

	if (focus == PointerRoot)
	{
		return "the keyboard is with whichever window the pointer is in (PointerRoot)";
	}

	snprintf(words, sizeof(words), "another window (%lu) has the keyboard", (unsigned long)focus);
	return words;
}

// Says the renderer swaps the buffers itself
void PlatformGL_RendererSwaps(bool yes)
{
	state.rendererSwaps = yes;
}

// Whether the renderer swaps the buffers itself
bool PlatformGL_TheRendererSwaps(void)
{
	return state.rendererSwaps;
}

// One line about the context made, for the log
const char *PlatformGL_Describe(void)
{
	return state.describe;
}

// Why the last try at a window or context did not work
const char *PlatformGL_WhyNot(void)
{
	return X11Window_Why();
}

// Linux has one renderer chosen when the game is built, and the context goes with the window (X11Window_Close), so these three stand in for what Windows needs
bool PlatformGL_Asked(void)
{
	return true;
}

// Linux has one renderer chosen at build time: OpenGL was asked for, always
void PlatformGL_Ask(void)
{
}

// Does nothing: the context goes with the window (X11Window_Close)
void PlatformGL_FreeContext(void)
{
}

// ---- A CONTEXT OF ITS OWN FOR A WORKER THREAD (added 2026-12-20 for the editor's AutoLink; platform_gl.h says what it is for) ----
//
// The worker has a connection of its own to the X server. An Xlib connection is used by one thread here, so the worker's calls never meet the main thread's on
// the same connection. Its X errors go to the program's handler (OnXError, set when the window was opened): they are said, and the program goes on.

// A context for a worker thread: its own connection to the server, a pbuffer surface and a core context
struct PlatformGLWorkerContext
{
	Display *display = NULL;
	GLXPbuffer surface = 0;
	GLXContext context = NULL;
};

// What the worker's context keeps for itself: how it says why it could not be made
namespace
{
	// Writes the words of the reason into the room the caller gave
	void SayWorkerWhy(char *why, size_t whyRoom, const char *words)
	{
		if (why != NULL && whyRoom > 0)
		{
			snprintf(why, whyRoom, "%s", words);
		}
	}

	// A framebuffer configuration for an off-screen surface: true colour, 8 bits to each colour. There is no depth or stencil, because the worker draws into
	// framebuffer objects that have their own. NULL when the server has none.
	GLXFBConfig ChooseWorkerConfig(Display *display, int screen)
	{
		int const wanted[] =
		{
			GLX_DRAWABLE_TYPE, GLX_PBUFFER_BIT,
			GLX_RENDER_TYPE, GLX_RGBA_BIT,
			GLX_RED_SIZE, 8,
			GLX_GREEN_SIZE, 8,
			GLX_BLUE_SIZE, 8,
			None
		};
		int count = 0;
		GLXFBConfig *configs = glXChooseFBConfig(display, screen, wanted, &count);

		if (configs == NULL || count <= 0)
		{
			if (configs != NULL)
			{
				XFree(configs);
			}

			return NULL;
		}

		GLXFBConfig const chosen = configs[0];

		XFree(configs);
		return chosen;
	}
}

// Opens a worker's context: its own connection to the X server, a 1 x 1 surface that is on no screen, a core 3.3 context made current on the calling thread; NULL, with the reason in why, when it cannot
PlatformGLWorkerContext *PlatformGL_OpenWorkerContext(char *why, size_t whyRoom)
{
	SayWorkerWhy(why, whyRoom, "");

	PlatformGLWorkerContext *made = new (std::nothrow) PlatformGLWorkerContext();

	if (made == NULL)
	{
		SayWorkerWhy(why, whyRoom, "no memory for a second OpenGL context");
		return NULL;
	}

	made->display = XOpenDisplay(NULL);

	if (made->display == NULL)
	{
		SayWorkerWhy(why, whyRoom, "no second connection to the X display for a second OpenGL context");
		PlatformGL_CloseWorkerContext(made);
		return NULL;
	}

	int const screen = DefaultScreen(made->display);
	int glxMajor = 0;
	int glxMinor = 0;

	// GLX 1.3 is the first with framebuffer configurations and pbuffers; the core context is asked for as the window's is (X11Window_Open)
	if (!glXQueryVersion(made->display, &glxMajor, &glxMinor) || glxMajor < 1 || (glxMajor == 1 && glxMinor < 3) ||
		!X11Window_HasExtension(glXQueryExtensionsString(made->display, screen), "GLX_ARB_create_context") ||
		!X11Window_HasExtension(glXQueryExtensionsString(made->display, screen), "GLX_ARB_create_context_profile"))
	{
		SayWorkerWhy(why, whyRoom, "this X server cannot make a second OpenGL 3.3 core context (it needs GLX 1.3 and GLX_ARB_create_context_profile)");
		PlatformGL_CloseWorkerContext(made);
		return NULL;
	}

	CreateContextAttribsFunction const createContext = reinterpret_cast<CreateContextAttribsFunction>(FunctionAddress("glXCreateContextAttribsARB"));
	GLXFBConfig const config = ChooseWorkerConfig(made->display, screen);

	if (createContext == NULL || config == NULL)
	{
		SayWorkerWhy(why, whyRoom, "this X server has no off-screen surface (pbuffer) for a second OpenGL context");
		PlatformGL_CloseWorkerContext(made);
		return NULL;
	}

	int const contextAttributes[] =
	{
		kGlxContextMajorVersion, 3,
		kGlxContextMinorVersion, 3,
		kGlxContextProfileMask, kGlxContextCoreProfileBit,
		None
	};

	// shares nothing (NULL): the worker's programs, buffers and pictures are its own
	made->context = createContext(made->display, config, NULL, True, contextAttributes);
	XSync(made->display, False);

	int const surfaceAttributes[] = { GLX_PBUFFER_WIDTH, 1, GLX_PBUFFER_HEIGHT, 1, None };

	if (made->context != NULL)
	{
		made->surface = glXCreatePbuffer(made->display, config, surfaceAttributes);
		XSync(made->display, False);
	}

	if (made->context == NULL || made->surface == 0 || !glXMakeContextCurrent(made->display, made->surface, made->surface, made->context))
	{
		SayWorkerWhy(why, whyRoom, "this X server would not make a second OpenGL 3.3 core context with an off-screen surface, or not make it current on this thread");
		PlatformGL_CloseWorkerContext(made);
		return NULL;
	}

	// What the server gave, checked as the window's is: 3.3 core or later, or it is not used. (A refusal that came as an X error has left nothing current, and
	// asks of no context answer 0, so it is caught here too.)
	typedef void (*GetIntegerFunction)(GLenum, GLint *);
	GetIntegerFunction const getInteger = reinterpret_cast<GetIntegerFunction>(FunctionAddress("glGetIntegerv"));
	GLint major = 0;
	GLint minor = 0;
	GLint profile = 0;

	if (getInteger != NULL && glXGetCurrentContext() == made->context)
	{
		getInteger(kGlMajorVersion, &major);
		getInteger(kGlMinorVersion, &minor);
		getInteger(kGlContextProfileMask, &profile);
	}

	if (!X11Window_ContextIsEnough((int)major, (int)minor, (int)profile))
	{
		char words[160];

		snprintf(words, sizeof(words), "the second OpenGL context is %d.%d %s, and the worker needs 3.3 core", (int)major, (int)minor, (profile & kGlContextCoreProfileBit) ? "core" : "not core");
		SayWorkerWhy(why, whyRoom, words);
		PlatformGL_CloseWorkerContext(made);
		return NULL;
	}

	return made;
}

// Lets a worker's context, its surface and its connection go; does nothing for NULL
void PlatformGL_CloseWorkerContext(PlatformGLWorkerContext *context)
{
	if (context == NULL)
	{
		return;
	}

	if (context->display != NULL)
	{
		// Nothing of it current any more, then the context, the surface and the connection go, in that order
		if (context->context != NULL && glXGetCurrentContext() == context->context)
		{
			glXMakeContextCurrent(context->display, None, None, NULL);
		}

		if (context->context != NULL)
		{
			glXDestroyContext(context->display, context->context);
		}

		if (context->surface != 0)
		{
			glXDestroyPbuffer(context->display, context->surface);
		}

		XCloseDisplay(context->display);
	}

	delete context;
}

// A GL function's address for a worker's context, found the same way as for the window's
void *PlatformGL_WorkerProcAddress(const char *name)
{
	return FunctionAddress(name);
}

// ---- THE POINTER'S GRAB (added 2026-12-15 for the AvP port: the mouse look of the Linux game; platform_x11.h says what it is for) ----

// The pointer grab and the blank cursor it uses
namespace
{
	// The cursor that shows nothing, made once for the connection it was made on (a window opened again is a new connection: the old number means nothing there)
	Cursor blankCursor = 0;
	// The connection the blank cursor was made on
	Display *blankCursorOn = NULL;

	// Whether the pointer is grabbed
	bool pointerGrabbed = false;
	// The connection the grab was made on
	Display *pointerGrabbedOn = NULL;
}

// Whether the pointer is grabbed by this window now (a closed connection took its grab with it)
bool X11Pointer_IsGrabbed(void)
{
	return pointerGrabbed && state.open && state.display != NULL && state.display == pointerGrabbedOn;
}

// Takes the pointer for the window with a blank cursor, so the mouse look is not stopped at the window's edge; true when it is held
bool X11Pointer_Grab(void)
{
	if (X11Pointer_IsGrabbed())
	{
		return true;
	}

	pointerGrabbed = false;

	// A window that is not on a screen (a run with no screen, a test) has nothing to grab: the pointer is never taken for it
	if (!state.open || state.display == NULL || state.window == 0 || !state.shown)
	{
		return false;
	}

	if (blankCursor == 0 || blankCursorOn != state.display)
	{
		static char const noBits[1] = { 0 };
		Pixmap const empty = XCreateBitmapFromData(state.display, state.window, noBits, 1, 1);

		if (empty == 0)
		{
			return false;
		}

		XColor black;
		memset(&black, 0, sizeof(black));
		blankCursor = XCreatePixmapCursor(state.display, empty, empty, &black, &black, 0, 0);
		blankCursorOn = state.display;
		XFreePixmap(state.display, empty);

		if (blankCursor == 0)
		{
			return false;
		}
	}

	// Confined to the window, so a flick of the hand cannot leave it before the game puts the pointer back; events go to the window as they always did
	int const result = XGrabPointer(state.display, state.window, True, ButtonPressMask | ButtonReleaseMask | PointerMotionMask, GrabModeAsync, GrabModeAsync, state.window, blankCursor,
		CurrentTime);

	if (result != GrabSuccess)
	{
		return false;
	}

	pointerGrabbed = true;
	pointerGrabbedOn = state.display;
	XFlush(state.display);
	return true;
}

// Gives the pointer back
void X11Pointer_Release(void)
{
	// A connection already closed took its grab with it
	if (pointerGrabbed && state.open && state.display != NULL && state.display == pointerGrabbedOn)
	{
		XUngrabPointer(state.display, CurrentTime);
		XFlush(state.display);
	}

	pointerGrabbed = false;
}

// Puts the pointer in the middle of the window and says where; false when it is not grabbed
bool X11Pointer_WarpToCentre(int *x, int *y)
{
	if (!X11Pointer_IsGrabbed() || state.width < 1 || state.height < 1)
	{
		return false;
	}

	int const centreX = state.width / 2;
	int const centreY = state.height / 2;

	XWarpPointer(state.display, None, state.window, 0, 0, 0, 0, centreX, centreY);
	XFlush(state.display);

	if (x != NULL)
	{
		*x = centreX;
	}

	if (y != NULL)
	{
		*y = centreY;
	}

	return true;
}

// ---- THE WINDOW'S POINTER PICTURE AND THE DESKTOP'S DOUBLE-CLICK TIME (added 2026-12-20 for the AvP port, for the Linux editor: platform_x11.h says what they are for) ----

// Shows the busy (watch) pointer over the window, or the normal one; false with no window
bool X11Window_SetBusyPointer(bool busy)
{
	if (!state.open || state.display == NULL || state.window == 0)
	{
		busyShown = false;
		return false;
	}

	// Asked every frame, done when it changes (and again for a window that is a new one)
	if (busy == busyShown && state.window == busyShownOn)
	{
		return true;
	}

	if (busy)
	{
		if (busyCursor == 0 || busyCursorOn != state.display)
		{
			busyCursor = XCreateFontCursor(state.display, XC_watch);
			busyCursorOn = state.display;
		}

		if (busyCursor == 0)
		{
			return false;
		}

		XDefineCursor(state.display, state.window, busyCursor); pointerChanges++;   // counted where it is done, one line with the call
	}
	else
	{
		XUndefineCursor(state.display, state.window); pointerChanges++;
	}

	XFlush(state.display);
	busyShown = busy;
	busyShownOn = state.window;
	return true;
}

// Reads the desktop's settings (XSETTINGS) from any bytes: every read is checked against what is left, at most kX11SettingsMostCount settings; gives the double-click time and drag distance, or all zeros and false when it is not whole and well formed
bool X11Settings_Parse(const unsigned char *data, unsigned long size, X11DesktopSettings *out)
{
	// What the XSETTINGS specification says (freedesktop's xsettings-spec): byte order (0 least significant first, 1 most), 3 unused, serial, number of settings; each setting: type (0 whole number, 1 text,
	// 2 colour), 1 unused, name's length (16 bits), the name padded to 4, the setting's serial, then the value (4 bytes, or a length and its text padded to 4, or 4 times 16 bits). Every read is checked against
	// what is left before it is made, and the one number that is a length is checked against the limits and the bytes left.
	struct Reader
	{
		const unsigned char *bytes;
		unsigned long size, at;
		bool msb, bad;

		bool Has(unsigned long n) { if (bad || n > size - at) { bad = true; return false; } return true; }
		unsigned int U8() { if (!Has(1)) { return 0; } return bytes[at++]; }
		unsigned int U16() { if (!Has(2)) { return 0; } unsigned int v = msb ? (bytes[at] << 8 | bytes[at + 1]) : (bytes[at + 1] << 8 | bytes[at]); at += 2; return v; }
		unsigned long U32()
		{
			if (!Has(4)) { return 0; }
			unsigned long v = msb ? ((unsigned long)bytes[at] << 24 | (unsigned long)bytes[at + 1] << 16 | (unsigned long)bytes[at + 2] << 8 | bytes[at + 3])
				: ((unsigned long)bytes[at + 3] << 24 | (unsigned long)bytes[at + 2] << 16 | (unsigned long)bytes[at + 1] << 8 | bytes[at]);
			at += 4;
			return v & 0xffffffffUL;
		}
		void Skip(unsigned long n) { if (Has(n)) { at += n; } }
	};

	X11DesktopSettings got = { 0, 0 };

	if (out != NULL)
	{
		out->doubleClickMilliseconds = 0;
		out->dragThreshold = 0;
	}

	if (data == NULL || out == NULL || size < 12 || size > (unsigned long)kX11SettingsMost)
	{
		return false;
	}

	Reader r = { data, size, 0, false, false };
	unsigned int const order = r.U8();

	if (order > 1)
	{
		return false;
	}

	r.msb = order == 1;
	r.Skip(3);
	r.U32();   // the serial

	unsigned long const count = r.U32();

	if (r.bad || count > (unsigned long)kX11SettingsMostCount)
	{
		return false;
	}

	for (unsigned long i = 0; i < count && !r.bad; i++)
	{
		unsigned int const type = r.U8();

		r.Skip(1);

		unsigned int const nameLength = r.U16();
		unsigned long const nameAt = r.at;

		r.Skip(nameLength);
		r.Skip((4 - nameLength % 4) % 4);
		r.U32();   // this setting's serial

		if (type == 0)
		{
			unsigned long const raw = r.U32();
			long const value = (long)(int)(unsigned int)raw;   // a signed 32-bit number
			int *into = NULL;
			long most = 0;

			if (!r.bad && nameLength == 19 && memcmp(data + nameAt, "Net/DoubleClickTime", 19) == 0) { into = &got.doubleClickMilliseconds; most = 100000; }
			else if (!r.bad && nameLength == 20 && memcmp(data + nameAt, "Net/DndDragThreshold", 20) == 0) { into = &got.dragThreshold; most = 1000; }

			if (into != NULL && value >= 1 && value <= most)
			{
				*into = (int)value;
			}
		}
		else if (type == 1)
		{
			unsigned long const length = r.U32();

			if (length > (unsigned long)kX11SettingsMost)
			{
				r.bad = true;
			}
			else
			{
				r.Skip(length);
				r.Skip((4 - length % 4) % 4);
			}
		}
		else if (type == 2)
		{
			r.Skip(8);
		}
		else
		{
			r.bad = true;
		}
	}

	if (r.bad)
	{
		return false;
	}

	*out = got;
	return true;
}

// The desktop's settings, asked of the server (at most once in two seconds, the answer kept); zeros with no window or none kept
void X11Window_DesktopSettings(X11DesktopSettings *out)
{
	out->doubleClickMilliseconds = 0;
	out->dragThreshold = 0;

	if (!state.open || state.display == NULL)
	{
		desktopKeptOnce = false;
		return;
	}

	timespec now;

	clock_gettime(CLOCK_MONOTONIC, &now);

	if (desktopKeptOnce && desktopKeptFor == state.display && now.tv_sec - desktopKeptAt.tv_sec < 2)
	{
		*out = desktopKept;
		return;
	}

	desktopKept.doubleClickMilliseconds = 0;
	desktopKept.dragThreshold = 0;
	desktopKeptOnce = true;
	desktopKeptFor = state.display;
	desktopKeptAt = now;

	char selection[40];

	snprintf(selection, sizeof(selection), "_XSETTINGS_S%d", DefaultScreen(state.display));

	Atom const selectionAtom = XInternAtom(state.display, selection, True);
	Atom const propertyAtom = XInternAtom(state.display, "_XSETTINGS_SETTINGS", True);

	if (selectionAtom == None || propertyAtom == None)
	{
		return;
	}

	Window const holder = XGetSelectionOwner(state.display, selectionAtom);

	if (holder == None)
	{
		return;
	}

	// at most kX11SettingsMost bytes are asked for (in 32-bit units); one byte more and the property is too long: it is not read at all
	Atom type = None;
	int format = 0;
	unsigned long items = 0, after = 0;
	unsigned char *bytes = NULL;

	if (XGetWindowProperty(state.display, holder, propertyAtom, 0, kX11SettingsMost / 4, False, propertyAtom, &type, &format, &items, &after, &bytes) == Success && bytes != NULL)
	{
		if (type == propertyAtom && format == 8 && after == 0 && items <= (unsigned long)kX11SettingsMost)
		{
			X11Settings_Parse(bytes, items, &desktopKept);
		}

		XFree(bytes);
	}

	*out = desktopKept;
}

// How many times the busy pointer was really changed on the server, for tests
unsigned long X11Window_PointerChanges(void)
{
	return pointerChanges;
}

// The double-click time from the server's resource database, or 0
int X11Window_MultiClickMilliseconds(void)
{
	if (!state.open || state.display == NULL)
	{
		return 0;
	}

	return X11Window_ParseMultiClick(XGetDefault(state.display, "openinteng", "multiClickTime"));
}

// Reads a double-click time from the resource text: only a short plain number is taken (the database is the server's, so the text is not trusted)
int X11Window_ParseMultiClick(const char *text)
{
	// the resource database is the server's (anyone who can set a property on the root window can put anything in it): only a short plain number is taken
	if (text == NULL || text[0] == '\0')
	{
		return 0;
	}

	int value = 0;
	int digits = 0;

	for (const char *c = text; *c != '\0'; c++)
	{
		if (*c < '0' || *c > '9' || ++digits > 6)
		{
			return 0;
		}

		value = value * 10 + (*c - '0');
	}

	return value;
}
