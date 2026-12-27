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
// THE SAME GRID ALSO DRAWS THE SPRAY (Shape says which is drawn): where the column strikes, a shell that rises from the foot and opens as it rises; at the
// mouth, a short shell from the mouth down that opens a little. Their look is the pixel shader's; here only where they stand. All three shapes are worked out
// for every corner and the one asked for is taken by its share (0 or 1): no pick.
// No picture is read here. Every number comes from the game, which checks them; the ones divided by or rooted are held to their ranges here as well, by max and
// saturate alone (a vertex shader has no pick: both sides of a choice are worked out and mixed).

struct VS_INPUT
{
    float2 Grid : POSITION;     // x: how far round the column, 0 to 1 (1 meets 0); y: how far down, 0 at the mouth to 1 at the floor
};

struct VS_OUTPUT
{
    float4 Position : POSITION;
    float4 Tex0     : TEXCOORD0;   // x: its place round the column, in ropes; y: the moment its water left the mouth (s), or for the spray the time now; z: how far down the column,
                                   // or along the spray from where it starts, 0 to 1; w: the radius here (mm)
    float4 Tex1     : TEXCOORD1;   // x, y, z: its place in the world (mm); w: how far ahead of the eye it is (mm)
    float4 Tex2     : TEXCOORD2;   // x, y: the way out of the column here, flat (the world's x and z, unit); z: how much the column widens for each mm down here; w: the water's speed here (mm a second)
};

float4 WorldToView[3]    : register(c0);    // the game's ViewMatrix, a line for each of x, y and z
float4 ProjectionDown[4] : register(c3);    // the game's projection, read down its columns
float4 Mouth             : register(c7);    // x, y, z: the mouth's middle in the world (mm, y grows down); w: the column's radius at the mouth (mm)
float4 Fall              : register(c8);    // x: how far the water falls (mm); y: the speed it leaves the mouth at (mm a second); z: the time now (s), kept inside
                                            // the pattern's repeat; w: how many ropes go round the column

static const float kGravity = 9810.0f;          // mm a second, each second (water_column.h kGravity)
static const float kLeastStartSpeed = 300.0f;   // mm a second (water_column.h kLeastStartSpeed)
static const float kLeastShare = 0.3f;          // the thinnest the column gets, as a share of its start (water_column.h kLeastShare)
static const float kFootFrom = 0.9f;            // the foot spreads from here down
static const float kFootSpread = 1.2f;          // and is this much wider at the floor (1.2: more than twice the column there)
float4 Shape             : register(c10);   // x: what is drawn: 0 the column, 1 the spray where it strikes, 2 the spray at the mouth; y: this shell's width against
                                            // the shape's own (1: the foot's, or the mouth's); z: how high the spray where it strikes rises (mm)

static const float kSprayOpens = 1.6f;          // the spray where it strikes is this much wider at its top than at the foot
static const float kMouthOpens = 0.35f;         // the spray at the mouth, at its end than at the mouth
static const float kMouthReach = 0.6f;          // the spray at the mouth reaches this share of the mouth's radius down, from 200 mm to 1.5 m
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
    float widens = (RadiusAt(saturate(down + 0.01f), start) - radius) / max(0.01f * whole, 1.0f);

    // WHICH SHAPE: the column, or one of the two sprays (each share 1 for its own shape and 0 for the others)
    float kind = clamp(Shape.x, 0.0f, 2.0f);
    float isColumn = saturate(1.0f - kind), isFoot = saturate(1.0f - abs(kind - 1.0f)), isMouth = saturate(kind - 1.0f);
    float shell = clamp(Shape.y, 0.5f, 4.0f);
    float mouthRadius = clamp(Mouth.w, 0.0f, kMostRadius);
    float footSprayRadius = RadiusAt(1.0f, start) * shell * (1.0f + kSprayOpens * down);
    float footSprayUnder = whole - down * clamp(Shape.z, 0.0f, 5000.0f);          // from the floor up (y grows down: up is less)
    float mouthSprayRadius = mouthRadius * shell * (1.0f + kMouthOpens * down);
    float mouthSprayUnder = down * clamp(mouthRadius * kMouthReach, 200.0f, 1500.0f);   // from the mouth down
    float radiusHere = isColumn * radius + isFoot * footSprayRadius + isMouth * mouthSprayRadius;
    float under = isColumn * fallen + isFoot * footSprayUnder + isMouth * mouthSprayUnder;

    float turn = In.Grid.x * 6.28318530718f;
    float2 outward = float2(cos(turn), sin(turn));
    float4 world = float4(Mouth.x + outward.x * radiusHere, Mouth.y + under, Mouth.z + outward.y * radiusHere, 1.0f);
    float3 view = float3(dot(world, WorldToView[0]), dot(world, WorldToView[1]), dot(world, WorldToView[2]));
    float4 onList = float4(view.x, -view.y, view.z, 1.0f);

    Out.Position = float4(dot(onList, ProjectionDown[0]), dot(onList, ProjectionDown[1]), dot(onList, ProjectionDown[2]), dot(onList, ProjectionDown[3]));
    float now = clamp(Fall.z, 0.0f, 3600.0f);

    Out.Tex0 = float4(In.Grid.x * clamp(Fall.w, 4.0f, 4096.0f), now - isColumn * (speed - start) / kGravity, down, radiusHere);
    Out.Tex1 = float4(world.xyz, view.z);
    Out.Tex2 = float4(outward, isColumn * widens, speed);

    return Out;
}
