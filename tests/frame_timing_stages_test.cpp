// frame_timing_stages_test.cpp: THE WEATHER'S MARKS ON THE FRAME'S CLOCK (avpx/renderer/shared/frame_timing.h and .cpp). Written 2026-12-24 for the AvP port.
//
// WHAT IT TESTS. Every stage the clock has, on the card and on the processor, has a name the log says it by; the list of names and the stages are the same length (a stage added to one with
// no name in the other is a row that fails). The weather's processor stages show in the stall list on their own line, with their milliseconds, when a frame that stalled had any; a stall with
// none is the one line it always was. The averages say the weather's stages in microseconds a frame. A mark and a pass's count on a frame that is not being timed do nothing.
//
// HOW IT RUNS. As tests/frame_timing_stall_test.cpp does (the same stand-ins, no card): the frames are only "shown", with a wait for their length. The card's own marks need a card, so the log's
// card lines are looked at by the build's run (the hand-in), not here.

#include "frame_timing.h"
#include "platform_time.h"

#include <stdint.h>
#include <stdio.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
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
	checksFailed += ok ? 0 : 1;
	printf("  %s  %s (%d)\n", ok ? "ok" : "FAILED", what, got);
}

static int Lines(std::string const &start)
{
	int lines = 0;

	for (size_t i = 0; i < said.size(); i++)
	{
		lines += said[i].compare(0, start.size(), start) == 0 ? 1 : 0;
	}

	return lines;
}

static std::string LineStarting(std::string const &start)
{
	for (size_t i = 0; i < said.size(); i++)
	{
		if (said[i].compare(0, start.size(), start) == 0)
		{
			return said[i];
		}
	}

	return std::string();
}

