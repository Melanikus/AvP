// skyBody.fxh.glsl: What a star system body's two passes share: its registers, and where a pixel is on the body's disc (found the same way for the sky and the editor).
// This is the GLSL (OpenGL 3.3 core) twin of avpx/shaders/hlsl/skyBody.fxh, which says the maths and the reasons. Compared by a script: every number other than 0 and 1 is in both files the same number of times (the 0s and 1s differ only where the GLSL conventions need them).
// Without it, the body's two passes could disagree about where the body or the sun is.
// Taken in by #include in editorBall.psh.glsl, editorHoleBall.psh.glsl, editorPulsarBall.psh.glsl, lightSkyBody.psh.glsl, lightSkyEclipse.psh.glsl, lightSkyHoleBody.psh.glsl.
// Written 2026-12-15 for the AvP port.
//
// WHAT DIFFERS FROM THE HLSL, and why:
// - The surface pictures are read with lightShapes.fxh.glsl's Picture, which reads the place the HLSL means (OpenGL drew them, so their first
//   row is at the bottom). The HLSL's Colours is Tex2.
// - The HLSL's static const numbers are GLSL's const, and its float2/3/4 are vec2/3/4.

// THE REGISTERS FOR ONE BODY (avpx/game/weather-water/sun_light.cpp DrawTheSystemsBodies, kSkyBodyNumbers): c1 to c7, and c17 and c18, the sun's disc behind it
uniform vec4 BodyWay;      // register(c1): .xyz the way TO the body, one unit long, as the camera sees it. .w its radius on the card
uniform vec4 BodyAcross;   // register(c2): .xyz the way across its face, level with the ground. .w how bright it is drawn, 1 as its colour
uniform vec4 BodyUp;       // register(c3): .xyz the way up its face. .w 1 for a star, 0 for a planet or a moon
uniform vec4 SkyUp;        // register(c4): .xyz which way is up, as the camera sees it. .w 1 for a gas giant's bands, 0 for none
uniform vec4 BodyLight;    // register(c5): .xyz the way to the star that lights it, on its face; .w how much light its dark side keeps
                           // (for a star: what the air leaves of its light, and 1 for the second sun)
uniform vec4 BodyColour;   // register(c6): .rgb its colour, 0 to 1. .w how much of the sky's own light lies in front of it
uniform vec4 BodyAxis;     // register(c7): .xyz the way its spin axis points, on its face. .w a STAR's share of the sun's light on the map
uniform vec4 SunDisc;      // register(c17): .xyz the way to the sun. .w the cosine of its drawn disc's outer edge; 2 for a body not in front of it
uniform vec4 SunDiscIn;    // register(c18): .x the cosine of the disc's inner edge; 3 for a body not in front of it

// How soft a body's edge is, as a part of its radius
const float kEdgeSoft = 0.03;

// HOW FAR ROUND THE SUN THE BODY HIDES IT (the HLSL says why), as squares
const float kHideWhole = 1.5625;   // 1.25 squared
const float kHideNone  = 2.25;     // 1.5 squared

// WHERE A LOOK MEETS THE BODY'S DISC, across and up, in times its radius
vec2 BodyOnDisc(vec3 ray, float toward)
{
	vec3 onCard = ray / max(toward, 0.01) - BodyWay.xyz;

	return vec2(dot(onCard, BodyAcross.xyz), -dot(onCard, BodyUp.xyz)) / max(BodyWay.w, 0.0001);
}

// Inside the disc: 1 in it, 0 out of it, soft over its last kEdgeSoft
float InsideTheDisc(float fromMiddle)
{
	return 1.0 - smoothstep(1.0 - kEdgeSoft, 1.0, fromMiddle);
}

// WHERE A PIXEL IS, FOR THE BODY
struct BodyHere
{
	vec4  place;       // where the pixel is on the screen's pictures (lightShapes.fxh)
	vec4  colour;      // the surface pictures' colour there; its alpha under a half where nothing was drawn, the sky
	vec3  ray;         // which way the pixel looks, one unit long
	float toward;      // how near the body's own way that is
	vec2  onDisc;      // where the look meets the body's disc, across and up, in times its radius
	float fromMiddle;  // how far that is from the disc's middle, in its radii
	float shown;       // 1 where the body is drawn at all: in front of the eye, on a pixel of sky, above the horizon
	float inside;      // 1 inside the disc, 0 outside, soft over its last kEdgeSoft
	float hideStar;    // 1 where the body's own drawn disc covers the sun's
};

// FindTheBodyHere: finds where one pixel (screenPlace, in pixels) is on the body and whether the body is drawn there. It reads the colour picture once (an alpha of half or less means sky, so the body may be drawn there) and divides by nothing it has not held off 0.
BodyHere FindTheBodyHere(vec2 screenPlace)
{
	BodyHere here;

	here.place  = PlaceOnPicture(screenPlace);
	here.colour = Picture(Tex2, here.place);

	// which way this pixel looks, and how near the body's own way that is
	here.ray    = normalize(PositionHere(screenPlace, 1.0));
	here.toward = dot(here.ray, BodyWay.xyz);

	// where the look meets the body's disc
	here.onDisc     = BodyOnDisc(here.ray, here.toward);
	here.fromMiddle = length(here.onDisc);

	// drawn only: in front of the eye, on a pixel of sky, above the horizon
	float inFront = step(0.01, here.toward);
	float onSky   = step(here.colour.a, 0.5);
	float above   = smoothstep(-0.01, 0.01, dot(here.ray, SkyUp.xyz));

	here.shown = inFront * onSky * above;

	// inside the disc
	here.inside = InsideTheDisc(here.fromMiddle);

	// ONLY THE BODY'S OWN DRAWN DISC HIDES THE STAR
	float off       = 1.0 - dot(here.ray, SunDisc.xyz);
	float edge      = 1.0 - SunDisc.w;
	float onSunDisc = (SunDisc.w <= 1.0) ? 1.0 - smoothstep(kHideWhole * edge, kHideNone * edge, off) : 0.0;

	here.hideStar = onSunDisc * here.inside;

	return here;
}
