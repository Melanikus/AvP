# avpx/game/creatures: the creatures the computer plays

This folder holds the "AI" of the game: for each kind of creature the computer plays (an NPC), the code that decides what it does
each frame, and the tables of numbers that describe its body, its speed and its deaths.

| File | What it does |
|---|---|
| `avpx/game/creatures/bh_alien.cpp` | The alien: making one, and choosing each frame between its "near" and "far" behaviour. A good first read. |
| `avpx/game/creatures/bh_near.cpp` | What an alien does when the player can see the room it is in. Each state has a function of its own: wait, approach, attack, pounce, jump, retreat, wander and more. |
| `avpx/game/creatures/bh_far.cpp` | What an alien does out of sight: it is moved from room to room, hunting along the player's scent. Other creatures reuse parts of it. |
| `avpx/game/creatures/bh_ais.cpp` | Help that every creature shares: setting its speed and direction, noticing and getting round obstacles, firing a shot, and choosing a death or an attack that fits its wounds. |
| `avpx/game/creatures/bh_marine.cpp` | The computer-played marines. By far the largest file here. |
| `avpx/game/creatures/bh_predator.cpp` | The computer-played predator. |
| `avpx/game/creatures/bh_queen.cpp` | The alien queen. |
| `avpx/game/creatures/bh_xeno.cpp` | The xenoborg, a creature that fires laser beams. |
| `avpx/game/creatures/bh_facehugger.cpp` | The facehugger. |
| `avpx/game/creatures/bh_agun.cpp` | The sentry gun: a gun placed in a level that finds and shoots targets by itself. |
| `avpx/game/creatures/bh_corpse.cpp` | Turns a creature that has died into a body lying in the level. |
| `avpx/game/creatures/ai_sight.cpp` | The creatures' eyes: whether one can see its target. |
| `avpx/game/creatures/secstats.cpp` | Tables of the places on each creature's body that can be hit (pelvis, chest, head and so on), one table for each model. |

## Good to know

- **Near and far.** An alien in a room the player can see is "near": it is drawn and fully played. An alien out of sight is
  "far": it is not drawn, and it is moved from room to room. `bh_alien.cpp` chooses between the two every frame.
- **Most `bh_` files are one kind of creature.** Such a file holds the function that makes the creature and the one that runs
  it each frame, and most also hold the ones that save and load it. `avpx/game/level-objects/bh_types.cpp` calls them.
  `bh_near.cpp`, `bh_far.cpp` and `bh_ais.cpp` are shared code, not a creature.
- **Finding a way is not here.** How a creature gets from one place to another is in `avpx/game/alien-paths/`.
- **Data files.** `deaths.cpp` lists each creature's death animations, `movement.cpp` its top speed and how fast it gets there,
  `extents.cpp` its size for bumping into things, and `sequences.h` numbers its animations. They hold tables, not logic.
- **Two more behaviours.** `bh_paq.cpp` holds behaviour for the predator-alien and the queen, written a year before
  `bh_queen.cpp`. `bh_dummy.cpp` holds the dummy that the console's `DUMMY` command puts in front of the player.
- **Numbers from a saved game are checked.** `npc_file_checks.h` holds the checks on what a save file says about a marine or a
  predator, because a save file can be edited by anyone. `tests/npc_crashes_test.cpp` tries them.
- **The files are large and old.** Most were written between 1996 and 1998 and their comments are brief. Where a file was
  changed later, dated comments at its top list the changes.
