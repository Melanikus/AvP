// floodSnow.vsh: the flood, the snow and the bridge strips of the rain and snow proof of concept, in the world. Written 2026-12-22 for the AvP port.
// See flood_snow_draw.cpp (the draw) and flood_snow_view.h (the corners). Every corner is a place in the world: the flood and the snow are grids over a
// floodSnow.vsh: the vertex half for the bridge strips of the rain and snow (the other drawings of the flood and the snow have their own
// vertex shaders). See avpx/renderer/shared/flood_snow_draw.cpp (the draw) and avpx/game/weather-water/flood_snow_view.h (the corners). Every corner is a place in the world: the flood and the snow are grids over a
// module's cells, a strip is an upright quad; this puts each where the view and the projection say, as rain.vsh does, and hands the pixel shader what it needs:
// where the corner is in the world, how deep the water or snow is there, which way is downhill, and how far it is from the eye.
// Nothing here comes from outside the game: no division, no index, no picture read.

// What the game gives for each corner.
struct VS_INPUT
{
    float3 Position : POSITION;    // world x, y, z (y grows down)
    float4 Tex0     : TEXCOORD0;   // u and v in metres of world (a strip: along its width and down it), the depth in mm (a strip: how much runs, 0 to 255), the layer's own number
    float2 Down     : TEXCOORD1;   // which way is downhill, and how steep: the ground's change of y over a metre, along x and along z
};

// What goes on to the pixel shader.
struct VS_OUTPUT
{
    float4 Position : POSITION;
    float4 Tex0     : TEXCOORD0;   // as it came
    float4 World    : TEXCOORD1;   // world x, y, z; the distance from the eye
    float2 Down     : TEXCOORD2;
};

float4 WorldToView[3]    : register(c0);    // the game's ViewMatrix, a line for each of x, y and z
float4 ProjectionDown[4] : register(c3);    // the game's projection, read down its columns
float4 Camera            : register(c7);    // the eye's x, y and z in the world; w: the time, in seconds

// vs_main: places one corner on the screen (view, then projection, with y turned over as the light list has it) and hands on what the pixel
// shader needs: the layer's numbers as they came, the world place with its distance from the eye, and the downhill way.
VS_OUTPUT vs_main(in VS_INPUT In)
{
    VS_OUTPUT Out;

    float4 world = float4(In.Position, 1.0f);
    float3 view  = float3(dot(world, WorldToView[0]), dot(world, WorldToView[1]), dot(world, WorldToView[2]));
    float4 onList = float4(view.x, -view.y, view.z, 1.0f);

    Out.Position = float4(dot(onList, ProjectionDown[0]), dot(onList, ProjectionDown[1]), dot(onList, ProjectionDown[2]), dot(onList, ProjectionDown[3]));
    Out.Tex0  = In.Tex0;
    Out.World = float4(In.Position, length(In.Position - Camera.xyz));
    Out.Down  = In.Down;

    return Out;
}
