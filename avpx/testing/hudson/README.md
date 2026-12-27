# avpx/testing/hudson: Hudson, the test bot

Hudson is a part of the game that plays the game by itself, with nobody at the keyboard. A person cannot do
the same thing twice in exactly the same way, so a Hudson run starts a level, does what it was asked, writes
down what it found, and ends the game with a number (an exit code) that a script can read.

## When Hudson is active

Only when the game is started with both words `-dev` and `-hudson` on its command line, for example
(from `avpx/testing/hudson/hudson_plan.h`):

    AvPx.exe -dev -hudson level=derelict frames=300 seconds=600

- The test for the two words is `HudsonPlan_IsAskedFor` in `avpx/testing/hudson/hudson_plan.cpp`.
- `Hudson_ReadCommandLine` in `avpx/testing/hudson/hudson.cpp` runs at the very start of the game. If both
  words are there and the folder is allowed (see below), it sets `HudsonRunIsOn` to true. That is the only
  line that does.
- In a normal game `HudsonRunIsOn` is false from start to end. The functions of Hudson's that the game calls
  start by checking it, and do nothing when it is false. The few that are excepted are listed, each with its
  reason, in `tools/check-hudson-asleep.ps1`.
- `-hudson` without `-dev` does nothing; the log says why.
- A run is refused, with exit code 23 and nothing written, when the game's program is in a folder with
  "steamapps" in its path, unless the run also says `steam=yes` and nothing else on its command line is wrong
  (`HudsonPlan_FolderIsAllowed`).
- There is one second, smaller switch: `-dev -saymarks` sets `SayMarksAreOn`. Then a person plays as usual and
  only the alien watcher runs, to write notes. See `avpx/testing/hudson/hudson_saymarks.h`.

## The most important files

Each `.cpp` file has a `.h` file of the same name. The `.h` file's top comment says what the part is for.

| File | What it does |
| --- | --- |
| `avpx/testing/hudson/hudson.cpp`, `avpx/testing/hudson/hudson.h` | The centre. Decides whether this is a run, starts the level, does the run's work each frame, takes pictures, stops a run that is stuck or out of time, and writes the result. `hudson.h` lists every function the game calls and every exit code. |
| `avpx/testing/hudson/hudson_plan.cpp` | Reads the words after `-hudson` (`level=`, `frames=`, and many more) into a plan. Anything not exactly right stops the run before it starts and says which word was wrong. `hudson_plan.h` explains each word, with examples. |
| `avpx/testing/hudson/hudson_nav.cpp`, `avpx/testing/hudson/hudson_nav.h` | Walking through a level by itself: room after room (`nav=`), or along a route file (`route=`: walk here, press this switch). |
| `avpx/testing/hudson/hudson_nav_plan.cpp`, `avpx/testing/hudson/hudson_nav_plan.h`, `avpx/testing/hudson/hudson_nav_graph.cpp`, `avpx/testing/hudson/hudson_nav_graph.h`, `avpx/testing/hudson/hudson_nav_feel.cpp`, `avpx/testing/hudson/hudson_nav_feel.h` | The thinking behind the walking, with no game code in it: reading a route file, a map of spots it can stand on, and feeling the next metre ahead for walls. |
| `avpx/testing/hudson/hudson_nav_save.cpp`, `avpx/testing/hudson/hudson_nav_save.h` | Saves a run's map, its planned ways and the trail it walked as plain text. The game never reads these back. |
| `avpx/testing/hudson/hudson_grid.cpp`, `avpx/testing/hudson/hudson_grid.h`, `avpx/testing/hudson/hudson_grid_level.cpp`, `avpx/testing/hudson/hudson_grid_level.h` | A 3D grid of a whole level, in columns 300 mm square, for finding a way through it. `hudson_grid_level.cpp` is the one part that reads the real level. |
| `avpx/testing/hudson/hudson_play.cpp`, `avpx/testing/hudson/hudson_play.h`, `avpx/testing/hudson/hudson_play_steps.h`, `avpx/testing/hudson/hudson_play_ribbon.h` | Playing a level on foot (`play=yes`), as the real player, through the same fields the keyboard fills in. The steps file is checked in `hudson_play_steps.h`; `hudson_play_ribbon.h` makes the bands drawn on the floor that show its way. |
| `avpx/testing/hudson/hudson_strategies.cpp`, `avpx/testing/hudson/hudson_strategies.h` | Lists and looks at a level's "strategies": the game's word for things that do something, such as doors, switches and lifts. |
| `avpx/testing/hudson/hudson_lanes.cpp`, `avpx/testing/hudson/hudson_lanes.h`, `avpx/testing/hudson/hudson_supply.h` | The lane probe (`lanes=yes`): watches one alien come for a player who stands still, and writes a line for every frame. `hudson_supply.h` chooses where its next alien is made. |
| `avpx/testing/hudson/hudson_saymarks.cpp` | SAY marks (`-dev -saymarks`): the lane probe watching a game a person plays, and writing a mark when they ask. |
| `avpx/testing/hudson/hudson_vision.cpp`, `avpx/testing/hudson/hudson_vision.h` | Reads the pictures a frame is drawn from and counts what is missing (`vision=check`), so that nobody has to look. |
| `avpx/testing/hudson/hudson_video.cpp`, `avpx/testing/hudson/hudson_video.h`, `avpx/testing/hudson/hudson_video_writer.cpp`, `avpx/testing/hudson/hudson_video_writer.h`, `avpx/testing/hudson/hudson_film_raw.h` | A film of a run. `hudson_video.cpp` holds the timing rules, `hudson_video_writer.cpp` writes an MP4 with the video writer that comes with Windows, and `hudson_film_raw.h` is the plain file the Linux game writes instead. |
| `avpx/testing/hudson/hudson_clock.h` | The clock a run's timed steps count on: real time, or frames of 16 ms each under `-renderfixedtime`. |

