// render_start.cpp: what every renderer makes once at the game's start, after the card is ready: the matrices (SetTransforms), the corner layouts (the
// vertex declarations), every effect by name (a vertex and a pixel shader paired: ShaderManager.cpp) and the shared buffers. A start without one of its six
// needed effects (main, ortho, decal, particle, the films', the tall text's) stops; any other effect a folder or a card lacks is left out, and what it draws
// is drawn without it or not at all, each saying so in the log. READ FIRST: RenderStart_Make, at the end. See render_start.h. The blocks below were avpx/renderer/direct3d9/d3_func.cpp's InitialiseDirect3D and CreateVolatileResources, moved here (2026-12-15, for the
// AvP port) with nothing changed in them but the names of what they ask for: whether the shaders must load is a word given, no longer the run's own Headless, and the
// size of a corner in each list is sizeof the corner's struct (render_common.h).

#include "3dc.h"
#include "render_start.h"

#include "render_common.h"   // d3d on every system, and the corners of each list (a corner's size is sizeof its struct, checked there)
#ifdef USE_D3D9
#include "d3_func.h"   // on Windows, d3d is d3_func.h's D3DINFO: this record with the card's parts added on
#endif
#include "VertexBuffer.h"
#include "IndexBuffer.h"
#include "VertexDeclaration.h"
#include "ShaderManager.h"
#include "shader_refuse.h"   // -dev -rendershaderrefuse=: a listed name no shader was asked for under is said once the effects are made (added 2026-12-24 for the AvP port)
#include "logstring.h"
#include "texture_relief.h"
#include "echo_sense.h"
#include "underwater_view.h"
#include "render_math.h"
#include "vdb.h"   // ScreenDescriptorBlock

// RenderListInit: makes the render lists (avpx/renderer/shared/d3d_render.cpp).
extern void RenderListInit();

// The matrices every renderer draws with, worked out from the screen's size and the field of view: the identity, the screen's orthographic one, the game's projection,
// the weapon's own, and the one that carries a point to the screen (moved here from avpx/renderer/direct3d9/d3_func.cpp, where it was made at the start and again whenever the view changed; the
// maths is render_math.h's, which is D3DX's own on Windows)
void SetTransforms()
{
	// create an identity matrix
	R_MatrixIdentity(&d3d.matIdentity);

	R_MatrixIdentity(&d3d.matView);

	// set up orthographic projection matrix
	R_MatrixOrthoLH(&d3d.matOrtho, 2.0f, -2.0f, 1.0f, 10.0f);

	// set up projection matrix
	R_MatrixPerspectiveFovLH(&d3d.matProjection, R_ToRadian((float)d3d.fieldOfView), (float)ScreenDescriptorBlock.SDB_Width / (float)ScreenDescriptorBlock.SDB_Height, 64.0f, 8000000.0f);   // zFar in d3d_render.cpp: 8 km

	// bjd - 15/01/2013 - AvP would adjust the projection to a 'wide' projection before rendering the Aliens
	// claws and tail. This is a hacky way to do that with the new rendering system. The below is a rough estimation of what their code was doing. May not look 100% accurate..
	// TODO - FIXME - What if the user wants to specify their own FOV? how to handle this? Again this shouldn't be using a magic number..
	// Its nearest and farthest are the camera's (8 km since 2026-12-21). The claws are drawn after the depth is cleared (d3d_render.cpp), so they never
	// meet the scene's depth; the numbers are kept the same so the two can't drift apart (tests/draw_order_test.cpp)
	R_MatrixPerspectiveFovLH(&d3d.matAlienWeaponProjection, R_ToRadian(75.0f), (float)ScreenDescriptorBlock.SDB_Width / (float)ScreenDescriptorBlock.SDB_Height, 64.0f, 8000000.0f);
	
	// set up a viewport transform matrix
	d3d.matViewPort = d3d.matIdentity;

	d3d.matViewPort._11 = (float)(ScreenDescriptorBlock.SDB_Width / 2);
	d3d.matViewPort._22 = (float)((-ScreenDescriptorBlock.SDB_Height) / 2);
	d3d.matViewPort._33 = (1.0f - 0.0f);
	d3d.matViewPort._41 = (0.0f + d3d.matViewPort._11); // dwX + dwWidth / 2
	d3d.matViewPort._42 = (float)(ScreenDescriptorBlock.SDB_Height / 2) + 0;
	d3d.matViewPort._43 = 0.0f; // minZ
	d3d.matViewPort._44 = 1.0f;
}


