// avpx_water_edges.cpp: the rule for where AvPx's water meets the level: the wall cut, the calm, the rooms (avpx_water_edges.h says what each is).
//
// WHAT IT IS FOR. A water surface should know its surroundings: where the level's walls meet it (so waves and rings can stop at a wall), how
// sheltered each part is under a roof (so the wind's waves fade there), and which parts are cut off from each other by walls (so a ring does not
// pass through them). This file works those three things out from the level's polygons. It holds no game state, so tests/avpx_water_edges_test.cpp
// and the level editor can run it; the level's part is avpx_water_edges_level.cpp. Every number from the level is held to what it can be first.
//
// READ FIRST: AvPxWaterEdges_Make (the order), then AvPxWaterCut_Lines (one polygon to a line), AvPxWaterCalm_Make and AvPxWaterRooms_Make.

#include "alien_ways_map.h"
#include "avpx_water_edges.h"
#include "real_numbers.h"   // IsNaN: a place that is no number, told by its bits (the release build's fast rules can't be trusted to)

#include <limits.h>
#include <math.h>

// The rule's helpers, private to this file: the line and side tests, the cut of one polygon, the clip of a line against a rectangle, the links
// between corners, the flood that numbers rooms, and the calm's band.
namespace
{
	// THE HAIR (avpx_water_edges.h (c)): the rooms' links are tested as if every corner lay this far past its place, across x and along z, so no
	// corner lies exactly on a line and no link runs exactly through a line's end. Powers of 2, so added to a place within AvPx's bound they are
	// kept to the last bit; two different ones, so a slanted line through two corners doesn't pass through both hairs either
	double const kWaterHairX = 1.0 / 1024.0;
	double const kWaterHairZ = 1.0 / 2048.0;

	// Whether a number is a place the rule takes: within AvPx's own bound on a place (avpx_rain_roofs.h)
	bool WaterPlaceFits(long long v)
	{
		return v >= -kAvPxRoofFarthest && v <= kAvPxRoofFarthest;
	}

	// Two ends of a polygon's side, put in one order (the smaller x, then z, then y first), so the place where it meets the water is worked out the
	// same way, to the last bit, for both polygons that share that side: the lines of a wall made of several polygons then meet exactly
	void WaterSideInOrder(double const a[3], double const b[3], double const **first, double const **second)
	{
		bool const aFirst = a[0] < b[0] || (a[0] == b[0] && (a[2] < b[2] || (a[2] == b[2] && a[1] <= b[1])));

		*first = aFirst ? a : b;
		*second = aFirst ? b : a;
	}

	// 2D: which side of the line from (ax, az) to (bx, bz) the place (px, pz) is on: above 0 on one side, below 0 on the other, 0 on it
	double WaterSide(double ax, double az, double bx, double bz, double px, double pz)
	{
		return (bx - ax) * (pz - az) - (bz - az) * (px - ax);
	}

	// Whether the link from P to Q crosses the line from A to B. A place exactly on a line counts as on its "0 or below" side, for both tests, so a
	// place on the line goes with one side only and two lines that meet at an end leave no gap between them
	bool WaterCrosses(AvPxWaterEdgeLine const &line, double px, double pz, double qx, double qz)
	{
		bool const p = WaterSide(line.x0, line.z0, line.x1, line.z1, px, pz) > 0.0;
		bool const q = WaterSide(line.x0, line.z0, line.x1, line.z1, qx, qz) > 0.0;
		bool const a = WaterSide(px, pz, qx, qz, line.x0, line.z0) > 0.0;
		bool const b = WaterSide(px, pz, qx, qz, line.x1, line.z1) > 0.0;

		return p != q && a != b;
	}

	// How far (x, z) is from the line, and on which side: above 0 on the side its polygon faces
	double WaterSignedDistance(AvPxWaterEdgeLine const &line, double x, double z)
	{
		double const dx = line.x1 - line.x0, dz = line.z1 - line.z0;
		double const length2 = dx * dx + dz * dz;
		double t = length2 > 0.0 ? ((x - line.x0) * dx + (z - line.z0) * dz) / length2 : 0.0;

		t = t < 0.0 ? 0.0 : (t > 1.0 ? 1.0 : t);

		double const ox = x - (line.x0 + t * dx), oz = z - (line.z0 + t * dz);
		double const apart = sqrt(ox * ox + oz * oz);
		double const side = (x - line.x0) * line.facing[0] + (z - line.z0) * line.facing[2];

		return side < 0.0 ? -apart : apart;
	}

	// The polygon's line on the still water at y, or false. Its corners are checked by the caller (3 to kAlienWaysMostCorners, places that fit)
	bool WaterCutPolygon(AlienWaysPolygon const &p, double y, AvPxWaterEdgeLine *line, bool *touching)
	{
		*touching = false;

		bool above = false;

		for (int c = 0; c < p.corners; c++)
		{
			above = above || (double)p.y[c] < y;
		}

		if (!above)
		{
			return false;   // under the water, or lying on it: no wall meets the water there
		}

		// the places where its sides meet the water's plane: a corner on it, or a side whose ends lie on either side of it (at most one a side)
		double at[kAlienWaysMostCorners][2];
		int count = 0;

		for (int c = 0; c < p.corners; c++)
		{
			int const n = (c + 1) % p.corners;
			double const a[3] = { (double)p.x[c], (double)p.y[c], (double)p.z[c] };
			double const b[3] = { (double)p.x[n], (double)p.y[n], (double)p.z[n] };

			if (a[1] == y)
			{
				at[count][0] = a[0];
				at[count][1] = a[2];
				count++;
			}
			else if ((a[1] < y) != (b[1] < y) && b[1] != y)
			{
				double const *first = 0, *second = 0;

				WaterSideInOrder(a, b, &first, &second);

				double const t = (y - first[1]) / (second[1] - first[1]);

				at[count][0] = first[0] + t * (second[0] - first[0]);
				at[count][1] = first[2] + t * (second[2] - first[2]);
				count++;
			}
		}

		// the two places farthest apart (a polygon that isn't flat or isn't convex can give more than two)
		int best0 = -1, best1 = -1;
		double most = 0.0;

		for (int i = 0; i < count; i++)
		{
			for (int j = i + 1; j < count; j++)
			{
				double const dx = at[j][0] - at[i][0], dz = at[j][1] - at[i][1];
				double const apart = dx * dx + dz * dz;

				if (apart > most)
				{
					most = apart;
					best0 = i;
					best1 = j;
				}
			}
		}

		// Its facing: Newell's sums over its corners, as AlienWays_HowMuchItFacesUp works them out (alien_ways_map.cpp)
		double nx = 0.0, ny = 0.0, nz = 0.0;

		for (int i = 0; i < p.corners; i++)
		{
			int const j = (i + 1) % p.corners;

			nx += ((double)p.y[i] - p.y[j]) * ((double)p.z[i] + p.z[j]);
			ny += ((double)p.z[i] - p.z[j]) * ((double)p.x[i] + p.x[j]);
			nz += ((double)p.x[i] - p.x[j]) * ((double)p.y[i] + p.y[j]);
		}

		double const size = sqrt(nx * nx + ny * ny + nz * nz);
		double const level = sqrt(nx * nx + nz * nz);

		// a line of less than a unit, or a facing with no size or one with no part along the water (flat): it only touches the water
		if (best0 < 0 || most < 1.0 || !(size > 0.0) || !(level > 1e-9 * size))
		{
			*touching = true;
			return false;
		}

		nx /= size;
		ny /= size;
		nz /= size;

		// turned round when the facing the level stores points the other way (none stored: all 0, the corners' own facing stands)
		double const stored = (double)p.facing[0] * nx + (double)p.facing[1] * ny + (double)p.facing[2] * nz;

		line->eitherSide = p.facing[0] == 0.0f && p.facing[1] == 0.0f && p.facing[2] == 0.0f;

		if (stored < 0.0)
		{
			nx = -nx;
			ny = -ny;
			nz = -nz;
		}

		line->facing[0] = nx;
		line->facing[1] = ny;
		line->facing[2] = nz;

		// THE RUN PER RISE (avpx_water_edges.h): the facing's y over its level part. y grows down, so a facing up (a beach) gives less than 0
		double const run = ny / (level / size);

		line->runPerRise = run > kAvPxWaterEdgeMostRun ? kAvPxWaterEdgeMostRun : (run < -kAvPxWaterEdgeMostRun ? -kAvPxWaterEdgeMostRun : run);

		// its ends in the order that puts its open water on the side WaterSide gives above 0 (the rooms' rule for a corner on a line)
		double ax = at[best0][0], az = at[best0][1], bx = at[best1][0], bz = at[best1][1];

		if (WaterSide(ax, az, bx, bz, ax + nx, az + nz) < 0.0)
		{
			double const sx = ax, sz = az;

			ax = bx;
			az = bz;
			bx = sx;
			bz = sz;
		}

		line->x0 = ax;
		line->z0 = az;
		line->x1 = bx;
		line->z1 = bz;
		line->door = p.door;
		line->invisible = p.invisible != 0;
		return true;
	}

