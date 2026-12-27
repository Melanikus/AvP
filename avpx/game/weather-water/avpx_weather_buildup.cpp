// See avpx_weather_buildup.h: the build-up maps of the rain and snow proof, made at the level's start from the roof maps and filled each frame.
// Written 2026-12-22 by Melanikus for the AvP port.

#include "3dc.h"
#include "module.h"
#include "logstring.h"

#include "alien_ways_level.h"
#include "alien_ways_map.h"
#include "avpx_data.h"
#include "avpx_rain_roofs.h"
#include "avpx_rain_world.h"
#include "avpx_weather_ask.h"
#include "avpx_weather_buildup.h"
#include "card_material.h"   // the card build-up's material, snow or water: the steps' numbers
#include "sky_volumes.h"   // AvPxSkyLevelPolygons: the level with its doors shut, read by the build-up as by the volumes and the cut
#include "rock_bodies.h"   // which rock-rule faces are a boulder's (the ground's) and which a cliff's (walls)
#include "module_lid.h"    // a module's lid, and which modules can have one
#include "avpx_rain_doors.h"   // AvPxRainDoors::kMost: the doors a level's weather follows
#include "flood_snow_view.h"   // kFloodSnowMostCellsAside: the most cells a side the drawing (and so the card) takes
#include "snow_card.h"   // AvPxSnowCard_On: whether the card is stepped too, so the trails send it their presses
#include "snow_cover.h"   // AvPxSnowCover_Cut: water on the card needs the cut
#include "snow_tint.h"    // AvPxSnowProbe: -rendersnowprobe=x,z, the place the water twin's log looks round when it is given, and the walls left in the air near it
#include "water_under_cover.h"   // the table of neighbours when a cell has a ground under its cover
#include "water_taps.h"          // the water sources and drains a run asked: their cells and what each is sent
#include "water_column.h"        // the column of water drawn from each source to its floor: where each stands, from what laying the taps found
#include "water_floor_sheets.h"  // sheets by floors: every floor under a cell, its part and its sheet (counted at the level's start, for the log)
#include "sha256_stream.h"       // the map's sum, a developer's measure (AvPxBuildUp_MapSumAsked)

#include "strategy_def.h"   // the characters that leave prints: the active strategy blocks
#include "dynblock.h"
#include "gamedef.h"        // Player
#include "inline.h"         // RotateVector: an object's shape turned as it lies

#include "platform_time.h"   // Platform_Ticks: the log's times

#include <algorithm>
#include <climits>
#include <cmath>
#include <cstdio>   // snprintf: the map's sum in hex
#include <deque>
#include <map>
#include <set>
#include <string>

#include "real_numbers.h"   // IsNaN: a number told to be a none by its bits (the game is built with /fp:fast, where no comparison is promised to catch one)

std::vector<AvPxBuildUpModule> AvPxBuildUpModules;
std::vector<AvPxBuildUpLip> AvPxBuildUpLips;
std::vector<AvPxBuildUpFloor> AvPxBuildUpFloors;
std::vector<AvPxBuildUpWall> AvPxBuildUpWalls;
std::vector<AvPxBuildUpRock> AvPxBuildUpRocks;
std::vector<AvPxBuildUpWallTop> AvPxBuildUpWallTops;
std::vector<AvPxBuildUpBareFace> AvPxBuildUpBareFaces;

// the walls' top edges by the map's 1 m cells seen from above (THE STACKED FACES makes it with them), and the map's corner and cell it was made on
struct WallTopsMapPlace
{
	double originX, originZ, cell;
};

static std::map<std::pair<long long, long long>, std::vector<uint32_t>> &WallTopsInCell()
{
	static std::map<std::pair<long long, long long>, std::vector<uint32_t>> inCell;
	return inCell;
}

static WallTopsMapPlace &WallTopsPlace()
{
	static WallTopsMapPlace place = { 0.0, 0.0, 0.0 };
	return place;
}

// the listed rocks' faces (AvPxBuildUpRocks) by the same cells, made with the wall tops': each face in every cell its box touches (AvPxBuildUp_RockNear looks there)
static std::map<std::pair<long long, long long>, std::vector<uint32_t>> &RocksInCell()
{
	static std::map<std::pair<long long, long long>, std::vector<uint32_t>> inCell;
	return inCell;
}
AvPxTrailMap AvPxTrail;
std::vector<AvPxSnowBall> AvPxSnowBalls;
std::vector<AvPxSnowStretch> AvPxSnowStretches;
unsigned AvPxSnowBallsVersion = 0;
std::vector<AvPxBuildUpDoorBox> AvPxBuildUpDoorBoxes;
int AvPxBuildUpLayers = kAvPxBuildUpNone;
double AvPxBuildUpTime = 0.0;
AvPxBuildUpCard AvPxBuildUpCardInputs;

namespace
{
	double const kGravity = 9810.0;          // world units (mm) per second per second
	double subStep = AvPxCardMaterial_Numbers(kAvPxCardMaterialSnow).stepSeconds;   // the build-up moves in steps of this many seconds, whatever the frame rate (the material's: card_material.h; set at the level's start)
	double const kFloodSpread = 0.12;        // the share of a surface difference that moves to a neighbour in one step (4 neighbours: stable below 0.25)
	int cardMaterialKind = kAvPxCardMaterialSnow;   // which material this level's card build-up has (card_material.h): snow unless water was asked for and could be had
	double waterRainMmPerHour = 0.0;         // the water's own rain this level (card_material.h; 0: the build-up's own full-depth rate)
	long long levelLeastY = 1, levelMostY = 0;   // the level's own lowest and highest corner, of every polygon the map is made from (least over most: none yet); the card's inputs carry it
	bool waterMaterial = false;              // the card's material is water this level (card_material.h): snow's machinery for the card (its maps, inputs and ground pass); the processor steps neither flood nor snow for it
	double const kOverLip = 0.35;            // the share of a high cell's water that goes over each of its lips in one step
	long long const kMostMapReads = 1LL << 26;   // the other maps read while the neighbours are found, for the whole make (Tao 3: a hostile level of many
	                                             // thin modules costs no more than this at its load); past it a border cell finds no neighbour
	int mostSubSteps = AvPxCardMaterial_Numbers(kAvPxCardMaterialSnow).mostSteps;   // a long frame (a load, a pause) moves at most this many steps, so it never stalls

	// What one step holds that the readers don't need: the depths in fractions of a unit, and what is still falling off each lip
	struct Falling
	{
		double arrives;   // AvPxBuildUpTime when it lands
		double water, snow;
	};

	// snow that fell off a lip this step, landing on its low cell once every lip has given its own (StepNow)
	struct SnowLanding
	{
		int module, cell;
		double snow;
	};

	std::vector<SnowLanding> landings;

	std::vector<std::vector<double> > waterDepth, snowDepth;   // per module, per cell
	std::vector<std::vector<float> > snowShare;               // per module, per cell: how much of the snowfall lands there (0.5 to 1.5), fixed
	std::vector<std::vector<float> > snowCap;                 // per module, per cell: the most snow it holds (more in a drift against a wall)
	std::vector<std::vector<float> > relief;                  // per module, per cell: the ground's small unevenness for the water, -50 to +50 units, fixed
	double const kSnowSpreadAtAMetre = 0.02;   // the share of a depth difference a thicker cell passes to a thinner neighbour in one step, with 1 m cells:
	                                           // the spots grow and join. Finer cells pass more, so the spots grow as fast in metres (held under 0.25: stable)
	double kSnowSpread = 0.02;
	double meanSnow = 0.0, meanWater = 0.0;   // over the open cells, after each step: the depth of a floor with no cell near it

	// How wide a face is, across the way out of it (ox, oz), in world units
	double FaceWidth(AlienWaysPolygon const &p, double ox, double oz)
	{
		double low = 0.0, high = 0.0;

		for (int i = 0; i < p.corners; i++)
		{
			double const along = -oz * p.x[i] + ox * p.z[i];
			low = i == 0 ? along : std::min(low, along);
			high = i == 0 ? along : std::max(high, along);
		}

		return high - low;
	}

	// A number from 0 to 1 for a whole-number place, always the same for the same place (a hash: no game state, the same on every machine)
	double Hash01(long long i, long long j)
	{
		unsigned long long h = (unsigned long long)i * 0x9E3779B97F4A7C15ULL ^ (unsigned long long)j * 0xC2B2AE3D27D4EB4FULL;
		h ^= h >> 31;
		h *= 0xBF58476D1CE4E5B9ULL;
		h ^= h >> 29;
		return (double)(h >> 11) / (double)(1ULL << 53);
	}

	// A smooth noise from 0 to 1 over the world's x, z, with bumps about size units apart (corners hashed, blended smoothly between them)
	double Smooth01(double x, double z, double size)
	{
		double const u = x / size, v = z / size;
		long long const i = (long long)std::floor(u), j = (long long)std::floor(v);
		double fu = u - (double)i, fv = v - (double)j;
		fu = fu * fu * (3.0 - 2.0 * fu);
		fv = fv * fv * (3.0 - 2.0 * fv);
		double const a = Hash01(i, j), b = Hash01(i + 1, j), c = Hash01(i, j + 1), d = Hash01(i + 1, j + 1);
		return (a + (b - a) * fu) + ((c + (d - c) * fu) - (a + (b - a) * fu)) * fv;
	}

	// SPOTS THAT GROW AND JOIN (2026-12-22: the snow builds up as many little spots that grow and join, not one even sheet): how much
	// of the snowfall lands on a cell, from a fixed noise of the world's x, z (bumps about 4 m and 1.5 m apart), 0.5 to 1.5 times the even share. The
	// world's own place decides it, so two modules side by side agree at their border
	float SnowShareAt(double x, double z)
	{
		double const n = 0.65 * Smooth01(x, z, 4000.0) + 0.35 * Smooth01(x + 7919.0, z - 3571.0, 1500.0);
		return (float)(0.5 + n);
	}
	std::vector<std::deque<Falling> > falling;               // per lip

	// Two cells of different maps side by side within a step: water runs between them as between two cells of one map
	struct Link
	{
		int m1, c1, m2, c2;
	};

	std::vector<Link> links;
	double rate = 0.0;                                       // depth added each second (full depth in 3600 / N seconds)
	double owed = 0.0;                                       // seconds not yet stepped

	// The way a polygon faces (Newell's sum over its corners), made unit; zero if it has no area
	void FaceOf(AlienWaysPolygon const &p, double n[3])
	{
		n[0] = n[1] = n[2] = 0.0;

		for (int i = 0; i < p.corners; i++)
		{
			int const j = (i + 1) % p.corners;
			n[0] += (double)(p.y[i] - p.y[j]) * (double)(p.z[i] + p.z[j]);
			n[1] += (double)(p.z[i] - p.z[j]) * (double)(p.x[i] + p.x[j]);
			n[2] += (double)(p.x[i] - p.x[j]) * (double)(p.y[i] + p.y[j]);
		}

		double const length = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);

		if (length > 0.0)
		{
			n[0] /= length;
			n[1] /= length;
			n[2] /= length;
		}
	}

	// Whether the point (x, z) is inside the polygon as seen from above (its corners' x and z)
	bool InsideFromAbove(AlienWaysPolygon const &p, double x, double z)
	{
		bool inside = false;

		for (int i = 0, j = p.corners - 1; i < p.corners; j = i++)
		{
			double const zi = p.z[i], zj = p.z[j], xi = p.x[i], xj = p.x[j];

			if ((zi > z) != (zj > z) && x < (xj - xi) * (z - zi) / (zj - zi) + xi)
			{
				inside = !inside;
			}
		}

		return inside;
	}

	// Where a line from start along way (unit) first meets the polygon, as a distance, or -1. The polygon's plane is met, then the point is
	// tested inside it, seen along the axis the polygon faces most
	double LineMeets(AlienWaysPolygon const &p, double const start[3], double const way[3])
	{
		double n[3];
		FaceOf(p, n);
		double const across = n[0] * way[0] + n[1] * way[1] + n[2] * way[2];

		if (std::fabs(across) < 1e-6)
		{
			return -1.0;
		}

		double const t = (n[0] * (p.x[0] - start[0]) + n[1] * (p.y[0] - start[1]) + n[2] * (p.z[0] - start[2])) / across;

		if (t < 0.0)
		{
			return -1.0;
		}

		double const hit[3] = { start[0] + way[0] * t, start[1] + way[1] * t, start[2] + way[2] * t };
		int const drop = std::fabs(n[0]) >= std::fabs(n[1]) && std::fabs(n[0]) >= std::fabs(n[2]) ? 0 : (std::fabs(n[1]) >= std::fabs(n[2]) ? 1 : 2);
		int const a = drop == 0 ? 1 : 0, b = drop == 2 ? 1 : 2;
		bool inside = false;

		for (int i = 0, j = p.corners - 1; i < p.corners; j = i++)
		{
			double const ci[3] = { (double)p.x[i], (double)p.y[i], (double)p.z[i] };
			double const cj[3] = { (double)p.x[j], (double)p.y[j], (double)p.z[j] };

			if ((ci[b] > hit[b]) != (cj[b] > hit[b]) && hit[a] < (cj[a] - ci[a]) * (hit[b] - ci[b]) / (cj[b] - ci[b]) + ci[a])
			{
				inside = !inside;
			}
		}

		return inside ? t : -1.0;
	}

	// The polygons near each cell of one map: each polygon is put in every cell its box covers, seen from above
	void Bucket(std::vector<AlienWaysPolygon> const &polygons, AvPxBuildUpModule const &m, std::vector<std::vector<int> > *buckets)
	{
		buckets->assign((size_t)m.cellsX * (size_t)m.cellsZ, std::vector<int>());

		for (size_t k = 0; k < polygons.size(); k++)
		{
			AlienWaysPolygon const &p = polygons[k];

			if (p.corners < 3 || p.corners > kAlienWaysMostCorners || p.invisible)
			{
				continue;
			}

			int xLow = p.x[0], xHigh = p.x[0], zLow = p.z[0], zHigh = p.z[0];

			for (int i = 1; i < p.corners; i++)
			{
				xLow = std::min(xLow, p.x[i]);
				xHigh = std::max(xHigh, p.x[i]);
				zLow = std::min(zLow, p.z[i]);
				zHigh = std::max(zHigh, p.z[i]);
			}

			int const cx0 = std::max(0, (int)std::floor((double)(xLow - m.originX) / m.cellSize));
			int const cx1 = std::min(m.cellsX - 1, (int)std::floor((double)(xHigh - m.originX) / m.cellSize));
			int const cz0 = std::max(0, (int)std::floor((double)(zLow - m.originZ) / m.cellSize));
			int const cz1 = std::min(m.cellsZ - 1, (int)std::floor((double)(zHigh - m.originZ) / m.cellSize));

			for (int cz = cz0; cz <= cz1; cz++)
			{
				for (int cx = cx0; cx <= cx1; cx++)
				{
					(*buckets)[(size_t)cz * (size_t)m.cellsX + (size_t)cx].push_back((int)k);
				}
			}
		}
	}

	// The floor an open cell's line landed on: the polygon facing up whose plane is at the cell's stop under its middle, and the way it faces. Its
	// place in polygons, or -1 when the line met none there (it fell to the module's bottom: no floor, so the cell holds nothing)
	int FacingAt(std::vector<AlienWaysPolygon> const &polygons, std::vector<int> const &nearby, double x, double z, double groundY, int16_t face[3], bool *fromBelow)
	{
		face[0] = 0;
		face[1] = -1000;
		face[2] = 0;

		if (fromBelow)
		{
			*fromBelow = false;
		}

		// The roof map's own rule (avpx_rain_roofs.cpp RoofsMake, FROM THE SKY): the first face met is the landing, whichever way it faces, so a face
		// down there is the back of a one-sided roof (drawn only from below) and holds snow on its top all the same. A face up wins at the same height
		// (a slab's top), as the roof map has it
		int found = -1;
		bool foundUp = false;

		for (int k : nearby)
		{
			AlienWaysPolygon const &p = polygons[(size_t)k];

			if (p.invisible || AlienWays_KindOf(p.up) == kAlienWaysWall || !InsideFromAbove(p, x, z))
			{
				continue;
			}

			double n[3];
			FaceOf(p, n);

			if (std::fabs(n[1]) < 1e-6)
			{
				continue;
			}

			double const y = p.y[0] - (n[0] * (x - p.x[0]) + n[2] * (z - p.z[0])) / n[1];
			bool const up = p.up > 0.0f;

			if (std::fabs(y - groundY) <= 3.0 && (found < 0 || (up && !foundUp)))
			{
				double const s = n[1] > 0.0 ? -1.0 : 1.0;   // the way out of its top side: y < 0 (y grows down)
				face[0] = (int16_t)std::lround(s * n[0] * 1000.0);
				face[1] = (int16_t)std::lround(s * n[1] * 1000.0);
				face[2] = (int16_t)std::lround(s * n[2] * 1000.0);
				found = k;
				foundUp = up;
			}
		}

		if (found >= 0 && fromBelow)
		{
			*fromBelow = !foundUp;
		}

		return found;
	}
}

float AvPxBuildUp_DepthAt(int floor, double x, double z, int layer)
{
	// The floor's own height over (x, z), from the plane of its corners (Newell's sum, as FaceOf)
	if (floor < 0 || (size_t)floor >= AvPxBuildUpFloors.size())
	{
		return 0.0f;
	}

	AvPxBuildUpFloor const &f = AvPxBuildUpFloors[(size_t)floor];
	double n[3] = { 0.0, 0.0, 0.0 };

	for (int i = 0; i < f.corners; i++)
	{
		int const j = (i + 1) % f.corners;
		n[0] += (double)(f.y[i] - f.y[j]) * (double)(f.z[i] + f.z[j]);
		n[1] += (double)(f.z[i] - f.z[j]) * (double)(f.x[i] + f.x[j]);
		n[2] += (double)(f.x[i] - f.x[j]) * (double)(f.y[i] + f.y[j]);
	}

	if (std::fabs(n[1]) < 1e-9)
	{
		return 0.0f;
	}

	double const floorY = f.y[0] - (n[0] * (x - f.x[0]) + n[2] * (z - f.z[0])) / n[1];

	// THE DEPTH BELONGS TO THE CELLS, not to a floor: the cell under the point, whichever floor its line landed on, when its ground is within a
	// step of this floor's height there (a spot runs across two floors that meet). A FLOOR IS NEVER BARE FOR WANT OF A CELL: when the cell under it
	// isn't one, the nearest that is, in squares out to kReach cells, and past those the mean depth of every open cell
	int const kReach = 6;

	for (AvPxBuildUpModule const &m : AvPxBuildUpModules)
	{
		int const cx0 = (int)std::floor((x - m.originX) / m.cellSize), cz0 = (int)std::floor((z - m.originZ) / m.cellSize);

		for (int ring = 0; ring <= kReach; ring++)
		{
			long long bestDistance = -1;
			size_t best = 0;

			for (int dz = -ring; dz <= ring; dz++)
			{
				for (int dx = -ring; dx <= ring; dx++)
				{
					if (std::max(std::abs(dx), std::abs(dz)) != ring)
					{
						continue;   // only the square's rim: the inside was read at a smaller ring
					}

					int const cx = cx0 + dx, cz = cz0 + dz;

					if (cx < 0 || cz < 0 || cx >= m.cellsX || cz >= m.cellsZ)
					{
						continue;
					}

					size_t const c = (size_t)cz * (size_t)m.cellsX + (size_t)cx;
					long long const distance = (long long)dx * dx + (long long)dz * dz;

					if (m.open[c] && std::fabs((double)m.groundY[c] - floorY) <= kAvPxBuildUpStep && (bestDistance < 0 || distance < bestDistance))
					{
						bestDistance = distance;
						best = c;
					}
				}
			}

			if (bestDistance >= 0)
			{
				return (float)((layer & kAvPxBuildUpSnow) ? m.snow[best] : m.water[best]);
			}
		}
	}

	return (float)((layer & kAvPxBuildUpSnow) ? meanSnow : meanWater);
}

namespace
{
	// A CELL WHOSE LINE SLIPPED THROUGH A CRACK. The roof map drops its line at the cell's exact middle and tests each polygon with a strict crossing
	// count; where triangulated ground has an edge or a corner right under that middle, both triangles sharing it can each be missed by a rounding
	// hair, and the line falls to the box's bottom though the ground is plainly there (a checker of bare cells). This drops the line again a few
	// units off the middle and takes the first face it meets from lineStart down to the box's bottom: a floor, or the back of a one-sided roof; a face
	// up wins at the same height. Its place in polygons, with its height, its facing and fromBelow; -1 when it meets nothing there either
	// A MODULE'S LID (2026-12-22): a flat face looking down that lies on the box top of a module the level's own record makes rain, over this point. A level
	// closes some modules with one (kens-co-op's bunker modules have one each, 14 m over the roof), and from the sky it was met first: the snow went on the lid,
	// not on the roof under it. Such a face is the box's lid, not ground; the line goes on down past it. A face looking up there is a real roof's top. A module
	// that has weather only because it was put on every module has no lid: its top face is a room's ceiling (module_lid.h has the rule and says why)
	bool IsModuleLid(double x, double z, double y, bool up)
	{
		if (up)
		{
			return false;
		}

		int const makers = AvPxModuleLid_Makers(AvPxRainModulesByRecord, AvPxRainModuleCount);

		for (int r = 0; r < makers; r++)
		{
			AvPxRainModule const &rain = AvPxRainModules[r];

			if (AvPxModuleLid_OnTop(rain.xMin, rain.zMin, rain.xMax, rain.zMax, rain.yMin, x, z, y))
			{
				return true;
			}
		}

		return false;
	}

	int TopFaceAt(std::vector<AlienWaysPolygon> const &polygons, std::vector<int> const &nearby, double x, double z, double lineStart, double bottom,
		double *groundY, int16_t face[3], bool *fromBelow, long long *lids)
	{
		int found = -1;
		bool foundUp = false;
		double best = 0.0;

		for (int k : nearby)
		{
			AlienWaysPolygon const &p = polygons[(size_t)k];

			if (p.invisible || AlienWays_KindOf(p.up) == kAlienWaysWall || !InsideFromAbove(p, x, z))
			{
				continue;
			}

			double n[3];
			FaceOf(p, n);

			if (std::fabs(n[1]) < 1e-6)
			{
				continue;
			}

			double const y = p.y[0] - (n[0] * (x - p.x[0]) + n[2] * (z - p.z[0])) / n[1];
			bool const up = p.up > 0.0f;

			if (y < lineStart - 2.0 || y > bottom)
			{
				continue;
			}

			if (IsModuleLid(x, z, y, up))
			{
				(*lids)++;
				continue;
			}

			if (found < 0 || y < best - 0.5 || (std::fabs(y - best) <= 0.5 && up && !foundUp))
			{
				double const s = n[1] > 0.0 ? -1.0 : 1.0;
				face[0] = (int16_t)std::lround(s * n[0] * 1000.0);
				face[1] = (int16_t)std::lround(s * n[1] * 1000.0);
				face[2] = (int16_t)std::lround(s * n[2] * 1000.0);
				found = k;
				foundUp = up;
				best = y;
			}
		}

		if (found >= 0)
		{
			*groundY = best;
			*fromBelow = !foundUp;
		}

		return found;
	}

	int const kSteepUp = 575;   // a face whose up part (in 1/1000) is under this (about 55 degrees) is steep: the side snow's, not the ground's   // times a line went on past a module's lid

	// WATER UNDER COVER: FOUND AT THE LEVEL'S START, KEPT FOR THE CARD (water_under_cover.h says what it is for; asked for in these words, relayed 2026-12-23:
	// "water has maps on all rooms right, may not rain there but it still has a map so water can flow under a bridge (or the inside of the bunker)").
	// THE SECOND GROUND of a cell is the highest face looking up that lies under the first face the sky's line met there, with at least kUnderCoverRoom of
	// room over it up to the next face above (whichever way that one looks): the ground under a bridge's deck, a room's floor. The room is
	// what tells a floor from a beam's top under a ceiling or a shelf: those have a face close over them.
	// WITH NO SUCH FLOOR, the highest with at least kUnderCoverLeastGap over it is taken: the ground under a low beam. Water needs no head room to run under a
	// thing, and a run showed the first rule alone left it out (a beam 1.4 m over a yard, its underside under a metre up: no second ground, 162 cells like it on
	// that level). The numbers are ours; the log's counts say how a level's cover reads with them
	int const kUnderCoverRoom = 1000;          // mm
	int const kUnderCoverLeastGap = 150;       // mm: past what the exact cut takes for "the same ground" (12 cm)
	int const kUnderCoverMostFaces = 64;       // the most faces over one cell's middle that are looked through (Tao 3: a level is outside input); with more, the cell gets no second ground

	struct SecondGround
	{
		bool found;            // there is one
		double y, room;        // its height, and the room over it up to the next face above
		int polygon;           // the level's polygon it lies on (its place in the list), -1 with none
		bool lowRoom;          // taken with under kUnderCoverRoom over it, for want of a floor with more
		bool passedForRoom;    // a face looking up under the first was passed over for less than kUnderCoverLeastGap of room
		bool moreBelow;        // another floor with room lies under the one taken: left out (two grounds a cell, no more)
		bool crowded;          // more than kUnderCoverMostFaces faces over the middle: none taken
	};

	SecondGround SecondGroundAt(std::vector<AlienWaysPolygon> const &polygons, std::vector<int> const &nearby, double x, double z, double firstY)
	{
		SecondGround s = { false, 0.0, 0.0, -1, false, false, false, false };
		double heights[kUnderCoverMostFaces];
		bool ups[kUnderCoverMostFaces];
		int which[kUnderCoverMostFaces];
		int count = 0;

		// every face over this point from the first face down, as the sky's line reads them (TopFaceAt: no wall, no face the game never draws, no module's lid)
		for (int k : nearby)
		{
			AlienWaysPolygon const &p = polygons[(size_t)k];

			if (p.invisible || AlienWays_KindOf(p.up) == kAlienWaysWall || !InsideFromAbove(p, x, z))
			{
				continue;
			}

			double n[3];
			FaceOf(p, n);

			if (std::fabs(n[1]) < 1e-6)
			{
				continue;
			}

			double const y = p.y[0] - (n[0] * (x - p.x[0]) + n[2] * (z - p.z[0])) / n[1];
			bool const up = p.up > 0.0f;

			if (y < firstY - 2.0 || IsModuleLid(x, z, y, up))
			{
				continue;
			}

			if (count == kUnderCoverMostFaces)
			{
				s.crowded = true;
				return s;
			}

			heights[count] = y;
			ups[count] = up;
			which[count] = k;
			count++;
		}

		// first the highest floor with a room's height over it; with none, the highest with a real gap over it
		for (int pass = 0; pass < 2 && !s.found; pass++)
		{
			double const least = pass == 0 ? (double)kUnderCoverRoom : (double)kUnderCoverLeastGap;

			s.moreBelow = false;

			for (int i = 0; i < count; i++)
			{
				if (!ups[i] || heights[i] <= firstY + 2.0)
				{
					continue;   // a face looking down, or the first face itself (and whatever lies in its own plane)
				}

				double room = heights[i] - firstY;   // the first face is over it, whether or not it is in the list

				for (int j = 0; j < count; j++)
				{
					if (heights[j] < heights[i] - 2.0)
					{
						room = std::min(room, heights[i] - heights[j]);
					}
				}

				if (room < least)
				{
					s.passedForRoom = s.passedForRoom || room < (double)kUnderCoverLeastGap;
					continue;
				}

				if (!s.found || heights[i] < s.y - 2.0)
				{
					s.moreBelow = s.moreBelow || s.found;   // the one taken before is under this one: it becomes the one left out
					s.found = true;
					s.y = heights[i];
					s.room = room;
					s.polygon = which[i];
					s.lowRoom = pass == 1;
				}
				else if (heights[i] > s.y + 2.0)
				{
					s.moreBelow = true;
				}
			}
		}

		return s;
	}

	// WHAT STANDS BETWEEN TWO CELLS' MIDDLES, for a pair with a ground under cover (water_under_cover.h AvPxUnderCoverBetween). A level line is drawn from one
	// middle (a) to the other (b) at two heights over the HIGHER of the two grounds (top; y grows down), and the level's upright faces near the two cells are
	// asked whether they cross it (LineMeets): crossed at both heights, a WALL (a shut DOOR when it takes a door's face to close either height); crossed
	// only at the foot, something low, a KERB the water passes over; crossed only higher up, a lintel or a pipe the water passes under: clear. The heights are
	// ours: the foot at 5 cm, and 30 cm for what counts as a wall. Past the most tests of a whole level the answer is a wall (nothing passes untested), counted.
	// ONLY UPRIGHT FACES ARE ASKED (the level's own kind: AlienWays_KindOf). A steep face that is neither upright nor a floor the snow lies on (a buttress, a
	// rock's flank) stops nothing here; steepMet counts the pairs where such a face crosses the line at both heights and no wall does, so a run says how often
	int const kUnderCoverFoot = 50, kUnderCoverKerb = 300;   // mm
	long long const kUnderCoverMostWallTests = 1LL << 26;    // faces asked, for the whole level (Tao 3)

	int BetweenCells(std::vector<AlienWaysPolygon> const &polygons, std::vector<int> const &nearA, std::vector<int> const &nearB, double const a[2], double const b[2],
		double top, long long *testsLeft, long long *untested, long long *steepMet)
	{
		double const dx = b[0] - a[0], dz = b[1] - a[1];
		double const distance = std::sqrt(dx * dx + dz * dz);

		if (IsNaN(distance) || !(distance > 0.0))
		{
			return kAvPxUnderCoverClear;
		}

		double const way[3] = { dx / distance, 0.0, dz / distance };
		double const heights[2] = { top - (double)kUnderCoverFoot, top - (double)kUnderCoverKerb };
		bool wall[2] = { false, false }, door[2] = { false, false }, steep[2] = { false, false };
		std::vector<int> const *const lists[2] = { &nearA, &nearB };

		for (int which = 0; which < 2; which++)
		{
			for (int k : *lists[which])
			{
				AlienWaysPolygon const &p = polygons[(size_t)k];

				bool const upright = AlienWays_KindOf(p.up) == kAlienWaysWall;

				if (p.invisible || (!upright && std::fabs(p.up) * 1000.0f >= (float)kSteepUp))
				{
					continue;   // a face the game never draws, or a floor or a ceiling
				}

				if (*testsLeft <= 0)
				{
					(*untested)++;
					return kAvPxUnderCoverWall;
				}

				(*testsLeft)--;

				for (int h = 0; h < 2; h++)
				{
					double const start[3] = { a[0], heights[h], a[1] };
					double const met = LineMeets(p, start, way);

					if (met >= 0.0 && met <= distance)
					{
						if (!upright)
						{
							steep[h] = true;
						}
						else if (p.door != 0)
						{
							door[h] = true;
						}
						else
						{
							wall[h] = true;
						}
					}
				}
			}
		}

		if (wall[0] && wall[1])
		{
			return kAvPxUnderCoverWall;
		}

		if ((wall[0] || door[0]) && (wall[1] || door[1]))
		{
			return kAvPxUnderCoverDoor;
		}

		*steepMet += (steep[0] && steep[1]) ? 1 : 0;
		return (wall[0] || door[0]) ? kAvPxUnderCoverKerb : kAvPxUnderCoverClear;
	}

	// WHAT THE LEVEL'S START FOUND UNDER COVER, kept until the next level for the card's inputs (MakeCardInputs): which cells have a second ground, its height
	// with the water's small unevenness on it, and the table of neighbours over both sheets. made false: none was found, and the water has one sheet
	struct UnderCoverKept
	{
		bool made = false;
		std::vector<uint8_t> has1;
		std::vector<float> ground1;
		AvPxUnderCoverLinks links;
		// and what the probe tells of a place (TellUnderCoverAt), per cell: 1 where the sky's line met nothing; the first face's height; the second ground's real
		// height and the room over it; 1 where a wall stopped a pair of the cell's, 2 a shut door's face; 1 where another floor lies under the second (left out)
		std::vector<uint8_t> nothingUnder, stopped, moreBelow;
		std::vector<float> firstFaceY, second, roomOver;
	};

	UnderCoverKept underCover;

	// THE LEVEL'S FLOORS, A SHEET A FLOOR (water_floor_sheets.h), as TellFloors makes them at the level's start on every level whose map has grounds under
	// cover: every floor of every cell with its sheet (THE FIRST FACES ON THE FIRST SHEET), the table of neighbours over them and the falls of their own.
	// THE CARD IS HANDED THESE ONLY WHEN ASKED (-dev -rendercardfloors, card_material.h), while the drawing's side is being built; else today's two sheets
	struct FloorsKept
	{
		bool made = false;
		AvPxUnderCoverFloors floors;        // a sheet each: has, ground (with the water's unevenness), part; and each cell's first face's sheet
		AvPxUnderCoverLinks links;          // the table over them: cells x sheets x 4
		std::vector<int32_t> falls;         // the falls of their own: the high place, then the low
		std::vector<float> width;           // the share of its side each way has, laid as the table (place x 4 + side): 0 where the place has no way on that side,
		                                    // else a third, two thirds or 1 (AvPxUnderCover_OfThreeLines); a fall of its own is written at its high place's side
		std::vector<int32_t> underSheet;    // per cell: the sheet of the highest floor under its first face (today's second ground), or -1
		std::vector<std::vector<float> > real;   // a sheet each: every floor's real height, without the water's unevenness
		std::vector<int> underPolygons;      // the level's polygons that hold a place on a sheet after the first, each once: with the floors asked they join the floors the
		                                    // cut cuts, so a floor that is no cell's second ground (a third floor, a deeper one) has pieces for its sheet's mesh too
		bool fits = false;                  // every cell's first face is on the first sheet exactly where the map has open ground: the card can be handed them
		// and the same floors as the drawing's split takes them (AvPxBuildUp_FloorSheets): sheet x cells + cell
		std::vector<uint8_t> viewHas;
		std::vector<float> viewY;
		std::vector<int32_t> viewSky;
	};

	FloorsKept floorsKept;

	// WHAT THE WATER'S TWO SHEETS ARE AT A PLACE, in the log: the cell there, its grounds and where each one's water passes to; then the same for the cell on each
	// of its four sides, with what was found there (a wall, a shut door's face, a third floor), so that "the water does not go there" can be named from the log
	// alone; then a little map of the cells round it. From the level's start for the probe's place (-dev -rendersnowprobe=x,z) and, while playing, for the place
	// the player stands on (the console's WATERPROBE). whose: "the probe" or "the player". False, and one line saying so, when there is nothing to tell
	bool TellUnderCoverAt(AvPxBuildUpModule const &m, double atX, double atZ, char const *whose)
	{
		size_t const cells = (size_t)(m.cellsX > 0 ? m.cellsX : 0) * (size_t)(m.cellsZ > 0 ? m.cellsZ : 0);
		UnderCoverKept const &k = underCover;

		if (cells == 0 || m.cellSize <= 0 || m.open.size() != cells || m.groundY.size() != cells || k.has1.size() != cells || k.nothingUnder.size() != cells || k.stopped.size() != cells
			|| k.moreBelow.size() != cells || k.firstFaceY.size() != cells || k.second.size() != cells || k.roomOver.size() != cells || k.links.next.size() != cells * 8u)
		{
			LogString(std::string("AvPx under cover: nothing to tell at ") + whose + "'s place: this level's water has no table of neighbours (no water on the card, or its map was refused)");
			return false;
		}

		int const px = (int)std::floor((atX - m.originX) / m.cellSize), pz = (int)std::floor((atZ - m.originZ) / m.cellSize);

		if (IsNaN(atX) || IsNaN(atZ) || px < 0 || pz < 0 || px >= m.cellsX || pz >= m.cellsZ)
		{
			LogString(std::string("AvPx under cover: ") + whose + "'s place is off the map");
			return false;
		}

		// a place's neighbours on its four sides, as text: the sheet and the cell's x and z, or - for none
		auto sides = [&](int sheet, size_t c)
		{
			std::string text;
			char const *const names[4] = { " +x ", " -x ", " +z ", " -z " };

			for (int side = 0; side < kAvPxUnderCoverWays; side++)
			{
				int32_t const to = k.links.next[((size_t)sheet * cells + c) * 4u + (size_t)side];
				text += names[side];
				text += to == kAvPxUnderCoverNone ? std::string("-")
					: std::string((size_t)to >= cells ? "under " : "open ") + std::to_string((size_t)to % cells % (size_t)m.cellsX) + "," + std::to_string((size_t)to % cells / (size_t)m.cellsX);
			}

			return text;
		};
		// a cell's two grounds and where each one's water passes to
		auto cellSays = [&](size_t c)
		{
			return k.nothingUnder[c] ? std::string("nothing under the sky")
				: "the first face at y " + std::to_string((long long)k.firstFaceY[c]) + (m.open[c] ? ", open ground:" + sides(0, c) : ", no open ground")
					+ (k.has1[c] ? "; a second ground at y " + std::to_string((long long)k.second[c]) + " with " + std::to_string((long long)k.roomOver[c]) + " mm of room:" + sides(1, c)
						: "; no second ground")
					+ (k.moreBelow[c] ? "; another floor lies under the second (left out: no water there)" : "")
					+ ((k.stopped[c] & 1) ? "; a wall stopped a pair of this cell's" : "") + ((k.stopped[c] & 2) ? "; a shut door's face stopped a pair of this cell's" : "");
		};
		size_t const pc = (size_t)pz * (size_t)m.cellsX + (size_t)px;

		LogString(std::string("AvPx under cover at ") + whose + ", cell " + std::to_string(px) + "," + std::to_string(pz) + ": " + cellSays(pc));

		// the four cells beside it, each as fully: a pair that is not there shows as a "-" on one of these lines, beside what was found in that cell
		{
			int const stepX[4] = { 1, -1, 0, 0 }, stepZ[4] = { 0, 0, 1, -1 };
			char const *const names[4] = { "+x", "-x", "+z", "-z" };

			for (int side = 0; side < 4; side++)
			{
				int const nx = px + stepX[side], nz = pz + stepZ[side];

				LogString(std::string("AvPx under cover beside ") + whose + ", toward " + names[side] + ", cell " + std::to_string(nx) + "," + std::to_string(nz) + ": "
					+ ((nx < 0 || nz < 0 || nx >= m.cellsX || nz >= m.cellsZ) ? std::string("off the map") : cellSays((size_t)nz * (size_t)m.cellsX + (size_t)nx)));
			}
		}

		LogString(std::string("AvPx under cover: the cells round ") + whose + ", a row for each z from low to high, x from low to high (its cell in the middle). Blank: off the map. "
			"~ nothing under the sky. . open ground only. # a face that is no open ground, nothing under it. o open ground with a neighbour under cover. "
			"I a second ground with a neighbour on open ground (a way in). u a second ground with neighbours under cover only. D a second ground a shut door's face cut off. "
			"W one a wall cut off. x one with no neighbour and nothing standing by it");

		for (int z = pz - 10; z <= pz + 10; z++)
		{
			std::string row;

			for (int x = px - 10; x <= px + 10; x++)
			{
				if (x < 0 || z < 0 || x >= m.cellsX || z >= m.cellsZ)
				{
					row += ' ';
					continue;
				}

				size_t const c = (size_t)z * (size_t)m.cellsX + (size_t)x;
				bool openToUnder = false, underToOpen = false, underToUnder = false;

				for (int side = 0; side < kAvPxUnderCoverWays; side++)
				{
					int32_t const from0 = k.links.next[c * 4u + (size_t)side], from1 = k.links.next[(cells + c) * 4u + (size_t)side];
					openToUnder = openToUnder || (from0 != kAvPxUnderCoverNone && (size_t)from0 >= cells);
					underToOpen = underToOpen || (from1 != kAvPxUnderCoverNone && (size_t)from1 < cells);
					underToUnder = underToUnder || (from1 != kAvPxUnderCoverNone && (size_t)from1 >= cells);
				}

				row += k.nothingUnder[c] ? '~'
					: k.has1[c] ? (underToOpen ? 'I' : (underToUnder ? 'u' : ((k.stopped[c] & 2) ? 'D' : ((k.stopped[c] & 1) ? 'W' : 'x'))))
					: (openToUnder ? 'o' : (m.open[c] ? '.' : '#'));
			}

			LogString("AvPx under cover: z " + std::to_string(z) + " |" + row + "|");
		}

		return true;
	}

