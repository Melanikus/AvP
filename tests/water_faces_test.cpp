// The test for avpx/game/weather-water/water_faces.h: THE FALLS OF THE ONE WATER SURFACE, AND THE WAY OUT OF EVERY FACE. Small meshes built here (a platform
// over a yard, a floor that goes on, a step up, a bend, a floor with no ground under its edge) are given to the header, and what it adds is checked: which
// open edges are brinks; a column under each brink corner, shared where two brink edges meet; every foot on its landing's ground; the rows' heights; the
// sheet's front toward the low side whichever way the ground is wound; the way out at every corner; the caps; and a mesh that is not sound (a place that is
// no number, an index past the corners, an edge of no length). And THE RISERS, made of the same rows: a stair's, a tall wall's, two that share an end, an end
// the builder made one, two edges that cross, the caps, and a list that is not sound. Written 2026-12-24 for the AvP port. tests/build.ps1 compiles this with the game's own /O2
// /fp:fast, and the program gives back a non-zero result if any check failed. It runs none of the game.

#include <math.h>
#include <stdio.h>
#include <string.h>

#include <string>
#include <vector>

#include "water_faces.h"

static int checksRun = 0, checksFailed = 0;

static void Check(bool good, std::string const &what)
{
	checksRun++;
	printf("  %s  %s\n", good ? "ok" : "FAILED", what.c_str());

	if (!good)
	{
		checksFailed++;
	}
}

struct Corner
{
	float x, y, z;
	int mark;   // (a number of the corner's own, to see that a fall's corner is a copy of its brink's)
};

struct Edge
{
	uint32_t a, b;
	size_t triangle;
};

struct Mesh
{
	std::vector<Corner> corners;
	std::vector<uint32_t> indices;
};

// A flat floor of the level: a rectangle at one height
struct Floor
{
	float x0, z0, x1, z1, y;
};

// The mesh's open edges, each in its triangle's order (as flood_snow_view.h FindOpenEdges gives them)
static std::vector<Edge> OpenEdges(Mesh const &m)
{
	std::vector<Edge> open;

	for (size_t t = 0; t + 2 < m.indices.size(); t += 3)
	{
		for (size_t e = 0; e < 3; e++)
		{
			uint32_t const a = m.indices[t + e], b = m.indices[t + (e + 1) % 3];
			int shared = 0;

			for (size_t u = 0; u + 2 < m.indices.size(); u += 3)
			{
				for (size_t f = 0; f < 3 && u != t; f++)
				{
					uint32_t const c = m.indices[u + f], d = m.indices[u + (f + 1) % 3];

					shared += ((c == a && d == b) || (c == b && d == a)) ? 1 : 0;
				}
			}

			if (shared == 0)
			{
				open.push_back({ a, b, t });
			}
		}
	}

	return open;
}

// A rectangle of floor as two triangles, turning positive seen from above (x right, z up the page) or the other way
static void AddRectangle(Mesh *m, float x0, float z0, float x1, float z1, float y, bool positive)
{
	uint32_t const first = (uint32_t)m->corners.size();

	m->corners.push_back({ x0, y, z0, 100 + (int)first });
	m->corners.push_back({ x1, y, z0, 101 + (int)first });
	m->corners.push_back({ x1, y, z1, 102 + (int)first });
	m->corners.push_back({ x0, y, z1, 103 + (int)first });

	uint32_t const turning[6] = { first, first + 1, first + 2, first, first + 2, first + 3 };
	uint32_t const other[6] = { first, first + 2, first + 1, first, first + 3, first + 2 };

	m->indices.insert(m->indices.end(), positive ? turning : other, (positive ? turning : other) + 6);
}

// The level's question: the highest ground at x, z under underY (y grows down: the least y over underY)
static bool GroundUnder(std::vector<Floor> const &floors, float x, float z, float underY, float *y)
{
	bool found = false;

	for (Floor const &f : floors)
	{
		if (x >= f.x0 && x <= f.x1 && z >= f.z0 && z <= f.z1 && f.y > underY && (!found || f.y < *y))
		{
			*y = f.y;
			found = true;
		}
	}

	return found;
}

struct Made
{
	Mesh mesh;
	std::vector<AvPxFallCorner> falls;
	AvPxFacesStats stats;
	size_t cornersBefore = 0, indicesBefore = 0;
};

// WHAT THE WATER'S FIELD SAYS OF AN EDGE, for these rows. kTableAsTheLevel: the field agrees with the level's shape: it sends the water to the highest ground
// under a point a little way out from the edge's middle (its place numbered 100 + that floor's place in the list), and nowhere when there is none.
// kTableSendsNowhere: no edge has a way of the field over it. Any other number: every edge is sent over, to place 7, whose ground is at that height
float const kTableAsTheLevel = -1.0e9f, kTableSendsNowhere = 1.0e9f;

// (walls: whether a wall stands under every brink; lean: how far out it lies for each mm below the brink, as one piece 100 m tall; 0 a plumb wall)
static Made Falls(Mesh mesh, std::vector<Floor> const &floors, float table = kTableAsTheLevel, size_t mostCorners = 100000, size_t mostIndices = 100000, bool walls = true, float lean = 0.0f)
{
	Made made;

	made.mesh = mesh;
	made.cornersBefore = mesh.corners.size();
	made.indicesBefore = mesh.indices.size();
	AvPxFaces_AddFalls(&made.mesh.corners, &made.mesh.indices, OpenEdges(mesh), [&](float x, float z, float underY, float *y) { return GroundUnder(floors, x, z, underY, y); },
	                   [&](uint32_t a, uint32_t b, float outX, float outZ, float edgeY, AvPxFacesLanding *landing)
	                   {
		                   if (table == kTableSendsNowhere)
		                   {
			                   return false;
		                   }

		                   if (table != kTableAsTheLevel)
		                   {
			                   landing->place = 7;
			                   landing->groundY = table;
			                   return true;
		                   }

		                   float const x = 0.5f * (mesh.corners[a].x + mesh.corners[b].x) + outX * kAvPxFacesProbe, z = 0.5f * (mesh.corners[a].z + mesh.corners[b].z) + outZ * kAvPxFacesProbe;
		                   bool found = false;

		                   for (size_t f = 0; f < floors.size(); f++)
		                   {
			                   if (x >= floors[f].x0 && x <= floors[f].x1 && z >= floors[f].z0 && z <= floors[f].z1 && floors[f].y > edgeY - 3000.0f && (!found || floors[f].y < landing->groundY))
			                   {
				                   landing->place = 100 + (int32_t)f;
				                   landing->groundY = floors[f].y;
				                   found = true;
			                   }
		                   }

		                   return found;
	                   },
	                   [walls, lean](float, float y, float, float, float, AvPxFacesWall *wall)
	                   {
		                   wall->pieces = 1;
		                   wall->out[0] = 0.0;
		                   wall->y[0] = (double)y;
		                   wall->out[1] = (double)lean * 100000.0;
		                   wall->y[1] = (double)y + 100000.0;
		                   return walls;
	                   },
	                   mostCorners, mostIndices, &made.falls, &made.stats);
	return made;
}

// A platform 2 m square at height 0 (y grows down), over a yard 3 m under it that reaches 10 m each way
static Mesh Platform(bool positive)
{
	Mesh m;

	AddRectangle(&m, 0.0f, 0.0f, 2000.0f, 2000.0f, 0.0f, positive);
	return m;
}

static std::vector<Floor> PlatformAndYard()
{
	return { { 0.0f, 0.0f, 2000.0f, 2000.0f, 0.0f }, { -10000.0f, -10000.0f, 12000.0f, 12000.0f, 3000.0f } };
}

