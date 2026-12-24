// The test for avpx/game/weather-water/water_faces.h: THE FALLS OF THE ONE WATER SURFACE, AND THE WAY OUT OF EVERY FACE. Small meshes built here (a platform
// over a yard, a floor that goes on, a step up, a bend, a floor with no ground under its edge) are given to the header, and what it adds is checked: which
// open edges are brinks; a column under each brink corner, shared where two brink edges meet; every foot on its landing's ground; the rows' heights; the
// sheet's front toward the low side whichever way the ground is wound; the way out at every corner; the caps; and a mesh that is not sound (a place that is
// no number, an index past the corners, an edge of no length). Written 2026-12-24 for the AvP port. tests/build.ps1 compiles this with the game's own /O2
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

// (walls: whether a wall stands under every brink; lean: how far out it lies for each mm below the brink, as one piece 100 m tall; 0 a plumb wall)
static Made Falls(Mesh mesh, std::vector<Floor> const &floors, float lowestY = 50000.0f, size_t mostCorners = 100000, size_t mostIndices = 100000, bool walls = true, float lean = 0.0f)
{
	Made made;

	made.mesh = mesh;
	made.cornersBefore = mesh.corners.size();
	made.indicesBefore = mesh.indices.size();
	AvPxFaces_AddFalls(&made.mesh.corners, &made.mesh.indices, OpenEdges(mesh), [&](float x, float z, float underY, float *y) { return GroundUnder(floors, x, z, underY, y); },
	                   [walls, lean](float, float y, float, float, float, AvPxFacesWall *wall)
	                   {
		                   wall->pieces = 1;
		                   wall->out[0] = 0.0;
		                   wall->y[0] = (double)y;
		                   wall->out[1] = (double)lean * 100000.0;
		                   wall->y[1] = (double)y + 100000.0;
		                   return walls;
	                   },
	                   lowestY, mostCorners, mostIndices, &made.falls, &made.stats);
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
			lands = lands && f.hasLanding && f.hasWall && fabsf(f.landY - 3000.0f) < 0.01f && (f.landX < 0.0f || f.landX > 2000.0f || f.landZ < 0.0f || f.landZ > 2000.0f);
		}

		Check(rests, "every row's corner rests plumb under its brink corner, which is a corner of the floor's own" + which);
		Check(squares, "the rows' heights go by the square of the row (closer together at the top)" + which);
		Check(feet, "every foot is on the yard's ground" + which);
		Check(copies, "a fall's corner is a copy of its brink's corner, with its own height" + which);
		Check(lands, "each knows its landing's point (outside the platform, at the yard's height), that it lands, and the wall under its brink" + which);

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
		Made const plumb = Falls(Platform(true), PlatformAndYard());
		bool diagonal = true;

		for (AvPxFallCorner const &f : plumb.falls)
		{
			Corner const &top = plumb.mesh.corners[f.brink];

			// each of the platform's corners is a bend of 90 degrees: its landing lies out along the diagonal, the same distance along x and along z
			diagonal = diagonal && fabsf(fabsf(f.landX - top.x) - fabsf(f.landZ - top.z)) < 0.01f && fabsf(f.landX - top.x) > 50.0f;
		}

		Check(diagonal, "at a bend the column looks between its two brink edges: its landing is asked for out along the diagonal, whichever edge was found first");

		// a wall that leans out 100 mm for each metre down: every row rests that far out along its corner's way
		Made const leaning = Falls(Platform(true), PlatformAndYard(), 50000.0f, 100000, 100000, true, 0.1f);
		bool onTheWall = true;

		for (AvPxFallCorner const &f : leaning.falls)
		{
			Corner const &top = leaning.mesh.corners[f.brink], &c = leaning.mesh.corners[f.corner];
			float const outX = top.x < 1000.0f ? -0.70711f : 0.70711f, outZ = top.z < 1000.0f ? -0.70711f : 0.70711f;

			onTheWall = onTheWall && fabsf(c.x - (top.x + outX * 0.1f * f.below)) < 0.05f && fabsf(c.z - (top.z + outZ * 0.1f * f.below)) < 0.05f;
		}

		Check(onTheWall, "under a brink whose wall leans out, each row rests on the wall at its own height, not inside it");

		Made const wild = Falls(Platform(true), PlatformAndYard(), 50000.0f, 100000, 100000, true, 1000.0f);
		Made const back = Falls(Platform(true), PlatformAndYard(), 50000.0f, 100000, 100000, true, -3.0f);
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
		Check(leaning.stats.onWalls == 4 && Falls(Platform(true), PlatformAndYard(), 50000.0f, 100000, 100000, false, 0.1f).stats.onWalls == 0, "the brink corners with a wall under them are counted: all four, or none");

		// a wall of two pieces under each corner: plumb for the first metre, then stepping out 300 mm over the next two (the yard is 3 m down)
		// and one told with more pieces than a wall has, or with none: no wall, and the rows hang plumb
		auto const with = [](int pieces)
		{
			Made made;

			made.mesh = Platform(true);
			AvPxFaces_AddFalls(&made.mesh.corners, &made.mesh.indices, OpenEdges(made.mesh), [&](float x, float z, float underY, float *y) { return GroundUnder(PlatformAndYard(), x, z, underY, y); },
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
			                   50000.0f, 100000, 100000, &made.falls, &made.stats);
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
	}

	{
		// a floor 2 mm lower outside is the same floor going on (within the seam's height); one 20 mm lower is a brink
		std::vector<Floor> nearly = { { 0.0f, 0.0f, 2000.0f, 2000.0f, 0.0f }, { -10000.0f, -10000.0f, 12000.0f, 12000.0f, 2.0f } };
		std::vector<Floor> lower = { { 0.0f, 0.0f, 2000.0f, 2000.0f, 0.0f }, { -10000.0f, -10000.0f, 12000.0f, 12000.0f, 20.0f } };

		Check(Falls(Platform(true), nearly).stats.brinks == 0 && Falls(Platform(true), lower).stats.brinks == 4, "ground 2 mm under an edge is the floor going on; 20 mm under it is a brink");
	}

	printf("no ground under a brink\n");
	{
		std::vector<Floor> const alone = { { 0.0f, 0.0f, 2000.0f, 2000.0f, 0.0f } };
		Made const made = Falls(Platform(true), alone, 7000.0f);
		bool feet = true;

		for (size_t i = (size_t)kAvPxFacesRows - 1u; i < made.falls.size(); i += (size_t)kAvPxFacesRows)
		{
			feet = feet && !made.falls[i].hasLanding && fabsf(made.mesh.corners[made.falls[i].corner].y - 7000.0f) < 0.01f;
		}

		Check(made.stats.brinks == 4 && made.stats.noLanding == 4 && feet, "a floor with nothing under its edges: four brinks, each column ending at the lowest height given, marked as having no landing");

		Made const lowestOver = Falls(Platform(true), alone, -500.0f);

		Check(lowestOver.falls.size() == 4u * (size_t)kAvPxFacesRows && lowestOver.mesh.corners[lowestOver.falls[(size_t)kAvPxFacesRows - 1u].corner].y > 0.0f,
		      "a lowest height that is over the brink still gives a column that goes down");
	}

	printf("the caps\n");
	{
		Made const noRoom = Falls(Platform(true), PlatformAndYard(), 50000.0f, 4 + 2 * (size_t)kAvPxFacesRows + 1);

		Check(noRoom.stats.capped > 0 && noRoom.mesh.corners.size() <= 4 + 2 * (size_t)kAvPxFacesRows + 1, "past the corners' cap no column is made, and the brinks left with no fall are counted (" +
		      std::to_string(noRoom.stats.capped) + ")");

		Made const noIndices = Falls(Platform(true), PlatformAndYard(), 50000.0f, 100000, 6 + 6 * (size_t)kAvPxFacesRows);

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
		                   [](float, float, float, float, float, AvPxFacesWall *) { return false; }, 50000.0f, 100000, 100000, &named.falls, &named.stats);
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

	printf("the brink a fall's sheet hangs from\n");
	{
		Made const made = Falls(Platform(true), PlatformAndYard());
		std::vector<Edge> const open = OpenEdges(Platform(true));
		bool each = true;
		uint32_t a = 0, b = 0;
		size_t sheets = 0;

		for (; AvPxFaces_BrinkOfSheet(made.mesh.indices, made.indicesBefore, sheets, &a, &b); sheets++)
		{
			each = each && sheets < open.size() && a == open[sheets].a && b == open[sheets].b;
		}

		Check(sheets == 4 && each, "a platform's four sheets name its four open edges, each with its two corners in the edge's own order");
		Check(!AvPxFaces_BrinkOfSheet(made.mesh.indices, made.indicesBefore, 4, &a, &b) && !AvPxFaces_BrinkOfSheet(made.mesh.indices, made.mesh.indices.size() + 9, 0, &a, &b) &&
		      !AvPxFaces_BrinkOfSheet(made.mesh.indices, made.indicesBefore, 0, nullptr, &b) && !AvPxFaces_BrinkOfSheet(made.mesh.indices, made.mesh.indices.size() - 6, 0, &a, &b),
		      "past the last sheet, a start past the mesh's end, nowhere to write, or less than a whole sheet left: none");
	}

	printf("a wall rising at a brink (the measure of what the wall feet's list missed)\n");
	{
		struct Wall
		{
			int corners;
			int x[8], y[8], z[8];
		};

		// the brink: an edge along z at x = 1000, 2 m long, at height 0 (y grows down: a wall that rises has smaller y)
		auto const rises = [](Wall const &w) { return AvPxFaces_WallRisesAt(w, 8, 1000.0f, 0.0f, 0.0f, 1000.0f, 0.0f, 2000.0f); };
		// an upright rectangle in the plane x = at, from z0 to z1, from the height `bottom` up to `top`
		auto const along = [](int at, int z0, int z1, int bottom, int top) { return Wall{ 4, { at, at, at, at }, { bottom, bottom, top, top }, { z0, z1, z1, z0 } }; };

		Check(rises(along(1000, 0, 2000, 0, -2500)), "a wall 2.5 m tall standing on the brink's edge rises at it");
		Check(rises(along(1060, 0, 2000, 0, -2500)) && rises(along(940, 0, 2000, 120, -2500)) && !rises(along(1150, 0, 2000, 0, -2500)),
		      "60 mm out from the edge, or 60 mm in and sunk into the ground: it still stands at the brink; 150 mm out it does not");
		Check(!rises(along(1000, 0, 2000, 3000, 0)), "the wall UNDER the brink, the one the fall runs down, does not rise at it");
		Check(!rises(along(1000, 0, 2000, 0, -30)) && rises(along(1000, 0, 2000, 0, -50)), "a lip of paint 30 mm tall is no wall; 50 mm is");
		Check(!rises(along(1000, 0, 2000, -2000, -2500)), "a lintel 2 m over the brink (a doorway's top) is no wall standing at it");
		Check(!rises(along(1000, 0, 800, 0, -2500)) && rises(along(1000, 900, 5000, 0, -2500)), "a wall that ends before the brink's middle does not stand at it; one that starts before it and goes on does");
		Check(!rises(Wall{ 4, { 500, 1500, 1500, 500 }, { 0, 0, -2500, -2500 }, { 1000, 1000, 1000, 1000 } }), "a wall ACROSS the brink (a pillar's side, a wall the brink runs into) does not");
		Check(!rises(Wall{ 4, { 1000, 1000, 1900, 1900 }, { 0, 0, -2500, -2500 }, { 0, 2000, 2000, 0 } }), "a face leaning 20 degrees is no wall");
		Check(rises(Wall{ 4, { 1000, 1000, 1200, 1200 }, { 0, 0, -2500, -2500 }, { 0, 2000, 2000, 0 } }), "one leaning under 5 degrees is");

		unsigned const bits = 0x7FC00000u;
		float none;

		memcpy(&none, &bits, sizeof(none));

		Wall const good = along(1000, 0, 2000, 0, -2500);
		Wall two = good, many = good, flat = good;

		two.corners = 2;
		many.corners = 900;
		flat.y[2] = flat.y[3] = 0;   // (all its corners at one height and on one line seen from above: no area)

		Check(!rises(two) && !rises(many) && !rises(flat), "a polygon of two corners, of more than a polygon has, or of no area: no wall");
		Check(!AvPxFaces_WallRisesAt(good, 8, none, 0.0f, 0.0f, 1000.0f, 0.0f, 2000.0f) && !AvPxFaces_WallRisesAt(good, 8, 1000.0f, 0.0f, 0.0f, 1000.0f, none, 2000.0f) &&
		      !AvPxFaces_WallRisesAt(good, 8, 1000.0f, 0.0f, 1000.0f, 1000.0f, 0.0f, 1000.2f),
		      "a brink with an end that is no number, or half a millimetre long: none");
	}

	if (checksFailed)
	{
		printf("SOME CHECKS FAILED: %d\n", checksFailed);
		return 1;
	}

	printf("All %d checks passed\n", checksRun);
	return 0;
}
