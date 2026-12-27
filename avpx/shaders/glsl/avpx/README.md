# avpx/shaders/glsl/avpx: the card layer's shaders

Eight files for the effects the OpenGL renderer draws through its own second way in: AvPx's water, the water lit per pixel, rain, waterfalls, the look under the water and the star globe. Each vertex file here is the GLSL twin of an HLSL file in `avpx/shaders/hlsl/`, and is drawn with a pixel file from the folder above (`avpx/shaders/glsl/`).

## Why a second way

The OpenGL renderer has two ways to make a shader.

1. **The game's effects.** `avpx/renderer/opengl/render_gl.cpp` takes a shader name from the game, adds `.glsl`, and reads the file from `avpx/shaders/glsl/`. It never compiles a file from this sub-folder.
2. **The card layer.** `avpx/renderer/opengl/render_gl_card.cpp` (explained at the top of `avpx/renderer/opengl/render_gl_card.h`) makes a program of its own from two files: the vertex shader (for example `avpx/shaders/glsl/avpx/rain.vsh.glsl`) and the pixel shader (for example `avpx/shaders/glsl/pixel.psh.glsl`). It exists because these effects need whole tables of numbers (two hundred ripples, a wave table, thirty-two doors), and the game's usual way of sending numbers to a shader has no room for them.

A `.glslh` file is a shared piece of GLSL, as `.fxh` is in HLSL. When a card-layer file has an `#include` line, a name ending `.fxh` is looked for in `avpx/shaders/glsl/` (with `.glsl` added) and any other name in this sub-folder.

## Every file

| File | What it is for |
|---|---|
| `avpx/shaders/glsl/avpx/lightWater.glslh` | Lights the water per pixel: every light that reaches its tile with the same sums as on a wall, its wet glint, the floor's baked light under it, and (with the sun, via avpx/shaders/hlsl/lightWaterSun.psh) the sun's light, its glint, the sky and the star's light in the water. |
| `avpx/shaders/glsl/avpx/lightWater.vsh.glsl` | Vertex half of the per-pixel lit water: places the water's corners as avpx/shaders/hlsl/water.vsh does and hands on where each is, which way the water faces there, the floor's baked light and whether the eye is above the water. |
| `avpx/shaders/glsl/avpx/rain.vsh.glsl` | Makes AvPx's rain fall on the card: each drop of every raining room moves down its fixed slanted line by the time alone, thins out far away, and stops at the roof map and at a shut door; drawn white and see-through with avpx/shaders/hlsl/pixel.psh. |
| `avpx/shaders/glsl/avpx/starGlobe.vsh.glsl` | Vertex half of the star globe: puts each corner on the screen with the game's projection and hands on its place in the eye's view, which is the way each pixel looks. |
| `avpx/shaders/glsl/avpx/underwater.vsh.glsl` | Vertex half of the under-water look (shared with avpx/shaders/hlsl/underwaterEase.psh): places the one picture laid over the whole screen, moved half a pixel so the frame's copy is read exactly. |
| `avpx/shaders/glsl/avpx/water.vsh.glsl` | Makes AvPx's water move on the card: one 128 by 128 grid of corners placed per tile by stock's two waves, every ripple that can reach it, the surface's sharpness and edge, then stock's see-through and picture; the sums live in avpx/shaders/hlsl/waterWaves.fxh, shared with avpx/shaders/hlsl/lightWater.vsh. |
| `avpx/shaders/glsl/avpx/waterfall.vsh.glsl` | Lays out AvPx's waterfall sheets on the card: one 16 by 16 grid made once, placed per sheet by its own grid of squares and given the sheet's picture run down by its scroll. |
| `avpx/shaders/glsl/avpx/waterWaves.glslh` | The waves of the water surfaces a level lays (the original game's water): the sea's waves, the wind's, the rings, and where a corner goes, for both of that water's vertex shaders. |

| File | Drawn by | With the pixel file |
|---|---|---|
| `avpx/shaders/glsl/avpx/water.vsh.glsl` | `avpx/renderer/opengl/render_gl_water.cpp` | `avpx/shaders/glsl/pixel.psh.glsl` |
| `avpx/shaders/glsl/avpx/lightWater.vsh.glsl` | the same file, when lights are added per pixel | `avpx/shaders/glsl/lightWater.psh.glsl` or `avpx/shaders/glsl/lightWaterSun.psh.glsl` |
| `avpx/shaders/glsl/avpx/rain.vsh.glsl` | `avpx/renderer/opengl/render_gl_rain.cpp` | `avpx/shaders/glsl/pixel.psh.glsl` |
| `avpx/shaders/glsl/avpx/waterfall.vsh.glsl` | `avpx/renderer/opengl/render_gl_fall.cpp` | `avpx/shaders/glsl/pixel.psh.glsl` |
| `avpx/shaders/glsl/avpx/underwater.vsh.glsl` | `avpx/renderer/opengl/render_gl_underwater.cpp` | `avpx/shaders/glsl/underwaterHalf.psh.glsl`, `avpx/shaders/glsl/underwaterEase.psh.glsl`, `avpx/shaders/glsl/underwaterTone.psh.glsl` |
| `avpx/shaders/glsl/avpx/starGlobe.vsh.glsl` | `avpx/renderer/opengl/render_gl_star_globe.cpp` | `avpx/shaders/glsl/starGlobe.psh.glsl` |
| `avpx/shaders/glsl/avpx/waterWaves.glslh` | taken in by `avpx/shaders/glsl/avpx/water.vsh.glsl` and `avpx/shaders/glsl/avpx/lightWater.vsh.glsl` | (a shared piece: the water's waves) |
| `avpx/shaders/glsl/avpx/lightWater.glslh` | taken in by `avpx/shaders/glsl/lightWater.psh.glsl` and `avpx/shaders/glsl/lightWaterSun.psh.glsl` | (a shared piece: the whole body of the lit water) |

## How it runs

For each effect a drawing file of the renderer (`avpx/renderer/opengl/render_gl_water.cpp`, `avpx/renderer/opengl/render_gl_rain.cpp`, `avpx/renderer/opengl/render_gl_fall.cpp`, `avpx/renderer/opengl/render_gl_underwater.cpp`, `avpx/renderer/opengl/render_gl_star_globe.cpp`, all in `avpx/renderer/opengl/`) asks the card layer to make a program from the two names. The card layer reads both files through the game's file calls, checks that they are text and no bigger than 256 KB, puts the version line and the helper functions in front, and compiles them. A program that does not compile or link is written to the log with its text and draws nothing; the game goes on. Every frame the drawing file sends the program its numbers by their names, arrays and all, and draws from buffers of its own.

```
avpx/renderer/opengl/render_gl_water.cpp (or rain, fall, underwater, star_globe)
        |  Program.Make("rain", "pixel", inputs, ...)
        v
avpx/renderer/opengl/render_gl_card.cpp   reads  avpx/shaders/glsl/avpx/rain.vsh.glsl    (vertex)
        |                    avpx/shaders/glsl/pixel.psh.glsl        (pixel)
        |            checks  text, at most 256 KB
        |            puts  "#version 330 core" and the helpers in front
        |            takes in  #include lines, if any (waterWaves.glslh)
        v
  compile and link ---- fails ----> logged with its text, nothing drawn
        |
        v
each frame: numbers by name (arrays too), own buffers, draw
```
