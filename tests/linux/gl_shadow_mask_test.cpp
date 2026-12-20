// gl_shadow_mask_test.cpp: tries avpx/renderer/opengl/render_gl_shadow_mask.cpp against the things a broken or hostile machine hands it. Written 2026-12-15 for the AvP port (the hostile-input tests of the OpenGL
// shadow mask).
//
// NO WINDOW, NO CARD, NO X SERVER. The window's size (PlatformGL_Size), the card's pictures (GLTarget_Create..., Bind, Release ...) and the three OpenGL calls the file makes (the scissor test) are FAKES
// in this file, so each answer the real ones could give, the bad ones too, is one line here, and the test can count what the file did with it. render_gl_shadow_mask.cpp itself is the real file.
//
// EACH CHECK NAMES THE REAL INPUT IT STANDS FOR:
//   no window yet                    the renderer asks for the mask before the context is made (a run starting up; a card lost and not yet made again)
//   a window of no size              PlatformGL_Size says 0 x 0, 640 x 0, 0 x 480, or negative: a minimised window, an X11 ConfigureNotify with a size of 0
//   the first frame, and the second  the ordinary case: one mask at the screen's size, made once, the world's depth copied in and the mask emptied each frame, the scissor left as found
//   the window is resized            another size: the old mask is given back, once, and a new one made
//   the card won't make a mask       a size over the card's most (a 20000 x 20000 window), or no memory left: the shadows take the flat route, said once in the log, and the card is not asked again
//                                    every frame
//   the card made no mask, then the window changes size (or is given back with the renderer): the mask is tried again, as the file's comment says
//   the world's depth won't copy     no depth to test the prisms against: the frame has no mask, the screen stays bound, nothing is cleared, the mask is not lost
//   the card won't bind the mask     a framebuffer that is not complete
//   a run with no screen             -renderheadless: nothing is asked of the card at all
//   the screen's own picture         DrawInto(false) binds the screen; DrawInto(true) with no mask says no and binds nothing
//   emptying under a scissor         a flare's mask is emptied whole whatever the scissor, and the scissor is as it was after
//   giving back, twice               Release twice releases nothing twice; a released mask is gone for DrawInto and Empty; the next Begin makes a new one
//   the card lacks a function        (second run, "missing") the scissor test's own call is not there: no mask, nothing asked of the card
//   the flare's grey                 GLShadowMask_FlareGrey: an amount that is below 0, above 1, not a number, or infinite, and the ones in between rounded up
// Prints "N ok, M failed". Needs no DISPLAY.

#include "render_gl_shadow_mask.h"
#include "platform_gl.h"
#include "render_tripwire.h"
#include "logstring.h"

#include <GL/glcorearb.h>

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits>
#include <string>
#include <vector>

static int passed = 0;
static int failed = 0;

static void Check(const char *name, bool held, long long a = 0, long long b = 0)
{
	if (getenv("AVP_TEST_TRACE"))
	{
		printf("  %s  %s\n", held ? "ok    " : "FAILED", name);   // AVP_TEST_TRACE=1 says every check, so that a crash shows where it was
	}

	if (held)
	{
		passed++;
	}
	else
	{
		failed++;
		printf("  FAILED  %s   (%lld, %lld)\n", name, a, b);
	}
}

// ---- the game's log
static std::vector<std::string> logged;

void LogString(const std::string &line)
{
	logged.push_back(line);
}

static int LoggedLinesWith(const char *words)
{
	int count = 0;

	for (size_t i = 0; i < logged.size(); i++)
	{
		count += logged[i].find(words) != std::string::npos ? 1 : 0;
	}

	return count;
}

// ---- a run with no screen
bool Headless = false;
bool HeadlessControl = false;

// ---- the window: its size, whether it is there, and what the card's functions the file looks up are
static bool contextReady = false;
static bool sizeKnown = false;
static int windowWidth = 0;
static int windowHeight = 0;
static const char *withheldFunction = "";   // the name of a function the card "lacks"

