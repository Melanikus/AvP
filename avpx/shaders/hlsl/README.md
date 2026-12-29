# HLSL shaders (Direct3D 9)

The game's shaders in HLSL, the shader language of Direct3D 9: 136 files, all plain text. A file ending `.vsh` is a vertex shader (where a
corner goes on the screen; 43 of them), `.psh` a pixel shader (what colour a pixel gets; 72), and `.fxh` a shared piece that other files take in
with `#include` (21). Each file's head says what it is for and what to read first. These files are also where each effect is
explained: the GLSL files in `avpx/shaders/glsl/` point back to them.

## How it runs

At the start, `avpx/renderer/shared/render_start.cpp` asks for every effect by name: one vertex shader and one pixel shader drawn together
(`avpx/renderer/shared/ShaderManager.cpp` keeps the lists, and each file is made once however many effects name it). A file is taken from the
compiled copy baked into the program (`avpx/renderer/direct3d9/shader_built_in.cpp`, made at the build by
`tools/shader_bake/shader_bake.cpp`) when the build made it from these very bytes, else compiled from its text by Microsoft's D3DX
(`avpx/renderer/direct3d9/d3_func.cpp`). An effect a folder or a card lacks is left out, and what it draws is drawn without it, saying so in the
log; only six effects are needed to start at all. Each frame the drawing code (`avpx/renderer/shared/d3d_render.cpp`) sets an effect, sends
its numbers to the registers the file names, and draws. On the last drawing of a frame, in this order (the water and the weather have the most steps):

```
start:  each effect = a name + a .vsh + a .psh --> the lists of effects and shaders
        a baked copy if the file is unchanged, else D3DX compiles the text

frame, the last drawing:
  the main list ......... vertex.vsh + pixel.psh (reliefMain.* with Relief map;
                          debugNormals.* in the normals view); fixed walls: surfaceScene.*
  ToyShadows_Draw ....... surface pictures (surface*), then for each light: prisms
                          (volume, volumeCut), lightTotal > lightShare > lightOne,
                          shadowBlur; the echo mode's lightOneEcho*
  DrawTheSun ............ sunDepth, lightSun or lightHole, the sky's bodies
                          (lightSky*), the lens (lightLensBody), the star globe
  the shoulder lamp ..... shoulderLamp.psh, lightLampShine; lightLampGlass on glass
 the water and the weather:
  level's water ......... waterfall.vsh, then water.vsh or lightWater.*
  the movers, a frame ... on a level with movers, once a frame before its steps: snowCardMovers (each side, each batch
                          of feet) > snowCardWidths; the step's flux then reads the widths it wrote
  AvPxSnowCard_Step ..... a step of water: snowCardPairs x2 > snowCardFlux > snowCardFall > snowCardTaps > snowCardDoors
                                     > snowCardLips > snowCardShed
                          a step of snow:  snowCardFall > snowCardLips > snowCardShed
                          then:      snowCardRead x2 > snowCardFlow > snowCardWaves > snowCardTrail
  AvPxFloodSnow_DrawOnCard  ground (floodSnowGround/Snow), wall snow (floodSnowWall), the one water
                            surface (waterSurface), curtains (floodSnowCurtain), balls, strips
  AvPxWaterColumn_DrawOnCard  the rings on the water where each water source's column lands (floodSnowRings),
                            the column itself (floodSnowColumn), the funnel over each water drain (floodSnowSink),
                            then the spray drops where each column strikes (floodSnowSpray) and round each
                            drain's mouth (floodSnowSinkSpray)
                            -- these read the card's pictures through snowPools.fxh
  HeightFog_DrawOnCard ... floodSnowFog.psh, one pass over the screen
  AvPxRain_DrawOnCard .... rain.vsh + rain.psh, or snow.vsh + snow.psh for flakes
  AvPxSnowCard_DrawCheck . snowCardCheck.psh (a developer's view only)
 then:
  particles, the weapon . particle.*, vertex.vsh or lightGun.vsh + lightGunSun.psh
  DrawUnderwater ........ underwater.* or underwaterTone.*, underwaterEase.psh
then the HUD and menus:   orthoVertex/orthoPixel, tallText, rhw; films: fmv*
```

