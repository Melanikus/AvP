// The test of avpx/game/levels/level_numbers.h: sums the game does with numbers from a level file, worked out with nothing left undefined.
// Written 2026-12-06 for the AvP port.
//
// THE PROBLEM. A level file is hostile input, and four of the game's lines did sums with its numbers that C++ leaves undefined for a
// big one: a track's health times its integrity (bh_track.cpp), a placed hierarchy's time in milliseconds made the game's parts of a
// second (object_setup.cpp), the number a hierarchy's sequence is named by (hmodel.cpp, GetSequenceID), and a hierarchy's own
// sequence times (projload.cpp, build_time_list). The game's own levels and models are far inside every limit (survey below), so
// none is refused: each sum is now done so that every number has an answer.
//
// WHAT IT TESTS
//
//   1. A track's health: every integrity the game's own tracks use (0, 1, 3 and 5) gives 655,360 times it, as before; so does every one
//      from -3,276 to 3,276, where the old answer fitted an int; one past that, either way, gives the nearest end of an int, which still
//      says what the number did (a track that can't be broken keeps health, one that breaks at the first hit has none).
//   2. A sequence's time: the game's own three (16,000, 27,500 and 63,000 ms) give what they gave; every time whose answer fits an int
//      gives the exact sum, cut off toward 0; past an int's reach it's held; a time of 0 or less stays 0 or less.
//   3. A sequence's name: every pair the game's own files use (types 0 to 22, sub-sequences 0 to 53) gives sub-sequence x 65,536 + type,
//      and each pair its own name; any two numbers, negative or big, give the same 32 bits as the old line did on this compiler.
//   4. The game's lines use these rules, and the old ones are gone, so 1 to 3 and 5 test the game's own sums.
//   5. A hierarchy's own sequence time: every time in the models we have (0 to 6,700 ms) gives what it gave, and so does every time
//      from -32,767 to 32,767 ms, against the old line, all whole numbers, run here where it fits an int.
// The test looks for the code as it's written, so a change of spelling, the same in meaning, fails 4: change the text here with it.
//
// THE SURVEY (2026-12-06, every .rif in the stock copy's avp_rifs and avp_huds, 86 of them as Steam's depot manifest has them, and 5
// models it doesn't have): 102 tracks that can break, integrity 0 to 5; 3 placed hierarchy sequences, 16,000 to 63,000 ms; 45,600
// sequence names, types 0 to 22, sub-sequences 0 to 53; 51 OBASEQTM times, all in the 5 models Steam doesn't ship, 15 different
// ones from 0 to 6,700 ms.
//
// HOW IT RUNS
//
// tests/build.ps1 compiles this, and the program gives back a non-zero result if any check failed. It needs no game files. /FC in its
// settings is how the game's source files are found.
//
// RED FIRST: on b6c66634 with this test and level_numbers.h added, the three checks of 4 fail, and the others pass. Inside their limits
// the old lines give what the rules give, and the game's own files have no number outside them, so only 4, which reads the game, can
// tell the old lines from the new. Then on b676e8d9 with 5 and projload.cpp's check in 4 added, that one check fails, and 5 passes.

#include <limits.h>
#include <stdio.h>

#include <fstream>
#include <set>
#include <sstream>
#include <string>

#include "level_numbers.h"

static int checks = 0;
static int checksFailed = 0;

static void Check(bool passed, std::string const &what)
{
	checks++;
	printf("  %s  %s\n", passed ? "ok    " : "FAILED", what.c_str());

	if (!passed)
	{
		checksFailed++;
	}
}

// An object's health as the game starts it (bh_types.cpp, I_NPC_DefaultInanimate: 10, made 65,536ths)
static int const DefaultHealth = 10 << 16;

static void TestTrackHealth()
{
	printf("1. A track's health:\n");

	Check(LevelNumbers_TrackHealth(DefaultHealth, 0) == 0 && LevelNumbers_TrackHealth(DefaultHealth, 1) == 655360 &&
		LevelNumbers_TrackHealth(DefaultHealth, 3) == 1966080 && LevelNumbers_TrackHealth(DefaultHealth, 5) == 3276800,
		"the integrities the game's own tracks use, 0, 1, 3 and 5, give 655,360 times each, as before");

	bool same = true;

	for (int integrity = -3276; integrity <= 3276; integrity++)
	{
		same = same && LevelNumbers_TrackHealth(DefaultHealth, integrity) == DefaultHealth * integrity;
	}

	Check(same, "every integrity from -3,276 to 3,276, where the old product fits an int, gives the same health as the old line");
	Check(LevelNumbers_TrackHealth(DefaultHealth, 3277) == INT_MAX && LevelNumbers_TrackHealth(DefaultHealth, INT_MAX) == INT_MAX,
		"3,277 and up, which overflowed: the most an int holds (above 20 the track can't be broken, and keeps health)");
	Check(LevelNumbers_TrackHealth(DefaultHealth, -3277) == INT_MIN && LevelNumbers_TrackHealth(DefaultHealth, INT_MIN) == INT_MIN,
		"-3,277 and down, which overflowed: the least an int holds (below 1 the track breaks at the first hit, and has no health)");

	bool meaning = true;
	int const integrities[] = { INT_MIN, -3277, -3276, -21, -1, 0, 1, 20, 21, 3276, 3277, INT_MAX };

	for (int const integrity : integrities)
	{
		int const health = LevelNumbers_TrackHealth(DefaultHealth, integrity);
		meaning = meaning && (integrity >= 1 ? health > 0 : health <= 0);
	}

	Check(meaning, "any integrity of 1 or more gives health, and any below 1 none, so the number means what it did");
}

