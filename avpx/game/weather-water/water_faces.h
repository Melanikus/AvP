// water_faces.h: THE FALLS OF THE ONE WATER SURFACE, AND THE WAY OUT OF EVERY FACE. Written 2026-12-24 for the AvP port (the one water surface: the risers,
// the walls under a brink and the falls are faces of the same mesh as the floors' water).
//
// WHY. A fall was drawn by the snow stream's curtain: its own corners in its own format, its own draw, hung from a lip's place on the cells' grid and not
// from the mesh's edge, so the water on a floor and the water falling off it were two drawings that met along a line. Here a fall is ROWS OF THE SAME MESH,
// hung from the mesh's own BRINK, and the brink's corners are the floor's own (the same records): nothing can open along the brink, whatever the numbers are.
//
// WHAT, each a sum here with its rows in tests/water_faces_test.cpp. Nothing of the game is in here: the mesh is corners with a place (x, y, z; y grows
// down) and triangles, and the caller is asked three questions: the ground under a place, where the water's field sends water over an edge, and the wall
// under a brink's corner.
//   1. A BRINK is an open edge of the mesh (an edge of one triangle only) that BOTH of these say is one, each the one question it owns:
//      - THE FLOOR REALLY ENDS THERE: a little way out from the edge (kAvPxFacesProbe) there is no ground from kAvPxFacesUpReach over it down to its own
//        height (kAvPxFacesLeastDrop under it at most). An edge with ground at its own height outside (the floor going on: an edge the mesh did not close)
//        or over it (a step up) is no brink, whatever the field does there;
//      - THE WATER'S FIELD SENDS WATER OVER IT, to a place that lies lower by kAvPxFacesLeastDrop or more (the caller's answer, from the table of
//        neighbours: water_under_cover.h). The level's shape alone hangs no fall: a floor's end at a wall's foot, at the level's own end, or over ground the
//        field has no way to, is no brink, since no water ever goes over it. (Told by the shape alone, half of a level's falls fell into nothing.)
//      Risers are not made here: two edges that lie on one another seen from above are joined by the ground's own step-joining before this is called
//      (flood_snow_view.h JoinSteps, at any height for water), and are then no open edges.
//   2. A FALL hangs from each brink: a COLUMN of corners under each of the brink's corners (one column a corner, shared by the two brink edges that meet
//      there, so the sheet goes on round a bend), kAvPxFacesRows rows down to the LANDING. The landing is THE PLACE THE FIELD SENDS THAT WATER TO, by name;
//      the rows END on the level's own floor there: the highest floor under the column that lies within kAvPxFacesLandReach of that place's ground, or,
//      with none, at that place's ground. So every fall has a landing, and the one the water really goes to. The rows stand closer together at the top
//      (their heights go by the square of the row), as thrown water curves most where it leaves the brink. The corners rest on the wall under the brink:
//      plumb under it, or as far out as the caller says the wall's own face lies at that height (a wall that leans or steps out). The water surface's
//      vertex shader moves each along its way out by the film's thickness or the throw (water_film.h). The foot row is ON THE LANDING'S GROUND, which is
//      under any water standing there: the sheet cannot end above the water it lands in, whatever that water's surface does.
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
#include <initializer_list>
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
float const kAvPxFacesSidePart = 0.5f;         // ours: a side of a floor's place is asked for a brink when this much of the end's way out, or more, goes that side's way: one side
                                               // for an end along the cells' lines, both for one that runs askew (from 30 degrees off a line)
float const kAvPxFacesLandReach = 1000.0f;     // mm: a floor under a column within this of the landing place's ground is the landing's own floor (the floors' "a metre of room")

// WHERE THE FIELD SENDS THE WATER THAT GOES OVER AN EDGE, as the caller tells it: the place (the caller's own number for it; under 0 for none), and that
// place's ground, in the mesh's heights
struct AvPxFacesLanding
{
	int32_t place = -1;
	float groundY = 0.0f;
};

