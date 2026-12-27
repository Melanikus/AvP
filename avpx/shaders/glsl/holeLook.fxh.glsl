// holeLook.fxh.glsl: The whole look of one black hole at one place: its shadow, its disc of glowing gas, the rim, the arch under, the brighter side and the soft glow; shared by the sky's hole shader and the editor's hole ball so both look alike.
// This is the GLSL (OpenGL 3.3 core) twin of avpx/shaders/hlsl/holeLook.fxh, which says the maths and the reasons. Compared by a script: every number other than 0 and 1 is in both files the same number of times (the 0s and 1s differ only where the GLSL conventions need them).
// Without it, the sky's black hole and the editor's would each hold these sums and could look different.
// Taken in by #include in editorHoleBall.psh.glsl, lightHole.psh.glsl, lightSkyHoleBody.psh.glsl.
// Written 2026-12-15 for the AvP port.
//
// WHAT DIFFERS FROM THE HLSL, and why:
// - The gas. The HLSL file takes in holeGas.fxh after its numbers. A file taken in can't take in another here (render_gl.cpp, THE RULES FOR
//   A GLSL FILE), so a shader takes in this file and then holeGas.fxh.glsl, and HoleGasHere's name and words are said here, ahead of its body
//   there, as GLSL allows: HoleLookAt calls it before the compiler has read it.
// - saturate is clamp to 0 and 1, and lerp is mix.

// kHoleFlat: The hole's numbers. All picked for the look. kLightBent is how strongly a look is bent: the far half's arch stands that number's square root of shadow radii out, so a little over 1 has it hug the shadow. how flat the disc looks: the sine of the angle we look along it from (10 degrees); the disc's depth is divided by it.
const float kHoleFlat     = 0.17;
// kGasFrom: where the gas starts and is brightest, in shadow radii from the hole's middle (holeGas.fxh reads it too).
const float kGasFrom      = 1.3;
// kGasTo: where the gas is gone, in shadow radii.
const float kGasTo        = 5.6;
// kGasBright: how bright the gas is at its brightest, times the colour the hole was given.
const float kGasBright    = 2.6;
// kLightBent: how strongly a look is bent toward the hole, no unit.
const float kLightBent    = 1.15;
// kHoleGlow: the soft glow at the hole's middle, were it not dark there.
const float kHoleGlow     = 0.50;
// kHoleGlowEnds: how fast it fades, for each shadow radius out along the disc.
const float kHoleGlowEnds = 0.30;
// kGasHot: The gas is hottest at its inner edge and cooler outward (HoleGasColour reads these two). The two colours are those of a body glowing at 3000 K (orange-gold) and at 1500 K (deep orange), as 255, 180, 107 and 255, 109, 0: redder than the heats the huge quiet hole's gas is worked to in avpx/game/weather-water/sun_light.h (A BLACK HOLE), 4000 K and 2000 K, picked for the look. They multiply the colour the hole was given.
const vec3  kGasHot  = vec3(1.0, 0.706, 0.420);
// kGasCool: the gas's colour at its outer edge, a deep orange (255, 109, 0 of 255), red, green, blue.
const vec3  kGasCool = vec3(1.0, 0.427, 0.000);

// holeGas.fxh.glsl's, said ahead of its body (above)
float HoleGasHere(vec2 bent, float onDisc, float turned);

// What HoleLookAt gives for one place
struct HoleLook
{
	float disc;       // how bright the disc's light is here, times its colour (HoleGasColour)
	float gas;        // how dense the gas is here, 0 to 1, after the shadow has hidden the far half behind it
	float inShadow;   // 1 in the shadow, 0 out of it, soft over its edge
	float onDisc;     // how far out on the disc's plane the bent look lands, in shadow radii
};

// onHole: the place, from the hole's middle in times the shadow's radius, the disc's tilt already in it. toward: how near the look is to the
// hole's own way (0 or under draws nothing). turned: how far the gas has turned, 0 to under 1. brighter: how much brighter than its own the
// disc is drawn, 0 for as it is
HoleLook HoleLookAt(vec2 onHole, float toward, float turned, float brighter)
{
	float holeR    = max(length(onHole), 0.001);
	float farSide  = clamp(0.5 + 2.0 * onHole.y / holeR, 0.0, 1.0);
	float inShadow = (1.0 - smoothstep(0.97, 1.03, holeR)) * step(0.0, toward);
	vec2  bent     = onHole * (1.0 - kLightBent * farSide * (1.0 - inShadow) / (holeR * holeR));
	float onDisc   = length(vec2(bent.x, bent.y / kHoleFlat));
	float gas      = smoothstep(kGasFrom - 0.3, kGasFrom, onDisc) * exp(-(onDisc - kGasFrom) / 1.5) * (1.0 - smoothstep(kGasTo - 1.0, kGasTo, onDisc));
	gas *= 1.0 - inShadow * step(0.0, onHole.y);
	// none on a look away from the hole (the HLSL says why)
	gas *= step(0.0, toward);
	float offRim   = (holeR - 1.04) / 0.03;
	float offUnder = (holeR - 1.2) / 0.07;
	float beam     = 1.0 - 0.5 * clamp(bent.x / max(onDisc, 0.001), -1.0, 1.0);
	float disc     = (exp(-offRim * offRim) + 0.6 * (1.0 - farSide) * exp(-offUnder * offUnder) * (1.0 - gas) + kGasBright * gas * beam * HoleGasHere(bent, onDisc, turned)) * step(0.0, toward);
	// the soft glow: widest along the disc, fading with the distance from the hole's middle, and none inside the shadow
	disc += kHoleGlow * exp(-kHoleGlowEnds * length(onHole * vec2(1.0, 2.5))) * (1.0 - inShadow) * step(0.0, toward);
	disc *= 1.0 + brighter;

	HoleLook hole;

	hole.disc     = disc;
	hole.gas      = gas;
	hole.inShadow = inShadow;
	hole.onDisc   = onDisc;

	return hole;
}

// The gas's colour onDisc out: hottest at its inner edge, cooler outward. The hole's own colour multiplies it
vec3 HoleGasColour(float onDisc)
{
	return mix(kGasHot, kGasCool, clamp((onDisc - kGasFrom) / 3.0, 0.0, 1.0));
}
