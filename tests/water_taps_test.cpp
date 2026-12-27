// The test for the water sources and drains (avpx/game/weather-water/water_taps.h: a source pours litres a second onto the floor under it, a drain takes water out
// while its surface stands above the drain's height). Written 2026-12-27 for the AvP port (the flood's proof of a source and a drain).
// The rows run the header's own sums, as the card's pass has them line for line (avpx/shaders/hlsl/snowCardTaps.psh): one cell's water after a step; a pool
// filled by a source and held by a drain; which cells and which sheet a tap gets on a made map; what a launch word may say; and numbers that are no numbers.
// Heights are y in mm, y grows DOWN as in the level: a place 300 mm above a floor has a y 300 SMALLER than the floor's.
//
// Each check prints "ok" or "FAILED"; the last line says "<n> checks, <m> failed", and the test gives back 1 when any failed.

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <string>
#include <vector>

#include "water_taps.h"

static int checks = 0, checksFailed = 0;

static void Check(bool ok, std::string const &what)
{
	checks++;
	checksFailed += ok ? 0 : 1;
	printf("  %s  %s\n", ok ? "ok    " : "FAILED", what.c_str());
}

static bool Near(double a, double b, double within = 1.0e-6)
{
	return a >= b - within && a <= b + within;
}

// a map of cellsX x cellsZ cells of 1 m at the world's middle, one sheet, every cell real ground at groundY that holds 10 m
static std::vector<float> Sheet(int cellsX, int cellsZ, float groundY, float share = 1.0f)
{
	std::vector<float> cells((size_t)cellsX * (size_t)cellsZ * 4u);

	for (size_t c = 0; c < (size_t)cellsX * (size_t)cellsZ; c++)
	{
		cells[c * 4u + 0u] = 1.0f;
		cells[c * 4u + 1u] = share;
		cells[c * 4u + 2u] = 10000.0f;
		cells[c * 4u + 3u] = groundY;
	}

	return cells;
}

