// avpx_water_draw.h: AvPx's water on the card, for every renderer. Written 2026-12-15 for the AvP port.
//
// d3d_render.cpp works out what a frame of water is: which surfaces and tiles are in view, each one's waves, ripples, picture and colour (AvPxWater_DrawOnCard), and
// hands the numbers to whichever renderer draws. These are the numbers water.vsh takes, a surface's and then a tile's, one struct each, filled by the same functions for
// both: Direct3D 9's draw is in d3d_render.cpp and sends them to the registers the HLSL names; OpenGL's is render_gl_water.cpp and sends them to the uniforms of the
// same names in avpx/shaders/glsl/avpx/water.vsh.glsl.

#ifndef AVPX_WATER_DRAW_H
#define AVPX_WATER_DRAW_H

#include <stddef.h>
#include <stdint.h>

int const kAvPxWaterDrawMostWaves = 12;   // water.vsh's Waves[12] (avpx_water_card.h kMostWaves)

// What one surface sets for all its tiles
struct AvPxWaterSurfaceNumbers
{
	uint32_t texture;                              // the surface's picture, a texID_t
	float height[4];                               // c212: height, floor, sharpness, ring edge
	float ways[kAvPxWaterDrawMostWaves * 4];       // c225: each wave's way and its move
	int waveCount;                                 // i1
	float wind[4];                                 // c241
};

// What one tile sets, beside its rings
struct AvPxWaterTileNumbers
{
	float tile[4];                                 // c7
	float reach[4];                                // c8
	float picture[4];                              // c9
	float colour[4];                               // c10
	float waves[kAvPxWaterDrawMostWaves * 4];      // c213 on
	float gusts[2 * 4];                            // c242
	float sides[4];                                // c244
};

// THE WATER LIT PER PIXEL (lightWater.vsh and lightWater.psh): what it takes beside the plain water's numbers. The frame's: how a light looks and the lamp's cone; each tile's: the lights
// that reach it, the lamp's aim there and the floor's baked light at its four corners. d3d_render.cpp fills them (the same calls as Direct3D 9's draw) and OpenGL sends them to the
// uniforms of the same names in avpx/shaders/glsl/avpx/lightWater.vsh.glsl and avpx/shaders/glsl/lightWater.psh.glsl.
int const kAvPxWaterDrawMostLights = 24;   // lightWater.psh's LightPlaces[24] and LightColours[24] (d3d_render.cpp kWaterMostLights)

int const kAvPxWaterDrawSunNumbers = 40;   // the sun's numbers, ten registers of four (sun_light.h kSunNumbers)

// The numbers of a frame of water lit per pixel: how a light looks, the lamp's cone, and the sun's numbers and pictures
struct AvPxWaterLitFrame
{
	float look[4];                                       // c5: how a light looks (pixel_look.h)
	float lamp[8];                                       // c26, c27: the lamp's cone and its fall (shoulder_lamp.h)

	// THE SUN ON THE WATER (lightWaterSun.psh): on a frame the sun lights the walls and its pictures are there. The sun's numbers are its pass's own, c1 to c10 of sunPass.fxh, which
	// the water reads at c78 on (SunWay, SunColour, ToPicture, PictureSizes, ToSky, Sky); the sky's colour this frame for the water to mirror; the sun's two pictures as OpenGL textures
	bool sun;
	float sunNumbers[kAvPxWaterDrawSunNumbers];
	float skyMirror[4];
	uint32_t sunShadowTexture;
	uint32_t sunSkyTexture;
};

// The numbers of one tile of water lit per pixel: the lights that reach it, the lamp's aim there and the floor's baked light at its corners
struct AvPxWaterLitTile
{
	float places[kAvPxWaterDrawMostLights * 4];          // c30: each light's x y z, and one over its range
	float colours[kAvPxWaterDrawMostLights * 4];         // c54: each light's red green blue times its brightness, and its shape
	int lights;                                          // i0 and c29: how many of them
	float aim[4];                                        // c25: the lamp's aim at this tile
	float floorBase[16];                                 // c237 on: the floor's baked light at the tile's four corners, four numbers each
};

// What the OpenGL renderer does (render_gl_water.cpp; the program with no screen has an empty answer of each, render_null_headless.cpp)
bool AvPxWaterGL_MakeGrid(const int *squareOrder, int squaresAcross);                   // the tile's grid, once: its squares in this order. False when OpenGL will not have it
uint32_t AvPxWaterGL_MakeStream(const void *bytes, size_t size);                        // a per-corner stream buffer (8 bytes a corner); 0 when refused
// Lets a tile's stream buffer go
void AvPxWaterGL_ReleaseStream(uint32_t stream);
bool AvPxWaterGL_LitReady();                                                        // the lit water's program is made (tried the first time). False: the plain water only
bool AvPxWaterGL_SunReady();                                                        // the lit water with the sun's program is made (tried the first time). False: the lit water without the sun
bool AvPxWaterGL_Begin(const AvPxWaterLitFrame *lit);                                    // before the frame's water: the program, the view, the settings; lit with the frame's numbers, or 0 for the plain. False draws nothing
bool AvPxWaterGL_Surface(const AvPxWaterSurfaceNumbers &surface);                        // a surface's numbers and its picture
bool AvPxWaterGL_Tile(uint32_t stream, const AvPxWaterTileNumbers &tile, const AvPxWaterLitTile *lit);   // a tile's numbers (and its lit ones, with the lit program) and its stream
bool AvPxWaterGL_Area(const float *ripples, int written, uint32_t firstSquare, uint32_t squares);   // a part of the tile with the rings that reach it
void AvPxWaterGL_End();                                                                 // after: what was set is put back

#endif
