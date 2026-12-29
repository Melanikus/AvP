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
#include "avpx_weather_buildup.h"   // AvPxBuildUpLips: the lips the dusty stream is made from
#include "flood_snow_view.h"   // the build-up's floors, for the ground under a polygon (FloodSnow_Source)
#include "real_numbers.h"   // IsRealNumber: a number told from a none or an endless one by its bits (the game is built with /fp:fast)
#include "sky_volumes.h"
#include "snow_area.h"
#include "snow_cover.h"   // AvPxSnowWallFoot_Keep: whether the snow keeps its height at a wall's foot
#include "snow_stream.h"  // the dusty stream's lips, made after the cut
#include "snow_tint.h"    // AvPxSnowProbe: the probe's place, for the breaks nearest it
#include "water_corner_places.h"   // THE ONE WATER SURFACE: the places a corner reads, through the table of neighbours
#include "water_floor_sheets.h"   // kAvPxSheetsSameHeight: how near in height two faces are one height to the sheets
#include "water_open_edges.h"   // the mesh's open edges by counting: the list the sorting finder gives, sooner
#include "water_faces.h"   // and its falls: rows of the same mesh hung from its brinks, and the way out of every face
#include "water_tall.h"   // a place's name on the card
#include "card_material.h"   // AvPxCardView_OnlySheet: the one-sheet test word, the one way the later sheets' grounds are drawn beside the one surface
#include "water_cover_area.h"   // WATER UNDER COVER: the cut's pieces shared out between the water's two grounds

#include "platform_time.h"   // Platform_Ticks: the log's time

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <set>
#include <string.h>
#include <string>
#include <unordered_map>

std::vector<AvPxRoofMap> AvPxRainRoofs;
std::vector<FloodSnowCorner> AvPxSkyVolumes;
unsigned AvPxSkyVolumesVersion = 0;

namespace
{
	// The level's polygons and the doors' shut faces as the roof maps list them, kept for the sky volumes (made once the build-up's floors are, a step later)
	// (the level as the sky volumes and the exact cut see it: see the doors' part of AvPxRain_BuildRoofs)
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

	// THE DOORS' OWN MODULES AT THEIR SHUT SHAPE, for the sky volumes and the exact cut (a morph door's whole module is the door in the listing: every one of its polygons carries the
	// door's number, its static floor, walls and roof ring as well as the faces that move, and the listing holds it in whatever shape it stood in at the level's start). The rain
	// above wants only the moving faces (a door's frame is a room like any other). The volumes and the cut want the module as it IS: SHUT, as every door starts, so a hatch that is
	// shut is a floor that takes snow and a roof that shadows what is under it, and its static polygons keep casting. For each door whose shut shape can be read, its polygons in
	// the main list are replaced by that shape's polygons, all of them; of those only the moving faces carry the door's number
	std::vector<AlienWaysPolygon> shutModules;
	std::vector<char> replaced(doors.size() + 2, 0);
	int shutPolygons = 0;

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

		std::vector<AlienWaysPolygon> whole;

		AlienWaysLevel_ModuleShapePolygons(doors[d].module, shutShape, nullptr, &whole);

		for (AlienWaysPolygon &p : whole)
		{
			bool moves = false;

			for (size_t q = before; q < doorFaces.size() && !moves; q++)
			{
				AlienWaysPolygon const &m = doorFaces[q];

				moves = m.corners == p.corners && memcmp(m.x, p.x, sizeof(p.x)) == 0 && memcmp(m.y, p.y, sizeof(p.y)) == 0 && memcmp(m.z, p.z, sizeof(p.z)) == 0;
			}

			p.door = moves ? slot : 0;
		}

		if (!whole.empty())
		{
			replaced[d + 1] = 1;
			shutPolygons += (int)whole.size();
			shutModules.insert(shutModules.end(), whole.begin(), whole.end());
		}
	}

	// the level for the volumes and the cut: the main list less the polygons of every door whose shut shape was read, plus those shut shapes
	skyPolygons.clear();
	skyPolygons.reserve(polygons.size() + shutModules.size());

	int replacedPolygons = 0;

	for (AlienWaysPolygon const &p : polygons)
	{
		if (p.door > 0 && (size_t)p.door < replaced.size() && replaced[(size_t)p.door])
		{
			replacedPolygons++;
			continue;
		}

		skyPolygons.push_back(p);
	}

	skyPolygons.insert(skyPolygons.end(), shutModules.begin(), shutModules.end());
	skyDoorFaces.clear();
	skyHaveDoorFaces = false;   // nothing is left out as an open door any more: the doors are in as they are shut
	LogString("AvPx sky: the level for the volumes and the cut: " + std::to_string(skyPolygons.size()) + " polygons, of the " + std::to_string(polygons.size()) + " listed " +
	          std::to_string(replacedPolygons) + " belonging to doors replaced by those doors' " + std::to_string(shutPolygons) + " polygons at their shut shape (" +
	          std::to_string(doorFaces.size()) + " of them moving faces), from " + std::to_string(doorsWithFaces) + " of the level's " + std::to_string(doors.size()) + " doors");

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
// The level as the sky volumes and the exact cut see it: the main list with every door whose shut shape could be read replaced by that shape (all of its polygons, only the moving faces carrying
// the door's number): the doors SHUT, as every door starts. Whoever lays or reads something on the level's floors (the build-up's floors and sky lines) should read it from here, so it sees a shut hatch
// as the floor and roof it is. Empty until AvPxRain_BuildRoofs has listed the level.
std::vector<AlienWaysPolygon> const &AvPxSkyLevelPolygons()
{
	return skyPolygons;
}

// The level list with one door in another state: every polygon carrying the door's number is taken out and the faces given are put in (their door number set to it). A door number no polygon
// carries just adds the faces. The list itself is not changed.
std::vector<AlienWaysPolygon> AvPxSkyLevelWithDoor(int slot, const std::vector<AlienWaysPolygon> &faces)
{
	std::vector<AlienWaysPolygon> list;

	list.reserve(skyPolygons.size() + faces.size());

	for (AlienWaysPolygon const &p : skyPolygons)
	{
		if (slot <= 0 || p.door != slot)
		{
			list.push_back(p);
		}
	}

	for (AlienWaysPolygon p : faces)
	{
		p.door = slot > 0 ? slot : 0;
		list.push_back(p);
	}

	return list;
}

// A MODULE'S LID COVERS NOTHING. The level's makers put small faces looking down at a flat outdoor module's box top, only to give
// the module its height. The build-up's line from the sky has always gone on past such a lid (AvPxBuildUp_IsModuleLid: its rule, and the one test), so it rains
// and snows on the ground under it. The cut took every drawn face that is not upright as a cover, the lid too, and cut its shadow out of the ground that is DRAWN:
// snow and water that the build-up holds there were not shown. A run counted them on one level: 15 lids among 1155 covers, 170 m2 seen from above, 30 of the 874
// cuts. So the lids are taken out of the cut's covers here, by the build-up's own test, before anything is cut: the two read the sky the same way.
// A REAL roof seen from behind is no lid (it does not lie on a weathered module's box top) and covers as before.
// A LID TAKEN OUT, kept to be said in the log, so a run can stand under one (the largest kLidsSaid of a cut; its middle seen from above, its height there, what it
// covered). The places come from the level's whole-number corners, so they are inside the level's box
struct LidTakenOut
{
	float x, y, z;
	double area;   // mm2, seen from above
};

static size_t const kLidsSaid = 8;

// Gives back how many were taken out; *area gets what they covered seen from above (mm2), *lookDown how many of all the covers look down, and *said (when given)
// the largest kLidsSaid of them, the largest first
static long long TakeOutModuleLids(std::vector<SnowArea::Occluder> *occluders, double *area, long long *lookDown, std::vector<LidTakenOut> *said = nullptr)
{
	size_t kept = 0;
	long long lids = 0;

	*area = 0.0;
	*lookDown = 0;

	for (size_t k = 0; k < occluders->size(); k++)
	{
		SnowArea::Occluder &o = (*occluders)[k];
		float const mx = 0.5f * (o.low[0] + o.high[0]), mz = 0.5f * (o.low[1] + o.high[1]);

		*lookDown += o.up < 0.0f ? 1 : 0;

		if (o.up < 0.0f && AvPxBuildUp_IsModuleLid((double)mx, (double)mz, (double)SnowArea::OccluderY(o, mx, mz), false))
		{
			lids++;
			*area += (double)o.area;

			if (said)
			{
				said->push_back({ mx, SnowArea::OccluderY(o, mx, mz), mz, (double)o.area });
				std::sort(said->begin(), said->end(), [](LidTakenOut const &a, LidTakenOut const &b) { return a.area > b.area; });

				if (said->size() > kLidsSaid)
				{
					said->resize(kLidsSaid);
				}
			}

			continue;
		}

		if (kept != k)
		{
			(*occluders)[kept] = std::move(o);
		}

		kept++;
	}

	occluders->resize(kept);
	return lids;
}

// The cut of some floors against a level list of the caller's (see snow_area.h). Nothing global is changed.
bool AvPxSnowCut_ClipFloors(const std::vector<int> &floors, const std::vector<AlienWaysPolygon> &level, SnowArea::Area *out)
{
	out->pieces.clear();
	out->edges.clear();
	out->start.clear();
	out->cut.clear();

	FloodSnowSource const *const source = FloodSnow_Source();

	if (level.empty() || floors.empty() || !source || !source->snow || !source->floors || source->floorCount < 1)
	{
		return false;
	}

	std::vector<SnowArea::Occluder> occluders;
	SnowArea::Stats stats;

	SnowArea::MakeOccluders(level, nullptr, &occluders, &stats);

	double lidArea = 0.0;
	long long lookDown = 0;

	TakeOutModuleLids(&occluders, &lidArea, &lookDown);   // (a module's lid covers nothing, here as in the whole cut)
	SnowArea::Build(source->floors, source->floorCount, occluders, out, &stats, &floors);

	LogString("AvPx snow cut: " + std::to_string(floors.size()) + " floors cut against a list of " + std::to_string(level.size()) + " polygons (" + std::to_string(occluders.size()) + " over them): " + std::to_string(stats.cutFloors) +
	          " cut, " + std::to_string(stats.pieces) + " pieces, " + std::to_string(stats.coverEdges) + " cover edges, " + std::to_string(stats.noSnowFloors) + " with no snow");
	return true;
}

long long AvPxSkyVolumes_LetGo()
{
	long long const bytes = AvPxLetGoOf(AvPxSkyVolumes);

	AvPxSkyVolumesVersion++;
	return bytes;
}

void AvPxSkyVolumes_Build()
{
	AvPxSkyVolumes_LetGo();

	if (skyPolygons.empty())
	{
		LogString("AvPx sky volumes: none made, as the level's polygons were not listed");
		return;
	}

	int64_t const perSecond = Platform_TicksPerSecond();
	int64_t const started = Platform_Ticks();
	// THE GROUND under a polygon is read from ALL the level's polygons (the highest drawn one facing up, 20 cm or more under its middle), not from the snow's floors: those are only the
	// open cells' floors, and a roof over a closed room has none of them under it, so it would have been taken for ground and left out. A level of more than 20,000 polygons keeps
	// the cap alone (the cost of looking is the square of the list)
	bool const haveGround = skyPolygons.size() <= 20000;
	SkyVolumes::GroundUnder ground;

	if (haveGround)
	{
		ground = SkyVolumes::GroundFromPolygons(skyPolygons);
	}

	SkyVolumes::Stats stats;

	SkyVolumes::Build(skyPolygons, skyHaveDoorFaces ? &skyDoorFaces : nullptr, ground, &AvPxSkyVolumes, &stats);

	double const ms = 1000.0 * (double)(Platform_Ticks() - started) / (double)perSecond;

	LogString("AvPx sky volumes: " + std::to_string(stats.used) + " prisms of " + std::to_string(stats.seen) + " polygons, " + std::to_string(stats.triangles) + " triangles (" +
	          std::to_string(AvPxSkyVolumes.size()) + " corners, " + std::to_string(AvPxSkyVolumes.size() * sizeof(FloodSnowCorner) / 1024) + " KB), made in " + std::to_string(ms) +
	          " ms; " + std::to_string(stats.reachGround) + " end under the ground found under them, " + std::to_string(stats.reachCap) + " at the " +
	          std::to_string((int)SkyVolumes::kCapDepth) + " mm cap (no ground found" + (haveGround ? "" : ": more than 20,000 polygons, so the ground is not looked for") + "); left out: " +
	          std::to_string(stats.invisible) + " not drawn, " + std::to_string(stats.vertical) + " within 10 degrees of vertical, " + std::to_string(stats.badCorners) + " bad corner counts, " +
	          std::to_string(stats.openDoors) + " open doors, " + std::to_string(stats.groundOnly) + " ground with nothing under it, " + std::to_string(stats.degenerate) + " degenerate, " +
	          std::to_string(stats.refusedPolygons) + " past the polygon cap " + std::to_string(SkyVolumes::kMostPolygons) + ", " + std::to_string(stats.refusedTriangles) +
	          " past the triangle cap " + std::to_string(SkyVolumes::kMostTriangles));

	AvPxSkyVolumesVersion++;   // (the polygons stay for the exact cut below; the next level's roof maps let them go)
}

// THE EXACT CUT (snow_area.h): every snowed floor cut by the polygons above it, and the ground's mesh made from those pieces with the cover edges as rims: one indexed mesh for the
// whole level (all the maps' ground one after another), each corner's v the exact distance to the nearest end of the snow, no flag and no map read for where
std::vector<FloodSnowCorner> AvPxSnowCutCorners;
std::vector<uint32_t> AvPxSnowCutIndices;
unsigned AvPxSnowCutVersion = 0;
std::vector<FloodSnow::SnowRimSeg> AvPxSnowCutRims;        // every rim of that ground: the floors' own ends over a drop and the cover edges (segment, the way out, the floor)
std::vector<FloodSnow::SnowRimSeg> AvPxSnowCutCoverEdges;  // only the cover edges
std::vector<FloodSnowCorner> AvPxWaterUnderCorners;        // WATER UNDER COVER (snow_area.h says what these three are)
std::vector<uint32_t> AvPxWaterUnderIndices;
std::vector<AvPxWaterSheetRange> AvPxWaterUnderRanges;   // where each later sheet's indices lie in that list (sheet 0's is none)
std::vector<FloodSnow::SnowWallFoot> AvPxWaterCoverLines;
std::vector<FloodSnowCorner> AvPxWaterSurfaceCorners;       // THE ONE WATER SURFACE (snow_area.h says what these three are)
std::vector<uint32_t> AvPxWaterSurfaceIndices;
std::vector<FloodSnowWaterCorner> AvPxWaterSurfaceRecords;
std::vector<AvPxSnowOutlineSeg> AvPxSnowCutOutline;         // the cut's outline as exact segments on their floors' planes (snow_area.h)
std::vector<FloodSnow::SnowSkirt> AvPxSnowCutSkirts;       // the steps of 12 to 45 cm the ground has a skirt on: the stretch along the high floor's end, the two floors, the drop

bool AvPxSnowCutSize_Set(long millimetres)
{
	return FloodSnow::SetGridCell((float)millimetres);
}

static void TellSnowBreaks();   // below: the breaks in the snow's mesh, counted at load

