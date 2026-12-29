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
// size, the fewer rows (the wider grid: a box asked by its width alone is filled across), and then the fewer columns. Each panel is the map at that size, the panels a gap apart, from the rectangle's top-left corner.
#pragma once

#include <math.h>

#include <algorithm>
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

		if (scale > bestScale || (scale == bestScale && rows < bestRows))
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

// THE NUMBER WRITTEN ON A PANEL (its sheet), drawn by the check shader itself in the same draw as the panel (snowCardCheck.psh Label, c8): a digit of 3 dots
// across by 5 down, white, at the panel's top-left corner. The game loads no font in a level, so the number cannot go through the screen's text; and a pass of
// its own would need a shader of its own. Each digit as it is drawn, top row first, '#' a dot lit:
static char const *const kAvPxFluidMinimapDigits[10][5] = {
	{ "###", "#.#", "#.#", "#.#", "###" }, { ".#.", "##.", ".#.", ".#.", "###" }, { "###", "..#", "###", "#..", "###" }, { "###", "..#", "###", "..#", "###" },
	{ "#.#", "#.#", "###", "..#", "..#" }, { "###", "#..", "###", "..#", "###" }, { "###", "#..", "###", "#.#", "###" }, { "###", "..#", "..#", "..#", "..#" },
	{ "###", "#.#", "###", "#.#", "###" }, { "###", "#.#", "###", "..#", "###" } };

// A DIGIT'S DOTS as the shader takes them: 15 bits, the top row first and each row from the left, the first dot the highest bit. 0 (nothing written) for
// anything that is not a digit from 0 to 9
inline int AvPxFluidMinimap_DigitDots(int digit)
{
	if (digit < 0 || digit > 9)
	{
		return 0;
	}

	int dots = 0;

	for (int row = 0; row < 5; row++)
	{
		for (int across = 0; across < 3; across++)
		{
			dots = dots * 2 + (kAvPxFluidMinimapDigits[digit][row][across] == '#' ? 1 : 0);
		}
	}

	return dots;
}

// whether the dot (across, down) of those dots is lit: the shader's own sum (snowCardCheck.psh OnLabel), in the same steps, so the rows hold it
inline bool AvPxFluidMinimap_DotLit(int dots, int across, int down)
{
	double const place = 14.0 - ((double)down * 3.0 + (double)across);

	return dots > 0 && across >= 0 && down >= 0 && across < 3 && down < 5 && fmod(floor((double)dots / exp2(place)), 2.0) > 0.5;
}

// THE LABEL OF A PANEL for the shader (c8): the digit's dots, its top-left pixel (3 pixels in from the panel's corner) and a dot's side: a thirtieth of the
// panel's height, 1 to 4 pixels, made smaller until the digit fits inside the panel with 3 pixels to spare. All 0, nothing written, where even dots of a pixel
// do not fit
inline void AvPxFluidMinimap_Label(AvPxFluidMinimapPanel const &p, int digit, float label[4])
{
	long const width = p.right - p.left, height = p.bottom - p.top;
	long side = std::max(1L, std::min(4L, height / 30));

	while (side >= 1 && (3 + 3 * side + 3 > width || 3 + 5 * side + 3 > height))
	{
		side--;
	}

	int const dots = side >= 1 ? AvPxFluidMinimap_DigitDots(digit) : 0;

	label[0] = (float)dots;
	label[1] = dots > 0 ? (float)(p.left + 3) : 0.0f;
	label[2] = dots > 0 ? (float)(p.top + 3) : 0.0f;
	label[3] = dots > 0 ? (float)side : 0.0f;
}

// THE BOX ASKED, -dev -renderminimapsize=W or =W,H (winmain.cpp reads it): how much of the screen's top-left the minimap may take, W percent of the screen's
// width and H percent of its height. With W alone the height is the grid's own: its panels laid in W percent of the width, as tall as their cells (square)
// make them, held to the screen. 0: not asked, and the box is the one the map always had
struct AvPxFluidMinimapSize
{
	int widthPercent = 0, heightPercent = 0;
};

inline AvPxFluidMinimapSize &AvPxFluidMinimap_SizeAsked()
{
	static AvPxFluidMinimapSize asked;
	return asked;
}

// READS W or W,H: whole numbers from 1 to 100 (one to three figures), the second after a comma, then a space, a tab or the end. False, and nothing set, for
// anything else (a launch word is outside input)
inline bool AvPxFluidMinimap_ReadSize(const char *text, AvPxFluidMinimapSize *size)
{
	if (!text || !size)
	{
		return false;
	}

	int numbers[2] = { 0, 0 }, count = 0, at = 0;

	for (;;)
	{
		int value = 0, figures = 0;

		while (figures < 4 && text[at] >= '0' && text[at] <= '9')
		{
			value = value * 10 + (text[at] - '0');
			figures++;
			at++;
		}

		if (figures < 1 || figures > 3 || value < 1 || value > 100)
		{
			return false;
		}

		numbers[count++] = value;

		if (text[at] == ',' && count == 1)
		{
			at++;
			continue;
		}

		break;
	}

	if (text[at] != '\0' && text[at] != ' ' && text[at] != '\t')
	{
		return false;
	}

	size->widthPercent = numbers[0];
	size->heightPercent = count == 2 ? numbers[1] : 0;
	return true;
}

// THE BOX IN PIXELS, from the screen's corner at (16, 16): W percent of the screen's width, and H percent of its height (W alone: all the height there is, so
// the grid's own shape decides how much of it the panels take), each held to the screen less 16 pixels on either side. False, and nothing set, when no size is
// asked or the screen is too small to hold any box
inline bool AvPxFluidMinimap_Box(int screenWidth, int screenHeight, AvPxFluidMinimapSize const &size, int *width, int *height)
{
	if (!width || !height || size.widthPercent < 1 || size.widthPercent > 100 || size.heightPercent < 0 || size.heightPercent > 100 || screenWidth <= 32 || screenHeight <= 32)
	{
		return false;
	}

	long long const most[2] = { (long long)screenWidth - 32, (long long)screenHeight - 32 };
	long long const asked[2] = { (long long)screenWidth * size.widthPercent / 100, size.heightPercent > 0 ? (long long)screenHeight * size.heightPercent / 100 : most[1] };
	long long const w = std::min(asked[0], most[0]), h = std::min(asked[1], most[1]);

	if (w < 1 || h < 1)
	{
		return false;
	}

	*width = (int)w;
	*height = (int)h;
	return true;
}
