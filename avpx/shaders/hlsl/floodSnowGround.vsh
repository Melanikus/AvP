// floodSnowGround.vsh: the snow lying on the ground, where it is and how high. Written 2026-12-22 for the AvP port (the rain and snow proof of concept).
// The corners are the ground the snow lies on, made once (flood_snow_view.h BuildSnowGround), a little over the level's own floors. The map's picture
// (flood_snow_draw.cpp WriteSnowMap: red the snow's depth, green open to the sky, blue the light) is read here at each corner, blended by hand from its four
// nearest texels (readMap), and the corner is
// lifted by the snow's mound there: the same sums as the pixel shader's (floodSnowSnow.psh), so a spot's height and its look agree, and two floors that
// meet at a corner lift to the same height there. The rest goes on to the pixel shader as it came.
// With the build-up on the card (FineOn.w) the depth is the card's own, read on the corner's own floor (snowPools.fxh ReadCardDepthOnGround), not the map's
// red. Without this shader the snow would have no height: the floors would only be tinted white. READ FIRST: vs_main; the sums are snowPools.fxh's.
// FOR WATER THIS IS THE OLDER WAY: the same corners lifted by the water's top (WaterGroundLift), one mesh a sheet. The one water surface
// (waterSurface.vsh) is the newer way, and where it is made the water's grounds a sheet are not drawn; the branch is still here.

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
    float3 Down     : TEXCOORD2;   // x, y: the floor's slope, as it came; z: 1 where the waves bodies make lie on this corner (water; the pixel's waves follow it)
    float  Pool     : TEXCOORD3;   // the snow standing here before the slope's hold flattens it (mm): with the cut, under 1 mm the pixel shader leaves the pixel out
    float  FloorY   : TEXCOORD4;   // the floor's own y here (mm, y down): the pixel shader reads the card's depth on the same floor (snowPools.fxh ReadCardDepthOnGround)
};

float4 WorldToView[3]    : register(c0);    // the game's ViewMatrix, a line for each of x, y and z
float4 ProjectionDown[4] : register(c3);    // the game's projection, read down its columns
float4 Camera            : register(c7);    // the eye's x, y and z in the world; w: the time, in seconds
sampler2D Map            : register(s0);    // the map's picture (the vertex shader's first sampler)
float4 MapSize          : register(c8);    // the picture's texels across and along; 1 over each
sampler2D Fine           : register(s1);    // the fine open mask (25 cm a texel), the vertex shader's second sampler: read for the pieces of the fine cut (flood_snow_view.h)
float4 FineSize          : register(c9);    // its texels across and along; 1 over each
float4 FineOn            : register(c10);   // x: 1 when there is one; y: 1 with the stencil's cover; z: 1 when the sampler holds the taper; w: 1 when the depth is read from the card's own build-up (DepthRead)
sampler2D DepthRead      : register(s2);    // THE BUILD-UP ON THE CARD (its read target): the snow's depth in mm, a texel a cell of the map, the same size as the map's picture

sampler2D Cells          : register(s3);    // the cells' picture the card was sent (AvPxSnowCard_Cells): r open, g share, b hold, a each cell's ground y; the vertex shader's fourth sampler
float4 GroundRead        : register(c13);   // x: 1 when Cells is there and the map's size (the card's depth is then read on the floor's own ground); y: how far the ground's corners lie over their floor (kLiftOffFloor, mm); z: the map's cell, mm
float4 Material          : register(c18);   // the card's material (card_material.h): x 1 for water; y the film's most height, mm; z the depth at which the pool's line is passed, mm
float4 WavesPlace        : register(c19);   // WATER: the waves bodies make (snowCardWaves.psh), read on Fine's sampler (the fine mask is not read with the cut): x, y the world x and z of the picture's low corner; z 1 over its side, mm (0: none); w one texel of it, of its own 0 to 1
float4 WavesSheet        : register(c24);   // the sheet the waves bodies make lie on (the player's): x its number, y its first row in the tall pictures (snowPools.fxh WaterWavesHere)
float4 CardRows          : register(c20);   // THE TALL PICTURE (water_tall.h; snowPools.fxh CardUvOf): DepthRead and Cells hold every sheet, one under the other: x the map's cells along z; y this draw's sheet's first row; z 1 over the rows; w the rows
float4 Pools             : register(c12);   // x: the widest a piece of the cut is, mm (its grid cell x 1.42; flood_snow_draw.cpp): a corner lifts only that far inside a pool's outline

