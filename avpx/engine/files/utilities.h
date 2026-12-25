// Modified 2026-11-14 for the AvP port:
//   SaveFolder_UseThisFolder: a folder of the caller's choosing for the game's files
// Modified 2026-11-05 for the AvP port:
//   says what GetSaveFolderPath gives back when there's no save folder
// Copyright (C) 2010 Barry Duncan. All Rights Reserved.
// The original author of this code can be contacted at: bduncan22@hotmail.com

// Redistribution and use in source and binary forms, with or without
// modification, are permitted provided that the following conditions are met:
//
// 1. Redistributions of source code must retain the above copyright notice,
//    this list of conditions and the following disclaimer.
//
// 2. Redistributions in binary form must reproduce the above copyright notice,
//    this list of conditions and the following disclaimer in the documentation
//    and/or other materials provided with the distribution.
//
// THIS SOFTWARE IS PROVIDED ``AS IS'' AND ANY EXPRESS OR IMPLIED WARRANTIES,
// INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND
// FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE
// DEVELOPERS AND CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
// SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
// PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS;
// OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
// WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR
// OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF
// ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

// Modified 2026-11-05 for the AvP port:
//   took out avp_GetCommandLineArgs
#ifndef _avp_utilities_h_
#define _avp_utilities_h_

#include <stdio.h>
#include <string>
#include <stdint.h>
#include "os_header.h"

#ifdef _XBOX
#define MB_OK			0x00000000L
#define MB_SYSTEMMODAL	0x00001000L
#endif

// Small helpers for text and file names that the game's files share.
namespace Util {
	// Changes every backslash in a path to a forward slash.
	void ChangeSlashes(std::string &theString);
	// Changes every forward slash in a path to a backslash.
	void FtoBslash(std::string &theString);
	// For std::transform: makes a letter small and a backslash a forward slash.
	int LowercaseAndChangeSlash(char c);
	// The digits of a whole number, as text.
	std::string IntToString(const int value);
	// The whole number a text holds, 0 if it holds none.
	int StringToInt(const std::string &string);
}

// Opens a file like fopen. A mode that writes goes only through the plain write, never through a link; any other way of opening has the path spelled as the disk has it (a name the disk holds twice in different capitals is refused), and a file too big for the game's reading is closed again as if it could not be opened. On the Xbox the name is put under d:/.
FILE *avp_fopen(const char *fileName, const char *mode);
// Opens a file of the player's in the save folder, with fopen's modes, as avp_fopen does for the files beside the game.
FILE *avp_open_userfile(const char *fileName, const char *mode);
// CreateFile for the game: on the Xbox the name is put under d:/ with backslashes. Elsewhere a plain read of a file that is there opens as it was; anything that writes, makes or changes the file goes through the plain write, never through a link; and a file too big for the game's reading is not opened.
HANDLE avp_CreateFile(LPCTSTR lpFileName, DWORD dwDesiredAccess, DWORD dwShareMode, LPSECURITY_ATTRIBUTES lpSecurityAttributes, DWORD dwCreationDisposition, DWORD dwFlagsAndAttributes, HANDLE hTemplateFile);
// FindFirstFile for the game: on the Xbox the name is put under d:/ with backslashes, and elsewhere it is given as it is.
HANDLE avp_FindFirstFile(LPCTSTR lpFileName, LPWIN32_FIND_DATA lpFindFileData);
// GetFileAttributes for the game: on the Xbox the name is put under d:/ with backslashes, and elsewhere it is given as it is.
DWORD avp_GetFileAttributes(LPCTSTR lpFileName);
// The folder the game keeps its files in, ending in a slash. It's never null. It's empty if the game has nowhere to keep them, and then they go in the folder it started from.
char *GetSaveFolderPath();

// What went wrong finding that folder, or null if nothing did.
char const *GetSaveFolderProblem();

// This copy of the game is a second one on the same machine (-dev -secondcopy): its files go in My Games/Aliens versus Predator (second
// copy), a fixed name, so two copies don't share a log, settings or saved games. It has to come before anything asks for the folder, the
// log first of all, and gives back false, changing nothing, if it comes too late. (Added 2026-11-08 for the AvP port.)
bool SaveFolder_UseTheSecondCopy();

// The game's files go in folder instead of My Games: the map editor keeps them in a folder of its own beside it, so it never writes into
// the player's. folder is checked by save_folder.h's SaveFolder_WhyNotUsable: a whole path from a drive letter, a plain folder that's
// there (not a link), with no ".." part, and short enough for the game's longest file name. It has to come before anything asks for the
// save folder, the log first of all. It gives back false, changing nothing, if it comes too late or the folder is refused, and then the
// caller stops: nothing falls back to My Games. (Added 2026-11-14 for the AvP port.)
bool SaveFolder_UseThisFolder(const char *folder);

// Whether this is that second copy, and whether this run is a Hudson run (-dev -hudson): for the player's kept yeses' file, which lives
// outside the save folder (servers_yes_store.cpp). Added 2026-11-09 for the AvP port; modified 2026-12-03 (version 118: no identity).
bool SaveFolder_IsTheSecondCopy();
// Whether this run is a Hudson run (-dev -hudson).
bool SaveFolder_IsAHudsonRun();
// Shows a message and waits, or for a game with no screen puts the words on the error output.
void avp_MessageBox(const char* message, int type);
// Ends the game with an exit code, after the game's own tidying.
void avp_exit(int code);

// Makes the title of the game's window from the build's version, as text of the title's own size.
void SetWindowTitle();
// The title of the game's window.
char *GetWindowTitle();

#endif
