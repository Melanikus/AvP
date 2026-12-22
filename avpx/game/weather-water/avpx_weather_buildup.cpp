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

#include <algorithm>
#include <cmath>
#include <deque>
#include <string>

std::vector<AvPxBuildUpModule> AvPxBuildUpModules;
std::vector<AvPxBuildUpLip> AvPxBuildUpLips;
int AvPxBuildUpLayers = kAvPxBuildUpNone;
double AvPxBuildUpTime = 0.0;

namespace
{
	double const kGravity = 9810.0;          // world units (mm) per second per second
	double const kSubStep = 1.0 / 30.0;      // the build-up moves in steps of this many seconds, whatever the frame rate
	double const kSpread = 0.12;             // the share of a surface difference that moves to a neighbour in one step (4 neighbours: stable below 0.25)
	double const kOverLip = 0.35;            // the share of a high cell's water that goes over each of its lips in one step
	int const kMostSubSteps = 8;             // a long frame (a load, a pause) moves at most this many steps, so it never stalls

	// What one step holds that the readers don't need: the depths in fractions of a unit, and what is still falling off each lip
	struct Falling
	{
		double arrives;   // AvPxBuildUpTime when it lands
		double water, snow;
	};

	std::vector<std::vector<double> > waterDepth, snowDepth;   // per module, per cell
	std::vector<std::deque<Falling> > falling;               // per lip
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

	// The ground's facing at an open cell: the polygon facing up whose plane is at the cell's stop under its middle. Flat if none is found
	void FacingAt(std::vector<AlienWaysPolygon> const &polygons, std::vector<int> const &nearby, double x, double z, double groundY, int16_t face[3])
	{
		face[0] = 0;
		face[1] = -1000;
		face[2] = 0;

		for (int k : nearby)
		{
			AlienWaysPolygon const &p = polygons[(size_t)k];

			if (p.up <= 0.1f || !InsideFromAbove(p, x, z))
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

			if (std::fabs(y - groundY) <= 3.0)
			{
				double const s = n[1] > 0.0 ? -1.0 : 1.0;   // facing up is y < 0 (y grows down)
				face[0] = (int16_t)std::lround(s * n[0] * 1000.0);
				face[1] = (int16_t)std::lround(s * n[1] * 1000.0);
				face[2] = (int16_t)std::lround(s * n[2] * 1000.0);
				return;
			}
		}
	}
}

