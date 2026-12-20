// x11_pointer_probe.cpp: tries X11Window_SetBusyPointer and X11Window_MultiClickMilliseconds (avpx/platform/linux/platform_window_x11.cpp) on a REAL X11 window that is never shown. Written 2026-12-20
// for the AvP port (the Linux editor's busy pointer and the desktop's double-click time). Needs DISPLAY and GLX (the window is the game's, with its OpenGL context); it prints "N ok, M failed".
//
// WHAT IT TRIES: with no window the busy pointer is refused and the double-click time is 0; on the open window the busy pointer is given, asked for again (nothing to do, still true), taken away, taken away
// again, given again, with no X error counted by the window's own handler; the double-click time is 0 or a number of at most 6 digits whatever the server's database holds; after the window is closed both are
// refused again. What the server DRAWS for the pointer cannot be read back from a window that is not on a screen: that is seen by a person at a shown window, or by a program that reads the screen.
// Build: g++ -std=gnu++17 -I avpx/platform/linux -I avpx/platform/shared tests/linux/x11_pointer_probe.cpp avpx/platform/linux/platform_window_x11.cpp -lX11 -lGL -o x11_pointer_probe
#include "platform_gl.h"
#include "platform_x11.h"

#include <stdio.h>
#include <string.h>

#include <string>
#include <vector>

#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <unistd.h>

static int checksRun = 0, checksFailed = 0;

static void Check(bool holds, const char *what)
{
	checksRun++;

	if (!holds)
	{
		checksFailed++;
	}

	printf("  %s %s\n", holds ? "ok" : "FAILED", what);
}

// ---- the desktop's settings (XSETTINGS) as a property another program wrote: made here byte by byte, in either byte order, and broken
typedef std::vector<unsigned char> Blob;

static void Put16(Blob *b, unsigned v, bool msb) { if (msb) { b->push_back((unsigned char)(v >> 8)); b->push_back((unsigned char)v); } else { b->push_back((unsigned char)v); b->push_back((unsigned char)(v >> 8)); } }
static void Put32(Blob *b, unsigned long v, bool msb) { Put16(b, (unsigned)((v >> (msb ? 16 : 0)) & 0xffff), msb); Put16(b, (unsigned)((v >> (msb ? 0 : 16)) & 0xffff), msb); }
static void Pad(Blob *b) { while (b->size() % 4) { b->push_back(0); } }
static void Header(Blob *b, bool msb, unsigned long count) { b->push_back(msb ? 1 : 0); b->push_back(0); b->push_back(0); b->push_back(0); Put32(b, 7, msb); Put32(b, count, msb); }
static void Name(Blob *b, const char *name, unsigned type, bool msb)
{
	b->push_back((unsigned char)type); b->push_back(0); Put16(b, (unsigned)strlen(name), msb);
	b->insert(b->end(), name, name + strlen(name)); Pad(b); Put32(b, 1, msb);
}
static void Int(Blob *b, const char *name, long value, bool msb) { Name(b, name, 0, msb); Put32(b, (unsigned long)value & 0xffffffffUL, msb); }
static void Text(Blob *b, const char *name, const char *text, bool msb) { Name(b, name, 1, msb); Put32(b, strlen(text), msb); b->insert(b->end(), text, text + strlen(text)); Pad(b); }
static void Colour(Blob *b, const char *name, bool msb) { Name(b, name, 2, msb); for (int i = 0; i < 4; i++) { Put16(b, 0x8000, msb); } }

static Blob Whole(bool msb, long click, long drag)
{
	Blob b;

	Header(&b, msb, 5);
	Text(&b, "Net/ThemeName", "Adwaita", msb);
	Int(&b, "Net/DoubleClickTime", click, msb);
	Colour(&b, "Gtk/Colour", msb);
	Int(&b, "Net/DoubleClickTimeX", 123, msb);   // a name that only begins like one asked for
	Int(&b, "Net/DndDragThreshold", drag, msb);
	return b;
}

