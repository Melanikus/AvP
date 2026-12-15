// render_start.h: what every renderer makes when it starts, so the game draws the same way whichever renderer it has. Written 2026-12-15 for the AvP port.
//
// WHAT IT IS. The game draws through lists (RenderList.cpp), each with a vertex buffer, an index buffer and a declaration of what a corner carries, and through
// shaders it asks an effect manager for by name. win32/d3_func.cpp made all of them when the Direct3D 9 renderer started; nothing else did, so a renderer that
// isn't Direct3D 9 had no declarations, no effects and no buffers, and the first frame the game asked it to draw would have used an effect manager that wasn't there.
// This is that block of d3_func.cpp, moved here unchanged and in the same order, and called from each renderer's own start (d3_func.cpp's InitialiseDirect3D,
// render_null.cpp's, render_gl.cpp's): the same things are made on every system, and what a renderer can't make (a shader it has no card for) it answers with a
// failure, as a run with no screen has always done on Windows: the objects are made, Create says no, and the effects are kNullEffectID.

#ifndef RENDER_START_H
#define RENDER_START_H

#include <stdint.h>

// The size of the lists' buffers: a corner's bytes in each list, and how many corners and index numbers each list has
// THE MAIN LIST'S ROOM: how many corners the level, its glass and the player's weapon can put in it in one frame (Frost's finding, 2026-11-30).
// It was kMaxVertices*5, 20,480, and Colony as a Predator needed 20,892 (18,983 for the level before its glass, 228 of glass, about 1,680 for the
// weapon): the list was drawn early to make room, and the walls drawn in that early part missed the lamp pass and their shadows. Twice that now.
// - Its corners are numbered with 16 bits, so it could go to 65,536; 40,960 leaves the frame above almost as much again.
// - The surface normals keep one entry for each corner of this list, so they're made the same size (win32/d3_func.cpp CreateVolatileResources), and stay so.
// render_list_test reads this line, and the three that use it, and fills a list of this size with the measured frame.
const uint32_t kMaxVertices = 4096;
const uint32_t kMaxIndices  = 9216;
const uint32_t kMainListCorners = 40960;

// THE MAIN LIST'S INDEX NUMBERS: 6 for each of its corners, so its corners always run out first (Drake's review, 2026-11-30). A polygon of n
// corners asks (n - 2) x 3 of them, fewer than 3 a corner. The stock water and molten-metal meshes ask the most: 1,350 for their 256 corners, about
// 5.3 a corner (kNumMeshIndices, d3d_render.cpp). With the old (kMaxIndices*5)*3 = 138,240, a frame of meshes ran out of index numbers at 102 meshes
// (26,112 corners), before the corners did, and that is an early flush too. 245,760 numbers of 2 bytes each: 480 KB on the card.
const uint32_t kMainListIndices = kMainListCorners * 6;

// The screen list's (orthoList's) room: its corners are numbered with 16 bits, so 65536 is the most, 16384 quads of 4 corners and 6 index numbers
// each. The game's HUD and menus use a few hundred a frame; the level editor's panels, every letter a quad, used more than the game's 4096 at
// 2560 x 1440 (Frost 2026-11-18).
const uint32_t kMaxOrthoVertices = 65536;
const uint32_t kMaxOrthoIndices  = (kMaxOrthoVertices / 4) * 6;

// A corner's bytes in each list: the sizes of D3DLVERTEX (the main list: position, two colours, one picture place), ORTHOVERTEX, PARTICLEVERTEX and DECAL_VERTEX
// (position, a colour, a picture place). win32/d3_func.cpp says, at compile time, that the structs are these sizes.
const uint32_t kMainVertexBytes = 28;
const uint32_t kOrthoVertexBytes = 24;
const uint32_t kParticleVertexBytes = 24;
const uint32_t kDecalVertexBytes = 24;

// Makes the vertex declarations, then the two pictures the game keeps for what is drawn with none (makeThePictures: each renderer makes them its own way, and
// the effects come after them as they always did), then the effect manager and every effect. With shadersMustLoad, it gives back false if a shader the game
// can't go without (the main, screen, decal, particle, film and menu-font ones) didn't load; a run with no screen has none and says true.
bool RenderStart_MakeDeclarationsAndEffects(void (*makeThePictures)(void), bool shadersMustLoad);

// Makes the lists' vertex and index buffers (the main, screen, particle and decal ones). afterTheMainVertexBuffer, if given, is called right after the main list's
// vertex buffer is made, before the rest: the Direct3D 9 renderer makes the surface pictures there. A device reset makes the buffers again by this.
void RenderStart_MakeTheBuffers(void (*afterTheMainVertexBuffer)(void));

// All of it for a renderer with nothing of its own to put between: the declarations, the pictures, the effects, the buffers and the render lists (RenderListInit).
bool RenderStart_Make(void (*makeThePictures)(void), bool shadersMustLoad);

#endif