	// The buckets a line is listed in: every one within reach of it. Its bounds, in buckets, held inside the grid
	void WaterBucketsOf(AvPxWaterEdgeLine const &line, AvPxWaterCut const &cut, long long *i0, long long *i1, long long *j0, long long *j1)
	{
		double const xLeast = (line.x0 < line.x1 ? line.x0 : line.x1) - kAvPxWaterEdgeReach, xMost = (line.x0 > line.x1 ? line.x0 : line.x1) + kAvPxWaterEdgeReach;
		double const zLeast = (line.z0 < line.z1 ? line.z0 : line.z1) - kAvPxWaterEdgeReach, zMost = (line.z0 > line.z1 ? line.z0 : line.z1) + kAvPxWaterEdgeReach;

		*i0 = (long long)floor((xLeast - cut.x0) / cut.bucket);
		*i1 = (long long)floor((xMost - cut.x0) / cut.bucket);
		*j0 = (long long)floor((zLeast - cut.z0) / cut.bucket);
		*j1 = (long long)floor((zMost - cut.z0) / cut.bucket);
		*i0 = *i0 < 0 ? 0 : *i0;
		*j0 = *j0 < 0 ? 0 : *j0;
		*i1 = *i1 >= cut.bucketsX ? cut.bucketsX - 1 : *i1;
		*j1 = *j1 >= cut.bucketsZ ? cut.bucketsZ - 1 : *j1;
	}

	// How far the line is from the rectangle x0..x1, z0..z1, its edges in it: 0 when it touches or crosses it. Otherwise the two nearest places are
	// an end of the line and the rectangle, or a corner of the rectangle and the line, so those are all it looks at
	double WaterApartFromBox(AvPxWaterEdgeLine const &line, double x0, double z0, double x1, double z1)
	{
		// the part of the line inside the rectangle: t runs from 0 at its first end to 1 at its second, and each side of the rectangle cuts it from
		// one end (Liang and Barsky's way). towards[k] * t <= slack[k] for each side k
		double const dx = line.x1 - line.x0, dz = line.z1 - line.z0;
		double const towards[4] = { -dx, dx, -dz, dz };
		double const slack[4] = { line.x0 - x0, x1 - line.x0, line.z0 - z0, z1 - line.z0 };
		double from = 0.0, to = 1.0;
		bool inside = true;

		for (int k = 0; k < 4 && inside; k++)
		{
			if (towards[k] == 0.0)
			{
				inside = slack[k] >= 0.0;   // running along this side: inside only if it lies on the inner side of it
			}
			else if (towards[k] < 0.0)
			{
				from = slack[k] / towards[k] > from ? slack[k] / towards[k] : from;
			}
			else
			{
				to = slack[k] / towards[k] < to ? slack[k] / towards[k] : to;
			}
		}

		if (inside && from <= to)
		{
			return 0.0;
		}

		double best = -1.0;
		double const ends[2][2] = { { line.x0, line.z0 }, { line.x1, line.z1 } };

		for (auto const &end : ends)
		{
			double const ox = end[0] < x0 ? x0 - end[0] : (end[0] > x1 ? end[0] - x1 : 0.0);
			double const oz = end[1] < z0 ? z0 - end[1] : (end[1] > z1 ? end[1] - z1 : 0.0);
			double const apart = sqrt(ox * ox + oz * oz);

			best = best < 0.0 || apart < best ? apart : best;
		}

		double const corners[4][2] = { { x0, z0 }, { x1, z0 }, { x0, z1 }, { x1, z1 } };

		for (auto const &corner : corners)
		{
			double const apart = fabs(WaterSignedDistance(line, corner[0], corner[1]));

			best = apart < best ? apart : best;
		}

		return best;
	}

	// The rooms' corners (their columns, or their rows) from least to most, as first and last numbers held inside 0 .. count - 1: every corner whose
	// place lies between them is among them (a few more may be: the caller checks each at its own place). None (first past last) when the numbers
	// aren't
	void WaterCornersAround(double least, double most, int origin, long long spacing, int count, int *first, int *last)
	{
		double const a = floor((least - origin) / (double)spacing), b = floor((most - origin) / (double)spacing) + 1.0;

		if (IsNaN(a) || IsNaN(b))
		{
			*first = count;
			*last = -1;
			return;
		}

		*first = a < 0.0 ? 0 : (a > count - 1 ? count : (int)a);
		*last = b < 0.0 ? -1 : (b > count - 1 ? count - 1 : (int)b);
	}

	// THE LINKS one line shuts (avpx_water_edges.h (c)): shutX for (i, j)-(i + 1, j), shutZ for (i, j)-(i, j + 1), each set to mark where it wasn't shut
	// yet, each corner taken a hair past its place (kWaterHairX, kWaterHairZ). A line crosses a row of corners (one z) at one x, so only the links
	// beside that x are tested, and likewise for a column; the one before and after are tested too, so a crossing at a link's very end is found.
	// False past the work allowed (made->tests counts it)
	bool WaterShutLinks(AvPxWaterEdgeLine const &line, AvPxWaterArea const &area, AvPxWaterRooms *made, unsigned char mark, std::vector<unsigned char> *shutX,
		std::vector<unsigned char> *shutZ)
	{
		int const nx = made->cornersX, nz = made->cornersZ;
		double const spacing = (double)made->spacing;
		double const xLeast = line.x0 < line.x1 ? line.x0 : line.x1, xMost = line.x0 > line.x1 ? line.x0 : line.x1;
		double const zLeast = line.z0 < line.z1 ? line.z0 : line.z1, zMost = line.z0 > line.z1 ? line.z0 : line.z1;

		if (xMost < area.xMin || xLeast > area.xMax || zMost < area.zMin || zLeast > area.zMax)
		{
			return true;   // in the reach around the rectangle, but past its corners
		}

		// the rows it spans (z), each tested at the links around the x where it crosses
		if (line.z1 != line.z0 && nx >= 2)
		{
			long long const j0 = (long long)floor((zLeast - area.zMin) / spacing), j1 = (long long)ceil((zMost - area.zMin) / spacing);

			for (long long j = j0 < 0 ? 0 : j0; j <= j1 && j < nz; j++)
			{
				double const z = AvPxWaterRooms_CornerZ(*made, area, (int)j) + kWaterHairZ;

				if (z < zLeast || z > zMost)
				{
					continue;
				}

				double const x = line.x0 + (z - line.z0) * (line.x1 - line.x0) / (line.z1 - line.z0);
				long long const i = (long long)floor((x - area.xMin) / spacing);

				for (long long ii = i - 1; ii <= i + 1; ii++)
				{
					if (ii < 0 || ii > nx - 2)
					{
						continue;
					}

					if (++made->tests > kAvPxWaterRoomMostTests)
					{
						return false;
					}

					unsigned char &link = (*shutX)[(size_t)j * (size_t)(nx - 1) + (size_t)ii];

					if (link == 0 && WaterCrosses(line, AvPxWaterRooms_CornerX(*made, area, (int)ii) + kWaterHairX, z,
					                              AvPxWaterRooms_CornerX(*made, area, (int)ii + 1) + kWaterHairX, z))
					{
						link = mark;
					}
				}
			}
		}

		// the columns it spans (x), each tested at the links around the z where it crosses
		if (line.x1 != line.x0 && nz >= 2)
		{
			long long const i0 = (long long)floor((xLeast - area.xMin) / spacing), i1 = (long long)ceil((xMost - area.xMin) / spacing);

			for (long long i = i0 < 0 ? 0 : i0; i <= i1 && i < nx; i++)
			{
				double const x = AvPxWaterRooms_CornerX(*made, area, (int)i) + kWaterHairX;

				if (x < xLeast || x > xMost)
				{
					continue;
				}

				double const z = line.z0 + (x - line.x0) * (line.z1 - line.z0) / (line.x1 - line.x0);
				long long const j = (long long)floor((z - area.zMin) / spacing);

				for (long long jj = j - 1; jj <= j + 1; jj++)
				{
					if (jj < 0 || jj > nz - 2)
					{
						continue;
					}

					if (++made->tests > kAvPxWaterRoomMostTests)
					{
						return false;
					}

					unsigned char &link = (*shutZ)[(size_t)jj * (size_t)nx + (size_t)i];

					if (link == 0 && WaterCrosses(line, x, AvPxWaterRooms_CornerZ(*made, area, (int)jj) + kWaterHairZ, x,
					                              AvPxWaterRooms_CornerZ(*made, area, (int)jj + 1) + kWaterHairZ))
					{
						link = mark;
					}
				}
			}
		}

		return true;
	}

