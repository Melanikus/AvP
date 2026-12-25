// platform_x11.h: what the three X11 files say to each other, and to the renderer. Written 2026-12-15 for the AvP port (the first window of the Linux
// game: X11 and GLX, libX11 and libGL only).
//
// The window is made in avpx/platform/linux/platform_window_x11.cpp, which knows X11 and OpenGL and nothing of the game (it also gives the renderer avpx/platform/shared/platform_gl.h's names). It hands the game's side what happened to the
// window as plain events (X11Event below), and nothing here names an X11 or a Windows type, so the game's files (which have Windows' names for their own
// things) never meet X11's names (Bool, Status, None, Window ...), which clash with them. avpx/platform/linux/platform_window_x11_game.cpp is the game's side of the window
// (hWndMain, the message pump, ChangeWindowsSize ...), and avpx/platform/linux/platform_input_x11.cpp the game's side of the keyboard and the mouse.
//
// WHAT COMES FROM OUTSIDE IS NOT TRUSTED (Tao 3). Every number in an event was checked in platform_window_x11.cpp before it was made: a key code is one a
// keyboard has (8 to 255), a button is 1 to 9, a position and a size are inside what X11's protocol can say and what the game can use. The game's side
// checks again whatever it uses to index an array.

#ifndef PLATFORM_X11_H
#define PLATFORM_X11_H

#include <stddef.h>
#include <stdint.h>

// The kinds of event the window hands the game: a key, a typed letter, a mouse button, motion, the pointer leaving, focus, a resize, a close
enum X11EventKind
{
	kX11Key,           // code: X11's key code (8 to 255); down
	kX11Character,     // code: the letter typed (1 to 127); x: the key code it came from
	kX11Button,        // code: the button (1 to 9: 1 left, 2 middle, 3 right, 4 and 5 the wheel, 8 and 9 the side buttons); down
	kX11Motion,        // x, y: where the pointer is in the window
	kX11PointerLeft,   // the pointer left the window: the next motion starts again from nowhere
	kX11Focus,         // down: the window has the keyboard now, or not
	kX11Resized,       // x, y: the window's new width and height (1 to 16384)
	kX11CloseAsked     // the window is being closed (the window manager's close, or the window gone)
};

// One event of the window: its kind, a code, a place, and whether it is down; every number was checked before the event was made
struct X11Event
{
	X11EventKind kind;
	unsigned int code;
	int x;
	int y;
	bool down;
};

// What X11 sent the window, counted by kind since it was opened, for the log to say (the game's side writes it every 300 frames and at the end). It tells whether X sent the keys and the
// mouse at all, which a person at a shown window cannot see: a window that is not given the keyboard (focusIn 0, keyPress 0) is a different fault from one whose keys are lost after X sent them.
struct X11EventCounts
{
	unsigned long keyPress, keyRelease, buttonPress, buttonRelease, motion;
	unsigned long focusIn, focusOut, enter, leave;
	unsigned long map, unmap, expose, configure, clientMessage, destroy, other;
	unsigned long total;
};

// The most a window can be wide or high, and the least: what the game's pictures can use, and what X11's 16-bit sizes hold
int const kX11MostWindowSide = 16384;
// The least a window may be on a side, in pixels
int const kX11LeastWindowSide = 64;

// ---- The window (platform_window_x11.cpp)

// Opens a window width x height with an OpenGL (GLX) context on it, made current. show false leaves it unmapped: it is drawn to and nothing of it reaches
// a screen (a run with no screen, or a test). The title is the window's name. False if it can't be done: X11Window_Why says why in words.
bool X11Window_Open(int width, int height, bool show, const char *title);
// Why the last try at a window did not work, in words
const char *X11Window_Why(void);

// Whether the window is open
bool X11Window_IsOpen(void);

// The window's number as X11 gives it, 0 when there is none. The game's hWndMain is made from it.
unsigned long X11Window_Id(void);

// The next thing that happened to the window, or false when nothing is waiting now. Never waits.
bool X11Window_NextEvent(X11Event *event);

