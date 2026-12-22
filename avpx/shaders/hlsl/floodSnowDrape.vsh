// floodSnowDrape.vsh: the snow over a roof's or a ledge's edge. Written 2026-12-22 for the AvP port (the rain and snow proof of concept).
// The corners are a fixed unit profile along each lip (flood_snow_view.h BuildSnowDrapes): back on the roof, over the lip, a small nose, and down
// the face under it (or curling under, where nothing stands there). Here the snow is read from the map's picture (red, 0 to 600 mm; green, open to
// the sky) and the profile is sized by it:
//   - its top (the points at and behind the lip) stands at the GROUND's own snow top there, worked out with the ground's own sums
//     (floodSnowGround.vsh, keep the two the same), so the drape goes on from the ground's snow and never stands over it as a sheet;
//   - the nose and the hang are sized by the roof's snow just behind the lip: the nose reaches out about four tenths of that mound (at most 25 cm),
//     and the hang goes a little way down the face (at most 30 cm, ragged along the lip), never past the face's own height.
// So it grows with the snow on the roof and nothing is remade. The snow's own pixel shader (floodSnowSnow.psh) colours it, from the roof's place in
// the picture, so it has the roof's spots and light.

struct VS_INPUT
{
    float3 Position : POSITION;    // on the lip's line, at the lip's height (or back on the roof, for the profile's first point)
    float4 Tex0     : TEXCOORD0;   // x: how high (shares of the mound); y: how far out (shares of the nose's reach); z: how far down the face may go, mm
    float2 Down     : TEXCOORD1;   // the way out over the lip, a unit vector in x and z
};

struct VS_OUTPUT
{
    float4 Position : POSITION;
    float4 Tex0     : TEXCOORD0;   // world x and z in metres (the pixel shader's grain); the roof's place in the picture, just behind the lip
    float4 World    : TEXCOORD1;   // world x, y, z; the distance from the eye
    float2 Down     : TEXCOORD2;
};

float4 WorldToView[3]    : register(c0);
float4 ProjectionDown[4] : register(c3);
float4 Camera            : register(c7);    // the eye's x, y and z in the world; w: the time, in seconds
float4 MapPlace          : register(c8);    // the map's low corner in world x, z (mm); 1 over its width along x and along z (mm)
float4 MapSize           : register(c9);    // the picture's texels across and along; 1 over each
sampler2D Map            : register(s0);    // the map's picture (the vertex shader's first sampler)

// THE SNOW'S SPOTS AND MOUNDS: the same noise and sums as floodSnowGround.vsh and floodSnowSnow.psh (keep the three the same)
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

float spotNoise(float2 xz)
{
    float n = 0.55f * valueNoise(xz / 3000.0f) + 0.30f * valueNoise(xz / 1200.0f + float2(17.3f, 5.1f)) + 0.15f * valueNoise(xz / 500.0f + float2(3.7f, 11.9f));
    return saturate((n - 0.2f) / 0.6f);
}

float moundHeight(float depth, float noise, float2 xz)
{
    float over = saturate(depth / 120.0f) * 1.2f - noise;
    float heap = lerp(1.0f, 0.5f + valueNoise(xz / 2600.0f + float2(31.7f, 8.3f)), saturate(depth / 250.0f));   // deep snow in uneven heaps, a few metres across
    return (depth + 1.4f * depth / (1.0f + depth / 150.0f)) * heap * smoothstep(0.0f, 0.4f, over);
}

// the map's picture at uv, blended from its four nearest texels by hand (floodSnowGround.vsh's readMap: a card's vertex reads are often nearest-texel only)
float4 readMap(float2 uv)
{
    float2 t = uv * MapSize.xy - 0.5f;
    float2 f = frac(t);
    float2 low = (t - f + 0.5f) * MapSize.zw;
    float4 a = tex2Dlod(Map, float4(low, 0.0f, 0.0f));
    float4 b = tex2Dlod(Map, float4(low + float2(MapSize.z, 0.0f), 0.0f, 0.0f));
    float4 c = tex2Dlod(Map, float4(low + float2(0.0f, MapSize.w), 0.0f, 0.0f));
    float4 d = tex2Dlod(Map, float4(low + MapSize.zw, 0.0f, 0.0f));
    return lerp(lerp(a, b, f.x), lerp(c, d, f.x), f.y);
}

// the ground snow's lift at a place, as floodSnowGround.vsh works it out (a place in the world, read in the map's picture)
float groundLift(float2 xz, out float2 uv)
{
    uv = (xz - MapPlace.xy) * MapPlace.zw;
    float4 map = readMap(uv);
    return moundHeight(map.r * 600.0f, spotNoise(xz), xz) * saturate(map.g * 2.0f);
}

VS_OUTPUT vs_main(in VS_INPUT In)
{
    VS_OUTPUT Out;

    // the top: the ground's own snow at this point of the lip's line (for the first point, back on the roof, at that point)
    float2 here;
    float top = groundLift(In.Position.xz, here);

    // the roof's snow 30 cm behind the lip, for the nose and the hang (and the pixel shader's colour, from that place)
    float2 roof;
    float roofMound = groundLift(In.Position.xz - In.Down * 300.0f, roof);

    // the hang down the face: short (six tenths of the roof's mound, at most 30 cm) and ragged, longer and shorter along the lip by a noise, so it is
    // no flat even bar; never past the face's own height
    float ragged = 0.45f + 0.55f * valueNoise(In.Position.xz / 600.0f + float2(7.1f, 2.3f));
    float hang = min(roofMound * 0.6f, 300.0f) * ragged;

    float reach = min(roofMound * 0.4f, 250.0f);
    float out1 = In.Tex0.y > 0.001f ? In.Tex0.y * reach + 8.0f : 0.0f;   // 8 mm off the face, so the hang never sinks into it
    float up = In.Tex0.x >= 0.0f ? In.Tex0.x * top : max(In.Tex0.x * hang, -In.Tex0.z);

    float3 place = In.Position;
    place.xz += In.Down * out1;
    place.y -= up;   // above is less y

    float4 world = float4(place, 1.0f);
    float3 view  = float3(dot(world, WorldToView[0]), dot(world, WorldToView[1]), dot(world, WorldToView[2]));
    float4 onList = float4(view.x, -view.y, view.z, 1.0f);

    Out.Position = float4(dot(onList, ProjectionDown[0]), dot(onList, ProjectionDown[1]), dot(onList, ProjectionDown[2]), dot(onList, ProjectionDown[3]));
    Out.Tex0  = float4(place.x * 0.001f, place.z * 0.001f, roof);
    Out.World = float4(place, length(place - Camera.xyz));
    Out.Down  = In.Down;

    return Out;
}
