// skyBodyLook.fxh.glsl: A star system body's own look at one place on its disc: a star's disc and glow, a planet's or moon's lit ball with a giant's bands, its picture, air, clouds and halo.
// This is the GLSL (OpenGL 3.3 core) twin of avpx/shaders/hlsl/skyBodyLook.fxh, which says the maths and the reasons. Compared by a script: every number other than 0 and 1 is in both files the same number of times (the 0s and 1s differ only where the GLSL conventions need them).
// Without it, the sky and the editor would each draw a body their own way.
// Taken in by #include in editorBall.psh.glsl, lightSkyBody.psh.glsl.
//
// WHAT DIFFERS FROM THE HLSL, and why:
// - A planet's picture and its clouds' are the game's own pictures, read as the game's draws read them, with no turn of their rows: only the
//   pictures OpenGL itself drew into are read upside down (lightShapes.fxh.glsl, Picture).
// - The HLSL's ddx and ddy are dFdx and dFdy. OpenGL's dFdy runs up the screen where Direct3D's ddy runs down: only their sizes choose which of
//   a picture's smaller copies is read, so the answer is the same. They are worked out outside any branch, as the HLSL's are: OpenGL leaves
//   them undefined in a branch only some pixels take.
// - atan2(y, x) is GLSL's atan(y, x), lerp is mix, frac is fract, saturate is clamp to 0 and 1, tex2Dgrad is textureGrad.

// A PLANET OR A MOON IS A BALL
const float kLineSoft  = 0.30;
// kRimDimmer: how much dimmer the rim is than the middle, a share of the middle's light.
const float kRimDimmer = 0.35;

// A STAR'S EDGE IS DARKER THAN ITS MIDDLE, and its glow
const float kStarEdge   = 0.6;
// kGlowReach: how far a star's glow reaches, in times its radius.
const float kGlowReach  = 3.0;
// kGlowBright: how bright the glow is at the star's edge, a share of the edge's light.
const float kGlowBright = 0.35;

// A GAS GIANT'S BANDS
const float kBands       = 7.0;
// kBandsDarker: how much darker the dark bands are, a share of the light.
const float kBandsDarker = 0.22;

// The light at one place on the body's disc
vec3 BodyLook(vec2 onDisc, float fromMiddle, float inside)
{
	float toEye = sqrt(clamp(1.0 - fromMiddle * fromMiddle, 0.0, 1.0));
	vec3  light;

	if (BodyUp.w > 0.5)
	{
		// A STAR: its disc, darker toward its edge, and its glow round it
		float edge = 1.0 - kStarEdge * (1.0 - toEye);
		float past = clamp((fromMiddle - 1.0) / (kGlowReach - 1.0), 0.0, 1.0);
		float glow = kGlowBright * (1.0 - past) * (1.0 - past);

		light = BodyColour.rgb * BodyAcross.w * (inside * edge + (1.0 - inside) * glow);
	}
	else
	{
		// A PLANET OR A MOON
		vec3  spot   = vec3(onDisc.x, -onDisc.y, toEye);
		float facing = dot(spot, BodyLight.xyz);
		float lit    = BodyLight.w + (1.0 - BodyLight.w) * smoothstep(-0.5 * kLineSoft, kLineSoft, facing);

		// a giant's bands
		float north  = dot(spot, BodyAxis.xyz);
		float bands  = 1.0 - SkyUp.w * kBandsDarker * (0.5 + 0.5 * sin(north * kBands * 3.14159 + 0.8 * sin(north * 23.0)));

		light = BodyColour.rgb * BodyAcross.w * bands * lit * (1.0 - kRimDimmer + kRimDimmer * toEye) * inside;
	}

	return light;
}

// THE AIR SEEN FROM SPACE
const float kAirMostThick = 20.0;

