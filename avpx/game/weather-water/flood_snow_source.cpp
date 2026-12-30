// flood_snow_source.cpp: where the flood and snow layers get their maps. Written 2026-12-22 for the AvP port (the rain and snow proof of concept).
//
// It reads the build-up maps (avpx_weather_buildup.h: filled while it rains or snows) and hands the renderer a plain view of them (flood_snow_view.h), after
// checking that each array holds every cell it claims to (a level is hostile input). The maps are read here, never written.
#include "3dc.h"
#include "inline.h"
#include "logstring.h"
#include "flood_snow_view.h"
#include "avpx_weather_buildup.h"
#include "sky_volumes.h"
#include "snow_area.h"

#include <string>
#include <vector>

namespace
{
	std::vector<FloodSnowModuleView> views;
	std::vector<FloodSnowEdgeView> edgeViews;
	std::vector<FloodSnowFloorView> floorViews;
	std::vector<FloodSnowWallView> wallViews;
	FloodSnowTrailView trailView;

	std::vector<FloodSnowDoorBoxView> doorBoxViews;
	FloodSnowListKey wallsKey;      // the wall list the views were copied from (the walls are made once a level, so they are copied again only for a new list)
	FloodSnowListKey doorBoxesKey;  // and the doorways' boxes the same way
	FloodSnowSource source;
}

