// platform_window_x11_game.cpp: the game's side of its window on Linux. Written 2026-12-15 for the AvP port (GL sub-MVP 1).
//
// On Windows win_proj.cpp makes the window and its message procedure, and win_func.cpp pumps the messages. Here the window is made by
// platform_window_x11.cpp (X11 and GLX, which know nothing of the game), and this file gives the game the names it asks of the window layer, and turns what
// happened to the window into what the game reads: the mouse's movement and wheel, the window being in front or not, the window being closed. The keyboard
// and the mouse's buttons go to platform_input_x11.cpp.
//
// It stands in for posix/platform_window_posix.cpp (the window of the headless game, which has none) when the build is made with AVP_WINDOW_X11: the two
// are never in one build.
//
// WHAT THE GAME SEES. hWndMain is the window's number (not 0 while it is open). bActive is false while the window has not got the keyboard, as on Windows,
// and the message pump then waits (CheckForWindowsMessages) until it has, or the window is closed, or a network game is on that goes on behind another
// window. bRunning goes false when the window is closed, which is how the game's main loop ends. xPosRelative and yPosRelative are how far the mouse moved
// since the game last read them, mouseMoved says it moved, and MouseWheelStatus is 1 or -1 for a turn of the wheel in this frame's messages.
//
// THE MOUSE. X11 says where the pointer is, not how far it moved, so the movement is the difference of two positions in the window, taken while the window
// has the keyboard and the pointer is inside it. The pointer is not grabbed, hidden or moved: it stays the player's. The mouse look at the edge of the window
// stops there: MOUSE-LOOK NEEDS A GRAB LATER. (Grabbing it, as a game that plays with the mouse does, is a step of its own: XGrabPointer, a blank cursor and XWarpPointer are all libX11.)

#include "3dc.h"
#include "os_header.h"

#include "ConfigFile.h"

#include "console.h"
#include "hudson.h"
#include "iofocus.h"
#include "logstring.h"
#include "networking.h"
#include "platform_gl.h"
#include "platform_time.h"
#include "platform_x11.h"
#include "render_tripwire.h"
#include "utilities.h"
#include "vdb.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

extern void KeyboardEntryQueue_Add(char c);   // menus.cpp: a letter typed in a menu's text box
extern void IngameKeyboardInput_ClearBuffer(void);   // platform_input_x11.cpp: every key let go

HWND hWndMain = NULL;           // the window, while there is one
bool bActive = true;            // the window has the keyboard
bool bRunning = true;           // cleared when the window is closed (or by whoever ends the run)
int16_t MouseWheelStatus = 0;
long xPosRelative = 0;
long yPosRelative = 0;
bool mouseMoved = false;
int inpcalls = 0;

namespace
{
	// Where the pointer was at the last motion in this window, when it is known: movement is the difference of two positions that are both in the window
	bool pointerKnown = false;
	int pointerX = 0;
	int pointerY = 0;

	// The most the mouse is taken to move between two events: a pointer that jumps (a window moved under it, a hostile event) can't turn the player round
	// many times in one frame
	int const kMostMovePerEvent = 2000;

	long AddHeld(long total, int step)
	{
		long const most = 1000000;   // what a frame's movement adds up to, never more
		long const sum = total + step;
		return sum > most ? most : (sum < -most ? -most : sum);
	}

	void OnMotion(int x, int y)
	{
		if (!bActive)
		{
			// The mouse is read only while this window is in front (win_proj.cpp says why)
			pointerKnown = false;
			return;
		}

		if (pointerKnown)
		{
			int dx = x - pointerX;
			int dy = y - pointerY;

			dx = dx > kMostMovePerEvent ? kMostMovePerEvent : (dx < -kMostMovePerEvent ? -kMostMovePerEvent : dx);
			dy = dy > kMostMovePerEvent ? kMostMovePerEvent : (dy < -kMostMovePerEvent ? -kMostMovePerEvent : dy);

			if (dx != 0 || dy != 0)
			{
				xPosRelative = AddHeld(xPosRelative, dx);
				yPosRelative = AddHeld(yPosRelative, dy);
				mouseMoved = true;
			}
		}

		pointerKnown = true;
		pointerX = x;
		pointerY = y;
	}

