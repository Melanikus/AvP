# Aliens versus Predator

The code of Aliens versus Predator (1999), kept alive: made safe, tested, and written so that someone can pick it up years from now.
AvPx compiles in several flavours and renderers (for example Windows x86 with Direct3D 9 or OpenGL, and Linux x86 or x64 with
OpenGL), and is designed to be easily brought to new platforms and renderers.
This work was paired with, and is pinned as a build in, [AVP_OpenInteng](https://github.com/Melanikus/AVP_OpenInteng): an enhanced
Open Inteng build with all of stock Inteng's features, multiple helper modes, mouse support and AvPx-only features for map makers. It
is also AvPx's editor for the sky map, water and weather effects.

**Aliens versus Predator was created by Rebellion, who own it.** Its source code is copyright (c) 1999-2000 Rebellion, may not be used for
commercial purposes, and comes with Rebellion's credit and licence: see `License.txt`.

**Note:** I went a bit far in some places.

![The Sulaco orbiting an ice moon in a simulated binary pulsar and black hole system, showing gravitational lensing](images/sulaco-black-hole.png)

*The Sulaco orbiting an ice moon in a simulated binary pulsar–black hole solar system, showing gravitational lensing.*

This build has every AvPx feature I wished I could have added while working with Barry on the 3D pipeline in the 2010s. AvPx draws
30 to 50 passes per frame for its stencil shadows (Carmack's reverse) and shaders, and brings a lot of new code for the sky, custom
water and more. The settings can switch the game back to its stock AvP look at any time.

Editing star systems and the map's "home" in the sky, adding water and rain, track objects that carry their riders, and the other
AvPx-only map features all live in [AVP_OpenInteng](https://github.com/Melanikus/AVP_OpenInteng)'s AvPx mode for map makers.

My work with Astro_Muppet/Python is in this build too: the shotgun, revolver, M79 grenade launcher, sniper rifle and Predator spear.

AvPx also changes alien and NPC behaviour a great deal, including a 3D A* grid pathfinder that lets aliens "auto-crawl" along walls.
All of it can be switched on and off.

Apart from the new weapons and the aliens' crawling, the gameplay is unchanged, and console commands or options can turn everything
back to stock AvP's look and behaviour.

## Where the code is

All of the game's own code is under `avpx/`, in six folders. Start with these.

| Folder | What is in it | A good place to start reading |
|---|---|---|
| `avpx/game/` | The game itself: what the player sees and does. | `avpx/game/main/winmain.cpp` (the game's start and its main loop), `avpx/game/main/game.cpp` (starting a level, and what happens each frame) |
| `avpx/engine/` | What the game stands on, and what any game of this kind would need. | `avpx/engine/files/chunk.cpp` (how a level file is read and written), `avpx/engine/world/module.cpp` (the rooms a level is made of) |
| `avpx/renderer/` | Drawing. | `avpx/renderer/shared/renderer.h` (the calls every renderer answers) |
| `avpx/platform/` | The operating system: windows, files, keys, time. | `avpx/platform/shared/platform.h` (what the game may ask of the system) |
| `avpx/shaders/` | The shader programs the renderers run on the graphics card. | `avpx/shaders/hlsl/` for Direct3D 9, `avpx/shaders/glsl/` for OpenGL |
| `avpx/testing/` | Code built into the game for testing it, not for playing it. | `avpx/testing/hudson/hudson.cpp` (the test player) |

Every folder under `avpx/` has its own README, and [`avpx/README.md`](avpx/README.md) describes them all. In short:

- **`avpx/game/`**
  - `main`: where the game starts, its main loop, starting a level, each frame.
  - `player`: movement, controls, the shoulder lamps, the statistics at a level's end.
  - `creatures`: the aliens and the other characters the game runs, and what they can see.
  - `alien-paths`: how the characters find their way through a level.
  - `weapons`: the guns and what they fire.
  - `level-objects`: doors, lifts, switches, things that break, the mission's objectives.
  - `levels`: loading a level, the lists of levels, saving and loading a game.
  - `hud`: the on-screen messages and the console.
  - `menus`: the menus and the online-play screens.
  - `effects`: marks and particles: blood, sparks, smoke, flames, flashes.
  - `weather-water`: rain, water, waterfalls and the sky.
- **`avpx/engine/`**
  - `core`: small things everything else uses, the frame clock, which build is running.
  - `files`: reading and writing levels, shapes, pictures and the settings file.
  - `maths`: vectors, matrices, angles, fixed-point numbers, random numbers.
  - `memory`: how the game asks for memory, and what happens when it runs out.
  - `world`: the rooms a level is made of, the objects in them, how things move and collide.
  - `sound`: playing sounds and music, loading sound files.
  - `film`: playing the game's films.
  - `text`: fonts, drawing text, the language's words.
  - `network`: multiplayer and online play.
- **`avpx/renderer/`**
  - `shared`: what every renderer uses, and the calls every renderer answers.
  - `direct3d9`: drawing with Direct3D 9.
  - `opengl`: drawing with OpenGL.
  - `none`: a renderer that draws nothing, for tests.
- **`avpx/platform/`**
  - `shared`: what the game may ask of the system.
  - `windows`: Windows' answers: the window, keyboard, mouse and pad.
  - `linux`: Linux's answers: files, time, threads, text.
- **`avpx/shaders/`**
  - `hlsl`: the shader programs for Direct3D 9.
  - `glsl`: the shader programs for OpenGL.
- **`avpx/testing/`**
  - `hudson`: the test player, a part of the game that plays it by itself so a run can be repeated and compared.
  - `support`: the testers' helpers.

The rule between them: `avpx/game/` may use `avpx/engine/`, `avpx/renderer/` and `avpx/platform/`. Code that is only for one system or one way of drawing
lives in that system's or renderer's folder, never in `avpx/game/`.

The other folders, at the top of the repository:

| Folder | What is in it |
|---|---|
| `tests/` | The unit tests and what they need. |
| `tools/` | The scripts that build, package and check the game. |
| `projects/` | The Visual Studio project files (`windows/`). Linux is built with CMake, from `CMakeLists.txt` and `cmake/`. |
| `dependencies/` | The libraries kept here as source. |
| `docs/` | The build guide and how online play works. |

Until 2026-12-18 the code was in its old folders: `3dc/`, `win32/`, `posix/` and `shaders/`. Pull request #482 moved every file
to the folders above. To see where a file went, run `git diff -M --name-status 2edd574c29 a8e0c04034`: git pairs 1126 of the 1129
files, and the three Visual Studio project files, which changed the most, show as removed and added.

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

An immense thank you to Barry Duncan for rescuing the game from abandonware in the early 2010s, and for his decoder work, which gave
us the first custom build with a 1:1 game experience. I'm forwarding the credits from Barry's page (now down, but kept by the Internet
Archive: [homepage.eircom.net/~duncandsl/avp](https://web.archive.org/web/2016/http://homepage.eircom.net/~duncandsl/avp/)) to the
rest of the team, whom I never met:

> "Big thanks to Melanikus (who is techically part of the "team"), blueshogun96, bassquake, Plagman, Visper, Clockface,
> l11l1VeNoM1l11l, dla and relnev, Aaron R. and anyone at the awesome Vogons forum who suggested bug fixes and everyone else who
> helped (sorry if I forgot anyone!)"

Thanks to Olde for keeping the community together for so long, and for making content and recording AvP's history for so many years.

Most of all, thanks to Mupp, who was patient with the hyperactive kid I was while I learned 3D Studio and who helped me take my first
steps into coding, which changed my life forever.

Finally, thanks to Rebellion for releasing the best AvP game ever made.