// THE WALL UNDER A BRINK'S CORNER, as the caller tells it: the straight pieces down its face, seen along the corner's way out. Piece i runs from out[i] at
// height y[i] to out[i + 1] at y[i + 1] (y grows down): how far out from the corner, along its way, the wall's face lies there. A plumb wall right under
// the brink is one piece with 0 at both ends
struct AvPxFacesWall
{
	int pieces = 0;
	double out[kAvPxFacesMostWallPieces + 1] = {}, y[kAvPxFacesMostWallPieces + 1] = {};
};

// WHICH WAY DOWN THE WATER OF AN EDGE GOES, by the field's table: the edge's floor is the place `own`, its floor there is edgeFloorY high (y grows down), and
// its flat way out is outX, outZ (unit). A place has four sides (0 toward +x, 1 toward -x, 2 toward +z, 3 toward -z); each side the way out looks to by
// kAvPxFacesSidePart or more is asked: slotOf(place, side, &to) says where the table passes that side's water (false for nowhere), and groundOf(place) how
// high that place's ground is. A side is a way DOWN when its place's ground lies lower than the edge's floor by kAvPxFacesLeastDrop or more. With two ways
// down the landing is the one on the side with the larger part of the way out (the flow's own larger share), and on a tie the lower ground. False, with
// *landing untouched, when no side asked is a way down: the edge's water does not fall there. landing->groundY is the place's ground as groundOf gave it
template <class SlotOf, class GroundOf>
inline bool AvPxFaces_WayDown(int32_t own, float outX, float outZ, float edgeFloorY, SlotOf slotOf, GroundOf groundOf, AvPxFacesLanding *landing)
{
	if (!landing || own < 0 || !IsRealNumberFrom(outX, -2.0f, 2.0f) || !IsRealNumberFrom(outZ, -2.0f, 2.0f) || !IsRealNumberFrom(edgeFloorY, -1.0e9f, 1.0e9f))
	{
		return false;
	}

	int const sides[2] = { outX >= 0.0f ? 0 : 1, outZ >= 0.0f ? 2 : 3 };
	float const parts[2] = { fabsf(outX), fabsf(outZ) };
	bool found = false;
	float foundPart = 0.0f;
	AvPxFacesLanding best;

	for (int k = 0; k < 2; k++)
	{
		int32_t to = -1;

		if (!(parts[k] >= kAvPxFacesSidePart) || !slotOf(own, sides[k], &to) || to < 0)
		{
			continue;
		}

		float const ground = groundOf(to);

		if (!IsRealNumberFrom(ground, -1.0e9f, 1.0e9f) || !(ground >= edgeFloorY + kAvPxFacesLeastDrop))
		{
			continue;   // a way to a place at the edge's height or over it: the water goes on there, it does not fall
		}

		if (!found || parts[k] > foundPart + 0.01f || (parts[k] >= foundPart - 0.01f && ground > best.groundY))
		{
			found = true;
			foundPart = parts[k];
			best.place = to;
			best.groundY = ground;
		}
	}

	if (found)
	{
		*landing = best;
	}

	return found;
}

// An open edge that is NO brink, handed back to the caller to count and place: its two corners, and why
struct AvPxFacesNoBrink
{
	uint32_t a = 0, b = 0;
	bool goesOn = false;   // true: the ground goes on or steps up outside it (an open edge inside the water); false: the floor ends there and the field sends no water over
};

// One corner of a fall's rows, beside the mesh's own corner
struct AvPxFallCorner
{
	uint32_t corner = 0;      // its corner in the mesh
	uint32_t brink = 0;       // the brink's corner it hangs under (a surface corner of the mesh)
	float below = 0.0f;       // how far it lies under that brink corner, mm
	int32_t landPlace = -1;   // the place the field sends this water to (the caller's own number for it)
	float landX = 0.0f, landY = 0.0f, landZ = 0.0f;   // where its column ends: a little way out from the brink's corner (where the floor was asked for), at the landing's floor
	bool hasWall = false;     // a wall stands under the brink at this column (the water may cling to it)
};

