// The test for an object's type made from any number: the type is held in an int, so every number is one of its values.
// Written 2026-12-06 for the AvP port.
//
// THE PROBLEM. Every simple object in a level has a type (INANIMATEOBJECT_TYPE, pvisible.h), and the type comes from outside the game: a
// level file's number, made the type with a plain cast (object_setup.cpp, add_newsimpleobject and add_simpleobject), a save file's, or
// another player's message (pldghost.cpp, CreateNetGhost and the alien's subtype; npc_ghosts.cpp). The names run from -1 to 15, and the
// enum had no type of its own to hold them in. C++ then says its values are only those of the smallest range that holds the names,
// -16 to 15 (C++17 [dcl.enum]/8), and making the enum from any other number is undefined ([expr.static.cast]/10): the compiler may assume
// it never happens. But it happens all the time. The game's own levels give 3,036 objects type 16, which has no name and which every
// switch on the type passes by, as it did in 1999; a message's type is a byte, 0 to 255, and the game's own "no type", -1, is sent as
// 255. No compiler made anything of it so far, but undefined is undefined. Refusing the number isn't the fix, because 62 of the game's
// 93 level files use 16. So the enum is now held in an int (": int"), and every int is one of its values: making it from any number is
// defined, and keeps the number.
//
// WHAT IT TESTS
//
// No game is needed: the type is checked by what the compiler allows. Only an enum with a type of its own can be made with braces from a
// number, INANIMATEOBJECT_TYPE{16} (C++17 [dcl.init.list]/3), so a test can ask the compiler whether it can, and the answer is a check
// that fails rather than a build that breaks:
//   1. the question works on this compiler: yes for an enum held in an int, no for one with no type of its own (so check 2 can fail);
//   2. INANIMATEOBJECT_TYPE is held in an int;
//   3. its size and alignment are an int's, as they were, so nothing that holds one moves: an object's status, the tools data, a ghost,
//      and the block a save keeps for an object. The first three's sizes are printed, to compare with the base. The save's block
//      (INANIMATE_OBJECT_SAVE_BLOCK) is made inside pvisible.cpp, out of this test's reach, so it isn't measured: this check holds it;
//   4. the five casts as the game writes them (5 below says where), each carrying numbers outside -1..15, give the same number back:
//      a level's 16, -17 and the ends of an int, and a message's byte 16 and 255, the game's own -1 among them;
//   5. those five casts are still written in the game as this test writes them, so 4 tests the game's own.
// The test looks for the code as it's written, so a change of spelling, the same in meaning, fails 5: change the text here with it.
//
// HOW IT RUNS
//
// tests/build.ps1 compiles this, and the program gives back a non-zero result if any check failed. It needs no game files. /FC in its
// settings is how the source files are found.
//
// RED FIRST: on d11dc0f8 check 2 fails, and the others pass: a compiler that makes nothing of the undefined case gives the numbers back
// all the same, which is why 2 asks the compiler itself.
#include <limits.h>
#include <stdio.h>

#include <fstream>
#include <sstream>
#include <string>
#include <type_traits>

#include "3dc.h"
#include "inline.h"
#include "module.h"
#include "strategy_def.h"
#include "gamedef.h"
#include "bh_types.h"
#include "dynblock.h"
#include "pvisible.h"
#include "pldnet.h"
#include "pldghost.h"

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

// Can a T be made with braces from a number, T{0}? For an enum, only when it has a type of its own (C++17 [dcl.init.list]/3). Asked
// so that a no is an answer, not a build that stops: the first BracesTakeANumberAsked is left out when T{ 0 } can't be written, and
// then the second, which takes anything, answers. The first is chosen whenever it's there, because 0 is an int, and an int is a closer
// match than "anything". Written as two functions, not as a struct and a partial specialisation of it on std::void_t, because a test
// written that way was the one file Snyk Code, one of the scanners every change has to pass, couldn't read (December 2026).
template <typename T>
static auto BracesTakeANumberAsked(int) -> decltype(T{ 0 }, true)
{
	return true;
}

template <typename T>
static bool BracesTakeANumberAsked(...)
{
	return false;
}

template <typename T>
static bool BracesTakeANumber()
{
	return BracesTakeANumberAsked<T>(0);
}

// The two kinds of enum, to show the question above tells them apart on this compiler
enum EnumWithNoTypeOfItsOwn
{
	kNoTypeOfItsOwn
};

enum EnumHeldInAnInt : int
{
	kHeldInAnInt
};

