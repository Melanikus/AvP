# avpx/renderer/none: the renderer that draws nothing

This folder holds a renderer with no screen and no graphics card behind it.
It lets the game load a level and run its frames as usual, with nothing drawn. This is called a "headless" run; a test or a dedicated server is an example.
Only the Linux program `avp_headless` compiles it (`CMakeLists.txt`, the list `AVP_SOURCES_RENDERER_NULL` in `cmake/avp_sources.cmake`).

| File | What it does |
| --- | --- |
| `avpx/renderer/none/render_null_headless.cpp` | **The renderer itself.** Its start (`InitialiseDirect3D`), each frame's end (`FlipBuffers`), and its answers to the `R_` calls of `avpx/renderer/shared/renderer.h` for buffers, shaders, draws, pictures and the screen. Start here; its top comment says what each group of calls answers and why. |
| `avpx/renderer/none/render_null_states.cpp` | The game's card settings (how a polygon mixes with what is drawn, depth writes, filtering, wrapping). There is no card, so only the game's own record of them is kept, because the game reads it back. |
| `avpx/renderer/none/render_null_screen_passes.cpp` | The whole-screen passes (`avpx/renderer/shared/render_screen_passes.h`). It hands the game a renderer whose every request does nothing, and has no pictures to give. |
| `avpx/renderer/none/render_null_shadows.cpp` | The shadow pass's calls (`avpx/renderer/shared/shadow_marks.h`). The pass asks whether it can run, hears no, and draws nothing. |
| `avpx/renderer/none/render_null_sun_pictures.cpp` | The sun's pictures (`avpx/renderer/shared/sun_pictures.h`). None is ever made, so the game draws no sun pass. |

## How it runs

At the start the game calls `InitialiseDirect3D` (`avpx/renderer/none/render_null_headless.cpp`). It reads the screen's size from the settings file and sets the game's record of the screen, makes the two stand-in pictures ("missing" and "white") so every later picture gets the same number as on Windows, and calls `RenderStart_Make` (`avpx/renderer/shared/render_start.cpp`), where every effect answers no because no shader can be made. Every call the game then makes to the renderer gets a chosen answer: a buffer or a shader is refused, a settings call changes only the game's own record (`avpx/renderer/none/render_null_states.cpp`), a picture is held in memory only, and each whole-screen pass, shadow call and sun picture does nothing or is refused. A frame ends in `FlipBuffers`, which only times the frame. `ReleaseDirect3D` writes the same one log line as the Direct3D 9 run with no screen and lets the pictures' records go.

```
game  ->  InitialiseDirect3D   screen size from the settings, two stand-in pictures,
            |                  RenderStart_Make: every effect answers "no shader"
            v
every frame:  R_ calls (avpx/renderer/shared/renderer.h)  ->  buffers, shaders, draws: refused (false)
                                         settings: only the record is kept (render_null_states.cpp)
                                         pictures: in memory, no card
              whole-screen passes     ->  render_null_screen_passes.cpp: nothing
              shadow and sun calls    ->  render_null_shadows.cpp, render_null_sun_pictures.cpp: no
              FlipBuffers             ->  frame timing only
            |
            v
game  ->  ReleaseDirect3D      the pictures' count in the log, their records go
```

## Good to know

- **"Nothing" is a chosen answer for each call, not an empty function.** Making a buffer says no, as a card that refused one would. Letting go of one says yes, because there is nothing to let go of. A picture is still made, in memory only, and gets its bytes while the game has it locked, because the game reads its files into pictures and checks them.
- **The answers copy the Direct3D 9 program run with no screen.** That program has a developer switch, `-renderheadless`, which puts a stand-in in place of the card (`avpx/renderer/shared/render_tripwire.h`). The two kinds of run are meant to play the same game frame by frame, so where one keeps a number, the other keeps the same number.
- **This folder is not the whole headless build.** `avp_headless` also links shared files that every renderer but Direct3D 9 needs: `avpx/renderer/shared/render_null.cpp`, `avpx/renderer/shared/render_null_sky.cpp`, `avpx/renderer/shared/render_held.cpp`, `avpx/renderer/shared/render_no_d3d.cpp`, `avpx/renderer/shared/render_frustum.cpp` and `avpx/renderer/shared/render_effects.cpp`. The OpenGL programs link those too.
- **The files named `render_null_*` are in two folders.** The ones here belong to this renderer alone. The ones in `avpx/renderer/shared` are also built into the OpenGL programs, in spite of the name.
- **The switch is `USE_NULL_RENDERER`**, which the OpenGL programs define as well. What makes a program headless is that it links this folder and not `avpx/renderer/opengl`. The two folders define the same functions, so a program can hold only one of them.
- **Do not add drawing here.** The files here answer as a card that refuses would. A function that `avpx/renderer/opengl` gives the shared code needs a body for `avp_headless` too, here or in one of the shared files above, because that program never links the OpenGL folder.
- `avpx/renderer/shared/render_seam.cpp` holds the other "nothing" piece: `RenderSeam_Nothing()`, a `RenderBackend` whose requests all do nothing. `render_null_screen_passes.cpp` hands that one to the game.