// RenderStart_MakeDeclarationsAndEffects: see render_start.h.
bool RenderStart_MakeDeclarationsAndEffects(void (*makeThePictures)(void), bool shadersMustLoad)
{
	// the matrices first, from the size and the field of view the start has put in d3d
	SetTransforms();

	// create vertex declarations
	d3d.mainDecl = new VertexDeclaration;
	d3d.mainDecl->Add(0, VDTYPE_FLOAT3, VDMETHOD_DEFAULT, VDUSAGE_POSITION, 0);
	d3d.mainDecl->Add(0, VDTYPE_COLOR,  VDMETHOD_DEFAULT, VDUSAGE_COLOR,    0);
	d3d.mainDecl->Add(0, VDTYPE_COLOR,  VDMETHOD_DEFAULT, VDUSAGE_COLOR,    1);
	d3d.mainDecl->Add(0, VDTYPE_FLOAT2, VDMETHOD_DEFAULT, VDUSAGE_TEXCOORD, 0);
	d3d.mainDecl->Create();

	// the game's vertices, plus the normal that goes with each, from a second list. Only the surface pass uses this.
	d3d.surfaceDecl = new VertexDeclaration;
	d3d.surfaceDecl->Add(0, VDTYPE_FLOAT3, VDMETHOD_DEFAULT, VDUSAGE_POSITION, 0);
	d3d.surfaceDecl->Add(0, VDTYPE_COLOR,  VDMETHOD_DEFAULT, VDUSAGE_COLOR,    0);
	d3d.surfaceDecl->Add(0, VDTYPE_COLOR,  VDMETHOD_DEFAULT, VDUSAGE_COLOR,    1);
	d3d.surfaceDecl->Add(0, VDTYPE_FLOAT2, VDMETHOD_DEFAULT, VDUSAGE_TEXCOORD, 0);
	d3d.surfaceDecl->Add(1, VDTYPE_FLOAT4, VDMETHOD_DEFAULT, VDUSAGE_NORMAL,   0);
	d3d.surfaceDecl->Create();

	// A LEVEL'S SHIPS IN THE SKY (avpx/game/weather-water/sun_light.cpp DrawTheShips): a ship's corners, each with its face's outward way (added 2026-12-14 for the AvP port)
	d3d.skyShipDecl = new VertexDeclaration;
	d3d.skyShipDecl->Add(0, VDTYPE_FLOAT3, VDMETHOD_DEFAULT, VDUSAGE_POSITION, 0);
	d3d.skyShipDecl->Add(0, VDTYPE_FLOAT3, VDMETHOD_DEFAULT, VDUSAGE_NORMAL,   0);
	d3d.skyShipDecl->Add(0, VDTYPE_FLOAT2, VDMETHOD_DEFAULT, VDUSAGE_TEXCOORD, 0);
	d3d.skyShipDecl->Create();

	d3d.surfaceStaticDecl = new VertexDeclaration;
	d3d.surfaceStaticDecl->Add(0, VDTYPE_FLOAT3, VDMETHOD_DEFAULT, VDUSAGE_POSITION, 0);
	d3d.surfaceStaticDecl->Add(0, VDTYPE_FLOAT2, VDMETHOD_DEFAULT, VDUSAGE_TEXCOORD, 0);
	d3d.surfaceStaticDecl->Add(0, VDTYPE_FLOAT3, VDMETHOD_DEFAULT, VDUSAGE_NORMAL,   0);
	d3d.surfaceStaticDecl->Add(0, VDTYPE_FLOAT4, VDMETHOD_DEFAULT, VDUSAGE_TANGENT,  0);
	d3d.surfaceStaticDecl->Create();

	d3d.surfaceSceneDecl = new VertexDeclaration;
	d3d.surfaceSceneDecl->Add(0, VDTYPE_FLOAT3, VDMETHOD_DEFAULT, VDUSAGE_POSITION, 0);
	d3d.surfaceSceneDecl->Add(0, VDTYPE_FLOAT2, VDMETHOD_DEFAULT, VDUSAGE_TEXCOORD, 0);
	d3d.surfaceSceneDecl->Add(0, VDTYPE_FLOAT3, VDMETHOD_DEFAULT, VDUSAGE_NORMAL,   0);
	d3d.surfaceSceneDecl->Add(0, VDTYPE_FLOAT4, VDMETHOD_DEFAULT, VDUSAGE_TANGENT,  0);
	d3d.surfaceSceneDecl->Add(1, VDTYPE_COLOR,  VDMETHOD_DEFAULT, VDUSAGE_COLOR,    0);
	d3d.surfaceSceneDecl->Create();

	// AvPx's water on the card (2026-11-29, a proof): one stream, a corner's place in its tile; water.vsh does the rest
	d3d.waterDecl = new VertexDeclaration;
	d3d.waterDecl->Add(0, VDTYPE_FLOAT2, VDMETHOD_DEFAULT, VDUSAGE_POSITION, 0);
	d3d.waterDecl->Create();

	// AvPx's water with its per-corner stream (added 2026-12-05 for the AvP port; avpx_water_stream.h): a corner's place in its tile (stream 0, as in
	// waterDecl), and its four numbers (stream 1, TEXCOORD1: its distance to the nearest wall, that wall's run per rise, its room and its calm, whole
	// numbers of 16 bits). The water and the water lit per pixel are drawn with it; the waterfalls keep waterDecl
	d3d.waterEdgeDecl = new VertexDeclaration;
	d3d.waterEdgeDecl->Add(0, VDTYPE_FLOAT2, VDMETHOD_DEFAULT, VDUSAGE_POSITION, 0);
	d3d.waterEdgeDecl->Add(1, VDTYPE_SHORT4, VDMETHOD_DEFAULT, VDUSAGE_TEXCOORD, 1);
	d3d.waterEdgeDecl->Create();

	// AvPx's rain in the world on the card (2026-11-30, a proof): one stream, a drop's column (x, z, its top, its stop) and its fall (speed,
	// phase, rank and corner, slant); rain.vsh does the rest
	d3d.rainDecl = new VertexDeclaration;
	d3d.rainDecl->Add(0, VDTYPE_FLOAT4, VDMETHOD_DEFAULT, VDUSAGE_POSITION, 0);
	d3d.rainDecl->Add(0, VDTYPE_FLOAT4, VDMETHOD_DEFAULT, VDUSAGE_TEXCOORD, 0);
	d3d.rainDecl->Add(0, VDTYPE_FLOAT3, VDMETHOD_DEFAULT, VDUSAGE_TEXCOORD, 1);   // the shut door a drop passes (its stop on it, its slot), its drift in z
	d3d.rainDecl->Create();

	// the flood, the snow and the bridge strips (the rain and snow proof of concept, 2026-12-22): a corner's place, then u, v, the depth and the layer's number, then which way is downhill
	d3d.floodSnowDecl = new VertexDeclaration;
	d3d.floodSnowDecl->Add(0, VDTYPE_FLOAT3, VDMETHOD_DEFAULT, VDUSAGE_POSITION, 0);
	d3d.floodSnowDecl->Add(0, VDTYPE_FLOAT4, VDMETHOD_DEFAULT, VDUSAGE_TEXCOORD, 0);
	d3d.floodSnowDecl->Add(0, VDTYPE_FLOAT2, VDMETHOD_DEFAULT, VDUSAGE_TEXCOORD, 1);
	d3d.floodSnowDecl->Create();

	// the one water surface (2026-12-24): the same corner as stream 0, and beside it as stream 1 what the corner reads of the water's field (flood_snow_view.h
	// FloodSnowWaterCorner: four names, two shares and the way out of a face, and the corner's kind; waterSurface.vsh's TEXCOORD2, 3 and 4)
	d3d.waterSurfaceDecl = new VertexDeclaration;
	d3d.waterSurfaceDecl->Add(0, VDTYPE_FLOAT3, VDMETHOD_DEFAULT, VDUSAGE_POSITION, 0);
	d3d.waterSurfaceDecl->Add(0, VDTYPE_FLOAT4, VDMETHOD_DEFAULT, VDUSAGE_TEXCOORD, 0);
	d3d.waterSurfaceDecl->Add(0, VDTYPE_FLOAT2, VDMETHOD_DEFAULT, VDUSAGE_TEXCOORD, 1);
	d3d.waterSurfaceDecl->Add(1, VDTYPE_FLOAT4, VDMETHOD_DEFAULT, VDUSAGE_TEXCOORD, 2);
	d3d.waterSurfaceDecl->Add(1, VDTYPE_FLOAT4, VDMETHOD_DEFAULT, VDUSAGE_TEXCOORD, 3);
	d3d.waterSurfaceDecl->Add(1, VDTYPE_FLOAT1, VDMETHOD_DEFAULT, VDUSAGE_TEXCOORD, 4);
	d3d.waterSurfaceDecl->Create();

	// the dusty stream's curtains (2026-12-23): six float4s a corner (flood_snow_draw.cpp CurtainCorner says what each holds)
	d3d.snowCurtainDecl = new VertexDeclaration;
	d3d.snowCurtainDecl->Add(0, VDTYPE_FLOAT4, VDMETHOD_DEFAULT, VDUSAGE_POSITION, 0);
	d3d.snowCurtainDecl->Add(0, VDTYPE_FLOAT4, VDMETHOD_DEFAULT, VDUSAGE_TEXCOORD, 0);
	d3d.snowCurtainDecl->Add(0, VDTYPE_FLOAT4, VDMETHOD_DEFAULT, VDUSAGE_TEXCOORD, 1);
	d3d.snowCurtainDecl->Add(0, VDTYPE_FLOAT4, VDMETHOD_DEFAULT, VDUSAGE_TEXCOORD, 2);
	d3d.snowCurtainDecl->Add(0, VDTYPE_FLOAT4, VDMETHOD_DEFAULT, VDUSAGE_TEXCOORD, 3);
	d3d.snowCurtainDecl->Add(0, VDTYPE_FLOAT4, VDMETHOD_DEFAULT, VDUSAGE_TEXCOORD, 4);
	d3d.snowCurtainDecl->Create();

	d3d.surfaceReliefDecl = 0;

	if (textureRelief.IsOn())
	{
		d3d.surfaceReliefDecl = new VertexDeclaration;
		d3d.surfaceReliefDecl->Add(0, VDTYPE_FLOAT3, VDMETHOD_DEFAULT, VDUSAGE_POSITION, 0);
		d3d.surfaceReliefDecl->Add(0, VDTYPE_COLOR,  VDMETHOD_DEFAULT, VDUSAGE_COLOR,    0);
		d3d.surfaceReliefDecl->Add(0, VDTYPE_COLOR,  VDMETHOD_DEFAULT, VDUSAGE_COLOR,    1);
		d3d.surfaceReliefDecl->Add(0, VDTYPE_FLOAT2, VDMETHOD_DEFAULT, VDUSAGE_TEXCOORD, 0);
		d3d.surfaceReliefDecl->Add(1, VDTYPE_FLOAT4, VDMETHOD_DEFAULT, VDUSAGE_NORMAL,   0);
		d3d.surfaceReliefDecl->Add(2, VDTYPE_FLOAT4, VDMETHOD_DEFAULT, VDUSAGE_TANGENT,  0);
		d3d.surfaceReliefDecl->Create();
	}

	d3d.volumeDecl = new VertexDeclaration;
	d3d.volumeDecl->Add(0, VDTYPE_FLOAT3, VDMETHOD_DEFAULT, VDUSAGE_POSITION, 0);
	d3d.volumeDecl->Create();

	d3d.volumeCutDecl = new VertexDeclaration;
	d3d.volumeCutDecl->Add(0, VDTYPE_FLOAT4, VDMETHOD_DEFAULT, VDUSAGE_POSITION, 0);
	d3d.volumeCutDecl->Create();

	d3d.orthoDecl = new VertexDeclaration;
	d3d.orthoDecl->Add(0, VDTYPE_FLOAT3, VDMETHOD_DEFAULT, VDUSAGE_POSITION, 0);
	d3d.orthoDecl->Add(0, VDTYPE_COLOR,  VDMETHOD_DEFAULT, VDUSAGE_COLOR,    0);
	d3d.orthoDecl->Add(0, VDTYPE_FLOAT2, VDMETHOD_DEFAULT, VDUSAGE_TEXCOORD, 0);
	d3d.orthoDecl->Create();

	d3d.decalDecl = new VertexDeclaration;
	d3d.decalDecl->Add(0, VDTYPE_FLOAT3, VDMETHOD_DEFAULT, VDUSAGE_POSITION, 0);
	d3d.decalDecl->Add(0, VDTYPE_COLOR,  VDMETHOD_DEFAULT, VDUSAGE_COLOR,    0);
	d3d.decalDecl->Add(0, VDTYPE_FLOAT2, VDMETHOD_DEFAULT, VDUSAGE_TEXCOORD, 0);
	d3d.decalDecl->Create();

	d3d.fmvDecl = new VertexDeclaration;
	d3d.fmvDecl->Add(0, VDTYPE_FLOAT3, VDMETHOD_DEFAULT, VDUSAGE_POSITION, 0);
	d3d.fmvDecl->Add(0, VDTYPE_FLOAT2, VDMETHOD_DEFAULT, VDUSAGE_TEXCOORD, 0);
	d3d.fmvDecl->Add(0, VDTYPE_FLOAT2, VDMETHOD_DEFAULT, VDUSAGE_TEXCOORD, 1);
	d3d.fmvDecl->Add(0, VDTYPE_FLOAT2, VDMETHOD_DEFAULT, VDUSAGE_TEXCOORD, 2);
	d3d.fmvDecl->Create();

	d3d.tallTextDecl = new VertexDeclaration;
	d3d.tallTextDecl->Add(0, VDTYPE_FLOAT3, VDMETHOD_DEFAULT, VDUSAGE_POSITION, 0);
	d3d.tallTextDecl->Add(0, VDTYPE_COLOR,  VDMETHOD_DEFAULT, VDUSAGE_COLOR,    0);
	d3d.tallTextDecl->Add(0, VDTYPE_FLOAT2, VDMETHOD_DEFAULT, VDUSAGE_TEXCOORD, 0);
	d3d.tallTextDecl->Add(0, VDTYPE_FLOAT2, VDMETHOD_DEFAULT, VDUSAGE_TEXCOORD, 1);
	d3d.tallTextDecl->Create();

	d3d.particleDecl = new VertexDeclaration;
	d3d.particleDecl->Add(0, VDTYPE_FLOAT3, VDMETHOD_DEFAULT, VDUSAGE_POSITION, 0);
	d3d.particleDecl->Add(0, VDTYPE_COLOR,  VDMETHOD_DEFAULT, VDUSAGE_COLOR,    0);
	d3d.particleDecl->Add(0, VDTYPE_FLOAT2, VDMETHOD_DEFAULT, VDUSAGE_TEXCOORD, 0);
	d3d.particleDecl->Create();

	// rhw pretransformed
	d3d.rhwDecl = new VertexDeclaration;
	d3d.rhwDecl->Add(0, VDTYPE_FLOAT4, VDMETHOD_DEFAULT, VDUSAGE_POSITION, 0);
	d3d.rhwDecl->Add(0, VDTYPE_COLOR,  VDMETHOD_DEFAULT, VDUSAGE_COLOR,     0);
	d3d.rhwDecl->Add(0, VDTYPE_FLOAT2, VDMETHOD_DEFAULT, VDUSAGE_TEXCOORD,  0);
	d3d.rhwDecl->Create();

	if (makeThePictures)
	{
		makeThePictures();
	}

	d3d.effectSystem = new EffectManager;

	d3d.mainEffect  = d3d.effectSystem->Add("main", "vertex.vsh", "pixel.psh", d3d.mainDecl);
#ifdef USE_D3D9
	d3d.tintEffect = kNullEffectID;   // Direct3D 9 draws the editor's tint pass with the fixed pipeline (d3d_render.cpp)
#else
	d3d.tintEffect = d3d.effectSystem->Add("tint", "vertex.vsh", "tint.psh", d3d.mainDecl);   // the level editor's tint pass: the main vertex shader, and a pixel shader that writes the tint; a folder without it draws no tint, and the log says so
#endif
	// the normals view's pair (avpx/renderer/shared/debug_view.h, 2026-11-20): the main list's declaration; a folder without them only goes without the view
	d3d.debugNormalsEffect = d3d.effectSystem->Add("debugNormals", "debugNormals.vsh", "debugNormals.psh", d3d.mainDecl);
	d3d.orthoEffect = d3d.effectSystem->Add("ortho", "orthoVertex.vsh", "orthoPixel.psh", d3d.orthoDecl);
	d3d.shoulderLampEffect = d3d.effectSystem->Add("shoulderLamp", "orthoVertex.vsh", "shoulderLamp.psh", d3d.orthoDecl);
	d3d.decalEffect = d3d.effectSystem->Add("decal", "decal.vsh", "decal.psh", d3d.decalDecl);
	d3d.fmvEffect   = d3d.effectSystem->Add("fmv", "fmvVertex.vsh", "fmvPixel.psh", d3d.fmvDecl);
	d3d.rhwEffect   = d3d.effectSystem->Add("rhw", "rhw.vsh", "rhw.psh", d3d.rhwDecl);
	d3d.tallTextEffect = d3d.effectSystem->Add("tallText", "tallText.vsh", "tallText.psh", d3d.tallTextDecl);
	d3d.particleEffect = d3d.effectSystem->Add("particle", "particle.vsh", "particle.psh", d3d.particleDecl);

	d3d.surfaceEffect = d3d.effectSystem->Add("surface", "surface.vsh", "surface.psh", d3d.surfaceDecl);
	d3d.surfaceReliefEffect = kNullEffectID;
	d3d.reliefMainEffect = kNullEffectID;
	d3d.surfaceStaticEffect = d3d.effectSystem->Add("surfaceStatic", "surfaceStatic.vsh", "surface.psh", d3d.surfaceStaticDecl);
	d3d.surfaceSceneEffect = d3d.effectSystem->Add("surfaceScene", "surfaceScene.vsh", "surfaceScene.psh", d3d.surfaceSceneDecl);
	d3d.surfaceSceneCompareEffect = d3d.effectSystem->Add("surfaceSceneCompare", "surfaceScene.vsh", "surfaceSceneCompare.psh", d3d.surfaceSceneDecl);
	d3d.waterEffect = d3d.effectSystem->Add("water", "water.vsh", "pixel.psh", d3d.waterEdgeDecl);   // a folder without it: AvPx's water isn't drawn, and the log says so
	// the water lit per pixel (added 2026-12-05 for the AvP port): shader model 3, as the light passes are; a folder or a card without it: the water is drawn as it always was
	d3d.lightWaterEffect = d3d.effectSystem->Add("lightWater", "lightWater.vsh", "lightWater.psh", d3d.waterEdgeDecl);
	// and the same with the sun on it (added 2026-12-05 for the AvP port): a folder or a card without it: the lit water takes no sun, as before
	d3d.lightWaterSunEffect = d3d.effectSystem->Add("lightWaterSun", "lightWater.vsh", "lightWaterSun.psh", d3d.waterEdgeDecl);
	// the gun and the hands with the sun on them (added 2026-12-06 for the AvP port; a first look): the main layout, the gun's own; a folder or a card
	// without them: the gun takes no sun, as before
	d3d.lightGunSunEffect = d3d.effectSystem->Add("lightGunSun", "lightGun.vsh", "lightGunSun.psh", d3d.mainDecl);
	// the look under AvPx's water (added 2026-12-05 for the AvP port): underwater.vsh with underwater.psh; a folder without them goes without it, and the log says so
	Underwater_LoadEffect();
	d3d.floodEffect = d3d.effectSystem->Add("flood", "floodSnowWater.vsh", "floodSnowFlood.psh", d3d.floodSnowDecl);   // a folder without them: the layer isn't drawn, and the log says so
	d3d.groundSnowEffect = d3d.effectSystem->Add("groundsnow", "floodSnowGround.vsh", "floodSnowSnow.psh", d3d.floodSnowDecl);
	d3d.waterSurfaceEffect = d3d.effectSystem->Add("watersurface", "waterSurface.vsh", "waterSurface.psh", d3d.waterSurfaceDecl);   // the one water surface (a folder without them: the grounds a sheet are drawn, as before)
	d3d.drapeEffect = d3d.effectSystem->Add("drape", "floodSnowCornice.vsh", "floodSnowCornice.psh", d3d.floodSnowDecl);   // the snow's cornice over a roof's edge
	d3d.ballsEffect = d3d.effectSystem->Add("snowballs", "floodSnowBalls.vsh", "floodSnowBalls.psh", d3d.floodSnowDecl);   // the snow's balls along the edges (avpx_snow_balls.h)
	d3d.skyVolumeEffect = d3d.effectSystem->Add("skyvolume", "floodSnowVolume.vsh", "floodSnowVolume.psh", d3d.floodSnowDecl);   // the sky's shadow volumes, for the snow's cover by the stencil (snow_cover.h)
	d3d.wallSnowEffect = d3d.effectSystem->Add("wallsnow", "floodSnowWall.vsh", "floodSnowWall.psh", d3d.floodSnowDecl);   // the side snow on the walls (flood_snow_walls.h)
#ifdef USE_D3D9
	d3d.heightFogEffect = d3d.effectSystem->Add("heightfog", "shadowBlur.vsh", "floodSnowFog.psh", d3d.mainDecl);   // the height fog (height_fog.h): one rectangle over the screen, as the light passes draw
#else
	d3d.heightFogEffect = kNullEffectID;   // Direct3D 9 draws the fog alone, for now (it reads the frame's depth as a picture, INTZ)
#endif
	// the snow's build-up on the card (snow_card_draw.cpp): passes over pictures a texel a cell, drawn as one rectangle as the light passes are; a folder or a
	// card without them: the build-up stays on the processor, and the log says so
	d3d.snowCardFallEffect = d3d.effectSystem->Add("snowCardFall", "shadowBlur.vsh", "snowCardFall.psh", d3d.mainDecl);
	d3d.snowCardLipsEffect = d3d.effectSystem->Add("snowCardLips", "shadowBlur.vsh", "snowCardLips.psh", d3d.mainDecl);
	d3d.snowCardReadEffect = d3d.effectSystem->Add("snowCardRead", "shadowBlur.vsh", "snowCardRead.psh", d3d.mainDecl);
	d3d.snowCardSeedEffect = d3d.effectSystem->Add("snowCardSeed", "shadowBlur.vsh", "snowCardSeed.psh", d3d.mainDecl);
	d3d.snowCardCheckEffect = d3d.effectSystem->Add("snowCardCheck", "shadowBlur.vsh", "snowCardCheck.psh", d3d.mainDecl);
	d3d.snowCardTrailEffect = d3d.effectSystem->Add("snowCardTrail", "shadowBlur.vsh", "snowCardTrail.psh", d3d.mainDecl);
	// (the snow shed over each lip in a step, for the dusty stream; a folder or card without it: no stream, the build-up the same)
	d3d.snowCardFluxEffect = d3d.effectSystem->Add("snowCardFlux", "shadowBlur.vsh", "snowCardFlux.psh", d3d.mainDecl);
	d3d.snowCardWavesEffect = d3d.effectSystem->Add("snowCardWaves", "shadowBlur.vsh", "snowCardWaves.psh", d3d.mainDecl);
	d3d.snowCardShedEffect = d3d.effectSystem->Add("snowCardShed", "shadowBlur.vsh", "snowCardShed.psh", d3d.mainDecl);
	d3d.snowCardDoorsEffect = d3d.effectSystem->Add("snowCardDoors", "shadowBlur.vsh", "snowCardDoors.psh", d3d.mainDecl);   // a folder without it: an open door's water stays on its faces
	d3d.snowCardMoverTopEffect = d3d.effectSystem->Add("snowCardMoverTop", "shadowBlur.vsh", "snowCardMoverTop.psh", d3d.mainDecl);   // a folder without it: no mover raises the water's ground
	d3d.snowCardMoversEffect = d3d.effectSystem->Add("snowCardMovers", "shadowBlur.vsh", "snowCardMovers.psh", d3d.mainDecl);   // a folder without it or the next: a moving thing holds no water
	d3d.snowCardWidthsEffect = d3d.effectSystem->Add("snowCardWidths", "shadowBlur.vsh", "snowCardWidths.psh", d3d.mainDecl);   // (and the ways keep the table's widths, said once)
	d3d.snowCardCellsNowEffect = d3d.effectSystem->Add("snowCardCellsNow", "shadowBlur.vsh", "snowCardCellsNow.psh", d3d.mainDecl);   // (and the movers' tops raise no ground, said once)
	d3d.snowCardTapsEffect = d3d.effectSystem->Add("snowCardTaps", "shadowBlur.vsh", "snowCardTaps.psh", d3d.mainDecl);   // a folder without it: a water source pours nothing and a drain takes nothing, and the log says so
	d3d.snowCardPairsEffect = d3d.effectSystem->Add("snowCardPairs", "shadowBlur.vsh", "snowCardPairs.psh", d3d.mainDecl);   // a folder without it: the water's flux is refused, as without snowCardFlux.psh
	d3d.snowCardFlowEffect = d3d.effectSystem->Add("snowCardFlow", "shadowBlur.vsh", "snowCardFlow.psh", d3d.mainDecl);   // a folder without it: the water is drawn all still, and the log says so
	// the dusty stream's curtains over the lips (flood_snow_draw.cpp THE DUSTY STREAM); a folder without them: no stream, and the log says so
	d3d.snowCurtainEffect = d3d.effectSystem->Add("snowCurtain", "floodSnowCurtain.vsh", "floodSnowCurtain.psh", d3d.snowCurtainDecl);
	d3d.waterColumnEffect = d3d.effectSystem->Add("waterColumn", "floodSnowColumn.vsh", "floodSnowColumn.psh", d3d.waterDecl);   // a folder without them: a source still pours, its falling column is not drawn
	d3d.waterSinkEffect = d3d.effectSystem->Add("waterSink", "floodSnowSink.vsh", "floodSnowSink.psh", d3d.waterDecl);   // a folder without them: a drain still takes, its funnel is not drawn
	d3d.waterRingsEffect = d3d.effectSystem->Add("waterRings", "floodSnowSink.vsh", "floodSnowRings.psh", d3d.waterDecl);   // a folder without them: a column still falls, no rings run from where it lands
	d3d.waterSprayEffect = d3d.effectSystem->Add("waterSpray", "floodSnowSpray.vsh", "floodSnowSpray.psh", d3d.rainDecl);   // a folder without them: a column still falls, no spray where it strikes
	d3d.waterSinkSprayEffect = d3d.effectSystem->Add("waterSinkSpray", "floodSnowSinkSpray.vsh", "floodSnowSpray.psh", d3d.rainDecl);   // a folder without them: a drain's funnel is still drawn, no spray round its mouth
	d3d.stripEffect = d3d.effectSystem->Add("strip", "floodSnow.vsh", "floodSnowStrip.psh", d3d.floodSnowDecl);
	d3d.rainEffect = d3d.effectSystem->Add("rain", "rain.vsh", "rain.psh", d3d.rainDecl);   // a folder without them: AvPx's rain isn't drawn, and the log says so
	// and the snow, the same buffer drawn as flakes (the rain and snow proof of concept, 2026-12-22); a folder without them: no snow is drawn, and the log says so
	d3d.snowEffect = d3d.effectSystem->Add("snow", "snow.vsh", "snow.psh", d3d.rainDecl);
	// AvPx's waterfall sheets on the card (2026-12-01): the water's layout, one stream of a corner's (c, r); a folder without it: no sheet is drawn, and the log says so
	d3d.fallEffect = d3d.effectSystem->Add("waterfall", "waterfall.vsh", "pixel.psh", d3d.waterDecl);
	d3d.surfaceSceneReplayEffect = d3d.effectSystem->Add("surfaceSceneReplay", "surfaceSceneReplay.vsh", "surfaceSceneCompare.psh", d3d.surfaceDecl);
	d3d.surfaceStaticReliefEffect = kNullEffectID;

	if (d3d.surfaceReliefDecl)
	{
		d3d.surfaceReliefEffect = d3d.effectSystem->Add("surfaceRelief", "surfaceRelief.vsh", "surfaceRelief.psh", d3d.surfaceReliefDecl);
		d3d.reliefMainEffect = d3d.effectSystem->Add("reliefMain", "reliefMain.vsh", "reliefMain.psh", d3d.surfaceReliefDecl);
		d3d.surfaceStaticReliefEffect = d3d.effectSystem->Add("surfaceStaticRelief", "surfaceStatic.vsh", "surfaceRelief.psh", d3d.surfaceStaticDecl);
	}

	// the pixel shader is never used: a prism only marks the stencil, so this runs with none, as the ordinary prisms do
	d3d.volumeEffect = d3d.effectSystem->Add("volume", "volume.vsh", "pixel.psh", d3d.volumeDecl);
	d3d.volumeCutEffect = d3d.effectSystem->Add("volumeCut", "volumeCut.vsh", "pixel.psh", d3d.volumeCutDecl);

	// These draw one rectangle over the screen, and read the pictures the surface pass made.
	d3d.lightTotalEffect = d3d.effectSystem->Add("lightTotal", "shadowBlur.vsh", "lightTotal.psh", d3d.mainDecl);
	d3d.lightShareEffect = d3d.effectSystem->Add("lightShare", "shadowBlur.vsh", "lightShare.psh", d3d.mainDecl);
	d3d.lightOneEffect = d3d.effectSystem->Add("lightOne", "shadowBlur.vsh", "lightOne.psh", d3d.mainDecl);
	// The Alien's echo mode's own one-light shader (echo_sense.h, lightOneEcho.psh) and its wave pass (lightOneEchoWaves.psh): compiled only
	// while the echo sense is on, so with it off no new shader is even read
	d3d.lightOneEchoEffect = EchoSense_On ? d3d.effectSystem->Add("lightOneEcho", "shadowBlur.vsh", "lightOneEcho.psh", d3d.mainDecl) : kNullEffectID;
	d3d.lightOneEchoWavesEffect = EchoSense_On ? d3d.effectSystem->Add("lightOneEchoWaves", "shadowBlur.vsh", "lightOneEchoWaves.psh", d3d.mainDecl) : kNullEffectID;
	d3d.lightLampShineEffect = d3d.effectSystem->Add("lightLampShine", "shadowBlur.vsh", "lightLampShine.psh", d3d.mainDecl);
	// The shoulder lamp's light on the glass itself (lightLampGlass.psh, d3d_render.cpp DrawTheLampOnTheGlass; added 2026-12-21 for the AvP port): Direct3D 9's own, as the pass that uses it is
#ifdef USE_D3D9
	d3d.lightLampGlassEffect = d3d.effectSystem->Add("lightLampGlass", "lightLampGlass.vsh", "lightLampGlass.psh", d3d.mainDecl);
#else
	d3d.lightLampGlassEffect = kNullEffectID;
#endif
	// The sun (avpx/game/weather-water/sun_light.h; added 2026-12-05 for the AvP port): its light on the screen, and its shadow picture of the level's fixed buffer
	d3d.lightSunEffect = d3d.effectSystem->Add("lightSun", "shadowBlur.vsh", "lightSun.psh", d3d.mainDecl);
	// the same pass when the star is a black hole (avpx/game/weather-water/sun_light.h, A BLACK HOLE FOR A SUN; added 2026-12-06 for the AvP port)
	d3d.lightHoleEffect = d3d.effectSystem->Add("lightHole", "shadowBlur.vsh", "lightHole.psh", d3d.mainDecl);
	// a star system's other bodies on the sky, a proof (avpx/game/weather-water/star_system.h; added 2026-12-08 for the AvP port). Its file's name starts "light",
	// so it is made as shader model 3 (shader_model.h)
	d3d.skyBodyEffect = d3d.effectSystem->Add("lightSkyBody", "shadowBlur.vsh", "lightSkyBody.psh", d3d.mainDecl);
	// THE PULSAR'S OWN LENS (avpx/game/weather-water/sun_light.cpp): the pulsar's own picture bent round the hole; made as shader model 3, as above
	d3d.lensBodyEffect = d3d.effectSystem->Add("lightLensBody", "shadowBlur.vsh", "lightLensBody.psh", d3d.mainDecl);
	// A STAR SYSTEM'S PULSAR (avpx/game/weather-water/sun_light.cpp): drawn by a shader of its own in every drawing of it; made as shader model 3, as above
	d3d.skyPulsarEffect = d3d.effectSystem->Add("lightSkyPulsar", "shadowBlur.vsh", "lightSkyPulsar.psh", d3d.mainDecl);
	// A SECOND BLACK HOLE (avpx/game/weather-water/sun_light.cpp): one that is not the map's sun; made as shader model 3, as above
	d3d.skyHoleBodyEffect = d3d.effectSystem->Add("lightSkyHoleBody", "shadowBlur.vsh", "lightSkyHoleBody.psh", d3d.mainDecl);
	// THE ECLIPSE'S LOOK (avpx/renderer/direct3d9/pixel_lights.cpp): drawn after the body covering the sun most and any other on its disc; made as shader model 3, as above
	d3d.skyEclipseEffect = d3d.effectSystem->Add("lightSkyEclipse", "shadowBlur.vsh", "lightSkyEclipse.psh", d3d.mainDecl);
	// THE AURORA (avpx/game/weather-water/aurora_sums.h; added 2026-12-14 for the AvP port): drawn after the star system's bodies; made as shader model 3, as above
	d3d.skyAuroraEffect = d3d.effectSystem->Add("lightSkyAurora", "shadowBlur.vsh", "lightSkyAurora.psh", d3d.mainDecl);
	// A LEVEL'S SHIPS IN THE SKY (avpx/game/weather-water/sun_light.cpp DrawTheShips): each a model drawn on the sky; made as shader model 3, as above
	d3d.skyShipEffect = d3d.effectSystem->Add("lightSkyShip", "lightSkyShip.vsh", "lightSkyShip.psh", d3d.skyShipDecl);
	d3d.sunDepthEffect = d3d.effectSystem->Add("sunDepth", "sunDepth.vsh", "sunDepth.psh", d3d.surfaceStaticDecl);
	d3d.shadowBlurEffect = d3d.effectSystem->Add("shadowBlur", "shadowBlur.vsh", "shadowBlur.psh", d3d.mainDecl);

	// -dev -rendershaderrefuse= (shader_refuse.h): every effect has now been made, and each shader of this game asked the list for its name as it was made. A name on the list
	// that nothing asked for is not the name of a shader this game makes (a misspelling, most likely), so refusing it did nothing: said once, in the log. A run with no
	// screen makes no shader, so asks nothing, and says nothing
	if (shadersMustLoad)
	{
		ShaderRefuseList const &refused = ShaderRefuse_Asked();
		int places[kMostShaderRefuseNames];
		int const never = ShaderRefuse_NeverAsked(refused, places);

		for (int i = 0; i < never; i++)
		{
			LogString(std::string("shader refuse: ") + refused.names[places[i]] + " was never asked of the card: no shader of this game has that name (or no effect asked for it), so refusing it did nothing");
		}
	}

	// we should bail out if the shaders can't be loaded (a run with no screen has none, and draws nothing: -renderheadless)
	if (shadersMustLoad && ((d3d.mainEffect  == kNullShaderID)    ||
		(d3d.orthoEffect == kNullShaderID)    ||
		(d3d.decalEffect == kNullShaderID)    ||
		(d3d.particleEffect == kNullShaderID) ||
		(d3d.fmvEffect   == kNullShaderID)    || // make this optional?
		(d3d.tallTextEffect == kNullShaderID)))   // make this optional?
	{
		return false;
	}

	return true;
}

