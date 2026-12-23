// flood_snow_walls.h: THE SIDE SNOW's corners: the snow that clings to the walls and steep faces, drawn on the faces themselves. Written 2026-12-22 for the
// AvP port (the rain and snow proof of concept).
//
// The walls are the build-up maps' wall list (avpx_weather_buildup.h AvPxBuildUpWalls, handed over as FloodSnowWallView): every wall, or face too steep to
// hold snow lying on it, whose foot stands on an open cell. Each becomes the triangles of its own corners, made ONCE a level and floated a few mm off the
// face so the two never fight for the same depth. Nothing about the snow is in the corners: the pixel shader (floodSnowWall.psh) reads the snow lying in
// front of the face from the map's picture at each corner's place there, and draws the side snow over the face's own coordinates, so it grows with the
// ground's snow and nothing is remade as it builds. What each corner carries, in the snow's corner layout (FloodSnowCorner):
//   u      how far below the lip along its top the corner stands, in metres, when one runs there (topLip); 100 when none does (the shader works
//          out the place along the face from the world's x, z)
//   v      how high the corner stands over the ground in front of it, in metres (the face's own down, from its foot up); the ground is its corner
//          PLACE's (below: one for all the faces that meet there)
//   depth  extra: that ground's place in the map's picture, 0 to 1 across and along (where the level's light is read)
//   downX, downZ: the way out of the face, flat, times (0.5 + 0.5 x windward, the corner place's), so the shader reads how much it faces the wind from that length; plus 2
//          on that length where the ground's snow keeps its height against the face's foot (keepsFoot below), so the shader reads that too: a length
//          of 2 or more is a kept foot, and the windward part is what is left over 2
#pragma once

#include "flood_snow_view.h"

#include <array>
#include <cmath>
#include <map>
#include <vector>

namespace FloodSnow
{
	// How far the side snow floats off its face, in mm
	static const float kWallStandOff = 8.0f;

	// What THE CORNER PLACES found (BuildWallSnow, below), for the log: the places, those two or more faces share, of them those whose faces had found
	// different grounds (and the widest two were apart, mm) or different winds (more than a hundredth apart)
	struct WallPlaceStats
	{
		int places = 0, shared = 0, groundsDiffered = 0, windsDiffered = 0, widestGround = 0;
	};

