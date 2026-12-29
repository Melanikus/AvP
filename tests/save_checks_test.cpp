// A test of the checks on what a save file says.
// Written 2026-11-04 by Melanikus for the AvP port.
//
// WHAT IT TESTS
//
// avpx/game/levels/save_checks.cpp holds the checks that apply in many places. This test hands them made-up numbers, good and bad, and looks at what
// comes back. It reads no save file: there are none in this repository.
//
// HOW IT RUNS
//
// tests/build.ps1 compiles this file and avpx/game/levels/save_checks.cpp, with the settings in tests/save_checks_test.args. The program prints a line
// for each check, and gives back a non-zero result if any check failed.

#include <limits.h>
#include <stdio.h>
#include <string.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

#include "3dc.h"
#include "dynblock.h"
#include "gamedef.h"
#include "strategy_def.h"
#include "env_info.h"
#include "equipment.h"
#include "vision.h"
#include "save_checks.h"

static int checksFailed = 0;

static void Check(bool passed, const char *what)
{
	printf("%s: %s\n", passed ? "ok    " : "FAILED", what);
	if (!passed)
	{
		checksFailed++;
	}
}

static void TestSlotNumbers()
{
	Check(Save_SlotNumbersAreValid(I_Marine, 0, I_Easy), "a marine's first level on easy");
	Check(Save_SlotNumbersAreValid(I_Predator, 0, I_Easy), "a predator's first level on easy");
	Check(Save_SlotNumbersAreValid(I_Alien, 0, I_Easy), "an alien's first level on easy");
	Check(Save_SlotNumbersAreValid(I_Marine, MAX_NO_OF_MARINE_EPISODES - 1, I_Impossible), "a marine's last level on impossible");
	Check(Save_SlotNumbersAreValid(I_Predator, MAX_NO_OF_PREDATOR_EPISODES - 1, I_Impossible), "a predator's last level on impossible");
	Check(Save_SlotNumbersAreValid(I_Alien, MAX_NO_OF_ALIEN_EPISODES - 1, I_Impossible), "an alien's last level on impossible");

	Check(!Save_SlotNumbersAreValid(3, 0, I_Easy), "no fourth species");
	Check(!Save_SlotNumbersAreValid(255, 0, I_Easy), "no species 255");
	Check(!Save_SlotNumbersAreValid(-1, 0, I_Easy), "no negative species");
	Check(!Save_SlotNumbersAreValid(I_Marine, MAX_NO_OF_MARINE_EPISODES, I_Easy), "one marine level past the end");
	Check(!Save_SlotNumbersAreValid(I_Predator, MAX_NO_OF_PREDATOR_EPISODES, I_Easy), "one predator level past the end");
	Check(!Save_SlotNumbersAreValid(I_Alien, MAX_NO_OF_ALIEN_EPISODES, I_Easy), "one alien level past the end");
	Check(!Save_SlotNumbersAreValid(I_Marine, -1, I_Easy), "no negative level");
	Check(!Save_SlotNumbersAreValid(I_Marine, 0, I_MaxDifficulties), "one difficulty past the end");
	Check(!Save_SlotNumbersAreValid(I_Marine, 0, -1), "no negative difficulty");
}

static void TestTableNumbers()
{
	Check(Save_WeaponSlotIsValid(WEAPON_SLOT_1), "the first weapon slot");
	Check(Save_WeaponSlotIsValid(MAX_NO_OF_WEAPON_SLOTS - 1), "the last weapon slot");
	Check(!Save_WeaponSlotIsValid(MAX_NO_OF_WEAPON_SLOTS), "one weapon slot past the end");
	Check(!Save_WeaponSlotIsValid(-1), "no negative weapon slot");

	Check(Save_WeaponStateIsValid(WEAPONSTATE_IDLE), "the first weapon state");
	Check(Save_WeaponStateIsValid(MAX_NO_OF_WEAPON_STATES - 1), "the last weapon state");
	Check(!Save_WeaponStateIsValid(MAX_NO_OF_WEAPON_STATES), "one weapon state past the end");
	Check(!Save_WeaponStateIsValid(-1), "no negative weapon state");

	Check(Save_VisionModeIsValid(VISION_MODE_NORMAL), "the first vision mode");
	Check(Save_VisionModeIsValid(NUMBER_OF_VISION_MODES - 1), "the last vision mode");
	Check(!Save_VisionModeIsValid(NUMBER_OF_VISION_MODES), "one vision mode past the end");
	Check(!Save_VisionModeIsValid(-1), "no negative vision mode");

	Check(Save_AmmoIsValid(0), "the first kind of ammunition");
	Check(Save_AmmoIsValid(AMMO_GRENADE), "the grenade launcher's first kind");
	Check(Save_AmmoIsValid(MAX_NO_OF_AMMO_TEMPLATES - 1), "the last kind of ammunition");
	Check(!Save_AmmoIsValid(MAX_NO_OF_AMMO_TEMPLATES), "one kind of ammunition past the end");
	Check(!Save_AmmoIsValid(AMMO_NONE), "no ammunition at all isn't a choice");
}

static void TestWeaponSwaps()
{
	Check(Save_SwapFitsWeaponState(WEAPONSTATE_UNREADYING, WEAPON_SLOT_1), "a weapon being put away, with a slot to go to");
	Check(Save_SwapFitsWeaponState(WEAPONSTATE_IDLE, WEAPON_FINISHED_SWAPPING), "a weapon in the hands, with no swap going on");
	Check(!Save_SwapFitsWeaponState(WEAPONSTATE_UNREADYING, WEAPON_FINISHED_SWAPPING), "a weapon being put away with no swap going on is refused");
}

static void TestListPlaces()
{
	Check(Save_PlaceInListOrNone(0, 3) == 0, "the first place in a list");
	Check(Save_PlaceInListOrNone(2, 3) == 2, "the last place in a list");
	Check(Save_PlaceInListOrNone(-1, 3) == -1, "none stays none");
	Check(Save_PlaceInListOrNone(3, 3) == -1, "one place past the end is none");
	Check(Save_PlaceInListOrNone(-2, 3) == -1, "a negative place is none");
	Check(Save_PlaceInListOrNone(0, 0) == -1, "an empty list has no first place");
	Check(Save_PlaceInListOrNone(0, -1) == -1, "a list that was never filled has no first place");
}

static void TestNames()
{
	char const name[] = "sound.wav";
	int const length = (int)sizeof(name);
	int const huge = 2147483647, negative = -1, zero = 0;
	char const noEnd[4] = { 'a', 'b', 'c', 'd' };
	int const four = 4;

	Check(Save_NameFillsBlock(20 + length, 20, &length, name), "a name that fills the block, end mark and all");
	Check(!Save_NameFillsBlock(19, 20, &length, name), "a block too small to hold the length isn't read");
	Check(!Save_NameFillsBlock(8, 20, 0, name), "a bare header isn't read at all");
	Check(!Save_NameFillsBlock(20 + length + 1, 20, &length, name), "a block with room left over");
	Check(!Save_NameFillsBlock(20 + length - 1, 20, &length, name), "a name longer than the block");
	// the byte before an empty name is an end mark, so a check that looked there would be fooled
	char const before[2] = { 0, 'a' };
	Check(!Save_NameFillsBlock(20, 20, &zero, &before[1]), "a name with nothing in it, not even its end mark");
	Check(!Save_NameFillsBlock(20, 20, &negative, name), "a negative length");
	Check(!Save_NameFillsBlock(20, 20, &huge, name), "a huge length");
	Check(!Save_NameFillsBlock(24, 20, &four, noEnd), "a name with no end mark");

	// Save_TakeName (added 2026-12-22): a name is taken out of a save block WITH ITS LENGTH, its end mark found inside the bytes the block gives it, and
	// from then on it is compared by its length (SaveName_Is), never read as a string that could run past the block. One with no 0 inside is refused, in words
	char const full[8] = { 'a', 'b', 'c', 'd', 'e', 'f', 'g', 'h' };
	char const endsAtTheEnd[8] = { 'a', 'b', 'c', 'd', 'e', 'f', 'g', 0 };
	char const endsAtTheStart[8] = { 0, 'b', 'c', 'd', 'e', 'f', 'g', 'h' };
	SaveName taken = { "untouched", 9 };
	Check(!Save_TakeName(full, sizeof(full), &taken), "a name field full to its end with no end mark is refused");
	Check(taken.length == 9 && strcmp(taken.text, "untouched") == 0, "and the name given back is left as it was");
	Check(!Save_TakeName(endsAtTheEnd, sizeof(endsAtTheEnd) - 1, &taken), "an end mark one byte past the room is not looked at: refused");
	Check(!Save_TakeName(endsAtTheStart, 0, &taken), "no room at all: refused");
	Check(Save_TakeName(endsAtTheEnd, sizeof(endsAtTheEnd), &taken) && taken.text == endsAtTheEnd && taken.length == 7, "an exact fit, its end mark the last byte, is taken, 7 long");
	Check(Save_TakeName(endsAtTheStart, sizeof(endsAtTheStart), &taken) && taken.length == 0, "an empty name, its end mark the first byte, is taken, 0 long");

	// SaveName_Is: the same name is the same length and the same letters; our own name's length comes from our own string
	SaveName const abcdefg = { endsAtTheEnd, 7 };
	SaveName const empty = { endsAtTheStart, 0 };
	SaveName const abc = { endsAtTheEnd, 3 };
	Check(SaveName_Is(abcdefg, "abcdefg"), "a name is the same as the same letters");
	Check(!SaveName_Is(abc, "abcdefg"), "and not as a longer name that starts the same");
	Check(!SaveName_Is(abcdefg, "abc"), "nor a shorter one");
	Check(!SaveName_Is(abcdefg, "abcdefh"), "nor one with a letter different");
	Check(SaveName_Is(empty, "") && !SaveName_Is(empty, "a"), "an empty name is only the same as an empty one");
	// SaveName_IsIgnoringCase: as _stricmp(name, own) == 0 said, for a file's name (A to Z and a to z the same, nothing else folded)
	char const mixed[4] = { 'A', 'b', 'C', 0 };
	SaveName const abcMixed = { mixed, 3 };
	Check(SaveName_IsIgnoringCase(abcMixed, "abc") && SaveName_IsIgnoringCase(abcMixed, "ABC"), "a file's name is the same in any case");
	Check(!SaveName_IsIgnoringCase(abcMixed, "abcd") && !SaveName_IsIgnoringCase(abcMixed, "ab"), "but not as a longer or shorter one");
	Check(!SaveName_IsIgnoringCase(abcMixed, "abd"), "nor one with a letter different");

	// Save_TakeNameFillingBlock: a sound's name, by Save_NameFillsBlock's stricter rule (its length is the rest of the block, its last byte the end mark),
	// taken with its length up to its first 0
	char const soundBlock[6] = { 'w', 'a', 'v', 0, 'x', 0 };
	int const six = 6, five = 5;
	Check(Save_TakeNameFillingBlock(20 + 6, 20, &six, soundBlock, &taken) && taken.text == soundBlock && taken.length == 3, "a sound's name that fills its block is taken, up to its first 0");
	Check(!Save_TakeNameFillingBlock(20 + 6, 20, &five, soundBlock, &taken), "a length that isn't the rest of the block is refused");
	Check(!Save_TakeNameFillingBlock(20 + 4, 20, &four, noEnd, &taken), "a sound's name with no end mark is refused");
}

