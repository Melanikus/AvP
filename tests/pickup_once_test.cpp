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
// MaintainPlayersInventory, with its comments taken out, and follows each case as the program would: from its label down to the break
// that ends it, through any case below that it falls into. Only a break that is a statement of its own at the case's own level ends a
// case: not one inside braces opened after the label (a loop's, an if's), apart from a case's own block, and not the one statement of an
// if, an else, a for or a while.
//   1. it finds the kinds of thing the player can pick up, the pheromone pod among them (so the checks below have something to look at);
//   2. each kind, followed to its break, removes the object once: one RemovePickedUpObject, never two. Each kind is a line of its own, so
//      one that falls into the next shows by name;
//   3. the way a case is followed, tried on made-up switches: a case with its break removes once, and one whose break is only in a
//      comment, is an if's, or is a loop's own, falls into the next case and removes twice. Text in quotes isn't code either: a "}" or a
//      "; break;" in a string, or a '}' in a character, doesn't end a case, a \" doesn't close a string, and a removal named in a string
//      isn't one.
// The test looks for the code as it's written, so a change of spelling, the same in meaning, fails it too: change the text here with it.
//
// HOW IT RUNS
//
// tests/build.ps1 compiles this, and the program gives back a non-zero result if any check failed. It needs no game files. /FC in its
// settings is how the source files are found.
//
// RED FIRST: on 124ff98c, check 2 fails for the pheromone pod (two removals), and passes for the 11 other kinds; 1 and 3 pass. With the
// fix, but its break written as "// break;" or as "if (0) break;", check 2 fails for the pod again. On fe4de97e, check 3's four
// checks with quoted text fail: the text inside the quotes was kept, and read as code.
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

// The text with its comments taken out: from // to the end of the line, and from /* to */ (left as one space). What's inside quotes
// (a string's or a character's) is made spaces, and the quotes stay: so a // inside a string isn't taken for a comment, and a "}", a
// "break;" or a removal named in one isn't taken for code.
static std::string WithoutComments(std::string const &text)
{
	std::string plain;
	plain.reserve(text.size());
	std::string::size_type at = 0;

	while (at < text.size())
	{
		char const letter = text[at];
		bool const twoLeft = at + 1 < text.size();

		if (letter == '"' || letter == '\'')
		{
			// Up to the closing quote; a quote after a backslash doesn't close it. Each letter inside becomes a space.
			plain += text[at++];

			while (at < text.size() && text[at] != letter)
			{
				if (text[at] == '\\' && at + 1 < text.size())
				{
					plain += ' ';
					at++;
				}

				plain += text[at] == '\n' ? '\n' : ' ';
				at++;
			}

			if (at < text.size())
			{
				plain += text[at++];
			}
		}
		else if (letter == '/' && twoLeft && text[at + 1] == '/')
		{
			while (at < text.size() && text[at] != '\n')
			{
				at++;
			}
		}
		else if (letter == '/' && twoLeft && text[at + 1] == '*')
		{
			std::string::size_type const end = text.find("*/", at + 2);
			plain += ' ';
			at = end == std::string::npos ? text.size() : end + 2;
		}
		else
		{
			plain += text[at++];
		}
	}

	return plain;
}

// One case of the switch: its label's name, where the label starts, and where its ':' is
struct CaseLabel
{
	std::string name;
	std::string::size_type at;
	std::string::size_type colon;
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

			labels.push_back({ plainName, at, colon });
		}
	}

	return labels;
}

static bool IsSpace(char letter)
{
	return letter == ' ' || letter == '\t' || letter == '\n';
}

static bool IsPartOfAName(char letter)
{
	return (letter >= 'a' && letter <= 'z') || (letter >= 'A' && letter <= 'Z') || (letter >= '0' && letter <= '9') || letter == '_';
}

// Where the last character before this place that isn't a space is, or npos
static std::string::size_type LastLetterBefore(std::string const &text, std::string::size_type at)
{
	while (at > 0)
	{
		at--;

		if (!IsSpace(text[at]))
		{
			return at;
		}
	}

	return std::string::npos;
}

// Where the program goes from a case label: the text from the label down to the break that ends the case, through any case below that it
// falls into, or to the end of the switch. A break ends the case only when it is a statement of its own at the case's own level:
//   - no brace opened since the label is still open, apart from a case's own block (a "{" just after a case's ":"), so a loop's or an
//     if's own break doesn't end it;
//   - and what comes before it ends a statement or opens or closes a block (";", "{", "}", or a label's ":"), so the one statement of an
//     if ("if (...) break;"), an else, a for or a while doesn't end it either.
static std::string FollowedFrom(std::string const &theSwitch, std::vector<CaseLabel> const &labels, CaseLabel const &from)
{
	std::vector<bool> open; // each brace opened since the label, and whether it is a case's own block
	int notCaseBlocks = 0;
	std::string const breakWord = "break";

	for (std::string::size_type at = from.at; at < theSwitch.size(); at++)
	{
		char const letter = theSwitch[at];

		if (letter == '{')
		{
			std::string::size_type const before = LastLetterBefore(theSwitch, at);
			bool caseBlock = false;

			for (CaseLabel const &label : labels)
			{
				if (label.colon == before)
				{
					caseBlock = true;
				}
			}

			open.push_back(caseBlock);
			notCaseBlocks += caseBlock ? 0 : 1;
		}
		else if (letter == '}')
		{
			if (open.empty())
			{
				return theSwitch.substr(from.at, at - from.at);
			}

			notCaseBlocks -= open.back() ? 0 : 1;
			open.pop_back();
		}
		else if (theSwitch.compare(at, breakWord.size(), breakWord) == 0 && (at == 0 || !IsPartOfAName(theSwitch[at - 1])))
		{
			std::string::size_type after = at + breakWord.size();

			while (after < theSwitch.size() && IsSpace(theSwitch[after]))
			{
				after++;
			}

			std::string::size_type const before = LastLetterBefore(theSwitch, at);
			bool const ownStatement = before == std::string::npos || theSwitch[before] == ';' || theSwitch[before] == '{' ||
				theSwitch[before] == '}' || theSwitch[before] == ':';

			if (after < theSwitch.size() && theSwitch[after] == ';' && notCaseBlocks == 0 && ownStatement)
			{
				return theSwitch.substr(from.at, at - from.at);
			}
		}
	}

	return theSwitch.substr(from.at);
}

