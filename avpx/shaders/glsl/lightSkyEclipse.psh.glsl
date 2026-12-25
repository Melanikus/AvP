// lightSkyEclipse.psh.glsl: Draws an eclipse's look (corona, chromosphere, diamond ring, glare) for the body covering the sun most, and the sky seen on the face of any body that is in front of the sun's disc; added over the frame straight after that body's own pass.
// This is the GLSL (OpenGL 3.3 core) twin of avpx/shaders/hlsl/lightSkyEclipse.psh, which says the maths and the reasons. Compared by a script: every number other than 0 and 1 is in both files the same number of times (the 0s and 1s differ only where the GLSL conventions need them).
// Without it, an eclipse would be a black disc on the sun with nothing round it, and a body in front of the sun would show the sun's disc through its face.
// Loaded by avpx/renderer/opengl/render_gl.cpp, which reads avpx/shaders/glsl/lightSkyEclipse.psh.glsl for the effect lightSkyEclipse (made in avpx/renderer/shared/render_start.cpp).
//
// WHAT DIFFERS FROM THE HLSL, and why:
// - Pictures by register: Colours (s2) is Tex2 (lightShapes.fxh.glsl), FrameAfterSun (s6) Tex6. Both were drawn by OpenGL, so both are read
//   at the place the HLSL means (lightShapes.fxh.glsl, Picture).
// - fmod is GLSL's mod (both numbers here are never under 0, where the two agree), atan2(y, x) is atan(y, x), lerp is mix, frac is fract.
// - Direct3D draws this pass with its alpha test off (pixel_lights.cpp, SetRectangleState), so the colour goes out as it is, with no AlphaTested.

#include "lightShapes.fxh"
#include "skyBody.fxh"

// THE ECLIPSE'S LOOK: c19 and c20, for the body covering the sun most; all 0 for any other
uniform vec4 Eclipse;     // register(c19): .x the corona's strength; .y the diamond ring's; .z the sun's drawn radius on the card; .w its cover
uniform vec4 SunColour;   // register(c20): .rgb the sun's own colour, 0 to 1
// THE FRAME UNDER THE BODY
uniform sampler2D Tex6;   // FrameAfterSun, register(s6)
uniform vec4 FrameCopy;   // register(c21)

// kCoronaBright: THE ECLIPSE'S LOOK (2026-12-08, after pictures of real eclipses, which show an aura hitting the eye and the air). Only on the per-pixel lighting (this pass is never drawn on the classic Gouraud look). Its numbers are picked for the look. THE CORONA: at totality, a pale halo of streamers round the star, falling to a tenth by about kCoronaFall of its radius (longer along a streamer), much dimmer than the star, pearly white, with a little more light hugging the disc (kCoronaHug, gone a fifth of its radius out: brighter at the last moment). The sun's real corona is seen so; A RED GIANT'S OWN CORONA IS WEAK, and this one is drawn FOR THE LOOK. Its streamers are soft and uneven, not petals (bright, but not hard-edged): their lengths from a noise round the star (CoronaNoise), three sizes of it added, their brightness changed only a little by it. THE CORONA'S SHADE: it is centred on the star, and shows only outside the body in front's own drawn disc, so as the star slides behind, the side where its edge is nearest the body's edge shows brighter and the far side dimmer, and that crosses over as it passes. THE CHROMOSPHERE (kept on purpose): a thin red ring kChromoWide of the star's radius just outside its disc, with the corona and under the same shade, so it shows at the body's edge near the start and end of totality, as a real star's does. THE GLARE (the aura of a real eclipse): what is left of the disc glares, as the clear sun's glow does: a soft light round the middle of the crescent (it moves from the sun's middle out toward its edge, away from the body's middle, as the cover grows), as strong as the share of the disc showing, fading in as the sun pass's own glow fades out (EclipseSums::GlowKept). It is in the eye and the air, so nothing in front hides it. THE DIAMOND RING: as the cover reaches the whole disc and as it leaves it, the last point of the disc's edge flares, about a second each way at the eclipse test's pace (Eclipse.y): kRingBright times the sun's colour, whitened, in a spot kRingSpot of the disc's radius, in a softer halo kRingHalo wide.
const float kCoronaBright = 0.65;
// kCoronaHug: how much extra corona light hugs the disc.
const float kCoronaHug    = 0.35;
// kCoronaFall: the corona falls to a tenth by about this many of the star's radii.
const float kCoronaFall   = 1.20;
// kChromoWide: the chromosphere's width, as a share of the star's radius.
const float kChromoWide   = 0.05;
// kChromoBright: how bright the chromosphere is.
const float kChromoBright = 0.90;
// kGlareBright: how bright the glare's core is at the crescent's middle.
const float kGlareBright  = 0.45;
// kGlareWide: how bright the glare's wide part is.
const float kGlareWide    = 0.20;

