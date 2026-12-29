// The test for avpx/game/weather-water/card_movers.h: HOW THE MOVERS' FEET GO TO THE CARD. What must hold: a side takes one draw for every 8 feet or part of
// that, and one with none when there are none (so a shut slice opens again); each batch's numbers say its side, whether it is the first, how many feet it holds
// and the cell, then the map's origin, and its feet in AvPxMoverFoot's order from c64, the rest left at 0; and, read as text, the card draws the slice and the
// widths once a frame before its steps, makes no picture on a level where no foot was ever sent, has the flux read this frame's widths only when they were
// drawn, and loads the two passes. Written 2026-12-29 for the AvP port. tests/build.ps1 compiles this, and the program gives back a non-zero result if any
// check failed. It runs none of the game.

#include <stdio.h>

#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "card_movers.h"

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

// a file of the repository as text, its CRs left out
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

static AvPxMoverFoot Foot(int n)
{
	AvPxMoverFoot f;

	f.x0 = 1000.0 + n;
	f.z0 = 2000.0 + n;
	f.x1 = 3000.0 + n;
	f.z1 = 4000.0 + n;
	f.top = 500.0 + n;
	f.bottom = 1500.0 + n;
	return f;
}

int main()
{
	printf("how many draws a side takes:\n");
	{
		Check(AvPxMovers_Batches(0) == 1, "no foot: one draw with none, so a slice that was shut opens again");
		Check(kAvPxMoversFeetABatch == 8, "a batch is 8 feet (water_movers.h, the shader's unrolled batch)");
		Check(AvPxMovers_Batches(1) == 1 && AvPxMovers_Batches(8) == 1, "1 or 8 feet: one draw");
		Check(AvPxMovers_Batches(9) == 2 && AvPxMovers_Batches(16) == 2, "9 or 16 feet: two");
		Check(AvPxMovers_Batches(17) == 3 && AvPxMovers_Batches(8001) == 1001, "17 feet: three; 8001: 1001 (from the count, no cap picked)");
	}

	printf("one batch's numbers:\n");
	{
		std::vector<AvPxMoverFoot> feet;

		for (int n = 0; n < 9; n++)
		{
			feet.push_back(Foot(n));
		}

		float numbers[8], first[kAvPxMoversFeetABatch * 8], second[kAvPxMoversFeetABatch * 8];
		int const inFirst = AvPxMovers_FillBatch(feet, 0, 1, 250.0, -40000, 125000, numbers, first);

		Check(inFirst == 8, "of 9 feet, the first batch holds 8");
		Check(numbers[0] == 1.0f && numbers[1] == 1.0f && numbers[2] == 8.0f && numbers[3] == 250.0f, "c1: the side (+z), first, its 8 feet, the cell's 250 mm");
		Check(numbers[4] == -40000.0f && numbers[5] == 125000.0f && numbers[6] == 0.0f && numbers[7] == 0.0f, "c2: the map's origin x and z, then 0, 0");
		Check(first[0] == 1000.0f && first[1] == 2000.0f && first[2] == 3000.0f && first[3] == 4000.0f && first[4] == 500.0f && first[5] == 1500.0f && first[6] == 0.0f
			&& first[7] == 0.0f, "the first foot from c64: (x0, z0, x1, z1), then (top, bottom, 0, 0)");
		Check(first[7 * 8 + 0] == 1007.0f && first[7 * 8 + 5] == 1507.0f, "the 8th foot in the batch's last two registers");

		int const inSecond = AvPxMovers_FillBatch(feet, 1, 0, 250.0, -40000, 125000, numbers, second);
		bool restZero = true;

		for (int i = 8; i < kAvPxMoversFeetABatch * 8; i++)
		{
			restZero = restZero && second[i] == 0.0f;
		}

		Check(inSecond == 1 && numbers[0] == 0.0f && numbers[1] == 0.0f && numbers[2] == 1.0f, "the second batch: the side (+x), not the first, its one foot");
		Check(second[0] == 1008.0f && second[3] == 4008.0f && restZero, "its one foot first, and every register after it 0");

		std::vector<AvPxMoverFoot> const none;
		int const inNone = AvPxMovers_FillBatch(none, 0, 0, 250.0, 0, 0, numbers, second);
		Check(inNone == 0 && numbers[1] == 1.0f && numbers[2] == 0.0f && second[0] == 0.0f, "no foot: a first batch that holds none (it opens the slice)");
		Check(AvPxMovers_FillBatch(feet, 2, 0, 250.0, 0, 0, numbers, second) == 0 && numbers[2] == 0.0f, "a batch past the last holds none");
	}

	printf("the card, read as text (snow_card_draw.cpp, render_start.cpp, render_common.h):\n");
	{
		std::string const card = ReadSourceFile("avpx/renderer/shared/snow_card_draw.cpp");
		std::string const start = ReadSourceFile("avpx/renderer/shared/render_start.cpp"), common = ReadSourceFile("avpx/renderer/shared/render_common.h");
		size_t const step = card.find("void AvPxSnowCard_Step()");
		size_t const movers = card.find("\tcard.moversDrawn = MoversFrame();", step), steps = card.find("\t\t\tdone = OneStep(inputs);", step);

		Check(!card.empty() && step != std::string::npos && movers != std::string::npos && steps != std::string::npos && movers < steps,
			"SOURCE: the card draws the slice and the widths once a frame, before its steps");
		Check(card.find("{ 2, card.moversDrawn ? card.moverWidths : card.widths }") != std::string::npos && card.find("{ 2, card.widths }") == std::string::npos,
			"SOURCE: the flux reads this frame's widths only on a frame the movers were drawn, the table's on every other");
		Check(card.find("\t\tif (feet.empty() && !card.moversX[0])\n\t\t{\n\t\t\treturn false;   // a level where no foot was ever sent: no picture is made, nothing changes") != std::string::npos,
			"SOURCE: a level where no foot was ever sent makes no picture and changes nothing");
		Check(card.find("for (size_t batch = 0; batch < AvPxMovers_Batches(feet.size()) && drawn; batch++)") != std::string::npos,
			"SOURCE: the batches come from the feet's count, with no cap picked");
		Check(start.find("d3d.snowCardMoversEffect = d3d.effectSystem->Add(\"snowCardMovers\", \"shadowBlur.vsh\", \"snowCardMovers.psh\", d3d.mainDecl);") != std::string::npos
			&& start.find("d3d.snowCardWidthsEffect = d3d.effectSystem->Add(\"snowCardWidths\", \"shadowBlur.vsh\", \"snowCardWidths.psh\", d3d.mainDecl);") != std::string::npos
			&& common.find("effectID_t\t\t\t\tsnowCardMoversEffect;") != std::string::npos && common.find("effectID_t\t\t\t\tsnowCardWidthsEffect;") != std::string::npos,
			"SOURCE: the two passes are loaded as the card's other passes are");
	}

	printf("card_movers_test: %d checks, %d failed\n", checksRun, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
