# avpx/testing: test code that is built into the game

The files here are part of the game's program, but they are for testing the game, not for playing it.
The biggest part is Hudson, a test bot that plays the game by itself so that a script can measure it.

| Folder | What is in it | A good file to start with |
| --- | --- | --- |
| `avpx/testing/hudson/` | Hudson, the test bot. It starts a level with nobody at the keyboard, does what it was asked (stand in rooms, walk a route, play the level on foot, fight, take pictures, make a film), writes what it found, and ends the game with a number a script can read. | `avpx/testing/hudson/hudson.cpp` (its top comment), then `avpx/testing/hudson/hudson_plan.h` |
| `avpx/testing/support/` | Small testing helpers that are not Hudson's: the tester's mark key (F2), the words of a SAY mark, a checksum of the game's world for comparing two runs, and a check of which rooms a player can reach. | `avpx/testing/support/sim_checksum.h` |

## What switches each part on

Nearly all of this code sleeps in a normal game. Each part wakes only when the game is started with certain
words on its command line. `-dev` is the word that allows any developer tool; without it the others do nothing.

| Started with | What wakes up | Where the switch is read |
| --- | --- | --- |
| `-dev -hudson` (both words) | A Hudson run: the bot plays, nobody else does. | `HudsonPlan_IsAskedFor` in `avpx/testing/hudson/hudson_plan.cpp` looks for the words; `Hudson_ReadCommandLine` in `avpx/testing/hudson/hudson.cpp` then sets `HudsonRunIsOn` |
| `-dev -saymarks` (both words) | SAY marks: a person plays, and Hudson's alien watcher only watches and writes notes. | `HudsonSayMarks_ReadCommandLine` in `avpx/testing/hudson/hudson_saymarks.cpp`; it sets `SayMarksAreOn` |
| `-dev -simchecksum=N` | Every N frames, one line in the log with a checksum of the world. | `avpx/game/main/winmain.cpp`; the sums are in `avpx/testing/support/sim_checksum.h` |
| nothing (always there) | The tester's mark key, F2, while a level is being played. Only the program that draws with Direct3D 9 has it. | `Mark_ReadKey` in `avpx/testing/support/mark_key.cpp` |

## Good to know

- The tests themselves are not in this folder. The unit tests are in `tests/` (for example
  `tests/hudson_plan_test.cpp` and `tests/sim_checksum_test.cpp`), and the scripts that start Hudson runs and
  read their results are in `tools/hudson/` (for example `tools/hudson/run-hudson.ps1`).
- A normal game must never run Hudson. A function of Hudson's that the game calls starts by doing nothing
  unless `HudsonRunIsOn` is true, and that is false for the whole of a normal game.
  `tools/check-hudson-asleep.ps1` is the check written to hold the code to this; its top comment gives the
  rules, and the script lists the few functions that are excepted, each with its reason.
- That check counts every file with "hudson" in its path as Hudson's code. So only Hudson's own files go in
  `avpx/testing/hudson/`, and a testing helper that is not Hudson's goes in `avpx/testing/support/`.
- Many files here say in their top comment that they "know nothing about the game". That is on purpose: a
  unit test can then run them alone, with made-up input.
