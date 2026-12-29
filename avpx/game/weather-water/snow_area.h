// snow_area.h: THE SNOWED AREA, EXACT. Written 2026-12-22 for the AvP port (the answer to the snow's edges being a bitmap's zigzag: "project and cut the geometry"). Where the sky
// reaches a floor is a matter of the level's polygons, not of a map of cells: a floor under a roof or a beam has no snow exactly where the roof's or the beam's outline lies over it.
// So each snowed floor is cut here, once, by the straight-down projection of every polygon above it, and what is left is the snowed area as EXACT convex pieces following the real
// edges; the edges the cuts made (the COVER EDGES) are kept as segments, so the height can taper to nothing by the exact distance to them. No map and no texture is read for WHERE.
//
// THE RULE. A floor F (its outline, its plane) and the level's polygons seen from above: an OCCLUDER is a drawn polygon (no lid; the doors' faces at their SHUT place, not the open
// ones) not within 10 degrees of vertical, whose triangles lie over F and MORE than kLeastAbove (12 cm, the ground builder's "same ground" step) higher at the middle of what they cover of it (y grows down: smaller), or from kSeamHeight (2 mm) higher when the polygon is itself ground: a floor of the list, facing up, lies on its plane there (a kerb, a step: the high floor's snow lies on it, so the low floor's is cut away under it). F is cut
// into convex triangles (ear clipping seen from above); each occluder triangle is subtracted from every piece it overlaps and lies above (a convex piece minus a convex triangle is at
// most three convex pieces, by the triangle's three half-planes). A piece an occluder only grazes, or lies under, is left whole. Pieces under 0.5 cm2 are dropped, and counted.
//
// COVER EDGES, after all the cuts: every edge of a piece that is not on the floor's own outline and has no piece of the same floor just across it (a cut's inside line between two
// pieces of the same area is no edge) is a cover edge, judged in stretches of at most half a metre (so an edge half under a roof is right). Each says which way is OUT of the snow
// (away from the piece), like a rim (flood_snow_view.h SnowRimSeg), so the ground's builder takes the cover edges as rims, and its shoulder, bands and distances follow.
//
// CAPS (a level is hostile input), counted in Stats: at most kMostCandidates polygons that could lie over one floor (past it the floor is refused: NO SNOW on it, logged), of which
// the kMostUsed LARGEST by projected area are cut out of it (the rest are ignored and counted), at most kMostPiecesAFloor pieces a floor (past it NO SNOW on it, logged), a piece of at
// most kMostCorners corners (past it the floor is left whole), at most kMostPieces pieces and kMostEdges cover edges in all (past them a floor is left whole), all counted.
// Pure: no game state, so a test can reach it.
#ifndef SNOW_AREA_H
#define SNOW_AREA_H

#include <math.h>

#include <algorithm>
#include <map>
#include <vector>

#include "alien_ways_map.h"
#include "flood_snow_view.h"
#include "sky_volumes.h"

namespace SnowArea
{
	static const int kMostCorners = 15;            // a piece's corners (the ground builder's cut to a cell takes at most 15)
	static const int kMostCandidates = 4096;       // polygons that could lie over one floor
	static const int kMostUsed = 256;              // of them, the largest by projected area are the ones cut out of it
	static const int kMostCutsAFloor = 16384;      // occluder triangles cut out of one floor's pieces, in all (a safety under the two above)
	static const int kMostPiecesAFloor = 1024;
	static const int kMostPieces = 100000;         // in all
	static const int kMostEdges = 400000;          // cover edges in all
	static const float kLeastAbove = FloodSnow::kRimStep;   // mm: an occluder is over a floor only when it is MORE than this much higher over the middle of what it covers; within it is the same ground (120 mm)
	static const float kSeamHeight = 2.0f;         // mm: an occluder that is itself ground cuts a floor from this much above it (the ground builder's skirt joins steps from here); a coplanar one never does
	static const float kLeastArea = 50.0f;         // mm2: a piece under this is dropped (0.5 cm2)
	static const float kEdgeStretch = 500.0f;      // mm: a cover edge is judged in stretches of this
	static const float kProbe = 10.0f;             // mm: how far across an edge a stretch looks for another piece of the same floor
	static const int kMostWallFeet = 200000;         // wall feet in all
	static const float kWallBehind = 30.0f;         // mm: a wall's foot may lie this far short of a floor's end (the level's own slack) ...
	static const float kWallReach = 60.0f;          // ... and this far past it, and still stand on it
	static const float kWallFootSlack = 120.0f;     // mm: the wall's bottom is at the floor's height, or lower (a wall sunk into the ground stands on it all the same)
	static const float kWallLeast = 50.0f;          // mm: a wall lower than this over the floor is no wall (a lip of paint)
	static const float kWallParallel = 0.05f;       // the wall's line and the floor's end are one line within this (the sine of the angle: about 3 degrees)
	static const float kOnOutline = 2.0f;          // mm: a piece's edge this close to the floor's own outline is the outline

	// A piece, a cover edge and the whole result are the ground builder's own types (flood_snow_view.h), so it can take them as they are: a piece is a SnowPoly of at most
	// kMostCorners corners (the turn of its outline positive), a cover edge a SnowRimSeg (the stretch, the unit vector AWAY from the snowed side, the floor's number)
	typedef FloodSnow::SnowPoly Piece;
	typedef FloodSnow::SnowRimSeg CoverEdge;
	typedef FloodSnow::SnowCutArea Area;

	struct Occluder
	{
		double nx, ny, nz, d;     // its plane: nx x + ny y + nz z = d
		float area = 0.0f;        // its triangles' area seen from above (mm2): the largest are used first
		int polygon = -1;         // its place in the list given to MakeOccluders (the main list, then the door faces)
		int door = 0;             // the polygon's door number, 0 when it is part of no door
		float up = 0.0f;          // how much it faces up, from 1 (flat, facing up) to -1 (facing down): for the log of what cuts a floor
		float low[2], high[2];    // its box in x, z
		std::vector<float> tris;  // 6 numbers a triangle: x, z of each corner, the turn positive
	};

	// One cut, for a log that says what cut a floor: which floor, which occluder, where the overlap's middle is and the two y's there (y grows down: the occluder's is smaller when it is above)
	struct DebugCut
	{
		int floor, occluder;
		float x, z, occluderY, floorY;
	};

	struct Stats
	{
		std::vector<DebugCut> *notes = nullptr;   // when given, the first debugLimit cuts are noted here
		size_t debugLimit = 0;
		int occluders = 0;          // polygons that can cover a floor (drawn, not vertical, doors as shut)
		int floors = 0;             // floors given
		int cutFloors = 0;          // floors an occluder was cut out of
		int cuts = 0;               // occluder triangles cut out of a piece, in all
		int pieces = 0;             // pieces kept, in all
		int droppedPieces = 0;      // under kLeastArea
		int coverEdges = 0;
		int refusedFloors = 0;      // left whole for passing a cap
		int noSnowFloors = 0;       // given NO snow: past kMostCandidates (refusedCandidates) or kMostPiecesAFloor / kMostCutsAFloor (refusedPieces)
		int refusedCandidates = 0;
		int refusedPieces = 0;
		int ignoredOccluders = 0;   // past the kMostUsed largest of a floor's candidates, in all
		int refusedCorners = 0;     // of those, for a piece past kMostCorners
		int coveredPieces = 0;      // THE COVERED PART (when asked for): its pieces kept, in all
		int coveredRefused = 0;     // floors given no covered pieces for a cap: a covered piece past kMostCorners, more than kMostPiecesAFloor of them, or kMostPieces in all
		int coveredUnderGround = 0; // overlaps left out of the covered part for lying under another piece of GROUND resting on the floor (a kerb's top): nothing is under that but the kerb
		long long pairsTested = 0;  // floor and occluder boxes that overlapped
	};

