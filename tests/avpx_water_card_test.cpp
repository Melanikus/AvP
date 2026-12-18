// avpx_water_card_test.cpp: THE SUMS AvPx's WATER ON THE CARD MAKES ON THE PROCESSOR (avpx/game/weather-water/avpx_water_card.h; Frost, 2026-11-29, C3 of
// AvP-docs/director/avpx-beta3-proper-code.md). Each sum AvPxWater_DrawOnCard hands water.vsh is tried at its edges: a tile at the surface's
// far edge, the picture's origin with and without a repeat, a turn of a negative number, and the ripples a tile takes, at their boundaries
// and past the 200 the card takes; and the rings' summed lift at a corner, held as stock held it (THE RINGS' CUT, added 2026-12-05), each ring
// coming in as it spreads (THE RINGS' FADE IN, added the same day).
//
// Each check prints "ok" or "FAILED"; the last line says "<n> checks, <m> failed", and the test gives back 1 when any failed.

#include <math.h>
#include <stdio.h>

#include <string>
#include <vector>

#include "avpx_water_card.h"
#include "water_sheet_corner.h"   // where a sheet's corner stands, the shader's sum kept for the tests (moved here 2026-12-06)
#include "avpx_data_rules.h"   // the reader's bounds, which the rings' must agree with (added 2026-12-04 for the AvP port)

static int checks = 0, checksFailed = 0;

static void Check(bool ok, std::string const &what)
{
	checks++;
	checksFailed += ok ? 0 : 1;
	printf("  %s  %s\n", ok ? "ok    " : "FAILED", what.c_str());
}

