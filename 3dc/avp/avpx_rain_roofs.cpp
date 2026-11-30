// See avpx_rain_roofs.h: THE RULE for where AvPx's rain can fall inside a ticked module, with no game state (the level's part is avpx_rain_roofs_level.cpp).
// Written 2026-11-29 by Melanikus (Drake) for the AvP port.

#include "alien_ways_map.h"
#include "avpx_rain_roofs.h"

#include <math.h>

namespace
{
	// How much a polygon must face up or down (its "up", from -1 to 1) to stop a falling drop: the alien ways' floor and ceiling kinds
	bool RoofFacesUp(AlienWaysPolygon const &p)
	{
		return AlienWays_KindOf(p.up) == kAlienWaysFloor;
	}

	bool RoofFacesDown(AlienWaysPolygon const &p)
	{
		return AlienWays_KindOf(p.up) == kAlienWaysCeiling;
	}

	// Whether (x, z) lies inside the polygon's corners seen from above (the crossing count: either winding, any corner count from 3 to 8)
	bool RoofInsideFromAbove(AlienWaysPolygon const &p, double x, double z)
	{
		bool inside = false;

		for (int i = 0, j = p.corners - 1; i < p.corners; j = i++)
		{
			double const zi = p.z[i], zj = p.z[j], xi = p.x[i], xj = p.x[j];

			if ((zi > z) != (zj > z) && x < (xj - xi) * (z - zi) / (zj - zi) + xi)
			{
				inside = !inside;
			}
		}

		return inside;
	}

	// The polygon's height (y) straight above or below (x, z), on the plane of its first three corners that make one; false when they make
	// none, or the plane stands on its edge seen from above
	bool RoofHeightAt(AlienWaysPolygon const &p, double x, double z, double *y)
	{
		double const ax = p.x[0], ay = p.y[0], az = p.z[0];

		for (int k = 2; k < p.corners; k++)
		{
			double const ux = p.x[1] - ax, uy = p.y[1] - ay, uz = p.z[1] - az;
			double const vx = p.x[k] - ax, vy = p.y[k] - ay, vz = p.z[k] - az;
			double const nx = uy * vz - uz * vy, ny = uz * vx - ux * vz, nz = ux * vy - uy * vx;
			double const length = sqrt(nx * nx + ny * ny + nz * nz);

			if (length > 0.0 && fabs(ny) > 1e-3 * length)
			{
				*y = ay - (nx * (x - ax) + nz * (z - az)) / ny;
				return true;
			}
		}

		return false;
	}
}

void AvPxRoofs_Make(std::vector<AlienWaysPolygon> const &polygons, int const box[6], int cell, AvPxRoofMap *out)
{
	*out = AvPxRoofMap();

	long long const width = (long long)box[3] - box[0], height = (long long)box[4] - box[1], depth = (long long)box[5] - box[2];

	if (width <= 0 || height <= 0 || depth <= 0 || cell <= 0)
	{
		return;   // no box: no map, the box rule stands
	}

	// Cells across and along, growing (each twice as wide) until the module's fit
	long long cellsX = (width + cell - 1) / cell, cellsZ = (depth + cell - 1) / cell;

	while (cellsX * cellsZ > kAvPxRoofMostCells)
	{
		cell *= 2;
		cellsX = (width + cell - 1) / cell;
		cellsZ = (depth + cell - 1) / cell;
	}

	out->cell = cell;
	out->cellsX = (int)cellsX;
	out->cellsZ = (int)cellsZ;
	out->stop.assign((size_t)(cellsX * cellsZ), box[4]);   // nothing met yet: the module's bottom
	std::vector<signed char> facing((size_t)(cellsX * cellsZ), 0);   // the first polygon met: +1 up, -1 down, 0 none

	for (AlienWaysPolygon const &p : polygons)
	{
		bool const up = RoofFacesUp(p), down = RoofFacesDown(p);

		if (!up && !down)
		{
			continue;   // a wall stops no falling drop
		}

		int least[3] = { p.x[0], p.y[0], p.z[0] }, most[3] = { p.x[0], p.y[0], p.z[0] };

		for (int c = 1; c < p.corners; c++)
		{
			int const at[3] = { p.x[c], p.y[c], p.z[c] };

			for (int k = 0; k < 3; k++)
			{
				least[k] = at[k] < least[k] ? at[k] : least[k];
				most[k] = at[k] > most[k] ? at[k] : most[k];
			}
		}

		// only what lies over the box, between its top and its bottom
		if (most[0] < box[0] || least[0] > box[3] || most[2] < box[2] || least[2] > box[5] || most[1] < box[1] || least[1] > box[4])
		{
			continue;
		}

		// the cells whose middles its x, z can hold: from its least to its most, held inside the grid (64 bits: corners lie within 64 km)
		long long i0 = ((long long)least[0] - box[0]) / cell, i1 = ((long long)most[0] - box[0]) / cell;
		long long j0 = ((long long)least[2] - box[2]) / cell, j1 = ((long long)most[2] - box[2]) / cell;

		i0 = i0 < 0 ? 0 : i0;
		j0 = j0 < 0 ? 0 : j0;
		i1 = i1 >= cellsX ? cellsX - 1 : i1;
		j1 = j1 >= cellsZ ? cellsZ - 1 : j1;

		for (long long j = j0; j <= j1; j++)
		{
			for (long long i = i0; i <= i1; i++)
			{
				double const x = (double)box[0] + ((double)i + 0.5) * cell, z = (double)box[2] + ((double)j + 0.5) * cell;
				double y = 0.0;

				if (!RoofInsideFromAbove(p, x, z) || !RoofHeightAt(p, x, z, &y))
				{
					continue;
				}

				// below the top (a polygon a little above it, lying on it, still counts), and above the stop met so far
				size_t const k = (size_t)(j * cellsX + i);

				if (y < (double)box[1] - 2.0 || y >= (double)out->stop[k])
				{
					continue;
				}

				double const held = y < (double)box[1] ? (double)box[1] : y;
				out->stop[k] = (int)held;   // inside the box: from its top to below its bottom
				facing[k] = up ? 1 : -1;
			}
		}
	}

	for (size_t k = 0; k < out->stop.size(); k++)
	{
		if (facing[k] >= 0 && (long long)out->stop[k] - box[1] >= kAvPxRoofLeastFall)
		{
			out->open.push_back((int)k);
		}
	}
}

