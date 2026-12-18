// The AI module neighbours test: an AI module's list of the AI modules next to it is made in a time that grows with the entries the level
// file gives, not with their square, and it is the list the game always made.
// Written 2026-12-06 for the AvP port.
//
// WHAT IT TESTS
//
// As a level is set up (projload.cpp), each AI module's list of the AI modules next to it is made from the entries of ADJMDLEP chunks: an
// entry's module joins the end of the list unless it is in it already. The game looked for it in the list made so far, one by one, so N
// entries took N x N steps, and a level file has room for more than a million entries (measured 2026-12-06 with the game's code on a
// made-up level as big as one may be: 1,340,385 entries naming 63,000 modules took 127 seconds). ai_module_neighbours.h gives each place
// a mark instead, so asking is one step.
//
// 1. The time: one list made from Few entries, naming Few / 2 places twice each, then one from eight times as many (Many). Many take less
//    than 24 times as long as Few, and 10 ms more (one step each would take 8 times as long, and walking the list 64), and less than a
//    second.
// 2. What is made, against the game's way before, written out here (TheOldWay: the list walked for each entry):
//    a. each place once, in the order the entries first named it;
//    b. lists one after another on one AIModuleNeighbours: each starts empty, and a place in the list before isn't in the next one;
//    c. a number that is no place (below 0, or the number of places or more) is never in a list, and is never put in one;
//    d. a new AIModuleNeighbours has nothing in it, before any list starts;
//    e. many lists of random entries over random numbers of places, some entries passed over when their place isn't in the list yet,
//       as the game passes over a way in that is inside another module: the same lists as TheOldWay's, in the same order.
// 3. The game uses it, by reading projload.cpp: one AIModuleNeighbours for the level's places, the next list started for each module,
//    each entry asked whether its module is in the list before it is put in, in both places the entries are read, and the list copied
//    to the module in its order. No walk of a list is left there.
//
// Nothing of the game runs: the header is all this test builds.

#include <stdio.h>

#include <algorithm>
#include <chrono>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "ai_module_neighbours.h"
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

// One entry of an ADJMDLEP chunk, as far as the list is concerned: the place of the module it names, and whether the game passes it over
// when that place isn't in the list yet (a way in that is inside another module, or has another module inside it)
struct Entry
{
	int place;
	bool passOver;
};

// The game's way before (projload.cpp until 2026-12-06): a place that is no AI module is skipped (IsARealAIModule), then the list made so
// far is walked for the entry's place; one that isn't there is passed over, or joins the end.
static std::vector<int> TheOldWay(std::vector<Entry> const &entries, int places)
{
	std::vector<int> list;

	for (Entry const &entry : entries)
	{
		if (entry.place < 0 || entry.place >= places)
		{
			continue;
		}

		bool inTheList = false;

		for (int const place : list)
		{
			if (place == entry.place)
			{
				inTheList = true;
				break;
			}
		}

		if (!inTheList)
		{
			if (entry.passOver)
			{
				continue;
			}

			list.push_back(entry.place);
		}
	}

	return list;
}

// The game's way now, on the next list of this AIModuleNeighbours
static std::vector<int> TheNewWay(AIModuleNeighbours &neighbours, std::vector<Entry> const &entries)
{
	neighbours.StartTheNextList();

	for (Entry const &entry : entries)
	{
		if (!neighbours.Has(entry.place))
		{
			if (entry.passOver)
			{
				continue;
			}

			neighbours.Add(entry.place);
		}
	}

	return neighbours.InOrder();
}

// Entries naming places 1 to count, in turn, then all of them again
static std::vector<Entry> EachTwice(int count)
{
	std::vector<Entry> entries;

	for (int pass = 0; pass < 2; pass++)
	{
		for (int place = 1; place <= count; place++)
		{
			entries.push_back(Entry{place, false});
		}
	}

	return entries;
}

