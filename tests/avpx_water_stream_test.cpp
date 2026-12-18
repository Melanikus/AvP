// avpx_water_stream_test: the water's per-corner stream (avpx/game/weather-water/avpx_water_stream.h): a corner's four numbers, which tiles get a buffer of their own
// and which share one, the caps, and the corners a buffer holds, on made-up worlds whose answers are worked out by hand. Written 2026-12-05 for the
// AvP port.
//
// The still water is at y 0 (y grows downwards, so a wall's top is at a y below 0). A tile is 127 x 127 squares: 12,700 units a side at squares of
// 100, the size most of these worlds use.

#include <math.h>
#include <stdio.h>
#include <string.h>

#include <string>
#include <vector>

#include "alien_ways_map.h"
#include "avpx_water_stream.h"

static int checksMade = 0, checksFailed = 0;

static void Check(bool good, std::string const &what)
{
	checksMade++;

	if (!good)
	{
		checksFailed++;
	}

	printf("  %s %s\n", good ? "ok    " : "FAILED", what.c_str());
}

// A wall standing between (x0, z0) and (x1, z1), from height top (above the water: below 0) down to bottom, facing (fx, 0, fz)
static AlienWaysPolygon Wall(int x0, int z0, int x1, int z1, int top, int bottom, float fx, float fz)
{
	AlienWaysPolygon p;

	memset(&p, 0, sizeof(p));
	p.corners = 4;
	p.x[0] = x0; p.y[0] = top;    p.z[0] = z0;
	p.x[1] = x0; p.y[1] = bottom; p.z[1] = z0;
	p.x[2] = x1; p.y[2] = bottom; p.z[2] = z1;
	p.x[3] = x1; p.y[3] = top;    p.z[3] = z1;
	p.up = 0.0f;
	p.facing[0] = fx;
	p.facing[2] = fz;
	return p;
}

// A flat four-cornered polygon from (x0, z0) to (x1, z1) at height y, facing up (1) or down (-1)
static AlienWaysPolygon Flat(int x0, int z0, int x1, int z1, int y, float up)
{
	AlienWaysPolygon p;

	memset(&p, 0, sizeof(p));
	p.corners = 4;
	p.x[0] = x0; p.z[0] = z0;
	p.x[1] = x1; p.z[1] = z0;
	p.x[2] = x1; p.z[2] = z1;
	p.x[3] = x0; p.z[3] = z1;
	p.y[0] = p.y[1] = p.y[2] = p.y[3] = y;
	p.up = up;
	p.facing[1] = -up;
	return p;
}

// A slope across x 0..4000, z 0..4000, from height top at x 0 down to bottom at x 4000, facing as given (x and y)
static AlienWaysPolygon Slope(int top, int bottom, float fx, float fy)
{
	AlienWaysPolygon p;

	memset(&p, 0, sizeof(p));
	p.corners = 4;
	p.x[0] = 0;    p.y[0] = top;    p.z[0] = 0;
	p.x[1] = 0;    p.y[1] = top;    p.z[1] = 4000;
	p.x[2] = 4000; p.y[2] = bottom; p.z[2] = 4000;
	p.x[3] = 4000; p.y[3] = bottom; p.z[3] = 0;
	p.facing[0] = fx;
	p.facing[1] = fy;
	return p;
}

static AvPxWaterStreamSurface Surface(int xMax, int zMax, int square, int tilesX, int tilesZ)
{
	AvPxWaterStreamSurface surface;

	surface.xMax = xMax;
	surface.zMax = zMax;
	surface.square = square;
	surface.tilesX = tilesX;
	surface.tilesZ = tilesZ;
	return surface;
}

static AvPxWaterArea AreaOf(AvPxWaterStreamSurface const &surface)
{
	AvPxWaterArea area;

	area.xMin = surface.xMin;
	area.zMin = surface.zMin;
	area.xMax = surface.xMax;
	area.zMax = surface.zMax;
	area.y = 0;
	area.square = surface.square;
	return area;
}

static AvPxWaterBox Box(long long xMin, long long zMin, long long xMax, long long zMax)
{
	AvPxWaterBox box;

	box.xMin = xMin;
	box.zMin = zMin;
	box.xMax = xMax;
	box.zMax = zMax;
	return box;
}

