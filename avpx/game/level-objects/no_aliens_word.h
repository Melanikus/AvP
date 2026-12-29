// no_aliens_word.h: THE DEVELOPER'S WORD -noaliens (-dev -noaliens): the level's generators make no alien. Written 2026-12-28 for the AvP port. Pure: no renderer, no game state.
//
// WHAT IT DOES. A level's generators (bh_generator.cpp) make marines, civilians and aliens, each pick by its weight. With the word asked, a generator that has drawn an alien (a standard alien, a
// predalien or a praetorian) makes nothing that time. It skips AFTER the draw and the weights, so the skip itself adds and takes away no draw, and the generator's pick at that moment is the one it would make without the word. It is NOT a run that
// differs from one without the word only by the aliens: the aliens a level makes draw from the random stream themselves (bh_ais.cpp, bh_alien.cpp, bh_far.cpp), so from the first alien not made the stream
// parts by what that alien would have drawn, and the generators' next picks, the marines' choices and the rest move from then on. A run with the word is a run with no generator aliens. Skipping after
// the draw keeps the first divergence as late as it can be.
//
// WHAT IT DOES NOT TOUCH. The aliens the level itself places (its alien blocks, the queen, the facehuggers and the xenoborgs: the level's start counts them and the log says how many stay), the aliens
// a saved game holds, and the game's own command that makes an alien bot.
//
// WHERE IT IS LET GO. Only in a game nobody else can be in (Net_NobodyElseCanBeHere: single player, or a skirmish with no socket open and no other player), like the developer's views: in a game
// anyone else can be in the generators make their aliens as always, so a word on one machine can never change the game of the others. The word does nothing without -dev (winmain.cpp).
#pragma once

#include <limits.h>
#include <stdio.h>

#include <string>

namespace NoAliens
{
	// Whether the word was asked (and -dev was on): set once, at the start, by winmain.cpp
	inline bool &AskedFlag()
	{
		static bool asked = false;

		return asked;
	}

	inline void Ask(bool asked)
	{
		AskedFlag() = asked;
	}

	inline bool Asked()
	{
		return AskedFlag();
	}

	// Whether a generator that has drawn an alien makes none now: the word is asked, and nobody else can be in the game
	inline bool GeneratorsMakeNone(bool nobodyElseCanBeHere)
	{
		return AskedFlag() && nobodyElseCanBeHere;
	}

	// How many draws of an alien have made none in this level, so the log can say so (the proof that a generator really skipped)
	inline int &SkippedCount()
	{
		static int skipped = 0;

		return skipped;
	}

	// A level starts: the count of draws that made none begins again
	inline void StartLevel()
	{
		SkippedCount() = 0;
	}

	// One more draw made none. Gives back the count when the log is to say it (the 1st, 10th, 100th, 1000th, and so on, so a busy level's log stays short), else 0
	inline int NoteSkipped()
	{
		if (SkippedCount() < INT_MAX)   // held at the most, so a count is never a signed overflow
		{
			SkippedCount()++;
		}

		int const count = SkippedCount();
		int tens = 1;

		while (tens < count && tens <= 100000000)
		{
			tens *= 10;
		}

		return tens == count ? count : 0;
	}

	// What a level places by itself, counted from its strategy blocks when the hive starts (bh_generator.cpp's InitHive)
	struct Placed
	{
		int generators;
		int aliens;
		int queens;
		int facehuggers;
		int xenoborgs;
	};

	// The log's line at the start of a level for the asked word: what the word covers, and what the level places that stays (so whoever reads the log sees what is still there). In a game anyone else can be
	// in, the line says the word is let go and the generators make aliens as always.
	inline std::string LevelLine(Placed const &placed, bool nobodyElseCanBeHere)
	{
		char text[320];

		if (!nobodyElseCanBeHere)
		{
			snprintf(text, sizeof(text), "no aliens: -noaliens is let go in a game anyone else can be in, so the %d generators make aliens as always", placed.generators);

			return text;
		}

		int const stay = placed.aliens + placed.queens + placed.facehuggers + placed.xenoborgs;

		snprintf(text, sizeof(text), "no aliens: -noaliens, the %d generators make no alien (standard, predalien, praetorian); the %d the level places stay (%d aliens, %d queens, %d facehuggers, %d xenoborgs)",
			placed.generators, stay, placed.aliens, placed.queens, placed.facehuggers, placed.xenoborgs);

		return text;
	}

	// The log's line for a draw that made none, the count being the one NoteSkipped gave back
	inline std::string SkipLine(int count)
	{
		return "no aliens: generators have drawn an alien and made none " + std::to_string(count) + (count == 1 ? " time" : " times") + " this level (-noaliens)";
	}

	// The log's line when the word is read at the start of the game
	inline char const *WordLine()
	{
		return "developer tools: -noaliens is on: the level's generators make no alien, in a game nobody else can be in";
	}
}
