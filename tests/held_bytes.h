// How many bytes of memory a test program holds, and has not let go. Written 2026-12-14 for the AvP port.
//
// A test that asks "did this code let go of what it took?" runs the code and looks at how much the program holds before and after.
//
// In a normal build that is what Windows says the program holds for itself (its private bytes), and it falls when a block is let go.
//
// The address sanitizer build can't be read that way. A block it frees is not given back to Windows: it waits in the sanitizer's quarantine
// (so that a read or a write of the block after it was freed is caught), and the private bytes never fall. The sanitizer's own count of
// the bytes taken and not yet freed can't be used either: it can read below zero (more let go than it saw taken), and then it reads zero,
// and it was seen to read 3 MB for a leak of 48 MB.
//
// So in the sanitizer build the big blocks are followed one at a time. The sanitizer tells the program each time a block is taken and each
// time one is let go, and the blocks of 1 MB or more that were taken and not yet let go are added up. A leak of a whole map or a whole
// chunk is that size, a block let go leaves the sum at once (the quarantine does not matter), and nothing is hidden: the sanitizer still
// checks every block as it always does. Blocks under 1 MB are not followed here.
//
// HeldBytes() is for a test to take before and after: the difference is what the code in between kept.
//
// HeldBytes_Start() comes first, as the first line of main: the sanitizer asks for its hooks to be put in by the main thread before any other
// thread starts. HeldBytes() stops the test if it is asked before that, so a test can't forget it (in either build).

#ifndef HELD_BYTES_H
#define HELD_BYTES_H

#include <stdio.h>
#include <stdlib.h>
#include <windows.h>
#include <psapi.h>

static bool held_bytes_started = false;

#if defined(__SANITIZE_ADDRESS__)

#include <sanitizer/allocator_interface.h>

namespace held_bytes_followed
{
	static size_t const kSmallestBlock = (size_t)1 << 20; // a block under this is not followed
	static int const kMostBlocks = 4096;                  // how many blocks can be followed at once

	struct Block
	{
		const volatile void *where;
		size_t size;
	};

	static CRITICAL_SECTION lock;
	static Block blocks[kMostBlocks];
	static int used = 0;            // the first this many of the blocks are in use
	static long long notFollowed = 0; // bytes of big blocks taken when every place was in use: counted as held for good, never as let go

	// Called by the sanitizer just after a block is taken. Nothing in here may take memory itself.
	static void SANITIZER_CDECL Taken(const volatile void *where, size_t size)
	{
		if (where == 0 || size < kSmallestBlock)
		{
			return;
		}

		EnterCriticalSection(&lock);

		if (used < kMostBlocks)
		{
			blocks[used].where = where;
			blocks[used].size = size;
			used++;
		}
		else
		{
			notFollowed += (long long)size;
		}

		LeaveCriticalSection(&lock);
	}

	// Called by the sanitizer just before a block is let go
	static void SANITIZER_CDECL LetGo(const volatile void *where)
	{
		if (where == 0)
		{
			return;
		}

		EnterCriticalSection(&lock);

		for (int at = used - 1; at >= 0; at--)
		{
			if (blocks[at].where == where)
			{
				blocks[at] = blocks[used - 1];
				used--;
				break;
			}
		}

		LeaveCriticalSection(&lock);
	}
}

static void HeldBytes_Start()
{
	if (held_bytes_started)
	{
		return;
	}

	InitializeCriticalSection(&held_bytes_followed::lock);

	// A test that can't follow the blocks would read zero every time, and every leak check would pass. It stops instead.
	if (__sanitizer_install_malloc_and_free_hooks(held_bytes_followed::Taken, held_bytes_followed::LetGo) == 0)
	{
		fputs("FAILED  held_bytes.h: the sanitizer would not take the hooks that follow the big blocks, so no leak could be seen\n", stdout);
		exit(1);
	}

	held_bytes_started = true;
}

static long long HeldBytesNow()
{
	EnterCriticalSection(&held_bytes_followed::lock);

	long long sum = held_bytes_followed::notFollowed;

	for (int at = 0; at < held_bytes_followed::used; at++)
	{
		sum += (long long)held_bytes_followed::blocks[at].size;
	}

	LeaveCriticalSection(&held_bytes_followed::lock);

	return sum;
}

#else

static void HeldBytes_Start()
{
	held_bytes_started = true;
}

static long long HeldBytesNow()
{
	PROCESS_MEMORY_COUNTERS_EX counters = {};

	counters.cb = sizeof(counters);
	GetProcessMemoryInfo(GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS *)&counters, sizeof(counters));

	return (long long)counters.PrivateUsage;
}

#endif

static long long HeldBytes()
{
	if (!held_bytes_started)
	{
		fputs("FAILED  held_bytes.h: HeldBytes() was asked before HeldBytes_Start(), the first line of main\n", stdout);
		exit(1);
	}

	return HeldBytesNow();
}

#endif
