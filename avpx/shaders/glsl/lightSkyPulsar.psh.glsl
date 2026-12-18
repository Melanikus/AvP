// lightSkyPulsar.psh.glsl: a star system's pulsar on the sky, for the OpenGL 3.3 core renderer. Written 2026-12-15 for the AvP port. It is
// shaders/lightSkyPulsar.psh (HLSL) line for line, and that file says what the pass draws and why, with every register of it: change a
// number there and here together.
//
// WHAT DIFFERS FROM THE HLSL, and why:
// - Pictures by register: the HLSL's Depth and Colours (s0, s2) are Tex0 and Tex2 (lightShapes.fxh.glsl), SkyPicture (s4) Tex4, and
//   SecondSunShadows (s8) Tex8. OpenGL drew all of them, so each is read at the place the HLSL means (lightShapes.fxh.glsl Picture;
//   sunLook.fxh.glsl SunLookUp).
// - fmod is GLSL's mod: BodyLight.w is never under 0 here (sun_light.cpp sends 0.02 or 1, and 2 more), where the two agree. saturate is
//   clamp to 0 and 1.
// - Direct3D draws this pass with its alpha test off (pixel_lights.cpp, SetRectangleState), so the colour goes out as it is, with no AlphaTested.

#include "lightShapes.fxh"

uniform vec4 BodyWay;      // register(c1): .xyz the way TO the body, one unit long, as the camera sees it. .w its radius on the card
uniform vec4 BodyAcross;   // register(c2): .xyz the way across its face, level with the ground. .w how bright it is drawn, 1 as its colour
uniform vec4 BodyUp;       // register(c3): .xyz the way up its face. .w 1 for a star, 0 for a planet or a moon
uniform vec4 SkyUp;        // register(c4): .xyz which way is up, as the camera sees it. .w its beams' size
uniform vec4 BodyLight;    // register(c5): for a star, .xyz what the air leaves of its light on the map; .w 1 for the second sun, else under
                           // 1, and 2 more on the frame's own drawing of a pulsar that has its own picture
uniform vec4 BodyColour;   // register(c6): .rgb its colour, 0 to 1. .w how much of the sky's own light lies in front of it
uniform vec4 BodyAxis;     // register(c7): .xyz the way one of its beams points, as the camera sees it. .w a STAR's share of the sun's light on the map

// THE OTHER STARS' LIGHT ON THE MAP
#include "sunLook.fxh"

uniform sampler2D Tex4;    // SkyPicture, register(s4)
uniform vec4 ToSky[3];     // register(c8)
uniform vec4 Sky;          // register(c11)

const float kSoftWrap        = 0.5;
const float kNoDirectionSoft = 0.5;

// THE SECOND SUN CASTS SHADOWS
uniform sampler2D Tex8;          // SecondSunShadows, register(s8)
uniform vec4 ToSecondSun[3];     // register(c12)
uniform vec4 SecondSunPicture;   // register(c15)

// THE PULSAR'S OWN LENS: .x 1 on the pulsar's own picture; .y the least radius, in pixels, a star is drawn at there
uniform vec4 OwnPicture;   // register(c16)

const float kEdgeSoft = 0.03;

// THE PULSAR'S OWN LOOK
#include "pulsarLook.fxh"

const float kDayHides = 1.0;

out vec4 Color;

void main()
{
	vec2 screenPlace = ScreenPlace();
	vec4 place  = PlaceOnPicture(screenPlace);
	vec4 colour = Picture(Tex2, place);

	// which way this pixel looks, and how near the body's own way that is
	vec3  ray    = normalize(PositionHere(screenPlace, 1.0));
	float toward = dot(ray, BodyWay.xyz);

	// how big the body is drawn on the card: its own radius, or on a star's own picture the least radius sent
	float onePixel = 2.0 * Screen.x * Screen.z;
	float radius   = max(max(BodyWay.w, OwnPicture.y * onePixel), 0.0001);
	float ball     = step(0.5, OwnPicture.y);

	// where the look meets the card
	vec3  onCard     = ray / max(toward, 0.01) - BodyWay.xyz;
	vec2  onDisc     = vec2(dot(onCard, BodyAcross.xyz), -dot(onCard, BodyUp.xyz)) / radius;
	float fromMiddle = length(onDisc);

	// drawn only: in front of the eye, on a pixel of sky, above the horizon
	float inFront = step(0.01, toward);
	float onSky   = max(step(colour.a, 0.5), OwnPicture.x);

	// THE SMOOTH LENS: a star whose disc and beams are drawn in a picture of their own is not drawn here
	float ownDisc = 1.0 - BodyUp.w * step(1.5, BodyLight.w);
	float above   = smoothstep(-0.01, 0.01, dot(ray, SkyUp.xyz));
	float shown   = inFront * onSky * above;

	// inside the disc, and how far toward the eye that spot of the ball is
	float soft   = max(kEdgeSoft, ball * onePixel / radius);
	float inside = 1.0 - smoothstep(1.0 - soft, 1.0, fromMiddle);
	float toEye  = sqrt(clamp(1.0 - fromMiddle * fromMiddle, 0.0, 1.0));
	vec3  light;

	if (BodyUp.w > 0.5)
	{
		// A STAR: the pulsar's own look
		light = PulsarLook(ray, toward, onDisc, fromMiddle, inside, toEye, ball, SkyUp.w);
	}
	else
	{
		// not a star: never sent here, so nothing is drawn
		light = vec3(0.0, 0.0, 0.0);
	}

	// what is behind it hidden: all of it at night, less by day
	float hides = inside * (1.0 - kDayHides * BodyColour.w);

	// THE OTHER STARS' LIGHT ON THE MAP
	vec3 onMap = vec3(0.0, 0.0, 0.0);

	if (BodyUp.w > 0.5 && BodyAxis.w > 0.0 && colour.a >= 0.5 && OwnPicture.x < 0.5)
	{
		vec3  position = PositionHere(screenPlace, Picture(Tex0, place).r);
		vec3  normal   = NormalHere(place);
		float turned   = dot(normal, BodyWay.xyz);
		float here;

		if (mod(BodyLight.w, 2.0) > 0.5)
		{
			// the second sun: as the sun's rays, plain facing and its own shadows
			float facing  = (dot(normal, normal) == 0.0) ? kNoDirectionSoft : clamp(turned, 0.0, 1.0);
			float reached = SunReachedSpots(Tex8, ToSecondSun, SecondSunPicture, position, normal, facing);

			here = facing * (reached / 16.0);
		}
		else
		{
			// every other star: soft, under the open sky
			float facing = (dot(normal, normal) == 0.0) ? kNoDirectionSoft : clamp((turned + kSoftWrap) / (1.0 + kSoftWrap), 0.0, 1.0);
			float open   = SkyOpenSpots(Tex4, ToSky, Sky, position, normal);

			here = facing * (open / 16.0);
		}

		onMap = colour.rgb * BodyColour.rgb * BodyLight.xyz * BodyAxis.w * here;
	}

	Color = vec4(light * (shown * ownDisc) + onMap, hides * (shown * ownDisc));
}
