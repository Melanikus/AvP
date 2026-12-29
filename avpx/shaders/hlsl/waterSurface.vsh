// waterSurface.vsh: THE ONE WATER SURFACE, where it stands. Written 2026-12-24 for the AvP port (the rain and snow proof of concept):
// one shader for the water on floors, on falling walls and on covered and uncovered ground alike.
//
// The corners are ONE mesh of every floor of the level, each laid whole (avpx_rain_roofs_level.cpp MakeWaterSurface), a little over the floors. Beside each
// corner comes what it reads of the card's field: the names of its four places, how far toward each it stands, and what kind of corner it is
// (flood_snow_view.h FloodSnowWaterCorner). The corner is lifted off its floor to the water's top by the ground's own sums (snowPools.fxh: the film over the
// pools' pattern, a pool's level, a run's incline), fed the four places it NAMES (waterSurface.fxh). No sheet is known here and no rows are set for a draw:
// every water corner of the level goes through this one shader in one draw. What the pixels need of the field goes on from here, so they read no card picture.
//
// A VERTEX SHADER HAS NO PICK: both sides of every choice are worked out and mixed by 0 or 1, so no side may divide by nothing or make a number that is none
// (tests/compiled_shader_rows_test.cpp runs this code as the game's compiler makes it).
// Without it the water is one mesh a sheet (floodSnowGround.vsh's water branch, the older way), and a step or a slit shows wherever two sheets meet.
// READ FIRST: vs_main, in order: the depth over the floor, the lift to the water's top, the bodies' waves, the face's way out and stand-out (a riser, a
// fall's row), the guard on a place that is no number, and what goes on to the pixels.

struct VS_INPUT
{
    float3 Position : POSITION;    // world x, y, z (y grows down), a little over the floor
    float4 Tex0     : TEXCOORD0;   // u: the floor's hold on its slope (0 to 1); v: not read here (the water's outline pulls nothing down); the place in the map's picture, 0 to 1
    float2 Down     : TEXCOORD1;   // the floor's change of y over a metre, along x and along z
    float4 Names    : TEXCOORD2;   // the places it reads, each its texel's row x 1024 + x, under 0 for none: its own, toward x, toward z, across
    float4 Shares   : TEXCOORD3;   // x, y: how far toward x and toward z it stands, 0 to 0.5; z, w: the flat way out of the face at this corner (none: 0, 0)
    float  Kind     : TEXCOORD4;   // 0 wet only by what stands over it, 1 with the running film, 2 and 3 a fall's row (waterFaces.fxh)
};

struct VS_OUTPUT
{
    float4 Position : POSITION;
    float4 Tex0     : TEXCOORD0;   // as it came
    float4 World    : TEXCOORD1;   // world x, y, z (lifted); the distance from the eye
    float3 Down     : TEXCOORD2;   // x, y: the floor's slope, as it came; z: 1 where the waves bodies make lie on this corner's sheet (the pixel's waves follow it)
    float  Pool     : TEXCOORD3;   // the water standing here before the slope's hold flattens it (mm): under 1 mm the pixel shader leaves the pixel out
    float  FloorY   : TEXCOORD4;   // the floor's own y here (mm, y down)
    float4 Water    : TEXCOORD5;   // x: the water's depth over this floor (mm); y, z: its flow along x and along z (mm of depth a step); w: the corner's kind
};

