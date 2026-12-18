# avpx: the game's own code

Everything here is the game's own code. The libraries it uses, the build files, the tests and the tools are outside this folder, at
the top of the repository.

Five folders hold the game, and a sixth holds the game code that exists for testing.

| Folder | What is in it |
|---|---|
| [`game/`](game/) | The game itself: what the player sees and does. |
| [`engine/`](engine/) | What the game stands on, and what any game of this kind would need. |
| [`renderer/`](renderer/) | Drawing. |
| [`platform/`](platform/) | The operating system: windows, files, keys, time. |
| [`shaders/`](shaders/) | The shader programs the renderers run on the graphics card. |
| [`testing/`](testing/) | Game code that exists for testing. |

The rule between them: `game/` may use `engine/`, `renderer/` and `platform/`. Code that is only for one system, or for one way of
drawing, lives in that system's or renderer's folder, never in `game/`.

File names are the names the files had in 1999. They did not change, so a name found in an old note or forum post is still the name here.

## game/

| Folder | What is in it |
|---|---|
| [`game/main/`](game/main/) | Where the game starts, its main loop, starting a level, and what happens each frame. |
| [`game/player/`](game/player/) | The player: movement, controls, the grappling hook, the shoulder lamps, the statistics at a level's end. |
| [`game/creatures/`](game/creatures/) | The aliens, the facehugger, the queen and the other characters the game runs: what each does, and what it can see. |
| [`game/alien-paths/`](game/alien-paths/) | How the characters find their way through a level: the map of surfaces aliens can walk on, waypoints, far-off places. |
| [`game/weapons/`](game/weapons/) | The guns and what they fire: rockets, grenades, discs, bolts, the flamethrower, the scope, the pulse rifle's counter. |
| [`game/level-objects/`](game/level-objects/) | The things a level is built with: doors, lifts, fans, switches, things that break, the mission's objectives. |
| [`game/levels/`](game/levels/) | Loading a level and what it needs, the lists of levels, and saving and loading a game. |
| [`game/hud/`](game/hud/) | What is drawn over the game: the on-screen messages, and the console with its commands and variables. |
| [`game/menus/`](game/menus/) | The menus and their pages, the on-screen keyboard, the saved multiplayer settings, the online-play screens. |
| [`game/effects/`](game/effects/) | Marks and particles: blood, scorch and bullet marks, sparks, smoke, flames, muzzle flashes, the light of an explosion. |
| [`game/weather-water/`](game/weather-water/) | Rain, water, waterfalls and the sky: where rain falls and is kept out, where water meets the level, rings on water, the stars. |

## engine/

| Folder | What is in it |
|---|---|
| [`engine/core/`](engine/core/) | Small things everything else uses: lists, counted objects, which build is running, the frame clock, stopping on a failed self-check. |
| [`engine/files/`](engine/files/) | Reading and writing the game's files: levels and shapes (made of "chunks"), pictures, the settings file. |
| [`engine/maths/`](engine/maths/) | Vectors, matrices, angles, fixed-point numbers and their tables, and the game's random numbers. |
| [`engine/memory/`](engine/memory/) | How the game asks for memory, the pool a level's memory comes from, and what happens when memory runs out. |
| [`engine/world/`](engine/world/) | What a level is made of while it runs: the rooms ("modules"), the objects in them, and how things move and collide. |
| [`engine/sound/`](engine/sound/) | Playing sounds and music, and loading the sound lists, sound banks and the characters' voices. |
| [`engine/film/`](engine/film/) | Playing the game's films: cutscenes, the menu film and the video screens inside levels (Bink and Smacker files). |
| [`engine/text/`](engine/text/) | Fonts, drawing text, and the table of the language's words. |
| [`engine/network/`](engine/network/) | Multiplayer and online play: the messages, the other machines' characters, closing a connection safely, key exchange. |

## renderer/

| Folder | What is in it |
|---|---|
| [`renderer/shared/`](renderer/shared/) | What every renderer uses: the camera and each frame's drawing path, and `renderer.h`, the calls every renderer answers. |
| [`renderer/direct3d9/`](renderer/direct3d9/) | Drawing with Direct3D 9. |
| [`renderer/opengl/`](renderer/opengl/) | Drawing with OpenGL. |
| [`renderer/none/`](renderer/none/) | A renderer that draws nothing, for tests that need the game but no picture. |

## platform/

| Folder | What is in it |
|---|---|
| [`platform/shared/`](platform/shared/) | What the game may ask of the system, written once for every system. |
| [`platform/windows/`](platform/windows/) | Windows' answers: the window and its messages, keyboard, mouse and pad, the OpenGL window. |
| [`platform/linux/`](platform/linux/) | Linux's answers: files, time and threads, text, and the parts that are not built for Linux yet. |

## shaders/

| Folder | What is in it |
|---|---|
| [`shaders/hlsl/`](shaders/hlsl/) | The shader programs for Direct3D 9. |
| [`shaders/glsl/`](shaders/glsl/) | The shader programs for OpenGL. |

## testing/

| Folder | What is in it |
|---|---|
| [`testing/hudson/`](testing/hudson/) | Hudson, the test player: a part of the game that plays it by itself, so a run can be repeated and compared. |
| [`testing/support/`](testing/support/) | The testers' helpers: a key that marks a moment in the log with a picture, and a per-frame checksum of the world to compare two runs. |
