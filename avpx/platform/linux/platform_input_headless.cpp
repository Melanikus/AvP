// platform_input_headless.cpp: the keyboard, mouse, joystick and pad of a game that has none. Written 2026-12-15 for the AvP port (proof of concept: the
// headless game on Linux).
//
// On Windows avpx/platform/windows/di_func.cpp reads the keyboard, mouse, joystick and pad, and keeps the answers in the variables below for the rest of the game to read;
// avpx/platform/windows/mousecentreing.cpp keeps the mouse in the middle of the window with a thread of its own, and avpx/platform/windows/window_slot_game.cpp asks Windows where
// the window may stand. The headless game on Linux has no screen, no window and no input device, so this file gives the same names and every one of them
// says what is true there: no key is down, no mouse, joystick or pad is present, nothing moved, and there is no window to place or mouse to centre. A name
// that starts or stops something that is not there does nothing.
//
// It is not a pretend player. A run that needs a key pressed (a menu, a console command) gets none, and a test driver (Hudson) puts its own input in
// through the game's own switches, as it does on Windows. The Linux keyboard, mouse and pad come later, with the Linux window and its own
// platform_input header: this file goes then.
//
// Not here, on purpose: JoystickCaps and JoystickData are Windows' multimedia structures, and the game names them only under _WIN32 (user_io.cpp:71-74).
//
// KeyboardInput is here for now, though Windows defines it in avpx/engine/core/io.cpp (line 88): that file waits with the renderer's files and is not built on
// Linux yet, and the headless game links without it only if the array is somewhere. The day io.cpp is built here, the linker says KeyboardInput is
// defined twice: take the line below out then.

#include "os_header.h"

#include "input.h"
#include "platform.h"
#include "window_slot.h"

// ---- Keys: none is down. "Debounced" is the keyboard as the game sees it once a held key is counted only the frame it went down.
// (KeyboardInput is defined in avpx/engine/core/io.cpp, which is built here now)
bool DebouncedGotAnyKey = false;
unsigned char DebouncedKeyboardInput[MAX_NUMBER_OF_INPUT_KEYS] = {};

// ---- The mouse: none is there, and it has not moved
bool GotMouse = false;
int MouseVelX = 0;
int MouseVelY = 0;

// ---- The joystick: none is there, and none is switched on
int GotJoystick = 0;
int JoystickEnabled = 0;

// ---- The pad: none is plugged in, and its sticks are at rest
BOOL GotXPad = FALSE;
int xPadLookX = 0;
int xPadLookY = 0;
int xPadMoveX = 0;
int xPadMoveY = 0;

// Throws away the keys typed but not yet read. With no keyboard, nothing was typed.
void IngameKeyboardInput_ClearBuffer(void)
{
}

// ---- Starting the devices (the game does it once, io.cpp): none is there, so the three that answer say so (FALSE) and none opens anything
BOOL InitialiseDirectInput(void)
{
	return FALSE;
}

BOOL InitialiseDirectKeyboard()
{
	return FALSE;
}

BOOL InitialiseDirectMouse()
{
	return FALSE;
}

// Looks for joysticks: none is found, so GotJoystick stays 0
void InitJoysticks(void)
{
}

// ---- Reading them, each frame: nothing to read, so every key stays up and the mouse has not moved
void DirectReadKeyboard(void)
{
}

void DirectReadMouse(void)
{
}

// ---- Keeping the mouse in the middle of the window: no window, no mouse
void InitCentreMouseThread()
{
}

void FinishCentreMouseThread()
{
}

// ---- Asking Windows where the window may stand: the game has no window to place
void WindowSlot_TurnOn(bool)
{
}
