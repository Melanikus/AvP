// floodSnowSprayStreak.fxh: A SPRAY DROP'S LIFE AND ITS STREAK, shared by the vertex shaders that move spray drops on the card. Written 2026-12-27 for the
// AvP port. The spray where a water column strikes (floodSnowSpray.vsh) and the spray round a water drain's mouth (floodSnowSinkSpray.vsh) differ only in
// where a drop is born and how it is thrown. What they share is here, once:
//   - A DROP'S LIFE is a whole part of the pattern's repeat (the repeat over a whole number from 27 to 80: half a second to a second and a half when the
//     repeat is 40 s), so when the clock wraps every drop is where it was. Its own start within that life is one of its four numbers, so they are not born
//     together.
//   - IT FALLS as anything does from where it was born, thrown up and along the ground (y grows down: up is less).
//   - IT IS DRAWN AS A SHORT STREAK along the way it moves (where it was a twentieth of a second ago to where it is), a few mm wide, turned to face the eye
//     on the screen.
// The including file declares WorldToView and ProjectionDown before this file. Every number is held to its range by clamp, max and saturate alone; nothing
// is divided by a number that can be nothing.

static const float kDropGravity = 10000.0f;     // mm a second, each second (the game's own spray falls by this)
static const float kTail = 0.05f;               // seconds: the streak runs from where the drop was this long ago to where it is

// How long a drop's life is (seconds) and how far into it the drop is now, from its own numbers (z: its start within its life; w: which life), the time now
// and the pattern's repeat
void DropLife(float4 own, float nowSeconds, float repeatSeconds, out float life, out float t)
{
    float repeat = clamp(repeatSeconds, 1.0f, 3600.0f);
    float lives = floor(lerp(27.0f, 80.0f, own.w) + 0.5f);        // how many of its lives are in the pattern's repeat: a whole number

    life = repeat / lives;
    t = frac(clamp(nowSeconds, 0.0f, 3600.0f) / life + own.z) * life;
}

// Where a drop is, t seconds after it was born at born (world x, z) and bornY: thrown up, and along the ground the way `along` (x, z, mm a second), falling
float3 DropAt(float2 born, float bornY, float2 along, float up, float t)
{
    return float3(born.x + along.x * t, bornY - up * t + 0.5f * kDropGravity * t * t, born.y + along.y * t);
}

// A corner of the drop's streak on the screen: between where the drop was (tail) and where it is (head), out to the streak's side, which is square to the way
// it runs there (a streak seen end on has no way: taken as across). corner.x: -1 or 1, the side; corner.y: 0 its tail, 1 its head; width in mm
float4 StreakCorner(float3 head, float3 tail, float2 corner, float width)
{
    float3 headView = float3(dot(float4(head, 1.0f), WorldToView[0]), dot(float4(head, 1.0f), WorldToView[1]), dot(float4(head, 1.0f), WorldToView[2]));
    float3 tailView = float3(dot(float4(tail, 1.0f), WorldToView[0]), dot(float4(tail, 1.0f), WorldToView[1]), dot(float4(tail, 1.0f), WorldToView[2]));
    float2 runs = headView.xy - tailView.xy;
    float2 way = (runs + float2(0.001f, 0.0f)) / max(length(runs + float2(0.001f, 0.0f)), 0.001f);
    float2 side = float2(-way.y, way.x);
    float3 view = lerp(tailView, headView, saturate(corner.y)) + float3(side * (clamp(corner.x, -1.0f, 1.0f) * 0.5f * clamp(width, 1.0f, 200.0f)), 0.0f);
    float4 onList = float4(view.x, -view.y, view.z, 1.0f);

    return float4(dot(onList, ProjectionDown[0]), dot(onList, ProjectionDown[1]), dot(onList, ProjectionDown[2]), dot(onList, ProjectionDown[3]));
}
