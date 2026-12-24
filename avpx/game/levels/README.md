# avpx/game/levels: loading a level, and saving the game

This folder holds the code that turns a level file into a level that can be played, the lists that say which levels exist, and the
saving and loading of a game in progress. A level file has the ending `.rif` and is made of "chunks": named blocks of data, one
after another.

| File | What it does |
|---|---|
| `avpx/game/levels/system.cpp` | Starts and ends a level: loads the level's file and the player's own files (`LoadRifFile`, `InitCharacter`), restarts a level, and unloads it. A short file, and a good first read. |
| `avpx/game/levels/projload.cpp` | The game's side of the level loader: it takes the chunks of a level file and makes the game's rooms ("modules"), shapes and pictures from them, and reads the records added after 1999 (`avpx_data.h`). |
| `avpx/game/levels/object_setup.cpp` | Turns the objects a level file lists (doors, switches, creatures, pick-ups) into the game's own objects with their behaviours, as the level starts. |
| `avpx/game/levels/npcsetup.cpp` | Loads the models of the creatures a level can make (`InitNPCs`), so each is ready before it is needed. |
| `avpx/game/levels/env_info.cpp` | The lists of levels for each species and for multiplayer, their names, and the functions that say which level loads next. |
| `avpx/game/levels/custom_maps.cpp` | Finds the level files players have added for single player, checks each one, and lists them for the menus. |
| `avpx/game/levels/savegame.cpp` | Saves the whole state of a level to a file and loads it back, one block for each object. |
| `avpx/game/levels/save_checks.cpp` | The checks on what a save file says. Its top comment explains why nothing in a save can be believed. |
| `avpx/game/levels/avpx_data.h` | Describes AVPXDATA: one extra chunk in a level file that holds the records added after 1999 (water, rain and others). |
| `avpx/game/levels/avpx_data_rules.cpp` | The checks every AVPXDATA record must pass before the game uses it, kept apart from the game so a test can try them. |
| `avpx/game/levels/level_numbers.h` | Sums on numbers from a level file, done so that no number, however large, gives an undefined answer. |
| `avpx/game/levels/model_needs.cpp` | The named parts each animated model must have (the tip of a gun, for example), checked as the model is built. |

## Good to know

- **The order of a level's start.** `system.cpp` opens the file; `projload.cpp` reads its chunks and, before it is done, has
  `npcsetup.cpp` load the creatures' models; then, as play starts, `object_setup.cpp` makes the objects
  (`create_strategies_from_list`). The reading of the chunks themselves is in `avpx/engine/files/`.
- **Level files and save files are hostile input.** Anyone can make or edit one, and players pass them around. Every size and
  number is checked before it is used: see `save_checks.cpp`, `level_numbers.h`, `avpx_data_rules.cpp` and `custom_map_name.h`.
  Do not remove a check to make a file load; a record that fails is left out and the log says why.
- **Saving is made safe in small headers.** `save_file_write.h` writes a new save beside the old one and swaps them only when
  all of it is written. `save_file_read.h` reads a save with its size checked. `save_level_record.h` stops a save being loaded
  onto another level, and `save_layout_map.h` makes the file the same on every build: the saved blocks are rewritten in one layout (the Windows 32-bit one).
- **A save is the game's records, in the Windows 32-bit layout.** The blocks are built in each build's own layout and rewritten in that one as the save is
  packed, and back as it is read (`save_layout_map.h`, `save_layout_convert.h`). A saved record that changes its layout, or holds a pointer or a long, needs its
  map there: read `save_layout_map.h` first.
- **AVPXDATA does not change how an older game reads the level.** A game that does not know the chunk keeps it as plain bytes,
  so one level file can be played with and without the additions. Bad AVPXDATA never stops a level: the record is left out.
- **Level names and lists.** `level_lists.h` says what each place on the multiplayer level row means, `level_kind.h` tells a
  single-player level file from a multiplayer one, and `level_switch.h` holds the rules of the `-n` command-line switch, which
  loads a named level directly.
- **`module_link_game.cpp` is in Debug builds only.** All of it is inside `#if debug`; it lets a level editor send links
  between rooms to the running game.
- **`shared_roll.h`** makes a die roll come out the same on every machine in a network game, so an object that can be in one
  of several places is in the same place for everyone.
