// water_column.h: THE WATER THAT FALLS FROM A SOURCE TO THE FLOOR IT POURS ONTO, drawn as a round column. Written 2026-12-27 for the AvP port.
//
// A water source (water_taps.h) pours onto the floor under it, and until this the water only appeared on that floor. This file holds what the column's drawing
// is made from: where each column stands (from the sources a run asked and where the laying found their floor), the sums of falling water its shader uses
// (floodSnowColumn.vsh holds the same sums, line for line; tests/water_column_test.cpp holds both by its rows), and the one grid of corners every column is
// drawn with. The drawing itself is d3d_render.cpp's AvPxWaterColumn_DrawOnCard.
//
// THE SUMS ARE FALLING WATER'S OWN, in mm and seconds (y grows down):
//   - it leaves the source at the speed that carries its litres a second through the source's round mouth (litres over the mouth's area), never slower than
//     kLeastStartSpeed: a mouth far wider than its flow would otherwise let the water hang;
//   - it speeds up as anything falling does: after h mm, the root of (start speed squared + 2 g h);
//   - the same water passes every height each second, so where it runs faster the column is thinner: its radius goes by the root of (start speed over the speed
//     there). Not under kLeastShare of the mouth's: real water breaks into spray before it thins to a thread, and a thread a pixel wide only flickers;
//   - a mouth wider than its flow can fill at that least speed is not filled: the column starts as wide as its litres make it (ColumnRadius), so a trickle
//     from a wide portal is a thin column, not a wide faint one;
//   - a rope of the water keeps the moment it left the mouth: at h mm down that moment is the time now less the time the fall to h takes, (speed there - start
//     speed) / g. Drawn by that moment, its ropes and folds run faster and stretch lower down, as falling water does.
// A LOOK ONLY: the column takes no water and gives none (the source's pass on the card does that, snowCardTaps.psh), and nothing in the game reads it.

#ifndef AVPX_WATER_COLUMN_H
#define AVPX_WATER_COLUMN_H

#include <math.h>

#include <algorithm>
#include <vector>

#include "real_numbers.h"   // IsRealNumberFrom: a number told by its bits, so a number that is none is caught under /fp:fast too
#include "water_taps.h"     // the sources a run asked, and what laying them found

namespace AvPxWaterColumn
{
	double const kGravity = 9810.0;            // mm a second, each second
	double const kLeastStartSpeed = 300.0;     // mm a second: the slowest the water leaves a mouth
	double const kLeastShare = 0.3;            // the thinnest the column gets, as a share of the mouth's radius
	double const kMostFall = 200000.0;         // mm: a column is drawn for a fall up to 200 m
	double const kLeastFall = 50.0;            // mm: under this the source is at its floor and there is nothing to draw
	double const kLeastColumn = 5.0;           // mm: the thinnest column's radius at its mouth
	double const kRopeShare = 0.6;             // a rope of the falling water is this share of the column's radius across at the mouth,
	double const kRopeLeast = 60.0, kRopeMost = 600.0;   // but from 60 mm to 600 mm (a look's numbers)
	double const kRopesASecond = 3.0;          // how many ropes' lengths leave the mouth each second
	int const kPatternDown = 120;              // the ropes' pattern repeats after this many down: 40 s of them, a whole number of times in the flood clock's hour
	int const kAround = 32, kDown = 32;        // the grid: squares round the column and down it
	double const kFootSpread = 1.2;            // the foot is this much wider than the column there, where the water strikes (floodSnowColumn.vsh kFootSpread)
	double const kStirSpeed = 2500.0;          // mm a second: how fast each stirrer goes round under a column (a look's number)
	int const kStirrers = 3;                   // stirrers under one column
	int const kDropsInAll = 1200;              // spray drops in the air where the columns strike, every column together (a pool of the drawing's own)
	double const kDropLeastImpact = 1500.0, kDropMostImpact = 15000.0;   // mm a second: the speed at the foot the spray is thrown by is held between these
	double const kDropUpFrom = 0.12, kDropUpTo = 0.38;      // a drop leaves upward at this share of the speed the water strikes at,
	double const kDropOutFrom = 0.03, kDropOutTo = 0.18;    // and outward from the column's middle at this share (a look's numbers)
	float const kSinkWhite = 1.0f;             // how much white is painted where the water runs down a sink's walls, 0 to 1 (a look's number; 0: clear water alone)
	float const kLevelLight = 0.7f;            // the level's light a column is lit by, 0 to 1: one number for now, not the place's own (a look's number)
	int const kMost = 16;                      // columns drawn at most (water_taps.h lets a run ask 8 sources by launch words)

