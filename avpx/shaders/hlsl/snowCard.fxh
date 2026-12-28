// snowCard.fxh: what every pass of the weather's build-up on the card shares, the snow's and the water's alike. Written 2026-12-22 for the AvP port
// (the rain and snow proof of concept). All thirteen passes take it in (snowCardCheck, Doors, Fall, Flow, Flux, Lips, Pairs, Read, Seed, Shed, Taps, Trail and
// Waves .psh; renderer/shared/snow_card_draw.cpp draws them). Without it each pass would find a cell, take a place's name apart and read a slot of the
// table of neighbours in its own way, and one that read them differently would move water to the wrong cell with nothing to show it. READ FIRST: the
// layout below (A PICTURE A TEXEL A CELL, THE TALL PICTURE, A PLACE'S NAME), then the slot's decode (NameInSlot) and the guard on what is written (Clean).
//
// A PICTURE A TEXEL A CELL. Every picture these passes read and write holds the snow's map, one texel for each of its cells (1 m). A pass draws one rectangle
// over the whole picture it writes, so each of its pixels is one cell: VPOS gives that pixel's texel, whole numbers. Every read is exact (the pictures are read
// without filtering, held at their edges), and always at a texel's middle. The pictures hold millimetres of snow as plain 32-bit numbers: a step adds as
// little as 0.003 mm, which a 16-bit number would lose.
//
// THE TALL PICTURE (water_tall.h has the layout and its sums, run by a test). The water lies on SHEETS (the ground under the sky, the ground under a cover).
// Every picture holds ALL the sheets, one under the other, with ONE EMPTY ROW between two: the cell (x, z) of sheet s is the texel (x, z + s x (the map's cells
// along z + 1)). A pass runs once over the whole picture and reads any sheet's cell from the same picture. With one sheet (the snow; water on a level with no
// cover) the tall picture is the map itself. In these passes a cell IS its texel: x and its row.
// A PLACE'S NAME. The tables the game sends (the neighbours, the lips) name a cell by its texel: row x 2048 + x (water_tall.h AvPxTall_NameOfPlace makes
// the names as the pictures are sent; 2048 is at least the most cells a map has across, and a power of two, so a 32-bit number takes a name apart with no
// rounding at all). A name under 0 is none; a name that is no texel of the picture names nothing (the tables are sent, not trusted).
// AN EMPTY ROW'S CELLS ARE NO CELLS: they are sent with no ground, no table and no lip, so every pass writes nothing there (it writes nothing into a cell
// with no ground) and a cell beside one finds no neighbour in it. Their MARK is the most they hold, sent under nothing (-1): a pass that must tell an empty
// row from a cell with no ground (the read's rings) asks that. tests/compiled_shader_rows_test.cpp runs every pass's own code on an empty row.
// WHAT A PASS KNOWS OF A CELL, IT KNOWS FROM THE CELL, never from which rows it lies in: with a sheet a floor (water_floor_sheets.h) the ground under the
// sky lies on several sheets. A FLOOR UNDER COVER is told by its share of the rain, which is nothing (the cells' second number: 1 real ground under the sky,
// -1 the back of a ceiling, which is under the sky too and gets none; 0 under cover): UnderCover, below. A ghost's source and a door's two cells are NAMED
// by the game (snowCardRead.psh, snowCardDoors.psh).

#include "snowSound.fxh"   // a number that can be trusted (SoundOr, Sound): every guard below and in the passes

float4 Size : register(c0);   // the map's cells across (x) and along (z), ONE SHEET's, and 1 over each (in the trails' and the waves' passes: their own window's)
float4 Tall : register(c60);  // THE TALL PICTURE: x: the rows from one sheet's first to the next's (the map's cells along z, and the empty row); y: the sheets;
                              // z: the picture's rows; w: 1 over them

