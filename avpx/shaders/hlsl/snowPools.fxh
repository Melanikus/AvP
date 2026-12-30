// snowPools.fxh: THE SNOW'S POOLS AND MOUNDS, with their shoulder, gate and lift and the card's depth read, in one place. Written 2026-12-22 for the AvP port (the rain and snow proof of concept).
//
// Thin snow lies in POOLS on the floor that grow and join as it deepens: a fixed noise over the world (spotNoise) against the snow's depth. Where the
// depth is over the noise there is snow, so the lowest places of the noise are white first. The same file then says how the card's depth, flow and a
// pool's level are read at a place, and how high the drawn snow or water stands there. Everything that must meet that top reads this one file, so they
// are the same sums and no step or gap shows where two meet: the ground's corners (floodSnowGround.vsh) and pixels (floodSnowSnow.psh), the side snow
// (floodSnowWall.psh), the curtain (floodSnowCurtain.psh, and its corners through snowStream.fxh), the one water surface (waterSurface.psh, and its
// corners through waterSurface.fxh), the rain (rain.vsh) and the look under the water (underwaterTone.psh).
// READ FIRST: the pools (PoolOver, MoundHeight, FilmHeight), then the card's depth on a place's own ground (ReadCardDepthOnGroundShares), then the
// pool's level (WaterTopOfFour), then the drawn tops (GroundLift for snow, WaterGroundLift for water).
// The pool's outline is drawn at each pixel, not laid straight across the triangles (the edges of what is
// drawn are smoothed by the pixels, not by balls laid along them): the noise and the depth change smoothly, so the outline is a smooth curve wherever it runs.
// The cornice's shader (floodSnowCornice.vsh) has its own copy of these sums (the same ones): the cornice is off (flood_snow_draw.cpp kDrawDrapes), and
// it should read this file when it is turned on again.

#ifndef SNOW_POOLS_FXH
#define SNOW_POOLS_FXH

#include "snowSound.fxh"   // a number that can be trusted (SoundOr, Sound)

// a number from 0 to 1 for each place p, the same every time
float hash(float2 p)
{
    return frac(sin(dot(p, float2(127.1f, 311.7f))) * 43758.5453f);
}

// a smooth noise, 0 to 1: the hashes of the whole-number places round p, blended with smooth steps
float valueNoise(float2 p)
{
    float2 i = floor(p);
    float2 f = frac(p);
    f = f * f * (3.0f - 2.0f * f);
    return lerp(lerp(hash(i), hash(i + float2(1.0f, 0.0f)), f.x), lerp(hash(i + float2(0.0f, 1.0f)), hash(i + float2(1.0f, 1.0f)), f.x), f.y);
}

// the same noise and how fast it changes at p (along each way, per unit of p): the smooth steps' own change, 6 f (1 - f), times the blend's
float valueNoiseAndSlope(float2 p, out float2 slope)
{
    float2 i = floor(p);
    float2 f = frac(p);
    float2 u = f * f * (3.0f - 2.0f * f);
    float2 du = 6.0f * f * (1.0f - f);
    float a = hash(i), b = hash(i + float2(1.0f, 0.0f)), c = hash(i + float2(0.0f, 1.0f)), d = hash(i + float2(1.0f, 1.0f));
    float k = a - b - c + d;
    slope = du * float2(b - a + k * u.y, c - a + k * u.x);
    return lerp(lerp(a, b, u.x), lerp(c, d, u.x), u.y);
}

// a number from 0 to 1 for each place p in three ways, the same every time
float hash3(float3 p)
{
    return frac(sin(dot(p, float3(127.1f, 311.7f, 74.7f))) * 43758.5453f);
}

// a smooth noise in three ways, 0 to 1: the hashes of the eight whole-number places round p, blended with smooth steps (valueNoise, one way more)
float valueNoise3(float3 p)
{
    float3 i = floor(p);
    float3 f = frac(p);
    f = f * f * (3.0f - 2.0f * f);
    float lowZ = lerp(lerp(hash3(i), hash3(i + float3(1.0f, 0.0f, 0.0f)), f.x), lerp(hash3(i + float3(0.0f, 1.0f, 0.0f)), hash3(i + float3(1.0f, 1.0f, 0.0f)), f.x), f.y);
    float highZ = lerp(lerp(hash3(i + float3(0.0f, 0.0f, 1.0f)), hash3(i + float3(1.0f, 0.0f, 1.0f)), f.x), lerp(hash3(i + float3(0.0f, 1.0f, 1.0f)), hash3(i + float3(1.0f, 1.0f, 1.0f)), f.x), f.y);
    return lerp(lowZ, highZ, f.z);
}

// THE FACES' FIXED SNOW NOISE at a world place (x, y, z in mm), 0 to 1: the side snow's patches on the walls and steep faces (floodSnowWall.psh). It is the
// world's own, in three ways, not the face's (along it and up it): two faces that meet at a seam read the same noise there, so a wall's ice patch carries on
// across the seam to the next face, as one puddle shared by two faces. Two sizes, about 3 m and 1.2 m, weighed as spotNoise's two largest (0.55 and 0.30, made to add up to 1), stretched to fill 0 to 1 the same
// way; the ground's third size (0.5 m) is left out, as each size here takes eight reads, not four. Its spread is close to spotNoise's (one more blend,
// one size less), so the patches are the same kind, in other places
float faceNoise(float3 world)
{
    float n = 0.65f * valueNoise3(world / 3000.0f) + 0.35f * valueNoise3(world / 1200.0f + float3(17.3f, 5.1f, 9.7f));
    return saturate((n - 0.2f) / 0.6f);
}

// THE WORLD'S FIXED SNOW NOISE at (x, z) in mm, 0 to 1: three sizes (about 3 m, 1.2 m, 0.5 m), stretched to fill 0 to 1
float spotNoise(float2 xz)
{
    float n = 0.55f * valueNoise(xz / 3000.0f) + 0.30f * valueNoise(xz / 1200.0f + float2(17.3f, 5.1f)) + 0.15f * valueNoise(xz / 500.0f + float2(3.7f, 11.9f));
    return saturate((n - 0.2f) / 0.6f);
}

// the same noise, and how fast it changes per mm BEFORE it is held to 0 to 1 (the vertex shader's gate: where the noise is held at 0 its own change
// reads 0, though a few cm on it rises; the change before the hold says how fast it can rise there)
float spotNoiseAndSlope(float2 xz, out float2 slope)
{
    float2 s1, s2, s3;
    float n = 0.55f * valueNoiseAndSlope(xz / 3000.0f, s1) + 0.30f * valueNoiseAndSlope(xz / 1200.0f + float2(17.3f, 5.1f), s2) +
              0.15f * valueNoiseAndSlope(xz / 500.0f + float2(3.7f, 11.9f), s3);
    slope = (0.55f / 3000.0f * s1 + 0.30f / 1200.0f * s2 + 0.15f / 500.0f * s3) / 0.6f;
    return saturate((n - 0.2f) / 0.6f);
}

