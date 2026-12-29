// floodSnowSpray.vsh: THE SPRAY WHERE A WATER COLUMN STRIKES, every drop moved here on the card. Written 2026-12-27 for the AvP port.
// Where the water falling from a water source reaches its floor, drops are thrown up and outward and fall back. They were first the game's own particles,
// moved one by one by the processor: 1200 of them took a frame's "views" from 4 ms to 30 (seen the same day). Here the processor moves nothing: it sends the
// same corners every frame (water_column.h MakeSpray: for each drop four numbers that are its own for good, and which corner of its streak this is), and each
// corner works out where its drop is NOW from the time alone:
//   - A DROP'S LIFE, its fall and its streak on the screen are floodSnowSprayStreak.fxh's (shared with the spray round a drain's mouth).
//   - IT IS BORN on the column's foot, anywhere on it (even over its area), a little over THE WATER STANDING THERE (over the floor where none stands), and
//     THROWN up and outward from the column's middle by the speed the water strikes at: up at kUpFrom to kUpTo of it, out at kOutFrom to kOutTo of it. Then
//     it falls as anything does. A drop that has fallen back under the water's level is not drawn until it is born again.
//   - THE WATER'S LEVEL at the foot is read from the card's water pictures by the sums the rings where the column lands and a drain's funnel read it by
//     (floodSnowSinkState.fxh: the mean of the wet places round the foot), so the spray stands where the rings lie. A column that strikes a pool strikes
//     its surface: born at the floor, the drops of a pool deeper than they are thrown high were never seen. With no card's water to read (CardMapSize all
//     0) nothing counts as wet and the drops are born over the floor.
//   - It fades in as it is born and out over its life.
// Every number from the game is held to its range by clamp, max and saturate alone; nothing is divided by a number that can be nothing.
// The look is floodSnowSpray.psh; the draw is AvPxWaterColumn_DrawOnCard in avpx/renderer/shared/flood_snow_draw.cpp.

#include "snowPools.fxh"   // a pool's level from the card's pictures

struct VS_INPUT
{
    float4 Own    : POSITION;    // the drop's own four numbers, 0 to 1 each: where round the foot, how far out on it, its start within its life, which life
    float4 Corner : TEXCOORD0;   // x: -1 or 1, the streak's side; y: 0 its tail, 1 its head; z, w: nothing
    float3 Spare  : TEXCOORD1;   // nothing (the rain's corners have three more numbers; these share their layout)
};

struct VS_OUTPUT
{
    float4 Position : POSITION;
    float4 Tex0     : TEXCOORD0;   // x: across the streak, -1 to 1; y: along it, 0 to 1; z: how much of the drop is shown, 0 to 1; w: nothing
};

float4 WorldToView[3]    : register(c0);    // the game's ViewMatrix, a line for each of x, y and z
float4 ProjectionDown[4] : register(c3);    // the game's projection, read down its columns
float4 Drain             : register(c7);    // THE COLUMN'S FOOT, under the name the shared sums read it by: x, z: the column's middle in the world (mm); y: its
                                            // floor (y grows down); w: its foot's radius (mm)
float4 Throw             : register(c8);    // x: the speed the water strikes at, mm a second; y: the time now (s), kept inside the pattern's repeat; z: the
                                            // pattern's repeat (s); w: a drop's width (mm)
float4 Flow              : register(c9);    // x: the floor's y under the foot (the ground the water's depth is counted from); y, z: nothing; w: 0, no rate (a
                                            // column takes no water)
float4 CardMapPlace      : register(c42);   // where the card's water map lies: its low corner's world x and z, and one over its size along each
float4 CardMapSize       : register(c43);   // the card's pictures' texels across and along, and one over each; all 0 when there is no card's water to read
float4 CardRows          : register(c44);   // the tall picture (snowPools.fxh CardUvOf): the rows of the foot's own sheet, set by the drawing before each column's spray
sampler2D CardDepth      : register(s0);    // the card's water, mm, a texel a cell
sampler2D CardCells      : register(s1);    // the cells' picture the card was sent: a, each cell's ground y

static const float kUpFrom = 0.12f, kUpTo = 0.38f;     // a drop leaves upward at this share of the speed the water strikes at (a look's numbers)
static const float kOutFrom = 0.03f, kOutTo = 0.18f;   // and outward at this share
static const float kLeastImpact = 1500.0f, kMostImpact = 15000.0f;   // mm a second: the speed the spray is thrown by is held between these
static const float kOver = 50.0f;               // mm: a drop is born this far over the water (over the floor where none stands)

#include "floodSnowSinkState.fxh"     // the water standing round the foot: its level and how deep it is over the floor (the rest of its numbers are a drain's; not read here)
#include "floodSnowSprayStreak.fxh"   // a drop's life, its fall and its streak on the screen, shared with the spray round a drain's mouth

// vs_main: puts each corner of each spray drop's streak where the drop is now, from the time and the water's level at the foot: born on the water there, thrown up and outward, falling back.
VS_OUTPUT vs_main(in VS_INPUT In)
{
    VS_OUTPUT Out;

    float4 own = saturate(In.Own);
    float life, t;   // its life, and the seconds since it was born

    DropLife(own, Throw.y, Throw.z, life, t);

    float impact = clamp(Throw.x, kLeastImpact, kMostImpact);
    float turn = own.x * 6.28318530718f;
    float2 outward = float2(cos(turn), sin(turn));
    float2 born = Drain.xz + outward * (clamp(Drain.w, 0.0f, 400000.0f) * sqrt(own.y));
    // (two more chances made of its own numbers, so it needs no more of them: how hard up, how hard out)
    float up = impact * lerp(kUpFrom, kUpTo, frac(own.x * 7.31f + own.w * 3.17f));
    float along = impact * lerp(kOutFrom, kOutTo, frac(own.y * 5.77f + own.z * 9.13f));

    // THE WATER'S LEVEL AT THE FOOT (y grows down, so less the depth): the floor's own height with no water standing there
    float waterY = Drain.y - SinkStateNow().deep;

    float3 head = DropAt(born, waterY - kOver, outward * along, up, t);
    float3 tail = DropAt(born, waterY - kOver, outward * along, up, max(t - kTail, 0.0f));

    // how much of it is shown: in as it is born, out over its life, and none once it has fallen back under the water's level
    float shown = saturate(t / 0.06f) * saturate(1.0f - t / life) * saturate((waterY - head.y) / 30.0f + 1.0f);

    Out.Position = StreakCorner(head, tail, In.Corner.xy, Throw.w);
    Out.Tex0 = float4(clamp(In.Corner.x, -1.0f, 1.0f), saturate(In.Corner.y), shown, 0.0f);

    return Out;
}
