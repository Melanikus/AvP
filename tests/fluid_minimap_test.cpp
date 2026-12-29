// The test for avpx/renderer/shared/fluid_minimap.h: THE FLUID MINIMAP, the little map's grid: every sheet of the water's map as a panel inside one rectangle. What must
// hold: two sheets in the rectangle of today's two panels are today's two panels, pixel for pixel; for every number of sheets from 1 to 8, on odd screens and
// odd maps, there is a panel a sheet, in reading order, all of one size, each inside the rectangle, no two over one another; a cell gets the most pixels any
// number of columns gives, a whole number of them where one fits; and what cannot be laid (no sheet, no cell, a gap under 0, a rectangle too small for a cell)
// lays nothing. Written 2026-12-29 for the AvP port. tests/build.ps1 compiles every tests/*_test.cpp file by itself and runs it; main() returns a non-zero
// result if any check failed. It runs none of the game.

#include <math.h>
#include <stdio.h>

#include <algorithm>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "fluid_minimap.h"
#include "flood_snow_view.h"   // FloodSnowListKey: the copies' key (the build-up's level number with a list's address and length)

// One of the game's source files as text, found from this file's own place, with Windows line ends made plain. A file that can't be read is empty, and the checks on it fail
static std::string ReadSourceFile(char const *name)
{
	std::string const path = __FILE__;
	std::string::size_type const tests = path.rfind("tests");
	std::string plain;

	if (tests != std::string::npos)
	{
		std::ifstream file((path.substr(0, tests) + name).c_str(), std::ios::binary);
		std::stringstream all;
		all << file.rdbuf();

		for (char const letter : all.str())
		{
			if (letter != '\r')
			{
				plain += letter;
			}
		}
	}

	return plain;
}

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

// whether a source's text holds a line, and how many times
static bool Has(std::string const &text, char const *line)
{
	return text.find(line) != std::string::npos;
}

static int CountOf(std::string const &text, char const *line)
{
	int count = 0;
	size_t const length = std::string(line).size();

	for (size_t at = text.find(line); length > 0 && at != std::string::npos; at = text.find(line, at + length))
	{
		count++;
	}

	return count;
}