	// For the level's one map: each cell's second ground, the table of neighbours over both sheets (water_under_cover.h), kept (underCover), and what was
	// found, in the log. With the probe set (-dev -rendersnowprobe=x,z), a little map of the cells round that place too, so a bridge or a bunker can be
	// read cell by cell. firstFaceY: per cell, the height of the first face the sky's line met (any face: open ground or not); nothingUnder: 1 where it met
	// none; uneven: the water's own small unevenness of each cell's ground (the card adds it to the ground it sends)
	// The map keeps which cells have a second ground and its height (m.under, m.underY: the ground's mesh under cover is laid by them); *secondPolygon gets, per
	// cell, the level's polygon the second ground lies on (-1 for none), for the caller to list those floors
	// SHEETS BY FLOORS, COUNTED (water_floor_sheets.h says what and why; asked for in these words, relayed 2026-12-24: "Stacking water by floor is what I wanted
	// next"). NOTHING IS CHANGED BY THIS YET: the card still steps its two sheets, made above. At the level's start the floors of every cell are found (all of
	// them, not the highest alone), given their parts and their sheets, and the table of neighbours is made over them; the log then says what a level's own
	// floors come to (the parts, the sheets and how many cells each holds, the tallest stack, what is cut and what is left out) and how the new table stands
	// against today's: of today's pairs, how many the new table has too. With the probe's place given (-dev -rendersnowprobe=x,z) it also says the stack of
	// floors there, each with its sheet and its four partners. has1, second, today: the second ground and the table as they are made today
	void TellFloors(std::vector<AlienWaysPolygon> const &polygons, std::vector<std::vector<int> > const &buckets, std::vector<uint8_t> const &nothingUnder,
		std::vector<float> const &firstFaceY, AvPxBuildUpModule const &m, std::vector<float> const &uneven, double limit, std::vector<uint8_t> const &has1,
		std::vector<float> const &second, AvPxUnderCoverLinks const &today)
	{
		static_assert(kAlienWaysMostCorners <= kAvPxSheetsMostCorners, "a level's face has no more corners than a floor face of the sheets holds");

		floorsKept = FloorsKept();

		int64_t const started = Platform_Ticks();
		size_t const cells = (size_t)m.cellsX * (size_t)m.cellsZ;

		if (cells < 1 || cells > (size_t)kAvPxSheetsMostCells || has1.size() != cells || second.size() != cells || today.next.size() != cells * 8u || polygons.size() > (size_t)kAvPxSheetsMostFaces / 2u)
		{
			LogString("AvPx floors: not counted (the map or the level's faces are past what the sheets are made for)");
			return;
		}

		// THE FLOOR FACES, each under its own place in the level's list (a face that is no floor keeps no corners: it joins nothing)
		std::vector<AvPxSheetsFace> faces(polygons.size());

		for (size_t k = 0; k < polygons.size(); k++)
		{
			AlienWaysPolygon const &p = polygons[k];

			if (p.invisible || AlienWays_KindOf(p.up) == kAlienWaysWall || IsNaN(p.up) || !(p.up > 0.0f) || p.corners < 3 || p.corners > kAlienWaysMostCorners)
			{
				continue;
			}

			faces[k].corners = p.corners;

			for (int i = 0; i < p.corners; i++)
			{
				faces[k].x[i] = p.x[i];
				faces[k].y[i] = p.y[i];
				faces[k].z[i] = p.z[i];
			}
		}

		// THE PLACES: each cell's first face under the sky where it is open ground, and every floor under it
		std::vector<AvPxSheetsPlace> places;
		std::vector<int> skyPlace(cells, -1), firstUnderPlace(cells, -1);
		long long crowded = 0, skyWithNoFace = 0, hadSecond = 0, sameAsToday = 0, floorsUnder = 0, cellsWithFloors = 0;

		for (int cz = 0; cz < m.cellsZ; cz++)
		{
			for (int cx = 0; cx < m.cellsX; cx++)
			{
				size_t const c = (size_t)cz * (size_t)m.cellsX + (size_t)cx;

				if (nothingUnder[c])
				{
					continue;
				}

				// (the sky's line's own place in the cell, and the faces over it from the first face down: as SecondGroundAt reads them)
				double const x = m.originX + (cx + 0.5) * m.cellSize + 7.3, z = m.originZ + (cz + 0.5) * m.cellSize + 3.1, firstY = (double)firstFaceY[c];
				std::vector<AvPxSheetsOver> over;
				int skyFace = -1;
				bool tooMany = false;

				for (int k : buckets[c])
				{
					AlienWaysPolygon const &p = polygons[(size_t)k];

					if (p.invisible || AlienWays_KindOf(p.up) == kAlienWaysWall || !InsideFromAbove(p, x, z))
					{
						continue;
					}

					double n[3];
					FaceOf(p, n);

					if (std::fabs(n[1]) < 1e-6)
					{
						continue;
					}

					double const y = p.y[0] - (n[0] * (x - p.x[0]) + n[2] * (z - p.z[0])) / n[1];
					bool const up = p.up > 0.0f;

					if (y < firstY - 2.0 || IsModuleLid(x, z, y, up))
					{
						continue;
					}

					if (over.size() == (size_t)kAvPxSheetsMostFacesOverACell)
					{
						tooMany = true;
						break;
					}

					AvPxSheetsOver one;

					one.y = y;
					one.up = up;
					one.face = k;
					over.push_back(one);

					if (up && skyFace < 0 && std::fabs(y - firstY) <= 2.0 && faces[(size_t)k].corners >= 3)
					{
						skyFace = k;
					}
				}

				if (m.open[c])
				{
					// (open ground whose first face is not among the floor faces: a square of its own, the cell's, so it is a part by itself)
					if (skyFace < 0)
					{
						AvPxSheetsFace square;
						int const x0 = (int)std::lround(m.originX + cx * m.cellSize), z0 = (int)std::lround(m.originZ + cz * m.cellSize), side = (int)std::lround(m.cellSize), y0 = (int)std::lround(firstY);

						square.corners = 4;
						square.x[0] = x0;        square.z[0] = z0;
						square.x[1] = x0 + side; square.z[1] = z0;
						square.x[2] = x0 + side; square.z[2] = z0 + side;
						square.x[3] = x0;        square.z[3] = z0 + side;
						square.y[0] = square.y[1] = square.y[2] = square.y[3] = y0;
						faces.push_back(square);
						skyFace = (int)faces.size() - 1;
						skyWithNoFace++;
					}

					AvPxSheetsPlace sky;

					sky.cell = (int)c;
					sky.face = skyFace;
					sky.y = firstY;
					sky.first = true;   // (the first faces keep the first sheet)
					skyPlace[c] = (int)places.size();
					places.push_back(sky);
				}

				if (tooMany)
				{
					crowded++;
					continue;
				}

				int floorsHere[kAvPxSheetsMost];
				int const count = AvPxSheets_FloorsOfACell(over, firstY, floorsHere, kAvPxSheetsMost);

				for (int i = 0; i < count; i++)
				{
					AvPxSheetsPlace floor;

					floor.cell = (int)c;
					floor.face = over[(size_t)floorsHere[i]].face;
					floor.y = over[(size_t)floorsHere[i]].y;

					if (i == 0)
					{
						firstUnderPlace[c] = (int)places.size();
						floor.second = true;   // (the highest floor under the cell's first face: the two-sheet way's second ground, laid first)
					}

					places.push_back(floor);
				}

				floorsUnder += count;
				cellsWithFloors += count > 0 ? 1 : 0;

				if (has1[c])
				{
					hadSecond++;
					sameAsToday += (count > 0 && std::fabs(over[(size_t)floorsHere[0]].y - (double)second[c]) <= 2.0) ? 1 : 0;
				}
			}
		}

		AvPxSheetsMade made;

		if (!AvPxSheets_Make((int)cells, faces, places, kAvPxSheetsMost, &made, true, true) || made.sheets < 1)
		{
			LogString("AvPx floors: no sheets were made of " + std::to_string(places.size()) + " places");
			return;
		}

		long long onSheet[kAvPxSheetsMost] = {}, onNone = 0, secondsLost = 0;

		// (the second grounds that the cap left on no sheet: laid first, none should be: a cell with ground under cover the two-sheet way gave it, and none now)
		for (size_t c = 0; c < cells; c++)
		{
			secondsLost += (firstUnderPlace[c] >= 0 && made.sheetOfPlace[(size_t)firstUnderPlace[c]] < 0) ? 1 : 0;
		}

		for (size_t i = 0; i < places.size(); i++)
		{
			int const s = made.sheetOfPlace[i];

			if (s >= 0 && s < kAvPxSheetsMost) { onSheet[s]++; } else { onNone++; }
		}

		std::string perSheet;

		for (int s = 0; s < made.sheets; s++)
		{
			perSheet += (s ? " / " : "") + std::to_string(onSheet[s]);
		}

		LogString("AvPx floors (counted, not yet used): " + std::to_string(places.size()) + " floors of " + std::to_string(cells) + " cells (" + std::to_string(floorsUnder) + " of them under a first face, in "
			+ std::to_string(cellsWithFloors) + " cells; today's second ground is the highest of those in " + std::to_string(sameAsToday) + " of the " + std::to_string(hadSecond) + " cells that have one): "
			+ std::to_string(made.parts) + " parts (floor faces joined edge to edge; " + std::to_string(made.cuts) + " cut where a part would pass over itself) on " + std::to_string(made.sheets)
			+ " sheets (the first faces on the first, the floors under cover on the others by their parts), cells a sheet " + perSheet + "; the tallest stack " + std::to_string(made.tallestStack) + " floors; " + std::to_string(made.placesLeftOut) + " floors left out past the "
			+ std::to_string(kAvPxSheetsMost) + " sheets, " + std::to_string(made.placesRefused) + " refused, " + std::to_string(onNone) + " on no sheet in all (" + std::to_string(secondsLost)
			+ " of them a cell's highest floor under its first face, the second grounds laid first: 0 is right); " + std::to_string(crowded)
			+ " cells with more faces over them than are looked through; " + std::to_string(skyWithNoFace) + " open cells whose first face is no floor face (a square of the cell stands for it; squares side by side at one height join)");

		// WHAT EACH SHEET HOLDS: its parts and the heights they lie between; and the three largest parts of the LAST sheet with a cell of each, so the floors that
		// cost a level its last sheet can be looked at (a sheet is as many texels again in every picture of the map, every step)
		{
			struct OnASheet
			{
				long long cells = 0;
				double least = 0.0, most = 0.0;
				int aCell = -1;
			};

			std::map<int, OnASheet> partsOf[kAvPxSheetsMost];

			for (size_t i = 0; i < places.size(); i++)
			{
				int const s = made.sheetOfPlace[i];

				if (s < 0 || s >= kAvPxSheetsMost)
				{
					continue;
				}

				OnASheet &part = partsOf[s][made.partOfFace[(size_t)places[i].face]];

				part.least = part.cells == 0 ? places[i].y : std::min(part.least, places[i].y);
				part.most = part.cells == 0 ? places[i].y : std::max(part.most, places[i].y);
				part.aCell = part.cells == 0 ? places[i].cell : part.aCell;
				part.cells++;
			}

			std::string sheetsSaid;

			for (int s = 0; s < made.sheets; s++)
			{
				double least = 0.0, most = 0.0;
				bool any = false;

				for (std::map<int, OnASheet>::const_iterator it = partsOf[s].begin(); it != partsOf[s].end(); ++it)
				{
					least = any ? std::min(least, it->second.least) : it->second.least;
					most = any ? std::max(most, it->second.most) : it->second.most;
					any = true;
				}

				sheetsSaid += std::string(s ? "; " : "") + "sheet " + std::to_string(s) + ": " + std::to_string(partsOf[s].size()) + " parts, y " + std::to_string((long long)std::lround(least)) + " to "
					+ std::to_string((long long)std::lround(most));
			}

			std::vector<std::pair<long long, int> > largest;   // (cells, part) of the last sheet

			for (std::map<int, OnASheet>::const_iterator it = partsOf[made.sheets - 1].begin(); it != partsOf[made.sheets - 1].end(); ++it)
			{
				largest.push_back(std::make_pair(-it->second.cells, it->first));
			}

			std::sort(largest.begin(), largest.end());

			std::string lastSaid;

			for (size_t k = 0; k < largest.size() && k < 3u; k++)
			{
				OnASheet const &part = partsOf[made.sheets - 1][largest[k].second];

				lastSaid += std::string(k ? "; " : "") + "part " + std::to_string(largest[k].second) + " of " + std::to_string(part.cells) + " cells, y " + std::to_string((long long)std::lround(part.least)) + " to "
					+ std::to_string((long long)std::lround(part.most)) + ", one of them cell " + std::to_string(part.aCell % m.cellsX) + ", " + std::to_string(part.aCell / m.cellsX);
			}

			LogString("AvPx floors (counted, not yet used): what each sheet holds: " + sheetsSaid + ". The last sheet's largest parts: " + (lastSaid.empty() ? std::string("none") : lastSaid));
		}

		// THE TABLE OVER THOSE SHEETS, and today's pairs looked for in it
		AvPxUnderCoverFloors floors;
		std::vector<std::vector<float> > real((size_t)made.sheets, std::vector<float>(cells, 0.0f));   // the grounds themselves, without the water's unevenness: where a wall is looked for

		floors.sheets = made.sheets;
		floors.has.assign((size_t)made.sheets, std::vector<uint8_t>(cells, 0));
		floors.ground.assign((size_t)made.sheets, std::vector<float>(cells, 0.0f));
		floors.part.assign((size_t)made.sheets, std::vector<int32_t>(cells, -1));
		floors.sky.assign(cells, -1);

		for (size_t i = 0; i < places.size(); i++)
		{
			int const s = made.sheetOfPlace[i];

			if (s < 0)
			{
				continue;
			}

			size_t const c = (size_t)places[i].cell;

			floors.has[(size_t)s][c] = 1;
			floors.ground[(size_t)s][c] = (float)places[i].y + uneven[c];
			real[(size_t)s][c] = (float)places[i].y;
			floors.part[(size_t)s][c] = made.partOfFace[(size_t)places[i].face];
		}

		for (size_t c = 0; c < cells; c++)
		{
			floors.sky[c] = skyPlace[c] >= 0 ? made.sheetOfPlace[(size_t)skyPlace[c]] : -1;
		}

		// WHAT STANDS BETWEEN TWO PLACES SIDE BY SIDE is asked along THREE LINES across their side: the two cells' middles' line, and a quarter of a cell to
		// either side of it, each at the same two heights over the higher ground (BetweenCells). What the pair is told of the three, and the share of its side
		// the water has, are AvPxUnderCover_OfThreeLines's. Each answer is kept by its two places (the lower cell's first, as the table asks), for the ways'
		// widths below. TWO BUDGETS OF TESTS: the middles' lines have the level's most to themselves, as they had while they were the only lines, and the
		// lines beside have as many again. A line past its budget is a line NOT ASKED, never a wall: a level too large for the lines beside is told what its
		// middles' lines alone say, and past the middles' budget a pair keeps the answer it had before walls were asked of it (kAvPxUnderCoverNotAsked)
		struct SideAsked
		{
			int stands = kAvPxUnderCoverClear;   // what the pair was told
			float width = 0.0f;                  // the share of its side the water has
			bool middleStopped = false;          // a wall or a shut door's face stands on the middles' line: a way made here is made by a line beside it
			bool lineNotAsked = false;           // one of its three lines was past its budget
			bool steep = false;                  // a steep face that is no wall crosses one of its lines at both heights, where no wall does
		};
		std::map<std::pair<size_t, size_t>, SideAsked> sidesAsked;
		long long testsLeft = kUnderCoverMostWallTests, untested = 0, steepMet = 0;
		long long besideTestsLeft = kUnderCoverMostWallTests, besideUntested = 0, besideSteep = 0;
		auto between = [&](int sheetA, size_t a, int sheetB, size_t b)
		{
			std::pair<size_t, size_t> const key((size_t)sheetA * cells + a, (size_t)sheetB * cells + b);
			auto const kept = sidesAsked.find(key);

			if (kept != sidesAsked.end())
			{
				return kept->second.stands;
			}

			// (the two cells are side by side: along x when they share a row, and then "across" is along z; else the other way)
			bool const alongX = a / (size_t)m.cellsX == b / (size_t)m.cellsX;
			double const top = std::min((double)real[(size_t)sheetA][a], (double)real[(size_t)sheetB][b]);
			int lines[3] = { kAvPxUnderCoverNotAsked, kAvPxUnderCoverNotAsked, kAvPxUnderCoverNotAsked };
			SideAsked asked;

			for (int line = 0; line < 3; line++)
			{
				double const across = (line == 0 ? 0.0 : (line == 1 ? -0.25 : 0.25)) * m.cellSize, offX = alongX ? 0.0 : across, offZ = alongX ? across : 0.0;
				double const fromA[2] = { m.originX + ((double)(a % (size_t)m.cellsX) + 0.5) * m.cellSize + 7.3 + offX, m.originZ + ((double)(a / (size_t)m.cellsX) + 0.5) * m.cellSize + 3.1 + offZ };
				double const toB[2] = { m.originX + ((double)(b % (size_t)m.cellsX) + 0.5) * m.cellSize + 7.3 + offX, m.originZ + ((double)(b / (size_t)m.cellsX) + 0.5) * m.cellSize + 3.1 + offZ };
				long long &left = line == 0 ? testsLeft : besideTestsLeft, &notAsked = line == 0 ? untested : besideUntested, &steepLines = line == 0 ? steepMet : besideSteep;
				long long const notAskedBefore = notAsked, steepBefore = steepLines;

				lines[line] = BetweenCells(polygons, buckets[a], buckets[b], fromA, toB, top, &left, &notAsked, &steepLines);

				if (notAsked > notAskedBefore)
				{
					lines[line] = kAvPxUnderCoverNotAsked;   // (BetweenCells answers a wall past its budget, and counts it: here that is a line not asked)
					asked.lineNotAsked = true;
				}

				asked.steep = asked.steep || steepLines > steepBefore;
			}

			asked.stands = AvPxUnderCover_OfThreeLines(lines[0], lines[1], lines[2], &asked.width);
			asked.middleStopped = lines[0] == kAvPxUnderCoverWall || lines[0] == kAvPxUnderCoverDoor;
			sidesAsked[key] = asked;
			return asked.stands;
		};
		AvPxUnderCoverLinks byFloors;
		std::vector<int32_t> falls;
		long long fallsStopped = 0;

		if (!AvPxUnderCover_LinkFloors(m.cellsX, m.cellsZ, floors, limit, between, &byFloors, &falls, &fallsStopped))
		{
			LogString("AvPx floors: no table of neighbours could be made over the sheets");
			return;
		}

		// THE WAYS' WIDTHS: for every way the table made (a pair, at both its ends; a fall of its own, at its high place), the share of its side the water has, as
		// its three lines said when the table asked (between, above). The log says how many ways have which width, what the lines beside the middles' changed,
		// and where a steep face that is no wall crosses a way's line (only upright faces stop water here: BetweenCells)
		std::vector<float> width(byFloors.next.size(), 0.0f);
		{
			size_t const placeCount = cells * (size_t)floors.sheets;
			long long pairsMade = 0, fallsMade = 0, notBeside = 0, noLineAsked = 0, ofThirds[4] = { 0, 0, 0, 0 }, byALineBeside = 0, byTheMiddlesAlone = 0, waysWithASteepFace = 0;
			int steepSaid = 0;
			std::string steepPlaces;
			// one way's width, counted; placeA and placeB are side by side
			auto widthOf = [&](size_t placeA, size_t placeB)
			{
				bool const inOrder = placeA % cells < placeB % cells;   // (kept as the table asked: the lower cell's place first)
				auto const kept = sidesAsked.find(std::make_pair(inOrder ? placeA : placeB, inOrder ? placeB : placeA));

				if (kept == sidesAsked.end())
				{
					noLineAsked++;   // (the table asks every way it makes: counted, so a run says if it ever did not)
					return 1.0f;
				}

				SideAsked const &asked = kept->second;
				int const thirds = asked.width >= 0.99f ? 3 : (asked.width >= 0.6f ? 2 : (asked.width >= 0.3f ? 1 : 0));

				ofThirds[thirds]++;
				byALineBeside += asked.middleStopped ? 1 : 0;
				byTheMiddlesAlone += asked.lineNotAsked ? 1 : 0;

				// (a way with a steep face that is no wall across one of its lines: counted, and the first eight said by their two cells' middles and grounds)
				if (asked.steep)
				{
					waysWithASteepFace++;

					if (steepSaid < 8)
					{
						size_t const a = placeA % cells, b = placeB % cells;

						steepSaid++;
						steepPlaces += std::string(steepPlaces.empty() ? "" : "; ") + std::to_string((long long)(m.originX + ((double)(a % (size_t)m.cellsX) + 0.5) * m.cellSize)) + " "
							+ std::to_string((long long)real[placeA / cells][a]) + " " + std::to_string((long long)(m.originZ + ((double)(a / (size_t)m.cellsX) + 0.5) * m.cellSize)) + " to "
							+ std::to_string((long long)(m.originX + ((double)(b % (size_t)m.cellsX) + 0.5) * m.cellSize)) + " " + std::to_string((long long)real[placeB / cells][b]) + " "
							+ std::to_string((long long)(m.originZ + ((double)(b / (size_t)m.cellsX) + 0.5) * m.cellSize)) + (thirds == 3 ? " (whole)" : (thirds == 2 ? " (two thirds)" : " (a third)"));
					}
				}

				return asked.width;
			};

			for (size_t place = 0; place < placeCount && byFloors.next.size() == placeCount * (size_t)kAvPxUnderCoverWays; place++)
			{
				// each pair once: by its side toward +x (0), then toward +z (2); a pair is two places that name each other
				for (int side = 0; side < kAvPxUnderCoverWays; side += 2)
				{
					int32_t const other = byFloors.next[place * (size_t)kAvPxUnderCoverWays + (size_t)side];

					if (other >= 0 && (size_t)other < placeCount && byFloors.next[(size_t)other * (size_t)kAvPxUnderCoverWays + (size_t)(side ^ 1)] == (int32_t)place)
					{
						float const share = widthOf(place, (size_t)other);

						pairsMade++;
						width[place * (size_t)kAvPxUnderCoverWays + (size_t)side] = share;
						width[(size_t)other * (size_t)kAvPxUnderCoverWays + (size_t)(side ^ 1)] = share;
					}
				}
			}

			for (size_t k = 0; k + 1 < falls.size() && width.size() == placeCount * (size_t)kAvPxUnderCoverWays; k += 2)
			{
				if (falls[k] < 0 || falls[k + 1] < 0 || (size_t)falls[k] >= placeCount || (size_t)falls[k + 1] >= placeCount)
				{
					continue;
				}

				// the side of the high place its landing lies on: +x, -x, +z, -z as the table's sides are numbered
				size_t const high = (size_t)falls[k], low = (size_t)falls[k + 1], a = high % cells, b = low % cells, across = (size_t)m.cellsX;
				int const side = (b == a + 1 && b % across != 0) ? 0 : ((a == b + 1 && a % across != 0) ? 1 : (b == a + across ? 2 : (a == b + across ? 3 : -1)));

				if (side < 0)
				{
					notBeside++;   // a landing that is not the cell beside: no one side to give a width
					continue;
				}

				fallsMade++;
				width[high * (size_t)kAvPxUnderCoverWays + (size_t)side] = widthOf(high, low);
			}

			LogString("AvPx floors: the ways' widths: " + std::to_string(sidesAsked.size()) + " sides asked along three lines (the two cells' middles', and " + std::to_string((long long)(m.cellSize * 0.25))
				+ " mm to either side of it); of the ways the table made, " + std::to_string(pairsMade) + " pairs and " + std::to_string(fallsMade) + " falls of their own ("
				+ std::to_string(notBeside) + " more to a cell that is not the cell beside, " + std::to_string(noLineAsked) + " made with no line asked), " + std::to_string(ofThirds[3])
				+ " have their whole side, " + std::to_string(ofThirds[2]) + " two thirds, " + std::to_string(ofThirds[1]) + " a third and " + std::to_string(ofThirds[0])
				+ " none (the table at fault if over 0); " + std::to_string(byALineBeside) + " of them are made by a line beside the middles', which is stopped; "
				+ std::to_string(byTheMiddlesAlone) + " are told by fewer than three lines for want of tests (" + std::to_string(untested) + " middles' lines and " + std::to_string(besideUntested)
				+ " lines beside not asked); between two first faces " + std::to_string(byFloors.openStoppedByWall) + " pairs are stopped by a wall and " + std::to_string(byFloors.openStoppedByDoor)
				+ " by a shut door's face; faces asked: " + std::to_string(kUnderCoverMostWallTests - testsLeft) + " on the middles' lines and " + std::to_string(kUnderCoverMostWallTests - besideTestsLeft)
				+ " beside, of " + std::to_string(kUnderCoverMostWallTests) + " each; " + std::to_string(steepMet + besideSteep) + " lines crossed by a steep face that is no wall, on "
				+ std::to_string(waysWithASteepFace) + " ways made (the first, each as x y z of its two places: " + (steepPlaces.empty() ? std::string("none") : steepPlaces) + ")");
		}

		// KEPT, for the card when it is asked for the floors
		floorsKept.made = true;
		floorsKept.floors = floors;
		floorsKept.links = byFloors;
		floorsKept.falls = falls;
		floorsKept.width = width;
		floorsKept.real = real;
		floorsKept.underSheet.assign(cells, -1);

		{
			std::vector<uint8_t> named(polygons.size(), 0);

			for (size_t i = 0; i < places.size() && i < made.sheetOfPlace.size(); i++)
			{
				// (a place's face is the level's polygon of that number; a square made for an open cell with no floor face lies past them, and is no polygon)
				if (made.sheetOfPlace[i] >= 1 && places[i].face >= 0 && (size_t)places[i].face < polygons.size() && !named[(size_t)places[i].face])
				{
					named[(size_t)places[i].face] = 1;
					floorsKept.underPolygons.push_back(places[i].face);
				}
			}
		}

		for (size_t c = 0; c < cells; c++)
		{
			floorsKept.underSheet[c] = firstUnderPlace[c] >= 0 ? made.sheetOfPlace[(size_t)firstUnderPlace[c]] : -1;
		}

		// whether the first sheet is the map's open ground, cell for cell (a first face refused by a cap would leave an open cell with no floor on it), and
		// the floors as the drawing takes them
		floorsKept.fits = true;
		floorsKept.viewHas.assign(cells * (size_t)made.sheets, 0);
		floorsKept.viewY.assign(cells * (size_t)made.sheets, kAvPxUnderCoverNoFloor);   // (no floor there: the has-list says so, and the height is held, never a none)
		floorsKept.viewSky.assign(cells, -1);

		for (size_t c = 0; c < cells; c++)
		{
			floorsKept.fits = floorsKept.fits && (floors.has[0][c] != 0) == (m.open[c] != 0);
			floorsKept.viewSky[c] = floors.has[0][c] != 0 ? 0 : -1;

			for (size_t s = 0; s < (size_t)made.sheets; s++)
			{
				if (floors.has[s][c] != 0)
				{
					floorsKept.viewHas[s * cells + c] = 1;
					floorsKept.viewY[s * cells + c] = real[s][c];
				}
			}
		}

		// (today's place, sheet 0 the first face and sheet 1 the second ground, as the place it is by floors; -1 when it has none)
		auto byFloorsPlaceOf = [&](int32_t todaysPlace)
		{
			size_t const cell = (size_t)todaysPlace % cells;
			int const place = (size_t)todaysPlace < cells ? skyPlace[cell] : firstUnderPlace[cell];
			int const s = place >= 0 ? made.sheetOfPlace[(size_t)place] : -1;

			return s >= 0 ? (long long)((size_t)s * cells + cell) : -1LL;
		};
		long long todays = 0, kept = 0, notKept = 0, pairsByFloors = 0;
		// WHY A PAIR OF TODAY'S IS NOT IN THE NEW TABLE, each such pair under one reason, by today's kind of pair (0 both first faces, 1 both second grounds, 2 one of each):
		//   0 an end of it has no floor on any sheet now; 1 it is a fall of its own now (one way); 2 that side now passes to another floor of the SAME cell;
		//   3 that side now passes to another cell; 4 that side has no partner now (a wall found between, or a fall refused)
		long long lost[3][5] = {};
		// of reason 2: the floor that side passes to now is one today's table does not have at all (neither that cell's first face nor its second ground: a
		// third floor or a deeper one, which only the floors know), and it lies nearer in height than today's partner did
		long long toAFloorTodayHasNot = 0, nearerThanTodays = 0;
		// of reason 4: the other end's side is taken now (by another floor of this cell: a way in that today's table did not make)
		long long otherEndTaken = 0;
		std::string lostSaid;
		int lostExamples = 0;
		std::vector<long long> fallsSorted;
		size_t const placesByFloors = cells * (size_t)made.sheets;

		for (size_t i = 0; i + 1u < falls.size(); i += 2u)
		{
			fallsSorted.push_back((long long)falls[i] * (long long)placesByFloors + (long long)falls[i + 1u]);
		}

		std::sort(fallsSorted.begin(), fallsSorted.end());

		for (size_t place = 0; place < cells * 2u; place++)
		{
			for (int side = 0; side < kAvPxUnderCoverWays; side += 2)
			{
				int32_t const to = today.next[place * 4u + (size_t)side];

				if (to == kAvPxUnderCoverNone || (size_t)to >= cells * 2u)
				{
					continue;
				}

				long long const a = byFloorsPlaceOf((int32_t)place), b = byFloorsPlaceOf(to);

				todays++;

				if (a >= 0 && b >= 0 && (long long)byFloors.next[(size_t)a * 4u + (size_t)side] == b)
				{
					kept++;
				}
				else
				{
					notKept++;

					int const kind = (place < cells && (size_t)to < cells) ? 0 : ((place >= cells && (size_t)to >= cells) ? 1 : 2);
					int why = 4;

					if (a < 0 || b < 0)
					{
						why = 0;
					}
					else if (std::binary_search(fallsSorted.begin(), fallsSorted.end(), a * (long long)placesByFloors + b) || std::binary_search(fallsSorted.begin(), fallsSorted.end(), b * (long long)placesByFloors + a))
					{
						why = 1;
					}
					else if (byFloors.next[(size_t)a * 4u + (size_t)side] != kAvPxUnderCoverNone)
					{
						why = ((size_t)byFloors.next[(size_t)a * 4u + (size_t)side] % cells == (size_t)b % cells) ? 2 : 3;
					}

					lost[kind][why]++;

					std::string nowSaid;

					if (why == 2)
					{
						size_t const now = (size_t)byFloors.next[(size_t)a * 4u + (size_t)side], cellB = (size_t)to % cells;
						bool const todayHasIt = (long long)now == byFloorsPlaceOf((int32_t)cellB) || (long long)now == byFloorsPlaceOf((int32_t)(cells + cellB));
						double const yA = (double)real[(size_t)a / cells][(size_t)a % cells], yNow = (double)real[now / cells][now % cells], yTodays = (double)real[(size_t)b / cells][(size_t)b % cells];

						toAFloorTodayHasNot += todayHasIt ? 0 : 1;
						nearerThanTodays += std::fabs(yNow - yA) < std::fabs(yTodays - yA) ? 1 : 0;
						nowSaid = ", now to that cell's floor at y " + std::to_string((long long)std::lround(yNow)) + (todayHasIt ? " (one today's table has)" : " (one today's table has not)");
					}
					else if (why == 4 && byFloors.next[(size_t)b * 4u + (size_t)AvPxUnderCover_Back(side)] != kAvPxUnderCoverNone)
					{
						size_t const taker = (size_t)byFloors.next[(size_t)b * 4u + (size_t)AvPxUnderCover_Back(side)];

						otherEndTaken++;
						nowSaid = ", whose side is taken now by this cell's floor at y " + std::to_string((long long)std::lround((double)real[taker / cells][taker % cells]));
					}

					if (lostExamples < 6 && why != 1)
					{
						size_t const cellA = place % cells, cellB = (size_t)to % cells;

						lostSaid += std::string(lostExamples ? "; " : "") + "cell " + std::to_string(cellA % (size_t)m.cellsX) + ", " + std::to_string(cellA / (size_t)m.cellsX) + (place < cells ? " (first face" : " (second ground")
							+ ", y " + std::to_string((long long)std::lround(place < cells ? firstFaceY[cellA] : second[cellA])) + ") with cell " + std::to_string(cellB % (size_t)m.cellsX) + ", " + std::to_string(cellB / (size_t)m.cellsX)
							+ ((size_t)to < cells ? " (first face" : " (second ground") + ", y " + std::to_string((long long)std::lround((size_t)to < cells ? firstFaceY[cellB] : second[cellB])) + "): reason " + std::to_string(why) + nowSaid;
						lostExamples++;
					}
				}
			}
		}

		if (notKept > 0)
		{
			char const *const kinds[3] = { "both first faces", "both second grounds", "a first face and a second ground" };
			std::string byKind;

			for (int k = 0; k < 3; k++)
			{
				byKind += std::string(k ? "; " : "") + kinds[k] + ": " + std::to_string(lost[k][0]) + " / " + std::to_string(lost[k][1]) + " / " + std::to_string(lost[k][2]) + " / " + std::to_string(lost[k][3]) + " / " + std::to_string(lost[k][4]);
			}

			LogString("AvPx floors (counted, not yet used): today's " + std::to_string(notKept) + " pairs that the new table has not, by today's kind, each as: (0) an end has no floor now / (1) a fall of its own now / "
				"(2) that side passes to another floor of the same cell / (3) to another cell / (4) no partner there now: " + byKind + ". Of reason 2, " + std::to_string(toAFloorTodayHasNot)
				+ " pass to a floor today's table has not (a third floor or a deeper one), and " + std::to_string(nearerThanTodays) + " to one nearer in height than today's partner; of reason 4, in "
				+ std::to_string(otherEndTaken) + " the other end's side is taken now by another floor of this cell. Some of them (never a fall of its own): " + (lostSaid.empty() ? std::string("none") : lostSaid));
		}

		for (size_t i = 0; i < byFloors.next.size(); i += 2u)   // (sides 0 and 2 of every place: each pair once)
		{
			pairsByFloors += byFloors.next[i] != kAvPxUnderCoverNone ? 1 : 0;
		}

		// how many falls of their own land on one place
		std::map<int32_t, int> landings;
		long long landingsOf[4] = { 0, 0, 0, 0 };

		for (size_t i = 1; i < falls.size(); i += 2u)
		{
			landings[falls[i]]++;
		}

		for (std::map<int32_t, int>::const_iterator it = landings.begin(); it != landings.end(); ++it)
		{
			landingsOf[it->second > 3 ? 3 : it->second - 1]++;
		}

		LogString("AvPx floors (counted, not yet used): the table of neighbours over the sheets has " + std::to_string(pairsByFloors) + " pairs (" + std::to_string(byFloors.openPairs + byFloors.openFarPairs)
			+ " of first faces, " + std::to_string(byFloors.underPairs) + " under cover, " + std::to_string(byFloors.crossPairs) + " ways in, " + std::to_string(byFloors.underFalls + byFloors.fallsIn + byFloors.fallsOut)
			+ " falls; " + std::to_string(byFloors.stoppedByWall) + " stopped by a wall, " + std::to_string(byFloors.stoppedByDoor) + " by a shut door's face); of today's " + std::to_string(todays)
			+ " pairs, " + std::to_string(kept) + " are in it and " + std::to_string(notKept) + " are not; " + std::to_string(falls.size() / 2u) + " falls of their own (a floor with no partner on a side, onto the floor under it next door; "
			+ std::to_string(fallsStopped) + " more stopped by a wall or a door): places with 1 / 2 / 3 / more landings " + std::to_string(landingsOf[0]) + " / " + std::to_string(landingsOf[1]) + " / "
			+ std::to_string(landingsOf[2]) + " / " + std::to_string(landingsOf[3]) + "; " + std::to_string(untested) + " pairs left unasked for walls (the cap); "
			+ std::to_string((Platform_Ticks() - started) * 1000 / std::max<int64_t>(1, Platform_TicksPerSecond())) + " ms");

		// THE STACK AT THE PROBE
		AvPxSnowProbePlace const &probe = AvPxSnowProbe();
		double const inX = ((double)probe.x - m.originX) / m.cellSize, inZ = ((double)probe.z - m.originZ) / m.cellSize;

		if (probe.set && inX >= 0.0 && inZ >= 0.0 && inX < (double)m.cellsX && inZ < (double)m.cellsZ)
		{
			size_t const c = (size_t)inZ * (size_t)m.cellsX + (size_t)inX;
			std::string stack;

			for (int s = 0; s < made.sheets; s++)
			{
				if (!floors.has[(size_t)s][c])
				{
					continue;
				}

				stack += std::string(stack.empty() ? "" : "; ") + "sheet " + std::to_string(s) + (floors.sky[c] == s ? " (the first face)" : "") + " y " + std::to_string((long long)std::lround(real[(size_t)s][c])) + " part "
					+ std::to_string(floors.part[(size_t)s][c]) + " partners";

				for (int side = 0; side < kAvPxUnderCoverWays; side++)
				{
					int32_t const to = byFloors.next[((size_t)s * cells + c) * 4u + (size_t)side];

					stack += to == kAvPxUnderCoverNone ? " -" : " " + std::to_string((size_t)to / cells) + ":" + std::to_string((size_t)to % cells % (size_t)m.cellsX) + "," + std::to_string((size_t)to % cells / (size_t)m.cellsX);
				}
			}

			LogString("AvPx floors: at the probe (cell " + std::to_string((size_t)inX) + ", " + std::to_string((size_t)inZ) + "), the floors, each with its partners toward +x, -x, +z, -z as sheet:x,z: "
				+ (stack.empty() ? std::string("none") : stack));
		}
	}