// the three-way noise (valueNoise3) and how fast it changes at p along x, y and z: valueNoiseAndSlope's sums, one way more. The water's ripples read it at
// the pixel's own world place, so they lie on a bank as on a floor, with no stretch down a slope, and carry on from one face to the next
float valueNoise3AndSlope(float3 p, out float3 slope)
{
    float3 i = floor(p);
    float3 f = frac(p);
    float3 u = f * f * (3.0f - 2.0f * f);
    float3 du = 6.0f * f * (1.0f - f);
    float a = hash3(i), b = hash3(i + float3(1.0f, 0.0f, 0.0f)), c = hash3(i + float3(0.0f, 1.0f, 0.0f)), d = hash3(i + float3(1.0f, 1.0f, 0.0f));
    float e = hash3(i + float3(0.0f, 0.0f, 1.0f)), g = hash3(i + float3(1.0f, 0.0f, 1.0f)), h = hash3(i + float3(0.0f, 1.0f, 1.0f)), k = hash3(i + float3(1.0f, 1.0f, 1.0f));
    float lowLow = lerp(a, b, u.x), highLow = lerp(c, d, u.x), lowHigh = lerp(e, g, u.x), highHigh = lerp(h, k, u.x);   // along x, at y 0 and 1, z 0 and 1
    float low = lerp(lowLow, highLow, u.y), high = lerp(lowHigh, highHigh, u.y);                                         // then along y, at z 0 and 1
    slope.x = du.x * lerp(lerp(b - a, d - c, u.y), lerp(g - e, k - h, u.y), u.z);
    slope.y = du.y * lerp(highLow - lowLow, highHigh - lowHigh, u.z);
    slope.z = du.z * (high - low);
    return lerp(low, high, u.z);
}

// HOW FAR OVER THE POOL'S LINE a place is: depth the snow's depth there (mm), noise spotNoise's; hold 1 on flat ground, 0 on a steep floor (past 45
// degrees), where an even thin coat lies as soon as any snow does. scale: the depth (mm) at which the line is fully passed: snow's 120, water's a few mm
// (card_material.h poolDepth: a puddle shows where a few mm of water lie over the noise's low places, and the puddles join as it deepens)
static const float kSnowPoolDepth = 120.0f;

float PoolOverScaled(float depth, float noise, float hold, float scale)
{
    return saturate(depth / scale) * 1.2f - noise * hold;
}

float PoolOver(float depth, float noise, float hold)
{
    return PoolOverScaled(depth, noise, hold, kSnowPoolDepth);
}

// THE POOL'S LINE: a place is snow where PoolOver is over this (a little over 0, so at 0 mm of depth nothing is, even where the noise is 0)
static const float kPoolLine = 0.05f;

// HOW HIGH THE SNOW'S TOP STANDS over its floor (mm) where the depth is `depth` (mm) and the place is `over` its pool's line (PoolOver, with or without
// the hold). A thin pool's middle stands about 2.4 times the depth (rounder and taller: the mounds gather more); deep snow stands
// not much over its own depth (600 mm of drift: about 77 cm, where 2.4 times would be 1.4 m and push through the walls and the hulls next to it). It
// rises from 0 at over 0 to its full height at 0.4, and deep snow lies in uneven heaps a few metres across
float MoundHeight(float depth, float over, float2 xz)
{
    float heap = lerp(1.0f, 0.5f + valueNoise(xz / 2600.0f + float2(31.7f, 8.3f)), saturate(depth / 250.0f));
    return (depth + 1.4f * depth / (1.0f + depth / 150.0f)) * heap * smoothstep(0.0f, 0.4f, over);
}

// THE WATER'S FILM (card_material.h): flat, no mounds and no heap: the depth over the floor, held to cap (mm), risen from 0 at the pool's line to whole at 0.2 over it. The ground's
// corners and pixels draw water with this where they draw snow with MoundHeight. 0.2, not the mounds' 0.4: once the water is as deep as the pool's scale every place is at least 0.2
// over the line (PoolOverScaled: 1.2 less a noise of at most 1), so from there the film stands as high as its water everywhere and the puddle pattern leaves no lumps in its top
float FilmHeight(float depth, float over, float cap)
{
    return min(depth, cap) * smoothstep(0.0f, 0.2f, over);
}

// THE TALL PICTURE (water_tall.h): each of the card's pictures (the depth, the cells, the flow) holds ALL the water's sheets, one under the other with one empty row between two,
// so a place on the map is a place on the tall picture, and the readers below are handed THAT place and the tall picture's size: the same sums, whichever sheet. rows: x the map's
// cells along z, y the first row of the sheet being read (0 for the ground under the sky, cellsZ + 1 for the ground under a cover), z one over the tall picture's rows, w its rows.
// With one sheet the tall picture is the map's own size (rows = cellsZ, 0, 1 / cellsZ, cellsZ) and these give the map's own uv and size. Pictures that are not the card's (the
// map's own, the fine mask, the prints, the waves' window) keep the map's uv and size.
float2 CardUvOf(float2 uv, float4 rows)
{
    return float2(uv.x, (uv.y * rows.x + rows.y) * rows.z);
}

// the tall picture's size as the readers take it: its texels across and along, and one over each. mapSize: the map's size as the shader has it (texels across and along, one over each)
float4 CardSizeOf(float4 mapSize, float4 rows)
{
    return float4(mapSize.x, rows.w, mapSize.z, rows.z);
}

// EVERY READ IS HELD TO ITS SHEET. The map's own picture is held at its edge (the sampler clamps): a tap one texel past the map's z edge reads the edge's own cell. On the tall
// picture the row past a sheet's last row is the EMPTY row (or the next sheet's first), so each reader that is handed a tall picture also takes the rows and holds the v of each of
// its taps between the middles of the sheet's first and last row, (rows.y + 0.5) x rows.z and (rows.y + rows.x - 0.5) x rows.z: the same texel as the edge's own, a max and a min
// (no pick, so right in a vertex shader too). With one sheet that is the picture's own edge, to the bit. So the empty row between two sheets is read by nobody: it is a belt.
float HoldToSheet(float v, float4 rows)
{
    return min(max(v, (rows.y + 0.5f) * rows.z), (rows.y + rows.x - 0.5f) * rows.z);
}

// WHETHER A CORNER'S WATER IS THE WAVES' WATER BY ITS LEVEL (the one water surface, waterSurface.vsh, and the grounds a sheet, floodSnowGround.vsh): 1 when the waves' sheet (firstRow: its first row in the tall pictures) has water at the corner's
// own cell, a millimetre or more, whose top stands within kWaterSameLevel of the corner's own water top (y, mm; y grows down); else 0. A doorway's pool lies on
// two sheets at one level: both sides take the waves, so the water does not tear along the doorway (as the ground under cover was given them on 2026-12-23);
// a roof's or a cellar's water at the same x and z stands metres away and does not copy them. Told by ranges, so a number that is none gives 0
static const float kWaterSameLevel = 50.0f;   // mm (ours): within this, one water

