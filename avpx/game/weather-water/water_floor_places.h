// water_floor_places.h: A FLOOR HAS A PLACE IN EVERY CELL IT LIES IN: the level's faces that look up, cut to each cell's square, joined into parts and places,
// and COUNTED. Written 2026-12-29 for the AvP port (the field from the geometry, step A's first piece). Pure: water_map.cpp
// (TellFloors) asks it for the log alone, and tests/water_floor_places_test.cpp holds it by its rows. NOTHING READS WHAT IT MAKES YET: the card, the table and
// the one surface are made as before.
//
// WHY. Today a cell's floors are found on one line down its middle (water_floor_sheets.h AvPxSheets_FloorsOfACell), so a floor that does not pass under the
// middle has no place in that cell: a ledge over one corner, a stair's tread, a floor that ends a little past a cell's side. Here every face is cut to every
// cell's square it reaches, so it has a place wherever it lies.
//
// THE RULES, in four steps:
//   1. A FACE CUT TO A CELL'S SQUARE (AvPxPlaces_CutToSquare): its corners seen from above, cut by the square's four sides (a convex face stays convex); the
//      piece's AREA there, and its MEAN HEIGHT there (the face's plane at the piece's middle of area: on a plane the mean by area is the height at that middle).
//   2. PARTS: two faces are THE SAME GROUND when (i) an edge of each lies on the same line in space, x, y and z, over a stretch (to the level's unit: the
//      corners are whole numbers, and the line is told exactly, in whole numbers), or, when asked (fromAbove), also when (ii) an edge of each lies on the same
//      line SEEN FROM ABOVE over a stretch and the step between them there is no more than a cell's size (the field's own limit for level ground: one cell of
//      rise over one cell of run). A floor's edge a storey over another's is then a riser, not a join. Faces joined, one to another, are one PART.
//   3. PLACES: a part's pieces in one cell are ONE PLACE when they are joined by the same test on their edges cut to the square (the stretch must lie inside
//      the square, its length more than nothing); else separate places (a switchback: two flights of one part in one cell, a storey apart, joined elsewhere).
//      A place's area is its pieces' sum, its ground their heights' mean by area.
//   4. THE COUNT: the places in all; the most places in one cell; the cells with more than one, by kind: STACKED (one place over another, seen from above, by
//      more than the unit squared, 1 mm2) or SIDE BY SIDE (places meeting in the cell, none over another); and THE SHEETS the places would need if the parts
//      took sheets as today (highest first; each the lowest sheet no other part with a place in the same cell has). A part with two places in one cell is CUT
//      there by height: its higher place keeps the part's first layer, the lower goes to the next (counted).
// No list here is sized by a most: each is sized from a count made first, and the places made are exactly the places counted. The counts are held as whole
// numbers of 32 bits where they are stored: a level whose cells, faces, edges or pieces pass INT32_MAX makes nothing (false), before any list of them is made.
//
// A LEVEL IS OUTSIDE INPUT (Tao 3). A face is REFUSED ALONE, and counted, when a corner is no number or no whole number of the unit, when a corner lies more
// than kAvPxPlacesFarthest from the map's origin (an arithmetic guard: the edges' lines are told in whole numbers in 64 bits, and past it a product could
// overflow; it bounds no place where water may be), when it has one or two corners or more than a face holds (a face of NO corners is a slot the caller leaves empty, one of the level's faces that is no floor: passed over, not counted), when it has no area seen from above, and
// when its corners are not in the order of a convex face. A cell's list that names no face is skipped and counted. A big face is cut like any other: how many
// cells the faces reach is already counted and bounded by the lists of the faces near each cell (water_map_near.h), which this reads and never makes.

#ifndef WATER_FLOOR_PLACES_H
#define WATER_FLOOR_PLACES_H

#include <math.h>
#include <stddef.h>
#include <stdint.h>

#include <algorithm>
#include <array>
#include <utility>
#include <vector>

#include "real_numbers.h"   // IsRealNumber: a corner is told to be a number by its bits (the game is built with /fp:fast)
#include "water_floor_walls.h"   // the walls' feet: the cut of a piece by a wall's line, and where a wall stands on an edge

int const kAvPxPlacesCorners = 8;                      // a face's corners at most: the level's own polygons hold eight (alien_ways_map.h kAlienWaysMostCorners)
int const kAvPxPlacesPieceCorners = kAvPxPlacesCorners + 4;   // a convex face cut by a square's four sides gains at most one corner a side
long long const kAvPxPlacesFarthest = 1LL << 28;       // mm (268 km): THE ARITHMETIC GUARD above, not a bound on where water may be
double const kAvPxPlacesStackedOver = 1.0;             // mm2: two places over one another by no more than the unit squared only touch

// A FACE THAT LOOKS UP: its corners in order (the level's own, whole numbers of mm; y grows down)
struct AvPxPlacesFace
{
	int corners = 0;
	double x[kAvPxPlacesCorners] = {}, y[kAvPxPlacesCorners] = {}, z[kAvPxPlacesCorners] = {};
};

// THE MAP: its cells' first corner, a cell's side (mm) and the cells across (x) and along (z)
struct AvPxPlacesMap
{
	long long originX = 0, originZ = 0, cell = 0;
	int cellsX = 0, cellsZ = 0;
};

// A CONVEX PIECE seen from above
struct AvPxPlacesPoly
{
	int n = 0;
	double x[kAvPxPlacesPieceCorners] = {}, z[kAvPxPlacesPieceCorners] = {};
};

// A PLACE: its cell, its part, its area there (mm2), its ground there (the mean height by area, mm, y down), and how many pieces it is
struct AvPxPlace
{
	int cell = -1;
	int part = -1;
	double area = 0.0, y = 0.0;
	int pieces = 0;
};

// WHAT IS MADE, with the counts for the log
struct AvPxPlacesMade
{
	std::vector<int> partOfFace;          // per face: its part, or -1 (refused, or a face with no place)
	std::vector<AvPxPlace> places;        // every place, cell by cell
	long long counted = 0;                // the places counted before that list was sized
	int parts = 0;                        // the parts with a place
	long long pieces = 0;                 // faces cut to a cell with some area there
	int mostInACell = 0;                  // the most places in one cell
	long long cellsWithMore = 0, cellsStacked = 0, cellsSideBySide = 0;   // cells with more than one place; of them, with one over another; with none over another
	long long cellsByPlaces[7] = {};      // THE CELLS BY HOW MANY PLACES THEY HOLD: 1, 2, 3, 4, 5 to 8, 9 to 16, more than 16
	long long placesInCellsOverEight = 0; // the places that lie in cells of more than 8
	int busiestCell = -1;                 // the first cell, in the map's order, that holds the most places
	std::vector<int> placeFacesStart;     // EACH PLACE'S FACES: those of place i are placeFaces[placeFacesStart[i]] up to placeFaces[placeFacesStart[i + 1]] (a face a piece)
	std::vector<int> placeFaces;
	double smallestArea = 0.0, medianArea = 0.0;   // of all the places, mm2 (the median: the middle one by area, the lower of the two for an even count)
	long long placesByArea[4] = {};       // THE PLACES BY AREA: under 1,000 mm2, under 10,000, under 100,000 (a tenth of a m2), and the rest
	long long cuts = 0;                   // places that took their part's next layer: a part's second (third...) place in one cell
	int sheets = 0;                       // the sheets the places need, the parts taken as today
	long long sharing = 0;                // places on a sheet another place of their cell has (none can be: 0 is right)
	long long refusedNoNumber = 0, refusedFar = 0, refusedCorners = 0, refusedNoArea = 0, refusedOrder = 0;   // faces refused, by why
	long long nearRefused = 0;            // names in the cells' lists that name no face
};

// ---- 1. A FACE CUT TO A CELL'S SQUARE ----

// THE AREA of a piece seen from above, mm2 (never under 0). Worked out from its first corner, so a piece lying on one line gives exactly nothing
inline double AvPxPlaces_Area(AvPxPlacesPoly const &p)
{
	double twice = 0.0;

	for (int k = 1; k + 1 < p.n; k++)
	{
		twice += (p.x[k] - p.x[0]) * (p.z[k + 1] - p.z[0]) - (p.x[k + 1] - p.x[0]) * (p.z[k] - p.z[0]);
	}

	return fabs(twice) * 0.5;
}

// the middle of a piece's area seen from above (its first corner for a piece of no area)
inline void AvPxPlaces_Middle(AvPxPlacesPoly const &p, double *mx, double *mz)
{
	double twice = 0.0, sx = 0.0, sz = 0.0;

	for (int k = 1; k + 1 < p.n; k++)
	{
		double const a = (p.x[k] - p.x[0]) * (p.z[k + 1] - p.z[0]) - (p.x[k + 1] - p.x[0]) * (p.z[k] - p.z[0]);

		twice += a;
		sx += a * (p.x[0] + p.x[k] + p.x[k + 1]) / 3.0;
		sz += a * (p.z[0] + p.z[k] + p.z[k + 1]) / 3.0;
	}

	*mx = twice != 0.0 ? sx / twice : (p.n > 0 ? p.x[0] : 0.0);
	*mz = twice != 0.0 ? sz / twice : (p.n > 0 ? p.z[0] : 0.0);
}

// one side of the square kept: side 0 x >= v, 1 x <= v, 2 z >= v, 3 z <= v. A corner made on the side takes the side's own number, exactly
inline void AvPxPlaces_KeepSide(AvPxPlacesPoly const &in, int side, double v, AvPxPlacesPoly *out)
{
	out->n = 0;

	auto const along = [side](double x, double z) { return side < 2 ? x : z; };
	auto const inside = [side, v](double w) { return (side % 2 == 0) ? w >= v : w <= v; };

	for (int k = 0; k < in.n; k++)
	{
		int const j = (k + 1) % in.n;
		double const a = along(in.x[k], in.z[k]), b = along(in.x[j], in.z[j]);
		bool const aIn = inside(a), bIn = inside(b);

		if (aIn && out->n < kAvPxPlacesPieceCorners)
		{
			out->x[out->n] = in.x[k];
			out->z[out->n] = in.z[k];
			out->n++;
		}

		if (aIn != bIn && out->n < kAvPxPlacesPieceCorners)
		{
			double const t = (v - a) / (b - a);
			double const cx = in.x[k] + t * (in.x[j] - in.x[k]), cz = in.z[k] + t * (in.z[j] - in.z[k]);

			out->x[out->n] = side < 2 ? v : cx;
			out->z[out->n] = side < 2 ? cz : v;
			out->n++;
		}
	}
}

// A FACE'S CORNERS (x, z: n of them, convex) CUT TO THE SQUARE x0..x1, z0..z1: the piece, and its area (0: the face does not reach into the square)
inline double AvPxPlaces_CutToSquare(double const *x, double const *z, int n, double x0, double z0, double x1, double z1, AvPxPlacesPoly *piece)
{
	AvPxPlacesPoly a, b;

	piece->n = 0;

	if (n < 3 || n > kAvPxPlacesCorners)
	{
		return 0.0;
	}

	a.n = n;

	for (int k = 0; k < n; k++)
	{
		a.x[k] = x[k];
		a.z[k] = z[k];
	}

	AvPxPlaces_KeepSide(a, 0, x0, &b);
	AvPxPlaces_KeepSide(b, 1, x1, &a);
	AvPxPlaces_KeepSide(a, 2, z0, &b);
	AvPxPlaces_KeepSide(b, 3, z1, piece);
	return piece->n >= 3 ? AvPxPlaces_Area(*piece) : 0.0;
}

// THE HEIGHT OF A FACE'S PLANE at (x, z), mm: the plane through its corners (Newell's normal); its middle's height for a face seen edge on (none is asked here)
inline double AvPxPlaces_HeightAt(AvPxPlacesFace const &f, double x, double z)
{
	double nx = 0.0, ny = 0.0, nz = 0.0, cx = 0.0, cy = 0.0, cz = 0.0;

	for (int k = 0; k < f.corners; k++)
	{
		int const j = (k + 1) % f.corners;

		nx += (f.y[k] - f.y[j]) * (f.z[k] + f.z[j]);
		ny += (f.z[k] - f.z[j]) * (f.x[k] + f.x[j]);
		nz += (f.x[k] - f.x[j]) * (f.y[k] + f.y[j]);
		cx += f.x[k];
		cy += f.y[k];
		cz += f.z[k];
	}

	cx /= f.corners;
	cy /= f.corners;
	cz /= f.corners;
	return ny != 0.0 ? cy - (nx * (x - cx) + nz * (z - cz)) / ny : cy;
}

// ---- 2. THE SAME GROUND, BY EDGES ----

// one edge of a face, its line told in whole numbers: in space (d3: the way, reduced and with its first number over 0; m3: the way crossed with a corner, the
// same for every point of the line; t3: the corners' places along it) and seen from above (d2, m2, t2, with the corners' heights), each where it is an edge there
struct AvPxPlacesEdge
{
	int face = -1;
	bool inSpace = false, fromAbove = false;
	long long d3[3] = {}, m3[3] = {}, t3p = 0, t3q = 0;
	long long d2[2] = {}, m2 = 0, t2p = 0, t2q = 0;
	double px = 0.0, py = 0.0, pz = 0.0, qx = 0.0, qy = 0.0, qz = 0.0;   // its corners (x, z from the map's origin)
};

inline long long AvPxPlaces_Gcd(long long a, long long b)
{
	a = a < 0 ? -a : a;
	b = b < 0 ? -b : b;

	while (b != 0)
	{
		long long const r = a % b;

		a = b;
		b = r;
	}

	return a;
}

// an edge from corner p to corner q (whole numbers, from the map's origin, each within the guard)
inline AvPxPlacesEdge AvPxPlaces_EdgeOf(int face, long long px, long long py, long long pz, long long qx, long long qy, long long qz)
{
	AvPxPlacesEdge e;

	e.face = face;
	e.px = (double)px; e.py = (double)py; e.pz = (double)pz;
	e.qx = (double)qx; e.qy = (double)qy; e.qz = (double)qz;

	long long dx = qx - px, dy = qy - py, dz = qz - pz;
	long long const g3 = AvPxPlaces_Gcd(AvPxPlaces_Gcd(dx, dy), dz);

	if (g3 != 0)
	{
		long long w[3] = { dx / g3, dy / g3, dz / g3 };
		int const first = w[0] != 0 ? 0 : (w[1] != 0 ? 1 : 2);

		if (w[first] < 0)
		{
			w[0] = -w[0]; w[1] = -w[1]; w[2] = -w[2];
		}

		e.inSpace = true;
		e.d3[0] = w[0]; e.d3[1] = w[1]; e.d3[2] = w[2];
		e.m3[0] = w[1] * pz - w[2] * py;
		e.m3[1] = w[2] * px - w[0] * pz;
		e.m3[2] = w[0] * py - w[1] * px;
		e.t3p = w[0] * px + w[1] * py + w[2] * pz;
		e.t3q = w[0] * qx + w[1] * qy + w[2] * qz;
	}

	long long const g2 = AvPxPlaces_Gcd(dx, dz);

	if (g2 != 0)
	{
		long long w[2] = { dx / g2, dz / g2 };

		if (w[0] < 0 || (w[0] == 0 && w[1] < 0))
		{
			w[0] = -w[0]; w[1] = -w[1];
		}

		e.fromAbove = true;
		e.d2[0] = w[0]; e.d2[1] = w[1];
		e.m2 = w[0] * pz - w[1] * px;
		e.t2p = w[0] * px + w[1] * pz;
		e.t2q = w[0] * qx + w[1] * qz;
	}

	return e;
}

// an edge's height seen from above at its place t along its line (its two corners' heights, between)
inline double AvPxPlaces_HeightAlong(AvPxPlacesEdge const &e, double t)
{
	double const span = (double)(e.t2q - e.t2p);

	return span != 0.0 ? e.py + (t - (double)e.t2p) * (e.qy - e.py) / span : e.py;
}

// ONE STRETCH OF AN EDGE: the edge, and the part of it taken (u0 to u1 of the way from p to q)
struct AvPxPlacesStretch
{
	int edge = -1;
	int holder = -1;       // whom it joins: a face (the parts) or a piece (the places)
	double u0 = 0.0, u1 = 1.0;
};

// union-find over n things
struct AvPxPlacesSets
{
	std::vector<int> up;

	explicit AvPxPlacesSets(size_t n) : up(n)
	{
		for (size_t i = 0; i < n; i++)
		{
			up[i] = (int)i;
		}
	}

	int Top(int i)
	{
		while (up[(size_t)i] != i)
		{
			up[(size_t)i] = up[(size_t)up[(size_t)i]];
			i = up[(size_t)i];
		}

		return i;
	}

	void Join(int a, int b)
	{
		a = Top(a);
		b = Top(b);

		if (a != b)
		{
			up[(size_t)std::max(a, b)] = std::min(a, b);   // (the lower keeps it: the level's own order decides, the same every time)
		}
	}
};

