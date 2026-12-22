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

#include <vector>

// Caps: more than these is refused (nothing drawn), never half drawn
static const int kFloodSnowMostModules = 1024;
static const int kFloodSnowMostCellsAside = 512;
static const int kFloodSnowMostEdges = 4096;
static const int kFloodSnowMostFloors = 1 << 20;
static const int kFloodSnowMostCorners = 8;   // a floor polygon's most corners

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
	const int32_t *floor;        // per cell: its place in the source's floors, or -1 for none
	unsigned version;            // changes when the depths change, so the corners are made again only then
};

// A floor polygon of the level, in world mm: the corners go round it, and it faces the way (faceX, faceY, faceZ) says, in 1/1000 (flat ground: 0, -1000, 0)
struct FloodSnowFloorView
{
	int module;                  // the place in the source's modules of the map whose cells landed on it
	int corners;                 // 3 to kFloodSnowMostCorners
	int x[kFloodSnowMostCorners], y[kFloodSnowMostCorners], z[kFloodSnowMostCorners];
	int faceX, faceY, faceZ;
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

struct FloodSnowSource
{
	int count;
	const FloodSnowModuleView *modules;
	int edgeCount;
	const FloodSnowEdgeView *edges;
	int floorCount;
	const FloodSnowFloorView *floors;
	double time;                 // the clock, in seconds
	bool flood;                  // draw the flood layer
	bool snow;                   // draw the snow layer
};

// A corner of what is drawn: where, and what the pixel shader needs. 12 bytes of place, 16 of texture 0 (u and v in metres of world, the depth in mm,
// a layer's own number), 8 of texture 1 (which way is downhill and how steep, as x and z)
struct FloodSnowCorner
{
	float x, y, z;
	float u, v, depth, extra;
	float downX, downZ;
};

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
}

// The maps, as the build-up code keeps them (flood_snow_source.cpp); null when there are none
const FloodSnowSource *FloodSnow_Source();

#endif   // FLOOD_SNOW_VIEW_H
