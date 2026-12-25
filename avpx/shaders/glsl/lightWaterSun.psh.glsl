// lightWaterSun.psh.glsl: The per-pixel lit water with the sun's lines switched in (lightWater.psh with WATER_WITH_THE_SUN); used only on a frame when the sun lights the walls.
// This is the GLSL (OpenGL 3.3 core) twin of avpx/shaders/hlsl/lightWaterSun.psh, which says the maths and the reasons. Compared by a script: every number other than 0 and 1 is in both files the same number of times (the 0s and 1s differ only where the GLSL conventions need them).
// Without it, the water would not be lit by the sun or show its glint.
// Loaded by avpx/renderer/opengl/render_gl_water.cpp (the card layer, avpx/renderer/opengl/render_gl_card.cpp), drawn with avpx/shaders/glsl/avpx/lightWater.vsh.glsl, on a frame the sun lights the walls.
//
// lightWaterSun.psh.glsl: avpx/shaders/hlsl/lightWaterSun.psh in GLSL, AvPx's water lit per pixel WITH THE SUN, for the OpenGL renderer's own drawing of it (avpx/renderer/opengl/render_gl_water.cpp). Written
// 2026-12-15 for the AvP port. As the HLSL file does, it is lightWater.psh with its sun lines in: the sun's light, its shadows and its glint on the water (see THE SUN ON THE WATER in
// shaders/glsl/avpx/lightWater.glslh). The game draws the lit water with this one only on a frame the sun lights the walls, and with lightWater.psh.glsl on every other, so with no sun
// nothing changes. sunLook.fxh.glsl is how the sun's shadows and the open sky are read, shared with the walls' sun pass and the gun's.

#define WATER_WITH_THE_SUN

#include "lightShapes.fxh"
#include "sunLook.fxh"
#include "lightWater.glslh"