	// The speed the water leaves a round mouth of this radius at, to carry this many litres a second (a litre is a million cubic mm)
	inline double StartSpeed(double litres, double radius)
	{
		if (!IsRealNumberFrom(litres, 0.0, AvPxWaterTaps::kTapMostLitres) || !IsRealNumberFrom(radius, AvPxWaterTaps::kTapLeastRadius, AvPxWaterTaps::kTapMostRadius))
		{
			return kLeastStartSpeed;
		}

		return std::max(litres * 1000000.0 / (3.14159265358979323846 * radius * radius), kLeastStartSpeed);
	}

	// Its speed after falling this far
	inline double SpeedAt(double startSpeed, double fallen)
	{
		double const start = IsRealNumberFrom(startSpeed, kLeastStartSpeed, 1.0e9) ? startSpeed : kLeastStartSpeed;
		double const down = IsRealNumberFrom(fallen, 0.0, kMostFall) ? fallen : 0.0;

		return sqrt(start * start + 2.0 * kGravity * down);
	}

	// The column's radius there, as a share of the mouth's: 1 at the mouth, thinner below, never under kLeastShare
	inline double ShareAt(double startSpeed, double fallen)
	{
		double const start = IsRealNumberFrom(startSpeed, kLeastStartSpeed, 1.0e9) ? startSpeed : kLeastStartSpeed;

		return std::max(sqrt(start / SpeedAt(start, fallen)), kLeastShare);
	}

	// How long the fall to there takes, seconds
	inline double TimeTo(double startSpeed, double fallen)
	{
		double const start = IsRealNumberFrom(startSpeed, kLeastStartSpeed, 1.0e9) ? startSpeed : kLeastStartSpeed;

		return (SpeedAt(start, fallen) - start) / kGravity;
	}

	// THE COLUMN'S OWN RADIUS AT THE MOUTH: the mouth's, when its litres fill it at the least speed or faster; else the radius they do fill at that speed
	// (litres over the least speed is the area). Never over the mouth's, never under kLeastColumn
	inline double ColumnRadius(double litres, double radius)
	{
		if (!IsRealNumberFrom(litres, 0.0, AvPxWaterTaps::kTapMostLitres) || !IsRealNumberFrom(radius, AvPxWaterTaps::kTapLeastRadius, AvPxWaterTaps::kTapMostRadius))
		{
			return kLeastColumn;
		}

		return std::max(std::min(sqrt(litres * 1000000.0 / (3.14159265358979323846 * kLeastStartSpeed)), radius), kLeastColumn);
	}

	// How many ropes go round a column of this radius: a whole number, so the pattern meets itself with no seam, and at least 4
	inline int RopesAround(double columnRadius)
	{
		double const r = IsRealNumberFrom(columnRadius, kLeastColumn, AvPxWaterTaps::kTapMostRadius) ? columnRadius : kLeastColumn;
		double const width = std::min(std::max(r * kRopeShare, kRopeLeast), kRopeMost);

		return (int)std::max(floor(2.0 * 3.14159265358979323846 * r / width + 0.5), 4.0);
	}

	// THE COLUMN'S RADIUS AT ITS FOOT, spread where it strikes: its start's, thinned by the fall, times (1 + kFootSpread)
	inline double FootRadius(double columnRadius, double startSpeed, double fall)
	{
		double const r = IsRealNumberFrom(columnRadius, kLeastColumn, AvPxWaterTaps::kTapMostRadius) ? columnRadius : kLeastColumn;

		return r * ShareAt(startSpeed, fall) * (1.0 + kFootSpread);
	}

