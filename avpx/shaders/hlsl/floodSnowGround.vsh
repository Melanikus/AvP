// floodSnowGround.vsh: the snow lying on the ground, where it is and how high. Written 2026-12-22 for the AvP port (the rain and snow proof of concept).
// The corners are the ground the snow lies on, made once (flood_snow_view.h BuildSnowGround), a little over the level's own floors. The map's picture
// (flood_snow_draw.cpp WriteSnowMap: red the snow's depth, green open to the sky, blue the light) is read here at each corner, blended by hand from its four
// nearest texels (readMap), and the corner is
// lifted by the snow's mound there: the same sums as the pixel shader's (floodSnowSnow.psh), so a spot's height and its look agree, and two floors that
// meet at a corner lift to the same height there. The rest goes on to the pixel shader as it came.

struct VS_INPUT
{
    float3 Position : POSITION;    // world x, y, z (y grows down), on the floor
    float4 Tex0     : TEXCOORD0;   // u: how much the snow may stand here (its hold on the slope, 0 to 1); v: how far the nearest rim is, mm (the shoulder); the place in the map's picture, 0 to 1
    float2 Down     : TEXCOORD1;   // the floor's change of y over a metre, along x and along z
};

struct VS_OUTPUT
{
    float4 Position : POSITION;
    float4 Tex0     : TEXCOORD0;   // as it came
    float4 World    : TEXCOORD1;   // world x, y, z (lifted); the distance from the eye
    float2 Down     : TEXCOORD2;
    float  Pool     : TEXCOORD3;   // the snow standing here before the slope's hold flattens it (mm): with the cut, under 1 mm the pixel shader leaves the pixel out
};

float4 WorldToView[3]    : register(c0);    // the game's ViewMatrix, a line for each of x, y and z
float4 ProjectionDown[4] : register(c3);    // the game's projection, read down its columns
float4 Camera            : register(c7);    // the eye's x, y and z in the world; w: the time, in seconds
sampler2D Map            : register(s0);    // the map's picture (the vertex shader's first sampler)
float4 MapSize          : register(c8);    // the picture's texels across and along; 1 over each
sampler2D Fine           : register(s1);    // the fine open mask (25 cm a texel), the vertex shader's second sampler: read for the pieces of the fine cut (flood_snow_view.h)
float4 FineSize          : register(c9);    // its texels across and along; 1 over each
float4 FineOn            : register(c10);   // x: 1 when there is one; y: 1 with the stencil's cover; z: 1 when the sampler holds the taper; w: 1 when the depth is read from the card's own build-up (DepthRead)
float4 Pull              : register(c11);   // HOW FAR A CORNER IS DRAWN TOWARD THE EYE (-dev -rendersnowpull, a test's switch, 2026-12-22): x 2 the old thousandth of its distance; x 1 by
                                            // the depth buffer's own steps, y mm for each mm squared of distance (a few steps' worth, so far snow doesn't flicker with the floor, and near snow
                                            // isn't drawn through a wall it lies just behind: the old pull put 1 cm of it through at 10 m); x 0 none
sampler2D DepthRead      : register(s2);    // THE BUILD-UP ON THE CARD (its read target): the snow's depth in mm, a texel a cell of the map, the same size as the map's picture

// THE SNOW'S SPOTS: the same noise and sums as floodSnowSnow.psh (keep the two the same)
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

// The world's fixed snow noise at (x, z) in mm, 0 to 1: three sizes (about 3 m, 1.2 m, 0.5 m), stretched to fill 0 to 1
float spotNoise(float2 xz)
{
    float n = 0.55f * valueNoise(xz / 3000.0f) + 0.30f * valueNoise(xz / 1200.0f + float2(17.3f, 5.1f)) + 0.15f * valueNoise(xz / 500.0f + float2(3.7f, 11.9f));
    return saturate((n - 0.2f) / 0.6f);
}

// How high the snow's top stands over its floor (mm) where the depth is `depth` (mm) and the noise `noise`. A thin spot's middle stands about 2.4
// times the depth (rounder and taller, as asked: "the mounds should accumulate more"); deep snow stands not much over its own depth (600 mm of drift:
// about 77 cm, where 2.4 times would be 1.4 m and push through the walls and the hulls next to it).
// The spot (smoothstep on over) is the POOL: where the depth is under the noise the lift is 0, and the pixel shader leaves that pixel out (the bare floor),
// so thin snow lies in solid pools that grow and join as it deepens. Keep this and floodSnowSnow.psh's the same.
float moundHeight(float depth, float noise, float2 xz)
{
    float over = saturate(depth / 120.0f) * 1.2f - noise;
    float heap = lerp(1.0f, 0.5f + valueNoise(xz / 2600.0f + float2(31.7f, 8.3f)), saturate(depth / 250.0f));   // deep snow in uneven heaps, a few metres across
    return (depth + 1.4f * depth / (1.0f + depth / 150.0f)) * heap * smoothstep(0.0f, 0.4f, over);
}