float WaterSameLevelAs(sampler2D read, sampler2D cells, float cellX, float cellZ, float firstRow, float2 oneOver, float ownTop)
{
    float4 at = float4((cellX + 0.5f) * oneOver.x, (firstRow + cellZ + 0.5f) * oneOver.y, 0.0f, 0.0f);
    float depth = tex2Dlod(read, at).r;
    float4 cell = tex2Dlod(cells, at);
    float top = cell.a - max(depth, 0.0f);

    return step(0.5f, cell.r) * step(1.0f, depth) * step(top - kWaterSameLevel, ownTop) * step(ownTop, top + kWaterSameLevel);
}

// WHETHER THE WAVES BODIES MAKE LIE ON A CORNER OF THE GROUNDS A SHEET (floodSnowGround.vsh): 1 when the draw's own sheet is the waves' (its first row
// drawFirstRow is theirs, wavesFirstRow), or when the corner's water stands at the waves' sheet's water's level in one of the FOUR CELLS NEAREST it (a doorway's
// pool: WaterSameLevelAs); else 0. Four, not its own: the grounds a sheet are shared out cell by cell, so two sheets' meshes meet on a cell's side, each with a
// corner there, and the cell floor() picks for a corner on the line may be the room's side, whose first sheet is the roof: asked of one cell, the room's corner
// would stay still while the yard's rose, and the water would tear along the doorway. Asked only for a corner of another sheet (the reads are a branch).
// mapUv: the corner's place on the map, 0 to 1; mapCells: the map's cells across and along. A row that is none counts as another sheet's, and the level decides
float WaterWavesHere(sampler2D read, sampler2D cells, float2 mapUv, float2 mapCells, float drawFirstRow, float wavesFirstRow, float2 oneOver, float ownTop)
{
    float sameSheet = step(drawFirstRow, wavesFirstRow + 0.5f) * step(wavesFirstRow - 0.5f, drawFirstRow);
    float same = 0.0f;

    [branch] if (sameSheet < 0.5f)
    {
        float2 low = floor(mapUv * mapCells - 0.5f);
        float2 most = max(mapCells - 1.0f, 0.0f);
        float2 a = clamp(low, 0.0f, most), b = clamp(low + 1.0f, 0.0f, most);

        same = max(max(WaterSameLevelAs(read, cells, a.x, a.y, wavesFirstRow, oneOver, ownTop), WaterSameLevelAs(read, cells, b.x, a.y, wavesFirstRow, oneOver, ownTop)),
                   max(WaterSameLevelAs(read, cells, a.x, b.y, wavesFirstRow, oneOver, ownTop), WaterSameLevelAs(read, cells, b.x, b.y, wavesFirstRow, oneOver, ownTop)));
    }

    return max(sameSheet, same);
}

// THE CARD'S DEPTH (mm) at uv (0 to 1 across the map), as every snow shader reads it: blended from its four nearest texels by hand. A card reads a
// picture of 32-bit numbers by the nearest texel only, whatever filter is asked, and then every place in a cell would take that cell's one value: the
// snow would stand in 1 m steps. pic: the card's depth (snow_card_draw.cpp AvPxSnowCard_Read); size: its texels across and along, and one over each.
// The ground's corners (floodSnowGround.vsh) and pixels (floodSnowSnow.psh) and the dusty stream's landing (snowStream.fxh) read it with this, or with ReadCardDepthOnGround below, which
// leaves out the cells that are not on the place's own floor. The plain one stays for a read that has no floor to hold it to
float ReadCardDepth(sampler2D pic, float2 uv, float4 size, float4 rows)
{
    float2 t = uv * size.xy - 0.5f;
    float2 f = frac(t);
    float2 low = (t - f + 0.5f) * size.zw;
    float vLow = HoldToSheet(low.y, rows), vHigh = HoldToSheet(low.y + size.w, rows);   // (each tap held to the sheet: HoldToSheet says why)
    float a = tex2Dlod(pic, float4(low.x, vLow, 0.0f, 0.0f)).r;
    float b = tex2Dlod(pic, float4(low.x + size.z, vLow, 0.0f, 0.0f)).r;
    float c = tex2Dlod(pic, float4(low.x, vHigh, 0.0f, 0.0f)).r;
    float d = tex2Dlod(pic, float4(low.x + size.z, vHigh, 0.0f, 0.0f)).r;
    return lerp(lerp(a, b, f.x), lerp(c, d, f.x), f.y);
}

// THE JOIN OF THE WATER'S TWO SHEETS (2026-12-23: at a doorway and at a stair's top the two sheets looked
// disconnected, and the join must work at every way in). The water has two sheets (water_under_cover.h): the ground under the sky and the ground under a cover, each
// with its own pictures and its own mesh. Where the two meet (a doorway, a deck's edge, a stair's top: every way in) each mesh worked its height out from its
// own sheet alone, the yard's pool on one side and the room's film on the other: a step along the line, whatever the floor.
// So the SECOND sheet's read picture carries a GHOST in every cell that has no ground of its own there and whose first-sheet cell is a pair's partner of a
// second-sheet place (snowCardRead.psh writes it each frame: that cell's own water and second number from the first sheet's read, and its third number 0.5;
// the second sheet's cells picture already holds the first sheet's ground in such a cell). A ghost counts as a cell with a ground. And where a ghost is among
// the four cells round a place, the cells that are NO ghost keep only a share of their weight: none while the place lies on the ghost's own square (half a cell
// round its middle: the line where the meshes meet is its side), all of it from half a cell off, evenly between; the ghosts keep theirs. ON THE LINE the second
// sheet therefore reads the yard's cells alone, at the very weights the yard's own mesh reads them with: one height, one depth, to the bit. Half a cell in it
// is itself, and between the two the water comes from the one to the other.
// A GHOST ON ANOTHER FLOOR HOLDS NOTHING BACK (nearness: how much the ghost's ground is the place's own floor): a yard 3 m over a stairwell's floor is a
// fall's top, and the floor below keeps its own water right up to the line.
// Only a pair's partner is a ghost, so none shows through a wall or a shut door's face (the table makes no pair across either). What it leaves, said: at a
// doorway's jamb the yard's own mesh also reads the yard's cell in front of the wall, which is no ghost: half the difference of two neighbouring yard cells, at
// that one point. A picture of one number a texel reads 1 for the third number: no ghost, as before.
// water_level_read.h AvPxLevel_AtAJoin is the same sum, run by tests/water_level_read_test.cpp
static const float kPoolOwn = 250.0f;                         // mm (chosen): a cell whose ground lies this near the place's own floor, and less by twice that, is on the place's OWN floor

float4 GhostCells(float4 third)
{
    return step(0.25f, third) * step(third, 0.75f);
}

