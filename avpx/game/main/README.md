# avpx/game/main: the game's start and its main loop

This folder holds the code that starts the game, runs it frame after frame, and ends it. It also holds the header that says what a
game can be: which species is played, how hard it is, and which mode it is in.

| File | What it does |
|---|---|
| `avpx/game/main/game_main.h` | Declares `Game_Main`, the one way into the game on every system. Its comment explains the command line and the exit code. Start here. |
| `avpx/game/main/winmain.cpp` | `Game_Main` itself: it reads the command line, starts the log, the settings, the window, the renderer, the sound and the network, shows the menus or loads a level, plays it, and puts everything away. The Windows entry `WinMain` is in this file too. |
| `avpx/game/main/game.cpp` | The game once a level is chosen: `InitGame` sets the game up, `StartGame` starts a level, and `UpdateGame` does one frame's work (creatures, objects, the player, time). |
| `avpx/game/main/gamedef.h` | The description of a game that most other files read: game modes, species, difficulty, languages, and the one record (`AvP`) that holds them. |
| `avpx/game/main/gameflow.cpp` | The 1999 mission flow: the list of special objects in the story levels (lift overrides, the self destruct) and what is updated when the game goes from one level to the next. |
| `avpx/game/main/gameflow.h` | The lists `gameflow.cpp` uses: each species' missions and the numbered lifts. |

## Good to know

- **Entry points.** On Windows the program starts at `WinMain` in `avpx/game/main/winmain.cpp`, which calls `Game_Main`. On other
  systems `main()` in `avpx/platform/linux/main_posix.cpp` calls the same `Game_Main`. The few lines only Windows needs are marked
  `_WIN32`.
- **The command line is checked.** Every switch (a word starting with `-`) is read as a whole word, and a name or number that is
  too long or out of range is refused. The top of `winmain.cpp` lists the switches and what each does.
- **`gamedef.h` is included by a great many files.** A change to it rebuilds most of the game, and a change to a record's layout
  there can change what a saved game holds.
- **`winmain.cpp` includes a Direct3D 9 header** for its Windows parts; the rest of this folder names no renderer.