## The files

### The level, its objects and the screen

The game's own draws, each a vertex shader and a pixel shader.

| File | What it is for |
|---|---|
| `vertex.vsh` | The game's main vertex shader: applies the view and projection to each corner and passes the texture place, light colour and shine on; draws the level, the aliens and the weapon, and is the vertex half of pixel.psh. |
| `pixel.psh` | The game's main pixel shader: the texture times the vertex colour plus the vertex's shine; draws the level, the aliens and the weapon, and is the pixel half of the water, waterfall and shadow-volume effects too. |
| `orthoVertex.vsh` | Vertex half of the flat screen quads: places each corner with the orthographic projection and passes the colour and picture place on; shared with the shoulder lamp's pass. |
| `orthoPixel.psh` | Pixel half of the flat screen quads (menus, HUD pictures, overlays): the texture times the vertex colour. |
| `tallText.vsh` | Vertex half of the large menu text: places it with the orthographic projection and makes the cloud picture's place from the corner and the cloaking phase, so the smoke moves. |
| `tallText.psh` | Pixel half of the menus' large text with smoke: where the font's pixel is a letter it blends in the moving cloud picture, elsewhere it draws the font as it is. |
| `rhw.vsh` | Vertex half of the already-transformed (rhw) draws: passes the corners' colour and picture place on with the projection applied. |
| `rhw.psh` | Pixel half of the already-transformed (screen-space) vertex draws: gives the vertex colour as it is. |
| `tint.psh` | The level editor's tint pass for the OpenGL renderer: draws the selected object in the tint (times the corner's colour for a filled polygon); Direct3D 9 does the same with its fixed pipeline and never loads it. |
| `decal.vsh` | Vertex half of a decal: projects the corners and pulls them slightly toward the camera so a decal does not fight with the wall it lies on. |
| `decal.psh` | Pixel half of a decal: the texture's colour times the vertex colour. |
| `particle.vsh` | Vertex half of the particles: places each corner with the projection and passes the colour and picture place on. |
| `particle.psh` | Pixel half of the particles: the texture times the vertex colour. |
| `fmvVertex.vsh` | Vertex half of the video: places its rectangle with the orthographic projection and hands on the three planes' places. |
| `fmvPixel.psh` | Pixel half of the full-motion video: turns the video's Y, U and V planes into one colour. |
| `debugNormals.vsh` | Vertex half of the normals view: the same place on the screen as vertex.vsh, and the corner handed on so the pixel half can find which way the polygon faces. |
| `debugNormals.psh` | Pixel half of the developer's normals view: colours each pixel by the way its polygon faces, at full brightness. |

### Lights per pixel and shadows

The surface pictures written once a frame, then one pass over the screen for each light, and the shadows' prisms and softening.

