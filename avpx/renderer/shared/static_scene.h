// The level's walls, drawn from the fixed buffer in place of working them out each frame. Written 2026-11-04 for the AvP port.
// See static_scene.cpp for how it works.

#ifndef STATIC_SCENE_H
#define STATIC_SCENE_H

// The Direct3D 9 device these functions take, named only, so a file that includes this for the game's side of it needs no Direct3D
// (Modified 2026-12-15 for the AvP port: this was #include <d3d9.h>)
struct IDirect3DDevice9;
// LPDIRECT3DDEVICE9: Direct3D 9's name for a pointer to the device, named here only, so this header needs no DirectX header.
typedef struct IDirect3DDevice9 *LPDIRECT3DDEVICE9;

#include "static_level.h"

// A new level has its lists on the card: forget anything that went wrong with the last one.
void StaticScene_StartLevel();

// Decides a frame, once the game knows what's visible and before anything is drawn. Call StartChoosing, then OfferModule for each module about to be drawn,
// then FinishChoosing. A module the frame takes skips the whole of the game's shape drawing. Anything in doubt stays on the old route.
void StaticScene_StartChoosing();
// StaticScene_OfferModule: a module in view is offered to the route (see above).
void StaticScene_OfferModule(const struct displayblock *block);
// StaticScene_FinishChoosing: the choosing ends (see above).
void StaticScene_FinishChoosing();

// -staticnolivelights: the walls from the buffer get only what's baked into them. Which of the two it stays as is still to be chosen.
extern int StaticSceneNoLiveLights;

// Whether this frame took this module.
bool StaticScene_TookModule(int moduleNumber);

// Whether this frame took any at all. If it did, the surface pictures have to draw from the fixed buffer: there's nothing else to draw those walls from.
bool StaticScene_TookAny();

// How many frames of this level were asked to use this route, and how many of them drew walls from the fixed buffer. A run reports these, because a route that said no looks just the same.
int StaticScene_FramesAskedThisLevel();
// StaticScene_FramesWithWallsThisLevel: the frames of this level that drew walls from the fixed buffer (see above).
int StaticScene_FramesWithWallsThisLevel();

// Whether the walls still have to be drawn this frame. They go once, after the solid part of the game's list and before anything that needs them behind it.
bool StaticScene_WallsAreDue();
// StaticScene_DrawWalls: draws this frame's walls from the fixed buffer.
void StaticScene_DrawWalls(LPDIRECT3DDEVICE9 device);

// Draws these runs for the comparison, with its own effect. It runs inside the shadow pass, which sets the card up by hand. false means the card refused.
bool StaticScene_DrawForComparing(LPDIRECT3DDEVICE9 device, const StaticRange *ranges, int count);

#endif
