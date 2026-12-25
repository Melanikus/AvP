// lightSun.psh.glsl: The sun's light on every pixel: how squarely a surface faces it, whether its ray reached it (the shadow picture), and the open sky above it; on sky pixels it draws the sun's disc and what is round it. Shares sunPass.fxh with lightHole.psh.
// This is the GLSL (OpenGL 3.3 core) twin of avpx/shaders/hlsl/lightSun.psh, which says the maths and the reasons. Compared by a script: every number other than 0 and 1 is in both files the same number of times (the 0s and 1s differ only where the GLSL conventions need them).
// Without it, the level has no sun: no light, no shade and no disc.
// Loaded by avpx/renderer/opengl/render_gl.cpp, which reads avpx/shaders/glsl/lightSun.psh.glsl for the effect lightSun (made in avpx/renderer/shared/render_start.cpp).
// Written 2026-12-15 for the AvP port.
//
// lightSun.psh.glsl: the sun's light on every pixel of the screen, for the OpenGL 3.3 core renderer. It is
// avpx/shaders/hlsl/lightSun.psh (HLSL) line for line, and that file says what the pass works out and why: on a pixel of sky the star itself (its disc,
// the cells on its face, the glow, the halo) and all that is round it (sunPass.fxh, SkyRoundTheStar); on a pixel with a surface the sun's light
// there; and over both, the ring round the star and its mock suns (CrystalsHere), on a wall as much as the sky is open above it. (Modified
// 2026-12-15 for the AvP port: until then the sky got nothing added here, and a wall got the sun's light alone.)
//
// WHAT DIFFERS FROM THE HLSL: see lightShapes.fxh.glsl for the places and the pictures, and sunPass.fxh.glsl for its names. The HLSL's Colours
// (s2) is Tex2 and its Clouds (s5) Tex5, the game's own picture, read where the HLSL reads it (sunPass.fxh.glsl says why). Direct3D draws this
// pass with its alpha test off (pixel_lights.cpp, SetRectangleState), so the colour goes out as it is, alpha 0, with no AlphaTested.

#include "lightShapes.fxh"
#include "sunLook.fxh"
#include "sunPass.fxh"

// Color: the pixel's colour, as the pixel shader gives it.
out vec4 Color;

// THE EDGES OF THE DISC, worked out once a frame (sun_light.h, SunSums::DiscEdges). .x: how much a lattice spreads the light, 0 to 1. .y, .z:
// the cosines of the disc's outer and inner edges. .w: 1 / (1.0000001 - .y)
uniform vec4 DiscEdges;   // register(c21)

// THE STAR'S DISC (the HLSL says what each is)
const float kDiscBright = 2.0;
// kEdgeDimmer: How much dimmer a star's edge is than its middle, as a part of the middle's light (THE STAR IS A BALL, NOT A PLATE).
const float kEdgeDimmer = 0.6;
// kCellSize: THE CELLS ON A STAR'S FACE (added 2026-12-06: a sun this close looked like a nearby yellow planet). A star's skin boils: hot gas comes up in bright cells and sinks back down in the darker lanes between them. On our sun the cells are far too small to see from a world; on a giant star they are huge, a few across its whole face, and telescopes have seen them. Here they are the cloud picture read a second time, fixed to the star and not to the sky, moving across it as the banks drift: kCellSize is how fine they are on the sky, the same for every star, so a wide star shows many and a small one is smooth; kCellDeep is how far apart the brightest cell and the darkest lane are, as a part of the star's light. Fine, faint and quick (much, much smaller; a few pixels change a few reds or blues from afar; tiled a hundred times more): a shimmer on the face, not a pattern. That stars have cells is real; their size and depth here are picked for the look.
const float kCellSize   = 900.0;
// kCellDeep: how far apart the brightest cell and the darkest lane are on a star's face, as a part of the star's light.
const float kCellDeep   = 0.25;

// main: The sun's light on every pixel: how squarely a surface faces it, whether its ray reached it (the shadow picture), and the open sky above it; on sky pixels it draws the sun's disc and what is round it. Shares sunPass.fxh with lightHole.psh.
void main()
{
	vec2 screenPlace = ScreenPlace();
	vec4 place  = PlaceOnPicture(screenPlace);
	vec4 colour = Picture(Tex2, place);

	// which way this pixel looks, and how near the sun's own way that is
	vec3  ray    = normalize(PositionHere(screenPlace, 1.0));
	float toward = dot(ray, SunWay.xyz);
	float up     = dot(ray, SkyUp.xyz);

	// the ring round the star and its mock suns, on the sky and on the walls alike (sunPass.fxh)
	vec3 crystals = CrystalsHere(toward, up);

	// Nothing drawn here: the sky, and in it the sun itself
	if (colour.a < 0.5)
	{
		float diffuse = DiscEdges.x;
		// the disc dimmer toward its edge, and the cells on its face, from the clouds' picture
		float offMiddle    = clamp((1.0 - toward) * DiscEdges.w, 0.0, 1.0);
		float straightDown = sqrt(1.0 - offMiddle);
		vec3  offStar = ray - SunWay.xyz * toward;
		float cells   = textureLod(Tex5, vec2(dot(offStar, CloudEast.xyz), dot(offStar, CloudNorth.xyz)) * kCellSize + vec2(CloudEast.w, CloudNorth.w), 0.0).r * kCellDeep + (1.0 - 0.5 * kCellDeep);
		float disc    = cells * smoothstep(DiscEdges.y, DiscEdges.z, toward) * kDiscBright * (1.0 - kDiffuseDims * diffuse) * (1.0 - kEdgeDimmer + kEdgeDimmer * straightDown);

		// all that is round the star on the sky (sunPass.fxh)
		SkyRound sky = SkyRoundTheStar(ray, toward, up, diffuse, 1.0);

		Color = vec4(DiscColour.rgb * ((disc + sky.halo) * sky.steady + sky.jets) * sky.discSeen + crystals + GlowColour.rgb * sky.glow + sky.horizon + sky.haze + sky.bankLight + sky.rings + sky.sparkles + sky.across, 0.0);
		return;
	}

	// the sun on the surface drawn at this pixel, and how much open sky is above it (sunPass.fxh.glsl)
	float open;
	float sunHere = SunOnTheSurface(screenPlace, place, open);

	Color = vec4(colour.rgb * SunColour.rgb * sunHere + crystals * (open / 16.0), 0.0);
}
