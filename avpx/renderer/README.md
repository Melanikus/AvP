# avpx/renderer: drawing the game

This folder holds the code that turns the game's world into a picture on the screen.
It has three renderers (a renderer is the part of a program that talks to the graphics card): one for Direct3D 9, one for OpenGL 3.3, and one that draws nothing. A built program holds exactly one of them.

| Folder | What is in it | A good file to start with |
| --- | --- | --- |
| `avpx/renderer/shared` | Code built whichever renderer is chosen: what to draw each frame, the lists of polygons, lighting and shadow sums, and the headers of the calls every renderer answers. | `avpx/renderer/shared/renderer.h` |
| `avpx/renderer/direct3d9` | The Direct3D 9 renderer, for Windows, and the drawing features written straight against Direct3D 9. | `avpx/renderer/direct3d9/d3_func.cpp` |
| `avpx/renderer/opengl` | The OpenGL 3.3 renderer, for Linux and for a second Windows program. | `avpx/renderer/opengl/render_gl.cpp` |
| `avpx/renderer/none` | The renderer that draws nothing, for a game with no screen (a "headless" run). | `avpx/renderer/none/render_null_headless.cpp` |

## How the renderers relate

- **The game never talks to a graphics card itself.** It calls a fixed set of functions, most with names that start with `R_` (`R_CreateTexture`, `R_SetTexture`, `R_DrawIndexedPrimitive` and the rest). They are all declared in one file: `avpx/renderer/shared/renderer.h`.
- **Each renderer answers every one of those calls in its own way.** Direct3D 9 answers in `avpx/renderer/direct3d9/d3_func.cpp`, OpenGL in `avpx/renderer/opengl/render_gl.cpp` and the files beside it, and the draw-nothing renderer in `avpx/renderer/none/render_null_headless.cpp`.
- **"Shared" means built with every renderer.** The shared code decides what is in view, sorts it, lights it and fills the lists of polygons; then it asks the chosen renderer to draw them. It includes no graphics library except in parts marked for Direct3D 9 (see below).
- **The game holds what a renderer makes, but never looks inside.** A picture, a buffer or a shader is only a name to the game. Each kind of build gets those names from a small header: `avpx/renderer/direct3d9/d3d9_handles.h` or `avpx/renderer/shared/render_null_handles.h`.

## How a build picks one renderer

Two things pick it: a compile switch (a word the build defines), and the list of files the build compiles.

| Program | Build file | Switch | Renderer folder it builds |
| --- | --- | --- | --- |
| `AvPx` (Windows) | `projects/windows/AvP.vcxproj` | `USE_D3D9` | `avpx/renderer/direct3d9` |
| `AvPxGL` (Windows) | `projects/windows/AvPGL.vcxproj` | `USE_NULL_RENDERER` | `avpx/renderer/opengl` |
| `avp_gl` (Linux) | `CMakeLists.txt` | `USE_NULL_RENDERER` | `avpx/renderer/opengl` |
| `avp_headless` (Linux) | `CMakeLists.txt` | `USE_NULL_RENDERER` | `avpx/renderer/none` |

- **`USE_D3D9`** turns on every part of the shared code that calls Direct3D 9 (look for `#ifdef USE_D3D9`), and makes `renderer.h` take its names from `d3d9_handles.h`.
- **`USE_NULL_RENDERER`** means "not Direct3D 9". Despite its name, the OpenGL programs define it too: it makes `renderer.h` take its names from `render_null_handles.h`, which both the OpenGL renderer and the draw-nothing renderer are built on.
- **OpenGL or nothing is then decided by the file list alone.** The folders `opengl` and `none` define the same functions (`InitialiseDirect3D`, `FlipBuffers`, `ReleaseDirect3D`, the `R_` calls), so a program links one folder or the other, never both. For Linux the lists are in `cmake/avp_sources.cmake`: `AVP_SOURCES_RENDERER_GL`, `AVP_SOURCES_RENDERER_NULL`, and `AVP_SOURCES_RENDERER_START` for the shared files that both of them need and Direct3D 9 does not.

## Good to know

- Names with "Direct3D" or "d3d" in them are often older than the split. `InitialiseDirect3D` is the start of every renderer, and `avpx/renderer/shared/d3d_render.cpp` is the drawing path of every renderer.
- `USE_OPENGL` and `USE_GLIDE` appear at the end of `renderer.h`, but they name header files that do not exist and no build defines them. They are not the OpenGL switch.
- The Direct3D 9 program can also run with no screen: its developer switch `-renderheadless` puts a stand-in device in place of the card, which refuses every call and counts it (`avpx/renderer/shared/render_tripwire.h`).
- A few features are split in two: a part with no graphics calls in `shared`, and one drawing part for each renderer. The surface pictures are an example: `avpx/renderer/shared/surface_pictures.h`, `avpx/renderer/direct3d9/surface_pictures.cpp` and `avpx/renderer/opengl/render_gl_surface_pictures.cpp`.
- The shader programs are not here. They are in `avpx/shaders`: `avpx/shaders/hlsl` for Direct3D 9 and `avpx/shaders/glsl` for OpenGL.
- The window, and the link between a window and OpenGL, are not here either. They are in `avpx/platform` (`avpx/platform/shared/platform_gl.h` names what the OpenGL renderer needs from a window).
