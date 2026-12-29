// water_floor_walls.h: A WALL'S FOOT CUTS THE PIECE IT STANDS ON: the geometry of the level's upright faces over a floor, for the places' maker
// (water_floor_places.h AvPxPlaces_MakeField, which asks it). Written 2026-12-29 for the AvP port (the field from the geometry, step A's second piece).
// Pure: tests/water_floor_walls_test.cpp holds it by its rows.
//
// WHY. A floor that runs under a wall is one place on each side of it only if the wall parts it. Moving a wall to a cell's side leaked at every wall off the
// grid (a wall corner to corner through a cell blocks half of each side and leaves the other halves open), so here no wall is moved: each piece of floor is
// cut by the LINE of every wall face over it, and its parts join again by their edges as the places do, EXCEPT along the stretch where a wall stands.
//
// THE RULES:
//   1. A WALL FACE: one of the level's faces that is neither floor nor ceiling (the 1999 game's own line: alien_ways_map.h AlienWays_KindOf), not
//      invisible. A door's moving face is a wall face too, open or shut, and is said apart (the places never change when a door opens).
//   2. ITS FOOT (AvPxWalls_FootOf): the face's lowest edge that has a length seen from above (its two corners' heights: y grows down, so the lowest is the
//      largest y); a face that leans is a thin shape from above, and the line of its foot stands for it. Its TOP over a point of its line is its upper edge
//      there (AvPxWalls_TopAt); its highest corner is said apart (AvPxWallFoot), and only asks whether the face is over a floor at all.
//   3. WHICH WALLS CUT A PIECE: a wall face whose foot's segment, seen from above, crosses the piece, whose top is over the piece's floor, and which cuts by
//      THE FLOATING-WALL RULE (AvPxWalls_StackCuts): its foot at the floor to the level's unit (1 mm), or, hanging, less high over the floor than it is tall.
//      The places' maker says over which floor a face counts and which faces stand one on another as a stack (water_floor_places.h THE PLACES' MAKER).
//      A piece is cut by the WHOLE LINE of each such foot inside it (a convex piece stays convex: AvPxWalls_CutByLine), and the parts join again past the
//      foot's ends: a wall that ends inside a floor leaves it one place, as the water goes round its end. A foot ON ONE OF THE PIECE'S SIDES (AvPxWalls_FootAt,
//      within rounding: most walls stand on the edge two floors share) cuts nothing and still blocks the joins along that side, as rule 4 asks.
//   4. WHERE A WALL STANDS ON AN EDGE (AvPxWalls_OpenAlong): the two parts' shared edge, the wall's foot and the cut are three lines that are ONE line told in
//      whole millimetres. So a wall stands on an edge where its foot lies along the edge's line within the same rounding the places' join takes seen from
//      above (water_floor_places.h kAvPxPlacesRoundingFromAbove, the root of 2 = 1.4143 mm), at both ends of the stretch they share: no other nearness is
//      picked. The edge is open where no such foot stands. The places' maker asks every wall face over the floor, on the lines its cutting walls cut or
//      stand along (so a doorway keeps its lintel), and nothing elsewhere (a face that cuts nowhere: the water passes under it).
//   5. THE WORK, COUNTED FIRST: k feet over one piece make up to k x (k + 1) / 2 + 1 parts before they join again, so the caller counts the feet over each
//      piece before any cut is made, and holds the sum to the load's one bound (water_floor_places.h THE PLACES' MAKER says the sum).
//
// A LEVEL IS OUTSIDE INPUT (Tao 3): a wall face with a corner that is no number, fewer than three corners or more than a face holds, or no foot with a
// length seen from above, gives no foot (false), and the caller counts it.

#ifndef WATER_FLOOR_WALLS_H
#define WATER_FLOOR_WALLS_H

#include <math.h>
#include <stddef.h>

#include <algorithm>
#include <utility>
#include <vector>

#include "real_numbers.h"   // IsRealNumber: a corner is told to be a number by its bits (the game is built with /fp:fast)

int const kAvPxWallCorners = 8;                     // a face's corners at most (the level's own polygons hold eight)
int const kAvPxWallPieceCorners = 24;               // a convex piece cut by a line gains at most one corner: room for the places' 12 and every cut after them
double const kAvPxWallOnTheFloor = 1.0;             // mm: a foot at or under the floor to the level's unit stands on it
constexpr double kAvPxWallAlongEdge = 1.4143;          // mm: the root of 2, the places' rounding seen from above (water_floor_places.h kAvPxPlacesRoundingFromAbove)
double const kAvPxWallTouch = 1.0;                  // mm: a foot inside a piece over no more than the level's unit only touches it (at a corner): no crossing

