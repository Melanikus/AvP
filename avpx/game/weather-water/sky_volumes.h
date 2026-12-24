// sky_volumes.h: THE SKY'S SHADOW VOLUMES. Written 2026-12-22 for the AvP port (the proof of "just send the stuff we need with the whole thing cut from stencil/carmack's
// reverse in 3d creating the snow areas": snow lies exactly where the sky reaches, decided per pixel by the stencil, not by a map's coverage). PART 1: the volumes themselves,
// built once at the level's start from the level's polygons; the draw passes (the z-fail count into the stencil, the snow drawn where it is 0) are another file's.
//
// THE IDEA. The sky is a light straight down. Under every polygon of the level, a column of its shadow reaches down: a CLOSED PRISM, the polygon on top, the same shape (its
// corners' x and z) moved straight down to a bottom, and a side between each pair of its edge's ends. A point is out of the sky's reach when it lies inside a prism; the
// stencil's z-fail count (the two-sided kind: a face that fails the depth test adds 1 going one way, and subtracts 1 going the other) counts exactly how many prisms
// the point is inside, and the snow is drawn where it is 0.
//
// WHICH POLYGONS. The level's polygons as the alien ways list them (the rain's roof maps' list). Left out, and counted: a face the game never draws (invisible: a module's
// lid), a polygon within about 10 degrees of vertical (a wall: it shadows no sky straight down), one with fewer than 3 or more than kAlienWaysMostCorners corners, and, when
// there are doorFaces, every door polygon of the main list (the main list holds a door where it stands open; the doors' faces at their SHUT place, doorFaces, take its place).
//
// HOW FAR DOWN. Only to where it matters, because the volumes' fill is the cost: to the ground under the polygon's middle (the highest drawn polygon facing up that lies more than 20 cm
// below the polygon there, of ALL the level's polygons: the snow's own floors are only the open ones, and a roof over a closed room has none of those under it) plus kBelowGround (1.5 m:
// the snow stands up to about a metre over the ground, so it must lie inside a prism under a roof), or, with no ground found, the
// polygon's own bottom plus kCapDepth (20 m) for a polygon that faces down (a roof's underside shadows what is under it). A polygon that faces up with nothing under it is the
// ground itself (or a bridge over a pit): its prism would shadow only what is below the ground, so it is left out, and counted.
//
// WHAT IT GIVES. One list of FloodSnowCorner (flood_snow_view.h: x, y, z set, the rest 0; world units, y grows down), three corners a triangle, no indices, so the renderer's
// floodSnowDecl, Fill and Draw take it as it is. Every prism is CLOSED (top, bottom and sides) and wound consistently, and the winding is the GAME'S FRONT-FACE winding seen from
// OUTSIDE: clockwise (the game's view turns the world's y, which grows down, over to a y that grows up, which is Direct3D's left-handed space, where a face is front when it is
// clockwise). In the world's numbers as stored that means each triangle's (b - a) x (c - a) points INTO the prism. (The crossing count below tests it.)
//
// CAPS (a level is hostile input), counted in Stats: at most kMostPolygons polygons used, at most kMostTriangles triangles in all (a polygon past a cap is left out whole), and
// no prism deeper than kCapDepth under its own polygon. Pure: no game state (the ground comes in through a function), so a test can reach it.
#ifndef SKY_VOLUMES_H
#define SKY_VOLUMES_H

#include <math.h>
#include <stdint.h>

#include <functional>
#include <vector>

#include "alien_ways_map.h"   // AlienWaysPolygon, kAlienWaysMostCorners
#include "flood_snow_view.h"  // FloodSnowCorner

namespace SkyVolumes
{
	static const int kMostPolygons = 8192;
	static const int kMostTriangles = 200000;
	static const float kLeastUp = 0.1736f;         // sin 10 degrees: a polygon with |up| under this is within 10 degrees of vertical, and is a wall
	static const float kBelowGround = 1500.0f;     // mm: a prism reaches this far under the ground it stands over (y grows down)
	static const float kCapDepth = 20000.0f;       // mm: a prism with no ground under it reaches this far under its own lowest corner
	static const float kLeastBelow = 200.0f;       // mm: a floor counts as under a polygon when it lies at least this much below the polygon at its middle

