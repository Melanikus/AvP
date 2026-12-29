# avpx/engine/files: reading and writing the game's files

Everything the game reads from disk or writes to it goes through here: level files, pictures, archives, the settings file and
the logs. A level file (`.rif`) is made of "chunks": named blocks of bytes, each saying its own size, which can hold more
chunks inside them. Most of the files in this folder are readers for one kind of chunk.

## The chunk library and the level file

| File | What it does |
|---|---|
| `avpx/engine/files/chunk.hpp`, `chunk.cpp` | The chunk library. `Chunk` and `Chunk_With_Children` are the base of every reader. The checks they all share are here too: a size, a count or a name from the file is measured against the room its chunk really has (`ChildChunkFits`, `ReadListCount`, `CopyNameFromChunk`), a place has to be inside the level (`CheckPlace`), and a bad value is either held to its bound with the log saying so (`FixPlace`, `FixTurn`, `FixSoundRange`, `ReportFixedValue`) or refuses the level (`RefuseTheLevelFor`). The registration macros `RIF_IMPLEMENT_DYNCREATE...` tell `DynCreate` which class reads which chunk name. |
| `avpx/engine/files/mishchnk.cpp`, `mishchnk.hpp` | `File_Chunk`, the whole file as one chunk: it opens a level file, unpacks it, reads every chunk in it and works out the file's sums. It also writes a level file. |
| `avpx/engine/files/huffman.cpp`, `huffman.hpp` | Huffman packing (a way of making data smaller) and a checked unpacking, used for levels, saved games and text files. |
| `avpx/engine/files/chunk_type.hpp`, `chunk_type.cpp` | The records the readers fill: points and directions (`ChunkVectorInt`, `ChunkVectorFloat`), polygons, a whole shape (`ChunkShape`), an object, an animation's frames and sequences, and their sums and copies. |
| `avpx/engine/files/chunk_load.cpp`, `chunk_load.h`, `chunk_load.hpp` | The step after reading: `load_rif` loads a file and copies its shapes and pictures into the lists the engine draws from. `try_load_rif` loads it the same way, but a file the loader refuses is let go of and gives `INVALID_RIFFHANDLE`, with nothing shown; `load_rif` shows its message and stops the game. `chunk_load.h` is for C-style callers, `chunk_load.hpp` for C++ ones. |
| `avpx/engine/files/chunk_object_name.hpp` | How long an object's name may be, and the safe copy of one out of a level file. |
| `avpx/engine/files/level_scale.h` | A level's scale, and every value it multiplies held to the bound that value has at a scale of 1. |
| `avpx/engine/files/level_file_sum.h` | Which level file a machine loaded: its size, MD5 and SHA-256 sums, and the sizes a level file may be. |
| `avpx/engine/files/dump_context.hpp` | `R_DumpContext`, somewhere text can be written, for printing the contents of chunks. |

## The readers, one kind of chunk each

