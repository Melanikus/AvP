# avpx/engine: what the game stands on

This folder holds the parts that any game of this kind would need, whatever its story: reading files, maths, memory, the rooms
and objects of a level, sound, films, text and the network. The game itself (the player, the creatures, the weapons, the menus)
is in `avpx/game/` and is built on what is here.

| Folder | What is in it | A good file to start with |
|---|---|---|
| [`avpx/engine/core/`](core/) | Small things nearly every other file uses: the header that brings in the engine's main names, the frame clock, lists and a hash table, objects that count their users, which build is running, and stopping the game on a failed self-check. | `avpx/engine/core/io.cpp` |
| [`avpx/engine/files/`](files/) | Everything read from or written to disk: level files and the "chunks" they are made of, pictures, archives, the settings file, the logs, and the checks on file names and on writing. | `avpx/engine/files/chunk.cpp` |
| [`avpx/engine/maths/`](maths/) | Vectors, matrices and angles in whole-number ("fixed-point") maths, the sine and cosine tables, and the game's random numbers. | `avpx/engine/maths/maths.cpp` |
| [`avpx/engine/memory/`](memory/) | How the game asks for memory, the pool a level's memory comes from, and what happens when memory runs out. | `avpx/engine/memory/our_mem.cpp` |
| [`avpx/engine/world/`](world/) | What a level is made of while it runs: the rooms ("modules"), the objects in them, shapes and animated models, and how things move, collide and see each other. | `avpx/engine/world/module.cpp` |
| [`avpx/engine/sound/`](sound/) | Playing sounds and music through OpenAL, loading sound files, and the characters' voices. | `avpx/engine/sound/psnd.h` |
| [`avpx/engine/film/`](film/) | Playing films: cutscenes, the film behind the menus and the video screens inside levels (Bink and Smacker files). | `avpx/engine/film/FmvCutscenes.cpp` |
| [`avpx/engine/text/`](text/) | The words of the chosen language, string classes and helpers, fonts and drawing text, and reading the command line's switches. | `avpx/engine/text/language.cpp` |
| [`avpx/engine/network/`](network/) | Multiplayer: hosting and joining, the messages, the other machines' characters, and online play through a relay server with its cryptography. | `avpx/engine/network/networking.h` |

## Good to know

- **Numbers are whole numbers.** The 1999 code does its maths in fixed point: 65536 stands for 1.0 (`ONE_FIXED` in
  `avpx/engine/core/system.h`), a full circle is 4096 steps, and a frame's length is counted so that 65536 is one second
  (`NormalFrameTime` in `avpx/engine/core/io.h`).
- **Two kinds of file live side by side.** Files from 1999 have short comments or none. Newer files, often small headers with
  one job (a check on a value from a file or from the network), start with a long comment that says why they exist. Many of
  those say they need nothing from the rest of the game, so that a test in `tests/` can run them alone.
- **What comes from outside is not trusted.** A level file, a picture, a saved game, the command line and a network message
  can all come from a stranger. The readers in `avpx/engine/files/` and `avpx/engine/network/` check sizes, counts, names
  and numbers before they use them. New code here has to do the same.
- **The line between engine and game is not sharp.** Some files here still know about the game's creatures and weapons, for
  example `avpx/engine/network/pldnet.cpp` and `avpx/engine/world/hmodel.cpp`.
- **A few files put nothing into the game today:** `avpx/engine/core/heap_tem.hpp` (nothing includes it),
  `avpx/engine/memory/mem3dc.c` (an old debug tool no build compiles), `avpx/engine/files/chunk_textures.cpp` (emptied; only
  its header is used) and `avpx/engine/network/net_pq_none.cpp` (only tests build it).
- **Two files are built for Windows only:** `avpx/engine/network/relay_list.cpp` and
  `avpx/engine/network/servers_yes_store.cpp`. The lists of what each program is built from are `cmake/avp_sources.cmake` and
  the Visual Studio projects in `projects/windows/`.
- Each sub-folder has its own README with a table of its most important files.
