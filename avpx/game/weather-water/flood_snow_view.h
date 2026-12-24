// flood_snow_view.h: what the flood and snow layers draw, and the sums that turn it into triangles. Written 2026-12-22 for the AvP port (the rain and snow
// proof of concept: "see it flood and snow").
//
// WHAT THIS IS. The game keeps, for each module that has weather, a top-down map of cells on the roof map's grid (1 m): how deep the water is on each cell,
// how deep the snow is, which of the level's own floor polygons the cell's roof-map line landed on, and where water runs over a lip (an edge). This file does
// NOT make those maps (the build-up code does) and does not draw (the renderer's flood_snow_draw.cpp does): it says what shape it reads them in
// (FloodSnowSource below), and works out, with no game or card in it, the corners of the triangles to draw from them:
//   - the FLOOD and the SNOW layers: the level's OWN floor polygons, drawn again where an open cell has water or snow, each cell cut out of its polygon (the
//     polygon's outline clips it, so nothing runs past a floor's edge, through a wall or behind one) and raised by that cell's depth. A cell with no floor
//     is dry and has nothing drawn;
//   - the BRIDGE STRIPS: where water runs over a lip and a wall stands flush under it (the edge's `flush`), a thin upright strip a few centimetres in
//     front of the wall, as wide as the stretch of lip, from the lip down to the foot.
// A world y grows DOWN in this game (a lower place has a larger y), so a surface above the ground is at ground - depth.
//
// The map's arrays are read, never written. Every count is checked before it sizes anything (a level is hostile input).

#ifndef FLOOD_SNOW_VIEW_H
#define FLOOD_SNOW_VIEW_H

#include <math.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>

#include <algorithm>
#include <array>
#include <unordered_map>
#include <vector>

#include "real_numbers.h"   // IsRealNumber: a place told to be a number by its bits before a cell is made of it (the game is built with /fp:fast)

// Caps: more than these is refused (nothing drawn), never half drawn
static const int kFloodSnowMostModules = 1024;
static const int kFloodSnowMostCellsAside = 512;
static const int kFloodSnowMostEdges = 4096;
static const int kFloodSnowMostFloors = 1 << 20;
static const int kFloodSnowMostCorners = 8;   // a floor polygon's most corners
static const int kFloodSnowMostWalls = 16384;
static const int kFloodSnowMostTrailSize = 1024;   // the trail map's most texels across

// One module's map, as the build-up code gives it (cell (x, z) is at index z * cellsX + x)
struct FloodSnowModuleView
{
	int module;                  // the module's number in the level (for the log)
	int cellsX, cellsZ;          // cells along x and along z
	int originX, originZ;        // world x and z, in mm, of the corner of cell (0, 0)
	int cellSize;                // a cell's side, in mm (1000 on the roof map's grid)
	const uint16_t *water;       // water depth on each cell, in mm; 0: none
	const uint16_t *snow;        // snow depth on each cell, in mm; 0: none
	const uint8_t *open;         // 1: open to the sky; 0: under a roof or on no floor (nothing is drawn there)
	int fine;                    // the fine open mask's subcells along a cell's side (4: 25 cm); 0 when there is none
	const uint8_t *openFine;     // (cellsX x fine) x (cellsZ x fine) values, 255 open, 0 not, row by row; null when there is none
	const uint8_t *openTaper;    // laid out as openFine: the distance to the nearest closed subcell, 0 there up to 255 at the taper's width (60 cm) and
	                             // beyond, smooth (the stencil cover's taper of the snow's thickness); null when there is none
	const int32_t *floor;       // per cell: its place in the source's floors, or -1 for none
	const uint8_t *under = nullptr;    // WATER UNDER COVER, per cell: 1 where the cell has a second ground under its first face (a deck's, a roof's); null when there is none to tell
	const int32_t *underY = nullptr;   // and that ground's y, in mm (meaningful where under is 1); null with under
	// THE WATER'S SHEETS AS THE SPLIT TAKES THEM (water_cover_area.h SplitBySheets): how many (0: none given), then for each sheet and cell whether it has a ground there and that
	// ground's y in mm (a none where it lies on no floor's plane), and for each cell the sheet of its first face, or -1. For now made from today's two grounds (open, floor, under,
	// underY: WaterCover::SheetsOfTwoGrounds, in flood_snow_source.cpp); when the sheets come from the floors, only what fills these changes
	int sheets = 0;
	const uint8_t *sheetHas = nullptr;   // sheets x cells
	const float *sheetY = nullptr;       // sheets x cells
	const int32_t *sky = nullptr;        // cells
	unsigned version;            // changes when the depths change, so the corners are made again only then
};

// A floor polygon of the level, in world mm: the corners go round it, and it faces the way (faceX, faceY, faceZ) says, in 1/1000 (flat ground: 0, -1000, 0)
struct FloodSnowFloorView
{
	int module;                  // the place in the source's modules of the map whose cells landed on it; -1 for a ROCK's face (AvPxBuildUpRock): in no map's cells, only in the cut and the ground
	int corners;                 // 3 to kFloodSnowMostCorners
	int x[kFloodSnowMostCorners], y[kFloodSnowMostCorners], z[kFloodSnowMostCorners];
	int faceX, faceY, faceZ;     // in thousandths; a rock's in its slope form (faceY -1000, faceX and faceZ the change of y over a metre in mm): every reader divides by faceY, so both read alike
};

// A lip where water runs over to a lower place (the build-up code.s edge list)
struct FloodSnowEdgeView
{
	int module;
	int x, z;                    // world mm, the middle of the lip's stretch
	int nx, nz;                  // the direction out to the lower side, horizontal, in 1/1000 (a unit vector times 1000)
	int width;                   // mm along the lip
	int lipY, footY;             // world y of the lip and of the foot below it, in mm (footY > lipY)
	int flush;                   // 1: a wall stands right under the lip, so a strip goes there; 0: nothing under it, and it drips
	int flow;                    // 0 to 255: how much runs over
};

// A wall the snow clings to and drifts against (the build-up code's wall list, made once), in world mm: its corners, the way out to its open side
// (horizontal, in 1/1000), and per corner the ground's y 50 cm out in front of it and that place in the map's picture (0 to 1), so the snow on the wall
// reads the snow lying in front of it; windward is 0 to 1, how much it faces into its module's wind (0.5: no wind of its own)
struct FloodSnowWallView
{
	int corners;                 // 3 to kFloodSnowMostCorners
	int x[kFloodSnowMostCorners], y[kFloodSnowMostCorners], z[kFloodSnowMostCorners];
	int outX, outZ;
	int footY[kFloodSnowMostCorners];
	float mapU[kFloodSnowMostCorners], mapV[kFloodSnowMostCorners];
	float windward;
	int topY;                    // its highest corner's y
	int topLip;                  // 1: an edge's lip runs along its top: snow builds under it
};

// The trail map round the player (the build-up code's AvPxTrail): for each texel, the change to the snow's top there in mm plus 1000 (1000: none;
// less: a footprint pressed in; more: the rim round one). Texel (x, z) is at change[z * size + x], its low corner at originX + x * cellSize (mm)
struct FloodSnowTrailView
{
	int originX, originZ;        // world mm of the low corner of texel (0, 0)
	int cellSize;                // a texel's side, mm
	int size;                    // texels across and along
	const uint16_t *change;      // size x size values
	unsigned version;            // changes when the values or the window move
};

// A doorway's box, grown round the opening (the build-up code's door boxes), in world mm, y down: the side snow is cut away inside it
static const int kFloodSnowMostDoorBoxes = 4096;

struct FloodSnowDoorBoxView
{
	float x0, y0, z0, x1, y1, z1;
};

struct FloodSnowSource
{
	int count;
	const FloodSnowModuleView *modules;
	int edgeCount;
	const FloodSnowEdgeView *edges;
	int floorCount;
	const FloodSnowFloorView *floors;
	int wallCount;
	const FloodSnowWallView *walls;
	int doorBoxCount;
	const FloodSnowDoorBoxView *doorBoxes;
	const FloodSnowTrailView *trail;   // null when there is none (no snow, or a size past the cap)
	const struct FloodSnowCorner *skyVolumes;   // the sky's shadow volumes (snow_cover.h): closed prisms as triangles, made once at load; null when not made
	int skyVolumeCorners;                       // how many corners (three a triangle)
	unsigned skyVolumesVersion;                 // changes when they are made again
	const struct FloodSnowCorner *cutGround;    // the cut's ground (snow_cover.h): the level's open area, exact, cut at 25 cm, made once at load; null when not made
	int cutGroundCorners;                       // how many corners
	const uint32_t *cutGroundIndices;           // three a triangle, each under cutGroundCorners
	int cutGroundIndexCount;                    // how many indices
	unsigned cutGroundVersion;                  // changes when it is made again
	const struct FloodSnowCorner *underGround;  // WATER UNDER COVER (snow_area.h AvPxWaterUnderCorners): the second sheet's ground, made with the cut's and laid out as it; null when there is none
	int underGroundCorners;
	const uint32_t *underGroundIndices;         // three a triangle, each under underGroundCorners
	int underGroundIndexCount;
	int underSheetCount;                        // the later sheets' ranges of those indices: one entry a sheet, sheet 0's (the first's) empty; 0 when there is no under ground. Each range lies inside the indices, three to a triangle
	const struct FloodSnowSheetRange *underSheets;
	// THE ONE WATER SURFACE (snow_area.h AvPxWaterSurfaceCorners): every floor of the level in one mesh, made with the cut's ground when the card's material is
	// water and the level's floors are made; null when it is not. The records lie beside the corners one for one (as many of them): what each corner reads of the
	// water's field. Whole together or not at all: the corners, the indices (three a triangle, each under waterSurfaceCorners) and the records
	const struct FloodSnowCorner *waterSurface;
	int waterSurfaceCorners;
	const uint32_t *waterSurfaceIndices;
	int waterSurfaceIndexCount;
	const struct FloodSnowWaterCorner *waterSurfaceRecords;
	double time;                 // the clock, in seconds
	bool flood;                  // draw the flood layer
	bool snow;                   // draw the snow layer
};

// Where one later water sheet's triangles lie in the under ground's indices: indexCount indices (a multiple of three) from firstIndex, each under underGroundCorners
struct FloodSnowSheetRange
{
	unsigned firstIndex, indexCount;
};

// A corner of what is drawn: where, and what the pixel shader needs. 12 bytes of place, 16 of texture 0 (u and v in metres of world, the depth in mm,
// a layer's own number), 8 of texture 1 (which way is downhill and how steep, as x and z)
struct FloodSnowCorner
{
	float x, y, z;
	float u, v, depth, extra;
	float downX, downZ;
};

// BESIDE A CORNER OF THE ONE WATER SURFACE, one for one (the mesh's second list): what the corner reads of the water's field. Added 2026-12-24 for the AvP port.
// A corner names its own places (water_corner_places.h), so the drawing knows no sheet. 36 bytes.
//   name: the places it reads, each as the card names a place (water_tall.h: its texel's row x 1024 + x), -1 for none. A SURFACE corner: its own place, the
//         place toward x, the place toward z, the place across. A FALL's row (water_faces.h): 0 and 1 the brink's place, 2 and 3 the landing's.
//   shareX, shareZ: a surface corner: how far toward x and toward z it stands, 0 to 0.5. A fall's row: 0, and its height below its brink in mm.
//   outX, outZ: the flat way out of the face that hangs from, or stands on, this corner's edge; its length is the face's slope (1 upright); 0, 0 for none.
//   kind: kFloodSnowWaterDry a surface corner wet only by what stands over it; kFloodSnowWaterFilm one that also carries the water running over it;
//         kFloodSnowWaterFallOnWall a fall's row with a wall under its brink; kFloodSnowWaterFallFree one with none
struct FloodSnowWaterCorner
{
	float name[4];
	float shareX, shareZ;
	float outX, outZ;
	float kind;
};

static const float kFloodSnowWaterDry = 0.0f, kFloodSnowWaterFilm = 1.0f, kFloodSnowWaterFallOnWall = 2.0f, kFloodSnowWaterFallFree = 3.0f;

namespace FloodSnow
{
	// How many cells each test of BuildFloorLayer turned away, over the whole run (for the log: why a layer is empty)
	struct Turned
	{
		unsigned long long closed, noFloor, shallow, badFloor, tiny, made;
		int faceYFirst;
	};

	inline Turned &Counts()
	{
		static Turned t = {};
		return t;
	}

	// The least depth that is drawn, in mm: under it the cell is dry (or has no snow)
	static const float kLeastWater = 4.0f;
	static const float kLeastSnow = 6.0f;

	// How far in front of its wall a bridge strip stands, in mm ("a few cm")
	static const float kStripStandOff = 40.0f;

	// How far a layer floats over its floor so the two never fight for the same depth, in mm
	static const float kRimFar = 1000.0f;   // mm: a corner of the ground this far from every rim (or with none near it) has the snow's full height (the shoulder, below)
	static const float kLiftOffFloor = 8.0f;

	// How far each cell's square is grown when it cuts the floor out, in mm: neighbouring cells overlap a little, so the rounding of two cuts along one line
	// never leaves a hair-thin crack between them
	static const float kCellOverlap = 3.0f;

	// How far a point is inside one side of a cell's square (0..3: low x, high x, low z, high z): 0 or more is inside
	inline float SideDistance(int side, float x, float z, float x0, float z0, float size)
	{
		switch (side)
		{
			case 0: return x - x0;
			case 1: return x0 + size - x;
			case 2: return z - z0;
			default: return z0 + size - z;
		}
	}

	inline bool ModuleIsSound(const FloodSnowModuleView &m)
	{
		if (m.cellsX < 1 || m.cellsZ < 1 || m.cellsX > kFloodSnowMostCellsAside || m.cellsZ > kFloodSnowMostCellsAside || m.cellSize < 100 || m.cellSize > 100000)
		{
			return false;
		}

		return m.open && (m.water || m.snow);
	}

	// One layer of one module as triangles: for each open cell that has enough in it, the floor polygon its line landed on, clipped to the cell's square
	// (so the layer follows the floor's own outline), raised by the cell's depth. layer is the module's water or its snow array; least is the depth under
	// which a cell is not drawn; layerNumber goes in `extra`; moduleAt is this module's place in the source.
	inline void BuildFloorLayer(const FloodSnowModuleView &m, int moduleAt, const FloodSnowFloorView *floors, int floorCount, const uint16_t *layer, float least,
	                            float layerNumber, std::vector<FloodSnowCorner> *out)
	{
		if (!ModuleIsSound(m) || !layer || !m.floor || !floors || floorCount < 1 || floorCount > kFloodSnowMostFloors)
		{
			return;
		}

		const float size = (float)m.cellSize;

		for (int cz = 0; cz < m.cellsZ; cz++)
		{
			for (int cx = 0; cx < m.cellsX; cx++)
			{
				const size_t at = (size_t)cz * (size_t)m.cellsX + (size_t)cx;
				const int fi = m.floor[at];

				if (!m.open[at])
				{
					Counts().closed++;
					continue;
				}

				if (fi < 0 || fi >= floorCount)
				{
					Counts().noFloor++;
					continue;
				}

				if (layer[at] < least)
				{
					Counts().shallow++;
					continue;
				}

				const FloodSnowFloorView &f = floors[fi];

				// The floor is the cell's own (its floor[] names it), so it is drawn here whichever map the floor's entry names first: since the maps'
				// commit 682e1a18b6 a floor is ONE entry per level polygon, and its cells can lie in two modules' maps. (moduleAt is kept for the caller.)
				(void)moduleAt;

				if (f.corners < 3 || f.corners > kFloodSnowMostCorners || f.faceY > -100 || f.faceY < -1000)
				{
					Counts().badFloor++;
					Counts().faceYFirst = f.faceY;
					continue;   // a floor that does not face up
				}

				const float depth = (float)layer[at];
				const float x0 = (float)m.originX + (float)cx * size - kCellOverlap;
				const float z0 = (float)m.originZ + (float)cz * size - kCellOverlap;
				const float grown = size + 2.0f * kCellOverlap;   // the grown square's side

				// the polygon, cut by the cell's four sides in turn (a convex clipper over any polygon): at most 8 + 4 corners
				float px[16], pz[16];
				int n = f.corners;

				for (int k = 0; k < n; k++)
				{
					px[k] = (float)f.x[k];
					pz[k] = (float)f.z[k];
				}

				for (int sideAt = 0; sideAt < 4 && n >= 3; sideAt++)
				{
					float qx[16], qz[16];
					int q = 0;

					for (int k = 0; k < n; k++)
					{
						const int j = (k + 1) % n;
						const float ak = SideDistance(sideAt, px[k], pz[k], x0, z0, grown);
						const float aj = SideDistance(sideAt, px[j], pz[j], x0, z0, grown);

						if (ak >= 0.0f && q < 15)
						{
							qx[q] = px[k];
							qz[q] = pz[k];
							q++;
						}

						if ((ak >= 0.0f) != (aj >= 0.0f) && q < 15)
						{
							const float t = ak / (ak - aj);
							qx[q] = px[k] + (px[j] - px[k]) * t;
							qz[q] = pz[k] + (pz[j] - pz[k]) * t;
							q++;
						}
					}

					n = q;
					memcpy(px, qx, sizeof(float) * (size_t)q);
					memcpy(pz, qz, sizeof(float) * (size_t)q);
				}

				if (n < 3)
				{
					Counts().tiny++;
					continue;
				}

				Counts().made++;

				// the floor's plane: y at (x, z) from its first corner and its facing (y grows down: facing up is a negative faceY)
				const float fy = (float)f.faceY;
				const float slopeX = -(float)f.faceX / fy;   // the ground's change of y along x, per mm
				const float slopeZ = -(float)f.faceZ / fy;
				const float ox = (float)f.x[0];
				const float oz = (float)f.z[0];
				const float oy = (float)f.y[0];

				FloodSnowCorner first, previous;
				for (int k = 0; k < n; k++)
				{
					FloodSnowCorner c;
					c.x = px[k];
					c.z = pz[k];
					c.y = oy + slopeX * (px[k] - ox) + slopeZ * (pz[k] - oz) - depth - kLiftOffFloor;   // above the floor is less y
					c.u = c.x * 0.001f;
					c.v = c.z * 0.001f;
					c.depth = depth;
					c.extra = layerNumber;
					c.downX = slopeX * 1000.0f;   // the ground's change of y over a metre
					c.downZ = slopeZ * 1000.0f;

					if (k == 0)
					{
						first = c;
					}
					else if (k >= 2)
					{
						out->push_back(first);
						out->push_back(previous);
						out->push_back(c);
					}

					previous = c;
				}
			}
		}
	}

	// The bridge strips: for each edge with a wall flush under its lip, an upright strip in front of the wall from the lip to the foot, as wide as the
	// stretch of lip, with u along its width in metres and v down it in metres, `depth` its flow, and extra 2 (the strips' own number)
	inline void BuildStrips(const FloodSnowEdgeView *edges, int count, std::vector<FloodSnowCorner> *out)
	{
		if (!edges || count < 1 || count > kFloodSnowMostEdges)
		{
			return;
		}

		for (int i = 0; i < count; i++)
		{
			const FloodSnowEdgeView &e = edges[i];

			if (!e.flush || e.width < 10 || e.width > 100000 || e.footY <= e.lipY || e.footY - e.lipY > 100000 || e.flow < 1)
			{
				continue;
			}

			float nx = (float)e.nx * 0.001f;
			float nz = (float)e.nz * 0.001f;
			const float length = sqrtf(nx * nx + nz * nz);

			if (length < 0.5f || length > 1.5f)
			{
				continue;   // not a direction
			}

			nx /= length;
			nz /= length;

			// the strip stands off its wall toward the lower side, along the lip's own direction across (perpendicular to n)
			const float tx = -nz;
			const float tz = nx;
			const float half = (float)e.width * 0.5f;
			const float cx = (float)e.x + nx * kStripStandOff;
			const float cz = (float)e.z + nz * kStripStandOff;
			const float height = (float)(e.footY - e.lipY);

			FloodSnowCorner four[4];

			for (int k = 0; k < 4; k++)
			{
				const float side = (k & 1) ? half : -half;     // 0, 2: one side; 1, 3: the other
				const bool foot = (k >> 1) != 0;                // 0, 1: the lip; 2, 3: the foot
				FloodSnowCorner &c = four[k];

				c.x = cx + tx * side;
				c.z = cz + tz * side;
				c.y = foot ? (float)e.footY : (float)e.lipY;
				c.u = (side + half) * 0.001f;
				c.v = foot ? height * 0.001f : 0.0f;
				c.depth = (float)e.flow;
				c.extra = 2.0f;
				c.downX = 0.0f;
				c.downZ = 1.0f;   // straight down the face
			}

			const int order[6] = { 0, 1, 2, 1, 3, 2 };

			for (int k = 0; k < 6; k++)
			{
				out->push_back(four[order[k]]);
			}
		}
	}

	// ---- THE SNOW ON THE GROUND, DRAWN PER PIXEL FROM A PICTURE OF THE MAP (added 2026-12-22 for the AvP port) ----
	//
	// His words, relayed, in the order they came: the snow should "build up multiple little spots that grow/join with others dynamically ... and
	// covering the ground"; "spots should show across two texture if they fall in between, the maps should be connected/one thing"; "imperfections on
	// the underlying geometry show as gaps we need to stich/fill"; and, of a snow whose border was a staircase of the map's 1 m cells, "unless we can
	// blur those edges somehow".
	//
	// HOW. The renderer keeps a small picture of the map on the card, one texel per cell (flood_snow_draw.cpp): its red is the snow's depth, its green
	// whether the cell is open to the sky, its blue the level's light there. The card reads it BILINEARLY, so between cells every one of them ramps
	// smoothly, and the pixel shader (floodSnowSnow.psh) decides how much snow shows at each pixel from it: a fixed noise over the world against the
	// depth, so spots come first, grow and join, and the open-to-the-sky ramp, so the snow's border is a smooth curve at any angle, never the cells'
	// squares. The vertex shader (floodSnowGround.vsh) lifts the surface by the depth it reads there.
	// So what is made HERE, once per map, is only WHERE there is ground: every one of the level's floors that lies in an open cell, or in a cell next to
	// one (the band where the border ramps), at that cell's ground, cut to the map's cells (so its corners are a cell apart at most) and grown 5 cm
	// in its own plane (so a crack or a small step between two of the level's polygons is covered). Nothing here changes as the snow builds: only the
	// picture does.
	// The corner carries: u, v = world metres (the noise), depth, extra = where it is in the picture (0 to 1 across the map), downX, downZ = the floor's
	// slope.

	static const float kSameGround = 600.0f;   // mm: a floor this near a cell's own ground (at the cell's middle) is drawn in it
	static const float kSnowGrow = 50.0f;      // mm (a game unit is a mm; his words: "let's increase to like 5cm", "50 game units right?"): each floor is grown outward this much in its own plane, so a crack or a small step between two of the
	                                           // level's polygons (his words: "imperfections on the underlying geometry show as gaps") is covered

	// Which floors lie in each cell of one map, made once (the level does not change): a cell that is open, or next to an open cell, takes every floor
	// whose (grown) outline's box meets its square and whose plane, at the cell's middle, is within kSameGround of the cell's ground. The cell's ground is
	// the plane of the floor its own line landed on, or, for a closed cell beside an open one, that open neighbour's.
	// WITH THE CUT there is a second list, `laid`: the same cells, every floor whose box meets the square, with no same-ground test (MakeSnowCellFloors
	// says why). The snow is laid from it and each laid floor gets its own rims (BuildSnowRims), while `list` still decides where a floor's end joins other
	// ground (GroundJoinsAt): there a floor far above in the same cell must not count as the ground going on, or every rim at a cliff's foot is dropped
	struct SnowCellFloors
	{
		bool made = false;
		int cellsX = 0, cellsZ = 0, originX = 0, originZ = 0, floorCount = 0;   // the map and floors it was made for (another level: made again)
		unsigned floorsSum = 0;   // FloorsSum of the floors it was made from: another level whose map has the same size and as many floors is made again too
		std::vector<int> start;   // cellsX * cellsZ + 1: cell i's floors are list[start[i] .. start[i + 1])
		std::vector<int> list;
		std::vector<int> laidStart;   // with the cut, cellsX * cellsZ + 1: cell i's floors to lay are laid[laidStart[i] .. laidStart[i + 1]); empty without it
		std::vector<int> laid;
	};

