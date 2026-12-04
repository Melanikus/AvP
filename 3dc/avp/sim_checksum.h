// THE SIM'S CHECKSUM: one number for the world as the game's own rules left it this frame, written to the log every N frames, so that two
// runs can be compared frame by frame without a picture. Added 2026-12-03 for the AvP port.
//
// WHY: the game's simulation (what moves, what's hurt, what each creature has decided, the random numbers) should depend only on the
// level, the frame times and the input, never on how or whether the world is drawn. Two runs of the same level with the same fixed frame
// time (-dev -renderfixedtime) should then give the same number at every frame, and so should a run with the new renderer (-rendernew)
// and one with the old. A frame where they differ is where something outside the rules (a clock, the screen, the drawing) got into them.
//
// THE SWITCHES (with -dev only):
//   -simchecksum=N   every N frames, the log gets one line (SimChecksum_Line):
//                    "sim checksum: frame 120 all 0123456789abcdef positions ... health ... behaviour ... random ... blocks 37"
//                    The frame is GlobalFrameCounter, the same number the render seam's screens are named by.
//   -simnudge=F      THE CONTROL: at frame F, one creature (the first one in the list of active things that isn't the player and has a
//                    body that moves) is moved 1 mm along x, after the frame's rules have run. A checksum that can't see that can't see
//                    anything: from frame F on, "positions" and "all" must differ from a run without it.
//   -simchecksumthings=F   WHICH THING (modified 2026-12-04 for the AvP port): with -simchecksum, every frame from 1 to F also gets one
//                    line for each active thing, with the numbers its sums are made of (SayEveryThing, sim_checksum.cpp):
//                    "sim thing: frame 30 index 12 type 5 name 0011223344556677 body 1 at 100 -2000 300 facing 0 1024 0 moving 0 0 0
//                     health 65536 armour 0 fire 0 integrity 65536 state 3 lamp -1"
//                    A thing with no body says body 0 and zeros for where it is; state is -1 for a kind with no behaviour state,
//                    and lamp is -1 for anything but an NPC marine.
//                    So when two runs' sums part at a frame, the two logs say which thing, and which of its numbers. A thing is known
//                    by its name (each thing's 8 bytes, SBname), which stays the same whatever its place in the list. Up to 1000
//                    frames, as each frame is a line a thing.
//
// WHAT IT COUNTS, from every active thing (ActiveStBlockList), in the list's own order, each part a sum of its own so that a difference
// says where it is:
//   positions   its kind, its name, and if it has a body: where it is, which way it faces, and how fast it moves
//   health      its health, its armour, whether it's on fire, and its integrity
//   behaviour   its kind, and for an alien, a marine, a predator, a xenoborg or an autogun, the state its behaviour is in; for an
//               NPC marine, whether his lamp is on (he decides it from the light where he stands); and once, after every thing, the
//               light at the player (CurrentLightAtPlayer, player.cpp), which the marines' aim at an alien or cloaked Predator
//               player and their spotting of an alien player read. The light is in this part because it's what the creatures
//               decide on; a difference in "behaviour" alone can be the light. (Added 2026-12-03 for the AvP port: before, moving
//               every light away changed no part, so the sum couldn't see light at all.)
//   random      the two random number rings as they stand (fast_random.h, FastRandom_StateBytes)
//
// THE SUM: FNV-1a, 64 bits (Fowler, Noll and Vo's published hash): for each byte, the sum is XORed with it and multiplied by
// 1099511628211, starting from 14695981039346656037. It's for comparing, not for secrecy. Every whole number goes in as its four bytes,
// lowest first, so the same world gives the same sum whatever the compiler. "all" is the same hash over the four parts' sums, in the
// order above, and the count of things.
//
// This file needs nothing from the rest of the game, so tests/sim_checksum_test.cpp can try it on its own. sim_checksum.cpp reads the
// game's world into it.

