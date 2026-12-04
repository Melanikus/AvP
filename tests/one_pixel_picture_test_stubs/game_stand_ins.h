// What one_pixel_picture.cpp needs from the game's Direct3D side, made small enough for a test. Written 2026-12-03 for the
// AvP port.
//
// The compiler puts this ahead of everything else (/FI in the .args file). renderer.h pulls in d3_func.h only for a Direct3D build, so here it
// never does; the one thing TextureManager.h takes from it, r_Texture (a texture on the card), is the card's own type, as d3_func.h has it.
// The card itself is the stand-in in render_tripwire_device.h, and Tex_AddTexture, Con_PrintError and LogDxError are the test's own.

#ifndef ONE_PIXEL_PICTURE_TEST_STAND_INS_H
#define ONE_PIXEL_PICTURE_TEST_STAND_INS_H

#include <windows.h>
#include <d3d9.h>

typedef IDirect3DTexture9 *r_Texture;

#endif