// (across: the four cells' bilinear weights; f: the place's fraction between their middles; ghost: 1 for each that is a ghost; nearness: how much each lies on the place's own floor)
float4 AcrossAtAJoin(float4 across, float2 f, float4 ghost, float4 nearness)
{
    // EACH OF THE FOUR WRITTEN OUT BY ITSELF, AND WHY (2026-12-23). Written as two vectors of four (the place's x against 0, 1, 0, 1 and its z against 0, 0, 1, 1)
    // and their greater, the compiler the GAME uses (Microsoft's D3DX, which compiles these files each time the game starts) worked out the first three cells'
    // distances and set the FOURTH's to nothing: read in its own listing of the code, in the corners' reader and in the pixels' alike; the newer compiler the
    // files are checked with makes all four. A ghost at the fourth cell (toward +x and +z) then counted as if the place lay on its square everywhere among the
    // four: the second sheet read the ghost alone from the cells' side right to its own cell's middle and dropped to its own water there, a cliff where a ramp
    // was written: a step was still there. So the four are four separate sums, which that compiler keeps.
    float lowX = abs(f.x) - 0.5f, highX = abs(f.x - 1.0f) - 0.5f, lowZ = abs(f.y) - 0.5f, highZ = abs(f.y - 1.0f) - 0.5f;
    float4 away;                                                         // 0 on a cell's own square, 1 from half a cell off it

    away.x = saturate(2.0f * max(max(lowX, lowZ), 0.0f));
    away.y = saturate(2.0f * max(max(highX, lowZ), 0.0f));
    away.z = saturate(2.0f * max(max(lowX, highZ), 0.0f));
    away.w = saturate(2.0f * max(max(highX, highZ), 0.0f));
    float4 each = lerp(1.0f, away, ghost * saturate(nearness));         // what each cell lets the others keep: all of it unless it is a ghost on the place's floor
    float own = min(min(each.x, each.y), min(each.z, each.w));
    return across * lerp(own, 1.0f, ghost);
}

// THE CARD'S DEPTH ON ITS OWN GROUND (the ground's snow runs full up to a rock's foot): ReadCardDepth blends four cells plain, so at a rock's foot it averages the floor's cell with
// the rock's own cell, which sheds its snow, and the foot reads about half. Here each of the four texels counts only as much as its cell's GROUND lies near the place's own floor PLANE carried
// to that cell: the cells picture's fourth number is each cell's ground y (snow_card_draw.cpp AvPxSnowCard_Cells; snowCard.fxh: r open, g share, b hold, a ground), the same units as the floors'
// (mm, y down). The plane, not the place's own y alone, so on a uniform slope every cell is on it and the four blend as before (a 1 m step on a 26 to 45 degree floor is 0.5 to 1 m of y), while a
// rock's own cell, metres off the plane, drops out. The weight is soft, 1 on the plane down to 0 at kSameGround off it. floorY: the floor's y at the place (mm); down: the floor's change of y
// over a metre along x and z (the corners' Down: mm of y a metre, y down, so its slope is Down x 0.001; a wall's foot and the stream's landing pass 0, a flat foot); cellMm: the map's cell
// (mm). With none of the four on the plane (the weights come to nothing), or use under half (the picture isn't there, or isn't the map's size), the plain read.
// Keep every shader that reads the card's depth on this one (the ground's corners and pixels, the side snow's, the stream's landing), or two of them lift to different heights.
// A FLOOR STANDING OVER ITS CELL'S GROUND (use 2: the water's ground under cover; 2026-12-23: a rail's top, a T upside down, flooded
// as soon as the water rose over its lower part). Under cover a cell's ground is one floor and the cell's other floors of that ground are laid too: a stair's other
// treads, and with them a rail's top or a kerb half a metre over the bed. A cell's depth is its water OVER ITS GROUND. Where a pool may stand in the cell (the read
// picture's second number), a floor standing over that ground has only what stands over the floor too: the depth less the floor's height over the ground, nothing
// until the pool has risen past it. Where the cell's water runs off (a stair), every floor in it has the running film, as it had. The ground's own small unevenness
// (kGroundUneven: the water's relief, a few cm either way) is no height over it. Not asked of the ground under the sky (use 1), whose floors are their cells' own
// grounds, nor of snow. tests/water_level_read_test.cpp runs these sums too (water_level_read.h AvPxLevel_DepthOnGround)
static const float kSameGround = 500.0f;   // mm (chosen): a cell whose ground is this far off the place's floor plane counts for nothing, half as far for half
static const float kGroundUneven = 60.0f;  // mm (chosen): a floor this little over its cell's ground is on it (the water's relief is 50 either way)

// share, corner: THE SHARES THE FOUR CELLS WERE COUNTED BY (they add up to 1) and the first of the four's place on the picture: handed back so that the water's
// FLOW is blended from the same four cells by the very same shares (ReadCardFlowByShares, below): where the depth comes from a ghost the flow does, where a
// roof's cell counts for nothing in the depth it counts for nothing in the flow, and the two are never out of step
float ReadCardDepthOnGroundShares(sampler2D pic, sampler2D cells, float2 uv, float4 size, float4 rows, float floorY, float2 down, float cellMm, float use, out float4 share, out float2 corner)
{
    float2 t = uv * size.xy - 0.5f;
    float2 f = frac(t);
    float2 low = (t - f + 0.5f) * size.zw;
    float vLow = HoldToSheet(low.y, rows), vHigh = HoldToSheet(low.y + size.w, rows);   // (each tap held to the sheet: HoldToSheet says why)
    float4 at[4] = { float4(low.x, vLow, 0.0f, 0.0f), float4(low.x + size.z, vLow, 0.0f, 0.0f), float4(low.x, vHigh, 0.0f, 0.0f), float4(low.x + size.z, vHigh, 0.0f, 0.0f) };
    float4 read0 = tex2Dlod(pic, at[0]), read1 = tex2Dlod(pic, at[1]), read2 = tex2Dlod(pic, at[2]), read3 = tex2Dlod(pic, at[3]);
    float4 depth = float4(read0.r, read1.r, read2.r, read3.r);
    float4 across = float4((1.0f - f.x) * (1.0f - f.y), f.x * (1.0f - f.y), (1.0f - f.x) * f.y, f.x * f.y);   // the bilinear weights

    share = across;
    corner = low;

    if (use < 0.5f)
    {
        return dot(across, depth);
    }

    // each tap's cell middle lies (tap - f) cells from the place: along x for taps a and c at 0 and b and d at 1, along z for a and b at 0 and c and d at 1
    float4 offsetX = float4(-f.x, 1.0f - f.x, -f.x, 1.0f - f.x) * cellMm;
    float4 offsetZ = float4(-f.y, -f.y, 1.0f - f.y, 1.0f - f.y) * cellMm;
    float4 expected = floorY + (down.x * offsetX + down.y * offsetZ) * 0.001f;   // the floor plane's y at each cell middle
    float4 ground = float4(tex2Dlod(cells, at[0]).a, tex2Dlod(cells, at[1]).a, tex2Dlod(cells, at[2]).a, tex2Dlod(cells, at[3]).a);

    // A FLOOR STANDING OVER ITS CELL'S GROUND (above): where a pool may stand, only what stands over the floor too
    if (use > 1.5f)
    {
        float4 stands = saturate(float4(read0.g, read1.g, read2.g, read3.g));
        float4 over = max(ground - expected - kGroundUneven, 0.0f);   // how far the floor stands over each cell's ground (y grows down: over is a smaller y)

        depth = lerp(depth, max(depth - over, 0.0f), stands);
    }

    // THE JOIN (above): a ghost by how much its ground is the place's own floor (kPoolOwn, as the level's read has it: whole within a riser of it)
    across = AcrossAtAJoin(across, f, GhostCells(float4(read0.b, read1.b, read2.b, read3.b)), saturate(2.0f - abs(ground - expected) / kPoolOwn));

    float plain = dot(across, depth);
    float4 weight = across * saturate(1.0f - abs(ground - expected) / kSameGround);
    float sum = dot(weight, 1.0f);

    // (divided by no less than the least it is asked with: the game's compiler makes "a / sum, or plain" a plain sum x (1 / sum) mixed in by 0 or 1, which is
    // right only where 1 over nothing is the largest number, as Direct3D 9 has it; where it is endless the result would be none: tests/compiled_shader_rows_test.cpp)
    share = sum > 0.001f ? weight / max(sum, 0.001f) : across;
    return sum > 0.001f ? dot(weight, depth) / max(sum, 0.001f) : plain;
}

