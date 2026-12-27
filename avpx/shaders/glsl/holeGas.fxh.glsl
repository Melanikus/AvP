// holeGas.fxh.glsl: How bright the turning gas of a black hole's disc is at one pixel, read from a picture of rings made in code; each ring turns a whole number of times so the gas never jumps.
// This is the GLSL (OpenGL 3.3 core) twin of avpx/shaders/hlsl/holeGas.fxh, which says the maths and the reasons. Compared by a script: every number other than 0 and 1 is in both files the same number of times (the 0s and 1s differ only where the GLSL conventions need them).
// Without it, the gas of a black hole's disc would be an even glow with nothing to show that it turns.
// Taken in by #include in editorHoleBall.psh.glsl, lightHole.psh.glsl, lightSkyHoleBody.psh.glsl.
// Written 2026-12-15 for the AvP port.
//
// HOW IT IS TAKEN IN. The HLSL file is taken in by holeLook.fxh, after holeLook's own numbers, which it uses (kHoleFlat, kGasFrom). A file
// taken in can't take in another here (render_gl.cpp, THE RULES FOR A GLSL FILE), so the shader takes in holeLook.fxh first and this file
// after it: holeLook.fxh.glsl says HoleGasHere's name and words ahead of its body, which is here.
//
// WHAT DIFFERS FROM THE HLSL, and why:
// - The picture by register: the HLSL's HoleGas (s7) is Tex7.
// - It is read where the HLSL reads it, with no turning over. The gas picture is made in code and sent to the card row by row (avpx/game/weather-water/hole_gas.h),
//   so its first row is at the bottom of OpenGL's picture, the place 0 down, as it is at the top of Direct3D's, the place 0 down: the same
//   place reads the same texel on both. (Pictures OpenGL drew itself are another matter: lightShapes.fxh.glsl's Picture turns those over.)
// - atan2 is GLSL's atan with two numbers, and frac is fract.

uniform sampler2D Tex7;   // HoleGas, register(s7): red the streaks (128 for none), green the knots (0 for none), alpha 1. Tiled round, held across

// kGasRings: rings in the picture, from the inside out: avpx/game/weather-water/hole_gas.h's kRings, held to it by its test.
const float kGasRings       = 12.0;
// kGasRingsUnder: a hair under kGasRings, so the picture's outside edge still counts as its outside ring.
const float kGasRingsUnder  = 11.999;
// kGasAcross: the picture across, for each shadow radius out from kGasFrom: it reaches 4.3 radii out, to kGasTo.
const float kGasAcross      = 0.2326;
// kGasOuterAt: the outside ring's middle, in shadow radii: kGasFrom + 11.5 / 12 / kGasAcross, with 1.3.
const float kGasOuterAt     = 5.4201;
// kGasOuterTurns: how many times the outside ring goes round a turn.
const float kGasOuterTurns  = 3.0;
// kGasStreak: how strong the streaks are: 0.85 makes the gas from 0.15 to 1.85 as bright.
const float kGasStreak      = 0.85;
// kGasKnot: how much a full knot adds.
const float kGasKnot        = 1.2;

// bent and onDisc: holeLook.fxh's, the pixel's place on the disc's plane (bent.y not yet divided by kHoleFlat) and how far out it is.
// turned: how far the gas has turned, 0 to under 1
float HoleGasHere(vec2 bent, float onDisc, float turned)
{
	float around = atan(bent.y / kHoleFlat, bent.x) * 0.15915494;
	float across = clamp((onDisc - kGasFrom) * kGasAcross, 0.0, 1.0);
	float ring   = floor(across * kGasRingsUnder);
	float turns  = floor(kGasOuterTurns * pow((kGasFrom + (ring + 0.5) / (kGasRings * kGasAcross)) / kGasOuterAt, -1.5) + 0.5);
	vec4  gas    = textureLod(Tex7, vec2(around - turned * turns, across), 0.0);

	// 1, plus the streaks (red, 128 of 255 for none) times kGasStreak either way, plus the knots: one sum of four
	return dot(gas, vec4(2.0 * kGasStreak, kGasKnot, 0.0, 1.0 - kGasStreak * (256.0 / 255.0)));
}