static bool scissorOn = false;
static int enableCalls = 0;
static int disableCalls = 0;

static GLboolean FakeIsEnabled(GLenum what)
{
	return (what == GL_SCISSOR_TEST && scissorOn) ? GL_TRUE : GL_FALSE;
}

static void FakeEnable(GLenum what)
{
	enableCalls++;
	scissorOn = what == GL_SCISSOR_TEST ? true : scissorOn;
}

static void FakeDisable(GLenum what)
{
	disableCalls++;
	scissorOn = what == GL_SCISSOR_TEST ? false : scissorOn;
}

bool PlatformGL_IsReady(void)
{
	return contextReady;
}

bool PlatformGL_Size(int *width, int *height)
{
	if (!sizeKnown || !width || !height)
	{
		return false;
	}

	*width = windowWidth;
	*height = windowHeight;
	return true;
}

void *PlatformGL_ProcAddress(const char *name)
{
	if (strcmp(name, withheldFunction) == 0)
	{
		return NULL;
	}

	if (strcmp(name, "glIsEnabled") == 0)
	{
		return reinterpret_cast<void *>(&FakeIsEnabled);
	}

	if (strcmp(name, "glEnable") == 0)
	{
		return reinterpret_cast<void *>(&FakeEnable);
	}

	if (strcmp(name, "glDisable") == 0)
	{
		return reinterpret_cast<void *>(&FakeDisable);
	}

	return NULL;
}

// ---- the card's pictures: made at a size, with a most side the card takes, released, bound, copied into, cleared
static const int kCardsMostSide = 16384;   // as render_gl_targets.cpp's own most
static int nextTarget = 100;
static std::vector<int> made;              // the pictures made and not given back
static int createCalls = 0;
static int lastCreateWidth = 0;
static int lastCreateHeight = 0;
static bool cardRefuses = false;
static int badReleases = 0;                // a release of a picture that is not there (twice, or never made)
static int releasedNothing = 0;            // a release of 0: harmless, and counted
static int releaseCalls = 0;
static bool depthCopyWorks = true;
static int copyCalls = 0;
static int lastCopyTarget = 0;
static int copyFromCalls = 0;   // GLTarget_CopyDepth: the depth from a target that holds it already
static int lastCopyFrom = 0;
static bool bindWorks = true;
static int bindCalls = 0;
static int bound = 0;                      // 0 is the screen
static int clearCalls = 0;
static int clearedTarget = 0;
static int clearedOutput = -1;
static float clearedValues[4] = { -1, -1, -1, -1 };
static bool scissorWhenCleared = false;

static bool IsMade(int id)
{
	for (size_t i = 0; i < made.size(); i++)
	{
		if (made[i] == id)
		{
			return true;
		}
	}

	return false;
}

GLTargetId GLTarget_CreateShadowMask(int width, int height)
{
	createCalls++;
	lastCreateWidth = width;
	lastCreateHeight = height;

	if (cardRefuses || width < 1 || height < 1 || width > kCardsMostSide || height > kCardsMostSide)
	{
		return 0;
	}

	made.push_back(nextTarget);
	return nextTarget++;
}

void GLTarget_Release(GLTargetId id)
{
	releaseCalls++;

	if (id == 0)
	{
		releasedNothing++;
		return;
	}

	for (size_t i = 0; i < made.size(); i++)
	{
		if (made[i] == id)
		{
			made.erase(made.begin() + (long)i);

			if (bound == id)
			{
				bound = 0;
			}

			return;
		}
	}

	badReleases++;
}

bool GLTarget_Bind(GLTargetId id)
{
	bindCalls++;

	if (!bindWorks || !IsMade(id))
	{
		return false;
	}

	bound = id;
	return true;
}

void GLTarget_BindScreen(void)
{
	bound = 0;
}

// The level editor's box: after the screen is bound the view's own viewport is put back (render_gl_screen.cpp makes it; the shadow mask calls it). Not linked here, so it is stood in, and COUNTED
static int viewportCalls = 0;

