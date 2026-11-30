// avpx_water_card_test.cpp: THE SUMS AvPx's WATER ON THE CARD MAKES ON THE PROCESSOR (3dc/avp/avpx_water_card.h; Frost, 2026-11-29, C3 of
// AvP-docs/director/avpx-beta3-proper-code.md). Each sum AvPxWater_DrawOnCard hands water.vsh is tried at its edges: a tile at the surface's
// far edge, the picture's origin with and without a repeat, a turn of a negative number, and the ripples a tile takes, at their boundaries
// and past the 200 the card takes.
//
// Each check prints "ok" or "FAILED"; the last line says "<n> checks, <m> failed", and the test gives back 1 when any failed.

#include <math.h>
#include <stdio.h>

#include <string>
#include <vector>

#include "avpx_water_card.h"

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
		int const taken = RipplesForTile(edge, 8, tile, 200, out, &past);

		Check(taken == 3 && past == 0, "3 of 8 taken: the middle one and those 199 short and 199 past, none at exactly its radius, unused or with no radius");
		Check(out[0] == 5000.0f && out[1] == 5000.0f && out[2] == 200.0f && out[3] == 100.0f, "each as four numbers: x and z from the tile's corner, radius, amplitude");
		Check(out[4] == -199.0f && out[8] == 10199.0f, "in the pool's order, x from the tile's first corner (-199, 10199)");

		std::vector<Ripple> many(256, Ripple{ 1, 5000, 5000, 100, 200 });
		past = 0;
		int const capped = RipplesForTile(many.data(), (int)many.size(), tile, 200, out, &past);

		Check(capped == 200 && past == 56, "256 that all reach the tile: 200 taken, the card's most, and 56 counted past it");

		Tile const away = TileAt(100000, 100000, 110000, 110000, 500, 0, 0);
		past = 0;
		Check(RipplesForTile(many.data(), (int)many.size(), away, 200, out, &past) == 0 && past == 0, "a tile far from them all takes none, and none is past");
	}

	printf("%d checks, %d failed\n", checks, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
