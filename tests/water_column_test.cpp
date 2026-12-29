// The test for the water column (avpx/game/weather-water/water_column.h: the water that falls from a source to the floor it pours onto, drawn as a round
// column). Written 2026-12-27 for the AvP port.
// The rows run the header's own sums, which the column's vertex shader has line for line (avpx/shaders/hlsl/floodSnowColumn.vsh): the speed water leaves a
// mouth at, its speed and the column's width after a fall, the moment a streak left the mouth; which sources get a column and where it stands; the grid every
// column is drawn with; and numbers that are no numbers. Heights are y in mm, y grows DOWN as in the level.
//
// Each check prints "ok" or "FAILED"; the last line says "<n> checks, <m> failed", and the test gives back 1 when any failed.

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <string>
#include <vector>

#include "water_column.h"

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
static std::vector<float> Sheet(int cellsX, int cellsZ, float groundY)
{
	std::vector<float> cells((size_t)cellsX * (size_t)cellsZ * 4u);

	for (size_t c = 0; c < (size_t)cellsX * (size_t)cellsZ; c++)
	{
		cells[c * 4u + 0u] = 1.0f;
		cells[c * 4u + 1u] = 1.0f;
		cells[c * 4u + 2u] = 10000.0f;
		cells[c * 4u + 3u] = groundY;
	}

	return cells;
}

// The game's own text (a shader, a source file), its line ends made one kind: for the rows that say the game really does what a header's sums are for. /FC in
// this test's settings makes __FILE__ the whole path of this file, so the repository's top is found from it
static std::string TextOf(const char *name)
{
	std::string path = __FILE__;
	std::string::size_type const tests = path.rfind("tests");
	std::string text;
	FILE *const file = tests == std::string::npos ? nullptr : fopen((path.substr(0, tests) + name).c_str(), "rb");

	if (file)
	{
		char piece[4096];
		size_t got = 0;

		while ((got = fread(piece, 1, sizeof(piece), file)) > 0)
		{
			for (size_t i = 0; i < got; i++)
			{
				if (piece[i] != '\r')
				{
					text += piece[i];
				}
			}
		}

		fclose(file);
	}

	return text;
}

