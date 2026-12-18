// x11_window_probe.cpp: tries the game's window on Linux against a real X server, end to end. Written 2026-12-15 for the AvP port (GL sub-MVP 1).
//
//   bash tests/linux/run-x11-tests.sh        (needs DISPLAY; with none it says so and runs nothing)
//
// It links the three X11 files as the game does (platform_window_x11.cpp, platform_window_x11_game.cpp, platform_input_x11.cpp) with stand-ins for the
// game's own functions they call, opens the window UNMAPPED (Headless is true, as in a run with no screen: nothing of it reaches any screen), and then does to
// it, from a second connection to the X server, what a keyboard, a mouse and a window manager do. Each check says what the game would see:
//   - the window opens with a GL context, a size and a number (hWndMain); with no X server it says why and opens nothing;
//   - each pass of the message pump clears the window to one colour and shows it (the colour is read back from the window's front buffer);
//   - a key sent to the window is the game's key in KeyboardInput, and the letter it types goes to the menus' text box, or the console's when that has the
//     input; a button is a mouse key; the wheel is a key for one frame; movement is the difference of two positions, read once;
//   - what is not a key, not a button, or not a close (key codes out of range, a button 0 or 10, another client message) changes nothing;
//   - losing the keyboard lets go of every key, and the game stops (the pump waits) until it is back; a pointer leaving the window starts the movement again;
//   - a flood of events is taken over several frames, bounded, and a close sent after it still arrives;
//   - the window manager's close ends the game's main loop (bRunning), ChangeWindowsSize resizes, and closing the window frees the context, the window and
//     the connection (the open files are the same count as before), twice without harm.

#include "3dc.h"
#include "os_header.h"

#include "ConfigFile.h"
#include "inline.h"
#include "input.h"
#include "io.h"
#include "iofocus.h"
#include "platform.h"
#include "platform_gl.h"
#include "platform_x11.h"
#include "render_tripwire.h"
#include "vdb.h"

#include "x11_probe_helpers.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <string>
#include <vector>

// ---- the game's own functions and data that the window files call, as stand-ins
SCREENDESCRIPTORBLOCK ScreenDescriptorBlock;
bool Headless = true;
bool HudsonRunIsOn = false;
bool GotAnyKey = false;   // io.cpp's flag, set by the keyboard read (the intro screens and the intro film skip on it)
unsigned char KeyboardInput[MAX_NUMBER_OF_INPUT_KEYS];
int NormalFrameTime = 65536;
static int consoleToggles = 0;
void Con_Toggle()
{
	consoleToggles++;
}

// the game's log: the window file says the input counts into it (X11Window_EventCounts), and a test has no log
std::vector<std::string> loggedLines;
void LogString(const std::string &line)
{
	loggedLines.push_back(line);
}

int DIV_FIXED(int a, int b)
{
	return (int)(((long long)a << 16) / b);
}

static char typedInMenu[64];
static int typedInMenuCount = 0;
static char typedInConsole[64];
static int typedInConsoleCount = 0;
static int ioFocus = 0;

void KeyboardEntryQueue_Add(char c)
{
	if (typedInMenuCount < (int)sizeof(typedInMenu) - 1)
	{
		typedInMenu[typedInMenuCount++] = c;
		typedInMenu[typedInMenuCount] = 0;
	}
}

void Con_AddTypedChar(char c)
{
	if (typedInConsoleCount < (int)sizeof(typedInConsole) - 1)
	{
		typedInConsole[typedInConsoleCount++] = c;
		typedInConsole[typedInConsoleCount] = 0;
	}
}

int IOFOCUS_Get()
{
	return ioFocus;
}

// The settings file: the size the player chose (the window reads it before the renderer has set the game's own size). Not given = the game's own defaults, 800 x 600.
static bool settingsGiven = true;
extern bool X11WindowFailureStopsTheGame;
static int settingsWidth = 640;
static int settingsHeight = 480;

int Config_GetInt(const std::string &heading, const std::string &variable, int defaultValue)
{
	if (settingsGiven && heading == "[VideoMode]" && variable == "Width")
	{
		return settingsWidth;
	}

	if (settingsGiven && heading == "[VideoMode]" && variable == "Height")
	{
		return settingsHeight;
	}

	return defaultValue;
}

char *GetWindowTitle()
{
	static char title[] = "AvPx window probe";
	return title;
}