static void TestMorphFrames()
{
	Check(Save_MorphFrameOrOwn(0, 7, 65536) == 0, "the first frame of a morph");
	Check(Save_MorphFrameOrOwn(65535, 7, 65536) == 65535, "the very end of the last frame");
	Check(Save_MorphFrameOrOwn(65536, 7, 65536) == 7, "one past the end keeps the door's own");
	Check(Save_MorphFrameOrOwn(-1, 7, 65536) == 7, "a negative frame keeps the door's own");
	Check(Save_MorphFrameOrOwn(2147483647, 7, 65536) == 7, "a huge frame keeps the door's own");
}

static void TestTextureSequences()
{
	// one entry of working space, two sequences and the empty entry at the end, then something that must never be reached
	int a = 1, b = 2, c = 3;
	void *list[5] = { 0, &a, &b, 0, &c };
	int const *animation = (int const *)list;

	Check(Save_TextureSequenceIsValid(animation, 0), "the first sequence");
	Check(Save_TextureSequenceIsValid(animation, 1), "the last sequence");
	Check(!Save_TextureSequenceIsValid(animation, 2), "one sequence past the end");
	Check(!Save_TextureSequenceIsValid(animation, 3), "a sequence beyond the empty entry");
	Check(!Save_TextureSequenceIsValid(animation, -1), "no negative sequence, which would be the working space");
	Check(!Save_TextureSequenceIsValid(0, 0), "no list at all");
}

static void TestRanges()
{
	Check(Save_NumberIsInRange(1, 1, 255), "the lowest number in a range");
	Check(Save_NumberIsInRange(255, 1, 255), "the highest number in a range");
	Check(!Save_NumberIsInRange(0, 1, 255), "one below a range");
	Check(!Save_NumberIsInRange(256, 1, 255), "one above a range");
}

static void MakeLive(DYNAMICSBLOCK &live)
{
	memset(&live, 0, sizeof(live));
	live.Mass = 100;
	live.DynamicsType = DYN_TYPE_SPHERE_COLLISIONS;
	live.ToppleForce = TOPPLE_FORCE_ALIEN;
}

static void TestDynamics()
{
	DYNAMICSBLOCK live, saved;

	// a real save
	MakeLive(live);
	memset(&saved, 0, sizeof(saved));
	saved.Position.vx = 1234;
	saved.Position.vy = -5678;
	saved.LinVelocity.vz = 99;
	saved.Mass = 30;
	saved.DynamicsType = DYN_TYPE_NRBB_COLLISIONS;
	saved.ToppleForce = TOPPLE_FORCE_FULL;
	saved.OrientEuler.EulerY = 4095;
	saved.GravityOn = 1;
	Save_RestoreDynamics(&live, &saved, kSaveHoldsWallsAndGravityOff);
	Check(live.Position.vx == 1234 && live.Position.vy == -5678 && live.LinVelocity.vz == 99, "where it is and how it moves come from the save");
	Check(live.Mass == 30, "a real mass comes from the save");
	Check(live.DynamicsType == DYN_TYPE_NRBB_COLLISIONS, "a real collision type comes from the save");
	Check(live.ToppleForce == TOPPLE_FORCE_FULL, "a real topple force comes from the save");
	Check(live.OrientEuler.EulerY == 4095, "an angle in range stays as it is");
	Check(live.GravityOn == 1, "the switches come from the save");

	// the first and last of each choice are real
	MakeLive(live);
	saved.DynamicsType = DYN_TYPE_NO_COLLISIONS;
	saved.ToppleForce = TOPPLE_FORCE_NONE;
	Save_RestoreDynamics(&live, &saved, kSaveHoldsWallsAndGravityOff);
	Check(live.DynamicsType == DYN_TYPE_NO_COLLISIONS, "the first collision type is real");
	Check(live.ToppleForce == TOPPLE_FORCE_NONE, "the first topple force is real");

	MakeLive(live);
	saved.DynamicsType = DYN_TYPE_CUBOID_COLLISIONS;
	Save_RestoreDynamics(&live, &saved, kSaveHoldsWallsAndGravityOff);
	Check(live.DynamicsType == DYN_TYPE_CUBOID_COLLISIONS, "the last collision type is real");

	// a crafted save
	MakeLive(live);
	memset(&saved, 0xFF, sizeof(saved));
	saved.Position.vx = 42;
	Save_RestoreDynamics(&live, &saved, kSaveHoldsWallsAndGravityOff);
	Check(live.CollisionReportPtr == 0, "an address in the save never gets in");
	Check(live.Mass == 100, "a mass of -1 keeps the object's own");
	Check(live.DynamicsType == DYN_TYPE_SPHERE_COLLISIONS, "a collision type of -1 keeps the object's own");
	Check(live.ToppleForce == TOPPLE_FORCE_ALIEN, "a topple force of -1 keeps the object's own");
	Check(live.Position.vx == 42, "the rest of a bad block still comes from the save");

	MakeLive(live);
	memset(&saved, 0, sizeof(saved));
	saved.Mass = 0;
	saved.DynamicsType = (enum DYN_TYPE)(DYN_TYPE_CUBOID_COLLISIONS + 1);
	saved.ToppleForce = (enum TOPPLE_FORCE)(TOPPLE_FORCE_FULL + 1);
	Save_RestoreDynamics(&live, &saved, kSaveHoldsWallsAndGravityOff);
	Check(live.Mass == 100, "a mass of 0 keeps the object's own");
	Check(live.DynamicsType == DYN_TYPE_SPHERE_COLLISIONS, "one collision type past the end keeps the object's own");
	Check(live.ToppleForce == TOPPLE_FORCE_ALIEN, "one topple force past the end keeps the object's own");

	MakeLive(live);
	memset(&saved, 0, sizeof(saved));
	saved.Mass = 30;
	saved.OrientEuler.EulerX = 4096;
	saved.OrientEuler.EulerY = -1;
	saved.OrientEuler.EulerZ = 4096 * 1000 + 7;
	saved.PrevOrientEuler.EulerX = -4096;
	saved.PrevOrientEuler.EulerY = 2147483647;
	saved.PrevOrientEuler.EulerZ = 5000;
	Save_RestoreDynamics(&live, &saved, kSaveHoldsWallsAndGravityOff);
	Check(live.OrientEuler.EulerX == 0, "an angle of 4096 is the same as 0");
	Check(live.OrientEuler.EulerY == 4095, "an angle of -1 is the same as 4095");
	Check(live.OrientEuler.EulerZ == 7, "an angle many turns round comes back in range");
	Check(live.PrevOrientEuler.EulerX == 0, "the last frame's angle too");
	Check(live.PrevOrientEuler.EulerY == 4095, "the last frame's huge angle comes back in range");
	Check(live.PrevOrientEuler.EulerZ == 904, "the last frame's third angle too");

	// nothing to write to
	Save_RestoreDynamics(0, &saved, kSaveHoldsWallsAndGravityOff);
	Check(true, "an object with no dynamics block is left alone");
}

// THE WALLS AND GRAVITY A SAVE CAN HOLD (save_checks.h). Added 2026-11-11 by Melanikus (Third) for the AvP port (#109, SAVE-HOSTILE-1): a
// save taken while an alien slid holds its walls and gravity off, and a save made to can hold either off for anything. Each kind keeps
// only what its own code can turn off, and the rest comes back as the object was made, counted as refused.
static void CheckRefusedBy(const char *check, int count, const char *what);
static void CheckNothingRefused(const char *what);

static void TestWallsAndGravity()
{
	DYNAMICSBLOCK live, saved;
	char words[200] = { 0 };

	// Made as 1999 makes an alien: the level's walls stop it, and gravity pulls it
	MakeLive(live);
	live.OnlyCollideWithObjects = 0;
	live.GravityOn = 1;
	memset(&saved, 0, sizeof(saved));
	saved.Mass = 30;
	saved.DynamicsType = DYN_TYPE_NRBB_COLLISIONS;
	saved.ToppleForce = TOPPLE_FORCE_FULL;
	saved.Position.vx = 777;
	saved.OnlyCollideWithObjects = 1;
	saved.GravityOn = 0;
	Save_StartCountingRefusals();

	// An alien saved mid-slide (or a save made so): it comes back with the level's walls and its gravity, where it was, and both are refused
	Save_RestoreDynamics(&live, &saved, kSaveHoldsNeitherOff);
	Check(live.OnlyCollideWithObjects == 0 && live.GravityOn == 1 && live.Position.vx == 777,
		"an alien saved with the level's walls and its gravity off comes back with both, where it was");
	Save_DescribeRefusals(words, sizeof(words));
	Check(strcmp(words, "save: 2 values refused, by the level's walls for an object 1, an object's gravity 1") == 0, "and both are counted as refused");
	Save_StartCountingRefusals();

	// The same save of a thrown flare: its gravity is as saved, as its own code turns it off, but never its walls
	MakeLive(live);
	live.GravityOn = 1;
	Save_RestoreDynamics(&live, &saved, kSaveHoldsGravityOff);
	Check(live.OnlyCollideWithObjects == 0 && live.GravityOn == 0, "a kind that turns its own gravity off keeps the gravity saved, but not the walls off");
	CheckRefusedBy("the level's walls for an object", 1, "and only the walls are refused");

	// The queen, climbing out of her pit: both as saved, nothing refused
	MakeLive(live);
	live.GravityOn = 1;
	Save_RestoreDynamics(&live, &saved, kSaveHoldsWallsAndGravityOff);
	Check(live.OnlyCollideWithObjects == 1 && live.GravityOn == 0, "the queen's walls and gravity are as saved, as she turns both off");
	CheckNothingRefused("and nothing is refused");

	// An alien's real save, walls and gravity on: as saved, nothing refused
	MakeLive(live);
	live.GravityOn = 1;
	saved.OnlyCollideWithObjects = 0;
	saved.GravityOn = 1;
	Save_RestoreDynamics(&live, &saved, kSaveHoldsNeitherOff);
	Check(live.OnlyCollideWithObjects == 0 && live.GravityOn == 1, "an alien saved as 1999 has it loads as it was");
	CheckNothingRefused("and nothing is refused");

	// Gravity alone off, for an alien: refused alone
	MakeLive(live);
	live.GravityOn = 1;
	saved.GravityOn = 0;
	Save_RestoreDynamics(&live, &saved, kSaveHoldsNeitherOff);
	Check(live.OnlyCollideWithObjects == 0 && live.GravityOn == 1, "an alien saved with only its gravity off has it back");
	CheckRefusedBy("an object's gravity", 1, "and only the gravity is refused");
}

// A good value has to count nothing, and a bad one has to count against the check that refused it and no other. If only the total were looked at, a later check could hide a missing one. The
// log's line names each check that refused something and how many times, so the whole line has to be just that one check, that many times.
static void CheckRefusedBy(const char *check, int count, const char *what)
{
	char words[200] = { 0 };

	Save_DescribeRefusals(words, sizeof(words));

	char wanted[120] = { 0 };

	snprintf(wanted, sizeof(wanted), "save: %d values refused, by %s %d", count, check, count);
	Check(strcmp(words, wanted) == 0, what);
	Save_StartCountingRefusals();
}

static void CheckNothingRefused(const char *what)
{
	char words[200] = { 0 };

	Save_DescribeRefusals(words, sizeof(words));
	Check(strcmp(words, "save: no values refused") == 0, what);
	Save_StartCountingRefusals();
}

