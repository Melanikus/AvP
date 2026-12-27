// What a player's profile file is allowed to say. Written 2026-11-04 for the AvP port.
//
// A profile is a file in the player's own folder, read straight into memory, so any number in it can be anything. Most of them can't do harm, because whatever they do goes
// through a check already. These can. It's on its own here, away from the game, so that a test can check it.

#ifndef PROFILE_CHECKS_H
#define PROFILE_CHECKS_H

#include <stdint.h>
#include <stdio.h>

#include "os_header.h"   // SYSTEMTIME and DWORD: the names of ProfileChecks_MakeTimeText (on Windows the same lean windows.h as before)

// What the file holds for each level is the hardest difficulty it's been finished on: none, easy, medium or hard
const unsigned char kProfileHardest = 3;

// Makes every level's difficulty one of those. levels is three species with sixteen levels each.
inline void ProfileChecks_LimitLevels(char levels[3][16])
{
	for (int species = 0; species < 3; species++)
	{
		for (int level = 0; level < 16; level++)
		{
			if ((unsigned char)levels[species][level] > kProfileHardest)
			{
				levels[species][level] = (char)kProfileHardest;
			}
		}
	}
}

// How many difficulties the menu can offer for a level, from what the level before it was finished on. This becomes the number of rows in a list of them, and the
// highlighted row is the last, so it's kept to at least one row and no more than the list holds.
inline int ProfileChecks_DifficultiesAllowed(char finishedOn)
{
	unsigned char const value = (unsigned char)finishedOn;

	return (value < 1) ? 1 : (value > kProfileHardest) ? kProfileHardest : value;
}

// Whether a year has a 29th of February (the calendar Windows' own time counts in, which is the one we use back to its first year, 1601)
inline bool ProfileChecks_IsLeapYear(int year)
{
	return (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
}

// When a profile was last used or a game saved, as text for a menu, written the same way on every system: "HH:MM:SS  DD/MM/YYYY" (the time, two spaces, the date, day first). It is what
// writes the text where there is no Windows to (below), and what a test tries with every number a file can hold (tests/profile_time_text_test.cpp), on Windows too.
// WHAT COMES IN IS NOT TRUSTED: the time comes straight from a file in the player's own folder. A number that can't be (a 13th month, a 24th hour, the 30th of February, a year Windows' time can't
// hold: under 1601 or over 30827) leaves the WHOLE text empty. And the text ALWAYS ends inside the box: the first thing done is to write the end, so that a box that nothing else was written into
// is never drawn as it was (the Linux menu once did that: whatever was on the stack, on the screen). A box of no size is not written into at all, and one too small has the text cut to fit.
inline void ProfileChecks_FormatTimeFields(const SYSTEMTIME &when, char *text, size_t size)
{
	if (size == 0)
	{
		return;
	}

	text[0] = 0;

	int const year = when.wYear;
	int const month = when.wMonth;
	int const day = when.wDay;
	int const hour = when.wHour;
	int const minute = when.wMinute;
	int const second = when.wSecond;

	if (year < 1601 || year > 30827 || month < 1 || month > 12 || day < 1 || hour > 23 || minute > 59 || second > 59)
	{
		return;
	}

	static const int daysInMonth[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
	int const mostDays = daysInMonth[month - 1] + ((month == 2 && ProfileChecks_IsLeapYear(year)) ? 1 : 0);

	if (day > mostDays)
	{
		return;
	}

	snprintf(text, size, "%02d:%02d:%02d  %02d/%02d/%04d", hour, minute, second, day, month, year);
	text[size - 1] = 0;
}

#ifdef _WIN32
// When a profile was last used or a game saved, as text for a menu. The time comes straight from a file, and the player's own settings decide how long each part is, up to 180 characters. So:
// - Windows refuses a time that can't be, such as a 13th month, and then that part is left empty. Without that, the box would hold whatever was in it, and adding to it could run on down the stack.
// - Windows also refuses one too long for its space, for the same outcome. It's told 80 for the date because the game always has, and 99 for the time, so there's room for the end of the text.
// - The two together are cut to fit the box the text goes in, however long they are.
// The game gives no formats, which means the player's own. A test gives its own, so that it can make the parts long for real.
inline void ProfileChecks_MakeTimeText(const SYSTEMTIME &when, DWORD dateKind, const char *dateFormat, const char *timeFormat, char *text, size_t size)
{
	if (size == 0)
	{
		return;
	}

	char date[100] = { 0 };
	char time[100] = { 0 };

	// Windows doesn't take a kind of date and a format as well
	if (!GetDateFormatA(GetThreadLocale(), dateFormat ? 0 : dateKind, &when, dateFormat, date, 80))
	{
		date[0] = 0;
	}

	if (!GetTimeFormatA(GetThreadLocale(), 0, &when, timeFormat, time, 99))
	{
		time[0] = 0;
	}

	_snprintf(text, size - 1, "%s  %s", time, date);
	text[size - 1] = 0;
}
#else
// There is no GetDateFormat or GetTimeFormat here, so the text is written the one way, ProfileChecks_FormatTimeFields: the kind of date and the two formats the menu gives are
// Windows' and mean nothing here. (The kinds' names are Windows' own values, so that the menu's own lines are the same on every system.)
#ifndef DATE_SHORTDATE
#define DATE_SHORTDATE 0x00000001
#define DATE_LONGDATE  0x00000002
#endif

// The time text where there is no Windows: written the one way, ProfileChecks_FormatTimeFields; the kind of date and the two formats are not used.
inline void ProfileChecks_MakeTimeText(const SYSTEMTIME &when, DWORD, const char *, const char *, char *text, size_t size)
{
	ProfileChecks_FormatTimeFields(when, text, size);
}
#endif

// The cheat-mode menu's sliders step round their choices until they land on one that's allowed. A profile says what's allowed, so a crafted one can allow none at all: a cheat mode turned on
// with no level completed, say. Stepping round for ever would hang the menu. So this goes once round, which brings the slider back to where this search started if nothing was allowed. A key
// press moves the slider one before it asks, so with nothing allowed the slider walks along a step a press. It's the Start button that refuses to go: CheatMode_SelectionIsAllowed. "allowed"
// can look at the slider's own number as well as what it's given, because the number is kept up to date on the way round.
template <class Allowed>
inline void ProfileChecks_StepToAllowed(int *value, int howMany, int searchForward, Allowed allowed)
{
	for (int tried = 0; tried < howMany; tried++)
	{
		if (allowed(*value))
		{
			return;
		}

		if (searchForward)
		{
			(*value)++;

			if (*value >= howMany)
			{
				*value = 0;
			}
		}
		else
		{
			if (*value == 0)
			{
				*value = howMany;
			}

			(*value)--;
		}
	}
}

#endif
