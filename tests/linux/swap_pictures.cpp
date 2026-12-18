// swap_pictures.cpp: a picture of what a game window shows, every few seconds, with nothing changed in the game (written 2026-12-15 by Melanikus for the AvP port).
//
// WHAT IT IS FOR. A normal run of the Linux game (no Hudson run) has a window that is not shown on the screen (AVPX_WINDOW_HIDDEN=1: the window is never mapped), and the game
// has no picture-taking in a release build (its F8 key is in the debug build only). A test that wants to SEE what a normal run draws, a few seconds apart, has no
// other way than to ask OpenGL for the picture. This is a small library for LD_PRELOAD, so the game's files are not touched: it puts its own glXSwapBuffers in front of the
// system's, and when the swap is the first one after the time is up, it reads the back buffer (the picture the game has just drawn, before it is shown) and writes it as a PNG
// (avpx/engine/files/png_write.h, the same writer as the game's own screenshot), then lets the swap go on.
//
//   LD_PRELOAD=<this library> AVPX_SWAP_PICTURES=<seconds between pictures>,<most pictures> <game>
//
// EVERY PICTURE GOES TO ONE FIXED FOLDER, swap-pictures, in the folder the game runs in (made when the first picture is written): a folder taken from the environment would be a way to write
// anywhere the game can. The pictures are swap-pictures/swap-<number, 4 digits>.png, the first one on the first swap after the game has swapped for <seconds> seconds, the next <seconds> after,
// and so on. With the variable unset, or not understood, the library does nothing at all. Every number in the variables is a whole number of digits only, counted (tests/linux/counted_number.h):
// the seconds are 1 to 3600 and the most pictures 1 to 100000.
//
// THE SAME PLACE ON CHOSEN SWAPS (added 2026-12-15). With
//   AVPX_SWAP_FRAMES=<first swap>,<last swap>,<every this many>
// the back buffer is written as swap-pictures/frame-<swap number, 5 digits>.png at each of those swaps, so two runs of a game that keeps a fixed time can be looked at the same frame, whatever time the machine took.
//
// THE PICTURES THE GAME DRAWS INTO (added 2026-12-15). The renderer's own pictures (the surface pictures: distance, normals, colour) are textures, never on the screen. With
//   AVPX_SWAP_TEXTURES=<swap number>
// the library, at that swap of the buffers, asks OpenGL for every texture name from 1 to 4096 that is as big as the window and writes each as swap-pictures/tex-<swap>-<name>-<format>.png
// (and swap-pictures/tex-<swap>-<name>-<format>-alpha.png for a format with an alpha, shown as grey). A picture of one number a pixel (distance) is written as grey (a number above 1 as its share of the largest), with its smallest and
// largest numbers said on the error line. The texture bound to the first unit is put back as it was found. Meant for a test run: it looks at what the game keeps, never changes it.

#include "counted_number.h"
#include "png_write.h"

#include <GL/gl.h>
#include <GL/glx.h>

#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>

#include <sstream>
#include <string>
#include <vector>

namespace
{
	char const *const kFolder = "swap-pictures";   // the one folder every picture goes to, in the folder the game runs in
	bool framesAsked = false;                       // AVPX_SWAP_FRAMES was read (it is read once)
	unsigned framesFirst = 0, framesLast = 0, framesEvery = 0;   // framesEvery 0: no pictures of chosen swaps
	unsigned textureSwap = 0;                       // AVPX_SWAP_TEXTURES: the swap the textures are taken at; 0: none
	unsigned swaps = 0;
	bool texturesAsked = false;
	bool texturesDone = false;
	double secondsBetween = 0;
	unsigned mostPictures = 0;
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

	// The text of a variable read at its commas as exactly `count` whole numbers, each counted up to its own most (tests/linux/counted_number.h). False if there are more or fewer words, or
	// any is not such a number. The words are read one after the other, so no place in the text is worked out by hand.
	bool CountedWords(char const *text, size_t count, const unsigned long long *mosts, unsigned long long *numbers)
	{
		std::istringstream words(text);
		std::string word;
		size_t got = 0;

		while (std::getline(words, word, ','))
		{
			if (got >= count || !CountedNumber(word.c_str(), mosts[got], &numbers[got]))
			{
				return false;
			}

			got++;
		}

		return got == count;
	}

