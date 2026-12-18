// A few names the game calls that belong to things this system does not have yet, answered plainly. Written 2026-12-15 by Melanikus for the AvP port.
//
// Each one stands in for a function or a variable of a file the Linux build does not make (the file is named beside each), and says what it is: nothing here
// pretends that a game pad, an online list, a Direct3D card or a snapshot exists. When the real thing is built on Linux, its stand-in goes from this file.

#include "3dc.h"        // the game's own types and the system names it needs
#include "langenum.h"   // TEXTSTRING_ID, the menus' text numbers

#include <stdio.h>
#include <string>

// ---- avpx/platform/windows/di_func.cpp (DirectInput): the text the menus show for a game pad button. A game pad is not read on this system yet, but the menus still name each
// button in the controls page, so the names are the same ones the Windows file gives, in the same order.
char *GetGamePadButtonTextString(enum TEXTSTRING_ID stringID)
{
	switch (stringID)
	{
		case TEXTSTRING_KEYS_JOYSTICKBUTTON_1:  return (char *)"XPAD_X";
		case TEXTSTRING_KEYS_JOYSTICKBUTTON_2:  return (char *)"XPAD_A";
		case TEXTSTRING_KEYS_JOYSTICKBUTTON_3:  return (char *)"XPAD_Y";
		case TEXTSTRING_KEYS_JOYSTICKBUTTON_4:  return (char *)"XPAD_B";
		case TEXTSTRING_KEYS_JOYSTICKBUTTON_5:  return (char *)"XPAD_LEFT_TRIGGER";
		case TEXTSTRING_KEYS_JOYSTICKBUTTON_6:  return (char *)"XPAD_RIGHT_TRIGGER";
		case TEXTSTRING_KEYS_JOYSTICKBUTTON_7:  return (char *)"XPAD_LEFT_BUMPER";
		case TEXTSTRING_KEYS_JOYSTICKBUTTON_8:  return (char *)"XPAD_RIGHT_BUMPER";
		case TEXTSTRING_KEYS_JOYSTICKBUTTON_9:  return (char *)"XPAD_BACK";
		case TEXTSTRING_KEYS_JOYSTICKBUTTON_10: return (char *)"XPAD_START";
		case TEXTSTRING_KEYS_JOYSTICKBUTTON_11: return (char *)"XPAD_LEFT_CLICK";
		case TEXTSTRING_KEYS_JOYSTICKBUTTON_12: return (char *)"XPAD_RIGHT_CLICK";
		case TEXTSTRING_KEYS_JOYSTICKBUTTON_13: return (char *)"XPAD_DPAD_UP";
		case TEXTSTRING_KEYS_JOYSTICKBUTTON_14: return (char *)"XPAD_DPAD_DOWN";
		case TEXTSTRING_KEYS_JOYSTICKBUTTON_15: return (char *)"XPAD_DPAD_LEFT";
		case TEXTSTRING_KEYS_JOYSTICKBUTTON_16: return (char *)"XPAD_DPAD_RIGHT";
		default:                                return (char *)"NO_BIND";
	}
}

// ---- avpx/engine/network/relay_list.cpp (the online games list, which waits for the network step): a run that asks to see the list's yes page asks nothing of a list that is not here
void HudsonTest_RelayListShowsTheYesPage(void)
{
}
