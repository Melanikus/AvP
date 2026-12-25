// platform_input_x11.cpp: the keyboard and the mouse's buttons and movement of the game on Linux, from X11's events. Written 2026-12-15 for the AvP port
// (GL sub-MVP 1).
//
// On Windows avpx/platform/windows/di_func.cpp keeps what the keyboard and the mouse are doing in the arrays and numbers below, and the game reads them. This file gives the
// same names with the same meaning, filled from the window's events (platform_window_x11_game.cpp passes them on) instead of Windows' messages. It stands in
// for avpx/platform/linux/platform_input_headless.cpp, which answers "no key, no mouse" for a game with no window, when the build is made with AVP_WINDOW_X11.
//
// KEYBOARD INPUT is the game's array of keys that are down this frame; DebouncedKeyboardInput has a key only in the frame it went down. Both are made in
// DirectReadKeyboard, once a frame, from what the events said since, as di_func.cpp does it (the frame before's keys kept for the difference, F8 not
// counting as "any key"). Left Shift and Esc together are Esc, as on Windows (changed 2026-12-18 for the AvP port: they switched on a console that was
// never shown, and the menus and the player's controls then took no keys).
//
// THE KEYS BY PLACE. A key is found by where it is on the keyboard, the Linux key number (X11's code minus 8), and not by what its layout calls it: the way
// DirectInput's scan codes named keys in 1999, so a key is the same key on every layout. The table below is for a keyboard as a US one is labelled, and it
// is the same for a US, a UK or an ABNT2 keyboard in the places they share. The key under Esc is KEY_GRAVE, the console's key (console_key.h).
//
// WHAT COMES FROM OUTSIDE IS NOT TRUSTED. A key code from X11 is looked up only if it is in the table's range (X11Input_GameKeyOfKeyCode), a button only if it
// is 1 to 9, and nothing indexes the game's arrays but a key the table gave.
//
// NOT HERE: gamepads and joysticks (none is looked for: GotJoystick and GotXPad stay 0), and the mouse grab and centring (platform_window_x11_game.cpp says
// why the pointer is left alone).

#include "3dc.h"
#include "os_header.h"

#include "inline.h"
#include "input.h"
#include "io.h"
#include "platform.h"
#include "platform_x11.h"
#include "window_slot.h"

#include <string.h>

extern int16_t MouseWheelStatus;   // platform_window_x11_game.cpp: this frame's turn of the wheel
extern unsigned char KeyboardInput[];   // io.cpp: the keys that are down this frame
extern bool GotAnyKey;                  // io.cpp: any key is down this frame. THE GAME'S OWN FLAG: avpx/platform/windows/di_func.cpp sets it on Windows, and the intro screens (intro.cpp) and the intro film (PlayFMV) skip on it. A private
                                        // copy of it here, which this file had until 2026-12-15, left the game's flag false for good on Linux: no key skipped an intro, and a person at a shown window could press nothing there.
extern unsigned char KeyboardInput[];   // io.cpp: the keys that are down this frame

// ---- What the game reads
bool DebouncedGotAnyKey = false;
// The keys that went down this frame, each only on the frame it went down
unsigned char DebouncedKeyboardInput[MAX_NUMBER_OF_INPUT_KEYS] = {};

// Whether the mouse gave anything this frame
bool GotMouse = false;
// Where the mouse is across, as the game counts it: the movements added up
int MouseX = 0;
// Where the mouse is down, as the game counts it
int MouseY = 0;
// How fast the mouse moved across this frame
int MouseVelX = 0;
// How fast the mouse moved down this frame
int MouseVelY = 0;

// Whether a joystick was found: never, none is looked for
int GotJoystick = 0;
// Whether the joystick is on: never
int JoystickEnabled = 0;
// Whether a game pad was found: never, none is looked for
BOOL GotXPad = FALSE;
// The right stick across: always at rest
int xPadLookX = 0;
// The right stick up: always at rest
int xPadLookY = 0;
// The left stick across: always at rest
int xPadMoveX = 0;
// The left stick up: always at rest
int xPadMoveY = 0;