// BodyUnderAir: the ground (colour, already lit) seen through the air from space, with its clouds on top. Takes the ground's colour, shade (how much light the spot gets), toEye (1 in the middle of the ball, 0 at the rim), cloud (0 to 1), the air's clear sky colour (.w 1 for an air) and what one thickness of it takes and lets through (airLoss), and the clouds' colour. Gives the colour seen.
vec3 BodyUnderAir(vec3 ground, float shade, float toEye, float cloud, vec4 airClear, vec4 airLoss, vec3 cloudColour)
{
	float thick = min(1.0 / max(toEye, 0.0001), kAirMostThick);
	vec3  left  = exp(-airLoss.rgb * thick) * pow(clamp(airLoss.w, 0.0, 1.0), thick);
	vec3  clear = ground * left + airClear.rgb * shade * (1.0 - left);
	vec3  over  = mix(clear, cloudColour * shade, clamp(cloud, 0.0, 1.0));

	return mix(ground, over, step(0.5, airClear.w));
}

// A PICTURE WRAPPED ROUND IT, ITS AIR, ITS CLOUDS AND ITS HAZE'S HALO
vec3 BodyWears(vec3 look, vec2 onDisc, float fromMiddle, float inside, float airOn, float haloOn, vec4 wrapMiddle, vec4 wrapEast,
	sampler2D bodyWrap, sampler2D cloudWrap, vec4 airClear, vec4 airLoss, vec4 clouds, vec4 airMore, vec4 haloLook)
{
	float toEye    = sqrt(clamp(1.0 - fromMiddle * fromMiddle, 0.0, 1.0));
	vec3  spot     = vec3(onDisc.x, -onDisc.y, toEye);
	float sunward  = dot(spot, BodyLight.xyz);
	float lit      = BodyLight.w + (1.0 - BodyLight.w) * smoothstep(-0.5 * kLineSoft, kLineSoft, sunward);
	vec3  middle   = wrapMiddle.xyz / max(length(wrapMiddle.xyz), 0.0001);
	vec3  east     = wrapEast.xyz / max(length(wrapEast.xyz), 0.0001);
	vec3  north    = BodyAxis.xyz / max(length(BodyAxis.xyz), 0.0001);
	float turnedTo = atan(dot(spot, east), dot(spot, middle));
	vec2  at       = vec2(turnedTo / 6.2831853 + 0.5, 0.5 - asin(clamp(dot(spot, north), -1.0, 1.0)) / 3.1415927);
	vec2  atToo    = vec2(fract(at.x + 0.5), at.y);
	vec2  stepX    = dFdx(at);
	vec2  stepY    = dFdy(at);
	vec2  stepXToo = dFdx(atToo);
	vec2  stepYToo = dFdy(atToo);

	stepX.x = (abs(stepX.x) < abs(stepXToo.x)) ? stepX.x : stepXToo.x;
	stepY.x = (abs(stepY.x) < abs(stepYToo.x)) ? stepY.x : stepYToo.x;

	float shade   = BodyAcross.w * lit * (1.0 - kRimDimmer + kRimDimmer * toEye) * inside;
	vec3  picture = textureGrad(bodyWrap, at, stepX, stepY).rgb * shade;
	float wears   = step(0.5, wrapMiddle.w) * (1.0 - BodyUp.w);

	vec3 colour = mix(look, picture, wears);

	// THE AIR SEEN FROM SPACE, and its wind
	float cloud = textureGrad(cloudWrap, vec2(at.x - airMore.x, at.y), stepX, stepY).r * step(0.5, clouds.w);
	vec4  air   = vec4(airClear.rgb, airClear.w * (1.0 - BodyUp.w) * airOn);

	colour = BodyUnderAir(colour, shade, toEye, cloud, air, airLoss, clouds.rgb);

	// ITS HALO
	float past   = clamp((fromMiddle - 1.0) / max(haloLook.w - 1.0, 0.0001), 0.0, 1.0);
	vec3  rim    = vec3(onDisc.x, -onDisc.y, 0.0) / max(fromMiddle, 0.0001);
	float rimLit = BodyLight.w + (1.0 - BodyLight.w) * smoothstep(-0.5 * kLineSoft, kLineSoft, dot(rim, BodyLight.xyz));
	float halo   = airMore.y * (1.0 - past) * (1.0 - past) * (1.0 - inside) * haloOn * (1.0 - BodyUp.w) * step(0.5, airClear.w) * step(1.0001, haloLook.w);

	return colour + haloLook.rgb * BodyAcross.w * rimLit * halo;
}