// the text of a function of a source, from its first line to its closing brace at the line's start (empty when it isn't there)
static std::string FunctionOf(std::string const &text, char const *firstLine)
{
	size_t const start = text.find(firstLine);
	size_t const end = start == std::string::npos ? std::string::npos : text.find("\n}\n", start);

	return end == std::string::npos ? std::string() : text.substr(start, end - start);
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

	printf("the box asked (-renderminimapsize=W or =W,H): read as outside input\n");
	{
		struct Word
		{
			char const *text;
			bool good;
			int w, h;
		};

		Word const words[] = { { "40", true, 40, 0 }, { "40,25", true, 40, 25 }, { "1", true, 1, 0 }, { "100", true, 100, 0 }, { "100,100", true, 100, 100 }, { "1,1", true, 1, 1 },
			{ "33 -dev", true, 33, 0 }, { "33,20\t", true, 33, 20 }, { "040", true, 40, 0 },
			{ "0", false, 0, 0 }, { "101", false, 0, 0 }, { "40,0", false, 0, 0 }, { "40,101", false, 0, 0 }, { "-5", false, 0, 0 }, { "", false, 0, 0 }, { "40,", false, 0, 0 },
			{ ",40", false, 0, 0 }, { "40,25,10", false, 0, 0 }, { "4x", false, 0, 0 }, { "40.5", false, 0, 0 }, { "1000", false, 0, 0 }, { "0040", false, 0, 0 } };

		for (Word const &w : words)
		{
			AvPxFluidMinimapSize size;

			size.widthPercent = 7;
			size.heightPercent = 7;

			bool const read = AvPxFluidMinimap_ReadSize(w.text, &size);
			bool const right = w.good ? (read && size.widthPercent == w.w && size.heightPercent == w.h) : (!read && size.widthPercent == 7 && size.heightPercent == 7);

			Check(right, std::string("\"") + w.text + "\": " + (w.good ? "read as " + std::to_string(w.w) + (w.h ? "," + std::to_string(w.h) : std::string(" (the height the grid's own)")) : std::string("refused, nothing set")));
		}

		AvPxFluidMinimapSize unread;
		Check(!AvPxFluidMinimap_ReadSize(nullptr, &unread) && !AvPxFluidMinimap_ReadSize("40", nullptr), "no word, or nowhere to put it: refused");
	}

	printf("the box in pixels\n");
	{
		int w = -1, h = -1;
		AvPxFluidMinimapSize one, two, none, all;

		one.widthPercent = 40;
		two.widthPercent = 40;
		two.heightPercent = 25;
		all.widthPercent = 100;
		all.heightPercent = 100;

		Check(AvPxFluidMinimap_Box(1920, 1080, one, &w, &h) && w == 768 && h == 1048, "40 on a 1920 by 1080 screen: 768 pixels wide (40% of 1920), as tall as the screen less its two margins (1048)");
		Check(AvPxFluidMinimap_Box(1920, 1080, two, &w, &h) && w == 768 && h == 270, "40,25: 768 by 270 (25% of 1080)");
		Check(AvPxFluidMinimap_Box(1920, 1080, all, &w, &h) && w == 1888 && h == 1048, "100,100: held to the screen less 16 pixels on either side, 1888 by 1048");
		Check(AvPxFluidMinimap_Box(1919, 1079, one, &w, &h) && w == 767 && h == 1047, "an odd screen, 1919 by 1079: 767 (40% rounded down) by 1047");

		AvPxFluidMinimapSize least;

		least.widthPercent = 1;
		least.heightPercent = 1;
		Check(AvPxFluidMinimap_Box(1920, 1080, least, &w, &h) && w == 19 && h == 10, "1,1: 19 by 10 pixels");
		w = h = -1;
		Check(!AvPxFluidMinimap_Box(1920, 1080, none, &w, &h) && w == -1 && h == -1, "no size asked: no box, nothing set (the map keeps the box it always had)");
		Check(!AvPxFluidMinimap_Box(32, 1080, one, &w, &h) && !AvPxFluidMinimap_Box(1920, 20, one, &w, &h) && w == -1, "a screen no wider or taller than its two margins: no box");
		Check(!AvPxFluidMinimap_Box(60, 1080, least, &w, &h) && w == -1, "1% of 60 pixels is no pixel: no box");

		// THE GRID IN THE BOX: one number, five sheets of a map of 200 by 150 cells. The panels take 40% of the width at most, and their height is theirs
		AvPxFluidMinimap g;
		bool const boxed = AvPxFluidMinimap_Box(1920, 1080, one, &w, &h);
		bool const laid = boxed && AvPxFluidMinimap_Lay(16, 16, w, h, 200, 150, 5, 8, &g);
		long right = 0, bottom = 0;

		for (AvPxFluidMinimapPanel const &p : g.panels)
		{
			right = std::max(right, p.right);
			bottom = std::max(bottom, p.bottom);
		}

		Check(laid && g.rows == 2 && g.columns == 3, "at one pixel a cell whatever the columns, the fewest rows win: 3 by 2 (the box is filled across, not down)");
		Check(laid && g.panels.size() == 5 && right <= 16 + 768 && bottom <= 16 + 1048 && WhatIsWrong(g, 16, 16, w, h, 200, 150, 5, 8).empty(),
			"in it, five sheets: " + std::to_string(g.columns) + " by " + std::to_string(g.rows) + " panels of " + std::to_string(g.scale) + " pixels a cell, out to x " + std::to_string(right) + " and y " + std::to_string(bottom));
	}

	printf("the number written on a panel: its digit's dots, as the check shader reads them\n");
	{
		bool allDigits = true;

		for (int d = 0; d <= 9; d++)
		{
			int const dots = AvPxFluidMinimap_DigitDots(d);

			for (int down = 0; down < 5; down++)
			{
				for (int across = 0; across < 3; across++)
				{
					allDigits = allDigits && AvPxFluidMinimap_DotLit(dots, across, down) == (kAvPxFluidMinimapDigits[d][down][across] == '#');
				}
			}
		}

		Check(allDigits, "every digit 0 to 9, read back dot by dot by the shader's own sum, is the digit drawn");
		Check(AvPxFluidMinimap_DigitDots(0) == 31599 && AvPxFluidMinimap_DigitDots(1) == 11415 && AvPxFluidMinimap_DigitDots(8) == 31727, "0, 1 and 8 as the numbers the shader is given (31599, 11415, 31727)");
		Check(AvPxFluidMinimap_DigitDots(-1) == 0 && AvPxFluidMinimap_DigitDots(10) == 0 && !AvPxFluidMinimap_DotLit(0, 0, 0) && !AvPxFluidMinimap_DotLit(31727, 3, 0) && !AvPxFluidMinimap_DotLit(31727, 0, 5),
			"no digit (under 0, over 9): nothing written; no dot is lit off the 3 by 5");

		AvPxFluidMinimapPanel small, large, tiny;
		float label[4] = { 9.0f, 9.0f, 9.0f, 9.0f };

		small.left = 149; small.top = 16; small.right = 275; small.bottom = 97;   // (a panel of the hidden run's grid: 126 by 81 pixels)
		large.left = 16; large.top = 16; large.right = 280; large.bottom = 187;
		tiny.left = 16; tiny.top = 16; tiny.right = 24; tiny.bottom = 24;

		AvPxFluidMinimap_Label(small, 1, label);
		Check(label[0] == 11415.0f && label[1] == 152.0f && label[2] == 19.0f && label[3] == 2.0f, "a panel 81 pixels tall: its number 3 pixels in from its corner, a dot of 2 pixels (a thirtieth of its height)");
		AvPxFluidMinimap_Label(large, 4, label);
		Check(label[0] == (float)AvPxFluidMinimap_DigitDots(4) && label[3] == 4.0f, "a panel 171 pixels tall: dots of 4 pixels, the most");
		AvPxFluidMinimap_Label(tiny, 2, label);
		Check(label[0] == 0.0f && label[1] == 0.0f && label[3] == 0.0f, "a panel of 8 by 8 pixels: a digit of 1-pixel dots and its 3 pixels to spare do not fit, so nothing is written");

		// THE SHADER'S OWN LINE, read from its file: the sum above is its sum
		std::string const shader = ReadSourceFile("avpx/shaders/hlsl/snowCardCheck.psh");
		Check(shader.find("float place = 14.0f - (at.y * 3.0f + at.x);") != std::string::npos
			&& shader.find("return Label.x > 0.5f && at.x >= 0.0f && at.y >= 0.0f && at.x < 3.0f && at.y < 5.0f && fmod(floor(Label.x / exp2(place)), 2.0f) > 0.5f;") != std::string::npos
			&& shader.find("float4 Label : register(c8);") != std::string::npos, "snowCardCheck.psh reads the dots by the same sum, from c8");
	}

	printf("the weather's card passes and views are drawn only on a frame that drew a view of the level\n");
	{
		// THE MENU'S FRAME: the little map was drawn over a menu page, the last level's water on its panels, with no level running. The weather's block is in
		// the frame's last drawing, which a menu page's frame has too, so the block asks, once for all of it, whether a view of the level was drawn this frame:
		// a mark set where every view of the level begins (D3D_DrawBackdrop) and cleared as every frame begins, so nothing has to remember to clear it
		std::string const render = ReadSourceFile("avpx/renderer/shared/d3d_render.cpp");
		size_t const at = render.find("\tif (toyFinalFlush && levelViewDrawnThisFrame && !EchoSense_IsShowing())");
		size_t const end = at == std::string::npos ? std::string::npos : render.find("\tEditorFillForTheWorld(false);", at);
		std::string const block = end == std::string::npos ? std::string() : render.substr(at, end - at);
		char const *const calls[] = { "AvPxFall_DrawOnCard();", "AvPxWater_DrawOnCard();", "AvPxSnowCard_Step();", "AvPxSnowAlphaTest_PaintTheLevelRed();",
			"AvPxFloodSnow_DrawOnCard();", "AvPxWaterColumn_DrawOnCard();", "AvPxSnowAlphaTest_KeepTheFrame();", "HeightFog_DrawOnCard(SkyLook_Colour());",
			"AvPxRain_DrawOnCard();", "AvPxDrips_DrawOnCard();", "AvPxSnowCard_DrawCheck();" };
		bool everyOneInside = !block.empty();

		for (char const *call : calls)
		{
			everyOneInside = everyOneInside && Has(block, call) && CountOf(render, call) == 1;
		}

		Check(at != std::string::npos && CountOf(render, "levelViewDrawnThisFrame && !EchoSense_IsShowing()") == 1,
			"SOURCE: the weather's block asks once whether a view of the level was drawn this frame");
		Check(everyOneInside, "SOURCE: every card pass and view of the weather (the falls, the water, the card's step and read, the flood, the columns, the fog, the rain, the drips, the little map) is in that block, and called nowhere else in the file");

		std::string const begun = FunctionOf(render, "void ThisFramesRenderingHasBegun()");
		std::string const backdrop = FunctionOf(render, "void D3D_DrawBackdrop(void)");

		Check(Has(begun, "\tlevelViewDrawnThisFrame = false;") && Has(backdrop, "{\n\tlevelViewDrawnThisFrame = true;") && CountOf(render, "levelViewDrawnThisFrame = true;") == 1
			&& CountOf(render, "levelViewDrawnThisFrame = false;") == 2,
			"SOURCE: the mark is cleared as every frame begins and set only where a view of the level begins (and at its declaration, false)");

		// THE EYE, asked before it is read: Global_VDB_Ptr is 0 until a level's view is made, and a draw that reads it does not lean on another having run first
		std::string const flood = FunctionOf(ReadSourceFile("avpx/renderer/shared/flood_snow_draw.cpp"), "void AvPxFloodSnow_DrawOnCard()");
		std::string const drips = FunctionOf(render, "void AvPxDrips_DrawOnCard()");
		size_t const floodAsks = flood.find("|| !Global_VDB_Ptr"), floodReads = flood.find("Global_VDB_Ptr->");
		size_t const dripsAsks = drips.find("|| !Global_VDB_Ptr"), dripsReads = drips.find("Global_VDB_Ptr->");

		Check(floodAsks != std::string::npos && floodReads != std::string::npos && floodAsks < floodReads && flood.find("return;", floodAsks) < floodReads,
			"SOURCE: the flood's draw returns with no eye before it reads the eye");
		Check(dripsAsks != std::string::npos && dripsReads != std::string::npos && dripsAsks < dripsReads && drips.find("return;", dripsAsks) < dripsReads,
			"SOURCE: the drips return with no eye before they read the eye");
	}

	printf("the weather's state is let go of at the level's end, and each maker starts from that\n");
	{
		// HELD, the menus kept the last level's build-up, its cut's meshes, the card's pictures and the flood's buffers until the next level made its own. The
		// level's end now lets go of all four (each list emptied with its memory, each picture and buffer released), and each maker starts by the same letting go
		std::string const system = FunctionOf(ReadSourceFile("avpx/game/levels/system.cpp"), "int Destroy_CurrentEnvironment(void)");
		std::string const buildUp = ReadSourceFile("avpx/game/weather-water/avpx_weather_buildup.cpp");
		std::string const roofs = ReadSourceFile("avpx/game/weather-water/avpx_rain_roofs_level.cpp");
		std::string const letGo = FunctionOf(buildUp, "void AvPxWeather_LetGoOfTheLevel()");
		size_t const forget = system.find("\tAvPxData_ForgetLevel();"), weather = system.find("\tAvPxWeather_LetGoOfTheLevel();"), modulesGo = system.find("\tDeallocateModules();");

		Check(forget != std::string::npos && weather != std::string::npos && modulesGo != std::string::npos && forget < weather && weather < modulesGo,
			"SOURCE: the level's end lets the weather go, after AvPx's tables and before the level's modules");
		Check(Has(letGo, "AvPxSnowCard_LetGo()") && Has(letGo, "AvPxFloodSnow_LetGo()") && Has(letGo, "AvPxSnowCut_LetGo()") && Has(letGo, "AvPxSkyVolumes_LetGo()")
			&& Has(letGo, "AvPxBuildUp_LetGo()") && Has(letGo, "LogString(\"AvPx weather: the level's end let go of \""),
			"SOURCE: it lets go of the card's pictures, the flood's buffers, the cut, the sky's volumes and the build-up, and says how much in the log");
		Check(Has(FunctionOf(buildUp, "void AvPxBuildUp_Make()"), "{\n\t// the last level's build-up let go of") && Has(FunctionOf(buildUp, "void AvPxBuildUp_Make()"), "\n\tAvPxBuildUp_LetGo();\n")
			&& Has(FunctionOf(roofs, "void AvPxSnowCut_Make()"), "{\n\tAvPxSnowCut_LetGo();") && Has(FunctionOf(roofs, "void AvPxSkyVolumes_Build()"), "{\n\tAvPxSkyVolumes_LetGo();"),
			"SOURCE: the build-up's, the cut's and the sky volumes' makers each start by letting go");
		Check(!Has(buildUp, "AvPxBuildUpModules.clear();") && !Has(buildUp, "AvPxBuildUpFloors.clear();") && !Has(roofs, "AvPxWaterSurfaceCorners.clear();") && !Has(roofs, "AvPxSnowCutCorners.clear();")
			&& Has(buildUp, "AvPxLetGoOf(AvPxBuildUpModules)") && Has(roofs, "AvPxLetGoOf(AvPxWaterSurfaceCorners)"),
			"SOURCE: the largest lists are let go of with their memory, never only cleared (a cleared list keeps its room)");
		Check(Has(FunctionOf(ReadSourceFile("avpx/renderer/shared/snow_card_draw.cpp"), "long long AvPxSnowCard_LetGo()"), "\tReleaseAll(card);\n")
			&& Has(FunctionOf(ReadSourceFile("avpx/renderer/shared/flood_snow_draw.cpp"), "long long AvPxFloodSnow_LetGo()"), "\tReleaseAll();\n"),
			"SOURCE: the card's and the flood's let go of everything they made, by their own release of all");
	}

	printf("a copy kept of one of the build-up's lists is made again for a next level's list, even at the same address and length\n");
	{
		// THE COPIES' KEY (flood_snow_view.h FloodSnowListKey): the walls' views and the doorways' boxes were copied again only for a new address and length (the
		// boxes only for a new length), so a next level's list landing where the last one's was, with as many, kept the last level's copy. The build-up's level
		// number, moved on by every letting go, is now in the key
		FloodSnowListKey key;

		Check(!FloodSnow_CopyHolds(key, 0, nullptr, 0), "no copy made yet: none holds, even of an empty list");

		std::vector<int> list(5, 1);   // a level's list
		unsigned level = 1;

		key.level = level;
		key.address = list.data();
		key.length = list.size();
		key.made = true;
		Check(FloodSnow_CopyHolds(key, level, list.data(), list.size()), "the same level's list, unchanged: the copy holds");

		int const *const where = list.data();

		level++;   // (the level let go of, the next one's list made in the same room)
		list.assign(5, 2);
		Check(list.data() == where && list.size() == 5, "the next level's list lands at the same address with the same length (the case asked)");
		Check(!FloodSnow_CopyHolds(key, level, list.data(), list.size()), "and its copy is made anew: the level number has moved on");
		Check(!FloodSnow_CopyHolds(key, key.level, list.data(), 6) && !FloodSnow_CopyHolds(key, key.level, nullptr, list.size()), "a list of another length, or at another address, is copied anew too");

		std::string const source = ReadSourceFile("avpx/game/weather-water/flood_snow_source.cpp");
		std::string const buildUp = ReadSourceFile("avpx/game/weather-water/avpx_weather_buildup.cpp");

		Check(Has(source, "if (!FloodSnow_CopyHolds(wallsKey, AvPxBuildUpLevel, AvPxBuildUpWalls.data(), AvPxBuildUpWalls.size()))")
			&& Has(source, "if (!FloodSnow_CopyHolds(doorBoxesKey, AvPxBuildUpLevel, AvPxBuildUpDoorBoxes.data(), AvPxBuildUpDoorBoxes.size()))")
			&& !Has(source, "wallsCopiedFrom") && !Has(source, "if (doorBoxViews.size() != AvPxBuildUpDoorBoxes.size())"),
			"SOURCE: the walls' views and the doorways' boxes are copied again unless the copy holds for the level number, the address and the length");
		Check(Has(FunctionOf(buildUp, "long long AvPxBuildUp_LetGo()"), "\tAvPxBuildUpLevel++;"), "SOURCE: every letting go of the build-up moves the level number on");
	}

	printf("%d checks, %d failed\n", checksRun, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
