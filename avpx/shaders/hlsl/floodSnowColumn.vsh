// floodSnowColumn.vsh: THE WATER FALLING FROM A SOURCE TO THE FLOOR IT POURS ONTO, as a round column: where each of its corners stands. Written 2026-12-27 for the
// AvP port. Without it a water source's water only appears on the floor under it. See AvPxWaterColumn_DrawOnCard in avpx/renderer/shared/flood_snow_draw.cpp; the
// look is floodSnowColumn.psh.
//
// One grid of corners is the only shape, made once (water_column.h MakeGrid): each corner says how far round the column it is and how far down. Each column is
// one draw of it. The sums are falling water's own, the ones water_column.h holds and tests/water_column_test.cpp runs:
//   - the water leaves the mouth at the speed that carries its litres a second through the column's start (worked out by the game), and speeds up as anything
//     falling does;
//   - the same water passes every height each second, so the column is THINNER where it runs faster: its radius goes by the root of (start speed over the speed
//     there), not under a least share of its start (real water breaks into spray before it thins to a thread);
//   - a rope of the water keeps THE MOMENT IT LEFT THE MOUTH: the time now less the time its fall has taken. The pixel shader draws the water's ropes and folds
//     by that moment, so they run faster and stretch lower down;
//   - THE FOOT SPREADS over the last tenth of the fall, where the water strikes and is thrown outward.
//   - IT RUNS FROM ITS MOUTH TO WHERE ITS WATER LANDS: straight down under a source that lies flat, leaning along its axis under a turned one. The game gives
//     the run and two ways square to it (water_column.h Axes); the column's round is laid square to its run, so a leaning column is still round.
// No picture is read here. Every number comes from the game, which checks them; the ones divided by or rooted are held to their ranges here as well, by max and
// saturate alone (a vertex shader has no pick: both sides of a choice are worked out and mixed).

struct VS_INPUT
{
    float2 Grid : POSITION;     // x: how far round the column, 0 to 1 (1 meets 0); y: how far down, 0 at the mouth to 1 at the floor
};

struct VS_OUTPUT
{
    float4 Position : POSITION;
    float4 Tex0     : TEXCOORD0;   // x: its place round the column, in ropes; y: the moment its water left the mouth (s); z: how far down, 0 to 1; w: the column's radius here (mm)
    float4 Tex1     : TEXCOORD1;   // x, y, z: its place in the world (mm); w: how far ahead of the eye it is (mm)
    float4 Tex2     : TEXCOORD2;   // x, y, z: the way out of the column here, in the world (unit, square to its run); w: how much the column widens for each mm along its run here
    float4 Tex3     : TEXCOORD3;   // x, y, z: the way the column runs, in the world (unit); w: nothing
};

float4 WorldToView[3]    : register(c0);    // the game's ViewMatrix, a line for each of x, y and z
float4 ProjectionDown[4] : register(c3);    // the game's projection, read down its columns
float4 Mouth             : register(c7);    // x, y, z: the mouth's middle in the world (mm, y grows down); w: the column's radius at the mouth (mm)
float4 Run               : register(c9);    // x, y, z: from the mouth's middle to where the water lands (mm); w: how long that is (mm)
float4 Across1           : register(c10);   // x, y, z: a way square to the run (unit): the round's first way
float4 Across2           : register(c11);   // x, y, z: the way square to both (unit): the round's second way
float4 Fall              : register(c8);    // x: how far the water falls (mm); y: the speed it leaves the mouth at (mm a second); z: the time now (s), kept inside
                                            // the pattern's repeat; w: how many ropes go round the column

static const float kGravity = 9810.0f;          // mm a second, each second (water_column.h kGravity)
static const float kLeastStartSpeed = 300.0f;   // mm a second (water_column.h kLeastStartSpeed)
static const float kLeastShare = 0.3f;          // the thinnest the column gets, as a share of its start (water_column.h kLeastShare)
static const float kFootFrom = 0.9f;            // the foot spreads from here down
static const float kFootSpread = 1.2f;          // and is this much wider at the floor (1.2: more than twice the column there)
static const float kMostStartSpeed = 1000000.0f; // mm a second: a start speed past it is held to it (the fastest the game sends is under a twentieth of it)
static const float kMostFall = 200000.0f;       // mm (water_column.h kMostFall)
static const float kMostRadius = 100000.0f;     // mm (water_taps.h kTapMostRadius)

// The column's radius after falling this share of the whole fall
float RadiusAt(float down, float start)
{
    float speed = sqrt(start * start + 2.0f * kGravity * down * clamp(Fall.x, 0.0f, kMostFall));
    float foot = saturate((down - kFootFrom) / (1.0f - kFootFrom));

    return clamp(Mouth.w, 0.0f, kMostRadius) * max(sqrt(start / speed), kLeastShare) * (1.0f + kFootSpread * foot * foot);
}

// vs_main: puts each corner of the grid on a water source's falling column: thinner where the water runs faster, spread at the foot, with the moment its water left the mouth.
VS_OUTPUT vs_main(in VS_INPUT In)
{
    VS_OUTPUT Out;

    float start = clamp(Fall.y, kLeastStartSpeed, kMostStartSpeed);
    float whole = clamp(Fall.x, 0.0f, kMostFall);
    float down = saturate(In.Grid.y);
    float fallen = down * whole;
    float speed = sqrt(start * start + 2.0f * kGravity * fallen);
    float radius = RadiusAt(down, start);
    // how much it widens for each mm down, from the radius a hundredth of the fall further on (the foot's spread leans the surface outward; the thinning, inward)
    float widens = (RadiusAt(saturate(down + 0.01f), start) - radius) / max(0.01f * clamp(Run.w, 0.0f, 2.0f * kMostFall), 1.0f);

    float turn = In.Grid.x * 6.28318530718f;
    float3 outward = Across1.xyz * cos(turn) + Across2.xyz * sin(turn);
    float4 world = float4(Mouth.xyz + Run.xyz * down + outward * radius, 1.0f);
    float3 view = float3(dot(world, WorldToView[0]), dot(world, WorldToView[1]), dot(world, WorldToView[2]));
    float4 onList = float4(view.x, -view.y, view.z, 1.0f);

    Out.Position = float4(dot(onList, ProjectionDown[0]), dot(onList, ProjectionDown[1]), dot(onList, ProjectionDown[2]), dot(onList, ProjectionDown[3]));
    Out.Tex0 = float4(In.Grid.x * clamp(Fall.w, 4.0f, 4096.0f), clamp(Fall.z, 0.0f, 3600.0f) - (speed - start) / kGravity, down, radius);
    Out.Tex1 = float4(world.xyz, view.z);
    Out.Tex2 = float4(outward, widens);
    Out.Tex3 = float4(Run.xyz / max(Run.w, 1.0f), 0.0f);

    return Out;
}