// THE SAME GROUND, over stretches: every two stretches whose edges lie on one line in space and overlap over more than nothing join their holders (rule i);
// asked, so do two on one line seen from above whose heights over the overlap differ by no more than `step` at both its ends (rule ii). Each line's stretches
// are swept in the order of their places along it: rule i joins each to the one reaching farthest before it (all that overlap are then one); rule ii asks
// each one that is still open, for the step is between two edges, not a chain
inline void AvPxPlaces_JoinAlong(std::vector<AvPxPlacesEdge> const &edges, std::vector<AvPxPlacesStretch> const &stretches, bool fromAbove, double step, AvPxPlacesSets *sets)
{
	struct Seen
	{
		size_t s;
		double lo, hi;
	};

	// (i) in space
	{
		std::vector<Seen> seen;

		seen.reserve(stretches.size());

		for (size_t s = 0; s < stretches.size(); s++)
		{
			AvPxPlacesEdge const &e = edges[(size_t)stretches[s].edge];

			if (!e.inSpace)
			{
				continue;
			}

			double const a = (double)e.t3p + stretches[s].u0 * (double)(e.t3q - e.t3p), b = (double)e.t3p + stretches[s].u1 * (double)(e.t3q - e.t3p);

			seen.push_back(Seen{ s, std::min(a, b), std::max(a, b) });
		}

		auto const lineOf = [&](Seen const &v) -> AvPxPlacesEdge const & { return edges[(size_t)stretches[v.s].edge]; };
		auto const sameLine = [&](Seen const &a, Seen const &b)
		{
			AvPxPlacesEdge const &p = lineOf(a), &q = lineOf(b);
			return p.d3[0] == q.d3[0] && p.d3[1] == q.d3[1] && p.d3[2] == q.d3[2] && p.m3[0] == q.m3[0] && p.m3[1] == q.m3[1] && p.m3[2] == q.m3[2];
		};

		std::sort(seen.begin(), seen.end(), [&](Seen const &a, Seen const &b)
		{
			AvPxPlacesEdge const &p = lineOf(a), &q = lineOf(b);

			for (int k = 0; k < 3; k++)
			{
				if (p.d3[k] != q.d3[k]) { return p.d3[k] < q.d3[k]; }
			}

			for (int k = 0; k < 3; k++)
			{
				if (p.m3[k] != q.m3[k]) { return p.m3[k] < q.m3[k]; }
			}

			return a.lo != b.lo ? a.lo < b.lo : a.s < b.s;
		});

		size_t reach = 0;

		for (size_t i = 0; i < seen.size(); i++)
		{
			if (i > 0 && sameLine(seen[i], seen[reach]) && seen[i].lo < seen[reach].hi)
			{
				sets->Join(stretches[seen[i].s].holder, stretches[seen[reach].s].holder);
				reach = seen[i].hi > seen[reach].hi ? i : reach;
			}
			else
			{
				reach = i;
			}
		}
	}

	if (!fromAbove)
	{
		return;
	}

	// (ii) seen from above, with the step
	std::vector<Seen> seen;

	seen.reserve(stretches.size());

	for (size_t s = 0; s < stretches.size(); s++)
	{
		AvPxPlacesEdge const &e = edges[(size_t)stretches[s].edge];

		if (!e.fromAbove)
		{
			continue;
		}

		double const a = (double)e.t2p + stretches[s].u0 * (double)(e.t2q - e.t2p), b = (double)e.t2p + stretches[s].u1 * (double)(e.t2q - e.t2p);

		seen.push_back(Seen{ s, std::min(a, b), std::max(a, b) });
	}

	auto const lineOf = [&](Seen const &v) -> AvPxPlacesEdge const & { return edges[(size_t)stretches[v.s].edge]; };
	auto const sameLine = [&](Seen const &a, Seen const &b)
	{
		AvPxPlacesEdge const &p = lineOf(a), &q = lineOf(b);
		return p.d2[0] == q.d2[0] && p.d2[1] == q.d2[1] && p.m2 == q.m2;
	};

	std::sort(seen.begin(), seen.end(), [&](Seen const &a, Seen const &b)
	{
		AvPxPlacesEdge const &p = lineOf(a), &q = lineOf(b);

		if (p.d2[0] != q.d2[0]) { return p.d2[0] < q.d2[0]; }
		if (p.d2[1] != q.d2[1]) { return p.d2[1] < q.d2[1]; }
		if (p.m2 != q.m2) { return p.m2 < q.m2; }
		return a.lo != b.lo ? a.lo < b.lo : a.s < b.s;
	});

	std::vector<size_t> open;

	for (size_t i = 0; i < seen.size(); i++)
	{
		if (i > 0 && !sameLine(seen[i], seen[i - 1]))
		{
			open.clear();
		}

		size_t kept = 0;

		for (size_t o = 0; o < open.size(); o++)
		{
			Seen const &was = seen[open[o]];

			if (!(was.hi > seen[i].lo))
			{
				continue;   // (it ends before this one starts: closed for the rest of the line)
			}

			open[kept++] = open[o];

			double const lo = seen[i].lo, hi = std::min(seen[i].hi, was.hi);
			AvPxPlacesEdge const &mine = lineOf(seen[i]), &theirs = lineOf(was);
			double const stepLo = fabs(AvPxPlaces_HeightAlong(mine, lo) - AvPxPlaces_HeightAlong(theirs, lo));
			double const stepHi = fabs(AvPxPlaces_HeightAlong(mine, hi) - AvPxPlaces_HeightAlong(theirs, hi));

			if (hi > lo && stepLo <= step && stepHi <= step)
			{
				sets->Join(stretches[seen[i].s].holder, stretches[was.s].holder);
			}
		}

		open.resize(kept);
		open.push_back(i);
	}
}

// AN EDGE CUT TO THE SQUARE seen from above: the part u0 to u1 of the way from p to q inside x0..x1, z0..z1 (closed). False when none of it is, or what is
// has no length (an edge straight up and down is kept whole when its foot is inside: it has length in space)
inline bool AvPxPlaces_EdgeInSquare(AvPxPlacesEdge const &e, double x0, double z0, double x1, double z1, double *u0, double *u1)
{
	double lo = 0.0, hi = 1.0;
	double const dx = e.qx - e.px, dz = e.qz - e.pz;
	double const p[4] = { -dx, dx, -dz, dz }, q[4] = { e.px - x0, x1 - e.px, e.pz - z0, z1 - e.pz };

	for (int k = 0; k < 4; k++)
	{
		if (p[k] == 0.0)
		{
			if (q[k] < 0.0)
			{
				return false;
			}

			continue;
		}

		double const r = q[k] / p[k];

		if (p[k] < 0.0)
		{
			lo = std::max(lo, r);
		}
		else
		{
			hi = std::min(hi, r);
		}
	}

	*u0 = lo;
	*u1 = hi;
	return (dx == 0.0 && dz == 0.0) ? true : hi > lo;
}

// TWO EDGES SEEN FROM ABOVE, side by side: the stretch of the first that the second lies along (its length, mm), how far apart the two lines are at its two ends
// (mm, seen from above), the step between them there (mm, the larger of the two ends), and the angle between them (degrees). length 0 when they do not lie
// along one another at all (or one has no length seen from above)
struct AvPxPlacesBeside
{
	double length = 0.0, apartLow = 0.0, apartHigh = 0.0, step = 0.0, angle = 0.0;
	double midX = 0.0, midZ = 0.0;   // the stretch's middle seen from above
};

inline AvPxPlacesBeside AvPxPlaces_Beside(double ax0, double ay0, double az0, double ax1, double ay1, double az1, double bx0, double by0, double bz0, double bx1, double by1, double bz1)
{
	AvPxPlacesBeside b;
	double const lenA = sqrt((ax1 - ax0) * (ax1 - ax0) + (az1 - az0) * (az1 - az0)), lenB = sqrt((bx1 - bx0) * (bx1 - bx0) + (bz1 - bz0) * (bz1 - bz0));

	if (!(lenA > 0.0) || !(lenB > 0.0))
	{
		return b;
	}

	double const ux = (ax1 - ax0) / lenA, uz = (az1 - az0) / lenA, vx = (bx1 - bx0) / lenB, vz = (bz1 - bz0) / lenB;
	double const t0 = (bx0 - ax0) * ux + (bz0 - az0) * uz, t1 = (bx1 - ax0) * ux + (bz1 - az0) * uz;
	double const s0 = std::max(0.0, std::min(t0, t1)), s1 = std::min(lenA, std::max(t0, t1));

	if (!(s1 > s0))
	{
		return b;
	}

	// the stretch's two ends on the first edge, how far each is from the second edge's line, and the second edge's own height across from each
	double apart[2], step = 0.0;

	for (int k = 0; k < 2; k++)
	{
		double const s = k == 0 ? s0 : s1, px = ax0 + s * ux, pz = az0 + s * uz, py = ay0 + (ay1 - ay0) * (s / lenA);
		double const along = (px - bx0) * vx + (pz - bz0) * vz, qy = by0 + (by1 - by0) * std::max(0.0, std::min(1.0, along / lenB));

		apart[k] = fabs((px - bx0) * vz - (pz - bz0) * vx);
		step = std::max(step, fabs(py - qy));
	}

	b.length = s1 - s0;
	b.apartLow = apart[0];
	b.apartHigh = apart[1];
	b.step = step;
	b.angle = acos(std::min(1.0, fabs(ux * vx + uz * vz))) * (180.0 / 3.14159265358979323846);
	b.midX = ax0 + 0.5 * (s0 + s1) * ux;
	b.midZ = az0 + 0.5 * (s0 + s1) * uz;
	return b;
}

// ---- ONE LINE WITHIN ROUNDING (the third way of telling the same ground, counted beside the exact two) ----
//
// Two edges lie on one line when, over the stretch they share, their lines are no further apart than rounding to the level's unit can make them. The sum: a
// corner told in whole millimetres stands up to half a unit off its true place each way, so seen from above its true place is within the root of a half
// (0.7072 mm) of it, and two edges cut from ONE true line can stand the root of 2 units apart there: 1.4143 mm. In space, each corner within the root of three
// quarters (0.8661 mm), the two edges up to the root of 3 apart: 1.7321 mm. No other nearness is taken: a seam a few millimetres off is a slip of the level's
// maker, not rounding, and no rule of lines joins it.
constexpr double kAvPxPlacesRoundingFromAbove = 1.4143;   // mm: the root of 2 (the sum above)
constexpr double kAvPxPlacesRoundingInSpace = 1.7321;     // mm: the root of 3

// TWO EDGES IN SPACE, side by side: the stretch of the first that the second lies along (mm, in space) and how far apart the two lines are at its two ends (mm,
// in space). length 0 when they share no stretch, or one has no length
inline AvPxPlacesBeside AvPxPlaces_BesideInSpace(double ax0, double ay0, double az0, double ax1, double ay1, double az1, double bx0, double by0, double bz0, double bx1, double by1, double bz1)
{
	AvPxPlacesBeside b;
	double const ax = ax1 - ax0, ay = ay1 - ay0, az = az1 - az0, bx = bx1 - bx0, by = by1 - by0, bz = bz1 - bz0;
	double const lenA = sqrt(ax * ax + ay * ay + az * az), lenB = sqrt(bx * bx + by * by + bz * bz);

	if (!(lenA > 0.0) || !(lenB > 0.0))
	{
		return b;
	}

	double const ux = ax / lenA, uy = ay / lenA, uz = az / lenA, vx = bx / lenB, vy = by / lenB, vz = bz / lenB;
	double const t0 = (bx0 - ax0) * ux + (by0 - ay0) * uy + (bz0 - az0) * uz, t1 = (bx1 - ax0) * ux + (by1 - ay0) * uy + (bz1 - az0) * uz;
	double const s0 = std::max(0.0, std::min(t0, t1)), s1 = std::min(lenA, std::max(t0, t1));

	if (!(s1 > s0))
	{
		return b;
	}

	double apart[2];

	for (int k = 0; k < 2; k++)
	{
		double const s = k == 0 ? s0 : s1, px = ax0 + s * ux - bx0, py = ay0 + s * uy - by0, pz = az0 + s * uz - bz0;
		double const cx = py * vz - pz * vy, cy = pz * vx - px * vz, cz = px * vy - py * vx;

		apart[k] = sqrt(cx * cx + cy * cy + cz * cz);
	}

	b.length = s1 - s0;
	b.apartLow = apart[0];
	b.apartHigh = apart[1];
	b.angle = acos(std::min(1.0, fabs(ux * vx + uy * vy + uz * vz))) * (180.0 / 3.14159265358979323846);
	return b;
}

// WHETHER TWO EDGES (each from (x0, y0, z0) to (x1, y1, z1)) LIE ON ONE LINE WITHIN ROUNDING: rule (i), in space within the root of 3 at both ends of a stretch
// more than the unit long; or rule (ii), seen from above within the root of 2 at both ends of a stretch more than the unit long, with a step of `step` at most
inline bool AvPxPlaces_OneLineWithinRounding(double const a[6], double const b[6], double step)
{
	AvPxPlacesBeside const inSpace = AvPxPlaces_BesideInSpace(a[0], a[1], a[2], a[3], a[4], a[5], b[0], b[1], b[2], b[3], b[4], b[5]);

	if (inSpace.length > 1.0 && inSpace.apartLow <= kAvPxPlacesRoundingInSpace && inSpace.apartHigh <= kAvPxPlacesRoundingInSpace)
	{
		return true;
	}

	AvPxPlacesBeside const fromAbove = AvPxPlaces_Beside(a[0], a[1], a[2], a[3], a[4], a[5], b[0], b[1], b[2], b[3], b[4], b[5]);

	return fromAbove.length > 1.0 && fromAbove.apartLow <= kAvPxPlacesRoundingFromAbove && fromAbove.apartHigh <= kAvPxPlacesRoundingFromAbove && fromAbove.step <= step;
}

// THE JOINS WITHIN ROUNDING, a cell at a time: each two of the given stretches (edges of faces, or of pieces, each cut to the cell's square) whose holders are
// not yet one, and that lie on one line within rounding, join their holders. sameAs: only stretches whose holders give the same answer are asked (a part, for
// the places; none for the parts). Every two in a cell are asked: what that costs is said by the caller's clock
template <typename SameAs>
inline void AvPxPlaces_JoinWithinRounding(std::vector<AvPxPlacesEdge> const &edges, std::vector<AvPxPlacesStretch> const &stretches, double step, SameAs sameAs, AvPxPlacesSets *sets)
{
	std::vector<std::array<double, 6> > cut(stretches.size());

	for (size_t s = 0; s < stretches.size(); s++)
	{
		AvPxPlacesEdge const &e = edges[(size_t)stretches[s].edge];
		double const u0 = stretches[s].u0, u1 = stretches[s].u1;

		cut[s] = { e.px + u0 * (e.qx - e.px), e.py + u0 * (e.qy - e.py), e.pz + u0 * (e.qz - e.pz), e.px + u1 * (e.qx - e.px), e.py + u1 * (e.qy - e.py), e.pz + u1 * (e.qz - e.pz) };
	}

	for (size_t a = 0; a < stretches.size(); a++)
	{
		for (size_t b = a + 1; b < stretches.size(); b++)
		{
			int const ha = stretches[a].holder, hb = stretches[b].holder;

			if (ha == hb || !sameAs(ha, hb) || sets->Top(ha) == sets->Top(hb))
			{
				continue;
			}

			if (AvPxPlaces_OneLineWithinRounding(cut[a].data(), cut[b].data(), step))
			{
				sets->Join(ha, hb);
			}
		}
	}
}

// ---- 3 and 4. THE PLACES AND THE COUNT ----

// whether two convex pieces lie over one another, seen from above, by more than the unit squared. Their common part is kept whole: a piece of 12 corners cut
// by 12 sides has 24 at most, each side adding one
inline bool AvPxPlaces_Over(AvPxPlacesPoly const &a, AvPxPlacesPoly const &b)
{
	struct Both
	{
		int n = 0;
		double x[2 * kAvPxPlacesPieceCorners] = {}, z[2 * kAvPxPlacesPieceCorners] = {};
	};

	Both kept, next;

	kept.n = a.n;

	for (int k = 0; k < a.n; k++)
	{
		kept.x[k] = a.x[k];
		kept.z[k] = a.z[k];
	}

	double turn = 0.0;

	for (int k = 1; k + 1 < b.n && turn == 0.0; k++)
	{
		turn = (b.x[k] - b.x[0]) * (b.z[k + 1] - b.z[0]) - (b.x[k + 1] - b.x[0]) * (b.z[k] - b.z[0]);
	}

	if (turn == 0.0 || a.n < 3)
	{
		return false;
	}

	for (int k = 0; k < b.n && kept.n >= 3; k++)
	{
		int const j = (k + 1) % b.n;
		double const ex = b.x[j] - b.x[k], ez = b.z[j] - b.z[k];

		next.n = 0;

		for (int i = 0; i < kept.n; i++)
		{
			int const l = (i + 1) % kept.n;
			double const si = (ex * (kept.z[i] - b.z[k]) - ez * (kept.x[i] - b.x[k])) * (turn > 0.0 ? 1.0 : -1.0);
			double const sl = (ex * (kept.z[l] - b.z[k]) - ez * (kept.x[l] - b.x[k])) * (turn > 0.0 ? 1.0 : -1.0);

			if (si >= 0.0 && next.n < 2 * kAvPxPlacesPieceCorners)
			{
				next.x[next.n] = kept.x[i];
				next.z[next.n] = kept.z[i];
				next.n++;
			}

			if ((si >= 0.0) != (sl >= 0.0) && next.n < 2 * kAvPxPlacesPieceCorners)
			{
				double const t = si / (si - sl);

				next.x[next.n] = kept.x[i] + t * (kept.x[l] - kept.x[i]);
				next.z[next.n] = kept.z[i] + t * (kept.z[l] - kept.z[i]);
				next.n++;
			}
		}

		kept = next;
	}

	double twice = 0.0;

	for (int k = 1; k + 1 < kept.n; k++)
	{
		twice += (kept.x[k] - kept.x[0]) * (kept.z[k + 1] - kept.z[0]) - (kept.x[k + 1] - kept.x[0]) * (kept.z[k] - kept.z[0]);
	}

	return kept.n >= 3 && fabs(twice) * 0.5 > kAvPxPlacesStackedOver;
}