	// The corners joined to corner k: through each of its four links that is open; -1 for none
	void WaterNextTo(int k, int nx, int nz, std::vector<unsigned char> const &shutX, std::vector<unsigned char> const &shutZ, int next[4])
	{
		int const i = k % nx, j = k / nx;

		next[0] = i + 1 < nx && !shutX[(size_t)j * (size_t)(nx - 1) + (size_t)i] ? k + 1 : -1;
		next[1] = i > 0 && !shutX[(size_t)j * (size_t)(nx - 1) + (size_t)(i - 1)] ? k - 1 : -1;
		next[2] = j + 1 < nz && !shutZ[(size_t)j * (size_t)nx + (size_t)i] ? k + nx : -1;
		next[3] = j > 0 && !shutZ[(size_t)(j - 1) * (size_t)nx + (size_t)i] ? k - nx : -1;
	}

	// THE FLOOD: each corner with no room yet (0), and one it may take (take, if given, says 1), starts the next room, numbered from *rooms + 1, in
	// the corners' order (z, then x), and takes every such corner it is joined to (a list of corners still to visit, no recursion). Numbered past
	// kAvPxWaterMostRooms too, so the count is whole
	void WaterFlood(int nx, int nz, std::vector<unsigned char> const &shutX, std::vector<unsigned char> const &shutZ, std::vector<unsigned char> const *take,
		std::vector<int> *room, int *rooms)
	{
		std::vector<int> toVisit;

		for (size_t start = 0; start < room->size(); start++)
		{
			if ((*room)[start] != 0 || (take && !(*take)[start]))
			{
				continue;
			}

			++*rooms;
			(*room)[start] = *rooms;
			toVisit.assign(1, (int)start);

			while (!toVisit.empty())
			{
				int const k = toVisit.back();
				int next[4];

				toVisit.pop_back();
				WaterNextTo(k, nx, nz, shutX, shutZ, next);

				for (int const n : next)
				{
					if (n >= 0 && (*room)[(size_t)n] == 0 && (!take || (*take)[(size_t)n]))
					{
						(*room)[(size_t)n] = *rooms;
						toVisit.push_back(n);
					}
				}
			}
		}
	}

	// THE CALM'S BAND, ITS LINKS (avpx_water_edges.h (b)): the links between the calm's cells' middles that a line the game draws crosses (shutX for
	// (i, j)-(i + 1, j), shutZ for (i, j)-(i, j + 1)). The rooms' own rule does it (WaterShutLinks), on a grid whose corners are the cells' middles:
	// the first half a cell in from the rectangle's first corner, then every cell (the roof map's cell is 1 m, or that doubled: never odd). Lines of
	// polygons the game never draws, and the doors' faces where they stand shut, shut nothing here. False when that grid can't be placed in the
	// world's numbers, or past kAvPxWaterRoomMostTests (*tests says how far it got)
	bool WaterBandLinks(AvPxWaterCut const &cut, AvPxWaterArea const &area, int cell, int cellsX, int cellsZ, std::vector<unsigned char> *shutX,
		std::vector<unsigned char> *shutZ, long long *tests, long long *shut)
	{
		*tests = 0;
		*shut = 0;

		if (cell <= 0 || cellsX <= 0 || cellsZ <= 0)
		{
			return false;
		}

		// in 64 bits, then checked to fit the int an area holds (Tao 3)
		long long const xMin = (long long)area.xMin + cell / 2, zMin = (long long)area.zMin + cell / 2;
		long long const xMax = xMin + (long long)(cellsX - 1) * cell, zMax = zMin + (long long)(cellsZ - 1) * cell;

		if (xMax > INT_MAX || zMax > INT_MAX)
		{
			return false;
		}

		AvPxWaterArea middles = area;
		AvPxWaterRooms grid;

		middles.xMin = (int)xMin;
		middles.zMin = (int)zMin;
		middles.xMax = (int)xMax;
		middles.zMax = (int)zMax;
		grid.spacing = cell;
		grid.cornersX = cellsX;
		grid.cornersZ = cellsZ;
		shutX->assign((size_t)(cellsX - 1) * (size_t)cellsZ, 0);
		shutZ->assign((size_t)cellsX * (size_t)(cellsZ - 1), 0);

		for (AvPxWaterEdgeLine const &line : cut.lines)
		{
			if (line.invisible)
			{
				continue;   // a lid, an invisible wall: the water under it is seen, and the wind passes it
			}

			if (!WaterShutLinks(line, middles, &grid, 1, shutX, shutZ))
			{
				*tests = grid.tests;
				return false;
			}
		}

		*tests = grid.tests;

		for (std::vector<unsigned char> const *links : { shutX, shutZ })
		{
			for (unsigned char const s : *links)
			{
				*shut += s != 0 ? 1 : 0;
			}
		}

		return true;
	}

