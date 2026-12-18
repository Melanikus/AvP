# avpx/engine/world: what a level is made of while it runs

This folder holds the level as the running game sees it: the rooms, the objects in them, the shapes they are drawn from, and
how things move, bump into each other and see each other. The 1999 code calls most of these things "blocks": a block is a
record in a fixed-size list that is handed out when something appears and taken back when it goes.

| File | What it does |
|---|---|
| `avpx/engine/world/module.cpp`, `module.h` | Modules: the boxes every level is cut into. Each room or stretch of corridor is one module, modules never overlap, and each has a list of the other modules that can be seen from it. That list decides how much of the level is drawn. The comment at the top of `module.cpp` explains the idea. |
| `avpx/engine/world/prototyp.h` | The engine's main structures: a vector (`VECTORCH`), a matrix (`MATRIXCH`), the display block (`DISPLAYBLOCK`, one object that can be drawn) and the view (`VIEWDESCRIPTORBLOCK`). |
| `avpx/engine/world/shape.h` | What a shape is (`SHAPEHEADER`): its points, its polygons and what kind each polygon is. |
| `avpx/engine/world/object.cpp` | Hands out and takes back display blocks, light blocks and texture-animation blocks, and keeps the list of the objects now active (`ActiveBlockList`). |
| `avpx/engine/world/strategy_def.cpp`, `strategy_def.h` | Strategy blocks (`STRATEGYBLOCK`): the part of an object that makes it do something (a door, an alien, a grenade). An object that is only scenery has none. Also finding one by its name (`FindSBWithName`) and giving new ones names. |
| `avpx/engine/world/dynamics.cpp`, `dynamics.h` | Movement and collisions: each frame `ObjectDynamics` moves everything that moves and stops it at walls, floors and other objects. |
| `avpx/engine/world/dynblock.cpp`, `dynblock.h` | Dynamics blocks (`DYNAMICSBLOCK`): what an object needs in order to move (speed, weight, the kind of collision it has), the ready-made templates for them, and the reports of what hit what. |
| `avpx/engine/world/los.cpp`, `los.h` | Line of sight: can this place be seen from that one, and what does a line through the level hit first? |
| `avpx/engine/world/hmodel.cpp`, `hmodel.h` | Hierarchical models: characters built from sections joined like a skeleton (`SECTION`), played through animation sequences (`HMODELCONTROLLER`). It also handles damage to single sections and saving a model's state. |
| `avpx/engine/world/shpanim.cpp`, `shpanim.h`, `morph.cpp` | Two older ways of animating: moving a shape's points frame by frame, and morphing (blending) between two shapes. |
| `avpx/engine/world/compiled_shapes.cpp`, `compiled_map.cpp`, `cube.cpp`, `mslhand.cpp` | The main shape list, in which every shape has a number; the few shapes and map entries built into the program instead of loaded from a level (the player, the camera, a cube); and the code that hands out places in that list. |
| `avpx/engine/world/map.cpp`, `vdb.cpp` | Making display blocks from a map and setting up the view: its size on the screen and the planes that cut off what is outside it. |

A good file to start with is `avpx/engine/world/module.cpp`, then `strategy_def.h`, whose top comment tells how the engine and
the game share one object.

## Good to know

- **Display block and strategy block.** One thing in the level is usually two records: a display block (what is drawn and
  collided with) and a strategy block (what it does). The game's behaviours in `avpx/game/` are reached through the strategy
  block.
- **Nothing can exist outside a module.** The comment at the top of `module.cpp` says so: everything in a level must be
  inside one, and modules must not overlap.
- **The lists have fixed sizes.** There is a largest number of display blocks, strategy blocks and lights; the limits are set
  in `avpx/engine/core/equates.h` and `avpx/engine/core/system.h`.
- `dynamics.cpp` and `hmodel.cpp` are among the longest files in the engine, and both include game headers. They are engine
  code that still knows about this game's creatures.
- `plat_shp.cpp` gives the collision code a shape's polygons, corners and normals one at a time (`SetupPolygonAccess`).
- Four small headers each hold one explained check: `new_dynamic_collisions.h` (the smallest move a collision counts, so
  sliding along a wall works at any frame rate), `vmodule_branch.h` (a door's branch in a visibility list must stay inside
  the list), `sb_name_numbers.h` (a new name's number is never one already in use) and `npc_level_names.h` (the names a level
  gave its placed characters, kept so switches can still find them in a network game).
