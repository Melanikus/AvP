# avpx/game/level-objects: the things placed in a level

This folder holds the code for what a level's maker puts in a level besides its walls: doors, lifts, switches, lights, moving
platforms, pick-ups, sounds, and the places creatures come out of. Each kind has a "behaviour": a function that sets one up when
the level loads and a function that runs it every frame.

| File | What it does |
|---|---|
| `avpx/game/level-objects/bh_types.cpp` | The one place that knows every kind of behaviour in the game: the code that starts each (`EnableBehaviourType`) and runs each every frame (`ObjectBehaviours`), and how one object asks another to change state (`RequestState`). The doors that open when someone comes near are here too. Read this first. |
| `avpx/game/level-objects/bh_types.h` | The records of the things `bh_types.cpp` looks after itself (the doors that open when someone comes near, simple animations, the "database" objects a player can operate) and the player's main record, `PLAYER_STATUS`. The numbered list of behaviour kinds itself (`AVP_BEHAVIOUR_TYPE`) is in `avpx/engine/world/strategy_def.h`. |
| `avpx/game/level-objects/pvisible.cpp` | Decides for each object whether the player can see its room ("near") or not ("far"). It also holds the plain objects of a level: pick-ups, and things that can be broken or blown up. |
| `avpx/game/level-objects/bh_binary_switch.cpp` | A switch with two states, on and off, that sends a request to its targets when it changes. |
| `avpx/game/level-objects/bh_link_switch.cpp` | A switch that goes on only when a set of other switches are all on. |
| `avpx/game/level-objects/bh_switch_door.cpp` | A door that a switch opens and closes. |
| `avpx/game/level-objects/bh_lift.cpp` | The closed lifts: what stands inside is moved from one lift station to another in the same level. `bh_platform_lift.cpp` holds the open platform lifts, and `bh_lift_door.cpp` the lifts' doors. |
| `avpx/game/level-objects/bh_track.cpp` | A "track object": a thing that moves along a path its maker drew, such as a sliding platform. `track.cpp` holds the path itself: its sections, its sounds and its saving. |
| `avpx/game/level-objects/bh_generator.cpp` | A generator: a place that makes new creatures while the level is played, and the timing of the hive that sends them. |
| `avpx/game/level-objects/no_aliens_word.h` | The developer's word `-dev -noaliens`: the level's generators make no alien (the ones the level places stay), only in a game nobody else can be in, and the log line that says what stays. |
| `avpx/game/level-objects/bh_light.cpp` | A light placed in a level, which can strobe, flicker, change colour, be switched on and off, and be broken. |
| `avpx/game/level-objects/bh_placed_hierarchy.cpp` | An animated model placed in a level, with its animations and sounds. |
| `avpx/game/level-objects/missions.cpp` | The objectives of a level, which its switches and triggers show, complete or reset. |
| `avpx/game/level-objects/avpx_parent.h` | "Set Parent": a placed object follows a track object as if bolted to it. A later addition; its comment explains the whole idea. |

## Good to know

- **Objects find each other by name.** A switch names the door it opens; a creature's death names the switch it sets off. A name
  that finds nothing does nothing, and `link_misses.h` writes a line in the log so that a broken link can be seen.
- **Near and far.** As with creatures, an object in a room the player cannot see is "far" and is not drawn. `pvisible.cpp` makes
  the change in both directions.
- **Most behaviours save themselves.** A `bh_` file usually ends with a `LoadStrategy_...` and a `SaveStrategy_...` function for
  saved games. What a save says is checked before it is used; keep the checks when changing a record.
- **Smaller behaviours, one file each.** `bh_fan.cpp` (a fan), `bh_cable.cpp` (a power cable), `bh_death_volume.cpp` (a space
  that hurts or kills what enters it), `bh_sounds.cpp` (a placed sound), `bh_videoscreen.cpp` (a video screen),
  `bh_particle_generator.cpp` (placed sparks, steam, smoke or flame), `bh_light_fx.cpp` (a light effect on part of the level),
  `bh_self_destruct.cpp` (the countdown), `bh_mission.cpp` (a trigger that shows or completes a mission objective, and one
  that shows a text message) and `bh_debris.cpp` (pieces that fly off).
- **Moving platforms that carry things are later additions.** `avpx_ride.cpp` and `track_carry.cpp` let a track object carry
  what stands on it and push what it meets. They act only on track objects that a level flags in its AVPXDATA block
  (`avpx/game/levels/avpx_data.h`), so the 1999 levels play as before.
- **Waking sleeping creatures.** `near_wake.cpp` wakes a sleeping creature when a player comes near the walk-in box meant to
  wake it; `near_wake.h` holds the rule and says why it was needed.
- **Numbers from a level file are checked.** `self_destruct_time.h`, `hive_waits.h` and `ltfx_exp.h` each guard numbers a
  level file can set to anything.
- **`triggers.cpp`** lets the player work the switch they are looking at. **`dbdefs.h`** is included by no file.
