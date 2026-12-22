// See avpx_rain_roofs.h: the roof maps of THE LEVEL THAT'S LOADED, made at its start: the part that reads the game (its raining modules, the level's
// polygons as the alien ways list them) and writes the log. The rule itself, with no game state, is avpx_rain_roofs.cpp, so a unit test can reach it.
// Written 2026-11-29 by Melanikus (Drake) for the AvP port.

#include "3dc.h"
#include "module.h"
#include "logstring.h"

#include "alien_ways_level.h"
#include "alien_ways_map.h"
#include "avpx_data.h"
#include "avpx_rain_doors.h"
#include "avpx_rain_roofs.h"
#include "flood_snow_view.h"   // the build-up's floors, for the ground under a polygon (FloodSnow_Source)
#include "sky_volumes.h"

#include "platform_time.h"   // Platform_Ticks: the log's time

#include <string>

std::vector<AvPxRoofMap> AvPxRainRoofs;
std::vector<FloodSnowCorner> AvPxSkyVolumes;
unsigned AvPxSkyVolumesVersion = 0;

namespace
{
	// The level's polygons and the doors' shut faces as the roof maps list them, kept for the sky volumes (made once the build-up's floors are, a step later)
	std::vector<AlienWaysPolygon> skyPolygons;
	std::vector<AlienWaysPolygon> skyDoorFaces;
	bool skyHaveDoorFaces = false;
}
long long AvPxRainSky = 0;
bool AvPxRainSkyKnown = false;