// ---- Files dropped on the window (X11's XDND protocol; platform_drop_uri.h reads the list). OFF until asked for: the game's window never takes a drop, the editor's does.
// X11Window_AcceptDrops(true) makes the window say so to the programs files can be dragged from (before or after it is opened); false takes that back.
void X11Window_AcceptDrops(bool accept);

// The newest drop that has come and not been taken: false when there is none. Then *bytes is how many bytes of `text` are used (and `text` ends with a zero byte after them: it needs
// room for kDropMostListBytes + kDropMostLines + 1 in platform_drop_uri.h's numbers): the files' plain names, UTF-8, each ended by a new line, an EMPTY line where a name was refused
// (not a file of this computer, a broken escape, too long ...). *bytes is 0 when the whole drop was refused (too long, sent in pieces, nothing given). `why` (whyRoom bytes, printable ASCII)
// gets the words of the first refusal, and is empty when there was none. Every name is checked from its letters (Tao 3); whether it is a plain file is the editor's to look at.
bool X11Window_TakeDrop(char *text, size_t room, size_t *bytes, char *why, size_t whyRoom);

// Asks for the window to be this size (a size out of range is held to the range). Never shows a window that was opened unmapped.
void X11Window_Resize(int width, int height);

// (What the renderer asks of the window, the swap and the size, is in avpx/platform/shared/platform_gl.h, under names that are the same on every system.)

// How many times the buffers were swapped since the window was opened (for a run to say, and for a test to count).
unsigned long X11Window_Swaps(void);

// The events X11 has sent this window, by kind, since it was opened (all zero with no window).
void X11Window_EventCounts(X11EventCounts *counts);

// Who has X11's keyboard focus just now, in words: this window, another one (its number), nobody (None), or whichever window the pointer is in (PointerRoot). It asks the X server, so it is for the log every few
// seconds and not for each frame.
const char *X11Window_FocusWords(void);

// Two small decisions of the window's opening, here so that a test can try them with numbers and words no server gives. X11Window_HasExtension: whether GLX's list of
// extension names (names with a space between) has this name, the whole name and not the end of a longer one. X11Window_ContextIsEnough: whether OpenGL's own numbers for
// the context the server gave (version, and the profile mask where bit 1 is the core profile) are 3.3 or later AND core: only then is the window kept.
bool X11Window_HasExtension(const char *list, const char *name);
// Whether OpenGL's own numbers for the context the server gave are 3.3 or later and core profile: only then is the window kept
bool X11Window_ContextIsEnough(int major, int minor, int profileMask);

// Closes the window, the context and the connection to X11, each once. Safe to call again, and when nothing was opened.
void X11Window_Close(void);

// ---- The pointer's grab (platform_window_x11.cpp, at the end of that file): for the game's mouse look
// Windows keeps the pointer in the middle of the game's window and hides its cursor (avpx/platform/windows/mousecentreing.cpp, and WM_SETCURSOR in win_proj.cpp), and the game reads how far the
// mouse moved. With libX11 alone the same is: take the pointer for the window (XGrabPointer, confined to it, with a cursor that shows nothing), and move it back to the middle when it has
// strayed (XWarpPointer). Nothing here is done unless the game asks, and never for a window that is not shown.

// Takes the pointer for the window. False when X11 refuses (another program has it), when the window is not shown, and when there is no window.
bool X11Pointer_Grab(void);

// Lets the pointer go and gives the window's own cursor back. Safe when it was not taken, and when the window is gone.
void X11Pointer_Release(void);

// Whether the pointer is taken now
bool X11Pointer_IsGrabbed(void);

// Asks X11 to put the pointer in the middle of the window, and says where that is (the window's size, halved). False, and nothing asked, when the pointer is not taken: it is the player's then.
bool X11Pointer_WarpToCentre(int *x, int *y);

// ---- The game's side of the grab (platform_window_x11_game.cpp)
// on: the game wants the pointer kept in the window (winmain.cpp starts Windows' mouse centring only when it is wanted: not in a run of the run tool (hudson.cpp), not with -dontgrabmouse). It is taken while the
// window has the keyboard, and let go when it has not and when the window closes. off: let go, and not taken again.
void X11Game_CentreTheMouse(bool on);

