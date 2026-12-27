// The surface pictures, drawn from the level's fixed buffer. Written 2026-11-04 for the AvP port.
// See surface_static.cpp for how it works.

#ifndef SURFACE_STATIC_H
#define SURFACE_STATIC_H

#ifdef USE_D3D9
#include <d3d9.h>
#else
// No Direct3D here: the card's things are named so that the declarations below read, and nothing more (modified 2026-12-15 for the AvP port)
struct IDirect3DDevice9;
// A pointer to the Direct3D 9 device; here it is only named so the declarations below read
typedef struct IDirect3DDevice9 *LPDIRECT3DDEVICE9;
#endif

#include "static_level.h"

// Says which runs of the fixed buffer this frame draws. The list has to stay as it is until the pictures have been drawn.
void SurfaceStatic_SetFrame(const StaticRange *ranges, int count);

// Gives surfaceStatic.vsh and surfaceScene.vsh the numbers they read.
void SurfaceStatic_SetShaderNumbers(LPDIRECT3DDEVICE9 device);

// The runs SetFrame was given.
const StaticRange *SurfaceStatic_FrameRanges(int *count);

// Whether this route can draw at all. If not, the old route draws everything.
bool SurfaceStatic_Ready();

// Draws the frame's runs into the pictures that are set. withRelief picks the shaders, and it's the same answer the rest of the pass is using. Gives back false
// if the card refused any of it. Those polygons have to go the old way then, or they'd be missing from the pictures.
bool SurfaceStatic_Draw(LPDIRECT3DDEVICE9 device, bool withRelief);

#endif
