// water_faces.h: THE FALLS OF THE ONE WATER SURFACE, AND THE WAY OUT OF EVERY FACE. Written 2026-12-24 for the AvP port (the one water surface: the risers,
// the walls under a brink and the falls are faces of the same mesh as the floors' water).
//
// WHY (asked for in these words, relayed 2026-12-24: "we need to unify a single shader for falling walls, ground and specially a covered+uncovered ground
// shader"). A fall was drawn by the snow stream's curtain: its own corners in its own format, its own draw, hung from a lip's place on the cells' grid and not
// from the mesh's edge, so the water on a floor and the water falling off it were two drawings that met along a line. Here a fall is ROWS OF THE SAME MESH,
// hung from the mesh's own BRINK, and the brink's corners are the floor's own (the same records): nothing can open along the brink, whatever the numbers are.
//
// WHAT, each a sum here with its rows in tests/water_faces_test.cpp. Nothing of the game is in here: the mesh is corners with a place (x, y, z; y grows
// down) and triangles, and the level is asked two questions through the caller: the ground under a place, and the wall under a brink's corner.
//   1. A BRINK is an open edge of the mesh (an edge of one triangle only) whose outside is LOWER: a little way out from it (kAvPxFacesProbe) there is no
//      ground from kAvPxFacesUpReach over the edge down to its own height (kAvPxFacesLeastDrop under it at most): the ground there is lower, or there is
//      none. An edge with ground at its own height outside (the floor going on) or over it (a step up, a wall with its top) is no brink. Risers are not made here: two edges that lie on one another seen from above are joined by the
//      ground's own step-joining before this is called (flood_snow_view.h JoinSteps, at any height for water), and are then no open edges.
//   2. A FALL hangs from each brink: a COLUMN of corners under each of the brink's corners (one column a corner, shared by the two brink edges that meet
//      there, so the sheet goes on round a bend), kAvPxFacesRows rows down to the LANDING: the ground under the column, or, with none, the lowest height the
//      caller gives (water that leaves the level). The rows stand closer together at the top (their heights go by the square of the row), as thrown water
//      curves most where it leaves the brink. The corners rest on the wall under the brink: plumb under it, or as far out as the caller says the wall's own
//      face lies at that height (a wall that leans or steps out). The water surface's vertex shader moves each along its way out by the film's thickness or
//      the throw (water_film.h). The foot row is ON THE LANDING'S GROUND, which is under any water standing there: the sheet cannot end
//      above the water it lands in, whatever that water's surface does.
//   3. THE WAY OUT of every face, for each corner of the mesh (0, 0 for a plain floor's): the flat way the face at this corner looks, its length the face's
//      own slope (1 for an upright one). Told from the mesh itself, by the triangles that stand steeper than kAvPxFacesUprightUp (the risers' and the falls';
//      a floor is never laid that steep), each added to its three corners by the ANGLE it has at that corner (a face is two or more triangles, and how many of them meet at a
//      corner is the mesh's accident, not the face's): so a corner on two faces carries the way between them, and no list of "which
//      corners are a face's" has to be kept in step with the mesh.
//
// A LEVEL IS OUTSIDE INPUT (Tao 3): the mesh comes from a level's polygons. Every index is checked before it is used, an edge of no length makes no fall,
// a place that is no number makes none (told by its bits: the game is built with /fp:fast), the falls stop at the caller's caps (counted, never silently),
// and a fall is no taller than kAvPxFacesMostFall.

#ifndef WATER_FACES_H
#define WATER_FACES_H

#include <math.h>
#include <stddef.h>
#include <stdint.h>

#include <algorithm>
#include <unordered_map>
#include <utility>
#include <vector>

#include "real_numbers.h"