void RenderGL_ApplyTheScreenViewport()
{
	viewportCalls++;
}

bool GLTarget_CopyWorldDepth(GLTargetId id)
{
	copyCalls++;
	lastCopyTarget = id;
	return depthCopyWorks && IsMade(id);
}

bool GLTarget_CopyDepth(GLTargetId from, GLTargetId to)
{
	copyFromCalls++;
	lastCopyFrom = from;
	lastCopyTarget = to;
	return depthCopyWorks && IsMade(to);
}

bool GLTarget_ClearColour(GLTargetId id, int output, float red, float green, float blue, float alpha)
{
	clearCalls++;
	clearedTarget = id;
	clearedOutput = output;
	clearedValues[0] = red;
	clearedValues[1] = green;
	clearedValues[2] = blue;
	clearedValues[3] = alpha;
	scissorWhenCleared = scissorOn;
	return IsMade(id);
}

// ---- the window's size, in one line
static void WindowIs(int width, int height)
{
	sizeKnown = true;
	windowWidth = width;
	windowHeight = height;
}

static const float kNaN = std::numeric_limits<float>::quiet_NaN();
static const float kInfinity = std::numeric_limits<float>::infinity();

static void TryTheFlareGrey()
{
	// the amounts in between are rounded up, so that every position of a flare together reach all the way
	Check("a flare amount of 0 paints nothing", GLShadowMask_FlareGrey(0.0f) == 0);
	Check("a flare amount of 1 paints all of it", GLShadowMask_FlareGrey(1.0f) == 255);
	Check("a flare amount of a half is 128 of 255, rounded up", GLShadowMask_FlareGrey(0.5f) == 128, GLShadowMask_FlareGrey(0.5f));
	Check("a flare amount of 1 in 255 is 1", GLShadowMask_FlareGrey(1.0f / 255.0f) == 1, GLShadowMask_FlareGrey(1.0f / 255.0f));
	Check("a flare amount too small to count still paints 1: the flare has not gone", GLShadowMask_FlareGrey(1.0e-30f) == 1, GLShadowMask_FlareGrey(1.0e-30f));
	Check("a flare amount of just under 1 is 255", GLShadowMask_FlareGrey(0.9999999f) == 255, GLShadowMask_FlareGrey(0.9999999f));

	// what a flare of no range or a light with a bad number can make
	Check("a flare amount below 0 paints nothing", GLShadowMask_FlareGrey(-0.5f) == 0);
	Check("a flare amount of -infinity paints nothing", GLShadowMask_FlareGrey(-kInfinity) == 0);
	Check("a flare amount that is not a number (0 / 0) paints nothing", GLShadowMask_FlareGrey(kNaN) == 0, GLShadowMask_FlareGrey(kNaN));
	Check("a flare amount above 1 paints all of it", GLShadowMask_FlareGrey(7.5f) == 255);
	Check("a flare amount of +infinity paints all of it", GLShadowMask_FlareGrey(kInfinity) == 255);
	Check("a flare amount of the biggest number there is paints all of it", GLShadowMask_FlareGrey(3.4e38f) == 255);

	// every amount from 0 to 1 gives a grey that never goes down as the amount goes up
	uint32_t last = 0;
	bool never_down = true;

	for (int step = 0; step <= 100000; step++)
	{
		uint32_t const grey = GLShadowMask_FlareGrey((float)step / 100000.0f);

		never_down = never_down && grey >= last && grey <= 255;
		last = grey;
	}

	Check("the grey never goes down as the amount goes up, and never past 255", never_down);
}

