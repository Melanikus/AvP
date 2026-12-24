// floodSnowWater.vsh: the flood lying on the ground, where it is and how high. Written 2026-12-22 for the AvP port (the rain and snow proof of concept).
// The corners are the same ground the snow lies on, made once (flood_snow_view.h BuildSnowGround), a little over the level's own floors. The map's
// picture (flood_snow_draw.cpp WriteSnowMap) holds the water's depth in its alpha (0 to 500 mm) and whether the cell is open in its green; it is read
// floodSnowWater.vsh: the flood lying on the ground, where it is and how high.
// The corners are the same ground the snow lies on, made once (avpx/game/weather-water/flood_snow_view.h BuildSnowGround), a little over the level's own floors. The map's
// picture (avpx/renderer/shared/flood_snow_draw.cpp WriteSnowMap) holds the water's depth in its alpha (0 to 500 mm) and whether the cell is open in its green; it is read
// here bilinearly at each corner, and the corner is lifted to the water's surface: the ground plus that depth. Two floors that meet at a corner read
// the same depth there, so the water's surface has no step between them. The rest goes on to the pixel shader as it came.
// The one picture read is at the corner's place in the map, which the game gives (0 to 1); this file does not hold it, the sampler's own
// addressing does. No division.

// What the game gives for each corner.
struct VS_INPUT
{
    float3 Position : POSITION;    // world x, y, z (y grows down), on the floor
    float4 Tex0     : TEXCOORD0;   // u, v: not read (the ground's corner carries its hold in u); the place in the map's picture, 0 to 1
    float2 Down     : TEXCOORD1;   // the floor's change of y over a metre, along x and along z
};

// What goes on to the pixel shader.
struct VS_OUTPUT
{
    float4 Position : POSITION;
    float4 Tex0     : TEXCOORD0;   // u and v in metres of world (from the position); the place in the picture
    float4 World    : TEXCOORD1;   // world x, y, z (lifted); the distance from the eye
    float2 Down     : TEXCOORD2;
};

float4 WorldToView[3]    : register(c0);    // the game's ViewMatrix, a line for each of x, y and z
float4 ProjectionDown[4] : register(c3);    // the game's projection, read down its columns
float4 Camera            : register(c7);    // the eye's x, y and z in the world; w: the time, in seconds
sampler2D Map            : register(s0);    // the map's picture (the vertex shader's first sampler)

// vs_main: lifts one corner of the ground to the water's surface (the water's depth, 0 to 500 mm, on open cells only), places it on the screen,
// and hands on the world place (lifted) with its distance from the eye.
VS_OUTPUT vs_main(in VS_INPUT In)
{
    VS_OUTPUT Out;

    float4 map = tex2Dlod(Map, float4(In.Tex0.zw, 0.0f, 0.0f));
    float lift = map.a * 500.0f * saturate(map.g * 2.0f);   // the water's depth (mm), on open cells only

    float3 place = float3(In.Position.x, In.Position.y - lift, In.Position.z);   // above is less y
    float4 world = float4(place, 1.0f);
    float3 view  = float3(dot(world, WorldToView[0]), dot(world, WorldToView[1]), dot(world, WorldToView[2]));
    float4 onList = float4(view.x, -view.y, view.z, 1.0f);

    Out.Position = float4(dot(onList, ProjectionDown[0]), dot(onList, ProjectionDown[1]), dot(onList, ProjectionDown[2]), dot(onList, ProjectionDown[3]));
    Out.Tex0  = float4(In.Position.xz * 0.001f, In.Tex0.zw);   // the world in metres (the ground's corner carries its snow's hold in u), the place in the picture
    Out.World = float4(place, length(place - Camera.xyz));
    Out.Down  = In.Down;

    return Out;
}