// AN UPRIGHT FACE OF THE LEVEL: its corners (whole mm; y grows down), and whether it is a door's moving face
struct AvPxWallFace
{
	int corners = 0;
	double x[kAvPxWallCorners] = {}, y[kAvPxWallCorners] = {}, z[kAvPxWallCorners] = {};
	bool door = false;
};

// ITS FOOT: the segment of its lowest edge seen from above, from (x0, z0) to (x1, z1), the heights of the foot's two ends, and the face's top (its highest
// corner: the smallest y). THE TOP IS THE HIGHEST CORNER, NOT THE TOP OVER EACH STRETCH: for one triangle of a wall cut corner to corner, or a wall under a
// stair, it stands higher than the face does over most of its foot. It asks only "is the face over the floor", and how tall a stack is; what the places'
// maker hands on as a wall's top is the one that stands for certain over that stretch (AvPxWalls_TopAt), not this one
struct AvPxWallFoot
{
	double x0 = 0.0, z0 = 0.0, y0 = 0.0, x1 = 0.0, z1 = 0.0, y1 = 0.0;
	double top = 0.0;
	bool door = false;
};

// A CONVEX PIECE seen from above (room for the cuts)
struct AvPxWallPiece
{
	int n = 0;
	double x[kAvPxWallPieceCorners] = {}, z[kAvPxWallPieceCorners] = {};
};

// THE FOOT OF A WALL FACE (rule 2). False, and nothing given, for a face that is no face (rule A LEVEL IS OUTSIDE INPUT)
inline bool AvPxWalls_FootOf(AvPxWallFace const &f, AvPxWallFoot *foot)
{
	if (!foot || f.corners < 3 || f.corners > kAvPxWallCorners)
	{
		return false;
	}

	for (int k = 0; k < f.corners; k++)
	{
		if (!IsRealNumber(f.x[k]) || !IsRealNumber(f.y[k]) || !IsRealNumber(f.z[k]))
		{
			return false;
		}
	}

	int best = -1;
	double bestLow = 0.0, top = f.y[0];

	for (int k = 0; k < f.corners; k++)
	{
		int const j = (k + 1) % f.corners;
		double const dx = f.x[j] - f.x[k], dz = f.z[j] - f.z[k];

		top = std::min(top, f.y[k]);

		if (dx * dx + dz * dz > 0.0 && (best < 0 || f.y[k] + f.y[j] > bestLow))
		{
			best = k;
			bestLow = f.y[k] + f.y[j];
		}
	}

	if (best < 0)
	{
		return false;
	}

	int const next = (best + 1) % f.corners;

	foot->x0 = f.x[best]; foot->z0 = f.z[best]; foot->y0 = f.y[best];
	foot->x1 = f.x[next]; foot->z1 = f.z[next]; foot->y1 = f.y[next];
	foot->top = top;
	foot->door = f.door;
	return true;
}

// THE FOOT'S HEIGHT at the point of its line nearest (x, z) seen from above, held to the foot's two ends
inline double AvPxWalls_FootHeightAt(AvPxWallFoot const &foot, double x, double z)
{
	double const dx = foot.x1 - foot.x0, dz = foot.z1 - foot.z0, length2 = dx * dx + dz * dz;
	double const t = length2 > 0.0 ? std::max(0.0, std::min(1.0, ((x - foot.x0) * dx + (z - foot.z0) * dz) / length2)) : 0.0;

	return foot.y0 + t * (foot.y1 - foot.y0);
}

// WHERE A FOOT IS AGAINST A PIECE, seen from above: ACROSS it (it cuts the piece and blocks its joins), ON ONE OF ITS SIDES (it cuts nothing and still blocks
// the joins along that side: a wall standing on the edge two floors share), or NOT THERE
enum AvPxWallAt
{
	kAvPxWallNotThere = 0,
	kAvPxWallAcross = 1,
	kAvPxWallOnASide = 2
};

