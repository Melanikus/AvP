# avpx/game/weather-water: the sun, the sky, rain and water

This folder holds what a level can have above and around its walls: a sun that lights it and casts shadows, a sky with stars,
planets and moons, rain that stops under a roof, water surfaces, and the look of the screen when the eye is under water. Every
file here is dated 2026, and a level asks for each thing with a record of its own. Only the rule in `water_rings.h` is the 1999
game's own.

| File | What it does |
|---|---|
| `avpx/game/weather-water/sun_light.h` | The sun: one light for the whole level whose rays all run the same way. Its long comment explains the light, the shadow picture and the sums. Read this first. |
| `avpx/game/weather-water/sun_light.cpp` | Makes the sun's shadow picture, passes the sun's light over the screen each frame, and works out where the sky's bodies and the aurora go. The largest file here. |
| `avpx/game/weather-water/sun_casters.cpp` | Builds the list of what casts the sun's shadows: every wall of the level that stands still. |
| `avpx/game/weather-water/sun_settings.h` | Everything a level can choose about its sun (the AVPXSUNS record), read with every value checked. |
| `avpx/game/weather-water/star_system.h` | A level's star system (the AVPXSYST record): its stars, planets and moons, and the sums that put each one on the level's sky. |
| `avpx/game/weather-water/level_sky.h` | Puts a level's own sun settings on as the level loads, and says which of them the command line overrides. |
| `avpx/game/weather-water/planet_picture.cpp` | Loads the picture a planet or a moon wears. `planet_picture_file.h` checks the picture file first. |
| `avpx/game/weather-water/avpx_rain_roofs.h` | Where rain can fall: a "roof map" made for each raining room as the level starts, so rain stops under a roof. |
| `avpx/game/weather-water/avpx_rain_world.h` | Where each single rain drop starts, drifts and stops in the world. |
| `avpx/game/weather-water/avpx_water_edges.h` | Where a water surface meets the level: where walls cut it, where it is calm, and which rooms it lies in. |
| `avpx/game/weather-water/avpx_water_card.h` | The sums the processor does for each tile of water and for waterfalls before the graphics card draws them. |
| `avpx/game/weather-water/water_taps.h` | Water sources and drains for the flood: a source pours litres a second onto the floor under it, a drain takes water out above its height. Asked by developer launch words for now. |
| `avpx/game/weather-water/water_map.h` | The map the water and the snow lie on, made in one place at a level's start (MakeTheMap): its cells and their grounds, the floors, the ground under cover and its table. The build-up reads it; a developer word checks that it is made the same way after any change (`-renderwatermapsum`). |
| `avpx/game/weather-water/water_floor_places.h` | The field from the geometry, for the one water surface's next step: the places water can lie on, a cell's floor cut by the walls that stand on it. `water_floor_walls.h` finds where a wall stands; `water_field_handover.h` hands the places to the rule of neighbours (`water_pairs.h`, the ways between places); `water_reach.h` walks the ways for what water can reach. Nothing reads them yet: they are made at a water level's load only with a developer word, `-dev -rendercardfield`, and said in the log. |
| `avpx/game/weather-water/water_column.h` | The column of water drawn falling from each water source to the floor it pours onto: where each stands, falling water's sums (its speed, its width, the moment a rope left the mouth) and the grid it is drawn with; the corners its spray is drawn with, the rings that run out from where it lands, and which drains get a sink (the funnel drawn in the water over a drain). A look only. |
| `avpx/game/weather-water/water_tap_record.h` | A level's own water sources and drains as the level file keeps them (the AVPXTAPS record): one item a tap, its writer and its reader, every field checked. |
| `avpx/game/weather-water/flood_settings.h` | A level's own flood and snow settings as the level file keeps them (the AVPXFLOD record): the material, the height fog, the water's wave, clear, shake, mirror and roughness, the rain look, the snow's balls, wall foot and wall pattern, each -1 for "the game's own". One table of fields, its writer and its hostile reader, so the game and the editor cannot disagree about a byte. |
| `avpx/game/weather-water/flood_apply.h` | Puts a level's flood and snow settings on the game at the level's load, each field as its launch word would, and gives them back at the level's end. A launch word whose value was taken wins for its own field. |
| `avpx/game/weather-water/underwater_view.h` | The look of the screen when the eye is in the water: a tint, a little movement, and fading with distance. |
| `avpx/game/weather-water/water_rings.h` | The rule for when something moving through a water surface makes rings on it. |
| `avpx/game/weather-water/water_open_edges.h` | The open edges of the one water surface's mesh (the edges of one triangle only, where its falls are hung), found by counting: the same list in the same order as the finder that sorts every edge, sooner at a level's load. |

