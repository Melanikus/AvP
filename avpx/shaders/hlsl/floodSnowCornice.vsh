// floodSnowCornice.vsh: the snow's CORNICE over a roof's or a ledge's edge. Written 2026-12-22 for the AvP port (the rain and snow proof of concept; it takes the place of
// the first drapes, which stood along a roof's edge as stacked boxy slabs).
// The corners are a fixed row of points across the edge, made once for each lip (flood_snow_view.h BuildSnowDrapes): a few back on the roof, then an arc over the lip. This
// shader places each point from the snow lying there, read from the map's picture (red, 0 to 600 mm; green, open to the sky), so the cornice grows with the roof's snow and
// nothing is remade:
//   - BACK ON THE ROOF the point stands at the GROUND's own snow top there, worked out with the ground's own sums (floodSnowGround.vsh; keep the two the same), blended from four
//     texels by hand, so the cornice goes on from the ground's snow with no step between them;
//   - OVER THE LIP the points follow a rounded arc: the top runs level out of the roof's surface, bends over a nose and comes back under, as a half ellipse. Its reach out
//     grows with the roof's snow (about half its depth, at most 30 cm) and its thickness with the snow at the lip (at most 45 cm), each a little more or less along the lip
//     by a slow noise, so it is not an even bar;
//   - THE NORMAL of the arc is worked out here from the same curve, so the pixel shader lights a round surface, not flat pieces. The underside is a smooth curl closing under the lip: nothing is cut out of it.
// Where no snow lies, the arc has no height and no reach: nothing is drawn.
// NOT DRAWN AT THIS HEAD: the cornices are switched off (renderer/shared/flood_snow_draw.cpp, kDrawDrapes false), so nothing loads this pair today.
// It holds its own copy of the ground's noise and mound sums (hash, valueNoise, spotNoise, moundHeight); when it is turned on again it should take in
// snowPools.fxh, which holds them once, so the cornice and the ground cannot drift apart.

struct VS_INPUT
{
    float3 Position : POSITION;    // on the lip's line, at the lip's height
    float4 Tex0     : TEXCOORD0;   // x: below 0, a point back on the roof (minus its share of the way back); from 0 up, an arc point (how far round the arc, 0 to 1)
                                   // y: how far the ground falls at the lip, mm; z: how far down the face may go, mm (0 where nothing stands under the lip)
                                   // w: the taper at the stretch's ends (0 at a lone end, 1 further in), plus 2 where a wall stands right under the lip
    float2 Down     : TEXCOORD1;   // the way out over the lip, a unit vector in x and z
};

struct VS_OUTPUT
{
    float4 Position : POSITION;
    float4 Tex0     : TEXCOORD0;   // world x and z in metres (the pixel shader's grain); the roof's place in the picture, just behind the lip
    float4 World    : TEXCOORD1;   // world x, y, z; the distance from the eye
    float4 Normal   : TEXCOORD2;   // the surface's normal in the world (y grows down: up is -y)
    float4 Under    : TEXCOORD3;   // x: how far under the nose the point is, 0 on top to 1 at the underside's end; y: how much cornice there is here, 0 to 1
};

float4 WorldToView[3]    : register(c0);
float4 ProjectionDown[4] : register(c3);
float4 Camera            : register(c7);    // the eye's x, y and z in the world; w: the time, in seconds
float4 MapPlace          : register(c8);    // the map's low corner in world x, z (mm); 1 over its width along x and along z (mm)
float4 MapSize           : register(c9);    // the picture's texels across and along; 1 over each
sampler2D Map            : register(s0);    // the map's picture (the vertex shader's first sampler)

static const float kBack = 250.0f;          // mm: how far back on the roof the first point is (flood_snow_view.h kDrapeBack)
static const float kLeastReach = 8.0f;      // mm: the arc's ends stand this far off the face, so they never sink into it

// THE SNOW'S SPOTS AND MOUNDS: the same noise and sums as floodSnowGround.vsh and floodSnowSnow.psh (keep them the same)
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

// the ground snow's lift at a place (mm), as floodSnowGround.vsh works it out on a flat floor (an edge's roof is flat enough: a steep floor is no real edge), and the
// place's spot in the map's picture
float groundLift(float2 xz, out float2 uv)
{
    uv = (xz - MapPlace.xy) * MapPlace.zw;
    float4 map = readMap(uv);
    return moundHeight(map.r * 600.0f, spotNoise(xz), xz) * saturate(map.g * 2.0f);
}

