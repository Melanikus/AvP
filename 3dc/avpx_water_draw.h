// avpx_water_draw.h: AvPx's water on the card, for every renderer. Written 2026-12-15 for the AvP port.
//
// d3d_render.cpp works out what a frame of water is: which surfaces and tiles are in view, each one's waves, ripples, picture and colour (AvPxWater_DrawOnCard), and
// hands the numbers to whichever renderer draws. These are the numbers water.vsh takes, a surface's and then a tile's, one struct each, filled by the same functions for
// both: Direct3D 9's draw is in d3d_render.cpp and sends them to the registers the HLSL names; OpenGL's is render_gl_water.cpp and sends them to the uniforms of the
// same names in shaders/glsl/avpx/water.vsh.glsl.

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

// What the OpenGL renderer does (render_gl_water.cpp; the program with no screen has an empty answer of each, render_null_headless.cpp)
bool AvPxWaterGL_MakeGrid(const int *squareOrder, int squaresAcross);                   // the tile's grid, once: its squares in this order. False when OpenGL will not have it
uint32_t AvPxWaterGL_MakeStream(const void *bytes, size_t size);                        // a per-corner stream buffer (8 bytes a corner); 0 when refused
void AvPxWaterGL_ReleaseStream(uint32_t stream);
bool AvPxWaterGL_Begin();                                                            // before the frame's water: the program, the view, the settings. False draws nothing
bool AvPxWaterGL_Surface(const AvPxWaterSurfaceNumbers &surface);                        // a surface's numbers and its picture
bool AvPxWaterGL_Tile(uint32_t stream, const AvPxWaterTileNumbers &tile);                  // a tile's numbers and the stream it reads
bool AvPxWaterGL_Area(const float *ripples, int written, uint32_t firstSquare, uint32_t squares);   // a part of the tile with the rings that reach it
void AvPxWaterGL_End();                                                                 // after: what was set is put back

#endif
