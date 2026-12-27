# platform/shared: what the game may ask of the system

These files are the questions the game may put to the operating system, each written once, by one name, for every system. The
answers are in `avpx/platform/windows/` and `avpx/platform/linux/`. Almost everything here is a header (a file of names and
promises with no working code of its own).

| File | What it is | Who answers it |
|---|---|---|
| `avpx/platform/shared/platform_time.h` | The game's clocks and its sleep: two millisecond clocks, a fine counter, the time of day. The one place the game asks what time it is. | `avpx/platform/windows/platform_time_win32.cpp`, `avpx/platform/linux/platform_time_posix.cpp` |
| `avpx/platform/shared/platform_debug.h` | One call that sends a line of text to whoever is debugging. A player never sees it. | `avpx/platform/windows/platform_debug_win32.cpp`, `avpx/platform/linux/platform_debug_posix.cpp` |
| `avpx/platform/shared/platform_text.h` | The text functions the game calls by their Microsoft names (`_snprintf`, `_stricmp` and others), with Microsoft's exact answers on every system. | Windows' own C library; `avpx/platform/linux/platform_text_posix.cpp` |
| `avpx/platform/shared/platform_bytes.h` | Turning a number's bytes round, for files that store numbers the other way. | Windows' own C library; elsewhere the compiler, inside this header |
| `avpx/platform/shared/platform_gl.h` | The OpenGL window as a renderer sees it: is there something to draw into, how big is it, show the picture, find a GL function. | `avpx/platform/windows/platform_gl_win32.cpp`, `avpx/platform/linux/platform_window_x11.cpp` |
| `avpx/platform/shared/platform.h` | The game's old platform header: the game's own numbers for every key and mouse button (`KEY_ID`), and the names of the window and input calls each system answers. | `avpx/platform/windows/win_proj.cpp`, `avpx/platform/windows/win_func.cpp`, `avpx/platform/windows/di_func.cpp`; the window and input files of `avpx/platform/linux/` |
| `avpx/platform/shared/input.h` | The array of keys that went down this frame, which every system's input file fills. | `avpx/platform/windows/di_func.cpp`; `avpx/platform/linux/platform_input_x11.cpp` or `avpx/platform/linux/platform_input_headless.cpp` |
| `avpx/platform/shared/gamepad_buttons.h` | A game pad's sixteen buttons as the game numbers them, and XInput's own numbers for them copied so no Windows header is needed; one pad's buttons are added to the sixteen, so a press on any pad counts. | `avpx/platform/windows/di_func.cpp`; read by `tests/gamepad_buttons_test.cpp` |
| `avpx/platform/shared/os_header.h` | Gives a game file Windows' names for plain data (`DWORD`, `BOOL`, `MAX_PATH`) on every system, so the file need not include the system's own Windows header itself. | Windows' own headers; the stand-in Windows header in `avpx/platform/linux/include/` |
| `avpx/platform/shared/window_slot.h`, `window_slot.cpp` | Works out where a test copy's window goes, so two copies of the game can run side by side on one screen. | `avpx/platform/windows/window_slot_game.cpp` asks Windows for the screen's size |

A good file to start with is `avpx/platform/shared/platform_time.h`: it is short, and its top comment explains the whole idea
(one name for the game, one body per system).

## How it runs

Nothing runs in this folder: a game file includes one of these headers and calls the name it finds there, and the program is built with exactly one body for each name. A Windows build links the files in `avpx/platform/windows/` (`avpx/platform/windows/platform_time_win32.cpp` for `avpx/platform/shared/platform_time.h`, `avpx/platform/windows/platform_gl_win32.cpp` for `avpx/platform/shared/platform_gl.h`, `avpx/platform/windows/di_func.cpp` for the input calls of `avpx/platform/shared/platform.h`); a Linux build links the files in `avpx/platform/linux/`. The one file here with working code, `avpx/platform/shared/window_slot.cpp`, takes numbers from the window file of the system (the screen's work area and the window frame's size) and gives back where a test copy's window goes. `avpx/platform/shared/gamepad_buttons.h` is read only by `avpx/platform/windows/di_func.cpp` and its test.

```
game file ---includes---> header here (platform_time.h, platform_gl.h, platform.h ...)
                              |  one name, one meaning
                              |
          the build links exactly one body for each name
            |                                         |
            v                                         v
  avpx/platform/windows/                    avpx/platform/linux/
  one body for each header                  one body for each header
  (Windows' own calls)                      (POSIX and X11 calls)
```

## Good to know

- `platform_time.h`, `platform_debug.h`, `platform_text.h`, `platform_bytes.h` and `platform_gl.h` are the newer headers. Each has
  a top comment that says why it exists and where its bodies are. `platform.h` and `input.h` are older and say much less.
- A newer header hands the game plain types only. `platform_gl.h`, for example, says nothing of X11 or Windows,
  so a renderer that includes it is written once. `platform.h` and `os_header.h` still hand out Windows' type names (`BOOL`,
  `RECT`); on Linux those come from stand-ins in `avpx/platform/linux/include/`.
- `platform_text.h` is not a convenience. Microsoft's `_snprintf` and the standard `snprintf` answer differently when the text
  does not fit, and this header gives Microsoft's answer on every system. Read its comment before swapping one for the other.
- `os_header.h` also defines `AVP_MS_LAYOUT`. It is written on a struct that is saved to a file or sent over the network, so its
  bytes are laid out the same way by every compiler.
- `window_slot.cpp` is the only `.cpp` file here, and it touches no system: numbers in, numbers out. That is why it
  can be tested by itself (`tests/window_slot_test.cpp`).
- The two millisecond clocks in `platform_time.h` are kept apart on purpose: one steps coarsely, one finely, and each caller
  keeps the one it always had.
