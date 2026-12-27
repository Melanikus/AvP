// surface.psh.glsl: Writes, once a frame, what every light needs to know about each pixel into three pictures: its distance, which way it faces and its texture's colour (alpha 1 where a surface is), clipping holes in textures as the game's own alpha test does.
// This is the GLSL (OpenGL 3.3 core) twin of avpx/shaders/hlsl/surface.psh, which says the maths and the reasons. Compared by a script: every number other than 0 and 1 is in both files the same number of times (the 0s and 1s differ only where the GLSL conventions need them).
// Without it, the per-pixel lights, the sun and the water would have nothing to read.
// Loaded by avpx/renderer/opengl/render_gl.cpp, which reads avpx/shaders/glsl/surface.psh.glsl for the effects surface, surfaceStatic (made in avpx/renderer/shared/render_start.cpp).
// Written 2026-12-15 for the AvP port.
//
// It writes three pictures, as the HLSL's COLOR0, COLOR1 and COLOR2: Color0 how far away each pixel is, Color1 which way it faces, Color2
// the colour of its texture. The HLSL's clips come first, as there: they need no slopes. surface.vsh.glsl or surfaceStatic.vsh.glsl hands
// on what it reads. Color0's alpha is always 1, so Direct3D's alpha test never drops a pixel here, and none is asked for.
//
// WorldAxes is a row of three, as surfaceStatic.vsh.glsl's two are. How the game's numbers reach a row is settled when the surface pass
// is drawn on OpenGL; until then nothing draws with this pair, and it is only compiled.

// vViewPosition: the corner's place in the view, blended across the polygon, from the vertex shader.
in vec3 vViewPosition;
// vNormal: which way it faces, as colours from 0 to 1. Read it back with no normalising: it can be zero (from the vertex shader).
in vec3 vNormal;
// vTexture0: where this corner is on the picture, from the vertex shader, blended across the triangle.
in vec2 vTexture0;
// vKeep: x: 1 if this polygon goes in the pictures; y and z: the alphas the game's own alpha test goes by, from the vertex shader.
in vec3 vKeep;

out vec4 Color0;   // Distance: how far away this pixel is
out vec4 Color1;   // Normal: which way it faces, as colours from 0 to 1
out vec4 Color2;   // Colour: the colour of its texture; an alpha of 1 means a surface is here, and 0 means nothing is

// Tex0: Global variables.
uniform sampler2D Tex0;
uniform vec4 WorldAxes[3];   // register(c0): the world's x, y and z directions, as the camera sees them

// main: Writes, once a frame, what every light needs to know about each pixel into three pictures: its distance, which way it faces and its texture's colour (alpha 1 where a surface is), clipping holes in textures as the game's own alpha test does.
void main()
{
	vec4 texel = texture(Tex0, vTexture0);

	if (vKeep.x - 0.5 < 0.0 || texel.a * vKeep.y + vKeep.z - 0.002 < 0.0)
	{
		discard;
	}

	Color0 = vec4(vViewPosition.z, 0.0, 0.0, 1.0);
	Color2 = vec4(texel.rgb, 1.0);

	vec3  normal = vNormal.x * WorldAxes[0].xyz + vNormal.y * WorldAxes[1].xyz + vNormal.z * WorldAxes[2].xyz;
	float size   = dot(normal, normal);
	vec3  facing = (size > 0.0) ? normal / sqrt(size) : vec3(0.0, 0.0, 0.0);

	Color1 = vec4(facing * 0.5 + 0.5, 1.0);
}
