// The test of the OpenGL renderer's pictures: what the game writes into one is what OpenGL holds. Written 2026-12-15 for the AvP port.
//
// WHAT IT'S FOR: the game makes a picture, locks it, writes its pixels in Direct3D's byte order, and unlocks it; the OpenGL renderer sends them to a texture
// (avpx/renderer/opengl/gl_picture.h). A picture that comes out different on the card is a wrong colour on the screen, and a number from a level file that makes one is a bug in
// somebody's machine. So this makes pictures on this machine's own OpenGL, on a window that is never shown, writes known pixels and reads each one back
// with glGetTexImage: every byte has to come back as it should (the colours in OpenGL's order, the 16-bit pixels spread over 8 bits, the grey as it was, every
// smaller copy as its own, the part of a picture past what was asked zero). And a size, a bit count or a number of copies that is outside its range, or is
// huge, is refused, with nothing left on the card.
//
// It needs OpenGL 1.1 only, which every Windows has (opengl32.dll's own software one, if the card gives nothing better), and no game files.
#include <windows.h>
#include <GL/gl.h>

#include "gl_picture.h"
#include "platform_gl.h"
#include "gl_machine.h"   // NOT RUN on a machine with no OpenGL 3

#include <stdio.h>
#include <string>
#include <vector>

// The names a core profile context uses that Windows' own GL/gl.h (OpenGL 1.1) doesn't have
#ifndef GL_RED
#define GL_RED 0x1903
#endif
#ifndef GL_TEXTURE_SWIZZLE_R
#define GL_TEXTURE_SWIZZLE_R 0x8E42
#define GL_TEXTURE_SWIZZLE_G 0x8E43
#define GL_TEXTURE_SWIZZLE_B 0x8E44
#define GL_TEXTURE_SWIZZLE_A 0x8E45
#endif
#ifndef GL_CLAMP_TO_EDGE
#define GL_CLAMP_TO_EDGE 0x812F
#endif
#ifndef GL_CONTEXT_PROFILE_MASK
#define GL_CONTEXT_PROFILE_MASK 0x9126
#define GL_CONTEXT_CORE_PROFILE_BIT 0x00000001
#endif

// Whether the context in use is a core profile one: no fixed pipeline, no luminance formats, no GL_CLAMP
static bool TheContextIsCore()
{
	GLint mask = 0;

	glGetIntegerv(GL_CONTEXT_PROFILE_MASK, &mask);
	return glGetError() == GL_NO_ERROR && (mask & GL_CONTEXT_CORE_PROFILE_BIT) != 0;
}

// What the Windows OpenGL window asks of the game (the game's own window, and its log)
HWND hWndMain = NULL;
void LogString(const std::string &) {}
void LogErrorString(const std::string &) {}
// The renderer remembers what it has bound (render_gl_binds.h); this test draws nothing, so it has nothing to forget
void RenderGL_ForgetTheBinds() {}
void RenderGL_NoteStageZeroPicture(unsigned int) {}

static int checksRun = 0;
static int checksFailed = 0;

static void Check(bool passed, const std::string &what)
{
	checksRun++;
	printf("  %s  %s\n", passed ? "ok    " : "FAILED", what.c_str());

	if (!passed)
	{
		checksFailed++;
	}
}

// A window that is never shown, with the game's own context on it (platform_gl_win32.cpp: a core profile 3.3 one)
struct TestContext
{
	bool ready;

	TestContext() : ready(false)
	{
		hWndMain = CreateWindowExA(0, "STATIC", "gl_picture_test", WS_POPUP, 0, 0, 64, 64, NULL, NULL, GetModuleHandleA(NULL), NULL);
		ready = hWndMain != NULL && gl_machine::MakeContext();
	}

	~TestContext()
	{
		PlatformGL_FreeContext();

		if (hWndMain)
		{
			DestroyWindow(hWndMain);
		}
	}
};

// What OpenGL holds of a picture's copy, as RGBA bytes (or grey, for 8 bits)
static std::vector<uint8_t> ReadBack(GLPicture *picture, int level, int width, int height, bool grey)
{
	std::vector<uint8_t> bytes((size_t)width * height * (grey ? 1 : 4), 0xEE);

	glBindTexture(GL_TEXTURE_2D, GLPicture_Name(picture));
	glPixelStorei(GL_PACK_ALIGNMENT, 1);
	glGetTexImage(GL_TEXTURE_2D, level, grey ? GL_RED : GL_RGBA, GL_UNSIGNED_BYTE, &bytes[0]);
	return bytes;
}