	// The floors to LAY snow from in cells: `laid` when it was made (the cut), else `list` (the map's way)
	inline std::vector<int> const &CellFloorsToLayStart(const SnowCellFloors &c)
	{
		return c.laidStart.empty() ? c.start : c.laidStart;
	}

	inline std::vector<int> const &CellFloorsToLay(const SnowCellFloors &c)
	{
		return c.laidStart.empty() ? c.list : c.laid;
	}

	// A cheap sum over every floor's corners, so a cell list made for one level's floors is never taken for another's (see SnowCellFloors)
	inline unsigned FloorsSum(const FloodSnowFloorView *floors, int floorCount)
	{
		unsigned sum = (unsigned)floorCount * 2654435761u;

		for (int i = 0; floors && i < floorCount; i++)
		{
			const FloodSnowFloorView &f = floors[i];
			const int n = f.corners < 0 ? 0 : (f.corners > kFloodSnowMostCorners ? kFloodSnowMostCorners : f.corners);

			for (int c = 0; c < n; c++)
			{
				sum = sum * 31u + (unsigned)f.x[c] * 3u + (unsigned)f.y[c] * 5u + (unsigned)f.z[c] * 7u;
			}
		}

		return sum;
	}

	inline float FloorPlaneY(const FloodSnowFloorView &f, float x, float z)
	{
		const float fy = (float)f.faceY;
		return (float)f.y[0] - (float)f.faceX / fy * (x - (float)f.x[0]) - (float)f.faceZ / fy * (z - (float)f.z[0]);
	}

	inline bool FloorFacesUp(const FloodSnowFloorView &f)
	{
		return f.corners >= 3 && f.corners <= kFloodSnowMostCorners && f.faceY <= -100 && f.faceY >= -1000;
	}

	// A floor that is a ROCK's face (module -1, flood_snow_source.cpp): steeper than a floor, up to 1 degree off upright. Its snow is the ground's own steep-floor
	// snow: its hold and its slope are its own (never a cell's: a cell's ground is a map floor, and a rock is none), so a rock's corner keeps what its face says
	inline bool FloorIsRock(const FloodSnowFloorView &f)
	{
		return f.module < 0;
	}

	// The floor a cell's ground is read from: its own, or an open neighbour's (-1: none, the cell takes no snow)
	inline int SnowGroundFloor(const FloodSnowModuleView &m, const FloodSnowFloorView *floors, int floorCount, int cx, int cz)
	{
		for (int k = 0; k < 9; k++)
		{
			const int nx = cx + (k == 0 ? 0 : ((k - 1) % 3) - 1);
			const int nz = cz + (k == 0 ? 0 : ((k - 1) / 3) - 1);

			if (nx < 0 || nz < 0 || nx >= m.cellsX || nz >= m.cellsZ)
			{
				continue;
			}

			const size_t at = (size_t)nz * (size_t)m.cellsX + (size_t)nx;
			const int fi = m.floor[at];

			if (m.open[at] && fi >= 0 && fi < floorCount && FloorFacesUp(floors[fi]))
			{
				return fi;
			}
		}

		return -1;
	}

	// everyFloor (THE CUT, the exact way: snow_area.h) also makes `laid`: a cell with a ground takes EVERY floor whose box meets its square, with no
	// same-ground test. The cell's one line can land on something else standing in it (a rock's face) while a floor beside it lies open to the sky; the test
	// then dropped that floor's open part in the cell, and the snow stopped at the cell's line short of the rock's foot (a strip of bare floor). With the cut,
	// what lies under something is cut away exactly (its sky shadow), so laying from `laid` drops nothing open and lays nothing covered. A cell whose line
	// found nothing (no ground) still takes none. `list` keeps the test in both ways (GroundJoinsAt reads it); the map's way makes no `laid`
	// anyPlace (THE ONE WATER SURFACE; a number a cell, 1 where the water's field has a place in the cell, on any floor): a cell's ground here is its own floor
	// under the sky or an open neighbour's, so a cell more than one in from the sky has none, and nothing was laid in it: right for snow, which lies under the
	// sky alone. The water stands on every floor, under cover too, and its one mesh is laid from every floor. So with the cut and this list, a cell that has a
	// place lays every floor whose box meets it, ground or none. Null: as it always was
	inline void MakeSnowCellFloors(const FloodSnowModuleView &m, const FloodSnowFloorView *floors, int floorCount, SnowCellFloors *out, bool everyFloor = false,
	                               const uint8_t *anyPlace = nullptr)
	{
		const size_t cells = (size_t)m.cellsX * (size_t)m.cellsZ;
		std::vector<int> ground(cells, -1);
		std::vector<std::vector<int>> per(cells);
		std::vector<std::vector<int>> perLaid(everyFloor ? cells : 0);
		const float size = (float)m.cellSize;

		for (int cz = 0; cz < m.cellsZ; cz++)
		{
			for (int cx = 0; cx < m.cellsX; cx++)
			{
				ground[(size_t)cz * (size_t)m.cellsX + (size_t)cx] = SnowGroundFloor(m, floors, floorCount, cx, cz);
			}
		}

		for (int fi = 0; fi < floorCount; fi++)
		{
			const FloodSnowFloorView &f = floors[fi];

			if (!FloorFacesUp(f))
			{
				continue;
			}

			int x0 = f.x[0], x1 = f.x[0], z0 = f.z[0], z1 = f.z[0];

			for (int k = 1; k < f.corners; k++)
			{
				x0 = f.x[k] < x0 ? f.x[k] : x0;
				x1 = f.x[k] > x1 ? f.x[k] : x1;
				z0 = f.z[k] < z0 ? f.z[k] : z0;
				z1 = f.z[k] > z1 ? f.z[k] : z1;
			}

			int cx0 = (int)floorf(((float)x0 - kSnowGrow - (float)m.originX) / size), cx1 = (int)floorf(((float)x1 + kSnowGrow - (float)m.originX) / size);
			int cz0 = (int)floorf(((float)z0 - kSnowGrow - (float)m.originZ) / size), cz1 = (int)floorf(((float)z1 + kSnowGrow - (float)m.originZ) / size);
			cx0 = cx0 < 0 ? 0 : cx0;
			cz0 = cz0 < 0 ? 0 : cz0;
			cx1 = cx1 >= m.cellsX ? m.cellsX - 1 : cx1;
			cz1 = cz1 >= m.cellsZ ? m.cellsZ - 1 : cz1;

			for (int cz = cz0; cz <= cz1; cz++)
			{
				for (int cx = cx0; cx <= cx1; cx++)
				{
					const size_t at = (size_t)cz * (size_t)m.cellsX + (size_t)cx;
					const int own = ground[at];

					if (own < 0)
					{
						// A ROCK'S FACE (module under 0) is laid in EVERY cell its box meets, ground or none. The cells down a steep face have no ground of
						// their own: the build-up's line from the sky passes a face that steep, and under a hill's side finds nothing. With the ground's
						// test alone a tall face was laid only within a cell of its top and of its foot: a stepped wedge of snow on a bare face (seen from
						// a way off, behind a nearer rock, it was taken for a sheet standing in the air)
						// and for the water every floor is, in a cell that has a place (above)
						if (everyFloor && (f.module < 0 || (anyPlace && anyPlace[at])))
						{
							perLaid[at].push_back(fi);
						}

						continue;
					}

					const float mx = (float)m.originX + ((float)cx + 0.5f) * size;
					const float mz = (float)m.originZ + ((float)cz + 0.5f) * size;

					if (fabsf(FloorPlaneY(f, mx, mz) - FloorPlaneY(floors[own], mx, mz)) <= kSameGround)
					{
						per[at].push_back(fi);
					}

					if (everyFloor)
					{
						perLaid[at].push_back(fi);
					}
				}
			}
		}

		out->start.assign(cells + 1, 0);
		out->list.clear();

		for (size_t i = 0; i < cells; i++)
		{
			out->start[i] = (int)out->list.size();
			out->list.insert(out->list.end(), per[i].begin(), per[i].end());
		}

		out->start[cells] = (int)out->list.size();
		out->laidStart.clear();
		out->laid.clear();

		if (everyFloor)
		{
			out->laidStart.assign(cells + 1, 0);

			for (size_t i = 0; i < cells; i++)
			{
				out->laidStart[i] = (int)out->laid.size();
				out->laid.insert(out->laid.end(), perLaid[i].begin(), perLaid[i].end());
			}

			out->laidStart[cells] = (int)out->laid.size();
		}

		out->cellsX = m.cellsX;
		out->cellsZ = m.cellsZ;
		out->originX = m.originX;
		out->originZ = m.originZ;
		out->floorCount = floorCount;
		out->floorsSum = FloorsSum(floors, floorCount);
		out->made = true;
	}

	// Grows the polygon (px, pz; n corners) outward by `grow` mm: each corner moves away from the polygon's middle by that much, so every edge moves out
	// by about as much (the level's floors are convex, at most 8 corners). Its height is read from the floor's plane afterwards, so it stays in that plane.
	inline void GrowFloor(float *px, float *pz, int n, float grow)
	{
		if (n < 3)
		{
			return;
		}

		float mx = 0.0f, mz = 0.0f;

		for (int k = 0; k < n; k++)
		{
			mx += px[k];
			mz += pz[k];
		}

		mx /= (float)n;
		mz /= (float)n;

		for (int k = 0; k < n; k++)
		{
			const float dx = px[k] - mx;
			const float dz = pz[k] - mz;
			const float length = sqrtf(dx * dx + dz * dz);

			if (length > 1.0f)
			{
				px[k] += dx / length * grow;
				pz[k] += dz / length * grow;
			}
		}
	}

	// Cuts the polygon (px, pz; n corners, at most 15 out) down to the square (x0, z0)-(x0 + size, z0 + size); gives back how many corners are left
	inline int ClipToSquare(float *px, float *pz, int n, float x0, float z0, float size)
	{
		for (int side = 0; side < 4 && n >= 3; side++)
		{
			float qx[16], qz[16];
			int q = 0;

			for (int k = 0; k < n; k++)
			{
				const int j = (k + 1) % n;
				const float ak = SideDistance(side, px[k], pz[k], x0, z0, size);
				const float aj = SideDistance(side, px[j], pz[j], x0, z0, size);

				if (ak >= 0.0f && q < 15)
				{
					qx[q] = px[k];
					qz[q] = pz[k];
					q++;
				}

				if ((ak >= 0.0f) != (aj >= 0.0f) && q < 15)
				{
					const float t = ak / (ak - aj);
					qx[q] = px[k] + (px[j] - px[k]) * t;
					qz[q] = pz[k] + (pz[j] - pz[k]) * t;
					q++;
				}
			}

			n = q;
			memcpy(px, qx, sizeof(float) * (size_t)q);
			memcpy(pz, qz, sizeof(float) * (size_t)q);
		}

		return n;
	}

	// One corner of the ground under the snow: on floor f at (x, z), a little over it, with its place in the map's picture
	// HOW MUCH THE SNOW MAY STAND ON A FLOOR'S SLOPE, 0 to 1: 1 on flat ground and up to about 22 degrees, none past 45 (there it lies as a thin coat,
	// not lifted off the slope as a sheet). Read from the floor's facing: its change of y over a metre is faceX, faceZ over faceY.
	inline float FloorHold(const FloodSnowFloorView &f)
	{
		const float fy = fabsf((float)f.faceY);

		if (fy < 1.0f)
		{
			return 0.0f;
		}

		const float down = sqrtf((float)f.faceX * (float)f.faceX + (float)f.faceZ * (float)f.faceZ) / fy * 1000.0f;   // mm over a metre
		const float hold = (1000.0f - down) / 600.0f;
		return hold < 0.0f ? 0.0f : (hold > 1.0f ? 1.0f : hold);
	}

	// The hold at a PLACE, the same for every floor that touches it: each cell's own floor's hold, blended between the cells' middles. Taken per floor,
	// two floors of different slopes that meet (a flat roof and its sloped edge) lifted their snow by different heights along the line they share, and
	// the roof showed through the crack between them as a long thin dark line. A cell with no floor of its own takes `fallback` (the floor drawn there).
	inline float PlaceHold(const FloodSnowModuleView &m, const FloodSnowFloorView *floors, int floorCount, float x, float z, float fallback)
	{
		if (!m.floor || !floors || m.cellSize <= 0 || m.cellsX < 1 || m.cellsZ < 1)
		{
			return fallback;
		}

		const float tx = (x - (float)m.originX) / (float)m.cellSize - 0.5f;
		const float tz = (z - (float)m.originZ) / (float)m.cellSize - 0.5f;
		const int cx0 = (int)floorf(tx);
		const int cz0 = (int)floorf(tz);
		const float fx = tx - (float)cx0;
		const float fz = tz - (float)cz0;
		float at[2][2];

		for (int j = 0; j < 2; j++)
		{
			for (int i = 0; i < 2; i++)
			{
				int cx = cx0 + i, cz = cz0 + j;
				cx = cx < 0 ? 0 : (cx >= m.cellsX ? m.cellsX - 1 : cx);
				cz = cz < 0 ? 0 : (cz >= m.cellsZ ? m.cellsZ - 1 : cz);
				const int fi = m.floor[(size_t)cz * (size_t)m.cellsX + (size_t)cx];
				at[j][i] = (fi >= 0 && fi < floorCount && FloorFacesUp(floors[fi])) ? FloorHold(floors[fi]) : fallback;
			}
		}

		const float low = at[0][0] + (at[0][1] - at[0][0]) * fx;
		const float high = at[1][0] + (at[1][1] - at[1][0]) * fx;
		return low + (high - low) * fz;
	}

	inline FloodSnowCorner SnowGroundCorner(const FloodSnowModuleView &m, const FloodSnowFloorView *floors, int floorCount, const FloodSnowFloorView &f,
	                                        float x, float z)
	{
		const float fy = (float)f.faceY;

		FloodSnowCorner c;
		c.x = x;
		c.z = z;
		c.y = FloorPlaneY(f, x, z) - kLiftOffFloor;   // above the floor is less y; the vertex shader lifts it by the snow's depth
		c.u = FloorIsRock(f) ? FloorHold(f) : PlaceHold(m, floors, floorCount, x, z, FloorHold(f));   // how much the snow may stand here (the shaders take the world's metres from x, z); a rock's is its face's own (0 on a steep one)
		c.v = kRimFar;   // how far this corner is from where the snow ends (a rim), in mm: far unless BuildSnowGround finds a rim near it
		c.depth = (x - (float)m.originX) / ((float)m.cellsX * (float)m.cellSize);   // across the picture, 0 to 1 (a texel's middle is a cell's)
		c.extra = (z - (float)m.originZ) / ((float)m.cellsZ * (float)m.cellSize);
		c.downX = -(float)f.faceX / fy * 1000.0f;   // the floor's change of y over a metre
		c.downZ = -(float)f.faceZ / fy * 1000.0f;
		return c;
	}

	// ---- THE SHOULDER: WHERE THE SNOW ENDS IT ENDS ON THE FLOOR (added 2026-12-22 for the AvP port) ----
	//
	// Asked for in these words: "in real world snow is thinner when it meets the edge right ... the falloff should touch the mesh". So wherever the snowed ground ends, the
	// snow's thickness goes to nothing exactly at the end, the surface meeting the floor, and the last 36 cm of it are a rounded shoulder: never a lifted sheet ending
	// in the air with the floor showing under it. It is the ground's own surface, so it has no ends to close, no corners to join and nothing that can come apart.
	//
	// A RIM is a stretch of the edge of a floor (at most half a metre long) where, just outside it, there is no other floor of the ground's cells, or only ground that lies
	// lower by more than kRimDrop: a rock's top, a roof's edge, a kerb. (Ground next to one that is HIGHER is no rim: a wall or a step up has the snow lying against
	// it.) Every corner of the ground carries, in v, its distance to the nearest rim of the same ground in mm (kRimFar from a metre out, or where there is none); the
	// vertex shader lowers the snow's lift and the pixel shader its lit height by shoulder(v) (floodSnowGround.vsh, floodSnowSnow.psh: keep the two the same, and this):
	//     shoulder(v) = v >= kShoulder ? 1 : sqrt(1 - (1 - v / kShoulder)^2)      0 at the rim, a quarter circle, the full coat kShoulder in.
	// So that the lift can follow that curve, a piece of ground beside a rim is cut into bands parallel to it at kShoulderRows' distances (close together near the rim,
	// where the curve is steepest), made once with the rest of the ground.

	static const float kRimStep = 120.0f;      // mm: ground within this of a floor's plane counts as the same ground
	static const float kSeamHeight = 5.0f;     // mm: two corners at one place within this height lie on one shared edge (a seam); more is a step. 5, not 2: the level's floors keep their facing in whole numbers (a thousandth), so two floors' planes meeting at an edge differ there by 1 to 3 mm, and at 2 mm the run of 2026-12-22 left thousands of such seams open
	static const float kRimDrop = 450.0f;      // mm: ground that lies lower than the floor's by more than this just outside its edge makes that edge a rim: a step lower than this is buried by the snow, not an end of it
	static const float kRimProbe = 100.0f;     // mm: how far outside an edge the ground is looked for
	static const int kMostRimSegments = 2000000;   // rims in all, a floor's own and the cover edges together
	static const float kRimPiece = 500.0f;     // mm: an edge is judged in stretches of about this length
	static const int kMostRimPieces = 256;      // the most stretches one edge is judged in (an edge over 128 m: longer stretches)
	static const float kShoulder = 360.0f;     // mm: how far in from a rim the snow reaches its full height
	static const float kShoulderRows[9] = { 0.0f, 5.0f, 20.0f, 45.0f, 85.0f, 135.0f, 195.0f, 265.0f, 360.0f };
	static const int kMostPoly = 32;           // the most corners of a piece while it is cut into bands
	static const int kMostRimsAPiece = 4;      // the most rims a piece is cut along (the nearest; a piece in a corner of a floor meets two)

	// A stretch of rim, the way out of the floor across it (a unit vector), and the floor whose edge it is
	struct SnowRimSeg
	{
		float ax, az, bx, bz;
		float outX, outZ;
		int floor;
	};

	// For one map: every rim, and for each cell the rims that come within reach of it (kShoulder and the grow past its square)
	struct SnowRims
	{
		std::vector<SnowRimSeg> segs;
		std::vector<int> start;   // cellsX * cellsZ + 1: cell i's rims are list[start[i] .. start[i + 1])
		std::vector<int> list;
	};

	// Whether (x, z) lies inside floor f's outline (a crossing count; the outline is at most kFloodSnowMostCorners corners)
	inline bool PointInFloor(const FloodSnowFloorView &f, float x, float z)
	{
		bool inside = false;

		for (int k = 0, j = f.corners - 1; k < f.corners && f.corners <= kFloodSnowMostCorners; j = k++)
		{
			const float xk = (float)f.x[k], zk = (float)f.z[k], xj = (float)f.x[j], zj = (float)f.z[j];

			if (((zk > z) != (zj > z)) && (x < (xj - xk) * (z - zk) / (zj - zk) + xk))
			{
				inside = !inside;
			}
		}

		return inside;
	}

	// THE CELL A PLACE LIES IN, of the module's map: false for a place outside the map, and for one no cell can be made of (a float that is no number, or past an
	// int's range, has no int to be cast to: that cast is undefined in C++). The cell is tested while it is still a float, by its bits first
	inline bool CellOfPlace(const FloodSnowModuleView &m, float x, float z, int *cx, int *cz)
	{
		const float size = (float)m.cellSize;

		if (!(size > 0.0f))
		{
			return false;
		}

		const float fx = floorf((x - (float)m.originX) / size), fz = floorf((z - (float)m.originZ) / size);

		if (!IsRealNumber(fx) || !IsRealNumber(fz) || !(fx >= 0.0f) || !(fz >= 0.0f) || !(fx < (float)m.cellsX) || !(fz < (float)m.cellsZ))
		{
			return false;
		}

		*cx = (int)fx;
		*cz = (int)fz;
		return true;
	}

	// Is there ground at (x, z) that is no lower than ourY plus kRimDrop (y grows down), other than floor self? Looked for in the floors of the cell the place lies in
	inline bool GroundJoinsAt(const FloodSnowModuleView &m, const FloodSnowFloorView *floors, int floorCount, const SnowCellFloors &inCell, int self, float x, float z,
	                          float ourY)
	{
		int cx = 0, cz = 0;

		if (!CellOfPlace(m, x, z, &cx, &cz))
		{
			return false;
		}

		const size_t at = (size_t)cz * (size_t)m.cellsX + (size_t)cx;

		for (int k = inCell.start[at]; k < inCell.start[at + 1]; k++)
		{
			const int gi = inCell.list[(size_t)k];

			if (gi < 0 || gi >= floorCount || gi == self)
			{
				continue;
			}

			const FloodSnowFloorView &g = floors[gi];

			if (PointInFloor(g, x, z) && FloorPlaneY(g, x, z) <= ourY + kRimDrop)
			{
				return true;
			}
		}

		return false;
	}

	// THE HIGHEST GROUND UNDER A POINT (the one water surface's falls ask it: water_faces.h): of the floors laid in the cell the place lies in, those the place is
	// over, the highest one that lies under underY (y grows down: the least height that is more than underY). False for a place off the map or with no floor
	// under it there. It looks in the place's own cell alone: a floor is laid in every cell its box meets, so a floor under the place is in that list.
	// whichFloor (may be null): that floor's number in the list
	inline bool HighestGroundUnder(const FloodSnowModuleView &m, const FloodSnowFloorView *floors, int floorCount, const SnowCellFloors &inCell, float x, float z, float underY,
	                               float *y, int *whichFloor = nullptr)
	{
		int cx = 0, cz = 0;

		if (!y || !floors || !IsRealNumber(underY) || !CellOfPlace(m, x, z, &cx, &cz))
		{
			return false;
		}

		const size_t at = (size_t)cz * (size_t)m.cellsX + (size_t)cx;
		std::vector<int> const &toLayStart = CellFloorsToLayStart(inCell);
		std::vector<int> const &toLay = CellFloorsToLay(inCell);

		if (at + 1 >= toLayStart.size())
		{
			return false;
		}

		bool found = false;

		for (int k = toLayStart[at]; k < toLayStart[at + 1]; k++)
		{
			const int gi = (k >= 0 && (size_t)k < toLay.size()) ? toLay[(size_t)k] : -1;

			if (gi < 0 || gi >= floorCount || !FloorFacesUp(floors[gi]) || !PointInFloor(floors[gi], x, z))
			{
				continue;
			}

			const float here = FloorPlaneY(floors[gi], x, z);

			if (IsRealNumber(here) && here > underY && (!found || here < *y))
			{
				*y = here;
				found = true;

				if (whichFloor)
				{
					*whichFloor = gi;
				}
			}
		}

		return found;
	}

	// THE SEAM RULE (ours, 2026-12-23: "The rock's snow is one sheet from its top over its rim down to its foot."): a stretch of a floor's edge that lies along another
	// laid floor's edge is where two floors MEET, never where the snow ends. Its two ends and its middle each lie within kSeamAlong of an edge of another floor
	// of the cells they are in (the laid ones: a rock's face is never in `list`, GroundJoinsAt reads that), and at the same height there (within kSeamHeight, along the two
	// edges). A rock's top edge on its plateau's rim, the rock's faces on each other, any two floors sharing an edge: no rim. A step (the edges at another height)
	// is no seam: it keeps the rule it had.
	static const float kSeamAlong = 2.0f;   // mm: across, seen from above