| File | What it is for |
|---|---|
| `surface.vsh` | Vertex half of the surface pictures: puts a polygon of the main list where the game drew it, and off screen those not written down or already drawn from the fixed buffer. |
| `surface.psh` | Writes, once a frame, what every light needs to know about each pixel into three pictures: its distance, which way it faces and its texture's colour (alpha 1 where a surface is), clipping holes in textures as the game's own alpha test does. |
| `surfaceStatic.vsh` | The surface pictures' vertex pass for polygons in the fixed buffer on the card: the game's own world-to-view sum and cut to whole numbers, so they land on exactly the pixels the game drew. |
| `surfaceScene.vsh` | Draws the level's fixed-buffer walls into the scene: puts each corner where the game's own sum and its cut to whole numbers put it, and works out the game's light for it (baked light plus up to 64 live lights, then the game's gamma curve) on the card. |
| `surfaceScene.psh` | Pixel half of the level's fixed-buffer walls drawn into the scene: the texture times the light plus the highlight, the same sum as pixel.psh (its own twin because a card will not join model 2 to model 3). |
| `surfaceSceneCompare.psh` | Writes the scene's walls' colour and distance into the surface pictures so the card's fixed-buffer route and the game's own route can be compared (a check). |
| `surfaceSceneReplay.vsh` | Vertex half of that comparison: draws only the polygons of the game's own list that are also in the fixed buffer, putting the rest off screen. |
| `lightShapes.fxh` | What the light shaders share: the surface pictures they read, where a pixel is, how much light one light gives a spot (LightShape), the wet glint and the shoulder lamp's numbers. |
| `lightTotal.psh` | Adds one light into a total at each pixel it reaches, in two channels (red: lights baked into the walls; green: lights added per pixel), so each light can then take its share of the total. |
| `lightShare.psh` | One light's share of all the light on a pixel, written in grey so the mask holds the part of each pixel's light that is blocked. |
| `lightOne.psh` | One light's share of a pixel's light, with its soft shadow and glint, for the lights lit per pixel. |
| `shadowBlur.vsh` | Vertex shader for one rectangle over the whole screen (corners already at the screen's edges); used by every full-screen pass: the lights, the sun, the sky bodies, the fog, the snow card passes. |
| `shadowBlur.psh` | Softens the edge of a shadow by averaging the mask of blocked light round each pixel (leaving out neighbours on another surface, and less with distance) and says how much of the pixel to keep; the result is what the baked-light mask is multiplied by. |
| `volume.vsh` | Puts a kept shadow prism on the screen with one matrix (the prism's corners stay on the card in world numbers); no colour, only the stencil is marked. |
| `volumeCut.vsh` | Finishes each corner of a kept shadow prism every frame: the game's own cut to whole numbers, then the ray from the light, near end just past the corner and far end far along it, so the prism stays in step with its wall. |
| `shoulderLamp.psh` | Paints the marine's shoulder lamp over the finished picture: a soft round spot (the only part that lights anything, and adds the walls' own colour in a dark room) and a faint cone of haze from the shoulder; every size and strength comes from the game. |
| `lightLampShine.psh` | The wet glint where the marine's shoulder lamp lands, worked from the way each pixel faces, only inside the spot. |
| `lightLampGlass.vsh` | Vertex half of the lamp on glass: the level's vertex shader made as shader model 3 so its pixel shader can join it. |
| `lightLampGlass.psh` | The marine's shoulder lamp lighting glass and other see-through polygons, which the lamp's other passes do not reach. |
| `lightOneEcho.psh` | The Alien's echo mode: a black world seen as pale-blue outlines and faint texture where a sound's wave has reached, with layers of the walls' texture throbbing off with her heartbeat. |
| `lightOneEchoWaves.psh` | The echo's first pass: adds up all the frame's sound waves once at each pixel into a picture of two numbers (strength and notes). |

### Relief

A flat polygon made to look carved.

| File | What it is for |
|---|---|
| `reliefMarch.fxh` | The walk that makes a flat polygon look carved: it finds the spot of a depth map the eye really sees, in a fixed number of steps a file cannot lengthen. |
| `reliefMain.vsh` | Vertex half of the relief-map draw: places a polygon exactly where vertex.vsh would and passes on the normal and tangent the march needs (a zero tangent where nobody wrote the polygon down). |
| `reliefMain.psh` | Pixel half of the relief-map draw: marches the eye's line down through the height picture to find the part of the texture this pixel really shows, then lights it as pixel.psh does (the level's baked light in the vertex colour). |
| `surfaceRelief.vsh` | Vertex half of surfaceRelief.psh: surface.vsh with the tangent (the way the texture runs across the polygon) passed along too. |
| `surfaceRelief.psh` | surface.psh with relief: tilts each pixel's normal by the texture's relief picture and, for the Relief map lighting, reads the texture where the line of sight really lands (the march in reliefMarch.fxh). |

### The sun, the sky and the star system

The sun's pass over the screen, its shadow picture, a black hole in its place, and the other bodies of a star system on the sky.

