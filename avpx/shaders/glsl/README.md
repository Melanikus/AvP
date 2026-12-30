# GLSL shaders (OpenGL)

The game's shaders in GLSL, the shader language of OpenGL, for the OpenGL renderer (OpenGL 3.3 core). Each file is a translation of
the HLSL file with the same name in `avpx/shaders/hlsl/`: `avpx/shaders/hlsl/vertex.vsh` there is `vertex.vsh.glsl` here. The HLSL file explains the
maths and the reasons; the GLSL file says the same sums in OpenGL's language.

| Folder | What is in it | A good file to start with |
|---|---|---|
| `avpx/shaders/glsl/avpx/` | 8 files for the effects the OpenGL renderer draws in its own second way: water, lit water, rain, waterfalls, the look under the water and the star globe. See below. | `avpx/shaders/glsl/avpx/water.vsh.glsl` |

The 72 files in this folder itself fall into the same groups as the HLSL files (`avpx/shaders/hlsl/README.md` lists them). The ones
to read first:

| File | What it is |
|---|---|
| `vertex.vsh.glsl`, `pixel.psh.glsl` | The pair that draws the level, its objects and the weapon. Without them the level is not drawn. |
| `orthoVertex.vsh.glsl`, `orthoPixel.psh.glsl` | Things drawn flat on the screen. |
| `lightShapes.fxh.glsl` | The sums the light shaders share. Most of the files whose names start with `light` take it in. |
| `sunPass.fxh.glsl` | The sun's pass over the screen, the longest file here. |
| `underwaterHalf.psh.glsl` | The one file with no HLSL twin: it halves a picture in whole numbers, so every card gives the same answer. Direct3D does this step without a shader. |

## The sub-folder `avpx/shaders/glsl/avpx/`

Eight files for the effects the OpenGL renderer draws through its card layer (water, lit water, rain, waterfalls, the look under the water, the star globe). Their README, `avpx/shaders/glsl/avpx/README.md`, says how that layer reads them.

## Every file

Each file below is the GLSL twin of the HLSL file of the same name in `avpx/shaders/hlsl/` (without the `.glsl`), except `avpx/shaders/glsl/underwaterHalf.psh.glsl`, which has none. The eight files of the sub-folder are in its own README. Each file's head says what is missing without it and which code loads it.

