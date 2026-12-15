// lightOne.psh.glsl: one light added per pixel, its share of the total, softened where it is blocked, for the OpenGL 3.3 core renderer.
// Written 2026-12-15 for the AvP port. It is shaders/lightOne.psh (HLSL) line for line, and that file says what every number does.
//
// WHAT DIFFERS FROM THE HLSL: see lightShapes.fxh.glsl for the places and the pictures. Pictures by register: the HLSL's Totals (s3) and
// Mask (s4) are Tex3 and Tex4. "distance" and "all" are GLSL's own functions, so the HLSL's distance is howFar here and its all is
// allLight. The HLSL's clip comes at the end, after LightShape has worked out its slopes. Direct3D draws this with its alpha test off
// (pixel_lights.cpp, SetRectangleState), so the colour goes out as it is, alpha 0, with no AlphaTested.

#include "lightShapes.fxh"

out vec4 Color;

uniform sampler2D Tex3;   // Totals, register(s3): from lightTotal.psh
uniform sampler2D Tex4;   // Mask, register(s4): where this light is blocked, 0 to 1

uniform vec4 Light;    // register(c1): this light: x y z, and one over its range
uniform vec4 Colour;   // register(c2): its colour in x y z
uniform vec4 Soft;     // register(c3): x how wide the soft edge is, in pixels, up close; y how far away it stays that wide
uniform vec4 Look;     // register(c5): how a lamp's light looks (3dc/pixel_look.h)
uniform vec4 Mine;     // register(c4): x how bright; y 0 for a flare, 1 for any other; z 1 for the marine's shoulder lamp

const vec2 kPlaces[12] = vec2[12](
	vec2(-0.326, -0.406), vec2(-0.840, -0.074), vec2(-0.696,  0.457), vec2(-0.203,  0.621),
	vec2( 0.962, -0.195), vec2( 0.473, -0.480), vec2( 0.519,  0.767), vec2( 0.185, -0.893),
	vec2( 0.507,  0.064), vec2( 0.896,  0.412), vec2(-0.322, -0.933), vec2(-0.792, -0.598));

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
