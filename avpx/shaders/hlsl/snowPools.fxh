// snowPools.fxh: THE SNOW'S POOLS AND MOUNDS, in one place. Written 2026-12-22 for the AvP port (the rain and snow proof of concept).
//
// Thin snow lies in POOLS on the floor that grow and join as it deepens: a fixed noise over the world (spotNoise) against the snow's depth. Where the
// depth is over the noise there is snow, so the lowest places of the noise are white first. The ground's vertex shader (floodSnowGround.vsh) works it
// out at the corners for the snow's height; its pixel shader (floodSnowSnow.psh) works it out again at each pixel for the pool's outline and its light;
// the side snow's pixel shader (floodSnowWall.psh) lays the same pools over a wall's face and finds the ground's top at its foot. All three read this
// file, so they are the same sums.
// The pool's outline is drawn at each pixel, not laid straight across the triangles (asked for in these words, relayed: "Right we want to pixel shade
// smooth those triangle edges on surfaces not add balls"): the noise and the depth change smoothly, so the outline is a smooth curve wherever it runs.
// The cornice's shader (floodSnowCornice.vsh) has its own copy of these sums (the same ones): the cornice is off (flood_snow_draw.cpp kDrawDrapes), and
// it should read this file when it is turned on again.

#ifndef SNOW_POOLS_FXH
#define SNOW_POOLS_FXH

// a number from 0 to 1 for each place p, the same every time
float hash(float2 p)
{
    return frac(sin(dot(p, float2(127.1f, 311.7f))) * 43758.5453f);
}

// a smooth noise, 0 to 1: the hashes of the whole-number places round p, blended with smooth steps
float valueNoise(float2 p)
{
    float2 i = floor(p);
    float2 f = frac(p);
    f = f * f * (3.0f - 2.0f * f);
    return lerp(lerp(hash(i), hash(i + float2(1.0f, 0.0f)), f.x), lerp(hash(i + float2(0.0f, 1.0f)), hash(i + float2(1.0f, 1.0f)), f.x), f.y);
}

// the same noise and how fast it changes at p (along each way, per unit of p): the smooth steps' own change, 6 f (1 - f), times the blend's
float valueNoiseAndSlope(float2 p, out float2 slope)
{
    float2 i = floor(p);
    float2 f = frac(p);
    float2 u = f * f * (3.0f - 2.0f * f);
    float2 du = 6.0f * f * (1.0f - f);
    float a = hash(i), b = hash(i + float2(1.0f, 0.0f)), c = hash(i + float2(0.0f, 1.0f)), d = hash(i + float2(1.0f, 1.0f));
    float k = a - b - c + d;
    slope = du * float2(b - a + k * u.y, c - a + k * u.x);
    return lerp(lerp(a, b, u.x), lerp(c, d, u.x), u.y);
}

// THE WORLD'S FIXED SNOW NOISE at (x, z) in mm, 0 to 1: three sizes (about 3 m, 1.2 m, 0.5 m), stretched to fill 0 to 1
float spotNoise(float2 xz)
{
    float n = 0.55f * valueNoise(xz / 3000.0f) + 0.30f * valueNoise(xz / 1200.0f + float2(17.3f, 5.1f)) + 0.15f * valueNoise(xz / 500.0f + float2(3.7f, 11.9f));
    return saturate((n - 0.2f) / 0.6f);
}

// the same noise, and how fast it changes per mm BEFORE it is held to 0 to 1 (the vertex shader's gate: where the noise is held at 0 its own change
// reads 0, though a few cm on it rises; the change before the hold says how fast it can rise there)
float spotNoiseAndSlope(float2 xz, out float2 slope)
{
    float2 s1, s2, s3;
    float n = 0.55f * valueNoiseAndSlope(xz / 3000.0f, s1) + 0.30f * valueNoiseAndSlope(xz / 1200.0f + float2(17.3f, 5.1f), s2) +
              0.15f * valueNoiseAndSlope(xz / 500.0f + float2(3.7f, 11.9f), s3);
    slope = (0.55f / 3000.0f * s1 + 0.30f / 1200.0f * s2 + 0.15f / 500.0f * s3) / 0.6f;
    return saturate((n - 0.2f) / 0.6f);
}

// HOW FAR OVER THE POOL'S LINE a place is: depth the snow's depth there (mm), noise spotNoise's; hold 1 on flat ground, 0 on a steep floor (past 45
// degrees), where an even thin coat lies as soon as any snow does
float PoolOver(float depth, float noise, float hold)
{
    return saturate(depth / 120.0f) * 1.2f - noise * hold;
}

// THE POOL'S LINE: a place is snow where PoolOver is over this (a little over 0, so at 0 mm of depth nothing is, even where the noise is 0)
static const float kPoolLine = 0.05f;

// HOW HIGH THE SNOW'S TOP STANDS over its floor (mm) where the depth is `depth` (mm) and the place is `over` its pool's line (PoolOver, with or without
// the hold). A thin pool's middle stands about 2.4 times the depth (rounder and taller, as asked: "the mounds should accumulate more"); deep snow stands
// not much over its own depth (600 mm of drift: about 77 cm, where 2.4 times would be 1.4 m and push through the walls and the hulls next to it). It
// rises from 0 at over 0 to its full height at 0.4, and deep snow lies in uneven heaps a few metres across
float MoundHeight(float depth, float over, float2 xz)
{
    float heap = lerp(1.0f, 0.5f + valueNoise(xz / 2600.0f + float2(31.7f, 8.3f)), saturate(depth / 250.0f));
    return (depth + 1.4f * depth / (1.0f + depth / 150.0f)) * heap * smoothstep(0.0f, 0.4f, over);
}

#endif
