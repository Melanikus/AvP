// The test of the screen size the settings file asks for (avpx/renderer/shared/screen_size.h). Written 2026-12-24 for the AvP port.
//
// WHAT IT'S FOR: the settings file is outside input, and every renderer uses its [VideoMode] Width and Height at once (the screen's
// middle, its clipping box, its size as one number, the width divided by the height). This tries the one function they all ask, at both
// ends of what it takes and past them, and reads the three renderers' starts to see that each asks it and none reads the two numbers raw.
// Run it from the top of the repository, because that is where the source it reads is found from.
#include "screen_size.h"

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

static bool Has(const std::string &text, const char *what)
{
	return text.find(what) != std::string::npos;
}

// What the function gives for one asked size: whether it took it, and the size it gives
static bool Gives(int askedWidth, int askedHeight, bool taken, int width, int height)
{
	int w = -1, h = -1;
	bool const was = ScreenSize_FromSettings(askedWidth, askedHeight, &w, &h);

	return was == taken && w == width && h == height;
}

int main()
{
	printf("The screen size from the settings\n");

	Check(Gives(1920, 1080, true, 1920, 1080), "a screen's size is taken as asked");
	Check(Gives(320, 320, true, 320, 320) && Gives(16384, 16384, true, 16384, 16384), "both ends are taken");
	Check(Gives(319, 600, false, 800, 600) && Gives(800, 319, false, 800, 600), "one pixel under the smallest, either side, gives 800 x 600");
	Check(Gives(16385, 600, false, 800, 600) && Gives(800, 16385, false, 800, 600), "one pixel past the largest, either side, gives 800 x 600");
	Check(Gives(0, 0, false, 800, 600) && Gives(1024, 0, false, 800, 600), "a side of 0 (a height of 0 would divide the width by nothing) gives 800 x 600");
	Check(Gives(-1, 600, false, 800, 600) && Gives(800, -768, false, 800, 600), "a minus number (read as a count it becomes a huge one) gives 800 x 600");
	Check(Gives(INT_MIN, INT_MIN, false, 800, 600) && Gives(INT_MAX, INT_MAX, false, 800, 600), "the largest and smallest numbers there are give 800 x 600");
	Check(Gives(2560, 99999, false, 800, 600), "one side wrong gives the whole default, never half the file's and half the default");
	Check(kScreenWidthByDefault == 800 && kScreenHeightByDefault == 600 && ScreenSize_SideCanBe(kScreenWidthByDefault) && ScreenSize_SideCanBe(kScreenHeightByDefault),
	      "the default is 800 x 600, and is itself a size the function takes");

	printf("SOURCE: every renderer's start asks it\n");

	struct Start
	{
		const char *file;
		const char *name;
	};

	static const Start kStarts[] = {
		{ "avpx/renderer/direct3d9/d3_func.cpp", "Direct3D 9" },
		{ "avpx/renderer/opengl/render_gl.cpp", "OpenGL" },
		{ "avpx/renderer/none/render_null_headless.cpp", "the renderer that draws nothing" },
	};

	for (const Start &start : kStarts)
	{
		std::string const code = ReadSource(start.file);
		std::string const asks = std::string(start.name) + " asks ScreenSize_FromSettings for the settings' size";
		std::string const raw = std::string(start.name) + " reads no Width or Height from the settings but through it";

		Check(Has(code, "#include \"screen_size.h\"") && Has(code, "ScreenSize_FromSettings(Config_GetInt(\"[VideoMode]\", \"Width\", kScreenWidthByDefault), Config_GetInt(\"[VideoMode]\", \"Height\", kScreenHeightByDefault)"),
		      asks.c_str());
		Check(!Has(code, "= Config_GetInt(\"[VideoMode]\", \"Width\"") && !Has(code, "= Config_GetInt(\"[VideoMode]\", \"Height\""), raw.c_str());
	}

	if (checksFailed > 0)
	{
		printf("SOME CHECKS FAILED: %d\n", checksFailed);
		return 1;
	}

	printf("All checks passed\n");
	return 0;
}