static void TestCountingRefusals()
{
	Save_StartCountingRefusals();

	// everything a real save holds
	Save_WeaponSlotIsValid(0);
	Save_WeaponStateIsValid(0);
	Save_VisionModeIsValid(0);
	Save_AmmoIsValid(0);
	Save_SwapFitsWeaponState(WEAPONSTATE_UNREADYING, WEAPON_SLOT_1);
	Save_SwapFitsWeaponState(WEAPONSTATE_IDLE, WEAPON_FINISHED_SWAPPING);
	Save_PlaceInListOrNone(0, 3);
	Save_PlaceInListOrNone(-1, 3);
	Save_MorphFrameOrOwn(5, 1, 10);
	Save_NumberIsInRange(5, 1, 10);

	int const length = 4;
	char const goodName[4] = { 'a', 'b', 'c', 0 };

	Save_NameFillsBlock(14, 10, &length, goodName);

	void *const sequences[3] = { 0, (void *)goodName, 0 };

	Save_TextureSequenceIsValid((const int *)sequences, 0);

	DYNAMICSBLOCK live, saved;
	MakeLive(live);
	memset(&saved, 0, sizeof(saved));
	saved.Mass = 30;
	saved.DynamicsType = DYN_TYPE_NRBB_COLLISIONS;
	saved.ToppleForce = TOPPLE_FORCE_FULL;
	Save_RestoreDynamics(&live, &saved, kSaveHoldsWallsAndGravityOff);
	CheckNothingRefused("everything a real save holds counts nothing, and -1 for none is one of those");

	// each bad value, named
	Save_WeaponSlotIsValid(-1);
	CheckRefusedBy("a weapon slot", 1, "a bad weapon slot is counted against that check");
	Save_WeaponStateIsValid(MAX_NO_OF_WEAPON_STATES);
	CheckRefusedBy("a weapon's state", 1, "a bad weapon state");
	Save_VisionModeIsValid(NUMBER_OF_VISION_MODES);
	CheckRefusedBy("a vision mode", 1, "a bad vision mode");
	Save_AmmoIsValid(MAX_NO_OF_AMMO_TEMPLATES);
	CheckRefusedBy("a kind of ammunition", 1, "a bad kind of ammunition");
	Save_SwapFitsWeaponState(WEAPONSTATE_UNREADYING, WEAPON_FINISHED_SWAPPING);
	CheckRefusedBy("a weapon being put away with no slot to go to", 1, "a weapon being put away with no swap going on");
	Save_PlaceInListOrNone(3, 3);
	CheckRefusedBy("a place in a list", 1, "a place past the end of its list");
	Save_PlaceInListOrNone(-2, 3);
	CheckRefusedBy("a place in a list", 1, "a place below -1");
	Save_MorphFrameOrOwn(10, 1, 10);
	CheckRefusedBy("a morph's frame", 1, "a bad morph frame");
	Save_NumberIsInRange(11, 1, 10);
	CheckRefusedBy("a number out of its range", 1, "a number out of its range");
	Save_NameFillsBlock(9, 10, &length, goodName);
	CheckRefusedBy("a name in its block", 1, "a block too small for its name");
	Save_NameFillsBlock(15, 10, &length, goodName);
	CheckRefusedBy("a name in its block", 1, "a name that doesn't fill its block");
	Save_TextureSequenceIsValid(0, 0);
	CheckRefusedBy("a texture animation's sequence", 1, "a texture animation with no list");
	Save_TextureSequenceIsValid((const int *)sequences, 1);
	CheckRefusedBy("a texture animation's sequence", 1, "a sequence past the end of its list");

	MakeLive(live);
	memset(&saved, 0, sizeof(saved));
	saved.Mass = 0;
	saved.DynamicsType = DYN_TYPE_NRBB_COLLISIONS;
	saved.ToppleForce = TOPPLE_FORCE_FULL;
	Save_RestoreDynamics(&live, &saved, kSaveHoldsWallsAndGravityOff);
	CheckRefusedBy("a mass", 1, "a mass of nothing");

	MakeLive(live);
	saved.Mass = 30;
	saved.DynamicsType = (enum DYN_TYPE)9999;
	Save_RestoreDynamics(&live, &saved, kSaveHoldsWallsAndGravityOff);
	CheckRefusedBy("a kind of dynamics", 1, "a kind of dynamics that isn't one");

	MakeLive(live);
	saved.DynamicsType = DYN_TYPE_NRBB_COLLISIONS;
	saved.ToppleForce = (enum TOPPLE_FORCE)9999;
	Save_RestoreDynamics(&live, &saved, kSaveHoldsWallsAndGravityOff);
	CheckRefusedBy("a topple force", 1, "a topple force that isn't one");

	MakeLive(live);
	saved.ToppleForce = TOPPLE_FORCE_FULL;
	saved.CollisionReportPtr = (struct collisionreport *)&live;
	Save_RestoreDynamics(&live, &saved, kSaveHoldsWallsAndGravityOff);
	CheckRefusedBy("an address in a dynamics block", 1, "an address where a real save holds nothing");

	// several kinds in one line, and a line too small for them
	Save_WeaponSlotIsValid(-1);
	Save_WeaponSlotIsValid(-1);
	Save_VisionModeIsValid(-1);

	char words[200] = { 0 };

	Save_DescribeRefusals(words, sizeof(words));
	Check(strcmp(words, "save: 3 values refused, by a weapon slot 2, a vision mode 1") == 0, "the line adds up, and says how many each check refused");

	char tooSmall[20];

	memset(tooSmall, 'x', sizeof(tooSmall));
	Save_DescribeRefusals(tooSmall, 12);
	Check(tooSmall[11] == 0 && tooSmall[12] == 'x', "a line that doesn't fit is cut short, and writes nothing past its room");
	Save_StartCountingRefusals();

	// more kinds than there are places: the count stays right, and nothing goes past the end
	static char names[20][8];

	for (int i = 0; i < 20; i++)
	{
		snprintf(names[i], sizeof(names[i]), "kind%d", i);
		Save_NoteRefused(names[i]);
	}

	Save_DescribeRefusals(words, sizeof(words));
	Check(strncmp(words, "save: 20 values refused, by kind0 1", 35) == 0 && strstr(words, ", others 4") != 0, "more kinds than places still adds up");
	Save_StartCountingRefusals();
}

// A target found by a name from the save is kept only with a place in the world
static void TestTargets()
{
	STRATEGYBLOCK withPlace, withoutPlace;
	DYNAMICSBLOCK dynamics;
	memset(&withPlace, 0, sizeof(withPlace));
	memset(&withoutPlace, 0, sizeof(withoutPlace));
	memset(&dynamics, 0, sizeof(dynamics));
	withPlace.DynPtr = &dynamics;

	Save_StartCountingRefusals();
	Check(Save_TargetWithAPlace(&withPlace) == &withPlace, "a target with a place in the world is kept");
	Check(Save_TargetWithAPlace(0) == 0, "no target stays no target");
	CheckNothingRefused("and neither counts as refused");
	Check(Save_TargetWithAPlace(&withoutPlace) == 0, "a target with no place in the world, such as a placed sound, isn't kept");
	CheckRefusedBy("a target with no place in the world", 1, "and it counts as refused");
	Save_StartCountingRefusals();
}

// THE LEVEL'S REACH (save_checks.h). Added 2026-11-30 by Melanikus (Drake) for the AvP port. The places, turns and speeds a saved dynamics
// block gives back are held as a level file's places are: a real save's come back exactly as saved, and one past the reach keeps the
// object's own value, counted as refused. Each line below says what came back, so a red run shows the value that got through.
static void CheckKept(int got, int own, const char *what)
{
	char words[240] = { 0 };

	snprintf(words, sizeof(words), "%s (it came back as %d; the object's own is %d)", what, got, own);
	Check(got == own, words);
}

// What an object holds before its save is put back, every part a number of its own
static void MakeOwn(DYNAMICSBLOCK &live)
{
	MakeLive(live);
	live.Position.vx = 11;
	live.Position.vy = 22;
	live.Position.vz = 33;
	live.PrevPosition = live.Position;

	for (int i = 0; i < 8; i++)
	{
		live.ObjectVertices[i] = live.Position;
	}

	live.ObjectVertices[7].vx = 44;
	live.Displacement.vz = 55;
	live.OrientMat.mat11 = live.OrientMat.mat22 = live.OrientMat.mat33 = ONE_FIXED;
	live.OrientMat.mat12 = 66;
	live.PrevOrientMat = live.OrientMat;
	live.GravityDirection.vy = ONE_FIXED;
	live.LinVelocity.vx = 77;
	live.LinImpulse.vy = 88;
	live.AngVelocity.EulerZ = 99;
	live.AngImpulse.EulerY = 111;
}

// A save the game could really have made: the farthest place in its own levels (1,855,168, a light in Breakout) and the edge of the reach,
// a box of a metre round it, an upright turn, and the game's fastest speed (a pulse grenade's 100,000 mm a second)
static void MakeRealSave(DYNAMICSBLOCK &saved)
{
	memset(&saved, 0, sizeof(saved));
	saved.Mass = 30;
	saved.DynamicsType = DYN_TYPE_NRBB_COLLISIONS;
	saved.ToppleForce = TOPPLE_FORCE_FULL;
	saved.Position.vx = 1855168;
	saved.Position.vy = -1855168;
	saved.Position.vz = 1 << 24;
	saved.PrevPosition = saved.Position;

	for (int i = 0; i < 8; i++)
	{
		saved.ObjectVertices[i] = saved.Position;
		saved.ObjectVertices[i].vx += (i & 1) ? 500 : -500;
	}

	saved.Displacement.vx = 2000;
	saved.OrientMat.mat11 = saved.OrientMat.mat22 = saved.OrientMat.mat33 = ONE_FIXED;
	saved.PrevOrientMat = saved.OrientMat;
	saved.GravityDirection.vy = ONE_FIXED;
	saved.LinVelocity.vx = 100000;
	saved.LinImpulse.vy = -100000;
	saved.AngVelocity.EulerY = 4096 * 4;
	saved.AngImpulse.EulerX = -4096;
}

