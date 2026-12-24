// AvPx's rain in the world, on the card (Frost, 2026-11-30; the owner: "I want it absolute-space", up to 1000 drops per 100 m2).
// See AvPxRain_DrawOnCard in d3d_render.cpp.
// rain.vsh: AvPx's rain in the world, on the card: the vertex shader that makes every raindrop fall and places it. Without it AvPx's rain would
// not be drawn (AvPxRain_DrawOnCard in avpx/renderer/shared/d3d_render.cpp draws it with this). READ FIRST: this head, then rain.psh (the colour).
//
// Every drop of every raining room lives in one buffer, made once at the level's start: a drop is a fixed slanted line in the world, from where it
// starts at the level's sky, upwind of its landing, to the y it stops at, the first surface its path crosses (the room's roof map), so it
// never falls under a roof. This moves it down its column by the time alone, and draws it as the game's own rain is drawn (D3D_DrawParticle_Rain):
// three corners, its place a frame ago and two corners 20 units either side of its place now, seen through. Far from the camera the
// rain thins out by each drop's rank and fades, so it never ends at a line.
// ITS COLOUR IS THE WATER'S SKY (asked for in these words, relayed 2026-12-23: "Rain is dark and doesn't correspond to the flood, can we fix?", and to both readings,
// colour and amount: "Both"). A drop is the sky the water mirrors, under the sky's light, in the open (snowLight.fxh: the numbers the water on the ground takes), where
// it was flat white: the rain looks like the water it makes.
// ITS AMOUNT FOLLOWS THE RAIN THE CARD FILLS WITH (the same words): heavier rain draws these same drops more than once, each time moved further down their own columns
// (Sky.y), and less see-through (Look.w); card_material.h AvPxRain_LookFor has the numbers.
// RAIN ENDS WHERE IT MEETS THE WATER (asked for in these words, relayed 2026-12-23: "It's raining underwater (latest mark) should stop at water line"). A drop's
// stop is the ground its path lands on (the roof map), and the card's water can stand metres over that ground in a pool, so drops fell on through the water to
// the pool's floor. The processor never learns the water's height (it is the card's alone), so this reads it, as the ground's corners and the veils do: the
// pool's level at the drop's landing (snowPools.fxh ReadCardWaterTop, from the card's depth and cells pictures), and a drop that has fallen below that level is
// not drawn. Only pools count: the thin film on a floor is millimetres. Reading a picture here takes shader model 3 (shader_model.h), and so the rain has its
// own pixel shader (rain.psh).
// ITS COLOUR IS THE WATER'S SKY: a drop is the sky the water mirrors, under the sky's light, in the open (snowLight.fxh: the numbers the water on
// the ground takes), so the rain looks like the water it makes.
// ITS AMOUNT FOLLOWS THE RAIN THE CARD FILLS WITH: heavier rain draws these same drops more than once, each time moved further down their own
// columns (Sky.y), and less see-through (Look.w); avpx/game/weather-water/card_material.h AvPxRain_LookFor has the numbers.
// RAIN ENDS WHERE IT MEETS THE WATER. A drop's stop is the ground its path lands on (the roof map), and the card's water can stand metres over that
// ground in a pool, so drops would fall on through the water to the pool's floor. The processor never learns the water's height (it is the card's
// alone), so this reads it, as the ground's corners and the veils do: the pool's level at the drop's landing (snowPools.fxh ReadCardWaterTop, from
// the card's depth and cells pictures), and a drop that has fallen below that level is not drawn. Only pools count: the thin film on a floor is
// millimetres. Reading a picture here takes shader model 3 (avpx/renderer/direct3d9/shader_model.h), and so the rain has its own pixel shader (rain.psh).

#include "snowLight.fxh"   // the sky the water mirrors, and its light
#include "snowPools.fxh"   // a pool's level from the card's pictures: the one the ground's corners rise to

