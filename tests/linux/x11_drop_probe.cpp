// x11_drop_probe.cpp: tries the window's files-dropped-on-it (X11's XDND protocol) against a real X server, and the list reader on its own. Written 2026-12-20 for the AvP port.
//
//   bash tests/linux/run-x11-tests.sh        (needs DISPLAY; with none it says so and runs nothing)
//
// It links platform_drop_uri.h and platform_window_x11.cpp, opens the window UNMAPPED (nothing of it reaches any screen), and from a second connection acts as the
// program a file is dragged from: it sends XdndEnter, XdndPosition and XdndDrop to the window, answers the window's request for the list, and reads the window's
// XdndStatus and XdndFinished. Each case says what the editor's side would be given (X11Window_TakeDrop):
//   - the list reader: a plain name, a name with %-escapes, localhost, a list with comments and empty lines and CRLF ends; and every hostile name (another computer's host,
//     http:, no slash, %00, %0A, a broken escape, a backslash, a query, a fragment, a name longer than the longest, too many lines, a list too long) refused;
//   - the protocol: the window says nothing and takes nothing until it is asked to (a program that never asked is never given a file); a drag that offers files is accepted and
//     its list taken; one that offers only text is refused; a drop from a window that never sent XdndEnter, or from another than the one that did, is ignored; the list sent in
//     pieces (INCR) and the list longer than allowed are refused in words; a source that never answers is let go after a few seconds; a second drop while the first has not
//     been taken is refused and the first is kept; and what was taken leaves nothing behind on the window (its property is deleted).
// Prints "N ok, M failed".

#include "platform_drop_uri.h"
#include "platform_x11.h"

#include <X11/Xatom.h>
#include <X11/Xlib.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include <string>
#include <vector>

static int passed = 0;
static int failed = 0;

static void Check(const char *name, bool held, const char *detail = "")
{
	if (held)
	{
		passed++;
	}
	else
	{
		failed++;
		printf("FAILED: %s %s\n", name, detail);
	}
}

// ---- the list reader on its own

static std::string Join(const std::vector<std::string> &names)
{
	std::string joined;

	for (size_t i = 0; i < names.size(); i++)
	{
		joined += names[i] + "|";
	}

	return joined;
}

static void ReaderCase(const char *name, const std::string &list, const std::string &wantNames, const char *wantWhyPart)
{
	std::vector<std::string> names;
	std::string why;
	bool const whole = DropUri_Parse(list.data(), list.size(), &names, &why);
	std::string const got = whole ? Join(names) : std::string("(refused whole)");
	std::string const detail = "got [" + got + "] why [" + why + "]";

	Check(name, got == wantNames, detail.c_str());
	Check((std::string(name) + " (the words)").c_str(), (wantWhyPart[0] == 0) ? why.empty() : why.find(wantWhyPart) != std::string::npos, detail.c_str());
}