	void FindUnderCover(std::vector<AlienWaysPolygon> const &polygons, std::vector<std::vector<int> > const &buckets, std::vector<uint8_t> const &nothingUnder,
		std::vector<float> const &firstFaceY, AvPxBuildUpModule &m, std::vector<float> const &uneven, double limit, std::vector<int> *secondPolygon)
	{
		secondPolygon->clear();
		m.under.clear();
		m.underY.clear();

		// (the second sheet has pictures of its own, each the map's size, so the map's own cap a side is the only one: the card takes no map past it either)
		if (m.cellsX < 1 || m.cellsZ < 1 || m.cellsX > kFloodSnowMostCellsAside || m.cellsZ > kFloodSnowMostCellsAside)
		{
			LogString("AvPx under cover: no second sheet, as the map (" + std::to_string(m.cellsX) + " x " + std::to_string(m.cellsZ) + " cells) is past the card's "
				+ std::to_string(kFloodSnowMostCellsAside) + " a side: the water stays under the sky");
			return;
		}

		size_t const cells = (size_t)m.cellsX * (size_t)m.cellsZ;

		if (buckets.size() != cells || nothingUnder.size() != cells || firstFaceY.size() != cells || uneven.size() != cells || m.open.size() != cells || m.groundY.size() != cells)
		{
			LogString("AvPx under cover: no second sheet, as the map's arrays are not its size");
			return;
		}

		int64_t const started = Platform_Ticks();
		std::vector<uint8_t> has1(cells, 0);
		std::vector<float> ground0(cells, 0.0f), ground1(cells, 0.0f), second(cells, 0.0f), roomOver(cells, 0.0f);
		long long found = 0, underOpen = 0, rooms[3] = { 0, 0, 0 }, passedForRoom = 0, moreBelow = 0, crowded = 0, lowRoom = 0;
		std::vector<uint8_t> moreBelowAt(cells, 0);   // per cell, for the probe: another floor lies under the second ground taken

		secondPolygon->assign(cells, -1);
		m.under.assign(cells, 0);
		m.underY.assign(cells, 0);

		for (int cz = 0; cz < m.cellsZ; cz++)
		{
			for (int cx = 0; cx < m.cellsX; cx++)
			{
				size_t const c = (size_t)cz * (size_t)m.cellsX + (size_t)cx;
				ground0[c] = (float)m.groundY[c] + uneven[c];

				if (nothingUnder[c])
				{
					continue;
				}

				// the sky's line's own place in the cell (Make: a little off the middle, clear of the cracks between triangles)
				double const x = m.originX + (cx + 0.5) * m.cellSize + 7.3, z = m.originZ + (cz + 0.5) * m.cellSize + 3.1;
				SecondGround const s = SecondGroundAt(polygons, buckets[c], x, z, (double)firstFaceY[c]);
				passedForRoom += s.passedForRoom ? 1 : 0;
				moreBelow += s.moreBelow ? 1 : 0;
				moreBelowAt[c] = (s.found && s.moreBelow) ? 1 : 0;
				crowded += s.crowded ? 1 : 0;

				if (s.found)
				{
					has1[c] = 1;
					second[c] = (float)s.y;
					ground1[c] = (float)s.y + uneven[c];
					roomOver[c] = (float)s.room;
					(*secondPolygon)[c] = s.polygon;
					m.under[c] = 1;
					m.underY[c] = (int32_t)std::lround(s.y);
					lowRoom += s.lowRoom ? 1 : 0;
					found++;
					underOpen += m.open[c] ? 1 : 0;
					rooms[s.room < 2000.0 ? 0 : (s.room < 4000.0 ? 1 : 2)]++;
				}
			}
		}

		long long testsLeft = kUnderCoverMostWallTests, untested = 0, steepMet = 0;
		std::vector<uint8_t> stopped(cells, 0);   // per cell, for the probe's map: 1 a wall stopped a pair of this cell's, 2 a shut door's face did
		auto between = [&](int sheetA, size_t a, int sheetB, size_t b)
		{
			double const middleA[2] = { m.originX + ((double)(a % (size_t)m.cellsX) + 0.5) * m.cellSize + 7.3, m.originZ + ((double)(a / (size_t)m.cellsX) + 0.5) * m.cellSize + 3.1 };
			double const middleB[2] = { m.originX + ((double)(b % (size_t)m.cellsX) + 0.5) * m.cellSize + 7.3, m.originZ + ((double)(b / (size_t)m.cellsX) + 0.5) * m.cellSize + 3.1 };
			double const top = std::min(sheetA == 0 ? (double)m.groundY[a] : (double)second[a], sheetB == 0 ? (double)m.groundY[b] : (double)second[b]);   // the real grounds, without the unevenness
			int const stands = BetweenCells(polygons, buckets[a], buckets[b], middleA, middleB, top, &testsLeft, &untested, &steepMet);
			uint8_t const mark = stands == kAvPxUnderCoverWall ? 1 : (stands == kAvPxUnderCoverDoor ? 2 : 0);
			stopped[a] |= mark;
			stopped[b] |= mark;
			return stands;
		};
		AvPxUnderCoverLinks links;

		if (!AvPxUnderCover_Link(m.cellsX, m.cellsZ, m.open, ground0, has1, ground1, limit, between, &links))
		{
			LogString("AvPx under cover: no table of neighbours could be made for this map (its size, or the pipe's limit of " + std::to_string((long long)limit) + " mm)");
			return;
		}

		// OPEN GROUND, FOR THE LOG ONLY: how many pairs of open cells within the limit have a wall, a shut door's face or something low between their middles. Today's
		// rule asks for no wall between open cells and the table keeps it, so a wall thinner than a cell that both cells' sky lines miss lets water through: this
		// number sizes that. Asked after the table, so the pairs under cover had the tests first
		long long const underCoverSteep = steepMet;
		long long openWalled = 0, openDoored = 0, openKerbed = 0;

		for (size_t c = 0; c < cells; c++)
		{
			for (int side = 0; side < kAvPxUnderCoverWays; side += 2)
			{
				int32_t const to = links.next[c * 4u + (size_t)side];

				if (to == kAvPxUnderCoverNone || (size_t)to >= cells || std::fabs(ground0[c] - ground0[(size_t)to]) > limit)
				{
					continue;   // no partner on open ground that side, or one past the limit (a step: the lip's own business)
				}

				size_t const n = (size_t)to;
				double const middleA[2] = { m.originX + ((double)(c % (size_t)m.cellsX) + 0.5) * m.cellSize + 7.3, m.originZ + ((double)(c / (size_t)m.cellsX) + 0.5) * m.cellSize + 3.1 };
				double const middleB[2] = { m.originX + ((double)(n % (size_t)m.cellsX) + 0.5) * m.cellSize + 7.3, m.originZ + ((double)(n / (size_t)m.cellsX) + 0.5) * m.cellSize + 3.1 };
				int const stands = BetweenCells(polygons, buckets[c], buckets[n], middleA, middleB, std::min((double)m.groundY[c], (double)m.groundY[n]), &testsLeft, &untested, &steepMet);
				openWalled += stands == kAvPxUnderCoverWall ? 1 : 0;
				openDoored += stands == kAvPxUnderCoverDoor ? 1 : 0;
				openKerbed += stands == kAvPxUnderCoverKerb ? 1 : 0;
			}
		}

		// sheets by floors, counted for the log (nothing below is changed by it)
		TellFloors(polygons, buckets, nothingUnder, firstFaceY, m, uneven, limit, has1, second, links);

		underCover.made = found > 0;   // (with no second ground anywhere the table is the one sheet's own, and the card keeps one sheet)
		underCover.has1 = has1;
		underCover.ground1 = ground1;
		underCover.links = links;
		underCover.nothingUnder = nothingUnder;
		underCover.stopped = stopped;
		underCover.moreBelow = moreBelowAt;
		underCover.firstFaceY = firstFaceY;
		underCover.second = second;
		underCover.roomOver = roomOver;

		LogString("AvPx under cover: " + std::to_string(found) + " of " + std::to_string(cells)
			+ " cells have a second ground under the first face the sky's line met (" + std::to_string(underOpen) + " under open ground, " + std::to_string(found - underOpen)
			+ " under a face that is no open ground), the highest floor with " + std::to_string(kUnderCoverRoom) + " mm of room over it or, with none, with " + std::to_string(kUnderCoverLeastGap)
			+ " mm: " + std::to_string(rooms[0]) + " with under 2 m (" + std::to_string(lowRoom) + " of them under 1 m: the ground under a low beam), "
			+ std::to_string(rooms[1]) + " with 2 to 4 m, " + std::to_string(rooms[2]) + " with more; " + std::to_string(passedForRoom) + " cells passed a floor over for less room, "
			+ std::to_string(moreBelow) + " have another floor under the second (left out), " + std::to_string(crowded) + " had over " + std::to_string(kUnderCoverMostFaces)
			+ " faces over their middle (no second ground taken)");
		LogString("AvPx under cover: the neighbours: " + std::to_string(links.openPairs) + " pairs of open ground within the pipe's " + std::to_string((long long)limit) + " mm and "
			+ std::to_string(links.openFarPairs) + " past it (both as today), " + std::to_string(links.underPairs) + " pairs under cover, " + std::to_string(links.crossPairs)
			+ " between open ground and ground under cover (the ways in), " + std::to_string(links.openFarLost) + " far open pairs given up to those; stopped: "
			+ std::to_string(links.stoppedByWall) + " by a wall, " + std::to_string(links.stoppedByDoor) + " by a shut door's face; THE FALLS (a step past the limit with a ground under cover, paired all the same: water runs down it): "
			+ std::to_string(links.underFalls) + " of " + std::to_string(links.underPastLimit) + " steps under cover, " + std::to_string(links.fallsIn) + " from open ground in under a cover, "
			+ std::to_string(links.fallsOut) + " from under cover out to open ground, " + std::to_string(links.noHeadroom) + " refused for headroom (the low ground's cover not "
			+ std::to_string((long long)kAvPxUnderCoverHeadroom) + " mm over the open ground: a roof and what is under it); " + std::to_string(links.kerbsOver) + " made over something lower than " + std::to_string(kUnderCoverKerb) + " mm; "
			+ std::to_string(AvPxUnderCover_Alone(links, has1)) + " second grounds with no neighbour at all; " + std::to_string(kUnderCoverMostWallTests - testsLeft)
			+ " faces asked (" + std::to_string(untested) + " pairs past the most, read as walls); " + std::to_string(underCoverSteep)
			+ " pairs under cover crossed by a steep face that is no wall (it stops nothing); OPEN GROUND, counted only (today's rule asks for no wall): of the pairs within the limit "
			+ std::to_string(openWalled) + " have a wall between their middles, " + std::to_string(openDoored) + " a shut door's face, " + std::to_string(openKerbed) + " something low, "
			+ std::to_string(steepMet - underCoverSteep) + " a steep face; "
			+ std::to_string((Platform_Ticks() - started) * 1000 / std::max<int64_t>(1, Platform_TicksPerSecond())) + " ms");

		AvPxSnowProbePlace const &probe = AvPxSnowProbe();

		if (probe.set)
		{
			TellUnderCoverAt(m, (double)probe.x, (double)probe.z, "the probe");
		}
	}

	// THE GROUND UNDER THE SKY, ONE LOOKUP FOR THE BALLS AND THE DUSTY STREAM: the first face a line from the sky meets going down at (x, z) (TopFaceAt),
	// over the level's polygons and the map's per-cell lists of the polygons near each cell. During the make it reads the make's own lists; at the
	// make's end they are kept (moved, not copied) for the level, so the stream's lips, made later with the cut, ask the very same ground as the balls
	// (one source: the two can't disagree on an edge). Freed when the next level's make starts, as the build-up's own lists are; held until then.
	struct GroundView
	{
		std::vector<AlienWaysPolygon> const *polygons;
		std::vector<std::vector<int> > const *buckets;   // per cell (z * cellsX + x): the polygons near it
		double originX, originZ, cell;
		long long cellsX, cellsZ;
		double lineStart, bottom;                         // the line goes from the sky (lineStart) down to bottom (y grows down)
	};

	std::vector<AlienWaysPolygon> keptPolygons;
	std::vector<std::vector<int> > keptBuckets;
	GroundView keptGround = { nullptr, nullptr, 0.0, 0.0, 0.0, 0, 0, 0.0, 0.0 };

	// The ground's y at (x, z) by view v: false where there is none to find (no lists, a place that is no number or off the map, no face under the
	// sky there). The place is checked before it becomes a cell (Tao 3: a caller's numbers are not trusted)
	bool GroundAtIn(GroundView const &v, double x, double z, double *groundY)
	{
		if (!v.polygons || !v.buckets || !groundY || IsNaN(v.cell) || !(v.cell > 0.0) || !IsRealNumber(x) || !IsRealNumber(z))
		{
			return false;
		}

		double const fx = std::floor((x - v.originX) / v.cell), fz = std::floor((z - v.originZ) / v.cell);

		if (!IsRealNumber(fx) || !IsRealNumber(fz) || !(fx >= 0.0 && fz >= 0.0 && fx < (double)v.cellsX && fz < (double)v.cellsZ))
		{
			return false;
		}

		size_t const c = (size_t)((long long)fz * v.cellsX + (long long)fx);

		if (c >= v.buckets->size())
		{
			return false;
		}

		int16_t face[3];
		bool fromBelow = false;
		long long lids = 0;

		return TopFaceAt(*v.polygons, (*v.buckets)[c], x, z, v.lineStart, v.bottom, groundY, face, &fromBelow, &lids) >= 0;
	}

	// DOES THE FLOOR REALLY DROP AWAY at an edge (x, z) whose own height is edgeY, going out along (outX, outZ): the ground kAvPxEdgeLookOut out is
	// kAvPxEdgeDropsFrom or more below the edge. No ground found out there is no drop. On the floor's own height a smooth run of ground floors can't pass
	// (a floor is at most about 55 degrees, kSteepUp; this needs about 56): what passes is a hard angle, a floor's end over a drop
	bool DropsAwayIn(GroundView const &v, double x, double z, double edgeY, double outX, double outZ, double *footY)
	{
		double foot = 0.0;
		bool const found = GroundAtIn(v, x + outX * (double)kAvPxEdgeLookOut, z + outZ * (double)kAvPxEdgeLookOut, &foot);

		if (footY)
		{
			*footY = foot;
		}

		return found && foot - edgeY >= (double)kAvPxEdgeDropsFrom;
	}
}

namespace
{
	// THE TRAILS' OWN STATE: each texel's change to the snow's top in mm (less than 0: pressed in; more: a rim), and each walker's last print
	std::vector<float> trailChange;

	struct Walker
	{
		double x = 0.0, z = 0.0;   // where its last print was made
		bool left = false;         // which foot is next
		unsigned seen = 0;         // the frame it was last seen on the ground
	};

	std::map<void const *, Walker> walkers;
	unsigned trailFrames = 0;
	long long printsMade = 0, printsOnNoSnow = 0, walkersSeen = 0, playerOnFloor = 0, playerSeen = 0, objectsStamped = 0, objectsPastCap = 0;   // for the log, every 300 frames

	// How each kind of character walks: the length of its stride, its foot's length and width, how far a foot is to the side of its middle (mm)
	struct Gait
	{
		double stride, length, width, side;
	};

	bool GaitOf(int type, Gait *gait)
	{
		switch (type)
		{
			case I_BehaviourMarinePlayer:
			case I_BehaviourPredatorPlayer:
			case I_BehaviourMarine:
			case I_BehaviourPredator:
			case I_BehaviourNetGhost:
				*gait = { 700.0, 340.0, 190.0, 160.0 };   // a boot in snow leaves a print wider than the boot
				return true;
			case I_BehaviourAlienPlayer:
			case I_BehaviourAlien:
			case I_BehaviourPredatorAlien:
				*gait = { 500.0, 260.0, 170.0, 180.0 };
				return true;
			case I_BehaviourQueenAlien:
				*gait = { 1400.0, 700.0, 400.0, 600.0 };
				return true;
			case I_BehaviourXenoborg:
				*gait = { 900.0, 420.0, 260.0, 300.0 };
				return true;
			case I_BehaviourFaceHugger:
				*gait = { 150.0, 90.0, 90.0, 40.0 };
				return true;
			default:
				return false;
		}
	}

	// WHAT THE TRAILS SEND THE CARD (AvPxBuildUpCard): only with the card on (-dev -rendersnowcard) and a map it steps, so nothing piles up unsent
	template <typename Change>
	void SendToCard(Change change)
	{
		if (AvPxSnowCard_On() && AvPxBuildUpCardInputs.made)
		{
			change(AvPxBuildUpCardInputs);
		}
	}

	// one press sent, or counted past the frame's cap
	void StampToCard(AvPxBuildUpCardStamp const &stamp)
	{
		SendToCard([&](AvPxBuildUpCard &card)
		{
			if ((int)card.stamps.size() < kAvPxCardMostStamps)
			{
				card.stamps.push_back(stamp);
			}
			else
			{
				card.stampsDropped++;
			}
		});
	}

	// The snow lying at a place of the world (mm), from the build-up's cell there
	double SnowAt(double x, double z)
	{
		for (AvPxBuildUpModule const &m : AvPxBuildUpModules)
		{
			int const cx = (int)std::floor((x - m.originX) / m.cellSize), cz = (int)std::floor((z - m.originZ) / m.cellSize);

			if (cx >= 0 && cz >= 0 && cx < m.cellsX && cz < m.cellsZ && m.open[(size_t)cz * (size_t)m.cellsX + (size_t)cx])
			{
				return m.snow[(size_t)cz * (size_t)m.cellsX + (size_t)cx];
			}
		}

		return 0.0;
	}

	// One foot pressed into the snow: an ellipse along the way it walks (dirX, dirZ: unit), pressed in by press mm, with a rim rim mm high round it
	void StampFoot(double x, double z, double dirX, double dirZ, double length, double width, double press, double rim)
	{
		int const size = AvPxTrail.size;
		double const cell = AvPxTrail.cellSize, a = length * 0.5, b = width * 0.5, rimShare = 0.45;
		double const reach = (a > b ? a : b) * (1.0 + rimShare) + cell;
		int const tx0 = (int)std::floor((x - reach - AvPxTrail.originX) / cell), tx1 = (int)std::floor((x + reach - AvPxTrail.originX) / cell);
		int const tz0 = (int)std::floor((z - reach - AvPxTrail.originZ) / cell), tz1 = (int)std::floor((z + reach - AvPxTrail.originZ) / cell);

		for (int tz = std::max(0, tz0); tz <= std::min(size - 1, tz1); tz++)
		{
			for (int tx = std::max(0, tx0); tx <= std::min(size - 1, tx1); tx++)
			{
				double const px = AvPxTrail.originX + (tx + 0.5) * cell - x, pz = AvPxTrail.originZ + (tz + 0.5) * cell - z;
				double const u = px * dirX + pz * dirZ, v = -px * dirZ + pz * dirX;
				double const e = std::sqrt((u / a) * (u / a) + (v / b) * (v / b));
				float &change = trailChange[(size_t)tz * (size_t)size + (size_t)tx];

				// A SOFT PRINT: a bowl a little deeper at its middle, its wall easing up from 55% of the way out to the edge, and the snow pushed up round it
				// in a rounded rim, highest just past the edge; one smooth profile, so up close a print is no blob of texels
				auto ease = [](double from, double to, double at) { double s = (at - from) / (to - from); s = s < 0.0 ? 0.0 : (s > 1.0 ? 1.0 : s); return s * s * (3.0 - 2.0 * s); };
				double const value = -press * (1.0 - 0.25 * e * e) * (1.0 - ease(0.55, 1.0, e)) + rim * ease(0.8, 1.05, e) * (1.0 - ease(1.05, 1.0 + rimShare, e));

				if (value < 0.0)
				{
					change = (float)std::min((double)change, value);
				}
				else if (value > 0.0 && change >= 0.0f)
				{
					change = (float)std::max((double)change, value);
				}
			}
		}
	}

	// The ground's y at a place of the world (the build-up's open cell there); false where there is none
	bool GroundAt(double x, double z, double *y)
	{
		for (AvPxBuildUpModule const &m : AvPxBuildUpModules)
		{
			int const cx = (int)std::floor((x - m.originX) / m.cellSize), cz = (int)std::floor((z - m.originZ) / m.cellSize);

			if (cx >= 0 && cz >= 0 && cx < m.cellsX && cz < m.cellsZ && m.open[(size_t)cz * (size_t)m.cellsX + (size_t)cx])
			{
				*y = m.groundY[(size_t)cz * (size_t)m.cellsX + (size_t)cx];
				return true;
			}
		}

		return false;
	}

	// AN OBJECT'S PLACE IN THE SNOW: its shape's floor rectangle (centre cx, cz; its two half-sides along the unit ways (ax, az) and (bx, bz), mm) kept
	// clear of snow while it lies there (pressed down to the snow lying round it), with the snow built up in a rim against its sides
	void StampObject(double cx, double cz, double ax, double az, double halfA, double bx, double bz, double halfB, double press, double rim)
	{
		int const size = AvPxTrail.size;
		double const cell = AvPxTrail.cellSize, rimWidth = 150.0;
		double const reach = halfA + halfB + rimWidth + cell;
		int const tx0 = (int)std::floor((cx - reach - AvPxTrail.originX) / cell), tx1 = (int)std::floor((cx + reach - AvPxTrail.originX) / cell);
		int const tz0 = (int)std::floor((cz - reach - AvPxTrail.originZ) / cell), tz1 = (int)std::floor((cz + reach - AvPxTrail.originZ) / cell);
		auto ease = [](double from, double to, double at) { double s = (at - from) / (to - from); s = s < 0.0 ? 0.0 : (s > 1.0 ? 1.0 : s); return s * s * (3.0 - 2.0 * s); };

		for (int tz = std::max(0, tz0); tz <= std::min(size - 1, tz1); tz++)
		{
			for (int tx = std::max(0, tx0); tx <= std::min(size - 1, tx1); tx++)
			{
				double const px = AvPxTrail.originX + (tx + 0.5) * cell - cx, pz = AvPxTrail.originZ + (tz + 0.5) * cell - cz;
				double const u = std::fabs(px * ax + pz * az) - halfA, v = std::fabs(px * bx + pz * bz) - halfB;
				double const outside = std::max(u, v);   // mm past the rectangle's nearer side (less than 0: inside)
				double const value = -press * (1.0 - ease(-60.0, 0.0, outside)) + rim * ease(-20.0, 20.0, outside) * (1.0 - ease(20.0, rimWidth, outside));
				float &change = trailChange[(size_t)tz * (size_t)size + (size_t)tx];

				if (value < 0.0)
				{
					change = (float)std::min((double)change, value);
				}
				else if (value > 0.0 && change >= 0.0f)
				{
					change = (float)std::max((double)change, value);
				}
			}
		}
	}

	// Each frame: the window follows the player, every character on the ground leaves a print at each stride, and the prints fill back with the
	// snowfall (rate: mm a second). The values the readers see are written when anything moved
	void TrailFrame(double seconds)
	{
		int const size = AvPxTrail.size;

		if (size <= 0 || trailChange.size() != (size_t)size * (size_t)size || !(AvPxBuildUpLayers & kAvPxBuildUpSnow))
		{
			return;
		}

		trailFrames++;
		bool moved = false;
		double const cell = AvPxTrail.cellSize, half = 0.5 * size * cell;

		// THE WINDOW follows the player: once he is within 5 m of an edge, the window is centred on him again, by whole texels
		if (Player && Player->ObStrategyBlock && Player->ObStrategyBlock->DynPtr)
		{
			double const px = Player->ObStrategyBlock->DynPtr->Position.vx, pz = Player->ObStrategyBlock->DynPtr->Position.vz;

			if (std::fabs(px - (AvPxTrail.originX + half)) > half - 5000.0 || std::fabs(pz - (AvPxTrail.originZ + half)) > half - 5000.0)
			{
				int const newX = (int)(std::floor((px - half) / cell) * cell), newZ = (int)(std::floor((pz - half) / cell) * cell);
				int const shiftX = (newX - AvPxTrail.originX) / (int)cell, shiftZ = (newZ - AvPxTrail.originZ) / (int)cell;
				std::vector<float> shifted((size_t)size * (size_t)size, 0.0f);

				for (int tz = 0; tz < size; tz++)
				{
					int const from = tz + shiftZ;

					if (from < 0 || from >= size)
					{
						continue;
					}

					for (int tx = 0; tx < size; tx++)
					{
						int const fromX = tx + shiftX;

						if (fromX >= 0 && fromX < size)
						{
							shifted[(size_t)tz * (size_t)size + (size_t)tx] = trailChange[(size_t)from * (size_t)size + (size_t)fromX];
						}
					}
				}

				trailChange.swap(shifted);
				AvPxTrail.originX = newX;
				AvPxTrail.originZ = newZ;
				SendToCard([&](AvPxBuildUpCard &card) { card.trailShiftX += shiftX; card.trailShiftZ += shiftZ; });
				moved = true;
			}
		}

		// THE PRINTS: every character standing on the ground, at each stride, one foot after the other, to the side of its way
		for (int i = 0; i < NumActiveStBlocks; i++)
		{
			STRATEGYBLOCK const *const sb = ActiveStBlockList[i];
			Gait gait;

			if (sb && Player && sb == Player->ObStrategyBlock)
			{
				playerSeen++;
				playerOnFloor += sb->DynPtr && sb->DynPtr->IsInContactWithFloor ? 1 : 0;
			}

			if (!sb || !sb->DynPtr || !GaitOf((int)sb->I_SBtype, &gait) || !sb->DynPtr->IsInContactWithFloor)
			{
				continue;
			}

			walkersSeen++;

			double const x = sb->DynPtr->Position.vx, z = sb->DynPtr->Position.vz;
			Walker &w = walkers[(void const *)sb];

			if (w.seen == 0 || trailFrames - w.seen > 30)
			{
				w.x = x;   // new, or back on the ground after a while: its first print is a stride on
				w.z = z;
			}

			w.seen = trailFrames;
			double const dx = x - w.x, dz = z - w.z, travelled = std::sqrt(dx * dx + dz * dz);

			if (travelled < gait.stride)
			{
				continue;
			}

			double const dirX = dx / travelled, dirZ = dz / travelled, side = w.left ? -1.0 : 1.0;
			double const footX = x - dirZ * side * gait.side, footZ = z + dirX * side * gait.side;
			double const snow = SnowAt(footX, footZ);

			// the card is sent every stride, and decides by its own snow there (the press below is the same: 85% of the snow, a rim 12% of it, at most
			// 30 mm, nothing on 4 mm or less)
			StampToCard({ 0, (float)footX, (float)footZ, (float)dirX, (float)dirZ, (float)-dirZ, (float)dirX, (float)(gait.length * 0.5), (float)(gait.width * 0.5),
				0.85f, 0.0f, 0.12f, 30.0f, 4.0f });

			if (snow > 4.0)
			{
				StampFoot(footX, footZ, dirX, dirZ, gait.length, gait.width, snow * 0.85, std::min(30.0, snow * 0.12));
				moved = true;
				printsMade++;
			}
			else
			{
				printsOnNoSnow++;
			}

			w.left = !w.left;
			w.x = x;
			w.z = z;
		}

		// THE OBJECTS LYING ON THE SNOW (2026-12-22): every object with a shape that rests on the ground (a pickup, a crate, a body, anything that is
		// not a walker) keeps its floor rectangle clear of snow while it lies there, with the snow built up against its sides. Taken away, moved or
		// destroyed, it is stamped no more: its bare shape stays where it lay, rim and all, and fills back slowly like a print. Only those in the
		// trail map's window, the nearest kMostObjects of them each frame (Tao 3: a level with thousands of objects costs no more than that)
		// (every 4 frames: the snow rises little in between, and the map is written again only then)
		if ((trailFrames % 4u) == 0u)
		{
			int const kMostObjects = 512;
			double const windowX = AvPxTrail.originX + half, windowZ = AvPxTrail.originZ + half;
			std::vector<std::pair<double, STRATEGYBLOCK const *> > lying;

			for (int i = 0; i < NumActiveStBlocks; i++)
			{
				STRATEGYBLOCK const *const sb = ActiveStBlockList[i];
				Gait gait;

				if (!sb || !sb->SBdptr || GaitOf((int)sb->I_SBtype, &gait) || (Player && sb == Player->ObStrategyBlock))
				{
					continue;   // no shape, or a walker (its feet are its prints)
				}

				DISPLAYBLOCK const *const db = sb->SBdptr;
				double const dx = db->ObWorld.vx - windowX, dz = db->ObWorld.vz - windowZ;

				if (std::fabs(dx) < half && std::fabs(dz) < half)
				{
					lying.push_back(std::make_pair(dx * dx + dz * dz, sb));
				}
			}

			if ((int)lying.size() > kMostObjects)
			{
				std::nth_element(lying.begin(), lying.begin() + kMostObjects, lying.end());
				objectsPastCap += (long long)lying.size() - kMostObjects;
				lying.resize((size_t)kMostObjects);
			}

			for (auto const &entry : lying)
			{
				DISPLAYBLOCK *const db = entry.second->SBdptr;
				double const halfX = 0.5 * (db->ObMaxX - db->ObMinX), halfZ = 0.5 * (db->ObMaxZ - db->ObMinZ);

				// a shape with no floor to speak of, or one too big to be an object lying about (a lift, a platform)
				if (halfX < 20.0 || halfZ < 20.0 || halfX * halfZ * 4.0 > 9.0e6)
				{
					continue;
				}

				// its floor rectangle's middle and its two sides' ways, turned as the object is (the game's own turn, RotateVector)
				VECTORCH middle = { (db->ObMaxX + db->ObMinX) / 2, db->ObMaxY, (db->ObMaxZ + db->ObMinZ) / 2 };
				VECTORCH sideA = { 1000, 0, 0 }, sideB = { 0, 0, 1000 };
				RotateVector(&middle, &db->ObMat);
				RotateVector(&sideA, &db->ObMat);
				RotateVector(&sideB, &db->ObMat);
				double const x = db->ObWorld.vx + middle.vx, y = db->ObWorld.vy + middle.vy, z = db->ObWorld.vz + middle.vz;
				double const lenA = std::sqrt((double)sideA.vx * sideA.vx + (double)sideA.vz * sideA.vz), lenB = std::sqrt((double)sideB.vx * sideB.vx + (double)sideB.vz * sideB.vz);
				double ground = 0.0;

				// resting on the ground: its lowest point within 30 cm of the ground there (y grows down), and its sides lying flat enough to have a floor
				if (lenA < 300.0 || lenB < 300.0 || !GroundAt(x, z, &ground) || std::fabs(y - ground) > 300.0)
				{
					continue;
				}

				double const snow = SnowAt(x, z);

				// the card is sent every object lying still on the ground, and decides by its own snow there (as below: pressed past the whole of it by
				// 20 mm, a rim a quarter of it, at most 80 mm, nothing on 2 mm or less)
				StampToCard({ 1, (float)x, (float)z, (float)(sideA.vx / lenA), (float)(sideA.vz / lenA), (float)(sideB.vx / lenB), (float)(sideB.vz / lenB),
					(float)halfX, (float)halfZ, 1.0f, 20.0f, 0.25f, 80.0f, 2.0f });

				if (snow > 2.0)
				{
					// pressed past the whole of the snow there (a print presses 85%), so the drawing can tell an object's place, bare to the ground, from a dent
					StampObject(x, z, sideA.vx / lenA, sideA.vz / lenA, halfX, sideB.vx / lenB, sideB.vz / lenB, halfZ, snow + 20.0, std::min(80.0, snow * 0.25));
					objectsStamped++;
					moved = true;
				}
			}
		}

		// the walkers gone for a long while are let go
		for (auto it = walkers.begin(); it != walkers.end();)
		{
			if (trailFrames - it->second.seen > 600)
			{
				it = walkers.erase(it);
			}
			else
			{
				++it;
			}
		}

		// THEY FILL BACK slowly: snow falls into a print as fast as round it, so a print keeps its depth under the snow; the wind smooths it, at 15% of
		// the snowfall's rate (a rim settles at 10%)
		double const fill = 0.15 * rate * seconds;
		SendToCard([&](AvPxBuildUpCard &card) { card.trailFill += fill; });
		bool filled = false;

		for (float &change : trailChange)
		{
			if (change < 0.0f)
			{
				change = (float)std::min(0.0, change + fill);
				filled = true;
			}
			else if (change > 0.0f)
			{
				change = (float)std::max(0.0, change - fill * (0.10 / 0.15));
				filled = true;
			}
		}

		if ((trailFrames % 300u) == 0u)
		{
			LogString("AvPx trail: " + std::to_string(printsMade) + " prints made so far, " + std::to_string(printsOnNoSnow) + " strides on too little snow to print, "
				+ std::to_string(walkersSeen) + " walker-frames on the floor; the player on the floor " + std::to_string(playerOnFloor) + " of " + std::to_string(playerSeen)
				+ " frames; " + std::to_string(objectsStamped) + " object-frames lying in the snow (" + std::to_string(objectsPastCap) + " past the cap); the window at " + std::to_string(AvPxTrail.originX) + ", " + std::to_string(AvPxTrail.originZ));
		}

		// what the readers see: on a print or a move at once, the filling back every 4 frames
		if (moved || (filled && (trailFrames % 4u) == 0u))
		{
			for (size_t k = 0; k < trailChange.size(); k++)
			{
				long const value = std::lround(trailChange[k]) + kAvPxTrailNoChange;
				AvPxTrail.top[k] = (uint16_t)(value < 0 ? 0 : (value > 65535 ? 65535 : value));
			}

			AvPxTrail.version++;
		}
	}
}

namespace
{
	// THE BALLS' OWN STATE, per ball: the map cell whose snow it grows from (the snow lying at its edge, on its high side); the ground it would fall to;
	// its own growth and lean (a seeded share, so the edge bubbles unevenly, the same on every run)
	std::vector<size_t> ballCell;
	std::vector<int> ballLip;
	std::vector<float> ballFootY, ballGrow, ballLeanShare;

	// THE FLOATING GUARD (made once with the balls): the ground found straight under each ball, 10 cm in on its snow's side, and whether that ground lies
	// more than kBallMostAboveGround below the ball. Such a ball would hang in the air (an end ball at a slot in a roof takes its cell's roof height), so it
	// is never grown. Also the 25 cm open mask there (1 open, 0 not, 2 no mask), for the log of the balls near the eye.
	double const kBallMostAboveGround = 200.0;   // mm
	std::vector<float> ballFloorY;
	std::vector<uint8_t> ballFloating, ballMask;
	long long ballsFloating = 0;

	// The lying snow's full height over its floor (mm) for a depth (mm): the ground's own mound sums without their spots (floodSnowGround.vsh)
	double LyingHeight(double depth)
	{
		return depth + 1.4 * depth / (1.0 + depth / 150.0);
	}

	// THE WAVES' FRAME (water on the card; asked for in these words, relayed 2026-12-23: "we can use it to pass water deformation from player/creatures?"): what
	// the card needs to step the waves bodies make (avpx_weather_buildup.h AvPxBuildUpCard, snowCardWaves.psh). The window follows the player as the snow's trail does
	// (centred on the player again, by whole texels, once within 5 m of an edge); each character that moved since the last frame is a body, with its speed from the two
	// places (a jump of more than 20 m a second is a new place, not a speed); the eight nearest the player are sent. Whether there is water under a body is the
	// card's to know: nothing here reads the water
	struct WaveBody
	{
		double x = 0.0, z = 0.0;   // where it was last frame
		unsigned seen = 0;         // the frame it was last seen
	};

	std::map<void const *, WaveBody> waveBodies;
	unsigned waveFrames = 0;

	void WavesFrame(double seconds)
	{
		AvPxBuildUpCard &card = AvPxBuildUpCardInputs;

		if (!waterMaterial || !AvPxSnowCard_On() || !card.made || !Player || !Player->ObStrategyBlock || !Player->ObStrategyBlock->DynPtr)
		{
			card.wavesSize = 0;
			card.bodies.clear();
			return;
		}

		waveFrames++;
		double const cell = kAvPxTrailCell, half = 0.5 * kAvPxTrailSize * cell;
		double const px = Player->ObStrategyBlock->DynPtr->Position.vx, pz = Player->ObStrategyBlock->DynPtr->Position.vz;

		if (card.wavesSize == 0 || std::fabs(px - (card.wavesOriginX + half)) > half - 5000.0 || std::fabs(pz - (card.wavesOriginZ + half)) > half - 5000.0)
		{
			int const newX = (int)(std::floor((px - half) / cell) * cell), newZ = (int)(std::floor((pz - half) / cell) * cell);

			if (card.wavesSize != 0)
			{
				// (held to the picture's own size either way: past it nothing of the old picture is left to carry over)
				long long const shiftX = ((long long)newX - card.wavesOriginX) / (long long)cell, shiftZ = ((long long)newZ - card.wavesOriginZ) / (long long)cell;
				card.wavesShiftX = (int)std::max<long long>(-2 * kAvPxTrailSize, std::min<long long>(2 * kAvPxTrailSize, card.wavesShiftX + shiftX));
				card.wavesShiftZ = (int)std::max<long long>(-2 * kAvPxTrailSize, std::min<long long>(2 * kAvPxTrailSize, card.wavesShiftZ + shiftZ));
			}

			card.wavesOriginX = newX;
			card.wavesOriginZ = newZ;
			card.wavesSize = kAvPxTrailSize;
		}

		card.wavesOwed = std::min(card.wavesOwed + (seconds > 0.0 ? seconds : 0.0), 4.0 / 60.0);
		card.bodies.clear();
		std::vector<std::pair<double, AvPxBuildUpCardBody>> found;

		for (int i = 0; i < NumActiveStBlocks; i++)
		{
			STRATEGYBLOCK const *const sb = ActiveStBlockList[i];
			Gait gait;

			if (!sb || !sb->DynPtr || !GaitOf((int)sb->I_SBtype, &gait))
			{
				continue;
			}

			double const x = sb->DynPtr->Position.vx, y = sb->DynPtr->Position.vy, z = sb->DynPtr->Position.vz;
			WaveBody &was = waveBodies[sb];
			bool const known = was.seen + 1 == waveFrames;
			double const vx = known && seconds > 0.0001 ? (x - was.x) / seconds : 0.0, vz = known && seconds > 0.0001 ? (z - was.z) / seconds : 0.0;
			double const speed = std::hypot(vx, vz);
			was.x = x;
			was.z = z;
			was.seen = waveFrames;

			if (speed > 50.0 && speed <= 20000.0 && found.size() < 4096)
			{
				found.push_back({ std::hypot(x - px, z - pz), { (float)x, (float)y, (float)z, (float)(gait.side + gait.width), (float)vx, (float)vz } });
			}
		}

		std::sort(found.begin(), found.end(), [](std::pair<double, AvPxBuildUpCardBody> const &a, std::pair<double, AvPxBuildUpCardBody> const &b) { return a.first < b.first; });

		for (size_t k = 0; k < found.size(); k++)
		{
			if ((int)card.bodies.size() < kAvPxCardMostBodies)
			{
				card.bodies.push_back(found[k].second);
			}
			else
			{
				card.bodiesPastCap++;
			}
		}

		// (a body not seen for ten seconds of frames is forgotten, so the list never grows with the level's dead)
		if (waveFrames % 600 == 0)
		{
			for (auto it = waveBodies.begin(); it != waveBodies.end();)
			{
				it = (waveFrames - it->second.seen > 600) ? waveBodies.erase(it) : std::next(it);
			}
		}
	}

