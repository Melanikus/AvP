// card_movers.h: HOW THE MOVERS' FEET GO TO THE CARD, each frame (snow_card_draw.cpp MoversFrame draws the slice by these sums). Written 2026-12-29 for the
// AvP port.
//
// WHY. The movers' slice (water_movers.h says what it is) is drawn on the card from every mover face's foot, at the places the game has them this frame
// (water_movers_list.h AvPxMovers_Feet). A pixel shader is handed its numbers in registers, and the game's compiler cannot pick one by an index a loop
// works out (snowCardMovers.psh is unrolled, a foot at a time), so the feet go in BATCHES of water_movers.h's kAvPxMoversFeetABatch: one draw a batch, each pixel taking the larger share of what the batch before it drew and what its own feet close (the card keeps two pictures a side and draws from
// one into the other: no blending of floating pictures is asked of the card). How many batches comes from how many feet there are, with no cap picked: a
// level with more movers takes more draws.
//
// THE NUMBERS OF ONE BATCH (snowCardMovers.psh reads them):
//   c1  (the side: 0 the side toward +x, 1 toward +z; first: 1 on a side's first batch, which reads nothing back, else 0; the feet in this batch; the cell, mm)
//   c2  (the world x and z, mm, of the low corner of cell (0, 0) of the level's one map; 0; 0)
//   c64 and on, two registers a foot, in AvPxMoverFoot's order: (x0, z0, x1, z1) and (top, bottom, 0, 0), world mm, y down (top the least y). A batch holds
//       kAvPxMoversFeetABatch feet (water_movers.h: 8, so c64 to c79); its own are written and the rest left at 0.
// A side always takes at least one batch, one with no foot when there is none: a slice that was shut this way opens again when its movers go (a destroyed
// mover is not in the frame's list).
//
// Pure: nothing of the game or the card, so a test reaches it (tests/card_movers_test.cpp).

#ifndef CARD_MOVERS_H
#define CARD_MOVERS_H

#include <stddef.h>
#include <stdint.h>

#include <vector>

#include "water_movers.h"   // AvPxMoverFoot, and kAvPxMoversFeetABatch: the feet in one draw (the shader's own number is held to it by its rows)

uint32_t const kAvPxMoversFirstFootRegister = 64;   // where a batch's feet start (snowCardMovers.psh)
uint32_t const kAvPxMoversFootRegisters = 2;        // registers a foot

// THE DRAWS ONE SIDE TAKES for this many feet: one for each kAvPxMoversFeetABatch of them or part of that, and one when there are none
inline size_t AvPxMovers_Batches(size_t feet)
{
	return feet == 0 ? 1 : feet / (size_t)kAvPxMoversFeetABatch + (feet % (size_t)kAvPxMoversFeetABatch != 0 ? 1 : 0);
}

// ONE BATCH'S NUMBERS (above): numbers gets c1 and c2 (8 floats), feet gets the batch's feet from c64 (kAvPxMoversFeetABatch x 8 floats, the batch's own written
// and the rest 0). batch counts from 0; side is 0 (+x) or 1 (+z). Gives how many feet the batch holds (0 for a batch past the last)
inline int AvPxMovers_FillBatch(std::vector<AvPxMoverFoot> const &all, size_t batch, int side, double cellMm, int originX, int originZ, float numbers[8],
	float feet[kAvPxMoversFeetABatch * 8])
{
	size_t const from = batch * (size_t)kAvPxMoversFeetABatch;
	size_t const left = from < all.size() ? all.size() - from : 0;
	int const count = left > (size_t)kAvPxMoversFeetABatch ? kAvPxMoversFeetABatch : (int)left;

	numbers[0] = (float)side;
	numbers[1] = batch == 0 ? 1.0f : 0.0f;
	numbers[2] = (float)count;
	numbers[3] = (float)cellMm;
	numbers[4] = (float)originX;
	numbers[5] = (float)originZ;
	numbers[6] = 0.0f;
	numbers[7] = 0.0f;

	for (int i = 0; i < kAvPxMoversFeetABatch * 8; i++)
	{
		feet[i] = 0.0f;
	}

	for (int i = 0; i < count; i++)
	{
		AvPxMoverFoot const &foot = all[from + (size_t)i];
		float *const at = feet + i * 8;

		at[0] = (float)foot.x0;
		at[1] = (float)foot.z0;
		at[2] = (float)foot.x1;
		at[3] = (float)foot.z1;
		at[4] = (float)foot.top;
		at[5] = (float)foot.bottom;
	}

	return count;
}

#endif
