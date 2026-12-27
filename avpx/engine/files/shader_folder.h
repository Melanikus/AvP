// shader_folder.h: WHICH SHADERS FOLDER AN AvPx EXE READS (added 2026-12-23 for the AvP port).
//
// The game reads its shaders from the folder "shaders/" beside the game. The exe carries the same shaders built in, each with its source file's
// sha256: a file in the folder that differs is compiled from its own text, and a file that is missing is not found. So two builds of the game
// (two exes with different shaders) cannot share one folder. To put two side by side, an exe named "AvPx-<name>.exe" reads the folder
// "shaders-<name>/" instead, when that folder is there, and the plain "shaders/" when it is not. Any other exe name reads "shaders/", as before.
//
// HOSTILE INPUT (Tao 3): the folder is decided from the exe's own file name alone, as Windows gives it (GetModuleFileNameW), never from the
// settings file, the command line or the environment (the same reason the shaders' folder is fixed in the first place). The name takes only
// 1 to 32 characters of a to z, 0 to 9 and "-", so it can never hold a separator, a dot or a drive. A path Windows had to cut off, or an empty
// one, reads "shaders/".
#pragma once

#include <stddef.h>

#include <string>

// THE DECISION, with no Windows call in it (tests/shader_folder_test.cpp gives it made-up paths). exePath: the path as GetModuleFileNameW wrote
// it, written: what that call gave back (its length, or 0), room: the buffer's size in characters (a path that filled it was cut off).
// folderExists says whether a folder (a name like "shaders-snowbuild", relative to the game folder, no slash on it) is there (the game asks the
// disk; the test, a list). Gives back the folder WITH its ending slash: "shaders-snowbuild/" or "shaders/".
std::string ShaderFolder_Choose(wchar_t const *exePath, size_t written, size_t room, bool (*folderExists)(std::string const &folder));

// THE GAME'S OWN: the exe's path from GetModuleFileNameW (a buffer of 32,768 characters, the longest path Windows has) and the decision, made
// ONCE at the first call and kept. The first call comes after the switch to the game folder (game_folder.h), never at start-up, because the
// folder is looked for beside the game. Not Windows: always "shaders/".
std::string const &ShaderFolder_ForThisExe();

// The log's one line for it: "shaders from shaders-snowbuild/ (the exe's own name)" or "shaders from shaders/"
std::string ShaderFolder_Words();
