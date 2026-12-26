// menu_fit.h: how a page of rows fits above the help line. Written 2026-12-15 for the AvP port.
//
// The menus lay a page's rows out in their own 640 x 480 space (menus.h): each row is its picture or its text and, above it, a gap (MENU_ELEMENT_SPACING, 9), and the whole page is centred
// on MENU_CENTREY (280). Most pages fit with room to spare. The Single Player page does not: three pictures (the Alien logo, the dog tag, the Predator logo) and the words Custom maps
// are rows of 76, 146, 72 and 30 (measured 2026-12-15), 324 high, from 118 to 442: past the bottom of the cave picture (430) and onto the help line (its area starts at 420).
// The page is to FIT (decided 2026-12-15): all four rows above the help line, the pictures at their own size, by a smaller gap between the rows on that page only.
//
// MenuFit_Rows is the whole of that decision: a page that already fits is given back as it has always been laid out (the same gap and the same top, so a page that is not changed is pixel
// for pixel what it was), and a page that is too tall keeps its top and closes its gaps, as far as its bottom needs and never to less than nothing. It knows nothing of the game, so a test
// can try it (tests/menu_fit_test.cpp). The numbers are the page's own, and are held anyway: they are worked in 64 bits and nothing is divided by none.

#ifndef MENU_FIT_H
#define MENU_FIT_H

#include <limits.h>

// The fitted page's layout: the gap above each row and where the first row starts.
struct MenuFit
{
	int gap;   // the gap above each row
	int top;   // where the first row starts
};

// A 64-bit number held to what an int can hold.
inline int MenuFit_ClampedToInt(long long value)
{
	return value > INT_MAX ? INT_MAX : (value < INT_MIN ? INT_MIN : (int)value);
}

// contentHeight: the rows' own heights added up, with no gap. rowCount: how many rows. normalGap: the gap a page has unless it has to fit. centreY: the middle a page is centred on.
// areaBottom: the line no row of the page may end past (the help line's top).
inline MenuFit MenuFit_Rows(int contentHeight, int rowCount, int normalGap, int centreY, int areaBottom)
{
	long long const normal = normalGap < 0 ? 0 : normalGap;
	MenuFit fit;

	fit.gap = (int)normal;
	fit.top = centreY;

	if (rowCount <= 0)
	{
		return fit;
	}

	// the page as it has always been laid out
	long long const content = contentHeight;
	long long const normalHeight = content + (long long)rowCount * normal;
	long long const top = (long long)centreY - normalHeight / 2;

	fit.top = MenuFit_ClampedToInt(top);

	if (top + normalHeight <= (long long)areaBottom)
	{
		return fit;
	}

	// too tall: the top stays, and each gap takes its share of what is left under the content, never more than the normal gap, never less than nothing
	long long const room = (long long)areaBottom - top - content;
	long long gap = room > 0 ? room / rowCount : 0;

	if (gap > normal)
	{
		gap = normal;
	}

	fit.gap = (int)gap;
	return fit;
}

#endif
