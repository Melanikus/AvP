// lightShare.psh.glsl: One light's share of all the light on a pixel, written in grey so the mask holds the part of each pixel's light that is blocked.
// This is the GLSL (OpenGL 3.3 core) twin of avpx/shaders/hlsl/lightShare.psh, which says the maths and the reasons. Compared by a script: every number other than 0 and 1 is in both files the same number of times (the 0s and 1s differ only where the GLSL conventions need them).
// Without it, a blocked light would take away all or none of a pixel's light, and a pixel lit by two lights could not keep exactly the second.
// Loaded by avpx/renderer/opengl/render_gl.cpp, which reads avpx/shaders/glsl/lightShare.psh.glsl for the effect lightShare (made in avpx/renderer/shared/render_start.cpp).
// Written 2026-12-15 for the AvP port.
//
// WHAT DIFFERS FROM THE HLSL, and why:
// - The places and the pictures: see lightShapes.fxh.glsl, which this takes in as the HLSL takes in lightShapes.fxh.
// - The HLSL's clip comes after LightShape here, as in lightTotal.psh.glsl: LightShape works out the slopes from one pixel to the next (dFdx,
//   dFdy), and OpenGL leaves them undefined beside a pixel already thrown away. The clip throws away the same pixels as the HLSL's.
// - Names. "all" is a function of GLSL's own, so the HLSL's all is everything here.
// - Direct3D draws this with its alpha test off (pixel_lights.cpp, SetRectangleState), so the colour goes out as it is, with no AlphaTested.
//   Its alpha is always 1.
//
// THE GAME'S NUMBERS for this file's uniforms, with those of lightShapes.fxh.glsl, sorted by name (THE RULES FOR A GLSL FILE, render_gl.cpp):
// 0 LampAim, 1 LampCone, 2 LampFall, 3 Screen, 4 Tex0, 5 Tex1, 6 Tex2, 7 Tex3, 8 ThisLight, 9 ThisWeight, 10 ViewOnPicture.

#include "lightShapes.fxh"

// Color: the pixel's colour, as the pixel shader gives it.
out vec4 Color;

uniform sampler2D Tex3;    // Totals, register(s3): all the lights at each pixel, added up by lightTotal.psh
uniform vec4 ThisLight;    // register(c1): the light this pass is for: x y z, and one over its range
uniform vec4 ThisWeight;   // register(c2): x how bright it is, y its shape, z how much of its share to take, 1 for an ordinary shadow

// main: One light's share of all the light on a pixel, written in grey so the mask holds the part of each pixel's light that is blocked.
void main()
{
	vec2 screenPlace = ScreenPlace();
	vec4 place = PlaceOnPicture(screenPlace);
	float surfaceHere = Picture(Tex2, place).a;

	vec3  position   = PositionHere(screenPlace, Picture(Tex0, place).r);
	vec3  normal     = NormalHere(place);
	float everything = Picture(Tex3, place).r;
	float mine       = ThisWeight.x * LightShape(ThisLight, ThisWeight.y, position, normal);
	float share      = (everything > 0.0001) ? clamp(mine / everything, 0.0, 1.0) : 0.0;

	// the HLSL's clip(alpha - 0.5): no surface here
	if (surfaceHere < 0.5)
	{
		discard;
	}

	share *= ThisWeight.z;

	Color = vec4(share, share, share, 1.0);
}
