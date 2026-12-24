// snow_card_draw.h: the snow's build-up on the card, as the drawing reads it. Written 2026-12-22 for the AvP port (the rain and snow proof of concept).
// snow_card_draw.cpp says how it is made (and snow_card.h when it is on). Direct3D 9 only, for now.

#ifndef SNOW_CARD_DRAW_H
#define SNOW_CARD_DRAW_H

#ifdef USE_D3D9
struct IDirect3DTexture9;

// THE PICTURE THE DRAWING READS: the snow on the card, mm, a texel a cell of the build-up's map (the cell (x, z) at the texel (x, z), 32-bit numbers
// (D3DFMT_R32F), read without filtering), carried two cells under the cover (snowCardRead.psh). Null when the card isn't stepping the snow (off, a card
// without the formats, a level without snow, or before its first step); the drawing then reads the map's picture as before. It is made again after a lost
// device, and stays the card's own: never read back.
IDirect3DTexture9 *AvPxSnowCard_Read();
// HOW MANY OF THE WATER'S SHEETS THE DRAWING'S PICTURES HOLD THIS FRAME: 0 none (the card made no picture to read), 1 the ground under the sky alone, 2 the
// ground under a cover too. And THE ROWS of those pictures (water_tall.h: every sheet's rows, an empty row between two; the map's own cells along z while
// each sheet still has pictures of its own). For whoever reads a card picture: which sheets are there, and how tall the pictures are
int AvPxSnowCard_SheetsReady();
int AvPxSnowCard_TallRows();

// THE TRAILS THE DRAWING READS: the prints and the objects' places on the card, the change to the snow's top in mm (32-bit numbers, D3DFMT_R32F: below
// 0 pressed in, above it a rim, 0 none; NOT offset as the processor's AvPxTrail.top is), a texel a 6 cm square of the trails' window (AvPxTrail: its
// place and size, the same as the processor's). Null when the card isn't stepping the trails; the drawing then reads AvPxTrail's picture as before.
IDirect3DTexture9 *AvPxSnowCard_Trail();

// THE DUSTY STREAM'S FLOW: the snow shed over each lip's edge in the last step, mm a second, a texel a cell of the build-up's map (the lip's high cell; 0
// elsewhere), 32-bit numbers (D3DFMT_R32F), read without filtering (snowCardShed.psh). Null when the card isn't stepping the snow, has made no step since
// its start, or couldn't make the picture; then no stream is drawn. Never read back.
IDirect3DTexture9 *AvPxSnowCard_Shed();

// THE CELLS THE CARD WAS SENT: a texel a cell of the build-up's map, four 32-bit numbers (D3DFMT_A32B32G32R32F, read without filtering): r open to the sky (1 or 0), g its share of the
// snowfall, b the most it holds (mm), a its ground's y (world mm, y down). The drawing reads the ground y to take the card's depth only from the cells that lie on a place's own floor
// (snowPools.fxh ReadCardDepthOnGround). Null when the card isn't stepping the snow (as AvPxSnowCard_Read); the drawing then reads the depth plain. Never read back.
IDirect3DTexture9 *AvPxSnowCard_Cells();

// WATER UNDER COVER (water_under_cover.h): THE SECOND SHEET's picture the drawing reads and its cells, laid out as the two above and the same size, for the ground under a
// deck or a roof: its water (mm; carried two cells past its edge), and r 1 where the cell has a ground under cover, a that ground's y (the first sheet's where it has
// none). Null unless the level has grounds under cover, the water runs by the flux and the card made the second sheet's pictures. Never read back.
IDirect3DTexture9 *AvPxSnowCard_ReadUnder();
IDirect3DTexture9 *AvPxSnowCard_CellsUnder();
IDirect3DTexture9 *AvPxSnowCard_FlowUnder();   // and its flow, as AvPxSnowCard_Flow is the first sheet's: for the speed of the water under cover (a ghost's cell holds the first sheet's)

// THE WATER'S FLOW, AS THE DRAWING READS IT (snowCardFlow.psh, made each frame from the flux of the last step): each cell's net outflow along x and along z
// (A32B32G32R32F, its first two numbers, mm of depth a step, read without filtering); the ground's pixel shader reads it for the water's speed and way. Null
// unless the card has water with momentum this level and made the picture this frame; then the water is drawn all still. Never read back.
IDirect3DTexture9 *AvPxSnowCard_Flow();

// THE WAVES BODIES MAKE IN THE WATER (snowCardWaves.psh): a fine picture round the player (AvPxBuildUpCardInputs says where: wavesOriginX, wavesOriginZ, wavesSize texels of
// kAvPxTrailCell), x how far the water's surface stands off its level there (mm, up is more), y how fast that changes. *smooth: whether the card blends it between texels (else it
// is to be read by the nearest); *inVertex: whether a vertex shader can read it. Null when there are none (not water, the card refused, or not stepped yet). Never read back.
IDirect3DTexture9 *AvPxSnowCard_Waves(bool *smooth, bool *inVertex);
#endif

#endif