// Two floors with a step between them: the high one (y 0) from x 0 to 1000, the low one (drop under it; y grows down) from 1000 to 2000, both z 0 to 1000
static Mesh Step(float drop, bool positive)
{
	Mesh m;

	AddRectangle(&m, 0.0f, 0.0f, 1000.0f, 1000.0f, 0.0f, positive);
	AddRectangle(&m, 1000.0f, 0.0f, 2000.0f, 1000.0f, drop, positive);
	return m;
}

// The mesh's risers, as the ground's builder pairs them: two open edges whose ends lie on one another seen from above, the first of the pair in its
// triangle's order. fromLow: the pair is told starting from its LOW edge (the builder finds whichever comes first)
static std::vector<AvPxFacesRiser> Pairs(Mesh const &m, bool fromLow)
{
	std::vector<Edge> const open = OpenEdges(m);
	std::vector<AvPxFacesRiser> pairs;
	auto const over = [&](uint32_t a, uint32_t b) { return m.corners[a].x == m.corners[b].x && m.corners[a].z == m.corners[b].z; };

	for (size_t i = 0; i < open.size(); i++)
	{
		for (size_t j = 0; j < open.size(); j++)
		{
			bool const iIsLow = m.corners[open[i].a].y > m.corners[open[j].a].y;

			if (i == j || iIsLow != fromLow || m.corners[open[i].a].y == m.corners[open[j].a].y)
			{
				continue;
			}

			if (over(open[i].a, open[j].a) && over(open[i].b, open[j].b))
			{
				pairs.push_back({ open[i].a, open[i].b, open[j].a, open[j].b });
			}
			else if (over(open[i].a, open[j].b) && over(open[i].b, open[j].a))
			{
				pairs.push_back({ open[i].a, open[i].b, open[j].b, open[j].a });
			}
		}
	}

	return pairs;
}

struct MadeRisers
{
	Mesh mesh;
	std::vector<AvPxFallCorner> rows;
	AvPxFacesStats stats;
	size_t cornersBefore = 0, indicesBefore = 0;
};

static MadeRisers Risers(Mesh mesh, std::vector<AvPxFacesRiser> const &pairs, size_t mostCorners = 100000, size_t mostIndices = 100000)
{
	MadeRisers made;

	made.mesh = mesh;
	made.cornersBefore = mesh.corners.size();
	made.indicesBefore = mesh.indices.size();
	AvPxFaces_AddRisers(&made.mesh.corners, &made.mesh.indices, pairs, mostCorners, mostIndices, &made.rows, &made.stats);
	return made;
}

// Every stretch between two corners that follow one another down an end of a riser is the side of at least one triangle made: nothing is skipped along an end
static bool EveryStretchHasATriangle(MadeRisers const &made, std::vector<uint32_t> const &chain)
{
	bool all = true;

	for (size_t k = 0; k + 1 < chain.size(); k++)
	{
		bool found = false;

		for (size_t t = made.indicesBefore; t + 2 < made.mesh.indices.size(); t += 3)
		{
			for (size_t e = 0; e < 3; e++)
			{
				uint32_t const a = made.mesh.indices[t + e], b = made.mesh.indices[t + (e + 1) % 3];

				found = found || (a == chain[k] && b == chain[k + 1]) || (b == chain[k] && a == chain[k + 1]);
			}
		}

		all = all && found;
	}

	return all;
}

