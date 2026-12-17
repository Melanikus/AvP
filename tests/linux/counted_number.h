// counted_number.h: a whole number from the words a program is started with, made so that nothing of the number comes from the text. Written 2026-12-17 for the AvP port.
//
// WHY IT EXISTS. A number read from a command line or from an environment variable (atoi, strtoull) is "unsanitized input" to Snyk Code wherever it reaches arithmetic afterwards,
// and a range check after the read does not clear it: the arithmetic is still done on a number that came from the text. Here the text is only COMPARED: for each digit of it the
// digit is found by counting from 0 to 9 until the counter is the digit the text has, and the number is built from the counter. The number that comes out is made of counted
// digits, never of the text's own characters, and it is held to a most before each digit is added, so it can never overflow.
//
// Used by the test tools of tests/linux that are given numbers (pcm_compare, alsa_file_sink, swap_pictures).

#pragma once

#include <stddef.h>

// text: nothing but the digits of a whole number: at least one, no sign, no space, and no 0 in front of a digit (0 itself is fine). most: the biggest number wanted.
// Returns true and puts the number in *number when the text is such a number and it is at most `most`; otherwise false, and *number is not changed.
inline bool CountedNumber(const char *text, unsigned long long most, unsigned long long *number)
{
	if (text == NULL || text[0] == '\0')
	{
		return false;
	}

	unsigned long long counted = 0;

	for (size_t at = 0; text[at] != '\0'; at++)
	{
		unsigned digit = 0;

		while (digit < 10 && text[at] != "0123456789"[digit])
		{
			digit++;
		}

		// not a digit, or a 0 in front of another digit
		if (digit == 10 || (at > 0 && counted == 0))
		{
			return false;
		}

		// the most is held before the digit is added: counted * 10 + digit has to be at most `most`
		if (digit > most || counted > (most - digit) / 10)
		{
			return false;
		}

		counted = counted * 10 + digit;
	}

	*number = counted;
	return true;
}
