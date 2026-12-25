# avpx/game/main: the game's start and its main loop

This folder holds the code that starts the game, runs it frame after frame, and ends it. It also holds the header that says what a
game can be: which species is played, how hard it is, and which mode it is in.

| File | What it does |
|---|---|
| `avpx/game/main/game_main.h` | Declares `Game_Main`, the one way into the game on every system. Its comment explains the command line and the exit code. Start here. |
| `avpx/game/main/winmain.cpp` | `Game_Main` itself: it reads the command line, starts the log, the settings, the window, the renderer, the sound and the network, shows the menus or loads a level, plays it, and puts everything away. The Windows entry `WinMain` is in this file too. |
| `avpx/game/main/game.cpp` | The game once a level is chosen: `InitGame` sets the game up, `StartGame` starts a level, and `UpdateGame` does one frame's work (creatures, objects, the player, time). |
| `avpx/game/main/gamedef.h` | The description of a game that most other files read: game modes, species, difficulty, languages, and the one record (`AvP`) that holds them. |
| `avpx/game/main/gameflow.cpp` | What is left of the 1999 mission flow: the list of special objects in the story levels (lift overrides, the self destruct, data logs) and `InitGameFlowSystem`, which gives a new game its first mission for each species. The part that ran between two levels is switched off (`#if 0`), and no other file calls what remains. |
| `avpx/game/main/gameflow.h` | The lists `gameflow.cpp` uses: each species' missions and the numbered lifts. |

## How it runs

`Game_Main` (`avpx/game/main/winmain.cpp`) does the same steps in the same order on every system. First `Hudson_ReadCommandLine` decides whether this is a test run, then the log is made, the game's edition is found (`DetermineGameVersion` in `avpx/game/main/game.cpp`), the settings are read, and every switch of the command line is read as a whole word. `InitGame` puts the game's state to its defaults; the window, the system, the network and the sound are started. The menus (`AvP_MainMenus`) run until a level is chosen, and then `StartGame` makes everything of the level that the game needs from its file. While the level is played, `UpdateGame` does one frame's work, the world is drawn, and `FlipBuffers` shows it. When the level ends the level is let go of (`Destroy_CurrentEnvironment`) and the menus come back. At the very end `Hudson_LastThingBeforeExit` gives the exit code, which is 0 in a normal game.

```
Game_Main
   |-- Hudson_ReadCommandLine: a test run or not?   log, edition, settings, switches
   |-- InitGame ------------> the game's state to its defaults   (game.cpp)
   |-- window, system, network, sound started
   |-- AvP_MainMenus -------> until a level is chosen
   |      StartGame -------> the level made from its file   (game.cpp)
   |      each frame: UpdateGame, draw the world, FlipBuffers
   |      the level ends: Destroy_CurrentEnvironment, back to the menus
   '-- Hudson_LastThingBeforeExit -> the exit code
```

## Good to know

- **Entry points.** On Windows the program starts at `WinMain` in `avpx/game/main/winmain.cpp`, which calls `Game_Main`. On other
  systems `main()` in `avpx/platform/linux/main_posix.cpp` calls the same `Game_Main`. The few lines only Windows needs are marked
  `_WIN32`.
- **The command line is checked.** Every switch (a word starting with `-`) is read as a whole word, and a name or number that is
  too long or out of range is refused. The long comment at the top of `winmain.cpp` tells what many of the switches do.
- **One frame, in order.** `UpdateGame` in `game.cpp` is the place to read to see what happens each frame: the player's keys are
  read, the scent the aliens follow is spread, every object's behaviour runs, the player is looked after, things are moved, and
  sounds are played.
- **`gamedef.h` is included by more than a hundred files.** A change to it rebuilds most of the game.