// A buffer of the plan, or the neutral one when the plan has no such buffer (so a wrong plan fails a check, and reads nothing past its list)
static AvPxWaterStreamBuffer BufferAt(AvPxWaterStreamPlan const &plan, size_t k)
{
	return k < plan.buffers.size() ? plan.buffers[k] : AvPxWaterStreamBuffer();
}

static bool Is(AvPxWaterCorner const &c, int distance, int run, int room, int calm)
{
	return c.distance == distance && c.runPerRise == run && c.room == room && c.calm == calm;
}

static std::string Said(AvPxWaterCorner const &c)
{
	return "(" + std::to_string(c.distance) + ", " + std::to_string(c.runPerRise) + ", " + std::to_string(c.room) + ", " + std::to_string(c.calm) + ")";
}

// THE CORNERS: one wall across a 4 x 4 m pool at x 2000, facing +x, and a roof over its -x half
static void Corners()
{
	printf("A corner's four numbers\n");

	AvPxWaterStreamSurface const pool = Surface(4000, 4000, 500, 1, 1);
	AvPxWaterEdges e;

	AvPxWaterEdges_Make({ Wall(2000, -1000, 2000, 5000, -2000, 1000, 1.0f, 0.0f), Flat(0, -1000, 2000, 5000, -3000, -1.0f) }, AreaOf(pool), -5000, &e);

	AvPxWaterCorner c = AvPxWaterStream_Corner(e, 3500.0, 2000.0);
	Check(Is(c, 1500, 0, 2, 255), "at x 3500: 1500 in front of the wall, a standing wall, room 2, open to the sky " + Said(c));
	c = AvPxWaterStream_Corner(e, 500.0, 2000.0);
	Check(Is(c, -1500, 0, 1, 0), "at x 500: 1500 behind it, room 1, under the roof " + Said(c));
	c = AvPxWaterStream_Corner(AvPxWaterEdges(), 500.0, 2000.0);
	Check(Is(c, 4000, 0, 0, 255), "edges never made: the neutral corner " + Said(c));
	c = AvPxWaterStream_Corner(e, nan(""), 2000.0);
	Check(Is(c, 4000, 0, 0, 255), "a place that isn't a number: the neutral corner " + Said(c));
	c = AvPxWaterStream_Corner(e, 1e300, 2000.0);
	Check(Is(c, 4000, 0, 0, 255), "a place past the world AvPx reads: the neutral corner " + Said(c));

	// RUNS PER RISE: the beach of avpx_water_edges_test (-2), and a slope of 1 in 200 each way, held by the cut to 16 and here to 16 bits
	AvPxWaterEdges beach, shallow, over;

	AvPxWaterEdges_Make({ Slope(-1000, 1000, 0.4472136f, -0.8944272f) }, AreaOf(pool), -5000, &beach);
	AvPxWaterEdges_Make({ Slope(-10, 10, 0.005f, -0.9999875f) }, AreaOf(pool), -5000, &shallow);
	AvPxWaterEdges_Make({ Slope(-10, 10, -0.005f, 0.9999875f) }, AreaOf(pool), -5000, &over);
	c = AvPxWaterStream_Corner(beach, 2600.0, 1000.0);
	Check(c.distance == 600 && c.runPerRise == -4096, "a beach, run per rise -2: stored -4096 " + Said(c));
	c = AvPxWaterStream_Corner(shallow, 2600.0, 1000.0);
	Check(c.runPerRise == -32767, "a slope of 1 in 200, facing up: run -16 at most, stored -32767, not -32768 " + Said(c));
	c = AvPxWaterStream_Corner(over, 1400.0, 1000.0);
	Check(c.runPerRise == 32767, "the same leaning out over the water: run 16 at most, stored 32767, not wrapped round to -32768 " + Said(c));
}

