// floodSnowSinkState.fxh: THE WATER AT A WATER DRAIN, read from the card's pictures by a vertex shader. Written 2026-12-27 for the AvP port.
// Two vertex shaders need the same numbers about a drain and must agree on them: the funnel's (floodSnowSink.vsh) and the spray round its mouth
// (floodSnowSinkSpray.vsh). They are worked out here, once. A third reads only the first of them, with the column's foot given as the drain: the spray where
// a water column strikes (floodSnowSpray.vsh) is born on the level of the water standing round the foot, where the column's rings lie:
//   - THE WATER ROUND THE DRAIN: its level, the mean of the wet places among eight round it, just outside it (kRound radii from its middle).
//   - THE WATER OVER THE DRAIN: its level at the drain's own middle.
//   - THE FALL AT THE MOUTH. A drain that takes more than reaches it keeps the water over itself down at its own height (the card's step does that), while
//     the water round it stands higher by the head that drives it in. So the surface really falls, from the water round the drain to the water over it, and
//     that fall is the funnel's: with the water over the drain down at the drain's height it is the whole head, and at the mouth no water stands over the
//     drain at all.
//   - A DRAIN UNDER DEEP WATER (more reaches it than it takes, so water stands over it): the surface far above it shows a whirlpool's dimple with a SMALLER
//     mouth, the smaller the deeper the drain is, and as deep as the share of its flow it takes (the flow reckoned as over a round weir: the drain's rim,
//     times the head, times the speed that head gives, times kWeir, a look's number).
// The including file declares, before this file: Drain (x, z: the drain's middle, mm; y: its height, y grows down; w: its radius, mm), Flow (x: the ground's y
// under it; w: the most it takes, litres a second), CardMapPlace, CardMapSize, CardRows, the samplers CardDepth and CardCells, and includes snowPools.fxh.
// Every number from the game is held to its range by clamp, max, min and saturate alone; nothing is divided by a number that can be nothing, and no root is
// taken of a number that can be under nothing.

static const float kSinkMostRadius = 100000.0f;  // mm (water_taps.h kTapMostRadius)
static const float kRound = 1.3f;                // the water's level is read this many times the drain's radius from its middle: just outside it
static const float kWeir = 1.8f;                 // (chosen) how much of the head's own speed the water runs in at, for the flow reckoned from the head
static const float kSinkGravity = 9810.0f;       // mm a second, each second
static const float kSwirl = 3.0f;                // the swirl round the mouth reaches this many times the mouth's radius
static const float kLeastMouth = 0.1f;           // a deep drain's mouth at the surface is never under this share of the drain's radius
static const float kThroat = 1.0f;               // inside the mouth the hole goes on down by this many times the mouth's radius

// ONE PLACE AT THE DRAIN: how much it counts (1: on the map, a ground of this sheet, wet; less for a film under 5 mm; 0 else) and its water's level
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

// WHAT THE WATER DOES AT THE DRAIN
struct SinkState
{
    float level;    // the level of the water standing round the drain (y, mm; y grows down)
    float deep;     // how deep that water is over the drain's ground (mm; 0 with none)
    float takes;    // the share of its whole flow the drain takes, 0 to 1 (1 with no rate to be a share of)
    float fall;     // how far the funnel's surface is under that level at the mouth's lip (mm)
    float mouth;    // the mouth's radius at the surface (mm): the drain's own, less over a drain under deep water
    float throat;   // how far the hole goes on down inside the mouth (mm)
    float shown;    // how much funnel there is at all, 0 to 1: none while the surface does not fall
};

SinkState SinkStateNow()
{
    SinkState state;
    float radius = clamp(Drain.w, 0.0f, kSinkMostRadius);
    float around = radius * kRound;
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
    float height = clamp(Drain.y, -20000000.0f, 20000000.0f);
    float wet = saturate(counted);

    state.level = clamp(summed / max(counted, 0.001f), ground - 100000.0f, ground);   // (never under the drain's own ground, nor more than 100 m over it)
    state.deep = (ground - state.level) * wet;

    // THE HEAD THAT DRIVES THE WATER IN, and the flow it gives over the drain's rim as over a round weir (litres a second: a litre is a million cubic mm)
    float head = min(max(height - state.level, 0.0f), 20000.0f) * wet;
    float runsIn = 6.28318530718f * radius * kWeir * sqrt(kSinkGravity * head) * head / 1000000.0f;
    float whole = min(max(Flow.w, 0.0f), 100000.0f);

    state.takes = (whole > 0.001f ? saturate(runsIn / max(whole, 0.001f)) : 1.0f) * saturate(state.deep / 20.0f);

    // THE WATER OVER THE DRAIN ITSELF: how far it stands over the drain's height at its middle (0 when the drain keeps it down, or the middle is dry)
    float countsOver, levelOver;

    RoundAt(Drain.xz, countsOver, levelOver);

    float over = min(max(height - levelOver, 0.0f), head) * saturate(countsOver);

    // THE MOUTH: the drain's own radius, less the deeper the drain lies under standing water
    state.mouth = radius * max(radius / max(radius + over, 1.0f), kLeastMouth);

    // THE FALL AT THE MOUTH: the surface's own fall from the water round the drain to the water over it, and over a drain under water the whirlpool's dimple
    // besides, no deeper than the water over the drain nor than the mouth is wide, by the share of its flow it takes
    float dimple = min(over, state.mouth) * state.takes;

    state.fall = min((head - over) + dimple, 20000.0f);
    state.shown = saturate(state.fall / 40.0f) * wet;
    state.throat = state.mouth * kThroat * state.shown;

    return state;
}
