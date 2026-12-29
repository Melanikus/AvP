// lightOne.psh.glsl: One light's share of a pixel's light, with its soft shadow and glint, for the lights lit per pixel.
// This is the GLSL (OpenGL 3.3 core) twin of avpx/shaders/hlsl/lightOne.psh, which says the maths and the reasons. Compared by a script: every number other than 0 and 1 is in both files the same number of times (the 0s and 1s differ only where the GLSL conventions need them).
// Without it, the lights chosen to be lit per pixel would give no light at all, and a shadow could not be told from lit ground.
// Loaded by avpx/renderer/opengl/render_gl.cpp, which reads avpx/shaders/glsl/lightOne.psh.glsl for the effect lightOne (made in avpx/renderer/shared/render_start.cpp).
// Written 2026-12-15 for the AvP port.
//
// WHAT DIFFERS FROM THE HLSL: see lightShapes.fxh.glsl for the places and the pictures. Pictures by register: the HLSL's Totals (s3) and
// Mask (s4) are Tex3 and Tex4. "distance" and "all" are GLSL's own functions, so the HLSL's distance is howFar here and its all is
// allLight. The HLSL's clip comes at the end, after LightShape has worked out its slopes. Direct3D draws this with its alpha test off
// (pixel_lights.cpp, SetRectangleState), so the colour goes out as it is, alpha 0, with no AlphaTested.

#include "lightShapes.fxh"

// Color: the pixel's colour, as the pixel shader gives it.
out vec4 Color;

uniform sampler2D Tex3;   // Totals, register(s3): from lightTotal.psh
uniform sampler2D Tex4;   // Mask, register(s4): where this light is blocked, 0 to 1

uniform vec4 Light;    // register(c1): this light: x y z, and one over its range
uniform vec4 Colour;   // register(c2): its colour in x y z
uniform vec4 Soft;     // register(c3): x how wide the soft edge is, in pixels, up close; y how far away it stays that wide
uniform vec4 Look;     // register(c5): how a lamp's light looks (avpx/renderer/shared/pixel_look.h)
uniform vec4 Mine;     // register(c4): x how bright; y 0 for a flare, 1 for any other; z 1 for the marine's shoulder lamp

// kPlaces: where to look around a pixel, in pixels times the soft edge's width (Soft.x): twelve places spread over a disc of radius 1 (not all on its edge).
const vec2 kPlaces[12] = vec2[12](
	vec2(-0.326, -0.406), vec2(-0.840, -0.074), vec2(-0.696,  0.457), vec2(-0.203,  0.621),
	vec2( 0.962, -0.195), vec2( 0.473, -0.480), vec2( 0.519,  0.767), vec2( 0.185, -0.893),
	vec2( 0.507,  0.064), vec2( 0.896,  0.412), vec2(-0.322, -0.933), vec2(-0.792, -0.598));

// BlockedHere: how much of this light is blocked here, 0 to 1, softened by averaging the mask around the pixel. A neighbour on a different surface is left out, so a shadow doesn't bleed from a wall onto something in front of it. Takes the pixel's place on the pictures and its depth.
float BlockedHere(vec2 place, float here)
{
	float wide  = Soft.x * min(1.0, Soft.y / max(here, 1.0));
	float total = Picture(Tex4, vec4(place, 0.0, 0.0)).r;
	float count = 1.0;

	for (int i = 0; i < 12; i++)
	{
		vec2  near  = place + kPlaces[i] * Screen.xy * wide;
		float there = Picture(Tex0, vec4(near, 0.0, 0.0)).r;
		float same  = clamp(1.0 - abs(there - here) / (here * 0.04 + 30.0), 0.0, 1.0);

		total += same * Picture(Tex4, vec4(near, 0.0, 0.0)).r;
		count += same;
	}

	return total / count;
}

// main: One light's share of a pixel's light, with its soft shadow and glint, for the lights lit per pixel.
void main()
{
	vec2 screenPlace = ScreenPlace();
	vec4 place   = PlaceOnPicture(screenPlace);
	vec4 surface = Picture(Tex2, place);

	float howFar   = Picture(Tex0, place).r;
	vec3  position = PositionHere(screenPlace, howFar);
	vec3  normal   = NormalHere(place);
	float allLight = Picture(Tex3, place).g;
	float mine     = Mine.x * LightShape(Light, (Mine.z > 0.5) ? kShapeCone : mix(kShapeFlare, kShapeGame, Mine.y), position, normal);
	float share    = (allLight > 0.0001) ? clamp(mine / allLight, 0.0, 1.0) : 0.0;

	float open = clamp(1.0 - BlockedHere(place.xy, howFar), 0.0, 1.0);
	share *= open;

	vec3 glint = Colour.rgb * mine * open * kShineStrength * ShineHere(Light.xyz - position, position, normal);
	vec3 lit   = allLight * Colour.rgb;
	vec3 flare = surface.rgb * Colour.rgb * clamp(allLight, 0.0, 1.0);
	vec3 shown = pow(max(clamp(lit, 0.0, 1.0), 0.0001), vec3(mix(Look.y, 1.0, Mine.z)));
	vec3 game  = (surface.rgb * shown + clamp(lit * Look.x, 0.0, 1.0) * (1.0 - Mine.z)) * mix(Look.z, 1.0, Mine.z);

	if (surface.a < 0.5)
	{
		discard;
	}

	Color = vec4(mix(flare, game, Mine.y) * share + glint, 0.0);
}
