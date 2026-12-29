// Checks on what a save file says. Written 2026-11-04 by Melanikus for the AvP port.
// save_checks.cpp explains why they're here.
#ifndef SAVE_CHECKS_H
#define SAVE_CHECKS_H

struct dynamicsblock;
struct vectorch;
struct matrixch;
struct quat;
struct euler;

// Are these the numbers of a game the player could really have saved?
bool Save_SlotNumbersAreValid(int species, int episode, int difficulty);

// Is this number one of the player's weapon slots? And a weapon's state, a vision mode, a kind of ammunition?
bool Save_WeaponSlotIsValid(int slot);
bool Save_WeaponStateIsValid(int state);
bool Save_VisionModeIsValid(int mode);
bool Save_AmmoIsValid(int ammo);

// A weapon being put away says which slot comes next. Can its state go with that number? Each is fine alone, but "no swap going on" isn't a slot.
bool Save_SwapFitsWeaponState(int state, int swapSlot);

// A saved place in a list of count entries, where -1 means none. Any other number that isn't in the list comes back as -1 too.
int Save_PlaceInListOrNone(int place, int count);

// Is this block a fixed part of fixedSize bytes and then a name, which fills the rest of the block and has its end mark? The length is only read
// if the block is big enough to hold it.
bool Save_NameFillsBlock(int blockSize, int fixedSize, const int *nameLength, const char *name);

// A NAME TAKEN OUT OF A SAVE BLOCK (added 2026-12-22 for the AvP port). The save file is hostile input (AvP Tao 3): a name in it has no end until one
// is found inside the bytes its block gives it. So a loader takes it once, with Save_TakeName, which finds that end and hands back the name WITH ITS
// LENGTH; from then on the name is compared by that length (SaveName_Is: the same as strcmp(...) == 0, ordering never used) and copied by it, and
// nothing reads the save's bytes as a string that could run past the block. The bound travels with the name, so a later caller can't lose it.
// text points into the save's bytes and is NOT 0-terminated as far as anything should care: use length.
struct SaveName
{
	const char *text;
	size_t length;
};

// The name in the first room bytes of field, up to its first 0: true, with name set, when a 0 lies inside them; false (name left as it was), counted
// as "a name in its block", when none does, room 0 included.
bool Save_TakeName(const char *field, size_t room, SaveName *name);

// A sound's name (psnd.cpp's blocks): Save_NameFillsBlock's format check first (its length field is the rest of the block, its last byte the end mark),
// then the name taken as Save_TakeName takes it. False, counted as "a name in its block", when either refuses.
bool Save_TakeNameFillingBlock(int blockSize, int fixedSize, const int *nameLength, const char *field, SaveName *name);

// Whether a taken name is the same as one of the game's own (own ends with a 0, as the game's own strings do): the same bytes and own ending where the
// name does, which is what strcmp(name, own) == 0 said. own is read only as far as name's length, never measured
bool SaveName_Is(const SaveName &name, const char *own);

// The same for a file's name, where case doesn't count (A to Z are a to z, nothing else folded): what _stricmp(name, own) == 0 said
bool SaveName_IsIgnoringCase(const SaveName &name, const char *own);

// The frame a morph should be on: the saved one, or its own if the saved one isn't between 0 and maxFrames.
int Save_MorphFrameOrOwn(int saved, int own, int maxFrames);

// Is this one of the sequences in a texture animation's list? The list can be empty, and then nothing is.
bool Save_TextureSequenceIsValid(const int *animationList, int sequence);

// Is this number between these two, both included?
bool Save_NumberIsInRange(int number, int lowest, int highest);

