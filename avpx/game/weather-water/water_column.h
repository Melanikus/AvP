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
	double const kSinkRim = 1.6;               // the rings' piece is this many times the radius it is given wide (floodSnowSink.vsh kRim: the same number)
	double const kRingsFeet = 4.0;             // the rings where a column lands run out this many times its foot's radius,
	double const kRingsLeast = 2000.0, kRingsMost = 12000.0;   // from 2 m to 12 m (a look's numbers)
	double const kRingsTall = 90.0;            // mm: how tall the rings are at the foot's edge under a column that strikes at kRingsAt,
	double const kRingsAt = 11000.0;           // mm a second; by the speed it strikes at, from kRingsLow to kRingsHigh
	double const kRingsLow = 20.0, kRingsHigh = 150.0;   // mm
	int const kSprayDrops = 1500;              // spray drops where one column strikes, every one moved on the card (floodSnowSpray.vsh)
	int const kSprayColumns = 4;               // columns that get their spray, the first asked (more would only be more of the same far away)
	float const kSprayWidth = 14.0f;           // mm: a drop's streak is this wide
	float const kSpraySeen = 0.5f;             // how much a whole drop hides of what is behind it at its middle, 0 to 1 (a look's number)
	int const kSprayCornerNumbers = 11;        // numbers a corner of a drop is sent as: the rain's corners' layout (four, four and three)
	int const kSpraySinks = 4;                 // sinks that get the spray round their mouth, the first asked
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

	// ONE COLUMN: from a source's mouth down to the floor it pours onto
	struct Fall
	{
		double x = 0.0, y = 0.0, z = 0.0;   // the mouth's middle, world mm (y down)
		double footY = 0.0;                 // the floor it lands on
		int footSheet = 0;                  // the sheet that floor is a ground of (AvPxWaterTaps::Laid footSheet): the rings where it lands read the water of that sheet
		double footX = 0.0, footZ = 0.0;    // where on that floor its water lands: under the mouth for a source that lies flat, along its axis for a turned one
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
			fall.footSheet = laid[t].footSheet;
			// (where the laying says its water lands; a place that is no number, or further off than a column may run, counts as straight under the mouth)
			bool const lands = IsRealNumberFrom(laid[t].footX - tap.x, -kMostFall, kMostFall) && IsRealNumberFrom(laid[t].footZ - tap.z, -kMostFall, kMostFall);

			fall.footX = lands ? laid[t].footX : tap.x;
			fall.footZ = lands ? laid[t].footZ : tap.z;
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
		int groundSheet = 0;          // the sheet that floor is a ground of (AvPxWaterTaps::Laid footSheet): the sink and its spray read the water of that sheet
		double radius = 0.0;          // the drain's radius
		double litres = 0.0;          // the most it takes, litres a second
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

			if (tap.kind != AvPxWaterTaps::kDrain || laid[t].cells < 1 || !laid[t].hasFoot || !IsRealNumberFrom(tap.litres, 1.0e-6, AvPxWaterTaps::kTapMostLitres)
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
			sink.groundSheet = laid[t].footSheet;
			sink.radius = tap.radius;
			sink.litres = tap.litres;
			sinks->push_back(sink);
		}
	}

	// THE WAY A COLUMN RUNS, for its drawing: from its mouth to where its water lands (a turned source's column leans; one that lies flat falls straight down).
	// run: the foot less the mouth (mm). along: that way, 1 long. across1, across2: two ways square to it and to each other, 1 long, for the round the column
	// is drawn on; for a column straight down they are the world's x and z, so its pattern lies as it always did. length: how long the run is (mm). False,
	// nothing given, for a column of no length or a number that is none
	inline bool Axes(Fall const &fall, double run[3], double along[3], double across1[3], double across2[3], double *length)
	{
		if (!run || !along || !across1 || !across2 || !length)
		{
			return false;
		}

		double const r[3] = { fall.footX - fall.x, fall.footY - fall.y, fall.footZ - fall.z };

		if (!IsRealNumberFrom(r[0], -kMostFall, kMostFall) || !IsRealNumberFrom(r[1], kLeastFall, kMostFall) || !IsRealNumberFrom(r[2], -kMostFall, kMostFall))
		{
			return false;
		}

		double const long1 = sqrt(r[0] * r[0] + r[1] * r[1] + r[2] * r[2]);   // (at least kLeastFall: its fall alone is)
		double const a[3] = { r[0] / long1, r[1] / long1, r[2] / long1 };
		// the world's x, less its part along the column; with a column nearly along x (never one that falls: its fall is at least kLeastFall, but held anyway)
		// the world's z instead
		bool const alongX = a[0] > 0.9 || a[0] < -0.9;
		double const ref[3] = { alongX ? 0.0 : 1.0, 0.0, alongX ? 1.0 : 0.0 };
		double const part = ref[0] * a[0] + ref[1] * a[1] + ref[2] * a[2];
		double u[3] = { ref[0] - a[0] * part, ref[1] - a[1] * part, ref[2] - a[2] * part };
		double const uLong = sqrt(u[0] * u[0] + u[1] * u[1] + u[2] * u[2]);

		if (!IsRealNumberFrom(uLong, 1.0e-6, 2.0))
		{
			return false;
		}

		for (int k = 0; k < 3; k++)
		{
			u[k] /= uLong;
			run[k] = r[k];
			along[k] = a[k];
			across1[k] = u[k];
		}

		// (the second way across: the first crossed with the way along; for a column straight down, x crossed with down is z)
		across2[0] = u[1] * a[2] - u[2] * a[1];
		across2[1] = u[2] * a[0] - u[0] * a[2];
		across2[2] = u[0] * a[1] - u[1] * a[0];
		*length = long1;
		return true;
	}

	// THE RINGS WHERE A COLUMN LANDS (floodSnowRings.psh draws them on the water round its foot): how far out they run, and how tall they are at the foot's
	// edge. They are a look laid on the water, worked out from the place and the time alone, so they play wherever the eye is.
	inline double RingsReach(double footRadius)
	{
		double const foot = IsRealNumberFrom(footRadius, 0.0, AvPxWaterTaps::kTapMostRadius * 4.0) ? footRadius : 0.0;

		return std::min(std::max(foot * kRingsFeet, kRingsLeast), kRingsMost);
	}

	inline double RingsHeight(double strikesAt)
	{
		double const speed = IsRealNumberFrom(strikesAt, 0.0, 1.0e9) ? strikesAt : 0.0;

		return std::min(std::max(kRingsTall * speed / kRingsAt, kRingsLow), kRingsHigh);
	}

	// THE SPRAY WHERE A COLUMN STRIKES: the corners every column's spray is drawn with, made once. Each drop is a short streak of two triangles (six corners).
	// Every corner of one drop carries the drop's OWN FOUR NUMBERS, 0 to 1 each (where round the foot it is born, how far out on it, its start within its
	// life, which life: floodSnowSpray.vsh says what each does), then which corner of the streak it is (its side, -1 or 1; its tail, 0, or head, 1), then five
	// numbers of nothing (kSprayCornerNumbers in all, the rain's corners' layout). The four numbers come from one fixed rule, so the spray is the same each run
	// and nothing here is chance. drops: 1 to 20000; else nothing is made
	inline void MakeSpray(int drops, std::vector<float> *corners)
	{
		if (!corners)
		{
			return;
		}

		corners->clear();

		if (drops < 1 || drops > 20000)
		{
			return;
		}

		corners->reserve((size_t)drops * 6u * (size_t)kSprayCornerNumbers);

		unsigned next = 2463534242u;   // (a fixed start for the rule below: xorshift, 32 bits)
		float const sides[6] = { -1.0f, 1.0f, 1.0f, -1.0f, 1.0f, -1.0f }, ends[6] = { 0.0f, 0.0f, 1.0f, 0.0f, 1.0f, 1.0f };

		for (int d = 0; d < drops; d++)
		{
			float own[4];

			for (int k = 0; k < 4; k++)
			{
				next ^= next << 13;
				next ^= next >> 17;
				next ^= next << 5;
				own[k] = (float)(next & 0xffffffu) / 16777215.0f;   // its low 24 bits: 0 to 1, each a number a float holds whole
			}

			for (int c = 0; c < 6; c++)
			{
				float const corner[11] = { own[0], own[1], own[2], own[3], sides[c], ends[c], 0.0f, 0.0f, 0.0f, 0.0f, 0.0f };

				corners->insert(corners->end(), corner, corner + kSprayCornerNumbers);
			}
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