// (the same, for a reader that wants the depth alone)
float ReadCardDepthOnGround(sampler2D pic, sampler2D cells, float2 uv, float4 size, float4 rows, float floorY, float2 down, float cellMm, float use)
{
    float4 share;
    float2 corner;

    return ReadCardDepthOnGroundShares(pic, cells, uv, size, rows, floorY, down, cellMm, use, share, corner);
}

// THE WATER'S FLOW AT A PLACE (2026-12-24), from the flow picture (snowCardFlow.psh: a texel a cell, its net outflow in the last step along x and along z, mm of
// depth; a ghost's cell holds the first sheet's): the four cells round the place blended by the shares their DEPTH was blended by (ReadCardDepthOnGroundShares:
// the join's shares where a ghost is among them, and each cell only as much as its ground is the place's own floor). Divided by the depth and times the cell
// over the step (FluxLook.y) it is the water's speed in mm a second. Before this the flow was blended plain from each sheet's own flux picture, where a ghost's
// cell and a roof's cell beside a doorway hold another water's flow or none: the last half cell before a way in faded to still, and a line of colour showed
// where the two meshes meet. water_level_read.h AvPxLevel_FlowOnGroundAt is the same sum, run by tests/water_level_read_test.cpp
float2 ReadCardFlowByShares(sampler2D flow, float2 corner, float4 size, float4 rows, float4 share)
{
    float vLow = HoldToSheet(corner.y, rows), vHigh = HoldToSheet(corner.y + size.w, rows);   // (the very taps the depth was read at: HoldToSheet says why)
    float2 a = tex2Dlod(flow, float4(corner.x, vLow, 0.0f, 0.0f)).xy;
    float2 b = tex2Dlod(flow, float4(corner.x + size.z, vLow, 0.0f, 0.0f)).xy;
    float2 c = tex2Dlod(flow, float4(corner.x, vHigh, 0.0f, 0.0f)).xy;
    float2 d = tex2Dlod(flow, float4(corner.x + size.z, vHigh, 0.0f, 0.0f)).xy;
    return share.x * a + share.y * b + share.z * c + share.w * d;
}

// THE POOL'S LEVEL (2026-12-23: the mesh follows the water's depth with no cap, as snow that can grow to the level's own height, metres and
// not half a metre): the y of the water's SURFACE at uv, mm, y grows down. A cell's surface is its ground less its water, and
// across a pool that is one level whatever the floor under it does, so a corner lifted to it (floodSnowGround.vsh) makes the pool flat, rising as it fills, and its
// shore is where the real floor comes up through that level. Blended from the four nearest cells, each counted only as much as it holds a pool's water (from
// kPoolFrom, wholly at kPoolWhole: over the film's height and the ground's small unevenness). pooled: how much of the four counted, 0 to 1; with none, the floor's own y.
// A CORNER FAR UNDER ITS CELLS' GROUND STILL RISES (2026-12-23: some corners of the mesh did not float): a cell has ONE ground, the floor its
// line landed on, and a deep basin's steep sides and pits lie metres under it inside the same cell. The first rule here left out every cell whose ground stood
// more than half a metre over the corner's own floor plane (to keep a low floor from rising to a pool on a ledge above it), so those corners stayed on their floor
// while their neighbours rose: tall thin spikes down from the water. Such a ledge's pool can't stand beside a drop anyway (its edge cells are lips and shed all they
// hold), so a cell now counts whole while its ground is up to kPoolUnder over the corner's floor, and fades out by twice that (a chosen bound, so that no corner is
// ever drawn up a whole cliff to a puddle on its top)
static const float kPoolFrom = 40.0f, kPoolWhole = 120.0f;   // mm
static const float kPoolUnder = 3000.0f;                      // mm
static const float kSkimFrom = 100.0f, kSkimWhole = 300.0f;   // mm (chosen): running water this deep starts to ride over the steps under it, and by the second rides wholly (THE RUN'S INCLINE, below)
static const float kRunWater = 0.5f;                          // mm: a cell holding less gives nothing to a run's incline
static const float kRunReach = 1500.0f, kRunPast = 2000.0f;   // mm (chosen): a cell whose ground lies further than the first off the place's floor counts less for the place's run, and from the second not at all

