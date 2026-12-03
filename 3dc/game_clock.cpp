// game_clock.cpp: the looks time of the game's one clock (game_clock.h says why there are two kinds). Written 2026-12-03 for the AvP port.

#include "game_clock.h"

static const int *frames = 0;            // the game's frame counter, once winmain.cpp has given it
static bool looksFollowTheFrames = false;
static int looksWrongFrom = 0;

void GameClock_KnowTheFrames(const int *frameCounter)
{
	frames = frameCounter;
}

void GameClock_LooksFollowTheFrames(bool on)
{
	looksFollowTheFrames = on;
}

void GameClock_LooksWrongFrom(int frame)
{
	looksWrongFrom = frame;
}

// The control (-renderlookswrong): from its frame on, looks time is a second ahead
static bool LooksAreWrongNow()
{
	return frames && looksWrongFrom > 0 && *frames >= looksWrongFrom;
}

double GameClock_LooksSeconds()
{
	double const seconds = (frames && looksFollowTheFrames) ? (double)*frames * 0.016 : (double)GameClock_Milliseconds() / 1000.0;

	return LooksAreWrongNow() ? seconds + 1.0 : seconds;
}

uint32_t GameClock_LooksMilliseconds()
{
	uint32_t const milliseconds = (frames && looksFollowTheFrames) ? (uint32_t)*frames * 16u : GameClock_Milliseconds();

	return LooksAreWrongNow() ? milliseconds + 1000u : milliseconds;
}