int main()
{
	puts("the names of the stages");
	{
		bool whole = true, different = true;

		for (int a = 0; a < kNumFrameStages; a++)
		{
			char const *const name = FrameTiming_StageName(a);

			whole = whole && name && name[0];

			for (int b = a + 1; b < kNumFrameStages; b++)
			{
				char const *const other = FrameTiming_StageName(b);

				different = different && (!name || !other || strcmp(name, other) != 0);
			}
		}

		Check(whole && different && FrameTiming_StageName(kNumFrameStages) == 0 && FrameTiming_StageName(-1) == 0, "every stage on the card has a name, no two the same, and the list ends where the stages do", kNumFrameStages);

		whole = true;
		different = true;

		for (int a = 0; a < kNumProcessorStages; a++)
		{
			char const *const name = FrameTiming_ProcessorStageName(a);

			whole = whole && name && name[0];

			for (int b = a + 1; b < kNumProcessorStages; b++)
			{
				char const *const other = FrameTiming_ProcessorStageName(b);

				different = different && (!name || !other || strcmp(name, other) != 0);
			}
		}

		Check(whole && different && FrameTiming_ProcessorStageName(kNumProcessorStages) == 0 && FrameTiming_ProcessorStageName(-1) == 0, "and so has every stage on the processor", kNumProcessorStages);
		Check(kStageWeatherStep > kStageAfter && kStageCardCheck < kStagePassPairs && kStagePassSeed == kNumFrameStages - 1 && kProcessorBuildUpStep > kProcessorLog && kProcessorCardCheck == kFirstMakingProcessorStage - 1,
			"the weather's stages come after the older ones, the calls before the passes, in the order the file writes them", 0);
	}

	puts("the places for marks");
	{
		// a frame starts with its first mark used; each later mark takes the next place until the last but one, which only the end of the frame's mark may take
		int used = 1, refused = 0;

		for (int m = 0; m < 310; m++)
		{
			if (FrameTiming_MarkPlaceFree(used, kStageRain))
			{
				used++;
			}
			else
			{
				refused++;
			}
		}

		Check(used == kFrameTimingMostMarks - 1 && refused == 310 - (kFrameTimingMostMarks - 2) && refused > 0, "310 marks on a timed frame: the last place is kept, so the rest are refused, and counted", refused);
		Check(FrameTiming_MarkPlaceFree(kFrameTimingMostMarks - 1, kStageAfter) && !FrameTiming_MarkPlaceFree(kFrameTimingMostMarks - 1, kStageRain) && !FrameTiming_MarkPlaceFree(kFrameTimingMostMarks, kStageAfter),
			"the last place is the end of the frame's own, and none is taken past it", kFrameTimingMostMarks);
		Check(std::string(FrameTiming_StageName(kStageWeatherStep)).find("outside its passes") != std::string::npos, "and the card's step is named for what it is: what lies outside its passes", 0);
	}

	puts("a mark on a frame that is not timed");
	{
		said.clear();

		for (int s = 0; s < kNumFrameStages; s++)
		{
			FrameTiming_Mark((FrameStage)s);
		}

		FrameTiming_CountWeatherPassDrawn();
		FrameTiming_CountCurtainDraw(1000);
		Check(said.empty(), "does nothing, and says nothing: every stage marked, a pass counted", (int)said.size());
	}

	puts("the stall list's weather line");
	{
		FrameTiming_SetStallMilliseconds(0.0f);
		FrameTiming_FrameShown();
		FrameTiming_WriteStalls();
		said.clear();

		{
			ProcessorStageClock clock(kProcessorRain);
			Platform_Sleep(60);
		}

		FrameTiming_FrameShown();
		FrameTiming_WriteStalls();

		std::string const weather = LineStarting("stall: AvPx weather in frame ");

		Check(Lines("stall: frame ") == 1 && Lines("stall: AvPx weather in frame ") == 1, "a stalled frame with rain in it is its stall line and one weather line", Lines("stall: AvPx weather in frame "));
		size_t const rainAt = weather.find("rain ");
		double const rainMs = rainAt == std::string::npos ? -1.0 : atof(weather.c_str() + rainAt + 5);

		Check(rainMs >= 50.0 && rainMs < 400.0, "and the weather line says the rain's milliseconds (60 asked for)", (int)rainMs);
		Check(weather.find("build-up step 0.0") != std::string::npos && weather.find("drips 0.0") != std::string::npos, "with the stages that had none at 0.0", 0);

		said.clear();
		Platform_Sleep(60);
		FrameTiming_FrameShown();
		FrameTiming_WriteStalls();
		Check(Lines("stall: frame ") == 1 && Lines("stall: AvPx weather in frame ") == 0, "a stalled frame with none of the weather's stages is the one line it always was", Lines("stall: frame "));
	}

	puts("the level's making");
	{
		Check(kFirstWeatherProcessorStage == kProcessorBuildUpStep && kFirstMakingProcessorStage == kProcessorMakeAll && kProcessorAlienWaysFrame == kNumProcessorStages - 1 && kFirstMakingProcessorStage > kProcessorCardCheck,
			"the weather's processor stages and the making's follow each other in the order the loops read them", kNumProcessorStages);

		FrameTiming_SetStallMilliseconds(0.0f);
		FrameTiming_FrameShown();
		FrameTiming_WriteStalls();
		said.clear();

		{
			ProcessorStageClock whole(kProcessorMakeAll);

			{
				ProcessorStageClock clock(kProcessorMakeRoofs);
				Platform_Sleep(30);
			}

			{
				ProcessorStageClock clock(kProcessorMakeSnowCut);
				Platform_Sleep(40);
			}
		}

		FrameTiming_FrameShown();
		FrameTiming_WriteStalls();

		std::string const making = LineStarting("stall: the level's making in frame ");
		size_t const sumAt = making.find("the pieces add up to ");
		double const sum = sumAt == std::string::npos ? -1.0 : atof(making.c_str() + sumAt + strlen("the pieces add up to "));
		size_t const wholeAt = making.find("the whole level start ");
		double const whole = wholeAt == std::string::npos ? -1.0 : atof(making.c_str() + wholeAt + strlen("the whole level start "));

		Check(Lines("stall: the level's making in frame ") == 1 && making.find("roof maps ") != std::string::npos && making.find("snow cut ") != std::string::npos, "a frame that held the level's making says each piece, on one line of its own", Lines("stall: the level's making in frame "));
		Check(sum >= 65.0 && sum < 400.0 && whole >= sum - 1.0 && whole < 500.0, "and the pieces' sum (30 and 40 ms asked) and the whole level start (it holds them) are in it", (int)sum);
		Check(making.find("less the clocks above and the whole level start, leave ") != std::string::npos, "and it says what is still in no clock after them", 0);

		said.clear();
		Platform_Sleep(60);
		FrameTiming_FrameShown();
		FrameTiming_WriteStalls();
		Check(Lines("stall: frame ") == 1 && Lines("stall: the level's making in frame ") == 0, "a stalled frame with no piece of the making in it has no such line", Lines("stall: the level's making in frame "));
	}

	puts("the effects first used");
	{
		FrameTiming_FrameShown();
		FrameTiming_WriteStalls();
		said.clear();

		for (uint32_t e = 0; e < 60; e++)
		{
			char name[32];

			sprintf(name, "effect%02u", (unsigned)e);
			FrameTiming_NoteEffectUsed(e, name);
		}

		Platform_Sleep(40);
		FrameTiming_FrameShown();
		FrameTiming_WriteStalls();

		std::string const stall = LineStarting("stall: frame ");

		Check(stall.find("first use of 60 effects: effect00 effect01 ") != std::string::npos, "a stall says how many effects were first used, and names them from the first", (int)stall.size());
		Check(stall.find("effect31 ") != std::string::npos, "and the list is no longer cut at 48 letters (the first 32 are there)", 0);
	}

	puts("the averages");
	{
		said.clear();

		// (the first time the clock reaches its frames it only starts its time; the line comes with the second: so the first frames are quick, the next are the ones that are counted)
		for (int frame = 0; frame < 330; frame++)
		{
			FrameTiming_FrameShown();
		}

		for (int frame = 0; frame < 310; frame++)
		{
			{
				ProcessorStageClock clock(kProcessorCardStep);
				Platform_Sleep(1);
			}

			FrameTiming_FrameShown();
		}

		std::string const average = LineStarting("processor, AvPx weather: us a frame over ");

		Check(!average.empty() && Lines("processor: ms a frame over ") >= 1, "the weather's averages are a line of their own beside the processor's, every time the clock writes them", (int)average.size());
		Check(average.find("the card's step ") != std::string::npos && average.find("the card's check view ") != std::string::npos && average.find("build-up step ") != std::string::npos,
			"it names the build-up's step and each of the six calls", 0);

		size_t const at = average.find("the card's step ");
		double const us = at == std::string::npos ? -1.0 : atof(average.c_str() + at + strlen("the card's step "));

		Check(us >= 500.0 && us < 20000.0, "and the card's step, a frame's millisecond of waiting, reads about a thousand microseconds", (int)us);
	}

	printf("%d checks, %d failed\n", checks, checksFailed);
	return checksFailed ? 1 : 0;
}
