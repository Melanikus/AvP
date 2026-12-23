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
//   - the snow's top at the foot is the ground's own (snowPools.fxh GroundLift, the one the ground's corners are lifted by), from the card's depth
//     read at the foot's own place on its own ground, the way the ground reads it (ReadCardDepthOnGround), so a speck lands on the top that is drawn,
//     not in it or over it.
// The flow, the landing and the fall are snowStream.fxh's, the same the curtain falls by (floodSnowCurtain.vsh).
// A speck is a square of a few pixels whatever its distance. One that is not falling, or past the farthest drawn, is put behind the eye (drawn nowhere).
// Nothing is read back: only the time moves, and the card's pictures are read here.

#include "snowStream.fxh"   // the flow, the landing and the fall: the curtain's too (and through it snowPools.fxh, the ground's own lift)

struct VS_INPUT
{
    float4 Start : POSITION0;   // x, y, z: where the speck leaves the lip's edge (world mm, y down); w: its phase, 0 to 1 (which part of a fall it is in at time 0)
    float4 Fall  : TEXCOORD0;   // x, y: how far it drifts out over the drop in its fall, mm (the way out times its lip's drift, flat: x and z); z: the y of the ground at the foot; w: the fall's time, seconds
    float2 Cells : TEXCOORD1;   // the lip's high cell's place in the card's pictures (its flow), 0 to 1 each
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
float4 StreamMore        : register(c14);   // x: how far the ground's corners lie over their floor (kLiftOffFloor, mm); y: the farthest a speck is drawn (mm); z, w: unused (each lip's own drift is in Fall.xy)
sampler2D Shed           : register(s0);    // the vertex shader's first sampler: the card's flow over each lip (AvPxSnowCard_Shed), mm a second
sampler2D DepthRead      : register(s1);    // its second: the card's snow depth, mm (AvPxSnowCard_Read)
sampler2D Cells          : register(s2);    // its third: the cells' picture the card was sent (AvPxSnowCard_Cells): r open, g share, b hold, a each cell's ground y
float4 GroundRead        : register(c17);   // x: 1 when Cells is there and the map's size (the card's depth is then read on the foot's own ground); z: the map's cell, mm
float4 MapPlace          : register(c15);   // where the map lies: its low corner's world x and z, and one over its size along each (mm)
float4 MapSize           : register(c16);   // the card's pictures' texels across and along (the map's cells), and one over each

VS_OUTPUT vs_main(in VS_INPUT In)
{
    VS_OUTPUT Out;

    float fallSeconds = max(In.Fall.w, 0.05f);
    float falls = Camera.w / fallSeconds + In.Start.w;   // the falls since time 0, this speck's own
    float t = frac(falls);                               // how far through this fall, 0 to 1
    float fall = floor(falls);                           // which fall

    // THE LIP'S FLOW, and whether this speck is in this fall: in each fall a speck is there when a number of its own for that fall is under the flow's share
    float whole = StreamWhole(Shed, In.Cells.xy, Stream.x);
    // (the fall's number kept under 1024 for the hash: it grows without end, and a sine of a number in the hundred thousands has few digits left)
    float there = step(hash(float2(In.Start.w * 7919.0f, frac(fall / 1024.0f) * 1024.0f)), whole) * step(0.0001f, whole);

    // WHERE IT LANDS: the snow's drawn top at its foot (the ground's own lift there, snowPools.fxh, from the depth read where the ground reads it)
    float2 foot = In.Start.xz + In.Fall.xy;
    float landY = StreamLandY(DepthRead, Cells, GroundRead, foot, MapPlace, MapSize, In.Fall.z, StreamMore.x, In.Foot.x, In.Foot.y, Pools.x);

    // THE FALL: from rest at the lip to the snow's top in the fall's time, drifting out over the drop
    float3 place = StreamFallPlace(In.Start.xyz, In.Fall.xy, landY, t);

    float3 fromEye = place - Camera.xyz;
    float far = dot(fromEye, fromEye) > StreamMore.y * StreamMore.y ? 1.0f : 0.0f;

    float4 clipped = StreamOnScreen(place, WorldToView, ProjectionDown);

    // a square a few pixels across whatever the distance, a little bigger as the stream thickens
    float size = Stream.y * (0.75f + 0.5f * whole);
    clipped.xy += In.Foot.zw * (0.5f * size) * Stream.zw * clipped.w;

    // not falling, or too far: drawn nowhere (before the near plane)
    Out.Position = (there < 0.5f || far > 0.5f) ? float4(0.0f, 0.0f, -1.0f, 1.0f) : clipped;
    Out.Tex0 = float4(In.Foot.zw, 0.8f + 0.2f * whole, 0.35f + 0.45f * whole);
    return Out;
}
