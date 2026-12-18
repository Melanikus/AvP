// The test of the lighting's holds: a light's brightness over its range, and every sum of light, are held where they're worked out,
// so they never wrap round. Written 2026-11-14 for the AvP port; brought over 2026-12-12.
//
// WHAT IT'S FOR. A light's brightness over its range was worked out with DIV_FIXED, which wraps round for a brightness of 32768 or more
// over a range of 1, and 5 community maps load 9 such lights (a range of 0 held to 1; measured 2026-12-12). Each light's share of a
// vertex's or a pixel's light was added to a plain int, and up to 600 lights can reach one object, the game's own as bright as 2^20.
// Now both are worked out in 64 bits and held (BrightnessOverRangeHeld and LightSumHeld, mathline.cpp, whose comment lists every
// place and the most each one uses, and why our reading is that no sum wraps round with today's lights: the hold makes sure).
//
// WHAT THIS TESTS. The two helpers themselves, on made-up numbers. Then, by reading the source, that every place where a brightness over
// its range is worked out, and every place a light's share is added up, goes through them, and none is left plain: the lighting needs the
// whole game to run, so that part is read, not run. Run it from the top of the repository, because that's where the source it reads is
// found from.
#include "3dc.h"
#include "inline.h"

#include <limits.h>
#include <stdio.h>
#include <fstream>
#include <sstream>
#include <string>

static int checksFailed = 0;

static void Check(bool passed, const char *what)
{
	printf("  %s  %s\n", passed ? "ok    " : "FAILED", what);

	if (!passed)
	{
		checksFailed++;
	}
}

// A source file, with its line ends written \n whatever the checkout made them
static std::string ReadSource(const char *name)
{
	std::ifstream file(name, std::ios::binary);
	std::stringstream text;
	text << file.rdbuf();

	std::string out;

	for (char c : text.str())
	{
		if (c != '\r')
		{
			out += c;
		}
	}

	return out;
}

static size_t Count(const std::string &text, const char *what)
{
	size_t found = 0;

	for (size_t at = text.find(what); at != std::string::npos; at = text.find(what, at + 1))
	{
		found++;
	}

	return found;
}

static void TestBrightnessOverRange()
{
	printf("A light's brightness over its range:\n");

	Check(BrightnessOverRangeHeld(65536, 10000) == DIV_FIXED(65536, 10000), "a brightness of 1 over 10 metres is what DIV_FIXED gives");
	Check(BrightnessOverRangeHeld(131072, 66) == DIV_FIXED(131072, 66),
		"the brightest a level's light can be, 2, over a range of 66, is what DIV_FIXED gives");
	Check(BrightnessOverRangeHeld(65536, 1) == INT_MAX && BrightnessOverRangeHeld(81922, 1) == INT_MAX,
		"65,536 and 81,922 over a range of 1, as 5 community maps load 9 lights, which DIV_FIXED wraps round, are held at 2^31 - 1");
	Check(BrightnessOverRangeHeld(65536, 100) == 65536 * 65536LL / 100, "a brightness of 1 over a range of 100 is exact");
	Check(BrightnessOverRangeHeld(32767, 1) == 32767 * 65536, "the brightest that fits over a range of 1, 32767, is exact");
	Check(BrightnessOverRangeHeld(32768, 1) == INT_MAX, "32768 over a range of 1, which DIV_FIXED wraps round, is held at 2^31 - 1");
	Check(BrightnessOverRangeHeld(1 << 20, 1) == INT_MAX, "the game's own brightest, 2^20, over a range of 1 is held at 2^31 - 1");
	Check(BrightnessOverRangeHeld(INT_MAX, 1) == INT_MAX, "the brightest a number holds over a range of 1 is held at 2^31 - 1");
	Check(BrightnessOverRangeHeld(-1, 100) == 0, "a brightness below 0 counts as 0: DIV_FIXED would shift it to the left");
	Check(BrightnessOverRangeHeld(INT_MIN, 1) == 0, "and so does the most negative brightness");
	Check(BrightnessOverRangeHeld(65536, 0) == 0, "a range of 0 gives 0: such a light reaches nothing");
	Check(BrightnessOverRangeHeld(65536, -5) == 0, "and so does a range below 0");

	// Held, what the lighting makes of it is still no more than the brightness, as it is when it isn't held
	bool noMore = true;

	for (int range = 1; range <= 64; range++)
	{
		int const brightness = 1 << 20;
		noMore = noMore && MUL_FIXED(range, BrightnessOverRangeHeld(brightness, range)) <= brightness;
	}

	Check(noMore, "held, MUL_FIXED(range - distance, it) is still no more than the brightness, for ranges of 1 to 64");
}