// THE PLAN: surface 0 is 7 tiles in a row (x 0..88900, z 0..12700, squares of 100):
//   a wall across it at x 2000 (two rooms: 1 behind it, 2 the rest); a short wall at x 16000, z 5000 to 6000 (no room of its own: the water goes round
//   it); a roof from x 50800 on, the edge between tiles 3 and 4.
//   tile 0: the wall in it, two rooms: OWN. tile 1: the short wall within reach: OWN. tile 2 (x 25400..38100): no line within reach, room 2, open: SHARED.
//   tiles 3 and 4 (x 38100..63500): the calm's band round the roof's edge (8 m each side, avpx_water_edges.h (b)) in them: OWN. tiles 5 and 6: under
//   the roof, past the band, room 2: SHARED, the one buffer. (Until the band, 2026-12-06: 6 tiles and the roof from x 45000, its edge in tile 3 alone.)
// surface 1 (12700 x 12700): no module holds it, a wall in it: every corner in no room: the OUTSIDE buffer, the wall and roof notwithstanding.
// surface 2: drawn 12800 wide, its edges made 12700 wide: NEUTRAL. surface 3: no edges: NEUTRAL. surface 4: no tiles.
static void Plan()
{
	printf("The plan: which tiles get a buffer of their own\n");

	std::vector<AvPxWaterStreamSurface> surfaces = { Surface(88900, 12700, 100, 7, 1), Surface(12700, 12700, 100, 1, 1), Surface(12800, 12700, 100, 2, 1),
	                                                 Surface(12700, 12700, 100, 1, 1), Surface(12700, 12700, 100, 0, 1) };
	std::vector<AvPxWaterEdges> edges(3);
	std::vector<AvPxWaterBox> none;
	AvPxWaterLevelCuts outside;

	outside.modules = &none;
	AvPxWaterEdges_Make({ Wall(2000, -1000, 2000, 14000, -2000, 1000, 1.0f, 0.0f), Wall(16000, 5000, 16000, 6000, -2000, 1000, 1.0f, 0.0f),
	                      Flat(50800, -1000, 90000, 14000, -3000, -1.0f) }, AreaOf(surfaces[0]), -5000, &edges[0]);
	AvPxWaterEdges_Make({ Wall(6000, -1000, 6000, 14000, -2000, 1000, 1.0f, 0.0f), Flat(0, 0, 3000, 3000, -3000, -1.0f) }, AreaOf(surfaces[1]), -5000, &edges[1],
	                    outside);
	AvPxWaterEdges_Make({}, AreaOf(surfaces[1]), -5000, &edges[2]);

	AvPxWaterStreamPlan plan;

	AvPxWaterStream_Plan(edges, surfaces, &plan);
	Check(edges[0].rooms.rooms == 2 && edges[1].rooms.outside > 0 && edges[1].rooms.rooms == 0, "the worlds: two rooms on surface 0; surface 1 in no module");

	std::vector<int> const &a = plan.tileBuffer[0];
	bool const tilesA = a.size() == 7 && a[0] == 1 && a[1] == 2 && a[2] == 3 && a[3] == 4 && a[4] == 5 && a[5] == 6 && a[6] == 6;

	Check(tilesA, "surface 0's tiles read buffers 1 2 3 4 5 6 6 (" + (a.size() == 7 ? std::to_string(a[0]) + " " + std::to_string(a[1]) + " " + std::to_string(a[2]) + " " +
	      std::to_string(a[3]) + " " + std::to_string(a[4]) + " " + std::to_string(a[5]) + " " + std::to_string(a[6]) : std::string("not 7")) + ")");
	Check(plan.buffers.size() == 8 && plan.buffers[0].surface < 0 && Is(plan.buffers[0].every, 4000, 0, 0, 255), "8 buffers, the first the neutral one");
	Check(tilesA && plan.buffers[1].surface == 0 && plan.buffers[1].tileX == 0 && plan.buffers[2].surface == 0 && plan.buffers[2].tileX == 1 &&
	      plan.buffers[4].surface == 0 && plan.buffers[4].tileX == 3 && plan.buffers[5].surface == 0 && plan.buffers[5].tileX == 4,
	      "tiles 0, 1, 3 and 4 have their own: the wall, the short wall, the calm's band either side of the roof's edge");
	Check(plan.buffers.size() == 8 && plan.buffers[3].surface < 0 && Is(plan.buffers[3].every, 4000, 0, 2, 255), "tile 2 shares room 2 open " + Said(BufferAt(plan, 3).every));
	Check(plan.buffers.size() == 8 && plan.buffers[6].surface < 0 && Is(plan.buffers[6].every, 4000, 0, 2, 0), "tiles 5 and 6 share room 2 covered " +
	      Said(BufferAt(plan, 6).every));
	Check(plan.tileBuffer[1].size() == 1 && plan.tileBuffer[1][0] == 7 && plan.buffers.size() == 8 && Is(plan.buffers[7].every, 4000, 0, 255, 255),
	      "surface 1, in no module: the outside buffer, its wall and roof notwithstanding");
	Check(plan.tileBuffer[2].size() == 2 && plan.tileBuffer[2][0] == 0 && plan.tileBuffer[2][1] == 0 && plan.tileBuffer[3].size() == 1 &&
	      plan.tileBuffer[3][0] == 0 && plan.tileBuffer[4].empty(), "surface 2 (edges for another rectangle) and 3 (none): neutral; surface 4: no tiles");
	Check(plan.tiles == 11 && plan.own == 4 && plan.sharing == 4 && plan.outside == 1 && plan.neutral == 3 && plan.pastCap == 0,
	      "11 tiles: 4 own, 4 sharing (1 outside), 3 neutral, none past a cap (" + std::to_string(plan.tiles) + " " + std::to_string(plan.own) + " " +
	      std::to_string(plan.sharing) + " " + std::to_string(plan.outside) + " " + std::to_string(plan.neutral) + ")");

	// THE CARD'S QUESTION: which buffer a tile reads, for the surface it draws
	Check(AvPxWaterStream_BufferOf(plan, 0, surfaces[0], 3, 0) == 4 && AvPxWaterStream_BufferOf(plan, 1, surfaces[1], 0, 0) == 7, "asked for tile 3 of surface 0: 4");

	AvPxWaterStreamSurface moved = surfaces[0];

	moved.xMax = 88800;
	Check(AvPxWaterStream_BufferOf(plan, 0, moved, 3, 0) == 0, "a surface drawn at another rectangle than the plan's: neutral");
	Check(AvPxWaterStream_BufferOf(plan, 0, surfaces[0], 7, 0) == 0 && AvPxWaterStream_BufferOf(plan, 0, surfaces[0], -1, 0) == 0 &&
	      AvPxWaterStream_BufferOf(plan, 0, surfaces[0], 0, 1) == 0 && AvPxWaterStream_BufferOf(plan, 9, surfaces[0], 0, 0) == 0 &&
	      AvPxWaterStream_BufferOf(plan, -1, surfaces[0], 0, 0) == 0, "a tile or surface past the plan's: neutral");

	// THE CORNERS a buffer holds, in the grid's order (corner (i, j) is the (j x 128 + i)th)
	std::vector<AvPxWaterCorner> corners((size_t)kAvPxWaterStreamCorners);

	AvPxWaterStream_Fill(edges, surfaces, BufferAt(plan, 1), corners.data());
	Check(Is(corners[64 * 128 + 25], 500, 0, 2, 255) && Is(corners[0 * 128 + 15], -500, 0, 1, 255) && Is(corners[127 * 128 + 127], 4000, 0, 2, 255),
	      "tile 0: x 2500 z 6400 is 500 in front, room 2; x 1500 z 0 is 500 behind, room 1; x z 12700: no line within reach " + Said(corners[64 * 128 + 25]) +
	      Said(corners[15]) + Said(corners[127 * 128 + 127]));
	Check(Is(corners[60 * 128 + 20], 0, 0, 2, 255), "on the wall's line (x 2000, z 6000): distance 0, the hair puts it in room 2 " + Said(corners[60 * 128 + 20]));

	bool every = true;

	AvPxWaterStream_Fill(edges, surfaces, BufferAt(plan, 6), corners.data());

	for (int k = 0; k < kAvPxWaterStreamCorners; k++)
	{
		every = every && Is(corners[(size_t)k], 4000, 0, 2, 0);
	}

	Check(every, "a shared buffer: its one corner at every corner");

	AvPxWaterStreamBuffer stranger;

	stranger.surface = 2;
	AvPxWaterStream_Fill(edges, surfaces, stranger, corners.data());
	every = true;

	for (int k = 0; k < kAvPxWaterStreamCorners; k++)
	{
		every = every && Is(corners[(size_t)k], 4000, 0, 0, 255);
	}

	Check(every, "a tile's own of a surface whose edges were made for another rectangle: the neutral corner everywhere");

	// THE CALM ON THE PROCESSOR: the byte each buffer holds, worked out again at every corner of every buffer of the plan (and of the stranger's);
	// tile 3's own holds the open half of the band round the roof's edge, so its calm is neither all open nor all covered
	bool same = true;
	int between = 0;

	for (size_t k = 0; k <= plan.buffers.size(); k++)
	{
		AvPxWaterStreamBuffer const one = k < plan.buffers.size() ? plan.buffers[k] : stranger;

		AvPxWaterStream_Fill(edges, surfaces, one, corners.data());

		for (int j = 0; j < kAvPxWaterStreamSide; j++)
		{
			for (int i = 0; i < kAvPxWaterStreamSide; i++)
			{
				short const calm = corners[(size_t)(j * kAvPxWaterStreamSide + i)].calm;

				same = same && AvPxWaterStream_CalmOf(edges, surfaces, one, i, j) == calm;
				between += k == 4 && calm > 0 && calm < 255 ? 1 : 0;
			}
		}
	}

	Check(same && between > 0, "the calm worked out on the processor is the byte every buffer holds, at every corner (" + std::to_string(between) +
	      " of tile 3's between open and covered)");
	Check(AvPxWaterStream_CalmOf(edges, surfaces, BufferAt(plan, 4), -1, 0) == -1 && AvPxWaterStream_CalmOf(edges, surfaces, BufferAt(plan, 4), 128, 0) == -1 &&
	      AvPxWaterStream_CalmOf(edges, surfaces, BufferAt(plan, 4), 0, 128) == -1, "a corner past the tile's 128 x 128: -1");
}

