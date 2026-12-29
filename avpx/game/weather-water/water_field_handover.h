// water_field_handover.h: THE PLACES, HANDED TO THE RULE OF NEIGHBOURS. Written 2026-12-29 for the AvP port (the field from the geometry, step A's
// second piece, its last part).
//
// WHY. The places' maker (water_floor_places.h AvPxPlaces_MakeField) keeps every place as convex parts of floor faces cut to their cell and by the walls
// standing on them, with the edges between two places of one cell and what stands on every side of a part. The rule of neighbours (water_pairs.h) asks
// other things of a place: which stretches of its cell's four sides its floor reaches and at what heights, whether a ceiling stands over it and how much
// room it has, what stands on the cells' sides, and the edges inside a cell between two places. This header turns the one into the other, by four rules:
//
//   1. A PLACE'S STRETCHES. An edge of a part that lies along its cell's square side, within rounding at both ends (the root of 2, as every join of the
//      field), is a stretch of its place on that side: from and to along the side from the cell's low corner, the part's plane's heights at its ends.
//   2. WHAT STANDS ON THE CELLS' SIDES. What stands on a part's edge that lies on its cell's square is a wall on that side. A wall exactly on the line
//      between two cells is listed near one of the two cells alone (a face's box is rounded down to its cells), so it comes from whichever cell's part
//      has it: each face once on each side between two cells, from the low cell where both have it.
//   3. THE EDGES INSIDE A CELL. The maker's edges between two places of a cell are handed as they are. And a part's OPEN EDGE inside its cell (a stretch
//      of a side that is on no square side and that no other part of the cell lies along within rounding: a floor's end, a ledge's brink, a seam a few
//      mm off) has what lies across it: going straight out from the stretch's middle, away from its part, inside the cell, the FIRST place met (a floor
//      under the brink is met at once; a floor across a seam a few mm on); of those met first together (within rounding), the one the rule of neighbours
//      would take (water_pairs.h AvPxPairs_Across: the nearest in height within a cell of rise, else the highest under). It is handed as an edge inside
//      the cell between the two, with what stands on the open stretch (a parapet on the brink). WITH NOTHING MET before the cell's side, the stretch,
//      carried straight out onto that side, is a stretch of its place there, at its own edge's heights (a seam lying across a cell's side is crossed as
//      one in the middle of a cell is). A seam whose two edges each meet the other is handed from both: its way counts twice as wide (it errs wet;
//      counted).
//   4. A PLACE'S CEILING, BY ITS AREA. For each part, every floor or ceiling face over it by more than the unit (cut to the part, and to where it is over
//      its floor) covers some of it. The covers are taken from the nearest to the floor upward, and each takes what no nearer one took: so of a slab
//      and a ceiling over the slab, the slab is the room's ceiling. Anything of a part left uncovered (over the unit squared): the place is OPEN. Else
//      it is roofed, and its room reaches the HIGHEST of the covers that took anything, at their highest point (it errs wet: a pool is held to rise to
//      the highest ceiling over its place, not its lowest).
//
// A FIELD IS CHECKED AT THE DOOR (Tao 3), though this game's own maker made it: a place in no cell of the map, a part of no place or with fewer than
// three corners or more than a piece holds, a plane or a height that is no number or past any level's, an edge or what stands on it naming no place or
// no part: each is refused alone and counted, and the rest handed. THE WORK IS COUNTED FIRST, from the field's own counts (the open edges against the
// cell's other parts, the rays against them, the covers' cuts), and past the budget given nothing is handed.
//
// Heights in mm with y growing down; positions from the map's origin. Nothing of the game is in here, so a test reaches it
// (tests/water_field_handover_test.cpp).

#ifndef WATER_FIELD_HANDOVER_H
#define WATER_FIELD_HANDOVER_H

#include <math.h>
#include <stddef.h>
#include <stdint.h>

#include <algorithm>
#include <vector>

#include "water_floor_places.h"   // the field the places' maker keeps (AvPxFieldMade), a face's plane (AvPxPlaces_HeightAt), the walls' cut by a line
#include "water_pairs.h"          // what the rule of neighbours takes (AvPxPairsPlace, AvPxPairsWall, AvPxPairsInside) and its choice of a place across

