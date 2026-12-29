// Checks on what a save file says. Written 2026-11-04 by Melanikus for the AvP port.
//
// A save file is just a file, and anyone can edit one, or send one to a friend. So nothing in it can be believed. The game wrote these
// structures straight out of memory and reads them straight back in, and much of what's in them is used later as a position in a list,
// a number to divide by, or an address.
//
// The checks that apply in many places live here, so that each is written once and can be tested alone. The rule for each one is the same:
// a game the player really saved has to load exactly as it did, and anything else has to do no harm.

#include "3dc.h"
#include "dynblock.h"
#include "gamedef.h"
#include "strategy_def.h"
#include "env_info.h"
#include "equipment.h"
#include "vision.h"
#include "save_checks.h"

#include <stdio.h>
#include <string.h>

// Each check has a place here the first time it refuses something. There are fewer checks than places, so the last place only stops a mistake from going past the end.
enum { kMostKindsOfRefusal = 16 };
static const char *refusingChecks[kMostKindsOfRefusal];
static int refusalCounts[kMostKindsOfRefusal];
static int numChecksRefusing = 0;
static int refusalsWithNoPlace = 0;

// What was left as it was (save_checks.h), counted the same way, apart
static const char *leftStates[kMostKindsOfRefusal];
static int leftCounts[kMostKindsOfRefusal];
static int numStatesLeft = 0;
static int leftWithNoPlace = 0;

void Save_StartCountingRefusals()
{
	numChecksRefusing = 0;
	refusalsWithNoPlace = 0;
	numStatesLeft = 0;
	leftWithNoPlace = 0;
}

void Save_NoteLeftAsItWas(const char *state)
{
	for (int i = 0; i < numStatesLeft; i++)
	{
		if (strcmp(leftStates[i], state) == 0)
		{
			leftCounts[i]++;
			return;
		}
	}

	if (numStatesLeft == kMostKindsOfRefusal)
	{
		leftWithNoPlace++;
		return;
	}

	leftStates[numStatesLeft] = state;
	leftCounts[numStatesLeft] = 1;
	numStatesLeft++;
}

bool Save_SoundBlockHoldsNoSound(int blockSize, int headerSize)
{
	if (blockSize != headerSize)
	{
		return false;
	}

	Save_NoteLeftAsItWas("a sound not playing");
	return true;
}

bool Save_CurveIsMadeAgain(int curveLength)
{
	if (curveLength > 0)
	{
		return false;
	}

	if (curveLength == 0)
	{
		Save_NoteLeftAsItWas("a curve of length 0, made again");
	}
	else
	{
		Save_NoteRefused("a curve with no length");
	}

	return true;
}

void Save_NoteRefused(const char *check)
{
	for (int i = 0; i < numChecksRefusing; i++)
	{
		if (strcmp(refusingChecks[i], check) == 0)
		{
			refusalCounts[i]++;
			return;
		}
	}

	if (numChecksRefusing == kMostKindsOfRefusal)
	{
		refusalsWithNoPlace++;
		return;
	}

	refusingChecks[numChecksRefusing] = check;
	refusalCounts[numChecksRefusing] = 1;
	numChecksRefusing++;
}