// The card lacks the scissor test's own call (a second run of this program, because the file looks its functions up once and keeps the answer)
static int TryAMissingFunction()
{
	contextReady = true;
	withheldFunction = "glDisable";
	WindowIs(640, 480);

	Check("the card lacks glDisable: no mask", !GLShadowMask_Begin());
	Check("the card lacks glDisable: no picture was asked for, nothing copied or cleared", createCalls == 0 && copyCalls == 0 && clearCalls == 0, createCalls, copyCalls);
	Check("the card lacks glDisable: the mask is not there", GLShadowMask_Target() == 0);
	Check("the card lacks glDisable: still no mask the next frame", !GLShadowMask_Begin() && createCalls == 0);

	printf("%d ok, %d failed\n", passed, failed);
	return failed ? 1 : 0;
}

int main(int argc, char **argv)
{
	setvbuf(stdout, NULL, _IOLBF, 0);   // a line at a time, so that what a crash leaves is seen

	if (argc > 1 && strcmp(argv[1], "missing") == 0)
	{
		return TryAMissingFunction();
	}

	// ---- no window yet
	contextReady = false;
	sizeKnown = false;
	Check("no context yet: no mask", !GLShadowMask_Begin());
	Check("no context yet: no picture asked for", createCalls == 0);

	contextReady = true;
	Check("a context but a window with no size: no mask", !GLShadowMask_Begin());
	Check("a context but a window with no size: no picture asked for", createCalls == 0);

	// ---- a window of no size
	static const int kNoSizes[][2] = { { 0, 0 }, { 640, 0 }, { 0, 480 }, { -5, -5 }, { -1, 480 }, { 640, -1 } };

	for (size_t i = 0; i < sizeof(kNoSizes) / sizeof(kNoSizes[0]); i++)
	{
		WindowIs(kNoSizes[i][0], kNoSizes[i][1]);
		Check("a window of no size: no mask", !GLShadowMask_Begin(), kNoSizes[i][0], kNoSizes[i][1]);
		Check("a window of no size: the card is not asked for a picture of it", createCalls == 0, kNoSizes[i][0], kNoSizes[i][1]);
	}

	Check("a window of no size: nothing copied, nothing cleared", copyCalls == 0 && clearCalls == 0);

	// ---- the first frame: 640 x 480, with a flare's scissor on
	WindowIs(640, 480);
	scissorOn = true;
	int const enablesBefore = enableCalls;

	Check("the first frame: the mask is made", GLShadowMask_Begin());
	int const first = GLShadowMask_Target();
	Check("the first frame: one picture asked for, at the window's size", createCalls == 1 && lastCreateWidth == 640 && lastCreateHeight == 480, createCalls, lastCreateWidth);
	Check("the first frame: the mask's picture is the one the card made", first != 0 && IsMade(first), first);
	Check("the first frame: the world's depth was copied into it, once", copyCalls == 1 && lastCopyTarget == first, copyCalls, lastCopyTarget);
	Check("the first frame: it is emptied, output 0, to all zeros", clearCalls == 1 && clearedTarget == first && clearedOutput == 0 && clearedValues[0] == 0 && clearedValues[1] == 0 && clearedValues[2] == 0 && clearedValues[3] == 0, clearCalls, clearedOutput);
	Check("the first frame: the clear is not cut by the scissor", !scissorWhenCleared);
	Check("the first frame: the scissor is on again after (a flare's, as found)", scissorOn && enableCalls == enablesBefore + 1, scissorOn, enableCalls - enablesBefore);
	Check("the first frame: the mask is what is drawn into", bound == first, bound, first);

	// ---- the second frame, the same size, the scissor off
	scissorOn = false;
	int const enablesBeforeSecond = enableCalls;

	Check("the second frame: the mask is ready", GLShadowMask_Begin());
	Check("the second frame: no new picture, the same mask", createCalls == 1 && GLShadowMask_Target() == first, createCalls, GLShadowMask_Target());
	Check("the second frame: the world's depth is copied in again, and the mask emptied again", copyCalls == 2 && clearCalls == 2, copyCalls, clearCalls);
	Check("the second frame: the scissor, off, is left off and is never turned on", !scissorOn && enableCalls == enablesBeforeSecond, scissorOn, enableCalls - enablesBeforeSecond);

	// ---- a frame whose surface pictures hold the world's depth already (target 77 here): the mask's is copied from them, not read from the screen again
	Check("a depth to copy from: the mask is ready", GLShadowMask_Begin(77));
	Check("a depth to copy from: it was copied from that target into the mask, and the screen's was not read", copyFromCalls == 1 && lastCopyFrom == 77 && lastCopyTarget == first && copyCalls == 2,
	      copyFromCalls, copyCalls);

	// ---- the window is resized
	WindowIs(800, 600);
	Check("a resized window: a mask for it", GLShadowMask_Begin());
	int const second = GLShadowMask_Target();
	Check("a resized window: a new picture at the new size", createCalls == 2 && lastCreateWidth == 800 && lastCreateHeight == 600 && second != first, createCalls, lastCreateWidth);
	Check("a resized window: the old picture was given back, once, and nothing else was", !IsMade(first) && made.size() == 1 && badReleases == 0, (long long)made.size(), badReleases);

	// ---- the card won't make a mask: 20000 x 20000
	WindowIs(20000, 20000);
	Check("a window past the card's most: no mask", !GLShadowMask_Begin());
	Check("a window past the card's most: the mask that was there is given back and there is none", GLShadowMask_Target() == 0 && made.empty() && badReleases == 0, GLShadowMask_Target(), (long long)made.size());
	Check("a window past the card's most: the card was asked once", createCalls == 3, createCalls);
	Check("a window past the card's most: the log says why, once", LoggedLinesWith("wouldn't make the mask") == 1, LoggedLinesWith("wouldn't make the mask"));
	Check("a window past the card's most: a second frame is not asked again", !GLShadowMask_Begin() && createCalls == 3, createCalls);
	Check("a window past the card's most: nor a third, and the log still says it once", !GLShadowMask_Begin() && createCalls == 3 && LoggedLinesWith("wouldn't make the mask") == 1, createCalls, LoggedLinesWith("wouldn't make the mask"));
	Check("a window past the card's most: DrawInto(true) says no, and binds nothing", !GLShadowMask_DrawInto(true) && bound == 0, bound);

	// ---- ... and then the window changes size to one the card takes (the file's comment says the card is asked again when the screen's size changes)
	WindowIs(1024, 768);
	Check("the card refused a mask, then the window is 1024 x 768: the mask is tried again and made", GLShadowMask_Begin());
	int const third = GLShadowMask_Target();
	Check("the card refused a mask, then the window is 1024 x 768: a picture at that size", third != 0 && createCalls == 4 && lastCreateWidth == 1024 && lastCreateHeight == 768, createCalls, lastCreateWidth);

	// ---- the world's depth won't copy
	GLShadowMask_DrawInto(false);
	depthCopyWorks = false;
	int const clearsBefore = clearCalls;
	int const createsBefore = createCalls;

	Check("the world's depth won't copy: no mask this frame", !GLShadowMask_Begin());
	Check("the world's depth won't copy: nothing cleared, and the screen is still what is drawn into", clearCalls == clearsBefore && bound == 0, clearCalls - clearsBefore, bound);
	Check("the world's depth won't copy: the mask is not lost", GLShadowMask_Target() == third && IsMade(third), GLShadowMask_Target());
	Check("the world's depth won't copy: the log says so", LoggedLinesWith("world's depth wouldn't copy") >= 1, LoggedLinesWith("world's depth wouldn't copy"));

	depthCopyWorks = true;
	Check("the depth copies again: the mask is ready, and was not made again", GLShadowMask_Begin() && createCalls == createsBefore && GLShadowMask_Target() == third, createCalls - createsBefore);

	// ---- the card won't bind the mask
	GLShadowMask_DrawInto(false);
	bindWorks = false;
	Check("the card won't bind the mask: no mask this frame", !GLShadowMask_Begin());
	Check("the card won't bind the mask: the screen is still what is drawn into", bound == 0, bound);
	bindWorks = true;
	Check("the card binds again: the mask is ready", GLShadowMask_Begin() && bound == third, bound, third);

	// ---- a run with no screen
	GLShadowMask_DrawInto(false);
	Headless = true;
	int const askedBefore = createCalls + copyCalls + clearCalls + bindCalls;

	Check("a run with no screen: no mask", !GLShadowMask_Begin());
	Check("a run with no screen: the card is asked for nothing", createCalls + copyCalls + clearCalls + bindCalls == askedBefore, createCalls + copyCalls + clearCalls + bindCalls - askedBefore);
	Headless = false;

	// ---- the screen's own picture, and the mask's
	Check("DrawInto(true) binds the mask and says so", GLShadowMask_DrawInto(true) && bound == third, bound, third);
	int const viewportBefore = viewportCalls;

	Check("DrawInto(false) binds the screen and says so", GLShadowMask_DrawInto(false) && bound == 0, bound);
	Check("and puts the editor's viewport back, once, after the screen is bound", viewportCalls == viewportBefore + 1, viewportCalls, viewportBefore + 1);
	int const viewportAfterScreen = viewportCalls;

	GLShadowMask_DrawInto(true);
	Check("DrawInto(true) binds the mask and leaves the viewport alone", viewportCalls == viewportAfterScreen, viewportCalls, viewportAfterScreen);

	// ---- emptying under a scissor
	scissorOn = true;
	int const clearsBeforeEmpty = clearCalls;

	GLShadowMask_Empty();
	Check("Empty clears the whole mask", clearCalls == clearsBeforeEmpty + 1 && clearedTarget == third && clearedOutput == 0 && clearedValues[0] == 0, clearCalls - clearsBeforeEmpty, clearedTarget);
	Check("Empty: the clear is not cut by the scissor, and the scissor is on again after", !scissorWhenCleared && scissorOn);

	scissorOn = false;
	int const enablesBeforeEmpty = enableCalls;

	GLShadowMask_Empty();
	Check("Empty with the scissor off: it stays off and is never turned on", !scissorOn && enableCalls == enablesBeforeEmpty, enableCalls - enablesBeforeEmpty);

	// ---- the card refuses, then the renderer ends (Release), then the card is fine: the same size is tried again
	GLShadowMask_Release();
	cardRefuses = true;
	Check("the card refuses at 1024 x 768: no mask", !GLShadowMask_Begin());
	int const refusals = createCalls;
	Check("the card refuses at 1024 x 768: not asked again the next frame", !GLShadowMask_Begin() && createCalls == refusals, createCalls - refusals);

	GLShadowMask_Release();
	cardRefuses = false;
	Check("the renderer ended and the card is fine: the same size is tried again and made", GLShadowMask_Begin() && createCalls == refusals + 1 && GLShadowMask_Target() != 0, createCalls - refusals);

	// ---- giving back, twice
	int const fourth = GLShadowMask_Target();

	GLShadowMask_Release();
	Check("Release: the picture is given back, once, and nothing else was", made.empty() && badReleases == 0, (long long)made.size(), badReleases);
	Check("Release: there is no mask", GLShadowMask_Target() == 0);
	GLShadowMask_Release();
	Check("Release twice: nothing is given back twice", badReleases == 0, badReleases);
	Check("a released mask: DrawInto(true) says no, and binds nothing", !GLShadowMask_DrawInto(true) && bound == 0, bound);

	int const clearsBeforeNone = clearCalls;

	GLShadowMask_Empty();
	Check("a released mask: Empty clears nothing", clearCalls == clearsBeforeNone, clearCalls - clearsBeforeNone);

	Check("after Release the next frame makes a new mask, not the old one", GLShadowMask_Begin() && GLShadowMask_Target() != 0 && GLShadowMask_Target() != fourth, GLShadowMask_Target(), fourth);
	GLShadowMask_Release();

	// ---- the flare's grey
	TryTheFlareGrey();

	Check("through all of it no picture was given back that was not there", badReleases == 0, badReleases);

	printf("%d ok, %d failed\n", passed, failed);
	return failed ? 1 : 0;
}