static void TestPlacesTurnsSpeeds()
{
	DYNAMICSBLOCK live, saved;

	Save_StartCountingRefusals();

	// A real save: everything as saved, nothing refused
	MakeOwn(live);
	MakeRealSave(saved);
	Save_RestoreDynamics(&live, &saved, kSaveHoldsNeitherOff);
	Check(live.Position.vx == 1855168 && live.Position.vy == -1855168 && live.Position.vz == (1 << 24) && live.PrevPosition.vz == (1 << 24)
		&& live.ObjectVertices[1].vx == 1855668 && live.Displacement.vx == 2000 && live.OrientMat.mat22 == ONE_FIXED && live.OrientMat.mat12 == 0
		&& live.GravityDirection.vy == ONE_FIXED && live.LinVelocity.vx == 100000 && live.LinImpulse.vy == -100000 && live.AngVelocity.EulerY == 4096 * 4
		&& live.AngImpulse.EulerX == -4096,
		"a real save's places, turns and speeds come back as saved: the levels' farthest place, the reach's edge and the game's fastest speed");
	CheckNothingRefused("and none of them is refused");

	// The edges of each rule are real too
	MakeOwn(live);
	MakeRealSave(saved);
	saved.Position.vx = -(1 << 24);
	saved.PrevPosition = saved.Position;
	saved.ObjectVertices[0].vx = -(1 << 25);
	saved.Displacement.vy = 1 << 25;
	saved.OrientMat.mat13 = -2 * ONE_FIXED;
	saved.LinVelocity.vz = 1 << 24;
	saved.AngVelocity.EulerX = -(1 << 24);
	Save_RestoreDynamics(&live, &saved, kSaveHoldsNeitherOff);
	Check(live.Position.vx == -(1 << 24) && live.ObjectVertices[0].vx == -(1 << 25) && live.Displacement.vy == (1 << 25) && live.OrientMat.mat13 == -2 * ONE_FIXED
		&& live.LinVelocity.vz == (1 << 24) && live.AngVelocity.EulerX == -(1 << 24), "each rule's own edge comes back as saved");
	CheckNothingRefused("and nothing at an edge is refused");

	// A PLACE one past the level's reach, or as far as a number goes: the object keeps its own place, its last frame's and its box
	MakeOwn(live);
	MakeRealSave(saved);
	saved.Position.vx = (1 << 24) + 1;
	Save_RestoreDynamics(&live, &saved, kSaveHoldsNeitherOff);
	CheckKept(live.Position.vx, 11, "a place one past the level's reach keeps the object's own");
	CheckKept(live.PrevPosition.vx, 11, "and its last frame's place with it");
	CheckKept(live.ObjectVertices[7].vx, 44, "and its box's corners");
	Check(live.LinVelocity.vx == 100000, "while the rest of the save, good, still comes back");
	CheckRefusedBy("a place", 1, "and the place counts as refused");

	MakeOwn(live);
	MakeRealSave(saved);
	saved.Position.vy = INT_MIN;
	Save_RestoreDynamics(&live, &saved, kSaveHoldsNeitherOff);
	CheckKept(live.Position.vy, 22, "a place as far down as a number goes keeps the object's own");
	CheckRefusedBy("a place", 1, "counted");

	MakeOwn(live);
	MakeRealSave(saved);
	saved.PrevPosition.vz = INT_MAX;
	Save_RestoreDynamics(&live, &saved, kSaveHoldsNeitherOff);
	CheckKept(live.PrevPosition.vz, 33, "a last frame's place past the reach keeps the object's own");
	CheckKept(live.Position.vz, 33, "and its place goes with it, so the two still agree");
	CheckRefusedBy("a place", 1, "counted");

	// A DISTANCE (a corner of its box, its step this frame) past twice the reach keeps the object's own
	MakeOwn(live);
	MakeRealSave(saved);
	saved.ObjectVertices[3].vy = (1 << 25) + 1;
	Save_RestoreDynamics(&live, &saved, kSaveHoldsNeitherOff);
	CheckKept(live.ObjectVertices[7].vx, 44, "a box corner past twice the level's reach keeps the object's own corners");
	CheckKept(live.Position.vx, 11, "and its own place with them, so its corners still go round its place (Vasquez's NIT)");
	CheckKept(live.PrevPosition.vx, 11, "and its last frame's place too");
	CheckRefusedBy("a distance", 1, "counted");

	MakeOwn(live);
	MakeRealSave(saved);
	saved.Displacement.vx = -(1 << 25) - 1;
	Save_RestoreDynamics(&live, &saved, kSaveHoldsNeitherOff);
	CheckKept(live.Displacement.vz, 55, "a step past twice the reach keeps the object's own");
	CheckRefusedBy("a distance", 1, "counted");

	// A TURN with a part past twice ONE_FIXED (a real one's are within ONE_FIXED) keeps the object's own
	MakeOwn(live);
	MakeRealSave(saved);
	saved.OrientMat.mat22 = 2 * ONE_FIXED + 1;
	Save_RestoreDynamics(&live, &saved, kSaveHoldsNeitherOff);
	CheckKept(live.OrientMat.mat12, 66, "a turn with a part past twice ONE_FIXED keeps the object's own");
	CheckRefusedBy("a turn", 1, "counted");

	MakeOwn(live);
	MakeRealSave(saved);
	saved.PrevOrientMat.mat31 = INT_MIN;
	Save_RestoreDynamics(&live, &saved, kSaveHoldsNeitherOff);
	CheckKept(live.PrevOrientMat.mat12, 66, "the last frame's turn too");
	CheckRefusedBy("a turn", 1, "counted");

	MakeOwn(live);
	MakeRealSave(saved);
	saved.GravityDirection.vx = 2 * ONE_FIXED + 1;
	Save_RestoreDynamics(&live, &saved, kSaveHoldsNeitherOff);
	CheckKept(live.GravityDirection.vx, 0, "gravity's direction, which is a turn's row, keeps the object's own");
	CheckRefusedBy("a turn", 1, "counted");

	// A SPEED past the level's whole reach in a second keeps the object's own
	MakeOwn(live);
	MakeRealSave(saved);
	saved.LinVelocity.vx = (1 << 24) + 1;
	Save_RestoreDynamics(&live, &saved, kSaveHoldsNeitherOff);
	CheckKept(live.LinVelocity.vx, 77, "a speed past the level's reach in a second keeps the object's own");
	CheckRefusedBy("a speed", 1, "counted");

	MakeOwn(live);
	MakeRealSave(saved);
	saved.LinImpulse.vz = INT_MIN;
	Save_RestoreDynamics(&live, &saved, kSaveHoldsNeitherOff);
	CheckKept(live.LinImpulse.vy, 88, "a push as fast as a number goes keeps the object's own");
	CheckRefusedBy("a speed", 1, "counted");

	MakeOwn(live);
	MakeRealSave(saved);
	saved.AngVelocity.EulerY = (1 << 24) + 1;
	Save_RestoreDynamics(&live, &saved, kSaveHoldsNeitherOff);
	CheckKept(live.AngVelocity.EulerZ, 99, "a turning speed past the reach keeps the object's own");
	CheckRefusedBy("a speed", 1, "counted");

	MakeOwn(live);
	MakeRealSave(saved);
	saved.AngImpulse.EulerZ = INT_MAX;
	Save_RestoreDynamics(&live, &saved, kSaveHoldsNeitherOff);
	CheckKept(live.AngImpulse.EulerY, 111, "a turning push as fast as a number goes keeps the object's own");
	CheckRefusedBy("a speed", 1, "counted");
}

// THE LEVEL'S REACH, each check and hold alone (save_checks.h). Added 2026-11-30 by Melanikus (Drake) for the AvP port.
static void TestTheHolds()
{
	Save_StartCountingRefusals();

	VECTORCH const edge = { 1 << 24, -(1 << 24), 0 }, past = { 0, (1 << 24) + 1, 0 }, endless = { INT_MIN, INT_MAX, INT_MIN };
	VECTORCH const twice = { 1 << 25, 0, -(1 << 25) }, pastTwice = { 0, 0, (1 << 25) + 1 };

	Check(Save_PlaceIsInTheLevel(&edge) && !Save_PlaceIsInTheLevel(&past) && !Save_PlaceIsInTheLevel(&endless), "a place: the reach's edge is in, one past it and a number's ends aren't");
	Check(Save_DistanceIsInTheLevel(&twice) && Save_DistanceIsInTheLevel(&past) && !Save_DistanceIsInTheLevel(&pastTwice) && !Save_DistanceIsInTheLevel(&endless),
		"a distance: twice the reach is in, one past it isn't");
	Check(Save_SpeedIsReal(&edge) && !Save_SpeedIsReal(&past) && !Save_SpeedIsReal(&endless), "a speed: the reach in a second is real, one past it isn't");

	MATRIXCH upright = { ONE_FIXED, 0, 0, 0, ONE_FIXED, 0, 0, 0, ONE_FIXED }, bent = upright;

	bent.mat32 = 2 * ONE_FIXED + 1;
	Check(Save_TurnIsReal(&upright) && !Save_TurnIsReal(&bent), "a turn: an upright one is real, one with a part past twice ONE_FIXED isn't");

	QUAT const still = { ONE_FIXED, 0, 0, 0 }, wild = { 0, 0, 0, INT_MIN };

	Check(Save_QuatIsReal(&still) && !Save_QuatIsReal(&wild), "a quaternion: a real one is, one with its last part as far as a number goes isn't");

	EULER const jolt = { -141, -141, 300 }, spun = { 0, 4097, 0 }, quick = { 0, 0, 1 << 24 }, quicker = { 0, 0, (1 << 24) + 1 };

	Check(Save_AnglesAreReal(&jolt) && !Save_AnglesAreReal(&spun), "angles: the minigun's own jolts are real, past a whole turn isn't");
	Check(Save_AngleSpeedIsReal(&quick) && !Save_AngleSpeedIsReal(&quicker), "a turning speed: the reach in a second is real, one past it isn't");
	CheckNothingRefused("the checks alone count nothing");

	// The holds: the saved value when it is real, else the live one kept and counted
	VECTORCH live = { 1, 2, 3 };

	Save_HoldPlace(&live, &edge);
	Check(live.vx == (1 << 24), "a real saved place is taken");
	CheckNothingRefused("and not counted");
	Save_HoldPlace(&live, &endless);
	Check(live.vx == (1 << 24) && live.vy == -(1 << 24), "a saved place past the reach leaves the live one as it was");
	CheckRefusedBy("a place", 1, "and is counted");
	Save_HoldDistance(&live, &pastTwice);
	CheckRefusedBy("a distance", 1, "a distance past twice the reach is counted");
	Save_HoldSpeed(&live, &past);
	CheckRefusedBy("a speed", 1, "a speed past the reach is counted");

	MATRIXCH turn = upright;

	Save_HoldTurn(&turn, &bent);
	Check(turn.mat32 == 0, "a turn that isn't one leaves the live one");
	CheckRefusedBy("a turn", 1, "counted");

	QUAT quat = still;

	Save_HoldQuat(&quat, &wild);
	Check(quat.quatw == ONE_FIXED && quat.quatz == 0, "a quaternion that isn't one leaves the live one");
	CheckRefusedBy("a turn", 1, "counted");

	EULER angles = { 0, 0, 0 };

	Save_HoldAngles(&angles, &jolt);
	Check(angles.EulerX == -141 && angles.EulerZ == 300, "the minigun's own jolts come back exactly, never put into 0 to 4095");
	Save_HoldAngles(&angles, &spun);
	Check(angles.EulerY == -141, "angles past a whole turn leave the live ones");
	CheckRefusedBy("a turn", 1, "counted");

	// An object made from a saved dynamics block: made only when its place and turn are real
	DYNAMICSBLOCK saved;

	MakeRealSave(saved);
	Check(Save_DynamicsHasARealPlace(&saved), "a real save's thrown weapon is made");
	CheckNothingRefused("and nothing is counted");
	saved.Position.vx = (1 << 24) + 1;
	Check(!Save_DynamicsHasARealPlace(&saved), "one saved past the level's reach isn't made");
	CheckRefusedBy("a place", 1, "counted");
	MakeRealSave(saved);
	saved.OrientMat.mat11 = INT_MAX;
	Check(!Save_DynamicsHasARealPlace(&saved), "nor one facing a turn that isn't one");
	CheckRefusedBy("a turn", 1, "counted");

	// THE LIFT: a car on its own track (its home's x and z, between its two ends), and nothing else; the sums never leave a number's range
	VECTORCH const home = { 1000, -5000, 2000 };
	VECTORCH car = home;

	Check(Save_LiftCarIsOnItsTrack(&car, &home, -5000, 14502), "a car at its home end is on its track");
	car.vy = 14502;
	Check(Save_LiftCarIsOnItsTrack(&car, &home, -5000, 14502), "and at its other end");
	car.vy = 14503;
	Check(!Save_LiftCarIsOnItsTrack(&car, &home, -5000, 14502), "but not a millimetre past it");
	car.vy = -5001;
	Check(!Save_LiftCarIsOnItsTrack(&car, &home, -5000, 14502), "nor a millimetre above its top");
	car = home;
	car.vx = 1001;
	Check(!Save_LiftCarIsOnItsTrack(&car, &home, -5000, 14502), "nor a millimetre to the side");
	car = home;
	car.vy = INT_MIN;
	Check(!Save_LiftCarIsOnItsTrack(&car, &home, -5000, 14502), "nor a height as far up as a number goes");
	car.vy = INT_MAX;
	Check(!Save_LiftCarIsOnItsTrack(&car, &home, -5000, 14502), "nor as far down");

	// Its step: up or down only, and none unless the car is moving
	VECTORCH step = { 0, 0, 0 };

	Check(Save_LiftStepIsOnItsTrack(&step, false) && Save_LiftStepIsOnItsTrack(&step, true), "no step is right for a car at rest or moving");
	step.vy = -83;
	Check(Save_LiftStepIsOnItsTrack(&step, true), "a moving car's step up its track is right");
	Check(!Save_LiftStepIsOnItsTrack(&step, false), "but not for a car at rest, which the game never moves again by itself");
	step.vy = 0;
	step.vx = 1;
	Check(!Save_LiftStepIsOnItsTrack(&step, true), "nor a step of a millimetre to the side, even moving");
	step.vx = 0;
	step.vz = INT_MIN;
	Check(!Save_LiftStepIsOnItsTrack(&step, true), "nor one as far as a number goes");

	// Where a moving car's step takes it: on its track, as the car's own code holds it to its end
	VECTORCH const atHome = home;
	VECTORCH down = { 0, 83, 0 }, pastTheEnd = { 0, 19503, 0 }, toTheEnd = { 0, 19502, 0 }, upPast = { 0, -1, 0 }, huge = { 0, INT_MAX, 0 };

	Check(Save_LiftStepEndsOnItsTrack(&atHome, &down, &home, -5000, 14502), "a step down from its top end stays on its track");
	Check(Save_LiftStepEndsOnItsTrack(&atHome, &toTheEnd, &home, -5000, 14502), "and one that ends exactly at its bottom end");
	Check(!Save_LiftStepEndsOnItsTrack(&atHome, &pastTheEnd, &home, -5000, 14502), "but not one a millimetre past it");
	Check(!Save_LiftStepEndsOnItsTrack(&atHome, &upPast, &home, -5000, 14502), "nor a millimetre up past its top end");
	Check(!Save_LiftStepEndsOnItsTrack(&atHome, &huge, &home, -5000, 14502), "nor a step as far as a number goes, with no sum past what a number holds");
	CheckNothingRefused("the lift's check alone counts nothing: its loader counts");
}