	// The ground under a place: the highest floor lying more than kLeastBelow below y at (x, z), its y in *groundY; false when there is none. y grows down.
	typedef std::function<bool(float x, float z, float y, float *groundY)> GroundUnder;

	// Where a polygon's plane is at (x, z) if (x, z) is inside its outline seen from above: its y (the plane worked out from the outline by Newell's sums). False when it is outside, or
	// the polygon is within 10 degrees of vertical (no plane to read a y from)
	inline bool PolygonYAt(const AlienWaysPolygon &p, float x, float z, float *y)
	{
		if (p.corners < 3 || p.corners > kAlienWaysMostCorners)
		{
			return false;
		}

		bool inside = false;
		double nx = 0.0, ny = 0.0, nz = 0.0;

		for (int k = 0, j = p.corners - 1; k < p.corners; j = k++)
		{
			const double xk = p.x[k], yk = p.y[k], zk = p.z[k], xj = p.x[j], yj = p.y[j], zj = p.z[j];

			if (((zk > z) != (zj > z)) && (x < (xj - xk) * (z - zk) / (zj - zk) + xk))
			{
				inside = !inside;
			}

			nx += (yj - yk) * (zj + zk);
			ny += (zj - zk) * (xj + xk);
			nz += (xj - xk) * (yj + yk);
		}

		const double length = sqrt(nx * nx + ny * ny + nz * nz);

		if (!inside || !(length > 0.0) || fabs(ny) / length < (double)kLeastUp)
		{
			return false;
		}

		*y = (float)((nx * p.x[0] + ny * p.y[0] + nz * p.z[0] - nx * x - nz * z) / ny);
		return true;
	}

	// The ground under a place from the level's own polygons: the highest drawn polygon that faces up (up over kLeastUp) and is no lid, lying kLeastBelow or more under y at
	// (x, z). Holds a reference to the list: it must outlive the function. A polygon is looked at once a call: the cost of a call is the list's.
	inline GroundUnder GroundFromPolygons(const std::vector<AlienWaysPolygon> &polygons)
	{
		return [&polygons](float x, float z, float y, float *groundY)
		{
			bool found = false;
			float best = 0.0f;

			for (size_t i = 0; i < polygons.size(); i++)
			{
				const AlienWaysPolygon &p = polygons[i];
				float at = 0.0f;

				if (p.invisible || p.up <= kLeastUp || !PolygonYAt(p, x, z, &at))   // (a door's face is ground when it is the shut shape in the list: a hatch that is shut is a floor)
				{
					continue;
				}

				if (at >= y + kLeastBelow && (!found || at < best))
				{
					best = at;
					found = true;
				}
			}

			*groundY = best;
			return found;
		};
	}

	struct Stats
	{
		int seen = 0;               // polygons given (the main list and the door faces)
		int invisible = 0;          // left out: not drawn by the game
		int vertical = 0;           // left out: within 10 degrees of vertical
		int badCorners = 0;         // left out: fewer than 3 or too many corners
		int openDoors = 0;          // left out: a door polygon of the main list (its shut face is in doorFaces)
		int groundOnly = 0;         // left out: faces up with nothing under it
		int degenerate = 0;         // left out: no area, or no room under it
		int used = 0;               // prisms made
		int reachGround = 0;        // of them, ending under the ground found there
		int reachCap = 0;           // of them, ending at the cap (no ground found)
		int refusedPolygons = 0;    // left out for passing kMostPolygons
		int refusedTriangles = 0;   // left out for passing kMostTriangles
		int triangles = 0;          // in the list
	};

	struct Vec3
	{
		float x, y, z;
	};

	inline Vec3 Minus(const Vec3 &a, const Vec3 &b)
	{
		Vec3 v = { a.x - b.x, a.y - b.y, a.z - b.z };
		return v;
	}

	inline Vec3 Cross(const Vec3 &a, const Vec3 &b)
	{
		Vec3 v = { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x };
		return v;
	}

