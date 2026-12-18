// x11_input_test.cpp: tries avpx/platform/linux/platform_input_x11.cpp, the game's keyboard and mouse on Linux, without a window. Written 2026-12-15 for the AvP port.
//
//   bash tests/linux/run-x11-tests.sh        (Linux, 32-bit gcc: it builds this and x11_window_probe.cpp and runs both)
//
// The file turns what X11 said into the game's own arrays, so the checks are the ways it can be wrong, each by its exact answer:
//   - a key code is a place on the keyboard, and the same place is the same game key whatever the layout; a code no keyboard has, or one outside the table,
//     is no key, and nothing out of range ever indexes an array (every code from 0 to 300 and the largest numbers are tried);
//   - a key is held from its press to its release; DirectReadKeyboard makes the frame's keys, the debounced keys (down now and not last frame) and "any key"
//     the way di_func.cpp does (F8 is not "any key", caps lock is two keys, the wheel is a key for its frame, Left Shift and Esc together
//     are Esc);
//   - the mouse's buttons are the game's mouse keys (the side buttons both the fourth), the wheel's two buttons are not buttons, and a number that is no
//     button is nothing;
//   - the mouse's movement is read once and cleared; with none, GotMouse is false and nothing moves.
// The game's own functions it calls are stand-ins here (below): only this file is the thing tried.

#include "3dc.h"
#include "os_header.h"

#include "inline.h"
#include "input.h"
#include "io.h"
#include "platform.h"
#include "platform_x11.h"

#include <stdio.h>
#include <string.h>

// ---- what the input file asks of the game, here as stand-ins
unsigned char KeyboardInput[MAX_NUMBER_OF_INPUT_KEYS];
int NormalFrameTime = 65536;
int16_t MouseWheelStatus = 0;
long xPosRelative = 0;
long yPosRelative = 0;
bool mouseMoved = false;

int DIV_FIXED(int a, int b)
{
	return (int)(((long long)a << 16) / b);
}

// io.cpp's flag: any key is down this frame. The keyboard read sets it (avpx/platform/windows/di_func.cpp does on Windows), and the intro screens (intro.cpp) and the intro film (PlayFMV) skip on it. It was never set on
// Linux until 2026-12-15, and nothing here looked: a person at a shown window could press nothing in the intro. The checks below are the ones that would have said so.
bool GotAnyKey = false;

// The window's side of the mouse centring (platform_window_x11_game.cpp). This file's two hooks (InitCentreMouseThread, FinishCentreMouseThread: winmain.cpp calls them where Windows starts and
// stops its centring thread) only say that the pointer is wanted or not, and here the window's side is a stand-in that remembers what it was told.
static int centringTold = 0;
static bool centringWanted = false;
void X11Game_CentreTheMouse(bool on)
{
	centringTold++;
	centringWanted = on;
}

extern void DirectReadKeyboard(void);
extern void DirectReadMouse(void);
extern bool GotMouse;
extern int MouseX;
extern int MouseY;
extern int MouseVelX;
extern int MouseVelY;
extern void IngameKeyboardInput_ClearBuffer(void);
extern void InitCentreMouseThread();
extern void FinishCentreMouseThread();

static int passed = 0;
static int failed = 0;

static void Check(const char *name, bool held, long long a = 0, long long b = 0)
{
	if (held)
	{
		passed++;
	}
	else
	{
		failed++;
		printf("FAILED: %s (%lld, %lld)\n", name, a, b);
	}
}

static void KeyDown(int linuxKey)
{
	X11Input_Key((unsigned int)(linuxKey + 8), true);
}

static void KeyUp(int linuxKey)
{
	X11Input_Key((unsigned int)(linuxKey + 8), false);
}

