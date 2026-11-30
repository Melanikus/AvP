// avpx_rain_world.h: WHERE ONE OF AvPx's RAIN DROPS STOPS, in the world (Frost, 2026-11-30; the owner: "I want it absolute-space"). Pure, so
// tests/avpx_rain_world_test.cpp can try it at its edges; d3d_render.cpp RainWorld_Make uses it once a level for every drop, and shaders/rain.vsh then
// moves each drop down its own column by the time alone.
//
// A drop starts at its module's top (its smallest y: y grows downwards) at x0, z0, and falls along its slant: for each unit it falls it drifts `slant`
// in x, as stock's rain drifts (5 metres a second in x against 15 to 23 down). Following that line down, it stops at the first of:
// - the stop of the roof map's cell it is over (Drake's avpx_rain_roofs.h: a roof's top, a ledge, the floor). A covered cell's stop is above the drop,
//   so one drifting in under a roof stops at the roof's edge;
// - the module's box, left in x (the drift is only ever towards +x);
// - the box's bottom.
// The line is followed in steps of half a cell (StepFor), never more than kMostSteps of them, so a hostile box as tall as the reader takes (2^25) costs
// no more than any other (Tao 3). Every sum is in 64 bits: a box is within +-2^24 (the reader's bounds).
#pragma once

#include "avpx_rain_roofs.h"

namespace AvPxRainWorld
{
	int const kMostSteps = 256;   // a drop's line is followed in at most this many steps

	// A module's box, as the reader keeps it (avpx_data.h AvPxRainModule): x, y, z min and max, each within +-2^24, every side more than 0
	struct Box
	{
		long long xMin = 0, yMin = 0, zMin = 0, xMax = 0, yMax = 0, zMax = 0;
	};

	// The step down a box's height: half a cell (the roof map's, or 500 with none), but never so small that the height takes more than kMostSteps of them
	inline long long StepFor(long long height, int cell)
	{
		long long const half = cell > 1 ? cell / 2 : 500;
		long long const most = height > 0 ? height / kMostSteps + 1 : 1;

		return half > most ? half : most;
	}

	// The y a drop starting at (x0, the box's top, z0) stops at, falling along its slant (0 or more) through the roof map `roofs` (none: the box alone)
	inline long long StopOf(Box const &box, long long x0, long long z0, double slant, AvPxRoofMap const *roofs)
	{
		long long const height = box.yMax - box.yMin;
		long long const step = StepFor(height, roofs && roofs->cellsX > 0 ? roofs->cell : 0);

		slant = slant > 0.0 ? slant : 0.0;

		for (int k = 1; k <= kMostSteps + 1; k++)
		{
			long long const y = box.yMin + (long long)k * step;
			long long const reached = y < box.yMax ? y : box.yMax;
			long long const before = reached - step > box.yMin ? reached - step : box.yMin;
			long long const x = x0 + (long long)(slant * (double)(reached - box.yMin));

			if (x >= box.xMax)
			{
				return before;   // it left the box in x within this step: it stops where the step began
			}

			if (roofs && roofs->cellsX > 0 && roofs->cellsZ > 0 && roofs->cell > 0
			    && roofs->stop.size() >= (size_t)roofs->cellsX * (size_t)roofs->cellsZ)
			{
				long long i = (x - box.xMin) / roofs->cell, j = (z0 - box.zMin) / roofs->cell;

				i = i < 0 ? 0 : (i < roofs->cellsX ? i : roofs->cellsX - 1);
				j = j < 0 ? 0 : (j < roofs->cellsZ ? j : roofs->cellsZ - 1);

				long long const cellStop = roofs->stop[(size_t)j * (size_t)roofs->cellsX + (size_t)i];

				if (reached > cellStop)
				{
					// it passed its cell's stop within this step: at the stop, or, a covered cell's being above where the step began, there
					return cellStop > before ? cellStop : before;
				}
			}

			if (reached >= box.yMax)
			{
				return box.yMax;
			}
		}

		return box.yMax;   // never reached: kMostSteps steps cover the height (StepFor)
	}
}