// ---- The keyboard and the mouse (platform_input_x11.cpp), told by the game's side of the window what X11 said

// A key went down or up. A key code that no keyboard has, or a key the game has no name for, is left out.
void X11Input_Key(unsigned int x11KeyCode, bool down);

// A mouse button went down or up (X11's numbers, 1 to 9). The wheel's buttons are the window side's: a turn of the wheel is not held down.
void X11Input_Button(unsigned int button, bool down);

// The game's key (KEY_ID, platform.h) for an X11 key code: the key's place on a keyboard, not what its layout calls it, as DirectInput's scan codes were
// in 1999; -1 for a key the game has none for, and for a code out of range.
int X11Input_GameKeyOfKeyCode(unsigned int x11KeyCode);

// The window has no keyboard now (or the game stops): every key and button is let go
void X11Input_LetGoOfEverything(void);

// How many key-downs reached a key the game has (keysDown), how many were for a key it has none for (keysLeftOut), and how many button-downs reached a button of the game's (buttonsDown), since the start.
// With the window's own counts (X11EventCounts) this says whether keys X sent were lost on the way to the game.
void X11Input_Counts(unsigned long *keysDown, unsigned long *keysLeftOut, unsigned long *buttonsDown);

// ---- The window's pointer picture and the desktop's double-click time (platform_window_x11.cpp, at the end of that file): for the editor (openinteng/platform/linux/editor_window_x11.cpp)
// Windows shows the arrow with the hourglass over the editor's window while a long step runs; this is the same for the window: busy true gives it X11's "watch" pointer, busy false gives the window its
// own again (the one its parent has). Done only when the state changes, so it may be asked every frame. False when there is no window or the server refused it; it works on a window that is not on a screen too.
bool X11Window_SetBusyPointer(bool busy);

// How many times the window's pointer was really changed on the server since the program started (a repeated request is no change and is not counted): what a test can read, as the picture the server draws
// for the pointer cannot be read back from a window that is not on a screen
unsigned long X11Window_PointerChanges(void);

// The person's double-click time in milliseconds, from the X server's resource database ("multiClickTime": the name X programs use for it, set in .Xresources as *multiClickTime: 400), or 0 when none is
// set, when it is not a plain whole number of at most 6 digits, or when there is no window. A number from outside: the caller holds it to the range it can use.
int X11Window_MultiClickMilliseconds(void);

// THE DESKTOP'S SETTINGS (XSETTINGS: the property GNOME, KDE's xsettingsd and others keep on the selection holder _XSETTINGS_S<screen>), for the editor's double-click time and drag distance. 0 in a field means
// the desktop gives none. It comes from another program, so it is input from outside: X11Settings_Parse takes a buffer of any bytes and any size, reads nothing past it, takes at most kX11SettingsMost bytes and
// kX11SettingsMostCount settings, and gives all zeros (and false) for anything that is not whole and well formed.
struct X11DesktopSettings
{
	int doubleClickMilliseconds;   // Net/DoubleClickTime, 1 to 100000
	int dragThreshold;             // Net/DndDragThreshold, in pixels, 1 to 1000
};
int const kX11SettingsMost = 65536;        // bytes of the property that are read (a longer one is not read at all)
int const kX11SettingsMostCount = 4096;    // settings in it
// Reads the desktop's settings property from any bytes of any size without reading past them: at most kX11SettingsMost bytes and kX11SettingsMostCount settings; gives the double-click time and drag distance, or all zeros and false for anything not whole and well formed
bool X11Settings_Parse(const unsigned char *data, unsigned long size, X11DesktopSettings *out);

// The settings of the desktop this window is on, asked of the server (at most once in two seconds: the answer is kept); all zeros when the window is not open, the desktop keeps none, or what it keeps is refused by the parser
void X11Window_DesktopSettings(X11DesktopSettings *out);

// The part of that which reads the words (here so that a test can try it with words no server gives): the number in text when it is 1 to 6 plain digits and nothing else, else 0
int X11Window_ParseMultiClick(const char *text);

#endif
