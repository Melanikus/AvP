// lightHole.psh.glsl: the sun's light when the star is a black hole, for the OpenGL 3.3 core renderer. Written 2026-12-15 for the AvP port.
// It is shaders/lightHole.psh (HLSL) line for line, and that file says what the pass works out and why; holeLook.fxh says the hole's own
// look, lightBend.fxh the sky bent round it, and sunPass.fxh all the two sun passes share.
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

out vec4 Color;

const float kHoleShadow = 2.20;
const float kGasThick   = 1.5;

uniform vec4 Hole;   // register(c20): .x how far the gas has turned, 0 to 1. .y the disc's tilt, its rise for one unit across. .z how much brighter it is drawn at night. .w how strongly the sky is bent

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
