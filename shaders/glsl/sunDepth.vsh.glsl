// sunDepth.vsh.glsl: the sun's shadow picture, where each corner of the level falls as the sun sees it, for the OpenGL 3.3 core renderer.
// Written 2026-12-15 for the AvP port. It is shaders/sunDepth.vsh (HLSL) line for line, and that file and 3dc/sun_light.h say what the
// picture is and why the sun has one.
//
// WHAT DIFFERS FROM THE HLSL: the HLSL hands on the distance along the rays in TEXCOORD0 and the place on the texture in TEXCOORD1. Here they
// are vAlong and vTexture0, which only sunDepth.psh.glsl reads: the two are only ever drawn together (render_start.cpp, the sunDepth effect).
// The picture drawn is the right way up for OpenGL, its first row at the bottom, and every shader that reads it reads it at 1 - v
// (sunLook.fxh.glsl, SunLookUp), as the surface pictures are read.

in vec4 Position;   // in the world: the level's fixed buffer (3dc/static_level.h, StaticVertex). It has three numbers, so w is 1
in vec2 Texture0;   // where on its texture this corner is, for the holes in it (sunDepth.psh.glsl)

out vec2  vTexture0;
out float vAlong;   // how far along the sun's rays this corner is, from 0 at the level's near end to 1 at its far end

uniform vec4 SunView[3];   // register(c0): SunSums::SunView's three lines: across, up, and along the rays from 0 to 1

void main()
{
	vec4  world = vec4(Position.xyz, 1.0);
	float along = dot(world, SunView[2]);

	gl_Position = FromDirect3D(vec4(dot(world, SunView[0]), dot(world, SunView[1]), along, 1.0));
	vAlong      = along;
	vTexture0   = Texture0;
}
