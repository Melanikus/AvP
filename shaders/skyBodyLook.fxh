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

// THE AIR SEEN FROM SPACE (added 2026-12-14 for the AvP port, a proof; the ask of that day, as the team's lead relayed it: "I want the moon's
// textures affected by the atmosphere", "let's use a tiled cloud texture just to give it some texture", and "use the textures for the intensity
// of the atmospheres but not a full alpha ... the alpha doesn't mean "0/show surface" means cleared sky like we see from game"). Three layers on
// a planet's or a moon's face, each already lit as the ball is (shade: how much light this spot gets, as BodyLook lights it):
// 1. THE GROUND: ground, its picture or its colour, lit.
// 2. THE CLEAR SKY over it: looking down through the air from space, as the game's own sums look up through it (sun_light.h LeftByTheAir):
//    one thickness of the air takes airLoss.rgb of red, green and blue, and its haze lets airLoss.w through (the air's raysKept), more air
//    toward the rim (a thickness of 1 over toEye). What the air takes away is made up by the air's own clear sky, airClear.rgb (the air's
//    day sky, or the record's tint). So a thin air shows the ground; a hazy or thick one hides it.
// 3. THE CLOUDS on top: cloud (0 to 1, from the clouds' picture) of cloudColour; where it is 0, the clear sky of 2, never the bare ground.
// airClear.w 1 for a body with an air; 0 gives back the ground as it is. Ours, picked for the proof: the thickness held to at most kAirMostThick
// at the very rim, so the sum stays a number
static const float kAirMostThick = 20.0f;

float3 BodyUnderAir(float3 ground, float shade, float toEye, float cloud, float4 airClear, float4 airLoss, float3 cloudColour)
{
    float  thick = min(1.0f / max(toEye, 0.0001f), kAirMostThick);
    float3 left  = exp(-airLoss.rgb * thick) * pow(saturate(airLoss.w), thick);
    float3 clear = ground * left + airClear.rgb * shade * (1.0f - left);
    float3 over  = lerp(clear, cloudColour * shade, saturate(cloud));

    return lerp(ground, over, step(0.5f, airClear.w));
}
