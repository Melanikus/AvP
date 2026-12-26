// Tests for the Predator's wristblade strike number, in avpx/game/weapons/wristblade_strike.h, and a pin on the text of weapons.cpp that uses it.
//
// WHAT IT DOESN'T TEST: nothing here swings the blade in the game. The text pins read weapons.cpp, because it is not built here: they fail if the shift is put back or the saved number is taken unchecked, but they do not run the game.

#include "wristblade_strike.h"

#include <algorithm>
#include <climits>
#include <fstream>
#include <sstream>
#include <stdio.h>
#include <string>

static int checksFailed = 0;

static void Check(bool good, const std::string &what)
{
	printf("%s  %s\n", good ? "ok    " : "FAILED", what.c_str());
	checksFailed += good ? 0 : 1;
}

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
	std::string text = all.str();
	text.erase(std::remove(text.begin(), text.end(), '\r'), text.end());   // a Windows checkout ends its lines with \r\n: read the same either way
	return text;
}

int main()
{
	int const numbers[] = { INT_MIN, INT_MIN + 1, -1000, -33, -32, -31, -2, -1, 0, 1, 2, 5, 29, 30, 31, 32, 33, 63, 64, 1000, INT_MAX - 1, INT_MAX };

	puts("Which strike numbers fit (-1 is the blade held back, 0 to 30 are marks):");
	for (int n : numbers)
	{
		bool const expected = (n == -1) || (0 <= n && n <= 30);
		Check(Wristblade_StrikeTypeFits(n) == expected, "strike number " + std::to_string(n) + (expected ? " fits" : " does not fit"));
	}

	puts("The flag looked for in the animation:");
	for (int n : numbers)
	{
		int const expected = (0 <= n && n <= 30) ? (int)(1u << n) : 0;
		Check(Wristblade_StrikeFlag(n) == expected, "strike number " + std::to_string(n) + " looks for flag " + std::to_string(expected));
	}
	Check(Wristblade_StrikeFlag(0) == 1, "mark 0 is the lowest bit");
	Check(Wristblade_StrikeFlag(5) == 32, "mark 5 is bit 5");
	Check(Wristblade_StrikeFlag(30) == 0x40000000, "the last mark is bit 30");
	Check(Wristblade_StrikeFlag(-1) == 0, "the blade held back looks for no mark");
	Check(Wristblade_StrikeFlag(31) == 0, "bit 31 is the sign: no mark is made from it");
	Check(kWristbladeStrikeTypeMost == 30, "the most is 30");

	puts("Every number that fits gives its own single bit, and the others give none:");
	{
		int single = 0, none = 0, wrong = 0;
		for (int n = -1000; n <= 1000; n++)
		{
			int const flag = Wristblade_StrikeFlag(n);
			bool const oneBit = flag > 0 && (flag & (flag - 1)) == 0;
			if (Wristblade_StrikeTypeFits(n) && n >= 0)
			{
				single += oneBit ? 1 : 0;
				wrong += oneBit ? 0 : 1;
			}
			else
			{
				none += flag == 0 ? 1 : 0;
				wrong += flag == 0 ? 0 : 1;
			}
		}
		Check(single == 31, "31 numbers (0 to 30) give one bit each");
		Check(none == 2001 - 31, "every other number from -1000 to 1000 gives no flag");
		Check(wrong == 0, "no number gives the wrong kind of flag");
	}

	puts("weapons.cpp (A PIN ON ITS TEXT, NOT A RUN: it fails if the shift is put back or the saved number is taken unchecked):");
	std::string const weapons = ReadSourceFile("avpx/game/weapons/weapons.cpp");
	Check(!weapons.empty(), "weapons.cpp could be read");
	Check(weapons.find("1<<Wristblade_StrikeType") == std::string::npos && weapons.find("1 << Wristblade_StrikeType") == std::string::npos, "SOURCE: no shift by Wristblade_StrikeType is left in weapons.cpp");
	Check(weapons.find("flag=Wristblade_StrikeFlag(Wristblade_StrikeType);") != std::string::npos, "SOURCE: the wind-up gets its flag from Wristblade_StrikeFlag");
	std::string::size_type const loadAt = weapons.find("void Load_WeaponsCGlobals(SAVE_BLOCK_HEADER* header)");
	std::string::size_type const takeAt = weapons.find("Wristblade_StrikeType = block->Wristblade_StrikeType;", loadAt);
	std::string::size_type const askAt = weapons.rfind("Wristblade_StrikeTypeFits(block->Wristblade_StrikeType)", takeAt);
	Check(loadAt != std::string::npos && takeAt != std::string::npos && askAt != std::string::npos && loadAt < askAt && takeAt - askAt < 120, "SOURCE: Load_WeaponsCGlobals takes the saved strike number only after Wristblade_StrikeTypeFits says it fits");
	Check(takeAt != std::string::npos && weapons.find("LogErrorString(", takeAt) < takeAt + 400, "SOURCE: a saved strike number that does not fit is logged");

	printf("%s\n", checksFailed ? "SOME CHECKS FAILED" : "All checks passed");

	return checksFailed ? 1 : 0;
}