void AvPxRain_BuildRoofs()
{
	// The last level's doors are dropped first, before any return below can end the build early: a list kept from another level would hold that
	// level's module numbers (avpx_rain_doors.h, AvPxRainDoors_Keep). This level's doors are kept once its polygons are listed
	AvPxRainDoors_Keep({});
	AvPxRainRoofs.clear();
	AvPxRainSkyKnown = false;
	skyPolygons.clear();
	skyDoorFaces.clear();
	skyHaveDoorFaces = false;

	if (AvPxRainModuleCount <= 0)
	{
		return;
	}

	int64_t perSecond, started, ended;
	perSecond = Platform_TicksPerSecond();
	started = Platform_Ticks();

	std::vector<AlienWaysPolygon> polygons;
	std::vector<AlienWaysRange> modules;
	std::vector<AlienWaysLevelDoor> doors;
	AlienWaysLevelCounts counts;
	char const *const why = AlienWaysLevel_List(&polygons, &modules, &doors, &counts);

	ended = Platform_Ticks();
	double const listMs = 1000.0 * (double)(ended - started) / (double)perSecond;

	if (why)
	{
		LogString(std::string("AvPx rain: no roof maps, as the level's polygons can't be listed (") + why + "): each raining module rains in its whole box");
		return;
	}

	// THE DOORS (the owner, 2026-11-30: "it's a morph door and I want it to pass if it's open"; Dietrich's avpx_rain_doors.h): the level's doors kept
	// in the listing's order, so a door's slot is the number its polygons carry; and each door's MOVING faces at their SHUT place (the faces whose
	// corners differ between its open and shut frames), each with its slot, for the roof maps' doorStop / doorSlot. A door past the rain's kMost slots,
	// or with no moving faces (logged by AvPxRainDoors_MovingPolygonsOf), gives none: the rain there is as with every door open
	AvPxRainDoors_Keep(doors);
	std::vector<AlienWaysPolygon> doorFaces;
	int doorsWithFaces = 0;

	for (size_t d = 0; d < doors.size(); d++)
	{
		int const slot = AvPxRainDoors::Slot((long long)d + 1);
		int openShape = 0, shutShape = 0;
		std::vector<bool> moving;

		if (slot == 0 || !AvPxRainDoors_MovingPolygonsOf(doors[d].module, &openShape, &shutShape, &moving))
		{
			continue;
		}

		// the shut shape's polygons, read as the listing reads a module's, only the moving ones: the flags are one per polygon of that same shape
		size_t const before = doorFaces.size();

		AlienWaysLevel_ModuleShapePolygons(doors[d].module, shutShape, &moving, &doorFaces);

		for (size_t p = before; p < doorFaces.size(); p++)
		{
			doorFaces[p].door = slot;
		}

		doorsWithFaces += doorFaces.size() > before ? 1 : 0;
	}

	skyPolygons = polygons;
	skyDoorFaces = doorFaces;
	skyHaveDoorFaces = true;

	int const count = AvPxRainModuleCount < kAvPxRainMostModules ? AvPxRainModuleCount : kAvPxRainMostModules;
	std::vector<std::vector<int> > boxes((size_t)count);
	std::vector<bool> kept;

	// FROM THE SKY (the owner, 2026-11-30: "Fall from the sky height"; Frost's design): the level's sky is its highest module box top (the smallest
	// y: y grows down), every module of the scene but the infinite one; each raining box's lines start there, at most kAvPxRoofMostSky above its own top
	// (AvPxRoofs_Make holds it so). Worked out in 64 bits from the modules' own numbers, and held to AvPx's bound on a place. The scene's list of
	// modules ends at a null, as the level's loader writes it (projload.cpp: sm_marray[mod_pos] = 0) and the game walks it (module.cpp)
	long long sky = 0;
	bool haveSky = false;
	MODULE **const scene = MainSceneArray[0] ? MainSceneArray[0]->sm_marray : 0;

	for (int m = 0; scene && scene[m]; m++)
	{
		MODULE const *const module = scene[m];

		if (module->m_flags & m_flag_infinite)
		{
			continue;
		}

		long long const top = (long long)module->m_world.vy + module->m_miny;

		if (top >= -kAvPxRoofFarthest && top <= kAvPxRoofFarthest && (!haveSky || top < sky))
		{
			sky = top;
			haveSky = true;
		}
	}

	AvPxRainSky = sky;
	AvPxRainSkyKnown = haveSky;

	for (int r = 0; r < count; r++)
	{
		AvPxRainModule const &rain = AvPxRainModules[r];

		boxes[(size_t)r] = { rain.xMin, rain.yMin, rain.zMin, rain.xMax, rain.yMax, rain.zMax, haveSky ? (int)sky : rain.yMin };
	}

	started = Platform_Ticks();
	AvPxRoofs_MakeAll(polygons, boxes, kAvPxRoofCell, kAvPxRoofMostCellsAll, &AvPxRainRoofs, &kept, &doorFaces);
	ended = Platform_Ticks();
	double const makeMs = 1000.0 * (double)(ended - started) / (double)perSecond;

	LogString("AvPx rain: roof maps from " + std::to_string(polygons.size()) + " of the level's polygons (listed in " + std::to_string(listMs) + " ms), "
	          + std::to_string(count) + " made in " + std::to_string(makeMs) + " ms, from the sky at y " + std::to_string(haveSky ? sky : 0LL)
	          + " (the level's highest module top; each module's lines start at most 64 m above its own), invisible faces passed; "
	          + std::to_string(doorFaces.size()) + " moving door faces at their shut place, from " + std::to_string(doorsWithFaces) + " of the level's "
	          + std::to_string(doors.size()) + " doors");

	// One line a module: where its rain lands (AvPxRoofs_Count: "raised" is measured from the module's own floor, the box's bottom)
	for (int r = 0; r < count; r++)
	{
		AvPxRainModule const &rain = AvPxRainModules[r];
		std::string const named = "module #" + std::to_string(rain.index) + " \"" + std::string(rain.module && rain.module->name ? rain.module->name : "") + "\"";
		AvPxRoofMap const &map = AvPxRainRoofs[(size_t)r];

		if (!kept[(size_t)r])
		{
			LogString("AvPx rain: " + named + ": no roof map (its box can't be cut into cells, or every raining module's together would pass "
			          + std::to_string(kAvPxRoofMostCellsAll) + " cells): it rains in its whole box");
			continue;
		}

		AvPxRoofCounts const counts = AvPxRoofs_Count(map, boxes[(size_t)r].data());
		long long doorCells = 0;   // the cells with a door's moving face, shut, above their stop

		for (int const slot : map.doorSlot)
		{
			doorCells += slot != 0 ? 1 : 0;
		}

		LogString("AvPx rain: " + named + ": a roof map of " + std::to_string(map.cellsX) + " x " + std::to_string(map.cellsZ) + " cells of "
		          + std::to_string(map.cell) + " units, " + std::to_string(counts.open) + " open to the rain (" + std::to_string(counts.raised)
		          + " of them land more than 1 m above the module's floor: a roof's top or a ledge, " + std::to_string(counts.above)
		          + " above its box's top: a roof over its column), " + std::to_string(counts.shut)
		          + " under a roof or with under 1 m to fall, " + std::to_string(doorCells) + " under a door's moving face while it is shut");
	}
}

