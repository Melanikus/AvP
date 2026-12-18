// The test for six enums a level file gives a number to: a switch's mode, a link switch's mode, a light effect's kind and state, and a
// placed light's kind and on/off kind. Each is held in an int, so every number is one of its values.
// Written 2026-12-06 for the AvP port.
//
// THE PROBLEM. Each of these comes from a number in the level file, made the enum with a plain cast and no check (5 below says where),
// and a save gives them back the same way. None of the six had a type of its own to hold its names in. C++ then says its values are only
// those of the smallest range that holds the names (C++17 [dcl.enum]/8): 0 to 7 for the two modes and the light effect's state, 0 to 3
// for the other three. Making the enum from any other number is undefined ([expr.static.cast]/10): the compiler may assume it never
// happens, but a level file can give any number. It's the same as an object's type (tests/object_type_test.cpp), and the fix is the
// same: each enum is now held in an int (": int"), so every int is one of its values. A number the game has no name for falls through
// every switch on it, as it did in 1999. The game's own levels give none (surveyed 2026-12-06): switches' modes 0, 1, 2, 4 and 5, link
// switches' 0, 1 and 2, light effects' kinds 0 to 3 and states 0 and 1, placed lights' kinds and on/off kinds 0, 1 and 2.
//
// WHAT IT TESTS
//
// No game is needed: each enum is checked by what the compiler allows. Only an enum with a type of its own can be made with braces from a
// number, BSWITCH_MODE{0} (C++17 [dcl.init.list]/3), so a test can ask the compiler whether it can, and the answer is a check that fails
// rather than a build that breaks:
//   1. the question works on this compiler: yes for an enum held in an int, no for one with no type of its own (so 2 can fail);
//   2. each of the six is held in an int;
//   3. each one's size and alignment are an int's, as they were, so nothing that holds one moves; the blocks that hold them have their
//      sizes printed, to compare with the base;
//   4. the six casts as the game writes them, each carrying numbers past the names, give the same number back (a light effect's numbers
//      are unsigned longs in the file, so one past an int's top comes back as the int with the same bits);
//   5. those six casts are still written in the game as this test writes them, so 4 tests the game's own.
// The test looks for the code as it's written, so a change of spelling, the same in meaning, fails 5: change the text here with it.
//
// HOW IT RUNS
//
// tests/build.ps1 compiles this, and the program gives back a non-zero result if any check failed. It needs no game files. /FC in its
// settings is how the source files are found.
//
// RED FIRST: on b6c66634, 2 fails for each of the six, and the others pass: a compiler that makes nothing of the undefined case gives the
// numbers back all the same, which is why 2 asks the compiler itself.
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
#include "bh_binary_switch.h"
#include "bh_link_switch.h"
#include "bh_light.h"
#include "bh_light_fx.h"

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

// 2 and 3 for one of the six
template <typename Enum>
static void CheckHeldInAnInt(char const *name)
{
	Check(BracesTakeANumber<Enum>(),
		std::string(name) + " is held in an int (\": int\"), so every int is one of its values and making it from any number is defined");
	Check(std::is_same<typename std::underlying_type<Enum>::type, int>::value && sizeof(Enum) == sizeof(int) && alignof(Enum) == alignof(int),
		std::string("and its size and alignment are an int's, so nothing that holds one moves"));
}

static void TestEachIsHeldInAnInt()
{
	puts("Each of the six, made from any number:");

	Check(BracesTakeANumber<EnumHeldInAnInt>() && !BracesTakeANumber<EnumWithNoTypeOfItsOwn>(),
		"the question works here: an enum held in an int can be made with braces from a number, one with no type of its own can't");

	CheckHeldInAnInt<BSWITCH_MODE>("BSWITCH_MODE (bh_binary_switch.h), a switch's mode,");
	CheckHeldInAnInt<LSWITCH_MODE>("LSWITCH_MODE (bh_link_switch.h), a link switch's mode,");
	CheckHeldInAnInt<LIGHT_FX_TYPE>("LIGHT_FX_TYPE (ltfx_exp.h), a light effect's kind,");
	CheckHeldInAnInt<LIGHT_FX_STATE>("LIGHT_FX_STATE (ltfx_exp.h), a light effect's state,");
	CheckHeldInAnInt<LIGHT_TYPE>("LIGHT_TYPE (bh_light.h), a placed light's kind,");
	CheckHeldInAnInt<LIGHT_ON_OFF_TYPE>("LIGHT_ON_OFF_TYPE (bh_light.h), a placed light's on/off kind,");

	printf("  (sizes, to compare with the base: a switch %u and its tools data %u, a link switch %u and %u, a placed light %u and %u,"
		" a light effect %u)\n",
		(unsigned)sizeof(BINARY_SWITCH_BEHAV_BLOCK), (unsigned)sizeof(BIN_SWITCH_TOOLS_TEMPLATE), (unsigned)sizeof(LINK_SWITCH_BEHAV_BLOCK),
		(unsigned)sizeof(LINK_SWITCH_TOOLS_TEMPLATE), (unsigned)sizeof(PLACED_LIGHT_BEHAV_BLOCK), (unsigned)sizeof(TOOLS_DATA_PLACEDLIGHT),
		(unsigned)sizeof(LIGHT_FX_BEHAV_BLOCK));
}