// a number from 0 to 1 for each whole number, with no pattern the eye finds
float CoronaRandom(float whole)
{
	float mixed = whole * 0.1031 + 0.3713;
	float once  = fract(mixed * (mixed * 53.17 + 13.71));

	return fract((once + mixed) * (once * 71.13 + 31.7));
}

// THE CORONA'S NOISE round the star
float CoronaNoise(float turn, float cells)
{
	float at    = fract(turn) * cells;
	float whole = floor(at);
	float part  = at - whole;
	float eased = part * part * (3.0 - 2.0 * part);

	return mix(CoronaRandom(whole), CoronaRandom(mod(whole + 1.0, cells)), eased);
}

// kRingPoints: how many points round the ring THE SKY UNDER THE BODY averages (main): enough that one dithered pixel, a star or a cloud's edge on the ring is a sixteenth of the colour, not a line; picked.
const int   kRingPoints = 16;
// kRingBright: how bright the diamond ring's spot is, times the sun's colour.
const float kRingBright = 3.0;
// kRingSpot: the diamond ring's spot size, as a share of the disc's radius.
const float kRingSpot   = 0.10;
// kRingHalo: the diamond ring's halo width, as a share of the disc's radius.
const float kRingHalo   = 0.45;

// WHERE A POINT ON THE SUN'S CARD IS ON THE SCREEN: .xy its place on the screen's pictures, .zw on the view's own box
vec4 ScreenPlaceOfCard(vec3 cardRay)
{
	vec2 view = cardRay.xy / (max(cardRay.z, 0.001) * max(Screen.zw, 0.001));

	return PlacesOfLook(view);
}

// 1 where a place is on the view and the frame there is sky, else 0
float SkyOnScreen(vec4 places)
{
	float onScreen = step(0.0, places.z) * step(places.z, 1.0) * step(0.0, places.w) * step(places.w, 1.0);

	return onScreen * step(Picture(Tex2, vec4(clamp(places.xy, 0.0, 1.0), 0.0, 0.0)).a, 0.5);
}

// Color: the pixel's colour, as the pixel shader gives it.
out vec4 Color;

