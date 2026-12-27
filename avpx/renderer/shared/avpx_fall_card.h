// avpx_fall_card.h: AvPx's waterfall sheets on the card, for every renderer. Written 2026-12-15 for the AvP port.
//
// d3d_render.cpp works out each sheet's numbers (where its lip is, how tall it is, how its picture runs down it, its colour: AvPxFall_DrawOnCard) and hands them to the
// renderer that draws: Direct3D 9's own code is in d3d_render.cpp, OpenGL's is render_gl_fall.cpp. These are the numbers avpx/shaders/hlsl/waterfall.vsh takes, one sheet each.

#ifndef AVPX_FALL_CARD_H
#define AVPX_FALL_CARD_H

#include <stddef.h>
#include <stdint.h>

// The numbers of one waterfall sheet: its lip, size, picture, colour and picture number
struct AvPxFallSheet
{
	float place[4];     // x: the lip's start, along it; y: the sheet's top; z: where the sheet stands across the lip; w: 0 when the lip runs along x, 1 when along z
	float size[4];      // x: the lip's length; y: the sheet's height; z, w: its squares along and down (cols, rows)
	float picture[4];   // x, y: the picture's u and v at the sheet's first corner; z, w: how much u and v grow for each unit along and down
	float colour[4];    // red, green, blue (0 to 1) and the sheet's see-through (0 to 1)
	uint32_t texture;   // the sheet's picture, a texID_t
};

// The squares a sheet's grid has along and down at the most (avpx_water_card.h kSheetMostSquares), so the grid made once has a corner for each: 16 corners a side
int const kAvPxFallGridCorners = 16;

// What the OpenGL renderer does (render_gl_fall.cpp; the program with no screen has an empty answer, render_null_headless.cpp)
void AvPxFallGL_Draw(const AvPxFallSheet *sheets, size_t count);   // the frame's sheets, in order

#endif
