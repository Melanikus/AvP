// The test of how slow a frame has to be to go in the stall list (avpx/renderer/shared/frame_timing.cpp). Written 2026-12-14 by Melanikus for the AvP port.
//
// WHAT IT TESTS. A frame of 33 ms or more goes in the stall list, which is written to the log. The level editor's frames are often slower
// than that with nothing wrong: most of the log of a long editing session was those lines. So it asks for a higher bound
// (FrameTiming_SetStallMilliseconds). At the game's own bound ten frames of about 47 ms are ten lines (the control: the count can see
// them); with a higher bound they are none. A bound under the game's own, or one that is not a number, leaves the game's own, so no frame
// that took no time is ever listed.
//
// HOW IT RUNS. tests/build.ps1 compiles it with frame_timing.cpp. No card is used: the frames are only "shown", with a wait for their
// length. The two calls into the log are stood in, and every line is kept to be counted. Modified 2026-12-15 for the AvP port: the
// headless switch frame_timing.cpp reads (render_tripwire.h) is stood in too, off, as in a game with a screen. Modified 2026-12-15 for the AvP
// port: frame_timing.cpp reads the clock through platform_time.h, so the test builds with its Windows body (avpx/platform/windows/platform_time_win32.cpp,
// and winmm.lib for its timeGetTime; tests/build-linux.sh takes avpx/platform/linux/platform_time_posix.cpp in its place), and waits with Platform_Sleep.

#include "frame_timing.h"
#include "platform_time.h"

#include <stdint.h>
#include <stdio.h>
#include <math.h>
#include <string>
#include <vector>

static std::vector<std::string> said;

void LogString(const std::string &logString)
{
	said.push_back(logString);
}

void LogTakeWriteTimes(int *writes, float *slowestMilliseconds, int *linesLost)
{
	*writes = 0;
	*slowestMilliseconds = 0.0f;
	*linesLost = 0;
}

// The headless switch (render_tripwire.h): off, as in a game with a screen
bool Headless = false;

// The card's clock (frame_timing.h's CardClock_*), which frame_timing.cpp reads when the renderer isn't Direct3D 9's: in the Linux build of this
// test, where tests/build-linux.sh makes USE_D3D9 the null renderer. This test has no card, so there is no clock, as render_null_headless.cpp
// says. Added 2026-12-15 for the AvP port: without these the test didn't link on Linux.
#ifndef USE_D3D9
bool CardClock_Make(int)
{
	return false;
}

void CardClock_Mark(int)
{
}

int CardClock_Read(int, uint64_t *)
{
	return -1;
}

void CardClock_Release()
{
}
#endif

static int checks = 0;
static int checksFailed = 0;

static void Check(bool ok, const char *what, int got)
{
	checks++;

	if (!ok)
	{
		checksFailed++;
	}

	printf("  %s  %s (%d)\n", ok ? "ok" : "FAILED", what, got);
}

// Shows this many frames, each this long, and says how many stall lines they made
static int StallLines(int frames, uint32_t millisecondsEach)
{
	FrameTiming_FrameShown();   // the next frame's time runs from here
	FrameTiming_WriteStalls();
	said.clear();

	for (int i = 0; i < frames; i++)
	{
		if (millisecondsEach)
		{
			Platform_Sleep(millisecondsEach);
		}

		FrameTiming_FrameShown();
	}

	FrameTiming_WriteStalls();

	int lines = 0;

	for (size_t i = 0; i < said.size(); i++)
	{
		lines += said[i].compare(0, 13, "stall: frame ") == 0 ? 1 : 0;
	}

	return lines;
}

int main()
{
	puts("the stall list's bound");

	int lines = StallLines(10, 47);
	Check(lines == 10, "as the game starts, ten frames of 47 ms are ten stall lines", lines);

	FrameTiming_SetStallMilliseconds(1000.0f);
	lines = StallLines(10, 47);
	Check(lines == 0, "with a bound of 1000 ms they are none", lines);

	lines = StallLines(1, 1100);
	Check(lines == 1, "and a frame over the bound is still listed", lines);

	float const notABound[] = { 0.0f, -5.0f, sqrtf(-1.0f) };

	for (int i = 0; i < 3; i++)
	{
		FrameTiming_SetStallMilliseconds(notABound[i]);
		lines = StallLines(10, 0);
		Check(lines == 0, "a bound of nothing, under nothing or not a number: frames that took no time are not listed", lines);
		lines = StallLines(1, 47);
		Check(lines == 1, "and the game's own 33 ms is back", lines);
	}

	printf("%d checks, %d failed\n", checks, checksFailed);
	return checksFailed ? 1 : 0;
}
