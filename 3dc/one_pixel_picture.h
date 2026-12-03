// one_pixel_picture.h: a 1-pixel picture of one colour, made on the card and given its id in the texture manager. Written 2026-12-03
// for the AvP port.
//
// InitialiseDirect3D (d3_func.cpp) makes two: "missing", hot pink, for a picture that can't be loaded (MISSING_TEXTURE), and "white", sampled
// where nothing is textured (NO_TEXTURE). Each was written out in full there; it's here so that a test can hand it a card that refuses
// (tests/one_pixel_picture_test.cpp).

#ifndef ONE_PIXEL_PICTURE_H
#define ONE_PIXEL_PICTURE_H

#include <d3d9.h>
#include "renderer.h"   // texID_t

// The picture made on device, and its id put in id. notMade and notLocked are what the console says if the card refuses to make it, or to
// let it be filled
void MakeOnePixelPicture(IDirect3DDevice9 *device, const char *name, D3DCOLOR colour, texID_t &id, const char *notMade, const char *notLocked);

#endif