static void RiserRows()
{
	printf("a riser is a fall with its wall\n");

	for (int variant = 0; variant < 4; variant++)
	{
		bool const positive = (variant & 1) == 0, fromLow = (variant & 2) != 0;
		std::string const which = std::string(positive ? "" : " (the ground wound the other way)") + (fromLow ? " (the pair told from its low edge)" : "");
		Mesh const step = Step(150.0f, positive);
		std::vector<AvPxFacesRiser> const pairs = Pairs(step, fromLow);
		MadeRisers const made = Risers(step, pairs);

		Check(pairs.size() == 1 && made.stats.risers == 1 && made.stats.riserColumns == 2 && made.stats.riserCorners == 2 && made.rows.size() == 2 && made.mesh.corners.size() == made.cornersBefore + 2,
		      "a stair's riser of 150 mm: one riser, a column an end, one row a column" + which);
		Check(made.stats.riserTriangles == 4 && made.mesh.indices.size() == made.indicesBefore + 12, "four triangles: the face, and the stretch from its last row to the low floor's own corners" + which);

		bool rows = true;

		for (AvPxFallCorner const &row : made.rows)
		{
			Corner const &hung = made.mesh.corners[row.corner], &brink = made.mesh.corners[row.brink], &foot = made.mesh.corners[row.foot < made.mesh.corners.size() ? row.foot : 0];

			rows = rows && row.foot < made.cornersBefore && row.brink < made.cornersBefore && brink.y == 0.0f && foot.y == 150.0f && brink.x == 1000.0f && foot.x == 1000.0f && brink.z == foot.z &&
			       hung.x == foot.x && hung.y == foot.y && hung.z == foot.z && hung.mark == brink.mark && row.below == 150.0f && row.hasWall && row.landPlace == -1 && row.landY == 150.0f;
		}

		Check(rows, "each row hangs under the HIGH floor's corner (a copy of it), rests at the low floor's corner's own place, 150 mm under, and knows that corner as its foot" + which);

		std::vector<float> outX, outZ;
		AvPxFacesStats ways;

		AvPxFaces_WaysOut(made.mesh.corners, made.mesh.indices, positive ? 1.0f : -1.0f, &outX, &outZ, &ways);

		bool toTheLowSide = true;

		for (AvPxFallCorner const &row : made.rows)
		{
			toTheLowSide = toTheLowSide && fabsf(outX[row.corner] - 1.0f) < 0.001f && fabsf(outZ[row.corner]) < 0.001f && fabsf(outX[row.brink] - 1.0f) < 0.001f && fabsf(outZ[row.brink]) < 0.001f;
		}

		Check(ways.faceTriangles == 2 && toTheLowSide, "the face's front is toward the low side: the way out of its rows and of its brink's corners looks to the low floor, upright" + which);
	}

	{
		// the rows by the drop: one for each 250 mm of equal times, six at most, none within the least drop
		float const drops[12] = { 4.0f, 5.0f, 150.0f, 250.0f, 251.0f, 1000.0f, 1001.0f, 2250.0f, 3000.0f, 6250.0f, 6251.0f, 30000.0f };
		int const rowsExpected[12] = { 0, 1, 1, 1, 2, 2, 3, 3, 4, 5, 6, 6 };
		bool counts = true;
		std::string got;

		for (int k = 0; k < 12; k++)
		{
			Mesh const step = Step(drops[k], true);
			MadeRisers const made = Risers(step, Pairs(step, false));

			counts = counts && made.stats.risers == 1 && (int)made.rows.size() == 2 * rowsExpected[k] && made.stats.riserTriangles == 2 * (rowsExpected[k] + 1) &&
			         made.stats.riserEndsLevel == (rowsExpected[k] == 0 ? 2 : 0);
			got += " " + std::to_string(made.rows.size() / 2);
		}

		Check(counts, "the rows an end has, for drops of 4, 5, 150, 250, 251, 1000, 1001, 2250, 3000, 6250, 6251 mm and 30 m: 0 1 1 1 2 2 3 3 4 5 6 6 (got" + got + "); two triangles a stretch");

		Mesh const wall = Step(3000.0f, true);
		MadeRisers const made = Risers(wall, Pairs(wall, false));
		bool squares = made.rows.size() == 8;
		float const heights[4] = { 187.5f, 750.0f, 1687.5f, 3000.0f };

		for (size_t k = 0; squares && k < made.rows.size(); k++)
		{
			squares = fabsf(made.rows[k].below - heights[k % 4]) < 0.01f && fabsf(made.mesh.corners[made.rows[k].corner].y - heights[k % 4]) < 0.01f && made.mesh.corners[made.rows[k].corner].x == 1000.0f;
		}

		Check(squares, "a wall of 3 m: its rows lie 187.5, 750, 1687.5 and 3000 mm under the brink (equal times of the fall), plumb under it");
	}

	{
		// corners only: the maker reads the list and the corners, no triangle of the floors
		Mesh m;

		m.corners = { { 1000.0f, 0.0f, 0.0f, 1 }, { 1000.0f, 0.0f, 1000.0f, 2 }, { 1000.0f, 0.0f, 2000.0f, 3 }, { 1000.0f, 150.0f, 0.0f, 4 }, { 1000.0f, 150.0f, 1000.0f, 5 }, { 1000.0f, 150.0f, 2000.0f, 6 } };

		MadeRisers const two = Risers(m, { { 0, 1, 3, 4 }, { 1, 2, 4, 5 } });

		Check(two.stats.risers == 2 && two.stats.riserColumns == 3 && two.stats.riserCorners == 3 && two.stats.riserTriangles == 8,
		      "two risers that meet at an end share that end's column, rows and all: three columns, three rows, eight triangles");
		Check(EveryStretchHasATriangle(two, { 1, two.rows.size() > 1 ? two.rows[1].corner : 0, 4 }) && two.rows.size() == 3 && two.rows[1].brink == 1 && two.rows[1].foot == 4,
		      "and both risers' triangles run along the shared column's own corners");

		MadeRisers const one = Risers(m, { { 0, 1, 0, 4 } });

		Check(one.stats.risers == 1 && one.stats.riserColumns == 1 && one.stats.riserCorners == 1 && one.stats.riserTriangles == 2 && one.rows.size() == 1 && one.rows[0].brink == 1 && one.rows[0].foot == 4,
		      "an end the builder made one corner has no column: the face is the other end's column fanned from it, two triangles");

		// two edges that cross: at one end the first edge is the higher, at the other the second
		Mesh x;

		x.corners = { { 0.0f, 0.0f, 0.0f, 1 }, { 0.0f, 300.0f, 1000.0f, 2 }, { 0.0f, 300.0f, 0.0f, 3 }, { 0.0f, 0.0f, 1000.0f, 4 } };

		MadeRisers const crossed = Risers(x, { { 0, 1, 2, 3 } });

		Check(crossed.stats.risers == 1 && crossed.rows.size() == 4 && crossed.rows[0].brink == 0 && crossed.rows[0].foot == 2 && crossed.rows[2].brink == 3 && crossed.rows[2].foot == 1 &&
		      crossed.mesh.corners[crossed.rows[2].corner].mark == 4,
		      "two edges that cross: each end's rows hang under whichever corner is the higher THERE");

		// an end 150 mm tall and an end 600 mm tall: one row and two, and every stretch of both ends is a triangle's side
		Mesh ramp;

		ramp.corners = { { 0.0f, 0.0f, 0.0f, 1 }, { 0.0f, 0.0f, 1000.0f, 2 }, { 0.0f, 150.0f, 0.0f, 3 }, { 0.0f, 600.0f, 1000.0f, 4 } };

		MadeRisers const sloped = Risers(ramp, { { 0, 1, 2, 3 } });

		Check(sloped.stats.risers == 1 && sloped.rows.size() == 3 && sloped.stats.riserTriangles == 5 && sloped.rows[0].below == 150.0f && sloped.rows[1].below == 150.0f && sloped.rows[2].below == 600.0f,
		      "a riser 150 mm tall at one end and 600 at the other: one row and two (150; 150 and 600 mm under), five triangles");
		Check(sloped.rows.size() == 3 && EveryStretchHasATriangle(sloped, { 0, sloped.rows[0].corner, 2 }) && EveryStretchHasATriangle(sloped, { 1, sloped.rows[1].corner, sloped.rows[2].corner, 3 }),
		      "and every stretch down both ends is a triangle's side: no corner of an end is passed over");

		// the caps: asked before anything of the riser is made
		MadeRisers const noCorners = Risers(m, { { 0, 1, 3, 4 } }, m.corners.size() + 1), noIndices = Risers(m, { { 0, 1, 3, 4 } }, 100000, 41);

		Check(noCorners.stats.risersCapped == 1 && noCorners.stats.risers == 0 && noCorners.mesh.corners.size() == m.corners.size() && noCorners.mesh.indices.empty() && noCorners.rows.empty(),
		      "room for one corner where the riser needs two: it is left with no face and counted, and nothing of it is made");
		Check(noIndices.stats.risersCapped == 1 && noIndices.mesh.corners.size() == m.corners.size() && noIndices.mesh.indices.empty() && Risers(m, { { 0, 1, 3, 4 } }, 100000, 42).stats.risers == 1,
		      "room for 41 indices where a riser may need 42: left and counted, nothing made; with 42 it is made");

		// a list that is not sound (Tao 3: the pairs come from a level's own polygons)
		unsigned const bits = 0x7FC00000u;
		float none;

		memcpy(&none, &bits, sizeof(none));

		Mesh broken = m;

		broken.corners[4].y = none;

		MadeRisers const bad = Risers(m, { { 0, 99, 3, 4 }, { 0, 1, 3, 99 }, { 0, 0, 3, 4 }, { 0, 1, 4, 4 }, { 0, 1, 0, 1 } }), badPlace = Risers(broken, { { 0, 1, 3, 4 } });

		Check(bad.stats.risersRefused == 5 && bad.stats.risers == 0 && bad.mesh.corners.size() == m.corners.size() && bad.mesh.indices.empty(),
		      "an index past the corners, an edge of one corner, a pair that is one edge twice: each refused and counted, nothing made");
		Check(badPlace.stats.risersRefused == 1 && badPlace.mesh.corners.size() == m.corners.size() && badPlace.mesh.indices.empty(), "a corner whose height is no number: refused, nothing made");

		AvPxFacesStats stats;
		std::vector<AvPxFallCorner> rows;

		AvPxFaces_AddRisers<Corner>(nullptr, &broken.indices, {}, 10, 10, &rows, &stats);
		AvPxFaces_AddRisers(&broken.corners, &broken.indices, { { 0, 1, 3, 4 } }, 100000, 100000, (std::vector<AvPxFallCorner> *)nullptr, &stats);
		Check(broken.indices.empty() && stats.risers == 0, "nowhere to write: nothing is done");
	}

	{
		// a riser's edges are no brink's: the falls are given the open edges less the risers'
		Mesh const step = Step(150.0f, true);
		std::vector<Floor> const floors = { { 0.0f, 0.0f, 1000.0f, 1000.0f, 0.0f }, { 1000.0f, 0.0f, 2000.0f, 1000.0f, 150.0f } };
		std::vector<Edge> const open = OpenEdges(step);
		long long taken = 0;
		std::vector<Edge> const rest = AvPxFaces_OpenButRisers(open, Pairs(step, false), &taken);
		auto const brinksOf = [&](std::vector<Edge> const &edges, long long *goOn)
		{
			Mesh mesh = step;
			std::vector<AvPxFallCorner> falls;
			std::vector<AvPxFacesNoBrink> noBrinks;
			AvPxFacesStats stats;

			AvPxFaces_AddFalls(&mesh.corners, &mesh.indices, edges, [&](float x, float z, float underY, float *y) { return GroundUnder(floors, x, z, underY, y); },
			                   [&](uint32_t, uint32_t, float, float, float, AvPxFacesLanding *landing)
			                   {
				                   landing->place = 7;
				                   landing->groundY = 150.0f;
				                   return true;
			                   },
			                   [](float, float, float, float, float, AvPxFacesWall *) { return false; }, 100000, 100000, &falls, &stats, &noBrinks);
			*goOn = 0;

			for (AvPxFacesNoBrink const &n : noBrinks)
			{
				*goOn += n.goesOn ? 1 : 0;
			}

			return stats.brinks;
		};
		long long goOnAll = 0, goOnRest = 0;
		long long const brinksAll = brinksOf(open, &goOnAll), brinksRest = brinksOf(rest, &goOnRest);

		Check(open.size() == 8 && taken == 2 && rest.size() == 6, "of a step's eight open edges, the riser's two are left out of what the falls are given");
		Check(brinksAll == brinksRest + 1 && goOnAll == goOnRest + 1,
		      "given them all, the falls take the riser's high edge for a brink and count its low edge as ground going on (the control); given the rest, neither");
	}
}