static void TestTheTypeIsHeldInAnInt()
{
	puts("An object's type, made from any number (pvisible.h INANIMATEOBJECT_TYPE):");

	Check(BracesTakeANumber<EnumHeldInAnInt>() && !BracesTakeANumber<EnumWithNoTypeOfItsOwn>(),
		"the question works here: an enum held in an int can be made with braces from a number, one with no type of its own can't");
	Check(BracesTakeANumber<INANIMATEOBJECT_TYPE>(),
		"INANIMATEOBJECT_TYPE is held in an int (\": int\"), so every int is one of its values and making it from any number is defined");
	Check(std::is_same<std::underlying_type<INANIMATEOBJECT_TYPE>::type, int>::value && sizeof(INANIMATEOBJECT_TYPE) == sizeof(int) &&
		alignof(INANIMATEOBJECT_TYPE) == alignof(int),
		"its size and alignment are an int's, so nothing that holds one moves");

	printf("  (sizes, to compare with the base: the type %u, an object's status %u, the tools data %u, a ghost %u)\n",
		(unsigned)sizeof(INANIMATEOBJECT_TYPE), (unsigned)sizeof(INANIMATEOBJECT_STATUSBLOCK),
		(unsigned)sizeof(TOOLS_DATA_INANIMATEOBJECT), (unsigned)sizeof(NETGHOSTDATABLOCK));
}

// The casts, each as the game writes it, from a number kept in a volatile so the compiler can't work the answer out beforehand
static void TestTheCastsGiveTheNumberBack()
{
	puts("The game's casts to the type, with numbers outside -1..15:");

	int const levelNumbers[] = { 16, -17, INT_MAX, INT_MIN };

	for (int const number : levelNumbers)
	{
		volatile int fromTheFile = number;
		int const Type = fromTheFile;
		INANIMATEOBJECT_TYPE const typeId = (INANIMATEOBJECT_TYPE)Type;

		Check((int)typeId == number, "a level's Type " + std::to_string(number) + " (object_setup.cpp, both readers) is kept as it is");

		volatile int fromAMessage = number;
		int const subtype = fromAMessage;
		INANIMATEOBJECT_TYPE const alienType = static_cast<enum inanimateobject_type>(subtype);
		INANIMATEOBJECT_TYPE const marineType = (INANIMATEOBJECT_TYPE)subtype;

		Check((int)alienType == number && (int)marineType == number,
			"a ghost's subtype " + std::to_string(number) + " (pldghost.cpp's alien, npc_ghosts.cpp's marine) is kept as it is");
	}

	// The byte a message carries. The game's own "no type", IOT_Non (-1), handed to CreateNetGhost's unsigned char, arrives as 255.
	struct Byte
	{
		unsigned char byte;
		char const *what;
	};

	Byte const messageBytes[] = {
		{ 16, "16" },
		{ 255, "255" },
		{ (unsigned char)IOT_Non, "IOT_Non, the game's own -1, as a byte" },
	};

	for (Byte const &sent : messageBytes)
	{
		volatile unsigned char fromTheNetwork = sent.byte;
		unsigned char const IOType = fromTheNetwork;
		INANIMATEOBJECT_TYPE const ghostType = (INANIMATEOBJECT_TYPE)IOType;

		Check((int)ghostType == (int)sent.byte, std::string("a message's type byte ") + sent.what + " (pldghost.cpp CreateNetGhost) is kept as it is, " +
			std::to_string((int)sent.byte));
	}
}

static void TestTheGameWritesTheseCasts()
{
	puts("The casts above are the game's own:");

	struct Cast
	{
		char const *file;
		char const *text;
	};

	Cast const casts[] = {
		{ "avpx/game/levels/object_setup.cpp", "tdio->typeId = (INANIMATEOBJECT_TYPE)ss->Type;" },
		{ "avpx/game/levels/object_setup.cpp", "tdio->typeId = (INANIMATEOBJECT_TYPE)asc->Strategy->Type;" },
		{ "avpx/engine/network/pldghost.cpp", "ghostData->IOType=(INANIMATEOBJECT_TYPE)IOType;" },
		{ "avpx/engine/network/pldghost.cpp", "ghostData->IOType = static_cast<enum inanimateobject_type>(ghostData->subtype);" },
		{ "avpx/engine/network/npc_ghosts.cpp", "ghostData->IOType = (INANIMATEOBJECT_TYPE)ghostData->subtype;" },
	};

	for (Cast const &cast : casts)
	{
		Check(ReadSourceFile(cast.file).find(cast.text) != std::string::npos, std::string(cast.file) + " has \"" + cast.text + "\"");
	}

	// The message's byte, on its way to the cast: CreateNetGhost takes it as an unsigned char
	std::string const ghost = SourceSlice(ReadSourceFile("avpx/engine/network/pldghost.cpp"), "STRATEGYBLOCK *CreateNetGhost(", ")",
		kSliceEndAfterTheStart, [](const std::string &why) { Check(false, why.c_str()); });

	Check(ghost.find("unsigned char IOType") != std::string::npos, "CreateNetGhost takes the type as a byte, unsigned char IOType");
}

int main()
{
	TestTheTypeIsHeldInAnInt();
	TestTheCastsGiveTheNumberBack();
	TestTheGameWritesTheseCasts();

	printf("%s\n", checksFailed ? "SOME CHECKS FAILED" : "all checks passed");
	return checksFailed ? 1 : 0;
}
