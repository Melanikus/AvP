// render_list_cap_test.cpp: the cut of the editor's drawn lists (avpx/renderer/shared/render_list_cap.h). Written 2026-12-20 for the AvP port.
//
// WHAT WENT WRONG. The OpenGL renderer refuses a list over 1 MB (render_gl.cpp), silently, and the editor's triangles were cut at 16,000 a list (3 corners of 28 bytes each: 1,344,000
// bytes) and its track ends were not cut at all: a run of more than 12,483 triangles, or a track of more than 37,449 corners, was not drawn.
//
// WHAT THIS CHECKS, with the sums the renderer's callers use, for corners of 28 bytes (D3DLVERTEX) and of 32 bytes: a run is cut into lists that each fit the cap, that add up to the
// run, with no empty list, for runs at the edge of the cap and for the biggest the editor takes (65,536 triangles); lines are cut at an even number of corners. A CONTROL shows the old
// number (16,000 triangles of 28-byte corners) is over the cap, so the checks can see a difference.
// Run from the top of the repository. Non-zero if any check failed.
#include "render_list_cap.h"

#include <stdio.h>

#include <string>

static int checksFailed = 0;

static void Check(bool passed, const std::string &what)
{
	printf("  %s  %s\n", passed ? "ok" : "FAILED", what.c_str());

	if (!passed)
	{
		checksFailed++;
	}
}

// The lists a run of `total` units is cut into when one list takes `most` units, each unit `unitBytes`: false (and why) when one does not fit the cap, is empty, or the sum is wrong
static bool CutsFit(size_t total, size_t most, size_t unitBytes, size_t evenUnits, std::string *why)
{
	size_t done = 0;

	if (most == 0)
	{
		*why = "a list of no units";
		return false;
	}

	while (done < total)
	{
		size_t const left = total - done;
		size_t const now = left < most ? left : most;

		if (now * unitBytes > kRenderListMostBytes)
		{
			*why = "a list of " + std::to_string(now) + " units is " + std::to_string(now * unitBytes) + " bytes, over " + std::to_string(kRenderListMostBytes);
			return false;
		}

		if (evenUnits && now % evenUnits != 0)
		{
			*why = "a list of " + std::to_string(now) + " units, not a whole number of lines";
			return false;
		}

		done += now;
	}

	return done == total;
}

int main()
{
	size_t const cornerSizes[] = { 28, 32 };
	size_t const triangleRuns[] = { 1, 3, 12483, 12484, 16000, 20000, 65536 };
	size_t const lineRuns[] = { 2, 4, 37448, 37450, 100000, 131072 };   // corners, always two to a line

	for (size_t const cornerBytes : cornerSizes)
	{
		for (size_t const run : triangleRuns)
		{
			std::string why;
			size_t const most = RenderList_MostTriangles(cornerBytes);
			// a triangle is three corners: a list of `n` triangles holds n * 3 corners
			bool const fits = CutsFit(run, most, 3 * cornerBytes, 0, &why);

			Check(fits, "a run of " + std::to_string(run) + " triangles of " + std::to_string(cornerBytes) + "-byte corners is cut into lists that each fit the cap" + (fits ? "" : " (" + why + ")"));
		}

		for (size_t const corners : lineRuns)
		{
			std::string why;
			size_t const most = RenderList_MostLineCorners(cornerBytes);
			size_t const unit = cornerBytes;   // a corner
			bool const fits = CutsFit(corners, most, unit, 2, &why);

			Check(fits, "a track of " + std::to_string(corners) + " corners of " + std::to_string(cornerBytes) + " bytes is cut into whole lines that each fit the cap" + (fits ? "" : " (" + why + ")"));
		}
	}

	// the control: the number the editor used (16,000 triangles) is over the cap with 28-byte corners, so a pass above is a cut that was changed
	Check(16000 * 3 * 28 > kRenderListMostBytes, "control: 16,000 triangles of 28-byte corners is 1,344,000 bytes, over the cap (the old cut)");

	printf("%d check(s) failed\n", checksFailed);
	return checksFailed ? 1 : 0;
}