	// footKept: one for each wall, 1 where the ground's snow keeps its full height against the face's foot, the cut's own answer (flood_snow_draw.cpp
	// WallFeetKept: the wall feet the cut keeps, as flood_snow_view.h SetOutlineDistances keeps them for the ground's corners); null or short: none kept.
	// Where it is not kept the ground's snow comes down to its floor at the foot, and no drift climbs the face (floodSnowWall.psh)
	// windingSign: the ground's winding (GroundWinding, +1 or -1), or 0 when the passes are not culled (then every fan keeps the polygon's order). With it, a face whose snow side is the polygon's BACK
	// (its order faces the other way) has its fan reversed so the coat's front faces out, over the open side; *reversed counts them.
	// stats: what the corner places found (WallPlaceStats), or null
	inline void BuildWallSnow(const FloodSnowWallView *walls, int count, const std::vector<unsigned char> *footKept, std::vector<FloodSnowCorner> *out, float windingSign = 0.0f, int *reversed = nullptr,
	                          WallPlaceStats *stats = nullptr)
	{
		if (reversed)
		{
			*reversed = 0;
		}

		if (!walls || count < 1 || count > kFloodSnowMostWalls)
		{
			return;
		}

		// THE CORNER PLACES (the intent, ours: "A wall's ice patch carries on across the seam to the next face"). Faces that meet share their
		// corners: the same x, y and z, to the mm. Each face found its own ground 50 cm out in front of each of its corners (avpx_weather_buildup.cpp)
		// and has its own wind, so at a shared corner two faces could stand at different heights over their grounds and catch different winds, and the side
		// snow stepped at the seam between them. So each place takes ONE ground, the lowest any face there found (y grows down: the most y; the lowest, so the
		// snow never stands in the air off a lower ground), and ONE wind, the average of the faces there; every face's corner at that place carries them
		struct CornerPlace
		{
			int footY;
			int highestFootY;   // the highest ground a face there found (the least y), for the log
			float windSum, windLeast, windMost;
			int faces;
		};

		std::map<std::array<int, 3>, CornerPlace> places;
		auto const usable = [](const FloodSnowWallView &wall) -> bool
		{
			return wall.corners >= 3 && wall.corners <= kFloodSnowMostCorners && (float)wall.outX * (float)wall.outX + (float)wall.outZ * (float)wall.outZ >= 250000.0f;   // its corners, and a way out at least half of its 1000 (else no face to tell)
		};
		auto const windOf = [](const FloodSnowWallView &wall) -> float
		{
			return !(wall.windward >= 0.0f) ? 0.0f : (wall.windward > 1.0f ? 1.0f : wall.windward);   // 0 to 1 (with IEEE compares a NaN reads 0: no compare with it is true)
		};

		for (int w = 0; w < count; w++)
		{
			const FloodSnowWallView &wall = walls[w];

			if (!usable(wall))
			{
				continue;
			}

			for (int i = 0; i < wall.corners; i++)
			{
				auto const found = places.emplace(std::array<int, 3>{ { wall.x[i], wall.y[i], wall.z[i] } }, CornerPlace{ wall.footY[i], wall.footY[i], 0.0f, windOf(wall), windOf(wall), 0 });
				CornerPlace &place = found.first->second;
				float const wind = windOf(wall);
				place.footY = wall.footY[i] > place.footY ? wall.footY[i] : place.footY;
				place.highestFootY = wall.footY[i] < place.highestFootY ? wall.footY[i] : place.highestFootY;
				place.windSum += wind;
				place.windLeast = wind < place.windLeast ? wind : place.windLeast;
				place.windMost = wind > place.windMost ? wind : place.windMost;
				place.faces++;
			}
		}

		if (stats)
		{
			*stats = WallPlaceStats();

			for (auto const &kept : places)
			{
				CornerPlace const &place = kept.second;
				long long const apart = (long long)place.footY - (long long)place.highestFootY;   // wide numbers: two hostile grounds far apart never overflow
				stats->places++;
				stats->shared += place.faces > 1 ? 1 : 0;
				stats->groundsDiffered += place.faces > 1 && apart > 0 ? 1 : 0;
				stats->windsDiffered += place.faces > 1 && place.windMost - place.windLeast > 0.01f ? 1 : 0;
				stats->widestGround = place.faces > 1 && apart > (long long)stats->widestGround ? (apart > 2000000000LL ? 2000000000 : (int)apart) : stats->widestGround;
			}
		}

		for (int w = 0; w < count; w++)
		{
			const FloodSnowWallView &wall = walls[w];

			if (!usable(wall))
			{
				continue;
			}

			// the way out (unit, flat) and the way along the face (out turned a quarter round, flat)
			float ox = wall.outX / 1000.0f, oz = wall.outZ / 1000.0f;
			float const length = std::sqrt(ox * ox + oz * oz);

			ox /= length;
			oz /= length;
			bool const keepsFoot = footKept && (size_t)w < footKept->size() && (*footKept)[(size_t)w] != 0;   // the face's own: its 2 never blends into a neighbour's

			FloodSnowCorner corner[kFloodSnowMostCorners];

			for (int i = 0; i < wall.corners; i++)
			{
				FloodSnowCorner &c = corner[i];
				auto const placed = places.find(std::array<int, 3>{ { wall.x[i], wall.y[i], wall.z[i] } });   // always found: every usable face's corners were placed above
				int const footY = placed != places.end() ? placed->second.footY : wall.footY[i];
				float const windward = placed != places.end() && placed->second.faces > 0 ? placed->second.windSum / (float)placed->second.faces : windOf(wall);
				float const lean = 0.5f + 0.5f * windward + (keepsFoot ? 2.0f : 0.0f);
				c.x = (float)wall.x[i] + ox * kWallStandOff;
				c.y = (float)wall.y[i];
				c.z = (float)wall.z[i] + oz * kWallStandOff;
				c.u = wall.topLip ? (float)(wall.y[i] - wall.topY) / 1000.0f : 100.0f;   // y grows down: below the top is more y
				c.v = (float)(footY - wall.y[i]) / 1000.0f;   // y grows down: above the foot is less y (the place's ground)
				c.depth = wall.mapU[i];
				c.extra = wall.mapV[i];
				c.downX = ox * lean;
				c.downZ = oz * lean;
			}

			// its front: windingSign times the normal of the polygon's order (the fan's triangles summed, in x, y, z), against the way out. Turned round when it faces in
			bool turn = false;

			if (windingSign != 0.0f)
			{
				double nx = 0.0, nz = 0.0;

				for (int i = 1; i + 1 < wall.corners; i++)
				{
					const double ux = (double)corner[i].x - corner[0].x, uy = (double)corner[i].y - corner[0].y, uz = (double)corner[i].z - corner[0].z;
					const double vx = (double)corner[i + 1].x - corner[0].x, vy = (double)corner[i + 1].y - corner[0].y, vz = (double)corner[i + 1].z - corner[0].z;

					nx += uy * vz - uz * vy;
					nz += ux * vy - uy * vx;
				}

				turn = (double)windingSign * (nx * (double)ox + nz * (double)oz) < 0.0;

				if (turn && reversed)
				{
					(*reversed)++;
				}
			}

			// a fan from the first corner (the level's polygons are convex)
			for (int i = 1; i + 1 < wall.corners; i++)
			{
				out->push_back(corner[0]);
				out->push_back(turn ? corner[i + 1] : corner[i]);
				out->push_back(turn ? corner[i] : corner[i + 1]);
			}
		}
	}
}