	// One triangle into *out, turned round if need be so that its normal (b - a) x (c - a), in the numbers as stored, has a NEGATIVE dot with `outward` (a vector pointing out of
	// the prism there): it points in, which is clockwise from outside in the game's render space (above)
	inline void PutTriangle(std::vector<FloodSnowCorner> *out, Vec3 a, Vec3 b, Vec3 c, const Vec3 &outward)
	{
		const Vec3 n = Cross(Minus(b, a), Minus(c, a));

		if (n.x * outward.x + n.y * outward.y + n.z * outward.z > 0.0f)
		{
			const Vec3 swap = b;
			b = c;
			c = swap;
		}

		const Vec3 v[3] = { a, b, c };

		for (int k = 0; k < 3; k++)
		{
			FloodSnowCorner corner = {};

			corner.x = v[k].x;
			corner.y = v[k].y;
			corner.z = v[k].z;
			out->push_back(corner);
		}
	}

	// The twice-signed area of the polygon's outline seen from above (x, z), and whether (a, b, c) of it, by corner number, is an ear to cut: it turns the same way as the
	// outline, and no other corner is inside it
	inline float AreaXZ(const Vec3 *p, int n)
	{
		float area = 0.0f;

		for (int i = 0, j = n - 1; i < n; j = i++)
		{
			area += (p[j].x * p[i].z) - (p[i].x * p[j].z);
		}

		return area;
	}

	inline float TurnXZ(const Vec3 &a, const Vec3 &b, const Vec3 &c)
	{
		return (b.x - a.x) * (c.z - a.z) - (b.z - a.z) * (c.x - a.x);
	}

	// The top of the prism: the polygon cut into triangles (ear clipping on its outline seen from above; a polygon of at most 8 corners), appended as 3 corner numbers each to
	// *tri. A fan from corner 0 is the fall back when no ear is found (a degenerate outline). Gives back false for no area
	inline bool Triangulate(const Vec3 *p, int n, std::vector<int> *tri)
	{
		const float area = AreaXZ(p, n);

		if (!(fabsf(area) > 1.0f))
		{
			return false;
		}

		const float sign = area > 0.0f ? 1.0f : -1.0f;
		int ring[kAlienWaysMostCorners];
		int left = n;

		for (int i = 0; i < n; i++)
		{
			ring[i] = i;
		}

		int guard = 0;

		while (left > 3 && guard++ < 64)
		{
			bool cut = false;

			for (int i = 0; i < left && !cut; i++)
			{
				const int a = ring[(i + left - 1) % left], b = ring[i], c = ring[(i + 1) % left];

				if (TurnXZ(p[a], p[b], p[c]) * sign <= 0.0f)
				{
					continue;   // a reflex corner: not an ear
				}

				bool empty = true;

				for (int k = 0; k < left && empty; k++)
				{
					const int q = ring[k];

					if (q == a || q == b || q == c)
					{
						continue;
					}

					const float s1 = TurnXZ(p[a], p[b], p[q]) * sign, s2 = TurnXZ(p[b], p[c], p[q]) * sign, s3 = TurnXZ(p[c], p[a], p[q]) * sign;

					empty = !(s1 >= 0.0f && s2 >= 0.0f && s3 >= 0.0f);
				}

				if (!empty)
				{
					continue;
				}

				tri->push_back(a);
				tri->push_back(b);
				tri->push_back(c);

				for (int k = i; k + 1 < left; k++)
				{
					ring[k] = ring[k + 1];
				}

				left--;
				cut = true;
			}

			if (!cut)
			{
				break;
			}
		}

		if (left == 3)
		{
			tri->push_back(ring[0]);
			tri->push_back(ring[1]);
			tri->push_back(ring[2]);
		}
		else
		{
			// no ear was found for the rest: a fan over what is left (a degenerate outline; the volume is then a little wrong, not endless)
			for (int k = 1; k + 1 < left; k++)
			{
				tri->push_back(ring[0]);
				tri->push_back(ring[k]);
				tri->push_back(ring[k + 1]);
			}
		}

		return true;
	}