	inline float AreaOf(const FloodSnow::SnowPoly &p)
	{
		float area = 0.0f;

		for (int k = 0, j = p.n - 1; k < p.n; j = k++)
		{
			area += p.x[j] * p.z[k] - p.x[k] * p.z[j];
		}

		return 0.5f * area;
	}

	// The turn of three places seen from above (positive: counter-clockwise with x right and z up the page, the sign SkyVolumes::TurnXZ gives)
	inline float Turn(float ax, float az, float bx, float bz, float cx, float cz)
	{
		return (bx - ax) * (cz - az) - (bz - az) * (cx - ax);
	}

	// The occluders of a level: the drawn, not vertical polygons, each cut into triangles seen from above with its plane worked out. The doors' faces at their shut place (if given)
	// take the place of every door polygon of the main list. In the order given.
	inline void MakeOccluders(const std::vector<AlienWaysPolygon> &polygons, const std::vector<AlienWaysPolygon> *doorFaces, std::vector<Occluder> *out, Stats *stats)
	{
		out->clear();

		for (int pass = 0; pass < (doorFaces ? 2 : 1); pass++)
		{
			const std::vector<AlienWaysPolygon> &list = pass == 0 ? polygons : *doorFaces;

			for (size_t i = 0; i < list.size(); i++)
			{
				const AlienWaysPolygon &p = list[i];

				if (p.invisible || (pass == 0 && doorFaces && p.door > 0) || p.corners < 3 || p.corners > kAlienWaysMostCorners || fabsf(p.up) < SkyVolumes::kLeastUp)
				{
					continue;
				}

				SkyVolumes::Vec3 corner[kAlienWaysMostCorners];
				double nx = 0.0, ny = 0.0, nz = 0.0;

				for (int k = 0, j = p.corners - 1; k < p.corners; j = k++)
				{
					corner[k].x = (float)p.x[k];
					corner[k].y = (float)p.y[k];
					corner[k].z = (float)p.z[k];
					nx += ((double)p.y[j] - p.y[k]) * ((double)p.z[j] + p.z[k]);
					ny += ((double)p.z[j] - p.z[k]) * ((double)p.x[j] + p.x[k]);
					nz += ((double)p.x[j] - p.x[k]) * ((double)p.y[j] + p.y[k]);
				}

				const double length = sqrt(nx * nx + ny * ny + nz * nz);

				if (!(length > 0.0) || fabs(ny) / length < (double)SkyVolumes::kLeastUp)
				{
					continue;
				}

				std::vector<int> tri;

				if (!SkyVolumes::Triangulate(corner, p.corners, &tri))
				{
					continue;
				}

				Occluder o;

				o.polygon = (int)i + (pass == 1 ? (int)polygons.size() : 0);
				o.door = p.door;
				o.up = p.up;
				o.nx = nx;
				o.ny = ny;
				o.nz = nz;
				o.d = nx * p.x[0] + ny * p.y[0] + nz * p.z[0];
				o.low[0] = o.low[1] = 1e30f;
				o.high[0] = o.high[1] = -1e30f;

				for (size_t t = 0; t + 2 < tri.size(); t += 3)
				{
					float tx[3], tz[3];

					for (int k = 0; k < 3; k++)
					{
						tx[k] = corner[tri[t + (size_t)k]].x;
						tz[k] = corner[tri[t + (size_t)k]].z;
					}

					const float turn = Turn(tx[0], tz[0], tx[1], tz[1], tx[2], tz[2]);

					if (fabsf(turn) < 1.0f)
					{
						continue;   // no area
					}

					if (turn < 0.0f)
					{
						const float sx = tx[1], sz = tz[1];

						tx[1] = tx[2];
						tz[1] = tz[2];
						tx[2] = sx;
						tz[2] = sz;
					}

					o.area += 0.5f * fabsf(turn);

					for (int k = 0; k < 3; k++)
					{
						o.tris.push_back(tx[k]);
						o.tris.push_back(tz[k]);
						o.low[0] = tx[k] < o.low[0] ? tx[k] : o.low[0];
						o.high[0] = tx[k] > o.high[0] ? tx[k] : o.high[0];
						o.low[1] = tz[k] < o.low[1] ? tz[k] : o.low[1];
						o.high[1] = tz[k] > o.high[1] ? tz[k] : o.high[1];
					}
				}

				if (!o.tris.empty())
				{
					out->push_back(o);
				}
			}
		}

		if (stats)
		{
			stats->occluders = (int)out->size();
		}
	}

	// The y of an occluder's plane at (x, z)
	inline float OccluderY(const Occluder &o, float x, float z)
	{
		return (float)((o.d - o.nx * x - o.nz * z) / o.ny);
	}

	// Splits piece s by triangle t (6 numbers, the turn positive) into out[0..2], the parts outside its three edges in turn, and *overlap, the part inside all three. False when the
	// triangle and the piece do not overlap (nothing is split)
	inline bool SplitByTriangle(const FloodSnow::SnowPoly &s, const float *t, FloodSnow::SnowPoly out[3], FloodSnow::SnowPoly *overlap)
	{
		FloodSnow::SnowPoly inside = s;

		for (int k = 0; k < 3; k++)
		{
			const int j = (k + 1) % 3;
			const float ex = t[2 * j] - t[2 * k], ez = t[2 * j + 1] - t[2 * k + 1];
			const float length = sqrtf(ex * ex + ez * ez);
			const float nx = -ez / length, nz = ex / length;   // the way in: the turn from the edge to a place is positive when n . (p - a) > 0
			const float level = nx * t[2 * k] + nz * t[2 * k + 1];
			FloodSnow::SnowPoly below = {}, above = {};

			out[k].n = 0;

			if (!FloodSnow::CutPoly(inside, nx, nz, level, &below, &above))
			{
				float all = 0.0f;

				for (int m = 0; m < inside.n; m++)
				{
					all += nx * inside.x[m] + nz * inside.z[m] - level;
				}

				if (all > 0.0f)
				{
					continue;   // wholly inside this edge: nothing is outside it
				}

				return false;   // wholly outside it: the triangle does not meet the piece
			}

			out[k] = below;
			inside = above;

			if (inside.n < 3)
			{
				return false;
			}
		}

		*overlap = inside;
		return true;
	}

	// Cuts floor f by the occluders into *out (its pieces, appended) and counts. Gives back false when a cap was passed (nothing of this floor is appended then: the caller keeps it
	// whole); *changed is whether any occluder was cut out of it. The pieces are the turn positive.
	// THE GROUND AS A PLACE LOOKS IT UP: the floors of the list that face up, by the metre they lie in, so "is there a floor of ours on this plane at this place" is a short look. Made once for a cut.
	struct GroundIndex
	{
		const FloodSnowFloorView *floors = nullptr;
		int count = 0;
		std::map<long long, std::vector<int> > cells;
	};

