// game_clock.h: the game's one clock. Written 2026-12-03 for the AvP port.
//
// WHY ONE CLOCK. The game read the machine's clock in some 220 places, through four of Windows' own calls (timeGetTime, GetTickCount,
// the performance counter, Sleep). Every one of them comes through here now, so a build for another system (a dedicated server on Linux)
// has one file to write, game_clock_windows.cpp's neighbour, and nothing else to find.
//
// TWO KINDS OF TIME.
// - REAL TIME, the machine's own clock, always: how long something took, when to give up waiting, how often to send, how long to sleep.
//   These must stay real even in a test run with fixed frames, or a stuck run would never give up and the network would be paced by the
//   frames. Each call keeps the meaning of the Windows call it replaces: the same unit, the same steps, the same wrap.
// - LOOKS TIME, what an animation that only shows reads (the shoulder lamp's flicker, the network marines' lamps): the real clock in a
//   player's game, and in a test run with -dev -renderfixedtime the frames x 16 ms, so two runs of the same test draw the same thing on
//   the same frame. Nothing the game plays by reads it.
//
// This file needs nothing from the rest of the game. game_clock.cpp holds the looks time, game_clock_windows.cpp the machine's clock.

#ifndef GAME_CLOCK_H
#define GAME_CLOCK_H

#include <stdint.h>

// ---- REAL TIME (game_clock_windows.cpp)

// Milliseconds, in steps of 1 ms while the fine timer is on (else the system's ~16 ms), wrapping after 49.7 days: timeGetTime
uint32_t GameClock_Milliseconds();

// Milliseconds, in the system's own steps (~16 ms), wrapping after 49.7 days: GetTickCount
uint32_t GameClock_TickMilliseconds();

// The same, never wrapping: GetTickCount64
uint64_t GameClock_TickMilliseconds64();

// The performance counter's count now, and its counts in a second, written where the pointer says (a LARGE_INTEGER's QuadPart):
// QueryPerformanceCounter, QueryPerformanceFrequency
void GameClock_Counter(int64_t *count);
void GameClock_CounterPerSecond(int64_t *countsPerSecond);

// This thread waits at least this long: Sleep
void GameClock_Sleep(uint32_t milliseconds);

// The fine timer, 1 ms steps, on for the game's run and off at its end: timeBeginPeriod(1), timeEndPeriod(1)
void GameClock_FineTimer(bool on);

// ---- LOOKS TIME (game_clock.cpp)

// The game's frame counter (GlobalFrameCounter), which winmain.cpp gives once at the start: looks time counts by it under
// -renderfixedtime, and the control looks at it. Without it (a test of something else that builds this file), looks time is the real
// clock and the control does nothing.
void GameClock_KnowTheFrames(const int *frameCounter);

// -dev -renderfixedtime (winmain.cpp): looks time follows the frames, 16 ms each
void GameClock_LooksFollowTheFrames(bool on);

// -dev -renderlookswrong=F (winmain.cpp), the looks clock's control: from frame F looks time is a second ahead, so a compare of two runs
// must find what reads it
void GameClock_LooksWrongFrom(int frame);

// Looks time, in seconds and in milliseconds
double GameClock_LooksSeconds();
uint32_t GameClock_LooksMilliseconds();

#endif