| File | What it reads |
|---|---|
| `avpx/engine/files/chunk_shape.hpp`, `chunk_shape.cpp` | Shapes (`REBSHAPE`) and their parts: points, normals, polygons, texture corners, picture names, merge data, morphs, sub-shapes, animations and fragments. Every number that picks a place in a list is checked before the shape is used. |
| `avpx/engine/files/chunk_object.hpp`, `chunk_object.cpp` | Objects (`RBOBJECT`) and their header, notes, tracks and track sounds, and a module's data: what it can see, the modules next to it, its flags, zone and acoustics. |
| `avpx/engine/files/hierarchy_chunk.hpp`, `hierarchy_chunk.cpp` | Jointed models (`OBJCHIER`): each section's data and name, sets of other shapes, collections of them, detail-level distances and the model's box. |
| `avpx/engine/files/chunk_palette.cpp`, `chunk_palette.hpp` | Readers for the colour tables of an environment and its game modes: palettes (`ENVPALET`, and the named presets in `PRSETPAL` and `SETPALST`), texture lighting tables (`ENVTXLIT`) and the settings that make them (`TLTCONFG`), the 32768-entry colour lookup (`CLRLOOKP`), a game mode (`GAMEMODE`, its header `GMODHEAD`) and the pictures it brings in from another level file (`RIFCHILD`). |
| `avpx/engine/files/bitmap_names.cpp`, `bitmap_names.hpp` | The lists of picture names a level uses (`BMPNAMES`, `BMPLSTST`, `SHBMPNAM`), each picture with its flags, version, priorities and transparent colour; the version and extra data that go with a list (`BMNAMVER`, `BMNAMEXT`); pairs of matching images (`MATCHIMG`); and the sum of a picture file (`BMPMD5ID`). |
| `avpx/engine/files/chunk_sprites.cpp`, `chunk_sprites.hpp` | A sprite: its header (`SPRIHEAD`), the parts made for the PC, the Saturn and the PlayStation, and inside them the actions with their frames (`SPRACTIO`); also its size, reach, version and the scale and centre of each picture. |
| `avpx/engine/files/chunk_gsprites.cpp`, `chunk_gsprites.hpp` | All the sprites of a level (`RSPRITES`) and their header (`ASPRHEAD`). |
| `avpx/engine/files/animation_chunk.cpp`, `animation_chunk.hpp` | Texture animation (`TEXTANIM`): which polygons change their texture, in how many sequences of frames. The whole chunk is walked and checked before any of it is believed. |
| `avpx/engine/files/animation_objects.cpp`, `animation_objects.hpp` | How an object moves: its animation sequences (`OBANSEQS`, `OBANSEQC`) with a header, frames, time, speed and flags, and the compact list of all of them (`OBANALLS`). Checks that every frame has a place of its own and that start times only go forward. |
| `avpx/engine/files/chunk_light.cpp`, `chunk_light.hpp` | Lights: a set of lights (`LIGHTSET`, header `LTSETHDR`), one light (`STDLIGHT`), a light placed on an object (`PLOBJLIT`), the baked light colours of a shape (`SHPVTINT`), the ambient light (`AMBIENCE`) and light scales (`LITSCALE`). A bad brightness, range or place is put at the nearer end of what is allowed, and the log says so. |
| `avpx/engine/files/environment_chunk.cpp`, `environment_chunk.hpp` | The environment of a level (`REBENVDT`, header `ENDTHEAD`) and the small chunks inside it: the scale (`ENVSDSCL`, held from 1/16 to 16), the special objects (`SPECLOBJ`, which refuses two paths with one number), the echo (`ENVACOUS`), the sound folder (`SOUNDDIR`) and the sets of random textures (`RANTEXID`). |
| `avpx/engine/files/chunk_waypoint.cpp`, `chunk_waypoint.hpp` | Where aliens and marines can go: the waypoints of a module (`WAYPOINT`) with their boxes and links, and the master and slave chunks (`AIMODMAS`, `AIMODSLA`) that make several modules share one room in the AI. |
| `avpx/engine/files/chunk_sound.cpp`, `chunk_sound.hpp` | Sounds in a level: a sound placed in the world (`SOUNDOB2`) with its extra data (`SOUNDEXD`, `SOUNDNAM`), and a sound by number (`INDSOUND`). |
| `avpx/engine/files/enumsch.cpp`, `enumsch.hpp`, `enum_chunk.cpp`, `enum_chunk.hpp` | Named numbers for pictures: the list of them (`BMPENUMS`) and the chunk that holds them with its header (`REBENUMS`, `ENUMHEAD`). |
| `avpx/engine/files/hierplace.cpp`, `hierplace.hpp` | A hierarchy (a model with moving parts) placed in a level (`PLACHIER`): its data (`PLACHIDT`) and its sequences (`PLHISEQU`); refuses the level when its strategy is not a hierarchy's. |
| `avpx/engine/files/path_chunk.cpp`, `path_chunk.hpp` | A path of points through the level (`AVPPATH2`), with its number, flags and a list of points that must lie inside the level. |
| `avpx/engine/files/chunk_map.cpp`, `oechunk.h` | The two small chunks of the project data: a map block (`MAPBLOCK`) and a strategy (`STRATEGY`), each a fixed set of numbers and two texts. |
| `avpx/engine/files/chunk_dummy.cpp`, `chunk_dummy.hpp` | Dummy objects, markers placed in a level (`DUMMYOBJ`): their name, place, turn and box (`DUMOBJDT`) and a text from the modelling program (`DUMOBJTX`). |
| `avpx/engine/files/chunk_fragments.hpp`, `chunk_fragments.cpp` | Kinds of fragments (`FRAGTYPE`): what a thing breaks into, the shapes and how many of each, and the sound it makes. |
| `avpx/engine/files/strategy_chunk.hpp`, `strategy_chunk.cpp` | Strategies (`AVPSTRAT`): what each object does in the game, one class for each of about 30 kinds (doors, lifts, switches, missions, tracks and more). Each reads from a copy of its chunk and has to be exactly its own size. |
| `avpx/engine/files/avp_chunk.hpp`, `avp_chunk.cpp` | This game's own chunks: creature generators and their settings, player starts, power cables, the level's settings, decals and particle generators. |
| `avpx/engine/files/chunk_textures.cpp`, `chunk_textures.h` | `chunk_textures.cpp` was emptied and compiles to nothing; `chunk_textures.h` still says which folders pictures are looked for in. |