	inline void MakeGroundIndex(const FloodSnowFloorView *floors, int floorCount, GroundIndex *out)
	{
		out->floors = floors;
		out->count = floorCount;
		out->cells.clear();

		for (int i = 0; i < floorCount; i++)
		{
			const FloodSnowFloorView &f = floors[i];

			if (f.corners < 3 || f.corners > kFloodSnowMostCorners || !FloodSnow::FloorFacesUp(f))
			{
				continue;
			}

			long long x0 = f.x[0], x1 = f.x[0], z0 = f.z[0], z1 = f.z[0];

			for (int c = 1; c < f.corners; c++)
			{
				x0 = std::min<long long>(x0, f.x[c]);
				x1 = std::max<long long>(x1, f.x[c]);
				z0 = std::min<long long>(z0, f.z[c]);
				z1 = std::max<long long>(z1, f.z[c]);
			}

			const long long cx0 = (long long)floor((double)x0 / 1000.0), cx1 = (long long)floor((double)x1 / 1000.0);
			const long long cz0 = (long long)floor((double)z0 / 1000.0), cz1 = (long long)floor((double)z1 / 1000.0);

			for (long long cz = cz0; cz <= cz1 && cz - cz0 < 64; cz++)
			{
				for (long long cx = cx0; cx <= cx1 && cx - cx0 < 64; cx++)
				{
					out->cells[cz * 4194304LL + cx].push_back(i);
				}
			}
		}
	}

	// Whether a floor of the list other than "self" faces up and lies at (x, z) on the plane y, within kSeamHeight
	inline bool IsGround(const GroundIndex &ground, int self, float x, float z, float y)
	{
		const auto at = ground.cells.find((long long)floor((double)z / 1000.0) * 4194304LL + (long long)floor((double)x / 1000.0));

		if (at == ground.cells.end())
		{
			return false;
		}

		for (int i : at->second)
		{
			if (i != self && FloodSnow::PointInFloor(ground.floors[i], x, z) && fabsf(FloodSnow::FloorPlaneY(ground.floors[i], x, z) - y) <= kSeamHeight)
			{
				return true;
			}
		}

		return false;
	}

	// THE COVERED PART (covered given; asked for by water under cover, never by snow): the overlaps the cuts take out ARE the floor's covered part. Each triangle is cut
	// out of what is still open, so no two overlaps of a floor meet, and with the open pieces left at the end they are the floor (less the slivers dropped). They are
	// appended to *covered when the floor comes through whole: for a floor refused, given no snow, or with nothing over it, nothing is appended. An overlap whose
	// occluder is only another piece of ground resting on the floor (the seam's rule: a kerb's top) is left out, counted: under it is the kerb, not a place for water.
	// A covered piece past kMostCorners, or more than kMostPiecesAFloor of them, gives the floor NO covered pieces (counted) and leaves its open pieces as they are:
	// asking for the covered part never changes the open one
	inline bool CutFloor(const FloodSnowFloorView &f, const std::vector<Occluder> &occluders, std::vector<Piece> *out, bool *changed, bool *noSnow, Stats *stats, int floorNumber = -1, const GroundIndex *ground = nullptr,
	                     std::vector<Piece> *covered = nullptr)
	{
		*changed = false;
		*noSnow = false;
		std::vector<Piece> under;      // this floor's covered pieces so far
		bool underRefused = false;     // past a cap: the floor gets none

		if (f.corners < 3 || f.corners > kFloodSnowMostCorners)
		{
			return true;
		}

		SkyVolumes::Vec3 outline[kFloodSnowMostCorners];
		float lowX = 1e30f, highX = -1e30f, lowZ = 1e30f, highZ = -1e30f;

		for (int k = 0; k < f.corners; k++)
		{
			outline[k].x = (float)f.x[k];
			outline[k].y = (float)f.y[k];
			outline[k].z = (float)f.z[k];
			lowX = outline[k].x < lowX ? outline[k].x : lowX;
			highX = outline[k].x > highX ? outline[k].x : highX;
			lowZ = outline[k].z < lowZ ? outline[k].z : lowZ;
			highZ = outline[k].z > highZ ? outline[k].z : highZ;
		}

		std::vector<int> tri;

		if (!SkyVolumes::Triangulate(outline, f.corners, &tri))
		{
			return true;   // no area: nothing to cut
		}

		std::vector<FloodSnow::SnowPoly> pieces;

		for (size_t t = 0; t + 2 < tri.size(); t += 3)
		{
			FloodSnow::SnowPoly p = {};

			p.n = 3;

			for (int k = 0; k < 3; k++)
			{
				p.x[k] = outline[tri[t + (size_t)k]].x;
				p.z[k] = outline[tri[t + (size_t)k]].z;
			}

			const float turn = Turn(p.x[0], p.z[0], p.x[1], p.z[1], p.x[2], p.z[2]);

			if (fabsf(turn) < 2.0f * kLeastArea)
			{
				continue;
			}

			if (turn < 0.0f)
			{
				const float sx = p.x[1], sz = p.z[1];

				p.x[1] = p.x[2];
				p.z[1] = p.z[2];
				p.x[2] = sx;
				p.z[2] = sz;
			}

			pieces.push_back(p);
		}

		int cuts = 0;
		int droppedHere = 0;
		bool refused = false;

		// the polygons that could lie over this floor (their box meets its box), and of them the kMostUsed largest
		std::vector<size_t> candidates;

		for (size_t o = 0; o < occluders.size(); o++)
		{
			const Occluder &c = occluders[o];

			if (!(c.high[0] < lowX || c.low[0] > highX || c.high[1] < lowZ || c.low[1] > highZ))
			{
				candidates.push_back(o);
			}
		}

		if ((int)candidates.size() > kMostCandidates)
		{
			*noSnow = true;

			if (stats)
			{
				stats->refusedCandidates++;
			}

			return true;
		}

		if ((int)candidates.size() > kMostUsed)
		{
			std::sort(candidates.begin(), candidates.end(), [&occluders](size_t a, size_t b) { return occluders[a].area > occluders[b].area; });

			if (stats)
			{
				stats->ignoredOccluders += (int)candidates.size() - kMostUsed;
			}

			candidates.resize((size_t)kMostUsed);
		}

		for (size_t ci = 0; ci < candidates.size() && !refused && !*noSnow; ci++)
		{
			const Occluder &occ = occluders[candidates[ci]];

			if (stats)
			{
				stats->pairsTested++;
			}

			for (size_t t = 0; t + 5 < occ.tris.size() && !refused; t += 6)
			{
				std::vector<FloodSnow::SnowPoly> next;
				bool changedNow = false;

				for (size_t i = 0; i < pieces.size(); i++)
				{
					FloodSnow::SnowPoly outside[3], overlap = {};

					if (!SplitByTriangle(pieces[i], &occ.tris[t], outside, &overlap))
					{
						next.push_back(pieces[i]);
						continue;
					}

					// is the occluder above the floor over this overlap? its y at the overlap's middle against the floor's
					float mx = 0.0f, mz = 0.0f;

					for (int m = 0; m < overlap.n; m++)
					{
						mx += overlap.x[m];
						mz += overlap.z[m];
					}

					mx /= (float)overlap.n;
					mz /= (float)overlap.n;

					const float occluderY = OccluderY(occ, mx, mz), floorY = FloodSnow::FloorPlaneY(f, mx, mz);
					const bool over = floorY - occluderY > kLeastAbove || (ground && floorY - occluderY >= kSeamHeight && IsGround(*ground, floorNumber, mx, mz, occluderY));

					if (fabsf(AreaOf(overlap)) < kLeastArea || !over)
					{
						next.push_back(pieces[i]);   // it only grazes the piece, or is not above it
						continue;
					}

					changedNow = true;
					cuts++;

					if (covered && !underRefused)
					{
						if (!(floorY - occluderY > kLeastAbove))
						{
							if (stats)
							{
								stats->coveredUnderGround++;   // over the floor only as ground resting on it
							}
						}
						else if (overlap.n > kMostCorners || (int)under.size() >= kMostPiecesAFloor)
						{
							underRefused = true;
						}
						else
						{
							under.push_back(overlap);
						}
					}

					if (stats && stats->notes && stats->notes->size() < stats->debugLimit)
					{
						DebugCut note = { floorNumber, (int)candidates[ci], mx, mz, OccluderY(occ, mx, mz), FloodSnow::FloorPlaneY(f, mx, mz) };
						stats->notes->push_back(note);
					}

					for (int k = 0; k < 3; k++)
					{
						if (outside[k].n < 3)
						{
							continue;
						}

						if (fabsf(AreaOf(outside[k])) < kLeastArea)
						{
							droppedHere++;
							continue;
						}

						if (outside[k].n > kMostCorners)
						{
							refused = true;

							if (stats)
							{
								stats->refusedCorners++;
							}
						}

						next.push_back(outside[k]);
					}
				}

				if (changedNow)
				{
					pieces.swap(next);
				}

				if (cuts > kMostCutsAFloor || (int)pieces.size() > kMostPiecesAFloor)
				{
					if (!*noSnow && stats)
					{
						stats->refusedPieces++;   // once for the floor
					}

					*noSnow = true;
				}
			}
		}

		if (*noSnow)
		{
			return true;   // the caller gives the floor no snow
		}

		if (refused)
		{
			if (stats)
			{
				stats->refusedFloors++;
			}

			return false;
		}

		if (cuts > 0)
		{
			*changed = true;

			if (stats)
			{
				stats->cuts += cuts;
				stats->droppedPieces += droppedHere;
			}
		}

		for (size_t i = 0; i < pieces.size(); i++)
		{
			Piece piece = {};

			piece.n = pieces[i].n;

			for (int k = 0; k < piece.n; k++)
			{
				piece.x[k] = pieces[i].x[k];
				piece.z[k] = pieces[i].z[k];
			}

			out->push_back(piece);
		}

		if (covered)
		{
			if (underRefused)
			{
				if (stats)
				{
					stats->coveredRefused++;
				}
			}
			else
			{
				covered->insert(covered->end(), under.begin(), under.end());
			}
		}

		return true;
	}

