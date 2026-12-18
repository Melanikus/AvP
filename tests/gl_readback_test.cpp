// The test of reading back the frame OpenGL has drawn, for a film. Written 2026-12-15 for the AvP port.
//
// WHAT IT'S FOR: the Linux game films itself by reading each frame from the window's back buffer with glReadPixels (avpx/renderer/opengl/platform_gl_readback.cpp) and handing it
// to the film writer as the writer wants it: blue, green, red, one byte, the top row first. OpenGL's rows run from the bottom and its pixels are red, green, blue,
// so a read that isn't turned over, or whose colours aren't swapped, makes a film that is upside down or the wrong colours. This draws a window's back buffer in
// known colours (red at the top, blue at the bottom, a green box in a corner) on a window that is never shown, reads it, and checks every one of those places. It
// also checks that a read of the wrong size, with no context and with nowhere to put it is refused and writes nothing.
//
// It needs OpenGL 1.1 only (the window's own context, made by avpx/platform/windows/platform_gl_win32.cpp, the same call the game's window makes) and no game files.
#include <windows.h>
#include <GL/gl.h>

#include "platform_gl.h"
#include "platform_gl_readback.h"
#include "gl_machine.h"   // NOT RUN on a machine with no OpenGL 3

#include <stdio.h>
#include <string>
#include <vector>

// What the Windows OpenGL window asks of the game (the game's own window, and its log)
HWND hWndMain = NULL;
void LogString(const std::string &) {}
void LogErrorString(const std::string &) {}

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

