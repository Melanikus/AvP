// The test for avpx/game/weather-water/flood_snow_walls.h: THE CORNER PLACES of the side snow. Two faces that meet share their corners, and at each
// shared corner both faces must carry ONE ground (the lowest either found) and ONE wind (the two faces' average), so the side snow does not step at the
// seam; a face's own corners keep their own; a face's kept foot stays its own. Written 2026-12-23 for the AvP port. tests/build.ps1 compiles this, and
// the program gives back a non-zero result if any check failed. It runs none of the game.

#include <math.h>
#include <stdio.h>

#include <limits>
#include <string>
#include <vector>

#include "flood_snow_walls.h"

static int checksRun = 0, checksFailed = 0;

static void Check(bool good, std::string const &what)
{
	checksRun++;
	printf("  %s  %s\n", good ? "ok" : "FAILED", what.c_str());

	if (!good)
	{
		checksFailed++;
	}
}

// An upright four-cornered face from (x0, z0) to (x1, z1), its top at y 0 and its foot at y 2000 (y grows down), facing out (outX, outZ, of 1000),
// every corner's ground at footY, its wind windward
static FloodSnowWallView Face(int x0, int z0, int x1, int z1, int outX, int outZ, int footY, float windward)
{
	FloodSnowWallView w = {};
	int const xs[4] = { x0, x1, x1, x0 }, ys[4] = { 0, 0, 2000, 2000 }, zs[4] = { z0, z1, z1, z0 };
	w.corners = 4;

	for (int i = 0; i < 4; i++)
	{
		w.x[i] = xs[i];
		w.y[i] = ys[i];
		w.z[i] = zs[i];
		w.footY[i] = footY;
	}

	w.outX = outX;
	w.outZ = outZ;
	w.windward = windward;
	return w;
}

// What a made corner says: the ground it stands over (its y plus v, mm) and its lean (the length of its way out)
struct Made
{
	int x, y, z;
	float footY, lean;
};

// The corners BuildWallSnow made for face `face` (each face's fan is 6 corners for 4: two triangles), with the stand-off taken back off so each is at
// its own place again
static std::vector<Made> CornersOf(std::vector<FloodSnowCorner> const &out, int face, int outX, int outZ)
{
	std::vector<Made> found;

	for (size_t k = (size_t)face * 6u; k < (size_t)face * 6u + 6u && k < out.size(); k++)
	{
		FloodSnowCorner const &c = out[k];
		Made m;
		m.x = (int)lround(c.x - outX / 1000.0f * FloodSnow::kWallStandOff);
		m.y = (int)lround(c.y);
		m.z = (int)lround(c.z - outZ / 1000.0f * FloodSnow::kWallStandOff);
		m.footY = c.y + c.v * 1000.0f;
		m.lean = sqrtf(c.downX * c.downX + c.downZ * c.downZ);
		found.push_back(m);
	}

	return found;
}

// Whether every made corner of a face at (x, y, z) stands over the ground footY with the lean `lean` (and at least one is there)
static bool AllAt(std::vector<Made> const &made, int x, int y, int z, float footY, float lean)
{
	int seen = 0;

	for (Made const &m : made)
	{
		if (m.x == x && m.y == y && m.z == z)
		{
			seen++;

			if (fabsf(m.footY - footY) > 0.5f || fabsf(m.lean - lean) > 0.001f)
			{
				return false;
			}
		}
	}

	return seen > 0;
}