struct AvPxFacesStats
{
	long long openEdges = 0;        // open edges looked at
	long long brinks = 0;           // of those, the brinks
	long long brinkMm = 0;          // their length in all, mm, seen from above
	long long notSent = 0;          // open edges where the floor ends, that the field sends no water over to a lower place: no brink
	long long endOnThePlace = 0;    // brink corners whose column found no floor of the level near its landing place's ground, and ends at that ground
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
// tableSends(a, b, outX, outZ, edgeY, &landing): whether the water's field sends water over the open edge from corner a to corner b, whose flat way out is
// outX, outZ (unit) and whose middle is edgeY high, and where to (AvPxFacesLanding). The edge is a brink only when that place's ground lies lower than the
// edge by kAvPxFacesLeastDrop or more: asked here, of the caller's answer.
// wallUnder(x, y, z, wayX, wayZ, &wall): whether a wall stands under the brink's corner at x, y, z and looks the corner's way out, and its pieces
// (AvPxFacesWall). The rows rest on that wall at their own heights (AvPxFaces_WallOutAt, below), so on a wall that leans or steps out they lie on its face and
// not inside it. It is asked ONCE a column. A wall told with no piece, or with more than kAvPxFacesMostWallPieces, is no wall.
// mostCorners, mostIndices: the mesh's caps.
// noBrinks (may be null): the open edges that are no brink, each with its two corners and why (AvPxFacesNoBrink), for the caller to count and place (how
// long, where, at a wall's foot or not). Nothing is hung from them. An edge refused for what it is made of (an index, a place, its length) is not among them.
inline float AvPxFaces_WallOutAt(int faces, const double *out, const double *y, double atY);

template <class Corner, class Edge, class GroundUnder, class TableSends, class WallUnder>
inline void AvPxFaces_AddFalls(std::vector<Corner> *corners, std::vector<uint32_t> *indices, std::vector<Edge> const &open, GroundUnder groundUnder, TableSends tableSends, WallUnder wallUnder,
                               size_t mostCorners, size_t mostIndices, std::vector<AvPxFallCorner> *falls, AvPxFacesStats *stats,
                               std::vector<AvPxFacesNoBrink> *noBrinks = nullptr)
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

	struct AtCorner
	{
		float wayX = 0.0f, wayZ = 0.0f;   // its brink edges' ways out, added
		AvPxFacesLanding landing;        // of its brink edges' landings, the one whose ground is the lower
		bool any = false;
	};

	std::vector<Brink> brinks;
	std::unordered_map<uint32_t, AtCorner> atCorner;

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

		// THE FLOOR REALLY ENDS HERE? The ground outside, asked at the edge's middle a little way out: at the edge's height or over it, the floor goes on
		float const middleX = 0.5f * (a.x + b.x) + outX * kAvPxFacesProbe, middleZ = 0.5f * (a.z + b.z) + outZ * kAvPxFacesProbe, middleY = 0.5f * (a.y + b.y);
		float outsideY = 0.0f;
		bool const outsideLevel = groundUnder(middleX, middleZ, middleY - kAvPxFacesUpReach, &outsideY) && sound(outsideY) && outsideY <= middleY + kAvPxFacesLeastDrop;

		if (outsideLevel)
		{
			if (noBrinks)
			{
				noBrinks->push_back({ o.a, o.b, true });
			}

			continue;   // the floor goes on outside, or steps up there: no brink
		}

		// THE FIELD SENDS WATER OVER IT, to a lower place? (a place and a ground that are no numbers are no answer)
		AvPxFacesLanding landing;

		if (!tableSends(o.a, o.b, outX, outZ, middleY, &landing) || landing.place < 0 || !sound(landing.groundY) || !(landing.groundY >= middleY + kAvPxFacesLeastDrop))
		{
			stats->notSent++;

			if (noBrinks)
			{
				noBrinks->push_back({ o.a, o.b, false });
			}

			continue;
		}

		stats->brinks++;
		stats->brinkMm += (long long)length;

		brinks.push_back({ o.a, o.b, outX, outZ });