VS_OUTPUT vs_main(in VS_INPUT In)
{
    VS_OUTPUT Out;

    float2 down = In.Down;
    float code = In.Tex0.x;
    bool back = code < 0.0f;

    // the snow where this point stands: back on the roof, at the point itself; over the lip, at the lip (the arc's top, so it stands level with the ground's snow
    // there). And, a half cell behind the lip, on the roof: the cornice's body, and the colour's place in the picture. Two readings, no more: the shader is long
    float2 hereXz = back ? In.Position.xz + down * (code * kBack) : In.Position.xz;
    float2 hereUv;
    float lipTop = groundLift(hereXz, hereUv);
    float2 roofUv;
    float roofTop = groundLift(In.Position.xz - down * 500.0f, roofUv);

    // along the lip a slow noise (a metre or more between its highs), so the overhang is not an even bar: a little more here, a little less there
    float rag = 0.75f + 0.25f * valueNoise(In.Position.xz / 1100.0f + float2(7.1f, 2.3f));

    // how big the cornice is at all: none at a step of 45 cm or less (the builder leaves those out), full from 80 cm, and tapering away at an end of the stretch
    // that no other lip carries on from, so it does not stop short as a cut roll
    bool face = In.Tex0.w >= 1.5f;
    float taper = In.Tex0.w - (face ? 2.0f : 0.0f);
    float size = taper * smoothstep(450.0f, 800.0f, In.Tex0.y);

    // the body of the cornice is the roof's snow, a half cell back from the lip, where the ground's own coat has not yet thinned toward the edge; the thickness is held to
    // the snow at the lip (its underside never hangs far under the lip's level), so it is a lip of snow that rounds over, not a sheet that hangs
    float body = max(lipTop, roofTop * 0.6f);
    float reach = min(body * 0.55f, 300.0f) * rag * size;
    float thick = min(min(body * 1.15f, 450.0f) * (0.8f + 0.2f * rag), lipTop * 1.2f + 15.0f) * size;
    float room = In.Tex0.z;
    thick = face ? min(thick, lipTop + room) : thick;   // with a wall under the lip, never past its foot

    // THE ARC: a half ellipse over the lip, level where it leaves the roof, a rounded nose, and back under
    float angle = max(code, 0.0f) * 3.14159265f;
    float s = sin(angle);
    float c = cos(angle);
    float arcOut = kLeastReach + reach * s;
    float arcUp = lipTop - 0.5f * thick * (1.0f - c);

    float outAlong = back ? code * kBack : arcOut;
    float up = back ? lipTop : arcUp;   // back on the roof, lipTop is the ground snow's own top at the point

    // the surface's normal, in the world: up and out over the lip, as the half ellipse turns (the curve's tangent turned a quarter)
    float2 slope = normalize(float2(0.5f * thick * s + 1.0f, reach * c + 1.0f));
    float3 normal = back ? float3(0.0f, -1.0f, 0.0f) : float3(down.x * slope.x, -slope.y, down.y * slope.x);

    float3 place = In.Position;
    place.xz += down * outAlong;
    place.y -= up;   // above is less y

    float4 world = float4(place, 1.0f);
    float3 view  = float3(dot(world, WorldToView[0]), dot(world, WorldToView[1]), dot(world, WorldToView[2]));
    float4 onList = float4(view.x, -view.y, view.z, 1.0f);

    Out.Position = float4(dot(onList, ProjectionDown[0]), dot(onList, ProjectionDown[1]), dot(onList, ProjectionDown[2]), dot(onList, ProjectionDown[3]));
    Out.Tex0   = float4(place.x * 0.001f, place.z * 0.001f, roofUv);
    Out.World  = float4(place, length(place - Camera.xyz));
    Out.Normal = float4(normal, 0.0f);

    // how much cornice there is: none where the snow is a few mm deep; and, along the back, none at the first point, growing to all of it where the arc starts, so the
    // cornice comes out of the ground's snow and shows no seam
    float backFade = back ? saturate(1.0f + code * 1.0f) : 1.0f;
    Out.Under = float4(back ? 0.0f : smoothstep(0.45f, 1.0f, code), saturate(lipTop / 30.0f) * saturate(size * 3.0f) * backFade, 0.0f, 0.0f);

    return Out;
}
