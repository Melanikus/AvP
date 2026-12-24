// The test for avpx/game/weather-water/flood_snow_view.h: THE ONE WATER SURFACE'S MESH HAS NO OPEN EDGE INSIDE IT. The water's mesh is the level's floors
// laid whole and made one (BuildSnowGround with waterSurface set): every corner of it is lifted by its own numbers (the film, a pool's level), so an edge
// that two triangles lying against each other do not share is a slit in the water. Small levels are stood up here and built by the game's own builder,
// and the finished mesh's open edges are sorted: on the map's own outline (the water's end: right), standing straight up (a riser's side where three
// heights meet: its corners are lifted along the edge itself), or lying inside the water (a slit: 0 is right).
// Checked: a platform over lower ground (its end on a cell's line, slanted across the cells, a corner of two ends), a low step and a seam; the snow's
// shoulder bands are not cut into the water's mesh and still are into the snow's; the floors' agreement on their shared edges (ConformFloors): which
// corners are given to which edge, the pieces, the floors left alone, the caps; a piece's triangles with no flat one; and 300 levels of floors split at
// random, with whole-millimetre corners as a level has: no open edge inside with the agreement, and hundreds without it (the control: the count can see).
// Written 2026-12-24 for the AvP port. tests/build.ps1 compiles this, and the program gives back a non-zero result if any check failed. It is no part
// of the game.

#include <math.h>
#include <stdint.h>
#include <stdio.h>

#include <string>
#include <vector>

#include "flood_snow_view.h"

static int checksRun = 0, checksFailed = 0;

static void Check(bool good, std::string const &what)
{
	checksRun++;
	checksFailed += good ? 0 : 1;
	printf("  %s  %s\n", good ? "ok" : "FAILED", what.c_str());
}

// A small level: a map of cellsX by cellsZ cells of a metre from (0, 0), and its floors
struct Level
{
	int cellsX = 6, cellsZ = 6;
	std::vector<FloodSnowFloorView> floors;
	std::vector<uint16_t> water;
	std::vector<uint8_t> open;
	std::vector<int32_t> floorOfCell;
};

// A flat floor at height y (y grows down), its corners given going round it the positive way seen from above
static void AddFloor(Level *level, std::vector<int> const &xs, std::vector<int> const &zs, int y)
{
	FloodSnowFloorView f = {};

	f.module = 0;
	f.corners = (int)xs.size();

	for (int c = 0; c < f.corners && c < kFloodSnowMostCorners; c++)
	{
		f.x[c] = xs[(size_t)c];
		f.y[c] = y;
		f.z[c] = zs[(size_t)c];
	}

	f.faceX = 0;
	f.faceY = -1000;
	f.faceZ = 0;
	level->floors.push_back(f);
}

// The level's mesh: the water's one surface (with the floors made to agree first, as the game makes it, unless told not to), or the snow's ground.
// risers, when given: the steps' pairs are handed out and get no face in the mesh (FloodSnow::SnowRiser)
static FloodSnow::SnowMesh MeshOf(Level &level, bool waterSurface, bool agree = true, std::vector<FloodSnow::SnowRiser> *risers = nullptr)
{
	size_t const cells = (size_t)level.cellsX * (size_t)level.cellsZ;

	level.water.assign(cells, 10);
	level.open.assign(cells, 1);
	level.floorOfCell.assign(cells, -1);

	// each cell's floor: the highest floor its middle lies in
	for (int cz = 0; cz < level.cellsZ; cz++)
	{
		for (int cx = 0; cx < level.cellsX; cx++)
		{
			float const x = ((float)cx + 0.5f) * 1000.0f, z = ((float)cz + 0.5f) * 1000.0f;
			int best = -1;

			for (int f = 0; f < (int)level.floors.size(); f++)
			{
				if (FloodSnow::PointInFloor(level.floors[(size_t)f], x, z) && (best < 0 || level.floors[(size_t)f].y[0] < level.floors[(size_t)best].y[0]))
				{
					best = f;
				}
			}

			level.floorOfCell[(size_t)cz * (size_t)level.cellsX + (size_t)cx] = best;
		}
	}

	FloodSnowModuleView view = {};

	view.module = 0;
	view.cellsX = level.cellsX;
	view.cellsZ = level.cellsZ;
	view.originX = 0;
	view.originZ = 0;
	view.cellSize = 1000;
	view.water = level.water.data();
	view.snow = nullptr;
	view.open = level.open.data();
	view.floor = level.floorOfCell.data();
	view.version = 1;

	int const floorCount = (int)level.floors.size();
	std::vector<uint8_t> anyPlace(cells, 1);
	FloodSnow::SnowCellFloors inCell;

	FloodSnow::MakeSnowCellFloors(view, level.floors.data(), floorCount, &inCell, true, anyPlace.data());

	FloodSnow::SnowCutArea whole;   // every floor whole: the builder takes its outline

	whole.start.assign((size_t)floorCount + 1, 0);
	whole.cut.assign((size_t)floorCount, 0);

	if (waterSurface && agree)
	{
		FloodSnow::ConformFloors(level.floors.data(), floorCount, &whole);   // (as the game does before it builds the one mesh)
	}

	FloodSnow::SnowMesh mesh;

	FloodSnow::BuildSnowGround(view, level.floors.data(), floorCount, inCell, &mesh, nullptr, &whole, nullptr, nullptr, true, waterSurface, risers);
	return mesh;
}

// The mesh's open edges, sorted: on the map's own outline, or inside it
struct Open
{
	int onTheOutline = 0, inside = 0;
	int upright = 0;   // edges standing straight up (a skirt's end where three heights meet): every corner on one is lifted along the edge itself, so it cannot open
	int turnedOver = 0;   // triangles lying the other way up than the mesh's ground does, seen from above (by more than a square millimetre: 0 is right)
	double turnedOverMm2 = 0.0;   // and their area, seen from above
	double insideMm = 0.0;
	std::string first;   // the first inside ones, each as its middle and length
};

