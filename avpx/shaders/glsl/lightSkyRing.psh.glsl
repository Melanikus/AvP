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

uniform vec4 RingShape;    // register(c40): .x its inner edge and .y its outer edge, in the planet's radii; .z how much it hides; .w the half: the far, or the near
uniform vec4 RingColour;   // register(c41): .rgb its colour; .w how bright, times the planet's own

// the frame as it was after the sun's pass, and whether there is such a copy
uniform sampler2D Tex6;   // FrameAfterSun, register(s6)
uniform vec4 FrameCopy;   // register(c21)

// what a ring gives seen from its unlit face, of what its lit face gives
const float kDarkFace = 0.35;
// the most a ring's edge is softened, in its planet's radii
const float kMostSoft = 0.05;

// Color: the pixel's colour, as the pixel shader gives it.
out vec4 Color;

void main()
{
	BodyHere here = FindTheBodyHere(ScreenPlace());
	vec3 look = here.ray;

	float w      = max(BodyWay.w, 0.0001);
	vec3  middle = BodyWay.xyz * sqrt(1.0 + 1.0 / (w * w));
	vec3  toEye  = -BodyWay.xyz;
	vec3  axis   = normalize(BodyAxis.x * BodyAcross.xyz + BodyAxis.y * BodyUp.xyz + BodyAxis.z * toEye);
	vec3  toStar = normalize(BodyLight.x * BodyAcross.xyz + BodyLight.y * BodyUp.xyz + BodyLight.z * toEye);

	float along   = dot(look, axis);
	float t       = dot(middle, axis) / ((abs(along) > 0.000001) ? along : 0.000001);
	vec3  onPlane = look * t;
	float across  = length(onPlane - middle);

	float edge   = min(max(fwidth(across), 0.0001), kMostSoft);
	float onRing = step(0.0, t) * smoothstep(RingShape.x - edge, RingShape.x + edge, across) * (1.0 - smoothstep(RingShape.y - edge, RingShape.y + edge, across));

	float nearHalf = step(t, dot(look, middle));
	float thisHalf = (RingShape.w > 0.5) ? nearHalf : 1.0 - nearHalf;

	float litFace  = (dot(axis, -look) * dot(axis, toStar) > 0.0) ? 1.0 : kDarkFace;
	vec3  toMiddle = middle - onPlane;
	float ahead    = dot(toMiddle, toStar);
	float shadowed = (ahead > 0.0 && dot(toMiddle, toMiddle) - ahead * ahead < 1.0) ? 1.0 : 0.0;
	float lit      = litFace * mix(1.0, BodyLight.w, shadowed);

	float cover = RingShape.z * onRing * thisHalf * here.shown;
	vec3  light = RingColour.rgb * (RingColour.w * BodyAcross.w) * lit * cover;

	float hidesDay = cover * (1.0 - BodyColour.w);
	float hides    = (FrameCopy.x > 0.5) ? cover : hidesDay;
	vec3  skyBack  = (hides - hidesDay) * Picture(Tex6, vec4(here.place.xy * ViewOnPicture.xy, 0.0, 0.0)).rgb;

	Color = vec4(light + skyBack, hides);
}
