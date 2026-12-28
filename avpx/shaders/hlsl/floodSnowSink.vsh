// floodSnowSink.vsh: THE FUNNEL IN THE WATER OVER A WATER DRAIN: where it lies, and how much of it there is. Written 2026-12-27 for the AvP port. Without it a
// water drain takes water and nothing shows where. See AvPxWaterColumn_DrawOnCard in avpx/renderer/shared/flood_snow_draw.cpp (it draws the sinks after the
// columns); the look, and the funnel's own shape, are floodSnowSink.psh.
//
// WHAT IS DRAWN IS A FLAT ROUND PIECE LYING ON THE WATER over the drain, not a funnel's own corners: the water's surface writes its depth, so corners sunk
// under it would be hidden by it. The pixel shader looks down through this piece and finds where each pixel's line meets the funnel (its head says how).
// One grid of corners is the only shape (water_column.h MakeGrid: how far round, how far in from the rim). Each drain is one draw of it. Here:
//   - IT LIES ON THE WATER'S OWN SURFACE ROUND THE DRAIN: the level of the water standing just outside the drain, read from the card's pictures (the
//     processor never learns it), a few mm over it so it is drawn in front of the water. With no water round the drain there is no piece.
//   - THE DRAIN'S RADIUS IS THE FUNNEL'S MOUTH, where the surface has fallen the whole way, and the swirl lies OUTSIDE it, out to kSwirl mouths: the piece
//     reaches that far. How far the surface falls at the mouth, and the smaller mouth over a drain under deep water, are floodSnowSinkState.fxh's (the spray
//     round the mouth reads the same numbers there).
//   - THE RINGS WHERE A WATER COLUMN LANDS are drawn with this shader too (floodSnowRings.psh), told apart by a rate of nothing (Flow.w 0): their piece is
//     kRim times the radius given, whole wherever water stands round the place, as it was.
// A piece that is not there (no pool, no fall) has every corner at the drain's middle: triangles of no size, which the card draws nothing of.
// Every number from the game is held to its range by clamp, max, min and saturate alone; the picks choose between two finite numbers by a comparison of
// finite numbers (rain.vsh's own way: a vertex shader works out both sides, and neither side here divides or roots).

#include "snowPools.fxh"   // a pool's level from the card's pictures: the one the ground's corners rise to

struct VS_INPUT
{
    float2 Grid : POSITION;     // x: how far round, 0 to 1 (1 meets 0); y: how far in, 0 at the rim to 1 at the middle
};

struct VS_OUTPUT
{
    float4 Position : POSITION;
    float4 Tex0     : TEXCOORD0;   // x: the level of the water round the drain (y, mm; y grows down); y: how far the funnel's surface is under it at the mouth's
                                   // lip (mm; the rings: nothing they read); z: how much funnel there is, 0 to 1 (the rings: how much of the piece); w: the
                                   // piece's radius at its rim (mm)
    float4 Tex1     : TEXCOORD1;   // x, y, z: this corner's place in the world (mm); w: how far ahead of the eye it is (mm)
    float4 Tex2     : TEXCOORD2;   // x, y: the drain's middle, the world's x and z (mm); z: the time now (s), inside the pattern's repeat; w: the mouth's radius
                                   // (mm; the rings: nothing they read)
};

float4 WorldToView[3]    : register(c0);    // the game's ViewMatrix, a line for each of x, y and z
float4 ProjectionDown[4] : register(c3);    // the game's projection, read down its columns
float4 Drain             : register(c7);    // x, z: the drain's middle in the world (mm); y: its height (y grows down); w: its radius (mm)
float4 Flow              : register(c8);    // x: the ground's y under it; y: the time now (s), kept inside the pattern's repeat; z: how many ropes go round the funnel;
                                            // w: the most it takes, litres a second (0: no rate to be a share of: whole wherever water stands round it, as the
                                            // rings where a column lands are drawn with this shader)
float4 CardMapPlace      : register(c42);   // where the card's water map lies: its low corner's world x and z, and one over its size along each
float4 CardMapSize       : register(c43);   // the card's pictures' texels across and along, and one over each; all 0 when there is no card's water to read
float4 CardRows          : register(c44);   // the tall picture (snowPools.fxh CardUvOf): the rows of this piece's own sheet, set by the drawing before each piece (a sheet a floor)
sampler2D CardDepth      : register(s0);    // the card's water, mm, a texel a cell
sampler2D CardCells      : register(s1);    // the cells' picture the card was sent: a, each cell's ground y

#include "floodSnowSinkState.fxh"   // the water at the drain: its level round it, the fall at the mouth, the mouth's radius

static const float kRim = 1.6f;              // the rings' piece is this many times the radius it is given wide (water_column.h kSinkRim: the same number)
static const float kOver = 4.0f;             // mm: the piece lies this far over the water's level, so it is drawn in front of the water's own surface

// vs_main: lays a flat round piece on the water over a water drain, at the level of the water round it, as wide as the swirl round the drain's mouth, and hands on how far the surface falls at the mouth.
VS_OUTPUT vs_main(in VS_INPUT In)
{
    VS_OUTPUT Out;

    SinkState state = SinkStateNow();

    // a drain's funnel, or the rings where a column lands (no rate to be a share of)
    float isSink = min(max(Flow.w, 0.0f), 100000.0f) > 0.001f ? 1.0f : 0.0f;
    float rim = lerp(clamp(Drain.w, 0.0f, kSinkMostRadius) * kRim, state.mouth * kSwirl, isSink);
    float much = lerp(state.takes, state.shown, isSink);

    // a piece that is not there: every corner at the drain's middle
    float there = much > 0.001f ? 1.0f : 0.0f;
    float reach = rim * (1.0f - saturate(In.Grid.y)) * there;

    float turn = In.Grid.x * 6.28318530718f;
    float4 world = float4(Drain.x + cos(turn) * reach, state.level - kOver, Drain.z + sin(turn) * reach, 1.0f);
    float3 view = float3(dot(world, WorldToView[0]), dot(world, WorldToView[1]), dot(world, WorldToView[2]));
    float4 onList = float4(view.x, -view.y, view.z, 1.0f);

    Out.Position = float4(dot(onList, ProjectionDown[0]), dot(onList, ProjectionDown[1]), dot(onList, ProjectionDown[2]), dot(onList, ProjectionDown[3]));
    Out.Tex0 = float4(state.level, state.fall, much, max(rim, 1.0f));
    Out.Tex1 = float4(world.xyz, view.z);
    Out.Tex2 = float4(Drain.x, Drain.z, clamp(Flow.y, 0.0f, 3600.0f), max(state.mouth, 1.0f));

    return Out;
}
