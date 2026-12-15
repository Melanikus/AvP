// lightGun.vsh.glsl: shaders/lightGun.vsh in GLSL, for the OpenGL renderer (3dc/render_gl.cpp, THE RULES FOR A GLSL FILE). Written 2026-12-15
// for the AvP port.
//
// THE GUN WITH THE SUN: the game's main vertex shader, vertex.vsh.glsl, taken in whole, as the HLSL file takes in vertex.vsh. The HLSL file
// exists only for Direct3D's shader models (lightGunSun.psh needs model 3, and a model 3 pixel shader can only follow a model 3 vertex shader);
// OpenGL has no such rule, but the sun on the gun's effect names this file (render_start.cpp), so it is here. See 3dc/d3d_render.cpp, THE SUN
// ON THE GUN.

#include "vertex.vsh"
