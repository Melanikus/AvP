// The test of the time text a menu shows for a profile and a saved game (3dc/avp/win95/frontend/profile_checks.h, ProfileChecks_FormatTimeFields). Written 2026-12-15 for the AvP port.
//
// WHAT IT'S FOR: the profile list, the profile page and the save slots show when a profile was last used or a game saved, as text. The time comes straight from a file in the player's own
// folder, so any number in it can be anything. On Windows the system writes the text (GetDateFormat, GetTimeFormat: tests/profile_test.cpp tries that). On Linux the menu once drew a box
// nothing had written into (an uninitialised stack buffer: garbage on the screen, and a read of memory that was never the menu's). This is the function that writes it everywhere that has
// no Windows: it ALWAYS leaves a string that ends inside the box, and writes nothing that was not a real time and date. A field that can't be (a 13th month, a 24th hour, a 30th of
// February, a year Windows' own time cannot hold) leaves the whole text empty.
//
// It is the same function on Windows and Linux, so this runs on both.

#include "profile_checks.h"

#include <stdio.h>
#include <string.h>
#include <string>

static int checksRun = 0;
static int checksFailed = 0;

static void Check(bool passed, const std::string &what)
{
	checksRun++;
	printf("  %s  %s\n", passed ? "ok    " : "FAILED", what.c_str());

	if (!passed)
	{
		checksFailed++;
	}
}

// A box with a guard of 'x' on each side: the text has to stay inside it, and end inside it
struct Box
{
	char before[16];
	char box[100];
	char after[16];
};

static void Start(Box &b)
{
	memset(&b, 'x', sizeof(b));
}

static bool Untouched(const char *at, size_t length)
{
	for (size_t i = 0; i < length; i++)
	{
		if (at[i] != 'x')
		{
			return false;
		}
	}

	return true;
}

static bool StayedInside(const Box &b, size_t size)
{
	// the guards are as they were, the bytes of the box past the size given are as they were, and the text ends before the size is out
	bool ends = false;

	for (size_t i = 0; i < size; i++)
	{
		ends = ends || b.box[i] == 0;
	}

	return Untouched(b.before, sizeof(b.before)) && Untouched(b.after, sizeof(b.after)) && Untouched(b.box + size, sizeof(b.box) - size) && ends;
}

static SYSTEMTIME Good()
{
	SYSTEMTIME good;

	memset(&good, 0, sizeof(good));
	good.wYear = 2026;
	good.wMonth = 11;
	good.wDay = 6;
	good.wDayOfWeek = 5;
	good.wHour = 12;
	good.wMinute = 34;
	good.wSecond = 56;
	return good;
}

static std::string Said(const SYSTEMTIME &when, size_t size = 100)
{
	Box b;

	Start(b);
	ProfileChecks_FormatTimeFields(when, b.box, size);

	if (!StayedInside(b, size))
	{
		return "<<the text left its box or did not end in it>>";
	}

	return std::string(b.box);
}

static void TestARealTime()
{
	SYSTEMTIME const good = Good();

	Check(Said(good) == "12:34:56  06/11/2026", "a real time is the time, two spaces and the date, day first: " + Said(good));

	SYSTEMTIME midnight = good;
	midnight.wHour = 0;
	midnight.wMinute = 0;
	midnight.wSecond = 0;
	Check(Said(midnight) == "00:00:00  06/11/2026", "midnight is 00:00:00: " + Said(midnight));

	SYSTEMTIME lastSecond = good;
	lastSecond.wHour = 23;
	lastSecond.wMinute = 59;
	lastSecond.wSecond = 59;
	Check(Said(lastSecond) == "23:59:59  06/11/2026", "and the last second of a day is 23:59:59");

	SYSTEMTIME leapDay = good;
	leapDay.wYear = 2024;
	leapDay.wMonth = 2;
	leapDay.wDay = 29;
	Check(Said(leapDay) == "12:34:56  29/02/2024", "the 29th of February of a leap year is a day: " + Said(leapDay));

	SYSTEMTIME leapCentury = good;
	leapCentury.wYear = 2000;
	leapCentury.wMonth = 2;
	leapCentury.wDay = 29;
	Check(Said(leapCentury) == "12:34:56  29/02/2000", "so is the 29th of February 2000 (a century divisible by 400)");

	SYSTEMTIME firstYear = good;
	firstYear.wYear = 1601;
	firstYear.wMonth = 1;
	firstYear.wDay = 1;
	Check(Said(firstYear) == "12:34:56  01/01/1601", "the first year Windows' time holds is one: " + Said(firstYear));

	SYSTEMTIME lastYear = good;
	lastYear.wYear = 30827;
	lastYear.wMonth = 12;
	lastYear.wDay = 31;
	Check(Said(lastYear) == "12:34:56  31/12/30827", "so is the last, 30827: " + Said(lastYear));
}

