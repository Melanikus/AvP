// The test of avpx/renderer/opengl/render_gl_strips.h: where THE STRIPS' STREAM puts each strip drawn from memory. Written 2026-12-15 for the AvP port (the OpenGL build).
//
// WHAT IT'S FOR. Every strip the OpenGL renderer draws from memory (the tall font's letters, the film's picture, the screen passes' and the shadows'
// squares) is written into one store on the card, at a place this arithmetic gives. A place outside the frame's part would write over strips a
// frame the card is still drawing reads; a place outside the store would make the card write or read past its end; a place that isn't a whole
// number of corners would draw the wrong corners. So each is tried here: the strips of a frame one after the other, strides that don't divide the
// part, a part that fills (back at its start, the waited-for way), a part that isn't free, each frame's part in turn, and the numbers a program
// should never be given (no stride, no bytes, a strip bigger than a part, a frame not started, too many parts, the largest numbers).
// The calls that need OpenGL itself (the map, the fence) are tried by running the game: the menus' tall font draws whole on the RTX.
#include "render_gl_strips.h"

#include <stdio.h>

static int checksRun = 0;
static int checksFailed = 0;

static void Check(bool passed, const char *what)
{
	checksRun++;
	printf("  %s  %s\n", passed ? "ok    " : "FAILED", what);

	if (!passed)
	{
		checksFailed++;
	}
}

uint32_t const kParts = 3;
uint64_t const kPartBytes = 2 * 1024 * 1024;

// A frame's strips one after the other, in the frame's own part
static void TestOneAfterTheOther()
{
	RenderGLStripStream stream;
	uint64_t place = 0;

	RenderGLStrips_StartFrame(stream, 1, true);
	Check(RenderGLStrips_Place(stream, 1, kParts, kPartBytes, 128, 32, place) && place == kPartBytes, "frame 1's first strip is at the start of part 1");
	Check(!stream.waits, "a free part is written without a wait");
	Check(RenderGLStrips_Place(stream, 1, kParts, kPartBytes, 128, 32, place) && place == kPartBytes + 128, "its second strip is right after the first");
	Check(RenderGLStrips_Place(stream, 1, kParts, kPartBytes, 144, 36, place) && place == kPartBytes + 280 && place % 36 == 0,
		"a strip of stride 36 starts at its next whole corner from the store's start (2 MB + 256 up to 2 MB + 280)");
	Check(stream.used == 280 + 144, "the part is used up to the end of the last strip");

	RenderGLStrips_StartFrame(stream, 2, true);
	Check(RenderGLStrips_Place(stream, 2, kParts, kPartBytes, 128, 32, place) && place == 2 * kPartBytes, "the next frame starts at the start of the next part");

	RenderGLStrips_StartFrame(stream, 3, true);
	Check(RenderGLStrips_Place(stream, 3, kParts, kPartBytes, 128, 32, place) && place == 0, "frame 3 is back in part 0");

	RenderGLStrips_StartFrame(stream, 4, true);
	Check(RenderGLStrips_Place(stream, 4, kParts, kPartBytes, 128, 32, place) && place == kPartBytes, "frame 4 uses the part frame 1 used, 3 frames before");
}

// A stride that doesn't divide the part: every place is a whole number of corners from the store's start, inside its part
static void TestStrideNotDividingThePart()
{
	RenderGLStripStream stream;
	uint64_t place = 0;
	bool allGood = true;
	bool wrapped = false;

	for (uint64_t frame = 1; frame <= 7; frame++)
	{
		RenderGLStrips_StartFrame(stream, frame, true);
		uint64_t const start = (frame % kParts) * kPartBytes;

		for (int strip = 0; strip < 80000; strip++)
		{
			uint32_t const stride = (strip % 3 == 0) ? 28 : (strip % 3 == 1) ? 32 : 36;
			uint64_t const bytes = (uint64_t)stride * 4;

			if (!RenderGLStrips_Place(stream, frame, kParts, kPartBytes, bytes, stride, place) || place % stride != 0 || place < start ||
				place + bytes > start + kPartBytes)
			{
				allGood = false;
			}

			wrapped = wrapped || stream.waits;
		}
	}

	Check(allGood, "80,000 strips a frame of strides 28, 32 and 36, 7 frames: each at a whole corner, inside its frame's part");
	Check(wrapped, "and they filled the part (so the wrap was tried too)");
}

