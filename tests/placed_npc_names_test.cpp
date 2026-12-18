// The placed NPC names test: whether a name is one of the NPCs a level places is answered in a time that grows with the logarithm of
// their number, not with the number of things the level places, and the answer is the one the game always gave.
// Written 2026-12-06 for the AvP port.
//
// WHAT IT TESTS
//
// A link a level makes that finds nothing is written in the level's log, unless its name is one of the NPCs the level places (bh_types.cpp,
// SayLinkMissing), as the level starts and each time a switch goes on or off. The game asked that by walking the level's whole list of
// what it places, so N links that find nothing and M things placed took N x M steps (a made-up level file of 33.5 MB took 465 seconds to
// start, measured 2026-12-06). placed_npc_names.h keeps the NPCs' names in a sorted set as the list is made.
//
// 1. The time: Few NPCs placed and Few names asked about that aren't one of them, then eight times as many (Many). Many take less than
//    24 times as long, and 10 ms more (a set takes about 10 times as long, and walking the list 64), and less than a second.
// 2. What it answers, against the game's way before, written out here (TheOldWay: the list walked for each name, an NPC's name counting):
//    a. a name placed is there, and one not placed isn't; a name that differs from a placed one in any one of its 8 bytes isn't there,
//       whatever its bytes are (0 and 255 too);
//    b. a name placed twice is kept once, and is there;
//    c. once the list is let go, no name is there, and the next level's names are;
//    d. many levels of random things placed (NPCs and others, names repeated) and random names asked about: the same answers as TheOldWay.
// 3. The game uses it, by reading object_setup.cpp: the set is kept beside the level's list, and the game doesn't build unless a name in it
//    is as long as the list's and a link's; the one place a thing joins the list puts an
//    NPC's name in the set, the name the list keeps; the one place the list is let go lets the set go after it; LevelNameIsAPlacedNpc asks
//    the set and walks nothing; and nothing else changes the list, or what a thing in it is called or is. And by reading bh_types.cpp,
//    bh_binary_switch.cpp and bh_link_switch.cpp: a switch going on or off asks it the same way the level's start does.
//
// Nothing of the game runs: the header is all this test builds.

#include <stdio.h>

#include <algorithm>
#include <chrono>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "placed_npc_names.h"
#include "source_slice.h"

static int checksFailed = 0;

static void Check(bool good, std::string const &what)
{
	printf("  %s  %s\n", good ? "ok" : "FAILED", what.c_str());

	if (!good)
	{
		checksFailed++;
	}
}

// One thing a level places, as far as this is concerned: its name, and whether it is an NPC the host runs
struct Placed
{
	unsigned char name[8];
	bool isNpc;
};

// The game's way before (object_setup.cpp until 2026-12-06): the list walked, and an NPC with the name found
static bool TheOldWay(std::vector<Placed> const &list, unsigned char const *name)
{
	for (Placed const &placed : list)
	{
		if (placed.isNpc && memcmp(placed.name, name, sizeof(placed.name)) == 0)
		{
			return true;
		}
	}

	return false;
}

// The game's way now: as each thing joins the list, an NPC's name is put in the set
static void PlaceAll(PlacedNpcNames &names, std::vector<Placed> const &list)
{
	for (Placed const &placed : list)
	{
		if (placed.isNpc)
		{
			names.Add(placed.name);
		}
	}
}

static Placed Named(unsigned int number, bool isNpc)
{
	Placed placed = {};
	memcpy(placed.name, "NPC", 3);
	memcpy(placed.name + 3, &number, sizeof(number));
	placed.isNpc = isNpc;
	return placed;
}