// THE FAR EDGE: a surface 20000 wide is two tiles, the second reaching 7300 past its first corner; its corners past that are held on the edge, as
// water.vsh holds them. A wall at x 19000 facing +x
static void FarEdge()
{
	printf("A tile at the surface's far edge\n");

	std::vector<AvPxWaterStreamSurface> surfaces = { Surface(20000, 12700, 100, 2, 1) };
	std::vector<AvPxWaterEdges> edges(1);
	AvPxWaterStreamPlan plan;
	std::vector<AvPxWaterCorner> corners((size_t)kAvPxWaterStreamCorners);

	AvPxWaterEdges_Make({ Wall(19000, -1000, 19000, 14000, -2000, 1000, 1.0f, 0.0f) }, AreaOf(surfaces[0]), -5000, &edges[0]);
	AvPxWaterStream_Plan(edges, surfaces, &plan);

	int const b = AvPxWaterStream_BufferOf(plan, 0, surfaces[0], 1, 0);

	Check(b > 0 && plan.buffers[(size_t)b].surface == 0 && plan.buffers[(size_t)b].tileX == 1, "tile 1 has its own");
	AvPxWaterStream_Fill(edges, surfaces, plan.buffers[(size_t)(b > 0 ? b : 0)], corners.data());
	Check(corners[72].distance == 900 && corners[73].distance == 1000 && corners[100].distance == 1000 && corners[127].distance == 1000 &&
	      corners[127 * 128 + 127].distance == 1000, "x 19900: 900; from x 20000 (corner 73) on, every corner held at the edge: 1000 (" +
	      std::to_string(corners[72].distance) + " " + std::to_string(corners[73].distance) + " " + std::to_string(corners[127].distance) + ")");
}

