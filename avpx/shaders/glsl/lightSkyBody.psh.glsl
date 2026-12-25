// lightSkyBody.psh.glsl: Draws one body of the star system (a second star, a planet or a moon) on the sky pixels that look at it: its ball, picture, air, clouds and halo, hiding what is behind it by night and by twilight; for stars it also adds their light on the lit map. Its registers are listed in its head.
// This is the GLSL (OpenGL 3.3 core) twin of avpx/shaders/hlsl/lightSkyBody.psh, which says the maths and the reasons. Compared by a script: every number other than 0 and 1 is in both files the same number of times (the 0s and 1s differ only where the GLSL conventions need them).
// Without it, the star system's other bodies would not be seen in the sky, and the other stars would not light the map.
// Loaded by avpx/renderer/opengl/render_gl.cpp, which reads avpx/shaders/glsl/lightSkyBody.psh.glsl for the effect lightSkyBody (made in avpx/renderer/shared/render_start.cpp).
//
// WHAT DIFFERS FROM THE HLSL, and why:
// - Pictures by register: the HLSL's Depth, Normals and Colours (s0 to s2) are Tex0 to Tex2 (lightShapes.fxh.glsl), BodyWrap (s3) Tex3,
//   SkyPicture (s4) Tex4, CloudWrap (s5) Tex5, FrameAfterSun (s6) Tex6, SecondSunShadows (s8) Tex8.
// - Which are read upside down: the pictures OpenGL drew into (the surface pictures, the sky picture, the second sun's shadows and the copy of
//   the frame) have their first row at the bottom, so each is read at the place the HLSL means (lightShapes.fxh.glsl Picture; sunLook.fxh.glsl
//   SunLookUp). A planet's picture and its clouds' are the game's own, read as they lie (skyBodyLook.fxh.glsl).
// - Names. The HLSL's float named here inside the other stars' light is lightHere: GLSL would take it as hiding the BodyHere of the same name.
// - Direct3D draws this pass with its alpha test off (pixel_lights.cpp, SetRectangleState), so the colour goes out as it is, with no AlphaTested.

#include "lightShapes.fxh"
#include "skyBody.fxh"
#include "sunLook.fxh"
#include "skyBodyLook.fxh"

// THE OTHER STARS' LIGHT ON THE MAP: the sky picture and its numbers, once for the pass
uniform sampler2D Tex4;    // SkyPicture, register(s4): how far down from the level's top each spot's first roof or ground is, from 0 to 1
uniform vec4 ToSky[3];     // register(c8): from a place to the sky picture
uniform vec4 Sky;          // register(c11): .x one texel of it, .y the world units a texel covers, .w the world units ToSky's "down" covers

// kSoftWrap: SOFT: the light wraps round a surface past where it stops facing the star, so there is no hard line between the lit side and the dark one, as under a light that comes from a wide part of the sky. kSoftWrap is how far: a surface turned square away from the star still gets nothing, one edge-on gets kSoftWrap / (1 + kSoftWrap) of it. Picked. A surface with no direction of its own gets kNoDirectionSoft.
const float kSoftWrap        = 0.5;
// kNoDirectionSoft: the share of a star's light a surface with no direction of its own gets.
const float kNoDirectionSoft = 0.5;

// THE SECOND SUN CASTS SHADOWS: its picture and numbers, laid out as the sun's
uniform sampler2D Tex8;          // SecondSunShadows, register(s8): how far along its ray each spot's first wall is, from 0 to 1
uniform vec4 ToSecondSun[3];     // register(c12): from a place to that picture
uniform vec4 SecondSunPicture;   // register(c15): .x one texel, .y world units a texel, .z the star's width in times our sun's, .w "along"'s units

// A PLANET'S OR A MOON'S PICTURE, ITS AIR, ITS CLOUDS AND ITS HALO: per body, c28 to c34
uniform sampler2D Tex3;    // BodyWrap, register(s3): its picture, wrapped round it
uniform sampler2D Tex5;    // CloudWrap, register(s5): its clouds' picture, how cloudy each place is in its red
uniform vec4 WrapMiddle;   // register(c28): the way its picture's middle column faces, on its face; .w 1 with a picture on s3
uniform vec4 WrapEast;     // register(c29): a quarter turn east of that
uniform vec4 AirClear;     // register(c30): its air's clear sky's colour; .w 1 for an air
uniform vec4 AirLoss;      // register(c31): what one thickness of its air takes; .w what its haze lets through
uniform vec4 Clouds;       // register(c32): its clouds' colour; .w 1 with a clouds' picture on s5
uniform vec4 AirMore;      // register(c33): .x how far its clouds have gone round east, .y how bright its haze's halo is
uniform vec4 HaloLook;     // register(c34): its halo's colour, and (.w) how far it reaches in its radii

