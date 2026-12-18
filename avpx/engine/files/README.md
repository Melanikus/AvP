# avpx/engine/files: reading and writing the game's files

Everything the game reads from disk or writes to it goes through here: level files, pictures, archives, the settings file and
the logs. A level file (`.rif`) is made of "chunks": named blocks of bytes, each saying its own size, which can hold more
chunks inside them. Most of the files in this folder are readers for one kind of chunk.

| File | What it does |
|---|---|
| `avpx/engine/files/chunk.hpp`, `chunk.cpp` | The chunk library. `Chunk` and `Chunk_With_Children` are the base of every reader, and here are the checks they all share: a size, a count or a name from the file is measured against the room its chunk really has. |
| `avpx/engine/files/mishchnk.cpp`, `mishchnk.hpp` | `File_Chunk`, the whole file as one chunk: it opens a level file, unpacks it, reads every chunk in it and works out the file's sums. It also writes a level file. |
| `avpx/engine/files/chunk_load.cpp`, `chunk_load.h`, `chunk_load.hpp` | The step after reading: `load_rif` loads a file and copies its shapes and pictures into the lists the engine draws from. `try_load_rif` does the same but hands a refused file back with no message. |
| `avpx/engine/files/chunk_shape.cpp`, `chunk_object.cpp`, `chunk_light.cpp`, `environment_chunk.cpp`, `hierarchy_chunk.cpp` | Readers for one kind of chunk each: shapes, objects and rooms, lights, the level's settings, jointed models. Their neighbours named `chunk_*.cpp`, `*_chunk.cpp`, `enum*.cpp` and `bitmap_names.cpp` follow the same pattern. |
| `avpx/engine/files/huffman.cpp`, `huffman.hpp` | Huffman packing (a way of making data smaller) and a checked unpacking, used for levels, saved games and text files. |
| `avpx/engine/files/FileStream.cpp`, `MemoryStream.cpp` | Reading and writing numbers and bytes, one in a file and one in a block of memory. Today only the network code uses `MemoryStream`. |
| `avpx/engine/files/FastFile.cpp` | Reads "fast files" (`.ffl`): archives that pack many of the game's files into one. `MurmurHash3.cpp` is the hash function it looks names up with. |
| `avpx/engine/files/RimLoader.cpp`, `bmp_picture.h`, `rim_edges.h`, `relief_map_file.h` | Pictures: the game's own `.rim` format, a strict `.bmp` reader, a fix for the edges of see-through parts, and the checks on a relief map file (a second picture for a texture, named `..._Normal.rim`, whose colours say which way each point of the surface faces). |
| `avpx/engine/files/ConfigFile.cpp` | Reads and writes the settings file, `AliensVsPredator.cfg`: headings, and named values under each (`Config_GetInt`, `Config_SetString` and the like). |
| `avpx/engine/files/utilities.cpp`, `save_folder.h`, `game_folder.cpp` | Opening the game's own files and the player's files (`avp_fopen`, `avp_open_userfile`), making the folder that holds settings, logs and saved games, and finding the game's folder from where the program is. |
| `avpx/engine/files/logString.cpp`, `log_files.h`, `level_log.cpp` | The game's log, `avp_log.txt`; keeping the logs of the last few runs; and a level's own error log, written beside the level so its maker can see why it did not load. |
| `avpx/engine/files/level_file_name.h`, `plain_file_name.h`, `plain_write.h`, `spelled_path.h` | Guards on names and on writing: a name from a level may not lead outside the game's folders, a typed name must be a plain file name, a file is never written through a link, and a path is spelled the way the disk spells it. |
| `avpx/engine/files/md5.c`, `sha256_stream.h`, `level_file_sum.h` | Sums that say exactly which file was loaded: MD5 for the log and for comparing copies of a level between machines, SHA-256 where a stronger proof is wanted. |

## Good to know

- **A level file can come from anyone, so nothing in it is trusted.** Never use a size, a count, a name or a position from a
  file before it has passed the checks in `chunk.hpp` (`ChildChunkFits`, `CountFitsChunk`, `CopyNameFromChunk` and their
  neighbours). A file that fails is refused, and the reason goes to the log.
- **Writing goes through `plain_write.h`.** It refuses to write through a link, so a planted link cannot make the game
  overwrite some other file. New code that writes a file should open it the same way.
- To follow a level from disk into the game, read in this order: `mishchnk.cpp` (the file), `chunk.cpp` (the chunks), one
  reader such as `chunk_shape.cpp`, then `chunk_load.cpp`.
- `chunk_load.h` is the header for C-style callers and `chunk_load.hpp` the one for C++ callers of the same file.
- Some headers' names do not match their `.cpp`: `oechunk.h` belongs to `chunk_map.cpp`, and `logstring.h` to `logString.cpp`.
- `avp_chunk.cpp`, `hierplace.cpp`, `strategy_chunk.cpp` and `path_chunk.cpp` read chunks that belong to this game rather than
  to any game: creature generators and player starts, placed models, the behaviours of level objects, and paths.
- `chunk_textures.cpp` was emptied and compiles to nothing; `chunk_textures.h` is still included by other files.
- `debuglog.cpp` and `dxlog.cpp` are older log writers. `dxlog.cpp` also holds what runs when an assert fires.
- `png_write.h` makes a PNG picture file with no outside library; the OpenGL renderer uses it for screenshots.
- `bmp_picture.h` and `rim_edges.h` are used by `avpx/renderer/shared/TextureManager.cpp`, which loads the pictures.
- MD5 is used here as a fingerprint, to tell one copy of a file from another. Where a proof is needed the code uses SHA-256.
