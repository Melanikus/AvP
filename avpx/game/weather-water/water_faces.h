// water_faces.h: THE FALLS OF THE ONE WATER SURFACE, AND THE WAY OUT OF EVERY FACE. Written 2026-12-24 for the AvP port (the one water surface: the risers,
// the walls under a brink and the falls are faces of the same mesh as the floors' water).
//
// WHY (asked for in these words, relayed 2026-12-24: "we need to unify a single shader for falling walls, ground and specially a covered+uncovered ground
// shader"). A fall was drawn by the snow stream's curtain: its own corners in its own format, its own draw, hung from a lip's place on the cells' grid and not
// from the mesh's edge, so the water on a floor and the water falling off it were two drawings that met along a line. Here a fall is ROWS OF THE SAME MESH,
// hung from the mesh's own BRINK, and the brink's corners are the floor's own (the same records): nothing can open along the brink, whatever the numbers are.
//
// WHAT, each a sum here with its rows in tests/water_faces_test.cpp. Nothing of the game is in here: the mesh is corners with a place (x, y, z; y grows
// down) and triangles, and the level is asked two questions through the caller.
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
// wallUnder(x, y, z): whether a wall stands under the brink at this place.
// restOut(x, y, z, wayX, wayZ, below): how far out from the brink corner at x, y, z, along its way out, the wall's own face lies `below` under it (0 for a
// plumb wall or none): the rows rest on a wall that leans or steps out, and not inside it.
// lowestY: where a column with no ground under it ends. mostCorners, mostIndices: the mesh's caps.
template <class Corner, class Edge, class GroundUnder, class WallUnder, class RestOut>
inline void AvPxFaces_AddFalls(std::vector<Corner> *corners, std::vector<uint32_t> *indices, std::vector<Edge> const &open, GroundUnder groundUnder, WallUnder wallUnder, RestOut restOut,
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
			bool const wall = wallUnder(top.x, top.y, top.z);

			stats->noLanding += lands ? 0 : 1;
			stats->columns++;
			first[end] = (uint32_t)falls->size();
			columnOf[ends[end]] = first[end];

			for (int row = 1; row <= kAvPxFacesRows; row++)
			{
				float const share = (float)row / (float)kAvPxFacesRows;
				Corner under = top;
				AvPxFallCorner fallCorner;

				under.y = top.y + fall * share * share;

				// where the wall's own face lies at this height, out from the brink (0: plumb under it), held to what a wall can lean
				float const leans = restOut(top.x, top.y, top.z, wayX, wayZ, under.y - top.y);
				float const rests = (IsNaN(leans) || !(leans > 0.0f)) ? 0.0f : (leans < kAvPxFacesMostLean ? leans : kAvPxFacesMostLean);

				under.x = top.x + wayX * rests;
				under.z = top.z + wayZ * rests;
				fallCorner.corner = (uint32_t)corners->size();
				fallCorner.brink = ends[end];
				fallCorner.below = under.y - top.y;
				fallCorner.landX = columnX;
				fallCorner.landY = top.y + fall;
				fallCorner.landZ = columnZ;
				fallCorner.hasLanding = lands;
				fallCorner.hasWall = wall;
				corners->push_back(under);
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

// HOW FAR OUT A WALL'S FACE LIES AT A HEIGHT, from the straight pieces down it (the build-up's walk, avpx_weather_buildup.h AvPxBuildUp_WallDown: piece i runs
// from out[i] at height y[i] to out[i + 1] at y[i + 1], y growing down, `faces` of them). Over the wall's top it is the top's; under its last piece, the last
// piece's end (water that has left the wall's foot falls on from there). 0 for a wall of no pieces, a height or a list that is not sound. This is what the
// falls' restOut answers with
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