## Good to know

- **Words used here.** "The card" in these comments is the graphics card. A "record" is a named block of bytes inside a
  level file's AVPXDATA chunk (`avpx/game/levels/avpx_data.h`): AVPXWATR for water, AVPXRAIN for rain, AVPXSUNS for the sun,
  AVPXSYST for the star system, AVPXSHIP for a ship in the sky.
- **Records are hostile input.** A level file can be made by anyone, so each record's sizes and values are checked before
  use, and a record that fails is left out while the level still plays. Keep that when adding a field.
- **Rule and level are split.** A file such as `avpx_rain_roofs.cpp` or `avpx_water_edges.cpp` holds a rule with no game
  state, and the file beside it ending `_level.cpp` reads the loaded level and calls the rule. That is what lets tests such
  as `tests/avpx_rain_roofs_test.cpp` and `tests/avpx_water_edges_test.cpp` check the rule on worlds worked out by hand.
- **Headers of sums only.** `eclipse_sums.h` (one body in front of a sun), `second_sun.h` (more than one star),
  `aurora_sums.h` (the aurora), `pulsar_lens.h`, `hole_gas.h` (the gas round a black hole), `ship_record.h` (a ship on its
  orbit) and `star_picture_nearest.h` have nothing of the game or the renderer in them.
- **Parts are for one renderer.** In `sun_light.cpp`, `sun_casters.cpp` and `underwater_view.cpp`, the code marked
  `USE_D3D9` is built only with the Direct3D 9 renderer. `star_globe_data.cpp` holds the star globe's numbers for both
  renderers, and the OpenGL side of the underwater view is `avpx/renderer/opengl/render_gl_underwater.cpp`.
- **The drawing itself is in shader programs.** These files work out numbers; the programs in `avpx/shaders/` that the
  comments name (for example `avpx/shaders/hlsl/rain.vsh` and `avpx/shaders/hlsl/underwater.psh`) do the drawing on the
  graphics card.
- **Rain and doors.** `avpx_rain_doors.cpp` lets rain pass through a door that is open. The rain and water code reads the
  level's polygons through the list made in `avpx/game/alien-paths/alien_ways_level.cpp`.
- **For test runs.** `sun_launch_words.h` reads the command-line words that put a sun up before the first level loads.
- **The 1999 rain and ripples are not here.** They are in `avpx/game/effects/particle.cpp`.

## Whose work the flood stands on

The water that runs over a level is stepped by sums that are not ours. With thanks to their authors:

- **Robert Manning**, for the law of friction the water runs by (the roughness "Manning's n" in `water_step.h`). R. Manning, "On the flow of water in
  open channels and pipes", Transactions of the Institution of Civil Engineers of Ireland, 20 (1891), 161-207.
- **Paul Bates, Matthew Horritt and Timothy Fewtrell**, for the simple form of the shallow water equations that the step is built on. P. D. Bates,
  M. S. Horritt and T. J. Fewtrell, "A simple inertial formulation of the shallow water equations for efficient two-dimensional flood inundation
  modelling", Journal of Hydrology, 387 (2010), 33-45.
- **Gustavo de Almeida, Paul Bates, Jim Freer and Maxime Souvignet**, for the form of it that stays stable: the step is their equation 23, and its
  weighting their equation 41. G. A. M. de Almeida, P. Bates, J. E. Freer and M. Souvignet, "Improving the stability of a simple formulation of the
  shallow water equations for 2-D flood modeling", Water Resources Research, 48 (2012), W05528.

`water_step.h` says how each is used, and what of the step is this game's own.
