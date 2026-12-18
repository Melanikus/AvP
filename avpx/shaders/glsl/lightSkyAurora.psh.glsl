// lightSkyAurora.psh.glsl: the aurora over a world with a magnetic field, and a shield's threads, on the sky, for the OpenGL 3.3 core renderer.
// Written 2026-12-15 for the AvP port. It is shaders/lightSkyAurora.psh (HLSL) line for line, and that file says what it draws, how and why:
// change a number there and here together.
//
// WHAT DIFFERS FROM THE HLSL, and why:
// - Only on sky. The HLSL throws a pixel of wall away first (clip) and works out the threads' slope across the screen (fwidth) after. OpenGL
//   leaves a slope undefined beside a pixel already thrown away (lightShapes.fxh.glsl says the same of LightShape), so here the look and its
//   slope are worked out first, over every pixel, and a pixel of wall is thrown away after. What is drawn is the same.
// - The second grid's turn. HLSL's float3x3(nine numbers) lists them a row at a time, and mul(M, v) dots each row with v; GLSL's mat3 lists
//   them a column at a time. So the same nine numbers, in the same order, are used as v * M here, which dots each of those columns with v:
//   the HLSL's mul(kTurnedGrid, bent).
// - fwidth is GLSL's fwidth; atan2(y, x) is atan(y, x), lerp is mix, frac is fract, saturate is clamp to 0 and 1.
// - Direct3D draws this pass with its alpha test off (pixel_lights.cpp, SetRectangleState), so the colour goes out as it is, with no AlphaTested.

#include "lightShapes.fxh"

// THE REGISTERS (3dc/sun_light.cpp, DrawTheAurora), every way as the camera sees it, one unit long
uniform vec4 SkyUp;      // register(c1): .xyz which way is up. .w the world's radius, in km
uniform vec4 Pole;       // register(c2): .xyz the way to the field's north pole. .w the clock, in seconds, 0 to under 1000
uniform vec4 Noon;       // register(c3): .xyz square to the pole, toward the star. .w how bright the aurora is drawn
uniform vec4 Top;        // register(c4): .rgb its top's colour. .w how far the oval is from the pole on the night side, in radians
uniform vec4 Middle;     // register(c5): .rgb its middle's colour. .w how far on the day side, in radians
uniform vec4 Fringe;     // register(c6): .rgb its lower edge's colour. .w how far the oval's light reaches each side, in radians
uniform vec4 PoleSide;   // register(c7): .xyz square to both the pole and Noon. .w how bright the shield's threads are drawn; 0 for none
uniform vec4 Threads;    // register(c8): .x how thin, .y where the lit pockets begin, .z how much they flicker

// THE KNOBS
const float kBrightness = 1.0;
const float kSpeed      = 1.0;
const float kReachKm    = 250.0;

// The shell's heights, and how bright each height's colour is drawn
const float kFringeKm     = 100.0;
const float kMiddleKm     = 150.0;
const float kFringeBright = 0.55;
const float kMiddleBright = 1.00;
const float kTopBright    = 0.45;

// HOW THE LIGHT GOES UP THE SHELL
const float kEdgeSoftKm = 8.0;
const float kFadeKm     = 70.0;

// THE GATHERING
const int   kSteps  = 40;
const float kStepKm = 25.0;

// THE SHEETS
const float kSheetsAcross = 3.0;
const float kSheetsSharp  = 12.0;
const float kSheetsGap    = 0.05;

// THE RAYS
const float kRaysA     = 97.0;
const float kRaysB     = 173.0;
const float kRaysSharp = 2.5;
const float kRaysFloor = 0.35;
const float kRaysLift  = 2.4;
const float kRaysApart = 2.39996;

// THE CURTAINS' DRIFT
const float kTurnsTo1000 = 6.2831853 / 1000.0;

// THE SHIELD'S THREADS and THE SHIELD'S HEIGHT
const float kThreadsKm      = 1500.0;
const float kThreadCellKm   = 9.0 * kThreadsKm / 150.0;
const float kThreadBend     = 0.22;
const float kThreadGlow     = 2.5;
const float kThreadGlowPart = 0.6;
const float kPocketSoft     = 0.12;
const float kPocketsKm      = 260.0 * kThreadsKm / 150.0;
const float kOutsidePockets = 0.35;
const float kRidgeACell     = 3.0;
const float kThreadsFarFrom = 0.25;
// THE DOME DOWN TO THE HORIZON
const float kFarThread      = 0.12;
const float kFarGlow        = 0.25;
const float kFarLit         = 0.6;
const float kSlantMost      = 2.0;
// THE THREADS' COLOUR
const vec3  kArcCore        = vec3(1.60, 1.85, 2.00);
const vec3  kArcGlow        = vec3(0.20, 0.60, 1.50);
// THE SECOND LAYER: the HLSL's nine numbers in its order, used as v * M (above)
const mat3  kTurnedGrid     = mat3(0.7828, -0.4820, 0.3937,
                                   0.5488, 0.8329, -0.0715,
                                   -0.2935, 0.2721, 0.9164);
