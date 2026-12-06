// Numbers a level file gives the game, worked out with nothing left undefined. Written 2026-12-06 for the AvP port.
//
// A level file is hostile input: anyone can make one, and each of these numbers in it can be anything an int holds. The game does sums
// with them, and a big one can give an answer an int can't hold. C++ leaves that undefined: the compiler may take it that it never
// happens. These rules do the same sums in a way that gives every number an answer, and gives the game's own levels the answers they
// had, so they play as they did. Each rule says what else changed. They hold nothing but plain numbers and need no other part of the
// game, so tests/level_numbers_test.cpp tries them, and reads the game's lines that use them.

#ifndef LEVEL_NUMBERS_H
#define LEVEL_NUMBERS_H

#include <limits.h>

// An answer worked out in 64 bits, held to what an int holds: past either end of an int, it's that end.
inline int LevelNumbers_HeldToAnInt(long long answer)
{
	if (answer > INT_MAX)
	{
		return INT_MAX;
	}

	if (answer < INT_MIN)
	{
		return INT_MIN;
	}

	return (int)answer;
}

// The health of a track that can break (bh_track.cpp, TrackObjectBehaveInit): any object's health, times the track's integrity from the
// level file. Above 20 the track can't be broken, below 1 it breaks at the first hit, and in between the number says how strong it is.
// The game's own tracks use 0 to 5. An object's health is 10 x 65,536, so an integrity of 3,277 or more, either way, gave an answer too
// big for an int. Here it's worked out in 64 bits and held: such a number gets the nearest end of an int, which still means what the
// number did. A track above 20 has health it never uses, and one below 1 has none, so it breaks at the first hit.
inline int LevelNumbers_TrackHealth(int health, int integrity)
{
	return LevelNumbers_HeldToAnInt((long long)health * integrity);
}

// How long one of a placed hierarchy's sequences takes (object_setup.cpp, add_placed_hierarchy): the level file gives it in
// milliseconds, and the game keeps time in parts of a second, one_second of them to a second (ONE_FIXED, 65,536). The old line
// worked it out in real numbers (a float, then a double) and made an int of the answer, which C++ leaves undefined when the answer
// doesn't fit: a time of 32,768,000 ms (about 9 hours) or more, either way. Here it's worked out exactly, in whole numbers of 64
// bits, cutting off what's after the point as the old line did, and held. The game's own levels use 16,000, 27,500 and 63,000 ms,
// and get the answers they had. Another time can be a little off what it was: the game's Release build lets the compiler round
// real numbers its own way (/fp:fast), and built so, the old line gave a float's answer, which keeps about 7 digits. Measured with
// those switches, it was off the exact answer by at most 1 part (of the 65,536 in a second) up to 125,000 ms, 6 up to 1,000,000 ms,
// and 116 up to 16,777,216 ms (about 4 hours 40 minutes). A time of 0 or less means the sequence's own time (hmodel.cpp,
// InitHModelSequence), and stays 0 or less.
//
// The same rule gives each of a hierarchy's own sequences its time (projload.cpp, Global_Hierarchy_Store::build_time_list), from the
// milliseconds in its OBASEQTM chunk. The old line there multiplied in an int, which ran past an int from 32,768 ms either way. It
// had no real numbers in it, so every time up to 32,767 ms either way gets the same answer as before. No level or model Steam ships
// has an OBASEQTM; 3 of the 5 other models we have hold one, from 0 to 6,700 ms.
inline int LevelNumbers_SequenceTime(int milliseconds, int one_second)
{
	return LevelNumbers_HeldToAnInt((long long)milliseconds * one_second / 1000);
}

// The number the game names one of a hierarchy's sequences by (hmodel.cpp, GetSequenceID): its sub-sequence times 65,536, plus its
// type. Both come from level files (a placed hierarchy's sequences, and every hierarchy's own list of them) as well as from the game's
// code, which uses small ones. The game's own files use types 0 to 22 and sub-sequences 0 to 53. A negative sub-sequence, one of 32,768
// or more, and a sum past an int were undefined in C++ (moving a negative number's bits, and an answer that doesn't fit). Here the sum
// is done on unsigned numbers, which C++ says start again from 0 past their end, so it gives the same 32 bits this compiler always did.
// The name is only ever compared with names made the same way, to find a sequence, so all that matters is that it's the same each time.
inline int LevelNumbers_SequenceID(int sequence_type, int sub_sequence)
{
	unsigned int const bits = ((unsigned int)sub_sequence << 16) + (unsigned int)sequence_type;

	if (bits <= (unsigned int)INT_MAX)
	{
		return (int)bits;
	}

	// The same 32 bits as a negative int. C++14 leaves it to each compiler what an unsigned number past INT_MAX becomes as an int, so
	// it's made from how far it is below 2 to the 32nd: ~bits is 2^32 - 1 - bits, which an int holds.
	return -(int)(~bits) - 1;
}

#endif