int const kAvPxFacesRows = 6;                  // rows a fall has under its brink (ours: as the curtain it replaces)
float const kAvPxFacesProbe = 120.0f;          // mm, ours: how far out from a brink's edge the ground outside is asked for (past a film and a wall's thickness of skin, inside the next cell)
float const kAvPxFacesUpReach = 3000.0f;       // mm, ours: ground outside an edge from this much OVER it down to its own height means the floor goes on or steps up there: no brink
float const kAvPxFacesLeastDrop = 5.0f;        // mm: ground this much under an edge, or more, makes it a brink (the ground's own seam height: less is the same floor going on)
float const kAvPxFacesMostFall = 100000.0f;    // mm, ours: no fall is taller (100 m; past any level's own height)
float const kAvPxFacesUprightUp = 0.26f;       // a triangle whose normal's up share is under this is a face's (75 degrees from flat, as the water's pixels tell a step's side)
float const kAvPxFacesMostLean = 5000.0f;      // mm, ours: a row rests no further out from under its brink than this, whatever the wall under it is said to do
float const kAvPxFacesLeastEdge = 1.0f;        // mm: a shorter edge hangs no fall (seen from above)
int const kAvPxFacesMostWallPieces = 4;        // the straight pieces a wall under a brink is told by, at most (as the build-up's walk down a wall gives: kAvPxWallDownMostFaces)
float const kAvPxFacesLeastShare = 0.3f;       // a wall is a corner's when this much of the corner's way out, or more, goes the wall's own way (as the build-up's walk takes a wall for a lip)
float const kAvPxFacesHand = 100.0f;           // mm, ours: a wall's face this near a brink's edge, seen from above, stands AT the brink (the measure below)
float const kAvPxFacesWallRises = 50.0f;       // mm: a wall rises at a brink when its top is this much over it, or more (as a wall's foot is told: snow_area.h kWallLeast)
float const kAvPxFacesWallUpright = 0.17f;     // a polygon whose normal's up share is under this is a wall (10 degrees from upright, as a wall's foot is told)

// THE WALL UNDER A BRINK'S CORNER, as the caller tells it: the straight pieces down its face, seen along the corner's way out. Piece i runs from out[i] at
// height y[i] to out[i + 1] at y[i + 1] (y grows down): how far out from the corner, along its way, the wall's face lies there. A plumb wall right under
// the brink is one piece with 0 at both ends
struct AvPxFacesWall
{
	int pieces = 0;
	double out[kAvPxFacesMostWallPieces + 1] = {}, y[kAvPxFacesMostWallPieces + 1] = {};
};

// One corner of a fall's rows, beside the mesh's own corner
struct AvPxFallCorner
{
	uint32_t corner = 0;      // its corner in the mesh
	uint32_t brink = 0;       // the brink's corner it hangs under (a surface corner of the mesh)
	float below = 0.0f;       // how far it lies under that brink corner, mm
	float landX = 0.0f, landY = 0.0f, landZ = 0.0f;   // the landing's point: a little way out from the brink (where the ground was asked for), at the ground's height (or the lowest height, with no ground)
	bool hasLanding = false;  // false: the water leaves the level here
	bool hasWall = false;     // a wall stands under the brink at this column (the water may cling to it)
};

struct AvPxFacesStats
{
	long long openEdges = 0;        // open edges looked at
	long long brinks = 0;           // of those, the brinks
	long long brinkMm = 0;          // their length in all, mm, seen from above
	long long noLanding = 0;        // brink corners with no ground under their column
	long long onWalls = 0;          // brink corners with a wall under them (their rows rest on it)
	long long columns = 0;          // columns made (one a brink corner)
	long long corners = 0;          // corners added
	long long triangles = 0;        // triangles added
	long long capped = 0;           // brinks left with no fall for the caller's caps
	long long refused = 0;          // edges left out for a place that is no number, an index past the corners, or no length
	long long faceTriangles = 0;    // triangles told to be a face's when the ways out are worked out
};

// THE FALLS. corners: the mesh's (anything with x, y, z as floats; a new corner is a copy of its brink's with its own place). indices: its triangles.
// open: the mesh's open edges (anything with a, b in its triangle's order, and `triangle`, the place of that triangle's first index).
// A fall's triangles are made with their FRONT toward the low side, as the steps' skirts are (flood_snow_view.h JoinSteps says why the order holds whichever way
// the ground is wound: an open edge is directed with its own floor on one fixed side).
// groundUnder(x, z, underY, &y): the highest ground at x, z that lies under underY (y grows down: the least y that is more than underY); false for none.
// wallUnder(x, y, z, wayX, wayZ, &wall): whether a wall stands under the brink's corner at x, y, z and looks the corner's way out, and its pieces
// (AvPxFacesWall). The rows rest on that wall at their own heights (AvPxFaces_WallOutAt, below), so on a wall that leans or steps out they lie on its face and
// not inside it. It is asked ONCE a column. A wall told with no piece, or with more than kAvPxFacesMostWallPieces, is no wall.
// lowestY: where a column with no ground under it ends. mostCorners, mostIndices: the mesh's caps.
inline float AvPxFaces_WallOutAt(int faces, const double *out, const double *y, double atY);

