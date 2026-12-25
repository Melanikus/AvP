// lightGun.vsh.glsl: The main vertex shader (vertex.vsh) again under its own name, so that the gun can be lit by the sun (lightGunSun.psh.glsl).
// This is the GLSL (OpenGL 3.3 core) twin of avpx/shaders/hlsl/lightGun.vsh, which says the maths and the reasons. Compared by a script: every number other than 0 and 1 is in both files the same number of times (the 0s and 1s differ only where the GLSL conventions need them).
// Without it, the gun could not be lit by the sun.
// Loaded by avpx/renderer/opengl/render_gl.cpp, which reads avpx/shaders/glsl/lightGun.vsh.glsl for the effect lightGunSun (made in avpx/renderer/shared/render_start.cpp).
//
// THE GUN WITH THE SUN: the game's main vertex shader, vertex.vsh.glsl, taken in whole, as the HLSL file takes in vertex.vsh. The HLSL file
// exists only for Direct3D's shader models (lightGunSun.psh needs model 3, and a model 3 pixel shader can only follow a model 3 vertex shader);
// OpenGL has no such rule, but the sun on the gun's effect names this file (render_start.cpp), so it is here. See avpx/renderer/shared/d3d_render.cpp, THE SUN
// ON THE GUN.

#include "vertex.vsh"
