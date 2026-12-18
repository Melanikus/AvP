// lightSkyHoleBody.psh.glsl: a black hole that is not the map's sun, on the sky, for the OpenGL 3.3 core renderer. Written 2026-12-15 for the
// AvP port. It is shaders/lightSkyHoleBody.psh (HLSL) line for line, and that file says what the pass draws and why, with every register of
// it: change a number there and here together.
//
// WHAT DIFFERS FROM THE HLSL, and why:
// - Pictures by register: FrameAfterSun (s6) is Tex6. OpenGL drew it, so it is read at the place the HLSL means (lightShapes.fxh.glsl,
//   Picture). The gas's picture (s7) is Tex7, in holeGas.fxh.glsl.
// - holeLook.fxh.glsl is taken in before holeGas.fxh.glsl: a file taken in can't take in another here (holeLook.fxh.glsl says why).
// - Direct3D draws this pass with its alpha test off (pixel_lights.cpp, SetRectangleState), so the colour goes out as it is, with no AlphaTested.

#include "lightShapes.fxh"
#include "skyBody.fxh"
#include "holeLook.fxh"
#include "holeGas.fxh"

uniform vec4 HoleHere;   // register(c16): .x how far its gas has turned, 0 to under 1. .y its disc's tilt, its rise for one unit across. .z how
                         // many times its colour its disc is drawn, less 1. .w its shadow's radius as a share of the angle of its drawn half-width

const float kGlowEnd  = 7.5;
const float kDayHides = 1.0;

// the frame as it was after the sun's pass, and whether there is such a copy
uniform sampler2D Tex6;   // FrameAfterSun, register(s6)
uniform vec4 FrameCopy;   // register(c21)

out vec4 Color;

void main()
{
	BodyHere here = FindTheBodyHere(ScreenPlace());

	// this pixel's place from the hole's middle, in shadow radii, across and up, with the disc's tilt in it
	float shadowOnCard = tan(atan(BodyWay.w) * max(HoleHere.w, 0.01));
	vec2  onHole = -here.onDisc * (BodyWay.w / max(shadowOnCard, 0.0001));
	onHole.y += HoleHere.y * onHole.x;

	HoleLook hole  = HoleLookAt(onHole, here.toward, HoleHere.x, HoleHere.z);
	float    fade  = 1.0 - smoothstep(kGasTo, kGlowEnd, length(onHole));
	vec3     light = BodyColour.rgb * BodyAcross.w * HoleGasColour(hole.onDisc) * (hole.disc * fade);

	// what the shadow hides, as a body hides (lightSkyBody.psh)
	float hideStar = here.hideStar * hole.inShadow;
	float hidesDay = max(hole.inShadow * (1.0 - kDayHides * BodyColour.w), hideStar);
	float hides    = (FrameCopy.x > 0.5) ? max(hole.inShadow, hideStar) : hidesDay;
	vec3  skyBack  = (hides - hidesDay) * Picture(Tex6, vec4(here.place.xy * ViewOnPicture.xy, 0.0, 0.0)).rgb;

	// the blend: what it gives, plus what is there times one less its alpha
	Color = vec4((light + skyBack) * here.shown, hides * here.shown);
}
