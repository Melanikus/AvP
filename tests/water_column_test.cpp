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

	printf("the foot: how wide it is, the spray drops thrown from it, and how it stirs the water it falls into\n");
	{
		// a column of 1000 mm radius that leaves at 2000 mm a second and falls 3 m: thinned by the fall, then 2.2 times as wide where it strikes
		Check(Near(FootRadius(1000.0, 2000.0, 3000.0), 1000.0 * ShareAt(2000.0, 3000.0) * 2.2, 1.0e-9) && FootRadius(1000.0, 2000.0, 3000.0) > 1000.0 * ShareAt(2000.0, 3000.0),
			"the foot is 2.2 times the column there: the column's radius, thinned by its fall, spread where it strikes");
		Check(DropsOfEach(0u) == 0 && DropsOfEach(1u) == kDropsInAll && DropsOfEach(3u) == 400 && DropsOfEach(100u) == kDropsInAll / kMost, "the spray's drops are shared evenly: one column has all 1200, three have 400 each, and more than sixteen columns count as sixteen");

		{
			Fall strikes;

			strikes.x = 4000.0;
			strikes.y = -6500.0;
			strikes.z = 6000.0;
			strikes.footY = 0.0;
			strikes.radius = 2000.0;
			strikes.litres = 10000.0;

			double const startAt = StartSpeed(10000.0, 2000.0), footIs = FootRadius(2000.0, startAt, 6500.0), impact = SpeedAt(startAt, 6500.0);   // about 11.3 m a second
			double place[3], speed[3];

			// the gentlest drop at the foot's very middle: straight up at 0.12 of the impact, out at 0.03 of it
			Check(BornDrop(strikes, 0.0, 0.0, 0.0, 0.0, place, speed) && Near(place[0], 4000.0) && Near(place[1], -50.0) && Near(place[2], 6000.0) && Near(speed[1], -0.12 * impact, 1.0e-6)
				&& Near(hypot(speed[0], speed[2]), 0.03 * impact, 1.0e-6), "a drop is born 50 mm over the floor; the gentlest leaves up at 0.12 of the speed the water strikes at and out at 0.03 of it");
			// the hardest, at the foot's edge a quarter of the way round: on the edge, thrown outward from the middle
			Check(BornDrop(strikes, 0.25, 1.0, 1.0, 1.0, place, speed) && Near(hypot(place[0] - 4000.0, place[2] - 6000.0), footIs, 1.0e-6) && Near(speed[1], -0.38 * impact, 1.0e-6)
				&& Near(hypot(speed[0], speed[2]), 0.18 * impact, 1.0e-6) && (place[0] - 4000.0) * speed[0] + (place[2] - 6000.0) * speed[2] > 0.0 && Near(place[2] - 6000.0, footIs, 1.0e-6),
				"the hardest, at the foot's edge, leaves up at 0.38 and out at 0.18 of it, away from the column's middle");
			// even over the area: half the chance of 'out' is the root of a half of the radius
			Check(BornDrop(strikes, 0.0, 0.5, 0.5, 0.5, place, speed) && Near(place[0] - 4000.0, footIs * sqrt(0.5), 1.0e-6), "drops are spread evenly over the foot's area: half of them inside 0.71 of its radius");

			// a small fall strikes slowly: its spray is thrown by the least impact, not by less
			Fall low = strikes;

			low.y = -60.0;
			low.litres = 1.0;
			Check(BornDrop(low, 0.0, 0.0, 1.0, 0.0, place, speed) && Near(speed[1], -0.38 * kDropLeastImpact, 1.0e-6), "a fall of 60 mm throws its drops by the least impact, 1.5 m a second");

			// chances outside 0 to 1, or no numbers, count as 0; a column that is not one gives nothing and writes nothing
			double same[3], sameSpeed[3], kept[3] = { 7.0, 7.0, 7.0 }, keptSpeed[3] = { 7.0, 7.0, 7.0 };
			Fall noColumn = strikes;

			noColumn.footY = (double)none;
			Check(BornDrop(strikes, 0.0, 0.0, 0.0, 0.0, same, sameSpeed) && BornDrop(strikes, (double)none, -3.0, 9.0, (double)none, place, speed) && Near(place[0], same[0]) && Near(place[2], same[2])
				&& Near(speed[0], sameSpeed[0]) && Near(speed[1], sameSpeed[1]) && Near(speed[2], sameSpeed[2]), "a chance outside 0 to 1, or one that is no number, counts as 0");
			Check(!BornDrop(noColumn, 0.5, 0.5, 0.5, 0.5, kept, keptSpeed) && !BornDrop(strikes, 0.5, 0.5, 0.5, 0.5, nullptr, keptSpeed) && kept[0] == 7.0 && keptSpeed[2] == 7.0,
				"a column whose floor is no number, or nowhere to put the drop, gives no drop and writes nothing");
		}

		Fall fall;

		fall.x = 4000.0;
		fall.y = -3000.0;
		fall.z = 6000.0;
		fall.footY = 0.0;
		fall.radius = 500.0;
		fall.litres = 500.0;

		double const foot = FootRadius(fall.radius, StartSpeed(fall.litres, fall.radius), 3000.0), circle = 0.6 * foot;
		double x[3], z[3], radius[3], vx[3], vz[3];
		bool all = true, onCircle = true, atSpeed = true, alongCircle = true, apart = true;

		for (int s = 0; s < kStirrers; s++)
		{
			all = all && Stir(fall, 12.5, s, &x[s], &z[s], &radius[s], &vx[s], &vz[s]);
			onCircle = onCircle && Near(hypot(x[s] - fall.x, z[s] - fall.z), circle, 1.0e-6);
			atSpeed = atSpeed && Near(hypot(vx[s], vz[s]), kStirSpeed, 1.0e-6);
			// its speed is along the circle: square to the way out from the middle
			alongCircle = alongCircle && Near((x[s] - fall.x) * vx[s] + (z[s] - fall.z) * vz[s], 0.0, 1.0e-3);
		}

		for (int s = 0; s < kStirrers; s++)
		{
			int const next = (s + 1) % kStirrers;

			apart = apart && Near(hypot(x[s] - x[next], z[s] - z[next]), circle * sqrt(3.0), 1.0e-6);   // a third of a turn apart: the side of the triangle they make
		}

		Check(all && onCircle && atSpeed && alongCircle && apart, "three stirrers go round under the foot, on a circle 0.6 of its radius, a third of a turn apart, each at 2.5 m a second along the circle");
		Check(radius[0] >= 120.0 && radius[0] <= 800.0 && Near(radius[0], std::min(std::max(0.5 * foot, 120.0), 800.0)), "each is half the foot wide, from 120 to 800 mm");

		// it moves: a tenth of a second on, each has gone 250 mm along the circle (the chord is a little shorter)
		double x2, z2, r2, vx2, vz2;

		Check(Stir(fall, 12.6, 0, &x2, &z2, &r2, &vx2, &vz2) && hypot(x2 - x[0], z2 - z[0]) > 200.0 && hypot(x2 - x[0], z2 - z[0]) <= 250.0 + 1.0e-6, "a tenth of a second on, a stirrer is 250 mm further round");

		// refused: a stirrer outside its range, nowhere to put it, a clock or a column that is no number
		double keep = 77.0;
		Fall noFall = fall;

		noFall.footY = (double)none;
		Check(!Stir(fall, 1.0, kStirrers, &keep, &z2, &r2, &vx2, &vz2) && !Stir(fall, 1.0, -1, &keep, &z2, &r2, &vx2, &vz2) && !Stir(fall, 1.0, 0, nullptr, &z2, &r2, &vx2, &vz2)
			&& !Stir(fall, (double)none, 0, &keep, &z2, &r2, &vx2, &vz2) && !Stir(noFall, 1.0, 0, &keep, &z2, &r2, &vx2, &vz2) && keep == 77.0,
			"no stirrer for a number outside 0 to 2, nowhere to put it, or a clock or a floor that is no number; and nothing is written then");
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
		Check(sinks.size() == 1u && Near(sinks[0].x, 4500.0) && Near(sinks[0].y, -300.0) && Near(sinks[0].z, 4500.0) && Near(sinks[0].groundY, 0.0) && Near(sinks[0].radius, 500.0) && Near(sinks[0].mmASecond, 600.0),
			"a drain gets one sink: its middle, its height, the floor under it, its radius and what one of its cells takes; a source gets none");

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
		found.mmASecond = 600.0;

		Ask badX = drain, badY = drain, badZ = drain, badRadius = drain;
		Laid badFoot = found, badRate = found, noFoot = found;

		badX.x = (double)none;
		badY.y = (double)none;
		badZ.z = (double)none;
		badRadius.radius = (double)none;
		badFoot.footY = (double)none;
		badRate.mmASecond = (double)none;
		noFoot.hasFoot = false;
		MakeSinks({ badX, badY, badZ, badRadius, drain, drain, drain }, { found, found, found, found, badFoot, badRate, noFoot }, &sinks);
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

	printf("%d checks, %d failed\n", checks, checksFailed);

	return checksFailed ? 1 : 0;
}