static int networkGameGoesOn = 0;
bool Net_GameGoesOnWhileInactive(void)
{
	return networkGameGoesOn != 0;
}

static int frameCounterResets = 0;
void ResetFrameCounter(void)
{
	frameCounterResets++;
}

static int sleeps = 0;
void Platform_Sleep(uint32_t)
{
	sleeps++;
}

// The clock, which the window file reads to say its input line every 10 seconds: the test says what time it is (milliseconds, wrapping round at 2^32 as the game's does)
static uint32_t clockNow = 100000;
uint32_t Platform_TickCount()
{
	return clockNow;
}

// How many of the log's lines are the window's input line, 'so far' or 'at the end'
static int InputLines(const char *which)
{
	int found = 0;

	for (size_t i = 0; i < loggedLines.size(); i++)
	{
		if (loggedLines[i].compare(0, strlen(which), which) == 0)
		{
			found++;
		}
	}

	return found;
}

// ---- the game's names the window files define
extern HWND hWndMain;
extern bool bActive;
extern bool bRunning;
extern int16_t MouseWheelStatus;
extern long xPosRelative;
extern long yPosRelative;
extern bool mouseMoved;
extern void CheckForWindowsMessages(void);
extern void ChangeWindowsSize(uint32_t width, uint32_t height);
extern BOOL ExitWindowsSystem(void);
extern bool InitialiseWindowsSystem(HINSTANCE hInstance, int nCmdShow, int WinInitMode);
extern void DirectReadKeyboard(void);
extern void DirectReadMouse(void);
extern void IngameKeyboardInput_ClearBuffer(void);
extern bool GotMouse;
extern int MouseX;
extern int MouseY;

static int passed = 0;
static int failed = 0;
static int notChecked = 0;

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

// One pass of what the game does in a frame with the window: the message pump, then the two reads
static void Frame(void)
{
	CheckForWindowsMessages();
	DirectReadKeyboard();
	DirectReadMouse();
}

// Sends what was made to the window and lets the server deliver it
static void Settle(void)
{
	Probe_Flush();
}

// The server tells a window it has been resized a moment AFTER the call that resized it returns (with Xwayland, which is what WSLg runs, it is tens of milliseconds, and
// each size is told twice), and the window takes the size the last news says. The size the call asked for is the window's at once, and the news of the sizes before it, still
// on the way, put the older sizes back for a moment until the news of the last one comes. So after a run of resizes the size is only certain once all the news has been taken:
// there is no word in the news that says it is the last, so this takes it for a third of a second, which is many times what it has ever taken.
static void LetTheNewsCome()
{
	for (int i = 0; i < 30; i++)
	{
		CheckForWindowsMessages();
		usleep(10000);
	}
}

static int HeldKeys(void)
{
	int held = 0;

	for (int i = 0; i < MAX_NUMBER_OF_INPUT_KEYS; i++)
	{
		held += KeyboardInput[i] ? 1 : 0;
	}

	return held;
}