	void MakeTheFolder()
	{
		mkdir(kFolder, 0755);   // it may be there already
	}

	void ReadTheVariable()
	{
		readTheVariable = true;

		char const *const text = getenv("AVPX_SWAP_PICTURES");

		if (text == NULL)
		{
			return;
		}

		static const unsigned long long mosts[2] = { 3600, 100000 };
		unsigned long long numbers[2] = { 0, 0 };

		understood = CountedWords(text, 2, mosts, numbers) && numbers[0] >= 1 && numbers[1] >= 1;

		if (!understood)
		{
			fprintf(stderr, "[swap pictures] AVPX_SWAP_PICTURES is not <seconds, 1 to 3600>,<most pictures, 1 to 100000>: no pictures\n");
			return;
		}

		secondsBetween = (double)numbers[0];
		mostPictures = (unsigned)numbers[1];
	}

	void TakeOneNamed(Display *display, GLXDrawable drawable, const char *name);

	void TakeOne(Display *display, GLXDrawable drawable)
	{
		char name[64];

		snprintf(name, sizeof(name), "/swap-%04d.png", taken);   // the folder is put in front of it where it is written
		TakeOneNamed(display, drawable, name);
		taken++;
	}

	void TakeOneNamed(Display *display, GLXDrawable drawable, const char *name)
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

		MakeTheFolder();

		FILE *const file = fopen((std::string(kFolder) + name).c_str(), "wb");

		if (file == NULL)
		{
			fprintf(stderr, "[swap pictures] %s can't be written\n", name);
			return;
		}

		fwrite(png.data(), 1, png.size(), file);
		fclose(file);
	}
}

namespace
{
	// the functions of OpenGL newer than the 1.x ones libGL itself carries
	typedef void (*GetTexLevelParameteriv)(unsigned int, int, unsigned int, int *);
	typedef void (*GetTexImage)(unsigned int, int, unsigned int, unsigned int, void *);
	typedef void (*GetIntegerv)(unsigned int, int *);
	typedef void (*BindTexture)(unsigned int, unsigned int);
	typedef unsigned char (*IsTexture)(unsigned int);
	typedef void (*PixelStorei)(unsigned int, int);

	void WriteGreyAndColour(const char *name, unsigned int width, unsigned int height, const std::vector<uint8_t> &topDownBgrx)
	{
		std::vector<uint8_t> png;
		char const *why = NULL;

		if (!PngWrite_Encode(topDownBgrx.data(), width, height, (size_t)width * 4, &png, &why))
		{
			fprintf(stderr, "[swap pictures] %s could not be made: %s\n", name, why ? why : "?");
			return;
		}

		MakeTheFolder();

		FILE *const file = fopen((std::string(kFolder) + "/" + name).c_str(), "wb");

		if (file == NULL)
		{
			fprintf(stderr, "[swap pictures] %s can't be written\n", name);
			return;
		}

		fwrite(png.data(), 1, png.size(), file);
		fclose(file);
	}

