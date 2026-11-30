// avpx_water_card.h: THE SUMS AvPx's WATER ON THE CARD MAKES ON THE PROCESSOR, with no game around them, so a unit test can reach every one
// (Frost, 2026-11-29, C3 of AvP-docs/director/avpx-beta3-proper-code.md). AvPxWater_DrawOnCard (d3d_render.cpp) draws each water surface as
// tiles of one grid of kTileSquares x kTileSquares squares; for each tile it works out, here: where the tile lies and how far the surface
// goes past its first corner, where its first corner lies on the picture, the turns of stock's two waves, and the ripples that can reach it.
// water.vsh does the rest on the card.
//
// HOSTILE NUMBERS (Tao 3): every place here comes from a level's AVPXWATR record, which the reader holds within +-2^24 and cuts to the
// level's box, and whose square and tile counts it keeps small (AvPxRules::WaterTiles: at most 4096 tiles); every sum is done in 64 bits.
// A ripple comes from the game's own pool.

#pragma once

namespace AvPxWaterCard
{
	int const kTileSquares = 127;   // a tile's squares a side: 128 x 128 corners, every corner a 16-bit index (kAvPxWaterTileSquares)

	// One tile: its first corner in the world, and how far the surface goes past it (the tile's whole span, or less at the surface's far edge)
	struct Tile
	{
		long long x0, z0;
		long long reachX, reachZ;
	};

	// Tile (tx, tz) of a surface from xMin..xMax, zMin..zMax drawn at squares of square units
	inline Tile TileAt(int xMin, int zMin, int xMax, int zMax, int square, int tx, int tz)
	{
		long long const span = (long long)kTileSquares * square;
		Tile tile;

		tile.x0 = xMin + tx * span;
		tile.z0 = zMin + tz * span;
		tile.reachX = xMax - tile.x0 < span ? xMax - tile.x0 : span;
		tile.reachZ = zMax - tile.z0 < span ? zMax - tile.z0 : span;
		return tile;
	}

	// A number inside one of the game's turns (its circle has 4096 steps: GetSin), 0 to 4095, whatever its sign
	inline float Turn(long long value)
	{
		return (float)(((value % 4096) + 4096) % 4096);
	}

	// Where a tile's first corner lies on the picture, in world units, and stock's scales (UScale, VScale: D3D_DrawWaterPatch). The picture
	// is laid over the record's own rectangle (textureXMin.., Drake's trim keeps it whole when the surface is cut to the level), from the
	// repeat the tile starts in, so the numbers stay small on a big surface; with no repeat it is stretched once over the rectangle
	struct Picture
	{
		float x, z;
		float scaleX, scaleZ;
	};

	inline Picture PictureAt(long long x0, long long z0, int repeat, int textureXMin, int textureZMin, int textureXMax, int textureZMax)
	{
		Picture picture;

		if (repeat > 0)
		{
			picture.x = (float)((x0 - textureXMin) % repeat);   // x0 is never below textureXMin: a cut surface lies inside its record
			picture.z = (float)((z0 - textureZMin) % repeat);
			picture.scaleX = picture.scaleZ = 4.0f / (float)repeat;
		}
		else
		{
			picture.x = (float)(x0 - textureXMin);
			picture.z = (float)(z0 - textureZMin);
			picture.scaleX = 4.0f / (float)(textureXMax - textureXMin);   // the reader's rule: each min below its max
			picture.scaleZ = 4.0f / (float)(textureZMax - textureZMin);
		}

		return picture;
	}

	// A ripple, as the game's pool holds it (particle.h RIPPLE)
	struct Ripple
	{
		int active;
		int x, z;
		int amplitude;
		int radius;
	};

	// The ripples that can reach a tile, as water.vsh takes them: four numbers each (x and z from the tile's first corner, the radius, the
	// amplitude), at most `most`, in the pool's order. A ripple not in use, or with no radius, is left out; so is one further than its radius
	// from the tile in x or in z, which adds nothing to any of its corners. Gives back how many were written; *past counts those that could
	// reach the tile but found no room
	inline int RipplesForTile(Ripple const *ripples, int count, Tile const &tile, int most, float *out, int *past)
	{
		int written = 0;

		for (int r = 0; r < count; r++)
		{
			Ripple const &ripple = ripples[r];
			long long const radius = ripple.radius;

			if (!ripple.active || radius <= 0 || ripple.x <= tile.x0 - radius || ripple.x >= tile.x0 + tile.reachX + radius ||
			    ripple.z <= tile.z0 - radius || ripple.z >= tile.z0 + tile.reachZ + radius)
			{
				continue;
			}

			if (written == most)
			{
				(*past)++;
				continue;
			}

			out[written * 4 + 0] = (float)(ripple.x - tile.x0);
			out[written * 4 + 1] = (float)(ripple.z - tile.z0);
			out[written * 4 + 2] = (float)radius;
			out[written * 4 + 3] = (float)ripple.amplitude;
			written++;
		}

		return written;
	}
}