void Save_DescribeRefusals(char *words, int size)
{
	int total = refusalsWithNoPlace;

	for (int i = 0; i < numChecksRefusing; i++)
	{
		total += refusalCounts[i];
	}

	int used = 0;

	if (total == 0)
	{
		used = snprintf(words, (size_t)size, "save: no values refused");
	}
	else
	{
		used = snprintf(words, (size_t)size, "save: %d values refused, by", total);

		for (int i = 0; i < numChecksRefusing && used >= 0 && used < size; i++)
		{
			used += snprintf(words + used, (size_t)(size - used), "%s %s %d", (i == 0) ? "" : ",", refusingChecks[i], refusalCounts[i]);
		}

		if (refusalsWithNoPlace > 0 && used >= 0 && used < size)
		{
			used += snprintf(words + used, (size_t)(size - used), ", others %d", refusalsWithNoPlace);
		}
	}

	// then what was left as it was, when anything was
	int left = leftWithNoPlace;

	for (int i = 0; i < numStatesLeft; i++)
	{
		left += leftCounts[i];
	}

	if (left == 0)
	{
		return;
	}

	if (used >= 0 && used < size)
	{
		used += snprintf(words + used, (size_t)(size - used), "; %d left as they were, by", left);
	}

	for (int i = 0; i < numStatesLeft && used >= 0 && used < size; i++)
	{
		used += snprintf(words + used, (size_t)(size - used), "%s %s %d", (i == 0) ? "" : ",", leftStates[i], leftCounts[i]);
	}

	if (leftWithNoPlace > 0 && used >= 0 && used < size)
	{
		snprintf(words + used, (size_t)(size - used), ", others %d", leftWithNoPlace);
	}
}

// The slot's numbers are read when the menu lists the saves, long before the file is loaded. They pick the level's name from a table, a line
// of text, and the row of every damage table in the game.
bool Save_SlotNumbersAreValid(int species, int episode, int difficulty)
{
	int episodes = 0;

	switch (species)
	{
		case I_Marine:
			episodes = MAX_NO_OF_MARINE_EPISODES;
			break;

		case I_Predator:
			episodes = MAX_NO_OF_PREDATOR_EPISODES;
			break;

		case I_Alien:
			episodes = MAX_NO_OF_ALIEN_EPISODES;
			break;

		default:
			return false;
	}

	return episode >= 0 && episode < episodes && difficulty >= 0 && difficulty < I_MaxDifficulties;
}

// These four numbers pick an entry in a table the game then reads without asking: the player's weapon slots, the rate each weapon state
// runs at, the colour of every particle in each vision mode, and the name of each kind of ammunition.
bool Save_WeaponSlotIsValid(int slot)
{
	bool const valid = slot >= 0 && slot < MAX_NO_OF_WEAPON_SLOTS;

	if (!valid)
	{
		Save_NoteRefused("a weapon slot");
	}

	return valid;
}

bool Save_WeaponStateIsValid(int state)
{
	bool const valid = state >= 0 && state < MAX_NO_OF_WEAPON_STATES;

	if (!valid)
	{
		Save_NoteRefused("a weapon's state");
	}

	return valid;
}

bool Save_VisionModeIsValid(int mode)
{
	bool const valid = mode >= 0 && mode < NUMBER_OF_VISION_MODES;

	if (!valid)
	{
		Save_NoteRefused("a vision mode");
	}

	return valid;
}

bool Save_AmmoIsValid(int ammo)
{
	bool const valid = ammo >= 0 && ammo < MAX_NO_OF_AMMO_TEMPLATES;

	if (!valid)
	{
		Save_NoteRefused("a kind of ammunition");
	}

	return valid;
}

// When a weapon being put away has finished, the game uses the slot to swap to as a place in the list of slots, without asking, and writes through what it finds there. The game only ever starts
// putting a weapon away after choosing the next slot, so a real save can't have the selected weapon doing that with no swap going on. And the number that means "no swap" is past the end of the list.
bool Save_SwapFitsWeaponState(int state, int swapSlot)
{
	bool const fits = !(state == WEAPONSTATE_UNREADYING && swapSlot == WEAPON_FINISHED_SWAPPING);

	if (!fits)
	{
		Save_NoteRefused("a weapon being put away with no slot to go to");
	}

	return fits;
}

// Many saved numbers say which entry of a list something is using, with -1 for none. A number outside the list means none as well, because
// there's nothing better to do with it, and an object that has lost track of something carries on as usual.
int Save_PlaceInListOrNone(int place, int count)
{
	bool const inTheList = place >= 0 && place < count;

	// -1 is a real answer, and it means none
	if (!inTheList && place != -1)
	{
		Save_NoteRefused("a place in a list");
	}

	return inTheList ? place : -1;
}