	// THE LIGHTS THAT GLINT ON THE WATER (water_glints.h; asked about in these words, relayed 2026-12-23: "Why don't I see like the flare reflection then?"): this
	// frame's burning flares are put forward with their place, their light's own strength (it flickers as the game's light does, and dies as the flare burns out)
	// and its colour; the nearest the player are sent up. A FLARE THE GAME IS NOT SHOWING HAS NO LIGHT TO READ (its display block is there only while the game
	// draws its room), and none of it glints: a flare burning in a room that is not drawn glints on no water, not even water seen through a door. Whether there
	// is water near a flare is the card's to know: nothing here reads the water. The same guards as the waves' frame beside it
	void GlintsFrame()
	{
		AvPxBuildUpCard &card = AvPxBuildUpCardInputs;

		card.glints.clear();

		if (!waterMaterial || !AvPxSnowCard_On() || !card.made || !Player || !Player->ObStrategyBlock || !Player->ObStrategyBlock->DynPtr)
		{
			return;
		}

		AvPxWaterGlintLight lights[kAvPxWaterGlintsLookedAt];
		int count = 0;

		for (int i = 0; i < NumActiveStBlocks && count < kAvPxWaterGlintsLookedAt; i++)
		{
			STRATEGYBLOCK const *const sb = ActiveStBlockList[i];

			if (!sb || sb->I_SBtype != I_BehaviourFlareGrenade || !sb->DynPtr || !sb->SBdptr || sb->SBdptr->ObNumLights < 1 || !sb->SBdptr->ObLights[0])
			{
				continue;
			}

			LIGHTBLOCK const &light = *sb->SBdptr->ObLights[0];
			// (the flare's light is 1 to 4 x 65536 bright, less as it burns out; its colour's parts are 0 to 255 x 256)
			AvPxWaterGlintLight const one = { (double)sb->DynPtr->Position.vx, (double)sb->DynPtr->Position.vy, (double)sb->DynPtr->Position.vz,
			                                  (double)light.LightBright / (4.0 * 65536.0),
			                                  (double)light.RedScale / 65280.0, (double)light.GreenScale / 65280.0, (double)light.BlueScale / 65280.0 };

			lights[count++] = one;
		}

		AvPxWaterGlint chosen[kAvPxWaterMostGlints];
		VECTORCH const &eye = Player->ObStrategyBlock->DynPtr->Position;
		int const taken = AvPxWaterGlints_Choose(lights, count, (double)eye.vx, (double)eye.vy, (double)eye.vz, chosen);

		card.glints.assign(chosen, chosen + taken);
	}

	// Each frame: each ball's size and lean from the snow at its edge
	void BallsFrame()
	{
		if (AvPxSnowBalls.empty() || AvPxBuildUpModules.empty() || !(AvPxBuildUpLayers & kAvPxBuildUpSnow) || waterMaterial)
		{
			return;
		}

		AvPxBuildUpModule const &m = AvPxBuildUpModules[0];

		for (size_t b = 0; b < AvPxSnowBalls.size(); b++)
		{
			AvPxSnowBall &ball = AvPxSnowBalls[b];

			// a ball with no ground under it is never grown (the floating guard, above)
			if (b < ballFloating.size() && ballFloating[b])
			{
				ball.radius = 0.0f;
				ball.lean = 0.0f;
				continue;
			}

			double const snow = ballCell[b] < m.snow.size() ? m.snow[ballCell[b]] : 0.0;
			double const lying = LyingHeight(snow);

			if (ball.kind == kAvPxSnowBallEnd)
			{
				ball.radius = (float)std::min(200.0, 0.5 * lying * ballGrow[b]);
				ball.lean = 0.0f;
				continue;
			}

			// a lip ball: half the lying snow's height, gone as the snow buries a drop no deeper than itself
			double const drop = ballFootY[b] - ball.y;
			double const buried = std::min(1.0, std::max(0.0, (drop - lying) / 150.0));
			ball.radius = (float)(std::min(250.0, 0.5 * lying * ballGrow[b]) * buried);
			ball.lean = (float)std::min(300.0, 0.45 * snow * ballLeanShare[b]);
		}

		// each stretch's box, as its balls are now
		for (AvPxSnowStretch &s : AvPxSnowStretches)
		{
			bool first = true;

			for (int b = s.firstBall; b < s.firstBall + s.count; b++)
			{
				AvPxSnowBall const &ball = AvPxSnowBalls[(size_t)b];
				float const reach = ball.radius + 20.0f;
				float const cx = ball.x + ball.outX * ball.lean, cz = ball.z + ball.outZ * ball.lean;
				float const x0 = std::min(ball.x, cx) - reach, x1 = std::max(ball.x, cx) + reach;
				float const z0 = std::min(ball.z, cz) - reach, z1 = std::max(ball.z, cz) + reach;
				float const y0 = ball.y - reach, y1 = ball.y + reach;
				s.x0 = first ? x0 : std::min(s.x0, x0);
				s.y0 = first ? y0 : std::min(s.y0, y0);
				s.z0 = first ? z0 : std::min(s.z0, z0);
				s.x1 = first ? x1 : std::max(s.x1, x1);
				s.y1 = first ? y1 : std::max(s.y1, y1);
				s.z1 = first ? z1 : std::max(s.z1, z1);
				first = false;
			}
		}

		AvPxSnowBallsVersion++;

		static unsigned frames = 0;

		if ((++frames % 300u) == 0u)
		{
			LogString("AvPx balls: " + std::to_string(AvPxSnowBalls.size()) + " balls, " + std::to_string(ballsFloating) + " never grown for hanging over no ground");
		}

		// ONCE, 600 frames in (about ten seconds, the snow grown by then): the balls within 6 m of the eye, nearest first (at most 32), so a run standing at
		// a place shows what kind each ball there is, where, how big, the ground under it and the open mask there
		if (frames == 600u && Player && Player->ObStrategyBlock && Player->ObStrategyBlock->DynPtr)
		{
			double const ex = Player->ObStrategyBlock->DynPtr->Position.vx, ey = Player->ObStrategyBlock->DynPtr->Position.vy, ez = Player->ObStrategyBlock->DynPtr->Position.vz;
			std::vector<std::pair<double, size_t> > near6;

			for (size_t b = 0; b < AvPxSnowBalls.size(); b++)
			{
				AvPxSnowBall const &ball = AvPxSnowBalls[b];
				double const dx = ball.x - ex, dy = ball.y - ey, dz = ball.z - ez, d2 = dx * dx + dy * dy + dz * dz;

				if (d2 <= 6000.0 * 6000.0)
				{
					near6.push_back(std::make_pair(d2, b));
				}
			}

			std::sort(near6.begin(), near6.end());
			LogString("AvPx balls near the eye (at " + std::to_string((long long)ex) + " " + std::to_string((long long)ey) + " " + std::to_string((long long)ez) + "): "
				+ std::to_string(near6.size()) + " within 6 m");

			for (size_t k = 0; k < near6.size() && k < 32u; k++)
			{
				size_t const b = near6[k].second;
				AvPxSnowBall const &ball = AvPxSnowBalls[b];
				LogString("AvPx ball " + std::to_string(b) + ": " + (ball.kind == kAvPxSnowBallLip ? "lip" : "end") + " at " + std::to_string((long long)ball.x) + " "
					+ std::to_string((long long)ball.y) + " " + std::to_string((long long)ball.z) + ", radius " + std::to_string((long long)ball.radius) + " mm, ground under "
					+ (b < ballFloorY.size() ? std::to_string((long long)ballFloorY[b]) : std::string("?")) + ", mask " + (b < ballMask.size() ? std::to_string((int)ballMask[b]) : std::string("?"))
					+ (b < ballFloating.size() && ballFloating[b] ? ", HANGING (never grown)" : ""));
			}
		}
	}
}

namespace
{
	double cardOwed = 0.0;   // seconds the card's steps haven't covered yet (AvPxBuildUp_Step), kept apart from the processor's own
	double cardTime = 0.0;   // the build-up's time the card's steps have reached

	// THE CARD'S INPUTS (AvPxBuildUpCard, the header): the level's one map, a picture's worth of numbers a cell, from the same arrays and numbers the
	// steps use (StepNow), so the card's passes do what the steps do. Snow only (the flood stays on the processor), one map only, and no larger a side
	// than the drawing takes (kFloodSnowMostCellsAside): past any of those the card has nothing, and the log says why.
	void MakeCardInputs()
	{
		AvPxBuildUpCard &card = AvPxBuildUpCardInputs;
		unsigned const nextVersion = card.version + 1u;
		card = AvPxBuildUpCard();
		card.version = nextVersion;
		cardOwed = 0.0;
		cardTime = 0.0;

		if (!(AvPxBuildUpLayers & kAvPxBuildUpSnow) || AvPxBuildUpModules.size() != 1 || snowShare.size() != 1 || snowCap.size() != 1)
		{
			LogString("AvPx build-up on the card: nothing to step (" + std::string(!(AvPxBuildUpLayers & kAvPxBuildUpSnow) ? "no snow" : "not one map") + ")");
			return;
		}

		AvPxBuildUpModule const &m = AvPxBuildUpModules[0];
		size_t const cells = (size_t)(m.cellsX > 0 ? m.cellsX : 0) * (size_t)(m.cellsZ > 0 ? m.cellsZ : 0);

		if (m.cellsX < 1 || m.cellsZ < 1 || m.cellsX > kFloodSnowMostCellsAside || m.cellsZ > kFloodSnowMostCellsAside || m.open.size() != cells
			|| m.groundY.size() != cells || snowShare[0].size() != cells || snowCap[0].size() != cells)
		{
			LogString("AvPx build-up on the card: nothing to step (the map is " + std::to_string(m.cellsX) + " x " + std::to_string(m.cellsZ) + " cells, past "
				+ std::to_string(kFloodSnowMostCellsAside) + " a side or with an array short)");
			return;
		}

		AvPxCardMaterialNumbers const numbers = AvPxCardMaterial_Numbers(cardMaterialKind);

		if (waterMaterial && (relief.size() != 1 || relief[0].size() != cells))
		{
			LogString("AvPx build-up on the card: nothing to step (water without the ground's unevenness for its map)");
			return;
		}

		card.cellsX = m.cellsX;
		card.cellsZ = m.cellsZ;
		card.water = waterMaterial;
		card.flux = waterMaterial && numbers.flux;
		card.fluxRoughness = (float)(AvPxCardMaterial_RoughnessAsked() >= 0.0 ? AvPxCardMaterial_RoughnessAsked() : numbers.roughness);   // the launch word's, for a test, else the table's
		card.fluxSpeedCap = (float)numbers.speedCapMms;
		card.fluxCalm = (float)kAvPxCardStepCalm;
		card.movingMms = (float)numbers.movingMms;
		card.sheenFromMms = (float)numbers.sheenFromMms;
		card.capMm = waterMaterial ? (float)numbers.capMm : 0.0f;
		card.waveMm = waterMaterial ? (float)(AvPxCardMaterial_WaveAsked() >= 0.0 ? AvPxCardMaterial_WaveAsked() : numbers.waveMm) : 0.0f;   // the launch word's, else the table's
		card.shallowCover = waterMaterial ? (float)((AvPxCardMaterial_ClearAsked() >= 0.0 ? AvPxCardMaterial_ClearAsked() : numbers.shallowPercent) / 100.0) : 0.0f;   // the launch word's, else the table's
		card.cellMm = (float)m.cellSize;
		card.leastY = (double)levelLeastY;
		card.mostY = (double)levelMostY;
		card.cells.assign(1u, std::vector<float>(cells * 4u));   // (the first sheet's: the ground under the sky)
		card.lips.assign(cells * 4u, -1.0f);

		long long rained = 0, backs = 0;   // WATER: the cells the rain is made on, and the ceilings' backs it is not made on

		for (size_t c = 0; c < cells; c++)
		{
			card.cells[0][c * 4u + 0u] = m.open[c] ? 1.0f : 0.0f;
			// WATER (card_material.h): every open cell of REAL GROUND gets the rain alike, a ceiling's back gets none and drains (RAIN ONLY WHERE THERE IS SKY); each
			// holds the material's cap, and its ground carries the small unevenness the old flood runs over too, so water gathers in round puddles on a flat floor
			bool const back = waterMaterial && m.open[c] && c < m.floor.size() && AvPxBuildUp_FloorIsACeilingsBack(m.floor[c]);

			rained += (waterMaterial && m.open[c] && !back) ? 1 : 0;
			backs += back ? 1 : 0;
			card.cells[0][c * 4u + 1u] = waterMaterial ? AvPxCardMaterial_RainShareOf(back) : snowShare[0][c];
			card.cells[0][c * 4u + 2u] = waterMaterial ? (float)numbers.capMm : std::max(1.0f, snowCap[0][c]);   // never 0: the spread divides by it
			card.cells[0][c * 4u + 3u] = (float)m.groundY[c] + (waterMaterial ? relief[0][c] : 0.0f);
		}

		if (waterMaterial)
		{
			LogString("AvPx card material: the rain is made on " + std::to_string(rained) + " cells of real ground; " + std::to_string(backs) + " cells are the backs of ceilings: no rain is made on them, and water that reaches one drains away ("
				+ std::to_string((int)(kAvPxCardBackDrains * 100.0)) + " in 100 of it each sixtieth of a second)");
		}

		// THE WATER'S NEIGHBOURS, AS A TABLE (water_under_cover.h): for the flux, the place each cell's water passes to on each side. With ONE SHEET that is the open cell
		// beside it: what the flux and the fall worked out for themselves before the table, so the water is the same. With a SECOND SHEET (the level's start found grounds
		// under cover: underCover) the table is the one made then, over both sheets, and the second sheet's cells and its own table are sent with it: a yard's cell beside
		// a bridge then has the ground under the deck for its neighbour
		card.next.clear();

		// A SHEET A FLOOR, WHEN ASKED (-dev -rendercardfloors; card_material.h): the card's lists are the level's own floors' (water_under_cover.h
		// AvPxUnderCover_CardLists): the first sheet's cells as laid above, every floor under cover on its own sheet, the table over them with the falls of their
		// own written in. A door's cell is then named with the sheet of the floor under its face. If the floors do not fit this map's cells the card is handed
		// today's two sheets, and the log says so
		bool laidByFloors = false;

		if (card.flux && AvPxCardFloors_Asked())
		{
			std::vector<std::vector<float> > byCells, byTable;
			long long marked = 0, notMarked = 0;

			if (floorsKept.made && floorsKept.fits && floorsKept.underSheet.size() == cells
				&& AvPxUnderCover_CardLists(m.cellsX, m.cellsZ, floorsKept.floors, floorsKept.links, floorsKept.falls, card.cells[0], (float)numbers.capMm, &byCells, &byTable, &marked, &notMarked))
			{
				std::string perSheet;
				long long doorCells = 0;

				for (size_t s = 0; s < byCells.size(); s++)
				{
					long long with = 0;

					for (size_t c = 0; c < cells; c++)
					{
						with += byCells[s][c * 4u] > 0.5f ? 1 : 0;
					}

					perSheet += std::string(s ? " / " : "") + std::to_string(with);
				}

				card.cells = byCells;
				card.next = byTable;
				card.parts = floorsKept.floors.part;   // (a sheet each, a cell each: checked for its size where it is read)
				card.doors.assign(cells, 0.0f);
				card.doorUnder.assign(cells, -1.0f);

				for (size_t c = 0; c < cells; c++)
				{
					int const floor = c < m.floor.size() ? m.floor[c] : -1;
					int const itsDoor = (floor >= 0 && (size_t)floor < AvPxBuildUpFloors.size()) ? AvPxBuildUpFloors[(size_t)floor].door : 0;
					int const under = floorsKept.underSheet[c];
					int const door = AvPxUnderCover_DoorOfCell(m.open[c] != 0, under >= 1, itsDoor, AvPxRainDoors::kMost);

					card.doors[c] = (float)door;
					card.doorUnder[c] = door != 0 ? (float)under : -1.0f;
					doorCells += door != 0 ? 1 : 0;
				}

				if (doorCells == 0)
				{
					card.doors.clear();
					card.doorUnder.clear();
				}

				laidByFloors = true;
				LogString("AvPx card material: A SHEET A FLOOR (-rendercardfloors): the card is handed " + std::to_string(byCells.size()) + " sheets from the level's own floors, cells with a ground a sheet "
					+ perSheet + "; " + std::to_string(marked) + " falls of their own written in the table (" + std::to_string(notMarked) + " could not be: their cells are not side by side, or the side has a partner); "
					+ std::to_string(doorCells) + " cells have a door's moving face over a floor");
			}
			else
			{
				LogString("AvPx card material: a sheet a floor was asked (-rendercardfloors) and the level's floors do not fit this map's cells (or none were made), so the card is handed today's two sheets");
			}
		}

		if (card.flux && !laidByFloors)
		{
			bool const twoSheets = underCover.made && underCover.has1.size() == cells && underCover.ground1.size() == cells && underCover.links.next.size() == cells * 8u;
			AvPxUnderCoverLinks oneSheet;
			AvPxUnderCoverLinks const *links = twoSheets ? &underCover.links : nullptr;

			if (!links)
			{
				std::vector<uint8_t> const noCover(cells, 0);
				std::vector<float> ground(cells, 0.0f);
				std::vector<float> const groundUnder(cells, 0.0f);

				for (size_t c = 0; c < cells; c++)
				{
					ground[c] = card.cells[0][c * 4u + 3u];
				}

				if (AvPxUnderCover_Link(m.cellsX, m.cellsZ, m.open, ground, noCover, groundUnder, numbers.pipeLimit, [](int, size_t, int, size_t) { return (int)kAvPxUnderCoverClear; }, &oneSheet))
				{
					links = &oneSheet;
				}
			}

			if (links)
			{
				card.next.assign(1u, std::vector<float>(cells * 4u, -1.0f));

				for (size_t i = 0; i < cells * 4u; i++)
				{
					card.next[0][i] = (float)links->next[i];   // the first sheet's part of the table: a place (sheet x cells + cell), or none
				}
			}
			else
			{
				card.flux = false;
				LogString("AvPx card material: no table of neighbours could be made for the water's flux, so the water runs the pair rule");
			}

			if (twoSheets && card.flux)
			{
				// THE SECOND SHEET's cells and its part of the table: the grounds under cover
				card.cells.push_back(std::vector<float>(cells * 4u, 0.0f));
				card.next.push_back(std::vector<float>(cells * 4u, -1.0f));

				for (size_t c = 0; c < cells; c++)
				{
					card.cells[1][c * 4u + 0u] = underCover.has1[c] ? 1.0f : 0.0f;
					card.cells[1][c * 4u + 1u] = 0.0f;                     // no rain under cover: it only receives
					card.cells[1][c * 4u + 2u] = (float)numbers.capMm;     // (never 0)
					card.cells[1][c * 4u + 3u] = underCover.has1[c] ? underCover.ground1[c] : card.cells[0][c * 4u + 3u];
				}

				for (size_t i = 0; i < cells * 4u; i++)
				{
					card.next[1][i] = (float)underCover.links.next[cells * 4u + i];
				}

				// THE DOORS' CELLS (water_under_cover.h AvPxUnderCover_DoorOfCell): where a door's moving face is the ground under the sky and a ground lies under it
				long long doorCells = 0;

				card.doors.assign(cells, 0.0f);

				for (size_t c = 0; c < cells; c++)
				{
					int const floor = c < m.floor.size() ? m.floor[c] : -1;
					int const itsDoor = (floor >= 0 && (size_t)floor < AvPxBuildUpFloors.size()) ? AvPxBuildUpFloors[(size_t)floor].door : 0;
					int const door = AvPxUnderCover_DoorOfCell(m.open[c] != 0, underCover.has1[c] != 0, itsDoor, AvPxRainDoors::kMost);

					card.doors[c] = (float)door;
					doorCells += door != 0 ? 1 : 0;
				}

				if (doorCells == 0)
				{
					card.doors.clear();
				}

				LogString("AvPx card material: water under cover: " + std::to_string(doorCells) + " cells have a door's moving face for their ground under the sky and a ground under it: while that door "
					"is open, the water on the face falls to the ground under (snowCardDoors.psh)");
			}
		}

		// THE WAYS' WIDTHS for the card, a list a sheet as the table is: for every way the table holds (a partner, or a fall of its own), the share of its side
		// the water has. From the floors' own asking (floorsKept.width: three lines across each side) when the card is laid by the floors; else every way has
		// its whole side, as it always had. A way the floors gave no width keeps its whole side too, and is counted: 0 is right
		card.width.clear();
		{
			bool const byFloors = laidByFloors && floorsKept.width.size() == card.next.size() * cells * 4u;
			long long ways = 0, narrow = 0, noWidthGiven = 0;

			for (size_t s = 0; card.flux && s < card.next.size(); s++)
			{
				std::vector<float> ofSheet(cells * 4u, 0.0f);

				for (size_t i = 0; i < cells * 4u && i < card.next[s].size(); i++)
				{
					bool const aWay = card.next[s][i] >= -0.5f || card.next[s][i] <= -1.5f;   // a partner, or a fall of its own (none is -1)
					float const given = byFloors ? floorsKept.width[s * cells * 4u + i] : 1.0f;
					bool const sound = IsRealNumberFrom(given, 0.01f, 1.0f);

					ofSheet[i] = !aWay ? 0.0f : (sound ? given : 1.0f);
					ways += aWay ? 1 : 0;
					narrow += (aWay && sound && given < 0.99f) ? 1 : 0;
					noWidthGiven += (aWay && !sound) ? 1 : 0;
				}

				card.width.push_back(ofSheet);
			}

			if (card.flux)
			{
				LogString("AvPx card material: the ways' widths for the card: " + std::to_string(ways) + " sides of the table have a way, " + std::to_string(narrow) + " of them narrower than their whole side"
					+ (byFloors ? "" : " (the card is not laid by the floors: every way has its whole side)") + "; " + std::to_string(noWidthGiven) + " were given no width and keep their whole side (0 is right)");
			}
		}

		// THE LIPS: a high cell holds kAvPxSnowLipHold at most, and its snow past that lands on its low cell. A high cell with two lips (a corner)
		// gives it all to the first, as the steps do (the second finds it already at its hold); a low cell takes at most three high cells'
		std::vector<uint8_t> given(cells, 0);
		long long prunedLips = 0, walkedKept = 0, keptAtTheLimit = 0;

		for (AvPxBuildUpLip const &lip : AvPxBuildUpLips)
		{
			if (lip.module != 0 || lip.lowModule != 0 || lip.highCell < 0 || lip.lowCell < 0 || (size_t)lip.highCell >= cells || (size_t)lip.lowCell >= cells
				|| given[(size_t)lip.highCell])
			{
				continue;
			}

			// ONE WAY PER DROP (card_material.h): for water a pipe crosses a ground difference up to the pipe limit, and a lip is only past it. A drop that has its pipe has no lip here, so the lips,
			// stepped after the flux, would not empty the side every step and leave the pipes nothing to draw; its high cell is not among its low cell's landings either. ONE test, on the very
			// floats the card compares (cells' fourth number, the ground and its unevenness, sent just above): a lip is dropped only when its low cell is the high cell's NEIGHBOUR (walked 0:
			// a walked lip's two cells are not neighbours, so no pipe joins them and it stays a lip) and the two numbers differ by 1 mm less than the limit (so the GPU's test, at or under the limit,
			// surely opens the pipe: a pair inside that last mm has both ways, which is harmless and conserved, never none)
			if (waterMaterial && numbers.pipeLimit > 0.0 && (double)(lip.footY - lip.y) <= numbers.pipeLimit)
			{
				if (lip.walked != 0)
				{
					walkedKept++;
				}
				else if ((double)std::fabs(card.cells[0][(size_t)lip.lowCell * 4u + 3u] - card.cells[0][(size_t)lip.highCell * 4u + 3u]) > numbers.pipeLimit - 1.0)
				{
					keptAtTheLimit++;
				}
				else
				{
					prunedLips++;
					continue;
				}
			}

			given[(size_t)lip.highCell] = 1;
			// snow: the high cell's hold (kAvPxSnowLipHold). WATER holds none, and its number here names the LOW cell its water falls to (exact as a float: a map has at
			// most 512 x 512 cells), so the card can tell a free fall from a lip the pool below has drowned (snowCard.fxh WaterOverLip)
			card.lips[(size_t)lip.highCell * 4u] = waterMaterial ? (float)lip.lowCell : (float)numbers.lipHold;
			bool placed = false;

			for (size_t k = 1; k < 4 && !placed; k++)
			{
				float &slot = card.lips[(size_t)lip.lowCell * 4u + k];

				if (slot < 0.0f)
				{
					slot = (float)lip.highCell;   // exact as a float: a map has at most 512 x 512 cells, far under 2^24
					placed = true;
				}
			}

			card.landingsDropped += placed ? 0 : 1;
		}

		if (waterMaterial && numbers.pipeLimit > 0.0)
		{
			LogString("AvPx card material: water with pipes up to " + std::to_string((int)numbers.pipeLimit) + " mm of ground between two cells: " + std::to_string(prunedLips) + " of " + std::to_string(AvPxBuildUpLips.size()) +
			          " lips are pipes instead (a drop with its pipe has one way, not two); " + std::to_string(walkedKept) + " walked lips of that size kept as lips (their two cells are not neighbours, no pipe joins them); " +
			          std::to_string(keptAtTheLimit) + " kept at the limit (inside its last mm: both ways, conserved); Manning's n " + std::to_string(card.fluxRoughness) + " (the friction's speed held to " + std::to_string((int)card.fluxSpeedCap) +
			          " mm/s), moving from " + std::to_string((int)card.movingMms) + " mm/s, a sheen from " + std::to_string((int)card.sheenFromMms) + " mm/s, rain " + std::to_string(waterRainMmPerHour) + " mm an hour times the build-up's x" + std::to_string(AvPxWeather_Ask().buildUp >= 1 && AvPxWeather_Ask().buildUp <= 3600 ? AvPxWeather_Ask().buildUp : 1));
		}

		// THE WATER SOURCES AND DRAINS A RUN ASKED (water_taps.h), laid on the map's own sheets as the card has them now: for each, the cells it pours onto or drains
		// and what each is sent. The launch words' and the level's own (its AVPXTAPS items, projload.cpp), together (AllAsked). Only for water by the flux (the taps'
		// pass follows the flux's fall); asked without it, the log says why nothing pours
		card.taps.clear();
		AvPxWaterColumn::Falls().clear();   // (the last level's columns are not this one's,
		AvPxWaterColumn::Sinks().clear();   // nor its sinks)

		std::vector<AvPxWaterTaps::Ask> const asked = AvPxWaterTaps::AllAsked();

		if (!asked.empty())
		{
			std::vector<AvPxWaterTaps::Laid> laid;

			if (!(waterMaterial && card.flux))
			{
				LogString("AvPx water taps: a source or a drain was asked, but the water is not on the card by the flux (it needs -renderweather=rain, the card, the cut and -rendercardmaterial=water), so nothing pours and nothing drains");
			}
			else if (!AvPxWaterTaps::Lay(m.cellsX, m.cellsZ, (double)m.originX, (double)m.originZ, (double)m.cellSize, card.cells, asked, &card.taps, &laid))
			{
				card.taps.clear();
				LogString("AvPx water taps: the map's lists are not a map's, so nothing pours and nothing drains");
			}
			else
			{
				for (size_t t = 0; t < laid.size() && t < asked.size(); t++)
				{
					AvPxWaterTaps::Ask const &tap = asked[t];
					bool const drain = tap.kind == AvPxWaterTaps::kDrain;

					LogString(std::string("AvPx water taps: the ") + (drain ? "drain" : "source") + " at " + std::to_string((long long)tap.x) + ", " + std::to_string((long long)tap.y) + ", " + std::to_string((long long)tap.z)
						+ ": " + std::to_string(tap.litres) + " litres a second" + (drain ? " at most" : "") + " over " + std::to_string(laid[t].cells) + " cells of the map, " + std::to_string(laid[t].mmASecond)
						+ " mm a second each" + (laid[t].held ? " (held to the most a cell is sent)" : "") + "; " + std::to_string(laid[t].noGround) + " cells under its shape have no ground at or under its height"
						+ (laid[t].cells == 0 ? (drain ? ": IT DRAINS NOTHING" : ": IT POURS NOTHING") : ""));
				}

				// the column of water drawn from each source to the floor it pours onto (water_column.h; a look only)
				AvPxWaterColumn::MakeFalls(asked, laid, &AvPxWaterColumn::Falls());   // (the list laid, the launch words' and the level's: laid[t] is asked[t]'s)
				AvPxWaterColumn::MakeSinks(asked, laid, &AvPxWaterColumn::Sinks());   // and the funnel drawn in the water over each drain

				for (AvPxWaterColumn::Sink const &sink : AvPxWaterColumn::Sinks())
				{
					LogString("AvPx water sink: over the drain at " + std::to_string((long long)sink.x) + ", " + std::to_string((long long)sink.y) + ", " + std::to_string((long long)sink.z) + ": its floor at y "
						+ std::to_string((long long)sink.groundY) + ", " + std::to_string((long long)sink.radius) + " mm in radius; its funnel grows with the water that runs in to it, by the head of the water standing round it, whole at "
						+ std::to_string(sink.litres) + " litres a second");
				}

				for (AvPxWaterColumn::Fall const &fall : AvPxWaterColumn::Falls())
				{
					LogString("AvPx water column: from the source at " + std::to_string((long long)fall.x) + ", " + std::to_string((long long)fall.y) + ", " + std::to_string((long long)fall.z) + " down to its floor at y "
						+ std::to_string((long long)fall.footY) + ": a fall of " + std::to_string((long long)(fall.footY - fall.y)) + " mm, " + std::to_string((long long)fall.radius) + " mm in radius at the mouth, leaving it at "
						+ std::to_string((long long)AvPxWaterColumn::StartSpeed(fall.litres, fall.radius)) + " mm a second");
				}
			}
		}

		card.addedPerStep = (float)(rate * subStep);
		card.spread = (float)(waterMaterial ? numbers.spread : kSnowSpread);
		card.stepUp = (float)(numbers.pipeLimit > 0.0 ? numbers.pipeLimit : (double)kAvPxBuildUpStep);   // the most two grounds may differ for water to pass: water's pipe limit, the snow's step
		card.stepSeconds = (float)subStep;
		card.backKeeps = (float)AvPxCardMaterial_BackKeeps(subStep);
		card.mostSteps = mostSubSteps;
		card.made = true;

		// the lips' falls, measured (a lip's snow once stayed in the air for its whole fall; the water still does): the longest, its drop, and how many over 2 s
		{
			float longest = 0.0f;
			int longestDrop = 0;
			long long overTwo = 0;
			long long walkedLips[kAvPxLipReach + 1] = {};   // the lips by how many closed cells lie between their two cells (0: the cell beside)

			for (AvPxBuildUpLip const &lip : AvPxBuildUpLips)
			{
				overTwo += lip.fallSeconds > 2.0f ? 1 : 0;
				walkedLips[lip.walked < 0 ? 0 : (lip.walked > kAvPxLipReach ? kAvPxLipReach : lip.walked)]++;

				if (lip.fallSeconds > longest)
				{
					longest = lip.fallSeconds;
					longestDrop = lip.footY - lip.y;
				}
			}

			std::string walkedLine = "AvPx build-up: the lips found past closed cells (nothing under the sky, at most " + std::to_string(kAvPxLipReach) + ", the drop at least " +
			                         std::to_string(kAvPxEdgeDropsFrom) + " mm):";

			for (int w = 1; w <= kAvPxLipReach; w++)
			{
				walkedLine += " " + std::to_string(walkedLips[w]) + " past " + std::to_string(w);
			}

			LogString(walkedLine + "; " + std::to_string(walkedLips[0]) + " to the cell beside");
			LogString("AvPx build-up: the lips' falls: the longest " + std::to_string(longest) + " s (a drop of " + std::to_string(longestDrop) + " mm), "
				+ std::to_string(overTwo) + " of " + std::to_string(AvPxBuildUpLips.size()) + " over 2 s; their snow lands in the step it falls off (the water after its fall)");
		}

		LogString("AvPx build-up on the card: inputs made for a map of " + std::to_string(card.cellsX) + " x " + std::to_string(card.cellsZ) + " cells, "
			+ std::to_string(AvPxBuildUpLips.size()) + " lips (" + std::to_string(card.landingsDropped) + " past a low cell's three), "
			+ std::to_string(card.addedPerStep) + " mm a step at share 1, version " + std::to_string(card.version));
	}
}

// THE MAP'S SUM, A DEVELOPER'S MEASURE (avpx_weather_buildup.h): asked once for the run, by the game's launch word
bool &AvPxBuildUp_MapSumAsked()
{
	static bool asked = false;
	return asked;
}

namespace
{
	// A SHA-256 of numbers, fed one field at a time and never as a struct's bytes: a struct's padding is no number, and its bytes could be anything. A list is
	// fed with its length first, so two lists that only split the same numbers differently do not sum the same
	struct MapSum
	{
		Sha256Stream stream;

		MapSum()
		{
			Sha256_Start(&stream);
		}

		template <typename T> void Add(T const &number)
		{
			Sha256_Add(&stream, &number, sizeof(T));
		}

		template <typename T> void AddList(std::vector<T> const &list)
		{
			Add((unsigned long long)list.size());

			if (!list.empty())
			{
				Sha256_Add(&stream, list.data(), list.size() * sizeof(T));
			}
		}

		template <typename T> void AddSheets(std::vector<std::vector<T> > const &sheets)
		{
			Add((unsigned long long)sheets.size());

			for (std::vector<T> const &sheet : sheets)
			{
				AddList(sheet);
			}
		}

		// the sum as 64 hex digits; the sum is finished, so this is asked once
		std::string Hex()
		{
			uint8_t out[32];
			char text[65];

			Sha256_Finish(&stream, out);

			for (int i = 0; i < 32; i++)
			{
				snprintf(text + 2 * i, 3, "%02x", out[i]);
			}

			return std::string(text, 64);
		}
	};

	// One list's own sum, for the line that says which list a difference is in: its first 16 hex digits
	template <typename T> std::string ListSum(std::vector<T> const &list)
	{
		MapSum sum;

		sum.AddList(list);
		return sum.Hex().substr(0, 16);
	}

	template <typename T> std::string SheetsSum(std::vector<std::vector<T> > const &sheets)
	{
		MapSum sum;

		sum.AddSheets(sheets);
		return sum.Hex().substr(0, 16);
	}

	// THE MAP'S SUM (T1 of the water's sheets plan): once, at the level's start, right after the card's inputs are made and before anything steps, a SHA-256 of
	// the map's cells (every map in AvPxBuildUpModules, all but their water and snow, which move with time), of the level's floors (AvPxBuildUpFloors, each floor's
	// corners only up to its count), and of the card's inputs (its sheets, the table and the ways, the doors, the taps, and the numbers its steps take; none of what
	// a frame sends). Two runs whose sums are the same hold the same map and give the card the same inputs, byte for byte; a second line gives each of the
	// card's lists its own sum, so a difference says which list it is in. It reads only
	void TellTheMapsSum()
	{
		MapSum maps, floors, card;
		long long cells = 0;

		for (AvPxBuildUpModule const &m : AvPxBuildUpModules)
		{
			maps.Add(m.module);
			maps.Add(m.cellsX);
			maps.Add(m.cellsZ);
			maps.Add(m.originX);
			maps.Add(m.originZ);
			maps.Add(m.cellSize);
			maps.AddList(m.groundY);
			maps.AddList(m.faceX);
			maps.AddList(m.faceY);
			maps.AddList(m.faceZ);
			maps.AddList(m.open);
			maps.Add(m.fine);
			maps.AddList(m.openFine);
			maps.AddList(m.openTaper);
			maps.AddList(m.under);
			maps.AddList(m.underY);
			maps.AddList(m.floor);
			cells += (long long)m.cellsX * (long long)m.cellsZ;
		}

		for (AvPxBuildUpFloor const &f : AvPxBuildUpFloors)
		{
			int const corners = std::max(0, std::min(f.corners, kAvPxBuildUpFloorMostCorners));

			floors.Add(f.module);
			floors.Add(f.corners);

			for (int k = 0; k < corners; k++)
			{
				floors.Add(f.x[k]);
				floors.Add(f.y[k]);
				floors.Add(f.z[k]);
				floors.Add(f.outer[k]);
			}

			floors.Add(f.faceX);
			floors.Add(f.faceY);
			floors.Add(f.faceZ);
			floors.Add(f.cells);
			floors.Add(f.door);
			floors.Add(f.seenFromBelow);
		}

		AvPxBuildUpCard const &c = AvPxBuildUpCardInputs;

		card.Add(c.made);
		card.Add(c.cellsX);
		card.Add(c.cellsZ);
		card.AddSheets(c.cells);
		card.AddSheets(c.parts);
		card.AddList(c.doorUnder);
		card.AddList(c.lips);
		card.AddSheets(c.next);
		card.AddSheets(c.width);
		card.AddList(c.doors);
		card.AddSheets(c.taps);
		card.Add(c.addedPerStep);
		card.Add(c.spread);
		card.Add(c.stepUp);
		card.Add(c.stepSeconds);
		card.Add(c.backKeeps);
		card.Add(c.mostSteps);
		card.Add(c.landingsDropped);
		card.Add(c.water);
		card.Add(c.flux);
		card.Add(c.fluxRoughness);
		card.Add(c.fluxSpeedCap);
		card.Add(c.fluxCalm);
		card.Add(c.sheenFromMms);
		card.Add(c.capMm);
		card.Add(c.leastY);
		card.Add(c.mostY);
		card.Add(c.shallowCover);
		card.Add(c.movingMms);
		card.Add(c.cellMm);

		LogString("AvPx water map sum: " + std::to_string(AvPxBuildUpModules.size()) + " maps of " + std::to_string(cells) + " cells " + maps.Hex() + "; "
		          + std::to_string(AvPxBuildUpFloors.size()) + " floors " + floors.Hex() + "; the card's inputs (" + std::to_string(c.cells.size()) + " sheets of "
		          + std::to_string(c.cellsX) + " x " + std::to_string(c.cellsZ) + " cells, " + (c.made ? "made" : "not made") + ") " + card.Hex());
		LogString("AvPx water map sum, the card's lists: cells " + SheetsSum(c.cells) + ", parts " + SheetsSum(c.parts) + ", the door's under " + ListSum(c.doorUnder)
		          + ", lips " + ListSum(c.lips) + ", the table " + SheetsSum(c.next) + ", the ways' widths " + SheetsSum(c.width) + ", doors " + ListSum(c.doors) + ", taps "
		          + SheetsSum(c.taps));
	}
}

