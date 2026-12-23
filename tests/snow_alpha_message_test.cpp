// The test for the corner the snow's colour test view leaves alone so that the view key's message can be read (avpx/game/weather-water/snow_tint.h
// AvPxSnowAlphaTest_PartsRoundTheMessage). What must hold: the parts put back and the corner left are the whole frame with nothing twice; the corner is the left half
// of the top third; no part reaches outside the frame; a frame too small to share out is put back whole; a size that is none puts nothing back.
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

// How many of the parts hold the pixel (x, y)
static int Holding(long parts[2][4], int count, long x, long y)
{
	int holding = 0;

	for (int p = 0; p < count; p++)
	{
		holding += (x >= parts[p][0] && x < parts[p][2] && y >= parts[p][1] && y < parts[p][3]) ? 1 : 0;
	}

	return holding;
}

int main()
{
	long const sizes[5][2] = { { 2560, 1440 }, { 1920, 1080 }, { 640, 480 }, { 1001, 701 }, { 8, 8 } };

	for (int s = 0; s < 5; s++)
	{
		long const width = sizes[s][0], height = sizes[s][1];
		long parts[2][4] = {};
		int const count = AvPxSnowAlphaTest_PartsRoundTheMessage(width, height, parts);
		bool inside = count == 2, once = true, cornerLeft = true;

		for (int p = 0; p < count; p++)
		{
			inside = inside && parts[p][0] >= 0 && parts[p][1] >= 0 && parts[p][2] <= width && parts[p][3] <= height && parts[p][0] < parts[p][2] && parts[p][1] < parts[p][3];
		}

		for (long y = 0; y < height; y++)
		{
			for (long x = 0; x < width; x++)
			{
				bool const corner = x < width / 2 && y < height / 3;
				int const holding = Holding(parts, count, x, y);

				once = once && holding <= 1;
				cornerLeft = cornerLeft && holding == (corner ? 0 : 1);
			}
		}

		Check(inside && once && cornerLeft, std::to_string(width) + " x " + std::to_string(height) + ": two parts inside the frame, every pixel outside the left half of the top third put back once, none inside it");
	}

	{
		long parts[2][4] = {};
		Check(AvPxSnowAlphaTest_PartsRoundTheMessage(7, 500, parts) == 1 && parts[0][0] == 0 && parts[0][1] == 0 && parts[0][2] == 7 && parts[0][3] == 500, "a frame under 8 across is put back whole");
		Check(AvPxSnowAlphaTest_PartsRoundTheMessage(500, 7, parts) == 1 && parts[0][2] == 500 && parts[0][3] == 7, "and one under 8 down");
		Check(AvPxSnowAlphaTest_PartsRoundTheMessage(0, 500, parts) == 0 && AvPxSnowAlphaTest_PartsRoundTheMessage(500, -3, parts) == 0, "a size that is none puts nothing back");
		Check(kAvPxSnowAlphaTestNameSeconds >= 3 && kAvPxSnowAlphaTestNameSeconds <= 10, "the corner is left for a few seconds: no shorter than the HUD keeps a message (2 s), no longer than 10");
	}

	printf("%d checks, %d failed\n", checksRun, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
