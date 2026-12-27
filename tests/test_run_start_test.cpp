// test_run_start_test.cpp: WHERE A TEST RUN STARTS ON A MAP THAT HAS NO SINGLE-PLAYER START, the pure rule (avpx/game/levels/test_run_start.h).
// Written 2026-12-23 for the AvP port.
// Tried: what counts as a start; the species' own start before another's; the first of two as good; a level with none; and the level loader's
// own text, that it asks only for a test run's map and holds the place to the level's limits.
//
// Each check prints "ok" or "FAILED"; the last line says "<n> checks, <m> failed", and the test gives back 1 when any failed.

#include <stdio.h>

#include <fstream>
#include <sstream>
#include <string>

#include "test_run_start.h"

static int checks = 0, checksFailed = 0;

static void Check(bool ok, std::string const &what)
{
	checks++;
	checksFailed += ok ? 0 : 1;
	printf("  %s  %s\n", ok ? "ok    " : "FAILED", what.c_str());
}

static std::string ReadWholeFile(const char *path)
{
	std::ifstream file(path, std::ios::binary);
	std::stringstream all;

	all << file.rdbuf();

	return all.str();
}

static bool Has(std::string const &text, const char *words)
{
	return text.find(words) != std::string::npos;
}

struct Generator
{
	int type;
	uint32_t flags;
};

// The loader's own walk: the first of the best, or -1 for none
static int Chosen(Generator const *generators, int count, uint32_t speciesFlag)
{
	int best = -1, bestIs = kTestRunStartNot;

	for (int g = 0; g < count; g++)
	{
		int const howGood = TestRunStart_HowGood(generators[g].type, generators[g].flags, speciesFlag);

		if (TestRunStart_Takes(bestIs, howGood))
		{
			best = g;
			bestIs = howGood;
		}
	}

	return best;
}

