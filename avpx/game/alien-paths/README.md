# avpx/game/alien-paths: how creatures find their way

This folder holds the code that answers one question for a creature the computer plays: "how do I get from here to there?" It has
the 1999 game's ways of doing that (a scent that spreads from room to room, and waypoints) and two later ones (a map of every
floor, wall and ceiling for aliens, and a grid of small cells that every kind of creature can search).

| File | What it does |
|---|---|
| `avpx/game/alien-paths/ALIEN-WAYS.md` | Explains in plain words how aliens plan a way across walls and ceilings, with every number and switch. Read this first. |
| `avpx/game/alien-paths/pheromone.cpp` | The 1999 scent system: the player leaves a scent that spreads from room to room, and aliens out of sight follow it. |
| `avpx/game/alien-paths/pfarlocs.cpp` | Works out, for each room, the places a creature out of sight can stand in and the points it can enter by. |
| `avpx/game/alien-paths/bh_waypoint.cpp` | The 1999 waypoint system: routes through boxes a level's maker placed, so a creature does not always take the shortest way. |
| `avpx/game/alien-paths/alien_ways.cpp` | The game's side of the alien ways: builds the map as a level starts, tells the guide where each alien is, and steers the alien as the guide says. |
| `avpx/game/alien-paths/alien_ways_map.h` | The map of a level's surfaces and the search across it, which can make the floor cost more so an alien prefers walls and ceilings. |
| `avpx/game/alien-paths/alien_ways_guide.h` | The guide: which aliens are following a way, what each one's way is, and the one search running for them. |
| `avpx/game/alien-paths/alien_ways_level.cpp` | Lists the loaded level's polygons and doors for the map. It is the only part of the map that reads the game. |
| `avpx/game/alien-paths/alien_ways_build.h` | Builds the map on a thread of its own, so the game does not stop while a big level is joined up. |
| `avpx/game/alien-paths/alien_ways_claims.h` | Lets each alien claim the surfaces its way uses, so aliens hunting together come from different directions. |
| `avpx/game/alien-paths/npc_grid.h` | A grid of small cells on every floor, wall and ceiling, for every kind of creature to search, each with its own body size. |
| `avpx/game/alien-paths/floor_is_lava.h` | The console command `FLOORISLAVA`, which turns the alien ways off and on so they can be compared with the 1999 aliens. |
| `avpx/game/alien-paths/stock_flags.h` | Flags that turn off the later changes to how aliens find their way, for runs that measure the 1999 behaviour. |

## Good to know

- **Words used here.** An "NPC" is a creature the computer plays. An "AI module" is a room, or a part of one, as the creatures'
  path finding sees it. A "way" is a list of points across the level's surfaces from where an alien is to where it is going.
- **Which files are from 1999.** `pheromone.cpp`, `pfarlocs.cpp` and `bh_waypoint.cpp` (with their headers) are the 1999 game's.
  Every `alien_ways...` and `npc_grid...` file was written later and says so at its top.
- **The map and the guide know nothing of the game.** `alien_ways_map.h`, `alien_ways_guide.h`, `alien_ways_claims.h`,
  `alien_ways_lookahead.h` and the `npc_grid...` headers hold only rules, so tests such as `tests/alien_ways_map_test.cpp` can drive
  them with made-up levels. Keep the game's own types out of them.
- **The ways are on for every player.** There is no menu setting. `FLOORISLAVA OFF` at the console puts the 1999 aliens back from
  the next level's start, because the map is built as a level starts.
- **The map exists only on the machine that runs the aliens:** in single player, or on the host of a network game.
- **Smaller helpers.** `alien_ways_lookahead.h` makes an alien curve round bends, `npc_grid_smooth.h` pulls a zigzag of cells into
  straight lines, `npc_grid_pieces.h` says at once when no way exists, and `alien_ways_view.cpp` turns each alien's way into lines
  that a developer can have drawn over the level.
- **`npc_grid_tiles.h` is not used by the game.** Only `tests/npc_grid_tiles_test.cpp` includes it.