// A FACE LOOKED AT (the top of this file, A LEVEL IS OUTSIDE INPUT): 0 good, else why it is refused: 1 no number, 2 too far, 3 its corners, 4 no area, 5 order
inline int AvPxPlaces_FaceFault(AvPxPlacesFace const &f, AvPxPlacesMap const &map, long long *x, long long *y, long long *z)
{
	if (f.corners < 3 || f.corners > kAvPxPlacesCorners)
	{
		return 3;
	}

	for (int k = 0; k < f.corners; k++)
	{
		double const v[3] = { f.x[k], f.y[k], f.z[k] };

		for (int c = 0; c < 3; c++)
		{
			if (!IsRealNumber(v[c]) || v[c] != floor(v[c]))
			{
				return 1;
			}
		}

		double const fx = f.x[k] - (double)map.originX, fz = f.z[k] - (double)map.originZ;

		if (fabs(fx) > (double)kAvPxPlacesFarthest || fabs(f.y[k]) > (double)kAvPxPlacesFarthest || fabs(fz) > (double)kAvPxPlacesFarthest)
		{
			return 2;
		}

		x[k] = (long long)fx;
		y[k] = (long long)f.y[k];
		z[k] = (long long)fz;
	}

	// seen from above: twice its area, and every turn one way, once round
	long long twice = 0;
	int turnsLeft = 0, turnsRight = 0;
	double angle = 0.0;

	for (int k = 0; k < f.corners; k++)
	{
		int const j = (k + 1) % f.corners;

		twice += x[k] * z[j] - x[j] * z[k];
	}

	if (twice == 0)
	{
		return 4;
	}

	for (int k = 0; k < f.corners; k++)
	{
		int const j = (k + 1) % f.corners, l = (k + 2) % f.corners;
		long long const ax = x[j] - x[k], az = z[j] - z[k], bx = x[l] - x[j], bz = z[l] - z[j];

		if ((ax == 0 && az == 0) || (bx == 0 && bz == 0))
		{
			continue;   // (two corners at one place seen from above: no turn there)
		}

		long long const cross = ax * bz - az * bx;

		turnsLeft += cross > 0 ? 1 : 0;
		turnsRight += cross < 0 ? 1 : 0;
		angle += atan2((double)cross, (double)(ax * bx + az * bz));
	}

	if ((turnsLeft > 0 && turnsRight > 0) || !(fabs(fabs(angle) - 2.0 * 3.14159265358979323846) < 1.0))
	{
		return 5;
	}

	return 0;
}

// THE PLACES OF A LEVEL AND THEIR COUNT (the top of this file). faces: the level's faces that look up, in its own order; nearFaces: for each cell of the map,
// the faces whose box covers it (water_map_near.h's lists); fromAbove: rule (ii) as well as rule (i). False, and nothing made, for a map that is none or
// lists that are not its cells'. withinRounding: the third way, counted beside the exact two: two edges are also on one line when they lie within rounding
// (AvPxPlaces_OneLineWithinRounding), asked of every two edges in a cell (the parts) and of every two of one part's pieces' edges in a cell (the places)
inline bool AvPxPlaces_Make(AvPxPlacesMap const &map, std::vector<AvPxPlacesFace> const &faces, std::vector<std::vector<int> > const &nearFaces, bool fromAbove, AvPxPlacesMade *made, bool withinRounding = false)
{
	if (!made)
	{
		return false;
	}

	*made = AvPxPlacesMade();

	if (map.cellsX < 1 || map.cellsZ < 1 || map.cell < 1 || map.cell > kAvPxPlacesFarthest || nearFaces.size() != (size_t)map.cellsX * (size_t)map.cellsZ)
	{
		return false;
	}

	size_t const cells = nearFaces.size(), faceCount = faces.size();

	if (cells > (size_t)INT32_MAX || faceCount > (size_t)INT32_MAX)
	{
		return false;   // (the door: a count held as 32 bits below)
	}
	double const side = (double)map.cell;

	// THE FACES LOOKED AT, and their edges (a refused face has none)
	std::vector<char> good(faceCount, 0);
	std::vector<int> firstEdge(faceCount + 1, 0);
	long long edgeCount = 0;

	for (size_t f = 0; f < faceCount; f++)
	{
		long long x[kAvPxPlacesCorners], y[kAvPxPlacesCorners], z[kAvPxPlacesCorners];
		int const fault = AvPxPlaces_FaceFault(faces[f], map, x, y, z);

		made->refusedCorners += (fault == 3 && faces[f].corners != 0) ? 1 : 0;   // (a face of no corners is a slot left empty: no face, passed over uncounted)
		made->refusedNoNumber += fault == 1 ? 1 : 0;
		made->refusedFar += fault == 2 ? 1 : 0;
		made->refusedNoArea += fault == 4 ? 1 : 0;
		made->refusedOrder += fault == 5 ? 1 : 0;
		good[f] = fault == 0 ? 1 : 0;
		edgeCount += fault == 0 ? faces[f].corners : 0;
	}

	if (edgeCount > (long long)INT32_MAX)
	{
		*made = AvPxPlacesMade();
		return false;   // (the door: an edge's number is held as 32 bits)
	}

	std::vector<AvPxPlacesEdge> edges;

	edges.reserve((size_t)edgeCount);

	for (size_t f = 0; f < faceCount; f++)
	{
		firstEdge[f] = (int)edges.size();

		if (!good[f])
		{
			continue;
		}

		long long x[kAvPxPlacesCorners], y[kAvPxPlacesCorners], z[kAvPxPlacesCorners];

		AvPxPlaces_FaceFault(faces[f], map, x, y, z);

		for (int k = 0; k < faces[f].corners; k++)
		{
			int const j = (k + 1) % faces[f].corners;

			edges.push_back(AvPxPlaces_EdgeOf((int)f, x[k], y[k], z[k], x[j], y[j], z[j]));
		}
	}

	firstEdge[faceCount] = (int)edges.size();

	// PARTS: every edge whole, owned by its face
	AvPxPlacesSets faceSets(faceCount);
	{
		std::vector<AvPxPlacesStretch> whole(edges.size());

		for (size_t e = 0; e < edges.size(); e++)
		{
			whole[e].edge = (int)e;
			whole[e].holder = edges[e].face;
		}

		AvPxPlaces_JoinAlong(edges, whole, fromAbove, side, &faceSets);
	}

	// THE PIECES, counted first, then made: a cell's faces taken once each (a list that names a face twice names it once), in the cell's order
	std::vector<int> cellStart(cells + 1, 0);
	long long pieceCount = 0;

	auto const facesOfCell = [&](size_t c, std::vector<int> *out, bool count)
	{
		out->clear();

		for (int k : nearFaces[c])
		{
			if (k < 0 || (size_t)k >= faceCount)
			{
				made->nearRefused += count ? 1 : 0;
				continue;
			}

			if (good[(size_t)k])
			{
				out->push_back(k);
			}
		}

		std::sort(out->begin(), out->end());
		out->erase(std::unique(out->begin(), out->end()), out->end());
	};

	auto const squareOf = [&](size_t c, double *x0, double *z0, double *x1, double *z1)
	{
		*x0 = (double)(c % (size_t)map.cellsX) * side;
		*z0 = (double)(c / (size_t)map.cellsX) * side;
		*x1 = *x0 + side;
		*z1 = *z0 + side;
	};

	auto const cornersOf = [&](size_t f, double *x, double *z)
	{
		for (int k = 0; k < faces[f].corners; k++)
		{
			x[k] = faces[f].x[k] - (double)map.originX;
			z[k] = faces[f].z[k] - (double)map.originZ;
		}
	};

	std::vector<int> here;

	// THE PARTS WITHIN ROUNDING: every two edges in a cell, each cut to its square, whose faces are not one part yet
	if (withinRounding)
	{
		std::vector<AvPxPlacesStretch> inCell;

		for (size_t c = 0; c < cells; c++)
		{
			double x0, z0, x1, z1;

			squareOf(c, &x0, &z0, &x1, &z1);
			facesOfCell(c, &here, false);
			inCell.clear();

			for (int f : here)
			{
				for (int e = firstEdge[(size_t)f]; e < firstEdge[(size_t)f + 1]; e++)
				{
					AvPxPlacesStretch s;

					s.edge = e;
					s.holder = f;

					if (AvPxPlaces_EdgeInSquare(edges[(size_t)e], x0, z0, x1, z1, &s.u0, &s.u1))
					{
						inCell.push_back(s);
					}
				}
			}

			AvPxPlaces_JoinWithinRounding(edges, inCell, side, [](int, int) { return true; }, &faceSets);
		}

	}

	for (size_t c = 0; c < cells; c++)
	{
		double x0, z0, x1, z1;

		squareOf(c, &x0, &z0, &x1, &z1);
		facesOfCell(c, &here, true);

		for (int f : here)
		{
			double x[kAvPxPlacesCorners], z[kAvPxPlacesCorners];
			AvPxPlacesPoly piece;

			cornersOf((size_t)f, x, z);
			pieceCount += AvPxPlaces_CutToSquare(x, z, faces[(size_t)f].corners, x0, z0, x1, z1, &piece) > 0.0 ? 1 : 0;
		}
	}

	struct Piece
	{
		int face;
		double area, y;
		AvPxPlacesPoly poly;
	};

	if (pieceCount > (long long)INT32_MAX)
	{
		*made = AvPxPlacesMade();
		return false;   // (the door: a piece's number is held as 32 bits)
	}

	std::vector<Piece> pieces;

	pieces.reserve((size_t)pieceCount);

	for (size_t c = 0; c < cells; c++)
	{
		double x0, z0, x1, z1;

		cellStart[c] = (int)pieces.size();
		squareOf(c, &x0, &z0, &x1, &z1);
		facesOfCell(c, &here, false);

		for (int f : here)
		{
			double x[kAvPxPlacesCorners], z[kAvPxPlacesCorners];
			Piece p;

			cornersOf((size_t)f, x, z);
			p.face = f;
			p.area = AvPxPlaces_CutToSquare(x, z, faces[(size_t)f].corners, x0, z0, x1, z1, &p.poly);

			if (p.area > 0.0)
			{
				double mx, mz;

				AvPxPlaces_Middle(p.poly, &mx, &mz);
				p.y = AvPxPlaces_HeightAt(faces[(size_t)f], mx + (double)map.originX, mz + (double)map.originZ);
				pieces.push_back(p);
			}
		}
	}

	cellStart[cells] = (int)pieces.size();
	made->pieces = (long long)pieces.size();

	// THE PARTS NUMBERED in the level's order (a part's number is its first face's turn among the parts with a piece)
	std::vector<int> partOfTop(faceCount, -1);

	made->partOfFace.assign(faceCount, -1);

	for (size_t f = 0; f < faceCount; f++)
	{
		int const top = faceSets.Top((int)f);

		if (good[f] && partOfTop[(size_t)top] < 0)
		{
			partOfTop[(size_t)top] = made->parts++;
		}

		made->partOfFace[f] = good[f] ? partOfTop[(size_t)top] : -1;
	}

	// THE PLACES OF EACH CELL: its pieces of one part joined by their edges inside the square
	AvPxPlacesSets pieceSets(pieces.size());
	std::vector<AvPxPlacesStretch> inSquare;

	for (size_t c = 0; c < cells; c++)
	{
		double x0, z0, x1, z1;

		squareOf(c, &x0, &z0, &x1, &z1);
		inSquare.clear();

		for (int p = cellStart[c]; p < cellStart[c + 1]; p++)
		{
			int const f = pieces[(size_t)p].face;

			for (int e = firstEdge[(size_t)f]; e < firstEdge[(size_t)f + 1]; e++)
			{
				AvPxPlacesStretch s;

				s.edge = e;
				s.holder = p;

				if (AvPxPlaces_EdgeInSquare(edges[(size_t)e], x0, z0, x1, z1, &s.u0, &s.u1))
				{
					inSquare.push_back(s);
				}
			}
		}

		// (only pieces of one part may join: the stretches are swept a part at a time)
		std::stable_sort(inSquare.begin(), inSquare.end(), [&](AvPxPlacesStretch const &a, AvPxPlacesStretch const &b)
		{
			return made->partOfFace[(size_t)pieces[(size_t)a.holder].face] < made->partOfFace[(size_t)pieces[(size_t)b.holder].face];
		});

		for (size_t i = 0; i < inSquare.size(); )
		{
			int const part = made->partOfFace[(size_t)pieces[(size_t)inSquare[i].holder].face];
			size_t j = i;

			while (j < inSquare.size() && made->partOfFace[(size_t)pieces[(size_t)inSquare[j].holder].face] == part)
			{
				j++;
			}

			std::vector<AvPxPlacesStretch> const ofPart(inSquare.begin() + (ptrdiff_t)i, inSquare.begin() + (ptrdiff_t)j);

			AvPxPlaces_JoinAlong(edges, ofPart, fromAbove, side, &pieceSets);

			if (withinRounding)
			{
				AvPxPlaces_JoinWithinRounding(edges, ofPart, side, [](int, int) { return true; }, &pieceSets);   // (one part already: the stretches are of it alone)
			}

			i = j;
		}
	}

	// THE COUNT, then the places made to it
	std::vector<int> placeOfPiece(pieces.size(), -1);

	for (size_t p = 0; p < pieces.size(); p++)
	{
		made->counted += pieceSets.Top((int)p) == (int)p ? 1 : 0;
	}

	made->places.reserve((size_t)made->counted);

	for (size_t c = 0; c < cells; c++)
	{
		int const first = (int)made->places.size();

		for (int p = cellStart[c]; p < cellStart[c + 1]; p++)
		{
			int const top = pieceSets.Top(p);

			if (top == p)
			{
				AvPxPlace place;

				place.cell = (int)c;
				place.part = made->partOfFace[(size_t)pieces[(size_t)p].face];
				placeOfPiece[(size_t)p] = (int)made->places.size();
				made->places.push_back(place);
			}
		}

		for (int p = cellStart[c]; p < cellStart[c + 1]; p++)
		{
			int const at = placeOfPiece[(size_t)pieceSets.Top(p)];
			AvPxPlace &place = made->places[(size_t)at];

			placeOfPiece[(size_t)p] = at;
			place.y = (place.y * place.area + pieces[(size_t)p].y * pieces[(size_t)p].area) / (place.area + pieces[(size_t)p].area);
			place.area += pieces[(size_t)p].area;
			place.pieces++;
		}

		int const inCell = (int)made->places.size() - first;
		bool stacked = false;

		made->busiestCell = inCell > made->mostInACell ? (int)c : made->busiestCell;
		made->mostInACell = std::max(made->mostInACell, inCell);
		made->cellsByPlaces[inCell <= 0 ? 0 : (inCell <= 4 ? inCell - 1 : (inCell <= 8 ? 4 : (inCell <= 16 ? 5 : 6)))] += inCell > 0 ? 1 : 0;
		made->placesInCellsOverEight += inCell > 8 ? inCell : 0;

		for (int p = cellStart[c]; inCell > 1 && p < cellStart[c + 1] && !stacked; p++)
		{
			for (int q = p + 1; q < cellStart[c + 1] && !stacked; q++)
			{
				stacked = placeOfPiece[(size_t)p] != placeOfPiece[(size_t)q] && AvPxPlaces_Over(pieces[(size_t)p].poly, pieces[(size_t)q].poly);
			}
		}

		made->cellsWithMore += inCell > 1 ? 1 : 0;
		made->cellsStacked += (inCell > 1 && stacked) ? 1 : 0;
		made->cellsSideBySide += (inCell > 1 && !stacked) ? 1 : 0;
	}

	// EACH PLACE'S FACES (its pieces', one a piece), counted a place at a time and then laid, for whoever looks at a place's edges
	made->placeFacesStart.assign(made->places.size() + 1, 0);

	for (size_t p = 0; p < pieces.size(); p++)
	{
		made->placeFacesStart[(size_t)placeOfPiece[p] + 1]++;
	}

	for (size_t i = 0; i < made->places.size(); i++)
	{
		made->placeFacesStart[i + 1] += made->placeFacesStart[i];
	}

	made->placeFaces.assign(pieces.size(), -1);

	{
		std::vector<int> filled(made->places.size(), 0);

		for (size_t p = 0; p < pieces.size(); p++)
		{
			size_t const at = (size_t)placeOfPiece[p];

			made->placeFaces[(size_t)made->placeFacesStart[at] + (size_t)filled[at]++] = pieces[p].face;
		}
	}

	// THE PLACES BY AREA, the smallest and the median (a copy of the areas, as many as the places)
	{
		std::vector<double> areas;

		areas.reserve(made->places.size());

		for (AvPxPlace const &p : made->places)
		{
			areas.push_back(p.area);
			made->placesByArea[p.area < 1000.0 ? 0 : (p.area < 10000.0 ? 1 : (p.area < 100000.0 ? 2 : 3))]++;
		}

		if (!areas.empty())
		{
			std::vector<double>::iterator const middle = areas.begin() + (ptrdiff_t)((areas.size() - 1) / 2);

			std::nth_element(areas.begin(), middle, areas.end());
			made->medianArea = *middle;
			made->smallestArea = *std::min_element(areas.begin(), areas.end());
		}
	}

	// THE SHEETS, the parts taken as today: a part's places in one cell by height (higher first: y grows down), the first in its first layer, the next in its
	// next; each layer of a part takes, highest first, the lowest sheet no other layer with a place in one of its cells has
	std::vector<int> layerOf(made->places.size(), 0);
	std::vector<int> cellFirst(cells + 1, 0);

	for (size_t i = 0, c = 0; c <= cells; c++)
	{
		while (i < made->places.size() && (size_t)made->places[i].cell < c)
		{
			i++;
		}

		cellFirst[c] = (int)i;
	}

	for (size_t c = 0; c < cells; c++)
	{
		std::vector<int> order;

		for (int i = cellFirst[c]; i < cellFirst[c + 1]; i++)
		{
			order.push_back(i);
		}

		std::stable_sort(order.begin(), order.end(), [&](int a, int b)
		{
			AvPxPlace const &p = made->places[(size_t)a], &q = made->places[(size_t)b];
			return p.part != q.part ? p.part < q.part : p.y < q.y;
		});

		for (size_t k = 1; k < order.size(); k++)
		{
			if (made->places[(size_t)order[k]].part == made->places[(size_t)order[k - 1]].part)
			{
				layerOf[(size_t)order[k]] = layerOf[(size_t)order[k - 1]] + 1;
				made->cuts++;
			}
		}
	}

	// THE LAYERS THAT ARE USED, NUMBERED: the places sorted by their part and their layer, each new pair the next number, so there are never more layers than places
	std::vector<int> byLayer(made->places.size()), layerId(made->places.size(), -1);

	for (size_t i = 0; i < byLayer.size(); i++)
	{
		byLayer[i] = (int)i;
	}

	std::stable_sort(byLayer.begin(), byLayer.end(), [&](int a, int b)
	{
		int const pa = made->places[(size_t)a].part, pb = made->places[(size_t)b].part;
		return pa != pb ? pa < pb : layerOf[(size_t)a] < layerOf[(size_t)b];
	});

	int layers = 0;

	for (size_t k = 0; k < byLayer.size(); k++)
	{
		size_t const i = (size_t)byLayer[k], before = k > 0 ? (size_t)byLayer[k - 1] : 0;

		layers += (k == 0 || made->places[before].part != made->places[i].part || layerOf[before] != layerOf[i]) ? 1 : 0;
		layerId[i] = layers - 1;
	}

	std::vector<double> top((size_t)layers, 0.0);
	std::vector<char> used((size_t)layers, 0);
	std::vector<std::vector<int> > placesOfLayer((size_t)layers);
	std::vector<int> sheetOfLayer((size_t)layers, -1);

	for (size_t i = 0; i < made->places.size(); i++)
	{
		size_t const l = (size_t)layerId[i];

		top[l] = used[l] ? std::min(top[l], made->places[i].y) : made->places[i].y;
		used[l] = 1;
		placesOfLayer[l].push_back((int)i);
	}

	std::vector<int> order((size_t)layers);

	for (int l = 0; l < layers; l++)
	{
		order[(size_t)l] = l;
	}

	std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return top[(size_t)a] < top[(size_t)b]; });

	std::vector<char> taken;

	for (int l : order)
	{
		taken.assign((size_t)made->sheets + 1, 0);

		for (int i : placesOfLayer[(size_t)l])
		{
			int const c = made->places[(size_t)i].cell;

			for (int o = cellFirst[(size_t)c]; o < cellFirst[(size_t)c + 1]; o++)
			{
				size_t const other = (size_t)layerId[(size_t)o];

				if ((int)other != l && sheetOfLayer[other] >= 0)
				{
					taken[(size_t)sheetOfLayer[other]] = 1;
				}
			}
		}

		int sheet = 0;

		while (taken[(size_t)sheet])
		{
			sheet++;
		}

		sheetOfLayer[(size_t)l] = sheet;
		made->sheets = std::max(made->sheets, sheet + 1);
	}

	// (the check: no two places of one cell on one sheet)
	for (size_t c = 0; c < cells; c++)
	{
		for (int a = cellFirst[c]; a < cellFirst[c + 1]; a++)
		{
			for (int b = a + 1; b < cellFirst[c + 1]; b++)
			{
				size_t const la = (size_t)layerId[(size_t)a], lb = (size_t)layerId[(size_t)b];

				made->sharing += sheetOfLayer[la] == sheetOfLayer[lb] ? 1 : 0;
			}
		}
	}

	return true;
}

