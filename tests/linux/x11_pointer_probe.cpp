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

int main()
{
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

	// A WINDOW OPENED AGAIN in the same program is given the pointer again, and the server is told (nothing kept from the window before: its connection and its first window may have the same address and number)
	X11Window_SetBusyPointer(true);   // closed while busy: what a window kept from before would say "given already" about
	X11Window_Close();
	Check(X11Window_Open(320, 200, false, "x11_pointer_probe again"), "the window is opened again");

	unsigned long const beforeAgain = X11Window_PointerChanges();

	Check(X11Window_SetBusyPointer(true) && X11Window_PointerChanges() == beforeAgain + 1, "the busy pointer is given to the window opened again (the server was told)");
	Check(X11Window_SetBusyPointer(false) && X11Window_PointerChanges() == beforeAgain + 2, "and taken away");
	X11Window_Close();
	Check(!X11Window_SetBusyPointer(true) && X11Window_MultiClickMilliseconds() == 0, "after the window is closed both are refused again");

	printf("%d ok, %d failed\n", checksRun - checksFailed, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