#ifndef SIM_CHECKSUM_H
#define SIM_CHECKSUM_H

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

static const uint64_t kSimChecksumStart = 14695981039346656037ull;
static const uint64_t kSimChecksumTimes = 1099511628211ull;

// The sum so far, with these bytes added
inline uint64_t SimChecksum_Add(uint64_t sum, const void *bytes, size_t count)
{
	const uint8_t *const at = (const uint8_t *)bytes;

	for (size_t i = 0; i < count; i++)
	{
		sum ^= at[i];
		sum *= kSimChecksumTimes;
	}

	return sum;
}

// The sum so far, with a whole number added as its four bytes, lowest first
inline uint64_t SimChecksum_AddNumber(uint64_t sum, int32_t number)
{
	uint32_t const bits = (uint32_t)number;
	uint8_t const bytes[4] = { (uint8_t)bits, (uint8_t)(bits >> 8), (uint8_t)(bits >> 16), (uint8_t)(bits >> 24) };

	return SimChecksum_Add(sum, bytes, sizeof(bytes));
}

// The sum so far, with a 64-bit sum added as its eight bytes, lowest first
inline uint64_t SimChecksum_AddSum(uint64_t sum, uint64_t part)
{
	uint8_t bytes[8];

	for (int i = 0; i < 8; i++)
	{
		bytes[i] = (uint8_t)(part >> (8 * i));
	}

	return SimChecksum_Add(sum, bytes, sizeof(bytes));
}

// One frame's sums, part by part
struct SimChecksumParts
{
	uint64_t positions;
	uint64_t health;
	uint64_t behaviour;
	uint64_t random;
	int blocks;   // how many things were counted
};

// The four parts as they start, before anything is counted
inline SimChecksumParts SimChecksum_Empty()
{
	SimChecksumParts const parts = { kSimChecksumStart, kSimChecksumStart, kSimChecksumStart, kSimChecksumStart, 0 };

	return parts;
}

// "all": the four parts' sums, in order, and the count of things
inline uint64_t SimChecksum_All(const SimChecksumParts &parts)
{
	uint64_t sum = kSimChecksumStart;
	sum = SimChecksum_AddSum(sum, parts.positions);
	sum = SimChecksum_AddSum(sum, parts.health);
	sum = SimChecksum_AddSum(sum, parts.behaviour);
	sum = SimChecksum_AddSum(sum, parts.random);

	return SimChecksum_AddNumber(sum, parts.blocks);
}

// The log's line for one frame, into out (at most room bytes, always ended). Gives back how many letters it wrote, or 0 if it didn't fit.
inline int SimChecksum_Line(char *out, size_t room, int frame, const SimChecksumParts &parts)
{
	if (!out || room == 0)
	{
		return 0;
	}

	int const written = snprintf(out, room, "sim checksum: frame %d all %016llx positions %016llx health %016llx behaviour %016llx random %016llx blocks %d",
		frame, (unsigned long long)SimChecksum_All(parts), (unsigned long long)parts.positions, (unsigned long long)parts.health,
		(unsigned long long)parts.behaviour, (unsigned long long)parts.random, parts.blocks);

	if (written < 0 || (size_t)written >= room)
	{
		out[0] = 0;
		return 0;
	}

	return written;
}

// The switches (sim_checksum.cpp; read in winmain.cpp, with -dev only): every how many frames, 0 for never; and the control's frame, 0 for none
extern int SimChecksum_Every;
extern int SimChecksum_NudgeAt;

// -simchecksumthings: the last frame that gets a line for each thing, 0 for none (1 to 1000; modified 2026-12-04 for the AvP port)
extern int SimChecksum_ThingsUpTo;

// Once a frame, right after the frame's rules have run (UpdateGame, winmain.cpp): the control's nudge on its frame, then the line, on
// every frame the switch asks for. Does nothing without -simchecksum.
void SimChecksum_Frame(void);

#endif
