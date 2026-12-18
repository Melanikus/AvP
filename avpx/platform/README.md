# platform: the operating system

The game does not talk to Windows or Linux directly where it can help it. It asks for a thing by one name (the time, a key, a
window), and each system has its own file that answers. This folder holds the questions and both sets of answers.

| Folder | What is in it | A good file to start with |
|---|---|---|
| [`avpx/platform/shared/`](shared/) | The questions: headers that say what the game may ask of the system, written once for every system. | `avpx/platform/shared/platform_time.h` |
| [`avpx/platform/windows/`](windows/) | Windows' answers: the window and its messages, keyboard, mouse and game pad, the OpenGL window, the clocks, and the network's cryptography done by Windows. | `avpx/platform/windows/win_proj.cpp` |
| [`avpx/platform/linux/`](linux/) | Linux's answers: the program's start, files, time, threads and text, the X11 window with its keyboard and mouse, and plain "not here yet" answers for what Linux does not have. | `avpx/platform/linux/main_posix.cpp` |

## What the game may ask, and where each system answers

All paths in this table are inside `avpx/platform/`, unless they start with `avpx/`.

| What the game asks | Asked through | Windows answers in | Linux answers in |
|---|---|---|---|
| What time is it, and wait a while | `shared/platform_time.h` | `windows/platform_time_win32.cpp` | `linux/platform_time_posix.cpp` |
| Show a line of text to someone debugging | `shared/platform_debug.h` | `windows/platform_debug_win32.cpp` | `linux/platform_debug_posix.cpp` |
| Write and compare text the way Microsoft's C library does | `shared/platform_text.h` | Windows' own C library | `linux/platform_text_posix.cpp` |
| Turn a number's bytes round | `shared/platform_bytes.h` | Windows' own C library | the compiler, inside the header itself |
| A window to draw in with OpenGL | `shared/platform_gl.h` | `windows/platform_gl_win32.cpp` | `linux/platform_window_x11.cpp` |
| The window, and what happened to it | `shared/platform.h` | `windows/win_proj.cpp`, `windows/win_func.cpp` | `linux/platform_window_x11_game.cpp` |
| Which keys are down, how far the mouse moved | `shared/platform.h`, `shared/input.h` | `windows/di_func.cpp`, `windows/mousecentreing.cpp` | `linux/platform_input_x11.cpp` |
| Where a test copy's window goes on the screen | `shared/window_slot.h` | `windows/window_slot_game.cpp` | nowhere: the call does nothing, and the desktop places the window |
| Windows' names for types, files and threads | `shared/os_header.h` | Windows' own headers | `linux/include/windows.h`, `linux/os_compat_posix.cpp` |
| Start the program | `avpx/game/main/game_main.h` | `avpx/game/main/winmain.cpp` | `linux/main_posix.cpp` |
| The network's cryptography | `avpx/engine/network/net_crypto.h` | `windows/net_crypto_cng.cpp` | `linux/platform_crypto_none.cpp`, which refuses every call |

## Good to know

- Linux has two programs: one with a window (X11 and OpenGL) and one with no window at all, used for tests. The table shows the
  files of the one with a window. The one without uses `avpx/platform/linux/platform_window_posix.cpp` and
  `avpx/platform/linux/platform_input_headless.cpp` instead, which answer "there is no window, no key is down".
- The newer headers in `shared/` (their names start with `platform_`) hand the game plain types and never name Windows, X11 or
  any other system. That is what lets the game's own code be written once. The two older ones, `platform.h` and `os_header.h`,
  still hand out Windows' type names.
- The split is not finished. Much of the game still calls Windows by Windows' own names. On Linux those names are answered by
  stand-ins (`avpx/platform/linux/include/windows.h`), which are meant to go, one by one, as each use moves behind a header in
  `shared/`. `avpx/platform/linux/POC-SHIMS.md` lists them.
- Online play is Windows-only today. The Linux files whose names end in `_none.cpp` answer every network call with a refusal;
  none of them pretends to work.
- Code that only one system can build belongs in that system's folder here, never in `avpx/game/`.
- Which files each program is built from is written in `cmake/avp_sources.cmake` (Linux) and in the Visual Studio projects in
  `projects/windows/` (Windows).
