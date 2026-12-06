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

#include <math.h>     // the wind's sea: its lengths, speeds and ways (WindSea)
#include <stddef.h>   // size_t: the wind's words (WindFromWords)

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

	// Whether a ripple can reach an area (a tile, or a part of one: AreaOf): it is in use, has a radius, and is no further than its radius from
	// the area in x or in z. One further adds nothing to any of the area's corners
	inline bool Reaches(Ripple const &ripple, Tile const &area)
	{
		long long const radius = ripple.radius;

		return ripple.active && radius > 0 && ripple.x > area.x0 - radius && ripple.x < area.x0 + area.reachX + radius &&
		       ripple.z > area.z0 - radius && ripple.z < area.z0 + area.reachZ + radius;
	}

	// The ripples that can reach an area of a tile (the whole tile, or a part of it), as water.vsh takes them: four numbers each (x and z from
	// the TILE's first corner, which the card places every corner from, the radius, the amplitude), at most `most`, in the order given.
	// Gives back how many were written; *past counts those that could reach the area but found no room
	inline int RipplesForArea(Ripple const *ripples, int count, Tile const &tile, Tile const &area, int most, float *out, int *past)
	{
		int written = 0;

		for (int r = 0; r < count; r++)
		{
			Ripple const &ripple = ripples[r];

			if (!Reaches(ripple, area))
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
			out[written * 4 + 2] = (float)ripple.radius;
			out[written * 4 + 3] = (float)ripple.amplitude;
			written++;
		}

		return written;
	}

	// The ripples that can reach an area, copied into `into` in the order given (room for count): a part of the area then looks only at these
	// (AvPxWater_DrawArea). Gives back how many
	inline int RipplesReaching(Ripple const *ripples, int count, Tile const &area, Ripple *into)
	{
		int kept = 0;

		for (int r = 0; r < count; r++)
		{
			if (Reaches(ripples[r], area))
			{
				into[kept++] = ripples[r];
			}
		}

		return kept;
	}

	// A TILE IN QUARTERS (added 2026-12-04 for the AvP port: "unlimit/unbind the algorithm"). The card takes at most 200 ripples
	// for one draw (water.vsh's Ripples[200]: vs_2_0's constants, which every card the game runs on has). A tile that more can reach is drawn
	// as its four quarters instead, each sent only the ripples that can reach it, and a quarter that more still reach as its own four, down to
	// kQuarterDepth (about 16 x 16 squares). Only there is a ripple left out, and the log counts it.
	// The card's grid lists its squares in that same order (Quarters), so every quarter, at every depth, is one run of the grid's triangles:
	// a quarter is drawn from the same grid, with the same corners, as the whole tile.
	// The quarters are numbered as a tree: the whole tile is 0, and quarter q's own four are 4q + 1 to 4q + 4 (low x low z, high x low z,
	// low x high z, high x high z). Each is the squares c0 to c1 - 1 across and r0 to r1 - 1 deep; first is its first square in the grid's
	// order, and it has `squares` of them
	int const kQuarterDepth = 3;
	int const kQuarters = 1 + 4 + 16 + 64;

	struct Quarter
	{
		int first, squares;
		int c0, c1, r0, r1;
	};

	inline void QuarterOf(Quarter *table, int *order, int *next, int q, int depth, int c0, int c1, int r0, int r1)
	{
		table[q].first = *next;
		table[q].c0 = c0;
		table[q].c1 = c1;
		table[q].r0 = r0;
		table[q].r1 = r1;

		if (depth == kQuarterDepth)
		{
			for (int r = r0; r < r1; r++)
			{
				for (int c = c0; c < c1; c++)
				{
					order[(*next)++] = r * kTileSquares + c;
				}
			}
		}
		else
		{
			int const cm = (c0 + c1) / 2, rm = (r0 + r1) / 2;   // 127 squares: 63 and 64, then 31 or 32, then 15 or 16; never none

			QuarterOf(table, order, next, 4 * q + 1, depth + 1, c0, cm, r0, rm);
			QuarterOf(table, order, next, 4 * q + 2, depth + 1, cm, c1, r0, rm);
			QuarterOf(table, order, next, 4 * q + 3, depth + 1, c0, cm, rm, r1);
			QuarterOf(table, order, next, 4 * q + 4, depth + 1, cm, c1, rm, r1);
		}

		table[q].squares = *next - table[q].first;
	}

	// The whole tree (table: kQuarters), and the grid's squares in its order (order: kTileSquares x kTileSquares, each square as z x 127 + x)
	inline void Quarters(Quarter *table, int *order)
	{
		int next = 0;

		QuarterOf(table, order, &next, 0, 0, 0, kTileSquares, 0, kTileSquares);
	}

	// Where quarter q of a tile drawn at squares of `square` lies: its first corner and how far it goes, cut at the surface's far edge (the
	// tile's reach) as the card cuts its corners there. A quarter wholly past that edge is folded flat onto it, and has nothing to draw: false
	inline bool AreaOf(Tile const &tile, int square, Quarter const &q, Tile *area)
	{
		long long const fromX = (long long)q.c0 * square, toX = (long long)q.c1 * square < tile.reachX ? (long long)q.c1 * square : tile.reachX;
		long long const fromZ = (long long)q.r0 * square, toZ = (long long)q.r1 * square < tile.reachZ ? (long long)q.r1 * square : tile.reachZ;

		area->x0 = tile.x0 + fromX;
		area->z0 = tile.z0 + fromZ;
		area->reachX = toX - fromX;
		area->reachZ = toZ - fromZ;
		return area->reachX > 0 && area->reachZ > 0;
	}

	// A WATERFALL'S SHEET (AVPXFALL, avpx_data.h; drawn on the card by AvPxFall_DrawOnCard and shaders/waterfall.vsh): a grid of squares at most
	// kSheetSquare a side, at most kSheetMostSquares of them each way, so at most 16 x 16 corners. length is the lip's, height the sheet's, each
	// more than 0 and at most 2^25 (the reader). The card draws every sheet as one grid of kSheetMostSquares x kSheetMostSquares squares, the
	// corners past the sheet's own cols x rows folded onto its last column and row. Where each corner stands is the shader's sum; the tests
	// keep the same sum on the processor (tests/water_sheet_corner.h, SheetCorner)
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

	// AN AvPx SURFACE'S RINGS, IN THEIR OWN POOL (particle.cpp AvPxRingStorage; added 2026-12-04 for the AvP port): a ring keeps its place until
	// its fade ends it. At most kMostRings at once, a ceiling far above real play (one ring a frame for each thing moving through the water, each
	// lasting 2 seconds at stock's fade and 8 at the slowest: four of them at 60 frames a second keep 1,920), so a level can't make the game
	// eat memory or stall (Tao 1 and 3). Past it a new ring is left out, and the log says so; a living ring is never cut short
	int const kMostRings = 8192;

	// AN AvPx SURFACE'S HEIGHT (the record's height, version 3; added 2026-12-04 for the AvP port): its two waves (stock's 32 and 16) and its
	// rings (stock's 100) at percent of stock's height, 25 to 400, held again here; 100 is stock's
	inline float HeightScale(int percent)
	{
		return (float)HeldPercent(percent) / 100.0f;
	}

	// (THE HEIGHT CUT that stood here, 256 x height / fade, went on 2026-12-05 for the AvP port: an AvPx surface's corners are no longer cut either
	// way. Up they rise as high as the waves and the rings add up to; down they stop at the surface's floor, the record's floor_depth: water.vsh.
	// The rings' own sum is held again, as stock held it, since later that day: THE RINGS' CUT, RingsHeld below)

	// THE WIND'S SEA (added 2026-12-05 for the AvP port, sections 3 and 3b of that day's proposal for the water's wind and one continuous sea): with
	// wind, stock's two straight waves give way to a sea, sent to the card as one list (waterWaves.fxh Waves and WaveWays):
	// - five swells fanned around the wind's way, at 0, +23, -31, +47 and -58 degrees (uneven, so no two line up into a fixed pattern), each with
	//   its own length and real deep water's speed for that length, so their crests keep sliding through each other and no band lasts;
	// - a near-twin for each of the two longest, 8% longer and a few degrees off its way, sharing its height 60 to 40: the two beat, so sets of
	//   bigger waves pass with flatter water between, as on a real sea;
	// - three short waves, the chop, 4.3, 5.1 and 6 squares long (the grid can't draw shorter), never higher than the shortest swell, made
	//   rougher and smoother in patches by the gusts: two long slow waves either side of the wind, drifting downwind.
	// Every wave's crest is a Gerstner crest: as a corner rises and falls it also moves a little along the wave's way, toward the crest, so the
	// crests come short and rounded and the troughs broad, with no flat tops at any setting. The surface's sharpness sets how much: 25% none (a
	// plain sine), 100% half, 400% all; held so the moves' steepness, added up, is never past kMostFold, where the water would start to fold over.
	// No wind gives count 0, and the game sends stock's two waves, as it always did: strength 0, and (Tao 3) a direction or strength that can't be
	int const kMostWaves = 12;          // waterWaves.fxh's Waves[12] and WaveWays[12]
	int const kTicksASecond = 65536;    // the game's frame time (NormalFrameTime) counts 65536 a second
	double const kMostFold = 0.7;       // 1 would fold a crest over itself; 0.7 keeps the water facing well up even at its sharpest crest
	double const kSwellHeights[5] = { 1.0, 0.539, 0.305, 0.1645, 0.0925 };   // the five swells' heights, the longest's 1 (WindSea)
	double const kChopSquares[3] = { 4.3, 5.1, 6.0 };                         // the chop's three lengths, in squares (WindSea)

	// THE SEA'S SIZE (added 2026-12-05 for the AvP port, asked for as "I wanted 1000 = 1000 x 10 game units right, if it's set to 200 it would be a 2
	// meter wave at worse case", the range that has to look right "200x or 300x at worse in a choppy sea"): 0 to kMostSeaSize. 0 is the sea as it
	// was before it, bit for bit. Any other is how high the sea rises where every one of its waves adds up at one place, in tens of units, at strength
	// 100 and the surface's height 100%: 200 is 2 m, 1000 is 10 m. A typical big crest stands lower; a lower strength gives less (200 at strength 50,
	// about 1 m); the surface's height multiplies it. To get it, one growth g (SeaGrowthFor) makes:
	// - the swells and their twins g times as high, and g times as long where g is above 1, so each keeps its steepness and runs at real deep
	//   water's speed for its new length (below 1 they keep their lengths, so the grid still draws them);
	// - the chop the square root of g times as long where g is above 1, and as steep as 1 in 50 times the square root of g, never steeper than 1 in
	//   20 (kChopMostSteep) and never higher than the shortest swell: a real sea's short waves grow far slower than its swell, and steeper as the
	//   wind gets rougher.
	int const kMostSeaSize = 1000;
	double const kChopMostSteep = 0.05;

	// How high the wind's sea at strength 100 rises where all of its waves add up, at the surface's 100%, for a growth g (WindSea's heights)
	inline double SeaRiseAt(int square, double g)
	{
		double const stretch = g > 1.0 ? g : 1.0;
		double const steep = 0.02 * sqrt(g) < kChopMostSteep ? 0.02 * sqrt(g) : kChopMostSteep;
		double const shortest = 0.642 * 100.0 * kSwellHeights[4] * g;
		double rise = 0.0;

		for (int j = 0; j < 5; j++)   // the swells, with their twins' share
		{
			rise += 0.642 * 100.0 * kSwellHeights[j] * g;
		}

		for (int j = 0; j < 3; j++)   // the chop
		{
			double const chop = steep * kChopSquares[j] * square * sqrt(stretch);

			rise += chop < shortest ? chop : shortest;
		}

		return rise;
	}

	// The growth that makes the wind's sea at strength 100 rise size tens of units (size 1 to kMostSeaSize) on squares of square units: found by
	// halving, as the rise only grows with it; 60 halvings find it far closer than a unit's worth
	inline double SeaGrowthFor(int size, int square)
	{
		double const target = 10.0 * size;
		double low = 0.0, high = 1.0;

		while (SeaRiseAt(square, high) < target && high < 1.0e6)
		{
			high *= 2.0;
		}

		for (int i = 0; i < 60; i++)
		{
			double const middle = 0.5 * (low + high);

			if (SeaRiseAt(square, middle) < target)
			{
				low = middle;
			}
			else
			{
				high = middle;
			}
		}

		return high;
	}

	struct SeaWave
	{
		float stepsX, stepsZ;   // how many of the game's steps (4096 a turn) its turn moves for each unit along x and along z, as the card is sent them
		float height;           // how high it rises and falls, in units, at the surface's 100%
		double stepsATick;      // how fast its turn falls, in steps for each tick of the game's frame time, at swell speed 100%
		float wayX, wayZ;       // the way it runs, one long
		float move;             // how far it moves a corner along its way at most (its crest's shape), in units, at the surface's own height
		bool gusty;             // the gusts make it rougher and smoother in patches (the chop)
	};

	struct Sea
	{
		int count;                    // how many waves: 0 with no wind (stock's two)
		SeaWave waves[kMostWaves];
		SeaWave gusts[2];             // the gusts' two long slow waves (their steps and their speed)
		double rise;                  // how high all its waves can add up to, at the surface's 100%
		double sideways;              // how far all their moves can carry a corner sideways, at the surface's own height
	};

	// Real deep water's speed for a wave's length, in units (millimetres) a second: the square root of g (9810 millimetres a second, each second)
	// times the length over 2 pi. Longer waves run faster
	inline double DeepWaterSpeed(double length)
	{
		return sqrt(9810.0 * length / 6.283185307179586);
	}

	// One wave, length units long, running toward degrees (from +z toward +x, as the rain's wind), height high, at speed units a second
	inline SeaWave SeaWaveAt(double degrees, double length, double height, double speed, bool gusty)
	{
		double const way = degrees * 3.141592653589793 / 180.0;
		double const steps = 4096.0 / length;
		SeaWave wave = {};

		wave.wayX = (float)sin(way);
		wave.wayZ = (float)cos(way);
		wave.stepsX = (float)(steps * sin(way));
		wave.stepsZ = (float)(steps * cos(way));
		wave.height = (float)height;
		wave.stepsATick = steps * speed / kTicksASecond;
		wave.gusty = gusty;
		return wave;
	}

	// The sea a wind toward direction (0 to 359 degrees) at strength (1 to 100) raises at size (0 to kMostSeaSize: THE SEA'S SIZE, above; modified
	// 2026-12-05 for the AvP port) on a surface of squares of square units, at its sharpness (percent) and its height (HeightScale's scale, 0.25 to 4)
	inline Sea WindSea(int direction, int strength, int size, int square, int sharpness, double heightScale)
	{
		Sea sea = {};

		if (strength < 1 || strength > 100 || direction < 0 || direction > 359 || size < 0 || size > kMostSeaSize || square < 1 || !(heightScale > 0.0))
		{
			return sea;
		}

		// the size's growth (above); with no size every one of these is exactly 1, and the chop's steepness exactly 1 in 50, as before
		double const grow = size == 0 ? 1.0 : SeaGrowthFor(size, square);
		double const stretch = grow > 1.0 ? grow : 1.0;
		double const chopStretch = sqrt(stretch);
		double const chopSteep = 0.02 * sqrt(grow) < kChopMostSteep ? 0.02 * sqrt(grow) : kChopMostSteep;
		double const s = strength;
		double const longest = (60.0 * s > 4.0 * square / 0.37 ? 60.0 * s : 4.0 * square / 0.37) * stretch;   // the shortest swell never under 4 squares
		double const fan[5] = { 0.0, 23.0, -31.0, 47.0, -58.0 };
		double const lengths[5] = { 1.0, 0.77, 0.61, 0.47, 0.37 };
		double const *const heights = kSwellHeights;
		double const twinTurns[2] = { 4.0, -5.0 };
		double const *const chopSquares = kChopSquares;
		double const chopTurns[3] = { 15.0, -40.0, 62.0 };
		double const shortestHeight = 0.642 * s * heights[4] * grow;

		for (int j = 0; j < 5; j++)   // the swells; the two longest give 40% of their height to their twins, below
		{
			double const length = longest * lengths[j];
			double const height = 0.642 * s * heights[j] * (j < 2 ? 0.6 : 1.0) * grow;

			sea.waves[sea.count++] = SeaWaveAt(direction + fan[j], length, height, DeepWaterSpeed(length), false);
		}

		for (int j = 0; j < 2; j++)   // their twins
		{
			double const length = 1.08 * longest * lengths[j];

			sea.waves[sea.count++] = SeaWaveAt(direction + fan[j] + twinTurns[j], length, 0.4 * 0.642 * s * heights[j] * grow, DeepWaterSpeed(length), false);
		}

		for (int j = 0; j < 3; j++)   // the chop: as steep as 1 in 50 at strength 100 (steeper with the size), never higher than the shortest swell
		{
			double const length = chopSquares[j] * square * chopStretch;
			double const steep = chopSteep * length * s / 100.0;

			sea.waves[sea.count++] = SeaWaveAt(direction + chopTurns[j], length, steep < shortestHeight ? steep : shortestHeight, DeepWaterSpeed(length), true);
		}

		// the gusts: 37 and 52 metres long, 40 degrees either side of the wind, their patches drifting downwind at a metre a second and 4 cm a
		// second more for each step of strength
		double const drift = (1000.0 + 40.0 * s) * cos(40.0 * 3.141592653589793 / 180.0);

		sea.gusts[0] = SeaWaveAt(direction + 40.0, 37000.0, 0.0, drift, false);
		sea.gusts[1] = SeaWaveAt(direction - 40.0, 52000.0, 0.0, drift, false);

		// the crests' shape, from the sharpness: 25% none, 100% half, 400% all; then held so the moves' steepness, added up, is at most kMostFold
		double shape = 0.25 * log2(HeldPercent(sharpness) / 25.0);
		double steepness = 0.0;

		shape = shape < 0.0 ? 0.0 : (shape > 1.0 ? 1.0 : shape);

		for (int j = 0; j < sea.count; j++)
		{
			double const x = sea.waves[j].stepsX, z = sea.waves[j].stepsZ;

			steepness += sqrt(x * x + z * z) * 6.283185307179586 / 4096.0 * sea.waves[j].height * heightScale;
		}

		if (shape * steepness > kMostFold)
		{
			shape = kMostFold / steepness;
		}

		for (int j = 0; j < sea.count; j++)
		{
			sea.waves[j].move = (float)(shape * sea.waves[j].height * heightScale);
			sea.rise += sea.waves[j].height;
			sea.sideways += sea.waves[j].move;
		}

		return sea;
	}

	// A wave's turn at (x, z) after ticks of the game's frame time, at the surface's swell speed (percent, held as stock's waves' is), kept inside
	// one turn (0 to 4096). Worked out in 64 bits, from the same steps the card is sent, so where two tiles meet their corners agree to a rounding
	inline float SeaTurn(SeaWave const &wave, long long x, long long z, long long ticks, int swellPercent)
	{
		double const turn = (double)wave.stepsX * (double)x + (double)wave.stepsZ * (double)z
		                    - wave.stepsATick * (double)ticks * HeldPercent(swellPercent) / 100.0;
		double const inside = fmod(turn, 4096.0);

		return (float)(inside < 0.0 ? inside + 4096.0 : inside);
	}

	// THE SEA'S HEIGHT AT ONE POINT, ON THE PROCESSOR (added 2026-12-05 for the AvP port, for the view's waterline: where the eye's near plane meets
	// the water, the picture is split into its half above the water and its half below). The same sums as waterWaves.fxh's SeaAt and water.vsh, for
	// one point of the world instead of a grid's corners, in 64 bits:
	// - with no wind, stock's two waves, each bent by the surface's sharpness; with wind, the wind's sea, its chop made rougher and smoother by the
	//   gusts;
	// - with wind, the crests move the water sideways too, so the water drawn at (x, z) is a still water's point that its moves carry there. That
	//   point is found by Newton's steps: start at (x, z); each step goes back by how far the moves miss, over how fast they change there. The moves
	//   always change slower than the point does (WindSea holds their steepness to kMostFold, 0.7, and the ease at the surface's edges adds at most a
	//   quarter more), so every point of the water has exactly one such point, and the steps reach it to within kSeaClose in a few (kSeaMostSteps at
	//   the most; *missed says how close they came);
	// - the rings at that still point (RingLiftAt, for each, as much of it as has come in: RingGrownIn, since 2026-12-05), their sum held to 256 up
	//   or down (RingsHeld: THE RINGS' CUT, since 2026-12-05);
	// - all of it at the surface's height, and never deeper than its floor.
	// The card draws these sums at its grid's corners only, each cut to a whole unit, with flat triangles between them, which can sag from the sums
	// by many units where the waves or rings are short for the squares: SeaDrawnAt (below) gives the water as drawn.
	// The game's play never sees any of it: swimming, splashes and the cloak still test the still surface (CheckForObjectsInWater)
	double const kSeaStep = 6.283185307179586 / 4096.0;   // one of the game's 4096 steps of a circle, in radians (waterWaves.fxh kStep)
	int const kSeaMostSteps = 16;                         // the most Newton's steps for one point
	double const kSeaClose = 1.0 / 1024.0;                // close enough: a 1024th of a unit

	// One surface's sea as the card has it this frame
	struct SeaSurface
	{
		Sea sea;                            // WindSea's for the surface (count 0: no wind, stock's two waves)
		long long stockSwell;               // stock's two waves' clock: SwellPhase(the game's CloakingPhase, the surface's swell speed)
		long long ticks;                    // the wind's waves' clock (the sea's own, d3d_render.cpp seaTicks)
		int swellPercent;                   // the surface's swell speed, as its record gives it
		int square;                         // its squares' size
		int sharpness, ringEdge;            // its sharpness and its rings' eased edge, in percent, as its record gives them
		float heightScale;                  // HeightScale of its height
		int floorDepth;                     // its floor
		long long xMin, zMin, xMax, zMax;   // its rectangle

		// THE CALM (added 2026-12-05 for the AvP port): the byte the card reads at corner (i, j) of tile (tx, tz), 0 under a roof to 255 open to
		// the sky (the per-corner stream's calm, d3d_render.cpp AvPxWaterStream_CornerCalm, for surface calmSurface); false when there is none to
		// read. With wind, the wind's waves at a corner are faded by it, as water.vsh fades them (SeaCornerAt). nullptr: open everywhere
		bool (*calmAt)(int s, int tx, int tz, int i, int j, int *calm);
		int calmSurface;
	};

	// What the sums give for one point
	struct SeaPoint
	{
		double waves;            // the sea's waves there, at the surface's 100% (y is down: below 0 is up)
		double stillX, stillZ;   // the still water's point that the wind's crests carry to (x, z): (x, z) itself with no wind
		double missed;           // how far from (x, z) that point's moves really carry it, after the steps
		int steps;               // how many steps it took
	};

	// waterWaves.fxh's Shaped: a sine, s, bent by the surface's sharpness (its percent over 100, as the card is sent it)
	inline double SeaShaped(double s, int sharpness)
	{
		float const k = (float)sharpness / 100.0f;
		double const power = k < 0.25f ? 0.25 : (k > 4.0f ? 4.0 : (double)k);
		double const size = fabs(s) > 1.0e-6 ? fabs(s) : 1.0e-6;

		return k == 1.0f ? s : (s > 0.0 ? 1.0 : (s < 0.0 ? -1.0 : 0.0)) * pow(size, power);
	}

	// A number of the game's steps kept inside one turn, in radians
	inline double SeaRadians(double steps)
	{
		double const inside = fmod(steps, 4096.0);

		return (inside < 0.0 ? inside + 4096.0 : inside) * kSeaStep;
	}

	// A wind wave's turn at (x, z), in radians: SeaTurn's sum, at any point
	inline double SeaWaveRadians(SeaWave const &wave, double x, double z, long long ticks, int swellPercent)
	{
		return SeaRadians((double)wave.stepsX * x + (double)wave.stepsZ * z - wave.stepsATick * (double)ticks * HeldPercent(swellPercent) / 100.0);
	}

	// waterWaves.fxh's GustAt: how rough the chop is at (x, z), 0.3 to 1
	inline double SeaGustAt(SeaSurface const &surface, double x, double z)
	{
		double const first = 0.5 + 0.5 * sin(SeaWaveRadians(surface.sea.gusts[0], x, z, surface.ticks, surface.swellPercent));
		double const second = 0.5 + 0.5 * sin(SeaWaveRadians(surface.sea.gusts[1], x, z, surface.ticks, surface.swellPercent));

		return 0.3 + 0.7 * first * second;
	}

	// How much of the wind's moves is kept at p along one side of the surface (none at its edge, all from reach in: waterWaves.fxh's SeaAt), and in
	// *change how fast that changes along that side
	inline double SeaEase(double p, double low, double high, double reach, double *change)
	{
		double const fromLow = p - low, fromHigh = high - p;
		double const kept = (fromLow < fromHigh ? fromLow : fromHigh) / reach;

		*change = (kept > 0.0 && kept < 1.0) ? (fromLow < fromHigh ? 1.0 : -1.0) / reach : 0.0;
		return kept < 0.0 ? 0.0 : (kept > 1.0 ? 1.0 : kept);
	}

	// The wind's moves at the still point (x, z), and how fast they change, in change: x's along x, x's along z, z's along x, z's along z (the
	// gusts' own change is left out: their waves are 37 m long and more, and the steps only need to know it roughly)
	inline void SeaMovesAt(SeaSurface const &surface, double x, double z, double *moveX, double *moveZ, double change[4])
	{
		Sea const &sea = surface.sea;
		double const gust = SeaGustAt(surface, x, z);
		double sumX = 0.0, sumZ = 0.0, xx = 0.0, xz = 0.0, zx = 0.0, zz = 0.0;

		for (int j = 0; j < sea.count && j < kMostWaves; j++)
		{
			SeaWave const &wave = sea.waves[j];
			double const turn = SeaWaveRadians(wave, x, z, surface.ticks, surface.swellPercent);
			double const most = (double)wave.move * (wave.gusty ? gust : 1.0);
			double const c = cos(turn);
			double const bend = -most * sin(turn) * kSeaStep;   // how fast most times the cosine changes, for each of the wave's steps

			sumX += wave.wayX * most * c;
			sumZ += wave.wayZ * most * c;
			xx += wave.wayX * bend * wave.stepsX;
			xz += wave.wayX * bend * wave.stepsZ;
			zx += wave.wayZ * bend * wave.stepsX;
			zz += wave.wayZ * bend * wave.stepsZ;
		}

		// eased within the larger of a square and 4 times all the moves of the surface's edges, as the card works it out (in floats)
		float const square = (float)surface.square, fourMoves = 4.0f * (float)sea.sideways;
		double const reach = square > fourMoves ? square : fourMoves;
		double easeXChange = 0.0, easeZChange = 0.0;
		double const easeX = SeaEase(x, (double)surface.xMin, (double)surface.xMax, reach, &easeXChange);
		double const easeZ = SeaEase(z, (double)surface.zMin, (double)surface.zMax, reach, &easeZChange);

		// toward each crest: less the sum
		*moveX = -sumX * easeX;
		*moveZ = -sumZ * easeZ;
		change[0] = -(xx * easeX + sumX * easeXChange);
		change[1] = -xz * easeX;
		change[2] = -zx * easeZ;
		change[3] = -(zz * easeZ + sumZ * easeZChange);
	}

	// The sea's waves at the still point (x, z), at the surface's 100% (y is down)
	inline double SeaWavesAt(SeaSurface const &surface, double x, double z)
	{
		Sea const &sea = surface.sea;

		if (sea.count == 0)   // stock's two, as AvPxWater_DrawOnCard sends them: x + z + the swell, and x - 2z + half the swell
		{
			return 32.0 * SeaShaped(sin(SeaRadians(x + z + (double)surface.stockSwell)), surface.sharpness)
			       + 16.0 * SeaShaped(sin(SeaRadians(x - 2.0 * z + (double)(surface.stockSwell / 2))), surface.sharpness);
		}

		double const gust = SeaGustAt(surface, x, z);
		double waves = 0.0;

		for (int j = 0; j < sea.count && j < kMostWaves; j++)
		{
			SeaWave const &wave = sea.waves[j];

			waves += (double)wave.height * (wave.gusty ? gust : 1.0) * sin(SeaWaveRadians(wave, x, z, surface.ticks, surface.swellPercent));
		}

		return waves;
	}

	// THE RINGS' FADE IN (added 2026-12-05 for the AvP port; waterWaves.fxh RingGrownIn, the same on the card): how much of a ring has come in by
	// its radius, in world units whatever the surface's squares: none at its birth's 200 (particle.cpp AddRippleAt), half at 1300, all of it from
	// 2400 on, by a smooth step between (HLSL's smoothstep). A young ring is too few of the grid's corners across to be drawn, and a wake of them
	// was drawn as a jagged trench (Colony)
	double const kRingBorn = 200.0;
	double const kRingGrown = 2400.0;

	inline double RingGrownIn(double radius)
	{
		double const share = (radius - kRingBorn) / (kRingGrown - kRingBorn);
		double const held = share < 0.0 ? 0.0 : (share > 1.0 ? 1.0 : share);

		return held * held * (3.0 - 2.0 * held);
	}

	// waterWaves.fxh's RingLift: one ring's lift at the still point (x, z), at the surface's 100%, as much of it as has come in (RingGrownIn): none
	// from a ring not in use, or past its radius
	inline double RingLiftAt(Ripple const &ring, double x, double z, int sharpness, int ringEdge)
	{
		if (!ring.active || ring.radius <= 0)
		{
			return 0.0;
		}

		double const dx = x - ring.x, dz = z - ring.z;
		double const distance = sqrt(dx * dx + dz * dz);

		if (!(distance < ring.radius))
		{
			return 0.0;
		}

		float const edge = (float)ringEdge / 100.0f;
		double const e = edge < 0.0f ? 0.0 : (edge > 1.0f ? 1.0 : (double)edge);
		double const t = distance / ring.radius;

		return ring.amplitude * SeaShaped(sin(t * 4090.0 * kSeaStep), sharpness) * (1.0 - e * t * t * (3.0 - 2.0 * t)) * RingGrownIn((double)ring.radius);
	}

	// THE RINGS' CUT (added 2026-12-05 for the AvP port; waterWaves.fxh RingsHeld, the same on the card): the rings' summed lift at a corner, held to
	// 256 up or down as stock's EffectOfRipples held it, before the surface's height (so the cut is 256 times that height: stock's own at 100%).
	// Stock kept 100 rings; AvPx keeps up to kMostRings, and one thing wading makes a ring a frame, about 120 alive at once, which summed with no
	// cut stood up as two walls 1.4 to 4.7 m high along its wake (seen in Colony). The sea's waves are never cut: a big sea is meant to stand high
	double const kRingsMostLift = 256.0;

	inline double RingsHeld(double rings)
	{
		return rings < -kRingsMostLift ? -kRingsMostLift : (rings > kRingsMostLift ? kRingsMostLift : rings);
	}

	// The still water's point the wind's crests carry to (x, z), and the sea's waves there (above). False for a point that isn't a number or is
	// further out than any level (Tao 3: it comes from the eye's place)
	inline bool SeaPointAt(SeaSurface const &surface, double x, double z, SeaPoint *point)
	{
		if (!(fabs(x) < 1.0e9) || !(fabs(z) < 1.0e9))
		{
			return false;
		}

		double px = x, pz = z, missed = 0.0;
		int steps = 0;

		while (surface.sea.count > 0)
		{
			double moveX = 0.0, moveZ = 0.0, change[4] = { 0.0, 0.0, 0.0, 0.0 };

			SeaMovesAt(surface, px, pz, &moveX, &moveZ, change);

			double const offX = px + moveX - x, offZ = pz + moveZ - z;

			missed = sqrt(offX * offX + offZ * offZ);

			if (missed < kSeaClose || steps == kSeaMostSteps)
			{
				break;
			}

			// Newton's step: back by the miss, over how fast the point and its moves change together (1 and the moves' change)
			double const a = 1.0 + change[0], b = change[1], c = change[2], d = 1.0 + change[3];
			double const across = a * d - b * c;

			if (across > 0.01)
			{
				px -= (d * offX - b * offZ) / across;
				pz -= (a * offZ - c * offX) / across;
			}
			else   // a plain step back by the miss (never needed while the moves change slower than the point)
			{
				px -= offX;
				pz -= offZ;
			}

			steps++;
		}

		point->waves = SeaWavesAt(surface, px, pz);
		point->stillX = px;
		point->stillZ = pz;
		point->missed = missed;
		point->steps = steps;
		return true;
	}

	// THE WATER AS THE CARD DRAWS IT, AT A POINT (added 2026-12-05 for the AvP port, for the view's waterline, which has to meet the drawn water to the
	// pixel): the card draws a surface as a grid of corners, a square apart from its first corner (the last ones held at its far edges), each at the
	// sums above, cut down to a whole unit and moved by the wind's moves, with flat triangles between them (d3d_render.cpp CardGrid_Ready: each square
	// as its corners (0, 0), (1, 0), (0, 1) and (1, 0), (1, 1), (0, 1)). So here: the still point the moves carry to (x, z) (SeaPointAt), its square
	// and those around it, the drawn triangle that holds (x, z), and its three corners' heights, each counting as much as (x, z) is near it.
	// The card cuts a corner to a whole unit toward 0 (water.vsh's trunc; 2026-12-05's one-off proof on the software path matched it at every corner)
	int const kSeaLook = 2;   // the squares looked at around the still point's own, each way

	// One corner of the grid as the card draws it: where it is drawn, and how far below the still surface (y is down), cut as the card cuts it
	struct SeaCorner
	{
		double x, z;
		double offset;
	};

	// The corner cx squares across and cz deep from the surface's first corner (its still place held at the far edges, as water.vsh's here), as
	// tile (tx, tz) draws it. With wind, its waves are faded by the calm that tile's stream holds there (THE CALM, SeaSurface; modified 2026-12-05
	// for the AvP port): only the waves, never the rings, and never the moves, as water.vsh. False when the calm can't be read
	inline bool SeaCornerAt(SeaSurface const &surface, Ripple const *rings, int ringCount, long long cx, long long cz, long long tx, long long tz,
	                        SeaCorner *corner)
	{
		long long const alongX = surface.xMin + cx * surface.square, alongZ = surface.zMin + cz * surface.square;
		double const stillX = (double)(alongX < surface.xMax ? alongX : surface.xMax), stillZ = (double)(alongZ < surface.zMax ? alongZ : surface.zMax);
		double lift = SeaWavesAt(surface, stillX, stillZ);
		double moveX = 0.0, moveZ = 0.0, change[4] = { 0.0, 0.0, 0.0, 0.0 };

		if (surface.sea.count > 0 && surface.calmAt)
		{
			long long const i = cx - tx * kTileSquares, j = cz - tz * kTileSquares;
			int calm = 0;

			if (i < 0 || j < 0 || i > kTileSquares || j > kTileSquares || tx > 0x7fffffff || tz > 0x7fffffff ||
			    !surface.calmAt(surface.calmSurface, (int)tx, (int)tz, (int)i, (int)j, &calm))
			{
				return false;
			}

			lift *= (calm < 0 ? 0.0 : (calm > 255 ? 255.0 : (double)calm)) / 255.0;
		}

		// the rings, summed apart from the waves and held (THE RINGS' CUT, RingsHeld; modified 2026-12-05 for the AvP port)
		double ringsLift = 0.0;

		for (int r = 0; r < ringCount; r++)
		{
			ringsLift += RingLiftAt(rings[r], stillX, stillZ, surface.sharpness, surface.ringEdge);
		}

		lift += RingsHeld(ringsLift);

		if (surface.sea.count > 0)
		{
			SeaMovesAt(surface, stillX, stillZ, &moveX, &moveZ, change);
		}

		double const cut = trunc(lift * surface.heightScale);

		corner->x = stillX + moveX;
		corner->z = stillZ + moveZ;
		corner->offset = cut < (double)surface.floorDepth ? cut : (double)surface.floorDepth;
		return true;
	}

	// How much each corner of the triangle a, b, c counts at (x, z): from 0 to 1 each inside it, adding up to 1. False for a triangle with no area
	inline bool SeaShares(SeaCorner const &a, SeaCorner const &b, SeaCorner const &c, double x, double z, double share[3])
	{
		double const area = (b.x - a.x) * (c.z - a.z) - (c.x - a.x) * (b.z - a.z);

		if (!(fabs(area) > 1.0e-9))
		{
			return false;
		}

		share[1] = ((x - a.x) * (c.z - a.z) - (c.x - a.x) * (z - a.z)) / area;
		share[2] = ((b.x - a.x) * (z - a.z) - (x - a.x) * (b.z - a.z)) / area;
		share[0] = 1.0 - share[1] - share[2];
		return true;
	}

	// What SeaDrawnAt gives
	struct SeaDrawn
	{
		double offset;     // how far below the still surface the drawn water stands at (x, z) (y is down: below 0 is above)
		SeaPoint point;    // the still point the wind's moves carry there
		bool nearest;      // true where no drawn triangle around it held (x, z), and the nearest one's was taken (never seen in the proof)
	};

	// The drawn water at (x, z), with only the rings that can reach the squares around it (rings, ringCount). False for a point that isn't a number,
	// a surface with no squares, or (with wind) a corner whose calm can't be read (SeaCornerAt)
	inline bool SeaDrawnAt(SeaSurface const &surface, Ripple const *rings, int ringCount, double x, double z, SeaDrawn *drawn)
	{
		if (surface.square < 1 || surface.xMax <= surface.xMin || surface.zMax <= surface.zMin || !SeaPointAt(surface, x, z, &drawn->point))
		{
			return false;
		}

		// the still point's square, held inside the surface's squares
		long long const lastX = (surface.xMax - surface.xMin + surface.square - 1) / surface.square - 1;
		long long const lastZ = (surface.zMax - surface.zMin + surface.square - 1) / surface.square - 1;
		double const squareX = floor((drawn->point.stillX - (double)surface.xMin) / surface.square);
		double const squareZ = floor((drawn->point.stillZ - (double)surface.zMin) / surface.square);
		long long const cx = squareX < 0.0 ? 0 : (squareX > (double)lastX ? lastX : (long long)squareX);
		long long const cz = squareZ < 0.0 ? 0 : (squareZ > (double)lastZ ? lastZ : (long long)squareZ);

		// the corners around it, each worked out once, as it is first needed, as the tile whose square needs it draws it (two tiles draw the corners
		// on their shared edge: each its own, with its own calm)
		int const side = 2 * kSeaLook + 2;
		SeaCorner corners[side * side];
		bool made[side * side] = { false };
		long long madeBy[side * side][2] = {};
		double bestLeast = -1.0e300, bestOffset = 0.0;

		for (int around = 0; around <= kSeaLook; around++)   // its own square first, then a ring of squares around it, then the next
		{
			for (int dz = -around; dz <= around; dz++)
			{
				for (int dx = -around; dx <= around; dx++)
				{
					long long const qx = cx + dx, qz = cz + dz;

					if ((dx != -around && dx != around && dz != -around && dz != around) || qx < 0 || qz < 0 || qx > lastX || qz > lastZ)
					{
						continue;
					}

					SeaCorner const *at[4];
					long long const tx = qx / kTileSquares, tz = qz / kTileSquares;   // the tile this square is drawn in

					for (int k = 0; k < 4; k++)   // (0, 0), (1, 0), (0, 1), (1, 1)
					{
						int const i = (dz + kSeaLook + k / 2) * side + (dx + kSeaLook + k % 2);

						if (!made[i] || madeBy[i][0] != tx || madeBy[i][1] != tz)
						{
							if (!SeaCornerAt(surface, rings, ringCount, qx + k % 2, qz + k / 2, tx, tz, &corners[i]))
							{
								return false;
							}

							made[i] = true;
							madeBy[i][0] = tx;
							madeBy[i][1] = tz;
						}

						at[k] = &corners[i];
					}

					SeaCorner const *const triangles[2][3] = { { at[0], at[1], at[2] }, { at[1], at[3], at[2] } };

					for (auto const &t : triangles)
					{
						double share[3];

						if (!SeaShares(*t[0], *t[1], *t[2], x, z, share))
						{
							continue;
						}

						double const least = share[0] < share[1] ? (share[0] < share[2] ? share[0] : share[2]) : (share[1] < share[2] ? share[1] : share[2]);
						double const offset = share[0] * t[0]->offset + share[1] * t[1]->offset + share[2] * t[2]->offset;

						if (least >= -1.0e-9)
						{
							drawn->offset = offset;
							drawn->nearest = false;
							return true;
						}

						if (least > bestLeast)
						{
							// the nearest yet: its corners' heights with the shares held inside it
							double const held[3] = { share[0] > 0.0 ? share[0] : 0.0, share[1] > 0.0 ? share[1] : 0.0, share[2] > 0.0 ? share[2] : 0.0 };
							double const sum = held[0] + held[1] + held[2];

							bestLeast = least;
							bestOffset = (held[0] * t[0]->offset + held[1] * t[1]->offset + held[2] * t[2]->offset) / (sum > 0.0 ? sum : 1.0);
						}
					}
				}
			}
		}

		drawn->offset = bestOffset;
		drawn->nearest = true;
		return true;
	}

	// THE WIND'S WORDS (the console's WATERWIND; added 2026-12-05 for the AvP port, until the level file carries a wind): "<direction> <strength>"
	// or "<direction> <strength> <size>", whole numbers, 0 to 359, 0 to 100 and 0 to kMostSeaSize (the size since 2026-12-05 for the AvP port; left
	// out, 0: the sea as it was), apart by spaces. Anything else gives false and changes nothing (Tao 3: typed words are hostile)
	inline bool WindFromWords(char const *words, size_t length, int *direction, int *strength, int *size)
	{
		int numbers[3] = { 0, 0, 0 };
		size_t at = 0;

		for (int n = 0; n < 3; n++)
		{
			int const mostDigits = n < 2 ? 3 : 4;
			int digits = 0;

			while (at < length && (words[at] == ' ' || words[at] == '\t'))
			{
				at++;
			}

			if (n == 2 && at == length)   // the size left out
			{
				break;
			}

			while (at < length && words[at] >= '0' && words[at] <= '9' && digits <= mostDigits)
			{
				numbers[n] = numbers[n] * 10 + (words[at] - '0');
				digits++;
				at++;
			}

			if (digits == 0 || digits > mostDigits)
			{
				return false;
			}
		}

		while (at < length && (words[at] == ' ' || words[at] == '\t'))
		{
			at++;
		}

		if (at != length || numbers[0] > 359 || numbers[1] > 100 || numbers[2] > kMostSeaSize)
		{
			return false;
		}

		*direction = numbers[0];
		*strength = numbers[1];
		*size = numbers[2];
		return true;
	}

	// THE WIND'S LAUNCH WORD (-renderwaterwind=<direction>,<strength>,<size>; added 2026-12-05 for the AvP port, for a run's pictures of a bigger
	// sea): what follows its '=', length letters of it. Exactly three numbers with one comma between each two, in WATERWIND's ranges, like
	// 90,50,200; anything else gives false and changes nothing (Tao 3: a launch word is hostile)
	inline bool WindFromLaunchWord(char const *value, size_t length, int *direction, int *strength, int *size)
	{
		char words[16] = { 0 };   // "359,100,1000" is the longest good one: 12 letters
		int commas = 0;
		bool good = value != nullptr && length > 0 && length < sizeof(words) && value[0] != ',' && value[length - 1] != ',';

		for (size_t i = 0; good && i < length; i++)
		{
			bool const comma = value[i] == ',';

			good = value[i] != ' ' && value[i] != '\t' && !(comma && i + 1 < length && value[i + 1] == ',');   // no gaps; no number left out
			commas += comma ? 1 : 0;
			words[i] = comma ? ' ' : value[i];
		}

		return good && commas == 2 && WindFromWords(words, length, direction, strength, size);
	}
}