float4 WorldToView[3]    : register(c0);    // the game's ViewMatrix, a line for each of x, y and z
float4 ProjectionDown[4] : register(c3);    // the game's projection, read down its columns
float4 Camera            : register(c7);    // the eye's x, y and z in the world; w: the time, in seconds
float4 Pools             : register(c12);   // x: the widest a piece of the mesh is, mm: a corner lifts only that far inside a pool's outline
float4 GroundRead        : register(c13);   // y: how far the corners lie over their floor, mm
float4 Material          : register(c18);   // y: the film's most height, mm; z: the depth at which the pool's line is passed, mm
float4 WavesSheet        : register(c24);   // the sheet the waves bodies make lie on (the player's: snowCardWaves.psh): x its number (under 0: every sheet), y its first row in the tall pictures
float4 WavesPlace        : register(c19);   // the waves bodies make: x, y the world x and z of the picture's low corner; z 1 over its side, mm (0: none); w one texel of it
float4 TallSize          : register(c21);   // the card's tall pictures: x 1 over their texels across; y 1 over their rows; z the rows from one sheet's first to the next's: the map's cells along z AND ONE (water_tall.h: an empty row lies between two sheets); w 1 when the read picture carries how shut each side is (its fourth number: waterSurface.fxh WaterOpenOfNames), else 0
float4 Film              : register(c23);   // the step's own numbers, as the card's step is sent them (snowCardFlux.psh Step: its y, z and w): x the step's seconds; y Manning's roughness; z the fastest water runs, mm a second
float4 MapPlace          : register(c22);   // the map: x, y the world x and z of its low corner; z its cell, mm

sampler2D Flux           : register(s0);    // what each place sends through its four sides (snowCardFlux.psh), the vertex shader's first sampler
sampler2D BodyWaves      : register(s1);    // the waves bodies make (snowCardWaves.psh), its second
sampler2D DepthRead      : register(s2);    // the card's read picture: r the water's depth, g how much a pool may stand there
sampler2D Cells          : register(s3);    // the cells' picture: r a ground is there, a its y

#include "waterSurface.fxh"
#include "waterFaces.fxh"

