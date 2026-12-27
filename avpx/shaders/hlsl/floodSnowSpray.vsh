// floodSnowSpray.vsh: THE SPRAY WHERE A WATER COLUMN STRIKES, every drop moved here on the card. Written 2026-12-27 for the AvP port.
// Where the water falling from a water source reaches its floor, drops are thrown up and outward and fall back. They were first the game's own particles,
// moved one by one by the processor: 1200 of them took a frame's "views" from 4 ms to 30 (seen the same day). Here the processor moves nothing: it sends the
// same corners every frame (water_column.h MakeSpray: for each drop four numbers that are its own for good, and which corner of its streak this is), and each
// corner works out where its drop is NOW from the time alone:
//   - A DROP'S LIFE is a whole part of the pattern's repeat (40 s over a whole number from 27 to 80: half a second to a second and a half), so when the clock
//     wraps every drop is where it was. Its own start within that life is one of its four numbers, so they are not born together.
//   - IT IS BORN on the column's foot, anywhere on it (even over its area), a little over the floor, and THROWN up and outward from the column's middle by the
//     speed the water strikes at: up at kUpFrom to kUpTo of it, out at kOutFrom to kOutTo of it. Then it falls as
//     anything does. A drop that has fallen back under the floor is not drawn until it is born again.
//   - IT IS DRAWN AS A SHORT STREAK along the way it moves (where it was a twentieth of a second ago to where it is), a few mm wide, turned to face the eye
//     on the screen. It fades in as it is born and out over its life.
// No picture is read. Every number from the game is held to its range by clamp, max and saturate alone; nothing is divided by a number that can be nothing.
// The look is floodSnowSpray.psh; the draw is AvPxWaterColumn_DrawOnCard in avpx/renderer/shared/flood_snow_draw.cpp.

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
float4 Foot              : register(c7);    // x, z: the column's middle in the world (mm); y: its floor (y grows down); w: its foot's radius (mm)
float4 Throw             : register(c8);    // x: the speed the water strikes at, mm a second; y: the time now (s), kept inside the pattern's repeat; z: the
                                            // pattern's repeat (s); w: a drop's width (mm)

static const float kGravity = 10000.0f;         // mm a second, each second (the game's own spray falls by this)
static const float kUpFrom = 0.12f, kUpTo = 0.38f;     // a drop leaves upward at this share of the speed the water strikes at (a look's numbers)
static const float kOutFrom = 0.03f, kOutTo = 0.18f;   // and outward at this share
static const float kLeastImpact = 1500.0f, kMostImpact = 15000.0f;   // mm a second: the speed the spray is thrown by is held between these
static const float kTail = 0.05f;               // seconds: the streak runs from where the drop was this long ago to where it is
static const float kOver = 50.0f;               // mm: a drop is born this far over the floor

// Where a drop is, t seconds after it was born: thrown up and outward, falling (y grows down: up is less)
float3 DropAt(float2 born, float2 outward, float up, float along, float floorY, float t)
{
    return float3(born.x + outward.x * along * t, floorY - kOver - up * t + 0.5f * kGravity * t * t, born.y + outward.y * along * t);
}

// vs_main: puts each corner of each spray drop's streak where the drop is now, from the time alone: born on the column's foot, thrown up and outward, falling back.
VS_OUTPUT vs_main(in VS_INPUT In)
{
    VS_OUTPUT Out;

    float4 own = saturate(In.Own);
    float repeat = clamp(Throw.z, 1.0f, 3600.0f);
    float lives = floor(lerp(27.0f, 80.0f, own.w) + 0.5f);        // how many of its lives are in the pattern's repeat: a whole number
    float life = repeat / lives;
    float t = frac(clamp(Throw.y, 0.0f, 3600.0f) / life + own.z) * life;   // seconds since it was born

    float impact = clamp(Throw.x, kLeastImpact, kMostImpact);
    float turn = own.x * 6.28318530718f;
    float2 outward = float2(cos(turn), sin(turn));
    float2 born = Foot.xz + outward * (clamp(Foot.w, 0.0f, 400000.0f) * sqrt(own.y));
    // (two more chances made of its own numbers, so it needs no more of them: how hard up, how hard out)
    float up = impact * lerp(kUpFrom, kUpTo, frac(own.x * 7.31f + own.w * 3.17f));
    float along = impact * lerp(kOutFrom, kOutTo, frac(own.y * 5.77f + own.z * 9.13f));

    float3 head = DropAt(born, outward, up, along, Foot.y, t);
    float3 tail = DropAt(born, outward, up, along, Foot.y, max(t - kTail, 0.0f));
    float3 headView = float3(dot(float4(head, 1.0f), WorldToView[0]), dot(float4(head, 1.0f), WorldToView[1]), dot(float4(head, 1.0f), WorldToView[2]));
    float3 tailView = float3(dot(float4(tail, 1.0f), WorldToView[0]), dot(float4(tail, 1.0f), WorldToView[1]), dot(float4(tail, 1.0f), WorldToView[2]));

    // the streak's side, on the screen: square to the way it runs there (a streak seen end on has no way: taken as across)
    float2 runs = headView.xy - tailView.xy;
    float2 way = (runs + float2(0.001f, 0.0f)) / max(length(runs + float2(0.001f, 0.0f)), 0.001f);
    float2 side = float2(-way.y, way.x);
    float3 view = lerp(tailView, headView, saturate(In.Corner.y)) + float3(side * (clamp(In.Corner.x, -1.0f, 1.0f) * 0.5f * clamp(Throw.w, 1.0f, 200.0f)), 0.0f);
    float4 onList = float4(view.x, -view.y, view.z, 1.0f);

    // how much of it is shown: in as it is born, out over its life, and none once it has fallen back under the floor
    float shown = saturate(t / 0.06f) * saturate(1.0f - t / life) * saturate((Foot.y - head.y) / 30.0f + 1.0f);

    Out.Position = float4(dot(onList, ProjectionDown[0]), dot(onList, ProjectionDown[1]), dot(onList, ProjectionDown[2]), dot(onList, ProjectionDown[3]));
    Out.Tex0 = float4(clamp(In.Corner.x, -1.0f, 1.0f), saturate(In.Corner.y), shown, 0.0f);

    return Out;
}
