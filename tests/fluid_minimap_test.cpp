// The test for avpx/renderer/shared/fluid_minimap.h: THE FLUID MINIMAP, the little map's grid: every sheet of the water's map as a panel inside one rectangle. What must
// hold: two sheets in the rectangle of today's two panels are today's two panels, pixel for pixel; for every number of sheets from 1 to 8, on odd screens and
// odd maps, there is a panel a sheet, in reading order, all of one size, each inside the rectangle, no two over one another; a cell gets the most pixels any
// number of columns gives, a whole number of them where one fits; and what cannot be laid (no sheet, no cell, a gap under 0, a rectangle too small for a cell)
// lays nothing. Written 2026-12-29 for the AvP port. tests/build.ps1 compiles every tests/*_test.cpp file by itself and runs it; main() returns a non-zero
// result if any check failed. It runs none of the game.

#include <math.h>
#include <stdio.h>

#include <algorithm>
#include <string>
#include <vector>

#include "fluid_minimap.h"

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

// the most pixels a cell any number of columns gives, worked out here the long way, for the rule's own answer to be held to
static double BestScaleByHand(int width, int height, int cellsX, int cellsZ, int sheets, int gap)
{
	double best = 0.0;

	for (int columns = 1; columns <= sheets; columns++)
	{
		int rows = 0;

		while (rows * columns < sheets)
		{
			rows++;
		}

		double const across = (width - (columns - 1) * gap) / (double)columns, along = (height - (rows - 1) * gap) / (double)rows;

		if (across <= 0.0 || along <= 0.0)
		{
			continue;
		}

		double scale = std::min(across / cellsX, along / cellsZ);

		scale = scale >= 1.0 ? floor(scale) : scale;
		best = std::max(best, scale);
	}

	return best;
}

// what must hold of any grid laid: the top of this file. Empty when it holds, else what does not
static std::string WhatIsWrong(AvPxFluidMinimap const &g, int left, int top, int width, int height, int cellsX, int cellsZ, int sheets, int gap)
{
	if ((int)g.panels.size() != sheets)
	{
		return "not a panel a sheet";
	}

	if (!(fabs((double)g.scale - BestScaleByHand(width, height, cellsX, cellsZ, sheets, gap)) < 1e-6))
	{
		return "not the most pixels a cell";
	}

	if (g.scale >= 1.0f && g.scale != floorf(g.scale))
	{
		return "a cell of a fraction of pixels where a whole one fits";
	}

	for (int s = 0; s < sheets; s++)
	{
		AvPxFluidMinimapPanel const &p = g.panels[(size_t)s];

		if (p.left < left || p.top < top || p.right > left + width || p.bottom > top + height || p.right <= p.left || p.bottom <= p.top)
		{
			return "panel " + std::to_string(s) + " is not inside the rectangle";
		}

		if (!(fabs(p.corner[2] - g.scale * cellsX) < 1e-3) || !(fabs(p.corner[3] - g.scale * cellsZ) < 1e-3))
		{
			return "panel " + std::to_string(s) + " is not the map at the cell's size";
		}

		if (s > 0)
		{
			AvPxFluidMinimapPanel const &before = g.panels[(size_t)s - 1];
			bool const sameRow = p.corner[1] == before.corner[1] && p.corner[0] > before.corner[0];
			bool const nextRow = p.corner[1] > before.corner[1] && p.corner[0] == g.panels[0].corner[0];

			if (!sameRow && !nextRow)
			{
				return "panel " + std::to_string(s) + " is not in reading order";
			}
		}

		for (int o = 0; o < s; o++)
		{
			AvPxFluidMinimapPanel const &q = g.panels[(size_t)o];

			if (p.left < q.right && q.left < p.right && p.top < q.bottom && q.top < p.bottom)
			{
				return "panels " + std::to_string(o) + " and " + std::to_string(s) + " lie over one another";
			}
		}
	}

	return std::string();
}

