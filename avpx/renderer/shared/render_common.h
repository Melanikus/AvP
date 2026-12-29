// What the game keeps for its renderer on every system: the shapes of the corners it sends to be drawn, and the renderer's own
// record (its buffers, shaders, matrices and view). Written 2026-12-15 for the AvP port.
//
// These lived in avpx/renderer/direct3d9/d3_func.h, which is Direct3D 9's own header and so is never built anywhere else. Nothing here needs Direct3D:
// a buffer, a shader or a declaration is the game's own class (VertexBuffer.h and the rest), a shader is a number, and the matrices
// are render_math.h's. So the drawing code (d3d_render.cpp, kshape.cpp, RenderList.cpp) can use them on any system.
//
// On Windows, d3_func.h's D3DInfo is this record with Direct3D 9's own parts added on (the device, the list of video cards), so every
// line that says d3d.mainVB or d3d.matProjection reads the same as before. On any other system the record is all there is, and the
// renderer being built fills it in.
#ifndef _included_render_common_h_
#define _included_render_common_h_

#include <stdint.h>
#include "renderer.h"      // effectID_t
#include "render_math.h"   // R_MATRIX, R_PLANE

// ---- THE CORNERS: one struct for each kind of corner the game sends to be drawn ----
// A colour is 4 bytes, 0xAARRGGBB (Direct3D's D3DCOLOR, which is 4 bytes too). Each corner's size is checked below: the size is the
// distance from one corner to the next in a buffer, and each declaration (VertexDeclaration.h) says where each part sits in it.

// A corner of the world, lit by the game: its place, its colour, its glint (the specular colour) and its place on its picture.
// (The name is Direct3D 7's lit corner, which this one copies; see https://www.mvps.org/directx/articles/definitions_for_dx7_vertex_types.htm)
struct D3DLVERTEX
{
	float x;
	float y;
	float z;

	uint32_t color;
	uint32_t specular;

	float u;
	float v;
};

// A corner of something drawn flat on the screen (the menus, the HUD, the text)
struct ORTHOVERTEX
{
	float x;
	float y;
	float z;

	uint32_t colour;

	float u;
	float v;
};

// A corner of a particle (a spark, a drop of blood, smoke)
struct PARTICLEVERTEX
{
	float x;
	float y;
	float z;

	uint32_t colour;

	float u;
	float v;
};

// A corner of a letter of the tall font: two places on two pictures
struct TALLFONT
{
	float x;
	float y;
	float z;

	uint32_t colour;

	float u1;
	float v1;

	float u2;
	float v2;
};

// A corner of a film's frame: three places, one on each of the frame's three pictures
struct FMVVERTEX
{
	float x;
	float y;
	float z;

	float u1;
	float v1;        // Texture coordinates 1

	float u2;
	float v2;        // Texture coordinates 2

	float u3;
	float v3;        // Texture coordinates 3
};

// A corner of a decal (a bullet hole, a scorch mark, blood on a wall)
struct DECAL_VERTEX
{
	float x;
	float y;
	float z;

	uint32_t colour;

	float u;
	float v;
};

// A corner already placed on the screen, in pixels (rhw is 1 over its depth)
struct RHW_VERTEX
{
	float x;
	float y;
	float z;
	float rhw;

	uint32_t color;

	float u;
	float v;
};

static_assert(sizeof(D3DLVERTEX) == 28, "a world corner is 28 bytes: place 12, colour 4, glint 4, picture place 8");
static_assert(sizeof(ORTHOVERTEX) == 24, "a screen corner is 24 bytes: place 12, colour 4, picture place 8");
static_assert(sizeof(PARTICLEVERTEX) == 24, "a particle's corner is 24 bytes: place 12, colour 4, picture place 8");
static_assert(sizeof(TALLFONT) == 32, "a tall letter's corner is 32 bytes: place 12, colour 4, two picture places 16");
static_assert(sizeof(FMVVERTEX) == 36, "a film corner is 36 bytes: place 12, three picture places 24");
static_assert(sizeof(DECAL_VERTEX) == 24, "a decal's corner is 24 bytes: place 12, colour 4, picture place 8");
static_assert(sizeof(RHW_VERTEX) == 28, "a placed corner is 28 bytes: place 16, colour 4, picture place 8");

