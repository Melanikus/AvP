// snowLight.fxh: HOW SNOW IS LIT, in one place. Written 2026-12-22 for the AvP port (the rain and snow proof of concept).
//
// Every shader that draws snow or lit water takes this in (floodSnowSnow.psh, floodSnowBalls.psh, floodSnowCurtain.psh, waterSurface.psh and rain.vsh), so
// where two of them meet they are the same colour and no seam shows; without it each would light by its own numbers. READ FIRST: SnowLight for snow,
// WaterLook (and WaterParts, its four parts) for water. What each one brings: its surface's normal (the upper side, y grows down), the way to the eye, how much
// of a hollow it is (0 to 1: greyer and bluer), how much of a thin edge it is (0 to 1: a little darker), the level's light there (0 to 1) and the sky's (0 to 1).
// The snow casts no shadow: it only takes the light that is there.

#ifndef SNOW_LIGHT_FXH
#define SNOW_LIGHT_FXH

// SNOW'S OWN WHITE, a little blue
static const float3 kSnowWhite = float3(0.95f, 0.97f, 1.0f);

// THE LIGHT THAT IS THERE, as a share of the snow's own brightness: the level's own light (snow keeps much of its own brightness in a dark place), and the
// sky's (a grey day). Snow that has no surface of its own to shade (the dusty stream's curtain, floodSnowCurtain.psh) takes this alone
float SnowLightThere(float level, float skyLight)
{
    return (0.45f + 0.55f * level) * lerp(0.55f, 1.0f, skyLight);
}

float3 SnowLight(float3 normal, float3 toEye, float hollowness, float edge, float level, float skyLight)
{
    // A KEY LIGHT: low and from one side, so a slope reads; wrapped (half-Lambert) and a little sharpened, so the side away from it is shaded, not black
    float3 key = normalize(float3(0.6f, -0.5f, 0.4f));   // toward the light (y grows down: up is -y)
    float wrapped = dot(normal, key) * 0.5f + 0.5f;
    wrapped = lerp(wrapped, wrapped * wrapped, 0.5f);   // a softer key light, half sharpened

    // white, greyer and bluer in a hollow and on the side away from the light; the shaded side stays light (white snow, gentle shading); a thin edge darker
    float3 hollowBlue = float3(0.62f, 0.70f, 0.86f);
    float3 colour = lerp(kSnowWhite, hollowBlue, saturate(hollowness * 0.35f + (1.0f - wrapped) * 0.25f));
    colour *= 0.62f + 0.38f * wrapped;
    colour *= 1.0f - 0.35f * edge;

    // a faint highlight on the tops that face the key light
    float shine = pow(saturate(dot(normal, normalize(key + toEye))), 24.0f) * 0.25f;
    colour += shine;

    // the light that is there: the level's own and the sky's
    return colour * SnowLightThere(level, skyLight);
}

// THE WATER'S LOOK IN ITS PARTS, each as lit at the place (the level's light and the sky's): the water's own BODY (darker with its depth), the SKY it mirrors,
// the GLINT of the key light, and how much of the sky shows at this angle (shown: 0 looking straight down, 1 along the surface). WaterLook puts them together as
// one colour; the floor seen through moving water takes them apart, to lay the sky and the glint over the floor (floodSnowSnow.psh). One set of numbers for both
// THE SKY THE WATER MIRRORS, and the light that is there for water (the level's own at the place, 0 to 1, and the sky's). The water's look takes them (WaterParts),
// and so does the rain that makes the water (rain.vsh: a drop is a little of that mirror falling), so the two are one colour
static const float3 kWaterSky = float3(0.50f, 0.62f, 0.76f);

float WaterLightThere(float level, float skyLight)
{
    return (0.40f + 0.60f * level) * lerp(0.55f, 1.0f, skyLight);
}

// THE SPARKLE of the key light on a surface leaning this way, 0 to 1: a small bright point where the surface mirrors the key light to the eye
float WaterSparkle(float3 normal, float3 toEye)
{
    float3 key = normalize(float3(0.6f, -0.5f, 0.4f));

    return pow(saturate(dot(normal, normalize(key + toEye))), 96.0f);
}

void WaterParts(float3 normal, float3 toEye, float depth, float level, float skyLight, out float3 body, out float3 sky, out float3 glint, out float shown)
{
    float light = WaterLightThere(level, skyLight);

    shown = pow(1.0f - saturate(dot(normal, toEye)), 4.0f);
    body = lerp(float3(0.10f, 0.17f, 0.22f), float3(0.035f, 0.070f, 0.105f), saturate(depth / 120.0f)) * light;
    sky = kWaterSky * light;
    glint = WaterSparkle(normal, toEye) * 0.5f * light;
}

// THE WATER'S LOOK (card_material.h), where the card's field is water: dark and glossy, lit by the level's light and the sky's. Its surface is flat (the normal is straight up; y grows down: up is -y),
// so it takes the sky by the angle it is seen at (a low view reflects the sky, a high one sees the dark body), glints under the same key light as the snow, is darker where deeper. Nothing
// in it knows a puddle's outline: where the water lies is its shape (snowPools.fxh), and no rim is painted on it. depth: mm of water; level: the level's light there (0 to 1); skyLight: the sky's (0 to 1)
// normal: the surface's (straight up for still water, tilted by the ripples of running water; y grows down: up is -y)
float3 WaterLook(float3 normal, float3 toEye, float depth, float level, float skyLight)
{
    float3 body, sky, glint;
    float shown;

    WaterParts(normal, toEye, depth, level, skyLight, body, sky, glint, shown);
    return lerp(body, sky, 0.06f + 0.94f * shown) + glint;
}

#endif
