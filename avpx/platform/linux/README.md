# platform/linux: Linux's answers

These files are how the game gets what it needs from Linux: its start, files, time, threads, text, a window with its keyboard
and mouse, and sound. Where Linux has no answer yet (online play, a game pad), a file here says so plainly instead of pretending.
The questions are in `avpx/platform/shared/`.

| Folder | What is in it | A good file to start with |
|---|---|---|
| [`avpx/platform/linux/include/`](include/) | Stand-ins for Windows' own headers (`windows.h`, `direct.h`, `shlobj.h` and others), so game files that still include them compile on Linux. Only `windows.h`, `windows_small_poc.h` and `corecrt_io.h` hold anything; the rest just pass on to `windows.h`. | `avpx/platform/linux/include/windows.h` |

## The files in this folder

Linux has two programs. `avp_gl` has a window and draws with OpenGL. `avp_headless` has no window at all.
Every file in this table is in `avpx/platform/linux/`.

| Files | What they do |
|---|---|
| `main_posix.cpp` | Where both programs start. It joins the command's words into one line, the way Windows hands them over, and calls the game. |
| `os_compat_posix.cpp` | The working code behind `include/windows.h`: Windows' file, time and thread calls, done with Linux's own. |
| `platform_name_finder.h` | Finds a file whatever its capital letters. The game asks for `pred_hud.rif`, the disk says `pred_hud.RIF`, and Linux tells the two apart where Windows does not. |
| `plain_write_posix.h` | Opens a file for writing safely: never through a link, and only in the folder that was asked for. It is the Linux half of `avpx/engine/files/plain_write.h`. |
| `platform_time_posix.cpp`, `platform_text_posix.cpp`, `platform_debug_posix.cpp` | The Linux bodies of the headers of the same names in `avpx/platform/shared/`: clocks, Microsoft's text functions, a debug line. |
| `platform_sound_posix.cpp`, `platform_sound_posix.h` | Chooses, before the game starts, whether sound goes to the sound card (ALSA) or to a silent stand-in, for a machine with no sound card or a test run. |
| `platform_window_x11.cpp` | `avp_gl` only. Makes the window and its OpenGL context with X11 and GLX, and answers `avpx/platform/shared/platform_gl.h`. It knows nothing of the game. |
| `platform_window_x11_game.cpp`, `platform_input_x11.cpp` | `avp_gl` only. The game's side of that window: closing, being in front, the mouse's movement, and the keys and mouse buttons. |
| `platform_x11.h`, `pointer_motion.h` | `avp_gl` only. The plain events the three X11 files pass each other, and the sums that turn the pointer's positions into mouse movement. |
| `platform_window_posix.cpp`, `platform_input_headless.cpp` | `avp_headless` only. The same names as the X11 files, each answering "there is no window" or "no key is down". |
| `platform_crypto_none.cpp`, `platform_enet_none.cpp`, `platform_relay_none.cpp` | The network's names for a game with no network: cryptography, the network library (ENet) and the list of online games. Each call that would do something refuses. |
| `not_on_this_system_posix.cpp` | A few more names that belong to things Linux does not have yet, such as the menu's text for game pad buttons. |
| `hudson_film_raw_posix.cpp` | Records a test run's pictures to a raw film file. It is the Linux twin of `avpx/testing/hudson/hudson_video_writer.cpp`. |
| `platform_start_posix.cpp` | An older start of the program. No build uses it; `main_posix.cpp` does this job now. |
| `POC-SHIMS.md` | A note listing which Windows names are stood in for, and what is meant to replace each. |

## Good to know

- The entry point is `main` in `avpx/platform/linux/main_posix.cpp`. It refuses a command line longer than Windows would ever
  hand over, because the game's readers were written for that limit.
- Which of the two sets of window and input files a program gets is decided in `cmake/avp_sources.cmake`. The two sets are
  never in one program.
- `include/windows.h` and `os_compat_posix.cpp` are a stand-in, not the design. Each Windows name in them is meant to go when
  its use in the game moves behind a header in `avpx/platform/shared/`. Do not add to them what could be a `platform_*.h` call.
- The folder `include/` must never be on a Windows build's include path. `include/windows.h` stops the build if it is.
- Only regular files are opened. A folder, a pipe or a device named by a level file is refused, and so are two names in one
  folder that differ only in capital letters.
- The window uses only the system's X11 and OpenGL libraries. It asks for OpenGL 3.3 core profile and is not made with anything
  older.
- Keys are found by their place on the keyboard, not by what the layout prints on them, so a key is the same key on every
  layout. Game pads and joysticks are not read on Linux yet.
- Everything that comes from X11 (a key number, a button, a position, a size) is checked before the game uses it.
- A `_none.cpp` file is meant to be deleted the day the real thing is built for Linux. The linker will then complain that the
  names are defined twice, which is the reminder.
- `pointer_motion.h` uses nothing of X11 or the game, so it has a test of its own (`tests/pointer_motion_test.cpp`).