// ---- THE RENDERER'S RECORD ----
// The buffers, declarations and shaders are made when the renderer starts (d3_func.cpp's CreateVolatileResources on Windows). A shader
// that couldn't be made is kNullEffectID (ShaderManager.h), and the code that would use it checks for that.
struct RenderCommon
{
	// vertex and index buffers
	class VertexBuffer		*mainVB;
	class VertexDeclaration	*surfaceDecl;
	effectID_t				surfaceEffect;
	effectID_t				lightOneEchoEffect;     // the echo mode's one-light shader (avpx/game/player/echo_sense.h): made only while the echo sense is on, else kNullEffectID
	effectID_t				lightOneEchoWavesEffect;   // its wave pass, adding the frame's waves up once a pixel: made with it, else kNullEffectID
	class VertexDeclaration	*surfaceReliefDecl;     // these two stay empty with relief pictures off
	effectID_t				surfaceReliefEffect;
	effectID_t				reliefMainEffect;       // the main draw for Relief map. Stays empty if it couldn't be made, and then nothing uses it
	class VertexDeclaration	*skyShipDecl;           // a ship's corners in the sky: its place, its face's outward way, its place on its picture
	class VertexDeclaration	*surfaceStaticDecl;     // the level's fixed buffer: see surface_static.cpp
	effectID_t				surfaceStaticEffect;
	effectID_t				surfaceStaticReliefEffect;
	class VertexDeclaration	*surfaceSceneDecl;      // the same buffer with its baked colours: see static_scene.cpp
	effectID_t				surfaceSceneEffect;
	class VertexDeclaration	*waterDecl;             // AvPx's water on the card: a corner's place in its tile (AvPxWater_DrawOnCard)
	class VertexDeclaration	*waterEdgeDecl;         // the same, and the water's per-corner stream as stream 1 (avpx_water_stream.h; water.vsh, lightWater.vsh)
	effectID_t				waterEffect;            // water.vsh with the main pixel.psh
	effectID_t				lightWaterEffect;       // the water LIT PER PIXEL: lightWater.vsh with lightWater.psh (added 2026-12-05 for the AvP port; AvPxWater_DrawOnCard)
	effectID_t				lightGunSunEffect;      // the gun and the hands WITH THE SUN: lightGun.vsh with lightGunSun.psh, on a frame the sun lights them (added 2026-12-06 for the AvP port; d3d_render.cpp THE SUN ON THE GUN)
	effectID_t				lightWaterSunEffect;    // the same WITH THE SUN: lightWater.vsh with lightWaterSun.psh, on a frame the sun is drawn (added 2026-12-05 for the AvP port)
	class VertexDeclaration	*rainDecl;              // AvPx's rain in the world: a drop's column and fall (AvPxRain_DrawOnCard)
	effectID_t				rainEffect;             // rain.vsh with the main pixel.psh
	class VertexDeclaration	*floodSnowDecl;         // the flood, the snow and the bridge strips in the world (AvPxFloodSnow_DrawOnCard; flood_snow_view.h's FloodSnowCorner)
	effectID_t				floodEffect;            // floodSnowWater.vsh with floodSnowFlood.psh (the flood, on the snow's ground and picture)
	effectID_t				groundSnowEffect;       // floodSnowGround.vsh with floodSnowSnow.psh (the snow lying on the floors; snowEffect below is the flakes)
	class VertexDeclaration	*waterSurfaceDecl;      // the one water surface: a FloodSnowCorner, and beside it as stream 1 what the corner reads of the field (flood_snow_view.h FloodSnowWaterCorner)
	effectID_t				waterSurfaceEffect;     // waterSurface.vsh with waterSurface.psh (every water corner of the level, in one draw; added 2026-12-24 for the AvP port)
	effectID_t				drapeEffect;            // floodSnowCornice.vsh with floodSnowCornice.psh (the snow's cornice over a roof's edge; added 2026-12-22 for the AvP port)
	effectID_t				ballsEffect;            // floodSnowBalls.vsh with floodSnowBalls.psh (the snow's balls, joined along the edges; added 2026-12-22 for the AvP port)
	effectID_t				skyVolumeEffect;        // floodSnowVolume.vsh with floodSnowVolume.psh (the sky's shadow volumes, counted in the stencil for the snow's cover; added 2026-12-22)
	effectID_t				wallSnowEffect;         // floodSnowWall.vsh with floodSnowWall.psh (the side snow on the walls and steep faces; added 2026-12-22)
	effectID_t				heightFogEffect;        // shadowBlur.vsh with floodSnowFog.psh (the height fog over the whole screen, read from the frame's depth: height_fog.h; added 2026-12-22)
	// the snow's build-up on the card (snow_card_draw.cpp; added 2026-12-22), each a pass over a picture a texel a cell with shadowBlur.vsh: it falls and
	// spreads, it falls off the lips, it is carried under the cover for the drawing to read, it starts again at a time, and the corner view that checks it
	effectID_t				snowCardFallEffect;     // snowCardFall.psh
	effectID_t				snowCardLipsEffect;     // snowCardLips.psh
	effectID_t				snowCardReadEffect;     // snowCardRead.psh
	effectID_t				snowCardSeedEffect;     // snowCardSeed.psh
	effectID_t				snowCardCheckEffect;    // snowCardCheck.psh
	effectID_t				snowCardTrailEffect;    // snowCardTrail.psh (the prints and the objects' places on the card)
	effectID_t				snowCardFluxEffect;     // snowCardFlux.psh (the water's flux: what each cell sends toward its four neighbours in a step; card_material.h)
	effectID_t				snowCardWavesEffect;    // snowCardWaves.psh (the waves bodies make in the water, one step: a fine picture round the player)
	effectID_t				snowCardShedEffect;     // snowCardShed.psh (the snow shed over each lip in a step, as a flow: the dusty stream's)
	effectID_t				snowCardDoorsEffect;    // snowCardDoors.psh (water falls through an open door's cells to the ground under them)
	effectID_t				snowCardMoverTopEffect; // snowCardMoverTop.psh (the movers' top: each place's highest mover face in its own room, the water's ground raised to it)
	effectID_t				snowCardMoversEffect;   // snowCardMovers.psh (the movers' slice: how much of each side a moving thing stands across closes, water_movers.h)
	effectID_t				snowCardCellsNowEffect;   // snowCardCellsNow.psh (the ground now: each place's ground raised to the movers' top over it)
	effectID_t				snowCardWidthsEffect;   // snowCardWidths.psh (this frame's ways' widths: the table's, each less the share the movers close)
	effectID_t				snowCardTapsEffect;     // snowCardTaps.psh (water sources pour and water drains take, a step: water_taps.h)
	effectID_t				snowCardPairsEffect;    // snowCardPairs.psh (what each cell knows of its four pairs, for the water's step: snowCardFlux.psh)
	effectID_t				snowCardFlowEffect;     // snowCardFlow.psh (the flow the drawing reads: each cell's net outflow, a ghost's from the first sheet)
	class VertexDeclaration	*snowCurtainDecl;       // the dusty stream's curtains (flood_snow_draw.cpp CurtainCorner): six float4s a corner
	effectID_t				snowCurtainEffect;      // floodSnowCurtain.vsh with floodSnowCurtain.psh (the dusty stream over the lips; added 2026-12-22)
	effectID_t				waterColumnEffect;      // floodSnowColumn.vsh with floodSnowColumn.psh (the water falling from a source to its floor: water_column.h; added 2026-12-27)
	effectID_t				waterSinkEffect;        // floodSnowSink.vsh with floodSnowSink.psh (the funnel in the water over a water drain: water_column.h; added 2026-12-27)
	effectID_t				waterRingsEffect;       // floodSnowSink.vsh with floodSnowRings.psh (the rings on the water where a water column lands: water_column.h; added 2026-12-27)
	effectID_t				waterSprayEffect;       // floodSnowSpray.vsh with floodSnowSpray.psh (the spray drops where a water column strikes, moved on the card; added 2026-12-27)
	effectID_t				waterSinkSprayEffect;   // floodSnowSinkSpray.vsh with floodSnowSpray.psh (the spray drops round a water drain's mouth, moved on the card; added 2026-12-27)
	effectID_t				stripEffect;            // floodSnow.vsh with floodSnowStrip.psh
	effectID_t				snowEffect;             // snow.vsh with snow.psh: the same buffer as the rain, a flake where it has a drop (the rain and snow proof of concept)
	effectID_t				fallEffect;             // AvPx's waterfall sheets on the card: waterfall.vsh with the main pixel.psh, on waterDecl (AvPxFall_DrawOnCard)
	effectID_t				surfaceSceneCompareEffect;
	effectID_t				surfaceSceneReplayEffect;
	class VertexDeclaration	*volumeDecl;      // shadow prisms kept between frames: see shadow_volumes.cpp
	effectID_t				volumeEffect;
	class VertexDeclaration	*volumeCutDecl;   // the same, finished each frame from the same cut corners as the walls
	effectID_t				volumeCutEffect;
	effectID_t				lightTotalEffect;
	effectID_t				lightShareEffect;
	effectID_t				lightOneEffect;
	effectID_t				lightLampShineEffect;
	effectID_t				lightLampGlassEffect;   // the shoulder lamp's light on the glass itself: lightLampGlass.psh (d3d_render.cpp DrawTheLampOnTheGlass; added 2026-12-21 for the AvP port)
	effectID_t				lightSunEffect;      // the sun's light on the screen (avpx/game/weather-water/sun_light.h; added 2026-12-05 for the AvP port)
	effectID_t				lightHoleEffect;     // the same when the star is a black hole: lightHole.psh (avpx/game/weather-water/sun_light.h; added 2026-12-06 for the AvP port)
	effectID_t				skyBodyEffect;       // a star system's other bodies on the sky, a proof: lightSkyBody.psh (avpx/game/weather-water/star_system.h; added 2026-12-08 for the AvP port)
	effectID_t				lensBodyEffect;      // THE PULSAR'S OWN LENS: the pulsar's own picture bent round the hole, lightLensBody.psh (avpx/game/weather-water/sun_light.cpp)
	effectID_t				skyPulsarEffect;     // a star system's pulsar on the sky, in every drawing of it: lightSkyPulsar.psh (avpx/game/weather-water/sun_light.cpp)
	effectID_t				skyHoleBodyEffect;   // a black hole that is not the map's sun, on the sky: lightSkyHoleBody.psh (avpx/renderer/direct3d9/pixel_lights.cpp)
	effectID_t				skyAuroraEffect;     // THE AURORA over a world with a magnetic field, drawn after the star system's bodies: lightSkyAurora.psh (avpx/game/weather-water/sun_light.cpp)
	effectID_t				skyEclipseEffect;    // THE ECLIPSE'S LOOK, drawn after the body covering the sun most and any other on its disc: lightSkyEclipse.psh (avpx/renderer/direct3d9/pixel_lights.cpp)
	effectID_t				skyShipEffect;       // A LEVEL'S SHIPS IN THE SKY, each a model drawn on the sky: lightSkyShip.vsh and .psh (avpx/game/weather-water/sun_light.cpp DrawTheShips)
	effectID_t				sunDepthEffect;      // the sun's shadow picture, drawn from the level's fixed buffer
	class IndexBuffer		*mainIB;