	// THE CALM'S BAND, ITS DISTANCES: for each cell, how far it is from the nearest cell of the other kind, in fifths of a cell: from the covered
	// cells (fromOpen false: the open cells' distances) or from the open ones (fromOpen true: the covered cells'). A step to a cell beside it is 5,
	// a step across a corner 7 (the diagonal is 1.41 cells; 7/5 is 1.4), and a step is taken only through links that are open: a corner step only
	// when all four links round its square are, so it never slips between two lines that meet. Every cell of the starting kind starts at 0, all
	// at once; a list of cells for each distance takes them out in order, as the distances only grow (no sorting, no recursion). A cell farther
	// than most stays at most + 1: past the band, where its calm no longer changes. False past kAvPxWaterRoomMostTests (*tests counts 8 for each
	// cell settled, on top of what it held)
	bool WaterBandDistances(int nx, int nz, std::vector<unsigned char> const &shutX, std::vector<unsigned char> const &shutZ,
		std::vector<double> const &raw, bool fromOpen, int most, std::vector<int> *distance, long long *tests)
	{
		size_t const cells = (size_t)nx * (size_t)nz;

		if (nx <= 0 || nz <= 0 || most < 0 || raw.size() != cells || shutX.size() != (size_t)(nx - 1) * (size_t)nz ||
			shutZ.size() != (size_t)nx * (size_t)(nz - 1))
		{
			return false;
		}

		distance->assign(cells, most + 1);

		std::vector<std::vector<int>> atDistance((size_t)most + 1);

		for (size_t k = 0; k < cells; k++)
		{
			if ((raw[k] > 0.0) == fromOpen)
			{
				(*distance)[k] = 0;
				atDistance[0].push_back((int)k);
			}
		}

		// the eight steps: across x, along z, and the four corners
		int const stepX[8] = { 1, -1, 0, 0, 1, 1, -1, -1 };
		int const stepZ[8] = { 0, 0, 1, -1, 1, -1, 1, -1 };

		for (int d = 0; d <= most; d++)
		{
			std::vector<int> &these = atDistance[(size_t)d];

			// a step is 5 or more, so nothing is added to this list while it is read
			for (size_t at = 0; at < these.size(); at++)
			{
				int const k = these[at];

				if ((*distance)[(size_t)k] != d)
				{
					continue;   // reached again later by a shorter way: already settled
				}

				*tests += 8;

				if (*tests > kAvPxWaterRoomMostTests)
				{
					return false;
				}

				int const i = k % nx, j = k / nx;

				for (int s = 0; s < 8; s++)
				{
					int const ii = i + stepX[s], jj = j + stepZ[s];

					if (ii < 0 || ii >= nx || jj < 0 || jj >= nz)
					{
						continue;
					}

					// the square the step crosses, by its first corner (for a step across x or along z, the link's own first end)
					int const i0 = ii < i ? ii : i, j0 = jj < j ? jj : j;
					bool open = true;

					if (stepZ[s] == 0)
					{
						open = !shutX[(size_t)j * (size_t)(nx - 1) + (size_t)i0];
					}
					else if (stepX[s] == 0)
					{
						open = !shutZ[(size_t)j0 * (size_t)nx + (size_t)i];
					}
					else
					{
						open = !shutX[(size_t)j0 * (size_t)(nx - 1) + (size_t)i0] && !shutX[(size_t)(j0 + 1) * (size_t)(nx - 1) + (size_t)i0] &&
							!shutZ[(size_t)j0 * (size_t)nx + (size_t)i0] && !shutZ[(size_t)j0 * (size_t)nx + (size_t)(i0 + 1)];
					}

					int const next = d + ((stepX[s] != 0 && stepZ[s] != 0) ? 7 : 5);
					size_t const n = (size_t)jj * (size_t)nx + (size_t)ii;

					if (open && next <= most && next < (*distance)[n])
					{
						(*distance)[n] = next;
						atDistance[(size_t)next].push_back((int)n);
					}
				}
			}

			std::vector<int>().swap(these);   // read once: its memory goes back now, not at the end
		}

		return true;
	}

	// THE CALM'S BAND (avpx_water_edges.h (b)): out's calm from each cell's distance to the other kind, round the cut's lines. Its cell, cellsX and
	// cellsZ are set; raw is 1 for an open cell and 0 for a covered one. False, with nothing written but the work, when the band can't be made:
	// then the old rule makes the calm
	bool WaterCalmBand(AvPxWaterCut const &cut, AvPxWaterArea const &area, std::vector<double> const &raw, AvPxWaterCalm *out)
	{
		int const nx = out->cellsX, nz = out->cellsZ, cell = out->cell;
		double const fifth = cell / 5.0, half = cell / 2.0, band = kAvPxWaterCalmBand;

		// the steps after which a cell is past the band: its distance less half a cell is half the band or more
		int const most = (int)ceil((band / 2.0 + half) / fifth);
		std::vector<unsigned char> shutX, shutZ;
		std::vector<int> toCovered, toOpen;
		long long tests = 0, shut = 0;
		bool const made = WaterBandLinks(cut, area, cell, nx, nz, &shutX, &shutZ, &tests, &shut) &&
			WaterBandDistances(nx, nz, shutX, shutZ, raw, false, most, &toCovered, &tests) &&
			WaterBandDistances(nx, nz, shutX, shutZ, raw, true, most, &toOpen, &tests);

		out->bandTests = tests;

		if (!made || out->calm.size() != raw.size())
		{
			return false;
		}

		for (size_t k = 0; k < raw.size(); k++)
		{
			bool const open = raw[k] > 0.0;
			double const away = (open ? toCovered[k] : toOpen[k]) * fifth - half;   // from the middle to the edge between the kinds, near enough
			double const s = open ? away : -away;
			double const t0 = (s + band / 2.0) / band;
			double const t = t0 < 0.0 ? 0.0 : (t0 > 1.0 ? 1.0 : t0);

			out->calm[k] = (unsigned char)lround(t * t * (3.0 - 2.0 * t) * 255.0);
		}

		out->band = kAvPxWaterCalmBand;
		out->bandShut = shut;
		return true;
	}
}

// Whether the rule takes an area: every place within kAvPxRoofFarthest, some width and depth, a square above 0. Every public function below asks
// this first and makes nothing for an area that fails.
bool AvPxWaterArea_Fits(AvPxWaterArea const &area)
{
	return WaterPlaceFits(area.xMin) && WaterPlaceFits(area.zMin) && WaterPlaceFits(area.xMax) && WaterPlaceFits(area.zMax) && WaterPlaceFits(area.y) &&
		area.xMax > area.xMin && area.zMax > area.zMin && area.square > 0;
}

// The lines alone, as the cut makes them (no buckets): for each polygon of 3 to kAlienWaysMostCorners corners whose places all fit, around the
// rectangle and its reach and with corners on both sides of the water's height (or on it), one line where it meets the still water. A polygon
// that fails is passed over and counted; at most kAvPxWaterEdgeMostLines lines. Used for the walls and for the doors' faces at their shut places.
void AvPxWaterCut_Lines(std::vector<AlienWaysPolygon> const &polygons, AvPxWaterArea const &area, std::vector<AvPxWaterEdgeLine> *lines,
	AvPxWaterCutCounts *counts)
{
	if (!lines || !counts)
	{
		return;
	}

	lines->clear();
	*counts = AvPxWaterCutCounts();

	if (!AvPxWaterArea_Fits(area))
	{
		return;
	}

	double const y = area.y;
	double const xLeast = (double)area.xMin - kAvPxWaterEdgeReach, xMost = (double)area.xMax + kAvPxWaterEdgeReach;
	double const zLeast = (double)area.zMin - kAvPxWaterEdgeReach, zMost = (double)area.zMax + kAvPxWaterEdgeReach;

	for (size_t k = 0; k < polygons.size(); k++)
	{
		AlienWaysPolygon const &p = polygons[k];

		counts->looked++;

		// HOSTILE NUMBERS (Tao 3): only the corners its record holds, each a place the rule takes
		bool fits = p.corners >= 3 && p.corners <= kAlienWaysMostCorners;

		for (int c = 0; fits && c < p.corners; c++)
		{
			fits = WaterPlaceFits(p.x[c]) && WaterPlaceFits(p.y[c]) && WaterPlaceFits(p.z[c]);
		}

		if (!fits)
		{
			counts->passedOver++;
			continue;
		}

		// only a polygon around the rectangle and its reach, with corners on both sides of the water's height (or on it)
		int least[3] = { p.x[0], p.y[0], p.z[0] }, most[3] = { p.x[0], p.y[0], p.z[0] };

		for (int c = 1; c < p.corners; c++)
		{
			int const v[3] = { p.x[c], p.y[c], p.z[c] };

			for (int a = 0; a < 3; a++)
			{
				least[a] = v[a] < least[a] ? v[a] : least[a];
				most[a] = v[a] > most[a] ? v[a] : most[a];
			}
		}

		if (most[0] < xLeast || least[0] > xMost || most[2] < zLeast || least[2] > zMost || (double)least[1] > y || (double)most[1] < y)
		{
			continue;
		}

		AvPxWaterEdgeLine line;
		bool touching = false;

		if (!WaterCutPolygon(p, y, &line, &touching))
		{
			counts->touching += touching ? 1 : 0;
			continue;
		}

		if (lines->size() >= (size_t)kAvPxWaterEdgeMostLines)
		{
			counts->pastCap++;
			continue;
		}

		line.polygon = (int)k;
		lines->push_back(line);
		counts->doors += line.door != 0 ? 1 : 0;
		counts->invisible += line.invisible ? 1 : 0;
		counts->eitherSide += line.eitherSide ? 1 : 0;
	}
}