// THE DUSTY STREAM'S LIPS (snow_stream.h), made from the build-up's lips once the cut's outline exists. For each lip: its stretch (the floor's real end in the lip's high cell, else the lip's
// own, a cell's side), the way out, the foot (the stretch's middle 100 mm out, at the low cell's y) with the foot's hold and its distance to the outline the ground's corners are measured to
// (the same outline as SetOutlineDistances: the floor ends and cover edges, a wall's foot only where the wall is too low to hide the snow kept against it, and not the floor ends a skirt
// joins). A lip that does not hold together is left out and counted: a module or cell outside the maps, no length, a fall of no time, no floor under the foot.
static void MakeStreamLips(FloodSnowSource const *source)
{
	std::vector<AvPxSnowStreamLip> &out = AvPxSnowStreamLips();

	out.clear();

	if (!source || !source->snow || !source->floors || source->floorCount < 1 || !source->modules || source->count < 1 || AvPxBuildUpLips.empty())
	{
		AvPxSnowStreamLipsVersion()++;
		LogString("AvPx snow stream: no lips made (no snow, floors, maps or lips)");
		return;
	}

	// (no stream on a water level: the one water surface draws the water's falls itself, and the stream is the snow's; its lips would hang from a cut's ground
	// that is not built for water)
	if (AvPxCardWater_On())
	{
		AvPxSnowStreamLipsVersion()++;
		LogString("AvPx snow stream: no lips made on a water level (the one water surface draws the water's falls)");
		return;
	}

	const float kFoot = 100.0f;                 // mm: the foot lies this far out from the stretch's middle
	const float kSquare = 1000.0f;              // mm: the squares the outline is listed in
	auto const keyOf = [](int cx, int cz) -> uint64_t { return ((uint64_t)(uint32_t)cx << 32) | (uint64_t)(uint32_t)cz; };

	// the floors' real ends, by floor
	std::map<int, std::vector<const AvPxSnowOutlineSeg *> > endsOfFloor;

	// the skirts' stretches by square, and the outline the foot's v is measured to by square
	std::unordered_map<uint64_t, std::vector<size_t> > skirtsBy;

	for (size_t k = 0; k < AvPxSnowCutSkirts.size(); k++)
	{
		FloodSnow::SnowSkirt const &s = AvPxSnowCutSkirts[k];

		skirtsBy[keyOf((int)floorf(0.5f * (s.ax + s.bx) / kSquare), (int)floorf(0.5f * (s.az + s.bz) / kSquare))].push_back(k);
	}

	auto const skirted = [&](AvPxSnowOutlineSeg const &g) -> bool
	{
		float const mx = 0.5f * (g.ax + g.bx), mz = 0.5f * (g.az + g.bz);

		for (int dz = -1; dz <= 1; dz++)
		{
			for (int dx = -1; dx <= 1; dx++)
			{
				auto const list = skirtsBy.find(keyOf((int)floorf(mx / kSquare) + dx, (int)floorf(mz / kSquare) + dz));

				if (list == skirtsBy.end())
				{
					continue;
				}

				for (size_t const k : list->second)
				{
					FloodSnow::SnowSkirt const &s = AvPxSnowCutSkirts[k];

					if (s.high == g.floor && FloodSnow::DistanceToSegment(mx, mz, s.ax, s.az, s.bx, s.bz) <= 2.0f)
					{
						return true;
					}
				}
			}
		}

		return false;
	};

	std::unordered_map<uint64_t, std::vector<uint32_t> > outlineBy;
	size_t outlineCount = 0;

	for (size_t k = 0; k < AvPxSnowCutOutline.size(); k++)
	{
		AvPxSnowOutlineSeg const &g = AvPxSnowCutOutline[k];

		if (g.kind == kAvPxOutlineFloorEnd)
		{
			endsOfFloor[g.floor].push_back(&g);
		}

		if ((g.kind == kAvPxOutlineWallFoot && AvPxSnowWallFoot_Keep() && g.wallHeight >= FloodSnow::kWallHidesSnowFrom) || (g.kind == kAvPxOutlineFloorEnd && skirted(g)))
		{
			continue;   // not an end of the snow: the mesh has no open edge there
		}

		outlineCount++;

		int const cx0 = (int)floorf((fminf(g.ax, g.bx) - FloodSnow::kOutlineReach) / kSquare), cx1 = (int)floorf((fmaxf(g.ax, g.bx) + FloodSnow::kOutlineReach) / kSquare);
		int const cz0 = (int)floorf((fminf(g.az, g.bz) - FloodSnow::kOutlineReach) / kSquare), cz1 = (int)floorf((fmaxf(g.az, g.bz) + FloodSnow::kOutlineReach) / kSquare);

		for (int cz = cz0; cz <= cz1 && (cz1 - cz0) < 4096; cz++)
		{
			for (int cx = cx0; cx <= cx1 && (cx1 - cx0) < 4096; cx++)
			{
				outlineBy[keyOf(cx, cz)].push_back((uint32_t)k);
			}
		}
	}

	int snapped = 0, own = 0, leftOut = 0, badPlace = 0, badLength = 0, badFall = 0, noFloor = 0, offACeilingsBack = 0, ontoACeilingsBack = 0;
	bool const waterVeils = AvPxCardWater_On();   // the lips hang veils of the card's water (snow's streams off a roof are left as they are)
	int streaming = 0, notStreaming = 0, noEdgeGround = 0, pastFlare = 0;   // the hard angles (dropsAway), and the lips found past closed cells, for the log
	int onARock = 0;   // the hard angles that lie on a boulder (snow_stream.h NO VEIL ON A ROCK), for the log
	int walkFound = 0, walkStartOff = 0, walkNoFall = 0, walkKerb = 0;       // the edge walk (snow_stream.h), for the log: edges found, starts off the high ground, no passing fall, of those with a fall the test refused
	const float kStreamClear = 300.0f;   // mm (ours): how far past the low cell's middle the fall off a flared top lands
	const float kEdgeIn = 20.0f;     // mm: an own stretch's edge height is the high floor's, found this far in from the cell's side

	out.reserve(AvPxBuildUpLips.size());

	for (AvPxBuildUpLip const &lip : AvPxBuildUpLips)
	{
		bool const modulesOk = lip.module >= 0 && lip.module < source->count && lip.lowModule >= 0 && lip.lowModule < source->count;

		if (!modulesOk)
		{
			leftOut++;
			badPlace++;
			continue;
		}

		FloodSnowModuleView const &hm = source->modules[lip.module], &lm = source->modules[lip.lowModule];
		long long const highCells = (long long)(hm.cellsX > 0 ? hm.cellsX : 0) * (hm.cellsZ > 0 ? hm.cellsZ : 0), lowCells = (long long)(lm.cellsX > 0 ? lm.cellsX : 0) * (lm.cellsZ > 0 ? lm.cellsZ : 0);

		if (!hm.floor || !lm.floor || hm.cellSize < 1 || lm.cellSize < 1 || lip.highCell < 0 || lip.highCell >= highCells || lip.lowCell < 0 || lip.lowCell >= lowCells)
		{
			leftOut++;
			badPlace++;
			continue;
		}

		float const length = sqrtf((float)lip.nx * (float)lip.nx + (float)lip.nz * (float)lip.nz);

		if (!(lip.width > 0) || !(length > 0.0f))
		{
			leftOut++;
			badLength++;
			continue;
		}

		if (!IsRealNumber(lip.fallSeconds) || !(lip.fallSeconds > 0.0f))
		{
			leftOut++;
			badFall++;
			continue;
		}

		int const lowFloor = lm.floor[lip.lowCell];

		if (lowFloor < 0 || lowFloor >= source->floorCount)
		{
			leftOut++;
			noFloor++;
			continue;
		}

		float outX = (float)lip.nx / length, outZ = (float)lip.nz / length;
		AvPxSnowStreamLip r = {};

		// the stretch: the floor's real end in the high cell, else the lip's own (the middle of the cell's side, a cell wide across the way out)
		AvPxSnowOutlineSeg end = {};
		int const highFloor = hm.floor[lip.highCell];
		bool found = false, edgeWalked = false;

		// NO VEIL OFF THE BACK OF A CEILING (2026-12-23). In a level that is all indoors the line from above meets a room's one-sided ceiling from behind and takes it for a
		// ground; the water's ground is not laid there (AvPxSnowCut_Make, below), and a sheet of water hung from that floor's edge would fall from nothing
		// through the room. The one question both ask: AvPxBuildUp_FloorIsACeilingsBack
		if (waterVeils && AvPxBuildUp_FloorIsACeilingsBack(highFloor))
		{
			leftOut++;
			offACeilingsBack++;
			continue;
		}

		// NOR ONE THAT LANDS ON THE BACK OF A CEILING: a fall from a real floor (a street's end over the rooms below it) whose foot is the outside of a room. No
		// water is drawn where it lands, and the sheet would hang in the space between the level's parts, where no one stands (measured on a level of that
		// kind: falls of 30 m from a slab's ends to the backs of the ceilings under it). The same question, asked of the floor under the foot
		if (waterVeils && AvPxBuildUp_FloorIsACeilingsBack(lowFloor))
		{
			leftOut++;
			ontoACeilingsBack++;
			continue;
		}

		if (highFloor >= 0 && highFloor < source->floorCount)
		{
			auto const list = endsOfFloor.find(highFloor);

			if (list != endsOfFloor.end())
			{
				float const x0 = (float)hm.originX + (float)(lip.highCell % hm.cellsX) * (float)hm.cellSize, z0 = (float)hm.originZ + (float)(lip.highCell / hm.cellsX) * (float)hm.cellSize;

				found = SnowArea::SnapToFloorEnd(list->second.data(), (int)list->second.size(), x0 - 1.0f, z0 - 1.0f, x0 + (float)hm.cellSize + 1.0f, z0 + (float)hm.cellSize + 1.0f, outX, outZ, (float)lip.x, (float)lip.z, &end);
			}
		}

		if (found)
		{
			r.ax = end.ax;
			r.ay = end.ay;
			r.az = end.az;
			r.bx = end.bx;
			r.by = end.by;
			r.bz = end.bz;
			outX = end.outX;
			outZ = end.outZ;
			snapped++;
		}
		else
		{
			float const half = 0.5f * (float)lip.width;

			r.ax = (float)lip.x - outZ * half;
			r.az = (float)lip.z + outX * half;
			r.bx = (float)lip.x + outZ * half;
			r.bz = (float)lip.z - outX * half;
			r.ay = r.by = (float)lip.y;
			own++;

			// THE EDGE WALK (snow_stream.h): a stretch on the cell's side asks the ground 20 mm in from it, and where the high floor ends inside the cell that
			// point is already on the low ground, so a real drop fails the test. So the edge is looked for from the cell's middle, a step at a time out; found,
			// the stretch is moved out along the way to it and takes its height, and it is a hard angle (the test already passed there). Before the drift, the
			// foot and the rest below, which then read the moved stretch. Not for a lip found past closed cells (it has its own way: lip.walked)
			if (lip.walked == 0)
			{
				double const cell = (double)hm.cellSize;
				double const cellX0 = (double)hm.originX + (double)(lip.highCell % hm.cellsX) * cell, cellZ0 = (double)hm.originZ + (double)(lip.highCell / hm.cellsX) * cell;
				double const startX = cellX0 + 0.5 * cell + kAvPxSnowEdgeStartX, startZ = cellZ0 + 0.5 * cell + kAvPxSnowEdgeStartZ;
				double toSide = 1.0e30;   // how far out along the way to the cell's side

				if (outX > 1.0e-6f || outX < -1.0e-6f)
				{
					toSide = std::min(toSide, ((outX > 0.0f ? cellX0 + cell : cellX0) - startX) / (double)outX);
				}

				if (outZ > 1.0e-6f || outZ < -1.0e-6f)
				{
					toSide = std::min(toSide, ((outZ > 0.0f ? cellZ0 + cell : cellZ0) - startZ) / (double)outZ);
				}

				AvPxSnowEdgeWalk const walk = AvPxSnowStream_WalkToTheEdge(
					startX, startZ, (double)lip.y, (double)outX, (double)outZ, toSide + kAvPxSnowEdgeReachCells * cell,
					[](double x, double z, double *y) { return AvPxBuildUp_GroundAt(x, z, y); },
					[](double x, double z, double y, double ox, double oz) { return AvPxBuildUp_DropsAway(x, z, y, ox, oz); });

				if (walk.startOffGround)
				{
					walkStartOff++;
				}
				else if (walk.found)
				{
					float const shift = (float)((walk.x - (double)lip.x) * (double)outX + (walk.z - (double)lip.z) * (double)outZ);   // along the way out only

					r.ax += outX * shift;
					r.az += outZ * shift;
					r.bx += outX * shift;
					r.bz += outZ * shift;
					r.ay = r.by = (float)walk.y;
					edgeWalked = true;
					walkFound++;
				}
				else
				{
					walkNoFall++;
					walkKerb += walk.refusedFalls > 0 ? 1 : 0;
				}
			}
		}

		r.outX = outX;
		r.outZ = outZ;
		r.footY = (float)lip.footY;
		r.fallSeconds = lip.fallSeconds;
		r.highCell = lip.highCell;
		r.lowCell = lip.lowCell;

		// THE DRIFT (snow_stream.h kAvPxSnowStreamDrift): over an ordinary drop the fall drifts the usual way out. A lip found past closed cells (a top whose
		// sides flare out under it) has its low cell metres out, past the flare: the fall drifts to that cell's middle, where the build-up's sky line found
		// the ground (so outside the sides), and kStreamClear more, so its fall (out as the square root of the way down) stays clear of the sides
		float const midX = 0.5f * (r.ax + r.bx), midZ = 0.5f * (r.az + r.bz);
		float const lowMidX = (float)lm.originX + ((float)(lip.lowCell % lm.cellsX) + 0.5f) * (float)lm.cellSize;
		float const lowMidZ = (float)lm.originZ + ((float)(lip.lowCell / lm.cellsX) + 0.5f) * (float)lm.cellSize;
		float const toLow = (lowMidX - midX) * outX + (lowMidZ - midZ) * outZ;

		r.drift = lip.walked > 0 ? std::max(kAvPxSnowStreamDrift, toLow + kStreamClear) : kAvPxSnowStreamDrift;

		// the foot: the stretch's middle, out a little (past a flare: where the fall lands), at the low cell's y
		float const fx = midX + outX * (lip.walked > 0 ? r.drift : kFoot), fz = midZ + outZ * (lip.walked > 0 ? r.drift : kFoot);

		r.footHold = FloodSnow::PlaceHold(lm, source->floors, source->floorCount, fx, fz, FloodSnow::FloorHold(source->floors[lowFloor]));

		float best = FloodSnow::kRimFar;
		auto const nearSquare = outlineBy.find(keyOf((int)floorf(fx / kSquare), (int)floorf(fz / kSquare)));

		if (nearSquare != outlineBy.end())
		{
			for (uint32_t const k : nearSquare->second)
			{
				AvPxSnowOutlineSeg const &g = AvPxSnowCutOutline[k];
				float const d = FloodSnow::DistanceToSegment(fx, fz, g.ax, g.az, g.bx, g.bz);

				best = d < best ? d : best;
			}
		}

		r.footV = best <= FloodSnow::kOutlineReach ? best : FloodSnow::kRimFar;

		// A HARD ANGLE? (snow_stream.h: only these get a curtain): the edge's own height at the stretch's middle (a snapped end lies on its floor's plane; an own
		// stretch is the cell's side, where the high floor is found kEdgeIn in, never the cell's ground, which on a slope sits half a cell up), then the one
		// test the balls ask (AvPxBuildUp_DropsAway, on the same ground). No ground found at the edge: no curtain, counted. A lip found past closed cells is a
		// hard angle by its own making (it crossed cells with nothing under the sky, at least kAvPxEdgeDropsFrom lower): the 30 cm ask would find nothing beside
		// a flare and say no, and it must keep saying no for the balls
		double edgeY = 0.5 * ((double)r.ay + (double)r.by);
		bool const edgeFound = found || edgeWalked || AvPxBuildUp_GroundAt((double)(midX - outX * kEdgeIn), (double)(midZ - outZ * kEdgeIn), &edgeY);

		r.dropsAway = (lip.walked > 0 || edgeWalked || (edgeFound && AvPxBuildUp_DropsAway((double)midX, (double)midZ, edgeY, (double)outX, (double)outZ))) ? 1 : 0;
		noEdgeGround += (lip.walked > 0 || edgeFound) ? 0 : 1;
		pastFlare += lip.walked > 0 ? 1 : 0;

		// NO VEIL ON A ROCK (snow_stream.h): asked at the edge (the stretch's middle, at the edge's own height) and at the high cell's own ground (its middle, where
		// the build-up took its height: a lip whose high cell lies on the rock's face has its stretch on the cell's side, which can hang well off the face)
		if (r.dropsAway)
		{
			double const highMidX = (double)hm.originX + ((double)(lip.highCell % hm.cellsX) + 0.5) * (double)hm.cellSize;
			double const highMidZ = (double)hm.originZ + ((double)(lip.highCell / hm.cellsX) + 0.5) * (double)hm.cellSize;

			r.onARock = (AvPxBuildUp_RockNear((double)midX, edgeY, (double)midZ, (double)kAvPxSnowStreamRockReach) ||
			             AvPxBuildUp_RockNear(highMidX, (double)lip.y, highMidZ, (double)kAvPxSnowStreamRockReach)) ? 1 : 0;
			onARock += r.onARock;
		}

		out.push_back(r);
		streaming += r.dropsAway ? 1 : 0;
		notStreaming += r.dropsAway ? 0 : 1;
	}

	AvPxSnowStreamLipsVersion()++;
	LogString("AvPx snow stream: " + std::to_string(out.size()) + " lips of " + std::to_string(AvPxBuildUpLips.size()) + " build-up lips (" + std::to_string(snapped) + " on the floor's real end in the high cell, " + std::to_string(own) +
	          " on the lip's own stretch); left out " + std::to_string(leftOut) + " (" + std::to_string(badPlace) + " module or cell outside the maps, " + std::to_string(badLength) + " no length, " + std::to_string(badFall) +
	          " no fall time, " + std::to_string(noFloor) + " no floor under the foot, " + std::to_string(offACeilingsBack) + " off the back of a ceiling, " + std::to_string(ontoACeilingsBack) + " landing on one); the foot's v measured to " + std::to_string(outlineCount) + " outline segments");

	LogString("AvPx snow stream: hard angles (the ground " + std::to_string(kAvPxEdgeLookOut) + " mm out at least " + std::to_string(kAvPxEdgeDropsFrom) + " mm below the edge's own height): " +
	          std::to_string(streaming) + " lips stream, " + std::to_string(notStreaming) + " don't (" + std::to_string(noEdgeGround) + " of them with no ground found at the edge); " + std::to_string(pastFlare) +
	          " of those streaming found past closed cells (off a top whose sides flare out), each drifting out to the cell it lands in; " + std::to_string(onARock) +
	          " of those streaming lie within " + std::to_string((int)kAvPxSnowStreamRockReach) + " mm of a boulder's face: its snow is the rock's sheet, no curtain");

	LogString("AvPx snow stream: the edge walk: " + std::to_string(walkFound) + " lips found their edge inside the cell, " + std::to_string(walkStartOff) + " started off the high ground, " +
	          std::to_string(walkNoFall) + " found no passing fall (" + std::to_string(walkKerb) + " of those met a fall the hard-angle test refused)");
}

void AvPxSnowStream_MakeLips()
{
	MakeStreamLips(FloodSnow_Source());
}

// The cells' two lists, counted for the cut's log (flood_snow_view.h SnowCellFloors): how many floors each list holds, how many the second list adds
// (laid, not listed) and how many of those have another laid floor in the same cell on one plane with them (within the cut's seam height at the cell's
// middle: the cut cuts neither by the other, so both are laid there). A count only: nothing is changed. Each cell compares its floors two by two, so a
// cell with more than kMostCompared floors in either list is not compared at all (Tao 3: a hostile pile of floors over one place would cost the
// square of their number, at every level start, for a log line); *pastCap counts those cells, and the counts above are then the least there are
static int const kMostCompared = 64;

static void CountLaidOnly(FloodSnowModuleView const &m, FloodSnowFloorView const *floors, int floorCount, FloodSnow::SnowCellFloors const &c, size_t *listed,
                          size_t *laid, size_t *only, size_t *onePlane, size_t *pastCap)
{
	if (!FloodSnow::ModuleIsSound(m) || !floors)
	{
		return;
	}

	size_t const cells = (size_t)m.cellsX * (size_t)m.cellsZ;

	*listed += c.list.size();

	if (c.laidStart.size() != cells + 1 || c.start.size() != cells + 1)
	{
		return;
	}

	*laid += c.laid.size();

	for (size_t at = 0; at < cells; at++)
	{
		float const mx = (float)m.originX + ((float)(at % (size_t)m.cellsX) + 0.5f) * (float)m.cellSize;
		float const mz = (float)m.originZ + ((float)(at / (size_t)m.cellsX) + 0.5f) * (float)m.cellSize;

		if (c.laidStart[at + 1] - c.laidStart[at] > kMostCompared || c.start[at + 1] - c.start[at] > kMostCompared)
		{
			(*pastCap)++;
			continue;
		}

		for (int k = c.laidStart[at]; k < c.laidStart[at + 1]; k++)
		{
			int const fi = c.laid[(size_t)k];
			bool listedToo = false;

			for (int j = c.start[at]; j < c.start[at + 1] && !listedToo; j++)
			{
				listedToo = c.list[(size_t)j] == fi;
			}

			if (listedToo || fi < 0 || fi >= floorCount)
			{
				continue;
			}

			(*only)++;
			float const y = FloodSnow::FloorPlaneY(floors[fi], mx, mz);

			for (int j = c.laidStart[at]; j < c.laidStart[at + 1]; j++)
			{
				int const gi = c.laid[(size_t)j];

				if (gi != fi && gi >= 0 && gi < floorCount && fabsf(FloodSnow::FloorPlaneY(floors[gi], mx, mz) - y) <= SnowArea::kSeamHeight)
				{
					(*onePlane)++;
					break;
				}
			}
		}
	}
}

// A MESH'S FINGERPRINT, for the log: FNV-1a over every byte of its corners (all floats, no padding) and then of its indices, so two builds of one ground can be told
// equal or different from the log alone ("the same, to the last hex digit")
static unsigned long long MeshFingerprint(FloodSnow::SnowMesh const &mesh)
{
	unsigned long long h = 0xCBF29CE484222325ULL;
	unsigned char const *const corners = (unsigned char const *)mesh.corners.data();
	unsigned char const *const indices = (unsigned char const *)mesh.indices.data();

	for (size_t b = 0; b < mesh.corners.size() * sizeof(FloodSnowCorner); b++)
	{
		h = (h ^ corners[b]) * 0x100000001B3ULL;
	}

	for (size_t b = 0; b < mesh.indices.size() * sizeof(uint32_t); b++)
	{
		h = (h ^ indices[b]) * 0x100000001B3ULL;
	}

	return h;
}

static std::string MeshFingerprintLine(char const *which, int map, FloodSnow::SnowMesh const &mesh)
{
	char hex[24];

	snprintf(hex, sizeof hex, "%016llx", MeshFingerprint(mesh));
	return std::string("AvPx ground fingerprint: map ") + std::to_string(map) + ", " + which + ": " + std::to_string(mesh.corners.size()) + " corners, " + std::to_string(mesh.indices.size() / 3)
		+ " triangles, fingerprint " + hex;
}

