// lightSkyAurora.psh.glsl: Draws the aurora over a world with a magnetic field: gathers the light of curtains in a shell round the world along each sky pixel's look, added to the sky; on a world whose air is the pulsar's shield also draws thin crawling lines of light over the whole sky.
// This is the GLSL (OpenGL 3.3 core) twin of avpx/shaders/hlsl/lightSkyAurora.psh, which says the maths and the reasons. Compared by a script: every number other than 0 and 1 is in both files the same number of times (the 0s and 1s differ only where the GLSL conventions need them).
// Without it, a world with a magnetic field would have a plain night sky and a shield's threads could not be seen.
// Loaded by avpx/renderer/opengl/render_gl.cpp, which reads avpx/shaders/glsl/lightSkyAurora.psh.glsl for the effect lightSkyAurora (made in avpx/renderer/shared/render_start.cpp).
// Written 2026-12-15 for the AvP port.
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

// THE REGISTERS (avpx/game/weather-water/sun_light.cpp, DrawTheAurora), every way as the camera sees it, one unit long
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
// kSpeed: how many times faster everything drifts (a whole number, so the clock's round still joins up).
const float kSpeed      = 1.0;
// kReachKm: how high the curtains reach, the shell's top, in km (aurora_sums.h's kTopKm).
const float kReachKm    = 250.0;

// The shell's heights, and how bright each height's colour is drawn
const float kFringeKm     = 100.0;
// kMiddleKm: the shell's middle height in km, where the middle colour is (aurora_sums.h's kMiddleKm).
const float kMiddleKm     = 150.0;
// kFringeBright: how bright the lower edge's colour is drawn.
const float kFringeBright = 0.55;
// kMiddleBright: how bright the middle's colour is drawn (the brightest).
const float kMiddleBright = 1.00;
// kTopBright: how bright the top's colour is drawn.
const float kTopBright    = 0.45;

// HOW THE LIGHT GOES UP THE SHELL
const float kEdgeSoftKm = 8.0;
// kFadeKm: above the brightest height the light falls to about a third every this many km.
const float kFadeKm     = 70.0;

// THE GATHERING
const int   kSteps  = 40;
// kStepKm: the km one step stands for in a look straight up; each step counts for the km it stands for over this.
const float kStepKm = 25.0;

// THE SHEETS
const float kSheetsAcross = 3.0;
// kSheetsSharp: how thin the sheets are (the wave to this power).
const float kSheetsSharp  = 12.0;
// kSheetsGap: how much light is left between the sheets.
const float kSheetsGap    = 0.05;

// THE RAYS
const float kRaysA     = 97.0;
// kRaysB: how many turns round the pole the second ray wave makes (a whole number, not in step with kRaysA).
const float kRaysB     = 173.0;
// kRaysSharp: how sharp the rays are (the wave to this power).
const float kRaysSharp = 2.5;
// kRaysFloor: the light left between the rays.
const float kRaysFloor = 0.35;
// kRaysLift: how much brighter the streaks are drawn, so the ribbon's light on the whole stays about what it was.
const float kRaysLift  = 2.4;
// kRaysApart: the golden angle, in radians: no two sheets' rays start alike.
const float kRaysApart = 2.39996;

// THE CURTAINS' DRIFT
const float kTurnsTo1000 = 6.2831853 / 1000.0;

// THE SHIELD'S THREADS and THE SHIELD'S HEIGHT
const float kThreadsKm      = 1500.0;
// kThreadCellKm: how wide one cell of the threads' noise is on the shell, in km (9 km at 150 km up, scaled to kThreadsKm).
const float kThreadCellKm   = 9.0 * kThreadsKm / 150.0;
// kThreadBend: how far the finer noise bends the lines, in cells.
const float kThreadBend     = 0.22;
// kThreadGlow: how much wider the glow is than the thread.
const float kThreadGlow     = 2.5;
// kThreadGlowPart: how bright the glow is against the thread.
const float kThreadGlowPart = 0.6;
// kPocketSoft: over how much of the pockets' noise a pocket's edge fades in.
const float kPocketSoft     = 0.12;
// kPocketsKm: how wide one cell of the pockets' noise is, in km: as wide as when the threads were drawn ten times coarser, so a pocket holds many threads (260 km at 150 km up).
const float kPocketsKm      = 260.0 * kThreadsKm / 150.0;
// kOutsidePockets: how bright the threads are outside the pockets, against inside: dimmer, never gone, so the net covers the whole sky with no gaps or cuts.
const float kOutsidePockets = 0.35;
// kRidgeACell: the net covers the whole sky with no gaps or cuts about how much the ridge climbs over one cell, near its top.
const float kRidgeACell     = 3.0;
// kThreadsFarFrom: from how many cells a pixel spans the threads fade into their own average glow (kFarThread, kFarGlow), all of it at twice that: past it they would be finer than a pixel.
const float kThreadsFarFrom = 0.25;
// THE DOME DOWN TO THE HORIZON
const float kFarThread      = 0.12;
// kFarGlow: how bright the average glow of far threads is.
const float kFarGlow        = 0.25;
// kFarLit: how much of the far threads' average glow is lit, as the pockets are on the whole.
const float kFarLit         = 0.6;
// kSlantMost: the most a slantwise look multiplies the glow.
const float kSlantMost      = 2.0;
// THE THREADS' COLOUR
const vec3  kArcCore        = vec3(1.60, 1.85, 2.00);
// kArcGlow: the threads' glow colour, an electric blue (red, green, blue, over 1 for white-hot).
const vec3  kArcGlow        = vec3(0.20, 0.60, 1.50);
// THE SECOND LAYER: the HLSL's nine numbers in its order, used as v * M (above)
const mat3  kTurnedGrid     = mat3(0.7828, -0.4820, 0.3937,
                                   0.5488, 0.8329, -0.0715,
                                   -0.2935, 0.2721, 0.9164);
// kTurnedFiner: how much finer the second noise grid is than the first.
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

// Color: the pixel's colour, as the pixel shader gives it.
out vec4 Color;

// main: gives the aurora's light for one sky pixel (alpha 0, added to the frame): gathers the oval's light along the look through the shell, and, on a world with a shield, the threads' arc light; a pixel that is not sky (something was drawn there) gives nothing (clip), and one under the horizon fades out.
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