// Puts a saved dynamics block over an object's own, keeping out what a save must not set. live can be empty, and then nothing happens.
// canHold says which of the level's walls and its gravity a save of this kind can hold off (THE WALLS AND GRAVITY A SAVE CAN HOLD, below).
//
// THE WALLS AND GRAVITY A SAVE CAN HOLD. Added 2026-11-11 by Melanikus (Third) for the AvP port (#109 and SAVE-HOSTILE-1; Secondary's plan for
// floor is lava, section 6, and Primary's row D1, as PO ruled). A dynamics block says whether the level's walls stop the object
// (OnlyCollideWithObjects: 1 is "they don't") and whether gravity pulls it (GravityOn). A save that turns the walls off lets the object go
// through the level for as long as it lives, out of every room, which nothing in the game expects of a body. One that turns the gravity
// off leaves it hanging in the air. So a save may hold either one off only where the object's own kind turns it off while it plays:
// - kSaveHoldsNeitherOff: its kind never turns either off, so a save of it can't either. An alien (only the alien ways' slide turns both
//   off for a moment, and the slide isn't saved, so a save taken mid-slide would have brought it back through walls), a predator, a
//   xenoborg, a sentry gun, a lift, a corpse, debris and the grappling hook.
// - kSaveHoldsGravityOff: its kind turns its gravity off (a facehugger's leap, a flare, the player, a marine, an object the queen throws),
//   so its save keeps the gravity it says, but never the walls off.
// - kSaveHoldsWallsAndGravityOff: 1999's queen, who turns both off while she climbs out of her pit (bh_queen.cpp). Her save keeps both.
// Whatever a save can't hold, the object keeps as it was made, and the save's value is counted as refused. A game saved while an alien slid
// is counted so too: its slide can't go on after a load, as the alien ways keep nothing in a save.
enum { kSaveHoldsNeitherOff = 0, kSaveHoldsGravityOff = 1, kSaveHoldsWallsAndGravityOff = 3 };
void Save_RestoreDynamics(struct dynamicsblock *live, const struct dynamicsblock *saved, int canHold);

// WHAT A SAVE TAKES OF A DAMAGE BLOCK (added 2026-12-22 for the AvP port): into is made all 0, then each member is copied, one by one. A damage block has
// two words of bit-fields (IsOnFire, and the eight flags of SB_H_flags), and the other bits of those words are not members: a copy of the whole struct takes
// them along with whatever they hold in memory (a level file gives an object its damage block), and nothing the save does not mean to keep may reach the
// file. For a block that goes into the file as it is (its kind has no save layout map: a placed light, a track object, a video screen, a hierarchy's
// section); a kind with a map has those bits cleared by its map.
struct damageblock;
void Save_PutDamageBlock(struct damageblock *into, const struct damageblock *from);

// THE LEVEL'S REACH: THE PLACES, TURNS AND SPEEDS A SAVE GIVES BACK. Added 2026-11-30 by Melanikus (Drake) for the AvP port.
// The game does its sums with places, distances, turns and speeds in whole numbers. Every place a level file gives is held to the level's
// reach (FarthestPlace in chunk.hpp, CheckPlace: 2^24 millimetres from the level's middle along each of x, y and z), so those sums stay
// numbers the game can hold. What a save gives back is held the same way:
// - a PLACE is within kSaveFarthestPlace along each of x, y and z. The farthest in the game's own levels is 1,855,168.
// - a DISTANCE (a place plus a size, such as a corner of an object's box; or the way from one place to another, such as an offset, a step
//   or a direction) is within kSaveFarthestDistance, twice that.
// - a SPEED (millimetres a second, or angle steps a second) is within kSaveFastestSpeed: the level's whole reach in one second. The fastest
//   thing in the game, a pulse grenade, goes 100,000.
// - a TURN's parts (a turn matrix's nine, a quaternion's four, a direction's three) are within kSaveLargestTurnPart: twice ONE_FIXED,
//   where a real turn's are within ONE_FIXED.
// - a set of ANGLES that isn't put back into 0 to 4095 (a jolt, a weapon's own angles) is within a whole turn either way, 4096.
// Every real save is far inside these, but for one case: the game has no cap on a fall (ApplyGravity, dynamics.cpp, adds to the downward
// speed every frame), so an object that has fallen out of the level and kept falling can be saved past the reach, and in time past the
// speed too. Refusing it is right: such an object is lost to the level anyway, and its numbers are on their way past what the game's sums
// can hold (Vasquez's review). A value past these keeps what the object already has, or the part it belongs to is left out, and it is
// counted as refused: "a place", "a distance", "a speed", "a turn".
int const kSaveFarthestPlace = 1 << 24;
int const kSaveFarthestDistance = 1 << 25;
int const kSaveFastestSpeed = 1 << 24;
int const kSaveLargestTurnPart = 2 * 65536;
int const kSaveLargestAngle = 4096;

// Whether each is within its rule. They count nothing: the caller says what it does with one that isn't.
bool Save_PlaceIsInTheLevel(const struct vectorch *place);
bool Save_DistanceIsInTheLevel(const struct vectorch *distance);
bool Save_SpeedIsReal(const struct vectorch *speed);
bool Save_AngleSpeedIsReal(const struct euler *speed);
bool Save_TurnIsReal(const struct matrixch *turn);
bool Save_QuatIsReal(const struct quat *turn);
bool Save_DirectionIsReal(const struct vectorch *direction);
bool Save_AnglesAreReal(const struct euler *angles);