// WHAT IS HANDED, with the counts for the log
struct AvPxHanded
{
	std::vector<AvPxPairsPlace> places;   // the rule of neighbours' place n is the field's place n
	std::vector<AvPxPairsWall> walls;
	std::vector<AvPxPairsInside> insides;
	long long stretches = 0;              // stretches on the cells' sides from the parts' own edges (rule 1)
	long long wallsOnSides = 0;           // walls handed on the cells' sides (rule 2)
	long long betweens = 0;               // the maker's edges between two places, handed as edges inside a cell
	long long openStretches = 0;          // open stretches of parts' sides inside their cells (rule 3)
	long long openAcross = 0;             // of them, with a place met across inside the cell
	long long openToASide = 0;            // with none, carried onto the cell's side as a stretch
	long long openNoLength = 0;           // with none, and no length on the side they reach (an edge square to it)
	long long placesRoofed = 0, placesOpen = 0;
	long long coverPieces = 0;            // pieces the covers' cut made (rule 4)
	long long placesRefused = 0, partsRefused = 0, betweensRefused = 0, onEdgesRefused = 0;
	long long work = 0;                   // THE WORK COUNTED FIRST, the steps the handing may take at most
	long long workDone = 0;               // the steps it then took (never more than the work counted)
	bool refusedForWork = false;          // the work counted passed the budget given: nothing was handed
};

// A part's height at (x, z), by its plane
inline double AvPxHand_Y(AvPxFieldPart const &p, double x, double z)
{
	return p.planeY + p.planeX * x + p.planeZ * z;
}

// A piece's area seen from above (any winding), and twice its signed area (its winding: over 0 one way, under the other)
inline double AvPxHand_Twice(AvPxWallPiece const &p)
{
	double twice = 0.0;

	for (int k = 1; k + 1 < p.n; k++)
	{
		twice += (p.x[k] - p.x[0]) * (p.z[k + 1] - p.z[0]) - (p.x[k + 1] - p.x[0]) * (p.z[k] - p.z[0]);
	}

	return twice;
}

inline double AvPxHand_Area(AvPxWallPiece const &p)
{
	return fabs(AvPxHand_Twice(p)) * 0.5;
}

// a piece's middle (the mean of its corners: inside a convex piece, which is all that is asked of it here)
inline void AvPxHand_Middle(AvPxWallPiece const &p, double *mx, double *mz)
{
	double sx = 0.0, sz = 0.0;

	for (int k = 0; k < p.n; k++)
	{
		sx += p.x[k];
		sz += p.z[k];
	}

	*mx = p.n > 0 ? sx / p.n : 0.0;
	*mz = p.n > 0 ? sz / p.n : 0.0;
}

// THE PART OF A CONVEX PIECE WHERE A STRAIGHT FUNCTION IS OVER 0, given its value at each corner (a cut by the line where it is 0): convex again
inline void AvPxHand_KeepOver(AvPxWallPiece const &p, double const *value, AvPxWallPiece *out)
{
	out->n = 0;

	for (int k = 0; k < p.n; k++)
	{
		int const j = (k + 1) % p.n;

		if (value[k] > 0.0 && out->n < kAvPxWallPieceCorners)
		{
			out->x[out->n] = p.x[k];
			out->z[out->n] = p.z[k];
			out->n++;
		}

		if ((value[k] > 0.0) != (value[j] > 0.0) && out->n < kAvPxWallPieceCorners)
		{
			double const t = value[k] / (value[k] - value[j]);

			out->x[out->n] = p.x[k] + t * (p.x[j] - p.x[k]);
			out->z[out->n] = p.z[k] + t * (p.z[j] - p.z[k]);
			out->n++;
		}
	}

	if (out->n < 3)
	{
		out->n = 0;
	}
}

// The values, at a piece's corners, of how far each lies on the inside of the line through (ax, az) and (bx, bz), the inside being where (ix, iz) is
inline void AvPxHand_SideValues(AvPxWallPiece const &p, double ax, double az, double bx, double bz, double ix, double iz, double *value)
{
	double const ex = bx - ax, ez = bz - az;
	double const sign = (ex * (iz - az) - ez * (ix - ax)) >= 0.0 ? 1.0 : -1.0;

	for (int k = 0; k < p.n; k++)
	{
		value[k] = sign * (ex * (p.z[k] - az) - ez * (p.x[k] - ax));
	}
}