static void TestSequenceTime()
{
	printf("2. A placed hierarchy sequence's time:\n");

	Check(LevelNumbers_SequenceTime(16000, 65536) == 1048576 && LevelNumbers_SequenceTime(27500, 65536) == 1802240 &&
		LevelNumbers_SequenceTime(63000, 65536) == 4128768,
		"the game's own three, 16,000, 27,500 and 63,000 ms, give 1,048,576, 1,802,240 and 4,128,768, as the old line did");

	// The exact sum, cut off toward 0, is the whole number between the answer and 0 that's nearest the answer: for a time of 0 or more,
	// answer x 1,000 is at most milliseconds x 65,536, and (answer + 1) x 1,000 is more; for a time below 0, the other way round
	int wrong = 0;

	for (long long milliseconds = -32768000; milliseconds <= 32767999; milliseconds++)
	{
		long long const answer = LevelNumbers_SequenceTime((int)milliseconds, 65536), sum = milliseconds * 65536;
		bool const exact = milliseconds >= 0 ? answer * 1000 <= sum && (answer + 1) * 1000 > sum :
			answer * 1000 >= sum && (answer - 1) * 1000 < sum;

		if (!exact)
		{
			wrong++;
		}
	}

	Check(wrong == 0, "every time whose answer fits an int, -32,768,000 to 32,767,999 ms, gives the exact sum, cut off toward 0 (" +
		std::to_string(wrong) + " don't)");
	Check(LevelNumbers_SequenceTime(1, 65536) == 65 && LevelNumbers_SequenceTime(-1, 65536) == -65,
		"what's after the point is cut off, toward 0, as the old line did: 1 ms is 65, -1 ms is -65");
	Check(LevelNumbers_SequenceTime(32767999, 65536) == 2147483582 && LevelNumbers_SequenceTime(-32768000, 65536) == INT_MIN,
		"the last times whose answer fits an int give it");
	Check(LevelNumbers_SequenceTime(32768000, 65536) == INT_MAX && LevelNumbers_SequenceTime(INT_MAX, 65536) == INT_MAX,
		"32,768,000 ms and up, past an int: the most an int holds");
	Check(LevelNumbers_SequenceTime(-32768001, 65536) == INT_MIN && LevelNumbers_SequenceTime(INT_MIN, 65536) == INT_MIN,
		"-32,768,001 ms and down: the least an int holds");

	bool ownTime = true;
	int const times[] = { INT_MIN, -32768001, -1000, -1, 0 };

	for (int const milliseconds : times)
	{
		ownTime = ownTime && LevelNumbers_SequenceTime(milliseconds, 65536) <= 0;
	}

	Check(ownTime, "a time of 0 or less stays 0 or less, which the game reads as the sequence's own time");
}

// The low 32 bits of sub_sequence x 65,536 + sequence_type, as an int: the sum worked out in 64 bits, its low 32 bits kept, and the upper
// half of those made negative. This compiler's old line kept just those bits (a probe of it is in the hand-over's proofs).
static int SameBits(int sequence_type, int sub_sequence)
{
	unsigned long long const low = (unsigned long long)((long long)sub_sequence * 65536 + sequence_type) & 0xFFFFFFFFULL;

	return low >= 0x80000000ULL ? (int)((long long)low - 0x100000000LL) : (int)low;
}

static void TestSequenceID()
{
	printf("3. A sequence's name:\n");

	bool stock = true;
	std::set<int> names;

	for (int type = 0; type <= 22; type++)
	{
		for (int sub = 0; sub <= 53; sub++)
		{
			stock = stock && LevelNumbers_SequenceID(type, sub) == sub * 65536 + type;
			names.insert(LevelNumbers_SequenceID(type, sub));
		}
	}

	Check(stock, "every pair the game's own files use, types 0 to 22 and sub-sequences 0 to 53: sub-sequence x 65,536 + type");
	Check(names.size() == (size_t)(23 * 54), "each of those 1,242 pairs has its own name");

	bool bits = true;
	int const ends[] = { INT_MIN, INT_MIN + 1, -65537, -65536, -65535, -32769, -32768, -1, 0, 1, 22, 32767, 32768, 65535, 65536,
		65537, INT_MAX - 1, INT_MAX };

	for (int const type : ends)
	{
		for (int sub = -70000; sub <= 70000; sub++)
		{
			bits = bits && LevelNumbers_SequenceID(type, sub) == SameBits(type, sub);
		}
	}

	for (int const sub : ends)
	{
		for (int type = -140000; type <= 140000; type++)
		{
			bits = bits && LevelNumbers_SequenceID(type, sub) == SameBits(type, sub);
		}
	}

	for (int const type : ends)
	{
		for (int const sub : ends)
		{
			bits = bits && LevelNumbers_SequenceID(type, sub) == SameBits(type, sub);
		}
	}

	Check(bits, "any two numbers, negative or big, give the sum's low 32 bits, as the old line did on this compiler");
	Check(LevelNumbers_SequenceID(0, -1) == -65536 && LevelNumbers_SequenceID(0, 32768) == INT_MIN &&
		LevelNumbers_SequenceID(-1, 0) == -1 && LevelNumbers_SequenceID(INT_MAX, 1) == INT_MIN + 65535,
		"for example: sub-sequence -1 is -65,536, sub-sequence 32,768 is the least int, and a sum past an int starts again from its least");
}