	void OnCharacter(unsigned int letter, unsigned int keyCode)
	{
		// The key under Esc opens and closes the console (console_key.h), so it never types: the letter it would give (` or ' or ^, by layout) is left out, as
		// win_proj.cpp leaves it out. Its place is the Linux key number 41, and X11's code is 8 more.
		if (keyCode == 41 + 8)
		{
			return;
		}

		if (IOFOCUS_Get() & IOFOCUS_NEWCONSOLE)
		{
			Con_AddTypedChar((char)letter);
			return;
		}

		KeyboardEntryQueue_Add((char)letter);
	}

	// The most events taken in one pass of the pump. A window that is sent events faster than they are taken (by another program on the same X server: it
	// is input from outside) would otherwise hold the game in this loop for ever. The rest waits for the next frame, which is no loss: a frame is a sixtieth
	// of a second, and a person makes a few dozen events in it.
	int const kMostEventsInAPass = 2048;

	void TakeTheEvents(void)
	{
		X11Event event;

		for (int taken = 0; taken < kMostEventsInAPass && X11Window_NextEvent(&event); taken++)
		{
			switch (event.kind)
			{
				case kX11Key:
					X11Input_Key(event.code, event.down);
					break;

				case kX11Character:
					OnCharacter(event.code, (unsigned int)event.x);
					break;

				case kX11Button:
					if (event.code == 4 || event.code == 5)
					{
						// The wheel: a turn is said once, in this frame's messages (the pump clears it at its start)
						if (event.down)
						{
							MouseWheelStatus = event.code == 4 ? 1 : -1;
						}
					}
					else
					{
						X11Input_Button(event.code, event.down);
					}

					break;

				case kX11Motion:
					OnMotion(event.x, event.y);
					break;

				case kX11PointerLeft:
					pointerKnown = false;
					break;

				case kX11Focus:
					// The game stops while it has not the keyboard, and a test run mostly has not (win_proj.cpp, WM_ACTIVATEAPP)
					bActive = event.down ? true : HudsonRunIsOn;
					pointerKnown = false;
					IngameKeyboardInput_ClearBuffer();
					break;

				case kX11Resized:
					// The game's own size is the game's to choose (ChangeWindowsSize); the window's is kept by the window file, for the picture's viewport
					break;

				case kX11CloseAsked:
					bRunning = false;
					break;
			}
		}
	}
}

// The size the player chose, from the settings file ([VideoMode] Width and Height: the same keys, and the same 800 x 600 when there are none, that every renderer
// reads, so the window is the size the picture will be). The window is made before the renderer starts, so the renderer has not yet written the size into
// ScreenDescriptorBlock, which is why it is read from the file here. The file is input from outside: a size no window can be (under 64 or over 16384 either way)
// is not used, and False says so.
static bool SizeFromSettings(int *width, int *height)
{
	int const wide = Config_GetInt("[VideoMode]", "Width", 800);
	int const high = Config_GetInt("[VideoMode]", "Height", 600);

	if (wide < kX11LeastWindowSide || high < kX11LeastWindowSide || wide > kX11MostWindowSide || high > kX11MostWindowSide)
	{
		return false;
	}

	*width = wide;
	*height = high;
	return true;
}

// Whether a window that cannot be made (no X server, no OpenGL 3.3 core) ends the game. It does, always, except in the test of this file, which looks at the refusal
bool X11WindowFailureStopsTheGame = true;

bool InitialiseWindowsSystem(HINSTANCE, int, int)
{
	// The size the player chose in the settings; failing that the size of the picture the game has already chosen (a renderer that started first), failing
	// that the smallest the game ever had
	int width = 0;
	int height = 0;

	if (!SizeFromSettings(&width, &height))
	{
		width = (int)ScreenDescriptorBlock.SDB_Width;
		height = (int)ScreenDescriptorBlock.SDB_Height;

		if (width < kX11LeastWindowSide || height < kX11LeastWindowSide || width > kX11MostWindowSide || height > kX11MostWindowSide)
		{
			width = 640;
			height = 480;
		}
	}

	// A run with no screen (-renderheadless) keeps its window, for the messages a program gets, and never shows it (win_proj.cpp)
	char const *title = GetWindowTitle();

	// A person who runs the game on a screen can keep the window off it with AVPX_WINDOW_HIDDEN=1 (the game then runs as it would with the window shown, which a test wants). Only "1" counts.
	char const *hiddenAsked = getenv("AVPX_WINDOW_HIDDEN");
	bool const hidden = Headless || (hiddenAsked != NULL && hiddenAsked[0] == '1' && hiddenAsked[1] == 0);

	if (!X11Window_Open(width, height, !hidden, title))
	{
		fprintf(stderr, "The window could not be made: %s\n", X11Window_Why());
		hWndMain = NULL;

		// The Linux game draws with OpenGL 3.3 core in this window and has nothing to run without it, and no older OpenGL to fall back to: it stops here, plainly,
		// and not on a first draw with no window to draw in. (A test of this file turns the stop off, to look at the refusal itself.)
		if (X11WindowFailureStopsTheGame)
		{
			fprintf(stderr, "The game stops here: it needs a window with OpenGL 3.3 core.\n");
			exit(1);
		}

		return false;
	}

	hWndMain = reinterpret_cast<HWND>(static_cast<uintptr_t>(X11Window_Id()));

	// Said on the error output (the game's log may not be there yet at this point of the start): whoever runs the game sees that the window is open
	fprintf(stderr, "[window] X11 window %lu opened, %d x %d, %s, title \"%s\"\n", X11Window_Id(), width, height, hidden ? "not shown (hidden)" : "shown",
		title != NULL ? title : "");
	fprintf(stderr, "[window] %s\n", PlatformGL_Describe());
	bActive = true;
	bRunning = true;
	return true;
}