int main()
{
	printf("Reading back the frame OpenGL has drawn\n");

	int const width = 128;
	int const height = 96;

	hWndMain = CreateWindowExA(0, "STATIC", "gl_readback_test", WS_POPUP, 0, 0, width, height, NULL, NULL, GetModuleHandleA(NULL), NULL);

	Check(hWndMain != NULL, "a window that is never shown");
	// A machine whose own OpenGL is below 3.0 (GitHub's Windows runners have no graphics card) cannot give the game's core 3.3 context. The checks that need one are not run, and the
	// test says so in one line and does not fail: ONLY when the context was refused AND the machine's own OpenGL says it is below 3.0 (tests/gl_machine/gl_machine.h). Anything else
	// that fails still fails, and on a machine that gives the context every check runs.
	bool const made = gl_machine::MakeContext();
	std::string machine;
	bool const noOpenGL3 = !made && gl_machine::MachineHasNoOpenGL3(hWndMain, &machine);
	int desktopWidth = -7;
	int desktopHeight = -7;
	int onlyWidth = -7;

	if (!noOpenGL3)
	{
		Check(made, "the game's call makes an OpenGL context on it");
		Check(TheContextIsCore(), "and it is a core profile context");
		Check(std::string(PlatformGL_Describe()).find("OpenGL 3.") == 0 && std::string(PlatformGL_Describe()).find(" core: ") != std::string::npos && PlatformGL_WhyNot()[0] == 0, "it describes itself in a line for the log (OpenGL 3.x core: the card), and has no complaint");

		int windowWidth = 0;
		int windowHeight = 0;

		Check(PlatformGL_Size(&windowWidth, &windowHeight) && windowWidth == width && windowHeight == height, "and says the window is 128 x 96");

		Check(PlatformGL_DesktopSize(&desktopWidth, &desktopHeight) && desktopWidth == GetSystemMetrics(SM_CXSCREEN) && desktopHeight == GetSystemMetrics(SM_CYSCREEN), "the desktop size is the main screen's, " + std::to_string(desktopWidth) + " x " + std::to_string(desktopHeight));
		Check(desktopWidth >= 1 && desktopWidth <= 16384 && desktopHeight >= 1 && desktopHeight <= 16384, "and it is a size a screen can have (1 to 16384 a side)");
	}

	Check(!PlatformGL_DesktopSize(&onlyWidth, 0) && !PlatformGL_DesktopSize(0, &onlyWidth) && onlyWidth == -7, "with nowhere to put one of the two numbers, it is refused and writes nothing");

	if (!noOpenGL3)
	{
		std::vector<uint8_t> frame((size_t)width * height * 4, 0xEE);

		// red at the top (OpenGL's y runs up), blue at the bottom, a green box in the top right
		glEnable(GL_SCISSOR_TEST);
		glScissor(0, height / 2, width, height / 2);
		glClearColor(1.0f, 0.0f, 0.0f, 1.0f);
		glClear(GL_COLOR_BUFFER_BIT);
		glScissor(0, 0, width, height / 2);
		glClearColor(0.0f, 0.0f, 1.0f, 1.0f);
		glClear(GL_COLOR_BUFFER_BIT);
		glScissor(width - 20, height - 20, 16, 16);
		glClearColor(0.0f, 1.0f, 0.0f, 1.0f);
		glClear(GL_COLOR_BUFFER_BIT);
		glDisable(GL_SCISSOR_TEST);

		Check(PlatformGL_ReadFrame(width, height, &frame[0]), "the frame is read");

		// the game's order: blue, green, red, one byte (255), the top row first
		auto pixel = [&](int x, int y) { return &frame[((size_t)y * width + x) * 4]; };

		Check(pixel(10, 10)[0] == 0 && pixel(10, 10)[1] == 0 && pixel(10, 10)[2] == 255, "the top left is red (blue 0, green 0, red 255): the top row is first");
		Check(pixel(10, height - 10)[0] == 255 && pixel(10, height - 10)[1] == 0 && pixel(10, height - 10)[2] == 0, "the bottom left is blue (blue 255, green 0, red 0)");
		Check(pixel(width - 12, 12)[0] == 0 && pixel(width - 12, 12)[1] == 255 && pixel(width - 12, 12)[2] == 0, "the green box is in the top right, where it was drawn");
		Check(pixel(width - 12, height - 12)[0] == 255 && pixel(width - 12, height - 12)[2] == 0, "and not in the bottom right");

		bool alphaIsFull = true;
		bool halvesAreRight = true;

		for (int y = 0; y < height; y++)
		{
			for (int x = 0; x < width; x++)
			{
				const uint8_t *const at = pixel(x, y);
				bool const box = x >= width - 20 && x < width - 4 && y >= 4 && y < 20;

				alphaIsFull = alphaIsFull && at[3] == 255;

				if (!box)
				{
					halvesAreRight = halvesAreRight && (y < height / 2 ? (at[0] == 0 && at[1] == 0 && at[2] == 255) : (at[0] == 255 && at[1] == 0 && at[2] == 0));
				}
			}
		}

		Check(alphaIsFull, "the unused byte is 255 in all 12288 pixels");
		Check(halvesAreRight, "and every pixel outside the box is red in the top half and blue in the bottom half (12288 pixels)");
	}

	// what a read refuses
	std::vector<uint8_t> untouched((size_t)width * height * 4, 0xEE);

	Check(!PlatformGL_ReadFrame(width + 2, height, &untouched[0]) && untouched[0] == 0xEE, "a read of a size that isn't the window's is refused, and writes nothing");
	Check(!PlatformGL_ReadFrame(width, height, 0), "a read with nowhere to put it is refused");
	Check(!PlatformGL_ReadFrame(0, 0, &untouched[0]) && !PlatformGL_ReadFrame(-4, height, &untouched[0]), "and one of no size, or a size below nothing");

	PlatformGL_FreeContext();
	Check(PlatformGL_Describe()[0] == 0, "let go, it describes nothing");
	desktopWidth = -7;
	desktopHeight = -7;
	Check(!PlatformGL_DesktopSize(&desktopWidth, &desktopHeight) && desktopWidth == -7 && desktopHeight == -7, "let go, there is no desktop size to give, and nothing is written");

	// no window: refused, with the why
	HWND const window = hWndMain;

	hWndMain = NULL;
	Check(!PlatformGL_MakeContext() && PlatformGL_WhyNot()[0] != 0 && !PlatformGL_IsReady(), "with no window, a context is refused, and the why is kept: " + std::string(PlatformGL_WhyNot()));
	hWndMain = window;
	Check(!PlatformGL_Asked(), "-rendergl is not asked for until the launch word says so");
	PlatformGL_Ask();
	Check(PlatformGL_Asked(), "and then it is");
	Check(!PlatformGL_IsReady() && !PlatformGL_ReadFrame(width, height, &untouched[0]) && untouched[0] == 0xEE, "with the context let go there is nothing to read, and nothing is written");

	if (hWndMain)
	{
		DestroyWindow(hWndMain);
	}

	if (noOpenGL3)
	{
		gl_machine::SayNotRun(machine);
	}

	printf("%d checks, %d failed\n", checksRun, checksFailed);
	return gl_machine::ExitCode(checksFailed);
}