// Reads a file of the game as text. /FC in this test's settings makes __FILE__ the whole path of this file, so the repository's top is found from it.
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

static int CountOf(std::string const &text, char const *words)
{
	int count = 0;

	for (std::string::size_type at = text.find(words); at != std::string::npos; at = text.find(words, at + 1))
	{
		count++;
	}

	return count;
}

// The loaders bring most of the game with them, so these read them as text. That shows each one asks. What happens in a real load needs a real save, and Hudson's saveat= and loadat= are for that.
static void TestTheLoadersAsk()
{
	std::string const avp = "";
	char const *const usingDynamics[] = { "avpx/game/creatures/bh_agun", "avpx/game/creatures/bh_alien", "avpx/game/creatures/bh_corpse", "avpx/game/level-objects/bh_debris", "avpx/game/creatures/bh_facehugger", "avpx/game/creatures/bh_marine", "avpx/game/level-objects/bh_platform_lift", "avpx/game/creatures/bh_predator", "avpx/game/creatures/bh_queen", "avpx/game/weapons/bh_weapon", "avpx/game/creatures/bh_xeno", "avpx/game/player/bonusabilities", "avpx/game/player/player", "avpx/game/level-objects/pvisible", "avpx/game/weapons/weapon_m79" };

	for (char const *const name : usingDynamics)
	{
		std::string const text = ReadSourceFile((avp + name + ".cpp").c_str());

		Check(Has(text, "Save_RestoreDynamics("), (std::string("a saved dynamics block goes through the check in ") + name).c_str());
		Check(!Has(text, "*sbPtr->DynPtr = block->dynamics"), (std::string("and nothing copies one straight over in ") + name).c_str());
	}

	Check(CountOf(ReadSourceFile("avpx/game/weapons/bh_weapon.cpp"), "Save_RestoreDynamics(") == 13, "every thrown weapon's loader asks");
	Check(CountOf(ReadSourceFile("avpx/game/level-objects/bh_debris.cpp"), "Save_RestoreDynamics(") == 2, "and both of debris'");

	// THE TABLE OF KINDS IS HELD TO ITSELF IN EVERY BUILD (save_layout_map.cpp): both ways of converting a body ask the walk of the whole table first, and a failed walk
	// refuses the save or the load, so a map mistake the compiler cannot see (a nested region with no inner kind) is refused in the game, not only in CI
	{
		std::string const map = ReadSourceFile("avpx/game/levels/save_layout_map.cpp");
		size_t const toFile = map.find("bool SaveLayout_NativeToFile("), toNative = map.find("bool SaveLayout_FileToNative(");
		bool const toFileAsks = toFile != std::string::npos && map.find("if (!TheKindsAreSound(why))", toFile) != std::string::npos && map.find("if (!TheKindsAreSound(why))", toFile) < map.find("SaveLayout_ConvertBody(", toFile);
		bool const toNativeAsks = toNative != std::string::npos && map.find("if (!TheKindsAreSound(why))", toNative) != std::string::npos && map.find("if (!TheKindsAreSound(why))", toNative) < map.find("SaveLayout_ConvertBody(", toNative);

		Check(toFileAsks && toNativeAsks, "SOURCE: a save and a load each ask the walk of the table of kinds before they convert a block");
		Check(!Has(map, "AVP_DEBUG_VERSION") && Has(map, "SaveLayout_TableIsSound(&tableCheck, &SaveLayout_KindsAreConsistent, why, &firstRefusal)"), "SOURCE: and the walk is in every build, not a debug build's alone");
	}

	// THE BODY THE LOADERS READ (savegame.cpp): the layout pass makes a new buffer, and it has to have the zeros after it that the decoder's own output has (huffman.hpp, HUFFMAN_SPARE_BYTES)
	// that the loaders rely on: it is made with SaveLayout_CopyWithSpare, whose test is in save_layout_map_test
	{
		std::string const saves = ReadSourceFile("avpx/game/levels/savegame.cpp");
		Check(Has(saves, "AllocateMem(nativeBody.size() + HUFFMAN_SPARE_BYTES)"), "the body made for this build has room for the zeros after it");
		Check(Has(saves, "SaveLayout_CopyWithSpare(nativeBody.data(), nativeBody.size(), reinterpret_cast<uint8_t*>(nativeBuffer), HUFFMAN_SPARE_BYTES)"), "and they are written, by the helper that has a test");
	}

	// A SAVE FROM WHEN THERE WERE 11 WEAPON SLOTS (player.cpp, weapon_slots.h): the loader makes the shorter block into today's shape, and then the three slot numbers must be read
	// from THE UPGRADED BLOCK, where the upgrade put them, not from the shorter one at today's places (3 slots' worth too far in: other bytes, and other bytes on a 64-bit build)
	{
		std::string const player = ReadSourceFile("avpx/game/player/player.cpp");
		Check(Has(player, "Slots_FromOlderSave(upgraded.SelectedWeaponSlot)"), "an older save's selected slot number is read from the upgraded block");
		Check(Has(player, "Slots_FromOlderSave(upgraded.SwapToWeaponSlot)"), "and its swap-to slot number");
		Check(Has(player, "Slots_FromOlderSave(upgraded.PreviouslySelectedWeaponSlot)"), "and its previous slot number");
		Check(!Has(player, "Slots_FromOlderSave(block->"), "and none of them is read from the shorter block");
	}

	// THE WALLS AND GRAVITY A SAVE CAN HOLD (save_checks.h; added 2026-11-11 by Melanikus (Third) for the AvP port, #109, SAVE-HOSTILE-1):
	// each loader says what its kind's own code turns off. Only the queen can be saved with the level's walls off.
	struct Holds { const char *name; const char *says; int count; };
	Holds const holds[] = {
		{ "avpx/game/creatures/bh_agun", ", &block->dynamics, kSaveHoldsNeitherOff);", 1 }, { "avpx/game/creatures/bh_alien", ", &block->dynamics, kSaveHoldsNeitherOff);", 1 },
		{ "avpx/game/creatures/bh_corpse", ", &block->dynamics, kSaveHoldsNeitherOff);", 1 }, { "avpx/game/level-objects/bh_debris", ", &block->dynamics, kSaveHoldsNeitherOff);", 2 },
		{ "avpx/game/creatures/bh_facehugger", ", &block->dynamics, kSaveHoldsGravityOff);", 1 }, { "avpx/game/creatures/bh_marine", ", &block->dynamics, kSaveHoldsGravityOff);", 1 },
		{ "avpx/game/level-objects/bh_platform_lift", ", &block->dynamics, kSaveHoldsNeitherOff);", 1 }, { "avpx/game/creatures/bh_predator", ", &block->dynamics, kSaveHoldsNeitherOff);", 1 },
		{ "avpx/game/creatures/bh_queen", ", &block->dynamics, kSaveHoldsWallsAndGravityOff);", 1 }, { "avpx/game/weapons/bh_weapon", ", &block->dynamics, kSaveHoldsGravityOff);", 13 },
		{ "avpx/game/creatures/bh_xeno", ", &block->dynamics, kSaveHoldsNeitherOff);", 1 }, { "avpx/game/player/bonusabilities", ", &block->dynamics, kSaveHoldsNeitherOff);", 1 },
		{ "avpx/game/player/player", ", &block->dynamics, kSaveHoldsGravityOff);", 1 }, { "avpx/game/level-objects/pvisible", ", &block->dynamics, kSaveHoldsGravityOff);", 1 },
		{ "avpx/game/weapons/weapon_m79", ", &block->dynamics, kSaveHoldsNeitherOff);", 1 } };
	int loaders = 0;

	for (Holds const &h : holds)
	{
		std::string const text = ReadSourceFile((avp + h.name + ".cpp").c_str());
		Check(CountOf(text, h.says) == h.count && CountOf(text, "Save_RestoreDynamics(") == h.count,
			(std::string("each of ") + h.name + "'s loaders says what of its walls and gravity its save can hold off").c_str());
		loaders += CountOf(text, "Save_RestoreDynamics(");
	}

	// Secondary's read of 662c1e04, S1 (added 2026-11-11 by Melanikus (Third) for the AvP port, SAVE-HOSTILE-1): all 28 loaders of a saved
	// dynamics block ask, the M79 grenade's too, and no file of the game's own code copies a saved one straight over. Every file is read,
	// so a loader added later that copies one is found too.
	Check(loaders == 28, ("all 28 loaders of a saved dynamics block put it back through the check (" + std::to_string(loaders) + ")").c_str());
	std::string const here = __FILE__;
	std::string::size_type const testsAt = here.rfind("tests");
	size_t filesRead = 0;
	std::string plainCopies;

	for (char const *const top : { "avpx", "projects" })
	{
		std::filesystem::path const folder = std::filesystem::path(here.substr(0, testsAt)) / top;
		std::error_code missing;

		for (std::filesystem::recursive_directory_iterator walk(folder, missing), end; !missing && walk != end; walk.increment(missing))
		{
			std::string const ext = walk->path().extension().string();

			if (!walk->is_regular_file() || (ext != ".cpp" && ext != ".c" && ext != ".h"))
			{
				continue;
			}

			std::ifstream file(walk->path(), std::ios::binary);
			std::stringstream all;
			all << file.rdbuf();
			std::string const text = all.str();
			filesRead++;

			if (Has(text, "= block->dynamics;") || Has(text, "=block->dynamics;"))
			{
				plainCopies += " " + walk->path().filename().string();
			}
		}
	}

	Check(filesRead > 300 && plainCopies.empty(), ("no file of the game's own code copies a saved dynamics block straight over (" +
		std::to_string(filesRead) + " files read" + (plainCopies.empty() ? std::string() : ";" + plainCopies) + ")").c_str());

	Check(CountOf(ReadSourceFile("avpx/game/levels/save_checks.h"), "kSaveHoldsWallsAndGravityOff") == 2 && CountOf(ReadSourceFile("avpx/game/creatures/bh_queen.cpp"), "kSaveHoldsWallsAndGravityOff") == 1,
		"only the queen's loader keeps a save's walls off");

	std::string const menus = ReadSourceFile("avpx/game/menus/menus.cpp");
	Check(Has(menus, "if (!Save_SlotNumbersAreValid(block.Species, block.Episode, block.Difficulty))"), "a save slot's numbers are asked about when the menu lists it");

	std::string const player = ReadSourceFile("avpx/game/player/player.cpp");
	Check(Has(player, "if(!Save_WeaponSlotIsValid(slot))"), "the player's weapon slot is asked about");
	Check(Has(player, "if(Save_WeaponStateIsValid(block->WeaponSlot[i].CurrentState))"), "and each weapon's state");
	Check(Has(player, "if(!Save_SwapFitsWeaponState(selectedWeapon->CurrentState,playerStatusPtr->SwapToWeaponSlot))"), "and whether it can go with the slot to swap to");
	Check(Has(player, "if(Save_VisionModeIsValid(block->CurrentVisionMode))"), "and the vision mode");
	Check(Has(player, "if(Save_AmmoIsValid(block->GrenadeLauncherData.SelectedAmmo))"), "and the grenade");

	Check(Has(ReadSourceFile("avpx/game/creatures/bh_ais.cpp"), "*path = PathArray ? Save_PlaceInListOrNone(*path, PathArraySize) : -1;"), "a saved path has to be a real path");
	Check(Has(ReadSourceFile("avpx/game/creatures/bh_ais.cpp"), "*stepnumber = (*path >= 0) ? Save_PlaceInListOrNone(*stepnumber, PathArray[*path].path_length) : -1;"), "and a real step on it");

	// What keeps bh_ais.cpp's asserts on a path and a step out of reach of a save, or of a level (tests/assert_limits_allowed.txt)
	std::string const marine = ReadSourceFile("avpx/game/creatures/bh_marine.cpp");
	std::string const predator = ReadSourceFile("avpx/game/creatures/bh_predator.cpp");
	Check(Has(marine, "\tNPC_CheckSavedPath(&marineStatusPointer->path, &marineStatusPointer->stepnumber);") && Has(predator, "\tNPC_CheckSavedPath(&predatorStatusPointer->path, &predatorStatusPointer->stepnumber);"), "a marine's and a predator's saved path and step both go through that check");
	Check(CountOf(marine, "if ((marineStatusPointer->stepnumber<0)||(marineStatusPointer->path<0)) {") == 2 && CountOf(predator, "if ((predatorStatusPointer->stepnumber<0)||(predatorStatusPointer->path<0)) {") == 2, "and each of the four places that walks a path goes off wandering first when there's no path or step");
	Check(Has(ReadSourceFile("avpx/game/levels/projload.cpp"), "if(path_index<0 || path_index>=PathArraySize)\n\t{\n\t\treturn -1; //path doesn't exist"), "a level's path that isn't there gets no step");
	Check(Has(marine, "if(!PathCanBeFollowed(new_path)) return;"), "and a switch's path is asked about before a marine follows it");
	Check(Has(ReadSourceFile("avpx/game/creatures/bh_corpse.cpp"), "Save_PlaceInListOrNone(block->hltable_index, numberOfTables)"), "a corpse's table has to be real");
	Check(Has(ReadSourceFile("avpx/game/effects/decal.cpp"), "if(Save_PlaceInListOrNone(saved_decal->ModuleIndex, ModuleArraySize) < 0)"), "a decal's module has to be real");
	Check(Has(ReadSourceFile("avpx/game/creatures/bh_queen.cpp"), "Save_PlaceInListOrNone(block->CurrentQueenObject, NumQueenObjects)"), "and what the Queen holds");
	Check(Has(ReadSourceFile("avpx/game/level-objects/bh_generator.cpp"), "if(Save_NumberIsInRange(block->GenerationRate, 1, (60 * ONE_FIXED * 100) / 4))"), "a generator's rate has to be one it could reach");
	Check(Has(ReadSourceFile("avpx/game/level-objects/bh_generator.cpp"), "if(Save_NumberIsInRange(block->generatorNPCsPerMinute, GENSPERMINUTE_MIN, GENSPERMINUTE_MAX))"), "and its NPCs a minute");
	Check(Has(ReadSourceFile("avpx/game/creatures/bh_predator.cpp"), "if(Save_NumberIsInRange(block->personalNumber, 0, PRED_MAXIDENTITY))"), "a predator's number has to pick one of its settings");

	// Added 2026-11-14 by Melanikus for the AvP port: a saved fan's speed, and a saved track's timer and speed, have to be ones the game could reach
	Check(Has(ReadSourceFile("avpx/game/level-objects/bh_fan.cpp"), "if(Save_NumberIsInRange(block->speed_mult, 0, ONE_FIXED))"), "a fan's speed has to be from nothing to full");
	{
		std::string const fan = ReadSourceFile("avpx/game/level-objects/bh_fan.cpp");
		std::string::size_type const loader = fan.find("void LoadStrategy_Fan(");
		std::string::size_type const worked = fan.find("\tf_bhv->wind_speed=MUL_FIXED(f_bhv->speed_mult,f_bhv->fan_wind_strength);\n\n\t//load the track position");

		Check(loader != std::string::npos && worked != std::string::npos && worked > loader && !Has(fan, "COPYELEMENT_LOAD(wind_speed)"),
			"and its wind is worked out from that speed, never taken from the save");
	}
	{
		std::string const track = ReadSourceFile("avpx/game/level-objects/track.cpp");
		std::string::size_type const section = track.find("tc->current_section = Save_PlaceInListOrNone(block->current_section, tc->num_sections);");
		std::string::size_type const timer = track.find("if (Save_NumberIsInRange(block->timer, 0, longest_timer))");

		Check(Has(track, "int const longest_timer = (section_time > latest_start) ? section_time : latest_start;") && timer != std::string::npos,
			"a track's timer has to be inside its section, or its start");
		Check(section != std::string::npos && section < timer, "and its section is settled before the timer is measured against it");
		Check(Has(track, "if (Save_NumberIsInRange(block->speed_mult, 0, ONE_FIXED))"), "and its speed has to be from nothing to full");
	}
	Check(Has(ReadSourceFile("avpx/game/level-objects/bh_binary_switch.cpp"), "if(bs_bhv->bs_tac && Save_TextureSequenceIsValid(bs_bhv->bs_tac->tac_txarray, block->txanim_sequence))"), "a switch's sequence has to be its own");
	Check(Has(ReadSourceFile("avpx/game/level-objects/bh_link_switch.cpp"), "if(ls_bhv->ls_tac && Save_TextureSequenceIsValid(ls_bhv->ls_tac->tac_txarray, block->txanim_sequence))"), "and a linked switch's");
	Check(Has(ReadSourceFile("avpx/game/level-objects/bh_light.cpp"), "if (Save_TextureSequenceIsValid(tac->tac_txarray, sequence))"), "and a light's");
	Check(Has(ReadSourceFile("avpx/game/weapons/bh_weapon.cpp"), "behav->Target = Save_TargetWithAPlace(behav->Target);"),
		"a saved disc's target has to have a place in the world to home on");
	Check(Has(ReadSourceFile("avpx/game/creatures/bh_alien.cpp"), "alienStatusPointer->Target = Save_TargetWithAPlace(FindSBWithName(alienStatusPointer->Target_SBname));"),
		"and an alien's");
	Check(Has(ReadSourceFile("avpx/game/creatures/bh_marine.cpp"), "marineStatusPointer->Target = Save_TargetWithAPlace(FindSBWithName(marineStatusPointer->Target_SBname));"),
		"and a marine's");
	Check(Has(ReadSourceFile("avpx/game/creatures/bh_predator.cpp"), "predatorStatusPointer->Target = Save_TargetWithAPlace(FindSBWithName(predatorStatusPointer->Target_SBname));"),
		"and a predator's");
	Check(Has(ReadSourceFile("avpx/game/creatures/bh_xeno.cpp"), "xenoStatusPointer->Target = Save_TargetWithAPlace(FindSBWithName(xenoStatusPointer->Target_SBname));"),
		"and a xenoborg's");
	Check(Has(ReadSourceFile("avpx/game/level-objects/bh_lift_door.cpp"), "Save_MorphFrameOrOwn(block->ObMorphCurrFrame,"), "a lift door's frame has to be real");
	Check(Has(ReadSourceFile("avpx/game/level-objects/bh_switch_door.cpp"), "Save_MorphFrameOrOwn(block->ObMorphCurrFrame,"), "and a switch door's");
	Check(Has(ReadSourceFile("avpx/game/level-objects/bh_types.cpp"), "Save_MorphFrameOrOwn(block->ObMorphCurrFrame,"), "and a proximity door's");
	{
		// A saved sound's name is taken once, with its length, in both places a sound is loaded (Load_SoundState and Load_SoundState_NoRef): the block's format
		// check and the take are one call (Save_TakeNameFillingBlock), the old check is gone with nothing on top of it, and the name is compared by its length
		// (SaveName_Is), never read by strcmp (added 2026-12-22 for the AvP port)
		std::string const sound = ReadSourceFile("avpx/engine/sound/psnd.cpp");
		Check(CountOf(sound, "if(!Save_TakeNameFillingBlock(block->header.size, sizeof(*block), &block->fileNameLength, (const char*)(block+1), &name)) return;") == 2, "a saved sound's name is taken with its length, ending inside its block, in both places a sound is loaded");
		Check(!Has(sound, "Save_NameFillsBlock("), "and the format check is not made a second time on top of the take");
		Check(Has(sound, "GetSoundIndexFromNameAndIndex(const SaveName &name, SOUNDINDEX index)") && CountOf(sound, "if (SaveName_Is(name, GameSounds[") == 2, "the sound is looked up by the name's length, in both of the lookup's places");
		Check(!Has(sound, "strcmp(GameSounds[") && !Has(sound, "(const char*)(block+1);"), "and no strcmp is made on a name out of a save, nor is one held as a bare pointer");
	}

	std::string const savegame = ReadSourceFile("avpx/game/levels/savegame.cpp");
	Check(Has(savegame, "Save_StartCountingRefusals();"), "each load starts counting afresh");
	Check(Has(savegame, "Save_DescribeRefusals(refusals, sizeof(refusals));"), "and says what it refused");
	Check(Has(savegame, "if(sbPtr && sbPtr != Player->ObStrategyBlock)"), "a save can't take the player's block away");
}