// THE ONE WATER SURFACE. The water's ground was a mesh a sheet (below: the cut's open pieces and its covered pieces shared out between them by
// cells), so wherever a floor went from under the sky in under a roof the drawing changed mesh. Here it is made as ONE mesh:
//   - every floor is laid WHOLE, from its own outline: for water the ground is the floor, whether the sky reaches it or not, so none of the cut's pieces is
//     used and no cover's line lies inside the mesh. A ceiling's back is left out whole, as before (its water feeds the rooms and is not drawn);
//   - a cell lays its floors when the water's field has a PLACE in it on any sheet (the builder's own rule asks for ground under the sky in the cell or
//     beside it, and would lay nothing further in under a roof);
//   - the builder runs ONCE, so one weld and one closing of T-joins cover every line where two floors meet, a step of any height is joined, and the
//     outline pulls nothing down (flood_snow_view.h BuildSnowGround, waterSurface);
//   - beside each corner goes what it reads of the field: the names of its places, found through the table of neighbours (water_corner_places.h);
//   - THE FALLS are rows of this same mesh (water_faces.h). A BRINK is a floor's end that the water's FIELD sends water over: the floor really ends there
//     (no ground at its height goes on outside), and the card's own table of neighbours passes that floor's water, on the side the end looks to, to a place
//     that lies lower. The field decides where water goes, so it decides where a fall hangs: a floor's end at a wall's foot, at the level's end or over
//     ground the field has no way to hangs none. A sheet of rows hangs from the brink's own corners down to the floor at the place the table names, resting
//     on the wall under the brink where one stands (the build-up's walk down a wall: AvPxBuildUp_WallDown, the walk the snow's veil runs down). A fall's
//     row reads the brink's place and that landing's (FloodSnowWaterCorner says how), and every corner carries the way out of the face it is on.
// Made only when the level's floors are (AvPxBuildUp_FloorSheets); else nothing is made here. When it is made it is what is drawn, by its own shaders
// (waterSurface.vsh/.psh; flood_snow_draw.cpp), and the later sheets' grounds are not built beside it unless the one-sheet test word asks for them (AvPxSnowCut_Make).
// (ours, 2026-12-24) A wall's top edge this near a brink's corner is the wall under it. A brink is the floor's own end, and the wall under it shares that
// edge, give or take the level's own slack (a wall's foot is told from 30 mm short of a floor's end to 60 past it: snow_area.h). A named guess until a run
// has shown the log's count of columns that rest on a wall
static double const kWaterBrinkWallReach = 100.0;   // mm

