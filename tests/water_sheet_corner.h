// Where a corner of a waterfall's sheet stands, worked out on the processor: the same sum avpx/shaders/hlsl/waterfall.vsh does on the card,
// kept here for the tests that hold the shader to it. avpx_fall_shader_test.cpp runs the shader and checks every corner against this;
// avpx_water_card_test.cpp tries it at its edges. The game itself never works a corner out on the processor (the card does), so the
// sum lives with the tests. Moved here from avpx_water_card.h on 2026-12-06, where nothing in the game called it.
#pragma once

#include "avpx_water_card.h"

// Corner (c, r) of the sheet: its place along the lip and its height, the first corner at the lip's start and the top, the last at its
// end and the foot, exactly. The grid is SheetGridFor's for a lip and a sheet over 0, as the reader gives them, so it has at least one
// column and one row. The sums are 64-bit
inline void SheetCorner(int from, int length, int topY, int height, AvPxWaterCard::SheetGrid grid, int c, int r, int *along, int *y)
{
	*along = from + (int)((long long)length * c / grid.cols);
	*y = topY + (int)((long long)height * r / grid.rows);
}