const float kTurnedFiner    = 1.13;

// A number with no pattern the eye finds, 0 to 1, for four corners at once
vec4 ShieldMix(vec4 x, vec4 y, float z)
{
	vec4 mixed = x * (y + 33.33) + y * (z + 33.33) + z * (x + 33.33);

	return fract((x + y + 2.0 * mixed) * (z + mixed));
}

// The noise at a place on the shell, 0 to 1
float ShieldNoise(vec3 place)
{
	vec3  corner = floor(place);
	vec3  inside = place - corner;
	vec3  eased  = inside * inside * (3.0 - 2.0 * inside);
	vec4  x      = fract((corner.x + vec4(0.0, 1.0, 0.0, 1.0)) * 0.1031);
	vec4  y      = fract((corner.y + vec4(0.0, 0.0, 1.0, 1.0)) * 0.1137);
	vec2  z      = fract((corner.z + vec2(0.0, 1.0)) * 0.0973);
	vec4  nearN  = ShieldMix(x, y, z.x);
	vec4  farN   = ShieldMix(x, y, z.y);
	float low    = mix(mix(nearN.x, nearN.y, eased.x), mix(nearN.z, nearN.w, eased.x), eased.y);
	float high   = mix(mix(farN.x, farN.y, eased.x), mix(farN.z, farN.w, eased.x), eased.y);

	return mix(low, high, eased.z);
}

// How much of the shield's threads' light is where the look meets the shell's middle: .x the cores, .y their glow
vec2 ShieldThreadsAt(vec3 there, float pixelCells, float slant)
{
	vec3 place = vec3(dot(there, Noon.xyz), dot(there, PoleSide.xyz), dot(there, Pole.xyz)) * ((SkyUp.w + kThreadsKm) / kThreadCellKm);

	// the crawl
	float clock = Pole.w * kSpeed;
	float a     = clock * kTurnsTo1000 * 70.0;
	float b     = clock * kTurnsTo1000 * 110.0;
	vec3  crawl = vec3(cos(a), sin(a), cos(b)) * 0.6;

	// the jag
	vec3  fine  = place * 7.3 - crawl * 2.0;
	vec3  bend  = (ShieldNoise(fine) - 0.5) * vec3(0.8, 0.6, -0.7);
	vec3  bent  = place + crawl + bend * kThreadBend;
	float both  = 0.5 * (ShieldNoise(bent) + ShieldNoise((bent * kTurnedGrid) * kTurnedFiner + 57.1));
	float ridge = 1.0 - abs(2.8 * (both - 0.5));

	// the thread and its glow
	float thin   = max(Threads.x, kRidgeACell * 0.75 * pixelCells);
	float thread = smoothstep(1.0 - thin, 1.0, ridge);
	float glow   = smoothstep(1.0 - thin * kThreadGlow, 1.0, ridge);

	// the pockets, and each one's flicker
	float pockets = ShieldNoise(place * (kThreadCellKm / kPocketsKm) - crawl * 0.5 + 101.3);
	float lit     = mix(kOutsidePockets, 1.0, smoothstep(Threads.y, Threads.y + kPocketSoft, pockets));
	float flicker = 1.0 - Threads.z * (0.5 + 0.5 * sin(clock * kTurnsTo1000 * 2000.0 + pockets * 40.0));

	// and toward the horizon, their average glow
	float near = clamp(2.0 - pixelCells / kThreadsFarFrom, 0.0, 1.0);

	return mix((kFarLit * slant) * vec2(kFarThread, kThreadGlowPart * kFarGlow), (lit * flicker) * vec2(thread, kThreadGlowPart * glow * glow), near);
}

// How far along the look, in km, it meets the shell heightKm up
float AlongTo(float rise, float heightKm)
{
	return -rise + sqrt(max(rise * rise + heightKm * (2.0 * SkyUp.w + heightKm), 0.0));
}