// ---- the game's own files, read as text ----

static std::string ReadSourceFile(char const *name)
{
	// /FC in this test's settings makes __FILE__ the whole path of this file, so the game's files can be found from it
	std::string path = __FILE__;
	std::string::size_type const tests = path.rfind("tests");

	if (tests == std::string::npos)
	{
		return "";
	}

	std::ifstream file((path.substr(0, tests) + name).c_str(), std::ios::binary);
	std::stringstream all;
	all << file.rdbuf();

	// Files here may have Windows' line ends, and what's looked for is written with plain ones
	std::string text = all.str(), plain;

	for (char const c : text)
	{
		if (c != '\r')
		{
			plain += c;
		}
	}

	return plain;
}

static bool Has(std::string const &text, char const *what)
{
	return text.find(what) != std::string::npos;
}

static void TestTheGamesLines()
{
	printf("4. The game's lines use these rules:\n");

	std::string const track = ReadSourceFile("avpx/game/level-objects/bh_track.cpp");
	Check(Has(track, "\tsbptr->SBDamageBlock.Health = LevelNumbers_TrackHealth(sbptr->SBDamageBlock.Health, to_tt->integrity);\n") &&
		!Has(track, "Health*=to_tt->integrity"), "bh_track.cpp: a track's health, times its integrity, is LevelNumbers_TrackHealth's");

	std::string const setup = ReadSourceFile("avpx/game/levels/object_setup.cpp");
	Check(Has(setup, "\t\tph_seq->time = LevelNumbers_SequenceTime(phsc->time, ONE_FIXED);\n") && !Has(setup, "(float)phsc->time"),
		"object_setup.cpp: a placed hierarchy sequence's time is LevelNumbers_SequenceTime's, with the game's ONE_FIXED");

	std::string const model = ReadSourceFile("avpx/engine/world/hmodel.cpp");
	Check(Has(model, "int GetSequenceID(int sequence_type, int sub_sequence)\n{\n"
		"\treturn LevelNumbers_SequenceID(sequence_type, sub_sequence);\n}\n"),
		"hmodel.cpp: GetSequenceID gives LevelNumbers_SequenceID's name");

	std::string const load = ReadSourceFile("avpx/game/levels/projload.cpp");
	Check(Has(load, "\t\tint time = LevelNumbers_SequenceTime(seqi()->get_sequence_time(), ONE_FIXED);\n") &&
		!Has(load, "get_sequence_time()*ONE_FIXED"),
		"projload.cpp: a hierarchy's own sequence time is LevelNumbers_SequenceTime's, with the game's ONE_FIXED");
}

// The old line, projload.cpp at b6c66634 (build_time_list), all whole numbers: defined for every time it's run with here
static int OldOwnSequenceTime(int milliseconds)
{
	return (milliseconds * 65536) / 1000;
}

static void TestOwnSequenceTime()
{
	printf("5. A hierarchy's own sequence time (OBASEQTM):\n");

	// every different time in the 51 OBASEQTM of the models we have (none in Steam's files)
	int const inTheModels[] = { 0, 300, 400, 500, 600, 700, 800, 1000, 1200, 1500, 2000, 2500, 3000, 5000, 6700 };
	bool models = true;

	for (int const milliseconds : inTheModels)
	{
		models = models && LevelNumbers_SequenceTime(milliseconds, 65536) == OldOwnSequenceTime(milliseconds);
	}

	Check(models && LevelNumbers_SequenceTime(6700, 65536) == 439091,
		"the 15 times in the models we have, 0 to 6,700 ms, give what the old line gave (6,700 ms is 439,091)");

	int differ = 0;

	for (int milliseconds = -32767; milliseconds <= 32767; milliseconds++)
	{
		if (LevelNumbers_SequenceTime(milliseconds, 65536) != OldOwnSequenceTime(milliseconds))
		{
			differ++;
		}
	}

	Check(differ == 0, "every time from -32,767 to 32,767 ms, where the old line fits an int, gives what it gave (" +
		std::to_string(differ) + " differ)");
	Check(LevelNumbers_SequenceTime(32768, 65536) == 2147483, "32,768 ms, where the old line ran past an int: 2,147,483");
}

int main()
{
	TestTrackHealth();
	TestSequenceTime();
	TestSequenceID();
	TestTheGamesLines();
	TestOwnSequenceTime();

	printf("%d checks, %d failed\n", checks, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
