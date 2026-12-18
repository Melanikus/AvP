# avpx/renderer/shared: drawing code every renderer is built with

This folder holds the drawing code that does not belong to one graphics library.
It decides what is in view, sorts it, lights it and fills the lists of polygons, and it declares the calls that each renderer (Direct3D 9, OpenGL, or the one that draws nothing) must answer.

There are 106 files here. These are the ones to know first:

| File | What it does |
| --- | --- |
| `avpx/renderer/shared/renderer.h` | **The calls every renderer answers.** The `R_` functions (pictures, buffers, shaders, draws, the screen) and the small types they use. Start here. |
| `avpx/renderer/shared/render_common.h` | The shapes of the corners (vertices) the game sends to be drawn, and the renderer's own record, `d3d`: its buffers, shaders, matrices and view. |
| `avpx/renderer/shared/renderStates.h` | The names of the card settings the game asks for: how a polygon mixes with what is drawn, filtering, wrapping. |
| `avpx/renderer/shared/d3d_render.cpp` | The frame's drawing path, by far the largest file. Used by every renderer in spite of its name; its Direct3D 9 parts sit under `#ifdef USE_D3D9`. |
| `avpx/renderer/shared/kshape.cpp` | Turns the game's shapes into lit polygons, one corner at a time, and hands them on to be drawn. |
| `avpx/renderer/shared/view.cpp`, `kzsort.cpp`, `frustum.cpp` | The camera and each frame's view; sorting what is visible; cutting polygons to the edges of the view. |
| `avpx/renderer/shared/RenderList.cpp` | The lists of polygons the game fills each frame and a renderer draws. |
| `avpx/renderer/shared/TextureManager.cpp`, `ShaderManager.cpp` | The game's own lists of its pictures and of its shaders. They ask the renderer to make each one through `renderer.h`. |
| `avpx/renderer/shared/VertexBuffer.cpp`, `IndexBuffer.cpp`, `VertexDeclaration.cpp` | The game's buffers of corners, the order the corners are joined in, and the layout of one corner. |
| `avpx/renderer/shared/render_start.cpp` | What every renderer makes when it starts: the lists' buffers, the corner layouts and the shaders. Each renderer's start calls it. |
| `avpx/renderer/shared/render_seam.h`, `render_seam.cpp` | `RenderBackend`, a short list of requests that draws one render list or one whole-screen pass, and the code that walks a list through it. |
| `avpx/renderer/shared/render_math.h`, `render_math.cpp` | Matrix, vector and plane maths. With `USE_D3D9` these are Direct3D's helper library; without it, the same sums in plain C++. |
| `avpx/renderer/shared/render_null_handles.h` | What a build without Direct3D 9 calls a renderer's pictures, buffers and shaders. The OpenGL renderer is built on these names too. |
| `avpx/renderer/shared/shadow_marks.h`, `sun_pictures.h`, `render_screen_passes.h` | Three more sets of calls that each renderer other than Direct3D 9 answers: the shadow pass, the sun's pictures, and the whole-screen passes. |
| `avpx/renderer/shared/light_passes.cpp`, `light_choice.cpp` | The per-pixel lights' whole-screen passes, asked of any renderer, and the rule for which lights may throw a shadow. |
| `avpx/renderer/shared/static_level.cpp`, `shadow_volumes.cpp`, `surface_normals.cpp` | Parts of the lighting and shadow features that are plain sums: the level's still polygons, the shadow shapes kept between frames, which way each polygon faces. |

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
- `render_tripwire.h` declares a stand-in for the Direct3D 9 device that refuses and counts every call, for runs with no screen. Its code is `avpx/renderer/direct3d9/render_tripwire.cpp`.
- Several small headers hold one sum each (`light_reach.h`, `shadow_gap.h`, `texel_centre.h`, `particle_depth.h`, `gun_sun.h`). The top comment of each says what the sum is for.
