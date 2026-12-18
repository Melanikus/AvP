// The test for a crash a level's objects could cause: an object that blows up the base read the damage done to it when there was none.
// Written 2026-12-06 for the AvP port.
//
// THE CRASH. A level file says what each of its simple objects is (its type), how much it takes to destroy it (its integrity) and whether it
// explodes (its flags), and none of the three is checked against the others (strategy_chunk.cpp, object_setup.cpp). Type 14 is an object that
// blows up the base when something that goes through armour hits it (IOT_HitMeAndIllDestroyBase, pvisible.h). Given the explosion flags and
// an integrity of 20 or less as well, it can be destroyed, and it explodes:
//   - shot down to no health, it starts a short timer and waits (InanimateObjectIsDamaged, pvisible.cpp);
//   - when the timer runs out, its behaviour calls InanimateObjectIsDamaged again with no damage at all, 0 (InanimateObjectBehaviour);
//   - the explosion is done, and the code goes on to the object's type, where type 14 read damage->Penetrative through that 0, and the
//     game crashed.
// This happens in single player and on a network game's host. On any other player's machine the damage is only sent to the host.
//
// WHAT IT TESTS
//
// The crash needs a running game with such a level, so this test reads the game's own source instead, as tests/npc_crashes_test.cpp does,
// and fails if the fix is taken away:
//   1. InanimateObjectIsDamaged reads through damage somewhere (so the check below has something to look at);
//   2. every one of those reads asks first whether there is a damage at all. With none, nothing went through armour, so the base stays.
//      The check reads the text, so it takes only one way of asking: "damage && " written just before the read, as in
//      damage && damage->Penetrative. A read guarded any other way (inside an if, or with damage != NULL) fails it too.
//
// HOW IT RUNS
//
// tests/build.ps1 compiles this, and the program gives back a non-zero result if any check failed. It needs no game files. /FC in its
// settings is how the source files are found.
//
// RED FIRST: on avpx_main 621d25ae, check 2 fails.
#include <stdio.h>

#include <fstream>
#include <sstream>
#include <string>

#include "source_slice.h"

static int checksFailed = 0;

static void Check(bool good, const std::string &what)
{
	printf("  %s  %s\n", good ? "ok" : "FAILED", what.c_str());

	if (!good)
	{
		checksFailed++;
	}
}

// One source file, with Windows line ends made plain so the text below can say what it means
static std::string ReadSourceFile(char const *name)
{
	std::string path = __FILE__;
	std::string::size_type const tests = path.rfind("tests");

	if (tests == std::string::npos)
	{
		return "";
	}

	std::ifstream file((path.substr(0, tests) + name).c_str(), std::ios::binary);
	std::stringstream all;
	all << file.rdbuf();

	std::string const text = all.str();
	std::string plain;
	plain.reserve(text.size());

	for (char const letter : text)
	{
		if (letter != '\r')
		{
			plain += letter;
		}
	}

	return plain;
}

// The text from one marker up to the next (source_slice.h). A marker that isn't there is a failed check of its own, named by the marker.
static std::string Between(std::string const &text, std::string const &from, std::string const &to)
{
	return SourceSlice(text, from, to, kSliceEndAfterTheStart, [](const std::string &why) { Check(false, why.c_str()); });
}

static void TestTheDamageIsThere()
{
	puts("The damage done to an object, when there may be none (pvisible.cpp InanimateObjectIsDamaged):");

	std::string const damaged = Between(ReadSourceFile("avpx/game/level-objects/pvisible.cpp"),
		"void InanimateObjectIsDamaged(STRATEGYBLOCK *sbPtr, DAMAGE_PROFILE *damage, int multiple)\n{", "\n}\n");

	std::string const read = "damage->";
	std::string const asked = "damage && ";
	int reads = 0;
	int unasked = 0;

	for (std::string::size_type at = damaged.find(read); at != std::string::npos; at = damaged.find(read, at + 1))
	{
		reads++;

		if (at < asked.size() || damaged.compare(at - asked.size(), asked.size(), asked) != 0)
		{
			unasked++;
		}
	}

	Check(reads > 0, "it reads through damage somewhere (type 14's damage->Penetrative), so the next check has something to look at");
	Check(unasked == 0,
		"every read through damage asks first whether there is one: an exploding type 14 object came back with none, 0, and read through it");
}

int main()
{
	TestTheDamageIsThere();

	printf("%s\n", checksFailed ? "SOME CHECKS FAILED" : "all checks passed");
	return checksFailed ? 1 : 0;
}
