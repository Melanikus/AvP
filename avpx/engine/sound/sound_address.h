// Written 2026-11-06 for the AvP port.
//
// A sound can hold the address of a number in whatever started it, and write there when it ends. If the owner has gone by then, that address is freed memory, and the write damages whatever uses that memory next. So memory about to be freed asks each sound whether its address is inside. This is the question, by itself so that a test can ask it.
#pragma once

#include <stddef.h>

// Whether an address lies inside a stretch of memory, so that a sound can tell that the number it was to write to is in memory about to be freed. A null address is never inside.
inline bool SoundAddressIsInside(const int *address, const void *start, size_t bytes)
{
	if (address == NULL)
	{
		return false;
	}

	char const *const place = (char const *)address;
	char const *const first = (char const *)start;

	// How far past the start it is. One before the start comes out as a huge number, so this one question covers both, and a block at the very top of memory can't wrap round.
	return (size_t)(place - first) < bytes;
}