		for (uint32_t const end : { o.a, o.b })
		{
			AtCorner &at = atCorner[end];

			at.wayX += outX;
			at.wayZ += outZ;

			// (a corner two brinks meet at takes the landing whose ground is the lower: its one column is the deeper fall's)
			if (!at.any || landing.groundY > at.landing.groundY)
			{
				at.landing = landing;
				at.any = true;
			}
		}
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
			AtCorner const at = atCorner[ends[end]];
			float const addedLength = sqrtf(at.wayX * at.wayX + at.wayZ * at.wayZ);
			// (two brink edges that look opposite ways at one corner, a blade, have no way between them: the edge's own then)
			float const wayX = addedLength > 0.01f ? at.wayX / addedLength : o.outX, wayZ = addedLength > 0.01f ? at.wayZ / addedLength : o.outZ;
			float const columnX = top.x + wayX * kAvPxFacesProbe, columnZ = top.z + wayZ * kAvPxFacesProbe;
			// WHERE THE ROWS END: the level's own floor at the landing: the highest under the column that lies within a metre of the landing place's ground
			// (a ledge further over it is another floor's, passed by); with none there, the place's ground. Never at the brink's height or over it
			float const fromY = std::max(top.y + kAvPxFacesLeastDrop, at.landing.groundY - kAvPxFacesLandReach);
			float floorY = 0.0f;
			bool const onAFloor = groundUnder(columnX, columnZ, fromY, &floorY) && sound(floorY) && floorY <= at.landing.groundY + kAvPxFacesLandReach && floorY > top.y;
			float const endsAt = onAFloor ? floorY : at.landing.groundY;
			float const footY = endsAt > top.y + kAvPxFacesLeastDrop ? endsAt : top.y + kAvPxFacesLeastDrop;
			float const fall = std::min(footY - top.y, kAvPxFacesMostFall);
			AvPxFacesWall under;
			bool const wall = wallUnder(top.x, top.y, top.z, wayX, wayZ, &under) && under.pieces >= 1 && under.pieces <= kAvPxFacesMostWallPieces;