	// Whether (x, z) lies inside a convex piece (the turn of its outline positive), a millimetre over counted in
	inline bool InsidePiece(const Piece &p, float x, float z)
	{
		for (int k = 0; k < p.n; k++)
		{
			const int j = (k + 1) % p.n;
			const float ex = p.x[j] - p.x[k], ez = p.z[j] - p.z[k];
			const float length = sqrtf(ex * ex + ez * ez);

			if (length > 0.0f && Turn(p.x[k], p.z[k], p.x[j], p.z[j], x, z) / length < -1.0f)
			{
				return false;
			}
		}

		return true;
	}

	// The distance from (x, z) to the segment a-b
	inline float SegmentDistance(float x, float z, float ax, float az, float bx, float bz)
	{
		return FloodSnow::DistanceToSegment(x, z, ax, az, bx, bz);
	}

	// The cover edges of one floor's pieces (pieces[0 .. count)), appended to *edges with the floor's number: see the top
	inline void CoverEdgesOf(const FloodSnowFloorView &f, const Piece *pieces, int count, int floorNumber, std::vector<CoverEdge> *edges)
	{
		for (int i = 0; i < count; i++)
		{
			const Piece &p = pieces[i];

			for (int k = 0; k < p.n; k++)
			{
				const int j = (k + 1) % p.n;
				const float ex = p.x[j] - p.x[k], ez = p.z[j] - p.z[k];
				const float length = sqrtf(ex * ex + ez * ez);

				if (!(length > 1.0f))
				{
					continue;
				}

				const float outX = ez / length, outZ = -ex / length;   // away from the piece: it is the turn positive, so the piece lies on the left of a to b

				// the edge is cut where another piece of the floor has a corner on it (that is where what lies across it changes), then into stretches of at most kEdgeStretch
				std::vector<float> breaks;

				breaks.push_back(0.0f);
				breaks.push_back(1.0f);

				for (int q = 0; q < count; q++)
				{
					if (q == i)
					{
						continue;
					}

					for (int c = 0; c < pieces[q].n; c++)
					{
						const float t = ((pieces[q].x[c] - p.x[k]) * ex + (pieces[q].z[c] - p.z[k]) * ez) / (length * length);
						const float across = fabsf((pieces[q].x[c] - p.x[k]) * outX + (pieces[q].z[c] - p.z[k]) * outZ);

						if (t > 0.0f && t < 1.0f && across < 1.5f)
						{
							breaks.push_back(t);
						}
					}
				}

				std::sort(breaks.begin(), breaks.end());

				std::vector<float> cuts;

				for (size_t b = 0; b + 1 < breaks.size(); b++)
				{
					const float span = (breaks[b + 1] - breaks[b]) * length;

					if (span < 1.0f)
					{
						continue;   // under a millimetre: the same break twice
					}

					const int parts = (int)(span / kEdgeStretch) + 1;

					for (int part = 0; part < parts; part++)
					{
						cuts.push_back(breaks[b] + (breaks[b + 1] - breaks[b]) * (float)part / (float)parts);
						cuts.push_back(breaks[b] + (breaks[b + 1] - breaks[b]) * (float)(part + 1) / (float)parts);
					}
				}

				for (size_t s = 0; s + 1 < cuts.size(); s += 2)
				{
					const float t0 = cuts[s], t1 = cuts[s + 1], tm = 0.5f * (t0 + t1);
					const float mx = p.x[k] + ex * tm, mz = p.z[k] + ez * tm;
					bool onOutline = false;

					for (int c = 0; c < f.corners && !onOutline; c++)
					{
						const int d = (c + 1) % f.corners;

						onOutline = SegmentDistance(mx, mz, (float)f.x[c], (float)f.z[c], (float)f.x[d], (float)f.z[d]) < kOnOutline;
					}

					if (onOutline)
					{
						continue;   // the floor's own outline, not a cut
					}

					const float px = mx + outX * kProbe, pz = mz + outZ * kProbe;
					bool across = false;

					for (int q = 0; q < count && !across; q++)
					{
						across = q != i && InsidePiece(pieces[q], px, pz);
					}

					if (across)
					{
						continue;   // another piece of the same snow lies just across it: a cut's inside line
					}

					CoverEdge edge = { p.x[k] + ex * t0, p.z[k] + ez * t0, p.x[k] + ex * t1, p.z[k] + ez * t1, outX, outZ, floorNumber };
					edges->push_back(edge);
				}
			}
		}
	}

