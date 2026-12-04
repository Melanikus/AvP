// avpx_water_card.h: THE SUMS AvPx's WATER ON THE CARD, AND ITS WATERFALLS, MAKE ON THE PROCESSOR, with no game around them, so a unit test
// can reach every one (Frost, 2026-11-29, C3 and C4 of AvP-docs/director/avpx-beta3-proper-code.md). AvPxWater_DrawOnCard (d3d_render.cpp) draws each water surface as
// tiles of one grid of kTileSquares x kTileSquares squares; for each tile it works out, here: where the tile lies and how far the surface
// goes past its first corner, where its first corner lies on the picture, the turns of stock's two waves, and the ripples that can reach it.
// water.vsh does the rest on the card.
//
// HOSTILE NUMBERS (Tao 3): every place here comes from a level's AVPXWATR record, which the reader holds within +-2^24 and cuts to the
// level's box, and whose square and tile counts it keeps small (AvPxRules::WaterTiles and WaterTilesInBudget: at most 4096 tiles in a level);
// every sum is done in 64 bits.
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

	// A WATERFALL'S SHEET (AVPXFALL, avpx_data.h; drawn on the card by AvPxFall_DrawOnCard and shaders/waterfall.vsh): a grid of squares at most
	// kSheetSquare a side, at most kSheetMostSquares of them each way, so at most 16 x 16 corners. length is the lip's, height the sheet's, each
	// more than 0 and at most 2^25 (the reader). The card draws every sheet as one grid of kSheetMostSquares x kSheetMostSquares squares, the
	// corners past the sheet's own cols x rows folded onto its last column and row
	int const kSheetSquare = 2000;
	int const kSheetMostSquares = 15;

	struct SheetGrid
	{
		int cols, rows;
	};

	inline SheetGrid SheetGridFor(int length, int height)
	{
		SheetGrid grid;

		grid.cols = length / kSheetSquare + 1 < kSheetMostSquares ? length / kSheetSquare + 1 : kSheetMostSquares;
		grid.rows = height / kSheetSquare + 1 < kSheetMostSquares ? height / kSheetSquare + 1 : kSheetMostSquares;
		return grid;
	}

	// Corner (c, r) of the sheet: its place along the lip and its height, the first corner at the lip's start and the top, the last at its
	// end and the foot, exactly. The sums are 64-bit
	inline void SheetCorner(int from, int length, int topY, int height, SheetGrid grid, int c, int r, int *along, int *y)
	{
		*along = from + (int)((long long)length * c / grid.cols);
		*y = topY + (int)((long long)height * r / grid.rows);
	}

	// A corner's place on the sheet's picture, laid over the record's own sheet (its lip from textureFrom to textureTo, its top textureTop to
	// its foot textureBottom: a sheet cut to the level still looks as it would whole), repeating every repeat units, or stretched once over
	// it with none; v less how far the picture has run down
	inline void SheetPicture(int along, int y, int repeat, int textureFrom, int textureTo, int textureTop, int textureBottom, double scrolled, float *u, float *v)
	{
		double const acrossSize = repeat ? (double)repeat : (double)(textureTo - textureFrom);
		double const downSize = repeat ? (double)repeat : (double)(textureBottom - textureTop);

		*u = (float)((along - textureFrom) / acrossSize);
		*v = (float)((y - textureTop - scrolled) / downSize);
	}

	// How much the picture's u and v grow for each unit along the lip and down the sheet, as SheetPicture lays it (waterfall.vsh's Picture.zw):
	// one repeat every repeat units, or the record's own sheet once with none
	inline void SheetPictureSteps(int repeat, int textureFrom, int textureTo, int textureTop, int textureBottom, float *uPerUnit, float *vPerUnit)
	{
		double const acrossSize = repeat ? (double)repeat : (double)(textureTo - textureFrom);
		double const downSize = repeat ? (double)repeat : (double)(textureBottom - textureTop);

		*uPerUnit = (float)(1.0 / acrossSize);
		*vPerUnit = (float)(1.0 / downSize);
	}

	// How far a sheet's picture has run down after a frame: scroll units a second for normalFrameTime (the game's frame, in 65536ths of a
	// second), kept inside one repeat of the picture (or the record's own height with none), so the numbers stay small however long it runs
	inline double SheetScrolled(double before, int scroll, int normalFrameTime, int repeat, int textureTop, int textureBottom)
	{
		double const period = repeat ? (double)repeat : (double)(textureBottom - textureTop);
		double const scrolled = before + scroll * (normalFrameTime / 65536.0);

		return scrolled - period * (double)(long long)(scrolled / period);
	}

	// THE FOOT'S RIPPLES on the water it lands in: kFallRipplesASecond a second, the part of one carried in *share (65536ths) to the next
	// frame so no frame rate loses them (stock's spray thinned with the frame rate), at most kFallMostRipplesAFrame in one frame, and a long
	// frame's leftover isn't saved up. Gives back how many to make now
	int const kFallRipplesASecond = 8;
	int const kFallMostRipplesAFrame = 4;

	inline int FallRipplesNow(int *share, int normalFrameTime)
	{
		long long carried = (long long)*share + (long long)kFallRipplesASecond * normalFrameTime;
		int now = 0;

		while (carried >= 65536 && now < kFallMostRipplesAFrame)
		{
			carried -= 65536;
			now++;
		}

		*share = carried < 65536 ? (int)carried : 0;
		return now;
	}

	// AN AvPx SURFACE'S RINGS (added 2026-12-04 for the AvP port). A stock ring grows 2400 units a second and fades 50 from 100, each frame's
	// part worked out as MUL_FIXED(2400 or 50, the frame), which drops what is left over: at 50 frames a second and more none of the fade is
	// left, so a stock ring fades only on longer frames. A ring on an AvPx surface spreads and fades at its surface's own percent of those,
	// 25 to 400 (the record's ripple_spread and ripple_fade), and carries what is left over to the next frame, so it is exact at any frame
	// rate: at 100 a ring lasts 2 seconds, at 25 about 8 (the longest), at 400 half a second
	int const kRingSpread = 2400;
	int const kRingFade = 50;
	int const kLeastPercent = 25;   // as the reader's (AvPxRules::kWaterLeastPercent, kWaterMostPercent: avpx_water_card_test checks they agree)
	int const kMostPercent = 400;

	// A surface's percent as a ring or a wave takes it: 0 is stock's 100; any other held from kLeastPercent to kMostPercent
	inline int HeldPercent(int percent)
	{
		return percent == 0 ? 100 : (percent < kLeastPercent ? kLeastPercent : (percent > kMostPercent ? kMostPercent : percent));
	}

	// How many whole units a ring grows (or fades) this frame: perSecond at percent of it, for frameTime (the game's frame, in 65536ths of a
	// second, 1 to 16384), with *carry the part of a unit left over from earlier frames, in 100 x 65536ths, which then keeps what is left now.
	// Every sum is 64-bit: 2400 x 400 x 16384 is past 32 bits
	inline int RippleStep(int perSecond, int percent, int frameTime, int *carry)
	{
		long long const unit = 100LL * 65536;
		long long const carried = (long long)*carry + (long long)perSecond * percent * frameTime;
		long long const now = carried / unit;

		*carry = (int)(carried - now * unit);
		return (int)now;
	}

	// THE SWELL of an AvPx surface (added 2026-12-04 for the AvP port): its two waves run at percent of stock's pace (the record's swell_speed,
	// 25 to 400, held again here; 100 is stock's), from the game's clock of turns, CloakingPhase. The cloaks run on that clock too, so it is
	// only read here, never changed. At 100 this is the clock itself, so a surface at stock's swell moves exactly as before
	inline long long SwellPhase(int phase, int percent)
	{
		return (long long)phase * HeldPercent(percent) / 100;
	}
}