// Each puts the saved value over the live one when it is within its rule; otherwise the live one stays, and the saved one is counted as refused
void Save_HoldPlace(struct vectorch *live, const struct vectorch *saved);
void Save_HoldDistance(struct vectorch *live, const struct vectorch *saved);
void Save_HoldSpeed(struct vectorch *live, const struct vectorch *saved);
void Save_HoldTurn(struct matrixch *live, const struct matrixch *saved);
void Save_HoldQuat(struct quat *live, const struct quat *saved);
void Save_HoldAngles(struct euler *live, const struct euler *saved);

// An object MADE from a saved dynamics block (a thrown weapon, an alien, a marine) is made at its saved place, facing its saved turn. Both
// have to be real for it to be made: false (counted) when either isn't, and then the loader leaves the object out.
bool Save_DynamicsHasARealPlace(const struct dynamicsblock *saved);

// A platform lift's car only ever moves up and down its own track (bh_platform_lift.cpp): its x and z are its home's, and its height is from
// the top end to the bottom end (top is the smaller number). Whether this place is one of those.
bool Save_LiftCarIsOnItsTrack(const struct vectorch *car, const struct vectorch *home, int top, int bottom);

// And its step. The lift is the one kind whose step the game doesn't make again from its speed each frame (UseDisplacement, dynblock.cpp):
// its own code sets it while the car moves, up or down only, and to nothing when it stops (bh_platform_lift.cpp). So a saved step has no x
// and no z, and no y either unless the car is moving. Whether this step is one of those.
bool Save_LiftStepIsOnItsTrack(const struct vectorch *step, bool moving);

// A save is loaded between a frame's behaviours and its dynamics (game.cpp, LoadSavedGame), so the dynamics take a moving car's saved step
// once before its own code makes the next. So the place that step takes it to has to be on its track too (Save_LiftCarIsOnItsTrack). A save is
// made at the same point (SaveGame), after the car's own code held its step to its end, so a real save's always is. The car is on its track
// and the step at most kSaveFarthestDistance, so their sum is a number the game can hold.
bool Save_LiftStepEndsOnItsTrack(const struct vectorch *car, const struct vectorch *step, const struct vectorch *home, int top, int bottom);

// A target a loader found by a name from the save: kept only if it has a place in the world (its dynamics), which the NPC or the disc
// reads every frame it has a target. The name can be anything in the level's, such as a placed sound's, which has none. Nothing goes in,
// nothing comes out; a target with no place is counted as refused.
struct strategyblock *Save_TargetWithAPlace(struct strategyblock *found);

// WHAT WAS REFUSED: a game the player really saved has to load exactly as it did, so on a real save, every check has to pass. These count the ones that don't, for one line in the log at the end of each load, and
// that line is how a test with real saves shows that a check is too strict. check is a fixed piece of text naming it. A block the wrong size isn't counted: that's the game's own test, as old as the game.
void Save_StartCountingRefusals();
void Save_NoteRefused(const char *check);

// WHAT WAS LEFT AS IT WAS: a state a game the player really saved holds as a matter of course, which the loader leaves as it is (a sound
// handle with no sound playing, an alien that has not yet made a curve). Counted apart, under its own words, so that "refused" keeps only what a
// real save never holds: a real save reads "no values refused", and one hostile value shows as one. state is a fixed piece of text naming it.
void Save_NoteLeftAsItWas(const char *state);

// A SOUND'S SAVE BLOCK THAT HOLDS NO SOUND: a handle with no sound playing is saved as a bare header (psnd.cpp Save_SoundState), and its loader
// has nothing to start again. True (and counted as left as it was) for a block of exactly the header's size, so the loader leaves it there.
bool Save_SoundBlockHoldsNoSound(int blockSize, int headerSize);

// A CURVE TO BE MADE AGAIN: an alien's or a facehugger's curve length is divided by, so one of no length makes it work out a new curve. An alien
// that has not yet made a curve holds 0, as it starts, and so does one whose curve was made at no distance from its end (left as it was, said as a
// curve of length 0); a length under 0 no save of the game holds (refused). True for both.
bool Save_CurveIsMadeAgain(int curveLength);

// The line for the log, cut short if it doesn't fit: the refusals, then what was left as it was.
void Save_DescribeRefusals(char *words, int size);

#endif