// WHAT A REAL SAVE HOLDS IS NO REFUSAL (save_checks.h Save_NoteLeftAsItWas): a sound handle with no sound playing (saved as a bare header) and an alien or a
// facehugger whose curve length is 0 (as each starts, or a curve made at no distance) are left as they were and counted under their own words, so a save the
// game made reads "no values refused"; one hostile value (a curve of negative length, which no save of the game holds) shows as one refused
static void TestLeftAsTheyWere()
{
	char words[300] = { 0 };

	Save_StartCountingRefusals();
	Check(Save_SoundBlockHoldsNoSound(8, 8) && !Save_SoundBlockHoldsNoSound(74, 8), "a sound's block of the header's size holds no sound; one with a name after the header does");
	Check(Save_CurveIsMadeAgain(0) && !Save_CurveIsMadeAgain(4000), "a curve of length 0 is made again; one with a length is kept");
	Save_DescribeRefusals(words, sizeof(words));
	Check(strcmp(words, "save: no values refused; 2 left as they were, by a sound not playing 1, a curve of length 0, made again 1") == 0,
		"the normal states of a real save: no values refused, and the two left as they were, each by its own words");
	Save_StartCountingRefusals();

	Check(Save_CurveIsMadeAgain(-3), "a curve of negative length is made again too");
	Save_DescribeRefusals(words, sizeof(words));
	Check(strcmp(words, "save: 1 values refused, by a curve with no length 1") == 0, "one hostile value, a curve of negative length: one value refused, nothing left as it was");
	Save_StartCountingRefusals();

	// CUT SHORT INSIDE WHAT WAS LEFT: one value refused and one state left, the line written into rooms that end inside its "; 1 left as they were" (60) and
	// inside the states' list after it (85): each is cut there, ends in its zero, and writes nothing past its room
	char const *const whole = "save: 1 values refused, by a curve with no length 1; 1 left as they were, by a sound not playing 1";
	char cut[120];

	Save_CurveIsMadeAgain(-3);
	Save_SoundBlockHoldsNoSound(8, 8);
	Save_DescribeRefusals(words, sizeof(words));
	Check(strcmp(words, whole) == 0, "one value refused and one state left, the whole line where it fits");
	memset(cut, 'x', sizeof(cut));
	Save_DescribeRefusals(cut, 60);
	Check(cut[59] == 0 && cut[60] == 'x' && strncmp(cut, whole, 59) == 0, "a room that ends inside its 'left as they were': cut there, and nothing written past the room");
	memset(cut, 'x', sizeof(cut));
	Save_DescribeRefusals(cut, 85);
	Check(cut[84] == 0 && cut[85] == 'x' && strncmp(cut, whole, 84) == 0, "a room that ends inside the states' list: cut there, and nothing written past the room");
	Save_StartCountingRefusals();

	// SOURCE: the loaders ask these, the sound's before it takes a name, and the creatures no longer count a curve of 0 as refused
	std::string const sound = ReadSourceFile("avpx/engine/sound/psnd.cpp"), alien = ReadSourceFile("avpx/game/creatures/bh_alien.cpp"), hugger = ReadSourceFile("avpx/game/creatures/bh_facehugger.cpp");
	size_t const load = sound.find("void Load_SoundState(int* soundHandle)");
	size_t const bare = sound.find("Save_SoundBlockHoldsNoSound(block->header.size", load), name = sound.find("Save_TakeNameFillingBlock(", load);

	Check(load != std::string::npos && bare != std::string::npos && bare < name, "SOURCE: Load_SoundState leaves a bare header as no sound before it takes a name");
	Check(Has(alien, "Save_CurveIsMadeAgain(alienStatusPointer->CurveLength)") && Has(hugger, "Save_CurveIsMadeAgain(huggerStatusPointer->CurveLength)")
		&& !Has(alien, "Save_NoteRefused(\"a curve with no length\")") && !Has(hugger, "Save_NoteRefused(\"a curve with no length\")"),
		"SOURCE: the alien's and the facehugger's loaders ask Save_CurveIsMadeAgain, and count a curve themselves no more");
}

