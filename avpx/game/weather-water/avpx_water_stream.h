// avpx_water_stream.h: the water's per-corner stream: four numbers for every drawn corner of every water tile, made as the level starts from where its
// water meets the level (avpx_water_edges.h), and read on the card beside each corner's place: a second list of vertices (stream 1, TEXCOORD1) that
// water.vsh and lightWater.vsh read with the corner.
//
// WHAT IT IS FOR. So that the water follows the level's walls, rooms and roofs on the card, without every tile carrying a full buffer of those numbers.
// The rule here is pure code with no game state; tests/avpx_water_stream_test checks it on made-up worlds. The level's part is in
// avpx_water_edges_level.cpp (the plan, made right after the edges), the card's in d3d_render.cpp (the buffers). READ FIRST: the corner's four numbers
// and WHICH TILES GET A BUFFER OF THEIR OWN below.
//
// A CORNER'S FOUR NUMBERS, each a whole number of 16 bits (the card's SHORT4: 8 bytes a corner, a type every vs_2_0 card reads):
//   - its DISTANCE to the nearest wall line at the still water, in units (a unit is a millimetre): above 0 on the wall's open water side, below 0
//     behind it, and kAvPxWaterEdgeReach (4000) when no line is within reach (AvPxWaterCut_Nearest);
//   - that wall's RUN PER RISE times kAvPxWaterStreamRunScale (2048), held to +-32767 (the run is held to +-16, and 16 x 2048 is one past what 16
//     bits hold); 0 with no line;
//   - its ROOM, 0 to 255 (AvPxWaterRooms_At): 0 where the rooms don't cut the rings (no rooms made, or too many), 255 for water in no module
//     or walled in alone;
//   - its CALM, 0 (covered) to 255 (open to the sky), AvPxWaterCalm_At times 255.
// A tile's corners are the card's grid of 128 x 128, in its order (corner (i, j) is the (j * 128 + i)th), corner (i, j) at x0 + min(i x square,
// reachX), z0 + min(j x square, reachZ), as water.vsh places it (avpx_water_card.h TileAt: the last ones held on the surface's far edges).
//
// WHICH TILES GET A BUFFER OF THEIR OWN (128 KB each): only one whose numbers differ from corner to corner. Every other tile shares one buffer with
// every tile whose corners all read the same four numbers:
//   - a tile wholly in no module or walled in alone (every corner's room 255: water nobody can stand by, outside every module or inside a
//     wall) shares the one of room 255, distance 4000, run 0, calm 255;
//   - a tile with no wall line within reach of it (AvPxWaterCut_AnyWithin), one calm over it (AvPxWaterCalm_Uniform) and one room
//     (AvPxWaterRooms_One) shares the one of that room and calm, distance 4000 and run 0.
// THE NEUTRAL BUFFER, always the first: distance 4000, run 0, room 0, calm 255, the water as it was before the stream (its waves up to every wall,
// its rings through them, the wind everywhere). A surface with no edges, a tile past a cap, and a tile the plan doesn't know take it.
//
// HOSTILE NUMBERS (Tao 3): the tiles come from the level's water records (the reader holds them small: at most 4096 tiles in a level), and the rule
// holds its own caps anyway: own buffers kAvPxWaterStreamMostOwn (32 MB), shared ones kAvPxWaterStreamMostShared, tiles placed
// kAvPxWaterStreamMostTiles. Past one, a tile takes the neutral buffer, and the counts say how many. Every place is worked out in 64 bits or doubles,
// and every number is held inside 16 bits before it is stored.
#pragma once

#include <vector>

#include "avpx_water_edges.h"

// The stream's sizes and limits, set here and read by the plan, the fill and the card's buffers: a tile's corners a side and in all, the scale a run per
// rise is stored at, and the caps (tiles with a buffer of their own, shared buffers, tiles placed), all counts.
int const kAvPxWaterStreamSide = 128;                                              // a tile's corners a side (avpx_water_card.h kTileSquares + 1)
int const kAvPxWaterStreamCorners = kAvPxWaterStreamSide * kAvPxWaterStreamSide;   // a tile's corners: 16,384, 128 KB of numbers
int const kAvPxWaterStreamRunScale = 2048;                                          // a run per rise of 1 is stored as 2048
int const kAvPxWaterStreamMostOwn = 256;                                            // tiles of one level with a buffer of their own (32 MB)
int const kAvPxWaterStreamMostShared = 64;                                          // shared buffers of one level (8 MB)
int const kAvPxWaterStreamMostTiles = 1 << 16;                                      // tiles placed in one level

// One corner's four numbers, as the card reads them (SHORT4)
struct AvPxWaterCorner
{
	short distance;
	short runPerRise;
	short room;
	short calm;
};

static_assert(sizeof(AvPxWaterCorner) == 8, "a corner is the card's SHORT4: 8 bytes");

// The neutral corner: the water as it was before the stream
inline AvPxWaterCorner AvPxWaterStream_Neutral()
{
	AvPxWaterCorner corner;

	corner.distance = (short)kAvPxWaterEdgeReach;
	corner.runPerRise = 0;
	corner.room = 0;
	corner.calm = 255;
	return corner;
}