static void SettingsChecks()
{
	for (int order = 0; order < 2; order++)
	{
		X11DesktopSettings got = { 99, 99 };
		Blob const whole = Whole(order == 1, 400, 8);

		Check(X11Settings_Parse(whole.data(), whole.size(), &got) && got.doubleClickMilliseconds == 400 && got.dragThreshold == 8, order ? "most significant byte first: the two settings are read" : "least significant byte first: the two settings are read");

		// cut short at every length: never read past the end, never a half answer
		bool allRefused = true, allZero = true;

		for (size_t cut = 0; cut < whole.size(); cut++)
		{
			Blob const part(whole.begin(), whole.begin() + (long)cut);
			X11DesktopSettings gotPart = { 99, 99 };

			allRefused = allRefused && !X11Settings_Parse(part.data(), part.size(), &gotPart);
			allZero = allZero && gotPart.doubleClickMilliseconds == 0 && gotPart.dragThreshold == 0;
		}

		Check(allRefused && allZero, order ? "cut short at every length (BE): refused, all zeros" : "cut short at every length (LE): refused, all zeros");
	}

	X11DesktopSettings got = { 0, 0 };
	Blob b = Whole(false, 400, 8);

	b[8] = 0xff; b[9] = 0xff; b[10] = 0xff; b[11] = 0xff;
	Check(!X11Settings_Parse(b.data(), b.size(), &got) && got.doubleClickMilliseconds == 0, "4 billion settings claimed: refused");
	b = Whole(false, 400, 8); b[8] = 9;
	Check(!X11Settings_Parse(b.data(), b.size(), &got), "more settings claimed than there are: refused");
	b = Whole(false, 400, 8); b[12 + 2] = 0xff; b[12 + 3] = 0xff;
	Check(!X11Settings_Parse(b.data(), b.size(), &got), "a name 65535 long: refused");
	b = Whole(false, 400, 8); b[0] = 2;
	Check(!X11Settings_Parse(b.data(), b.size(), &got), "a byte order that is neither: refused");
	b = Whole(false, 400, 8); b[12] = 7;
	Check(!X11Settings_Parse(b.data(), b.size(), &got), "a type of setting that does not exist: refused");
	{
		Blob s;

		Header(&s, false, 1);
		Name(&s, "Net/ThemeName", 1, false);
		Put32(&s, 0xffffffffUL, false);
		Check(!X11Settings_Parse(s.data(), s.size(), &got), "a text 4 billion long: refused");
	}
	{
		Blob s;

		Header(&s, false, 1);
		Name(&s, "Net/ThemeName", 1, false);
		Put32(&s, 70000, false);
		Check(!X11Settings_Parse(s.data(), s.size(), &got), "a text longer than anything the property may be: refused");
	}
	{
		Blob big(70000, 0);

		Check(!X11Settings_Parse(big.data(), big.size(), &got) && !X11Settings_Parse(NULL, 100, &got) && !X11Settings_Parse(big.data(), 0, &got), "over 65536 bytes, no bytes, and nothing: refused");
	}
	for (long bad : { 0L, -5L, 100001L, 0x7fffffffL, -2147483647L - 1 })
	{
		Blob s = Whole(false, bad, 8);

		Check(X11Settings_Parse(s.data(), s.size(), &got) && got.doubleClickMilliseconds == 0 && got.dragThreshold == 8, "a double-click time out of 1 to 100000 is 0, the rest still read");
	}
	// the same setting twice: the last one in range wins, and a later one out of range keeps the earlier good value
	{
		Blob twice;

		Header(&twice, false, 4);
		Int(&twice, "Net/DoubleClickTime", 300, false);
		Int(&twice, "Net/DoubleClickTime", 450, false);
		Int(&twice, "Net/DndDragThreshold", 5, false);
		Int(&twice, "Net/DndDragThreshold", 7, false);
		Check(X11Settings_Parse(twice.data(), twice.size(), &got) && got.doubleClickMilliseconds == 450 && got.dragThreshold == 7, "the same setting twice, both in range: the last one wins");

		Blob outside;

		Header(&outside, true, 4);
		Int(&outside, "Net/DoubleClickTime", 300, true);
		Int(&outside, "Net/DoubleClickTime", 0, true);
		Int(&outside, "Net/DndDragThreshold", 5, true);
		Int(&outside, "Net/DndDragThreshold", -3, true);
		Check(X11Settings_Parse(outside.data(), outside.size(), &got) && got.doubleClickMilliseconds == 300 && got.dragThreshold == 5, "a later copy out of range keeps the earlier good value");
	}
	for (long bad : { 0L, -1L, 1001L, 0x7fffffffL })
	{
		Blob s = Whole(true, 400, bad);

		Check(X11Settings_Parse(s.data(), s.size(), &got) && got.doubleClickMilliseconds == 400 && got.dragThreshold == 0, "a drag distance out of 1 to 1000 is 0, the rest still read");
	}
}