void AvPxBuildUp_Make()
{
	AvPxBuildUpModules.clear();
	AvPxBuildUpLips.clear();
	waterDepth.clear();
	snowDepth.clear();
	falling.clear();
	AvPxBuildUpTime = 0.0;
	owed = 0.0;
	AvPxBuildUpLayers = kAvPxBuildUpNone;

	AvPxWeatherAsk const &ask = AvPxWeather_Ask();

	if (ask.kind == AvPxWeatherAsk::None)
	{
		return;
	}

	AvPxBuildUpLayers = ask.kind == AvPxWeatherAsk::Snow ? kAvPxBuildUpSnow : kAvPxBuildUpFlood;
	int const multiplier = ask.buildUp >= 1 && ask.buildUp <= 3600 ? ask.buildUp : 1;
	double const fullDepth = AvPxBuildUpLayers == kAvPxBuildUpSnow ? kAvPxSnowFullDepth : kAvPxWaterFullDepth;
	rate = fullDepth * multiplier / 3600.0;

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

	int const count = std::min(AvPxRainModuleCount, (int)AvPxRainRoofs.size());
	long long totalOpen = 0, leftToAnother = 0;
	int flushLips = 0, pastCap = 0;

	// THE RAIN'S OVERLAP RULE, the same one (avpx_rain_world.h CellOwnedByAnother, d3d_render.cpp): where two modules' boxes share an x, z, a landing
	// belongs to one room only, so the water and the snow on one roof are held by one map, never two (no double depth, no surface drawn twice)
	std::vector<AvPxRainWorld::Box> boxes((size_t)count);
	std::vector<AvPxRoofMap const *> roofMaps((size_t)count, nullptr);

	for (int r = 0; r < count; r++)
	{
		AvPxRainModule const &rain = AvPxRainModules[r];
		AvPxRoofMap const &roof = AvPxRainRoofs[(size_t)r];

		boxes[(size_t)r].xMin = rain.xMin;
		boxes[(size_t)r].yMin = rain.yMin;
		boxes[(size_t)r].zMin = rain.zMin;
		boxes[(size_t)r].xMax = rain.xMax;
		boxes[(size_t)r].yMax = rain.yMax;
		boxes[(size_t)r].zMax = rain.zMax;
		roofMaps[(size_t)r] = roof.cellsX > 0 && roof.cellsZ > 0 && roof.cell > 0 ? &roof : nullptr;
	}

	AvPxRainWorld::RoomGrid roomGrid;
	roomGrid.Build(boxes);
	long long roomReadsLeft = AvPxRainWorld::kMostRoomReads, pointsPastBound = 0;
	AvPxRainWorld::Others others;
	others.boxes = &boxes;
	others.maps = &roofMaps;
	others.grid = &roomGrid;
	others.readsLeft = &roomReadsLeft;
	others.pastBudget = &pointsPastBound;

	for (int r = 0; r < count; r++)
	{
		if ((int)AvPxBuildUpModules.size() >= kAvPxBuildUpMostModules)
		{
			pastCap++;
			continue;
		}

		AvPxRoofMap const &roof = AvPxRainRoofs[(size_t)r];
		AvPxRainModule const &rain = AvPxRainModules[r];

		if (roof.cellsX <= 0 || roof.cellsZ <= 0 || (long long)roof.cellsX * roof.cellsZ > kAvPxBuildUpMostCells)
		{
			continue;
		}

		size_t const cells = (size_t)roof.cellsX * (size_t)roof.cellsZ;

		if (roof.stop.size() != cells || roof.lands.size() != cells)
		{
			continue;
		}

		AvPxBuildUpModule m;
		m.module = r;
		m.cellsX = roof.cellsX;
		m.cellsZ = roof.cellsZ;
		m.originX = rain.xMin;
		m.originZ = rain.zMin;
		m.cellSize = roof.cell;
		m.groundY.assign(cells, 0);
		m.faceX.assign(cells, 0);
		m.faceY.assign(cells, -1000);
		m.faceZ.assign(cells, 0);
		m.water.assign(cells, 0);
		m.snow.assign(cells, 0);
		m.open.assign(cells, 0);
		m.version = 1;

		// OPEN: a cell the roof map lets a drop be born over, whose drop lands inside this module's box (on its ground or its bottom). A drop that
		// lands above the box lands on another module's surface: that module's map holds it
		for (int c : roof.open)
		{
			if (c < 0 || (size_t)c >= cells || roof.lands[(size_t)c] == kAvPxRoofLandsAbove)
			{
				continue;
			}

			if (AvPxRainWorld::CellOwnedByAnother(others, r, roof, c))
			{
				leftToAnother++;
				continue;
			}

			m.open[(size_t)c] = 1;
		}

		for (size_t c = 0; c < cells; c++)
		{
			m.groundY[c] = roof.stop[c];
		}

		std::vector<std::vector<int> > buckets;
		Bucket(polygons, m, &buckets);
		int openHere = 0;

		for (int cz = 0; cz < m.cellsZ; cz++)
		{
			for (int cx = 0; cx < m.cellsX; cx++)
			{
				size_t const c = (size_t)cz * (size_t)m.cellsX + (size_t)cx;

				if (!m.open[c])
				{
					continue;
				}

				openHere++;
				int16_t face[3];
				FacingAt(polygons, buckets[c], m.originX + (cx + 0.5) * m.cellSize, m.originZ + (cz + 0.5) * m.cellSize, m.groundY[c], face);
				m.faceX[c] = face[0];
				m.faceY[c] = face[1];
				m.faceZ[c] = face[2];
			}
		}

		int const place = (int)AvPxBuildUpModules.size();

		// THE EDGES: an open cell and an open neighbour lower by more than a step. A short line across the step, from the low cell's middle toward
		// the high one, just under the lip, says whether a wall stands right under it (the bridge) and where the lip really is
		int const stepX[4] = { 1, -1, 0, 0 }, stepZ[4] = { 0, 0, 1, -1 };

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

					if (nx < 0 || nz < 0 || nx >= m.cellsX || nz >= m.cellsZ)
					{
						continue;
					}

					size_t const low = (size_t)nz * (size_t)m.cellsX + (size_t)nx;

					if (!m.open[low] || m.groundY[low] - m.groundY[high] <= kAvPxBuildUpStep)
					{
						continue;
					}

					if ((int)AvPxBuildUpLips.size() >= kAvPxBuildUpMostLips)
					{
						continue;
					}

					AvPxBuildUpLip lip;
					lip.module = place;
					lip.highCell = (int)high;
					lip.lowCell = (int)low;
					lip.nx = stepX[d] * 1000;
					lip.nz = stepZ[d] * 1000;
					lip.width = m.cellSize;
					lip.y = m.groundY[high];
					lip.footY = m.groundY[low];
					double const drop = (double)lip.footY - lip.y;
					lip.fallSeconds = (float)std::sqrt(2.0 * drop / kGravity);
					lip.litresPerSecond = 0.0f;
					lip.flow = 0;
					lip.snowClumpLitres = 0.0f;

					// the shared side's middle, where the lip is if nothing stands under it
					double const boundaryX = m.originX + (cx + 0.5 + 0.5 * stepX[d]) * m.cellSize;
					double const boundaryZ = m.originZ + (cz + 0.5 + 0.5 * stepZ[d]) * m.cellSize;
					lip.x = (int)std::lround(boundaryX);
					lip.z = (int)std::lround(boundaryZ);
					lip.flush = 0;

					double const below = std::min(200.0, drop / 2.0);
					double const start[3] = { m.originX + (nx + 0.5) * m.cellSize, lip.y + below, m.originZ + (nz + 0.5) * m.cellSize };
					double const way[3] = { (double)-stepX[d], 0.0, (double)-stepZ[d] };
					double nearest = -1.0;

					for (size_t b : { low, high })
					{
						for (int k : buckets[b])
						{
							AlienWaysPolygon const &p = polygons[(size_t)k];

							if (std::fabs(p.up) > 0.5f)
							{
								continue;   // a floor or a ceiling: not a wall
							}

							double const t = LineMeets(p, start, way);

							if (t >= 0.0 && t <= m.cellSize && (nearest < 0.0 || t < nearest))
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

					AvPxBuildUpLips.push_back(lip);
				}
			}
		}

		totalOpen += openHere;
		LogString("AvPx build-up: module " + std::to_string(r) + ": " + std::to_string(cells) + " cells, " + std::to_string(openHere) + " open");
		waterDepth.push_back(std::vector<double>(cells, 0.0));
		snowDepth.push_back(std::vector<double>(cells, 0.0));
		AvPxBuildUpModules.push_back(std::move(m));
	}

	falling.assign(AvPxBuildUpLips.size(), std::deque<Falling>());
	LogString("AvPx build-up: " + std::string(AvPxBuildUpLayers == kAvPxBuildUpSnow ? "snow" : "flood") + " x" + std::to_string(multiplier) + ", "
		+ std::to_string(AvPxBuildUpModules.size()) + " maps, " + std::to_string(totalOpen) + " open cells, " + std::to_string(AvPxBuildUpLips.size())
		+ " edges (" + std::to_string(flushLips) + " with a wall under them), " + std::to_string(leftToAnother) + " open cells left to another room by the rain's overlap rule, "
		+ std::to_string(pastCap) + " modules past the cap of maps, full depth in " + std::to_string(3600 / multiplier) + " s");
}

