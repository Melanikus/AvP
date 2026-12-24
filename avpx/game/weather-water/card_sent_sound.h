// card_sent_sound.h: THE NUMBERS SENT TO THE CARD ARE LOOKED AT WHERE THEY ENTER IT. Written 2026-12-24 for the AvP port (the rain and snow proof of concept).
//
// The card's build-up (snow_card_draw.cpp, snowCard*.psh) steps the snow and the water from pictures of 32-bit numbers the game sends it: each cell's ground, its
// table of neighbours, its lips, its doors. Those numbers are worked out from the level's file, and a level is input from outside: it is treated as hostile. A 32-bit
// number can be NO NUMBER (the result of a sum that has no answer, such as 0 / 0) or ENDLESS (a sum that ran past the largest number). Either one, read by a pass
// on the card, spreads: every sum it enters comes out as no number too, and a "less than" against it can come out true where it should not (snowSound.fxh). The
// passes guard what they read, but twenty shaders each guarding every read is twenty places to forget one. So the sent numbers are looked at ONCE, here, before
// the card has them:
//   A CELL HOLDING A NUMBER THAT IS NONE OR ENDLESS IS SENT AS "NO CELL": in every picture of that cell, the numbers that picture uses for a cell that is not there
//   (the caller gives them: no ground, no neighbour, no lip, no door). The passes already leave such a cell alone: nothing stands on it, nothing is sent to it.
//   IT IS COUNTED, and the log says how many, so a level that does this is seen and not silently mended.
// Then no picture the game sends can hold such a number, whatever the level's file says and whichever shader reads it.
//
// These are sums only (no card, no file), so a test can run them: tests/card_sent_sound_test.cpp.

#ifndef CARD_SENT_SOUND_H
#define CARD_SENT_SOUND_H

#include <stddef.h>
#include <stdint.h>
#include <string.h>   // memcpy: a number's 32 bits read as they are

// Whether a 32-bit number is a real one: neither none nor endless. Told from its BITS (in both, the eight bits of the exponent are all ones), not by comparing
// it with itself: a compiler may fold such a comparison away, and then the check checks nothing
inline bool AvPxSent_IsANumber(float value)
{
	uint32_t bits = 0;

	memcpy(&bits, &value, sizeof bits);
	return (bits & 0x7F800000u) != 0x7F800000u;
}

// Whether every one of `count` numbers is a real one (a pass's own numbers, sent each frame: snow_card_draw.cpp Pass). No numbers at all: yes; a count with no list: no
inline bool AvPxSent_AllNumbers(float const *numbers, size_t count)
{
	if (!numbers)
	{
		return count == 0;
	}

	for (size_t k = 0; k < count; k++)
	{
		if (!AvPxSent_IsANumber(numbers[k]))
		{
			return false;
		}
	}

	return true;
}

int const kAvPxSentMostNumbersACell = 4;   // a picture holds 1 to 4 numbers a cell

// MARK THE CELLS OF ONE LIST THAT HOLD SUCH A NUMBER. numbers: `cells` cells of `numbersACell` numbers each; mark: one byte a cell, set to 1 where the cell holds
// one (a mark already set stays, so several lists of the same cells are marked into one). Gives back how many NUMBERS were none or endless; with nothing to read
// (no list, no marks, a count of numbers a cell that is not 1 to 4) nothing is marked and it gives back 0
inline long long AvPxSent_Mark(float const *numbers, size_t cells, int numbersACell, uint8_t *mark)
{
	long long found = 0;

	if (!numbers || !mark || numbersACell < 1 || numbersACell > kAvPxSentMostNumbersACell)
	{
		return 0;
	}

	for (size_t c = 0; c < cells; c++)
	{
		for (int k = 0; k < numbersACell; k++)
		{
			if (!AvPxSent_IsANumber(numbers[c * (size_t)numbersACell + (size_t)k]))
			{
				mark[c] = 1;
				found++;
			}
		}
	}

	return found;
}

// LAY "NO CELL" IN ONE LIST: every cell that is marked, and every cell that itself holds a number that is none or endless (so a list with no marks is still made
// sound), gets the picture's own numbers for a cell that is not there (noCell: numbersACell of them). mark may be left out (null). Gives back how many CELLS were
// laid; with nothing to write (no list, no numbers for no cell, a count of numbers a cell that is not 1 to 4) nothing is changed and it gives back 0
inline long long AvPxSent_LayNoCell(float *numbers, size_t cells, int numbersACell, float const *noCell, uint8_t const *mark)
{
	long long laid = 0;

	if (!numbers || !noCell || numbersACell < 1 || numbersACell > kAvPxSentMostNumbersACell)
	{
		return 0;
	}

	for (size_t c = 0; c < cells; c++)
	{
		bool bad = mark && mark[c] != 0;

		for (int k = 0; k < numbersACell && !bad; k++)
		{
			bad = !AvPxSent_IsANumber(numbers[c * (size_t)numbersACell + (size_t)k]);
		}

		if (bad)
		{
			for (int k = 0; k < numbersACell; k++)
			{
				numbers[c * (size_t)numbersACell + (size_t)k] = noCell[k];
			}

			laid++;
		}
	}

	return laid;
}

// WHAT "NO CELL" IS IN EACH PICTURE THE CARD IS SENT (snow_card_draw.cpp; the same numbers the build-up lays for a cell that has nothing):
//   the cells: no ground (the first number 0: every pass leaves the cell alone and sends it nothing), no share of the rain or the snow, a hold of 1 (never 0: the
//   snow's spread divides by it), a ground's y of 0;
//   the table of neighbours and the lips: -1 in each place, "none";
//   the doors, the processor's snow sent for the check, the trails' change: 0, "no door", "no snow", "no change".
float const kAvPxSentNoCell[4] = { 0.0f, 0.0f, 1.0f, 0.0f };
float const kAvPxSentNone[4] = { -1.0f, -1.0f, -1.0f, -1.0f };
float const kAvPxSentNothing[4] = { 0.0f, 0.0f, 0.0f, 0.0f };

#endif
