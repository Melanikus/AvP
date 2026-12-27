// game_main.h: the game's one way in, the same on every system. Written 2026-12-15 for the AvP port.
//
// WHAT IT IS. Game_Main is the whole game, from its start to its end: it reads the command line, starts the systems (the log, the
// settings, the window, the renderer, the sound, the network), shows the menus or starts the level a run asks for, plays it, and puts
// everything away. It was the body of WinMain; it moved out so that every system starts the game through the same code:
// - Windows: WinMain (winmain.cpp) keeps what Windows gives for the window's start, and calls it with Windows' command line.
// - POSIX (Linux, BSD, macOS): main() (avpx/platform/linux/main_posix.cpp) joins its arguments into one line the way Windows writes one, and calls it.
//
// THE COMMAND LINE is one line of words split by spaces, without the program's own name, exactly as Windows gives it to WinMain: every
// switch (-dev, -hudson, -renderheadless ...) is read from it as it always has been (command_line_word.h).
//
// WHAT IT GIVES BACK is the program's exit code: 0 in a normal game; a run's own code when a run ended it (hudson.h).

#ifndef GAME_MAIN_H
#define GAME_MAIN_H

// The game's whole run, from a command line: starts it, plays it and gives back the exit code (0 in a normal game, or the code a Hudson run ended with).
int Game_Main(char *commandLine);

#endif