// The cut of one surface: the lines (above) and a grid of buckets over the rectangle and its reach, each line listed in every bucket within reach of
// it, so the nearest line to a place is found among its own bucket's lines only. The buckets' side doubles from kAvPxWaterEdgeBucket until their
// count and the lines listed in them fit their caps. An area the rule refuses gives no cut (bucket 0).
void AvPxWaterCut_Make(std::vector<AlienWaysPolygon> const &polygons, AvPxWaterArea const &area, AvPxWaterCut *out)
{
	*out = AvPxWaterCut();

	if (!AvPxWaterArea_Fits(area))
	{
		return;
	}

	AvPxWaterCut_Lines(polygons, area, &out->lines, &out->counts);

	// THE BUCKETS over the rectangle and its reach: from kAvPxWaterEdgeBucket, each side twice as long until the buckets, and the lines listed in
	// them, fit their caps. A bucket as big as the whole grid lists each line once, so this ends (at most kAvPxWaterEdgeMostLines listed)
	long long const width = (long long)area.xMax - area.xMin + 2LL * kAvPxWaterEdgeReach, depth = (long long)area.zMax - area.zMin + 2LL * kAvPxWaterEdgeReach;
	long long side = kAvPxWaterEdgeBucket;

	out->x0 = area.xMin - kAvPxWaterEdgeReach;
	out->z0 = area.zMin - kAvPxWaterEdgeReach;

	for (;;)
	{
		long long const across = (width + side - 1) / side, along = (depth + side - 1) / side;

		if (across * along <= kAvPxWaterEdgeMostBuckets)
		{
			out->bucket = (int)side;
			out->bucketsX = (int)across;
			out->bucketsZ = (int)along;

			long long listed = 0;

			for (AvPxWaterEdgeLine const &line : out->lines)
			{
				long long i0 = 0, i1 = 0, j0 = 0, j1 = 0;

				WaterBucketsOf(line, *out, &i0, &i1, &j0, &j1);
				listed += i1 >= i0 && j1 >= j0 ? (i1 - i0 + 1) * (j1 - j0 + 1) : 0;
			}

			if (listed <= kAvPxWaterEdgeMostListed || (across == 1 && along == 1))
			{
				break;
			}
		}

		side *= 2;
	}

	// each bucket's lines, in the lines' order: counted, then placed
	size_t const buckets = (size_t)out->bucketsX * (size_t)out->bucketsZ;

	out->bucketStart.assign(buckets + 1, 0);

	for (int pass = 0; pass < 2; pass++)
	{
		std::vector<int> next;

		if (pass == 1)
		{
			for (size_t b = 0; b < buckets; b++)
			{
				out->bucketStart[b + 1] += out->bucketStart[b];
			}

			out->bucketLines.assign((size_t)out->bucketStart[buckets], 0);
			next.assign(out->bucketStart.begin(), out->bucketStart.end() - 1);
		}

		for (size_t l = 0; l < out->lines.size(); l++)
		{
			long long i0 = 0, i1 = 0, j0 = 0, j1 = 0;

			WaterBucketsOf(out->lines[l], *out, &i0, &i1, &j0, &j1);

			for (long long j = j0; j <= j1; j++)
			{
				for (long long i = i0; i <= i1; i++)
				{
					size_t const b = (size_t)(j * out->bucketsX + i);

					if (pass == 0)
					{
						out->bucketStart[b + 1]++;
					}
					else
					{
						out->bucketLines[(size_t)next[b]++] = (int)l;
					}
				}
			}
		}
	}
}

// The nearest line to (x, z) within kAvPxWaterEdgeReach: true and *out when there is one; false (and *out as for none) for no cut, a place that is
// not a number, or one past the buckets. A tie goes to the line found first. The sign of the distance means nothing past a line's end (see the header).
bool AvPxWaterCut_Nearest(AvPxWaterCut const &cut, double x, double z, AvPxWaterNearest *out)
{
	*out = AvPxWaterNearest();
	out->distance = kAvPxWaterEdgeReach;

	if (cut.bucket <= 0 || IsNaN(x) || IsNaN(z))
	{
		return false;   // no cut, or a place that is no number
	}

	double const fi = floor((x - cut.x0) / cut.bucket), fj = floor((z - cut.z0) / cut.bucket);

	if (fi < 0.0 || fj < 0.0 || fi >= cut.bucketsX || fj >= cut.bucketsZ)
	{
		return false;   // past the buckets: farther than the reach from every line
	}

	size_t const b = (size_t)fj * (size_t)cut.bucketsX + (size_t)fi;

	if (b + 1 >= cut.bucketStart.size())
	{
		return false;
	}

	double best = kAvPxWaterEdgeReach;

	for (int k = cut.bucketStart[b]; k < cut.bucketStart[b + 1]; k++)
	{
		if (k < 0 || (size_t)k >= cut.bucketLines.size())
		{
			continue;
		}

		int const l = cut.bucketLines[(size_t)k];

		if (l < 0 || (size_t)l >= cut.lines.size())
		{
			continue;
		}

		// the sign is the side of the line's whole straight line, so past one of its ends it means nothing (avpx_water_edges.h, AvPxWaterCut_Nearest)
		double const d = WaterSignedDistance(cut.lines[(size_t)l], x, z);

		// within reach and nearer than the best so far: a bucket lists its lines in the polygons' order, so a tie stays with the first found
		if (out->line < 0 ? fabs(d) <= best : fabs(d) < best)
		{
			best = fabs(d);
			out->distance = d;
			out->runPerRise = cut.lines[(size_t)l].runPerRise;
			out->line = l;
		}
	}

	return out->line >= 0;
}

// Whether any of the cut's lines comes within margin of the rectangle x0..x1, z0..z1 (0 when it touches or crosses it). True when it cannot be sure:
// numbers that are not numbers, a rectangle the wrong way round, a margin below 0, or a list that is not whole. Only the buckets the rectangle spans
// are looked at when it lies inside them; otherwise every line is.
bool AvPxWaterCut_AnyWithin(AvPxWaterCut const &cut, double x0, double z0, double x1, double z1, double margin)
{
	if (IsNaN(x0) || IsNaN(z0) || IsNaN(x1) || IsNaN(z1) || IsNaN(margin) || x1 < x0 || z1 < z0 || margin < 0.0)
	{
		return true;   // numbers that aren't, or the wrong way round: it can't be sure
	}

	// within reach, with the rectangle inside the buckets: a line within margin of one of its places is listed in that place's bucket (a line is
	// listed in every bucket within reach of it), so only the buckets the rectangle spans are looked at. Otherwise every line is
	bool const inBuckets = cut.bucket > 0 && margin <= kAvPxWaterEdgeReach && x0 >= cut.x0 && z0 >= cut.z0 &&
		x1 < (double)cut.x0 + (double)cut.bucketsX * cut.bucket && z1 < (double)cut.z0 + (double)cut.bucketsZ * cut.bucket;

	if (!inBuckets)
	{
		for (AvPxWaterEdgeLine const &line : cut.lines)
		{
			if (WaterApartFromBox(line, x0, z0, x1, z1) <= margin)
			{
				return true;
			}
		}

		return false;
	}

	int const i0 = (int)floor((x0 - cut.x0) / cut.bucket), i1 = (int)floor((x1 - cut.x0) / cut.bucket);
	int const j0 = (int)floor((z0 - cut.z0) / cut.bucket), j1 = (int)floor((z1 - cut.z0) / cut.bucket);

	for (int j = j0; j <= j1; j++)
	{
		for (int i = i0; i <= i1; i++)
		{
			size_t const b = (size_t)j * (size_t)cut.bucketsX + (size_t)i;

			if (b + 1 >= cut.bucketStart.size())
			{
				return true;   // a list that isn't whole: it can't be sure
			}

			for (int k = cut.bucketStart[b]; k < cut.bucketStart[b + 1]; k++)
			{
				int const l = k >= 0 && (size_t)k < cut.bucketLines.size() ? cut.bucketLines[(size_t)k] : -1;

				if (l < 0 || (size_t)l >= cut.lines.size())
				{
					return true;
				}

				if (WaterApartFromBox(cut.lines[(size_t)l], x0, z0, x1, z1) <= margin)
				{
					return true;
				}
			}
		}
	}

	return false;
}