bool Save_NameFillsBlock(int blockSize, int fixedSize, const int *nameLength, const char *name)
{
	if (blockSize < fixedSize)
	{
		Save_NoteRefused("a name in its block");
		return false;
	}

	int const length = *nameLength;
	bool const fits = length >= 1 && length == blockSize - fixedSize && name[length - 1] == '\0';

	if (!fits)
	{
		Save_NoteRefused("a name in its block");
	}

	return fits;
}

// A name taken out of a save block with its length (save_checks.h): its end, a 0, found inside the room it is given, or it is refused
bool Save_TakeName(const char *field, size_t room, SaveName *name)
{
	const char *const end = room == 0 ? NULL : (const char *)memchr(field, 0, room);

	if (end == NULL)
	{
		Save_NoteRefused("a name in its block");
		return false;
	}

	name->text = field;
	name->length = (size_t)(end - field);
	return true;
}

bool Save_TakeNameFillingBlock(int blockSize, int fixedSize, const int *nameLength, const char *field, SaveName *name)
{
	// Save_NameFillsBlock counts its own refusal; with it passed, the name's last byte is a 0, so the take below always finds one
	return Save_NameFillsBlock(blockSize, fixedSize, nameLength, field) && Save_TakeName(field, (size_t)*nameLength, name);
}

// Neither compare measures own with strlen: each reads own only as far as name's length (strncmp stops at own's 0 too), and own's byte at that length
// only once everything before it was the same, so it lies inside own
bool SaveName_Is(const SaveName &name, const char *own)
{
	return strncmp(own, name.text, name.length) == 0 && own[name.length] == '\0';
}

bool SaveName_IsIgnoringCase(const SaveName &name, const char *own)
{
	for (size_t i = 0; i < name.length; i++)
	{
		unsigned char a = (unsigned char)name.text[i];
		unsigned char b = (unsigned char)own[i];

		// own ends before name does (a name taken has no 0 inside its length): not the same, and nothing past own's end is read
		if (b == '\0')
		{
			return false;
		}

		a = (a >= 'A' && a <= 'Z') ? (unsigned char)(a - 'A' + 'a') : a;
		b = (b >= 'A' && b <= 'Z') ? (unsigned char)(b - 'A' + 'a') : b;

		if (a != b)
		{
			return false;
		}
	}

	return own[name.length] == '\0';
}

// A morph's frame number holds which frame it's on in its top half, which picks an entry in the morph's list of frames, and how far on it is in
// its bottom half. maxFrames is the end of the last frame, so a real frame is always less than that.
int Save_MorphFrameOrOwn(int saved, int own, int maxFrames)
{
	bool const valid = saved >= 0 && saved < maxFrames;

	if (!valid)
	{
		Save_NoteRefused("a morph's frame");
	}

	return valid ? saved : own;
}

// A texture animation's list is one number the game uses as working space, then one entry for each sequence, then an empty entry to mark the
// end (SetupAnimOnTriangle in chunk_load.cpp). The game writes through the entry it finds, so a sequence past the end would have it write
// through whatever happens to be there. The list only ever gets as far as the empty entry, so walking along it is always safe.
bool Save_TextureSequenceIsValid(const int *animationList, int sequence)
{
	if (!animationList || sequence < 0)
	{
		Save_NoteRefused("a texture animation's sequence");
		return false;
	}

	void *const *entries = (void *const *)animationList + 1;

	for (int i = 0; i <= sequence; i++)
	{
		if (!entries[i])
		{
			Save_NoteRefused("a texture animation's sequence");
			return false;
		}
	}

	return true;
}

bool Save_NumberIsInRange(int number, int lowest, int highest)
{
	bool const inRange = number >= lowest && number <= highest;

	if (!inRange)
	{
		Save_NoteRefused("a number out of its range");
	}

	return inRange;
}

