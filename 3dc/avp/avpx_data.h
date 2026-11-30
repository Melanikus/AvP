// avpx_data.h: AvPx's own data in a level, the AVPXDATA chunk, and the first kind read from it, water surfaces (AVPXWATR).
// (Frost, 2026-11-29, a PROOF build: the design is AvP-docs/director/design-frost-ghost-chunk.md.)
//
// A level made for AvPx can carry one AVPXDATA chunk at its top level, holding records of any kind. Steam's AvP has no reader for it, so it
// keeps it as plain bytes and never looks inside: the level plays there as it always did. Only AvPx reads it, and it reads it as hostile
// input (Tao 3): every size and value is checked before it is used. The owner's ruling (2026-11-29): bad AvPx data never stops a level.
// A record that fails a check is LEFT OUT, the level plays without it, as Steam's AvP plays it, and one line in the log says why.

#pragma once

#include <vector>

// The most water surfaces a level can have; past this, the rest are left out
int const kAvPxWaterMostSurfaces = 64;

// One water surface: a flat, world-aligned rectangle at one height (the owner: never turned)
struct AvPxWaterSurface
{
	int xMin, zMin, xMax, zMax;   // the rectangle, in world units: the record's own, cut to the level's box if it went past it
	// The record's own rectangle, as the file gives it, before that cut: the texture is laid over this one, so a surface cut to the level looks
	// just as the same surface would whole (Melanikus (Drake), 2026-11-29, the owner's "AvPx trims it")
	int textureXMin, textureZMin, textureXMax, textureZMax;
	int y;                        // the surface's height
	int textureRepeat;            // the texture repeats every this many units; 0: stretched once over the surface, as stock water is
	int texture;                  // the level's own image number for its texture
	int patch;                    // one patch's width and depth: the game draws water as patches of 16 x 16 corners (D3D_DrawWaterPatch)
	int patchesX, patchesZ;       // how many patches across and deep
	std::vector<struct module const *> modules;   // the modules holding part of it: it is drawn while one of them is on screen. Kept as the modules
	                                              // themselves, not their numbers: the game numbers its modules (m_index) only after the level is read
};

extern AvPxWaterSurface AvPxWaterSurfaces[kAvPxWaterMostSurfaces];
extern int AvPxWaterSurfaceCount;

// While the level loads (copy_rif_data, its CCF_ENVIRONMENT part), once its modules and pictures are made and before InitNPCs lets its file
// go: reads the level's AVPXDATA into the tables above, and writes to the log what it read and what it left out. A restart of the same
// level loads nothing again, so the tables stay as they are
struct _RifHandle;
void AvPxData_ReadLevel(struct _RifHandle *level);

// When the level's pictures go (release_rif_bitmaps): lets go of the stock water pictures the level's surfaces asked for
void AvPxWater_ReleasePictures();

// Each frame, after the landscape: each surface one of whose modules is on screen does what stock water does (CheckForObjectsInWater:
// ripples, fire put out, flares float, splash sounds, the cloak) and is drawn
void AvPxWater_Draw();
