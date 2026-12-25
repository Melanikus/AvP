// platform_time_win32.cpp: the Windows body of platform_time.h. Written 2026-12-15 for the AvP port (the platform interface, step 2: time).
// Each function makes the very same Windows call the game's call sites made before this file existed, with the same arguments.

#include "platform_time.h"
#include "os_header.h"

// Milliseconds since the machine started, 32 bits, which wrap round (GetTickCount)
uint32_t Platform_TickCount()
{
	return GetTickCount();
}

// Milliseconds since the machine started, 64 bits (GetTickCount64)
uint64_t Platform_TickCount64()
{
	return GetTickCount64();
}

// Milliseconds from the multimedia clock (timeGetTime)
uint32_t Platform_Milliseconds()
{
	return timeGetTime();
}

// The high-resolution counter's count now (QueryPerformanceCounter); 0 if Windows will not say
int64_t Platform_Ticks()
{
	LARGE_INTEGER ticks;

	ticks.QuadPart = 0;
	QueryPerformanceCounter(&ticks);

	return ticks.QuadPart;
}

// How many counts of that counter make a second (QueryPerformanceFrequency); 0 if Windows will not say
int64_t Platform_TicksPerSecond()
{
	LARGE_INTEGER perSecond;

	perSecond.QuadPart = 0;
	QueryPerformanceFrequency(&perSecond);

	return perSecond.QuadPart;
}

// Gives up the processor for this many milliseconds
void Platform_Sleep(uint32_t milliseconds)
{
	Sleep(milliseconds);
}

// Fills in the local date and time, to the millisecond
void Platform_LocalTime(PlatformLocalTime *now)
{
	SYSTEMTIME local;

	GetLocalTime(&local);

	now->year = local.wYear;
	now->month = local.wMonth;
	now->day = local.wDay;
	now->hour = local.wHour;
	now->minute = local.wMinute;
	now->second = local.wSecond;
	now->milliseconds = local.wMilliseconds;
}