// A dynamics block says where an object is and how it moves. Nearly all of it is only numbers, and strange numbers just give a strange
// object. These are the parts that can do real harm:
//
// CollisionReportPtr is an address. The game writes 0 here when it saves, so 0 is what a real save holds, and any other number is an address
// someone chose, which the game would read from and write through.
//
// Mass gets divided by, so it can't be 0. Every kind of object has a mass of at least 1, so a mass of 0 or less can't be real, and the
// object keeps the one it was made with.
//
// DynamicsType and ToppleForce pick what the collision code does. A number that isn't one of the choices keeps the object's own.
//
// An angle is looked up in the sine and cosine tables, which have 4096 places, and not every lookup keeps it in range. An angle goes round
// in steps of 4096, so taking it to that range is still the same angle.
//
// The level's walls and gravity come back as the object was made, unless its kind can hold them off (THE WALLS AND GRAVITY A SAVE CAN HOLD,
// save_checks.h; added 2026-11-11 by Melanikus (Third) for the AvP port, #109 and SAVE-HOSTILE-1).
//
// Its places, turns and speeds are held to the level's reach (THE LEVEL'S REACH, save_checks.h; added 2026-11-30 by Melanikus (Drake) for the
// AvP port). Its place and its last frame's place go together, with its box's corners, so a place or a corner that's refused keeps all
// three of the object's own and they still agree.
void Save_RestoreDynamics(DYNAMICSBLOCK *live, const DYNAMICSBLOCK *saved, int canHold)
{
	if (!live)
	{
		return;
	}

	DYNAMICSBLOCK const own = *live;
	int const ownMass = live->Mass;
	const DYN_TYPE ownType = live->DynamicsType;
	const TOPPLE_FORCE ownTopple = live->ToppleForce;
	unsigned int const ownWalls = live->OnlyCollideWithObjects;
	unsigned int const ownGravity = live->GravityOn;

	*live = *saved;

	if (live->CollisionReportPtr)
	{
		Save_NoteRefused("an address in a dynamics block");
	}

	live->CollisionReportPtr = 0;

	if (live->Mass <= 0)
	{
		Save_NoteRefused("a mass");
		live->Mass = ownMass;
	}

	if ((int)live->DynamicsType < DYN_TYPE_NO_COLLISIONS || (int)live->DynamicsType > DYN_TYPE_CUBOID_COLLISIONS)
	{
		Save_NoteRefused("a kind of dynamics");
		live->DynamicsType = ownType;
	}

	if ((int)live->ToppleForce < TOPPLE_FORCE_NONE || (int)live->ToppleForce > TOPPLE_FORCE_FULL)
	{
		Save_NoteRefused("a topple force");
		live->ToppleForce = ownTopple;
	}

	if (!(canHold & 2) && live->OnlyCollideWithObjects != ownWalls)
	{
		Save_NoteRefused("the level's walls for an object");
		live->OnlyCollideWithObjects = ownWalls;
	}

	if (!(canHold & 1) && live->GravityOn != ownGravity)
	{
		Save_NoteRefused("an object's gravity");
		live->GravityOn = ownGravity;
	}

	live->OrientEuler.EulerX &= wrap360;
	live->OrientEuler.EulerY &= wrap360;
	live->OrientEuler.EulerZ &= wrap360;
	live->PrevOrientEuler.EulerX &= wrap360;
	live->PrevOrientEuler.EulerY &= wrap360;
	live->PrevOrientEuler.EulerZ &= wrap360;

	// THE LEVEL'S REACH: its place, then the corners of its box, its step, its turns, and its speeds. Its place, its last frame's place
	// and the corners of its box describe one object, so when any of them is refused all three keep the object's own (Vasquez's review)
	bool cornersAreReal = true;

	for (int i = 0; i < 8; i++)
	{
		cornersAreReal = cornersAreReal && Save_DistanceIsInTheLevel(&live->ObjectVertices[i]);
	}

	bool const placesAreReal = Save_PlaceIsInTheLevel(&live->Position) && Save_PlaceIsInTheLevel(&live->PrevPosition);

	if (!placesAreReal || !cornersAreReal)
	{
		Save_NoteRefused(placesAreReal ? "a distance" : "a place");
		live->Position = own.Position;
		live->PrevPosition = own.PrevPosition;
		memcpy(live->ObjectVertices, own.ObjectVertices, sizeof(live->ObjectVertices));
	}

	if (!Save_DistanceIsInTheLevel(&live->Displacement))
	{
		Save_NoteRefused("a distance");
		live->Displacement = own.Displacement;
	}

	if (!Save_TurnIsReal(&live->OrientMat))
	{
		Save_NoteRefused("a turn");
		live->OrientMat = own.OrientMat;
	}

	if (!Save_TurnIsReal(&live->PrevOrientMat))
	{
		Save_NoteRefused("a turn");
		live->PrevOrientMat = own.PrevOrientMat;
	}

	if (!Save_DirectionIsReal(&live->GravityDirection))
	{
		Save_NoteRefused("a turn");
		live->GravityDirection = own.GravityDirection;
	}

	if (!Save_SpeedIsReal(&live->LinVelocity))
	{
		Save_NoteRefused("a speed");
		live->LinVelocity = own.LinVelocity;
	}

	if (!Save_SpeedIsReal(&live->LinImpulse))
	{
		Save_NoteRefused("a speed");
		live->LinImpulse = own.LinImpulse;
	}

	if (!Save_AngleSpeedIsReal(&live->AngVelocity))
	{
		Save_NoteRefused("a speed");
		live->AngVelocity = own.AngVelocity;
	}

	if (!Save_AngleSpeedIsReal(&live->AngImpulse))
	{
		Save_NoteRefused("a speed");
		live->AngImpulse = own.AngImpulse;
	}
}

