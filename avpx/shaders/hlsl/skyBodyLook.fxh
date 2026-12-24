// skyBodyLook.fxh: A STAR SYSTEM'S BODY'S OWN LOOK, at one place on its disc: a star's disc, darker toward its edge, and its glow; a planet's
// or a moon's ball, lit on the side that faces its star, with a giant's bands, wearing its picture, its air, its clouds and its haze's halo
// when it has them. lightSkyBody.psh draws it on the sky, and the level editor's Sky Map (a little model of the system) draws it on the ball
// it puts at each body's place (editorBall.psh), so a body looks the same in both. Nothing here comes from a file: the registers are the
// game's own numbers, and every division is held off 0 (a max, or a clamp).
//
// It reads the body's registers c1 to c7 (skyBody.fxh, included first): its colour and brightness, whether it is a star, the way to the
// star that lights it and how much light its dark side keeps, a giant's bands and its spin axis, each as lightSkyBody.psh's list says.

// A PLANET OR A MOON IS A BALL (the planets proof's numbers). The side that faces its star is lit, the other nearly dark, and the line
// between them is soft, kLineSoft wide. The rim is dimmer than the middle (kRimDimmer), as a ball of cloud's is. Real; the numbers are
// picked for the look.
static const float kLineSoft  = 0.30f;   // how wide the soft line between a ball's lit and dark sides is, in the cosine of the angle to its star
static const float kRimDimmer = 0.35f;   // how much dimmer the rim is than the middle, a share of the middle's light

// A STAR'S EDGE IS DARKER THAN ITS MIDDLE, as our sun's is (limb darkening): at its very edge it gives 1 - kStarEdge of its middle's light.
// Real: about 0.6 for a star like ours, in the light the eye sees. And round it a glow out to kGlowReach times its radius, kGlowBright of
// its light at the edge, as an eye or a camera sees a bright light. Picked
static const float kStarEdge   = 0.6f;    // how much darker a star's edge is than its middle (a share of the middle's light)
static const float kGlowReach  = 3.0f;    // how far a star's glow reaches, in times its radius
static const float kGlowBright = 0.35f;   // how bright the glow is at the star's edge, a share of the edge's light

// A GAS GIANT'S BANDS: lighter and darker bands round it, square to its spin axis, as the belts and zones of ours. Real in kind; how many
// (kBands from pole to pole), how much darker the dark ones are (kBandsDarker) and their wobble are picked
static const float kBands       = 7.0f;    // how many bands from pole to pole
static const float kBandsDarker = 0.22f;   // how much darker the dark bands are, a share of the light

// BodyLook: the light at one place on the body's disc: onDisc, across and up in times its radius (skyBody.fxh BodyOnDisc), fromMiddle its length,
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

// THE AIR SEEN FROM SPACE (added 2026-12-14 for the AvP port; the ask of that day, as the team's lead relayed it: "I want the moon's
// textures affected by the atmosphere", "let's use a tiled cloud texture just to give it some texture", and "use the textures for the intensity
// of the atmospheres but not a full alpha ... the alpha doesn't mean "0/show surface" means cleared sky like we see from game"). Three layers on
// a planet's or a moon's face, each already lit as the ball is (shade: how much light this spot gets, as BodyLook lights it):
// THE AIR SEEN FROM SPACE: three layers on a planet's or a moon's face, each already lit as the ball is (shade: how much light this spot
// gets, as BodyLook lights it):
// 1. THE GROUND: ground, its picture or its colour, lit.
// 2. THE CLEAR SKY over it: looking down through the air from space, as the game's own sums look up through it (avpx/game/weather-water/sun_light.h LeftByTheAir):
//    one thickness of the air takes airLoss.rgb of red, green and blue, and its haze lets airLoss.w through (the air's raysKept), more air
//    toward the rim (a thickness of 1 over toEye). What the air takes away is made up by the air's own clear sky, airClear.rgb (the air's
//    day sky, or the record's tint). So a thin air shows the ground; a hazy or thick one hides it.
// 3. THE CLOUDS on top: cloud (0 to 1, from the clouds' picture) of cloudColour; where it is 0, the clear sky of 2, never the bare ground.
// airClear.w 1 for a body with an air; 0 gives back the ground as it is. Ours, picked for the look: the thickness held to at most kAirMostThick
// at the very rim, so the sum stays a number
static const float kAirMostThick = 20.0f;   // the most air thickness taken at the very rim, in thicknesses of the air looked straight down through