static double SecondsNow()
{
	return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

// The best of three: count NPCs placed, then count names asked about that aren't one of them. How many were found is given back too.
static double SecondsToPlaceAndAsk(int count, int *found)
{
	std::vector<Placed> list;
	std::vector<Placed> asked;

	for (int i = 0; i < count; i++)
	{
		list.push_back(Named((unsigned int)i * 2, true));
		asked.push_back(Named((unsigned int)i * 2 + 1, false));
	}

	double best = 1e9;

	for (int run = 0; run < 3; run++)
	{
		PlacedNpcNames names;
		double const start = SecondsNow();
		PlaceAll(names, list);
		*found = 0;

		for (Placed const &name : asked)
		{
			*found += names.Has(name.name) ? 1 : 0;
		}

		double const took = SecondsNow() - start;

		if (took < best)
		{
			best = took;
		}
	}

	return best;
}

static int const Few = 8192;
static int const Many = 8 * Few;

static void TestTheTime()
{
	puts("1. The time:");

	int foundInFew = -1;
	int foundInMany = -1;
	double const forFew = SecondsToPlaceAndAsk(Few, &foundInFew);
	double const forMany = SecondsToPlaceAndAsk(Many, &foundInMany);

	printf("    %d placed and asked: %.4f s; %d: %.4f s; %.1f times as long\n", Few, forFew, Many, forMany, forFew > 0 ? forMany / forFew : 0);
	Check(foundInFew == 0 && foundInMany == 0, "no name asked about is one of them");

	char line[200];
	snprintf(line, sizeof(line), "eight times as many take less than 24 times as long, and 10 ms more (%.1f times)", forFew > 0 ? forMany / forFew : 0);
	Check(forMany < 24.0 * forFew + 0.01, line);
	Check(forMany < 1.0, "  and less than a second");
}

// A small random number maker of its own, so every run asks the same
static unsigned int seed = 12345;

static int Random(int below)
{
	seed = seed * 1103515245u + 12345u;
	return (int)((seed >> 8) % (unsigned int)below);
}

static void TestWhatItAnswers()
{
	puts("2. What it answers:");

	{
		unsigned char const zeros[8] = {0, 0, 0, 0, 0, 0, 0, 0};
		unsigned char const ones[8] = {255, 255, 255, 255, 255, 255, 255, 255};
		unsigned char const word[8] = {'A', 'L', 'I', 'E', 'N', 0x80, 0x7F, 1};
		PlacedNpcNames names;
		names.Add(zeros);
		names.Add(ones);
		names.Add(word);

		bool good = names.Has(zeros) && names.Has(ones) && names.Has(word);
		int differ = 0;

		for (unsigned char const *placed : {zeros, ones, word})
		{
			for (int at = 0; at < 8; at++)
			{
				for (int by : {1, 128, 255})
				{
					unsigned char other[8];
					memcpy(other, placed, sizeof(other));
					other[at] = (unsigned char)(other[at] + by);
					bool const isPlaced = !memcmp(other, zeros, 8) || !memcmp(other, ones, 8) || !memcmp(other, word, 8);
					differ += isPlaced ? 0 : 1;
					good = good && names.Has(other) == isPlaced;
				}
			}
		}

		char line[200];
		snprintf(line, sizeof(line), "a. a name placed is there, and %d names that differ from one in one byte aren't, bytes 0 and 255 too", differ);
		Check(good && differ > 60, line);
	}

	{
		PlacedNpcNames names;
		Placed const twice = Named(7, true);
		names.Add(twice.name);
		names.Add(twice.name);
		Check(names.Count() == 1 && names.Has(twice.name), "b. a name placed twice is kept once, and is there");
	}

	{
		PlacedNpcNames names;
		Placed const first = Named(1, true);
		Placed const second = Named(2, true);
		names.Add(first.name);
		names.Forget();
		bool const goneAll = names.Count() == 0 && !names.Has(first.name);
		names.Add(second.name);
		Check(goneAll && names.Has(second.name) && !names.Has(first.name), "c. once the list is let go no name is there, and the next level's are");
	}

	{
		int asked = 0;
		int differ = 0;
		int yes = 0;
		PlacedNpcNames names;

		for (int level = 0; level < 200; level++)
		{
			std::vector<Placed> list;
			int const count = Random(400);
			int const pool = 1 + Random(600);

			for (int i = 0; i < count; i++)
			{
				list.push_back(Named((unsigned int)Random(pool), Random(3) == 0));
			}

			names.Forget();
			PlaceAll(names, list);

			for (int q = 0; q < 300; q++)
			{
				Placed const name = Named((unsigned int)Random(pool + 20), false);
				bool const old = TheOldWay(list, name.name);
				differ += names.Has(name.name) == old ? 0 : 1;
				yes += old ? 1 : 0;
				asked++;
			}
		}

		char line[200];
		snprintf(line, sizeof(line), "d. %d names asked about on 200 random levels (%d of them NPCs placed): all as the old way answered (%d differ)", asked,
		         yes, differ);
		Check(differ == 0 && yes > 1000 && yes < asked - 1000, line);
	}
}

// A file of the game's, with its line ends written \n whatever the checkout made them. /FC in this test's settings makes __FILE__ this
// file's whole path, so the repository's top is found from it.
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

	std::string text = all.str();
	text.erase(std::remove(text.begin(), text.end(), '\r'), text.end());
	return text;
}

static bool Has(std::string const &text, char const *words)
{
	return text.find(words) != std::string::npos;
}

static int Count(std::string const &text, char const *words)
{
	int found = 0;

	for (std::string::size_type at = text.find(words); at != std::string::npos; at = text.find(words, at + 1))
	{
		found++;
	}

	return found;
}

// How many times the text gives these words a value: the words, any spaces, then "=" that isn't "=="
static int CountWrites(std::string const &text, char const *words)
{
	int found = 0;
	size_t const length = strlen(words);

	for (std::string::size_type at = text.find(words); at != std::string::npos; at = text.find(words, at + 1))
	{
		std::string::size_type after = at + length;

		while (after < text.size() && text[after] == ' ')
		{
			after++;
		}

		if (after + 1 < text.size() && text[after] == '=' && text[after + 1] != '=')
		{
			found++;
		}
	}

	return found;
}

// How tests/source_slice.h fails a check when a marker isn't there
static void FailBecause(std::string const &why)
{
	Check(false, why);
}