void ChangeWindowsSize(uint32_t width, uint32_t height)
{
	// A run with no screen never sizes its window (win_proj.cpp)
	if (Headless)
	{
		return;
	}

	// A size that is not one a window can be is held to the nearest that is (platform_x11.h)
	int const w = width > (uint32_t)kX11MostWindowSide ? kX11MostWindowSide : (int)width;
	int const h = height > (uint32_t)kX11MostWindowSide ? kX11MostWindowSide : (int)height;

	X11Window_Resize(w, h);
}

void InitialiseRawInput()
{
	// Windows asks for the mouse's raw input here; X11 sends its motion events to the window already
}

// defined below, with the pump
namespace { void SayTheInput(const char *when); }

BOOL ExitWindowsSystem(void)
{
	if (X11Window_IsOpen())
	{
		SayTheInput("at the end");
		fprintf(stderr, "[window] X11 window closed after %lu swaps of the buffers\n", X11Window_Swaps());
	}

	X11Window_Close();
	hWndMain = NULL;
	return TRUE;
}

namespace
{
	// What X11 sent this window, by kind, and what of it reached the game: one line, for the log, so that a person who reports "my keys did nothing" gives the answer to the first question without
	// being asked (did X send them at all?). Said every 300 passes of the pump and when the window closes.
	void SayTheInput(const char *when)
	{
		X11EventCounts c;
		unsigned long keysDown = 0, keysLeftOut = 0, buttonsDown = 0;

		X11Window_EventCounts(&c);
		X11Input_Counts(&keysDown, &keysLeftOut, &buttonsDown);

		char line[640];

		snprintf(line, sizeof(line), "input (%s): X11 sent this window %lu events: key down %lu, key up %lu, button down %lu, button up %lu, motion %lu, focus in %lu, focus out %lu, pointer in %lu, pointer out %lu, mapped %lu, "
			"exposed %lu, configured %lu, messages %lu, other %lu; it asked for the keyboard %lu times; of the key downs %lu reached a key of the game's and %lu had none, %lu button downs reached a button; the game's own flag bActive is %s; %s",
			when, c.total, c.keyPress, c.keyRelease, c.buttonPress, c.buttonRelease, c.motion, c.focusIn, c.focusOut, c.enter, c.leave, c.map, c.expose, c.configure, c.clientMessage, c.other + c.unmap + c.destroy, c.focusAsked,
			keysDown, keysLeftOut, buttonsDown, bActive ? "true" : "false", X11Window_FocusWords());
		LogString(line);
		fprintf(stderr, "[window] %s\n", line);
	}

	unsigned long passesOfThePump = 0;
}

void CheckForWindowsMessages(void)
{
	MouseWheelStatus = 0;
	passesOfThePump++;

	if (passesOfThePump % 300 == 0)
	{
		SayTheInput("so far");
	}

	do
	{
		TakeTheEvents();

		// If the window has not the keyboard, the game stops here until it has (win_func.cpp), except in a network game, which goes on behind another window
		if (!bActive && bRunning && !Net_GameGoesOnWhileInactive())
		{
			ResetFrameCounter();
			Platform_Sleep(10);
		}
	}
	while (!bActive && bRunning && !Net_GameGoesOnWhileInactive());

	// GL sub-MVP 1: until the renderer swaps the buffers itself, each pass of the message pump clears the window to one colour and shows it
	if (!PlatformGL_TheRendererSwaps())
	{
		PlatformGL_ClearAndSwap();
	}
}