	// Cuts every floor of the list: *out (cleared first) says for each what it became, and the cover edges. With "only" given, just the floors it names (by their place in the list) are
	// cut; the others stay as they are (no pieces, not cut) and every number keeps its place in the whole list, so the area still fits the same floors and cells.
	// withCovered: each floor's COVERED pieces are kept too (CutFloor says what they are), for water under cover. The open pieces, the cover edges and every other
	// count come out the same with it or without; a floor the caps here leave whole gets no covered pieces
	inline void Build(const FloodSnowFloorView *floors, int floorCount, const std::vector<Occluder> &occluders, Area *out, Stats *stats, const std::vector<int> *only = nullptr, bool withCovered = false)
	{
		Stats s;
		std::vector<unsigned char> wanted;

		if (only)
		{
			wanted.assign((size_t)(floorCount > 0 ? floorCount : 0), 0);

			for (int const number : *only)
			{
				if (number >= 0 && number < floorCount)
				{
					wanted[(size_t)number] = 1;
				}
			}
		}

		s.notes = stats ? stats->notes : nullptr;   // the notes of the cuts go on into the counts below
		s.debugLimit = stats ? stats->debugLimit : 0;

		GroundIndex ground;

		MakeGroundIndex(floors, floorCount, &ground);
		out->pieces.clear();
		out->edges.clear();
		out->covered.clear();
		out->coveredStart.clear();

		if (withCovered)
		{
			out->coveredStart.assign((size_t)(floorCount > 0 ? floorCount : 0) + 1, 0);
		}

		out->start.assign((size_t)(floorCount > 0 ? floorCount : 0) + 1, 0);
		out->cut.assign((size_t)(floorCount > 0 ? floorCount : 0), 0);
		s.occluders = (int)occluders.size();

		for (int i = 0; i < floorCount; i++)
		{
			out->start[(size_t)i] = (int)out->pieces.size();

			if (withCovered)
			{
				out->coveredStart[(size_t)i] = (int)out->covered.size();
			}

			s.floors++;

			if ((only && !wanted[(size_t)i]) || !FloodSnow::FloorFacesUp(floors[i]))
			{
				continue;
			}

			std::vector<Piece> pieces, under;
			bool changed = false, noSnow = false;

			if (!CutFloor(floors[i], occluders, &pieces, &changed, &noSnow, &s, i, &ground, withCovered ? &under : nullptr))
			{
				continue;   // refused (whole): the floor's outline is used
			}

			if (noSnow)
			{
				out->cut[(size_t)i] = 1;   // cut, with no pieces: no snow on this floor
				s.noSnowFloors++;
				continue;
			}

			if (!changed)
			{
				continue;   // no occluder over it: the floor's outline is used
			}

			if ((int)out->pieces.size() + (int)pieces.size() > kMostPieces)
			{
				s.refusedFloors++;
				continue;
			}

			std::vector<CoverEdge> edges;

			CoverEdgesOf(floors[i], pieces.data(), (int)pieces.size(), i, &edges);

			if ((int)out->edges.size() + (int)edges.size() > kMostEdges)
			{
				s.refusedFloors++;
				continue;
			}

			out->pieces.insert(out->pieces.end(), pieces.begin(), pieces.end());
			out->edges.insert(out->edges.end(), edges.begin(), edges.end());
			out->cut[(size_t)i] = 1;
			s.cutFloors++;

			// the covered part, only for a floor that came through every cap above (a floor left whole has no covered pieces: its whole outline is laid as open)
			if (withCovered && !under.empty())
			{
				if ((int)out->covered.size() + (int)under.size() > kMostPieces)
				{
					s.coveredRefused++;
				}
				else
				{
					out->covered.insert(out->covered.end(), under.begin(), under.end());
				}
			}
		}

		out->start[(size_t)(floorCount > 0 ? floorCount : 0)] = (int)out->pieces.size();

		if (withCovered)
		{
			out->coveredStart[(size_t)(floorCount > 0 ? floorCount : 0)] = (int)out->covered.size();
			s.coveredPieces = (int)out->covered.size();
		}
		s.pieces = (int)out->pieces.size();
		s.coverEdges = (int)out->edges.size();

		if (stats)
		{
			*stats = s;
		}
	}

	// The unit way out of a floor across its edge i (flat): away from the floor by the outline's winding (the sign of twice its area seen from above), and away from its middle when the outline has no area
	inline void OutOfFloor(const FloodSnowFloorView &f, int i, float *ox, float *oz)
	{
		const int j = (i + 1) % f.corners;
		double area2 = 0.0, mx = 0.0, mz = 0.0;

		for (int c = 0; c < f.corners; c++)
		{
			const int d = (c + 1) % f.corners;
			area2 += (double)f.x[c] * f.z[d] - (double)f.x[d] * f.z[c];
			mx += f.x[c];
			mz += f.z[c];
		}

		mx /= f.corners;
		mz /= f.corners;

		const double ex = (double)f.x[j] - f.x[i], ez = (double)f.z[j] - f.z[i], length = sqrt(ex * ex + ez * ez);
		double nx = length > 0.0 ? -ez / length : 0.0, nz = length > 0.0 ? ex / length : 0.0;   // the left normal

		if (area2 > 1.0 || area2 < -1.0)
		{
			if (area2 > 0.0)
			{
				nx = -nx;
				nz = -nz;
			}
		}
		else if (nx * (f.x[i] - mx) + nz * (f.z[i] - mz) < 0.0)
		{
			nx = -nx;
			nz = -nz;
		}

		*ox = (float)nx;
		*oz = (float)nz;
	}

