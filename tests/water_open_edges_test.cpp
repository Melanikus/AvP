// The test for avpx/game/weather-water/water_open_edges.h: THE OPEN EDGES OF THE ONE WATER SURFACE'S MESH, FOUND BY COUNTING. It must answer exactly as the
// finder it stands in for (flood_snow_view.h FindOpenEdges, which sorts every edge of the mesh), so the two are run here on the same lists and their answers
// compared whole, entry for entry in order: small meshes made by hand for the cases that could part them (an edge of three triangles, an edge listed twice in
// one triangle, a triangle that is one corner), a welded sheet, meshes of chance by a fixed seed, and lists that are not what they say (Tao 3). Then the
// game's own text: the surface's maker asks the counted finder and keeps the sort where it gives no answer. Written 2026-12-29 for the AvP port.
// tests/build.ps1 compiles this with the game's own /O2 /fp:fast, and the program gives back a non-zero result if any check failed. It runs none of the game.

#include <stdio.h>
#include <string.h>

#include <string>
#include <vector>

#include "flood_snow_view.h"
#include "water_open_edges.h"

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

// chance by a fixed seed (the same numbers on every machine)
static uint32_t chanceState = 20261229u;

static uint32_t Chance(uint32_t under)
{
	chanceState = chanceState * 1664525u + 1013904223u;
	return under ? (chanceState >> 8) % under : 0u;
}

// the two finders on one list: whether the counted one answered, and whether its list is the sorted one's, entry for entry in order
static bool SameOpenEdges(std::vector<uint32_t> const &indices, size_t cornerCount, size_t *found = nullptr)
{
	FloodSnow::SnowMesh mesh;
	std::vector<FloodSnow::SnowOpenEdge> sorted, counted;

	mesh.indices = indices;
	FloodSnow::FindOpenEdges(mesh, &sorted);

	bool const answered = AvPxSurface_OpenEdges(indices.data(), indices.size(), cornerCount, &counted);

	if (found)
	{
		*found = sorted.size();
	}

	if (!answered || sorted.size() != counted.size())
	{
		return false;
	}

	for (size_t i = 0; i < sorted.size(); i++)
	{
		if (sorted[i].a != counted[i].a || sorted[i].b != counted[i].b || sorted[i].triangle != counted[i].triangle)
		{
			return false;
		}
	}

	return true;
}

// The game's own text, its line ends made one kind. /FC in this test's settings makes __FILE__ the whole path of this file, so the repository's top is found from it
static std::string TextOf(const char *name)
{
	std::string path = __FILE__;
	std::string::size_type const tests = path.rfind("tests");
	std::string text;
	FILE *const file = tests == std::string::npos ? nullptr : fopen((path.substr(0, tests) + name).c_str(), "rb");

	if (file)
	{
		char piece[4096];
		size_t got = 0;

		while ((got = fread(piece, 1, sizeof(piece), file)) > 0)
		{
			for (size_t i = 0; i < got; i++)
			{
				if (piece[i] != '\r')
				{
					text += piece[i];
				}
			}
		}

		fclose(file);
	}

	return text;
}