// ---- THE PLACES WITH THE WALLS' CUT (water_floor_walls.h says the rule; a count for the log: nothing reads it) ----

static_assert(kAvPxWallAlongEdge == kAvPxPlacesRoundingFromAbove, "a wall on an edge is told by the places' own rounding seen from above: one number for both");

// THE FORMS COUNTED (water_floor_walls.h rule 3): (a2) every wall face over the floor cuts; (a1) only one whose foot stands on it; and, to price (a2), the
// same as (a2) with only the faces whose foot hangs no more than kAvPxPlacesWallsPriceHang over the floor (the places (a2) makes ONLY from the higher ones
// are the difference: beams, lamps, furniture). The 100 mm is the measure's own line between "a foot a little off its floor" and "a face that hangs", not
// a rule of the field. And (a3): a footed face cuts as in (a1), and a HANGING face cuts when it closes more of the height than it leaves open under it: where it
// crosses the piece, its hang over the floor is LESS than its own height there (from its foot to its top: two lengths of the face itself, no figure). A wall
// 2.4 m tall floating 5 mm cuts; a lamp box 0.3 m tall 2.5 m up does not; a lintel 0.5 m tall 2 m up does not by itself (it keeps its doorway on the lines the
// footed walls cut, as in (a1)). Its "top" is the face's highest corner (water_floor_walls.h AvPxWallFoot says what that is and is not): a count's reading
// (a3), AS TORN: (1) THE STACK: along one line the faces that stand one on another (their heights meet within the unit: skirting, dado, trim, a wall on a
// kerb) are taken together; the stack hangs by its lowest foot and is as tall as from that foot to its highest top, and cuts when it hangs less than it is
// tall. (2) OVER WHICH FLOOR: a face counts for a piece only along the part of its line where no floor or ceiling face (any face that is not a wall, by the
// 1999 line, whichever way it looks) lies between the floor and its foot: the storey above stands on that, not on this floor, whether its floor has a ceiling
// face under it or not (a cave, a roof drawn from one side); under open sky any height counts. "Between" is: at or under the foot to the unit (the floor a wall
// stands on is at its foot) and over the piece's floor by more than the unit (the piece's own floor, and floors flush with it, are not between); a foot along a
// face's side is over that face. How many faces this drops against asking only the faces that look down is counted in the same pass. Both (a3) as first
// written and as torn are counted, so what the two changes do is seen
int const kAvPxPlacesWallsEvery = 0, kAvPxPlacesWallsFooted = 1, kAvPxPlacesWallsHangingLittle = 2, kAvPxPlacesWallsCloseMore = 3, kAvPxPlacesWallsCloseMoreStacked = 4;
double const kAvPxPlacesWallsPriceHang = 100.0;   // mm (the measure's, above)

// WHAT THE CUT GIVES, for one form
struct AvPxPlacesWalled
{
	long long wallFaces = 0, doorFaces = 0, wallsRefused = 0;   // the upright faces given (of them doors'), and those with no foot (water_floor_walls.h)
	long long piecesBefore = 0, piecesAfter = 0;               // the floors' pieces, and the parts after the walls' lines cut them
	long long feetInAll = 0, mostFeetOnAPiece = 0;              // THE WORK, COUNTED FIRST: the cutting feet over every piece, and the most over one
	long long work = 0;                                        // the parts the cuts may make at most: k feet on a piece, k x (k + 1) / 2 + 1, summed
	long long places = 0;
	int mostInACell = 0;
	long long cellsByPlaces[7] = {};                           // the cells holding 1, 2, 3, 4, 5 to 8, 9 to 16, more than 16 places
	long long placesInCellsOverEight = 0;
	long long edgesInCells = 0, edgesWithWall = 0, edgesWithDoor = 0;   // two places of one cell that meet along an edge (a pair counted once a cell); of them, with a wall on it; with a door
	long long hang[4] = {};                                    // the walls over a piece's floor by how far their foot hangs over it: at it (the unit), up to 10 mm, up to 100 mm, more
	long long facesByHang[4] = {};                             // the same, a WALL FACE each, by the least its foot hangs over any floor it stands over
	std::vector<std::array<double, 4> > hangingLittle;         // the faces whose foot hangs over a unit and no more than 100 mm: its foot's middle x, z, its height, how far it hangs (the first 20)
	long long partsOutOfRoom = 0;                              // parts a cut left with more corners than a piece holds (the last dropped: 0 is right)
	long long joinWork = 0;                                    // THE JOIN'S OWN WORK: the sum over cells of (parts in the cell) squared (every two parts are asked)
	long long hangingCut[3] = {};                              // (a3) the hanging faces that cut (a face each, by the least hang it cut at): up to 10 mm, up to 100 mm, more
	int busiestCell = -1;                                      // THE BUSIEST CELL (the first with the most places): the wall faces whose feet cut its floors, by the share of up
	long long busiestWallsByUp[4] = {};                        // they face (under 0.1, to 0.3, to the 1999 line's 0.458, the rest: facing down), and its places by area (under 1,000 mm2,
	long long busiestPlacesByArea[3] = {};                     // under 10,000, the rest)
	long long droppedFaces = 0, droppedOver = 0;               // ((a3) as torn: the faces that count over some piece with only the faces that look down asked between, and over
	                                                           // none with every floor and ceiling face asked; and the face-over-piece pairs so dropped)
};