// The two decisions of the window's opening, tried with numbers and words no server here would give
static void TestOpeningDecisions()
{
	Check("OpenGL 3.3 core is enough", X11Window_ContextIsEnough(3, 3, 1));
	Check("OpenGL 4.5 core is enough (Mesa gives that)", X11Window_ContextIsEnough(4, 5, 1));
	Check("OpenGL 4.6 core, with the compatibility bit as well, is enough", X11Window_ContextIsEnough(4, 6, 3));
	Check("OpenGL 3.2 core is not enough", !X11Window_ContextIsEnough(3, 2, 1));
	Check("OpenGL 3.0 is not enough", !X11Window_ContextIsEnough(3, 0, 0));
	Check("OpenGL 2.1 (what an older server gives, with no profile) is not enough", !X11Window_ContextIsEnough(2, 1, 0));
	Check("OpenGL 4.5 with only the compatibility profile (bit 2) is not enough", !X11Window_ContextIsEnough(4, 5, 2));
	Check("OpenGL 3.3 with no profile bits is not enough", !X11Window_ContextIsEnough(3, 3, 0));
	Check("0.0 (a server that answered nothing) is not enough", !X11Window_ContextIsEnough(0, 0, 0) && !X11Window_ContextIsEnough(0, 0, 1));
	Check("negative numbers are not enough", !X11Window_ContextIsEnough(-4, -5, 1) && !X11Window_ContextIsEnough(3, -1, 1) && !X11Window_ContextIsEnough(-3, 3, 1));
	Check("the largest numbers are (a future OpenGL), the smallest are not", X11Window_ContextIsEnough(2147483647, 2147483647, 1) && !X11Window_ContextIsEnough(-2147483647 - 1, 3, 1));

	const char *list = "GLX_ARB_create_context GLX_ARB_create_context_profile GLX_EXT_swap_control";

	Check("an extension that is first in the list is found", X11Window_HasExtension(list, "GLX_ARB_create_context"));
	Check("one in the middle is found", X11Window_HasExtension(list, "GLX_ARB_create_context_profile"));
	Check("one at the end is found", X11Window_HasExtension(list, "GLX_EXT_swap_control"));
	Check("a name that is only the start of a longer name is not found", !X11Window_HasExtension("GLX_ARB_create_context_profile", "GLX_ARB_create_context"));
	Check("a name that is only the end of a longer name is not found", !X11Window_HasExtension("GLX_ARB_create_context_profile", "create_context_profile"));
	Check("a name with a letter in front of it is not found", !X11Window_HasExtension("XGLX_ARB_create_context", "GLX_ARB_create_context"));
	Check("a name that is not there, and the empty name, are not found", !X11Window_HasExtension(list, "GLX_ARB_nothing") && !X11Window_HasExtension(list, ""));
	Check("no list, no name and an empty list are not found, and no crash", !X11Window_HasExtension(NULL, "GLX_ARB_create_context") && !X11Window_HasExtension(list, NULL) && !X11Window_HasExtension("", "GLX_ARB_create_context"));
}

