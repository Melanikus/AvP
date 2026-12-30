// lightSkyRing.psh.glsl: Draws one half of a planet's ring on the sky (a proof): its far half before the planet's own pass and its near half after, lit by the planet's star, with the planet's shadow on it.
// This is the GLSL (OpenGL 3.3 core) twin of avpx/shaders/hlsl/lightSkyRing.psh, which says the maths and the reasons.
// Without it, OpenGL draws no ring.
// Loaded by avpx/renderer/opengl/render_gl.cpp, which reads avpx/shaders/glsl/lightSkyRing.psh.glsl for the effect lightSkyRing (made in avpx/renderer/shared/render_start.cpp).
// Written 2026-12-29 for the AvP port.
//
// WHAT DIFFERS FROM THE HLSL, and why:
// - The HLSL's static const numbers are GLSL's const, its float2/3/4 are vec2/3/4, and its lerp is mix.
// - Pictures by register: FrameAfterSun (s6) is Tex6, read at the place the HLSL means (lightShapes.fxh.glsl, Picture).
// - Direct3D draws this pass with its alpha test off (pixel_lights.cpp, SetRectangleState), so the colour goes out as it is, with no AlphaTested.

#include "lightShapes.fxh"
#include "skyBody.fxh"

uniform vec4 RingShape;    // register(c40): .x its inner edge and .y its outer edge, in the planet's radii; .w the half: the far, or the near
uniform vec4 RingFine;     // register(c41): .x how strong its fine ringlets are; .w how bright it is, times the planet's own
uniform vec4 RingBands[17];   // register(c42)
uniform vec4 RingStarts[5];   // register(c59)
uniform vec4 RingWaves[2];   // register(c64)
uniform vec4 RingAxis;   // register(c66)

// the frame as it was after the sun's pass, and whether there is such a copy
uniform sampler2D Tex6;   // FrameAfterSun, register(s6)
uniform vec4 FrameCopy;   // register(c21)

// what a ring gives seen from its unlit face, of what its lit face gives
const float kDarkFace = 0.6;
// the bands' and the shadow's numbers (the HLSL says each)
const float kLeastReach = 0.012, kMostReach = 0.5;
const float kFirstWave = 9.0, kFiner = 1.73;
const float kTurn = 6.2831853;
const float kShadowSoft = 0.03;

// Color: the pixel's colour, as the pixel shader gives it.
out vec4 Color;

void main()
{
	BodyHere here = FindTheBodyHere(ScreenPlace());
	vec3 look = here.ray;

	float w      = max(BodyWay.w, 0.0001);
	vec3  middle = BodyWay.xyz * sqrt(1.0 + 1.0 / (w * w));
	vec3  toEye  = -BodyWay.xyz;
	vec3  axis   = normalize(RingAxis.x * BodyAcross.xyz + RingAxis.y * BodyUp.xyz + RingAxis.z * toEye);
	vec3  toStar = normalize(BodyLight.x * BodyAcross.xyz + BodyLight.y * BodyUp.xyz + BodyLight.z * toEye);

	float along   = dot(look, axis);
	float t       = dot(middle, axis) / ((abs(along) > 0.000001) ? along : 0.000001);
	vec3  onPlane = look * t;
	float across  = length(onPlane - middle);

	// how far out on the ring that is, the width of it the pixel covers, and the mean of the bands over that width (ITS BANDS, above)
	float  wide  = max(RingShape.y - RingShape.x, 0.0001);
	float  at    = (across - RingShape.x) / wide;
	float  reach = clamp(fwidth(across) / wide, kLeastReach, kMostReach);
	float  low   = at - 0.5 * reach;
	float  high  = at + 0.5 * reach;
	float  dense = 0.0;
	vec3 dust  = vec3(0.0, 0.0, 0.0);

	for (int band = 0; band < 17; band++)
	{
		int   next  = band + 1;
		float from  = RingStarts[band / 4][band % 4];
		float to    = min(RingStarts[next / 4][next % 4], 1.0);
		float share = max(min(high, to) - max(low, from), 0.0) / reach * RingBands[band].a;

		dense += share;
		dust  += share * RingBands[band].rgb;
	}

	// the ringlets thicken and thin what is there
	float fine = 0.0;
	float wave = kFirstWave;

	for (int ripple = 0; ripple < 6; ripple++)
	{
		float stands = (ripple < 4) ? RingWaves[0][min(ripple, 3)] : RingWaves[1][max(ripple - 4, 0)];

		fine += sin((at * wave + stands) * kTurn) * (1.0 - smoothstep(0.25, 0.5, wave * reach));
		wave *= kFiner;
	}

	float thicker = max(1.0 + RingFine.x * fine * 0.5, 0.0);
	float onRing  = step(0.0, t) * min(dense * thicker, 1.0);
	vec3 dustColour = dust / max(dense, 0.0001);

	float nearHalf = step(t, dot(look, middle));
	float thisHalf = (RingShape.w > 0.5) ? nearHalf : 1.0 - nearHalf;

	float litFace  = (dot(axis, -look) * dot(axis, toStar) > 0.0) ? 1.0 : kDarkFace;
	vec3  toMiddle = middle - onPlane;
	float ahead    = dot(toMiddle, toStar);
	float miss     = sqrt(max(dot(toMiddle, toMiddle) - ahead * ahead, 0.0));
	float soft     = clamp(fwidth(miss), kShadowSoft, 0.25);
	float shadowed = step(0.0, ahead) * (1.0 - smoothstep(1.0 - soft, 1.0 + soft, miss));
	float lit      = litFace * mix(1.0, BodyLight.w, shadowed);

	float cover = onRing * thisHalf * here.shown;
	vec3  light = dustColour * (RingFine.w * BodyAcross.w) * lit * cover;

	float hidesDay = cover * (1.0 - BodyColour.w);
	float hides    = (FrameCopy.x > 0.5) ? cover : hidesDay;
	vec3  skyBack  = (hides - hidesDay) * Picture(Tex6, vec4(here.place.xy * ViewOnPicture.xy, 0.0, 0.0)).rgb;

	Color = vec4(light + skyBack, hides);
}
