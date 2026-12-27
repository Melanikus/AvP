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
