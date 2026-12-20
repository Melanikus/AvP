# Shaders

A shader is a small program that runs on the graphics card. A **vertex shader** says where each corner of a triangle lands on the
screen; a **pixel shader** says what colour each pixel inside the triangle gets. This folder holds every shader the game draws with,
as plain text files, once for each of the two graphics systems the game can use.

| Folder | What is in it | A good file to start with |
|---|---|---|
| `avpx/shaders/hlsl/` | 81 shader files in HLSL, the shader language of Direct3D 9. Their comments explain each effect. | `avpx/shaders/hlsl/vertex.vsh` and `avpx/shaders/hlsl/pixel.psh`, the pair that draws the level |
| `avpx/shaders/glsl/` | The same shaders in GLSL, the shader language of OpenGL: 70 shader files, and 8 more in its sub-folder `avpx`. | `avpx/shaders/glsl/vertex.vsh.glsl`, the same vertex shader in GLSL |

## The file endings

| Ending | What the file is |
|---|---|
| `.vsh` | A vertex shader, in HLSL. |
| `.psh` | A pixel shader, in HLSL. |
| `.fxh` | A shared piece of HLSL. It is not a shader by itself: other files take it in with an `#include` line. |
| `.vsh.glsl`, `.psh.glsl`, `.fxh.glsl` | The GLSL file of the HLSL file with that name: `vertex.vsh` is `vertex.vsh.glsl`. |
| `.glslh` | A shared piece of GLSL, found only in `avpx/shaders/glsl/avpx/`. |

## How the two folders correspond

Each GLSL file is a translation of the HLSL file with the same name, and its top comment says so. The HLSL file is the one that
explains the maths and the reasons; the GLSL file says the same sums in the other language.

- 68 of the 80 HLSL files have their GLSL file in `avpx/shaders/glsl/`, under the same name with `.glsl` added.
- 7 more are in `avpx/shaders/glsl/avpx/`: six vertex shaders (`lightWater.vsh`, `rain.vsh`, `starGlobe.vsh`, `underwater.vsh`,
  `water.vsh`, `waterfall.vsh`) and `waterWaves.fxh`, which is `waterWaves.glslh` there.
- `underwaterTone.vsh` has no file of its own: `avpx/shaders/glsl/avpx/underwater.vsh.glsl` stands for it and for `underwater.vsh`.
- 4 have no GLSL file today: `editorPulsarBall.psh`, `lightSkyShip.psh`, `lightSkyShip.vsh` and `underwater.psh`.
- 1 GLSL file has no HLSL file: `avpx/shaders/glsl/underwaterHalf.psh.glsl`. Its comment says why: Direct3D does that step
  without a shader.

## Which code loads them

| Code | What it does with the shaders |
|---|---|
| `avpx/renderer/shared/render_start.cpp` | Lists the pairs the game uses (an "effect" is one vertex shader and one pixel shader), by file name. The names are the HLSL names for both renderers. |
| `avpx/renderer/shared/ShaderManager.cpp` | Keeps the shaders and effects, and asks the renderer in use to make each one. |
| `avpx/renderer/direct3d9/d3_func.cpp` | The Direct3D 9 renderer. Its `R_CreateVertexShader` and `R_CreatePixelShader` compile the HLSL files. |
| `avpx/renderer/opengl/render_gl.cpp` | The OpenGL renderer. The same two functions add `.glsl` to the name and compile the file from `avpx/shaders/glsl/`. |
| `avpx/renderer/opengl/render_gl_card.cpp` | A second, smaller way of drawing in the OpenGL renderer. It is the only code that compiles the files of `avpx/shaders/glsl/avpx/`. |
| `avpx/renderer/none/render_null_headless.cpp` | The renderer for runs with no screen. It makes no shader at all. |

## Good to know

- The game reads the shaders as text when it starts. A file that is missing or does not compile leaves its effect out, and the
  log says why.
- Six pairs are needed, not optional: the level's main pair (`vertex.vsh` and `pixel.psh`), the flat pair (`orthoVertex.vsh`,
  `orthoPixel.psh`), and the pairs for decals, particles, films and the tall text. The Direct3D 9 renderer does not start without
  them (the end of `RenderStart_MakeDeclarationsAndEffects` in `avpx/renderer/shared/render_start.cpp`). The OpenGL renderer
  starts anyway and refuses each draw whose shader was not made.
- At run time the two renderers open the files by the names `shaders/<name>` and `shaders/glsl/<name>.glsl`, beside where the
  game runs (`shaderPath` in `avpx/renderer/direct3d9/d3_func.cpp`, `kShaderFolder` in `avpx/renderer/opengl/render_gl.cpp`).
  The files in this folder are the source of those.
- A GLSL file is written to say the same sums as its HLSL file (several say "word for word" in their top comment), so a change
  to one file should be looked at in its twin too.
- The README of each sub-folder lists its files and its own rules.
