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

#include "avpx_data_rules.h"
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

	// The roof map's open cells' area inside the box, in square units: each open cell's x and z cut to the box (a box's last cells can be narrower).
	// With no roof map, the whole box is open. At most the box's own area, inside 64 bits (2^25 x 2^25)
	inline long long OpenArea(Box const &box, AvPxRoofMap const *roofs)
	{
		if (!roofs || roofs->cellsX <= 0 || roofs->cellsZ <= 0 || roofs->cell <= 0)
		{
			return (box.xMax - box.xMin) * (box.zMax - box.zMin);
		}

		long long area = 0;

		for (int const k : roofs->open)
		{
			if (k < 0 || k >= roofs->cellsX * roofs->cellsZ)
			{
				continue;
			}

			long long const x0 = box.xMin + (long long)(k % roofs->cellsX) * roofs->cell, z0 = box.zMin + (long long)(k / roofs->cellsX) * roofs->cell;
			long long const x1 = x0 + roofs->cell < box.xMax ? x0 + roofs->cell : box.xMax, z1 = z0 + roofs->cell < box.zMax ? z0 + roofs->cell : box.zMax;

			area += x1 > x0 && z1 > z0 ? (x1 - x0) * (z1 - z0) : 0;
		}

		return area;
	}

	// Every raining module's share of the level's pool, PER OPEN SKY (Vasquez's S1 on 8ef6db3a): its open area at its intensity, every share shrunk
	// alike when the level asks for more than the pool, so two rooms of one intensity rain alike under their skies whatever their roofs. None for a
	// module with no cell open to the sky. boxes, roofs (none: the whole box open) and intensities have one for each module.
	inline std::vector<int> SharesPerOpenSky(std::vector<Box> const &boxes, std::vector<AvPxRoofMap const *> const &roofs, std::vector<int> const &intensities,
	                                         int pool)
	{
		std::vector<long long> opens;
		std::vector<int> openIntensities, which;
		std::vector<int> shares(boxes.size(), 0);

		for (size_t m = 0; m < boxes.size(); m++)
		{
			long long const open = OpenArea(boxes[m], m < roofs.size() ? roofs[m] : nullptr);

			if (open > 0)
			{
				opens.push_back(open);
				openIntensities.push_back(m < intensities.size() ? intensities[m] : 0);
				which.push_back((int)m);
			}
		}

		// the readers' own sum (version 1's Colony density, at least one, every share shrunk alike past the pool), over the open areas alone
		std::vector<int> const open = AvPxRules::RainDrops(opens, openIntensities, pool);

		for (size_t i = 0; i < which.size() && i < open.size(); i++)
		{
			shares[(size_t)which[i]] = open[i];
		}

		return shares;
	}

	// A drop's place over open cell k of its module's roof map: (offsetX, offsetZ) inside the cell, 0 to cell - 1. True, with the place in *x and *z, when
	// it is inside the box; false when the cell is cut by the box's edge and the place falls past it (Vasquez's S2 on 8ef6db3a: clamped onto the edge,
	// such places made a sheet of rain on that face), or k isn't one of the map's cells: then the drop tries again.
	inline bool PointInOpenCell(Box const &box, AvPxRoofMap const &roofs, int k, int offsetX, int offsetZ, long long *x, long long *z)
	{
		if (roofs.cellsX <= 0 || roofs.cellsZ <= 0 || roofs.cell <= 0 || k < 0 || k >= roofs.cellsX * roofs.cellsZ)
		{
			return false;
		}

		long long const px = box.xMin + (long long)(k % roofs.cellsX) * roofs.cell + offsetX, pz = box.zMin + (long long)(k / roofs.cellsX) * roofs.cell + offsetZ;

		if (px < box.xMin || px >= box.xMax || pz < box.zMin || pz >= box.zMax)
		{
			return false;
		}

		*x = px;
		*z = pz;
		return true;
	}
}
