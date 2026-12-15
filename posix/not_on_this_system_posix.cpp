// A few names the game calls that belong to things this system does not have yet, answered plainly. Written 2026-12-15 by Melanikus for the AvP port.
//
// Each one stands in for a function or a variable of a file the Linux build does not make (the file is named beside each), and says what it is: nothing here
// pretends that a game pad, an online list, a Direct3D card or a snapshot exists. When the real thing is built on Linux, its stand-in goes from this file.

#include "3dc.h"        // the game's own types and the system names it needs
#include "langenum.h"   // TEXTSTRING_ID, the menus' text numbers
#include "logstring.h"  // DxErrorToString

#include <stdio.h>
#include <string>

// ---- win32/di_func.cpp (DirectInput): the text the menus show for a game pad button. A game pad is not read on this system yet, but the menus still name each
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

// ---- 3dc/relay_list.cpp (the online games list, which waits for the network step): a run that asks to see the list's yes page asks nothing of a list that is not here
void HudsonTest_RelayListShowsTheYesPage(void)
{
}

// ---- the snapshot a level keeps of its static scene (winmain.cpp, win32/d3_func.cpp): 0 is "none kept", which is what a run that has not made one reads
int KeptSnap = 0;

// ---- 3dc/logString.cpp has the Windows text for a Direct3D result (the system's own message for it). Here there is no Direct3D and no such message: the number
// is said, in hex, with the word for it.
std::string DxErrorToString(HRESULT hr)
{
	char text[48];

	snprintf(text, sizeof(text), "result 0x%08X", (unsigned int)hr);
	return std::string(text);
}

// ---- 3dc/avp/mark_key.cpp (the tester's mark key): a mark saves the picture of the frame as a PNG made with Direct3D's own library, which this system does not
// have, so no mark is made here: the key does nothing, and a mark of a menu page says it did nothing (false), as mark_key.h says it does when it can't mark
void Mark_ReadKey()
{
}

bool Mark_ThisPage(const char *)
{
	return false;
}

// ---- 3dc/editor_sky_map.cpp (the level editor's sky map, drawn on the card): the game never sets the editor's balls or star globe (editor_sky_map.h), and with
// nothing set the real function draws nothing, so this one, which draws nothing, answers the same
void EditorSkyMap_Draw(int)
{
}
