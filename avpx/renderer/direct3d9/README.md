# avpx/renderer/direct3d9: the Direct3D 9 renderer

This folder holds the renderer that draws with Direct3D 9, Microsoft's graphics library, and the drawing features that are written straight against it.
Of the game's programs, only the Windows one built with the switch `USE_D3D9` (`projects/windows/AvP.vcxproj`) compiles these files.

| File | What it does |
| --- | --- |
| `avpx/renderer/direct3d9/d3_func.cpp` | **The renderer itself.** It starts Direct3D 9 (`InitialiseDirect3D`), shows each frame (`FlipBuffers`), and answers the `R_` calls of `avpx/renderer/shared/renderer.h`: pictures, buffers, shaders, draws, card settings. Start here. |
| `avpx/renderer/direct3d9/d3_func.h` | The header for files that talk to Direct3D 9 themselves. It brings in the DirectX headers and the renderer's record with the device in it. |
| `avpx/renderer/direct3d9/d3d9_handles.h` | The names of the things the renderer makes on the card (a picture, a buffer, a shader), written without the DirectX headers, so the rest of the game can hold them without looking inside. |
| `avpx/renderer/direct3d9/d3_enumerate.cpp` | Reads the list of video adapters and their display modes when the game starts. Every list has a fixed size and is never written past. |
| `avpx/renderer/direct3d9/surface_pictures.cpp` | Draws the frame's solid polygons once into three pictures the size of the screen: how far each pixel is, which way it faces, and its texture's colour. The lights read these. |
| `avpx/renderer/direct3d9/pixel_lights.cpp` | Lights each pixel from the surface pictures. Each light is one rectangle on the screen, not a new drawing of the polygons. |
| `avpx/renderer/direct3d9/static_level_card.cpp` | Sends the level's walls that never move to the card once, when a level has loaded. |
| `avpx/renderer/direct3d9/static_scene.cpp`, `surface_static.cpp` | Draw those walls, and their share of the surface pictures, from that fixed buffer in place of working them out each frame. |
| `avpx/renderer/direct3d9/shadow_volumes_card.cpp` | The card's side of the shadow shapes kept from one frame to the next. |
| `avpx/renderer/direct3d9/star_globe.cpp` | Draws the globe of stars and clouds round the eye. |
| `avpx/renderer/direct3d9/editor_sky_map.cpp` | Draws the level editor's Sky Map: the balls for a sky's bodies, and the star globe. |
| `avpx/renderer/direct3d9/shader_built_in.cpp`, `shader_model.h` | The shaders compiled while the game is built and kept inside the program, and the rule for which shader model a shader file needs. |
| `avpx/renderer/direct3d9/render_compare.cpp` | A developer's check (`-rendercompare=N`): draws a frame's lists two ways into two pictures and compares every pixel. |
| `avpx/renderer/direct3d9/render_tripwire.cpp` | A stand-in for the Direct3D 9 device for runs with no screen (`-renderheadless`). It refuses every call and counts it, by call and by caller. |
| `avpx/renderer/direct3d9/shadow_debug.cpp`, `shadow_shoot.cpp` | Developers' tools for finding out what the shadows are doing: a capture of 16 frames, a flicker number, and a ray shot through one pixel. |

## Good to know

- **The calls this renderer answers are declared elsewhere.** They are in `avpx/renderer/shared/renderer.h`, and most headers of the files above are in `avpx/renderer/shared` too (`pixel_lights.h`, `static_scene.h`, `surface_pictures.h`, `star_globe.h` and others), because shared files include them in every build.
- **Not all Direct3D 9 code is in this folder.** `avpx/renderer/shared/d3d_render.cpp`, the frame's drawing path, has many parts under `#ifdef USE_D3D9` that call the device directly.
- **`render_tripwire_device.h` is made by a tool, not by hand.** Its first lines say so, and which tool: run the tool again, never edit the file.
- **`shader_built_in.cpp` includes a file that is not in the repository.** `shader_built_in_data.h` is written into the build's own folder each time the game is built, from the shader files.
- Three small headers each hold one piece kept apart so that a test can try it on its own: `light_total_picture.h` (which kind of picture can hold the lights' total), `texture_size_check.h` (refuse a texture smaller than what will be written into it) and `one_pixel_picture.h` (a 1-pixel picture of one colour; the renderer makes two at its start, "missing" and "white").
- `plain_write_picture.h` saves a Direct3D picture as a file without ever writing through a link. It is a header of its own so that `avpx/engine/files/plain_write.h` needs no Direct3D.
- `xbox_defines.h` holds one definition and no other file in `avpx` includes it.
- The OpenGL renderer has a twin for several files here. For example `star_globe.cpp` and `avpx/renderer/opengl/render_gl_star_globe.cpp` give the game the same two calls.
- The shaders this renderer compiles are the HLSL files in `avpx/shaders/hlsl`.
