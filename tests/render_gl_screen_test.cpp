// The test of avpx/renderer/opengl/render_gl_screen.h: the list of sizes the player can choose, the places on it, and the fill colour. Written 2026-12-15 for the AvP port (the OpenGL build).
//
// WHAT IT'S FOR. The video menu of the OpenGL build chooses from a list that is made, not read from a card: the usual sizes that fit the desktop, plus the window's own and
// the desktop's. The desktop's size comes from the X server and the window's from the settings file, so both are numbers from outside. A list that holds a size no window can
// be, a size twice, a size too big for the desktop, or is not in order, makes a menu that goes wrong; and a place that runs off the end of the list reads past it. So each is
// tried here with the numbers a program should never be given (0, negative, the largest int), and the places with a list of no sizes, of one, and of many.
// The calls that need OpenGL itself (the fill, the screenshot) are tried by tests/linux/gl_screen_probe.cpp on a real window.
#include "render_gl_screen.h"

#include <stdio.h>

static int checksRun = 0;
static int checksFailed = 0;

static void Check(bool passed, const char *what)
{
	checksRun++;
	printf("  %s  %s\n", passed ? "ok    " : "FAILED", what);

	if (!passed)
	{
		checksFailed++;
	}
}

static bool InOrder(const RenderGLMode *modes, int count)
{
	for (int i = 1; i < count; i++)
	{
		int64_t const before = (int64_t)modes[i - 1].width * modes[i - 1].height;
		int64_t const now = (int64_t)modes[i].width * modes[i].height;

		if (before > now || (before == now && modes[i - 1].width >= modes[i].width))
		{
			return false;
		}
	}

	return true;
}

static bool NoneTwice(const RenderGLMode *modes, int count)
{
	for (int i = 0; i < count; i++)
	{
		for (int j = i + 1; j < count; j++)
		{
			if (modes[i].width == modes[j].width && modes[i].height == modes[j].height)
			{
				return false;
			}
		}
	}

	return true;
}

static bool AllInRange(const RenderGLMode *modes, int count)
{
	for (int i = 0; i < count; i++)
	{
		if (modes[i].width < 64 || modes[i].height < 64 || modes[i].width > 16384 || modes[i].height > 16384)
		{
			return false;
		}
	}

	return true;
}