// The map's picture at uv, blended from its four nearest texels here by hand. A card's vertex texture reads are often by the nearest texel only, whatever
// filter is asked, and then every corner in a cell lifts by that cell's one value: the snow stands in 1 m steps. Read this way it ramps smoothly on any card.
// openRed: the same four texels' red (the snow's depth) with each counted only as much as its cell is open (green). A closed cell's depth is 0 (no snow
// builds there), so beside an edge the plain blend pulls the snow down toward it: half its depth already at the open cell's own border. With the CUT the
// snow's ground ends exactly at the edge, so its depth comes from the open cells alone and stands full up to the edge's shoulder (where none of the four is
// open, the plain blend's). Keep this and floodSnowSnow.psh's the same.
float4 readMap(float2 uv, out float openRed)
{
    float2 t = uv * MapSize.xy - 0.5f;
    float2 f = frac(t);
    float2 low = (t - f + 0.5f) * MapSize.zw;   // the lower texel's middle
    float4 a = tex2Dlod(Map, float4(low, 0.0f, 0.0f));
    float4 b = tex2Dlod(Map, float4(low + float2(MapSize.z, 0.0f), 0.0f, 0.0f));
    float4 c = tex2Dlod(Map, float4(low + float2(0.0f, MapSize.w), 0.0f, 0.0f));
    float4 d = tex2Dlod(Map, float4(low + MapSize.zw, 0.0f, 0.0f));
    float4 plain = lerp(lerp(a, b, f.x), lerp(c, d, f.x), f.y);
    float4 weight = float4((1.0f - f.x) * (1.0f - f.y), f.x * (1.0f - f.y), (1.0f - f.x) * f.y, f.x * f.y) * float4(a.g, b.g, c.g, d.g);
    float opens = dot(weight, 1.0f);
    openRed = opens > 0.001f ? dot(weight, float4(a.r, b.r, c.r, d.r)) / opens : plain.r;
    return plain;
}

// THE SHOULDER: where the snowed ground ends (a rim: a rock's top, a roof's edge, a kerb) the snow's height falls to nothing, so the surface meets the floor and the
// floor never shows under a lifted sheet. v is the corner's distance to the nearest rim in mm (flood_snow_view.h: 1000 where there is none). A quarter circle: 0 at the
// rim, the full height 36 cm in (flood_snow_view.h kShoulder; keep this, floodSnowSnow.psh and that the same).
// The fine mask at uv (0 to 1 across the map), blended from its four nearest texels by hand, as readMap (floodSnowSnow.psh has the same)
// The card's own depth (mm) at uv, blended from its four nearest texels by hand, as readMap (a card's vertex reads of a float picture are nearest only)
float readDepth(float2 uv)
{
    float2 t = uv * MapSize.xy - 0.5f;
    float2 f = frac(t);
    float2 low = (t - f + 0.5f) * MapSize.zw;
    float a = tex2Dlod(DepthRead, float4(low, 0.0f, 0.0f)).r;
    float b = tex2Dlod(DepthRead, float4(low + float2(MapSize.z, 0.0f), 0.0f, 0.0f)).r;
    float c = tex2Dlod(DepthRead, float4(low + float2(0.0f, MapSize.w), 0.0f, 0.0f)).r;
    float d = tex2Dlod(DepthRead, float4(low + MapSize.zw, 0.0f, 0.0f)).r;
    return lerp(lerp(a, b, f.x), lerp(c, d, f.x), f.y);
}

float readFine(float2 uv)
{
    float2 t = uv * FineSize.xy - 0.5f;
    float2 f = frac(t);
    float2 low = (t - f + 0.5f) * FineSize.zw;
    float a = tex2Dlod(Fine, float4(low, 0.0f, 0.0f)).r;
    float b = tex2Dlod(Fine, float4(low + float2(FineSize.z, 0.0f), 0.0f, 0.0f)).r;
    float c = tex2Dlod(Fine, float4(low + float2(0.0f, FineSize.w), 0.0f, 0.0f)).r;
    float d = tex2Dlod(Fine, float4(low + FineSize.zw, 0.0f, 0.0f)).r;
    return lerp(lerp(a, b, f.x), lerp(c, d, f.x), f.y);
}

