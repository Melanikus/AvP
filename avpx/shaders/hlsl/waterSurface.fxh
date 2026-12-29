// waterSurface.fxh: THE ONE WATER SURFACE: what a corner reads of the card's field BY THE NAMES OF ITS OWN PLACES. Written 2026-12-24 for the AvP port (the rain and
// snow proof of concept): one shader for the water on floors, on falling walls and on covered and uncovered ground alike.
//
// The water lies on PLACES (a floor's ground in a cell of the map, on one of the tall picture's sheets). The ground's shaders found a place's water by its spot
// on the map plus "this draw's sheet's rows" (snowPools.fxh ReadCardWaterTopWithin, ReadCardDepthOnGroundShares), so the surface was a mesh a sheet, and where
// two met the pictures carried copies to make them agree. Here a corner brings the NAMES of the four places it blends between (flood_snow_view.h
// FloodSnowWaterCorner; found once, through the table of neighbours: water_corner_places.h), as the card's own tables name a place: its texel's row x 1024 + x
// (water_tall.h). The sums are snowPools.fxh's own (WaterTopOfFour; the depth on a place's own floor): only where the four cells come from is new. So nothing
// here knows a sheet, and no copy is read: a corner by a doorway blends the yard's place and the room's because the table pairs them.
//
// A NAME UNDER 0 IS NO PLACE (a corner whose floor has no place within a metre: it stays dry). It is read at the first texel and counted for nothing: a vertex
// shader has no pick, so both sides of every choice are worked out, and none of them may divide by nothing (tools: compiled_shader_rows_test runs this code).

#ifndef WATER_SURFACE_FXH
#define WATER_SURFACE_FXH

#include "snowPools.fxh"

static const float kWaterNameAcross = 1024.0f;   // a place's name is its texel's row x this + x (water_tall.h kAvPxTallNameAcross)

// WHERE A NAME'S TEXEL IS in a tall picture; oneOver: 1 over the picture's texels across, and 1 over its rows. A name under 0 reads the first texel
float4 WaterPlaceAt(float name, float2 oneOver)
{
    float held = max(name, 0.0f);
    float row = floor(held * (1.0f / kWaterNameAcross));

    return float4((held - row * kWaterNameAcross + 0.5f) * oneOver.x, (row + 0.5f) * oneOver.y, 0.0f, 0.0f);
}

// WHETHER THE WAVES BODIES MAKE LIE ON A CORNER: 1 when the corner's own place (its first name) is on the waves' sheet, or when that sheet is under 0 (every
// sheet: without a sheet a floor the one picture of waves is read everywhere, as it always was); else 0. The waves are made from one sheet's water, the
// player's (snowCardWaves.psh), so a floor on another sheet over or under it must not rise and fall with them. A name's sheet is its row over the rows a
// sheet (the map's cells along z and the empty row), asked at the row's half. Told by ranges, so a number that is none, in any of the three, gives 0
float WaterNameOnSheet(float name, float rowsASheet, float sheet)
{
    float row = floor(max(name, 0.0f) * (1.0f / kWaterNameAcross));
    float own = floor((row + 0.5f) / max(rowsASheet, 1.0f));
    float every = step(sheet, -0.5f);
    float same = step(0.0f, name) * step(1.0f, rowsASheet) * step(own, sheet + 0.5f) * step(sheet - 0.5f, own);

    return max(every, same);
}

// WHICH OF FOUR NAMES ARE PLACES OF THIS PICTURE: 1 for a name of 0 or over whose row lies within the picture's rows; 0 for a name under 0, and for one past
// the picture's last row. A card that holds fewer sheets than the level has (water_tall.h AvPxTall_SheetsThatFit) leaves the names of the sheets past them
// pointing past its pictures, and the pictures are read CLAMPED (the vertex samplers' address, flood_snow_draw.cpp), so such a name would read the last
// row's texel: another place's water. It is no place, as a name under 0 is. Told by a range (the row's half at or under the picture's end), and a name
// that is no number is no place (step gives 0 for it)
float4 WaterNamesArePlaces(float4 names, float2 oneOver)
{
    float4 v = (floor(max(names, 0.0f) * (1.0f / kWaterNameAcross)) + 0.5f) * oneOver.y;

    return step(0.0f, names) * step(v, 1.0f);
}

// THE CELLS OF FOUR NAMES on the map: each one's x, and its z, which is its row WITHIN ITS SHEET (water_tall.h: sheet s lies from row s x rowsASheet on, and
// rowsASheet is the map's cells along z and one, for the empty row between two sheets). A shader divides by 1 over the number and a multiplication, so a row that
// is a whole number of sheets (every later sheet's first row) can come out a hair under it: asked at the row's half, the floor is the sheet's number for a sheet's
// first row and its last alike
void WaterCellsOf(float4 names, float rowsASheet, out float4 cellX, out float4 cellZ)
{
    float4 held = max(names, 0.0f);
    float4 row = floor(held * (1.0f / kWaterNameAcross));
    float rows = max(rowsASheet, 1.0f);

    cellX = held - row * kWaterNameAcross;
    cellZ = row - floor((row + 0.5f) / rows) * rows;
}