// THE MAP, MADE IN ONE PLACE (piece 2 of the water's sheets plan, step 2a, 2026-12-27; water_map.cpp is its next place). Its parts were AvPxBuildUp_Make's, and are
// moved here in their order, line for line: the one map and the floors near its cells; the floors' outer edges (map work: the floors under cover, listed at its end,
// come after them, so none of their edges is an end of the snow); the fine open mask and its taper; the ground lists kept; the water's unevenness; the water under
// cover; the unevenness and the map kept (AvPxBuildUpModules). The snow's work, which ran between those parts, reads none of what they make after it and writes
// none of it, so it runs after them, as the proof says (T1, -renderwatermapsum: the same sums before and after on every level). In: the level's polygons with the
// doors shut, and the counters AvPxBuildUp_Make keeps for its log, by reference, under their own names. Out: the map in AvPxBuildUpModules, the floors in
// AvPxBuildUpFloors, the ground lists, and the numbers the snow reads after it (*made). False: no map, the log has said why, and AvPxBuildUp_Make returns
struct MapMade
{
	int count = 0;
	long long yLow = 0, yHigh = 0;
	int weathered = 0;
	long long cell = 0, originX = 0, originZ = 0, cellsX = 0, cellsZ = 0;
	size_t cells = 0;
	int floorsNearOnly = 0;
	int fine = 0;
};

static bool MakeTheMap(std::vector<AlienWaysPolygon> &polygons, bool const doorsShut, long long const doorFacesListed, long long &totalOpen, long long &leftToAnother,
                       long long &noFloorNothing, int &floorsFromBelow, long long &lidsPassed, long long &steepCells, std::map<int, int> &floorOf,
                       std::vector<std::vector<std::vector<int> > > &allBuckets, std::vector<std::vector<uint8_t> > &allNothingUnder, MapMade *made)
{
	// ONE MAP FOR THE WHOLE LEVEL (2026-12-22: the spots must run across two floors, and the build-up be one connected thing, not a map per module
	// with seams between them). World-aligned cells over every weathered module's x, z. Each cell holds the first face its line meets from the
	// level's sky, whichever module that face belongs to, when the face lies inside a weathered module's box: a floor, a roof's top, or the back of
	// a one-sided roof. The line is dropped 7.3 and 3.1 units off the cell's middle (no grid of the level's lines up with that), so it never falls
	// through the crack between two triangles of the ground
	int const count = AvPxRainModuleCount;
	long long xLow = 0, xHigh = 0, zLow = 0, zHigh = 0, yLow = 0, yHigh = 0;
	int weathered = 0;

	for (int r = 0; r < count; r++)
	{
		AvPxRainModule const &rain = AvPxRainModules[r];

		if (rain.xMax <= rain.xMin || rain.zMax <= rain.zMin || rain.yMax <= rain.yMin)
		{
			continue;
		}

		xLow = weathered ? std::min<long long>(xLow, rain.xMin) : rain.xMin;
		xHigh = weathered ? std::max<long long>(xHigh, rain.xMax) : rain.xMax;
		zLow = weathered ? std::min<long long>(zLow, rain.zMin) : rain.zMin;
		zHigh = weathered ? std::max<long long>(zHigh, rain.zMax) : rain.zMax;
		yLow = weathered ? std::min<long long>(yLow, rain.yMin) : rain.yMin;
		yHigh = weathered ? std::max<long long>(yHigh, rain.yMax) : rain.yMax;
		weathered++;
	}

	if (weathered == 0)
	{
		LogString("AvPx build-up: no map, as no module has weather");
		return false;
	}

	// the cells: 1 m, twice as wide each time until the map fits its cap (as the roof maps grow theirs), lined up with the world's own metres
	long long cell = kAvPxBuildUpCell, originX = 0, originZ = 0, cellsX = 0, cellsZ = 0;

	for (;;)
	{
		originX = (long long)std::floor((double)xLow / (double)cell) * cell;
		originZ = (long long)std::floor((double)zLow / (double)cell) * cell;
		cellsX = (xHigh - originX + cell - 1) / cell;
		cellsZ = (zHigh - originZ + cell - 1) / cell;

		if (cellsX * cellsZ <= kAvPxBuildUpMostCells || cell >= (1LL << 22))
		{
			break;
		}

		cell *= 2;
	}

	if (cellsX <= 0 || cellsZ <= 0 || cellsX * cellsZ > kAvPxBuildUpMostCells)
	{
		LogString("AvPx build-up: no map, as the weathered modules cover too wide a place");
		return false;
	}

	double const lineStart = AvPxRainSkyKnown ? (double)AvPxRainSky : (double)yLow;
	kSnowSpread = std::min(0.2, kSnowSpreadAtAMetre * (1000.0 / (double)cell) * (1000.0 / (double)cell));
	size_t const cells = (size_t)(cellsX * cellsZ);
	AvPxBuildUpModule m;
	m.module = -1;   // the whole level
	m.cellsX = (int)cellsX;
	m.cellsZ = (int)cellsZ;
	m.originX = (int)originX;
	m.originZ = (int)originZ;
	m.cellSize = (int)cell;
	m.groundY.assign(cells, 0);
	m.faceX.assign(cells, 0);
	m.faceY.assign(cells, -1000);
	m.faceZ.assign(cells, 0);
	m.water.assign(cells, 0);
	m.snow.assign(cells, 0);
	m.open.assign(cells, 0);
	m.floor.assign(cells, -1);
	m.version = 1;
	m.changedX0 = 0;
	m.changedZ0 = 0;
	m.changedX1 = m.cellsX - 1;
	m.changedZ1 = m.cellsZ - 1;

	std::vector<std::vector<int> > buckets;
	Bucket(polygons, m, &buckets);
	std::vector<uint8_t> nothingUnder(cells, 0);
	std::vector<float> firstFaceY(cells, 0.0f);   // per cell: the height of the first face the sky's line met, open ground or not (the second ground is looked for under it: TellUnderCover)

	for (int cz = 0; cz < m.cellsZ; cz++)
	{
		for (int cx = 0; cx < m.cellsX; cx++)
		{
			size_t const c = (size_t)cz * (size_t)m.cellsX + (size_t)cx;
			double const x = m.originX + (cx + 0.5) * m.cellSize + 7.3, z = m.originZ + (cz + 0.5) * m.cellSize + 3.1;
			double ground = 0.0;
			int16_t face[3];
			bool fromBelow = false;
			int const k = TopFaceAt(polygons, buckets[c], x, z, lineStart, (double)yHigh, &ground, face, &fromBelow, &lidsPassed);

			if (k < 0)
			{
				noFloorNothing++;   // nothing under the sky here: outside the level's ground
				nothingUnder[c] = 1;
				continue;
			}

			firstFaceY[c] = (float)ground;

			// only weather where the face is inside a weathered module's box (with every module weathered, that is the whole level)
			bool inside = false;

			for (int r = 0; r < count && !inside; r++)
			{
				AvPxRainModule const &rain = AvPxRainModules[r];
				inside = x >= rain.xMin && x <= rain.xMax && z >= rain.zMin && z <= rain.zMax && ground >= rain.yMin - 2.0 && ground <= rain.yMax + 2.0;
			}

			if (!inside)
			{
				leftToAnother++;   // a face in no weathered module's box
				continue;
			}

			// A STEEP FACE (more than about 37 degrees: its facing's up part under 0.8) is no floor to lay snow on: the snow on it is the side snow, drawn on the
			// face itself (it is in the wall list, below). The cell still holds its depth, which the side snow reads; it gives the ground's drawing no floor
			if (face[1] > -kSteepUp)
			{
				m.open[c] = 1;
				m.groundY[c] = (int32_t)std::lround(ground);
				m.faceX[c] = face[0];
				m.faceY[c] = face[1];
				m.faceZ[c] = face[2];
				steepCells++;
				totalOpen++;
				continue;
			}

			const std::map<int, int>::iterator known = floorOf.find(k);
			int entry;

			if (known != floorOf.end())
			{
				entry = known->second;
			}
			else
			{
				AlienWaysPolygon const &p = polygons[(size_t)k];
				AvPxBuildUpFloor f;
				f.module = 0;
				f.corners = std::min(p.corners, kAvPxBuildUpFloorMostCorners);

				for (int i = 0; i < kAvPxBuildUpFloorMostCorners; i++)
				{
					f.x[i] = i < f.corners ? p.x[i] : 0;
					f.y[i] = i < f.corners ? p.y[i] : 0;
					f.z[i] = i < f.corners ? p.z[i] : 0;
				}

				f.faceX = face[0];
				f.faceY = face[1];
				f.faceZ = face[2];
				f.cells = 0;
				f.door = p.door;   // a door's moving face at its shut place is a floor like any other while the door is shut; the card lets its water fall when it opens
				f.seenFromBelow = fromBelow ? 1 : 0;
				floorsFromBelow += fromBelow ? 1 : 0;
				entry = (int)AvPxBuildUpFloors.size();
				floorOf[k] = entry;
				AvPxBuildUpFloors.push_back(f);
			}

			AvPxBuildUpFloors[(size_t)entry].cells++;
			m.floor[c] = entry;
			m.open[c] = 1;
			m.groundY[c] = (int32_t)std::lround(ground);
			m.faceX[c] = face[0];
			m.faceY[c] = face[1];
			m.faceZ[c] = face[2];
			totalOpen++;
		}
	}

	// EVERY FLOOR NEAR AN OPEN CELL, hit or not: a polygon narrower than a cell (a kerb, a strip between tiles) is often missed by the one line a
	// cell drops, and the drawing would leave it bare. Each floor-facing polygon whose plane, over an open cell's middle, lies within kNearFloor of
	// that cell's ground is listed too, with no cells of its own; its depth is read from the cells under it (AvPxBuildUp_DepthAt)
	double const kNearFloor = 600.0;
	int floorsNearOnly = 0;

	for (int cz = 0; cz < m.cellsZ; cz++)
	{
		for (int cx = 0; cx < m.cellsX; cx++)
		{
			size_t const c = (size_t)cz * (size_t)m.cellsX + (size_t)cx;

			if (!m.open[c])
			{
				continue;
			}

			double const x = m.originX + (cx + 0.5) * m.cellSize, z = m.originZ + (cz + 0.5) * m.cellSize;

			for (int k : buckets[c])
			{
				AlienWaysPolygon const &p = polygons[(size_t)k];

				if (p.invisible || AlienWays_KindOf(p.up) != kAlienWaysFloor || p.up < kSteepUp / 1000.0f || floorOf.count(k))
				{
					continue;
				}

				double n[3];
				FaceOf(p, n);

				if (std::fabs(n[1]) < 1e-6)
				{
					continue;
				}

				double const y = p.y[0] - (n[0] * (x - p.x[0]) + n[2] * (z - p.z[0])) / n[1];

				if (std::fabs(y - m.groundY[c]) > kNearFloor)
				{
					continue;
				}

				AvPxBuildUpFloor f;
				f.module = 0;
				f.corners = std::min(p.corners, kAvPxBuildUpFloorMostCorners);

				for (int i = 0; i < kAvPxBuildUpFloorMostCorners; i++)
				{
					f.x[i] = i < f.corners ? p.x[i] : 0;
					f.y[i] = i < f.corners ? p.y[i] : 0;
					f.z[i] = i < f.corners ? p.z[i] : 0;
				}

				double const s = n[1] > 0.0 ? -1.0 : 1.0;
				f.faceX = (int)std::lround(s * n[0] * 1000.0);
				f.faceY = (int)std::lround(s * n[1] * 1000.0);
				f.faceZ = (int)std::lround(s * n[2] * 1000.0);
				f.cells = 0;
				f.seenFromBelow = 0;
				floorOf[k] = (int)AvPxBuildUpFloors.size();
				AvPxBuildUpFloors.push_back(f);
				floorsNearOnly++;
			}
		}
	}

	// which doors' moving faces became floors with snow on them (a shut hatch's top), for the log: so every run says what state its doors were read in
	{
		long long doorFloors = 0;

		for (std::map<int, int>::const_iterator it = floorOf.begin(); it != floorOf.end(); ++it)
		{
			doorFloors += (it->first >= 0 && (size_t)it->first < polygons.size() && polygons[(size_t)it->first].door != 0) ? 1 : 0;
		}

		LogString(doorsShut
			? "AvPx build-up: the level read with its doors SHUT, as every door starts (the sky's list): " + std::to_string(polygons.size()) + " polygons, "
				+ std::to_string(doorFacesListed) + " of them doors' moving faces at their shut place, " + std::to_string(doorFloors) + " of those floors with snow on them; "
				"a door that opens later keeps its shut place in the build-up"
			: "AvPx build-up: the sky's list of the level with its doors shut was empty, so the doors are read as listed, OPEN (" + std::to_string(doorFacesListed)
				+ " door polygons): a shut hatch reads as a hole");
	}

	// THE FLOORS' OUTER EDGES (2026-12-22, for the snow as one mesh rounded at its rims): an edge of a listed floor is a SEAM when it lies along another
	// floor's edge (points a quarter, half and three quarters along it within 2 cm of one, across, and 5 cm in height: shared edges and T-joins alike),
	// and OUTER otherwise, where the snow really ends. Each floor keeps a flag per edge; the log says how many of each and how long
	{
		int64_t const edgesStarted = Platform_Ticks();
		struct Segment
		{
			double x0, y0, z0, x1, y1, z1;
			int floor;
		};

		std::vector<Segment> segments;
		double const gridCell = 2000.0;
		std::map<std::pair<long long, long long>, std::vector<int> > grid;   // the segments near each 2 m square

		for (size_t fi = 0; fi < AvPxBuildUpFloors.size(); fi++)
		{
			AvPxBuildUpFloor const &f = AvPxBuildUpFloors[fi];

			for (int i = 0; i < f.corners; i++)
			{
				int const j = (i + 1) % f.corners;
				Segment s = { (double)f.x[i], (double)f.y[i], (double)f.z[i], (double)f.x[j], (double)f.y[j], (double)f.z[j], (int)fi };
				int const k = (int)segments.size();
				segments.push_back(s);
				long long const gx0 = (long long)std::floor(std::min(s.x0, s.x1) / gridCell), gx1 = (long long)std::floor(std::max(s.x0, s.x1) / gridCell);
				long long const gz0 = (long long)std::floor(std::min(s.z0, s.z1) / gridCell), gz1 = (long long)std::floor(std::max(s.z0, s.z1) / gridCell);

				for (long long gz = gz0; gz <= gz1 && gz - gz0 < 64; gz++)
				{
					for (long long gx = gx0; gx <= gx1 && gx - gx0 < 64; gx++)
					{
						grid[std::make_pair(gx, gz)].push_back(k);
					}
				}
			}
		}

		// how far a point is from a segment, across (in x, z) and in height at the nearest place along it
		auto nearSegment = [](Segment const &s, double x, double y, double z) -> bool
		{
			double const dx = s.x1 - s.x0, dz = s.z1 - s.z0, length2 = dx * dx + dz * dz;

			if (length2 < 1.0)
			{
				return false;
			}

			double t = ((x - s.x0) * dx + (z - s.z0) * dz) / length2;
			t = t < 0.0 ? 0.0 : (t > 1.0 ? 1.0 : t);
			double const px = s.x0 + dx * t, pz = s.z0 + dz * t, py = s.y0 + (s.y1 - s.y0) * t;
			return (x - px) * (x - px) + (z - pz) * (z - pz) <= 20.0 * 20.0 && std::fabs(y - py) <= 50.0;
		};

		long long seams = 0, outers = 0;
		double seamLength = 0.0, outerLength = 0.0;
		size_t k = 0;   // the segments were listed floor by floor, edge by edge: k walks them in that order

		for (AvPxBuildUpFloor &f : AvPxBuildUpFloors)
		{
			for (int i = 0; i < kAvPxBuildUpFloorMostCorners; i++)
			{
				f.outer[i] = 0;
			}

			for (int i = 0; i < f.corners && k < segments.size(); i++, k++)
			{
				Segment const &s = segments[k];
				double const length = std::sqrt((s.x1 - s.x0) * (s.x1 - s.x0) + (s.z1 - s.z0) * (s.z1 - s.z0));
				bool shared = true;

				for (double t : { 0.25, 0.5, 0.75 })
				{
					double const x = s.x0 + (s.x1 - s.x0) * t, y = s.y0 + (s.y1 - s.y0) * t, z = s.z0 + (s.z1 - s.z0) * t;
					bool found = false;
					auto const at = grid.find(std::make_pair((long long)std::floor(x / gridCell), (long long)std::floor(z / gridCell)));

					if (at != grid.end())
					{
						for (int other : at->second)
						{
							if (segments[(size_t)other].floor != s.floor && nearSegment(segments[(size_t)other], x, y, z))
							{
								found = true;
								break;
							}
						}
					}

					shared = shared && found;
				}

				f.outer[i] = shared ? 0 : 1;
				(shared ? seams : outers)++;
				(shared ? seamLength : outerLength) += length;
			}
		}

		LogString("AvPx build-up: the floors' edges: " + std::to_string(seams + outers) + " in all (" + std::to_string((long long)((seamLength + outerLength) / 1000.0))
			+ " m), " + std::to_string(seams) + " seams along another floor (" + std::to_string((long long)(seamLength / 1000.0)) + " m), " + std::to_string(outers)
			+ " outer, where the snow ends (" + std::to_string((long long)(outerLength / 1000.0)) + " m); found in "
			+ std::to_string(1000.0 * (double)(Platform_Ticks() - edgesStarted) / (double)Platform_TicksPerSecond()) + " ms");
	}

	// THE FINE OPEN MASK (2026-12-22): each cell cut in fine x fine subcells (25 cm), each with its own sky line at its middle (a little off it, as the
	// cells' are), open where it meets a face inside a weathered module's box. The snow's edge follows it, so a diagonal roof's outline is no staircase
	// of whole cells. Made once; it moves no depth
	int const fine = 4;
	int64_t const fineStarted = Platform_Ticks();
	long long fineOpen = 0;
	m.fine = fine;
	m.openFine.assign(cells * (size_t)(fine * fine), 0);

	for (int cz = 0; cz < m.cellsZ; cz++)
	{
		for (int cx = 0; cx < m.cellsX; cx++)
		{
			size_t const c = (size_t)cz * (size_t)m.cellsX + (size_t)cx;

			for (int j = 0; j < fine; j++)
			{
				for (int i = 0; i < fine; i++)
				{
					double const x = m.originX + (cx + (i + 0.5) / fine) * m.cellSize + 1.3, z = m.originZ + (cz + (j + 0.5) / fine) * m.cellSize + 0.7;
					double ground = 0.0;
					int16_t face[3];
					bool fromBelow = false;
					long long lidsHere = 0;

					if (TopFaceAt(polygons, buckets[c], x, z, lineStart, (double)yHigh, &ground, face, &fromBelow, &lidsHere) < 0)
					{
						continue;
					}

					bool inside = false;

					for (int r = 0; r < count && !inside; r++)
					{
						AvPxRainModule const &rain = AvPxRainModules[r];
						inside = x >= rain.xMin && x <= rain.xMax && z >= rain.zMin && z <= rain.zMax && ground >= rain.yMin - 2.0 && ground <= rain.yMax + 2.0;
					}

					if (inside)
					{
						m.openFine[((size_t)cz * fine + j) * (size_t)m.cellsX * fine + (size_t)cx * fine + i] = 255;
						fineOpen++;
					}
				}
			}
		}
	}

	LogString("AvPx build-up: the fine open mask: " + std::to_string(fineOpen) + " of " + std::to_string(cells * (size_t)(fine * fine)) + " subcells of "
		+ std::to_string(m.cellSize / fine) + " units open, made in " + std::to_string(1000.0 * (double)(Platform_Ticks() - fineStarted) / (double)Platform_TicksPerSecond()) + " ms");

	// THE TAPER (2026-12-22, for the stencil cover): for every subcell of the fine mask, how far it lies from the nearest closed one, so the snow's
	// thickness can fall smoothly to nothing at every cover line. The mask itself is 0 or 1, and read at a triangle's corners it steps somewhere inside
	// the triangle, in teeth along a beam; a distance changes at most a subcell's width from one subcell to the next, so read the same way it never
	// steps. Two passes over the grid (a chamfer: each subcell takes its already-measured neighbours' distance plus the step to them, 1 subcell
	// straight or 1.414 across; within a few percent of the true distance), forward then back. Beyond the map counts as closed. The distance is
	// measured to the line between an open subcell and a closed one (half a subcell less than between their middles), and kept 0 to 255 over
	// kAvPxSnowTaper. Made once; it moves no depth
	{
		int64_t const taperStarted = Platform_Ticks();
		int const rowLength = m.cellsX * fine, rows = m.cellsZ * fine;
		size_t const subcells = (size_t)rowLength * (size_t)rows;
		float const unmeasured = 1.0e9f;
		std::vector<float> steps(subcells, unmeasured);   // in subcells, to the middle of the nearest closed one

		for (size_t s = 0; s < subcells; s++)
		{
			steps[s] = m.openFine[s] ? unmeasured : 0.0f;
		}

		// a subcell's neighbour, or beyond the map (closed: 0)
		auto stepsAt = [&](int x, int z) -> float
		{
			return x < 0 || z < 0 || x >= rowLength || z >= rows ? 0.0f : steps[(size_t)z * (size_t)rowLength + (size_t)x];
		};

		float const across = 1.41421356f;

		for (int z = 0; z < rows; z++)
		{
			for (int x = 0; x < rowLength; x++)
			{
				float &here = steps[(size_t)z * (size_t)rowLength + (size_t)x];
				here = std::min(here, std::min(std::min(stepsAt(x - 1, z) + 1.0f, stepsAt(x, z - 1) + 1.0f), std::min(stepsAt(x - 1, z - 1) + across, stepsAt(x + 1, z - 1) + across)));
			}
		}

		for (int z = rows - 1; z >= 0; z--)
		{
			for (int x = rowLength - 1; x >= 0; x--)
			{
				float &here = steps[(size_t)z * (size_t)rowLength + (size_t)x];
				here = std::min(here, std::min(std::min(stepsAt(x + 1, z) + 1.0f, stepsAt(x, z + 1) + 1.0f), std::min(stepsAt(x + 1, z + 1) + across, stepsAt(x - 1, z + 1) + across)));
			}
		}

		double const subMm = (double)m.cellSize / fine;
		long long tapered = 0;
		m.openTaper.assign(subcells, 0);

		for (size_t s = 0; s < subcells; s++)
		{
			double const toLine = steps[s] > 0.0f ? ((double)steps[s] - 0.5) * subMm : 0.0;   // to the cover line, not to the closed subcell's middle
			double const share = std::min(1.0, std::max(0.0, toLine / (double)kAvPxSnowTaper));
			m.openTaper[s] = (uint8_t)std::lround(255.0 * share);
			tapered += m.openFine[s] && share < 1.0 ? 1 : 0;
		}

		LogString("AvPx build-up: the taper (" + std::to_string(kAvPxSnowTaper) + " mm from every cover line): " + std::to_string(tapered)
			+ " open subcells thinned toward a cover line, made in " + std::to_string(1000.0 * (double)(Platform_Ticks() - taperStarted) / (double)Platform_TicksPerSecond()) + " ms");
	}

	allBuckets.push_back(std::move(buckets));
	allNothingUnder.push_back(std::move(nothingUnder));

	// PUDDLES FIRST IN THE LOW PLACES (2026-12-22): the level's floors are flat at the scale of a puddle, so rain falling evenly would rise as one even
	// sheet. Each cell's ground has a small fixed unevenness for the water alone (a smooth world noise, bumps about 3 m and 1 m apart, -50 to +50
	// units; y grows down, so + is lower): the water runs into the small hollows first, and the puddles grow and join as it floods. It moves no
	// drawn ground and nothing else reads it
	std::vector<float> uneven(cells, 0.0f);

	for (int cz = 0; cz < m.cellsZ; cz++)
	{
		for (int cx = 0; cx < m.cellsX; cx++)
		{
			double const x = originX + (cx + 0.5) * (double)cell, z = originZ + (cz + 0.5) * (double)cell;
			double const n = 0.65 * Smooth01(x - 2311.0, z + 977.0, 3000.0) + 0.35 * Smooth01(x + 4561.0, z - 1213.0, 1000.0);
			uneven[(size_t)cz * (size_t)cellsX + (size_t)cx] = (float)((n - 0.5) * 100.0);
		}
	}

	// WATER UNDER COVER (FindUnderCover): with water on the card, each cell's second ground and the table of neighbours are worked out, kept for the card's inputs, and logged
	if (waterMaterial && !allBuckets.empty() && !allNothingUnder.empty())
	{
		std::vector<int> secondPolygon;

		FindUnderCover(polygons, allBuckets.back(), allNothingUnder.back(), firstFaceY, m, uneven, AvPxCardMaterial_Numbers(cardMaterialKind).pipeLimit, &secondPolygon);

		// THE FLOORS UNDER COVER ARE LISTED TOO, for water only: the polygons second grounds lie on (a room's floor, which no line from the sky ever met) join the
		// level's floors, so the exact cut cuts them like any floor (everything over them covers them: no open piece, all covered) and the ground under cover is laid
		// from them. With snow they are not listed, and snow's floors, their ends and their seams are what they were. A steep face is no floor to lay on, as under
		// the sky. Listed after the floors' edges were worked out: none of their edges is an end of the snow
		long long const kMostFloorsUnderCover = 65536;   // (Tao 3) past it the rest are not listed, counted
		long long listed = 0, alreadyFloors = 0, steepUnder = 0, pastTheMost = 0, listedBeside = 0, listedByFloors = 0;

		// lists the level's polygon k as a floor of the water's ground under cover, unless it is one already, too steep to lay on, or past the most. True when listed
		auto listFloorUnderCover = [&](int k, bool counted)
		{
			if (k < 0 || (size_t)k >= polygons.size())
			{
				return false;
			}

			if (floorOf.find(k) != floorOf.end())
			{
				alreadyFloors += counted ? 1 : 0;
				return false;
			}

			AlienWaysPolygon const &p = polygons[(size_t)k];
			double n[3];
			FaceOf(p, n);
			double const s = n[1] > 0.0 ? -1.0 : 1.0;

			if (p.corners < 3 || s * n[1] * 1000.0 > -(double)kSteepUp)
			{
				steepUnder += counted ? 1 : 0;
				return false;
			}

			if (listed + listedBeside + listedByFloors >= kMostFloorsUnderCover)
			{
				pastTheMost++;
				return false;
			}

			AvPxBuildUpFloor f = {};
			f.module = 0;
			f.corners = std::min(p.corners, kAvPxBuildUpFloorMostCorners);

			for (int i = 0; i < kAvPxBuildUpFloorMostCorners; i++)
			{
				f.x[i] = i < f.corners ? p.x[i] : 0;
				f.y[i] = i < f.corners ? p.y[i] : 0;
				f.z[i] = i < f.corners ? p.z[i] : 0;
			}

			f.faceX = (int)std::lround(s * n[0] * 1000.0);
			f.faceY = (int)std::lround(s * n[1] * 1000.0);
			f.faceZ = (int)std::lround(s * n[2] * 1000.0);
			floorOf[k] = (int)AvPxBuildUpFloors.size();
			AvPxBuildUpFloors.push_back(f);
			return true;
		};

		for (size_t c = 0; c < secondPolygon.size(); c++)
		{
			listed += listFloorUnderCover(secondPolygon[c], true) ? 1 : 0;
		}

		// AND THE OTHER FLOORS OF THE SAME GROUND IN EACH SUCH CELL (2026-12-23: on a stair the water showed as slabs apart, one a
		// tread). A cell's second ground is ONE polygon, the one under the cell's middle. A stair has three or four treads to a cell, each a polygon of
		// its own: only the tread under the middle was a floor of the water's ground, so it alone was laid, one slab of water a metre, and the treads between were
		// bare. So every polygon looking up that lies in the cell under its first face, with its plane at the cell's middle within the ground builder's own "the
		// same ground" of the second ground (FloodSnow::kSameGround, the figure the sharing-out gives a part to the second sheet by), is listed too: the other
		// treads, the floor's other polygons a cell's middle misses. What comes with it, said: a thing's flat top that near the floor (a low crate, a kerb) is
		// such a floor too, and is wet with its cell's water
		std::vector<std::vector<int> > const &underBuckets = allBuckets.back();

		for (size_t c = 0; c < m.under.size() && c < underBuckets.size() && c < firstFaceY.size(); c++)
		{
			if (!m.under[c])
			{
				continue;
			}

			double const x = originX + ((double)(c % (size_t)cellsX) + 0.5) * (double)cell, z = originZ + ((double)(c / (size_t)cellsX) + 0.5) * (double)cell;
			double const low = originX + (double)(c % (size_t)cellsX) * (double)cell, lowZ = originZ + (double)(c / (size_t)cellsX) * (double)cell;

			for (int k : underBuckets[c])
			{
				if (k < 0 || (size_t)k >= polygons.size())
				{
					continue;
				}

				AlienWaysPolygon const &p = polygons[(size_t)k];

				if (p.invisible || AlienWays_KindOf(p.up) == kAlienWaysWall || IsNaN(p.up) || !(p.up > 0.0f) || p.corners < 3)
				{
					continue;   // as the second ground itself is chosen: a face looking up that the game draws
				}

				// it reaches into the cell's own square (its box does), and its plane at the cell's middle is the second ground's, under the first face
				double boxLow[2] = { (double)p.x[0], (double)p.z[0] }, boxHigh[2] = { (double)p.x[0], (double)p.z[0] };

				for (int i = 1; i < p.corners && i < kAlienWaysMostCorners; i++)
				{
					boxLow[0] = std::min(boxLow[0], (double)p.x[i]);
					boxHigh[0] = std::max(boxHigh[0], (double)p.x[i]);
					boxLow[1] = std::min(boxLow[1], (double)p.z[i]);
					boxHigh[1] = std::max(boxHigh[1], (double)p.z[i]);
				}

				if (boxHigh[0] <= low || boxLow[0] >= low + (double)cell || boxHigh[1] <= lowZ || boxLow[1] >= lowZ + (double)cell)
				{
					continue;
				}

				double n[3];
				FaceOf(p, n);

				if (std::fabs(n[1]) < 1e-6)
				{
					continue;
				}

				double const y = (double)p.y[0] - (n[0] * (x - (double)p.x[0]) + n[2] * (z - (double)p.z[0])) / n[1];

				if (!(std::fabs(y - (double)m.underY[c]) <= (double)FloodSnow::kSameGround) || y < (double)firstFaceY[c] + 2.0)
				{
					continue;
				}

				listedBeside += listFloorUnderCover(k, false) ? 1 : 0;
			}
		}

		// AND, WITH THE FLOORS ASKED (-dev -rendercardfloors), EVERY FLOOR THAT HOLDS A PLACE ON A LATER SHEET: a sheet a floor gives a floor its sheet whether or not
		// it is some cell's second ground, and the drawing lays each sheet from the cut's pieces of its floors. A floor that is only ever the third of its cells (a
		// floor under the room under the cover) was never listed, so the cut had no piece of it and its sheet no mesh, though the card held its water
		bool const floorsByPlace = AvPxCardFloors_Asked() && floorsKept.made && floorsKept.fits;

		for (int k : floorsByPlace ? floorsKept.underPolygons : std::vector<int>())
		{
			listedByFloors += listFloorUnderCover(k, false) ? 1 : 0;
		}

		LogString("AvPx under cover: the floors second grounds lie on: " + std::to_string(listed) + " listed for the water's ground under cover (no line from the sky met them), "
			+ std::to_string(alreadyFloors) + " cells on a floor already listed, " + std::to_string(steepUnder) + " on a face too steep to lay on, " + std::to_string(pastTheMost) + " past the most; and "
			+ std::to_string(listedBeside) + " more floors of the same ground in those cells that no cell's middle lies on (a stair's other treads, a floor's other polygons)"
			+ (floorsByPlace ? "; and " + std::to_string(listedByFloors) + " more that hold a place on a sheet after the first, of " + std::to_string(floorsKept.underPolygons.size())
				+ " such (a sheet a floor: a third floor, a deeper one)" : std::string("")));
	}

	relief.push_back(std::move(uneven));
	AvPxBuildUpModules.push_back(std::move(m));

	made->count = count;
	made->yLow = yLow;
	made->yHigh = yHigh;
	made->weathered = weathered;
	made->cell = cell;
	made->originX = originX;
	made->originZ = originZ;
	made->cellsX = cellsX;
	made->cellsZ = cellsZ;
	made->cells = cells;
	made->floorsNearOnly = floorsNearOnly;
	made->fine = fine;
	return true;
}