float shoulder(float v)
{
    float t = saturate(v / 360.0f);
    return sqrt(saturate(1.0f - (1.0f - t) * (1.0f - t)));
}

VS_OUTPUT vs_main(in VS_INPUT In)
{
    VS_OUTPUT Out;

    float openRed;
    float4 map = readMap(In.Tex0.zw, openRed);
    // red is 0 to 600 mm (flood_snow_draw.cpp kSnowPictureTop: a drift grows past the ground's 300); with the build-up on the card (FineOn.w), its own depth in mm;
    // with the cut (FineOn.y 2), from the open cells alone (readMap)
    float depth = FineOn.w > 0.5f ? readDepth(In.Tex0.zw) : (FineOn.y > 1.5f ? openRed : map.r) * 600.0f;
    // on a steep floor (past about 22 degrees, none past 45) the snow lies as a thin coat, not lifted off it: lifted straight up there it stood off the
    // slope as a white sheet or mass (on the hulls' curved sides)
    float hold = saturate(In.Tex0.x);   // worked out per place on the CPU (flood_snow_view.h PlaceHold), so two floors meeting lift alike
    // In.Tex0.y: the distance to the nearest rim in mm, plus 4096 for a corner of the fine cut (flood_snow_view.h kFineFlag). Those corners (every 25 cm) lift by the 25 cm
    // open mask, the same coverage the pixel shader uses (smoothstep over 0.3 to 0.7), so where the sky closes the coat falls to nothing on the vertices themselves;
    // the rest keep the picture's green, a cell's 1 m, as before
    float fineFlag = step(2048.0f, In.Tex0.y);
    float rimDistance = In.Tex0.y - fineFlag * 4096.0f;
    float mapCover = lerp(saturate(map.g * 2.0f), smoothstep(0.3f, 0.7f, readFine(In.Tex0.zw)), fineFlag * FineOn.x);
    // WITH THE STENCIL (snow_cover.h; FineOn.y 1) the stencil says where the snow lies, per pixel; here only how high: the taper (FineOn.z 1: the
    // sampler then holds the distance to the nearest covered place, 0 to 1, so the coat thins to nothing before the cover line), else the full height
    float cover = FineOn.y > 0.5f ? (FineOn.z > 0.5f ? readFine(In.Tex0.zw) : 1.0f) : mapCover;
    // THE POOLS ARE GEOMETRY (asked for in these words, relayed: "We lost the cool pools on the ground as they were (incorrectly) based on transparency",
    // "there must be a zero as they build"): the pool is the lift itself; where it is 0 the pixel shader leaves the pixel out (bare floor), and it is cut on
    // the DRAWN surface's own lift, so its edge lies on the floor, never hanging. Pool is that lift with the noise scaled by the slope's hold (as the pixel
    // shader's spots), so a steep floor keeps its thin coat lying on it; it is never below the lift, so where it is 0 the lift is 0 too
    float pool = moundHeight(depth, spotNoise(In.Position.xz) * hold, In.Position.xz) * cover * shoulder(rimDistance);
    float lift = moundHeight(depth, spotNoise(In.Position.xz), In.Position.xz) * cover * hold * shoulder(rimDistance);

    float3 place = float3(In.Position.x, In.Position.y - lift, In.Position.z);   // above is less y
    // AGAINST Z-FIGHTING FAR AWAY: the card's depth is coarser the farther it looks, so a snow layer a few mm over the level's face flickered with it in
    // the distance. The corner is drawn pulled toward the eye by a thousandth of its distance (10 cm at 100 m, half a mm at 50 cm): only where it is
    // drawn, not where it is lit (World below is the true place).
    float  eyeGap = length(Camera.xyz - place);
    float  pullMm = Pull.x > 1.5f ? eyeGap * 0.001f : (Pull.x > 0.5f ? eyeGap * eyeGap * Pull.y : 0.0f);   // (Pull, above: which pull, and how much)
    float4 world = float4(place + (Camera.xyz - place) * (pullMm / max(eyeGap, 1.0f)), 1.0f);
    float3 view  = float3(dot(world, WorldToView[0]), dot(world, WorldToView[1]), dot(world, WorldToView[2]));
    float4 onList = float4(view.x, -view.y, view.z, 1.0f);

    Out.Position = float4(dot(onList, ProjectionDown[0]), dot(onList, ProjectionDown[1]), dot(onList, ProjectionDown[2]), dot(onList, ProjectionDown[3]));
    Out.Tex0  = In.Tex0;
    Out.World = float4(place, length(place - Camera.xyz));
    Out.Down  = In.Down;
    Out.Pool  = pool;

    return Out;
}