| File | What it is for |
|---|---|
| `sunPass.fxh` | Everything the sun's pass over the screen works out except the star itself: the sky round it, the ice rings, the cloud banks, and the sun's share on a surface. Shared by the star's shader and the black hole's. |
| `sunLook.fxh` | How the sun's shadows and the open sky are read, for every shader that lights with the sun: sixteen look-ups into the shadow picture and into the sky picture. |
| `lightSun.psh` | The sun's light on every pixel: how squarely a surface faces it, whether its ray reached it (the shadow picture), and the open sky above it; on sky pixels it draws the sun's disc and what is round it. Shares sunPass.fxh with lightHole.psh. |
| `sunDepth.vsh` | Vertex half of the sun's shadow picture: places each corner of the level's fixed walls where the sun sees it (across, up, along the rays). |
| `sunDepth.psh` | Writes the sun's shadow picture: how far along the sun's rays each wall is; a hole in a texture (alpha 0) casts no shadow, as the game draws nothing there. |
| `lightGun.vsh` | The main vertex shader again under a name the game compiles as shader model 3, so the gun can be lit by the sun (lightGunSun.psh). |
| `lightGunSun.psh` | Lights the gun and the hands with the sun: the game's own pixel sum plus the sun's light where the gun stands in the sun, from the sun's own two pictures at the eye. |
| `lightHole.psh` | The sun's light when the star is a black hole: the hole's shadow, gas and glow in the star's place, the sky bent round it, the gas covering what is behind it. |
| `lightBend.fxh` | The sky bent round a black hole: for a sky pixel, reads the frame's copy where the look has been pulled toward the hole, fading out with distance. |
| `holeLook.fxh` | The whole look of one black hole at one place: its shadow, its disc of glowing gas, the rim, the arch under, the brighter side and the soft glow; shared by the sky's hole shader and the editor's hole ball so both look alike. |
| `holeGas.fxh` | How bright the turning gas of a black hole's disc is at one pixel, read from a picture of rings made in code; each ring turns a whole number of times so the gas never jumps. |
| `skyBody.fxh` | What a star system body's two passes share: its registers, and where a pixel is on the body's disc (found the same way for the sky and the editor). |
| `skyBodyLook.fxh` | A star system body's own look at one place on its disc: a star's disc and glow, a planet's or moon's lit ball with a giant's bands, its picture, air, clouds and halo. |
| `pulsarLook.fxh` | A pulsar's own look at one place on its disc or round it: disc darker toward the edge, glow, two turning beams, and on a small ball the cells of its face; shared by the sky and the editor's ball. |
| `lightSkyBody.psh` | Draws one body of the star system (a second star, a planet or a moon) on the sky pixels that look at it: its ball, picture, air, clouds and halo, hiding what is behind it by night and by twilight; for stars it also adds their light on the lit map. Its registers are listed in its head. |
| `lightSkyEclipse.psh` | Draws an eclipse's look (corona, chromosphere, diamond ring, glare) for the body covering the sun most, and the sky seen on the face of any body that is in front of the sun's disc; added over the frame straight after that body's own pass. |
| `lightSkyHoleBody.psh` | Draws a black hole that is not the map's sun (a system can hold two) on the sky, with the look of the editor's hole ball (holeLook.fxh): its shadow hides what is behind it and its disc's light is added; it bends no sky. |
| `lightSkyPulsar.psh` | Draws a star system's pulsar on the sky (disc, glow, two turning beams, on a small ball the cells of its face) and, for a star, its light on the lit map; the pulsar has its own shader because it would not fit with the eclipse's look in one. |
| `lightLensBody.psh` | The pulsar of the black hole and pulsar pair, bent round the hole by its own lens and added to the frame: its ball read where the bend says and its beams found point by point. |
| `lightSkyAurora.psh` | Draws the aurora over a world with a magnetic field: gathers the light of curtains in a shell round the world along each sky pixel's look, added to the sky; on a world whose air is the pulsar's shield also draws thin crawling lines of light over the whole sky. |
| `lightSkyShip.vsh` | Places a ship's model on the sky: moves each corner from the model's own space to the camera's and to the screen, with the ship's own near and far depth so its parts hide each other. |
| `lightSkyShip.psh` | Draws a ship's model over the sky, lit by the system's star as the planets are (lit side, soft line, dimmer rim), hidden below the horizon, behind the level and behind the body it goes round. |
| `starGlobe.vsh` | Vertex half of the star globe: puts each corner on the screen with the game's projection and hands on its place in the eye's view, which is the way each pixel looks. |
| `starGlobe.psh` | Draws the stars and soft gas clouds round a star system on a globe seen from inside, made wholly from the way each pixel looks and the system's own number (no sky picture): same sky every frame, run and card. |

