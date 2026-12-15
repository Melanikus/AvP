// holeGas.fxh.glsl: the gas turning round a black hole, for the OpenGL 3.3 core renderer. Written 2026-12-15 for the AvP port. It is
// shaders/holeGas.fxh (HLSL) line for line, and that file says what the picture holds, how it turns and why: change a number there and
// here together.
//
// HOW IT IS TAKEN IN. The HLSL file is taken in by holeLook.fxh, after holeLook's own numbers, which it uses (kHoleFlat, kGasFrom). A file
// taken in can't take in another here (render_gl.cpp, THE RULES FOR A GLSL FILE), so the shader takes in holeLook.fxh first and this file
// after it: holeLook.fxh.glsl says HoleGasHere's name and words ahead of its body, which is here.
//
// WHAT DIFFERS FROM THE HLSL, and why:
// - The picture by register: the HLSL's HoleGas (s7) is Tex7.
// - It is read where the HLSL reads it, with no turning over. The gas picture is made in code and sent to the card row by row (3dc/hole_gas.h),
//   so its first row is at the bottom of OpenGL's picture, the place 0 down, as it is at the top of Direct3D's, the place 0 down: the same
//   place reads the same texel on both. (Pictures OpenGL drew itself are another matter: lightShapes.fxh.glsl's Picture turns those over.)
// - atan2 is GLSL's atan with two numbers, and frac is fract.

uniform sampler2D Tex7;   // HoleGas, register(s7): red the streaks (128 for none), green the knots (0 for none), alpha 1. Tiled round, held across

const float kGasRings       = 12.0;
const float kGasRingsUnder  = 11.999;
const float kGasAcross      = 0.2326;
const float kGasOuterAt     = 5.4201;
const float kGasOuterTurns  = 3.0;
const float kGasStreak      = 0.85;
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