// Added 2026-11-09 by Melanikus for the AvP port (#86): a load from an empty slot ends its request, so it doesn't wait (reading the save
// folder every frame) for the next save made there and load that unasked, as the 1999 code did. LoadSavedGame needs the whole game, so
// it's read as text.
static void TestAnEmptySlot()
{
	std::string const saves = ReadSourceFile("avpx/game/levels/savegame.cpp");
	size_t const start = saves.find("void LoadSavedGame()\n{");
	size_t const end = start == std::string::npos ? std::string::npos : saves.find("\n}\n", start);
	std::string const loading = end == std::string::npos ? std::string() : saves.substr(start, end - start);
	size_t const scan = loading.find("\tScanSaveSlots();\n");
	size_t const empty = loading.find("\tif(!save_slot->SlotUsed)\n\t{\n\t\tLogString(\"save: there's no save in that slot, so nothing is loaded\");\n"
		"\t\tLoadGameRequest = SAVELOAD_REQUEST_NONE;\n\t\treturn;\n\t}\n");
	Check(scan != std::string::npos && empty != std::string::npos && scan < empty,
		"a load from an empty slot ends its request, and says so, so it can't load the next save made there");
	Check(!loading.empty() && !Has(loading, "if(!save_slot->SlotUsed) return;"), "and nothing leaves an empty slot keeping the request, as 1999's line did");
}

// The text of one function of a file: from its first line to the brace that closes it. "" if it isn't there.
static std::string FunctionText(std::string const &text, char const *firstLine)
{
	std::string::size_type const start = text.find(firstLine);
	std::string::size_type const open = start == std::string::npos ? std::string::npos : text.find('{', start);

	if (open == std::string::npos)
	{
		return "";
	}

	int depth = 0;

	for (std::string::size_type at = open; at < text.size(); at++)
	{
		depth += text[at] == '{' ? 1 : (text[at] == '}' ? -1 : 0);

		if (depth == 0)
		{
			return text.substr(start, at + 1 - start);
		}
	}

	return "";
}