// The calm of one surface: its own roof map over the rectangle (lines dropped from skyY to just above the still water; the doors' shut faces cover
// what is under them), turned into one byte a cell: by the band round the cut's lines when a cut is given, else by the old rule (each cell averaged
// with the eight round it and eased). An area or roof map the rule refuses gives no map (cell 0).
void AvPxWaterCalm_Make(std::vector<AlienWaysPolygon> const &polygons, AvPxWaterArea const &area, int skyY, AvPxWaterCalm *out,
	std::vector<AlienWaysPolygon> const *doorFaces, AvPxWaterCut const *cut)
{
	*out = AvPxWaterCalm();

	if (!AvPxWaterArea_Fits(area))
	{
		return;
	}

	// THE ROOF MAP over the rectangle: a box a unit tall whose bottom is kAvPxWaterAboveStill above the still water, its lines from the sky, with the
	// doors' shut faces (doorStop and doorSlot: the first one each line meets above the water, none past the first polygon it meets)
	int const box[6] = { area.xMin, area.y - kAvPxWaterAboveStill - 1, area.zMin, area.xMax, area.y - kAvPxWaterAboveStill, area.zMax };
	AvPxRoofMap map;

	AvPxRoofs_Make(polygons, doorFaces, box, skyY, kAvPxRoofCell, &map);

	size_t const cells = (size_t)map.cellsX * (size_t)map.cellsZ;

	if (map.cellsX <= 0 || map.cellsZ <= 0 || map.lands.size() != cells)
	{
		return;
	}

	// open to the sky: its line met nothing on its way down to the water (it "lands on the bottom" of the box), and no door's shut face over it
	std::vector<double> raw(cells, 0.0);
	bool const doors = map.doorSlot.size() == cells;

	for (size_t k = 0; k < cells; k++)
	{
		bool const openToSky = map.lands[k] == kAvPxRoofLandsBottom;
		bool const underDoor = doors && map.doorSlot[k] != 0;

		raw[k] = openToSky && !underDoor ? 1.0 : 0.0;
		out->open += raw[k] > 0.0 ? 1 : 0;
		out->coveredByDoors += openToSky && underDoor ? 1 : 0;
	}

	out->covered = (long long)cells - out->open;
	out->cell = map.cell;
	out->cellsX = map.cellsX;
	out->cellsZ = map.cellsZ;
	out->x0 = area.xMin;
	out->z0 = area.zMin;
	out->calm.assign(cells, 0);

	// THE BAND, round the cut's lines, when there is a cut (the game gives it)
	if (cut && cut->bucket > 0 && WaterCalmBand(*cut, area, raw, out))
	{
		return;
	}

	// THE OLD RULE: each cell averaged with the eight around it (a cell past the map's edge counts as the edge's), then eased: 3t^2 - 2t^3
	for (int j = 0; j < map.cellsZ; j++)
	{
		for (int i = 0; i < map.cellsX; i++)
		{
			double sum = 0.0;

			for (int dj = -1; dj <= 1; dj++)
			{
				for (int di = -1; di <= 1; di++)
				{
					int const ii = i + di < 0 ? 0 : (i + di >= map.cellsX ? map.cellsX - 1 : i + di);
					int const jj = j + dj < 0 ? 0 : (j + dj >= map.cellsZ ? map.cellsZ - 1 : j + dj);

					sum += raw[(size_t)jj * (size_t)map.cellsX + (size_t)ii];
				}
			}

			double const t = sum / 9.0;
			double const eased = t * t * (3.0 - 2.0 * t);

			out->calm[(size_t)j * (size_t)map.cellsX + (size_t)i] = (unsigned char)lround(eased * 255.0);
		}
	}
}

// The calm at (x, z), 0 (covered) to 1 (open), mixed from the four cells' middles around it; a place past the map takes its nearest edge's; no map, or
// a place that is not a number: 1.
double AvPxWaterCalm_At(AvPxWaterCalm const &calm, double x, double z)
{
	if (calm.cell <= 0 || calm.cellsX <= 0 || calm.cellsZ <= 0 || calm.calm.size() != (size_t)calm.cellsX * (size_t)calm.cellsZ || IsNaN(x) || IsNaN(z))
	{
		return 1.0;   // no map: open
	}

	// from the cells' middles: the four around (x, z), each held inside the map
	double const fx = (x - calm.x0) / calm.cell - 0.5, fz = (z - calm.z0) / calm.cell - 0.5;
	double const hx = fx < 0.0 ? 0.0 : (fx > calm.cellsX - 1 ? calm.cellsX - 1 : fx), hz = fz < 0.0 ? 0.0 : (fz > calm.cellsZ - 1 ? calm.cellsZ - 1 : fz);
	int const i0 = (int)floor(hx), j0 = (int)floor(hz);
	int const i1 = i0 + 1 < calm.cellsX ? i0 + 1 : i0, j1 = j0 + 1 < calm.cellsZ ? j0 + 1 : j0;
	double const tx = hx - i0, tz = hz - j0;
	auto at = [&](int i, int j) { return calm.calm[(size_t)j * (size_t)calm.cellsX + (size_t)i] / 255.0; };

	return (at(i0, j0) * (1.0 - tx) + at(i1, j0) * tx) * (1.0 - tz) + (at(i0, j1) * (1.0 - tx) + at(i1, j1) * tx) * tz;
}

// The one calm byte (0 to 255) that every place of the rectangle x0..x1, z0..z1 reads (every cell the four-cell mix takes counted in), or -1 when
// they differ or the numbers are not numbers. With no map, 255.
int AvPxWaterCalm_Uniform(AvPxWaterCalm const &calm, double x0, double z0, double x1, double z1)
{
	if (IsNaN(x0) || IsNaN(z0) || IsNaN(x1) || IsNaN(z1) || x1 < x0 || z1 < z0)
	{
		return -1;
	}

	if (calm.cell <= 0 || calm.cellsX <= 0 || calm.cellsZ <= 0 || calm.calm.size() != (size_t)calm.cellsX * (size_t)calm.cellsZ)
	{
		return 255;   // no map: every place reads open
	}

	// the cells AvPxWaterCalm_At mixes for a place: floor(h) and the one after it (held inside the map), h held as it holds it. h grows with the
	// place, so the rectangle's places take every cell from its first edge's first to its last edge's second
	auto cells = [](double a, double b, int origin, int cell, int count, int *first, int *last) {
		double const ha = (a - origin) / cell - 0.5, hb = (b - origin) / cell - 0.5;
		double const fa = ha < 0.0 ? 0.0 : (ha > count - 1 ? count - 1 : ha), fb = hb < 0.0 ? 0.0 : (hb > count - 1 ? count - 1 : hb);

		*first = (int)floor(fa);
		*last = (int)floor(fb) + 1 < count ? (int)floor(fb) + 1 : count - 1;
	};
	int i0 = 0, i1 = 0, j0 = 0, j1 = 0;

	cells(x0, x1, calm.x0, calm.cell, calm.cellsX, &i0, &i1);
	cells(z0, z1, calm.z0, calm.cell, calm.cellsZ, &j0, &j1);

	unsigned char const first = calm.calm[(size_t)j0 * (size_t)calm.cellsX + (size_t)i0];

	for (int j = j0; j <= j1; j++)
	{
		for (int i = i0; i <= i1; i++)
		{
			if (calm.calm[(size_t)j * (size_t)calm.cellsX + (size_t)i] != first)
			{
				return -1;
			}
		}
	}

	return first;
}

