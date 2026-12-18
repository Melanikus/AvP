/*
	Console system. Heavily influenced by Quake3's code :)
	Modified 2026-12-01 by Melanikus (Dietrich) for the AvP port (AvPx issue #256): the old copy of this whole file, kept under #if 0, is gone.
	Modified 2026-12-18 for the AvP port: the console itself is gone. It was never shown (its start-up returned before it set anything up), but
	Left Shift + Esc still switched it on, and then the menus and the player's controls took no keys, and what was typed went to it, until Left
	Shift + Esc again. What is left are the three functions the game writes its log lines with, under their old names.
*/

#include <string>
#include "console.h"
#include "logstring.h"

// A line saying something went wrong, into the game's log
void Con_PrintError(const std::string &errorString)
{
	LogErrorString(errorString);
}

// A line saying what the game did, into the game's log
void Con_PrintMessage(const std::string &messageString)
{
	LogString(messageString);
}

// A line for whoever looks for a fault: today the same as Con_PrintMessage
void Con_PrintDebugMessage(const std::string &messageString)
{
	Con_PrintMessage(messageString);
}