	class VertexBuffer		*orthoVB;
	class IndexBuffer		*orthoIB;

	class VertexBuffer		*particleVB;
	class IndexBuffer		*particleIB;

	class VertexBuffer		*decalVB;
	class IndexBuffer		*decalIB;

	// effect manager to handle shaders
	class EffectManager		*effectSystem;

	// shader IDs
	effectID_t				mainEffect;
	effectID_t				tintEffect;   // the level editor's tint pass on OpenGL (tint.psh); kNullEffectID where there is none (Direct3D 9 draws the pass with the fixed pipeline)
	effectID_t				debugNormalsEffect;   // the normals view (avpx/renderer/shared/debug_view.h), kNullEffectID when its shaders aren't there
	effectID_t				shadowBlurEffect;
	effectID_t				decalEffect;
	effectID_t				orthoEffect;
	effectID_t				shoulderLampEffect;
	effectID_t				tallTextEffect;
	effectID_t				fmvEffect;
	effectID_t				particleEffect;
	effectID_t				rhwEffect;

	// vertex declarations
	class VertexDeclaration		*mainDecl;
	class VertexDeclaration		*orthoDecl;
	class VertexDeclaration		*decalDecl;
	class VertexDeclaration		*fmvDecl;
	class VertexDeclaration		*tallTextDecl;
	class VertexDeclaration		*particleDecl;
	class VertexDeclaration		*rhwDecl;

	// matrices
	R_MATRIX matOrtho;
	R_MATRIX matProjection;
	R_MATRIX matAlienWeaponProjection;
	R_MATRIX matView;
	R_MATRIX matIdentity;
	R_MATRIX matViewPort;

	R_PLANE  frustumPlanes[6];

	bool					supportsShaders;
	bool					supportsDynamicTextures;

	uint32_t				fieldOfView;
	float					aspectRatio;
};

// On Windows, d3_func.h names d3d as its D3DInfo, which holds all of the above. Without Direct3D 9 the record above is all there is, and
// d3d_render.cpp, which draws with it, holds it.
#ifndef USE_D3D9
// The one record the drawing code uses
extern RenderCommon d3d;
#endif

#endif /* ! _included_render_common_h_ */
