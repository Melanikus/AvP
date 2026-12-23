// snowCard.fxh: what every pass of the snow's build-up on the card shares (snowCardFall.psh, snowCardLips.psh, snowCardRead.psh, snowCardSeed.psh,
// snowCardCheck.psh; snow_card_draw.cpp draws them). Written 2026-12-22 for the AvP port (the rain and snow proof of concept).
//
// A PICTURE A TEXEL A CELL. Every picture these passes read and write is the snow's map, one texel for each of its cells (1 m), the cell (x, z) at the
// texel (x, z). A pass draws one rectangle over the whole picture it writes, so each of its pixels is one cell: VPOS gives that pixel's place, which is
// the cell's x and z, whole numbers. Every read is exact (the pictures are read without filtering, held at their edges), and always at a cell's middle.
// The pictures hold millimetres of snow as plain 32-bit numbers: a step adds as little as 0.003 mm, which a 16-bit number would lose.

float4 Size : register(c0);   // the map's cells across (x) and along (z), and 1 over each

// where in a picture the middle of cell (x, z) is
float4 AtCell(float2 cell)
{
    return float4((cell + 0.5f) * Size.zw, 0.0f, 0.0f);
}

// whether cell (x, z) is on the map
bool OnMap(float2 cell)
{
    return cell.x >= 0.0f && cell.y >= 0.0f && cell.x < Size.x && cell.y < Size.y;
}

// the cell a number names (z x cells across + x), as the build-up numbers them
float2 CellNumbered(float number)
{
    float z = floor((number + 0.5f) * Size.z);
    return float2(number - z * Size.x, z);
}

// WATER OVER A LIP (card_material.h; snowCardLips.psh, snowCardShed.psh): what leaves a lip's high cell for its low cell in a step. While the low cell's surface lies
// under the high cell's ground it is a free fall, and all of it goes. Once the pool below has risen over that ground the lip is DROWNED:
//   - two cells side by side (joined) are then one pool, and the flux's pipes carry the water both ways (snowCardFlux.psh), so the lip sheds nothing: shedding there
//     too made a standing 15 mm step, the pipe pushing up what the lip threw back (worked through in a pure run of these sums before the code);
//   - a lip whose low cell lies further off (past closed cells) has no pipe, so it sheds what stands over the pool's level, and the two come level.
// The grounds are the cells' y (mm, y grows down), the waters their depths after the step's fall. The high cell and the low cell both work this out, from the same numbers
float WaterOverLip(float highGround, float highWater, float lowGround, float lowWater, bool joined)
{
    float all = max(highWater, 0.0f);

    if (joined)
    {
        return (lowGround - lowWater) > highGround ? all : 0.0f;
    }

    return clamp((lowGround - lowWater) - (highGround - highWater), 0.0f, all);
}

// whether two cells lie side by side (the flux's pipes join only those)
bool SideBySide(float2 one, float2 other)
{
    float2 apart = abs(one - other);
    return apart.x + apart.y < 1.5f;
}

// THE GUARD ON EVERY NUMBER WRITTEN: a picture that is stepped from itself keeps a bad number (not a number at all) for ever, and nothing reads it back
// to see it, so a bad number is written as 0, and every other one is held between 0 and top
float Clean(float value, float top)
{
    return (value == value) ? clamp(value, 0.0f, top) : 0.0f;
}
