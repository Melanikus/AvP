// platform_time_win32.cpp: the Windows body of platform_time.h. Written 2026-12-15 for the AvP port (the platform interface, step 2: time).
// Each function makes the very same Windows call the game's call sites made before this file existed, with the same arguments.

#include "platform_time.h"
#include "os_header.h"

uint32_t Platform_TickCount()
{
	return GetTickCount();
}

uint64_t Platform_TickCount64()
{
	return GetTickCount64();
}

uint32_t Platform_Milliseconds()
{
	return timeGetTime();
}

int64_t Platform_Ticks()
{
	LARGE_INTEGER ticks;

	ticks.QuadPart = 0;
	QueryPerformanceCounter(&ticks);

	return ticks.QuadPart;
}

int64_t Platform_TicksPerSecond()
{
	LARGE_INTEGER perSecond;

	perSecond.QuadPart = 0;
	QueryPerformanceFrequency(&perSecond);

	return perSecond.QuadPart;
}

void Platform_Sleep(uint32_t milliseconds)
{
	Sleep(milliseconds);
}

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