	// THE SPRAY WHERE A COLUMN STRIKES is drops of the game's own waterfall spray, thrown from its foot (d3d_render.cpp AvPxWaterColumn_SprayFrame keeps them
	// in the air and draws them). HOW MANY EACH COLUMN HAS: the pool shared evenly, so one column has them all
	inline int DropsOfEach(size_t columns)
	{
		return columns == 0u ? 0 : (int)((size_t)kDropsInAll / std::min(columns, (size_t)kMost));
	}

	// ONE COLUMN: from a source's mouth down to the floor it pours onto
	struct Fall
	{
		double x = 0.0, y = 0.0, z = 0.0;   // the mouth's middle, world mm (y down)
		double footY = 0.0;                 // the floor it lands on
		double radius = 0.0;                // the column's own radius at the mouth (ColumnRadius: the mouth's, or less when its litres do not fill it)
		double litres = 0.0;                // litres a second
	};

	// The columns of the level being played, made when its taps are laid (avpx_weather_buildup.cpp) and read by the drawing
	inline std::vector<Fall> &Falls()
	{
		static std::vector<Fall> falls;
		return falls;
	}

	// THE COLUMNS OF WHAT WAS ASKED AND LAID: one for each source that pours onto at least one cell, some litres, with its floor at least kLeastFall under its
	// mouth and no more than kMostFall. kMost at most, in the order asked. The two lists go together (laid[t] is asked[t]'s); past the shorter, nothing
	inline void MakeFalls(std::vector<AvPxWaterTaps::Ask> const &asked, std::vector<AvPxWaterTaps::Laid> const &laid, std::vector<Fall> *falls)
	{
		if (!falls)
		{
			return;
		}

		falls->clear();

		for (size_t t = 0; t < asked.size() && t < laid.size() && (int)falls->size() < kMost; t++)
		{
			AvPxWaterTaps::Ask const &tap = asked[t];

			if (tap.kind != AvPxWaterTaps::kSource || laid[t].cells < 1 || !laid[t].hasFoot || !IsRealNumberFrom(tap.litres, 1.0e-6, AvPxWaterTaps::kTapMostLitres)
				|| !IsRealNumberFrom(tap.radius, AvPxWaterTaps::kTapLeastRadius, AvPxWaterTaps::kTapMostRadius)
				|| !IsRealNumberFrom(tap.x, -AvPxWaterTaps::kTapMostPlace, AvPxWaterTaps::kTapMostPlace) || !IsRealNumberFrom(tap.y, -AvPxWaterTaps::kTapMostPlace, AvPxWaterTaps::kTapMostPlace)
				|| !IsRealNumberFrom(tap.z, -AvPxWaterTaps::kTapMostPlace, AvPxWaterTaps::kTapMostPlace) || !IsRealNumberFrom(laid[t].footY - tap.y, kLeastFall, kMostFall))
			{
				continue;
			}

			Fall fall;

			fall.x = tap.x;
			fall.y = tap.y;
			fall.z = tap.z;
			fall.footY = laid[t].footY;
			fall.radius = ColumnRadius(tap.litres, tap.radius);
			fall.litres = tap.litres;
			falls->push_back(fall);
		}
	}

	// ONE SINK: the funnel drawn in the water over a water drain (floodSnowSink.vsh, floodSnowSink.psh)
	struct Sink
	{
		double x = 0.0, z = 0.0;      // the drain's middle, world mm
		double y = 0.0;               // the drain's height (y down): water is taken while its surface stands above it
		double groundY = 0.0;         // the floor under it
		double radius = 0.0;          // the drain's radius
		double mmASecond = 0.0;       // what one of its cells takes at most, mm a second (what laying it found)
	};

	// The sinks of the level being played, made when its taps are laid (avpx_weather_buildup.cpp) and read by the drawing
	inline std::vector<Sink> &Sinks()
	{
		static std::vector<Sink> sinks;
		return sinks;
	}