// BodyUnderAir: the ground (colour, already lit) seen through the air from space, with its clouds on top (see above). Takes the ground's
// colour, shade (how much light the spot gets), toEye (1 in the middle of the ball, 0 at the rim), cloud (0 to 1), the air's clear sky
// colour (.w 1 for an air) and what one thickness of it takes and lets through (airLoss), and the clouds' colour. Gives the colour seen.
float3 BodyUnderAir(float3 ground, float shade, float toEye, float cloud, float4 airClear, float4 airLoss, float3 cloudColour)
{
    float  thick = min(1.0f / max(toEye, 0.0001f), kAirMostThick);
    float3 left  = exp(-airLoss.rgb * thick) * pow(saturate(airLoss.w), thick);
    float3 clear = ground * left + airClear.rgb * shade * (1.0f - left);
    float3 over  = lerp(clear, cloudColour * shade, saturate(cloud));

    return lerp(ground, over, step(0.5f, airClear.w));
}

// A PICTURE WRAPPED ROUND IT, ITS AIR, ITS CLOUDS AND ITS HAZE'S HALO, on a planet's or a moon's ball (moved here from the editor's editorBall.psh
// on 2026-12-14 for the AvP port, unchanged but for its numbers coming as arguments, so the game's sky wears what the editor's Sky Map shows;
// relayed that day: "To see the images of the planets from the preview"). look: the body's own look here (BodyLook). airOn 1 where its air is
// BodyWears: A PICTURE WRAPPED ROUND IT, ITS AIR, ITS CLOUDS AND ITS HAZE'S HALO, on a planet's or a moon's ball, so the game's sky wears
// what the editor's Sky Map shows. look: the body's own look here (BodyLook). airOn 1 where its air is
// drawn over it, haloOn 1 where its halo may be drawn (the editor draws its disc and its halo in two parts; the sky's pass both at once).
// The numbers, each 0 for none: wrapMiddle and wrapEast the ways its picture's middle column and a quarter turn east of it face, on its face
// (.w of the first 1 when it has a picture on bodyWrap); airClear its air's clear sky's colour (.w 1 for an air); airLoss what one thickness
// of the air takes and (.w) what its haze lets through; clouds their colour (.w 1 with a clouds' picture on cloudWrap); airMore.x how far
// its clouds have gone round east, airMore.y how bright its haze's halo is; haloLook its halo's colour (.rgb) and how far it reaches, in its
// radii (.w, over 1 for a halo). The pictures: longitude across from -180 degrees at the left edge, the north pole at the top, read WRAP
// across and CLAMP down.
// ITS HALO (2026-12-14; relayed that day: "if the air is foggy like we see from the ground add the slightest foggy halo", then "our shader
// creates actual fog right, that should be scaled down and reflect on the planets"): the air's own fog, as the ground's haze is, scaled down
// to its ball: its colour, its reach and its brightness from the air's thickness (sun_light.h SunSums::HaloLookOf, THE HALO OF ITS AIR)
// ITS HALO: the air's own fog, as the ground's haze is, scaled down to its ball: its colour, its reach and its brightness from the air's
// thickness (avpx/game/weather-water/sun_light.h SunSums::HaloLookOf, THE HALO OF ITS AIR). Gives the body's colour with the halo added.

