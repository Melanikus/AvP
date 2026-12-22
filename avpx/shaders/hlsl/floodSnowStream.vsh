// floodSnowStream.vsh: THE DUSTY STREAM, a speck falling off a lip. Written 2026-12-22 for the AvP port (the rain and snow proof of concept).
//
// Asked for in these words, relayed: "put a little particle system on the edge (will work for water) and drip pixels to the next layer intesnifying with
// how many (pixels!) are transfered right, let's replace the huge dropping balls with a little dusty stream". Each speck is a corner of a small square
// made once (flood_snow_draw.cpp THE DUSTY STREAM, from snow_stream.h's lips); this works out, each frame, where it is:
//   - it falls from its place on the lip's edge in the lip's fall time, again and again (its phase sets when), from rest (the drop goes as the time
//     squared) and drifting a little out over the drop, to the snow's drawn top at its foot, where it ends;
//   - in each fall it is there or not by the lip's FLOW, the snow the card shed over that lip in its last step (snowCardShed.psh): with none, none falls;
//     at the full flow, every speck of the lip falls. So the stream is as thick as the snow crossing the edge, and its specks a little bigger and
//     brighter as it thickens;
//   - the snow's top at the foot is the ground's own (floodSnowGround.vsh's lift: the pools' sums of snowPools.fxh, the shoulder and the gate), read from
//     the card's depth at the lip's low cell, so a speck lands on the top that is drawn, not in it or over it.
// A speck is a square of a few pixels whatever its distance. One that is not falling, or past the farthest drawn, is put behind the eye (drawn nowhere).
// Nothing is read back: only the time moves, and the card's pictures are read here.

#include "snowPools.fxh"   // the pools and mounds, the same sums as the ground's (keep the two reading the same file)

struct VS_INPUT
{
    float4 Start : POSITION0;   // x, y, z: where the speck leaves the lip's edge (world mm, y down); w: its phase, 0 to 1 (which part of a fall it is in at time 0)
    float4 Fall  : TEXCOORD0;   // x, y: the way out over the drop (unit, flat: the world's x and z); z: the y of the ground at the foot; w: the fall's time, seconds
    float4 Cells : TEXCOORD1;   // x, y: the lip's high cell's place in the card's pictures (its flow); z, w: the low cell's (its depth), 0 to 1 each
    float4 Foot  : TEXCOORD2;   // x: the foot's distance to the cut's outline (mm, as a ground corner's v); y: its hold (0 to 1); z, w: which corner of the square (-1 or 1)
};

struct VS_OUTPUT
{
    float4 Position : POSITION;
    float4 Tex0     : TEXCOORD0;   // x, y: where in the speck's square (-1 to 1 across); z: its brightness; w: its alpha
};

float4 WorldToView[3]    : register(c0);    // the game's ViewMatrix, a line for each of x, y and z
float4 ProjectionDown[4] : register(c3);    // the game's projection, read down its columns
float4 Camera            : register(c7);    // the eye's x, y and z in the world; w: the time, in seconds
float4 Pools             : register(c12);   // x: the widest a piece of the cut is, mm (floodSnowGround.vsh's gate: the same)
float4 Stream            : register(c13);   // x: the flow (mm a second) at which a lip's stream is whole; y: a speck's size, pixels; z, w: 2 over the screen's width and height
float4 StreamMore        : register(c14);   // x: how far the ground's corners lie over their floor (kLiftOffFloor, mm); y: the farthest a speck is drawn (mm); z: how far a speck drifts out over its fall (mm); w: 1 when the card's depth is there to read
sampler2D Shed           : register(s0);    // the vertex shader's first sampler: the card's flow over each lip (AvPxSnowCard_Shed), mm a second
sampler2D DepthRead      : register(s1);    // its second: the card's snow depth, mm (AvPxSnowCard_Read)

// THE SHOULDER: floodSnowGround.vsh's (keep the two the same): 0 at the snow's end, a quarter circle, the full height 36 cm in
float shoulder(float v)
{
    float t = saturate(v / 360.0f);
    return sqrt(saturate(1.0f - (1.0f - t) * (1.0f - t)));
}

