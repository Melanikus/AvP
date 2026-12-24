// floodSnowBalls.vsh: the box of a stretch of the snow's balls (avpx_snow_balls.h). The box is only the place the pixel shader marches the balls' field in: its eight corners in
// the world, as the game's view and projection place them. Written 2026-12-22 for the AvP port (the proof of "several smaller balls that grow, joined in the pixel shader into
// one smooth bubbling edge").
// floodSnowBalls.vsh: the box of a stretch of the snow's balls (avpx/game/weather-water/avpx_snow_balls.h). The box is only the place the pixel
// shader marches the balls' field in: its eight corners in the world, as the game's view and projection place them. The balls are several
// smaller balls that grow, joined in the pixel shader into one smooth bubbling edge (floodSnowBalls.psh). Nothing here comes from outside the
// game: no division, no index, no picture read.

// What the game gives for each corner.

struct VS_INPUT
{
    float3 Position : POSITION;    // a corner of the box, world x, y, z (mm; y grows down)
    float4 Tex0     : TEXCOORD0;   // not used
    float2 Down     : TEXCOORD1;   // not used
};

// What goes on to floodSnowBalls.psh.
struct VS_OUTPUT
{
    float4 Position : POSITION;
    float4 World    : TEXCOORD0;   // world x, y, z of the corner (the pixel shader's ray runs from the eye through it)
};

float4 WorldToView[3]    : register(c0);    // the game's ViewMatrix, a line for each of x, y and z
float4 ProjectionDown[4] : register(c3);    // the game's projection, read down its columns

// vs_main: places one corner of the box on the screen and hands on its world place (w 0).
VS_OUTPUT vs_main(in VS_INPUT In)
{
    VS_OUTPUT Out;

    float4 world = float4(In.Position, 1.0f);
    float3 view  = float3(dot(world, WorldToView[0]), dot(world, WorldToView[1]), dot(world, WorldToView[2]));
    float4 onList = float4(view.x, -view.y, view.z, 1.0f);

    Out.Position = float4(dot(onList, ProjectionDown[0]), dot(onList, ProjectionDown[1]), dot(onList, ProjectionDown[2]), dot(onList, ProjectionDown[3]));
    Out.World = float4(In.Position, 0.0f);

    return Out;
}