const FloodSnowSource *FloodSnow_Source()
{
	source.count = 0;
	source.modules = nullptr;
	source.edgeCount = 0;
	source.edges = nullptr;
	source.floorCount = 0;
	source.floors = nullptr;
	source.wallCount = 0;
	source.walls = nullptr;
	source.trail = nullptr;
	source.skyVolumes = nullptr;
	source.skyVolumeCorners = 0;
	source.waterSurface = nullptr;
	source.waterSurfaceCorners = 0;
	source.waterSurfaceIndices = nullptr;
	source.waterSurfaceIndexCount = 0;
	source.waterSurfaceRecords = nullptr;
	source.cutGround = nullptr;
	source.cutGroundCorners = 0;
	source.cutGroundIndices = nullptr;
	source.cutGroundIndexCount = 0;
	source.doorBoxCount = 0;
	source.doorBoxes = nullptr;
	source.flood = false;
	source.snow = false;

	if (AvPxBuildUpModules.empty() || AvPxBuildUpLayers == 0)
	{
		return nullptr;
	}

	const size_t count = AvPxBuildUpModules.size() < (size_t)kFloodSnowMostModules ? AvPxBuildUpModules.size() : (size_t)kFloodSnowMostModules;
	views.clear();

	for (size_t i = 0; i < count; i++)
	{
		const AvPxBuildUpModule &m = AvPxBuildUpModules[i];
		const size_t cells = (size_t)(m.cellsX > 0 ? m.cellsX : 0) * (size_t)(m.cellsZ > 0 ? m.cellsZ : 0);
		FloodSnowModuleView v;

		v.module = m.module;
		v.cellsX = m.cellsX;
		v.cellsZ = m.cellsZ;
		v.originX = m.originX;
		v.originZ = m.originZ;
		v.cellSize = m.cellSize;
		v.version = m.version;

		// each array has to hold every cell, or the module is passed over
		const bool whole = cells > 0 && m.floor.size() >= cells && m.open.size() >= cells && m.water.size() >= cells && m.snow.size() >= cells;
		v.water = whole ? m.water.data() : nullptr;
		v.snow = whole ? m.snow.data() : nullptr;
		v.open = whole ? m.open.data() : nullptr;
		const bool fineWhole = whole && m.fine >= 1 && m.fine <= 8 && m.openFine.size() == cells * (size_t)(m.fine * m.fine);
		v.fine = fineWhole ? m.fine : 0;
		v.openFine = fineWhole ? m.openFine.data() : nullptr;
		v.openTaper = fineWhole && m.openTaper.size() == m.openFine.size() ? m.openTaper.data() : nullptr;
		v.floor = whole ? m.floor.data() : nullptr;
		const bool underWhole = whole && m.under.size() == cells && m.underY.size() == cells;
		v.under = underWhole ? m.under.data() : nullptr;
		v.underY = underWhole ? m.underY.data() : nullptr;
		views.push_back(v);
	}

	floorViews.clear();

	for (size_t i = 0; i < AvPxBuildUpFloors.size() && i < (size_t)kFloodSnowMostFloors; i++)
	{
		const AvPxBuildUpFloor &f = AvPxBuildUpFloors[i];
		FloodSnowFloorView v;

		v.module = f.module;
		v.corners = f.corners;
		v.faceX = f.faceX;
		v.faceY = f.faceY;
		v.faceZ = f.faceZ;

		for (int k = 0; k < kFloodSnowMostCorners; k++)
		{
			v.x[k] = f.x[k];
			v.y[k] = f.y[k];
			v.z[k] = f.z[k];
		}

		floorViews.push_back(v);
	}

	// THE ROCK (ours, 2026-12-23): its faces go in after the build-up's floors, as floors of the cut and the ground, with module -1 (in no map's cells: a cell's
	// ground is always one of the build-up's floors, and a rock is never one). Past the floors' cap the rest are left out, counted
	size_t rocksTaken = 0;

	for (size_t i = 0; i < AvPxBuildUpRocks.size() && floorViews.size() < (size_t)kFloodSnowMostFloors; i++)
	{
		const AvPxBuildUpRock &r = AvPxBuildUpRocks[i];
		FloodSnowFloorView v;

		v.module = -1;
		v.corners = r.corners;
		v.faceX = r.faceX;
		v.faceY = r.faceY;
		v.faceZ = r.faceZ;

		for (int k = 0; k < kFloodSnowMostCorners; k++)
		{
			v.x[k] = r.x[k];
			v.y[k] = r.y[k];
			v.z[k] = r.z[k];
		}

		floorViews.push_back(v);
		rocksTaken++;
	}

	// (said once a level: the rocks are made once, and this view is made again every time it is asked for)
	static const AvPxBuildUpRock *saidFor = nullptr;

	if (AvPxBuildUpRocks.size() > rocksTaken && saidFor != AvPxBuildUpRocks.data())
	{
		saidFor = AvPxBuildUpRocks.data();
		LogString("AvPx snow: " + std::to_string(AvPxBuildUpRocks.size() - rocksTaken) + " rock faces left out of the cut's floors, as the floors' cap of " + std::to_string(kFloodSnowMostFloors) + " is reached");
	}

	edgeViews.clear();

	for (size_t i = 0; i < AvPxBuildUpLips.size() && edgeViews.size() < (size_t)kFloodSnowMostEdges; i++)
	{
		const AvPxBuildUpLip &l = AvPxBuildUpLips[i];
		FloodSnowEdgeView e;

		e.module = l.module;
		e.x = l.x;
		e.z = l.z;
		e.nx = l.nx;
		e.nz = l.nz;
		e.width = l.width;
		e.lipY = l.y;
		e.footY = l.footY;
		e.flush = l.flush;
		e.flow = l.flow;
		edgeViews.push_back(e);
	}

	// the walls: each corner count checked, every place copied as it is (a level is hostile input: past the cap, the rest are left out)
	if (!FloodSnow_CopyHolds(wallsKey, AvPxBuildUpLevel, AvPxBuildUpWalls.data(), AvPxBuildUpWalls.size()))
	{
		wallViews.clear();

		for (size_t i = 0; i < AvPxBuildUpWalls.size() && wallViews.size() < (size_t)kFloodSnowMostWalls; i++)
		{
			const AvPxBuildUpWall &w = AvPxBuildUpWalls[i];

			if (w.corners < 3 || w.corners > kFloodSnowMostCorners)
			{
				continue;
			}

			FloodSnowWallView v;
			v.corners = w.corners;
			v.outX = w.outX;
			v.outZ = w.outZ;
			v.windward = w.windward;
			v.topY = w.topY;
			v.topLip = w.topLip;

			for (int k = 0; k < kFloodSnowMostCorners; k++)
			{
				v.x[k] = w.x[k];
				v.y[k] = w.y[k];
				v.z[k] = w.z[k];
				v.footY[k] = w.footY[k];
				v.mapU[k] = w.mapU[k];
				v.mapV[k] = w.mapV[k];
			}

			wallViews.push_back(v);
		}

		wallsKey.level = AvPxBuildUpLevel;
		wallsKey.address = AvPxBuildUpWalls.data();
		wallsKey.length = AvPxBuildUpWalls.size();
		wallsKey.made = true;
	}

	source.count = (int)views.size();
	source.modules = views.data();
	source.edgeCount = (int)edgeViews.size();
	source.edges = edgeViews.data();
	source.floorCount = (int)floorViews.size();
	source.floors = floorViews.data();
	source.wallCount = (int)wallViews.size();
	source.walls = wallViews.data();

	// the doorways' boxes (made once a level: copied again only for a new list)
	if (!FloodSnow_CopyHolds(doorBoxesKey, AvPxBuildUpLevel, AvPxBuildUpDoorBoxes.data(), AvPxBuildUpDoorBoxes.size()))
	{
		doorBoxViews.clear();

		for (size_t i = 0; i < AvPxBuildUpDoorBoxes.size() && doorBoxViews.size() < (size_t)kFloodSnowMostDoorBoxes; i++)
		{
			const AvPxBuildUpDoorBox &b = AvPxBuildUpDoorBoxes[i];
			doorBoxViews.push_back({ b.x0, b.y0, b.z0, b.x1, b.y1, b.z1 });
		}

		doorBoxesKey.level = AvPxBuildUpLevel;
		doorBoxesKey.address = AvPxBuildUpDoorBoxes.data();
		doorBoxesKey.length = AvPxBuildUpDoorBoxes.size();
		doorBoxesKey.made = true;
	}

	source.doorBoxCount = (int)doorBoxViews.size();
	source.doorBoxes = doorBoxViews.data();

	// the trail map: handed over only when its size is sound and its array holds every texel
	if (AvPxTrail.size > 0 && AvPxTrail.size <= kFloodSnowMostTrailSize && AvPxTrail.cellSize > 0
		&& AvPxTrail.top.size() == (size_t)AvPxTrail.size * (size_t)AvPxTrail.size)
	{
		trailView.originX = AvPxTrail.originX;
		trailView.originZ = AvPxTrail.originZ;
		trailView.cellSize = AvPxTrail.cellSize;
		trailView.size = AvPxTrail.size;
		trailView.change = AvPxTrail.top.data();
		trailView.version = AvPxTrail.version;
		source.trail = &trailView;
	}
	// THE SKY'S SHADOW VOLUMES (sky_volumes.h), if built: after the same kind of whole check as the other arrays: a multiple of three corners, none past the triangle cap
	if (!AvPxSkyVolumes.empty() && AvPxSkyVolumes.size() % 3 == 0 && AvPxSkyVolumes.size() <= (size_t)3 * (size_t)SkyVolumes::kMostTriangles)
	{
		source.skyVolumes = AvPxSkyVolumes.data();
		source.skyVolumeCorners = (int)AvPxSkyVolumes.size();
	}

	// THE CUT GROUND (snow_area.h), if made: after the same kind of whole check: the indices a multiple of three and each under the corners, both within their caps
	if (!AvPxSnowCutCorners.empty() && !AvPxSnowCutIndices.empty() && AvPxSnowCutIndices.size() % 3 == 0 && AvPxSnowCutCorners.size() <= (size_t)AvPxSnowCutMostCorners() &&
	    AvPxSnowCutIndices.size() <= (size_t)AvPxSnowCutMostIndices())
	{
		static const uint32_t *checkedFor = nullptr;   // the indices are looked through once for each time the mesh is made, not each frame
		static size_t checkedSize = 0;
		static bool checkedGood = false;

		if (checkedFor != AvPxSnowCutIndices.data() || checkedSize != AvPxSnowCutIndices.size())
		{
			checkedFor = AvPxSnowCutIndices.data();
			checkedSize = AvPxSnowCutIndices.size();
			checkedGood = true;

			for (uint32_t index : AvPxSnowCutIndices)
			{
				if (index >= AvPxSnowCutCorners.size())
				{
					checkedGood = false;
					break;
				}
			}
		}

		if (checkedGood)
		{
			source.cutGround = AvPxSnowCutCorners.data();
			source.cutGroundCorners = (int)AvPxSnowCutCorners.size();
			source.cutGroundIndices = AvPxSnowCutIndices.data();
			source.cutGroundIndexCount = (int)AvPxSnowCutIndices.size();
		}
	}

	// THE ONE WATER SURFACE, if made: handed over only whole (a record beside every corner, a whole number of triangles inside the ground's caps, every index one of
	// the corners: looked through once each time the lists are made again), else not at all
	if (!AvPxWaterSurfaceCorners.empty() && AvPxWaterSurfaceRecords.size() == AvPxWaterSurfaceCorners.size() && AvPxWaterSurfaceIndices.size() >= 3
		&& AvPxWaterSurfaceIndices.size() % 3 == 0 && AvPxWaterSurfaceCorners.size() <= (size_t)AvPxSnowCutMostCorners() && AvPxWaterSurfaceIndices.size() <= (size_t)AvPxSnowCutMostIndices())
	{
		static const uint32_t *surfaceCheckedFor = nullptr;
		static size_t surfaceCheckedSize = 0;
		static unsigned surfaceCheckedVersion = 0;
		static bool surfaceGood = false;

		if (surfaceCheckedFor != AvPxWaterSurfaceIndices.data() || surfaceCheckedSize != AvPxWaterSurfaceIndices.size() || surfaceCheckedVersion != AvPxSnowCutVersion)
		{
			surfaceCheckedFor = AvPxWaterSurfaceIndices.data();
			surfaceCheckedSize = AvPxWaterSurfaceIndices.size();
			surfaceCheckedVersion = AvPxSnowCutVersion;
			surfaceGood = true;

			for (uint32_t index : AvPxWaterSurfaceIndices)
			{
				if (index >= AvPxWaterSurfaceCorners.size())
				{
					surfaceGood = false;
					break;
				}
			}
		}

		if (surfaceGood)
		{
			source.waterSurface = AvPxWaterSurfaceCorners.data();
			source.waterSurfaceCorners = (int)AvPxWaterSurfaceCorners.size();
			source.waterSurfaceIndices = AvPxWaterSurfaceIndices.data();
			source.waterSurfaceIndexCount = (int)AvPxWaterSurfaceIndices.size();
			source.waterSurfaceRecords = AvPxWaterSurfaceRecords.data();
		}
	}

	source.cutGroundVersion = AvPxSnowCutVersion;
	source.skyVolumesVersion = AvPxSkyVolumesVersion;
	source.time = AvPxBuildUpTime;
	source.flood = (AvPxBuildUpLayers & kAvPxBuildUpFlood) != 0;
	source.snow = (AvPxBuildUpLayers & kAvPxBuildUpSnow) != 0;
	return &source;
}
