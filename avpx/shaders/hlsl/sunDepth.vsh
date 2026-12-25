// sunDepth.vsh: the sun's shadow picture, the vertex half: where each corner of the level's fixed walls falls as the sun sees it. Without it the sun's
// shadow picture could not be drawn. The pixel half is sunDepth.psh.
// See avpx/game/weather-water/sun_light.h for what the picture is and why the sun has one.
//
// The sun's rays run side by side, so nothing here shrinks with distance: a corner's place on the picture is three plain sums, and the
// fourth number Direct3D divides by stays 1.
// Written 2026-12-05 for the AvP port.
struct VS_INPUT
{
    float3 Position : POSITION;     // in the world: the level's fixed buffer (avpx/renderer/shared/static_level.h, StaticVertex)
    float2 Texture  : TEXCOORD0;    // where on its texture this corner is, for the holes in it (sunDepth.psh)
};

// What goes on from this vertex shader to the pixel shader.
struct VS_OUTPUT
{
    float4 Position : POSITION;
    float2 Texture  : TEXCOORD1;
    float  Along    : TEXCOORD0;    // how far along the sun's rays this corner is, from 0 at the level's near end to 1 at its far end
};

// These go straight into these registers: see SunLight_Draw in avpx/game/weather-water/sun_light.cpp.
float4 SunView[3] : register(c0);   // SunSums::SunView's three lines: across, up, and along the rays from 0 to 1


// Name: The sun's shadow picture, vertex shader
// Type: Vertex shader
// Desc: Puts a corner of the level where the sun sees it

// vs_main: Vertex half of the sun's shadow picture: places each corner of the level's fixed walls where the sun sees it (across, up, along the rays).
VS_OUTPUT vs_main(in VS_INPUT In)
{
    VS_OUTPUT Out;

    float4 world = float4(In.Position, 1.0f);
    float  along = dot(world, SunView[2]);

    Out.Position = float4(dot(world, SunView[0]), dot(world, SunView[1]), along, 1.0f);
    Out.Along    = along;
    Out.Texture  = In.Texture;

    return Out;
}