int main()
{
	uint32_t const start = kTestRunStartFlag;

	puts("What counts as a start:");

	Check(TestRunStart_HowGood(0, start | kTestRunStartForMarine, kTestRunStartForMarine) == kTestRunStartThisSpecies, "a start for the species played is the best");
	Check(TestRunStart_HowGood(0, start | kTestRunStartForAlien, kTestRunStartForMarine) == kTestRunStartOtherSpecies, "a start for another species is second best");
	Check(TestRunStart_HowGood(0, start, kTestRunStartForPredator) == kTestRunStartOtherSpecies, "a start flagged for no species at all is still a start");
	Check(TestRunStart_HowGood(0, kTestRunStartForMarine, kTestRunStartForMarine) == kTestRunStartNot, "a generator that isn't flagged as a start is none, whatever species it makes");
	Check(TestRunStart_HowGood(3, start | kTestRunStartForMarine, kTestRunStartForMarine) == kTestRunStartNot, "a generator of another type is none, flagged or not (level_kind.h counts starts the same way)");
	Check(TestRunStart_HowGood(0, 0xffffffffu, kTestRunStartForAlien) == kTestRunStartThisSpecies && TestRunStart_HowGood(-1, 0xffffffffu, kTestRunStartForAlien) == kTestRunStartNot,
	      "every flag set, and a type that can't be real: still one of the three answers");

	puts("Which one is taken:");

	Generator const mixed[5] = { { 0, kTestRunStartForMarine }, { 0, start | kTestRunStartForAlien }, { 0, start | kTestRunStartForMarine }, { 0, start | kTestRunStartForMarine }, { 0, start | kTestRunStartForAlien } };

	Check(Chosen(mixed, 5, kTestRunStartForMarine) == 2, "a marine starts at the first start for marines, though an alien's comes before it");
	Check(Chosen(mixed, 5, kTestRunStartForAlien) == 1, "an alien at the first start for aliens");
	Check(Chosen(mixed, 5, kTestRunStartForPredator) == 1, "a predator, with no start of its own, at the first start of any");
	Check(Chosen(mixed, 1, kTestRunStartForMarine) == -1 && Chosen(mixed, 0, kTestRunStartForMarine) == -1, "a level with no start, or no generator: none");
	Check(!TestRunStart_Takes(kTestRunStartThisSpecies, kTestRunStartThisSpecies) && !TestRunStart_Takes(kTestRunStartNot, kTestRunStartNot) &&
	      TestRunStart_Takes(kTestRunStartOtherSpecies, kTestRunStartThisSpecies), "one as good never takes the place of the one before it; a better one does");

	puts("The word the run's result gives for where the player started:");

	Check(std::string(TestRunStart_Word(kTestRunStartedAtItsOwn)) == "own" && std::string(TestRunStart_Word(kTestRunStartedAtThisSpecies)) == "multiplayer" &&
	      std::string(TestRunStart_Word(kTestRunStartedAtOtherSpecies)) == "multiplayer_other_species" && std::string(TestRunStart_Word(kTestRunStartedAtNone)) == "none_so_0_0_0",
	      "one word for each start, none with a space in it (a result's line is words with = between)");
	Check(std::string(TestRunStart_Word(kTestRunStartedNowhereYet)) == "not_loaded" && std::string(TestRunStart_Word(-7)) == "not_loaded" && std::string(TestRunStart_Word(99)) == "not_loaded",
	      "and a level never loaded, or a number that is none of them, says not_loaded");

	puts("The level loader's own text (avpx/game/levels/projload.cpp):");

	std::string const loader = ReadWholeFile("avpx/game/levels/projload.cpp");
	size_t const from = loader.find("static void StartAtAMultiplayerStart(");
	size_t const to = loader.find("void setup_paths(", from == std::string::npos ? 0 : from);
	std::string const part = from == std::string::npos || to == std::string::npos ? std::string() : loader.substr(from, to - from);

	Check(!part.empty(), "the loader has the part that starts a test run at a multiplayer start");
	Check(Has(part, "if (pChunk && CustomMaps_PlayingATestRunsMap())"), "it is asked only for a test run's own map, and only when the level has its objects");
	Check(Has(part, "TestRunStart_HowGood(generator->type, (uint32_t)generator->flags, speciesFlag)") && Has(part, "if (TestRunStart_Takes(bestIs, howGood))"),
	      "each generator is judged by the rule here, and the first of the best kept");
	Check(Has(part, "PlayerStartLocation.vx = ScaledWithin(best->location.x, local_scale, kScaledPlaceMost,") &&
	      Has(part, "PlayerStartLocation.vy = ScaledWithin(best->location.y, local_scale, kScaledPlaceMost,") &&
	      Has(part, "PlayerStartLocation.vz = ScaledWithin(best->location.z, local_scale, kScaledPlaceMost,"), "the start's place is held to the level's limits, as every place read from a level is");
	Check(Has(part, "turn.EulerY = best->orientation & 4095;"), "and its turn to the 4096 steps of a full turn, whatever the file says");
	Check(Has(loader, "static_assert(kTestRunStartFlag == AVPGENFLAG_MULTIPLAYERSTART && kTestRunStartForMarine == AVPGENFLAG_AVPGAMEMODEMARINE &&"),
	      "the rule's flags are held to the level format's own by the compiler");

	Check(Has(part, "CustomMaps_ATestRunsMapStartedAt(kTestRunStartedAtNone);") &&
	      Has(part, "CustomMaps_ATestRunsMapStartedAt(bestIs == kTestRunStartThisSpecies ? kTestRunStartedAtThisSpecies : kTestRunStartedAtOtherSpecies);") &&
	      Has(part, "CustomMaps_ATestRunsMapStartedAt(kTestRunStartedAtItsOwn);"), "the loader says which start it used, each of the four ways, for the run's result");
	Check(Has(ReadWholeFile("avpx/testing/hudson/hudson.cpp"), "fprintf(file, \"mapstarts=any start=%s\\n\", TestRunStart_Word(CustomMaps_ATestRunsMapStart()));"),
	      "and the result of a mapstarts=any run has it on a line of its own");

	puts("The run's own -dev word (avpx/testing/hudson):");

	std::string const runner = ReadWholeFile("avpx/testing/hudson/hudson.cpp"), planText = ReadWholeFile("avpx/testing/hudson/hudson_plan.cpp");

	Check(Has(runner, "if (!CustomMaps_ATestRunAlsoLists(plan.customMap, sizeof(plan.customMap), HudsonRunIsOn))"),
	      "the list is told of the -dev word by the run's own being on");
	Check(!Has(runner, "extern int DevMode;"), "and never by the game's own switch, which is not set yet when a run checks its plan (it refused every such run)");
	Check(Has(planText, "return CommandLineHasWord(commandLine, \"-dev\") && CommandLineHasWord(commandLine, \"-hudson\");"), "a run is on only with -dev on the command line");

	printf("%d checks, %d failed\n", checks, checksFailed);

	return checksFailed ? 1 : 0;
}