int main()
{
	SettingsChecks();

	// the reading of the server's words, with words no server of ours gives
	Check(X11Window_ParseMultiClick("400") == 400 && X11Window_ParseMultiClick("1") == 1 && X11Window_ParseMultiClick("999999") == 999999, "plain numbers of 1 to 6 digits are themselves");
	Check(X11Window_ParseMultiClick(NULL) == 0 && X11Window_ParseMultiClick("") == 0, "nothing is 0");
	Check(X11Window_ParseMultiClick("4000000") == 0 && X11Window_ParseMultiClick("99999999999999999999") == 0, "seven digits or more is 0 (no overflow)");
	Check(X11Window_ParseMultiClick("-5") == 0 && X11Window_ParseMultiClick("40 0") == 0 && X11Window_ParseMultiClick("400ms") == 0 && X11Window_ParseMultiClick(" 400") == 0 && X11Window_ParseMultiClick("4e2") == 0 && X11Window_ParseMultiClick("0x190") == 0, "anything but plain digits is 0");

	Check(!X11Window_SetBusyPointer(true) && X11Window_MultiClickMilliseconds() == 0, "with no window: the busy pointer is refused and there is no double-click time");

	if (!X11Window_Open(320, 200, false, "x11_pointer_probe"))
	{
		printf("  FAILED the window could not be opened: %s\n", X11Window_Why());
		return 1;
	}

	// the server is told once for each change and never for a repeat: counted by the window's own counter (what the server draws cannot be read back from a window that is not shown)
	unsigned long const before = X11Window_PointerChanges();

	Check(X11Window_SetBusyPointer(true) && X11Window_PointerChanges() == before + 1, "the busy pointer is given (the server was told once)");
	Check(X11Window_SetBusyPointer(true) && X11Window_PointerChanges() == before + 1, "asked for again: nothing to do, still true, the server not told again");
	Check(X11Window_SetBusyPointer(false) && X11Window_PointerChanges() == before + 2, "taken away (the server was told once more)");
	Check(X11Window_SetBusyPointer(false) && X11Window_PointerChanges() == before + 2, "taken away again: nothing to do, still true, the server not told again");
	Check(X11Window_SetBusyPointer(true) && X11Window_SetBusyPointer(false) && X11Window_PointerChanges() == before + 4, "given again, taken away again (two more)");

	int const click = X11Window_MultiClickMilliseconds();

	Check(click >= 0 && click <= 999999, "the double-click time is 0 (none set) or a number of at most 6 digits");
	printf("  (the server's double-click time here: %d)\n", click);

	// THE WHOLE WAY, with a settings holder of this probe's own (a second connection holds the selection and the property, as a desktop's settings manager does): only when nobody owns the selection (a
	// real desktop's manager is never taken over). The window reads it (the answer is kept two seconds, so each step waits that long), refuses a property longer than it may be, and finds none once the holder is gone.
	{
		Display *second = XOpenDisplay(NULL);
		char name[40];

		snprintf(name, sizeof(name), "_XSETTINGS_S%d", second ? DefaultScreen(second) : 0);

		Atom const selection = second ? XInternAtom(second, name, False) : None;
		Atom const property = second ? XInternAtom(second, "_XSETTINGS_SETTINGS", False) : None;

		if (second == NULL || XGetSelectionOwner(second, selection) != None)
		{
			printf("  (not tried: no second connection, or the desktop has its own settings manager, which is not taken over)\n");
		}
		else
		{
			Window const holder = XCreateSimpleWindow(second, DefaultRootWindow(second), 0, 0, 1, 1, 0, 0, 0);
			Blob const whole = Whole(false, 350, 6);
			X11DesktopSettings at = { 99, 99 };

			XSetSelectionOwner(second, selection, holder, CurrentTime);
			XChangeProperty(second, holder, property, property, 8, PropModeReplace, whole.data(), (int)whole.size());
			XSync(second, False);
			sleep(3);   // the earlier ask (above) is kept for two seconds
			X11Window_DesktopSettings(&at);
			Check(at.doubleClickMilliseconds == 350 && at.dragThreshold == 6, "a desktop that keeps settings: the window reads them from the server (350 ms, 6 pixels)");

			// A WINDOW OPENED AGAIN is not served the answer kept for the one before (the kept answer is two seconds old at most, and a new connection may have the old one's address): ask, close, open, change the
			// property, ask AT ONCE: the new value
			X11Window_Close();
			Check(X11Window_Open(320, 200, false, "x11_pointer_probe settings again"), "the window is opened again");

			Blob const changed = Whole(false, 420, 9);

			XChangeProperty(second, holder, property, property, 8, PropModeReplace, changed.data(), (int)changed.size());
			XSync(second, False);
			X11Window_DesktopSettings(&at);
			Check(at.doubleClickMilliseconds == 420 && at.dragThreshold == 9, "a window opened again, at once, reads the desktop's new settings (420 ms, 9 pixels), not the answer kept for the window before");

			Blob big = whole;   // a whole, good settings blob with 70000 bytes behind it: the part inside the limit is good, and the property as a whole is too long

			big.resize(big.size() + 70000, 0);
			XChangeProperty(second, holder, property, property, 8, PropModeReplace, big.data(), (int)big.size());
			XSync(second, False);
			sleep(3);
			X11Window_DesktopSettings(&at);
			Check(at.doubleClickMilliseconds == 0 && at.dragThreshold == 0, "a property over 65536 bytes is not read at all: none");

			XChangeProperty(second, holder, property, XA_STRING, 8, PropModeReplace, whole.data(), (int)whole.size());
			XSync(second, False);
			sleep(3);
			X11Window_DesktopSettings(&at);
			Check(at.doubleClickMilliseconds == 0 && at.dragThreshold == 0, "a property of another type than the settings': none");

			XDestroyWindow(second, holder);
			XSync(second, False);
			sleep(3);
			X11Window_DesktopSettings(&at);
			Check(at.doubleClickMilliseconds == 0 && at.dragThreshold == 0, "the holder gone: none, and no crash");
		}

		if (second != NULL)
		{
			XCloseDisplay(second);
		}
	}

	X11DesktopSettings desk = { 99, 99 };

	X11Window_DesktopSettings(&desk);
	Check(desk.doubleClickMilliseconds >= 0 && desk.doubleClickMilliseconds <= 100000 && desk.dragThreshold >= 0 && desk.dragThreshold <= 1000, "what the server's desktop says is 0 or within the parser's limits");
	printf("  (the desktop's double-click time and drag distance here: %d and %d)\n", desk.doubleClickMilliseconds, desk.dragThreshold);

	// A WINDOW OPENED AGAIN in the same program is given the pointer again, and the server is told (nothing kept from the window before: its connection and its first window may have the same address and number)
	X11Window_SetBusyPointer(true);   // closed while busy: what a window kept from before would say "given already" about
	X11Window_Close();
	Check(X11Window_Open(320, 200, false, "x11_pointer_probe again"), "the window is opened again");

	unsigned long const beforeAgain = X11Window_PointerChanges();

	Check(X11Window_SetBusyPointer(true) && X11Window_PointerChanges() == beforeAgain + 1, "the busy pointer is given to the window opened again (the server was told)");
	Check(X11Window_SetBusyPointer(false) && X11Window_PointerChanges() == beforeAgain + 2, "and taken away");
	X11Window_Close();
	X11Window_DesktopSettings(&desk);
	Check(desk.doubleClickMilliseconds == 0 && desk.dragThreshold == 0, "with the window closed there are none");
	Check(!X11Window_SetBusyPointer(true) && X11Window_MultiClickMilliseconds() == 0, "after the window is closed both are refused again");

	printf("%d ok, %d failed\n", checksRun - checksFailed, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