// kDayHides: How much of a body the sky's light in front of it hides by day: all of it. The sky's light by day is the air's own glow between the eye and the body, and behind the body is only dark space, so a body takes nothing of the sky away: its dark side is the sky's own colour, as our Moon's is by day, and only its lit side shows, adding its light. Real. (At 0.85, the first proof drew the dark side as a grey disc darker than the sky.) ONLY THE BODY HIDES THE STAR, AND THE STAR IS NEVER DRAWN BLACK (2026-12-08: a bright moon-shaped part of the sun's disc showed where a body covered it). The sun's disc is drawn before the bodies, by the sun's pass. Where a body nearer than the sun covers the sun's drawn disc, it hides all of what is there and shows the sky in its place: the frame as the sun's pass left it, read just outside the sun's disc along the line from its middle (lightSkyEclipse.psh, THE FRAME UNDER THE BODY), so the sky and the sun pass's own light round the sun but none of its disc. By day the rest of the body's face lets the sky through (kDayHides), so its face is one even surface and nothing on it marks the star behind it. Only the body's own drawn disc hides the star; the light on the map is measured on the same drawn discs (avpx/game/weather-water/eclipse_sums.h, what an eclipse is here), so the bright sliver at the body's edge and the light agree. The disc left showing keeps its own brightness (sun_light.cpp, THE DISC KEEPS ITS OWN BRIGHTNESS UNDER A COVER).
const float kDayHides = 1.0;

// A NEARER BODY HIDES A FARTHER ONE, BY DAY TOO: the frame as the sun's pass left it, and whether it was copied
uniform sampler2D Tex6;    // FrameAfterSun, register(s6)
uniform vec4 FrameCopy;    // register(c21)

// Color: the pixel's colour, as the pixel shader gives it.
out vec4 Color;

// main: Draws one body of the star system (a second star, a planet or a moon) on the sky pixels that look at it: its ball, picture, air, clouds and halo, hiding what is behind it by night and by twilight; for stars it also adds their light on the lit map. Its registers are listed in its head.
void main()
{
	vec2 screenPlace = ScreenPlace();

	// where this pixel is, for this body (skyBody.fxh.glsl)
	BodyHere here = FindTheBodyHere(screenPlace);
	vec4  place      = here.place;
	vec4  colour     = here.colour;
	vec2  onDisc     = here.onDisc;
	float fromMiddle = here.fromMiddle;
	float shown      = here.shown;
	float inside     = here.inside;

	// the body's own look at this place on it (skyBodyLook.fxh.glsl)
	vec3 light = BodyLook(onDisc, fromMiddle, inside);

	// its picture, its air, its clouds and its halo
	light = BodyWears(light, onDisc, fromMiddle, inside, 1.0, 1.0, WrapMiddle, WrapEast, Tex3, Tex5, AirClear, AirLoss, Clouds, AirMore, HaloLook);

	// what is behind it hidden
	float hideStar = here.hideStar;
	float hidesDay = max(inside * (1.0 - kDayHides * BodyColour.w), hideStar);

	// A NEARER BODY HIDES A FARTHER ONE
	float hides   = (FrameCopy.x > 0.5) ? max(inside, hideStar) : hidesDay;
	vec3  skyBack = (hides - hidesDay) * Picture(Tex6, vec4(place.xy * ViewOnPicture.xy, 0.0, 0.0)).rgb;

	// THE OTHER STARS' LIGHT ON THE MAP
	vec3 onMap = vec3(0.0, 0.0, 0.0);

	if (BodyUp.w > 0.5 && BodyAxis.w > 0.0 && colour.a >= 0.5)
	{
		vec3  position = PositionHere(screenPlace, Picture(Tex0, place).r);
		vec3  normal   = NormalHere(place);
		float turned   = dot(normal, BodyWay.xyz);
		float lightHere;

		if (BodyLight.w > 0.5)
		{
			// the second sun: as the sun's rays, plain facing and its own shadows
			float facing  = (dot(normal, normal) == 0.0) ? kNoDirectionSoft : clamp(turned, 0.0, 1.0);
			float reached = SunReachedSpots(Tex8, ToSecondSun, SecondSunPicture, position, normal, facing);

			lightHere = facing * (reached / 16.0);
		}
		else
		{
			// every other star: soft, under the open sky
			float facing = (dot(normal, normal) == 0.0) ? kNoDirectionSoft : clamp((turned + kSoftWrap) / (1.0 + kSoftWrap), 0.0, 1.0);
			float open   = SkyOpenSpots(Tex4, ToSky, Sky, position, normal);

			lightHere = facing * (open / 16.0);
		}

		onMap = colour.rgb * BodyColour.rgb * BodyLight.xyz * BodyAxis.w * lightHere;
	}

	Color = vec4((light + skyBack) * shown + onMap, hides * shown);
}
