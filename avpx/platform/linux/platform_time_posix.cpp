// platform_time_posix.cpp: the POSIX body of platform_time.h (Linux and the other systems that have clock_gettime). Written 2026-12-15 for
// the AvP port (the platform interface, step 2: time). It is built by the Linux build only; the Windows build never sees this folder.

#include "platform_time.h"

#include <errno.h>
#include <time.h>

// What the clocks share: the one that reads a clock in whole milliseconds
namespace
{
	// The clock named, in whole milliseconds, wrapped round at 2^32 as the two Windows clocks wrap. 0 if the system can't say.
	uint32_t MillisecondsOn(clockid_t clock)
	{
		struct timespec now;

		if (clock_gettime(clock, &now) != 0)
		{
			return 0;
		}

		return (uint32_t)((uint64_t)now.tv_sec * 1000u + (uint64_t)now.tv_nsec / 1000000u);
	}
}

// Milliseconds from the coarse clock where the system has one (as GetTickCount is coarse), wrapped round at 2^32; 0 if the system cannot say
uint32_t Platform_TickCount()
{
	// the coarse clock where the system has one (Linux), as GetTickCount is coarse; else the fine one
#ifdef CLOCK_MONOTONIC_COARSE
	return MillisecondsOn(CLOCK_MONOTONIC_COARSE);
#else
	return MillisecondsOn(CLOCK_MONOTONIC);
#endif
}

// The same clock, not wrapped round: 64 bits; 0 if the system cannot say
uint64_t Platform_TickCount64()
{
	// the same clock as Platform_TickCount, whole: GetTickCount64 never wraps round. 0 if the system can't say
#ifdef CLOCK_MONOTONIC_COARSE
	clockid_t const clock = CLOCK_MONOTONIC_COARSE;
#else
	clockid_t const clock = CLOCK_MONOTONIC;
#endif
	struct timespec now;

	if (clock_gettime(clock, &now) != 0)
	{
		return 0;
	}

	return (uint64_t)now.tv_sec * 1000u + (uint64_t)now.tv_nsec / 1000000u;
}

// Milliseconds from the fine monotonic clock, wrapped round at 2^32
uint32_t Platform_Milliseconds()
{
	return MillisecondsOn(CLOCK_MONOTONIC);
}

// The monotonic clock in nanoseconds; 0 if the system cannot say
int64_t Platform_Ticks()
{
	struct timespec now;

	if (clock_gettime(CLOCK_MONOTONIC, &now) != 0)
	{
		return 0;
	}

	return (int64_t)now.tv_sec * 1000000000 + (int64_t)now.tv_nsec;
}

// How many ticks make a second: a billion, as Platform_Ticks counts nanoseconds
int64_t Platform_TicksPerSecond()
{
	// Platform_Ticks counts nanoseconds
	return 1000000000;
}

// Waits at least this many milliseconds; 0 gives up the rest of the turn
void Platform_Sleep(uint32_t milliseconds)
{
	struct timespec left;

	left.tv_sec = (time_t)(milliseconds / 1000u);
	left.tv_nsec = (long)(milliseconds % 1000u) * 1000000L;

	// a signal can cut a sleep short: go on with what is left until it is all gone
	while (nanosleep(&left, &left) != 0 && errno == EINTR)
	{
	}
}

// Fills in the local date and time, to the millisecond
void Platform_LocalTime(PlatformLocalTime *now)
{
	struct timespec real;
	struct tm local;

	now->year = 0;
	now->month = 0;
	now->day = 0;
	now->hour = 0;
	now->minute = 0;
	now->second = 0;
	now->milliseconds = 0;

	if (clock_gettime(CLOCK_REALTIME, &real) != 0)
	{
		return;
	}

	time_t const seconds = real.tv_sec;

	if (localtime_r(&seconds, &local) == NULL)
	{
		return;
	}

	now->year = local.tm_year + 1900;
	now->month = local.tm_mon + 1;
	now->day = local.tm_mday;
	now->hour = local.tm_hour;
	now->minute = local.tm_min;
	now->second = local.tm_sec;
	now->milliseconds = (int)(real.tv_nsec / 1000000L);
}
