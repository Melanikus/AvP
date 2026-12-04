// The game's random numbers. Written 2026-11-08 by Melanikus for the AvP port (issue #121). See fast_random.h. Credit: the method is
// the University of California, Berkeley's additive random number generator; the game's earlier version was Jamie Lokier's, from 1995.
// This is new code, written from the published method, and it gives exactly the numbers his did.
#include "fast_random.h"
#include <intrin.h>   // _ReturnAddress, for the render seam's -renderrandomdraws (render_seam.h)

// The render seam's count of the draws made outside the sim's tick (render_seam.cpp). Added 2026-12-03 for the
// AvP port.
extern int RenderSeam_RandomDrawsAt;
void RenderSeam_NoteARandomDraw(const char *ring, void *caller);

// One generator: a ring of numbers, where it is in the ring, and whether it has been started
template <int kSize>
struct RandomRing
{
	uint32_t numbers[kSize];
	int at;          // the place the next draw adds to
	bool started;
};

// How far behind its place a draw reaches for the number it adds
static const int kReachBack = 3;

// The multiplier and the step for the starting numbers
static const uint32_t kStartTimes = 1103515145u;
static const uint32_t kStartPlus = 12345u;

static RandomRing<31> mainRing = {};
static RandomRing<13> seededRing = {};

// The drawing's own ring (fast_random.h), whether it's on, and whether the frame is being drawn now
static RandomRing<31> drawingRing = {};
static bool drawingRingOn = false;
static bool inTheDrawing = false;

// The sim's turn inside the drawing (fast_random.h): draws come from the sim's rings while it lasts
static bool simsTurn = false;

// Adds the number kReachBack places behind to the number at this place, keeps the sum, and gives it back without its lowest bit.
// Everything is unsigned, so the sums wrap round, as they're meant to, and the result fits a signed whole number.
template <int kSize>
static int Draw(RandomRing<kSize> &ring)
{
	int const behind = (ring.at + kSize - kReachBack) % kSize;
	ring.numbers[ring.at] += ring.numbers[behind];

	int const result = (int)(ring.numbers[ring.at] >> 1);

	ring.at = (ring.at + 1) % kSize;

	return result;
}

// Fills the ring from a starting number, puts its place back at the start, and throws away the first draws
template <int kSize>
static void Start(RandomRing<kSize> &ring, uint32_t number, int throwAway)
{
	for (int i = 0; i < kSize; i++)
	{
		number = number * kStartTimes + kStartPlus;
		ring.numbers[i] = number;
	}

	// The first draw adds the very first number to the one kReachBack places on, so it starts kReachBack in
	ring.at = kReachBack;
	ring.started = true;

	for (int i = 0; i < throwAway; i++)
	{
		(void)Draw(ring);
	}
}

void FastRandom_DrawingRingOn(bool on)
{
	drawingRingOn = on;
}

// The frame's number, mixed so that frames next to each other start far apart, is the drawing ring's starting number
void FastRandom_BeginTheDrawing(uint32_t frame)
{
	inTheDrawing = true;

	if (drawingRingOn)
	{
		Start(drawingRing, 0x5EED5EEDu ^ (frame * 2654435761u), 10 * 31);
	}
}

void FastRandom_EndTheDrawing(void)
{
	inTheDrawing = false;
}

void FastRandom_SimsTurn(bool on)
{
	simsTurn = on;
}

void SetSeededFastRandom(int seed)
{
	Start(seededRing, (uint32_t)seed, 2 * 13);
}

int SeededFastRandom(void)
{
	// The drawing draws from its own ring (fast_random.h), and the sim's isn't touched, except in the sim's turn
	if (drawingRingOn && inTheDrawing && !simsTurn)
	{
		if (RenderSeam_RandomDrawsAt > 0)
		{
			RenderSeam_NoteARandomDraw("drawing seeded", _ReturnAddress());
		}

		return Draw(drawingRing);
	}

	if (RenderSeam_RandomDrawsAt > 0)
	{
		RenderSeam_NoteARandomDraw("seeded", _ReturnAddress());
	}

	if (!seededRing.started)
	{
		SetSeededFastRandom(0);
	}

	return Draw(seededRing);
}

void FastRandom_StartFrom(uint32_t number)
{
	Start(mainRing, number, 10 * 31);
	SetSeededFastRandom(Draw(mainRing));
}

int FastRandom(void)
{
	// The drawing draws from its own ring (fast_random.h), and the sim's isn't touched, except in the sim's turn
	if (drawingRingOn && inTheDrawing && !simsTurn)
	{
		if (RenderSeam_RandomDrawsAt > 0)
		{
			RenderSeam_NoteARandomDraw("drawing main", _ReturnAddress());
		}

		return Draw(drawingRing);
	}

	if (RenderSeam_RandomDrawsAt > 0)
	{
		RenderSeam_NoteARandomDraw("main", _ReturnAddress());
	}

	if (!mainRing.started)
	{
		FastRandom_StartFrom(0);
	}

	return Draw(mainRing);
}

// One whole number as its four bytes, lowest first, at out; gives back where the next byte goes
static uint8_t *PutFourBytes(uint8_t *out, uint32_t number)
{
	for (int i = 0; i < 4; i++)
	{
		*out++ = (uint8_t)(number >> (8 * i));
	}

	return out;
}

// One ring as fast_random.h's FastRandom_StateBytes says; gives back where the next byte goes
template <int kSize>
static uint8_t *PutRing(uint8_t *out, const RandomRing<kSize> &ring)
{
	for (int i = 0; i < kSize; i++)
	{
		out = PutFourBytes(out, ring.numbers[i]);
	}

	out = PutFourBytes(out, (uint32_t)ring.at);
	*out++ = ring.started ? 1 : 0;

	return out;
}

size_t FastRandom_StateBytes(uint8_t *out, size_t room)
{
	if (!out || room < kFastRandomStateBytes)
	{
		return 0;
	}

	uint8_t *const end = PutRing(PutRing(out, mainRing), seededRing);

	return (size_t)(end - out);
}
