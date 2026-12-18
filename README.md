# Aliens versus Predator

The code of Aliens versus Predator (1999), kept alive: made safe, tested, and written so that someone can pick it up years from now.
The game people play today is the Windows program with Direct3D 9. A Windows OpenGL program and Linux programs (OpenGL, 32-bit and
64-bit) are built and tested by the checks too; those are still a proof of concept.

**Aliens versus Predator was created by Rebellion, who own it.** Its source code is copyright (c) 1999-2000 Rebellion, may not be used for
commercial purposes, and comes with Rebellion's credit and licence: see `License.txt`.

> **This branch is a preview of the new folder layout.** The files are in their new folders, but nothing that names the old folders
> was updated yet, so this branch does not build. `README-PREVIEW.md` says more.

## Where the code is

All of the game's own code is under `avpx/`, in five folders. Start with these.

| Folder | What is in it | A good place to start reading |
|---|---|---|
| `avpx/game/` | The game itself: what the player sees and does. | `avpx/game/main/winmain.cpp` (the game's start and its main loop), `avpx/game/main/game.cpp` (starting a level, and what happens each frame) |
| `avpx/engine/` | What the game stands on, and what any game of this kind would need. | `avpx/engine/files/chunk.cpp` (how a level file is read and written), `avpx/engine/world/module.cpp` (the rooms a level is made of) |
| `avpx/renderer/` | Drawing. | `avpx/renderer/shared/renderer.h` (the calls every renderer answers) |
| `avpx/platform/` | The operating system: windows, files, keys, time. | `avpx/platform/shared/platform.h` (what the game may ask of the system) |
| `avpx/shaders/` | The shader programs the renderers run on the graphics card. | `avpx/shaders/hlsl/` for Direct3D 9, `avpx/shaders/glsl/` for OpenGL |

Inside them:

- **`avpx/game/`**: `main` (start, main loop, level flow), `player`, `creatures`, `alien-paths` (how the aliens find their way), `weapons`,
  `level-objects` (doors, lifts, switches, things that break), `levels` (loading, saving), `hud`, `menus`, `effects`, `weather-water`.
- **`avpx/engine/`**: `core`, `files` (level, shape and picture files), `maths`, `memory`, `world` (rooms and what is in them), `sound`, `film`
  (the game's videos), `text`, `network`.
- **`avpx/renderer/`**: `shared` (used by every renderer), `direct3d9`, `opengl`, `none` (draws nothing, for tests).
- **`avpx/platform/`**: `shared`, `windows`, `linux`.
- **`avpx/shaders/`**: `hlsl` (Direct3D 9), `glsl` (OpenGL).

The rule between them: `avpx/game/` may use `avpx/engine/`, `avpx/renderer/` and `avpx/platform/`. Code that is only for one system or one way of drawing
lives in that system's or renderer's folder, never in `avpx/game/`.

A sixth folder under `avpx/` is `avpx/testing/`: game code that exists for testing. The test player (`hudson/`) is a part of the game that plays it by itself, so a run can be repeated and compared; `support/` holds the testers' helpers.

The other folders, at the top of the repository:

| Folder | What is in it |
|---|---|
| `tests/` | The unit tests and what they need. |
| `tools/` | The scripts that build, package and check the game. |
| `projects/` | The Visual Studio project files (`windows/`). Linux is built with CMake, from `CMakeLists.txt` and `cmake/`. |
| `dependencies/` | The libraries kept here as source. |
| `docs/` | The build guide and how online play works. |

## Reading and changing the code

- **To find where something is done**, start from the folder that names it: a weapon is in `avpx/game/weapons/`, a door in
  `avpx/game/level-objects/`, how a level file is read in `avpx/engine/files/`. File names are the 1999 names; they did not change.
- **Every kind of thing in a level** (an alien, a door, a light) has a "behaviour". `avpx/game/level-objects/bh_types.cpp` lists them all
  and the code that starts and runs each one.
- **Comments say why, in plain words.** If something is not explained, that is a fault in the code: say so.
- **Everything that comes from outside is checked before it is used**: a level, a save, a settings file, a message from the network.
  New code that reads a file or a message does the same.
- **`CODING-STANDARD.md`** is how code is written here, and the checks hold it. **`REMOVED-CODE.md`** lists what was taken out of the
  1999 code and how to bring it back.
- **A change comes with its test**, and the test is seen to fail before the change makes it pass.

## Building it

From a clean copy, in PowerShell 7 (`pwsh`), with Visual Studio 2026 and its C++ tools installed:

```
git clone https://github.com/Melanikus/AvP.git
cd AvP
pwsh tools/install-msvc-pin.ps1
pwsh tools/build-and-package.ps1 -OutFolder <a folder>
```

The first build takes a while: vcpkg builds every library from its pinned source. No `.lib` or `.dll` is kept in this repository.
The game itself is `bin\AvPx.exe`, run beside Steam's own `bin\AvP_Classic.exe`, which it never replaces.

`docs/BUILD-GUIDE.md` has every step, what is pinned, and what to do when a tool or a library has moved on.

## Pull requests

A pull request into `avpx_main` runs three checks from `.github/workflows`: Game build, Tests and Snyk (the security scans). Take-outs
is run by hand: it breaks one thing at a time in a copy of the code and checks that the tests notice. If it fails, `tests/takeouts/README.md`,
under "When the Take-outs check fails", says what to do.

## Where to read next

- `docs/BUILD-GUIDE.md`: how to build this years from now, what's pinned, and what each check proves.
- `AGENTS.md`: notes for an AI working in this repository.
- `PLAYTEST.md`: playing a test build. `docs/online-play.md`: how online play works.
- `CODING-STANDARD.md`: how code is written here, and why. `REMOVED-CODE.md`: what was removed, and how to bring it back.
- `License.txt`: Rebellion's terms and the notices of the code that came after.

## Thanks

We are immensely thankful to Barry Duncan for the open-source Smacker and Bink decoders that play the game's videos. They are in
`dependencies/` as source, with their notices.