void AvPxBuildUp_Make()
{
	// the ground lookup kept from the last level, freed (its view first, so nothing reads what is gone)
	keptGround = { nullptr, nullptr, 0.0, 0.0, 0.0, 0, 0, 0.0, 0.0 };
	std::vector<AlienWaysPolygon>().swap(keptPolygons);
	std::vector<std::vector<int> >().swap(keptBuckets);
	AvPxBuildUpModules.clear();
	AvPxBuildUpLips.clear();
	AvPxBuildUpFloors.clear();
	AvPxBuildUpWalls.clear();
	AvPxBuildUpRocks.clear();
	AvPxBuildUpWallTops.clear();
	AvPxBuildUpBareFaces.clear();
	WallTopsInCell().clear();
	RocksInCell().clear();
	WallTopsPlace() = { 0.0, 0.0, 0.0 };
	AvPxBuildUpDoorBoxes.clear();
	snowCap.clear();
	waterDepth.clear();
	snowShare.clear();
	relief.clear();
	underCover = UnderCoverKept();
	floorsKept = FloorsKept();
	snowDepth.clear();
	falling.clear();
	links.clear();
	AvPxBuildUpTime = 0.0;
	owed = 0.0;
	AvPxBuildUpLayers = kAvPxBuildUpNone;
	waterMaterial = false;   // decided again below for this level; a level with no weather is never water
	cardMaterialKind = kAvPxCardMaterialSnow;

	AvPxWeatherAsk const &ask = AvPxWeather_Ask();

	if (ask.kind == AvPxWeatherAsk::None)
	{
		return;
	}

	AvPxBuildUpLayers = ask.kind == AvPxWeatherAsk::Snow ? kAvPxBuildUpSnow : kAvPxBuildUpFlood;

	// THE CARD'S MATERIAL (card_material.h): water on the card is rain, the card and the cut, with snow's machinery (its maps, its card inputs, its ground pass); the card alone steps it
	// (StepNow says why); it is asked by the launch word and turned down, said once, when one of those is missing
	{
		bool const wanted = AvPxCardMaterial_IsWater(AvPxCardMaterial_Asked());

		waterMaterial = wanted && ask.kind == AvPxWeatherAsk::Rain && AvPxSnowCard_On() && AvPxSnowCover_Cut();

		if (wanted && !waterMaterial)
		{
			LogString(std::string("AvPx card material: water was asked (-rendercardmaterial=water) but it needs rain (-renderweather=rain), the card (-rendersnowcard) and the cut (-rendersnowcover=cut): ") +
				(ask.kind != AvPxWeatherAsk::Rain ? "the weather is not rain" : (!AvPxSnowCard_On() ? "the card is off" : "the cut is off")) + ", so it stays as it was");
		}

		cardMaterialKind = waterMaterial ? AvPxCardMaterial_Asked() : kAvPxCardMaterialSnow;
		AvPxCardMaterialNumbers const numbers = AvPxCardMaterial_Numbers(cardMaterialKind);

		waterRainMmPerHour = waterMaterial ? numbers.rainMmPerHour : 0.0;
		subStep = AvPxCardMaterial_StepSecondsOf(numbers, cardMaterialKind);   // the table's step, or the water's with -dev -rendercardsteps=N (card_material.h)
		mostSubSteps = AvPxCardMaterial_MostStepsOf(numbers, cardMaterialKind);

		if (waterMaterial)
		{
			AvPxBuildUpLayers |= kAvPxBuildUpSnow;
		}
	}
	int const multiplier = ask.buildUp >= 1 && ask.buildUp <= 3600 ? ask.buildUp : 1;
	double const fullDepth = AvPxBuildUpLayers == kAvPxBuildUpSnow ? kAvPxSnowFullDepth : kAvPxWaterFullDepth;
	rate = waterRainMmPerHour > 0.0 ? waterRainMmPerHour * multiplier / 3600.0 : fullDepth * multiplier / 3600.0;   // water on the card: its own rain times the multiplier, as the old line multiplied its full depth

	// NO RAIN FEEDS THE WATER, when a run asks so (-dev -renderwaternorain; water_taps.h): its own switch, since a rain of 0 above means the build-up's own rate. The
	// card is then fed nothing from the sky and only the sources bring water (the rain is still drawn falling)
	if (waterMaterial && AvPxWaterTaps::NoRain())
	{
		rate = 0.0;
		LogString("AvPx water taps: no rain feeds the water on the card (-renderwaternorain): only the sources bring it");
	}

	// the trails: a window round the player (or the level's middle until the player is known), all of it unchanged
	AvPxTrail = AvPxTrailMap();
	trailChange.clear();
	walkers.clear();
	waveBodies.clear();
	waveFrames = 0;
	AvPxBuildUpCardInputs.wavesSize = 0;
	AvPxBuildUpCardInputs.wavesShiftX = AvPxBuildUpCardInputs.wavesShiftZ = 0;
	AvPxBuildUpCardInputs.wavesOwed = 0.0;
	AvPxBuildUpCardInputs.bodies.clear();
	printsMade = printsOnNoSnow = walkersSeen = playerOnFloor = playerSeen = objectsStamped = objectsPastCap = 0;

	if ((AvPxBuildUpLayers & kAvPxBuildUpSnow) && !waterMaterial)
	{
		AvPxTrail.size = kAvPxTrailSize;
		AvPxTrail.cellSize = kAvPxTrailCell;
		AvPxTrail.top.assign((size_t)kAvPxTrailSize * (size_t)kAvPxTrailSize, (uint16_t)kAvPxTrailNoChange);
		trailChange.assign((size_t)kAvPxTrailSize * (size_t)kAvPxTrailSize, 0.0f);
		double const half = 0.5 * kAvPxTrailSize * kAvPxTrailCell;
		double const px = Player && Player->ObStrategyBlock && Player->ObStrategyBlock->DynPtr ? Player->ObStrategyBlock->DynPtr->Position.vx : 0.0;
		double const pz = Player && Player->ObStrategyBlock && Player->ObStrategyBlock->DynPtr ? Player->ObStrategyBlock->DynPtr->Position.vz : 0.0;
		AvPxTrail.originX = (int)(std::floor((px - half) / kAvPxTrailCell) * kAvPxTrailCell);
		AvPxTrail.originZ = (int)(std::floor((pz - half) / kAvPxTrailCell) * kAvPxTrailCell);
		AvPxTrail.version = 1;
	}
	meanSnow = 0.0;
	meanWater = 0.0;

	int64_t const makeStarted = Platform_Ticks();
	std::vector<AlienWaysPolygon> polygons;
	std::vector<AlienWaysRange> ranges;
	std::vector<AlienWaysLevelDoor> doors;
	AlienWaysLevelCounts counts;
	char const *const why = AlienWaysLevel_List(&polygons, &ranges, &doors, &counts);

	if (why)
	{
		LogString(std::string("AvPx build-up: no maps, as the level's polygons can't be listed (") + why + ")");
		return;
	}

	// THE DOORS AS THEY STAND (2026-12-22): the listing has every module in its own shape, and a morph door's own shape is its OPEN frame (frame 0;
	// avpx_rain_doors.h), while every door starts SHUT. Read so, a shut hatch in a roof was a hole: the sky lines fell through it to the floor inside, snow
	// built up there, and the roof round it was an edge with balls along it. So the level is read as the sky's volumes and the exact cut read it, from
	// one list (AvPxSkyLevelPolygons, sky_volumes.h, made by AvPxRain_BuildRoofs before this): every door module replaced by its whole shape SHUT, only
	// its moving faces carrying the door's number. A shut door is then a floor that takes snow, and a roof over what is under it. The map is made once,
	// so a door that opens later keeps its shut place here (the log says so)
	std::vector<AlienWaysPolygon> const &shutLevel = AvPxSkyLevelPolygons();
	bool const doorsShut = !shutLevel.empty();

	if (doorsShut)
	{
		polygons = shutLevel;
	}

	long long doorFacesListed = 0;

	// (and the level's own lowest and highest corner, for the card: every ground the map finds lies on one of these polygons)
	levelLeastY = 1;
	levelMostY = 0;

	for (AlienWaysPolygon const &p : polygons)
	{
		doorFacesListed += p.door != 0 ? 1 : 0;

		for (int k = 0; k < p.corners && k < kAlienWaysMostCorners; k++)
		{
			bool const first = levelLeastY > levelMostY;

			levelLeastY = first ? p.y[k] : std::min<long long>(levelLeastY, p.y[k]);
			levelMostY = first ? p.y[k] : std::max<long long>(levelMostY, p.y[k]);
		}
	}

	long long totalOpen = 0, leftToAnother = 0;
	int flushLips = 0, pastCap = 0, acrossLips = 0;
	long long noFloorNothing = 0, noFloorMissed = 0, throughCracks = 0;
	int floorsFromBelow = 0;
	long long lidsPassed = 0;
	long long steepCells = 0;   // open cells on a face too steep to lay snow on
	std::map<int, int> floorOf;   // the level's polygon -> its one entry in AvPxBuildUpFloors
	std::vector<std::vector<std::vector<int> > > allBuckets;   // per map, per cell: the polygons near it, which the edges' wall test reads
	std::vector<std::vector<uint8_t> > allNothingUnder;        // per map, per cell: 1 where the sky line found nothing (closed for that alone: an edge may look past it)

	// THE MAP (MakeTheMap, above): made in one place, before the snow's work, which reads it. Then the names that work reads, as they were
	MapMade made;

	if (!MakeTheMap(polygons, doorsShut, doorFacesListed, totalOpen, leftToAnother, noFloorNothing, floorsFromBelow, lidsPassed, steepCells, floorOf, allBuckets, allNothingUnder,
	                &made))
	{
		return;
	}

	int const count = made.count;
	long long const yLow = made.yLow, yHigh = made.yHigh;
	int const weathered = made.weathered;
	long long const cell = made.cell, originX = made.originX, originZ = made.originZ, cellsX = made.cellsX, cellsZ = made.cellsZ;
	size_t const cells = made.cells;
	int const floorsNearOnly = made.floorsNearOnly;
	int const fine = made.fine;
	AvPxBuildUpModule &m = AvPxBuildUpModules[0];   // the map MakeTheMap kept, its list's only one: the snow below reads it as it read the local it was

	// THE WALLS AND THE DRIFTS AGAINST THEM (2026-12-22: snow on the walls, and a drift at their foot). Each wall-kind polygon whose foot stands on an
	// open cell is listed for the drawing (AvPxBuildUpWall), and the open cells in front of it, out to kDriftReach, take a bigger share of the snowfall
	// and hold more (up to kAvPxSnowDriftDepth at the wall), so a ramp builds against it; more on a wall facing into its module's wind
	double const kDriftReach = 3000.0;
	std::vector<float> boost(cells, 0.0f);
	int wallsPastCap = 0, wallsByADoor = 0, wallsTiny = 0, wallsStacked = 0, wallsStackedPastCap = 0, wallsStackedRefused = 0, inTheAirPastCap = 0, topsTooLong = 0, topsPastCellCap = 0, bareFacesPastCap = 0;
	// THE RULES, counted for the log: the faces taken by each (a rock face is no wall: AvPxBuildUpRock). A face facing down is a wall as ever
	int wallsUpright = 0, wallsFacingDown = 0, rocksSeen = 0, rocksOutside = 0, rocksDegenerate = 0, rocksPastCap = 0, cliffFaces = 0, rocksTooWide = 0, rocksPastCellCap = 0;
	size_t const kMostInTheAir = 1u << 16;   // the faces in the air kept for THE STACKED FACES (Tao 3: a hostile level of floating faces costs no more)
	// the faces whose lowest edge stands in the AIR over the open ground in front (THE STACKED FACES, below, lists those that stand on a wall): the
	// polygon, the side it is open on, its way out, its lowest edge's middle, its lowest and its top y, and the ground in front there
	struct InTheAir
	{
		size_t polygon;
		double side, nx, nz, bx, bz;
		int bottom, top, ground;
	};
	std::vector<InTheAir> inTheAir;

	// THE DOORWAYS: each door's box (its faces' corners), grown 1.2 m across and 1 m up and down. A face whose middle lies in one borders a doorway's
	// opening (its frame, the lintel, the corners round it): no side snow there, which hung in a doorway as white blocks and bars
	struct DoorBox
	{
		double x0, y0, z0, x1, y1, z1;
	};

	std::vector<DoorBox> doorBoxes;

	for (AlienWaysPolygon const &d : polygons)
	{
		if (d.door == 0 || d.corners < 3 || d.corners > kAlienWaysMostCorners)
		{
			continue;
		}

		DoorBox b = { (double)d.x[0], (double)d.y[0], (double)d.z[0], (double)d.x[0], (double)d.y[0], (double)d.z[0] };

		for (int i = 1; i < d.corners; i++)
		{
			b.x0 = std::min(b.x0, (double)d.x[i]);
			b.y0 = std::min(b.y0, (double)d.y[i]);
			b.z0 = std::min(b.z0, (double)d.z[i]);
			b.x1 = std::max(b.x1, (double)d.x[i]);
			b.y1 = std::max(b.y1, (double)d.y[i]);
			b.z1 = std::max(b.z1, (double)d.z[i]);
		}

		b.x0 -= 1200.0;
		b.z0 -= 1200.0;
		b.x1 += 1200.0;
		b.z1 += 1200.0;
		b.y0 -= 1000.0;
		b.y1 += 1000.0;
		doorBoxes.push_back(b);
		AvPxBuildUpDoorBoxes.push_back({ (float)b.x0, (float)b.y0, (float)b.z0, (float)b.x1, (float)b.y1, (float)b.z1 });
	}

	// whether a face borders a doorway's opening: its middle lies in one of the boxes above
	auto const byADoor = [&doorBoxes](AlienWaysPolygon const &p) -> bool
	{
		double mx = 0.0, my = 0.0, mz = 0.0;

		for (int i = 0; i < p.corners; i++)
		{
			mx += p.x[i];
			my += p.y[i];
			mz += p.z[i];
		}

		mx /= p.corners;
		my /= p.corners;
		mz /= p.corners;

		for (DoorBox const &b : doorBoxes)
		{
			if (mx >= b.x0 && mx <= b.x1 && my >= b.y0 && my <= b.y1 && mz >= b.z0 && mz <= b.z1)
			{
				return true;
			}
		}

		return false;
	};

	// windward: the wind of the module whose box holds a face's foot (windDirection: the way the wind blows toward, degrees from +z toward +x; windLean
	// above 0 when the module has a wind of its own), for a face whose way out is (ox, oz)
	auto const windwardAt = [count](double x, double z, int y, double ox, double oz) -> float
	{
		for (int r = 0; r < count; r++)
		{
			AvPxRainModule const &rain = AvPxRainModules[r];

			if (x >= rain.xMin && x <= rain.xMax && z >= rain.zMin && z <= rain.zMax && y >= rain.yMin - 2 && y <= rain.yMax + 2)
			{
				if (rain.windLean > 0)
				{
					double const towards = rain.windDirection * 3.14159265358979323846 / 180.0;
					double const facing = -(ox * std::sin(towards) + oz * std::cos(towards));   // 1: it faces straight into the wind
					return (float)(0.5 + 0.5 * facing);
				}

				break;
			}
		}

		return 0.5f;
	};

	// TWO PLACES TO LOOK FROM, for the runs that film the side snow (said in the log): the tall wall nearest the map's middle with open ground 6 m in front
	// of it, and the biggest steep face with open ground 8 m in front; each as where to stand (on that ground) and where to look (the wall's foot, the
	// face's middle), in the world's units
	struct ViewPick
	{
		bool found = false;
		double score = 0.0;
		double stand[3] = { 0.0, 0.0, 0.0 }, look[3] = { 0.0, 0.0, 0.0 };
	};

	ViewPick wallView, steepView;
	double const middleX = originX + 0.5 * (double)cellsX * cell, middleZ = originZ + 0.5 * (double)cellsZ * cell;

	// THE BOULDERS AND THE CLIFFS (rock_bodies.h says the rule and why): every face the side snow looks at is grouped into rocks by the corners they share, before
	// the loop below reads them. A face the rock rule takes, of a rock no taller than kAvPxBoulderMost, is a boulder's: the loop gives it to the ground. A face of a
	// taller rock is a cliff's: the loop treats it as the wall it is, exactly as it treats a face the rule never took
	// a face the side snow looks at: seen, no door's (its snow would be made once where the door stood at the level's start, and stay hanging in the doorway
	// when it opens), 3 to 8 corners, and a wall or a floor too steep to hold snow lying on it
	auto const sideSnowLooksAt = [&](AlienWaysPolygon const &p) -> bool
	{
		AlienWaysKind const kind = AlienWays_KindOf(p.up);
		return !p.invisible && p.door == 0 && p.corners >= 3 && p.corners <= kAlienWaysMostCorners && (kind == kAlienWaysWall || (kind == kAlienWaysFloor && p.up < kSteepUp / 1000.0f));
	};
	// THE ROCK RULE (ours, 2026-12-23): a face that faces UP, from 1 degree off upright to the floors' 55 degrees.
	// IT IS THE SNOW'S: with water on the card no face is a rock's, and a boulder keeps its walls and its curtain as before. Laid as ground, its faces were drawn as
	// water over their whole height (a run with a boulder standing in a pool: 125,798 more water pixels in the colour view, the rock painted to its top), as a
	// face's corners are not a cell's ground and the water's read is made for a floor. Water on a face is the one water surface's own piece of work
	auto const rockRuleTakes = [&](AlienWaysPolygon const &p) -> bool
	{
		return !waterMaterial && !IsNaN(p.up) && p.up >= kAvPxRockFromUp && p.up < kSteepUp / 1000.0f;   // a facing that is no number is no rock: told by its bits first (real_numbers.h)
	};
	std::vector<char> boulderFace(polygons.size(), 0);   // for each of the level's polygons: 1 when it is a face of a boulder
	int rocksFound = 0, bouldersFound = 0, cliffsFound = 0, boulderFaces = 0, boulderFacesWithWalls = 0;
	long long tallestBoulder = 0, lowestCliff = 0;
	{
		// the upright and the overhanging faces are grouped in too, though the rule takes none of them: a slanted run in a tall wall, with an upright band over
		// it, is then part of that wall's rock (a cliff), not a short rock of its own lying as a sheet inside the wall's coat
		std::vector<AvPxRockFaceCorners> steepFaces;
		std::vector<size_t> steepFaceAt;   // each one's place in the level's polygons

		for (size_t k = 0; k < polygons.size(); k++)
		{
			AlienWaysPolygon const &p = polygons[k];

			if (sideSnowLooksAt(p))
			{
				steepFaces.push_back({ p.corners, p.x, p.y, p.z });
				steepFaceAt.push_back(k);
			}
		}

		AvPxRockBodies const bodies = AvPxRock_Group(steepFaces.data(), steepFaces.size());
		std::vector<char> hasRuleFace(bodies.top.size(), 0), hasWallFace(bodies.top.size(), 0);   // for each rock: a face the rule takes, a face it doesn't

		for (size_t i = 0; i < steepFaces.size(); i++)
		{
			int const rockAt = bodies.rockOf[i];

			if (rockAt >= 0 && rockRuleTakes(polygons[steepFaceAt[i]]))
			{
				hasRuleFace[(size_t)rockAt] = 1;
			}
			else if (rockAt >= 0)
			{
				hasWallFace[(size_t)rockAt] = 1;
			}
		}

		for (size_t i = 0; i < steepFaces.size(); i++)
		{
			if (rockRuleTakes(polygons[steepFaceAt[i]]) && AvPxRock_FaceIsABoulders(bodies, i))
			{
				boulderFace[steepFaceAt[i]] = 1;
				boulderFaces++;
				boulderFacesWithWalls += hasWallFace[(size_t)bodies.rockOf[i]] ? 1 : 0;
			}
		}

		// counted for the log: the rocks that have a face the rule takes (a rock of upright faces alone is plain walls)
		for (size_t r = 0; r < bodies.top.size(); r++)
		{
			if (!hasRuleFace[r])
			{
				continue;
			}

			long long const height = AvPxRock_Height(bodies, (int)r);

			rocksFound++;

			if (height <= (long long)kAvPxBoulderMost)
			{
				tallestBoulder = bouldersFound == 0 ? height : std::max(tallestBoulder, height);
				bouldersFound++;
			}
			else
			{
				lowestCliff = cliffsFound == 0 ? height : std::min(lowestCliff, height);
				cliffsFound++;
			}
		}

		// THE BOULDERS' PLACES, said in the log so a run can stand by one (the tallest kBouldersSaid; each one's box seen from above, from its faces' whole-number
		// corners, its middle, and its top and foot)
		{
			size_t const kBouldersSaid = 8;
			size_t const rocks = bodies.top.size();
			std::vector<long long> lowX(rocks, LLONG_MAX), highX(rocks, LLONG_MIN), lowZ(rocks, LLONG_MAX), highZ(rocks, LLONG_MIN);

			for (size_t i = 0; i < steepFaces.size(); i++)
			{
				int const r = bodies.rockOf[i];

				if (r < 0 || (size_t)r >= rocks)
				{
					continue;
				}

				for (int c = 0; c < steepFaces[i].corners && c < kAvPxBuildUpFloorMostCorners; c++)
				{
					lowX[(size_t)r] = std::min(lowX[(size_t)r], (long long)steepFaces[i].x[c]);
					highX[(size_t)r] = std::max(highX[(size_t)r], (long long)steepFaces[i].x[c]);
					lowZ[(size_t)r] = std::min(lowZ[(size_t)r], (long long)steepFaces[i].z[c]);
					highZ[(size_t)r] = std::max(highZ[(size_t)r], (long long)steepFaces[i].z[c]);
				}
			}

			std::vector<size_t> boulders;

			for (size_t r = 0; r < rocks; r++)
			{
				if (hasRuleFace[r] && AvPxRock_Height(bodies, (int)r) <= (long long)kAvPxBoulderMost && lowX[r] <= highX[r] && lowZ[r] <= highZ[r])
				{
					boulders.push_back(r);
				}
			}

			std::sort(boulders.begin(), boulders.end(), [&](size_t a, size_t b) { return AvPxRock_Height(bodies, (int)a) > AvPxRock_Height(bodies, (int)b); });

			for (size_t k = 0; k < boulders.size() && k < kBouldersSaid; k++)
			{
				size_t const r = boulders[k];

				LogString("AvPx build-up: a boulder (the tallest first, at most " + std::to_string(kBouldersSaid) + " of " + std::to_string(boulders.size()) + "): its middle at x " +
				          std::to_string((lowX[r] + highX[r]) / 2) + ", z " + std::to_string((lowZ[r] + highZ[r]) / 2) + ", " + std::to_string(highX[r] - lowX[r]) + " x " +
				          std::to_string(highZ[r] - lowZ[r]) + " mm seen from above, from y " + std::to_string(bodies.top[r]) + " to " + std::to_string(bodies.bottom[r]) + " (y grows down: " +
				          std::to_string(AvPxRock_Height(bodies, (int)r)) + " mm tall), " + std::to_string(bodies.faces[r]) + " faces");
			}
		}
	}

	for (size_t k = 0; k < polygons.size(); k++)
	{
		AlienWaysPolygon const &p = polygons[k];

		// a wall, or a floor too steep to hold snow lying on it (the side snow goes on both)
		if (!sideSnowLooksAt(p))
		{
			continue;
		}

		// THE ROCK (ours, 2026-12-23): a face the rock rule takes that is a BOULDER's (THE BOULDERS AND THE CLIFFS, above) is the rock's: it goes to the ground's floors
		// (its own list, AvPxBuildUpRocks), not the walls', not the faces in the air and not the stacked ones. A cliff's face, a face under 1 degree off upright (|up|
		// under kAvPxRockFromUp) and a face facing down are walls, exactly as before. The loop below goes on with a rock only to pick the biggest steep face to film from
		bool const rock = boulderFace[k] != 0;

		double n[3];
		FaceOf(p, n);

		if (rock)
		{
			rocksSeen++;
			double mx = 0.0, my = 0.0, mz = 0.0;

			for (int i = 0; i < p.corners; i++)
			{
				mx += p.x[i];
				my += p.y[i];
				mz += p.z[i];
			}

			mx /= p.corners;
			my /= p.corners;
			mz /= p.corners;
			bool inAWeatheredBox = false;

			for (int r = 0; r < count && !inAWeatheredBox; r++)
			{
				AvPxRainModule const &rain = AvPxRainModules[r];
				inAWeatheredBox = mx >= rain.xMin && mx <= rain.xMax && mz >= rain.zMin && mz <= rain.zMax && my >= rain.yMin - 2.0 && my <= rain.yMax + 2.0;
			}

			// the plane from the corners (Newell's sum), turned to face up when the polygon winds the other way (a one-sided face met on its back)
			double const up = n[1] < 0.0 ? -n[1] : n[1];

			if (!inAWeatheredBox)
			{
				rocksOutside++;
			}
			else if (IsNaN(up) || !(up >= 0.01))
			{
				rocksDegenerate++;   // no area, or not the face its listing says (a hostile level)
			}
			else if ((int)AvPxBuildUpRocks.size() >= kAvPxBuildUpMostRocks)
			{
				rocksPastCap++;
			}
			else
			{
				double const s = 1000.0 / up;   // the facing in its slope form: faceY -1000, faceX and faceZ the change of y over a metre (flood_snow_view.h reads them as ratios)
				double const sign = n[1] < 0.0 ? 1.0 : -1.0;
				AvPxBuildUpRock r = {};
				r.corners = std::min(p.corners, kAvPxBuildUpFloorMostCorners);

				for (int i = 0; i < kAvPxBuildUpFloorMostCorners; i++)
				{
					r.x[i] = i < r.corners ? p.x[i] : 0;
					r.y[i] = i < r.corners ? p.y[i] : 0;
					r.z[i] = i < r.corners ? p.z[i] : 0;
				}

				r.faceX = (int)std::lround(sign * n[0] * s);
				r.faceY = -1000;
				r.faceZ = (int)std::lround(sign * n[2] * s);
				AvPxBuildUpRocks.push_back(r);
			}
		}
		else if (rockRuleTakes(p))
		{
			cliffFaces++;   // a cliff's: a wall
		}
		else if (p.up > -kAvPxRockFromUp)
		{
			wallsUpright++;
		}
		else
		{
			wallsFacingDown++;
		}

		double const flat = std::sqrt(n[0] * n[0] + n[2] * n[2]);

		if (flat < 0.5)
		{
			continue;
		}

		double const nx = n[0] / flat, nz = n[2] / flat;

		// its lowest edge: the corners within 50 units of its lowest y (the largest), and their middle
		int bottom = p.y[0];

		for (int i = 1; i < p.corners; i++)
		{
			bottom = std::max(bottom, p.y[i]);
		}

		double bx = 0.0, bz = 0.0;
		int low = 0;

		for (int i = 0; i < p.corners; i++)
		{
			if (bottom - p.y[i] <= 50)
			{
				bx += p.x[i];
				bz += p.z[i];
				low++;
			}
		}

		bx /= low;
		bz /= low;
		int faceTop = p.y[0];

		for (int i = 1; i < p.corners; i++)
		{
			faceTop = std::min(faceTop, p.y[i]);
		}

		// its open side: the cell 50 cm out on either side of the lowest edge, open, with its ground within 50 cm of that edge
		auto cellAt = [&](double x, double z) -> long long
		{
			long long const cx = (long long)std::floor((x - originX) / (double)cell), cz = (long long)std::floor((z - originZ) / (double)cell);
			return cx < 0 || cz < 0 || cx >= cellsX || cz >= cellsZ ? -1 : cz * cellsX + cx;
		};

		double side = 0.0;
		long long front = -1;

		for (double s : { 1.0, -1.0 })
		{
			long long const c = cellAt(bx + s * nx * 500.0, bz + s * nz * 500.0);

			// the face STANDS UP OUT OF the ground in front: that ground lies at least 20 cm below the face's top and no more than 50 cm below its lowest
			// edge (a rock sunk into the ground has its lowest edge under the ground in front of it). A face under an overhang fails: the sky line in
			// front of it lands on the roof over it, at or above its top, and a sheltered face holds no snow
			if (c >= 0 && m.open[(size_t)c] && m.groundY[(size_t)c] <= bottom + 500 && m.groundY[(size_t)c] >= faceTop + 200)
			{
				side = s;
				front = c;
				break;
			}
		}

		if (front < 0)
		{
			if (rock)
			{
				continue;   // a rock is no face in the air: it stands in the ground's floors
			}

			// a face whose lowest edge stands in the AIR over the open ground in front, more than 50 cm over it (the upper polygon of a wall split in two,
			// a fascia): kept for THE STACKED FACES (below), which lists it after all if it stands on a wall
			for (double s : { 1.0, -1.0 })
			{
				long long const c = cellAt(bx + s * nx * 500.0, bz + s * nz * 500.0);

				if (c >= 0 && m.open[(size_t)c] && m.groundY[(size_t)c] > bottom + 500)
				{
					if (inTheAir.size() < kMostInTheAir)
					{
						inTheAir.push_back({ k, s, nx, nz, bx, bz, bottom, faceTop, (int)m.groundY[(size_t)c] });
					}
					else
					{
						inTheAirPastCap++;
					}

					break;
				}
			}

			continue;
		}

		// a tiny step (a seam between a roof's polygons, a kerb) holds no coat of its own: the ground's snow rounds over it, and a coat there showed as a
		// thin bright line along the seam
		if (!rock && bottom - faceTop < 250)
		{
			wallsTiny++;
			continue;
		}

		// borders a doorway's opening: no side snow
		if (!rock && byADoor(p))
		{
			wallsByADoor++;
			continue;
		}

		if (!rock && (int)AvPxBuildUpWalls.size() >= kAvPxBuildUpMostWalls)
		{
			wallsPastCap++;
			continue;
		}

		double const ox = side * nx, oz = side * nz;
		AvPxBuildUpWall w;
		w.corners = p.corners;
		w.outX = (int)std::lround(ox * 1000.0);
		w.outZ = (int)std::lround(oz * 1000.0);

		for (int i = 0; i < kAvPxBuildUpFloorMostCorners; i++)
		{
			bool const used = i < p.corners;
			double const px = used ? p.x[i] + ox * 500.0 : 0.0, pz = used ? p.z[i] + oz * 500.0 : 0.0;
			long long const c = used ? cellAt(px, pz) : -1;
			w.x[i] = used ? p.x[i] : 0;
			w.y[i] = used ? p.y[i] : 0;
			w.z[i] = used ? p.z[i] : 0;
			w.footY[i] = used ? (c >= 0 && m.open[(size_t)c] ? m.groundY[(size_t)c] : m.groundY[(size_t)front]) : 0;
			w.mapU[i] = used ? (float)((px - originX) / ((double)cellsX * cell)) : 0.0f;
			w.mapV[i] = used ? (float)((pz - originZ) / ((double)cellsZ * cell)) : 0.0f;
		}

		w.windward = windwardAt(bx, bz, bottom, ox, oz);   // the wind of the module that holds its foot

		w.topY = p.y[0];

		for (int i = 1; i < p.corners; i++)
		{
			w.topY = std::min(w.topY, p.y[i]);
		}

		w.topLip = 0;   // found once the edges are known, below

		if (!rock)
		{
			AvPxBuildUpWalls.push_back(w);   // (a rock goes on only to be a place to film from)
		}

		// a place to look at it from: open ground straight out in front (6 m from a wall, 8 m from a steep face), its ground within 3 m of the foot
		{
			int top = p.y[0];
			double cx = 0.0, cy = 0.0, cz = 0.0;

			for (int i = 0; i < p.corners; i++)
			{
				top = std::min(top, p.y[i]);
				cx += p.x[i];
				cy += p.y[i];
				cz += p.z[i];
			}

			cx /= p.corners;
			cy /= p.corners;
			cz /= p.corners;
			bool const steepFace = rock;
			double const away = steepFace ? 8000.0 : 6000.0;
			long long const standCell = cellAt(bx + ox * away, bz + oz * away);

			if (standCell >= 0 && m.open[(size_t)standCell] && std::abs((long long)m.groundY[(size_t)standCell] - bottom) <= 3000)
			{
				double const tall = (double)(bottom - top);
				double const nearMiddle = std::sqrt((bx - middleX) * (bx - middleX) + (bz - middleZ) * (bz - middleZ));
				ViewPick &pick = steepFace ? steepView : wallView;
				double const score = steepFace ? tall * FaceWidth(p, ox, oz) : (tall >= 2000.0 ? 1.0e9 - nearMiddle : -1.0);

				if (score > 0.0 && (!pick.found || score > pick.score))
				{
					pick.found = true;
					pick.score = score;
					pick.stand[0] = bx + ox * away;
					pick.stand[1] = m.groundY[(size_t)standCell];
					pick.stand[2] = bz + oz * away;
					pick.look[0] = steepFace ? cx : bx;
					pick.look[1] = steepFace ? cy : bottom - 100.0;
					pick.look[2] = steepFace ? cz : bz;
				}
			}
		}

		// the drift: the open cells in front of it, within kDriftReach of its plane and along its width, on ground within 50 cm of its foot
		double alongLow = 0.0, alongHigh = 0.0;

		for (int i = 0; i < p.corners; i++)
		{
			double const along = -oz * p.x[i] + ox * p.z[i];
			alongLow = i == 0 ? along : std::min(alongLow, along);
			alongHigh = i == 0 ? along : std::max(alongHigh, along);
		}

		double const lean = 0.6 + 0.4 * w.windward;
		long long const reach = (long long)std::ceil((kDriftReach + 2.0 * cell) / cell);
		long long const fx = (long long)std::floor((bx - originX) / cell), fz = (long long)std::floor((bz - originZ) / cell);
		long long const span = reach + (long long)std::ceil((alongHigh - alongLow) / cell);

		for (long long cz = std::max(0LL, fz - span); cz <= std::min(cellsZ - 1, fz + span); cz++)
		{
			for (long long cx = std::max(0LL, fx - span); cx <= std::min(cellsX - 1, fx + span); cx++)
			{
				size_t const c = (size_t)(cz * cellsX + cx);

				if (!m.open[c] || std::abs((long long)m.groundY[c] - bottom) > 500)
				{
					continue;
				}

				double const x = originX + (cx + 0.5) * (double)cell, z = originZ + (cz + 0.5) * (double)cell;
				double const away = (x - bx) * ox + (z - bz) * oz;
				double const along = -oz * x + ox * z;

				if (away <= 0.0 || away >= kDriftReach || along < alongLow - cell * 0.5 || along > alongHigh + cell * 0.5)
				{
					continue;
				}

				double const fall = 1.0 - away / kDriftReach;
				boost[c] = std::max(boost[c], (float)(fall * fall * (3.0 - 2.0 * fall) * lean));   // a smooth ramp, steepest half way
			}
		}
	}

	// THE STACKED FACES (2026-12-23; the intent, ours: "A wall's ice patch carries on across the seam to the next face"). A tall wall that the level
	// splits into polygons one over another has its upper ones standing in the air: their lowest edge lies metres over the ground in front, so the test
	// above left them out, and their part of the wall stayed bare, a band starting at the seam. Such a face is listed after all when it STANDS ON A
	// LISTED WALL: every corner of its lowest edge is a corner of a listed face's top edge, or lies within 10 mm of that edge (a T-join). Only the "in
	// the air" test is waived: it is still open in front (the cell it was found with), not a tiny step, not by a door, and under the walls' cap. Its
	// ground is the face it stands on: at each corner of its lowest edge, that face's ground along its top edge there (blended between the edge's two
	// ends), so the two faces carry one ground across the seam, and its coat thins by its height over the real ground. So no drift climbs it, and its
	// foot is never kept: it is no foot, it carries on from the lower face's top. Faces stack upward in rounds, at most kMostStackRounds (Tao 3: a hostile
	// tower costs no more), and a stacked face takes no part in the drifts or the places to film from
	std::vector<char> stacked(inTheAir.size(), 0);
	{
		int const kMostStackRounds = 16;
		size_t const kMostTopEdges = 1u << 18;
		std::vector<AvPxBuildUpWallTop> &tops = AvPxBuildUpWallTops;   // kept for the level: the stream's columns read them too (avpx_weather_buildup.h)
		// the top edges by the map's cells seen from above (Tao 3: a corner looks only in its own cell's, so a hostile level's many edges cost no more
		// than a cell's): each edge in every cell its box (grown 10 mm) touches, at most kMostCellsAnEdge cells; a longer edge is counted and not looked along
		int const kMostCellsAnEdge = 64;
		size_t const kMostTopsACell = 256;   // and at most this many edges a cell: a hostile pile through one place costs no more (the rest counted, not looked along there)
		std::map<std::pair<long long, long long>, std::vector<uint32_t>> &topsInCell = WallTopsInCell();
		WallTopsPlace() = { (double)originX, (double)originZ, (double)cell };
		auto const cellOf = [cell](double v, double origin) -> long long
		{
			return (long long)std::floor((v - origin) / (double)cell);
		};

		// THE LISTED ROCKS' FACES BY CELL (AvPxBuildUp_RockNear looks there): each in every cell its box (grown 10 mm) touches. A boulder is at most
		// kAvPxBoulderMost tall, but nothing holds how wide one is, so a face over kMostCellsARock cells is counted and not looked for (Tao 3), and a cell
		// takes at most kMostTopsACell faces, the rest counted
		{
			long long const kMostCellsARock = 256;

			for (size_t r = 0; r < AvPxBuildUpRocks.size(); r++)
			{
				AvPxBuildUpRock const &rock = AvPxBuildUpRocks[r];
				int x0 = rock.x[0], x1 = rock.x[0], z0 = rock.z[0], z1 = rock.z[0];

				for (int i = 1; i < rock.corners && i < kAvPxBuildUpFloorMostCorners; i++)
				{
					x0 = std::min(x0, rock.x[i]);
					x1 = std::max(x1, rock.x[i]);
					z0 = std::min(z0, rock.z[i]);
					z1 = std::max(z1, rock.z[i]);
				}

				long long const cx0 = cellOf(x0 - 10.0, (double)originX), cx1 = cellOf(x1 + 10.0, (double)originX), cz0 = cellOf(z0 - 10.0, (double)originZ), cz1 = cellOf(z1 + 10.0, (double)originZ);

				if ((cx1 - cx0 + 1) * (cz1 - cz0 + 1) > kMostCellsARock)
				{
					rocksTooWide++;
					continue;
				}

				for (long long cz = cz0; cz <= cz1; cz++)
				{
					for (long long cx = cx0; cx <= cx1; cx++)
					{
						std::vector<uint32_t> &bucket = RocksInCell()[{ cx, cz }];

						if (bucket.size() < kMostTopsACell)
						{
							bucket.push_back((uint32_t)r);
						}
						else
						{
							rocksPastCellCap++;
						}
					}
				}
			}
		}

		// a face's top edges: each of its edges whose two ends lie within 50 of its top (topY), kept with the face's number (face) and the ground under each
		// end (footY, one for each corner; or, when it is null, ground under every one)
		auto const addTopEdges = [&](int corners, int const *x, int const *y, int const *z, int topY, int face, int const *footY, int ground)
		{
			for (int i = 0; i < corners; i++)
			{
				int const j = (i + 1) % corners;

				if (y[i] - topY > 50 || y[j] - topY > 50 || tops.size() >= kMostTopEdges)
				{
					continue;
				}

				long long const cx0 = cellOf(std::min(x[i], x[j]) - 10.0, (double)originX), cx1 = cellOf(std::max(x[i], x[j]) + 10.0, (double)originX);
				long long const cz0 = cellOf(std::min(z[i], z[j]) - 10.0, (double)originZ), cz1 = cellOf(std::max(z[i], z[j]) + 10.0, (double)originZ);

				if ((cx1 - cx0 + 1) * (cz1 - cz0 + 1) > kMostCellsAnEdge)
				{
					topsTooLong++;
					continue;
				}

				tops.push_back({ x[i], y[i], z[i], x[j], y[j], z[j], face, footY ? footY[i] : ground, footY ? footY[j] : ground });

				for (long long cz = cz0; cz <= cz1; cz++)
				{
					for (long long cx = cx0; cx <= cx1; cx++)
					{
						std::vector<uint32_t> &bucket = topsInCell[{ cx, cz }];

						if (bucket.size() < kMostTopsACell)
						{
							bucket.push_back((uint32_t)(tops.size() - 1));
						}
						else
						{
							topsPastCellCap++;
						}
					}
				}
			}
		};

		// a listed wall's
		auto const addTops = [&](size_t wallAt)
		{
			AvPxBuildUpWall const &w = AvPxBuildUpWalls[wallAt];
			addTopEdges(w.corners, w.x, w.y, w.z, w.topY, (int)wallAt, w.footY, 0);
		};

		// the ground a point takes from the top edges in its cell: the first edge it lies within 10 mm of (in 3D), its two ends' grounds blended by
		// where the point lies along it; false when it lies on none
		auto const groundOnTops = [&](double x, double y, double z, int *ground) -> bool
		{
			auto const bucket = topsInCell.find({ cellOf(x, (double)originX), cellOf(z, (double)originZ) });

			if (bucket == topsInCell.end())
			{
				return false;
			}

			for (uint32_t const at : bucket->second)
			{
				AvPxBuildUpWallTop const &e = tops[at];
				double const ex = (double)e.bx - (double)e.ax, ey = (double)e.by - (double)e.ay, ez = (double)e.bz - (double)e.az;
				double const length2 = ex * ex + ey * ey + ez * ez;
				double const t = length2 > 0.0 ? std::max(0.0, std::min(1.0, ((x - e.ax) * ex + (y - e.ay) * ey + (z - e.az) * ez) / length2)) : 0.0;
				double const dx = e.ax + t * ex - x, dy = e.ay + t * ey - y, dz = e.az + t * ez - z;

				if (dx * dx + dy * dy + dz * dz <= 100.0)
				{
					*ground = (int)std::lround((double)e.groundA + t * ((double)e.groundB - (double)e.groundA));
					return true;
				}
			}

			return false;
		};

		for (size_t at = 0; at < AvPxBuildUpWalls.size(); at++)
		{
			addTops(at);
		}

		for (int round = 0; round < kMostStackRounds; round++)
		{
			int const before = wallsStacked;

			for (size_t s = 0; s < inTheAir.size(); s++)
			{
				InTheAir const &a = inTheAir[s];
				AlienWaysPolygon const &p = polygons[a.polygon];

				if (stacked[s] || p.corners < 3 || p.corners > kAvPxBuildUpFloorMostCorners)
				{
					continue;
				}

				// each corner of its lowest edge on a listed face's top edge, with that face's ground there
				int lowGround[kAvPxBuildUpFloorMostCorners] = {};
				bool lowest[kAvPxBuildUpFloorMostCorners] = {};
				bool onTops = true;

				for (int i = 0; i < p.corners && onTops; i++)
				{
					lowest[i] = a.bottom - p.y[i] <= 50;
					onTops = !lowest[i] || groundOnTops((double)p.x[i], (double)p.y[i], (double)p.z[i], &lowGround[i]);
				}

				if (!onTops)
				{
					continue;
				}

				stacked[s] = 1;   // it stands on a wall: decided, listed or not

				if (a.bottom - a.top < 250)
				{
					wallsTiny++;
					wallsStackedRefused++;
					continue;
				}

				if (byADoor(p))
				{
					wallsByADoor++;
					wallsStackedRefused++;
					continue;
				}

				if ((int)AvPxBuildUpWalls.size() >= kAvPxBuildUpMostWalls)
				{
					wallsStackedPastCap++;
					continue;
				}

				double const ox = a.side * a.nx, oz = a.side * a.nz;
				AvPxBuildUpWall w;
				w.corners = p.corners;
				w.outX = (int)std::lround(ox * 1000.0);
				w.outZ = (int)std::lround(oz * 1000.0);

				for (int i = 0; i < kAvPxBuildUpFloorMostCorners; i++)
				{
					bool const used = i < p.corners;
					double const px = used ? p.x[i] + ox * 500.0 : 0.0, pz = used ? p.z[i] + oz * 500.0 : 0.0;
					// a corner off the lowest edge takes the ground of the lowest corner nearest it seen from above (on an upright face: the one under it)
					int ground = a.ground;
					double nearest = -1.0;

					for (int j = 0; used && j < p.corners; j++)
					{
						double const dx = (double)p.x[j] - p.x[i], dz = (double)p.z[j] - p.z[i];
						double const d2 = dx * dx + dz * dz;

						if (lowest[j] && (nearest < 0.0 || d2 < nearest))
						{
							nearest = d2;
							ground = lowGround[j];
						}
					}

					w.x[i] = used ? p.x[i] : 0;
					w.y[i] = used ? p.y[i] : 0;
					w.z[i] = used ? p.z[i] : 0;
					w.footY[i] = used ? ground : 0;
					w.mapU[i] = used ? (float)((px - originX) / ((double)cellsX * cell)) : 0.0f;
					w.mapV[i] = used ? (float)((pz - originZ) / ((double)cellsZ * cell)) : 0.0f;
				}

				w.windward = windwardAt(a.bx, a.bz, a.bottom, ox, oz);
				w.topY = a.top;
				w.topLip = 0;   // found once the edges are known, below, as for every wall
				AvPxBuildUpWalls.push_back(w);
				addTops(AvPxBuildUpWalls.size() - 1);
				wallsStacked++;
			}

			if (wallsStacked == before)
			{
				break;
			}
		}

		// THE BARE FACES (avpx_weather_buildup.h): the faces in the air that stand on no wall (a roof's fascia, a beam's side) get no side snow, but the dusty
		// stream's veil runs down the face under its lip, and most lips hang over just such a face. So their top edges go into the same list, after the
		// stacking is done with it (a face never stacks on one), each with a number under 0 (-1 less its place in AvPxBuildUpBareFaces) and the ground in
		// front of it as the ground under its ends
		for (size_t s = 0; s < inTheAir.size(); s++)
		{
			InTheAir const &a = inTheAir[s];
			AlienWaysPolygon const &p = polygons[a.polygon];

			if (stacked[s] || p.corners < 3 || p.corners > kAvPxBuildUpFloorMostCorners || byADoor(p))
			{
				continue;
			}

			if ((int)AvPxBuildUpBareFaces.size() >= kAvPxBuildUpMostBareFaces)
			{
				bareFacesPastCap++;
				continue;
			}

			AvPxBuildUpBareFace bare = {};
			bare.corners = p.corners;
			bare.outX = (int)std::lround(a.side * a.nx * 1000.0);
			bare.outZ = (int)std::lround(a.side * a.nz * 1000.0);

			for (int i = 0; i < p.corners; i++)
			{
				bare.x[i] = p.x[i];
				bare.y[i] = p.y[i];
				bare.z[i] = p.z[i];
			}

			AvPxBuildUpBareFaces.push_back(bare);
			addTopEdges(bare.corners, bare.x, bare.y, bare.z, a.top, -1 - (int)(AvPxBuildUpBareFaces.size() - 1), nullptr, a.ground);
		}
	}

	for (int v = 0; v < 2; v++)
	{
		ViewPick const &pick = v == 0 ? wallView : steepView;

		if (pick.found)
		{
			LogString(std::string("AvPx build-up: a place to film the side snow from (") + (v == 0 ? "the tall wall nearest the middle" : "the biggest steep face")
				+ "): stand " + std::to_string((long long)pick.stand[0]) + "," + std::to_string((long long)pick.stand[1]) + "," + std::to_string((long long)pick.stand[2])
				+ " (on the ground; y grows down) look " + std::to_string((long long)pick.look[0]) + "," + std::to_string((long long)pick.look[1]) + "," + std::to_string((long long)pick.look[2]));
		}
	}

	// THE RULES' COUNTS (ours, 2026-12-23): how many faces each rule took among the level's polygons the side snow looked at (visible, no door's, 3 to 8 corners)
	LogString("AvPx build-up: faces by rule: " + std::to_string(wallsUpright) + " upright (|up| under " + std::to_string(kAvPxRockFromUp) + ", side snow as ever), " + std::to_string(rocksSeen) +
		" a boulder's (up from " + std::to_string(kAvPxRockFromUp) + " to " + std::to_string(kSteepUp / 1000.0) + ", facing up, its rock no taller than " + std::to_string(kAvPxBoulderMost) + " mm: " +
		std::to_string(AvPxBuildUpRocks.size()) + " listed as floors of the cut and the ground, " +
		std::to_string(rocksOutside) + " in no weathered module's box, " + std::to_string(rocksDegenerate) + " refused as no sound plane, " + std::to_string(rocksPastCap) + " past the cap of " +
		std::to_string(kAvPxBuildUpMostRocks) + "), " + std::to_string(cliffFaces) + " a cliff's (the same facing, its rock taller: side snow as ever), " + std::to_string(wallsFacingDown) +
		" facing down (side snow as ever); " + std::to_string(AvPxBuildUpWalls.size()) + " walls listed");
	LogString("AvPx build-up: the rocks (steep faces that share a corner are one rock, upright ones too; counted: those with a face of that facing): " + std::to_string(rocksFound) + " rocks, " +
		std::to_string(bouldersFound) + " boulders (" + std::to_string(boulderFaces) + " faces, " + std::to_string(boulderFacesWithWalls) + " of them in a rock that has upright faces too, the tallest " +
		std::to_string(tallestBoulder) + " mm) and " + std::to_string(cliffsFound) + " cliffs (the lowest " + std::to_string(lowestCliff) +
		" mm); the boulders' faces by cell for the stream: " + std::to_string(rocksTooWide) + " too wide to look for, " + std::to_string(rocksPastCellCap) + " past a cell's cap");

	std::vector<float> share(cells, 1.0f);
	std::vector<float> cap(cells, (float)kAvPxSnowFullDepth);
	int driftCells = 0;

	for (int cz = 0; cz < m.cellsZ; cz++)
	{
		for (int cx = 0; cx < m.cellsX; cx++)
		{
			size_t const c = (size_t)cz * (size_t)m.cellsX + (size_t)cx;
			share[c] = SnowShareAt(m.originX + (cx + 0.5) * m.cellSize, m.originZ + (cz + 0.5) * m.cellSize) * (1.0f + 1.5f * boost[c]);
			cap[c] = (float)(kAvPxSnowFullDepth + (kAvPxSnowDriftDepth - kAvPxSnowFullDepth) * boost[c]);
			driftCells += boost[c] > 0.0f ? 1 : 0;
		}
	}

	waterDepth.push_back(std::vector<double>(cells, 0.0));
	snowDepth.push_back(std::vector<double>(cells, 0.0));
	snowShare.push_back(std::move(share));
	snowCap.push_back(std::move(cap));


	// THE NEIGHBOURS AND THE EDGES, over every map at once, so water crosses from one module's map to the next. For each open cell and each of its
	// four sides, the neighbour is the cell beside it in its own map when that one is open; otherwise (past the map's border, or a cell the overlap
	// rule gave to another room) it is the open cell of another map under the same point, the one whose ground is nearest this one's from a step
	// above downwards (a higher one is that cell's own edge, found from its side). Within a step: water runs between them (in another map: a link,
	// below). Lower by more: an EDGE. A short line across the step, from the low cell's middle toward the high one, just under the lip, says whether
	// a wall stands right under it (the bridge) and where the lip really is
	int const stepX[4] = { 1, -1, 0, 0 }, stepZ[4] = { 0, 0, 1, -1 };
	long long mapReadsLeft = kMostMapReads;
	std::set<std::pair<long long, long long> > linked;

	for (size_t mi = 0; mi < AvPxBuildUpModules.size(); mi++)
	{
		AvPxBuildUpModule const &m = AvPxBuildUpModules[mi];

		for (int cz = 0; cz < m.cellsZ; cz++)
		{
			for (int cx = 0; cx < m.cellsX; cx++)
			{
				size_t const high = (size_t)cz * (size_t)m.cellsX + (size_t)cx;

				if (!m.open[high])
				{
					continue;
				}

				for (int d = 0; d < 4; d++)
				{
					int const nx = cx + stepX[d], nz = cz + stepZ[d];
					int lowMap = -1;
					size_t low = 0;

					if (nx >= 0 && nz >= 0 && nx < m.cellsX && nz < m.cellsZ && m.open[(size_t)nz * (size_t)m.cellsX + (size_t)nx])
					{
						lowMap = (int)mi;
						low = (size_t)nz * (size_t)m.cellsX + (size_t)nx;
					}
					else
					{
						// another map's open cell under the neighbour's middle
						double const px = m.originX + (nx + 0.5) * m.cellSize, pz = m.originZ + (nz + 0.5) * m.cellSize;
						long long best = 0;

						for (size_t mj = 0; mj < AvPxBuildUpModules.size() && mapReadsLeft > 0; mj++)
						{
							if (mj == mi)
							{
								continue;
							}

							mapReadsLeft--;
							AvPxBuildUpModule const &o = AvPxBuildUpModules[mj];
							int const ox = (int)std::floor((px - o.originX) / o.cellSize), oz = (int)std::floor((pz - o.originZ) / o.cellSize);

							if (ox < 0 || oz < 0 || ox >= o.cellsX || oz >= o.cellsZ)
							{
								continue;
							}

							size_t const oc = (size_t)oz * (size_t)o.cellsX + (size_t)ox;
							long long const lower = (long long)o.groundY[oc] - m.groundY[high];   // > 0: below this cell (y grows down)

							if (!o.open[oc] || lower < -kAvPxBuildUpStep)
							{
								continue;
							}

							if (lowMap < 0 || std::llabs(lower) < std::llabs(best))
							{
								lowMap = (int)mj;
								low = oc;
								best = lower;
							}
						}
					}

					// PAST CLOSED CELLS (avpx_weather_buildup.h kAvPxLipReach): when the cell beside is closed only because its sky line found nothing (it fell past
					// faces steep enough to be walls, as round a pillar whose sides flare out under its top), look on along the same way, past at most
					// kAvPxLipReach such cells, for the first open cell. It is this cell's low side only if it lies kAvPxEdgeDropsFrom or more lower: the snow
					// falls off the top over the flare and lands there. A cell closed for any other reason (a face in no weathered module), or the map's
					// border, ends the look: nothing is ever looked through but empty sky
					int walked = 0;
					int lowX = nx, lowZ = nz;

					if (lowMap < 0 && mi < allNothingUnder.size() && nx >= 0 && nz >= 0 && nx < m.cellsX && nz < m.cellsZ &&
					    allNothingUnder[mi][(size_t)nz * (size_t)m.cellsX + (size_t)nx])
					{
						for (int s = 2; s <= kAvPxLipReach + 1; s++)
						{
							int const wx = cx + s * stepX[d], wz = cz + s * stepZ[d];

							if (wx < 0 || wz < 0 || wx >= m.cellsX || wz >= m.cellsZ)
							{
								break;
							}

							size_t const wc = (size_t)wz * (size_t)m.cellsX + (size_t)wx;

							if (m.open[wc])
							{
								if ((long long)m.groundY[wc] - (long long)m.groundY[high] >= (long long)kAvPxEdgeDropsFrom)
								{
									lowMap = (int)mi;
									low = wc;
									walked = s - 1;
									lowX = wx;
									lowZ = wz;
								}

								break;
							}

							if (!allNothingUnder[mi][wc])
							{
								break;   // closed for another reason: never looked through
							}
						}
					}

					if (lowMap < 0)
					{
						continue;
					}

					AvPxBuildUpModule const &lm = AvPxBuildUpModules[(size_t)lowMap];
					long long const lower = (long long)lm.groundY[low] - m.groundY[high];

					if (lower <= kAvPxBuildUpStep)
					{
						// within a step: in the same map the flow finds it; across maps it is a link, kept once for the pair
						if (lowMap != (int)mi && lower >= -kAvPxBuildUpStep)
						{
							std::pair<long long, long long> const a((long long)mi << 32 | (long long)high, (long long)lowMap << 32 | (long long)low);
							std::pair<long long, long long> const key = a.first < a.second ? a : std::make_pair(a.second, a.first);

							if (linked.insert(key).second)
							{
								links.push_back({ (int)mi, (int)high, lowMap, (int)low });
							}
						}

						continue;
					}

					if ((int)AvPxBuildUpLips.size() >= kAvPxBuildUpMostLips)
					{
						continue;
					}

					AvPxBuildUpLip lip;
					lip.module = (int)mi;
					lip.lowModule = lowMap;
					lip.highCell = (int)high;
					lip.lowCell = (int)low;
					lip.nx = stepX[d] * 1000;
					lip.nz = stepZ[d] * 1000;
					lip.width = m.cellSize;
					lip.y = m.groundY[high];
					lip.footY = lm.groundY[low];
					lip.walked = walked;
					double const drop = (double)lip.footY - lip.y;
					lip.fallSeconds = (float)std::sqrt(2.0 * drop / kGravity);
					lip.litresPerSecond = 0.0f;
					lip.flow = 0;
					lip.snowClumpLitres = 0.0f;

					// the shared side's middle, where the lip is if nothing stands under it
					lip.x = (int)std::lround(m.originX + (cx + 0.5 + 0.5 * stepX[d]) * m.cellSize);
					lip.z = (int)std::lround(m.originZ + (cz + 0.5 + 0.5 * stepZ[d]) * m.cellSize);
					lip.flush = 0;

					double const below = std::min(200.0, drop / 2.0);
					double const start[3] = { m.originX + (lowX + 0.5) * m.cellSize, lip.y + below, m.originZ + (lowZ + 0.5) * m.cellSize };
					double const way[3] = { (double)-stepX[d], 0.0, (double)-stepZ[d] };
					double nearest = -1.0;
					std::vector<int> const *near2[2] = { &allBuckets[(size_t)lowMap][low], &allBuckets[mi][high] };

					for (std::vector<int> const *list : near2)
					{
						for (int k : *list)
						{
							AlienWaysPolygon const &p = polygons[(size_t)k];

							if (std::fabs(p.up) > 0.5f)
							{
								continue;   // a floor or a ceiling: not a wall
							}

							double const t = LineMeets(p, start, way);

							if (t >= 0.0 && t <= m.cellSize * (double)(walked + 1) && (nearest < 0.0 || t < nearest))
							{
								nearest = t;
							}
						}
					}

					if (nearest >= 0.0)
					{
						lip.flush = 1;
						lip.x = (int)std::lround(start[0] + way[0] * nearest);
						lip.z = (int)std::lround(start[2] + way[2] * nearest);
						flushLips++;
					}

					if (lowMap != (int)mi)
					{
						acrossLips++;
					}

					AvPxBuildUpLips.push_back(lip);
				}
			}
		}
	}

	// THE WALLS UNDER A LIP: an edge whose high side lies at a wall's top (within 15 cm), whose lip is within 1.2 m out from the wall's face (flush with
	// it, or a ledge reaching out over it) and along its width. Snow builds under such a lip (the side snow's band below the wall's top)
	int wallsUnderALip = 0;

	for (AvPxBuildUpWall &w : AvPxBuildUpWalls)
	{
		double const ox = w.outX / 1000.0, oz = w.outZ / 1000.0;
		double alongLow = 0.0, alongHigh = 0.0;

		for (int i = 0; i < w.corners; i++)
		{
			double const along = -oz * w.x[i] + ox * w.z[i];
			alongLow = i == 0 ? along : std::min(alongLow, along);
			alongHigh = i == 0 ? along : std::max(alongHigh, along);
		}

		for (AvPxBuildUpLip const &lip : AvPxBuildUpLips)
		{
			double const out = (lip.x - w.x[0]) * ox + (lip.z - w.z[0]) * oz;
			double const along = -oz * lip.x + ox * lip.z;

			if (std::abs(lip.y - w.topY) <= 150 && out > -300.0 && out < 1200.0 && along >= alongLow - 500.0 && along <= alongHigh + 500.0)
			{
				w.topLip = 1;
				wallsUnderALip++;
				break;
			}
		}
	}

	// THE BALLS ALONG THE SNOW'S EDGE: lip balls on every lip that drops 45 cm or more (four along it, 25 cm apart, each lip its own stretch), then end
	// balls where the 25 cm open mask meets a closed subcell (one at each such side, grouped per cell, up to kAvPxSnowBallsPerStretch a stretch); all
	// capped (kAvPxSnowMostStretches, kAvPxSnowMostBalls), and counted in the log
	{
		AvPxSnowBalls.clear();
		AvPxSnowStretches.clear();
		ballCell.clear();
		ballLip.clear();
		long long stretchesPastCap = 0;
		AvPxBuildUpModule const &mm = AvPxBuildUpModules[0];

		// cut the balls and their own state back to n (a stretch refused past the cap)
		auto trimBalls = [&](size_t n)
		{
			AvPxSnowBalls.resize(n);
			ballCell.resize(n);
			ballLip.resize(n);
			ballFootY.resize(n);
			ballGrow.resize(n);
			ballLeanShare.resize(n);
		};

		// a stretch closed: kept, or past the cap its balls cut back off (counted); the next one starts after it
		auto closeStretch = [&](AvPxSnowStretch &s)
		{
			if (s.count > 0)
			{
				if ((int)AvPxSnowStretches.size() < kAvPxSnowMostStretches)
				{
					AvPxSnowStretches.push_back(s);
				}
				else
				{
					trimBalls((size_t)s.firstBall);
					stretchesPastCap++;
				}
			}

			s = { (int)AvPxSnowBalls.size(), 0, 0, 0, 0, 0, 0, 0 };
		};

		// HOW DENSE (the knob, avpx_snow_balls.h): balls a metre, held to its bounds whatever it was set to; the ends take as many a 25 cm side
		int const perMetre = std::max(kAvPxSnowBallsLeastPerMetre, std::min(kAvPxSnowBallsMostPerMetre, AvPxSnowBallsPerMetre()));
		int const endBallsASide = std::max(1, (int)std::lround((double)perMetre * 0.25));
		long long bigBalls = 0;

		// LIP BALLS, along the real ends of the snowed floors (each floor edge flagged outer, where no other floor lies along it), perMetre a metre
		// (seeded a little this way or that), and only where the floor really drops away: a line dropped 30 cm out from the edge meets ground 45 cm
		// or more below it. Each outer edge is a chain, in order along it, in stretches of up to kAvPxSnowBallsPerStretch balls. Never from the
		// steps between the map's cells (on a slope those are no edge at all)
		ballFootY.clear();
		ballGrow.clear();
		ballLeanShare.clear();
		std::vector<std::vector<int> > const &edgeBuckets = allBuckets[0];
		double const ballLineStart = AvPxRainSkyKnown ? (double)AvPxRainSky : (double)yLow;
		GroundView const makeGround = { &polygons, &edgeBuckets, (double)originX, (double)originZ, (double)cell, cellsX, cellsZ, ballLineStart, (double)yHigh };

		for (size_t fi = 0; fi < AvPxBuildUpFloors.size(); fi++)
		{
			AvPxBuildUpFloor const &f = AvPxBuildUpFloors[fi];
			double mx = 0.0, mz = 0.0;

			for (int i = 0; i < f.corners; i++)
			{
				mx += f.x[i];
				mz += f.z[i];
			}

			mx /= f.corners;
			mz /= f.corners;

			for (int i = 0; i < f.corners; i++)
			{
				if (!f.outer[i])
				{
					continue;
				}

				int const j = (i + 1) % f.corners;
				double const ex = f.x[j] - f.x[i], ez = f.z[j] - f.z[i], length = std::sqrt(ex * ex + ez * ez);

				if (length < 100.0)
				{
					continue;
				}

				// the way out of the floor across this edge: flat, away from its middle
				double ox = ez / length, oz = -ex / length;
				double const midX = 0.5 * (f.x[i] + f.x[j]), midZ = 0.5 * (f.z[i] + f.z[j]);

				if ((midX - mx) * ox + (midZ - mz) * oz < 0.0)
				{
					ox = -ox;
					oz = -oz;
				}

				// perMetre balls a metre (the knob, avpx_snow_balls.h), BIG AND SMALL IN TURN: the even ones big, the odd ones between them small, so the
				// lip bubbles at two scales
				int const count = std::max(1, (int)std::floor(length / 1000.0 * (double)perMetre));
				AvPxSnowStretch s = { (int)AvPxSnowBalls.size(), 0, 0, 0, 0, 0, 0, 0 };

				for (int k = 0; k < count; k++)
				{
					long long const seedA = (long long)std::lround(midX) + 7919LL * k, seedB = (long long)std::lround(midZ) + 104729LL * (long long)fi;
					bool const big = (k % 2) == 0;
					double const t = (k + 0.5 + (Hash01(seedA, seedB) - 0.5) * 0.3) / count;
					double const x = f.x[i] + ex * t, z = f.z[i] + ez * t, y = f.y[i] + (f.y[j] - f.y[i]) * t;

					// the ground 30 cm out: does the floor really drop away here? (DropsAwayIn: the same test the dusty stream's lips are given)
					double foot = 0.0;

					if (!DropsAwayIn(makeGround, x, z, y, ox, oz, &foot))
					{
						// no drop here: the chain breaks (its balls so far are one stretch)
						if (s.count > 0)
						{
							if ((int)AvPxSnowStretches.size() < kAvPxSnowMostStretches)
							{
								AvPxSnowStretches.push_back(s);
							}
							else
							{
								trimBalls((size_t)s.firstBall);
								stretchesPastCap++;
							}
						}

						s = { (int)AvPxSnowBalls.size(), 0, 0, 0, 0, 0, 0, 0 };
						continue;
					}

					// the cell whose snow it grows from: 30 cm in from the edge, on the floor's side
					double const ix = x - ox * 300.0, iz = z - oz * 300.0;
					long long const icx = (long long)std::floor((ix - originX) / (double)cell), icz = (long long)std::floor((iz - originZ) / (double)cell);

					if (icx < 0 || icz < 0 || icx >= cellsX || icz >= cellsZ)
					{
						continue;
					}

					AvPxSnowBall ball = { (float)x, (float)y, (float)z, 0.0f, (float)ox, (float)oz, 0.0f, kAvPxSnowBallLip, (int)AvPxSnowStretches.size() };
					AvPxSnowBalls.push_back(ball);
					ballCell.push_back((size_t)(icz * cellsX + icx));
					ballLip.push_back(-1);
					ballFootY.push_back((float)foot);
					// a big one 0.9 to 1.3 of its size, a small one 0.5 to 0.7 (about 60% of a big one: smaller, the smooth union melts it into its big neighbours and it
					// isn't seen); a small one leans out half as far
					ballGrow.push_back((float)(big ? 0.9 + 0.4 * Hash01(seedA + 11, seedB) : 0.5 + 0.2 * Hash01(seedA + 11, seedB)));
					ballLeanShare.push_back((float)((big ? 1.0 : 0.5) * (0.6 + 0.8 * Hash01(seedA + 23, seedB))));
					bigBalls += big ? 1 : 0;
					s.count++;

					// a full stretch is closed, and the chain goes on in the next
					if (s.count >= kAvPxSnowBallsPerStretch)
					{
						if ((int)AvPxSnowStretches.size() < kAvPxSnowMostStretches)
						{
							AvPxSnowStretches.push_back(s);
						}
						else
						{
							trimBalls((size_t)s.firstBall);
							stretchesPastCap++;
						}

						s = { (int)AvPxSnowBalls.size(), 0, 0, 0, 0, 0, 0, 0 };
					}
				}

				if (s.count > 0)
				{
					if ((int)AvPxSnowStretches.size() < kAvPxSnowMostStretches)
					{
						AvPxSnowStretches.push_back(s);
					}
					else
					{
						trimBalls((size_t)s.firstBall);
						stretchesPastCap++;
					}
				}
			}
		}

		if (mm.fine > 0 && mm.openFine.size() == (size_t)mm.cellsX * mm.cellsZ * mm.fine * mm.fine)
		{
			int const fine = mm.fine, rowLength = mm.cellsX * fine;
			double const sub = (double)mm.cellSize / fine;

			for (int cz = 0; cz < mm.cellsZ; cz++)
			{
				for (int cx = 0; cx < mm.cellsX; cx++)
				{
					size_t const c = (size_t)cz * (size_t)mm.cellsX + (size_t)cx;

					if (!mm.open[c])
					{
						continue;
					}

					AvPxSnowStretch s = { (int)AvPxSnowBalls.size(), 0, 0, 0, 0, 0, 0, 0 };

					for (int j = 0; j < fine; j++)
					{
						for (int i = 0; i < fine; i++)
						{
							int const fx = cx * fine + i, fz = cz * fine + j;

							if (!mm.openFine[(size_t)fz * rowLength + fx])
							{
								continue;
							}

							int const sideX[4] = { 1, -1, 0, 0 }, sideZ[4] = { 0, 0, 1, -1 };

							for (int d = 0; d < 4; d++)
							{
								int const nx = fx + sideX[d], nz = fz + sideZ[d];
								bool const closed = nx < 0 || nz < 0 || nx >= rowLength || nz >= mm.cellsZ * fine || !mm.openFine[(size_t)nz * rowLength + nx];

								if (!closed)
								{
									continue;
								}

								// along the side (a subcell's, 25 cm), as many as the knob gives a metre, big and small in turn; a full stretch is closed and
								// the cell's balls go on in the next (the first edge had one a side, and a cell's past its stretch's 16 were left out)
								for (int q = 0; q < endBallsASide; q++)
								{
									double const along = (q + 0.5) / endBallsASide - 0.5;   // -0.5 to 0.5 of the side, across the way out
									float const x = (float)(mm.originX + (fx + 0.5 + 0.5 * sideX[d] + along * (double)std::abs(sideZ[d])) * sub);
									float const z = (float)(mm.originZ + (fz + 0.5 + 0.5 * sideZ[d] + along * (double)std::abs(sideX[d])) * sub);
									long long const seedA = (long long)std::lround(x), seedB = (long long)std::lround(z);
									bool const big = ((q + fx + fz) % 2) == 0;
									AvPxSnowBall ball = { x, (float)mm.groundY[c], z, 0.0f, (float)sideX[d], (float)sideZ[d], 0.0f, kAvPxSnowBallEnd, (int)AvPxSnowStretches.size() };
									AvPxSnowBalls.push_back(ball);
									ballCell.push_back(c);
									ballLip.push_back(-1);
									ballFootY.push_back(0.0f);
									ballGrow.push_back((float)(big ? 0.8 + 0.4 * Hash01(seedA, seedB) : 0.5 + 0.2 * Hash01(seedA, seedB)));
									ballLeanShare.push_back(1.0f);
									bigBalls += big ? 1 : 0;
									s.count++;

									if (s.count >= kAvPxSnowBallsPerStretch)
									{
										closeStretch(s);
									}
								}
							}
						}
					}

					closeStretch(s);
				}
			}
		}

		// THE FLOATING GUARD: the ground straight under each ball, 10 cm in on its snow's side (a lip ball's snow is behind its way out; an end ball's way
		// "out" points at the closed subcell, so its snow is behind that too). A ball more than kBallMostAboveGround over that ground, or with none under it,
		// hangs in the air and is never grown
		ballFloorY.assign(AvPxSnowBalls.size(), 0.0f);
		ballFloating.assign(AvPxSnowBalls.size(), 0);
		ballMask.assign(AvPxSnowBalls.size(), 2);
		ballsFloating = 0;

		for (size_t b = 0; b < AvPxSnowBalls.size(); b++)
		{
			AvPxSnowBall const &ball = AvPxSnowBalls[b];
			double const px = ball.x - ball.outX * 100.0, pz = ball.z - ball.outZ * 100.0;
			long long const pcx = (long long)std::floor((px - originX) / (double)cell), pcz = (long long)std::floor((pz - originZ) / (double)cell);
			double under = 0.0;
			int16_t face[3];
			bool fromBelow = false;
			long long lidsHere = 0;
			bool const found = pcx >= 0 && pcz >= 0 && pcx < cellsX && pcz < cellsZ
				&& TopFaceAt(polygons, edgeBuckets[(size_t)(pcz * cellsX + pcx)], px, pz, ballLineStart, (double)yHigh, &under, face, &fromBelow, &lidsHere) >= 0;

			ballFloorY[b] = found ? (float)under : 0.0f;
			ballFloating[b] = !found || under - ball.y > kBallMostAboveGround ? 1 : 0;   // y grows down: ground lower than the ball has the larger y
			ballsFloating += ballFloating[b];

			if (mm.fine > 0 && mm.openFine.size() == (size_t)mm.cellsX * mm.cellsZ * mm.fine * mm.fine)
			{
				double const sub = (double)mm.cellSize / mm.fine;
				long long const fx = (long long)std::floor((px - mm.originX) / sub), fz = (long long)std::floor((pz - mm.originZ) / sub);

				if (fx >= 0 && fz >= 0 && fx < (long long)mm.cellsX * mm.fine && fz < (long long)mm.cellsZ * mm.fine)
				{
					ballMask[b] = mm.openFine[(size_t)fz * (size_t)(mm.cellsX * mm.fine) + (size_t)fx] ? 1 : 0;
				}
			}
		}

		long long lipBalls = 0;

		for (AvPxSnowBall const &ball : AvPxSnowBalls)
		{
			lipBalls += ball.kind == kAvPxSnowBallLip ? 1 : 0;
		}

		AvPxSnowBallsVersion = 1;
		// the big ones counted again from what is kept (a stretch past the cap was cut back off): a big one's size is 0.8 or more, a small one's 0.7 at most
		bigBalls = 0;

		for (float const grow : ballGrow)
		{
			bigBalls += grow >= 0.75f ? 1 : 0;
		}

		LogString("AvPx build-up: the snow's edge as balls, " + std::to_string(perMetre) + " a metre (-rendersnowballs; big and small in turn), " + std::to_string(endBallsASide)
			+ " a 25 cm side where the sky closes: " + std::to_string(AvPxSnowBalls.size()) + " balls (" + std::to_string(bigBalls) + " big, "
			+ std::to_string((long long)AvPxSnowBalls.size() - bigBalls) + " small; " + std::to_string(lipBalls) + " on the floors' real ends where the ground drops 45 cm or more, "
			+ std::to_string((long long)AvPxSnowBalls.size() - lipBalls) + " where the sky closes) in " + std::to_string(AvPxSnowStretches.size()) + " stretches of up to "
			+ std::to_string(kAvPxSnowBallsPerStretch) + ", " + std::to_string(stretchesPastCap) + " stretches past the cap of " + std::to_string(kAvPxSnowMostStretches) + ", "
			+ std::to_string(ballsFloating) + " hanging more than "
			+ std::to_string((int)kBallMostAboveGround) + " mm over the ground under them (never grown)");
	}

	falling.assign(AvPxBuildUpLips.size(), std::deque<Falling>());
	LogString("AvPx build-up: " + std::string(AvPxBuildUpLayers == kAvPxBuildUpSnow ? "snow" : (waterMaterial ? "flood (the card's material: water)" : "flood")) + " x" + std::to_string(multiplier) + ", ONE map of "
		+ std::to_string(cellsX) + " x " + std::to_string(cellsZ) + " cells of " + std::to_string(cell) + " units over " + std::to_string(weathered) + " weathered modules, "
		+ std::to_string(totalOpen) + " open cells on " + std::to_string(AvPxBuildUpFloors.size()) + " floors (" + std::to_string(floorsFromBelow) + " one-sided roofs met on their back, " + std::to_string(lidsPassed) + " lines past a module's lid, " + std::to_string(steepCells) + " cells on a steep face (side snow), " + std::to_string(floorsNearOnly) + " near an open cell but hit by none), "
		+ std::to_string(noFloorNothing) + " cells with nothing under the sky, " + std::to_string(leftToAnother) + " on a face in no weathered module, "
		+ std::to_string(AvPxBuildUpLips.size()) + " edges (" + std::to_string(flushLips) + " with a wall under them), "
		+ std::to_string(AvPxBuildUpWalls.size()) + " walls (" + std::to_string(wallsPastCap) + " past the cap, " + std::to_string(wallsByADoor) + " left bare by a doorway (of " + std::to_string(doorBoxes.size()) + " door faces), " + std::to_string(wallsTiny) + " too low to hold a coat, " + std::to_string(wallsUnderALip) + " under a lip), " + std::to_string(driftCells) + " cells drifting against a wall, full depth in " + std::to_string(3600 / multiplier) + " s; made in "
		+ std::to_string(1000.0 * (double)(Platform_Ticks() - makeStarted) / (double)Platform_TicksPerSecond()) + " ms");

	// THE FACES IN THE AIR (THE STACKED FACES, above): how many stood on a wall and were listed, and how many are left with no side snow (their lowest
	// edge more than 50 cm over the open ground in front and on no wall: a fascia, a face over a gap); with the probe the nearest 16 left, within 12 m
	{
		std::vector<std::pair<double, size_t>> left;

		for (size_t s = 0; s < inTheAir.size(); s++)
		{
			double const away = AvPxSnowProbe().set ? std::hypot(inTheAir[s].bx - (double)AvPxSnowProbe().x, inTheAir[s].bz - (double)AvPxSnowProbe().z) : 1e30;

			if (!stacked[s] && away <= 12000.0)
			{
				left.push_back({ away, s });
			}
		}

		size_t const leftCount = (size_t)std::count(stacked.begin(), stacked.end(), (char)0);
		LogString("AvPx build-up: of " + std::to_string(inTheAir.size()) + " steep faces whose lowest edge stands more than 50 cm over the open ground in front, " + std::to_string(wallsStacked) +
		          " stand on a wall and are listed (stacked), " + std::to_string(wallsStackedRefused) + " stand on one but are refused (a tiny step, by a door), " +
		          std::to_string(wallsStackedPastCap) + " stand on one past the walls' cap, " + std::to_string(leftCount) + " are on none and get no side snow (a fascia, a face over a gap); " + std::to_string(inTheAirPastCap) +
		          " more past the cap of " + std::to_string(kMostInTheAir) + " faces in the air, " + std::to_string(topsTooLong) + " top edges too long to look along, " + std::to_string(topsPastCellCap) + " past a cell's cap of 256; " + std::to_string(AvPxBuildUpBareFaces.size()) +
		          " of the faces on none kept bare for the stream's veil (their top edges, no side snow; " + std::to_string(bareFacesPastCap) + " past the cap of " + std::to_string(kAvPxBuildUpMostBareFaces) + ")");
		std::sort(left.begin(), left.end());

		for (size_t k = 0; k < left.size() && k < 16; k++)
		{
			InTheAir const &e = inTheAir[left[k].second];
			LogString("AvPx build-up: a face in the air near the probe, " + std::to_string((int)left[k].first) + " mm from it: its lowest edge's middle (" + std::to_string((int)std::lround(e.bx)) + ", " + std::to_string(e.bottom) + ", " +
			          std::to_string((int)std::lround(e.bz)) + "), its top y " + std::to_string(e.top) + ", the ground in front y " + std::to_string(e.ground) + " (" + std::to_string(e.ground - e.bottom) + " mm under its lowest edge)");
		}
	}

	// THE PROBE'S CELLS (-dev -rendersnowprobe=x,z): the map's own numbers for the cell at the probe and the cells up to 3 from it, once, so a place where the
	// snow reads oddly can be named: a cell that is closed, one with nothing under the sky, one on another ground, a lip's high or low cell
	if (AvPxSnowProbe().set && AvPxBuildUpModules.size() == 1 && snowShare.size() == 1 && snowCap.size() == 1 && allNothingUnder.size() == 1)
	{
		AvPxBuildUpModule const &pm = AvPxBuildUpModules[0];
		size_t const all = (size_t)(pm.cellsX > 0 ? pm.cellsX : 0) * (size_t)(pm.cellsZ > 0 ? pm.cellsZ : 0);

		if (pm.cellSize > 0 && all > 0 && pm.open.size() == all && pm.groundY.size() == all && pm.floor.size() == all && pm.faceX.size() == all && pm.faceY.size() == all &&
		    pm.faceZ.size() == all && snowShare[0].size() == all && snowCap[0].size() == all && allNothingUnder[0].size() == all)
		{
			int const kProbeReach = 3;   // cells each way: 7 x 7 lines at most
			long long const pcx = (long long)std::floor(((double)AvPxSnowProbe().x - (double)pm.originX) / (double)pm.cellSize);
			long long const pcz = (long long)std::floor(((double)AvPxSnowProbe().z - (double)pm.originZ) / (double)pm.cellSize);
			int asHigh[2 * kProbeReach + 1][2 * kProbeReach + 1] = {}, asLow[2 * kProbeReach + 1][2 * kProbeReach + 1] = {};   // how many lips have each cell as their high cell, their low one

			for (AvPxBuildUpLip const &lip : AvPxBuildUpLips)
			{
				for (int end = 0; end < 2; end++)
				{
					int const at = end == 0 ? lip.highCell : lip.lowCell;

					if ((end == 0 ? lip.module : lip.lowModule) != 0 || at < 0 || (size_t)at >= all)
					{
						continue;
					}

					long long const dx = (long long)(at % pm.cellsX) - pcx, dz = (long long)(at / pm.cellsX) - pcz;

					if (dx >= -kProbeReach && dx <= kProbeReach && dz >= -kProbeReach && dz <= kProbeReach)
					{
						asHigh[dz + kProbeReach][dx + kProbeReach] += end == 0 ? 1 : 0;
						asLow[dz + kProbeReach][dx + kProbeReach] += end == 1 ? 1 : 0;
					}
				}
			}

			for (long long dz = -kProbeReach; dz <= kProbeReach; dz++)
			{
				for (long long dx = -kProbeReach; dx <= kProbeReach; dx++)
				{
					long long const cx = pcx + dx, cz = pcz + dz;

					if (cx < 0 || cz < 0 || cx >= pm.cellsX || cz >= pm.cellsZ)
					{
						continue;
					}

					size_t const c = (size_t)cz * (size_t)pm.cellsX + (size_t)cx;

					LogString("AvPx build-up: the probe's cells: cell " + std::to_string(cx) + "," + std::to_string(cz) + " (x from " + std::to_string((long long)pm.originX + cx * pm.cellSize) + ", z from " +
					          std::to_string((long long)pm.originZ + cz * pm.cellSize) + "): " + (pm.open[c] ? "open" : (allNothingUnder[0][c] ? "closed, nothing under the sky" : "closed")) + ", ground y " +
					          std::to_string(pm.groundY[c]) + ", floor " + std::to_string(pm.floor[c]) + ", facing " + std::to_string(pm.faceX[c]) + " " + std::to_string(pm.faceY[c]) + " " +
					          std::to_string(pm.faceZ[c]) + ", share " + std::to_string(snowShare[0][c]) + ", holds " + std::to_string((int)snowCap[0][c]) + " mm; a lip's high cell " +
					          std::to_string(asHigh[dz + kProbeReach][dx + kProbeReach]) + " times, a low cell " + std::to_string(asLow[dz + kProbeReach][dx + kProbeReach]) + " times");
				}
			}
		}
	}

	MakeCardInputs();

	// THE MAP'S SUM, when a developer asked (-dev -renderwatermapsum): the map, the floors and the card's inputs as they are made, before anything steps
	if (AvPxBuildUp_MapSumAsked())
	{
		TellTheMapsSum();
	}

	// THE GROUND LOOKUP KEPT FOR THE LEVEL (above): the make's own lists, moved, with the map's place and the line's ends, so the stream's lips read the
	// same ground as the balls
	if (!allBuckets.empty())
	{
		keptPolygons = std::move(polygons);
		keptBuckets = std::move(allBuckets[0]);
		keptGround = { &keptPolygons, &keptBuckets, (double)originX, (double)originZ, (double)cell, cellsX, cellsZ, AvPxRainSkyKnown ? (double)AvPxRainSky : (double)yLow, (double)yHigh };
	}
}