static void TestReader()
{
	ReaderCase("a plain name", "file:///tmp/a.png\r\n", "/tmp/a.png|", "");
	ReaderCase("a name with escapes", "file:///tmp/a%20b%2Fc.png\r\n", "/tmp/a b/c.png|", "");
	ReaderCase("localhost is this computer", "file://localhost/tmp/a.png\n", "/tmp/a.png|", "");
	ReaderCase("LOCALHOST in capitals", "FILE://LocalHost/tmp/a.png\n", "/tmp/a.png|", "");
	ReaderCase("file:/ with one slash (RFC 8089)", "file:/tmp/a.png\n", "/tmp/a.png|", "");
	ReaderCase("comments, empty lines, CRLF and no end", "# a comment\r\n\r\nfile:///tmp/a.png\r\n\nfile:///tmp/b.png", "/tmp/a.png|/tmp/b.png|", "");
	ReaderCase("lower-case hex", "file:///tmp/%e2%82%ac.png\n", "/tmp/\xe2\x82\xac.png|", "");
	ReaderCase("UTF-8 two, three and four bytes through escapes", "file:///tmp/%C3%A9%E2%82%AC%F0%9F%98%80.png\n", "/tmp/\xC3\xA9\xE2\x82\xAC\xF0\x9F\x98\x80.png|", "");
	ReaderCase("UTF-8 written raw", "file:///tmp/caf\xC3\xA9.png\n", "/tmp/caf\xC3\xA9.png|", "");
	ReaderCase("overlong slash C0 AF", "file:///tmp/..%C0%AF.png\n", "|", "UTF-8");
	ReaderCase("overlong C0 80", "file:///tmp/%C0%80\n", "|", "UTF-8");
	ReaderCase("overlong E0 80 AF", "file:///tmp/%E0%80%AF\n", "|", "UTF-8");
	ReaderCase("overlong F0 80 80 AF", "file:///tmp/%F0%80%80%AF\n", "|", "UTF-8");
	ReaderCase("a surrogate ED A0 80", "file:///tmp/%ED%A0%80\n", "|", "UTF-8");
	ReaderCase("above U+10FFFF F4 90 80 80", "file:///tmp/%F4%90%80%80\n", "|", "UTF-8");
	ReaderCase("F5 and FF", "file:///tmp/%F5%80%80%80%FF\n", "|", "UTF-8");
	ReaderCase("a stray continuation byte", "file:///tmp/a%80b\n", "|", "UTF-8");
	ReaderCase("a letter cut short at the end", "file:///tmp/a%E2%82\n", "|", "UTF-8");
	ReaderCase("a letter cut short by ASCII", "file:///tmp/%C3(\n", "|", "UTF-8");
	ReaderCase("another computer", "file://server/share/a.png\n", "|", "another computer");
	ReaderCase("an address that is not a file", "http://example.com/a.png\n", "|", "not a file on this computer");
	ReaderCase("no scheme", "/tmp/a.png\n", "|", "not a file on this computer");
	ReaderCase("no slash after file:", "file:tmp/a.png\n", "|", "full path");
	ReaderCase("a %00", "file:///tmp/a%00.png\n", "|", "control character");
	ReaderCase("a %0A (a new line)", "file:///tmp/a%0Ab.png\n", "|", "control character");
	ReaderCase("a %7F", "file:///tmp/a%7Fb.png\n", "|", "control character");
	ReaderCase("a %5C (a backslash)", "file:///tmp/a%5Cb.png\n", "|", "control character");
	ReaderCase("a raw backslash", "file:///tmp/a\\b.png\n", "|", "control character");
	ReaderCase("a broken escape", "file:///tmp/a%zz.png\n", "|", "broken");
	ReaderCase("an escape cut short", "file:///tmp/a%4\n", "|", "broken");
	ReaderCase("a query", "file:///tmp/a.png?x=1\n", "|", "query");
	ReaderCase("a fragment", "file:///tmp/a.png#top\n", "|", "query");
	ReaderCase("one refused among good ones keeps their places", "file:///tmp/a.png\nfile://server/b.png\nfile:///tmp/c.png\n", "/tmp/a.png||/tmp/c.png|", "another computer");

	std::string const longest = "file:///" + std::string(kDropMostNameBytes - 1, 'a');
	std::string const tooLong = "file:///" + std::string(kDropMostNameBytes, 'a');

	ReaderCase("a name as long as allowed", longest + "\n", "/" + std::string(kDropMostNameBytes - 1, 'a') + "|", "");
	ReaderCase("a name one longer", tooLong + "\n", "|", "longer than the longest");
	std::string escaped = "file:///";

	for (size_t i = 0; i < kDropMostNameBytes; i++)
	{
		escaped += "%61";   // an "a" each: the length counted is that of what they say, 4097 with the first slash
	}

	ReaderCase("a name made long by escapes is counted after them", escaped + "\n", "|", "longer than the longest");

	std::string many;

	for (size_t i = 0; i <= kDropMostLines; i++)
	{
		many += "file:///tmp/a\n";
	}

	ReaderCase("too many lines", many, "(refused whole)", "too many");

	std::string const huge(kDropMostListBytes + 1, 'x');

	ReaderCase("a list too long", huge, "(refused whole)", "too long");
	ReaderCase("a list of nothing", "", "", "");
	ReaderCase("only comments", "# one\n# two\n", "", "");

	std::vector<std::string> names;
	std::string why;

	Check("a missing list is refused", !DropUri_Parse(NULL, 0, &names, &why));
}

