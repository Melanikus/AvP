// AvPx's snow in the world, on the card (added 2026-12-22 for the AvP port; the rain and snow proof of concept). It takes the SAME buffer as the rain (rain.vsh: every drop is a fixed slanted
// line from the level's sky, upwind of its landing, to the first surface its path crosses in the roof map, so it never falls under a roof), and draws a FLAKE where the rain
// draws a drop: one small camera-facing square, made of three corners that make a triangle big enough to hold it, with its place a little way along its column by the time
// alone. A flake falls slowly (about 1 metre a second) and sways to either side on its own rhythm; its slant is the column's, so a flake drifting in under a roof still ends
// at the roof's edge as a drop does. The pixel shader (snow.psh) draws the soft dot in it.

struct VS_INPUT
{
    float4 Column : POSITION;    // x and z where the flake starts, at the sky, upwind of its landing; the sky's y; the y it stops at (y grows down)
    float4 Drop   : TEXCOORD0;   // (its speed down: not used here); its phase, 0 to 1; its rank (0 to 1) plus which corner it is (0, 1 or 2); its drift in x for each unit it falls
    float3 Door   : TEXCOORD1;   // the shut door this flake is under, if any: x the y it stops at on that door, y its slot 1 to 32 (0: none); z: its drift in z for each unit it falls
};

struct VS_OUTPUT
{
    float4 Position : POSITION;
    float4 Diffuse  : COLOR0;
    float4 Specular : COLOR1;
    float2 Texture  : TEXCOORD0;
};

// These go straight into these registers: see AvPxRain_DrawOnCard (the same as rain.vsh's)
float4 WorldToView[3]    : register(c0);    // the game's ViewMatrix, a line for each of x, y and z
float4 ProjectionDown[4] : register(c3);    // the game's projection, read down its columns
float4 Camera            : register(c7);    // the camera's x, y and z in the world; w: the time, in seconds
float4 Look              : register(c8);    // x: a frame's seconds; y: every flake drawn out to this far; z: none past this far; w: not used here
float4 Doors[32]         : register(c9);    // how shut each door is, x: 0 open to 1 shut; slot s is Doors[s - 1]

VS_OUTPUT vs_main(in VS_INPUT In)
{
    VS_OUTPUT Out;

    float fall   = In.Column.w - In.Column.z;
    float corner = floor(In.Drop.z);
    float rank   = frac(In.Drop.z);

    // Slow: 0.8 to 1.3 metres a second (a unit is a millimetre), each flake its own
    float speed = 800.0f + rank * 500.0f;
    float down  = frac(Camera.w * speed / max(fall, 1.0f) + In.Drop.y) * fall;

    // Its place now: down its column (the rain's slant, so it stops where the roof map says), and a sway of its own to either side, a few centimetres
    float3 at = float3(In.Column.x + In.Drop.w * down, In.Column.z + down, In.Column.y + In.Door.z * down);
    float turn = In.Drop.y * 6.2831853f;
    at.x += 160.0f * sin(Camera.w * (0.7f + rank * 0.9f) + turn * 3.0f);
    at.z += 160.0f * cos(Camera.w * (0.5f + rank * 0.8f) + turn * 5.0f);

    // The flake, camera-facing: three corners of a triangle that holds a circle of radius 1 round its middle at (-1,-1), (3,-1) and (-1,3), in the view's own right and up
    float first  = 1.0f - step(0.5f, corner);
    float second = step(0.5f, corner) - step(1.5f, corner);
    float third  = step(1.5f, corner);
    float2 offset = float2(first * -1.0f + second * 3.0f + third * -1.0f, first * -1.0f + second * -1.0f + third * 3.0f);
    float  size   = 28.0f + rank * 30.0f;   // its radius in units: 3 to 6 centimetres, big enough to be seen from some way off
    float3 right  = WorldToView[0].xyz;
    float3 up     = WorldToView[1].xyz;
    float3 here   = at + (right * offset.x + up * offset.y) * size;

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
    Out.Diffuse  = float4(1.0f, 1.0f, 1.0f, 0.9f * saturate(share * 2.0f));
    Out.Specular = float4(0.0f, 0.0f, 0.0f, 0.0f);
    Out.Texture  = offset;

    return Out;
}
