// lightWater.psh.glsl: shaders/lightWater.psh in GLSL, AvPx's water LIT PER PIXEL, for the OpenGL renderer's own drawing of it (3dc/render_gl_water.cpp). Written 2026-12-15 for
// the AvP port. WITHOUT THE SUN: lightWaterSun.psh.glsl is the one with it, and the game draws the lit water with that one only on a frame the sun lights the walls. Everything is in
// shaders/glsl/avpx/lightWater.glslh, which both take in after lightShapes.fxh.glsl (so that file says what the shader does and why).

#include "lightShapes.fxh"
#include "lightWater.glslh"