static void TestList()
{
	printf("the list of sizes\n");

	RenderGLMode modes[kRenderGLMostModes];

	// a 1920 x 1080 desktop, a window of 1280 x 720 (one of the usual sizes)
	int count = RenderGLScreen_BuildModes(1920, 1080, 1280, 720, modes, kRenderGLMostModes);

	Check(count > 0 && InOrder(modes, count) && NoneTwice(modes, count) && AllInRange(modes, count), "a list is made, from the smallest picture to the largest, with no size twice");
	Check(modes[0].width == 640 && modes[0].height == 480, "the smallest is 640 x 480");
	Check(modes[count - 1].width == 1920 && modes[count - 1].height == 1080, "the largest is the desktop's own, 1920 x 1080");
	Check(RenderGLScreen_FindMode(modes, count, 1280, 720) >= 0 && RenderGLScreen_FindMode(modes, count, 1024, 768) >= 0 && RenderGLScreen_FindMode(modes, count, 800, 600) >= 0, "1280 x 720, 1024 x 768 and 800 x 600 are on it");
	Check(RenderGLScreen_FindMode(modes, count, 2560, 1440) < 0 && RenderGLScreen_FindMode(modes, count, 3840, 2160) < 0 && RenderGLScreen_FindMode(modes, count, 1920, 1200) < 0, "sizes bigger than the desktop are not (2560 x 1440, 3840 x 2160, 1920 x 1200 wide)");
	Check(RenderGLScreen_FindMode(modes, count, 1600, 1200) < 0, "a size that is narrower than the desktop but taller (1600 x 1200 on 1920 x 1080) is not either");

	// the window's own size, one that is not usual, is added in its place
	count = RenderGLScreen_BuildModes(1920, 1080, 1000, 700, modes, kRenderGLMostModes);
	int const own = RenderGLScreen_FindMode(modes, count, 1000, 700);

	Check(own >= 0 && InOrder(modes, count) && NoneTwice(modes, count), "a window of 1000 x 700 is on the list, in its place");
	Check(own > 0 && modes[own - 1].width * modes[own - 1].height <= 1000 * 700 && modes[own + 1].width * modes[own + 1].height >= 1000 * 700, "between a smaller picture and a larger one");

	// the window larger than the desktop (a window can be): it is still there, since it is the size the game has
	count = RenderGLScreen_BuildModes(1280, 720, 1920, 1080, modes, kRenderGLMostModes);
	Check(RenderGLScreen_FindMode(modes, count, 1920, 1080) >= 0 && RenderGLScreen_FindMode(modes, count, 1280, 720) >= 0, "a window bigger than the desktop is on the list, with the desktop's own size");

	// a desktop that is not known: nothing is left out for being too big
	count = RenderGLScreen_BuildModes(0, 0, 800, 600, modes, kRenderGLMostModes);
	Check(RenderGLScreen_FindMode(modes, count, 3840, 2160) >= 0 && RenderGLScreen_FindMode(modes, count, 640, 480) >= 0 && count == 20, "no desktop (0 x 0): all 20 usual sizes are on it, and the window's own 800 x 600 is one of them");

	// no window and no desktop
	count = RenderGLScreen_BuildModes(0, 0, 0, 0, modes, kRenderGLMostModes);
	Check(count == 20 && InOrder(modes, count) && NoneTwice(modes, count), "no window and no desktop: the usual sizes alone");

	// a desktop small enough to leave only the small sizes
	count = RenderGLScreen_BuildModes(800, 600, 800, 600, modes, kRenderGLMostModes);
	Check(count == 2 && modes[0].width == 640 && modes[1].width == 800, "a desktop of 800 x 600: 640 x 480 and 800 x 600 and nothing else");

	// smaller than the smallest usual size: only the window's own and the desktop's, if each is a size a window can be
	count = RenderGLScreen_BuildModes(500, 400, 500, 400, modes, kRenderGLMostModes);
	Check(count == 1 && modes[0].width == 500 && modes[0].height == 400, "a desktop of 500 x 400 is itself the only size (no usual size fits it)");
}

static void TestHostile()
{
	printf("numbers that come from outside\n");

	RenderGLMode modes[kRenderGLMostModes];

	static const int bad[] = { 0, -1, 63, 16385, 100000, 2147483647, -2147483647 - 1 };

	for (size_t i = 0; i < sizeof(bad) / sizeof(bad[0]); i++)
	{
		int const count = RenderGLScreen_BuildModes(bad[i], bad[i], bad[i], bad[i], modes, kRenderGLMostModes);
		char what[160];

		snprintf(what, sizeof(what), "a desktop and a window of %d x %d: a list of sizes a window can be, in order, none twice", bad[i], bad[i]);
		Check(count >= 0 && count <= kRenderGLMostModes && AllInRange(modes, count) && InOrder(modes, count) && NoneTwice(modes, count), what);
	}

	int count = RenderGLScreen_BuildModes(1920, 1080, -5, 99999, modes, kRenderGLMostModes);
	Check(RenderGLScreen_FindMode(modes, count, -5, 99999) < 0 && AllInRange(modes, count), "a window size that is not a size is not put on the list");
	count = RenderGLScreen_BuildModes(16384, 16384, 16384, 16384, modes, kRenderGLMostModes);
	Check(RenderGLScreen_FindMode(modes, count, 16384, 16384) >= 0 && AllInRange(modes, count), "16384 x 16384, the largest a window can be, is allowed");
	count = RenderGLScreen_BuildModes(64, 64, 64, 64, modes, kRenderGLMostModes);
	Check(count == 1 && modes[0].width == 64, "64 x 64, the smallest a window can be, is allowed (and nothing usual fits it)");

	// the room the caller gives
	Check(RenderGLScreen_BuildModes(1920, 1080, 1280, 720, 0, 8) == 0 && RenderGLScreen_BuildModes(1920, 1080, 1280, 720, modes, 0) == 0 && RenderGLScreen_BuildModes(1920, 1080, 1280, 720, modes, -3) == 0,
		"no room (a null list, 0, or less) is refused and writes nothing");
	count = RenderGLScreen_BuildModes(3840, 2160, 1280, 720, modes, 5);
	Check(count == 5 && AllInRange(modes, count) && NoneTwice(modes, count), "room for 5 gives 5 and not a size past them");

	Check(RenderGLScreen_FindMode(0, 5, 640, 480) == -1 && RenderGLScreen_FindMode(modes, 0, 640, 480) == -1, "finding in no list, or in an empty one, finds nothing");
}