static void MakeWaterSurface(FloodSnowModuleView const &view, const FloodSnowFloorView *floors, int floorCount, std::vector<FloodSnow::SnowWallFoot> const &walls)
{
	int sheets = 0;
	const uint8_t *has = nullptr;
	const float *groundY = nullptr;
	const int32_t *sky = nullptr, *next = nullptr;
	size_t nexts = 0;

	if (!floors || floorCount < 1 || !AvPxBuildUp_FloorSheets(&sheets, &has, &groundY, &sky) || !AvPxBuildUp_FloorNeighbours(&next, &nexts))
	{
		return;   // the level's floors are not made: the grounds a sheet are all there is
	}

	int64_t const started = Platform_Ticks();
	size_t const cells = (size_t)(view.cellsX > 0 ? view.cellsX : 0) * (size_t)(view.cellsZ > 0 ? view.cellsZ : 0);
	AvPxCornerField field;

	field.cellsX = view.cellsX;
	field.cellsZ = view.cellsZ;
	field.sheets = sheets;
	field.originX = (double)view.originX;
	field.originZ = (double)view.originZ;
	field.cellSize = (double)view.cellSize;
	field.has = has;
	field.ground = groundY;
	field.next = next;
	field.places = cells * (size_t)sheets;
	field.nexts = nexts;

	if (!AvPxCorner_FieldIsWhole(field))
	{
		LogString("AvPx water surface: not made: the floors' lists are not this map's");
		return;
	}

	// the cells that have a place on any sheet: those lay their floors
	std::vector<uint8_t> anyPlace(cells, 0);
	size_t placeCells = 0;

	for (size_t cell = 0; cell < cells; cell++)
	{
		for (int sheet = 0; sheet < sheets && !anyPlace[cell]; sheet++)
		{
			anyPlace[cell] = has[(size_t)sheet * cells + cell] ? 1 : 0;
		}

		placeCells += anyPlace[cell];
	}

	FloodSnow::SnowCellFloors inCell;

	FloodSnow::MakeSnowCellFloors(view, floors, floorCount, &inCell, true, anyPlace.data());

	// every floor whole (cut 0: the builder takes its outline), a ceiling's back cut to nothing (cut 1, no pieces)
	FloodSnow::SnowCutArea whole;
	long long backs = 0, twice = 0;

	whole.start.assign((size_t)floorCount + 1, 0);
	whole.cut.assign((size_t)floorCount, 0);
	whole.walls = walls;

	for (size_t f = 0; f < (size_t)floorCount && f < AvPxBuildUpFloors.size(); f++)
	{
		if (AvPxBuildUp_FloorIsACeilingsBack((int)f))
		{
			whole.cut[f] = 1;
			backs++;
		}
	}

	// IDENTICAL FLOORS (the same corners, whatever their order) would carry two sheets of water on one ground: counted, and 0 is right. This finds a floor listed
	// twice and nothing else: floors that overlap only in part are counted by area, below
	{
		std::set<std::vector<std::array<int, 3> > > seen;

		for (int f = 0; f < floorCount; f++)
		{
			FloodSnowFloorView const &floor = floors[f];

			if (whole.cut[(size_t)f] || floor.corners < 3 || floor.corners > kFloodSnowMostCorners)
			{
				continue;
			}

			std::vector<std::array<int, 3> > corners;

			for (int c = 0; c < floor.corners; c++)
			{
				corners.push_back({ floor.x[c], floor.y[c], floor.z[c] });
			}

			std::sort(corners.begin(), corners.end());
			twice += seen.insert(corners).second ? 0 : 1;
		}
	}

	// TWO FLOORS THAT OVERLAP ON ONE PLANE (in part, not only the identical ones above) would carry two sheets of water over the ground they share, one on the
	// other: a darker patch where the water is seen through. Counted where the mesh is made: in every cell that lays two floors or more, at the middles of its
	// sixteen squares of a quarter of a cell (the mesh's own 250 mm), the points that lie on two laid floors within 5 mm of height of each other. 0 is right
	long long overlapPoints = 0, overlapCells = 0, pointsAsked = 0;

	if (inCell.made && inCell.laidStart.size() == cells + 1)
	{
		for (size_t cell = 0; cell < cells; cell++)
		{
			int const from = inCell.laidStart[cell], to = inCell.laidStart[cell + 1];

			if (!anyPlace[cell] || from < 0 || to > (int)inCell.laid.size() || to - from < 2)
			{
				continue;
			}

			float const x0 = (float)view.originX + (float)(cell % (size_t)view.cellsX) * (float)view.cellSize, z0 = (float)view.originZ + (float)(cell / (size_t)view.cellsX) * (float)view.cellSize;
			long long inThisCell = 0;

			for (int p = 0; p < 16; p++)
			{
				float const x = x0 + ((float)(p % 4) + 0.5f) * 0.25f * (float)view.cellSize, z = z0 + ((float)(p / 4) + 0.5f) * 0.25f * (float)view.cellSize;
				float heights[8];
				int on = 0;
				bool two = false;

				for (int k = from; k < to && on < 8; k++)
				{
					int const fi = inCell.laid[(size_t)k];

					if (fi < 0 || fi >= floorCount || whole.cut[(size_t)fi] || !FloodSnow::FloorFacesUp(floors[fi]) || !FloodSnow::PointInFloor(floors[fi], x, z))
					{
						continue;
					}

					float const height = FloodSnow::FloorPlaneY(floors[fi], x, z);

					if (!IsRealNumber(height))
					{
						continue;
					}

					for (int h = 0; h < on; h++)
					{
						two = two || IsRealNumberFrom(height - heights[h], -FloodSnow::kSeamHeight, FloodSnow::kSeamHeight);
					}

					heights[on++] = height;
				}

				pointsAsked++;
				inThisCell += two ? 1 : 0;
			}

			overlapPoints += inThisCell;
			overlapCells += inThisCell > 0 ? 1 : 0;
		}
	}

	FloodSnow::SnowMesh mesh;
	std::vector<FloodSnow::SnowSkirt> risers;   // the steps the builder joined with a face of its own, counted for the log below

	FloodSnow::BuildSnowGround(view, floors, floorCount, inCell, &mesh, nullptr, &whole, nullptr, &risers, true, true);

	if (mesh.corners.empty() || mesh.indices.empty() || mesh.indices.size() % 3 != 0 || mesh.corners.size() > (size_t)AvPxSnowCutMostCorners()
		|| mesh.indices.size() > (size_t)AvPxSnowCutMostIndices())
	{
		LogString("AvPx water surface: not made: " + std::to_string(mesh.corners.size()) + " corners and " + std::to_string(mesh.indices.size()) + " indices (none, or past the ground's caps of "
			+ std::to_string(AvPxSnowCutMostCorners()) + " and " + std::to_string(AvPxSnowCutMostIndices()) + ")");
		return;
	}

	// THE FALLS, hung from the mesh's brinks (the top of this function, and water_faces.h)
	size_t const surfaceCorners = mesh.corners.size();
	size_t surfaceIndices = mesh.indices.size();   // (fewer once the joins the field does not carry are taken out, below)
	float const winding = FloodSnow::GroundWinding(mesh.corners.data(), surfaceCorners, mesh.indices.data(), surfaceIndices);
	std::vector<FloodSnow::SnowOpenEdge> open;   // (found below, once those joins are out: an upper edge left open is asked for a fall like any other)

	// the ground under a place, as the MESH has it: a floor's water lies kLiftOffFloor over the floor, so both heights are the mesh's. Asked of EVERY floor
	// of the level in the place's cell, not only of those the mesh lays: where the mesh stops at the line of a cell the field has no place in, the floor
	// itself goes on, and that is no brink (the field passes no water there, and a fall hung there would fall through a floor). How often the answer came
	// from a floor the mesh does not lay is counted for the log
	std::vector<uint8_t> const everyCell(cells, 1);
	FloodSnow::SnowCellFloors inEveryCell;
	long long groundNotLaid = 0;

	FloodSnow::MakeSnowCellFloors(view, floors, floorCount, &inEveryCell, true, everyCell.data());

	auto const groundUnder = [&](float x, float z, float underY, float *y) -> bool
	{
		float floorY = 0.0f, laidY = 0.0f;

		if (!FloodSnow::HighestGroundUnder(view, floors, floorCount, inEveryCell, x, z, underY + FloodSnow::kLiftOffFloor, &floorY))
		{
			return false;
		}

		groundNotLaid += (FloodSnow::HighestGroundUnder(view, floors, floorCount, inCell, x, z, underY + FloodSnow::kLiftOffFloor, &laidY) && laidY == floorY) ? 0 : 1;
		*y = floorY - FloodSnow::kLiftOffFloor;
		return true;
	};
	// WHERE THE FIELD SENDS THE WATER THAT GOES OVER AN EDGE: asked of THE CARD'S OWN TABLE, the very numbers the card's step runs on (AvPxBuildUpCard next:
	// a list a sheet, four a cell: a partner's place, under nothing for none, and a fall of its own written -(the low place + 2): water_under_cover.h). AS
	// THE CARD WILL RUN IT: the card makes a fall of its own NONE when its foot has no room for one more landing (AvPxUnderCover_Landings: a fourth onto one
	// place), so that no place sends what no place adds; the same is done here to a copy first, or such a fall would hang with nothing ever sent over it.
	// A number that is no place of these lists, or names a cell with no floor there, is no way
	std::vector<std::vector<float> > table = AvPxBuildUpCardInputs.next, tablesLandings;
	long long landingsMade = 0, fallsWithNoLanding = 0;

	if (!AvPxUnderCover_Landings(view.cellsX, view.cellsZ, &table, &tablesLandings, &landingsMade, &fallsWithNoLanding))
	{
		table.clear();   // (lists that are not the map's: no way is told, and no fall hangs)
	}

	auto const slotOf = [&](int32_t place, int side, int32_t *to) -> bool
	{
		size_t const sheet = (size_t)place / cells, cell = (size_t)place % cells, at = cell * 4u + (size_t)side;

		if (place < 0 || side < 0 || side > 3 || sheet >= table.size() || at >= table[sheet].size())
		{
			return false;
		}

		float const said = table[sheet][at];

		if (!IsRealNumberFrom(said, -1.0e8f, 1.0e8f))
		{
			return false;
		}

		long long const named = said >= -0.5f ? (long long)(said + 0.5f) : (said <= -1.5f ? (long long)(-said + 0.5f) - 2 : -1);

		if (named < 0 || (size_t)named >= field.places || !has[(size_t)named])
		{
			return false;
		}

		*to = (int32_t)named;
		return true;
	};

	// THE RISERS THE FIELD CARRIES (water_faces.h AvPxRiser_KeepTheCarried says why). The builder joined every two floors' edges that lie on one another
	// seen from above, whatever the drop: also a roof's edge over the street's at the foot of its wall, and such a face showed the street's water climbing the
	// wall. A join is kept only where the field passes water between its two edges' places; the rest are taken out here, BEFORE the open edges are found,
	// so an upper edge left open is asked for a fall like any other
	AvPxRiserStats riserStats;
	std::vector<std::pair<uint32_t, uint32_t> > riserUpperEdges, riserLowerEdges;   // the two edges of each join taken out: the upper floor's end, and the foot of the wall it stood on
	double riserMs = 0.0;
	{
		int64_t const riserStarted = Platform_Ticks();

		// THE PLACE OF A FLOOR'S EDGE, the one lookup: today the place the field has within a metre of the floor's height where it is asked
		// (AvPxCorner_Places, as every corner of the surface is given its place). The day the field gives each floor its own place, this changes and
		// nothing else of the rule does
		auto const placeOfEdge = [&](double x, double z, double y, uint32_t corner) -> int32_t
		{
			if ((size_t)corner >= mesh.corners.size())
			{
				return kAvPxCornerNoPlace;
			}

			FloodSnowCorner const &of = mesh.corners[corner];
			AvPxCornerPlaces own = {};

			return AvPxCorner_Places(field, x, z, y + (double)FloodSnow::kLiftOffFloor, (double)of.downX / 1000.0, (double)of.downZ / 1000.0, &own) ? own.place[0] : kAvPxCornerNoPlace;
		};
		// how the card's own table passes water between two places, either way, on any side. LEVEL GROUND OR A FALL IS THE FIELD'S OWN LINE: the most two
		// grounds may differ for the step to pass water between them (the card's stepUp, AvPxBuildUpCardInputs: past it the water falls)
		auto const passes = [&](int32_t a, int32_t b) -> int
		{
			for (int side = 0; side < 4; side++)
			{
				int32_t to = -1;

				if ((slotOf(a, side, &to) && to == b) || (slotOf(b, side, &to) && to == a))
				{
					return fabs((double)groundY[(size_t)a] - (double)groundY[(size_t)b]) <= (double)AvPxBuildUpCardInputs.stepUp ? (int)kAvPxRiserWayLevel : (int)kAvPxRiserWayFall;
				}
			}

			return (int)kAvPxRiserWayNone;
		};

		AvPxRiser_KeepTheCarried(mesh.corners, &mesh.indices, (double)AvPxBuildUpCardInputs.stepUp, placeOfEdge, passes, &riserStats, &riserUpperEdges, &riserLowerEdges);
		riserMs = (double)(Platform_Ticks() - riserStarted) * 1000.0 / (double)Platform_TicksPerSecond();
	}

	surfaceIndices = mesh.indices.size();

	// THE MESH'S OPEN EDGES, by counting (water_open_edges.h: the very list the sorting finder gives, in its order, at a sixth of its time on a level of a
	// million triangles). Where the counted finder gives no answer (a list it will not size a table by) the sort finds them, and the log says so
	if (!AvPxSurface_OpenEdges(mesh.indices.data(), mesh.indices.size(), mesh.corners.size(), &open))
	{
		FloodSnow::FindOpenEdges(mesh, &open);
		LogString("AvPx water surface: the open edges were found by sorting: the counted finder gave no answer for this mesh (" + std::to_string(mesh.indices.size()) + " indices, "
			+ std::to_string(mesh.corners.size()) + " corners)");
	}

	// The edge's own place is the place of its floor a little way IN from its middle (a corner on the edge may stand on a line between cells; the floor
	// inside it does not). Which of that place's sides is the way down, and to which place, is water_faces.h's AvPxFaces_WayDown, asked of the card's table
	long long edgesWithNoPlace = 0;
	auto const tableSends = [&](uint32_t ia, uint32_t ib, float edgeOutX, float edgeOutZ, float edgeY, AvPxFacesLanding *landing) -> bool
	{
		if ((size_t)ia >= surfaceCorners || (size_t)ib >= surfaceCorners)
		{
			return false;
		}

		FloodSnowCorner const &a = mesh.corners[ia], &b = mesh.corners[ib];
		double const slopeX = 0.5 * ((double)a.downX + (double)b.downX) / 1000.0, slopeZ = 0.5 * ((double)a.downZ + (double)b.downZ) / 1000.0;
		double const inX = 0.5 * ((double)a.x + (double)b.x) - (double)edgeOutX * (double)kAvPxFacesProbe, inZ = 0.5 * ((double)a.z + (double)b.z) - (double)edgeOutZ * (double)kAvPxFacesProbe;
		double const edgeFloor = (double)edgeY + (double)FloodSnow::kLiftOffFloor;
		double const floorIn = edgeFloor - (slopeX * (double)edgeOutX + slopeZ * (double)edgeOutZ) * (double)kAvPxFacesProbe;
		AvPxCornerPlaces own = {};

		if (!AvPxCorner_Places(field, inX, inZ, floorIn, slopeX, slopeZ, &own) || own.place[0] < 0)
		{
			edgesWithNoPlace++;
			return false;
		}

		if (!AvPxFaces_WayDown(own.place[0], edgeOutX, edgeOutZ, (float)edgeFloor, slotOf, [&](int32_t place) { return groundY[(size_t)place]; }, landing))
		{
			return false;
		}

		landing->groundY -= FloodSnow::kLiftOffFloor;   // (the mesh's heights: its water lies that much over each floor)
		return true;
	};

	// (for the log: whether the ground a fall lands on is a ceiling's back, whose water the mesh does not draw: the sheet's foot then ends on a bare floor)
	auto const landsOnACeilingsBack = [&](AvPxFallCorner const &f) -> bool
	{
		float floorY = 0.0f;
		int which = -1;

		return FloodSnow::HighestGroundUnder(view, floors, floorCount, inEveryCell, f.landX, f.landZ, f.landY + FloodSnow::kLiftOffFloor - 1.0f, &floorY, &which) && which >= 0 &&
			AvPxBuildUp_FloorIsACeilingsBack(which);
	};

	// the wall under a brink's corner: the build-up's walk down the wall whose top edge lies at the corner and looks the corner's way, its pieces turned
	// from the wall's own way out to the corner's (water_faces.h AvPxFaces_WallAlongWay says how). With no stand-off: a face of the water is kept off its
	// wall by the depth it is drawn at, never by a distance
	static_assert(kAvPxFacesMostWallPieces == kAvPxWallDownMostFaces, "a fall rests on as many pieces of a wall as the build-up walks");

	auto const wallUnder = [&](float x, float y, float z, float wayX, float wayZ, AvPxFacesWall *wall) -> bool
	{
		AvPxBuildUpWallDown down;

		return AvPxBuildUp_WallDown((double)x, (double)y + (double)FloodSnow::kLiftOffFloor, (double)z, (double)wayX, (double)wayZ, kWaterBrinkWallReach, kAvPxWallDownStackReach, 0.0,
		                            kAvPxWallDownFootSlack, &down)
			&& AvPxFaces_WallAlongWay(down.faces, down.out, down.y, down.ax, down.az, down.outX, down.outZ, (double)x, (double)z, (double)wayX, (double)wayZ, wall);
	};

	std::vector<AvPxFallCorner> falls;
	AvPxFacesStats faces;

	std::vector<AvPxFacesNoBrink> noBrinks;

	// THE FOOT OF A WALL IS NO FLOOR'S END. The lower edge of a join taken out lies at the foot of the wall the join stood on; with the join gone it is an open
	// edge of the lower floor, and asked like any other it could hang a fall there wherever that floor's place has a way down on that side (into a floor under
	// the wall). Those edges are kept from the falls. How many of them the table would have sent down is counted for the log, with the first places
	long long riserFeet = 0, riserFeetTableSendsDown = 0;
	std::string riserFeetFirst;
	{
		auto const keyOf = [](uint32_t a, uint32_t b) -> uint64_t { return a < b ? ((uint64_t)a << 32) | (uint64_t)b : ((uint64_t)b << 32) | (uint64_t)a; };
		std::set<uint64_t> feet;

		for (auto const &edge : riserLowerEdges)
		{
			feet.insert(keyOf(edge.first, edge.second));
		}

		if (!feet.empty())
		{
			std::vector<FloodSnow::SnowOpenEdge> asked;
			long long const noPlaceBefore = edgesWithNoPlace;

			asked.reserve(open.size());

			for (FloodSnow::SnowOpenEdge const &edge : open)
			{
				if (!feet.count(keyOf(edge.a, edge.b)) || (size_t)edge.a >= surfaceCorners || (size_t)edge.b >= surfaceCorners || edge.triangle + 2 >= mesh.indices.size())
				{
					asked.push_back(edge);
					continue;
				}

				riserFeet++;

				// (for the count alone: the way out of this edge is away from its own triangle's third corner)
				FloodSnowCorner const &a = mesh.corners[edge.a], &b = mesh.corners[edge.b];
				uint32_t third = edge.a;

				for (size_t k = 0; k < 3; k++)
				{
					uint32_t const id = mesh.indices[edge.triangle + k];

					third = (id != edge.a && id != edge.b) ? id : third;
				}

				double const alongX = (double)b.x - (double)a.x, alongZ = (double)b.z - (double)a.z, along = sqrt(alongX * alongX + alongZ * alongZ);

				if ((size_t)third >= surfaceCorners || third == edge.a || !(along > 1.0e-6))
				{
					continue;
				}

				double outX = -alongZ / along, outZ = alongX / along;
				double const middleX = 0.5 * ((double)a.x + (double)b.x), middleZ = 0.5 * ((double)a.z + (double)b.z);

				if (outX * ((double)mesh.corners[third].x - middleX) + outZ * ((double)mesh.corners[third].z - middleZ) > 0.0)
				{
					outX = -outX;
					outZ = -outZ;
				}

				AvPxFacesLanding landing;

				if (tableSends(edge.a, edge.b, (float)outX, (float)outZ, 0.5f * (a.y + b.y), &landing))
				{
					if (riserFeetTableSendsDown < 4)
					{
						riserFeetFirst += std::string(riserFeetTableSendsDown ? "; " : "") + "(" + std::to_string((long long)middleX) + ", " + std::to_string((long long)(0.5f * (a.y + b.y))) + ", " + std::to_string((long long)middleZ) + ")";
					}

					riserFeetTableSendsDown++;
				}
			}

			edgesWithNoPlace = noPlaceBefore;   // (the count above asked the table of edges the falls are not asked of: they are not the falls' edges with no place)
			open.swap(asked);
		}
	}

	AvPxFaces_AddFalls(&mesh.corners, &mesh.indices, open, groundUnder, tableSends, wallUnder, (size_t)AvPxSnowCutMostCorners(), (size_t)AvPxSnowCutMostIndices(), &falls, &faces, &noBrinks);

	// (for the log: of the upper edges the taking-out opened, how many became brinks: a fall hangs from them now)
	long long riserUpperBrinks = 0;
	{
		std::vector<uint8_t> isBrink(surfaceCorners, 0);

		for (AvPxFallCorner const &f : falls)
		{
			if ((size_t)f.brink < surfaceCorners)
			{
				isBrink[f.brink] = 1;
			}
		}

		for (auto const &edge : riserUpperEdges)
		{
			riserUpperBrinks += ((size_t)edge.first < surfaceCorners && (size_t)edge.second < surfaceCorners && isBrink[edge.first] && isBrink[edge.second]) ? 1 : 0;
		}
	}

	// THE OPEN EDGES WITH GROUND AT THEIR OWN HEIGHT OR OVER IT OUTSIDE, sorted for the log into the three things they can be:
	//   - a WALL stands on the edge (it lies along a listed wall's foot, the snow's own test: FloodSnow::WallFeetBySquare, any height): two floors at one
	//     height on the two sides of a wall. The water does not meet there, so nothing is open;
	//   - the mesh STOPS there, at the line of a cell it lays nothing in (the ground outside is a floor the mesh does not lay): the mesh's end, not a join;
	//   - the rest: OPEN EDGES INSIDE THE WATER, which a mesh that closed every join would not have (0 is right: with no outline pulling the water down each
	//     is a hairline at best). Of these: how long in all, how many shorter than 5 mm and than 250 mm, and the first eight places
	// AND THE EDGES WHERE THE FLOOR ENDS AND THE FIELD SENDS NOTHING OVER, into two: those along a listed wall's foot (the wall is why), and the rest: a floor's
	// end with no wall on it and no way of the table over it: the level's own end, a parapet's far side, or a drop the table does not hold (yet). That last
	// number is the one to watch as the table takes every drop in
	FloodSnow::WallFeetBySquare feet;
	double goesOnMm = 0.0, goesOnAlongWallsMm = 0.0, notSentOffWallsMm = 0.0;
	long long goesOnAll = 0, goesOnInside = 0, goesOnUnder5 = 0, goesOnUnder250 = 0, goesOnAtTheMeshsEnd = 0, goesOnAlongWalls = 0, notSentAlongWalls = 0, notSentOffWalls = 0;
	std::string goesOnPlaces, notSentPlaces;
	int goesOnSaid = 0, notSentSaid = 0;

	feet.Make(&walls, 0.0f);

	for (AvPxFacesNoBrink const &edge : noBrinks)
	{
		if ((size_t)edge.a >= surfaceCorners || (size_t)edge.b >= surfaceCorners)
		{
			continue;
		}

		FloodSnowCorner const &a = mesh.corners[edge.a], &b = mesh.corners[edge.b];
		double const ex = (double)b.x - (double)a.x, ez = (double)b.z - (double)a.z, length = std::sqrt(ex * ex + ez * ez);

		if (IsNaN(length) || !(length > 0.0) || !(length < 1.0e9))
		{
			continue;
		}

		if (!edge.goesOn)
		{
			if (feet.Along(a.x, a.z, b.x, b.z))
			{
				notSentAlongWalls++;
			}
			else
			{
				notSentOffWalls++;
				notSentOffWallsMm += length;

				if (notSentSaid < 8 && length >= 250.0)
				{
					notSentPlaces += " (" + std::to_string((long long)(0.5f * (a.x + b.x))) + ", " + std::to_string((long long)(0.5f * (a.y + b.y))) + ", " + std::to_string((long long)(0.5f * (a.z + b.z))) + "; "
						+ std::to_string((long long)length) + " mm)";
					notSentSaid++;
				}
			}

			continue;
		}

		goesOnAll++;

		// the same point outside that the falls asked (water_faces.h: the edge's middle, a probe's length out; the way out is told here by the corner's own
		// neighbours being unknown, so both sides are asked: one of them is the floor itself, the other the ground outside)
		float const middleX = 0.5f * (a.x + b.x), middleZ = 0.5f * (a.z + b.z), middleY = 0.5f * (a.y + b.y);
		float const squareX = (float)(ez / length) * kAvPxFacesProbe, squareZ = (float)(-ex / length) * kAvPxFacesProbe;
		bool atTheMeshsEnd = false;

		for (int side = -1; side <= 1; side += 2)
		{
			float everyY = 0.0f, laidY = 0.0f;
			float const x = middleX + (float)side * squareX, z = middleZ + (float)side * squareZ, from = middleY - kAvPxFacesUpReach + FloodSnow::kLiftOffFloor;
			bool const some = FloodSnow::HighestGroundUnder(view, floors, floorCount, inEveryCell, x, z, from, &everyY);
			bool const laid = FloodSnow::HighestGroundUnder(view, floors, floorCount, inCell, x, z, from, &laidY);

			atTheMeshsEnd = atTheMeshsEnd || (some && !(laid && laidY == everyY));
		}

		if (feet.Along(a.x, a.z, b.x, b.z))
		{
			goesOnAlongWalls++;
			goesOnAlongWallsMm += length;
			continue;
		}

		if (atTheMeshsEnd)
		{
			goesOnAtTheMeshsEnd++;
			continue;
		}

		goesOnInside++;
		goesOnMm += length;
		goesOnUnder5 += length < 5.0 ? 1 : 0;
		goesOnUnder250 += length < 250.0 ? 1 : 0;

		if (goesOnSaid < 8)
		{
			goesOnPlaces += " (" + std::to_string((long long)middleX) + ", " + std::to_string((long long)middleY) + ", " + std::to_string((long long)middleZ) + "; " + std::to_string((long long)length) + " mm)";
			goesOnSaid++;
		}
	}

	long long onCeilingsBacks = 0;

	for (size_t column = 0; column + (size_t)kAvPxFacesRows <= falls.size(); column += (size_t)kAvPxFacesRows)
	{
		onCeilingsBacks += landsOnACeilingsBack(falls[column]) ? 1 : 0;
	}

	// the way out of every face, the risers' and the falls': each corner's own
	std::vector<float> outX, outZ;

	AvPxFaces_WaysOut(mesh.corners, mesh.indices, winding, &outX, &outZ, &faces);

	// what each corner reads: its floor is 8 mm under it (the builder's lift off the floor), and its slope is the corner's own (mm a metre)
	std::vector<FloodSnowWaterCorner> records(mesh.corners.size());
	std::vector<int32_t> ownPlaces(surfaceCorners * 4u, kAvPxCornerNoPlace);   // each surface corner's places as they are found, for the cover's count below
	long long noPlace = 0, withFilm = 0;

	for (size_t i = 0; i < surfaceCorners; i++)
	{
		FloodSnowCorner const &corner = mesh.corners[i];
		FloodSnowWaterCorner record = { { -1.0f, -1.0f, -1.0f, -1.0f }, 0.0f, 0.0f, 0.0f, 0.0f, kFloodSnowWaterDry };
		AvPxCornerPlaces places = {};

		if (AvPxCorner_Places(field, (double)corner.x, (double)corner.z, (double)corner.y + (double)FloodSnow::kLiftOffFloor, (double)corner.downX / 1000.0, (double)corner.downZ / 1000.0, &places))
		{
			for (int k = 0; k < 4; k++)
			{
				record.name[k] = AvPxTall_NameOfPlace(view.cellsX, view.cellsZ, sheets, (long long)places.place[k]);
				ownPlaces[i * 4u + (size_t)k] = places.place[k];
			}

			record.shareX = places.shareX;
			record.shareZ = places.shareZ;
			record.kind = places.film ? kFloodSnowWaterFilm : kFloodSnowWaterDry;
			withFilm += places.film ? 1 : 0;
		}
		else
		{
			noPlace++;
		}

		records[i] = record;
	}

	// a fall's row reads two places twice each: the brink's (the brink corner's own, where its water comes from) and the landing's (the place the table
	// sends that water to, whose water its foot meets). Its height under its brink goes where a surface corner keeps its share toward z
	long long fallsNoBrinkPlace = 0;

	for (AvPxFallCorner const &f : falls)
	{
		if ((size_t)f.corner >= records.size() || (size_t)f.corner < surfaceCorners || (size_t)f.brink >= surfaceCorners)
		{
			continue;
		}

		FloodSnowWaterCorner record = { { -1.0f, -1.0f, -1.0f, -1.0f }, 0.0f, f.below, 0.0f, 0.0f, f.hasWall ? kFloodSnowWaterFallOnWall : kFloodSnowWaterFallFree };

		record.name[0] = record.name[1] = records[f.brink].name[0];
		record.name[2] = record.name[3] = AvPxTall_NameOfPlace(view.cellsX, view.cellsZ, sheets, (long long)f.landPlace);
		fallsNoBrinkPlace += record.name[0] < 0.0f ? 1 : 0;
		records[f.corner] = record;
	}

	for (size_t i = 0; i < records.size() && i < outX.size() && i < outZ.size(); i++)
	{
		records[i].outX = outX[i];
		records[i].outZ = outZ[i];
	}

	LogString("AvPx water surface: the falls: of " + std::to_string(open.size()) + " open edges, " + std::to_string(faces.brinks) + " are brinks (" + std::to_string(faces.brinkMm) + " mm in all): the floor ends there and the card's table sends its water over to a lower place; at "
		+ std::to_string(faces.notSent) + " the floor ends and the table sends none over: " + std::to_string(notSentAlongWalls) + " of them along a listed wall's foot, and " + std::to_string(notSentOffWalls) + " ("
		+ std::to_string((long long)(notSentOffWallsMm / 1000.0)) + " m) with no wall on them: the level's end, or a drop the table has no way over" + (notSentPlaces.empty() ? std::string() : " (the first of 250 mm or more at" + notSentPlaces + ")")
		+ "; " + std::to_string(edgesWithNoPlace) + " edges have no place of their own; at "
		+ std::to_string(goesOnAll) + " the ground goes on or steps up outside: of those " + std::to_string(goesOnAlongWalls) + " (" + std::to_string((long long)(goesOnAlongWallsMm / 1000.0))
		+ " m) lie along a listed wall's foot (a wall between two floors: nothing is open), " + std::to_string(goesOnAtTheMeshsEnd) + " where the mesh stops at a cell it lays nothing in, and " + std::to_string(goesOnInside)
		+ " are OPEN EDGES INSIDE THE WATER (0 is right), " + std::to_string((long long)(goesOnMm / 1000.0)) + " m in all, " + std::to_string(goesOnUnder5) + " shorter than 5 mm and " + std::to_string(goesOnUnder250)
		+ " shorter than 250 mm" + (goesOnPlaces.empty() ? std::string() : ", the first at" + goesOnPlaces) + "; "
		+ std::to_string(faces.refused) + " refused; " + std::to_string(groundNotLaid) + " times the ground asked for was a floor the mesh does not lay; " + std::to_string(faces.columns) + " columns of "
		+ std::to_string(kAvPxFacesRows) + " rows, " + std::to_string(faces.onWalls) + " rest on a wall under their brink, " + std::to_string(faces.endOnThePlace)
		+ " end at their landing place's ground for want of a floor of the level within a metre of it, " + std::to_string(onCeilingsBacks) + " land on a ceiling's back (a floor whose water is not drawn); "
		+ std::to_string(faces.corners) + " corners and " + std::to_string(faces.triangles) + " triangles added, " + std::to_string(faces.capped) + " brinks left with no fall for the ground's caps; "
		+ std::to_string(faces.faceTriangles) + " triangles are a face's (the risers' and the falls'); of the falls' corners " + std::to_string(fallsNoBrinkPlace) + " have no brink's place; "
		+ std::to_string(fallsWithNoLanding) + " falls of their own in the table have no room at their foot and are no way, as on the card");

	AvPxWaterSurfaceCorners.swap(mesh.corners);
	AvPxWaterSurfaceIndices.swap(mesh.indices);
	AvPxWaterSurfaceRecords.swap(records);

	// THE RISERS, COUNTED BY HEIGHT. The builder joins two floors' edges that lie on one another seen from above with a face, whatever the drop between
	// them (flood_snow_view.h JoinSteps): a stair's riser, a kerb, and also a roof's edge over the street's edge at the foot of its wall. The corners of
	// such a face are the two floors' own, so its pixels are handed the two floors' depths. This says how many there are and how tall, in the level's own
	// numbers (450 mm is the most the snow's ground joins; 3 m is ours, a storey)
	long long risersOverAStep = 0, risersOverAStorey = 0;
	double risersArea = 0.0, risersAreaOverAStorey = 0.0, riserTallest = 0.0;

	for (FloodSnow::SnowSkirt const &riser : risers)
	{
		double const area = sqrt(((double)riser.bx - (double)riser.ax) * ((double)riser.bx - (double)riser.ax) + ((double)riser.bz - (double)riser.az) * ((double)riser.bz - (double)riser.az)) * (double)riser.drop;

		risersOverAStep += riser.drop > 450.0f ? 1 : 0;
		risersOverAStorey += riser.drop > 3000.0f ? 1 : 0;
		risersArea += area;
		risersAreaOverAStorey += riser.drop > 3000.0f ? area : 0.0;
		riserTallest = riser.drop > riserTallest ? (double)riser.drop : riserTallest;
	}

	// EVERY PLACE OF THE FIELD HAS GROUND IN THE MESH: counted, and said (water_corner_places.h AvPxCorner_Cover says why). A place with no ground of its own
	// holds water the drawing does not show there; the first of them are named by sheet, cell and height, so a run can stand on one
	{
		AvPxCornerCover cover;
		// the places the mesh leaves out by its own rule: a ceiling's back (cut to nothing above: its water feeds the rooms and is not drawn). A place is one
		// when the floor that is its ground is a ceiling's back. WHICH FLOOR THAT IS (water_corner_places.h AvPxCorner_FloorOfAPlace): a first sheet's place
		// asks the map's own list for its cell's floor, and no height. A later sheet's place has no such list: the floor of the drawing's list highest at or
		// under its ground is asked at its cell's middle, "at" by the sheets' own line (two faces within kAvPxSheetsSameHeight are one height to them). That
		// line is the sheets', not a bound on how far a floor's plane and a place's ground may lie apart (a rounded facing's plane leaves the true one by more
		// on a wide sloping face), so a later sheet's place this asking misses is counted below as told by neither, not hidden
		std::vector<uint8_t> leftOutByRule(field.places, 0);
		std::vector<int32_t> floorOf(field.places, -1);

		for (size_t place = 0; place < field.places && cells > 0; place++)
		{
			if (!has[place])
			{
				continue;
			}

			size_t const cell = place % cells;
			float const x = (float)view.originX + ((float)(cell % (size_t)view.cellsX) + 0.5f) * (float)view.cellSize, z = (float)view.originZ + ((float)(cell / (size_t)view.cellsX) + 0.5f) * (float)view.cellSize;
			float floorY = 0.0f;
			int which = -1;

			// (the height is asked for a later sheet's place only: a first sheet's has its floor from the list)
			if (place >= cells && !FloodSnow::HighestGroundUnder(view, floors, floorCount, inEveryCell, x, z, groundY[place] - (float)kAvPxSheetsSameHeight, &floorY, &which))
			{
				which = -1;
			}

			floorOf[place] = AvPxCorner_FloorOfAPlace(place, cells, view.floor, (int32_t)which);
			leftOutByRule[place] = (floorOf[place] >= 0 && AvPxBuildUp_FloorIsACeilingsBack((int)floorOf[place])) ? 1 : 0;
		}

		std::vector<int32_t> withNoGround;

		if (AvPxCorner_Cover(field, ownPlaces.data(), surfaceCorners, leftOutByRule.data(), &cover, &withNoGround))
		{
			// WHAT KIND THE PLACES WITH NO GROUND ARE, by the floor each lies on (floorOf, above):
			//   - a FIRST sheet's place on NO FLOOR OF THE LIST: its cell's first face is one the ground's drawing takes for no floor: too steep to lay
			//     (water_map.cpp: its snow is the side snow's), or a face that is no floor of the list though it slopes gently (the map counts those too).
			//     Either way the field keeps the first sheet's place there and this mesh lays no floor on it. WHICH of the two a cell is, this count does not say;
			//   - a LATER sheet's place with no floor of the list at or under its ground: the field has a place where the drawing has no floor at all;
			//   - TOLD BY NEITHER: a place on a floor of the list that is no ceiling's back, and still no corner has it as its own. 0 is right: one of these is
			//     a floor the mesh should have laid and did not, or a later sheet's place the height asking gave the wrong floor
			long long onNoFloorOfTheList = 0, laterWithNoFloorUnder = 0;

			for (int32_t const place : withNoGround)
			{
				if (place < 0 || (size_t)place >= floorOf.size())
				{
					continue;
				}

				onNoFloorOfTheList += ((size_t)place < cells && floorOf[(size_t)place] < 0) ? 1 : 0;
				laterWithNoFloorUnder += ((size_t)place >= cells && floorOf[(size_t)place] < 0) ? 1 : 0;
			}

			long long const toldByNeither = (long long)withNoGround.size() - onNoFloorOfTheList - laterWithNoFloorUnder;

			// THE BACKS A CORNER HAS AS ITS OWN, told by the floor under a triangle that corner belongs to. The mesh lays no ceiling's back, so a corner whose
			// own place is a back's is either a corner of a LAID floor that the place lookup gave the back's place (the cell's nearest ground in height was the
			// back: the lookup's fault, not the mesh's), or a corner of a back the mesh laid after all (its own rule broken: 0 is right). The floor is asked
			// under THE MIDDLE OF A TRIANGLE the corner is a corner of, at that middle's height: a corner on an edge that a laid floor and a back share has both
			// under its own point (the first form of this count asked there, and read 4 of the test level's 43 as a back's own), while a triangle's middle lies
			// inside the one floor that made it. Each such place is counted once, by the first triangle with a corner that names it. (The corners and the list
			// are the surface's own by now: the mesh handed them over above; each is asked inside its length.)
			long long backsNamedFromALaidFloor = 0, backsNamedFromABack = 0, backsNamedUntold = 0;
			std::vector<uint8_t> backTold(field.places, 0);

			for (size_t t = 0; t + 2u < AvPxWaterSurfaceIndices.size(); t += 3u)
			{
				uint32_t const i[3] = { AvPxWaterSurfaceIndices[t], AvPxWaterSurfaceIndices[t + 1u], AvPxWaterSurfaceIndices[t + 2u] };
				bool inside = true;

				for (int k = 0; k < 3; k++)
				{
					inside = inside && (size_t)i[k] < surfaceCorners && (size_t)i[k] < AvPxWaterSurfaceCorners.size() && (size_t)i[k] * 4u < ownPlaces.size();
				}

				if (!inside)
				{
					continue;   // (a fall's triangle, or a number past the lists: no floor's triangle)
				}

				FloodSnowCorner const &a = AvPxWaterSurfaceCorners[i[0]], &b = AvPxWaterSurfaceCorners[i[1]], &c = AvPxWaterSurfaceCorners[i[2]];
				float const middleX = (a.x + b.x + c.x) / 3.0f, middleZ = (a.z + b.z + c.z) / 3.0f, middleY = (a.y + b.y + c.y) / 3.0f + FloodSnow::kLiftOffFloor;

				for (int k = 0; k < 3; k++)
				{
					int32_t const own = ownPlaces[(size_t)i[k] * 4u];

					if (own < 0 || (size_t)own >= field.places || !leftOutByRule[(size_t)own] || backTold[(size_t)own])
					{
						continue;
					}

					float floorY = 0.0f;
					int which = -1;

					backTold[(size_t)own] = 1;

					if (!FloodSnow::HighestGroundUnder(view, floors, floorCount, inEveryCell, middleX, middleZ, middleY - (float)kAvPxSheetsSameHeight, &floorY, &which) || which < 0)
					{
						backsNamedUntold++;   // (no floor of the list found under the triangle's middle)
					}
					else if (AvPxBuildUp_FloorIsACeilingsBack(which))
					{
						backsNamedFromABack++;
					}
					else
					{
						backsNamedFromALaidFloor++;
					}
				}
			}

			std::string first;

			for (int k = 0; k < cover.firstCount && cells > 0; k++)
			{
				size_t const place = (size_t)cover.first[k], cell = place % cells;

				first += std::string(k ? "; " : "") + "sheet " + std::to_string(place / cells) + " cell " + std::to_string(cell % (size_t)view.cellsX) + "," + std::to_string(cell / (size_t)view.cellsX)
					+ " ground y " + std::to_string((long long)groundY[place]);
			}

			LogString("AvPx water surface: the field's places and the mesh: " + std::to_string(cover.places) + " places; " + std::to_string(cover.withGround)
				+ " have ground in the mesh (a corner whose own place it is); " + std::to_string(cover.readOnly) + " are only read by a corner beside them, and "
				+ std::to_string(cover.unnamed) + " are named by no corner: their water is held and not drawn there (0 is right for both); " + std::to_string(onNoFloorOfTheList)
				+ " of those two kinds are the first sheet's place of a cell on no floor of the map's list (a first face too steep to lay, or one that is no floor of the list), "
				+ std::to_string(laterWithNoFloorUnder) + " are a later sheet's place with no floor of the list at or under its ground, and " + std::to_string(toldByNeither)
				+ " are told by neither (0 is right); apart from those, "
				+ std::to_string(cover.leftOutByRule) + " are ceilings' backs, left out by the mesh's own rule (what reaches one drains away), and "
				+ std::to_string(cover.drawnThoughLeftOut) + " are backs a corner has as its own all the same: " + std::to_string(backsNamedFromALaidFloor)
				+ " by a triangle of a laid floor whose corner the lookup gave the back's place, " + std::to_string(backsNamedFromABack) + " by a triangle of a back itself (0 is right), "
				+ std::to_string(backsNamedUntold) + " with no floor of the list found under the triangle"
				+ (first.empty() ? std::string() : "; the first: " + first));
		}
		else
		{
			LogString("AvPx water surface: the field's places and the mesh: not counted (the field's lists are not whole)");
		}
	}

	LogString("AvPx water surface: the risers as the ground's builder joined them (before the field's answer, next line): " + std::to_string(risers.size()) + " steps are joined by a face between two floors' edges that lie on one another seen from above; "
		+ std::to_string(risersOverAStep) + " of them drop more than 450 mm and " + std::to_string(risersOverAStorey) + " more than 3 m, the tallest " + std::to_string((long long)riserTallest) + " mm; "
		+ std::to_string((long long)(risersArea / 1.0e6)) + " m2 of face in all, " + std::to_string((long long)(risersAreaOverAStorey / 1.0e6)) + " m2 of it on those over 3 m (their pixels are handed the depths of the two floors' water)");
	{
		auto const placeWords = [&](int32_t place) -> std::string
		{
			if (place < 0 || cells == 0 || (size_t)place >= field.places)
			{
				return "no place";
			}

			size_t const cell = (size_t)place % cells;

			return "sheet " + std::to_string((size_t)place / cells) + " cell " + std::to_string(cell % (size_t)view.cellsX) + "," + std::to_string(cell / (size_t)view.cellsX) + " ground y " + std::to_string((long long)groundY[(size_t)place]);
		};
		long long const laid = riserStats.byKind[kAvPxRiserOnePlace] + riserStats.byKind[kAvPxRiserLevel] + riserStats.byKind[kAvPxRiserNotTold];
		long long const pairsFailed = riserStats.singles;

		LogString("AvPx water surface: the risers the field carries: of " + std::to_string(riserStats.risers) + " joins between two floors' edges, " + std::to_string(laid) + " are laid ("
			+ std::to_string(riserStats.byKind[kAvPxRiserOnePlace]) + " with both edges in one place, " + std::to_string(riserStats.byKind[kAvPxRiserLevel]) + " where the table passes water between the two edges' places as level ground, "
			+ std::to_string(riserStats.byKind[kAvPxRiserNotTold]) + " whose floors' sides the mesh does not tell and that are no taller than the field's level ground, " + std::to_string((long long)AvPxBuildUpCardInputs.stepUp) + " mm: left as they were) and " + std::to_string(riserStats.risers - laid) + " are NOT laid ("
			+ std::to_string(riserStats.byKind[kAvPxRiserNotToldTall]) + " the mesh does not tell that are taller than that, "
			+ std::to_string(riserStats.byKind[kAvPxRiserFall]) + " where the table passes the water as a fall: the fall hangs from the brink there, "
			+ std::to_string(riserStats.byKind[kAvPxRiserNoWay]) + " with no way between their two places in the table, " + std::to_string(riserStats.byKind[kAvPxRiserNoPlace]) + " with an edge that has no place; "
			+ std::to_string(riserStats.trianglesDropped) + " triangles taken out, the tallest " + std::to_string((long long)riserStats.tallestNotLaid) + " mm); the tallest laid "
			+ std::to_string((long long)riserStats.tallestLaid) + " mm, from " + placeWords(riserStats.tallestLaidUpper) + " to " + placeWords(riserStats.tallestLaidLower)
			+ " (every join is measured by the y its own corners span, told or not); " + std::to_string(pairsFailed) + " joins are one triangle (an end the builder made one, or a slanting edge not shared by two upright triangles alone: why they are more than the builder's steps); "
			+ std::to_string(riserStats.noWayShort) + " of those with no way are no taller than level ground (a stair's gap between two treads' water, if over 0); of the " + std::to_string((long long)riserUpperEdges.size())
			+ " upper edges the taking-out opened, " + std::to_string(riserUpperBrinks) + " are brinks now (a fall hangs from each); the " + std::to_string(riserFeet)
			+ " lower edges are the feet of walls and are kept from the falls: the table would have sent water down at " + std::to_string(riserFeetTableSendsDown) + " of them"
			+ (riserFeetFirst.empty() ? std::string() : " (the first, each its middle as x y z: " + riserFeetFirst + ")") + "; taken out in " + std::to_string(riserMs) + " ms");
	}
	LogString("AvPx water surface: ONE mesh of the level's floors, each laid whole, and their falls: " + std::to_string(AvPxWaterSurfaceCorners.size()) + " corners, " + std::to_string(AvPxWaterSurfaceIndices.size() / 3)
		+ " triangles (" + std::to_string(surfaceCorners) + " and " + std::to_string(surfaceIndices / 3) + " before the falls), from " + std::to_string((long long)floorCount - backs) + " floors (" + std::to_string(backs) + " ceilings' backs left out) in " + std::to_string(placeCells) + " cells that have a place, of "
		+ std::to_string(cells) + "; " + std::to_string(noPlace) + " corners have no place within a metre of their floor (they stay dry), " + std::to_string(withFilm) + " carry the running film; "
		+ std::to_string(twice) + " floors are identical to another floor, and " + std::to_string(overlapPoints) + " of " + std::to_string(pointsAsked)
		+ " points asked (sixteen a cell that lays two floors or more) lie on two laid floors of one plane, in " + std::to_string(overlapCells) + " cells: about "
		+ std::to_string((long long)((double)overlapPoints * (double)view.cellSize * (double)view.cellSize / 16.0e6)) + " m2 under two sheets of water (0 is right for both); made in "
		+ std::to_string((double)(Platform_Ticks() - started) * 1000.0 / (double)Platform_TicksPerSecond()) + " ms, beside the grounds a sheet");
}

