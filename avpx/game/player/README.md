# avpx/game/player: the person playing

This folder holds the code for the player's own character, whichever species it is: its health and death, how it moves, how keys
and mouse become actions, what it carries, and how it sees the world.

| File | What it does |
|---|---|
| `avpx/game/player/player.cpp` | The player: setting one up (`InitPlayer`), looking after it every frame (`MaintainPlayer`), taking damage, dying, the Predator's cloak, and saving and loading. Read this first. |
| `avpx/game/player/pmove.h` | The states of the player's movement: moving freely or in a special move, and standing, crouching or lying down. The player's main record, `PLAYER_STATUS`, is not in this folder: it is in `avpx/game/level-objects/bh_types.h`. |
| `avpx/game/player/pmove.cpp` | Player movement: the player's behaviour each frame (`PlayerBehaviour`), walking, crouching, jumping, throwing a flare, and what the body does once dead. |
| `avpx/game/player/user_io.cpp` | Turns keys, mouse and gamepad into the player's requests (move, fire, next weapon), and saves and loads which key does what. |
| `avpx/game/player/inventory.cpp` | What the player carries: the weapon slots, ammunition, picking things up, security clearance, and calling back the Predator's disc. |
| `avpx/game/player/vision.cpp` | The vision modes: the Predator's, the Alien's, and the marine's image intensifier. |
| `avpx/game/player/echo_sense.h` | The Alien's echo sense: a third vision mode that shows the world by its sounds. A later addition; its comment explains it. |
| `avpx/game/player/shoulder_lamp.h` | The marine's shoulder lamp: a real light at the right shoulder, aimed where the player looks. A later addition. |
| `avpx/game/player/other_lamps.cpp` | Gathers the shoulder lamps of the other marines each frame, so they can be drawn. |
| `avpx/game/player/game_statistics.cpp` | Counts what the player did in a level (shots fired, kills, time with each weapon) and draws the statistics screen at its end. |
| `avpx/game/player/bonusabilities.cpp` | The Predator's grappling hook. |
| `avpx/game/player/campaign_kit.h` | The rule for which guns and ammunition a player keeps from one level of a co-op campaign to the next. |

## Good to know

- **The player is an object like any other.** It has a behaviour (`PlayerBehaviour` in `pmove.cpp`) that
  `avpx/game/level-objects/bh_types.cpp` runs with the rest. The weapons in the player's hands are in `avpx/game/weapons/`,
  and what is drawn over the view is in `avpx/game/hud/`.
- **From key to action.** `user_io.cpp` writes what the player asked for into the player's record; `pmove.cpp` and the weapon
  code read it there.
- **Rules kept apart for tests.** `lamp_pick.h` (which other marines' lamps are drawn), `campaign_kit.h`, `marine_classes.h`
  (the marine classes of a multiplayer game and the sidearm of each), `player_spots.h` (where a second player is put on a
  level with one start) and `walk_speeds.h` hold only numbers and rules. Tests such as `tests/lamp_pick_test.cpp` and
  `tests/campaign_kit_test.cpp` try them.
- **`platsup.cpp` is a leftover with two jobs.** It answers yes-or-no questions about controls (`IDemandJump` and the like)
  and also loads a text file into memory (`LoadTextFile`).
- **`cheat.cpp`** gives the player every weapon and its ammunition when a cheat asks for it.
- **The player is saved with the level.** `SaveStrategy_Player` and `LoadStrategy_Player` in `player.cpp` write and read the
  player's part of a saved game; what a save says is checked as it is read.
