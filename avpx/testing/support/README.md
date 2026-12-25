# avpx/testing/support: testing helpers that are not Hudson's

Four small helpers for testing the game. They sit beside Hudson, the test bot in `avpx/testing/hudson/`, but
none of them is part of it, and each one says below when it runs.

| File | What it does | When it runs |
| --- | --- | --- |
| `avpx/testing/support/mark_key.cpp`, `mark_key.h` | The tester's mark key, F2. A tester who sees something odd presses it. The log gets one line, `MARK` and a number, saying when and where the player was and what they had, and the game saves its own screen as `mark-<number>.png` in the save folder. | In any game, while a level is being played. There is no switch. If the player has given F2 to one of their own controls, it does that instead. |
| `avpx/testing/support/mark_files.h` | The rules for a mark's files: which number comes next, that a picture is only ever written as a new file, that only the newest 20 pictures are kept, and that there is at most one mark a second. | Used by `mark_key.cpp`. |
| `avpx/testing/support/mark_png.h` | Puts the mark's words inside its picture, as text chunks in the picture's bytes and as an XMP packet that the file Properties of Windows show, so a picture sent alone still says which build, level and place it was. It only adds chunks, and it reads the picture as untrusted bytes. | Used by `mark_key.cpp`. |
| `avpx/testing/support/say_words.h` | Makes the words a person types after `SAY` safe to write into a log (plain characters only, at most 250), and writes the `MARK` line of a SAY mark. | Only with `-dev -saymarks`, through `avpx/testing/hudson/hudson_saymarks.cpp`. |
| `avpx/testing/support/sim_checksum.h`, `sim_checksum.cpp` | The checksum of the game's world: one number worked out from where everything is, its health, what each creature has decided, and the random numbers. Two runs of the same level should give the same number at the same frame, however the world is drawn. The frame where they differ is where to look. | Only with `-dev -simchecksum=N`: one line in the log every N frames. `-simnudge=F` and `-simlist=F` go with it, and the header explains both. |
| `avpx/testing/support/coop_reach.h` | Answers one question for the two-player walking test: can a player get to this room from where the players are, through doors that are open right now? It says that a route exists, never that a player walked it. | Only in a Hudson run, asked by `avpx/testing/hudson/hudson_strategies.cpp`. |

## How it runs

Nothing here starts by itself: the game's main loop calls each helper at its place. In `avpx/game/main/winmain.cpp` the loop calls `Mark_ReadKey` (`avpx/testing/support/mark_key.cpp`) once a frame, which notes the moment when F2 went down, and `SimChecksum_Frame` (`avpx/testing/support/sim_checksum.cpp`), which writes the checksum every N frames when asked. A Direct3D 9 program's draw (`avpx/renderer/shared/d3d_render.cpp`) calls `Mark_EndFrame` at the end of the frame, which takes the picture and writes the `MARK` line. The test program's own files (`avpx/testing/hudson/hudson_saymarks.cpp`, `avpx/testing/hudson/hudson_strategies.cpp`) use `say_words.h` and `coop_reach.h`.

```
the game's main loop, each frame
   |-- Mark_ReadKey ------> F2 down? note the moment (level, place, health, weapon)
   |-- SimChecksum_Frame -> every N frames: one number for the world, to the log
   v
the Direct3D 9 draw, end of frame
   '-- Mark_EndFrame -----> picture of the game's own screen (a new file, mark_files.h rules)
                            + the MARK line in the log (say_words.h for a SAY mark)
the test program's strategies --> coop_reach.h: can a player get to this room through open doors?
```

## Good to know

- Start with `avpx/testing/support/sim_checksum.h`. Its top comment explains the whole idea, the switches and
  what goes into the number.
- The switches for the checksum are read in `avpx/game/main/winmain.cpp`. They need `-dev`, the word that
  allows developer tools; without it they are left off and the log says so.
- `mark_key.cpp` saves its picture through Direct3D 9, so only the programs that draw with Direct3D 9 build
  it. In a program that draws with OpenGL, `avpx/renderer/shared/render_no_d3d.cpp` answers for it, and the
  key does nothing there.
- `mark_files.h`, `mark_png.h`, `say_words.h`, `coop_reach.h` and `sim_checksum.h` have no game code in them, so a unit
  test can run each alone: `tests/mark_files_test.cpp`, `tests/say_words_test.cpp`,
  `tests/coop_reach_test.cpp` and `tests/sim_checksum_test.cpp`.
- What comes from outside is treated as untrusted: the folder a mark's picture goes into, the words typed
  after `SAY`, and the room lists `coop_reach.h` reads (`tools/hudson/chains/<level>.rooms`; the `README.md`
  in that folder gives the format).
- A file belongs here, and not in `avpx/testing/hudson/`, when it is not Hudson's own code.
  `tools/check-hudson-asleep.ps1` counts every file with "hudson" in its path as Hudson's.
