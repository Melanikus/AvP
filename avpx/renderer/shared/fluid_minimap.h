// fluid_minimap.h: THE FLUID MINIMAP, the little map's grid: every sheet of the water's map, in order, as panels inside one rectangle. Written 2026-12-29 for the AvP port.
// Pure: snow_card_draw.cpp (AvPxSnowCard_DrawCheck) asks it, and tests/fluid_minimap_test.cpp holds it by its rows.
//
// WHY. The water lies on sheets (water_tall.h): the ground under the sky, and the floors under cover, up to eight with a sheet a floor. The little map
// (-dev -renderminimap) showed the first sheet and, beside it, the second alone, so on a level with more sheets the rest were never seen. Now, in the
// water's view, every sheet is a panel of its own, the first to the last in reading order (left to right, then the next row), all inside the very rectangle
// the two panels took: each panel is smaller.
//
// THE RULE. For each number of columns from 1 to the sheets, the rows are as many as the sheets need; a panel may then be as wide as the rectangle's width
// less the gaps, shared by the columns, and as tall likewise by the rows. A cell gets the most pixels that fit both ways: a whole number of them where at
// least one fits (so every cell is the same size on the screen), else the fraction that fits. The columns that give a cell the most pixels win; at the same
// size, the fewer columns (the first found). Each panel is the map at that size, the panels a gap apart, from the rectangle's top-left corner.
#pragma once

#include <math.h>

#include <vector>

// ONE PANEL: its rectangle on the screen in whole pixels (left and top included, right and bottom not: a scissor's), and the corner the check shader is
// given (snowCardCheck.psh Corner: left, top, width, height, which may hold a fraction)
struct AvPxFluidMinimapPanel
{
	long left = 0, top = 0, right = 0, bottom = 0;
	float corner[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
};

struct AvPxFluidMinimap
{
	int columns = 0, rows = 0;
	float scale = 0.0f;                    // pixels a cell
	std::vector<AvPxFluidMinimapPanel> panels;  // one a sheet, the first sheet's first
};

// THE GRID of `sheets` panels of a map of cellsX by cellsZ cells inside the rectangle (left, top, width, height), gap pixels apart (the rule: the top of this
// file). False, and nothing laid, for no sheet, no cell, a rectangle of no size, a gap under 0, or a rectangle too small to give a cell any pixel at all
inline bool AvPxFluidMinimap_Lay(int left, int top, int width, int height, int cellsX, int cellsZ, int sheets, int gap, AvPxFluidMinimap *out)
{
	if (!out)
	{
		return false;
	}

	*out = AvPxFluidMinimap();

	if (sheets < 1 || cellsX < 1 || cellsZ < 1 || width < 1 || height < 1 || gap < 0)
	{
		return false;
	}

	int bestColumns = 0, bestRows = 0;
	double bestScale = 0.0;

	for (int columns = 1; columns <= sheets; columns++)
	{
		int const rows = (sheets + columns - 1) / columns;
		double const across = ((double)width - (double)(columns - 1) * (double)gap) / (double)columns;
		double const along = ((double)height - (double)(rows - 1) * (double)gap) / (double)rows;

		if (!(across > 0.0) || !(along > 0.0))
		{
			continue;
		}

		double scale = across / (double)cellsX < along / (double)cellsZ ? across / (double)cellsX : along / (double)cellsZ;

		scale = scale >= 1.0 ? floor(scale) : scale;

		if (scale > bestScale)
		{
			bestScale = scale;
			bestColumns = columns;
			bestRows = rows;
		}
	}

	if (!(bestScale > 0.0))
	{
		return false;
	}

	out->columns = bestColumns;
	out->rows = bestRows;
	out->scale = (float)bestScale;
	out->panels.resize((size_t)sheets);

	double const panelWidth = bestScale * (double)cellsX, panelHeight = bestScale * (double)cellsZ;

	for (int s = 0; s < sheets; s++)
	{
		AvPxFluidMinimapPanel &p = out->panels[(size_t)s];
		double const x = (double)left + (double)(s % bestColumns) * (panelWidth + (double)gap);
		double const z = (double)top + (double)(s / bestColumns) * (panelHeight + (double)gap);

		p.left = (long)floor(x);
		p.top = (long)floor(z);
		p.right = (long)floor(x + panelWidth);
		p.bottom = (long)floor(z + panelHeight);
		p.corner[0] = (float)x;
		p.corner[1] = (float)z;
		p.corner[2] = (float)panelWidth;
		p.corner[3] = (float)panelHeight;
	}

	return true;
}
