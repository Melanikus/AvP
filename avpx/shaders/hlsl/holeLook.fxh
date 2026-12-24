// holeLook.fxh: A BLACK HOLE'S OWN LOOK at one place round it: its dark shadow, its disc of glowing gas (the near half, the far half's
// arch, the rim, the arch under, the brighter side) and the soft glow round it. Shared by lightHole.psh, the hole for a sun on the sky,
// and editorHoleBall.psh, a hole in the level editor's Sky Map, so the two always look the same. Moved here out of lightHole.psh on
// 2026-12-08 (fxc's bytecode of lightHole.psh is the same, byte for byte, before and after, at /O1 and at /O3). Written 2026-12-08 for
// the AvP port.
// and editorHoleBall.psh, a hole in the level editor's Sky Map, so the two always look the same.
//
// THE BLACK HOLE (asked for 2026-12-06). A black hole is seen by what it does to light. Round it lies a flat, wide disc of glowing gas,
// like Saturn's rings, and we look from a little above the disc's plane.
//   - THE SHADOW: the round dark middle, from which no light comes. Real. Across it only the near half shows, where it is (no look
//     inside the shadow is bent, and all of the far half is hidden there). (Changed 2026-12-14, a fix: inside the shadow a look near
//     the middle was bent so hard it came out on the other side, and read the disc there mirrored; where the far half fades in, part of
//     that showed as two short bright arcs over the near half, asked about that day: "why does our blackhole have eyebrows?".)
//     inside the shadow is bent, and all of the far half is hidden there: a look near the middle would be bent so hard it came out on
//     the other side and read the disc there mirrored, and where the far half fades in, part of it would show as two short bright arcs
//     over the near half).
//   - THE NEAR HALF OF THE DISC is in front of the hole and is drawn where it is: a thin ellipse across the shadow.
//   - THE FAR HALF is behind the hole, and its light is bent over the top on the way to us, so it stands up as an arch over the
//     shadow. That is real; HOW it is worked out here is a short cut: each look is bent toward the hole by an amount that falls with
//     its distance from the middle (the rule for light passing far from a mass; near a hole the true bending is stronger), and the
//     disc is read where the bent look meets its plane.
//   - THE RIM: a thin bright circle at the shadow's edge, light that went round the hole. Real; drawn by hand.
//   - THE ARCH UNDER: the far half's under-face, bent round the bottom. Real; drawn by hand as a thin arc.
//   - ONE SIDE BRIGHTER: the gas goes round fast, and the side coming toward us is brighter. Real; how much is picked.
//   - A SOFT GLOW round the disc, as a glow filter gives a bright thing (asked for; picked for the look).
//
// WHERE A PLACE IS (onHole): from the hole's middle, in times the shadow's radius, across and up, the disc's tilt already in it. Each
// shader finds it its own way: the sky from the way the pixel looks and the sun's way (lightHole.psh), the editor from the ball it draws
// (editorHoleBall.psh). kHoleFlat is how flat the disc looks from our height over it (the sine of 10 degrees). The gas starts kGasFrom
// shadow radii out, is brightest there, and is gone by kGasTo.

// The hole's numbers. All picked for the look. kLightBent is how strongly a look is bent: the far half's arch stands that number's
// square root of shadow radii out, so a little over 1 has it hug the shadow.
static const float kHoleFlat     = 0.17f;   // how flat the disc looks: the sine of the angle we look along it from (10 degrees); the disc's depth is divided by it
static const float kGasFrom      = 1.3f;    // where the gas starts and is brightest, in shadow radii from the hole's middle (holeGas.fxh reads it too)
static const float kGasTo        = 5.6f;    // where the gas is gone, in shadow radii
static const float kGasBright    = 2.6f;    // how bright the gas is at its brightest, times the colour the hole was given
static const float kLightBent    = 1.15f;   // how strongly a look is bent toward the hole (see above), no unit
static const float kHoleGlow     = 0.50f;   // the soft glow at the hole's middle, were it not dark there
static const float kHoleGlowEnds = 0.30f;   // how fast it fades, for each shadow radius out along the disc
// The gas is hottest at its inner edge and cooler outward. The two colours are those of a body glowing at 3000 K (orange-gold) and
// at 1500 K (deep orange), as 255, 180, 107 and 255, 109, 0: redder than the heats the huge quiet hole's gas is worked to in
// sun_light.h (A BLACK HOLE), 4000 K and 2000 K, picked for the look (asked: "more red a bit more like fire").
// The gas is hottest at its inner edge and cooler outward (HoleGasColour reads these two). The two colours are those of a body glowing
// at 3000 K (orange-gold) and at 1500 K (deep orange), as 255, 180, 107 and 255, 109, 0: redder than the heats the huge quiet hole's gas is
// worked to in avpx/game/weather-water/sun_light.h (A BLACK HOLE), 4000 K and 2000 K, picked for the look.
// They multiply the colour the hole was given.
static const float3 kGasHot  = float3(1.0f, 0.706f, 0.420f);
static const float3 kGasCool = float3(1.0f, 0.427f, 0.000f);

