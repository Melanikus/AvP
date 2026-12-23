# HLSL shaders (Direct3D 9)

The game's shaders in HLSL, the shader language of Direct3D 9: 81 shader files, all plain text. A file ending `.vsh` is a vertex shader (where a
corner goes on the screen), `.psh` is a pixel shader (what colour a pixel gets), and `.fxh` is a shared piece that other files take in
with `#include`. These files are also where each effect is explained: the GLSL files in `avpx/shaders/glsl/` point back to them.

There are no sub-folders. A file's name starts with what it is for, so the files fall into these groups.

| Files | What they draw |
|---|---|
| `vertex.vsh`, `pixel.psh` | The level, its objects and the weapon: the game's main pair. Start here. |
| `orthoVertex.vsh`, `orthoPixel.psh`, `tallText.*` | Things drawn flat on the screen, and the large font's moving cloud. |
| `rhw.*` | Corners that are already places on the screen; the shader passes them on unchanged. |
| `tint.psh` | The level editor's tint pass (the selected object drawn in green over the level): the tint alone, or times the corner's colour. Direct3D 9 draws this pass with its fixed pipeline and never loads it; OpenGL does (`render_start.cpp`). |
| `decal.*`, `particle.*` | Decals (marks laid over a surface) and particles. |
| `fmvVertex.vsh`, `fmvPixel.psh` | The films: the pixel shader turns the film's colour format (YUV) into screen colours. |
| `surface*.vsh`, `surface*.psh` | The "surface pictures": for each pixel, how far away it is, which way it faces and its colour. The light shaders read them. |
| `lightTotal.psh`, `lightShare.psh`, `lightOne.psh`, `lightShapes.fxh` | The lights added per pixel, one pass over the screen for each light. `lightShapes.fxh` holds the sums they share. |
| `shadowBlur.*`, `volume.vsh`, `volumeCut.vsh` | Shadows: the shapes that mark where a light is blocked, and the softening of their edges. |
| `shoulderLamp.psh`, `lightLampShine.psh` | The marine's shoulder lamp and its glint. |
| `lightOneEcho.psh`, `lightOneEchoWaves.psh` | The Alien's echo vision mode: the world seen by its sounds. |
| `lightSun.psh`, `sunPass.fxh`, `sunLook.fxh`, `sunDepth.*`, `lightGun.vsh`, `lightGunSun.psh` | The sun: its light, its shadow picture, and its light on the gun and the hands. |
| `lightHole.psh`, `lightBend.fxh`, `holeLook.fxh`, `holeGas.fxh` | A black hole in place of the sun, and the sky bent round it. |
| `lightSky*.psh`, `lightSkyShip.vsh`, `skyBody.fxh`, `skyBodyLook.fxh`, `pulsarLook.fxh`, `lightLensBody.psh` | What is in the sky: stars, planets, moons, a pulsar, eclipses, auroras, ships. |
| `starGlobe.vsh`, `starGlobe.psh` | The stars and gas clouds round a star system, on a globe seen from inside. |
| `water.vsh`, `lightWater.*`, `lightWaterSun.psh`, `waterWaves.fxh`, `waterfall.vsh`, `rain.vsh`, `rain.psh` | Water, water lit per pixel, waterfalls and rain. |
| `underwater.*`, `underwaterTone.*`, `underwaterEase.psh` | How the screen looks when the eye is under the water. |
| `reliefMain.*`, `surfaceRelief.*`, `reliefMarch.fxh` | Relief mapping: a flat polygon made to look carved. `reliefMarch.fxh` explains the idea. |
| `editorBall.*`, `editorHoleBall.psh`, `editorPulsarBall.psh` | The level editor's Sky Map: each body of a star system as a little ball. |
| `debugNormals.*` | A debug view that colours each polygon by the way it faces. |

## Which code loads these files

- `avpx/renderer/shared/render_start.cpp` lists the pairs the game uses, by file name.
- `avpx/renderer/direct3d9/d3_func.cpp` compiles them (`R_CreateVertexShader`, `R_CreatePixelShader`) with Microsoft's D3DX
  library. Each file's starting function is `vs_main` for a vertex shader and `ps_main` for a pixel shader.
- `avpx/renderer/direct3d9/editor_sky_map.cpp` and `avpx/renderer/direct3d9/star_globe.cpp` name the editor's and the star
  globe's files.
- `tools/shader_bake/shader_bake.cpp` compiles every `.vsh` and `.psh` while the game is built, and
  `avpx/renderer/direct3d9/shader_built_in.cpp` keeps the result inside the program, so the game starts faster. The text files
  still win: a built-in shader is used only when every file it was made from is unchanged (checked by SHA-256, a fingerprint of
  the file's bytes). A changed file is compiled from its text when the game starts.

## Good to know

- **A file's name decides how it is compiled.** `avpx/renderer/direct3d9/shader_model.h` reads the start of the name: files
  starting `shadow`, `surface`, `light`, `relief`, `debug`, `underwaterTone`, `editor` or `starGlobe` are compiled for shader
  model 3 (longer programs, newer cards), all others for shader model 2. Renaming a file can change this.
- A card will not join a model 2 shader to a model 3 one. That is why some files are twins of another under a new name:
  `lightGun.vsh` is `vertex.vsh`, `surfaceScene.psh` is `pixel.psh`, and `underwaterTone.vsh` is `underwater.vsh`.
- A `.fxh` file is never compiled alone. Two shaders are taken in by another as well: `lightGun.vsh` takes in `vertex.vsh`, and
  `lightWaterSun.psh` takes in `lightWater.psh`.
- Many numbers reach a shader by a numbered slot, written `register(c1)` in the file. The code that sends the number uses the
  same slot, so the two must be changed together.
- Every shader must pass two checks, because they use two different compilers that do not always agree:
  `tests/compile-shaders.ps1` (Microsoft's newest compiler) and `tests/shader_test.cpp` (the game's own, older one). Any
  warning fails.
- Twelve files have no file of the same name in `avpx/shaders/glsl/`; `avpx/shaders/README.md` says where
  the GLSL of each one is, or that it has none.
