// lightShapes.fxh.glsl: what the per-pixel light passes share, for the OpenGL 3.3 core renderer. Written 2026-12-15 for the AvP port.
// It is shaders/lightShapes.fxh (HLSL) line for line, and that file says what every number does and why: change a number there and here
// together. lightTotal, lightOne and lightLampShine take it in (#include "lightShapes.fxh").
//
// WHAT DIFFERS FROM THE HLSL, and why:
// - Where a pixel is. Direct3D's VPOS counts whole pixels from the top left of the picture drawn into. OpenGL's gl_FragCoord counts from
//   the bottom left, to the pixel's middle. ScreenPlace() turns the one into the other, so every sum below is the HLSL's, with the height of the picture drawn into that the loader
//   gives (SurfaceSize, render_gl.cpp). Not Screen.y: it is one over that height when the picture is drawn whole, but in the level editor's box the game sends it one over the box's
//   height plus twice its top, which put every pixel of a view drawn in a box that many rows off.
// - Reading a picture. The pictures these passes read were drawn by OpenGL, so their first row is at the bottom; the HLSL's places count
//   from the top. Picture() reads the place the HLSL means. (Our reading of how a picture drawn into a framebuffer lies: to be seen when
//   the framebuffers are drawn, and changed here alone if it shows wrong.)
// - Names. "flat" is a word of GLSL's own, so the HLSL's flat is flatSide here.
// - Pictures by register: the HLSL's Depth (s0), Normals (s1) and Colours (s2) are Tex0, Tex1 and Tex2.

uniform sampler2D Tex0;   // Depth, register(s0): how far away each pixel is
uniform sampler2D Tex1;   // Normals, register(s1): which way each pixel faces, as colours from 0 to 1
uniform sampler2D Tex2;   // Colours, register(s2): each pixel's texture colour; an alpha of 1 means a surface is here, and 0 means nothing is

uniform vec4 Screen;          // register(c0)
uniform vec4 ViewOnPicture;   // register(c200)

const float kShapeBaked = 0.0;
const float kShapeGame  = 1.0;
const float kShapeFlare = 2.0;
const float kShapeCone  = 3.0;

const float kShineStrength = 0.8;
const float kShininess = 40.0;

const float kLampAimsAt = 6000.0;
const float kLampSpillOutside = 0.77;
const float kLampReachFadesFrom = 0.75;   // lightShapes.fxh says why (added 2026-12-21 for the AvP port)

uniform vec4 LampCone;   // register(c26)
uniform vec4 LampFall;   // register(c27)
uniform vec4 LampAim;    // register(c25)

// Direct3D's VPOS for this pixel: see above
vec2 ScreenPlace()
{
	return vec2(gl_FragCoord.x - 0.5, SurfaceSize.y - gl_FragCoord.y - 0.5);
}

// A picture read at a place counted from the top, as the HLSL counts: see above
vec4 Picture(sampler2D picture, vec4 place)
{
	return textureLod(picture, vec2(place.x, 1.0 - place.y), 0.0);
}

vec4 PlaceOnPicture(vec2 screenPlace)
{
	return vec4((screenPlace + 0.5) * Screen.xy, 0.0, 0.0);
}

vec3 PositionHere(vec2 screenPlace, float distanceHere)
{
	float across = (screenPlace.x * Screen.x * 2.0 - 1.0) * Screen.z;
	float up     = (1.0 - screenPlace.y * Screen.y * 2.0) * Screen.w;
	return vec3(across * distanceHere, up * distanceHere, distanceHere);
}

vec3 NormalHere(vec4 place)
{
	vec3 normal = Picture(Tex1, place).xyz * 2.0 - 1.0;
	return (dot(normal, normal) < 0.25) ? vec3(0.0, 0.0, 0.0) : normal;
}

float ShineHere(vec3 toLight, vec3 position, vec3 normal)
{
	vec3 toLightNow = toLight / max(length(toLight), 1.0);

	if (dot(normal, toLightNow) <= 0.0)
	{
		return 0.0;
	}

	vec3 halfway = toLightNow - position / max(length(position), 1.0);
	return pow(max(dot(normal, halfway / max(length(halfway), 0.0001)), 0.0001), kShininess);
}

// Called before any discard, so that the slopes (dFdx, dFdy) are worked out over every pixel: OpenGL leaves them undefined beside a
// pixel already thrown away. OpenGL's dFdy runs up the screen where Direct3D's ddy runs down, which turns flatSide round; only its
// direction against the eye's side is used, so the answer is the same.
float LightShape(vec4 light, float shape, vec3 position, vec3 normal)
{
	vec3  toLight = light.xyz - position;
	float howFar  = length(toLight);
	float reach   = clamp(howFar * light.w, 0.0, 1.0);
	float turned  = dot(normal, toLight / max(howFar, 1.0));
	float slant   = (turned + 0.25) * 0.5;

	vec3  flatSide    = cross(dFdx(position), dFdy(position));
	float eyesSide    = (dot(flatSide, position) > 0.0) ? -1.0 : 1.0;
	float lampsSide   = eyesSide * dot(flatSide, toLight) / max(length(flatSide) * howFar, 0.0001);
	float pastTheEdge = 0.125 * clamp(0.5 + lampsSide * 114.0, 0.0, 1.0);

	if (shape < 0.5)
	{
		return cos(1.5707963 * reach) * clamp(turned, 0.0, 1.0);
	}

	if (shape < 1.5)
	{
		return (1.0 - reach) * ((turned > 0.0) ? slant : (turned == 0.0) ? 0.125 : pastTheEdge);
	}

	if (shape > 2.5)
	{
		float along = dot(normalize(mix(vec3(LampAim.x * kLampAimsAt, -LampAim.y * kLampAimsAt, kLampAimsAt) - light.xyz, LampAim.xyz, LampAim.w)), -toLight / max(howFar, 1.0));
		float inCone = smoothstep(kLampSpillOutside, LampCone.x, along) * LampCone.z + smoothstep(LampCone.y, LampCone.x, along);
		float facing = (turned == 0.0) ? 0.125 : clamp(turned, 0.0, 1.0);
		float edgeOfReach = 1.0 - smoothstep(kLampReachFadesFrom, 1.0, reach);   // the lamp fades only over the last part of its range (lightShapes.fxh, 2026-12-21)
		return LampCone.w * inCone * facing * edgeOfReach / (1.0 + howFar * howFar * LampFall.x);
	}

	return (1.0 - reach * reach) * ((turned > 0.0) ? slant : pastTheEdge);
}

vec4 PlacesOfLook(vec2 onView)
{
	vec2 onBox        = onView / max(ViewOnPicture.zw, 0.001);
	vec2 boxPlace     = vec2(0.5 + 0.5 * onBox.x, 0.5 - 0.5 * onBox.y) + 0.5 * Screen.xy;
	vec2 picturePlace = (vec2(0.5 + 0.5 * onView.x, 0.5 - 0.5 * onView.y) + 0.5 * Screen.xy) * ViewOnPicture.xy;
	return vec4(picturePlace, boxPlace);
}