static std::string const kRemoval = "RemovePickedUpObject(collidedWith)";

// How many times a switch's case removes the object, followed as above; -1 if there is no such case
static int RemovalsIn(std::string const &theSwitch, std::string const &caseName)
{
	std::string const plain = WithoutComments(theSwitch);
	std::vector<CaseLabel> const labels = CaseLabels(plain);

	for (CaseLabel const &label : labels)
	{
		if (label.name == caseName)
		{
			return CountOf(FollowedFrom(plain, labels, label), kRemoval);
		}
	}

	return -1;
}

static void TestEachKindIsPickedUpOnce()
{
	puts("The things the player walks into and picks up (inventory.cpp MaintainPlayersInventory):");

	std::string const inventory = Between(ReadSourceFile("avpx/game/player/inventory.cpp"), "void MaintainPlayersInventory(void)\n{", "\n}\n");
	std::string const theSwitch = Between(inventory, "switch(objStatPtr->typeId)", "default: ;");
	std::vector<CaseLabel> const labels = CaseLabels(WithoutComments(theSwitch));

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

	for (CaseLabel const &label : labels)
	{
		int const removals = RemovalsIn(theSwitch, label.name);

		Check(removals == 1, label.name + ": followed to its break, it removes the object once (" + std::to_string(removals) +
			" removals): a case with no break falls into the next and removes it again, its sound and its event too");
	}
}

// A made-up switch of two cases, A and B, each removing the object; A ends with the text given
static std::string MadeUpSwitch(std::string const &endOfA)
{
	return "switch(objStatPtr->typeId)\n{\n\tcase(A):\n\t{\n\t\t" + kRemoval + ";\n" + endOfA + "\t}\n\tcase B:\n\t{\n\t\t" + kRemoval +
		";\n\t\tbreak;\n\t}\n\tdefault: ;";
}

static void TestTheWayACaseIsFollowed()
{
	puts("The way a case is followed, on made-up switches of two cases, A and B:");

	struct Ending
	{
		char const *text;
		int removals;
		char const *what;
	};

	Ending const endings[] = {
		{ "\t\tbreak;\n", 1, "A ends with its break: it removes once (the control)" },
		{ "\t\tif (AbleToPickupThis())\n\t\t{\n\t\t\tNote();\n\t\t}\n\t\tbreak;\n", 1, "A's break after an if's braces ends it: once" },
		{ "\t\t// break;\n", 2, "A's break only in a // comment doesn't end it: it falls into B, twice" },
		{ "\t\t/* break; */\n", 2, "A's break only in a /* */ comment doesn't end it: twice" },
		{ "\t\tif (0) break;\n", 2, "an if's break, with no braces, doesn't end A: twice" },
		{ "\t\tif (0) { break; }\n", 2, "an if's break, in its braces, doesn't end A: twice" },
		{ "\t\tif (1) Note(); else break;\n", 2, "an else's break doesn't end A: twice" },
		{ "\t\tfor (int i = 0; i < 1; i++) { break; }\n", 2, "a loop's own break, after the removal, doesn't end A: twice" },
		{ "\t\twhile (1) break;\n", 2, "a loop's one statement, a break, doesn't end A: twice" },
		{ "\t\tSay(\"}\");\n", 2, "a \"}\" in a string doesn't end A: twice" },
		{ "\t\tSay(\"; break;\");\n", 2, "a \"; break;\" in a string doesn't end A: twice" },
		{ "\t\tif (letter == '}') Note();\n", 2, "a '}' in a character doesn't end A: twice" },
		{ "\t\tSay(\"\\\"}\");\n", 2, "a \\\" doesn't close a string, so the \"}\" after it doesn't end A: twice" },
	};

	for (Ending const &ending : endings)
	{
		int const removals = RemovalsIn(MadeUpSwitch(ending.text), "A");
		Check(removals == ending.removals, std::string(ending.what) + " (" + std::to_string(removals) + ")");
	}

	// The loop's own break before the removal, and A's break taken out: the removal is still followed to, and on into B
	std::string const loopFirst = "switch(objStatPtr->typeId)\n{\n\tcase(A):\n\t{\n\t\tfor (;;) { break; }\n\t\t" + kRemoval +
		";\n\t}\n\tcase B:\n\t{\n\t\t" + kRemoval + ";\n\t\tbreak;\n\t}\n\tdefault: ;";
	int const removals = RemovalsIn(loopFirst, "A");
	Check(removals == 2, "a loop's own break, before the removal, doesn't end A: twice (" + std::to_string(removals) + ")");

	// A removal named in a string isn't one: A, with its break, removes once
	int const named = RemovalsIn(MadeUpSwitch("\t\tSay(\"" + kRemoval + "\");\n\t\tbreak;\n"), "A");
	Check(named == 1, "a removal named in a string isn't one: A with its break removes once (" + std::to_string(named) + ")");
}

int main()
{
	TestEachKindIsPickedUpOnce();
	TestTheWayACaseIsFollowed();

	printf("%s\n", checksFailed ? "SOME CHECKS FAILED" : "all checks passed");
	return checksFailed ? 1 : 0;
}