// ONE CONVEX PIECE CLIPPED TO ANOTHER (their common part seen from above)
inline void AvPxHand_Clip(AvPxWallPiece const &piece, AvPxWallPiece const &to, AvPxWallPiece *out)
{
	double mx, mz;
	double value[kAvPxWallPieceCorners];
	AvPxWallPiece now = piece, next;

	AvPxHand_Middle(to, &mx, &mz);

	for (int k = 0; k < to.n && now.n >= 3; k++)
	{
		int const j = (k + 1) % to.n;

		AvPxHand_SideValues(now, to.x[k], to.z[k], to.x[j], to.z[j], mx, mz, value);
		AvPxHand_KeepOver(now, value, &next);
		now = next;
	}

	*out = now;
}

// ONE CONVEX PIECE LESS ANOTHER: the pieces of `from` outside `cover` (convex, each pushed onto *outside), and the area the cover took of it
inline double AvPxHand_Subtract(AvPxWallPiece const &from, AvPxWallPiece const &cover, std::vector<AvPxWallPiece> *outside)
{
	double mx, mz;
	double value[kAvPxWallPieceCorners], against[kAvPxWallPieceCorners];
	AvPxWallPiece inside = from, part;

	AvPxHand_Middle(cover, &mx, &mz);

	for (int k = 0; k < cover.n && inside.n >= 3; k++)
	{
		int const j = (k + 1) % cover.n;

		AvPxHand_SideValues(inside, cover.x[k], cover.z[k], cover.x[j], cover.z[j], mx, mz, value);

		for (int c = 0; c < inside.n; c++)
		{
			against[c] = -value[c];
		}

		AvPxHand_KeepOver(inside, against, &part);

		if (part.n >= 3 && AvPxHand_Area(part) > 0.0)
		{
			outside->push_back(part);
		}

		AvPxHand_KeepOver(inside, value, &part);
		inside = part;
	}

	return inside.n >= 3 ? AvPxHand_Area(inside) : 0.0;
}

// WHERE A RAY FROM (px, pz) ALONG (dx, dz) FIRST REACHES A CONVEX PIECE, within rounding, no further than `most`: the distance, or under 0 for never.
// A piece the ray starts in is reached at once (0)
inline double AvPxHand_RayEntry(AvPxWallPiece const &p, double px, double pz, double dx, double dz, double most)
{
	double const winding = AvPxHand_Twice(p) >= 0.0 ? 1.0 : -1.0;
	double enter = 0.0, leave = most;

	for (int k = 0; k < p.n; k++)
	{
		int const j = (k + 1) % p.n;
		double const ex = p.x[j] - p.x[k], ez = p.z[j] - p.z[k], length = sqrt(ex * ex + ez * ez);

		if (!(length > 0.0))
		{
			continue;
		}

		// inside this side where c0 + c1 t is at least minus the rounding (times the side's length, as the values are)
		double const c0 = winding * (ex * (pz - p.z[k]) - ez * (px - p.x[k])), c1 = winding * (ex * dz - ez * dx), least = -kAvPxPlacesRoundingFromAbove * length;

		if (c1 == 0.0)
		{
			if (c0 < least)
			{
				return -1.0;
			}

			continue;
		}

		double const t = (least - c0) / c1;

		if (c1 > 0.0)
		{
			enter = std::max(enter, t);
		}
		else
		{
			leave = std::min(leave, t);
		}
	}

	return enter <= leave ? enter : -1.0;
}

// Whether a point is a real number within any level's range (from the map's origin)
inline bool AvPxHand_GoodPoint(double x, double z)
{
	return AvPxPairs_GoodHeight(x) && AvPxPairs_GoodHeight(z);
}

// THE PLACES HANDED. `field` as the places' maker kept it; `flatFaces` every floor or ceiling face of the level, a slot each as the faces are (the
// parts' faces are among them); `nearFaces` for each cell the faces near it; `workBudget` the most steps the handing may take. False (and nothing handed)
// for a map that is none, lists not the map's, or the work counted past the budget (out->refusedForWork, with out->work the count)
inline bool AvPxHandover_Make(AvPxPlacesMap const &map, AvPxFieldMade const &field, std::vector<AvPxPlacesFace> const &flatFaces, std::vector<std::vector<int> > const &nearFaces,
	long long workBudget, AvPxHanded *out)
{
	(void)map; (void)field; (void)flatFaces; (void)nearFaces; (void)workBudget;

	if (out)
	{
		*out = AvPxHanded();
	}

	return false;   // (not written yet: the rows come first)
}

#endif