// Where corner i of the rooms lies in x (and, below, corner j in z): the first corner at the rectangle's minimum, each next one spacing farther,
// the last held on the rectangle's far edge.
double AvPxWaterRooms_CornerX(AvPxWaterRooms const &rooms, AvPxWaterArea const &area, int i)
{
	double const x = (double)area.xMin + (double)i * (double)rooms.spacing;

	return x > area.xMax ? (double)area.xMax : x;
}

double AvPxWaterRooms_CornerZ(AvPxWaterRooms const &rooms, AvPxWaterArea const &area, int j)
{
	double const z = (double)area.zMin + (double)j * (double)rooms.spacing;

	return z > area.zMax ? (double)area.zMax : z;
}

// The rooms of one surface, from its cut: the surface's drawn corners joined to the ones next to them unless a line crosses the link, flooded into
// numbered rooms, with the modules, doors and gaps of cuts when given. The corners' spacing doubles until their count fits kAvPxWaterRoomMostCorners.
// An area or cut it refuses, or work past kAvPxWaterRoomMostTests, gives no rooms (spacing 0).
void AvPxWaterRooms_Make(AvPxWaterCut const &cut, AvPxWaterArea const &area, AvPxWaterRooms *out, AvPxWaterRoomCuts const &cuts)
{
	*out = AvPxWaterRooms();

	if (!AvPxWaterArea_Fits(area) || cut.bucket <= 0)
	{
		return;
	}

	// THE CORNERS: every square from the first corner, the last on the far edge; their spacing twice as wide until they fit
	long long const width = (long long)area.xMax - area.xMin, depth = (long long)area.zMax - area.zMin;
	long long spacing = area.square;
	long long across = (width + spacing - 1) / spacing + 1, along = (depth + spacing - 1) / spacing + 1;

	while (across * along > kAvPxWaterRoomMostCorners)
	{
		spacing *= 2;
		across = (width + spacing - 1) / spacing + 1;
		along = (depth + spacing - 1) / spacing + 1;
	}

	AvPxWaterRooms made;

	made.spacing = spacing;
	made.cornersX = (int)across;
	made.cornersZ = (int)along;
	made.gap = cuts.gap < 0 ? 0 : (cuts.gap > kAvPxWaterRoomMostGap ? kAvPxWaterRoomMostGap : cuts.gap);

	int const nx = made.cornersX, nz = made.cornersZ;
	size_t const corners = (size_t)nx * (size_t)nz;
	std::vector<AvPxWaterEdgeLine> const noLines;
	std::vector<AvPxWaterEdgeLine> const *const lineLists[2] = { &cut.lines, cuts.doorLines ? cuts.doorLines : &noLines };

	// THE LINKS: the walls' lines shut theirs (1), then the shut doors' lines theirs (2, where no wall's line did)
	std::vector<unsigned char> shutX((size_t)(nx - 1) * (size_t)nz, 0), shutZ((size_t)nx * (size_t)(nz - 1), 0);

	for (int list = 0; list < 2; list++)
	{
		for (AvPxWaterEdgeLine const &line : *lineLists[list])
		{
			if (!WaterShutLinks(line, area, &made, (unsigned char)(list + 1), &shutX, &shutZ))
			{
				out->tests = made.tests;   // past the work allowed: no rooms (Tao 3), and the count says why
				return;
			}
		}
	}

	for (std::vector<unsigned char> const *shut : { &shutX, &shutZ })
	{
		for (unsigned char const s : *shut)
		{
			made.shut += s != 0 ? 1 : 0;
			made.shutByDoors += s == 2 ? 1 : 0;
		}
	}

	// THE MODULES: the corners in one of their boxes. Each corner of the columns and rows a box spans is checked at its own place (the last ones lie
	// on the far edges). With no boxes given, every corner is in one
	std::vector<unsigned char> inModule(corners, cuts.modules ? 0 : 1);

	for (size_t m = 0; cuts.modules && m < cuts.modules->size(); m++)
	{
		AvPxWaterBox const &box = (*cuts.modules)[m];
		int i0 = 0, i1 = 0, j0 = 0, j1 = 0;

		WaterCornersAround((double)box.xMin, (double)box.xMax, area.xMin, spacing, nx, &i0, &i1);
		WaterCornersAround((double)box.zMin, (double)box.zMax, area.zMin, spacing, nz, &j0, &j1);

		if (i0 > i1 || j0 > j1)
		{
			continue;
		}

		made.tests += (long long)(i1 - i0 + 1) * (long long)(j1 - j0 + 1);

		if (made.tests > kAvPxWaterRoomMostTests)
		{
			out->tests = made.tests;
			return;
		}

		for (int j = j0; j <= j1; j++)
		{
			double const z = AvPxWaterRooms_CornerZ(made, area, j);

			for (int i = i0; i <= i1 && z >= (double)box.zMin && z <= (double)box.zMax; i++)
			{
				double const x = AvPxWaterRooms_CornerX(made, area, i);

				if (x >= (double)box.xMin && x <= (double)box.xMax)
				{
					inModule[(size_t)j * (size_t)nx + (size_t)i] = 1;
				}
			}
		}
	}

	// THE GAPS: the corners in a module nearer a line (a wall's or a shut door's) than half the gap. Around each line, its box widened by half the
	// gap is looked at
	std::vector<unsigned char> narrow(corners, 0);
	double const half = made.gap / 2.0;

	for (int list = 0; list < 2 && made.gap > 0; list++)
	{
		for (AvPxWaterEdgeLine const &line : *lineLists[list])
		{
			int i0 = 0, i1 = 0, j0 = 0, j1 = 0;

			WaterCornersAround((line.x0 < line.x1 ? line.x0 : line.x1) - half, (line.x0 > line.x1 ? line.x0 : line.x1) + half, area.xMin, spacing, nx, &i0, &i1);
			WaterCornersAround((line.z0 < line.z1 ? line.z0 : line.z1) - half, (line.z0 > line.z1 ? line.z0 : line.z1) + half, area.zMin, spacing, nz, &j0, &j1);

			if (i0 > i1 || j0 > j1)
			{
				continue;
			}

			made.tests += (long long)(i1 - i0 + 1) * (long long)(j1 - j0 + 1);

			if (made.tests > kAvPxWaterRoomMostTests)
			{
				out->tests = made.tests;
				return;
			}

			for (int j = j0; j <= j1; j++)
			{
				for (int i = i0; i <= i1; i++)
				{
					size_t const k = (size_t)j * (size_t)nx + (size_t)i;

					if (inModule[k] && !narrow[k] && fabs(WaterSignedDistance(line, AvPxWaterRooms_CornerX(made, area, i), AvPxWaterRooms_CornerZ(made, area, j))) < half)
					{
						narrow[k] = 1;
					}
				}
			}
		}
	}

	// THE ROOMS: -1 for a corner in no module, 0 for one with no room yet. First the walls' and the shut doors' rooms alone, for the count
	std::vector<int> room(corners, 0);

	for (size_t k = 0; k < corners; k++)
	{
		room[k] = inModule[k] ? 0 : -1;
		made.outside += inModule[k] ? 0 : 1;
		made.narrow += narrow[k];
	}

	int rooms = 0;

	WaterFlood(nx, nz, shutX, shutZ, nullptr, &room, &rooms);
	made.wallRooms = rooms;

	// then, with narrow corners: the wide ones flooded on their own; every narrow one joined to the room fewest steps from it, the rooms growing a
	// step at a time from all their wide corners at once (taken in the corners' order, so a tie goes the same way each time); and the narrow ones
	// that no wide one reaches flooded as they were
	if (made.narrow > 0)
	{
		std::vector<unsigned char> wide(corners, 0);

		for (size_t k = 0; k < corners; k++)
		{
			room[k] = room[k] < 0 ? -1 : 0;
			wide[k] = inModule[k] && !narrow[k] ? 1 : 0;
		}

		rooms = 0;
		WaterFlood(nx, nz, shutX, shutZ, &wide, &room, &rooms);

		std::vector<int> wave;

		for (size_t k = 0; k < corners; k++)
		{
			if (room[k] > 0)
			{
				wave.push_back((int)k);
			}
		}

		for (size_t w = 0; w < wave.size(); w++)
		{
			int const k = wave[w];
			int next[4];

			WaterNextTo(k, nx, nz, shutX, shutZ, next);

			for (int const n : next)
			{
				if (n >= 0 && room[(size_t)n] == 0)
				{
					room[(size_t)n] = room[(size_t)k];
					wave.push_back(n);
				}
			}
		}

		WaterFlood(nx, nz, shutX, shutZ, nullptr, &room, &rooms);
	}

	// each room's corners counted. A room of a single corner WALLED IN (its four links to the corners beside it all there, and all shut by the cut's
	// lines or a shut door's: inside a wall, a crate, a pillar) is in no room (kAvPxWaterRoomOutside), as water in no module is: nobody sees that water,
	// and it costs no room (on a big level many rooms were one corner, and counting them took it past kAvPxWaterMostRooms, so every corner fell to room
	// 0). A room of one corner for any other reason (a neighbour in no module, or the grid's edge beside it: a module smaller than the corners' spacing)
	// stays a room: that water can be seen
	std::vector<int> renumbered((size_t)rooms + 1, 0), size((size_t)rooms + 1, 0);
	std::vector<unsigned char> walledIn(corners, 0);
	int numbered = 0;

	for (size_t k = 0; k < corners; k++)
	{
		if (room[k] > 0)
		{
			size[(size_t)room[k]]++;
		}
	}

	for (size_t k = 0; k < corners; k++)
	{
		if (room[k] > 0 && size[(size_t)room[k]] == 1)
		{
			int const i = (int)(k % (size_t)nx), j = (int)(k / (size_t)nx);
			bool const shutAround = i > 0 && i + 1 < nx && j > 0 && j + 1 < nz &&
			                        shutX[(size_t)j * (size_t)(nx - 1) + (size_t)i] && shutX[(size_t)j * (size_t)(nx - 1) + (size_t)(i - 1)] &&
			                        shutZ[(size_t)j * (size_t)nx + (size_t)i] && shutZ[(size_t)(j - 1) * (size_t)nx + (size_t)i];

			walledIn[k] = shutAround ? 1 : 0;
			made.alone += shutAround ? 1 : 0;
			made.single += shutAround ? 0 : 1;
		}
	}

	// the others numbered again in the order of their first corners (z, then x)
	for (size_t k = 0; k < corners; k++)
	{
		if (walledIn[k])
		{
			room[k] = -1;
		}
		else if (room[k] > 0)
		{
			int &to = renumbered[(size_t)room[k]];

			to = to == 0 ? ++numbered : to;
			room[k] = to;
		}
	}

	made.rooms = numbered;
	made.tooMany = numbered > kAvPxWaterMostRooms;
	made.room.assign(corners, 0);

	for (size_t k = 0; k < corners; k++)
	{
		made.room[k] = (unsigned char)(room[k] < 0 ? kAvPxWaterRoomOutside : (made.tooMany ? 0 : room[k]));
	}

	*out = made;
}