// THE FOUR SHARES a corner's places are blended by (water_corner_places.h AvPxCorner_Weights): its own, toward x, toward z, across
float4 WaterSharesOf(float2 share)
{
    return float4((1.0f - share.x) * (1.0f - share.y), share.x * (1.0f - share.y), (1.0f - share.x) * share.y, share.x * share.y);
}

// WHAT A CORNER'S FOUR PLACES HOLD, read once and handed to the sums below: each one's water (mm), how much a pool may stand there (snowCardRead.psh's second
// number), its ground's y, and whether it is a place at all (its name is one, and its cell has a ground)
struct WaterFour
{
    float4 depth, stands, ground, isOne;
    float3 sidesX, sidesZ;   // how shut the sides are, packed (the read picture's b and a), of its own place, its x place and its z place: WaterOpenOfNames
    float3 open;             // how open its x place, z place and the place across are to it: 1 each, until the caller asks WaterOpenOfNames
};

WaterFour WaterFourOf(sampler2D read, sampler2D cells, float4 names, float2 oneOver)
{
    WaterFour four;
    float4 at0 = WaterPlaceAt(names.x, oneOver), at1 = WaterPlaceAt(names.y, oneOver), at2 = WaterPlaceAt(names.z, oneOver), at3 = WaterPlaceAt(names.w, oneOver);
    float4 read0 = tex2Dlod(read, at0), read1 = tex2Dlod(read, at1), read2 = tex2Dlod(read, at2), read3 = tex2Dlod(read, at3);
    float4 cell0 = tex2Dlod(cells, at0), cell1 = tex2Dlod(cells, at1), cell2 = tex2Dlod(cells, at2), cell3 = tex2Dlod(cells, at3);

    four.isOne = WaterNamesArePlaces(names, oneOver) * step(0.5f, float4(cell0.r, cell1.r, cell2.r, cell3.r));
    four.depth = max(float4(read0.r, read1.r, read2.r, read3.r), 0.0f) * four.isOne;
    four.stands = saturate(float4(read0.g, read1.g, read2.g, read3.g));
    four.ground = float4(cell0.a, cell1.a, cell2.a, cell3.a);
    four.sidesX = float3(read0.b, read1.b, read2.b);
    four.sidesZ = float3(read0.a, read1.a, read2.a);
    four.open = float3(1.0f, 1.0f, 1.0f);
    return four;
}

// A SIDE A MOVER HOLDS SHUT (water_corner_places.h says why, and holds these sums line for line: AvPxCorner_UnpackShut, AvPxCorner_Open, AvPxCorner_OpenWeights).
// The card's read pass writes how shut each side of each place is for the drawing into the read picture's two spare numbers, 8 bits a side: b = +x x 256 + -x,
// a = +z x 256 + -z, each 0 (open) to 255 (shut). 0 is open, which is what the picture holds with no mover, so such a level is drawn as before.
static const float kWaterShutSteps = 255.0f;   // a side's steps (water_corner_places.h kAvPxCornerShutSteps)
static const float kWaterShutPack = 256.0f;    // two sides in one number (kAvPxCornerShutPack)

// ONE SIDE'S SHUT NUMBER, 0 to 1, of a place's two packed ones: plus 1 for its + side (the first of the two), 0 for its - side. A packed number under 0 or past
// the most two sides pack counts as no side shut. (The read pass writes them held, so a number that is none does not come here)
float WaterShutOfSide(float packed, float plus)
{
    float most = kWaterShutSteps * kWaterShutPack + kWaterShutSteps;
    float inside = step(0.0f, packed) * step(packed, most);
    float held = clamp(packed, 0.0f, most);
    float high = floor(held * (1.0f / kWaterShutPack));   // (1 over a power of two: exact)
    float low = held - high * kWaterShutPack;

    return saturate(lerp(low, high, saturate(plus)) * (1.0f / kWaterShutSteps)) * inside;
}

// HOW OPEN A CORNER'S THREE OTHER PLACES ARE TO IT, 0 to 1: toward x, toward z, and across. plus: 1 for each of the corner's sides that is the + one (it stands at
// or past its own cell's middle toward it), 0 for the - one. The place across is open only as far as every side of both ways round is (its own two sides, the x
// place's side along z and the z place's side along x, each only where that place is a partner and not its own place again), so no way blends a place through a
// shut door. carries: 1 when the read picture carries the sides (four numbers a texel); else every place is open (a picture of one number reads b and a as 1)
float3 WaterOpenOfNames(WaterFour four, float4 names, float2 plus, float carries)
{
    float openX = 1.0f - WaterShutOfSide(four.sidesX.x, plus.x);
    float openZ = 1.0f - WaterShutOfSide(four.sidesZ.x, plus.y);
    float xIsAPartner = step(0.5f, abs(names.y - names.x));   // (a side with no partner names the corner's own place again: water_corner_places.h)
    float zIsAPartner = step(0.5f, abs(names.z - names.x));
    float farZ = 1.0f - WaterShutOfSide(four.sidesZ.y, plus.y) * xIsAPartner;   // the x place's side along z, on the way by x
    float farX = 1.0f - WaterShutOfSide(four.sidesX.z, plus.x) * zIsAPartner;   // the z place's side along x, on the way by z

    return lerp(float3(1.0f, 1.0f, 1.0f), float3(openX, openZ, openX * openZ * farZ * farX), saturate(carries));
}

