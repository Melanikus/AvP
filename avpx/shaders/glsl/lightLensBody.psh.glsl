// lightLensBody.psh.glsl: The pulsar of the black hole and pulsar pair, bent round the hole by its own lens and added to the frame: its ball read where the bend says and its beams found point by point.
// This is the GLSL (OpenGL 3.3 core) twin of avpx/shaders/hlsl/lightLensBody.psh, which says the maths and the reasons. Compared by a script: every number other than 0 and 1 is in both files the same number of times (the 0s and 1s differ only where the GLSL conventions need them).
// Without it, the pulsar of the black hole pair would not be bent round the hole, and its beams would pop in front of or behind it.
// Loaded by avpx/renderer/opengl/render_gl.cpp, which reads avpx/shaders/glsl/lightLensBody.psh.glsl for the effect lightLensBody (made in avpx/renderer/shared/render_start.cpp).
// Written 2026-12-15 for the AvP port.
//
// HOW IT IS DRAWN (light_passes.cpp, LightPasses_LensBody, as pixel_lights.cpp's PixelLights_LensBody asks Direct3D 9): the colours' picture on
// stage 2, the pulsar's own picture on 8, c1 to c7, ADDED onto the frame, red, green and blue only.
//
// WHAT DIFFERS FROM THE HLSL, and why:
// - Pictures by register: Colours (s2) is Tex2 (lightShapes.fxh.glsl) and BodyPicture (s8) Tex8. OpenGL drew both, so each is read at the
//   place the HLSL means (lightShapes.fxh.glsl, Picture).
// - The HLSL returns nothing on a wall pixel; here the colour is set to nothing and main returns, which adds the same.
// - saturate is clamp to 0 and 1, lerp is mix, and frac is fract.
// - Direct3D draws this pass with its alpha test off (pixel_lights.cpp, SetRectangleState), so the colour goes out as it is, with no AlphaTested.

#include "lightShapes.fxh"

uniform sampler2D Tex8;   // BodyPicture, register(s8): the pulsar's ball on its own picture, the screen's size, nothing else in it

uniform vec4 HoleWay;      // register(c1): .xyz the way TO the hole, as the camera sees it. .w the hole's shadow's radius, in radians
uniform vec4 HoleUp;       // register(c2): .xyz which way is up, as the camera sees it. .w the shadow's slant
uniform vec4 HoleEast;     // register(c3): .xyz one level way, for the hole's axes when it is straight overhead. .w how strongly the sky is bent
uniform vec4 Body;         // register(c4): .x the pulsar's f. .y how much the hole hides its ball. .z the seconds, under 1000. .w 1 with a ground
uniform vec4 BeamWay;      // register(c5): .xyz the way TO the pulsar, as the camera sees it. .w its beams' size; 0: no beams
uniform vec4 BeamAxis;     // register(c6): .xyz the way one of its beams points, as the camera sees it. .w how much f grows a shadow radius along it
uniform vec4 BeamColour;   // register(c7): .rgb the pulsar's colour. .w its f before it is held to 0 to 1

// lightBend.fxh's numbers, copied
const float kBodyBendRing      = 2.0;
// kBodyBendStrongest: the most the bend may be asked to be (a copy of lightBend.fxh's kBendStrongest).
const float kBodyBendStrongest = 4.0;
// kBodyBendEdge: the share of the screen over which the bend fades at its edge (a copy of lightBend.fxh's kBendEdge).
const float kBodyBendEdge      = 0.03;
// kBodyLeast: the least a sum divides by, so none divides by 0.
const float kBodyLeast         = 0.0001;

// lightHole.psh's numbers for the shadow and the gas, copied
const float kBodyHoleFlat  = 0.17;
// kBodyGasFrom: where the hole's gas starts, in shadow radii (a copy of holeLook.fxh's kGasFrom).
const float kBodyGasFrom   = 1.3;
// kBodyGasTo: where the hole's gas is gone, in shadow radii (a copy of holeLook.fxh's kGasTo).
const float kBodyGasTo     = 5.6;
// kBodyLightBent: how strongly a look is bent toward the hole (a copy of holeLook.fxh's kLightBent).
const float kBodyLightBent = 1.15;
// kBodyGasThick: how much the gas hides what is behind it, at its densest (a copy of lightHole.psh's kGasThick).
const float kBodyGasThick  = 1.5;

// kBodyCoverRamp: how far behind the hole a point must be (f) for the shadow and gas to hide it all: they hide from nothing at f 0 to all of it here (avpx/game/weather-water/pulsar_lens.h, PulsarLens::kCoverRamp: the same number).
const float kBodyCoverRamp = 0.05;

// sunPass.fxh's A PULSAR'S JETS, its numbers
const float kBeamLength = 0.6;
// kBeamThin: how thin a jet is at the star, in its own distances (as pulsarLook.fxh's kJetThin).
const float kBeamThin   = 0.003;
// kBeamBright: how bright a jet's core is, times the star's colour (as pulsarLook.fxh's kJetBright).
const float kBeamBright = 1.5;