// THE PLACES WITH THE WALLS' CUT. walls: the level's upright faces, a slot each as the faces are (the cells' lists name both: a slot with no corners is
// none); base: the count within rounding (its parts); form: kAvPxPlacesWalls... (above); between: the level's floor and ceiling faces (every face that is
// not a wall), a slot each as the faces are, and looksDown: which of them look down (both asked by (a3) as torn; none given: none). False, and nothing made,
// for lists that are not the map's or the faces', or a form that is none
inline bool AvPxPlaces_CountWithWalls(AvPxPlacesMap const &map, std::vector<AvPxPlacesFace> const &faces, std::vector<AvPxWallFace> const &walls, std::vector<std::vector<int> > const &nearFaces,
	AvPxPlacesMade const &base, int form, AvPxPlacesWalled *out, std::vector<AvPxPlacesFace> const *between = nullptr, std::vector<char> const *looksDown = nullptr)
{
	bool const stacked = form == kAvPxPlacesWallsCloseMoreStacked;
	bool const footedOnly = form == kAvPxPlacesWallsFooted || form == kAvPxPlacesWallsCloseMore || stacked;   // (the forms that block as (a1) does: on the lines their cutting faces cut)
	double const mostHang = footedOnly ? kAvPxWallOnTheFloor : (form == kAvPxPlacesWallsHangingLittle ? kAvPxPlacesWallsPriceHang : 1.0e300);

	if (form < kAvPxPlacesWallsEvery || form > kAvPxPlacesWallsCloseMoreStacked || (between && between->size() != faces.size()) || (looksDown && (!between || looksDown->size() != faces.size())))
	{
		return false;
	}

	if (!out || map.cellsX < 1 || map.cellsZ < 1 || map.cell < 1 || nearFaces.size() != (size_t)map.cellsX * (size_t)map.cellsZ || walls.size() != faces.size() || base.partOfFace.size() != faces.size())
	{
		return false;
	}

	*out = AvPxPlacesWalled();

	double const side = (double)map.cell, ox = (double)map.originX, oz = (double)map.originZ;

	// THE FEET, from the map's origin (a wall with no foot is counted and passed over)
	std::vector<AvPxWallFoot> feet(walls.size());
	std::vector<char> hasFoot(walls.size(), 0);
	std::vector<double> leastHang(walls.size(), 1.0e300);   // (each face's least hang over a floor it stands over; none: it stands over none)
	std::vector<double> hangCut(walls.size(), 1.0e300);     // ((a3) the least hang a hanging face cut at)
	std::vector<char> countsDown(walls.size(), 0), countsAll(walls.size(), 0);   // ((a3) as torn: a face counts over some piece, with only the faces that look down asked; with all)
	std::vector<double> upOf(walls.size(), 0.0);            // (the share of up each face faces: its plane's normal, Newell's, y down)

	for (size_t k = 0; k < walls.size(); k++)
	{
		AvPxWallFace const &w = walls[k];
		double nx = 0.0, ny = 0.0, nz = 0.0;

		for (int i = 0; i < w.corners && w.corners <= kAvPxWallCorners; i++)
		{
			int const j = (i + 1) % w.corners;

			nx += (w.y[i] - w.y[j]) * (w.z[i] + w.z[j]);
			ny += (w.z[i] - w.z[j]) * (w.x[i] + w.x[j]);
			nz += (w.x[i] - w.x[j]) * (w.y[i] + w.y[j]);
		}

		double const length = sqrt(nx * nx + ny * ny + nz * nz);

		upOf[k] = length > 0.0 ? fabs(ny) / length : 0.0;   // (which way it winds is not asked: a wall faces either way)
	}

	for (size_t k = 0; k < walls.size(); k++)
	{
		if (walls[k].corners == 0)
		{
			continue;
		}

		out->wallFaces++;
		out->doorFaces += walls[k].door ? 1 : 0;

		if (!AvPxWalls_FootOf(walls[k], &feet[k]))
		{
			out->wallsRefused++;
			continue;
		}

		feet[k].x0 -= ox; feet[k].z0 -= oz;
		feet[k].x1 -= ox; feet[k].z1 -= oz;
		hasFoot[k] = 1;
	}

	struct Sub
	{
		int face, piece;             // its face, and the piece of the cell it was cut from
		AvPxWallPiece poly;
	};

	std::vector<int> here, wallsHere, betweenHere;
	std::vector<AvPxWallPiece> cutNow, cutNext;
	std::vector<Sub> subs;
	std::vector<std::vector<AvPxWallFoot> > blockOf, linesOf;   // per piece of the cell: the feet that block its joins, and the feet that cut it or would were they not on its side
	std::vector<std::vector<int> > cutFacesOf;                // (and which faces those are)

	for (size_t c = 0; c < nearFaces.size(); c++)
	{
		double const x0 = (double)(c % (size_t)map.cellsX) * side, z0 = (double)(c / (size_t)map.cellsX) * side, x1 = x0 + side, z1 = z0 + side;

		here.clear();
		wallsHere.clear();
		betweenHere.clear();

		for (int k : nearFaces[c])
		{
			if (k >= 0 && (size_t)k < faces.size())
			{
				if (between && (*between)[(size_t)k].corners >= 3 && (*between)[(size_t)k].corners <= kAvPxPlacesCorners)
				{
					betweenHere.push_back(k);
				}

				if (base.partOfFace[(size_t)k] >= 0)
				{
					here.push_back(k);
				}

				if (hasFoot[(size_t)k])
				{
					wallsHere.push_back(k);
				}
			}
		}

		std::sort(here.begin(), here.end());
		here.erase(std::unique(here.begin(), here.end()), here.end());
		std::sort(wallsHere.begin(), wallsHere.end());
		wallsHere.erase(std::unique(wallsHere.begin(), wallsHere.end()), wallsHere.end());

		subs.clear();
		blockOf.clear();
		linesOf.clear();
		cutFacesOf.clear();

		// EACH PIECE OF THE CELL: which feet cross it, which of them cut it (the form), and its parts after the cuts
		for (int f : here)
		{
			double x[kAvPxPlacesCorners], z[kAvPxPlacesCorners];
			AvPxPlacesPoly cut;

			for (int k = 0; k < faces[(size_t)f].corners; k++)
			{
				x[k] = faces[(size_t)f].x[k] - ox;
				z[k] = faces[(size_t)f].z[k] - oz;
			}

			if (!(AvPxPlaces_CutToSquare(x, z, faces[(size_t)f].corners, x0, z0, x1, z1, &cut) > 0.0))
			{
				continue;
			}

			AvPxWallPiece piece;

			piece.n = cut.n;

			for (int k = 0; k < cut.n; k++)
			{
				piece.x[k] = cut.x[k];
				piece.z[k] = cut.z[k];
			}

			int const pieceAt = (int)blockOf.size();
			std::vector<AvPxWallFoot> cutting, over, alongSide;   // (the feet that cut the piece; every foot over it; the feet on its sides that would cut it were they across)
			std::vector<int> cuttingFaces;

			// ((a3) as torn: the faces over the piece that count for it, each with its parts, its hang, its foot's height and its top)
			struct Candidate
			{
				int face;
				bool across;
				std::vector<AvPxWallFoot> parts;
				double hangs, foot, top;
			};

			std::vector<Candidate> candidates;

			for (int w : wallsHere)
			{
				AvPxWallFoot const &foot = feet[(size_t)w];
				double ax, az, bx, bz;

				AvPxWallAt const at = AvPxWalls_FootAt(foot, piece, &ax, &az, &bx, &bz);

				if (at == kAvPxWallNotThere)
				{
					continue;
				}

				bool const across = at == kAvPxWallAcross;   // (on a side: it blocks along that side and cuts nothing)

				// the floor's height at the two ends of the foot's stretch over it, the wall's top over it, and how far its foot hangs there (the least of the two)
				double const floorA = AvPxPlaces_HeightAt(faces[(size_t)f], ax + ox, az + oz), floorB = AvPxPlaces_HeightAt(faces[(size_t)f], bx + ox, bz + oz);
				bool const topOver = foot.top < floorA || foot.top < floorB;
				double const hangs = std::min(AvPxWalls_Hangs(foot, ax, az, floorA), AvPxWalls_Hangs(foot, bx, bz, floorB));

				if (!topOver)
				{
					continue;   // (a wall under the floor stands on nothing of it)
				}

				out->hang[hangs <= kAvPxWallOnTheFloor ? 0 : (hangs <= 10.0 ? 1 : (hangs <= 100.0 ? 2 : 3))]++;
				leastHang[(size_t)w] = std::min(leastHang[(size_t)w], hangs);

				if (stacked)
				{
					// OVER WHICH FLOOR: the parts of the foot's stretch over this piece (a to b) where no floor or ceiling face lies between the floor and the foot (at or
					// under the foot to the unit, over the floor by more than the unit). Along the stretch the floor, the foot and each face are planes, so each "lies
					// between" is two straight lines in the stretch's place: its part is exact. Asked twice: with every such face, which counts, and with only the faces
					// that look down, to count what asking every face drops
					double const span = sqrt((bx - ax) * (bx - ax) + (bz - az) * (bz - az));
					auto const countingParts = [&](bool downOnly)
					{
						std::vector<std::pair<double, double> > covered;

						for (int g : betweenHere)
						{
							AvPxPlacesFace const &face = (*between)[(size_t)g];
							AvPxWallPiece shape;
							AvPxWallFoot along;
							double cx0, cz0, cx1, cz1;

							if (downOnly && !(looksDown && (*looksDown)[(size_t)g]))
							{
								continue;
							}

							shape.n = face.corners;

							for (int i = 0; i < face.corners; i++)
							{
								shape.x[i] = face.x[i] - ox;
								shape.z[i] = face.z[i] - oz;
							}

							along.x0 = ax; along.z0 = az; along.x1 = bx; along.z1 = bz;

							if (!(span > 0.0) || AvPxWalls_FootAt(along, shape, &cx0, &cz0, &cx1, &cz1) == kAvPxWallNotThere)
							{
								continue;
							}

							double const t0 = ((cx0 - ax) * (bx - ax) + (cz0 - az) * (bz - az)) / (span * span), t1 = ((cx1 - ax) * (bx - ax) + (cz1 - az) * (bz - az)) / (span * span);
							double lo = std::min(t0, t1), hi = std::max(t0, t1);

							// where the face is at or under the foot and over the floor (y grows down), each to the unit: both differences over 0, each straight in t
							for (int test = 0; test < 2 && hi > lo; test++)
							{
								double value[2];

								for (int e = 0; e < 2; e++)
								{
									double const t = e == 0 ? lo : hi, x = ax + t * (bx - ax), z = az + t * (bz - az);
									double const faceY = AvPxPlaces_HeightAt(face, x + ox, z + oz), floorY = floorA + t * (floorB - floorA), footY = AvPxWalls_FootHeightAt(foot, x, z);

									value[e] = test == 0 ? faceY - footY + kAvPxWallOnTheFloor : floorY - faceY - kAvPxWallOnTheFloor;
								}

								if (!(value[0] > 0.0) && !(value[1] > 0.0))
								{
									hi = lo;
								}
								else if (!(value[0] > 0.0) || !(value[1] > 0.0))
								{
									double const cross = lo + (hi - lo) * value[0] / (value[0] - value[1]);

									lo = value[0] > 0.0 ? lo : cross;
									hi = value[0] > 0.0 ? cross : hi;
								}
							}

							if (hi > lo)
							{
								covered.push_back(std::make_pair(lo, hi));
							}
						}

						// the parts that count: the stretch less what a ceiling covers, each over the unit long, as feet of their own (the same line, the same heights)
						std::sort(covered.begin(), covered.end());

						std::vector<AvPxWallFoot> parts;
						double reached = 0.0;

						for (size_t i = 0; i <= covered.size(); i++)
						{
							double const until = i < covered.size() ? covered[i].first : 1.0;

							if ((until - reached) * span > 1.0)
							{
								AvPxWallFoot part = foot;
								double const px0 = ax + reached * (bx - ax), pz0 = az + reached * (bz - az), px1 = ax + until * (bx - ax), pz1 = az + until * (bz - az);

								part.x0 = px0; part.z0 = pz0; part.y0 = AvPxWalls_FootHeightAt(foot, px0, pz0);
								part.x1 = px1; part.z1 = pz1; part.y1 = AvPxWalls_FootHeightAt(foot, px1, pz1);
								parts.push_back(part);
							}

							reached = i < covered.size() ? std::max(reached, covered[i].second) : reached;
						}

						return parts;
					};

					std::vector<AvPxWallFoot> const parts = countingParts(false);
					bool const downCounts = looksDown && !countingParts(true).empty();

					out->droppedOver += downCounts && parts.empty() ? 1 : 0;
					countsDown[(size_t)w] = countsDown[(size_t)w] || downCounts;
					countsAll[(size_t)w] = countsAll[(size_t)w] || !parts.empty();

					if (!parts.empty())
					{
						double const footHere = AvPxWalls_FootHeightAt(foot, 0.5 * (ax + bx), 0.5 * (az + bz));

						over.insert(over.end(), parts.begin(), parts.end());
						candidates.push_back(Candidate{ w, across, parts, hangs, footHere, foot.top });
					}

					continue;   // (cut or not as a stack, once every face over the piece is known: below)
				}

				over.push_back(foot);

				// ((a3): a hanging face that closes more of the height than it leaves open: its hang under its own height from its foot to its top, there)
				double const tall = std::min(AvPxWalls_FootHeightAt(foot, ax, az), AvPxWalls_FootHeightAt(foot, bx, bz)) - foot.top;
				bool const closesMore = form == kAvPxPlacesWallsCloseMore && hangs > kAvPxWallOnTheFloor && hangs < tall;

				if ((hangs <= mostHang || closesMore) && !across)
				{
					alongSide.push_back(foot);
				}
				else if (hangs <= mostHang || closesMore)
				{
					cutting.push_back(foot);
					cuttingFaces.push_back(w);
					hangCut[(size_t)w] = closesMore ? std::min(hangCut[(size_t)w], hangs) : hangCut[(size_t)w];
				}
			}

			// THE STACKS ((a3) as torn): faces on one line seen from above (within the root of 2 over more than the unit) whose heights meet within the unit stand one
			// on another; a stack hangs by its lowest foot and is as tall as from it to its highest top; it cuts when it stands on the floor or hangs less than it is tall
			if (stacked && !candidates.empty())
			{
				AvPxPlacesSets stacks(candidates.size());

				for (size_t i = 0; i < candidates.size(); i++)
				{
					for (size_t j = i + 1; j < candidates.size(); j++)
					{
						AvPxWallFoot const &p = feet[(size_t)candidates[i].face], &q = feet[(size_t)candidates[j].face];
						AvPxPlacesBeside const s = AvPxPlaces_Beside(p.x0, p.y0, p.z0, p.x1, p.y1, p.z1, q.x0, q.y0, q.z0, q.x1, q.y1, q.z1);
						bool const oneLine = s.length > 1.0 && s.apartLow <= kAvPxWallAlongEdge && s.apartHigh <= kAvPxWallAlongEdge;
						bool const meet = candidates[i].top <= candidates[j].foot + kAvPxWallOnTheFloor && candidates[j].top <= candidates[i].foot + kAvPxWallOnTheFloor;

						if (oneLine && meet)
						{
							stacks.Join((int)i, (int)j);
						}
					}
				}

				std::vector<double> hangOf(candidates.size(), 1.0e300), lowestFoot(candidates.size(), -1.0e300), highestTop(candidates.size(), 1.0e300);

				for (size_t i = 0; i < candidates.size(); i++)
				{
					size_t const s = (size_t)stacks.Top((int)i);

					hangOf[s] = std::min(hangOf[s], candidates[i].hangs);
					lowestFoot[s] = std::max(lowestFoot[s], candidates[i].foot);
					highestTop[s] = std::min(highestTop[s], candidates[i].top);
				}

				for (size_t i = 0; i < candidates.size(); i++)
				{
					size_t const s = (size_t)stacks.Top((int)i);
					bool const closes = AvPxWalls_StackCuts(hangOf[s], lowestFoot[s] - highestTop[s]) && hangOf[s] > kAvPxWallOnTheFloor, footed = hangOf[s] <= kAvPxWallOnTheFloor;

					if ((footed || closes) && !candidates[i].across)
					{
						alongSide.insert(alongSide.end(), candidates[i].parts.begin(), candidates[i].parts.end());
					}
					else if (footed || closes)
					{
						cutting.insert(cutting.end(), candidates[i].parts.begin(), candidates[i].parts.end());
						cuttingFaces.push_back(candidates[i].face);
						hangCut[(size_t)candidates[i].face] = closes ? std::min(hangCut[(size_t)candidates[i].face], hangOf[s]) : hangCut[(size_t)candidates[i].face];
					}
				}
			}

			long long const k = (long long)cutting.size();

			out->piecesBefore++;
			out->feetInAll += k;
			out->mostFeetOnAPiece = std::max(out->mostFeetOnAPiece, k);
			out->work += k * (k + 1) / 2 + 1;

			// THE CUTS, each foot's whole line through every part made so far
			cutNow.assign(1, piece);

			for (AvPxWallFoot const &foot : cutting)
			{
				cutNext.clear();

				for (AvPxWallPiece const &part : cutNow)
				{
					AvPxWallPiece left, right;

					bool ranOut = false;

					if (AvPxWalls_CutByLine(part, foot.x0, foot.z0, foot.x1, foot.z1, &left, &right, &ranOut))
					{
						cutNext.push_back(left);
						cutNext.push_back(right);
						out->partsOutOfRoom += ranOut ? 1 : 0;
					}
					else
					{
						cutNext.push_back(part);
					}
				}

				cutNow.swap(cutNext);
			}

			for (AvPxWallPiece const &part : cutNow)
			{
				subs.push_back(Sub{ f, pieceAt, part });
			}

			out->piecesAfter += (long long)cutNow.size();

			// what blocks this piece's joins: (a2) the feet that cut it and those on its sides that would; (a1) every foot over it, asked only on the lines its
			// footed feet cut or stand along
			std::vector<AvPxWallFoot> lines = cutting;

			lines.insert(lines.end(), alongSide.begin(), alongSide.end());
			blockOf.push_back(footedOnly ? over : lines);
			linesOf.push_back(lines);
			cutFacesOf.push_back(cuttingFaces);
		}

		// THE JOINS: two parts of one part (the base's) whose edges lie on one line within rounding, open over more than the unit where no wall stands
		AvPxPlacesSets sets(subs.size());

		out->joinWork += (long long)subs.size() * (long long)subs.size();

		auto const height = [&](Sub const &s, double x, double z) { return AvPxPlaces_HeightAt(faces[(size_t)s.face], x + ox, z + oz); };
		auto const onACutLine = [&](std::vector<AvPxWallFoot> const &cutting, double ax, double az, double bx, double bz)
		{
			for (AvPxWallFoot const &foot : cutting)
			{
				double const fx = foot.x1 - foot.x0, fz = foot.z1 - foot.z0, flen = sqrt(fx * fx + fz * fz);

				if (flen > 0.0 && fabs((ax - foot.x0) * fz - (az - foot.z0) * fx) / flen <= kAvPxWallAlongEdge && fabs((bx - foot.x0) * fz - (bz - foot.z0) * fx) / flen <= kAvPxWallAlongEdge)
				{
					return true;
				}
			}

			return false;
		};
		// the open length of the stretch two parts share along the first's edge (ax, az)-(bx, bz), and how many walls (and doors) stand on it
		auto const shared = [&](Sub const &p, Sub const &q, double ax, double az, double bx, double bz, double cx, double cz, double dx, double dz, double *open, int *standing, int *doors)
		{
			double const length = sqrt((bx - ax) * (bx - ax) + (bz - az) * (bz - az));
			double const ux = (bx - ax) / length, uz = (bz - az) / length;
			double const t0 = (cx - ax) * ux + (cz - az) * uz, t1 = (dx - ax) * ux + (dz - az) * uz;
			double const s0 = std::max(0.0, std::min(t0, t1)), s1 = std::min(length, std::max(t0, t1));
			std::vector<AvPxWallFoot> blockers;

			// (a1: only on a line a footed foot of either piece cuts; a2: the cutting feet of either)
			for (int which = 0; which < 2; which++)
			{
				Sub const &s = which == 0 ? p : q;

				if (!footedOnly || onACutLine(linesOf[(size_t)s.piece], ax + s0 * ux, az + s0 * uz, ax + s1 * ux, az + s1 * uz))
				{
					blockers.insert(blockers.end(), blockOf[(size_t)s.piece].begin(), blockOf[(size_t)s.piece].end());
				}
			}

			*open = AvPxWalls_OpenAlong(ax, az, bx, bz, s0, s1, blockers, standing, doors);
			return s1 - s0;
		};

		struct Meeting
		{
			int a, b, wall, door;
		};

		std::vector<Meeting> meetings;

		for (size_t i = 0; i < subs.size(); i++)
		{
			for (size_t j = i + 1; j < subs.size(); j++)
			{
				Sub const &p = subs[i], &q = subs[j];
				bool const samePart = base.partOfFace[(size_t)p.face] == base.partOfFace[(size_t)q.face];

				for (int e = 0; e < p.poly.n; e++)
				{
					int const e1 = (e + 1) % p.poly.n;

					for (int g = 0; g < q.poly.n; g++)
					{
						int const g1 = (g + 1) % q.poly.n;
						double const a[6] = { p.poly.x[e], height(p, p.poly.x[e], p.poly.z[e]), p.poly.z[e], p.poly.x[e1], height(p, p.poly.x[e1], p.poly.z[e1]), p.poly.z[e1] };
						double const b[6] = { q.poly.x[g], height(q, q.poly.x[g], q.poly.z[g]), q.poly.z[g], q.poly.x[g1], height(q, q.poly.x[g1], q.poly.z[g1]), q.poly.z[g1] };

						if (!AvPxPlaces_OneLineWithinRounding(a, b, side))
						{
							continue;
						}

						double open = 0.0;
						int standing = 0, doors = 0;

						shared(p, q, a[0], a[2], a[3], a[5], b[0], b[2], b[3], b[5], &open, &standing, &doors);

						if (samePart && open > 1.0)
						{
							sets.Join((int)i, (int)j);
						}
						else
						{
							meetings.push_back(Meeting{ (int)i, (int)j, standing > 0 ? 1 : 0, doors > 0 ? 1 : 0 });
						}
					}
				}
			}
		}

		// THE PLACES OF THE CELL, and the edges between two of them (a pair once)
		std::vector<int> tops;

		for (size_t i = 0; i < subs.size(); i++)
		{
			tops.push_back(sets.Top((int)i));
		}

		std::vector<int> distinct = tops;

		std::sort(distinct.begin(), distinct.end());
		distinct.erase(std::unique(distinct.begin(), distinct.end()), distinct.end());

		int const inCell = (int)distinct.size();

		// (the busiest cell so far: its cutting faces by the share of up, and its places by area)
		if (inCell > out->mostInACell)
		{
			std::vector<int> faced;

			for (std::vector<int> const &list : cutFacesOf)
			{
				faced.insert(faced.end(), list.begin(), list.end());
			}

			std::sort(faced.begin(), faced.end());
			faced.erase(std::unique(faced.begin(), faced.end()), faced.end());
			out->busiestCell = (int)c;

			for (int b = 0; b < 4; b++) { out->busiestWallsByUp[b] = 0; }
			for (int b = 0; b < 3; b++) { out->busiestPlacesByArea[b] = 0; }

			for (int w : faced)
			{
				double const up = upOf[(size_t)w];

				out->busiestWallsByUp[up < 0.1 ? 0 : (up <= 0.3 ? 1 : (up <= 30000.0 / 65536.0 ? 2 : 3))]++;
			}

			for (int top : distinct)
			{
				double area = 0.0;

				for (size_t i = 0; i < subs.size(); i++)
				{
					if (tops[i] == top)
					{
						AvPxWallPiece const &q = subs[i].poly;
						double twice = 0.0;

						for (int k = 1; k + 1 < q.n; k++)
						{
							twice += (q.x[k] - q.x[0]) * (q.z[k + 1] - q.z[0]) - (q.x[k + 1] - q.x[0]) * (q.z[k] - q.z[0]);
						}

						area += fabs(twice) * 0.5;
					}
				}

				out->busiestPlacesByArea[area < 1000.0 ? 0 : (area < 10000.0 ? 1 : 2)]++;
			}
		}

		out->places += inCell;
		out->mostInACell = std::max(out->mostInACell, inCell);
		out->cellsByPlaces[inCell <= 0 ? 0 : (inCell <= 4 ? inCell - 1 : (inCell <= 8 ? 4 : (inCell <= 16 ? 5 : 6)))] += inCell > 0 ? 1 : 0;
		out->placesInCellsOverEight += inCell > 8 ? inCell : 0;

		std::vector<std::pair<int, int> > pairs;
		std::vector<std::pair<int, int> > marks;   // per pair: a wall on some of it, a door on some of it

		for (Meeting const &m : meetings)
		{
			int const ta = sets.Top(m.a), tb = sets.Top(m.b);

			if (ta == tb)
			{
				continue;
			}

			std::pair<int, int> const key(std::min(ta, tb), std::max(ta, tb));
			size_t at = 0;

			while (at < pairs.size() && pairs[at] != key)
			{
				at++;
			}

			if (at == pairs.size())
			{
				pairs.push_back(key);
				marks.push_back(std::make_pair(0, 0));
			}

			marks[at].first |= m.wall;
			marks[at].second |= m.door;
		}

		out->edgesInCells += (long long)pairs.size();

		for (std::pair<int, int> const &m : marks)
		{
			out->edgesWithWall += m.first;
			out->edgesWithDoor += m.second;
		}
	}

	// THE FACES BY HOW FAR THEY HANG (each by the least over any floor it stands over), and those a little off their floor named; and the hanging faces (a3) cut
	for (size_t k = 0; k < walls.size(); k++)
	{
		out->droppedFaces += countsDown[k] && !countsAll[k] ? 1 : 0;

		if (hasFoot[k] && hangCut[k] < 1.0e299)
		{
			out->hangingCut[hangCut[k] <= 10.0 ? 0 : (hangCut[k] <= 100.0 ? 1 : 2)]++;
		}

		double const h = leastHang[k];

		if (!hasFoot[k] || !(h < 1.0e299))
		{
			continue;
		}

		out->facesByHang[h <= kAvPxWallOnTheFloor ? 0 : (h <= 10.0 ? 1 : (h <= 100.0 ? 2 : 3))]++;

		if (h > kAvPxWallOnTheFloor && h <= kAvPxPlacesWallsPriceHang && out->hangingLittle.size() < 20u)
		{
			AvPxWallFoot const &f = feet[k];

			out->hangingLittle.push_back({ 0.5 * (f.x0 + f.x1) + ox, 0.5 * (f.z0 + f.z1) + oz, 0.5 * (f.y0 + f.y1), h });
		}
	}

	return true;
}