// WITHIN A REACH: a cell counts whole while the place lies up to `reach` under that cell's ground, and fades out by twice that. The ground's corners ask with
// kPoolUnder (ReadCardWaterTop, below). A FREE place asks with a short one (the look under the water asks where the eye is, underwaterTone.psh): an eye in a dry
// room under a roof that holds a pool lies metres under that roof's ground and must not read its pool, while at a basin's side the cell whose ground is up on
// the rim drops out by itself and the other three still say the level. What a short reach leaves out: a pit wholly inside one cell, deeper than the reach
// under all four grounds, reads as no pool.
// ONLY A CELL THAT HAS A GROUND ON THIS SHEET SAYS A LEVEL (its first number, 1: open to the sky on the first sheet, a ground under cover on the second). The
// picture read here carries each cell's water two cells out past the sheet's edge, into cells that have none of their own, so that the thin film does not drop to
// nothing at the edge. Such a cell's "ground" is not a ground of this sheet (on the second sheet it is the roof's own height, on the first whatever the map holds
// for a closed cell), and water carried into it at a pool's depth gave a level metres off: the corners near it rose to the roof. Seen in a run under a deck and in
// a bunker: slabs of water on end, and a sheet at the ceiling over a floor holding 2 mm.
// THE PLACE'S OWN FLOOR FIRST (2026-12-23: water climbed a wall at high flood rates). In a channel beside a
// platform a metre higher, at a high rate, the platform's own cells hold a pool's depth too, and its ground is within the reach: a corner in the channel within a cell
// of the platform read a blend of the two levels, and the channel's surface climbed to the platform's as a ramp one cell wide. So the cells with a pool whose ground
// lies near the place's own floor (kPoolOwn) are asked first, and when any counts the level is theirs alone: the channel's water is flat to the platform's wall. Only
// when none does are other cells asked, and then it matters WHICH WAY the other cell's ground lies (below).
// A POOL ON A GROUND OVER THE PLACE IS NOT THE PLACE'S, WHEN ITS OWN FLOOR IS AMONG THE FOUR (2026-12-23). A room's floor beside a window's sill, a yard beside a
// low roof: the sill or the roof holds a pool of its own a metre or three over the floor, the floor's own cells hold a film or nothing, and the rule above found
// no pool on the place's own floor, so it asked every cell within the reach and the floor's corners rose to the water on the sill: a sheet of water with no depth
// of its own, standing in the room at the sill's height, with a wall of water on end where it stopped a cell further in. What tells that from a basin's side is
// already in the four cells: beside the sill ONE OF THEM IS THE PLACE'S OWN FLOOR (its ground lies near the place's, pool or no pool), and that cell says by
// holding no pool that the place is dry. In a basin's steep side or a pit inside a cell none of the four is: every ground is metres over the place. So:
//   1. cells with a pool on the place's own floor: theirs alone (the rule above);
//   2. else, when any of the four is the place's own floor, pooled or not: only cells whose ground lies no higher than the place's floor (a pool lower down a
//      sloping shore, whose level may still stand over the place: the shore's corners rise to it and the shoreline has no notch);
//   3. else (no own floor among them: a basin's side, a pit): the cells within the reach, as before; there the four say one pool's level anyway. ONLY WHEN THE
//      CELL THE PLACE LIES IN HAS A GROUND ON THIS SHEET: a pit lies inside its pool's own cell. A place in a cell with no ground here (the strip of a room's floor
//      along a wall, in a cell whose middle is inside the wall) has no water of its own under it, and takes a level only by 1 and 2, from a neighbour on its own
//      floor: asked by the reach it rose to the water on the roof of the next cell, a sheet from the floor to the lintel across a doorway.
// What these do not reach: a place whose own cell HAS a ground on the sheet, and it is another floor's, over it (a room's floor in the cell a window's sill
// took). By the cells alone that is a pit. AN OPEN CASE: the one water surface lays every floor whole, and a corner takes as its own place the place in its
// cell whose ground is nearest its floor, within a metre (water_corner_places.h, rule 1). So a room floor's strip under a sill up to a metre high is given the
// sill's place, and the reach (3 above) can lift it to the sill's pool
// WATER THAT RUNS OFF IS NO POOL, AND A RUN HAS AN INCLINE (2026-12-23: the water was drawn as discontinuous slabs; on a stair it
// is a stream, a raised water floor continuous on the steps, following them in light rain and becoming a slightly bumpy, deeper river as it moves down).
// A stair's cell holds the water crossing it, tens of millimetres in a downpour, and by its depth alone it read as a pool: every tread in that metre
// was drawn at the cell's ONE level, a flat slab cutting through four steps, and the next cell's slab a metre lower. So the picture read here carries a SECOND
// number a cell (snowCardRead.psh works it out each frame from the water itself): 1 where a pool may stand, 0 where the water RUNS OFF: some neighbour's surface
// lies under this cell's ground, so nothing holds the water here; between the two while the pool below is rising past that ground, so nothing changes in one
// frame. (A picture with one number a texel reads 1 for the second: every cell may hold a pool, as before.)
//   - a cell that runs off says NO level of its own: its water is a film on each floor at that floor's own height (a tread, and the skirt up its riser);
//   - but it gives its ground and its depth to THE RUN'S INCLINE: over the four cells that hold water, when one of them runs off, the grounds and the depths
//     blended by the place's weights: the slope of the stair itself (each cell's ground is a tread, a metre on) raised by the water on it, with no step from cell
//     to cell. A place rises toward it by a share that comes with the depth OF THE RUNNING WATER (not of a pool standing beside it: a tank over a damp floor
//     would lift the floor): none under kSkimFrom (the water still falls step to step, and every step shows), whole by kSkimWhole (it rides over the nosings:
//     one sloping sheet), never under its own film;
//   - ONLY WHERE THE PLACE'S OWN FLOOR LIES NEAR THE BLENDED GROUND (kPoolOwn, as "its own floor" above): every tread of a stair does. A dry floor under a sill
//     whose water runs off into the room lies metres under it and is refused: no sheet on end;
//   - AND A POOL ON THE PLACE'S OWN FLOOR STILL DECIDES, by its share: of the cells that hold a pool and the cells that run off on the place's own floor, the
//     share that is a pool ON that floor. All of it: the pool's level alone (a channel beside a platform that runs off into it keeps its flat level to the wall).
//     Part of it: between the two, so a hall's water comes DOWN to the run over its last cell before a stair (the drawdown at any spill), and at a stair's foot
//     the river's sheet meets the pool's level over the last treads, with no wall of water either way. A level said by a pool that is NOT on the place's own
//     floor (a basin's side, the reach) is kept as it was, whatever runs off beside it.
// The by-depth share is by the depth alone, not by where the blended ground lies against the steps: each cell's ground is the tread under the cell's middle,
// wherever along the tread that falls, so the line through them can run along the top of the steps as well as through their middle, and "the line plus any
// water" would lift a whole stair onto a ramp in a drizzle on the one stair and a step late on another.
// tests/water_level_read_test.cpp runs these sums (water_level_read.h has them again for the processor, line for line) and holds the numbers the two share
// THE SUM OF A PLACE'S FOUR CELLS (split out 2026-12-24, unchanged, for the one water surface): everything ReadCardWaterTopWithin works out once it HAS its four
// cells: the level, the run's incline and which of them decides (the long note above). Whoever gathers the four hands them over: read by the map's uv and a
// sheet's rows, with the ghosts (ReadCardWaterTopWithin, below), or by the names of a corner's own places (waterSurface.fxh). One sum, so the two cannot differ.
// depth, stands, ground: each cell's water (mm), how much a pool may stand there (0 to 1) and its ground's y; itsOwn: 1 where the cell is one this place may read;
// across: the four weights; nearItsFloor: how much each cell's ground is the place's own floor; itsCellHasAGround: 1 when the cell the place lies in is one of them
float WaterTopOfFour(float4 depth, float4 stands, float4 ground, float4 itsOwn, float4 across, float4 nearItsFloor, float itsCellHasAGround, float floorY, float reach, out float pooled)
{
    float4 under = max(floorY - ground, 0.0f);   // how far the corner's floor lies under each cell's ground (y grows down: under is a larger y)
    float4 holdsAPool = across * itsOwn * stands * smoothstep(kPoolFrom, kPoolWhole, depth);
    float4 onItsOwnFloor = holdsAPool * nearItsFloor;
    float itsOwnFloorIsHere = dot(across * itsOwn, nearItsFloor);   // pooled or not
    float4 noHigherThanIt = holdsAPool * saturate(2.0f - under / kPoolOwn);
    float4 withinTheReach = holdsAPool * saturate(2.0f - under / max(reach, 1.0f));
    float4 weight = dot(onItsOwnFloor, 1.0f) > 0.0001f ? onItsOwnFloor : (itsOwnFloorIsHere > 0.0001f ? noHigherThanIt : withinTheReach * itsCellHasAGround);
    pooled = dot(weight, 1.0f);

    float top = pooled > 0.0001f ? dot(weight, ground - depth) / max(pooled, 0.0001f) : floorY;   // (never divided by nothing: ReadCardDepthOnGround's last line says why)

    // THE RUN'S INCLINE (above): only when one of the four that hold water runs off
    // (only cells within the run's reach of the place's floor: a roof's own cell, wet in any rain and metres over the yard beside it, is not of the yard's run;
    // counted, it pulled the line's ground up to the roof and the incline died beside every cover. A stair as steep as 45 degrees is within it)
    float4 wet = across * itsOwn * step(kRunWater, depth) * saturate((kRunPast - abs(floorY - ground)) / (kRunPast - kRunReach));
    float runs = dot(wet, 1.0f - stands);
    float wetSum = max(dot(wet, 1.0f), 0.000001f);
    float lineGround = dot(wet, ground) / wetSum, lineDepth = dot(wet, depth) / wetSum;
    float nearTheLine = saturate(2.0f - abs(floorY - lineGround) / kPoolOwn);
    float runDepth = dot(wet * (1.0f - stands), depth) / max(runs, 0.000001f);   // how deep the RUNNING water is: that says whether it rides over its steps; a pool standing beside it says nothing of that
    float inclineLift = max(floorY - (lineGround - lineDepth), 0.0f) * smoothstep(kSkimFrom, kSkimWhole, runDepth) * nearTheLine;
    float levelLift = max(floorY - top, 0.0f) * saturate(pooled * 64.0f);   // (what the level above lifts a ground corner by: WaterGroundLift's own sum)
    float onItsFloor = dot(onItsOwnFloor, 1.0f);
    float runsOnItsFloor = dot(wet * (1.0f - stands), nearItsFloor);
    float4 poolHere = across * itsOwn * stands * step(kPoolFrom, depth);   // (by how much a pool may stand, not by how deep it is: a shallow pool's share is its own, or a cell going under would stay a run until its last millimetre)
    float poolsShare = onItsFloor > 0.0001f ? saturate(dot(poolHere, nearItsFloor) / max(dot(poolHere, 1.0f) + runsOnItsFloor, 0.000001f)) : 0.0f;
    // (its own pool's level comes in as that pool passes a pool's depth, over the first few millimetres past kPoolFrom as it always did, by the pools' own depth
    // alone and not by how much of the place they are: 64 times the mean of how much each holds a pool)
    float poolComesIn = saturate(64.0f * onItsFloor / max(dot(across * itsOwn * stands, nearItsFloor), 0.000001f));
    float itsOwnLevel = onItsFloor > 0.0001f ? max(floorY - top, 0.0f) * poolComesIn : 0.0f, anothersLevel = onItsFloor > 0.0001f ? 0.0f : levelLift;
    float lift = max(anothersLevel, lerp(inclineLift, itsOwnLevel, poolsShare));
    bool rides = runs > 0.0001f && abs(lift - levelLift) > 0.001f;

    pooled = rides ? 1.0f : pooled;
    return rides ? floorY - lift : top;
}

