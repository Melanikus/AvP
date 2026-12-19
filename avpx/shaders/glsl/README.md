# GLSL shaders (OpenGL)

The game's shaders in GLSL, the shader language of OpenGL, for the OpenGL renderer (OpenGL 3.3 core). Each file is a translation of
the HLSL file with the same name in `avpx/shaders/hlsl/`: `vertex.vsh` there is `vertex.vsh.glsl` here. The HLSL file explains the
maths and the reasons; the GLSL file says the same sums in OpenGL's language.

| Folder | What is in it | A good file to start with |
|---|---|---|
| `avpx/shaders/glsl/avpx/` | 8 files for the effects the OpenGL renderer draws in its own second way: water, lit water, rain, waterfalls, the look under the water and the star globe. See below. | `avpx/shaders/glsl/avpx/water.vsh.glsl` |

The 70 files in this folder itself fall into the same groups as the HLSL files (`avpx/shaders/hlsl/README.md` lists them). The ones
to read first:

| File | What it is |
|---|---|
| `vertex.vsh.glsl`, `pixel.psh.glsl` | The pair that draws the level, its objects and the weapon. Without them the level is not drawn. |
| `orthoVertex.vsh.glsl`, `orthoPixel.psh.glsl` | Things drawn flat on the screen. |
| `lightShapes.fxh.glsl` | The sums the light shaders share. Most `light*.psh.glsl` files take it in. |
| `sunPass.fxh.glsl` | The sun's pass over the screen, the longest file here. |
| `underwaterHalf.psh.glsl` | The one file with no HLSL twin: it halves a picture in whole numbers, so every card gives the same answer. Direct3D does this step without a shader. |

## What `avpx/shaders/glsl/avpx/` is

The OpenGL renderer has two ways to make a shader, and this sub-folder belongs to the second.

1. **The game's effects.** `avpx/renderer/opengl/render_gl.cpp` takes a shader name from the game, adds `.glsl`, and reads the
   file from this folder. It never compiles a file from the sub-folder.
2. **The card layer.** `avpx/renderer/opengl/render_gl_card.cpp` (explained at the top of `render_gl_card.h` beside it) makes a
   program of its own from two files: the vertex shader `avpx/shaders/glsl/avpx/<name>.vsh.glsl` and the pixel shader
   `avpx/shaders/glsl/<name>.psh.glsl`. It exists because these effects need whole tables of numbers (two hundred ripples, a
   wave table, thirty-two doors), and the game's usual way of sending numbers to a shader has no room for them.

| File in `avpx/shaders/glsl/avpx/` | Used by | Drawn with the pixel shader |
|---|---|---|
| `water.vsh.glsl` | `avpx/renderer/opengl/render_gl_water.cpp` | `pixel.psh.glsl` |
| `lightWater.vsh.glsl` | the same file, when lights are added per pixel | `lightWater.psh.glsl` or `lightWaterSun.psh.glsl` |
| `rain.vsh.glsl` | `avpx/renderer/opengl/render_gl_rain.cpp` | `pixel.psh.glsl` |
| `waterfall.vsh.glsl` | `avpx/renderer/opengl/render_gl_fall.cpp` | `pixel.psh.glsl` |
| `underwater.vsh.glsl` | `avpx/renderer/opengl/render_gl_underwater.cpp` | `underwaterHalf.psh.glsl`, `underwaterEase.psh.glsl`, `underwaterTone.psh.glsl` |
| `starGlobe.vsh.glsl` | `avpx/renderer/opengl/render_gl_star_globe.cpp` | `starGlobe.psh.glsl` |
| `waterWaves.glslh` | taken in by `water.vsh.glsl` and `lightWater.vsh.glsl` | (a shared piece: the water's waves) |
| `lightWater.glslh` | taken in by `lightWater.psh.glsl` and `lightWaterSun.psh.glsl` | (a shared piece: the whole body of the lit water) |

A `.glslh` file is a shared piece of GLSL, as `.fxh` is in HLSL. When a card-layer file has an `#include` line, a name ending
`.fxh` is looked for in this folder (with `.glsl` added) and any other name in the sub-folder.

## Good to know

- **The rules for writing a file here** are in `avpx/renderer/opengl/render_gl.cpp`, under the heading THE RULES FOR A GLSL FILE.
  In short: no `#version` line (the loader adds `#version 330 core` and two helper functions); a shader's inputs, outputs and
  pictures have fixed names; the numbers from the game keep their HLSL names; every vertex shader ends with `FromDirect3D(...)` and every
  pixel shader with `AlphaTested(...)`, unless the file says why not.
- An `#include` line must be nothing but `#include "name"`, and a file taken in may not take in another.
- A shader with no file here is "held": the effect is left out, the log says which file is missing, and the game goes on.
  The same happens to a file that is not plain text, is over 256 KB, or does not compile.
- `lightWater.psh.glsl` and `lightWaterSun.psh.glsl` hold only a few `#include` lines: the body of both is
  `avpx/shaders/glsl/avpx/lightWater.glslh`. Only the card layer can make them, because only its reader looks in the sub-folder.
- `avpx/shaders/hlsl/underwater.psh` (the plain look under the water) has no file here: the OpenGL renderer always draws the
  fuller look, `underwaterTone.psh.glsl`.
- Two tests draw with these files on a real OpenGL window and check the pixels: `tests/linux/gl_hud_shader_probe.cpp` and
  `tests/linux/gl_editor_shader_probe.cpp`.