// ---- the protocol, with a second connection acting as the program the file is dragged from

namespace
{
	Display *src = NULL;
	Window srcWindow = 0;
	Window targetWindow = 0;
	Atom aware, enter, position, status, leave, dropMessage, finished, selection, actionCopy, uriList, textPlain, incr, dropProp;

	std::string offered;        // what the source gives when asked for the list
	bool answerWithIncr = false;
	bool neverAnswer = false;
	int statusAccept = -1;      // the window's last XdndStatus: 1 accepted, 0 not, -1 none came
	int finishedTook = -1;      // the window's XdndFinished: 1 took the files, 0 did not, -1 none came
	int requests = 0;           // how many times the window asked for the list
	int deletes = 0;            // how many times the window deleted the list's property (the source watches for it: that is the signal that starts an INCR transfer)

	void Now(timespec *t)
	{
		clock_gettime(CLOCK_MONOTONIC, t);
	}

	double Since(const timespec &t)
	{
		timespec now;

		Now(&now);
		return (double)(now.tv_sec - t.tv_sec) + (double)(now.tv_nsec - t.tv_nsec) / 1e9;
	}

	void Send(Window to, Atom kind, long a, long b, long c, long d, long e)
	{
		XEvent message;

		memset(&message, 0, sizeof(message));
		message.xclient.type = ClientMessage;
		message.xclient.display = src;
		message.xclient.window = to;
		message.xclient.message_type = kind;
		message.xclient.format = 32;
		message.xclient.data.l[0] = a;
		message.xclient.data.l[1] = b;
		message.xclient.data.l[2] = c;
		message.xclient.data.l[3] = d;
		message.xclient.data.l[4] = e;
		XSendEvent(src, to, False, NoEventMask, &message);
		XFlush(src);
	}

	// What the source hears: the window's XdndStatus and XdndFinished, and its request for the list
	void SourceHears(void)
	{
		while (XPending(src) > 0)
		{
			XEvent event;

			XNextEvent(src, &event);

			if (event.type == ClientMessage && event.xclient.message_type == status)
			{
				statusAccept = (int)(event.xclient.data.l[1] & 1);
			}
			else if (event.type == ClientMessage && event.xclient.message_type == finished)
			{
				finishedTook = (int)(event.xclient.data.l[1] & 1);
			}
			else if (event.type == PropertyNotify && event.xproperty.state == PropertyDelete && event.xproperty.window == targetWindow && event.xproperty.atom == dropProp)
			{
				deletes++;
			}
			else if (event.type == SelectionRequest)
			{
				XSelectionRequestEvent const &ask = event.xselectionrequest;
				XSelectionEvent answer;

				requests++;

				if (neverAnswer)
				{
					continue;
				}

				memset(&answer, 0, sizeof(answer));
				answer.type = SelectionNotify;
				answer.display = src;
				answer.requestor = ask.requestor;
				answer.selection = ask.selection;
				answer.target = ask.target;
				answer.time = ask.time;
				answer.property = None;

				if (ask.target == uriList)
				{
					if (answerWithIncr)
					{
						long const size = 100;

						XChangeProperty(src, ask.requestor, ask.property, incr, 32, PropModeReplace, (const unsigned char *)&size, 1);
					}
					else
					{
						XChangeProperty(src, ask.requestor, ask.property, uriList, 8, PropModeReplace, (const unsigned char *)offered.data(), (int)offered.size());
					}

					answer.property = ask.property;
				}

				XSendEvent(src, ask.requestor, False, NoEventMask, (XEvent *)&answer);
				XFlush(src);
			}
		}
	}

	// Lets both sides run for up to `seconds`, or until `done` says so
	void Run(double seconds, bool (*done)(void))
	{
		timespec start;

		Now(&start);

		while (Since(start) < seconds)
		{
			X11Event event;

			while (X11Window_NextEvent(&event))
			{
			}

			SourceHears();

			if (done != NULL && done())
			{
				break;
			}

			usleep(2000);
		}
	}