float ReadCardWaterTopWithin(sampler2D pic, sampler2D cells, float2 uv, float4 size, float4 rows, float floorY, float reach, out float pooled)
{
    float2 t = uv * size.xy - 0.5f;
    float2 f = frac(t);
    float2 low = (t - f + 0.5f) * size.zw;
    float vLow = HoldToSheet(low.y, rows), vHigh = HoldToSheet(low.y + size.w, rows);   // (each tap held to the sheet: HoldToSheet says why)
    float4 at[4] = { float4(low.x, vLow, 0.0f, 0.0f), float4(low.x + size.z, vLow, 0.0f, 0.0f), float4(low.x, vHigh, 0.0f, 0.0f), float4(low.x + size.z, vHigh, 0.0f, 0.0f) };
    float4 read0 = tex2Dlod(pic, at[0]), read1 = tex2Dlod(pic, at[1]), read2 = tex2Dlod(pic, at[2]), read3 = tex2Dlod(pic, at[3]);
    float4 depth = float4(read0.r, read1.r, read2.r, read3.r);
    float4 stands = saturate(float4(read0.g, read1.g, read2.g, read3.g));   // 1 where a pool may stand, 0 where the water runs off, between while the pool below rises past the cell's ground (the picture's second number)
    float4 cell0 = tex2Dlod(cells, at[0]), cell1 = tex2Dlod(cells, at[1]), cell2 = tex2Dlod(cells, at[2]), cell3 = tex2Dlod(cells, at[3]);
    float4 ground = float4(cell0.a, cell1.a, cell2.a, cell3.a);
    float4 ghost = GhostCells(float4(read0.b, read1.b, read2.b, read3.b));     // THE JOIN (above): the other sheet's cell across a way in
    float4 itsOwn = max(step(0.5f, float4(cell0.r, cell1.r, cell2.r, cell3.r)), ghost);   // 1 where the cell has a ground on this sheet, or is a ghost
    float4 nearItsFloor = saturate(2.0f - abs(floorY - ground) / kPoolOwn);
    float4 across = AcrossAtAJoin(float4((1.0f - f.x) * (1.0f - f.y), f.x * (1.0f - f.y), (1.0f - f.x) * f.y, f.x * f.y), f, ghost, nearItsFloor);
    float2 inTheHigher = step(0.5f, f);   // along x and along z: 1 where the place lies in the higher of the two cells read that way
    float4 liesIn = float4((1.0f - inTheHigher.x) * (1.0f - inTheHigher.y), inTheHigher.x * (1.0f - inTheHigher.y), (1.0f - inTheHigher.x) * inTheHigher.y, inTheHigher.x * inTheHigher.y);
    float itsCellHasAGround = dot(liesIn, itsOwn);
    return WaterTopOfFour(depth, stands, ground, itsOwn, across, nearItsFloor, itsCellHasAGround, floorY, reach, pooled);
}