int main()
{
	printf("two sheets in today's two panels' rectangle are today's two panels\n");
	{
		// today: a map of 100 by 60 cells at 3 pixels a cell from (16, 16), the second sheet beside it 8 pixels on
		AvPxFluidMinimap g;
		bool const laid = AvPxFluidMinimap_Lay(16, 16, 2 * 300 + 8, 180, 100, 60, 2, 8, &g);

		Check(laid && g.columns == 2 && g.rows == 1 && g.scale == 3.0f, "laid as two columns, one row, 3 pixels a cell");
		Check(laid && g.panels.size() == 2 && g.panels[0].left == 16 && g.panels[0].top == 16 && g.panels[0].right == 316 && g.panels[0].bottom == 196
			&& g.panels[0].corner[0] == 16.0f && g.panels[0].corner[2] == 300.0f, "the first sheet's panel is today's first: 16 to 316 across, 16 to 196 down");
		Check(laid && g.panels.size() == 2 && g.panels[1].left == 324 && g.panels[1].right == 624 && g.panels[1].top == 16 && g.panels[1].corner[0] == 324.0f,
			"the second sheet's panel is today's second: 8 pixels on, 324 to 624");
	}

	printf("1 to 8 sheets, odd screens and odd maps: a panel a sheet, in order, inside, apart, at the most pixels a cell\n");
	{
		struct Case
		{
			int width, height, cellsX, cellsZ;
		};

		// (a map of 200 by 150 cells in today's rectangle at 2 pixels a cell; a wide screen's third; a map taller than wide; a small screen; a map of one cell; a map of 512 a side in little room)
		Case const cases[] = { { 2 * 400 + 8, 300, 200, 150 }, { 1919 / 3 * 2 + 8, 537, 211, 97 }, { 2 * 90 + 8, 270, 30, 90 }, { 333, 200, 64, 64 }, { 41, 17, 1, 1 }, { 2 * 213 + 8, 213, 512, 512 } };

		for (Case const &c : cases)
		{
			for (int sheets = 1; sheets <= 8; sheets++)
			{
				AvPxFluidMinimap g;
				bool const laid = AvPxFluidMinimap_Lay(16, 16, c.width, c.height, c.cellsX, c.cellsZ, sheets, 8, &g);
				std::string const wrong = laid ? WhatIsWrong(g, 16, 16, c.width, c.height, c.cellsX, c.cellsZ, sheets, 8) : std::string("not laid");

				Check(wrong.empty(), std::to_string(sheets) + " sheets of a " + std::to_string(c.cellsX) + " by " + std::to_string(c.cellsZ) + " map in " + std::to_string(c.width) + " by "
					+ std::to_string(c.height) + " pixels: " + (wrong.empty() ? "laid, " + std::to_string(g.columns) + " by " + std::to_string(g.rows) + ", " + std::to_string(g.scale) + " pixels a cell" : wrong));
			}
		}
	}

	printf("five sheets of a map of 200 by 150 cells\n");
	{
		// the map of 200 by 150 cells at 2 pixels a cell today (two panels, 808 by 300): three columns of two rows, each a cell just under a pixel
		AvPxFluidMinimap g;
		bool const laid = AvPxFluidMinimap_Lay(16, 16, 808, 300, 200, 150, 5, 8, &g);

		Check(laid && g.columns == 3 && g.rows == 2 && g.panels.size() == 5 && g.scale < 1.0f && g.scale > 0.95f, "three columns, two rows, five panels, a cell 0.95 to 1 pixel");
		Check(laid && g.panels.size() == 5 && g.panels[3].corner[0] == 16.0f && g.panels[3].corner[1] > g.panels[0].corner[1], "the fourth sheet starts the second row, at the left");
	}

	printf("what cannot be laid lays nothing\n");
	{
		AvPxFluidMinimap g;

		g.columns = 7;
		Check(!AvPxFluidMinimap_Lay(16, 16, 808, 300, 200, 150, 0, 8, &g) && g.panels.empty() && g.columns == 0, "no sheet: nothing, and what the grid held is cleared");
		Check(!AvPxFluidMinimap_Lay(16, 16, 808, 300, 0, 150, 2, 8, &g) && !AvPxFluidMinimap_Lay(16, 16, 808, 300, 200, 0, 2, 8, &g) && g.panels.empty(), "a map of no cells: nothing");
		Check(!AvPxFluidMinimap_Lay(16, 16, 0, 300, 200, 150, 2, 8, &g) && !AvPxFluidMinimap_Lay(16, 16, 808, -1, 200, 150, 2, 8, &g) && g.panels.empty(), "a rectangle of no size: nothing");
		Check(!AvPxFluidMinimap_Lay(16, 16, 808, 300, 200, 150, 2, -1, &g) && g.panels.empty(), "a gap under 0: nothing");
		Check(!AvPxFluidMinimap_Lay(16, 16, 10, 10, 10, 10, 8, 8, &g) && g.panels.empty(), "eight sheets in 10 by 10 pixels with gaps of 8: no column count leaves a panel any room (one column: 8 rows need 56 pixels of gaps; two: 4 rows need 24; three or more: 16 across), so nothing");
		Check(!AvPxFluidMinimap_Lay(16, 16, 808, 300, 200, 150, 2, 8, nullptr), "no grid to lay into: false");
	}

	printf("%d checks, %d failed\n", checksRun, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