static void TestTheGameUsesIt()
{
	puts("3. The game uses it, by reading object_setup.cpp:");

	std::string const setup = ReadSourceFile("avpx/game/levels/object_setup.cpp");
	Check(Has(setup, "#include \"placed_npc_names.h\""), "object_setup.cpp reads the header");
	Check(Has(setup, "static List <BehaviourBlockData*> Behav_List;\nstatic PlacedNpcNames placedNpcNames;"),
	      "the set is kept beside the level's list");
	Check(Has(setup, "static_assert(sizeof(BehaviourBlockData::id) == PlacedNpcNames::kNameBytes && SB_NAME_LENGTH == PlacedNpcNames::kNameBytes,"),
	      "  and the game doesn't build unless a name in it is as long as the list's, and as a link's");

	std::string const add = SourceSlice(setup, "void AddToBehaviourList(", "void deallocate_behaviour_list()", kSliceEndFromOneOn, FailBecause);
	std::string::size_type const joins = add.find("Behav_List.add_entry(bbd);");
	std::string::size_type const npc = add.find("if (BehaviourIsAnNpcTheHostRuns(sb_type))");
	std::string::size_type const kept = add.find("placedNpcNames.Add(&bbd->id);");
	Check(joins != std::string::npos && npc != std::string::npos && kept != std::string::npos && joins < npc && npc < kept,
	      "the one place a thing joins the list puts an NPC's name in the set, the name the list keeps");

	std::string const letGo = SourceSlice(setup, "void deallocate_behaviour_list()", "\n}\n", kSliceEndFromOneOn, FailBecause);
	std::string::size_type const emptied = letGo.find("Behav_List.delete_first_entry();");
	std::string::size_type const forgets = letGo.find("placedNpcNames.Forget();");
	Check(emptied != std::string::npos && forgets != std::string::npos && emptied < forgets,
	      "the one place the list is let go lets the set go after it");

	std::string const asks = SourceSlice(setup, "bool LevelNameIsAPlacedNpc(const char *name)", "\n}\n", kSliceEndFromOneOn, FailBecause);
	Check(Has(asks, "return placedNpcNames.Has(name);") && !Has(asks, "Behav_List") && !Has(asks, "LIF<"),
	      "LevelNameIsAPlacedNpc asks the set, and walks nothing");

	// Nothing else changes the list: it is named only as these
	int const named = Count(setup, "Behav_List");
	int const known = Count(setup, "static List <BehaviourBlockData*> Behav_List;") + Count(setup, "(&Behav_List)") +
	                  Count(setup, "Behav_List.add_entry(bbd);") + Count(setup, "Behav_List.size()") + Count(setup, "Behav_List.first_entry()") +
	                  Count(setup, "Behav_List.delete_first_entry();");
	char line[200];
	snprintf(line, sizeof(line), "the list is named %d times, each as one of: kept, walked, joined in AddToBehaviourList, let go", named);
	Check(named == known && Count(setup, "Behav_List.add_entry(") == 1 && Count(setup, "Behav_List.delete_first_entry") == 1, line);
	Check(!Has(setup, "delete_current") && !Has(setup, "change_current"), "  and no walk of it takes a thing out or changes one");
	Check(CountWrites(setup, "bbd->id") == 1 && CountWrites(setup, "bbd->sb_type") == 1 && Has(add, "bbd->id=ID;") && Has(add, "bbd->sb_type=sb_type;"),
	      "  and what a thing in it is called, and what it is, are written only as it joins");

	puts("   and by reading bh_types.cpp, bh_binary_switch.cpp and bh_link_switch.cpp:");
	std::string const types = ReadSourceFile("avpx/game/level-objects/bh_types.cpp");
	std::string const say = SourceSlice(types, "static void SayLinkMissing(", "\n}\n", kSliceEndFromOneOn, FailBecause);
	std::string const atLoad = SourceSlice(types, "static STRATEGYBLOCK *FindLinkTarget(", "\n}\n", kSliceEndFromOneOn, FailBecause);
	std::string const onPress = SourceSlice(types, "void LinkMisses_SwitchWentOnOrOff(", "\n}\n", kSliceEndFromOneOn, FailBecause);
	Check(Has(say, "if (LevelNameIsAPlacedNpc(name))"), "a link that finds nothing asks LevelNameIsAPlacedNpc");
	Check(Has(atLoad, "SayLinkMissing(&linkMissesAtLoad, false,") && Has(onPress, "SayLinkMissing(&linkMissesOnRequest, true,"),
	      "  as the level starts, and as a switch goes on or off");

	std::string const binary = ReadSourceFile("avpx/game/level-objects/bh_binary_switch.cpp");
	std::string const link = ReadSourceFile("avpx/game/level-objects/bh_link_switch.cpp");
	Check(Count(binary, "LinkMisses_SwitchWentOnOrOff(") == 1 && Count(link, "LinkMisses_SwitchWentOnOrOff(") == 1,
	      "  and both kinds of switch go that way, once each");
}

int main()
{
	TestTheTime();
	TestWhatItAnswers();
	TestTheGameUsesIt();

	puts(checksFailed ? "SOME CHECKS FAILED" : "All checks passed");
	return checksFailed ? 1 : 0;
}