// The casts, each as the game writes it, from a number kept in a volatile so the compiler can't work the answer out beforehand
static void TestTheCastsGiveTheNumberBack()
{
	puts("The game's casts, with numbers past the names:");

	int const levelNumbers[] = { 8, -1, INT_MAX, INT_MIN };

	for (int const number : levelNumbers)
	{
		std::string const said = std::to_string(number);

		// bh_binary_switch.cpp and bh_link_switch.cpp: the tools data's mode is an int
		volatile int fromTheFile = number;
		BIN_SWITCH_TOOLS_TEMPLATE switchTools = {};
		LINK_SWITCH_TOOLS_TEMPLATE linkTools = {};
		switchTools.mode = fromTheFile;
		linkTools.mode = fromTheFile;
		BIN_SWITCH_TOOLS_TEMPLATE *const bs_tt = &switchTools;
		LINK_SWITCH_TOOLS_TEMPLATE *const ls_tt = &linkTools;

		BSWITCH_MODE const bs_mode = (BSWITCH_MODE)bs_tt->mode;
		LSWITCH_MODE const ls_mode = (LSWITCH_MODE)ls_tt->mode;

		Check((int)bs_mode == number, "a switch's Mode " + said + " (bh_binary_switch.cpp) is kept as it is");
		Check((int)ls_mode == number, "a link switch's Mode " + said + " (bh_link_switch.cpp) is kept as it is");

		// object_setup.cpp: a placed light's two numbers are ints in its chunk
		volatile int fromTheChunk = number;
		int const light_type = fromTheChunk;
		int const on_off_type = fromTheChunk;
		LIGHT_TYPE const type = (LIGHT_TYPE)light_type;
		LIGHT_ON_OFF_TYPE const onOff = (LIGHT_ON_OFF_TYPE)on_off_type;

		Check((int)type == number && (int)onOff == number, "a placed light's light type and on/off type " + said + " (object_setup.cpp) are kept as they are");
	}

	// bh_light_fx.cpp: a light effect's two numbers are unsigned longs in its strategy
	unsigned long const effectNumbers[] = { 4, 6, 0x7FFFFFFFul, 0x80000000ul, 0xFFFFFFFFul };

	for (unsigned long const number : effectNumbers)
	{
		volatile unsigned long fromTheStrategy = number;
		unsigned long const type = fromTheStrategy;
		unsigned long const init_state = fromTheStrategy;
		LIGHT_FX_TYPE const kind = static_cast<LIGHT_FX_TYPE>(type);
		LIGHT_FX_STATE const state = static_cast<LIGHT_FX_STATE>(init_state);

		Check((int)kind == (int)number && (int)state == (int)number,
			"a light effect's type and starting state " + std::to_string(number) + " (bh_light_fx.cpp) are kept as the int with the same bits, " +
			std::to_string((int)number));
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
		{ "avpx/game/level-objects/bh_binary_switch.cpp", "bs_bhv->bs_mode = (BSWITCH_MODE)bs_tt->mode;" },
		{ "avpx/game/level-objects/bh_link_switch.cpp", "ls_bhv->ls_mode = (LSWITCH_MODE)ls_tt->mode;" },
		{ "avpx/game/level-objects/bh_light_fx.cpp", "lfxbb->type = static_cast<LIGHT_FX_TYPE>(lfxtt->light_data.type);" },
		{ "avpx/game/level-objects/bh_light_fx.cpp", "lfxbb->current_state = static_cast<LIGHT_FX_STATE>(lfxtt->light_data.init_state);" },
		{ "avpx/game/levels/object_setup.cpp", "pltd->type=(LIGHT_TYPE)lchunk->light.light_type;" },
		{ "avpx/game/levels/object_setup.cpp", "pltd->on_off_type=(LIGHT_ON_OFF_TYPE)lchunk->light.on_off_type;" },
	};

	for (Cast const &cast : casts)
	{
		Check(ReadSourceFile(cast.file).find(cast.text) != std::string::npos, std::string(cast.file) + " has \"" + cast.text + "\"");
	}

	// What each cast starts from: the tools data's mode is an int, and a light effect's numbers are unsigned longs
	Check(std::is_same<decltype(BIN_SWITCH_TOOLS_TEMPLATE::mode), int>::value && std::is_same<decltype(LINK_SWITCH_TOOLS_TEMPLATE::mode), int>::value,
		"a switch's and a link switch's tools data hold the mode as an int");
	Check(ReadSourceFile("avpx/game/level-objects/ltfx_exp.h").find("unsigned long type;\n\tunsigned long init_state;") != std::string::npos,
		"a light effect's type and starting state are unsigned longs (ltfx_exp.h)");
	Check(ReadSourceFile("avpx/engine/files/chunk_light.hpp").find("int light_type;\n\tint on_off_type;") != std::string::npos,
		"a placed light's light type and on/off type are ints (chunk_light.hpp)");
}

int main()
{
	TestEachIsHeldInAnInt();
	TestTheCastsGiveTheNumberBack();
	TestTheGameWritesTheseCasts();

	printf("%s\n", checksFailed ? "SOME CHECKS FAILED" : "all checks passed");
	return checksFailed ? 1 : 0;
}