int main()
{
	size_t found = 0;

	printf("THE OPEN EDGES, counted, against the sort's: the same list in the same order:\n");
	Check(SameOpenEdges({ 0, 1, 2 }, 3, &found) && found == 3, "one triangle: its three edges, as the sort gives them");
	Check(SameOpenEdges({ 0, 1, 2, 2, 1, 3 }, 4, &found) && found == 4, "two triangles on one edge: four open, the shared one not");
	Check(SameOpenEdges({ 0, 1, 2, 2, 1, 3, 1, 2, 4 }, 5, &found) && found == 6, "an edge of three triangles is shared, not open, in both");
	Check(SameOpenEdges({ 0, 1, 0, 0, 1, 2 }, 3, &found) && found == 2, "an edge listed twice in one triangle (a, b, a): both of them count, and its edge from a corner to itself is passed over");
	Check(SameOpenEdges({ 5, 5, 5, 7, 7, 3 }, 8, &found) && found == 0, "a triangle that is one corner has no edge; one that is two corners has one edge twice, so none open");
	Check(SameOpenEdges({ 9, 4, 7, 7, 4, 2, 2, 9, 7, 4, 9, 2 }, 10, &found) && found == 0, "a closed shape of four triangles has none, whatever order its corners are numbered in");
	Check(SameOpenEdges({ 3, 0, 2, 0, 3, 1 }, 4, &found) && found == 4, "the corners in the triangle's own turn (a then b) and the triangle's place, with the higher corner first in the list");
	Check(SameOpenEdges({ 0, 1, 2 }, 1000, &found) && found == 3, "corners the list never names change nothing");

	{
		bool all = true;
		long long edges = 0;

		for (int round = 0; round < 400 && all; round++)
		{
			size_t const corners = 3u + Chance(60u), triangles = 1u + Chance(200u);
			std::vector<uint32_t> list(triangles * 3u);

			for (uint32_t &i : list)
			{
				i = Chance((uint32_t)corners);
			}

			all = SameOpenEdges(list, corners, &found);
			edges += (long long)found;
		}

		Check(all && edges > 1000, "four hundred meshes of chance (few corners, so edges of many triangles and corners doubled in a triangle are common): every list the same, " + std::to_string(edges) + " open edges in all");
	}

	{
		// a sheet of squares, two triangles each, welded: the open edges are its outline
		int const side = 40;
		std::vector<uint32_t> list;

		for (int z = 0; z < side; z++)
		{
			for (int x = 0; x < side; x++)
			{
				uint32_t const a = (uint32_t)(z * (side + 1) + x), b = a + 1u, c = a + (uint32_t)(side + 1), d = c + 1u;
				uint32_t const two[6] = { a, b, c, c, b, d };

				list.insert(list.end(), two, two + 6);
			}
		}

		Check(SameOpenEdges(list, (size_t)(side + 1) * (size_t)(side + 1), &found) && found == (size_t)(4 * side), "a welded sheet of forty squares a side: its outline's 160 edges, in the sort's order");
	}

	{
		// A FAN OF SLIVERS ROUND ONE CORNER: corner 0 is the lower corner of every edge from it, twenty thousand of them, and every rim edge of the fan's
		// outer ring stands alone. The order of a corner's many edges must still be the sort's
		std::vector<uint32_t> fan;
		uint32_t const spokes = 20000u;

		for (uint32_t k = 1; k <= spokes; k++)
		{
			uint32_t const tri[3] = { 0u, k, k % spokes + 1u };

			fan.insert(fan.end(), tri, tri + 3);
		}

		Check(SameOpenEdges(fan, (size_t)spokes + 1u, &found) && found == (size_t)spokes, "a closed fan of twenty thousand slivers round one corner: its rim's edges, in the sort's order");

		std::vector<uint32_t> openFan(fan.begin(), fan.end() - 3);

		Check(SameOpenEdges(openFan, (size_t)spokes + 1u, &found) && found == (size_t)spokes + 1u, "the same fan with one sliver out: the rim and the two spokes left alone, in the sort's order");
	}

	printf("LISTS THAT ARE NOT WHAT THEY SAY (Tao 3): no table is ever sized by a number out of the list:\n");
	{
		std::vector<FloodSnow::SnowOpenEdge> open(3);
		uint32_t const past[3] = { 0, 1, 4000000000u }, atTheEnd[3] = { 0, 1, 3 }, few[2] = { 0, 1 }, fine[3] = { 0, 1, 2 };

		Check(!AvPxSurface_OpenEdges(past, 3, 3, &open) && open.empty() && !AvPxSurface_OpenEdges(atTheEnd, 3, 3, &open),
			"a corner's number past the corners, far past or by one: no answer and nothing made (the caller keeps the sort, which takes any number)");
		Check(!AvPxSurface_OpenEdges(few, 2, 3, &open) && !AvPxSurface_OpenEdges((const uint32_t *)nullptr, 3, 3, &open) && !AvPxSurface_OpenEdges(fine, 3, 3, (std::vector<FloodSnow::SnowOpenEdge> *)nullptr)
			&& !AvPxSurface_OpenEdges(fine, 3, 0, &open), "a list that is not three a triangle, no list, nowhere to put the answer, no corners: no answer");
		open.resize(2);
		Check(AvPxSurface_OpenEdges(fine, 0, 3, &open) && open.empty(), "a mesh of no triangles has no open edges, and that is an answer");
	}

	printf("SOURCE: a corner's own edges are put in order by the library's stable sort, never by a way that is the square of their number:\n");
	{
		std::string const header = TextOf("avpx/game/weather-water/water_open_edges.h");

		Check(header.find("std::stable_sort(halves.begin() + from, halves.begin() + to,") != std::string::npos && header.find("while (j > from && halves[j - 1u].other > moved.other)") == std::string::npos,
			"one corner with a hundred thousand edges (a fan built to hurt, at a level's load) costs their number times its log, not its square");
	}

	printf("SOURCE: the surface's maker asks the counted finder, and keeps the sort where it gives no answer:\n");
	{
		std::string const level = TextOf("avpx/game/weather-water/avpx_rain_roofs_level.cpp");
		std::string::size_type const maker = level.find("static void MakeWaterSurface(");
		std::string::size_type const makerEnd = maker == std::string::npos ? std::string::npos : level.find("\n}\n", maker);
		std::string const made = (maker == std::string::npos || makerEnd == std::string::npos) ? std::string() : level.substr(maker, makerEnd - maker);
		std::string::size_type const counted = made.find("if (!AvPxSurface_OpenEdges(mesh.indices.data(), mesh.indices.size(), mesh.corners.size(), &open))");
		std::string::size_type const sorted = made.find("FloodSnow::FindOpenEdges(mesh, &open);");

		Check(!made.empty() && counted != std::string::npos && sorted != std::string::npos && counted < sorted && sorted - counted < 400,
			"the maker's open edges are the counted finder's; only where it gives no answer does the sort find them");
	}

	printf("%d checks, %d failed\n", checksRun, checksFailed);
	return checksFailed ? 1 : 0;
}
