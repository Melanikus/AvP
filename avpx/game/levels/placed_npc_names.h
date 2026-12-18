// The names of the NPCs a level places, asked in one step whether a name is one of them (object_setup.cpp). Written 2026-12-06 for the
// AvP port.
//
// WHY: a link the level makes, from a switch or anything else to a thing it names, that finds nothing is written in the level's log,
// unless the name is one of the NPCs the level places: a machine that joined a network game makes none of them, and some are only made
// at another difficulty, so those find nothing on purpose (bh_types.cpp, SayLinkMissing). The game asked that by walking the level's
// whole list of what it places, for each link that found nothing, as the level starts and again each time a switch goes on or off. A
// level file can hold many of both, so N links and M things placed took N x M steps: a made-up level file of 12 MB took 21 seconds to
// start, and one of 33.5 MB took 465 seconds (measured 2026-12-06), and a switch press asked it all again. Now the NPCs' names are kept
// here as the list is made, and let go with it, so asking takes a time that grows only with the logarithm of their number.
//
// A sorted set, not a hash table: a level file is treated as hostile, and names chosen to land in one place of a hash table would make
// each question walk them all again.
//
// This file knows nothing about the game, so tests/placed_npc_names_test.cpp can try all of it.

#ifndef PLACED_NPC_NAMES_H
#define PLACED_NPC_NAMES_H

#include <stddef.h>
#include <string.h>

#include <set>

class PlacedNpcNames
{
public:
	// The number of bytes in a name: an object's ID in a level file (ObjectID, chunk_type.hpp), two 32-bit numbers
	static size_t const kNameBytes = 8;

	// An NPC placed with this name. The name is kNameBytes bytes; a name placed twice is kept once.
	void Add(void const *name)
	{
		names.insert(Key(name));
	}

	// Is this name, kNameBytes bytes, one of the NPCs placed?
	bool Has(void const *name) const
	{
		return names.count(Key(name)) != 0;
	}

	// The level's list of what it places is let go, and these with it
	void Forget()
	{
		names.clear();
	}

	// How many different names are kept
	size_t Count() const
	{
		return names.size();
	}

private:
	// The name's bytes as one number, so two names are the same number only when all their bytes are the same
	static unsigned long long Key(void const *name)
	{
		unsigned long long key = 0;
		memcpy(&key, name, kNameBytes);
		return key;
	}

	std::set<unsigned long long> names;
};

static_assert(sizeof(unsigned long long) == PlacedNpcNames::kNameBytes, "a name is held as one 64-bit number");

#endif
