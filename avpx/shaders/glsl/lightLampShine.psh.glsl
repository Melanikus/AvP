// lightLampShine.psh.glsl: The wet glint where the marine's shoulder lamp lands, worked from the way each pixel faces, only inside the spot.
// This is the GLSL (OpenGL 3.3 core) twin of avpx/shaders/hlsl/lightLampShine.psh, which says the maths and the reasons. Compared by a script: every number other than 0 and 1 is in both files the same number of times (the 0s and 1s differ only where the GLSL conventions need them).
// Without it, the marine's shoulder lamp would have no wet glint on what it lights.
// Loaded by avpx/renderer/opengl/render_gl.cpp, which reads avpx/shaders/glsl/lightLampShine.psh.glsl for the effect lightLampShine (made in avpx/renderer/shared/render_start.cpp).
//
// WHAT DIFFERS FROM THE HLSL: see lightShapes.fxh.glsl for the places and the pictures. The HLSL's clip comes at the end. Direct3D draws
// this with its alpha test off (pixel_lights.cpp, SetRectangleState), so the colour goes out as it is, alpha 0, with no AlphaTested.

#include "lightShapes.fxh"

// Color: the pixel's colour, as the pixel shader gives it.
out vec4 Color;

uniform vec4 Lamp;        // register(c1): .x how strong now, .w how wide the screen is for its height
uniform vec4 Swing;       // register(c2): .xy how far the lamp's aim is from the middle of the screen
uniform vec4 Spot;        // register(c3): .x how far the spot reaches, .z how strong, .w one over its half-distance
uniform vec4 LampPlace;   // register(c4): .xyz where the lamp is

// kAim: Where the spot's aimed, and its colour. These match avpx/shaders/hlsl/shoulderLamp.psh, which is full, and that's why this is a shader of its own. the middle of the screen, as a place from 0 to 1 across and down.
const vec2 kAim = vec2(0.50, 0.50);
// kLampGlint: the glint's colour: red, green, blue.
const vec3 kLampGlint = vec3(1.0, 0.92, 0.78);
// kGlintEdge: how much of the way in from its edge the glint takes to reach its full strength. Soft, so that it has no edge of its own.
const float kGlintEdge = 0.6;

// main: The wet glint where the marine's shoulder lamp lands. The painted lamp isn't a light: it's drawn over the finished picture, so no other pass knows about it. This works out the glint from the way each pixel faces, as the lights do, so it slides over the bumps as the marine moves, and only inside the spot. Nothing blocks it, because a painted lamp has no shadows. How it looks is at the top of lightShapes.fxh. main: gives the glint's light at this pixel (0 where no surface is drawn, or outside the spot), alpha 0, to be added over the frame.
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