## How it runs

Nothing here starts by itself: the game calls Hudson at fixed places, and each call does nothing unless a run is on. At the very start of the game `Hudson_ReadCommandLine` reads the plan and decides whether this is a run. Once the log can be written to, `Hudson_CheckBeforeStarting` checks everything about the run that can be checked, and starts the watchdog thread, which ends a run that is out of time, asked to stop, or stuck, and writes its result. Before the level loads, `Hudson_SetTheMode` sets how the world is drawn. Then, each frame, the game asks Hudson to press the keys (`Hudson_GunInput`, `Hudson_PlayInput`, `Hudson_NetInput`), to place the camera (`Hudson_PointTheCamera`), to take the pictures that are due once the frame is drawn (`Hudson_TakePictureIfDue`), and to do the rest of the frame's work (`Hudson_EndOfFrame`). `Hudson_LastThingBeforeExit` gives the exit code. The parts with no game code in them (the plan, the sums of the walking, the grid, the film's timing) are tried alone by the unit tests.

```
the game, once at the start
   |-- Hudson_ReadCommandLine ----> is this a run? read and check the plan
   |-- Hudson_CheckBeforeStarting -> checks, then the watchdog thread starts
   |-- Hudson_SetTheMode ---------> how the world is drawn (before the level loads)
the game, each frame of the level
   |-- Hudson_GunInput / PlayInput / NetInput -> the keys for this frame
   |-- Hudson_PointTheCamera -----> the camera goes where the marine is
   |-- (the game draws the frame)
   |-- Hudson_TakePictureIfDue ---> pictures and checks of the drawn frame
   '-- Hudson_EndOfFrame ---------> what the plan has due: walking, fight, lanes, film
the watchdog thread, beside the game
   '-- time up, stop file, frames stopped? -> the result file, and the run ends
the game, at the very end
   '-- Hudson_LastThingBeforeExit -> the exit code a script reads
```

## Good to know

- Start with the top comment of `avpx/testing/hudson/hudson.cpp`, then `avpx/testing/hudson/hudson_plan.h`.
- A run keeps its files in a folder of its own, `HudsonRun`, beside the game's program (`Hudson_RunFolder`),
  not in the player's save folder. Its result goes in `hudson-result.txt` there.
- New code here must keep the rule above: a function the game calls does nothing unless `HudsonRunIsOn` is
  true. `tools/check-hudson-asleep.ps1` is the check written for this, and it counts every file with "hudson"
  in its path as Hudson's. Put nothing in this folder that is not Hudson's.
- What comes from outside is checked before it is used: the command line, a route file (its format is in
  `avpx/testing/hudson/hudson_nav_plan.h`), and the step and room lists in `tools/hudson/chains/` (its
  `README.md` gives their format).
- The scripts that start runs are in `tools/hudson/` (`tools/hudson/run-hudson.ps1`). The unit tests of the
  parts with no game code are in `tests/`, for example `tests/hudson_grid_test.cpp`.
- `hudson_video_writer.cpp` is built for Windows only. The Linux film writer is
  `avpx/platform/linux/hudson_film_raw_posix.cpp`.