int main()
{
	using namespace AvPxWaterTaps;

	double const step = 1.0 / 60.0;

	printf("one cell's water after a step: the source first, then the drain\n");
	{
		Check(Near(After(0.0, 0.0, 10000.0, 60.0, 0.0, 0.0, false, step), 1.0), "a source of 60 mm a second adds 1 mm in a step of a sixtieth of a second");
		Check(Near(After(9999.5, 0.0, 10000.0, 60.0, 0.0, 0.0, false, step), 10000.0), "and never past the most the cell holds");
		Check(Near(After(500.0, 0.0, 10000.0, 0.0, 0.0, 0.0, false, step), 500.0), "a cell with no tap keeps its water");
		// a ground at y 0, a drain 300 mm above it: y -300 (y grows down)
		Check(Near(After(500.0, 0.0, 10000.0, 0.0, 600.0, -300.0, true, step), 490.0), "a drain 300 mm over the floor takes its rate, 10 mm a step, from 500 mm of water");
		Check(Near(After(305.0, 0.0, 10000.0, 0.0, 600.0, -300.0, true, step), 300.0), "and stops at its own height: 305 mm comes down to the 300 it leaves, not to 295");
		Check(Near(After(200.0, 0.0, 10000.0, 0.0, 600.0, -300.0, true, step), 200.0), "water under the drain's height is left alone");
		Check(Near(After(200.0, 0.0, 10000.0, 0.0, 600.0, 300.0, true, step), 190.0) && Near(After(4.0, 0.0, 10000.0, 0.0, 600.0, 300.0, true, step), 0.0),
			"a drain at or under the floor leaves nothing standing, and takes no more than there is");
		Check(Near(After(300.0, 0.0, 10000.0, 600.0, 600.0, -300.0, true, step), 300.0), "a source and a drain of the same rate on one cell at the drain's height: the pool stays");
		Check(Near(After(500.0, 0.0, 10000.0, 0.0, 600.0, -300.0, false, step), 500.0), "a rate with no drain marked takes nothing");
	}

	printf("a pool filled by a source and held by a drain\n");
	{
		// one cell, a source of 120 mm a second, a drain of 600 mm a second at most set 250 mm over the floor
		double water = 0.0, most = 0.0;

		for (int s = 0; s < 60 * 20; s++)
		{
			water = After(water, 0.0, 10000.0, 120.0, 600.0, -250.0, true, step);
			most = water > most ? water : most;
		}

		Check(Near(water, 250.0, 1.0e-3) && most <= 250.0 + 2.0 + 1.0e-3, "after 20 s it stands at the drain's height, 250 mm, and never rose past it by more than a step's pour");

		// the same with a drain slower than the source: it rises, at the difference of the two
		water = 0.0;

		for (int s = 0; s < 60 * 10; s++)
		{
			water = After(water, 0.0, 10000.0, 120.0, 60.0, -250.0, true, step);
		}

		// 250 mm in 250/120 s, then 60 mm a second net for the rest
		Check(Near(water, 250.0 + (10.0 - 250.0 / 120.0) * 60.0, 3.0), "a drain slower than the source lets the pool rise, by the difference of the two rates");
	}

	printf("which cells a tap gets, on a made map\n");
	{
		// 10 x 10 cells of 1 m, the low corner at (-5000, -5000); every floor at y 0
		std::vector<std::vector<float> > const one = { Sheet(10, 10, 0.0f) };
		std::vector<std::vector<float> > taps;
		std::vector<Laid> laid;
		Ask source;

		source.kind = kSource;
		source.x = 500.0;      // the middle of cell (5, 5)
		source.y = -2000.0;    // 2 m above the floor
		source.z = 500.0;
		source.litres = 100.0;
		source.radius = 100.0;

		Check(Lay(10, 10, -5000.0, -5000.0, 1000.0, one, { source }, &taps, &laid) && taps.size() == 1 && laid.size() == 1 && laid[0].cells == 1 && laid[0].noGround == 0,
			"a source smaller than a cell lands on the one cell its place is in");
		Check(Near(taps[0][(5 * 10 + 5) * 4], 100.0) && Near(laid[0].mmASecond, 100.0), "100 litres a second on one cell of 1 m is 100 mm a second");

		long long with = 0;

		for (size_t c = 0; c < 100; c++)
		{
			with += taps[0][c * 4] > 0.0f ? 1 : 0;
		}

		Check(with == 1 && Any(taps), "and no other cell is sent anything");

		source.radius = 1600.0;   // the cells whose middle lies within 1.6 m of (500, 500): 9 of them
		Check(Lay(10, 10, -5000.0, -5000.0, 1000.0, one, { source }, &taps, &laid) && laid[0].cells == 9 && Near(laid[0].mmASecond, 100.0 / 9.0, 1.0e-4),
			"a wider source shares its litres over the cells whose middle it covers: 9 cells, a ninth each");

		double sum = 0.0;

		for (size_t c = 0; c < 100; c++)
		{
			sum += taps[0][c * 4];
		}

		Check(Near(sum, 100.0, 1.0e-3), "and what the cells are sent adds up to what was asked");

		source.x = 20000.0;   // off the map
		Check(Lay(10, 10, -5000.0, -5000.0, 1000.0, one, { source }, &taps, &laid) && laid[0].cells == 0 && !Any(taps), "a source off the map lands nowhere, and nothing is sent");
	}

	printf("which sheet: the first ground at or under the tap\n");
	{
		// two sheets: a roof at y -3000 (sheet 0, under the sky) over a floor at y 0 (sheet 1, under cover)
		std::vector<std::vector<float> > const two = { Sheet(4, 4, -3000.0f), Sheet(4, 4, 0.0f, 0.0f) };
		std::vector<std::vector<float> > taps;
		std::vector<Laid> laid;
		Ask tap;

		tap.kind = kSource;
		tap.x = 1500.0;
		tap.z = 1500.0;        // cell (1, 1) of a map whose low corner is (0, 0)
		tap.litres = 10.0;
		tap.radius = 100.0;

		tap.y = -5000.0;       // above the roof
		Check(Lay(4, 4, 0.0, 0.0, 1000.0, two, { tap }, &taps, &laid) && taps[0][5 * 4] > 0.0f && taps[1][5 * 4] == 0.0f, "a source above the roof pours onto the roof");

		tap.y = -1500.0;       // between the roof and the floor
		Check(Lay(4, 4, 0.0, 0.0, 1000.0, two, { tap }, &taps, &laid) && taps[0][5 * 4] == 0.0f && taps[1][5 * 4] > 0.0f, "a source under the roof pours onto the floor under it");

		tap.y = 50.0;          // a hair under the floor's level
		Check(Lay(4, 4, 0.0, 0.0, 1000.0, two, { tap }, &taps, &laid) && taps[1][5 * 4] > 0.0f, "a source set 50 mm under the floor's level still finds that floor");

		tap.y = 500.0;         // well under every ground
		Check(Lay(4, 4, 0.0, 0.0, 1000.0, two, { tap }, &taps, &laid) && laid[0].cells == 0 && laid[0].noGround == 1 && !Any(taps), "a source under every ground pours nothing, and the cell is counted");

		// the roof is the back of a ceiling (its share of the rain is -1): passed over
		std::vector<std::vector<float> > const back = { Sheet(4, 4, -3000.0f, -1.0f), Sheet(4, 4, 0.0f, 0.0f) };

		tap.y = -5000.0;
		Check(Lay(4, 4, 0.0, 0.0, 1000.0, back, { tap }, &taps, &laid) && taps[0][5 * 4] == 0.0f && taps[1][5 * 4] > 0.0f, "the back of a ceiling is passed over: the water goes on to the ground under it");

		// a drain in the room under the roof works on the floor's sheet, and keeps its height
		Ask drain;

		drain.kind = kDrain;
		drain.x = 1500.0;
		drain.z = 1500.0;
		drain.y = -300.0;      // 300 mm over the floor
		drain.litres = 60.0;
		drain.radius = 100.0;

		Check(Lay(4, 4, 0.0, 0.0, 1000.0, two, { drain }, &taps, &laid) && taps[0][5 * 4 + 3] == 0.0f && taps[1][5 * 4 + 3] == 1.0f && Near(taps[1][5 * 4 + 1], 60.0) && Near(taps[1][5 * 4 + 2], -300.0),
			"a drain under the roof is on the floor's sheet, with its rate and its height, and the roof's cell has none");

		// two drains on one cell: the rates add, the lower one's height (the larger y) is kept
		Ask lower = drain;

		lower.y = -100.0;
		Check(Lay(4, 4, 0.0, 0.0, 1000.0, two, { drain, lower }, &taps, &laid) && Near(taps[1][5 * 4 + 1], 120.0) && Near(taps[1][5 * 4 + 2], -100.0), "two drains on one cell add their rates and keep the lower height");
	}

	printf("what a launch word may say\n");
	{
		std::vector<Ask> asked;
		std::vector<std::string> lines;

		ReadWord("35013,-4488,-27513,200", kSource, &asked, &lines);
		Check(asked.size() == 1 && asked[0].kind == kSource && asked[0].x == 35013.0 && asked[0].y == -4488.0 && asked[0].z == -27513.0 && asked[0].litres == 200.0 && asked[0].radius == kSourceRadius && lines.size() == 1,
			"x,y,z,litres is one source, with the radius a source has when none is said");

		ReadWord("1,2,3,50,750;4,5,6,7.5", kDrain, &asked, &lines);
		Check(asked.size() == 3 && asked[1].kind == kDrain && asked[1].radius == 750.0 && asked[2].litres == 7.5 && asked[2].radius == kDrainRadius, "two drains with a ';' between them, the first with its own radius");

		size_t const before = asked.size();
		char const *const bad[] = { "", "1,2,3", "1,2,3,4,5,6", "1,2,x,4", "1,2,3,-4", "1,2,3,100001", "1,2,3,4,10", "1,2,3,4,100001", "99999999,2,3,4", "1e5,2,3,4", "1,,3,4", "1,2,3,4.5.6", "--1,2,3,4",
			"1234567890123456,2,3,4" };

		for (char const *const text : bad)
		{
			ReadWord(text, kSource, &asked, &lines);
		}

		Check(asked.size() == before, "a value with too few or too many numbers, a letter, a rate or a radius or a place out of range, or a number written another way adds no tap");

		std::string many;

		for (int i = 0; i < 12; i++)
		{
			many += std::string(i ? ";" : "") + "1,2,3,4";
		}

		asked.clear();
		ReadWord(many.c_str(), kSource, &asked, &lines);
		Check((int)asked.size() == kMostAsked, "no more than the most of one kind are taken from a word");

		ReadWord("7,8,9,10 -dev", kSource, &asked, &lines);   // (a word's value ends at a space: what follows is another word of the line)
		Check(asked.size() == (size_t)kMostAsked, "and past the most, a further word of that kind adds none");
	}

	printf("numbers that are no numbers, and lists that are no map\n");
	{
		unsigned const bits = 0x7FC00000u;
		float none;

		memcpy(&none, &bits, sizeof(none));

		Check(Near(After(100.0, 0.0, 10000.0, (double)none, (double)none, -300.0, true, step), 100.0), "a rate that is no number pours nothing and takes nothing");
		Check(Near(After(500.0, 0.0, 10000.0, 0.0, 600.0, (double)none, true, step), 490.0), "a drain's height that is no number leaves nothing standing: it drains to the floor, never makes water");
		Check(Near(After((double)none, 0.0, 10000.0, 60.0, 0.0, 0.0, false, step), 1.0) && Near(After(100.0, 0.0, (double)none, 60.0, 0.0, 0.0, false, step), 0.0),
			"water that is no number is none before the source pours; a most that is no number holds nothing");
		Check(Near(After(0.0, 0.0, 10000.0, 1.0e12, 0.0, 0.0, false, step), 1000.0), "a rate past the most a cell is sent is held to it: a metre a step, no more");
		Check(Near(After(100.0, 0.0, 10000.0, 60.0, 0.0, 0.0, false, (double)none), 100.0) && Near(After(100.0, 0.0, 10000.0, 60.0, 0.0, 0.0, false, 5.0), 100.0), "a step that is no number, or longer than a second, moves nothing");

		std::vector<std::vector<float> > taps;
		std::vector<Laid> laid;
		Ask tap;

		tap.litres = 10.0;
		tap.radius = 100.0;

		std::vector<std::vector<float> > shortList = { std::vector<float>(7u, 0.0f) };

		Check(!Lay(4, 4, 0.0, 0.0, 1000.0, shortList, { tap }, &taps, &laid) && !Lay(0, 4, 0.0, 0.0, 1000.0, { Sheet(4, 4, 0.0f) }, { tap }, &taps, &laid)
			&& !Lay(4, 4, 0.0, 0.0, 0.0, { Sheet(4, 4, 0.0f) }, { tap }, &taps, &laid) && !Lay(4, 4, (double)none, 0.0, 1000.0, { Sheet(4, 4, 0.0f) }, { tap }, &taps, &laid),
			"a list that is not the map's size, a map with no cells, a cell of no size and an origin that is no number make nothing");

		std::vector<float> broken = Sheet(4, 4, 0.0f);

		broken[5 * 4 + 3] = none;   // cell (1, 1)'s ground is no number
		tap.x = 1500.0;
		tap.z = 1500.0;
		tap.y = -1000.0;
		Check(Lay(4, 4, 0.0, 0.0, 1000.0, { broken }, { tap }, &taps, &laid) && laid[0].cells == 0 && laid[0].noGround == 1, "a cell whose ground is no number is no ground for a tap");

		Ask wrong = tap;

		wrong.litres = (double)none;
		Check(Lay(4, 4, 0.0, 0.0, 1000.0, { Sheet(4, 4, 0.0f) }, { wrong }, &taps, &laid) && !Any(taps), "a tap whose rate is no number is no tap");
	}

	printf("%d checks, %d failed\n", checks, checksFailed);

	return checksFailed ? 1 : 0;
}