	// THE WALL FEET (the cut's, kind 2 of AvPxSnowCutOutline): for every edge of every floor that faces up, the stretches where a wall of the level stands on it. A wall is a drawn polygon within 10 degrees
	// of vertical whose corners lie in one vertical plane (within 8 cm); it stands on the edge where that plane is the edge's line (within kWallBehind short of it to kWallReach past it, and parallel),
	// where its bottom is at the floor's height or lower (kWallFootSlack) and its top is higher than kWallLeast over the floor. The stretch ends where the polygon does along the edge and where its
	// bottom or top changes that: a doorway (a polygon whose bottom is up at the lintel, or none at all) is none. The height of a stretch is the lowest its top is over the floor's plane. In the order
	// of the floors; whole stretches in world mm. Capped (kMostWallFeet), counted in *refused.
	inline void FindWallFeet(const FloodSnowFloorView *floors, int floorCount, const std::vector<AlienWaysPolygon> &polygons, Area *out, int *refused)
	{
		out->walls.clear();

		if (refused)
		{
			*refused = 0;
		}

		struct Wall
		{
			double px, pz, dx, dz;      // a point of its line and the unit direction along it
			int corners;
			double t[kAlienWaysMostCorners], y[kAlienWaysMostCorners];   // each corner along the line (from px, pz) and its y
		};

		std::vector<Wall> walls;
		std::map<long long, std::vector<int> > cells;

		for (size_t i = 0; i < polygons.size(); i++)
		{
			const AlienWaysPolygon &p = polygons[i];

			if (p.invisible || p.corners < 3 || p.corners > kAlienWaysMostCorners || fabsf(p.up) >= SkyVolumes::kLeastUp)
			{
				continue;
			}

			// its line: through the two corners farthest apart seen from above
			int a = 0, b = 1;
			double widest = -1.0;

			for (int c = 0; c < p.corners; c++)
			{
				for (int d = c + 1; d < p.corners; d++)
				{
					const double w = ((double)p.x[c] - p.x[d]) * ((double)p.x[c] - p.x[d]) + ((double)p.z[c] - p.z[d]) * ((double)p.z[c] - p.z[d]);

					if (w > widest)
					{
						widest = w;
						a = c;
						b = d;
					}
				}
			}

			if (!(widest > 100.0))
			{
				continue;   // a vertical sliver seen from above: nothing along a line
			}

			Wall w;
			const double length = sqrt(widest);

			w.px = p.x[a];
			w.pz = p.z[a];
			w.dx = ((double)p.x[b] - p.x[a]) / length;
			w.dz = ((double)p.z[b] - p.z[a]) / length;
			w.corners = p.corners;

			bool flat = true;

			for (int c = 0; c < p.corners; c++)
			{
				const double rx = (double)p.x[c] - w.px, rz = (double)p.z[c] - w.pz;

				w.t[c] = rx * w.dx + rz * w.dz;
				w.y[c] = p.y[c];
				flat = flat && fabs(rx * -w.dz + rz * w.dx) <= 80.0;
			}

			if (!flat)
			{
				continue;
			}

			const int index = (int)walls.size();
			double lowX = 1e30, highX = -1e30, lowZ = 1e30, highZ = -1e30;

			for (int c = 0; c < p.corners; c++)
			{
				lowX = std::min(lowX, (double)p.x[c]);
				highX = std::max(highX, (double)p.x[c]);
				lowZ = std::min(lowZ, (double)p.z[c]);
				highZ = std::max(highZ, (double)p.z[c]);
			}

			walls.push_back(w);

			const long long x0 = (long long)floor((lowX - 100.0) / 1000.0), x1 = (long long)floor((highX + 100.0) / 1000.0);
			const long long z0 = (long long)floor((lowZ - 100.0) / 1000.0), z1 = (long long)floor((highZ + 100.0) / 1000.0);

			for (long long cz = z0; cz <= z1 && cz - z0 < 64; cz++)
			{
				for (long long cx = x0; cx <= x1 && cx - x0 < 64; cx++)
				{
					cells[cz * 4194304LL + cx].push_back(index);
				}
			}
		}

		for (int fi = 0; fi < floorCount; fi++)
		{
			const FloodSnowFloorView &f = floors[fi];

			if (!FloodSnow::FloorFacesUp(f))
			{
				continue;
			}

			for (int i = 0; i < f.corners; i++)
			{
				const int j = (i + 1) % f.corners;
				const double ax = f.x[i], az = f.z[i];
				const double ex = (double)f.x[j] - ax, ez = (double)f.z[j] - az, length = sqrt(ex * ex + ez * ez);

				if (length < 10.0)
				{
					continue;
				}

				const double ux = ex / length, uz = ez / length;
				float fox = 0.0f, foz = 0.0f;

				OutOfFloor(f, i, &fox, &foz);

				// the walls near this edge: those in the metres it crosses (at most 64 of them along)
				std::vector<int> nearWalls;
				const long long cx0 = (long long)floor((std::min(f.x[i], f.x[j]) - 100.0) / 1000.0), cx1 = (long long)floor((std::max(f.x[i], f.x[j]) + 100.0) / 1000.0);
				const long long cz0 = (long long)floor((std::min(f.z[i], f.z[j]) - 100.0) / 1000.0), cz1 = (long long)floor((std::max(f.z[i], f.z[j]) + 100.0) / 1000.0);

				for (long long cz = cz0; cz <= cz1 && cz - cz0 < 64; cz++)
				{
					for (long long cx = cx0; cx <= cx1 && cx - cx0 < 64; cx++)
					{
						const auto at = cells.find(cz * 4194304LL + cx);

						if (at != cells.end())
						{
							nearWalls.insert(nearWalls.end(), at->second.begin(), at->second.end());
						}
					}
				}

				std::sort(nearWalls.begin(), nearWalls.end());
				nearWalls.erase(std::unique(nearWalls.begin(), nearWalls.end()), nearWalls.end());

				for (int wi : nearWalls)
				{
					const Wall &w = walls[(size_t)wi];

					// parallel to the edge, and its line lying across it between kWallBehind short and kWallReach past
					if (fabs(w.dx * fox + w.dz * foz) > (double)kWallParallel)
					{
						continue;
					}

					const double across = (w.px - ax) * fox + (w.pz - az) * foz;

					if (across < -(double)kWallBehind || across > (double)kWallReach)
					{
						continue;
					}

					// the wall's corners along the edge (s from its first end) and the breakpoints: where the polygon begins and ends along it, and where it bends
					double s[kAlienWaysMostCorners];
					std::vector<double> breaks;

					for (int c = 0; c < w.corners; c++)
					{
						const double qx = w.px + w.dx * w.t[c] - ax, qz = w.pz + w.dz * w.t[c] - az;

						s[c] = qx * ux + qz * uz;

						if (s[c] > 0.0 && s[c] < length)
						{
							breaks.push_back(s[c]);
						}
					}

					double sLow = 1e30, sHigh = -1e30;

					for (int c = 0; c < w.corners; c++)
					{
						sLow = std::min(sLow, s[c]);
						sHigh = std::max(sHigh, s[c]);
					}

					const double from = std::max(0.0, sLow), to = std::min(length, sHigh);

					if (!(to - from > 1.0))
					{
						continue;
					}

					breaks.push_back(from);
					breaks.push_back(to);
					std::sort(breaks.begin(), breaks.end());

					// the polygon's lowest point (largest y) and highest (smallest y) at s, over its edges that cross it
					auto crossSection = [&](double at, double *bottom, double *top) -> bool
					{
						bool any = false;

						*bottom = -1e30;
						*top = 1e30;

						for (int c = 0, d = w.corners - 1; c < w.corners; d = c++)
						{
							const double s1 = s[d], s2 = s[c];

							if (at < std::min(s1, s2) - 0.001 || at > std::max(s1, s2) + 0.001)
							{
								continue;
							}

							const double y1 = w.y[d], y2 = w.y[c];
							const double y = (std::fabs(s2 - s1) < 0.001) ? 0.5 * (y1 + y2) : y1 + (y2 - y1) * ((at - s1) / (s2 - s1));

							if (std::fabs(s2 - s1) < 0.001)
							{
								*bottom = std::max(*bottom, std::max(y1, y2));
								*top = std::min(*top, std::min(y1, y2));
							}
							else
							{
								*bottom = std::max(*bottom, y);
								*top = std::min(*top, y);
							}

							any = true;
						}

						return any;
					};

					auto floorAt = [&](double at) -> double { return (double)FloodSnow::FloorPlaneY(f, (float)(ax + ux * at), (float)(az + uz * at)); };

					// each piece between breakpoints that stands on the floor at both its ends; adjoining pieces of this one polygon are one stretch
					bool open = false;
					double stretchFrom = 0.0, stretchTo = 0.0, stretchHeight = 1e30;

					auto close = [&]()
					{
						if (open && stretchTo - stretchFrom > 1.0)
						{
							if ((int)out->walls.size() >= kMostWallFeet)
							{
								if (refused)
								{
									(*refused)++;
								}
							}
							else
							{
								FloodSnow::SnowWallFoot foot = { (float)(ax + ux * stretchFrom), (float)(az + uz * stretchFrom), (float)(ax + ux * stretchTo), (float)(az + uz * stretchTo), fi, (float)stretchHeight };
								out->walls.push_back(foot);
							}
						}

						open = false;
						stretchHeight = 1e30;
					};

					for (size_t k = 0; k + 1 < breaks.size(); k++)
					{
						const double s0 = breaks[k], s1 = breaks[k + 1];

						if (!(s1 - s0 > 0.5))
						{
							continue;
						}

						double bottom0, top0, bottom1, top1;
						bool stands = crossSection(s0, &bottom0, &top0) && crossSection(s1, &bottom1, &top1);

						if (stands)
						{
							const double floor0 = floorAt(s0), floor1 = floorAt(s1);
							const double rise0 = floor0 - top0, rise1 = floor1 - top1;   // y grows down: the wall's top is above the floor when its y is smaller

							stands = bottom0 >= floor0 - (double)kWallFootSlack && bottom1 >= floor1 - (double)kWallFootSlack && rise0 >= (double)kWallLeast && rise1 >= (double)kWallLeast;

							if (stands)
							{
								if (!open)
								{
									open = true;
									stretchFrom = s0;
								}

								stretchTo = s1;
								stretchHeight = std::min(stretchHeight, std::min(rise0, rise1));
								continue;
							}
						}

						close();
					}

					close();
				}
			}
		}
	}
}