// ---- THE UNIT CHECK: does telling "the same line seen from above" exactly miss joins by a unit? (a measure for the log; no rule reads it) ----

// THE NEAREST EDGES OF TWO SETS OF FACES seen from above: of every edge of the first set against every edge of the second, the two that lie along one
// another nearest (the larger of their two ends' distances the least), along one another over more than the unit (1 mm: two edges that only touch at a
// corner lie along nothing). *aFace, *aEdge, *bFace, *bEdge: which; false when no two lie along one another
inline bool AvPxPlaces_NearestEdges(std::vector<AvPxPlacesFace> const &faces, std::vector<int> const &setA, std::vector<int> const &setB, int *aFace, int *aEdge, int *bFace, int *bEdge, AvPxPlacesBeside *beside)
{
	bool found = false;

	for (int fa : setA)
	{
		for (int fb : setB)
		{
			if (fa < 0 || fb < 0 || (size_t)fa >= faces.size() || (size_t)fb >= faces.size())
			{
				continue;
			}

			AvPxPlacesFace const &a = faces[(size_t)fa], &b = faces[(size_t)fb];

			for (int i = 0; i < a.corners && a.corners <= kAvPxPlacesCorners; i++)
			{
				int const i1 = (i + 1) % a.corners;

				for (int j = 0; j < b.corners && b.corners <= kAvPxPlacesCorners; j++)
				{
					int const j1 = (j + 1) % b.corners;
					AvPxPlacesBeside const s = AvPxPlaces_Beside(a.x[i], a.y[i], a.z[i], a.x[i1], a.y[i1], a.z[i1], b.x[j], b.y[j], b.z[j], b.x[j1], b.y[j1], b.z[j1]);

					if (s.length > 1.0 && (!found || std::max(s.apartLow, s.apartHigh) < std::max(beside->apartLow, beside->apartHigh)))
					{
						found = true;
						*beside = s;
						*aFace = fa;
						*aEdge = i;
						*bFace = fb;
						*bEdge = j;
					}
				}
			}
		}
	}

	return found;
}

// THE NEAR MISSES OF THE EXACT LINE: the pairs of edges of DIFFERENT parts (made->partOfFace) that lie along one another seen from above over more than the unit
// (1 mm), on lines that are NOT one when told exactly, with their two lines no more than 1, 2 and 10 mm apart at both ends of the stretch, and a step of a cell at
// most there (map.cell). Each pair is counted once, in the cell that holds its stretch's middle. A measure for the log: what exactness loses; no rule reads it
struct AvPxPlacesNearMisses
{
	long long withinOne = 0, withinTwo = 0, withinTen = 0;
};

inline bool AvPxPlaces_CountNearMisses(AvPxPlacesMap const &map, std::vector<AvPxPlacesFace> const &faces, std::vector<std::vector<int> > const &nearFaces, AvPxPlacesMade const &made, AvPxPlacesNearMisses *out)
{
	if (!out || map.cellsX < 1 || map.cellsZ < 1 || map.cell < 1 || nearFaces.size() != (size_t)map.cellsX * (size_t)map.cellsZ || made.partOfFace.size() != faces.size())
	{
		return false;
	}

	*out = AvPxPlacesNearMisses();

	double const side = (double)map.cell;
	std::vector<int> here;

	struct Edge
	{
		int face, part;
		double x0, y0, z0, x1, y1, z1;
		AvPxPlacesEdge exact;
	};

	std::vector<Edge> edges;

	for (size_t c = 0; c < nearFaces.size(); c++)
	{
		double const x0 = (double)(c % (size_t)map.cellsX) * side, z0 = (double)(c / (size_t)map.cellsX) * side, x1 = x0 + side, z1 = z0 + side;

		here.clear();

		for (int k : nearFaces[c])
		{
			if (k >= 0 && (size_t)k < faces.size() && made.partOfFace[(size_t)k] >= 0)
			{
				here.push_back(k);
			}
		}

		std::sort(here.begin(), here.end());
		here.erase(std::unique(here.begin(), here.end()), here.end());
		edges.clear();

		// the cell's edges, each as much of it as lies in the square
		for (int f : here)
		{
			AvPxPlacesFace const &face = faces[(size_t)f];

			for (int i = 0; i < face.corners; i++)
			{
				int const j = (i + 1) % face.corners;
				long long const px = (long long)(face.x[i] - (double)map.originX), pz = (long long)(face.z[i] - (double)map.originZ), qx = (long long)(face.x[j] - (double)map.originX), qz = (long long)(face.z[j] - (double)map.originZ);
				Edge e;
				double u0 = 0.0, u1 = 1.0;

				e.face = f;
				e.part = made.partOfFace[(size_t)f];
				e.exact = AvPxPlaces_EdgeOf(f, px, (long long)face.y[i], pz, qx, (long long)face.y[j], qz);

				if (!e.exact.fromAbove || !AvPxPlaces_EdgeInSquare(e.exact, x0, z0, x1, z1, &u0, &u1))
				{
					continue;
				}

				e.x0 = e.exact.px + u0 * (e.exact.qx - e.exact.px); e.y0 = e.exact.py + u0 * (e.exact.qy - e.exact.py); e.z0 = e.exact.pz + u0 * (e.exact.qz - e.exact.pz);
				e.x1 = e.exact.px + u1 * (e.exact.qx - e.exact.px); e.y1 = e.exact.py + u1 * (e.exact.qy - e.exact.py); e.z1 = e.exact.pz + u1 * (e.exact.qz - e.exact.pz);
				edges.push_back(e);
			}
		}

		for (size_t a = 0; a < edges.size(); a++)
		{
			for (size_t b = a + 1; b < edges.size(); b++)
			{
				Edge const &p = edges[a], &q = edges[b];

				if (p.part == q.part || (p.exact.d2[0] == q.exact.d2[0] && p.exact.d2[1] == q.exact.d2[1] && p.exact.m2 == q.exact.m2))
				{
					continue;   // (one part already, or one line told exactly: rule (ii) asked them itself)
				}

				AvPxPlacesBeside const s = AvPxPlaces_Beside(p.x0, p.y0, p.z0, p.x1, p.y1, p.z1, q.x0, q.y0, q.z0, q.x1, q.y1, q.z1);
				double const apart = std::max(s.apartLow, s.apartHigh);

				if (!(s.length > 1.0) || !(s.step <= side) || !(apart <= 10.0) || s.midX < x0 || s.midX >= x1 || s.midZ < z0 || s.midZ >= z1)
				{
					continue;
				}

				out->withinTen++;
				out->withinTwo += apart <= 2.0 ? 1 : 0;
				out->withinOne += apart <= 1.0 ? 1 : 0;
			}
		}
	}

	return true;
}

// ---- THE FIELD, FOR REAL (step A's second piece): what the maker keeps, for the rule of neighbours (water_pairs.h) and for the drawing ----
//
// The count above says how many places there would be. The maker that fills these KEEPS them: every place with its parts, every edge between two places
// of one cell with what stands on it, what stands on the cells' sides, and the stretches along which two parts of one place were joined. The rules are the
// count's chosen ones: the join is one line within rounding (rule (i) or (ii)); a wall's foot cuts the floor it stands on ((a3) as torn: a footed face cuts,
// and a hanging stack of faces cuts where it closes more of the height than it leaves open under it, over a floor with no floor or ceiling face between);
// a wall ON a part's side cuts nothing and still blocks. All positions are from the map's origin (x, z in mm), heights in mm with y growing down.

// A PART: one convex piece of one floor face in one cell after the walls' cut, seen from above, and its face's plane: its height at (x, z) is
// planeY + planeX * x + planeZ * z (every height of a part is asked of its plane)
struct AvPxFieldPart
{
	int32_t place = -1;    // the place it belongs to
	int32_t face = -1;     // the floor face it lies on (its number in the faces given)
	AvPxWallPiece poly;
	double planeY = 0.0, planeX = 0.0, planeZ = 0.0;
};

// A PLACE: its cell, its area there (mm2), its ground (its parts' mean height by area), and its parts: parts[firstPart .. firstPart + partCount)
struct AvPxFieldPlace
{
	int cell = -1;
	double area = 0.0, ground = 0.0;
	int32_t firstPart = 0, partCount = 0;
};

// WHAT STANDS ON AN EDGE: from and to along it in mm from its first end, its top and its foot (y down: the top is the smaller number), and the door it is
// a face of (-1: a wall; else the door's face's number in the walls given, so each door face is its own door)
struct AvPxFieldStands
{
	float from = 0.0f, to = 0.0f;
	double top = 0.0, foot = 0.0;
	int32_t door = -1;
};

// AN EDGE BETWEEN TWO PLACES OF ONE CELL: where a part of each lies along one line within rounding over more than the unit and the two were not made one
// place (something stands there, or they are not one ground: a step of more than a cell, a ledge over a floor at its wall's foot). Its two ends, each
// place's floor height at them, and what stands on it. a < b; each stretch they share is its own edge
struct AvPxFieldBetween
{
	int32_t a = -1, b = -1;
	double x0 = 0.0, z0 = 0.0, x1 = 0.0, z1 = 0.0;
	double aFrom = 0.0, aTo = 0.0, bFrom = 0.0, bTo = 0.0;
	std::vector<AvPxFieldStands> on;
};

// WHAT STANDS ON A SIDE OF A PART: a foot ON one of a part's sides (within rounding), whatever that side is: on the cell's square (a wall between two
// cells), along a floor's end inside the cell (a parapet on a ledge's brink), or along a cut. Edge k is the part's side from corner k to corner k + 1;
// from and to in mm along it from corner k; the top the one that stands for certain over that stretch, the foot the higher of its two ends there. A
// foot on two sides of one part (at a corner) is two entries
struct AvPxFieldOnEdge
{
	int32_t part = -1;
	int edge = 0;
	float from = 0.0f, to = 0.0f;
	double top = 0.0, foot = 0.0;
	int32_t door = -1;
	int32_t face = -1;   // the wall face it is (its number in the walls given)
};

// A JOIN KEPT: two parts of one place joined along a stretch (for the drawing: where two floors meet, so its maker has nothing to search for)
struct AvPxFieldJoin
{
	int32_t partA = -1, partB = -1;
	double x0 = 0.0, z0 = 0.0, x1 = 0.0, z1 = 0.0;
};

// WHAT THE MAKER KEEPS, with its counts
struct AvPxFieldMade
{
	std::vector<AvPxFieldPlace> places;     // in the order of their cells, and in a cell in the order the maker finds them
	std::vector<AvPxFieldPart> parts;       // in the order of their places
	std::vector<AvPxFieldBetween> between;
	std::vector<AvPxFieldOnEdge> onEdges;   // in the order of their parts
	std::vector<AvPxFieldJoin> joins;
	long long facesRefused = 0, wallsRefused = 0, nearRefused = 0;   // floor faces, wall faces and names in the cells' lists refused at the door (Tao 3)
	long long partsOutOfRoom = 0;            // parts a cut left with more corners than a piece holds (0 is right)
	long long hangingFacesCut = 0;           // hanging faces (no foot at the floor) that cut by the floating-wall rule
	long long work = 0;                      // THE WORK COUNTED FIRST: the cut's and the join's steps at most
	long long workDone = 0;                  // the steps then taken (never more than the work counted)
	bool refusedForWork = false;             // the work counted passed the budget given: nothing was made
};
// ---- THE PLACES' MAKER: the places with the walls' cut ((a3) as torn), KEPT in the structs above ----
//
// THE STEPS. 1. The parts within rounding (AvPxPlaces_Make, rules (i) and (ii) and one line within rounding). 2. Each part's piece in each cell, and the wall
// faces over it, by (a3) AS TORN: a face counts for the piece along the part of its foot where no floor or ceiling face lies between the floor and the foot
// (at or under the foot to the unit, over the floor by more than the unit; a foot along a face's side is over it); faces one on another along one line are
// one stack; a stack cuts by THE FLOATING-WALL RULE (water_floor_walls.h AvPxWalls_StackCuts). A foot ACROSS the piece cuts it by its whole line; one ON A SIDE
// of it cuts nothing and still blocks along that side. 3. The parts the cut makes join again where two of one part lie along one line within rounding over
// more than the unit with no blocker standing over the whole of it (the blockers: every foot over either part, asked only on a line a cutting or on-side foot
// of either stands along). 4. What is kept: the places cell by cell, their parts, the edges between two places of one cell with every foot over either part
// that stands on them (hanging ones too: the top of an opening), what stands on every side of every part, and the joins.
//
// THE WORK IS COUNTED BEFORE ANY CUT, in steps, and held to the budget the caller gives (the loader's one bound of work): past it NOTHING is made (false,
// refusedForWork, the work said). The cut of a piece by k feet asks at most 1 + (k - 1) k (k + 1) / 6 + k parts in turn (the i-th foot meets at most
// i (i + 1) / 2 + 1 parts: the most k lines make of a convex piece); the join asks every two edges of a cell's parts, at most E x E for E the sum over the
// cell's pieces of (k x (k + 1) / 2 + 1) parts of at most (corners + k) edges. workDone counts the steps taken: never more. The finding of which feet are over
// which piece is bounded by the cells' lists (water_map_near.h), as the places' maker is, and is not in the work.
//
// A LEVEL IS OUTSIDE INPUT (Tao 3): a floor face refused by the places' maker, a wall face with no foot, a floor or ceiling face with a corner that is no number
// or too few or too many corners: each refused alone and counted (a floor face refused once); a name in a cell's list that names no slot is counted by the
// places' maker. The counts held as 32 bits (a place's and a part's number) are never passed: the work bounds the parts, and a level whose parts could pass
// INT32_MAX makes nothing.

