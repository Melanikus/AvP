// snowStream.fxh: THE DUSTY STREAM'S FALL, in one place. Written 2026-12-22 for the AvP port (the rain and snow proof of concept).
//
// The stream is drawn one of two ways (snow_stream.h AvPxSnowStreamLook): specks (floodSnowStream.vsh) or a curtain of dust (floodSnowCurtain.vsh). Both
// include this, so both fall from the same lip, as thick as the same flow, down the same path, and land on the same snow: what differs is only the look.
//   - the lip's FLOW: the snow the card shed over the lip in its last step (snowCardShed.psh), as a share of the flow at which the stream is whole;
//   - WHERE IT LANDS: the snow's drawn top at the foot, the ground's own lift there (snowPools.fxh GroundLift, the one the ground's corners are lifted by),
//     from the card's depth read at the foot's own place on its own ground, the way the ground reads it (ReadCardDepthOnGround), so the stream lands on the
//     top that is drawn;
//   - THE FALL: from rest at the lip (the drop goes as the time squared), drifting out over the drop, to that top at the end of the fall's time.

#ifndef SNOW_STREAM_FXH
#define SNOW_STREAM_FXH

#include "snowPools.fxh"   // the pools, mounds, shoulder, gate and lift: the ground's own (keep the stream and the ground reading the same file)

// Whether a place in a picture lies inside it (a place from outside the picture, from a hostile level's list, reads as nothing: Tao 3)
float InPicture(float2 uv)
{
    return (uv.x >= 0.0f && uv.y >= 0.0f && uv.x <= 1.0f && uv.y <= 1.0f) ? 1.0f : 0.0f;
}

// The lip's flow as a share of the whole stream's, 0 to 1: the shed (mm a second) read at the lip's high cell (cells: its place in the card's pictures),
// over wholeFlow (mm a second)
float StreamWhole(sampler2D shed, float2 cells, float wholeFlow)
{
    float flow = InPicture(cells) > 0.5f ? max(0.0f, tex2Dlod(shed, float4(cells, 0.0f, 0.0f)).r) : 0.0f;
    return saturate(flow / max(wholeFlow, 0.001f));
}

// The y of the snow's drawn top at a foot (world x and z, mm; above is less y): the ground's y there (footY), less how far the ground's corners lie over
// their floor (liftOffFloor) and the ground's own lift, from the card's depth (depthRead) read at the foot on the foot's own ground (cells: the card's cells
// picture; groundRead.x 1 when it is there and the map's size, groundRead.z the map's cell in mm; the foot is taken as flat). mapPlace: the map's low corner (x, z) and one over
// its size along each (mm); mapSize: the card's pictures' texels across and along, and one over each; footV, footHold: the foot's distance to the cut's
// outline (mm) and its hold (0 to 1), as a ground corner's; reach: the widest a piece of the cut is (mm, floodSnowGround.vsh's gate: the same)
float StreamLandY(sampler2D depthRead, sampler2D cells, float4 groundRead, float2 foot, float4 mapPlace, float4 mapSize, float footY, float liftOffFloor, float footV,
                  float footHold, float reach)
{
    float2 footUv = (foot - mapPlace.xy) * mapPlace.zw;
    float depth = InPicture(footUv) > 0.5f ? max(0.0f, ReadCardDepthOnGround(depthRead, cells, footUv, mapSize, footY, float2(0.0f, 0.0f), groundRead.z, groundRead.x)) : 0.0f;
    float2 noiseSlope;
    float noise = spotNoiseAndSlope(foot, noiseSlope);
    float hold = saturate(footHold);
    float gate = PoolGate(depth, noise, noiseSlope, hold, reach);
    float lift = GroundLift(depth, noise, hold, footV, gate, foot);   // the ground's own top there (snowPools.fxh), not a copy
    return footY - liftOffFloor - lift;
}

// How far the fall drops from a start at startY to landY (mm; never up)
float StreamDrop(float startY, float landY)
{
    return max(landY - startY, 0.0f);
}

// Where the fall is at t (0 at the lip, 1 at the foot): from rest at start, drifting out by drift (mm, x and z) in the whole fall, down to landY
float3 StreamFallPlace(float3 start, float2 drift, float landY, float t)
{
    float drop = StreamDrop(start.y, landY);
    return float3(start.x + drift.x * t, start.y + drop * t * t, start.z + drift.y * t);
}

// A place in the world on the screen, as the game's own shaders place it: the view's three lines, y turned over, then the projection read down its columns
float4 StreamOnScreen(float3 place, float4 worldToView[3], float4 projectionDown[4])
{
    float4 world = float4(place, 1.0f);
    float3 view = float3(dot(world, worldToView[0]), dot(world, worldToView[1]), dot(world, worldToView[2]));
    float4 onList = float4(view.x, -view.y, view.z, 1.0f);
    return float4(dot(onList, projectionDown[0]), dot(onList, projectionDown[1]), dot(onList, projectionDown[2]), dot(onList, projectionDown[3]));
}

#endif
