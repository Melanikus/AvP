// gamepad_buttons.h: a game pad's buttons, as the game's sixteen. Written 2026-12-21 for the AvP port.
//
// The game reads up to four XInput pads (di_func.cpp, ReadJoysticks), and each pad plugged in adds its buttons and triggers to the game's sixteen:
// a press on any pad counts. Before, every pad's buttons were read from the first pad, so a pad in another slot had its sticks and none of its
// buttons. This needs nothing of Windows, so tests/gamepad_buttons_test.cpp runs it.
//
// FOR di_func.cpp AND ITS TEST ONLY (tests/gamepad_buttons_test.cpp). The sixteen button names (X, A, Y, B, LT, ...) are short and, as in 1999's code,
// not in a scope of their own, so a third file that includes this after other headers could find a name of theirs taken. Include it nowhere else.
#ifndef GAMEPAD_BUTTONS_H
#define GAMEPAD_BUTTONS_H

// The game's sixteen pad buttons, in the order of KEY_JOYSTICK_BUTTON_1 to 16, which the key settings name them by (moved here from di_func.cpp;
// named GamePadButton 2026-12-21, in the review)
enum GamePadButton
{
	X,				// KEY_JOYSTICK_BUTTON_1
	A,				// KEY_JOYSTICK_BUTTON_2
	Y,				// KEY_JOYSTICK_BUTTON_3
	B,				// KEY_JOYSTICK_BUTTON_4
	LT,				// KEY_JOYSTICK_BUTTON_5
	RT,				// KEY_JOYSTICK_BUTTON_6
	LB,				// KEY_JOYSTICK_BUTTON_7
	RB,				// KEY_JOYSTICK_BUTTON_8
	BACK,			// KEY_JOYSTICK_BUTTON_9
	START,			// KEY_JOYSTICK_BUTTON_10
	LEFTCLICK,		// KEY_JOYSTICK_BUTTON_11
	RIGHTCLICK,		// KEY_JOYSTICK_BUTTON_12
	DUP,			// KEY_JOYSTICK_BUTTON_13
	DDOWN,			// KEY_JOYSTICK_BUTTON_14
	DLEFT,			// KEY_JOYSTICK_BUTTON_15
	DRIGHT			// KEY_JOYSTICK_BUTTON_16
};

// How many buttons the game's pad has: sixteen
const int NUMPADBUTTONS = 16;

// XInput's own numbers for a pad's buttons and its triggers' threshold (xinput.h), copied so this needs no Windows header. di_func.cpp checks each
// against XInput's when the game is built, so they can't drift apart.
const unsigned short kPadDpadUp = 0x0001;
// XInput's number for the d-pad's down
const unsigned short kPadDpadDown = 0x0002;
// XInput's number for the d-pad's left
const unsigned short kPadDpadLeft = 0x0004;
// XInput's number for the d-pad's right
const unsigned short kPadDpadRight = 0x0008;
// XInput's number for the Start button
const unsigned short kPadStart = 0x0010;
// XInput's number for the Back button
const unsigned short kPadBack = 0x0020;
// XInput's number for a click of the left stick
const unsigned short kPadLeftThumb = 0x0040;
// XInput's number for a click of the right stick
const unsigned short kPadRightThumb = 0x0080;
// XInput's number for the left bumper
const unsigned short kPadLeftShoulder = 0x0100;
// XInput's number for the right bumper
const unsigned short kPadRightShoulder = 0x0200;
// XInput's number for the A button
const unsigned short kPadButtonA = 0x1000;
// XInput's number for the B button
const unsigned short kPadButtonB = 0x2000;
// XInput's number for the X button
const unsigned short kPadButtonX = 0x4000;
// XInput's number for the Y button
const unsigned short kPadButtonY = 0x8000;
// How far a trigger must be pressed (0 to 255) to count as a button
const unsigned char kPadTriggerThreshold = 30;

// Adds one pad's buttons to the sixteen (which the caller clears once a frame, before the first pad): held is the pad's button bits, and each
// trigger counts as a button when it's pressed past kPadTriggerThreshold. It only ever sets, so a press on one pad is never undone by another.
inline void GamePad_AddButtons(unsigned short held, unsigned char leftTrigger, unsigned char rightTrigger, unsigned char *buttons)
{
	struct OneButton
	{
		unsigned short bit;
		int button;
	};

	static OneButton const kButtons[] =
	{
		{ kPadDpadUp, DUP }, { kPadDpadDown, DDOWN }, { kPadDpadLeft, DLEFT }, { kPadDpadRight, DRIGHT },
		{ kPadButtonX, X }, { kPadButtonA, A }, { kPadButtonY, Y }, { kPadButtonB, B },
		{ kPadLeftShoulder, LB }, { kPadRightShoulder, RB }, { kPadStart, START }, { kPadBack, BACK },
		{ kPadLeftThumb, LEFTCLICK }, { kPadRightThumb, RIGHTCLICK }
	};

	for (OneButton const &one : kButtons)
	{
		if (held & one.bit)
		{
			buttons[one.button] = 1;
		}
	}

	if (leftTrigger > kPadTriggerThreshold)
	{
		buttons[LT] = 1;
	}

	if (rightTrigger > kPadTriggerThreshold)
	{
		buttons[RT] = 1;
	}
}

#endif