// A part that fills: the strip goes back to the part's start and the rest of the frame is written the waited-for way; the next frame doesn't wait
static void TestFullPart()
{
	RenderGLStripStream stream;
	uint64_t place = 0;
	uint64_t const small = 1024;

	RenderGLStrips_StartFrame(stream, 1, true);
	Check(RenderGLStrips_Place(stream, 1, kParts, small, 512, 32, place) && place == small, "half of a 1 KB part");
	Check(RenderGLStrips_Place(stream, 1, kParts, small, 512, 32, place) && place == small + 512 && !stream.waits, "the other half, still without a wait");
	Check(RenderGLStrips_Place(stream, 1, kParts, small, 64, 32, place) && place == small && stream.waits,
		"the part is full: the next strip is at the part's start, written the waited-for way");
	Check(RenderGLStrips_Place(stream, 1, kParts, small, 64, 32, place) && place == small + 64 && stream.waits,
		"and the frame's strips after it too, after it");

	RenderGLStrips_StartFrame(stream, 2, true);
	Check(RenderGLStrips_Place(stream, 2, kParts, small, 64, 32, place) && place == 2 * small && !stream.waits, "the next frame's free part doesn't wait");

	// a part whose start isn't a whole corner: the wrap goes up to the next whole corner, and still fits
	RenderGLStrips_StartFrame(stream, 1, true);
	Check(RenderGLStrips_Place(stream, 1, kParts, 1000, 960, 24, place) && place == 1008 && place % 24 == 0,
		"a part of 1000 bytes: frame 1's first strip of stride 24 at 1008, its next whole corner");
	Check(RenderGLStrips_Place(stream, 1, kParts, 1000, 960, 24, place) && place == 1008 && stream.waits,
		"the next doesn't fit after it: back at 1008, the waited-for way");
	Check(!RenderGLStrips_Place(stream, 1, kParts, 1000, 1000, 24, place), "1000 bytes of stride 24 is not a whole number of corners: refused");
	uint64_t const before = stream.used;
	Check(!RenderGLStrips_Place(stream, 1, kParts, 1000, 900, 300, place) && stream.used == before && place == 1008,
		"900 bytes of stride 300 in the part at 1000: its first whole corner is 1200, and 900 from there passes the part's end at 2000: refused, nothing changed");
}

// A part whose last frame isn't finished: the whole frame waits
static void TestPartNotFree()
{
	RenderGLStripStream stream;
	uint64_t place = 0;

	RenderGLStrips_StartFrame(stream, 5, false);
	Check(RenderGLStrips_Place(stream, 5, kParts, kPartBytes, 128, 32, place) && place == 2 * kPartBytes && stream.waits,
		"a part that isn't free: the strips still go in it, the waited-for way");
	RenderGLStrips_StartFrame(stream, 6, true);
	Check(RenderGLStrips_Place(stream, 6, kParts, kPartBytes, 128, 32, place) && !stream.waits, "the next frame with a free part doesn't wait");
}

// The numbers a program should never be given: refused, with nothing changed
static void TestHostile()
{
	RenderGLStripStream stream;
	uint64_t place = 77;

	Check(!RenderGLStrips_Place(stream, 1, kParts, kPartBytes, 128, 32, place) && place == 77, "a frame not started: refused");

	RenderGLStrips_StartFrame(stream, 1, true);
	Check(!RenderGLStrips_Place(stream, 2, kParts, kPartBytes, 128, 32, place), "a strip for another frame than the one started: refused");
	Check(!RenderGLStrips_Place(stream, 1, kParts, kPartBytes, 128, 0, place), "no stride: refused");
	Check(!RenderGLStrips_Place(stream, 1, kParts, kPartBytes, 0, 32, place), "no bytes: refused");
	Check(!RenderGLStrips_Place(stream, 1, kParts, kPartBytes, 130, 32, place), "bytes not a whole number of corners: refused");
	Check(!RenderGLStrips_Place(stream, 1, kParts, kPartBytes, kPartBytes + 32, 32, place), "a strip bigger than a part: refused");
	Check(!RenderGLStrips_Place(stream, 1, 0, kPartBytes, 128, 32, place), "no parts: refused");
	Check(!RenderGLStrips_Place(stream, 1, kRenderGLStripMostParts + 1, kPartBytes, 128, 32, place), "65 parts: refused");
	Check(!RenderGLStrips_Place(stream, 1, kParts, 0, 128, 32, place), "parts of no bytes: refused");
	Check(!RenderGLStrips_Place(stream, 1, kParts, kRenderGLStripBiggestPart + 1, 128, 32, place), "a part past 2^40 bytes: refused");
	Check(!RenderGLStrips_Place(stream, 1, kParts, UINT64_MAX, 128, 32, place), "a part of the largest number: refused");
	Check(!RenderGLStrips_Place(stream, 1, kParts, kPartBytes, UINT64_MAX - (UINT64_MAX % 32), 32, place), "the largest number of bytes: refused");
	Check(place == 77 && stream.used == 0 && !stream.waits, "and none of them changed the place or the stream");

	// a stream whose used count says more than a part (it never does; if it did, nothing past the part is given)
	stream.used = kPartBytes + 1;
	Check(!RenderGLStrips_Place(stream, 1, kParts, kPartBytes, 128, 32, place), "a stream past its part's end: refused");

	// the largest frame number still gives a part inside the store
	RenderGLStrips_StartFrame(stream, UINT64_MAX, true);
	Check(RenderGLStrips_Place(stream, UINT64_MAX, kParts, kPartBytes, 128, 32, place) && place == (UINT64_MAX % kParts) * kPartBytes,
		"the largest frame number: its part, inside the store");

	// a first corner past what glDrawArrays' first (a GLint) holds: 64 parts of 2^40 bytes at a stride of 1
	RenderGLStrips_StartFrame(stream, 63, true);
	Check(!RenderGLStrips_Place(stream, 63, kRenderGLStripMostParts, kRenderGLStripBiggestPart, 4, 1, place), "a first corner past 2^31 - 1: refused");
	Check(RenderGLStrips_Part(5, 0) == 0, "the part of a store of no parts is 0 (and Place refuses it)");
}

int main()
{
	TestOneAfterTheOther();
	TestStrideNotDividingThePart();
	TestFullPart();
	TestPartNotFree();
	TestHostile();

	if (checksRun == 0)
	{
		printf("FAILED: nothing was tested\n");
		return 1;
	}

	printf("%d checks, %d failed\n", checksRun, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