int main()
{
	using namespace AvPxWaterColumn;

	float none;
	uint32_t const noneBits = 0x7fc00000u;

	memcpy(&none, &noneBits, sizeof(none));

	printf("falling water's own sums\n");
	{
		// 1000 litres a second through a mouth of 500 mm radius: a cubic metre a second over 0.785 square metres is 1.273 m a second
		Check(Near(StartSpeed(1000.0, 500.0), 1273.2395447, 1.0e-3), "1000 litres a second through a mouth of 500 mm radius leave it at 1273 mm a second");
		Check(Near(StartSpeed(1.0, 2000.0), kLeastStartSpeed), "a mouth far wider than its flow still lets the water go at the least speed, 300 mm a second");
		Check(Near(SpeedAt(1000.0, 0.0), 1000.0), "at the mouth the speed is the start speed");
		// from rest-like 300 mm a second, 5 m down: the root of (90,000 + 2 x 9810 x 5000) = 9909.09
		Check(Near(SpeedAt(300.0, 5000.0), sqrt(90000.0 + 2.0 * 9810.0 * 5000.0), 1.0e-6) && Near(SpeedAt(300.0, 5000.0), 9909.0867, 1.0e-3), "after 5 m the water runs at 9.9 m a second");
		Check(SpeedAt(1000.0, 2000.0) > SpeedAt(1000.0, 1000.0) && SpeedAt(1000.0, 1000.0) > SpeedAt(1000.0, 0.0), "it runs faster the further it has fallen");
		Check(Near(ShareAt(2000.0, 0.0), 1.0), "at the mouth the column is as wide as the mouth");
		// the same water through each height: area x speed is the same, so the radius goes by the root of (start speed / speed)
		Check(Near(ShareAt(8000.0, 1000.0), sqrt(8000.0 / SpeedAt(8000.0, 1000.0)), 1.0e-9) && ShareAt(8000.0, 1000.0) < 1.0 && ShareAt(8000.0, 1000.0) > 0.9,
			"a fast, full column barely thins in a metre (the same water passes every height each second)");
		Check(Near(ShareAt(300.0, 20000.0), kLeastShare), "a slow one thins to the least share of its mouth and no further");
		Check(ShareAt(1000.0, 500.0) >= ShareAt(1000.0, 1500.0) && ShareAt(1000.0, 1500.0) >= ShareAt(1000.0, 6000.0), "it never widens on the way down");
		Check(Near(TimeTo(1000.0, 0.0), 0.0) && Near(TimeTo(300.0, 5000.0), (9909.0867 - 300.0) / 9810.0, 1.0e-6), "the fall to a place takes (its speed there - the start speed) / g: 5 m from the least speed, 0.98 s");
		// the moment a streak left the mouth is the same along its whole way down: the place it has reached after t seconds is where TimeTo gives t
		double const fallenIn1s = 1000.0 * 1.0 + 0.5 * kGravity * 1.0 * 1.0;

		Check(Near(TimeTo(1000.0, fallenIn1s), 1.0, 1.0e-9), "a streak that left a second ago is where a second's fall puts it (start speed x 1 + half g)");
		// a column's ropes are 0.6 of its radius across, from 60 to 600 mm: round a 500 mm column 2 pi x 500 / 300 = 10.5, so 10; round 50 mm, 2 pi x 50 / 60 = 5.2, so 5
		Check(RopesAround(500.0) == 10 && RopesAround(50.0) == 5 && RopesAround(5000.0) == 52 && RopesAround(5.0) == 4, "ropes go round a column a whole number of times, at least 4: 10 round a 500 mm radius");
		Check(kPatternDown % (int)kRopesASecond == 0 && (3600 * (int)kRopesASecond) % kPatternDown == 0 && kPatternDown % 4 == 0, "the ropes' pattern repeats a whole number of times in the clock's hour, so its wrap shows no jump, and a whole number of the finer pattern's four");
		// 200 litres a second at the least speed fill 0.2 / 0.3 = 0.667 square metres: a radius of 460.7 mm
		Check(Near(ColumnRadius(200.0, 2000.0), sqrt(200.0e6 / (3.14159265358979323846 * 300.0)), 1.0e-9) && Near(ColumnRadius(200.0, 2000.0), 460.6589, 1.0e-3), "200 litres a second from a mouth of 2 m radius fall as a column of 461 mm radius: the mouth is not filled");
		Check(Near(ColumnRadius(100000.0, 2000.0), 2000.0) && Near(ColumnRadius(200.0, 100.0), 100.0), "a mouth its litres fill at the least speed or faster gives a column as wide as itself");
		Check(Near(ColumnRadius(0.0001, 500.0), kLeastColumn) && ColumnRadius(1.0, 500.0) < ColumnRadius(10.0, 500.0), "a trickle is the thinnest column, 5 mm; more litres, a wider one");
	}

	printf("which sources get a column, and where it stands\n");
	{
		using AvPxWaterTaps::Ask;
		using AvPxWaterTaps::Laid;

		std::vector<std::vector<float> > taps;
		std::vector<Laid> laid;
		std::vector<Fall> falls;
		Ask source;

		source.kind = AvPxWaterTaps::kSource;
		source.x = 4500.0;
		source.y = -3000.0;
		source.z = 4500.0;
		source.litres = 200.0;
		source.radius = 500.0;

		Ask drain = source;

		drain.kind = AvPxWaterTaps::kDrain;
		drain.x = 1500.0;

		// a floor at y 0, the source 3 m over it
		Check(AvPxWaterTaps::Lay(8, 8, 0.0, 0.0, 1000.0, { Sheet(8, 8, 0.0f) }, { source, drain }, &taps, &laid) && laid.size() == 2u && laid[0].hasFoot && Near(laid[0].footY, 0.0),
			"laying a source 3 m over a floor says the floor it lands on");
		MakeFalls({ source, drain }, laid, &falls);
		Check(falls.size() == 1u && Near(falls[0].x, 4500.0) && Near(falls[0].y, -3000.0) && Near(falls[0].z, 4500.0) && Near(falls[0].footY, 0.0) && Near(falls[0].radius, ColumnRadius(200.0, 500.0)) && falls[0].radius < 500.0 && Near(falls[0].litres, 200.0),
			"a source gets one column from its mouth to that floor, as wide as its litres make it; a drain gets none");

		// two floors, one under the other: the source between them lands on the lower; over both, on the upper
		std::vector<float> upper = Sheet(8, 8, -1000.0f), lower = Sheet(8, 8, 2000.0f);
		Ask between = source;

		between.y = 500.0;
		Check(AvPxWaterTaps::Lay(8, 8, 0.0, 0.0, 1000.0, { upper, lower }, { source, between }, &taps, &laid) && laid[0].hasFoot && Near(laid[0].footY, -1000.0) && laid[1].hasFoot && Near(laid[1].footY, 2000.0),
			"over two floors it lands on the upper; between them, on the lower");
		MakeFalls({ source, between }, laid, &falls);
		Check(falls.size() == 2u && Near(falls[0].footY - falls[0].y, 2000.0) && Near(falls[1].footY - falls[1].y, 1500.0), "and each column is as tall as its own fall: 2 m and 1.5 m");
		Check(falls.size() == 2u && falls[0].footSheet == 0 && falls[1].footSheet == 1, "and each carries the sheet of the floor it lands on: the upper's 0, the lower's 1 (its rings read that sheet)");

		// its own cell has no ground (a hole), the cells round it do: it lands on the lowest of those
		std::vector<float> holed = Sheet(8, 8, 0.0f);
		Ask wide = source;

		wide.radius = 1500.0;
		holed[(4u * 8u + 4u) * 4u + 0u] = 0.0f;                    // cell (4, 4), the source's own, has no ground
		holed[(4u * 8u + 5u) * 4u + 3u] = 700.0f;                  // cell (5, 4) is a step down
		Check(AvPxWaterTaps::Lay(8, 8, 0.0, 0.0, 1000.0, { holed }, { wide }, &taps, &laid) && laid[0].hasFoot && Near(laid[0].footY, 700.0), "with no ground in its own cell it lands on the lowest ground of the cells round it");

		// its own cell's ground wins over a lower neighbour's
		std::vector<float> stepped = Sheet(8, 8, 0.0f);

		stepped[(4u * 8u + 5u) * 4u + 3u] = 700.0f;
		Check(AvPxWaterTaps::Lay(8, 8, 0.0, 0.0, 1000.0, { stepped }, { wide }, &taps, &laid) && laid[0].hasFoot && Near(laid[0].footY, 0.0), "its own cell's ground is the floor it lands on, though a neighbour's is lower");

		// no column: at its floor, under it, a fall past the most, no litres, no cell
		Ask atFloor = source, tooHigh = source, dry = source, off = source;

		atFloor.y = -20.0;
		tooHigh.y = -250000.0;
		dry.litres = 0.0;
		off.x = 900000.0;
		Check(AvPxWaterTaps::Lay(8, 8, 0.0, 0.0, 1000.0, { Sheet(8, 8, 0.0f) }, { atFloor, tooHigh, dry, off }, &taps, &laid), "four sources that should draw nothing are laid");
		MakeFalls({ atFloor, tooHigh, dry, off }, laid, &falls);
		Check(falls.empty(), "no column for a source 20 mm over its floor, one 250 m over it, one of no litres, and one off the map");

		// more sources than the most: only the first kMost, in the order asked
		std::vector<Ask> many((size_t)kMost + 4u, source);
		std::vector<Laid> manyLaid((size_t)kMost + 4u);

		for (size_t i = 0; i < many.size(); i++)
		{
			many[i].litres = 10.0 + (double)i;
			manyLaid[i].cells = 1;
			manyLaid[i].hasFoot = true;
			manyLaid[i].footY = 0.0;
		}

		MakeFalls(many, manyLaid, &falls);
		Check((int)falls.size() == kMost && Near(falls[0].litres, 10.0) && Near(falls[(size_t)kMost - 1u].litres, 10.0 + (double)(kMost - 1)), "of more sources than the most, the first sixteen get a column, in the order asked");

		// the two lists of different lengths: nothing past the shorter; nowhere to put them: nothing done
		manyLaid.resize(2u);
		MakeFalls(many, manyLaid, &falls);
		Check(falls.size() == 2u, "nothing is read past the shorter of the two lists");
		MakeFalls(many, manyLaid, nullptr);
		Check(true, "and with nowhere to put the columns nothing is done");
	}

	printf("the foot: how wide it is, the corners its spray is drawn with, and the rings that run out from it\n");
	{
		// a column of 1000 mm radius that leaves at 2000 mm a second and falls 3 m: thinned by the fall, then 2.2 times as wide where it strikes
		Check(Near(FootRadius(1000.0, 2000.0, 3000.0), 1000.0 * ShareAt(2000.0, 3000.0) * 2.2, 1.0e-9) && FootRadius(1000.0, 2000.0, 3000.0) > 1000.0 * ShareAt(2000.0, 3000.0),
			"the foot is 2.2 times the column there: the column's radius, thinned by its fall, spread where it strikes");
		{
			// the spray's corners: six a drop, eleven numbers a corner; a drop's six corners carry the same four numbers of its own, each 0 to 1
			std::vector<float> spray;

			MakeSpray(100, &spray);

			bool sized = spray.size() == 100u * 6u * (size_t)kSprayCornerNumbers, inRange = true, sameOwn = true, corners = true, differ = false;

			for (size_t d = 0; sized && d < 100u; d++)
			{
				float const *const first = &spray[d * 6u * (size_t)kSprayCornerNumbers];
				int tails = 0, heads = 0, lefts = 0, rights = 0;

				for (size_t c = 0; c < 6u; c++)
				{
					float const *const corner = first + c * (size_t)kSprayCornerNumbers;

					for (int k = 0; k < 4; k++)
					{
						inRange = inRange && corner[k] >= 0.0f && corner[k] <= 1.0f;
						sameOwn = sameOwn && corner[k] == first[k];
					}

					lefts += corner[4] == -1.0f ? 1 : 0;
					rights += corner[4] == 1.0f ? 1 : 0;
					tails += corner[5] == 0.0f ? 1 : 0;
					heads += corner[5] == 1.0f ? 1 : 0;
					corners = corners && corner[6] == 0.0f && corner[7] == 0.0f && corner[8] == 0.0f && corner[9] == 0.0f && corner[10] == 0.0f;
				}

				corners = corners && lefts == 3 && rights == 3 && tails == 3 && heads == 3;   // two triangles of a four-cornered streak
				differ = differ || (d > 0u && first[0] != spray[0]);
			}

			Check(sized, "the spray's corners: six a drop, eleven numbers a corner (the rain's corners' layout): 6,600 numbers for 100 drops");
			Check(sized && inRange && sameOwn, "a drop's six corners carry the same four numbers of its own, each from 0 to 1");
			Check(sized && corners, "and are the two triangles of its streak: three corners each side, three at its tail and three at its head, the rest nothing");
			Check(sized && differ, "the drops' own numbers are not all the same (the row above could pass on one drop copied)");

			std::vector<float> again;

			MakeSpray(100, &again);
			Check(again == spray, "made again, the spray is the same numbers: nothing in it is chance");
			MakeSpray(0, &again);

			bool const none0 = again.empty();

			MakeSpray(20001, &again);
			Check(none0 && again.empty(), "no drops, or more than twenty thousand, makes nothing");
			MakeSpray(100, nullptr);
			Check(true, "and with nowhere to put the corners nothing is done");
		}

		// the rings where it lands: four times the foot out, from 2 m to 12 m; 90 mm tall at the foot's edge under a column that strikes at 11 m a second
		Check(Near(RingsReach(1320.0), 5280.0) && Near(RingsReach(100.0), kRingsLeast) && Near(RingsReach(9000.0), kRingsMost) && Near(RingsReach((double)none), kRingsLeast),
			"the rings run out four times the foot's radius, from 2 m to 12 m: 5.28 m round a foot of 1.32 m; a foot that is no number, the least");
		Check(Near(RingsHeight(11000.0), 90.0) && Near(RingsHeight(500.0), kRingsLow) && Near(RingsHeight(60000.0), kRingsHigh) && Near(RingsHeight((double)none), kRingsLow),
			"the rings are 90 mm tall at the foot's edge under a column that strikes at 11 m a second, from 20 to 150 mm by that speed");
		Check(Near(kSinkRim, 1.6), "the rings' piece is 1.6 times the radius it is given wide (the sink's vertex shader holds the same number)");
		Check(kSpraySinks == 4, "the first four sinks get the spray round their mouth");
	}

	printf("the way a column runs: straight down, or leaning to where a turned source's water lands\n");
	{
		Fall down;

		down.x = 4000.0;
		down.y = -3000.0;
		down.z = 6000.0;
		down.footX = 4000.0;
		down.footY = 0.0;
		down.footZ = 6000.0;
		down.radius = 500.0;
		down.litres = 500.0;

		double run[3], along[3], a1[3], a2[3], length = 0.0;

		Check(Axes(down, run, along, a1, a2, &length) && Near(length, 3000.0) && Near(run[0], 0.0) && Near(run[1], 3000.0) && Near(run[2], 0.0) && Near(along[1], 1.0)
			&& Near(a1[0], 1.0) && Near(a1[1], 0.0) && Near(a1[2], 0.0) && Near(a2[0], 0.0) && Near(a2[1], 0.0) && Near(a2[2], 1.0),
			"a column straight down runs its fall along y, and its round is laid on the world's x and z, as it always was");

		// a turned source: its water lands 4 m along x and 3 m down: a run of 5 m
		Fall leans = down;

		leans.footX = 8000.0;

		bool const made = Axes(leans, run, along, a1, a2, &length);
		double const dot1 = a1[0] * along[0] + a1[1] * along[1] + a1[2] * along[2], dot2 = a2[0] * along[0] + a2[1] * along[1] + a2[2] * along[2], dot12 = a1[0] * a2[0] + a1[1] * a2[1] + a1[2] * a2[2];

		Check(made && Near(length, 5000.0) && Near(along[0], 0.8) && Near(along[1], 0.6) && Near(along[2], 0.0), "a column that lands 4 m aside and 3 m down runs 5 m, along (0.8, 0.6, 0)");
		Check(made && Near(dot1, 0.0, 1.0e-9) && Near(dot2, 0.0, 1.0e-9) && Near(dot12, 0.0, 1.0e-9) && Near(hypot(hypot(a1[0], a1[1]), a1[2]), 1.0, 1.0e-9) && Near(hypot(hypot(a2[0], a2[1]), a2[2]), 1.0, 1.0e-9),
			"and its round is laid on two ways square to its run and to each other, each 1 long: a leaning column is still round");

		// nearly along x: the other way across is taken, and the round is still square to the run
		Fall flat = down;

		flat.footX = 4000.0 + 60000.0;

		bool const flatMade = Axes(flat, run, along, a1, a2, &length);

		Check(flatMade && along[0] > 0.9 && Near(a1[0] * along[0] + a1[1] * along[1] + a1[2] * along[2], 0.0, 1.0e-9) && Near(a1[2], 1.0, 1.0e-9), "a column nearly along x takes the world's z for its round's first way");

		// refused: no fall, a number that is none, nowhere to put it
		Fall none1 = down, bad = down;
		double kept = 77.0;

		none1.footY = none1.y;
		bad.footX = (double)none;
		Check(!Axes(none1, run, along, a1, a2, &kept) && !Axes(bad, run, along, a1, a2, &kept) && !Axes(down, nullptr, along, a1, a2, &kept) && kept == 77.0,
			"no run for a column of no fall, a landing that is no number, or nowhere to put it; and nothing is written then");

		// MakeFalls takes where the laying says the water lands; a landing that is no number counts as straight under the mouth
		AvPxWaterTaps::Ask tap;

		tap.kind = AvPxWaterTaps::kSource;
		tap.x = 4000.0;
		tap.y = -3000.0;
		tap.z = 6000.0;
		tap.litres = 500.0;
		tap.radius = 500.0;

		AvPxWaterTaps::Laid landed;

		landed.cells = 1;
		landed.hasFoot = true;
		landed.footY = 0.0;
		landed.footX = 8000.0;
		landed.footZ = 6500.0;

		AvPxWaterTaps::Laid lost = landed;

		lost.footX = (double)none;

		std::vector<Fall> falls;

		MakeFalls({ tap, tap }, { landed, lost }, &falls);
		Check(falls.size() == 2u && Near(falls[0].footX, 8000.0) && Near(falls[0].footZ, 6500.0) && Near(falls[1].footX, 4000.0) && Near(falls[1].footZ, 6000.0),
			"a column's foot is where the laying says its water lands; a landing that is no number counts as straight under the mouth");
	}

	printf("which drains get a sink\n");
	{
		using AvPxWaterTaps::Ask;
		using AvPxWaterTaps::Laid;

		std::vector<std::vector<float> > taps;
		std::vector<Laid> laid;
		std::vector<Sink> sinks;
		Ask drain;

		drain.kind = AvPxWaterTaps::kDrain;
		drain.x = 4500.0;
		drain.y = -300.0;
		drain.z = 4500.0;
		drain.litres = 600.0;
		drain.radius = 500.0;

		Ask source = drain;

		source.kind = AvPxWaterTaps::kSource;
		source.x = 1500.0;

		// a floor at y 0, a drain 300 mm over it on one cell: 600 litres a second over one 1 m cell are 600 mm a second
		Check(AvPxWaterTaps::Lay(8, 8, 0.0, 0.0, 1000.0, { Sheet(8, 8, 0.0f) }, { source, drain }, &taps, &laid) && laid.size() == 2u && laid[1].hasFoot && Near(laid[1].footY, 0.0) && laid[1].cells == 1,
			"laying a drain says the floor under it");
		MakeSinks({ source, drain }, laid, &sinks);
		Check(sinks.size() == 1u && Near(sinks[0].x, 4500.0) && Near(sinks[0].y, -300.0) && Near(sinks[0].z, 4500.0) && Near(sinks[0].groundY, 0.0) && Near(sinks[0].radius, 500.0) && Near(sinks[0].litres, 600.0),
			"a drain gets one sink: its middle, its height, the floor under it, its radius and the most it takes; a source gets none");
		Check(sinks.size() == 1u && sinks[0].groundSheet == 0, "and the sheet of that floor: the only one, 0");

		// two floors: a drain under the upper floor stands on the lower one, and its sink reads the lower one's sheet
		Ask under = drain;

		under.y = 1700.0;   // 300 mm over the lower floor at y 2000
		Check(AvPxWaterTaps::Lay(8, 8, 0.0, 0.0, 1000.0, { Sheet(8, 8, -1000.0f), Sheet(8, 8, 2000.0f) }, { under }, &taps, &laid) && laid.size() == 1u && laid[0].hasFoot,
			"a drain between two floors is laid on the lower");
		MakeSinks({ under }, laid, &sinks);
		Check(sinks.size() == 1u && Near(sinks[0].groundY, 2000.0) && sinks[0].groundSheet == 1, "its sink stands on the lower floor and carries that floor's sheet, 1");

		// no sink: a drain off the map, one that takes nothing, and numbers that are none (each in turn)
		Ask off = drain, dry = drain;

		off.x = 900000.0;
		dry.litres = 0.0;
		Check(AvPxWaterTaps::Lay(8, 8, 0.0, 0.0, 1000.0, { Sheet(8, 8, 0.0f) }, { off, dry }, &taps, &laid), "two drains that should draw nothing are laid");
		MakeSinks({ off, dry }, laid, &sinks);
		Check(sinks.empty(), "no sink for a drain off the map, nor for one that takes nothing");

		Laid found;

		found.cells = 1;
		found.hasFoot = true;
		found.footY = 0.0;

		Ask badX = drain, badY = drain, badZ = drain, badRadius = drain;
		Ask badRate = drain;
		Laid badFoot = found, noFoot = found;

		badX.x = (double)none;
		badY.y = (double)none;
		badZ.z = (double)none;
		badRadius.radius = (double)none;
		badFoot.footY = (double)none;
		badRate.litres = (double)none;
		noFoot.hasFoot = false;
		MakeSinks({ badX, badY, badZ, badRadius, drain, badRate, drain }, { found, found, found, found, badFoot, found, noFoot }, &sinks);
		Check(sinks.empty(), "a drain whose place, radius, floor or rate is no number, or that has no floor, gets no sink (each in turn)");
		MakeSinks({ drain }, { found }, &sinks);
		Check(sinks.size() == 1u, "and the same drain with every number real gets its sink: the row above can fail");

		// more drains than the most; lists of different lengths; nowhere to put them
		std::vector<Ask> many((size_t)kMost + 3u, drain);
		std::vector<Laid> manyLaid((size_t)kMost + 3u, found);

		MakeSinks(many, manyLaid, &sinks);
		Check((int)sinks.size() == kMost, "of more drains than the most, the first sixteen get a sink");
		manyLaid.resize(2u);
		MakeSinks(many, manyLaid, &sinks);
		Check(sinks.size() == 2u, "nothing is read past the shorter of the two lists");
		MakeSinks(many, manyLaid, nullptr);
		Check(true, "and with nowhere to put the sinks nothing is done");
	}

	printf("the grid every column is drawn with\n");
	{
		std::vector<float> corners;

		MakeGrid(&corners);

		bool inside = true, closes = false, reachesFoot = false, startsAtMouth = false;

		for (size_t i = 0; i + 1u < corners.size(); i += 2u)
		{
			inside = inside && corners[i] >= 0.0f && corners[i] <= 1.0f && corners[i + 1u] >= 0.0f && corners[i + 1u] <= 1.0f;
			closes = closes || corners[i] == 1.0f;
			reachesFoot = reachesFoot || corners[i + 1u] == 1.0f;
			startsAtMouth = startsAtMouth || corners[i + 1u] == 0.0f;
		}

		Check(corners.size() == (size_t)kAround * (size_t)kDown * 12u, "two triangles a square, three corners each, two numbers a corner: 32 x 32 squares are 12,288 numbers");
		Check(inside && closes && reachesFoot && startsAtMouth, "every corner is from 0 to 1 round and down; the last column is at 1 (the column closes), the rows run from the mouth to the floor");
		MakeGrid(nullptr);
		Check(true, "with nowhere to put the grid nothing is done");
	}

	printf("numbers that are no numbers\n");
	{
		Check(Near(StartSpeed((double)none, 500.0), kLeastStartSpeed) && Near(StartSpeed(100.0, (double)none), kLeastStartSpeed) && Near(StartSpeed(-5.0, 500.0), kLeastStartSpeed),
			"litres or a radius that is no number, or litres under 0, give the least start speed");
		Check(Near(SpeedAt((double)none, 1000.0), SpeedAt(kLeastStartSpeed, 1000.0)) && Near(SpeedAt(1000.0, (double)none), 1000.0) && Near(SpeedAt(1000.0, -400.0), 1000.0),
			"a start speed that is none counts as the least; a fall that is none or under 0 counts as no fall");
		Check(ShareAt((double)none, (double)none) >= kLeastShare && ShareAt((double)none, (double)none) <= 1.0 && TimeTo((double)none, (double)none) >= 0.0 && TimeTo((double)none, (double)none) < 1.0,
			"and the width and the time made from them are still real numbers in their ranges");
		Check(RopesAround((double)none) == RopesAround(kLeastColumn) && RopesAround(-1.0) >= 4, "a radius that is none gives the thinnest column's count of ropes");
		Check(Near(ColumnRadius((double)none, 500.0), kLeastColumn) && Near(ColumnRadius(200.0, (double)none), kLeastColumn), "litres or a mouth that is no number give the thinnest column");

		using AvPxWaterTaps::Ask;
		using AvPxWaterTaps::Laid;

		Ask bad;

		bad.kind = AvPxWaterTaps::kSource;
		bad.x = 4500.0;
		bad.y = -3000.0;
		bad.z = 4500.0;
		bad.litres = 200.0;
		bad.radius = 500.0;

		Laid found;

		found.cells = 1;
		found.hasFoot = true;
		found.footY = 0.0;

		std::vector<Fall> falls;
		Ask badX = bad, badY = bad, badZ = bad, badLitres = bad, badRadius = bad;
		Laid badFoot = found;

		badX.x = (double)none;
		badY.y = (double)none;
		badZ.z = (double)none;
		badLitres.litres = (double)none;
		badRadius.radius = (double)none;
		badFoot.footY = (double)none;
		MakeFalls({ badX, badY, badZ, badLitres, badRadius, bad }, { found, found, found, found, found, badFoot }, &falls);
		Check(falls.empty(), "a source whose place, litres, radius or floor is no number gets no column (each in turn)");
		MakeFalls({ bad }, { found }, &falls);
		Check(falls.size() == 1u, "and the same source with every number real gets its column: the row above can fail");
	}

	printf("THE SPRAY STANDS ON THE WATER (SOURCE): where a column strikes a pool, its drops are born on the pool's own level, as its rings lie on it:\n");
	{
		std::string const spray = TextOf("avpx/shaders/hlsl/floodSnowSpray.vsh");
		std::string const draw = TextOf("avpx/renderer/shared/flood_snow_draw.cpp");
		std::string::size_type const state = spray.find("#include \"floodSnowSinkState.fxh\"");
		std::string::size_type const stood = spray.find("float waterY = Drain.y - SinkStateNow().deep;");

		Check(state != std::string::npos && stood != std::string::npos && state < stood,
			"the spray's shader reads the water standing at the column's foot by the same sums the rings and the drain read it by (one answer for all three)");
		Check(spray.find("DropAt(born, waterY - kOver,") != std::string::npos && spray.find("DropAt(born, Foot.y - kOver,") == std::string::npos
			&& spray.find("saturate((waterY - head.y) / 30.0f + 1.0f)") != std::string::npos,
			"a drop is born a little over the WATER (the floor where none stands), and is not drawn once it has fallen back under the water's level");

		std::string::size_type const pass = draw.find("if (sprayOn)");
		std::string::size_type const passEnd = pass == std::string::npos ? std::string::npos : draw.find("// THE SPRAY ROUND EACH DRAIN'S MOUTH", pass);
		std::string const made = (pass == std::string::npos || passEnd == std::string::npos) ? std::string() : draw.substr(pass, passEnd - pass);

		Check(!made.empty() && made.find("cardOn && rowsOfSheet(fall.footSheet, &firstRow, false)") != std::string::npos && made.find("SetVertexShaderConstantF(9, floorUnder, 1)") != std::string::npos,
			"the draw gives each column's spray its own foot's sheet of the card and the floor under it, as it gives the rings theirs");
		Check(made.find("SetVertexShaderConstantF(43, noCard, 1)") != std::string::npos && made.find("SetVertexShaderConstantF(43, cardMapSize, 1)") != std::string::npos,
			"with no card's water to read (no card, or its sheet not held this frame) the spray is told so, and stands on the floor as it did");
	}

	printf("THE LOG NEVER SAYS \"NOT DRAWN\" OF A SPRAY THAT IS DRAWN (SOURCE):\n");
	{
		std::string const draw = TextOf("avpx/renderer/shared/flood_snow_draw.cpp");

		// (the rings and a drain's pieces are left out when their sheet is not held, and the one line a run says so; the spray is drawn all the same, over the floor)
		Check(draw.find("auto const rowsOfSheet = [&](int sheet, int *firstRow, bool saysNotDrawn) -> bool") != std::string::npos
			&& draw.find("if (saysNotDrawn && !toldSheetMissing)") != std::string::npos
			&& draw.find("rowsOfSheet(fall.footSheet, &firstRow, true)") != std::string::npos && draw.find("rowsOfSheet(sink.groundSheet, &firstRow, true)") != std::string::npos,
			"the spray's ask for its sheet's rows does not say the line of a piece left out, nor spend its one saying: a piece that IS left out says it");
	}

	printf("%d checks, %d failed\n", checks, checksFailed);

	return checksFailed ? 1 : 0;
}
