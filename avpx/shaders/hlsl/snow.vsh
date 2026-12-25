// snow.vsh: AvPx's snow in the world, on the card: the vertex shader that makes every flake fall and places it (the pixel half is snow.psh). Without it
// AvPx's snow would not be drawn. READ FIRST: rain.vsh, whose buffer it takes. It takes the SAME buffer as the rain (rain.vsh: every drop is a fixed
// slanted line from the level's sky, upwind of its landing, to the first surface its path crosses in the roof map, so it never falls under a roof), and draws a FLAKE where the rain
// draws a drop: one small square with a crystal's picture on it (the atlas of 63 crystals, 8 by 8 slots of 128 pixels), made of three corners of a triangle big enough to hold the
// square, with its place a way along its column by the time alone. Everything a flake does comes from its own two random numbers (its rank and its phase) and the clock: nothing is
// kept for a flake on the processor.
//   Dropping: each flake has its own fall speed, 2.5 to 4 metres a second (a storm), and only the lowest 12 metres of its column: a flake is born there and fades in, so the air
//   round the player is full of flakes whatever the height of the sky (a column 60 metres tall would hold one flake in all its length).
//   Spinning: each turns in its own plane at its own rate, either way.
//   Flipping (a third of them): it tumbles about its own axis in its plane, drawn as a square squashed along the perpendicular by the cosine of the tumble, so it goes edge-on and
//   back, brighter face-on.
//   Dancing (another third): a flutter to the side, two sines at different rates and phases (a figure of eight, or a zig-zag), and now and then a short gust along the wind.
//   The rest: a plain slow drift on the column's slant, which is the wind's.

// What the game gives for each corner this vertex shader draws.
struct VS_INPUT
{
    float4 Column : POSITION;    // x and z where the flake starts, at the sky, upwind of its landing; the sky's y; the y it stops at (y grows down)
    float4 Drop   : TEXCOORD0;   // (its speed down: not used here); its phase, 0 to 1; its rank (0 to 1) plus which corner it is (0, 1 or 2); its drift in x for each unit it falls
    float3 Door   : TEXCOORD1;   // the shut door this flake is under, if any: x the y it stops at on that door, y its slot 1 to 32 (0: none); z: its drift in z for each unit it falls
};

// What goes on from this vertex shader to the pixel shader.
struct VS_OUTPUT
{
    float4 Position : POSITION;
    float4 Diffuse  : COLOR0;
    float4 Specular : COLOR1;
    float2 Texture  : TEXCOORD0;   // where on the flake's square this corner is, -1 to 1 across and up
    float2 Cell     : TEXCOORD1;   // the flake's crystal in the atlas: its column and its row
};

// These go straight into these registers: see AvPxRain_DrawOnCard (the same as rain.vsh's)
float4 WorldToView[3]    : register(c0);    // the game's ViewMatrix, a line for each of x, y and z
float4 ProjectionDown[4] : register(c3);    // the game's projection, read down its columns
float4 Camera            : register(c7);    // the camera's x, y and z in the world; w: the time, in seconds
float4 Look              : register(c8);    // x: a frame's seconds; y: every flake drawn out to this far; z: none past this far; w: the share of the flakes that are single crystals, 0 to 1 (the rest are clumps)
float4 Doors[32]         : register(c9);    // how shut each door is, x: 0 open to 1 shut; slot s is Doors[s - 1]
float4 SlotHalf[16]      : register(c41);   // each atlas slot's half-width in world units, 4 to a register (slot s is SlotHalf[s / 4], component s % 4): its picture's size against the others (snow-crystals.json), crystals small, clumps larger
float4 FogAtEye          : register(c57);   // THE HEIGHT FOG (height_fog.h): the ceiling and the layer at the eye (mm), the thin fog (per mm), the layer's strength
float4 FogOn             : register(c58);   // x: 1 when the fog is drawn this frame (0: no fog, and FogAtEye isn't read)

#include "heightFog.fxh"

// A number from 0 to 1 that is the same every time for the same x, and has nothing to do with the numbers beside it
float Hash(float x)
{
    return frac(sin(x * 91.3458f) * 47453.5453f);
}