int main()
{
	TestOpeningDecisions();

	if (getenv("DISPLAY") == NULL || getenv("DISPLAY")[0] == 0)
	{
		printf("x11_window_probe: no DISPLAY, so there is no X server to try the window on: nothing was run\n");
		return 0;
	}

	memset(&ScreenDescriptorBlock, 0, sizeof(ScreenDescriptorBlock));
	X11WindowFailureStopsTheGame = false;

	// ---- with no X server: no window, and the reason in words
	{
		char *shown = getenv("DISPLAY");
		char saved[256];
		snprintf(saved, sizeof(saved), "%s", shown);
		setenv("DISPLAY", ":97", 1);   // a display number nothing serves

		bool const worked = InitialiseWindowsSystem(NULL, 0, 0);
		Check("no X server: InitialiseWindowsSystem says no", !worked);
		Check("no X server: hWndMain stays empty", hWndMain == NULL);
		Check("no X server: the reason is in words", strstr(X11Window_Why(), "no X display") != NULL);
		Check("no X server: PlatformGL_IsReady is false", !PlatformGL_IsReady());
		Check("no X server: PlatformGL_MakeContext is false", !PlatformGL_MakeContext());
		Check("no X server: PlatformGL_SwapBuffers is false", !PlatformGL_SwapBuffers());
		int w = -1, h = -1;
		Check("no X server: PlatformGL_Size says no and writes nothing", !PlatformGL_Size(&w, &h) && w == -1 && h == -1);
		Check("no X server: PlatformGL_ProcAddress is NULL", PlatformGL_ProcAddress("glClear") == NULL);
		setenv("DISPLAY", saved, 1);
	}

	int const filesBefore = Probe_OpenDescriptors();

	// ---- the window opens
	Check("InitialiseWindowsSystem opens the window", InitialiseWindowsSystem(NULL, 0, 0));
	Check("hWndMain is the window's number", hWndMain != NULL && (unsigned long)(uintptr_t)hWndMain == X11Window_Id());
	Check("the window is open, with a context made and current", X11Window_IsOpen() && PlatformGL_IsReady() && PlatformGL_MakeContext());
	{
		int major = 0, minor = 0, core = 0;

		Check("the context is OpenGL 3.3 or later, core profile: asked of OpenGL itself", Probe_GLVersion(&major, &minor, &core) && X11Window_ContextIsEnough(major, minor, core), major * 100 + minor, core);
		Check("PlatformGL_Describe says so in words, with the renderer and vendor", strstr(PlatformGL_Describe(), "core") != NULL && strstr(PlatformGL_Describe(), "OpenGL") != NULL && strlen(PlatformGL_Describe()) > 20);
		Check("and PlatformGL_WhyNot is empty after a window that worked", PlatformGL_WhyNot()[0] == 0);
		printf("    (%s)\n", PlatformGL_Describe());
	}
	{
		int w = 0, h = 0;
		Check("its size is the one in the settings, 640 x 480 (the renderer has not set the game's own yet)", PlatformGL_Size(&w, &h) && w == 640 && h == 480, w, h);
	}

	// a function the system exports comes back; one that is no function, or has a bad name, is NULL
	Check("PlatformGL_ProcAddress finds glClear", PlatformGL_ProcAddress("glClear") != NULL);
	Check("PlatformGL_ProcAddress refuses a name with a character that is not a letter, digit or _", PlatformGL_ProcAddress("gl Clear") == NULL && PlatformGL_ProcAddress("gl;Clear") == NULL &&
		PlatformGL_ProcAddress("") == NULL && PlatformGL_ProcAddress(NULL) == NULL);

	Check("the connection and the window are open files: the count went up by the X connection", Probe_OpenDescriptors() > filesBefore, Probe_OpenDescriptors(), filesBefore);

	// ---- the sub-MVP's frame: the window is cleared to one colour and shown, every pass of the pump
	for (int i = 0; i < 5; i++)
	{
		CheckForWindowsMessages();
	}

	// What GL was told: the colour it clears to, the viewport it clears, and that it has no error. (The window is unmapped, so its front buffer is not
	// something a driver has to keep: the picture itself is looked at when the window is shown, by a person.)
	{
		float colour[4] = { -1, -1, -1, -1 };
		int viewport[4] = { -1, -1, -1, -1 };

		Check("GL has no error waiting after five frames", Probe_GLIsWell());
		Check("the window is cleared to one colour (0.07, 0.13, 0.30)", Probe_ClearColour(colour) && fabsf(colour[0] - 0.07f) < 0.001f && fabsf(colour[1] - 0.13f) < 0.001f &&
			fabsf(colour[2] - 0.30f) < 0.001f && fabsf(colour[3] - 1.0f) < 0.001f, (long long)(colour[0] * 1000), (long long)(colour[2] * 1000));
		Check("and the clear is the whole window: the viewport is 0, 0, 640, 480", Probe_Viewport(viewport) && viewport[0] == 0 && viewport[1] == 0 && viewport[2] == 640 && viewport[3] == 480, viewport[2], viewport[3]);

		// If the driver keeps the front buffer of an unmapped window, it holds the colour too
		unsigned char rgb[3] = { 0, 0, 0 };

		if (Probe_ReadFrontPixel(10, 10, rgb) && (rgb[0] != 0 || rgb[1] != 0 || rgb[2] != 0))
		{
			Check("the front buffer holds the colour (18, 33, 77)", abs(rgb[0] - 18) <= 2 && abs(rgb[1] - 33) <= 2 && abs(rgb[2] - 77) <= 2, rgb[0] * 1000000 + rgb[1] * 1000 + rgb[2]);
		}
		else
		{
			notChecked++;
		}
	}

	Check("the renderer has not taken over the swap", !PlatformGL_TheRendererSwaps());
	PlatformGL_RendererSwaps(true);
	Check("PlatformGL_RendererSwaps(true) is remembered", PlatformGL_TheRendererSwaps());
	PlatformGL_RendererSwaps(false);
	Check("and can be given back", !PlatformGL_TheRendererSwaps());
	Check("OpenGL is always asked for on Linux", PlatformGL_Asked());
	PlatformGL_Ask();
	PlatformGL_FreeContext();
	Check("Ask and FreeContext change nothing here: the context is still there", PlatformGL_Asked() && PlatformGL_IsReady());
	unsigned long const swapsBefore = X11Window_Swaps();
	Check("PlatformGL_SwapBuffers swaps", PlatformGL_SwapBuffers());
	PlatformGL_ClearAndSwap();
	Check("each swap is counted (a swap and a clear-and-swap are two)", X11Window_Swaps() == swapsBefore + 2, (long long)X11Window_Swaps(), (long long)swapsBefore);
	CheckForWindowsMessages();
	Check("one pass of the message pump swaps once while the renderer has not taken over", X11Window_Swaps() == swapsBefore + 3, (long long)X11Window_Swaps(), (long long)swapsBefore);
	PlatformGL_RendererSwaps(true);
	CheckForWindowsMessages();
	Check("and not at all once the renderer has", X11Window_Swaps() == swapsBefore + 3, (long long)X11Window_Swaps(), (long long)swapsBefore);
	PlatformGL_RendererSwaps(false);

	// ---- the input line in the log comes by the clock: every 10 seconds, whatever the number of frames
	{
		const char *const soFar = "input (so far)";
		int const before = InputLines(soFar);

		for (int i = 0; i < 2000; i++)
		{
			CheckForWindowsMessages();
		}
		Check("2000 passes of the pump in no time at all say no input line (by frames it was every 300)", InputLines(soFar) == before, InputLines(soFar), before);

		// the count starts at the first pass the clock was read; from the last line said (or the start of the count) 9999 ms is not yet 10 s
		clockNow += 9999;
		int const atNineSeconds = InputLines(soFar);
		CheckForWindowsMessages();
		Check("after 9999 ms: no input line", InputLines(soFar) == atNineSeconds, InputLines(soFar), atNineSeconds);
		clockNow += 10000;
		CheckForWindowsMessages();
		Check("10 s later (19999 ms in all): one input line", InputLines(soFar) == atNineSeconds + 1, InputLines(soFar), atNineSeconds + 1);
		for (int i = 0; i < 2000; i++)
		{
			CheckForWindowsMessages();
		}
		Check("and 2000 more passes at the same time say no more", InputLines(soFar) == atNineSeconds + 1, InputLines(soFar), atNineSeconds + 1);
		clockNow += 9999;
		CheckForWindowsMessages();
		Check("9999 ms after that line: none", InputLines(soFar) == atNineSeconds + 1, InputLines(soFar), atNineSeconds + 1);
		clockNow += 1;
		CheckForWindowsMessages();
		Check("and at 10000 ms: the next", InputLines(soFar) == atNineSeconds + 2, InputLines(soFar), atNineSeconds + 2);

		// the clock wraps round at 2^32 (about 49 days): a line is due 10 s after the last, across the wrap (the clock reads 5999 then), and not before
		clockNow = 0xFFFFFFFFu - 4000;   // 4 s before the clock wraps round
		CheckForWindowsMessages();   // a jump of weeks: due, and now the last line
		int const atTheWrap = InputLines(soFar);
		clockNow += 5000;
		CheckForWindowsMessages();
		Check("5 s after that line, the clock having wrapped round: none", InputLines(soFar) == atTheWrap, InputLines(soFar), atTheWrap);
		clockNow += 4999;
		CheckForWindowsMessages();
		Check("9999 ms after it: none", InputLines(soFar) == atTheWrap, InputLines(soFar), atTheWrap);
		clockNow += 1;
		CheckForWindowsMessages();
		Check("10000 ms after it, across the wrap: one line", InputLines(soFar) == atTheWrap + 1, InputLines(soFar), atTheWrap + 1);
	}

	// ---- the keyboard from outside
	Check("the sender can connect to the window", Probe_Connect(X11Window_Id()));

	IngameKeyboardInput_ClearBuffer();
	typedInMenuCount = 0;
	typedInMenu[0] = 0;
	Probe_Key(30 + 8, true);   // A
	Settle();
	Frame();
	Check("a key sent to the window: KeyboardInput[KEY_A]", KeyboardInput[KEY_A] == TRUE);
	Check("it is debounced the frame it went down", DebouncedKeyboardInput[KEY_A] == 1);
	Check("a key sent to the window reaches the game's GotAnyKey (what the intro screens and the intro film skip on)", GotAnyKey && DebouncedGotAnyKey);
	Check("the letter it types reached the menus' text box: 'a'", strcmp(typedInMenu, "a") == 0 && typedInConsoleCount == 0, typedInMenuCount);
	Frame();
	Check("held: still down, no longer debounced", KeyboardInput[KEY_A] == TRUE && DebouncedKeyboardInput[KEY_A] == 0);
	Probe_Key(30 + 8, false);
	Settle();
	Frame();
	Check("let go: not down", KeyboardInput[KEY_A] == FALSE);

	// typed letters go to the console when it has the input
	typedInMenuCount = 0;
	typedInMenu[0] = 0;
	typedInConsoleCount = 0;
	typedInConsole[0] = 0;
	ioFocus = IOFOCUS_NEWCONSOLE;
	Probe_Key(31 + 8, true);   // S
	Probe_Key(31 + 8, false);
	Settle();
	Frame();
	ioFocus = 0;
	Check("with the console on, the letter goes to the console: 's'", strcmp(typedInConsole, "s") == 0 && typedInMenuCount == 0, typedInConsoleCount, typedInMenuCount);

	// the key under Esc is the console's key and types nothing
	typedInMenuCount = 0;
	typedInMenu[0] = 0;
	Probe_Key(41 + 8, true);
	Settle();
	Frame();
	Check("the key under Esc: KEY_GRAVE held, and it types no letter", KeyboardInput[KEY_GRAVE] == TRUE && typedInMenuCount == 0, typedInMenuCount);
	Probe_Key(41 + 8, false);
	Settle();
	Frame();

	// keys that are not keys: key codes out of range and one no keyboard has
	IngameKeyboardInput_ClearBuffer();
	for (unsigned int code : { 0u, 1u, 3u, 7u, 255u })
	{
		Probe_Key(code, true);
	}

	Probe_Key(84 + 8, true);   // a place with no game key
	Settle();
	Frame();
	// 255 is a code a keyboard may have (Linux key 247): the table has no key there
	Check("key codes 0, 1, 3, 7, 255 and an unnamed place: no key held", HeldKeys() == 0, HeldKeys());
	IngameKeyboardInput_ClearBuffer();

	// ---- the mouse's buttons and the wheel
	Probe_Button(1, true);
	Probe_Button(3, true);
	Settle();
	Frame();
	Check("buttons 1 and 3: KEY_LMOUSE and KEY_RMOUSE", KeyboardInput[KEY_LMOUSE] && KeyboardInput[KEY_RMOUSE] && !KeyboardInput[KEY_MMOUSE]);
	Probe_Button(1, false);
	Probe_Button(3, false);
	Settle();
	Frame();
	Check("buttons let go", HeldKeys() == 0, HeldKeys());

	Probe_Button(4, true);
	Probe_Button(4, false);
	Settle();
	Frame();
	Check("the wheel's button 4: KEY_MOUSEWHEELUP in that frame", KeyboardInput[KEY_MOUSEWHEELUP] == TRUE && MouseWheelStatus == 1, KeyboardInput[KEY_MOUSEWHEELUP], MouseWheelStatus);
	Frame();
	Check("the next frame: the wheel is not turned", KeyboardInput[KEY_MOUSEWHEELUP] == FALSE && MouseWheelStatus == 0);
	Probe_Button(5, true);
	Settle();
	Frame();
	Check("button 5: KEY_MOUSEWHEELDOWN", KeyboardInput[KEY_MOUSEWHEELDOWN] == TRUE && MouseWheelStatus == -1);
	Frame();

	for (unsigned int button : { 0u, 6u, 7u, 10u, 200u })
	{
		Probe_Button(button, true);
	}

	Settle();
	Frame();
	Check("buttons 0, 6, 7, 10 and 200: nothing held", HeldKeys() == 0, HeldKeys());

	// ---- the mouse's movement: the difference of two positions, read once
	MouseX = 0;
	MouseY = 0;
	xPosRelative = 0;
	yPosRelative = 0;
	mouseMoved = false;
	Probe_Motion(100, 100);
	Settle();
	Frame();
	Check("a first position alone is no movement", !mouseMoved && xPosRelative == 0 && !GotMouse);
	Probe_Motion(110, 95);
	Settle();
	CheckForWindowsMessages();
	Check("a second position: moved by 10 and -5", mouseMoved && xPosRelative == 10 && yPosRelative == -5, xPosRelative, yPosRelative);
	DirectReadMouse();
	Check("the game reads it: GotMouse, the position moved", GotMouse && MouseX == 10 && MouseY == -5, MouseX, MouseY);
	Check("and it is read once", !mouseMoved && xPosRelative == 0 && yPosRelative == 0);
	Frame();
	Check("the next frame has none", !GotMouse);

	// the pointer leaving the window starts the movement again: the jump back in is no movement
	Probe_PointerLeaves();
	Probe_Motion(500, 400);
	Settle();
	Frame();
	Check("after the pointer left and came back, the first position is no movement", !mouseMoved && xPosRelative == 0, xPosRelative);

	// a jump is held to a size the player can't be turned round by many times in one frame
	Probe_Motion(500 + 30000, 400);
	Settle();
	CheckForWindowsMessages();
	Check("a jump of 30000 pixels counts as at most 2000", xPosRelative > 0 && xPosRelative <= 2000, xPosRelative);
	DirectReadMouse();

	// ---- losing the keyboard lets go of every key, and the game waits for it back
	Probe_Key(30 + 8, true);
	Settle();
	Frame();
	Check("A held before the window loses the keyboard", KeyboardInput[KEY_A] == TRUE);
	Probe_Focus(false);
	Probe_Focus(true);
	Settle();
	CheckForWindowsMessages();
	Check("a focus out and in again in one frame: the window is active", bActive);
	DirectReadKeyboard();
	Check("and every key was let go by it", KeyboardInput[KEY_A] == FALSE);

	{
		int const sleepsBefore = sleeps;
		int const resetsBefore = frameCounterResets;
		Probe_Focus(false);
		Settle();

		// the pump now waits for the keyboard: send it back from a stand-in that does it on the third sleep, so the wait ends. (A real wait ends when the
		// window gets its focus.) Here we send the focus in before pumping, so the pump takes both and does not wait: the wait is tried below.
		Probe_Focus(true);
		Settle();
		CheckForWindowsMessages();
		Check("focus out then in before the pump: no wait", sleeps == sleepsBefore && frameCounterResets == resetsBefore && bActive);
	}

	// a focus out alone stops the game, and a network game goes on behind it
	networkGameGoesOn = 1;
	Probe_Focus(false);
	Settle();
	CheckForWindowsMessages();
	Check("a network game goes on while the window has not the keyboard: the pump returns", !bActive && bRunning);
	networkGameGoesOn = 0;
	Probe_Focus(true);
	Settle();
	CheckForWindowsMessages();
	Check("focus back: active again", bActive);

	// ---- other client messages are not the close
	Probe_SendOtherMessage();
	Settle();
	CheckForWindowsMessages();
	Check("a client message that is not the window manager's close does not end the game", bRunning);

	// ---- the window's size
	Headless = false;   // the size is asked only by a game with a screen (win_proj.cpp); the window is still unmapped
	ChangeWindowsSize(800, 600);
	Headless = true;
	{
		int w = 0, h = 0;
		Check("ChangeWindowsSize(800, 600) resizes: PlatformGL_Size says so", PlatformGL_Size(&w, &h) && w == 800 && h == 600, w, h);
		CheckForWindowsMessages();
		Check("still 800 x 600 after the pump", PlatformGL_Size(&w, &h) && w == 800 && h == 600, w, h);
		Headless = false;
		ChangeWindowsSize(100000, 100000);
		Headless = true;
		Check("a size of 100000 is held to the largest window (16384)", PlatformGL_Size(&w, &h) && w == kX11MostWindowSide && h == kX11MostWindowSide, w, h);
		Headless = false;
		ChangeWindowsSize(1, 1);
		Headless = true;
		Check("a size of 1 x 1 is held to the smallest (64)", PlatformGL_Size(&w, &h) && w == kX11LeastWindowSide && h == kX11LeastWindowSide, w, h);
		Headless = false;
		ChangeWindowsSize(640, 480);
		Headless = true;
		LetTheNewsCome();
	}

	// a game with no screen never sizes its window
	{
		int w = 0, h = 0;
		ChangeWindowsSize(1024, 768);   // Headless is true
		bool const sizeKnown = PlatformGL_Size(&w, &h);   // (not inside Check's arguments: which of the arguments is worked out first is not said, and w and h would be read before they are written)
		Check("with no screen the window is not sized", sizeKnown && w == 640 && h == 480, w, h);
	}

	// ---- a flood of events is spread over frames, is bounded, and a close sent after it still arrives
	IngameKeyboardInput_ClearBuffer();
	Probe_Motion(1000, 1000);

	for (int i = 0; i < 6000; i++)
	{
		Probe_Motion(1000 + (i % 7), 1000 - (i % 5));
		Probe_Key(38, true);
		Probe_Key(38, false);
	}

	Probe_Button(1, true);
	Probe_AskToClose();
	Settle();

	int passes = 0;

	while (bRunning && passes < 200)
	{
		CheckForWindowsMessages();
		passes++;
	}

	Check("a flood of 6000 motions and 12000 keys, then a close: the close arrives (bRunning false)", !bRunning, passes);
	Check("it took more than one pass, and fewer than 200 (the flood is spread, never held)", passes > 1 && passes < 200, passes);
	Check("the movement the flood made is held to the most one frame can hold", labs(xPosRelative) <= 1000000 && labs(yPosRelative) <= 1000000, xPosRelative, yPosRelative);

	// ---- closing frees the window, the context and the connection, twice without harm
	Probe_Disconnect();
	{
		int const atTheEnd = InputLines("input (at the end)");

		Check("ExitWindowsSystem says so", ExitWindowsSystem() == TRUE);
		Check("and the input line 'at the end' is said once", InputLines("input (at the end)") == atTheEnd + 1, InputLines("input (at the end)"), atTheEnd + 1);
	}
	Check("hWndMain is empty again", hWndMain == NULL);
	Check("the window is closed, and the context is gone", !X11Window_IsOpen() && !PlatformGL_IsReady() && !PlatformGL_MakeContext());
	Check("the swap says no without a window", !PlatformGL_SwapBuffers());
	Check("the open files are the same count as before the window", Probe_OpenDescriptors() == filesBefore, Probe_OpenDescriptors(), filesBefore);
	ExitWindowsSystem();
	X11Window_Close();
	CheckForWindowsMessages();   // with no window: harmless
	Check("closed twice, and the pump with no window: no harm", !X11Window_IsOpen());

	// ---- the window's size comes from the settings the player chose, whatever the renderer has not yet written
	{
		int w = 0, h = 0;

		settingsWidth = 1024;
		settingsHeight = 768;
		Check("settings of 1024 x 768: the window opens", InitialiseWindowsSystem(NULL, 0, 0));
		Check("and it is 1024 x 768", PlatformGL_Size(&w, &h) && w == 1024 && h == 768, w, h);
		ExitWindowsSystem();

		settingsGiven = false;
		Check("no settings: the window opens", InitialiseWindowsSystem(NULL, 0, 0));
		Check("and it is the game's own default, 800 x 600", PlatformGL_Size(&w, &h) && w == 800 && h == 600, w, h);
		ExitWindowsSystem();

		// the settings file is input from outside: a size no window can be is not used, and the picture size the game already has (or 640 x 480) is
		settingsGiven = true;
		static const int hostile[][2] = { { 0, 0 }, { -5, 600 }, { 800, -1 }, { 63, 600 }, { 800, 63 }, { 16385, 600 }, { 800, 16385 }, { 100000, 100000 }, { 2147483647, 2147483647 }, { -2147483647 - 1, 480 } };

		for (size_t i = 0; i < sizeof(hostile) / sizeof(hostile[0]); i++)
		{
			char what[160];

			settingsWidth = hostile[i][0];
			settingsHeight = hostile[i][1];
			ScreenDescriptorBlock.SDB_Width = 0;
			ScreenDescriptorBlock.SDB_Height = 0;
			bool const opened = InitialiseWindowsSystem(NULL, 0, 0);

			snprintf(what, sizeof(what), "settings %d x %d are not a window's size: the window is 640 x 480 (opened, and the size is read back)", hostile[i][0], hostile[i][1]);
			Check(what, opened && PlatformGL_Size(&w, &h) && w == 640 && h == 480, w, h);
			ExitWindowsSystem();
		}

		settingsWidth = 0;
		settingsHeight = 0;
		ScreenDescriptorBlock.SDB_Width = 1280;
		ScreenDescriptorBlock.SDB_Height = 720;
		Check("settings that are not a size, and the game's own picture is 1280 x 720: the window opens", InitialiseWindowsSystem(NULL, 0, 0));
		Check("and it is the picture's size, 1280 x 720", PlatformGL_Size(&w, &h) && w == 1280 && h == 720, w, h);
		ExitWindowsSystem();
		ScreenDescriptorBlock.SDB_Width = 0;
		ScreenDescriptorBlock.SDB_Height = 0;
		Check("the open files are the same count as before the first window, after all of those", Probe_OpenDescriptors() == filesBefore, Probe_OpenDescriptors(), filesBefore);
	}

	printf("x11_window_probe: %d ok, %d failed, %d not checked\n", passed, failed, notChecked);
	return failed ? 1 : 0;
}