// The room of the corner nearest (x, z), held inside the corners; 0 with no rooms or a place that is not a number.
int AvPxWaterRooms_At(AvPxWaterRooms const &rooms, AvPxWaterArea const &area, double x, double z)
{
	if (rooms.spacing <= 0 || rooms.cornersX <= 0 || rooms.cornersZ <= 0 || rooms.room.size() != (size_t)rooms.cornersX * (size_t)rooms.cornersZ ||
		IsNaN(x) || IsNaN(z))
	{
		return 0;
	}

	double const fi = floor((x - area.xMin) / (double)rooms.spacing + 0.5), fj = floor((z - area.zMin) / (double)rooms.spacing + 0.5);
	int const i = fi < 0.0 ? 0 : (fi > rooms.cornersX - 1 ? rooms.cornersX - 1 : (int)fi);
	int const j = fj < 0.0 ? 0 : (fj > rooms.cornersZ - 1 ? rooms.cornersZ - 1 : (int)fj);

	return rooms.room[(size_t)j * (size_t)rooms.cornersX + (size_t)i];
}

// The one room byte every place of the rectangle x0..x1, z0..z1 reads by AvPxWaterRooms_At, or -1 when they differ or the numbers are not numbers;
// 0 with no rooms.
int AvPxWaterRooms_One(AvPxWaterRooms const &rooms, AvPxWaterArea const &area, double x0, double z0, double x1, double z1)
{
	if (IsNaN(x0) || IsNaN(z0) || IsNaN(x1) || IsNaN(z1) || x1 < x0 || z1 < z0)
	{
		return -1;
	}

	if (rooms.spacing <= 0 || rooms.cornersX <= 0 || rooms.cornersZ <= 0 || rooms.room.size() != (size_t)rooms.cornersX * (size_t)rooms.cornersZ)
	{
		return 0;   // no rooms: every place reads 0
	}

	// the corners AvPxWaterRooms_At takes, worked out as it works them out: they grow with the place, so the rectangle's first and last edges bound them
	auto nearest = [&rooms](double v, int origin, int count) {
		double const f = floor((v - origin) / (double)rooms.spacing + 0.5);

		return f < 0.0 ? 0 : (f > count - 1 ? count - 1 : (int)f);
	};
	int const i0 = nearest(x0, area.xMin, rooms.cornersX), i1 = nearest(x1, area.xMin, rooms.cornersX);
	int const j0 = nearest(z0, area.zMin, rooms.cornersZ), j1 = nearest(z1, area.zMin, rooms.cornersZ);
	unsigned char const first = rooms.room[(size_t)j0 * (size_t)rooms.cornersX + (size_t)i0];

	for (int j = j0; j <= j1; j++)
	{
		for (int i = i0; i <= i1; i++)
		{
			if (rooms.room[(size_t)j * (size_t)rooms.cornersX + (size_t)i] != first)
			{
				return -1;
			}
		}
	}

	return first;
}

// All three for one surface, in this order: the cut, the calm (which goes round the cut's lines), the doors' lines at their shut places
// (level.doorFaces), then the rooms (level.modules, level.gap). Each part refuses what it cannot take on its own.
void AvPxWaterEdges_Make(std::vector<AlienWaysPolygon> const &polygons, AvPxWaterArea const &area, int skyY, AvPxWaterEdges *out, AvPxWaterLevelCuts const &level)
{
	*out = AvPxWaterEdges();
	out->area = area;
	AvPxWaterCut_Make(polygons, area, &out->cut);
	AvPxWaterCalm_Make(polygons, area, skyY, &out->calm, level.doorFaces, &out->cut);   // the cut is made first, for the calm's band

	if (level.doorFaces)
	{
		AvPxWaterCut_Lines(*level.doorFaces, area, &out->doorLines, &out->doorCounts);
	}

	AvPxWaterRoomCuts cuts;

	cuts.doorLines = &out->doorLines;
	cuts.modules = level.modules;
	cuts.gap = level.gap;
	AvPxWaterRooms_Make(out->cut, area, &out->rooms, cuts);
}