template <class Corner, class Edge, class GroundUnder, class WallUnder>
inline void AvPxFaces_AddFalls(std::vector<Corner> *corners, std::vector<uint32_t> *indices, std::vector<Edge> const &open, GroundUnder groundUnder, WallUnder wallUnder,
                               float lowestY, size_t mostCorners, size_t mostIndices, std::vector<AvPxFallCorner> *falls, AvPxFacesStats *stats)
{
	if (!corners || !indices || !falls || !stats)
	{
		return;
	}

	size_t const had = corners->size();
	std::unordered_map<uint32_t, uint32_t> columnOf;   // a brink corner's column: the place in `falls` of its first row

	struct Brink
	{
		uint32_t a, b;
		float outX, outZ;   // its flat way out, unit
	};

	std::vector<Brink> brinks;
	std::unordered_map<uint32_t, std::pair<float, float> > wayOf;   // for each brink corner: its brink edges' ways out, added

	auto sound = [](float v) { return IsRealNumber(v) && v >= -1.0e9f && v <= 1.0e9f; };

	for (Edge const &o : open)
	{
		stats->openEdges++;

		if ((size_t)o.a >= had || (size_t)o.b >= had || o.a == o.b || o.triangle + 2 >= indices->size())
		{
			stats->refused++;
			continue;
		}

		// the triangle's third corner says which side is inside
		uint32_t third = o.a;

		for (size_t e = 0; e < 3; e++)
		{
			uint32_t const id = (*indices)[o.triangle + e];

			if (id != o.a && id != o.b)
			{
				third = id;
			}
		}

		if ((size_t)third >= had || third == o.a || third == o.b)
		{
			stats->refused++;
			continue;
		}

		Corner const a = (*corners)[o.a], b = (*corners)[o.b], c = (*corners)[third];

		if (!sound(a.x) || !sound(a.y) || !sound(a.z) || !sound(b.x) || !sound(b.y) || !sound(b.z) || !sound(c.x) || !sound(c.z))
		{
			stats->refused++;
			continue;
		}

		float const ex = b.x - a.x, ez = b.z - a.z, length = sqrtf(ex * ex + ez * ez);

		if (IsNaN(length) || !(length >= kAvPxFacesLeastEdge))
		{
			stats->refused++;
			continue;
		}

		// the flat way out: square to the edge, away from the triangle's third corner
		float outX = ez / length, outZ = -ex / length;

		if ((c.x - a.x) * outX + (c.z - a.z) * outZ > 0.0f)
		{
			outX = -outX;
			outZ = -outZ;
		}

		// the ground outside, asked at the edge's middle a little way out: lower than the edge there, or none, makes it a brink
		float const middleX = 0.5f * (a.x + b.x) + outX * kAvPxFacesProbe, middleZ = 0.5f * (a.z + b.z) + outZ * kAvPxFacesProbe, middleY = 0.5f * (a.y + b.y);
		float outsideY = 0.0f;
		bool const outsideLevel = groundUnder(middleX, middleZ, middleY - kAvPxFacesUpReach, &outsideY) && sound(outsideY) && outsideY <= middleY + kAvPxFacesLeastDrop;

		if (outsideLevel)
		{
			continue;   // the floor goes on outside, or steps up there: no brink
		}

		stats->brinks++;
		stats->brinkMm += (long long)length;

		brinks.push_back({ o.a, o.b, outX, outZ });
		wayOf[o.a].first += outX;
		wayOf[o.a].second += outZ;
		wayOf[o.b].first += outX;
		wayOf[o.b].second += outZ;
	}

	// the falls, once every brink is known: a column stands the way its CORNER looks (between its two brink edges at a bend), not the way of whichever edge came first
	for (Brink const &o : brinks)
	{
		// the two columns, each made once for its brink corner
		uint32_t const ends[2] = { o.a, o.b };
		uint32_t first[2] = { 0, 0 };
		bool made = true;

		for (int end = 0; end < 2 && made; end++)
		{
			auto const known = columnOf.find(ends[end]);

			if (known != columnOf.end())
			{
				first[end] = known->second;
				continue;
			}

			if (corners->size() + (size_t)kAvPxFacesRows > mostCorners)
			{
				made = false;
				break;
			}

			Corner const top = (*corners)[ends[end]];
			std::pair<float, float> const added = wayOf[ends[end]];
			float const addedLength = sqrtf(added.first * added.first + added.second * added.second);
			// (two brink edges that look opposite ways at one corner, a blade, have no way between them: the edge's own then)
			float const wayX = addedLength > 0.01f ? added.first / addedLength : o.outX, wayZ = addedLength > 0.01f ? added.second / addedLength : o.outZ;
			float const columnX = top.x + wayX * kAvPxFacesProbe, columnZ = top.z + wayZ * kAvPxFacesProbe;
			float landY = 0.0f;
			bool const lands = groundUnder(columnX, columnZ, top.y + kAvPxFacesLeastDrop, &landY) && sound(landY) && landY > top.y;
			float const footY = lands ? landY : (sound(lowestY) && lowestY > top.y ? lowestY : top.y + kAvPxFacesLeastDrop);
			float const fall = std::min(footY - top.y, kAvPxFacesMostFall);
			AvPxFacesWall under;
			bool const wall = wallUnder(top.x, top.y, top.z, wayX, wayZ, &under) && under.pieces >= 1 && under.pieces <= kAvPxFacesMostWallPieces;

			stats->noLanding += lands ? 0 : 1;
			stats->onWalls += wall ? 1 : 0;
			stats->columns++;
			first[end] = (uint32_t)falls->size();
			columnOf[ends[end]] = first[end];

			for (int row = 1; row <= kAvPxFacesRows; row++)
			{
				float const share = (float)row / (float)kAvPxFacesRows;
				Corner hung = top;
				AvPxFallCorner fallCorner;

				hung.y = top.y + fall * share * share;

				// where the wall's own face lies at this height, out from the brink (0: plumb under it, and with no wall), held to what a wall can lean
				float const leans = wall ? AvPxFaces_WallOutAt(under.pieces, under.out, under.y, (double)hung.y) : 0.0f;
				float const rests = (IsNaN(leans) || !(leans > 0.0f)) ? 0.0f : (leans < kAvPxFacesMostLean ? leans : kAvPxFacesMostLean);

				hung.x = top.x + wayX * rests;
				hung.z = top.z + wayZ * rests;
				fallCorner.corner = (uint32_t)corners->size();
				fallCorner.brink = ends[end];
				fallCorner.below = hung.y - top.y;
				fallCorner.landX = columnX;
				fallCorner.landY = top.y + fall;
				fallCorner.landZ = columnZ;
				fallCorner.hasLanding = lands;
				fallCorner.hasWall = wall;
				corners->push_back(hung);
				falls->push_back(fallCorner);
				stats->corners++;
			}
		}

		if (!made || indices->size() + (size_t)kAvPxFacesRows * 6u > mostIndices)
		{
			stats->capped++;
			continue;
		}

		// the sheet between the two columns, a square a row, its front toward the low side: the order of a step's skirt, with the brink as the high edge
		for (int row = 0; row < kAvPxFacesRows; row++)
		{
			uint32_t const ia = row == 0 ? o.a : (*falls)[first[0] + (size_t)row - 1u].corner, ib = row == 0 ? o.b : (*falls)[first[1] + (size_t)row - 1u].corner;
			uint32_t const ja = (*falls)[first[0] + (size_t)row].corner, jb = (*falls)[first[1] + (size_t)row].corner;
			uint32_t const square[6] = { ia, jb, ib, ia, ja, jb };

			indices->insert(indices->end(), square, square + 6);
			stats->triangles += 2;
		}
	}
}