// THE CAPS: (1) shared buffers: 65 rooms, each a module 1 tile wide with a tile of no module between each two (that tile, holding the edges of the
// rooms both sides, has its own), so 65 tiles would each share a buffer of their own room: 64 do, the 65th takes its own; (2) own buffers: tiles of
// 127 units, 17 x 16 of them, all within reach of a wall: 256 have their own, 16 take the neutral one; (3) tiles: two surfaces of 200 x 200 tiles, the
// 65,537th on is neutral and past the cap, and one of 300 x 300 has too many to place at all
static void Caps()
{
	printf("The caps\n");

	{
		int const span = 12700;
		std::vector<AvPxWaterStreamSurface> surfaces = { Surface(130 * span, span, 100, 130, 1) };
		std::vector<AvPxWaterEdges> edges(1);
		std::vector<AvPxWaterBox> boxes;
		AvPxWaterLevelCuts level;
		AvPxWaterStreamPlan plan;

		for (int k = 0; k < 65; k++)
		{
			boxes.push_back(Box(2LL * k * span, -1000, (2LL * k + 1) * span, span + 1000));
		}

		level.modules = &boxes;
		AvPxWaterEdges_Make({}, AreaOf(surfaces[0]), -5000, &edges[0], level);
		AvPxWaterStream_Plan(edges, surfaces, &plan);

		int const first = AvPxWaterStream_BufferOf(plan, 0, surfaces[0], 0, 0), last = AvPxWaterStream_BufferOf(plan, 0, surfaces[0], 128, 0);
		int const before = AvPxWaterStream_BufferOf(plan, 0, surfaces[0], 126, 0);

		Check(edges[0].rooms.rooms == 65, "65 rooms (" + std::to_string(edges[0].rooms.rooms) + ")");
		Check(plan.sharing == 64 && plan.own == 66 && plan.buffers.size() == 131 && plan.pastCap == 0, "64 tiles share, 66 have their own (" +
		      std::to_string(plan.sharing) + " " + std::to_string(plan.own) + " " + std::to_string(plan.buffers.size()) + ")");
		Check(first > 0 && plan.buffers[(size_t)first].surface < 0 && plan.buffers[(size_t)first].every.room == 1 && before > 0 &&
		      plan.buffers[(size_t)before].every.room == 64 && last > 0 && plan.buffers[(size_t)last].surface == 0, "room 1's and room 64's share; room 65's has its own");
	}

	{
		std::vector<AvPxWaterStreamSurface> surfaces = { Surface(17 * 127, 16 * 127, 1, 17, 16) };
		std::vector<AvPxWaterEdges> edges(1);
		AvPxWaterStreamPlan plan;

		AvPxWaterEdges_Make({ Wall(1000, -100, 1000, 2200, -2000, 1000, 1.0f, 0.0f) }, AreaOf(surfaces[0]), -5000, &edges[0]);
		AvPxWaterStream_Plan(edges, surfaces, &plan);
		Check(plan.own == 256 && plan.pastCap == 16 && plan.neutral == 16 && plan.buffers.size() == 257 && plan.tileBuffer[0].size() == 272 && plan.tileBuffer[0][255] == 256 &&
		      plan.tileBuffer[0][256] == 0, "272 tiles near a wall: 256 own, the other 16 neutral, past the cap (" + std::to_string(plan.own) + " " +
		      std::to_string(plan.pastCap) + ")");
	}

	{
		std::vector<AvPxWaterStreamSurface> surfaces = { Surface(1000000, 1000000, 100, 200, 200), Surface(1000000, 1000000, 100, 200, 200),
		                                                 Surface(1000000, 1000000, 100, 300, 300) };
		AvPxWaterStreamPlan plan;

		AvPxWaterStream_Plan({}, surfaces, &plan);
		Check(plan.tiles == kAvPxWaterStreamMostTiles && plan.pastCap == 80000 - kAvPxWaterStreamMostTiles && plan.neutral == 80000 &&
		      plan.tileBuffer[2].empty() && AvPxWaterStream_BufferOf(plan, 2, surfaces[2], 0, 0) == 0, "65,536 tiles placed, 14,464 past the cap; 300 x 300: none placed (" +
		      std::to_string(plan.tiles) + " " + std::to_string(plan.pastCap) + ")");
	}
}