// What a save takes of a damage block (save_checks.h): all 0 first, then the members one by one, so the bits of its two bit-field words that are not members
// are 0 in the file, whatever they held in memory (added 2026-12-22 for the AvP port)
void Save_PutDamageBlock(DAMAGEBLOCK *into, const DAMAGEBLOCK *from)
{
	memset(into, 0, sizeof(*into));
	into->Health = from->Health;
	into->Armour = from->Armour;
	into->IsOnFire = from->IsOnFire;
	into->SB_H_flags.AcidResistant = from->SB_H_flags.AcidResistant;
	into->SB_H_flags.FireResistant = from->SB_H_flags.FireResistant;
	into->SB_H_flags.ElectricResistant = from->SB_H_flags.ElectricResistant;
	into->SB_H_flags.PerfectArmour = from->SB_H_flags.PerfectArmour;
	into->SB_H_flags.ElectricSensitive = from->SB_H_flags.ElectricSensitive;
	into->SB_H_flags.Combustability = from->SB_H_flags.Combustability;
	into->SB_H_flags.Indestructable = from->SB_H_flags.Indestructable;
}
static_assert(sizeof(DAMAGEBLOCK) == 16 && sizeof(SBHEALTHFLAGS) == 4, "Save_PutDamageBlock copies every member of the damage block: a member added to it is added there too");

// THE LEVEL'S REACH (save_checks.h). Each part is compared on its own, so nothing is added up and no sum can go past what a number holds.
static bool EachWithin(int a, int b, int c, int most)
{
	return a >= -most && a <= most && b >= -most && b <= most && c >= -most && c <= most;
}

bool Save_PlaceIsInTheLevel(const VECTORCH *place)
{
	return EachWithin(place->vx, place->vy, place->vz, kSaveFarthestPlace);
}

bool Save_DistanceIsInTheLevel(const VECTORCH *distance)
{
	return EachWithin(distance->vx, distance->vy, distance->vz, kSaveFarthestDistance);
}

bool Save_SpeedIsReal(const VECTORCH *speed)
{
	return EachWithin(speed->vx, speed->vy, speed->vz, kSaveFastestSpeed);
}

bool Save_AngleSpeedIsReal(const EULER *speed)
{
	return EachWithin(speed->EulerX, speed->EulerY, speed->EulerZ, kSaveFastestSpeed);
}