	// One polygon's prism appended to *out (its triangles counted in *made); bottomY is where it ends (y grows down)
	inline int AppendPrism(const AlienWaysPolygon &poly, float bottomY, std::vector<FloodSnowCorner> *out)
	{
		const int n = poly.corners;
		Vec3 top[kAlienWaysMostCorners], bottom[kAlienWaysMostCorners];
		float cx = 0.0f, cz = 0.0f;

		for (int i = 0; i < n; i++)
		{
			top[i].x = (float)poly.x[i];
			top[i].y = (float)poly.y[i];
			top[i].z = (float)poly.z[i];
			bottom[i].x = top[i].x;
			bottom[i].y = bottomY;
			bottom[i].z = top[i].z;
			cx += top[i].x;
			cz += top[i].z;
		}

		cx /= (float)n;
		cz /= (float)n;

		std::vector<int> tri;

		if (!Triangulate(top, n, &tri))
		{
			return 0;
		}

		int made = 0;
		const Vec3 up = { 0.0f, -1.0f, 0.0f }, down = { 0.0f, 1.0f, 0.0f };

		for (size_t t = 0; t + 2 < tri.size(); t += 3)
		{
			PutTriangle(out, top[tri[t]], top[tri[t + 1]], top[tri[t + 2]], up);                  // the top: out is up (smaller y)
			PutTriangle(out, bottom[tri[t]], bottom[tri[t + 1]], bottom[tri[t + 2]], down);       // the bottom: out is down
			made += 2;
		}

		for (int i = 0; i < n; i++)
		{
			const int j = (i + 1) % n;
			const float ex = top[j].x - top[i].x, ez = top[j].z - top[i].z;
			float ox = ez, oz = -ex;   // the side's horizontal normal, turned away from the middle

			if (ox * (top[i].x - cx) + oz * (top[i].z - cz) < 0.0f)
			{
				ox = -ox;
				oz = -oz;
			}

			const Vec3 outward = { ox, 0.0f, oz };

			PutTriangle(out, top[i], top[j], bottom[j], outward);
			PutTriangle(out, top[i], bottom[j], bottom[i], outward);
			made += 2;
		}

		return made;
	}

	// Builds the volumes of polygons (and of doorFaces, the doors at their shut place, if given: then the main list's door polygons are left out) into *out (cleared first).
	// ground may be empty (every prism then ends at the cap and none is left out as ground).
	inline void Build(const std::vector<AlienWaysPolygon> &polygons, const std::vector<AlienWaysPolygon> *doorFaces, const GroundUnder &ground, std::vector<FloodSnowCorner> *out,
	                  Stats *stats)
	{
		Stats s;

		out->clear();

		for (int pass = 0; pass < 2; pass++)
		{
			const std::vector<AlienWaysPolygon> &list = pass == 0 ? polygons : (doorFaces ? *doorFaces : polygons);

			if (pass == 1 && !doorFaces)
			{
				break;
			}

			for (size_t i = 0; i < list.size(); i++)
			{
				const AlienWaysPolygon &p = list[i];

				s.seen++;

				if (p.invisible)
				{
					s.invisible++;
					continue;
				}

				if (pass == 0 && doorFaces && p.door > 0)
				{
					s.openDoors++;
					continue;
				}

				if (p.corners < 3 || p.corners > kAlienWaysMostCorners)
				{
					s.badCorners++;
					continue;
				}

				if (fabsf(p.up) < kLeastUp)
				{
					s.vertical++;
					continue;
				}

				if (s.used >= kMostPolygons)
				{
					s.refusedPolygons++;
					continue;
				}

				float middleX = 0.0f, middleY = 0.0f, middleZ = 0.0f, lowest = -1e30f;

				for (int c = 0; c < p.corners; c++)
				{
					middleX += (float)p.x[c];
					middleY += (float)p.y[c];
					middleZ += (float)p.z[c];
					lowest = (float)p.y[c] > lowest ? (float)p.y[c] : lowest;
				}

				middleX /= (float)p.corners;
				middleY /= (float)p.corners;
				middleZ /= (float)p.corners;

				float bottom = lowest + kCapDepth;
				bool reaches = false;
				float groundY = 0.0f;

				if (ground && ground(middleX, middleZ, middleY, &groundY))
				{
					bottom = groundY + kBelowGround;
					reaches = true;
				}
				else if (ground && p.up > 0.0f)
				{
					s.groundOnly++;   // faces up with nothing under it: the ground itself, or a bridge over a pit: it shadows nothing the snow lies on
					continue;
				}

				if (!(bottom > lowest + 1.0f))
				{
					s.degenerate++;   // the ground is not below the polygon's lowest corner (a sloped polygon over its own floor): no room for a prism
					continue;
				}

				if (bottom > lowest + kCapDepth)
				{
					bottom = lowest + kCapDepth;
				}

				const size_t before = out->size();
				const int made = AppendPrism(p, bottom, out);

				if (made == 0)
				{
					s.degenerate++;
					continue;
				}

				if (s.triangles + made > kMostTriangles)
				{
					out->resize(before);
					s.refusedTriangles++;
					continue;
				}

				s.triangles += made;
				s.used++;
				s.reachGround += reaches ? 1 : 0;
				s.reachCap += reaches ? 0 : 1;
			}
		}

		if (stats)
		{
			*stats = s;
		}
	}

