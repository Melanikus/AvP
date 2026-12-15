// What casts the sun's shadows: every wall of the level that stands still, on the card. Written 2026-12-05 for the AvP port.
//
// WHY THE SUN HAS A LIST OF ITS OWN. The sun's first look drew its shadow picture from the level's fixed buffer (static_level.h). That
// buffer was made for another job, drawing the level's surface pictures, and for that job it leaves out whole modules: any module with a
// behaviour tied to it (a flickering light, an animated screen, a switch), and any polygon whose texture is animated. A module that is
// left out has no walls and no roof in the sun's picture, so the sun shone straight into it and through it into the rooms beside it
// (seen 2026-12-05 on a large level: "they are per module? they leak on continuous modules"). A shadow needs much less than a surface
// picture does: only where a wall is, and where its texture has holes. So this list takes in everything that stands:
//   IN:  every module that is part of the level and stays where it is, whatever behaviour is tied to it; every polygon the game draws,
//        with its own texture, so a hole in the texture lets the sun through; and a polygon with an animated texture or none, as solid.
//   OUT: a polygon the game draws see-through (glass lets the sun in) or as a light's glow; a module that is hidden, asleep or the sky;
//        and a module that changes shape or moves: a door, a platform. A door's module is its doorway, so a doorway is always open to
//        the sun, whether its door is open or shut. Things that move cast no sun shadow yet.
//
// A level file can't be trusted (Tao 3), and what is made here goes to the graphics driver. So every number read from a shape is checked
// first: counts, corner numbers, texture numbers, list lengths. A polygon that fails a check is left out and counted, and a polygon whose
// texture numbers fail is taken as solid; nothing bad stops the rest. The corners go to the card as plain triangles with no index list,
// so there is no index that could point outside them.
#ifndef _included_sun_casters_h_
#define _included_sun_casters_h_

#include <stdint.h>

struct IDirect3DVertexBuffer9;

// A run of triangles that share a texture. firstCorner and triangles are what DrawPrimitive wants.
struct SunCasterRun
{
	uint32_t texture;       // which texture, read only when solid is false
	bool solid;             // no texture to read: every pixel of these triangles stops the sun
	uint32_t firstCorner;
	uint32_t triangles;
};

// Builds the list for the level being played, the first time it is asked for after a level loads. Gives back whether there is a list.
// It is tried once a level: a level that fails stays without a sun.
bool SunCasters_Ready();

// Lets it all go. Called when the level's shapes go (StaticLevel_Release), and safe to call with nothing held.
void SunCasters_Release();

// The corners on the card, 48 bytes each, laid out as the level's fixed buffer lays its own out (StaticVertex), so the same declaration
// and the same shaders read them. Nothing if there is no list. With Direct3D 9 only.
IDirect3DVertexBuffer9 *SunCasters_Corners();

// WITH ANY OTHER RENDERER (added 2026-12-15 for the AvP port): the same corners, kept in memory for the renderer to send to its card
// (sun_pictures.h), and how many there are (three for each triangle). Nothing, and 0, if there is no list.
struct StaticVertex;
const StaticVertex *SunCasters_CornersInMemory(uint32_t *count);

// Every run, and how many.
const SunCasterRun *SunCasters_Runs(int *count);

// The smallest and largest x, y and z of every corner, three floats each. Gives back a number that changes each time a list is built,
// and 0 if there is none.
int SunCasters_Box(float *low, float *high);

#endif
