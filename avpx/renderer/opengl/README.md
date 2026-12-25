# avpx/renderer/opengl: the OpenGL renderer

This folder holds the renderer that draws with OpenGL 3.3, a graphics library found on most systems.
Two programs compile it: `avp_gl` on Linux (`CMakeLists.txt`, the list `AVP_SOURCES_RENDERER_GL` in `cmake/avp_sources.cmake`) and `AvPxGL` on Windows (`projects/windows/AvPGL.vcxproj`).

| File | What it does |
| --- | --- |
| `avpx/renderer/opengl/render_gl.cpp` | **The renderer itself.** Its start (`InitialiseDirect3D`), each frame's end (`FlipBuffers`), its buffers, shaders and draws: the `R_` calls of `avpx/renderer/shared/renderer.h` answered with OpenGL. Start here; its top comment explains the design. |
| `avpx/renderer/opengl/render_gl_textures.cpp`, `avpx/renderer/opengl/render_gl_textures.h` | The `R_` calls about pictures (make, lock, unlock, set for drawing); the header says which OpenGL texture each stage holds and whether it is clamped. |
| `avpx/renderer/opengl/gl_picture.cpp`, `avpx/renderer/opengl/gl_picture.h` | What the renderer keeps for one picture: the bytes the game wrote, and the OpenGL texture they are sent to. It knows nothing of the game's types, so a test can try it alone. |
| `avpx/renderer/opengl/render_gl_states.cpp` | The game's card settings: how a polygon mixes with what is drawn, depth writes, lines or filled polygons, smooth or blocky pictures. |
| `avpx/renderer/opengl/render_gl_screen.cpp` | Calls about the screen as a whole: fill it with a colour, save a screenshot, list the sizes it can be. |
| `avpx/renderer/opengl/render_gl_targets.cpp`, `avpx/renderer/opengl/render_gl_targets.h` | Pictures the renderer draws *into* and reads back (OpenGL framebuffers). The whole-screen passes, the surface pictures, the shadows, the sun's pictures and the look under water all go through this file for them. |
| `avpx/renderer/opengl/render_gl_screen_passes.cpp` | The whole-screen passes: one shader pair drawn over the screen, reading pictures the frame made. |
| `avpx/renderer/opengl/render_gl_surface_pictures.cpp`, `avpx/renderer/opengl/render_gl_surface_pictures.h` | Draws the frame's solid polygons into three pictures (distance, facing, colour) for the lights to read. |
| `avpx/renderer/opengl/render_gl_shadows.cpp`, `avpx/renderer/opengl/render_gl_shadow_mask.cpp`, `avpx/renderer/opengl/render_gl_shadow_mask.h` | The shadow pass: marks the pixels inside each light's shadow shapes and darkens them, and the picture that holds how much light is blocked at each pixel. |
| `avpx/renderer/opengl/render_gl_sun_pictures.cpp` | The sun's two pictures: how far the first wall is as the sun sees the level, and the same for a look straight down. |
| `avpx/renderer/opengl/render_gl_card.cpp`, `avpx/renderer/opengl/render_gl_card.h`, `avpx/renderer/opengl/render_gl_volume.h` | A second, small way to the card for drawings whose shaders need arrays of numbers. The rows below for rain, waterfalls, water and the star globe use it. |
| `avpx/renderer/opengl/render_gl_rain.cpp`, `avpx/renderer/opengl/render_gl_fall.cpp`, `avpx/renderer/opengl/render_gl_water.cpp`, `avpx/renderer/opengl/render_gl_underwater.cpp`, `avpx/renderer/opengl/render_gl_underwater.h` | Rain, waterfall sheets, water surfaces, and the look of the screen when the eye is under water. |
| `avpx/renderer/opengl/render_gl_star_globe.cpp` | The globe of stars and clouds round the eye. |
| `avpx/renderer/opengl/render_gl_binds.h`, `avpx/renderer/opengl/render_gl_binds_watch.h` | What the renderer remembers it has bound, so it sends a bind only when something changes, and how other files tell it to forget. The second wraps a file's own table of OpenGL functions so that every call that binds or lets go says so. |
| `avpx/renderer/opengl/render_gl_passes.h` | What a whole-screen pass sets for itself: the shader registers (as Direct3D 9's constant registers), and the picture a stage reads in place of the game's. |
| `avpx/renderer/opengl/render_gl_editor_sky_map.cpp` | The level editor's Sky Map: its star globe and its balls (stars, planets, moons, gas giants, pulsars, black holes) drawn behind the editor's views. |
| `avpx/renderer/opengl/render_gl_compare.cpp`, `avpx/renderer/opengl/screen_save_gl.h`, `avpx/renderer/opengl/platform_gl_readback.cpp`, `avpx/renderer/opengl/platform_gl_readback.h` | Saving what is on the screen: the whole screen at a chosen frame (`-renderscreenat=N`), as a PNG file, read back from the window's back buffer. |

## How it runs

At the start the game calls `InitialiseDirect3D` (`avpx/renderer/opengl/render_gl.cpp`). That makes the OpenGL 3.3 core context in the game's window, finds OpenGL's functions by name, takes the screen's size from the window (or from the settings, checked), sets the card as Direct3D 9's start does, and makes the two stand-in pictures and what every renderer makes (`avpx/renderer/shared/render_start.cpp`). Each frame begins with `R_BeginScene`, which clears the picture. The game then fills buffers of corners and index numbers (the renderer keeps their bytes too), sets a pair of shaders and their numbers, and asks for triangles. A draw is checked first: every index number must lie inside its buffer, or the draw is refused whole and counted. Then the renderer binds only what changed, sends the numbers the game set, and draws. The whole-screen passes, the shadows, the surface pictures, the sun's pictures, the rain, the water and the look under water draw into pictures of their own (`avpx/renderer/opengl/render_gl_targets.cpp`) or straight on the screen, through the files named above, and put the card back as they found it. A frame ends in `FlipBuffers`, which saves the screen if a frame was asked for, puts a fence after the frame so the card's copies of buffers can be reused only once the card is done with them, and swaps the buffers. `ReleaseDirect3D` writes how many draws were refused and lets everything go.

```
game  ->  InitialiseDirect3D      context, functions, screen size, starting settings
            |
            v
every frame:  R_BeginScene                         clear picture and depth
              R_Create/Lock/Unlock buffers         bytes kept here, sent to the card at a draw
              shaders + numbers from the game      avpx/shaders/glsl/<name>.glsl
              R_DrawIndexedPrimitive               every index checked, else refused
                |                                  bind what changed, send numbers, draw
                +--> pictures        render_gl_textures.cpp, gl_picture.cpp
                +--> into pictures   render_gl_targets.cpp (screen passes, shadows,
                |                    surface pictures, sun, underwater look)
                +--> AvPx drawing    render_gl_card.cpp (rain, waterfalls, water, globe)
              FlipBuffers                          screen at a frame, fence, swap
            |
            v
game  ->  ReleaseDirect3D         count of refused draws, then everything let go
```

## Good to know

- **The switch these programs define is `USE_NULL_RENDERER`, not an OpenGL one.** It means "not Direct3D 9". What makes a program an OpenGL program is that it links this folder, and not `avpx/renderer/none`, which defines the same functions.
- **This folder is not the whole OpenGL build.** The programs also link shared files that every renderer but Direct3D 9 needs, such as `avpx/renderer/shared/render_null.cpp` and `avpx/renderer/shared/render_held.cpp`. The second gives plain "nothing here" answers for features whose drawing exists only for Direct3D 9.
- **The shaders are files, in `avpx/shaders/glsl`.** For a Direct3D shader file `<name>`, this renderer reads `<name>.glsl`. A shader with no such file is not made, and the game goes on without the effect that needs it. `render_gl.cpp` lists the rules a GLSL file must follow.
- **The renderer mirrors Direct3D 9 on purpose.** The game writes its pictures in Direct3D's byte order, and this renderer takes them that way. Every vertex shader ends by moving each corner half a pixel, because the two libraries put a pixel's centre in different places (`render_gl_surface.h`).
- **What comes in is checked before it is used.** Every index number of a draw is checked against its buffer, and a draw with one outside is refused whole and counted. Picture sizes are checked before a byte is made. A shader that does not compile is written to the log and its draws are refused.
- **A file that binds something must say so.** If a new file binds a program, buffer or picture, or lets go of a bound one, it calls `RenderGL_ForgetTheBinds` (`render_gl_binds.h`), or the renderer's memory of what is bound goes wrong.
- **The window is not made here.** `avpx/platform/shared/platform_gl.h` names what the renderer needs from a window, and each system answers it in `avpx/platform`. The files using OpenGL 3.3 take OpenGL's names from the Khronos header in `dependencies/khronos-opengl`.
- Several small headers hold plain arithmetic that tests can try with no card: `render_gl_screen.h`, `render_gl_strips.h`, `render_gl_volume.h`.
- **Some top comments are older than the files beside them.** The top of `render_gl.cpp` still says that the shadows, the water and the light passes are "held" (not drawn yet), and `avpx/renderer/shared/render_held.cpp` says the same of the shadows, the surface pictures and the per-pixel lights. Yet `render_gl_shadows.cpp`, `render_gl_water.cpp`, `render_gl_surface_pictures.cpp` and `render_gl_screen_passes.cpp` are here, each saying it draws its part with OpenGL. Go by the files and the build's list, not by such a line.