bool AvPxBuildUp_IsModuleLid(double x, double z, double y, bool up)
{
	return IsModuleLid(x, z, y, up);
}

bool AvPxBuildUp_FloorIsACeilingsBack(int floor)
{
	return floor >= 0 && (size_t)floor < AvPxBuildUpFloors.size() && AvPxModuleLid_BackIsHidden(AvPxBuildUpFloors[(size_t)floor].seenFromBelow != 0, AvPxRainModulesByRecord);
}

bool AvPxBuildUp_TellUnderCoverAtPlayer()
{
	if (!waterMaterial || AvPxBuildUpModules.empty() || !Player || !Player->ObStrategyBlock || !Player->ObStrategyBlock->DynPtr)
	{
		LogString("AvPx under cover: nothing to tell at the player's place: no water on the card, no map, or no player in a level");
		return false;
	}

	VECTORCH const &at = Player->ObStrategyBlock->DynPtr->Position;

	LogString("AvPx under cover: the player stands at " + std::to_string((long long)at.vx) + " " + std::to_string((long long)at.vy) + " " + std::to_string((long long)at.vz) + " (x, y, z; y grows down)");
	return TellUnderCoverAt(AvPxBuildUpModules[0], (double)at.vx, (double)at.vz, "the player");
}

bool AvPxBuildUp_GroundAt(double x, double z, double *groundY)
{
	return GroundAtIn(keptGround, x, z, groundY);
}