struct VS_INPUT
{
    float4 Column : POSITION;    // x and z where the drop starts, at the sky, upwind of its landing; the sky's y; the y it stops at (y grows down)
    float4 Drop   : TEXCOORD0;   // its speed down, in world units a second; its phase, 0 to 1; its rank (0 to 1) plus which corner it is (0, 1
                                 // or 2); its drift in x for each unit it falls (its room's wind, or stock's)
    float3 Door   : TEXCOORD1;   // the shut door this drop is under, if any: x the y it stops at on that door, y its slot 1 to 32 (0: none);
                                 // z: its drift in z for each unit it falls (wind per room; Drop.w is its drift in x)
};

struct VS_OUTPUT
{
    float4 Position : POSITION;
    float4 Diffuse  : COLOR0;
};

// These go straight into these registers: see AvPxRain_DrawOnCard
float4 WorldToView[3]    : register(c0);    // the game's ViewMatrix, a line for each of x, y and z
float4 ProjectionDown[4] : register(c3);    // the game's projection, read down its columns
float4 Camera            : register(c7);    // the camera's x, y and z in the world; w: the time, in seconds
float4 Look              : register(c8);    // x: a frame's seconds (the streak's length); y: every drop drawn out to this far; z: none past this
                                            // far; w: the streak's see-through, 0 to 1
float4 Sky               : register(c41);   // x: the strength of the sky's light on the water, 0 to 1 (card_material.h kAvPxWaterSkyLight); y: how far down its column
                                            // this drawing's drops are moved, as a share of the fall, 0 to 1 (0 the first time; AvPxRain_PassShift); z: a streak's
                                            // half-width for each unit it is from the eye, up to the game's own 20 (0: always 20, as the drips at edges are drawn)
float4 Doors[32]         : register(c9);    // how shut each door is, x: 0 open to 1 shut (avpx_rain_doors.cpp AvPxRainDoors_Fill); slot s is Doors[s - 1]
float4 CardMapPlace      : register(c42);   // where the card's water map lies: its low corner's world x and z, and one over its size along each (the ground's own numbers)
float4 CardMapSize       : register(c43);   // the card's pictures' texels across and along, and one over each; all 0 when there is no card's water to read
sampler2D CardDepth      : register(s0);    // the card's water, mm, a texel a cell (AvPxSnowCard_Read)
sampler2D CardCells      : register(s1);    // the cells' picture the card was sent: r, 1 where the cell is open; a, each cell's ground y
float4 CardRows          : register(c44);   // THE TALL PICTURE (water_tall.h; snowPools.fxh CardUvOf): CardDepth and CardCells hold every sheet, one under the other: x the map's cells along z; y the first row of the sheet read (the ground under the sky: 0); z 1 over the rows; w the rows

