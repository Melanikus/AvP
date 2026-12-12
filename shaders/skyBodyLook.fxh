// skyBodyLook.fxh: A STAR SYSTEM'S BODY'S OWN LOOK, at one place on its disc: a star's disc, darker toward its edge, and its glow; a planet's
// or a moon's ball, lit on the side that faces its star, with a giant's bands. Moved here unchanged from lightSkyBody.psh on 2026-12-08
// for the AvP port (the level editor's Sky Map as a little model of the system): lightSkyBody.psh draws it on the sky, and the editor draws
// it on the ball it puts at each body's place in its view of the whole system (editorBall.psh), so a body looks the same in both. The
// game's compiled lightSkyBody.psh was the same, byte for byte, before and after the move.
//
// It reads the body's registers c1 to c7 (skyBody.fxh, included first): its colour and brightness, whether it is a star, the way to the
// star that lights it and how much light its dark side keeps, a giant's bands and its spin axis, each as lightSkyBody.psh's list says.

// A PLANET OR A MOON IS A BALL (the planets proof's numbers). The side that faces its star is lit, the other nearly dark, and the line
// between them is soft, kLineSoft wide. The rim is dimmer than the middle (kRimDimmer), as a ball of cloud's is. Real; the numbers are
// picked for the look.
static const float kLineSoft  = 0.30f;
static const float kRimDimmer = 0.35f;

// A STAR'S EDGE IS DARKER THAN ITS MIDDLE, as our sun's is (limb darkening): at its very edge it gives 1 - kStarEdge of its middle's light.
// Real: about 0.6 for a star like ours, in the light the eye sees. And round it a glow out to kGlowReach times its radius, kGlowBright of
// its light at the edge, as an eye or a camera sees a bright light. Picked
static const float kStarEdge   = 0.6f;
static const float kGlowReach  = 3.0f;
static const float kGlowBright = 0.35f;

// A GAS GIANT'S BANDS: lighter and darker bands round it, square to its spin axis, as the belts and zones of ours. Real in kind; how many
// (kBands from pole to pole), how much darker the dark ones are (kBandsDarker) and their wobble are picked
static const float kBands       = 7.0f;
static const float kBandsDarker = 0.22f;

// The light at one place on the body's disc: onDisc, across and up in times its radius (skyBody.fxh BodyOnDisc), fromMiddle its length,
// and inside, 1 inside the disc and 0 outside, soft over its edge (skyBody.fxh InsideTheDisc). Outside the disc a star gives its glow,
// any other body nothing
float3 BodyLook(float2 onDisc, float fromMiddle, float inside)
{
    // how far toward the eye that spot of the ball is: 1 in the middle, 0 at the rim
    float  toEye  = sqrt(saturate(1.0f - fromMiddle * fromMiddle));
    float3 light;

    if (BodyUp.w > 0.5f)
    {
        // A STAR: its disc, darker toward its edge, and its glow round it, which only adds
        float edge = 1.0f - kStarEdge * (1.0f - toEye);
        float past = saturate((fromMiddle - 1.0f) / (kGlowReach - 1.0f));
        float glow = kGlowBright * (1.0f - past) * (1.0f - past);

        light = BodyColour.rgb * BodyAcross.w * (inside * edge + (1.0f - inside) * glow);
    }
    else
    {
        // A PLANET OR A MOON: which way this spot of the ball faces, how squarely that is to its star, and how near the rim it is
        float3 spot   = float3(onDisc.x, -onDisc.y, toEye);
        float  facing = dot(spot, BodyLight.xyz);
        float  lit    = BodyLight.w + (1.0f - BodyLight.w) * smoothstep(-0.5f * kLineSoft, kLineSoft, facing);

        // a giant's bands, by how far north or south of its equator this spot is (the sine of that, from its axis)
        float  north  = dot(spot, BodyAxis.xyz);
        float  bands  = 1.0f - SkyUp.w * kBandsDarker * (0.5f + 0.5f * sin(north * kBands * 3.14159f + 0.8f * sin(north * 23.0f)));

        light = BodyColour.rgb * BodyAcross.w * bands * lit * (1.0f - kRimDimmer + kRimDimmer * toEye) * inside;
    }

    return light;
}
