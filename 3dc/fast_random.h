// The game's random numbers. Written 2026-11-08 by Melanikus for the AvP port (issue #121). Credit: the method is the University of
// California, Berkeley's additive random number generator, as in BSD's random(). The game's earlier version of it was Jamie Lokier's,
// from 1995. This is new code, written from the published method, and it gives exactly the numbers his did.
//
// THERE ARE TWO:
// - FastRandom, for anything that should vary from one game to the next: sparks, sounds, which way a creature turns. It starts from
//   the clock when the game starts (SetFastRandom, in maths.cpp), so no two runs draw the same numbers.
// - SeededFastRandom, which starts from a seed it's given (SetSeededFastRandom). Two machines given the same seed draw the same numbers,
//   so in a network game every machine tears a body apart the same way and puts the players in the same places. Its numbers must
//   never change, or two versions of the game would disagree. tests/fast_random_test.cpp holds them to the numbers they've always had.
//
// THE METHOD: each generator keeps a ring of numbers, 31 for FastRandom and 13 for the seeded one. To draw, it adds the number three
// places behind its place in the ring to the number at its place, keeps the sum there, and gives back the sum without its lowest bit
// (a whole number from 0 to 2,147,483,647), then moves one place on. The sums simply wrap round past 4,294,967,295, as unsigned numbers do.
//
// STARTING: each number in the ring is the last one times 1103515145, plus 12345 (wrapping round the same way), beginning from the clock
// or the seed. Then the first draws are thrown away, 310 for FastRandom and 26 for the seeded one, because they're too much like the
// starting numbers. Starting FastRandom also starts the seeded one, from FastRandom's next number.
//
// This file needs nothing from the rest of the game, so the test can try it on its own.

#ifndef FAST_RANDOM_H
#define FAST_RANDOM_H

#include <stddef.h>
#include <stdint.h>

// The next of the game's random numbers, from 0 to 2,147,483,647. The game starts it from the clock as it starts (SetFastRandom). Asked
// before that, it starts itself from 0 first.
int FastRandom(void);

// Starts FastRandom from this number, and then the seeded one from FastRandom. SetFastRandom (maths.cpp) gives it the clock.
void FastRandom_StartFrom(uint32_t number);

// The next of the seeded random numbers, from 0 to 2,147,483,647. Asked before it's ever been given a seed, it starts itself from 0 first.
int SeededFastRandom(void);

// Starts the seeded random numbers from this seed. The same seed always gives the same numbers after it.
void SetSeededFastRandom(int seed);

// THE TWO RINGS AS THEY STAND, for the sim's checksum (sim_checksum.h), which compares two runs' random numbers frame by frame: FastRandom's
// ring, then the seeded one's, each as its numbers (four bytes each, lowest first), its place (four bytes, the same way) and whether it has
// started (one byte, 1 or 0). It only reads them: nothing is drawn. Gives back how many bytes it wrote, kFastRandomStateBytes, or 0 (and
// writes nothing) if room is smaller than that. Added 2026-12-03 for the AvP port.
static const size_t kFastRandomStateBytes = (31 + 13) * 4 + 2 * (4 + 1);
size_t FastRandom_StateBytes(uint8_t *out, size_t room);

// THE DRAWING'S OWN RING (the render seam's -renderownrandom, render_seam.h). The game's drawing draws random numbers too (sparks,
// particles, the sky, the gun's fidget). From the same ring as the sim, how much is drawn decided which numbers the AI got next, so two
// machines that see different things, or a server that sees nothing, played differently from the same start. With the drawing ring on,
// every draw made between FastRandom_BeginTheDrawing and FastRandom_EndTheDrawing comes from a ring of the drawing's own instead, started
// afresh each frame from the frame's number: the sim's rings are never touched by the drawing, and what the drawing gets depends on the
// frame, not on the sim. Off, nothing changes. Added 2026-12-03 for the AvP port.
void FastRandom_DrawingRingOn(bool on);
void FastRandom_BeginTheDrawing(uint32_t frame);
void FastRandom_EndTheDrawing(void);

// THE SIM'S TURN INSIDE THE DRAWING (the render seam's -renderplayerrandom, render_seam.h). The local player's part of the view runs
// while the frame is drawn (his weapon acts there: its idle fidgets, its shots' flames), but what it does belongs to the game. While it
// is the sim's turn, every draw comes from the sim's rings, as outside the drawing, and the drawing's ring waits where it was. Off,
// nothing changes. Added 2026-12-03 for the AvP port.
void FastRandom_SimsTurn(bool on);

#endif