void AvPxBuildUp_Step(double seconds)
{
	if (AvPxBuildUpLayers == kAvPxBuildUpNone || AvPxBuildUpModules.empty() || !(seconds > 0.0))
	{
		return;
	}

	bool const flood = (AvPxBuildUpLayers & kAvPxBuildUpFlood) != 0;
	bool const snowing = (AvPxBuildUpLayers & kAvPxBuildUpSnow) != 0;
	owed = std::min(owed + seconds, kSubStep * kMostSubSteps);
	std::vector<double> moved;

	while (owed >= kSubStep)
	{
		owed -= kSubStep;
		AvPxBuildUpTime += kSubStep;
		double const added = rate * kSubStep;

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
					snow[c] = std::min<double>(snow[c] + added, kAvPxSnowFullDepth);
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

					double const surface = m.groundY[c] - water[c];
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

						double const lower = (m.groundY[o] - water[o]) - surface;

						if (lower > 0.0)
						{
							to[n] = o;
							give[n] = kSpread * lower;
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

		// OVER THE EDGES: water goes over each lip and lands on the low cell after its fall; snow past kAvPxSnowLipHold falls off as a clump
		for (size_t li = 0; li < AvPxBuildUpLips.size(); li++)
		{
			AvPxBuildUpLip &lip = AvPxBuildUpLips[li];
			AvPxBuildUpModule const &m = AvPxBuildUpModules[(size_t)lip.module];
			double const litresPerUnitDepth = (double)m.cellSize * m.cellSize / 1e6;
			std::vector<double> &water = waterDepth[(size_t)lip.module];
			std::vector<double> &snow = snowDepth[(size_t)lip.module];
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

			double const litres = off.water * litresPerUnitDepth / kSubStep;
			lip.litresPerSecond = (float)(0.8 * lip.litresPerSecond + 0.2 * litres);
			lip.flow = std::min(255, (int)std::lround(lip.litresPerSecond * 4.0));   // 64 litres a second over one lip: a full stream
			lip.snowClumpLitres = (float)(off.snow * litresPerUnitDepth);

			if (off.water > 0.0 || off.snow > 0.0)
			{
				falling[li].push_back(off);
			}

			while (!falling[li].empty() && falling[li].front().arrives <= AvPxBuildUpTime)
			{
				Falling const landed = falling[li].front();
				falling[li].pop_front();
				water[(size_t)lip.lowCell] = std::min<double>(water[(size_t)lip.lowCell] + landed.water, kAvPxWaterFullDepth);
				snow[(size_t)lip.lowCell] = std::min<double>(snow[(size_t)lip.lowCell] + landed.snow, kAvPxSnowFullDepth);
			}
		}

		// What the readers see: whole units, and a new version for every map
		for (size_t mi = 0; mi < AvPxBuildUpModules.size(); mi++)
		{
			AvPxBuildUpModule &m = AvPxBuildUpModules[mi];

			for (size_t c = 0; c < m.water.size(); c++)
			{
				m.water[c] = (uint16_t)std::lround(waterDepth[mi][c]);
				m.snow[c] = (uint16_t)std::lround(snowDepth[mi][c]);
			}

			m.version++;
		}
	}
}
