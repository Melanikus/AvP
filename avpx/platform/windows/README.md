# platform/windows: Windows' answers

These files are how the game gets what it needs from Windows: a window and its messages, the keyboard, mouse and game pad, the
clocks, an OpenGL window, and the network's cryptography. The questions they answer are in `avpx/platform/shared/`.

| File | What it does |
|---|---|
| `avpx/platform/windows/win_proj.cpp` | Makes the game's window and holds its window procedure: the function Windows calls for every message (a key, a typed letter, the mouse's movement, the window coming to the front, the window closing). It also sizes the window. |
| `avpx/platform/windows/win_func.cpp` | The message pump: once a frame it takes the waiting messages from Windows and hands them on. While the game's window is not in front it waits there, except in a network game, which must go on. |
| `avpx/platform/windows/di_func.cpp` | Input. Once a frame it fills the game's arrays of keys that are down, and reads the mouse, the joystick and the game pad. |
| `avpx/platform/windows/mousecentreing.cpp` | A small thread that puts the mouse cursor back in the middle of the window every 10 milliseconds, so a click cannot land outside it. |
| `avpx/platform/windows/console_key.h` | Finds the key under Esc (the console's key) by its place on the keyboard, so it works on every keyboard layout. |
| `avpx/platform/windows/window_slot_game.cpp` | Asks Windows for the size of the screen and of a window's frame, for placing a test copy's window (`avpx/platform/shared/window_slot.h`). |
| `avpx/platform/windows/platform_time_win32.cpp` | The Windows body of `avpx/platform/shared/platform_time.h`: the clocks and the sleep. |
| `avpx/platform/windows/platform_debug_win32.cpp` | The Windows body of `avpx/platform/shared/platform_debug.h`: a line of text for a debugger. |
| `avpx/platform/windows/platform_gl_win32.cpp` | The Windows body of `avpx/platform/shared/platform_gl.h`: puts an OpenGL context (what OpenGL needs before it can draw) on the game's window. |
| `avpx/platform/windows/net_crypto_cng.cpp`, `net_crypto_cng_key.h` | The network's cryptography done by Windows' own library (CNG): hashes, key agreement, sealing a message, random bytes. It answers `avpx/engine/network/net_crypto.h`. |
| `avpx/platform/windows/net_server_key.cpp`, `net_server_key.h` | Reads the public key out of a server's certificate, using Windows' own certificate code. |
| `avpx/platform/windows/AvP.rc`, `resource.h`, `avp.ico` | The program's icon, and the small script that puts it into the program. |

A good file to start with is `avpx/platform/windows/win_proj.cpp`: nearly everything a player does reaches the game through its
window procedure, `WindowProc`.

## How it runs

At the start `WinMain` (`avpx/game/main/winmain.cpp`) calls `InitialiseWindowsSystem` (`avpx/platform/windows/win_proj.cpp`), which registers the window class and makes the game's window; the input start (`avpx/engine/core/io.cpp`) then calls `InitialiseRawInput`, which asks Windows for the mouse's raw movements. From then on Windows calls `WindowProc` for every message. A key message sets or clears a place in the array of Windows keys that `avpx/platform/windows/di_func.cpp` keeps; a typed letter goes on the queue the menus and the console read; a mouse movement is added to `xPosRelative` and `yPosRelative`; the window coming to or leaving the front sets `bActive` and lets go of every key. Once a frame the game's main loop (`avpx/game/main/winmain.cpp`) calls `CheckForWindowsMessages` (`avpx/platform/windows/win_func.cpp`), which hands every waiting message to `WindowProc`, and `ReadUserInput` (`avpx/engine/core/io.cpp`) calls the input reading in `di_func.cpp`, which turns the Windows keys, the mouse's movement and each connected game pad into the game's own arrays (`KeyboardInput`, `DebouncedKeyboardInput`, the mouse's place and speed, the pads' sticks). `mousecentreing.cpp`'s thread keeps the cursor in the window's middle meanwhile. The OpenGL program also makes its context on the window (`avpx/platform/windows/platform_gl_win32.cpp`) and swaps its buffers each frame.

```
WinMain -> InitialiseWindowsSystem (win_proj.cpp): the window
          avpx/engine/core/io.cpp   -> InitialiseRawInput (win_proj.cpp): raw mouse input
              |
Windows ----> WindowProc (win_proj.cpp)  for every message
              |   keys        -> IngameKeyboardInput_KeyDown / _KeyUp (di_func.cpp)
              |   letters     -> the queue the menus and console read
              |   mouse       -> xPosRelative, yPosRelative, mouse buttons
              |   focus lost  -> let go of every key; bActive false
              v
every frame:  CheckForWindowsMessages (win_func.cpp)   pumps the messages above
              ReadUserInput (avpx/engine/core/io.cpp) calls:
                DirectReadKeyboard (di_func.cpp)       Windows keys + pads -> KeyboardInput
                DirectReadMouse (di_func.cpp)          movement -> MouseX, MouseY, speed
              mousecentreing.cpp's thread             cursor back to the middle, 10 ms
```

## Good to know

- The program's start, `WinMain`, is not here. It is in `avpx/game/main/winmain.cpp`, which calls the same `Game_Main` that
  every system calls.
- Keys come from Windows' messages (in `win_proj.cpp`), not from DirectInput, though `di_func.cpp` keeps its old name and much
  switched-off DirectInput code. The mouse's movement comes from Windows' raw input, and the game pad is read with XInput.
- `platform_gl_win32.cpp` holds two bodies. The Direct3D 9 program gets one that only says "there is no OpenGL window", so that
  program never loads Windows' OpenGL library. The OpenGL program gets the real one. The real one asks for OpenGL 3.3 core
  profile and refuses to go on with anything older.
- `win_func.cpp`, `win_proj.cpp` and `mousecentreing.cpp` wrap all their code in `#ifdef _WIN32`, so they come out empty on any
  other system. `win_func.cpp` is in the Linux build's list too, where it adds nothing.
- `console_key.h` uses nothing of the game, so it has a test of its own (`tests/console_key_test.cpp`).
- `net_crypto_cng.cpp` checks every answer Windows gives and wipes every buffer that held a key before letting it go. Its top
  comment names two things to know about how CNG lays out a secret's and a key's bytes; read it before changing anything there.
- The Linux build never compiles this folder's Windows-only files. What Linux uses in their place is in `avpx/platform/linux/`.
