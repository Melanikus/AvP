// game_clock_windows.cpp: the real time of the game's one clock, from Windows' own calls (game_clock.h). A build for another system
// writes this file again with that system's clock, and nothing else. Written 2026-12-03 for the AvP port.

#include "game_clock.h"

#include <windows.h>
#include <mmsystem.h>

#pragma comment(lib, "winmm.lib")   // timeGetTime and the fine timer; the game links winmm already

uint32_t GameClock_Milliseconds()
{
	return (uint32_t)::timeGetTime();
}

uint32_t GameClock_TickMilliseconds()
{
	return (uint32_t)::GetTickCount();
}

uint64_t GameClock_TickMilliseconds64()
{
	return (uint64_t)::GetTickCount64();
}

void GameClock_Counter(int64_t *count)
{
	LARGE_INTEGER now;
	::QueryPerformanceCounter(&now);
	*count = now.QuadPart;
}

void GameClock_CounterPerSecond(int64_t *countsPerSecond)
{
	LARGE_INTEGER perSecond;
	::QueryPerformanceFrequency(&perSecond);
	*countsPerSecond = perSecond.QuadPart;
}

void GameClock_Sleep(uint32_t milliseconds)
{
	::Sleep(milliseconds);
}

void GameClock_FineTimer(bool on)
{
	if (on)
	{
		::timeBeginPeriod(1);
	}
	else
	{
		::timeEndPeriod(1);
	}
}