// THE FOUR SHARES (WaterSharesOf) with what each side holds shut moved onto the corner's own place, as a wall's side keeps its own place: they still add up to one,
// and with every place open they are WaterSharesOf's own
float4 WaterOpenSharesOf(float2 share, float3 open)
{
    float4 plain = WaterSharesOf(share);
    float3 kept = plain.yzw * saturate(open);

    return float4(plain.x + dot(plain.yzw - kept, float3(1.0f, 1.0f, 1.0f)), kept);
}

// THE WATER'S TOP at the corner (y, mm, y grows down) by snowPools.fxh's own sum: the pool's level, the run's incline, and which of them decides. The corner
// lies in its OWN place's cell (the first name), so that is the cell whose ground the sum's third case asks for. pooled (out): as WaterTopOfFour gives it
float WaterTopByNames(WaterFour four, float2 share, float floorY, float reach, out float pooled)
{
    float4 nearItsFloor = saturate(2.0f - abs(floorY - four.ground) / kPoolOwn);

    return WaterTopOfFour(four.depth, four.stands, four.ground, four.isOne, WaterOpenSharesOf(share, four.open), nearItsFloor, four.isOne.x, floorY, reach, pooled);
}

// THE WATER'S DEPTH OVER THE CORNER'S OWN FLOOR (mm), as snowPools.fxh ReadCardDepthOnGroundShares blends it, with no copy on a way in's line to weigh: each
// place only as much as its ground is the corner's floor (kSameGround), and where a pool may stand, only what stands over the floor too (a rail's top over its
// bed). expected: the corner's floor's y at each place's cell's middle, which the caller works out from the corner's own slope. standsOverOnly: 1 for a corner
// that carries no film of its own (its floor stands far over its place's ground): then only what stands over it counts, pool or run.
// shares (out): the four shares the depth was blended by, for the flow (WaterFlowByNames)
float WaterDepthByNames(WaterFour four, float2 share, float4 expected, float standsOverOnly, out float4 shares)
{
    float4 across = WaterOpenSharesOf(share, four.open) * four.isOne;
    float4 over = max(four.ground - expected - kGroundUneven, 0.0f);   // how far the floor stands over each place's ground (y grows down: over is a smaller y)
    float4 depth = lerp(four.depth, max(four.depth - over, 0.0f), max(four.stands, standsOverOnly));
    float plain = dot(across, depth);
    float4 weight = across * saturate(1.0f - abs(four.ground - expected) / kSameGround);
    float sum = dot(weight, 1.0f);
    float own = step(0.001f, sum);   // (1 when some place's ground is the corner's own floor; mixed by 0 or 1, and never divided by nothing: snowPools.fxh says why)

    shares = lerp(across, weight / max(sum, 0.001f), own);
    return lerp(plain, dot(weight, depth) / max(sum, 0.001f), own);
}

// THE WATER'S FLOW at the corner, from what each of its places SENDS through its four sides (snowCardFlux.psh: mm of depth a step toward +x, -x, +z, -z):
// each place's net outflow along x and along z, blended by the shares its depth was blended by. Times the cell over the step it is mm2 a second for each mm of
// width; over the depth, the water's speed
float2 WaterFlowByNames(sampler2D flux, float4 names, float2 oneOver, float4 shares)
{
    float4 sent0 = tex2Dlod(flux, WaterPlaceAt(names.x, oneOver)), sent1 = tex2Dlod(flux, WaterPlaceAt(names.y, oneOver));
    float4 sent2 = tex2Dlod(flux, WaterPlaceAt(names.z, oneOver)), sent3 = tex2Dlod(flux, WaterPlaceAt(names.w, oneOver));
    float4 places = WaterNamesArePlaces(names, oneOver);
    float4 alongX = float4(sent0.x - sent0.y, sent1.x - sent1.y, sent2.x - sent2.y, sent3.x - sent3.y) * places;
    float4 alongZ = float4(sent0.z - sent0.w, sent1.z - sent1.w, sent2.z - sent2.w, sent3.z - sent3.w) * places;

    return float2(dot(shares, alongX), dot(shares, alongZ));
}

// WHAT A PLACE SENDS, as it is (a brink's corner reads its OWN place's, the first name: waterFaces.fxh WaterBrinkFlow)
float4 WaterSendsOf(sampler2D flux, float name, float2 oneOver)
{
    return tex2Dlod(flux, WaterPlaceAt(name, oneOver)) * WaterNamesArePlaces(float4(name, name, name, name), oneOver).x;
}

#endif
