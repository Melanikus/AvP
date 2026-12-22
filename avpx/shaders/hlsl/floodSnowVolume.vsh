// floodSnowVolume.vsh: the sky's shadow volumes, only placed (snow_cover.h). Written 2026-12-22 for the AvP port (the rain and snow proof of concept).
// Each level polygon that can keep the sky off the ground below it is pushed straight down as a closed prism (built once at load). The prisms are drawn with no
// colour and no depth written, only counted on the card where they lie behind the snow's own depth (the stencil), so every pixel of the snow under one is marked
// and the snow is then drawn only where none is. Here a corner is only placed on the screen, as the ground's own vertex shader places its corners, with the same
// pull toward the eye, so a prism's face and the snow it covers are compared at the same depth.

struct VS_INPUT
{
    float3 Position : POSITION;    // a corner of a prism, world x, y, z (mm; y grows down)
    float4 Tex0     : TEXCOORD0;   // not used
    float2 Down     : TEXCOORD1;   // not used
};

struct VS_OUTPUT
{
    float4 Position : POSITION;
};

float4 WorldToView[3]    : register(c0);
float4 ProjectionDown[4] : register(c3);
float4 Camera            : register(c7);    // the eye's x, y and z in the world

VS_OUTPUT vs_main(in VS_INPUT In)
{
    VS_OUTPUT Out;

    float4 world = float4(In.Position + (Camera.xyz - In.Position) * 0.001f, 1.0f);   // floodSnowGround.vsh's pull toward the eye (a thousandth of the distance)
    float3 view  = float3(dot(world, WorldToView[0]), dot(world, WorldToView[1]), dot(world, WorldToView[2]));
    float4 onList = float4(view.x, -view.y, view.z, 1.0f);

    Out.Position = float4(dot(onList, ProjectionDown[0]), dot(onList, ProjectionDown[1]), dot(onList, ProjectionDown[2]), dot(onList, ProjectionDown[3]));
    return Out;
}
