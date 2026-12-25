// lightHole.psh.glsl: The sun's light when the star is a black hole: the hole's shadow, gas and glow in the star's place, the sky bent round it, the gas covering what is behind it.
// This is the GLSL (OpenGL 3.3 core) twin of avpx/shaders/hlsl/lightHole.psh, which says the maths and the reasons. Compared by a script: every number other than 0 and 1 is in both files the same number of times (the 0s and 1s differ only where the GLSL conventions need them).
// Without it, a black hole in the sun's place would be an ordinary sun.
// Loaded by avpx/renderer/opengl/render_gl.cpp, which reads avpx/shaders/glsl/lightHole.psh.glsl for the effect lightHole (made in avpx/renderer/shared/render_start.cpp).
// Written 2026-12-15 for the AvP port.
//
// HOW IT IS DRAWN (light_passes.cpp, LightPasses_AddSun, as pixel_lights.cpp's PixelLights_AddSun asks Direct3D 9): in place of lightSun.psh,
// with the same numbers and pictures, and c20 Hole; the clouds' picture on stage 5, the copy of the frame on 6 and the gas's picture on 7;
// what it gives put in place of the frame as far as its alpha says (one, and one less the alpha), red, green and blue only. Direct3D draws it
// with its alpha test off, so the colour goes out as it is, with no AlphaTested.
//
// WHAT DIFFERS FROM THE HLSL: see lightShapes.fxh.glsl for the places and the pictures, sunPass.fxh.glsl for its names, holeLook.fxh.glsl for
// why it is taken in before holeGas.fxh.glsl, and lightBend.fxh.glsl for the copy of the frame. The HLSL's Colours (s2) is Tex2.

#include "lightShapes.fxh"
#include "sunLook.fxh"
#include "sunPass.fxh"
#include "lightBend.fxh"
#include "holeLook.fxh"
#include "holeGas.fxh"

// Color: the pixel's colour, as the pixel shader gives it.
out vec4 Color;

// kHoleShadow: how wide the shadow is, as times the disc a star of this width would have; picked for the look (the hole's own look and numbers are in holeLook.fxh.glsl).
const float kHoleShadow = 2.20;
// kGasThick: how much the gas hides what is behind it, at its densest (THE GAS COVERS).
const float kGasThick   = 1.5;

uniform vec4 Hole;   // register(c20): .x how far the gas has turned, 0 to 1. .y the disc's tilt, its rise for one unit across. .z how much brighter it is drawn at night. .w how strongly the sky is bent

// main: The sun's light when the star is a black hole: the hole's shadow, gas and glow in the star's place, the sky bent round it, the gas covering what is behind it.
void main()
{
	vec2 screenPlace = ScreenPlace();
	vec4 place  = PlaceOnPicture(screenPlace);
	vec4 colour = Picture(Tex2, place);

	// which way this pixel looks, and how near the sun's own way that is
	vec3  ray    = normalize(PositionHere(screenPlace, 1.0));
	float toward = dot(ray, SunWay.xyz);
	float up     = dot(ray, SkyUp.xyz);

	// NO RING OR MOCK SUNS ROUND A BLACK HOLE (the HLSL says why)
	vec3 crystals = vec3(0.0, 0.0, 0.0);

	// Nothing drawn here: the sky, and in it the hole
	if (colour.a < 0.5)
	{
		float diffuse = clamp(Lattice.x * kDiffuseByThick, 0.0, 1.0);
		// THE BLACK HOLE: this pixel's place from the hole's middle, in times the shadow's radius, across and up the sky
		vec3 holeX;
		vec3 holeY;
		HoleAxes(SunWay.xyz, SkyUp.xyz, CloudEast.xyz, holeX, holeY);
		float shadowWide = max(radians(kDiscInsideDegrees * DiscColour.w) * kHoleShadow, 0.0001);
		vec2  onHole = vec2(dot(ray, holeX), dot(ray, holeY)) / shadowWide;
		onHole.y += Hole.y * onHole.x;
		// the hole's own look here (holeLook.fxh), brighter at night by Hole.z
		HoleLook hole = HoleLookAt(onHole, toward, Hole.x, Hole.z);
		float inShadow = hole.inShadow;
		float gas      = hole.gas;

		// all that is round the star on the sky; no glow comes out of the shadow (sunPass.fxh)
		SkyRound sky = SkyRoundTheStar(ray, toward, up, diffuse, 1.0 - inShadow);

		// the sky behind the hole, bent round it (lightBend.fxh); its alpha is how much of the sky already drawn this pixel hides
		vec3 bentRay;
		vec4 bentSky = SkyBentByHole(ray, toward, holeX, holeY, shadowWide, Hole.y, Hole.w, inShadow, bentRay);

		// THE GAS COVERS WHAT IS BEHIND IT, by how dense it is (the HLSL says how)
		float covers = 1.0 - exp(-kGasThick * clamp(gas, 0.0, 1.0));

		// a hole has no jets and no point halo here
		Color = vec4(DiscColour.rgb * HoleGasColour(hole.onDisc) * (hole.disc * sky.discSeen) + (crystals + GlowColour.rgb * sky.glow + sky.horizon + sky.haze + sky.bankLight) * (1.0 - 0.9 * inShadow) + bentSky.rgb * (1.0 - covers), 1.0 - (1.0 - bentSky.a) * (1.0 - covers));
		return;
	}

	// the sun on the surface drawn at this pixel (sunPass.fxh.glsl)
	float open;
	float sunHere = SunOnTheSurface(screenPlace, place, open);

	// a black hole lights nothing, so no ring of light reaches the ground either
	Color = vec4(colour.rgb * SunColour.rgb * sunHere, 0.0);
}