static uint8_t Pattern(uint32_t x, uint32_t y, uint32_t channel, uint32_t seed)
{
	return (uint8_t)((x * 7 + y * 13 + channel * 29 + seed * 53 + 5) & 0xFF);
}

int main()
{
	printf("The OpenGL renderer's pictures\n");

	TestContext context;

	// A machine whose own OpenGL is below 3.0 (GitHub's Windows runners have no graphics card) cannot give the game's core 3.3 context, and every check here draws into one: the test
	// says so in one line and does not fail: ONLY when the context was refused AND the machine's own OpenGL says it is below 3.0 (tests/gl_machine/gl_machine.h). Anything else
	// that fails still fails, and on a machine that gives the context every check runs.
	{
		std::string machine;

		if (!context.ready && gl_machine::MachineHasNoOpenGL3(hWndMain, &machine))
		{
			gl_machine::SayNotRun(machine);
			printf("%d checks, %d failed\n", checksRun, checksFailed);
			return gl_machine::ExitCode(checksFailed);
		}
	}

	Check(context.ready, "an OpenGL context on a window that is never shown");

	if (!context.ready)
	{
		printf("%d checks, %d failed\n", checksRun, checksFailed);
		return 1;
	}

	Check(TheContextIsCore(), "and it is a core profile context: no fixed pipeline, no luminance formats, no GL_CLAMP");
	printf("  (OpenGL %s on %s)\n", (const char *)glGetString(GL_VERSION), (const char *)glGetString(GL_RENDERER));

	std::string why;

	// 32 bits, a power of two: the bytes written in blue, green, red, alpha come back as red, green, blue, alpha
	{
		GLPicture *const picture = GLPicture_Make(64, 32, 32, 1, false, &why);

		Check(picture != 0, "a 64 x 32 picture at 32 bits is made");
		Check(picture && GLPicture_RealWidth(picture) == 64 && GLPicture_RealHeight(picture) == 32, "and it is as big as asked, as 64 and 32 are powers of two");
		Check(picture && GLPicture_Name(picture) != 0 && glIsTexture(GLPicture_Name(picture)), "and OpenGL has a texture for it");

		uint8_t *data = 0;
		uint32_t pitch = 0;

		Check(picture && GLPicture_Lock(picture, 0, &data, &pitch) && pitch == 64 * 4, "locked, it gives its bytes and 4 bytes a pixel for a row");
		uint8_t *again = (uint8_t *)1;
		uint32_t pitchAgain = 1;

		Check(picture && !GLPicture_Lock(picture, 0, &again, &pitchAgain) && again == 0 && pitchAgain == 0, "locked twice, the second is refused and gives nothing");

		for (uint32_t y = 0; y < 32 && data; y++)
		{
			for (uint32_t x = 0; x < 64; x++)
			{
				for (uint32_t channel = 0; channel < 4; channel++)
				{
					data[y * pitch + x * 4 + channel] = Pattern(x, y, channel, 1);
				}
			}
		}

		Check(picture && GLPicture_Unlock(picture, 0), "unlocked, it is sent");
		Check(picture && !GLPicture_Unlock(picture, 0), "unlocked twice, the second is refused");

		std::vector<uint8_t> const back = ReadBack(picture, 0, 64, 32, false);
		bool same = back.size() == 64 * 32 * 4;

		for (uint32_t y = 0; y < 32 && same; y++)
		{
			for (uint32_t x = 0; x < 64 && same; x++)
			{
				// written as blue, green, red, alpha (channels 0 to 3), read as red, green, blue, alpha
				same = back[(y * 64 + x) * 4] == Pattern(x, y, 2, 1) && back[(y * 64 + x) * 4 + 1] == Pattern(x, y, 1, 1) &&
					back[(y * 64 + x) * 4 + 2] == Pattern(x, y, 0, 1) && back[(y * 64 + x) * 4 + 3] == Pattern(x, y, 3, 1);

				if (!same)
				{
					printf("  first difference at %u,%u: OpenGL has %02X %02X %02X %02X, the game wrote (blue green red alpha) %02X %02X %02X %02X\n", x, y, back[(y * 64 + x) * 4], back[(y * 64 + x) * 4 + 1], back[(y * 64 + x) * 4 + 2], back[(y * 64 + x) * 4 + 3], Pattern(x, y, 0, 1), Pattern(x, y, 1, 1), Pattern(x, y, 2, 1), Pattern(x, y, 3, 1));
				}
			}
		}

		Check(same, "and every byte of OpenGL's texture is the game's, with red and blue where OpenGL has them (4096 pixels)");

		GLuint const name = GLPicture_Name(picture);

		GLPicture_Free(picture);
		Check(!glIsTexture(name), "let go, OpenGL has no texture of it");
		GLPicture_Free(0);
		Check(true, "letting go of nothing is safe");
	}

	// a size that is not a power of two: made at the next one, written in what was asked, and the rest of it is zero
	{
		GLPicture *const picture = GLPicture_Make(100, 50, 32, 1, false, &why);

		Check(picture && GLPicture_RealWidth(picture) == 128 && GLPicture_RealHeight(picture) == 64, "a 100 x 50 picture is made 128 x 64");

		uint8_t *data = 0;
		uint32_t pitch = 0;
		bool locked = picture && GLPicture_Lock(picture, 0, &data, &pitch);

		Check(locked && pitch == 128 * 4, "and its rows are 128 pixels apart");

		for (uint32_t y = 0; y < 50 && locked; y++)
		{
			for (uint32_t x = 0; x < 100; x++)
			{
				for (uint32_t channel = 0; channel < 4; channel++)
				{
					data[y * pitch + x * 4 + channel] = Pattern(x, y, channel, 2);
				}
			}
		}

		Check(locked && GLPicture_Unlock(picture, 0), "written and sent");

		std::vector<uint8_t> const back = ReadBack(picture, 0, 128, 64, false);
		bool inside = back.size() == 128 * 64 * 4;
		bool outside = inside;

		for (uint32_t y = 0; y < 64 && inside; y++)
		{
			for (uint32_t x = 0; x < 128; x++)
			{
				if (x < 100 && y < 50)
				{
					inside = inside && back[(y * 128 + x) * 4] == Pattern(x, y, 2, 2) && back[(y * 128 + x) * 4 + 3] == Pattern(x, y, 3, 2);
				}
				else
				{
					outside = outside && back[(y * 128 + x) * 4] == 0 && back[(y * 128 + x) * 4 + 1] == 0 && back[(y * 128 + x) * 4 + 2] == 0 && back[(y * 128 + x) * 4 + 3] == 0;
				}
			}
		}

		Check(inside, "what was written is what OpenGL holds");
		Check(outside, "and the rest of the 128 x 64 is zero");
		GLPicture_Free(picture);
	}

	// 16 bits: alpha 1, red 5, green 5, blue 5, each spread over 8 bits
	{
		GLPicture *const picture = GLPicture_Make(16, 16, 16, 1, false, &why);
		uint8_t *data = 0;
		uint32_t pitch = 0;
		bool locked = picture && GLPicture_Lock(picture, 0, &data, &pitch);

		Check(locked && pitch == 16 * 2, "a 16 x 16 picture at 16 bits has 2 bytes a pixel");

		for (uint32_t y = 0; y < 16 && locked; y++)
		{
			for (uint32_t x = 0; x < 16; x++)
			{
				uint16_t const value = (uint16_t)(((x & 1) << 15) | ((x * 2 & 31) << 10) | ((y * 2 & 31) << 5) | ((x + y) & 31));

				data[y * pitch + x * 2] = (uint8_t)(value & 0xFF);
				data[y * pitch + x * 2 + 1] = (uint8_t)(value >> 8);
			}
		}

		Check(locked && GLPicture_Unlock(picture, 0), "written and sent");

		std::vector<uint8_t> const back = ReadBack(picture, 0, 16, 16, false);
		bool same = back.size() == 16 * 16 * 4;

		for (uint32_t y = 0; y < 16 && same; y++)
		{
			for (uint32_t x = 0; x < 16 && same; x++)
			{
				uint32_t const red = x * 2 & 31, green = y * 2 & 31, blue = (x + y) & 31;
				uint8_t const *const pixel = &back[(y * 16 + x) * 4];

				same = pixel[0] == ((red << 3) | (red >> 2)) && pixel[1] == ((green << 3) | (green >> 2)) && pixel[2] == ((blue << 3) | (blue >> 2)) && pixel[3] == ((x & 1) ? 255 : 0);
			}
		}

		Check(same, "the 5-bit colours are spread over 8 bits and the one alpha bit is 0 or 255 (256 pixels)");
		GLPicture_Free(picture);
	}

	// 8 bits: one grey, as it was
	{
		GLPicture *const picture = GLPicture_Make(32, 8, 8, 1, false, &why);
		uint8_t *data = 0;
		uint32_t pitch = 0;
		bool locked = picture && GLPicture_Lock(picture, 0, &data, &pitch);

		Check(locked && pitch == 32, "a 32 x 8 picture at 8 bits has a byte a pixel");

		for (uint32_t y = 0; y < 8 && locked; y++)
		{
			for (uint32_t x = 0; x < 32; x++)
			{
				data[y * pitch + x] = Pattern(x, y, 0, 3);
			}
		}

		Check(locked && GLPicture_Unlock(picture, 0), "written and sent");

		std::vector<uint8_t> const back = ReadBack(picture, 0, 32, 8, true);
		bool same = back.size() == 32 * 8;

		for (uint32_t y = 0; y < 8 && same; y++)
		{
			for (uint32_t x = 0; x < 32 && same; x++)
			{
				same = back[y * 32 + x] == Pattern(x, y, 0, 3);
			}
		}

		Check(same, "every grey is as it was (256 pixels)");

		GLint swizzle[4] = { 0, 0, 0, 0 };

		glBindTexture(GL_TEXTURE_2D, GLPicture_Name(picture));
		glGetTexParameteriv(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_R, &swizzle[0]);
		glGetTexParameteriv(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_G, &swizzle[1]);
		glGetTexParameteriv(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_B, &swizzle[2]);
		glGetTexParameteriv(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_A, &swizzle[3]);
		Check(swizzle[0] == GL_RED && swizzle[1] == GL_RED && swizzle[2] == GL_RED && swizzle[3] == GL_ONE, "and it is sampled as grey in red, green and blue and fully opaque (the swizzle a core context needs for one grey)");
		GLPicture_Free(picture);
	}

	// a picture written again (a film's frame, every frame): the new bytes replace the old, the picture keeps its OpenGL texture (it is filled, not made again), and
	// a copy that was only read (unlocked as not changed) sends nothing
	{
		GLPicture *const picture = GLPicture_Make(64, 32, 32, 1, false, &why);
		bool wroteBoth = picture != 0;
		GLuint name = 0;

		for (uint32_t seed = 21; seed <= 22 && picture; seed++)
		{
			uint8_t *data = 0;
			uint32_t pitch = 0;

			wroteBoth = wroteBoth && GLPicture_Lock(picture, 0, &data, &pitch);

			for (uint32_t y = 0; y < 32 && wroteBoth; y++)
			{
				for (uint32_t x = 0; x < 64; x++)
				{
					for (uint32_t channel = 0; channel < 4; channel++)
					{
						data[y * pitch + x * 4 + channel] = Pattern(x, y, channel, seed);
					}
				}
			}

			wroteBoth = wroteBoth && GLPicture_Unlock(picture, 0);

			if (seed == 21)
			{
				name = GLPicture_Name(picture);
			}
		}

		Check(wroteBoth, "a picture written twice is sent both times");
		Check(picture && GLPicture_Name(picture) == name && glIsTexture(name), "and it is still the same OpenGL texture");

		std::vector<uint8_t> back = ReadBack(picture, 0, 64, 32, false);
		bool latest = back.size() == 64 * 32 * 4;

		for (uint32_t y = 0; y < 32 && latest; y++)
		{
			for (uint32_t x = 0; x < 64 && latest; x++)
			{
				latest = back[(y * 64 + x) * 4] == Pattern(x, y, 2, 22) && back[(y * 64 + x) * 4 + 1] == Pattern(x, y, 1, 22) &&
					back[(y * 64 + x) * 4 + 2] == Pattern(x, y, 0, 22) && back[(y * 64 + x) * 4 + 3] == Pattern(x, y, 3, 22);
			}
		}

		Check(latest, "and every byte OpenGL holds is the second writing's (2048 pixels)");

		// locked and let go as not changed: whatever is in the game's bytes is not sent
		uint8_t *data = 0;
		uint32_t pitch = 0;
		bool read = picture && GLPicture_Lock(picture, 0, &data, &pitch);

		if (read)
		{
			data[0] = (uint8_t)(data[0] ^ 0xFF);
		}

		Check(read && GLPicture_Unlock(picture, 0, false), "a copy only read is let go");
		back = ReadBack(picture, 0, 64, 32, false);
		Check(back.size() == 64 * 32 * 4 && back[2] == Pattern(0, 0, 0, 22), "and nothing was sent for it: OpenGL still has the second writing");
		Check(picture && !GLPicture_Unlock(picture, 0, false), "and it can't be let go twice");
		GLPicture_Free(picture);
	}

	// smaller copies: each one its own
	{
		GLPicture *const picture = GLPicture_Make(32, 32, 32, 6, true, &why);

		Check(picture && GLPicture_Levels(picture) == 6, "a 32 x 32 picture with 6 copies (32, 16, 8, 4, 2, 1) is made");

		bool wrote = picture != 0;

		for (uint32_t level = 0; level < 6 && picture; level++)
		{
			uint8_t *data = 0;
			uint32_t pitch = 0;
			uint32_t const side = 32 >> level;

			wrote = wrote && GLPicture_Lock(picture, level, &data, &pitch) && pitch == side * 4;

			for (uint32_t y = 0; y < side && wrote; y++)
			{
				for (uint32_t x = 0; x < side; x++)
				{
					for (uint32_t channel = 0; channel < 4; channel++)
					{
						data[y * pitch + x * 4 + channel] = Pattern(x, y, channel, 10 + level);
					}
				}
			}

			wrote = wrote && GLPicture_Unlock(picture, level);
		}

		Check(wrote, "each copy is locked, written and sent");

		bool same = picture != 0;

		for (uint32_t level = 0; level < 6 && picture; level++)
		{
			uint32_t const side = 32 >> level;
			std::vector<uint8_t> const back = ReadBack(picture, (int)level, (int)side, (int)side, false);

			same = same && back.size() == side * side * 4;

			for (uint32_t y = 0; y < side && same; y++)
			{
				for (uint32_t x = 0; x < side && same; x++)
				{
					same = back[(y * side + x) * 4] == Pattern(x, y, 2, 10 + level) && back[(y * side + x) * 4 + 3] == Pattern(x, y, 3, 10 + level);
				}
			}
		}

		Check(same, "and every copy is the one that was written to it");

		uint8_t *data = 0;
		uint32_t pitch = 0;

		Check(picture && !GLPicture_Lock(picture, 6, &data, &pitch) && data == 0 && pitch == 0, "a copy it hasn't is refused");
		Check(picture && !GLPicture_Unlock(picture, 3), "and an unlock of a copy that wasn't locked");
		GLPicture_Free(picture);
	}

	// a size that has no copies of the kind asked for
	Check(GLPicture_Make(100, 50, 32, 4, true, &why) == 0 && !why.empty(), "a size that isn't a power of two is refused where its copies are written as they are: " + why);

	// what a level file can say, refused, with nothing left on the card
	{
		struct Case { uint32_t width, height, bits, levels; const char *what; };
		Case const cases[] =
		{
			{ 0, 16, 32, 1, "no width" },
			{ 16, 0, 32, 1, "no height" },
			{ 16385, 16, 32, 1, "a width past the most" },
			{ 16, 16385, 32, 1, "a height past the most" },
			{ 0xFFFFFFFFu, 0xFFFFFFFFu, 32, 1, "the largest numbers there are" },
			{ 16, 16, 24, 1, "24 bits a pixel" },
			{ 16, 16, 0, 1, "0 bits a pixel" },
			{ 16, 16, 64, 1, "64 bits a pixel" },
			{ 16, 16, 32, 0, "no copies" },
			{ 16, 16, 32, 16, "16 copies" },
			{ 16, 16, 32, 6, "more copies than a 16 x 16 picture has" },
			{ 16384, 16384, 32, 1, "a picture that would take 1 GB" },
		};

		bool allRefused = true;

		for (size_t at = 0; at < sizeof(cases) / sizeof(cases[0]); at++)
		{
			std::string reason;
			GLPicture *const made = GLPicture_Make(cases[at].width, cases[at].height, cases[at].bits, cases[at].levels, false, &reason);
			bool const refused = made == 0 && !reason.empty();

			if (made)
			{
				GLPicture_Free(made);
			}

			Check(refused, std::string(cases[at].what) + " is refused, with a reason" + (refused ? ": " + reason : std::string()));
			allRefused = allRefused && refused;
		}

		Check(allRefused, "none of them made anything");
		Check(glGetError() == GL_NO_ERROR, "and OpenGL has no error left over");
	}

	// no pointers: nothing to ask of nothing
	{
		uint8_t *data = (uint8_t *)1;
		uint32_t pitch = 1;

		Check(!GLPicture_Lock(0, 0, &data, &pitch) && data == 0 && pitch == 0, "locking no picture gives nothing");
		Check(!GLPicture_Unlock(0, 0), "unlocking no picture gives nothing");
		Check(GLPicture_Name(0) == 0 && GLPicture_RealWidth(0) == 0 && GLPicture_Levels(0) == 0, "asking of no picture gives 0");
	}

	printf("%d checks, %d failed\n", checksRun, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
