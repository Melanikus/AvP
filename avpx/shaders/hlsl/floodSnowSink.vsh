// floodSnowSink.vsh: THE FUNNEL IN THE WATER OVER A WATER DRAIN: where it lies, and how much of it there is. Written 2026-12-27 for the AvP port. Without it a
// water drain takes water and nothing shows where. See AvPxWaterColumn_DrawOnCard in avpx/renderer/shared/flood_snow_draw.cpp (it draws the sinks after the
// columns); the look, and the funnel's own shape, are floodSnowSink.psh.
//
// WHAT IS DRAWN IS A FLAT ROUND PIECE LYING ON THE WATER over the drain, not a funnel's own corners: the water's surface writes its depth, so corners sunk
// under it would be hidden by it. The pixel shader looks down through this piece and finds where each pixel's line meets the funnel (its head says how).
// One grid of corners is the only shape (water_column.h MakeGrid: how far round, how far in from the rim). Each drain is one draw of it. Here:
//   - IT LIES ON THE WATER'S OWN SURFACE ROUND THE DRAIN: the level of the water standing just outside the drain, read from the card's pictures at eight
//     places round it (each cell's water and ground; the processor never learns them), a few mm over it so it is drawn in front of the water. With no water
//     round the drain there is no piece.
//   - IT GROWS FROM NO FLOW TO THE WHOLE FLOW, BY THE WATER THAT RUNS IN TO IT. A drain that can take more than reaches it keeps the water over itself down
//     at its own height, however much it passes (seen 2026-12-27: a drain taking nine tenths of its rate, the first version read no flow at all: it went by
//     how high the water stood OVER the drain). What tells the flow is the water round it: it stands higher than the drain's height by the head that drives
//     it in. So the flow is reckoned as water over a round weir: the drain's rim, times the head, times the speed that head gives (the root of g times the
//     head), times kWeir (a look's number). The share of the drain's whole rate that is, is the funnel's share: none with no head, whole at its whole rate.
//     Never deeper than nine tenths of the water there (it does not go through the floor), nor than eight tenths of its own width.
// A piece that is not there (no pool, no flow) has every corner at the drain's middle: triangles of no size, which the card draws nothing of.
// Every number from the game is held to its range here by clamp, max, min and saturate alone; the picks choose between two finite numbers by a comparison of
// finite numbers (rain.vsh's own way: a vertex shader works out both sides, and neither side here divides or roots).

#include "snowPools.fxh"   // a pool's level from the card's pictures: the one the ground's corners rise to

struct VS_INPUT
{
    float2 Grid : POSITION;     // x: how far round, 0 to 1 (1 meets 0); y: how far in, 0 at the rim to 1 at the middle
};

struct VS_OUTPUT
{
    float4 Position : POSITION;
    float4 Tex0     : TEXCOORD0;   // x: the water's level over the drain (y, mm; y grows down); y: how deep the funnel is at its middle (mm); z: how much of its whole flow
                                   // the drain takes, 0 to 1; w: the funnel's radius at its rim (mm)
    float4 Tex1     : TEXCOORD1;   // x, y, z: this corner's place in the world (mm); w: how far ahead of the eye it is (mm)
    float4 Tex2     : TEXCOORD2;   // x, y: the drain's middle, the world's x and z (mm); z: the time now (s), inside the pattern's repeat; w: how many ropes go round the funnel
};

float4 WorldToView[3]    : register(c0);    // the game's ViewMatrix, a line for each of x, y and z
float4 ProjectionDown[4] : register(c3);    // the game's projection, read down its columns
float4 Drain             : register(c7);    // x, z: the drain's middle in the world (mm); y: its height (y grows down); w: its radius (mm)
float4 Flow              : register(c8);    // x: the ground's y under it; y: the time now (s), kept inside the pattern's repeat; z: how many ropes go round the funnel;
                                            // w: the most it takes, litres a second (0: no rate to be a share of: whole wherever water stands round it, as the
                                            // rings where a column lands are drawn with this shader)
float4 CardMapPlace      : register(c42);   // where the card's water map lies: its low corner's world x and z, and one over its size along each
float4 CardMapSize       : register(c43);   // the card's pictures' texels across and along, and one over each; all 0 when there is no card's water to read
float4 CardRows          : register(c44);   // the tall picture (snowPools.fxh CardUvOf): the first sheet's rows
sampler2D CardDepth      : register(s0);    // the card's water, mm, a texel a cell
sampler2D CardCells      : register(s1);    // the cells' picture the card was sent: a, each cell's ground y