bool Save_TurnIsReal(const MATRIXCH *turn)
{
	return EachWithin(turn->mat11, turn->mat12, turn->mat13, kSaveLargestTurnPart) && EachWithin(turn->mat21, turn->mat22, turn->mat23, kSaveLargestTurnPart)
	       && EachWithin(turn->mat31, turn->mat32, turn->mat33, kSaveLargestTurnPart);
}

bool Save_QuatIsReal(const QUAT *turn)
{
	return EachWithin(turn->quatw, turn->quatx, turn->quaty, kSaveLargestTurnPart) && EachWithin(turn->quatz, 0, 0, kSaveLargestTurnPart);
}

bool Save_DirectionIsReal(const VECTORCH *direction)
{
	return EachWithin(direction->vx, direction->vy, direction->vz, kSaveLargestTurnPart);
}

bool Save_AnglesAreReal(const EULER *angles)
{
	return EachWithin(angles->EulerX, angles->EulerY, angles->EulerZ, kSaveLargestAngle);
}

void Save_HoldPlace(VECTORCH *live, const VECTORCH *saved)
{
	if (Save_PlaceIsInTheLevel(saved))
	{
		*live = *saved;
		return;
	}

	Save_NoteRefused("a place");
}

void Save_HoldDistance(VECTORCH *live, const VECTORCH *saved)
{
	if (Save_DistanceIsInTheLevel(saved))
	{
		*live = *saved;
		return;
	}

	Save_NoteRefused("a distance");
}

void Save_HoldSpeed(VECTORCH *live, const VECTORCH *saved)
{
	if (Save_SpeedIsReal(saved))
	{
		*live = *saved;
		return;
	}

	Save_NoteRefused("a speed");
}

void Save_HoldTurn(MATRIXCH *live, const MATRIXCH *saved)
{
	if (Save_TurnIsReal(saved))
	{
		*live = *saved;
		return;
	}

	Save_NoteRefused("a turn");
}

void Save_HoldQuat(QUAT *live, const QUAT *saved)
{
	if (Save_QuatIsReal(saved))
	{
		*live = *saved;
		return;
	}

	Save_NoteRefused("a turn");
}

void Save_HoldAngles(EULER *live, const EULER *saved)
{
	if (Save_AnglesAreReal(saved))
	{
		*live = *saved;
		return;
	}

	Save_NoteRefused("a turn");
}

bool Save_DynamicsHasARealPlace(const DYNAMICSBLOCK *saved)
{
	if (!Save_PlaceIsInTheLevel(&saved->Position))
	{
		Save_NoteRefused("a place");
		return false;
	}

	if (!Save_TurnIsReal(&saved->OrientMat))
	{
		Save_NoteRefused("a turn");
		return false;
	}

	return true;
}

bool Save_LiftCarIsOnItsTrack(const VECTORCH *car, const VECTORCH *home, int top, int bottom)
{
	return car->vx == home->vx && car->vz == home->vz && car->vy >= top && car->vy <= bottom;
}

bool Save_LiftStepIsOnItsTrack(const VECTORCH *step, bool moving)
{
	return step->vx == 0 && step->vz == 0 && (moving || step->vy == 0);
}

bool Save_LiftStepEndsOnItsTrack(const VECTORCH *car, const VECTORCH *step, const VECTORCH *home, int top, int bottom)
{
	// Each part is held before it is added, so the sum can't go past what a number holds, whatever the caller gives
	if (!Save_PlaceIsInTheLevel(car) || !Save_DistanceIsInTheLevel(step))
	{
		return false;
	}

	VECTORCH const after = { car->vx + step->vx, car->vy + step->vy, car->vz + step->vz };

	return Save_LiftCarIsOnItsTrack(&after, home, top, bottom);
}

struct strategyblock *Save_TargetWithAPlace(struct strategyblock *found)
{
	if (found && !found->DynPtr)
	{
		Save_NoteRefused("a target with no place in the world");
		return 0;
	}

	return found;
}