	bool FinishedCame(void)
	{
		return finishedTook != -1;
	}

	void Reset(void)
	{
		statusAccept = -1;
		finishedTook = -1;
		requests = 0;
		deletes = 0;
		answerWithIncr = false;
		neverAnswer = false;
	}

	void Enter(Window from, Atom offers)
	{
		Send(targetWindow, enter, (long)from, (5L << 24), (long)offers, 0, 0);
	}

	void Position(Window from)
	{
		Send(targetWindow, position, (long)from, 0, (10L << 16) | 10L, 0, (long)actionCopy);
	}

	void Drop(Window from)
	{
		Send(targetWindow, dropMessage, (long)from, 0, 0, 0, 0);
	}

	// A whole drag: enter, position, drop, and the window's answer. Returns after the window's XdndFinished (or the time)
	void Drag(const std::string &list, Atom offers = 0)
	{
		Reset();
		offered = list;
		Enter(srcWindow, offers ? offers : uriList);
		Position(srcWindow);
		Run(0.3, NULL);
		Drop(srcWindow);
		Run(3.0, FinishedCame);
	}

	struct Taken
	{
		bool any;
		std::string text;
		std::string why;
		size_t bytes;
	};

	Taken Take(void)
	{
		static char text[kDropMostListBytes + kDropMostLines + 8];
		char why[200];
		Taken taken;

		taken.bytes = 0;
		taken.any = X11Window_TakeDrop(text, sizeof(text), &taken.bytes, why, sizeof(why));
		taken.text = taken.any ? std::string(text, taken.bytes) : std::string();
		taken.why = taken.any ? why : "";
		return taken;
	}

	bool WindowHasNoDropProperty(void)
	{
		Atom type = None;
		int format = 0;
		unsigned long count = 0, after = 0;
		unsigned char *data = NULL;

		Atom const property = XInternAtom(src, "AVPX_DROPPED_FILES", False);

		XGetWindowProperty(src, targetWindow, property, 0, 16, False, AnyPropertyType, &type, &format, &count, &after, &data);

		if (data != NULL)
		{
			XFree(data);
		}

		return type == None;
	}

	bool WindowSaysItTakesFiles(void)
	{
		Atom type = None;
		int format = 0;
		unsigned long count = 0, after = 0;
		unsigned char *data = NULL;
		bool says = false;

		XGetWindowProperty(src, targetWindow, aware, 0, 1, False, AnyPropertyType, &type, &format, &count, &after, &data);
		says = data != NULL && type == XA_ATOM && format == 32 && count == 1 && ((long *)data)[0] == 5;

		if (data != NULL)
		{
			XFree(data);
		}

		return says;
	}
}

