// surface.psh.glsl: the three surface pictures at once, for the OpenGL 3.3 core renderer. Written 2026-12-15 for the AvP port. It is
// shaders/surface.psh (HLSL) line for line, and that file says what it does.
//
// It writes three pictures, as the HLSL's COLOR0, COLOR1 and COLOR2: Color0 how far away each pixel is, Color1 which way it faces, Color2
// the colour of its texture. The HLSL's clips come first, as there: they need no slopes. surface.vsh.glsl or surfaceStatic.vsh.glsl hands
// on what it reads. Color0's alpha is always 1, so Direct3D's alpha test never drops a pixel here, and none is asked for.
//
// WorldAxes is a row of three, as surfaceStatic.vsh.glsl's two are. How the game's numbers reach a row is settled when the surface pass
// is drawn on OpenGL; until then nothing draws with this pair, and it is only compiled.

in vec3 vViewPosition;
in vec3 vNormal;
in vec2 vTexture0;
in vec3 vKeep;

out vec4 Color0;   // Distance: how far away this pixel is
out vec4 Color1;   // Normal: which way it faces, as colours from 0 to 1
out vec4 Color2;   // Colour: the colour of its texture; an alpha of 1 means a surface is here, and 0 means nothing is

uniform sampler2D Tex0;
uniform vec4 WorldAxes[3];   // register(c0): the world's x, y and z directions, as the camera sees them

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
