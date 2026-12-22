// floodSnowDrape.vsh: the snow curling over a roof's edge (a cornice). Written 2026-12-22 for the AvP port (the rain and snow proof of concept).
// The corners are a fixed unit profile along each lip (flood_snow_view.h BuildSnowDrapes): over the lip, out, down and curling back under. Here the
// snow's depth on the high cell is read from the map's picture (red, 0 to 600 mm; green, open to the sky), and the profile is scaled by it: it stands
// as high as the snow is deep, and reaches out by about seven tenths of that, more or less along the lip by a noise, so the edge waves. So the drape
// grows with the snow on the roof and nothing is remade. The snow's own pixel shader (floodSnowSnow.psh) colours it.

struct VS_INPUT
{
    float3 Position : POSITION;    // on the lip's line, at the lip's height (or back on the roof, for the profile's first point)
    float4 Tex0     : TEXCOORD0;   // x: how high on the profile (in shares of the depth); y: how far out (in shares of the overhang); zw: the high cell in the picture
    float2 Down     : TEXCOORD1;   // the way out over the lip, a unit vector in x and z
};

struct VS_OUTPUT
{
    float4 Position : POSITION;
    float4 Tex0     : TEXCOORD0;   // world x and z in metres (the pixel shader's grain); the high cell in the picture
    float4 World    : TEXCOORD1;   // world x, y, z; the distance from the eye
    float2 Down     : TEXCOORD2;
};

float4 WorldToView[3]    : register(c0);
float4 ProjectionDown[4] : register(c3);
float4 Camera            : register(c7);    // the eye's x, y and z in the world; w: the time, in seconds
sampler2D Map            : register(s0);    // the map's picture (the vertex shader's first sampler)

float hash(float2 p)
{
    return frac(sin(dot(p, float2(127.1f, 311.7f))) * 43758.5453f);
}

float valueNoise(float2 p)
{
    float2 i = floor(p);
    float2 f = frac(p);
    f = f * f * (3.0f - 2.0f * f);
    return lerp(lerp(hash(i), hash(i + float2(1.0f, 0.0f)), f.x), lerp(hash(i + float2(0.0f, 1.0f)), hash(i + float2(1.0f, 1.0f)), f.x), f.y);
}

VS_OUTPUT vs_main(in VS_INPUT In)
{
    VS_OUTPUT Out;

    float4 map = tex2Dlod(Map, float4(In.Tex0.zw, 0.0f, 0.0f));
    float depth = map.r * 600.0f * saturate(map.g * 2.0f);   // red is 0 to 600 mm (flood_snow_draw.cpp kSnowPictureTop)
    float wave = 0.7f + 0.6f * valueNoise(In.Position.xz / 800.0f);   // the overhang, more or less along the lip
    float overhang = depth * 0.7f * wave;

    float3 place = In.Position;
    place.xz += In.Down * (In.Tex0.y * overhang);
    place.y -= In.Tex0.x * depth;   // above is less y

    float4 world = float4(place, 1.0f);
    float3 view  = float3(dot(world, WorldToView[0]), dot(world, WorldToView[1]), dot(world, WorldToView[2]));
    float4 onList = float4(view.x, -view.y, view.z, 1.0f);

    Out.Position = float4(dot(onList, ProjectionDown[0]), dot(onList, ProjectionDown[1]), dot(onList, ProjectionDown[2]), dot(onList, ProjectionDown[3]));
    Out.Tex0  = float4(place.x * 0.001f, place.z * 0.001f, In.Tex0.zw);
    Out.World = float4(place, length(place - Camera.xyz));
    Out.Down  = In.Down;

    return Out;
}
