// The test for avpx/game/weather-water/card_window.h: A WINDOW OF THE CARD'S PICTURES SENT AGAIN, AND THE WATER RE-PLACED. What must hold: a window's texels are
// exactly the whole picture's there, as the card sends it (laid, no cell, named); a window off the map, turned round, or lists not the map's size send nothing;
// the water's moves keep every drop, are taken all at once, and a move whose names are no places of the picture moves nothing. Written 2026-12-29 for the AvP port.
// tests/build.ps1 compiles every tests/*_test.cpp file by itself and runs it; main() returns a non-zero result if any check failed. It runs none of the game.

#include <math.h>
#include <stdio.h>

#include <limits>
#include <string>
#include <vector>

#include "card_window.h"

static int checksRun = 0, checksFailed = 0;

static void Check(bool good, std::string const &what)
{
	checksRun++;
	printf("  %s  %s\n", good ? "ok" : "FAILED", what.c_str());

	if (!good)
	{
		checksFailed++;
	}
}

static unsigned seed = 2026u;

static float Chance()
{
	seed = seed * 1664525u + 1013904223u;
	return (float)(seed >> 8) / 16777216.0f;
}

// THE WHOLE PICTURE as the card sends it (snow_card_draw.cpp SendTall): filled, each sheet's list laid, no cell laid, the places named
static bool Whole(std::vector<std::vector<float> const *> const &lists, int cellsX, int cellsZ, int sheets, size_t n, std::vector<float> const &filler, float const *noCell,
	unsigned names, bool fallsToo, std::vector<float> *tall)
{
	if (!AvPxTall_Start(cellsX, cellsZ, sheets, filler, tall))
	{
		return false;
	}

	for (int s = 0; s < sheets && s < (int)lists.size(); s++)
	{
		if (lists[(size_t)s] && !AvPxTall_Lay(*lists[(size_t)s], cellsX, cellsZ, sheets, s, n, tall))
		{
			return false;
		}
	}

	AvPxSent_LayNoCell(tall->data(), tall->size() / n, (int)n, noCell, nullptr);
	return names == 0u || AvPxTall_NameThePlaces(cellsX, cellsZ, sheets, n, names, tall, fallsToo);
}

// The whole picture's texels in a window, in the window's order (each sheet, its rows, its cells)
static std::vector<float> Cut(std::vector<float> const &tall, int cellsX, int cellsZ, int sheets, size_t n, AvPxCardRect const &w)
{
	std::vector<float> cut;

	for (int s = 0; s < sheets; s++)
	{
		int const first = AvPxTall_FirstRow(cellsZ, sheets, s);

		for (int z = w.z0; z <= w.z1; z++)
		{
			for (int x = w.x0; x <= w.x1; x++)
			{
				for (size_t k = 0; k < n; k++)
				{
					cut.push_back(tall[((size_t)(first + z) * (size_t)cellsX + (size_t)x) * n + k]);
				}
			}
		}
	}

	return cut;
}

static bool Same(std::vector<float> const &a, std::vector<float> const &b)
{
	if (a.size() != b.size())
	{
		return false;
	}

	for (size_t i = 0; i < a.size(); i++)
	{
		bool const bothNone = a[i] != a[i] && b[i] != b[i];

		if (!bothNone && a[i] != b[i])
		{
			return false;
		}
	}

	return true;
}

static double Sum(std::vector<float> const &water)
{
	double s = 0.0;

	for (float v : water)
	{
		s += (v == v && v > 0.0f) ? (double)v : 0.0;
	}

	return s;
}