// main: Draws an eclipse's look (corona, chromosphere, diamond ring, glare) for the body covering the sun most, and the sky seen on the face of any body that is in front of the sun's disc; added over the frame straight after that body's own pass.
void main()
{
	// where this pixel is, for the body this pass follows (skyBody.fxh.glsl)
	BodyHere here = FindTheBodyHere(ScreenPlace());
	vec3  ray        = here.ray;
	float fromMiddle = here.fromMiddle;
	float shown      = here.shown;
	float hideStar   = here.hideStar;

	vec3 onSun = ray / max(dot(ray, SunDisc.xyz), 0.01) - SunDisc.xyz;

	// THE SKY UNDER THE BODY, OVER THE SUN'S DISC: the ring's average
	float rimCard   = sqrt(clamp(1.0 - SunDisc.w * SunDisc.w, 0.0, 1.0)) / max(SunDisc.w, 0.01) * 1.25;
	float underUsed = FrameCopy.x * BodyColour.w * hideStar;
	vec3  underBody = vec3(0.0, 0.0, 0.0);

	if (underUsed > 0.0)
	{
		vec3 ringSide = cross(SunDisc.xyz, SkyUp.xyz);
		ringSide = (dot(ringSide, ringSide) > 0.000001) ? normalize(ringSide) : vec3(1.0, 0.0, 0.0);
		vec3  ringUp  = cross(ringSide, SunDisc.xyz);
		vec3  ringSum = vec3(0.0, 0.0, 0.0);
		float counted = 0.0;

		for (int which = 0; which < kRingPoints; which++)
		{
			float turn     = 6.2831853 * (float(which) + 0.5) / float(kRingPoints);
			vec3  outward  = cos(turn) * ringSide + sin(turn) * ringUp;
			vec4  rimPlace = ScreenPlaceOfCard(SunDisc.xyz + outward * rimCard);
			vec4  farPlace = ScreenPlaceOfCard(SunDisc.xyz + outward * (rimCard * 1.5));
			float rimSky   = SkyOnScreen(rimPlace);
			float farSky   = (1.0 - rimSky) * SkyOnScreen(farPlace);

			ringSum += Picture(Tex6, vec4(clamp(rimPlace.xy, 0.0, 1.0), 0.0, 0.0)).rgb * rimSky +
			           Picture(Tex6, vec4(clamp(farPlace.xy, 0.0, 1.0), 0.0, 0.0)).rgb * farSky;
			counted += rimSky + farSky;
		}

		underBody = ringSum / max(counted, 1.0) * underUsed;
	}

	float sunR    = length(onSun) / max(Eclipse.z, 0.0001);
	vec3  sunSide = cross(SunDisc.xyz, SkyUp.xyz);
	sunSide = (dot(sunSide, sunSide) > 0.000001) ? normalize(sunSide) : vec3(1.0, 0.0, 0.0);
	// at the sun's exact middle there is no way round it: 0 there
	float aroundSun = (dot(onSun, onSun) > 0.0000001) ? atan(dot(onSun, cross(sunSide, SunDisc.xyz)), dot(onSun, sunSide)) : 0.0;
	float turn      = aroundSun / 6.2831853 + 0.5;
	float streamers = 0.55 * CoronaNoise(turn, 9.0) + 0.30 * CoronaNoise(turn, 23.0) + 0.15 * CoronaNoise(turn, 51.0);
	float outside   = smoothstep(0.97, 1.06, sunR);

	// the body's middle on the sun's card, and THE CORONA'S SHADE
	vec3  bodyOnSun = BodyWay.xyz / max(dot(BodyWay.xyz, SunDisc.xyz), 0.01) - SunDisc.xyz;
	float shaded    = 1.0 - smoothstep(0.96, 1.04, fromMiddle);
	float corona    = Eclipse.x * outside * (1.0 - shaded) * (kCoronaBright * (0.75 + 0.25 * streamers) *
	                  exp(-(sunR - 1.0) * 2.3 / (kCoronaFall * (0.5 + 1.1 * streamers))) + kCoronaHug * exp(-(sunR - 1.0) * 11.5));
	vec3  pearl     = vec3(1.0, 0.97, 0.93);
	float chromo    = Eclipse.x * kChromoBright * (1.0 - shaded) * smoothstep(0.985, 1.005, sunR) * (1.0 - smoothstep(1.0 + 0.5 * kChromoWide, 1.0 + kChromoWide, sunR));

	// the ring's spot
	vec3  away      = (dot(bodyOnSun, bodyOnSun) > 0.0000001) ? -normalize(bodyOnSun) : sunSide;
	float fromSpot  = length(onSun - away * Eclipse.z) / max(Eclipse.z, 0.0001);
	float ringLight = Eclipse.y * (kRingBright * exp(-(fromSpot * fromSpot) / (kRingSpot * kRingSpot)) +
	                  0.6 * exp(-(fromSpot * fromSpot) / (kRingHalo * kRingHalo)));
	// THE GLARE
	float cover     = clamp(Eclipse.w, 0.0, 1.0);
	float fromGlare = length(onSun - away * Eclipse.z * (0.4 * cover + 0.5 * cover * cover)) / max(Eclipse.z, 0.0001);
	float glareIn   = smoothstep(0.0, 0.15, cover) * (1.0 - cover);
	float glare     = glareIn * (kGlareBright * exp(-(fromGlare * fromGlare) / 0.8) + kGlareWide * exp(-(fromGlare * fromGlare) / 6.0));

	vec3 eclipseLight = pearl * corona + vec3(1.0, 0.25, 0.18) * chromo + mix(SunColour.rgb, vec3(1.0, 1.0, 1.0), 0.6) * ringLight +
	                    SunColour.rgb * glare;

	Color = vec4((eclipseLight + underBody) * shown, 0.0);
}
