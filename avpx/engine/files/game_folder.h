// game_folder.h: WHICH FOLDER AvPx READS THE GAME FROM (2026-11-30: the program may sit in a bin folder, and then the game folder is the one above it).
// Written 2026-11-30 for the AvP port.
//
// The package puts AvPx.exe in the game's bin folder, beside Steam's own AvP_Classic.exe, while the game's files (avp_rifs, fastfile, graphics,
// shaders) are one level up, in the game folder. AvPx reads every one of them by a path from the folder it was started in, so started from bin
// (a double-click, or a shortcut with no "Start in") it found none. So, before it reads anything, AvPx switches to the game folder when its own
// exe is in a folder named bin and the folder above it holds the game's avp_rifs; anywhere else it stays in the folder it was started in, as before.
//
// HOSTILE INPUT (Tao 3): it decides from the exe's own path alone, as Windows gives it (GetModuleFileNameW), never from the command line, the
// environment or the folder it was started in, so nothing a caller writes can choose the folder the game reads from. A path Windows had to cut
// off (it didn't fit the buffer), an empty one, one that isn't absolute, and one too long for Windows to switch to, are refused: the game then
// stays where it was started, as before. The log says, in one line, which folder it used and why.
#pragma once

#include <stddef.h>

#include <string>

// What the choice of the game's folder came to: switched to the folder above bin, not in a bin folder, in bin but no game above it, or refused because the program's path is cut off, empty, not whole, or too long.
enum class GameFolderOutcome
{
	Switched,       // the exe is in bin and the folder above holds the game: switched there
	NotInBin,       // the exe's own folder isn't named bin: stays where it was started
	NoGameAbove,    // in bin, but the folder above holds no avp_rifs: stays where it was started
	Refused,        // the exe's own path is cut off, empty, not absolute, or too long to switch to: stays where it was started
};

// The decision about the game's folder: its outcome, and the folder to switch to when it is a switch.
struct GameFolderChoice
{
	GameFolderOutcome outcome = GameFolderOutcome::Refused;
	std::wstring folder;   // with Switched: the game folder to switch to; otherwise empty
};

// The longest folder Windows can make the current one (SetCurrentDirectoryW: MAX_PATH less 2, its own ending backslash and NUL)
size_t const kGameFolderMostChars = 258;

// THE DECISION, with no Windows call in it (tests/game_folder_test.cpp gives it made-up paths). exePath: the path as GetModuleFileNameW wrote
// it, written: what that call gave back (its length, or 0), room: the buffer's size in characters (a path that filled it was cut off).
// holdsTheGame says whether a folder holds the game's avp_rifs (the game asks the disk; the test, a list).
GameFolderChoice GameFolder_Choose(wchar_t const *exePath, size_t written, size_t room, bool (*holdsTheGame)(std::wstring const &folder));

// The log's one line for a choice: which folder the game reads from, and why
std::string GameFolder_Words(GameFolderChoice const &choice);

// THE GAME'S OWN, first thing in WinMain: the exe's path from GetModuleFileNameW (a buffer of 32,768 characters, the longest path Windows
// has), the decision, and SetCurrentDirectoryW when it says to switch (a switch Windows refuses is said so, and the game stays). Its words are
// kept for the log, which is opened later: GameFolder_LogWords
void GameFolder_UseTheExesOwn();
// The words the choice of folder left for the log, which is opened after the choice is made.
std::string const &GameFolder_LogWords();
