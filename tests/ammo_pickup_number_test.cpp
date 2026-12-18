// The test for ammunition to pick up whose number isn't ammunition's: it was made an AMMO_ID before anything looked at it.
// Written 2026-12-06 for the AvP port.
//
// THE NUMBER. Ammunition lying in a level for the player to pick up is a simple object of type 3 (IOT_Ammo), and which ammunition it
// is comes from the level file, unchecked: its ExtraData becomes the object's subType (object_setup.cpp, pvisible.cpp). Another player's
// dropped ammunition comes with a number that came over the network (the ghost's subtype). Walking over it, or calling back the
// Predator's disc, hands that number to AbleToPickupAmmo (inventory.cpp), whose only checks on it were LOCALASSERTs, which a release
// build leaves out. Every caller made the number an AMMO_ID (static_cast) first, and in C++ a number outside the values an enum can
// hold, made into that enum, is undefined: AMMO_ID's run from -1 to a little past its last kind of ammunition. In practice an unknown
// number found no slot and was refused, and nothing was read outside the table of ammunition, but undefined is undefined. The same was
// fixed for guns (tests/weapon_pickup_number_test.cpp). So the whole number is now handed over as it is, checked, and only then made
// an AMMO_ID.
//
// WHAT IT TESTS
//
// Picking ammunition up needs a running game with such a level, so this test reads the game's own source instead, as
// tests/weapon_pickup_number_test.cpp does, and fails if the fix is taken away:
//   1. AbleToPickupAmmo, and its declaration, take the whole number, and the function uses it (so the order below has something to be
//      before);
//   2. it refuses a number outside the table, below 0 or MAX_NO_OF_AMMO_TEMPLATES or more, with a real check;
//   3. that check comes before the number is made an AMMO_ID, and that before anything uses it: the sniper check, the switches, the
//      M79's own count and the table;
//   4. all four callers, two that walk over ammunition and two that call back the disc, hand it the number as it is, with no
//      static_cast on the way.
// The test looks for the code as it's written, so a change of spelling, the same in meaning, fails it too: change the text here with it.
//
// HOW IT RUNS
//
// tests/build.ps1 compiles this, and the program gives back a non-zero result if any check failed. It needs no game files. /FC in its
// settings is how the source files are found.
//
// RED FIRST: on 1208d850 the function's marker and checks 1-3 fail (it took an AMMO_ID), and check 4 fails on its own.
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

// How many times part is in text
static int Count(std::string const &text, std::string const &part)
{
	int found = 0;

	for (std::string::size_type at = text.find(part); at != std::string::npos; at = text.find(part, at + 1))
	{
		found++;
	}

	return found;
}

// Are both there, and the first earlier than the second?
static bool BothAndBefore(std::string const &text, std::string const &first, std::string const &second)
{
	std::string::size_type const a = text.find(first);
	std::string::size_type const b = text.find(second);

	return a != std::string::npos && b != std::string::npos && a < b;
}

static void TestTheAmmoNumber()
{
	puts("Ammunition to pick up, and its number (inventory.cpp AbleToPickupAmmo):");

	std::string const inventory = ReadSourceFile("avpx/game/player/inventory.cpp");
	std::string const pickup = Between(inventory, "static int AbleToPickupAmmo(int ammoNumber)\n{", "\n}\n");
	std::string const refused = "if (ammoNumber < 0 || ammoNumber >= MAX_NO_OF_AMMO_TEMPLATES)\n\t{\n\t\treturn 0;\n\t}";
	std::string const madeAmmo = "AMMO_ID const ammoID = static_cast<AMMO_ID>(ammoNumber);";

	Check(Has(inventory, "static int AbleToPickupAmmo(int ammoNumber);") && Has(pickup, "switch(ammoID)") && Has(pickup, "TemplateAmmo[ammoID]"),
		"it and its declaration take the whole number, and it uses it, so the order below has something to be before");
	Check(Has(pickup, refused),
		"a number outside the table, below 0 or MAX_NO_OF_AMMO_TEMPLATES or more, is refused by a real check, not an assert a release build leaves out");
	Check(BothAndBefore(pickup, refused, madeAmmo) && BothAndBefore(pickup, madeAmmo, "ammoID == AMMO_SNIPER") &&
		BothAndBefore(pickup, madeAmmo, "switch(ammoID)") && BothAndBefore(pickup, madeAmmo, "M79_TakeAmmo(ammoID") &&
		BothAndBefore(pickup, madeAmmo, "TemplateAmmo[ammoID]"),
		"and before the number is made an AMMO_ID, which comes before anything uses it");

	Check(Count(inventory, "AbleToPickupAmmo(objStatPtr->subType)") == 2 && Count(inventory, "AbleToPickupAmmo(ghostData->subtype)") == 2 &&
		!Has(inventory, "AbleToPickupAmmo(static_cast"),
		"all four callers, a level's ammunition, another player's, and the disc called back from either, hand it the number as it is");
}

int main()
{
	TestTheAmmoNumber();

	printf("%s\n", checksFailed ? "SOME CHECKS FAILED" : "all checks passed");
	return checksFailed ? 1 : 0;
}