int main()
{
	RiserRows();

	printf("a platform over a yard: every edge is a brink\n");

	for (int turn = 0; turn < 2; turn++)
	{
		bool const positive = turn == 0;
		Made const made = Falls(Platform(positive), PlatformAndYard());
		std::string const which = positive ? "" : " (the ground wound the other way)";

		Check(made.stats.openEdges == 4 && made.stats.brinks == 4 && made.stats.brinkMm == 8000, "its four outer edges are brinks, 8 m in all; the edge across its middle is no open edge" + which);
		Check(made.stats.columns == 4 && made.falls.size() == 4u * (size_t)kAvPxFacesRows && made.mesh.corners.size() == made.cornersBefore + 4u * (size_t)kAvPxFacesRows,
		      "one column a brink corner (4, each shared by the two edges that meet there), " + std::to_string(kAvPxFacesRows) + " rows each" + which);
		Check(made.stats.triangles == 4 * 2 * kAvPxFacesRows && made.mesh.indices.size() == made.indicesBefore + 4u * 6u * (size_t)kAvPxFacesRows, "a square a row between two columns, on each of the four edges" + which);

		bool rests = true, feet = true, squares = true, copies = true, lands = true;

		for (size_t i = 0; i < made.falls.size(); i++)
		{
			AvPxFallCorner const &f = made.falls[i];
			Corner const &c = made.mesh.corners[f.corner], &top = made.mesh.corners[f.brink];
			int const row = (int)(i % (size_t)kAvPxFacesRows) + 1;
			float const share = (float)row / (float)kAvPxFacesRows;

			rests = rests && c.x == top.x && c.z == top.z && f.brink < made.cornersBefore;
			squares = squares && fabsf(f.below - 3000.0f * share * share) < 0.01f && fabsf(c.y - (top.y + f.below)) < 0.01f;
			feet = feet && (row != kAvPxFacesRows || fabsf(c.y - 3000.0f) < 0.01f);
			copies = copies && c.mark == top.mark;
			lands = lands && f.landPlace == 101 && f.hasWall && fabsf(f.landY - 3000.0f) < 0.01f;
		}

		Check(rests, "every row's corner rests plumb under its brink corner, which is a corner of the floor's own" + which);
		Check(squares, "the rows' heights go by the square of the row (closer together at the top)" + which);
		Check(feet, "every foot is on the yard's ground" + which);
		Check(copies, "a fall's corner is a copy of its brink's corner, with its own height" + which);
		Check(lands, "each knows the place the field sends its water to (the yard's), where its column ends (the yard's height), and the wall under its brink" + which);

		// the way out at every corner, and the sheet's front
		std::vector<float> outX, outZ;
		AvPxFacesStats ways;

		AvPxFaces_WaysOut(made.mesh.corners, made.mesh.indices, positive ? 1.0f : -1.0f, &outX, &outZ, &ways);

		bool outward = true, upright = true;

		for (size_t i = 0; i < made.mesh.corners.size(); i++)
		{
			Corner const &c = made.mesh.corners[i];
			float const fromMiddleX = c.x - 1000.0f, fromMiddleZ = c.z - 1000.0f, length = sqrtf(outX[i] * outX[i] + outZ[i] * outZ[i]);

			// every corner here is a brink's or a row's, at one of the platform's four corners: its way out is along the diagonal, away from the middle
			outward = outward && outX[i] * fromMiddleX > 0.0f && outZ[i] * fromMiddleZ > 0.0f && fabsf(fabsf(outX[i]) - fabsf(outZ[i])) < 0.001f;
			upright = upright && fabsf(length - 1.0f) < 0.001f;
		}

		Check(ways.faceTriangles == 4 * 2 * kAvPxFacesRows, "the sheets' triangles are told to be faces, the platform's two are not" + which);
		Check(outward, "the way out at every corner looks away from the platform: the sheets' fronts are toward the low side" + which);
		Check(upright, "its length is the face's slope: 1, upright" + which);
	}

	printf("a column stands the way its corner looks, and rests on the wall under it\n");
	{
		// a wall that leans out 100 mm for each metre down: every row rests that far out along its corner's way
		Made const leaning = Falls(Platform(true), PlatformAndYard(), kTableAsTheLevel, 100000, 100000, true, 0.1f);
		bool onTheWall = true;

		for (AvPxFallCorner const &f : leaning.falls)
		{
			Corner const &top = leaning.mesh.corners[f.brink], &c = leaning.mesh.corners[f.corner];
			float const outX = top.x < 1000.0f ? -0.70711f : 0.70711f, outZ = top.z < 1000.0f ? -0.70711f : 0.70711f;

			onTheWall = onTheWall && fabsf(c.x - (top.x + outX * 0.1f * f.below)) < 0.05f && fabsf(c.z - (top.z + outZ * 0.1f * f.below)) < 0.05f;
		}

		Check(onTheWall, "under a brink whose wall leans out, each row rests on the wall at its own height, not inside it");

		Made const wild = Falls(Platform(true), PlatformAndYard(), kTableAsTheLevel, 100000, 100000, true, 1000.0f);
		Made const back = Falls(Platform(true), PlatformAndYard(), kTableAsTheLevel, 100000, 100000, true, -3.0f);
		bool held = true, never = true;

		for (size_t i = 0; i < wild.falls.size(); i++)
		{
			Corner const &top = wild.mesh.corners[wild.falls[i].brink], &c = wild.mesh.corners[wild.falls[i].corner], &b = back.mesh.corners[back.falls[i].corner];
			float const away = sqrtf((c.x - top.x) * (c.x - top.x) + (c.z - top.z) * (c.z - top.z));

			held = held && away <= kAvPxFacesMostLean + 0.5f;
			never = never && b.x == top.x && b.z == top.z;
		}

		Check(held, "a wall said to lie a kilometre out is held to the most a row may rest out");
		Check(never, "and one said to lean back under its floor rests plumb: a row is never put behind its brink");
		Check(leaning.stats.onWalls == 4 && Falls(Platform(true), PlatformAndYard(), kTableAsTheLevel, 100000, 100000, false, 0.1f).stats.onWalls == 0, "the brink corners with a wall under them are counted: all four, or none");

		// a wall of two pieces under each corner: plumb for the first metre, then stepping out 300 mm over the next two (the yard is 3 m down)
		// and one told with more pieces than a wall has, or with none: no wall, and the rows hang plumb
		auto const with = [](int pieces)
		{
			Made made;

			made.mesh = Platform(true);
			AvPxFaces_AddFalls(&made.mesh.corners, &made.mesh.indices, OpenEdges(made.mesh), [&](float x, float z, float underY, float *y) { return GroundUnder(PlatformAndYard(), x, z, underY, y); },
			                   [](uint32_t, uint32_t, float, float, float, AvPxFacesLanding *landing) { landing->place = 101; landing->groundY = 3000.0f; return true; },
			                   [pieces](float, float y, float, float, float, AvPxFacesWall *wall)
			                   {
				                   wall->pieces = pieces;
				                   wall->out[0] = 0.0;
				                   wall->y[0] = (double)y;
				                   wall->out[1] = 0.0;
				                   wall->y[1] = (double)y + 1000.0;
				                   wall->out[2] = 300.0;
				                   wall->y[2] = (double)y + 3000.0;
				                   return true;
			                   },
			                   100000, 100000, &made.falls, &made.stats);
			return made;
		};

		Made const stepped = with(2), tooMany = with(900), noPiece = with(0), under0 = with(-3);
		bool rests = true, hangsPlumb = true, walled = true, unwalled = true;

		for (size_t i = 0; i < stepped.falls.size(); i++)
		{
			AvPxFallCorner const &f = stepped.falls[i];
			Corner const &top = stepped.mesh.corners[f.brink], &c = stepped.mesh.corners[f.corner];
			float const away = sqrtf((c.x - top.x) * (c.x - top.x) + (c.z - top.z) * (c.z - top.z));
			float const expected = f.below <= 1000.0f ? 0.0f : 300.0f * (f.below - 1000.0f) / 2000.0f;

			rests = rests && fabsf(away - expected) < 0.05f;
			walled = walled && f.hasWall;

			Corner const &t = tooMany.mesh.corners[tooMany.falls[i].corner], &n = noPiece.mesh.corners[noPiece.falls[i].corner], &u = under0.mesh.corners[under0.falls[i].corner];

			hangsPlumb = hangsPlumb && t.x == top.x && t.z == top.z && n.x == top.x && n.z == top.z && u.x == top.x && u.z == top.z;
			unwalled = unwalled && !tooMany.falls[i].hasWall && !noPiece.falls[i].hasWall && !under0.falls[i].hasWall;
		}

		Check(stepped.falls.size() == 24 && rests && walled, "a wall of two pieces: the rows over its step hang plumb, those under it rest on the piece that steps out, each at its own height");
		Check(tooMany.falls.size() == 24 && hangsPlumb && unwalled && tooMany.stats.onWalls == 0, "a wall told with more pieces than a wall has, with none, or with fewer than none, is no wall: the rows hang plumb");
	}

	printf("what is no brink\n");
	{
		// the same platform with a floor going on at its own height on the +x side, and a step up (a floor 800 mm higher) on the +z side
		std::vector<Floor> floors = PlatformAndYard();

		floors.push_back({ 2000.0f, 0.0f, 4000.0f, 2000.0f, 0.0f });
		floors.push_back({ 0.0f, 2000.0f, 2000.0f, 4000.0f, -800.0f });

		Made const made = Falls(Platform(true), floors);

		Check(made.stats.brinks == 2 && made.stats.brinkMm == 4000, "an edge with the floor going on outside is no brink, and neither is one at a step up: two of the four are left");
		Check(made.stats.columns == 3, "the two brinks meet at one corner: three columns, not four");

		// the two edges that are no brinks are handed back to the caller, each as its two corners: the edge along x = 2000 and the one along z = 2000
		{
			Mesh mesh = Platform(true);
			std::vector<AvPxFallCorner> falls;
			AvPxFacesStats stats;
			std::vector<AvPxFacesNoBrink> noBrinks;

			AvPxFaces_AddFalls(&mesh.corners, &mesh.indices, OpenEdges(mesh), [&](float x, float z, float underY, float *y) { return GroundUnder(floors, x, z, underY, y); },
			                   [&mesh](uint32_t a, uint32_t b, float, float, float, AvPxFacesLanding *landing) { landing->place = 101; landing->groundY = 3000.0f; return !(mesh.corners[a].z == 0.0f && mesh.corners[b].z == 0.0f); },
			                   [](float, float, float, float, float, AvPxFacesWall *) { return false; }, 100000, 100000, &falls, &stats, &noBrinks);

			// (the field here sends over every edge but the one along z = 0: of the two edges where the floor does end, one is a brink and one is not sent over)
			int goOn = 0, notSent = 0;
			bool right = true;

			for (AvPxFacesNoBrink const &edge : noBrinks)
			{
				Corner const &a = mesh.corners[edge.a], &b = mesh.corners[edge.b];

				right = right && edge.a < 4u && edge.b < 4u;

				if (edge.goesOn)
				{
					goOn++;
					right = right && ((a.x == 2000.0f && b.x == 2000.0f) || (a.z == 2000.0f && b.z == 2000.0f));
				}
				else
				{
					notSent++;
					right = right && a.z == 0.0f && b.z == 0.0f;
				}
			}

			Check(right && goOn == 2 && notSent == 1 && stats.brinks == 1 && stats.notSent == 1,
			      "the open edges that are no brink are handed back with why: the two where the ground goes on or steps up outside, and the one the field sends nothing over; the fourth is the brink");
		}

		Made const sentAnyway = Falls(Platform(true), floors, 3000.0f);

		Check(sentAnyway.stats.brinks == 2 && sentAnyway.stats.notSent == 0, "and a field that sends water over EVERY edge makes no brink of those two: the floor does not end there (an edge the mesh did not close hangs no fall)");
	}

	{
		// a floor 2 mm lower outside is the same floor going on (within the seam's height); one 20 mm lower is a brink
		std::vector<Floor> nearly = { { 0.0f, 0.0f, 2000.0f, 2000.0f, 0.0f }, { -10000.0f, -10000.0f, 12000.0f, 12000.0f, 2.0f } };
		std::vector<Floor> lower = { { 0.0f, 0.0f, 2000.0f, 2000.0f, 0.0f }, { -10000.0f, -10000.0f, 12000.0f, 12000.0f, 20.0f } };

		Check(Falls(Platform(true), nearly).stats.brinks == 0 && Falls(Platform(true), lower).stats.brinks == 4, "ground 2 mm under an edge is the floor going on; 20 mm under it is a brink");
	}

	printf("the field decides where water goes: no way of the table, no fall\n");
	{
		// the platform over its yard, and a field with no way over any of its edges (a wall's foot, the level's end): the level's shape alone hangs no fall
		Made const noWay = Falls(Platform(true), PlatformAndYard(), kTableSendsNowhere);

		Check(noWay.stats.brinks == 0 && noWay.stats.notSent == 4 && noWay.falls.empty() && noWay.mesh.corners.size() == noWay.cornersBefore && noWay.mesh.indices.size() == noWay.indicesBefore,
		      "lower ground outside all four edges, and no way of the field over them: no brink, nothing added, four edges counted as not sent over");

		// a floor with nothing under its edges, and a field that agrees (no ground, no place to send to): nothing falls into nothing
		std::vector<Floor> const alone = { { 0.0f, 0.0f, 2000.0f, 2000.0f, 0.0f } };
		Made const intoNothing = Falls(Platform(true), alone);

		Check(intoNothing.stats.brinks == 0 && intoNothing.stats.notSent == 4 && intoNothing.falls.empty(), "a floor with nothing under its edges: no fall into nothing");

		// the field sends to a place that is NOT lower (at the edge's own height, 2 mm under it, over it): no brink; 20 mm under it: a brink
		Check(Falls(Platform(true), alone, 0.0f).stats.brinks == 0 && Falls(Platform(true), alone, 2.0f).stats.brinks == 0 && Falls(Platform(true), alone, -800.0f).stats.brinks == 0
		      && Falls(Platform(true), alone, 0.0f).stats.notSent == 4 && Falls(Platform(true), alone, 20.0f).stats.brinks == 4,
		      "a way of the field to a place at the edge's height, 2 mm under it or over it is no fall; to one 20 mm under it, it is");

		unsigned const bits = 0x7FC00000u;
		float none;

		memcpy(&none, &bits, sizeof(none));
		Check(Falls(Platform(true), alone, none).stats.brinks == 0, "and a place whose ground is no number is no place to fall to");
	}

	printf("which way down an edge's water goes, by the table\n");
	{
		// the edge's floor is place 10, at height 0. Toward +x the table passes its water to place 20, toward -x to 21, toward +z to 30, toward -z nowhere
		auto const slotOf = [](int32_t place, int side, int32_t *to) { *to = side == 0 ? 20 : (side == 1 ? 21 : (side == 2 ? 30 : -1)); return place == 10 && side != 3; };
		float ground20 = 3000.0f, ground21 = 0.0f, ground30 = 5000.0f;
		auto const groundOf = [&](int32_t place) { return place == 20 ? ground20 : (place == 21 ? ground21 : (place == 30 ? ground30 : 0.0f)); };
		AvPxFacesLanding landing;

		Check(AvPxFaces_WayDown(10, 1.0f, 0.0f, 0.0f, slotOf, groundOf, &landing) && landing.place == 20 && landing.groundY == 3000.0f, "an end that looks along +x asks that side alone: its water goes to the place the table names there, 3 m lower");
		Check(AvPxFaces_WayDown(10, 0.9397f, 0.3420f, 0.0f, slotOf, groundOf, &landing) && landing.place == 20, "20 degrees off the line it still asks one side (the other part is under a half)");
		Check(AvPxFaces_WayDown(10, 0.8f, 0.6f, 0.0f, slotOf, groundOf, &landing) && landing.place == 20, "an end that runs askew asks both sides, and lands on the side with the larger part of its way out");
		Check(AvPxFaces_WayDown(10, 0.6f, 0.8f, 0.0f, slotOf, groundOf, &landing) && landing.place == 30, "the other way round, the other side's place");
		Check(AvPxFaces_WayDown(10, 0.70711f, 0.70711f, 0.0f, slotOf, groundOf, &landing) && landing.place == 30 && landing.groundY == 5000.0f, "at 45 degrees the two tie, and the lower ground is the landing");

		AvPxFacesLanding kept;

		kept.place = 77;
		Check(!AvPxFaces_WayDown(10, -1.0f, 0.0f, 0.0f, slotOf, groundOf, &kept) && kept.place == 77, "a side whose place lies at the edge's own height is no way down: the water goes on there, and nothing is written");
		Check(!AvPxFaces_WayDown(10, 0.0f, -1.0f, 0.0f, slotOf, groundOf, &kept) && !AvPxFaces_WayDown(11, 1.0f, 0.0f, 0.0f, slotOf, groundOf, &kept) && kept.place == 77,
		      "a side the table passes nothing over, and a place the table does not know: no way down");

		// askew toward -x and +z: -x is no way down (level), +z is: the fall hangs, toward +z, though -x has the larger part
		Check(AvPxFaces_WayDown(10, -0.8f, 0.6f, 0.0f, slotOf, groundOf, &landing) && landing.place == 30, "with two sides asked and only one a way down, that one is the landing, whichever has the larger part");

		ground20 = 2.0f;
		Check(!AvPxFaces_WayDown(10, 1.0f, 0.0f, 0.0f, slotOf, groundOf, &kept), "a place 2 mm lower is the same floor going on");
		ground20 = 20.0f;
		Check(AvPxFaces_WayDown(10, 1.0f, 0.0f, 0.0f, slotOf, groundOf, &landing) && landing.place == 20, "20 mm lower is a way down");

		unsigned const bits = 0x7FC00000u;
		float none;

		memcpy(&none, &bits, sizeof(none));
		ground20 = none;
		Check(!AvPxFaces_WayDown(10, 1.0f, 0.0f, 0.0f, slotOf, groundOf, &kept) && !AvPxFaces_WayDown(10, none, 0.0f, 0.0f, slotOf, groundOf, &kept) && !AvPxFaces_WayDown(10, 1.0f, 0.0f, none, slotOf, groundOf, &kept)
		      && !AvPxFaces_WayDown(-1, 1.0f, 0.0f, 0.0f, slotOf, groundOf, &kept) && !AvPxFaces_WayDown(10, 1.0f, 0.0f, 0.0f, slotOf, groundOf, nullptr) && kept.place == 77,
		      "a ground, a way out or a floor that is no number, no place, nowhere to write: no way down, and nothing is written");
	}

	printf("where a fall's rows end\n");
	{
		// the field's place for the water lies at 7 m, and no floor of the level is under the columns: they end at that place's ground
		std::vector<Floor> const alone = { { 0.0f, 0.0f, 2000.0f, 2000.0f, 0.0f } };
		Made const onThePlace = Falls(Platform(true), alone, 7000.0f);
		bool feet = onThePlace.falls.size() == 4u * (size_t)kAvPxFacesRows;

		for (size_t i = (size_t)kAvPxFacesRows - 1u; i < onThePlace.falls.size(); i += (size_t)kAvPxFacesRows)
		{
			feet = feet && onThePlace.falls[i].landPlace == 7 && fabsf(onThePlace.mesh.corners[onThePlace.falls[i].corner].y - 7000.0f) < 0.01f && fabsf(onThePlace.falls[i].landY - 7000.0f) < 0.01f;
		}

		Check(onThePlace.stats.brinks == 4 && onThePlace.stats.endOnThePlace == 4 && feet, "with no floor under a column near its landing place's ground, the column ends at that ground: four of four, counted");

		// the place's ground is told at 3 m, and the level's own floor under the columns lies at 3.4 m (the cell's ground is another tread): they end on the floor
		std::vector<Floor> const treads = { { 0.0f, 0.0f, 2000.0f, 2000.0f, 0.0f }, { -10000.0f, -10000.0f, 12000.0f, 12000.0f, 3400.0f } };
		Made const onTheFloor = Falls(Platform(true), treads, 3000.0f);
		bool onIt = onTheFloor.falls.size() == 4u * (size_t)kAvPxFacesRows;

		for (size_t i = (size_t)kAvPxFacesRows - 1u; i < onTheFloor.falls.size(); i += (size_t)kAvPxFacesRows)
		{
			onIt = onIt && fabsf(onTheFloor.mesh.corners[onTheFloor.falls[i].corner].y - 3400.0f) < 0.01f;
		}

		Check(onIt && onTheFloor.stats.endOnThePlace == 0, "a floor of the level under the column within a metre of the place's ground is where the rows end: on the floor that is really there");

		// a ledge 2 m over the place's ground, between the brink and the landing, is another floor's: passed by; and a floor 1.5 m UNDER the place's ground is not it either
		std::vector<Floor> const ledge = { { 0.0f, 0.0f, 2000.0f, 2000.0f, 0.0f }, { -10000.0f, -10000.0f, 12000.0f, 12000.0f, 1000.0f }, { -10000.0f, -10000.0f, 12000.0f, 12000.0f, 3000.0f } };
		std::vector<Floor> const farUnder = { { 0.0f, 0.0f, 2000.0f, 2000.0f, 0.0f }, { -10000.0f, -10000.0f, 12000.0f, 12000.0f, 4500.0f } };
		Made const pastTheLedge = Falls(Platform(true), ledge, 3000.0f), notThatFar = Falls(Platform(true), farUnder, 3000.0f);

		Check(pastTheLedge.falls.size() == 4u * (size_t)kAvPxFacesRows && fabsf(pastTheLedge.mesh.corners[pastTheLedge.falls[(size_t)kAvPxFacesRows - 1u].corner].y - 3000.0f) < 0.01f,
		      "a ledge 2 m over the landing place's ground is passed by: the rows end at the landing's own floor");
		Check(notThatFar.falls.size() == 4u * (size_t)kAvPxFacesRows && fabsf(notThatFar.mesh.corners[notThatFar.falls[(size_t)kAvPxFacesRows - 1u].corner].y - 3000.0f) < 0.01f
		      && notThatFar.stats.endOnThePlace == 4, "a floor a metre and a half under the place's ground is not the landing's: the rows end at the place's ground");
	}

	printf("where two brinks meet at a corner\n");
	{
		// a platform whose +x edge is sent to a place at 3 m and whose other edges to one at 5 m: the corners the +x edge shares take the deeper landing
		Mesh const mesh = Platform(true);
		Made made;

		made.mesh = mesh;
		made.cornersBefore = mesh.corners.size();
		made.indicesBefore = mesh.indices.size();
		AvPxFaces_AddFalls(&made.mesh.corners, &made.mesh.indices, OpenEdges(mesh), [](float, float, float, float *) { return false; },
		                   [](uint32_t, uint32_t, float outX, float, float, AvPxFacesLanding *landing) { landing->place = outX > 0.5f ? 3 : 5; landing->groundY = outX > 0.5f ? 3000.0f : 5000.0f; return true; },
		                   [](float, float, float, float, float, AvPxFacesWall *) { return false; }, 100000, 100000, &made.falls, &made.stats);

		bool deeper = made.falls.size() == 4u * (size_t)kAvPxFacesRows;

		for (AvPxFallCorner const &f : made.falls)
		{
			deeper = deeper && f.landPlace == 5 && fabsf(f.landY - 5000.0f) < 0.01f;
		}

		Check(made.stats.brinks == 4 && deeper, "a corner two brinks meet at has one column, and it is the deeper fall's: its landing is the place whose ground is the lower");
	}

	printf("the caps\n");
	{
		Made const noRoom = Falls(Platform(true), PlatformAndYard(), kTableAsTheLevel, 4 + 2 * (size_t)kAvPxFacesRows + 1);

		Check(noRoom.stats.capped > 0 && noRoom.mesh.corners.size() <= 4 + 2 * (size_t)kAvPxFacesRows + 1, "past the corners' cap no column is made, and the brinks left with no fall are counted (" +
		      std::to_string(noRoom.stats.capped) + ")");

		Made const noIndices = Falls(Platform(true), PlatformAndYard(), kTableAsTheLevel, 100000, 6 + 6 * (size_t)kAvPxFacesRows);

		Check(noIndices.stats.capped == 3 && noIndices.mesh.indices.size() == 6 + 6 * (size_t)kAvPxFacesRows, "past the indices' cap no sheet is made: one of the four, three counted");

		bool whole = true;

		for (uint32_t const index : noRoom.mesh.indices)
		{
			whole = whole && (size_t)index < noRoom.mesh.corners.size();
		}

		Check(whole, "and every index made names a corner that is there");
	}

	printf("a mesh that is not sound\n");
	{
		unsigned const bits = 0x7FC00000u;
		float none;

		memcpy(&none, &bits, sizeof(none));

		Mesh broken = Platform(true);

		broken.corners[1].x = none;

		Made const made = Falls(broken, PlatformAndYard());
		bool numbers = true;

		for (size_t i = made.cornersBefore; i < made.mesh.corners.size(); i++)
		{
			numbers = numbers && IsRealNumber(made.mesh.corners[i].x) && IsRealNumber(made.mesh.corners[i].y) && IsRealNumber(made.mesh.corners[i].z);
		}

		Check(made.stats.refused == 2 && made.stats.brinks == 2 && numbers, "a corner whose place is no number: the two edges that touch it are refused, the other two are brinks, and no corner made is no number");

		Mesh pastEnd = Platform(true);
		std::vector<Edge> edges = OpenEdges(pastEnd);

		edges.push_back({ 0u, 900u, 0 });
		edges.push_back({ 2u, 2u, 0 });
		edges.push_back({ 0u, 1u, 9000 });

		Made named;

		named.mesh = pastEnd;
		AvPxFaces_AddFalls(&named.mesh.corners, &named.mesh.indices, edges, [&](float x, float z, float underY, float *y) { return GroundUnder(PlatformAndYard(), x, z, underY, y); },
		                   [](uint32_t, uint32_t, float, float, float, AvPxFacesLanding *landing) { landing->place = 101; landing->groundY = 3000.0f; return true; },
		                   [](float, float, float, float, float, AvPxFacesWall *) { return false; }, 100000, 100000, &named.falls, &named.stats);
		Check(named.stats.refused == 3 && named.stats.brinks == 4, "an edge that names a corner past the end, one of no length, and one of a triangle past the end are refused; the rest are made");

		Mesh thin;

		thin.corners = { { 0.0f, 0.0f, 0.0f, 0 }, { 0.5f, 0.0f, 0.0f, 1 }, { 0.0f, 0.0f, 2000.0f, 2 } };
		thin.indices = { 0, 1, 2 };

		Check(Falls(thin, PlatformAndYard()).stats.refused == 1, "an edge half a millimetre long hangs no fall");

		std::vector<float> outX, outZ;

		AvPxFaces_WaysOut(broken.corners, broken.indices, 1.0f, &outX, &outZ, nullptr);
		Check(outX.size() == broken.corners.size() && outX[1] == 0.0f && outZ[1] == 0.0f, "and the ways out of a mesh with such a corner are numbers (none at it)");
	}

	printf("how far out a wall's face lies at a height\n");
	{
		// a wall of two pieces: plumb for a metre (out 0 from height 0 to 1000), then leaning out 300 over the next 2 m (to 300 at 3000)
		double const out[3] = { 0.0, 0.0, 300.0 }, y[3] = { 0.0, 1000.0, 3000.0 };

		Check(AvPxFaces_WallOutAt(2, out, y, 500.0) == 0.0f && AvPxFaces_WallOutAt(2, out, y, 1000.0) == 0.0f, "on the plumb piece: under the top edge");
		Check(fabsf(AvPxFaces_WallOutAt(2, out, y, 2000.0) - 150.0f) < 0.01f && fabsf(AvPxFaces_WallOutAt(2, out, y, 3000.0) - 300.0f) < 0.01f, "half way down the leaning piece: half its lean; at its foot, all of it");
		Check(AvPxFaces_WallOutAt(2, out, y, -500.0) == 0.0f && fabsf(AvPxFaces_WallOutAt(2, out, y, 9000.0) - 300.0f) < 0.01f, "over the top it is the top's; under the last piece, that piece's end");

		unsigned const bits = 0x7FC00000u;
		float none;

		memcpy(&none, &bits, sizeof(none));

		double const broken[3] = { 0.0, (double)none, 300.0 };

		Check(AvPxFaces_WallOutAt(0, out, y, 500.0) == 0.0f && AvPxFaces_WallOutAt(2, nullptr, y, 500.0) == 0.0f && AvPxFaces_WallOutAt(2, out, y, (double)none) == 0.0f &&
		      AvPxFaces_WallOutAt(2, broken, y, 500.0) == 0.0f && AvPxFaces_WallOutAt(2, out, broken, 500.0) == 0.0f && AvPxFaces_WallOutAt(900, out, y, 500.0) == 0.0f,
		      "no pieces, no list, a height or a piece that is no number, more pieces than a wall has: plumb (0)");
	}

	printf("the way out of a face\n");
	{
		// a floor, a riser 300 mm high along its +x edge, and the lower floor beyond: the riser's four corners look toward +x, the others nowhere
		Mesh m;

		AddRectangle(&m, 0.0f, 0.0f, 1000.0f, 1000.0f, 0.0f, true);       // corners 0 to 3: 1 and 2 on the edge x = 1000
		AddRectangle(&m, 1000.0f, 0.0f, 2000.0f, 1000.0f, 300.0f, true);  // corners 4 to 7: 4 and 7 on the edge x = 1000, 300 mm under it

		uint32_t const riser[6] = { 1, 7, 2, 1, 4, 7 };   // the high edge (1, 2) in its triangle's order, 4 under 1 and 7 under 2: a skirt's order

		m.indices.insert(m.indices.end(), riser, riser + 6);

		std::vector<float> outX, outZ;
		AvPxFacesStats ways;

		AvPxFaces_WaysOut(m.corners, m.indices, 1.0f, &outX, &outZ, &ways);
		Check(ways.faceTriangles == 2, "a riser's two triangles are a face; the two floors' four are not");
		Check(fabsf(outX[1] - 1.0f) < 0.001f && fabsf(outX[2] - 1.0f) < 0.001f && fabsf(outX[4] - 1.0f) < 0.001f && fabsf(outX[7] - 1.0f) < 0.001f &&
		      fabsf(outZ[1]) < 0.001f && fabsf(outZ[2]) < 0.001f && fabsf(outZ[4]) < 0.001f && fabsf(outZ[7]) < 0.001f,
		      "the riser's four corners look out over the lower floor (+x), length 1");
		Check(outX[0] == 0.0f && outZ[0] == 0.0f && outX[3] == 0.0f && outX[5] == 0.0f && outX[6] == 0.0f, "a corner of no face has no way out");

		// the same riser leaning 10 degrees (its foot 53 mm out from under its top): its way out is as long as the face is steep
		Mesh lean = m;

		lean.corners[4].x = lean.corners[7].x = 1053.0f;
		AvPxFaces_WaysOut(lean.corners, lean.indices, 1.0f, &outX, &outZ, &ways);
		Check(fabsf(outX[1] - 0.9848f) < 0.001f && fabsf(outZ[1]) < 0.001f, "a face that leans 10 degrees has a way out 0.985 long: its own slope, for the film's law");

		// leaning 45 degrees it is no face any more but a steep floor, and has no way out
		lean.corners[4].x = lean.corners[7].x = 1300.0f;
		AvPxFacesStats steep;

		AvPxFaces_WaysOut(lean.corners, lean.indices, 1.0f, &outX, &outZ, &steep);
		Check(steep.faceTriangles == 0 && outX[1] == 0.0f && outX[4] == 0.0f, "a face that leans 45 degrees is a steep floor: no way out");
	}

	printf("a wall's pieces turned to a corner's way\n");
	{
		// a wall whose top edge is the line x = 1000, looking +x: plumb for a metre, then stepping out 300 mm over the next two
		double const out[3] = { 0.0, 0.0, 300.0 }, y[3] = { 0.0, 1000.0, 3000.0 };
		AvPxFacesWall wall;

		Check(AvPxFaces_WallAlongWay(2, out, y, 1000.0, 0.0, 1.0, 0.0, 1000.0, 500.0, 1.0, 0.0, &wall) && wall.pieces == 2 && wall.out[0] == 0.0 && wall.out[2] == 300.0 && wall.y[1] == 1000.0,
		      "a corner on the wall's line, looking the wall's way: the pieces as they are");
		Check(AvPxFaces_WallAlongWay(2, out, y, 1000.0, 0.0, 1.0, 0.0, 980.0, 500.0, 1.0, 0.0, &wall) && fabs(wall.out[0] - 20.0) < 1e-9 && fabs(wall.out[2] - 320.0) < 1e-9,
		      "a corner 20 mm in from the line: every piece lies 20 mm further out from it");
		Check(AvPxFaces_WallAlongWay(2, out, y, 1000.0, 0.0, 1.0, 0.0, 1030.0, 500.0, 1.0, 0.0, &wall) && fabs(wall.out[0] + 30.0) < 1e-9 && fabs(wall.out[2] - 270.0) < 1e-9,
		      "a corner 30 mm out past the line: the plumb piece lies behind it (under 0: its rows hang plumb), the step still 270 mm out");
		Check(AvPxFaces_WallAlongWay(2, out, y, 1000.0, 0.0, 1.0, 0.0, 1000.0, 500.0, 0.70710678, 0.70710678, &wall) && fabs(wall.out[2] - 424.264) < 0.01,
		      "at a bend the corner looks 45 degrees off the wall's way: the step lies 424 mm out along the corner's way (300 over the share)");

		AvPxFacesWall kept;

		kept.pieces = 7;
		Check(!AvPxFaces_WallAlongWay(2, out, y, 1000.0, 0.0, 1.0, 0.0, 1000.0, 500.0, 0.2, 0.98, &kept) && !AvPxFaces_WallAlongWay(2, out, y, 1000.0, 0.0, 1.0, 0.0, 1000.0, 500.0, -1.0, 0.0, &kept) &&
		      kept.pieces == 7,
		      "a wall that looks across the corner's way, or the other way, is not its wall, and nothing is written");

		unsigned const bits = 0x7FC00000u;
		float none;

		memcpy(&none, &bits, sizeof(none));

		double const broken[3] = { 0.0, (double)none, 300.0 };

		Check(!AvPxFaces_WallAlongWay(0, out, y, 1000.0, 0.0, 1.0, 0.0, 1000.0, 500.0, 1.0, 0.0, &kept) && !AvPxFaces_WallAlongWay(900, out, y, 1000.0, 0.0, 1.0, 0.0, 1000.0, 500.0, 1.0, 0.0, &kept) &&
		      !AvPxFaces_WallAlongWay(2, broken, y, 1000.0, 0.0, 1.0, 0.0, 1000.0, 500.0, 1.0, 0.0, &kept) && !AvPxFaces_WallAlongWay(2, out, broken, 1000.0, 0.0, 1.0, 0.0, 1000.0, 500.0, 1.0, 0.0, &kept) &&
		      !AvPxFaces_WallAlongWay(2, out, y, (double)none, 0.0, 1.0, 0.0, 1000.0, 500.0, 1.0, 0.0, &kept) && !AvPxFaces_WallAlongWay(2, out, y, 1000.0, 0.0, 1.0, 0.0, 1000.0, 500.0, (double)none, 0.0, &kept) &&
		      !AvPxFaces_WallAlongWay(2, out, y, 1000.0, 0.0, 1.0, 0.0, 1000.0, 500.0, 1.0, 0.0, nullptr) && !AvPxFaces_WallAlongWay(2, nullptr, y, 1000.0, 0.0, 1.0, 0.0, 1000.0, 500.0, 1.0, 0.0, &kept) &&
		      kept.pieces == 7,
		      "no pieces, more than a wall has, a piece, a place or a way that is no number, nowhere to write, no list: no wall, and nothing is written");
	}

	if (checksFailed)
	{
		printf("SOME CHECKS FAILED: %d\n", checksFailed);
		return 1;
	}

	printf("All %d checks passed\n", checksRun);
	return 0;
}
