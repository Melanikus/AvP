// lightShapes.fxh.glsl: What the light shaders share: the surface pictures they read, where a pixel is, how much light one light gives a spot (LightShape), the wet glint and the shoulder lamp's numbers.
// This is the GLSL (OpenGL 3.3 core) twin of avpx/shaders/hlsl/lightShapes.fxh, which says the maths and the reasons. Compared by a script: the numbers are the same except in this file only: 0.5x2 (counts of the same number written another way).
// Without it, each light shader would work a light out its own way and the shadows' shares would not add up.
// Taken in by #include in editorBall.psh.glsl, editorHoleBall.psh.glsl, editorPulsarBall.psh.glsl, lightHole.psh.glsl, lightLampShine.psh.glsl and 14 more.
// Written 2026-12-15 for the AvP port.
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

// kShapeBaked: The shapes a light's brightness can take on its way out from the light. the game's bake: a cosine fade, and only on surfaces facing the light.
const float kShapeBaked = 0.0;
// kShapeGame: the game's live lights (kshape.cpp, VertexIntensity_Standard_Opt): a straight fade.
const float kShapeGame  = 1.0;
// kShapeFlare: the look chosen for flares: strong for most of its reach, then falling away.
const float kShapeFlare = 2.0;
// kShapeCone: the marine's shoulder lamp: a cone that aims at the middle of the screen.
const float kShapeCone  = 3.0;

// kShineStrength: How strong the glint is. At 1 the very middle of it adds as much as the light gives the surface it's on.
const float kShineStrength = 0.8;
// kShininess: How tight it is. A higher number is a smaller, harder glint, like wet skin, and a lower one is a wide sheen.
const float kShininess = 40.0;

// kLampAimsAt: How far ahead of his eyes the lamp is aimed, in millimetres. The lamp is off to the side, so it's angled in to meet the middle of the screen at this distance.
const float kLampAimsAt = 6000.0;
// kLampSpillOutside: A real small lamp also throws a faint wide spill around its beam. This is how far that reaches, as the cosine of the angle from the cone's middle: 0.77 is 40 degrees. It has to be kShoulderLampSpillEdge in avpx/game/player/shoulder_lamp.h, whose limits keep the cone's inside well above it.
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

// PlaceOnPicture: Where on a picture this pixel is. Half a pixel on, because a picture's pixels are read at their middles.
vec4 PlaceOnPicture(vec2 screenPlace)
{
	return vec4((screenPlace + 0.5) * Screen.xy, 0.0, 0.0);
}

// PositionHere: Where this pixel is, in the same space as the light list. The picture only says how far away it is, but where it falls on the screen gives the rest, because the view widens evenly with distance. No half pixel here: Direct3D 9 puts a pixel's middle exactly on its number.
vec3 PositionHere(vec2 screenPlace, float distanceHere)
{
	float across = (screenPlace.x * Screen.x * 2.0 - 1.0) * Screen.z;
	float up     = (1.0 - screenPlace.y * Screen.y * 2.0) * Screen.w;
	return vec3(across * distanceHere, up * distanceHere, distanceHere);
}

// NormalHere: Which way this pixel faces. A shape can really have a zero normal, which the picture holds as a grey close to 0.5, not exactly. Anything that short was a zero, so it's made one. A zero then lights as the game lights it: as a surface turned side-on.
vec3 NormalHere(vec4 place)
{
	vec3 normal = Picture(Tex1, place).xyz * 2.0 - 1.0;
	return (dot(normal, normal) < 0.25) ? vec3(0.0, 0.0, 0.0) : normal;
}

// ShineHere: The glint of one light on this spot, from 0 to 1: it's strongest where the surface is turned halfway between the light and the eye, so it slides over the surface as either moves. The bumps come from the normal, which the relief picture has already tilted in the surface pass. The eye is at 0 0 0, because that's where the space of the light list and of PositionHere starts. This isn't in LightShape, and it mustn't be: lightTotal adds that up, and the others divide by it, so a glint in there would change how much of a pixel's light each shadow takes.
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

// PlacesOfLook: A LOOK TURNED BACK INTO A PLACE (PositionHere the other way round, as lightBend.fxh, lightLensBody.psh and lightSkyEclipse.psh find one). onView: the look across the view, -1 to 1 (its x and y over its z, over Screen's .zw). Gives back .xy, where to read the screen's pictures (0 to 1 over the true picture, with the half pixel a picture's pixel is read at), and .zw, the place on the view's own box (0 to 1 across it), which says whether the look is on the view at all: in the game the whole screen, both the same; in a box drawn after the main view, the box alone, so a read never lands on the main view drawn round it.
vec4 PlacesOfLook(vec2 onView)
{
	vec2 onBox        = onView / max(ViewOnPicture.zw, 0.001);
	vec2 boxPlace     = vec2(0.5 + 0.5 * onBox.x, 0.5 - 0.5 * onBox.y) + 0.5 * Screen.xy;
	vec2 picturePlace = (vec2(0.5 + 0.5 * onView.x, 0.5 - 0.5 * onView.y) + 0.5 * Screen.xy) * ViewOnPicture.xy;
	return vec4(picturePlace, boxPlace);
}
