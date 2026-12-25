// pulsarLook.fxh.glsl: A pulsar's own look at one place on its disc or round it: disc darker toward the edge, glow, two turning beams, and on a small ball the cells of its face; shared by the sky and the editor's ball.
// This is the GLSL (OpenGL 3.3 core) twin of avpx/shaders/hlsl/pulsarLook.fxh, which says the maths and the reasons. Compared by a script: every number other than 0 and 1 is in both files the same number of times (the 0s and 1s differ only where the GLSL conventions need them).
// Without it, the sky's pulsar and the editor's would each hold these sums and could look different.
// Taken in by #include in editorPulsarBall.psh.glsl, lightSkyPulsar.psh.glsl.
// Written 2026-12-15 for the AvP port.
//
// WHAT DIFFERS FROM THE HLSL, and why:
// - It reads the body's registers (BodyWay, BodyAcross, BodyUp, BodyColour, BodyAxis), which the shader that takes it in declares first, as
//   the HLSL's does.
// - saturate is clamp to 0 and 1, lerp is mix, and frac is fract.

// A PULSAR'S TWO BEAMS
const float kJetLength = 0.6;
// kJetThin: how wide a beam is at the star, in lengths of the look (times beams).
const float kJetThin   = 0.003;
// kJetWidens: how much wider it gets for each unit of look along it.
const float kJetWidens = 0.03;
// kJetBright: how bright a beam is at the star, times the star's colour.
const float kJetBright = 1.5;

// A STAR'S EDGE IS DARKER THAN ITS MIDDLE, and its glow
const float kStarEdge   = 0.6;
// kGlowReach: how far the glow reaches, in times the star's radius.
const float kGlowReach  = 3.0;
// kGlowBright: how bright the glow is at the star's edge, a share of the edge's light.
const float kGlowBright = 0.35;

// A STAR TOO SMALL TO SEE IS A SMALL BALL
const float kBallCells     = 4.0;
// kBallCellsDeep: how much light the noise takes from the brightest cell to the darkest, a share of the ball's light.
const float kBallCellsDeep = 0.25;

// The noise at a place: its square's four corners' numbers, blended on a smooth curve
float BallNoise(vec2 place)
{
	vec2 corner  = floor(place);
	vec2 inside  = place - corner;
	vec2 eased   = inside * inside * (3.0 - 2.0 * inside);
	vec4 mixed   = (corner.x + vec4(0.0, 1.0, 0.0, 1.0)) * 0.1031 + (corner.y + vec4(0.0, 0.0, 1.0, 1.0)) * 0.3713;
	vec4 once    = fract(mixed * (mixed * 53.17 + 13.71));
	vec4 numbers = fract((once + mixed) * (once * 71.13 + 31.7));

	return mix(mix(numbers.x, numbers.y, eased.x), mix(numbers.z, numbers.w, eased.x), eased.y);
}

// THE PULSAR'S LOOK at one place (the HLSL says what each word is). Gives the light: the disc, the glow round it and the beams, which only add
vec3 PulsarLook(vec3 ray, float toward, vec2 onDisc, float fromMiddle, float inside, float toEye, float ball, float beams)
{
	// A STAR: its disc, darker toward its edge, and its glow round it
	float edge = 1.0 - kStarEdge * (1.0 - toEye);
	float past = clamp((fromMiddle - 1.0) / (kGlowReach - 1.0), 0.0, 1.0);
	float glow = kGlowBright * (1.0 - past) * (1.0 - past);

	// its two beams: how far this pixel is along their line on the sky from the star, and how far off it
	vec3  jetOnSky = BodyAxis.xyz - BodyWay.xyz * dot(BodyAxis.xyz, BodyWay.xyz);
	float jetShows = length(jetOnSky);
	vec3  fromStar = ray - BodyWay.xyz * toward;
	float along    = dot(fromStar, jetOnSky / max(jetShows, 0.0001));
	float offJet   = length(fromStar - jetOnSky / max(jetShows, 0.0001) * along);
	// never under a millionth (the HLSL says why)
	float jetWide  = max(kJetThin * beams + kJetWidens * abs(along), 0.000001);
	float jets     = step(0.0001, beams) * kJetBright * exp(-(offJet * offJet) / (jetWide * jetWide)) * exp(-abs(along) / (kJetLength * beams * jetShows + 0.0001));

	// a small ball's face: the noise on the disc, turned so its "up" is the way the beams point on the sky
	vec2  beamOnDisc = vec2(dot(jetOnSky, BodyAcross.xyz), -dot(jetOnSky, BodyUp.xyz));
	vec2  turnTo     = (dot(beamOnDisc, beamOnDisc) > 0.000001) ? normalize(beamOnDisc) : vec2(1.0, 0.0);
	vec2  onFace     = vec2(turnTo.y * onDisc.x - turnTo.x * onDisc.y, dot(onDisc, turnTo)) * kBallCells;
	float cells      = 1.0 + ball * kBallCellsDeep * (BallNoise(onFace + 17.37) - 0.5);

	return BodyColour.rgb * BodyAcross.w * (inside * edge * cells + (1.0 - inside) * glow + jets);
}