// THE SAME EVERY TIME: a plan made twice, and a buffer filled twice, are the same
static void Deterministic()
{
	printf("The same every time\n");

	std::vector<AvPxWaterStreamSurface> surfaces = { Surface(25400, 12700, 100, 2, 1) };
	std::vector<AvPxWaterEdges> edges(1);
	AvPxWaterStreamPlan one, two;
	std::vector<AvPxWaterCorner> a((size_t)kAvPxWaterStreamCorners), b((size_t)kAvPxWaterStreamCorners);

	AvPxWaterEdges_Make({ Wall(3000, -1000, 3000, 14000, -2000, 1000, 1.0f, 0.0f), Flat(0, 0, 6000, 6000, -3000, -1.0f) }, AreaOf(surfaces[0]), -5000, &edges[0]);
	AvPxWaterStream_Plan(edges, surfaces, &one);
	AvPxWaterStream_Plan(edges, surfaces, &two);
	AvPxWaterStream_Fill(edges, surfaces, BufferAt(one, 1), a.data());
	AvPxWaterStream_Fill(edges, surfaces, BufferAt(two, 1), b.data());
	Check(one.tileBuffer == two.tileBuffer && one.buffers.size() == two.buffers.size() && memcmp(a.data(), b.data(), a.size() * sizeof(AvPxWaterCorner)) == 0,
	      "the same plan, the same corners");
}

int main()
{
	Corners();
	Plan();
	FarEdge();
	Caps();
	Deterministic();
	printf("%d checks, %d failed\n", checksMade, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