// THE SKY'S SHADOW VOLUMES (sky_volumes.h), from the polygons the roof maps listed and the build-up's floors for the ground under each: one closed prism a polygon, built once.
// Called at the level's start after AvPxBuildUp_Make (the floors exist then), only when the stencil way of covering the snow is asked for. The polygons kept for it are let go
// of when it is done.
void AvPxSkyVolumes_Build()
{
	AvPxSkyVolumes.clear();
	AvPxSkyVolumesVersion++;

	if (skyPolygons.empty())
	{
		LogString("AvPx sky volumes: none made, as the level's polygons were not listed");
		return;
	}

	int64_t const perSecond = Platform_TicksPerSecond();
	int64_t const started = Platform_Ticks();
	FloodSnowSource const *const source = FloodSnow_Source();
	SkyVolumes::GroundUnder ground;
	bool const haveFloors = source && source->floors && source->floorCount > 0 && source->floorCount <= 200000;   // a level with more floors than this keeps the cap alone

	if (haveFloors)
	{
		// the highest floor lying kLeastBelow or more under a polygon's middle (y grows down): the smallest y past the polygon's own, over (x, z) in its outline
		ground = [source](float x, float z, float y, float *groundY)
		{
			bool found = false;
			float best = 0.0f;

			for (int f = 0; f < source->floorCount; f++)
			{
				FloodSnowFloorView const &floor = source->floors[f];

				if (!FloodSnow::FloorFacesUp(floor) || !FloodSnow::PointInFloor(floor, x, z))
				{
					continue;
				}

				float const at = FloodSnow::FloorPlaneY(floor, x, z);

				if (at >= y + SkyVolumes::kLeastBelow && (!found || at < best))
				{
					best = at;
					found = true;
				}
			}

			*groundY = best;
			return found;
		};
	}

	SkyVolumes::Stats stats;

	SkyVolumes::Build(skyPolygons, skyHaveDoorFaces ? &skyDoorFaces : nullptr, ground, &AvPxSkyVolumes, &stats);

	double const ms = 1000.0 * (double)(Platform_Ticks() - started) / (double)perSecond;

	LogString("AvPx sky volumes: " + std::to_string(stats.used) + " prisms of " + std::to_string(stats.seen) + " polygons, " + std::to_string(stats.triangles) + " triangles (" +
	          std::to_string(AvPxSkyVolumes.size()) + " corners, " + std::to_string(AvPxSkyVolumes.size() * sizeof(FloodSnowCorner) / 1024) + " KB), made in " + std::to_string(ms) +
	          " ms; " + std::to_string(stats.reachGround) + " end under the ground found under them, " + std::to_string(stats.reachCap) + " at the " +
	          std::to_string((int)SkyVolumes::kCapDepth) + " mm cap (no ground found" + (haveFloors ? "" : ": the floors are not there or past 200,000") + "); left out: " +
	          std::to_string(stats.invisible) + " not drawn, " + std::to_string(stats.vertical) + " within 10 degrees of vertical, " + std::to_string(stats.badCorners) + " bad corner counts, " +
	          std::to_string(stats.openDoors) + " open doors, " + std::to_string(stats.groundOnly) + " ground with nothing under it, " + std::to_string(stats.degenerate) + " degenerate, " +
	          std::to_string(stats.refusedPolygons) + " past the polygon cap " + std::to_string(SkyVolumes::kMostPolygons) + ", " + std::to_string(stats.refusedTriangles) +
	          " past the triangle cap " + std::to_string(SkyVolumes::kMostTriangles));

	skyPolygons.clear();
	skyPolygons.shrink_to_fit();
	skyDoorFaces.clear();
	skyDoorFaces.shrink_to_fit();
	skyHaveDoorFaces = false;
	AvPxSkyVolumesVersion++;
}
