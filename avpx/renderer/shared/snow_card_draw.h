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
#endif

#endif
