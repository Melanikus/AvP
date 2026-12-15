// surfaceRelief.psh.glsl: surface.psh, with each pixel's normal tilted by the texture's relief picture and, for the Relief map lighting, what's
// read taken from where the line of sight really lands, for the OpenGL 3.3 core renderer. Written 2026-12-15 for the AvP port. It is
// shaders/surfaceRelief.psh (HLSL) line for line, and that file says what it does. reliefMarch.fxh.glsl holds the walk.
//
// It writes three pictures, as the HLSL's COLOR0, COLOR1 and COLOR2. The HLSL's clips come after the walk, as there: the walk asks for the
// slopes, which a pixel thrown away first could not give. Color0's alpha is always 1, so Direct3D's alpha test never drops a pixel here.
// surfaceRelief.vsh.glsl or surfaceStatic.vsh.glsl hands on what it reads.
// Pictures by register: the HLSL's Tex0 (s0) is Tex0, and its Relief (s1) is Tex1.

#include "reliefMarch.fxh"

in vec3 vViewPosition;
in vec3 vNormal;
in vec2 vTexture0;
in vec3 vKeep;
in vec4 vTangent;   // the polygon's way along the texture's U, in the world, and in w which way V runs. All zero if it has none

out vec4 Color0;   // Distance: how far away this pixel is
out vec4 Color1;   // Normal: which way it faces, as colours from 0 to 1. Read it back with no normalising: it can be zero
out vec4 Color2;   // Colour: the colour of its texture; an alpha of 1 means a surface is here, and 0 means nothing is

uniform sampler2D Tex0;
uniform sampler2D Tex1;   // Relief, register(s1): the texture's relief picture, or one flat pixel if it has none

// Tilts a normal by the relief picture, in the world's directions. A surface with no direction of its own stays that way, and so does a
// polygon with no tangent.
vec3 Tilted(vec3 normal, vec4 tangent, vec3 relief)
{
	vec3 straightOut, alongU, alongV;

	if (!PictureDirections(normal, tangent, straightOut, alongU, alongV))
	{
		return normal;
	}

	return alongU * relief.x + alongV * relief.y + straightOut * relief.z;
}

void main()
{
	// Where the line of sight really lands. With the depth at 0, which is every lighting but Relief map, this is the place it touched the polygon.
	ReliefHit hit = ReliefMarch(vTexture0, vViewPosition, vNormal, vTangent);

	vec4 texel = textureGrad(Tex0, hit.place, hit.dx, hit.dy);

	// Stored as 128 + 127 * a number from -1 to 1, so that a flat pixel's 128 comes back as exactly zero: see texture_relief.h
	vec3 relief = (textureGrad(Tex1, hit.place, hit.dx, hit.dy).xyz * 255.0 - 128.0) / 127.0;

	// The developers' switch that turns bumps into dents: see view_switches.h
	relief.xy *= ReliefSettings.z;

	// A polygon nobody wrote a normal for stays out of the pictures, and a hole in a texture (surface.psh says why this number is what it is)
	if (vKeep.x - 0.5 < 0.0 || texel.a * vKeep.y + vKeep.z - 0.002 < 0.0)
	{
		discard;
	}

	// From the spot really seen, so the lights agree with what's on the screen
	Color0 = vec4(hit.viewPosition.z, 0.0, 0.0, 1.0);
	Color2 = vec4(texel.rgb, 1.0);

	vec3 world = Tilted(vNormal, vTangent, relief);

	// The same turn to the camera's directions as surface.psh.glsl. A zero normal stays zero.
	vec3  normal = world.x * WorldAxes[0].xyz + world.y * WorldAxes[1].xyz + world.z * WorldAxes[2].xyz;
	float size   = dot(normal, normal);
	vec3  facing = (size > 0.0) ? normal / sqrt(size) : vec3(0.0, 0.0, 0.0);

	Color1 = vec4(facing * 0.5 + 0.5, 1.0);
}