static void TestProtocol()
{
	// THE WINDOW SAYS NOTHING AND TAKES NOTHING UNTIL IT IS ASKED TO
	Check("a window not asked says nothing of taking files", !WindowSaysItTakesFiles());
	Drag("file:///tmp/a.png\r\n");
	Check("not asked: no answer to the position", statusAccept == -1);
	Check("not asked: no request for the list", requests == 0);
	Check("not asked: nothing taken", !Take().any);

	X11Window_AcceptDrops(true);
	XSync(src, False);
	Run(0.1, NULL);
	Check("asked: the window says it takes files (XdndAware 5)", WindowSaysItTakesFiles());

	// A DRAG OF ONE FILE
	Drag("file:///tmp/a.png\r\n");
	Check("one file: the position was accepted", statusAccept == 1);
	Check("one file: the list was asked for once", requests == 1);
	Check("one file: the source was told it was taken", finishedTook == 1);

	Taken taken = Take();

	Check("one file: its plain name", taken.any && taken.text == "/tmp/a.png\n", taken.text.c_str());
	Check("one file: no refusal words", taken.any && taken.why.empty(), taken.why.c_str());
	Check("one file: taken only once", !Take().any);
	Check("one file: nothing left of it on the window", WindowHasNoDropProperty());
	Check("one file: the window deleted the property once it had read it (the control for the INCR row below)", deletes >= 1);

	// escapes, and several files
	Drag("file:///tmp/a%20b.png\r\nfile:///tmp/c.wav\r\n");
	taken = Take();
	Check("escapes and two files", taken.any && taken.text == "/tmp/a b.png\n/tmp/c.wav\n", taken.text.c_str());

	// a name that is refused leaves an empty place, and the others stay
	Drag("file://elsewhere/x.png\r\nfile:///tmp/ok.png\r\n");
	taken = Take();
	Check("a refused name leaves an empty place", taken.any && taken.text == "\n/tmp/ok.png\n", taken.text.c_str());
	Check("a refused name says why", taken.any && taken.why.find("another computer") != std::string::npos, taken.why.c_str());

	// the hostile names, through the protocol
	Drag("file:///tmp/a%00b.png\r\n");
	taken = Take();
	Check("a %00 through the protocol: one empty place", taken.any && taken.text == "\n", taken.text.c_str());
	Check("every name refused: the source is told it was not taken", finishedTook == 0);
	Check("and the editor still gets the words", taken.any && taken.why.find("control character") != std::string::npos, taken.why.c_str());

	// A DRAG THAT OFFERS ONLY TEXT
	Drag("hello", textPlain);
	Check("text only: the position was refused", statusAccept == 0);
	Check("text only: the list was never asked for", requests == 0);
	Check("text only: the source was told it was not taken", finishedTook == 0);
	Check("text only: nothing taken", !Take().any);

	// A DRAG THAT SPEAKS AN OLD VERSION OF THE PROTOCOL (below 3: not followed)
	Reset();
	offered = "file:///tmp/old.png\r\n";
	Send(targetWindow, enter, (long)srcWindow, (2L << 24), (long)uriList, 0, 0);
	Position(srcWindow);
	Drop(srcWindow);
	Run(0.5, NULL);
	Check("version 2: not answered, not asked for the list, nothing taken", statusAccept == -1 && requests == 0 && finishedTook == -1 && !Take().any);

	// A DROP WITH NO ENTER, AND ONE FROM ANOTHER WINDOW
	Reset();
	Drop(srcWindow);
	Run(0.4, NULL);
	Check("a drop with no enter before it is ignored", requests == 0 && finishedTook == -1 && !Take().any);

	Reset();
	offered = "file:///tmp/spoof.png\r\n";

	Window const other = XCreateSimpleWindow(src, DefaultRootWindow(src), 0, 0, 10, 10, 0, 0, 0);

	Enter(srcWindow, uriList);
	Position(other);
	Drop(other);
	Run(0.4, NULL);
	Check("a position and a drop from another window than the enter's are ignored", requests == 0 && !Take().any);
	Send(targetWindow, leave, (long)srcWindow, 0, 0, 0, 0);
	Run(0.1, NULL);
	XDestroyWindow(src, other);

	// THE LIST IN PIECES (INCR)
	Reset();
	offered = "file:///tmp/a.png\r\n";
	answerWithIncr = true;
	Enter(srcWindow, uriList);
	Position(srcWindow);
	Run(0.2, NULL);
	Drop(srcWindow);
	Run(3.0, FinishedCame);
	taken = Take();
	Check("a list in pieces: refused in words", taken.any && taken.bytes == 0 && taken.why.find("in pieces") != std::string::npos, taken.why.c_str());
	Check("a list in pieces: the source was told it was not taken", finishedTook == 0);
	Check("a list in pieces: the window never deleted the property (that would start the transfer it refuses)", deletes == 0);

	// A LIST THAT IS TOO LONG
	std::string big;

	while (big.size() <= kDropMostListBytes)
	{
		big += "file:///tmp/aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\r\n";
	}

	Drag(big);
	taken = Take();
	Check("a list too long: refused in words", taken.any && taken.bytes == 0 && taken.why.find("too long") != std::string::npos, taken.why.c_str());
	Check("a list too long: nothing left on the window", WindowHasNoDropProperty());

	// TOO MANY NAMES
	std::string many;

	for (size_t i = 0; i <= kDropMostLines; i++)
	{
		many += "file:///a\n";
	}

	Drag(many);
	taken = Take();
	Check("too many names: refused in words", taken.any && taken.bytes == 0 && taken.why.find("too many") != std::string::npos, taken.why.c_str());

	// A SECOND DROP BEFORE THE FIRST IS TAKEN
	Drag("file:///tmp/first.png\r\n");
	Check("the first of two drops is taken in", finishedTook == 1);
	Drag("file:///tmp/second.png\r\n");
	Check("the second, with the first not yet taken, is refused", finishedTook == 0 && requests == 0);
	taken = Take();
	Check("the first is kept", taken.any && taken.text == "/tmp/first.png\n", taken.text.c_str());
	Check("then there is nothing more", !Take().any);

	// A SOURCE THAT NEVER ANSWERS IS LET GO
	Reset();
	offered = "file:///tmp/a.png\r\n";
	neverAnswer = true;
	Enter(srcWindow, uriList);
	Position(srcWindow);
	Run(0.2, NULL);
	Drop(srcWindow);
	Run(7.0, FinishedCame);
	Check("a source that never answers: asked once", requests == 1);
	Check("a source that never answers: let go and told it was not taken", finishedTook == 0);
	taken = Take();
	Check("a source that never answers: said in words", taken.any && taken.bytes == 0 && taken.why.find("did not give") != std::string::npos, taken.why.c_str());

	// A DRAG AFTER THAT WORKS AS BEFORE
	Drag("file:///tmp/again.png\r\n");
	taken = Take();
	Check("after all that, a plain drop is taken", taken.any && taken.text == "/tmp/again.png\n", taken.text.c_str());

	// TAKEN BACK
	X11Window_AcceptDrops(false);
	XSync(src, False);
	Check("asked no more: the window no longer says it takes files", !WindowSaysItTakesFiles());
	Drag("file:///tmp/a.png\r\n");
	Check("asked no more: nothing is answered or taken", statusAccept == -1 && requests == 0 && !Take().any);
}

