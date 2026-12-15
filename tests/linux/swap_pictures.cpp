// swap_pictures.cpp: a picture of what a game window shows, every few seconds, with nothing changed in the game (written 2026-12-15 by Melanikus for the AvP port).
//
// WHAT IT IS FOR. A normal run of the Linux game (no Hudson run) has a window that is not shown on the screen (AVPX_WINDOW_HIDDEN=1: the window is never mapped), and the game
// has no picture-taking in a release build (its F8 key is in the debug build only). A test that wants to SEE what a normal run draws, a few seconds apart, has no
// other way than to ask OpenGL for the picture. This is a small library for LD_PRELOAD, so the game's files are not touched: it puts its own glXSwapBuffers in front of the
// system's, and when the swap is the first one after the time is up, it reads the back buffer (the picture the game has just drawn, before it is shown) and writes it as a PNG
// (3dc/png_write.h, the same writer as the game's own screenshot), then lets the swap go on.
//
//   LD_PRELOAD=<this library> AVPX_SWAP_PICTURES=<folder>,<seconds between pictures>,<most pictures> <game>
//
// The pictures are <folder>/swap-<number, 4 digits>.png, the first one on the first swap after the game has swapped for <seconds> seconds, the next <seconds> after, and so on. The folder must
// exist. With the variable unset, or not understood, the library does nothing at all.

#include "png_write.h"

#include <GL/gl.h>
#include <GL/glx.h>

#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include <string>
#include <vector>

namespace
{
	std::string folder;
	double secondsBetween = 0;
	int mostPictures = 0;
	int taken = 0;
	double started = -1;
	bool understood = false;
	bool readTheVariable = false;

	double Now()
	{
		timespec t;

		clock_gettime(CLOCK_MONOTONIC, &t);
		return (double)t.tv_sec + (double)t.tv_nsec * 1e-9;
	}

	void ReadTheVariable()
	{
		readTheVariable = true;

		char const *const text = getenv("AVPX_SWAP_PICTURES");

		if (text == NULL)
		{
			return;
		}

		std::string const all = text;
		size_t const first = all.find(',');
		size_t const second = first == std::string::npos ? std::string::npos : all.find(',', first + 1);

		if (second == std::string::npos)
		{
			fprintf(stderr, "[swap pictures] AVPX_SWAP_PICTURES is not <folder>,<seconds>,<most pictures>: no pictures\n");
			return;
		}

		folder = all.substr(0, first);
		secondsBetween = atof(all.substr(first + 1, second - first - 1).c_str());
		mostPictures = atoi(all.substr(second + 1).c_str());
		understood = !folder.empty() && secondsBetween > 0 && mostPictures > 0;

		if (!understood)
		{
			fprintf(stderr, "[swap pictures] AVPX_SWAP_PICTURES has a folder, seconds or a count that is not usable: no pictures\n");
		}
	}

	void TakeOne(Display *display, GLXDrawable drawable)
	{
		unsigned int width = 0, height = 0;

		glXQueryDrawable(display, drawable, GLX_WIDTH, &width);
		glXQueryDrawable(display, drawable, GLX_HEIGHT, &height);

		if (width == 0 || height == 0 || width > 8192 || height > 8192)
		{
			return;
		}

		std::vector<uint8_t> bottomUp((size_t)width * height * 4);
		std::vector<uint8_t> topDown((size_t)width * height * 4);

		glPixelStorei(GL_PACK_ALIGNMENT, 1);
		glReadBuffer(GL_BACK);
		glReadPixels(0, 0, (GLsizei)width, (GLsizei)height, 0x80E1 /* GL_BGRA */, GL_UNSIGNED_BYTE, bottomUp.data());

		// OpenGL gives the bottom row first, and the PNG writer wants the top row first
		for (unsigned int row = 0; row < height; row++)
		{
			memcpy(&topDown[(size_t)row * width * 4], &bottomUp[(size_t)(height - 1 - row) * width * 4], (size_t)width * 4);
		}

		std::vector<uint8_t> png;
		char const *why = NULL;

		if (!PngWrite_Encode(topDown.data(), width, height, (size_t)width * 4, &png, &why))
		{
			fprintf(stderr, "[swap pictures] a picture could not be made: %s\n", why ? why : "?");
			return;
		}

		char name[64];

		snprintf(name, sizeof(name), "/swap-%04d.png", taken);

		FILE *const file = fopen((folder + name).c_str(), "wb");

		if (file == NULL)
		{
			fprintf(stderr, "[swap pictures] %s can't be written\n", (folder + name).c_str());
			return;
		}

		fwrite(png.data(), 1, png.size(), file);
		fclose(file);
		taken++;
	}
}

extern "C" void glXSwapBuffers(Display *display, GLXDrawable drawable)
{
	typedef void (*Swap)(Display *, GLXDrawable);
	static Swap const real = reinterpret_cast<Swap>(dlsym(RTLD_NEXT, "glXSwapBuffers"));

	if (!readTheVariable)
	{
		ReadTheVariable();
	}

	if (understood && taken < mostPictures)
	{
		double const now = Now();

		if (started < 0)
		{
			started = now;
		}

		if (now - started >= secondsBetween * (taken + 1))
		{
			TakeOne(display, drawable);
		}
	}

	if (real != NULL)
	{
		real(display, drawable);
	}
}