int main()
{
	printf("Two faces that meet at a corner (the edge x 0, z 1000)\n");
	{
		// face 0 along z at x 0, out +x, its ground 10 cm under its foot, wind 0.2; face 1 along x at z 1000, out +z, its ground 50 cm under, wind 0.8
		FloodSnowWallView const walls[2] = { Face(0, 0, 0, 1000, 1000, 0, 2100, 0.2f), Face(0, 1000, 1000, 1000, 0, 1000, 2500, 0.8f) };
		std::vector<unsigned char> const kept = { 1, 0 };   // face 0's foot kept (its lean has 2 more), face 1's not
		std::vector<FloodSnowCorner> out;
		FloodSnow::WallPlaceStats stats;
		FloodSnow::BuildWallSnow(walls, 2, &kept, &out, 0.0f, nullptr, &stats);
		std::vector<Made> const a = CornersOf(out, 0, 1000, 0), b = CornersOf(out, 1, 0, 1000);

		Check(out.size() == 12, "both faces are made, two triangles each");
		Check(AllAt(a, 0, 2000, 1000, 2500.0f, 0.75f + 2.0f) && AllAt(b, 0, 2000, 1000, 2500.0f, 0.75f),
		      "at the shared foot corner both stand over the LOWER ground (2500) with the AVERAGE wind (lean 0.75); face 0 keeps its kept foot's 2");
		Check(AllAt(a, 0, 0, 1000, 2500.0f, 2.75f) && AllAt(b, 0, 0, 1000, 2500.0f, 0.75f), "at the shared top corner the same");
		Check(AllAt(a, 0, 2000, 0, 2100.0f, 0.6f + 2.0f) && AllAt(a, 0, 0, 0, 2100.0f, 2.6f), "face 0's own corners keep its own ground (2100) and wind (lean 0.6)");
		Check(AllAt(b, 1000, 2000, 1000, 2500.0f, 0.9f) && AllAt(b, 1000, 0, 1000, 2500.0f, 0.9f), "face 1's own corners keep its own wind (lean 0.9)");
		Check(stats.places == 6 && stats.shared == 2 && stats.groundsDiffered == 2 && stats.windsDiffered == 2 && stats.widestGround == 400,
		      "the log's counts: 6 places, 2 shared, both with grounds 400 mm apart and different winds");
	}

	printf("The same faces 1 mm apart (the positive control: nothing is shared, so nothing is blended)\n");
	{
		FloodSnowWallView const walls[2] = { Face(0, 0, 0, 1000, 1000, 0, 2100, 0.2f), Face(1, 1000, 1000, 1000, 0, 1000, 2500, 0.8f) };
		std::vector<FloodSnowCorner> out;
		FloodSnow::WallPlaceStats stats;
		FloodSnow::BuildWallSnow(walls, 2, nullptr, &out, 0.0f, nullptr, &stats);
		std::vector<Made> const a = CornersOf(out, 0, 1000, 0), b = CornersOf(out, 1, 0, 1000);

		Check(AllAt(a, 0, 2000, 1000, 2100.0f, 0.6f) && AllAt(b, 1, 2000, 1000, 2500.0f, 0.9f), "each face keeps its own ground and wind at its own corner");
		Check(stats.places == 8 && stats.shared == 0 && stats.groundsDiffered == 0 && stats.widestGround == 0, "8 places, none shared");
	}

	printf("Hostile and broken faces\n");
	{
		FloodSnowWallView walls[4] = { Face(0, 0, 0, 1000, 1000, 0, 2100, std::numeric_limits<float>::quiet_NaN()), Face(0, 0, 0, 1000, 1000, 0, 2100, 0.5f),
		                               Face(0, 0, 0, 1000, 0, 0, 9999, 1.0f), Face(0, 0, 0, 1000, 1000, 0, 9999, 1.0f) };
		walls[1].corners = 2;                            // too few corners
		walls[3].corners = kFloodSnowMostCorners + 1;   // too many
		std::vector<FloodSnowCorner> out;
		FloodSnow::WallPlaceStats stats;
		FloodSnow::BuildWallSnow(walls, 4, nullptr, &out, 0.0f, nullptr, &stats);
		std::vector<Made> const a = CornersOf(out, 0, 1000, 0);

		Check(out.size() == 6, "only the first face is made: too few corners, no way out and too many corners are left out");
		Check(AllAt(a, 0, 2000, 0, 2100.0f, 0.5f), "a NaN wind reads 0 (lean 0.5), and the faces left out lend it nothing (their ground 9999 is not taken)");
		Check(stats.places == 4 && stats.shared == 0, "the faces left out place no corners");

		std::vector<FloodSnowCorner> none;
		FloodSnow::BuildWallSnow(walls, kFloodSnowMostWalls + 1, nullptr, &none, 0.0f, nullptr, &stats);
		Check(none.empty(), "a count past the cap makes nothing");
	}

	printf("\n%d checks, %d failed\n", checksRun, checksFailed);
	return checksFailed ? 1 : 0;
}