VS_OUTPUT vs_main(in VS_INPUT In)
{
    VS_OUTPUT Out;

    float fall  = In.Column.w - In.Column.z;                // more than 0 for a drop that was made
    float speed = max(In.Drop.x, 1.0f);
    float down  = frac(Camera.w * speed / max(fall, 1.0f) + In.Drop.y + Sky.y) * fall;
    float corner = floor(In.Drop.z);
    float rank   = frac(In.Drop.z);

    // Its place now: down its column, drifting in x by its slant
    float3 at = float3(In.Column.x + In.Drop.w * down, In.Column.z + down, In.Column.y + In.Door.z * down);   // drifting in x and z

    // The streak, as the game's: corner 0 its place a frame ago (up its slant), corners 1 and 2 20 units either side of its place in z
    float back = min(speed * Look.x, down);
    float first = 1.0f - step(0.5f, corner);
    float second = step(0.5f, corner) - step(1.5f, corner);
    float third = step(1.5f, corner);
    // DROPS FACING YOU (the owner, 2026-11-30): the streak's width is across both its fall line and the line to the camera, so it is never seen
    // edge-on (stock's was always along world z: edge-on looking north or south). Looking straight along the fall line it is world z, as stock's.
    // No ?: here: HLSL works out both sides, so the length is held above 0 before dividing and the two are blended
    float3 fallLine = normalize(float3(In.Drop.w, 1.0f, In.Door.z));
    float3 toCamera = Camera.xyz - at;
    float3 across   = cross(fallLine, toCamera);
    float  acrossLength = length(across);
    float  useAcross = step(0.001f * length(toCamera) + 0.0001f, acrossLength);
    float3 side = lerp(float3(0.0f, 0.0f, 1.0f), across / max(acrossLength, 0.0001f), useAcross);
    // A STREAK NEAR THE EYE IS THIN. The game's own drop is 40 units wide at its foot at any distance: a metre from the eye that is a wedge two degrees wide, a
    // shard of glass more than a drop, and it showed once heavy rain made the streaks more seen. Its half-width is now so much for each unit of distance
    // (Sky.z: a few pixels wide on the screen), up to the game's own 20, which it has from some metres out. Sky.z of 0 keeps 20 everywhere
    float halfWidth = Sky.z > 0.0f ? min(20.0f, max(length(toCamera) * Sky.z, 0.5f)) : 20.0f;
    float3 here = at + first * float3(-In.Drop.w * back, -back, -In.Door.z * back) + (second - third) * side * halfWidth;

    // Far away, fewer: a drop is drawn only while its rank is under the share for its distance, every one out to Look.y and none past Look.z.
    // Each of its three corners works this out from the same place, so a drop is drawn whole or not at all
    // THE MORPH DOOR (the owner, 2026-11-30). Under a door at least half shut, a drop isn't drawn below the shut door: the rain ends on the door. Its fall never changes, so no drop
    // jumps when the door moves. HLSL works out both sides of ?:, so the index is clamped alone
    float slot   = clamp(floor(In.Door.y + 0.5f), 0.0f, 32.0f);
    int   index  = (int)clamp(slot - 1.0f, 0.0f, 31.0f);
    float shut   = slot > 0.5f ? Doors[index].x : 0.0f;
    float hidden = (shut >= 0.5f && at.y > In.Door.x) ? 1.0f : 0.0f;

    // RAIN ENDS WHERE IT MEETS THE WATER (the top of this file): the pool's level where this drop lands, if the card's water is there and the landing is on its
    // map and in a pool; a drop below that level is under water. Each of its three corners works this out from the same landing, so a drop is drawn whole or
    // not at all (y grows down: below is more)
    float2 landing = float2(In.Column.x + In.Drop.w * fall, In.Column.y + In.Door.z * fall);
    float2 onMap = (landing - CardMapPlace.xy) * CardMapPlace.zw;
    float haveMap = (CardMapSize.x > 0.5f && onMap.x > 0.0f && onMap.x < 1.0f && onMap.y > 0.0f && onMap.y < 1.0f) ? 1.0f : 0.0f;
    float pooled = 0.0f;
    float level = ReadCardWaterTop(CardDepth, CardCells, CardUvOf(saturate(onMap), CardRows), CardSizeOf(CardMapSize, CardRows), CardRows, In.Column.w, pooled);
    float underWater = (haveMap > 0.5f && pooled > 0.0001f && at.y > level) ? 1.0f : 0.0f;

    float distance = length(at - Camera.xyz);
    float share = saturate((Look.z - distance) / max(Look.z - Look.y, 1.0f));
    float drawn = (rank < share && fall > 0.0f && hidden < 0.5f && underWater < 0.5f) ? 1.0f : 0.0f;

    float4 world = float4(here, 1.0f);
    float3 view  = float3(dot(world, WorldToView[0]), dot(world, WorldToView[1]), dot(world, WorldToView[2]));
    float4 onList = float4(view.x, -view.y, view.z, 1.0f);
    float4 projected = float4(dot(onList, ProjectionDown[0]), dot(onList, ProjectionDown[1]), dot(onList, ProjectionDown[2]), dot(onList, ProjectionDown[3]));

    // A drop not drawn: all three corners at one place, a triangle of no size, which the card draws nothing of
    Out.Position = drawn > 0.5f ? projected : float4(0.0f, 0.0f, 0.0f, 1.0f);
    Out.Diffuse  = float4(kWaterSky * WaterLightThere(1.0f, saturate(Sky.x)), Look.w * share);   // (in the open: the level's light there is taken as full)

    return Out;
}
