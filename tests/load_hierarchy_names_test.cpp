// The test that a saved model's two names are taken out of their block with their length (LoadHierarchy, hmodel.cpp). Written 2026-12-22 for the AvP port.
//
// WHY. A save's hierarchy block ends with two names, the model's (its hierarchy) and its file's (the RIF), each ended by a 0. The save file is hostile
// input: a name with no 0 inside the block would have a string read run past it. LoadHierarchy found each 0 with memchr before it compared the names,
// and refused the block silently. Now it TAKES each name with Save_TakeName (save_checks.h), which finds the 0 inside the bytes left in the block and
// hands back the name with its length, refuses one with none in words ("a name in its block"), and the names are compared and passed on by that length.
//
// WHAT IT TESTS. hmodel.cpp is built here as it is (with the refusal counter, save_checks.cpp); the model library is a stand-in that notes the two names it
// is asked for and has no model, so a load that gets that far stops there. Blocks made by hand, the 76-byte hierarchy block and then the names:
//   1. an exact fit, "hier" and "rif" each with its 0, the second 0 the block's last byte: the library is asked for exactly those two, nothing refused;
//   2. no 0 anywhere in the names: refused before the library is asked, counted as "a name in its block";
//   3. the first name ended, the second's 0 one byte past the block (it is there in memory, outside the block): refused, counted;
//   4. no room for a name at all (the block is only the 76 bytes): refused, counted;
//   5. SOURCE: LoadHierarchy takes both names with Save_TakeName and reads no name of the save as a string (no memchr, strcmp, _stricmp, strlen or strcpy
//      left in it), so a raw string read can't come back there.
//
// RED FIRST: on the code before the take (memchr, refused in silence), 2, 3 and 4 are refused but not counted, so their "counted" checks fail.
//
// HOW IT RUNS: tests/build.ps1 compiles this with hmodel.cpp and save_checks.cpp, and the program gives back a non-zero result if any check failed.
#include <stdio.h>
#include <string.h>

#include <algorithm>
#include <fstream>
#include <sstream>
#include <string>

#include "3dc.h"
#include "module.h"
#include "strategy_def.h"
#include "hmodel.h"
#include "savegame.h"
#include "save_checks.h"

static int checksFailed = 0;

static void Check(bool good, std::string const &what)
{
	printf("  %s  %s\n", good ? "ok" : "FAILED", what.c_str());

	if (!good)
	{
		checksFailed++;
	}
}

// the game's log: not read here
void LogErrorString(const std::string &)
{
}

// THE MODEL LIBRARY, a stand-in: it notes the two names it is asked for and has no model
static int libraryAsked = 0;
static std::string askedRif;
static std::string askedHierarchy;

SECTION *GetNamedHierarchyFromLibrary(const char *rif_name, const char *hier_name)
{
	libraryAsked++;
	askedRif = rif_name;
	askedHierarchy = hier_name;
	return 0;
}

// One folder up from this file's, the game's source files (/FC in the .args makes __FILE__ the whole path); empty if one can't be read
static std::string ReadSourceFile(char const *name)
{
	std::string const path = __FILE__;
	std::string::size_type const tests = path.rfind("tests");

	if (tests == std::string::npos)
	{
		return "";
	}

	std::ifstream file((path.substr(0, tests) + name).c_str(), std::ios::binary);
	std::stringstream all;
	all << file.rdbuf();
	return all.str();
}

// A hierarchy block of the given size whose names are the given bytes (blockBytes - 76 of them, then more bytes that lie outside the block), loaded into an
// empty controller. Gives back how many names were refused, from the refusal counter's line.
static const int kHierarchyBlock = 76;

static std::string Loaded(const char *names, int namesInBlock, int namesInMemory)
{
	unsigned char memory[256];
	memset(memory, 0, sizeof(memory));
	SAVE_BLOCK_HEADER header;
	header.type = SaveBlock_Hierarchy;
	header.size = kHierarchyBlock + namesInBlock;
	memcpy(memory, &header, sizeof(header));
	int const structureSize = kHierarchyBlock;
	memcpy(memory + sizeof(header), &structureSize, sizeof(structureSize));
	memcpy(memory + kHierarchyBlock, names, (size_t)namesInMemory);

	HMODELCONTROLLER controller;
	memset(&controller, 0, sizeof(controller));
	libraryAsked = 0;
	askedRif.clear();
	askedHierarchy.clear();

	Save_StartCountingRefusals();
	LoadHierarchy((SAVE_BLOCK_HEADER *)memory, &controller);
	char words[300] = { 0 };
	Save_DescribeRefusals(words, sizeof(words));
	return words;
}

int main()
{
	puts("load_hierarchy_names_test: a saved model's names are taken out of their block with their length");

	// 1. an exact fit
	std::string said = Loaded("hier\0rif", 9, 9);
	Check(libraryAsked == 1 && askedHierarchy == "hier" && askedRif == "rif", "1. an exact fit: the library is asked for the model \"hier\" of the file \"rif\" (asked for " + askedHierarchy + " of " + askedRif + ")");
	Check(said.find("a name in its block") == std::string::npos, "1. and nothing is refused (" + said + ")");

	// 2. no 0 anywhere in the names
	said = Loaded("hierrif!", 8, 8);
	Check(libraryAsked == 0, "2. no end mark in the names: the library is never asked");
	Check(said.find("a name in its block 1") != std::string::npos, "2. and it is counted as a name in its block (" + said + ")");

	// 3. the second name's 0 one byte past the block
	said = Loaded("hier\0rif", 8, 9);
	Check(libraryAsked == 0, "3. the second name's end mark one byte past the block: the library is never asked");
	Check(said.find("a name in its block 1") != std::string::npos, "3. and it is counted as a name in its block (" + said + ")");

	// 4. no room for a name at all
	said = Loaded("hier\0rif", 0, 9);
	Check(libraryAsked == 0, "4. a block with no room for a name: the library is never asked");
	Check(said.find("a name in its block 1") != std::string::npos, "4. and it is counted as a name in its block (" + said + ")");

	// 5. SOURCE: the loader takes, and nothing reads a name of the save as a string
	// read without its carriage returns, as a checkout on Windows may give it with them
	std::string hmodel = ReadSourceFile("avpx/engine/world/hmodel.cpp");
	hmodel.erase(std::remove(hmodel.begin(), hmodel.end(), '\r'), hmodel.end());
	std::string::size_type const start = hmodel.find("void LoadHierarchy(SAVE_BLOCK_HEADER *header, HMODELCONTROLLER *controller)");
	std::string const loader = start == std::string::npos ? std::string() : hmodel.substr(start, hmodel.find("\n\t}\n", start) - start);
	int takes = 0;

	for (std::string::size_type at = loader.find("Save_TakeName("); at != std::string::npos; at = loader.find("Save_TakeName(", at + 1))
	{
		takes++;
	}

	Check(!loader.empty() && takes == 2, "5. SOURCE: LoadHierarchy takes its two names with Save_TakeName");
	Check(!loader.empty() && loader.find("memchr(") == std::string::npos && loader.find("strcmp(") == std::string::npos && loader.find("_stricmp(") == std::string::npos &&
		loader.find("strlen(") == std::string::npos && loader.find("strcpy(") == std::string::npos, "5. SOURCE: and reads no name of the save as a string (no memchr, strcmp, _stricmp, strlen or strcpy in it)");

	printf("%d checks failed\n", checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