	// THE SINKS OF WHAT WAS ASKED AND LAID: one for each drain that drains at least one cell, has a floor, and takes some water. kMost at most, in the order
	// asked. The two lists go together (laid[t] is asked[t]'s); past the shorter, nothing. A drain whose numbers are not real numbers in their ranges gets none
	inline void MakeSinks(std::vector<AvPxWaterTaps::Ask> const &asked, std::vector<AvPxWaterTaps::Laid> const &laid, std::vector<Sink> *sinks)
	{
		if (!sinks)
		{
			return;
		}

		sinks->clear();

		for (size_t t = 0; t < asked.size() && t < laid.size() && (int)sinks->size() < kMost; t++)
		{
			AvPxWaterTaps::Ask const &tap = asked[t];

			if (tap.kind != AvPxWaterTaps::kDrain || laid[t].cells < 1 || !laid[t].hasFoot || !IsRealNumberFrom(laid[t].mmASecond, 1.0e-6, AvPxWaterTaps::kTapMostMmASecond)
				|| !IsRealNumberFrom(tap.radius, AvPxWaterTaps::kTapLeastRadius, AvPxWaterTaps::kTapMostRadius)
				|| !IsRealNumberFrom(tap.x, -AvPxWaterTaps::kTapMostPlace, AvPxWaterTaps::kTapMostPlace) || !IsRealNumberFrom(tap.y, -AvPxWaterTaps::kTapMostPlace, AvPxWaterTaps::kTapMostPlace)
				|| !IsRealNumberFrom(tap.z, -AvPxWaterTaps::kTapMostPlace, AvPxWaterTaps::kTapMostPlace)
				|| !IsRealNumberFrom(laid[t].footY, -AvPxWaterTaps::kTapMostPlace * 2.0, AvPxWaterTaps::kTapMostPlace * 2.0))
			{
				continue;
			}

			Sink sink;

			sink.x = tap.x;
			sink.y = tap.y;
			sink.z = tap.z;
			sink.groundY = laid[t].footY;
			sink.radius = tap.radius;
			sink.mmASecond = laid[t].mmASecond;
			sinks->push_back(sink);
		}
	}

	// THE COLUMN STIRS THE WATER IT FALLS INTO. The card's water takes waves from bodies that move through it (avpx_weather_buildup.h AvPxBuildUpCardBody: a place,
	// a radius and a speed along the ground; snowCardWaves.psh lifts the water ahead of each and lets it down behind). A column is given kStirrers of them, going
	// round under its foot at kStirSpeed, a third of a turn apart, on a circle 0.6 of the foot's radius: so the water under a column is never still and rings
	// run out from it, by the water's own waves and nothing drawn on top. which: 0 to kStirrers - 1; seconds: any clock that runs. Gives the stirrer's x and z,
	// its radius, and its speed along x and along z. False, nothing given, for a number that is none or a which outside its range
	inline bool Stir(Fall const &fall, double seconds, int which, double *x, double *z, double *radius, double *vx, double *vz)
	{
		if (!x || !z || !radius || !vx || !vz || which < 0 || which >= kStirrers || !IsRealNumberFrom(seconds, 0.0, 1.0e9) || !IsRealNumberFrom(fall.x, -AvPxWaterTaps::kTapMostPlace, AvPxWaterTaps::kTapMostPlace)
			|| !IsRealNumberFrom(fall.z, -AvPxWaterTaps::kTapMostPlace, AvPxWaterTaps::kTapMostPlace) || !IsRealNumberFrom(fall.footY - fall.y, kLeastFall, kMostFall)
			|| !IsRealNumberFrom(fall.radius, kLeastColumn, AvPxWaterTaps::kTapMostRadius) || !IsRealNumberFrom(fall.litres, 0.0, AvPxWaterTaps::kTapMostLitres))
		{
			return false;
		}

		double const foot = FootRadius(fall.radius, StartSpeed(fall.litres, fall.radius), fall.footY - fall.y);
		double const circle = std::max(0.6 * foot, 30.0);
		double const turn = fmod(seconds * kStirSpeed / circle, 2.0 * 3.14159265358979323846) + 2.0 * 3.14159265358979323846 * (double)which / (double)kStirrers;

		*x = fall.x + circle * cos(turn);
		*z = fall.z + circle * sin(turn);
		*radius = std::min(std::max(0.5 * foot, 120.0), 800.0);
		*vx = -kStirSpeed * sin(turn);
		*vz = kStirSpeed * cos(turn);
		return true;
	}

