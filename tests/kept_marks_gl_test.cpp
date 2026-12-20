// The test of DrawTheKeptMarks' OpenGL body, the level editor's marks under AvPx's lighting. Written 2026-12-20 by Melanikus (Hicks)
// for the AvP port.
//
// WHAT IT'S FOR: on Direct3D 9 the level editor's kept marks (the green of a block with a strategy, and look 2's unlit redraw under the lights) are drawn by DrawTheKeptMarks. On OpenGL
// the function had no body, so the marks were dropped; the body that draws them there goes through the renderer's own seam, and it has to put back what it changes, the way the Direct3D 9
// body does with a state block:
// - it leaves early only before the first pass begins (nothing changed yet);
// - every pass it begins (R_BeginEditorFlatPass, R_BeginEditorTintPass) it ends (R_EndEditorFlatPass, R_EndEditorTintPass), after it;
// - look 2 sets each run's filtering through the record's own function, because R_StraightSetFiltering is empty on OpenGL, and puts the record's entry value back after the runs;
// - look 2 puts the stage's wrap back, and forgets the picture it set past the record.
//
// HOW: read, not run, because drawing needs the game's real device.

#include <stdio.h>
#include <string.h>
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

// A source file, as text, with its CRs taken out. The name is this file's own, never from outside.
static std::string ReadSource(const char *name)
{
	FILE *file = fopen(name, "rb");
	std::string text;

	if (!file)
	{
		return text;
	}

	char block[4096];
	size_t got = 0;

	while ((got = fread(block, 1, sizeof(block), file)) > 0)
	{
		for (size_t i = 0; i < got; i++)
		{
			if (block[i] != '\r')
			{
				text += block[i];
			}
		}
	}

	fclose(file);
	return text;
}

static size_t Count(const std::string &text, const std::string &what)
{
	size_t count = 0;

	for (std::string::size_type at = text.find(what); at != std::string::npos; at = text.find(what, at + 1))
	{
		count++;
	}

	return count;
}

int main()
{
	puts("DrawTheKeptMarks, the OpenGL body:");

	std::string const render = ReadSource("avpx/renderer/shared/d3d_render.cpp");
	std::string::size_type const start = render.find("static void DrawTheKeptMarks()\n{");
	std::string::size_type const end = start == std::string::npos ? start : render.find("\n}\n", start);
	std::string const function = (start == std::string::npos || end == std::string::npos) ? std::string() : render.substr(start, end - start);
	std::string::size_type const otherBody = function.find("\n#else");
	std::string const body = otherBody == std::string::npos ? std::string() : function.substr(otherBody);

	Check(!function.empty() && !body.empty(), "the function is found, with a body for each side of USE_D3D9");

	std::string::size_type const early = body.find("return;");
	std::string::size_type const flatBegin = body.find("R_BeginEditorFlatPass(");
	std::string::size_type const tintBegin = body.find("R_BeginEditorTintPass(");

	Check(Count(body, "return") == 1 && early != std::string::npos && flatBegin != std::string::npos && tintBegin != std::string::npos && early < flatBegin && early < tintBegin,
		"its only early way out comes before either pass begins and changes anything");

	Check(Count(body, "R_BeginEditorFlatPass(") == 1 && Count(body, "R_EndEditorFlatPass()") == 1 && body.find("R_EndEditorFlatPass()") > flatBegin,
		"the unlit redraw's pass is ended once, after it begins");
	Check(Count(body, "R_BeginEditorTintPass(") == 1 && Count(body, "R_EndEditorTintPass()") == 1 && body.find("R_EndEditorTintPass()") > tintBegin,
		"the marks' pass is ended once, after it begins");

	// Look 2's filtering and wrap
	std::string::size_type const entryRead = body.find("= CurrentRenderStates.FilteringMode[0];");
	std::string::size_type const perRun = body.find("ChangeFilteringMode(0, (enum FILTERING_MODE_ID)run.look.filtering);");
	std::string::size_type const putBack = body.find("ChangeFilteringMode(0, filteringOnEntry);");
	std::string::size_type const wrapBack = body.find("ChangeTextureAddressMode(0, TEXTURE_WRAP);");
	std::string::size_type const forget = body.find("R_ForgetTexture(0);");
	std::string::size_type const flatEnd = body.find("R_EndEditorFlatPass()");

	Check(body.find("R_StraightSetFiltering(") == std::string::npos, "the filtering is not set through R_StraightSetFiltering (it is empty on OpenGL)");
	Check(entryRead != std::string::npos && perRun != std::string::npos && putBack != std::string::npos && entryRead < perRun && perRun < putBack,
		"each run's filtering goes through the record's function, between reading the entry value and putting it back");
	Check(wrapBack != std::string::npos && forget != std::string::npos && putBack < wrapBack && wrapBack < forget && forget < flatEnd,
		"the stage's wrap is put back, and the picture forgotten, before the pass ends");

	if (checksFailed)
	{
		printf("%d checks failed\n", checksFailed);
		return 1;
	}

	puts("All checks passed");
	return 0;
}