static void TestPlaces()
{
	printf("the places on the list\n");

	Check(RenderGLScreen_NextPlace(0, 5) == 1 && RenderGLScreen_NextPlace(3, 5) == 4, "next is the place after");
	Check(RenderGLScreen_NextPlace(4, 5) == 0, "next from the last goes round to the first");
	Check(RenderGLScreen_PreviousPlace(4, 5) == 3 && RenderGLScreen_PreviousPlace(1, 5) == 0, "previous is the place before");
	Check(RenderGLScreen_PreviousPlace(0, 5) == 4, "previous from the first goes round to the last");
	Check(RenderGLScreen_NextPlace(0, 1) == 0 && RenderGLScreen_PreviousPlace(0, 1) == 0, "with one size, next and previous stay");
	Check(RenderGLScreen_NextPlace(0, 0) == 0 && RenderGLScreen_PreviousPlace(0, 0) == 0 && RenderGLScreen_NextPlace(7, 0) == 0 && RenderGLScreen_PreviousPlace(7, 0) == 0, "with no sizes the place is 0");
	Check(RenderGLScreen_NextPlace(-1, 5) == 0 && RenderGLScreen_NextPlace(-2147483647 - 1, 5) == 0 && RenderGLScreen_NextPlace(5, 5) == 0 && RenderGLScreen_NextPlace(2147483647, 5) == 0,
		"a place that is not on the list goes to the first for next (below 0, at the count, past it, the largest and the smallest int)");
	Check(RenderGLScreen_PreviousPlace(-1, 5) == 4 && RenderGLScreen_PreviousPlace(-2147483647 - 1, 5) == 4 && RenderGLScreen_PreviousPlace(5, 5) == 4 && RenderGLScreen_PreviousPlace(2147483647, 5) == 4,
		"and to the last for previous");
	Check(RenderGLScreen_NextPlace(-1, -3) == 0 && RenderGLScreen_PreviousPlace(2, -3) == 0, "a count below 0 is no sizes");
}

static void TestColour()
{
	printf("the fill colour (Direct3D's 0xAARRGGBB, as OpenGL's red, green, blue, alpha)\n");

	float rgba[4];

	RenderGLScreen_ColourOfFill(0xFF336699, rgba);
	Check(rgba[0] == 0x33 / 255.0f && rgba[1] == 0x66 / 255.0f && rgba[2] == 0x99 / 255.0f && rgba[3] == 1.0f, "0xFF336699 is red 0x33, green 0x66, blue 0x99, alpha 1");
	RenderGLScreen_ColourOfFill(0, rgba);
	Check(rgba[0] == 0 && rgba[1] == 0 && rgba[2] == 0 && rgba[3] == 0, "0 is clear black");
	RenderGLScreen_ColourOfFill(-1, rgba);
	Check(rgba[0] == 1.0f && rgba[1] == 1.0f && rgba[2] == 1.0f && rgba[3] == 1.0f, "-1 (all bits) is opaque white, not a number outside 0 to 1");
	RenderGLScreen_ColourOfFill(0x80FF0000, rgba);
	Check(rgba[0] == 1.0f && rgba[1] == 0 && rgba[2] == 0 && rgba[3] == 128 / 255.0f, "0x80FF0000 is red with half an alpha");
	RenderGLScreen_ColourOfFill(0x00000001, rgba);
	Check(rgba[2] == 1 / 255.0f && rgba[0] == 0 && rgba[1] == 0 && rgba[3] == 0, "the blue is the lowest byte");
	RenderGLScreen_ColourOfFill(0x01000000, rgba);
	Check(rgba[3] == 1 / 255.0f && rgba[0] == 0 && rgba[1] == 0 && rgba[2] == 0, "the alpha is the highest byte");
}

int main()
{
	TestList();
	TestHostile();
	TestPlaces();
	TestColour();

	if (checksRun == 0)
	{
		printf("FAILED: nothing was tested\n");
		return 1;
	}

	printf("%d checks, %d failed\n", checksRun, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
