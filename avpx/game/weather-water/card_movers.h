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

// THE MOVERS' TOP (snowCardMoverTop.psh): each frame the movers' ground faces (water_movers_list.h AvPxMovers_Quads: four corners each, world mm, y down, a
// triangle repeating its last corner) are drawn from above into one picture on the map's grid (cellsX by cellsZ, R32F): for each cell, the highest of them over
// its middle, as a world y (the least y is the highest), and kAvPxMoversNoTop where none lies over it. The water's ground is then raised to it where it lies in
// a place's room (snowCardCellsNow.psh). The quads go in batches as the feet do, kAvPxMoversQuadsABatch a draw, the batch before's picture read and the least
// y kept (two pictures, drawn from one into the other: no blending). THE NUMBERS OF ONE BATCH: c1 (0; first: 1 on the first batch, which reads nothing back,
// else 0; the quads in this batch; the cell, mm), c2 (the world x and z, mm, of the low corner of cell (0, 0); 0; 0), and from c64 three registers a quad:
// (x0, x1, x2, x3), (y0, y1, y2, y3), (z0, z1, z2, z3).
int const kAvPxMoversQuadsABatch = 8;              // quads in one draw: three registers each, from c64 to c87 (snowCardMoverTop.psh kQuadsABatch)
uint32_t const kAvPxMoversQuadRegisters = 3;       // registers a quad
float const kAvPxMoversNoTop = 1.0e30f;            // what a cell holds with no mover's top over it (anything at least 1.0e29, or no number, reads as none)

// A QUAD'S TOP AT A POINT: its height (world y) at (px, pz) seen from above, from its two triangles (corners 0 1 2 and 0 2 3), each read by the point's shares of
// its corners; false when the point lies over neither, a triangle has no area, or a number is not a real one within the world's range. Quad is anything with
// x[4], y[4] and z[4] (water_movers_list.h AvPxMoverQuad)
template <class Quad>
inline bool AvPxMovers_QuadTopAt(Quad const &q, double px, double pz, double *y)
{
	for (int i = 0; i < 4; i++)
	{
		if (!IsRealNumber(q.x[i]) || !IsRealNumber(q.y[i]) || !IsRealNumber(q.z[i]) || fabs(q.x[i]) > kAvPxMoversFarthest || fabs(q.y[i]) > kAvPxMoversFarthest
			|| fabs(q.z[i]) > kAvPxMoversFarthest)
		{
			return false;
		}
	}

	if (!IsRealNumber(px) || !IsRealNumber(pz) || fabs(px) > kAvPxMoversFarthest || fabs(pz) > kAvPxMoversFarthest)
	{
		return false;
	}

	int const corners[2][3] = { { 0, 1, 2 }, { 0, 2, 3 } };
	bool found = false;
	double best = 0.0;

	for (auto const &c : corners)
	{
		// (from the point: the corners less the point, so far places keep their millimetres)
		double const ax = q.x[c[0]] - px, az = q.z[c[0]] - pz, bx = q.x[c[1]] - px, bz = q.z[c[1]] - pz, cx = q.x[c[2]] - px, cz = q.z[c[2]] - pz;
		double const area = (bx - ax) * (cz - az) - (bz - az) * (cx - ax);

		if (!(fabs(area) > 1.0e-6))
		{
			continue;
		}

		double const wa = (bx * cz - bz * cx) / area, wb = (cx * az - cz * ax) / area, wc = 1.0 - wa - wb;

		if (wa >= 0.0 && wb >= 0.0 && wc >= 0.0)
		{
			double const height = wa * q.y[c[0]] + wb * q.y[c[1]] + wc * q.y[c[2]];
			best = found ? (height < best ? height : best) : height;
			found = true;
		}
	}

	*y = best;
	return found;
}

// ONE BATCH OF QUADS' NUMBERS (above): numbers gets c1 and c2 (8 floats), quads gets the batch's quads from c64 (kAvPxMoversQuadsABatch x 12 floats, the batch's
// own written and the rest 0). Gives how many quads the batch holds (0 for a batch past the last)
template <class Quad>
inline int AvPxMovers_FillQuadBatch(std::vector<Quad> const &all, size_t batch, double cellMm, int originX, int originZ, float numbers[8],
	float quads[kAvPxMoversQuadsABatch * 12])
{
	size_t const from = batch * (size_t)kAvPxMoversQuadsABatch;
	size_t const left = from < all.size() ? all.size() - from : 0;
	int const count = left > (size_t)kAvPxMoversQuadsABatch ? kAvPxMoversQuadsABatch : (int)left;

	numbers[0] = 0.0f;
	numbers[1] = batch == 0 ? 1.0f : 0.0f;
	numbers[2] = (float)count;
	numbers[3] = (float)cellMm;
	numbers[4] = (float)originX;
	numbers[5] = (float)originZ;
	numbers[6] = 0.0f;
	numbers[7] = 0.0f;

	for (int i = 0; i < kAvPxMoversQuadsABatch * 12; i++)
	{
		quads[i] = 0.0f;
	}

	for (int i = 0; i < count; i++)
	{
		Quad const &q = all[from + (size_t)i];
		float *const at = quads + i * 12;

		for (int k = 0; k < 4; k++)
		{
			at[k] = (float)q.x[k];
			at[4 + k] = (float)q.y[k];
			at[8 + k] = (float)q.z[k];
		}
	}

	return count;
}

// A PLACE'S TOP (snowCardMoverTop.psh, a texel of the tall grid): of the quads, the highest one over the point (px, pz) that lies in the place's ROOM: over its
// own floor (ground, world y) and under the nearest floor over it among the cell's other sheets (above, or a number past the world's range for none). A door
// at street level raises the street's sheet and never the floor of a room above or below it; a quad that spans two rooms gives each its own part. False, and
// no top, when none lies there
template <class Quad>
inline bool AvPxMovers_PlaceTop(std::vector<Quad> const &quads, double px, double pz, double ground, double above, double *top)
{
	bool found = false;
	double best = 0.0;

	for (Quad const &q : quads)
	{
		double t = 0.0;

		if (AvPxMovers_QuadTopAt(q, px, pz, &t) && t < ground && t > above)
		{
			best = found ? (t < best ? t : best) : t;
			found = true;
		}
	}

	*top = best;
	return found;
}

// THE DRAWS THE TOP TAKES for this many quads: one for each kAvPxMoversQuadsABatch of them or part of that, and one when there are none (so a top a mover laid
// goes when the mover does)
inline size_t AvPxMovers_QuadBatches(size_t quads)
{
	return quads == 0 ? 1 : quads / (size_t)kAvPxMoversQuadsABatch + (quads % (size_t)kAvPxMoversQuadsABatch != 0 ? 1 : 0);
}

#endif
