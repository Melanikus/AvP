// lightWaterSun.psh.glsl: shaders/lightWaterSun.psh in GLSL, AvPx's water lit per pixel WITH THE SUN, for the OpenGL renderer's own drawing of it (3dc/render_gl_water.cpp). Written
// 2026-12-15 for the AvP port. As the HLSL file does, it is lightWater.psh with its sun lines in: the sun's light, its shadows and its glint on the water (see THE SUN ON THE WATER in
// shaders/glsl/avpx/lightWater.glslh). The game draws the lit water with this one only on a frame the sun lights the walls, and with lightWater.psh.glsl on every other, so with no sun
// nothing changes. sunLook.fxh.glsl is how the sun's shadows and the open sky are read, shared with the walls' sun pass and the gun's.

#define WATER_WITH_THE_SUN

#include "lightShapes.fxh"
#include "sunLook.fxh"
#include "lightWater.glslh"
