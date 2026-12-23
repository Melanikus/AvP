// WHERE A TEST RUN STARTS ON A MAP THAT HAS NO SINGLE-PLAYER START. Written 2026-12-23 for the AvP port.
//
// A custom map made for multiplayer may have no single-player start (the level's AVPSTART). It has multiplayer starts: generators of type 0
// flagged as a start, each flagged too for the species it is for. A test run may play one such map in single player (custom_maps.h, A TEST
// RUN'S MAP WITH MULTIPLAYER STARTS), and with no start of its own the player would be put at 0, 0, 0, which on most maps is outside every room.
// So the level loader asks here how good a start each generator is, in the level's own order, and takes the FIRST of the best:
//   2  a multiplayer start for the species played
//   1  a multiplayer start for another species
//   0  not a start
// Pure: it knows nothing of the game, so a test runs it (tests/test_run_start_test.cpp).

#pragma once

#include <stdint.h>

static const uint32_t kTestRunStartFlag = 0x40000000;          // AVPGENFLAG_MULTIPLAYERSTART in avp_chunk.hpp
static const uint32_t kTestRunStartForMarine = 0x00000800;     // AVPGENFLAG_AVPGAMEMODEMARINE
static const uint32_t kTestRunStartForAlien = 0x00001000;      // AVPGENFLAG_AVPGAMEMODEALIEN
static const uint32_t kTestRunStartForPredator = 0x00002000;   // AVPGENFLAG_AVPGAMEMODEPREDATOR

static const int kTestRunStartNot = 0;
static const int kTestRunStartOtherSpecies = 1;
static const int kTestRunStartThisSpecies = 2;

// How good a start this generator is for a player of the species whose flag is given
static inline int TestRunStart_HowGood(int type, uint32_t flags, uint32_t speciesFlag)
{
	if (type != 0 || !(flags & kTestRunStartFlag))
	{
		return kTestRunStartNot;
	}

	return (flags & speciesFlag) ? kTestRunStartThisSpecies : kTestRunStartOtherSpecies;
}

// WHERE THE RUN'S MAP STARTED ITS PLAYER, for the run's result: one word each, so a run that starts outside every room (a black picture) says why on its
// scorecard and not only in the level's log
static const int kTestRunStartedNowhereYet = 0;      // the level has not been loaded
static const int kTestRunStartedAtItsOwn = 1;        // the map's own single-player start
static const int kTestRunStartedAtThisSpecies = 2;   // its first multiplayer start for the species played
static const int kTestRunStartedAtOtherSpecies = 3;  // its first multiplayer start, which is another species'
static const int kTestRunStartedAtNone = 4;          // it has no start of either kind: 0, 0, 0

static inline const char *TestRunStart_Word(int started)
{
	switch (started)
	{
		case kTestRunStartedAtItsOwn: return "own";
		case kTestRunStartedAtThisSpecies: return "multiplayer";
		case kTestRunStartedAtOtherSpecies: return "multiplayer_other_species";
		case kTestRunStartedAtNone: return "none_so_0_0_0";
		default: return "not_loaded";
	}
}

// Whether a generator this good takes the place of the best so far. Only a better one does, so of two as good the first stays.
static inline bool TestRunStart_Takes(int bestSoFar, int howGood)
{
	return howGood > bestSoFar;
}
