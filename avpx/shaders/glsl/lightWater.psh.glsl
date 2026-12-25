// lightWater.psh.glsl: Lights the water per pixel: every light that reaches its tile with the same sums as on a wall, its wet glint, the floor's baked light under it, and (with the sun, via lightWaterSun.psh) the sun's light, its glint, the sky and the star's light in the water.
// This is the GLSL (OpenGL 3.3 core) twin of avpx/shaders/hlsl/lightWater.psh, which says the maths and the reasons. Its body is in avpx/shaders/glsl/avpx/lightWater.glslh, which is compared with this twin.
// Without it, the water would be lit only by the game's own per-vertex light, and would not take the lights added per pixel, its glint or (in lightWaterSun.
// Loaded by avpx/renderer/opengl/render_gl_water.cpp (the card layer, avpx/renderer/opengl/render_gl_card.cpp), drawn with avpx/shaders/glsl/avpx/lightWater.vsh.glsl, when lights are added per pixel.
//
// lightWater.psh.glsl: avpx/shaders/hlsl/lightWater.psh in GLSL, AvPx's water LIT PER PIXEL, for the OpenGL renderer's own drawing of it (avpx/renderer/opengl/render_gl_water.cpp). Written 2026-12-15 for
// the AvP port. WITHOUT THE SUN: lightWaterSun.psh.glsl is the one with it, and the game draws the lit water with that one only on a frame the sun lights the walls. Everything is in
// shaders/glsl/avpx/lightWater.glslh, which both take in after lightShapes.fxh.glsl (so that file says what the shader does and why).

#include "lightShapes.fxh"
#include "lightWater.glslh"