// One buffer of the plan: one tile's own (surface 0 or more), or shared (surface -1: every corner reads `every`)
struct AvPxWaterStreamBuffer
{
	int surface = -1;
	int tileX = 0, tileZ = 0;
	AvPxWaterCorner every = AvPxWaterStream_Neutral();
};

// One surface's tiles as the card draws them (avpx_data.h AvPxWaterSurface: its rectangle, square and tile counts), so the plan can be checked
// against the surface it is drawn for
struct AvPxWaterStreamSurface
{
	int xMin = 0, zMin = 0, xMax = 0, zMax = 0;
	int square = 0;
	int tilesX = 0, tilesZ = 0;
};

// The plan of one level: which buffer each tile of each surface reads
struct AvPxWaterStreamPlan
{
	std::vector<AvPxWaterStreamBuffer> buffers;     // the neutral first, then the others in the order they were first needed
	std::vector<AvPxWaterStreamSurface> surfaces;   // the surfaces it was made for, in their order
	std::vector<std::vector<int> > tileBuffer;      // for each surface, for each tile (tz * tilesX + tx): its buffer's place in buffers
	long long tiles = 0;                            // tiles placed
	long long own = 0;                              // with a buffer of their own
	long long sharing = 0;                          // sharing a buffer that isn't the neutral one
	long long outside = 0;                          // of those, wholly in no module or walled in alone (every corner 255)
	long long neutral = 0;                          // taking the neutral buffer
	long long pastCap = 0;                          // of those, past a cap
};

// One corner's four numbers at (x, z), from one surface's edges
AvPxWaterCorner AvPxWaterStream_Corner(AvPxWaterEdges const &edges, double x, double z);

// The plan of one level: for each surface (surfaces[s], with its edges edges[s]; a surface past the edges' count, or whose edges were made for another
// rectangle or square, takes the neutral buffer for every tile)
void AvPxWaterStream_Plan(std::vector<AvPxWaterEdges> const &edges, std::vector<AvPxWaterStreamSurface> const &surfaces, AvPxWaterStreamPlan *out);

// The buffer the plan gives tile (tx, tz) of surface s, drawn for `surface`: the neutral one (0) when the plan has no such tile, or was made for
// another rectangle, square or tile count
int AvPxWaterStream_BufferOf(AvPxWaterStreamPlan const &plan, int s, AvPxWaterStreamSurface const &surface, int tx, int tz);

// One buffer's kAvPxWaterStreamCorners corners, in the grid's order, into corners (which holds them all). A shared buffer is its one corner
// everywhere; a buffer whose surface has no edges here is the neutral one everywhere
void AvPxWaterStream_Fill(std::vector<AvPxWaterEdges> const &edges, std::vector<AvPxWaterStreamSurface> const &surfaces, AvPxWaterStreamBuffer const &buffer,
	AvPxWaterCorner *corners);

// THE CALM ON THE PROCESSOR: the calm byte (0 to 255) AvPxWaterStream_Fill writes at corner (i, j) of a buffer, worked out the same way, so the water's
// height on the processor (the view's waterline) can fade by the very byte the card reads; -1 for a corner past the tile's 128 x 128
int AvPxWaterStream_CalmOf(std::vector<AvPxWaterEdges> const &edges, std::vector<AvPxWaterStreamSurface> const &surfaces, AvPxWaterStreamBuffer const &buffer,
	int i, int j);

// THE LEVEL THAT'S LOADED (the game only). The plan of the level's water, made right after its edges (avpx_water_edges_level.cpp AvPxWater_PlanStream,
// called at the level's start: game.cpp), with a log line; AvPxWaterStreamPlanCount counts the plans made, so the card knows a new one from the last.
// A surface with no edges, or a level with no water, has a plan whose every tile reads the neutral buffer
extern AvPxWaterStreamPlan AvPxWaterStreamPlanMade;
extern long long AvPxWaterStreamPlanCount;
void AvPxWater_PlanStream();

// Surface s of the level as the card draws it (avpx_data.h AvPxWaterSurfaces: its rectangle, square and tiles); all 0 past the level's surfaces
AvPxWaterStreamSurface AvPxWater_StreamSurfaceOf(int s);

// THE CARD'S PART (d3d_render.cpp). The plan's buffers made on the card at the level's start, while it loads (a new card gets them made when the water
// is first drawn on it)
void AvPxWater_MakeStreamOnCard();

// The calm byte the card reads at corner (i, j) of tile (tx, tz) of surface s: the tile's buffer's (the neutral one's, 255, when the card couldn't
// make its own). False for a surface, tile or corner past the level's, or when the card has no stream at all (its water isn't drawn). Never reads the
// card's memory: it works the byte out as the buffer's was (AvPxWaterStream_CalmOf)
bool AvPxWaterStream_CornerCalm(int s, int tx, int tz, int i, int j, int *calm);