static Open OpenEdgesOf(FloodSnow::SnowMesh const &mesh, float sizeX, float sizeZ)
{
	std::vector<FloodSnow::SnowOpenEdge> open;
	Open sorted;

	FloodSnow::FindOpenEdges(mesh, &open);

	float const winding = FloodSnow::GroundWinding(mesh.corners.data(), mesh.corners.size(), mesh.indices.data(), mesh.indices.size());

	for (size_t t = 0; t + 2 < mesh.indices.size(); t += 3)
	{
		FloodSnowCorner const &a = mesh.corners[mesh.indices[t]], &b = mesh.corners[mesh.indices[t + 1]], &c = mesh.corners[mesh.indices[t + 2]];
		double const turn = ((double)b.x - a.x) * ((double)c.z - a.z) - ((double)b.z - a.z) * ((double)c.x - a.x);

		sorted.turnedOver += turn * (double)winding < -2.0 ? 1 : 0;
		sorted.turnedOverMm2 += turn * (double)winding < -2.0 ? -0.5 * turn * (double)winding : 0.0;
	}

	for (FloodSnow::SnowOpenEdge const &o : open)
	{
		FloodSnowCorner const &a = mesh.corners[o.a], &b = mesh.corners[o.b];
		float const x = 0.5f * (a.x + b.x), z = 0.5f * (a.z + b.z), length = sqrtf((b.x - a.x) * (b.x - a.x) + (b.y - a.y) * (b.y - a.y) + (b.z - a.z) * (b.z - a.z));

		if (fabsf(x) <= 1.0f || fabsf(x - sizeX) <= 1.0f || fabsf(z) <= 1.0f || fabsf(z - sizeZ) <= 1.0f)
		{
			sorted.onTheOutline++;
			continue;
		}

		if (sqrtf((b.x - a.x) * (b.x - a.x) + (b.z - a.z) * (b.z - a.z)) < 1.0f)
		{
			sorted.upright++;
			continue;
		}

		sorted.inside++;
		sorted.insideMm += (double)length;

		if (sorted.inside <= 6)
		{
			char said[96];

			snprintf(said, sizeof said, " (%.1f, %.1f, %.1f; %.1f mm)", (double)x, (double)(0.5f * (a.y + b.y)), (double)z, (double)length);
			sorted.first += said;
		}
	}

	return sorted;
}

// The corners of a mesh whose x lies strictly between two numbers and on no line of the fine cut (a multiple of 250 mm): corners a band's line made
static int CornersOffTheCutsLines(FloodSnow::SnowMesh const &mesh, float fromX, float toX)
{
	int count = 0;

	for (FloodSnowCorner const &c : mesh.corners)
	{
		float const onLine = fabsf(c.x - 250.0f * roundf(c.x / 250.0f));

		count += (c.x > fromX && c.x < toX && onLine > 1.0f) ? 1 : 0;
	}

	return count;
}

static std::string Said(Open const &o)
{
	return std::to_string(o.inside) + " open edges inside (" + std::to_string((long long)o.insideMm) + " mm" + (o.first.empty() ? std::string() : ", the first at" + o.first) + "), "
		+ std::to_string(o.onTheOutline) + " on the map's outline, " + std::to_string(o.upright) + " standing straight up";
}