// THE LEVEL'S REACH, IN EVERY LOADER (save_checks.h). Added 2026-11-30 by Melanikus (Drake) for the AvP port. Every place, distance, turn,
// speed and set of angles a loader takes from a save goes through its hold, and nothing copies one over plainly. The list is every one the
// game's loaders take, found by reading each save block that holds one.
static void TestTheLoadersHoldPlaces()
{
	struct Held { const char *file; const char *hold; const char *field; };
	Held const held[] = {
		{ "avpx/game/creatures/bh_agun", "HOLDPLACE_LOAD", "targetTrackPos" },
		{ "avpx/game/creatures/bh_marine", "HOLDPLACE_LOAD", "my_spot" }, { "avpx/game/creatures/bh_marine", "HOLDPLACE_LOAD", "my_facing_point" }, { "avpx/game/creatures/bh_marine", "HOLDPLACE_LOAD", "suspect_point" },
		{ "avpx/game/creatures/bh_marine", "HOLDPLACE_LOAD", "weaponTarget" }, { "avpx/game/creatures/bh_marine", "HOLDPLACE_LOAD", "squad_suspect_point" },
		{ "avpx/game/level-objects/bh_particle_generator", "HOLDPLACE_LOAD", "position" }, { "avpx/game/level-objects/bh_particle_generator", "HOLDTURN_LOAD", "orientation" },
		{ "avpx/game/level-objects/bh_particle_generator", "HOLDDISTANCE_LOAD", "relative_position" }, { "avpx/game/level-objects/bh_particle_generator", "HOLDTURN_LOAD", "relative_orientation" },
		{ "avpx/game/creatures/bh_predator", "HOLDPLACE_LOAD", "weaponTarget" },
		{ "avpx/game/creatures/bh_queen", "HOLDPLACE_LOAD", "fixed_foot_oldpos" }, { "avpx/game/creatures/bh_queen", "HOLDPLACE_LOAD", "TargetPos" }, { "avpx/game/creatures/bh_queen", "HOLDSPEED_LOAD", "LastVelocity" },
		{ "avpx/game/creatures/bh_queen", "HOLDDISTANCE_LOAD", "TargetDirection" }, { "avpx/game/creatures/bh_queen", "HOLDDISTANCE_LOAD", "VectToTarget" }, { "avpx/game/creatures/bh_queen", "HOLDPLACE_LOAD", "ClimbStartPosition" },
		{ "avpx/game/weapons/bh_weapon", "HOLDTURN_LOAD", "Orient" }, { "avpx/game/weapons/bh_weapon", "HOLDPLACE_LOAD", "Position" },
		{ "avpx/game/creatures/bh_xeno", "HOLDPLACE_LOAD", "my_spot_therin" }, { "avpx/game/creatures/bh_xeno", "HOLDDISTANCE_LOAD", "my_orientdir_therin" }, { "avpx/game/creatures/bh_xeno", "HOLDPLACE_LOAD", "targetTrackPos" },
		{ "avpx/game/player/bonusabilities", "HOLDPLACE_LOAD", "Position" }, { "avpx/game/player/bonusabilities", "HOLDTURN_LOAD", "Orientation" },
		{ "avpx/engine/world/hmodel", "HOLDPLACE_LOAD", "Computed_Position" }, { "avpx/engine/world/hmodel", "HOLDDISTANCE_LOAD", "Offset" }, { "avpx/engine/world/hmodel", "HOLDPLACE_LOAD", "World_Offset" },
		{ "avpx/engine/world/hmodel", "HOLDPLACE_LOAD", "Last_World_Offset" }, { "avpx/engine/world/hmodel", "HOLDTURN_LOAD", "RelSecMat" }, { "avpx/engine/world/hmodel", "HOLDTURN_LOAD", "SecMat" },
		{ "avpx/engine/world/hmodel", "HOLDDISTANCE_LOAD", "stored_offset" }, { "avpx/engine/world/hmodel", "HOLDDISTANCE_LOAD", "target_offset" }, { "avpx/engine/world/hmodel", "HOLDDISTANCE_LOAD", "delta_offset" },
		{ "avpx/engine/world/hmodel", "HOLDQUAT_LOAD", "stored_quat" }, { "avpx/engine/world/hmodel", "HOLDQUAT_LOAD", "target_quat" } };

	for (Held const &h : held)
	{
		std::string const text = ReadSourceFile((std::string("") + h.file + ".cpp").c_str());
		std::string const holds = std::string(h.hold) + "(" + h.field + ")";
		std::string const copies = std::string("COPYELEMENT_LOAD(") + h.field + ")";

		Check(Has(text, holds.c_str()) && !Has(text, copies.c_str()), (std::string(h.file) + "'s loader holds the saved " + h.field + " to the level").c_str());
	}

	// Taken from a save into the game's own globals, by name
	struct Direct { const char *file; const char *call; };
	Direct const direct[] = {
		{ "avpx/game/creatures/bh_queen", "Save_HoldPlace(&UpperAirlockDoorStart, &block->UpperAirlockDoorStart);" },
		{ "avpx/game/creatures/bh_queen", "Save_HoldPlace(&LowerAirlockDoorStart, &block->LowerAirlockDoorStart);" },
		{ "avpx/game/player/player", "Save_HoldPlace(&PlayersWeapon.ObWorld, &block->Weapon_World);" },
		{ "avpx/game/player/player", "Save_HoldAngles(&PlayersWeapon.ObEuler, &block->Weapon_Euler);" },
		{ "avpx/game/player/player", "Save_HoldTurn(&PlayersWeapon.ObMat, &block->Weapon_Matrix);" },
		{ "avpx/game/weapons/weapons", "Save_HoldAngles(&Minigun_MaxHeadJolt, &block->Minigun_MaxHeadJolt);" },
		{ "avpx/game/weapons/weapons", "Save_HoldAngles(&Minigun_HeadJolt, &block->Minigun_HeadJolt);" },
		{ "avpx/game/weapons/weapons", "Save_HoldDistance(&PlayersWeaponCameraOffset, &block->PlayersWeaponCameraOffset);" },
		{ "avpx/game/weapons/weapons", "Save_HoldDistance(&PlayerGunBarrelOffset, &block->PlayerGunBarrelOffset);" } };

	for (Direct const &d : direct)
	{
		Check(Has(ReadSourceFile((std::string("") + d.file + ".cpp").c_str()), d.call), (std::string(d.file) + ": " + d.call).c_str());
	}

	// Vasquez's review of e3740be2 and the sweep again, every save block member holding a place at any depth: the wanderers' last place, the
	// xenoborg's beams, the predator's laser sight and the player's weapon slots
	for (char const *const npc : { "avpx/game/creatures/bh_alien", "avpx/game/creatures/bh_marine", "avpx/game/creatures/bh_predator", "avpx/game/creatures/bh_queen", "avpx/game/creatures/bh_xeno" })
	{
		std::string const text = ReadSourceFile((std::string("") + npc + ".cpp").c_str());

		Check(Has(text, "HOLDPLACE_LOAD(wanderData.worldPosition)") && Has(text, "COPYELEMENT_LOAD(wanderData.currentModule)") && !Has(text, "COPYELEMENT_LOAD(wanderData)"),
			(std::string(npc) + "'s loader holds the wanderer's saved place to the level").c_str());
	}

	std::string const xeno = ReadSourceFile("avpx/game/creatures/bh_xeno.cpp");

	Check(Has(xeno, "HoldBeam(&SAVELOAD_BEHAV->LeftMainBeam, &SAVELOAD_BLOCK->LeftMainBeam);") && Has(xeno, "HoldBeam(&SAVELOAD_BEHAV->RightMainBeam, &SAVELOAD_BLOCK->RightMainBeam);")
		&& Has(xeno, "HoldBeam(&SAVELOAD_BEHAV->TargetingLaser[i], &SAVELOAD_BLOCK->TargetingLaser[i]);") && !Has(xeno, "COPYELEMENT_LOAD(LeftMainBeam)")
		&& !Has(xeno, "COPYELEMENT_LOAD(RightMainBeam)") && !Has(xeno, "COPYELEMENT_LOAD(TargetingLaser[i])"), "the xenoborg's 5 beams hold both their ends to the level");

	std::string const predator = ReadSourceFile("avpx/game/creatures/bh_predator.cpp");

	Check(Has(predator, "HoldLaserSight(&SAVELOAD_BEHAV->Pred_Laser_Sight, &SAVELOAD_BLOCK->Pred_Laser_Sight);") && !Has(predator, "COPYELEMENT_LOAD(Pred_Laser_Sight)"),
		"the predator's laser sight holds its dots, their directions and its light to the level");

	std::string const player = ReadSourceFile("avpx/game/player/player.cpp");

	Check(Has(player, "Save_HoldDistance(&playerStatusPtr->WeaponSlot[i].PositionOffset, &block->WeaponSlot[i].PositionOffset);")
		&& Has(player, "Save_HoldAngles(&playerStatusPtr->WeaponSlot[i].DirectionOffset, &block->WeaponSlot[i].DirectionOffset);")
		&& !Has(player, "PositionOffset = block->WeaponSlot[i].PositionOffset;") && !Has(player, "DirectionOffset = block->WeaponSlot[i].DirectionOffset;"),
		"each weapon slot holds its saved offset and its turn");

	Check(!Has(ReadSourceFile("avpx/game/player/player.cpp"), "PlayersWeapon.ObWorld = block->Weapon_World;"), "and the player's weapon isn't copied over plainly");
	Check(!Has(ReadSourceFile("avpx/game/weapons/weapons.cpp"), "PlayerGunBarrelOffset = block->PlayerGunBarrelOffset;"), "nor the gun's barrel");
	Check(!Has(ReadSourceFile("avpx/game/creatures/bh_queen.cpp"), "UpperAirlockDoorStart = block->UpperAirlockDoorStart;"), "nor the queen's airlock");

	// An object MADE from a saved place (a thrown weapon, an alien, a marine) is made only when that place and its turn are real
	Check(CountOf(ReadSourceFile("avpx/game/weapons/bh_weapon.cpp"), "if(!Save_DynamicsHasARealPlace(&block->dynamics)) return;") == 9,
		"each of the 9 thrown weapons made from a saved place asks first");
	Check(Has(ReadSourceFile("avpx/game/weapons/weapon_m79.cpp"), "Save_DynamicsHasARealPlace(&block->dynamics)"), "the M79 grenade too");
	Check(Has(ReadSourceFile("avpx/game/creatures/bh_alien.cpp"), "if(!Save_DynamicsHasARealPlace(&block->dynamics)) return;"), "an alien too");
	Check(Has(ReadSourceFile("avpx/game/creatures/bh_marine.cpp"), "if(!Save_DynamicsHasARealPlace(&block->dynamics)) return;"), "a marine too");

	// The saved lists of things in the world: a block with any place, distance or speed past the level's reach is left out whole
	struct Listed { const char *file; const char *loader; };
	Listed const listed[] = { { "avpx/game/effects/decal", "void Load_Decals(" }, { "avpx/game/effects/particle", "void Load_Particles(" }, { "avpx/game/effects/particle", "void Load_VolumetricExplosions(" },
		{ "avpx/game/effects/particle", "void Load_PheromoneTrails(" }, { "avpx/game/effects/lighting", "void Load_LightElements(" }, { "avpx/engine/sound/psnd", "void Load_SoundState(" },
		{ "avpx/engine/sound/psnd", "void Load_SoundState_NoRef(" },
		{ "avpx/engine/world/hmodel", "static void LoadHierarchySectionDecals(SAVE_BLOCK_HEADER *header, SECTION_DATA *section)\n" } };

	for (Listed const &l : listed)
	{
		std::string const body = FunctionText(ReadSourceFile((std::string("") + l.file + ".cpp").c_str()), l.loader);

		Check(Has(body, "IsInTheLevel(") || Has(body, "IsReal("), (std::string(l.file) + ": " + l.loader + " holds each saved place to the level").c_str());
	}

	// THE LIFT: its car comes back on its own track
	std::string const liftLoader = FunctionText(ReadSourceFile("avpx/game/level-objects/bh_platform_lift.cpp"), "void LoadStrategy_PlatformLift(");

	Check(Has(liftLoader, "Save_LiftCarIsOnItsTrack("), "a platform lift's car comes back on its own track, or where the level put it");

	// and its step stays on it: the lift is the one kind whose step the game doesn't make again from its speed each frame (UseDisplacement,
	// dynblock.cpp), so a saved step is up or down only, and none at all unless the car is moving; and its state is one of the lift's four
	Check(Has(liftLoader, "Save_LiftStepIsOnItsTrack("), "a platform lift's saved step keeps to its track, or the car keeps its own");

	// A save is loaded between the frame's behaviours and its dynamics (game.cpp, LoadSavedGame), so the dynamics take a moving car's saved
	// step once before its own code makes the next: the place that step leads to has to be on the track too. A save is made at the same point
	// (SaveGame), after the lift's own code held its step to its end, so a real save's always is.
	Check(Has(liftLoader, "Save_LiftStepEndsOnItsTrack("), "and the place a moving car's saved step takes it to is on its track too");
	Check(Has(liftLoader, "Save_NumberIsInRange((int)block->state, PLBS_AtRest, PLBS_GoingDown)") && !Has(liftLoader, "COPYELEMENT_LOAD(state)"),
		"and its saved state is one of the lift's four, or it keeps its own");
}

// NOTHING THE SAVE DOES NOT MEAN TO KEEP REACHES THE FILE (added 2026-12-22 for the AvP port): a damage block goes into a block that has no save layout
// map member by member, so the bits of its bit-field words that are not members are 0 whatever they held in memory; and every save site that copied a
// whole damage block, a weapon's damage or a particle now goes that way (or clears the particle's padding).
static void TestNothingButMembersReachTheFile()
{
	// a damage block of all ones (every member bit, and every bit that is not one), put into room that holds old bytes
	DAMAGEBLOCK from;
	memset(&from, 0xFF, sizeof(from));
	DAMAGEBLOCK into;
	memset(&into, 0xAB, sizeof(into));
	Save_PutDamageBlock(&into, &from);

	Check(into.Health == -1 && into.Armour == -1 && into.IsOnFire == 1, "a damage block is put into a save: its health, armour and fire are kept");
	Check(into.SB_H_flags.AcidResistant == 1 && into.SB_H_flags.FireResistant == 1 && into.SB_H_flags.ElectricResistant == 1 && into.SB_H_flags.PerfectArmour == 1 &&
		into.SB_H_flags.ElectricSensitive == 1 && into.SB_H_flags.Combustability == 3 && into.SB_H_flags.Indestructable == 1, "and its eight flags");

	// every bit that is set is a member's: health 32, armour 32, on fire 1, the flags 8 (7 one-bit flags and a 2-bit one)
	int ones = 0;
	unsigned char bytes[sizeof(into)];
	memcpy(bytes, &into, sizeof(into));
	for (size_t i = 0; i < sizeof(bytes); i++)
	{
		for (int b = 0; b < 8; b++)
		{
			ones += (bytes[i] >> b) & 1;
		}
	}
	Check(ones == 32 + 32 + 1 + 8, "and nothing else: every bit of the two bit-field words that is not a member is 0, though both blocks held other bytes");

	// a damage block of all zeroes stays all zeroes
	memset(&from, 0, sizeof(from));
	memset(&into, 0xAB, sizeof(into));
	Save_PutDamageBlock(&into, &from);
	memcpy(bytes, &into, sizeof(into));
	Check(std::all_of(bytes, bytes + sizeof(bytes), [](unsigned char b) { return b == 0; }), "a damage block of all 0 is put into a save as all 0");

	// SOURCE: the save sites go member by member, and none copies a whole one any more
	std::string const light = ReadSourceFile("avpx/game/level-objects/bh_light.cpp");
	std::string const track = ReadSourceFile("avpx/game/level-objects/bh_track.cpp");
	std::string const screen = ReadSourceFile("avpx/game/level-objects/bh_videoscreen.cpp");
	std::string const hierarchy = ReadSourceFile("avpx/engine/world/hmodel.cpp");
	std::string const weapons = ReadSourceFile("avpx/game/weapons/weapons.cpp");
	std::string const particles = ReadSourceFile("avpx/game/effects/particle.cpp");

	for (std::string const *file : { &light, &track, &screen })
	{
		Check(Has(*file, "Save_PutDamageBlock(&block->SBDamageBlock, &sbPtr->SBDamageBlock);") && !Has(*file, "block->SBDamageBlock = sbPtr->SBDamageBlock;"),
			"SOURCE: a placed light, a track object and a video screen put their damage block into the save member by member");
	}
	Check(Has(hierarchy, "Save_PutDamageBlock(&block->current_damage, &section->current_damage);") && !Has(hierarchy, "COPYELEMENT_SAVE(current_damage)"),
		"SOURCE: and so does each section of a hierarchy");
	Check(Has(weapons, "PutWeaponDamage(&block->Player_Weapon_Damage, &Player_Weapon_Damage);") && !Has(weapons, "block->Player_Weapon_Damage = Player_Weapon_Damage;"),
		"SOURCE: the weapons' block puts the weapon's damage in member by member");
	Check(Has(particles, "memset(reinterpret_cast<char *>(particle) + kParticlePadAt, 0, kParticlePadBytes);"), "SOURCE: a saved particle's padding is made 0 after the copy");
}

int main()
{
	TestAnEmptySlot();
	TestSlotNumbers();
	TestTableNumbers();
	TestWeaponSwaps();
	TestListPlaces();
	TestNames();
	TestMorphFrames();
	TestTextureSequences();
	TestRanges();
	TestDynamics();
	TestCountingRefusals();
	TestLeftAsTheyWere();
	TestWallsAndGravity();
	TestTargets();
	TestPlacesTurnsSpeeds();
	TestTheHolds();
	TestTheLoadersAsk();
	TestTheLoadersHoldPlaces();
	TestNothingButMembersReachTheFile();

	printf("%s\n", checksFailed ? "SOME CHECKS FAILED" : "all checks passed");
	return checksFailed ? 1 : 0;
}