int main()
{
	int const cellsX = 7, cellsZ = 5, sheets = 3;
	size_t const n = 4;
	std::vector<float> const filler = { 0.0f, 0.0f, -1.0f, 0.0f };
	float const noCell[4] = { 0.0f, 0.0f, -1.0f, 0.0f };
	float const none = std::numeric_limits<float>::quiet_NaN();
	float const places = (float)(cellsX * cellsZ * sheets);

	printf("A window's texels are the whole picture's there, as the card sends it:\n");
	{
		int apart = 0, windows = 0, laidSeen = 0;

		for (int k = 0; k < 300; k++)
		{
			// three sheets' lists, the second number a place's number (some none, some past the map), the rest any number, some that may not be sent
			std::vector<float> sheet[3];

			for (int s = 0; s < sheets; s++)
			{
				sheet[s].resize((size_t)cellsX * (size_t)cellsZ * n);

				for (size_t i = 0; i < sheet[s].size(); i++)
				{
					float const c = Chance();

					sheet[s][i] = (i % n == 1) ? (c < 0.1f ? -1.0f : (c < 0.15f ? places + 5.0f : floorf(Chance() * places)))
					            : (c < 0.03f ? none : (c < 0.05f ? 1.0e38f * 10.0f : 4000.0f * Chance() - 2000.0f));
				}
			}

			std::vector<std::vector<float> const *> const lists = { &sheet[0], k % 5 == 0 ? nullptr : &sheet[1], &sheet[2] };
			AvPxCardRect w;

			w.x0 = (int)(Chance() * cellsX);
			w.x1 = w.x0 + (int)(Chance() * (cellsX - w.x0));
			w.z0 = (int)(Chance() * cellsZ);
			w.z1 = w.z0 + (int)(Chance() * (cellsZ - w.z0));

			std::vector<float> tall, got;
			long long laid = 0;
			bool const whole = Whole(lists, cellsX, cellsZ, sheets, n, filler, noCell, 2u, false, &tall);
			bool const ok = AvPxCardWindow_Texels(lists, cellsX, cellsZ, sheets, n, filler, noCell, 2u, false, w, &got, &laid);

			apart += (whole && ok && Same(got, Cut(tall, cellsX, cellsZ, sheets, n, w))) ? 0 : 1;
			windows++;
			laidSeen += laid > 0 ? 1 : 0;
		}

		Check(apart == 0, "at " + std::to_string(windows) + " windows of three sheets' lists (one sheet with no list now and then): the texels the whole picture holds there, laid, no cell and named ("
			+ std::to_string(apart) + " apart)");
		Check(laidSeen > 50, "(and numbers that may not be sent were laid as no cell in " + std::to_string(laidSeen) + " of them: the row can see them)");

		std::vector<float> one((size_t)cellsX * (size_t)cellsZ * n, 0.0f), got = { 1.0f };
		std::vector<std::vector<float> const *> const lists = { &one, &one, &one };
		AvPxCardRect off, round, out;

		off.x0 = 0; off.x1 = cellsX; off.z0 = 0; off.z1 = 0;
		round.x0 = 3; round.x1 = 2; round.z0 = 0; round.z1 = 0;
		out.x0 = -1; out.x1 = 0; out.z0 = 0; out.z1 = 0;

		bool const a = AvPxCardWindow_Texels(lists, cellsX, cellsZ, sheets, n, filler, noCell, 2u, false, off, &got, nullptr) || !got.empty();
		bool const b = AvPxCardWindow_Texels(lists, cellsX, cellsZ, sheets, n, filler, noCell, 2u, false, round, &got, nullptr) || !got.empty();
		bool const c = AvPxCardWindow_Texels(lists, cellsX, cellsZ, sheets, n, filler, noCell, 2u, false, out, &got, nullptr) || !got.empty();
		std::vector<float> shortList(3, 0.0f);
		std::vector<std::vector<float> const *> const badLists = { &one, &shortList, &one };
		AvPxCardRect fine;

		fine.x0 = 0; fine.x1 = 1; fine.z0 = 0; fine.z1 = 1;

		bool const d = AvPxCardWindow_Texels(badLists, cellsX, cellsZ, sheets, n, filler, noCell, 2u, false, fine, &got, nullptr) || !got.empty();

		Check(!a && !b && !c && !d, "a window past the map, turned round or starting under 0, or a list not the map's size: nothing, and nothing out");
	}

	printf("The water re-placed where a cell's places changed: every drop kept, all moves at once, a move of no place moves nothing:\n");
	{
		int const rows = AvPxTall_Rows(cellsZ, sheets);
		std::vector<float> water((size_t)cellsX * (size_t)rows, 0.0f);
		auto nameOf = [](int x, int row) { return (float)(row * 1024 + x); };
		auto at = [&water, cellsX](int x, int row) -> float & { return water[(size_t)row * (size_t)cellsX + (size_t)x]; };
		int refused = -1;

		at(2, 1) = 100.0f;      // sheet 0, cell (2, 1)
		at(2, 7) = 30.0f;       // sheet 1 (its first row is 6), the same cell
		at(4, 13) = 5.0f;       // sheet 2 (first row 12)

		double const before = Sum(water);

		AvPxCardWindow_Replace(&water, cellsX, cellsZ, sheets, { { nameOf(2, 1), nameOf(2, 7) } }, &refused);
		Check(at(2, 1) == 0.0f && at(2, 7) == 130.0f && refused == 0 && Sum(water) == before, "a place's water given to another: it is gone from the one, added to the other, and the sum is the same");

		at(2, 1) = 100.0f;
		at(2, 7) = 30.0f;
		AvPxCardWindow_Replace(&water, cellsX, cellsZ, sheets, { { nameOf(2, 1), nameOf(2, 7) }, { nameOf(2, 7), nameOf(4, 13) } }, &refused);
		Check(at(2, 1) == 0.0f && at(2, 7) == 100.0f && at(4, 13) == 35.0f && refused == 0, "two moves at once, A to B and B to C: B keeps only what A gave it, and C gets what B had");

		std::vector<float> const kept = water;
		AvPxCardWindow_Replace(&water, cellsX, cellsZ, sheets, { { nameOf(2, 7), -1.0f }, { nameOf(2, 7), nameOf(2, cellsZ) }, { nameOf(cellsX, 1), nameOf(2, 1) },
			{ nameOf(2, rows), nameOf(2, 1) }, { none, nameOf(2, 1) }, { nameOf(2, 7) + 0.5f, nameOf(2, 1) } }, &refused);
		Check(refused == 6 && Same(water, kept), "a move to -1, into an empty row, from past the picture's width or height, from a name that is none or no whole number: each refused, and the water stays where it was");

		at(2, 7) = 40.0f;
		AvPxCardWindow_Replace(&water, cellsX, cellsZ, sheets, { { nameOf(2, 7), nameOf(4, 13) }, { nameOf(2, 7), nameOf(2, 1) } }, &refused);
		Check(at(2, 7) == 0.0f && at(4, 13) == 75.0f && at(2, 1) == 0.0f, "a place given away twice gives its water once, to the first move's place");

		at(3, 2) = 9.0f;
		AvPxCardWindow_Replace(&water, cellsX, cellsZ, sheets, { { nameOf(3, 2), nameOf(3, 2) } }, &refused);
		Check(at(3, 2) == 9.0f && refused == 0, "a place given to itself keeps its water");

		at(5, 3) = none;
		at(6, 3) = 2.0f;
		AvPxCardWindow_Replace(&water, cellsX, cellsZ, sheets, { { nameOf(5, 3), nameOf(6, 3) } }, &refused);
		Check(at(5, 3) == 0.0f && at(6, 3) == 2.0f, "water that is no number moves as none: the place it was given to keeps its own, and the giver holds none");

		// over many random moves among real places: the sum the same, to the float's own rounding
		int notKept = 0;

		for (int k = 0; k < 400; k++)
		{
			for (float &v : water)
			{
				v = Chance() < 0.5f ? 0.0f : 1000.0f * Chance();
			}

			std::vector<AvPxCardMoveOf> moves;

			for (int m = 0; m < 12; m++)
			{
				int const sa = (int)(Chance() * sheets), sb = (int)(Chance() * sheets);
				AvPxCardMoveOf move;

				move.from = nameOf((int)(Chance() * cellsX), sa * (cellsZ + 1) + (int)(Chance() * cellsZ));
				move.to = nameOf((int)(Chance() * cellsX), sb * (cellsZ + 1) + (int)(Chance() * cellsZ));
				moves.push_back(move);
			}

			double const was = Sum(water);

			AvPxCardWindow_Replace(&water, cellsX, cellsZ, sheets, moves, &refused);
			notKept += (fabs(Sum(water) - was) <= 1.0e-3 * (was > 1.0 ? was : 1.0) && refused == 0) ? 0 : 1;
		}

		Check(notKept == 0, "at 400 sets of 12 random moves among real places: the water's sum is the same every time (" + std::to_string(notKept) + " not)");
	}

	printf("%d checks, %d failed\n", checksRun, checksFailed);
	return checksFailed ? 1 : 0;
}