// WHERE THE FOOT'S SEGMENT IS AGAINST THE PIECE (above), and over what: the stretch of the foot across the piece or along its side, its two ends given in
// (*ax, *az) and (*bx, *bz). The piece is convex. TOLD WITHIN ROUNDING, never by the sign of a number that is exactly 0 in true sums (the game is built with
// /fp:fast, which may give such a number either sign, so a wall standing on a side would be across the piece, on it or not there by how the build ordered its
// sums). ON A SIDE is asked first, by lengths alone: the foot's stretch along a side (the side's two ends brought square onto the foot's line), longer than the
// unit, with the foot within the root of 2 of the side's line at both ends of it. Then ACROSS, by the foot kept inside each side in turn (Cyrus-Beck): a foot
// that is not along a side is far from parallel to it or far from it, and neither gives a sign that is a matter of rounding. A stretch inside the piece no
// longer than the unit (a touch at a corner) is not there
inline AvPxWallAt AvPxWalls_FootAt(AvPxWallFoot const &foot, AvPxWallPiece const &p, double *ax, double *az, double *bx, double *bz)
{
	if (p.n < 3 || p.n > kAvPxWallPieceCorners)
	{
		return kAvPxWallNotThere;   // (no piece: fewer than three corners, or more than a piece holds)
	}

	double turn = 0.0;

	for (int k = 1; k + 1 < p.n && turn == 0.0; k++)
	{
		turn = (p.x[k] - p.x[0]) * (p.z[k + 1] - p.z[0]) - (p.x[k + 1] - p.x[0]) * (p.z[k] - p.z[0]);
	}

	double const dx = foot.x1 - foot.x0, dz = foot.z1 - foot.z0, length2 = dx * dx + dz * dz, footLength = sqrt(length2);

	if (turn == 0.0 || !(footLength > 0.0))
	{
		return kAvPxWallNotThere;
	}

	// ON A SIDE
	for (int k = 0; k < p.n; k++)
	{
		int const j = (k + 1) % p.n;
		double const ex = p.x[j] - p.x[k], ez = p.z[j] - p.z[k], sideLength = sqrt(ex * ex + ez * ez);

		if (!(sideLength > 0.0))
		{
			continue;
		}

		double const tk = ((p.x[k] - foot.x0) * dx + (p.z[k] - foot.z0) * dz) / length2, tj = ((p.x[j] - foot.x0) * dx + (p.z[j] - foot.z0) * dz) / length2;
		double const lo = std::max(0.0, std::min(tk, tj)), hi = std::min(1.0, std::max(tk, tj));

		if (!((hi - lo) * footLength > kAvPxWallTouch))
		{
			continue;
		}

		double const sa = fabs(ex * (foot.z0 + lo * dz - p.z[k]) - ez * (foot.x0 + lo * dx - p.x[k])) / sideLength;
		double const sb = fabs(ex * (foot.z0 + hi * dz - p.z[k]) - ez * (foot.x0 + hi * dx - p.x[k])) / sideLength;

		if (sa <= kAvPxWallAlongEdge && sb <= kAvPxWallAlongEdge)
		{
			*ax = foot.x0 + lo * dx; *az = foot.z0 + lo * dz;
			*bx = foot.x0 + hi * dx; *bz = foot.z0 + hi * dz;
			return kAvPxWallOnASide;
		}
	}

	// ACROSS
	double lo = 0.0, hi = 1.0;

	for (int k = 0; k < p.n; k++)
	{
		int const j = (k + 1) % p.n;
		double const ex = p.x[j] - p.x[k], ez = p.z[j] - p.z[k];
		double const sign = turn > 0.0 ? 1.0 : -1.0;
		double const at = sign * (ex * (foot.z0 - p.z[k]) - ez * (foot.x0 - p.x[k]));   // over 0: inside this side
		double const along = sign * (ex * dz - ez * dx);

		if (along == 0.0)
		{
			if (at < 0.0)
			{
				return kAvPxWallNotThere;
			}

			continue;
		}

		double const t = -at / along;

		if (along > 0.0)
		{
			lo = std::max(lo, t);
		}
		else
		{
			hi = std::min(hi, t);
		}
	}

	if (!((hi - lo) * footLength > kAvPxWallTouch))
	{
		return kAvPxWallNotThere;   // (inside over no more than the unit: a touch, no crossing)
	}

	*ax = foot.x0 + lo * dx; *az = foot.z0 + lo * dz;
	*bx = foot.x0 + hi * dx; *bz = foot.z0 + hi * dz;
	return kAvPxWallAcross;
}

