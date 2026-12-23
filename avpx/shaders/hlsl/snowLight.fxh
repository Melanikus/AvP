// snowLight.fxh: HOW SNOW IS LIT, in one place. Written 2026-12-22 for the AvP port (the rain and snow proof of concept).
//
// Every shader that draws snow (the lying snow, floodSnowSnow.psh; the balls along its edges) includes this and lights its snow with SnowLight, so where two of
// them meet they are the same colour and no seam shows. What each one brings: its surface's normal (the upper side, y grows down), the way to the eye, how much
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

// THE WATER'S LOOK (card_material.h), where the card's field is water: dark and glossy, lit by the level's light and the sky's. Its surface is flat (the normal is straight up; y grows down: up is -y),
// so it takes the sky by the angle it is seen at (a low view reflects the sky, a high one sees the dark body), glints under the same key light as the snow, is darker where deeper and a little lighter
// at a puddle's thin edge. depth: mm of water; edge: 0 inside a puddle to 1 at the middle of its edge; level: the level's light there (0 to 1); skyLight: the sky's (0 to 1)
// how much the sky shows in the water at this view angle: 0 looking straight down, 1 along the surface (the look's and the see-through's one fresnel)
float WaterFresnel(float3 toEye)
{
    return pow(1.0f - saturate(dot(float3(0.0f, -1.0f, 0.0f), toEye)), 4.0f);
}

// normal: the surface's (straight up for still water, tilted by the ripples of running water; y grows down: up is -y); foam: 0 to 1, white streaks on fast water
float3 WaterLook(float3 normal, float3 toEye, float depth, float edge, float level, float skyLight, float foam)
{
    float3 up = normal;
    float fresnel = pow(1.0f - saturate(dot(up, toEye)), 4.0f);
    float3 body = lerp(float3(0.10f, 0.17f, 0.22f), float3(0.035f, 0.070f, 0.105f), saturate(depth / 120.0f));
    float3 colour = lerp(body, float3(0.50f, 0.62f, 0.76f), 0.06f + 0.94f * fresnel);
    float3 key = normalize(float3(0.6f, -0.5f, 0.4f));
    colour += pow(saturate(dot(up, normalize(key + toEye))), 96.0f) * 0.5f;
    colour = lerp(colour, float3(0.90f, 0.95f, 1.0f), foam);
    colour *= 0.40f + 0.60f * level;
    colour *= lerp(0.55f, 1.0f, skyLight);
    colour += 0.06f * edge;
    return colour;
}

#endif
