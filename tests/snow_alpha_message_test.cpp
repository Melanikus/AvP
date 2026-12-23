// The test for the band the snow's colour test view leaves alone so that the view key's message can be read (avpx/game/weather-water/snow_tint.h
// AvPxSnowAlphaTest_PartUnderTheMessage). What must hold: the part put back is everything under the top sixth, from side to side, and nothing of the band; it never
// reaches outside the frame; a frame too small to share out is put back whole; a size that is none puts nothing back.
// Written 2026-12-23 for the AvP port. tests/build.ps1 compiles this, and the program gives back a non-zero result if any check failed. It runs none of the game.

#include <stdio.h>

#include <string>

#include "snow_tint.h"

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

int main()
{
	long const sizes[5][2] = { { 2560, 1440 }, { 1920, 1080 }, { 640, 480 }, { 1001, 701 }, { 8, 8 } };

	for (int s = 0; s < 5; s++)
	{
		long const width = sizes[s][0], height = sizes[s][1];
		long part[4] = { -1, -1, -1, -1 };
		bool const made = AvPxSnowAlphaTest_PartUnderTheMessage(width, height, part);

		Check(made && part[0] == 0 && part[2] == width && part[3] == height && part[1] == height / 6 && part[1] >= 1 && part[1] < height,
			std::to_string(width) + " x " + std::to_string(height) + ": the part put back runs from side to side, from a sixth of the way down to the bottom, inside the frame");
	}

	{
		long part[4] = { -1, -1, -1, -1 };
		Check(AvPxSnowAlphaTest_PartUnderTheMessage(7, 500, part) && part[0] == 0 && part[1] == 0 && part[2] == 7 && part[3] == 500, "a frame under 8 across is put back whole");
		Check(AvPxSnowAlphaTest_PartUnderTheMessage(500, 7, part) && part[1] == 0 && part[2] == 500 && part[3] == 7, "and one under 8 down");

		long kept[4] = { 11, 22, 33, 44 };
		Check(!AvPxSnowAlphaTest_PartUnderTheMessage(0, 500, kept) && !AvPxSnowAlphaTest_PartUnderTheMessage(500, -3, kept) && kept[0] == 11 && kept[1] == 22 && kept[2] == 33 && kept[3] == 44,
			"a size that is none puts nothing back and leaves the part as it was");
		Check(kAvPxSnowAlphaTestNameSeconds >= 3 && kAvPxSnowAlphaTestNameSeconds <= 10, "the band is left for a few seconds: no shorter than the HUD keeps a message (2 s), no longer than 10");
	}

	printf("%d checks, %d failed\n", checksRun, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