int main()
{
	printf("A platform two metres over lower ground, its end straight along a cell's line\n");
	{
		Level level;

		AddFloor(&level, { 0, 3000, 3000, 0 }, { 0, 0, 6000, 6000 }, 0);
		AddFloor(&level, { 3000, 6000, 6000, 3000 }, { 0, 0, 6000, 6000 }, 2000);

		FloodSnow::SnowMesh const water = MeshOf(level, true), snow = MeshOf(level, false);
		Open const open = OpenEdgesOf(water, 6000.0f, 6000.0f);

		Check(!water.corners.empty() && water.indices.size() % 3 == 0 && water.indices.size() >= 3u * 2u * 36u * 16u, "the water's mesh is made, cut fine: " + std::to_string(water.corners.size())
			+ " corners, " + std::to_string(water.indices.size() / 3u) + " triangles");
		Check(open.inside == 0 && open.onTheOutline > 0, "no open edge inside the water: " + Said(open));
		Check(CornersOffTheCutsLines(water, 2500.0f, 3000.0f) == 0, "the water's mesh has no corner on a shoulder band's line beside the platform's end: "
			+ std::to_string(CornersOffTheCutsLines(water, 2500.0f, 3000.0f)));
		Check(CornersOffTheCutsLines(snow, 2500.0f, 3000.0f) > 0, "the snow's ground still has its shoulder bands there: " + std::to_string(CornersOffTheCutsLines(snow, 2500.0f, 3000.0f))
			+ " corners on their lines");
		Check(water.corners.size() < snow.corners.size(), "so the water's mesh has fewer corners than the snow's ground of the same floors: " + std::to_string(water.corners.size()) + " for "
			+ std::to_string(snow.corners.size()));
	}

	printf("\nThe end slanted across the cells\n");
	{
		Level level;

		AddFloor(&level, { 0, 3300, 2700, 0 }, { 0, 0, 6000, 6000 }, 0);
		AddFloor(&level, { 3300, 6000, 6000, 2700 }, { 0, 0, 6000, 6000 }, 2000);

		Open const open = OpenEdgesOf(MeshOf(level, true), 6000.0f, 6000.0f);

		Check(open.inside == 0 && open.onTheOutline > 0, "no open edge inside the water: " + Said(open));
	}

	printf("\nA platform's corner: two ends meeting\n");
	{
		Level level;

		AddFloor(&level, { 0, 3300, 3300, 0 }, { 0, 0, 3300, 3300 }, 0);
		AddFloor(&level, { 3300, 6000, 6000, 3300 }, { 0, 0, 6000, 6000 }, 2000);
		AddFloor(&level, { 0, 3300, 3300, 0 }, { 3300, 3300, 6000, 6000 }, 2000);

		Open const open = OpenEdgesOf(MeshOf(level, true), 6000.0f, 6000.0f);

		Check(open.inside == 0 && open.onTheOutline > 0, "no open edge inside the water: " + Said(open));
	}

	printf("\nA low step (150 mm) and a seam at one height\n");
	{
		Level level;

		AddFloor(&level, { 0, 2100, 2100, 0 }, { 0, 0, 6000, 6000 }, 0);
		AddFloor(&level, { 2100, 4350, 4350, 2100 }, { 0, 0, 6000, 6000 }, 150);
		AddFloor(&level, { 4350, 6000, 6000, 4350 }, { 0, 0, 6000, 6000 }, 150);

		Open const open = OpenEdgesOf(MeshOf(level, true), 6000.0f, 6000.0f);

		Check(open.inside == 0 && open.onTheOutline > 0, "no open edge inside the water: " + Said(open));
	}

	printf("\nThe floors' agreement on their shared edges\n");
	{
		auto Area = [](FloodSnow::SnowPoly const &q)
		{
			double twice = 0.0;

			for (int c = 0; c < q.n; c++)
			{
				int const d = (c + 1) % q.n;
				twice += (double)q.x[c] * (double)q.z[d] - (double)q.x[d] * (double)q.z[c];
			}

			return 0.5 * twice;
		};
		auto WholeArea = [](Level const &level)
		{
			FloodSnow::SnowCutArea area;

			area.start.assign(level.floors.size() + 1, 0);
			area.cut.assign(level.floors.size(), 0);
			return area;
		};
		auto Has = [](FloodSnow::SnowPoly const &q, float x, float z)
		{
			for (int c = 0; c < q.n; c++)
			{
				if (q.x[c] == x && q.z[c] == z)
				{
					return true;
				}
			}

			return false;
		};

		// a long floor beside two short ones: the short ones' shared corner lies in the middle of the long one's side
		Level level;

		AddFloor(&level, { 0, 3000, 3000, 0 }, { 0, 0, 6000, 6000 }, 0);
		AddFloor(&level, { 3000, 6000, 6000, 3000 }, { 0, 0, 2500, 2500 }, 0);
		AddFloor(&level, { 3000, 6000, 6000, 3000 }, { 2500, 2500, 6000, 6000 }, 2000);

		FloodSnow::SnowCutArea area = WholeArea(level);
		FloodSnow::ConformStats stats;

		FloodSnow::ConformFloors(level.floors.data(), 3, &area, &stats);
		Check(stats.floors == 3 && stats.given == 1 && stats.pieces == 3 && stats.edgesPastTheMost == 0 && area.pieces.size() == 3u && area.cut[0] == 1 && area.cut[1] == 1 && area.cut[2] == 1
			&& area.start[0] == 0 && area.start[1] == 1 && area.start[2] == 2 && area.start[3] == 3,
			"a long floor beside two short ones: every floor is laid from one piece, and one corner is given: " + std::to_string(stats.given));
		Check(area.pieces[0].n == 5 && Has(area.pieces[0], 3000.0f, 2500.0f) && area.pieces[1].n == 4 && area.pieces[2].n == 4 && Area(area.pieces[0]) == 18000000.0,
			"the long floor's piece has the short ones' corner on its side, at any height (one of them lies 2 m lower), and its area is its own; the short ones are as they were");

		// how near: a whole-millimetre corner beside a slanted edge
		Level near;

		AddFloor(&near, { 0, 1000, 1000 }, { 0, 0, 700 }, 0);          // (its slanted edge runs from (1000, 700) back to (0, 0))
		AddFloor(&near, { 501, 0, 0 }, { 351, 351, 900 }, 0);          // (501, 351): 0.25 mm off that edge
		AddFloor(&near, { 300, 0, 0 }, { 211, 211, 300 }, 0);          // (300, 211): 0.82 mm off it

		FloodSnow::SnowCutArea nearArea = WholeArea(near);
		FloodSnow::ConformStats nearStats;

		FloodSnow::ConformFloors(near.floors.data(), 3, &nearArea, &nearStats);
		Check(nearArea.pieces.size() == 3u && Has(nearArea.pieces[0], 501.0f, 351.0f) && !Has(nearArea.pieces[0], 300.0f, 211.0f) && nearArea.pieces[0].n == 4,
			"a corner a quarter of a millimetre off a slanted edge is given to it; one 0.82 mm off (past 0.75) is not");

		// a floor already cut is left as it is, and its corners are given to no one
		FloodSnow::SnowCutArea left = WholeArea(level);
		FloodSnow::ConformStats leftStats;

		left.cut[1] = 1;
		left.cut[2] = 1;
		FloodSnow::ConformFloors(level.floors.data(), 3, &left, &leftStats);
		Check(leftStats.floors == 1 && leftStats.given == 0 && left.pieces.size() == 1u && left.pieces[0].n == 4 && left.start[1] == 1 && left.start[2] == 1 && left.start[3] == 1,
			"floors already cut (a ceiling's back) get no piece and give their corners to no one: the long floor stays four corners");

		// many corners on a floor's sides: split into parts of at most eleven corners, each of area, together the floor
		Level many;

		many.cellsX = 7;
		many.cellsZ = 7;
		AddFloor(&many, { 0, 6000, 6000, 0 }, { 1000, 1000, 7000, 7000 }, 0);
		AddFloor(&many, { 6000, 7000, 7000, 6000 }, { 0, 0, 1000, 1000 }, 300);   // (the corner between the two rows)

		for (int k = 0; k < 12; k++)
		{
			AddFloor(&many, { 6000, 7000, 7000, 6000 }, { 1000 + k * 500, 1000 + k * 500, 1500 + k * 500, 1500 + k * 500 }, 300);   // twelve along one side
			AddFloor(&many, { k * 500, k * 500 + 500, k * 500 + 500, k * 500 }, { 0, 0, 1000, 1000 }, 300);                         // and twelve along the next
		}

		FloodSnow::SnowCutArea manyArea = WholeArea(many);
		FloodSnow::ConformStats manyStats;

		FloodSnow::ConformFloors(many.floors.data(), (int)many.floors.size(), &manyArea, &manyStats);

		double areaOfParts = 0.0, leastPart = 1e30;
		int mostCorners = 0;

		for (int k = manyArea.start[0]; k < manyArea.start[1]; k++)
		{
			areaOfParts += Area(manyArea.pieces[(size_t)k]);
			leastPart = Area(manyArea.pieces[(size_t)k]) < leastPart ? Area(manyArea.pieces[(size_t)k]) : leastPart;
			mostCorners = manyArea.pieces[(size_t)k].n > mostCorners ? manyArea.pieces[(size_t)k].n : mostCorners;
		}

		Check(manyArea.start[1] - manyArea.start[0] >= 3 && mostCorners <= FloodSnow::kConformMostCorners && leastPart > 1000000.0 && areaOfParts == 36000000.0,
			"a floor given 22 corners is laid from " + std::to_string(manyArea.start[1] - manyArea.start[0]) + " parts of at most " + std::to_string(mostCorners)
			+ " corners, the smallest " + std::to_string((long long)(leastPart / 1000000.0)) + " m2 or more, together the floor's own 36 m2");

		Open const open = OpenEdgesOf(MeshOf(many, true), 7000.0f, 7000.0f);

		Check(open.inside == 0, "and the mesh made of them has no open edge inside the water: " + Said(open));

		// what is no level's, or already done (Tao 3)
		FloodSnow::SnowCutArea done = area;
		FloodSnow::ConformStats again;

		FloodSnow::ConformFloors(level.floors.data(), 3, &done, &again);

		FloodSnow::SnowCutArea wrong = WholeArea(level);

		FloodSnow::ConformFloors(level.floors.data(), 2, &wrong, &again);
		FloodSnow::ConformFloors(nullptr, 3, &wrong, &again);
		FloodSnow::ConformFloors(level.floors.data(), 0, &wrong, &again);
		FloodSnow::ConformFloors(level.floors.data(), 3, nullptr, &again);
		Check(again.floors == 0 && done.pieces.size() == 3u && wrong.pieces.empty() && wrong.cut[0] == 0,
			"an area that already holds pieces, lists of another length than the floors, no floors, no area: nothing is done");

		// a floor with 256 corners of its neighbours on each of its sides: the split into parts walks its ring a few times, not once for every corner of it
		Level crowded;

		AddFloor(&crowded, { 0, 25700, 25700, 0 }, { 0, 0, 25700, 25700 }, 0);

		for (int k = 0; k <= 256; k++)
		{
			AddFloor(&crowded, { k * 100, k * 100 + 100, k * 100 + 100, k * 100 }, { -100, -100, 0, 0 }, 300);
			AddFloor(&crowded, { 25700, 25800, 25800, 25700 }, { k * 100, k * 100, k * 100 + 100, k * 100 + 100 }, 300);
			AddFloor(&crowded, { k * 100, k * 100 + 100, k * 100 + 100, k * 100 }, { 25700, 25700, 25800, 25800 }, 300);
			AddFloor(&crowded, { -100, 0, 0, -100 }, { k * 100, k * 100, k * 100 + 100, k * 100 + 100 }, 300);
		}

		FloodSnow::SnowCutArea crowdedArea = WholeArea(crowded);
		FloodSnow::ConformStats crowdedStats;

		FloodSnow::ConformFloors(crowded.floors.data(), (int)crowded.floors.size(), &crowdedArea, &crowdedStats);

		double crowdedParts = 0.0;
		int crowdedMost = 0;

		for (int k = crowdedArea.start[0]; k < crowdedArea.start[1]; k++)
		{
			crowdedParts += Area(crowdedArea.pieces[(size_t)k]);
			crowdedMost = crowdedArea.pieces[(size_t)k].n > crowdedMost ? crowdedArea.pieces[(size_t)k].n : crowdedMost;
		}

		Check(crowdedMost <= FloodSnow::kConformMostCorners && crowdedParts == 25700.0 * 25700.0 && crowdedStats.splitSteps > 0 && crowdedStats.splitSteps < 40 * 1028,
			"a floor given 1,024 corners (256 a side) is split into " + std::to_string(crowdedArea.start[1] - crowdedArea.start[0]) + " parts, together its own area, in "
			+ std::to_string(crowdedStats.splitSteps) + " steps: under 40 a corner of its ring (41,120), where a search over every pair of corners takes over a million");

		// the level's cap on corners given: asked small here, the crowded floor takes that many and its later edges are left as they were
		FloodSnow::SnowCutArea cappedArea = WholeArea(crowded);
		FloodSnow::ConformStats cappedStats;

		FloodSnow::ConformFloors(crowded.floors.data(), (int)crowded.floors.size(), &cappedArea, &cappedStats, FloodSnow::kConformMostTests, 300);
		Check(cappedStats.given == 300 && cappedStats.edgesPastTheMost > 0 && cappedStats.floors == (long long)crowded.floors.size(),
			"with 300 corners to give for the whole level, 300 are given, " + std::to_string(cappedStats.edgesPastTheMost) + " edges are left as they were, counted, and every floor has its piece");

		// a long slanted edge passes few squares of a metre: it is asked, though its box covers thousands
		Level slanted;

		AddFloor(&slanted, { 0, 70000, 0 }, { 0, 60000, 60000 }, 0);              // (its first edge runs 70 m by 60 m: a box of 4,331 squares, 132 passed)
		AddFloor(&slanted, { 35000, 36000, 36000 }, { 30000, 29000, 30000 }, 0);   // a corner at that edge's very middle

		FloodSnow::SnowCutArea slantedArea = WholeArea(slanted);
		FloodSnow::ConformStats slantedStats;

		FloodSnow::ConformFloors(slanted.floors.data(), 2, &slantedArea, &slantedStats);
		Check(slantedStats.given == 1 && slantedStats.edgesPastTheMost == 0 && slantedArea.pieces.size() == 2u && Has(slantedArea.pieces[0], 35000.0f, 30000.0f) && slantedStats.tests < 20,
			"an edge 70 m by 60 m is asked along the squares it passes and given the corner at its middle: " + std::to_string(slantedStats.tests) + " corners asked, no edge left for a cap");

		// the whole level's budget: floors stacked on one square by the thousand
		Level stacked;

		for (int k = 0; k < 6000; k++)
		{
			AddFloor(&stacked, { 0, 900, 900, 0 }, { 0, 0, 900, 900 }, k * 10);
		}

		FloodSnow::SnowCutArea stackedArea = WholeArea(stacked);
		FloodSnow::ConformStats stackedStats;

		FloodSnow::ConformFloors(stacked.floors.data(), 6000, &stackedArea, &stackedStats);
		Check(stackedStats.tests <= FloodSnow::kConformMostTests + 4 * 6000 * 4 && stackedStats.edgesPastTheMost > 0 && stackedStats.floors == 6000 && stackedArea.pieces.size() == 6000u,
			"6000 floors on one square: the corners asked stop at the level's most (" + std::to_string(stackedStats.tests) + "), " + std::to_string(stackedStats.edgesPastTheMost)
			+ " edges are left as they were, counted, and every floor still has its piece");
	}

	printf("\nThe steps' pairs handed out: no face is made, and every open edge inside is one of a pair\n");
	{
		// what the pairs' list must hold: each pair's two edges are open edges of the mesh, corner over corner, the high one told; and nothing else is open inside
		struct Listed
		{
			int pairs = 0, notOpen = 0, notOver = 0, wrongHigh = 0, madeOne = 0, uprightTriangles = 0, openNotListed = 0, openInside = 0;
		};
		auto ListOf = [](Level &level, float sizeX, float sizeZ)
		{
			std::vector<FloodSnow::SnowRiser> risers;
			FloodSnow::SnowMesh const mesh = MeshOf(level, true, true, &risers);
			std::vector<FloodSnow::SnowOpenEdge> open;
			Listed listed;

			FloodSnow::FindOpenEdges(mesh, &open);

			auto IsOpen = [&open](uint32_t a, uint32_t b)
			{
				for (FloodSnow::SnowOpenEdge const &o : open)
				{
					if ((o.a == a && o.b == b) || (o.a == b && o.b == a))
					{
						return true;
					}
				}

				return false;
			};

			listed.pairs = (int)risers.size();

			for (FloodSnow::SnowRiser const &r : risers)
			{
				FloodSnowCorner const &ia = mesh.corners[r.ia], &ib = mesh.corners[r.ib], &ja = mesh.corners[r.ja], &jb = mesh.corners[r.jb];
				// (y grows down: the high edge has the smaller y, told at the end where the two lie further apart)
				bool const firstHigh = fabsf(ja.y - ia.y) >= fabsf(jb.y - ib.y) ? ia.y < ja.y : ib.y < jb.y;

				listed.notOpen += (IsOpen(r.ia, r.ib) && IsOpen(r.ja, r.jb)) ? 0 : 1;
				listed.notOver += (ia.x == ja.x && ia.z == ja.z && ib.x == jb.x && ib.z == jb.z) ? 0 : 1;
				listed.wrongHigh += firstHigh == r.firstIsHigh ? 0 : 1;
				listed.madeOne += (r.ia == r.ja || r.ib == r.jb) ? 1 : 0;
			}

			for (size_t t = 0; t + 2 < mesh.indices.size(); t += 3)
			{
				FloodSnowCorner const &a = mesh.corners[mesh.indices[t]], &b = mesh.corners[mesh.indices[t + 1]], &c = mesh.corners[mesh.indices[t + 2]];
				double const turn = ((double)b.x - a.x) * ((double)c.z - a.z) - ((double)b.z - a.z) * ((double)c.x - a.x);
				float const tall = fmaxf(a.y, fmaxf(b.y, c.y)) - fminf(a.y, fminf(b.y, c.y));

				listed.uprightTriangles += (fabs(turn) < 1.0 && tall > 10.0f) ? 1 : 0;
			}

			for (FloodSnow::SnowOpenEdge const &o : open)
			{
				FloodSnowCorner const &a = mesh.corners[o.a], &b = mesh.corners[o.b];
				float const x = 0.5f * (a.x + b.x), z = 0.5f * (a.z + b.z);

				if (fabsf(x) <= 1.0f || fabsf(x - sizeX) <= 1.0f || fabsf(z) <= 1.0f || fabsf(z - sizeZ) <= 1.0f || sqrtf((b.x - a.x) * (b.x - a.x) + (b.z - a.z) * (b.z - a.z)) < 1.0f)
				{
					continue;   // (the map's outline, or standing straight up)
				}

				bool inAPair = false;

				for (FloodSnow::SnowRiser const &r : risers)
				{
					inAPair = inAPair || (o.a == r.ia && o.b == r.ib) || (o.a == r.ib && o.b == r.ia) || (o.a == r.ja && o.b == r.jb) || (o.a == r.jb && o.b == r.ja);
				}

				listed.openInside++;
				listed.openNotListed += inAPair ? 0 : 1;
			}

			return listed;
		};

		// a platform two metres over lower ground
		Level platform;

		AddFloor(&platform, { 0, 3300, 2700, 0 }, { 0, 0, 6000, 6000 }, 0);
		AddFloor(&platform, { 3300, 6000, 6000, 2700 }, { 0, 0, 6000, 6000 }, 2000);

		Listed const one = ListOf(platform, 6000.0f, 6000.0f);

		Check(one.pairs >= 24 && one.notOpen == 0 && one.notOver == 0 && one.wrongHigh == 0 && one.uprightTriangles == 0,
			"a platform's slanted end over lower ground: " + std::to_string(one.pairs) + " pairs handed out; each pair's two edges are open edges of the mesh, corner exactly over corner, the high one told; no face is made ("
			+ std::to_string(one.uprightTriangles) + " upright triangles)");
		Check(one.openInside == 2 * one.pairs && one.openNotListed == 0, "and every open edge inside the water is one of a pair's two: " + std::to_string(one.openNotListed) + " are not");

		// a ramp beside a flat floor: at its foot the two are one corner
		Level ramp;

		AddFloor(&ramp, { 0, 3000, 3000, 0 }, { 0, 0, 6000, 6000 }, 0);
		AddFloor(&ramp, { 3000, 6000, 6000, 3000 }, { 0, 0, 6000, 6000 }, 0);
		ramp.floors[1].y[2] = -1200;   // (its far side rises 1.2 m along z; the plane's tilt said in thousandths, as a level's floors have it)
		ramp.floors[1].y[3] = -1200;
		ramp.floors[1].faceZ = -196;
		ramp.floors[1].faceY = -981;

		Listed const two = ListOf(ramp, 6000.0f, 6000.0f);

		Check(two.pairs >= 20 && two.notOpen == 0 && two.notOver == 0 && two.wrongHigh == 0 && two.madeOne == 1 && two.openNotListed == 0,
			"a ramp rising beside a flat floor: " + std::to_string(two.pairs) + " pairs, and at the ramp's foot one pair has its two corners made one (" + std::to_string(two.madeOne) + ")");

		// the levels split at random: with the pairs handed out, nothing but the pairs' edges is open inside
		unsigned seed = 20261224u;
		auto Chance = [&seed]() { seed = seed * 1664525u + 1013904223u; return (double)((seed >> 8) & 0xFFFFu) / 65536.0; };
		long long pairs = 0, faults = 0, notListed = 0;

		for (int l = 0; l < 60; l++)
		{
			Level level;
			int const columns = 2 + (int)(Chance() * 3.0);
			int const heights[5] = { 0, 0, 150, 400, 2000 };

			for (int c = 0; c < columns; c++)
			{
				int const x0 = c * 6000 / columns, x1 = (c + 1) * 6000 / columns, split = 1500 + (int)(Chance() * 3000.0), lean = (int)(Chance() * 600.0) - 300;

				AddFloor(&level, { x0, x1, x1, x0 }, { 0, 0, split + lean, split }, heights[(size_t)(Chance() * 5.0) % 5u]);
				AddFloor(&level, { x0, x1, x1, x0 }, { split, split + lean, 6000, 6000 }, heights[(size_t)(Chance() * 5.0) % 5u]);
			}

			Listed const listed = ListOf(level, 6000.0f, 6000.0f);

			pairs += listed.pairs;
			faults += listed.notOpen + listed.notOver + listed.wrongHigh + listed.uprightTriangles;
			notListed += listed.openNotListed;
		}

		Check(pairs > 2000 && faults == 0 && notListed == 0, "60 levels of columns cut across at a lean: " + std::to_string(pairs) + " pairs handed out, " + std::to_string(faults)
			+ " faults in them, " + std::to_string(notListed) + " open edges inside the water that are no pair's");
	}

	printf("\nThe open edges, by what lies beside each\n");
	{
		// two floors drawn a little apart at one height: the measure says how far, and whether the builder closed it
		auto Apart = [](int gap, bool slanted, FloodSnow::OpenSeamStats *seams)
		{
			Level level;
			int const lean = slanted ? 300 : 0;

			AddFloor(&level, { 0, 3000 + lean, 3000 - lean, 0 }, { 0, 0, 6000, 6000 }, 0);
			AddFloor(&level, { 3000 + lean + gap, 6000, 6000, 3000 - lean + gap }, { 0, 0, 6000, 6000 }, 0);
			FloodSnow::MeasureOpenSeams(MeshOf(level, true), seams);
		};
		FloodSnow::OpenSeamStats seams;

		Apart(0, true, &seams);
		Check(seams.seams == 0 && seams.steps == 0 && seams.open > 90, "two floors that meet: no seam left open (" + std::to_string(seams.open) + " open edges, all the map's outline)");
		Apart(1, false, &seams);
		Check(seams.seams == 0, "drawn 1 mm apart along a cell's line: closed (corners a millimetre apart are one place)");
		Apart(3, false, &seams);
		Check(seams.seams == 48 && seams.seamsApart[4] == 48 && seams.seamsMm == 12000.0 && seams.firstCount == 8 && seams.first[0][3] == 3.0f,
			"KNOWN, written down: drawn 3 mm apart, the seam is left open and measured as it is: 48 edges, 12 m, all in the step up to 3 mm, the first said 3 mm apart");

		// a platform over lower ground: with the faces made by the builder nothing is open; with the pairs handed out they are counted as steps, not seams
		Level platform;
		std::vector<FloodSnow::SnowRiser> risers;

		AddFloor(&platform, { 0, 3000, 3000, 0 }, { 0, 0, 6000, 6000 }, 0);
		AddFloor(&platform, { 3000, 6000, 6000, 3000 }, { 0, 0, 6000, 6000 }, 2000);
		FloodSnow::MeasureOpenSeams(MeshOf(platform, true, true, &risers), &seams);
		Check(seams.seams == 0 && seams.steps == 48 && risers.size() == 24u, "a step handed out as pairs is counted as a step with no face yet (48 edges of 24 pairs), never as a seam left open");
	}

	printf("\nA piece's triangles with no flat one\n");
	{
		// a triangle is flat when a corner lies on its own far edge: within 1 mm of it, more than 1 mm from its ends
		auto FlatOnes = [](std::vector<float> const &x, std::vector<float> const &z, std::vector<uint32_t> const &indices, double *area)
		{
			int flat = 0;

			*area = 0.0;

			for (size_t t = 0; t + 2 < indices.size(); t += 3)
			{
				uint32_t const i[3] = { indices[t], indices[t + 1], indices[t + 2] };

				*area += 0.5 * (((double)x[i[1]] - x[i[0]]) * ((double)z[i[2]] - z[i[0]]) - ((double)z[i[1]] - z[i[0]]) * ((double)x[i[2]] - x[i[0]]));

				for (int e = 0; e < 3; e++)
				{
					uint32_t const p = i[e], a = i[(e + 1) % 3], b = i[(e + 2) % 3];
					double const ex = (double)x[b] - x[a], ez = (double)z[b] - z[a], length = sqrt(ex * ex + ez * ez);
					double const px = (double)x[p] - x[a], pz = (double)z[p] - z[a];

					if (length > 2.0 && (px * ex + pz * ez) / length > 1.0 && (px * ex + pz * ez) / length < length - 1.0 && fabs(px * ez - pz * ex) / length <= 1.0)
					{
						flat++;
						break;
					}
				}
			}

			return flat;
		};
		auto Fan = [](size_t n)
		{
			std::vector<uint32_t> indices;

			for (uint32_t c = 2; c < (uint32_t)n; c++)
			{
				indices.insert(indices.end(), { 0u, c - 1u, c });
			}

			return indices;
		};
		double area = 0.0;

		// a square with a corner in the middle of its first side
		std::vector<float> const x = { 0.0f, 500.0f, 1000.0f, 1000.0f, 0.0f }, z = { 0.0f, 0.0f, 0.0f, 1000.0f, 1000.0f };
		std::vector<uint32_t> const ids = { 0u, 1u, 2u, 3u, 4u };
		std::vector<uint32_t> made;

		FloodSnow::TrianglesWithNoFlatOne(x.data(), z.data(), ids.data(), 5, &made);
		Check(FlatOnes(x, z, Fan(5), &area) == 1, "a square with a corner in the middle of its first side: the plain fan makes a flat triangle (the control)");
		Check(made.size() == 9u && FlatOnes(x, z, made, &area) == 0 && area == 1000000.0, "cut off in order it is three triangles, none flat, together the square");

		// a cut's point beside a cell's corner: two corners 1.2 mm apart, and the fan's last triangle is a sliver with one of them on its far edge
		std::vector<float> const sx = { 3750.0f, 4000.0f, 4000.0f, 3750.97f, 3750.0f }, sz = { 3000.0f, 3000.0f, 3071.97f, 3250.0f, 3250.69f };

		made.clear();
		FloodSnow::TrianglesWithNoFlatOne(sx.data(), sz.data(), ids.data(), 5, &made);
		Check(made.size() == 9u && FlatOnes(sx, sz, made, &area) == 0, "two corners 1.2 mm apart beside a cell's corner: three triangles, none with a corner on its own far edge");

		// corners all on one line make nothing; two corners the weld made one are one
		std::vector<float> const lx = { 0.0f, 100.0f, 200.0f, 300.0f }, lz = { 0.0f, 0.0f, 0.0f, 0.0f };
		std::vector<uint32_t> const twice = { 0u, 1u, 1u, 2u, 3u };

		made.clear();
		FloodSnow::TrianglesWithNoFlatOne(lx.data(), lz.data(), ids.data(), 4, &made);
		Check(made.empty(), "corners all on one line make no triangle");
		made.clear();
		FloodSnow::TrianglesWithNoFlatOne(x.data(), z.data(), twice.data(), 5, &made);
		Check(made.size() == 6u, "two corners in a row that the weld made one count once: a ring of four, two triangles");
	}

	printf("\nFloors split at random: seams, steps and corners on a neighbour's edge\n");
	{
		// the map's square split again and again by a line through one piece (so the next piece's edge gets a corner in its middle, as a level's floors have),
		// every corner on a whole millimetre as a level's are, each piece at one of a few heights. Built twice: as the game builds it (the floors made to
		// agree first), and with the floors as they are (the control: the same count must see the slits the agreement closes)
		struct Counted
		{
			int levels = 0, withOpen = 0, worstLevel = -1;
			long long open = 0, floors = 0, turnedOver = 0, triangles = 0;
			double mm = 0.0, worstMm = 0.0, turnedOverMm2 = 0.0;
			std::string worstSaid;
		};
		auto Count = [](bool agree)
		{
			unsigned seed = 20261224u;
			auto Chance = [&seed]() { seed = seed * 1664525u + 1013904223u; return (double)((seed >> 8) & 0xFFFFu) / 65536.0; };
			Counted counted;

			for (int l = 0; l < 300; l++)
			{
				struct Piece
				{
					std::vector<double> x, z;
				};

				std::vector<Piece> pieces(1);

				pieces[0].x = { 0.0, 6000.0, 6000.0, 0.0 };
				pieces[0].z = { 0.0, 0.0, 6000.0, 6000.0 };

				int const splits = 3 + (int)(Chance() * 9.0);

				for (int k = 0; k < splits; k++)
				{
					size_t const which = (size_t)(Chance() * (double)pieces.size()) % pieces.size();
					Piece const p = pieces[which];
					size_t const n = p.x.size();
					double mx = 0.0, mz = 0.0;

					for (size_t c = 0; c < n; c++)
					{
						mx += p.x[c] / (double)n;
						mz += p.z[c] / (double)n;
					}

					double const angle = Chance() < 0.5 ? (Chance() < 0.5 ? 0.0 : 1.5707963267948966) : Chance() * 3.141592653589793;
					double const nx = cos(angle), nz = sin(angle), level = nx * (mx + (Chance() - 0.5) * 600.0) + nz * (mz + (Chance() - 0.5) * 600.0);
					Piece low, high;

					for (size_t c = 0; c < n; c++)
					{
						size_t const d = (c + 1) % n;
						double const sc = nx * p.x[c] + nz * p.z[c] - level, sd = nx * p.x[d] + nz * p.z[d] - level;

						if (sc <= 0.0)
						{
							low.x.push_back(p.x[c]);
							low.z.push_back(p.z[c]);
						}

						if (sc >= 0.0)
						{
							high.x.push_back(p.x[c]);
							high.z.push_back(p.z[c]);
						}

						if ((sc < 0.0 && sd > 0.0) || (sc > 0.0 && sd < 0.0))
						{
							double const t = sc / (sc - sd), x = floor(p.x[c] + t * (p.x[d] - p.x[c]) + 0.5), z = floor(p.z[c] + t * (p.z[d] - p.z[c]) + 0.5);

							low.x.push_back(x);
							low.z.push_back(z);
							high.x.push_back(x);
							high.z.push_back(z);
						}
					}

					auto area = [](Piece const &q)
					{
						double twice = 0.0;

						for (size_t c = 0; c < q.x.size(); c++)
						{
							size_t const d = (c + 1) % q.x.size();
							twice += q.x[c] * q.z[d] - q.x[d] * q.z[c];
						}

						return 0.5 * twice;
					};

					if (low.x.size() < 3 || high.x.size() < 3 || low.x.size() > (size_t)kFloodSnowMostCorners || high.x.size() > (size_t)kFloodSnowMostCorners || area(low) < 250000.0
						|| area(high) < 250000.0)
					{
						continue;   // (no split, a piece of too many corners, or one under a quarter of a square metre)
					}

					pieces[which] = low;
					pieces.push_back(high);
				}

				Level level;
				int const heights[6] = { 0, 0, 0, 150, 400, 2000 };

				for (Piece const &p : pieces)
				{
					std::vector<int> xs, zs;

					for (size_t c = 0; c < p.x.size(); c++)
					{
						xs.push_back((int)p.x[c]);
						zs.push_back((int)p.z[c]);
					}

					AddFloor(&level, xs, zs, heights[(size_t)(Chance() * 6.0) % 6u]);
				}

				FloodSnow::SnowMesh const mesh = MeshOf(level, true, agree);
				Open const open = OpenEdgesOf(mesh, 6000.0f, 6000.0f);

				counted.turnedOver += open.turnedOver;
				counted.turnedOverMm2 += open.turnedOverMm2;
				counted.triangles += (long long)(mesh.indices.size() / 3u);
				counted.levels++;
				counted.floors += (long long)level.floors.size();
				counted.withOpen += open.inside > 0 ? 1 : 0;
				counted.open += open.inside;
				counted.mm += open.insideMm;

				if (open.insideMm > counted.worstMm)
				{
					counted.worstMm = open.insideMm;
					counted.worstLevel = l;
					counted.worstSaid = Said(open);
				}
			}

			return counted;
		};
		auto SaidOf = [](Counted const &c)
		{
			return std::to_string(c.levels) + " levels of " + std::to_string(c.floors) + " floors: " + std::to_string(c.withOpen) + " have an open edge inside the water ("
				+ std::to_string(c.open) + " edges, " + std::to_string((long long)c.mm) + " mm in all" + (c.worstLevel < 0 ? std::string() : "; the worst, level " + std::to_string(c.worstLevel) + ": " + c.worstSaid) + ")";
		};
		Counted const agreed = Count(true), asTheyAre = Count(false);

		Check(agreed.levels == 300 && agreed.floors > 1500 && agreed.withOpen == 0 && agreed.open == 0, "with the floors made to agree, " + SaidOf(agreed));
		// A KNOWN REMAINDER, WRITTEN DOWN so that a change shows (0 is right, and it is not 0): a few slivers lie the other way up than the ground does, where
		// a level's corner stands within about 2 mm of a line of the cut and the closing passes make a triangle again round a corner given from a
		// millimetre aside. An open edge's count cannot see them. The mend (a line of the cut taking a corner within a millimetre as on it, so no sliver
		// that thin is made) is not made yet
		Check(agreed.triangles > 300000 && agreed.turnedOver == 9 && agreed.turnedOverMm2 < 150.0 && asTheyAre.turnedOver > 10 * agreed.turnedOver,
			"KNOWN, written down: of their " + std::to_string(agreed.triangles) + " triangles, " + std::to_string(agreed.turnedOver) + " lie the other way up than the ground does, "
			+ std::to_string((long long)agreed.turnedOverMm2) + " mm2 in all on 10,800 m2 of floor (with the floors as they are: " + std::to_string(asTheyAre.turnedOver) + ", "
			+ std::to_string((long long)asTheyAre.turnedOverMm2) + " mm2)");
		Check(asTheyAre.floors == agreed.floors && asTheyAre.withOpen > 30 && asTheyAre.open > 200, "the control, the same levels with the floors as they are: " + SaidOf(asTheyAre));
	}

	printf("\n%d checks, %d failed\n", checksRun, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