	inline bool PointOnAnotherFloorsEdge(const FloodSnowModuleView &m, const FloodSnowFloorView *floors, int floorCount, const SnowCellFloors &inCell, int self, float x, float y, float z)
	{
		int cx = 0, cz = 0;

		if (!CellOfPlace(m, x, z, &cx, &cz))
		{
			return false;
		}

		const size_t at = (size_t)cz * (size_t)m.cellsX + (size_t)cx;
		std::vector<int> const &toLayStart = CellFloorsToLayStart(inCell);
		std::vector<int> const &toLay = CellFloorsToLay(inCell);

		for (int k = toLayStart[at]; k < toLayStart[at + 1]; k++)
		{
			const int gi = toLay[(size_t)k];

			if (gi < 0 || gi >= floorCount || gi == self)
			{
				continue;
			}

			const FloodSnowFloorView &g = floors[gi];

			for (int c = 0; c < g.corners && g.corners <= kFloodSnowMostCorners; c++)
			{
				const int d = (c + 1) % g.corners;
				const float ex = (float)(g.x[d] - g.x[c]), ez = (float)(g.z[d] - g.z[c]);
				const float length2 = ex * ex + ez * ez;

				if (length2 < 1.0f)
				{
					continue;
				}

				float t = ((x - (float)g.x[c]) * ex + (z - (float)g.z[c]) * ez) / length2;
				t = t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t);
				const float dx = x - ((float)g.x[c] + ex * t), dz = z - ((float)g.z[c] + ez * t);

				if (dx * dx + dz * dz <= kSeamAlong * kSeamAlong && fabsf((float)g.y[c] + (float)(g.y[d] - g.y[c]) * t - y) <= kSeamHeight)
				{
					return true;
				}
			}
		}

		return false;
	}

	inline bool StretchIsSeam(const FloodSnowModuleView &m, const FloodSnowFloorView *floors, int floorCount, const SnowCellFloors &inCell, int self,
	                          float ax, float ay, float az, float bx, float by, float bz)
	{
		return PointOnAnotherFloorsEdge(m, floors, floorCount, inCell, self, ax, ay, az) && PointOnAnotherFloorsEdge(m, floors, floorCount, inCell, self, bx, by, bz)
		    && PointOnAnotherFloorsEdge(m, floors, floorCount, inCell, self, 0.5f * (ax + bx), 0.5f * (ay + by), 0.5f * (az + bz));
	}

	// `extra`: more rims to take with the floors' own: the COVER EDGES of snow_area.h (where a roof or a beam over a floor cuts its snow), each a stretch with the way out of the snow
	// and the number of its floor in `floors`, so the shoulder, the bands and the distances treat them as the end of the snow, exactly as they treat a floor's end over a drop
	inline void BuildSnowRims(const FloodSnowModuleView &m, const FloodSnowFloorView *floors, int floorCount, const SnowCellFloors &inCell, SnowRims *rims,
	                          const std::vector<SnowRimSeg> *extra = nullptr)
	{
		const size_t cells = (size_t)m.cellsX * (size_t)m.cellsZ;
		const float size = (float)m.cellSize;
		std::vector<char> done((size_t)floorCount, 0);
		// every floor that is laid gets its own rims (with the cut, `laid`: a floor laid only there would otherwise end with no shoulder); where an end
		// joins other ground is still read from `list` (GroundJoinsAt, below)
		std::vector<int> const &toLayStart = CellFloorsToLayStart(inCell);
		std::vector<int> const &toLay = CellFloorsToLay(inCell);

		rims->segs.clear();

		for (size_t at = 0; at < cells; at++)
		{
			for (int k = toLayStart[at]; k < toLayStart[at + 1]; k++)
			{
				const int fi = toLay[(size_t)k];

				if (fi < 0 || fi >= floorCount || done[(size_t)fi])
				{
					continue;
				}

				done[(size_t)fi] = 1;

				const FloodSnowFloorView &f = floors[fi];
				float mx = 0.0f, mz = 0.0f;

				for (int c = 0; c < f.corners; c++)
				{
					mx += (float)f.x[c];
					mz += (float)f.z[c];
				}

				mx /= (float)f.corners;
				mz /= (float)f.corners;

				// which side of its edges the floor lies, from the outline's winding (twice its signed area seen from above): positive, the floor is on the left of each edge
				// (x right, z up the page). That holds for a concave quad too, where the middle's side is wrong at the notch. With no area (a sliver, a line) the middle decides.
				double windingArea = 0.0;

				for (int c = 0; c < f.corners; c++)
				{
					const int d = (c + 1) % f.corners;
					windingArea += (double)f.x[c] * (double)f.z[d] - (double)f.x[d] * (double)f.z[c];
				}

				for (int c = 0; c < f.corners; c++)
				{
					const int d = (c + 1) % f.corners;
					const float ax = (float)f.x[c], az = (float)f.z[c], bx = (float)f.x[d], bz = (float)f.z[d];
					const float ex = bx - ax, ez = bz - az;
					const float length = sqrtf(ex * ex + ez * ez);

					if (length < 10.0f)
					{
						continue;
					}

					// the way out of the floor across this edge: the edge's normal on the side away from the floor (by the outline's winding, else away from its middle)
					float ox = -ez / length, oz = ex / length;   // the left normal

					if (windingArea > 1.0 || windingArea < -1.0)
					{
						if (windingArea > 0.0)
						{
							ox = -ox;   // the floor is on the left, so out is the right normal
							oz = -oz;
						}
					}
					else if (ox * (ax - mx) + oz * (az - mz) < 0.0f)
					{
						ox = -ox;
						oz = -oz;
					}

					// at most kMostRimPieces stretches an edge (a hostile level's huge polygon would make millions)
					const float stretches = length / kRimPiece + 1.0f;
					const int pieces = stretches < (float)kMostRimPieces ? (int)stretches : kMostRimPieces;

					for (int p = 0; p < pieces; p++)
					{
						const float t0 = (float)p / (float)pieces, t1 = (float)(p + 1) / (float)pieces;
						const float tm = (t0 + t1) * 0.5f;
						const float px = ax + ex * tm + ox * kRimProbe, pz = az + ez * tm + oz * kRimProbe;

						const float ay = (float)f.y[c] + (float)(f.y[d] - f.y[c]) * t0, by = (float)f.y[c] + (float)(f.y[d] - f.y[c]) * t1;

						if (!GroundJoinsAt(m, floors, floorCount, inCell, fi, px, pz, FloorPlaneY(f, ax + ex * tm, az + ez * tm))
						    && !StretchIsSeam(m, floors, floorCount, inCell, fi, ax + ex * t0, ay, az + ez * t0, ax + ex * t1, by, az + ez * t1))
						{
							SnowRimSeg seg = { ax + ex * t0, az + ez * t0, ax + ex * t1, az + ez * t1, ox, oz, fi };
							rims->segs.push_back(seg);
						}
					}
				}
			}
		}

		if (extra)
		{
			for (SnowRimSeg const &g : *extra)
			{
				if (g.floor >= 0 && g.floor < floorCount && (int)rims->segs.size() < kMostRimSegments)
				{
					rims->segs.push_back(g);
				}
			}
		}

		// for each cell, the rims that can reach into its grown square: each rim is put in the cells its box (grown by the reach) covers
		const float reach = kShoulder + kSnowGrow;
		std::vector<std::vector<int>> perCell(cells);

		for (size_t i = 0; i < rims->segs.size(); i++)
		{
			const SnowRimSeg &g = rims->segs[i];
			const float lowX = (g.ax < g.bx ? g.ax : g.bx) - reach, highX = (g.ax < g.bx ? g.bx : g.ax) + reach;
			const float lowZ = (g.az < g.bz ? g.az : g.bz) - reach, highZ = (g.az < g.bz ? g.bz : g.az) + reach;
			int cx0 = (int)floorf((lowX - (float)m.originX) / size), cx1 = (int)floorf((highX - (float)m.originX) / size);
			int cz0 = (int)floorf((lowZ - (float)m.originZ) / size), cz1 = (int)floorf((highZ - (float)m.originZ) / size);

			cx0 = cx0 < 0 ? 0 : cx0;
			cz0 = cz0 < 0 ? 0 : cz0;
			cx1 = cx1 >= m.cellsX ? m.cellsX - 1 : cx1;
			cz1 = cz1 >= m.cellsZ ? m.cellsZ - 1 : cz1;

			for (int cz = cz0; cz <= cz1; cz++)
			{
				for (int cx = cx0; cx <= cx1; cx++)
				{
					perCell[(size_t)cz * (size_t)m.cellsX + (size_t)cx].push_back((int)i);
				}
			}
		}

		rims->start.assign(cells + 1, 0);
		rims->list.clear();

		for (size_t at = 0; at < cells; at++)
		{
			rims->start[at] = (int)rims->list.size();
			rims->list.insert(rims->list.end(), perCell[at].begin(), perCell[at].end());
		}

		rims->start[cells] = (int)rims->list.size();
	}

	// The distance from (x, z) to the segment (ax, az)-(bx, bz), mm
	inline float DistanceToSegment(float x, float z, float ax, float az, float bx, float bz)
	{
		const float dx = bx - ax, dz = bz - az;
		const float length2 = dx * dx + dz * dz;
		float t = length2 > 0.0f ? ((x - ax) * dx + (z - az) * dz) / length2 : 0.0f;

		t = t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t);

		const float ex = x - (ax + dx * t), ez = z - (az + dz * t);
		return sqrtf(ex * ex + ez * ez);
	}

	// Whether rim g is the edge of ground that is the same as floor f's at (x, z): its floor's plane there is within kRimStep of f's
	inline bool RimIsOfThisGround(const FloodSnowFloorView *floors, const SnowRimSeg &g, const FloodSnowFloorView &f, float x, float z)
	{
		return g.floor == (int)(&f - floors) || fabsf(FloorPlaneY(floors[g.floor], x, z) - FloorPlaneY(f, x, z)) <= kRimStep;
	}

	// How far (x, z) is from the nearest rim of the same ground as floor f, for a corner of a piece in cell at: kRimFar if none is near
	inline float RimDistance(const SnowRims &rims, const FloodSnowFloorView *floors, const FloodSnowFloorView &f, size_t at, float x, float z)
	{
		float best = kRimFar;

		for (int k = rims.start[at]; k < rims.start[at + 1]; k++)
		{
			const SnowRimSeg &g = rims.segs[(size_t)rims.list[(size_t)k]];

			if (RimIsOfThisGround(floors, g, f, x, z))
			{
				// a corner of the 5 cm the pieces are grown past a rim lies OUTSIDE it: there the snow is nothing (distance 0), whatever its distance to the line.
				// Only within that grow of the line (kSnowGrow): a corner farther out across it is on other ground (the far side of a gap, a beam's shadow or an
				// opening, the same height within kRimStep, or a concave floor's other arm) and takes its true distance. Without that limit every such corner
				// within the rim's reach of its 1 m cell read 0: its snow went see-through and flat to the floor in a band stepped by the cells (fixed 2026-12-22)
				const float ex = g.bx - g.ax, ez = g.bz - g.az;
				const float length2 = ex * ex + ez * ez;
				const float along = length2 > 0.0f ? ((x - g.ax) * ex + (z - g.az) * ez) / length2 : 0.0f;
				const float beyond = (x - g.ax) * g.outX + (z - g.az) * g.outZ;   // how far past the line (the way out is a unit length)
				const bool outside = along >= 0.0f && along <= 1.0f && beyond > 0.0f && beyond <= kSnowGrow + 1.0f;
				const float d = outside ? 0.0f : DistanceToSegment(x, z, g.ax, g.az, g.bx, g.bz);

				best = d < best ? d : best;
			}
		}

		return best;
	}

	// THE GROW, EDGE BY EDGE (the exact cut's way; the map's ground keeps GrowFloor's, radial). A floor's polygon is grown kSnowGrow outward so that a crack between two floors, or between
	// two pieces of one floor, is covered. Radially, a piece poked that far past its COVER EDGES and its RIMS too, into the shadow or out over the drop, where the snow must end exactly. So
	// here each edge is judged: an edge that lies on a rim or a cover edge of the same ground (three places along it, within 2 mm) stays exactly where it is; any other edge is a seam
	// (same-ground snow lies across it) and is pushed out along its own outward normal; each corner is where its two shifted edges meet (held to four times the grow, for a sharp one).
	// The polygon's outline may turn either way. cell: the cell the polygon is in (whose rims are looked at).
	inline void GrowPerEdge(float *px, float *pz, int n, float grow, const SnowRims &rims, const FloodSnowFloorView *floors, const FloodSnowFloorView &f, size_t cell)
	{
		if (n < 3 || n > 16)
		{
			return;
		}

		float area = 0.0f;

		for (int k = 0, j = n - 1; k < n; j = k++)
		{
			area += px[j] * pz[k] - px[k] * pz[j];
		}

		const float turn = area >= 0.0f ? 1.0f : -1.0f;   // the interior is on the left of an edge when the turn is positive
		float nx[16], nz[16], offset[16];

		for (int k = 0; k < n; k++)
		{
			const int j = (k + 1) % n;
			const float ex = px[j] - px[k], ez = pz[j] - pz[k];
			const float length = sqrtf(ex * ex + ez * ez);

			nx[k] = length > 0.0f ? ez / length * turn : 0.0f;    // outward: to the right of a positive turn
			nz[k] = length > 0.0f ? -ex / length * turn : 0.0f;
			offset[k] = grow;

			if (length > 0.0f && cell + 1 < rims.start.size())
			{
				int onRim = 0;

				for (int sample = 1; sample <= 3; sample++)
				{
					const float t = 0.25f * (float)sample;
					const float x = px[k] + ex * t, z = pz[k] + ez * t;

					for (int r = rims.start[cell]; r < rims.start[cell + 1]; r++)
					{
						const SnowRimSeg &g = rims.segs[(size_t)rims.list[(size_t)r]];

						if (RimIsOfThisGround(floors, g, f, x, z) && DistanceToSegment(x, z, g.ax, g.az, g.bx, g.bz) < 2.0f)
						{
							onRim++;
							break;
						}
					}
				}

				if (onRim >= 2)
				{
					offset[k] = 0.0f;   // a rim or a cover edge: it stays where it is
				}
			}
		}

		float qx[16], qz[16];

		for (int k = 0; k < n; k++)
		{
			const int p = (k + n - 1) % n;   // the edge before the corner (p to k) and the one after it (k to the next)
			const float det = nx[p] * nz[k] - nz[p] * nx[k];
			float dx, dz;

			if (fabsf(det) > 0.05f)
			{
				// n_p . d = offset_p and n_k . d = offset_k, for the corner's move d
				dx = (offset[p] * nz[k] - offset[k] * nz[p]) / det;
				dz = (nx[p] * offset[k] - nx[k] * offset[p]) / det;
			}
			else
			{
				dx = nx[k] * offset[k];   // two edges in line: the one after it decides
				dz = nz[k] * offset[k];
			}

			const float move = sqrtf(dx * dx + dz * dz);

			if (move > 4.0f * grow)
			{
				dx *= 4.0f * grow / move;
				dz *= 4.0f * grow / move;
			}

			qx[k] = px[k] + dx;
			qz[k] = pz[k] + dz;
		}

		for (int k = 0; k < n; k++)
		{
			px[k] = qx[k];
			pz[k] = qz[k];
		}
	}

	// A piece of ground while it is cut into bands
	struct SnowPoly
	{
		float x[kMostPoly], z[kMostPoly];
		int n;
	};

	// A WALL'S FOOT along a floor's outline (snow_area.h FindWallFeet): a stretch of the floor's end with a wall standing on it, whole (not cut to cells), split where the standing polygon starts
	// or ends along it (so a doorway is not a wall foot); height is the wall's height over the floor's plane there, in mm: the lowest point of the polygon's top above it along the stretch
	struct SnowWallFoot
	{
		float ax, az, bx, bz;
		int floor;
		float height;
	};

	// THE SNOWED AREA CUT EXACTLY (snow_area.h): for each floor, either nothing (cut 0: its outline is used, as it is without this) or the convex pieces left of it when every polygon
	// above it has cut its shadow out, and the cover edges those cuts made (as rims: the way out of the snow, the floor's number). Pieces are at most 15 corners.
	struct SnowCutArea
	{
		std::vector<SnowPoly> pieces;
		std::vector<int> start;           // floors + 1: floor i's pieces are pieces[start[i] .. start[i + 1])
		std::vector<unsigned char> cut;   // per floor: 1 when its pieces replace its outline
		std::vector<SnowRimSeg> edges;    // the cover edges
		std::vector<SnowWallFoot> walls;  // the wall feet along the floors' outlines (FindWallFeet), found with the cut and before the ground is built
		// THE COVERED PART, kept only when the cut is asked for it (snow_area.h Build, for water under cover; empty otherwise, and snow never asks): for each floor the
		// convex pieces of it that lie UNDER what covers it, the very pieces the cut takes out of the open ones. Together with the open pieces they are the floor
		std::vector<SnowPoly> covered;
		std::vector<int> coveredStart;    // floors + 1 when kept: floor i's covered pieces are covered[coveredStart[i] .. coveredStart[i + 1])
	};

	// THE EXACT WAY: the cut has an answer for every one of the floorCount floors. BuildSnowGround then lays from the cut's pieces, and its caller has
	// MakeSnowCellFloors make the second list (`laid`) for it. One test for both, so the two can never disagree
	inline bool CutIsExact(const SnowCutArea *cut, int floorCount)
	{
		return cut != nullptr && floorCount >= 0 && cut->cut.size() == (size_t)floorCount && cut->start.size() == (size_t)floorCount + 1;
	}

	// THE FLOORS MADE TO AGREE ON THEIR SHARED EDGES (the one water surface, 2026-12-24). Two floors that meet along a line each hold that line as an edge of
	// their own, and the two edges are seldom the same stretch: one floor's corner lies in the middle of the other's edge (a long floor beside two short
	// ones), and since a level's corners are whole millimetres, that corner lies up to 0.7 mm OFF the edge it was drawn on. Each floor is then cut by the
	// cells' and the fine cut's lines along its OWN edge, and where the shared line runs slanted to those lines the two floors' cut points fall 1 to 8 mm
	// apart ALONG it. The passes that close the mesh afterwards take a corner within 0.5 or 1 mm; the ones in between stayed open: edges inside the water
	// that two triangles lying against each other did not share, each a slit (every corner of the water is lifted by its own numbers). Measured on 300 small
	// levels of floors split at random: 333 such edges, 49.5 m; widening the passes left 97, repeating them made 682.
	// So the floors agree ONCE, here, before anything is cut: every corner of a floor that lies on another floor's edge seen from above (within
	// kOnOutline, and more than that from the edge's two ends) is made a corner of that edge too, at its own place. Seen from above, at ANY height: a step's
	// two edges must have their corners at the same places as much as a seam's two. After it, two floors that share a stretch hold the very same two ends
	// for it, the lines cut both at the same points, and the closing passes find corners that already agree.
	// WHAT IS MADE: for every floor of `area` not yet cut (cut 0: laid from its outline), its outline with those corners in it, as the cut's pieces: one
	// piece, or, past kConformMostCorners, split along a line between two of its corners into parts of area (never along one of its own edges). A floor
	// already cut (a ceiling's back: cut 1 with no piece) is left as it is, and its corners are given to no one.
	// THE CAPS (Tao 3: the floors come from a level's file): an edge takes at most kConformMostOnAnEdge corners; only the squares of a metre the edge
	// PASSES are asked (a long slanted edge passes few), and one that passes more than kConformMostBuckets is left as it was; the whole level has
	// kConformMostTests corners to ask and kConformMostGiven to give, past which every edge still to come is left as it was (a level that stacks its
	// floors in one square cannot stall the start, nor fill the memory with pieces). All counted. A floor's split into parts is told from running sums of
	// its ring, so it walks the ring a few times a split and never once for every corner of it. Nothing is done at all for an area that already holds pieces
	static const float kOnOutline = 0.75f;          // mm, seen from above: a corner this near another floor's edge lies on it (a whole-millimetre corner is at most 0.71 off)
	static const int kConformMostCorners = 11;      // a piece's most corners: the cell's square adds up to four, and ClipToSquare holds sixteen
	static const int kConformMostOnAnEdge = 256;
	static const int kConformMostBuckets = 4096;
	static const long long kConformMostTests = 1LL << 26;   // corners asked of edges, for the whole level
	static const long long kConformMostGiven = 1LL << 20;   // corners given to edges, for the whole level

	struct ConformStats
	{
		long long floors = 0;            // floors made to agree
		long long given = 0;             // corners given to another floor's edge
		long long pieces = 0;            // pieces made
		long long edgesPastTheMost = 0;  // edges left as they were for a cap
		long long tests = 0;             // corners asked of edges
		long long splitSteps = 0;        // corners walked to split the floors of more than kConformMostCorners corners into parts
	};

	// (mostTests, mostGiven: the level's two budgets; the game gives none and has the most, a test gives small ones to reach them)
	inline void ConformFloors(const FloodSnowFloorView *floors, int floorCount, SnowCutArea *area, ConformStats *stats = nullptr, long long mostTests = kConformMostTests,
	                          long long mostGiven = kConformMostGiven)
	{
		if (!floors || !area || floorCount < 1 || floorCount > kFloodSnowMostFloors || !CutIsExact(area, floorCount) || !area->pieces.empty())
		{
			return;
		}

		const double kBucket = 1000.0;   // mm
		auto const keyOf = [](long long bx, long long bz) -> uint64_t { return ((uint64_t)(uint32_t)(int32_t)bx << 32) | (uint64_t)(uint32_t)(int32_t)bz; };
		auto const taken = [&](int fi) { return area->cut[(size_t)fi] == 0 && FloorFacesUp(floors[fi]); };
		std::unordered_map<uint64_t, std::vector<std::pair<int, int> > > corners;   // every agreeing floor's corners (x, z), by the square of a metre they lie in

		for (int fi = 0; fi < floorCount; fi++)
		{
			for (int c = 0; taken(fi) && c < floors[fi].corners; c++)
			{
				corners[keyOf((long long)floor((double)floors[fi].x[c] / kBucket), (long long)floor((double)floors[fi].z[c] / kBucket))].push_back({ floors[fi].x[c], floors[fi].z[c] });
			}
		}

		struct Point
		{
			double x, z;
		};

		std::vector<SnowPoly> pieces;
		std::vector<Point> ring;
		std::vector<std::pair<double, Point> > onEdge;
		std::vector<uint64_t> squares;   // the squares of a metre an edge passes
		std::vector<double> sums;        // a ring's running sums, for its split
		long long testsLeft = mostTests < kConformMostTests ? mostTests : kConformMostTests, givenLeft = mostGiven < kConformMostGiven ? mostGiven : kConformMostGiven;

		for (int fi = 0; fi < floorCount; fi++)
		{
			area->start[(size_t)fi] = (int)pieces.size();

			if (!taken(fi))
			{
				continue;
			}

			FloodSnowFloorView const &f = floors[fi];

			ring.clear();

			for (int c = 0; c < f.corners; c++)
			{
				int const d = (c + 1) % f.corners;
				double const ax = (double)f.x[c], az = (double)f.z[c], ex = (double)f.x[d] - ax, ez = (double)f.z[d] - az, length = sqrt(ex * ex + ez * ez);

				ring.push_back({ ax, az });

				if (!(length > 2.0 * (double)kOnOutline))
				{
					continue;
				}

				// THE SQUARES THE EDGE PASSES, a column of squares along x at a time: the stretch of the edge inside the column (grown a millimetre each
				// way, so a corner 0.75 mm off the edge is in a square that is asked), and the squares along z that stretch reaches
				long long const bx0 = (long long)floor((fmin(ax, ax + ex) - 1.0) / kBucket), bx1 = (long long)floor((fmax(ax, ax + ex) + 1.0) / kBucket);
				bool pastTheMost = testsLeft <= 0 || givenLeft <= 0 || bx1 - bx0 + 1 > (long long)kConformMostBuckets;

				squares.clear();

				for (long long bx = bx0; !pastTheMost && bx <= bx1; bx++)
				{
					double from = 0.0, to = 1.0;   // how far along the edge, 0 at its start to 1 at its end

					if (fabs(ex) > 1.0e-9)
					{
						double const one = ((double)bx * kBucket - 1.0 - ax) / ex, other = ((double)(bx + 1) * kBucket + 1.0 - ax) / ex;

						from = fmax(0.0, fmin(one, other));
						to = fmin(1.0, fmax(one, other));

						if (from > to)
						{
							continue;
						}
					}

					double const zFrom = az + from * ez, zTo = az + to * ez;
					long long const bz0 = (long long)floor((fmin(zFrom, zTo) - 1.0) / kBucket), bz1 = (long long)floor((fmax(zFrom, zTo) + 1.0) / kBucket);

					if ((long long)squares.size() + (bz1 - bz0 + 1) > (long long)kConformMostBuckets)
					{
						pastTheMost = true;
						break;
					}

					for (long long bz = bz0; bz <= bz1; bz++)
					{
						squares.push_back(keyOf(bx, bz));
					}
				}

				if (pastTheMost)
				{
					if (stats)
					{
						stats->edgesPastTheMost++;
					}

					continue;
				}

				onEdge.clear();

				for (uint64_t const square : squares)
				{
					auto const list = corners.find(square);

					if (list == corners.end())
					{
						continue;
					}

					testsLeft -= (long long)list->second.size();

					if (stats)
					{
						stats->tests += (long long)list->second.size();
					}

					for (std::pair<int, int> const &q : list->second)
					{
						double const px = (double)q.first - ax, pz = (double)q.second - az, along = (px * ex + pz * ez) / length, off = fabs(px * ez - pz * ex) / length;

						if (off <= (double)kOnOutline && along > (double)kOnOutline && along < length - (double)kOnOutline)
						{
							onEdge.push_back({ along, { (double)q.first, (double)q.second } });
						}
					}
				}

				std::sort(onEdge.begin(), onEdge.end(), [](std::pair<double, Point> const &l, std::pair<double, Point> const &r)
				{
					return l.first != r.first ? l.first < r.first : (l.second.x != r.second.x ? l.second.x < r.second.x : l.second.z < r.second.z);
				});

				int givenHere = 0;

				for (size_t k = 0; k < onEdge.size(); k++)
				{
					if (k > 0 && onEdge[k].second.x == onEdge[k - 1].second.x && onEdge[k].second.z == onEdge[k - 1].second.z)
					{
						continue;   // (one place, a corner of several floors)
					}

					if (givenHere >= kConformMostOnAnEdge || givenLeft <= 0)
					{
						if (stats)
						{
							stats->edgesPastTheMost++;
						}

						break;
					}

					ring.push_back(onEdge[k].second);
					givenHere++;
					givenLeft--;

					if (stats)
					{
						stats->given++;
					}
				}
			}

			// the outline as pieces: whole, or split in two along the line between two of its corners that leaves the larger smaller part, again and again.
			// A part's area is one subtraction of the ring's running sums (sums[k]: the cross products of the ring's sides before corner k, added up) and
			// the closing line's own
			std::vector<std::vector<Point> > parts(1, ring);

			while (!parts.empty())
			{
				std::vector<Point> const part = parts.back();
				size_t const n = part.size();

				parts.pop_back();

				if (n < 3)
				{
					continue;
				}

				if (n <= (size_t)kConformMostCorners)
				{
					SnowPoly piece = {};

					piece.n = (int)n;

					for (size_t k = 0; k < n; k++)
					{
						piece.x[k] = (float)part[k].x;
						piece.z[k] = (float)part[k].z;
					}

					pieces.push_back(piece);

					if (stats)
					{
						stats->pieces++;
					}

					continue;
				}

				sums.assign(n + 1, 0.0);

				for (size_t k = 0; k < n; k++)
				{
					size_t const next = (k + 1) % n;

					sums[k + 1] = sums[k] + part[k].x * part[next].z - part[next].x * part[k].z;
				}

				// twice the area of the corners from `from` round to `to`, closed by the line back
				auto const twiceArea = [&](size_t from, size_t to)
				{
					double const along = from <= to ? sums[to] - sums[from] : sums[n] - sums[from] + sums[to];
					double const twice = along + part[to].x * part[from].z - part[from].x * part[to].z;

					return twice < 0.0 ? -twice : twice;
				};

				if (stats)
				{
					stats->splitSteps += 3 * (long long)n;   // (the sums, the search, and the two parts copied below: each a walk of the ring)
				}

				size_t bestFrom = 0, bestTo = n / 2;
				double best = -1.0;

				for (size_t from = 0; from < n; from++)
				{
					size_t const to = (from + n / 2) % n;
					double const one = twiceArea(from, to), other = twiceArea(to, from), least = one < other ? one : other;

					if (least > best)
					{
						best = least;
						bestFrom = from;
						bestTo = to;
					}
				}

				std::vector<Point> one, other;

				for (size_t k = bestFrom;; k = (k + 1) % n)
				{
					one.push_back(part[k]);

					if (k == bestTo)
					{
						break;
					}
				}

				for (size_t k = bestTo;; k = (k + 1) % n)
				{
					other.push_back(part[k]);

					if (k == bestFrom)
					{
						break;
					}
				}

				parts.push_back(one);
				parts.push_back(other);
			}

			area->cut[(size_t)fi] = 1;

			if (stats)
			{
				stats->floors++;
			}
		}

		area->start[(size_t)floorCount] = (int)pieces.size();
		area->pieces.swap(pieces);
	}

	// A PIECE'S TRIANGLES WITH NO FLAT ONE (the one water surface). A piece of a floor that agrees with its neighbours has corners in the MIDDLE of its
	// sides (the neighbours' corners, ConformFloors), and two of its corners can lie a millimetre apart (a cut's point beside a cell's corner). A fan from
	// its first corner then makes FLAT triangles: one with a corner lying on its own far edge. The closing pass (CloseTJoins) gives that corner to the
	// triangle on the edge's other side, which is made again through it, and the flat triangle's long edge is left with no other triangle: an open edge
	// inside the water. So the piece's corners are cut off one at a time, never as a flat triangle: a triangle is FLAT when one of its corners lies within
	// kFlatCorner of its far edge and more than 1 mm from that edge's two ends (the closing pass's own measure of "on the edge", with room). The order is
	// tried starting from each corner in turn, and the first that makes no flat triangle is taken (else the one with the fewest: counted by the caller's
	// open edges, never hidden). x, z: the corners' places, going round; ids: their numbers in the mesh. Corners on one line make no triangle
	static const float kFlatCorner = 1.0f;   // mm

	inline void TrianglesWithNoFlatOne(const float *x, const float *z, const uint32_t *ids, int n, std::vector<uint32_t> *indices)
	{
		// (a piece has kMostPoly corners at most: the lists below are that long, and none is made for each of a level's half million pieces)
		int whole[kMostPoly];
		size_t wholeCount = 0;

		for (int c = 0; c < n && c < kMostPoly; c++)
		{
			if (wholeCount == 0 || (ids[whole[wholeCount - 1]] != ids[c] && !(c == n - 1 && ids[whole[0]] == ids[c])))
			{
				whole[wholeCount++] = c;   // (two corners the weld made one are one corner of the ring)
			}
		}

		if (wholeCount < 3)
		{
			return;
		}

		// p lies on the edge from a to b, by the closing pass's measure with room
		auto const onEdge = [&](int p, int a, int b)
		{
			double const ex = (double)x[b] - (double)x[a], ez = (double)z[b] - (double)z[a], length = sqrt(ex * ex + ez * ez);

			if (!(length > 2.0))
			{
				return false;
			}

			double const px = (double)x[p] - (double)x[a], pz = (double)z[p] - (double)z[a], along = (px * ex + pz * ez) / length, off = fabs(px * ez - pz * ex) / length;

			return along > 1.0 && along < length - 1.0 && off <= (double)kFlatCorner;
		};
		auto const flat = [&](int a, int b, int c) { return onEdge(a, b, c) || onEdge(b, c, a) || onEdge(c, a, b); };
		// twice the triangle's area, signed
		auto const turn = [&](int a, int b, int c)
		{
			return ((double)x[b] - (double)x[a]) * ((double)z[c] - (double)z[a]) - ((double)z[b] - (double)z[a]) * ((double)x[c] - (double)x[a]);
		};

		// THE WAY THE PIECE GOES ROUND, by its whole area: a corner is cut off only where the ring turns that same way. (A neighbour's corner can lie a
		// hair INSIDE a side, a dent: cut off there, the triangle would lie the other way up, over its neighbours.)
		double around = 0.0;

		for (size_t k = 1; k + 1 < wholeCount; k++)
		{
			around += turn(whole[0], whole[k], whole[k + 1]);
		}

		if (around == 0.0)
		{
			return;   // no area
		}

		uint32_t best[3 * kMostPoly], made[3 * kMostPoly];
		size_t bestCount = 0;
		int bestFlat = -1;

		for (size_t start = 0; start < wholeCount && bestFlat != 0; start++)
		{
			int ring[kMostPoly];
			size_t count = wholeCount, madeCount = 0;
			int flats = 0;

			memcpy(ring, whole, sizeof(int) * wholeCount);

			while (count >= 3)
			{
				size_t pick = count, forced = count;

				for (size_t k = 0; k < count && pick == count; k++)
				{
					size_t const at = (start + k) % count;
					int const before = ring[(at + count - 1) % count], here = ring[at], after = ring[(at + 1) % count];

					if (!(turn(before, here, after) * around > 0.0))
					{
						continue;   // (on the line through its neighbours, or a dent: no triangle is cut off here)
					}

					forced = forced == count ? at : forced;

					if (!flat(before, here, after))
					{
						pick = at;
					}
				}

				flats += (pick == count && forced != count) ? 1 : 0;
				pick = pick == count ? forced : pick;

				if (pick == count)
				{
					break;   // every corner left lies on one line, or in a dent: no area to cut off
				}

				made[madeCount++] = ids[ring[(pick + count - 1) % count]];
				made[madeCount++] = ids[ring[pick]];
				made[madeCount++] = ids[ring[(pick + 1) % count]];
				memmove(ring + pick, ring + pick + 1, sizeof(int) * (count - pick - 1));
				count--;
			}

			if (bestFlat < 0 || flats < bestFlat)
			{
				bestFlat = flats;
				bestCount = madeCount;
				memcpy(best, made, sizeof(uint32_t) * madeCount);
			}
		}

		indices->insert(indices->end(), best, best + bestCount);
	}

	// Cuts a convex piece along the line nx * x + nz * z = level (nx, nz a unit vector). *below gets the part at or under the level, *above the part at or over it; a part
	// with fewer than 3 corners is left with n of 0. Gives back false when the line does not cross the piece (nothing is cut)
	inline bool CutPoly(const SnowPoly &p, float nx, float nz, float level, SnowPoly *below, SnowPoly *above)
	{
		float lowest = 1e30f, highest = -1e30f;

		for (int k = 0; k < p.n; k++)
		{
			const float c = nx * p.x[k] + nz * p.z[k];
			lowest = c < lowest ? c : lowest;
			highest = c > highest ? c : highest;
		}

		if (!(lowest < level - 0.01f && highest > level + 0.01f))
		{
			return false;
		}

		below->n = 0;
		above->n = 0;

		for (int k = 0; k < p.n; k++)
		{
			const int j = (k + 1) % p.n;
			const float ck = nx * p.x[k] + nz * p.z[k] - level;
			const float cj = nx * p.x[j] + nz * p.z[j] - level;

			if (ck <= 0.0f && below->n < kMostPoly)
			{
				below->x[below->n] = p.x[k];
				below->z[below->n] = p.z[k];
				below->n++;
			}

			if (ck >= 0.0f && above->n < kMostPoly)
			{
				above->x[above->n] = p.x[k];
				above->z[above->n] = p.z[k];
				above->n++;
			}

			if ((ck < 0.0f && cj > 0.0f) || (ck > 0.0f && cj < 0.0f))
			{
				const float t = ck / (ck - cj);
				const float ix = p.x[k] + (p.x[j] - p.x[k]) * t;
				const float iz = p.z[k] + (p.z[j] - p.z[k]) * t;

				if (below->n < kMostPoly)
				{
					below->x[below->n] = ix;
					below->z[below->n] = iz;
					below->n++;
				}

				if (above->n < kMostPoly)
				{
					above->x[above->n] = ix;
					above->z[above->n] = iz;
					above->n++;
				}
			}
		}

		below->n = below->n < 3 ? 0 : below->n;
		above->n = above->n < 3 ? 0 : above->n;
		return true;
	}

	// ---- THE FINE CUT: ONE PROOF OF THE ONE-MESH IDEA (added 2026-12-22 for the AvP port) ----
	//
	// The idea, asked for on 2026-12-22 in these words: the snow "should be really just soft bevel/extrude of the underlying polygons with a tesselation to make fluffy snow all over". As a proof,
	// over the whole map (since 2026-12-22: first in a box round the bunker, then everywhere) the ground's pieces are cut finer inside their own edges, into pieces of at most kFineCell on a side along the world's
	// grid lines, so the vertex shader lifts the surface at every 25 cm instead of every metre: the lift's jumps (a coverage that ends, a drift against a pillar) then fall on
	// 25 cm pieces, not 1 m triangles, and the shoulder rounds the ends. Every corner of a cut piece is marked (kFineFlag added to its v) so the shaders lift it by the 25 cm
	// open mask (coverage) as well as the depth. Outside such a cut, a corner lifted by the 1 m open map (the picture's green) tilted the snow in 1 m triangles
