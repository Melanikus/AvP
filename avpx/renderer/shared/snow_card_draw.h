// snow_card_draw.h: the snow's build-up on the card, as the drawing reads it. Written 2026-12-22 for the AvP port (the rain and snow proof of concept).
// snow_card_draw.cpp says how it is made (and snow_card.h when it is on). Direct3D 9 only, for now.

#ifndef SNOW_CARD_DRAW_H
#define SNOW_CARD_DRAW_H

#ifdef USE_D3D9
struct IDirect3DTexture9;

// EVERY PICTURE OF THE MAP BELOW IS TALL (water_tall.h; snowPools.fxh CardUvOf says how a reader finds its place in one): it holds every sheet of the water,
// the ground under the sky first and the ground under a cover after it, one under the other with an empty row between two; the cell (x, z) of sheet s is
// the texel (x, z + s x (the map's cells along z + 1)). With one sheet (the snow; water on a level with no cover) it is the map's own size.
//
// THE PICTURE THE DRAWING READS: the snow on the card, mm, a texel a cell (32-bit numbers, D3DFMT_R32F, or four of them for water on a card that can:
// snowCardRead.psh says what the others are; read without filtering), carried two cells under the cover. Null when the card isn't stepping the snow (off, a
// card without the formats, a level without snow, or before its first step); the drawing then reads the map's picture as before. It is made again after a
// lost device, and stays the card's own: never read back.
IDirect3DTexture9 *AvPxSnowCard_Read();
// WHETHER THAT PICTURE CARRIES HOW SHUT EACH SIDE IS for the drawing (its fourth number: snowCardRead.psh, waterSurface.fxh WaterOpenOfNames): its four numbers a texel are
// made (water, on a card whose vertex shader can read them). A picture of one number reads its fourth as 1, so the one water surface then takes every side as open
bool AvPxSnowCard_ReadCarriesSides();
// HOW MANY OF THE WATER'S SHEETS THE PICTURES HOLD THIS FRAME: 0 none (the card made no picture to read), 1 the ground under the sky alone, 2 the ground
// under a cover too. And THE ROWS of every picture of the map (every sheet's rows, and an empty row between two). For whoever reads one
int AvPxSnowCard_SheetsReady();
int AvPxSnowCard_TallRows();

// THE TRAILS THE DRAWING READS: the prints and the objects' places on the card, the change to the snow's top in mm (32-bit numbers, D3DFMT_R32F: below
// 0 pressed in, above it a rim, 0 none; NOT offset as the processor's AvPxTrail.top is), a texel a 6 cm square of the trails' window (AvPxTrail: its
// place and size, the same as the processor's). Null when the card isn't stepping the trails; the drawing then reads AvPxTrail's picture as before.
IDirect3DTexture9 *AvPxSnowCard_Trail();

// THE DUSTY STREAM'S FLOW: the snow shed over each lip's edge in the last step, mm a second, a texel a cell (the lip's high cell, on the first sheet; 0
// elsewhere), 32-bit numbers (D3DFMT_R32F), read without filtering (snowCardShed.psh). Null when the card isn't stepping the snow, has made no step since
// its start, or couldn't make the picture; then no stream is drawn. Never read back.
IDirect3DTexture9 *AvPxSnowCard_Shed();

// THE CELLS THE CARD WAS SENT: a texel a cell, four 32-bit numbers (D3DFMT_A32B32G32R32F, read without filtering): r open to the sky (1 or 0), g its share of the
// snowfall, b the most it holds (mm), a its ground's y (world mm, y down); on a sheet under a cover r is 1 where the cell has a ground there, and a that ground's y (the first sheet's where it has none). The drawing reads the ground y to take the card's depth only from the cells that lie on a place's own floor
// (snowPools.fxh ReadCardDepthOnGround). Null when the card isn't stepping the snow (as AvPxSnowCard_Read); the drawing then reads the depth plain. Never read back.
IDirect3DTexture9 *AvPxSnowCard_Cells();

// THE WATER'S FLOW, AS THE DRAWING READS IT (snowCardFlow.psh, made each frame from the flux of the last step): each cell's net outflow along x and along z,
// every sheet's (a ghost's cell on a sheet under a cover holds the first sheet's)
// (A32B32G32R32F, its first two numbers, mm of depth a step, read without filtering); the ground's pixel shader reads it for the water's speed and way. Null
// unless the card has water with momentum this level and made the picture this frame; then the water is drawn all still. Never read back.
IDirect3DTexture9 *AvPxSnowCard_Flow();

// THE WATER'S FLUX ITSELF, for the one water surface's corners (waterSurface.vsh, which reads it by a place's name): the tall picture the step keeps of what each
// place SENT toward its four sides in the last step (snowCardFlux.psh: mm of depth a step toward +x, -x, +z, -z; four numbers, read without filtering). Null unless
// the card has water with momentum this level and has stepped it. Never read back.
IDirect3DTexture9 *AvPxSnowCard_Flux();

// THE WAVES BODIES MAKE IN THE WATER (snowCardWaves.psh): a fine picture round the player (AvPxBuildUpCardInputs says where: wavesOriginX, wavesOriginZ, wavesSize texels of
// kAvPxTrailCell), x how far the water's surface stands off its level there (mm, up is more), y how fast that changes. *smooth: whether the card blends it between texels (else it
// is to be read by the nearest); *inVertex: whether a vertex shader can read it. Null when there are none (not water, the card refused, or not stepped yet). Never read back.
int AvPxSnowCard_WavesSheet();   // the sheet the waves lie on, as last stepped (the player's): the drawing lays them on that sheet's floors alone
IDirect3DTexture9 *AvPxSnowCard_Waves(bool *smooth, bool *inVertex);

// THE BYTES A PICTURE HOLDS ON THE CARD: its first level's width times its height times its format's bytes a texel (the formats the weather makes; 4 for any
// other), 0 for none. For the count of what a level's end lets go of (avpx_weather_buildup.h AvPxWeather_LetGoOfTheLevel)
long long AvPxCard_PictureBytes(IDirect3DTexture9 *picture);
#endif

#endif
