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
//   v      how high the corner stands over the ground in front of it, in metres (the face's own down, from its foot up)
//   depth  extra: that ground's place in the map's picture, 0 to 1 across and along (where the level's light is read)
//   downX, downZ: the way out of the face, flat, times (0.5 + 0.5 x windward), so the shader reads how much it faces the wind from that length; plus 2
//          on that length where the ground's snow keeps its height against the face's foot (keepsFoot below), so the shader reads that too: a length
//          of 2 or more is a kept foot, and the windward part is what is left over 2
#pragma once

#include "flood_snow_view.h"

#include <cmath>
#include <vector>

namespace FloodSnow
{
	// How far the side snow floats off its face, in mm
	static const float kWallStandOff = 8.0f;

	// keepWallFeet: the cut's choice at a wall's foot (snow_cover.h AvPxSnowWallFoot_Keep). Where it keeps them, the ground's snow keeps its height against
	// a wall at least kWallHidesSnowFrom tall over its floor (flood_snow_view.h SetOutlineDistances, from the wall feet found with the cut); elsewhere it
	// comes down to its floor at the foot. A face takes the same rule from its own height (the lowest of its top corners over its foot, as the cut
	// measures a wall: the lowest point of its top), so its drift stands only where the ground's snow stands full against it
	inline void BuildWallSnow(const FloodSnowWallView *walls, int count, bool keepWallFeet, std::vector<FloodSnowCorner> *out)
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
			float const windward = wall.windward < 0.0f ? 0.0f : (wall.windward > 1.0f ? 1.0f : wall.windward);
			// the face's height over its foot as the cut measures a wall: of the corners in its upper half, the lowest
			float tallest = 0.0f;

			for (int i = 0; i < wall.corners; i++)
			{
				tallest = std::fmax(tallest, (float)(wall.footY[i] - wall.y[i]));   // y grows down
			}

			float lowestTop = tallest;

			for (int i = 0; i < wall.corners; i++)
			{
				float const over = (float)(wall.footY[i] - wall.y[i]);

				if (over >= 0.5f * tallest)
				{
					lowestTop = std::fmin(lowestTop, over);
				}
			}

			bool const keepsFoot = keepWallFeet && lowestTop >= kWallHidesSnowFrom;
			float const lean = 0.5f + 0.5f * windward + (keepsFoot ? 2.0f : 0.0f);

			FloodSnowCorner corner[kFloodSnowMostCorners];

			for (int i = 0; i < wall.corners; i++)
			{
				FloodSnowCorner &c = corner[i];
				c.x = (float)wall.x[i] + ox * kWallStandOff;
				c.y = (float)wall.y[i];
				c.z = (float)wall.z[i] + oz * kWallStandOff;
				c.u = wall.topLip ? (float)(wall.y[i] - wall.topY) / 1000.0f : 100.0f;   // y grows down: below the top is more y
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
