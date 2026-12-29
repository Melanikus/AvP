# avpx/renderer/direct3d9: the Direct3D 9 renderer

This folder holds the renderer that draws with Direct3D 9, Microsoft's graphics library, and the drawing features that are written straight against it.
Of the game's programs, only the Windows one built with the switch `USE_D3D9` (`projects/windows/AvP.vcxproj`) compiles these files.

| File | What it does |
| --- | --- |
| `avpx/renderer/direct3d9/d3_func.cpp` | **The renderer itself.** It starts Direct3D 9 (`InitialiseDirect3D`), shows each frame (`FlipBuffers`), and answers the `R_` calls of `avpx/renderer/shared/renderer.h`: pictures, buffers, shaders, draws, card settings. Start here. |
| `avpx/renderer/direct3d9/d3_func.h` | The header for files that talk to Direct3D 9 themselves. It brings in the DirectX headers and the renderer's record with the device in it. |
| `avpx/renderer/direct3d9/d3d9_handles.h` | The names of the things the renderer makes on the card (a picture, a buffer, a shader), written without the DirectX headers, so the rest of the game can hold them without looking inside. |
| `avpx/renderer/direct3d9/d3_enumerate.cpp`, `avpx/renderer/direct3d9/d3_enumerate.h` | Reads the list of video adapters and their display modes when the game starts. Every list has a fixed size and is never written past. The header holds the lists' sizes and the options menu's steps through the modes. |
| `avpx/renderer/direct3d9/surface_pictures.cpp` | Draws the frame's solid polygons once into three pictures the size of the screen: how far each pixel is, which way it faces, and its texture's colour. The lights read these. |
| `avpx/renderer/direct3d9/pixel_lights.cpp` | Lights each pixel from the surface pictures. Each light is one rectangle on the screen, not a new drawing of the polygons. |
| `avpx/renderer/direct3d9/static_level_card.cpp` | Sends the level's walls that never move to the card once, when a level has loaded. |
| `avpx/renderer/direct3d9/static_scene.cpp`, `surface_static.cpp` | Draw those walls, and their share of the surface pictures, from that fixed buffer in place of working them out each frame. |
| `avpx/renderer/direct3d9/shadow_volumes_card.cpp` | The card's side of the shadow shapes kept from one frame to the next. |
| `avpx/renderer/direct3d9/star_globe.cpp` | Draws the globe of stars and clouds round the eye. |
| `avpx/renderer/direct3d9/editor_sky_map.cpp` | Draws the level editor's Sky Map: the balls for a sky's bodies, and the star globe. |
| `avpx/renderer/direct3d9/shader_include.h` | Which files a shader compiled from its text may `#include` (only plain files in the shaders folder, a few at once, a bounded number of bytes in all), and the memory handed to Microsoft's D3DX for them. |
| `avpx/renderer/direct3d9/one_pixel_picture.cpp` | Makes a 1-pixel picture of one colour on the card (the renderer's "missing" and "white" pictures), and gives its id even when the card makes nothing. |
| `avpx/renderer/direct3d9/shader_built_in.cpp`, `shader_model.h` | The shaders compiled while the game is built and kept inside the program, and the rule for which shader model a shader file needs. |
| `avpx/renderer/direct3d9/render_compare.cpp` | A developer's check (`-rendercompare=N`): draws a frame's lists two ways into two pictures and compares every pixel. |
| `avpx/renderer/direct3d9/render_tripwire.cpp` | A stand-in for the Direct3D 9 device for runs with no screen (`-renderheadless`). It refuses every call and counts it, by call and by caller. |
| `avpx/renderer/direct3d9/shadow_debug.cpp`, `shadow_shoot.cpp` | Developers' tools for finding out what the shadows are doing: a capture of 16 frames, a flicker number, and a ray shot through one pixel. |

## How it runs

`InitialiseDirect3D` (`avpx/renderer/direct3d9/d3_func.cpp`) starts it once: the screen size from the settings, the list of adapters and modes (`d3_enumerate.cpp`), the device (or, in a run with no screen, `render_tripwire.cpp`'s stand-in, which refuses every call and counts it), the card's abilities, then what every renderer makes at its start (`avpx/renderer/shared/render_start.cpp`: the corner layouts, the two pictures, every effect) and the buffers and pictures that live on the card alone (`CreateVolatileResources`). When a level has loaded, `static_level_card.cpp` sends its walls that never move to the card once. Each frame, the drawing code (`avpx/renderer/shared/d3d_render.cpp`) opens the scene with `R_BeginScene` (a lost device is waited for and reset there, with what lives on the card let go and made again), makes its `R_` calls, and ends with `R_EndScene` and `FlipBuffers`, which shows the frame. `ReleaseDirect3D` lets go of it all at the end, the device last.

```
start      InitialiseDirect3D (d3_func.cpp)
             settings' size -> adapters and modes (d3_enumerate.cpp)
             -> the device, or the stand-in with no screen (render_tripwire.cpp)
             -> avpx/renderer/shared/render_start.cpp: layouts, two pictures, every effect
             -> CreateVolatileResources: dynamic pictures, the lists' buffers, the settings
a level   static_level_card.cpp: the walls that never move, sent once
a frame   R_BeginScene (a lost device: let go, reset, made again)
             R_ calls from avpx/renderer/shared/d3d_render.cpp: buffers, pictures, shaders, draws
               fixed walls: static_scene.cpp, surface_static.cpp
               lights: surface_pictures.cpp -> pixel_lights.cpp
               shadows: shadow_volumes_card.cpp
           R_EndScene -> FlipBuffers: the frame is shown
the end   ReleaseDirect3D: everything let go, the device last
```

## Good to know

- **The calls this renderer answers are declared elsewhere.** They are in `avpx/renderer/shared/renderer.h`, and most headers of the files above are in `avpx/renderer/shared` too (`avpx/renderer/shared/pixel_lights.h`, `avpx/renderer/shared/static_scene.h`, `avpx/renderer/shared/surface_pictures.h`, `avpx/renderer/shared/star_globe.h` and others), because shared files include them in every build.
- **Not all Direct3D 9 code is in this folder.** `avpx/renderer/shared/d3d_render.cpp`, the frame's drawing path, has many parts under `#ifdef USE_D3D9` that call the device directly.
- **`render_tripwire_device.h` is made by a tool, not by hand.** Its first lines say so, and which tool: run the tool again, never edit the file.
- **`shader_built_in.cpp` includes a file that is not in the repository.** `shader_built_in_data.h` is written into the build's own folder each time the game is built, from the shader files.
- Three small headers each hold one piece kept apart so that a test can try it on its own: `light_total_picture.h` (which kind of picture can hold the lights' total), `texture_size_check.h` (refuse a texture smaller than what will be written into it) and `one_pixel_picture.h` (a 1-pixel picture of one colour; the renderer makes two at its start, "missing" and "white").
- `plain_write_picture.h` saves a Direct3D picture as a file without ever writing through a link. It is a header of its own so that `avpx/engine/files/plain_write.h` needs no Direct3D.
- `xbox_defines.h` holds one definition and no other file in `avpx` includes it.
- The OpenGL renderer has a twin for several files here. For example `star_globe.cpp` and `avpx/renderer/opengl/render_gl_star_globe.cpp` give the game the same two calls.
- The shaders this renderer compiles are the HLSL files in `avpx/shaders/hlsl`.