// THE STEPS THE CUT OF A PIECE BY k FEET MAY TAKE (above), and the parts it may make
inline double AvPxPlaces_CutSteps(double k)
{
	return 1.0 + (k - 1.0) * k * (k + 1.0) / 6.0 + k;
}

inline double AvPxPlaces_CutParts(double k)
{
	return k * (k + 1.0) / 2.0 + 1.0;
}

// THE PLANE OF A FLOOR FACE from the map's origin: its height at (x, z) is planeY + planeX x + planeZ z, as AvPxPlaces_HeightAt works it (Newell's normal
// through the corners' middle); a face seen edge on (none is asked: the places' maker refuses a face of no area seen from above) is level at its middle
inline void AvPxPlaces_PlaneOf(AvPxPlacesFace const &f, double ox, double oz, double *planeY, double *planeX, double *planeZ)
{
	double nx = 0.0, ny = 0.0, nz = 0.0, cx = 0.0, cy = 0.0, cz = 0.0;

	for (int k = 0; k < f.corners; k++)
	{
		int const j = (k + 1) % f.corners;

		nx += (f.y[k] - f.y[j]) * (f.z[k] + f.z[j]);
		ny += (f.z[k] - f.z[j]) * (f.x[k] + f.x[j]);
		nz += (f.x[k] - f.x[j]) * (f.y[k] + f.y[j]);
		cx += f.x[k];
		cy += f.y[k];
		cz += f.z[k];
	}

	cx /= f.corners;
	cy /= f.corners;
	cz /= f.corners;
	*planeX = ny != 0.0 ? -nx / ny : 0.0;
	*planeZ = ny != 0.0 ? -nz / ny : 0.0;
	*planeY = ny != 0.0 ? cy - (nx * (ox - cx) + nz * (oz - cz)) / ny : cy;
}

