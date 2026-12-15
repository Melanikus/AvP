// lightShare.psh.glsl: one light's share of all the light on each pixel it can't reach, added into the shadow mask, for the OpenGL 3.3 core
// renderer. Written 2026-12-15 for the AvP port. It is shaders/lightShare.psh (HLSL) line for line, and that file says what it does.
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

out vec4 Color;

uniform sampler2D Tex3;    // Totals, register(s3): all the lights at each pixel, added up by lightTotal.psh
uniform vec4 ThisLight;    // register(c1): the light this pass is for: x y z, and one over its range
uniform vec4 ThisWeight;   // register(c2): x how bright it is, y its shape, z how much of its share to take, 1 for an ordinary shadow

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