int main()
{
	TestReader();

	if (getenv("DISPLAY") == NULL)
	{
		printf("x11_drop_probe: no DISPLAY, the protocol rows are not run\n");
		printf("%d ok, %d failed\n", passed, failed);
		return failed == 0 ? 0 : 1;
	}

	if (!X11Window_Open(320, 240, false, "AvPx drop probe"))
	{
		printf("x11_drop_probe: the window could not be opened: %s\n", X11Window_Why());
		printf("%d ok, %d failed (the protocol rows not run)\n", passed, failed + 1);
		return 1;
	}

	src = XOpenDisplay(NULL);

	if (src == NULL)
	{
		printf("x11_drop_probe: a second connection could not be made\n");
		return 1;
	}

	targetWindow = (Window)X11Window_Id();
	srcWindow = XCreateSimpleWindow(src, DefaultRootWindow(src), 0, 0, 10, 10, 0, 0, 0);
	aware = XInternAtom(src, "XdndAware", False);
	enter = XInternAtom(src, "XdndEnter", False);
	position = XInternAtom(src, "XdndPosition", False);
	status = XInternAtom(src, "XdndStatus", False);
	leave = XInternAtom(src, "XdndLeave", False);
	dropMessage = XInternAtom(src, "XdndDrop", False);
	finished = XInternAtom(src, "XdndFinished", False);
	selection = XInternAtom(src, "XdndSelection", False);
	actionCopy = XInternAtom(src, "XdndActionCopy", False);
	uriList = XInternAtom(src, "text/uri-list", False);
	textPlain = XInternAtom(src, "text/plain", False);
	incr = XInternAtom(src, "INCR", False);
	dropProp = XInternAtom(src, "AVPX_DROPPED_FILES", False);
	XSetSelectionOwner(src, selection, srcWindow, CurrentTime);
	XSelectInput(src, targetWindow, PropertyChangeMask);   // to see the window delete the list's property
	XSync(src, False);

	TestProtocol();

	XDestroyWindow(src, srcWindow);
	XCloseDisplay(src);
	X11Window_Close();
	printf("%d ok, %d failed\n", passed, failed);
	return failed == 0 ? 0 : 1;
}