#include "holeGas.fxh"

// What HoleLookAt gives for one place
struct HoleLook
{
    float disc;       // how bright the disc's light is here: the rim, the arch under, the gas and the glow; times its colour (HoleGasColour)
    float gas;        // how dense the gas is here, 0 to 1, after the shadow has hidden the far half behind it (lightHole.psh dims what lies
                      // behind the gas by it)
    float inShadow;   // 1 in the shadow, 0 out of it, soft over its edge
    float onDisc;     // how far out on the disc's plane the bent look lands, in shadow radii (HoleGasColour reads it)
};

// HoleLookAt: the look of the black hole at one place (see the head of this file), for the sky's hole shader and the editor's hole ball to
// colour with HoleGasColour. Takes onHole: the place (WHERE A PLACE IS, above). toward: how near the look is to the hole's own way (any number above 0 for a look toward it;
// one away from it, 0 or under, draws nothing: the sky's looks go every way, the editor's all face the ball). turned: how far the gas has turned, 0 to under 1 (holeGas.fxh). brighter:
// how much brighter than its own the disc is drawn, 0 for as it is (the sky's at night, avpx/game/weather-water/sun_light.h kHoleNightBrighter)
HoleLook HoleLookAt(float2 onHole, float toward, float turned, float brighter)
{
    // lightHole.psh's own lines, word for word (tests/hole_gas_test.cpp holds them)
    float  holeR  = max(length(onHole), 0.001f);
    float  farSide = saturate(0.5f + 2.0f * onHole.y / holeR);
    float  inShadow = (1.0f - smoothstep(0.97f, 1.03f, holeR)) * step(0.0f, toward);
    float2 bent   = onHole * (1.0f - kLightBent * farSide * (1.0f - inShadow) / (holeR * holeR));
    float  onDisc = length(float2(bent.x, bent.y / kHoleFlat));
    float  gas    = smoothstep(kGasFrom - 0.3f, kGasFrom, onDisc) * exp(-(onDisc - kGasFrom) / 1.5f) * (1.0f - smoothstep(kGasTo - 1.0f, kGasTo, onDisc));
    gas *= 1.0f - inShadow * step(0.0f, onHole.y);
    // none on a look away from the hole (fixed 2026-12-14, asked of "a ghost lbackhole"): onHole is the same for a look and its opposite, so the
    // gas, which hides what is behind it (lightHole.psh covers), drew a dark ring half a turn from the hole. The rest here was already kept to that side
    // none on a look away from the hole: onHole is the same for a look and its opposite, so the gas, which hides what is behind it
    // (lightHole.psh covers), would otherwise draw a dark ring half a turn from the hole. The rest here is kept to that side
    gas *= step(0.0f, toward);
    float  offRim = (holeR - 1.04f) / 0.03f;
    float  offUnder = (holeR - 1.2f) / 0.07f;
    float  beam   = 1.0f - 0.5f * clamp(bent.x / max(onDisc, 0.001f), -1.0f, 1.0f);
    float  disc   = (exp(-offRim * offRim) + 0.6f * (1.0f - farSide) * exp(-offUnder * offUnder) * (1.0f - gas) + kGasBright * gas * beam * HoleGasHere(bent, onDisc, turned)) * step(0.0f, toward);
    // the soft glow: widest along the disc, fading with the distance from the hole's middle, and none inside the shadow
    disc += kHoleGlow * exp(-kHoleGlowEnds * length(onHole * float2(1.0f, 2.5f))) * (1.0f - inShadow) * step(0.0f, toward);
    disc *= 1.0f + brighter;

    HoleLook hole;

    hole.disc     = disc;
    hole.gas      = gas;
    hole.inShadow = inShadow;
    hole.onDisc   = onDisc;

    return hole;
}

// HoleGasColour: the gas's colour onDisc out (HoleLook's onDisc, in shadow radii): hottest at its inner edge, cooler outward (kGasHot, kGasCool)
// over the three radii past kGasFrom, held to those two at both ends. The hole's own colour multiplies it
float3 HoleGasColour(float onDisc)
{
    return lerp(kGasHot, kGasCool, saturate((onDisc - kGasFrom) / 3.0f));
}