// THE PLACES' MAKER (above; the structs say what it keeps). faces: the level's floor faces, a slot each as its polygons are (a slot of no corners is none);
// walls: its upright faces, a slot each the same way; flatFaces: its floor and ceiling faces (every face that is not a wall, by the 1999 line), a slot each,
// asked over which floor a wall counts; nearFaces: each cell's list of the slots whose box covers it; workBudget: steps. False, and nothing made, for lists
// that are not the map's or the faces', nowhere to put what is made, or the work past the budget (refusedForWork and the work said)
inline bool AvPxPlaces_MakeField(AvPxPlacesMap const &map, std::vector<AvPxPlacesFace> const &faces, std::vector<AvPxWallFace> const &walls, std::vector<AvPxPlacesFace> const &flatFaces,
	std::vector<std::vector<int> > const &nearFaces, long long workBudget, AvPxFieldMade *made)
{
	if (!made)
	{
		return false;
	}

	*made = AvPxFieldMade();

	if (map.cellsX < 1 || map.cellsZ < 1 || map.cell < 1 || nearFaces.size() != (size_t)map.cellsX * (size_t)map.cellsZ || walls.size() != faces.size() || flatFaces.size() != faces.size()
		|| workBudget < 0)
	{
		return false;
	}

	// 1. THE PARTS WITHIN ROUNDING
	AvPxPlacesMade base;

	if (!AvPxPlaces_Make(map, faces, nearFaces, true, &base, true))
	{
		return false;
	}

	made->facesRefused = base.refusedNoNumber + base.refusedFar + base.refusedCorners + base.refusedNoArea + base.refusedOrder;
	made->nearRefused = base.nearRefused;

	double const side = (double)map.cell, ox = (double)map.originX, oz = (double)map.originZ;
	size_t const slots = faces.size();

	// THE FEET, from the map's origin (a wall face with no foot refused and counted)
	std::vector<AvPxWallFoot> feet(slots);
	std::vector<char> hasFoot(slots, 0), flatGood(slots, 0), cutHanging(slots, 0);

	for (size_t k = 0; k < slots; k++)
	{
		if (walls[k].corners != 0)
		{
			if (!AvPxWalls_FootOf(walls[k], &feet[k]))
			{
				made->wallsRefused++;
			}
			else
			{
				feet[k].x0 -= ox; feet[k].z0 -= oz;
				feet[k].x1 -= ox; feet[k].z1 -= oz;
				hasFoot[k] = 1;
			}
		}

		AvPxPlacesFace const &g = flatFaces[k];
		bool good = g.corners >= 3 && g.corners <= kAvPxPlacesCorners;

		for (int i = 0; good && i < g.corners; i++)
		{
			good = IsRealNumber(g.x[i]) && IsRealNumber(g.y[i]) && IsRealNumber(g.z[i]);
		}

		flatGood[k] = good ? 1 : 0;
		made->facesRefused += (!good && g.corners != 0 && faces[k].corners == 0) ? 1 : 0;   // (a floor's own slot is counted once, by the places' maker)
	}

	// A CELL'S LISTS: its floor faces with a part, its wall faces with a foot, its good floor and ceiling faces (each once, in the level's order)
	auto const listsOf = [&](size_t c, std::vector<int> *here, std::vector<int> *wallsHere, std::vector<int> *flatHere)
	{
		here->clear();
		wallsHere->clear();
		flatHere->clear();

		for (int k : nearFaces[c])
		{
			if (k < 0 || (size_t)k >= slots)
			{
				continue;   // (counted by the places' maker)
			}

			if (base.partOfFace[(size_t)k] >= 0) { here->push_back(k); }
			if (hasFoot[(size_t)k]) { wallsHere->push_back(k); }
			if (flatGood[(size_t)k]) { flatHere->push_back(k); }
		}

		for (std::vector<int> *list : { here, wallsHere, flatHere })
		{
			std::sort(list->begin(), list->end());
			list->erase(std::unique(list->begin(), list->end()), list->end());
		}
	};

	// A FLOOR FACE'S PIECE IN A CELL (false: it has none there)
	auto const pieceOf = [&](int f, size_t c, AvPxWallPiece *piece)
	{
		double x[kAvPxPlacesCorners], z[kAvPxPlacesCorners];
		double const x0 = (double)(c % (size_t)map.cellsX) * side, z0 = (double)(c / (size_t)map.cellsX) * side;
		AvPxPlacesPoly cut;

		for (int k = 0; k < faces[(size_t)f].corners; k++)
		{
			x[k] = faces[(size_t)f].x[k] - ox;
			z[k] = faces[(size_t)f].z[k] - oz;
		}

		if (!(AvPxPlaces_CutToSquare(x, z, faces[(size_t)f].corners, x0, z0, x0 + side, z0 + side, &cut) > 0.0))
		{
			return false;
		}

		piece->n = cut.n;

		for (int k = 0; k < cut.n; k++)
		{
			piece->x[k] = cut.x[k];
			piece->z[k] = cut.z[k];
		}

		return true;
	};

	// 2. A PIECE'S FEET ((a3) as torn): every foot over it that counts there (the part of its stretch that does, with its face and whether it is across), those
	// that cut it (across) and those on its sides that would; the same in both passes
	struct Over
	{
		int face;
		bool across;
		AvPxWallFoot foot;
	};

	struct PieceFeet
	{
		std::vector<Over> over;
		std::vector<AvPxWallFoot> cutting, alongSide;
	};

	auto const findFeet = [&](int f, AvPxWallPiece const &piece, std::vector<int> const &wallsHere, std::vector<int> const &flatHere, PieceFeet *out)
	{
		struct Candidate
		{
			int face;
			bool across;
			std::vector<AvPxWallFoot> parts;
			double hangs, foot, top;
		};

		std::vector<Candidate> candidates;

		out->over.clear();
		out->cutting.clear();
		out->alongSide.clear();

		for (int w : wallsHere)
		{
			AvPxWallFoot const &foot = feet[(size_t)w];
			double ax, az, bx, bz;
			AvPxWallAt const at = AvPxWalls_FootAt(foot, piece, &ax, &az, &bx, &bz);

			if (at == kAvPxWallNotThere)
			{
				continue;
			}

			double const floorA = AvPxPlaces_HeightAt(faces[(size_t)f], ax + ox, az + oz), floorB = AvPxPlaces_HeightAt(faces[(size_t)f], bx + ox, bz + oz);
			double const hangs = std::min(AvPxWalls_Hangs(foot, ax, az, floorA), AvPxWalls_Hangs(foot, bx, bz, floorB));

			if (!(foot.top < floorA || foot.top < floorB))
			{
				continue;   // (a wall under the floor stands on nothing of it)
			}

			// OVER WHICH FLOOR: the stretch less where a floor or ceiling face lies between the floor and the foot. Along the stretch the floor, the foot and each
			// face are planes, so each "lies between" is two straight lines in the stretch's place: its part is exact
			double const span = sqrt((bx - ax) * (bx - ax) + (bz - az) * (bz - az));
			std::vector<std::pair<double, double> > covered;

			for (int g : flatHere)
			{
				AvPxPlacesFace const &face = flatFaces[(size_t)g];
				AvPxWallPiece shape;
				AvPxWallFoot along;
				double cx0, cz0, cx1, cz1;

				shape.n = face.corners;

				for (int i = 0; i < face.corners; i++)
				{
					shape.x[i] = face.x[i] - ox;
					shape.z[i] = face.z[i] - oz;
				}

				along.x0 = ax; along.z0 = az; along.x1 = bx; along.z1 = bz;

				if (!(span > 0.0) || AvPxWalls_FootAt(along, shape, &cx0, &cz0, &cx1, &cz1) == kAvPxWallNotThere)
				{
					continue;
				}

				double const t0 = ((cx0 - ax) * (bx - ax) + (cz0 - az) * (bz - az)) / (span * span), t1 = ((cx1 - ax) * (bx - ax) + (cz1 - az) * (bz - az)) / (span * span);
				double lo = std::min(t0, t1), hi = std::max(t0, t1);

				// where the face is at or under the foot and over the floor (y grows down), each to the unit: both differences over 0, each straight in t
				for (int test = 0; test < 2 && hi > lo; test++)
				{
					double value[2];

					for (int e = 0; e < 2; e++)
					{
						double const t = e == 0 ? lo : hi, x = ax + t * (bx - ax), z = az + t * (bz - az);
						double const faceY = AvPxPlaces_HeightAt(face, x + ox, z + oz), floorY = floorA + t * (floorB - floorA), footY = AvPxWalls_FootHeightAt(foot, x, z);

						value[e] = test == 0 ? faceY - footY + kAvPxWallOnTheFloor : floorY - faceY - kAvPxWallOnTheFloor;
					}

					if (!(value[0] > 0.0) && !(value[1] > 0.0))
					{
						hi = lo;
					}
					else if (!(value[0] > 0.0) || !(value[1] > 0.0))
					{
						double const cross = lo + (hi - lo) * value[0] / (value[0] - value[1]);

						lo = value[0] > 0.0 ? lo : cross;
						hi = value[0] > 0.0 ? cross : hi;
					}
				}

				if (hi > lo)
				{
					covered.push_back(std::make_pair(lo, hi));
				}
			}

			// the parts that count: the stretch less what is covered, each over the unit long, as feet of their own (the same line, the same heights)
			std::sort(covered.begin(), covered.end());

			std::vector<AvPxWallFoot> parts;
			double reached = 0.0;

			for (size_t i = 0; i <= covered.size(); i++)
			{
				double const until = i < covered.size() ? covered[i].first : 1.0;

				if ((until - reached) * span > kAvPxWallTouch)
				{
					AvPxWallFoot part = foot;
					double const px0 = ax + reached * (bx - ax), pz0 = az + reached * (bz - az), px1 = ax + until * (bx - ax), pz1 = az + until * (bz - az);

					part.x0 = px0; part.z0 = pz0; part.y0 = AvPxWalls_FootHeightAt(foot, px0, pz0);
					part.x1 = px1; part.z1 = pz1; part.y1 = AvPxWalls_FootHeightAt(foot, px1, pz1);
					parts.push_back(part);
				}

				reached = i < covered.size() ? std::max(reached, covered[i].second) : reached;
			}

			if (!parts.empty())
			{
				for (AvPxWallFoot const &part : parts)
				{
					out->over.push_back(Over{ w, at == kAvPxWallAcross, part });
				}

				candidates.push_back(Candidate{ w, at == kAvPxWallAcross, parts, hangs, AvPxWalls_FootHeightAt(foot, 0.5 * (ax + bx), 0.5 * (az + bz)), foot.top });
			}
		}

		// THE STACKS: faces on one line seen from above (within the root of 2 over more than the unit) whose heights meet within the unit stand one on another;
		// a stack hangs by its lowest foot, is as tall as from it to its highest top, and cuts by the floating-wall rule
		AvPxPlacesSets stacks(candidates.size());

		for (size_t i = 0; i < candidates.size(); i++)
		{
			for (size_t j = i + 1; j < candidates.size(); j++)
			{
				AvPxWallFoot const &p = feet[(size_t)candidates[i].face], &q = feet[(size_t)candidates[j].face];
				AvPxPlacesBeside const s = AvPxPlaces_Beside(p.x0, p.y0, p.z0, p.x1, p.y1, p.z1, q.x0, q.y0, q.z0, q.x1, q.y1, q.z1);
				bool const oneLine = s.length > kAvPxWallTouch && s.apartLow <= kAvPxWallAlongEdge && s.apartHigh <= kAvPxWallAlongEdge;
				bool const meet = candidates[i].top <= candidates[j].foot + kAvPxWallOnTheFloor && candidates[j].top <= candidates[i].foot + kAvPxWallOnTheFloor;

				if (oneLine && meet)
				{
					stacks.Join((int)i, (int)j);
				}
			}
		}

		std::vector<double> hangOf(candidates.size(), 1.0e300), lowestFoot(candidates.size(), -1.0e300), highestTop(candidates.size(), 1.0e300);

		for (size_t i = 0; i < candidates.size(); i++)
		{
			size_t const s = (size_t)stacks.Top((int)i);

			hangOf[s] = std::min(hangOf[s], candidates[i].hangs);
			lowestFoot[s] = std::max(lowestFoot[s], candidates[i].foot);
			highestTop[s] = std::min(highestTop[s], candidates[i].top);
		}

		for (size_t i = 0; i < candidates.size(); i++)
		{
			size_t const s = (size_t)stacks.Top((int)i);

			if (!AvPxWalls_StackCuts(hangOf[s], lowestFoot[s] - highestTop[s]))
			{
				continue;
			}

			std::vector<AvPxWallFoot> &into = candidates[i].across ? out->cutting : out->alongSide;

			into.insert(into.end(), candidates[i].parts.begin(), candidates[i].parts.end());
			cutHanging[(size_t)candidates[i].face] = (candidates[i].across && hangOf[s] > kAvPxWallOnTheFloor) ? 1 : cutHanging[(size_t)candidates[i].face];
		}
	};

	std::vector<int> here, wallsHere, flatHere;
	PieceFeet found;
	AvPxWallPiece piece;
	size_t const cells = nearFaces.size();

	// THE WORK, COUNTED BEFORE ANY CUT (above): in doubles, so no sum of a level built to hurt can wrap; held as whole steps to a bound past any budget
	double work = 0.0, partsAtMost = 0.0;

	for (size_t c = 0; c < cells && work <= (double)workBudget; c++)
	{
		double edgesAtMost = 0.0;

		listsOf(c, &here, &wallsHere, &flatHere);

		for (int f : here)
		{
			if (!pieceOf(f, c, &piece))
			{
				continue;
			}

			findFeet(f, piece, wallsHere, flatHere, &found);

			double const k = (double)found.cutting.size();

			work += AvPxPlaces_CutSteps(k);
			partsAtMost += AvPxPlaces_CutParts(k);
			edgesAtMost += AvPxPlaces_CutParts(k) * ((double)piece.n + k);
		}

		work += edgesAtMost * edgesAtMost;
	}

	made->work = work < 4.0e18 ? (long long)work : 4000000000000000000LL;

	if (work > (double)workBudget || partsAtMost > (double)INT32_MAX)
	{
		made->refusedForWork = work > (double)workBudget;
		made->places.clear();
		std::fill(cutHanging.begin(), cutHanging.end(), (char)0);
		return false;
	}

	std::fill(cutHanging.begin(), cutHanging.end(), (char)0);   // (counted again as the cut is made)

	// 3. EACH CELL: its pieces cut, the parts joined, and what is kept
	struct Sub
	{
		int face, piece;
		AvPxWallPiece poly;
	};

	struct Meeting
	{
		int p, q;                    // the two parts (their turn in the cell's list)
		double x0, z0, x1, z1;       // the stretch they share
		std::vector<AvPxWallStanding> stands;
		std::vector<AvPxWallFoot> feet;   // the feet those stands name
		std::vector<int> faces;           // and their faces
	};

	std::vector<Sub> subs;
	std::vector<std::vector<Over> > overOf;
	std::vector<std::vector<AvPxWallFoot> > blockOf, linesOf;
	std::vector<AvPxWallPiece> cutNow, cutNext;
	std::vector<Meeting> meetings, joined;
	std::vector<AvPxWallStanding> stands;
	std::vector<AvPxFieldOnEdge> onEdgesHere;

	auto const planeHeight = [&](int f, double x, double z) { return AvPxPlaces_HeightAt(faces[(size_t)f], x + ox, z + oz); };

	// what stands over a stretch from (x0, z0) to (x1, z1): the face's certain top (the lower of its upper edge at the two ends) and its foot's higher end
	auto const topAndFoot = [&](int face, AvPxWallFoot const &foot, double x0, double z0, double x1, double z1, double *top, double *footY)
	{
		double const dx = feet[(size_t)face].x1 - feet[(size_t)face].x0, dz = feet[(size_t)face].z1 - feet[(size_t)face].z0, length = sqrt(dx * dx + dz * dz);
		double const ux = length > 0.0 ? dx / length : 1.0, uz = length > 0.0 ? dz / length : 0.0;
		double const ta = AvPxWalls_TopAt(walls[(size_t)face], x0 + ox, z0 + oz, ux, uz), tb = AvPxWalls_TopAt(walls[(size_t)face], x1 + ox, z1 + oz, ux, uz);
		double const fa = AvPxWalls_FootHeightAt(foot, x0, z0), fb = AvPxWalls_FootHeightAt(foot, x1, z1);

		*footY = std::min(fa, fb);
		*top = std::max(ta, tb);
		*top = *top < 1.0e299 ? *top : *footY;   // (no upper edge over the point: none is certain, and the face stands for nothing there)
	};

	for (size_t c = 0; c < cells; c++)
	{
		double const x0 = (double)(c % (size_t)map.cellsX) * side, z0 = (double)(c / (size_t)map.cellsX) * side;

		listsOf(c, &here, &wallsHere, &flatHere);
		subs.clear();
		overOf.clear();
		blockOf.clear();
		linesOf.clear();
		meetings.clear();
		joined.clear();

		for (int f : here)
		{
			if (!pieceOf(f, c, &piece))
			{
				continue;
			}

			int const pieceAt = (int)overOf.size();

			findFeet(f, piece, wallsHere, flatHere, &found);

			// THE CUT: each cutting foot's whole line through every part made so far
			cutNow.assign(1, piece);
			made->workDone++;

			for (AvPxWallFoot const &foot : found.cutting)
			{
				cutNext.clear();
				made->workDone += (long long)cutNow.size();

				for (AvPxWallPiece const &part : cutNow)
				{
					AvPxWallPiece left, right;
					bool ranOut = false;

					if (AvPxWalls_CutByLine(part, foot.x0, foot.z0, foot.x1, foot.z1, &left, &right, &ranOut))
					{
						cutNext.push_back(left);
						cutNext.push_back(right);
						made->partsOutOfRoom += ranOut ? 1 : 0;
					}
					else
					{
						cutNext.push_back(part);
					}
				}

				cutNow.swap(cutNext);
			}

			for (AvPxWallPiece const &part : cutNow)
			{
				subs.push_back(Sub{ f, pieceAt, part });
			}

			// what blocks its joins: every foot over it, asked only on the lines its cutting and on-side feet stand along
			std::vector<AvPxWallFoot> over, lines = found.cutting;

			for (Over const &o : found.over)
			{
				over.push_back(o.foot);
			}

			lines.insert(lines.end(), found.alongSide.begin(), found.alongSide.end());
			overOf.push_back(found.over);
			blockOf.push_back(over);
			linesOf.push_back(lines);
		}

		// THE JOINS: two parts whose edges lie on one line within rounding over more than the unit; of one part (the base's) and open over more than the unit
		// where no blocker stands, they are one place; else, if they end in two places, the stretch is an edge between them
		AvPxPlacesSets sets(subs.size());
		auto const onALine = [&](std::vector<AvPxWallFoot> const &lines, double ax, double az, double bx, double bz)
		{
			for (AvPxWallFoot const &foot : lines)
			{
				double const fx = foot.x1 - foot.x0, fz = foot.z1 - foot.z0, flen = sqrt(fx * fx + fz * fz);

				if (flen > 0.0 && fabs((ax - foot.x0) * fz - (az - foot.z0) * fx) / flen <= kAvPxWallAlongEdge && fabs((bx - foot.x0) * fz - (bz - foot.z0) * fx) / flen <= kAvPxWallAlongEdge)
				{
					return true;
				}
			}

			return false;
		};

		for (size_t i = 0; i < subs.size(); i++)
		{
			for (size_t j = i + 1; j < subs.size(); j++)
			{
				Sub const &p = subs[i], &q = subs[j];
				bool const samePart = base.partOfFace[(size_t)p.face] == base.partOfFace[(size_t)q.face];

				made->workDone += (long long)p.poly.n * (long long)q.poly.n;

				for (int e = 0; e < p.poly.n; e++)
				{
					int const e1 = (e + 1) % p.poly.n;

					for (int g = 0; g < q.poly.n; g++)
					{
						int const g1 = (g + 1) % q.poly.n;
						double const a[6] = { p.poly.x[e], planeHeight(p.face, p.poly.x[e], p.poly.z[e]), p.poly.z[e], p.poly.x[e1], planeHeight(p.face, p.poly.x[e1], p.poly.z[e1]), p.poly.z[e1] };
						double const b[6] = { q.poly.x[g], planeHeight(q.face, q.poly.x[g], q.poly.z[g]), q.poly.z[g], q.poly.x[g1], planeHeight(q.face, q.poly.x[g1], q.poly.z[g1]), q.poly.z[g1] };

						if (!AvPxPlaces_OneLineWithinRounding(a, b, side))
						{
							continue;
						}

						// the stretch they share along p's edge
						double const length = sqrt((a[3] - a[0]) * (a[3] - a[0]) + (a[5] - a[2]) * (a[5] - a[2]));
						double const ux = (a[3] - a[0]) / length, uz = (a[5] - a[2]) / length;
						double const t0 = (b[0] - a[0]) * ux + (b[2] - a[2]) * uz, t1 = (b[3] - a[0]) * ux + (b[5] - a[2]) * uz;
						double const s0 = std::max(0.0, std::min(t0, t1)), s1 = std::min(length, std::max(t0, t1));

						if (!(s1 - s0 > kAvPxWallTouch))
						{
							continue;
						}

						// the blockers (the join's test) and what stands (every foot over either part along the stretch)
						Meeting m{ (int)i, (int)j, a[0] + s0 * ux, a[2] + s0 * uz, a[0] + s1 * ux, a[2] + s1 * uz, {}, {}, {} };
						std::vector<AvPxWallFoot> blockers;

						for (int which = 0; which < 2; which++)
						{
							Sub const &s = which == 0 ? p : q;

							for (Over const &o : overOf[(size_t)s.piece])
							{
								m.feet.push_back(o.foot);
								m.faces.push_back(o.face);
							}

							if (onALine(linesOf[(size_t)s.piece], m.x0, m.z0, m.x1, m.z1))
							{
								blockers.insert(blockers.end(), blockOf[(size_t)s.piece].begin(), blockOf[(size_t)s.piece].end());
							}
						}

						double const open = AvPxWalls_OpenAlong(a[0], a[2], a[3], a[5], s0, s1, blockers);

						AvPxWalls_OpenAlong(a[0], a[2], a[3], a[5], s0, s1, m.feet, nullptr, nullptr, &m.stands);

						for (AvPxWallStanding &st : m.stands)
						{
							st.from -= s0;
							st.to -= s0;
						}

						if (samePart && open > kAvPxWallTouch)
						{
							sets.Join((int)i, (int)j);
							joined.push_back(m);
						}
						else
						{
							meetings.push_back(m);
						}
					}
				}
			}
		}

		// THE PLACES OF THE CELL, in the order of their first part, and their parts in order
		std::vector<int> placeOfSub(subs.size(), -1), partOfSub(subs.size(), -1);
		int const firstPlace = (int)made->places.size();

		for (size_t i = 0; i < subs.size(); i++)
		{
			int const top = sets.Top((int)i);

			if (top == (int)i)
			{
				AvPxFieldPlace place;

				place.cell = (int)c;
				placeOfSub[i] = (int)made->places.size();
				made->places.push_back(place);
			}
		}

		for (int at = firstPlace; at < (int)made->places.size(); at++)
		{
			AvPxFieldPlace &place = made->places[(size_t)at];
			double heightTimesArea = 0.0;

			place.firstPart = (int32_t)made->parts.size();

			for (size_t i = 0; i < subs.size(); i++)
			{
				if (placeOfSub[(size_t)sets.Top((int)i)] != at)
				{
					continue;
				}

				AvPxFieldPart part;
				AvPxWallPiece const &q = subs[i].poly;
				double twice = 0.0, sx = 0.0, sz = 0.0;

				part.place = at;
				part.face = subs[i].face;
				part.poly = q;
				AvPxPlaces_PlaneOf(faces[(size_t)subs[i].face], ox, oz, &part.planeY, &part.planeX, &part.planeZ);

				for (int k = 1; k + 1 < q.n; k++)
				{
					double const t = (q.x[k] - q.x[0]) * (q.z[k + 1] - q.z[0]) - (q.x[k + 1] - q.x[0]) * (q.z[k] - q.z[0]);

					twice += t;
					sx += t * (q.x[0] + q.x[k] + q.x[k + 1]) / 3.0;
					sz += t * (q.z[0] + q.z[k] + q.z[k + 1]) / 3.0;
				}

				double const area = fabs(twice) * 0.5, mx = twice != 0.0 ? sx / twice : q.x[0], mz = twice != 0.0 ? sz / twice : q.z[0];

				place.area += area;
				heightTimesArea += area * (part.planeY + part.planeX * mx + part.planeZ * mz);
				partOfSub[i] = (int)made->parts.size();
				made->parts.push_back(part);
				place.partCount++;
			}

			place.ground = place.area > 0.0 ? heightTimesArea / place.area : 0.0;
		}

		for (size_t i = 0; i < subs.size(); i++)
		{
			placeOfSub[i] = placeOfSub[(size_t)sets.Top((int)i)];
		}

		// THE EDGES BETWEEN TWO PLACES, each stretch its own, with what stands on it (a face once, its stretches merged where they meet)
		for (Meeting const &m : meetings)
		{
			int const pa = placeOfSub[(size_t)m.p], pb = placeOfSub[(size_t)m.q];

			if (pa == pb)
			{
				continue;   // (one place: the parts joined elsewhere)
			}

			AvPxFieldBetween edge;
			int const first = pa < pb ? m.p : m.q, second = pa < pb ? m.q : m.p;

			edge.a = std::min(pa, pb);
			edge.b = std::max(pa, pb);
			edge.x0 = m.x0; edge.z0 = m.z0; edge.x1 = m.x1; edge.z1 = m.z1;
			edge.aFrom = planeHeight(subs[(size_t)first].face, m.x0, m.z0);
			edge.aTo = planeHeight(subs[(size_t)first].face, m.x1, m.z1);
			edge.bFrom = planeHeight(subs[(size_t)second].face, m.x0, m.z0);
			edge.bTo = planeHeight(subs[(size_t)second].face, m.x1, m.z1);

			double const length = sqrt((m.x1 - m.x0) * (m.x1 - m.x0) + (m.z1 - m.z0) * (m.z1 - m.z0));
			double const ux = length > 0.0 ? (m.x1 - m.x0) / length : 0.0, uz = length > 0.0 ? (m.z1 - m.z0) / length : 0.0;
			std::vector<std::pair<int, AvPxFieldStands> > stood;   // (by face)

			for (AvPxWallStanding const &st : m.stands)
			{
				int const face = m.faces[(size_t)st.foot];
				double top, footY;

				topAndFoot(face, m.feet[(size_t)st.foot], m.x0 + st.from * ux, m.z0 + st.from * uz, m.x0 + st.to * ux, m.z0 + st.to * uz, &top, &footY);

				bool merged = false;

				for (std::pair<int, AvPxFieldStands> &s : stood)
				{
					if (s.first == face && st.from <= (double)s.second.to + kAvPxWallTouch && st.to >= (double)s.second.from - kAvPxWallTouch)
					{
						s.second.from = std::min(s.second.from, (float)st.from);
						s.second.to = std::max(s.second.to, (float)st.to);
						s.second.top = std::max(s.second.top, top);
						s.second.foot = std::min(s.second.foot, footY);
						merged = true;
						break;
					}
				}

				if (!merged)
				{
					AvPxFieldStands on;

					on.from = (float)st.from;
					on.to = (float)st.to;
					on.top = top;
					on.foot = footY;
					on.door = walls[(size_t)face].door ? (int32_t)face : -1;
					stood.push_back(std::make_pair(face, on));
				}
			}

			for (std::pair<int, AvPxFieldStands> const &s : stood)
			{
				edge.on.push_back(s.second);
			}

			made->between.push_back(edge);
		}

		// THE JOINS KEPT
		for (Meeting const &m : joined)
		{
			made->joins.push_back(AvPxFieldJoin{ (int32_t)partOfSub[(size_t)m.p], (int32_t)partOfSub[(size_t)m.q], m.x0, m.z0, m.x1, m.z1 });
		}

		// WHAT STANDS ON EACH PART'S SIDES: every foot over its piece along one of its sides, a face once a side (its stretches merged where they meet: the lower
		// top and the higher foot of the two kept), in the order of the parts
		onEdgesHere.clear();

		for (size_t i = 0; i < subs.size(); i++)
		{
			AvPxWallPiece const &q = subs[i].poly;
			std::vector<AvPxWallFoot> overFeet;
			std::vector<int> overFaces;

			for (Over const &o : overOf[(size_t)subs[i].piece])
			{
				overFeet.push_back(o.foot);
				overFaces.push_back(o.face);
			}

			for (int e = 0; e < q.n && !overFeet.empty(); e++)
			{
				int const e1 = (e + 1) % q.n;
				double const length = sqrt((q.x[e1] - q.x[e]) * (q.x[e1] - q.x[e]) + (q.z[e1] - q.z[e]) * (q.z[e1] - q.z[e]));

				if (!(length > kAvPxWallTouch))
				{
					continue;
				}

				double const ux = (q.x[e1] - q.x[e]) / length, uz = (q.z[e1] - q.z[e]) / length;
				size_t const firstHere = onEdgesHere.size();
				std::vector<int> faceOf;

				AvPxWalls_OpenAlong(q.x[e], q.z[e], q.x[e1], q.z[e1], 0.0, length, overFeet, nullptr, nullptr, &stands);
				std::sort(stands.begin(), stands.end(), [&](AvPxWallStanding const &l, AvPxWallStanding const &r)
				{
					return overFaces[(size_t)l.foot] != overFaces[(size_t)r.foot] ? overFaces[(size_t)l.foot] < overFaces[(size_t)r.foot] : l.from < r.from;
				});

				for (AvPxWallStanding const &st : stands)
				{
					int const face = overFaces[(size_t)st.foot];
					double top, footY;

					topAndFoot(face, overFeet[(size_t)st.foot], q.x[e] + st.from * ux, q.z[e] + st.from * uz, q.x[e] + st.to * ux, q.z[e] + st.to * uz, &top, &footY);

					if (onEdgesHere.size() > firstHere && faceOf.back() == face && st.from <= (double)onEdgesHere.back().to + kAvPxWallTouch)
					{
						AvPxFieldOnEdge &o = onEdgesHere.back();

						o.to = std::max(o.to, (float)st.to);
						o.top = std::max(o.top, top);
						o.foot = std::min(o.foot, footY);
						continue;
					}

					AvPxFieldOnEdge o;

					o.part = (int32_t)partOfSub[i];
					o.edge = e;
					o.from = (float)st.from;
					o.to = (float)st.to;
					o.top = top;
					o.foot = footY;
					o.door = walls[(size_t)face].door ? (int32_t)face : -1;
					onEdgesHere.push_back(o);
					faceOf.push_back(face);
				}
			}
		}

		std::stable_sort(onEdgesHere.begin(), onEdgesHere.end(), [](AvPxFieldOnEdge const &l, AvPxFieldOnEdge const &r) { return l.part < r.part; });
		made->onEdges.insert(made->onEdges.end(), onEdgesHere.begin(), onEdgesHere.end());
	}

	for (size_t k = 0; k < slots; k++)
	{
		made->hangingFacesCut += cutHanging[k] ? 1 : 0;
	}

	return true;
}

#endif