	void TakeTheTextures(Display *display, GLXDrawable drawable)
	{
		unsigned int windowWidth = 0, windowHeight = 0;

		glXQueryDrawable(display, drawable, GLX_WIDTH, &windowWidth);
		glXQueryDrawable(display, drawable, GLX_HEIGHT, &windowHeight);

		GetTexLevelParameteriv const getLevel = reinterpret_cast<GetTexLevelParameteriv>(glXGetProcAddress(reinterpret_cast<const GLubyte *>("glGetTexLevelParameteriv")));
		GetTexImage const getImage = reinterpret_cast<GetTexImage>(glXGetProcAddress(reinterpret_cast<const GLubyte *>("glGetTexImage")));
		GetIntegerv const getIntegerv = reinterpret_cast<GetIntegerv>(glXGetProcAddress(reinterpret_cast<const GLubyte *>("glGetIntegerv")));
		BindTexture const bind = reinterpret_cast<BindTexture>(glXGetProcAddress(reinterpret_cast<const GLubyte *>("glBindTexture")));
		IsTexture const isTexture = reinterpret_cast<IsTexture>(glXGetProcAddress(reinterpret_cast<const GLubyte *>("glIsTexture")));
		PixelStorei const pixelStore = reinterpret_cast<PixelStorei>(glXGetProcAddress(reinterpret_cast<const GLubyte *>("glPixelStorei")));

		if (!getLevel || !getImage || !getIntegerv || !bind || !isTexture || !pixelStore || windowWidth == 0 || windowHeight == 0 || windowWidth > 8192 || windowHeight > 8192)
		{
			fprintf(stderr, "[swap pictures] the textures can't be asked for\n");
			return;
		}

		int before = 0;

		getIntegerv(0x8069 /* GL_TEXTURE_BINDING_2D */, &before);
		pixelStore(0x0D05 /* GL_PACK_ALIGNMENT */, 1);

		int found = 0;

		for (unsigned int name = 1; name <= 4096; name++)
		{
			if (!isTexture(name))
			{
				continue;
			}

			bind(0x0DE1 /* GL_TEXTURE_2D */, name);

			int width = 0, height = 0, format = 0, redBits = 0, alphaBits = 0;

			getLevel(0x0DE1, 0, 0x1000 /* GL_TEXTURE_WIDTH */, &width);
			getLevel(0x0DE1, 0, 0x1001 /* GL_TEXTURE_HEIGHT */, &height);
			getLevel(0x0DE1, 0, 0x1003 /* GL_TEXTURE_INTERNAL_FORMAT */, &format);
			getLevel(0x0DE1, 0, 0x805C /* GL_TEXTURE_ALPHA_SIZE */, &alphaBits);
			getLevel(0x0DE1, 0, 0x805D /* GL_TEXTURE_RED_SIZE */, &redBits);

			if ((unsigned int)width != windowWidth || (unsigned int)height != windowHeight)
			{
				continue;
			}

			found++;

			size_t const count = (size_t)width * height;
			std::vector<uint8_t> top(count * 4), alphaTop(count * 4);
			char fileName[96];

			if (format == 0x822E /* GL_R32F */ || format == 0x8D48 /* GL_STENCIL_INDEX8 */ || format == 0x81A6 /* GL_DEPTH_COMPONENT24 */ || format == 0x1902 /* GL_DEPTH_COMPONENT */)
			{
				std::vector<float> numbers(count);

				getImage(0x0DE1, 0, 0x1903 /* GL_RED */, 0x1406 /* GL_FLOAT */, numbers.data());

				float smallest = numbers[0], largest = numbers[0];

				for (size_t i = 0; i < count; i++)
				{
					smallest = numbers[i] < smallest ? numbers[i] : smallest;
					largest = numbers[i] > largest ? numbers[i] : largest;
				}

				// bottom row first in OpenGL, top row first in the file
				for (unsigned int row = 0; row < (unsigned int)height; row++)
				{
					for (unsigned int x = 0; x < (unsigned int)width; x++)
					{
						// a number above 1 (a distance) is shown as its share of the largest, so the picture has something to show
						float v = numbers[(size_t)(height - 1 - row) * width + x];
						v = largest > 1.0f ? v / largest : v;
						v = v < 0 ? 0 : v > 1 ? 1 : v;
						uint8_t const grey = (uint8_t)(v * 255.0f + 0.5f);
						uint8_t *const out = &top[((size_t)row * width + x) * 4];

						out[0] = out[1] = out[2] = grey;
					}
				}

				snprintf(fileName, sizeof(fileName), "tex-%u-%u-number.png", textureSwap, name);
				fprintf(stderr, "[swap pictures] texture %u (format 0x%04X, %d x %d, one number a pixel): smallest %g, largest %g -> %s\n", name, format, width, height, smallest, largest, fileName);
				WriteGreyAndColour(fileName, width, height, top);
				continue;
			}

			std::vector<uint8_t> bottomUp(count * 4);

			getImage(0x0DE1, 0, 0x1908 /* GL_RGBA */, 0x1401 /* GL_UNSIGNED_BYTE */, bottomUp.data());

			uint64_t sums[4] = { 0, 0, 0, 0 };

			for (unsigned int row = 0; row < (unsigned int)height; row++)
			{
				for (unsigned int x = 0; x < (unsigned int)width; x++)
				{
					uint8_t const *const in = &bottomUp[((size_t)(height - 1 - row) * width + x) * 4];
					uint8_t *const out = &top[((size_t)row * width + x) * 4];
					uint8_t *const alphaOut = &alphaTop[((size_t)row * width + x) * 4];

					out[0] = in[2]; out[1] = in[1]; out[2] = in[0]; out[3] = 0;   // blue, green, red
					alphaOut[0] = alphaOut[1] = alphaOut[2] = in[3]; alphaOut[3] = 0;
					sums[0] += in[0]; sums[1] += in[1]; sums[2] += in[2]; sums[3] += in[3];
				}
			}

			snprintf(fileName, sizeof(fileName), "tex-%u-%u-colour.png", textureSwap, name);
			fprintf(stderr, "[swap pictures] texture %u (format 0x%04X, %d x %d, red %d bits, alpha %d bits): mean RGBA %.2f %.2f %.2f %.2f -> %s\n", name, format, width, height, redBits, alphaBits, (double)sums[0] / count, (double)sums[1] / count, (double)sums[2] / count, (double)sums[3] / count, fileName);
			WriteGreyAndColour(fileName, width, height, top);

			if (alphaBits > 0)
			{
				snprintf(fileName, sizeof(fileName), "tex-%u-%u-alpha.png", textureSwap, name);
				WriteGreyAndColour(fileName, width, height, alphaTop);
			}
		}

		bind(0x0DE1, (unsigned int)before);
		fprintf(stderr, "[swap pictures] %d textures as big as the window\n", found);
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

	if (!texturesAsked)
	{
		texturesAsked = true;

		char const *const text = getenv("AVPX_SWAP_TEXTURES");
		unsigned long long number = 0;

		if (text != NULL)
		{
			if (CountedNumber(text, 10000000, &number) && number >= 1)
			{
				textureSwap = (unsigned)number;
			}
			else
			{
				fprintf(stderr, "[swap pictures] AVPX_SWAP_TEXTURES is not <swap number, 1 to 10000000>: no textures\n");
			}
		}
	}

	if (!framesAsked)
	{
		framesAsked = true;

		char const *const text = getenv("AVPX_SWAP_FRAMES");

		if (text != NULL)
		{
			static const unsigned long long mosts[3] = { 10000000, 10000000, 10000000 };
			unsigned long long numbers[3] = { 0, 0, 0 };

			if (CountedWords(text, 3, mosts, numbers) && numbers[0] >= 1 && numbers[1] >= numbers[0] && numbers[2] >= 1)
			{
				framesFirst = (unsigned)numbers[0];
				framesLast = (unsigned)numbers[1];
				framesEvery = (unsigned)numbers[2];
			}
			else
			{
				fprintf(stderr, "[swap pictures] AVPX_SWAP_FRAMES is not <first swap>,<last swap>,<every this many>, each 1 to 10000000, the last not before the first: no pictures of chosen swaps\n");
			}
		}
	}

	swaps++;

	if (framesEvery > 0 && swaps >= framesFirst && swaps <= framesLast && (swaps - framesFirst) % framesEvery == 0)
	{
		char name[64];

		snprintf(name, sizeof(name), "/frame-%05u.png", swaps);

		unsigned int w = 0, h = 0;

		glXQueryDrawable(display, drawable, GLX_WIDTH, &w);
		glXQueryDrawable(display, drawable, GLX_HEIGHT, &h);

		if (w > 0 && h > 0)
		{
			TakeOneNamed(display, drawable, name);
		}
	}

	if (textureSwap > 0 && !texturesDone && swaps == textureSwap)
	{
		texturesDone = true;
		TakeTheTextures(display, drawable);
	}

	if (understood && taken < (int)mostPictures)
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
