// lightTotal.psh.glsl: Adds one light into a total at each pixel it reaches, in two channels (red: lights baked into the walls; green: lights added per pixel), so each light can then take its share of the total.
// This is the GLSL (OpenGL 3.3 core) twin of avpx/shaders/hlsl/lightTotal.psh, which says the maths and the reasons. Compared by a script: every number other than 0 and 1 is in both files the same number of times (the 0s and 1s differ only where the GLSL conventions need them).
// Without it, neither could work out what share of the light one light has.
// Loaded by avpx/renderer/opengl/render_gl.cpp, which reads avpx/shaders/glsl/lightTotal.psh.glsl for the effect lightTotal (made in avpx/renderer/shared/render_start.cpp).
//
// WHAT DIFFERS FROM THE HLSL: see lightShapes.fxh.glsl for the places and the pictures. The HLSL's clip comes at the end here, after
// LightShape has worked out its slopes. Direct3D draws this with its alpha test off (pixel_lights.cpp, SetRectangleState), so the colour
// goes out as it is, with no AlphaTested.

#include "lightShapes.fxh"

// Color: the pixel's colour, as the pixel shader gives it.
out vec4 Color;

uniform vec4 ThisLight;    // register(c1): the light this pass is for: x y z, and one over its range
uniform vec4 ThisWeight;   // register(c2): x how bright, y its shape, z 0 for the mask's total, 1 for the total of lights added per pixel

// main: Adds one light into a total at each pixel it reaches, in two channels (red: lights baked into the walls; green: lights added per pixel), so each light can then take its share of the total.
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