## Files, folders, logs and pictures

| File | What it does |
|---|---|
| `avpx/engine/files/FileStream.h`, `FileStream.cpp` | Reads and writes a file as bytes and numbers, from a loose file or from inside a fast file. A read that comes up short sets a flag, a file too big for the game's reading is refused, and writing goes through the plain write. |
| `avpx/engine/files/MemoryStream.h`, `MemoryStream.cpp` | The same reading and writing over a stretch of memory. Only the network code uses it. |
| `avpx/engine/files/FastFile.h`, `FastFile.cpp` | Finds the fast files (`.ffl`), archives that pack many of the game's files into one, reads the list of files in each into a table, and finds a file's place by its name. |
| `avpx/engine/files/MurmurHash3.h`, `MurmurHash3.cpp` | The MurmurHash3 hash functions, which the fast file table finds a name with. The original notice is kept. |
| `avpx/engine/files/input_file_size.h` | The most bytes a file the game reads may hold, so that every size and place in it fits the numbers the reading keeps them in. |
| `avpx/engine/files/bytes_read.h` | Reads a number or a plain structure out of a stretch of bytes. |
| `avpx/engine/files/ConfigFile.h`, `ConfigFile.cpp` | The settings file, `AliensVsPredator.cfg`: reading it, getting and setting a setting, saving it. |
| `avpx/engine/files/utilities.h`, `utilities.cpp` | Finding the save folder, the game's file-opening functions (`avp_fopen`, `avp_open_userfile`) with the plain-write and size rules, text and path helpers, the window title, the message box and exit. |
| `avpx/engine/files/save_folder.h` | How the save folder is made, and the rules a folder the level editor names has to meet. |
| `avpx/engine/files/game_folder.h`, `game_folder.cpp` | Chooses which folder the game reads from: when the program sits in a folder called `bin` and the folder above holds the game, that one. |
| `avpx/engine/files/level_file_name.h`, `plain_file_name.h`, `plain_name.h` | Whether a name may be opened: a name from a level file, a name typed for a file in the game's own folders, and the names the shader reads may open. None may lead outside its folder. |
| `avpx/engine/files/plain_write.h` | Opens a file to write it in a way that never writes through a link. |
| `avpx/engine/files/spelled_path.h` | Gives a path as the disk spells it, and refuses a name the disk holds twice in different capitals. |
| `avpx/engine/files/logString.cpp`, `logstring.h` | The game's log: a line waits in memory and the log's own thread writes it, an error is written at once, and a crash writes what is waiting. The player's names and folders are left out. |
| `avpx/engine/files/log_files.h` | Where the log is kept (`avp_log.txt` and the last five), what the crash lines say, and the rules for leaving names, folders and addresses out of every line. |
| `avpx/engine/files/level_log.h`, `level_log.cpp` | A level's own log, written beside the level when it fails to load or something in it is refused, and the cap on how many lines one file can make the game write. |
| `avpx/engine/files/dxlog.h`, `dxlog.cpp` | `dx_error.log`, and the assert and exit functions that write to it before the game ends. |
| `avpx/engine/files/debuglog.h`, `debuglog.hpp`, `debuglog.cpp` | The older log file type (`LogFile`, `lfprintf` and the like), which writes through the save folder. |
| `avpx/engine/files/RimLoader.h`, `RimLoader.cpp` | Reads a `.rim` picture, every size in the file checked before memory is spent on it, and holds each level to a limit on the bytes of pictures it opens. |
| `avpx/engine/files/bmp_picture.h` | Reads a `.bmp` picture for the level editor, refusing anything it does not fully understand. |
| `avpx/engine/files/rim_edges.h` | Gives each see-through texel of a picture the colour of the solid texels beside it, so smooth drawing leaves no outline. |
| `avpx/engine/files/relief_map_file.h` | What a hand-made relief map's `.dds` or `.rim` file has to be, checked before it is used, and the sums for its smaller copies. |
| `avpx/engine/files/png_write.h` | Writes a picture as a PNG file's bytes, with no outside library. |
| `avpx/engine/files/md5.h`, `md5.c` | MD5 sums, used as a fingerprint to tell one copy of a level file from another. The original notice is kept. |
| `avpx/engine/files/sha256_stream.h` | SHA-256 sums, fed in pieces as the bytes arrive, where a proof is wanted. |