// THE LEVEL'S EXACT CUT, made once at the level's start (avpx_rain_roofs_level.cpp: AvPxSnowCut_Make, after AvPxBuildUp_Make, whenever the level snows): the ground's one indexed mesh
// (corners and indices, as FloodSnowCorner: v the exact distance in mm to the nearest end of the snow, no flag), a number that moves each time it is made, and the rims and cover edges
// of that ground as segments for whoever puts something along the snow's end. Empty when not made.
// the mesh's caps are the ground's own (flood_snow_view.h Grid(): 2 million corners and 6 million indices at the default 250 mm grid, scaled for a test's finer one under a hard ceiling)
inline int AvPxSnowCutMostCorners() { return FloodSnow::Grid().groundVertices; }
inline int AvPxSnowCutMostIndices() { return FloodSnow::Grid().groundIndices; }
extern std::vector<FloodSnowCorner> AvPxSnowCutCorners;
extern std::vector<uint32_t> AvPxSnowCutIndices;
extern unsigned AvPxSnowCutVersion;
extern std::vector<FloodSnow::SnowRimSeg> AvPxSnowCutRims;
extern std::vector<FloodSnow::SnowRimSeg> AvPxSnowCutCoverEdges;
extern std::vector<FloodSnow::SnowSkirt> AvPxSnowCutSkirts;

// WATER UNDER COVER (water_cover_area.h), made with the cut when the card's material is water, empty otherwise:
//   the SECOND SHEET's ground: the ground under a deck or a roof, as the cut's ground above is the ground under the sky (the same builder, the same caps, the same
//   version); and
//   the STRETCHES where the two grounds meet, each a foot taller than any wall: along them neither ground's water comes down to its floor. Whoever else measures a
//   distance to the water's end (a veil's foot) must leave these out of the end, as the ground's builder does.
extern std::vector<FloodSnowCorner> AvPxWaterUnderCorners;
extern std::vector<uint32_t> AvPxWaterUnderIndices;
// WHERE EACH LATER SHEET'S TRIANGLES LIE in AvPxWaterUnderIndices: sheet s's are indexCount indices from firstIndex (three a triangle), each under AvPxWaterUnderCorners. Entry 0 is
// the first sheet's, which has none here (the cut's mesh is its own list); the list is empty when no later sheet has a ground. With two sheets entry 1 is the whole of the indices
struct AvPxWaterSheetRange
{
	uint32_t firstIndex = 0;
	uint32_t indexCount = 0;
};
extern std::vector<AvPxWaterSheetRange> AvPxWaterUnderRanges;
extern std::vector<FloodSnow::SnowWallFoot> AvPxWaterCoverLines;

// THE ONE WATER SURFACE (avpx_rain_roofs_level.cpp MakeWaterSurface), made with the cut when the card's material is water and the level's floors are made, empty
// otherwise: every floor of the level laid whole in ONE mesh (corners, and indices three a triangle, each under the corners' count), and beside each corner, one
// for one, what it reads of the water's field (flood_snow_view.h FloodSnowWaterCorner). The three are made together and are whole or empty together
extern std::vector<FloodSnowCorner> AvPxWaterSurfaceCorners;
extern std::vector<uint32_t> AvPxWaterSurfaceIndices;
extern std::vector<FloodSnowWaterCorner> AvPxWaterSurfaceRecords;

// THE CUT'S OUTLINE: the ONE place where the snow's ground ends, as exact segments, made with the cut (AvPxSnowCut_Make). Whoever sets a height or a distance from the end of the snow reads it here
// and searches no other list. A segment lies on its floor's plane: both ends have the y of that floor there (so a vertex on the outline sits at lift 0 on its own floor, by construction), and
// the way out is the unit vector across it, flat, away from the snow. Seams between floors of the same ground are never in it.
//   kind kAvPxOutlineFloorEnd: a floor's end with no same ground beyond (a drop, or nothing)
//   kind kAvPxOutlineCover:    a cover edge: the straight-down shadow of a roof or beam on the floor
//   kind kAvPxOutlineWallFoot: a floor's end with a wall standing on it (SnowArea::FindWallFeet: a near-vertical polygon along the end, rising from the floor), wallHeight its height over the floor
static const int kAvPxOutlineFloorEnd = 0;
static const int kAvPxOutlineCover = 1;
static const int kAvPxOutlineWallFoot = 2;

struct AvPxSnowOutlineSeg
{
	float ax, ay, az, bx, by, bz;   // the two ends, world mm, y down, each on its floor's plane
	float outX, outZ;               // the unit way out, flat
	int floor;                      // its place in FloodSnow_Source()->floors
	int kind;                       // kAvPxOutlineFloorEnd, kAvPxOutlineCover or kAvPxOutlineWallFoot
	float wallHeight;               // mm: for a wall foot, the lowest the wall's top is over the floor along the stretch; 0 for the others
};

extern std::vector<AvPxSnowOutlineSeg> AvPxSnowCutOutline;
void AvPxSnowCut_Make();

// THE CUT LET GO (avpx_rain_roofs_level.cpp): every list AvPxSnowCut_Make makes (the cut's ground, its rims and edges, the water's ground under cover, the one
// water surface, the skirts and the outline, the dusty stream's lips), emptied and their memory given back, the cut's number moved on. At the start of every
// making and at a level's end (AvPxWeather_LetGoOfTheLevel). Gives back the bytes their lists held
long long AvPxSnowCut_LetGo();