// A WALL'S PIECES, TURNED TO A CORNER'S WAY. The level tells a wall by how far out each piece lies from the wall's own top edge's line, along the wall's own
// flat way out (wallOutX, wallOutZ, unit; edgeX, edgeZ: a point of that line). A fall's rows lie along their CORNER's way out (wayX, wayZ, unit), from the
// CORNER (x, z): at a bend that way lies between two walls, and a corner may stand a little in from the wall's line or out past it. So each piece's "out" is
// turned: less how far the corner itself stands out from the line, over the share of the corner's way that goes the wall's way. A corner out past the wall's
// face gets pieces under 0 there, which the falls hold to 0: its rows hang plumb in front of the wall. False, and *wall untouched, for a wall that looks too
// far from the corner's way (kAvPxFacesLeastShare), for no pieces or more than kAvPxFacesMostWallPieces, or for a number that is none
inline bool AvPxFaces_WallAlongWay(int pieces, const double *out, const double *y, double edgeX, double edgeZ, double wallOutX, double wallOutZ, double x, double z, double wayX, double wayZ,
                                   AvPxFacesWall *wall)
{
	if (!wall || !out || !y || pieces < 1 || pieces > kAvPxFacesMostWallPieces)
	{
		return false;
	}

	double const share = wayX * wallOutX + wayZ * wallOutZ;
	double const cornerOut = (x - edgeX) * wallOutX + (z - edgeZ) * wallOutZ;

	if (IsNaN(share) || !(share >= (double)kAvPxFacesLeastShare) || !(share <= 1.0e3) || !IsRealNumberFrom(cornerOut, -1.0e9, 1.0e9))
	{
		return false;
	}

	for (int i = 0; i <= pieces; i++)
	{
		if (!IsRealNumberFrom(out[i], -1.0e9, 1.0e9) || !IsRealNumberFrom(y[i], -1.0e9, 1.0e9))
		{
			return false;
		}
	}

	wall->pieces = pieces;

	for (int i = 0; i <= pieces; i++)
	{
		wall->out[i] = (out[i] - cornerOut) / share;
		wall->y[i] = y[i];
	}

	return true;
}

