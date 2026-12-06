// The test for a pheromone pod picked up twice: its case in the pickup switch had no break, so it fell into the next kind's.
// Written 2026-12-06 for the AvP port.
//
// THE BUG. When the player walks into a simple object, MaintainPlayersInventory (inventory.cpp) picks a case by the object's type, which
// comes from the level file, and the case removes the object from the level (RemovePickedUpObject). Type 12, a pheromone pod
// (IOT_PheromonePod, pvisible.h), had no break at the end of its case, so it went on into the next one, a special pickup's, and the pod
// was removed a second time in the same moment. Each removal plays the pickup sound and sends the object's "picked up" event, if the level
// gave it one (LevelEvents_Happened and RequestState); in a network game it also tells the other players the object was picked up, and
// sets it to come back. So a pod's sound played twice, its event was sent twice, and the other players heard of it twice. No memory is
// reached: the second removal only marks again what the first one marked (DestroyAnyStrategyBlock, KillInanimateObjectForRespawn). But
// an event sent twice is not the same as once: a message prints its text and starts its film again, and a light that swaps its state
// swaps back. The 93 level files of the Steam game have no pheromone pod; a new level, or a crafted one, can have one.
//
// WHAT IT TESTS
//
// Walking into a pod needs a running game with such a level, so this test reads the game's own source instead, as
// tests/ammo_pickup_number_test.cpp does, and fails if the fix is taken away. It reads the switch on the object's type in
// MaintainPlayersInventory, and follows each case as the program would, from its label to the first break after it:
//   1. it finds the kinds of thing the player can pick up, the pheromone pod among them (so the checks below have something to look at);
//   2. each kind, followed to its break, removes the object once: one RemovePickedUpObject, never two. Each kind is a line of its own, so
//      one that falls into the next shows by name.
// The test looks for the code as it's written, so a change of spelling, the same in meaning, fails it too: change the text here with it.
//
// HOW IT RUNS
//
// tests/build.ps1 compiles this, and the program gives back a non-zero result if any check failed. It needs no game files. /FC in its
// settings is how the source files are found.
//
// RED FIRST: on 537ea9db, check 2 fails for the pheromone pod (two removals), and passes for the 11 other kinds.
#include <stdio.h>

#include <fstream>
#include <sstream>
#include <string>
#include <vector>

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

// How many times a piece of text is in another
static int CountOf(std::string const &text, std::string const &what)
{
	int count = 0;

	for (std::string::size_type at = text.find(what); at != std::string::npos; at = text.find(what, at + what.size()))
	{
		count++;
	}

	return count;
}

// One case of the switch: its label's name, and where the label starts
struct CaseLabel
{
	std::string name;
	std::string::size_type at;
};

// Every case label in the switch's text: the word "case" with a space or a tab before it, then a space or "(", up to the ':'
static std::vector<CaseLabel> CaseLabels(std::string const &theSwitch)
{
	std::vector<CaseLabel> labels;
	std::string const word = "case";

	for (std::string::size_type at = theSwitch.find(word); at != std::string::npos; at = theSwitch.find(word, at + word.size()))
	{
		bool const startsAWord = at > 0 && (theSwitch[at - 1] == ' ' || theSwitch[at - 1] == '\t');
		bool const isALabel = at + word.size() < theSwitch.size() &&
			(theSwitch[at + word.size()] == ' ' || theSwitch[at + word.size()] == '(');
		std::string::size_type const colon = theSwitch.find(':', at);

		if (startsAWord && isALabel && colon != std::string::npos)
		{
			std::string name = theSwitch.substr(at + word.size(), colon - at - word.size());
			std::string plainName;

			for (char const letter : name)
			{
				if (letter != ' ' && letter != '(' && letter != ')')
				{
					plainName += letter;
				}
			}

			labels.push_back({ plainName, at });
		}
	}

	return labels;
}

static void TestEachKindIsPickedUpOnce()
{
	puts("The things the player walks into and picks up (inventory.cpp MaintainPlayersInventory):");

	std::string const inventory = Between(ReadSourceFile("3dc/avp/inventory.cpp"), "void MaintainPlayersInventory(void)\n{", "\n}\n");
	std::string const theSwitch = Between(inventory, "switch(objStatPtr->typeId)", "default: ;");
	std::vector<CaseLabel> const labels = CaseLabels(theSwitch);

	bool podFound = false;

	for (CaseLabel const &label : labels)
	{
		if (label.name == "IOT_PheromonePod")
		{
			podFound = true;
		}
	}

	Check(labels.size() > 1 && podFound,
		"it finds " + std::to_string(labels.size()) + " kinds to pick up, the pheromone pod among them, so the checks below have something to look at");

	std::string const removal = "RemovePickedUpObject(collidedWith)";

	for (CaseLabel const &label : labels)
	{
		// Followed as the program goes: from the label down to the first break, through any case below it that it falls into
		std::string::size_type const end = theSwitch.find("break;", label.at);
		std::string const path = theSwitch.substr(label.at, end == std::string::npos ? std::string::npos : end - label.at);
		int const removals = CountOf(path, removal);

		Check(removals == 1, label.name + ": followed to its break, it removes the object once (" + std::to_string(removals) +
			" removals): a case with no break falls into the next and removes it again, its sound and its event too");
	}
}

int main()
{
	TestEachKindIsPickedUpOnce();

	printf("%s\n", checksFailed ? "SOME CHECKS FAILED" : "all checks passed");
	return checksFailed ? 1 : 0;
}