// IN A PICTURE THAT IS c0's SIZE AND HAS NO SHEETS (the trails' and the waves' own windows): where the middle of its texel (x, z) is, and whether (x, z) is
// one of its texels. A card picture is read by AtTexel and asked by OnTall, below
float4 AtCell(float2 cell)
{
    return float4((cell + 0.5f) * Size.zw, 0.0f, 0.0f);
}

bool OnMap(float2 cell)
{
    return cell.x >= 0.0f && cell.y >= 0.0f && cell.x < Size.x && cell.y < Size.y;
}

// IN A TALL PICTURE: where the middle of the texel (x, row) is, and whether (x, row) is one of its texels
float4 AtTexel(float2 texel)
{
    return float4((texel.x + 0.5f) * Size.z, (texel.y + 0.5f) * Tall.w, 0.0f, 0.0f);
}

bool OnTall(float2 texel)
{
    return texel.x >= 0.0f && texel.y >= 0.0f && texel.x < Size.x && texel.y < Tall.z;
}

// THE TEXEL A PLACE'S NAME IS (row x 2048 + x: the top of this file), and whether a name names one. Times 1 over 2048 and a floor: both exact for every whole
// number a 32-bit number holds, so no name is ever taken for the texel beside it. A name is a WHOLE number: one with a part over (a texel and a half) would
// be read on the line between two texels, where which one a card gives is the card's own business, so it names nothing
static const float kNameAcross = 2048.0f;   // (water_tall.h kAvPxTallNameAcross)

float2 TexelNamed(float name)
{
    float row = floor(name * (1.0f / kNameAcross));
    return float2(name - row * kNameAcross, row);
}

bool IsNamed(float name, float2 texel)
{
    return name >= 0.0f && OnTall(texel) && texel.x == floor(texel.x);
}

// A SLOT OF THE TABLE OF NEIGHBOURS (one of a cell's four sides) says one of three things:
//   0 or more: the name of the cell's PARTNER on that side, which names it back: one pair, water passes both ways;
//   -1: none;
//   under -1: A FALL OF ITS OWN, written -(name + 2): this cell's water falls to the cell named, and that cell does NOT name this one back (its one slot on
//   that side is another's: an atrium's floor beside three galleries has one partner there, water_under_cover.h MORE FALLS THAN A FOOT HAS SIDES). Its flow
//   is worked out by the very sum of any fall, with nothing coming back; the low cell is sent its LANDINGS and adds what each sent (snowCardFall.psh).
// ONE decode for every pass that reads the table, so none takes a fall of its own for "no neighbour" by itself: the name in the slot (under 0: none), and
// whether the slot is a partner's. What a fall of its own is to each pass: the pairs' pass and the flux: a fall, and what comes back is nothing; the fall
// pass: the high cell sends and never gets; the read's "may a pool stand": a neighbour like any other (the lower surface counts); the ghost's test: no
float NameInSlot(float slot)
{
    return slot < -1.5f ? -(slot + 2.0f) : slot;
}

bool SlotIsAPartner(float slot)
{
    return slot >= 0.0f;
}

// WHETHER A CELL'S FLOOR LIES UNDER COVER, by the cells' second number (the top of this file). Only asked of water: the snow's share is a share
bool UnderCover(float share)
{
    return share >= -0.5f && share <= 0.5f;   // (by its range: a share that is no number is not "under cover": snowSound.fxh Same says why not abs() < )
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

// whether two cells lie side by side (the flux's pipes join only those). By their texels: two rows of different sheets are never next to each other (the empty row)
bool SideBySide(float2 one, float2 other)
{
    float2 apart = abs(one - other);
    return apart.x + apart.y < 1.5f;
}

// THE GUARD ON EVERY NUMBER WRITTEN: a picture that is stepped from itself keeps a bad number (not a number at all, or an endless one) for ever, and nothing
// reads it back to see it, so a bad number is written as 0, and every other one is held between 0 and top. top is read off a picture too: a bad one holds nothing
// (snowSound.fxh says why a number is told by its range and not by a test against itself)
float Clean(float value, float top)
{
    return clamp(Sound(value), 0.0f, max(Sound(top), 0.0f));
}