### The level editor's Sky Map

Each body of a star system drawn as a little ball, with the sky's own looks.

| File | What it is for |
|---|---|
| `editorBall.vsh` | The Sky Map balls' vertex shader: puts each corner on the screen with the game's projection and hands on its place in the camera's view. |
| `editorBall.psh` | The level editor's Sky Map: one body of the star system drawn as a little ball with the sky's own look (skyBodyLook.fxh), with the depth of its round face. |
| `editorHoleBall.psh` | The editor's Sky Map: a black hole as a little ball, with the sky's hole look (holeLook.fxh): its shadow and its disc of gas as two drawings. |
| `editorPulsarBall.psh` | The editor's Sky Map: the pulsar as a little ball with the sky's pulsar look (pulsarLook.fxh): disc with cells, glow and two beams drawn under the ball. |

### The level's own water, and the rain and the flakes

The water surfaces and waterfalls a level lays, and the rain and snow falling on the card.

| File | What it is for |
|---|---|
| `waterWaves.fxh` | The waves of the water surfaces a level lays (the original game's water): the sea's waves, the wind's, the rings, and where a corner goes, for both of that water's vertex shaders. |
| `water.vsh` | Makes AvPx's water move on the card: one 128 by 128 grid of corners placed per tile by stock's two waves, every ripple that can reach it, the surface's sharpness and edge, then stock's see-through and picture; the sums live in waterWaves.fxh, shared with lightWater.vsh. |
| `lightWater.vsh` | Vertex half of the per-pixel lit water: places the water's corners as water.vsh does and hands on where each is, which way the water faces there, the floor's baked light and whether the eye is above the water. |
| `lightWater.psh` | Lights the water per pixel: every light that reaches its tile with the same sums as on a wall, its wet glint, the floor's baked light under it, and (with the sun, via lightWaterSun.psh) the sun's light, its glint, the sky and the star's light in the water. |
| `lightWaterSun.psh` | The per-pixel lit water with the sun's lines switched in (lightWater.psh with WATER_WITH_THE_SUN); used only on a frame when the sun lights the walls. |
| `waterfall.vsh` | Lays out AvPx's waterfall sheets on the card: one 16 by 16 grid made once, placed per sheet by its own grid of squares and given the sheet's picture run down by its scroll. |
| `rain.vsh` | Makes AvPx's rain fall on the card: each drop of every raining room moves down its fixed slanted line by the time alone, thins out far away, stops at the roof map, at a shut door and at the card's water, and takes the water's sky colour. |
| `rain.psh` | Pixel half of AvPx's rain: gives the colour and see-through the drop's corners were given, reading no picture (its own shader because rain.vsh needs shader model 3 and a card will not join the two models). |
| `snow.vsh` | Makes AvPx's snow fall on the card from the rain's buffer: each flake falls, spins, tumbles or flutters by the clock alone, picks its crystal from the atlas, thins out far away and stops at the roof map, a shut door and the height fog. |
| `snow.psh` | Pixel half of AvPx's snow flakes: reads the flake's crystal from the atlas of 63 crystals (a soft white dot when there is no atlas) and gives its colour and see-through. |

### Under the water

How the screen looks when the eye is under the water.

| File | What it is for |
|---|---|
| `underwater.vsh` | Vertex half of the under-water look (shared with underwaterEase.psh): places the one picture laid over the whole screen, moved half a pixel so the frame's copy is read exactly. |
| `underwater.psh` | How the screen looks from inside AvPx's water: above the water's line the frame as it was; below it the frame read to the side (wobble), tinted and faded to the water's colour by distance (murk); on the line a thin bright edge. |
| `underwaterEase.psh` | Eases the under-water place's tone: the frame halved down to a few pixels, drawn over the last frames' by a share that follows the time, so the water's colour follows what is behind it without flicker. |
| `underwaterTone.vsh` | Vertex half of underwaterTone.psh: the same as underwater.vsh in its own file, because a model 3 pixel shader cannot join a model 2 vertex shader. |
| `underwaterTone.psh` | The under-water look with the water's colour taken from the place and the card's own water (pools) seen too: each pixel finds how far under the pool's drawn surface it is; the rest as underwater.psh. Needs shader model 3. |

### The weather's build-up on the card

Passes over pictures of the level's map, a texel a 1 m cell: the snow and the water stepped on the card and never read back (`avpx/renderer/shared/snow_card_draw.cpp` draws them).

| File | What it is for |
|---|---|
| `snowCard.fxh` | What the weather's twelve card passes share: how a cell is found in the tall picture, how a place's name and a slot of the table of neighbours are taken apart, the sum for water over a lip, and the guard on every number written. |
| `snowSound.fxh` | The pixel shaders' guard: tells a real number from one that is no number or endless by its range, and two whole numbers apart, in the only form both shader compilers keep. |
| `snowCardPairs.psh` | Before each step, what each cell knows of its four pairs (their last flow and their kind), so the step reads five cells and both ends read the same numbers. |
| `snowCardFlux.psh` | The water's one step: what each cell sends toward each side, by gravity, friction and the water it carries, never more than it has or than the other has room for. |
| `snowCardFall.psh` | One step of the card: the rain or snow that arrives, the snow's spread, and for water each cell's sum of what it sent and was sent. |
| `snowCardTaps.psh` | Water sources pour and water drains take: each cell under a source gets its water for the step, each cell under a drain loses water standing above the drain's height. Drawn only on a level that has one. |
| `snowCardDoors.psh` | Water falls through an open door's cells: the face's water goes to the cell under it, only between two cells that name each other. |
| `snowCardMovers.psh` | The movers' slice, each frame: how much of each of four lines across a place's +x or +z side the faces of track objects and moving doors close where they stand now, a batch of feet a draw, kept line by line over the batch before. |
| `snowCardCellsNow.psh` | The ground now, each frame on a level with movers: every place's ground raised to the movers' top over it (within its room and 3 m of its floor), its room less the rise; the card's cells point at it for the frame, so the step and the one surface read the raised ground. |
| `snowCardWidths.psh` | The ways' widths this frame: the table's width of each side times what the movers leave open, the -x and -z sides read from the partner that names the place back. The step's flux reads it on a frame the movers were drawn. |
| `waterMovers.fxh` | The movers' sums the two passes share (water_movers.h line for line): where a face's foot meets a side's lines, the near test that lets a place skip a foot, and how a side's share is read. |
| `snowCardLips.psh` | One step over the lips: snow past a lip's hold falls off to the cell it lands on. For water the older way, still used for drops the step does not take. |
| `snowCardShed.psh` | What each lip sheds in a step, as a flow, for the curtain to hang as thick as it. For water the older way. |
| `snowCardRead.psh` | The picture the drawing reads: snow carried two rings under a cover's edge, whether a pool may stand in a cell, and the ghosts at a way in. |
| `snowCardFlow.psh` | The water's net flow at each cell, ghosts included, for the drawing to read. |
| `snowCardWaves.psh` | The waves bodies make in the water round the player: rings and a wake that spread at shallow water's speed and die down. |
| `snowCardSeed.psh` | The card's snow started again from the time, after a lost device or at a level's start. |
| `snowCardTrail.psh` | The trails on the card round the player: the window's scroll, a foot's or an object's press, and their filling back. |
| `snowCardCheck.psh` | A developer's view in a corner of the screen: the card's snow against the processor's, red where the card has more, blue where less. |

### The weather's drawing

The snow and the water as they are drawn from the card's pictures, and the fog (`avpx/renderer/shared/flood_snow_draw.cpp` and `avpx/renderer/shared/height_fog_draw.cpp` draw them).

| File | What it is for |
|---|---|
| `snowPools.fxh` | Where thin snow or water lies (pools that grow and join), how the card's depth, flow and a pool's level are read at a place, and how high the drawn top stands, for every shader that must meet that top. |
| `snowLight.fxh` | How snow and water are lit, in one place, so every shader that draws them gives the same colour where two meet. |
| `snowStream.fxh` | What the stream's curtain reads of the card: how strong the flow over its lip is and how high the snow or water stands at its foot, so the curtain lands on what is drawn. |
| `heightFog.fxh` | How much fog lies along a line between two points, thick near the module's top and thin along the ground, worked out exactly. One sum for the fog's pass and the flakes, so the two never disagree. |
| `waterSurface.fxh` | What a corner of the one water surface reads of the card by the names of its own four places, so the water is one mesh that knows no sheet. |
| `waterFaces.fxh` | The sums for water on an upright face of the one water surface (the film by friction, the throw off a free brink), written so a vertex shader can run them. |
| `waterSurface.vsh` | The one water surface's corners: every floor's water in one mesh and one draw, lifted to the water's top by the names of its places; a face's corner stands out by its film. |
| `waterSurface.psh` | The one water surface per pixel: the water's look from the numbers its corner hands down, reading no card picture. |
| `floodSnowGround.vsh` | The snow's ground: each corner lifted by the snow lying there, by the same sums as its pixels. For water it is the older way (one mesh a sheet). |
| `floodSnowSnow.psh` | The snow's ground per pixel: its pools, its light, its footprints, and the developer's views of the weather. Its water branch is the older way, copied in the one surface's pixel shader. |
| `floodSnowWall.vsh` | The wall snow's corners: the faces drawn where they are, nothing lifted. |
| `floodSnowWall.psh` | The snow on walls and steep faces per pixel: the drift at the foot, the coat, the band under a lip, none in a doorway. |
| `floodSnowCurtain.vsh` | Where the stream's curtain hangs from a lip and where it lands on the drawn snow or water. For water it is the older way beside the one surface's falls. |
| `floodSnowCurtain.psh` | The look of the stream falling off a lip: dust grains for snow, streaks for water, soft at every edge. |
| `floodSnowColumn.vsh` | Where the column of water falling from a water source stands: thinner where the water runs faster, spread at its foot, each part carrying the moment its water left the mouth. |
| `floodSnowColumn.psh` | The look of that column: the game's own water stood up round it. What is behind it is seen bent, its dark body lies over that, and it mirrors what is around it, on a surface of ropes that stretch as they fall. |
| `floodSnowSink.vsh` | Lays a flat round piece on the water over a water drain, at the level of the water standing round it read from the card, as wide as the swirl round the drain's mouth, and hands on how far the surface falls at the mouth. The rings where a column lands are laid by it too. |
| `floodSnowSinkState.fxh` | The water at a water drain, read from the card's pictures by a vertex shader: its level round the drain and over it, how far the surface falls at the mouth, and the mouth's radius (the drain's own; smaller over a drain under deep water). Shared by the funnel and the spray round its mouth, so both agree. |
| `floodSnowRings.psh` | Rings running out over the water from where a water column lands: the surface leant by two trains of waves, shown by the water's own look. They play wherever the eye is. |
| `floodSnowSpray.vsh` | Moves every drop of the spray where a water column strikes, from the time and the water's level at the column's foot (read from the card's pictures by `floodSnowSinkState.fxh`, as the rings read it): born on the water standing there (on the floor where none stands), thrown up and outward by the speed the water strikes at, falling back; each drawn as a short streak. |
| `floodSnowSpray.psh` | A spray drop's streak: pale water in the level's light, soft at its sides and its tail, laid over what is behind by its see-through. |
| `floodSnowSprayStreak.fxh` | What the spray's vertex shaders share: a drop's life inside the pattern's repeat, its fall from where it was born, and its short streak turned to the eye. |
| `floodSnowSinkSpray.vsh` | Moves every drop of the spray round a water drain's mouth, from the time alone: born on the lip of the funnel's mouth, which it finds from the card's pictures as the funnel does, thrown up and inward, falling into the hole. |
| `floodSnowSink.psh` | The funnel over a water drain: finds where each pixel's line meets the funnel under the flat piece. The drain's radius is the funnel's mouth, where the surface has fallen the whole way; the swirl lies outside it and a dark hole inside. It gives the game's clear water there; nothing is painted on it. |
| `floodSnowBalls.vsh` | Vertex shader for the box of a stretch of the snow's balls: places the eight corners; the pixel shader marches the balls' field in it. |
| `floodSnowBalls.psh` | The snow's balls joined into one bubbling lip: sphere tracing through a box of up to 24 balls joined by ropes with a smooth union, lit as the ground snow, writing its depth. |
| `floodSnowCornice.vsh` | The snow's cornice over a roof's or a ledge's edge, grown from the snow lying there. Switched off at this head; it holds its own copy of the ground's sums. |
| `floodSnowCornice.psh` | The look of the snow's cornice over a roof's edge. Switched off at this head. |
| `floodSnow.vsh` | Vertex shader for the bridge strips of the rain and snow: places each corner and hands on its world place, depth, downhill way and distance from the eye. |
| `floodSnowStrip.psh` | A bridge strip: the water that runs over a lip and down the wall under it, as streaks running down. |
| `floodSnowWater.vsh` | The flood lying on the ground: lifts each corner of the snow's ground to the water's surface, read bilinearly from the map's picture. |
| `floodSnowFlood.psh` | The flood: see-through, darker and shiny water over the ground in puddles that grow and join as it rains, read from the map's picture and moved by two noise layers. |
| `floodSnowVolume.vsh` | Places the sky's shadow volumes (prisms pushed down from the polygons that keep the sky off the ground) with the ground's own pull toward the eye. |
| `floodSnowVolume.psh` | The sky's shadow volumes write no colour: gives nothing; only the stencil counts them. |
| `floodSnowFog.psh` | The height fog over everything drawn: turns each pixel's depth back into a world place, sums the fog along the line from the eye and lays the fog's colour over by that much. |

## Good to know

- **A file's name decides how it is compiled.** `avpx/renderer/direct3d9/shader_model.h` reads the start of the name: files starting
  `shadow`, `surface`, `light`, `relief`, `debug`, `underwaterTone`, `editor`, `starGlobe`, `snow`, `rain`, `waterSurface` or `floodSnow` are
  compiled for shader model 3 (longer programs, newer cards), all others for shader model 2. Renaming a file can change this.
- **A card will not join a model 2 shader to a model 3 one.** That is why some files are twins of another under a new name:
  `lightGun.vsh` and `lightLampGlass.vsh` are `vertex.vsh` made as model 3, `surfaceScene.psh` is `pixel.psh`, `underwaterTone.vsh` is
  `underwater.vsh`, and `rain.psh` is a pixel shader of its own beside `rain.vsh`.
- **A `.fxh` file is never compiled alone.** Two shaders are taken in by another as well: `lightGun.vsh` takes in `vertex.vsh`, and
  `lightWaterSun.psh` takes in `lightWater.psh`.
- **Numbers reach a shader by a numbered slot**, written `register(c1)` in the file. The code that sends the number uses the same slot, so
  the two are changed together.
- **A vertex shader has no instruction that picks one of two numbers**: both sides of every choice are worked out and mixed by 0 or 1. So a
  vertex shader guards a number by a real `[branch] if`, never by `snowSound.fxh`'s guard, which is for pixel shaders
  (`tests/compiled_shader_rows_test.cpp` holds every vertex shader to it).
- **Two compilers check every shader**, because they do not always agree: `tests/compile-shaders.ps1` (Microsoft's newest) and
  `tests/shader_test.cpp` (the game's own D3DX). The second holds a shader model 2 file to the slots that model allows, and prints a model 3
  file's size without failing on it: the least a model 3 card must take is 512 slots, and eleven of the water's and the weather's shaders are
  longer (the longest, `floodSnowSnow.psh`, 1,891). A card that takes fewer slots than a shader needs refuses it, and the game leaves that effect
  out with a line in its log; at its start the game writes the card's own limits there.
- **The weather's shaders have no GLSL twin**: OpenGL does not draw the weather yet. In all, 60 of these files have no file of the same name in
  `avpx/shaders/glsl/`; `avpx/shaders/README.md` says where the GLSL of each of the others is, or that it has none.