| File | What it is for |
|---|---|
| `avpx/shaders/glsl/debugNormals.psh.glsl` | Pixel half of the developer's normals view: colours each pixel by the way its polygon faces, at full brightness. |
| `avpx/shaders/glsl/debugNormals.vsh.glsl` | Vertex half of the normals view: the same place on the screen as avpx/shaders/hlsl/vertex.vsh, and the corner handed on so the pixel half can find which way the polygon faces. |
| `avpx/shaders/glsl/decal.psh.glsl` | Pixel half of a decal: the texture's colour times the vertex colour. |
| `avpx/shaders/glsl/decal.vsh.glsl` | Vertex half of a decal: projects the corners and pulls them slightly toward the camera so a decal does not fight with the wall it lies on. |
| `avpx/shaders/glsl/editorBall.psh.glsl` | The level editor's Sky Map: one body of the star system drawn as a little ball with the sky's own look (avpx/shaders/hlsl/skyBodyLook.fxh), with the depth of its round face. |
| `avpx/shaders/glsl/editorBall.vsh.glsl` | The Sky Map balls' vertex shader: puts each corner on the screen with the game's projection and hands on its place in the camera's view. |
| `avpx/shaders/glsl/editorHoleBall.psh.glsl` | The editor's Sky Map: a black hole as a little ball, with the sky's hole look (avpx/shaders/hlsl/holeLook.fxh): its shadow and its disc of gas as two drawings. |
| `avpx/shaders/glsl/editorPulsarBall.psh.glsl` | The editor's Sky Map: the pulsar as a little ball with the sky's pulsar look (avpx/shaders/hlsl/pulsarLook.fxh): disc with cells, glow and two beams drawn under the ball. |
| `avpx/shaders/glsl/fmvPixel.psh.glsl` | Pixel half of the full-motion video: turns the video's Y, U and V planes into one colour. |
| `avpx/shaders/glsl/fmvVertex.vsh.glsl` | Vertex half of the video: places its rectangle with the orthographic projection and hands on the three planes' places. |
| `avpx/shaders/glsl/holeGas.fxh.glsl` | How bright the turning gas of a black hole's disc is at one pixel, read from a picture of rings made in code; each ring turns a whole number of times so the gas never jumps. |
| `avpx/shaders/glsl/holeLook.fxh.glsl` | The whole look of one black hole at one place: its shadow, its disc of glowing gas, the rim, the arch under, the brighter side and the soft glow; shared by the sky's hole shader and the editor's hole ball so both look alike. |
| `avpx/shaders/glsl/lightBend.fxh.glsl` | The sky bent round a black hole: for a sky pixel, reads the frame's copy where the look has been pulled toward the hole, fading out with distance. |
| `avpx/shaders/glsl/lightGun.vsh.glsl` | The main vertex shader again under a name the game compiles as shader model 3, so the gun can be lit by the sun (avpx/shaders/hlsl/lightGunSun.psh). |
| `avpx/shaders/glsl/lightGunSun.psh.glsl` | Lights the gun and the hands with the sun: the game's own pixel sum plus the sun's light where the gun stands in the sun, from the sun's own two pictures at the eye. |
| `avpx/shaders/glsl/lightHole.psh.glsl` | The sun's light when the star is a black hole: the hole's shadow, gas and glow in the star's place, the sky bent round it, the gas covering what is behind it. |
| `avpx/shaders/glsl/lightLampShine.psh.glsl` | The wet glint where the marine's shoulder lamp lands, worked from the way each pixel faces, only inside the spot. |
| `avpx/shaders/glsl/lightLensBody.psh.glsl` | The pulsar of the black hole and pulsar pair, bent round the hole by its own lens and added to the frame: its ball read where the bend says and its beams found point by point. |
| `avpx/shaders/glsl/lightOne.psh.glsl` | One light's share of a pixel's light, with its soft shadow and glint, for the lights lit per pixel. |
| `avpx/shaders/glsl/lightOneEcho.psh.glsl` | The Alien's echo mode: a black world seen as pale-blue outlines and faint texture where a sound's wave has reached, with layers of the walls' texture throbbing off with her heartbeat. |
| `avpx/shaders/glsl/lightOneEchoWaves.psh.glsl` | The echo's first pass: adds up all the frame's sound waves once at each pixel into a picture of two numbers (strength and notes). |
| `avpx/shaders/glsl/lightShapes.fxh.glsl` | What the light shaders share: the surface pictures they read, where a pixel is, how much light one light gives a spot (LightShape), the wet glint and the shoulder lamp's numbers. |
| `avpx/shaders/glsl/lightShare.psh.glsl` | One light's share of all the light on a pixel, written in grey so the mask holds the part of each pixel's light that is blocked. |
| `avpx/shaders/glsl/lightSkyAurora.psh.glsl` | Draws the aurora over a world with a magnetic field: gathers the light of curtains in a shell round the world along each sky pixel's look, added to the sky; on a world whose air is the pulsar's shield also draws thin crawling lines of light over the whole sky. |
| `avpx/shaders/glsl/lightSkyBody.psh.glsl` | Draws one body of the star system (a second star, a planet or a moon) on the sky pixels that look at it: its ball, picture, air, clouds and halo, hiding what is behind it by night and by twilight; for stars it also adds their light on the lit map. Its registers are listed in its head. |
| `avpx/shaders/glsl/lightSkyEclipse.psh.glsl` | Draws an eclipse's look (corona, chromosphere, diamond ring, glare) for the body covering the sun most, and the sky seen on the face of any body that is in front of the sun's disc; added over the frame straight after that body's own pass. |
| `avpx/shaders/glsl/lightSkyHoleBody.psh.glsl` | Draws a black hole that is not the map's sun (a system can hold two) on the sky, with the look of the editor's hole ball (avpx/shaders/hlsl/holeLook.fxh): its shadow hides what is behind it and its disc's light is added; it bends no sky. |
| `avpx/shaders/glsl/lightSkyRing.psh.glsl` | Draws one half of a planet's ring on the sky (a proof): its far half before the planet's own pass and its near half after, lit by the planet's star, with the planet's shadow on it. |
| `avpx/shaders/glsl/lightSkyPulsar.psh.glsl` | Draws a star system's pulsar on the sky (disc, glow, two turning beams, on a small ball the cells of its face) and, for a star, its light on the lit map; the pulsar has its own shader because it would not fit with the eclipse's look in one. |
| `avpx/shaders/glsl/lightSun.psh.glsl` | The sun's light on every pixel: how squarely a surface faces it, whether its ray reached it (the shadow picture), and the open sky above it; on sky pixels it draws the sun's disc and what is round it. Shares avpx/shaders/hlsl/sunPass.fxh with avpx/shaders/hlsl/lightHole.psh. |
| `avpx/shaders/glsl/lightTotal.psh.glsl` | Adds one light into a total at each pixel it reaches, in two channels (red: lights baked into the walls; green: lights added per pixel), so each light can then take its share of the total. |
| `avpx/shaders/glsl/lightWater.psh.glsl` | Lights the water per pixel: every light that reaches its tile with the same sums as on a wall, its wet glint, the floor's baked light under it, and (with the sun, via avpx/shaders/hlsl/lightWaterSun.psh) the sun's light, its glint, the sky and the star's light in the water. |
| `avpx/shaders/glsl/lightWaterSun.psh.glsl` | The per-pixel lit water with the sun's lines switched in (avpx/shaders/hlsl/lightWater.psh with WATER_WITH_THE_SUN); used only on a frame when the sun lights the walls. |
| `avpx/shaders/glsl/orthoPixel.psh.glsl` | Pixel half of the flat screen quads (menus, HUD pictures, overlays): the texture times the vertex colour. |
| `avpx/shaders/glsl/orthoVertex.vsh.glsl` | Vertex half of the flat screen quads: places each corner with the orthographic projection and passes the colour and picture place on; shared with the shoulder lamp's pass. |
| `avpx/shaders/glsl/particle.psh.glsl` | Pixel half of the particles: the texture times the vertex colour. |
| `avpx/shaders/glsl/particle.vsh.glsl` | Vertex half of the particles: places each corner with the projection and passes the colour and picture place on. |
| `avpx/shaders/glsl/pixel.psh.glsl` | The game's main pixel shader: the texture times the vertex colour plus the vertex's shine; draws the level, the aliens and the weapon, and is the pixel half of the water, waterfall and shadow-volume effects too. |
| `avpx/shaders/glsl/pulsarLook.fxh.glsl` | A pulsar's own look at one place on its disc or round it: disc darker toward the edge, glow, two turning beams, and on a small ball the cells of its face; shared by the sky and the editor's ball. |
| `avpx/shaders/glsl/reliefMain.psh.glsl` | Pixel half of the relief-map draw: marches the eye's line down through the height picture to find the part of the texture this pixel really shows, then lights it as avpx/shaders/hlsl/pixel.psh does (the level's baked light in the vertex colour). |
| `avpx/shaders/glsl/reliefMain.vsh.glsl` | Vertex half of the relief-map draw: places a polygon exactly where avpx/shaders/hlsl/vertex.vsh would and passes on the normal and tangent the march needs (a zero tangent where nobody wrote the polygon down). |
| `avpx/shaders/glsl/reliefMarch.fxh.glsl` | The walk that makes a flat polygon look carved: it finds the spot of a depth map the eye really sees, in a fixed number of steps a file cannot lengthen. |
| `avpx/shaders/glsl/rhw.psh.glsl` | Pixel half of the already-transformed (screen-space) vertex draws: gives the vertex colour as it is. |
| `avpx/shaders/glsl/rhw.vsh.glsl` | Vertex half of the already-transformed (rhw) draws: passes the corners' colour and picture place on with the projection applied. |
| `avpx/shaders/glsl/shadowBlur.psh.glsl` | Softens the edge of a shadow by averaging the mask of blocked light round each pixel (leaving out neighbours on another surface, and less with distance) and says how much of the pixel to keep; the result is what the baked-light mask is multiplied by. |
| `avpx/shaders/glsl/shadowBlur.vsh.glsl` | Vertex shader for one rectangle over the whole screen (corners already at the screen's edges); used by every full-screen pass: the lights, the sun, the black hole, the sky's bodies, the aurora, the echo, the shadows' softening. |
| `avpx/shaders/glsl/shoulderLamp.psh.glsl` | Paints the marine's shoulder lamp over the finished picture: a soft round spot (the only part that lights anything, and adds the walls' own colour in a dark room) and a faint cone of haze from the shoulder; every size and strength comes from the game. |
| `avpx/shaders/glsl/skyBody.fxh.glsl` | What a star system body's two passes share: its registers, and where a pixel is on the body's disc (found the same way for the sky and the editor). |
| `avpx/shaders/glsl/skyBodyLook.fxh.glsl` | A star system body's own look at one place on its disc: a star's disc and glow, a planet's or moon's lit ball with a giant's bands, its picture, air, clouds and halo. |
| `avpx/shaders/glsl/starGlobe.psh.glsl` | Draws the stars and soft gas clouds round a star system on a globe seen from inside, made wholly from the way each pixel looks and the system's own number (no sky picture): same sky every frame, run and card. |
| `avpx/shaders/glsl/sunDepth.psh.glsl` | Writes the sun's shadow picture: how far along the sun's rays each wall is; a hole in a texture (alpha 0) casts no shadow, as the game draws nothing there. |
| `avpx/shaders/glsl/sunDepth.vsh.glsl` | Vertex half of the sun's shadow picture: places each corner of the level's fixed walls where the sun sees it (across, up, along the rays). |
| `avpx/shaders/glsl/sunLook.fxh.glsl` | How the sun's shadows and the open sky are read, for every shader that lights with the sun: sixteen look-ups into the shadow picture and into the sky picture. |
| `avpx/shaders/glsl/sunPass.fxh.glsl` | Everything the sun's pass over the screen works out except the star itself: the sky round it, the ice rings, the cloud banks, and the sun's share on a surface. Shared by the star's shader and the black hole's. |
| `avpx/shaders/glsl/surface.psh.glsl` | Writes, once a frame, what every light needs to know about each pixel into three pictures: its distance, which way it faces and its texture's colour (alpha 1 where a surface is), clipping holes in textures as the game's own alpha test does. |
| `avpx/shaders/glsl/surface.vsh.glsl` | Vertex half of the surface pictures: puts a polygon of the main list where the game drew it, and off screen those not written down or already drawn from the fixed buffer. |
| `avpx/shaders/glsl/surfaceRelief.psh.glsl` | `avpx/shaders/glsl/surface.psh.glsl` with relief: tilts each pixel's normal by the texture's relief picture and, for the Relief map lighting, reads the texture where the line of sight really lands (the march in avpx/shaders/hlsl/reliefMarch.fxh). |
| `avpx/shaders/glsl/surfaceRelief.vsh.glsl` | Vertex half of avpx/shaders/hlsl/surfaceRelief.psh: avpx/shaders/hlsl/surface.vsh with the tangent (the way the texture runs across the polygon) passed along too. |
| `avpx/shaders/glsl/surfaceScene.psh.glsl` | Pixel half of the level's fixed-buffer walls drawn into the scene: the texture times the light plus the highlight, the same sum as avpx/shaders/hlsl/pixel.psh (its own twin because a card will not join model 2 to model 3). |
| `avpx/shaders/glsl/surfaceScene.vsh.glsl` | Draws the level's fixed-buffer walls into the scene: puts each corner where the game's own sum and its cut to whole numbers put it, and works out the game's light for it (baked light plus up to 64 live lights, then the game's gamma curve) on the card. |
| `avpx/shaders/glsl/surfaceSceneCompare.psh.glsl` | Writes the scene's walls' colour and distance into the surface pictures so the card's fixed-buffer route and the game's own route can be compared (a check). |
| `avpx/shaders/glsl/surfaceSceneReplay.vsh.glsl` | Vertex half of that comparison: draws only the polygons of the game's own list that are also in the fixed buffer, putting the rest off screen. |
| `avpx/shaders/glsl/surfaceStatic.vsh.glsl` | The surface pictures' vertex pass for polygons in the fixed buffer on the card: the game's own world-to-view sum and cut to whole numbers, so they land on exactly the pixels the game drew. |
| `avpx/shaders/glsl/tallText.psh.glsl` | Pixel half of the menus' large text with smoke: where the font's pixel is a letter it blends in the moving cloud picture, elsewhere it draws the font as it is. |
| `avpx/shaders/glsl/tallText.vsh.glsl` | Vertex half of the large menu text: places it with the orthographic projection and makes the cloud picture's place from the corner and the cloaking phase, so the smoke moves. |
| `avpx/shaders/glsl/tint.psh.glsl` | The level editor's tint pass for the OpenGL renderer: draws the selected object in the tint (times the corner's colour for a filled polygon); Direct3D 9 does the same with its fixed pipeline and never loads it. |
| `avpx/shaders/glsl/underwaterEase.psh.glsl` | Eases the under-water place's tone: the frame halved down to a few pixels, drawn over the last frames' by a share that follows the time, so the water's colour follows what is behind it without flicker. |
| `avpx/shaders/glsl/underwaterHalf.psh.glsl` | One halving of a picture in whole numbers, so every card gives the same answer: it takes the frame's copy down to a few pixels each way for the under-water look's tone. (No HLSL twin.) |
| `avpx/shaders/glsl/underwaterTone.psh.glsl` | The under-water look with the water's colour taken from the place (what is behind the water, and the water's own picture): the rest as avpx/shaders/hlsl/underwater.psh. Needs shader model 3. |
| `avpx/shaders/glsl/vertex.vsh.glsl` | The game's main vertex shader: applies the view and projection to each corner and passes the texture place, light colour and shine on; draws the level, the aliens and the weapon, and is the vertex half of avpx/shaders/hlsl/pixel.psh. |
| `avpx/shaders/glsl/volume.vsh.glsl` | Puts a kept shadow prism on the screen with one matrix (the prism's corners stay on the card in world numbers); no colour, only the stencil is marked. |
| `avpx/shaders/glsl/volumeCut.vsh.glsl` | Finishes each corner of a kept shadow prism every frame: the game's own cut to whole numbers, then the ray from the light, near end just past the corner and far end far along it, so the prism stays in step with its wall. |

Files of the HLSL folder with no file here, so that the OpenGL renderer holds their effects: `avpx/shaders/hlsl/lightLampGlass.psh` and `avpx/shaders/hlsl/lightLampGlass.vsh` (the lamp's light on glass), `avpx/shaders/hlsl/lightSkyShip.psh` and `avpx/shaders/hlsl/lightSkyShip.vsh` (ships in the sky) and `avpx/shaders/hlsl/underwater.psh` (the plain look under the water: the fuller `underwaterTone.psh.glsl` is always drawn).

## How it runs

At the start the game asks its effect system for pairs of shaders by name, for example the effect `lightOne` is the vertex file `avpx/shaders/hlsl/shadowBlur.vsh` with the pixel file `avpx/shaders/hlsl/lightOne.psh` (`avpx/renderer/shared/render_start.cpp`). In the OpenGL renderer `R_CreateVertexShader` and `R_CreatePixelShader` (`avpx/renderer/opengl/render_gl.cpp`) read the file of that name with `.glsl` added from this folder, put `#version 330 core` and two helper functions in front, replace each `#include` line (for example `#include "avpx/shaders/hlsl/lightShapes.fxh"`) by the text of the matching `.glsl` file (`lightShapes.fxh.glsl`; one level only), read the `// register(cN)` comments of the uniforms, and compile. A missing file, one that is not plain text or is too long, or one that does not compile, holds the effect: it is left out and the log says why. Every frame the renderer sets each uniform by its name or its register and draws. The effects of the sub-folder `avpx/shaders/glsl/avpx/` are made by the card layer instead (see its README).

```
avpx/renderer/shared/render_start.cpp   effectSystem->Add("lightOne", "avpx/shaders/hlsl/shadowBlur.vsh", "avpx/shaders/hlsl/lightOne.psh")
        |
        v
avpx/renderer/opengl/render_gl.cpp      R_CreateVertexShader / R_CreatePixelShader
        |            reads  avpx/shaders/glsl/shadowBlur.vsh.glsl
        |                    avpx/shaders/glsl/lightOne.psh.glsl
        |            puts  "#version 330 core" and the helpers in front
        |            takes in  #include "avpx/shaders/hlsl/lightShapes.fxh"  ->  lightShapes.fxh.glsl
        |            reads  // register(cN)  comments on uniforms
        v
   compile and link ---- no file, not text, too long, no compile ----> effect HELD
        |                                                              (left out; the log says why)
        v
each frame: the renderer sets the uniforms (by name or register) and draws

water, rain, waterfalls, the look under the water, the star globe go through the card layer instead:
see avpx/shaders/glsl/avpx/README.md
```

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
