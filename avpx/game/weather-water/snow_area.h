// snow_area.h: THE SNOWED AREA, EXACT. Written 2026-12-22 for the AvP port (the answer to the snow's edges being a bitmap's zigzag: "project and cut the geometry"). Where the sky
// reaches a floor is a matter of the level's polygons, not of a map of cells: a floor under a roof or a beam has no snow exactly where the roof's or the beam's outline lies over it.
// So each snowed floor is cut here, once, by the straight-down projection of every polygon above it, and what is left is the snowed area as EXACT convex pieces following the real
// edges; the edges the cuts made (the COVER EDGES) are kept as segments, so the height can taper to nothing by the exact distance to them. No map and no texture is read for WHERE.
//
// THE RULE. A floor F (its outline, its plane) and the level's polygons seen from above: an OCCLUDER is a drawn polygon (no lid; the doors' faces at their SHUT place, not the open
// ones) not within 10 degrees of vertical, whose triangles lie over F and MORE than kLeastAbove (12 cm, the ground builder's "same ground" step) higher at the middle of what they cover of it (y grows down: smaller). F is cut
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
	static const float kLeastArea = 50.0f;         // mm2: a piece under this is dropped (0.5 cm2)
	static const float kEdgeStretch = 500.0f;      // mm: a cover edge is judged in stretches of this
	static const float kProbe = 10.0f;             // mm: how far across an edge a stretch looks for another piece of the same floor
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
	inline bool CutFloor(const FloodSnowFloorView &f, const std::vector<Occluder> &occluders, std::vector<Piece> *out, bool *changed, bool *noSnow, Stats *stats, int floorNumber = -1)
	{
		*changed = false;
		*noSnow = false;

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

					if (fabsf(AreaOf(overlap)) < kLeastArea || !(OccluderY(occ, mx, mz) < FloodSnow::FloorPlaneY(f, mx, mz) - kLeastAbove))
					{
						next.push_back(pieces[i]);   // it only grazes the piece, or is not above it
						continue;
					}

					changedNow = true;
					cuts++;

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
	// cut; the others stay as they are (no pieces, not cut) and every number keeps its place in the whole list, so the area still fits the same floors and cells
	inline void Build(const FloodSnowFloorView *floors, int floorCount, const std::vector<Occluder> &occluders, Area *out, Stats *stats, const std::vector<int> *only = nullptr)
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

		out->pieces.clear();
		out->edges.clear();
		out->start.assign((size_t)(floorCount > 0 ? floorCount : 0) + 1, 0);
		out->cut.assign((size_t)(floorCount > 0 ? floorCount : 0), 0);
		s.occluders = (int)occluders.size();

		for (int i = 0; i < floorCount; i++)
		{
			out->start[(size_t)i] = (int)out->pieces.size();
			s.floors++;

			if ((only && !wanted[(size_t)i]) || !FloodSnow::FloorFacesUp(floors[i]))
			{
				continue;
			}

			std::vector<Piece> pieces;
			bool changed = false, noSnow = false;

			if (!CutFloor(floors[i], occluders, &pieces, &changed, &noSnow, &s, i))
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
		}

		out->start[(size_t)(floorCount > 0 ? floorCount : 0)] = (int)out->pieces.size();
		s.pieces = (int)out->pieces.size();
		s.coverEdges = (int)out->edges.size();

		if (stats)
		{
			*stats = s;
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

// THE CUT'S OUTLINE: the ONE place where the snow's ground ends, as exact segments, made with the cut (AvPxSnowCut_Make). Whoever sets a height or a distance from the end of the snow reads it here
// and searches no other list. A segment lies on its floor's plane: both ends have the y of that floor there (so a vertex on the outline sits at lift 0 on its own floor, by construction), and
// the way out is the unit vector across it, flat, away from the snow. Seams between floors of the same ground are never in it.
//   kind kAvPxOutlineFloorEnd: a floor's end with no same ground beyond (a drop, or nothing)
//   kind kAvPxOutlineCover:    a cover edge: the straight-down shadow of a roof or beam on the floor
//   kind kAvPxOutlineWallFoot: a floor's end with a wall standing on it (a near-vertical polygon whose foot lies along the end, within kAvPxOutlineWallReach past it, rising from the floor)
static const int kAvPxOutlineFloorEnd = 0;
static const int kAvPxOutlineCover = 1;
static const int kAvPxOutlineWallFoot = 2;
static const float kAvPxOutlineWallReach = 60.0f;   // mm: how far past a floor's end a wall's foot may lie, and still stand on it (3 cm either way of exact is the level's own slack)

struct AvPxSnowOutlineSeg
{
	float ax, ay, az, bx, by, bz;   // the two ends, world mm, y down, each on its floor's plane
	float outX, outZ;               // the unit way out, flat
	int floor;                      // its place in FloodSnow_Source()->floors
	int kind;                       // kAvPxOutlineFloorEnd, kAvPxOutlineCover or kAvPxOutlineWallFoot
};

extern std::vector<AvPxSnowOutlineSeg> AvPxSnowCutOutline;
void AvPxSnowCut_Make();

// THE CUT OF SOME FLOORS AGAINST A LEVEL LIST OF THE CALLER'S (a morph door in another state): AvPxSnowCut_ClipFloors cuts just the floors "floors" names (their numbers in FloodSnow_Source()'s list)
// against "level", and *out then holds the cut with every number in the whole list's places, empty for the others. "level" is a whole level list, as AvPxSkyLevelPolygons() gives it, with the
// faces of the doors in the state wanted: AvPxSkyLevelWithDoor takes that list and puts the given faces (their door number set) in place of every face carrying that door's number.
// Nothing global is changed. False (and *out empty) when there is no snow, floors or list.
bool AvPxSnowCut_ClipFloors(const std::vector<int> &floors, const std::vector<AlienWaysPolygon> &level, SnowArea::Area *out);
std::vector<AlienWaysPolygon> AvPxSkyLevelWithDoor(int slot, const std::vector<AlienWaysPolygon> &faces);

#endif
