// holeGas.fxh: the gas turning round a black hole, for holeLook.fxh (the hole's own look, lightHole.psh's and the level editor's Sky
// Map's). Written 2026-12-06 for the AvP port.
//
// The gas is a picture made in code (avpx/game/weather-water/hole_gas.h says what is in it and why), put on sampler s7 (s6 is the copy of the
// frame the sky's bending reads). HoleGasHere gives how bright the gas is at one pixel of the disc, about 1 on average, from nearly black in its
// gaps to nearly twice as bright in its streaks and more in its knots: the gas's light is multiplied by it. It reads the picture once.
//
// WHERE ON THE DISC A PIXEL IS. holeLook.fxh has already found where this pixel's look, bent round the hole, meets the disc: bent.x
// across and bent.y / kHoleFlat deep (far side up), on the disc's own flat plane, and onDisc, how far that is from the middle. The
// picture is read round the disc by the angle there, and out across it from where the gas starts (kGasFrom) to where it ends
// (kGasTo), so its streaks run all the way out. The near half in front of the hole and the far half in its arch are read the same
// way, being one disc.
//
// HOW IT TURNS. The picture is kGasRings rings from the inside out, and each slides round a whole number of times while the gas turns
// once (Hole.x from 0 to just under 1), so when the turn comes round to 0 every ring is back where it was, and nothing jumps. How many
// times: by the law the planets keep (Kepler's third), a ring twice as far out goes round 2.8 times slower: the ring's middle over the
// outside ring's middle, to the power -1.5, times the outside ring's turns, rounded to a whole number. From the inside out that is 21,
// 15, 12, 9, 8, 6, 5, 5, 4, 4, 3 and 3 times a turn, one turn every 30 seconds. The gas slides toward a larger angle: across the
// front from left to right, over the top from right to left, so it comes toward us on the left, the side holeLook.fxh's beam
// makes brighter.
//
// Real versus picked: the law of the speeds is real; rounding them to whole numbers, the outside ring's 3 turns, how many rings there
// are and how strong the streaks and knots are, are picked for the look.

sampler2D HoleGas : register(s7);    // the gas: red the streaks (128 for none), green the knots (0 for none), alpha 1. Tiled round, held across

static const float kGasRings       = 12.0f;     // rings in the picture, from the inside out: avpx/game/weather-water/hole_gas.h's kRings, held to it by its test
static const float kGasRingsUnder  = 11.999f;   // a hair under kGasRings, so the picture's outside edge still counts as its outside ring
static const float kGasAcross      = 0.2326f;   // the picture across, for each shadow radius out from kGasFrom: it reaches 4.3 radii out, to kGasTo
static const float kGasOuterAt     = 5.4201f;   // the outside ring's middle, in shadow radii: kGasFrom + 11.5 / 12 / kGasAcross, with 1.3
static const float kGasOuterTurns  = 3.0f;      // how many times the outside ring goes round a turn
static const float kGasStreak      = 0.85f;     // how strong the streaks are: 0.85 makes the gas from 0.15 to 1.85 as bright
static const float kGasKnot        = 1.2f;      // how much a full knot adds

// HoleGasHere: how bright the gas is at one pixel of the black hole's disc, about 1 on average (see the head of this file), for the
// hole's look to multiply the gas's light by. Takes bent and onDisc, holeLook.fxh's: the pixel's place on the disc's plane (bent.y not yet
// divided by kHoleFlat) and how far out it is (in shadow radii); and turned, how far the gas has turned, 0 to under 1 (the sky's Hole.x).
// Needs holeLook.fxh's kHoleFlat and kGasFrom, so holeLook.fxh must put them before it takes this file in. Nothing here comes from outside
// the running game, and no input is refused: the position on the picture is held to its edges by saturate, where across is made.
float HoleGasHere(float2 bent, float onDisc, float turned)
{
    float  around = atan2(bent.y / kHoleFlat, bent.x) * 0.15915494f;
    float  across = saturate((onDisc - kGasFrom) * kGasAcross);
    float  ring   = floor(across * kGasRingsUnder);
    float  turns  = floor(kGasOuterTurns * pow((kGasFrom + (ring + 0.5f) / (kGasRings * kGasAcross)) / kGasOuterAt, -1.5f) + 0.5f);
    float4 gas    = tex2Dlod(HoleGas, float4(around - turned * turns, across, 0.0f, 0.0f));

    // 1, plus the streaks (red, 128 of 255 for none) times kGasStreak either way, plus the knots: one sum of four
    return dot(gas, float4(2.0f * kGasStreak, kGasKnot, 0.0f, 1.0f - kGasStreak * (256.0f / 255.0f)));
}