A good file to start with is `avpx/engine/files/chunk.hpp`: it says what a chunk is and every check a reader makes.

## How it runs

The game asks `load_rif` (`avpx/engine/files/chunk_load.cpp`) for a level. `File_Chunk` (`avpx/engine/files/mishchnk.cpp`) opens
the file, checks its size, works out its sums from the very bytes it read, and unpacks it if it was packed
(`HuffmanDecompressChecked`, `avpx/engine/files/huffman.cpp`). Then it walks the chunks: each one's 8-letter name picks the class
registered for it, and `DynCreate` (`avpx/engine/files/chunk.cpp`) makes one. A chunk with children reads its children the same
way, each one first measured to fit inside its parent. A reader measures every count, size and name against the bytes its chunk
really has before it uses them. A bad value is either held to its bound, with the level's log saying so, or the level is refused
and the log says why. Once every chunk is read, each finishes its own step (`post_input_processing`), and `load_rif` copies the
shapes, pictures and objects into the lists the engine draws from. Everything else the game reads, such as fast files, pictures and
the settings file, goes through `FileStream` and the open functions in `utilities.cpp`, and everything it writes goes through
`plain_write.h`.

```
load_rif (chunk_load.cpp)
   |
   v
File_Chunk (mishchnk.cpp): size checked, sums, unpacked (huffman.cpp)
   |
   v  each chunk: an 8-letter name and its size, measured to fit (chunk.cpp)
DynCreate: the class registered for that name (RIF_IMPLEMENT_DYNCREATE...)
   |-- chunk_shape  chunk_object  chunk_light  strategy_chunk  avp_chunk ...
   |      every count, size and name checked before use (chunk.hpp)
   |      a bad value: held, and the log says so; or the level is refused
   v
post_input_processing: each chunk's own last step
   |
   v
copy_to_mainshapelist and the rest (chunk_load.cpp): the engine's lists
```

## Good to know

- **A level file can come from anyone, so nothing in it is trusted.** Never use a size, a count, a name or a position from a
  file before it has passed the checks in `chunk.hpp` (`ChildChunkFits`, `ReadListCount`, `CopyNameFromChunk` and their
  neighbours). A file that fails is refused, and the reason goes to the log.
- **Writing goes through `plain_write.h`.** It refuses to write through a link, so a planted link cannot make the game
  overwrite some other file. New code that writes a file should open it the same way.
- To follow a level from disk into the game, read in this order: `mishchnk.cpp` (the file), `chunk.cpp` (the chunks), one
  reader such as `chunk_shape.cpp`, then `chunk_load.cpp`.
- Some headers' names do not match their `.cpp`: `oechunk.h` belongs to `chunk_map.cpp`, and `logstring.h` to `logString.cpp`.
- `bmp_picture.h` and `rim_edges.h` are used by `avpx/renderer/shared/TextureManager.cpp`, which loads the pictures.
- MD5 is used here as a fingerprint, to tell one copy of a file from another. Where a proof is needed the code uses SHA-256.