VS_OUTPUT vs_main(in VS_INPUT In)
{
    VS_OUTPUT Out;
    float floorY = In.Position.y + GroundRead.y;   // the corner lies GroundRead.y over its floor (above is less y)
    float surface = step(In.Kind, 1.5f);           // 1 for a corner of the surface, 0 for a fall's row
    float film = step(0.5f, In.Kind) * surface;    // 1 for a surface corner that carries the running film
    float2 share = In.Shares.xy * surface;         // (a fall's row keeps its height below its brink there: no share of a surface's)
    WaterFour four = WaterFourOf(DepthRead, Cells, In.Names, TallSize.xy);

    // the corner's own floor at each of its places' cells' middles (a place's name says its cell: its texel's x, and its row within its sheet)
    float4 cellX, cellZ;

    WaterCellsOf(In.Names, TallSize.z, cellX, cellZ);

    float4 middleX = MapPlace.x + (cellX + 0.5f) * MapPlace.z, middleZ = MapPlace.y + (cellZ + 0.5f) * MapPlace.z;

    // A SIDE A MOVER HOLDS SHUT keeps what it would blend on the corner's own place, so the water stands against a shut door (waterSurface.fxh). The corner's sides
    // are the + ones where it stands at or past its own place's cell's middle, as the places were found (water_corner_places.h)
    four.open = WaterOpenOfNames(four, In.Names, float2(step(middleX.x, In.Position.x), step(middleZ.x, In.Position.z)), TallSize.w);
    float4 expected = floorY + (In.Down.x * (middleX - In.Position.x) + In.Down.y * (middleZ - In.Position.z)) * 0.001f;

    // THE WATER'S DEPTH OVER THIS FLOOR, and the film over the pools' pattern (snowPools.fxh WaterGroundLift's own lines, with no shoulder: the water's outline
    // pulls nothing down, and all of the place counts: for water the ground is the whole floor)
    float4 shares;
    float depth = WaterDepthByNames(four, share, expected, 1.0f - film, shares) * surface;
    float hold = saturate(In.Tex0.x);
    float2 noiseSlope;
    float noise = spotNoiseAndSlope(In.Position.xz, noiseSlope);
    float gate = PoolGateScaled(depth, noise, noiseSlope, hold, Pools.x, Material.z);
    float lift = FilmHeight(depth, PoolOverScaled(depth, noise, 1.0f, Material.z), Material.y) * hold * gate;
    float pool = FilmHeight(depth, PoolOverScaled(depth, noise, hold, Material.z), Material.y) * gate;

    // A POOL STANDS LEVEL, AND A RUN HAS ITS INCLINE: the water's top by the ground's own sum, of the four places the corner names
    float pooled;
    float top = WaterTopByNames(four, share, floorY, kPoolUnder, pooled);
    float poolLift = max(floorY - top, 0.0f) * saturate(pooled * 64.0f) * surface;

    pool = max(pool, poolLift);
    lift = max(lift, poolLift);

    // THE WAVES BODIES MAKE MOVE THE SURFACE ITSELF (floodSnowGround.vsh says why): only where water stands off its floor, by less where that is thin, never
    // under the floor. Read at a place held inside the picture, and counted for nothing outside it
    float2 onWaves = (In.Position.xz - WavesPlace.xy) * WavesPlace.z;
    // (the waves are made from one sheet's water, the player's: a corner takes them where its own place is on that sheet, or where its water stands at that
    // sheet's water's level at its cell, the same pool through a doorway; a floor over or under the player's does not rise and fall with them: waterSurface.fxh)
    float wavesHere = max(WaterNameOnSheet(In.Names.x, TallSize.z, WavesSheet.x),
                          WaterSameLevelAs(DepthRead, Cells, cellX.x, cellZ.x, WavesSheet.y, TallSize.xy, floorY - lift) * step(0.0f, In.Names.x));
    float inWaves = step(0.0f, onWaves.x) * step(0.0f, onWaves.y) * step(onWaves.x, 1.0f) * step(onWaves.y, 1.0f) * step(0.0000001f, WavesPlace.z) * wavesHere;
    float2 wt = saturate(onWaves) / max(WavesPlace.w, 0.000001f) - 0.5f;
    float2 wf = frac(wt);
    float2 wlow = (wt - wf + 0.5f) * WavesPlace.w;
    float wa = tex2Dlod(BodyWaves, float4(wlow, 0.0f, 0.0f)).x, wb = tex2Dlod(BodyWaves, float4(wlow + float2(WavesPlace.w, 0.0f), 0.0f, 0.0f)).x;
    float wc = tex2Dlod(BodyWaves, float4(wlow + float2(0.0f, WavesPlace.w), 0.0f, 0.0f)).x, wd = tex2Dlod(BodyWaves, float4(wlow + WavesPlace.w, 0.0f, 0.0f)).x;

    lift = max(lift + lerp(lerp(wa, wb, wf.x), lerp(wc, wd, wf.x), wf.y) * saturate(lift / 10.0f) * inWaves, 0.0f);

    float3 place = float3(In.Position.x, In.Position.y - lift, In.Position.z);   // above is less y
    // (off the floor along the floor's own normal, as the ground's corners are: floodSnowGround.vsh says why; nothing on a flat floor)
    float3 openSide = normalize(float3(In.Down.x * 0.001f, -1.0f, In.Down.y * 0.001f));

    place += GroundRead.y * (openSide + float3(0.0f, 1.0f, 0.0f));

    // THE WATER ON A FACE (waterFaces.fxh; water_film.h says what the sums are). A corner on a face carries the face's flat way out, as long as the face is
    // steep (0, 0 on a plain floor): a riser's four corners, a brink's two, and every row of a fall. What comes over is what the corner's FIRST place sends
    // toward the sides the face looks to: a surface corner's own place, a fall's row's brink's place (the same number, so the brink's corners and the rows
    // under them move as one sheet). The corner stands out from its rest place along that way by the film's thickness and, where the water springs free of
    // its wall, by its throw at this height under the brink; with nothing coming over, by nothing: the floor's water ends where its floor does.
    // (A riser's foot reads its own, lower, place: in a steady run what leaves a step's foot is what came down it.)
    float2 wayOut = In.Shares.zw;
    float slope = length(wayOut);
    float onAFace = step(0.0001f, slope);
    float below = In.Shares.y * (1.0f - surface);                 // a fall's row: how far it lies under its brink, mm; a surface corner: 0
    float hasWall = step(In.Kind, 2.5f) * (1.0f - surface);       // a fall's row with a wall under its brink
    float over = WaterBrinkFlow(WaterSendsOf(Flux, In.Names.x, TallSize.xy), wayOut, MapPlace.z, Film.x) * onAFace;
    float standsOut = WaterFaceStandsOut(over, below, slope, hasWall, Film.y, Film.z) * onAFace;
    float thick = WaterFaceThickAt(over, below, slope, hasWall, Film.y, Film.z) * onAFace;

    place.xz += wayOut / max(slope, 0.0001f) * standsOut;

    // A CORNER WHOSE SUMS CAME OUT AS NO NUMBER IS DRAWN WHERE IT RESTS. Every number read here comes from a picture the card's own passes wrote, and each
    // pass holds what it writes (snowCard.fxh Clean), so none should ever be one. But a number that is none goes through every sum, and on a card where it
    // also goes through min and max no sum above can stop it: the corner's place would be none, and a triangle with such a corner is drawn anywhere. A test
    // is the one thing a none cannot pass (it is not at least anything), and a real branch is the one thing that does not mix its two sides: so the place is
    // tested to be within the world, and where it is not the corner keeps the place it came with. [branch] is what makes it a branch: without it the
    // compiler mixes the two sides by 0 or 1, and 0 times a none is a none (tests/water_faces_shader_test.cpp reads the compiled code for the branch)
    float withinTheWorld = step(-1.0e9f, place.x) * step(place.x, 1.0e9f) * step(-1.0e9f, place.y) * step(place.y, 1.0e9f) * step(-1.0e9f, place.z) * step(place.z, 1.0e9f);

    [branch] if (withinTheWorld < 0.5f)
    {
        place = In.Position;
    }

    // (drawn pulled toward the eye by a thousandth of its distance, against z-fighting far away, as the ground is; World below is the true place)
    float4 world = float4(place + (Camera.xyz - place) * 0.001f, 1.0f);
    float3 view = float3(dot(world, WorldToView[0]), dot(world, WorldToView[1]), dot(world, WorldToView[2]));
    float4 onList = float4(view.x, -view.y, view.z, 1.0f);
    float2 flow = WaterFlowByNames(Flux, In.Names, TallSize.xy, shares) * surface;

    Out.Position = float4(dot(onList, ProjectionDown[0]), dot(onList, ProjectionDown[1]), dot(onList, ProjectionDown[2]), dot(onList, ProjectionDown[3]));
    Out.Tex0 = In.Tex0;
    Out.World = float4(place, length(place - Camera.xyz));
    Out.Down = float3(In.Down, wavesHere);
    // WHAT THE PIXELS OF A FALL'S ROW GET, in the same three numbers a floor's pixels get, so one pixel shader draws both with no rule of its own for a fall:
    // the water standing there is the sheet's THICKNESS (for the pool's line, and as the depth); and its flow is WHAT GOES OVER THE BRINK, along the face's
    // flat way out, in the flow's own unit (mm of depth a step). Over the thickness that flow is the sheet's speed there (the film's on a wall, the faster
    // thrown water's lower down): the number the pixels' sheen and ripples go by. With nothing coming over all three are nothing, and no pixel is drawn
    float2 rowFlow = wayOut / max(slope, 0.0001f) * (over * Film.x / max(MapPlace.z, 1.0f));

    Out.Pool = lerp(thick, pool, surface);
    Out.FloorY = floorY;
    Out.Water = float4(lerp(thick, depth, surface), lerp(rowFlow, flow, surface), In.Kind);
    return Out;
}