	// ONE DROP IS BORN: where, and how fast it leaves. It starts anywhere on the foot (even over its area) 50 mm over the floor, and is thrown up and outward
	// from the column's middle by the speed the water strikes at (held to kDropLeastImpact..kDropMostImpact): up at kDropUpFrom..kDropUpTo of it, out at
	// kDropOutFrom..kDropOutTo of it. The four chances are numbers from 0 to 1 (where round the foot, how far out on it, how hard up, how hard out); one outside
	// that is held to it. Gives its place (x, y, z, world mm, y down) and its speed (mm a second; up is less than 0). False, nothing given, for a column whose
	// numbers are not a column's
	inline bool BornDrop(Fall const &fall, double chanceRound, double chanceOut, double chanceUp, double chanceThrown, double place[3], double speed[3])
	{
		if (!place || !speed || !IsRealNumberFrom(fall.x, -AvPxWaterTaps::kTapMostPlace, AvPxWaterTaps::kTapMostPlace) || !IsRealNumberFrom(fall.z, -AvPxWaterTaps::kTapMostPlace, AvPxWaterTaps::kTapMostPlace)
			|| !IsRealNumberFrom(fall.footY, -AvPxWaterTaps::kTapMostPlace * 2.0, AvPxWaterTaps::kTapMostPlace * 2.0) || !IsRealNumberFrom(fall.footY - fall.y, kLeastFall, kMostFall)
			|| !IsRealNumberFrom(fall.radius, kLeastColumn, AvPxWaterTaps::kTapMostRadius) || !IsRealNumberFrom(fall.litres, 0.0, AvPxWaterTaps::kTapMostLitres))
		{
			return false;
		}

		double const round = IsRealNumberFrom(chanceRound, 0.0, 1.0) ? chanceRound : 0.0, out = IsRealNumberFrom(chanceOut, 0.0, 1.0) ? chanceOut : 0.0;
		double const up = IsRealNumberFrom(chanceUp, 0.0, 1.0) ? chanceUp : 0.0, thrown = IsRealNumberFrom(chanceThrown, 0.0, 1.0) ? chanceThrown : 0.0;
		double const start = StartSpeed(fall.litres, fall.radius);
		double const foot = FootRadius(fall.radius, start, fall.footY - fall.y);
		double const impact = std::min(std::max(SpeedAt(start, fall.footY - fall.y), kDropLeastImpact), kDropMostImpact);
		double const turn = 2.0 * 3.14159265358979323846 * round, from = foot * sqrt(out);   // (the root: even over the foot's area, not crowded at its middle)
		double const outSpeed = impact * (kDropOutFrom + (kDropOutTo - kDropOutFrom) * thrown);

		place[0] = fall.x + from * cos(turn);
		place[1] = fall.footY - 50.0;
		place[2] = fall.z + from * sin(turn);
		speed[0] = outSpeed * cos(turn);
		speed[1] = -impact * (kDropUpFrom + (kDropUpTo - kDropUpFrom) * up);
		speed[2] = outSpeed * sin(turn);
		return true;
	}

	// THE GRID every column is drawn with, made once: kAround squares round by kDown down, two triangles a square, each corner two numbers: how far round
	// (0 to 1, the last column of corners at 1 so the column closes on itself) and how far down (0 at the mouth to 1 at the floor)
	inline void MakeGrid(std::vector<float> *corners)
	{
		if (!corners)
		{
			return;
		}

		corners->clear();
		corners->reserve((size_t)kAround * (size_t)kDown * 12u);

		for (int d = 0; d < kDown; d++)
		{
			for (int a = 0; a < kAround; a++)
			{
				float const a0 = (float)a / (float)kAround, a1 = (float)(a + 1) / (float)kAround;
				float const d0 = (float)d / (float)kDown, d1 = (float)(d + 1) / (float)kDown;
				float const square[12] = { a0, d0, a1, d0, a1, d1, a0, d0, a1, d1, a0, d1 };

				corners->insert(corners->end(), square, square + 12);
			}
		}
	}
}

#endif