// THE POOLS AND THE MOUNDS: snowPools.fxh, the same file the pixel shader reads, so the two work out the same pools
#include "snowPools.fxh"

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
    // (never divided by nothing: a vertex shader has no instruction that picks one of two, so the game's compiler makes this the sum times 1 over opens, mixed in
    // by 0 or 1, and where 1 over nothing is endless that is a number that is none. snowPools.fxh ReadCardDepthOnGroundShares has the same form and says more)
    openRed = opens > 0.001f ? dot(weight, float4(a.r, b.r, c.r, d.r)) / max(opens, 0.001f) : plain.r;
    return plain;
}

// The fine mask at uv (0 to 1 across the map), blended from its four nearest texels by hand, as readMap (floodSnowSnow.psh has the same)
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

VS_OUTPUT vs_main(in VS_INPUT In)
{
    VS_OUTPUT Out;

    float openRed;
    float4 map = readMap(In.Tex0.zw, openRed);
    // red is 0 to 600 mm (flood_snow_draw.cpp kSnowPictureTop: a drift grows past the ground's 300); with the build-up on the card (FineOn.w), its own depth in mm;
    // with the cut (FineOn.y 2), from the open cells alone (readMap)
    float floorY = In.Position.y + GroundRead.y;   // the corner lies GroundRead.y over its floor (above is less y)
    float depth = FineOn.w > 0.5f ? ReadCardDepthOnGround(DepthRead, Cells, CardUvOf(In.Tex0.zw, CardRows), CardSizeOf(MapSize, CardRows), CardRows, floorY, In.Down, GroundRead.z, GroundRead.x) : (FineOn.y > 1.5f ? openRed : map.r) * 600.0f;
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
    // THE POOLS (snowPools.fxh: a pool starts from nothing as it builds, and the edges of what is drawn are smoothed by the pixels, not by balls
    // laid along them). The pixel shader draws a pixel where its OWN place is over its pool's line (PoolOver at the pixel: a
    // smooth curve) OR where the corners' Pool, laid straight across the triangle, is 1 mm or more; anywhere else it leaves the pixel out and the floor
    // shows. So at any edge of what is drawn Pool is at most 1 mm, and the lift (never over Pool) too: the sheet's edge lies on its floor, never hanging,
    // on any size of triangle. Pool is the lift with the slope's hold in the noise (a steep floor keeps its thin coat).
    // THE GATE: a corner is lifted (its Pool and its lift alike) only where no pool's line can come within a piece of the cut's width of it (snowPools.fxh
    // PoolGate says how and why). With the map's way or the stencil there is no gate
    float2 noiseSlope;
    float noise = spotNoiseAndSlope(In.Position.xz, noiseSlope);
    float gate = FineOn.y > 1.5f ? PoolGate(depth, noise, noiseSlope, hold, Pools.x) : 1.0f;
    float pool = MoundHeight(depth, PoolOver(depth, noise, hold), In.Position.xz) * cover * shoulder(rimDistance) * gate;
    float lift = GroundLift(depth, noise, hold, rimDistance, gate, In.Position.xz) * cover;
    // WATER (card_material.h) has its own top, and ONE function says where it stands (snowPools.fxh WaterGroundLift): the flat film over the same pools, and a pool's
    // level where the cells hold one. Whatever must meet the water's top reads that function, so it is the ground's own
    bool water = Material.x > 0.5f;

    if (water)
    {
        lift = WaterGroundLift(DepthRead, Cells, CardUvOf(In.Tex0.zw, CardRows), CardSizeOf(MapSize, CardRows), CardRows, floorY, depth, In.Position.xz, hold, rimDistance, Pools.x, FineOn.y > 1.5f ? 1.0f : 0.0f, cover, Material.y, Material.z,
                               FineOn.w > 0.5f && GroundRead.x > 0.5f ? 1.0f : 0.0f, pool);
    }

    // THE WAVES BODIES MAKE MOVE THE SURFACE ITSELF (2026-12-23: bodies deform the water): the corner rises and
    // falls by the wave picture's offset at its place (blended from its four nearest texels by hand), so a wake and its rings are shape, not only light. Only where
    // water already stands off its floor, and by less where that is thin (whole from 10 mm), so the sheet's edge still lies on its floor; never under the floor.
    // The cut's pieces are 25 cm, so what shows as shape is the swell round a body and the longer rings; the fine ones stay light (floodSnowSnow.psh)
    // (the waves are made from one sheet's water, the player's: this draw's corner takes them when the draw is of that sheet, or where its water stands at that
    // sheet's water's level at its cell, the same pool through a doorway; a floor over or under the player's does not rise and fall with them)
    float2 cardCell = floor(In.Tex0.zw * float2(MapSize.x, CardRows.x));
    float wavesHere = water ? WaterWavesHere(DepthRead, Cells, cardCell, CardRows.y, WavesSheet.y, CardSizeOf(MapSize, CardRows).zw, floorY - lift) : 0.0f;

    if (water && WavesPlace.z > 0.0f)
    {
        float2 onWaves = (In.Position.xz - WavesPlace.xy) * WavesPlace.z;

        if (onWaves.x > 0.0f && onWaves.y > 0.0f && onWaves.x < 1.0f && onWaves.y < 1.0f)
        {
            float2 wt = onWaves / max(WavesPlace.w, 0.000001f) - 0.5f;
            float2 wf = frac(wt);
            float2 wlow = (wt - wf + 0.5f) * WavesPlace.w;
            float wa = tex2Dlod(Fine, float4(wlow, 0.0f, 0.0f)).x, wb = tex2Dlod(Fine, float4(wlow + float2(WavesPlace.w, 0.0f), 0.0f, 0.0f)).x;
            float wc = tex2Dlod(Fine, float4(wlow + float2(0.0f, WavesPlace.w), 0.0f, 0.0f)).x, wd = tex2Dlod(Fine, float4(wlow + WavesPlace.w, 0.0f, 0.0f)).x;
            lift = max(lift + lerp(lerp(wa, wb, wf.x), lerp(wc, wd, wf.x), wf.y) * saturate(lift / 10.0f) * wavesHere, 0.0f);
        }
    }

    float3 place = float3(In.Position.x, In.Position.y - lift, In.Position.z);   // above is less y
    // THE OFFSET OFF THE FLOOR ALONG ITS OWN NORMAL (2026-12-23, for the rock: a face near upright). The corner lies GroundRead.y over its floor straight up y (the
    // CPU's kLiftOffFloor): on a face near upright that is a fraction of a millimetre off it, and the snow z-fights with the face. The normal is the floor's: its
    // change of y over a metre along x and z (Down, mm) read as a slope; y grows down, so the open side is -1 in y. The offset's length stays GroundRead.y: what is added
    // here is the difference to the straight up one, and on a flat floor (Down 0) that is nothing, so a flat floor is exactly as it was
    float3 openSide = normalize(float3(In.Down.x * 0.001f, -1.0f, In.Down.y * 0.001f));
    place += GroundRead.y * (openSide + float3(0.0f, 1.0f, 0.0f));
    // AGAINST Z-FIGHTING FAR AWAY: the card's depth is coarser the farther it looks, so a snow layer a few mm over the level's face flickered with it in
    // the distance. The corner is drawn pulled toward the eye by a thousandth of its distance (10 cm at 100 m, half a mm at 50 cm): only where it is
    // drawn, not where it is lit (World below is the true place).
    float4 world = float4(place + (Camera.xyz - place) * 0.001f, 1.0f);
    float3 view  = float3(dot(world, WorldToView[0]), dot(world, WorldToView[1]), dot(world, WorldToView[2]));
    float4 onList = float4(view.x, -view.y, view.z, 1.0f);

    Out.Position = float4(dot(onList, ProjectionDown[0]), dot(onList, ProjectionDown[1]), dot(onList, ProjectionDown[2]), dot(onList, ProjectionDown[3]));
    Out.Tex0  = In.Tex0;
    Out.World = float4(place, length(place - Camera.xyz));
    Out.Down  = float3(In.Down, wavesHere);
    Out.Pool  = pool;
    Out.FloorY = floorY;

    return Out;
}