// THE BRINK OF A FALL'S SHEET: the two corners of the brink the sheet-th sheet made by AvPxFaces_AddFalls hangs from (in the order they were made; indicesBefore:
// how many indices the mesh had before the call). Each sheet is kAvPxFacesRows squares of six indices, and its first square starts { the brink's a, the row
// under b, the brink's b }: this reads that, so no caller has to know the order. False past the last sheet
inline bool AvPxFaces_BrinkOfSheet(std::vector<uint32_t> const &indices, size_t indicesBefore, size_t sheet, uint32_t *a, uint32_t *b)
{
	size_t const each = (size_t)kAvPxFacesRows * 6u;

	if (!a || !b || indicesBefore > indices.size() || sheet >= (indices.size() - indicesBefore) / each)
	{
		return false;
	}

	*a = indices[indicesBefore + sheet * each];
	*b = indices[indicesBefore + sheet * each + 2u];
	return true;
}

// A WALL RISING AT A BRINK: A MEASURE, for the log, and no part of how a fall is made. A floor's end at the foot of a wall is no brink, and the caller leaves
// those edges out by the level's list of wall feet; a foot that list MISSED is then a fall hung down the back of a wall. This tells it another way, from the
// level's polygons themselves: whether the polygon p (anything with `corners` and x, y, z as whole mm; y grows down) is a wall (near upright), runs along the
// brink's edge from a to b (its face within 45 degrees of square to the edge's line), has the edge's middle within kAvPxFacesHand of its plane seen from above
// and within its own stretch along that plane, and RISES there: its top kAvPxFacesWallRises or more over the middle, its bottom no higher than a hand over
// it (a wall standing at this floor, not a lintel over a doorway). A polygon's stretch and heights are its box's, so a wall that is a triangle counts a little
// wide: good enough for a count that should be 0
template <class Polygon>
inline bool AvPxFaces_WallRisesAt(Polygon const &p, int mostCorners, float ax, float ay, float az, float bx, float by, float bz)
{
	if (p.corners < 3 || p.corners > mostCorners || !IsRealNumber(ax) || !IsRealNumber(ay) || !IsRealNumber(az) || !IsRealNumber(bx) || !IsRealNumber(by) || !IsRealNumber(bz))
	{
		return false;
	}

	double const ex = (double)bx - ax, ez = (double)bz - az, edge = sqrt(ex * ex + ez * ez);

	if (IsNaN(edge) || !(edge >= (double)kAvPxFacesLeastEdge) || !(edge < 1.0e9))
	{
		return false;
	}

	// the polygon's normal, by the sum over its edges (Newell's: sound for any flat polygon, whichever corner comes first)
	double nx = 0.0, ny = 0.0, nz = 0.0;

	for (int i = 0; i < p.corners; i++)
	{
		int const j = (i + 1) % p.corners;

		nx += ((double)p.y[i] - (double)p.y[j]) * ((double)p.z[i] + (double)p.z[j]);
		ny += ((double)p.z[i] - (double)p.z[j]) * ((double)p.x[i] + (double)p.x[j]);
		nz += ((double)p.x[i] - (double)p.x[j]) * ((double)p.y[i] + (double)p.y[j]);
	}

	double const whole = sqrt(nx * nx + ny * ny + nz * nz), flat = sqrt(nx * nx + nz * nz);

	if (IsNaN(whole) || !(whole > 1.0e-6) || !(flat > 1.0e-6) || fabs(ny) > (double)kAvPxFacesWallUpright * whole)
	{
		return false;   // no area, or no wall
	}

	double const faceX = nx / flat, faceZ = nz / flat;

	if (fabs(faceX * ex + faceZ * ez) > 0.7071 * edge)
	{
		return false;   // it stands across the brink (a pillar's side, a wall the brink runs into), not along it
	}

	double const mx = 0.5 * ((double)ax + bx), my = 0.5 * ((double)ay + by), mz = 0.5 * ((double)az + bz);

	if (fabs((mx - (double)p.x[0]) * faceX + (mz - (double)p.z[0]) * faceZ) > (double)kAvPxFacesHand)
	{
		return false;
	}

	// along the wall's own line seen from above, and its heights
	double const at = -(mx - (double)p.x[0]) * faceZ + (mz - (double)p.z[0]) * faceX;
	double least = 0.0, most = 0.0, top = (double)p.y[0], bottom = (double)p.y[0];

	for (int i = 1; i < p.corners; i++)
	{
		double const here = -((double)p.x[i] - (double)p.x[0]) * faceZ + ((double)p.z[i] - (double)p.z[0]) * faceX;

		least = here < least ? here : least;
		most = here > most ? here : most;
		top = (double)p.y[i] < top ? (double)p.y[i] : top;
		bottom = (double)p.y[i] > bottom ? (double)p.y[i] : bottom;
	}

	return at >= least && at <= most && top <= my - (double)kAvPxFacesWallRises && bottom >= my - (double)kAvPxFacesHand;
}

