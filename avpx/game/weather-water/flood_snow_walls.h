// flood_snow_walls.h: THE SIDE SNOW's corners: the snow that clings to the walls and steep faces, drawn on the faces themselves. Written 2026-12-22 for the
// AvP port (the rain and snow proof of concept).
//
// The walls are the build-up maps' wall list (avpx_weather_buildup.h AvPxBuildUpWalls, handed over as FloodSnowWallView): every wall, or face too steep to
// hold snow lying on it, whose foot stands on an open cell. Each becomes the triangles of its own corners, made ONCE a level and floated a few mm off the
// face so the two never fight for the same depth. Nothing about the snow is in the corners: the pixel shader (floodSnowWall.psh) reads the snow lying in
// front of the face from the map's picture at each corner's place there, and draws the side snow over the face's own coordinates, so it grows with the
// ground's snow and nothing is remade as it builds. What each corner carries, in the snow's corner layout (FloodSnowCorner):
//   u      the place along the face, in metres (the face's own across)
//   v      how high the corner stands over the ground in front of it, in metres (the face's own down, from its foot up)
//   depth  extra: that ground's place in the map's picture, 0 to 1 across and along (where the snow's depth and light are read)
//   downX, downZ: the way out of the face, flat, times (0.5 + 0.5 x windward), so the shader reads how much it faces the wind from that length
#pragma once

#include "flood_snow_view.h"

#include <cmath>
#include <vector>

namespace FloodSnow
{
	// How far the side snow floats off its face, in mm
	static const float kWallStandOff = 8.0f;

	inline void BuildWallSnow(const FloodSnowWallView *walls, int count, std::vector<FloodSnowCorner> *out)
	{
		if (!walls || count < 1 || count > kFloodSnowMostWalls)
		{
			return;
		}

		for (int w = 0; w < count; w++)
		{
			const FloodSnowWallView &wall = walls[w];

			if (wall.corners < 3 || wall.corners > kFloodSnowMostCorners)
			{
				continue;
			}

			// the way out (unit, flat) and the way along the face (out turned a quarter round, flat)
			float ox = wall.outX / 1000.0f, oz = wall.outZ / 1000.0f;
			float const length = std::sqrt(ox * ox + oz * oz);

			if (length < 0.5f)
			{
				continue;
			}

			ox /= length;
			oz /= length;
			float const ax = -oz, az = ox;
			float const windward = wall.windward < 0.0f ? 0.0f : (wall.windward > 1.0f ? 1.0f : wall.windward);
			float const lean = 0.5f + 0.5f * windward;

			FloodSnowCorner corner[kFloodSnowMostCorners];

			for (int i = 0; i < wall.corners; i++)
			{
				FloodSnowCorner &c = corner[i];
				c.x = (float)wall.x[i] + ox * kWallStandOff;
				c.y = (float)wall.y[i];
				c.z = (float)wall.z[i] + oz * kWallStandOff;
				c.u = ((float)wall.x[i] * ax + (float)wall.z[i] * az) / 1000.0f;
				c.v = (float)(wall.footY[i] - wall.y[i]) / 1000.0f;   // y grows down: above the foot is less y
				c.depth = wall.mapU[i];
				c.extra = wall.mapV[i];
				c.downX = ox * lean;
				c.downZ = oz * lean;
			}

			// a fan from the first corner (the level's polygons are convex)
			for (int i = 1; i + 1 < wall.corners; i++)
			{
				out->push_back(corner[0]);
				out->push_back(corner[i]);
				out->push_back(corner[i + 1]);
			}
		}
	}
}
