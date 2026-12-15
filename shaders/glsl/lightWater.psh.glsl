// lightWater.psh.glsl: shaders/lightWater.psh in GLSL, AvPx's water LIT PER PIXEL, for the OpenGL renderer's own drawing of it (3dc/render_gl_water.cpp). Written 2026-12-15 for
// the AvP port. The HLSL file says the same maths and says why; this is it word for word, with the registers as names. WITHOUT THE SUN for now: the HLSL's WATER_WITH_THE_SUN part
// (lightWaterSun.psh) waits for the sun's pass on OpenGL.
//
// The water can be seen through, so it isn't in the surface pictures the light passes read, and it has no light baked into it as a wall has. So it is lit here, on its own, by a
// table of the lights that reach its tile (LightPlaces, LightColours, LightCount), each the same sum as on a wall (lightShapes.fxh LightShape), with its wet glint (ShineHere) on
// top. Nothing blocks a light on the water: no shadow falls on it (as on glass). Under the lights, the floor's baked light (vBase) lights the picture.
//
// lightShapes.fxh.glsl takes in the sampler Tex0 as the light passes' depth picture; here Tex0 is the water's own picture (the HLSL's Tex0, register s0), and its other
// samplers are never read.

#include "lightShapes.fxh"

in vec4 vDiffuse;     // alpha: stock's see-through
in vec2 vTexture0;
in vec3 vPlace;       // where this pixel is, in the light list's space
in vec3 vFacing;      // which way the water faces here
in vec3 vBase;        // the floor's baked light under this pixel, 0 to 1
in float vAbove;      // 1 when the eye is above the water, 0 when it is under it (not read without the sun)

out vec4 Color;

uniform vec4 Look;            // register(c5): how a light looks: x the part with no texture, y the power on dim tones, z its strength (3dc/pixel_look.h)
uniform vec4 LightPlaces[24];   // register(c30): each light: x y z, and one over its range
uniform vec4 LightColours[24];  // register(c54): each light: red green blue, times its brightness; and its shape (lightShapes.fxh kShape...)
uniform int LightCount;         // register(i0): how many

void main()
{
	vec4 picture = texture(Tex0, vTexture0);
	vec3 position = vPlace;

	// One long; never 0, as a way with no length can't be made one long. Seen from under the water it already faces down, toward the eye
	vec3 normal = vFacing / max(length(vFacing), 0.0001);

	vec3 lit = vec3(0.0, 0.0, 0.0);
	vec3 glint = vec3(0.0, 0.0, 0.0);

	for (int i = 0; i < LightCount; i++)
	{
		float mine = LightShape(LightPlaces[i], LightColours[i].w, position, normal);

		lit += mine * LightColours[i].rgb;
		glint += LightColours[i].rgb * mine * kShineStrength * ShineHere(LightPlaces[i].xyz - position, position, normal);
	}

	// As lightOne.psh gives a light on a wall: the picture lit, each colour stopping at full, with the look's power on dim tones; then the part with no texture (the glow), and
	// the look's strength
	vec3 shown = pow(max(clamp(lit, 0.0, 1.0), vec3(0.0001)), vec3(Look.y));
	vec3 game = (picture.rgb * shown + clamp(lit * Look.x, 0.0, 1.0)) * Look.z;

	// and under them the floor's baked light on the picture (0 where the level has none, as before it)
	vec3 base = picture.rgb * clamp(vBase, 0.0, 1.0);

	Color = AlphaTested(vec4(base + game + glint, picture.a * vDiffuse.a));
}
