// render_gl_screen.h: the parts of the OpenGL renderer's screen calls that need no OpenGL: the list of sizes the player can choose, the places on it, and what a fill
// colour is. Written 2026-12-15 for the AvP port (the OpenGL build; render_gl_screen.cpp is the file that uses them).
//
// WHY THEY ARE HERE. They are plain arithmetic on plain numbers, and the numbers come from outside (a desktop's size from the X server, a window's from the settings
// file), so each is held to a range and each is tried with numbers a program should never be given (tests/render_gl_screen_test.cpp).

#ifndef RENDER_GL_SCREEN_H
#define RENDER_GL_SCREEN_H

#include <stdint.h>

// One size on the list of sizes
struct RenderGLMode
{
	int width;
	int height;
};

// The sides a size is held to (the window layer's own: platform_x11.h)
int const kRenderGLLeastSide = 64;
// The most a side of the screen may be, as the window layer holds it
int const kRenderGLMostSide = 16384;

// The most sizes on the list. The usual sizes are 20, and the window's and the desktop's make 22.
int const kRenderGLMostModes = 32;

// The sizes the player can choose: the usual ones that fit the desktop, and the window's own size and the desktop's own size if they are not among them, in order
// from the smallest picture to the largest (by the number of pixels, then the width). A size outside 64 to 16384 a side is never put on the list. A desktop of 0 by
// 0 (not known) leaves out nothing for being too big. Gives back how many are on the list, at most mostModes; modes has room for that many.
inline int RenderGLScreen_BuildModes(int desktopWidth, int desktopHeight, int windowWidth, int windowHeight, RenderGLMode *modes, int mostModes)
{
	static const RenderGLMode usual[] =
	{
		{ 640, 480 }, { 800, 600 }, { 1024, 768 }, { 1152, 864 }, { 1280, 720 }, { 1280, 800 }, { 1280, 960 }, { 1280, 1024 }, { 1360, 768 }, { 1366, 768 },
		{ 1440, 900 }, { 1600, 900 }, { 1600, 1200 }, { 1680, 1050 }, { 1920, 1080 }, { 1920, 1200 }, { 2560, 1080 }, { 2560, 1440 }, { 3440, 1440 }, { 3840, 2160 }
	};

	if (modes == 0 || mostModes <= 0)
	{
		return 0;
	}

	bool const desktopKnown = desktopWidth >= kRenderGLLeastSide && desktopHeight >= kRenderGLLeastSide && desktopWidth <= kRenderGLMostSide && desktopHeight <= kRenderGLMostSide;
	int count = 0;

	// the sizes to put on the list, one after the other: the usual ones, then the window's, then the desktop's
	for (int i = 0; i < (int)(sizeof(usual) / sizeof(usual[0])) + 2; i++)
	{
		int width = 0;
		int height = 0;

		if (i < (int)(sizeof(usual) / sizeof(usual[0])))
		{
			width = usual[i].width;
			height = usual[i].height;

			if (desktopKnown && (width > desktopWidth || height > desktopHeight))
			{
				continue;
			}
		}
		else if (i == (int)(sizeof(usual) / sizeof(usual[0])))
		{
			width = windowWidth;
			height = windowHeight;
		}
		else if (desktopKnown)
		{
			width = desktopWidth;
			height = desktopHeight;
		}

		if (width < kRenderGLLeastSide || height < kRenderGLLeastSide || width > kRenderGLMostSide || height > kRenderGLMostSide)
		{
			continue;
		}

		bool already = false;

		for (int m = 0; m < count; m++)
		{
			already = already || (modes[m].width == width && modes[m].height == height);
		}

		if (!already && count < mostModes)
		{
			modes[count].width = width;
			modes[count].height = height;
			count++;
		}
	}

	// from the smallest picture to the largest: a few, so each is put in its place by moving the larger ones up
	for (int i = 1; i < count; i++)
	{
		RenderGLMode const mode = modes[i];
		int at = i;

		while (at > 0 && ((int64_t)modes[at - 1].width * modes[at - 1].height > (int64_t)mode.width * mode.height ||
			((int64_t)modes[at - 1].width * modes[at - 1].height == (int64_t)mode.width * mode.height && modes[at - 1].width > mode.width)))
		{
			modes[at] = modes[at - 1];
			at--;
		}

		modes[at] = mode;
	}

	return count;
}

// Where a size is on the list, or -1 if it is not
inline int RenderGLScreen_FindMode(const RenderGLMode *modes, int count, int width, int height)
{
	if (modes == 0)
	{
		return -1;
	}

	for (int i = 0; i < count; i++)
	{
		if (modes[i].width == width && modes[i].height == height)
		{
			return i;
		}
	}

	return -1;
}

// The place on the list after this one, going round to the start from the last; and before it, going round to the end from the first. A place that is not on the list
// (below 0, or at or past the count) goes to the start for next and the end for previous; with no sizes the place is 0. The same as avpx/renderer/direct3d9/d3_enumerate.cpp.
inline int RenderGLScreen_NextPlace(int place, int count)
{
	if (count <= 0 || place < 0 || place >= count - 1)
	{
		return 0;
	}

	return place + 1;
}

// The place before this one on the list of sizes, round to the last one from the first; 0 for an empty list or a place that is not on it
inline int RenderGLScreen_PreviousPlace(int place, int count)
{
	if (count <= 0)
	{
		return 0;
	}

	if (place <= 0 || place >= count)
	{
		return count - 1;
	}

	return place - 1;
}

// A fill colour as Direct3D writes it, 0xAARRGGBB, as OpenGL's four numbers from 0 to 1: red, green, blue, alpha
inline void RenderGLScreen_ColourOfFill(int fillColour, float *rgba)
{
	uint32_t const colour = (uint32_t)fillColour;

	rgba[0] = (float)((colour >> 16) & 0xFF) / 255.0f;
	rgba[1] = (float)((colour >> 8) & 0xFF) / 255.0f;
	rgba[2] = (float)(colour & 0xFF) / 255.0f;
	rgba[3] = (float)((colour >> 24) & 0xFF) / 255.0f;
}

#endif