float3 BodyWears(float3 look, float2 onDisc, float fromMiddle, float inside, float airOn, float haloOn, float4 wrapMiddle, float4 wrapEast,
    sampler2D bodyWrap, sampler2D cloudWrap, float4 airClear, float4 airLoss, float4 clouds, float4 airMore, float4 haloLook)
{
    // A PICTURE WRAPPED ROUND IT: a planet or a moon that wears one shows its picture at the
    // place on the ball this pixel sees, instead of its colour (and a giant's bands), lit as BodyLook lights a ball: the side facing its
    // star lit, the line between soft, the rim dimmer. Its latitude is from its axis (BodyAxis), its longitude from its picture's middle
    // column, which the host turns with its spin. The steps across the screen are worked out for every pixel, outside any branch, and the
    // smaller of the two ways of counting the column is kept, so the seam where the picture's two edges meet draws no line
    float  toEye    = sqrt(saturate(1.0f - fromMiddle * fromMiddle));
    float3 spot     = float3(onDisc.x, -onDisc.y, toEye);
    float  sunward  = dot(spot, BodyLight.xyz);
    float  lit      = BodyLight.w + (1.0f - BodyLight.w) * smoothstep(-0.5f * kLineSoft, kLineSoft, sunward);
    float3 middle   = wrapMiddle.xyz / max(length(wrapMiddle.xyz), 0.0001f);
    float3 east     = wrapEast.xyz / max(length(wrapEast.xyz), 0.0001f);
    float3 north    = BodyAxis.xyz / max(length(BodyAxis.xyz), 0.0001f);
    float  turnedTo = atan2(dot(spot, east), dot(spot, middle));
    float2 at       = float2(turnedTo / 6.2831853f + 0.5f, 0.5f - asin(clamp(dot(spot, north), -1.0f, 1.0f)) / 3.1415927f);
    float2 atToo    = float2(frac(at.x + 0.5f), at.y);
    float2 stepX    = ddx(at);
    float2 stepY    = ddy(at);
    float2 stepXToo = ddx(atToo);
    float2 stepYToo = ddy(atToo);

    stepX.x = (abs(stepX.x) < abs(stepXToo.x)) ? stepX.x : stepXToo.x;
    stepY.x = (abs(stepY.x) < abs(stepYToo.x)) ? stepY.x : stepYToo.x;

    float  shade   = BodyAcross.w * lit * (1.0f - kRimDimmer + kRimDimmer * toEye) * inside;
    float3 picture = tex2Dgrad(bodyWrap, at, stepX, stepY).rgb * shade;
    float  wears   = step(0.5f, wrapMiddle.w) * (1.0f - BodyUp.w);

    float3 colour = lerp(look, picture, wears);

    // THE AIR SEEN FROM SPACE (above): a planet or a moon with an air (airClear.w), over its picture or its colour, its
    // clouds read where its picture is (the same longitude and latitude, so they go round with it). One with no clouds' picture has its clear
    // sky alone. A star's BodyUp.w is 1: none
    // its WIND: the clouds read airMore.x of a round west of here, so what was there has blown east to here. The picture
    // wraps round (the host reads it WRAP across), and the steps are the same, so the seam still draws no line
    float  cloud   = tex2Dgrad(cloudWrap, float2(at.x - airMore.x, at.y), stepX, stepY).r * step(0.5f, clouds.w);
    float4 air     = float4(airClear.rgb, airClear.w * (1.0f - BodyUp.w) * airOn);

    colour = BodyUnderAir(colour, shade, toEye, cloud, air, airLoss, clouds.rgb);

    // ITS HALO (above): outside the disc only, in the glow part, fading to nothing at its reach (haloLook.w), lit as the rim below it is
    float  past    = saturate((fromMiddle - 1.0f) / max(haloLook.w - 1.0f, 0.0001f));
    float3 rim     = float3(onDisc.x, -onDisc.y, 0.0f) / max(fromMiddle, 0.0001f);
    float  rimLit  = BodyLight.w + (1.0f - BodyLight.w) * smoothstep(-0.5f * kLineSoft, kLineSoft, dot(rim, BodyLight.xyz));
    float  halo    = airMore.y * (1.0f - past) * (1.0f - past) * (1.0f - inside) * haloOn * (1.0f - BodyUp.w) * step(0.5f, airClear.w) * step(1.0001f, haloLook.w);

    return colour + haloLook.rgb * BodyAcross.w * rimLit * halo;
}