bool AvPxBuildUp_FloorSheets(int *sheets, const uint8_t **has, const float **y, const int32_t **sky)
{
	if (!sheets || !has || !y || !sky)
	{
		return false;
	}

	*sheets = 0;
	*has = nullptr;
	*y = nullptr;
	*sky = nullptr;

	// (the same asking as the card's lists: MakeCardInputs. A level whose floors do not fit its map's cells is two sheets for the card and for the drawing)
	if (!waterMaterial || !AvPxCardFloors_Asked() || AvPxBuildUpModules.size() != 1 || !floorsKept.made || !floorsKept.fits)
	{
		return false;
	}

	AvPxBuildUpModule const &m = AvPxBuildUpModules[0];
	size_t const cells = (size_t)(m.cellsX > 0 ? m.cellsX : 0) * (size_t)(m.cellsZ > 0 ? m.cellsZ : 0);
	int const count = floorsKept.floors.sheets;

	if (cells == 0 || count < 1 || count > kAvPxUnderCoverMostSheets || floorsKept.viewHas.size() != cells * (size_t)count || floorsKept.viewY.size() != cells * (size_t)count
		|| floorsKept.viewSky.size() != cells)
	{
		return false;
	}

	*sheets = count;
	*has = floorsKept.viewHas.data();
	*y = floorsKept.viewY.data();
	*sky = floorsKept.viewSky.data();
	return true;
}

bool AvPxBuildUp_FloorNeighbours(const int32_t **next, size_t *count)
{
	if (!next || !count)
	{
		return false;
	}

	*next = nullptr;
	*count = 0;

	int sheets = 0;
	const uint8_t *has = nullptr;
	const float *y = nullptr;
	const int32_t *sky = nullptr;

	// (the same asking as the sheets' own: no table is handed over that the sheets beside it are not)
	if (!AvPxBuildUp_FloorSheets(&sheets, &has, &y, &sky))
	{
		return false;
	}

	AvPxBuildUpModule const &m = AvPxBuildUpModules[0];
	size_t const whole = (size_t)m.cellsX * (size_t)m.cellsZ * (size_t)sheets * (size_t)kAvPxUnderCoverWays;

	if (floorsKept.links.next.size() != whole)
	{
		return false;
	}

	*next = floorsKept.links.next.data();
	*count = whole;
	return true;
}

bool AvPxBuildUpCard_ListsWhole(AvPxBuildUpCard const &card)
{
	size_t const cells = (size_t)(card.cellsX > 0 ? card.cellsX : 0) * (size_t)(card.cellsZ > 0 ? card.cellsZ : 0);

	if (cells < 1 || card.cells.empty() || card.cells.size() > 8u || (!card.next.empty() && card.next.size() != card.cells.size()) || card.lips.size() != cells * 4u
		|| (!card.width.empty() && card.width.size() != card.next.size()))
	{
		return false;
	}

	for (size_t s = 0; s < card.cells.size(); s++)
	{
		if (card.cells[s].size() != cells * 4u || (!card.next.empty() && card.next[s].size() != cells * 4u) || (!card.width.empty() && card.width[s].size() != cells * 4u))
		{
			return false;
		}
	}

	return true;
}

int AvPxBuildUp_WaterSheetAt(double x, double y, double z, double margin)
{
	if (!waterMaterial || AvPxBuildUpModules.size() != 1 || !underCover.made)
	{
		return 0;
	}

	AvPxBuildUpModule const &m = AvPxBuildUpModules[0];
	size_t const cells = (size_t)(m.cellsX > 0 ? m.cellsX : 0) * (size_t)(m.cellsZ > 0 ? m.cellsZ : 0);

	if (cells == 0 || m.cellSize <= 0 || m.open.size() != cells || m.groundY.size() != cells || underCover.has1.size() != cells || IsNaN(x) || IsNaN(z))
	{
		return 0;
	}

	double const inX = std::floor((x - (double)m.originX) / (double)m.cellSize), inZ = std::floor((z - (double)m.originZ) / (double)m.cellSize);

	if (IsNaN(inX) || !(inX >= 0.0) || IsNaN(inZ) || !(inZ >= 0.0) || !(inX < (double)m.cellsX) || !(inZ < (double)m.cellsZ))
	{
		return 0;
	}

	size_t const c = (size_t)inZ * (size_t)m.cellsX + (size_t)inX;

	// A SHEET A FLOOR, when the card was handed the floors (-dev -rendercardfloors): the cell's own stack, whichever sheets its floors lie on
	size_t const sheets = (size_t)(floorsKept.floors.sheets > 0 ? floorsKept.floors.sheets : 0);

	if (AvPxCardFloors_Asked() && floorsKept.made && sheets <= (size_t)kAvPxUnderCoverMostSheets && floorsKept.real.size() == sheets && floorsKept.floors.has.size() == sheets)
	{
		float floorY[kAvPxUnderCoverMostSheets];

		for (size_t s = 0; s < sheets; s++)
		{
			bool const there = floorsKept.floors.has[s].size() == cells && floorsKept.real[s].size() == cells && floorsKept.floors.has[s][c] != 0;

			floorY[s] = there ? floorsKept.real[s][c] : kAvPxUnderCoverNoFloor;
		}

		return AvPxUnderCover_SheetOfPoint(floorY, (int)sheets, y, margin);
	}

	return AvPxUnderCover_SheetOfPlace(m.open[c] != 0, (double)m.groundY[c], underCover.has1[c] != 0, y, margin);
}

bool AvPxBuildUp_DropsAway(double x, double z, double edgeY, double outX, double outZ)
{
	return DropsAwayIn(keptGround, x, z, edgeY, outX, outZ, nullptr);
}

// The step itself; AvPxBuildUp_Step (at the end) times it for the log
static void StepNow(double seconds)
{
	if (AvPxBuildUpLayers == kAvPxBuildUpNone || AvPxBuildUpModules.empty() || IsNaN(seconds) || !(seconds > 0.0))
	{
		return;
	}

	// WATER ON THE CARD IS THE CARD'S ALONE (2026-12-23; one source): the processor steps no flood and no snow for it, and nothing is read back, so nothing here
	// knows a pool's depth. What says the card's water is the colour view (its depth and its speed, by the pixel). The flood WITHOUT the card keeps this step: it is
	// that flood's only field
	bool const flood = (AvPxBuildUpLayers & kAvPxBuildUpFlood) != 0 && !waterMaterial;
	bool const snowing = (AvPxBuildUpLayers & kAvPxBuildUpSnow) != 0 && !waterMaterial;
	owed = std::min(owed + seconds, subStep * mostSubSteps);
	std::vector<double> moved;

	while (owed >= subStep)
	{
		owed -= subStep;
		AvPxBuildUpTime += subStep;
		double const added = rate * subStep;

		for (size_t mi = 0; mi < AvPxBuildUpModules.size(); mi++)
		{
			AvPxBuildUpModule const &m = AvPxBuildUpModules[mi];
			std::vector<double> &water = waterDepth[mi];
			std::vector<double> &snow = snowDepth[mi];
			size_t const cells = water.size();

			// IT FALLS on every open cell
			for (size_t c = 0; c < cells; c++)
			{
				if (!m.open[c])
				{
					continue;
				}

				if (flood)
				{
					water[c] = std::min<double>(water[c] + added, kAvPxWaterFullDepth);
				}

				if (snowing)
				{
					snow[c] = std::min<double>(snow[c] + added * snowShare[mi][c], snowCap[mi][c]);
				}
			}

			// THE SNOW SPREADS: a thicker cell passes a little of its difference to each thinner open neighbour within a step, so the thick spots
			// grow outward and join (worked out first, then moved, as the water's flow)
			if (snowing)
			{
				moved.assign(cells, 0.0);

				for (int cz = 0; cz < m.cellsZ; cz++)
				{
					for (int cx = 0; cx < m.cellsX; cx++)
					{
						size_t const c = (size_t)cz * (size_t)m.cellsX + (size_t)cx;

						if (!m.open[c] || snow[c] <= 0.0)
						{
							continue;
						}

						int const sx[4] = { 1, -1, 0, 0 }, sz[4] = { 0, 0, 1, -1 };

						for (int d = 0; d < 4; d++)
						{
							int const nx = cx + sx[d], nz = cz + sz[d];

							if (nx < 0 || nz < 0 || nx >= m.cellsX || nz >= m.cellsZ)
							{
								continue;
							}

							size_t const o = (size_t)nz * (size_t)m.cellsX + (size_t)nx;

							// by how full each is of what it can hold, so a drift's ramp against a wall is kept as the rest fills
							std::vector<float> const &holds = snowCap[mi];
							double const fuller = snow[c] / holds[c] - snow[o] / holds[o];

							if (m.open[o] && std::abs(m.groundY[o] - m.groundY[c]) <= kAvPxBuildUpStep && fuller > 0.0)
							{
								double const give = kSnowSpread * fuller * std::min(holds[c], holds[o]);
								moved[c] -= give;
								moved[o] += give;
							}
						}
					}
				}

				for (size_t c = 0; c < cells; c++)
				{
					snow[c] = std::min<double>(std::max(0.0, snow[c] + moved[c]), snowCap[mi][c]);
				}
			}

			if (!flood)
			{
				continue;
			}

			// IT RUNS to each open neighbour within a step whose surface is lower (y grows down: a surface is ground less depth). What a cell
			// would give is worked out first and held to what it has, then moved, so the order of the cells doesn't matter
			moved.assign(cells, 0.0);

			for (int cz = 0; cz < m.cellsZ; cz++)
			{
				for (int cx = 0; cx < m.cellsX; cx++)
				{
					size_t const c = (size_t)cz * (size_t)m.cellsX + (size_t)cx;

					if (!m.open[c] || water[c] <= 0.0)
					{
						continue;
					}

					std::vector<float> const &bumps = relief[mi];
					double const surface = m.groundY[c] + bumps[c] - water[c];
					size_t to[4];
					double give[4];
					int n = 0;
					double total = 0.0;
					int const sx[4] = { 1, -1, 0, 0 }, sz[4] = { 0, 0, 1, -1 };

					for (int d = 0; d < 4; d++)
					{
						int const nx = cx + sx[d], nz = cz + sz[d];

						if (nx < 0 || nz < 0 || nx >= m.cellsX || nz >= m.cellsZ)
						{
							continue;
						}

						size_t const o = (size_t)nz * (size_t)m.cellsX + (size_t)nx;

						if (!m.open[o] || std::abs(m.groundY[o] - m.groundY[c]) > kAvPxBuildUpStep)
						{
							continue;
						}

						double const lower = (m.groundY[o] + bumps[o] - water[o]) - surface;

						if (lower > 0.0)
						{
							to[n] = o;
							give[n] = kFloodSpread * lower;
							total += give[n];
							n++;
						}
					}

					double const scale = total > water[c] ? water[c] / total : 1.0;

					for (int k = 0; k < n; k++)
					{
						moved[c] -= give[k] * scale;
						moved[to[k]] += give[k] * scale;
					}
				}
			}

			for (size_t c = 0; c < cells; c++)
			{
				water[c] = std::min<double>(std::max(0.0, water[c] + moved[c]), kAvPxWaterFullDepth);
			}
		}

		// THE SNOW ACROSS THE MAPS' BORDERS, as inside a map
		if (snowing)
		{
			for (Link const &l : links)
			{
				double &sa = snowDepth[(size_t)l.m1][(size_t)l.c1];
				double &sb = snowDepth[(size_t)l.m2][(size_t)l.c2];
				double const give = kSnowSpread * (sa - sb);   // > 0: from a to b
				sa = std::min<double>(std::max(0.0, sa - give), kAvPxSnowFullDepth);
				sb = std::min<double>(std::max(0.0, sb + give), kAvPxSnowFullDepth);
			}
		}

		// ACROSS THE MAPS' BORDERS: each link moves water as two neighbours of one map do, from the higher surface to the lower, held to what the
		// higher cell has (the links are few and short, so one after another is close enough to the flow inside a map)
		if (flood)
		{
			for (Link const &l : links)
			{
				AvPxBuildUpModule const &a = AvPxBuildUpModules[(size_t)l.m1];
				AvPxBuildUpModule const &b = AvPxBuildUpModules[(size_t)l.m2];
				double &wa = waterDepth[(size_t)l.m1][(size_t)l.c1];
				double &wb = waterDepth[(size_t)l.m2][(size_t)l.c2];
				double const lower = (b.groundY[(size_t)l.c2] + relief[(size_t)l.m2][(size_t)l.c2] - wb) - (a.groundY[(size_t)l.c1] + relief[(size_t)l.m1][(size_t)l.c1] - wa);   // > 0: b's surface is lower (y grows down)
				double const move = lower > 0.0 ? std::min(wa, kFloodSpread * lower) : -std::min(wb, -kFloodSpread * lower);
				wa = std::min<double>(std::max(0.0, wa - move), kAvPxWaterFullDepth);
				wb = std::min<double>(std::max(0.0, wb + move), kAvPxWaterFullDepth);
			}
		}

		// OVER THE EDGES: water goes over each lip and lands on the low cell after its fall; snow past kAvPxSnowLipHold falls off as a clump
		for (size_t li = 0; li < AvPxBuildUpLips.size(); li++)
		{
			AvPxBuildUpLip &lip = AvPxBuildUpLips[li];
			AvPxBuildUpModule const &m = AvPxBuildUpModules[(size_t)lip.module];
			double const litresPerUnitDepth = (double)m.cellSize * m.cellSize / 1e6;
			std::vector<double> &water = waterDepth[(size_t)lip.module];
			std::vector<double> &snow = snowDepth[(size_t)lip.module];
			std::vector<double> &lowWater = waterDepth[(size_t)lip.lowModule];   // the low cell's own map: this one, or the next module's
			Falling off = { AvPxBuildUpTime + lip.fallSeconds, 0.0, 0.0 };

			if (flood)
			{
				off.water = water[(size_t)lip.highCell] * kOverLip;
				water[(size_t)lip.highCell] -= off.water;
			}

			if (snowing && snow[(size_t)lip.highCell] > kAvPxSnowLipHold)
			{
				off.snow = snow[(size_t)lip.highCell] - kAvPxSnowLipHold;
				snow[(size_t)lip.highCell] = kAvPxSnowLipHold;
			}

			double const litres = off.water * litresPerUnitDepth / subStep;
			lip.litresPerSecond = (float)(0.8 * lip.litresPerSecond + 0.2 * litres);
			lip.flow = std::min(255, (int)std::lround(lip.litresPerSecond * 4.0));   // 64 litres a second over one lip: a full stream
			lip.snowClumpLitres = (float)(off.snow * litresPerUnitDepth);

			// THE SNOW LANDS IN THIS STEP, after every lip has given its snow (below), not after its fall: a lip draining a roof into a deep fall had
			// over a metre of snow in the air at once, and the card (which lands it in the same step, snow_card_draw.cpp) could never be checked against
			// it. What a person sees fall is the dusty stream (snow_stream.h), drawn from the card's own shed. The water still falls for its time
			if (off.snow > 0.0)
			{
				landings.push_back({ lip.lowModule, lip.lowCell, off.snow });
				off.snow = 0.0;
			}

			if (off.water > 0.0)
			{
				falling[li].push_back(off);
			}

			while (!falling[li].empty() && falling[li].front().arrives <= AvPxBuildUpTime)
			{
				Falling const landed = falling[li].front();
				falling[li].pop_front();
				lowWater[(size_t)lip.lowCell] = std::min<double>(lowWater[(size_t)lip.lowCell] + landed.water, kAvPxWaterFullDepth);
			}
		}

		// the snow that fell off every lip this step lands, each to the most its low cell holds (its own cap: a drift against a wall holds more than the
		// ground's full depth, and a landing on one once cut it back to that full depth). Every high cell was held to its hold first, from the same snow,
		// so the lips' order doesn't matter (the card's two passes do the same)
		for (SnowLanding const &l : landings)
		{
			std::vector<double> &lowSnow = snowDepth[(size_t)l.module];
			lowSnow[(size_t)l.cell] = std::min<double>(lowSnow[(size_t)l.cell] + l.snow, snowCap[(size_t)l.module][(size_t)l.cell]);
		}

		landings.clear();

		// What the readers see: whole units, moved only where a cell changed by kAvPxBuildUpShownStep or more (or reached its cap, or 0), with the
		// rectangle of the cells that moved; a new version only when one did
		for (size_t mi = 0; mi < AvPxBuildUpModules.size(); mi++)
		{
			AvPxBuildUpModule &m = AvPxBuildUpModules[mi];

			double snowSum = 0.0, waterSum = 0.0;
			long long openCells = 0;

			int x0 = m.cellsX, z0 = m.cellsZ, x1 = -1, z1 = -1;

			for (size_t c = 0; c < m.water.size(); c++)
			{
				long const water = std::lround(waterDepth[mi][c]), snow = std::lround(snowDepth[mi][c]);
				bool const waterMoved = std::labs(water - (long)m.water[c]) >= kAvPxBuildUpShownStep || (water != (long)m.water[c] && (water == 0 || water == kAvPxWaterFullDepth));
				bool const snowMoved = std::labs(snow - (long)m.snow[c]) >= kAvPxBuildUpShownStep || (snow != (long)m.snow[c] && (snow == 0 || snow == kAvPxSnowFullDepth));

				if (waterMoved || snowMoved)
				{
					if (waterMoved)
					{
						m.water[c] = (uint16_t)water;
					}

					if (snowMoved)
					{
						m.snow[c] = (uint16_t)snow;
					}

					int const cx = (int)(c % (size_t)m.cellsX), cz = (int)(c / (size_t)m.cellsX);
					x0 = std::min(x0, cx);
					z0 = std::min(z0, cz);
					x1 = std::max(x1, cx);
					z1 = std::max(z1, cz);
				}

				if (m.open[c])
				{
					snowSum += snowDepth[mi][c];
					waterSum += waterDepth[mi][c];
					openCells++;
				}
			}

			if (openCells > 0)
			{
				meanSnow = snowSum / (double)openCells;
				meanWater = waterSum / (double)openCells;
			}

			if (x1 >= 0)
			{
				m.changedX0 = x0;
				m.changedZ0 = z0;
				m.changedX1 = x1;
				m.changedZ1 = z1;
				m.version++;
			}
		}
	}
}

// THE SNOW IN THE AIR (for the card's check, snow_card_draw.cpp): what has fallen off each lip and not landed yet, by the cell it will land on, mm. The
// processor's snow lands after its fall (a few tenths of a second), the card's in the same step, so the check counts this as landed to compare like
// with like. byCell is the one map's size; empty when there isn't one map
void AvPxBuildUp_SnowInTheAir(std::vector<float> *byCell)
{
	byCell->clear();

	if (AvPxBuildUpModules.size() != 1)
	{
		return;
	}

	byCell->assign(AvPxBuildUpModules[0].snow.size(), 0.0f);

	for (size_t li = 0; li < AvPxBuildUpLips.size() && li < falling.size(); li++)
	{
		AvPxBuildUpLip const &lip = AvPxBuildUpLips[li];

		if (lip.lowModule != 0 || lip.lowCell < 0 || (size_t)lip.lowCell >= byCell->size())
		{
			continue;
		}

		for (Falling const &f : falling[li])
		{
			(*byCell)[(size_t)lip.lowCell] += (float)f.snow;
		}
	}
}

// THE SNOW'S GROWTH OVER TIME, MEASURED (asked, 2026-12-22: "what is the timer? seems the snow goes to max in like 30 seconds regardless of what I put
// there?"). The processor's own build-up (the card's matches it: the little map's check) at each whole second of build-up time for the first 60 s,
// then every 10 s up to 300 s: of the open cells, the mean depth, how many are at their cap (within 1 mm), how many under 1 mm, the thinnest; and the
// cell under the player (its depth, cap and share). So the time to full, for any -renderweatherbuildup, is read off the log. A log only
static void TellBuildUpCurve()
{
	static double nextSay = 1.0, lastTime = 0.0;

	if (AvPxBuildUpTime < lastTime)
	{
		nextSay = 1.0;   // a new level: its build-up started again from 0
	}

	lastTime = AvPxBuildUpTime;

	if (!(AvPxBuildUpLayers & kAvPxBuildUpSnow) || waterMaterial || AvPxBuildUpTime + 1e-6 < nextSay || nextSay > 300.0 || snowDepth.size() != AvPxBuildUpModules.size() ||
	    snowCap.size() != AvPxBuildUpModules.size() || snowShare.size() != AvPxBuildUpModules.size())
	{
		return;
	}

	long long open = 0, full = 0, bare = 0;
	double sum = 0.0, thinnest = 1e30;
	double eyeDepth = -1.0, eyeCap = 0.0, eyeShare = 0.0;
	bool const eyeKnown = Player && Player->ObStrategyBlock && Player->ObStrategyBlock->DynPtr;
	double const ex = eyeKnown ? (double)Player->ObStrategyBlock->DynPtr->Position.vx : 0.0, ez = eyeKnown ? (double)Player->ObStrategyBlock->DynPtr->Position.vz : 0.0;

	for (size_t mi = 0; mi < AvPxBuildUpModules.size(); mi++)
	{
		AvPxBuildUpModule const &m = AvPxBuildUpModules[mi];
		std::vector<double> const &snow = snowDepth[mi];
		size_t const cells = snow.size();

		if (m.open.size() != cells || snowCap[mi].size() != cells || snowShare[mi].size() != cells)
		{
			continue;
		}

		for (size_t c = 0; c < cells; c++)
		{
			if (!m.open[c])
			{
				continue;
			}

			open++;
			sum += snow[c];
			full += snow[c] >= (double)snowCap[mi][c] - 1.0 ? 1 : 0;
			bare += snow[c] < 1.0 ? 1 : 0;
			thinnest = std::min(thinnest, snow[c]);
		}

		if (eyeKnown && m.cellSize > 0)
		{
			long const cx = (long)std::floor((ex - (double)m.originX) / (double)m.cellSize), cz = (long)std::floor((ez - (double)m.originZ) / (double)m.cellSize);

			if (cx >= 0 && cz >= 0 && cx < m.cellsX && cz < m.cellsZ)
			{
				size_t const c = (size_t)cz * (size_t)m.cellsX + (size_t)cx;

				if (c < cells)   // (so by the module's making, cells = cellsX * cellsZ; held here too)
				{
					eyeDepth = snow[c];
					eyeCap = snowCap[mi][c];
					eyeShare = snowShare[mi][c];
				}
			}
		}
	}

	if (open > 0)
	{
		LogString("AvPx build-up at " + std::to_string((long)std::lround(AvPxBuildUpTime)) + " s (x" + std::to_string((long)std::lround(rate * 3600.0 / (double)kAvPxSnowFullDepth)) +
		          "): " + std::to_string(open) + " open cells, mean depth " + std::to_string((long)std::lround(sum / (double)open)) + " mm, " +
		          std::to_string(100.0 * (double)full / (double)open).substr(0, 5) + "% at their cap, " + std::to_string(100.0 * (double)bare / (double)open).substr(0, 5) +
		          "% under 1 mm, the thinnest " + std::to_string((long)std::lround(thinnest)) + " mm; under the player " +
		          (eyeDepth >= 0.0 ? std::to_string((long)std::lround(eyeDepth)) + " mm of its cap " + std::to_string((long)std::lround(eyeCap)) + " (share " +
		          std::to_string(eyeShare).substr(0, 4) + ")" : std::string("no cell")));
	}

	nextSay += nextSay < 60.0 ? 1.0 : 10.0;
}

// THE WALL TOP EDGE NEAREST A PLACE (avpx_weather_buildup.h): the cells within reach round it, each one's edges, the nearest in 3D
bool AvPxBuildUp_WallTopNear(double x, double y, double z, double reach, AvPxBuildUpWallTop *found)
{
	WallTopsMapPlace const &place = WallTopsPlace();

	if (!found || IsNaN(reach) || !(reach >= 0.0) || reach > 2000.0 || IsNaN(place.cell) || !(place.cell > 0.0) || !IsRealNumber(x) || !(std::fabs(x) <= 1e9) || !IsRealNumber(y) || !(std::fabs(y) <= 1e9) || !IsRealNumber(z) || !(std::fabs(z) <= 1e9))
	{
		return false;
	}

	long long const cx = (long long)std::floor((x - place.originX) / place.cell), cz = (long long)std::floor((z - place.originZ) / place.cell);
	long long const span = (long long)std::ceil(reach / place.cell);
	double best = reach * reach;
	bool any = false;

	for (long long dz = -span; dz <= span; dz++)
	{
		for (long long dx = -span; dx <= span; dx++)
		{
			auto const bucket = WallTopsInCell().find({ cx + dx, cz + dz });

			if (bucket == WallTopsInCell().end())
			{
				continue;
			}

			for (uint32_t const at : bucket->second)
			{
				if (at >= AvPxBuildUpWallTops.size())
				{
					continue;
				}

				AvPxBuildUpWallTop const &e = AvPxBuildUpWallTops[at];
				double const ex = (double)e.bx - e.ax, ey = (double)e.by - e.ay, ez = (double)e.bz - e.az;
				double const length2 = ex * ex + ey * ey + ez * ez;
				double const t = length2 > 0.0 ? std::max(0.0, std::min(1.0, ((x - e.ax) * ex + (y - e.ay) * ey + (z - e.az) * ez) / length2)) : 0.0;
				double const px = e.ax + t * ex - x, py = e.ay + t * ey - y, pz = e.az + t * ez - z;
				double const d2 = px * px + py * py + pz * pz;

				if (d2 <= best)
				{
					best = d2;
					*found = e;
					any = true;
				}
			}
		}
	}

	return any;
}

// A WALL'S OWN SHAPE, DOWN FROM ITS TOP EDGE (avpx_weather_buildup.h AvPxBuildUp_WallDown). The walk the snow stream's veil has always made (it was the
// veil's own until 2026-12-24), here so the water's falls ask the very same one
namespace
{
	// THE FACE UNDER A TOP EDGE (a listed wall's, or a bare face's: avpx_weather_buildup.h): its unit normal turned to its open side (y grows down: a normal
	// with y over 0 looks down), its lowest y, and its way out, flat and unit; false for a number that names no face, a face of no area or one with no way out
	bool FaceUnderWallTop(AvPxBuildUpWallTop const &e, double *nx, double *ny, double *nz, double *bottom, double *outX, double *outZ)
	{
		int corners = 0, wayX = 0, wayZ = 0;
		int const *cx = nullptr, *cy = nullptr, *cz = nullptr;

		if (e.wall >= 0 && (size_t)e.wall < AvPxBuildUpWalls.size())
		{
			AvPxBuildUpWall const &w = AvPxBuildUpWalls[(size_t)e.wall];
			corners = w.corners; cx = w.x; cy = w.y; cz = w.z; wayX = w.outX; wayZ = w.outZ;
		}
		else if (e.wall < 0 && e.wall >= -kAvPxBuildUpMostBareFaces && (size_t)(-1 - e.wall) < AvPxBuildUpBareFaces.size())
		{
			AvPxBuildUpBareFace const &b = AvPxBuildUpBareFaces[(size_t)(-1 - e.wall)];
			corners = b.corners; cx = b.x; cy = b.y; cz = b.z; wayX = b.outX; wayZ = b.outZ;
		}

		double const flat = sqrt((double)wayX * (double)wayX + (double)wayZ * (double)wayZ);

		if (corners < 3 || corners > kAvPxBuildUpFloorMostCorners || IsNaN(flat) || !(flat >= 500.0))
		{
			return false;
		}

		*outX = (double)wayX / flat;
		*outZ = (double)wayZ / flat;

		double x = 0.0, y = 0.0, z = 0.0;
		*bottom = (double)cy[0];

		for (int i = 0; i < corners; i++)
		{
			int const j = (i + 1) % corners;
			x += ((double)cy[i] - (double)cy[j]) * ((double)cz[i] + (double)cz[j]);
			y += ((double)cz[i] - (double)cz[j]) * ((double)cx[i] + (double)cx[j]);
			z += ((double)cx[i] - (double)cx[j]) * ((double)cy[i] + (double)cy[j]);
			*bottom = std::max(*bottom, (double)cy[i]);
		}

		double const length = sqrt(x * x + y * y + z * z);

		if (IsNaN(length) || !(length > 1.0))
		{
			return false;
		}

		double const side = (x * (double)wayX + z * (double)wayZ) < 0.0 ? -1.0 : 1.0;
		*nx = side * x / length;
		*ny = side * y / length;
		*nz = side * z / length;
		return true;
	}

	// where a place lies along an edge seen from above, 0 at its start to 1 at its end (held there)
	double AlongWallTop(AvPxBuildUpWallTop const &e, double x, double z)
	{
		double const ex = (double)e.bx - (double)e.ax, ez = (double)e.bz - (double)e.az, length2 = ex * ex + ez * ez;
		return length2 > 0.0 ? std::max(0.0, std::min(1.0, ((x - (double)e.ax) * ex + (z - (double)e.az) * ez) / length2)) : 0.0;
	}
}

bool AvPxBuildUp_WallDown(double mx, double my, double mz, double lookX, double lookZ, double topReach, double stackReach, double standOff, double footSlack, AvPxBuildUpWallDown *found)
{
	if (!found)
	{
		return false;
	}

	*found = AvPxBuildUpWallDown();

	AvPxBuildUpWallDown &p = *found;

	if (!IsRealNumber(lookX) || !IsRealNumber(lookZ) || !IsRealNumber(standOff) || !IsRealNumber(footSlack))
	{
		return false;   // (the place and the two reaches are held by AvPxBuildUp_WallTopNear)
	}

	AvPxBuildUpWallTop top = {};
	double *const pieceOut = p.out, *const pieceY = p.y;
	int &faces = p.faces;
	bool &reachedGround = p.reachedGround, &rock = p.rock;
	double &groundY = p.groundY;

	if (AvPxBuildUp_WallTopNear(mx, my, mz, topReach, &top))
	{
		double nx = 0.0, ny = 0.0, nz = 0.0, bottom = 0.0;

		if (FaceUnderWallTop(top, &nx, &ny, &nz, &bottom, &p.outX, &p.outZ))
		{
			p.ax = top.ax; p.ay = top.ay; p.az = top.az;
			p.bx = top.bx; p.by = top.by; p.bz = top.bz;

			// the lip must look the wall's way (not a parapet's inner face), and the wall must not lean out over its own foot
			if (lookX * p.outX + lookZ * p.outZ >= 0.3)
			{
				double const along = AlongWallTop(top, mx, mz);
				double const edgeX = p.ax + along * (p.bx - p.ax), edgeZ = p.az + along * (p.bz - p.az);
				p.middleTopY = p.ay + along * (p.by - p.ay);
				pieceOut[0] = standOff;
				pieceY[0] = p.middleTopY;
				rock = -ny > 0.0175 && -ny <= 0.575;   // 1 to 55 degrees off upright, looking up: the rock's own piece takes these to the ground's coat
				int lastWall = top.wall;

				while (faces < kAvPxWallDownMostFaces && ny <= 0.05 && 1.0 - ny * ny >= 0.05)
				{
					// down the face: for each mm lower, this far further out (the face's own slope, seen along the first wall's way out)
					double const outAMm = (-ny * nx * p.outX - ny * nz * p.outZ) / (1.0 - ny * ny);
					double const here = AlongWallTop(top, edgeX + p.outX * (pieceOut[faces] - standOff), edgeZ + p.outZ * (pieceOut[faces] - standOff));
					groundY = (double)top.groundA + here * ((double)top.groundB - (double)top.groundA);
					double const endY = std::min(bottom, groundY);

					if (IsNaN(endY) || !(endY > pieceY[faces] + 1.0))
					{
						break;
					}

					pieceOut[faces + 1] = pieceOut[faces] + outAMm * (endY - pieceY[faces]);
					pieceY[faces + 1] = endY;
					faces++;

					if (bottom >= groundY - footSlack)
					{
						reachedGround = true;
						break;
					}

					// the face stacked under it, if one's top edge lies at this face's bottom
					AvPxBuildUpWallTop under = {};
					double const wx = edgeX + p.outX * (pieceOut[faces] - standOff), wz = edgeZ + p.outZ * (pieceOut[faces] - standOff);

					double underOutX = 0.0, underOutZ = 0.0;   // (the profile keeps the first face's way out)

					if (!AvPxBuildUp_WallTopNear(wx, pieceY[faces], wz, stackReach, &under) || under.wall == lastWall ||
					    !FaceUnderWallTop(under, &nx, &ny, &nz, &bottom, &underOutX, &underOutZ))
					{
						break;
					}

					lastWall = under.wall;
					top = under;
				}
			}
		}
	}

	return p.faces > 0;
}

// A LISTED ROCK'S FACE NEAR A PLACE (avpx_weather_buildup.h): the cells within reach round it, each one's faces, any within reach in 3D
bool AvPxBuildUp_RockNear(double x, double y, double z, double reach)
{
	WallTopsMapPlace const &place = WallTopsPlace();

	if (IsNaN(reach) || !(reach >= 0.0) || reach > 2000.0 || IsNaN(place.cell) || !(place.cell > 0.0) || !IsRealNumber(x) || !(std::fabs(x) <= 1e9) || !IsRealNumber(y) || !(std::fabs(y) <= 1e9) || !IsRealNumber(z) || !(std::fabs(z) <= 1e9))
	{
		return false;
	}

	long long const cx = (long long)std::floor((x - place.originX) / place.cell), cz = (long long)std::floor((z - place.originZ) / place.cell);
	long long const span = (long long)std::ceil(reach / place.cell);

	for (long long dz = -span; dz <= span; dz++)
	{
		for (long long dx = -span; dx <= span; dx++)
		{
			auto const bucket = RocksInCell().find({ cx + dx, cz + dz });

			if (bucket == RocksInCell().end())
			{
				continue;
			}

			for (uint32_t const at : bucket->second)
			{
				if (at >= AvPxBuildUpRocks.size())
				{
					continue;
				}

				AvPxBuildUpRock const &r = AvPxBuildUpRocks[at];

				if (AvPxRock_FaceDistance2(r.corners, r.x, r.y, r.z, x, y, z) <= reach * reach)
				{
					return true;
				}
			}
		}
	}

	return false;
}

// HOW LONG IT TAKES (2026-12-22: the maps' cost, to choose their size with numbers): the step's time on the processor, each frame, said in the log
// every 300 frames as the average and the worst, with the cells it stepped
bool AvPxCardWater_On()
{
	return waterMaterial;
}

double AvPxCardWater_RainMmPerHour()
{
	// rate is what the card is fed each second (Make: the water's own rain times the multiplier, over 3600), so this is that same number by the hour, to the nearest
	// whole mm: the division and the multiplication back can leave it a hair under, and a look that steps at each doubling must not miss its step for that
	return waterMaterial && waterRainMmPerHour > 0.0 ? (double)(long long)(rate * 3600.0 + 0.5) : 0.0;
}

int AvPxCardMaterial_Now()
{
	return cardMaterialKind;
}

void AvPxBuildUp_Step(double seconds)
{
	static int frames = 0;
	static double totalMs = 0.0, worstMs = 0.0;

	if (AvPxBuildUpLayers == kAvPxBuildUpNone || AvPxBuildUpModules.empty())
	{
		return;
	}

	int64_t const started = Platform_Ticks();
	StepNow(seconds);
	TellBuildUpCurve();
	TrailFrame(seconds);
	WavesFrame(seconds);
	GlintsFrame();
	BallsFrame();

	// the card's steps (AvPxBuildUpCard): counted by the same clock and the same limits as the processor's, and only counted here; the card takes them
	// when it next draws (a frame that draws none, as in a menu, leaves them owed, never more than a frame's most)
	if (AvPxBuildUpCardInputs.made && seconds > 0.0)
	{
		AvPxBuildUpCard &card = AvPxBuildUpCardInputs;
		cardOwed = std::min(cardOwed + seconds, subStep * mostSubSteps);
		int steps = 0;

		while (cardOwed >= subStep)
		{
			cardOwed -= subStep;
			cardTime += subStep;
			steps++;
		}

		card.stepsOwed = std::min(card.mostSteps, card.stepsOwed + steps);
		card.seconds = cardTime;
	}
	double const ms = 1000.0 * (double)(Platform_Ticks() - started) / (double)Platform_TicksPerSecond();
	totalMs += ms;
	worstMs = std::max(worstMs, ms);

	if (++frames >= 300)
	{
		long long cells = 0;

		for (AvPxBuildUpModule const &m : AvPxBuildUpModules)
		{
			cells += (long long)m.cellsX * m.cellsZ;
		}

		LogString("AvPx build-up: the step took " + std::to_string(totalMs / frames) + " ms a frame on average and " + std::to_string(worstMs)
			+ " ms at worst, over " + std::to_string(frames) + " frames, for " + std::to_string(cells) + " cells of " + std::to_string(AvPxBuildUpModules[0].cellSize)
			+ " units");
		frames = 0;
		totalMs = 0.0;
		worstMs = 0.0;
	}
}