// THE DUSTY STREAM'S LIPS (snow_stream.h): made at the end of AvPxSnowCut_Make, once the outline exists, from the build-up's lips (AvPxBuildUpLips): the stretch is the floor's real end
// where the outline has one in the lip's high cell (SnowArea::SnapToFloorEnd), else the lip's own; the foot's v is its distance to the same outline the mesh's corners are measured to.
// Empty with no snow or no cut. Called again by nobody else: the list is the cut's.
void AvPxSnowStream_MakeLips();

// THE STRETCH OF A FLOOR'S END INSIDE A CELL, for the dusty stream's lips (snow_stream.h): the build-up's lip is a whole cell's side, but the real edge is where the floor ends. Given the
// cut's outline segments of ONE floor (the floor ends among them), the cell's square (x0..x1, z0..z1) and the way out the lip looks, gives back the stretch of the floor's real end that
// lies in the square: of the segments that look the same way (their way out within about 45 degrees of it), cut to the square, the one nearest the lip's middle (lipX, lipZ), then every
// segment that continues it on one line (a stretch of the same floor's end, within 5 mm across, looking the same way) joined to it, the stretch running from the first end to the last
// that lies in the square. Each end's y is the segment's own y there (the floor's plane). False when none of them lies in the square, or looks the right way, or is as long as 10 mm.
namespace SnowArea
{
	// The part of the segment (ax, az)-(bx, bz) inside the box, as the two parameters t0 < t1 along it (0 at a, 1 at b); false when none lies inside
	inline bool ClipSegmentToBox(float ax, float az, float bx, float bz, float x0, float z0, float x1, float z1, float *t0, float *t1)
	{
		float lo = 0.0f, hi = 1.0f;
		const float d[2] = { bx - ax, bz - az };
		const float from[2] = { ax, az };
		const float low[2] = { x0, z0 }, high[2] = { x1, z1 };

		for (int k = 0; k < 2; k++)
		{
			if (fabsf(d[k]) < 1e-6f)
			{
				if (from[k] < low[k] || from[k] > high[k])
				{
					return false;
				}

				continue;
			}

			float a = (low[k] - from[k]) / d[k], b = (high[k] - from[k]) / d[k];

			if (a > b)
			{
				const float swap = a;

				a = b;
				b = swap;
			}

			lo = a > lo ? a : lo;
			hi = b < hi ? b : hi;
		}

		if (!(lo < hi))
		{
			return false;
		}

		*t0 = lo;
		*t1 = hi;
		return true;
	}

	inline bool SnapToFloorEnd(const AvPxSnowOutlineSeg *const *ends, int endCount, float x0, float z0, float x1, float z1, float outX, float outZ, float lipX, float lipZ, AvPxSnowOutlineSeg *result)
	{
		const float kLookSame = 0.7f;      // the dot of two ways out: about 45 degrees
		const float kLeast = 10.0f;        // mm: a stretch shorter than this is none
		const float kOnLine = 5.0f;        // mm: a segment this close across (both ends) continues the line
		const float kSameWay = 0.99f;      // the dot of the ways out of two segments of one line

		if (!ends || endCount < 1)
		{
			return false;
		}

		int best = -1;
		float bestDistance = 1e30f;

		for (int i = 0; i < endCount; i++)
		{
			const AvPxSnowOutlineSeg &e = *ends[i];
			float t0, t1;

			if (e.outX * outX + e.outZ * outZ < kLookSame || !ClipSegmentToBox(e.ax, e.az, e.bx, e.bz, x0, z0, x1, z1, &t0, &t1))
			{
				continue;
			}

			const float ex = e.bx - e.ax, ez = e.bz - e.az;

			if ((t1 - t0) * sqrtf(ex * ex + ez * ez) < kLeast)
			{
				continue;
			}

			const float px = e.ax + ex * t0, pz = e.az + ez * t0, qx = e.ax + ex * t1, qz = e.az + ez * t1;
			const float lx = qx - px, lz = qz - pz, length2 = lx * lx + lz * lz;
			float at = length2 > 0.0f ? ((lipX - px) * lx + (lipZ - pz) * lz) / length2 : 0.0f;

			at = at < 0.0f ? 0.0f : (at > 1.0f ? 1.0f : at);

			const float dx = lipX - (px + lx * at), dz = lipZ - (pz + lz * at), d2 = dx * dx + dz * dz;

			if (d2 < bestDistance)
			{
				bestDistance = d2;
				best = i;
			}
		}

		if (best < 0)
		{
			return false;
		}

		const AvPxSnowOutlineSeg &line = *ends[best];
		const float lx = line.bx - line.ax, lz = line.bz - line.az, lineLength = sqrtf(lx * lx + lz * lz);
		const float ux = lx / lineLength, uz = lz / lineLength;
		float from = 1e30f, to = -1e30f;   // along the line from line's a, mm

		for (int i = 0; i < endCount; i++)
		{
			const AvPxSnowOutlineSeg &e = *ends[i];
			float t0, t1;

			if (e.outX * line.outX + e.outZ * line.outZ < kSameWay || !ClipSegmentToBox(e.ax, e.az, e.bx, e.bz, x0, z0, x1, z1, &t0, &t1))
			{
				continue;
			}

			const float acrossA = fabsf((e.ax - line.ax) * -uz + (e.az - line.az) * ux), acrossB = fabsf((e.bx - line.ax) * -uz + (e.bz - line.az) * ux);

			if (acrossA > kOnLine || acrossB > kOnLine)
			{
				continue;
			}

			for (int k = 0; k < 2; k++)
			{
				const float t = k == 0 ? t0 : t1;
				const float along = ((e.ax + (e.bx - e.ax) * t) - line.ax) * ux + ((e.az + (e.bz - e.az) * t) - line.az) * uz;

				from = along < from ? along : from;
				to = along > to ? along : to;
			}
		}

		if (!(to - from >= kLeast))
		{
			return false;
		}

		const float yAt = lineLength > 0.0f ? 1.0f / lineLength : 0.0f;   // t of the line per mm along it

		*result = line;
		result->ax = line.ax + ux * from;
		result->az = line.az + uz * from;
		result->ay = line.ay + (line.by - line.ay) * (from * yAt);
		result->bx = line.ax + ux * to;
		result->bz = line.az + uz * to;
		result->by = line.ay + (line.by - line.ay) * (to * yAt);
		return true;
	}
}

// THE CUT OF SOME FLOORS AGAINST A LEVEL LIST OF THE CALLER'S (a morph door in another state): AvPxSnowCut_ClipFloors cuts just the floors "floors" names (their numbers in FloodSnow_Source()'s list)
// against "level", and *out then holds the cut with every number in the whole list's places, empty for the others. "level" is a whole level list, as AvPxSkyLevelPolygons() gives it, with the
// faces of the doors in the state wanted: AvPxSkyLevelWithDoor takes that list and puts the given faces (their door number set) in place of every face carrying that door's number.
// Nothing global is changed. False (and *out empty) when there is no snow, floors or list.
bool AvPxSnowCut_ClipFloors(const std::vector<int> &floors, const std::vector<AlienWaysPolygon> &level, SnowArea::Area *out);
std::vector<AlienWaysPolygon> AvPxSkyLevelWithDoor(int slot, const std::vector<AlienWaysPolygon> &faces);

#endif
