// floodSnowSinkSpray.vsh: THE SPRAY ROUND A WATER DRAIN'S MOUTH, every drop moved here on the card. Written 2026-12-27 for the AvP port.
// Where the water running in to a water drain goes over the lip of its funnel's mouth (floodSnowSink.psh: the drain's radius is the mouth), drops are thrown
// up and fall into the hole, as they are where a water column strikes (floodSnowSpray.vsh). The processor moves nothing: it sends the same corners every
// frame (water_column.h MakeSpray, the same ones the columns' spray is drawn with), and each corner works out where its drop is NOW from the time alone:
//   - WHERE THE LIP IS comes from the card's pictures, by the same sums the funnel is laid with (floodSnowSinkState.fxh): the mouth's radius, the level of
//     the water round the drain, and how far the surface has fallen at the lip. So the drops are on the funnel's lip wherever the water stands, and there
//     are none while the surface does not fall (no water running in: nothing shown).
//   - A DROP IS BORN on the lip's circle, a little either side of it, and THROWN up and inward, toward the hole, by the speed the water has gained falling
//     to the lip (held between kLeastStrike and kMostStrike). Then it falls as anything does, into the hole, and is not drawn once it is as far down the
//     hole as the hole goes.
//   - Its life, its fall and its streak on the screen are floodSnowSprayStreak.fxh's (shared with the columns' spray). It fades in as it is born and out
//     over its life.
// The look is floodSnowSpray.psh; the draw is AvPxWaterColumn_DrawOnCard in avpx/renderer/shared/flood_snow_draw.cpp. Every number from the game is held to
// its range by clamp, max, min and saturate alone; nothing is divided by a number that can be nothing, and no root is taken of a number that can be under
// nothing.

#include "snowPools.fxh"   // a pool's level from the card's pictures

struct VS_INPUT
{
    float4 Own    : POSITION;    // the drop's own four numbers, 0 to 1 each: where round the mouth, how far either side of the lip, its start within its life, which life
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
float4 Drain             : register(c7);    // x, z: the drain's middle in the world (mm); y: its height (y grows down); w: its radius (mm)
float4 Flow              : register(c8);    // x: the ground's y under it; y: the time now (s), kept inside the pattern's repeat; z: nothing read here; w: the most
                                            // it takes, litres a second
float4 Throw             : register(c9);    // x: the pattern's repeat (s); y: a drop's width (mm); z, w: nothing
float4 CardMapPlace      : register(c42);   // where the card's water map lies: its low corner's world x and z, and one over its size along each
float4 CardMapSize       : register(c43);   // the card's pictures' texels across and along, and one over each; all 0 when there is no card's water to read
float4 CardRows          : register(c44);   // the tall picture (snowPools.fxh CardUvOf): the rows of this piece's own sheet, set by the drawing before each piece (a sheet a floor)
sampler2D CardDepth      : register(s0);    // the card's water, mm, a texel a cell
sampler2D CardCells      : register(s1);    // the cells' picture the card was sent: a, each cell's ground y

#include "floodSnowSinkState.fxh"     // the water at the drain: its level round it, the fall at the mouth, the mouth's radius
#include "floodSnowSprayStreak.fxh"   // a drop's life, its fall and its streak on the screen

static const float kUpFrom = 0.15f, kUpTo = 0.5f;      // a drop leaves upward at this share of the speed the water strikes the lip at (a look's numbers)
static const float kInFrom = 0.05f, kInTo = 0.3f;      // and inward, toward the hole, at this share
static const float kLeastStrike = 1200.0f, kMostStrike = 9000.0f;   // mm a second: the speed the spray is thrown by is held between these
static const float kLipBand = 0.06f;            // a drop is born within this share of the mouth's radius either side of the lip
static const float kOver = 30.0f;               // mm: a drop is born this far over the water at the lip

// vs_main: puts each corner of each spray drop's streak where the drop is now, from the time alone: born on the lip of the drain's mouth, thrown up and inward, falling into the hole.
VS_OUTPUT vs_main(in VS_INPUT In)
{
    VS_OUTPUT Out;

    SinkState state = SinkStateNow();
    float4 own = saturate(In.Own);
    float life, t;   // its life, and the seconds since it was born

    DropLife(own, Flow.y, Throw.x, life, t);

    // the lip: the mouth's circle, at the water's level less how far the surface has fallen there (y grows down: lower is more)
    float lipY = state.level + state.fall;
    float strike = clamp(sqrt(2.0f * kSinkGravity * max(state.fall, 0.0f)), kLeastStrike, kMostStrike);
    float turn = own.x * 6.28318530718f;
    float2 outward = float2(cos(turn), sin(turn));
    float2 born = Drain.xz + outward * (state.mouth * (1.0f + kLipBand * (2.0f * own.y - 1.0f)));
    // (two more chances made of its own numbers, so it needs no more of them: how hard up, how hard in)
    float up = strike * lerp(kUpFrom, kUpTo, frac(own.x * 7.31f + own.w * 3.17f));
    float inward = strike * lerp(kInFrom, kInTo, frac(own.y * 5.77f + own.z * 9.13f));

    float3 head = DropAt(born, lipY - kOver, -outward * inward, up, t);
    float3 tail = DropAt(born, lipY - kOver, -outward * inward, up, max(t - kTail, 0.0f));

    // how much of it is shown: in as it is born, out over its life, none once it is as far down the hole as the hole goes, and none while the surface does
    // not fall or the piece is the rings' (no rate to be a share of)
    float isSink = min(max(Flow.w, 0.0f), 100000.0f) > 0.001f ? 1.0f : 0.0f;
    float shown = saturate(t / 0.06f) * saturate(1.0f - t / life) * saturate((lipY + state.throat - head.y) / 30.0f + 1.0f) * state.shown * isSink;

    Out.Position = StreakCorner(head, tail, In.Corner.xy, Throw.y);
    Out.Tex0 = float4(clamp(In.Corner.x, -1.0f, 1.0f), saturate(In.Corner.y), shown, 0.0f);

    return Out;
}