// How much of the oval's light is at a place in the shell
float OvalAt(vec3 there)
{
	float toPole   = dot(there, Pole.xyz);
	float fromPole = acos(clamp(abs(toPole), 0.0, 1.0));
	vec3  roundIt  = there - Pole.xyz * toPole;
	float turn     = atan(dot(roundIt, PoleSide.xyz), dot(roundIt, Noon.xyz));

	// the night side
	float night = 0.5 - 0.5 * cos(turn);
	float oval  = mix(Middle.w, Top.w, night);

	// its folds
	float clock = Pole.w * kSpeed;
	oval += Fringe.w * 0.6 * sin(turn * 5.0 + clock * kTurnsTo1000 * 3.0) + Fringe.w * 0.3 * sin(turn * 11.0 - clock * kTurnsTo1000 * 7.0);

	float off  = (fromPole - oval) / max(Fringe.w, 0.0001);
	float band = exp(-off * off);

	// its sheets
	float across = off * kSheetsAcross + 2.5 * sin(turn * 5.0 + clock * kTurnsTo1000 * 4.0) +
	               1.2 * sin(turn * 13.0 - clock * kTurnsTo1000 * 9.0);
	float sheet  = pow(0.5 + 0.5 * cos(across), kSheetsSharp);
	float which  = floor(across / 6.2831853 + 0.5);

	band *= kSheetsGap + (1.0 - kSheetsGap) * sheet;

	// its rays
	float start = which * kRaysApart;
	float waves = sin(turn * kRaysA + clock * kTurnsTo1000 * 60.0 + start) + sin(turn * kRaysB - clock * kTurnsTo1000 * 90.0 + start * 2.0);
	float rays  = kRaysFloor + (1.0 - kRaysFloor) * kRaysLift * pow(clamp(0.5 + 0.35 * waves, 0.0, 1.0), kRaysSharp);

	return band * rays * (0.25 + 0.75 * night);
}

out vec4 Color;

void main()
{
	vec2 screenPlace = ScreenPlace();
	vec4 place = PlaceOnPicture(screenPlace);

	// which way this pixel looks, and how far above the horizon
	vec3  ray   = normalize(PositionHere(screenPlace, 1.0));
	float up    = dot(ray, SkyUp.xyz);
	float above = smoothstep(-0.01, 0.02, up);
	float rise  = up * SkyUp.w;

	// where the look meets the threads' shell, how many cells of their noise one pixel spans there, and how slantwise: worked out over every
	// pixel, before any is thrown away (above)
	vec3  atMiddle   = normalize(SkyUp.xyz * SkyUp.w + ray * AlongTo(rise, kThreadsKm));
	float pixelCells = length(fwidth(atMiddle)) * ((SkyUp.w + kThreadsKm) / kThreadCellKm);
	float slant      = 1.0 / max(dot(ray, atMiddle), 1.0 / kSlantMost);

	// only on sky (above)
	if (0.5 - Picture(Tex2, place).a < 0.0)
	{
		discard;
	}

	// THE GATHERING
	float into   = AlongTo(rise, kFringeKm);
	float across = AlongTo(rise, kReachKm) - into;
	float own    = fract(52.9829189 * fract(dot(screenPlace, vec2(0.06711056, 0.00583715))));
	vec3  light  = vec3(0.0, 0.0, 0.0);
	float before = -1.0;

	for (int i = 0; i < kSteps; i++)
	{
		float share  = (float(i) + own) / float(kSteps);
		float along  = into + across * share * share;
		float stepKm = across * 2.0 * share / float(kSteps);
		vec3  at     = SkyUp.xyz * SkyUp.w + ray * along;
		float middle = sqrt(dot(at, at));
		float height = middle - SkyUp.w;

		// the height's colour
		vec3 colour = (height < kMiddleKm) ?
		              mix(Fringe.rgb * kFringeBright, Middle.rgb * kMiddleBright, clamp((height - kFringeKm) / (kMiddleKm - kFringeKm), 0.0, 1.0)) :
		              mix(Middle.rgb * kMiddleBright, Top.rgb * kTopBright, clamp((height - kMiddleKm) / (kReachKm - kMiddleKm), 0.0, 1.0));

		// the height's brightness
		float rising = clamp((height - kFringeKm) / kEdgeSoftKm, 0.0, 1.0);
		float bright = rising * exp(-max(height - kFringeKm - kEdgeSoftKm, 0.0) / kFadeKm);

		float here    = OvalAt(at / middle);
		float blended = (before < 0.0) ? here : 0.5 * (here + before);

		before = here;
		light += colour * (bright * blended * stepKm / kStepKm);
	}

	light *= Noon.w;

	// the shield's threads; none without a shield
	if (PoleSide.w > 0.0)
	{
		vec2 threads = PoleSide.w * ShieldThreadsAt(atMiddle, pixelCells, slant);

		light += kArcCore * threads.x + kArcGlow * threads.y;
	}

	Color = vec4(light * (kBrightness * above), 0.0);
}
