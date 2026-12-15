// lightLampShine.psh.glsl: the wet glint of the marine's painted shoulder lamp, for the OpenGL 3.3 core renderer. Written 2026-12-15 for
// the AvP port. It is shaders/lightLampShine.psh (HLSL) line for line, and that file says what every number does.
//
// WHAT DIFFERS FROM THE HLSL: see lightShapes.fxh.glsl for the places and the pictures. The HLSL's clip comes at the end. Direct3D draws
// this with its alpha test off (pixel_lights.cpp, SetRectangleState), so the colour goes out as it is, alpha 0, with no AlphaTested.

#include "lightShapes.fxh"

out vec4 Color;

uniform vec4 Lamp;        // register(c1): .x how strong now, .w how wide the screen is for its height
uniform vec4 Swing;       // register(c2): .xy how far the lamp's aim is from the middle of the screen
uniform vec4 Spot;        // register(c3): .x how far the spot reaches, .z how strong, .w one over its half-distance
uniform vec4 LampPlace;   // register(c4): .xyz where the lamp is

const vec2 kAim = vec2(0.50, 0.50);
const vec3 kLampGlint = vec3(1.0, 0.92, 0.78);
const float kGlintEdge = 0.6;

void main()
{
	vec2 screenPlace = ScreenPlace();
	vec4 place = PlaceOnPicture(screenPlace);
	float surfaceHere = Picture(Tex2, place).a;

	float howFar   = Picture(Tex0, place).r;
	vec3  position = PositionHere(screenPlace, howFar);
	vec3  normal   = NormalHere(place);

	vec2  wide    = vec2(Lamp.w, 1.0);
	float fromAim = distance(place.xy * wide, (kAim + Swing.xy) * wide);
	float inSpot  = smoothstep(0.0, 1.0, clamp((Spot.x - fromAim) / (Spot.x * kGlintEdge), 0.0, 1.0));

	float away  = howFar * Spot.w;
	float shine = ShineHere(LampPlace.xyz - position, position, normal);

	if (surfaceHere < 0.5)
	{
		discard;
	}

	Color = vec4(kLampGlint * shine * kShineStrength * inSpot * Lamp.x * Spot.z / (1.0 + away * away), 0.0);
}