static void TestWhatAFileCanHold()
{
	SYSTEMTIME const good = Good();

	SYSTEMTIME t;

	t = good; t.wMonth = 0;    Check(Said(t).empty(), "month 0 leaves the text empty");
	t = good; t.wMonth = 13;   Check(Said(t).empty(), "month 13 leaves the text empty");
	t = good; t.wMonth = 65535; Check(Said(t).empty(), "month 65535 leaves the text empty");
	t = good; t.wDay = 0;      Check(Said(t).empty(), "day 0 leaves the text empty");
	t = good; t.wDay = 32;     Check(Said(t).empty(), "day 32 leaves the text empty");
	t = good; t.wMonth = 4; t.wDay = 31; Check(Said(t).empty(), "the 31st of April (a 30-day month) leaves the text empty");
	t = good; t.wMonth = 2; t.wDay = 30; Check(Said(t).empty(), "the 30th of February leaves the text empty");
	t = good; t.wMonth = 2; t.wDay = 29; t.wYear = 2026; Check(Said(t).empty(), "the 29th of February of a year that is not a leap year leaves the text empty");
	t = good; t.wMonth = 2; t.wDay = 29; t.wYear = 1900; Check(Said(t).empty(), "and of 1900 (a century not divisible by 400)");
	t = good; t.wYear = 0;     Check(Said(t).empty(), "year 0 leaves the text empty");
	t = good; t.wYear = 1600;  Check(Said(t).empty(), "year 1600 (before Windows' time starts) leaves the text empty");
	t = good; t.wYear = 30828; Check(Said(t).empty(), "year 30828 (after Windows' time ends) leaves the text empty");
	t = good; t.wYear = 65535; Check(Said(t).empty(), "year 65535 leaves the text empty");
	t = good; t.wHour = 24;    Check(Said(t).empty(), "hour 24 leaves the text empty");
	t = good; t.wHour = 99;    Check(Said(t).empty(), "hour 99 leaves the text empty");
	t = good; t.wHour = 65535; Check(Said(t).empty(), "hour 65535 leaves the text empty");
	t = good; t.wMinute = 60;  Check(Said(t).empty(), "minute 60 leaves the text empty");
	t = good; t.wSecond = 60;  Check(Said(t).empty(), "second 60 leaves the text empty");

	SYSTEMTIME nonsense;

	memset(&nonsense, 0xFF, sizeof(nonsense));
	Check(Said(nonsense).empty(), "every number at its largest leaves the text empty");

	memset(&nonsense, 0, sizeof(nonsense));
	Check(Said(nonsense).empty(), "and every number at nothing (a file that has no time at all) too");
}

static void TestTheBox()
{
	SYSTEMTIME const good = Good();
	std::string const whole = "12:34:56  06/11/2026";

	// every size of box from none to the whole: the text is cut to what fits, ends inside, and touches nothing past the size
	Box b;

	Start(b);
	ProfileChecks_FormatTimeFields(good, b.box, 0);
	Check(Untouched(b.before, sizeof(b.before)) && Untouched(b.box, sizeof(b.box)) && Untouched(b.after, sizeof(b.after)), "a box of no size is not written into at all");

	bool allEnd = true;
	bool allCut = true;

	for (size_t size = 1; size <= whole.size() + 8; size++)
	{
		Start(b);
		ProfileChecks_FormatTimeFields(good, b.box, size);
		allEnd = allEnd && StayedInside(b, size);
		allCut = allCut && std::string(b.box) == whole.substr(0, size > whole.size() ? whole.size() : size - 1);
	}

	Check(allEnd, "for every size from 1 to the whole and past it, the text ends inside the box and nothing past the size is touched");
	Check(allCut, "and each is the start of the whole text, cut to leave room for the end");

	Start(b);
	b.box[0] = 'Q';
	ProfileChecks_FormatTimeFields(Good(), b.box, 1);
	Check(b.box[0] == 0, "a box of one holds only the end: whatever was in it is gone");

	// whatever was in the box before is never shown
	Start(b);
	SYSTEMTIME bad = good;
	bad.wMonth = 13;
	ProfileChecks_FormatTimeFields(bad, b.box, sizeof(b.box));
	Check(b.box[0] == 0 && StayedInside(b, sizeof(b.box)), "a time that can't be writes the end at once: what the box held before is not shown (the old menu drew exactly that)");
}

int main()
{
	TestARealTime();
	TestWhatAFileCanHold();
	TestTheBox();

	printf("%d checks, %d failed\n", checksRun, checksFailed);

	if (checksFailed)
	{
		return 1;
	}

	puts("All checks passed");
	return 0;
}
