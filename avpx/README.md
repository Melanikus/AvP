# avpx: the game's own code

Everything here is the game's own code. The libraries it uses, the build files, the tests and the tools are outside this folder, at
the top of the repository.

Five folders hold the game, and a sixth holds the game code that exists for testing. Every folder here has its own README.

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
| [`game/main/`](game/main/) | The game's start, its main loop, the work done every frame, and the header that says what a game can be. |
| [`game/player/`](game/player/) | The player's own character: health, movement, keys and mouse, what is carried, vision modes, and the marine's shoulder lamp. |
| [`game/creatures/`](game/creatures/) | The creatures the computer plays: how each kind thinks, moves, attacks and dies, with the tables that describe its body. |
| [`game/alien-paths/`](game/alien-paths/) | How creatures find their way: the 1999 scent and waypoints, and the later maps of floors, walls and ceilings. |
| [`game/weapons/`](game/weapons/) | Every weapon and its ammunition, the steps a weapon goes through, the things that fly once fired, and aiming. |
| [`game/level-objects/`](game/level-objects/) | The things placed in a level: doors, lifts, switches, lights, moving platforms, pick-ups, and the places creatures come from. |
| [`game/levels/`](game/levels/) | Turning a level file into a playable level, the lists of levels, custom maps, and saving and loading a game. |
| [`game/hud/`](game/hud/) | What is drawn over the view while playing, and the console where commands and settings are typed. |
| [`game/menus/`](game/menus/) | The menu pages, the intro, the loading screen, player profiles, and the pages for playing over the network. |
| [`game/effects/`](game/effects/) | Short-lived things the player sees: blood, sparks, smoke, flames, marks left on walls, and flashes of light. |
| [`game/weather-water/`](game/weather-water/) | The sun and its shadows, the sky's stars and planets, rain, water surfaces, and the view under water. |

## engine/

| Folder | What is in it |
|---|---|
| [`engine/core/`](engine/core/) | Small things nearly every file uses: the include-all header, the frame clock, list and hash table templates, counted objects, build identity, and stopping on a failed self-check. |
| [`engine/files/`](engine/files/) | Reading and writing the game's files: level files and their chunks, pictures, archives, the settings file, the logs, and the checks on names and writing. |
| [`engine/maths/`](engine/maths/) | Fixed-point maths for vectors, matrices and angles, the sine and cosine tables with safe ways into them, and the game's random numbers. |
| [`engine/memory/`](engine/memory/) | How the game asks for memory, the pool a level's data comes from, and stopping with a message when memory runs out. |
| [`engine/world/`](engine/world/) | The running level: modules (rooms), display and strategy blocks, shapes, jointed animated models, movement and collisions, and line of sight. |
| [`engine/sound/`](engine/sound/) | Playing sounds and music through OpenAL, loading WAV files and the sound bank, the characters' voices, and the level music's rules. |
| [`engine/film/`](engine/film/) | Playing Bink and Smacker films: cutscenes, the film behind the menus and the video screens inside levels. |
| [`engine/text/`](engine/text/) | The language file's strings, two string classes and string helpers, word wrapping, two sets of fonts, and reading command-line switches. |
| [`engine/network/`](engine/network/) | Multiplayer: hosting and joining over ENet, the game's messages, ghosts of other machines' characters, and sealed online play through a relay server. |

## renderer/

| Folder | What is in it |
|---|---|
| [`renderer/shared/`](renderer/shared/) | Drawing code built with every renderer: what to draw each frame, the polygon lists, lighting and shadow sums, and renderer.h, the calls every renderer answers. |
| [`renderer/direct3d9/`](renderer/direct3d9/) | Drawing with Direct3D 9. |
| [`renderer/opengl/`](renderer/opengl/) | The OpenGL 3.3 renderer (render_gl.cpp and its helpers), built into avp_gl on Linux and AvPxGL on Windows. |
| [`renderer/none/`](renderer/none/) | The renderer that draws nothing, for a game with no screen; only the Linux program avp_headless links it. |

## platform/

| Folder | What is in it |
|---|---|
| [`platform/shared/`](platform/shared/) | The questions: headers that say what the game may ask of the system (time, text, debug line, OpenGL window, keys, Windows type names), written once. |
| [`platform/windows/`](platform/windows/) | Windows' answers: the window and its messages, keyboard, mouse and game pad, the clocks, the OpenGL window, the network's cryptography, the icon. |
| [`platform/linux/`](platform/linux/) | Linux's answers: the start, files, time, threads, text, sound choice, the X11 window and input, and plain refusals for what Linux lacks. |

## shaders/

| Folder | What is in it |
|---|---|
| [`shaders/hlsl/`](shaders/hlsl/) | The 80 Direct3D 9 shader files in HLSL (41 pixel, 28 vertex, 11 shared .fxh pieces); their comments explain each effect. |
| [`shaders/glsl/`](shaders/glsl/) | The OpenGL translations of those shaders, 69 files named like the HLSL file plus .glsl, read by the OpenGL renderer's main loader. |

## testing/

| Folder | What is in it |
|---|---|
| [`testing/hudson/`](testing/hudson/) | Hudson, the test bot that plays the game by itself; it runs only when the game is started with both -dev and -hudson (HudsonRunIsOn). |
| [`testing/support/`](testing/support/) | Testing helpers that are not Hudson's: the F2 mark key, SAY mark words, the world checksum for comparing runs, and the co-op room reach check. |