// How far the mouse moved across since last read (platform_window_x11_game.cpp adds to it)
extern long xPosRelative;
// How far the mouse moved down since last read
extern long yPosRelative;
// Whether the mouse moved since last read
extern bool mouseMoved;

// What the key reading keeps for itself: the keys held, last frame's keys and the table of keys by place
namespace
{
	// The keys that are down, by the game's key number, as the events said; and last frame's, and whether any was down then
	unsigned char heldDown[MAX_NUMBER_OF_INPUT_KEYS] = {};
	// The keys that were down last frame
	unsigned char lastFrame[MAX_NUMBER_OF_INPUT_KEYS] = {};
	// Whether any key was down last frame
	bool lastGotAnyKey = false;

	// The Linux key numbers (input-event-codes.h) 0 to 127, each as the game's key, or -1
	struct KeyTable
	{
		short key[128];

		// Starts the table with every place no key, then fills the places a US-labelled keyboard has
		KeyTable()
		{
			for (int i = 0; i < 128; i++)
			{
				key[i] = -1;
			}

			key[1] = KEY_ESCAPE;
			// the row of numbers: 1 to 9 then 0
			for (int i = 0; i < 9; i++)
			{
				key[2 + i] = (short)(KEY_1 + i);
			}

			key[11] = KEY_0;
			key[12] = KEY_MINUS;
			key[13] = KEY_EQUALS;
			key[14] = KEY_BACKSPACE;
			key[15] = KEY_TAB;
			// QWERTYUIOP, ASDFGHJKL, ZXCVBNM: the game's letters are in alphabetical order
			char const *const top = "QWERTYUIOP";
			char const *const home = "ASDFGHJKL";
			char const *const bottom = "ZXCVBNM";

			for (int i = 0; top[i]; i++)
			{
				key[16 + i] = (short)(KEY_A + (top[i] - 'A'));
			}

			for (int i = 0; home[i]; i++)
			{
				key[30 + i] = (short)(KEY_A + (home[i] - 'A'));
			}

			for (int i = 0; bottom[i]; i++)
			{
				key[44 + i] = (short)(KEY_A + (bottom[i] - 'A'));
			}

			key[26] = KEY_LBRACKET;
			key[27] = KEY_RBRACKET;
			key[28] = KEY_CR;
			key[29] = KEY_LEFTCTRL;
			key[39] = KEY_SEMICOLON;
			key[40] = KEY_APOSTROPHE;
			key[41] = KEY_GRAVE;       // the key under Esc: the console's
			key[42] = KEY_LEFTSHIFT;
			key[43] = KEY_BACKSLASH;
			key[51] = KEY_COMMA;
			key[52] = KEY_FSTOP;
			key[53] = KEY_SLASH;
			key[54] = KEY_RIGHTSHIFT;
			key[55] = KEY_NUMPADMULTIPLY;
			key[56] = KEY_LEFTALT;
			key[57] = KEY_SPACE;
			key[58] = KEY_CAPS;

			for (int i = 0; i < 10; i++)
			{
				key[59 + i] = (short)(KEY_F1 + i);
			}

			key[69] = KEY_NUMLOCK;
			key[70] = KEY_SCROLLOK;
			key[71] = KEY_NUMPAD7;
			key[72] = KEY_NUMPAD8;
			key[73] = KEY_NUMPAD9;
			key[74] = KEY_NUMPADSUB;
			key[75] = KEY_NUMPAD4;
			key[76] = KEY_NUMPAD5;
			key[77] = KEY_NUMPAD6;
			key[78] = KEY_NUMPADADD;
			key[79] = KEY_NUMPAD1;
			key[80] = KEY_NUMPAD2;
			key[81] = KEY_NUMPAD3;
			key[82] = KEY_NUMPAD0;
			key[83] = KEY_NUMPADDEL;
			key[86] = KEY_LESSTHAN;    // the extra key beside the left shift on a 102-key keyboard
			key[87] = KEY_F11;
			key[88] = KEY_F12;
			key[96] = KEY_CR;          // the number pad's Enter, as Windows gives both Enters
			key[97] = KEY_RIGHTCTRL;
			key[98] = KEY_NUMPADDIVIDE;
			key[100] = KEY_RIGHTALT;
			key[102] = KEY_HOME;
			key[103] = KEY_UP;
			key[104] = KEY_PAGEUP;
			key[105] = KEY_LEFT;
			key[106] = KEY_RIGHT;
			key[107] = KEY_END;
			key[108] = KEY_DOWN;
			key[109] = KEY_PAGEDOWN;
			key[110] = KEY_INS;
			key[111] = KEY_DEL;
			key[125] = KEY_LWIN;
			key[126] = KEY_RWIN;
			key[127] = KEY_APPS;
		}
	};

