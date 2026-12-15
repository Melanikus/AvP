// lightTotal.psh.glsl: how much of one light reaches each pixel, added into the total, for the OpenGL 3.3 core renderer. Written
// 2026-12-15 for the AvP port. It is shaders/lightTotal.psh (HLSL) line for line, and that file says what it does.
//
// WHAT DIFFERS FROM THE HLSL: see lightShapes.fxh.glsl for the places and the pictures. The HLSL's clip comes at the end here, after
// LightShape has worked out its slopes. Direct3D draws this with its alpha test off (pixel_lights.cpp, SetRectangleState), so the colour
// goes out as it is, with no AlphaTested.

#include "lightShapes.fxh"

out vec4 Color;

uniform vec4 ThisLight;    // register(c1): the light this pass is for: x y z, and one over its range
uniform vec4 ThisWeight;   // register(c2): x how bright, y its shape, z 0 for the mask's total, 1 for the total of lights added per pixel

void main()
{
	vec2 screenPlace = ScreenPlace();
	vec4 place = PlaceOnPicture(screenPlace);
	float surfaceHere = Picture(Tex2, place).a;

	vec3  position = PositionHere(screenPlace, Picture(Tex0, place).r);
	vec3  normal   = NormalHere(place);
	float amount   = ThisWeight.x * LightShape(ThisLight, ThisWeight.y, position, normal);

	if (surfaceHere < 0.5)
	{
		discard;
	}

	Color = vec4(amount * (1.0 - ThisWeight.z), amount * ThisWeight.z, 0.0, 1.0);
}