			stats->endOnThePlace += onAFloor ? 0 : 1;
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
				fallCorner.landPlace = at.landing.place;
				fallCorner.landX = columnX;
				fallCorner.landY = top.y + fall;
				fallCorner.landZ = columnZ;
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

// THE RISERS THE FIELD CARRIES (added 2026-12-29). The ground's builder joins any two floors' edges that lie on one another seen from above with a face of two
// triangles, whatever the drop between them: a stair's riser, a kerb, and also a roof's edge over the street's edge at the foot of its wall. Such a face is
// drawn from its four corners, two of the upper floor and two of the lower, so it shows the lower floor's water climbing to the upper one: under a dry roof
// over a flooded street, water up the whole wall. Whether water goes between two floors is the FIELD's to say, so the one question is asked of it:
//   a join is LAID only when the field passes water between its two edges' places AS LEVEL GROUND: both edges in ONE place (a tread and the next, a kerb:
//   the water runs over it), or two places the table passes water between as a level way. Where the table passes it as a FALL the join is NOT laid: the
//   upper edge stays a brink and the fall hangs from it (AvPxFaces_AddFalls), reading the brink's water and its landing's; a join there showed the pool at
//   the foot climbing the wall. Two places with nothing between them in the table, or an edge with no place: NOT laid, and the upper edge is asked for a
//   fall like any other open edge. What is level ground and what is a fall is the field's own line, given by the caller.
// No height is picked here and no reach: the places and the table are the field's own answers, so a change of the field changes the answers and not this.
enum { kAvPxRiserOnePlace = 0, kAvPxRiserLevel = 1, kAvPxRiserFall = 2, kAvPxRiserNoWay = 3, kAvPxRiserNoPlace = 4, kAvPxRiserNotTold = 5, kAvPxRiserNotToldTall = 6, kAvPxRiserKinds = 7 };
// what the field's table says of two places: nothing passes, water passes as over level ground, or it falls from the higher to the lower
enum { kAvPxRiserWayNone = 0, kAvPxRiserWayLevel = 1, kAvPxRiserWayFall = 2 };

// THE ONE QUESTION: upper and lower are the places of the join's two edges (under 0: none); passes(a, b) is the field's table: how water passes between
// those two places, either way (kAvPxRiserWayNone, kAvPxRiserWayLevel or kAvPxRiserWayFall)
template <class Passes>
inline int AvPxRiser_Kind(int32_t upper, int32_t lower, Passes passes)
{
	if (upper < 0 || lower < 0)
	{
		return kAvPxRiserNoPlace;
	}

	if (upper == lower)
	{
		return kAvPxRiserOnePlace;
	}

	int const way = passes(upper, lower);

	return way == kAvPxRiserWayLevel ? kAvPxRiserLevel : (way == kAvPxRiserWayFall ? kAvPxRiserFall : kAvPxRiserNoWay);
}

// A JOIN THE MESH DOES NOT TELL (no floor's triangle on one of its edges, so which side its floors lie on is not known, and no place can be asked): it is
// judged by its own height against the field's line for level ground. No taller than that, it is left laid (kAvPxRiserNotTold: a gap on a short step is
// the worse error); taller, it can be level ground between no two places, and is not laid (kAvPxRiserNotToldTall)
inline bool AvPxRiser_IsLaid(int kind)
{
	return kind == kAvPxRiserOnePlace || kind == kAvPxRiserLevel || kind == kAvPxRiserNotTold;
}

// What became of the joins: how many there were, how many of each kind, the triangles taken out. EVERY join is measured by the y its own corners span, told
// or not: the tallest laid (with its two places where they are known: a tall one can only be a fall the field has, and the log names it) and the tallest not
// laid. singles: joins of one triangle (an end the builder made one, or a join whose slanting edge is not shared by two upright triangles alone), which is
// why there are more joins here than steps the builder counted. noWayShort: joins with no way in the table that are no taller than level ground can be: a
// stair's gap between two treads' water, if there is one
struct AvPxRiserStats
{
	long long risers = 0, byKind[kAvPxRiserKinds] = { 0, 0, 0, 0, 0, 0, 0 }, trianglesDropped = 0, singles = 0, noWayShort = 0;
	double tallestLaid = 0.0, tallestNotLaid = 0.0;
	int32_t tallestLaidUpper = -1, tallestLaidLower = -1;
};

// TAKES OUT OF THE MESH THE JOINS THE FIELD DOES NOT CARRY. A join's triangles are the mesh's upright ones (steeper than kAvPxFacesUprightUp), two that share
// their slanting edge, or one where the builder made an end's two corners one. In each, the edge of least length seen from above stands at one end of the
// join: its higher corner (the smaller y) is the upper floor's, its lower the lower floor's. Each floor's place is asked a little way IN from its edge's
// middle (kAvPxFacesProbe, as a brink's is: a corner on the edge may stand on a line between cells, the floor inside it does not); which side is "in" is
// told by the mesh itself: the floor's own triangle that shares the edge lies on its floor's side.
//   levelMost: the field's own line: the most two grounds may differ and still be level ground to it (mm). Only an untold join is judged by it here.
//   placeOfEdge(x, z, y, corner): the place of the floor whose edge this is: x, z the point asked, y the edge's height at its middle as the mesh has it,
//     corner one of the edge's corners (for the floor's slope); under 0 for none. THE LOOKUP IS THE CALLER'S, in one place, so the day the field gives
//     each floor its own place the answer changes there and nothing here does. (With a lookup that finds a place within a reach of the floor's height, a
//     join in ONE place can be no taller than twice that reach.)
//   passes(a, b): AvPxRiser_Kind's.
//   openedUpper, openedLower: when given, the two edges of each join taken out, as corner pairs: the upper floor's is a floor's end, to be asked for a
//     fall like any open edge; the lower floor's is THE FOOT OF THE WALL the join stood on, and no floor's end: the caller keeps the falls from it.
// The triangles are paired in their own order (never in a map's), so the same mesh gives the same answer on every build. An index past the corners leaves
// its triangle as it is (Tao 3). The triangles kept stay in their order
template <class Corner, class PlaceOfEdge, class Passes>
inline void AvPxRiser_KeepTheCarried(std::vector<Corner> const &corners, std::vector<uint32_t> *indices, double levelMost, PlaceOfEdge placeOfEdge, Passes passes, AvPxRiserStats *stats,
                                     std::vector<std::pair<uint32_t, uint32_t> > *openedUpper = nullptr, std::vector<std::pair<uint32_t, uint32_t> > *openedLower = nullptr)
{
	AvPxRiserStats counted;

	if (stats)
	{
		*stats = counted;
	}

	if (openedUpper)
	{
		openedUpper->clear();
	}

	if (openedLower)
	{
		openedLower->clear();
	}

	if (!indices || indices->size() < 3)
	{
		return;
	}

	size_t const triangles = indices->size() / 3;
	auto const keyOf = [](uint32_t a, uint32_t b) -> uint64_t { return a < b ? ((uint64_t)a << 32) | (uint64_t)b : ((uint64_t)b << 32) | (uint64_t)a; };
	auto const flat2 = [&corners](uint32_t a, uint32_t b) -> double
	{
		double const dx = (double)corners[b].x - (double)corners[a].x, dz = (double)corners[b].z - (double)corners[a].z;
		return dx * dx + dz * dz;
	};

	// the upright triangles, and for each the place (0, 1 or 2) of the corner its standing edge starts at; and which corners an upright triangle has (so
	// the floors' triangles, far the most, are passed over without a look in the map below)
	std::vector<size_t> upright;
	std::vector<int> standing;   // by upright triangle: k, where the edge (k, k + 1) is the one that stands at an end
	std::vector<uint8_t> onAnUpright(corners.size(), 0);

	for (size_t t = 0; t < triangles; t++)
	{
		uint32_t const id[3] = { (*indices)[t * 3], (*indices)[t * 3 + 1], (*indices)[t * 3 + 2] };

		if ((size_t)id[0] >= corners.size() || (size_t)id[1] >= corners.size() || (size_t)id[2] >= corners.size())
		{
			continue;
		}

		Corner const &a = corners[id[0]], &b = corners[id[1]], &c = corners[id[2]];
		double const ux = (double)b.x - a.x, uy = (double)b.y - a.y, uz = (double)b.z - a.z, vx = (double)c.x - a.x, vy = (double)c.y - a.y, vz = (double)c.z - a.z;
		double const nx = uy * vz - uz * vy, ny = uz * vx - ux * vz, nz = ux * vy - uy * vx;
		double const length = sqrt(nx * nx + ny * ny + nz * nz);

		if (IsNaN(length) || !(length > 1.0e-6) || !(length < 1.0e30) || fabs(ny) / length >= (double)kAvPxFacesUprightUp)
		{
			continue;   // no area, or a floor
		}

		int least = 0;

		for (int k = 1; k < 3; k++)
		{
			if (flat2(id[k], id[(k + 1) % 3]) < flat2(id[least], id[(least + 1) % 3]))
			{
				least = k;
			}
		}

		upright.push_back(t);
		standing.push_back(least);
		onAnUpright[id[0]] = onAnUpright[id[1]] = onAnUpright[id[2]] = 1;
	}

	if (upright.empty())
	{
		return;
	}

	// every edge of an upright triangle that is not its standing one: who shares it. Two upright triangles and no other: the slanting edge of one join. One
	// upright and a floor's: the floor's own edge, and that floor's triangle's third corner says which side its floor lies on
	struct Shared
	{
		int uprights = 0, others = 0;
		size_t firstUpright = 0, secondUpright = 0;
		uint32_t floorsThird = 0;
	};
	std::unordered_map<uint64_t, Shared> edges;

	edges.reserve(upright.size() * 2u);

	for (size_t u = 0; u < upright.size(); u++)
	{
		size_t const t = upright[u];

		for (int k = 0; k < 3; k++)
		{
			if (k != standing[u])
			{
				Shared &e = edges[keyOf((*indices)[t * 3 + (size_t)k], (*indices)[t * 3 + (size_t)((k + 1) % 3)])];

				(e.uprights == 0 ? e.firstUpright : e.secondUpright) = u;
				e.uprights++;
			}
		}
	}

	{
		std::vector<uint8_t> isUpright(triangles, 0);

		for (size_t const t : upright)
		{
			isUpright[t] = 1;
		}

		for (size_t t = 0; t < triangles; t++)
		{
			if (isUpright[t])
			{
				continue;
			}

			for (int k = 0; k < 3; k++)
			{
				uint32_t const a = (*indices)[t * 3 + (size_t)k], b = (*indices)[t * 3 + (size_t)((k + 1) % 3)], third = (*indices)[t * 3 + (size_t)((k + 2) % 3)];

				if ((size_t)a >= corners.size() || (size_t)b >= corners.size() || (size_t)third >= corners.size() || !onAnUpright[a] || !onAnUpright[b])
				{
					continue;
				}

				auto const found = edges.find(keyOf(a, b));

				if (found != edges.end())
				{
					found->second.others++;
					found->second.floorsThird = third;
				}
			}
		}
	}

	// the joins: an upright triangle with the one that shares its slanting edge (an edge two uprights share and nothing else does), or alone. Paired in the
	// uprights' own order: the first such edge of the first triangle that has one
	std::vector<size_t> partner(upright.size(), (size_t)-1);

	for (size_t u = 0; u < upright.size(); u++)
	{
		size_t const t = upright[u];

		for (int k = 0; k < 3 && partner[u] == (size_t)-1; k++)
		{
			if (k == standing[u])
			{
				continue;
			}

			auto const found = edges.find(keyOf((*indices)[t * 3 + (size_t)k], (*indices)[t * 3 + (size_t)((k + 1) % 3)]));

			if (found == edges.end() || found->second.uprights != 2 || found->second.others != 0)
			{
				continue;
			}

			size_t const other = found->second.firstUpright == u ? found->second.secondUpright : found->second.firstUpright;

			if (other != u && partner[other] == (size_t)-1)
			{
				partner[u] = other;
				partner[other] = u;
			}
		}
	}

	std::vector<uint8_t> drop(triangles, 0), judged(upright.size(), 0);

	for (size_t u = 0; u < upright.size(); u++)
	{
		if (judged[u])
		{
			continue;
		}

		size_t const members[2] = { u, partner[u] };
		int const memberCount = partner[u] != (size_t)-1 ? 2 : 1;

		// each floor's edge: its corners (the standing edges' higher ends are the upper floor's, their lower ends the lower's; a corner on no standing edge
		// is the end the builder made one, and is both floors'), and the side its floor lies on. And the join's own height: the y its corners span
		uint32_t upperOf[4], lowerOf[4];
		int uppers = 0, lowers = 0;
		double highest = 0.0, lowest = 0.0;
		bool anyHeight = false;
		auto const add = [](uint32_t *list, int *count, uint32_t id)
		{
			for (int i = 0; i < *count; i++)
			{
				if (list[i] == id)
				{
					return;
				}
			}

			if (*count < 4)
			{
				list[(*count)++] = id;
			}
		};

		for (int m = 0; m < memberCount; m++)
		{
			size_t const t = upright[members[m]];
			int const k = standing[members[m]];
			uint32_t const a = (*indices)[t * 3 + (size_t)k], b = (*indices)[t * 3 + (size_t)((k + 1) % 3)], third = (*indices)[t * 3 + (size_t)((k + 2) % 3)];
			bool const aIsUpper = corners[a].y <= corners[b].y;   // (y grows down)

			add(upperOf, &uppers, aIsUpper ? a : b);
			add(lowerOf, &lowers, aIsUpper ? b : a);

			if (memberCount == 1)
			{
				add(upperOf, &uppers, third);   // the end made one: both floors'
				add(lowerOf, &lowers, third);
			}

			for (uint32_t const id : { a, b, third })
			{
				double const y = (double)corners[id].y;

				highest = (!anyHeight || y < highest) ? y : highest;
				lowest = (!anyHeight || y > lowest) ? y : lowest;
				anyHeight = true;
			}
		}

		judged[u] = 1;

		if (memberCount == 2)
		{
			judged[partner[u]] = 1;
		}

		double const tall = lowest - highest;
		int32_t places[2] = { -1, -1 };
		bool told = uppers == 2 && lowers == 2;

		for (int side = 0; side < 2 && told; side++)
		{
			uint32_t const a = side == 0 ? upperOf[0] : lowerOf[0], b = side == 0 ? upperOf[1] : lowerOf[1];
			auto const found = edges.find(keyOf(a, b));

			if (found == edges.end() || found->second.others < 1)
			{
				told = false;   // no floor's triangle on this edge: which side its floor lies on is not known
				break;
			}

			Corner const &ca = corners[a], &cb = corners[b], &inside = corners[found->second.floorsThird];
			double const middleX = 0.5 * ((double)ca.x + (double)cb.x), middleZ = 0.5 * ((double)ca.z + (double)cb.z), middleY = 0.5 * ((double)ca.y + (double)cb.y);
			double const alongX = (double)cb.x - (double)ca.x, alongZ = (double)cb.z - (double)ca.z, along = sqrt(alongX * alongX + alongZ * alongZ);

			if (IsNaN(along) || !(along > 1.0e-6))
			{
				told = false;
				break;
			}

			// square to the edge, toward the floor's own triangle
			double inX = -alongZ / along, inZ = alongX / along;

			if (inX * ((double)inside.x - middleX) + inZ * ((double)inside.z - middleZ) < 0.0)
			{
				inX = -inX;
				inZ = -inZ;
			}

			places[side] = placeOfEdge(middleX + inX * (double)kAvPxFacesProbe, middleZ + inZ * (double)kAvPxFacesProbe, middleY, a);
		}

		int const kind = told ? AvPxRiser_Kind(places[0], places[1], passes) : (tall > levelMost ? (int)kAvPxRiserNotToldTall : (int)kAvPxRiserNotTold);

		counted.risers++;
		counted.byKind[kind]++;
		counted.singles += memberCount == 1 ? 1 : 0;

		if (AvPxRiser_IsLaid(kind))
		{
			if (tall > counted.tallestLaid)
			{
				counted.tallestLaid = tall;
				counted.tallestLaidUpper = told ? places[0] : -1;
				counted.tallestLaidLower = told ? places[1] : -1;
			}

			continue;
		}

		counted.tallestNotLaid = tall > counted.tallestNotLaid ? tall : counted.tallestNotLaid;
		counted.noWayShort += (kind == kAvPxRiserNoWay && !(tall > levelMost)) ? 1 : 0;

		for (int m = 0; m < memberCount; m++)
		{
			drop[upright[members[m]]] = 1;
			counted.trianglesDropped++;
		}

		if (uppers == 2 && lowers == 2)
		{
			if (openedUpper)
			{
				openedUpper->push_back({ upperOf[0], upperOf[1] });
			}

			if (openedLower)
			{
				openedLower->push_back({ lowerOf[0], lowerOf[1] });
			}
		}
	}

	if (counted.trianglesDropped > 0)
	{
		std::vector<uint32_t> kept;

		kept.reserve(indices->size());

		for (size_t t = 0; t < triangles; t++)
		{
			if (!drop[t])
			{
				kept.insert(kept.end(), indices->begin() + (std::ptrdiff_t)(t * 3), indices->begin() + (std::ptrdiff_t)(t * 3 + 3));
			}
		}

		kept.insert(kept.end(), indices->begin() + (std::ptrdiff_t)(triangles * 3), indices->end());   // (indices past the last whole triangle, if any, stay)
		indices->swap(kept);
	}

	if (stats)
	{
		*stats = counted;
	}
}

#endif