// Whether a place in a picture lies inside it (a place from outside the picture, from a hostile level's list, reads as nothing: Tao 3)
float InPicture(float2 uv)
{
    return (uv.x >= 0.0f && uv.y >= 0.0f && uv.x <= 1.0f && uv.y <= 1.0f) ? 1.0f : 0.0f;
}

VS_OUTPUT vs_main(in VS_INPUT In)
{
    VS_OUTPUT Out;

    float fallSeconds = max(In.Fall.w, 0.05f);
    float falls = Camera.w / fallSeconds + In.Start.w;   // the falls since time 0, this speck's own
    float t = frac(falls);                               // how far through this fall, 0 to 1
    float fall = floor(falls);                           // which fall

    // THE LIP'S FLOW, and whether this speck is in this fall: in each fall a speck is there when a number of its own for that fall is under the flow's share
    float flow = InPicture(In.Cells.xy) > 0.5f ? max(0.0f, tex2Dlod(Shed, float4(In.Cells.xy, 0.0f, 0.0f)).r) : 0.0f;
    float whole = saturate(flow / max(Stream.x, 0.001f));
    float there = step(hash(float2(In.Start.w * 7919.0f, fall)), whole) * step(0.0001f, whole);

    // WHERE IT LANDS: the snow's drawn top at its foot (the ground's lift there, floodSnowGround.vsh's sums)
    float2 foot = In.Start.xz + In.Fall.xy * StreamMore.z;
    float depth = (StreamMore.w > 0.5f && InPicture(In.Cells.zw) > 0.5f) ? max(0.0f, tex2Dlod(DepthRead, float4(In.Cells.zw, 0.0f, 0.0f)).r) : 0.0f;
    float2 noiseSlope;
    float noise = spotNoiseAndSlope(foot, noiseSlope);
    float hold = saturate(In.Foot.y);
    float overPool = PoolOver(depth, noise, hold);
    float lowest = max(overPool - hold * length(noiseSlope) * Pools.x, saturate(depth / 120.0f) * 1.2f - hold);
    float gate = smoothstep(kPoolLine, kPoolLine + 0.15f, lowest);
    float lift = MoundHeight(depth, PoolOver(depth, noise, 1.0f), foot) * hold * shoulder(In.Foot.x) * gate;
    float landY = In.Fall.z - StreamMore.x - lift;       // above is less y

    // THE FALL: from rest at the lip to the snow's top in the fall's time, drifting out over the drop
    float drop = max(landY - In.Start.y, 0.0f);
    float3 place = float3(In.Start.x + In.Fall.x * StreamMore.z * t, In.Start.y + drop * t * t, In.Start.z + In.Fall.y * StreamMore.z * t);

    float3 fromEye = place - Camera.xyz;
    float far = dot(fromEye, fromEye) > StreamMore.y * StreamMore.y ? 1.0f : 0.0f;

    float4 world = float4(place, 1.0f);
    float3 view = float3(dot(world, WorldToView[0]), dot(world, WorldToView[1]), dot(world, WorldToView[2]));
    float4 onList = float4(view.x, -view.y, view.z, 1.0f);
    float4 clipped = float4(dot(onList, ProjectionDown[0]), dot(onList, ProjectionDown[1]), dot(onList, ProjectionDown[2]), dot(onList, ProjectionDown[3]));

    // a square a few pixels across whatever the distance, a little bigger as the stream thickens
    float size = Stream.y * (0.75f + 0.5f * whole);
    clipped.xy += In.Foot.zw * (0.5f * size) * Stream.zw * clipped.w;

    // not falling, or too far: drawn nowhere (before the near plane)
    Out.Position = (there < 0.5f || far > 0.5f) ? float4(0.0f, 0.0f, -1.0f, 1.0f) : clipped;
    Out.Tex0 = float4(In.Foot.zw, 0.8f + 0.2f * whole, 0.35f + 0.45f * whole);
    return Out;
}