	// The table: Linux key number to the game's key
	const KeyTable keyTable;
}

// The game's key for an X11 key code (the Linux number plus 8, held to 8 to 255 and to the table's range); -1 for a key the game has none for
int X11Input_GameKeyOfKeyCode(unsigned int x11KeyCode)
{
	// X11's codes are the Linux numbers plus 8, and a keyboard has no code below 8 or above 255
	if (x11KeyCode < 8 || x11KeyCode > 255)
	{
		return -1;
	}

	unsigned int const place = x11KeyCode - 8;

	if (place >= 128)
	{
		return -1;
	}

	return keyTable.key[place];
}

// What the counts of the input share
namespace
{
	// How many key downs reached a key of the game's
	unsigned long keyDownsTaken = 0;
	// How many key downs had no key of the game's
	unsigned long keyDownsLeftOut = 0;
	// How many button downs reached a button of the game's
	unsigned long buttonDownsTaken = 0;
}

// Gives the three counts, for the log line the window writes
void X11Input_Counts(unsigned long *keysDown, unsigned long *keysLeftOut, unsigned long *buttonsDown)
{
	*keysDown = keyDownsTaken;
	*keysLeftOut = keyDownsLeftOut;
	*buttonsDown = buttonDownsTaken;
}

// A key goes down or up: sets or clears the game's key it stands for; a key with none is counted as left out
void X11Input_Key(unsigned int x11KeyCode, bool down)
{
	int const key = X11Input_GameKeyOfKeyCode(x11KeyCode);

	if (key >= 0 && key < MAX_NUMBER_OF_INPUT_KEYS)
	{
		heldDown[key] = down ? 1 : 0;
		keyDownsTaken += down ? 1 : 0;
	}
	else
	{
		keyDownsLeftOut += down ? 1 : 0;
	}
}

// A mouse button goes down or up: the left, middle and right are the game's three, and both side buttons its fourth; any other is left out
void X11Input_Button(unsigned int button, bool down)
{
	int key = -1;

	switch (button)
	{
		case 1:
			key = KEY_LMOUSE;
			break;

		case 2:
			key = KEY_MMOUSE;
			break;

		case 3:
			key = KEY_RMOUSE;
			break;

		case 8:
		case 9:
			key = KEY_MOUSEBUTTON4;   // both side buttons are the game's fourth button, as on Windows
			break;

		default:
			break;
	}

	if (key >= 0)
	{
		heldDown[key] = down ? 1 : 0;
		buttonDownsTaken += down ? 1 : 0;
	}
}

// Lets go of every key, last frame's keys and the debounced keys, and the "any key" flags
void X11Input_LetGoOfEverything(void)
{
	memset(heldDown, 0, sizeof(heldDown));
	memset(KeyboardInput, 0, MAX_NUMBER_OF_INPUT_KEYS);
	memset(DebouncedKeyboardInput, 0, sizeof(DebouncedKeyboardInput));
	GotAnyKey = false;
	lastGotAnyKey = false;
	DebouncedGotAnyKey = false;
}

