// The test of a page that has to fit (3dc/avp/win95/frontend/menu_fit.h, MenuFit_Rows). Written 2026-12-15 for the AvP port.
//
// WHAT IT'S FOR: the menus lay a page's rows out in their own 640 x 480 space. Each row is its picture or its text and, above it, a gap (menus.h: MENU_ELEMENT_SPACING, 9), and the whole
// is centred on MENU_CENTREY (280). A page of eight lines of text is 240 high and ends at 400; the Single Player page has three pictures (the Alien logo, the dog tag, the Predator
// logo) and the words Custom maps, which the game measured on 2026-12-15 as rows of 76, 146, 72 and 30 (the gap 9 each, so the pictures are 67, 137 and 63 and the words 21): 324 high,
// from 118 to 442, past the bottom of the cave picture the menu sits in (430) and onto the help line (which starts at 420). It was decided, on 2026-12-15, to FIT THE PAGE: all four rows above
// the help line, with the pictures at their own size, by a smaller gap between the rows on that page and on no other.
//
// The function is the whole of that decision, with no game in it: a page that already fits is given back as it has always been laid out (the same gap, the same top: so every other page is
// pixel for pixel what it was), and a page that is too tall keeps its top and closes its gaps, as far as the bottom needs and never to less than nothing. This tries both, and the numbers a
// hostile or odd page could give.

#include "menu_fit.h"

#include <limits.h>
#include <stdio.h>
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

// The menus' own numbers (menus.h): the gap above each row, the middle of the page, and the line below which nothing of a page may be (the help line's area starts at 420)
static int const kGap = 9;
static int const kCentre = 280;
static int const kBottom = 420;

static void TestAPageThatFits()
{
	// the main menu: eight lines of text, 21 high each
	MenuFit const main = MenuFit_Rows(8 * 21, 8, kGap, kCentre, kBottom);
	Check(main.gap == kGap && main.top == 160, "the main menu (eight lines) is as it was: gap 9, top 160");
	Check(main.top + 8 * 21 + 8 * main.gap == 400, "and it ends at 400, above the help line");

	// a page that ends exactly at the bottom is as it was too
	MenuFit const exact = MenuFit_Rows(2 * 100, 2, kGap, 300, 418 + 0);
	Check(exact.top == 300 - (200 + 18) / 2, "a page's top is its centre less half its height");
	MenuFit const touching = MenuFit_Rows(200, 2, kGap, 300, 300 - (200 + 18) / 2 + 200 + 18);
	Check(touching.gap == kGap, "a page that ends exactly at the bottom keeps its gap");

	MenuFit const none = MenuFit_Rows(0, 0, kGap, kCentre, kBottom);
	Check(none.gap == kGap && none.top == kCentre, "a page with no rows is as it was (and nothing divides by none)");
}

static void TestTheSinglePlayerPage()
{
	// 76, 146, 72 and 30 with the gap 9 above each: the pictures 67, 137, 63 and the words 21
	int const content = 67 + 137 + 63 + 21;
	MenuFit const asItWas = MenuFit_Rows(content, 4, kGap, kCentre, 10000);
	Check(asItWas.gap == 9 && asItWas.top == 118 && asItWas.top + content + 4 * asItWas.gap == 442, "as it was laid out, from 118 to 442 (the numbers the game measured)");

	MenuFit const fit = MenuFit_Rows(content, 4, kGap, kCentre, kBottom);
	Check(fit.top == 118, "fitted, the page keeps its top, 118 (the title above it is where it was)");
	Check(fit.gap == 3, "and its gap is 3 (14 left over, in four gaps)");
	Check(fit.top + content + 4 * fit.gap == 418, "it ends at 418, above the help line (420)");
	Check(fit.top + content + 4 * fit.gap <= kBottom, "and no lower than the bottom it was given");
}

static void TestAPageTooTallToFit()
{
	// content alone past the bottom: the gaps close to nothing and the top stays; the page is then as tall as its pictures
	MenuFit const tall = MenuFit_Rows(400, 4, kGap, kCentre, kBottom);
	Check(tall.gap == 0, "a page whose pictures alone are too tall has no gap at all");
	Check(tall.top == kCentre - (400 + 4 * kGap) / 2, "and it keeps the top it had");

	// every height from 0 to 600 and every row count from 1 to 12: the gap is never more than the normal gap, never negative, and the page never ends lower than the bottom unless even
	// no gap puts it there
	bool gapInRange = true;
	bool endsAbove = true;

	for (int rows = 1; rows <= 12; rows++)
	{
		for (int content = 0; content <= 600; content++)
		{
			MenuFit const f = MenuFit_Rows(content, rows, kGap, kCentre, kBottom);

			gapInRange = gapInRange && f.gap >= 0 && f.gap <= kGap;

			int const end = f.top + content + rows * f.gap;

			if (f.gap > 0 && f.top + content + rows * kGap > kBottom)
			{
				endsAbove = endsAbove && end <= kBottom;
			}
		}
	}

	Check(gapInRange, "for every height from 0 to 600 and every row count from 1 to 12, the gap is between 0 and the normal gap");
	Check(endsAbove, "and a page that had to close its gaps and still has some ends at or above the bottom");
}

static void TestOddNumbers()
{
	// numbers no page makes, and a hostile one could: nothing overflows, nothing divides by zero, the gap stays in its range
	MenuFit const a = MenuFit_Rows(INT_MAX, 4, kGap, kCentre, kBottom);
	Check(a.gap == 0, "the largest height possible: no gap, no overflow");

	MenuFit const b = MenuFit_Rows(INT_MIN, 4, kGap, kCentre, kBottom);
	Check(b.gap >= 0 && b.gap <= kGap, "the smallest: a gap in its range");

	MenuFit const c = MenuFit_Rows(300, INT_MAX, kGap, kCentre, kBottom);
	// The page is centred, so with that many rows its top is far above anything an int holds: the function works it out in 64 bits and gives the top back held at the smallest int,
	// and the gap is in its range (it comes to about 4, not none: an earlier version of this check asked for none, a guess of ours that the function's own rule does not give)
	// (so where such a page ends is not asked here: the top it gives is no longer its real one; no page of the game comes near)
	Check(c.gap >= 0 && c.gap <= kGap && c.top == INT_MIN, "the most rows possible: a gap in its range, the top held at the smallest int, no overflow");

	MenuFit const d = MenuFit_Rows(300, -5, kGap, kCentre, kBottom);
	Check(d.gap == kGap && d.top == kCentre, "a negative number of rows is none");

	MenuFit const e = MenuFit_Rows(300, 4, INT_MAX, kCentre, kBottom);
	Check(e.gap >= 0 && e.gap <= INT_MAX, "the largest normal gap: a gap, no overflow");

	MenuFit const f = MenuFit_Rows(300, 4, -3, kCentre, kBottom);
	Check(f.gap >= 0, "a negative normal gap is taken as none");

	MenuFit const g = MenuFit_Rows(300, 4, kGap, INT_MIN, INT_MAX);
	Check(g.gap == kGap, "a centre and a bottom at the ends of an int: nothing overflows, and a page with room is as it was");
}

int main()
{
	TestAPageThatFits();
	TestTheSinglePlayerPage();
	TestAPageTooTallToFit();
	TestOddNumbers();

	printf("%d checks, %d failed\n", checksRun, checksFailed);

	if (checksFailed)
	{
		return 1;
	}

	puts("All checks passed");
	return 0;
}