int main()
{
	using namespace AvPxWaterCard;

	printf("THE TILES\n");
	{
		long long const span = 127LL * 500;   // 63,500: a tile at stock's 500-unit squares

		Tile const first = TileAt(-9000, 1500, -1000, 7000, 500, 0, 0);
		Check(first.x0 == -9000 && first.z0 == 1500 && first.reachX == 8000 && first.reachZ == 5500, "a 8 m x 5.5 m pool: one tile, its reach the pool's own size");

		Tile const whole = TileAt(0, 0, 200000, 200000, 500, 1, 3);
		Check(whole.x0 == span && whole.z0 == 3 * span && whole.reachX == span && whole.reachZ == 200000 - 3 * span,
		      "tile (1, 3) of a 200 m square, its last deep: a whole span across, and only the 9.5 m left of the surface deep");

		Tile const far = TileAt(-(1 << 24), -(1 << 24), 1 << 24, 1 << 24, 1 << 19, 0, 0);
		Check(far.x0 == -(1 << 24) && far.reachX == 1LL << 25, "the widest surface the reader takes, at a big square: one tile reaching all 2^25 (no 32-bit sum)");
	}

	printf("THE TURNS\n");
	{
		Check(Turn(0) == 0.0f && Turn(4095) == 4095.0f && Turn(4096) == 0.0f, "0 and 4095 are themselves, and 4096 is a whole turn: 0");
		Check(Turn(-1) == 4095.0f && Turn(-4097) == 4095.0f, "a negative number lands inside the turn too: -1 is 4095");
		Check(Turn((1LL << 25) + 5) == 5.0f && Turn(-(3LL << 25) - 3) == 4093.0f, "a sum past 32 bits still lands in the turn");
	}

	printf("THE PICTURE\n");
	{
		Picture const repeat = PictureAt(-9000 + 63500, 1500, 4000, -9000, 1500, -1000, 7000);
		Check(repeat.x == (float)(63500 % 4000) && repeat.z == 0.0f && repeat.scaleX == 1.0f / 1000.0f && repeat.scaleZ == repeat.scaleX,
		      "with a 4 m repeat: from the repeat the tile starts in (63,500 % 4000), stock's scale 4 / 4000");

		Picture const stretched = PictureAt(-9000, 1500, 0, -9000, 1500, -1000, 7000);
		Check(stretched.x == 0.0f && stretched.z == 0.0f && stretched.scaleX == 4.0f / 8000.0f && stretched.scaleZ == 4.0f / 5500.0f,
		      "with none: stretched once over the record's own 8 m x 5.5 m");

		// Drake's trim: the surface is cut to the level, but the picture is laid over the record's own rectangle, so a cut tile starts inside it
		Picture const cut = PictureAt(-5000, 1500, 0, -9000, 1500, -1000, 7000);
		Check(cut.x == 4000.0f && cut.scaleX == 4.0f / 8000.0f, "a surface cut at x -5000: its first tile is 4 m into the record's own picture");
	}

	printf("THE RIPPLES A TILE TAKES\n");
	{
		Tile const tile = TileAt(0, 0, 10000, 10000, 500, 0, 0);   // 0..10000 both ways
		float out[200 * 4];
		int past = 0;

		Ripple const edge[] = {
			{ 1, 5000, 5000, 100, 200 },          // in the middle: taken
			{ 1, -199, 5000, 100, 200 },          // 199 short of the tile, radius 200: reaches it, taken
			{ 1, -200, 5000, 100, 200 },          // exactly its radius off: adds nothing, left out
			{ 1, 10199, 5000, 100, 200 },         // 199 past the far edge: taken
			{ 1, 10200, 5000, 100, 200 },         // exactly its radius past: left out
			{ 0, 5000, 5000, 100, 200 },          // not in use: left out
			{ 1, 5000, 5000, 100, 0 },            // no radius: left out
			{ 1, 5000, -100000, 100, 200 },       // far off in z: left out
		};
		int const taken = RipplesForArea(edge, 8, tile, tile, 200, out, &past);   // the whole tile as the area

		Check(taken == 3 && past == 0, "3 of 8 taken: the middle one and those 199 short and 199 past, none at exactly its radius, unused or with no radius");
		Check(out[0] == 5000.0f && out[1] == 5000.0f && out[2] == 200.0f && out[3] == 100.0f, "each as four numbers: x and z from the tile's corner, radius, amplitude");
		Check(out[4] == -199.0f && out[8] == 10199.0f, "in the pool's order, x from the tile's first corner (-199, 10199)");

		std::vector<Ripple> many(256, Ripple{ 1, 5000, 5000, 100, 200 });
		past = 0;
		int const capped = RipplesForArea(many.data(), (int)many.size(), tile, tile, 200, out, &past);

		Check(capped == 200 && past == 56, "256 that all reach the tile: 200 taken, the card's most, and 56 counted past it");

		Tile const away = TileAt(100000, 100000, 110000, 110000, 500, 0, 0);
		past = 0;
		Check(RipplesForArea(many.data(), (int)many.size(), away, away, 200, out, &past) == 0 && past == 0, "a tile far from them all takes none, and none is past");
	}

	printf("A WATERFALL'S SHEET\n");
	{
		SheetGrid const small = SheetGridFor(4500, 3709);
		Check(small.cols == 3 && small.rows == 2, "a 4.5 m lip and a 3.7 m fall: 3 x 2 squares, each at most 2 m");

		SheetGrid const big = SheetGridFor(1 << 25, 1 << 25);
		Check(big.cols == 15 && big.rows == 15, "the widest and tallest the reader takes: held at 15 x 15 squares, 16 x 16 corners");

		int along = 0, y = 0;

		SheetCorner(-7000, 4500, -3500, 3709, small, 0, 0, &along, &y);
		Check(along == -7000 && y == -3500, "the first corner: the lip's start, at the top");
		SheetCorner(-7000, 4500, -3500, 3709, small, small.cols, small.rows, &along, &y);
		Check(along == -2500 && y == 209, "the last corner: the lip's end, at the foot, exactly");
		SheetCorner(-(1 << 24), 1 << 25, -(1 << 24), 1 << 25, big, big.cols, big.rows, &along, &y);
		Check(along == (1 << 24) && y == (1 << 24), "and on the widest sheet the reader takes (2^25 x 15 squares still fits 32 bits)");

		float u = 0.0f, v = 0.0f;

		SheetPicture(-7000, -3500, 4000, -7000, -2500, -3500, 209, 0.0, &u, &v);
		Check(u == 0.0f && v == 0.0f, "the first corner is the picture's corner");
		SheetPicture(-3000, 500, 4000, -7000, -2500, -3500, 209, 1000.0, &u, &v);
		Check(u == 1.0f && v == 0.75f, "a 4 m repeat: 4 m along is one picture, and 4 m down less 1 m run is three quarters");
		SheetPicture(-2500, 209, 0, -7000, -2500, -3500, 209, 0.0, &u, &v);
		Check(u == 1.0f && v == 1.0f, "no repeat: stretched once, the last corner at the picture's far corner");
		SheetPicture(-5000, -3500, 0, -9000, -1000, -3500, 209, 0.0, &u, &v);
		Check(u == 0.5f, "a sheet cut to the level: its first corner halfway along the record's own picture");
	}

	printf("A SHEET'S PICTURE RUNNING DOWN\n");
	{
		double const second = SheetScrolled(0.0, 3000, 65536, 4000, -3500, 209);
		Check(second == 3000.0, "3000 a second for a second: 3000 units run");
		Check(SheetScrolled(second, 3000, 65536, 4000, -3500, 209) == 2000.0, "and another second: 6000, kept inside the 4 m repeat as 2000");
		Check(SheetScrolled(0.0, 3709, 65536, 0, -3500, 209) == 0.0, "no repeat: kept inside the record's own height (3709 a second over 3709 is a whole turn)");
		Check(SheetScrolled(0.0, 0, 65536, 4000, -3500, 209) == 0.0, "a still picture stays still");
	}

	printf("THE FOOT'S RIPPLES\n");
	{
		int share = 0, made = 0;

		for (int frame = 0; frame < 60; frame++)
		{
			made += FallRipplesNow(&share, 1092);   // 60 frames a second, in the game's 65536ths (1092 x 60 = 65520)
		}

		Check(made == 7, "60 frames at 60 a second: 7 ripples, the eighth's last part carried to the next frame");

		share = 0;
		made = 0;

		for (int frame = 0; frame < 250; frame++)
		{
			made += FallRipplesNow(&share, 262);   // 4 ms frames, 250 a second: the frame rate stock's spray stopped at
		}

		Check(made == 7, "250 frames of 4 ms: 7 as well, so a fast machine loses none (stock's spray made 0 there)");

		share = 60000;
		int const longFrame = FallRipplesNow(&share, 65536 * 10);
		Check(longFrame == 4 && share == 0, "a 10-second frame: at most 4 in one frame, and its leftover isn't saved up");

		share = 0;
		Check(FallRipplesNow(&share, 0) == 0 && share == 0, "a frame of no time: none");
	}

	printf("AN AvPx SURFACE'S RINGS: THEIR SPREAD AND FADE, EXACT AT ANY FRAME RATE (added 2026-12-04 for the AvP port)\n");
	{
		Check(kLeastPercent == AvPxRules::kWaterLeastPercent && kMostPercent == AvPxRules::kWaterMostPercent, "the rings' bounds are the reader's: 25 to 400");
		Check(HeldPercent(0) == 100 && HeldPercent(100) == 100 && HeldPercent(25) == 25 && HeldPercent(400) == 400, "0 is stock's 100; the bounds are kept");
		Check(HeldPercent(24) == 25 && HeldPercent(-1) == 25 && HeldPercent(INT_MIN) == 25 && HeldPercent(401) == 400 && HeldPercent(INT_MAX) == 400,
		      "past them, held at them");

		// One second, as 64 frames of 1024 (65536 in all): a ring's radius and its fade at 25, 100 and 400 percent
		int const percents[3] = { 25, 100, 400 };
		int const spreadAfter[3] = { 600, 2400, 9600 }, fadeAfter[3] = { 12, 50, 200 };

		for (int p = 0; p < 3; p++)
		{
			int spread = 0, fade = 0, spreadCarry = 0, fadeCarry = 0;

			for (int frame = 0; frame < 64; frame++)
			{
				spread += RippleStep(kRingSpread, percents[p], 1024, &spreadCarry);
				fade += RippleStep(kRingFade, percents[p], 1024, &fadeCarry);
			}

			Check(spread == spreadAfter[p] && fade == fadeAfter[p], "at " + std::to_string(percents[p]) + "%, after a second: grown " + std::to_string(spread)
			      + " (" + std::to_string(spreadAfter[p]) + "), faded " + std::to_string(fade) + " (" + std::to_string(fadeAfter[p]) + ")");
		}

		// 60 frames a second as the game counts them (16 and 17 ms: 1048 and 1114), 30 of each. Stock's sum, MUL_FIXED (what is left over
		// dropped), fades nothing; the carried sum fades as it should
		int stockFade = 0, fade = 0, fadeCarry = 0, spread = 0, spreadCarry = 0;
		long long time = 0;

		for (int frame = 0; frame < 60; frame++)
		{
			int const frameTime = frame % 2 ? 1114 : 1048;

			stockFade += (int)(((long long)kRingFade * frameTime) >> 16);
			fade += RippleStep(kRingFade, 100, frameTime, &fadeCarry);
			spread += RippleStep(kRingSpread, 100, frameTime, &spreadCarry);
			time += frameTime;
		}

		Check(stockFade == 0, "stock's sum at 60 frames a second: nothing faded in a second (so a stock ring lasts until its place is used again)");
		Check(fade == (int)(50 * time / 65536) && spread == (int)(2400 * time / 65536), "the carried sum: 49 faded and 2375 grown in those "
		      + std::to_string(time) + " 65536ths (" + std::to_string(fade) + ", " + std::to_string(spread) + ")");

		// The longest a ring lasts: from 100 at 25% fade, gone (below 0) after 101 units, 8.08 seconds; 0.5 s at 400%. At 1 ms frames (65)
		// and at the game's longest frame (16384) the same
		for (int const frameTime : { 65, 1092, 16384 })
		{
			int amplitude = 100, carry = 0;
			long long lasted = 0;

			while (amplitude >= 0 && lasted < 65536LL * 60)
			{
				amplitude -= RippleStep(kRingFade, 25, frameTime, &carry);
				lasted += frameTime;
			}

			Check(lasted >= 65536LL * 8 && lasted <= 65536LL * 81 / 10 + frameTime, "at 25% fade, frames of " + std::to_string(frameTime) + ": a ring lasts "
			      + std::to_string(lasted * 1000 / 65536) + " ms: 8 s to 8.1 s, and at most the frame it ends in");
		}

		int amplitude = 100, carry = 0, frames = 0;

		while (amplitude >= 0)
		{
			amplitude -= RippleStep(kRingFade, 400, 1024, &carry);
			frames++;
		}

		Check(frames == 33, "at 400% fade: gone after 33 frames of 1024, about half a second (" + std::to_string(frames) + ")");

		// The longest frame, the biggest percent: a sum past 32 bits, and no more than a quarter second's growth
		carry = 0;
		Check(RippleStep(kRingSpread, 400, 16384, &carry) == 2400 && carry == 0, "400% for a quarter-second frame: 2400 grown, nothing left over");
		carry = 100 * 65536 - 1;
		Check(RippleStep(kRingFade, 25, 1, &carry) == 1 && carry == 1249, "a carry one part short of a unit, and 1250 parts more: one unit, 1249 parts kept");
	}

	printf("AN AvPx SURFACE'S SWELL (added 2026-12-04 for the AvP port)\n");
	{
		bool same = true;

		for (int const phase : { 0, 1, -1, 2047, 4095, 4096, 123456789, INT_MAX, INT_MIN })
		{
			same = same && SwellPhase(phase, 100) == phase && SwellPhase(phase, 100) / 2 == phase / 2 && SwellPhase(phase, 0) == phase;
		}

		Check(same, "at 100% (and 0, stock's): the game's clock itself, and its half the same whole number, so the waves move exactly as before");
		Check(SwellPhase(4096, 25) == 1024 && SwellPhase(4096, 400) == 16384 && SwellPhase(4096, 250) == 10240, "25%, 400%, 250%: a quarter, four times, two and a half");
		Check(SwellPhase(INT_MAX, 400) == 4LL * INT_MAX && SwellPhase(INT_MIN, 400) == 4LL * INT_MIN, "400% of the clock's ends: past 32 bits, still exact");
		Check(SwellPhase(4096, 1000) == 16384 && SwellPhase(4096, -5) == 1024, "a percent past its bounds is held here too");
	}

	// THE RINGS' CUT (added 2026-12-05 for the AvP port): the rings' summed lift at a corner held to 256 up or down before the surface's height, the
	// sea's waves never. The corners are SeaCornerAt's, as the view's waterline reads them. A surface with no wind (stock's two waves), its clock at
	// 0 and its sharpness 100%: at the corner (0, 0) both waves are exactly 0, and at (1024, 0) both are at their top, 32 + 16 = 48 down. A ring of
	// radius 4090 is at its full amplitude exactly 1024 from its middle (a quarter of its 4090 steps: a sine of 1) and at minus its amplitude exactly
	// 3072 from it, so every sum here is exact. (y is down: a lift above 0 is down, as the corner's offset is)
	printf("THE RINGS' CUT (added 2026-12-05 for the AvP port)\n");
	{
		SeaSurface surface = {};
		surface.square = 1024;
		surface.sharpness = 100;
		surface.ringEdge = 0;
		surface.heightScale = 1.0f;
		surface.floorDepth = 100000;
		surface.xMax = 8192;
		surface.zMax = 8192;

		auto const cornerOffset = [&](std::vector<Ripple> const &rings, long long cx) {
			SeaCorner corner = {};
			bool const read = SeaCornerAt(surface, rings.data(), (int)rings.size(), cx, 0, 0, 0, &corner);
			return read ? corner.offset : -99999.0;
		};

		std::vector<Ripple> const none;
		std::vector<Ripple> const crests(20, Ripple{ 1, 1024, 0, 100, 4090 });    // the corner (0, 0) is 1024 from their middle: +100 each
		std::vector<Ripple> const troughs(20, Ripple{ 1, 3072, 0, 100, 4090 });   // 3072 from it: -100 each
		std::vector<Ripple> const one(1, Ripple{ 1, 1024, 0, 100, 4090 });
		std::vector<Ripple> const justUnder(3, Ripple{ 1, 1024, 0, 85, 4090 });   // 255 in all

		Check(cornerOffset(none, 0) == 0.0 && cornerOffset(none, 1) == 48.0, "the waves alone: 0 at (0, 0), 48 at (1024, 0) (the test's own ground)");
		Check(cornerOffset(crests, 0) == 256.0, "20 rings at their crest, 2000 uncut: held at +256 (" + std::to_string(cornerOffset(crests, 0)) + ")");
		Check(cornerOffset(troughs, 0) == -256.0, "20 rings at their trough, -2000 uncut: held at -256 (" + std::to_string(cornerOffset(troughs, 0)) + ")");
		Check(cornerOffset(one, 0) == 100.0, "one ring alone is as it was: 100");
		Check(cornerOffset(justUnder, 0) == 255.0, "a pile summing to 255 is as it was: 255");

		surface.heightScale = 2.0f;
		Check(cornerOffset(crests, 0) == 512.0 && cornerOffset(troughs, 0) == -512.0 && cornerOffset(one, 0) == 200.0,
		      "at the surface's height 200%: the cut is 512 up and down, and one ring 200 (the height comes after the cut)");
		surface.heightScale = 1.0f;

		// the corner (1024, 0), at the waves' top: 20 rings centred at (0, 0) are 1024 from it
		std::vector<Ripple> const crestsThere(20, Ripple{ 1, 0, 0, 100, 4090 });
		Check(cornerOffset(crestsThere, 1) == 304.0, "the waves' 48 and a full pile: 304, the waves added past the rings' 256 and never cut (" +
		      std::to_string(cornerOffset(crestsThere, 1)) + ")");

		Check(RingsHeld(2000.0) == 256.0 && RingsHeld(-2000.0) == -256.0 && RingsHeld(256.0) == 256.0 && RingsHeld(-255.5) == -255.5 && RingsHeld(0.0) == 0.0,
		      "RingsHeld itself: past 256 either way held there, 256 and under as they were");
	}

	// THE RINGS' FADE IN (added 2026-12-05 for the AvP port): a ring comes in by its radius, none of it at its birth's 200, half at 1300, all of it
	// from 2400 on, and the rings' sum is held after that. Rings a quarter of their radius from the corner (0, 0) are all at the same turn of their
	// wave (1022.5 of the 4096 steps: a sine just under 1), so with nothing faded each would lift the same; each is tried against that
	printf("THE RINGS' FADE IN (added 2026-12-05 for the AvP port)\n");
	{
		Check(RingGrownIn(200.0) == 0.0 && RingGrownIn(100.0) == 0.0 && RingGrownIn(1300.0) == 0.5 && RingGrownIn(2400.0) == 1.0 &&
		      RingGrownIn(9000.0) == 1.0, "RingGrownIn: none at the birth's 200 or under, half at 1300, all of it at 2400 and past");
		Check(RingGrownIn(750.0) == 0.15625 && RingGrownIn(1850.0) == 0.84375,
		      "a smooth step between: a quarter of the way in, 0.15625; three quarters, 0.84375 (slow at both ends)");

		double const unfaded = 100.0 * sin(0.25 * 4090.0 * kSeaStep);   // a ring of amplitude 100 a quarter of its radius away, as the sum was before
		Ripple const grown{ 1, 600, 0, 100, 2400 }, older{ 1, 1000, 0, 100, 4000 }, half{ 1, 325, 0, 100, 1300 }, born{ 1, 50, 0, 100, 200 };

		Check(unfaded > 99.99 && RingLiftAt(grown, 0.0, 0.0, 100, 0) == unfaded && RingLiftAt(older, 0.0, 0.0, 100, 0) == unfaded,
		      "rings of 2400 and 4000: exactly as before the fade (" + std::to_string(RingLiftAt(grown, 0.0, 0.0, 100, 0)) + ")");
		Check(RingLiftAt(half, 0.0, 0.0, 100, 0) == 0.5 * unfaded, "a ring of 1300: half its lift (" + std::to_string(RingLiftAt(half, 0.0, 0.0, 100, 0)) + ")");
		Check(RingLiftAt(born, 0.0, 0.0, 100, 0) == 0.0, "a ring just born, of 200: no lift at all");

		SeaSurface surface = {};
		surface.square = 1024;
		surface.sharpness = 100;
		surface.ringEdge = 0;
		surface.heightScale = 1.0f;
		surface.floorDepth = 100000;
		surface.xMax = 8192;
		surface.zMax = 8192;

		auto const cornerOffset = [&](std::vector<Ripple> const &rings) {
			SeaCorner corner = {};
			bool const read = SeaCornerAt(surface, rings.data(), (int)rings.size(), 0, 0, 0, 0, &corner);
			return read ? corner.offset : -99999.0;
		};

		Check(cornerOffset(std::vector<Ripple>(8, half)) == 256.0,
		      "8 rings of 1300, 800 had they all come in, 400 faded and summed: held at 256 all the same (" +
		      std::to_string(cornerOffset(std::vector<Ripple>(8, half))) + ")");
		Check(cornerOffset(std::vector<Ripple>(4, half)) == 199.0,
		      "4 rings of 1300: faded before the hold, 199.9995 cut to a whole 199, where all of them in would be held at 256 (" +
		      std::to_string(cornerOffset(std::vector<Ripple>(4, half))) + ")");
		Check(cornerOffset(std::vector<Ripple>(120, born)) == 0.0, "120 rings just born, a wade's worth at a ring a frame: nothing at all");
	}

	printf("%d checks, %d failed\n", checks, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