static double SecondsNow()
{
	return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

// The best of three, each on a new AIModuleNeighbours; the list made is given back too
static double SecondsToMakeTheList(std::vector<Entry> const &entries, int places, std::vector<int> *made)
{
	double best = 1e9;

	for (int run = 0; run < 3; run++)
	{
		AIModuleNeighbours neighbours(places);
		double const start = SecondsNow();
		*made = TheNewWay(neighbours, entries);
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

	std::vector<int> fewMade;
	std::vector<int> manyMade;
	double const forFew = SecondsToMakeTheList(EachTwice(Few / 2), Few / 2 + 1, &fewMade);
	double const forMany = SecondsToMakeTheList(EachTwice(Many / 2), Many / 2 + 1, &manyMade);

	printf("    %d entries: %.4f s; %d entries: %.4f s; %.1f times as long\n", Few, forFew, Many, forMany, forFew > 0 ? forMany / forFew : 0);
	Check(fewMade.size() == (size_t)(Few / 2) && manyMade.size() == (size_t)(Many / 2), "each place named twice is in the list once");

	char line[200];
	snprintf(line, sizeof(line), "eight times as many entries take less than 24 times as long, and 10 ms more (%.1f times)",
	         forFew > 0 ? forMany / forFew : 0);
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

static void TestWhatIsMade()
{
	puts("2. What is made:");

	{
		std::vector<Entry> const entries = {{5, false}, {2, false}, {5, false}, {9, false}, {2, false}, {1, false}, {9, false}};
		AIModuleNeighbours neighbours(10);
		Check(TheNewWay(neighbours, entries) == std::vector<int>({5, 2, 9, 1}), "a. each place once, in the order first named");
		neighbours.Add(2);
		neighbours.Add(1);
		Check(neighbours.InOrder() == std::vector<int>({5, 2, 9, 1}), "   and a place put in again without asking is still there once");
	}

	{
		AIModuleNeighbours neighbours(10);
		std::vector<int> const first = TheNewWay(neighbours, {{3, false}, {4, false}});
		bool const firstHasThem = neighbours.Has(3) && neighbours.Has(4) && !neighbours.Has(7);
		neighbours.StartTheNextList();
		bool const emptyAtTheStart = neighbours.InOrder().empty() && !neighbours.Has(3) && !neighbours.Has(4);
		std::vector<int> const second = TheNewWay(neighbours, {{4, false}, {7, false}, {3, false}});
		Check(firstHasThem && emptyAtTheStart && first == std::vector<int>({3, 4}) && second == std::vector<int>({4, 7, 3}),
		      "b. each list starts empty, and a place in the list before isn't in the next one");
	}

	{
		AIModuleNeighbours neighbours(10);
		neighbours.StartTheNextList();
		int const noPlaces[] = {-1, -1000, 10, 11, 1 << 30, -2147483647 - 1};
		bool good = true;

		for (int const place : noPlaces)
		{
			neighbours.Add(place);
			good = good && !neighbours.Has(place);
		}

		Check(good && neighbours.InOrder().empty(), "c. a number that is no place is never in a list, nor put in one");

		AIModuleNeighbours none(0);
		none.StartTheNextList();
		none.Add(0);
		Check(!none.Has(0) && none.InOrder().empty(), "   and with no places at all, nothing is");
	}

	{
		AIModuleNeighbours neighbours(50);
		bool nothing = neighbours.InOrder().empty();

		for (int place = -2; place < 52; place++)
		{
			nothing = nothing && !neighbours.Has(place);
		}

		Check(nothing, "d. a new one has nothing in it, before any list starts");
	}

	{
		int lists = 0;
		int differ = 0;
		size_t longest = 0;

		for (int level = 0; level < 200; level++)
		{
			int const places = Random(300);
			AIModuleNeighbours neighbours(places);

			for (int module = 0; module < 10; module++)
			{
				std::vector<Entry> entries;
				int const count = Random(600);

				for (int e = 0; e < count; e++)
				{
					entries.push_back(Entry{Random(places + 7) - 3, Random(5) == 0});
				}

				std::vector<int> const made = TheNewWay(neighbours, entries);

				if (made != TheOldWay(entries, places))
				{
					differ++;
				}

				longest = std::max(longest, made.size());
				lists++;
			}
		}

		char line[200];
		snprintf(line, sizeof(line), "e. %d random lists, ten after another on each of 200 levels (the longest %zu): all as the old way made them (%d differ)",
		         lists, longest, differ);
		Check(differ == 0 && longest > 100, line);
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

// How tests/source_slice.h fails a check when a marker isn't there
static void FailBecause(std::string const &why)
{
	Check(false, why);
}

static void TestTheGameUsesIt()
{
	puts("3. The game uses it, by reading projload.cpp:");

	std::string const load = ReadSourceFile("avpx/game/levels/projload.cpp");
	Check(Has(load, "#include \"ai_module_neighbours.h\""), "projload.cpp reads the header");

	std::string const modules = SourceSlice(load, "AIModuleNeighbours neighbours(AIModuleArraySize);", "//Deal with waypoints",
	                                        kSliceEndFromOneOn, FailBecause);
	Check(Has(modules, "for (i=0; i<mod_pos; i++)"), "one AIModuleNeighbours for the level's places, made before the loop over its modules");
	Check(Count(modules, "neighbours.StartTheNextList();") == 1, "the next list is started once for each module");

	std::string const lists = SourceSlice(modules, "neighbours.StartTheNextList();", "//setup adjacent modules", kSliceEndFromOneOn, FailBecause);
	Check(Count(lists, "if(!neighbours.Has(adj_ai_module))") == 2 && Count(lists, "neighbours.Add(adj_ai_module);") == 2,
	      "in both places the entries are read, an entry's module is asked about, then put in the list");

	std::string::size_type const firstHas = lists.find("if(!neighbours.Has(adj_ai_module))");
	std::string::size_type const firstAdd = lists.find("neighbours.Add(adj_ai_module);");
	std::string::size_type const secondHas = lists.find("if(!neighbours.Has(adj_ai_module))", firstHas + 1);
	std::string::size_type const secondAdd = lists.find("neighbours.Add(adj_ai_module);", firstAdd + 1);
	Check(firstHas < firstAdd && firstAdd < secondHas && secondHas < secondAdd, "  each asked before it is put in");
	Check(Count(lists, "AdjacentModuleFlag_InsideAdjacentModule") == 2 && Count(lists, "AdjacentModuleFlag_AdjacentModuleInsideMe") == 2,
	      "  and a way in inside another module is still passed over, in both");
	Check(Count(modules, "LIF<int>") == 0 && Count(modules, "adjacent_aimodule_list") == 0, "no list is walked to find a module there");

	std::string const copy = SourceSlice(load, "//setup adjacent modules", "//Deal with waypoints", kSliceEndFromOneOn, FailBecause);
	Check(Has(copy, "std::vector<int> const & adjacent_aimodules = neighbours.InOrder();") &&
	      Has(copy, "aim->m_link_ptrs[adj_pos]=&AIModuleArray[adjacent_aimodules[adj_pos]];") && Has(copy, "aim->m_link_ptrs[adj_pos]=0;"),
	      "the list is copied to the module in its order, and ends with nothing");
}

int main()
{
	TestTheTime();
	TestWhatIsMade();
	TestTheGameUsesIt();

	puts(checksFailed ? "SOME CHECKS FAILED" : "All checks passed");
	return checksFailed ? 1 : 0;
}