	// The count of prisms a point is inside, by crossings: the signed number of faces a line from the point straight down (+y, to infinity) crosses, a face the line LEAVES a prism
	// through (its stored normal points up, -y: in, so the outside is down) counting +1 and one it ENTERS a prism through (its stored normal points down) counting -1. For
	// closed prisms wound as above that is exactly the number of prisms the point is inside. This is what the stencil's z-fail count does on the card; here it is the test of
	// the winding and the closing.
	inline int PrismsAround(const std::vector<FloodSnowCorner> &corners, float x, float y, float z)
	{
		int count = 0;

		for (size_t t = 0; t + 2 < corners.size(); t += 3)
		{
			const Vec3 a = { corners[t].x, corners[t].y, corners[t].z }, b = { corners[t + 1].x, corners[t + 1].y, corners[t + 1].z },
			           c = { corners[t + 2].x, corners[t + 2].y, corners[t + 2].z };
			const Vec3 n = Cross(Minus(b, a), Minus(c, a));

			if (fabsf(n.y) < 1e-6f)
			{
				continue;   // a vertical face: the line runs along it, never through
			}

			// where the vertical line at (x, z) meets the triangle, if it does: the barycentric test in x, z
			const float d = (b.z - c.z) * (a.x - c.x) + (c.x - b.x) * (a.z - c.z);

			if (fabsf(d) < 1e-9f)
			{
				continue;
			}

			const float l1 = ((b.z - c.z) * (x - c.x) + (c.x - b.x) * (z - c.z)) / d;
			const float l2 = ((c.z - a.z) * (x - c.x) + (a.x - c.x) * (z - c.z)) / d;
			const float l3 = 1.0f - l1 - l2;

			if (l1 < 0.0f || l2 < 0.0f || l3 < 0.0f)
			{
				continue;
			}

			const float hitY = l1 * a.y + l2 * b.y + l3 * c.y;

			if (hitY > y)
			{
				count += n.y > 0.0f ? -1 : 1;
			}
		}

		return count;
	}
}

// THE LEVEL'S VOLUMES, made at the level's start (avpx_rain_roofs_level.cpp: AvPxSkyVolumes_Build, called once the build-up's floors are made, after AvPxBuildUp_Make): the list,
// and a number that moves each time it is made. flood_snow_source.cpp hands them to the renderer on the source view. Empty when not built (the stencil way of covering the snow is
// not asked for, or the level's polygons can't be listed).
extern std::vector<FloodSnowCorner> AvPxSkyVolumes;
extern unsigned AvPxSkyVolumesVersion;
void AvPxSkyVolumes_Build();

// The level's polygons with its doors SHUT (see avpx_rain_roofs_level.cpp): for whoever needs the floors and roofs as they stand while every door is shut
std::vector<AlienWaysPolygon> const &AvPxSkyLevelPolygons();

// That list and the doors' shut faces kept with it, given back (empty, and the memory freed): for whoever made them only to ask what the build-up finds (flood_survey.h). The game does not
// call it: the sky's volumes read the list when they are made, and AvPxRain_BuildRoofs makes it again for the next level
void AvPxSkyLevel_Forget();

#endif
