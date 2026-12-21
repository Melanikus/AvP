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

// A source file as text, with its CRs taken out ("" when it is not there). The names are this file's own, never from outside.
static std::string ReadSource(const std::string &name)
{
	FILE *file = fopen(name.c_str(), "rb");
	std::string text;

	if (!file)
	{
		return text;
	}

	char block[4096];
	size_t got;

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

static size_t Count(const std::string &text, const std::string &word)
{
	size_t count = 0;

	for (size_t at = text.find(word); at != std::string::npos; at = text.find(word, at + word.size()))
	{
		count++;
	}

	return count;
}

// THE CALLERS USE THE CUT: the sums above are only worth something if the OpenGL branch's draws read them. Read, not run (drawing needs the game's real device): the triangle loop, the track ends and the
// world lines each take their cut from render_list_cap.h, and the old 16,000 stays only in the Direct3D 9 branch (which has no cap). Put a 16,000 back in one of the three and this fails.
static bool CallersUseTheCut(const std::string &render, std::string *why)
{
	if (Count(render, "kMostTrianglesInOneDraw = RenderList_MostTriangles(sizeof(D3DLVERTEX))") != 1)
	{
		*why = "the OpenGL triangle loop does not take its cut from RenderList_MostTriangles";
		return false;
	}

	if (Count(render, "const size_t kMostTrianglesInOneDraw = 16000;") != 1)
	{
		*why = "the Direct3D 9 triangle loop's own 16,000 is not there once (it must stay, and no other 16,000 may be a triangle cut)";
		return false;
	}

	if (Count(render, "size_t const mostCorners = RenderList_MostLineCorners(sizeof(D3DLVERTEX));") != 1)
	{
		*why = "the track ends are not cut by RenderList_MostLineCorners";
		return false;
	}

	if (Count(render, "size_t const kMostLinesInOneDraw = RenderList_MostLineCorners(sizeof(D3DLVERTEX)) / 2") != 1)
	{
		*why = "the world lines' cut does not read RenderList_MostLineCorners";
		return false;
	}

	return true;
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

	// the callers read the cut (render_gl.cpp's refusal and the callers' cut are one constant)
	{
		std::string const render = ReadSource("avpx/renderer/shared/d3d_render.cpp");
		std::string const gl = ReadSource("avpx/renderer/opengl/render_gl.cpp");
		std::string why;

		bool const uses = !render.empty() && CallersUseTheCut(render, &why);

		Check(uses, "the OpenGL branch's triangle loop, track ends and world lines take their cut from render_list_cap.h" + (why.empty() ? std::string() : " (" + why + ")"));
		Check(Count(gl, "kMostListBytes = kRenderListMostBytes") == 1, "render_gl.cpp's refusal is the same constant as the callers' cut");

		// CONTROL: the same file with the triangle cut put back to the old 16,000 must be caught
		// the EXACT text of the triangle loop's line, so another caller of the header elsewhere in the file (a later commit may add one) is never the one changed
		std::string const loopLine = "kMostTrianglesInOneDraw = RenderList_MostTriangles(sizeof(D3DLVERTEX))";
		std::string mutant = render;
		size_t const at = mutant.find(loopLine);

		if (at != std::string::npos)
		{
			mutant.replace(at, loopLine.size(), "kMostTrianglesInOneDraw = 16000");
		}

		std::string mutantWhy;
		bool const caught = at != std::string::npos && !CallersUseTheCut(mutant, &mutantWhy);   // made before the words below read mutantWhy

		Check(caught, "control: with the triangle cut put back to 16000 the check says so (" + mutantWhy + ")");
	}

	printf("%d check(s) failed\n", checksFailed);
	return checksFailed ? 1 : 0;
}