// A CONVEX PIECE CUT BY THE WHOLE LINE through (x0, z0) and (x1, z1): the part on each side (each convex). False, and the piece given back whole as `left`,
// when the line leaves all of it on one side (or touches it only along a side or at a corner), or it is no piece (fewer than three corners, more than a
// piece holds). *ranOut: a part would have had more corners than a piece holds, and the last were dropped (the part is the wrong shape: the caller counts it).
// TOLD WITHIN ROUNDING, as the finder is: a corner within the root of 2 of the line is ON it and goes to both parts (as a corner at exactly 0 does), so a
// second cut along a line an earlier cut already made, or along a side, takes nothing off; by the sign alone a corner left on a line by an earlier cut is a
// sum of 0 that /fp:fast may give either sign, and a sliver is shaved off or not as the build ordered its sums
inline bool AvPxWalls_CutByLine(AvPxWallPiece const &p, double x0, double z0, double x1, double z1, AvPxWallPiece *left, AvPxWallPiece *right, bool *ranOut = nullptr)
{
	if (ranOut)
	{
		*ranOut = false;
	}

	if (p.n < 3 || p.n > kAvPxWallPieceCorners)
	{
		*left = p;
		right->n = 0;
		return false;
	}

	double const dx = x1 - x0, dz = z1 - z0, length = sqrt(dx * dx + dz * dz);
	double side[kAvPxWallPieceCorners];
	bool anyLeft = false, anyRight = false;

	for (int k = 0; k < p.n; k++)
	{
		side[k] = dx * (p.z[k] - z0) - dz * (p.x[k] - x0);
		side[k] = fabs(side[k]) <= kAvPxWallAlongEdge * length ? 0.0 : side[k];   // (on the line within rounding; a line of no length leaves every corner on it: no cut)
		anyLeft = anyLeft || side[k] > 0.0;
		anyRight = anyRight || side[k] < 0.0;
	}

	*left = p;
	right->n = 0;

	if (!anyLeft || !anyRight || p.n < 3)
	{
		return false;
	}

	left->n = 0;

	for (int k = 0; k < p.n; k++)
	{
		int const j = (k + 1) % p.n;

		bool const toLeft = side[k] >= 0.0, toRight = side[k] <= 0.0;

		if (ranOut && ((toLeft && left->n >= kAvPxWallPieceCorners) || (toRight && right->n >= kAvPxWallPieceCorners)))
		{
			*ranOut = true;
		}

		if (toLeft && left->n < kAvPxWallPieceCorners)
		{
			left->x[left->n] = p.x[k];
			left->z[left->n] = p.z[k];
			left->n++;
		}

		if (toRight && right->n < kAvPxWallPieceCorners)
		{
			right->x[right->n] = p.x[k];
			right->z[right->n] = p.z[k];
			right->n++;
		}

		if ((side[k] > 0.0 && side[j] < 0.0) || (side[k] < 0.0 && side[j] > 0.0))
		{
			double const t = side[k] / (side[k] - side[j]);
			double const cx = p.x[k] + t * (p.x[j] - p.x[k]), cz = p.z[k] + t * (p.z[j] - p.z[k]);

			if (ranOut && (left->n >= kAvPxWallPieceCorners || right->n >= kAvPxWallPieceCorners))
			{
				*ranOut = true;
			}

			if (left->n < kAvPxWallPieceCorners)
			{
				left->x[left->n] = cx;
				left->z[left->n] = cz;
				left->n++;
			}

			if (right->n < kAvPxWallPieceCorners)
			{
				right->x[right->n] = cx;
				right->z[right->n] = cz;
				right->n++;
			}
		}
	}

	return left->n >= 3 && right->n >= 3;
}

// ONE FOOT STANDING ON A STRETCH: which of the feet given (its turn in their list), and from and to along the edge, mm from the edge's first end
struct AvPxWallStanding
{
	int foot = -1;
	double from = 0.0, to = 0.0;
};