// THE JETS AS CONES
const float kConeTan      = 0.105;
// kCoreSharp: how narrow the white core is: its light falls to a third a quarter of the way out to the cone's edge.
const float kCoreSharp    = 16.0;
// kSheathBright: the sheath's light against the core's.
const float kSheathBright = 0.5;
// kSheath: the sheath's colour, a lavender blue-violet (0.62, 0.55, 1.0), red, green, blue.
const vec3  kSheath       = vec3(0.62, 0.55, 1.0);
// kJetEndsFrom: the jet starts to fade out whole at this many of its lengths.
const float kJetEndsFrom  = 2.0;
// kJetEndsAt: the jet is gone at this many of its lengths.
const float kJetEndsAt    = 4.0;
// kChurnDeep: how far the noise moves the cone's edge in and out, as a share of its width.
const float kChurnDeep    = 0.6;
// kChurnAlong: noise cells along the jet for each pulsar distance.
const float kChurnAlong   = 40.0;
// kChurnAcross: noise cells across the jet.
const float kChurnAcross  = 3.0;
// kChurnFlow: how fast the streaming edge flows outward, in pulsar distances a second.
const float kChurnFlow    = 0.06;
// kBeaming: how much brighter the jet toward us is than the one away (a modest relativistic beaming, weaker than real).
const float kBeaming      = 0.6;

// The noise at a place (lightSkyPulsar.psh's BallNoise, copied)
float JetNoise(vec2 place)
{
	vec2 corner  = floor(place);
	vec2 inside  = place - corner;
	vec2 eased   = inside * inside * (3.0 - 2.0 * inside);
	vec4 mixed   = (corner.x + vec4(0.0, 1.0, 0.0, 1.0)) * 0.1031 + (corner.y + vec4(0.0, 0.0, 1.0, 1.0)) * 0.3713;
	vec4 once    = fract(mixed * (mixed * 53.17 + 13.71));
	vec4 numbers = fract((once + mixed) * (once * 71.13 + 31.7));

	return mix(mix(numbers.x, numbers.y, eased.x), mix(numbers.z, numbers.w, eased.x), eased.y);
}

// Color: the pixel's colour, as the pixel shader gives it.
out vec4 Color;