static void TestLightSum()
{
	printf("A sum of light:\n");

	Check(LightSumHeld(1000, 2000) == 3000, "a share added to a sum under the hold gives the plain sum");
	Check(LightSumHeld((1 << 20) - 1, 0) == (1 << 20) - 1, "the most any sum still uses, 2^20 - 1, is kept exactly, so no colour changes");
	Check(LightSumHeld((1 << 24) - 1, 2) == (1 << 24), "a sum that would pass 2^24 is held at 2^24");
	Check(LightSumHeld(INT_MAX, INT_MAX) == (1 << 24), "the largest share added to the largest sum is held, not wrapped round");
	Check(LightSumHeld(5, -10) == 0, "a share below 0 never takes a sum below 0");
	Check(LightSumHeld(0, INT_MIN) == 0, "nor does the most negative share");

	// 600 shares of 16 times the game's own brightest, 2^20 each, far more than today's lights give: plain, that wraps an int round on
	// the 128th
	int sum = 0;
	bool everBelowZero = false;

	for (int light = 0; light < 600; light++)
	{
		sum = LightSumHeld(sum, 16 << 20);
		everBelowZero = everBelowZero || sum < 0;
	}

	Check(sum == (1 << 24) && !everBelowZero, "600 shares of 16 times 2^20 each give 2^24, and never a sum below 0");
}

static void TestEveryPlaceUsesThem()
{
	printf("Where the lighting uses them, by reading:\n");

	std::string const kshape = ReadSource("avpx/renderer/shared/kshape.cpp");
	std::string const pixels = ReadSource("avpx/renderer/direct3d9/pixel_lights.cpp");
	std::string const view = ReadSource("avpx/renderer/shared/view.cpp");
	std::string const lighting = ReadSource("avpx/game/effects/lighting.cpp");

	Check(!kshape.empty() && !pixels.empty() && !view.empty() && !lighting.empty(), "the four files that light things are read");

	// Every share added up: 24 in the vertex lighting, a pixel's intensity, and 6 for the lights a see-through corner gets back from the
	// per-pixel lights (PixelLights_LightSeeThroughCorner, in kshape.cpp since 2026-12-15, before that in pixel_lights.cpp)
	Check(Count(kshape, "= LightSumHeld(") == 31, "kshape.cpp adds every light's share through LightSumHeld, 31 places");
	Check(Count(pixels, "= LightSumHeld(") == 0, "pixel_lights.cpp adds none itself: its 6 are kshape.cpp's now");

	char const * const plainSums[] = { " += idot;", " += r;", " += g;", " += b;", "intensity += " };

	for (char const * plain : plainSums)
	{
		Check(Count(kshape, plain) == 0 && Count(pixels, plain) == 0, (std::string("and none adds") + plain + " plain").c_str());
	}

	// Every brightness over its range
	Check(Count(view, "BrightnessOverRangeHeld(MUL_FIXED(lptr->LightBright,LightScale), lptr->LightRange)") == 1,
		"view.cpp works out each light's brightness over its range held");
	Check(Count(lighting, "BrightnessOverRangeHeld(MUL_FIXED(lightPtr->LightBright,LightScale), lightPtr->LightRange)") == 1,
		"lighting.cpp works out each light element's brightness over its range held");
	Check(Count(kshape, "BrightnessOverRangeHeld(MUL_FIXED(cap, LightScale), light->LightRange)") == 1,
		"kshape.cpp works out a flare's capped brightness over its range held");

	bool noneByDivFixed = true;

	for (std::string const * text : { &kshape, &pixels, &view, &lighting })
	{
		noneByDivFixed = noneByDivFixed && Count(*text, "BrightnessOverRange = DIV_FIXED") == 0;
	}

	Check(noneByDivFixed, "and none works it out with DIV_FIXED alone");
}

int main()
{
	setvbuf(stdout, NULL, _IONBF, 0);

	TestBrightnessOverRange();
	TestLightSum();
	TestEveryPlaceUsesThem();

	if (checksFailed)
	{
		printf("SOME CHECKS FAILED: %d\n", checksFailed);
		return 1;
	}

	puts("All checks passed");
	return 0;
}