// HOW FAR OUT A WALL'S FACE LIES AT A HEIGHT, from the straight pieces down it (AvPxFacesWall's: piece i runs from out[i] at height y[i] to out[i + 1] at
// y[i + 1], y growing down, `faces` of them). Over the wall's top it is the top's; under its last piece, the last piece's end (water that has left the wall's
// foot falls on from there). 0 for a wall of no pieces, a height or a list that is not sound. A fall's rows rest by this
inline float AvPxFaces_WallOutAt(int faces, const double *out, const double *y, double atY)
{
	if (faces < 1 || faces > 64 || !out || !y || !IsRealNumber(atY))
	{
		return 0.0f;
	}

	for (int i = 0; i <= faces; i++)
	{
		if (!IsRealNumber(out[i]) || !IsRealNumber(y[i]))
		{
			return 0.0f;
		}
	}

	if (atY <= y[0])
	{
		return (float)out[0];
	}

	for (int i = 0; i < faces; i++)
	{
		if (atY <= y[i + 1])
		{
			double const tall = y[i + 1] - y[i];

			return (float)(tall > 0.001 ? out[i] + (out[i + 1] - out[i]) * (atY - y[i]) / tall : out[i + 1]);
		}
	}

	return (float)out[faces];
}

// THE WAY OUT OF EVERY FACE, for each corner of the mesh: outX and outZ are made as long as the corners, 0 for a corner of no face. A face is a triangle
// that stands steeper than kAvPxFacesUprightUp; its flat way is the flat part of its front's normal (winding times the cross of its edges, as the ground's
// front is told), and the length given to a corner is the face's own slope, the mean of the faces that meet there
template <class Corner>
inline void AvPxFaces_WaysOut(std::vector<Corner> const &corners, std::vector<uint32_t> const &indices, float winding, std::vector<float> *outX, std::vector<float> *outZ, AvPxFacesStats *stats)
{
	if (!outX || !outZ)
	{
		return;
	}

	outX->assign(corners.size(), 0.0f);
	outZ->assign(corners.size(), 0.0f);

	std::vector<float> slopes(corners.size(), 0.0f);
	std::vector<float> faces(corners.size(), 0.0f);   // the angles added at each corner
	float const sigma = winding < 0.0f ? -1.0f : 1.0f;

	for (size_t t = 0; t + 2 < indices.size(); t += 3)
	{
		uint32_t const ia = indices[t], ib = indices[t + 1], ic = indices[t + 2];

		if ((size_t)ia >= corners.size() || (size_t)ib >= corners.size() || (size_t)ic >= corners.size())
		{
			continue;
		}

		Corner const &a = corners[ia], &b = corners[ib], &c = corners[ic];
		double const ux = (double)b.x - a.x, uy = (double)b.y - a.y, uz = (double)b.z - a.z, vx = (double)c.x - a.x, vy = (double)c.y - a.y, vz = (double)c.z - a.z;
		double const nx = uy * vz - uz * vy, ny = uz * vx - ux * vz, nz = ux * vy - uy * vx;
		double const length = sqrt(nx * nx + ny * ny + nz * nz);

		if (IsNaN(length) || !(length > 1.0e-6) || !(length < 1.0e30))
		{
			continue;   // a triangle of no area (or of places that are no numbers) faces no way
		}

		if (fabs(ny) / length >= (double)kAvPxFacesUprightUp)
		{
			continue;   // a floor
		}

		// its front's flat part; the length of that part of a unit normal is how steep the face is (1: upright)
		float const flatX = (float)((double)sigma * nx / length), flatZ = (float)((double)sigma * nz / length);
		float const slope = sqrtf(flatX * flatX + flatZ * flatZ);

		if (stats)
		{
			stats->faceTriangles++;
		}

		// each corner takes the face by the angle the triangle has there
		uint32_t const ids[3] = { ia, ib, ic };

		for (int k = 0; k < 3; k++)
		{
			Corner const &here = corners[ids[k]], &one = corners[ids[(k + 1) % 3]], &other = corners[ids[(k + 2) % 3]];
			double const px = (double)one.x - here.x, py = (double)one.y - here.y, pz = (double)one.z - here.z, qx = (double)other.x - here.x, qy = (double)other.y - here.y, qz = (double)other.z - here.z;
			double const lengths = sqrt(px * px + py * py + pz * pz) * sqrt(qx * qx + qy * qy + qz * qz);
			double const cosine = lengths > 1.0e-9 ? (px * qx + py * qy + pz * qz) / lengths : 1.0;
			float const angle = (float)acos(cosine < -1.0 ? -1.0 : (cosine > 1.0 ? 1.0 : cosine));

			if (IsNaN(angle) || !(angle > 0.0f))
			{
				continue;
			}

			(*outX)[ids[k]] += flatX * angle;
			(*outZ)[ids[k]] += flatZ * angle;
			slopes[ids[k]] += slope * angle;
			faces[ids[k]] += angle;
		}
	}

	for (size_t i = 0; i < corners.size(); i++)
	{
		float const length = sqrtf((*outX)[i] * (*outX)[i] + (*outZ)[i] * (*outZ)[i]);

		if (IsNaN(length) || !(length > 0.0001f) || !(faces[i] > 0.0f))
		{
			(*outX)[i] = 0.0f;   // (two faces looking opposite ways at one corner have no way between them)
			(*outZ)[i] = 0.0f;
			continue;
		}

		float const slope = slopes[i] / faces[i];

		(*outX)[i] = (*outX)[i] / length * slope;
		(*outZ)[i] = (*outZ)[i] / length * slope;
	}
}

#endif