// HOW MUCH OF A STRETCH OF AN EDGE IS OPEN (rule 4): the edge from (ax, az) to (bx, bz) seen from above, the stretch s0 to s1 mm along it from (ax, az); the
// feet given stand on it where they lie along its line within the root of 2 at both ends of the stretch each shares with it. Gives the open length (mm) and,
// in *standing, how many of the feet stand on some of it (in *doors, how many of those are doors'), and in *stands each of them with where it stands
inline double AvPxWalls_OpenAlong(double ax, double az, double bx, double bz, double s0, double s1, std::vector<AvPxWallFoot> const &feet, int *standing = nullptr, int *doors = nullptr,
	std::vector<AvPxWallStanding> *stands = nullptr)
{
	double const length = sqrt((bx - ax) * (bx - ax) + (bz - az) * (bz - az));
	std::vector<std::pair<double, double> > blocked;

	if (standing) { *standing = 0; }
	if (doors) { *doors = 0; }
	if (stands) { stands->clear(); }

	if (!(length > 0.0) || !(s1 > s0))
	{
		return 0.0;
	}

	double const ux = (bx - ax) / length, uz = (bz - az) / length;

	for (size_t i = 0; i < feet.size(); i++)
	{
		AvPxWallFoot const &f = feet[i];
		double const fx = f.x1 - f.x0, fz = f.z1 - f.z0, flen = sqrt(fx * fx + fz * fz);

		if (!(flen > 0.0))
		{
			continue;
		}

		// the foot's two ends along the edge, and the part of the stretch they cover
		double const t0 = (f.x0 - ax) * ux + (f.z0 - az) * uz, t1 = (f.x1 - ax) * ux + (f.z1 - az) * uz;
		double const lo = std::max(s0, std::min(t0, t1)), hi = std::min(s1, std::max(t0, t1));

		if (!(hi > lo))
		{
			continue;
		}

		// both ends of that shared stretch within the rounding of the foot's line
		bool onItsLine = true;   // (not "near": the Windows headers make that word nothing)

		for (int k = 0; k < 2 && onItsLine; k++)
		{
			double const s = k == 0 ? lo : hi, px = ax + s * ux - f.x0, pz = az + s * uz - f.z0;

			onItsLine = fabs(px * fz - pz * fx) / flen <= kAvPxWallAlongEdge;
		}

		if (onItsLine)
		{
			blocked.push_back(std::make_pair(lo, hi));

			if (standing) { (*standing)++; }
			if (doors && f.door) { (*doors)++; }
			if (stands) { stands->push_back(AvPxWallStanding{ (int)i, lo, hi }); }
		}
	}

	std::sort(blocked.begin(), blocked.end());

	double open = 0.0, reached = s0;

	for (std::pair<double, double> const &b : blocked)
	{
		open += std::max(0.0, b.first - reached);
		reached = std::max(reached, b.second);
	}

	return open + std::max(0.0, s1 - reached);
}

// HOW FAR A FOOT HANGS OVER THE FLOOR where it crosses, mm (0 or under: it stands on it or under it), from the floor's height there (floorY, y down)
inline double AvPxWalls_Hangs(AvPxWallFoot const &foot, double x, double z, double floorY)
{
	return floorY - AvPxWalls_FootHeightAt(foot, x, z);
}

// THE FLOATING-WALL RULE ((a3) as torn, water_floor_places.h THE PLACES' MAKER), in this one place: a face, or a stack of faces standing one on another, cuts the
// floor it is over when it stands on it (its foot at the floor to the unit), or when it closes more of the height than it leaves open under it: its hang
// over the floor LESS than its own height (from its lowest foot to its highest top). A wall 2.4 m tall floating 5 mm cuts; a lamp box 0.3 m tall 2.5 m up does not
inline bool AvPxWalls_StackCuts(double hangs, double tall)
{
	return hangs <= kAvPxWallOnTheFloor || hangs < tall;
}

// A WALL FACE'S TOP OVER A POINT OF ITS LINE: the height of the face's upper edge (y down: the smallest y of the face there) over the point of the face's own
// line, seen from above, nearest (x, z); the face's line runs (dirX, dirZ) (a way of length 1). Held to the face's ends. For a face whose top is not level (a
// wall under a stair, one triangle of a wall cut corner to corner) this is the top there, not its highest corner. The caller asks it at a stretch's two ends
// and takes the lower: the face is convex, so its upper edge between them is at that height or over it, and it stands for certain to there
inline double AvPxWalls_TopAt(AvPxWallFace const &f, double x, double z, double dirX, double dirZ)
{
	double lowest = 1.0e300, highest = -1.0e300;

	for (int k = 0; k < f.corners && k < kAvPxWallCorners; k++)
	{
		double const t = (f.x[k] - x) * dirX + (f.z[k] - z) * dirZ;

		lowest = std::min(lowest, t);
		highest = std::max(highest, t);
	}

	double const at = std::max(lowest, std::min(highest, 0.0));   // (the point's own place along the line is 0; held to the face's ends)
	double top = 1.0e300;

	for (int k = 0; k < f.corners && k < kAvPxWallCorners; k++)
	{
		int const j = (k + 1) % f.corners;
		double const tk = (f.x[k] - x) * dirX + (f.z[k] - z) * dirZ, tj = (f.x[j] - x) * dirX + (f.z[j] - z) * dirZ;

		if (fabs(tj - tk) <= kAvPxWallTouch)
		{
			top = fabs(tk - at) <= kAvPxWallTouch ? std::min(top, std::min(f.y[k], f.y[j])) : top;   // (an upright edge of the face: its upper corner there)
		}
		else if (at >= std::min(tk, tj) && at <= std::max(tk, tj))
		{
			top = std::min(top, f.y[k] + (at - tk) / (tj - tk) * (f.y[j] - f.y[k]));
		}
	}

	return top;
}

#endif