// Throws away the keys held and typed but not yet read: the window has not the keyboard now, or the game's level begins
void IngameKeyboardInput_ClearBuffer(void)
{
	X11Input_LetGoOfEverything();
}

// ---- Starting the devices: a keyboard and a mouse are there when there is a window, which is by the window's own start, so these answer for them
BOOL InitialiseDirectInput(void)
{
	return TRUE;
}

// The keyboard is there when the window is: answers TRUE
BOOL InitialiseDirectKeyboard()
{
	return TRUE;
}

// The mouse is there when the window is: answers TRUE
BOOL InitialiseDirectMouse()
{
	return TRUE;
}

// Looks for joysticks: none is looked for, so GotJoystick stays 0
void InitJoysticks(void)
{
}

// Reads the keyboard, once a frame: the game's array of the keys that are down, the debounced one, and whether any key is down
void DirectReadKeyboard(void)
{
	// last frame's keys and "any key", kept for the difference
	memcpy(lastFrame, KeyboardInput, MAX_NUMBER_OF_INPUT_KEYS);
	lastGotAnyKey = GotAnyKey;

	memset(KeyboardInput, 0, MAX_NUMBER_OF_INPUT_KEYS);
	GotAnyKey = false;

	for (int key = 0; key < MAX_NUMBER_OF_INPUT_KEYS; key++)
	{
		if (!heldDown[key])
		{
			continue;
		}

		KeyboardInput[key] = TRUE;

		// F8 is not "any key": the screenshot key must not skip a screen that waits for one (di_func.cpp)
		if (key != KEY_F8)
		{
			GotAnyKey = true;
		}
	}

	// Caps lock is two of the game's keys
	if (KeyboardInput[KEY_CAPS])
	{
		KeyboardInput[KEY_CAPITAL] = TRUE;
	}

	// The wheel, from this frame's messages
	if (MouseWheelStatus > 0)
	{
		KeyboardInput[KEY_MOUSEWHEELUP] = TRUE;
		GotAnyKey = true;
	}
	else if (MouseWheelStatus < 0)
	{
		KeyboardInput[KEY_MOUSEWHEELDOWN] = TRUE;
		GotAnyKey = true;
	}

	// The debounced keys: down now and not down last frame
	for (int i = 0; i < MAX_NUMBER_OF_INPUT_KEYS; i++)
	{
		DebouncedKeyboardInput[i] = (KeyboardInput[i] && !lastFrame[i]) ? 1 : 0;
	}

	DebouncedGotAnyKey = GotAnyKey && !lastGotAnyKey;
}

// Reads the mouse, once a frame: how far it moved since the last read, as a speed in the game's fixed numbers (di_func.cpp, the path without DirectInput)
void DirectReadMouse(void)
{
	GotMouse = false;

	if (!mouseMoved)
	{
		return;
	}

	MouseVelX = 0;
	MouseVelY = 0;

	int const oldMouseX = MouseX;
	int const oldMouseY = MouseY;

	GotMouse = true;
	MouseX += (int)xPosRelative;
	MouseY += (int)yPosRelative;

	MouseVelX = DIV_FIXED(MouseX - oldMouseX, NormalFrameTime);
	MouseVelY = DIV_FIXED(MouseY - oldMouseY, NormalFrameTime);

	xPosRelative = 0;
	yPosRelative = 0;
	mouseMoved = false;
}

// ---- Keeping the mouse in the middle of the window. Windows does it with a thread that moves the pointer back every 10 ms (mousecentreing.cpp); here the window's side takes the pointer
// and puts it back when it strays (platform_window_x11_game.cpp), and these two are where winmain.cpp says it is wanted and not wanted any more (never in a run of the run tool (hudson.cpp), never with -dontgrabmouse)
void InitCentreMouseThread()
{
	X11Game_CentreTheMouse(true);
}

// Tells the window that the mouse is not to be kept in the middle any more
void FinishCentreMouseThread()
{
	X11Game_CentreTheMouse(false);
}

// ---- Asking where the window may stand: the window manager decides that here
void WindowSlot_TurnOn(bool)
{
}
