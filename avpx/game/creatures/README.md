# avpx/game/creatures: the creatures the computer plays

This folder holds the "AI" of the game: for each kind of creature the computer plays (an NPC), the code that decides what it does
each frame, and the tables of numbers that describe its body, its speed and its deaths.

There are 35 code files here. A good place to start is `AlienBehaviour` in `bh_alien.cpp`, then `MarineBehaviour` in `bh_marine.cpp`.

## How it runs

Every creature is a strategy block (the game's record of a thing that has a behaviour) with a block of its own data hung on it: an alien's `ALIEN_STATUS_BLOCK`, a marine's `MARINE_STATUS_BLOCK` and so on. The level file, a generator or a saved game makes the creature through its `Init...Behaviour` function, and every frame `avpx/game/level-objects/bh_types.cpp` calls its per-frame function (`AlienBehaviour`, `MarineBehaviour`, `PredatorBehaviour`, `QueenBehaviour`, `XenoborgBehaviour`, `FacehuggerBehaviour`, `PAQBehaviour`, `AutoGunBehaveFun`, `CorpseBehaveFun`, `DummyBehaviour`). That function first looks after what is the same wherever the creature is: its target (dropped when it is gone, looked for when it has none, and found by the kinds of thing that creature fights), what it suspects, whether it is on fire, and its health. Then it runs the function for the creature's present state. A creature in a room the player can see is "near": it has a display block, and its state function moves it, plays its animation and makes it fire. A creature out of sight is "far": it has none, and a timer only moves it from one AI module (room) to the next. A state function does not change the state itself. A marine's or a predator's returns what it asks for (`SRC_Request_Fire`, `PRC_Request_Withdraw` and so on) and a "SwitchState" function enters the new state; a marine's mission (wander, guard, follow a path, and so on) has such a function of its own. The alien's near states change the state in place. What a creature can see is answered by `NPCCanSeeTarget` in `ai_sight.cpp`.

When something hurts a creature, its `...IsDamaged` function takes the health off; when none is left, its `Kill...` function chooses a death from `deaths.cpp` (by the wounds and the side of the hit) and turns the creature into a corpse that plays it (`bh_corpse.cpp`). The body parts a hit can reach are listed in `secstats.cpp`. When a creature is made near, its size comes from `extents.cpp` and its speed from `movement.cpp`. Most creature files also hold the two functions that save and load a creature (`SaveStrategy_...`, `LoadStrategy_...`): its numbers are put in a save block whose layout is fixed in `avpx/game/levels/save_layout_map.h`, and what a saved game says is checked before it is used (`npc_file_checks.h`).

```
level file / generator / saved game -> Init...Behaviour       (bh_marine.cpp, bh_alien.cpp, ...)
          |
avpx/game/level-objects/bh_types.cpp, every frame
          |
XxxBehaviour(sbPtr)   target, suspicion, fire and health looked after   (ai_sight.cpp: can it see?)
          |
          +-- drawn ("near") -> its state function: moves, animates, fires
          |                     -> asks for a new state -> SwitchState enters it
          |                        (bh_near.cpp for the alien, the Execute_..NS_ functions for the rest)
          |
          +-- not drawn ("far") -> its far state function: moves it room to room on a timer
          |                        (bh_far.cpp for the alien, the Execute_..FS_ functions for the rest)
          |
a hit: XxxIsDamaged -> no health left: KillXxx -> corpse (bh_corpse.cpp)
          death from deaths.cpp, body parts from secstats.cpp
made near: size from extents.cpp, speed from movement.cpp
saved: SaveStrategy_Xxx / LoadStrategy_Xxx (most kinds)
```

## The files

| File | What it does |
|---|---|
| `avpx/game/creatures/bh_alien.cpp`, `bh_alien.h` | The alien: making one, its states (`AlienBhState`), and `AlienBehaviour`, which runs it each frame and chooses between its near and far behaviour; also its damage, death, and saving and loading. A good first read. |
| `avpx/game/creatures/bh_near.cpp`, `bh_near.h` | What an alien does when the player can see the room it is in. Each state has a function of its own: wait, approach, attack, pounce, jump, retreat, wander and more. |
| `avpx/game/creatures/bh_far.cpp`, `bh_far.h` | What an alien does out of sight: it is moved from room to room, hunting along the player's scent. It also holds the code the other creatures use to move from room to room out of sight and to choose the room to go to. |
| `avpx/game/creatures/bh_ais.cpp`, `bh_ais.h` | Help that every creature shares: setting its speed and direction, noticing and getting round obstacles (the avoidance code), firing a shot, and choosing a death or an attack that fits its wounds. |
| `avpx/game/creatures/bh_marine.cpp`, `bh_marine.h` | The computer-played marines, and the civilians, scientists and androids that use the same code. By far the largest file here: the marine's states, his missions, the squad that shares an alarm, his weapons, his senses, his face and voice, and saving and loading. |
| `avpx/game/creatures/bh_predator.cpp`, `bh_predator.h` | The computer-played predator: its weapons, its cloak, its states, its self-destruction, and saving and loading. |
| `avpx/game/creatures/bh_queen.cpp`, `bh_queen.h` | The alien queen. |
| `avpx/game/creatures/bh_paq.cpp`, `bh_paq.h` | An older behaviour for the predator-alien and the queen, written before `bh_queen.cpp`. |
| `avpx/game/creatures/bh_xeno.cpp`, `bh_xeno.h` | The xenoborg, a creature that fires laser beams and turns its body to follow its target. |
| `avpx/game/creatures/bh_facehugger.cpp`, `bh_facehugger.h` | The facehugger. |
| `avpx/game/creatures/bh_agun.cpp`, `bh_agun.h` | The sentry gun: a gun placed in a level that finds and shoots targets by itself. |
| `avpx/game/creatures/bh_corpse.cpp`, `bh_corpse.h` | Turns a creature that has died into a body lying in the level, and runs it until it is removed. |
| `avpx/game/creatures/bh_dummy.cpp`, `bh_dummy.h` | The dummy that the in-game console's `DUMMY` command puts in front of the player. |
| `avpx/game/creatures/ai_sight.cpp`, `ai_sight.h` | The creatures' eyes: whether one can see its target. |
| `avpx/game/creatures/deaths.cpp` | The death animations of each kind of creature, one list for each, and the code that finds the right one. |
| `avpx/game/creatures/movement.cpp` | The movement table: the top speed and acceleration of each kind of movement. |
| `avpx/game/creatures/extents.cpp`, `extents.h` | The body size of each kind of creature for bumping into things. |
| `avpx/game/creatures/secstats.cpp` | Tables of the places on each creature's body that can be hit (pelvis, chest, head and so on), one table for each model. |
| `avpx/game/creatures/sequences.h` | The numbers of the animations of each kind of model. |
| `avpx/game/creatures/npc_file_checks.h` | The checks on what a saved game says about a marine or a predator, because a saved game can be edited by anyone. `tests/npc_crashes_test.cpp` tries them. |

## Good to know

- **Near and far.** A creature in a room the player can see is "near": it is drawn and fully played. A creature out of sight is "far": it is not drawn, and it is moved from room to room. `bh_alien.cpp` chooses between the two every frame, and so does each other creature's per-frame function.
- **Most `bh_` files are one kind of creature.** Such a file holds the function that makes the creature and the one that runs it each frame, and most also hold the ones that save and load it. `avpx/game/level-objects/bh_types.cpp` calls them. `bh_near.cpp`, `bh_far.cpp` and `bh_ais.cpp` are shared code, not a creature.
- **Finding a way is not here.** How a creature gets from one place to another is in `avpx/game/alien-paths/`.
- **Data files.** `deaths.cpp` lists each creature's death animations, `movement.cpp` its top speed and how fast it gets there, `extents.cpp` its size for bumping into things, and `sequences.h` numbers its animations. They hold tables, not logic.
- **Numbers from a saved game are checked.** A saved game can be edited by anyone, so what it says about a marine or a predator goes through `npc_file_checks.h` before it is used.
- **The files are large and old.** Most were written between 1996 and 1998 and their comments are brief. Where a file was changed later, dated comments at its top list the changes.