// main: gives the pulsar's light for this sky pixel (its ball read where the bend says, and its beams found by the lens's sums), hidden by the hole's shadow and gas as far as the pulsar is behind the hole; alpha 0, to be added to the frame. A wall pixel gives nothing.
void main()
{
	vec2 screenPlace = ScreenPlace();
	vec4 place  = PlaceOnPicture(screenPlace);
	vec4 colour = Picture(Tex2, place);

	// only over the sky: a wall in front hides the sky behind it
	if (colour.a >= 0.5)
	{
		Color = vec4(0.0, 0.0, 0.0, 0.0);
		return;
	}

	vec3  ray    = normalize(PositionHere(screenPlace, 1.0));
	float toward = dot(ray, HoleWay.xyz);
	float side   = step(0.0, toward);

	// the hole's two ways across the sky
	vec3 across = cross(HoleWay.xyz, HoleUp.xyz);
	across = (dot(across, across) > 0.000001) ? across : cross(HoleWay.xyz, HoleEast.xyz);
	vec3 holeX = normalize(across);
	vec3 holeY = cross(holeX, HoleWay.xyz);

	// where the look is round the hole, in shadow radii: raw as it is on the sky, onHole on the shadow's slant
	float radius = max(HoleWay.w, kBodyLeast);
	vec2  raw    = vec2(dot(ray, holeX), dot(ray, holeY)) / radius;
	vec2  onHole = vec2(raw.x, raw.y + HoleUp.w * raw.x);
	float far2   = dot(onHole, onHole);

	// THE BEND AT f 1 for this pixel
	float pull = clamp(HoleEast.w, 0.0, kBodyBendStrongest) * kBodyBendRing * kBodyBendRing / max(far2, 1.0) * side;

	// ---- THE BALL: its own picture, read once where the pulsar's own f says
	float pulled   = pull * clamp(Body.x, 0.0, 1.0);
	vec2  movedRaw = -raw * pulled;
	vec3  bentRay  = normalize(ray + (holeX * movedRaw.x + holeY * movedRaw.y) * radius);
	float ahead    = max(bentRay.z, 0.001);
	vec2  onView   = bentRay.xy / (ahead * max(Screen.zw, 0.001));
	vec4  places   = PlacesOfLook(onView);
	float inside   = clamp(min(min(places.z, 1.0 - places.z), min(places.w, 1.0 - places.w)) / kBodyBendEdge, 0.0, 1.0) * step(0.001, bentRay.z);
	vec3  ball     = Picture(Tex8, vec4(clamp(places.xy, 0.0, 1.0), 0.0, 0.0)).rgb * inside;

	// ---- THE BEAMS, each point at its own distance behind the hole
	vec2  pulsar   = vec2(dot(BeamWay.xyz, holeX), dot(BeamWay.xyz, holeY)) / radius;
	vec3  beamSky  = BeamAxis.xyz - BeamWay.xyz * dot(BeamAxis.xyz, BeamWay.xyz);
	float shows    = length(beamSky);
	vec2  alongWay = vec2(dot(beamSky, holeX), dot(beamSky, holeY));
	alongWay = alongWay / max(length(alongWay), kBodyLeast);
	float fAt      = BeamColour.w;
	float slope    = BeamAxis.w;

	// the three answers: in front, between, past the farthest
	float sFront   = dot(raw - pulsar, alongWay);
	float sFar     = dot(raw * (1.0 - pull) - pulsar, alongWay);
	float under    = 1.0 + pull * slope * dot(raw, alongWay);
	float sBetween = dot(raw * (1.0 - pull * fAt) - pulsar, alongWay) / ((abs(under) > kBodyLeast) ? under : kBodyLeast);
	float fBetween = fAt + slope * sBetween;

	// the one that agrees with its own f
	float useFront   = step(fAt + slope * sFront, 0.0);
	float useBetween = step(0.0, fBetween) * step(fBetween, 1.0);
	float s          = (useBetween > 0.5) ? sBetween : ((useFront > 0.5) ? sFront : sFar);
	float f          = clamp(fAt + slope * s, 0.0, 1.0);

	// the place on the sky behind the hole this pixel sees, and how far it is from the beam's line, across it and along it
	vec2  seen  = raw * (1.0 - pull * f) - pulsar;
	float along = dot(seen, alongWay);
	float off   = length(seen - alongWay * along);

	// THE JET THERE, A CONE
	float awayNow  = dot(BeamAxis.xyz, BeamWay.xyz) * ((along >= 0.0) ? 1.0 : -1.0);
	float alongOn  = abs(along) * radius;
	float offOn    = off * radius;
	float outAlong = alongOn / max(shows, 0.05);
	float nearer   = max(1.0 + outAlong * awayNow, 0.2);
	float halfWide = max((kBeamThin * BeamWay.w + outAlong * kConeTan) / nearer, 1e-6);
	float fromAxis = offOn / halfWide;

	// its soft, streaming edge
	float churn  = JetNoise(vec2((outAlong - Body.z * kChurnFlow) * kChurnAlong, fromAxis * kChurnAcross + ((along >= 0.0) ? 0.0 : 7.3)));
	float edge   = fromAxis * (1.0 + kChurnDeep * (churn - 0.5));
	float sheath = exp(-2.0 * edge * edge);
	float core   = exp(-kCoreSharp * fromAxis * fromAxis);

	// brightest at the star, falling along it and fading out whole at its far end; brighter coming at us; only on the hole's side; cut at the
	// horizon
	float length1 = kBeamLength * BeamWay.w + kBodyLeast;
	float falls   = exp(-outAlong / length1) * (1.0 - smoothstep(kJetEndsFrom * length1, kJetEndsAt * length1, outAlong));
	float beaming = 1.0 - kBeaming * clamp(awayNow, -1.0, 1.0);
	float above   = clamp(smoothstep(-0.01, 0.01, dot(ray, HoleUp.xyz)) + 1.0 - Body.w, 0.0, 1.0);
	float jetsOn  = step(kBodyLeast, BeamWay.w) * kBeamBright * falls * beaming * side * above;
	vec3  beams   = jetsOn * (BeamColour.rgb * core + kSheath * (kSheathBright * sheath * (1.0 - core)));

	// ---- HIDDEN BEHIND THE HOLE: the shadow, and the gas by its density
	float holeR    = max(length(onHole), 0.001);
	float inShadow = (1.0 - smoothstep(0.97, 1.03, holeR)) * side;
	float farSide  = clamp(0.5 + 2.0 * onHole.y / holeR, 0.0, 1.0);
	vec2  onPlane  = onHole * (1.0 - kBodyLightBent * farSide / (holeR * holeR));
	float onDisc   = length(vec2(onPlane.x, onPlane.y / kBodyHoleFlat));
	float gas      = smoothstep(kBodyGasFrom - 0.3, kBodyGasFrom, onDisc) * exp(-(onDisc - kBodyGasFrom) / 1.5) *
	                 (1.0 - smoothstep(kBodyGasTo - 1.0, kBodyGasTo, onDisc)) * (1.0 - inShadow * farSide);
	float covers   = 1.0 - exp(-kBodyGasThick * clamp(gas, 0.0, 1.0));

	// the ball as far as the pulsar is behind; each beam point as far as it is
	float ballBehind = clamp(Body.y, 0.0, 1.0);
	float beamBehind = smoothstep(0.0, kBodyCoverRamp, f);
	vec3  light      = ball * (1.0 - inShadow * ballBehind) * (1.0 - covers * ballBehind) +
	                   beams * (1.0 - inShadow * beamBehind) * (1.0 - covers * beamBehind);

	Color = vec4(light, 0.0);
}
