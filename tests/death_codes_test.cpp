// The code a saved corpse keeps for how it died: each death in deaths.cpp has a unique code, and GetThisDeath_FromUniqueCode (also in
// deaths.cpp) turns a code back into the death. The top half of a code says which table the death is in (0 aliens, 1 marines,
// 2 predators, 3 xenoborgs), and a code that is in none of them gives no death, so the loader of a saved corpse can refuse it.
#include <limits.h>
#include <stdio.h>

#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

#include "3dc.h"
#include "inline.h"
#include "module.h"
#include "strategy_def.h"
#include "gamedef.h"
#include "compiled_shapes.h"
#include "dynblock.h"
#include "dynamics.h"
#include "pfarlocs.h"
#include "pheromone.h"
#include "bh_types.h"
#include "bh_ais.h"
#include "bh_marine.h"
#include "bh_alien.h"
#include "bh_predator.h"

extern DEATH_DATA Alien_Deaths[];
extern DEATH_DATA Marine_Deaths[];
extern DEATH_DATA Predator_Deaths[];
extern DEATH_DATA Xenoborg_Deaths[];

static int checksFailed = 0;

static void Check(bool good, std::string const &what)
{
	printf("  %s  %s\n", good ? "ok" : "FAILED", what.c_str());

	if (!good)
	{
		checksFailed++;
	}
}

// One of the game's source files, read with the returns taken out so that checks over several lines can be written with new lines only.
static std::string ReadSourceFile(std::string const &name)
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

	std::string without;

	for (char const c : all.str())
	{
		if (c != '\r')
		{
			without += c;
		}
	}

	return without;
}

static bool Has(std::string const &text, std::string const &piece)
{
	return text.find(piece) != std::string::npos;
}

// Whether first is in the text, and a second piece after it, and the first comes before the marker.
static bool ComesBefore(std::string const &text, std::string const &first, std::string const &marker)
{
	std::string::size_type const a = text.find(first);
	std::string::size_type const b = text.find(marker);

	return a != std::string::npos && b != std::string::npos && a < b;
}

// How many deaths a table holds: up to, not counting, its end row (a row with a Sequence_Type below 0).
static int RowsIn(DEATH_DATA const *table)
{
	int rows = 0;

	while (table[rows].Sequence_Type >= 0)
	{
		rows++;
	}

	return rows;
}

// Every row of a table is found by its own code, and the lookup gives back that row itself and not another with the same code.
static void CheckTable(char const *name, DEATH_DATA *table, int topHalf)
{
	int const rows = RowsIn(table);
	int found = 0;
	int inTheirTable = 0;
	int firstWrong = -1;

	for (int row = 0; row < rows; row++)
	{
		DEATH_DATA const *const got = GetThisDeath_FromUniqueCode(table[row].Unique_Code);

		if (got == &table[row])
		{
			found++;
		}
		else if (firstWrong < 0)
		{
			firstWrong = row;
		}

		if ((table[row].Unique_Code >> 16) == topHalf)
		{
			inTheirTable++;
		}
	}

	printf("  %s: %d rows, %d found by their own code, %d with %d in the top half of the code\n", name, rows, found, inTheirTable, topHalf);

	char what[256];
	snprintf(what, sizeof what, "every one of the %d rows of %s is found by its own code and gives back that row", rows, name);
	Check(rows > 0 && found == rows, what);

	if (firstWrong >= 0)
	{
		printf("  the first row that is not (row %d) has code 0x%08X\n", firstWrong, (unsigned)table[firstWrong].Unique_Code);
	}

	snprintf(what, sizeof what, "every code in %s has %d in its top half", name, topHalf);
	Check(inTheirTable == rows, what);
}

// The text of every .cpp and .h under avpx, for the check that a name is nowhere.
static bool AnyAvpxFileHas(std::string const &piece)
{
	std::string path = __FILE__;
	std::string::size_type const tests = path.rfind("tests");

	if (tests == std::string::npos)
	{
		return true;
	}

	std::error_code none;

	for (std::filesystem::recursive_directory_iterator it(path.substr(0, tests) + "avpx", none), end; it != end; it.increment(none))
	{
		std::string const extension = it->path().extension().string();

		if (it->is_regular_file(none) && (extension == ".cpp" || extension == ".h" || extension == ".hpp"))
		{
			std::ifstream file(it->path(), std::ios::binary);
			std::stringstream all;
			all << file.rdbuf();

			if (all.str().find(piece) != std::string::npos)
			{
				return true;
			}
		}
	}

	return false;
}

int main()
{
	puts("Each death is found by its own code");
	CheckTable("Alien_Deaths", Alien_Deaths, 0);
	CheckTable("Marine_Deaths", Marine_Deaths, 1);
	CheckTable("Predator_Deaths", Predator_Deaths, 2);
	CheckTable("Xenoborg_Deaths", Xenoborg_Deaths, 3);

	puts("A code that is in no table gives no death");
	Check(GetThisDeath_FromUniqueCode(4 << 16) == NULL, "top half 4");
	Check(GetThisDeath_FromUniqueCode(0x7FFF0000) == NULL, "top half 0x7FFF");
	Check(GetThisDeath_FromUniqueCode(-1) == NULL, "-1");
	Check(GetThisDeath_FromUniqueCode(INT_MIN) == NULL, "the lowest number");
	Check(GetThisDeath_FromUniqueCode((1 << 16) | 999) == NULL, "a marine code that no marine death has");
	Check(GetThisDeath_FromUniqueCode((0 << 16) | 999) == NULL, "an alien code that no alien death has");
	Check(GetThisDeath_FromUniqueCode((2 << 16) | 999) == NULL, "a predator code that no predator death has");
	Check(GetThisDeath_FromUniqueCode((3 << 16) | 999) == NULL, "a xenoborg code that no xenoborg death has");

	puts("The code that reads them");
	{
		std::string const corpse = ReadSourceFile("avpx/game/creatures/bh_corpse.cpp");
		std::string const sfx = ReadSourceFile("avpx/game/effects/sfx.cpp");
		std::string const load = corpse.substr(corpse.find("void LoadStrategy_Corpse("));

		Check(ComesBefore(load, "GetThisDeath_FromUniqueCode(block->deathCode)", "FindSBWithName(header->SBname)"), "SOURCE: a saved corpse's death is looked up before a living creature is touched");
		Check(ComesBefore(load, "a saved corpse's death isn't one the game has, so the corpse is left out", "FindSBWithName(header->SBname)"), "SOURCE: and a death that is in no table refuses the corpse there");
		Check(ComesBefore(load, "if (!death)", "FindSBWithName(header->SBname)"), "SOURCE: and it does so when the lookup gives no death");
		Check(Has(load, "corpseDataPtr->This_Death = death;"), "SOURCE: the death the corpse keeps is the one looked up");
		Check(Has(sfx, "corpseDataPtr->This_Death && corpseDataPtr->This_Death->Electrical"), "SOURCE: a corpse that has no death is drawn without reading one");
		Check(!AnyAvpxFileHas("Predator_Special_SelfDestruct_Death"), "SOURCE: no code names the predator's separate self-destruct death, which no table holds");
	}

	if (checksFailed)
	{
		printf("FAILED: %d checks\n", checksFailed);
		return 1;
	}

	puts("All checks passed");
	return 0;
}