long long AvPxSnowCut_LetGo()
{
	long long const bytes = AvPxLetGoOf(AvPxSnowCutCorners) + AvPxLetGoOf(AvPxSnowCutIndices) + AvPxLetGoOf(AvPxSnowCutRims) + AvPxLetGoOf(AvPxSnowCutCoverEdges)
		+ AvPxLetGoOf(AvPxWaterUnderCorners) + AvPxLetGoOf(AvPxWaterUnderIndices) + AvPxLetGoOf(AvPxWaterUnderRanges) + AvPxLetGoOf(AvPxWaterCoverLines)
		+ AvPxLetGoOf(AvPxWaterSurfaceCorners) + AvPxLetGoOf(AvPxWaterSurfaceIndices) + AvPxLetGoOf(AvPxWaterSurfaceRecords) + AvPxLetGoOf(AvPxSnowCutSkirts)
		+ AvPxLetGoOf(AvPxSnowCutOutline) + AvPxLetGoOf(AvPxSnowStreamLips());

	AvPxSnowCutVersion++;
	AvPxSnowStreamLipsVersion()++;   // the stream's lips go with the cut
	return bytes;
}

void AvPxSnowCut_Make()
{
	AvPxSnowCut_LetGo();   // (the stream's lips with it: empty here, made again at the end below)

	FloodSnowSource const *const source = FloodSnow_Source();

	if (skyPolygons.empty() || !source || !source->snow || !source->floors || source->floorCount < 1 || !source->modules || source->count < 1)
	{
		LogString("AvPx snow cut: none made (no polygons listed, or no snow, floors or maps)");
		return;
	}

	int64_t const perSecond = Platform_TicksPerSecond();
	int64_t const started = Platform_Ticks();
	std::vector<SnowArea::Occluder> occluders;
	SnowArea::Area area;
	SnowArea::Stats stats;

	SnowArea::MakeOccluders(skyPolygons, skyHaveDoorFaces ? &skyDoorFaces : nullptr, &occluders, &stats);

	// a module's lid covers nothing (TakeOutModuleLids says why): out of the covers before anything is cut
	{
		size_t const made = occluders.size();
		double lidArea = 0.0;
		long long lookDown = 0;
		std::vector<LidTakenOut> said;
		long long const lids = TakeOutModuleLids(&occluders, &lidArea, &lookDown, &said);

		LogString("AvPx snow cut: of " + std::to_string(made) + " faces that could cover the ground, " + std::to_string(lookDown) + " look down (met from behind by the sky), and " + std::to_string(lids)
			+ " of those are a module's lid by the build-up's rule (on a weathered module's box top), " + std::to_string((long long)(lidArea / 1.0e6))
			+ " m2 seen from above: taken out, they cover nothing, as the build-up's line from the sky passes them");

		for (LidTakenOut const &lid : said)
		{
			long long const tenths = (long long)(lid.area / 1.0e5);   // tenths of a m2

			LogString("AvPx snow cut: a module's lid taken out (the largest first, at most " + std::to_string(kLidsSaid) + "): its middle at " + std::to_string((long long)lid.x) + " " +
			          std::to_string((long long)lid.y) + " " + std::to_string((long long)lid.z) + " (x, y, z; y grows down), covering " + std::to_string(tenths / 10) + "." +
			          std::to_string(tenths % 10) + " m2 seen from above");
		}
	}

	// WHAT CUTS THE FLOORS BY A DOOR: the box of every polygon that carries a door's number (the moving faces of a morph door); every floor whose box meets it is a floor of a door, and each
	// cut of one (or by one) is noted: which floor, which occluder (its place in the level's list, its door number, its corners' y), where, and the two y's there
	float doorLow[2] = { 1e30f, 1e30f }, doorHigh[2] = { -1e30f, -1e30f };
	int doorPolygons = 0;

	for (AlienWaysPolygon const &p : skyPolygons)
	{
		if (p.door > 0 && p.corners >= 3 && p.corners <= kAlienWaysMostCorners)
		{
			doorPolygons++;

			for (int c = 0; c < p.corners; c++)
			{
				doorLow[0] = fminf(doorLow[0], (float)p.x[c]);
				doorHigh[0] = fmaxf(doorHigh[0], (float)p.x[c]);
				doorLow[1] = fminf(doorLow[1], (float)p.z[c]);
				doorHigh[1] = fmaxf(doorHigh[1], (float)p.z[c]);
			}
		}
	}

	std::vector<SnowArea::DebugCut> notes;

	stats.notes = &notes;
	stats.debugLimit = 4000;
	// (WATER: the cut keeps each floor's covered pieces too, for the ground under cover, below. Its open pieces, its cover edges and its counts are the same either way)
	bool const waterOnTheCard = AvPxCardWater_On();

	SnowArea::Build(source->floors, source->floorCount, occluders, &area, &stats, nullptr, waterOnTheCard);
	stats.notes = nullptr;

	// THE WALL FEET, found here with the cut and before the ground is built (it reads them from the area: a wall standing on a floor's end keeps the snow's height there)
	int wallFeetRefused = 0;

	SnowArea::FindWallFeet(source->floors, source->floorCount, skyPolygons, &area, &wallFeetRefused);

	{
		auto const overDoors = [&](FloodSnowFloorView const &f)
		{
			float lowX = 1e30f, highX = -1e30f, lowZ = 1e30f, highZ = -1e30f;

			for (int c = 0; c < f.corners; c++)
			{
				lowX = fminf(lowX, (float)f.x[c]);
				highX = fmaxf(highX, (float)f.x[c]);
				lowZ = fminf(lowZ, (float)f.z[c]);
				highZ = fmaxf(highZ, (float)f.z[c]);
			}

			return doorPolygons > 0 && !(highX < doorLow[0] || lowX > doorHigh[0] || highZ < doorLow[1] || lowZ > doorHigh[1]);
		};

		int doorFloors = 0, doorFloorsCut = 0, doorFloorsNoPieces = 0, said = 0;

		for (int f = 0; f < source->floorCount; f++)
		{
			if (!overDoors(source->floors[f]))
			{
				continue;
			}

			doorFloors++;
			doorFloorsCut += area.cut[(size_t)f];
			doorFloorsNoPieces += (area.cut[(size_t)f] && area.start[(size_t)f + 1] == area.start[(size_t)f]) ? 1 : 0;
		}

		LogString("AvPx snow cut: the doors' faces (" + std::to_string(doorPolygons) + " polygons, box x " + std::to_string((int)doorLow[0]) + ".." + std::to_string((int)doorHigh[0]) + " z " +
		          std::to_string((int)doorLow[1]) + ".." + std::to_string((int)doorHigh[1]) + "): " + std::to_string(doorFloors) + " floors meet it, " + std::to_string(doorFloorsCut) + " cut, " +
		          std::to_string(doorFloorsNoPieces) + " of them left with no piece");

		for (SnowArea::DebugCut const &n : notes)
		{
			if (said >= 60 || n.floor < 0 || n.floor >= source->floorCount)
			{
				continue;
			}

			SnowArea::Occluder const &o = occluders[(size_t)n.occluder];
			FloodSnowFloorView const &f = source->floors[n.floor];
			// (with the probe set, -dev -rendersnowprobe=x,z, every cut within 6 m of it is said too: what is over a floor at a place, by its polygon, its height and its facing)
			bool const byTheProbe = AvPxSnowProbe().set && fabsf(n.x - AvPxSnowProbe().x) <= 6000.0f && fabsf(n.z - AvPxSnowProbe().z) <= 6000.0f;

			if (!overDoors(f) && o.door == 0 && !byTheProbe)
			{
				continue;
			}

			said++;
			LogString("AvPx snow cut: floor " + std::to_string(n.floor) + " (corner 0 at " + std::to_string(f.x[0]) + " " + std::to_string(f.y[0]) + " " + std::to_string(f.z[0]) + ", " + std::to_string(f.corners) +
			          " corners, face " + std::to_string(f.faceX) + " " + std::to_string(f.faceY) + " " + std::to_string(f.faceZ) + ") is cut by polygon " + std::to_string(o.polygon) + " (door " +
			          std::to_string(o.door) + ", " + std::to_string((int)o.area) + " mm2 seen from above, faces " + (o.up > 0.0f ? "up" : "DOWN") + " " + std::to_string((int)(o.up * 100.0f)) + "%, box x " + std::to_string((int)o.low[0]) + ".." + std::to_string((int)o.high[0]) + " z " + std::to_string((int)o.low[1]) + ".." + std::to_string((int)o.high[1]) + ") over (" + std::to_string((int)n.x) + ", " + std::to_string((int)n.z) + "): its y there " +
			          std::to_string((int)n.occluderY) + ", the floor's " + std::to_string((int)n.floorY));
		}
	}

	// THE COVERS THAT ARE MODULE LIDS (counted only). The build-up's line from the sky passes a module's lid (AvPxBuildUp_IsModuleLid: a face looking down on a weathered module's
	// box top). The cut has no such rule: every drawn face that is not upright covers what lies under it. So a lid leaves the build-up's cell open to the rain while
	// the cut takes its shadow out of the ground that is drawn. How many covers are such lids, how much they cover seen from above, and how many of the cuts noted
	// were made by one, so the size of that difference is a number before any rule is changed
	{
		long long lids = 0, lidCuts = 0, facingDown = 0;
		double lidArea = 0.0;
		std::vector<unsigned char> isLid(occluders.size(), 0);

		for (size_t k = 0; k < occluders.size(); k++)
		{
			SnowArea::Occluder const &o = occluders[k];
			float const mx = 0.5f * (o.low[0] + o.high[0]), mz = 0.5f * (o.low[1] + o.high[1]);

			facingDown += o.up < 0.0f ? 1 : 0;

			if (o.up < 0.0f && AvPxBuildUp_IsModuleLid((double)mx, (double)mz, (double)SnowArea::OccluderY(o, mx, mz), false))
			{
				isLid[k] = 1;
				lids++;
				lidArea += (double)o.area;
			}
		}

		for (SnowArea::DebugCut const &n : notes)
		{
			lidCuts += (n.occluder >= 0 && (size_t)n.occluder < isLid.size() && isLid[(size_t)n.occluder]) ? 1 : 0;
		}

		LogString("AvPx snow cut: of " + std::to_string(occluders.size()) + " covers, " + std::to_string(facingDown) + " look down (met from behind by the sky), and " + std::to_string(lids)
			+ " of those are a module's lid by the build-up's rule (on a weathered module's box top), covering " + std::to_string((long long)(lidArea / 1.0e6)) + " m2 seen from above; of the first "
			+ std::to_string(notes.size()) + " cuts noted, " + std::to_string(lidCuts) + " were made by such a lid (the build-up's line passes it, the cut does not)");
	}

	AvPxSnowCutCoverEdges = area.edges;

	int mapsMade = 0, cappedMaps = 0;
	size_t rimsTotal = 0;
	size_t listedTotal = 0, laidTotal = 0, laidOnly = 0, laidOnlyFlat = 0, comparedPastCap = 0;   // the cells' two lists (flood_snow_view.h SnowCellFloors), for the log below
	FloodSnow::SnowFineStats fine;
	std::vector<uint32_t> underIndices[WaterCover::kMostSheetsSplit];   // the water's later sheets' indices, a sheet at a time (see below)
	size_t underIndexTotal = 0;

	// THE CUT'S PARTS, TIMED (the start's measure), for the level as a whole: the covered pieces shared out to the water's sheets, the first sheet's ground and
	// the later sheets' grounds; the one water surface says its own time in its own line. Said after the cut's own line
	int64_t splitTicks = 0, firstGroundTicks = 0, laterGroundTicks = 0;
	int laterGroundsBuilt = 0, laterGroundsNotBuilt = 0;

	for (int i = 0; i < source->count; i++)
	{
		FloodSnowModuleView const &view = source->modules[i];
		FloodSnow::SnowCellFloors cells;
		FloodSnow::SnowMesh mesh;
		std::vector<FloodSnow::SnowRimSeg> rims;
		std::vector<FloodSnow::SnowSkirt> skirts;

		// (with the exact cut every floor whose box meets a cell is taken there: the sky shadow, not the cell's one ground, decides what is open; flood_snow_view.h)
		bool const exactCut = FloodSnow::CutIsExact(&area, source->floorCount);
		FloodSnow::MakeSnowCellFloors(view, source->floors, source->floorCount, &cells, exactCut);
		CountLaidOnly(view, source->floors, source->floorCount, cells, &listedTotal, &laidTotal, &laidOnly, &laidOnlyFlat, &comparedPastCap);

		// WATER UNDER COVER (water_cover_area.h). For
		// water the ground is the WHOLE floor, not only its part under the sky: the cut's covered pieces are shared out, cell by cell, between the first sheet's ground
		// (with the open pieces: no hole is left under a beam) and the second sheet's (the ground under a deck, a room's floor), and the lines where the two meet are
		// left out of both outlines, so neither ground's water comes down to its floor there. A level whose map has no second ground still gets the first part. When
		// the sharing-out is refused (a cap), the ground is the open one, as it was. Snow never comes here: its ground is the cut's own
		WaterCover::SheetsSplit split;
		std::vector<FloodSnow::SnowWallFoot> allLines;   // the stretches where the sheets meet
		bool shared = false;

		if (waterOnTheCard && exactCut)
		{
			size_t const cellCount = (size_t)(view.cellsX > 0 ? view.cellsX : 0) * (size_t)(view.cellsZ > 0 ? view.cellsZ : 0);
			bool const cellsKnown = view.open && view.floor && view.sheets >= 1 && view.sheetHas && view.sheetY && view.sky;   // each cell's ground under the sky, the floor it is, and the water's sheets (the view's)
			// THE BACKS OF CEILINGS ARE NOT LAID (water_cover_area.h, A FLOOR THAT IS LEFT OUT WHOLE): the floors the build-up found by meeting a one-sided roof from
			// behind (the drawing's floors are the build-up's, one for one: flood_snow_source.cpp)
			std::vector<uint8_t> ceilingsBacks((size_t)(source->floorCount > 0 ? source->floorCount : 0), 0);

			for (size_t i = 0; i < ceilingsBacks.size() && i < AvPxBuildUpFloors.size(); i++)
			{
				ceilingsBacks[i] = AvPxBuildUp_FloorIsACeilingsBack((int)i) ? 1 : 0;
			}

			// the lines of every sheet but the first are the stretches where the sheets meet (WATER UNDER COVER: asked for in the sheets' split, handed to every area below)
			unsigned const laterSheets = view.sheets >= 2 ? (((1u << view.sheets) - 1u) & ~1u) : 0u;

			int64_t const splitFrom = Platform_Ticks();

			shared = cellCount > 0 && cellsKnown && WaterCover::SplitBySheets(source->floors, source->floorCount, area, view.cellsX, view.cellsZ, (float)view.originX, (float)view.originZ, (float)view.cellSize,
				view.sheets, view.sheetHas, view.sheetY, view.sky, laterSheets, &split, ceilingsBacks.data());
			splitTicks += Platform_Ticks() - splitFrom;

			if (shared)
			{
				// WITH THE PROBE SET (-dev -rendersnowprobe=x,z): what each sheet's mesh is given in the probe's cell and the four beside it: which floor's pieces, where
				// and how large, so "which sheet draws this floor here" is read from the log and not guessed from a picture. At most six pieces a cell and sheet are
				// said; the rest are counted
				if (AvPxSnowProbe().set && view.cellSize > 0)
				{
					float const cell = (float)view.cellSize;
					int const px = (int)floorf((AvPxSnowProbe().x - (float)view.originX) / cell), pz = (int)floorf((AvPxSnowProbe().z - (float)view.originZ) / cell);
					int const offsets[5][2] = { { 0, 0 }, { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };

					for (int k = 0; k < 5; k++)
					{
						int const cx = px + offsets[k][0], cz = pz + offsets[k][1];

						if (cx < 0 || cz < 0 || cx >= view.cellsX || cz >= view.cellsZ)
						{
							continue;
						}

						float const x0 = (float)view.originX + (float)cx * cell, z0 = (float)view.originZ + (float)cz * cell;

						static FloodSnow::SnowCutArea const noSheet = FloodSnow::SnowCutArea();   // (a map with one sheet says the second's mesh is given nothing, as it always has)

						for (int sheet = 0; sheet < (split.area.size() > 2 ? (int)split.area.size() : 2); sheet++)
						{
							FloodSnow::SnowCutArea const &its = (size_t)sheet < split.area.size() ? split.area[(size_t)sheet] : noSheet;
							std::string said;
							long long found = 0;

							for (int i = 0; i < source->floorCount && (size_t)i + 1 < its.start.size(); i++)
							{
								for (int p = its.start[(size_t)i]; p < its.start[(size_t)i + 1] && p >= 0 && (size_t)p < its.pieces.size(); p++)
								{
									FloodSnow::SnowPoly const &q = its.pieces[(size_t)p];

									if (q.n < 3 || q.n > FloodSnow::kMostPoly)
									{
										continue;
									}

									float lowX = q.x[0], highX = q.x[0], lowZ = q.z[0], highZ = q.z[0];

									for (int c = 1; c < q.n; c++)
									{
										lowX = fminf(lowX, q.x[c]);
										highX = fmaxf(highX, q.x[c]);
										lowZ = fminf(lowZ, q.z[c]);
										highZ = fmaxf(highZ, q.z[c]);
									}

									// (by the pieces' boxes: a piece whose box reaches over a millimetre into the cell)
									if (fminf(highX, x0 + cell) - fmaxf(lowX, x0) > 1.0f && fminf(highZ, z0 + cell) - fmaxf(lowZ, z0) > 1.0f)
									{
										if (++found <= 6)
										{
											said += "; floor " + std::to_string(i) + " (y " + std::to_string((long long)FloodSnow::FloorPlaneY(source->floors[i], x0 + 0.5f * cell, z0 + 0.5f * cell)) + ") x "
												+ std::to_string((long long)lowX) + ".." + std::to_string((long long)highX) + " z " + std::to_string((long long)lowZ) + ".." + std::to_string((long long)highZ)
												+ ", " + std::to_string((long long)(fabsf(SnowArea::AreaOf(q)) * 0.0001f)) + " dm2";
										}
									}
								}
							}

							LogString("AvPx under cover: the ground by the probe: cell " + std::to_string(cx) + " " + std::to_string(cz) + " (x " + std::to_string((long long)x0) + ".." + std::to_string((long long)(x0 + cell))
								+ ", z " + std::to_string((long long)z0) + ".." + std::to_string((long long)(z0 + cell)) + "): the " + (sheet == 0 ? std::string("first") : (sheet == 1 ? std::string("second") : "number " + std::to_string(sheet + 1))) + " sheet's mesh is given "
								+ std::to_string(found) + " pieces that reach into it" + said);
						}
					}
				}

				// the stretches where the sheets meet: the lines of every sheet but the first, one after the other (the cut's own wall feet come first in each area's feet)
				for (size_t sheet = 1; sheet < split.lines.size(); sheet++)
				{
					allLines.insert(allLines.end(), split.lines[sheet].begin(), split.lines[sheet].end());
				}

				AvPxWaterCoverLines.insert(AvPxWaterCoverLines.end(), allLines.begin(), allLines.end());

				// (with the walls' feet switched off, -rendersnowwallfoot, only the stretches are kept as feet: the switch still decides the real walls)
				for (FloodSnow::SnowCutArea &sheetArea : split.area)
				{
					if (!AvPxSnowWallFoot_Keep())
					{
						sheetArea.walls.clear();
					}

					sheetArea.walls.insert(sheetArea.walls.end(), allLines.begin(), allLines.end());
				}
			}

			long long laterParts = 0, laterOver = 0, laterOpenParts = 0;

			for (size_t sheet = 1; sheet < split.parts.size(); sheet++)
			{
				laterParts += split.parts[sheet];
				laterOver += split.partsOver[sheet];
				laterOpenParts += split.openParts[sheet];
			}

			LogString(shared
				? "AvPx under cover: the ground: the cut's " + std::to_string(area.covered.size()) + " covered pieces shared out: " + std::to_string(split.parts[0]) + " parts to the ground under the sky's sheet, "
					+ std::to_string(laterParts) + " to the second sheet's, " + std::to_string(split.partsNone) + " to neither (the cell's ground under the sky is another ground, and no second ground is theirs: left bare), " + std::to_string(laterOver) + " of the second sheet's standing over their cell's second ground and laid from the cells beside them (a platform's corner over the track's cell), " + std::to_string(split.floorsLeftOut) + " floors left out whole (a ceiling's back: its water feeds the rooms and is not drawn), " + std::to_string(split.narrowOpen) + " open pieces narrower than a cell shared out with them (a strip under a crack between covers is no ground under the sky), " + std::to_string(split.wideOpenCut) + " wide open pieces cut along the sides of cells whose second ground is their floor and " + std::to_string(laterOpenParts) + " parts of them given to the second sheet (the two meshes meet on cells' sides; " + std::to_string(split.uncutFloorsCut) + " of those pieces whole floors no cover lies over; " + std::to_string(split.wideOpenWhole) + " more stayed whole past a cap), " + std::to_string(allLines.size()) + " stretches where the two meet left out of both outlines; left out by the cut: "
					+ std::to_string(stats.coveredUnderGround) + " overlaps under a kerb or a step resting on the floor, " + std::to_string(stats.coveredRefused) + " floors past a cap"
				: "AvPx under cover: the ground: the cut's covered pieces could not be shared out (a cap, or no exact cut), so the water's ground is the open one, as before");
		}

		// (the one water surface: MakeWaterSurface says what it is; the level's one map only. It counts as made only when its mesh is there)
		bool const madeTheSurface = waterOnTheCard && exactCut && i == 0;

		if (madeTheSurface)
		{
			MakeWaterSurface(view, source->floors, source->floorCount, area.walls);
		}

		bool const surfaceMadeHere = madeTheSurface && !AvPxWaterSurfaceIndices.empty();

		// THE WATER'S FIRST SHEET'S GROUND IS NOT BUILT: on a water level the one water surface is all the water there is (flood_snow_draw.cpp: the ground pass draws it
		// alone), so the cut's ground for it, and the rims, skirts and outline made from that ground, would be built for nothing (707 ms of a large level's load,
		// measured). The snow's ground is built as before
		if (waterOnTheCard)
		{
			continue;   // (the water's first sheet's ground is not built)
		}

		int64_t const groundFrom = Platform_Ticks();

		FloodSnow::BuildSnowGround(view, source->floors, source->floorCount, cells, &mesh, &fine, shared ? &split.area[0] : &area, &rims, &skirts, shared ? true : AvPxSnowWallFoot_Keep());
		firstGroundTicks += Platform_Ticks() - groundFrom;
		LogString(MeshFingerprintLine("the cut's mesh", i, mesh));

		if (mesh.corners.empty())
		{
			continue;
		}

		if (AvPxSnowCutCorners.size() + mesh.corners.size() > (size_t)AvPxSnowCutMostCorners() || AvPxSnowCutIndices.size() + mesh.indices.size() > (size_t)AvPxSnowCutMostIndices())
		{
			cappedMaps++;   // this map's ground would pass the caps: it is left out (the map's way keeps it)
			continue;
		}

		uint32_t const base = (uint32_t)AvPxSnowCutCorners.size();

		AvPxSnowCutCorners.insert(AvPxSnowCutCorners.end(), mesh.corners.begin(), mesh.corners.end());

		for (uint32_t index : mesh.indices)
		{
			AvPxSnowCutIndices.push_back(base + index);
		}

		AvPxSnowCutSkirts.insert(AvPxSnowCutSkirts.end(), skirts.begin(), skirts.end());
		rimsTotal += rims.size();
		AvPxSnowCutRims.insert(AvPxSnowCutRims.end(), rims.begin(), rims.end());
		mapsMade++;

		// THE LATER SHEETS' GROUNDS (the second sheet's, and any more), each by the same builder from its own area, under the same caps over all of them together; past them a sheet's
		// ground is left out (counted in the log). Their indices are kept a sheet at a time and laid one sheet after the other when every map is made, so each sheet has ONE range of
		// the list whatever number of maps it is made on
		// NOT BUILT WHEN NOTHING CAN DRAW THEM: with the one water surface made, every floor's water is the surface's draw, and these grounds are drawn only when it
		// is not (flood_snow_draw.cpp): with the surface made, for the one-sheet test word (-rendercardsheet=N), or on a machine that cannot draw the surface (its
		// shaders missing or refused: AvPxWaterSurface_CanDraw); then they are built. The frames at the level's start before the surface's pictures are the card's
		// size show the first sheet's ground alone (counted and said by the drawing). Counted in the cut's parts line
		bool const laterGroundsDrawn = !surfaceMadeHere || AvPxCardView_OnlySheet() >= 0 || !AvPxWaterSurface_CanDraw();

		for (size_t sheet = 1; shared && !laterGroundsDrawn && sheet < split.area.size(); sheet++)
		{
			laterGroundsNotBuilt += split.area[sheet].pieces.empty() ? 0 : 1;
		}

		for (int sheet = 1; shared && laterGroundsDrawn && sheet < (int)split.area.size(); sheet++)
		{
			if (split.area[(size_t)sheet].pieces.empty())
			{
				continue;
			}

			FloodSnow::SnowMesh under;

			// (built with the sheet's own floor of each cell, so a corner's hold is its own floor's slope and not the roof's over it: water_cover_area.h floorOf)
			FloodSnowModuleView underView = view;

			if (split.floorOf[(size_t)sheet].size() == (size_t)view.cellsX * (size_t)view.cellsZ)
			{
				underView.floor = split.floorOf[(size_t)sheet].data();
			}

			int64_t const laterFrom = Platform_Ticks();

			FloodSnow::BuildSnowGround(underView, source->floors, source->floorCount, cells, &under, nullptr, &split.area[(size_t)sheet], nullptr, nullptr, true);
			laterGroundTicks += Platform_Ticks() - laterFrom;
			laterGroundsBuilt++;

			std::string const sheetName = sheet == 1 ? "second sheet" : "sheet number " + std::to_string(sheet + 1);

			LogString(MeshFingerprintLine(("the " + sheetName + "'s mesh").c_str(), i, under));

			bool const fits = AvPxWaterUnderCorners.size() + under.corners.size() <= (size_t)AvPxSnowCutMostCorners() && underIndexTotal + under.indices.size() <= (size_t)AvPxSnowCutMostIndices();

			if (fits && !under.corners.empty())
			{
				uint32_t const underBase = (uint32_t)AvPxWaterUnderCorners.size();

				AvPxWaterUnderCorners.insert(AvPxWaterUnderCorners.end(), under.corners.begin(), under.corners.end());

				for (uint32_t index : under.indices)
				{
					underIndices[(size_t)sheet].push_back(underBase + index);
				}

				underIndexTotal += under.indices.size();
			}

			LogString("AvPx under cover: the " + sheetName + "'s ground: " + std::to_string(under.corners.size()) + " corners, " + std::to_string(under.indices.size() / 3) + " triangles"
				+ (fits ? "" : ", LEFT OUT: past the ground's caps"));
		}
	}

	// THE LATER SHEETS' INDICES, one sheet after the other, and where each sheet's lie (sheet 0 has none: the cut's mesh is its own list)
	{
		int lastSheet = 0;

		for (int sheet = 1; sheet < WaterCover::kMostSheetsSplit; sheet++)
		{
			lastSheet = underIndices[sheet].empty() ? lastSheet : sheet;
		}

		AvPxWaterUnderRanges.assign(lastSheet > 0 ? (size_t)lastSheet + 1 : 0, AvPxWaterSheetRange());

		for (int sheet = 1; sheet <= lastSheet; sheet++)
		{
			AvPxWaterUnderRanges[(size_t)sheet].firstIndex = (uint32_t)AvPxWaterUnderIndices.size();
			AvPxWaterUnderRanges[(size_t)sheet].indexCount = (uint32_t)underIndices[sheet].size();
			AvPxWaterUnderIndices.insert(AvPxWaterUnderIndices.end(), underIndices[sheet].begin(), underIndices[sheet].end());
		}
	}

	// THE OUTLINE (snow_area.h AvPxSnowCutOutline): every rim of the made ground on its floor's plane, told apart as a cover edge (it is one of the cut's own), a wall foot (it lies along one of
	// area.walls, found with the cut before the ground was built) or a plain floor end. No second search: the segments are the ones the ground was built from.
	{
		auto bits = [](float v) { int b = 0; memcpy(&b, &v, sizeof b); return b; };
		std::set<std::array<int, 5> > coverKeys;
		std::map<int, std::vector<int> > wallsOfFloor;

		for (FloodSnow::SnowRimSeg const &e : area.edges)
		{
			coverKeys.insert({ bits(e.ax), bits(e.az), bits(e.bx), bits(e.bz), e.floor });
		}

		for (size_t w = 0; w < area.walls.size(); w++)
		{
			wallsOfFloor[area.walls[w].floor].push_back((int)w);
		}

		// WATER UNDER COVER: where the water's two grounds meet (AvPxWaterCoverLines; none for snow) the ground does not end: the water goes on in the other mesh, and
		// neither mesh brings its height down there. So a rim that lies along one of those lines is left out of this outline too, or what reads it (the veil's foot,
		// snow_stream.h) would land on a taper the drawn water no longer has. The cover edges need no such care: with water the ground is built with none
		std::map<int, std::vector<int> > meetingLinesOfFloor;

		for (size_t w = 0; w < AvPxWaterCoverLines.size(); w++)
		{
			meetingLinesOfFloor[AvPxWaterCoverLines[w].floor].push_back((int)w);
		}

		// whether a place lies on a stretch (within 2 mm across it, along it)
		auto const onStretch = [](FloodSnow::SnowWallFoot const &foot, float x, float z) -> bool
		{
			float const ex = foot.bx - foot.ax, ez = foot.bz - foot.az;
			float const length = sqrtf(ex * ex + ez * ez);

			if (!(length > 1.0f))
			{
				return false;
			}

			float const along = ((x - foot.ax) * ex + (z - foot.az) * ez) / length;
			float const across = fabsf((x - foot.ax) * (-ez / length) + (z - foot.az) * (ex / length));

			return along >= -2.0f && along <= length + 2.0f && across <= 2.0f;
		};

		long long wallFeet = 0, coverCount = 0, meetingLeftOut = 0;

		AvPxSnowCutOutline.reserve(AvPxSnowCutRims.size());

		for (FloodSnow::SnowRimSeg const &r : AvPxSnowCutRims)
		{
			if (r.floor < 0 || r.floor >= source->floorCount)
			{
				continue;
			}

			// (a rim along a line where the water's two grounds meet: no end, left out)
			auto const meeting = meetingLinesOfFloor.find(r.floor);
			bool alongAMeetingLine = false;

			for (size_t k = 0; meeting != meetingLinesOfFloor.end() && k < meeting->second.size() && !alongAMeetingLine; k++)
			{
				alongAMeetingLine = onStretch(AvPxWaterCoverLines[(size_t)meeting->second[k]], 0.5f * (r.ax + r.bx), 0.5f * (r.az + r.bz));
			}

			if (alongAMeetingLine)
			{
				meetingLeftOut++;
				continue;
			}

			FloodSnowFloorView const &floorView = source->floors[r.floor];
			AvPxSnowOutlineSeg seg;

			seg.ax = r.ax;
			seg.az = r.az;
			seg.bx = r.bx;
			seg.bz = r.bz;
			seg.ay = FloodSnow::FloorPlaneY(floorView, r.ax, r.az);
			seg.by = FloodSnow::FloorPlaneY(floorView, r.bx, r.bz);
			seg.outX = r.outX;
			seg.outZ = r.outZ;
			seg.floor = r.floor;
			seg.kind = kAvPxOutlineFloorEnd;
			seg.wallHeight = 0.0f;

			if (coverKeys.count({ bits(r.ax), bits(r.az), bits(r.bx), bits(r.bz), r.floor }))
			{
				seg.kind = kAvPxOutlineCover;
				coverCount++;
			}
			else
			{
				// a wall foot of this floor that this end's middle lies on (within 2 mm across it, along it)
				float const mx = 0.5f * (r.ax + r.bx), mz = 0.5f * (r.az + r.bz);
				auto const own = wallsOfFloor.find(r.floor);

				if (own != wallsOfFloor.end())
				{
					for (int index : own->second)
					{
						FloodSnow::SnowWallFoot const &foot = area.walls[(size_t)index];

						if (onStretch(foot, mx, mz))
						{
							seg.kind = kAvPxOutlineWallFoot;
							seg.wallHeight = foot.height;
							wallFeet++;
							break;
						}
					}
				}
			}

			AvPxSnowCutOutline.push_back(seg);
		}

		LogString("AvPx snow cut: the outline: " + std::to_string(AvPxSnowCutOutline.size()) + " segments on their floors' planes, " + std::to_string(coverCount) + " cover edges, " + std::to_string(wallFeet) +
		          " with a wall's foot along them (of " + std::to_string(area.walls.size()) + " wall feet found, " + std::to_string(wallFeetRefused) + " past the cap), the rest floor ends with no same ground beyond; " +
		          std::to_string(meetingLeftOut) + " rims left out for lying where the water's two grounds meet (of " + std::to_string(AvPxWaterCoverLines.size()) + " such stretches)");
	}

	double const ms = 1000.0 * (double)(Platform_Ticks() - started) / (double)perSecond;

	LogString("AvPx snow cut: " + std::to_string(stats.cutFloors) + " of " + std::to_string(stats.floors) + " floors cut by " + std::to_string(stats.occluders) + " polygons above them (" +
	          std::to_string(stats.cuts) + " cuts, " + std::to_string(stats.pairsTested) + " floor-and-polygon pairs near), " + std::to_string(stats.pieces) + " pieces, " + std::to_string(stats.coverEdges) +
	          " cover edges, " + std::to_string(rimsTotal) + " rims in all; the ground: " + std::to_string(AvPxSnowCutCorners.size()) + " corners, " + std::to_string(AvPxSnowCutIndices.size() / 3) +
	          " triangles from " + std::to_string(mapsMade) + " maps, " + std::to_string(AvPxSnowCutSkirts.size()) + " skirts (steps of 5 mm to 45 cm, from the mesh's own open edges); caps: " + std::to_string(stats.refusedFloors) + " floors left whole (" + std::to_string(stats.refusedCorners) +
	          " for a piece's corners), " + std::to_string(stats.droppedPieces) + " slivers dropped, " + std::to_string(stats.noSnowFloors) + " floors given no snow (" + std::to_string(stats.refusedCandidates) + " past " + std::to_string(SnowArea::kMostCandidates) + " polygons over them, " + std::to_string(stats.refusedPieces) + " past " + std::to_string(SnowArea::kMostPiecesAFloor) + " pieces), " + std::to_string(stats.ignoredOccluders) + " polygons past the " + std::to_string(SnowArea::kMostUsed) + " largest of a floor ignored, " + std::to_string(cappedMaps) + " maps past the mesh's cap (" + std::to_string(AvPxSnowCutMostCorners()) +
	          " corners, " + std::to_string(AvPxSnowCutMostIndices()) + " indices), " + std::to_string(fine.refusedPieces) + " pieces past the cut's cap; made in " + std::to_string(ms) + " ms");

	// THE CELLS' TWO LISTS: the floors each cell takes with one ground (`list`: where a floor's end joins other ground) and every floor whose box meets it (`laid`:
	// the snow is laid from it with the cut). "laid only" is what the second list adds; "on one plane" counts those with another laid floor in the same cell
	// within the cut's seam height at the cell's middle, which the cut never cuts by each other (snow_area.h kSeamHeight): two coats may lie there
	LogString("AvPx snow cut: the cells: " + std::to_string(listedTotal) + " floors in cells with one ground, " + std::to_string(laidTotal) + " laid (every floor meeting a cell, " +
	          (laidTotal ? std::string("with the cut") : std::string("none: no exact cut")) + "), " + std::to_string(laidOnly) + " laid only, " + std::to_string(laidOnlyFlat) +
	          " of them on one plane with another laid floor in the cell (" + std::to_string(comparedPastCap) + " cells of more than " + std::to_string(kMostCompared) + " floors not compared)");

	// THE GRID, for a test that makes it finer (-rendersnowcutsize): what was made at this size, how long it took, and whether a cap was reached (then pieces were left coarse or not made, and the picture says less)
	LogString("AvPx snow cut: the grid is " + std::to_string((int)FloodSnow::Grid().cell) + " mm (the default is " + std::to_string((int)FloodSnow::kFineCell) + "): " + std::to_string(AvPxSnowCutCorners.size()) + " corners, " +
	          std::to_string(AvPxSnowCutIndices.size() / 3) + " triangles, built in " + std::to_string(ms) + " ms in all; caps " + std::to_string(AvPxSnowCutMostCorners()) + " corners and " + std::to_string(AvPxSnowCutMostIndices()) +
	          " indices (the cut's own " + std::to_string(FloodSnow::Grid().fineVertices) + " and " + std::to_string(FloodSnow::Grid().fineIndices) + "), the fine cut's cap " + (fine.refusedCorners ? "REACHED" : "not reached") + ", " +
	          std::to_string(fine.refusedPieces) + " pieces left uncut for passing " + std::to_string(FloodSnow::Grid().finePieces) + " pieces, " + std::to_string(fine.droppedPieces) + " pieces not made for the ground's caps; " +
	          std::to_string(fine.cutPieces) + " pieces cut fine into " + std::to_string(fine.madePieces) + ", " + std::to_string(fine.smoothPieces) + " left whole (every cell is cut in the exact way, for the pools' outline), " +
	          std::to_string(AvPxSnowCutIndices.size()) + " indices of the cap " + std::to_string(AvPxSnowCutMostIndices()));

	// (the cut's parts, the start's measure: THE CUT'S PARTS, TIMED, above)
	auto const msOf = [perSecond](int64_t ticks) { return std::to_string((double)ticks * 1000.0 / (double)(perSecond > 0 ? perSecond : 1)); };

	LogString("AvPx snow cut: its parts, ms: the covered pieces shared out to the water's sheets " + msOf(splitTicks) + ", the first sheet's ground " + msOf(firstGroundTicks) +
	          ", the later sheets' grounds " + msOf(laterGroundTicks) + " (" + std::to_string(laterGroundsBuilt) + " built" +
	          (laterGroundsNotBuilt > 0 ? ", " + std::to_string(laterGroundsNotBuilt) + " not built: the one surface draws every floor" : std::string()) + "); the one water surface says its own time");
	// THE EDGES FROM THE MESH ITSELF (flood_snow_view.h: the weld across floors, JoinSteps, SetOutlineDistances): what was joined, and the outline every corner's v
	// is measured to. The torn seams' count (flood_snow_draw.cpp) and the probe's hanging edges say what is left
	LogString("AvPx snow cut: the mesh's own edges: " + std::to_string(fine.weldedAcrossFloors) + " corners made one across floors at a seam (and " + std::to_string(fine.weldedWithinMm) +
	          " of one floor within 1 mm), " + std::to_string(fine.stepCorners) +
	          " corners given across a step and " + std::to_string(fine.stepSkirts) + " skirts up the steps (5 mm to 45 cm), " + std::to_string(fine.stepsCapped) + " left for the caps; " + std::to_string(fine.stitchedEdges) + " open edges stitched to the one lying on them at the end; the outline: " +
	          std::to_string(fine.outlineEdges) + " open edges (" + std::to_string((long long)(fine.outlineMm / 1000.0)) + " m), every corner's v measured to them, the snow on them lying on its floor; " +
	          std::to_string(fine.wallFootEdges) + " open edges at the foot of a wall " + std::to_string((int)FloodSnow::kWallHidesSnowFrom) + " mm or taller keep the snow's height (" +
	          (AvPxSnowWallFoot_Keep() ? "-rendersnowwallfoot=keep" : "-rendersnowwallfoot=end: none kept") + ")");

	// THE ROCK, MEASURED (flood_snow_view.h SnowFineStats says what each count is): whether the rock's corners lie off their own faces as they are made (the
	// plane read at a place outside the face, or a face that is no plane), or are moved off them later, or triangles join a rock's face to something else
	// across the air; with the worst few of each, so a run can go and look
	LogString("AvPx snow cut: the rock, measured: " + std::to_string(fine.rockCorners) + " corners made on rock faces, " + std::to_string(fine.rockOffMade) + " of them more than " +
	          std::to_string((int)FloodSnow::kRockOffMm) + " mm above or below their own face as made, " + std::to_string(fine.rockOffAtEnd) + " in the finished mesh; " +
	          std::to_string(fine.rockSpanTriangles) + " triangles reach from a rock's corner to another floor's or a later pass's over more than " + std::to_string((int)FloodSnow::kRockSpanMm) + " mm of height");

	for (int k = 0; k < FloodSnow::SnowFineStats::kRockWorst; k++)
	{
		for (int which = 0; which < 2; which++)
		{
			float const *const row = which == 0 ? fine.rockMadeWorst[k] : fine.rockEndWorst[k];

			if (row[0] > 0.0f)
			{
				LogString(std::string("AvPx snow cut: a rock corner off its face ") + (which == 0 ? "as made" : "in the finished mesh") + ": " + std::to_string((int)row[0]) + " mm, floor " +
				          std::to_string((int)row[1]) + ", at " + std::to_string((int)row[2]) + " " + std::to_string((int)row[3]) + " " + std::to_string((int)row[4]) + ", its face from y " +
				          std::to_string((int)row[5]) + " (highest) to " + std::to_string((int)row[6]) + " (lowest)");
			}
		}

		float const *const span = fine.rockSpanWorst[k];

		if (span[0] > 0.0f)
		{
			LogString("AvPx snow cut: a triangle off a rock's face: " + std::to_string((int)span[0]) + " mm of height, corners " + std::to_string((int)span[1]) + " " + std::to_string((int)span[2]) + " " +
			          std::to_string((int)span[3]) + ", " + std::to_string((int)span[4]) + " " + std::to_string((int)span[5]) + " " + std::to_string((int)span[6]) + ", " + std::to_string((int)span[7]) + " " +
			          std::to_string((int)span[8]) + " " + std::to_string((int)span[9]));
		}
	}

	// THE WINDING, for the snow's culling (snow_cover.h AvPxSnowCull_Mode): the skirts of the steps are made facing the low side (flood_snow_view.h JoinSteps), and the level's own up-facing floors are
	// counted by how they turn seen from above (the cut's pieces always turn positive), so a run says whether the ground is wound as the level's own floors are
	{
		long long positive = 0, negative = 0;

		for (int f = 0; f < source->floorCount; f++)
		{
			FloodSnowFloorView const &floor = source->floors[f];

			if (floor.corners < 3 || floor.corners > kFloodSnowMostCorners || !FloodSnow::FloorFacesUp(floor))
			{
				continue;
			}

			double turn = 0.0;

			for (int c = 0; c < floor.corners; c++)
			{
				int const d = (c + 1) % floor.corners;

				turn += (double)floor.x[c] * (double)floor.z[d] - (double)floor.x[d] * (double)floor.z[c];
			}

			positive += turn > 0.0 ? 1 : 0;
			negative += turn < 0.0 ? 1 : 0;
		}

		LogString("AvPx snow culling: " + std::to_string(fine.stepSkirts) + " skirts of steps made with their front toward the low side; the level's up-facing floors turn " + std::to_string(positive) +
		          " positive and " + std::to_string(negative) + " negative seen from above (the cut's pieces all turn positive)");
	}

	MakeStreamLips(source);
	TellSnowBreaks();
}

// THE BREAKS IN THE SNOW'S MESH, COUNTED AND TOLD APART (the aim: no break anywhere; a break is where the mesh opens where the cut's
// area does not end). Every open edge of the ground made (an edge of one triangle only) is held against the cut's own outline (AvPxSnowCutOutline: the
// floors' ends, the cover edges, the wall feet): one lying on a segment of it (both ends within kOnOutline seen from above) is where the snow really ends;
// any other is a break. Each break is told apart twice, once, at load (a log only):
//   WHERE it lies: on a 1 m cell's side, on the 250 mm grid, on a square's diagonal (both ends on the grid, as far across as along), or elsewhere;
//   WHAT IS ACROSS it: another open edge with both ends on its ends seen from above (a PAIR: by the larger height gap at the ends, up to kSeamHeight, up to
//   kRimDrop, more), another open edge lying along part of it (ALONG: a T-join left open), or none (ALONE: then what lies kProbeOut outside its middle,
//   away from its triangle: a floor HIGHER (a rise or a wall's foot the outline doesn't list), a floor LOWER within kRimDrop (a step down with no edge
//   across), or nothing within kRimDrop (a drop the outline doesn't list)).
// Then the nearest to the probe's place when it is set (-rendersnowprobe), else the longest, up to 12, each with its ends and its two kinds.
static void TellSnowBreaks()
{
	static const float kOnOutline = 2.0f;   // mm
	static const float kOnLine = 1.0f;      // mm: seen from above, a corner this near another edge lies on it
	static const float kCell = 1000.0f;     // mm: the squares the edges are listed in
	static const float kProbeOut = 100.0f;  // mm: how far outside an alone break the ground is looked for

	// (a water level has no cut's ground, so no break in it: the one water surface is its water, and the cut's ground is the snow's)
	if (AvPxCardWater_On())
	{
		LogString("AvPx snow breaks: none on a water level (the cut's ground is the snow's; the water is the one surface)");
		return;
	}

	FloodSnowSource const *const source = FloodSnow_Source();
	FloodSnow::SnowMesh mesh;
	mesh.corners = AvPxSnowCutCorners;
	mesh.indices = AvPxSnowCutIndices;

	std::vector<FloodSnow::SnowOpenEdge> open;
	FloodSnow::FindOpenEdges(mesh, &open);

	auto const keyOf = [](int cx, int cz) -> uint64_t { return ((uint64_t)(uint32_t)cx << 32) | (uint64_t)(uint32_t)cz; };
	auto const listInto = [&keyOf](std::unordered_map<uint64_t, std::vector<size_t> > &by, size_t item, float x0, float z0, float x1, float z1, float grow)
	{
		int const cx0 = (int)floorf((fminf(x0, x1) - grow) / kCell), cx1 = (int)floorf((fmaxf(x0, x1) + grow) / kCell);
		int const cz0 = (int)floorf((fminf(z0, z1) - grow) / kCell), cz1 = (int)floorf((fmaxf(z0, z1) + grow) / kCell);

		for (int cz = cz0; cz <= cz1 && (cz1 - cz0) < 4096; cz++)
		{
			for (int cx = cx0; cx <= cx1 && (cx1 - cx0) < 4096; cx++)
			{
				by[keyOf(cx, cz)].push_back(item);
			}
		}
	};

	std::unordered_map<uint64_t, std::vector<size_t> > outlineBy, openBy, meetingBy;   // (meetingBy: the lines where the water's two grounds meet, AvPxWaterCoverLines)

	for (size_t k = 0; k < AvPxWaterCoverLines.size(); k++)
	{
		FloodSnow::SnowWallFoot const &s = AvPxWaterCoverLines[k];
		listInto(meetingBy, k, s.ax, s.az, s.bx, s.bz, kOnOutline);
	}

	for (size_t k = 0; k < AvPxSnowCutOutline.size(); k++)
	{
		AvPxSnowOutlineSeg const &s = AvPxSnowCutOutline[k];
		listInto(outlineBy, k, s.ax, s.az, s.bx, s.bz, kOnOutline);
	}

	for (size_t i = 0; i < open.size(); i++)
	{
		FloodSnowCorner const &a = mesh.corners[open[i].a], &b = mesh.corners[open[i].b];
		listInto(openBy, i, a.x, a.z, b.x, b.z, kOnLine);
	}

	// the floors' boxes seen from above, for what lies outside an alone break
	std::vector<std::array<float, 4> > floorBox;

	for (int f = 0; source && f < source->floorCount; f++)
	{
		FloodSnowFloorView const &fl = source->floors[f];
		std::array<float, 4> box = { 1e30f, 1e30f, -1e30f, -1e30f };

		for (int c = 0; c < fl.corners && c < kFloodSnowMostCorners; c++)
		{
			box[0] = fminf(box[0], (float)fl.x[c]);
			box[1] = fminf(box[1], (float)fl.z[c]);
			box[2] = fmaxf(box[2], (float)fl.x[c]);
			box[3] = fmaxf(box[3], (float)fl.z[c]);
		}

		floorBox.push_back(box);
	}

	auto const onGrid = [](float v, float step) -> bool { return fabsf(v - step * roundf(v / step)) <= kOnLine; };

	enum { kOnCellSide, kOnGridLine, kOnDiagonal, kElsewhere, kWheres };
	enum { kPairSeam, kPairStep, kPairFar, kAlongSeam, kAlongStep, kAloneHigher, kAloneStepDown, kAloneDrop, kAloneNoFloor, kAcrosses };
	char const *const whereName[kWheres] = { "on a 1 m cell's side", "on the 250 mm grid", "on a square's diagonal", "elsewhere" };
	char const *const acrossName[kAcrosses] = { "a pair within 5 mm in height", "a pair 5 mm to 45 cm apart (a step with no skirt)", "a pair over 45 cm apart",
		"along part of another open edge within 5 mm in height (a T-join left open)", "along part of another open edge over 5 mm apart in height (a T-join across a step)", "alone, higher ground outside (a rise the outline doesn't list)",
		"alone, ground up to 45 cm lower outside (a step down with no edge across)", "alone, nothing within 45 cm below outside (a drop the outline doesn't list)",
		"alone, its triangle unreadable" };
	long long whereCount[kWheres] = {}, acrossCount[kAcrosses] = {};
	double whereMm[kWheres] = {}, acrossMm[kAcrosses] = {};

	struct Break
	{
		float score;   // the distance to the probe's place (when set), else minus the length: the smallest first
		size_t edge;
		int where, across;
		float gap;     // mm: the pair's larger height gap at its ends, or the height gap where the other edge lies along it
	};

	std::vector<Break> breaks;
	long long onOutline = 0, upright = 0, onMeeting = 0;
	double breakMm = 0.0;
	bool const probing = AvPxSnowProbe().set;

	for (size_t i = 0; i < open.size(); i++)
	{
		FloodSnowCorner const &a = mesh.corners[open[i].a], &b = mesh.corners[open[i].b];
		float const length = sqrtf((b.x - a.x) * (b.x - a.x) + (b.z - a.z) * (b.z - a.z));
		bool on = false;
		auto const list = outlineBy.find(keyOf((int)floorf(a.x / kCell), (int)floorf(a.z / kCell)));

		if (list != outlineBy.end())
		{
			for (size_t const k : list->second)
			{
				AvPxSnowOutlineSeg const &s = AvPxSnowCutOutline[k];

				if (FloodSnow::DistanceToSegment(a.x, a.z, s.ax, s.az, s.bx, s.bz) <= kOnOutline && FloodSnow::DistanceToSegment(b.x, b.z, s.ax, s.az, s.bx, s.bz) <= kOnOutline)
				{
					on = true;
					break;
				}
			}
		}

		if (on)
		{
			onOutline++;
			continue;
		}

		// WATER UNDER COVER: an open edge along a line where the water's two grounds meet is where this ground hands over to the other one: no break, counted apart
		auto const meeting = meetingBy.find(keyOf((int)floorf(a.x / kCell), (int)floorf(a.z / kCell)));

		for (size_t k = 0; meeting != meetingBy.end() && k < meeting->second.size() && !on; k++)
		{
			FloodSnow::SnowWallFoot const &s = AvPxWaterCoverLines[meeting->second[k]];

			on = FloodSnow::DistanceToSegment(a.x, a.z, s.ax, s.az, s.bx, s.bz) <= kOnOutline && FloodSnow::DistanceToSegment(b.x, b.z, s.ax, s.az, s.bx, s.bz) <= kOnOutline;
		}

		if (on)
		{
			onMeeting++;
			continue;
		}

		if (length < 0.5f)
		{
			upright++;
			continue;
		}

		// WHERE
		int where = kElsewhere;

		if ((fabsf(a.x - b.x) <= kOnLine && onGrid(a.x, 1000.0f)) || (fabsf(a.z - b.z) <= kOnLine && onGrid(a.z, 1000.0f)))
		{
			where = kOnCellSide;
		}
		else if ((fabsf(a.x - b.x) <= kOnLine && onGrid(a.x, 250.0f)) || (fabsf(a.z - b.z) <= kOnLine && onGrid(a.z, 250.0f)))
		{
			where = kOnGridLine;
		}
		else if (onGrid(a.x, 250.0f) && onGrid(a.z, 250.0f) && onGrid(b.x, 250.0f) && onGrid(b.z, 250.0f) && fabsf(fabsf(b.x - a.x) - fabsf(b.z - a.z)) <= 2.0f * kOnLine)
		{
			where = kOnDiagonal;
		}

		// WHAT IS ACROSS: a pair first, then an edge lying along part of it
		int across = -1;
		float gap = 0.0f;
		auto const nearby = openBy.find(keyOf((int)floorf(a.x / kCell), (int)floorf(a.z / kCell)));
		auto const samePlace = [&mesh](uint32_t p, uint32_t q) -> bool
		{
			float const dx = mesh.corners[p].x - mesh.corners[q].x, dz = mesh.corners[p].z - mesh.corners[q].z;
			return dx * dx + dz * dz <= kOnLine * kOnLine;
		};

		if (nearby != openBy.end())
		{
			for (size_t const j : nearby->second)
			{
				if (j == i)
				{
					continue;
				}

				bool const straight = samePlace(open[j].a, open[i].a) && samePlace(open[j].b, open[i].b);
				bool const turned = !straight && samePlace(open[j].a, open[i].b) && samePlace(open[j].b, open[i].a);

				if (straight || turned)
				{
					float const gapA = fabsf(mesh.corners[turned ? open[j].b : open[j].a].y - a.y), gapB = fabsf(mesh.corners[turned ? open[j].a : open[j].b].y - b.y);
					gap = fmaxf(gapA, gapB);
					across = gap <= FloodSnow::kSeamHeight ? kPairSeam : (gap <= FloodSnow::kRimDrop ? kPairStep : kPairFar);
					break;
				}
			}

			for (size_t const j : nearby->second)
			{
				if (across >= 0)
				{
					break;
				}

				if (j == i)
				{
					continue;
				}

				// an end of the other edge on this one (more than 1 mm from its ends), or an end of this one on the other
				for (uint32_t const end : { open[j].a, open[j].b })
				{
					FloodSnowCorner const &p = mesh.corners[end];
					float const ex = b.x - a.x, ez = b.z - a.z, along = ((p.x - a.x) * ex + (p.z - a.z) * ez) / (length * length);

					if (along * length > 1.0f && (1.0f - along) * length > 1.0f && FloodSnow::DistanceToSegment(p.x, p.z, a.x, a.z, b.x, b.z) <= kOnLine)
					{
						gap = fabsf(p.y - (a.y + along * (b.y - a.y)));
						across = gap <= FloodSnow::kSeamHeight ? kAlongSeam : kAlongStep;
						break;
					}
				}
			}
		}

		// ALONE: what lies outside its middle, away from its triangle
		if (across < 0)
		{
			size_t const t = open[i].triangle;
			uint32_t third = 0;
			bool found = false;

			for (size_t k = 0; k < 3 && t + k < mesh.indices.size(); k++)
			{
				uint32_t const id = mesh.indices[t + k];

				if (id != open[i].a && id != open[i].b && id < mesh.corners.size())
				{
					third = id;
					found = true;
				}
			}

			across = kAloneNoFloor;

			if (found && length > 0.0f)
			{
				float const mx = 0.5f * (a.x + b.x), mz = 0.5f * (a.z + b.z), my = 0.5f * (a.y + b.y);
				float ox = -(b.z - a.z) / length, oz = (b.x - a.x) / length;

				if (ox * (mesh.corners[third].x - mx) + oz * (mesh.corners[third].z - mz) > 0.0f)
				{
					ox = -ox;
					oz = -oz;
				}

				float const px = mx + ox * kProbeOut, pz = mz + oz * kProbeOut;
				bool higher = false, lower = false;

				for (int f = 0; source && f < source->floorCount && !higher; f++)
				{
					std::array<float, 4> const &box = floorBox[(size_t)f];

					if (px < box[0] || px > box[2] || pz < box[1] || pz > box[3] || !FloodSnow::FloorFacesUp(source->floors[f]) || !FloodSnow::PointInFloor(source->floors[f], px, pz))
					{
						continue;
					}

					float const below = FloodSnow::FloorPlaneY(source->floors[f], px, pz) - my;   // + : that floor lies lower (y grows down)
					higher = higher || below < -FloodSnow::kSeamHeight;
					lower = lower || (below >= -FloodSnow::kSeamHeight && below <= FloodSnow::kRimDrop);
				}

				across = higher ? kAloneHigher : (lower ? kAloneStepDown : kAloneDrop);
			}
		}

		whereCount[where]++;
		whereMm[where] += (double)length;
		acrossCount[across]++;
		acrossMm[across] += (double)length;
		breakMm += (double)length;
		float const dx = 0.5f * (a.x + b.x) - AvPxSnowProbe().x, dz = 0.5f * (a.z + b.z) - AvPxSnowProbe().z;
		breaks.push_back({ probing ? sqrtf(dx * dx + dz * dz) : -length, i, where, across, gap });
	}

	// WHAT CAN SHOW (asked: count only what can show): every open edge lies at lift 0 on its floor (SetOutlineDistances), so none opens onto a back face;
	// a break shows only where its two sides lie more than kSeamHeight apart in height: a step with no skirt, or a T-join across a step. The rest is below sight
	long long const canShow = acrossCount[kPairStep] + acrossCount[kAlongStep];
	double const canShowMm = acrossMm[kPairStep] + acrossMm[kAlongStep];
	LogString("AvPx snow breaks: " + std::to_string(canShow) + " THAT CAN SHOW (" + std::to_string((long long)canShowMm) + " mm: two sides over " + std::to_string((int)FloodSnow::kSeamHeight) +
	          " mm apart in height; the aim is none); of " + std::to_string(open.size()) + " open edges in the ground, " + std::to_string(onOutline) + " on the cut's outline (where the snow ends), " + std::to_string(onMeeting) + " where the water's two grounds meet, " +
	          std::to_string(breaks.size()) + " off it (" + std::to_string((long long)breakMm) + " mm in all, the rest below sight), " + std::to_string(upright) + " standing straight up (a corner pair at one place)");

	std::string where = "AvPx snow breaks, where:", across = "AvPx snow breaks, what is across:";

	for (int k = 0; k < kWheres; k++)
	{
		where += std::string(k ? ";" : "") + " " + std::to_string(whereCount[k]) + " (" + std::to_string((long long)(whereMm[k] / 1000.0)) + " m) " + whereName[k];
	}

	for (int k = 0; k < kAcrosses; k++)
	{
		across += std::string(k ? ";" : "") + " " + std::to_string(acrossCount[k]) + " (" + std::to_string((long long)(acrossMm[k] / 1000.0)) + " m) " + acrossName[k];
	}

	LogString(where);
	LogString(across);

	size_t const shown = breaks.size() < 12 ? breaks.size() : 12;
	std::partial_sort(breaks.begin(), breaks.begin() + (std::ptrdiff_t)shown, breaks.end(), [](Break const &l, Break const &r) { return l.score < r.score; });

	for (size_t k = 0; k < shown; k++)
	{
		FloodSnowCorner const &a = mesh.corners[open[breaks[k].edge].a], &b = mesh.corners[open[breaks[k].edge].b];
		LogString(std::string("AvPx snow breaks: ") + (probing ? "near the probe: " : "the longest: ") + std::to_string((int)a.x) + " " + std::to_string((int)a.y) + " " +
		          std::to_string((int)a.z) + " to " + std::to_string((int)b.x) + " " + std::to_string((int)b.y) + " " + std::to_string((int)b.z) + " (" +
		          std::to_string((int)sqrtf((b.x - a.x) * (b.x - a.x) + (b.z - a.z) * (b.z - a.z))) + " mm), " + whereName[breaks[k].where] + ", " +
		          acrossName[breaks[k].across] + (breaks[k].across <= kAlongStep ? " (gap " + std::to_string((int)breaks[k].gap) + " mm)" : std::string()));
	}
}

// THE DOORS COUNTED (avpx_rain_roofs.h): asked once for the run, by the game's launch word or by the editor
bool &AvPxRainDoors_CountAsked()
{
	static bool asked = false;
	return asked;
}

// THE LIST AS WELL (avpx_rain_roofs.h): asked once for the run, by the game's launch word or by the editor
bool &AvPxRainDoors_ListAsked()
{
	static bool asked = false;
	return asked;
}

namespace
{
	// A sum of whole numbers, in their order, the same on every machine and in both programs (FNV-1a over each number's eight bytes, low first)
	struct DoorSum
	{
		unsigned long long value = 1469598103934665603ULL;

		void Add(long long number)
		{
			unsigned long long const bits = (unsigned long long)number;

			for (int b = 0; b < 8; b++)
			{
				value ^= (bits >> (8 * b)) & 0xFFu;
				value *= 1099511628211ULL;
			}
		}

		std::string Hex() const
		{
			char text[24];

			snprintf(text, sizeof(text), "%016llx", value);
			return text;
		}
	};

	// One polygon's corners and its door number into a sum, the corner count first
	void AddPolygon(DoorSum *sum, AlienWaysPolygon const &p)
	{
		sum->Add(p.corners);
		sum->Add(p.door);

		for (int k = 0; k < p.corners && k < kAlienWaysMostCorners; k++)
		{
			sum->Add((long long)p.x[k]);
			sum->Add((long long)p.y[k]);
			sum->Add((long long)p.z[k]);
		}
	}
}

void AvPxRainDoors_TellCounts()
{
	std::vector<AlienWaysPolygon> polygons;
	std::vector<AlienWaysRange> ranges;
	std::vector<AlienWaysLevelDoor> doors;
	AlienWaysLevelCounts counts;
	char const *const why = AlienWaysLevel_List(&polygons, &ranges, &doors, &counts);

	if (why)
	{
		LogString(std::string("AvPx doors count: the level's polygons can't be listed (") + why + "), so nothing is counted");
		return;
	}

	int withMorph = 0;

	for (size_t d = 0; d < doors.size(); d++)
	{
		int openShape = -1, shutShape = -1;
		std::vector<bool> moving;
		bool const morph = AvPxRainDoors_MovingPolygonsOf(doors[d].module, &openShape, &shutShape, &moving);
		long long movingFaces = 0;
		std::vector<AlienWaysPolygon> shut;
		DoorSum sum;
		long long corners = 0;

		withMorph += morph ? 1 : 0;

		for (bool const one : moving)
		{
			movingFaces += one ? 1 : 0;
		}

		if (morph)
		{
			AlienWaysLevel_ModuleShapePolygons(doors[d].module, shutShape, nullptr, &shut);
		}

		for (AlienWaysPolygon const &p : shut)
		{
			AddPolygon(&sum, p);
			corners += p.corners;
		}

		LogString("AvPx doors count: door " + std::to_string(d + 1) + " of " + std::to_string(doors.size()) + ": module " + std::to_string(doors[d].module) + ", morph control "
		          + (morph ? "yes" : "no") + ", open shape " + std::to_string(openShape) + ", shut shape " + std::to_string(shutShape) + ", " + std::to_string(movingFaces)
		          + " moving faces, shut: " + std::to_string(shut.size()) + " polygons, " + std::to_string(corners) + " corners, sum " + sum.Hex());
	}

	// the level as the sky sees it, its doors shut (AvPxRain_BuildRoofs made it just before)
	std::vector<AlienWaysPolygon> const &shutLevel = AvPxSkyLevelPolygons();
	DoorSum levelSum;
	unsigned long long anyOrder = 0;   // each polygon's own sum, added: the same for the same polygons in any order
	long long levelCorners = 0;

	for (AlienWaysPolygon const &p : shutLevel)
	{
		DoorSum one;

		AddPolygon(&levelSum, p);
		AddPolygon(&one, p);
		anyOrder += one.value;
		levelCorners += p.corners;
	}

	char anyOrderText[24];

	snprintf(anyOrderText, sizeof(anyOrderText), "%016llx", anyOrder);

	// the real modules' boxes, in the module array's order (as AddEveryModuleToTheWeather takes each)
	DoorSum boxSum;
	int boxes = 0;
	MODULE **const modules = MainSceneArray[0] ? MainSceneArray[0]->sm_marray : 0;

	for (int place = 1; modules && modules[0] && modules[place]; place++)
	{
		MODULE const *const module = modules[place];

		if (module->m_type != mtype_module || (module->m_flags & m_flag_infinite))
		{
			continue;
		}

		boxes++;
		boxSum.Add(place);
		boxSum.Add((long long)module->m_world.vx + module->m_minx);
		boxSum.Add((long long)module->m_world.vy + module->m_miny);
		boxSum.Add((long long)module->m_world.vz + module->m_minz);
		boxSum.Add((long long)module->m_world.vx + module->m_maxx);
		boxSum.Add((long long)module->m_world.vy + module->m_maxy);
		boxSum.Add((long long)module->m_world.vz + module->m_maxz);
	}

	LogString("AvPx doors count: the level: " + std::to_string(doors.size()) + " doors, " + std::to_string(withMorph) + " with a morph control; as the sky sees it, its doors shut: "
	          + std::to_string(shutLevel.size()) + " polygons, " + std::to_string(levelCorners) + " corners, sum " + levelSum.Hex() + " (in any order " + anyOrderText + "); " + std::to_string(boxes)
	          + " real modules, boxes sum " + boxSum.Hex() + "; " + std::to_string(AvPxRainModuleCount) + " raining modules (" + std::to_string(AvPxRainModulesByRecord)
	          + " by the level's records); the sky " + (AvPxRainSkyKnown ? "at y " + std::to_string(AvPxRainSky) : std::string("not worked out")));

	// THE LIST ITSELF, when it is asked as well: every polygon the sums above were made from, in their order, one line each, with its door number and its corners. Two runs
	// whose sums differ are then told apart polygon by polygon: a diff of their two logs names the polygons that differ, and their corners say where they are
	if (AvPxRainDoors_ListAsked())
	{
		for (size_t i = 0; i < shutLevel.size(); i++)
		{
			AlienWaysPolygon const &p = shutLevel[i];
			std::string line = "AvPx doors list: polygon " + std::to_string(i + 1) + " of " + std::to_string(shutLevel.size()) + ": door " + std::to_string(p.door) + ", "
			                   + std::to_string(p.corners) + " corners:";

			for (int k = 0; k < p.corners && k < kAlienWaysMostCorners; k++)
			{
				line += " (" + std::to_string(p.x[k]) + ", " + std::to_string(p.y[k]) + ", " + std::to_string(p.z[k]) + ")";
			}

			LogString(line);
		}
	}
}
