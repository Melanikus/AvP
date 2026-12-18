# avpx/game: the game itself

This folder holds the rules of *Aliens versus Predator*: its creatures, weapons, player, levels and menus, and the text and pictures
drawn over the view. It stands on `avpx/engine/` (files, maths, sound, the shapes of the world) and is put on the screen by
`avpx/renderer/`.

Each sub-folder has a README of its own with a table of its most important files.

| Folder | What is in it | A good file to start with |
|---|---|---|
| `avpx/game/main/` | The game's start, its main loop, the work done every frame, and the list of what a game can be (species, difficulty, modes). | `avpx/game/main/game_main.h` |
| `avpx/game/levels/` | Turning a level file into a playable level, the lists of levels, custom maps, and saved games. | `avpx/game/levels/system.cpp` |
| `avpx/game/level-objects/` | The things a level's maker places in it: doors, lifts, switches, lights, moving platforms, pick-ups, and the places creatures come from. | `avpx/game/level-objects/bh_types.cpp` |
| `avpx/game/creatures/` | The creatures the computer plays (aliens, marines, predators and the rest): how each thinks, moves, attacks and dies. | `avpx/game/creatures/bh_alien.cpp` |
| `avpx/game/alien-paths/` | How creatures find their way through a level: the scent aliens follow, waypoints, and maps of floors, walls and ceilings. | `avpx/game/alien-paths/ALIEN-WAYS.md` |
| `avpx/game/player/` | The person playing: health, movement, keys and mouse, what is carried, vision modes, the marine's shoulder lamp. | `avpx/game/player/player.cpp` |
| `avpx/game/weapons/` | Every gun and its ammunition, the things guns fire (rockets, grenades, discs), and aiming. | `avpx/game/weapons/weapon_hooks.h` |
| `avpx/game/effects/` | Short-lived things to look at: blood, sparks, smoke, flames, marks left on walls, flashes of light. | `avpx/game/effects/particle.h` |
| `avpx/game/hud/` | What is drawn over the view while playing (health, ammunition, motion tracker, messages) and the console, where commands are typed. | `avpx/game/hud/hud.cpp` |
| `avpx/game/menus/` | Everything before and between levels: the menu pages, the intro, the loading screen, player profiles, the pages for online play. | `avpx/game/menus/menus.h` |
| `avpx/game/weather-water/` | The sky and the weather of a level: the sun and its shadows, stars and planets, rain, water surfaces, the view under water. | `avpx/game/weather-water/sun_light.h` |

## Good to know

- **Where the game starts.** `Game_Main` in `avpx/game/main/winmain.cpp` is the whole game from start to end. On Windows, `WinMain`
  in the same file calls it; on other systems `avpx/platform/linux/main_posix.cpp` does.
- **Files named `bh_...` are behaviours.** In this code every thing in a level (a creature, a door, a rocket) has a "strategy block":
  a small record saying what kind of thing it is and what it is doing. A `bh_` file holds the code for one kind.
  `avpx/game/level-objects/bh_types.cpp` is the one place that starts each kind and runs it every frame.
- **Files named `avpx_...` were not in the 1999 game.** They hold later additions (water, rain, things that ride on moving
  platforms). A level asks for them in a block of the level file called AVPXDATA, described in `avpx/game/levels/avpx_data.h`.
- **Many headers hold only rules and sums.** A header whose top comment says it holds plain sums or rules, with nothing from
  the rest of the game in them, can be built alone, so a small test program in `tests/` can try every case. For example,
  `avpx/game/weapons/revolver.h` is tried by `tests/revolver_test.cpp`, and `avpx/game/weapons/weapon_revolver.cpp` is the
  file that joins its sums to the game.
- **Files from outside are never believed.** A level file, a saved game, a player's profile, a typed console line and the
  command line can all hold anything, so each number is checked before it is used. The checks are in files such as
  `avpx/game/levels/save_checks.cpp`, `avpx/game/levels/avpx_data_rules.cpp` and `avpx/game/levels/level_numbers.h`. Do not take
  a check out to make a file load.
- **Old and new comments sit side by side.** The comments from 1999 are short and often carry only initials and a date. The
  newer ones are long and say what a file is for and why; read those first.
- **A few files talk to one renderer.** Parts of `avpx/game/weather-water/sun_light.cpp`,
  `avpx/game/weather-water/sun_casters.cpp` and `avpx/game/weather-water/underwater_view.cpp` are marked `USE_D3D9` and are
  built only with the Direct3D 9 renderer. `avpx/game/main/winmain.cpp` has one such mark too, round a command-line switch.
- **Three files are used by nothing in the game.** No file includes `avpx/game/hud/command.hpp` or
  `avpx/game/level-objects/dbdefs.h`, and only a test includes `avpx/game/alien-paths/npc_grid_tiles.h`.