static const float kRim = 1.6f;              // the funnel is this many times the drain's radius wide
static const float kMostRadius = 100000.0f;  // mm (water_taps.h kTapMostRadius)
static const float kOver = 4.0f;             // mm: the piece lies this far over the water's level, so it is drawn in front of the water's own surface
static const float kRound = 1.3f;            // the water's level is read this many times the drain's radius from its middle: just outside it
static const float kWeir = 1.8f;             // (chosen) how much of the head's own speed the water runs in at, for the flow reckoned from the head
static const float kGravity = 9810.0f;       // mm a second, each second

// ONE PLACE ROUND THE DRAIN: how much it counts (1: on the map, a ground of this sheet, wet; less for a film under 5 mm; 0 else) and its water's level
// (its ground's y less its depth). Every number read is held to its range by max then min, so a number that is none counts as nothing
void RoundAt(float2 place, out float counts, out float level)
{
    float2 onMap = (place - CardMapPlace.xy) * CardMapPlace.zw;
    float inside = (CardMapSize.x > 0.5f && onMap.x > 0.0f && onMap.x < 1.0f && onMap.y > 0.0f && onMap.y < 1.0f) ? 1.0f : 0.0f;
    float2 uv = CardUvOf(saturate(onMap), CardRows);
    float4 at = float4(uv.x, HoldToSheet(uv.y, CardRows), 0.0f, 0.0f);
    float depth = min(max(tex2Dlod(CardDepth, at).r, 0.0f), 100000.0f);
    float4 cell = tex2Dlod(CardCells, at);
    float ground = min(max(cell.a, -20000000.0f), 20000000.0f);

    counts = inside * step(0.5f, min(max(cell.r, 0.0f), 1.5f)) * saturate(depth / 5.0f);
    level = ground - depth;
}

// vs_main: lays a flat round piece on the water over a water drain, at the pool's own level, and works out how deep the funnel in it is by the share of its flow the drain takes.
VS_OUTPUT vs_main(in VS_INPUT In)
{
    VS_OUTPUT Out;

    // THE WATER ROUND THE DRAIN: its level, the mean of the wet places among eight round it, just outside it (y grows down: higher water has a smaller y)
    float around = min(max(Drain.w, 0.0f), kMostRadius) * kRound;
    float counted = 0.0f, summed = 0.0f;

    for (int i = 0; i < 8; i++)
    {
        float angle = (float)i * 0.78539816339f;
        float counts, level1;

        RoundAt(Drain.xz + float2(cos(angle), sin(angle)) * around, counts, level1);
        counted += counts;
        summed += counts * level1;
    }

    float ground = clamp(Flow.x, -20000000.0f, 20000000.0f);
    float wet = saturate(counted);
    float level = clamp(summed / max(counted, 0.001f), ground - 100000.0f, ground);   // (never under the drain's own ground, nor more than 100 m over it)
    float deep = (ground - level) * wet;

    // THE HEAD THAT DRIVES THE WATER IN, and the flow it gives over the drain's rim as over a round weir (litres a second: a litre is a million cubic mm)
    float head = min(max(clamp(Drain.y, -20000000.0f, 20000000.0f) - level, 0.0f), 20000.0f) * wet;
    float runsIn = 6.28318530718f * min(max(Drain.w, 0.0f), kMostRadius) * kWeir * sqrt(kGravity * head) * head / 1000000.0f;
    float whole = min(max(Flow.w, 0.0f), 100000.0f);

    // HOW MUCH OF ITS WHOLE FLOW IT TAKES. With no rate to be a share of (the rings where a column lands): whole wherever water stands round it
    float takes = (whole > 0.001f ? saturate(runsIn / max(whole, 0.001f)) : 1.0f) * saturate(deep / 20.0f);

    float rim = clamp(Drain.w, 0.0f, kMostRadius) * kRim;
    float most = min(0.9f * deep, 0.8f * rim) * takes;

    // a piece that is not there: every corner at the drain's middle
    float there = takes > 0.001f ? 1.0f : 0.0f;
    float reach = rim * (1.0f - saturate(In.Grid.y)) * there;

    float turn = In.Grid.x * 6.28318530718f;
    float4 world = float4(Drain.x + cos(turn) * reach, level - kOver, Drain.z + sin(turn) * reach, 1.0f);
    float3 view = float3(dot(world, WorldToView[0]), dot(world, WorldToView[1]), dot(world, WorldToView[2]));
    float4 onList = float4(view.x, -view.y, view.z, 1.0f);

    Out.Position = float4(dot(onList, ProjectionDown[0]), dot(onList, ProjectionDown[1]), dot(onList, ProjectionDown[2]), dot(onList, ProjectionDown[3]));
    Out.Tex0 = float4(level, most, takes, max(rim, 1.0f));
    Out.Tex1 = float4(world.xyz, view.z);
    Out.Tex2 = float4(Drain.x, Drain.z, clamp(Flow.y, 0.0f, 3600.0f), clamp(Flow.z, 4.0f, 4096.0f));

    return Out;
}
