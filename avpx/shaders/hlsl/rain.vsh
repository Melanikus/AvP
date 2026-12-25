// rain.vsh: AvPx's rain in the world, on the card: the vertex shader that makes every raindrop fall and places it. Without it AvPx's rain would
// not be drawn. AvPxRain_DrawOnCard (avpx/renderer/shared/d3d_render.cpp) draws it with the game's main pixel shader, pixel.psh, and the white
// picture (NO_TEXTURE), so a drop is the colour and see-through this gives its corners. READ FIRST: this head.
// Each drop has its own place in the world, not round the camera, up to 1000 drops per 100 square metres (avpx/game/levels/avpx_data.h).
// Nothing here comes from outside the game: the buffer and the registers are the game's own numbers; a door's slot is held to 0 to 32, and the
// register it reads to 0 to 31; every division is held off 0 by a max.
// Written 2026-11-30 for the AvP port.
//
// Every drop of every raining room lives in one buffer, made once at the level's start: a drop is a fixed slanted line in the world, from where it
// starts at the level's sky, upwind of its landing, to the y it stops at, the first surface its path crosses (the room's roof map, avpx/game/weather-water/avpx_rain_roofs.h), so it
// never falls under a roof. This moves it down its column by the time alone, and draws it as the game's own rain is drawn (D3D_DrawParticle_Rain):
// three corners, its place a frame ago and two corners 20 units either side of its place now, white, seen through. Far from the camera the
// rain thins out by each drop's rank and fades, so it never ends at a line.

// What the game gives for each corner of a drop (three corners a drop, all in the one buffer made at the level's start).
struct VS_INPUT
{
    float4 Column : POSITION;    // x and z where the drop starts, at the sky, upwind of its landing; the sky's y; the y it stops at (y grows down)
    float4 Drop   : TEXCOORD0;   // its speed down, in world units a second; its phase, 0 to 1; its rank (0 to 1) plus which corner it is (0, 1
                                 // or 2); its drift in x for each unit it falls (its room's wind, or stock's)
    float3 Door   : TEXCOORD1;   // the shut door this drop is under, if any: x the y it stops at on that door, y its slot 1 to 32 (0: none);
                                 // z: its drift in z for each unit it falls (wind per room; Drop.w is its drift in x)
};

// What goes on to pixel.psh: the corner's place on the screen, its colour (white, and how see-through), no shine and no picture place.
struct VS_OUTPUT
{
    float4 Position : POSITION;
    float4 Diffuse  : COLOR0;
    float4 Specular : COLOR1;
    float2 Texture  : TEXCOORD0;
};

// These go straight into these registers: see AvPxRain_DrawOnCard
float4 WorldToView[3]    : register(c0);    // the game's ViewMatrix, a line for each of x, y and z
float4 ProjectionDown[4] : register(c3);    // the game's projection, read down its columns
float4 Camera            : register(c7);    // the camera's x, y and z in the world; w: the time, in seconds
float4 Look              : register(c8);    // x: a frame's seconds (the streak's length); y: every drop drawn out to this far; z: none past this
                                            // far; w: the streak's see-through, 0 to 1
float4 Doors[32]         : register(c9);    // how shut each door is, x: 0 open to 1 shut (avpx_rain_doors.cpp AvPxRainDoors_Fill); slot s is Doors[s - 1]

// vs_main: moves one corner of one drop down its slanted line by the time alone, makes the streak face the camera, leaves out a drop that is
// far (by its rank), under a shut door or not made, and places the corner on the screen.
VS_OUTPUT vs_main(in VS_INPUT In)
{
    VS_OUTPUT Out;

    float fall  = In.Column.w - In.Column.z;                // more than 0 for a drop that was made
    float speed = max(In.Drop.x, 1.0f);
    float down  = frac(Camera.w * speed / max(fall, 1.0f) + In.Drop.y) * fall;
    float corner = floor(In.Drop.z);
    float rank   = frac(In.Drop.z);

    // Its place now: down its column, drifting in x by its slant
    float3 at = float3(In.Column.x + In.Drop.w * down, In.Column.z + down, In.Column.y + In.Door.z * down);   // drifting in x and z

    // The streak, as the game's: corner 0 its place a frame ago (up its slant), corners 1 and 2 20 units either side of its place in z
    float back = min(speed * Look.x, down);
    float first = 1.0f - step(0.5f, corner);
    float second = step(0.5f, corner) - step(1.5f, corner);
    float third = step(1.5f, corner);
    // DROPS FACING YOU (2026-11-30): the streak's width is across both its fall line and the line to the camera, so it is never seen
    // edge-on (stock's was always along world z: edge-on looking north or south). Looking straight along the fall line it is world z, as stock's.
    // No ?: here: HLSL works out both sides, so the length is held above 0 before dividing and the two are blended
    float3 fallLine = normalize(float3(In.Drop.w, 1.0f, In.Door.z));
    float3 toCamera = Camera.xyz - at;
    float3 across   = cross(fallLine, toCamera);
    float  acrossLength = length(across);
    float  useAcross = step(0.001f * length(toCamera) + 0.0001f, acrossLength);
    float3 side = lerp(float3(0.0f, 0.0f, 1.0f), across / max(acrossLength, 0.0001f), useAcross);
    float3 here = at + first * float3(-In.Drop.w * back, -back, -In.Door.z * back) + (second - third) * side * 20.0f;

    // Far away, fewer: a drop is drawn only while its rank is under the share for its distance, every one out to Look.y and none past Look.z.
    // Each of its three corners works this out from the same place, so a drop is drawn whole or not at all
    // THE MORPH DOOR (2026-11-30). Under a door at least half shut, a drop isn't drawn below the shut door: the rain ends on the door. Its fall never changes, so no drop
    // jumps when the door moves. HLSL works out both sides of ?:, so the index is clamped alone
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

    // A drop not drawn: all three corners at one place, a triangle of no size, which the card draws nothing of
    Out.Position = drawn > 0.5f ? projected : float4(0.0f, 0.0f, 0.0f, 1.0f);
    Out.Diffuse  = float4(1.0f, 1.0f, 1.0f, Look.w * share);
    Out.Specular = float4(0.0f, 0.0f, 0.0f, 0.0f);
    Out.Texture  = float2(0.0f, 0.0f);

    return Out;
}
