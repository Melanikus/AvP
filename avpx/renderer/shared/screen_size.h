// screen_size.h: the size of the screen the settings file asks for, held to what a screen can be. Written 2026-12-24 for the AvP port.
//
// WHY. [VideoMode] Width and Height come from the settings file, which anyone can edit, so they are outside input: 0, a minus number, or a
// number far past any screen. Every renderer reads them, and what they become is used at once: the screen's middle, its clipping box, its
// size as one number, and the width divided by the height. A height of 0 makes that division infinite, and a minus number read as a count
// becomes a huge one. So each renderer asks this one function, and none of them reads the two numbers on its own.
//
// WHAT IS HELD. A side from 320 to 16384 pixels, both ends taken: 320 is the smallest a test run asks for, 16384 the largest picture side
// the game can write or a card can hold. Anything else, on either side, gives the size used when the file has none, 800 x 600, and the
// caller says so in the log. The two sides are judged together, so the screen is never half the file's and half the default.
//
// Pure: no file, no screen. tests/screen_size_test.cpp tries both ends, 0, minus numbers, the largest numbers and one side wrong.
#ifndef SCREEN_SIZE_H
#define SCREEN_SIZE_H

// The smallest and largest side a screen from the settings may have, in pixels
static const int kScreenSideSmallest = 320;
static const int kScreenSideLargest = 16384;   // the largest, as said above

// The size used when the settings ask for none, or for one that cannot be a screen
static const int kScreenWidthByDefault = 800;
static const int kScreenHeightByDefault = 600;   // the height of that size

// Whether one side, in pixels, can be a screen's
inline bool ScreenSize_SideCanBe(int side)
{
	return side >= kScreenSideSmallest && side <= kScreenSideLargest;
}

// The screen size to use for the size the settings asked for: the asked size when both sides can be a screen's, else 800 x 600. Gives back
// true when the asked size was taken, false when the default was used instead (the caller logs that)
inline bool ScreenSize_FromSettings(int askedWidth, int askedHeight, int *width, int *height)
{
	bool const taken = ScreenSize_SideCanBe(askedWidth) && ScreenSize_SideCanBe(askedHeight);

	*width = taken ? askedWidth : kScreenWidthByDefault;
	*height = taken ? askedHeight : kScreenHeightByDefault;

	return taken;
}

#endif
