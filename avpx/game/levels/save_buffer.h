// save_buffer.h: the buffer a saved game is built in, before it is packed and written (savegame.cpp). Written 2026-12-18 for the AvP port,
// out of savegame.cpp's GetPointerForSaveBlock, so that a test can try it with an allocator of its own (tests/save_buffer_test.cpp).
//
// WHY IT MATTERS. Each part of the game that saves something asks for room for its block, gets a pointer, and writes its whole block
// there without looking any further: 79 places, most through the macros in savegame.h. So the room handed back has to be there, every
// time. Until 2026-12-18 the buffer's growth was worked out in int:
//   - a block size that, added to what the buffer already held, went past what an int holds wrapped round to a small number, so the
//     buffer grew too little, and the block was written past its end;
//   - a buffer of nearly 2 GB was rounded up past what an int holds, and that size, below zero, was handed to ReallocMem;
//   - what ReallocMem gave back was used without a look (the game's own ReallocMem never gives back nothing: it stops the game, so this
//     one was safe, but only by what another file promises).
// Now the growth is worked out in size_t, checked before anything is added, and a buffer may hold at most kSaveBufferMostBytes. When a
// block would take it past that, or the memory can't be had, the game stops as it does for any other memory it can't get
// (StopGameOutOfMemory, our_mem.cpp), and no caller is ever handed a pointer to less room than it asked for.
//
// A save the game makes is far smaller than the most: the largest measured unpacks to 350,459 bytes (save_file_read.h).
#ifndef SAVE_BUFFER_H
#define SAVE_BUFFER_H

#include <limits.h>
#include <stddef.h>
#include <string.h>

#include "mem3dc.h"   // ReallocMem and StopGameOutOfMemory (our_mem.cpp)

struct SaveBuffer
{
	char *BufferStart;
	char *BufferPos;
	int BufferSize;
	int BufferSpaceLeft;
	int BufferSpaceUsed;
};

// The most bytes a save's buffer may hold: its sizes are ints
static const size_t kSaveBufferMostBytes = INT_MAX;

// The buffer grows by whole steps of this many bytes (the step the 1999 code used)
static const size_t kSaveBufferStep = 100000;

// Room for size more bytes: a pointer to where they go, with at least size bytes after it that belong to the buffer. Never comes back
// without that room: the game stops first. (It gives back NULL only after StopGameOutOfMemory, which in the game never comes back; a
// test's stand-in does, to see that it was called.)
static inline void *SaveBuffer_Take(SaveBuffer &buffer, size_t size)
{
	const size_t used = (size_t)buffer.BufferSpaceUsed;

	// Checked before the two are added, so the sum can't wrap round, even on the 32-bit build, where size_t is no wider than size
	if (size > kSaveBufferMostBytes - used)
	{
		StopGameOutOfMemory(size);
		return NULL;
	}

	if (size > (size_t)buffer.BufferSpaceLeft)
	{
		// At most kSaveBufferMostBytes, so the step above it still fits a 32-bit size_t (2,147,500,000), and is then held to the most
		const size_t needed = used + size;
		size_t grown = (needed / kSaveBufferStep + 1) * kSaveBufferStep;

		if (grown > kSaveBufferMostBytes)
		{
			grown = kSaveBufferMostBytes;
		}

		char *const start = (char *)ReallocMem(buffer.BufferStart, grown);

		if (!start)
		{
			StopGameOutOfMemory(grown);
			return NULL;
		}

		buffer.BufferStart = start;
		buffer.BufferPos = start + used;
		buffer.BufferSize = (int)grown;
		buffer.BufferSpaceLeft = (int)(grown - used);
	}

	char *const room = buffer.BufferPos;

	// ZEROED (added 2026-12-22 for the AvP port): the memory ReallocMem gives holds what was in it before, and a block that is filled member by member (or by copying a live
	// struct) leaves its padding as it was found, so a save would carry old bytes of the heap. The room is made all 0 here, once, for every block
	memset(room, 0, size);

	buffer.BufferSpaceUsed += (int)size;
	buffer.BufferSpaceLeft -= (int)size;
	buffer.BufferPos += size;

	return room;
}

#endif
