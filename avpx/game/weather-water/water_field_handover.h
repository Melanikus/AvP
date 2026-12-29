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
// cell's other parts, the rays against them, the faces near a part clipped to it, and the cuts of the covers it is found to have), and past the budget
// given nothing is handed.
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
	if (!out)
	{
		return false;
	}

	*out = AvPxHanded();

	if (map.cellsX < 1 || map.cellsZ < 1 || map.cell < 1 || (double)map.cell > kAvPxPairsFarthest || nearFaces.size() != (size_t)map.cellsX * (size_t)map.cellsZ
		|| field.places.size() > (size_t)INT32_MAX / 4u || field.parts.size() > (size_t)INT32_MAX)
	{
		return false;
	}

	size_t const cells = nearFaces.size(), count = field.places.size(), partCount = field.parts.size();
	double const side = (double)map.cell, ox = (double)map.originX, oz = (double)map.originZ, rounding = kAvPxPlacesRoundingFromAbove, unit = kAvPxPairsUnit;

	// THE DOOR (Tao 3): the places, then their parts. A part is good only when a good place claims it
	std::vector<uint8_t> goodPlace(count, 0), goodPart(partCount, 0);

	for (size_t p = 0; p < count; p++)
	{
		AvPxFieldPlace const &place = field.places[p];
		bool good = place.cell >= 0 && (size_t)place.cell < cells && AvPxPairs_GoodHeight(place.ground) && IsRealNumber(place.area) && place.area >= 0.0
			&& place.firstPart >= 0 && place.partCount >= 1 && (size_t)place.firstPart <= partCount && (size_t)place.partCount <= partCount - (size_t)place.firstPart;

		for (int32_t i = 0; good && i < place.partCount; i++)
		{
			AvPxFieldPart const &part = field.parts[(size_t)(place.firstPart + i)];

			good = part.place == (int32_t)p;
		}

		if (!good)
		{
			out->placesRefused++;
			continue;
		}

		goodPlace[p] = 1;

		for (int32_t i = 0; i < place.partCount; i++)
		{
			size_t const at = (size_t)(place.firstPart + i);
			AvPxFieldPart const &part = field.parts[at];
			bool fine = part.poly.n >= 3 && part.poly.n <= kAvPxWallPieceCorners && IsRealNumberFrom(part.planeX, -1.0e6, 1.0e6) && IsRealNumberFrom(part.planeZ, -1.0e6, 1.0e6)
				&& IsRealNumber(part.planeY);

			for (int k = 0; fine && k < part.poly.n; k++)
			{
				fine = AvPxHand_GoodPoint(part.poly.x[k], part.poly.z[k]) && AvPxPairs_GoodHeight(AvPxHand_Y(part, part.poly.x[k], part.poly.z[k]));
			}

			goodPart[at] = fine ? 1 : 0;
		}
	}

	for (size_t q = 0; q < partCount; q++)
	{
		out->partsRefused += goodPart[q] ? 0 : 1;
	}

	// THE GOOD PARTS BY CELL, and each cell that holds any with where its parts begin. As long as the parts, never as the map
	std::vector<int32_t> byCell;

	for (size_t q = 0; q < partCount; q++)
	{
		if (goodPart[q])
		{
			byCell.push_back((int32_t)q);
		}
	}

	auto const cellOf = [&](int32_t q) { return field.places[(size_t)field.parts[(size_t)q].place].cell; };

	std::stable_sort(byCell.begin(), byCell.end(), [&](int32_t a, int32_t b) { return cellOf(a) < cellOf(b); });

	std::vector<size_t> cellFrom;   // where each held cell's parts begin in byCell, then the end

	for (size_t i = 0; i < byCell.size(); i++)
	{
		if (i == 0 || cellOf(byCell[i]) != cellOf(byCell[i - 1]))
		{
			cellFrom.push_back(i);
		}
	}

	cellFrom.push_back(byCell.size());

	// WHAT STANDS ON THE PARTS' SIDES, asked at the door and put in the order of their parts
	std::vector<size_t> onFrom(partCount + 1u, 0);
	std::vector<uint8_t> goodOn(field.onEdges.size(), 0);

	for (size_t e = 0; e < field.onEdges.size(); e++)
	{
		AvPxFieldOnEdge const &on = field.onEdges[e];
		bool const fine = on.part >= 0 && (size_t)on.part < partCount && goodPart[(size_t)on.part] && on.edge >= 0 && on.edge < field.parts[(size_t)on.part].poly.n
			&& IsRealNumber(on.from) && IsRealNumber(on.to) && on.from < on.to && AvPxPairs_GoodHeight(on.top) && AvPxPairs_GoodHeight(on.foot) && on.top <= on.foot;

		goodOn[e] = fine ? 1 : 0;
		out->onEdgesRefused += fine ? 0 : 1;
		onFrom[fine ? (size_t)on.part + 1u : 0u] += fine ? 1u : 0u;
	}

	for (size_t q = 0; q < partCount; q++)
	{
		onFrom[q + 1u] += onFrom[q];
	}

	std::vector<size_t> onList(onFrom[partCount]);

	{
		std::vector<size_t> next(onFrom.begin(), onFrom.end() - 1);

		for (size_t e = 0; e < field.onEdges.size(); e++)
		{
			if (goodOn[e])
			{
				onList[next[(size_t)field.onEdges[e].part]++] = e;
			}
		}
	}

	// the floor and ceiling faces near a cell that can cover a part: good faces, each once, never the part's own
	auto const coversNear = [&](size_t cell, std::vector<int> *list)
	{
		list->clear();

		for (int f : nearFaces[cell])
		{
			if (f < 0 || (size_t)f >= flatFaces.size() || flatFaces[(size_t)f].corners < 3 || flatFaces[(size_t)f].corners > kAvPxPlacesCorners)
			{
				continue;
			}

			bool fine = true;

			for (int k = 0; fine && k < flatFaces[(size_t)f].corners; k++)
			{
				fine = AvPxPairs_GoodHeight(flatFaces[(size_t)f].x[k]) && AvPxPairs_GoodHeight(flatFaces[(size_t)f].y[k]) && AvPxPairs_GoodHeight(flatFaces[(size_t)f].z[k]);
			}

			if (fine)
			{
				list->push_back(f);
			}
		}

		std::sort(list->begin(), list->end());
		list->erase(std::unique(list->begin(), list->end()), list->end());
	};

	// THE COVERS OF A PART (rule 4): each floor or ceiling face near its cell but its own, clipped to the part as seen from above and kept where it lies over
	// the floor by more than the unit, with its highest point and its mean height there. *lines: the lines the part and its kept covers can cut it by (a kept
	// piece has at most its face's corners, the part's and one more). The count and rule 4 ask this one finder, so what they count and what they cut are the same
	struct Cover
	{
		AvPxWallPiece piece;
		double highest, mean;   // the cover's highest point over the part and its mean height there (y down)
	};
	std::vector<Cover> coverList;

	auto const coversOf = [&](AvPxFieldPart const &part, std::vector<int> const &faces, std::vector<Cover> *list, long long *lines)
	{
		list->clear();
		*lines = part.poly.n;

		for (int f : faces)
		{
			AvPxPlacesFace const &face = flatFaces[(size_t)f];
			AvPxWallPiece print, onPart, over;
			double value[kAvPxWallPieceCorners];

			if (f == part.face)
			{
				continue;
			}

			print.n = face.corners;

			for (int k = 0; k < face.corners; k++)
			{
				print.x[k] = face.x[k] - ox;
				print.z[k] = face.z[k] - oz;
			}

			out->workDone += (long long)face.corners * part.poly.n;
			AvPxHand_Clip(print, part.poly, &onPart);

			if (onPart.n < 3 || !(AvPxHand_Area(onPart) > unit * unit))
			{
				continue;
			}

			// where it is over the floor by more than the unit (both planes straight: the line where they part by the unit is exact)
			for (int k = 0; k < onPart.n; k++)
			{
				value[k] = AvPxHand_Y(part, onPart.x[k], onPart.z[k]) - AvPxPlaces_HeightAt(face, onPart.x[k] + ox, onPart.z[k] + oz) - unit;
			}

			AvPxHand_KeepOver(onPart, value, &over);

			if (over.n < 3 || !(AvPxHand_Area(over) > unit * unit))
			{
				continue;
			}

			Cover cover;
			double sum = 0.0;

			cover.piece = over;
			cover.highest = 1.0e300;

			for (int k = 0; k < over.n; k++)
			{
				double const y = AvPxPlaces_HeightAt(face, over.x[k] + ox, over.z[k] + oz);

				cover.highest = std::min(cover.highest, y);
				sum += y;
			}

			cover.mean = sum / over.n;
			*lines = AvPxPairs_Plus(*lines, (long long)face.corners + part.poly.n + 1);
			list->push_back(cover);
		}
	};

	// THE WORK, COUNTED BEFORE ANYTHING IS HANDED (the top of this file). A cell with parts of E edges in all: each edge asked against every other
	// edge for what lies along it (E x E); each of an edge's open stretches (at most one more than the edges along it) sends a ray asked against every
	// edge (E x (E + 1) x E). Each part with k faces near its cell: each face clipped to it (its corners times the part's), twice: once to find the part's
	// covers for this count, once for rule 4. Then, from the covers found, each cover taken from what is left of the part, which is never more pieces than the
	// lines of the part and its covers can cut (L lines: L x (L + 1) / 2 + 1), each asked against the cover's sides. The finding is counted and held to the
	// budget before it runs; nothing is handed before the whole count has passed
	std::vector<int> nearby;

	{
		long long work = 0;

		for (size_t held = 0; held + 1u < cellFrom.size(); held++)
		{
			long long edges = 0;

			for (size_t i = cellFrom[held]; i < cellFrom[held + 1u]; i++)
			{
				edges += field.parts[(size_t)byCell[i]].poly.n;
			}

			work = AvPxPairs_Plus(work, AvPxPairs_Times(edges, edges));
			work = AvPxPairs_Plus(work, AvPxPairs_Times(AvPxPairs_Times(edges, edges + 1), edges));
			coversNear((size_t)cellOf(byCell[cellFrom[held]]), &nearby);

			for (size_t i = cellFrom[held]; i < cellFrom[held + 1u]; i++)
			{
				long long const own = field.parts[(size_t)byCell[i]].poly.n, k = (long long)nearby.size();

				work = AvPxPairs_Plus(work, AvPxPairs_Times(2, AvPxPairs_Times(k, AvPxPairs_Times(kAvPxPlacesCorners, own))));
			}
		}

		// (the covers' cuts, from the covers each part has: found only once the finding's own count has passed, and no further than the budget: a count
		// past it is refused as it stands)
		for (size_t held = 0; work <= workBudget && held + 1u < cellFrom.size(); held++)
		{
			coversNear((size_t)cellOf(byCell[cellFrom[held]]), &nearby);

			for (size_t i = cellFrom[held]; i < cellFrom[held + 1u]; i++)
			{
				long long lines = 0;

				coversOf(field.parts[(size_t)byCell[i]], nearby, &coverList, &lines);

				long long const piecesMost = AvPxPairs_Plus(AvPxPairs_Times(lines, lines + 1) / 2, 1);

				for (Cover const &cover : coverList)
				{
					work = AvPxPairs_Plus(work, AvPxPairs_Times(piecesMost, cover.piece.n));
				}
			}
		}

		out->work = work;

		if (work > workBudget)
		{
			long long const places = out->placesRefused, parts = out->partsRefused, ons = out->onEdgesRefused;

			*out = AvPxHanded();
			out->work = work;
			out->refusedForWork = true;
			out->placesRefused = places;
			out->partsRefused = parts;
			out->onEdgesRefused = ons;
			return false;
		}
	}

	out->places.resize(count);

	for (size_t p = 0; p < count; p++)
	{
		out->places[p].cell = goodPlace[p] ? field.places[p].cell : -1;   // (a place refused is a place in no cell: the rule of neighbours refuses it in turn)
		out->places[p].ground = goodPlace[p] ? field.places[p].ground : 0.0;
	}

	// what stands on an open stretch [u0, u1] of edge k of part q, as things on an edge inside a cell (from and to along that stretch)
	auto const standsOn = [&](size_t q, int k, double u0, double u1, std::vector<AvPxPairsOn> *on)
	{
		on->clear();

		for (size_t i = onFrom[q]; i < onFrom[q + 1u]; i++)
		{
			AvPxFieldOnEdge const &stand = field.onEdges[onList[i]];
			double const from = std::max((double)stand.from, u0), to = std::min((double)stand.to, u1);

			if (stand.edge != k || !(to > from))
			{
				continue;
			}

			AvPxPairsOn one;

			one.from = (float)(from - u0);
			one.to = (float)(to - u0);
			one.top = stand.top;
			one.foot = stand.foot;
			one.door = stand.door;
			on->push_back(one);
		}
	};

	std::vector<std::pair<double, double> > covered;
	std::vector<AvPxPairsOn> on;

	// the walls standing on the cells' sides, before each face is kept once: a wall exactly on the line between two cells is listed in one of the two
	// cells alone (water_map_near.h rounds a face's box down), so it is taken from whichever cell's part has it, the low cell's where both do
	struct SideWall
	{
		int32_t face;
		long long sideName;   // the low cell x 2, + 1 toward +z
		bool fromLow;
		AvPxPairsWall wall;
	};
	std::vector<SideWall> sideWalls;
	std::vector<int32_t> metPlaces;
	std::vector<double> metUnder, metT;
	std::vector<int32_t> metParts;

	// RULES 1 TO 3, A CELL AT A TIME
	for (size_t held = 0; held + 1u < cellFrom.size(); held++)
	{
		int const cell = cellOf(byCell[cellFrom[held]]);
		double const x0 = (double)(cell % map.cellsX) * side, z0 = (double)(cell / map.cellsX) * side, x1 = x0 + side, z1 = z0 + side;

		for (size_t i = cellFrom[held]; i < cellFrom[held + 1u]; i++)
		{
			size_t const q = (size_t)byCell[i];
			AvPxFieldPart const &part = field.parts[q];
			AvPxPairsPlace &place = out->places[(size_t)part.place];
			double mx, mz;

			AvPxHand_Middle(part.poly, &mx, &mz);

			for (int k = 0; k < part.poly.n; k++)
			{
				int const j = (k + 1) % part.poly.n;
				double const ax = part.poly.x[k], az = part.poly.z[k], bx = part.poly.x[j], bz = part.poly.z[j];
				double const length = sqrt((bx - ax) * (bx - ax) + (bz - az) * (bz - az));

				if (!(length > unit))
				{
					continue;
				}

				double const dx = (bx - ax) / length, dz = (bz - az) / length;
				int onSquare = -1;

				onSquare = (fabs(ax - x1) <= rounding && fabs(bx - x1) <= rounding) ? 0 : onSquare;
				onSquare = (onSquare < 0 && fabs(ax - x0) <= rounding && fabs(bx - x0) <= rounding) ? 1 : onSquare;
				onSquare = (onSquare < 0 && fabs(az - z1) <= rounding && fabs(bz - z1) <= rounding) ? 2 : onSquare;
				onSquare = (onSquare < 0 && fabs(az - z0) <= rounding && fabs(bz - z0) <= rounding) ? 3 : onSquare;

				// along a side of the cell, from its low corner, of a point
				auto const along = [&](int s, double x, double z) { return s < 2 ? z - z0 : x - x0; };

				// RULE 1 and 2: an edge on the cell's square is a stretch, and what stands on it toward +x or +z a wall
				if (onSquare >= 0)
				{
					double const ua = along(onSquare, ax, az), ub = along(onSquare, bx, bz);
					double const from = std::max(0.0, std::min(ua, ub)), to = std::min(side, std::max(ua, ub));

					if (to - from > unit)
					{
						AvPxPairsStretch s;
						double const yA = AvPxHand_Y(part, ax, az), yB = AvPxHand_Y(part, bx, bz);

						s.from = (float)from;
						s.to = (float)to;
						s.yFrom = ua <= ub ? yA : yB;
						s.yTo = ua <= ub ? yB : yA;
						place.side[onSquare].push_back(s);
						out->stretches++;
					}

					{
						for (size_t e = onFrom[q]; e < onFrom[q + 1u]; e++)
						{
							AvPxFieldOnEdge const &stand = field.onEdges[onList[e]];

							if (stand.edge != k)
							{
								continue;
							}

							double const sa = along(onSquare, ax + dx * stand.from, az + dz * stand.from), sb = along(onSquare, ax + dx * stand.to, az + dz * stand.to);
							AvPxPairsWall wall;

							wall.cell = cell;
							wall.side = onSquare;
							wall.from = (float)std::max(0.0, std::min(sa, sb));
							wall.to = (float)std::min(side, std::max(sa, sb));
							wall.top = stand.top;
							wall.foot = stand.foot;
							wall.door = stand.door;

							if (wall.to > wall.from)
							{
								long long const low = onSquare == 0 || onSquare == 2 ? (long long)cell : (long long)cell - (onSquare == 1 ? 1ll : (long long)map.cellsX);
								SideWall const one = { stand.face, low * 2ll + (onSquare >= 2 ? 1ll : 0ll), onSquare == 0 || onSquare == 2, wall };

								sideWalls.push_back(one);
							}
						}
					}

					continue;
				}

				// RULE 3: the stretches of this edge that no other part of the cell lies along within rounding
				covered.clear();

				for (size_t o = cellFrom[held]; o < cellFrom[held + 1u]; o++)
				{
					size_t const r = (size_t)byCell[o];

					if (r == q)
					{
						continue;
					}

					AvPxWallPiece const &other = field.parts[r].poly;

					for (int m = 0; m < other.n; m++)
					{
						int const m1 = (m + 1) % other.n;
						double const cx = other.x[m], cz = other.z[m], ex = other.x[m1], ez = other.z[m1];
						double const flen = sqrt((ex - cx) * (ex - cx) + (ez - cz) * (ez - cz));
						double const tc = (cx - ax) * dx + (cz - az) * dz, te = (ex - ax) * dx + (ez - az) * dz;
						double const lo = std::max(0.0, std::min(tc, te)), hi = std::min(length, std::max(tc, te));

						out->workDone++;

						if (!(hi - lo > unit) || !(flen > 0.0))
						{
							continue;
						}

						// both ends of the shared stretch within rounding of the other edge's line
						double const fx = (ex - cx) / flen, fz = (ez - cz) / flen;
						double const dl = fabs((ax + dx * lo - cx) * fz - (az + dz * lo - cz) * fx), dh = fabs((ax + dx * hi - cx) * fz - (az + dz * hi - cz) * fx);

						if (dl <= rounding && dh <= rounding)
						{
							covered.push_back(std::make_pair(lo, hi));
						}
					}
				}

				std::sort(covered.begin(), covered.end());

				double reached = 0.0;

				for (size_t c = 0; c <= covered.size(); c++)
				{
					double const until = c < covered.size() ? covered[c].first : length;

					if (until - reached > unit)
					{
						double const u0 = reached, u1 = until;
						double const sx = ax + dx * (0.5 * (u0 + u1)), sz = az + dz * (0.5 * (u0 + u1));
						double nx = -dz, nz = dx;

						if (nx * (mx - sx) + nz * (mz - sz) > 0.0)
						{
							nx = -nx;
							nz = -nz;
						}

						out->openStretches++;

						// how far the ray goes before it leaves the cell, and through which side
						double exit = 1.0e300;
						int exitSide = -1;
						double const tx = nx > 0.0 ? (x1 - sx) / nx : (nx < 0.0 ? (x0 - sx) / nx : 1.0e300), tz = nz > 0.0 ? (z1 - sz) / nz : (nz < 0.0 ? (z0 - sz) / nz : 1.0e300);

						if (tx <= tz)
						{
							exit = std::max(0.0, tx);
							exitSide = nx > 0.0 ? 0 : 1;
						}
						else
						{
							exit = std::max(0.0, tz);
							exitSide = nz > 0.0 ? 2 : 3;
						}

						// the parts the ray meets inside the cell, the first of them, and the places among those met first together
						double first = 1.0e300;

						metParts.clear();
						metT.clear();

						for (size_t o = cellFrom[held]; o < cellFrom[held + 1u]; o++)
						{
							size_t const r = (size_t)byCell[o];

							if (r == q)
							{
								continue;
							}

							out->workDone += field.parts[r].poly.n;

							double const t = AvPxHand_RayEntry(field.parts[r].poly, sx, sz, nx, nz, exit);

							if (t >= 0.0)
							{
								metParts.push_back((int32_t)r);
								metT.push_back(t);
								first = std::min(first, t);
							}
						}

						double const ownY = AvPxHand_Y(part, sx, sz);
						bool ownFirst = false;

						metPlaces.clear();
						metUnder.clear();

						for (size_t m = 0; m < metParts.size(); m++)
						{
							if (!(metT[m] <= first + rounding))
							{
								continue;
							}

							AvPxFieldPart const &met = field.parts[(size_t)metParts[m]];

							if (met.place == part.place)
							{
								ownFirst = true;   // (its own place lies across: the water stays in it, nothing is handed)
								continue;
							}

							metPlaces.push_back(metParts[m]);   // (a part's number, for now)
							metUnder.push_back(AvPxHand_Y(met, sx + nx * metT[m], sz + nz * metT[m]) - ownY);
						}

						if (!metParts.empty())
						{
							if (!ownFirst && !metPlaces.empty())
							{
								std::vector<int32_t> const asParts = metPlaces;
								int32_t const chosenPart = AvPxPairs_Across(side, asParts, metUnder);

								if (chosenPart >= 0)
								{
									AvPxFieldPart const &met = field.parts[(size_t)chosenPart];
									double tMet = first;

									for (size_t m = 0; m < metParts.size(); m++)
									{
										tMet = metParts[m] == chosenPart ? metT[m] : tMet;
									}

									AvPxPairsInside inside;
									double const pax = ax + dx * u0, paz = az + dz * u0, pbx = ax + dx * u1, pbz = az + dz * u1;

									inside.a = part.place;
									inside.b = met.place;
									inside.length = (float)(u1 - u0);
									inside.aFrom = AvPxHand_Y(part, pax, paz);
									inside.aTo = AvPxHand_Y(part, pbx, pbz);
									inside.bFrom = AvPxHand_Y(met, pax + nx * tMet, paz + nz * tMet);
									inside.bTo = AvPxHand_Y(met, pbx + nx * tMet, pbz + nz * tMet);
									standsOn(q, k, u0, u1, &inside.on);
									out->insides.push_back(inside);
									out->openAcross++;
								}
							}
						}
						else
						{
							// NOTHING MET before the cell's side: the stretch, carried straight out onto that side, is a stretch of its place there
							double const pax = ax + dx * u0, paz = az + dz * u0, pbx = ax + dx * u1, pbz = az + dz * u1;
							double const toward = exitSide < 2 ? nx : nz;

							if (fabs(toward) < 1.0e-9)
							{
								out->openNoLength++;
							}
							else
							{
								double const line = exitSide == 0 ? x1 : (exitSide == 1 ? x0 : (exitSide == 2 ? z1 : z0));
								double const ta = (line - (exitSide < 2 ? pax : paz)) / toward, tb = (line - (exitSide < 2 ? pbx : pbz)) / toward;
								double const ua = along(exitSide, pax + nx * ta, paz + nz * ta), ub = along(exitSide, pbx + nx * tb, pbz + nz * tb);
								double const from = std::max(0.0, std::min(ua, ub)), to = std::min(side, std::max(ua, ub));

								if (to - from > unit)
								{
									AvPxPairsStretch s;
									double const yA = AvPxHand_Y(part, pax, paz), yB = AvPxHand_Y(part, pbx, pbz);

									s.from = (float)from;
									s.to = (float)to;
									s.yFrom = ua <= ub ? yA : yB;
									s.yTo = ua <= ub ? yB : yA;
									place.side[exitSide].push_back(s);
									out->openToASide++;

									// what stands on it goes with it, as a wall on that side
									standsOn(q, k, u0, u1, &on);

									for (AvPxPairsOn const &stand : on)
									{
										double const ra = from + (to - from) * (double)stand.from / (u1 - u0), rb = from + (to - from) * (double)stand.to / (u1 - u0);
										AvPxPairsWall wall;

										wall.cell = cell;
										wall.side = exitSide;
										wall.from = (float)std::max(from, std::min(ra, rb));
										wall.to = (float)std::min(to, std::max(ra, rb));
										wall.top = stand.top;
										wall.foot = stand.foot;
										wall.door = stand.door;

										if (wall.to > wall.from)
										{
											out->walls.push_back(wall);
											out->wallsOnSides++;
										}
									}
								}
								else
								{
									out->openNoLength++;
								}
							}
						}
					}

					reached = c < covered.size() ? std::max(reached, covered[c].second) : reached;
				}
			}
		}
	}

	// EACH FACE ON A SIDE BETWEEN TWO CELLS ONCE: the low cell's entries for it where it has any, else the high cell's
	std::stable_sort(sideWalls.begin(), sideWalls.end(), [](SideWall const &a, SideWall const &b) { return a.sideName < b.sideName || (a.sideName == b.sideName && a.face < b.face); });

	for (size_t first = 0; first < sideWalls.size();)
	{
		size_t last = first;
		bool anyLow = false;

		while (last < sideWalls.size() && sideWalls[last].sideName == sideWalls[first].sideName && sideWalls[last].face == sideWalls[first].face)
		{
			anyLow = anyLow || sideWalls[last].fromLow;
			last++;
		}

		for (size_t w = first; w < last; w++)
		{
			if (sideWalls[w].fromLow == anyLow)
			{
				out->walls.push_back(sideWalls[w].wall);
				out->wallsOnSides++;
			}
		}

		first = last;
	}

	// THE MAKER'S EDGES BETWEEN TWO PLACES, handed as edges inside a cell
	for (AvPxFieldBetween const &between : field.between)
	{
		bool fine = between.a >= 0 && between.b >= 0 && (size_t)between.a < count && (size_t)between.b < count && between.a != between.b && goodPlace[(size_t)between.a]
			&& goodPlace[(size_t)between.b] && field.places[(size_t)between.a].cell == field.places[(size_t)between.b].cell && AvPxHand_GoodPoint(between.x0, between.z0)
			&& AvPxHand_GoodPoint(between.x1, between.z1) && AvPxPairs_GoodHeight(between.aFrom) && AvPxPairs_GoodHeight(between.aTo) && AvPxPairs_GoodHeight(between.bFrom)
			&& AvPxPairs_GoodHeight(between.bTo);
		double const length = fine ? sqrt((between.x1 - between.x0) * (between.x1 - between.x0) + (between.z1 - between.z0) * (between.z1 - between.z0)) : 0.0;

		if (!fine || !(length > unit))
		{
			out->betweensRefused++;
			continue;
		}

		AvPxPairsInside inside;

		inside.a = between.a;
		inside.b = between.b;
		inside.length = (float)length;
		inside.aFrom = between.aFrom;
		inside.aTo = between.aTo;
		inside.bFrom = between.bFrom;
		inside.bTo = between.bTo;

		for (AvPxFieldStands const &stand : between.on)
		{
			if (!IsRealNumber(stand.from) || !IsRealNumber(stand.to) || !(stand.from < stand.to) || !AvPxPairs_GoodHeight(stand.top) || !AvPxPairs_GoodHeight(stand.foot) || stand.top > stand.foot)
			{
				out->onEdgesRefused++;
				continue;
			}

			AvPxPairsOn one;

			one.from = std::max(stand.from, 0.0f);
			one.to = std::min(stand.to, (float)length);
			one.top = stand.top;
			one.foot = stand.foot;
			one.door = stand.door;

			if (one.to > one.from)
			{
				inside.on.push_back(one);
			}
		}

		out->insides.push_back(inside);
		out->betweens++;
	}

	// RULE 4: EACH PLACE'S CEILING, BY ITS AREA (its covers found by coversOf, above)
	std::vector<AvPxWallPiece> uncovered, next;

	for (size_t p = 0; p < count; p++)
	{
		if (!goodPlace[p])
		{
			continue;
		}

		AvPxFieldPlace const &fp = field.places[p];
		bool open = false, anyCeiling = false;
		double ceiling = 0.0;

		coversNear((size_t)fp.cell, &nearby);

		for (int32_t i = 0; i < fp.partCount; i++)
		{
			size_t const q = (size_t)(fp.firstPart + i);

			if (!goodPart[q])
			{
				continue;
			}

			AvPxFieldPart const &part = field.parts[q];
			long long lines = 0;

			coversOf(part, nearby, &coverList, &lines);

			// the covers from the nearest the floor (the largest y) upward, each taking what no nearer one took
			std::stable_sort(coverList.begin(), coverList.end(), [](Cover const &a, Cover const &b) { return a.mean > b.mean; });

			long long const piecesMost = AvPxPairs_Plus(AvPxPairs_Times(lines, lines + 1) / 2, 1);

			uncovered.assign(1, part.poly);

			for (Cover const &cover : coverList)
			{
				double taken = 0.0;

				next.clear();
				out->workDone += (long long)uncovered.size() * cover.piece.n;

				for (AvPxWallPiece const &piece : uncovered)
				{
					taken += AvPxHand_Subtract(piece, cover.piece, &next);
				}

				if ((long long)next.size() > piecesMost)
				{
					next.resize((size_t)piecesMost);   // (never reached: the pieces are cells of the lines' cut; held so a list never outgrows its count)
				}

				out->coverPieces += (long long)next.size();
				uncovered.swap(next);

				if (taken > unit * unit)
				{
					ceiling = anyCeiling ? std::min(ceiling, cover.highest) : cover.highest;
					anyCeiling = true;
				}
			}

			double left = 0.0;

			for (AvPxWallPiece const &piece : uncovered)
			{
				left += AvPxHand_Area(piece);
			}

			open = open || left > unit * unit;
		}

		AvPxPairsPlace &place = out->places[p];

		if (open || !anyCeiling)
		{
			place.roofed = false;
			out->placesOpen++;
		}
		else
		{
			place.roofed = true;
			place.room = std::max(0.0, fp.ground - ceiling);
			out->placesRoofed++;
		}
	}

	return true;
}

#endif
