// The test for a read outside the table of weapons: a gun to pick up whose number isn't a weapon's. Written 2026-12-06 for the AvP port.
//
// THE READ. A gun lying in a level for the player to pick up is a simple object of type 2 (IOT_Weapon), and which gun it is comes from
// the level file, unchecked: its ExtraData becomes the object's subType (object_setup.cpp, pvisible.cpp). Walking over it hands that number
// to AbleToPickupWeapon (inventory.cpp), whose only checks on it were LOCALASSERTs, which a release build leaves out. A Predator's and an
// Alien's empty weapon slots hold NULL_WEAPON, -1 (equipment.cpp), so a gun numbered -1 found one of those slots, and the code went on to
// TemplateWeapon[-1]: it read the bytes before the table of weapons as a weapon, its ammunition's number among them, and looked those up in
// turn. Another player's dropped gun reaches the same function with a number that came over the network (inventory.cpp, the ghost's
// subtype).
//
// AND THE NUMBER AS A WEAPON_ID. Both callers made the number a WEAPON_ID (static_cast) before anything looked at it. In C++ a number
// outside the values an enum can hold, made into that enum, is undefined; WEAPON_ID's run from -1 to a little past its last weapon. So the
// whole number is now handed over as it is, checked, and only then made a WEAPON_ID.
//
// WHAT IT TESTS
//
// Picking a gun up needs a running game with such a level, so this test reads the game's own source instead, as
// tests/npc_crashes_test.cpp does, and fails if the fix is taken away:
//   1. AbleToPickupWeapon takes the whole number, and reads the table of weapons (so the order below has something to be before);
//   2. it refuses a number outside the table, below 0 or MAX_NO_OF_WEAPON_TEMPLATES or more, with a real check;
//   3. that check comes before the number is made a WEAPON_ID, and before anything uses it: the network check, the search for its slot
//      and the table;
//   4. both callers hand it the number as it is, with no static_cast on the way.
//
// HOW IT RUNS
//
// tests/build.ps1 compiles this, and the program gives back a non-zero result if any check failed. It needs no game files. /FC in its
// settings is how the source files are found.
//
// RED FIRST: on avpx_main 52463859 all four checks fail, and so does the function's own marker (it took a WEAPON_ID). Check 4 reads the
// callers outside that marker, and fails there on its own.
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

static bool Has(std::string const &text, std::string const &part)
{
	return text.find(part) != std::string::npos;
}

// Are both there, and the first earlier than the second?
static bool BothAndBefore(std::string const &text, std::string const &first, std::string const &second)
{
	std::string::size_type const a = text.find(first);
	std::string::size_type const b = text.find(second);

	return a != std::string::npos && b != std::string::npos && a < b;
}

static void TestTheWeaponNumber()
{
	puts("A gun to pick up, and its number (inventory.cpp AbleToPickupWeapon):");

	std::string const inventory = ReadSourceFile("avpx/game/player/inventory.cpp");
	std::string const pickup = Between(inventory, "static int AbleToPickupWeapon(int weaponNumber)\n{", "\n}\n");
	std::string const refused = "if (weaponNumber < 0 || weaponNumber >= MAX_NO_OF_WEAPON_TEMPLATES)\n\t{\n\t\treturn 0;\n\t}";
	std::string const madeAWeapon = "WEAPON_ID const weaponID = static_cast<WEAPON_ID>(weaponNumber);";

	Check(Has(pickup, "TemplateWeapon[weaponID]"), "it takes the whole number, and reads the table of weapons, so the order below has something to be before");
	Check(Has(pickup, refused), "a number outside the table, below 0 or MAX_NO_OF_WEAPON_TEMPLATES or more, is refused by a real check, not an assert a release build leaves out");
	Check(BothAndBefore(pickup, refused, madeAWeapon) && BothAndBefore(pickup, madeAWeapon, "IsKeptOutOfNetworkGames(weaponID)") &&
		BothAndBefore(pickup, madeAWeapon, "SlotForThisWeapon(weaponID)") && BothAndBefore(pickup, madeAWeapon, "TemplateWeapon[weaponID]"),
		"and before the number is made a WEAPON_ID or used: a gun numbered -1 found a Predator's or an Alien's empty slot and read TemplateWeapon[-1]");

	Check(Has(inventory, "AbleToPickupWeapon(objStatPtr->subType)") && Has(inventory, "AbleToPickupWeapon(ghostData->subtype)") &&
		!Has(inventory, "AbleToPickupWeapon(static_cast"),
		"both callers, a level's gun and another player's dropped one, hand it the number as it is: a number made a WEAPON_ID before the check is undefined");
}

int main()
{
	TestTheWeaponNumber();

	printf("%s\n", checksFailed ? "SOME CHECKS FAILED" : "all checks passed");
	return checksFailed ? 1 : 0;
}