int main()
{
	// ---- the table: places
	struct { int linuxKey; int gameKey; const char *what; } const places[] = {
		{ 1, KEY_ESCAPE, "Esc" }, { 2, KEY_1, "1" }, { 10, KEY_9, "9" }, { 11, KEY_0, "0" }, { 12, KEY_MINUS, "-" }, { 13, KEY_EQUALS, "=" },
		{ 14, KEY_BACKSPACE, "Backspace" }, { 15, KEY_TAB, "Tab" }, { 16, KEY_Q, "Q" }, { 17, KEY_W, "W" }, { 25, KEY_P, "P" }, { 26, KEY_LBRACKET, "[" },
		{ 27, KEY_RBRACKET, "]" }, { 28, KEY_CR, "Enter" }, { 29, KEY_LEFTCTRL, "Left Ctrl" }, { 30, KEY_A, "A" }, { 31, KEY_S, "S" }, { 38, KEY_L, "L" },
		{ 39, KEY_SEMICOLON, ";" }, { 40, KEY_APOSTROPHE, "'" }, { 41, KEY_GRAVE, "the key under Esc" }, { 42, KEY_LEFTSHIFT, "Left Shift" },
		{ 43, KEY_BACKSLASH, "\\" }, { 44, KEY_Z, "Z" }, { 45, KEY_X, "X" }, { 50, KEY_M, "M" }, { 51, KEY_COMMA, "," }, { 52, KEY_FSTOP, "." }, { 53, KEY_SLASH, "/" },
		{ 54, KEY_RIGHTSHIFT, "Right Shift" }, { 55, KEY_NUMPADMULTIPLY, "KP *" }, { 56, KEY_LEFTALT, "Left Alt" }, { 57, KEY_SPACE, "Space" },
		{ 58, KEY_CAPS, "Caps" }, { 59, KEY_F1, "F1" }, { 66, KEY_F8, "F8" }, { 68, KEY_F10, "F10" }, { 69, KEY_NUMLOCK, "Num Lock" }, { 70, KEY_SCROLLOK, "Scroll Lock" },
		{ 71, KEY_NUMPAD7, "KP 7" }, { 74, KEY_NUMPADSUB, "KP -" }, { 78, KEY_NUMPADADD, "KP +" }, { 82, KEY_NUMPAD0, "KP 0" }, { 83, KEY_NUMPADDEL, "KP ." },
		{ 87, KEY_F11, "F11" }, { 88, KEY_F12, "F12" }, { 96, KEY_CR, "KP Enter" }, { 97, KEY_RIGHTCTRL, "Right Ctrl" }, { 98, KEY_NUMPADDIVIDE, "KP /" },
		{ 100, KEY_RIGHTALT, "Right Alt" }, { 102, KEY_HOME, "Home" }, { 103, KEY_UP, "Up" }, { 104, KEY_PAGEUP, "Page Up" }, { 105, KEY_LEFT, "Left" },
		{ 106, KEY_RIGHT, "Right" }, { 107, KEY_END, "End" }, { 108, KEY_DOWN, "Down" }, { 109, KEY_PAGEDOWN, "Page Down" }, { 110, KEY_INS, "Insert" },
		{ 111, KEY_DEL, "Delete" }, { 125, KEY_LWIN, "Left Win" }, { 126, KEY_RWIN, "Right Win" }, { 127, KEY_APPS, "Menu" }
	};

	for (const auto &place : places)
	{
		int const got = X11Input_GameKeyOfKeyCode((unsigned int)(place.linuxKey + 8));
		Check(place.what, got == place.gameKey, got, place.gameKey);
	}

	// the letters are in the order the game numbers them: all 26 of them are different keys, and each is a letter of the three rows
	{
		bool seen[MAX_NUMBER_OF_INPUT_KEYS] = {};
		int letters = 0;

		for (int linuxKey = 16; linuxKey <= 50; linuxKey++)
		{
			int const key = X11Input_GameKeyOfKeyCode((unsigned int)(linuxKey + 8));

			if (key >= KEY_A && key <= KEY_Z)
			{
				letters += seen[key] ? 100 : 1;
				seen[key] = true;
			}
		}

		Check("26 letter keys, each a different game key", letters == 26, letters);
	}

	// ---- every code that could come in: none is a key out of range, and codes outside what a keyboard has are no key
	{
		int bad = 0;
		unsigned int const codes[] = { 0, 1, 7, 8, 135, 136, 137, 254, 255, 256, 257, 300, 4096, 65535, 65536, 0x7FFFFFFF, 0x80000000u, 0xFFFFFFFFu };

		for (unsigned int code = 0; code <= 300; code++)
		{
			int const key = X11Input_GameKeyOfKeyCode(code);
			bad += (key < -1 || key >= MAX_NUMBER_OF_INPUT_KEYS) ? 1 : 0;

			if ((code < 8 || code > 135) && key != -1)
			{
				bad++;   // the table is 128 places, from code 8 to 135
			}
		}

		for (unsigned int code : codes)
		{
			int const key = X11Input_GameKeyOfKeyCode(code);
			bad += (key < -1 || key >= MAX_NUMBER_OF_INPUT_KEYS) ? 1 : 0;

			if (code > 255 && key != -1)
			{
				bad++;
			}
		}

		Check("a code out of the table, or one no keyboard has, is no key; none is out of range", bad == 0, bad);
		Check("code 8 is Linux key 0: no key", X11Input_GameKeyOfKeyCode(8) == -1);
		Check("an unnamed key (Linux key 84) is no key", X11Input_GameKeyOfKeyCode(84 + 8) == -1);
	}

	// ---- keys held, and what DirectReadKeyboard makes of them
	IngameKeyboardInput_ClearBuffer();
	KeyDown(30);   // A
	DirectReadKeyboard();
	Check("A down: KeyboardInput[KEY_A]", KeyboardInput[KEY_A] == TRUE);
	Check("A down: debounced the first frame", DebouncedKeyboardInput[KEY_A] == 1);
	Check("A down: DebouncedGotAnyKey the first frame", DebouncedGotAnyKey);
	Check("A down: the game's GotAnyKey (what the intro screens and the intro film skip on)", GotAnyKey);
	Check("A down: the intro film's own test, GotAnyKey && DebouncedGotAnyKey, is true on the frame a key goes down", GotAnyKey && DebouncedGotAnyKey);
	DirectReadKeyboard();
	Check("A still down: still held", KeyboardInput[KEY_A] == TRUE);
	Check("A still down: not debounced the second frame", DebouncedKeyboardInput[KEY_A] == 0);
	Check("A still down: DebouncedGotAnyKey is only the first frame", !DebouncedGotAnyKey);
	Check("A still down: GotAnyKey is true all the time a key is held (the intro screens wait on it)", GotAnyKey);
	KeyUp(30);
	DirectReadKeyboard();
	Check("A let go: not held", KeyboardInput[KEY_A] == FALSE);
	Check("A let go: GotAnyKey is false again", !GotAnyKey);

	// two keys; no other key is set
	KeyDown(30);
	KeyDown(31);   // S
	DirectReadKeyboard();
	{
		int held = 0;

		for (int i = 0; i < MAX_NUMBER_OF_INPUT_KEYS; i++)
		{
			held += KeyboardInput[i] ? 1 : 0;
		}

		Check("A and S down: those two keys and no other", held == 2 && KeyboardInput[KEY_A] && KeyboardInput[KEY_S], held);
	}

	// F8 is not "any key"
	IngameKeyboardInput_ClearBuffer();
	KeyDown(66);
	DirectReadKeyboard();
	Check("F8 down: it is held", KeyboardInput[KEY_F8] == TRUE);
	Check("F8 down: it is not 'any key'", !DebouncedGotAnyKey && !GotAnyKey);
	IngameKeyboardInput_ClearBuffer();

	// caps lock is two keys
	KeyDown(58);
	DirectReadKeyboard();
	Check("Caps down: KEY_CAPS and KEY_CAPITAL", KeyboardInput[KEY_CAPS] && KeyboardInput[KEY_CAPITAL]);
	IngameKeyboardInput_ClearBuffer();

	// Left Shift and Esc together are Esc, as Esc alone is, and Left Shift stays held (changed 2026-12-18 for the AvP port: they switched on a
	// console that was never shown, and the menus and the player's controls then took no keys)
	KeyDown(42);   // Left Shift
	KeyDown(1);    // Esc
	DirectReadKeyboard();
	Check("Shift + Esc: Esc debounced, as from Esc alone, and Left Shift still held", DebouncedKeyboardInput[KEY_ESCAPE] == 1 && KeyboardInput[KEY_ESCAPE] == TRUE && KeyboardInput[KEY_LEFTSHIFT] == TRUE);
	DirectReadKeyboard();
	Check("Shift + Esc held: Esc is not debounced again the next frame", DebouncedKeyboardInput[KEY_ESCAPE] == 0 && KeyboardInput[KEY_ESCAPE] == TRUE);
	IngameKeyboardInput_ClearBuffer();

	// Esc alone
	KeyDown(1);
	DirectReadKeyboard();
	Check("Esc alone: debounced", DebouncedKeyboardInput[KEY_ESCAPE] == 1);
	IngameKeyboardInput_ClearBuffer();

	// the console's key (the one under Esc) is KEY_GRAVE
	KeyDown(41);
	DirectReadKeyboard();
	Check("the key under Esc: KEY_GRAVE", KeyboardInput[KEY_GRAVE] == TRUE);
	IngameKeyboardInput_ClearBuffer();

	// a code that is no key changes nothing
	X11Input_Key(0, true);
	X11Input_Key(7, true);
	X11Input_Key(300, true);
	X11Input_Key(0xFFFFFFFFu, true);
	X11Input_Key(84 + 8, true);
	DirectReadKeyboard();
	{
		int held = 0;

		for (int i = 0; i < MAX_NUMBER_OF_INPUT_KEYS; i++)
		{
			held += KeyboardInput[i] ? 1 : 0;
		}

		Check("keys that are no key, pressed: nothing is held", held == 0, held);
	}

	// ---- the mouse's buttons
	X11Input_Button(1, true);
	X11Input_Button(2, true);
	X11Input_Button(3, true);
	X11Input_Button(8, true);
	DirectReadKeyboard();
	Check("buttons 1, 2, 3 and 8: the game's left, middle, right and fourth mouse keys",
		KeyboardInput[KEY_LMOUSE] && KeyboardInput[KEY_MMOUSE] && KeyboardInput[KEY_RMOUSE] && KeyboardInput[KEY_MOUSEBUTTON4]);
	Check("a button down is 'any key'", DebouncedGotAnyKey && GotAnyKey);
	X11Input_Button(8, false);
	X11Input_Button(9, true);
	DirectReadKeyboard();
	Check("button 9 is the fourth mouse key too", KeyboardInput[KEY_MOUSEBUTTON4] == TRUE);
	IngameKeyboardInput_ClearBuffer();

	for (unsigned int button : { 0u, 4u, 5u, 6u, 7u, 10u, 100u, 0xFFFFFFFFu })
	{
		X11Input_Button(button, true);
	}

	DirectReadKeyboard();
	{
		int held = 0;

		for (int i = 0; i < MAX_NUMBER_OF_INPUT_KEYS; i++)
		{
			held += KeyboardInput[i] ? 1 : 0;
		}

		Check("buttons 0, 4 to 7 and 10 and over are not buttons: nothing held (the wheel's are the window side's)", held == 0, held);
	}

	// ---- the wheel: a key for the frame it was turned in
	MouseWheelStatus = 1;
	DirectReadKeyboard();
	Check("wheel up: KEY_MOUSEWHEELUP, and 'any key'", KeyboardInput[KEY_MOUSEWHEELUP] && !KeyboardInput[KEY_MOUSEWHEELDOWN] && DebouncedGotAnyKey && GotAnyKey);
	MouseWheelStatus = -1;
	DirectReadKeyboard();
	Check("wheel down: KEY_MOUSEWHEELDOWN", KeyboardInput[KEY_MOUSEWHEELDOWN] && !KeyboardInput[KEY_MOUSEWHEELUP]);
	MouseWheelStatus = 0;
	DirectReadKeyboard();
	Check("no wheel: neither", !KeyboardInput[KEY_MOUSEWHEELDOWN] && !KeyboardInput[KEY_MOUSEWHEELUP]);

	// ---- letting go of everything clears what is held, the frame's keys and the debounced ones
	KeyDown(30);
	DirectReadKeyboard();
	IngameKeyboardInput_ClearBuffer();
	{
		int left = 0;

		for (int i = 0; i < MAX_NUMBER_OF_INPUT_KEYS; i++)
		{
			left += (KeyboardInput[i] || DebouncedKeyboardInput[i]) ? 1 : 0;
		}

		Check("IngameKeyboardInput_ClearBuffer: no key held and none debounced", left == 0 && !DebouncedGotAnyKey && !GotAnyKey, left);
	}

	DirectReadKeyboard();
	Check("after the clear, a key that was held is not held", KeyboardInput[KEY_A] == FALSE);

	// ---- the mouse's movement
	MouseX = 0;
	MouseY = 0;
	mouseMoved = false;
	xPosRelative = 0;
	yPosRelative = 0;
	DirectReadMouse();
	Check("no movement: GotMouse is false", !GotMouse);

	xPosRelative = 5;
	yPosRelative = -3;
	mouseMoved = true;
	DirectReadMouse();
	Check("a movement: GotMouse", GotMouse);
	Check("a movement of 5 and -3: the position is added", MouseX == 5 && MouseY == -3, MouseX, MouseY);
	Check("a movement of 5 and -3 in one second of frame: the speed is DIV_FIXED of it", MouseVelX == DIV_FIXED(5, 65536) && MouseVelY == DIV_FIXED(-3, 65536), MouseVelX, MouseVelY);
	Check("the movement is cleared when read", xPosRelative == 0 && yPosRelative == 0 && !mouseMoved);

	DirectReadMouse();
	Check("read again with none: GotMouse false, the position stays", !GotMouse && MouseX == 5 && MouseY == -3);

	xPosRelative = 2;
	yPosRelative = 2;
	mouseMoved = true;
	DirectReadMouse();
	Check("a second movement adds to the position", MouseX == 7 && MouseY == -1, MouseX, MouseY);

	// ---- the start-up names
	Check("InitialiseDirectInput, InitialiseDirectKeyboard and InitialiseDirectMouse say yes", InitialiseDirectInput() && InitialiseDirectKeyboard() && InitialiseDirectMouse());

	// ---- the mouse centring's two hooks: they tell the window's side that the pointer is wanted, and not wanted any more
	InitCentreMouseThread();
	Check("InitCentreMouseThread says the pointer is wanted", centringTold == 1 && centringWanted, centringTold, centringWanted);
	FinishCentreMouseThread();
	Check("FinishCentreMouseThread says it is not wanted any more", centringTold == 2 && !centringWanted, centringTold, centringWanted);

	printf("x11_input_test: %d ok, %d failed\n", passed, failed);
	return failed ? 1 : 0;
}
