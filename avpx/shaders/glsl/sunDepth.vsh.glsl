// sunDepth.vsh.glsl: Vertex half of the sun's shadow picture: places each corner of the level's fixed walls where the sun sees it (across, up, along the rays).
// This is the GLSL (OpenGL 3.3 core) twin of avpx/shaders/hlsl/sunDepth.vsh, which says the maths and the reasons. Compared by a script: every number other than 0 and 1 is in both files the same number of times (the 0s and 1s differ only where the GLSL conventions need them).
// Without it, the sun's shadow picture could not be drawn.
// Loaded by avpx/renderer/opengl/render_gl.cpp, which reads avpx/shaders/glsl/sunDepth.vsh.glsl for the effect sunDepth (made in avpx/renderer/shared/render_start.cpp).
// Written 2026-12-15 for the AvP port.
//
// WHAT DIFFERS FROM THE HLSL: the HLSL hands on the distance along the rays in TEXCOORD0 and the place on the texture in TEXCOORD1. Here they
// are vAlong and vTexture0, which only sunDepth.psh.glsl reads: the two are only ever drawn together (render_start.cpp, the sunDepth effect).
// The picture drawn is the right way up for OpenGL, its first row at the bottom, and every shader that reads it reads it at 1 - v
// (sunLook.fxh.glsl, SunLookUp), as the surface pictures are read.

in vec4 Position;   // in the world: the level's fixed buffer (avpx/renderer/shared/static_level.h, StaticVertex). It has three numbers, so w is 1
in vec2 Texture0;   // where on its texture this corner is, for the holes in it (sunDepth.psh.glsl)

// vTexture0: where this corner is on the picture, handed on to the pixel shader.
out vec2  vTexture0;
out float vAlong;   // how far along the sun's rays this corner is, from 0 at the level's near end to 1 at its far end

uniform vec4 SunView[3];   // register(c0): SunSums::SunView's three lines: across, up, and along the rays from 0 to 1

// main: Vertex half of the sun's shadow picture: places each corner of the level's fixed walls where the sun sees it (across, up, along the rays).
void main()
{
	vec4  world = vec4(Position.xyz, 1.0);
	float along = dot(world, SunView[2]);

	gl_Position = FromDirect3D(vec4(dot(world, SunView[0]), dot(world, SunView[1]), along, 1.0));
	vAlong      = along;
	vTexture0   = Texture0;
}
