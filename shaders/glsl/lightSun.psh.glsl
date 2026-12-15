// lightSun.psh.glsl: the sun's light on every pixel of the screen, for the OpenGL 3.3 core renderer. Written 2026-12-15 for the AvP port. It is
// shaders/lightSun.psh (HLSL) line for line for a pixel with a surface on it, and that file says what the pass works out and why.
//
// WHAT IS NOT HERE YET, held for now: on a pixel of sky the HLSL draws the star itself (its disc, the cells on its face, the glow, the halo) and all
// that is round it (sunPass.fxh, SkyRoundTheStar); and over the sky and the walls under the open sky alike, the ring round the star and its mock
// suns (CrystalsHere). Here a pixel of sky gets nothing added, and a wall gets the sun's light alone. sunPass.fxh.glsl says the same.
//
// WHAT DIFFERS FROM THE HLSL: see lightShapes.fxh.glsl for the places and the pictures, and sunPass.fxh.glsl for its names. Direct3D draws this
// pass with its alpha test off (pixel_lights.cpp, SetRectangleState), so the colour goes out as it is, alpha 0, with no AlphaTested.

#include "lightShapes.fxh"
#include "sunLook.fxh"
#include "sunPass.fxh"

out vec4 Color;

void main()
{
	vec2 screenPlace = ScreenPlace();
	vec4 place  = PlaceOnPicture(screenPlace);
	vec4 colour = Picture(Tex2, place);

	// Nothing drawn here: the sky. Its star and all round it are held (above), so nothing is added to it
	if (colour.a < 0.5)
	{
		Color = vec4(0.0, 0.0, 0.0, 0.0);
		return;
	}

	// the sun on the surface drawn at this pixel, and how much open sky is above it (sunPass.fxh.glsl)
	float open;
	float sunHere = SunOnTheSurface(screenPlace, place, open);

	Color = vec4(colour.rgb * SunColour.rgb * sunHere, 0.0);
}