// RenderStart_MakeTheBuffers: see render_start.h.
void RenderStart_MakeTheBuffers(void (*afterTheMainVertexBuffer)(void))
{
	// main
	d3d.mainVB = new VertexBuffer;
	d3d.mainVB->Create(kMainListCorners, sizeof(D3DLVERTEX), USAGE_DYNAMIC);

	if (afterTheMainVertexBuffer)
	{
		afterTheMainVertexBuffer();
	}

	d3d.mainIB = new IndexBuffer;
	d3d.mainIB->Create(kMainListIndices, USAGE_DYNAMIC);   // 6 for each of the main list's corners (kMainListIndices, render_start.h)

	// orthographic projected quads
	d3d.orthoVB = new VertexBuffer;
	d3d.orthoVB->Create(kMaxOrthoVertices, sizeof(ORTHOVERTEX), USAGE_DYNAMIC);

	d3d.orthoIB = new IndexBuffer;
	d3d.orthoIB->Create(kMaxOrthoIndices, USAGE_DYNAMIC);

	// particle vertex buffer
	d3d.particleVB = new VertexBuffer;
	d3d.particleVB->Create(kMaxVertices*6, sizeof(PARTICLEVERTEX), USAGE_DYNAMIC);

	d3d.particleIB = new IndexBuffer;
	d3d.particleIB->Create((kMaxIndices*6) * 3, USAGE_DYNAMIC);

	// decal buffers
	d3d.decalVB = new VertexBuffer;
	// (MAX_NO_OF_DECALS + MAX_NO_OF_FIXED_DECALS) * 4 * 2 (as we have mirrored decals so we redraw everything)
	d3d.decalVB->Create(8192 * 2, sizeof(DECAL_VERTEX), USAGE_DYNAMIC);

	d3d.decalIB = new IndexBuffer;
	// (MAX_NO_OF_DECALS + MAX_NO_OF_FIXED_DECALS) * 6 * 2 (as we have mirrored decals so we redraw everything)
	d3d.decalIB->Create(12288 * 2, USAGE_DYNAMIC);
}

// RenderStart_Make: see render_start.h.
bool RenderStart_Make(void (*makeThePictures)(void), bool shadersMustLoad)
{
	if (!RenderStart_MakeDeclarationsAndEffects(makeThePictures, shadersMustLoad))
	{
		return false;
	}

	RenderStart_MakeTheBuffers(0);
	RenderListInit();
	return true;
}
