// platform_time.h: the game's clocks and its sleep. This is the one place the game asks the operating system what time it is.
// Written 2026-12-15 for the AvP port (the platform interface, step 2: time).
//
// WHY: the game read the time through six different Windows calls in about 35 files. Each call now goes through one of the functions
// below, so a second operating system needs only a second body for them (avpx/platform/linux/platform_time_posix.cpp). The Windows body
// (avpx/platform/windows/platform_time_win32.cpp) makes the very same Windows call the call site made before, with the same arguments, so nothing
// changes for a player. The two millisecond clocks stay two on purpose: they step differently (Platform_TickCount in steps of 10 to
// 16 milliseconds, Platform_Milliseconds in steps of 1), and each call site keeps the one it had.
//
// The game's rules never read a clock: they run on the frame time they are given. These functions feed that frame time, the menus, the
// log and the test harness, nothing else.

#ifndef PLATFORM_TIME_H
#define PLATFORM_TIME_H

#include <stdint.h>

// Milliseconds since the machine started, on the coarse clock, wrapping round at 2^32 (about 49 days). Windows: GetTickCount, which
// steps by 10 to 16 milliseconds. Subtract two readings as unsigned numbers and the wrap does no harm.
uint32_t Platform_TickCount();

// The same coarse clock, but never wrapping round: milliseconds since the machine started, in 64 bits. Windows: GetTickCount64. The sun's
// running day and the sky's drift read it (sun_light.cpp). (Added 2026-12-15 for the AvP port, when sun_light.cpp was first built on Linux.)
uint64_t Platform_TickCount64();

// Milliseconds on the fine clock, wrapping round at 2^32. Windows: timeGetTime, which steps by 1 millisecond once the game has asked
// for that at its start (timeBeginPeriod).
uint32_t Platform_Milliseconds();

// A counter that only goes up, and how many of its steps make one second. Windows: QueryPerformanceCounter and
// QueryPerformanceFrequency. A step is whatever the machine's counter makes it, so only ever divide a difference by Platform_TicksPerSecond.
int64_t Platform_Ticks();
// How many steps of the counter make one second
int64_t Platform_TicksPerSecond();

// Waits at least this many milliseconds. Windows: Sleep. 0 gives up the rest of the turn without waiting.
void Platform_Sleep(uint32_t milliseconds);

// The time of day on the wall, in the machine's own zone, as Windows' SYSTEMTIME holds it.
struct PlatformLocalTime
{
	int year;           // for example 2026
	int month;          // 1 to 12
	int day;            // 1 to 31
	int hour;           // 0 to 23
	int minute;         // 0 to 59
	int second;         // 0 to 59
	int milliseconds;   // 0 to 999
};

// Fills in the local time of day and date
void Platform_LocalTime(PlatformLocalTime *now);

#endif
