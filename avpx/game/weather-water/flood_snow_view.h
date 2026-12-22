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

	// ---- THE SNOW AS SPOTS THAT GROW AND JOIN (added 2026-12-22 for the AvP port; his words, relayed: "the snow should build up multiple little spots
	// that grow/join with others dynamically, like water flowing will, and covering the ground", and "should already have some extra depth before they
	// fully cover") ----
	//
	// HOW. A fixed noise lies over the whole world (three sizes added: about 3 m, 1.2 m and 0.5 m), a number from 0 to 1 at every place. The snow at a
	// place shows only where its depth, as a share of kSnowCoversAt, is over the noise there. So the places where the noise is lowest are white first, as
	// small spots; as the depth rises more places pass, and the spots grow and join until the ground is covered. Each spot is a MOUND: it stands up from
	// its own edge by how far the depth is over the noise there, so it has thickness before it covers, and it is lit by its own slope.
	// Near the eye (kSnowFineReach) the ground is cut into squares of a quarter of a cell (25 cm) so the spots and mounds are round; further off a cell is
	// drawn whole, its corners still spotted. The depth between cells is blended (each corner reads the four cells round it), so nothing steps at a cell's
	// edge. A cell draws EVERY floor that lies in it at its own ground's height, not only the one its line landed on, so no strip goes bare where two of
	// the level's polygons meet inside a cell.
	// The corner carries: depth = how much of it is covered, 0 to 1 (the pixel shader's alpha); extra = 1 (the snow); downX, downZ = the floor's slope (the
	// pixel shader takes the mound's own slope from the drawn surface, for the light).

	static const float kSnowCoversAt = 120.0f;      // mm of snow at which every place is covered (the full depth is 300)
	static const float kSnowFineReach = 20000.0f;   // mm: cells this near the eye are cut into quarter cells (each map is made again every few frames while it snows)
	static const float kSnowMoundHeight = 1.6f;     // a spot's middle stands this many times the snow's depth over the floor
	static const float kSameGround = 600.0f;        // mm: a floor this near a cell's own ground (at the cell's middle) is drawn in it
	static const float kSnowGrow = 15.0f;           // mm: each floor is grown outward this much in its own plane, so a crack or a small step between two of the
	                                                // level's polygons (his words: "imperfections on the underlying geometry show as gaps") is covered; white on white, the overlap does not show

	// A number from 0 to 1 for each whole-numbered place, always the same (no table, so the same on every machine)
	inline float SpotLattice(int32_t x, int32_t z)
	{
		uint32_t h = (uint32_t)x * 374761393u + (uint32_t)z * 668265263u;
		h = (h ^ (h >> 13)) * 1274126177u;
		h ^= h >> 16;
		return (float)(h & 0xFFFFu) / 65535.0f;
	}

	// Smooth value noise between the whole-numbered places
	inline float SpotValueNoise(float x, float z)
	{
		const float fx = floorf(x);
		const float fz = floorf(z);
		const int32_t ix = (int32_t)fx;
		const int32_t iz = (int32_t)fz;
		float tx = x - fx;
		float tz = z - fz;
		tx = tx * tx * (3.0f - 2.0f * tx);
		tz = tz * tz * (3.0f - 2.0f * tz);
		const float a = SpotLattice(ix, iz);
		const float b = SpotLattice(ix + 1, iz);
		const float c = SpotLattice(ix, iz + 1);
		const float d = SpotLattice(ix + 1, iz + 1);
		return (a + (b - a) * tx) + ((c + (d - c) * tx) - (a + (b - a) * tx)) * tz;
	}

	// The world's fixed snow noise at (x, z) in mm: three sizes added, stretched to fill 0 to 1 (the sum crowds the middle)
	inline float SpotNoise(float x, float z)
	{
		const float n = 0.55f * SpotValueNoise(x / 3000.0f, z / 3000.0f) + 0.30f * SpotValueNoise(x / 1200.0f + 17.3f, z / 1200.0f + 5.1f)
		              + 0.15f * SpotValueNoise(x / 500.0f + 3.7f, z / 500.0f + 11.9f);
		const float s = (n - 0.2f) / 0.6f;
		return s < 0.0f ? 0.0f : (s > 1.0f ? 1.0f : s);
	}

	inline float FloorPlaneY(const FloodSnowFloorView &f, float x, float z);

	// THE MAPS AS ONE (his words: "spots should show across two texture if they fall in between, the maps should be connected/one thing"). The snow's
	// depth at a world place, from WHICHEVER map has an open cell there on a floor at the same ground (within kSameGround of groundY): the module's own
	// map first, then the modules whose maps touch it (`touching`). So the depth blends across a module's border as it does inside a map, and a spot that
	// falls on the border goes on into the next module. -1 when no map has a snow place there.
	inline float SnowDepthAtPlace(const FloodSnowSource &src, int mi, const std::vector<int> &touching, float x, float z, float groundY)
	{
		for (int k = -1; k < (int)touching.size(); k++)
		{
			const int at = k < 0 ? mi : touching[(size_t)k];

			if (at < 0 || at >= src.count)
			{
				continue;
			}

			const FloodSnowModuleView &m = src.modules[at];

			if (!m.snow || !m.open || !m.floor || m.cellSize <= 0)
			{
				continue;
			}

			const int cx = (int)floorf((x - (float)m.originX) / (float)m.cellSize);
			const int cz = (int)floorf((z - (float)m.originZ) / (float)m.cellSize);

			if (cx < 0 || cz < 0 || cx >= m.cellsX || cz >= m.cellsZ)
			{
				continue;
			}

			const size_t cell = (size_t)cz * (size_t)m.cellsX + (size_t)cx;
			const int fi = m.floor[cell];

			if (!m.open[cell] || fi < 0 || fi >= src.floorCount)
			{
				continue;
			}

			if (fabsf(FloorPlaneY(src.floors[fi], x, z) - groundY) <= kSameGround)
			{
				return (float)m.snow[cell];
			}
		}

		return -1.0f;
	}

	// The depth at (x, z), blended from the four places, one cell apart, whose middles are round it, each read from whichever map holds it (above); a
	// place no map holds takes the depth of `own`
	inline float SnowDepthAt(const FloodSnowSource &src, int mi, const std::vector<int> &touching, float own, float x, float z, float groundY)
	{
		const FloodSnowModuleView &m = src.modules[mi];
		const float size = (float)m.cellSize;
		const float gx = (x - (float)m.originX) / size - 0.5f;
		const float gz = (z - (float)m.originZ) / size - 0.5f;
		const float fx = floorf(gx);
		const float fz = floorf(gz);
		const float tx = gx - fx;
		const float tz = gz - fz;
		const float wx = (float)m.originX + (fx + 0.5f) * size;   // the middle of the low-x, low-z one of the four
		const float wz = (float)m.originZ + (fz + 0.5f) * size;
		float d[4] = { SnowDepthAtPlace(src, mi, touching, wx, wz, groundY), SnowDepthAtPlace(src, mi, touching, wx + size, wz, groundY),
		               SnowDepthAtPlace(src, mi, touching, wx, wz + size, groundY), SnowDepthAtPlace(src, mi, touching, wx + size, wz + size, groundY) };

		for (int k = 0; k < 4; k++)
		{
			if (d[k] < 0.0f)
			{
				d[k] = own;
			}
		}

		return (d[0] + (d[1] - d[0]) * tx) + ((d[2] + (d[3] - d[2]) * tx) - (d[0] + (d[1] - d[0]) * tx)) * tz;
	}

	// How much shows (0 to 1) and how high the snow's top stands over its floor (mm) at a place with this depth and this noise
	inline void SnowSpotAt(float depth, float noise, float *cover, float *height)
	{
		float fill = depth / kSnowCoversAt;
		fill = fill < 0.0f ? 0.0f : (fill > 1.0f ? 1.0f : fill);
		const float over = fill * 1.2f - noise;   // over 0: this place is in a spot
		float c = (over + 0.06f) / 0.12f;          // a soft edge 0.12 wide
		c = c < 0.0f ? 0.0f : (c > 1.0f ? 1.0f : c);
		c = c * c * (3.0f - 2.0f * c);
		float mound = over / 0.3f;                 // 0 at the spot's edge, 1 well inside it
		mound = mound < 0.0f ? 0.0f : (mound > 1.0f ? 1.0f : mound);
		*cover = c;
		*height = depth * kSnowMoundHeight * mound;
	}

	// Which floors lie in each cell of one map, made once (the level does not change): a floor is in a cell when its outline's box meets the cell's square
	// and, at the cell's middle, its plane is within kSameGround of the plane of the floor the cell's own line landed on
	struct SnowCellFloors
	{
		bool made = false;
		int cellsX = 0, cellsZ = 0, originX = 0, originZ = 0, floorCount = 0;   // the map and floors it was made for (another level: made again)
		std::vector<int> start;   // cellsX * cellsZ + 1: cell i's floors are list[start[i] .. start[i + 1])
		std::vector<int> list;
	};

	inline float FloorPlaneY(const FloodSnowFloorView &f, float x, float z)
	{
		const float fy = (float)f.faceY;
		return (float)f.y[0] - (float)f.faceX / fy * (x - (float)f.x[0]) - (float)f.faceZ / fy * (z - (float)f.z[0]);
	}

	inline bool FloorFacesUp(const FloodSnowFloorView &f)
	{
		return f.corners >= 3 && f.corners <= kFloodSnowMostCorners && f.faceY <= -100 && f.faceY >= -1000;
	}

	inline void MakeSnowCellFloors(const FloodSnowModuleView &m, const FloodSnowFloorView *floors, int floorCount, SnowCellFloors *out)
	{
		const size_t cells = (size_t)m.cellsX * (size_t)m.cellsZ;
		std::vector<std::vector<int>> per(cells);
		const float size = (float)m.cellSize;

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
					const int own = m.floor[at];

					if (!m.open[at] || own < 0 || own >= floorCount || !FloorFacesUp(floors[own]))
					{
						continue;
					}

					const float mx = (float)m.originX + ((float)cx + 0.5f) * size;
					const float mz = (float)m.originZ + ((float)cz + 0.5f) * size;

					if (fabsf(FloorPlaneY(f, mx, mz) - FloorPlaneY(floors[own], mx, mz)) <= kSameGround)
					{
						per[at].push_back(fi);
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
		out->cellsX = m.cellsX;
		out->cellsZ = m.cellsZ;
		out->originX = m.originX;
		out->originZ = m.originZ;
		out->floorCount = floorCount;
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

	// THE LEVEL'S LIGHT ON THE SNOW (his words, relayed: "can the snow shader get lighting? It's hard to see right now without being lit, just a big
	// white field", and no shadows from the snow). `light` holds, for each cell of map m, the level's light at that cell's ground, 0 to 1 (the renderer
	// fills it from the game's own lights); this blends it between the four cells round (x, z), as the depth is blended, so a pool of light has no steps.
	// No light given (null, or the wrong size): 1, the snow as bright as before.
	inline float SnowLightAt(const FloodSnowModuleView &m, const std::vector<float> *light, float x, float z)
	{
		if (!light || light->size() != (size_t)m.cellsX * (size_t)m.cellsZ || m.cellSize <= 0)
		{
			return 1.0f;
		}

		const float size = (float)m.cellSize;
		const float gx = (x - (float)m.originX) / size - 0.5f;
		const float gz = (z - (float)m.originZ) / size - 0.5f;
		const float fx = floorf(gx);
		const float fz = floorf(gz);
		const float tx = gx - fx;
		const float tz = gz - fz;
		float l[4];

		for (int k = 0; k < 4; k++)
		{
			int cx = (int)fx + (k & 1);
			int cz = (int)fz + (k >> 1);
			cx = cx < 0 ? 0 : (cx >= m.cellsX ? m.cellsX - 1 : cx);
			cz = cz < 0 ? 0 : (cz >= m.cellsZ ? m.cellsZ - 1 : cz);
			l[k] = (*light)[(size_t)cz * (size_t)m.cellsX + (size_t)cx];
		}

		return (l[0] + (l[1] - l[0]) * tx) + ((l[2] + (l[3] - l[2]) * tx) - (l[0] + (l[1] - l[0]) * tx)) * tz;
	}

	// One corner of the snow: on floor f at (x, z), with the blended depth, the noise, the spot and the mound. The mound's slope is not worked out here
	// (it would take the noise twice more at every corner, and every map is made again every few frames while it snows): the pixel shader takes it from
	// the drawn surface itself. downX, downZ carry the floor's own slope.
	inline FloodSnowCorner SnowCorner(const FloodSnowSource &src, int mi, const std::vector<int> &touching, float own, const FloodSnowFloorView &f, float x, float z,
	                                  const std::vector<float> *light)
	{
		float cover, height;
		SnowSpotAt(SnowDepthAt(src, mi, touching, own, x, z, FloorPlaneY(f, x, z)), SpotNoise(x, z), &cover, &height);

		const float fy = (float)f.faceY;
		const float slopeX = -(float)f.faceX / fy;   // the floor's change of y along x, per mm (y grows down)
		const float slopeZ = -(float)f.faceZ / fy;

		FloodSnowCorner c;
		c.x = x;
		c.z = z;
		c.y = FloorPlaneY(f, x, z) - height - kLiftOffFloor;   // above the floor is less y
		c.u = x * 0.001f;
		c.v = z * 0.001f;
		c.depth = cover;
		c.extra = SnowLightAt(src.modules[mi], light, x, z);   // the level's light here, 0 to 1 (the snow's own layer number is not needed: only the snow uses this shader)
		c.downX = slopeX * 1000.0f;   // the floor's change of y over a metre
		c.downZ = slopeZ * 1000.0f;
		return c;
	}

	// The modules whose maps touch or overlap module mi's (its box, one cell wider all round): where the depth across its border is read
	inline void MakeSnowNear(const FloodSnowSource &src, int mi, std::vector<int> *touching)
	{
		touching->clear();
		const FloodSnowModuleView &m = src.modules[mi];
		const long long ax0 = (long long)m.originX - m.cellSize, az0 = (long long)m.originZ - m.cellSize;
		const long long ax1 = (long long)m.originX + (long long)m.cellsX * m.cellSize + m.cellSize;
		const long long az1 = (long long)m.originZ + (long long)m.cellsZ * m.cellSize + m.cellSize;

		for (int k = 0; k < src.count; k++)
		{
			const FloodSnowModuleView &n = src.modules[k];

			if (k == mi || !ModuleIsSound(n))
			{
				continue;
			}

			const long long bx1 = (long long)n.originX + (long long)n.cellsX * n.cellSize;
			const long long bz1 = (long long)n.originZ + (long long)n.cellsZ * n.cellSize;

			if (n.originX <= ax1 && bx1 >= ax0 && n.originZ <= az1 && bz1 >= az0)
			{
				touching->push_back(k);
			}
		}
	}

	// The snow of module mi as spots: see the top of this part. touching: the modules whose maps touch it (MakeSnowNear). nearX, nearZ: the eye's place, for
	// which cells are cut finer.
	inline void BuildSnowSpots(const FloodSnowSource &src, int mi, const std::vector<int> &touching, const SnowCellFloors &inCell, float nearX, float nearZ,
	                           const std::vector<float> *light, std::vector<FloodSnowCorner> *out)
	{
		if (mi < 0 || mi >= src.count || !src.modules)
		{
			return;
		}

		const FloodSnowModuleView &m = src.modules[mi];
		const FloodSnowFloorView *floors = src.floors;
		const int floorCount = src.floorCount;

		if (!ModuleIsSound(m) || !m.snow || !m.floor || !floors || floorCount < 1 || floorCount > kFloodSnowMostFloors || !inCell.made
			|| inCell.start.size() != (size_t)m.cellsX * (size_t)m.cellsZ + 1)
		{
			return;
		}

		const float size = (float)m.cellSize;

		for (int cz = 0; cz < m.cellsZ; cz++)
		{
			for (int cx = 0; cx < m.cellsX; cx++)
			{
				const size_t at = (size_t)cz * (size_t)m.cellsX + (size_t)cx;
				const float own = (float)m.snow[at];

				// a thin cell is still drawn: a spot from a deeper neighbour may reach into it (the corners say how much shows; a triangle with
				// nothing showing is left out below)
				if (!m.open[at] || m.floor[at] < 0)
				{
					continue;
				}

				const float x0 = (float)m.originX + (float)cx * size;
				const float z0 = (float)m.originZ + (float)cz * size;
				const float dx = x0 + size * 0.5f - nearX;
				const float dz = z0 + size * 0.5f - nearZ;
				const int cuts = (dx * dx + dz * dz < kSnowFineReach * kSnowFineReach) ? 4 : 1;
				const float piece = size / (float)cuts;

				for (int k = inCell.start[at]; k < inCell.start[at + 1]; k++)
				{
					const int fi = inCell.list[(size_t)k];

					if (fi < 0 || fi >= floorCount)
					{
						continue;
					}

					const FloodSnowFloorView &f = floors[fi];

					for (int sz = 0; sz < cuts; sz++)
					{
						for (int sx = 0; sx < cuts; sx++)
						{
							float px[16], pz[16];
							int n = f.corners;

							for (int c = 0; c < n; c++)
							{
								px[c] = (float)f.x[c];
								pz[c] = (float)f.z[c];
							}

							GrowFloor(px, pz, n, kSnowGrow);
							n = ClipToSquare(px, pz, n, x0 + (float)sx * piece, z0 + (float)sz * piece, piece);

							if (n < 3)
							{
								continue;
							}

							FloodSnowCorner first = SnowCorner(src, mi, touching, own, f, px[0], pz[0], light);
							FloodSnowCorner previous = SnowCorner(src, mi, touching, own, f, px[1], pz[1], light);

							for (int c = 2; c < n; c++)
							{
								FloodSnowCorner now = SnowCorner(src, mi, touching, own, f, px[c], pz[c], light);

								if (first.depth > 0.0f || previous.depth > 0.0f || now.depth > 0.0f)
								{
									out->push_back(first);
									out->push_back(previous);
									out->push_back(now);
								}

								previous = now;
							}
						}
					}
				}
			}
		}
	}
}

// The maps, as the build-up code keeps them (flood_snow_source.cpp); null when there are none
const FloodSnowSource *FloodSnow_Source();

#endif   // FLOOD_SNOW_VIEW_H
