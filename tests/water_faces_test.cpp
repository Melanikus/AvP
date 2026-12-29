// The test for avpx/game/weather-water/water_faces.h: THE FALLS OF THE ONE WATER SURFACE, AND THE WAY OUT OF EVERY FACE. Small meshes built here (a platform
// over a yard, a floor that goes on, a step up, a bend, a floor with no ground under its edge) are given to the header, and what it adds is checked: which
// open edges are brinks; a column under each brink corner, shared where two brink edges meet; every foot on its landing's ground; the rows' heights; the
// sheet's front toward the low side whichever way the ground is wound; the way out at every corner; the caps; and a mesh that is not sound (a place that is
// no number, an index past the corners, an edge of no length). Written 2026-12-24 for the AvP port. tests/build.ps1 compiles this with the game's own /O2
// /fp:fast, and the program gives back a non-zero result if any check failed. It runs none of the game.

#include <math.h>
#include <stdio.h>
#include <string.h>

#include <algorithm>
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

int main()
{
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

	printf("The risers the field carries (a join between two floors' edges is kept only where the field passes water between their places):\n");
	{
		// THE ONE QUESTION
		auto const never = [](int32_t, int32_t) { return (int)kAvPxRiserWayNone; };
		auto const always = [](int32_t, int32_t) { return (int)kAvPxRiserWayLevel; };
		auto const fallsDown = [](int32_t, int32_t) { return (int)kAvPxRiserWayFall; };

		Check(AvPxRiser_Kind(5, 5, never) == kAvPxRiserOnePlace, "both edges in one place (a tread and the next, a kerb): laid, whatever the table says");
		Check(AvPxRiser_Kind(5, 9, always) == kAvPxRiserLevel && AvPxRiser_Kind(5, 9, never) == kAvPxRiserNoWay, "two places: laid where the table passes water between them as level ground, not laid where it passes none");
		Check(AvPxRiser_Kind(5, 9, fallsDown) == kAvPxRiserFall && !AvPxRiser_IsLaid(kAvPxRiserFall),
			"two places the table passes water between as a FALL: not laid: the upper edge stays a brink and the fall hangs from it (a join there showed the lower floor's water up the wall)");
		Check(AvPxRiser_Kind(-1, 9, always) == kAvPxRiserNoPlace && AvPxRiser_Kind(5, -1, always) == kAvPxRiserNoPlace, "an edge with no place carries no water: not laid");
		Check(AvPxRiser_IsLaid(kAvPxRiserOnePlace) && AvPxRiser_IsLaid(kAvPxRiserLevel) && !AvPxRiser_IsLaid(kAvPxRiserNoWay) && !AvPxRiser_IsLaid(kAvPxRiserNoPlace), "laid: one place, or passed; nothing else");

		// A MESH: a street (y 0, x 0..1000) and a roof over the next cell (y -5000, x 1000..2000), their edges on one another at x 1000, joined by the
		// builder with a face of two triangles, its front toward the low side (the street). And a second join further along z, a stair's riser (300 mm)
		Mesh m;
		auto const quad = [&m](float x0, float z0, float x1, float z1, float y)
		{
			uint32_t const first = (uint32_t)m.corners.size();

			m.corners.push_back({ x0, y, z0, 0 });
			m.corners.push_back({ x1, y, z0, 0 });
			m.corners.push_back({ x1, y, z1, 0 });
			m.corners.push_back({ x0, y, z1, 0 });

			for (uint32_t i : { 0u, 2u, 1u, 0u, 3u, 2u })
			{
				m.indices.push_back(first + i);
			}
		};

		quad(0.0f, 0.0f, 1000.0f, 1000.0f, 0.0f);          // 0..3: the street, a place 1
		quad(1000.0f, 0.0f, 2000.0f, 1000.0f, -5000.0f);   // 4..7: the roof 5 m over the next cell, a place 2
		quad(0.0f, 2000.0f, 1000.0f, 3000.0f, 0.0f);       // 8..11: a tread, a place 3
		quad(1000.0f, 2000.0f, 2000.0f, 3000.0f, -300.0f); // 12..15: the next tread 300 mm up, a place 4

		size_t const floors = m.indices.size();

		// the two joins: the street's edge (corners 1, 2 at x 1000) under the roof's (4, 7); the tread's (9, 10) under the next tread's (12, 15)
		for (uint32_t i : { 1u, 4u, 2u, 2u, 4u, 7u, 9u, 12u, 10u, 10u, 12u, 15u })
		{
			m.indices.push_back(i);
		}

		// the place of an edge: which side of x 1000 the probe is on, and which pair of floors by z
		auto const placeOfEdge = [](double x, double z, double, uint32_t) -> int32_t { return z < 1500.0 ? (x < 1000.0 ? 1 : 2) : (x < 1000.0 ? 3 : 4); };
		// the table: the two treads pass water; the street and the roof pass none
		auto const stairOnly = [](int32_t a, int32_t b) { return ((a == 3 && b == 4) || (a == 4 && b == 3)) ? (int)kAvPxRiserWayLevel : (int)kAvPxRiserWayNone; };

		AvPxRiserStats stats;
		std::vector<uint32_t> kept = m.indices;

		AvPxRiser_KeepTheCarried(m.corners, &kept, 1000.0, placeOfEdge, stairOnly, &stats);
		Check(stats.risers == 2 && stats.byKind[kAvPxRiserLevel] == 1 && stats.byKind[kAvPxRiserNoWay] == 1 && stats.trianglesDropped == 2,
			"a roof's edge over a street's edge with no water passed between them is NOT joined; a stair's riser the table passes water over IS");
		Check(kept.size() == m.indices.size() - 6u && std::equal(kept.begin(), kept.begin() + (std::ptrdiff_t)floors, m.indices.begin())
			&& std::equal(kept.begin() + (std::ptrdiff_t)floors, kept.end(), m.indices.begin() + (std::ptrdiff_t)floors + 6),
			"the roof's two triangles are taken out; every floor's and the stair's riser's stay, in their order");
		Check(stats.tallestLaid > 299.0 && stats.tallestLaid < 301.0 && stats.tallestLaidUpper == 4 && stats.tallestLaidLower == 3 && stats.tallestNotLaid > 4999.0 && stats.tallestNotLaid < 5001.0,
			"the tallest laid is said with its two places (so a tall one can only be a fall the field has), and the tallest not laid");

		// the same mesh where the field DOES pass the roof's water down to the street, as a fall: that join is taken out too (the fall hangs from the brink)
		kept = m.indices;
		AvPxRiser_KeepTheCarried(m.corners, &kept, 1000.0, placeOfEdge, [](int32_t a, int32_t b) { return (a + b == 3) ? (int)kAvPxRiserWayFall : (int)kAvPxRiserWayLevel; }, &stats);
		Check(kept.size() == m.indices.size() - 6u && stats.risers == 2 && stats.byKind[kAvPxRiserFall] == 1 && stats.byKind[kAvPxRiserLevel] == 1 && stats.trianglesDropped == 2,
			"where the table passes the roof's water down to the street as a fall, the join is taken out and the stair's riser stays");

		// an edge whose floor has no place: not laid
		kept = m.indices;
		AvPxRiser_KeepTheCarried(m.corners, &kept, 1000.0, [](double x, double z, double, uint32_t) -> int32_t { return z < 1500.0 ? (x < 1000.0 ? 1 : -1) : 3; }, stairOnly, &stats);
		Check(stats.byKind[kAvPxRiserNoPlace] == 1 && stats.byKind[kAvPxRiserOnePlace] == 1 && kept.size() == m.indices.size() - 6u, "a join to an edge with no place is not laid; a join inside one place is");

		// the other winding (a level whose ground is wound the other way): the same answers
		Mesh turned = m;

		for (size_t t = 0; t + 2 < turned.indices.size(); t += 3)
		{
			std::swap(turned.indices[t + 1], turned.indices[t + 2]);
		}

		kept = turned.indices;
		AvPxRiser_KeepTheCarried(turned.corners, &kept, 1000.0, placeOfEdge, stairOnly, &stats);
		Check(stats.risers == 2 && stats.byKind[kAvPxRiserLevel] == 1 && stats.byKind[kAvPxRiserNoWay] == 1 && kept.size() == turned.indices.size() - 6u, "a mesh wound the other way gives the same answers");

		// hostile lists (Tao 3): an index past the corners, a place that is no number: left as they are, nothing read past the lists
		kept = m.indices;
		kept.push_back(999u);
		kept.push_back(1u);
		kept.push_back(2u);
		AvPxRiser_KeepTheCarried(m.corners, &kept, 1000.0, placeOfEdge, stairOnly, &stats);
		Check(kept.size() == m.indices.size() - 6u + 3u && kept[kept.size() - 3] == 999u, "a triangle with a corner past the list is left as it is");
		AvPxRiser_KeepTheCarried(m.corners, nullptr, 1000.0, placeOfEdge, stairOnly, &stats);
		Check(stats.risers == 0, "no list of indices: nothing counted");

		// A JOIN THE MESH DOES NOT TELL (no floor's triangle on its edges, so which side each floor lies on is not known): it is MEASURED all the same (the y its own
		// corners span), and judged by the field's own line: taller than level ground can be, it is not laid; no taller, it stays. Two free-standing faces at
		// x 5000: one 4 m tall, one 300 mm
		Mesh loose = m;
		uint32_t const firstLoose = (uint32_t)loose.corners.size();

		loose.corners.push_back({ 5000.0f, 0.0f, 0.0f, 0 });
		loose.corners.push_back({ 5000.0f, -4000.0f, 0.0f, 0 });
		loose.corners.push_back({ 5000.0f, 0.0f, 1000.0f, 0 });
		loose.corners.push_back({ 5000.0f, -4000.0f, 1000.0f, 0 });
		loose.corners.push_back({ 5000.0f, 0.0f, 2000.0f, 0 });
		loose.corners.push_back({ 5000.0f, -300.0f, 2000.0f, 0 });
		loose.corners.push_back({ 5000.0f, 0.0f, 3000.0f, 0 });
		loose.corners.push_back({ 5000.0f, -300.0f, 3000.0f, 0 });

		for (uint32_t i : { 0u, 1u, 2u, 2u, 1u, 3u, 4u, 5u, 6u, 6u, 5u, 7u })
		{
			loose.indices.push_back(firstLoose + i);
		}

		kept = loose.indices;
		AvPxRiser_KeepTheCarried(loose.corners, &kept, 1000.0, placeOfEdge, stairOnly, &stats);
		Check(stats.risers == 4 && stats.byKind[kAvPxRiserNotTold] == 1 && stats.byKind[kAvPxRiserNotToldTall] == 1 && !AvPxRiser_IsLaid(kAvPxRiserNotToldTall) && AvPxRiser_IsLaid(kAvPxRiserNotTold),
			"a join the mesh does not tell is measured by its own corners: taller than the field's level ground can be, it is not laid; no taller, it stays");
		Check(kept.size() == loose.indices.size() - 12u && stats.tallestNotLaid > 4999.0 && stats.tallestLaid > 299.0 && stats.tallestLaid < 301.0,
			"the tall untold join's two triangles are taken out with the roof's; the tallest laid counts the untold ones too");
		Check(stats.singles == 0 && stats.noWayShort == 0, "no join here is a lone triangle, and no join with no way is short enough to be a stair's");

		// THE EDGES THE TAKING-OUT OPENED, given back by side: the upper floor's is asked for a fall like any open edge; the lower floor's is a wall's foot
		std::vector<std::pair<uint32_t, uint32_t> > openedUpper, openedLower;

		kept = m.indices;
		AvPxRiser_KeepTheCarried(m.corners, &kept, 1000.0, placeOfEdge, stairOnly, &stats, &openedUpper, &openedLower);
		Check(openedUpper.size() == 1 && openedLower.size() == 1 && std::min(openedUpper[0].first, openedUpper[0].second) == 4u && std::max(openedUpper[0].first, openedUpper[0].second) == 7u
			&& std::min(openedLower[0].first, openedLower[0].second) == 1u && std::max(openedLower[0].first, openedLower[0].second) == 2u,
			"the join taken out gives back its two edges: the roof's (the upper floor's end) and the street's (the wall's foot)");

		// a short join with no way in the table (a stair whose two treads the table does not pair): not laid, and COUNTED, since it is where a gap would show
		kept = m.indices;
		AvPxRiser_KeepTheCarried(m.corners, &kept, 1000.0, placeOfEdge, [](int32_t, int32_t) { return (int)kAvPxRiserWayNone; }, &stats);
		Check(stats.byKind[kAvPxRiserNoWay] == 2 && stats.noWayShort == 1, "a join with no way that is no taller than level ground can be is counted apart: a stair's gap");

		// SOURCE: the surface's maker asks it of the builder's mesh before the open edges are found, so an upper edge left open is asked for a fall
		std::string level;
		{
			std::string path = __FILE__;   // (/FC in this test's settings: the whole path of this file)
			std::string::size_type const tests = path.rfind("tests");
			FILE *const file = tests == std::string::npos ? nullptr : fopen((path.substr(0, tests) + "avpx/game/weather-water/avpx_rain_roofs_level.cpp").c_str(), "rb");

			if (file)
			{
				char piece[4096];
				size_t got = 0;

				while ((got = fread(piece, 1, sizeof(piece), file)) > 0)
				{
					level.append(piece, got);
				}

				fclose(file);
			}
		}

		std::string::size_type const built = level.find("FloodSnow::BuildSnowGround(view, floors, floorCount, inCell, &mesh, nullptr, &whole, nullptr, &risers, true, true);");
		std::string::size_type const asked = level.find("AvPxRiser_KeepTheCarried(mesh.corners, &mesh.indices, (double)AvPxBuildUpCardInputs.stepUp, placeOfEdge, passes, &riserStats, &riserUpperEdges, &riserLowerEdges);");
		std::string::size_type const opened = level.find("FloodSnow::FindOpenEdges(mesh, &open);");
		std::string::size_type const falls = level.find("AvPxFaces_AddFalls(&mesh.corners, &mesh.indices, open,");

		Check(built != std::string::npos && asked != std::string::npos && opened != std::string::npos && falls != std::string::npos && built < asked && asked < opened && opened < falls,
			"SOURCE: the surface's maker takes out the joins the field does not carry after the builder has made them and before the open edges and the falls are found");
		Check(level.find("AvPxBuildUpCardInputs.stepUp") != std::string::npos && level.find("slotOf(a, side, &to) && to == b") != std::string::npos && level.find("AvPx water surface: the risers the field carries: of ") != std::string::npos,
			"SOURCE: the answer is the card's own table's (the same one the falls ask), and the log says what became of the joins");
		std::string::size_type const feetKept = level.find("if (!feet.count(keyOf(edge.a, edge.b))");
		Check(feetKept != std::string::npos && opened < feetKept && feetKept < falls && level.find("open.swap(asked);") != std::string::npos,
			"SOURCE: the lower edge of a join taken out is the foot of a wall: it is kept from the falls, between the open edges' finding and the falls' making");
	}

	if (checksFailed)
	{
		printf("SOME CHECKS FAILED: %d\n", checksFailed);
		return 1;
	}

	printf("All %d checks passed\n", checksRun);
	return 0;
}