// (the ground's corners: a cell counts up to kPoolUnder over the corner's floor)
float ReadCardWaterTop(sampler2D pic, sampler2D cells, float2 uv, float4 size, float4 rows, float floorY, out float pooled)
{
    return ReadCardWaterTopWithin(pic, cells, uv, size, rows, floorY, kPoolUnder, pooled);
}

// THE SHOULDER: where the snowed ground ends (a rim: a rock's top, a roof's edge, a kerb) the snow's height falls to nothing, so the surface meets the
// floor and the floor never shows under a lifted sheet. v is the distance to the snow's end in mm (a ground corner's v, flood_snow_view.h; 1000 where
// there is none). A quarter circle: 0 at the end, the full height kShoulderReach in. The ground's corners (floodSnowGround.vsh) and pixels
// (floodSnowSnow.psh) and the dusty stream's landing (snowStream.fxh) all read this one, so they are one shoulder
static const float kShoulderReach = 360.0f;   // mm

float shoulder(float v)
{
    float t = saturate(v / kShoulderReach);
    return sqrt(saturate(1.0f - (1.0f - t) * (1.0f - t)));
}

// THE GATE (the cut's way only): a corner is lifted (its Pool and its lift alike) only where no pool's line can come within a piece of the cut's width
// of it (Pools.x: its grid cell x 1.42). How low `over` can be that near is worked out from how fast the noise changes here (to the first order), and
// is never under its value where the noise is at its highest (1). Then the corner's triangles lie inside the curve, and the curve is the outline that
// shows, not a triangle's straight side. Near its outline a pool lies flat on its floor and the pixel shader's own mound lights it round; it rises
// where it is wider than about two pieces' width, and when the last bare place has closed the gate opens everywhere over the next 15 mm or so of depth.
// reach: the widest a piece of the cut is, mm (flood_snow_draw.cpp hands it as Pools.x: its grid cell x 1.42); noiseSlope: spotNoiseAndSlope's
float PoolGateScaled(float depth, float noise, float2 noiseSlope, float hold, float reach, float scale)
{
    float lowest = max(PoolOverScaled(depth, noise, hold, scale) - hold * length(noiseSlope) * reach, saturate(depth / scale) * 1.2f - hold);
    return smoothstep(kPoolLine, kPoolLine + 0.15f, lowest);
}

float PoolGate(float depth, float noise, float2 noiseSlope, float hold, float reach)
{
    return PoolGateScaled(depth, noise, noiseSlope, hold, reach, kSnowPoolDepth);
}

// THE SNOW'S DRAWN TOP over its floor (mm) at a place, as the ground's corners are lifted: the mound for the depth there (MoundHeight), held by the
// slope (hold), brought down at the snow's end (shoulder, v) and by the gate (PoolGate; 1 outside the cut). Whatever must meet the ground's top (the
// stream's curtain landing on it) reads this, so it is the ground's own
float GroundLift(float depth, float noise, float hold, float v, float gate, float2 xz)
{
    return MoundHeight(depth, PoolOver(depth, noise, 1.0f), xz) * hold * shoulder(v) * gate;
}

// THE WATER'S DRAWN TOP over its floor (mm) at a place, as the ground's corners are lifted (card_material.h: where the card's field is water). ONE function, so whatever
// must meet the water's top (the ground's corners, a veil's foot landing on it) works out the same top:
//   - THE FILM: the water's own depth over the floor, held to liftCap, standing where the place is over its pool's line. The puddle pattern (spotNoise at the place's
//     own x and z, read in here so no caller can read another) says WHERE thin water gathers: the noise's low places first, as puddles that grow and join. That is the
//     pattern's whole part: the water's shape. From poolScale of water on, the film is whole everywhere (FilmHeight);
//   - A POOL STANDS LEVEL AND AS DEEP AS IT IS (ReadCardWaterTop says why): where the cells hold a pool's water, the place is lifted from its floor to the pool's
//     level, with no cap, no slope's hold, no gate and NO SHOULDER (a level surface is the same over any floor), and nothing is lifted where the floor stands over
//     the level: that is the shore. The thin film stays as it was under it, with its shoulder.
//     WHY NO SHOULDER (2026-12-23: funnels still showed in the water): the shoulder brings a height to nothing at the mesh's own
//     outline, and the mesh has open edges in the middle of a floor too: two floors that meet with a step of a few millimetres leave a pair of open edges a hand
//     long (named by the probe at two stands: pairs 5 to 6 mm apart in height, 4 to 25 cm long, exactly where the funnels hung). With the film that was a dip of
//     millimetres; with a pool metres deep the surface dived to the floor round each one: a funnel as deep as the water. A pool needs no shoulder: where its floor
//     ends at a drop it cannot stand (its edge cells shed all they hold), and where the ground rises it ends by itself
// depthRead, cells, uv, mapSize: the card's depth and cells pictures, the place on them (0 to 1) and their size (ReadCardDepth); floorY: the floor's y at the place (mm,
// y down); depth: the card's depth there (mm); xz: the place (mm); hold: 1 on flat ground to 0 on a steep floor; v: the distance to the ground's end (mm, shoulder);
// reach: the widest piece of the cut (mm, PoolGate); gated: 1 with the cut's gate, else 0; cover: 0 to 1, how much of the place is open; liftCap, poolScale: the
// material's (card_material.h liftCap, poolDepth); levelRead: 1 when the card's depth and cells are there to read a pool's level from, else 0.
// pool (out): the lift with the slope's hold in the noise and not on the height, which the pixels' clip reads (floodSnowGround.vsh says why)
float WaterGroundLift(sampler2D depthRead, sampler2D cells, float2 uv, float4 mapSize, float4 rows, float floorY, float depth, float2 xz, float hold, float v, float reach, float gated, float cover,
                      float liftCap, float poolScale, float levelRead, out float pool)
{
    float2 noiseSlope;
    float noise = spotNoiseAndSlope(xz, noiseSlope);
    float gate = gated > 0.5f ? PoolGateScaled(depth, noise, noiseSlope, hold, reach, poolScale) : 1.0f;
    float lift = FilmHeight(depth, PoolOverScaled(depth, noise, 1.0f, poolScale), liftCap) * hold * shoulder(v) * gate * cover;

    pool = FilmHeight(depth, PoolOverScaled(depth, noise, hold, poolScale), liftCap) * cover * shoulder(v) * gate;

    if (levelRead > 0.5f)
    {
        float pooled;
        float top = ReadCardWaterTop(depthRead, cells, uv, mapSize, rows, floorY, pooled);
        float poolLift = max(floorY - top, 0.0f) * saturate(pooled * 64.0f) * cover;   // (whole as soon as any of the four cells is a pool's: a corner half lifted is a spike too)

        pool = max(pool, poolLift);
        lift = max(lift, poolLift);
    }

    return lift;
}

#endif