// where the sky closes (teeth over and under a beam). The cut is made once with the rest of the ground, only in the cells where the open sky changes
// (needsFineCut in BuildSnowGround; the log says how many corners it made), and its caps are these (a hostile
	// level must not make a mesh without end): at most kMostFinePieces pieces from one piece of ground, and the cut stops when the ground reaches kMostFineVertices
	// corners or kMostFineIndices indices; past kMostGroundVertices / kMostGroundIndices no more ground is made at all. What is refused is counted.
	//
	// THE GROUND IS INDEXED (a SnowMesh): each corner is kept once and the triangles name their corners by number, so the many pieces that meet at one point of the
	// 25 cm grid share one corner instead of carrying a copy each. Corners are WELDED only within one floor in one cell, where they lie on the same plane and are
	// measured from the same floor's rims, so two corners there at the same x and z (to a quarter of a millimetre) are the same corner in every value; corners of
	// two floors are never welded (two floors at the same x, z are two layers: a lid over ground). The cells' pieces overlap by kSnowGrow, so cells share none.

	static const bool kFineCut = true;                  // the proof is on
	static const float kFineCell = 250.0f;              // mm: the cut's pieces
	static const float kFineFlag = 4096.0f;             // added to v of a cut piece's corners (the shaders take it away again: v is under 1000 otherwise)
	static const int kMostFinePieces = 1024;            // the most pieces one piece of ground may be cut into
	static const int kMostLayerCorners = 4000000;       // the most corners one unindexed layer's buffer on the card takes (flood_snow_draw.cpp Fill refuses a layer past it)
	static const int kMostGroundVertices = 2000000;     // the most corners the indexed ground may have (80 MB): no more ground is made past it
	static const int kMostGroundIndices = 6000000;      // the most indices (2 million triangles, 24 MB)
	static const int kMostFineVertices = 1500000;       // the cut stops here, a quarter under the caps above, so the pieces left uncut past it still fit
	static const int kMostFineIndices = 4500000;

	// THE CUT'S GRID FOR A TEST (-dev -rendersnowcutsize=<mm>, snow_cover.h): the cut's pieces are kFineCell (250 mm) by default, and a test may ask for a finer grid (62 mm at the least) or a
	// coarser (500 at the most). A finer grid makes more of everything, so the caps are scaled by the same square (250 / the size), and held under a HARD CEILING that no size passes: a hostile
	// or mistaken size makes a mesh with an end (a 32-bit game's memory is finite). The caps are read through Grid(), never the constants, so the default (250) is exactly what it was.
	static const float kFineCellLeast = 62.0f;               // mm: the finest grid a test may ask for
	static const float kFineCellMost = 500.0f;               // mm: the coarsest
	static const int kCeilingGroundVertices = 6000000;       // the hard ceiling of the indexed ground's corners, whatever the size (240 MB of corners)
	static const int kCeilingGroundIndices = 18000000;       // and of its indices
	static const int kCeilingFinePieces = 32768;             // and of the pieces one piece of ground may be cut into

	struct SnowGrid
	{
		float cell = kFineCell;                      // mm: the cut's pieces
		int fineVertices = kMostFineVertices;        // the cut stops at these (a quarter under the ground's own)
		int fineIndices = kMostFineIndices;
		int groundVertices = kMostGroundVertices;    // no more ground is made past these
		int groundIndices = kMostGroundIndices;
		int finePieces = kMostFinePieces;            // the most pieces one piece of ground may be cut into
	};

	inline SnowGrid &Grid()
	{
		static SnowGrid grid;
		return grid;
	}

	// The grid for a size in mm: false (nothing changed) for a size outside kFineCellLeast to kFineCellMost, or not a number. A size under the default scales the caps up by (250 / size)^2, held
	// under the ceilings; a size over it keeps the default caps.
	inline bool SetGridCell(float mm)
	{
		if (!(mm >= kFineCellLeast && mm <= kFineCellMost))
		{
			return false;
		}

		const double scale = mm < kFineCell ? (double)(kFineCell / mm) * (double)(kFineCell / mm) : 1.0;
		const double fineShare = (double)kMostFineVertices / (double)kMostGroundVertices;
		SnowGrid &g = Grid();

		g.cell = mm;
		g.groundVertices = (int)(kMostGroundVertices * scale < (double)kCeilingGroundVertices ? kMostGroundVertices * scale : (double)kCeilingGroundVertices);
		g.groundIndices = (int)(kMostGroundIndices * scale < (double)kCeilingGroundIndices ? kMostGroundIndices * scale : (double)kCeilingGroundIndices);
		g.fineVertices = (int)((double)g.groundVertices * fineShare);
		g.fineIndices = (int)((double)g.groundIndices * fineShare);
		g.finePieces = (int)(kMostFinePieces * scale < (double)kCeilingFinePieces ? kMostFinePieces * scale : (double)kCeilingFinePieces);
		return true;
	}

	// The indexed ground: corners once each, and three indices into them per triangle
	struct SnowMesh
	{
		std::vector<FloodSnowCorner> corners;
		std::vector<uint32_t> indices;
	};

	struct SnowFineStats
	{
		int smoothPieces = 0;    // pieces left whole because "open to the sky" doesn't change round their cell and no rim is near (needsFineCut)
		int cutPieces = 0;       // pieces of ground cut, and the pieces they gave
		int madePieces = 0;
		int refusedPieces = 0;   // pieces left uncut for passing kMostFinePieces
		bool refusedCorners = false;   // the cut's cap (kMostFineVertices / kMostFineIndices) was reached: later pieces are left uncut
		int droppedPieces = 0;   // pieces not made at all for passing kMostGroundVertices / kMostGroundIndices
		int weldedAway = 0;      // corners that were copies of one already made (what the index saves)
		int weldMismatches = 0;  // debug builds only: welded copies that differed from the corner kept (a builder bug; 0 always in a release build)
		long long tJoinTriangles = 0;   // the exact way: triangles split for the corners lying on their edges (CloseTJoins)
		long long tJoinCorners = 0;     // and those corners
		long long tJoinCapped = 0;      // triangles left as they were for the caps (kMostGroundVertices, kMostGroundIndices)
		long long weldedAcrossFloors = 0;   // the exact way: a corner of one floor made one with another floor's at the same place (BuildSnowGround's weld across floors)
		long long weldedWithinMm = 0;       // and a floor's own corner made one with its own within 1 mm, not at the same quarter of a millimetre (the same weld)
		long long stepCorners = 0;          // corners given to an open edge across a step, at that edge's own height (JoinSteps)
		long long stepSkirts = 0;           // open edges joined to the edge across a step by a skirt (JoinSteps): two triangles each
		long long stepsCapped = 0;          // triangles or skirts JoinSteps left as they were for the ground's caps
		long long stitchedEdges = 0;        // open edges made one with the open edge lying on them, after every other pass (StitchOpenEdges)
		long long outlineEdges = 0;         // the mesh's open edges left: where the snow ends (SetOutlineDistances)
		double outlineMm = 0.0;             // their length in all
		long long wallFootEdges = 0;        // of those, the ones along a wall's foot that keep the snow's height (not measured to)
		// THE ROCK, MEASURED (2026-12-23: with the rock's faces in the ground, sheets of snow stood in the air round a rock; its corners' heights against their
		// own face say where from). A rock corner is OFF when its height lies more than kRockOffMm outside its own face's corners' heights (above its highest or
		// below its lowest): as it is made (the plane read at its place), and again in the finished mesh (what a later pass moved). And the finished mesh's
		// triangles that reach from a rock's corner to a corner of another floor or of a later pass, more than kRockSpanMm from their highest corner to
		// their lowest (a triangle joining two faces across the air). Of each, the count and the worst few
		static const int kRockWorst = 6;
		long long rockCorners = 0, rockOffMade = 0, rockOffAtEnd = 0, rockSpanTriangles = 0;
		float rockMadeWorst[kRockWorst][7] = {};   // each: how far off (mm), the floor's number, the corner's x, y, z, its face's highest and lowest y
		float rockEndWorst[kRockWorst][7] = {};
		float rockSpanWorst[kRockWorst][10] = {};  // each: the span (mm), then its three corners' x, y, z
	};

	static const float kRockOffMm = 20.0f;
	static const float kRockSpanMm = 600.0f;

	// A row kept among the worst few, the largest first numbers first (worst: so many rows, each so many numbers wide)
	inline void KeepWorst(float *worst, int rows, int width, const float *row)
	{
		for (int k = 0; k < rows; k++)
		{
			if (row[0] > worst[k * width])
			{
				for (int j = rows - 1; j > k; j--)
				{
					for (int e = 0; e < width; e++)
					{
						worst[j * width + e] = worst[(j - 1) * width + e];
					}
				}

				for (int e = 0; e < width; e++)
				{
					worst[k * width + e] = row[e];
				}

				return;
			}
		}
	}

	// How far a height lies outside a floor's own corners' heights, mm (0 inside them); *highest and *lowest: those heights (y grows down: the highest is the least)
	inline float OffItsFace(const FloodSnowFloorView &f, float y, float *highest, float *lowest)
	{
		float low = (float)f.y[0], high = (float)f.y[0];

		for (int k = 1; k < f.corners && k < kFloodSnowMostCorners; k++)
		{
			low = (float)f.y[k] > low ? (float)f.y[k] : low;
			high = (float)f.y[k] < high ? (float)f.y[k] : high;
		}

		*highest = high;
		*lowest = low;
		return y < high ? high - y : (y > low ? y - low : 0.0f);
	}

	// THE CRACKS CLOSED WHERE A CORNER LIES ON ANOTHER PIECE'S EDGE (the exact way, 2026-12-22: the ground's pieces then share their corners with no
	// 5 cm overlap between them). A T-join: a corner of one piece in the middle of a neighbour's edge (the level's own floors meeting so, a cell cut at
	// 25 cm beside one left at a metre, the shoulder's bands of two cells, the cut's points on a floor's shared side). The snow is lifted at each corner by
	// its own numbers, and the edge in between only by its two ends', so a crack opened there wherever the lift bends, and the floor showed through it.
	// Each such edge is given the corners on it: the triangle is made again as a fan round its middle (a corner whose numbers are the mean of its three:
	// the floor's surface stays where it was; lifted, the middle takes its own shoulder and spots, so near a rim it stands a little higher than the flat
	// mean, as a 25 cm cell beside a metre one does), through every corner on its edges. A corner is on an edge when it lies within kOnEdge of it, more
	// than 1 mm from either end, and at the edge's own height there within kOnEdgeHeight: on it in 3D (the same floor, or the level's floors sharing that
	// edge). A kerb whose two floors' edges coincide seen from above is a step, not a T-join: JoinSteps (below) joins those. Found through a grid of
	// kBucket squares; capped by the ground's caps (a triangle past them is left as it was, counted)
	inline void CloseTJoins(SnowMesh *mesh, SnowFineStats *stats)
	{
		const float kBucket = 250.0f;   // mm
		const float kOnEdge = 0.5f;     // mm
		const float kOnEdgeHeight = kSeamHeight;   // mm: a corner on the edge in 3D, not only seen from above (a step past it is no T-join: JoinSteps)

		if (!mesh || mesh->indices.size() % 3 != 0 || mesh->corners.empty())
		{
			return;
		}

		std::vector<FloodSnowCorner> &corners = mesh->corners;
		std::unordered_map<uint64_t, std::vector<uint32_t> > buckets;
		auto keyOf = [](int bx, int bz) -> uint64_t { return ((uint64_t)(uint32_t)bx << 32) | (uint64_t)(uint32_t)bz; };

		for (uint32_t i = 0; i < (uint32_t)corners.size(); i++)
		{
			buckets[keyOf((int)floorf(corners[i].x / kBucket), (int)floorf(corners[i].z / kBucket))].push_back(i);
		}

		struct OnEdge
		{
			float along;
			uint32_t corner;
		};

		std::vector<uint32_t> made;
		made.reserve(mesh->indices.size() + mesh->indices.size() / 8u);
		std::vector<OnEdge> onEdges[3];
		std::vector<uint32_t> loop;

		for (size_t t = 0; t + 2 < mesh->indices.size(); t += 3)
		{
			uint32_t const ids[3] = { mesh->indices[t], mesh->indices[t + 1], mesh->indices[t + 2] };
			size_t found = 0;

			for (int e = 0; e < 3; e++)
			{
				onEdges[e].clear();

				if (ids[e] >= corners.size() || ids[(e + 1) % 3] >= corners.size())
				{
					continue;
				}

				FloodSnowCorner const &a = corners[ids[e]], &b = corners[ids[(e + 1) % 3]];
				float const ex = b.x - a.x, ez = b.z - a.z, length2 = ex * ex + ez * ez;

				if (length2 < 4.0f)
				{
					continue;
				}

				float const length = sqrtf(length2);
				int const bx0 = (int)floorf((fminf(a.x, b.x) - kOnEdge) / kBucket), bx1 = (int)floorf((fmaxf(a.x, b.x) + kOnEdge) / kBucket);
				int const bz0 = (int)floorf((fminf(a.z, b.z) - kOnEdge) / kBucket), bz1 = (int)floorf((fmaxf(a.z, b.z) + kOnEdge) / kBucket);

				for (int bz = bz0; bz <= bz1; bz++)
				{
					for (int bx = bx0; bx <= bx1; bx++)
					{
						auto const list = buckets.find(keyOf(bx, bz));

						if (list == buckets.end())
						{
							continue;
						}

						for (uint32_t const id : list->second)
						{
							if (id == ids[0] || id == ids[1] || id == ids[2])
							{
								continue;
							}

							FloodSnowCorner const &p = corners[id];
							float const along = ((p.x - a.x) * ex + (p.z - a.z) * ez) / length2;

							if (along * length < 1.0f || (1.0f - along) * length < 1.0f)
							{
								continue;
							}

							float const offX = a.x + along * ex - p.x, offZ = a.z + along * ez - p.z;

							if (offX * offX + offZ * offZ > kOnEdge * kOnEdge || fabsf(p.y - (a.y + along * (b.y - a.y))) > kOnEdgeHeight)
							{
								continue;
							}

							onEdges[e].push_back({ along, id });
						}
					}
				}

				std::sort(onEdges[e].begin(), onEdges[e].end(), [](OnEdge const &l, OnEdge const &r) { return l.along < r.along; });
				found += onEdges[e].size();
			}

			if (found == 0)
			{
				made.insert(made.end(), ids, ids + 3);
				continue;
			}

			// the loop round the triangle with the corners on its edges (a corner twice on one edge, in two buckets' lists, is taken once)
			loop.clear();

			for (int e = 0; e < 3; e++)
			{
				loop.push_back(ids[e]);

				for (OnEdge const &o : onEdges[e])
				{
					if (loop.back() != o.corner)
					{
						loop.push_back(o.corner);
					}
				}
			}

			if (corners.size() + 1u > (size_t)Grid().groundVertices || made.size() + 3u * loop.size() + (mesh->indices.size() - t) > (size_t)Grid().groundIndices)
			{
				made.insert(made.end(), ids, ids + 3);

				if (stats)
				{
					stats->tJoinCapped++;
				}

				continue;
			}

			// its middle: the mean of its three corners in every number, so the snow's surface over the triangle is where it was
			FloodSnowCorner const &c0 = corners[ids[0]], &c1 = corners[ids[1]], &c2 = corners[ids[2]];
			FloodSnowCorner middle;
			middle.x = (c0.x + c1.x + c2.x) / 3.0f;
			middle.y = (c0.y + c1.y + c2.y) / 3.0f;
			middle.z = (c0.z + c1.z + c2.z) / 3.0f;
			middle.u = (c0.u + c1.u + c2.u) / 3.0f;
			middle.v = (c0.v + c1.v + c2.v) / 3.0f;
			middle.depth = (c0.depth + c1.depth + c2.depth) / 3.0f;
			middle.extra = (c0.extra + c1.extra + c2.extra) / 3.0f;
			middle.downX = (c0.downX + c1.downX + c2.downX) / 3.0f;
			middle.downZ = (c0.downZ + c1.downZ + c2.downZ) / 3.0f;
			uint32_t const middleId = (uint32_t)corners.size();
			corners.push_back(middle);

			for (size_t k = 0; k < loop.size(); k++)
			{
				made.push_back(middleId);
				made.push_back(loop[k]);
				made.push_back(loop[(k + 1) % loop.size()]);
			}

			if (stats)
			{
				stats->tJoinTriangles++;
				stats->tJoinCorners += (long long)found;
			}
		}

		mesh->indices.swap(made);
	}

	// The ground the snow of map m lies on (see the top of this part), made once: every floor in every cell of the band, cut to that cell, grown
	// THE SMOOTH SLOPE FOR THE SNOW'S LIGHT: each cell's own floor's slope (its change of y over a metre along x and z), blurred over its neighbours a few
	// times, so it runs on smoothly over a few metres. Lit from each floor's own plane, a slope made of many triangles (a hill) showed as flat triangles of
	// different brightness. A cell with no floor takes its neighbours'; with none near, flat.
	static const int kSlopeBlurs = 3;   // how many times the slope is blurred over each cell's 3 x 3 (about 3 m across in all)

	struct SnowSlopeField
	{
		int cellsX = 0, cellsZ = 0;
		std::vector<float> downX, downZ;   // per cell, mm over a metre
	};

	inline void MakeSnowSlopeField(const FloodSnowModuleView &m, const FloodSnowFloorView *floors, int floorCount, SnowSlopeField *s)
	{
		const size_t cells = (size_t)m.cellsX * (size_t)m.cellsZ;
		std::vector<float> weight(cells, 0.0f);

		s->cellsX = m.cellsX;
		s->cellsZ = m.cellsZ;
		s->downX.assign(cells, 0.0f);
		s->downZ.assign(cells, 0.0f);

		for (size_t at = 0; at < cells; at++)
		{
			const int fi = m.floor ? m.floor[at] : -1;

			if (fi >= 0 && fi < floorCount && FloorFacesUp(floors[fi]))
			{
				const float fy = (float)floors[fi].faceY;
				s->downX[at] = -(float)floors[fi].faceX / fy * 1000.0f;
				s->downZ[at] = -(float)floors[fi].faceZ / fy * 1000.0f;
				weight[at] = 1.0f;
			}
		}

		for (int blur = 0; blur < kSlopeBlurs; blur++)
		{
			std::vector<float> x2(cells, 0.0f), z2(cells, 0.0f), w2(cells, 0.0f);

			for (int cz = 0; cz < m.cellsZ; cz++)
			{
				for (int cx = 0; cx < m.cellsX; cx++)
				{
					float sx = 0.0f, sz = 0.0f, sw = 0.0f;

					for (int dz = -1; dz <= 1; dz++)
					{
						for (int dx = -1; dx <= 1; dx++)
						{
							const int nx = cx + dx, nz = cz + dz;

							if (nx < 0 || nz < 0 || nx >= m.cellsX || nz >= m.cellsZ)
							{
								continue;
							}

							const size_t n = (size_t)nz * (size_t)m.cellsX + (size_t)nx;
							sx += s->downX[n] * weight[n];
							sz += s->downZ[n] * weight[n];
							sw += weight[n];
						}
					}

					const size_t at = (size_t)cz * (size_t)m.cellsX + (size_t)cx;
					x2[at] = sw > 0.0f ? sx / sw : 0.0f;
					z2[at] = sw > 0.0f ? sz / sw : 0.0f;
					w2[at] = sw > 0.0f ? 1.0f : 0.0f;
				}
			}

			s->downX.swap(x2);
			s->downZ.swap(z2);
			weight.swap(w2);
		}
	}

	// The smooth slope at (x, z): the field blended between the cells' middles
	inline void SnowSlopeAt(const SnowSlopeField &s, const FloodSnowModuleView &m, float x, float z, float *downX, float *downZ)
	{
		if (s.cellsX < 1 || s.cellsZ < 1 || m.cellSize <= 0 || s.downX.size() != (size_t)s.cellsX * (size_t)s.cellsZ)
		{
			return;   // the corner keeps its own floor's slope
		}

		const float tx = (x - (float)m.originX) / (float)m.cellSize - 0.5f;
		const float tz = (z - (float)m.originZ) / (float)m.cellSize - 0.5f;
		const int cx0 = (int)floorf(tx);
		const int cz0 = (int)floorf(tz);
		const float fx = tx - (float)cx0;
		const float fz = tz - (float)cz0;
		float ax[2][2], az[2][2];

		for (int j = 0; j < 2; j++)
		{
			for (int i = 0; i < 2; i++)
			{
				int cx = cx0 + i, cz = cz0 + j;
				cx = cx < 0 ? 0 : (cx >= s.cellsX ? s.cellsX - 1 : cx);
				cz = cz < 0 ? 0 : (cz >= s.cellsZ ? s.cellsZ - 1 : cz);
				const size_t at = (size_t)cz * (size_t)s.cellsX + (size_t)cx;
				ax[j][i] = s.downX[at];
				az[j][i] = s.downZ[at];
			}
		}

		const float lowX = ax[0][0] + (ax[0][1] - ax[0][0]) * fx, highX = ax[1][0] + (ax[1][1] - ax[1][0]) * fx;
		const float lowZ = az[0][0] + (az[0][1] - az[0][0]) * fx, highZ = az[1][0] + (az[1][1] - az[1][0]) * fx;
		*downX = lowX + (highX - lowX) * fz;
		*downZ = lowZ + (highZ - lowZ) * fz;
	}

	// ---- THE STEPS AND THE OUTLINE: THE EXACT WAY'S EDGES TAKEN FROM ITS OWN MESH (2026-12-22) ----
	//
	// Asked in these words, relayed: "whole poly should be projected and cut precisely using like a shadow stencil algorithm and we still have these
	// impossible geometry". The exact way cuts the snow's area exactly; its height must then come from that same area and from nothing else. The mesh's
	// OPEN EDGES (an edge of one triangle only) are exactly where the sheet ends.
	//   - Two open edges can lie on one another seen from above, a little apart in height: a STEP (a kerb, a ledge, from kSeamHeight to kRimDrop) between
	//     two floors, where the snow goes on over the step. JoinSteps joins them with a SKIRT: two triangles from the four corners already there, a face of
	//     snow standing up the step, each side on its own floor.
	//   - The open edges left are the OUTLINE. SetOutlineDistances gives every corner its exact distance to it seen from above (v): a corner on it gets 0,
	//     so the snow there lies on its own floor with no lift (the shoulder, floodSnowGround.vsh); a corner farther in, its true distance, up to
	//     kOutlineReach (past it the shoulder and the band are full: kRimFar).
	// Nothing is looked for anywhere else: no rim lists, no 12 cm rule. An opening the mesh was left with by mistake is outline too, so the snow comes
	// down to the floor along it (a groove in the snow), and no edge of the sheet ever hangs in the air with its underside to be seen.
	// One choice is left to the caller: the open edges along a wall's foot may keep the snow's height (walls, kept from a height): the wall hides the sheet's end there.

	static const float kOutlineReach = 650.0f;   // mm: v is measured up to this (the shoulder's 360 mm, the spots' return over the next 240: floodSnowGround.vsh; and a margin)
	static const float kOnStep = 1.0f;           // mm: seen from above, a corner this near an open edge of the other side of a step is on it
	static const float kWallHidesSnowFrom = 1200.0f;   // mm: a wall at least this tall over its floor hides the snow kept against it (ours, 2026-12-22: the highest the snow stands, 600 mm deep x heap 1.5 = 1152 mm; he may change it)

	// A step joined by a skirt: the stretch along the high side's edge, given back for whoever treats a step's side differently
	struct SnowSkirt
	{
		float ax, az, bx, bz;   // the stretch, along the high floor's end
		int high, low;          // the floors: the high one and the lower one across it (-1 where the corner is two floors' seam or made by a join)
		float drop;             // mm: how far the low side lies below the high one there (the mean of the two ends)
	};

	// A STEP'S TWO EDGES, HANDED OUT (the one water surface). The snow's ground closes a step with a skirt of its own two triangles. The water's face on a
	// step is made elsewhere, of rows that carry what comes over the brink (water_faces.h), so for the water JoinSteps makes no triangle when it is given
	// this list: it finds the pair exactly as it does for a skirt (the same pairing, the same ends made one within a seam's height) and writes the pair
	// down, by the corners' numbers in the finished mesh. The two edges stay open edges of the mesh
	struct SnowRiser
	{
		uint32_t ia, ib;    // one edge of the pair, in its own triangle's order
		uint32_t ja, jb;    // the other edge's corners: ja at ia's place, jb at ib's (ja is ia itself where that end's two corners were made one)
		bool firstIsHigh;   // the edge ia, ib is the high one of the two
	};

	// The triangles two of whose corners were made one (the weld within 1 mm, the last stitch) are taken out: they cover nothing, and their one edge left
	// would be counted twice by FindOpenEdges, so an open edge it lies on would read as shared. Returns how many were taken out
	inline size_t DropCollapsedTriangles(SnowMesh *mesh)
	{
		std::vector<uint32_t> kept;
		kept.reserve(mesh->indices.size());

		for (size_t t = 0; t + 2 < mesh->indices.size(); t += 3)
		{
			uint32_t const a = mesh->indices[t], b = mesh->indices[t + 1], c = mesh->indices[t + 2];

			if (a != b && b != c && a != c)
			{
				kept.push_back(a);
				kept.push_back(b);
				kept.push_back(c);
			}
		}

		size_t const dropped = (mesh->indices.size() - kept.size()) / 3u;
		mesh->indices.swap(kept);
		return dropped;
	}

	// An open edge of the mesh: its two corners in the order its triangle goes round, and that triangle (the place of its first index)
	struct SnowOpenEdge
	{
		uint32_t a, b;
		size_t triangle;
	};

	// THE WINDING OF THE GROUND: +1 when its triangles turn positive seen from above (the exact cut's pieces always do: SnowArea makes them so), -1 when the other way, by the sum of the
	// triangles' turns (x right, z up the page: the sign SkyVolumes::TurnXZ gives). A triangle's FRONT is then up when the game's culling is set to the value that goes with this sign, and
	// the front of any other triangle of the mesh is sigma times its normal (cross of its edges in x, y, z): n_y = - turn, so sigma n points up for a ground triangle. +1 when the mesh has no area.
	inline float GroundWinding(const FloodSnowCorner *corners, size_t cornerCount, const uint32_t *indices, size_t indexCount)
	{
		double sum = 0.0;

		for (size_t t = 0; corners && indices && t + 2 < indexCount; t += 3)
		{
			if (indices[t] >= cornerCount || indices[t + 1] >= cornerCount || indices[t + 2] >= cornerCount)
			{
				continue;
			}

			const FloodSnowCorner &a = corners[indices[t]], &b = corners[indices[t + 1]], &c = corners[indices[t + 2]];

			sum += ((double)b.x - a.x) * ((double)c.z - a.z) - ((double)b.z - a.z) * ((double)c.x - a.x);
		}

		return sum < 0.0 ? -1.0f : 1.0f;
	}

	// The mesh's open edges: the edges of one triangle only (an edge of three or more triangles counts as shared too)
	inline void FindOpenEdges(const SnowMesh &mesh, std::vector<SnowOpenEdge> *open)
	{
		open->clear();

		std::vector<std::pair<uint64_t, size_t> > edges;   // the edge's two corners (the lower number first), and its place in the indices
		edges.reserve(mesh.indices.size());

		for (size_t t = 0; t + 2 < mesh.indices.size(); t += 3)
		{
			for (size_t e = 0; e < 3; e++)
			{
				uint32_t const a = mesh.indices[t + e], b = mesh.indices[t + (e + 1) % 3];

				if (a != b)
				{
					edges.push_back({ a < b ? ((uint64_t)a << 32) | (uint64_t)b : ((uint64_t)b << 32) | (uint64_t)a, t + e });
				}
			}
		}

		std::sort(edges.begin(), edges.end());

		for (size_t i = 0; i < edges.size();)
		{
			size_t j = i + 1;

			while (j < edges.size() && edges[j].first == edges[i].first)
			{
				j++;
			}

			if (j - i == 1)
			{
				size_t const at = edges[i].second, t = at - at % 3;
				open->push_back({ mesh.indices[at], mesh.indices[t + (at - t + 1) % 3], t });
			}

			i = j;
		}
	}

	// Joins the steps (see the top of this part), in two passes:
	//   1. a corner of an open edge that lies on another open edge seen from above (within kOnStep, more than 1 mm from its ends), kSeamHeight to
	//      kRimDrop from that edge's height there, is given to that edge as a corner of its own, at the same place and the edge's height (its triangle is
	//      made again as a fan round its middle, as CloseTJoins does), so both sides of a step have their corners at the same places;
	//   2. an open edge whose two ends lie on the two ends of another open edge seen from above (within kOnStep) is joined to it by a skirt when the two are
	//      a STEP: more than kSeamHeight apart in height at ONE end at least, and no more than kRimDrop at either. Where both ends are past a seam's height
	//      the same side must be the higher at both (two floors that cross are no step); an end within a seam's height has no side.
	//      (Until 2026-12-23 a skirt needed BOTH ends past a seam's height, while the last stitch, below, needs both within it: a pair with one end
	//      each way, two floors meeting at 4 mm here and 6 mm there, was neither, and stayed open. An open edge is outline: the snow came down to the
	//      floor along it as a groove, and a pool of water dived to its floor round it. The breaks log counted them as "a step with no skirt".)
	//      AT AN END WITHIN A SEAM'S HEIGHT THE TWO CORNERS ARE MADE ONE (the higher height, the smaller hold, as the last stitch makes a whole pair one): left
	//      two, the skirt's side between them is an open edge of no length, the outline takes it as a point, and the snow comes down round it as a dimple.
	//      Made one, the skirt is one triangle at that end and nothing is left open there.
	// cornerFloor: the floor that made each corner (-1, or past its end: none); for the stretches given back. Capped by the ground's caps (counted)
	// mostDrop: the tallest step that is joined. kRimDrop for the snow (past it the edge is a rim: the snow ends there). THE ONE WATER SURFACE gives a
	// height past any level's (kNoMostDrop): water goes over a drop of any height, and two edges that lie on one another seen from above have an upright wall
	// between them at any height, so the skirt IS that wall's face: a riser, a kerb, a ledge's wall
	static const float kNoMostDrop = 1.0e9f;

	inline void JoinSteps(SnowMesh *mesh, SnowFineStats *stats, const std::vector<int> &cornerFloor, std::vector<SnowSkirt> *skirtsOut, float mostDrop = kRimDrop,
	                      std::vector<SnowRiser> *risersOut = nullptr)
	{
		const float kBucket = 250.0f;   // mm
		std::vector<FloodSnowCorner> &corners = mesh->corners;
		auto const keyOf = [](int bx, int bz) -> uint64_t { return ((uint64_t)(uint32_t)bx << 32) | (uint64_t)(uint32_t)bz; };
		auto const floorOf = [&cornerFloor](uint32_t id) -> int { return id < cornerFloor.size() ? cornerFloor[id] : -1; };
		std::vector<SnowOpenEdge> open;

		// 1. the corners across a step given to the edge they lie on
		FindOpenEdges(*mesh, &open);

		{
			std::unordered_map<uint64_t, std::vector<uint32_t> > buckets;   // the open edges' corners, by kBucket square

			for (SnowOpenEdge const &o : open)
			{
				for (uint32_t const id : { o.a, o.b })
				{
					buckets[keyOf((int)floorf(corners[id].x / kBucket), (int)floorf(corners[id].z / kBucket))].push_back(id);
				}
			}

			struct OnEdge
			{
				float along;
				uint32_t corner;   // the new corner, on the edge
			};

			std::unordered_map<size_t, std::array<std::vector<OnEdge>, 3> > byTriangle;   // the triangles to be made again: the new corners on each of their three edges

			for (SnowOpenEdge const &o : open)
			{
				FloodSnowCorner const a = corners[o.a], b = corners[o.b];
				float const ex = b.x - a.x, ez = b.z - a.z, length2 = ex * ex + ez * ez;

				if (length2 < 4.0f)
				{
					continue;
				}

				float const length = sqrtf(length2);
				int const bx0 = (int)floorf((fminf(a.x, b.x) - kOnStep) / kBucket), bx1 = (int)floorf((fmaxf(a.x, b.x) + kOnStep) / kBucket);
				int const bz0 = (int)floorf((fminf(a.z, b.z) - kOnStep) / kBucket), bz1 = (int)floorf((fmaxf(a.z, b.z) + kOnStep) / kBucket);
				std::vector<std::pair<float, uint32_t> > found;   // along, and the corner across the step

				for (int bz = bz0; bz <= bz1; bz++)
				{
					for (int bx = bx0; bx <= bx1; bx++)
					{
						auto const list = buckets.find(keyOf(bx, bz));

						if (list == buckets.end())
						{
							continue;
						}

						for (uint32_t const id : list->second)
						{
							FloodSnowCorner const &p = corners[id];
							float const along = ((p.x - a.x) * ex + (p.z - a.z) * ez) / length2;

							if (id == o.a || id == o.b || along * length < 1.0f || (1.0f - along) * length < 1.0f)
							{
								continue;
							}

							float const offX = a.x + along * ex - p.x, offZ = a.z + along * ez - p.z, step = fabsf(p.y - (a.y + along * (b.y - a.y)));

							if (offX * offX + offZ * offZ <= kOnStep * kOnStep && step > kSeamHeight && step <= mostDrop)
							{
								found.push_back({ along, id });
							}
						}
					}
				}

				if (found.empty())
				{
					continue;
				}

				std::sort(found.begin(), found.end());
				size_t const e = (size_t)(std::find(mesh->indices.begin() + (std::ptrdiff_t)o.triangle, mesh->indices.begin() + (std::ptrdiff_t)o.triangle + 3, o.a) -
				                          (mesh->indices.begin() + (std::ptrdiff_t)o.triangle));

				for (size_t k = 0; k < found.size() && e < 3; k++)
				{
					if (k > 0 && found[k].first - found[k - 1].first < 0.5f / length)
					{
						continue;   // the same place twice (a corner of two edges, or two corners at one place across the step)
					}

					if (corners.size() + 1u > (size_t)kMostGroundVertices)
					{
						if (stats)
						{
							stats->stepsCapped++;
						}

						break;
					}

					// the new corner: at the corner's place across the step, on this edge's height; the hold from along this edge, the rest the place's own
					float const along = found[k].first;
					FloodSnowCorner const &p = corners[found[k].second];
					FloodSnowCorner made = p;
					made.y = a.y + along * (b.y - a.y);
					made.u = a.u + along * (b.u - a.u);
					made.v = kRimFar;   // (measured from the outline later)
					byTriangle[o.triangle][e].push_back({ along, (uint32_t)corners.size() });
					corners.push_back(made);

					if (stats)
					{
						stats->stepCorners++;
					}
				}
			}

			if (!byTriangle.empty())
			{
				std::vector<uint32_t> made;
				std::vector<uint32_t> loop;
				made.reserve(mesh->indices.size() + mesh->indices.size() / 16u);

				for (size_t t = 0; t + 2 < mesh->indices.size(); t += 3)
				{
					auto const again = byTriangle.find(t);
					uint32_t const ids[3] = { mesh->indices[t], mesh->indices[t + 1], mesh->indices[t + 2] };

					if (again == byTriangle.end())
					{
						made.insert(made.end(), ids, ids + 3);
						continue;
					}

					loop.clear();

					for (int e = 0; e < 3; e++)
					{
						loop.push_back(ids[e]);

						for (OnEdge const &n : again->second[e])
						{
							loop.push_back(n.corner);
						}
					}

					// the caps, for this triangle's own fan (a triangle round its loop each) and the triangles still to come: past them it is left as it was, counted
					if (made.size() + 3u * loop.size() + (mesh->indices.size() - t) > (size_t)kMostGroundIndices || corners.size() + 1u > (size_t)kMostGroundVertices)
					{
						if (stats)
						{
							stats->stepsCapped++;
						}

						made.insert(made.end(), ids, ids + 3);
						continue;
					}

					// its middle: the mean of its three corners in every number, so the snow's surface over the triangle is where it was
					FloodSnowCorner const &c0 = corners[ids[0]], &c1 = corners[ids[1]], &c2 = corners[ids[2]];
					FloodSnowCorner middle;
					middle.x = (c0.x + c1.x + c2.x) / 3.0f;
					middle.y = (c0.y + c1.y + c2.y) / 3.0f;
					middle.z = (c0.z + c1.z + c2.z) / 3.0f;
					middle.u = (c0.u + c1.u + c2.u) / 3.0f;
					middle.v = kRimFar;
					middle.depth = (c0.depth + c1.depth + c2.depth) / 3.0f;
					middle.extra = (c0.extra + c1.extra + c2.extra) / 3.0f;
					middle.downX = (c0.downX + c1.downX + c2.downX) / 3.0f;
					middle.downZ = (c0.downZ + c1.downZ + c2.downZ) / 3.0f;
					uint32_t const middleId = (uint32_t)corners.size();
					corners.push_back(middle);

					for (size_t k = 0; k < loop.size(); k++)
					{
						made.push_back(middleId);
						made.push_back(loop[k]);
						made.push_back(loop[(k + 1) % loop.size()]);
					}
				}

				mesh->indices.swap(made);
			}
		}

		// 2. the skirts: each open edge with its match across the step
		FindOpenEdges(*mesh, &open);

		std::unordered_map<uint64_t, std::vector<size_t> > byEnd;   // the open edges, by the kBucket square of each of their two ends
		std::vector<char> used(open.size(), 0);
		std::vector<uint32_t> into(corners.size());   // each corner's corner: itself, or the one it was made one with at a skirt's seam-high end
		bool madeOne = false;

		for (uint32_t c = 0; c < (uint32_t)into.size(); c++)
		{
			into[c] = c;
		}

		auto const root = [&into](uint32_t c) -> uint32_t
		{
			while (into[c] != c)
			{
				into[c] = into[into[c]];
				c = into[c];
			}

			return c;
		};

		for (size_t i = 0; i < open.size(); i++)
		{
			for (uint32_t const id : { open[i].a, open[i].b })
			{
				byEnd[keyOf((int)floorf(corners[id].x / kBucket), (int)floorf(corners[id].z / kBucket))].push_back(i);
			}
		}

		auto const samePlace = [&corners](uint32_t p, uint32_t q) -> bool
		{
			float const dx = corners[p].x - corners[q].x, dz = corners[p].z - corners[q].z;
			return dx * dx + dz * dz <= kOnStep * kOnStep;
		};

		for (size_t i = 0; i < open.size(); i++)
		{
			if (used[i])
			{
				continue;
			}

			FloodSnowCorner const &a = corners[open[i].a];
			int const bx = (int)floorf(a.x / kBucket), bz = (int)floorf(a.z / kBucket);
			size_t match = open.size();
			bool flipped = false;

			for (int dz = -1; dz <= 1 && match == open.size(); dz++)
			{
				for (int dx = -1; dx <= 1 && match == open.size(); dx++)
				{
					auto const list = byEnd.find(keyOf(bx + dx, bz + dz));

					if (list == byEnd.end())
					{
						continue;
					}

					for (size_t const j : list->second)
					{
						if (j == i || used[j])
						{
							continue;
						}

						// its two ends on this edge's two ends, either way round
						bool const straight = samePlace(open[j].a, open[i].a) && samePlace(open[j].b, open[i].b);
						bool const turned = !straight && samePlace(open[j].a, open[i].b) && samePlace(open[j].b, open[i].a);

						if (!straight && !turned)
						{
							continue;
						}

						uint32_t const acrossA = turned ? open[j].b : open[j].a, acrossB = turned ? open[j].a : open[j].b;
						float const stepA = corners[acrossA].y - a.y, stepB = corners[acrossB].y - corners[open[i].b].y;   // + : the other side lower (above is less y)

						float const most = fmaxf(fabsf(stepA), fabsf(stepB)), least = fminf(fabsf(stepA), fabsf(stepB));

						if (most > kSeamHeight && most <= mostDrop && (least <= kSeamHeight || (stepA > 0.0f) == (stepB > 0.0f)))
						{
							match = j;
							flipped = turned;
							break;
						}
					}
				}
			}

			if (match == open.size())
			{
				continue;
			}

			if (!risersOut && mesh->indices.size() + 6u > (size_t)kMostGroundIndices)
			{
				if (stats)
				{
					stats->stepsCapped++;
				}

				continue;
			}

			// the skirt: this edge (a, b) and the one across (acrossA under a, acrossB under b), two triangles
			uint32_t const ia = open[i].a, ib = open[i].b;
			uint32_t const ja = flipped ? open[match].b : open[match].a, jb = flipped ? open[match].a : open[match].b;
			// this side higher (above is less y), told at the end where the two lie further apart (the other may be within a seam's height, with no side)
			bool const thisHigh = fabsf(corners[ja].y - corners[ia].y) >= fabsf(corners[jb].y - corners[ib].y) ? corners[ja].y > corners[ia].y : corners[jb].y > corners[ib].y;
			// ITS FRONT TOWARD THE LOW SIDE (asked: the snow's back faces culled, the skirt's front facing out over the drop, not in under the high floor). The order (ia, ib, jb) has its front toward
			// the HIGH floor, whichever of the two edges is found first and whichever way the ground is wound (an open edge is directed with its own floor on one fixed side, and the third corner
			// lies below the edge's end when the edge is the high one and above it when it is the low one: the flips cancel; the pure test turns every variant of piece order, high side and
			// winding over), so the two triangles are always turned
			// (THE ONE WATER SURFACE, with a list given: the pair is written down and no triangle is made; SnowRiser says why)
			if (risersOut)
			{
				risersOut->push_back({ ia, ib, ja, jb, thisHigh });
			}
			else
			{
				uint32_t const skirt[6] = { ia, jb, ib, ia, ja, jb };
				mesh->indices.insert(mesh->indices.end(), skirt, skirt + 6);
			}

			// an end within a seam's height: its two corners made one (the higher height, the smaller hold). The skirt's triangle that had both is taken out below
			for (int end = 0; end < 2; end++)
			{
				uint32_t const mine = root(end == 0 ? ia : ib), theirs = root(end == 0 ? ja : jb);

				if (mine != theirs && fabsf(corners[mine].y - corners[theirs].y) <= kSeamHeight)
				{
					corners[mine].y = corners[theirs].y < corners[mine].y ? corners[theirs].y : corners[mine].y;   // the higher (above is less y)
					corners[mine].u = corners[theirs].u < corners[mine].u ? corners[theirs].u : corners[mine].u;
					into[theirs] = mine;
					madeOne = true;
				}
			}
			used[i] = 1;
			used[match] = 1;

			if (stats)
			{
				stats->stepSkirts++;
			}

			if (skirtsOut)
			{
				uint32_t const highA = thisHigh ? ia : ja, highB = thisHigh ? ib : jb, lowA = thisHigh ? ja : ia;
				float const drop = 0.5f * (fabsf(corners[ja].y - corners[ia].y) + fabsf(corners[jb].y - corners[ib].y));
				SnowSkirt const s = { corners[highA].x, corners[highA].z, corners[highB].x, corners[highB].z, floorOf(highA), floorOf(lowA), drop };
				skirtsOut->push_back(s);
			}
		}

		// the corners made one at the skirts' seam-high ends: every triangle takes the one that stays, and the triangles that had both are taken out
		if (madeOne)
		{
			for (uint32_t &index : mesh->indices)
			{
				index = index < into.size() ? root(index) : index;
			}

			DropCollapsedTriangles(mesh);

			// (and the pairs handed out name the corners that stay)
			for (size_t r = 0; risersOut && r < risersOut->size(); r++)
			{
				SnowRiser &riser = (*risersOut)[r];

				riser.ia = riser.ia < into.size() ? root(riser.ia) : riser.ia;
				riser.ib = riser.ib < into.size() ? root(riser.ib) : riser.ib;
				riser.ja = riser.ja < into.size() ? root(riser.ja) : riser.ja;
				riser.jb = riser.jb < into.size() ? root(riser.jb) : riser.jb;
			}
		}
	}

	// THE LAST STITCH (the exact way, after every other pass): two open edges whose two ends lie on each other's seen from above (within kOnStep) and within
	// kSeamHeight in height at both are one edge that two pieces failed to share. Their end corners are made one (the higher height, the smaller hold), so
	// the edge is shared and closed. It catches whatever a pass made after the weld, or the weld didn't offer each other, and is a check on them: its count
	// should be small. Corners left unused by it stay in the list (nothing draws them)
	// (risers: the steps' pairs handed out by JoinSteps, when there are any: they name the corners that stay after the stitch too)
	inline void StitchOpenEdges(SnowMesh *mesh, SnowFineStats *stats, std::vector<SnowRiser> *risers = nullptr)
	{
		const float kBucket = 250.0f;   // mm
		std::vector<FloodSnowCorner> &corners = mesh->corners;
		auto const keyOf = [](int bx, int bz) -> uint64_t { return ((uint64_t)(uint32_t)bx << 32) | (uint64_t)(uint32_t)bz; };
		std::vector<SnowOpenEdge> open;
		FindOpenEdges(*mesh, &open);

		if (open.empty())
		{
			return;
		}

		std::unordered_map<uint64_t, std::vector<size_t> > byEnd;   // the open edges, by the kBucket square of their first end
		std::vector<char> used(open.size(), 0);
		std::vector<uint32_t> into(corners.size());   // each corner's corner: itself, or the one it was made one with

		for (uint32_t c = 0; c < (uint32_t)into.size(); c++)
		{
			into[c] = c;
		}

		auto const root = [&into](uint32_t c) -> uint32_t
		{
			while (into[c] != c)
			{
				into[c] = into[into[c]];
				c = into[c];
			}

			return c;
		};

		auto const samePlace = [&corners](uint32_t p, uint32_t q) -> bool
		{
			float const dx = corners[p].x - corners[q].x, dz = corners[p].z - corners[q].z, dy = corners[p].y - corners[q].y;
			return dx * dx + dz * dz <= kOnStep * kOnStep && fabsf(dy) <= kSeamHeight;
		};

		// the two corners made one: the higher height and the smaller hold kept on the one that stays
		auto const join = [&](uint32_t p, uint32_t q)
		{
			uint32_t const a = root(p), b = root(q);

			if (a != b)
			{
				corners[a].y = corners[b].y < corners[a].y ? corners[b].y : corners[a].y;   // the higher (above is less y)
				corners[a].u = corners[b].u < corners[a].u ? corners[b].u : corners[a].u;
				into[b] = a;
			}
		};

		for (size_t i = 0; i < open.size(); i++)
		{
			FloodSnowCorner const &a = corners[open[i].a];
			byEnd[keyOf((int)floorf(a.x / kBucket), (int)floorf(a.z / kBucket))].push_back(i);
		}

		for (size_t i = 0; i < open.size(); i++)
		{
			if (used[i])
			{
				continue;
			}

			// its partner starts where this one starts or where it ends: both ends' squares are looked in, and the ones beside them
			for (uint32_t const end : { open[i].a, open[i].b })
			{
				int const bx = (int)floorf(corners[end].x / kBucket), bz = (int)floorf(corners[end].z / kBucket);

				for (int dz = -1; dz <= 1 && !used[i]; dz++)
				{
					for (int dx = -1; dx <= 1 && !used[i]; dx++)
					{
						auto const list = byEnd.find(keyOf(bx + dx, bz + dz));

						if (list == byEnd.end())
						{
							continue;
						}

						for (size_t const j : list->second)
						{
							if (j == i || used[j])
							{
								continue;
							}

							bool const straight = samePlace(open[j].a, open[i].a) && samePlace(open[j].b, open[i].b);
							bool const turned = !straight && samePlace(open[j].a, open[i].b) && samePlace(open[j].b, open[i].a);

							if (!straight && !turned)
							{
								continue;
							}

							join(open[i].a, turned ? open[j].b : open[j].a);
							join(open[i].b, turned ? open[j].a : open[j].b);
							used[i] = 1;
							used[j] = 1;

							if (stats)
							{
								stats->stitchedEdges++;
							}

							break;
						}
					}
				}
			}
		}

		for (uint32_t &index : mesh->indices)
		{
			index = index < into.size() ? root(index) : index;
		}

		for (size_t r = 0; risers && r < risers->size(); r++)
		{
			SnowRiser &riser = (*risers)[r];

			riser.ia = riser.ia < into.size() ? root(riser.ia) : riser.ia;
			riser.ib = riser.ib < into.size() ? root(riser.ib) : riser.ib;
			riser.ja = riser.ja < into.size() ? root(riser.ja) : riser.ja;
			riser.jb = riser.jb < into.size() ? root(riser.jb) : riser.jb;
		}

		DropCollapsedTriangles(mesh);
	}

	// THE OPEN EDGES, BY WHAT LIES BESIDE EACH (a measure of the finished mesh; it changes nothing). An open edge has one triangle. Where ANOTHER open edge
	// lies along it seen from above (the two run the same line within about 11 degrees and overlap along it), the two are a join the mesh did not make:
	//   - at one height (within a seam's height): A SEAM LEFT OPEN. Both sides are lifted by their own corners, so it is a slit; counted by how far
	//     apart the two edges lie seen from above, which says what a level's own floors need (floors drawn a millimetre apart, or the builder's miss);
	//   - at two heights: A STEP WITH NO FACE of the builder's (for the water, a pair handed out to the faces' maker: SnowRiser).
	// An open edge with none beside it within kOpenSeamReach is the mesh's own end. Each edge takes the nearest edge beside it, seen from above.
	static const float kOpenSeamReach = 50.0f;   // mm, seen from above
	static const int kOpenSeamSteps = 8;
	static const float kOpenSeamApart[kOpenSeamSteps] = { 0.5f, 1.0f, 1.5f, 2.0f, 3.0f, 5.0f, 10.0f, 50.0f };   // mm: the steps the seams left open are counted by

	struct OpenSeamStats
	{
		long long open = 0;                         // open edges lying flat (1 mm or longer seen from above)
		long long seams = 0;                        // of those, with another along them at their own height
		double seamsMm = 0.0;                       // their length in all
		long long seamsApart[kOpenSeamSteps] = {};  // by how far apart the two lie: up to each of kOpenSeamApart
		double seamsApartMm[kOpenSeamSteps] = {};   // and their length
		long long steps = 0;                        // with another along them at another height
		double stepsMm = 0.0;
		float first[8][4] = {};                     // the first seams left open that lie more than 0.5 mm apart: the middle's x, y, z and how far apart
		int firstCount = 0;
	};

	inline void MeasureOpenSeams(const SnowMesh &mesh, OpenSeamStats *stats)
	{
		const float kBucket = 250.0f;   // mm
		std::vector<SnowOpenEdge> open;
		std::unordered_map<uint64_t, std::vector<uint32_t> > bySquare;
		auto const keyOf = [](int bx, int bz) -> uint64_t { return ((uint64_t)(uint32_t)bx << 32) | (uint64_t)(uint32_t)bz; };

		*stats = OpenSeamStats();
		FindOpenEdges(mesh, &open);

		// every open edge, in the squares its two ends and its middle lie in
		for (uint32_t i = 0; i < (uint32_t)open.size(); i++)
		{
			FloodSnowCorner const &a = mesh.corners[open[i].a], &b = mesh.corners[open[i].b];
			float const xs[3] = { a.x, 0.5f * (a.x + b.x), b.x }, zs[3] = { a.z, 0.5f * (a.z + b.z), b.z };
			uint64_t seen[3] = { 0, 0, 0 };

			for (int k = 0; k < 3; k++)
			{
				uint64_t const key = keyOf((int)floorf(xs[k] / kBucket), (int)floorf(zs[k] / kBucket));

				if ((k > 0 && key == seen[0]) || (k > 1 && key == seen[1]))
				{
					seen[k] = key;
					continue;
				}

				seen[k] = key;
				bySquare[key].push_back(i);
			}
		}

		for (uint32_t i = 0; i < (uint32_t)open.size(); i++)
		{
			FloodSnowCorner const &a = mesh.corners[open[i].a], &b = mesh.corners[open[i].b];
			float const ex = b.x - a.x, ez = b.z - a.z, length = sqrtf(ex * ex + ez * ez);

			if (!(length >= 1.0f))
			{
				continue;   // (standing straight up, or of no length)
			}

			stats->open++;

			float const mx = 0.5f * (a.x + b.x), mz = 0.5f * (a.z + b.z);
			int const bx = (int)floorf(mx / kBucket), bz = (int)floorf(mz / kBucket);
			bool found = false, foundAtItsHeight = false;
			float nearest = 0.0f;

			for (int dz = -1; dz <= 1; dz++)
			{
				for (int dx = -1; dx <= 1; dx++)
				{
					auto const list = bySquare.find(keyOf(bx + dx, bz + dz));

					if (list == bySquare.end())
					{
						continue;
					}

					for (uint32_t const j : list->second)
					{
						if (j == i)
						{
							continue;
						}

						FloodSnowCorner const &c = mesh.corners[open[j].a], &d = mesh.corners[open[j].b];
						float const fx = d.x - c.x, fz = d.z - c.z, other = sqrtf(fx * fx + fz * fz);

						if (!(other >= 1.0f) || fabsf(ex * fx + ez * fz) < 0.98f * length * other)
						{
							continue;   // (upright, or not along this edge)
						}

						// the stretch of this edge the other lies along, and the other's point over that stretch's middle
						float const alongC = ((c.x - a.x) * ex + (c.z - a.z) * ez) / length, alongD = ((d.x - a.x) * ex + (d.z - a.z) * ez) / length;
						float const from = fmaxf(0.0f, fminf(alongC, alongD)), to = fminf(length, fmaxf(alongC, alongD));

						if (!(to - from >= fminf(10.0f, 0.5f * fminf(length, other))))
						{
							continue;   // (they do not overlap along the line)
						}

						float const at = 0.5f * (from + to), share = fabsf(alongD - alongC) > 0.0f ? (at - alongC) / (alongD - alongC) : 0.0f;
						float const px = c.x + share * fx, py = c.y + share * (d.y - c.y), pz = c.z + share * fz;
						float const apart = fabsf((px - a.x) * ez - (pz - a.z) * ex) / length;

						if (apart > kOpenSeamReach)
						{
							continue;
						}

						bool const atItsHeight = fabsf(py - (a.y + at / length * (b.y - a.y))) <= kSeamHeight;

						// (a seam at its own height before a step; then the nearer)
						if (!found || (atItsHeight && !foundAtItsHeight) || (atItsHeight == foundAtItsHeight && apart < nearest))
						{
							found = true;
							foundAtItsHeight = atItsHeight;
							nearest = apart;
						}
					}
				}
			}

			if (found && foundAtItsHeight)
			{
				stats->seams++;
				stats->seamsMm += (double)length;

				for (int k = 0; k < kOpenSeamSteps; k++)
				{
					if (nearest <= kOpenSeamApart[k])
					{
						stats->seamsApart[k]++;
						stats->seamsApartMm[k] += (double)length;
						break;
					}
				}

				if (nearest > kOpenSeamApart[0] && stats->firstCount < 8)
				{
					float const row[4] = { mx, 0.5f * (a.y + b.y), mz, nearest };

					memcpy(stats->first[stats->firstCount++], row, sizeof row);
				}
			}
			else if (found)
			{
				stats->steps++;
				stats->stepsMm += (double)length;
			}
		}
	}

	// THE WALL FEET, LISTED BY SQUARE, and whether an edge lies along one: both its ends within kAlongWallFoot of it seen from above. The snow's outline
	// leaves such an edge out (SetOutlineDistances: the snow keeps its height against the wall). A piece of its own so that its rows can ask it alone
	// (tests/flood_snow_steps_test.cpp)
	static const float kWallFootSquare = 1000.0f;   // mm: the squares the feet are listed in
	static const float kAlongWallFoot = 2.0f;       // mm

	struct WallFeetBySquare
	{
		const std::vector<SnowWallFoot> *walls = nullptr;
		std::unordered_map<uint64_t, std::vector<size_t> > by;

		static uint64_t KeyOf(int cx, int cz)
		{
			return ((uint64_t)(uint32_t)cx << 32) | (uint64_t)(uint32_t)cz;
		}

		// feet: the wall feet found with the cut (snow_area.h FindWallFeet; null: none). Only those whose wall rises keepFrom or more over its floor are listed
		void Make(const std::vector<SnowWallFoot> *feet, float keepFrom)
		{
			walls = feet;
			by.clear();

			if (walls)
			{
				for (size_t k = 0; k < walls->size(); k++)
				{
					SnowWallFoot const &w = (*walls)[k];

					if (!(w.height >= keepFrom))
					{
						continue;   // a wall too low for the asker (the snow: too low to hide the snow's end, so its foot is outline)
					}

					int const cx0 = (int)floorf((fminf(w.ax, w.bx) - kAlongWallFoot) / kWallFootSquare), cx1 = (int)floorf((fmaxf(w.ax, w.bx) + kAlongWallFoot) / kWallFootSquare);
					int const cz0 = (int)floorf((fminf(w.az, w.bz) - kAlongWallFoot) / kWallFootSquare), cz1 = (int)floorf((fmaxf(w.az, w.bz) + kAlongWallFoot) / kWallFootSquare);

					for (int cz = cz0; cz <= cz1 && (cz1 - cz0) < 4096; cz++)
					{
						for (int cx = cx0; cx <= cx1 && (cx1 - cx0) < 4096; cx++)
						{
							by[KeyOf(cx, cz)].push_back(k);
						}
					}
				}
			}
		}

		// whether the edge from a to b lies along a listed foot (a foot is listed in every square it touches, so the square of the edge's first end has it)
		bool Along(float ax, float az, float bx, float bz) const
		{
			auto const list = by.find(KeyOf((int)floorf(ax / kWallFootSquare), (int)floorf(az / kWallFootSquare)));

			if (list == by.end())
			{
				return false;
			}

			for (size_t const k : list->second)
			{
				SnowWallFoot const &w = (*walls)[k];

				if (DistanceToSegment(ax, az, w.ax, w.az, w.bx, w.bz) <= kAlongWallFoot && DistanceToSegment(bx, bz, w.ax, w.az, w.bx, w.bz) <= kAlongWallFoot)
				{
					return true;
				}
			}

			return false;
		}
	};

	// Every corner's v: its exact distance seen from above to the mesh's outline (its open edges), up to kOutlineReach (kRimFar past it); see the top of
	// this part. walls: the wall feet found with the cut (snow_area.h FindWallFeet); the open edges along one whose wall rises keepFrom or more over its floor
	// are left out of the outline, so the snow keeps its height against it (null: none kept). An open edge is along one when both its ends lie within 2 mm
	// of it seen from above (WallFeetBySquare). Run once the mesh is whole
	inline void SetOutlineDistances(SnowMesh *mesh, SnowFineStats *stats, const std::vector<SnowWallFoot> *walls, float keepFrom)
	{
		const float kCell = 1000.0f;   // mm: the squares the outline is listed in
		std::vector<FloodSnowCorner> &corners = mesh->corners;
		auto const keyOf = [](int cx, int cz) -> uint64_t { return ((uint64_t)(uint32_t)cx << 32) | (uint64_t)(uint32_t)cz; };
		std::vector<SnowOpenEdge> open;
		FindOpenEdges(*mesh, &open);

		// the stretches that keep the snow's height, listed by square
		WallFeetBySquare keeps;

		keeps.Make(walls, keepFrom);

		// the outline, each edge listed in every square its box (grown by kOutlineReach) touches
		std::vector<std::pair<uint32_t, uint32_t> > outline;
		std::unordered_map<uint64_t, std::vector<uint32_t> > outlineBy;

		for (SnowOpenEdge const &o : open)
		{
			FloodSnowCorner const &a = corners[o.a], &b = corners[o.b];

			if (keeps.Along(a.x, a.z, b.x, b.z))
			{
				if (stats)
				{
					stats->wallFootEdges++;
				}

				continue;
			}

			uint32_t const index = (uint32_t)outline.size();
			outline.push_back({ o.a, o.b });

			if (stats)
			{
				stats->outlineEdges++;
				stats->outlineMm += (double)sqrtf((b.x - a.x) * (b.x - a.x) + (b.z - a.z) * (b.z - a.z));
			}

			int const cx0 = (int)floorf((fminf(a.x, b.x) - kOutlineReach) / kCell), cx1 = (int)floorf((fmaxf(a.x, b.x) + kOutlineReach) / kCell);
			int const cz0 = (int)floorf((fminf(a.z, b.z) - kOutlineReach) / kCell), cz1 = (int)floorf((fmaxf(a.z, b.z) + kOutlineReach) / kCell);

			for (int cz = cz0; cz <= cz1 && (cz1 - cz0) < 4096; cz++)
			{
				for (int cx = cx0; cx <= cx1 && (cx1 - cx0) < 4096; cx++)
				{
					outlineBy[keyOf(cx, cz)].push_back(index);
				}
			}
		}

		// every corner: its distance to the nearest edge of the outline listed in its square (all within kOutlineReach of it are)
		for (FloodSnowCorner &c : corners)
		{
			float best = kRimFar;
			auto const list = outlineBy.find(keyOf((int)floorf(c.x / kCell), (int)floorf(c.z / kCell)));

			if (list != outlineBy.end())
			{
				for (uint32_t const index : list->second)
				{
					FloodSnowCorner const &a = corners[outline[index].first], &b = corners[outline[index].second];
					float const d = DistanceToSegment(c.x, c.z, a.x, a.z, b.x, b.z);
					best = d < best ? d : best;
				}
			}

			c.v = best <= kOutlineReach ? best : kRimFar;
		}

		// a corner of the outline is on it exactly (no rounding in the sums above)
		for (std::pair<uint32_t, uint32_t> const &e : outline)
		{
			corners[e.first].v = 0.0f;
			corners[e.second].v = 0.0f;
		}
	}

	inline void BuildSnowGround(const FloodSnowModuleView &m, const FloodSnowFloorView *floors, int floorCount, const SnowCellFloors &inCell,
	                            SnowMesh *out, SnowFineStats *fine = nullptr, const SnowCutArea *cut = nullptr, std::vector<SnowRimSeg> *rimsOut = nullptr,
	                            std::vector<SnowSkirt> *skirtsOut = nullptr, bool wallsKeepHeight = true, bool waterSurface = false,
	                            std::vector<SnowRiser> *risersOut = nullptr)
	{
		if (!out || !ModuleIsSound(m) || (!m.snow && !m.water) || !m.floor || !floors || floorCount < 1 || floorCount > kFloodSnowMostFloors || !inCell.made
			|| inCell.start.size() != (size_t)m.cellsX * (size_t)m.cellsZ + 1
			|| (!inCell.laidStart.empty() && (inCell.laidStart.size() != inCell.start.size() || (size_t)inCell.laidStart.back() != inCell.laid.size())))
		{
			return;
		}

		// the corners made so far for the floor in the cell at hand, by where they lie (x and z to a quarter of a millimetre): see THE GROUND IS INDEXED above
		std::unordered_map<uint64_t, uint32_t> welded;

		const float size = (float)m.cellSize;
		SnowRims rims;
		SnowSlopeField slope;

		BuildSnowRims(m, floors, floorCount, inCell, &rims, cut ? &cut->edges : nullptr);
		MakeSnowSlopeField(m, floors, floorCount, &slope);
		const bool exact = CutIsExact(cut, floorCount);   // THE EXACT WAY: no flag, no mask: v is read straight

		// THE EXACT WAY'S PIECES SHARE THEIR CORNERS, with no grow (2026-12-22, the joint presentation's promise): each piece is cut to its cell's own square
		// (no 5 cm overlap with the next), a floor's corners are welded across all its cells (so the pieces either side of a cell's side have the same corner
		// there), and the corners that still lie on a neighbour's edge are given to that edge (CloseTJoins, at the end). With the overlap gone nothing is
		// drawn twice, and no white strip shows past a cover's exact edge. The map's way keeps its grow and its welding per cell, as it was
		const float grow = exact ? 0.0f : kSnowGrow;
		std::vector<std::unordered_map<uint64_t, uint32_t> > weldedByFloor(exact ? (size_t)floorCount : 0u);

		// THE EXACT WAY'S WELD ACROSS FLOORS (2026-12-22, asked in these words, relayed: "There should be zero green everywhere"; the thin green slivers on the
		// floor "look like cracks"). Two floors that meet along a shared edge (a seam) each made their own corner at the same place, and each corner was lifted
		// by its own numbers (its hold u, its distance to where the snow ends v). Where those differed, the snow tore open along the seam and its far side
		// showed through. So a corner of one floor is made ONE with another floor's corner at the same place (within 1 mm seen from above) when they lie at the
		// same height (within kSeamHeight: the same edge in 3D). The one corner keeps the higher height and the smaller hold (the steeper floor's; PlaceHold
		// gives both the same wherever both cells round the place have a floor); its v is measured later, from the mesh's own outline (SetOutlineDistances).
		// Two floors meeting at a step (more than kSeamHeight apart) are not made one here: JoinSteps joins their two edges with a skirt.
		// ONE FLOOR'S OWN CORNERS within 1 mm are made one the same way. Its weld by place (above) takes only the same place to a quarter of a millimetre,
		// and a corner on a cell's side is worked out by each of the two cells' clips: the two answers fell a hair either side of a quarter-millimetre
		// step often enough to leave two corners under 1 mm apart, neither on the other's edge (CloseTJoins takes none within 1 mm of an edge's end), so
		// the edges along the cell's side up to the next shared corner were open: a break 1 to 130 mm long (measured 2026-12-22 at the weld's first run).
		// The places are found through a grid of kPlaceCell squares (a corner within 1 mm of a square's side is looked for in the square beside it too)
		static const uint32_t kNoCorner = 0xFFFFFFFFu;
		static const float kPlaceCell = 4.0f;   // mm
		std::unordered_map<uint64_t, uint32_t> firstAtPlace;   // the first corner made in each square of the grid
		std::vector<uint32_t> nextAtPlace(exact ? out->corners.size() : 0u, kNoCorner);   // per corner: the next one made in the same square
		std::vector<int> madeByFloor(exact ? out->corners.size() : 0u, -1);   // per corner: the floor that made it; -1 once another floor's was made one with it
		auto const placeKey = [](int sx, int sz) -> uint64_t { return ((uint64_t)(uint32_t)sx << 32) | (uint64_t)(uint32_t)sz; };

		// The corner already made within 1 mm of (x, z) that this one (at height y) is made one with, or kNoCorner: the nearest in height, of this floor or another
		auto const seamCorner = [&](float x, float z, float y) -> uint32_t
		{
			int const sx = (int)floorf(x / kPlaceCell), sz = (int)floorf(z / kPlaceCell);
			int const fromX = x - (float)sx * kPlaceCell <= 1.0f ? sx - 1 : sx, toX = (float)(sx + 1) * kPlaceCell - x <= 1.0f ? sx + 1 : sx;
			int const fromZ = z - (float)sz * kPlaceCell <= 1.0f ? sz - 1 : sz, toZ = (float)(sz + 1) * kPlaceCell - z <= 1.0f ? sz + 1 : sz;
			uint32_t best = kNoCorner;
			float bestStep = 0.0f;

			for (int qz = fromZ; qz <= toZ; qz++)
			{
				for (int qx = fromX; qx <= toX; qx++)
				{
					auto const first = firstAtPlace.find(placeKey(qx, qz));

					for (uint32_t id = first == firstAtPlace.end() ? kNoCorner : first->second; id != kNoCorner; id = nextAtPlace[id])
					{
						FloodSnowCorner const &kept = out->corners[id];
						float const dx = kept.x - x, dz = kept.z - z, step = fabsf(kept.y - y);

						if (dx * dx + dz * dz > 1.0f || step > kSeamHeight)
						{
							continue;   // elsewhere, or a step (JoinSteps)
						}

						if (best == kNoCorner || step < bestStep)
						{
							best = id;
							bestStep = step;
						}
					}
				}
			}

			return best;
		};

		// ONE PLACE, ONE x AND z (the one water surface). The weld above makes two corners one only at one height; two floors at two heights that meet at a
		// place each kept their own corner there, and where a floor's corner lies a millimetre from a line of the cut, one floor kept its corner and the
		// next kept the cut's point: the riser between them then had its two ends a millimetre apart seen from above, and its side stood open as a
		// hairline as tall as the step. So a new corner of the water's mesh takes the x and z of the nearest corner already made within 1 mm of it seen
		// from above, at any height; corners over one another are then exactly over one another, and a riser's side stands straight up between them.
		// The corner already made within 1 mm of (x, z) seen from above, the nearest, or kNoCorner
		auto const placeCorner = [&](float x, float z) -> uint32_t
		{
			int const sx = (int)floorf(x / kPlaceCell), sz = (int)floorf(z / kPlaceCell);
			int const fromX = x - (float)sx * kPlaceCell <= 1.0f ? sx - 1 : sx, toX = (float)(sx + 1) * kPlaceCell - x <= 1.0f ? sx + 1 : sx;
			int const fromZ = z - (float)sz * kPlaceCell <= 1.0f ? sz - 1 : sz, toZ = (float)(sz + 1) * kPlaceCell - z <= 1.0f ? sz + 1 : sz;
			uint32_t best = kNoCorner;
			float bestApart = 0.0f;

			for (int qz = fromZ; qz <= toZ; qz++)
			{
				for (int qx = fromX; qx <= toX; qx++)
				{
					auto const first = firstAtPlace.find(placeKey(qx, qz));

					for (uint32_t id = first == firstAtPlace.end() ? kNoCorner : first->second; id != kNoCorner; id = nextAtPlace[id])
					{
						float const dx = out->corners[id].x - x, dz = out->corners[id].z - z, apart = dx * dx + dz * dz;

						if (apart <= 1.0f && (best == kNoCorner || apart < bestApart))
						{
							best = id;
							bestApart = apart;
						}
					}
				}
			}

			return best;
		};

		// WHERE THE FINE CUT IS NEEDED, the map's way (the exact way cuts every cell: below): only where the 1 m lift can jump, that is where "open to the sky" changes. A cell is cut when it or one of its
		// eight neighbours differs in the 1 m open map, or when its 25 cm open mask (with one subcell round it) is not all the same. Everywhere
		// else the snow lies the same over the whole metre, 1 m triangles carry it smoothly, and cutting them would only cost corners: cut over a
		// whole level the size of Stranded, the ground came to about 5.7 million corners, more than the card's buffer takes (kMostLayerCorners).
		// The snow's outer edges are cut too: a cell that a rim (a floor's end over a drop, BuildSnowRims) reaches, or a neighbour of one, so the bevel down
		// to where the snow ends, and the place where the balls' rope meets the snow, have the 25 cm pieces within about a metre of the edge.
		const bool rimsMade = rims.start.size() == (size_t)m.cellsX * (size_t)m.cellsZ + 1;

		// THE EXACT WAY CUTS EVERY CELL FINE (2026-12-22, asked of the pools' first look: "Other than the square puddle starts ... and being rounder I have little
		// complains"). A pool's outline is where its height, worked out at the corners and laid straight across each triangle, meets the floor; over a 1 m
		// triangle that outline was straight sides a metre long with sharp corners. At the fine cut's size (250 mm, -rendersnowcutsize) every pool is drawn
		// with sides a quarter as long. The pools grow anywhere the snow lies, so every cell is cut (the caps above still hold; the log says the cost)
		auto needsFineCut = [&m, &rims, rimsMade, exact](int cx, int cz) -> bool
		{
			if (exact || !m.open)
			{
				return true;
			}

			const uint8_t mine = m.open[(size_t)cz * (size_t)m.cellsX + (size_t)cx] ? 1 : 0;

			for (int dz = -1; dz <= 1; dz++)
			{
				for (int dx = -1; dx <= 1; dx++)
				{
					const int nx = cx + dx, nz = cz + dz;

					if (nx < 0 || nz < 0 || nx >= m.cellsX || nz >= m.cellsZ)
					{
						continue;
					}

					const size_t nearCell = (size_t)nz * (size_t)m.cellsX + (size_t)nx;

					if ((m.open[nearCell] ? 1 : 0) != mine)
					{
						return true;
					}

					if (rimsMade && rims.start[nearCell + 1] > rims.start[nearCell])
					{
						return true;   // a rim (an outer edge) within about a metre
					}
				}
			}

			if (m.openFine && m.fine > 0 && m.fine <= 16)
			{
				const int rowLength = m.cellsX * m.fine, rows = m.cellsZ * m.fine;
				const int sx0 = cx * m.fine - 1, sz0 = cz * m.fine - 1, sx1 = (cx + 1) * m.fine, sz1 = (cz + 1) * m.fine;
				int seen = -1;

				for (int sz = sz0; sz <= sz1; sz++)
				{
					for (int sx = sx0; sx <= sx1; sx++)
					{
						if (sx < 0 || sz < 0 || sx >= rowLength || sz >= rows)
						{
							continue;
						}

						const int value = m.openFine[(size_t)sz * (size_t)rowLength + (size_t)sx] ? 1 : 0;

						if (seen >= 0 && value != seen)
						{
							return true;
						}

						seen = value;
					}
				}
			}

			return false;
		};

		// the floors to lay in each cell: with the cut every floor whose box meets it (`laid`, MakeSnowCellFloors says why), else the map's list
		std::vector<int> const &toLayStart = CellFloorsToLayStart(inCell);
		std::vector<int> const &toLay = CellFloorsToLay(inCell);

		for (int cz = 0; cz < m.cellsZ; cz++)
		{
			for (int cx = 0; cx < m.cellsX; cx++)
			{
				const size_t at = (size_t)cz * (size_t)m.cellsX + (size_t)cx;
				const float x0 = (float)m.originX + (float)cx * size;
				const float z0 = (float)m.originZ + (float)cz * size;

				for (int k = toLayStart[at]; k < toLayStart[at + 1]; k++)
				{
					const int fi = toLay[(size_t)k];

					if (fi < 0 || fi >= floorCount)
					{
						continue;
					}

					const FloodSnowFloorView &f = floors[fi];

					// the floor's polygons to lay snow on: its outline, or (the exact way, and a roof or beam lies over it) the convex pieces left of it
					std::vector<SnowPoly> sources;

					if (exact && cut->cut[(size_t)fi])
					{
						for (int pi = cut->start[(size_t)fi]; pi < cut->start[(size_t)fi + 1]; pi++)
						{
							sources.push_back(cut->pieces[(size_t)pi]);
						}
					}
					else
					{
						SnowPoly whole = {};

						whole.n = f.corners < kFloodSnowMostCorners ? f.corners : kFloodSnowMostCorners;

						for (int c = 0; c < whole.n; c++)
						{
							whole.x[c] = (float)f.x[c];
							whole.z[c] = (float)f.z[c];
						}

						sources.push_back(whole);
					}

					for (SnowPoly const &source : sources)
					{
					float px[16], pz[16];
					int n = source.n < 15 ? source.n : 15;

					for (int c = 0; c < n; c++)
					{
						px[c] = source.x[c];
						pz[c] = source.z[c];
					}

					// the map's way: grown kSnowGrow and cut to the cell grown as much on every side, so the next cell's pieces, cut the same way, overlap them
					// by that much and no hairline crack is left where their corners along the shared side don't line up (the stencil keeps the overlap from
					// drawing twice). The exact way: no grow, cut to the cell's own square; its pieces share their corners (see THE EXACT WAY'S PIECES above)
					if (!exact)
					{
						GrowFloor(px, pz, n, kSnowGrow);
					}

					n = ClipToSquare(px, pz, n, x0 - grow, z0 - grow, size + 2.0f * grow);

					if (n < 3)
					{
						continue;
					}

					// THE SHOULDER'S BANDS: a piece beside a rim of its own ground is cut into bands parallel to it (kShoulderRows from it, inward, on the floor's
					// side), so the lift can follow the shoulder's curve; every corner then carries its distance to the nearest rim (RimDistance).
					// THE ONE WATER SURFACE HAS NO BANDS: water has no shoulder (its outline pulls nothing down), and the bands were most of its corners beside
					// every floor's end (a 6 m platform: 1,674 corners with them, 650 without)
					std::vector<SnowPoly> pieces(1);

					pieces[0].n = n;
					memcpy(pieces[0].x, px, sizeof(float) * (size_t)n);
					memcpy(pieces[0].z, pz, sizeof(float) * (size_t)n);

					{
						float cx0 = 0.0f, cz0 = 0.0f;

						for (int c = 0; c < n; c++)
						{
							cx0 += px[c];
							cz0 += pz[c];
						}

						cx0 /= (float)n;
						cz0 /= (float)n;

						int cutAlong = 0;

						for (int r = rims.start[at]; !waterSurface && r < rims.start[at + 1] && cutAlong < kMostRimsAPiece; r++)
						{
							const SnowRimSeg &g = rims.segs[(size_t)rims.list[(size_t)r]];

							if (!RimIsOfThisGround(floors, g, f, cx0, cz0) || DistanceToSegment(cx0, cz0, g.ax, g.az, g.bx, g.bz) > size)
							{
								continue;
							}

							const float ex = g.bx - g.ax, ez = g.bz - g.az;
							const float length = sqrtf(ex * ex + ez * ez);

							if (length < 1.0f)
							{
								continue;
							}

							// the line's unit normal, pointing from the rim into the floor (toward the piece's middle)
							float lx = -ez / length, lz = ex / length;

							if (lx * (cx0 - g.ax) + lz * (cz0 - g.az) < 0.0f)
							{
								lx = -lx;
								lz = -lz;
							}

							const float base = lx * g.ax + lz * g.az;

							for (float const row : kShoulderRows)
							{
								std::vector<SnowPoly> cuts;

								for (SnowPoly const &piece : pieces)
								{
									SnowPoly below, above;

									if (!CutPoly(piece, lx, lz, base + row, &below, &above))
									{
										cuts.push_back(piece);
										continue;
									}

									if (below.n >= 3)
									{
										cuts.push_back(below);
									}

									if (above.n >= 3)
									{
										cuts.push_back(above);
									}
								}

								pieces.swap(cuts);
							}

							cutAlong++;
						}
					}

					// THE FINE CUT, over the whole map: every piece is cut along the world's lines at multiples of kFineCell, both ways (capped, see above)
					bool fineCut = false;

					if (kFineCut && !needsFineCut(cx, cz))
					{
						if (fine)
						{
							fine->smoothPieces++;
						}
					}
					else if (kFineCut)
					{
						if ((int)out->corners.size() > Grid().fineVertices || (int)out->indices.size() > Grid().fineIndices)
						{
							if (fine)
							{
								fine->refusedCorners = true;
							}
						}
						else
						{
							std::vector<SnowPoly> cutPieces = pieces;
							bool refused = false;

							for (int axis = 0; axis < 2 && !refused; axis++)
							{
								float lowest = 1e30f, highest = -1e30f;

								for (int c = 0; c < n; c++)
								{
									const float at2 = axis == 0 ? px[c] : pz[c];
									lowest = at2 < lowest ? at2 : lowest;
									highest = at2 > highest ? at2 : highest;
								}

								const int first = (int)floorf(lowest / Grid().cell) + 1, last = (int)floorf(highest / Grid().cell);

								for (int line = first; line <= last && !refused; line++)
								{
									std::vector<SnowPoly> next;

									for (SnowPoly const &piece : cutPieces)
									{
										SnowPoly below, above;

										if (!CutPoly(piece, axis == 0 ? 1.0f : 0.0f, axis == 0 ? 0.0f : 1.0f, (float)line * Grid().cell, &below, &above))
										{
											next.push_back(piece);
											continue;
										}

										if (below.n >= 3)
										{
											next.push_back(below);
										}

										if (above.n >= 3)
										{
											next.push_back(above);
										}
									}

									cutPieces.swap(next);
									refused = (int)cutPieces.size() > Grid().finePieces;
								}
							}

							if (refused)
							{
								if (fine)
								{
									fine->refusedPieces++;
								}
							}
							else
							{
								if (fine)
								{
									fine->cutPieces++;
									fine->madePieces += (int)cutPieces.size();
								}

								pieces.swap(cutPieces);
								fineCut = true;
							}
						}
					}

					// this floor in this cell: the map's way welds its corners among themselves only (a new floor or a new cell starts afresh); the exact way
					// welds them with the floor's corners in every cell, so a cell's side has one corner where its two pieces meet
					std::unordered_map<uint64_t, uint32_t> &weldInto = exact ? weldedByFloor[(size_t)fi] : welded;

					if (!exact)
					{
						welded.clear();
					}

					for (SnowPoly const &piece : pieces)
					{
						if (piece.n < 3 || piece.n > kMostPoly)
						{
							continue;
						}

						// the caps: a piece that would pass either is not made (counted); the ground made so far is still drawn
						if (out->corners.size() + (size_t)piece.n > (size_t)Grid().groundVertices || out->indices.size() + 3u * (size_t)(piece.n - 2) > (size_t)Grid().groundIndices)
						{
							if (fine)
							{
								fine->droppedPieces++;
							}

							continue;
						}

						uint32_t ids[kMostPoly];

						for (int c = 0; c < piece.n; c++)
						{
							// where it lies, to a quarter of a millimetre, as the key (both halves kept to 32 bits; a level is far smaller than 500 km)
							const int32_t qx = (int32_t)lroundf(piece.x[c] * 4.0f), qz = (int32_t)lroundf(piece.z[c] * 4.0f);
							const uint64_t key = ((uint64_t)(uint32_t)qx << 32) | (uint64_t)(uint32_t)qz;
							auto const found = weldInto.find(key);

							if (found != weldInto.end())
							{
								ids[c] = found->second;

								if (fine)
								{
									fine->weldedAway++;
#ifdef _DEBUG
									// the check that welding changes nothing: the copy, made in full, must match the corner kept in every value (a mismatch is a
									// bug in this builder, counted for the log, never averaged away)
									FloodSnowCorner copy = SnowGroundCorner(m, floors, floorCount, f, piece.x[c], piece.z[c]);
									copy.v = exact ? kRimFar : RimDistance(rims, floors, f, at, piece.x[c], piece.z[c]) + (fineCut ? kFineFlag : 0.0f);

									if (!FloorIsRock(f))
									{
										SnowSlopeAt(slope, m, piece.x[c], piece.z[c], &copy.downX, &copy.downZ);
									}

									FloodSnowCorner const &kept = out->corners[found->second];
									// (a corner another floor's was made one with keeps the place's own numbers only: its height, hold and v are the pair's, see above)
									bool const stillOwn = !exact || madeByFloor[found->second] == fi;

									if ((stillOwn && (fabsf(copy.y - kept.y) > 1.0f || fabsf(copy.u - kept.u) > 0.01f || fabsf(copy.v - kept.v) > 1.0f)) || fabsf(copy.depth - kept.depth) > 0.0001f
									    || fabsf(copy.extra - kept.extra) > 0.0001f || fabsf(copy.downX - kept.downX) > 1.0f || fabsf(copy.downZ - kept.downZ) > 1.0f)
									{
										fine->weldMismatches++;
									}
#endif
								}

								continue;
							}

							FloodSnowCorner corner = SnowGroundCorner(m, floors, floorCount, f, piece.x[c], piece.z[c]);
							// (the exact way's v is measured from the mesh's own outline once it is whole: SetOutlineDistances; kRimFar until then)
							corner.v = exact ? kRimFar : RimDistance(rims, floors, f, at, piece.x[c], piece.z[c]) + (fineCut ? kFineFlag : 0.0f);

							if (!FloorIsRock(f))
							{
								SnowSlopeAt(slope, m, piece.x[c], piece.z[c], &corner.downX, &corner.downZ);   // the smooth slope for the light (a rock's face keeps its own: the field is the cells')
							}


							// the exact way: made one with another floor's corner at this place, on the same edge (THE EXACT WAY'S WELD ACROSS FLOORS above)
							if (exact)
							{
								if (waterSurface)
								{
									uint32_t const place = placeCorner(corner.x, corner.z);   // (ONE PLACE, ONE x AND z, above)

									if (place != kNoCorner)
									{
										corner.x = out->corners[place].x;
										corner.z = out->corners[place].z;
									}
								}

								uint32_t const into = seamCorner(corner.x, corner.z, corner.y);

								if (into != kNoCorner)
								{
									FloodSnowCorner &kept = out->corners[into];
									bool const ownFloor = madeByFloor[into] == fi;

									if (fine)
									{
										fine->weldedAcrossFloors += ownFloor ? 0 : 1;
										fine->weldedWithinMm += ownFloor ? 1 : 0;
									}

									kept.y = corner.y < kept.y ? corner.y : kept.y;   // the higher (above is less y), within kSeamHeight
									kept.u = corner.u < kept.u ? corner.u : kept.u;
									madeByFloor[into] = ownFloor ? fi : -1;
									ids[c] = into;
									weldInto.emplace(key, into);
									continue;
								}
							}

							ids[c] = (uint32_t)out->corners.size();
							out->corners.push_back(corner);

							// (THE ROCK, MEASURED: this corner's height, as the plane gave it, against its own face)
							if (fine && FloorIsRock(f))
							{
								float highest = 0.0f, lowest = 0.0f;
								float const off = OffItsFace(f, corner.y + kLiftOffFloor, &highest, &lowest);

								fine->rockCorners++;

								if (off > kRockOffMm)
								{
									float const row[7] = { off, (float)fi, corner.x, corner.y, corner.z, highest, lowest };
									fine->rockOffMade++;
									KeepWorst(&fine->rockMadeWorst[0][0], SnowFineStats::kRockWorst, 7, row);
								}
							}
							weldInto.emplace(key, ids[c]);

							if (exact)
							{
								// its place in the grid, for the other floors' corners to find (THE EXACT WAY'S WELD ACROSS FLOORS above)
								uint64_t const place = placeKey((int)floorf(corner.x / kPlaceCell), (int)floorf(corner.z / kPlaceCell));
								auto const first = firstAtPlace.find(place);
								nextAtPlace.push_back(first == firstAtPlace.end() ? kNoCorner : first->second);
								madeByFloor.push_back(fi);
								firstAtPlace[place] = ids[c];
							}
						}

						if (waterSurface)
						{
							// (by the corners as the mesh keeps them: a corner made one with another lies where that one does)
							float keptX[kMostPoly], keptZ[kMostPoly];

							for (int c = 0; c < piece.n; c++)
							{
								keptX[c] = out->corners[ids[c]].x;
								keptZ[c] = out->corners[ids[c]].z;
							}

							TrianglesWithNoFlatOne(keptX, keptZ, ids, piece.n, &out->indices);
							continue;
						}

						for (int c = 2; c < piece.n; c++)
						{
							out->indices.push_back(ids[0]);
							out->indices.push_back(ids[c - 1]);
							out->indices.push_back(ids[c]);
						}
					}
					}   // the floor's polygons
				}
			}
		}

		// the exact way: the corners lying on a neighbour piece's edge given to that edge (CloseTJoins); then the steps joined by skirts, the last stitch of
		// any edge two pieces failed to share, and every corner's v measured from the mesh's own outline (THE STEPS AND THE OUTLINE, above). With
		// wallsKeepHeight, the snow keeps its height at the foot of a wall at least kWallHidesSnowFrom tall (the wall feet found with the cut)
		if (exact)
		{
			DropCollapsedTriangles(out);   // (the weld within 1 mm can make two corners of one triangle one)
			CloseTJoins(out, fine);
			// THE ONE WATER SURFACE (waterSurface; water_corner_places.h says what it is): a step of ANY height is joined, since the water goes on down it; and the
			// outline pulls nothing down: no distance to it is measured, so every corner keeps kRimFar. A brink gets its face, a riser closes a step, a wall's foot
			// keeps its height, and flat water ends by its own depth; an edge the weld missed is then a hairline, not a groove down to the floor. The snow's
			// ground is made exactly as it was
			// (risersOut, for the water alone: the steps' pairs are handed out and get no triangle here; SnowRiser says why)
			JoinSteps(out, fine, madeByFloor, skirtsOut, waterSurface ? kNoMostDrop : kRimDrop, waterSurface ? risersOut : nullptr);
			StitchOpenEdges(out, fine, waterSurface ? risersOut : nullptr);

			if (!waterSurface)
			{
				SetOutlineDistances(out, fine, wallsKeepHeight ? &cut->walls : nullptr, kWallHidesSnowFrom);
			}

			// THE ROCK, MEASURED in the finished mesh (SnowFineStats says what): the rock's corners again, and the triangles that reach off a rock's face
			if (fine)
			{
				auto const rockOf = [&](uint32_t corner) -> int
				{
					int const made = corner < madeByFloor.size() ? madeByFloor[corner] : -1;
					return made >= 0 && made < floorCount && FloorIsRock(floors[made]) ? made : -1;
				};

				for (uint32_t c = 0; c < (uint32_t)out->corners.size(); c++)
				{
					int const rock = rockOf(c);

					if (rock >= 0)
					{
						FloodSnowCorner const &at = out->corners[c];
						float highest = 0.0f, lowest = 0.0f;
						float const off = OffItsFace(floors[rock], at.y + kLiftOffFloor, &highest, &lowest);

						if (off > kRockOffMm)
						{
							float const row[7] = { off, (float)rock, at.x, at.y, at.z, highest, lowest };
							fine->rockOffAtEnd++;
							KeepWorst(&fine->rockEndWorst[0][0], SnowFineStats::kRockWorst, 7, row);
						}
					}
				}

				for (size_t t = 0; t + 2 < out->indices.size(); t += 3)
				{
					uint32_t const i[3] = { out->indices[t], out->indices[t + 1], out->indices[t + 2] };

					if (i[0] >= out->corners.size() || i[1] >= out->corners.size() || i[2] >= out->corners.size())
					{
						continue;
					}

					int const rocks[3] = { rockOf(i[0]), rockOf(i[1]), rockOf(i[2]) };
					bool const anyRock = rocks[0] >= 0 || rocks[1] >= 0 || rocks[2] >= 0;
					bool const oneFace = rocks[0] >= 0 && rocks[0] == rocks[1] && rocks[1] == rocks[2];
					FloodSnowCorner const &a = out->corners[i[0]], &b = out->corners[i[1]], &c = out->corners[i[2]];
					float const top = a.y < b.y ? (a.y < c.y ? a.y : c.y) : (b.y < c.y ? b.y : c.y), bottom = a.y > b.y ? (a.y > c.y ? a.y : c.y) : (b.y > c.y ? b.y : c.y);

					if (anyRock && !oneFace && bottom - top > kRockSpanMm)
					{
						float const row[10] = { bottom - top, a.x, a.y, a.z, b.x, b.y, b.z, c.x, c.y, c.z };
						fine->rockSpanTriangles++;
						KeepWorst(&fine->rockSpanWorst[0][0], SnowFineStats::kRockWorst, 10, row);
					}
				}
			}
		}

		if (rimsOut)
		{
			*rimsOut = rims.segs;   // every rim the ground used, the floors' own and the cover edges, for whoever puts something along the snow's end
		}
	}
	// ---- THE CORNICES: SNOW OVER A ROOF'S OR A LEDGE'S EDGE (added 2026-12-22 for the AvP port; the snow at edges of the plan's MVP2, "small overhangs"; the first
	// drapes, a coarse profile of six points with a flat hang down the face, stood along a roof's edge as stacked boxy slabs, so this takes their place) ----
	//
	// Along every real lip (the build-up's edges: where a cell's ground drops more than a step to the next), a rounded overhang that goes on from the roof's snow: it
	// starts back on the high side at the ground snow's own top, runs level out of the roof's surface, bends over the lip in a half-ellipse nose and comes back under it.
	// Made ONCE, as a fixed row of points across the edge, finely cut (kDrapeBack points back on the roof, then kDrapeArc points round the arc) and in short pieces along
	// the lip; the vertex shader (floodSnowCornice.vsh) reads the snow from the map's picture and puts each point on the curve and gives it its normal, so the cornice
	// grows with the snow on the roof and nothing is remade. The pixel shader (floodSnowCornice.psh) lights it round; its underside is a smooth curl, with nothing cut out of it.
	// The corner carries: x, y, z = its place on the lip's line at the lip's height; u = below 0, a point back on the roof (minus its share of the way back, so -1 is the
	// far one); from 0 up, how far round the arc it is, 0 to 1; v = how far the ground falls at the lip, mm (0 to 2000); depth = how far down the face under the lip may
	// go, mm (the face's own height; 0 where nothing stands under the lip); extra = the taper at the stretch's ends (0 at a lone end, 1 from a little in, 1 all along where
	// another lip carries on), plus 2 where a wall stands right under the lip; downX, downZ = the way out over the lip (a unit vector).

	static const int kDrapeMostAlong = 40;     // the most pieces along one lip's stretch
	static const float kDrapePiece = 125.0f;   // mm: about how long a piece is along the lip, so the nose follows the snow's spots and its normals read as round
	static const int kDrapeBack = 3;           // the points back on the roof, from the far one to just behind the lip (the far one is shader's kBack, 250 mm, back)
	static const int kDrapeArc = 13;           // the points round the arc, from where it leaves the roof (0) to the underside's end (1): 12 steps of 15 degrees
	static const int kDrapeProfile = kDrapeBack + kDrapeArc;

	static const float kDrapeLeastCornice = 450.0f;   // mm: the least drop under a lip for a cornice. A step in the ground is no overhang: at less than about half a metre the ground snow just ramps over it (the cornice's size grows from nothing here to full at 80 cm: floodSnowCornice.vsh)
	static const float kDrapeLeastDrop = 150.0f;   // mm: how far apart the two floors must be at a lip for it to be an edge, not a slope running on

	// The floor of the cell at world (x, z) in map m, if it has one that faces up (else null)
	inline const FloodSnowFloorView *CellFloorAt(const FloodSnowSource &src, const FloodSnowModuleView &m, float x, float z)
	{
		if (!m.floor || !src.floors || m.cellSize <= 0 || m.cellsX < 1 || m.cellsZ < 1)
		{
			return nullptr;
		}

		const int cx = (int)floorf((x - (float)m.originX) / (float)m.cellSize);
		const int cz = (int)floorf((z - (float)m.originZ) / (float)m.cellSize);

		if (cx < 0 || cz < 0 || cx >= m.cellsX || cz >= m.cellsZ)
		{
			return nullptr;
		}

		const int fi = m.floor[(size_t)cz * (size_t)m.cellsX + (size_t)cx];

		if (fi < 0 || fi >= src.floorCount || !FloorFacesUp(src.floors[fi]))
		{
			return nullptr;
		}

		return &src.floors[fi];
	}

	// Is lip e a real edge (the ground parts there), not a steep slope running on? Its high and low cells' floors are read at the lip's middle. *drop (if not null)
	// is how far the ground falls there, in mm: the two floors' difference, or the lip's own foot where nothing lies under the lip in this map (an edge over the open)
	inline bool LipIsRealEdge(const FloodSnowSource &src, const FloodSnowModuleView &m, const FloodSnowEdgeView &e, float nx, float nz, float *drop = nullptr)
	{
		if (drop)
		{
			*drop = 0.0f;
		}

		const float half = (float)m.cellSize * 0.5f;
		const FloodSnowFloorView *high = CellFloorAt(src, m, (float)e.x - nx * half, (float)e.z - nz * half);
		const FloodSnowFloorView *low = CellFloorAt(src, m, (float)e.x + nx * half, (float)e.z + nz * half);

		if (!high)
		{
			return false;   // no floor on the high side to hold the snow
		}

		if (!low)
		{
			if (drop)
			{
				// no floor of this map on the low side: the lip's own foot (the build-up's footY) says how far it falls; with none (a foot not under the lip), a full edge
				*drop = e.footY > e.lipY ? (float)(e.footY - e.lipY) : 1000.0f;
			}

			return true;   // nothing under it in this map: a roof's or a ledge's edge over the open
		}

		const float fall = FloorPlaneY(*low, (float)e.x, (float)e.z) - FloorPlaneY(*high, (float)e.x, (float)e.z);   // y grows down

		if (drop)
		{
			*drop = fall;
		}

		return fall >= kDrapeLeastDrop;
	}

	// What lip j of map mi gets: kLipNone (not a lip of this map), kLipSlope (not a real edge: a slope running on), kLipLowStep (a step too low for a cornice), or
	// kLipCornice. For the last, *nxOut and *nzOut are the way out over the lip (a unit vector) and *dropOut how far the ground falls there, mm.
	enum { kLipNone = 0, kLipSlope, kLipLowStep, kLipCornice };

	inline int LipCornice(const FloodSnowSource &src, int mi, int j, float *nxOut, float *nzOut, float *dropOut)
	{
		const FloodSnowEdgeView &e = src.edges[j];

		if (e.module != mi || e.module < 0 || e.module >= src.count || e.width < 10 || e.width > 100000)
		{
			return kLipNone;
		}

		float nx = (float)e.nx * 0.001f;
		float nz = (float)e.nz * 0.001f;
		const float length = sqrtf(nx * nx + nz * nz);

		if (length < 0.5f || length > 1.5f)
		{
			return kLipNone;
		}

		nx /= length;
		nz /= length;

		// ONLY A REAL EDGE: the build-up marks a lip wherever the next cell's ground is more than a step lower, and on a steep slope that is every cell. There the two
		// cells' floors meet at the lip and the ground runs on, so a lip of snow there would stand as a ledge every metre down the slope. So the two floors are read at the
		// lip itself: a cornice only where they part there by kDrapeLeastDrop or more (or no floor lies on the low side in this map: a roof's edge over the open).
		float drop = 0.0f;

		if (!LipIsRealEdge(src, src.modules[e.module], e, nx, nz, &drop))
		{
			return kLipSlope;
		}

		// how far the ground falls here: the floors' difference, or the lip's own foot, and at least the face's height where a wall stands under it. A step under
		// kDrapeLeastCornice is no overhang: the ground snow ramps over it and the lip gets no cornice
		const float room = e.flush != 0 ? (float)(e.footY - e.lipY) : 0.0f;

		drop = drop < room ? room : drop;
		drop = drop < 0.0f ? 0.0f : (drop > 2000.0f ? 2000.0f : drop);

		if (drop < kDrapeLeastCornice)
		{
			return kLipLowStep;
		}

		*nxOut = nx;
		*nzOut = nz;
		*dropOut = drop;
		return kLipCornice;
	}

	// Does another lip that gets a cornice carry on from this one's end? (about the same height, not facing the other way, and an end of its own within 30 cm of this end.
	// That takes in the lips along a straight edge AND the steps of an edge that runs on a slant, where a lip of the grid turns a corner every cell.) A cornice that has no
	// lip to carry on to tapers away at that end, so it does not stop short as a cut roll; where one does carry on, its size is the same function of the world's place, so
	// the two meet with no seam. end: -1 the start of the stretch, 1 its far end
	inline bool LipCarriesOn(const FloodSnowSource &src, int mi, int self, float tx, float tz, float nx, float nz, int end)
	{
		const FloodSnowEdgeView &e = src.edges[self];
		const float endX = (float)e.x + tx * (float)end * (float)e.width * 0.5f;
		const float endZ = (float)e.z + tz * (float)end * (float)e.width * 0.5f;

		for (int j = 0; j < src.edgeCount; j++)
		{
			const FloodSnowEdgeView &o = src.edges[j];
			float ox = 0.0f, oz = 0.0f, oDrop = 0.0f;

			if (j == self || o.module != mi)
			{
				continue;
			}

			const float dy = (float)(o.lipY - e.lipY);

			if (dy > 200.0f || dy < -200.0f || LipCornice(src, mi, j, &ox, &oz, &oDrop) != kLipCornice || ox * nx + oz * nz < -0.3f)
			{
				continue;
			}

			// the ends of the other stretch, along its own line
			const float otx = -oz;
			const float otz = ox;

			for (int side = -1; side <= 1; side += 2)
			{
				const float dx = (float)o.x + otx * (float)side * (float)o.width * 0.5f - endX;
				const float dz = (float)o.z + otz * (float)side * (float)o.width * 0.5f - endZ;

				if (dx * dx + dz * dz < 300.0f * 300.0f)
				{
					return true;
				}
			}
		}

		return false;
	}

	// the drapes of map mi's lips; counts, for the log, the lips draped and those passed as slopes running on (either count may be null)
	inline void BuildSnowDrapes(const FloodSnowSource &src, int mi, std::vector<FloodSnowCorner> *out, int *draped, int *slopes)
	{
		if (!src.edges || src.edgeCount < 1 || src.edgeCount > kFloodSnowMostEdges || !src.modules)
		{
			return;
		}

		for (int i = 0; i < src.edgeCount; i++)
		{
			const FloodSnowEdgeView &e = src.edges[i];
			float nx = 0.0f, nz = 0.0f, drop = 0.0f;
			const int got = LipCornice(src, mi, i, &nx, &nz, &drop);

			if (got == kLipNone)
			{
				continue;
			}

			if (got != kLipCornice)
			{
				if (slopes)
				{
					(*slopes)++;   // a slope running on, or a step the ground snow ramps over
				}

				continue;
			}

			if (draped)
			{
				(*draped)++;
			}

			// along the lip (across n), its half width grown a little so two lips' drapes meet, in pieces of about kDrapePiece
			const float tx = -nz;
			const float tz = nx;
			const float half = (float)e.width * 0.5f + 25.0f;
			int along = (int)((float)e.width / kDrapePiece + 0.5f);
			along = along < 1 ? 1 : (along > kDrapeMostAlong ? kDrapeMostAlong : along);

			// the face under the lip, and how far down it the snow may hang (the face's own height, at most 2 m)
			const bool face = e.flush != 0;
			float room = face ? (float)(e.footY - e.lipY) : 0.0f;
			room = room < 0.0f ? 0.0f : (room > 2000.0f ? 2000.0f : room);

			// whether each end of the stretch has a lip to carry on to
			const bool carriesLow = LipCarriesOn(src, mi, i, tx, tz, nx, nz, -1);
			const bool carriesHigh = LipCarriesOn(src, mi, i, tx, tz, nx, nz, 1);
			const float taperLength = (float)e.width * 0.5f < 500.0f ? (float)e.width * 0.5f : 500.0f;

			// the places in the row across the edge: back on the roof (u below 0), then round the arc (u from 0 to 1)
			float place[kDrapeProfile];

			for (int p = 0; p < kDrapeBack; p++)
			{
				place[p] = -1.0f + (float)p / (float)kDrapeBack;
			}

			for (int p = 0; p < kDrapeArc; p++)
			{
				place[kDrapeBack + p] = (float)p / (float)(kDrapeArc - 1);
			}

			FloodSnowCorner grid[kDrapeMostAlong + 1][kDrapeProfile];

			for (int a = 0; a <= along; a++)
			{
				const float side = -half + 2.0f * half * (float)a / (float)along;

				for (int p = 0; p < kDrapeProfile; p++)
				{
					FloodSnowCorner &c = grid[a][p];
					c.x = (float)e.x + tx * side;
					c.z = (float)e.z + tz * side;
					c.y = (float)e.lipY - kLiftOffFloor;
					c.u = place[p];
					c.v = drop;

					// the taper at a lone end, 0 at the end itself to 1 a taper's length in (smoothly); 1 along a stretch that carries on
					const float fromLow = carriesLow ? 1.0f : (side + half - 25.0f) / taperLength;
					const float fromHigh = carriesHigh ? 1.0f : (half - 25.0f - side) / taperLength;
					float taper = fromLow < fromHigh ? fromLow : fromHigh;
					taper = taper < 0.0f ? 0.0f : (taper > 1.0f ? 1.0f : taper);
					taper = taper * taper * (3.0f - 2.0f * taper);
					c.depth = room;
					c.extra = taper + (face ? 2.0f : 0.0f);
					c.downX = nx;
					c.downZ = nz;
				}
			}

			for (int a = 0; a < along; a++)
			{
				for (int p = 0; p < kDrapeProfile - 1; p++)
				{
					out->push_back(grid[a][p]);
					out->push_back(grid[a + 1][p]);
					out->push_back(grid[a][p + 1]);
					out->push_back(grid[a + 1][p]);
					out->push_back(grid[a + 1][p + 1]);
					out->push_back(grid[a][p + 1]);
				}
			}
		}
	}

}

// The maps, as the build-up code keeps them (flood_snow_source.cpp); null when there are none
const FloodSnowSource *FloodSnow_Source();

#endif   // FLOOD_SNOW_VIEW_H
