# avpx/renderer/shared: drawing code every renderer is built with

This folder holds the drawing code that does not belong to one graphics library.
It decides what is in view, sorts it, lights it and fills the lists of polygons, and it declares the calls that each renderer (Direct3D 9, OpenGL, or the one that draws nothing) must answer.

There are 106 files here. A good place to start is `renderer.h`, then `d3d_render.cpp`'s `ExecuteBuffer`.

## How it runs

Each frame the game sets up the camera (`view.cpp`, then `kshape.cpp`'s `TranslationSetup`), and `ThisFramesRenderingHasBegun` (`d3d_render.cpp`) opens the frame's lists. `view.cpp` finds the modules and objects in view; `kzsort.cpp` sorts them; for each object `kshape.cpp`'s `AddShape` turns its corners into the view, lights each corner and builds its polygons, which `frustum.cpp` cuts to the edges of the view. The `D3D_..._Output` writers in `d3d_render.cpp` put every polygon on a render list (`RenderList.cpp`): the main list for the world, the weapon list for the gun and the hands, the screen list for the HUD, and lists for the particles, the decals and the glows. When a list is full in the middle of a frame, the lists are drawn early and start again. At the frame's end, `ThisFramesRenderingHasFinished` draws the lists for the last time (`ExecuteBuffer`), with AvPx's passes in their place among them: the surface pictures, the shadow pass (`ToyShadows_Draw`), the per-pixel lights, the sun, the shoulder lamp, the falls, the water and the rain. Every list is drawn through the `R_` calls of `renderer.h`, which the renderer of the build answers; the OpenGL renderer also takes whole passes through the seam (`render_seam.h`).

```
view.cpp: the camera, the modules and objects in view
   |
kzsort.cpp: sorted for drawing
   |
kshape.cpp AddShape: corners into the view, lit, polygons built
   |        frustum.cpp: cut to the view's edges
   v
d3d_render.cpp D3D_..._Output -> RenderList.cpp: main, weapon, screen, particles, decals, glows
   |                              (a full list is drawn early, then starts again)
   v
end of frame: d3d_render.cpp ExecuteBuffer
   main list -> surface pictures, shadow pass, lights, sun, lamp, falls, water, rain
   -> particles, glows, weapon -> the screen list (HUD) last
   |
renderer.h R_ calls -> avpx/renderer/direct3d9, avpx/renderer/opengl or avpx/renderer/none
```

## The files

| File | What it does |
| --- | --- |
| `renderer.h` | **The calls every renderer answers.** The `R_` functions (pictures, buffers, shaders, draws, the screen, the level editor's calls) and the small types they use. Start here. |
| `render_common.h` | The shapes of the corners (vertices) the game sends to be drawn, and the renderer's own record, `d3d`: its buffers, shaders, matrices and view. |
| `renderStates.h` | The names of the card settings the game asks for: how a polygon mixes with what is drawn, filtering, wrapping. |
| `d3d_render.cpp`, `d3d_render.h` | The frame's drawing path, by far the largest file: the polygon writers, the lists drawn at the frame's end, AvPx's passes (shadows, lights, the sun, the lamp, water, rain, falls), the level editor's views and the console's lighting commands. Used by every renderer in spite of its name; its Direct3D 9 parts sit under `#ifdef USE_D3D9`. |
| `kshape.cpp`, `kshape.h` | Turns the game's shapes into lit polygons, one corner at a time, and hands them on to be drawn; also the particles, the decals, the sky, the stars and the shadow pass's choice of lights. |
| `view.cpp`, `view.h` | The camera and each frame's view: which modules and objects are in it, and the lights that reach each object. |
| `kzsort.cpp`, `kzsort.h` | The sort of what is drawn, so that polygons and objects reach the lists in the order they have to be drawn in. |
| `frustum.cpp`, `frustum.h` | Cutting polygons to the edges of the view, and whether a polygon or an object is in it. |
| `render_frustum.cpp` | The six planes that bound the view, and whether a point is inside them, for every renderer but Direct3D 9. |
| `RenderList.cpp`, `RenderList.h` | The lists of polygons the game fills each frame and a renderer draws. |
| `render_list_cap.h` | How much one drawn list may carry on the OpenGL renderer. |
| `screen_size.h` | The screen size the settings file asks for, held to what a screen can be (320 to 16384 pixels a side, else 800 x 600). Every renderer asks it. |
| `TextureManager.cpp`, `TextureManager.h` | The game's own list of its pictures. It asks the renderer to make each one through `renderer.h`. |
| `ShaderManager.cpp`, `ShaderManager.h` | The game's own lists of its vertex and pixel shaders, and of the pairs of them it draws with. |
| `shader_built_in.h` | The game's shaders, compiled while it was built. |
| `VertexBuffer.cpp`, `VertexBuffer.h` | A buffer of corners on the card. |
| `IndexBuffer.cpp`, `IndexBuffer.h` | The order the corners are joined in. |
| `VertexDeclaration.cpp`, `VertexDeclaration.h` | The layout of one corner, as the card reads it. |
| `render_start.cpp`, `render_start.h` | What every renderer makes when it starts: the lists' buffers, the corner layouts and the shaders. Each renderer's start calls it. |
| `render_seam.h`, `render_seam.cpp` | `RenderBackend`, a short list of requests that draws one render list or one whole-screen pass, and the code that walks a list through it. |
| `render_math.h`, `render_math.cpp` | Matrix, vector and plane maths. With `USE_D3D9` these are Direct3D's helper library; without it, the same sums in plain C++. |
| `render_null_handles.h` | What a build without Direct3D 9 calls a renderer's pictures, buffers and shaders. The OpenGL renderer is built on these names too. |
| `render_null.cpp`, `render_null_sky.cpp`, `render_held.cpp`, `render_no_d3d.cpp` | Plain answers for a build without Direct3D 9 (see Good to know). |
| `render_effects.cpp`, `render_effects.h` | Two of the frame's extra drawings, the run tool's ribbon and the other marines' lamp beams, drawn with the `R_` calls, for every renderer but Direct3D 9. |
| `render_screen_passes.h` | Who draws the whole-screen passes in a build without Direct3D 9, and the pictures they read. |
| `render_tripwire.h` | A stand-in for the Direct3D 9 device that refuses and counts every call, for runs with no screen. Its code is `avpx/renderer/direct3d9/render_tripwire.cpp`. |
| `shadow_marks.h`, `sun_pictures.h` | The shadow pass's drawing and the sun's pictures, asked of a renderer other than Direct3D 9. |
| `light_passes.cpp`, `light_passes.h` | The per-pixel lights' whole-screen passes, asked of any renderer through the seam. |
| `light_choice.cpp`, `light_choice.h` | Which lights may throw a shadow, and how much of each light reaches what is on screen. |
| `light_reach.h` | Which part of the screen a light can reach. |
| `pixel_lights.h` | Lighting each pixel from the surface pictures (its Direct3D 9 code is in `avpx/renderer/direct3d9`). |
| `pixel_look.cpp`, `pixel_look.h` | How a lamp's light looks per pixel (the console's PIXELGLOW, PIXELCURVE and PIXELLEVEL). |
| `surface_pictures.h`, `surface_static.h` | One drawing of the surfaces each frame, for every light to read, and the same drawn from the level's fixed buffer. |
| `surface_normals.cpp`, `surface_normals.h` | Which way each point of a polygon faces, on its way to the card. |
| `surface_tangent.cpp`, `surface_tangent.h` | Which way a polygon's picture runs across it. |
| `texture_relief.cpp`, `texture_relief.h` | Gives a level's flat pictures a feeling of depth (the relief and normal maps). |
| `texture_animation.cpp`, `texture_animation.h` | Where an animated picture's corners are, between two of its frames. |
| `texel_centre.h` | Where a polygon's corner falls on its picture, in the numbers the card reads. |
| `quad_part.h` | Where on a picture a quad showing only part of it reads from (the font quads). |
| `static_level.cpp`, `static_level.h` | The level's still polygons, sent to the card once. |
| `static_frame.cpp`, `static_frame.h` | One frame's use of that fixed buffer. |
| `static_scene.h` | The level's walls drawn from the fixed buffer in place of working them out each frame. |
| `shadow_volumes.cpp`, `shadow_volumes.h`, `shadow_volumes_card.h` | Shadow prisms kept from one frame to the next, and the card's side of them. |
| `shadow_reach.cpp`, `shadow_reach.h` | Whether a shadow could land on anything the camera can see. |
| `shadow_gap.h` | How far behind a polygon its shadow starts. |
| `shadow_tuning.h` | Putting back the command line's shadow numbers as built, in a network game. |
| `shadow_debug.h` | Tools for finding out what the shadows are doing. |
| `shadow_shoot.h`, `shadow_shoot_sums.h` | The shoot tool, `-shadowshoot`, and its sums. |
| `normal_lines.h` | The sums behind the NORMAL LINES view. |
| `view_switches.h` | What a player can change while playing (how the world is lit, whether shadows are drawn), and the developer's view keys' rounds. |
| `debug_view.cpp`, `debug_view.h` | The debug views for the run tool's runs. |
| `flicker_meter.cpp`, `flicker_meter.h` | Counts how much of a picture flickers from frame to frame. |
| `frame_timing.cpp`, `frame_timing.h` | How long each part of a frame takes, on the card and on the processor. |
| `device_reset_hooks.cpp`, `device_reset_hooks.h` | What else lives on the card alone, let go before the device is reset. |
| `lamp_volume.h` | The beam of another marine's lamp, as a shape. |
| `gun_sun.h` | How squarely a corner of the gun or the hands faces the sun. |
| `particle_depth.h` | How far out a particle drawn at the back is moved. |
| `avpx_fall_card.h`, `avpx_rain_card.h`, `avpx_water_draw.h` | AvPx's waterfall sheets, rain and water on the card, for every renderer. |
| `editor_kept_marks.h` | The level editor's marks, kept for the end of the frame. |
| `editor_sky_map.h`, `star_globe.h` | The level editor's sky map, and the stars and gas clouds round a star system. |
| `screenshot.cpp`, `screenshot.hpp` | Screen shots. |
| `gammacontrol.cpp`, `gammacontrol.h` | The game's gamma setting, as a table of 256 corrected brightness values. |
| `videomodes.cpp` | What the video menu calls to step through the screen sizes, name the card and save the choice. |
| `r2base.cpp`, `r2base.h` | The 1999 game's positions, sizes and rectangles on the screen (r2pos, r2size, r2rect). |
| `aw.h` | A picture held in memory by the game (`AVPTEXTURE`) and the game's packed colours (`RCOLOR`). |

## Good to know

- **`renderer.h` picks the renderer's names at its very end.** With `USE_D3D9` it includes `avpx/renderer/direct3d9/d3d9_handles.h`; with `USE_NULL_RENDERER` it includes `render_null_handles.h`. The folder `avpx/renderer` has a README that says which program defines which.
- **Six files here are built by every renderer except Direct3D 9**, because a Direct3D 9 build gets the same things from its own code:
  - `render_null.cpp` (a few small answers that OpenGL and the draw-nothing renderer share, in spite of its name: the numbers of the two pictures every renderer has, the screen's width, an empty list of built-in shaders),
  - `render_null_sky.cpp` and `render_held.cpp` (plain "nothing here" answers for features whose drawing exists only for Direct3D 9, such as the level's walls drawn from a fixed buffer and the shadow debug tools),
  - `render_no_d3d.cpp` (stand-ins for a few names from files that need Direct3D 9),
  - `render_frustum.cpp` (the six planes that bound the view),
  - `render_effects.cpp` (two extra drawings made with the `R_` calls).
- **Some headers here have their code in another folder.** `pixel_lights.h`, `static_scene.h`, `surface_pictures.h`, `surface_static.h`, `shadow_debug.h`, `shadow_shoot.h`, `shadow_volumes_card.h`, `star_globe.h`, `editor_sky_map.h` and `shader_built_in.h` declare code whose Direct3D 9 body is in `avpx/renderer/direct3d9`. They sit here because shared files include them in every build.
- **Many files are written so that a test can try them with no graphics card.** Their top comments say so (for example `static_frame.h` and `shadow_volumes.h`). Keep graphics calls out of those files.
- **No file here includes an OpenGL header.** Direct3D headers are included only under `#ifdef USE_D3D9`. A new file that needs a graphics library belongs in that renderer's folder.
- **Tests read some of these files' lines letter for letter**, comments included: before rewording a comment, look in `tests/` for its words.