// vs_main: Makes AvPx's snow fall on the card from the rain's buffer: each flake falls, spins, tumbles or flutters by the clock alone, picks its crystal from the atlas, thins out far away and stops at the roof map, a shut door and the height fog.
VS_OUTPUT vs_main(in VS_INPUT In)
{
    VS_OUTPUT Out;

    float fall   = In.Column.w - In.Column.z;
    float corner = floor(In.Drop.z);
    float rank   = frac(In.Drop.z);
    float seed   = rank * 977.0f + In.Drop.y * 131.0f;
    float t      = Camera.w;

    // Each flake's own numbers
    float hSpeed = Hash(seed + 1.0f);
    float hKind  = Hash(seed + 2.0f);
    float hSpin  = Hash(seed + 3.0f);
    float hAxis  = Hash(seed + 4.0f);
    float hTumble = Hash(seed + 5.0f);
    float hSlot  = Hash(seed + 6.0f);
    float hSize  = Hash(seed + 7.0f);
    float hPhaseA = Hash(seed + 8.0f);
    float hPhaseB = Hash(seed + 9.0f);
    float hRateA = Hash(seed + 10.0f);
    float hRateB = Hash(seed + 11.0f);

    // Dropping: its own speed, 2.5 to 4 metres a second (a unit is a millimetre), down the lowest 12 metres of its column
    float speed = 2500.0f + hSpeed * 1500.0f;
    float band  = min(fall, 12000.0f);
    float along01 = frac(t * speed / max(band, 1.0f) + In.Drop.y);
    float down  = (fall - band) + along01 * band;
    float crystal = step(Hash(seed + 12.0f), Look.w);   // a crystal, or a clump (the share is the launch word's)

    // Its place now: down its column (the rain's slant, so it stops where the roof map says), and what its kind adds
    float3 at = float3(In.Column.x + In.Drop.w * down, In.Column.z + down, In.Column.y + In.Door.z * down);
    float flipper = step(hKind, 0.33f);                         // a third tumble
    float dancer  = step(0.33f, hKind) - step(0.66f, hKind);    // another third flutter
    float turn = In.Drop.y * 6.2831853f;

    // Everyone sways a little (a few centimetres); the dancers a lot: a figure of eight (x and z at 2 to 1) or a zig-zag, at rates and phases of their own
    float rateA = 0.8f + hRateA * 1.4f;
    float rateB = 0.4f + hRateB * 0.9f;
    float sway = 40.0f + dancer * 330.0f;
    at.x += sway * sin(t * rateA + hPhaseA * 6.2831853f);
    at.z += sway * sin(t * rateB * (1.0f + dancer) + hPhaseB * 6.2831853f);

    // Now and then a short gust along the wind (the column's own slant), for the dancers: a hump a second or so long, about every 7 seconds
    // (the slant's length held to the least it is asked with: a vertex shader works both sides of "this or that" out, and a column that falls straight would
    // have its way made from 1 over the root of nothing: tests/compiled_shader_rows_test.cpp)
    float slant = In.Drop.w * In.Drop.w + In.Door.z * In.Door.z;
    float2 wind = slant > 1e-8f ? float2(In.Drop.w, In.Door.z) / sqrt(max(slant, 1e-8f)) : float2(1.0f, 0.0f);
    float gust = pow(saturate(sin(t * 0.9f + hPhaseA * 6.2831853f)), 14.0f);
    at.x += dancer * gust * 650.0f * wind.x;
    at.z += dancer * gust * 650.0f * wind.y;

    // The flake's square: its three corners are (-1,-1), (3,-1) and (-1,3), which hold the square from -1 to 1
    float first  = 1.0f - step(0.5f, corner);
    float second = step(0.5f, corner) - step(1.5f, corner);
    float third  = step(1.5f, corner);
    float2 p = float2(first * -1.0f + second * 3.0f + third * -1.0f, first * -1.0f + second * -1.0f + third * 3.0f);

    // Flipping: squash the square along the perpendicular of an axis of its own, by the cosine of the tumble
    float axisAt = hAxis * 6.2831853f;
    float2 along  = float2(cos(axisAt), sin(axisAt));
    float2 across = float2(-along.y, along.x);
    float tumble = t * (1.0f + hTumble * 2.2f) + hPhaseB * 6.2831853f;
    float squash = lerp(1.0f, cos(tumble), flipper);
    float2 q = along * dot(p, along) + across * dot(p, across) * squash;

    // Spinning, in its own plane, its own rate, either way (up to about a quarter of a turn a second)
    float spinAt = t * (hSpin - 0.5f) * 3.2f + turn;
    float2 r = float2(q.x * cos(spinAt) - q.y * sin(spinAt), q.x * sin(spinAt) + q.y * cos(spinAt));

    // its half-width in units, from the slot's own size (the atlas file says each slot's size against the others; the card is given them, a crystal about a centimetre across, a clump five times that), a little different for each flake
    float cellIndex = crystal * floor(hSlot * 48.0f) + (1.0f - crystal) * (48.0f + floor(hSlot * 15.0f));
    float group = floor(cellIndex / 4.0f);
    float part  = cellIndex - 4.0f * group;
    float4 pick = float4(step(abs(part), 0.5f), step(abs(part - 1.0f), 0.5f), step(abs(part - 2.0f), 0.5f), step(abs(part - 3.0f), 0.5f));
    float  size   = dot(SlotHalf[(int)clamp(group, 0.0f, 15.0f)], pick) * (0.85f + 0.3f * hSize);
    float3 right  = WorldToView[0].xyz;
    float3 up     = WorldToView[1].xyz;
    float3 here   = at + (right * r.x + up * r.y) * size;

    // Far away, fewer: drawn only while its rank is under the share for its distance, as the rain's drops are; and not below a shut door it is over
    float slot   = clamp(floor(In.Door.y + 0.5f), 0.0f, 32.0f);
    int   index  = (int)clamp(slot - 1.0f, 0.0f, 31.0f);
    float shut   = slot > 0.5f ? Doors[index].x : 0.0f;
    float hidden = (shut >= 0.5f && at.y > In.Door.x) ? 1.0f : 0.0f;

    float distance = length(at - Camera.xyz);
    float share = saturate((Look.z - distance) / max(Look.z - Look.y, 1.0f));
    float drawn = (rank < share && fall > 0.0f && hidden < 0.5f) ? 1.0f : 0.0f;

    float4 world = float4(here, 1.0f);
    float3 view  = float3(dot(world, WorldToView[0]), dot(world, WorldToView[1]), dot(world, WorldToView[2]));
    float4 onList = float4(view.x, -view.y, view.z, 1.0f);
    float4 projected = float4(dot(onList, ProjectionDown[0]), dot(onList, ProjectionDown[1]), dot(onList, ProjectionDown[2]), dot(onList, ProjectionDown[3]));

    // A flake not drawn: all three corners at one place, a triangle of no size
    Out.Position = drawn > 0.5f ? projected : float4(0.0f, 0.0f, 0.0f, 1.0f);

    // A tumbling flake catches a little more light face-on than edge-on
    float light = lerp(1.0f, 0.65f + 0.35f * abs(cos(tumble)), flipper);
    // born and landing softly: faded in over the first of its fall in the band, out over the last of it
    float fade = saturate(along01 / 0.06f) * saturate((1.0f - along01) / 0.03f);
    // and gone before it is at the lens: a flake within a hand's width of the camera would fill the screen, so it fades out between 1 metre and 30 centimetres from it
    float nearFade = saturate((distance - 300.0f) / 700.0f);
    // and into the height fog by as much of it as lies between the eye and the flake, as the fog's pass lays it over what is behind (floodSnowFog.psh)
    float fogKeeps = FogOn.x > 0.5f ? exp(-HeightFogAmount(Camera.xyz, here, FogAtEye.x, FogAtEye.y, FogAtEye.z, FogAtEye.w)) : 1.0f;
    Out.Diffuse  = float4(light, light, light, 0.95f * saturate(share * 2.0f) * fade * nearFade * fogKeeps);
    Out.Specular = float4(0.0f, 0.0f, 0.0f, 0.0f);
    Out.Texture  = p;
    // The atlas: slots 0 to 47 are single crystals, 48 to 62 are clumps (63 is empty); each flake is a crystal or a clump by the share, then any slot of that kind
    Out.Cell = float2(cellIndex - 8.0f * floor(cellIndex / 8.0f), floor(cellIndex / 8.0f));

    return Out;
}
