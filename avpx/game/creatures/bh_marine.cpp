// Modified 2026-11-14 for the AvP port:
//   a zone alert's line is held to the room its text has, as a module's name comes from the level file
// Modified 2026-11-11 for the AvP port:
//   a save can't turn the level's walls off for a marine; its gravity is as saved, as its own code turns it off
//   (Save_RestoreDynamics, save_checks.h)
// Modified 2026-11-09 for the AvP port:
//   in a Hudson run, a marine's landing is told to Hudson, by the game's own rule for whether it would kill, instead of being skipped;
//   outside a run, a fall is exactly as it was
// Modified 2026-11-06 for the AvP port:
//   a marine can hear the gun of a player on another machine;
//   an NPC's voice is heard on other machines in a game that plays as single player;
//   he remembers which set of clothes and face he got, so that other machines can draw it;
//   a network game that plays the same as single player has marines, on the host
//   when this dies on the host, its death target reaches the other machines
//   a marine targets a player on another machine by his species, and leaves a dead player alone
//   a marine forgets the part of a target he last hit when that part may be gone, leaves a target that has left, and can be hit while far in a network game
// Modified 2026-11-07 for the AvP port:
//   a marine's weapon named by a level or save file is checked: a level's gets the ordinary marine's, a save's part is left out
//   a marine or civilian whose model isn't loaded isn't made, and the log says which model, instead of the game reading
//   through a model that isn't there (found through Bobblen's avp-forever, commit 207704e, a civilian
//   crash in skirmish; written fresh here)
/*------------------------Patrick 2/7/97-----------------------------
  Source file for Marine and Seal AI behaviour functions....
  --------------------------------------------------------------------*/
// AvP port by Barry Duncan.
// Modified 2026-11-03 for the AvP port:
//   deleted old alternative versions of seven if-statements that were switched off with #if 0 (or #if 1 / #else)
//   and never compiled, so code scanners can read the file; the game runs the same code as before;
//   a burning android no longer reads sound slot -1 (one place before the start of the sound list)
//   a request can only send a marine along a path that exists
//   a sentry sent back to a spot outside every module keeps the module it has
//   a marine with no muzzle in its model fires no rocket or frisbee, and two pistols keep the muzzle they have
//   a save file can no longer give a marine an unknown weapon, or a model that does not suit its weapon
//   the head and the elevation animation are checked before use, because either can be missing
//   a save can no longer put someone with no firing code into a firing state
// Modified 2026-11-04 for the AvP port:
//   a saved dynamics block is put back through Save_RestoreDynamics, which keeps out what a save must not set.
//   a saved marine has to be on a real path
// Modified 2026-11-07 for the AvP port:
//   an NPC marine turns his shoulder lamp on in dark places, and off again once it's been clearly light twice in a row, deciding every couple of seconds
// Modified 2026-11-05 for the AvP port:
//   CreateMarineBot gives back the marine it made, and a marine can be told to stand guard here and face a point, or to guard another spot, or to hurry
//   in a Hudson run a marine has nothing to aim at, unless the run asked for a fight
//   a run with a fight is told when something hits him
//   a marine in a Hudson run isn't hurt by a fall
//   a marine can be told to take no notice of what his squad suspects, and a test can ask what that is. Nobody is told, in a normal game
// Modified 2026-11-06 for the AvP port:
//   a marine firing with no target no longer works out its aim from numbers nothing set;
//   a target standing exactly on the marine no longer divides by nothing
#include "3dc.h"

#include "inline.h"
#include "module.h"
#include "io.h"
#include "strategy_def.h"
#include "gamedef.h"
#include "bh_types.h"
#include "compiled_shapes.h"
#include "dynblock.h"
#include "save_checks.h"
#include "dynamics.h"
#include "lighting.h"
#include "player.h"
#include "pfarlocs.h"
#include "pvisible.h"
#include "pheromone.h"
#include "bh_generator.h"
#include "bh_far.h"
#include "bh_predator.h"
#include "bh_marine.h"
#include "bh_weapon.h"
#include "bh_debris.h"
#include "bh_alien.h"
#include "psnd.h"
#include "weapons.h"
#include "load_shape.h"
#include "particle.h"
#include "sfx.h"
#include "huddefs.h"
#include "pldghost.h"
#include "pldnet.h"
#include "psndplat.h"
#include "ai_sight.h"
#include "los.h"
#include "bh_corpse.h"
#include "bh_dummy.h"
#include "scream.h"
#include "npc_kinds.h"
#include "tables.h"
#include "dxlog.h"
#include "logstring.h"
#include "npc_file_checks.h"
#define UseLocalAssert TRUE
#include "ourasert.h"
#include "sequences.h"
#include "showcmds.h"
#include "extents.h"
#include "user_profile.h"
#include "hudson.h"
#include "lamp_pick.h"

extern int LightIntensityAtPoint(VECTORCH *pointPtr);   // kshape.cpp

#define ALL_PULSERIFLES 0
#define MOTIONTRACKERS 0
#define ANARCHY 0
#define PISTOL_CLIP_SIZE 8
#define SENTRY_SENSITIVITY 1500
#define MARINE_AUTODETECT_RANGE	2500

#define SUSPECT_SENSITIVITY 2100
/* Ten centimetres.  It can make a lot of difference. */

#define ALL_NEW_AVOIDANCE	(1)
#define TWO_PISTOL_GUY		(1)

/* external global variables used in this file */
extern int ModuleArraySize;
// Defined in view.cpp: one byte for each module, not 0 when that module can be seen this frame.
extern char *ModuleCurrVisArray;
// Defined in game.cpp: an eight-byte name of no thing, which creatures use to say they have no target.
extern unsigned char Null_Name[8];
// Defined in openal_audio.cpp: the sounds that are playing, with where each is and whether it loops, which DoMarineHearing goes through.
extern ACTIVESOUNDSAMPLE ActiveSounds[];
// Defined in player.cpp: how much light there is where the player is.
extern int CurrentLightAtPlayer;

// Defined in pfarlocs.cpp: how many AI modules the level has.
extern int AIModuleArraySize;
// Defined in pfarlocs.cpp: the level's AI modules.
extern AIMODULE *AIModuleArray;
// Defined in equipment.cpp: the damage of a fall that is too far (the ammunition AMMO_FALLING_POSTMAX).
extern DAMAGE_PROFILE FallingDamage;

// GetBloodType: Defined in weapons.cpp: the kind of blood that sbPtr bleeds.
extern enum PARTICLE_ID GetBloodType(STRATEGYBLOCK *sbPtr);
// GetHierarchyAlternateShapeSetFromLibrary: Defined in projload.cpp: the shapes that the set called setname in the model file rif_name replaces, or 0 if the file has no such set.
extern HIERARCHY_SHAPE_REPLACEMENT* GetHierarchyAlternateShapeSetFromLibrary(const char* rif_name,const char* shape_set_name);
// GetHierarchyAlternateShapeSetCollectionNumber: Defined in projload.cpp: the number of the look variant in the model file rif_name.
extern int GetHierarchyAlternateShapeSetCollectionNumber(const char* rif_name, HIERARCHY_VARIANT_DATA const* variant);
// GetHierarchyAlternateShapeSetCollectionFromLibrary: Defined in projload.cpp: the look variant of the model file rif_name with that number (0 picks one the level allows), or 0 if there is none.
extern HIERARCHY_VARIANT_DATA* GetHierarchyAlternateShapeSetCollectionFromLibrary(const char* rif_name,int collection_index);
// GetNamedHierarchyFromLibrary: Defined in projload.cpp: the root of the model hierarchy called hier_name in the hierarchies of the level file rif_name, or 0 if it is not there.
extern SECTION * GetNamedHierarchyFromLibrary(const char * rif_name, const char * hier_name);
// CreateGrenadeKernel: Defined in bh_weapon.cpp: makes a grenade of the kind behaviourID at position, along orient; gives its strategy block.
extern STRATEGYBLOCK* CreateGrenadeKernel(AVP_BEHAVIOUR_TYPE behaviourID, VECTORCH *position, MATRIXCH *orient,int fromplayer);
// CreateRocketKernel: Defined in bh_weapon.cpp: makes a rocket at position, along orient; gives its strategy block.
extern STRATEGYBLOCK* CreateRocketKernel(VECTORCH *position, MATRIXCH *orient,int fromplayer);
// CreateFrisbeeKernel: Defined in bh_weapon.cpp: makes a disc at position, along orient; gives its strategy block.
extern STRATEGYBLOCK* CreateFrisbeeKernel(VECTORCH *position, MATRIXCH *orient, int fromplayer);
// AlienPCIsCurrentlyVisible: Defined in player.cpp: says whether the player, when the player is an alien, can be seen by the viewer sbPtr: farther than a distance that grows with the light where the player is (halved when crouching) he cannot, and in the dark he is seen only within it; checktime lets the chance be rolled only at the viewer's turns. A player who is not an alien is always seen.
extern int AlienPCIsCurrentlyVisible(int checktime,STRATEGYBLOCK *sbPtr);
// ObjectShouldAppearOnMotionTracker: Defined in hud.cpp: says whether sbPtr shows on a motion tracker.
extern int ObjectShouldAppearOnMotionTracker(STRATEGYBLOCK *sbPtr);
// SBIsEnvironment: Defined in bh_weapon.cpp: says whether sbPtr is part of the level itself.
extern int SBIsEnvironment(STRATEGYBLOCK *sbPtr);
// Marine_SwitchExpression: Changes the face of a marine to expression number state (0 neutral, 1 grimace, 2 panic, 3 to 5 the same with the eyes shut, 6 and 7 the winks) by changing the animation of the texture on his head, and ends any blink (defined further down).
void Marine_SwitchExpression(STRATEGYBLOCK *sbPtr,int state);
// PrintDebuggingText: Defined in io.cpp: writes a formatted line to the debugging text.
int PrintDebuggingText(const char* t, ...);
// GetTargetingPointOfObject_Far: Defined in targeting.cpp: the place to aim at on sbPtr, written into targetPtr: for a drawn thing the one its model gives, otherwise its place 500 units up.
void GetTargetingPointOfObject_Far(STRATEGYBLOCK *sbPtr, VECTORCH *targetPtr);

// PrintSpottedNumber: Defined in game_statistics.cpp: writes how many times the player has been spotted to the debugging text.
extern void PrintSpottedNumber(void);

/* prototypes for this file */
static STATE_RETURN_CONDITION Execute_MFS_Wait(STRATEGYBLOCK *sbPtr);

// Execute_MFS_Wander: Runs a marine out of sight that is wandering (defined further down).
static STATE_RETURN_CONDITION Execute_MFS_Wander(STRATEGYBLOCK *sbPtr);
// Execute_MFS_Approach: Runs a marine out of sight that is approaching a target (defined further down).
static STATE_RETURN_CONDITION Execute_MFS_Approach(STRATEGYBLOCK *sbPtr);
// Execute_MFS_Firing: Runs a marine out of sight that was firing (defined further down).
static STATE_RETURN_CONDITION Execute_MFS_Firing(STRATEGYBLOCK *sbPtr);
// Execute_MFS_Return: Runs a guard of his own module, or a pathfinder, that is out of sight and on his way back to his post (defined further down).
static STATE_RETURN_CONDITION Execute_MFS_Return(STRATEGYBLOCK *sbPtr);
// Execute_MFS_Pathfinder: Runs a pathfinder that is out of sight, following his path (defined further down).
static STATE_RETURN_CONDITION Execute_MFS_Pathfinder(STRATEGYBLOCK *sbPtr);
// Execute_MFS_Avoidance: Runs a marine out of sight that was getting round something (defined further down).
static STATE_RETURN_CONDITION Execute_MFS_Avoidance(STRATEGYBLOCK *sbPtr);
// Execute_MFS_SentryMode: Runs a guard out of sight that is on sentry duty (defined further down).
static STATE_RETURN_CONDITION Execute_MFS_SentryMode(STRATEGYBLOCK *sbPtr);

// Execute_MNS_Approach: Runs a drawn marine that is approaching a target or a place he suspects (defined further down).
static STATE_RETURN_CONDITION Execute_MNS_Approach(STRATEGYBLOCK *sbPtr);
// Execute_MNS_Avoidance: Defined further down in this file.
static STATE_RETURN_CONDITION Execute_MNS_Avoidance(STRATEGYBLOCK *sbPtr);
// Execute_MNS_Wander: Runs a drawn marine that is wandering (defined further down).
static STATE_RETURN_CONDITION Execute_MNS_Wander(STRATEGYBLOCK *sbPtr);
static const STRATEGYBLOCK *marineBeingSteered = 0;    // the one marine told where to go by Marine_GuardThisSpot. Nobody, in a normal game
// Execute_MNS_Wait: Runs a drawn marine that is waiting (defined further down).
static STATE_RETURN_CONDITION Execute_MNS_Wait(STRATEGYBLOCK *sbPtr);
// Execute_MNS_DischargeLOSWeapon: Runs a drawn marine firing a rifle that hits by line of sight (the pulse rifle, smartgun and the like) (defined further down).
static STATE_RETURN_CONDITION Execute_MNS_DischargeLOSWeapon(STRATEGYBLOCK *sbPtr);
// Execute_MNS_DischargeShotgun: Runs a drawn marine firing a shotgun, in two stages (internalState) (defined further down).
static STATE_RETURN_CONDITION Execute_MNS_DischargeShotgun(STRATEGYBLOCK *sbPtr);
// Execute_MNS_DischargePistol: Runs a drawn marine firing a pistol (defined further down).
static STATE_RETURN_CONDITION Execute_MNS_DischargePistol(STRATEGYBLOCK *sbPtr);
// Execute_MNS_DischargeSADAR: Runs a drawn marine with a SADAR rocket launcher (defined further down).
static STATE_RETURN_CONDITION Execute_MNS_DischargeSADAR(STRATEGYBLOCK *sbPtr);
// Execute_MNS_DischargeFlamethrower: Runs a drawn marine firing a flame thrower (defined further down).
static STATE_RETURN_CONDITION Execute_MNS_DischargeFlamethrower(STRATEGYBLOCK *sbPtr);
// Execute_MNS_ThrowMolotov: Runs a drawn civilian with a molotov cocktail (defined further down).
static STATE_RETURN_CONDITION Execute_MNS_ThrowMolotov(STRATEGYBLOCK *sbPtr);
// Execute_MNS_DischargeMinigun: Runs a drawn marine firing a minigun (defined further down).
static STATE_RETURN_CONDITION Execute_MNS_DischargeMinigun(STRATEGYBLOCK *sbPtr);
// Execute_MNS_SentryMode: Runs a drawn guard on sentry duty (defined further down).
static STATE_RETURN_CONDITION Execute_MNS_SentryMode(STRATEGYBLOCK *sbPtr);
// Execute_MNS_Respond: Runs a drawn marine that is answering an alert (defined further down).
static STATE_RETURN_CONDITION Execute_MNS_Respond(STRATEGYBLOCK *sbPtr);
// Execute_MNS_Retreat: Runs a drawn marine that is running away (defined further down).
static STATE_RETURN_CONDITION Execute_MNS_Retreat(STRATEGYBLOCK *sbPtr);
// Execute_MNS_Return: Runs a drawn marine going back to his post or module (defined further down).
static STATE_RETURN_CONDITION Execute_MNS_Return(STRATEGYBLOCK *sbPtr);
// Execute_MNS_Pathfinder: Runs a drawn pathfinder, who follows a path of modules from the level (defined further down).
static STATE_RETURN_CONDITION Execute_MNS_Pathfinder(STRATEGYBLOCK *sbPtr);
// Execute_MNS_Taunting: Runs a drawn marine that is taunting: he plays the taunt animation and, when it has finished, asks to wait (defined further down).
static STATE_RETURN_CONDITION Execute_MNS_Taunting(STRATEGYBLOCK *sbPtr);
// Execute_MNS_Reloading: Runs a drawn marine that is reloading (defined further down).
static STATE_RETURN_CONDITION Execute_MNS_Reloading(STRATEGYBLOCK *sbPtr);
// Execute_MNS_GetWeapon: Runs a drawn marine that is pulling out his pistol: when the animation has finished, he asks to wait (defined further down).
static STATE_RETURN_CONDITION Execute_MNS_GetWeapon(STRATEGYBLOCK *sbPtr);
// Execute_MNS_NewDischargeGL: Runs a drawn marine with a grenade launcher, the newer version (defined further down).
static STATE_RETURN_CONDITION Execute_MNS_NewDischargeGL(STRATEGYBLOCK *sbPtr);
// Execute_MNS_DischargeSmartgun: Runs a drawn marine firing a smartgun: he turns to his target and, when he can see it, fires volleys as the rifle does (DischargeLOSWeapon_Core), with the clip count going down (defined further down).
static STATE_RETURN_CONDITION Execute_MNS_DischargeSmartgun(STRATEGYBLOCK *sbPtr);
// Execute_MNS_PanicReloading: Runs a drawn marine that is reloading in a panic (defined further down).
static STATE_RETURN_CONDITION Execute_MNS_PanicReloading(STRATEGYBLOCK *sbPtr);
// Execute_MNS_DischargeTwoPistols: Runs a drawn marine firing two pistols: he turns to his target and fires one round at a time, each hit or miss rolled as for the pistol, with the clip count going down (defined further down).
static STATE_RETURN_CONDITION Execute_MNS_DischargeTwoPistols(STRATEGYBLOCK *sbPtr);
// Execute_MNS_DischargeSkeeter: Runs a drawn marine with a skeeter (a launcher of discs) (defined further down).
static STATE_RETURN_CONDITION Execute_MNS_DischargeSkeeter(STRATEGYBLOCK *sbPtr);
// Execute_MNS_AcidAvoidance: Runs a drawn marine that is getting away from acid (defined further down).
static STATE_RETURN_CONDITION Execute_MNS_AcidAvoidance(STRATEGYBLOCK *sbPtr);

// MarineMisfireFlameThrower: Sends out the flame of a flame thrower from the muzzle section of a marine's weapon, and keeps its timer in timer; it is what a dying marine, or a corpse, does with the trigger still held (defined further down).
static void MarineMisfireFlameThrower(SECTION_DATA *muzzle, int *timer);
// Execute_MNS_NullPanicFire: The panic fire of a weapon that has none: the marine stops and asks to wait (defined further down).
static STATE_RETURN_CONDITION Execute_MNS_NullPanicFire(STRATEGYBLOCK *sbPtr);
// Execute_MNS_PanicFireLOSWeapon: Runs a drawn marine firing a rifle in a panic (defined further down).
static STATE_RETURN_CONDITION Execute_MNS_PanicFireLOSWeapon(STRATEGYBLOCK *sbPtr);
// Execute_MNS_PanicFireFlamethrower: Runs a drawn marine firing a flame thrower in a panic: he stands still, plays the wild fire animation, and the flame goes where his gun points (defined further down).
static STATE_RETURN_CONDITION Execute_MNS_PanicFireFlamethrower(STRATEGYBLOCK *sbPtr);
// Execute_MNS_PanicFireGL: Runs a drawn marine firing a grenade launcher in a panic (defined further down).
static STATE_RETURN_CONDITION Execute_MNS_PanicFireGL(STRATEGYBLOCK *sbPtr);
// Execute_MNS_PanicFireMinigun: Runs a drawn marine firing a minigun in a panic: he stands still, plays the wild fire animation and fires when the barrels are up to speed (defined further down).
static STATE_RETURN_CONDITION Execute_MNS_PanicFireMinigun(STRATEGYBLOCK *sbPtr);
// Execute_MNS_PanicFirePistol: Runs a drawn marine firing a pistol in a panic: he stands still, plays the wild fire animation and fires one round at a time where his gun points (CastLOSProjectile) (defined further down).
static STATE_RETURN_CONDITION Execute_MNS_PanicFirePistol(STRATEGYBLOCK *sbPtr);
// Execute_MNS_PanicFireShotgun: Runs a drawn marine firing a shotgun in a panic: he stands still, plays the wild fire animation and fires the pellets of ShotgunBlast where his gun points (defined further down).
static STATE_RETURN_CONDITION Execute_MNS_PanicFireShotgun(STRATEGYBLOCK *sbPtr);
// Execute_MNS_PanicFireUnarmed: Runs a drawn marine with no weapon who is in a panic (defined further down).
static STATE_RETURN_CONDITION Execute_MNS_PanicFireUnarmed(STRATEGYBLOCK *sbPtr);

// NPC_Maintain_Minigun: Keeps the barrels of a minigun turning for the frame (defined further down).
void NPC_Maintain_Minigun(STRATEGYBLOCK *sbPtr, DELTA_CONTROLLER *mgd);
// Marine_AssumePanicExpression: Puts a marine's face to panic (his mouth open), or, if he is blinking, to the panic blink (defined further down).
void Marine_AssumePanicExpression(STRATEGYBLOCK *sbPtr);
// Execute_MFS_Respond: Runs a marine out of sight that is answering an alert (defined further down).
static STATE_RETURN_CONDITION Execute_MFS_Respond(STRATEGYBLOCK *sbPtr);
// Execute_MNS_PumpAction: Runs a drawn marine that is pumping his gun: he stands still while the animation plays (defined further down).
static STATE_RETURN_CONDITION Execute_MNS_PumpAction(STRATEGYBLOCK *sbPtr);
// Execute_MFS_Retreat: Runs a marine out of sight that is running away (defined further down).
static STATE_RETURN_CONDITION Execute_MFS_Retreat(STRATEGYBLOCK *sbPtr);

static void Execute_Dying(STRATEGYBLOCK *sbPtr); /* used for near and far */

// ProcessFarMarineTargetModule: Acts on how a marine out of sight can get into targetModule (GetTargetAIModuleStatus) (defined further down).
static void ProcessFarMarineTargetModule(STRATEGYBLOCK *sbPtr, AIMODULE* targetModule);
// LobAGrenade: Defined further down in this file.
static void LobAGrenade(STRATEGYBLOCK *sbPtr);
// Marine_TargetFilter: Says whether a marine should make candidate his target (1) or not (0) (defined further down).
int Marine_TargetFilter(STRATEGYBLOCK *candidate);
// CreateMarineGunFlash: Defined further down in this file.
static void CreateMarineGunFlash(STRATEGYBLOCK *sbPtr);

// MarineFireFlameThrower: Fires the marine's flame thrower from the section of his gun flash: the flame goes forward from the muzzle, and the timer of the weapon (weapon_variable) is kept (defined further down).
static void MarineFireFlameThrower(STRATEGYBLOCK *sbPtr);

// Marine_ConsiderFallingDamage: Each frame, keeps the marine's falling speed; when he lands from a fall faster than Marine_Terminal_Velocity, he is hurt (FallingDamage), with a burst of blood (defined further down).
static void	Marine_ConsiderFallingDamage(STRATEGYBLOCK *sbPtr);
// Marine_MirrorSuspectPoint: Turns the place a marine suspects round to the other side of him, as far from him as it was, so that he looks away from a wall that he looked at (defined further down).
static void	Marine_MirrorSuspectPoint(STRATEGYBLOCK *sbPtr);
// MarineCanSeeTarget: Says whether the marine sees his target now (1) or not (0) (defined further down).
static int MarineCanSeeTarget(STRATEGYBLOCK *sbPtr);
// MarineCanSeeObject: Says whether the marine sees the creature target (1) or not (0), the way MarineCanSeeTarget does for his target (cloaks, chance of seeing through them when suspicious, being lost when moving fast, burning ones always seen, then NPCCanSeeTarget), except that nothing is remembered from the last frame and a marine that did not have a target is surprised (a sound) when something that was cloaked is seen (defined further down).
static int MarineCanSeeObject(STRATEGYBLOCK *sbPtr,STRATEGYBLOCK *target);
// MarineIsAwareOfTarget: Says whether the marine knows of his target, seen or not, near or out of sight (1) or not (0) (defined further down).
static int MarineIsAwareOfTarget(STRATEGYBLOCK *sbPtr);
// MarineShouldBeCrawling: Says whether the marine should crawl, which is whether the module he is in is an air duct (defined further down).
static int MarineShouldBeCrawling(STRATEGYBLOCK *sbPtr);
// MarineRetreatsInTheFaceOfDanger: Says (1) or not (0) whether a marine loses his nerve (defined further down).
static int MarineRetreatsInTheFaceOfDanger(STRATEGYBLOCK *sbPtr);
// SetMarineAnimationSequence: Defined further down in this file.
static void SetMarineAnimationSequence(STRATEGYBLOCK *sbPtr,HMODEL_SEQUENCE_TYPES type, int subtype, int length, int tweening);
// SetMarineAnimationSequence_Null: Plays an animation on the marine's model as SetMarineAnimationSequence does, when the old animation system is in use; the new animation system has nothing to do here (defined further down).
static void SetMarineAnimationSequence_Null(STRATEGYBLOCK *sbPtr,HMODEL_SEQUENCE_TYPES type, int subtype, int length, int tweening);
// Marine_Enter_Respond_State: Makes a marine answer the squad's alert (defined further down).
void Marine_Enter_Respond_State(STRATEGYBLOCK *sbPtr);

// SpeedRangeMods: Gives a number from the speed and the distance of a target (a vector range from the marine and the speed of it), which makes a marine miss more the further the target is and the faster it crosses his line of fire: a quarter of the distance, plus eight times the part of the speed that is across the line of fire (0 when the distance is 0) (defined further down).
int SpeedRangeMods(VECTORCH *range,VECTORCH *speed);
// Marine_GetNewTarget: Picks a new target for a marine at marinepos (defined further down).
STRATEGYBLOCK *Marine_GetNewTarget(VECTORCH *marinepos, STRATEGYBLOCK *me);
// FakeTrackerWheepGenerator: Lets a marine's motion tracker wheep, when its scan comes round, if any creature in front of him that shows on a tracker is within MOTIONTRACKER_RANGE, though it is not his target (defined further down).
void FakeTrackerWheepGenerator(VECTORCH *marinepos, STRATEGYBLOCK *me);

// InitMission: Gives the marine his mission and the state it starts in (defined further down).
void InitMission(STRATEGYBLOCK *sbPtr,MARINE_MISSION mission);

// WanderMission_Control: Runs a marine on the wandering mission (and one who waits until seen, then wanders) for one frame (defined further down).
void WanderMission_Control(STRATEGYBLOCK *sbPtr);
// PathfinderMission_Control: Runs a marine on the pathfinder mission, who follows a path of waypoints from the level, for one frame (defined further down).
void PathfinderMission_Control(STRATEGYBLOCK *sbPtr);
// GuardMission_Control: Runs a marine on guard for one frame (defined further down).
void GuardMission_Control(STRATEGYBLOCK *sbPtr);
// LocalGuardMission_Control: Runs a marine who guards his own module for one frame (defined further down).
void LocalGuardMission_Control(STRATEGYBLOCK *sbPtr);
// LoiterMission_Control: Runs a marine with the mission of having nothing to do (an unarmed marine, a scientist or a civilian) for one frame (defined further down).
void LoiterMission_Control(STRATEGYBLOCK *sbPtr);
// RunAroundOnFireMission_Control: Runs a marine on the mission of running about on fire for one frame (defined further down).
void RunAroundOnFireMission_Control(STRATEGYBLOCK *sbPtr);

// WanderMission_SwitchState: Acts on what a wandering marine's state asked for (defined further down).
void WanderMission_SwitchState(STRATEGYBLOCK *sbPtr,STATE_RETURN_CONDITION state_result);
// PathfinderMission_SwitchState: Acts on what a pathfinding marine's state asked for (defined further down).
void PathfinderMission_SwitchState(STRATEGYBLOCK *sbPtr,STATE_RETURN_CONDITION state_result);
// GuardMission_SwitchState: Acts on what a guard's state asked for (defined further down).
void GuardMission_SwitchState(STRATEGYBLOCK *sbPtr,STATE_RETURN_CONDITION state_result);
// LocalGuardMission_SwitchState: Acts on what a local guard's state asked for (defined further down).
void LocalGuardMission_SwitchState(STRATEGYBLOCK *sbPtr,STATE_RETURN_CONDITION state_result);
// LoiterMission_SwitchState: Acts on what the state of a marine with nothing to do asked for (defined further down).
void LoiterMission_SwitchState(STRATEGYBLOCK *sbPtr,STATE_RETURN_CONDITION state_result);

// Marine_Enter_SentryMode_State: Puts a marine on sentry duty: he stands still with a neutral face, plays his waiting animation and picks a point to look at (defined further down).
void Marine_Enter_SentryMode_State(STRATEGYBLOCK *sbPtr);
// Marine_Enter_Wait_State: Makes a marine wait: he stands with a neutral face, plays his waiting animation, picks a point to look at, and waits for a time of between 1 and 2 seconds before he decides anything else (defined further down).
void Marine_Enter_Wait_State(STRATEGYBLOCK *sbPtr);
// Marine_Enter_Firing_State: Makes a marine start firing at his target: his volley is cleared, his firing time is that of his weapon and his weapon aims at the target's place (defined further down).
void Marine_Enter_Firing_State(STRATEGYBLOCK *sbPtr);
// Marine_Enter_Avoidance_State: Makes a marine get round whatever blocks him (defined further down).
void Marine_Enter_Avoidance_State(STRATEGYBLOCK *sbPtr);
// Marine_Enter_Wander_State: Makes a marine wander: his movement, wander place and waypoints are cleared, he has a neutral face and plays his moving animation (defined further down).
void Marine_Enter_Wander_State(STRATEGYBLOCK *sbPtr);
// Marine_Enter_Approach_State: Makes a marine approach the place he is going to (a target or a place he suspects): his movement and waypoints are cleared, he has a neutral face and plays his moving animation (defined further down).
void Marine_Enter_Approach_State(STRATEGYBLOCK *sbPtr);
// Marine_Enter_Hunt_State: Makes a marine go and look for his target: his movement and waypoints are cleared, he has a neutral face and runs (or crawls, if crouched) (defined further down).
void Marine_Enter_Hunt_State(STRATEGYBLOCK *sbPtr);
// Marine_Enter_Retreat_State: Makes a marine run away: his movement and waypoints are cleared, the module he fears is forgotten, and half the time he looks panicked and screams, otherwise he grimaces (defined further down).
void Marine_Enter_Retreat_State(STRATEGYBLOCK *sbPtr);
// Marine_Enter_Return_State: Makes a marine go back to his post or module: his movement and waypoints are cleared, he has a neutral face and plays his moving animation (defined further down).
void Marine_Enter_Return_State(STRATEGYBLOCK *sbPtr);
// Marine_Enter_Pathfinder_State: Makes a marine follow his path: his movement and waypoints are cleared, he has a neutral face and plays his moving animation (defined further down).
void Marine_Enter_Pathfinder_State(STRATEGYBLOCK *sbPtr);
// Marine_Enter_Taunt_State: Makes a marine taunt: if his model has a taunt animation, it is played with a shout and sometimes a wink, for a time of 1 to 2 seconds; if not, he waits instead (defined further down).
void Marine_Enter_Taunt_State(STRATEGYBLOCK *sbPtr);
// Marine_Enter_PanicFire_State: Makes a marine fire wildly (defined further down).
void Marine_Enter_PanicFire_State(STRATEGYBLOCK *sbPtr);
// Marine_Enter_Reload_State: Makes a marine reload: his gun flash and firing sound are stopped, he grimaces and plays the reload animation of his weapon (defined further down).
void Marine_Enter_Reload_State(STRATEGYBLOCK *sbPtr);
// Marine_Enter_PumpAction_State: Makes a marine pump his gun (a shotgun between two shots): his gun flash and firing sound are stopped, he grimaces and plays the pumping animation, crouched or standing (defined further down).
void Marine_Enter_PumpAction_State(STRATEGYBLOCK *sbPtr);
// Marine_Enter_PullPistol_State: Makes a marine put away his weapon and pull a pistol (defined further down).
void Marine_Enter_PullPistol_State(STRATEGYBLOCK *sbPtr);
// Marine_Enter_OneArmShotgun_State: Makes an android that has lost a hand carry on with the weapon of a one-handed android (MNPCW_AndroidSpecial): his model is changed to it and he waits (defined further down).
void Marine_Enter_OneArmShotgun_State(STRATEGYBLOCK *sbPtr);
// Marine_Enter_OneArmPistol_State: Makes an android that has lost a hand carry on with the pistol of a one-handed android (MNPCW_Android_Pistol_Special): his model is changed to it and he waits (defined further down).
void Marine_Enter_OneArmPistol_State(STRATEGYBLOCK *sbPtr);
// Marine_Enter_PanicReload_State: Makes a marine reload in a panic: half the time he looks panicked and screams (angrily, if he has a weapon), and his gun flash and firing sound are stopped (defined further down).
void Marine_Enter_PanicReload_State(STRATEGYBLOCK *sbPtr);

// Marine_Activate_AcidAvoidance_State: Makes a marine get away from acid (defined further down).
void Marine_Activate_AcidAvoidance_State(STRATEGYBLOCK *sbPtr, VECTORCH *incidence);

// Marine_QueueNeutralExpression: Asks for the marine's face to go to neutral when Marine_UpdateFace next can change it (defined further down).
void Marine_QueueNeutralExpression(STRATEGYBLOCK *sbPtr);
// Marine_QueueGrimaceExpression: Asks for the marine's face to go to a grimace when Marine_UpdateFace next can change it (defined further down).
void Marine_QueueGrimaceExpression(STRATEGYBLOCK *sbPtr);
// Marine_QueuePanicExpression: Asks for the marine's face to go to panic when Marine_UpdateFace next can change it (defined further down).
void Marine_QueuePanicExpression(STRATEGYBLOCK *sbPtr);
// Marine_QueueWink1Expression: Asks for the marine's face to go to the first wink when Marine_UpdateFace next can change it (defined further down).
void Marine_QueueWink1Expression(STRATEGYBLOCK *sbPtr);
// Marine_QueueWink2Expression: Asks for the marine's face to go to the second wink when Marine_UpdateFace next can change it (defined further down).
void Marine_QueueWink2Expression(STRATEGYBLOCK *sbPtr);
// Marine_HasHisMouthOpen: Says whether the marine's face is one with his mouth open (the panic face, or its blink), which is 1, or not, which is 0 (defined further down).
int Marine_HasHisMouthOpen(STRATEGYBLOCK *sbPtr);
// Marine_UpdateFace: Changes the marine's face to the one that was asked for (Target_Expression), unless it is the one he has, he has his mouth open and is speaking, or he is in the middle of a blink of that face (defined further down).
void Marine_UpdateFace(STRATEGYBLOCK *sbPtr);

// Marine_MuteVoice: Stops the marine's voice (his scream, shout or whisper), if one is playing (defined further down).
void Marine_MuteVoice(STRATEGYBLOCK *sbPtr);
// Marine_WoundedScream: Plays the marine's scream of pain (SC_Pain), when his voice is not already playing (defined further down).
void Marine_WoundedScream(STRATEGYBLOCK *sbPtr);
// Marine_AcidScream: Plays the marine's scream of being burnt by acid (SC_Acid), when his voice is not already playing (defined further down).
void Marine_AcidScream(STRATEGYBLOCK *sbPtr);
// Marine_BurningScream: Plays the marine's scream of burning (SC_OnFire), when his voice is not already playing (defined further down).
void Marine_BurningScream(STRATEGYBLOCK *sbPtr);
// Marine_DeathScream: Plays the marine's scream of dying (SC_Death), when his voice is not already playing (defined further down).
void Marine_DeathScream(STRATEGYBLOCK *sbPtr);
// Marine_ElectrocutionScream: Plays the marine's scream of being electrocuted (SC_Electrocution), when his voice is not already playing (defined further down).
void Marine_ElectrocutionScream(STRATEGYBLOCK *sbPtr);
// Marine_BurningDeathScream: Plays the marine's scream of dying in flames (SC_OnFire), when his voice is not already playing (defined further down).
void Marine_BurningDeathScream(STRATEGYBLOCK *sbPtr);
// Marine_AngryScream: Plays the marine's angry shout (SC_Angry), when his voice is not already playing (defined further down).
void Marine_AngryScream(STRATEGYBLOCK *sbPtr);
// Marine_PanicScream: Plays the marine's scream of panic (SC_Panic), when his voice is not already playing (defined further down).
void Marine_PanicScream(STRATEGYBLOCK *sbPtr);
// Marine_OoophSound: Plays the marine's grunt of being hit hard in the body (SC_Oooph), when his voice is not already playing (defined further down).
void Marine_OoophSound(STRATEGYBLOCK *sbPtr);
// Marine_SurpriseSound: Plays the marine's cry of surprise (SC_Surprise) when his voice is not already playing, which takes 5000 off his courage, and makes his face panic (defined further down).
void Marine_SurpriseSound(STRATEGYBLOCK *sbPtr);
// Marine_Sobbing: Plays the marine's sobbing (SC_Sobbing), when his voice is not already playing (defined further down).
void Marine_Sobbing(STRATEGYBLOCK *sbPtr);
// Marine_TauntShout: Plays the marine's taunting shout (SC_Taunt), when his voice is not already playing (defined further down).
void Marine_TauntShout(STRATEGYBLOCK *sbPtr);

// NPC_GetBimbleTarget: Picks a place for a marine to wander to in the module he is in, and writes it into output (defined further down).
void NPC_GetBimbleTarget(STRATEGYBLOCK *sbPtr,VECTORCH *output);
// CreateMarineBot: Gives back the new marine, or nothing if he couldn't be made (defined further down).
STRATEGYBLOCK *CreateMarineBot(VECTORCH *Position,int weapon);
// Convert_To_RunningOnFire: Makes a marine run about on fire (defined further down).
void Convert_To_RunningOnFire(STRATEGYBLOCK *sbPtr);
// GetPointToFaceMarineTowards: Picks a point for a marine to look at and writes it into output, and says (gotapoint) whether it is one he chose (defined further down).
void GetPointToFaceMarineTowards(STRATEGYBLOCK *sbPtr,VECTORCH *output);
// DoMarineHearing: Makes a marine hear: each sound that is playing in the world, in a place, not a loop and not one marines ignore, changes his courage (not an android's) and, if it interests him (Marine_SoundInterest), within its range, counts towards the one that interests him most for its distance (defined further down).
void DoMarineHearing(STRATEGYBLOCK *sbPtr);

// HandleWaitingAnimations: Plays the animation for a marine that is waiting (defined further down).
static void HandleWaitingAnimations(STRATEGYBLOCK *sbPtr);
// HandleMovingAnimations: Plays the animation for a marine that is moving, and sets how fast he moves (defined further down).
static void HandleMovingAnimations(STRATEGYBLOCK *sbPtr);
// MakeModifiedTargetNum: Makes a chance of seeing something smaller the further it is (defined further down).
int MakeModifiedTargetNum(int targetnum,int dist);


/* Console Variables */

// How good the marines' aim is: each marine copies it when he is made, and the in-game console can change it for the marines made after that.
int Marine_Skill=20000;
// The falling speed above which landing hurts a marine badly (see Marine_ConsiderFallingDamage); the in-game console can change it.
int Marine_Terminal_Velocity=20000;

/* Console Variables */

// The kinds of marine and civilian the game can make, one row each, in the order of MARINE_NPC_WEAPONS and ended by a row of MNPCW_End. A row says what a kind carries and does: the functions that fire it normally, when it misfires and when it panics; the file and model it is made from, its gun flash, its aiming section and the table that says where it can be hit; the ranges it fires in; its accuracy, firing rate and time; the ammunition, clip size and reload animation; its sounds; and whether it throws grenades, aims up and down, has a motion tracker, is a real marine or is an android. Rows with no firing function are civilians and scientists, who never fire.
MARINE_WEAPON_DATA NPC_Marine_Weapons[] = {
	{
		MNPCW_PulseRifle,					/* ID */
		SFX_MUZZLE_FLASH_AMORPHOUS,			/* enum SFX_ID SfxID; */

		Execute_MNS_DischargeLOSWeapon,		/* Func. */
		NULL,								/* Misfire func. */
		Execute_MNS_PanicFireLOSWeapon,		/* WeaponPanicFireFunction */
		"hnpcmarine",						/* Riffname */
		"marine with pulse rifle", 			/* HierarchyName */
		"dum flash",						/* GunflashName */
		"pulse rifle",						/* ElevationSection */
		"marine with pulse rifle", 			/* HitLocationTableName */
		"Template",							/* TemplateName */
		"pulse mag",						/* ClipName */
		0,									/* MinRange (Don't fire when closer) */
		MARINE_CLOSE_APPROACH_DISTANCE,		/* ForceFireRange (Fire if closer) */
		-1,									/* MaxRange (Don't fire if further) */
		0,									/* Accuracy */
		1000*65536/60,						/* Firing Rate */
		MARINE_NEAR_FIRE_TIME,				/* Firing Time */
		10,									/* MinimumBurstSize */
		AMMO_10MM_CULW_NPC,						/* Ammo profile */
		99,									/* clip_size */
		MSSS_Reload,						/* Reload_Sequence */
		300,								/* TargetCallibrationShift */
		SID_NOSOUND,						/* StartSound */
		SID_PULSE_LOOP,						/* LoopSound */
		SID_NOSOUND,						/* EndSound */
		1,									/* Enable Grenades */
		1,									/* UseElevation */
		1,									/* EnableTracker */
		1,									/* ARealMarine */
		0,									/* Android */
	},
	{
		MNPCW_Flamethrower,					/* ID */
		SFX_NONE,							/* enum SFX_ID SfxID; */
		Execute_MNS_DischargeFlamethrower,	/* Func. */
		MarineMisfireFlameThrower,			/* Misfire func. */
		Execute_MNS_PanicFireFlamethrower,	/* WeaponPanicFireFunction */
		"hnpcmarine",						/* Riffname */
		"marine with flame thrower",		/* HierarchyName */
		"dum flash",						/* GunflashName */
		"flamer",							/* ElevationSection */
		"marine with flame thrower",		/* HitLocationTableName */
		"Template",							/* TemplateName */
		"flamer mag",						/* ClipName */
		0,									/* MinRange (Don't fire when closer) */
		5000,								/* ForceFireRange (Fire if closer) */
		10000,								/* MaxRange (Don't fire if further) */
		ONE_FIXED,							/* Accuracy */
		200,								/* Firing Rate */
		MARINE_NEAR_FIRE_TIME<<2,			/* Firing Time */
		0,									/* MinimumBurstSize */
		AMMO_FLAMETHROWER,					/* Ammo profile */
		(ONE_FIXED*3),						/* clip_size */
		MSSS_Reload,						/* Reload_Sequence */
		0,									/* TargetCallibrationShift */
		SID_INCIN_START,					/* StartSound */
		SID_INCIN_LOOP,						/* LoopSound */
		SID_INCIN_END,						/* EndSound */
		0,									/* Enable Grenades */
		1,									/* UseElevation */
		1,									/* EnableTracker */
		1,									/* ARealMarine */
		0,									/* Android */
	},
	{
		MNPCW_Smartgun,						/* ID */
		SFX_MUZZLE_FLASH_SMARTGUN,			/* enum SFX_ID SfxID; */
		Execute_MNS_DischargeSmartgun,		/* Func.  Changed from DischargeLOSWeapon! */
		NULL,								/* Misfire func. */
		Execute_MNS_PanicFireLOSWeapon,		/* WeaponPanicFireFunction */
		"hnpcmarine",						/* Riffname */
		"marine with smart gun",			/* HierarchyName */
		"dum flash",						/* GunflashName */
		"smart gun",						/* ElevationSection */
		"marine with smart gun", 			/* HitLocationTableName */
		"Template",							/* TemplateName */
		"smart mag",						/* ClipName */
		0,									/* MinRange (Don't fire when closer) */
		MARINE_CLOSE_APPROACH_DISTANCE,		/* ForceFireRange (Fire if closer) */
		36000,								/* MaxRange (Don't fire if further) */
		ONE_FIXED,							/* Accuracy */
		50*65536,							/* Firing Rate */
		MARINE_NEAR_FIRE_TIME,				/* Firing Time */
		50,									/* MinimumBurstSize */
		AMMO_SMARTGUN_NPC,						/* Ammo profile */
		300,								/* clip_size */
		MSSS_Reload,						/* Reload_Sequence */
		0,									/* TargetCallibrationShift */
		SID_NOSOUND,						/* StartSound */
		SID_SMART1, 						/* LoopSound */
		SID_NOSOUND,						/* EndSound */
		0,									/* Enable Grenades */
		1,									/* UseElevation */
		1,									/* EnableTracker */
		1,									/* ARealMarine */
		0,									/* Android */
	},
	{
		MNPCW_SADAR,						/* ID */
		SFX_MUZZLE_FLASH_AMORPHOUS,			/* enum SFX_ID SfxID; */

		Execute_MNS_DischargeSADAR,			/* Func. */
		NULL,								/* Misfire func. */
		Execute_MNS_NullPanicFire,			/* WeaponPanicFireFunction */
		"hnpcmarine",						/* Riffname */
		"marine with SADAR",				/* HierarchyName */
		"dum flame",						/* GunflashName */
		"SADAR Tube",						/* ElevationSection */
		"marine with pulse rifle", 			/* HitLocationTableName */
		"Template",							/* TemplateName */
		"SADAR",							/* ClipName */
		5000,								/* MinRange (Don't fire when closer) */
		MARINE_CLOSE_APPROACH_DISTANCE,		/* ForceFireRange (Fire if closer) */
		-1,									/* MaxRange (Don't fire if further) */
		0,									/* Accuracy */
		1000*65536/60,						/* Firing Rate */
		MARINE_NEAR_FIRE_TIME,				/* Firing Time */
		0,									/* MinimumBurstSize */
		AMMO_10MM_CULW,						/* Ammo profile */
		1,									/* clip_size */
		MSSS_Reload,						/* Reload_Sequence */
		300,								/* TargetCallibrationShift */
		SID_ROCKFIRE,						/* StartSound */
		SID_NOSOUND,						/* LoopSound */
		SID_NOSOUND,						/* EndSound */
		1,									/* Enable Grenades */
		1,									/* UseElevation */
		1,									/* EnableTracker */
		1,									/* ARealMarine */
		0,									/* Android */
	},
	{
		MNPCW_GrenadeLauncher,				/* ID */
		SFX_MUZZLE_FLASH_AMORPHOUS,			/* enum SFX_ID SfxID; */

		Execute_MNS_NewDischargeGL,			/* Func. */
		NULL,								/* Misfire func. */
		Execute_MNS_PanicFireGL,			/* WeaponPanicFireFunction */
		"hnpcmarine",						/* Riffname */
		"marine + grenade launcher",		/* HierarchyName */
		"dum flash",						/* GunflashName */
		"gren stock",						/* ElevationSection */
		"marine with pulse rifle", 			/* HitLocationTableName */
		"Template",							/* TemplateName */
		"gren mag",							/* ClipName */
		9000,								/* MinRange (Don't fire when closer) */
		MARINE_CLOSE_APPROACH_DISTANCE,		/* ForceFireRange (Fire if closer) */
		-1,									/* MaxRange (Don't fire if further) */
		0,									/* Accuracy */
		1000*65536/60,						/* Firing Rate */
		MARINE_NEAR_FIRE_TIME,				/* Firing Time */
		0,									/* MinimumBurstSize */
		AMMO_10MM_CULW,						/* Ammo profile */
		6,									/* clip_size */
		MSSS_Reload,  						/* Reload_Sequence */
		0,									/* TargetCallibrationShift */
		SID_ROCKFIRE,						/* StartSound */
		SID_NOSOUND,						/* LoopSound */
		SID_NOSOUND,						/* EndSound */
		1,									/* Enable Grenades */
		1,									/* UseElevation */
		1,									/* EnableTracker */
		1,									/* ARealMarine */
		0,									/* Android */
	},
	{
		MNPCW_Minigun,						/* ID */
		SFX_MUZZLE_FLASH_AMORPHOUS,			/* enum SFX_ID SfxID; */

		Execute_MNS_DischargeMinigun,		/* Func. */
		NULL,								/* Misfire func. */
		Execute_MNS_PanicFireMinigun,		/* WeaponPanicFireFunction */
		"hnpcmarine",						/* Riffname */
		"Marine with Mini Gun", 			/* HierarchyName */
		"dum flash",						/* GunflashName */
		"mini gun",							/* ElevationSection */
		"marine with pulse rifle", 			/* HitLocationTableName */
		"Template",							/* TemplateName */
		"mini mag",							/* ClipName */
		0,									/* MinRange (Don't fire when closer) */
		MARINE_CLOSE_APPROACH_DISTANCE,		/* ForceFireRange (Fire if closer) */
		-1,									/* MaxRange (Don't fire if further) */
		0,									/* Accuracy */
		100*65536,							/* Firing Rate */
		MARINE_NEAR_FIRE_TIME,				/* Firing Time */
		MINIGUN_MINIMUM_BURST,				/* MinimumBurstSize */
		AMMO_MINIGUN_NPC,						/* Ammo profile */
		500,								/* clip_size */
		MSSS_Reload,						/* Reload_Sequence */
		0,									/* TargetCallibrationShift */
		SID_NOSOUND,						/* StartSound */
		SID_MINIGUN_LOOP,					/* LoopSound */
		SID_MINIGUN_END, 					/* EndSound */
		0,									/* Enable Grenades */
		1,									/* UseElevation */
		1,									/* EnableTracker */
		1,									/* ARealMarine */
		0,									/* Android */
	},
	{
		MNPCW_PistolMarine,					/* ID */
		SFX_MUZZLE_FLASH_AMORPHOUS,			/* enum SFX_ID SfxID; */

		Execute_MNS_DischargePistol,		/* Func. */
		NULL,								/* Misfire func. */
		Execute_MNS_PanicFirePistol,		/* WeaponPanicFireFunction */
		"hnpcmarine",						/* Riffname */
		"PISTOL",			 				/* HierarchyName */
		"dum flash",						/* GunflashName */
		"Rbicep",							/* ElevationSection */
		"marine with pulse rifle", 			/* HitLocationTableName */
		"Template",							/* TemplateName */
		NULL,								/* ClipName */
		0,									/* MinRange (Don't fire when closer) */
		MARINE_CLOSE_APPROACH_DISTANCE,		/* ForceFireRange (Fire if closer) */
		-1,									/* MaxRange (Don't fire if further) */
		30000,	  							/* Accuracy */
		1,									/* Firing Rate */
		MARINE_NEAR_FIRE_TIME,				/* Firing Time */
		0,									/* MinimumBurstSize */
		AMMO_MARINE_PISTOL,					/* Ammo profile */
		12,									/* clip_size */
		MSSS_Reload,						/* Reload_Sequence */
		250,								/* TargetCallibrationShift */
		SID_SHOTGUN,						/* StartSound */
		SID_NOSOUND,						/* LoopSound */
		SID_NOSOUND,						/* EndSound */
		0,									/* Enable Grenades */
		1,									/* UseElevation */
		0,									/* EnableTracker */
		1,									/* ARealMarine */
		0,									/* Android */
	},
	{
		MNPCW_MShotgun,						/* ID */
		SFX_MUZZLE_FLASH_AMORPHOUS,			/* enum SFX_ID SfxID; */

		Execute_MNS_DischargeShotgun,		/* Func. */
		NULL,								/* Misfire func. */
		Execute_MNS_PanicFireShotgun,		/* WeaponPanicFireFunction */
		"hnpc_civvie",						/* Riffname */
		"male_shotgun",		 				/* HierarchyName */
		"flash dummy",						/* GunflashName */
		"shot gun",							/* ElevationSection */
		"male civvie",		 				/* HitLocationTableName */
		"TEMPLATE",							/* TemplateName */
		NULL,								/* ClipName */
		0,									/* MinRange (Don't fire when closer) */
		MARINE_CLOSE_APPROACH_DISTANCE,		/* ForceFireRange (Fire if closer) */
		-1,									/* MaxRange (Don't fire if further) */
		0,									/* Accuracy */
		1,									/* Firing Rate */
		-1,									/* Firing Time */
		0,									/* MinimumBurstSize */
		AMMO_SHOTGUN,						/* Ammo profile */
		8,									/* clip_size */
		MSSS_Reload,						/* Reload_Sequence */
		0,									/* TargetCallibrationShift */
		SID_SHOTGUN,						/* StartSound */
		SID_NOSOUND,						/* LoopSound */
		SID_NOSOUND,						/* EndSound */
		0,									/* Enable Grenades */
		1,									/* UseElevation */
		0,									/* EnableTracker */
		0,									/* ARealMarine */
		0,									/* Android */
	},
	{
		MNPCW_MPistol,						/* ID */
		SFX_MUZZLE_FLASH_AMORPHOUS,			/* enum SFX_ID SfxID; */

		Execute_MNS_DischargePistol,		/* Func. */
		NULL,								/* Misfire func. */
		Execute_MNS_PanicFirePistol,		/* WeaponPanicFireFunction */
		"hnpc_civvie",						/* Riffname */
		"male_pistol",		 				/* HierarchyName */
		"flash dummy",						/* GunflashName */
		"male right bicep",					/* ElevationSection */
		"male civvie",		 				/* HitLocationTableName */
		"TEMPLATE",							/* TemplateName */
		NULL,								/* ClipName */
		0,									/* MinRange (Don't fire when closer) */
		MARINE_CLOSE_APPROACH_DISTANCE,		/* ForceFireRange (Fire if closer) */
		-1,									/* MaxRange (Don't fire if further) */
		10000,	  							/* Accuracy */
		1,									/* Firing Rate */
		MARINE_NEAR_FIRE_TIME,				/* Firing Time */
		0,									/* MinimumBurstSize */
		AMMO_10MM_CULW_NPC,						/* Ammo profile */
		PISTOL_CLIP_SIZE,					/* clip_size */
		MSSS_Reload,						/* Reload_Sequence */
		0,									/* TargetCallibrationShift */
		SID_SHOTGUN,						/* StartSound */
		SID_NOSOUND,						/* LoopSound */
		SID_NOSOUND,						/* EndSound */
		0,									/* Enable Grenades */
		1,									/* UseElevation */
		0,									/* EnableTracker */
		0,									/* ARealMarine */
		0,									/* Android */
	},
	{
		MNPCW_MFlamer,						/* ID */
		SFX_NONE,							/* enum SFX_ID SfxID; */
		Execute_MNS_DischargeFlamethrower,	/* Func. */
		MarineMisfireFlameThrower,			/* Misfire func. */
		Execute_MNS_PanicFireFlamethrower,	/* WeaponPanicFireFunction */
		"hnpc_civvie",						/* Riffname */
		"male_flamer",		 				/* HierarchyName */
		"flash dummy",						/* GunflashName */
		"male right bicep",					/* ElevationSection */
		"male civvie",		 				/* HitLocationTableName */
		"TEMPLATE",							/* TemplateName */
		"flame canaster",					/* ClipName */
		0,									/* MinRange (Don't fire when closer) */
		5000,								/* ForceFireRange (Fire if closer) */
		10000,								/* MaxRange (Don't fire if further) */
		ONE_FIXED,							/* Accuracy */
		200,								/* Firing Rate */
		MARINE_NEAR_FIRE_TIME<<2,			/* Firing Time */
		0,									/* MinimumBurstSize */
		AMMO_FLAMETHROWER,					/* Ammo profile */
		(ONE_FIXED*2),						/* clip_size */
		MSSS_Reload, 						/* Reload_Sequence */
		0,									/* TargetCallibrationShift */
		SID_INCIN_START,					/* StartSound */
		SID_INCIN_LOOP,						/* LoopSound */
		SID_INCIN_END,						/* EndSound */
		0,									/* Enable Grenades */
		1,									/* UseElevation */
		0,									/* EnableTracker */
		0,									/* ARealMarine */
		0,									/* Android */
	},
	{
		MNPCW_MUnarmed,						/* ID */
		SFX_NONE,							/* enum SFX_ID SfxID; */

		NULL,								/* Func. */
		NULL,								/* Misfire func. */
		Execute_MNS_PanicFireUnarmed,		/* WeaponPanicFireFunction */
		"hnpc_civvie", 						/* Riffname */
		"male_unarmed",			 			/* HierarchyName */
		NULL,								/* GunflashName */
		NULL,								/* ElevationSection */
		"male civvie",		 				/* HitLocationTableName */
		"TEMPLATE",							/* TemplateName */
		NULL,								/* ClipName */
		0,									/* MinRange (Don't fire when closer) */
		MARINE_CLOSE_APPROACH_DISTANCE,		/* ForceFireRange (Fire if closer) */
		-1,									/* MaxRange (Don't fire if further) */
		0,									/* Accuracy */
		1,									/* Firing Rate */
		MARINE_NEAR_FIRE_TIME,				/* Firing Time */
		0,									/* MinimumBurstSize */
		AMMO_NONE,							/* Ammo profile */
		-1,									/* clip_size */
		MSSS_Standard,							/* Reload_Sequence */
		0,									/* TargetCallibrationShift */
		SID_NOSOUND,						/* StartSound */
		SID_NOSOUND,						/* LoopSound */
		SID_NOSOUND,						/* EndSound */
		0,									/* Enable Grenades */
		0,									/* UseElevation */
		0,									/* EnableTracker */
		0,									/* ARealMarine */
		0,									/* Android */
	},
	{
		MNPCW_MMolotov,						/* ID */
		SFX_NONE,							/* enum SFX_ID SfxID; */

		Execute_MNS_ThrowMolotov,			/* Func. */
		NULL,								/* Misfire func. */
		Execute_MNS_NullPanicFire,			/* WeaponPanicFireFunction */
		"hnpc_civvie",						/* Riffname */
		"male_bottle", 		 				/* HierarchyName */
		"bottle",							/* GunflashName */
		NULL,								/* ElevationSection */
		"male civvie",		 				/* HitLocationTableName */
		"TEMPLATE",							/* TemplateName */
		NULL,								/* ClipName */
		0,									/* MinRange (Don't fire when closer) */
		MARINE_CLOSE_APPROACH_DISTANCE,		/* ForceFireRange (Fire if closer) */
		10000,								/* MaxRange (Don't fire if further) */
		-10000,								/* Accuracy */
		1,									/* Firing Rate */
		MARINE_NEAR_FIRE_TIME,				/* Firing Time */
		0,									/* MinimumBurstSize */
		AMMO_10MM_CULW,						/* Ammo profile */
		-1,									/* clip_size */
		MSSS_Standard,						/* Reload_Sequence */
		0,									/* TargetCallibrationShift */
		SID_NOSOUND,						/* StartSound */
		SID_NOSOUND,						/* LoopSound */
		SID_NOSOUND,						/* EndSound */
		0,									/* Enable Grenades */
		0,									/* UseElevation */
		0,									/* EnableTracker */
		0,									/* ARealMarine */
		0,									/* Android */
	},
	{
		MNPCW_Android,						/* ID */
		SFX_MUZZLE_FLASH_AMORPHOUS,			/* enum SFX_ID SfxID; */

		Execute_MNS_DischargeShotgun,		/* Func. */
		NULL,								/* Misfire func. */
		Execute_MNS_PanicFireShotgun,		/* WeaponPanicFireFunction */
		"hnpc_civvie",						/* Riffname */
		"Android shotgun",	 				/* HierarchyName */
		"flash dummy",						/* GunflashName */
		"shot gun",							/* ElevationSection */
		"male civvie",		 				/* HitLocationTableName */
		"Android template",					/* TemplateName */
		NULL,								/* ClipName */
		0,									/* MinRange (Don't fire when closer) */
		MARINE_CLOSE_APPROACH_DISTANCE,		/* ForceFireRange (Fire if closer) */
		-1,									/* MaxRange (Don't fire if further) */
		0,									/* Accuracy */
		1,									/* Firing Rate */
		-1,									/* Firing Time */
		0,									/* MinimumBurstSize */
		AMMO_SHOTGUN,						/* Ammo profile */
		8,									/* clip_size */
		MSSS_Reload,						/* Reload_Sequence */
		0,									/* TargetCallibrationShift */
		SID_SHOTGUN,						/* StartSound */
		SID_NOSOUND,						/* LoopSound */
		SID_NOSOUND,						/* EndSound */
		0,									/* Enable Grenades */
		1,									/* UseElevation */
		0,									/* EnableTracker */
		0,									/* ARealMarine */
		1,									/* Android */
	},
	{
		MNPCW_AndroidSpecial,				/* ID */
		SFX_MUZZLE_FLASH_AMORPHOUS,			/* enum SFX_ID SfxID; */

		Execute_MNS_DischargeShotgun,		/* Func. */
		NULL,								/* Misfire func. */
		Execute_MNS_PanicFireShotgun,		/* WeaponPanicFireFunction */
		"hnpc_civvie",						/* Riffname */
		"Android Shotgun Special",			/* HierarchyName */
		"flash dummy",						/* GunflashName */
		"male right bicep",					/* ElevationSection */
		"male civvie",		 				/* HitLocationTableName */
		"Android template",					/* TemplateName */
		NULL,								/* ClipName */
		0,									/* MinRange (Don't fire when closer) */
		MARINE_CLOSE_APPROACH_DISTANCE,		/* ForceFireRange (Fire if closer) */
		-1,									/* MaxRange (Don't fire if further) */
		0,									/* Accuracy */
		1,									/* Firing Rate */
		-1,									/* Firing Time */
		0,									/* MinimumBurstSize */
		AMMO_SHOTGUN,						/* Ammo profile */
		8,									/* clip_size */
		MSSS_Reload,						/* Reload_Sequence */
		0,									/* TargetCallibrationShift */
		SID_SHOTGUN,						/* StartSound */
		SID_NOSOUND,						/* LoopSound */
		SID_NOSOUND,						/* EndSound */
		0,									/* Enable Grenades */
		1,									/* UseElevation */
		0,									/* EnableTracker */
		0,									/* ARealMarine */
		1,									/* Android */
	},
	{
		MNPCW_Android_Pistol_Special,		/* ID */
		SFX_MUZZLE_FLASH_AMORPHOUS,			/* enum SFX_ID SfxID; */

		Execute_MNS_DischargePistol,		/* Func. */
		NULL,								/* Misfire func. */
		Execute_MNS_PanicFirePistol,		/* WeaponPanicFireFunction */
		"hnpc_civvie",						/* Riffname */
		"Android Pistol Special",			/* HierarchyName */
		"flash dummy",						/* GunflashName */
		"male right bicep",					/* ElevationSection */
		"male civvie",		 				/* HitLocationTableName */
		"Android template",					/* TemplateName */
		NULL,								/* ClipName */
		0,									/* MinRange (Don't fire when closer) */
		MARINE_CLOSE_APPROACH_DISTANCE,		/* ForceFireRange (Fire if closer) */
		-1,									/* MaxRange (Don't fire if further) */
		10000,	  							/* Accuracy */
		1,									/* Firing Rate */
		MARINE_NEAR_FIRE_TIME,				/* Firing Time */
		0,									/* MinimumBurstSize */
		AMMO_10MM_CULW_NPC,						/* Ammo profile */
		PISTOL_CLIP_SIZE,					/* clip_size */
		MSSS_Reload,						/* Reload_Sequence */
		0,									/* TargetCallibrationShift */
		SID_SHOTGUN,						/* StartSound */
		SID_NOSOUND,						/* LoopSound */
		SID_NOSOUND,						/* EndSound */
		0,									/* Enable Grenades */
		1,									/* UseElevation */
		0,									/* EnableTracker */
		0,									/* ARealMarine */
		1,									/* Android */
	},
	{
		MNPCW_TwoPistols,					/* ID */
		SFX_MUZZLE_FLASH_AMORPHOUS,			/* enum SFX_ID SfxID; */

		Execute_MNS_DischargeTwoPistols,	/* Func. */
		NULL,								/* Misfire func. */
		Execute_MNS_PanicFirePistol,		/* WeaponPanicFireFunction */
		"hnpcmarine",						/* Riffname */
		"Two Pistol",		 				/* HierarchyName */
		"dum flash",						/* GunflashName */
		"Rbicep",							/* ElevationSection */
		"marine with pulse rifle", 			/* HitLocationTableName */
		"Template",							/* TemplateName */
		NULL,								/* ClipName */
		0,									/* MinRange (Don't fire when closer) */
		MARINE_CLOSE_APPROACH_DISTANCE,		/* ForceFireRange (Fire if closer) */
		-1,									/* MaxRange (Don't fire if further) */
		30000,	  							/* Accuracy */
		12,									/* Firing Rate */
		(MARINE_NEAR_FIRE_TIME>>2),			/* Firing Time */
		0,									/* MinimumBurstSize */
		AMMO_MARINE_PISTOL,					/* Ammo profile */
		24,									/* clip_size */
		MSSS_Reload,						/* Reload_Sequence */
		250,								/* TargetCallibrationShift */
		SID_SHOTGUN,						/* StartSound */
		SID_NOSOUND,						/* LoopSound */
		SID_NOSOUND,						/* EndSound */
		0,									/* Enable Grenades */
		1,									/* UseElevation */
		0,									/* EnableTracker */
		1,									/* ARealMarine */
		0,									/* Android */
	},
	{
		MNPCW_Skeeter,						/* ID */
		SFX_MUZZLE_FLASH_SKEETER,			/* enum SFX_ID SfxID; */

		Execute_MNS_DischargeSkeeter,		/* Func. */
		NULL,								/* Misfire func. */
		Execute_MNS_NullPanicFire,			/* WeaponPanicFireFunction */
		"hnpcmarine",						/* Riffname */
		"skeeter",							/* HierarchyName */
		"dum flash",						/* GunflashName */
		"Skeeter Tube",						/* ElevationSection */
		"marine with pulse rifle", 			/* HitLocationTableName */
		"Template",							/* TemplateName */
		"Skeeter",							/* ClipName */
		5000,								/* MinRange (Don't fire when closer) */
		MARINE_CLOSE_APPROACH_DISTANCE,		/* ForceFireRange (Fire if closer) */
		-1,									/* MaxRange (Don't fire if further) */
		0,									/* Accuracy */
		ONE_FIXED,							/* Firing Rate */
		1625*65536/2000,					/* Firing Time */
		0,									/* MinimumBurstSize */
		AMMO_10MM_CULW,						/* Ammo profile */
		1,									/* clip_size */
		MSSS_Reload,						/* Reload_Sequence */
		300,								/* TargetCallibrationShift */
		SID_ED_SKEETERCHARGE,				/* StartSound */
		SID_NOSOUND,						/* LoopSound */
		SID_ED_SKEETERLAUNCH,				/* EndSound */
		1,									/* Enable Grenades */
		1,									/* UseElevation */
		1,									/* EnableTracker */
		1,									/* ARealMarine */
		0,									/* Android */
	},
	{
		MNPCW_Scientist_A,					/* ID */
		SFX_NONE,							/* enum SFX_ID SfxID; */

		NULL,								/* Func. */
		NULL,								/* Misfire func. */
		Execute_MNS_NullPanicFire,			/* WeaponPanicFireFunction */
		"scientist",						/* Riffname */
		"clip",		 		 				/* HierarchyName */
		"clip board",						/* GunflashName */
		NULL,								/* ElevationSection */
		"bub with molotov", 				/* HitLocationTableName */
		"Template",							/* TemplateName */
		NULL,								/* ClipName */
		0,									/* MinRange (Don't fire when closer) */
		MARINE_CLOSE_APPROACH_DISTANCE,		/* ForceFireRange (Fire if closer) */
		10000,								/* MaxRange (Don't fire if further) */
		-10000,								/* Accuracy */
		1,									/* Firing Rate */
		MARINE_NEAR_FIRE_TIME,				/* Firing Time */
		0,									/* MinimumBurstSize */
		AMMO_10MM_CULW,						/* Ammo profile */
		-1,									/* clip_size */
		MSSS_Standard,							/* Reload_Sequence */
		0,									/* TargetCallibrationShift */
		SID_NOSOUND,						/* StartSound */
		SID_NOSOUND,						/* LoopSound */
		SID_NOSOUND,						/* EndSound */
		0,									/* Enable Grenades */
		0,									/* UseElevation */
		0,									/* EnableTracker */
		0,									/* ARealMarine */
		0,									/* Android */
	},
	{
		MNPCW_Scientist_B,					/* ID */
		SFX_NONE,							/* enum SFX_ID SfxID; */

		NULL,								/* Func. */
		NULL,								/* Misfire func. */
		Execute_MNS_NullPanicFire,			/* WeaponPanicFireFunction */
		"scientist",						/* Riffname */
		"testtube",	  		 				/* HierarchyName */
		"test tube",						/* GunflashName */
		NULL,								/* ElevationSection */
		"bub with molotov", 				/* HitLocationTableName */
		"Template",							/* TemplateName */
		NULL,								/* ClipName */
		0,									/* MinRange (Don't fire when closer) */
		MARINE_CLOSE_APPROACH_DISTANCE,		/* ForceFireRange (Fire if closer) */
		10000,								/* MaxRange (Don't fire if further) */
		-10000,								/* Accuracy */
		1,									/* Firing Rate */
		MARINE_NEAR_FIRE_TIME,				/* Firing Time */
		0,									/* MinimumBurstSize */
		AMMO_10MM_CULW,						/* Ammo profile */
		-1,									/* clip_size */
		MSSS_Standard,							/* Reload_Sequence */
		0,									/* TargetCallibrationShift */
		SID_NOSOUND,						/* StartSound */
		SID_NOSOUND,						/* LoopSound */
		SID_NOSOUND,						/* EndSound */
		0,									/* Enable Grenades */
		0,									/* UseElevation */
		0,									/* EnableTracker */
		0,									/* ARealMarine */
		0,									/* Android */
	},
	{
		MNPCW_End,
		SFX_NONE,
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		0,
		0,
		0,
		0,
		0,
		0,
		0,
		MAX_NO_OF_AMMO_TEMPLATES,
		-1,
		MSSS_Standard,
		0,
		SID_NOSOUND,
		SID_NOSOUND,
		SID_NOSOUND,
		0,
		0,
		0,
		0,
		0,
	},
};

// Where each pellet of a marine's shotgun goes, as offsets in the muzzle section's own space: one straight ahead and four a little to either side, 400 units out. A vz of 0 or less ends the list.
VECTORCH ShotgunBlast[] = {
	{0,0,400,},
	{100,0,400,},
	{-100,0,400,},
	{50,0,400,},
	{-50,0,400,},
	{-1,-1,-1,},
};

// The marines' shared state: how alarmed they are and where, how many are answering, how nervous the squad is, and the morale it adds or takes from each marine every frame. Reset when a level starts (InitSquad) and kept up each frame (DoSquad).
SQUAD_COMMAND_STATE NpcSquad;
// A debugging switch the in-game console can set: when it is not 0 the squad's state and each marine's suspicion are written to the debugging text every frame.
int ShowSquadState=0;
// A debugging switch the in-game console can set: when it is not 0 the drawn marines write their name and suspicion to the debugging text every frame.
int ShowNearSquad=0;
// Defined in the engine: the number of the scene that is loaded.
extern SCENE Global_Scene;
// The modules of the scene that is loaded, which Console_ZoneAlert looks a module up in by its number.
static MODULE **Global_ModuleArrayPtr;
// Defined in the engine: how many modules the scene has.
extern int ModuleArraySize;
// The room Console_ZoneAlert writes its screen message in.
static char tempstring[256];
// The sound a marine's motion tracker makes this frame: 1 is a click, 2 is a wheep, 0 is none. Cleared and set again as each marine is run, and played for the drawn ones at the end of MarineBehaviour.
static int tracker_noise;

// ForceCaps: Turns every lower case letter of the text input into a capital, in place.
void ForceCaps(char *input) {
	char *p;
	p=input;
	while (*p!=0) {
		if ( (*p>=97) && (*p<=122) ) {
			/* Force Caps */
			*p-=32;
		}
		p++;
	}
}

/* Squad functions, CDF 27/5/98 */

// InitSquad: Puts the marines' shared state (NpcSquad) back to calm: no alert, no suspicion, no one answering, no morale to add or take.
void InitSquad(void)
{
	/* Maybe level specific later? */

	NpcSquad.alertStatus=0;
	NpcSquad.responseLevel=0;
	NpcSquad.alertZone = NULL;
	NpcSquad.alertPriority=0;

	NpcSquad.Squad_Suspicion=0;
	NpcSquad.squad_suspect_point.vx=0;
	NpcSquad.squad_suspect_point.vy=0;
	NpcSquad.squad_suspect_point.vz=0;

	NpcSquad.RespondingMarines=0;
	NpcSquad.Alt_RespondingMarines=0;

	NpcSquad.NearUnpanickedMarines=0;
	NpcSquad.Alt_NearUnpanickedMarines=0;

	NpcSquad.NearPanickedMarines=0;
	NpcSquad.Alt_NearPanickedMarines=0;

	NpcSquad.NearBurningMarines=0;
	NpcSquad.Alt_NearBurningMarines=0;

	NpcSquad.Squad_Delta_Morale=0;
	NpcSquad.Nextframe_Squad_Delta_Morale=0;
}

// DoSquad: Keeps the marines' shared state up for one frame: keeps the alert zone in view (MaintainMarineTargetZone), counts the squad's suspicion down, makes the counts that were gathered during the last frame the current ones, and works out the morale to add or take next frame (marines who are calm give it, panicked and burning ones take it, and in terror mode everyone loses it). It prints the state when ShowSquadState is on.
void DoSquad(void)
{

	/* Maintain squad level stuff. */
	if (NpcSquad.alertZone != NULL)
	{
		MaintainMarineTargetZone(NpcSquad.alertZone);
	}

	/* Maintain squad suspicion. */
	if (NpcSquad.Squad_Suspicion>0)
	{
		NpcSquad.Squad_Suspicion-=NormalFrameTime;
		if (NpcSquad.Squad_Suspicion<0)
		{
			NpcSquad.Squad_Suspicion=0;
		}
	}

	/* Maintain stats. */
	NpcSquad.RespondingMarines=NpcSquad.Alt_RespondingMarines;
	NpcSquad.Alt_RespondingMarines=0;

	NpcSquad.NearUnpanickedMarines=NpcSquad.Alt_NearUnpanickedMarines;
	NpcSquad.Alt_NearUnpanickedMarines=0;

	NpcSquad.NearPanickedMarines=NpcSquad.Alt_NearPanickedMarines;
	NpcSquad.Alt_NearPanickedMarines=0;

	NpcSquad.NearBurningMarines=NpcSquad.Alt_NearBurningMarines;
	NpcSquad.Alt_NearBurningMarines=0;

	NpcSquad.Squad_Delta_Morale=NpcSquad.Nextframe_Squad_Delta_Morale;
	NpcSquad.Nextframe_Squad_Delta_Morale=0;

	/* Update morale. */
	NpcSquad.Nextframe_Squad_Delta_Morale+=MUL_FIXED(NormalFrameTime,(NpcSquad.NearUnpanickedMarines*50));
	NpcSquad.Nextframe_Squad_Delta_Morale-=MUL_FIXED(NormalFrameTime,(NpcSquad.NearPanickedMarines*1000));
	NpcSquad.Nextframe_Squad_Delta_Morale-=MUL_FIXED(NormalFrameTime,(NpcSquad.NearBurningMarines*3000));

	if (TERROR_MODE) {
		NpcSquad.Nextframe_Squad_Delta_Morale=-100000000;
	}

	/* Status display. */
	if (ShowSquadState)
	{
		PrintDebuggingText("Marine Alert Status = %d\n",NpcSquad.alertStatus);
		PrintDebuggingText("Marine Alert Priority = %d\n",NpcSquad.alertPriority);
		PrintDebuggingText("Responding Marines = %d\n",NpcSquad.RespondingMarines);
		PrintDebuggingText("NearPanicked Marines = %d\n",NpcSquad.NearPanickedMarines);
		PrintDebuggingText("NearUnpanicked Marines = %d\n",NpcSquad.NearUnpanickedMarines);
		PrintDebuggingText("NearBurning Marines = %d\n",NpcSquad.NearBurningMarines);
		PrintDebuggingText("Marine Outstanding Response Level = %d\n",NpcSquad.responseLevel);
		if (NpcSquad.alertZone==NULL)
		{
			PrintDebuggingText("Marine Alert Zone = NULL\n");
		}
		else
		{
			MODULE *sampleModule;

			sampleModule=*(NpcSquad.alertZone->m_module_ptrs);
			if (sampleModule==NULL)
			{
				PrintDebuggingText("Marine Alert Zone = Totally Farped! %d\n",NpcSquad.alertZone->m_index);
			} else
			{
				PrintDebuggingText("Marine Alert Zone = %d, '%s'\n",sampleModule->m_index,sampleModule->name);
			}
		}
		PrintDebuggingText("Squad Suspicion = %d\n",NpcSquad.Squad_Suspicion);
		PrintDebuggingText("Squad Suspect Point = %d %d %d\n",NpcSquad.squad_suspect_point.vx,
			NpcSquad.squad_suspect_point.vy,NpcSquad.squad_suspect_point.vz);
	}

	/* And now just for me... :-) */
	PrintSpottedNumber();
}

// ZoneAlert: Raises the alarm in the zone targetModule. An alarm of a lower level than the one that is already set is ignored. Otherwise the zone and level are kept, and the number of marines that should answer is worked out from the alert (1, 3 or 5 for status 1, 2 or 3); if fewer than that are answering, the difference is put in NpcSquad.responseLevel.
void ZoneAlert(int level, AIMODULE *targetModule)
{

	int idealResponse;
	/* Bad stuff is going down. */

	/* Switch to this one if it has a higher level than the current priority. */

	if (level<NpcSquad.alertPriority)
	{
		/* Don't bother me with trifles! */
		return;
	}

	if (level>=NpcSquad.alertStatus)
	{
		NpcSquad.alertStatus=level;
	}

	NpcSquad.alertPriority=level;
	NpcSquad.alertZone=targetModule;
	switch (NpcSquad.alertStatus)
	{
		case 0:
			/* Can this ever happen? */
			idealResponse=1;
			break;
		case 1:
			idealResponse=1;
			break;
		case 2:
			idealResponse=3;
			break;
		case 3:
			idealResponse=5;
			break;
		default:
			idealResponse=1;
			break;
	}

	if (NpcSquad.RespondingMarines<idealResponse)
	{
		NpcSquad.responseLevel=(idealResponse-NpcSquad.RespondingMarines);
	}
}

// PointAlert: Raises the alarm where point is: the squad becomes suspicious of that point (unless it already is), and, when the point is in a module, ZoneAlert is called for that module's zone.
void PointAlert(int level, VECTORCH *point)
{

	MODULE *alertModule;

	alertModule=ModuleFromPosition(point,playerPherModule);

	if (NpcSquad.Squad_Suspicion!=SQUAD_PARANOIA_TIME)
	{
		NpcSquad.Squad_Suspicion=SQUAD_PARANOIA_TIME;
		NpcSquad.squad_suspect_point=*point;
	}

	if (alertModule==NULL)
	{
		return;
	}

	ZoneAlert(level,alertModule->m_aimodule);
}

// DeprioritiseAlert: Lets the alarm in aimodule be replaced: if it is the squad's present alert zone, its priority goes back to 0.
void DeprioritiseAlert(AIMODULE *aimodule)
{
	/* Parameterised, to make sure we're doing it right. */

	if (aimodule==NpcSquad.alertZone)
	{
		NpcSquad.alertPriority=0;
	}
}

// Console_ZoneAlert: The in-game console's command that raises a level 3 alarm in the module with the number input; a number of 0 or less, or past the end of the list, means the module the player is in. A message on the screen names the module, or says there is none.
void Console_ZoneAlert(int input)
{

	MODULE *target;
	SCENEMODULE *smptr;

	smptr = Global_ModulePtr[Global_Scene];
	Global_ModuleArrayPtr = smptr->sm_marray;

	// The number typed names a module; 0, or one past the level's, means the player's own. (Fixed 2026-11-26 for the AvP
	// port: a number below 0 was read as a place before the start of the module list, and the player's module is none while the player is
	// between modules, so both read through a pointer to nothing.) A number below 1 means the player's own too, and with no module to name,
	// nothing is alerted.
	if ((input<=0)||(input>=ModuleArraySize))
	{
		target=playerPherModule;
	}
	else
	{
		target=Global_ModuleArrayPtr[input];
	}

	if (!target)
	{
		NewOnScreenMessage("NO MODULE TO ALERT: THE PLAYER IS IN NONE");
		return;
	}

	// A module's name comes from the level file, so the line is held to the room tempstring has, and always ends. (Added 2026-11-14 for the AvP port;
	// it was a sprintf with no limit.)
	_snprintf(tempstring,sizeof(tempstring)-1,"NEW ZONE ALERT IN %d, '%s'\n",target->m_index,target->name);
	tempstring[sizeof(tempstring)-1]=0;
	ForceCaps(tempstring);
	NewOnScreenMessage(tempstring);

	ZoneAlert(3,target->m_aimodule);
}

/* Interface function - 15/12/97 */

// A level or save file named something no NPC can have. What happens instead is in the words, and the log keeps them, so a
// damaged or hostile file can be found.
static void NoteRefusedFromAFile(char const *why)
{
	LogString(std::string("npc: refused: ") + why);
}

// GetThisNPCMarineWeapon: Gives the row of NPC_Marine_Weapons for this_id, or 0 if no row has it.
MARINE_WEAPON_DATA *GetThisNPCMarineWeapon(MARINE_NPC_WEAPONS this_id)
{
	int a;

	a=0;
	while (NPC_Marine_Weapons[a].id!=MNPCW_End)
	{
		if (NPC_Marine_Weapons[a].id==this_id)
		{
			return(&NPC_Marine_Weapons[a]);
		}
		a++;
	}

	return(NULL);
}

// GetThisManAWeapon: Picks a weapon at random for a marine that has not been given one: smartgun 1 time in 8, flamethrower about 5 in 24, pulse rifle 1 in 3, otherwise shotgun. If the model for the weapon can't be found in the library, he gets the pulse rifle.
MARINE_NPC_WEAPONS GetThisManAWeapon(void)
{

	int a;
	MARINE_NPC_WEAPONS thisweap;

	a=FastRandom()&65535;

	if (a<(ONE_FIXED>>3))
	{
		/* 1/8: Smartgun. */
		thisweap=(MNPCW_Smartgun);
	}
	else if (a<(ONE_FIXED/3))
	{
		/* 5/24: Flamethrower. */
		thisweap=(MNPCW_Flamethrower);
	}
	else if (a<((2*ONE_FIXED)/3))
	{
		thisweap=(MNPCW_PulseRifle);
		//thisweap=(MNPCW_SADAR);
	}
	else
	{
		thisweap=(MNPCW_MShotgun);
	}

	/* Check... */
	{
		MARINE_WEAPON_DATA *tempweap;
		SECTION *root_section;

		tempweap=GetThisNPCMarineWeapon(thisweap);
		root_section=GetNamedHierarchyFromLibrary(tempweap->Riffname,tempweap->HierarchyName);
		if (!root_section) {
			thisweap=MNPCW_PulseRifle;
		}
	}

	return(thisweap);
}

// ChangeToAlternateAccoutrementSet: Gives a marine or civilian a look from the collection of looks in his model's file: the one numbered index (or one the level allows, when it is 0). It sets whether he is female and his voice, and swaps the shapes of the sections that look different (and their textures). Nothing happens if the file has no such look.
void ChangeToAlternateAccoutrementSet(STRATEGYBLOCK *sbPtr, int index) {

	HIERARCHY_VARIANT_DATA* variant_data;
	HIERARCHY_SHAPE_REPLACEMENT* replacement_array;
	MARINE_STATUS_BLOCK *marineStatusPointer;
	int a;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
    LOCALASSERT(marineStatusPointer);

	variant_data=GetHierarchyAlternateShapeSetCollectionFromLibrary(marineStatusPointer->My_Weapon->Riffname,index);

	if (variant_data==NULL) {
		return;
	}

	/* A joiner's ghost of him is told this, so that he looks the same on every machine. */
	marineStatusPointer->ClothesSet=GetHierarchyAlternateShapeSetCollectionNumber(marineStatusPointer->My_Weapon->Riffname, variant_data);

	marineStatusPointer->Female=variant_data->female;
	marineStatusPointer->Voice=variant_data->voice;

	replacement_array=(HIERARCHY_SHAPE_REPLACEMENT*)variant_data->replacements;

	if (replacement_array==NULL) {
		return;
	}


	a=0;

	while (replacement_array[a].replaced_section_name!=NULL) {
		SECTION_DATA *target_section;

		target_section=GetThisSectionData(marineStatusPointer->HModelController.section_data,
			replacement_array[a].replaced_section_name);
		if (target_section) {
			target_section->Shape=replacement_array[a].replacement_shape;
			#if 1
			target_section->ShapeNum=replacement_array[a].replacement_shape_index;
			#endif
			target_section->replacement_id = replacement_array[a].replacement_id;

			Setup_Texture_Animation_For_Section(target_section);

		}
		a++;
	}

}

// ChangeToAlternateShapeSet: Swaps the shapes of the sections of a marine that the set called setname in his model's file replaces, and their textures. Nothing happens if the file has no such set.
void ChangeToAlternateShapeSet(STRATEGYBLOCK *sbPtr, char *setname) {

	HIERARCHY_SHAPE_REPLACEMENT* replacement_array;
	MARINE_STATUS_BLOCK *marineStatusPointer;
	int a;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
    LOCALASSERT(marineStatusPointer);

	replacement_array=GetHierarchyAlternateShapeSetFromLibrary(marineStatusPointer->My_Weapon->Riffname,setname);

	if (replacement_array==NULL) {
		return;
	}

	a=0;

	while (replacement_array[a].replaced_section_name!=NULL) {
		SECTION_DATA *target_section;

		target_section=GetThisSectionData(marineStatusPointer->HModelController.section_data,
			replacement_array[a].replaced_section_name);
		if (target_section) {
			target_section->Shape=replacement_array[a].replacement_shape;
			#if 1
			target_section->ShapeNum=replacement_array[a].replacement_shape_index;
			#endif

			Setup_Texture_Animation_For_Section(target_section);
		}
		a++;
	}
}

/* CDF 3/4/98 */

// CastMarineBot: The in-game console's command that makes a marine with this weapon number 2000 units in front of the player. In a network game it makes none and the screen says so.
void CastMarineBot(int weapon) {

	#define BOTRANGE 2000

	VECTORCH position;

	if (AvP.Network!=I_No_Network) {
		NewOnScreenMessage("NO MARINEBOTS IN MULTIPLAYER MODE");
		return;
	}

	position=Player->ObStrategyBlock->DynPtr->Position;
	position.vx+=MUL_FIXED(Player->ObStrategyBlock->DynPtr->OrientMat.mat31,BOTRANGE);
	position.vy+=MUL_FIXED(Player->ObStrategyBlock->DynPtr->OrientMat.mat32,BOTRANGE);
	position.vz+=MUL_FIXED(Player->ObStrategyBlock->DynPtr->OrientMat.mat33,BOTRANGE);

	if (CreateMarineBot(&position, weapon))
	{
		NewOnScreenMessage("MARINEBOT CREATED");
	}

}

// Gives back the new marine, or nothing if he couldn't be made.
STRATEGYBLOCK *CreateMarineBot(VECTORCH *Position, int weapon)
{
	STRATEGYBLOCK* sbPtr;

	/* create and initialise a strategy block */
	sbPtr = CreateActiveStrategyBlock();
	if(!sbPtr) {
		NewOnScreenMessage("FAILED TO CREATE BOT: SB CREATION FAILURE");
		return NULL; /* failure */
	}
	InitialiseSBValues(sbPtr);

	sbPtr->I_SBtype = I_BehaviourMarine;

	AssignNewSBName(sbPtr);

	/* create, initialise and attach a dynamics block */
	sbPtr->DynPtr = AllocateDynamicsBlock(DYNAMICS_TEMPLATE_SPRITE_NPC);
	if(sbPtr->DynPtr)
	{
		EULER zeroEuler = {0,0,0};
		DYNAMICSBLOCK *dynPtr = sbPtr->DynPtr;
		GLOBALASSERT(dynPtr);
      	dynPtr->PrevPosition = dynPtr->Position = *Position;
		dynPtr->OrientEuler = zeroEuler;
		CreateEulerMatrix(&dynPtr->OrientEuler, &dynPtr->OrientMat);
		TransposeMatrixCH(&dynPtr->OrientMat);
	}
	else
	{
		/* dynamics block allocation failed... */
		RemoveBehaviourStrategy(sbPtr);
		NewOnScreenMessage("FAILED TO CREATE BOT: DYNBLOCK CREATION FAILURE");
		return NULL;
	}

	sbPtr->shapeIndex = 0;

	sbPtr->maintainVisibility = 1;
	sbPtr->containingModule = ModuleFromPosition(&(sbPtr->DynPtr->Position), (MODULE*)0);

	/* create, initialise and attach a marine data block */
	sbPtr->SBdataptr = (void *)AllocateMem(sizeof(MARINE_STATUS_BLOCK));
	if(sbPtr->SBdataptr)
	{
		SECTION *root_section;
		MARINE_STATUS_BLOCK *marineStatus = (MARINE_STATUS_BLOCK *)sbPtr->SBdataptr;

		// New memory holds whatever was there before, and nothing else sets this: his lamp starts off
		marineStatus->lampOn = 0;
		marineStatus->lampDecideIn = 0;
		marineStatus->lampLightTimes = 0;
		GLOBALASSERT(marineStatus);

		NPC_InitMovementData(&(marineStatus->moveData));
		NPC_InitWanderData(&(marineStatus->wanderData));
     	marineStatus->health = MARINE_STARTING_HEALTH;
   		sbPtr->integrity = marineStatus->health;
		marineStatus->volleySize = 0;

		marineStatus->primaryWeaponDamage = MARINE_WEAPON_DAMAGE;
		marineStatus->stateTimer = MARINE_FAR_MOVE_TIME;
		marineStatus->weaponTarget.vx = marineStatus->weaponTarget.vy = marineStatus->weaponTarget.vz = 0;
		marineStatus->myGunFlash = (DISPLAYBLOCK *)0;
		marineStatus->soundHandle = SOUND_NOACTIVEINDEX;
		marineStatus->soundHandle2 = SOUND_NOACTIVEINDEX;

		marineStatus->obstruction.environment=0;
		marineStatus->obstruction.destructableObject=0;
		marineStatus->obstruction.otherCharacter=0;
		marineStatus->obstruction.anySingleObstruction=0;

		Initialise_AvoidanceManager(sbPtr,&marineStatus->avoidanceManager);
		InitWaypointManager(&marineStatus->waypointManager);

		marineStatus->IAmCrouched = 0;
		marineStatus->lastroundhit=0;
		marineStatus->lasthitsection=NULL;

		marineStatus->weapon_variable=0;
		marineStatus->weapon_variable2=0;

		marineStatus->Skill=Marine_Skill;
		marineStatus->Courage=ONE_FIXED;

		marineStatus->FiringAnim=0;
		marineStatus->SpotFlag=0;

		//a generated marine won't have a death target
		{
			int i;
			for(i=0;i<SB_NAME_LENGTH;i++) marineStatus->death_target_ID[i] =0;
			marineStatus->death_target_request=0;
			marineStatus->death_target_sbptr=0;
		}

		//this marine wasn't produced by a generator
		marineStatus->generator_sbptr=0;


		marineStatus->Target=NULL; //Player->ObStrategyBlock;
		if ( (weapon<=0)||(weapon>(int)MNPCW_End)) {
			marineStatus->My_Weapon=GetThisNPCMarineWeapon(GetThisManAWeapon());
		} else {
			#if (TWO_PISTOL_GUY==0)
			if (weapon>=MNPCW_TwoPistols) {
				marineStatus->My_Weapon=GetThisNPCMarineWeapon(GetThisManAWeapon());
			} else {
				marineStatus->My_Weapon=GetThisNPCMarineWeapon(weapon-1);
			}
			#else
			marineStatus->My_Weapon = GetThisNPCMarineWeapon(static_cast<enum marine_npc_weapons>(weapon-1));
			#endif
		}

		/* Initialise marine's stats */
		{
			NPC_DATA *NpcData;

			if (marineStatus->My_Weapon->Android) {
				NpcData=GetThisNpcData(I_NPC_Android);
			} else if (marineStatus->My_Weapon->ARealMarine) {
				NpcData=GetThisNpcData(I_NPC_Marine);
			} else {
				NpcData=GetThisNpcData(I_NPC_Civilian);
			}
			LOCALASSERT(NpcData);
			sbPtr->SBDamageBlock.Health=NpcData->StartingStats.Health<<ONE_FIXED_SHIFT;
			sbPtr->SBDamageBlock.Armour=NpcData->StartingStats.Armour<<ONE_FIXED_SHIFT;
			sbPtr->SBDamageBlock.SB_H_flags=NpcData->StartingStats.SB_H_flags;
		}

		{
			const MOVEMENT_DATA *movementData;

			marineStatus->speedConstant=(ONE_FIXED-8192)+(FastRandom()&16383);
			marineStatus->accelerationConstant=(ONE_FIXED-8192)+(FastRandom()&16383);

			if (marineStatus->My_Weapon->ARealMarine) {
				movementData=GetThisMovementData(MDI_Marine_Combat);
			} else {
				movementData=GetThisMovementData(MDI_Civilian_Combat);
			}
			GLOBALASSERT(movementData);
			marineStatus->nearSpeed = MUL_FIXED(movementData->maxSpeed,marineStatus->speedConstant);
			marineStatus->acceleration = MUL_FIXED(movementData->acceleration,marineStatus->accelerationConstant);
		}
		COPY_NAME(marineStatus->Target_SBname,Null_Name);
		marineStatus->lastmodule=NULL;
		marineStatus->destinationmodule=NULL;
		marineStatus->missionmodule=NULL;
		marineStatus->fearmodule=NULL;
		marineStatus->my_facing_point=sbPtr->DynPtr->Position;
		marineStatus->path=-1;
		marineStatus->stepnumber=-1;
		marineStatus->sawlastframe=0;
		marineStatus->gotapoint=0;
		marineStatus->lastframe_fallingspeed=0;
		marineStatus->suspicious=0;
		marineStatus->previous_suspicion=0;
		marineStatus->using_squad_suspicion=0;
		marineStatus->suspect_point.vx=0;
		marineStatus->suspect_point.vy=0;
		marineStatus->suspect_point.vz=0;
		marineStatus->internalState=0;
		#if MOTIONTRACKERS
		if (marineStatus->My_Weapon->EnableTracker) {
			if ((FastRandom()&65535)<(ONE_FIXED>>2)) {
				marineStatus->mtracker_timer=FastRandom()&65535;
			} else {
				marineStatus->mtracker_timer=-1;
			}
		} else {
			marineStatus->mtracker_timer=-1;
		}
		#else
		marineStatus->mtracker_timer=-1;
		#endif
		marineStatus->GibbFactor=0;
		marineStatus->Wounds=0;

		marineStatus->incidentFlag=0;
		marineStatus->incidentTimer=0;

		if (marineStatus->My_Weapon->id==MNPCW_MPistol) {
			/* Special case for pistols? */
			marineStatus->lastroundhit=PISTOL_CLIP_SIZE;
		}
		marineStatus->clipammo=marineStatus->My_Weapon->clip_size;
		marineStatus->roundsForThisTarget=0;

		marineStatus->HModelController.section_data=NULL;
		marineStatus->HModelController.Deltas=NULL;
		/* In case we need to deallocate it. */
		root_section=GetNamedHierarchyFromLibrary(marineStatus->My_Weapon->Riffname,marineStatus->My_Weapon->HierarchyName);
		if (!root_section) {
			RemoveBehaviourStrategy(sbPtr);
			NewOnScreenMessage("FAILED TO CREATE BOT: NO HMODEL");
			return NULL;
		}
		Create_HModel(&marineStatus->HModelController,root_section);
		InitHModelSequence(&marineStatus->HModelController,(int)HMSQT_MarineRun,(int)MRSS_Standard,ONE_FIXED);

		if (marineStatus->My_Weapon->UseElevation) {
			DELTA_CONTROLLER *delta;
			delta=Add_Delta_Sequence(&marineStatus->HModelController,"Elevation",(int)HMSQT_MarineStand,(int)MSSS_Elevation,0);
			GLOBALASSERT(delta);
			delta->timer=32767;
		}

		if (marineStatus->My_Weapon->id==MNPCW_Minigun) {
			DELTA_CONTROLLER *delta;
			delta=Add_Delta_Sequence(&marineStatus->HModelController,"Minigun",(int)HMSQT_MarineStand,(int)MSSS_Minigun_Delta,(ONE_FIXED>>3));
			GLOBALASSERT(delta);
			delta->Playing=0;
			delta->Looped=1;
		}

		/* Create blank hit delta sequence. */
		if (strcmp("hnpcmarine",marineStatus->My_Weapon->Riffname)==0)
		{
			if (HModelSequence_Exists(&marineStatus->HModelController,(int)HMSQT_MarineStand,(int)MSSS_HitChestFront)) {
				DELTA_CONTROLLER *delta;
				delta=Add_Delta_Sequence(&marineStatus->HModelController,"HitDelta",(int)HMSQT_MarineStand,(int)MSSS_HitChestFront,(ONE_FIXED>>2));
				GLOBALASSERT(delta);
				delta->Playing=0;
			}
		}

		marineStatus->My_Gunflash_Section=GetThisSectionData(marineStatus->HModelController.section_data,marineStatus->My_Weapon->GunflashName);
		marineStatus->My_Elevation_Section=GetThisSectionData(marineStatus->HModelController.section_data,marineStatus->My_Weapon->ElevationSection);

		//initialise female to 0..
		//may be changed by ChangeToAlternateAccoutrementSet
		marineStatus->ClothesSet=0;
		marineStatus->Female=0;
		marineStatus->Voice=0;
		marineStatus->Android=marineStatus->My_Weapon->Android;

		//use accoutement set for both marine and civilian
		#if 0
		if (strcmp("hnpcmarine",marineStatus->My_Weapon->Riffname)==0) {
			int dice=FastRandom()&65535;
			if (dice<16384) {
				ChangeToAlternateShapeSet(sbPtr, "Face Four");
			} else if (dice<32768) {
				ChangeToAlternateShapeSet(sbPtr, "Face Three");
			}
		} else if (strcmp("hnpc_civvie",marineStatus->My_Weapon->Riffname)==0) {
			#if 0
			int dice=FastRandom()&65535;
			if (dice<32767) {
				ChangeToAlternateShapeSet(sbPtr, "MedicalGuy");
			} else if (dice<49152) {
				ChangeToAlternateShapeSet(sbPtr, "CompanyGuy");
			}
			#else
			ChangeToAlternateAccoutrementSet(sbPtr, 0);
			#endif
		}
		#else
		//pick a random texture id rather than using 0 , so that we can get
		//texture ids not normally allowed by the level
		ChangeToAlternateAccoutrementSet(sbPtr, FastRandom());
		#endif
		marineStatus->VoicePitch = (FastRandom() & 255) - 128;

		Marine_SwitchExpression(sbPtr,0);
		marineStatus->Target_Expression=0;
		marineStatus->Blink=-1;

		ProveHModel_Far(&marineStatus->HModelController,sbPtr);

		if(!(sbPtr->containingModule))
		{
			/* no containing module can be found... abort*/
			RemoveBehaviourStrategy(sbPtr);
			NewOnScreenMessage("FAILED TO CREATE BOT: MODULE CONTAINMENT FAILURE");
			return NULL;
		}
		LOCALASSERT(sbPtr->containingModule);

		if (marineStatus->My_Weapon->WeaponFireFunction==NULL) {
			InitMission(sbPtr,MM_NonCom);
		} else {
			InitMission(sbPtr,MM_Wander);
		}

		MakeMarineNear(sbPtr);
	}
	else
	{
		/* no data block can be allocated */
		RemoveBehaviourStrategy(sbPtr);
		NewOnScreenMessage("FAILED TO CREATE BOT: MALLOC FAILURE");
		return NULL;
	}

	return sbPtr;
}

// Sets him to guard where he stands, facing this point, the way the level file does for a guard it places. Saying it again gives him a new point to face.
void Marine_GuardAndFace(STRATEGYBLOCK *sbPtr, const VECTORCH *point)
{
	MARINE_STATUS_BLOCK *const marineStatus = (MARINE_STATUS_BLOCK *)sbPtr->SBdataptr;

	if (marineStatus->Mission != MM_Guard)
	{
		InitMission(sbPtr, MM_Guard);
	}

	marineStatus->my_facing_point = *point;
	marineStatus->gotapoint = 0;

	// Here is his post now. A guard walks back to his post if he's anywhere else, and he may just have been put in a new room
	marineStatus->my_spot = sbPtr->DynPtr->Position;
	marineStatus->missionmodule = sbPtr->containingModule ? sbPtr->containingModule->m_aimodule : NULL;
}

// The one marine who always moves at his combat speed, whatever he's doing. Nobody, in a normal game. A Hudson run can ask for it: see hudson_nav.cpp.
static const STRATEGYBLOCK *marineWhoHurries = 0;

// Marine_Hurry: Makes the marine sbPtr the one who always moves at his combat speed. Only one marine can have it; another call takes it from the first.
void Marine_Hurry(STRATEGYBLOCK *sbPtr)
{
	marineWhoHurries = sbPtr;
}

// The one marine who takes no notice of what his squad suspects. Nobody, in a normal game. A Hudson run that's only having him look round asks for it. A marine on
// guard turns towards anything suspicious ahead of the way he was told, and the squad's suspicion is passed to him again on every frame it lasts. On Invasion
// something kept it going for a whole run, 2026-11-05, so he stared at one spot from every room and never looked where the tour asked.
static const STRATEGYBLOCK *marineWhoTakesNoNotice = 0;

// It also clears what he's already worrying about, because that would hold his eyes for ten more seconds, and a tour only waits ten.
// Anything he sees or hears for himself after this still counts.
void Marine_TakesNoNoticeOfTheSquad(STRATEGYBLOCK *sbPtr)
{
	MARINE_STATUS_BLOCK *const marineStatus = (MARINE_STATUS_BLOCK *)sbPtr->SBdataptr;

	marineWhoTakesNoNotice = sbPtr;
	marineStatus->suspicious = 0;
	marineStatus->previous_suspicion = 0;
	marineStatus->using_squad_suspicion = 0;
}

// What he and his squad suspect, and how long each has left to worry about it, for a test's log. A time of 0 means nothing is suspected.
void Marine_WhatHeAndHisSquadSuspect(const STRATEGYBLOCK *sbPtr, int *hisTime, VECTORCH *hisPoint, int *squadTime, VECTORCH *squadPoint)
{
	MARINE_STATUS_BLOCK const *const marineStatus = (const MARINE_STATUS_BLOCK *)sbPtr->SBdataptr;

	*hisTime = marineStatus->suspicious;
	*hisPoint = marineStatus->suspect_point;
	*squadTime = NpcSquad.Squad_Suspicion;
	*squadPoint = NpcSquad.squad_suspect_point;
}

// Gives a marine on guard another spot to guard. One who isn't on his spot walks to it by himself, on his own feet and with his own animations, from room to room if he has to, in Execute_MNS_SentryMode. So
// saying where the spot is, and which module it's in, is all it takes. Where he was going before is forgotten, so that the way there is worked out from where he is now.
void Marine_GuardThisSpot(STRATEGYBLOCK *sbPtr, const VECTORCH *spot, AIMODULE *module)
{
	MARINE_STATUS_BLOCK *const marineStatus = (MARINE_STATUS_BLOCK *)sbPtr->SBdataptr;

	marineBeingSteered = sbPtr;

	marineStatus->my_spot = *spot;
	marineStatus->missionmodule = module;
	marineStatus->wanderData.currentModule = NPC_NOWANDERMODULE;
}

/*------------------------Patrick 24/2/97-----------------------------
  Marine/Seal behaviour shell functions
  --------------------------------------------------------------------*/

// InitMarineBehaviour: Makes the marine the level file asks for. bhdata is the file's TOOLS_DATA_MARINE. In a game that does not play like a single player game, the strategy block is removed; so it is if no dynamics block or data block can be made, or the model for his weapon is not loaded. A kind of marine the list does not have becomes a pulse rifle marine, and the log says so. It sets his place, name, health and how fast he moves (a little different for each marine), his weapon, his model with its gun flash and aiming section, what happens when he dies, his look and voice, and starts his mission (none if he cannot fire).
void InitMarineBehaviour(void* bhdata, STRATEGYBLOCK *sbPtr)
{
	TOOLS_DATA_MARINE *toolsData = (TOOLS_DATA_MARINE *)bhdata;
	int i;

	LOCALASSERT(sbPtr);

	/* A network game has no marines, unless it plays the same as single player */
	if(!SameAsSinglePlayer())
	{
		RemoveBehaviourStrategy(sbPtr);
		return;
	}

	/* make the assumption that the loader has initialised the strategy block sensibly...
	so just set the shapeIndex from the tools data & copy the name id*/
	sbPtr->shapeIndex = toolsData->shapeIndex;
	NameFromTheLevel(sbPtr, toolsData->nameID);

	/* create, initialise and attach a dynamics block */
	sbPtr->DynPtr = AllocateDynamicsBlock(DYNAMICS_TEMPLATE_SPRITE_NPC);
	if(sbPtr->DynPtr)
	{
		EULER zeroEuler = {0,0,0};
		DYNAMICSBLOCK *dynPtr = sbPtr->DynPtr;
		GLOBALASSERT(dynPtr);
      	dynPtr->PrevPosition = dynPtr->Position = toolsData->position;
		dynPtr->OrientEuler = zeroEuler;
		CreateEulerMatrix(&dynPtr->OrientEuler, &dynPtr->OrientMat);
		TransposeMatrixCH(&dynPtr->OrientMat);

		/* zero linear velocity in dynamics block */
		dynPtr->LinVelocity.vx = 0;
		dynPtr->LinVelocity.vy = 0;
		dynPtr->LinVelocity.vz = 0;

		sbPtr->containingModule=ModuleFromPosition(&dynPtr->Position,NULL);

		GLOBALASSERT(sbPtr->containingModule);
	}
	else
	{
		/* allocation failed */
		RemoveBehaviourStrategy(sbPtr);
		return;
	}

	/* create, initialise and attach a marine data block */
	sbPtr->SBdataptr = (void *)AllocateMem(sizeof(MARINE_STATUS_BLOCK));
	if(sbPtr->SBdataptr)
	{
		SECTION *root_section;
		MARINE_STATUS_BLOCK *marineStatus = (MARINE_STATUS_BLOCK *)sbPtr->SBdataptr;

		// New memory holds whatever was there before, and nothing else sets this: his lamp starts off
		marineStatus->lampOn = 0;
		marineStatus->lampDecideIn = 0;
		marineStatus->lampLightTimes = 0;
		GLOBALASSERT(marineStatus);

		NPC_InitMovementData(&(marineStatus->moveData));
		NPC_InitWanderData(&(marineStatus->wanderData));
     	marineStatus->health = MARINE_STARTING_HEALTH;
   		sbPtr->integrity = marineStatus->health;
		marineStatus->volleySize = 0;
		marineStatus->primaryWeaponDamage = MARINE_WEAPON_DAMAGE;
		marineStatus->stateTimer = MARINE_FAR_MOVE_TIME;
		marineStatus->weaponTarget.vx = marineStatus->weaponTarget.vy = marineStatus->weaponTarget.vz = 0;
		marineStatus->myGunFlash = (DISPLAYBLOCK *)0;
		marineStatus->soundHandle = SOUND_NOACTIVEINDEX;
		marineStatus->soundHandle2 = SOUND_NOACTIVEINDEX;

		marineStatus->obstruction.environment=0;
		marineStatus->obstruction.destructableObject=0;
		marineStatus->obstruction.otherCharacter=0;
		marineStatus->obstruction.anySingleObstruction=0;

		Initialise_AvoidanceManager(sbPtr,&marineStatus->avoidanceManager);
		InitWaypointManager(&marineStatus->waypointManager);

		marineStatus->IAmCrouched = 0;
		marineStatus->lastroundhit=0;
		marineStatus->lasthitsection=NULL;

		marineStatus->weapon_variable=0;
		marineStatus->weapon_variable2=0;

		marineStatus->Skill=Marine_Skill;
		marineStatus->Courage=ONE_FIXED;

		marineStatus->FiringAnim=0;
		marineStatus->SpotFlag=0;

		marineStatus->Target=NULL; //Player->ObStrategyBlock;

		marineStatus->my_spot=sbPtr->DynPtr->Position;

		#if ALL_PULSERIFLES
		marineStatus->My_Weapon=GetThisNPCMarineWeapon(MNPCW_PulseRifle);
		#else
		marineStatus->My_Weapon=GetThisNPCMarineWeapon(toolsData->marine_type);
		#endif

		// The kind of marine comes from the level file, or from a save (LoadStrategy_Marine), and a number that isn't on the
		// list finds nothing. Everything below reads his weapon, so he gets the ordinary marine's instead.
		if (!marineStatus->My_Weapon)
		{
			NoteRefusedFromAFile("a level or save named a kind of marine that isn't on the list, so he's an ordinary marine with a pulse rifle");
			marineStatus->My_Weapon=GetThisNPCMarineWeapon(MNPCW_PulseRifle);
		}

		/* Initialise marine's stats */
		{
			NPC_DATA *NpcData;

			if (marineStatus->My_Weapon->Android) {
				NpcData=GetThisNpcData(I_NPC_Android);
			} else if (marineStatus->My_Weapon->ARealMarine) {
				NpcData=GetThisNpcData(I_NPC_Marine);
			} else {
				NpcData=GetThisNpcData(I_NPC_Civilian);
			}
			LOCALASSERT(NpcData);
			sbPtr->SBDamageBlock.Health=NpcData->StartingStats.Health<<ONE_FIXED_SHIFT;
			sbPtr->SBDamageBlock.Armour=NpcData->StartingStats.Armour<<ONE_FIXED_SHIFT;
			sbPtr->SBDamageBlock.SB_H_flags=NpcData->StartingStats.SB_H_flags;
		}

		if (toolsData->Mission==MM_NonCom) {
			marineStatus->My_Weapon=GetThisNPCMarineWeapon(MNPCW_MUnarmed);
		}

		if (marineStatus->My_Weapon->id==MNPCW_MPistol) {
			/* Special case for pistols? */
			marineStatus->lastroundhit=PISTOL_CLIP_SIZE;
		}
		marineStatus->clipammo=marineStatus->My_Weapon->clip_size;
		marineStatus->roundsForThisTarget=0;

		{
			const MOVEMENT_DATA *movementData;

			marineStatus->speedConstant=(ONE_FIXED-8192)+(FastRandom()&16383);
			marineStatus->accelerationConstant=(ONE_FIXED-8192)+(FastRandom()&16383);

			if (marineStatus->My_Weapon->ARealMarine) {
				movementData=GetThisMovementData(MDI_Marine_Combat);
			} else {
				movementData=GetThisMovementData(MDI_Civilian_Combat);
			}
			GLOBALASSERT(movementData);
			marineStatus->nearSpeed = MUL_FIXED(movementData->maxSpeed,marineStatus->speedConstant);
			marineStatus->acceleration = MUL_FIXED(movementData->acceleration,marineStatus->accelerationConstant);
		}
		COPY_NAME(marineStatus->Target_SBname,Null_Name);
		marineStatus->lastmodule=NULL;
		marineStatus->destinationmodule=NULL;
		marineStatus->missionmodule=NULL;
		marineStatus->fearmodule=NULL;
		marineStatus->my_facing_point=toolsData->facing_point;
		marineStatus->path=toolsData->path;
		marineStatus->stepnumber=toolsData->stepnumber;
		marineStatus->sawlastframe=0;
		marineStatus->gotapoint=0;
		marineStatus->lastframe_fallingspeed=0;
		marineStatus->suspicious=0;
		marineStatus->previous_suspicion=0;
		marineStatus->using_squad_suspicion=0;
		marineStatus->suspect_point.vx=0;
		marineStatus->suspect_point.vy=0;
		marineStatus->suspect_point.vz=0;
		marineStatus->internalState=0;
		#if MOTIONTRACKERS
		if (marineStatus->My_Weapon->EnableTracker) {
			if ((FastRandom()&65535)<(ONE_FIXED>>2)) {
				marineStatus->mtracker_timer=FastRandom()&65535;
			} else {
				marineStatus->mtracker_timer=-1;
			}
		} else {
			marineStatus->mtracker_timer=-1;
		}
		#else
		marineStatus->mtracker_timer=-1;
		#endif
		marineStatus->GibbFactor=0;
		marineStatus->Wounds=0;

		marineStatus->incidentFlag=0;
		marineStatus->incidentTimer=0;

		//InitShapeAnimationController(&marineStatus->ShpAnimCtrl, GetShapeData(sbPtr->shapeIndex));

		GLOBALASSERT(marineStatus->My_Weapon->HierarchyName);

		// Nothing of his model is made yet, so if he's taken out below, there's none of it to free
		marineStatus->HModelController.section_data=NULL;
		marineStatus->HModelController.Deltas=NULL;

		root_section=GetNamedHierarchyFromLibrary(marineStatus->My_Weapon->Riffname,marineStatus->My_Weapon->HierarchyName);

		if (!NpcModelIsLoaded(root_section, "a marine the level places", marineStatus->My_Weapon->Riffname, marineStatus->My_Weapon->HierarchyName))
		{
			RemoveBehaviourStrategy(sbPtr);
			return;
		}

		Create_HModel(&marineStatus->HModelController,root_section);
		InitHModelSequence(&marineStatus->HModelController,(int)HMSQT_MarineRun,(int)MRSS_Standard,ONE_FIXED);

		if (marineStatus->My_Weapon->UseElevation) {
			DELTA_CONTROLLER *delta;
			delta=Add_Delta_Sequence(&marineStatus->HModelController,"Elevation",(int)HMSQT_MarineStand,(int)MSSS_Elevation,0);
			GLOBALASSERT(delta);
			delta->timer=32767;
		}

		/* Create blank hit delta sequence. */
		if (strcmp("hnpcmarine",marineStatus->My_Weapon->Riffname)==0)
		{
			if (HModelSequence_Exists(&marineStatus->HModelController,(int)HMSQT_MarineStand,(int)MSSS_HitChestFront)) {
				DELTA_CONTROLLER *delta;
				delta=Add_Delta_Sequence(&marineStatus->HModelController,"HitDelta",(int)HMSQT_MarineStand,(int)MSSS_HitChestFront,(ONE_FIXED>>2));
				GLOBALASSERT(delta);
				delta->Playing=0;
			}
		}

		marineStatus->My_Gunflash_Section=GetThisSectionData(marineStatus->HModelController.section_data,marineStatus->My_Weapon->GunflashName);
		marineStatus->My_Elevation_Section=GetThisSectionData(marineStatus->HModelController.section_data,marineStatus->My_Weapon->ElevationSection);

		for(i=0;i<SB_NAME_LENGTH;i++) marineStatus->death_target_ID[i] = toolsData->death_target_ID[i];
		marineStatus->death_target_request=toolsData->death_target_request;
		marineStatus->death_target_sbptr=0;

		//this marine wasn't produced by a generator
		marineStatus->generator_sbptr=0;

		//initialise female to 0..
		//may be changed by ChangeToAlternateAccoutrementSet
		marineStatus->ClothesSet=0;
		marineStatus->Female=0;
		marineStatus->Voice=0;
		marineStatus->Android=marineStatus->My_Weapon->Android;

		//use accoutement set for both marine and civilian
		#if 0
		if (strcmp("hnpcmarine",marineStatus->My_Weapon->Riffname)==0) {
			/* Normal marine. */
			if ((toolsData->textureID==0)||(toolsData->textureID>4)) {
				/* Random. */
				int dice=FastRandom()&65535;
				if (dice<16384) {
					ChangeToAlternateShapeSet(sbPtr, "Face Four");
				} else if (dice<32768) {
					ChangeToAlternateShapeSet(sbPtr, "Face Three");
				}
			} else {
				switch (toolsData->textureID) {
					case 1:
					default:
						/* No change. */
						break;
					case 2:
						ChangeToAlternateShapeSet(sbPtr, "Face Four");
						break;
					case 3:
						ChangeToAlternateShapeSet(sbPtr, "Face Three");
						break;
				}
			}
		} else if (strcmp("hnpc_civvie",marineStatus->My_Weapon->Riffname)==0) {
			/* Civvies. */
			#if 0
			if ((toolsData->textureID==0)||(toolsData->textureID>3)) {
				int dice=FastRandom()&65535;
				if (dice<32767) {
					ChangeToAlternateShapeSet(sbPtr, "MedicalGuy");
				} else if (dice<49152) {
					ChangeToAlternateShapeSet(sbPtr, "CompanyGuy");
				}
			} else {
				switch (toolsData->textureID) {
					case 1:
					default:
						/* No change. */
						break;
					case 2:
						ChangeToAlternateShapeSet(sbPtr, "MedicalGuy");
						break;
					case 3:
						ChangeToAlternateShapeSet(sbPtr, "CompanyGuy");
						break;
				}
			}
			#else
			/* Gonna need a different handler for this? */
			ChangeToAlternateAccoutrementSet(sbPtr, toolsData->textureID);
			#endif
		}
		#else
		ChangeToAlternateAccoutrementSet(sbPtr, toolsData->textureID);
		#endif
		marineStatus->VoicePitch = (FastRandom() & 255) - 128;

		Marine_SwitchExpression(sbPtr,0);
		marineStatus->Target_Expression=0;
		marineStatus->Blink=-1;

		ProveHModel_Far(&marineStatus->HModelController,sbPtr);

		if (marineStatus->My_Weapon->WeaponFireFunction==NULL) {
			InitMission(sbPtr,MM_NonCom);
		} else {
			InitMission(sbPtr,toolsData->Mission);
		}
	}
	else
	{
		/* allocation failed */
		RemoveBehaviourStrategy(sbPtr);
		return;
	}
}

// InitSealBehaviour: Makes a marine the same way as InitMarineBehaviour; it only calls it.
void InitSealBehaviour(void* bhdata, STRATEGYBLOCK *sbPtr)
{
	/* Die, superfluous function!!! */
	InitMarineBehaviour(bhdata,sbPtr);

}

// CreateMarineDynamic: Makes a marine at the place of a generator, with the weapon weapon_for_marine, when the generator gives one: the same as the level file makes, except that it starts out of sight, its place is the generator's, its look is chosen at random from those the level allows, and its mission is to follow a path if the generator has one, otherwise to wander (none if he cannot fire). Nothing is made in a game that does not play like a single player game, or if no module holds the place.
void CreateMarineDynamic(STRATEGYBLOCK *Generator, MARINE_NPC_WEAPONS weapon_for_marine)
{
	STRATEGYBLOCK* sbPtr;
	GENERATOR_BLOCK *generatorBlock;

	generatorBlock = static_cast<GENERATOR_BLOCK*>(Generator->SBdataptr);
	GLOBALASSERT(generatorBlock);

	/* A network game has no marines, unless it plays the same as single player */
	if(!SameAsSinglePlayer())
	{
		return;
	}

	/* create and initialise a strategy block */
	sbPtr = CreateActiveStrategyBlock();
	if(!sbPtr)
	{
		/* allocation failed */
		return;
	}

	InitialiseSBValues(sbPtr);
	sbPtr->I_SBtype = I_BehaviourMarine;

	/* Old way. *
	for(i = 0; i < SB_NAME_LENGTH; i++) {
		sbPtr->SBname[i] = '\0';
	}
	* CDF - 9/9/97 */
	AssignNewSBName(sbPtr);
	/* New way. */

	/* create, initialise and attach a dynamics block */
	sbPtr->DynPtr = AllocateDynamicsBlock(DYNAMICS_TEMPLATE_SPRITE_NPC);
	if(sbPtr->DynPtr)
	{
		EULER zeroEuler = {0,0,0};
		DYNAMICSBLOCK *dynPtr = sbPtr->DynPtr;
		GLOBALASSERT(dynPtr);
      	dynPtr->PrevPosition = dynPtr->Position = ((GENERATOR_BLOCK* )Generator->SBdataptr)->Position;
		dynPtr->OrientEuler = zeroEuler;
		CreateEulerMatrix(&dynPtr->OrientEuler, &dynPtr->OrientMat);
		TransposeMatrixCH(&dynPtr->OrientMat);
	}
	else
	{
		/* allocation failed */
		RemoveBehaviourStrategy(sbPtr);
		return;
	}

	/* set the shape */
	sbPtr->shapeIndex = Generator->shapeIndex;

	sbPtr->maintainVisibility = 1;
	sbPtr->containingModule = ModuleFromPosition(&(sbPtr->DynPtr->Position), (MODULE*)0);
	LOCALASSERT(sbPtr->containingModule);
	if(!(sbPtr->containingModule))
	{
		/* no containing module can be found... abort*/
		DestroyAnyStrategyBlock(sbPtr);
		return;
	}

  	/* assert marine is starting as invisible */
  	LOCALASSERT(ModuleCurrVisArray[(sbPtr->containingModule->m_index)] == 0);

	/* create, initialise and attach a marine data block */
	sbPtr->SBdataptr = (void *)AllocateMem(sizeof(MARINE_STATUS_BLOCK));
	if(sbPtr->SBdataptr)
	{
		SECTION *root_section;
		MARINE_STATUS_BLOCK *marineStatus = (MARINE_STATUS_BLOCK *)sbPtr->SBdataptr;

		// New memory holds whatever was there before, and nothing else sets this: his lamp starts off
		marineStatus->lampOn = 0;
		marineStatus->lampDecideIn = 0;
		marineStatus->lampLightTimes = 0;
		GLOBALASSERT(marineStatus);

		NPC_InitMovementData(&(marineStatus->moveData));
		NPC_InitWanderData(&(marineStatus->wanderData));
     	marineStatus->health = MARINE_STARTING_HEALTH;
   		sbPtr->integrity = marineStatus->health;
		marineStatus->volleySize = 0;
		marineStatus->nearSpeed = MARINE_NEAR_SPEED;
		marineStatus->primaryWeaponDamage = MARINE_WEAPON_DAMAGE;
		marineStatus->stateTimer = MARINE_FAR_MOVE_TIME;
		marineStatus->weaponTarget.vx = marineStatus->weaponTarget.vy = marineStatus->weaponTarget.vz = 0;
		marineStatus->myGunFlash = (DISPLAYBLOCK *)0;
		marineStatus->soundHandle = SOUND_NOACTIVEINDEX;
		marineStatus->soundHandle2 = SOUND_NOACTIVEINDEX;

		marineStatus->obstruction.environment=0;
		marineStatus->obstruction.destructableObject=0;
		marineStatus->obstruction.otherCharacter=0;
		marineStatus->obstruction.anySingleObstruction=0;

		Initialise_AvoidanceManager(sbPtr,&marineStatus->avoidanceManager);
		InitWaypointManager(&marineStatus->waypointManager);

		marineStatus->IAmCrouched = 0;
		marineStatus->lastroundhit=0;
		marineStatus->lasthitsection=NULL;

		marineStatus->weapon_variable=0;
		marineStatus->weapon_variable2=0;

		marineStatus->Skill=Marine_Skill;
		marineStatus->Courage=ONE_FIXED;

		marineStatus->FiringAnim=0;
		marineStatus->SpotFlag=0;

		//a generated marine won't have a death target
		{
			int i;
			for(i=0;i<SB_NAME_LENGTH;i++) marineStatus->death_target_ID[i] =0;
			marineStatus->death_target_request=0;
			marineStatus->death_target_sbptr=0;
		}

		//note the generator that produced this marine
		marineStatus->generator_sbptr=Generator;

		marineStatus->Target=NULL; //Player->ObStrategyBlock;

		marineStatus->My_Weapon=GetThisNPCMarineWeapon(weapon_for_marine);

		/* Initialise marine's stats */
		{
			NPC_DATA *NpcData;

			if (marineStatus->My_Weapon->Android) {
				NpcData=GetThisNpcData(I_NPC_Android);
			} else if (marineStatus->My_Weapon->ARealMarine) {
				NpcData=GetThisNpcData(I_NPC_Marine);
			} else {
				NpcData=GetThisNpcData(I_NPC_Civilian);
			}
			LOCALASSERT(NpcData);
			sbPtr->SBDamageBlock.Health=NpcData->StartingStats.Health<<ONE_FIXED_SHIFT;
			sbPtr->SBDamageBlock.Armour=NpcData->StartingStats.Armour<<ONE_FIXED_SHIFT;
			sbPtr->SBDamageBlock.SB_H_flags=NpcData->StartingStats.SB_H_flags;
		}

		{
			const MOVEMENT_DATA *movementData;

			marineStatus->speedConstant=(ONE_FIXED-8192)+(FastRandom()&16383);
			marineStatus->accelerationConstant=(ONE_FIXED-8192)+(FastRandom()&16383);

			if (marineStatus->My_Weapon->ARealMarine) {
				movementData=GetThisMovementData(MDI_Marine_Combat);
			} else {
				movementData=GetThisMovementData(MDI_Civilian_Combat);
			}
			GLOBALASSERT(movementData);
			marineStatus->nearSpeed = MUL_FIXED(movementData->maxSpeed,marineStatus->speedConstant);
			marineStatus->acceleration = MUL_FIXED(movementData->acceleration,marineStatus->accelerationConstant);
		}

		COPY_NAME(marineStatus->Target_SBname,Null_Name);
		marineStatus->lastmodule=NULL;
		marineStatus->destinationmodule=NULL;
		marineStatus->missionmodule=NULL;
		marineStatus->fearmodule=NULL;
		marineStatus->my_facing_point=sbPtr->DynPtr->Position;

		marineStatus->path=generatorBlock->path;
		marineStatus->stepnumber=generatorBlock->stepnumber;

		marineStatus->sawlastframe=0;
		marineStatus->gotapoint=0;
		marineStatus->lastframe_fallingspeed=0;
		marineStatus->suspicious=0;
		marineStatus->previous_suspicion=0;
		marineStatus->using_squad_suspicion=0;
		marineStatus->suspect_point.vx=0;
		marineStatus->suspect_point.vy=0;
		marineStatus->suspect_point.vz=0;
		marineStatus->internalState=0;
		#if MOTIONTRACKERS
		if (marineStatus->My_Weapon->EnableTracker) {
			if ((FastRandom()&65535)<(ONE_FIXED>>2)) {
				marineStatus->mtracker_timer=FastRandom()&65535;
			} else {
				marineStatus->mtracker_timer=-1;
			}
		} else {
			marineStatus->mtracker_timer=-1;
		}
		#else
		marineStatus->mtracker_timer=-1;
		#endif
		marineStatus->GibbFactor=0;
		marineStatus->Wounds=0;

		marineStatus->incidentFlag=0;
		marineStatus->incidentTimer=0;

		if (marineStatus->My_Weapon->id==MNPCW_MPistol) {
			/* Special case for pistols? */
			marineStatus->lastroundhit=PISTOL_CLIP_SIZE;
		}
		marineStatus->clipammo=marineStatus->My_Weapon->clip_size;
		marineStatus->roundsForThisTarget=0;

		//InitShapeAnimationController(&marineStatus->ShpAnimCtrl, GetShapeData(sbPtr->shapeIndex));

		// Nothing of his model is made yet, so if he's taken out below, there's none of it to free
		marineStatus->HModelController.section_data=NULL;
		marineStatus->HModelController.Deltas=NULL;

		root_section=GetNamedHierarchyFromLibrary(marineStatus->My_Weapon->Riffname,marineStatus->My_Weapon->HierarchyName);

		if (!NpcModelIsLoaded(root_section, "a marine or civilian a generator makes", marineStatus->My_Weapon->Riffname, marineStatus->My_Weapon->HierarchyName))
		{
			RemoveBehaviourStrategy(sbPtr);
			return;
		}

		Create_HModel(&marineStatus->HModelController,root_section);
		InitHModelSequence(&marineStatus->HModelController,(int)HMSQT_MarineRun,(int)MRSS_Standard,ONE_FIXED);

		if (marineStatus->My_Weapon->UseElevation) {
			DELTA_CONTROLLER *delta;
			delta=Add_Delta_Sequence(&marineStatus->HModelController,"Elevation",(int)HMSQT_MarineStand,(int)MSSS_Elevation,0);
			GLOBALASSERT(delta);
			delta->timer=32767;
		}

		/* Create blank hit delta sequence. */
		if (strcmp("hnpcmarine",marineStatus->My_Weapon->Riffname)==0)
		{
			if (HModelSequence_Exists(&marineStatus->HModelController,(int)HMSQT_MarineStand,(int)MSSS_HitChestFront)) {
				DELTA_CONTROLLER *delta;
				delta=Add_Delta_Sequence(&marineStatus->HModelController,"HitDelta",(int)HMSQT_MarineStand,(int)MSSS_HitChestFront,(ONE_FIXED>>2));
				GLOBALASSERT(delta);
				delta->Playing=0;
			}
		}

		marineStatus->My_Gunflash_Section=GetThisSectionData(marineStatus->HModelController.section_data,marineStatus->My_Weapon->GunflashName);
		marineStatus->My_Elevation_Section=GetThisSectionData(marineStatus->HModelController.section_data,marineStatus->My_Weapon->ElevationSection);

		//initialise female to 0..
		//may be changed by ChangeToAlternateAccoutrementSet
		marineStatus->ClothesSet=0;
		marineStatus->Female=0;
		marineStatus->Voice=0;
		marineStatus->Android=marineStatus->My_Weapon->Android;

		//use accoutement set for both marine and civilian
		#if 0
		if (strcmp("hnpcmarine",marineStatus->My_Weapon->Riffname)==0) {
			int dice=FastRandom()&65535;
			if (dice<16384) {
				ChangeToAlternateShapeSet(sbPtr, "Face Four");
			} else if (dice<32768) {
				ChangeToAlternateShapeSet(sbPtr, "Face Three");
			}
		} else if (strcmp("hnpc_civvie",marineStatus->My_Weapon->Riffname)==0) {
			#if 0
			int dice=FastRandom()&65535;
			if (dice<32767) {
				ChangeToAlternateShapeSet(sbPtr, "MedicalGuy");
			} else if (dice<49152) {
				ChangeToAlternateShapeSet(sbPtr, "CompanyGuy");
			}
			#else
			ChangeToAlternateAccoutrementSet(sbPtr, 0);
			#endif
		}
		#else
		//texture id 0 picks random one out of those allowed by the level
		ChangeToAlternateAccoutrementSet(sbPtr, 0);
		#endif
		marineStatus->VoicePitch = (FastRandom() & 255) - 128;

		Marine_SwitchExpression(sbPtr,0);
		marineStatus->Target_Expression=0;
		marineStatus->Blink=-1;

		ProveHModel_Far(&marineStatus->HModelController,sbPtr);

		if (marineStatus->My_Weapon->WeaponFireFunction==NULL) {
			InitMission(sbPtr,MM_NonCom);
		} else if ( (marineStatus->path!=-1)&&(marineStatus->stepnumber!=-1)) {
			InitMission(sbPtr,MM_Pathfinder);
		} else {
			InitMission(sbPtr,MM_Wander);
		}

	}
	else
	{
		/* allocation failed */
		RemoveBehaviourStrategy(sbPtr);
		return;
	}
}

// SetMarineElevation: Aims the marine's weapon up or down at his weaponTarget with the Elevation animation, for weapons that elevate (UseElevation); weapons that do not are left alone. How far up or down is worked out from the height and distance of the target from the aiming section, and which animation is used depends on whether he is crouched or firing from the hip. The pistol and the shotgun and grenade launcher in some states are held level.
void SetMarineElevation(STRATEGYBLOCK *sbPtr) {

	MARINE_STATUS_BLOCK *marineStatusPointer;
	int offsetx,offsety,offsetz,offseta,angle1;
	DELTA_CONTROLLER *elevation_controller;
	VECTORCH *gunpos;

	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);

	if (marineStatusPointer->My_Weapon->UseElevation==0) {
		/* Non elevating weapon. */
		return;
	}

	if (marineStatusPointer->My_Elevation_Section) {
		gunpos=&marineStatusPointer->My_Elevation_Section->World_Offset;
	} else {
		gunpos=&sbPtr->DynPtr->Position;
	}
	/* Aim at weaponTarget. */

	offsetx=(marineStatusPointer->weaponTarget.vx)-(gunpos->vx);
	offsety=(marineStatusPointer->weaponTarget.vz)-(gunpos->vz);
	offseta=-((marineStatusPointer->weaponTarget.vy)-(gunpos->vy));

	while( (offsetx>(ONE_FIXED>>2))
		||(offsety>(ONE_FIXED>>2))
		||(offseta>(ONE_FIXED>>2))
		||(offsetx<-(ONE_FIXED>>2))
		||(offsety<-(ONE_FIXED>>2))
		||(offseta<-(ONE_FIXED>>2))) {

		offsetx>>=1;
		offsety>>=1;
		offseta>>=1;

	}

	offsetz=SqRoot32((offsetx*offsetx)+(offsety*offsety));
	angle1=ArcTan(offseta,offsetz);

	if (angle1>=3072) angle1-=4096;
	if (angle1>=2048) angle1=angle1-3072;
	if (angle1>1024) angle1=2048-angle1;

	GLOBALASSERT(angle1>=-1024);
	GLOBALASSERT(angle1<=1024);


	elevation_controller=Get_Delta_Sequence(&marineStatusPointer->HModelController,"Elevation");

	// the game removes this animation in some states, and a save file can leave it out
	if (!elevation_controller) {
		return;
	}

	if (marineStatusPointer->IAmCrouched) {
		elevation_controller->sequence_type=HMSQT_MarineCrouch;
		elevation_controller->sub_sequence=MCrSS_Elevation;
	} else {
		if (marineStatusPointer->FiringAnim==1) {
			elevation_controller->sequence_type=HMSQT_MarineStand;
			elevation_controller->sub_sequence=MSSS_Hip_Fire_Elevation;
		} else {
			elevation_controller->sequence_type=HMSQT_MarineStand;
			elevation_controller->sub_sequence=MSSS_Elevation;
		}
	}

	{
		int fake_timer;

		fake_timer=1024-angle1;
		fake_timer<<=5;
		if (fake_timer==65536) fake_timer=65535;

		GLOBALASSERT(fake_timer>=0);
		GLOBALASSERT(fake_timer<65536);

		elevation_controller->timer=fake_timer;

	}

	/* Unless you're a reloading pistol. */
	if (marineStatusPointer->My_Weapon->id==MNPCW_MPistol) {
		if (marineStatusPointer->lastroundhit==-1) {
			elevation_controller->timer=32767;
		}
	}
	/* Or a firing grenade launcher or shotgun in state 1. */
	if ((marineStatusPointer->My_Weapon->id==MNPCW_GrenadeLauncher)||(marineStatusPointer->My_Weapon->id==MNPCW_MShotgun)
		||(marineStatusPointer->My_Weapon->id==MNPCW_Android)
		||(marineStatusPointer->My_Weapon->id==MNPCW_AndroidSpecial)) {
		if ((marineStatusPointer->behaviourState==MBS_Firing)&&(marineStatusPointer->internalState)) {
			elevation_controller->timer=32767;
		}
	}
}

// CentreMarineElevation: Brings the elevation of the marine's weapon back to the middle (the Elevation animation), for weapons that elevate.
void CentreMarineElevation(STRATEGYBLOCK *sbPtr) {

	MARINE_STATUS_BLOCK *marineStatusPointer;
	DELTA_CONTROLLER *elevation_controller;

	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);

	if (marineStatusPointer->My_Weapon->UseElevation==0) {
		/* Non elevating weapon. */
		return;
	}

	elevation_controller=Get_Delta_Sequence(&marineStatusPointer->HModelController,"Elevation");

	// the game removes this animation in some states, and a save file can leave it out
	if (!elevation_controller) {
		return;
	}

	if (marineStatusPointer->IAmCrouched) {
		elevation_controller->sequence_type=HMSQT_MarineCrouch;
		elevation_controller->sub_sequence=MCrSS_Elevation;
	} else {
		if (marineStatusPointer->FiringAnim==1) {
			elevation_controller->sequence_type=HMSQT_MarineStand;
			elevation_controller->sub_sequence=MSSS_Hip_Fire_Elevation;
		} else {
			elevation_controller->sequence_type=HMSQT_MarineStand;
			elevation_controller->sub_sequence=MSSS_Elevation;
		}
	}

	elevation_controller->timer=32767;

}

// MarineBehaviour: Runs a marine for one frame, drawn or not. One with no module is destroyed. Otherwise: a real marine that is drawn decides every couple of seconds whether his lamp is on; he forgets a target that is gone and takes a new one when he has none (and the squad is alerted to where it is); his suspicion counts down, and the squad's suspicion can become his; a creature that brushes against him is something to suspect; his motion tracker clicks and wheeps; he blinks and hears (DoMarineHearing); his courage rises when he is left alone and changes with the squad's morale; a gibbed marine is dead and a burning one is hurt and starts running about on fire. Then the function for his mission is run (MM_Wander and MM_Wait_Then_Wander, MM_Guard, MM_LocalGuard, MM_NonCom, MM_Pathfinder, MM_RunAroundOnFire); in terror mode he retreats; a dead one whose time has run out is destroyed; the squad's counts are added to; he heals a little; and his face and fall are looked after.
void MarineBehaviour(STRATEGYBLOCK *sbPtr)
{
	MARINE_STATUS_BLOCK *marineStatusPointer;
	int marineIsNear;

	LOCALASSERT(sbPtr);
	LOCALASSERT(sbPtr->containingModule);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
    LOCALASSERT(marineStatusPointer);

	/* test if we've got a containing module: if we haven't, do nothing.
	This is important as the object could have been marked for deletion by the visibility
	management system...*/
	if(!sbPtr->containingModule)
	{
		DestroyAnyStrategyBlock(sbPtr); /* just to make sure */
		return;
	} else if (marineStatusPointer->behaviourState!=MBS_Dying) {
		#if SUPER_PHEROMONE_SYSTEM
		AddMarinePheromones(sbPtr->containingModule->m_aimodule);
		#endif
	}

	if(sbPtr->SBdptr) {
		marineIsNear=1;
		LOCALASSERT(ModuleCurrVisArray[(sbPtr->containingModule->m_index)]);
	} else {
		marineIsNear=0;
	}

	// His lamp, for NPC marines, is on only in dark places. This machine decides for the marines it runs, and every other machine
	// decides for its copies of them (NpcGhosts_ApplyState), because the lamp is only a look. Only a real marine, not an android, and only one near
	// enough to be seen, because the light where he stands is only worked out for those. Every couple of seconds, not every frame: see
	// LampPick_MarineWantsItOn in lamp_pick.h. He's firing while his gun's flash shows, which panic fire has too.
	if (marineIsNear && marineStatusPointer->My_Weapon->ARealMarine && marineStatusPointer->behaviourState != MBS_Dying
		&& (AvP.Network == I_No_Network || AvP.NetworkAIServer))
	{
		marineStatusPointer->lampDecideIn -= NormalFrameTime;

		if (marineStatusPointer->lampDecideIn <= 0)
		{
			marineStatusPointer->lampDecideIn = (int)(kLampDecideEverySeconds * ONE_FIXED);
			marineStatusPointer->lampOn = LampPick_MarineWantsItOn(marineStatusPointer->lampOn != 0, LightIntensityAtPoint(&sbPtr->DynPtr->Position),
				marineStatusPointer->myGunFlash != NULL, &marineStatusPointer->lampLightTimes) ? 1 : 0;
		}
	}

	if (ShowSlack) {
		int synthSpeed,setSpeed,slack;
		VECTORCH offset;
		extern int SlackTotal;
		extern int SlackSize;

		offset.vx=(sbPtr->DynPtr->Position.vx-sbPtr->DynPtr->PrevPosition.vx);
		offset.vy=(sbPtr->DynPtr->Position.vy-sbPtr->DynPtr->PrevPosition.vy);
		offset.vz=(sbPtr->DynPtr->Position.vz-sbPtr->DynPtr->PrevPosition.vz);

		synthSpeed=Magnitude(&offset);
		synthSpeed=DIV_FIXED(synthSpeed,NormalFrameTime);
		setSpeed=Magnitude(&sbPtr->DynPtr->LinVelocity);

		if (setSpeed) {
			slack=(ONE_FIXED-(DIV_FIXED(synthSpeed,setSpeed)));
			SlackTotal+=slack;
			SlackSize++;
		}
		#if 0
		PrintDebuggingText("MaxSpeed = %d, SynthSpeed = %d, SetSpeed = %d, Slack %d\n",alienStatusPointer->MaxSpeed,synthSpeed,setSpeed,slack);
		#endif
	}

	GLOBALASSERT(marineStatusPointer->My_Weapon->WeaponPanicFireFunction);

	InitWaypointSystem(0);

	if ((Validate_Target(marineStatusPointer->Target,marineStatusPointer->Target_SBname)==0)
		&&((marineStatusPointer->Target!=Player->ObStrategyBlock)||(Observer)||(AvP.Network!=I_No_Network))) {
		marineStatusPointer->Target=NULL;
		/* Were you suspicious of something before? */
		if (marineStatusPointer->previous_suspicion) {
			marineStatusPointer->suspicious=marineStatusPointer->previous_suspicion;
			marineStatusPointer->previous_suspicion=0;
			marineStatusPointer->using_squad_suspicion=0;
		}
	}

	/* unset suspicion? */

	if (marineStatusPointer->suspicious!=0) {
		if ((marineStatusPointer->behaviourState!=MBS_Approaching)
			&&(marineStatusPointer->behaviourState!=MBS_Responding)) {
			marineStatusPointer->suspicious-=NormalFrameTime;
			/* To fix the next trap... */
			if (marineStatusPointer->suspicious==0) {
				marineStatusPointer->suspicious=-1;
			}
		}
		if (marineStatusPointer->suspicious<0) {
			marineStatusPointer->suspicious=0;
			/* Set to zero on natural timeout, too. */
			marineStatusPointer->previous_suspicion=0;
			marineStatusPointer->using_squad_suspicion=0;
			if ((marineStatusPointer->behaviourState==MBS_Waiting)
				||(marineStatusPointer->behaviourState==MBS_Sentry)) {
				/* We might concievably want to do this for all states. */
				marineStatusPointer->gotapoint=0;
			}
		}
		/* Approaching marines remain suspicious. */
	} else {
		/* Not suspicious. */
		if (marineStatusPointer->Target) {
			if (!MarineCanSeeTarget(sbPtr)) {
				/* Oh well, forget it, then. */
				marineStatusPointer->Target=NULL;
			}
		}
	}
	/* Squad level suspicion? */
	if (((marineStatusPointer->suspicious==0)||(marineStatusPointer->using_squad_suspicion))
		&&(NpcSquad.Squad_Suspicion!=0)
		&&(sbPtr!=marineWhoTakesNoNotice)
		&&(sbPtr->SBdptr)
		&&(marineStatusPointer->behaviourState!=MBS_Approaching)
		&&(marineStatusPointer->behaviourState!=MBS_Firing)
		&&(marineStatusPointer->behaviourState!=MBS_Dying)) {
		/* Use squad suspicion. */
		marineStatusPointer->suspicious=MARINE_PARANOIA_TIME;
		marineStatusPointer->suspect_point=NpcSquad.squad_suspect_point;
		/* Set this to zero when you get a *new* suspicion. */
		marineStatusPointer->previous_suspicion=0;
		marineStatusPointer->using_squad_suspicion=1;
	}

	if (marineStatusPointer->sawlastframe==2) {
		marineStatusPointer->sawlastframe=0;
	}

	/* Unset incident flag. */
	marineStatusPointer->incidentFlag=0;

	marineStatusPointer->incidentTimer-=NormalFrameTime;

	if (marineStatusPointer->incidentTimer<0) {
		marineStatusPointer->incidentFlag=1;
		marineStatusPointer->incidentTimer=32767+(FastRandom()&65535);
	}

	/* Run Motion Tracker. */

	tracker_noise=0;

	if (marineStatusPointer->mtracker_timer>=0) {
		marineStatusPointer->mtracker_timer+=NormalFrameTime;
	}
	/* Negative timer means no tracker. */
	if (marineStatusPointer->mtracker_timer>ONE_FIXED) {
		marineStatusPointer->mtracker_timer=0;
		tracker_noise=1;
	}

	if ((marineStatusPointer->Target==NULL)
		#if ANARCHY
		|| (marineStatusPointer->lastmodule!=sbPtr->containingModule->m_aimodule)
		|| (marineStatusPointer->Target==Player->ObStrategyBlock)
		#endif
		) {

		if ((marineIsNear)||(marineStatusPointer->incidentFlag)) {
			/* Get new target. */
			marineStatusPointer->roundsForThisTarget=0;
			marineStatusPointer->sawlastframe=0;
			marineStatusPointer->Target=Marine_GetNewTarget(&sbPtr->DynPtr->Position,sbPtr);
			/* The part of the last target he hit belongs to its model, which may be gone by now */
			marineStatusPointer->lasthitsection=NULL;

			if (marineStatusPointer->Target) {
				#if MARINE_STATE_PRINT
				textprint("Marine gets new target.\n");
				#endif
				COPY_NAME(marineStatusPointer->Target_SBname,marineStatusPointer->Target->SBname);

				/* Remember your suspicion... */
				marineStatusPointer->previous_suspicion=marineStatusPointer->suspicious;
				marineStatusPointer->suspicious=0;

				/* Do stats. */
				if (marineStatusPointer->Target==Player->ObStrategyBlock) {
					if (marineStatusPointer->SpotFlag==0) {
						CurrentGameStats_Spotted();
						marineStatusPointer->SpotFlag=1;
					}
				}

				/* New Enemy! */

				if (NpcSquad.alertStatus==0) {
					NpcSquad.alertStatus=1;
				}
				if (marineStatusPointer->Target->containingModule) {
					ZoneAlert(2,marineStatusPointer->Target->containingModule->m_aimodule);
				} else {
					ZoneAlert(2,sbPtr->containingModule->m_aimodule);
				}

			} else {
				#if 0
					PrintDebuggingText("Marine found no target!\n");
				#endif
			}
		}
	} else if (marineStatusPointer->mtracker_timer==0) {
		/* Fake sweep for wheeps. */
		FakeTrackerWheepGenerator(&sbPtr->DynPtr->Position,sbPtr);

		if (marineStatusPointer->Target->SBdptr) {
			if (NpcSquad.Squad_Suspicion!=SQUAD_PARANOIA_TIME) {
				if (MarineCanSeeTarget(sbPtr)) {
					/* Hey, guys! */
					GLOBALASSERT(marineStatusPointer->Target->DynPtr);
					NpcSquad.Squad_Suspicion=SQUAD_PARANOIA_TIME;
					NpcSquad.squad_suspect_point=marineStatusPointer->Target->DynPtr->Position;
				}
			}
		}
	}

	/* Brushing Test. */

	{
		struct collisionreport *nextReport;
		nextReport = sbPtr->DynPtr->CollisionReportPtr;

		while(nextReport)
		{
 			if(nextReport->ObstacleSBPtr)
 			{
				if((nextReport->ObstacleSBPtr->I_SBtype==I_BehaviourAlien)||
				   ((nextReport->ObstacleSBPtr->I_SBtype==I_BehaviourMarinePlayer)
				   &&(AvP.PlayerType!=I_Marine))||
				   (nextReport->ObstacleSBPtr->I_SBtype==I_BehaviourAlienPlayer)||
				   (nextReport->ObstacleSBPtr->I_SBtype==I_BehaviourPredatorPlayer)||
				   // Another machine's player or thing: only an enemy makes him jump, not a friend or a friend's grenade
				   ((nextReport->ObstacleSBPtr->I_SBtype==I_BehaviourNetGhost)&&Marine_TargetFilter(nextReport->ObstacleSBPtr))||
				   (nextReport->ObstacleSBPtr->I_SBtype==I_BehaviourXenoborg)||
				   (nextReport->ObstacleSBPtr->I_SBtype==I_BehaviourPredatorAlien)||
				   (nextReport->ObstacleSBPtr->I_SBtype==I_BehaviourQueenAlien)||
				   (nextReport->ObstacleSBPtr->I_SBtype==I_BehaviourFaceHugger))
					{
					marineStatusPointer->suspicious=MARINE_PARANOIA_TIME;
					marineStatusPointer->suspect_point=nextReport->ObstacleSBPtr->DynPtr->Position;
					/* Set this to zero when you get a *new* suspicion. */
					marineStatusPointer->previous_suspicion=0;
					marineStatusPointer->using_squad_suspicion=0;
					if (marineStatusPointer->Android==0) {
						marineStatusPointer->Courage-=(NormalFrameTime>>1);
					}
				}
			}
 			nextReport = nextReport->NextCollisionReportPtr;
		}
	}

	/* Blinking! */
	if (marineStatusPointer->behaviourState!=MBS_Dying) {
		if (marineStatusPointer->Expression<3) {
			if (marineStatusPointer->incidentFlag) {
				if ((FastRandom()&65535)<24000) {
					switch (marineStatusPointer->Expression) {
						default:
							GLOBALASSERT(0);
							break;
						case 0:
							Marine_SwitchExpression(sbPtr,3);
							break;
						case 1:
							Marine_SwitchExpression(sbPtr,4);
							break;
						case 2:
							Marine_SwitchExpression(sbPtr,5);
							break;
					}
					marineStatusPointer->Blink=0;
				}
			}
		} else if (marineStatusPointer->Expression>=3) {
			if (marineStatusPointer->Blink>=0) {
				marineStatusPointer->Blink+=NormalFrameTime;
				if (marineStatusPointer->Blink>(ONE_FIXED/7)) {
					switch (marineStatusPointer->Expression) {
						default:
							GLOBALASSERT(0);
							break;
						case 3:
							Marine_SwitchExpression(sbPtr,0);
							break;
						case 4:
							Marine_SwitchExpression(sbPtr,1);
							break;
						case 5:
							Marine_SwitchExpression(sbPtr,2);
							break;
					}
				}
			}
		}
	}

	/* Now hearing. */

	DoMarineHearing(sbPtr);

	/* That was senses. Now courage. */
	if (marineStatusPointer->Android==0) {

		if ((marineStatusPointer->Target==NULL)&&(marineStatusPointer->suspicious==0)) {
			marineStatusPointer->Courage+=MUL_FIXED(NormalFrameTime,300);
		}

		marineStatusPointer->Courage+=NpcSquad.Squad_Delta_Morale;

		if (marineStatusPointer->Courage>=(ONE_FIXED<<1)) {
			marineStatusPointer->Courage=(ONE_FIXED<<1);
		} else if (marineStatusPointer->Courage<0) {
			marineStatusPointer->Courage=0;
		}
	} else {
		marineStatusPointer->Courage=ONE_FIXED;
	}

	/* Dead yet? */

	if (marineStatusPointer->GibbFactor) {
		/* If you're gibbed, you're dead. */
		sbPtr->SBDamageBlock.Health = 0;
	}

	if (sbPtr->SBDamageBlock.IsOnFire) {

		CauseDamageToObject(sbPtr,&firedamage,NormalFrameTime,NULL);

		if (sbPtr->I_SBtype==I_BehaviourNetCorpse) {
			/* Gettin' out of here... */
			return;
		}

		if (marineStatusPointer->Mission!=MM_RunAroundOnFire) {
			if (marineStatusPointer->Android==0) {
				Convert_To_RunningOnFire(sbPtr);
			} else {
				/* Handle sound for an android. */
				if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) {
					Sound_Update3d(marineStatusPointer->soundHandle,&(sbPtr->DynPtr->Position));
				} else {
					/* No sound on the handle: start the fire sound. (This used to test
					ActiveSounds[soundHandle].soundIndex!=SID_FIRE first, i.e. ActiveSounds[-1], and call
					Sound_Stop(-1), which returns at once for a negative handle.) */
				 	Sound_Play(SID_FIRE,"dlev",&(sbPtr->DynPtr->Position),&marineStatusPointer->soundHandle,127);
				}
			}
		}

	}

	/* Mission Control! */

	if ((ShowSquadState)||((sbPtr->SBdptr)&&(ShowNearSquad))) {
		if (sbPtr->name) {
			PrintDebuggingText("%s: ",sbPtr->name);
		} else {
			PrintDebuggingText("Unnamed: ");
		}
		if (marineStatusPointer->suspicious) {
			PrintDebuggingText("Suspicious %d ",marineStatusPointer->suspicious);
		}
	}

	if ((marineStatusPointer->Mission!=MM_NonCom)&&(marineStatusPointer->Mission!=MM_RunAroundOnFire)) {
		if (marineStatusPointer->My_Weapon->WeaponFireFunction==NULL) {
			LOGDXFMT(("Marine Weapon ID = %d\n",marineStatusPointer->My_Weapon->id));
			LOGDXFMT(("Mission %d\n",marineStatusPointer->Mission));
		}
		GLOBALASSERT(marineStatusPointer->My_Weapon->WeaponFireFunction);
	}

	switch (marineStatusPointer->Mission) {
		case (MM_Wait_Then_Wander):
		case (MM_Wander):
		{
			WanderMission_Control(sbPtr);
			break;
		}
		case (MM_Guard):
		{
			GuardMission_Control(sbPtr);
			break;
		}
		case (MM_LocalGuard):
		{
			LocalGuardMission_Control(sbPtr);
			break;
		}
		case (MM_NonCom):
		{
			LoiterMission_Control(sbPtr);
			break;
		}
		case (MM_Pathfinder):
		{
			PathfinderMission_Control(sbPtr);
			break;
		}
		case (MM_RunAroundOnFire):
		{
			RunAroundOnFireMission_Control(sbPtr);
			break;
		}
		default:
		{
			GLOBALASSERT(0);
			break;
		}
	}

	if (TERROR_MODE) {
		if ((marineStatusPointer->behaviourState!=MBS_PanicFire)
			&&(marineStatusPointer->behaviourState!=MBS_PanicReloading)
			&&(marineStatusPointer->behaviourState!=MBS_Retreating)
			&&(marineStatusPointer->behaviourState!=MBS_Approaching)
			&&(marineStatusPointer->behaviourState!=MBS_GetWeapon)
			&&(marineStatusPointer->behaviourState!=MBS_Taunting)
			&&(marineStatusPointer->behaviourState!=MBS_Avoidance)
			&&(marineStatusPointer->behaviourState!=MBS_Dying)
			) {
			Marine_Enter_Retreat_State(sbPtr);
		}
	}

	if (marineStatusPointer->My_Weapon->id==MNPCW_Minigun) {
		DELTA_CONTROLLER *mgd=Get_Delta_Sequence(&marineStatusPointer->HModelController,"Minigun");
		if (mgd) {
			NPC_Maintain_Minigun(sbPtr,mgd);
		}
	}

	/* if we have actually died, we need to remove the strategyblock... so
	do this here */
	if((marineStatusPointer->behaviourState == MBS_Dying)&&(marineStatusPointer->stateTimer <= 0)) {

		if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) Sound_Stop(marineStatusPointer->soundHandle);
		if(marineStatusPointer->soundHandle2!=SOUND_NOACTIVEINDEX) Sound_Stop(marineStatusPointer->soundHandle2);

		DestroyAnyStrategyBlock(sbPtr);
	}

	marineStatusPointer->lastmodule=sbPtr->containingModule->m_aimodule;

	if (sbPtr->SBdptr) {
		/* I reckon only near trackers wheep. */
		if (tracker_noise==1) {
			Sound_Play(SID_TRACKER_CLICK,"d",&sbPtr->DynPtr->Position);
		} else if (tracker_noise==2) {
			Sound_Play(SID_TRACKER_WHEEP,"d",&sbPtr->DynPtr->Position);
		}
	}

	/* Update squad stats. */
	if ((marineStatusPointer->behaviourState==MBS_Responding)
		||((marineStatusPointer->behaviourState==MBS_Avoidance)
			&&(marineStatusPointer->lastState==MBS_Responding))) {

		NpcSquad.Alt_RespondingMarines++;
	}

	if ((marineStatusPointer->Mission==MM_RunAroundOnFire)
		&&(sbPtr->SBdptr)) {

		NpcSquad.Alt_NearBurningMarines++;
	}

	if ((sbPtr->SBdptr)&&(
		(marineStatusPointer->behaviourState==MBS_Retreating)
		||(marineStatusPointer->Mission==MM_RunAroundOnFire)
		)) {
		/* Burning marines are considered panicked, too. */

		NpcSquad.Alt_NearPanickedMarines++;
	}

	if ((sbPtr->SBdptr)&&(marineStatusPointer->My_Weapon->ARealMarine)&&(
		(marineStatusPointer->behaviourState!=MBS_Retreating)
		&&(marineStatusPointer->behaviourState!=MBS_Dying)
		)) {

		NpcSquad.Alt_NearUnpanickedMarines++;
	}

	/* Make marines heal, really slowly? */
	HModel_Regen(&marineStatusPointer->HModelController,(120*ONE_FIXED));
	/* Two minutes.  Only heals sections, too. */

	/* Change the face if we can... */
	Marine_UpdateFace(sbPtr);

	/* And finally, update lastframe flag. */
	Marine_ConsiderFallingDamage(sbPtr);

}

// EndMarineMuzzleFlash: Takes away the flash of the marine's gun, and stops the firing sound with a short sound that ends it.
void EndMarineMuzzleFlash(STRATEGYBLOCK *sbPtr) {

	MARINE_STATUS_BLOCK *marineStatusPointer;

	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	if(marineStatusPointer->myGunFlash)
	{
		RemoveNPCGunFlashEffect(marineStatusPointer->myGunFlash);
		marineStatusPointer->myGunFlash = NULL;
	}

	if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) {
		Sound_Stop(marineStatusPointer->soundHandle);
		Sound_Play(marineStatusPointer->My_Weapon->EndSound,"d",&(sbPtr->DynPtr->Position));
	}

}

// InitMission: Gives the marine his mission and the state it starts in: running about on fire starts wandering; a guard starts on sentry duty; a local guard, a marine with no weapon to fire and one who waits then wanders start waiting; a pathfinder starts pathfinding; a wanderer starts by approaching.
void InitMission(STRATEGYBLOCK *sbPtr,MARINE_MISSION mission) {

	MARINE_STATUS_BLOCK *marineStatus;

	marineStatus = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatus);

	switch (mission) {
		case MM_RunAroundOnFire:
			marineStatus->Mission=MM_RunAroundOnFire;
   			marineStatus->behaviourState = MBS_Wandering;
			marineStatus->lastState = MBS_Waiting;
			/* Shouldn't need a sequence force. */
			break;
		case MM_Guard:
			marineStatus->Mission=MM_Guard;
   			marineStatus->behaviourState = MBS_Sentry;
			marineStatus->lastState = MBS_Waiting;
			Marine_Enter_SentryMode_State(sbPtr);
			break;
		case MM_LocalGuard:
			marineStatus->Mission=MM_LocalGuard;
   			marineStatus->behaviourState = MBS_Waiting;
			marineStatus->lastState = MBS_Waiting;
			Marine_Enter_Wait_State(sbPtr);
			break;
		case MM_NonCom:
			marineStatus->Mission=MM_NonCom;
   			marineStatus->behaviourState = MBS_Waiting;
			marineStatus->lastState = MBS_Waiting;
			Marine_Enter_Wait_State(sbPtr);
			break;
		case MM_Wait_Then_Wander:
			marineStatus->Mission=MM_Wait_Then_Wander;
   			marineStatus->behaviourState = MBS_Waiting;
			marineStatus->lastState = MBS_Waiting;
			Marine_Enter_Wait_State(sbPtr);
			break;
		case MM_Pathfinder:
			marineStatus->Mission=MM_Pathfinder;
   			marineStatus->behaviourState = MBS_Pathfinding;
			marineStatus->lastState = MBS_Waiting;
			Marine_Enter_Pathfinder_State(sbPtr);
			break;
		case MM_Wander:
		default:
			marineStatus->Mission=MM_Wander;
   			marineStatus->behaviourState = MBS_Approaching;
			marineStatus->lastState = MBS_Waiting;
			Marine_Enter_Approach_State(sbPtr);
			break;
	}

}

// WanderMission_Control: Runs a marine on the wandering mission (and one who waits until seen, then wanders) for one frame: the function for his state is run, the near one when he is drawn and the far one when he is not (or the one state both share), and what it asks for is acted on by WanderMission_SwitchState. A dying marine plays his death. One that is not drawn opens a proximity door he is in. It writes a line about what he is doing when ShowSquadState or ShowNearSquad is on.
void WanderMission_Control(STRATEGYBLOCK *sbPtr) {

	MARINE_STATUS_BLOCK *marineStatusPointer;
	STATE_RETURN_CONDITION state_result;
	int marineIsNear;

	LOCALASSERT(sbPtr);
	LOCALASSERT(sbPtr->containingModule);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
    LOCALASSERT(marineStatusPointer);


	/* Current Behaviour. */

	if(sbPtr->SBdptr) {
		marineIsNear=1;
		LOCALASSERT(ModuleCurrVisArray[(sbPtr->containingModule->m_index)]);
	} else {
		marineIsNear=0;
	}

	{

		if ((ShowSquadState)||((marineIsNear)&&(ShowNearSquad))) {
			if (marineStatusPointer->Mission==MM_Wait_Then_Wander) {
				/* A bit of a cheat. */
				PrintDebuggingText("Wait Then ");
			}
		}

		switch(marineStatusPointer->behaviourState)
		{
			case(MBS_Approaching):
			{
				if ((ShowSquadState)||((marineIsNear)&&(ShowNearSquad))) {
					PrintDebuggingText("Wander marine approach in %s: %d\n",sbPtr->containingModule->name,marineStatusPointer->Courage);
				}

				if(marineIsNear) {
					state_result=Execute_MNS_Approach(sbPtr);
					CentreMarineElevation(sbPtr);
				} else {
					state_result=Execute_MFS_Approach(sbPtr);
				}
				WanderMission_SwitchState(sbPtr,state_result);
				break;
			}
			case(MBS_Firing):
			{
				if ((ShowSquadState)||((marineIsNear)&&(ShowNearSquad))) {
					PrintDebuggingText("Wander marine firing in %s: %d\n",sbPtr->containingModule->name,marineStatusPointer->Courage);
				}

				if (marineIsNear) {
					state_result=(*marineStatusPointer->My_Weapon->WeaponFireFunction)(sbPtr);
					SetMarineElevation(sbPtr);
				} else {
					state_result=Execute_MFS_Firing(sbPtr);
				}
				WanderMission_SwitchState(sbPtr,state_result);
				break;
			}
			case(MBS_PumpAction):
			{
				if ((ShowSquadState)||((marineIsNear)&&(ShowNearSquad))) {
					PrintDebuggingText("Wander marine pump action in %s: %d\n",sbPtr->containingModule->name,marineStatusPointer->Courage);
				}

				if (marineIsNear) {
					state_result=Execute_MNS_PumpAction(sbPtr);
					CentreMarineElevation(sbPtr);
				} else {
					state_result=Execute_MNS_PumpAction(sbPtr);
				}
				WanderMission_SwitchState(sbPtr,state_result);
				break;
			}
			case(MBS_PanicFire):
			{
				if ((ShowSquadState)||((marineIsNear)&&(ShowNearSquad))) {
					PrintDebuggingText("Wander marine panic firing in %s: %d\n",sbPtr->containingModule->name,marineStatusPointer->Courage);
				}

				if (marineIsNear) {
					state_result=(*marineStatusPointer->My_Weapon->WeaponPanicFireFunction)(sbPtr);
					CentreMarineElevation(sbPtr);
				} else {
					state_result=Execute_MFS_Firing(sbPtr);
				}
				WanderMission_SwitchState(sbPtr,state_result);
				break;
			}
			case(MBS_Avoidance):
			{
				if ((ShowSquadState)||((marineIsNear)&&(ShowNearSquad))) {
					PrintDebuggingText("Wander marine ");
					switch (marineStatusPointer->avoidanceManager.substate) {
						default:
						case AvSS_FreeMovement:
							PrintDebuggingText("Avoidance Level 0");
							break;
						case AvSS_FirstAvoidance:
							PrintDebuggingText("Avoidance Level 1");
							break;
						case AvSS_SecondAvoidance:
							PrintDebuggingText("Avoidance Level 2");
							break;
						case AvSS_ThirdAvoidance:
							PrintDebuggingText("Avoidance Level 3");
							break;
					}
					PrintDebuggingText(" in %s: %d\n",sbPtr->containingModule->name,marineStatusPointer->Courage);
				}
				if(marineIsNear) {
					state_result=Execute_MNS_Avoidance(sbPtr);
					CentreMarineElevation(sbPtr);
				} else {
					state_result=Execute_MFS_Avoidance(sbPtr);
				}
				WanderMission_SwitchState(sbPtr,state_result);
				break;
			}
			case(MBS_Wandering):
			{
				if ((ShowSquadState)||((marineIsNear)&&(ShowNearSquad))) {
					PrintDebuggingText("Wander marine wander in %s: %d\n",sbPtr->containingModule->name,marineStatusPointer->Courage);
				}

				if (marineIsNear) {
					state_result=Execute_MNS_Wander(sbPtr);
					CentreMarineElevation(sbPtr);
				} else {
					state_result=Execute_MFS_Wander(sbPtr);
				}
				WanderMission_SwitchState(sbPtr,state_result);
				break;
			}
			case(MBS_Responding):
			{
				/* Closest to hunt. */
				if ((ShowSquadState)||((marineIsNear)&&(ShowNearSquad))) {
					PrintDebuggingText("Wander marine responding in %s: %d\n",sbPtr->containingModule->name,marineStatusPointer->Courage);
				}

				if (marineIsNear) {
					state_result=Execute_MNS_Respond(sbPtr);
					CentreMarineElevation(sbPtr);
				} else {
					state_result=Execute_MFS_Respond(sbPtr);
				}
				WanderMission_SwitchState(sbPtr,state_result);
				break;
			}
			case(MBS_Retreating):
			{
				/* Real men never retreat! */
				if ((ShowSquadState)||((marineIsNear)&&(ShowNearSquad))) {
					PrintDebuggingText("Wander marine Retreating in %s: %d\n",sbPtr->containingModule->name,marineStatusPointer->Courage);
				}

				if (marineIsNear) {
					state_result=Execute_MNS_Retreat(sbPtr);
					CentreMarineElevation(sbPtr);
				} else {
					state_result=Execute_MFS_Retreat(sbPtr);
				}
				WanderMission_SwitchState(sbPtr,state_result);
				break;
			}
			case(MBS_Waiting):
			{
				if ((ShowSquadState)||((marineIsNear)&&(ShowNearSquad))) {
					PrintDebuggingText("Wander marine wait in %s: %d\n",sbPtr->containingModule->name,marineStatusPointer->Courage);
				}

				if (marineIsNear) {
					state_result=Execute_MNS_Wait(sbPtr);
					CentreMarineElevation(sbPtr);
				} else {
					state_result=Execute_MFS_Wait(sbPtr);
				}
				WanderMission_SwitchState(sbPtr,state_result);
				break;
			}
			case(MBS_Sentry):
			{
				if ((ShowSquadState)||((marineIsNear)&&(ShowNearSquad))) {
					PrintDebuggingText("Wander marine sentry in %s: %d\n",sbPtr->containingModule->name,marineStatusPointer->Courage);
				}
				GLOBALASSERT(0);
				if(marineIsNear) {
					state_result=Execute_MNS_SentryMode(sbPtr);
					CentreMarineElevation(sbPtr);
				} else {
					state_result=Execute_MFS_Wait(sbPtr);
				}
				WanderMission_SwitchState(sbPtr,state_result);
				break;
			}
			case(MBS_Dying):
			{
				if ((ShowSquadState)||((marineIsNear)&&(ShowNearSquad))) {
					PrintDebuggingText("Wander marine dying in %s\n",sbPtr->containingModule->name);
				}

				Execute_Dying(sbPtr);
/*
				if (marineIsNear) {
					Execute_Dying(sbPtr);
				} else {
					Execute_Dying(sbPtr);
				}
*/
				break;
			}
			case(MBS_Taunting):
			{
				if ((ShowSquadState)||((marineIsNear)&&(ShowNearSquad))) {
					PrintDebuggingText("Wander marine taunt in %s: %d\n",sbPtr->containingModule->name,marineStatusPointer->Courage);
				}

				if(marineIsNear) {
					state_result=Execute_MNS_Taunting(sbPtr);
					CentreMarineElevation(sbPtr);
				} else {
					state_result=Execute_MNS_Taunting(sbPtr);
				}
				WanderMission_SwitchState(sbPtr,state_result);
				break;
			}
			case(MBS_Reloading):
			{
				if ((ShowSquadState)||((marineIsNear)&&(ShowNearSquad))) {
					PrintDebuggingText("Wander marine reloading in %s: %d\n",sbPtr->containingModule->name,marineStatusPointer->Courage);
				}

				if(marineIsNear) {
					state_result=Execute_MNS_Reloading(sbPtr);
					CentreMarineElevation(sbPtr);
				} else {
					state_result=Execute_MNS_Reloading(sbPtr);
				}
				WanderMission_SwitchState(sbPtr,state_result);
				break;
			}
			case(MBS_PanicReloading):
			{
				if ((ShowSquadState)||((marineIsNear)&&(ShowNearSquad))) {
					PrintDebuggingText("Wander marine panic reloading in %s: %d\n",sbPtr->containingModule->name,marineStatusPointer->Courage);
				}

				if(marineIsNear) {
					state_result=Execute_MNS_PanicReloading(sbPtr);
					CentreMarineElevation(sbPtr);
				} else {
					state_result=Execute_MNS_PanicReloading(sbPtr);
				}
				WanderMission_SwitchState(sbPtr,state_result);
				break;
			}
			case(MBS_GetWeapon):
			{
				if ((ShowSquadState)||((marineIsNear)&&(ShowNearSquad))) {
					PrintDebuggingText("Wander marine get weapon in %s: %d\n",sbPtr->containingModule->name,marineStatusPointer->Courage);
				}

				if(marineIsNear) {
					state_result=Execute_MNS_GetWeapon(sbPtr);
					CentreMarineElevation(sbPtr);
				} else {
					state_result=Execute_MNS_GetWeapon(sbPtr);
				}
				WanderMission_SwitchState(sbPtr,state_result);
				break;
			}
			case MBS_Returning:
			case MBS_Pathfinding:
			{
				/* How the hell did you get here?!? */
				Marine_Enter_Wander_State(sbPtr);
				break;
			}
			case(MBS_AcidAvoidance):
			{
				if ((ShowSquadState)||((marineIsNear)&&(ShowNearSquad))) {
					PrintDebuggingText("Wander marine acid avoidance in %s: %d\n",sbPtr->containingModule->name,marineStatusPointer->Courage);
				}

				if (marineIsNear) {
					state_result=Execute_MNS_AcidAvoidance(sbPtr);
					CentreMarineElevation(sbPtr);
				} else {
					Marine_Enter_Wait_State(sbPtr);
					break;
				}
				WanderMission_SwitchState(sbPtr,state_result);
				break;
			}
			default:
			{
				LOGDXFMT(("Marine in unsupported state %d!\n",marineStatusPointer->behaviourState));
				LOCALASSERT(1==0);
			}
		}
	}

	if (!marineIsNear) {

		/* check here to see if marine is in a proximity door - if so, trigger it to open. */
		{
			MODULEDOORTYPE doorType = ModuleIsADoor(sbPtr->containingModule);

			if(doorType == MDT_ProxDoor)
				((PROXDOOR_BEHAV_BLOCK *)sbPtr->containingModule->m_sbptr->SBdataptr)->marineTrigger = 1;
		}

		/* lastly, do a containment test: to make sure that we are inside a module. */
		#if UseLocalAssert
		{
			VECTORCH localCoords;
			MODULE *thisModule = sbPtr->containingModule;

			LOCALASSERT(thisModule);

			localCoords = sbPtr->DynPtr->Position;
			localCoords.vx -= thisModule->m_world.vx;
			localCoords.vy -= thisModule->m_world.vy;
			localCoords.vz -= thisModule->m_world.vz;

			if(PointIsInModule(thisModule, &localCoords)==0)
			{
				textprint("FAR MARINE MODULE CONTAINMENT FAILURE \n");
				LOCALASSERT(1==0);
			}
		}
		#endif
	}
}

// PathfinderMission_Control: Runs a marine on the pathfinder mission, who follows a path of waypoints from the level, for one frame: the same as WanderMission_Control, with pathfinding as a state of its own, and PathfinderMission_SwitchState to act on what he asks for.
void PathfinderMission_Control(STRATEGYBLOCK *sbPtr) {

	MARINE_STATUS_BLOCK *marineStatusPointer;
	STATE_RETURN_CONDITION state_result;
	int marineIsNear;

	LOCALASSERT(sbPtr);
	LOCALASSERT(sbPtr->containingModule);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
    LOCALASSERT(marineStatusPointer);


	/* Current Behaviour. */

	if(sbPtr->SBdptr) {
		marineIsNear=1;
		LOCALASSERT(ModuleCurrVisArray[(sbPtr->containingModule->m_index)]);
	} else {
		marineIsNear=0;
	}

	{

		switch(marineStatusPointer->behaviourState)
		{
			case(MBS_Approaching):
			{
				if ((ShowSquadState)||((marineIsNear)&&(ShowNearSquad))) {
					PrintDebuggingText("Pathfinder marine approach in %s: %d\n",sbPtr->containingModule->name,marineStatusPointer->Courage);
				}

				if(marineIsNear) {
					state_result=Execute_MNS_Approach(sbPtr);
					CentreMarineElevation(sbPtr);
				} else {
					state_result=Execute_MFS_Approach(sbPtr);
				}
				PathfinderMission_SwitchState(sbPtr,state_result);
				break;
			}
			case(MBS_Firing):
			{
				if ((ShowSquadState)||((marineIsNear)&&(ShowNearSquad))) {
					PrintDebuggingText("Pathfinder marine firing in %s: %d\n",sbPtr->containingModule->name,marineStatusPointer->Courage);
				}

				if (marineIsNear) {
					state_result=(*marineStatusPointer->My_Weapon->WeaponFireFunction)(sbPtr);
					SetMarineElevation(sbPtr);
				} else {
					state_result=Execute_MFS_Firing(sbPtr);
				}
				PathfinderMission_SwitchState(sbPtr,state_result);
				break;
			}
			case(MBS_PumpAction):
			{
				if ((ShowSquadState)||((marineIsNear)&&(ShowNearSquad))) {
					PrintDebuggingText("Pathfinder marine pump action in %s: %d\n",sbPtr->containingModule->name,marineStatusPointer->Courage);
				}

				if (marineIsNear) {
					state_result=Execute_MNS_PumpAction(sbPtr);
					CentreMarineElevation(sbPtr);
				} else {
					state_result=Execute_MNS_PumpAction(sbPtr);
				}
				PathfinderMission_SwitchState(sbPtr,state_result);
				break;
			}
			case(MBS_PanicFire):
			{
				if ((ShowSquadState)||((marineIsNear)&&(ShowNearSquad))) {
					PrintDebuggingText("Pathfinder marine panic firing in %s: %d\n",sbPtr->containingModule->name,marineStatusPointer->Courage);
				}

				if (marineIsNear) {
					state_result=(*marineStatusPointer->My_Weapon->WeaponPanicFireFunction)(sbPtr);
					CentreMarineElevation(sbPtr);
				} else {
					state_result=Execute_MFS_Firing(sbPtr);
				}
				PathfinderMission_SwitchState(sbPtr,state_result);
				break;
			}
			case(MBS_Avoidance):
			{
				if ((ShowSquadState)||((marineIsNear)&&(ShowNearSquad))) {
					PrintDebuggingText("Pathfinder marine ");
					switch (marineStatusPointer->avoidanceManager.substate) {
						default:
						case AvSS_FreeMovement:
							PrintDebuggingText("Avoidance Level 0");
							break;
						case AvSS_FirstAvoidance:
							PrintDebuggingText("Avoidance Level 1");
							break;
						case AvSS_SecondAvoidance:
							PrintDebuggingText("Avoidance Level 2");
							break;
						case AvSS_ThirdAvoidance:
							PrintDebuggingText("Avoidance Level 3");
							break;
					}
					PrintDebuggingText(" in %s: %d\n",sbPtr->containingModule->name,marineStatusPointer->Courage);
				}
				if(marineIsNear) {
					state_result=Execute_MNS_Avoidance(sbPtr);
					CentreMarineElevation(sbPtr);
				} else {
					state_result=Execute_MFS_Avoidance(sbPtr);
				}
				PathfinderMission_SwitchState(sbPtr,state_result);
				break;
			}
			case(MBS_Wandering):
			{
				if ((ShowSquadState)||((marineIsNear)&&(ShowNearSquad))) {
					PrintDebuggingText("Pathfinder marine wander in %s: %d\n",sbPtr->containingModule->name,marineStatusPointer->Courage);
				}

				if (marineIsNear) {
					state_result=Execute_MNS_Wander(sbPtr);
					CentreMarineElevation(sbPtr);
				} else {
					state_result=Execute_MFS_Wander(sbPtr);
				}
				PathfinderMission_SwitchState(sbPtr,state_result);
				break;
			}
			case(MBS_Responding):
			{
				/* Closest to hunt. */
				if ((ShowSquadState)||((marineIsNear)&&(ShowNearSquad))) {
					PrintDebuggingText("Pathfinder marine responding in %s: %d\n",sbPtr->containingModule->name,marineStatusPointer->Courage);
				}

				if (marineIsNear) {
					state_result=Execute_MNS_Respond(sbPtr);
					CentreMarineElevation(sbPtr);
				} else {
					state_result=Execute_MFS_Respond(sbPtr);
				}
				PathfinderMission_SwitchState(sbPtr,state_result);
				break;
			}
			case(MBS_Retreating):
			{
				/* Real men never retreat! */
				if ((ShowSquadState)||((marineIsNear)&&(ShowNearSquad))) {
					PrintDebuggingText("Pathfinder marine retreating in %s: %d\n",sbPtr->containingModule->name,marineStatusPointer->Courage);
				}

				if (marineIsNear) {
					state_result=Execute_MNS_Retreat(sbPtr);
					CentreMarineElevation(sbPtr);
				} else {
					state_result=Execute_MFS_Retreat(sbPtr);
				}
				PathfinderMission_SwitchState(sbPtr,state_result);
				break;
			}
			case(MBS_Waiting):
			{
				if ((ShowSquadState)||((marineIsNear)&&(ShowNearSquad))) {
					PrintDebuggingText("Pathfinder marine wait in %s: %d\n",sbPtr->containingModule->name,marineStatusPointer->Courage);
				}

				if (marineIsNear) {
					state_result=Execute_MNS_Wait(sbPtr);
					CentreMarineElevation(sbPtr);
				} else {
					state_result=Execute_MFS_Wait(sbPtr);
				}
				PathfinderMission_SwitchState(sbPtr,state_result);
				break;
			}
			case(MBS_Sentry):
			{
				if ((ShowSquadState)||((marineIsNear)&&(ShowNearSquad))) {
					PrintDebuggingText("Pathfinder marine sentry in %s: %d\n",sbPtr->containingModule->name,marineStatusPointer->Courage);
				}
				GLOBALASSERT(0);
				if(marineIsNear) {
					state_result=Execute_MNS_SentryMode(sbPtr);
					CentreMarineElevation(sbPtr);
				} else {
					state_result=Execute_MFS_Wait(sbPtr);
				}
				PathfinderMission_SwitchState(sbPtr,state_result);
				break;
			}
			case(MBS_Dying):
			{
				if ((ShowSquadState)||((marineIsNear)&&(ShowNearSquad))) {
					PrintDebuggingText("Pathfinder marine dying in %s\n",sbPtr->containingModule->name);
				}

				Execute_Dying(sbPtr);
/*
				if (marineIsNear) {
					Execute_Dying(sbPtr);
				} else {
					Execute_Dying(sbPtr);
				}
*/
				break;
			}
			case(MBS_Pathfinding):
			{
				if ((ShowSquadState)||((marineIsNear)&&(ShowNearSquad))) {
					PrintDebuggingText("Pathfinder marine pathfinding in %s: %d\n",sbPtr->containingModule->name,marineStatusPointer->Courage);
				}

				if (marineIsNear) {
					state_result=Execute_MNS_Pathfinder(sbPtr);
					CentreMarineElevation(sbPtr);
				} else {
					state_result=Execute_MFS_Pathfinder(sbPtr);
				}
				PathfinderMission_SwitchState(sbPtr,state_result);
				break;
			}
			case(MBS_Taunting):
			{
				if ((ShowSquadState)||((marineIsNear)&&(ShowNearSquad))) {
					PrintDebuggingText("Pathfinder marine taunt in %s: %d\n",sbPtr->containingModule->name,marineStatusPointer->Courage);
				}

				if(marineIsNear) {
					state_result=Execute_MNS_Taunting(sbPtr);
					CentreMarineElevation(sbPtr);
				} else {
					state_result=Execute_MNS_Taunting(sbPtr);
				}
				PathfinderMission_SwitchState(sbPtr,state_result);
				break;
			}
			case(MBS_Returning):
			{
				if ((ShowSquadState)||((marineIsNear)&&(ShowNearSquad))) {
					PrintDebuggingText("Pathfinder marine returning in %s: %d\n",sbPtr->containingModule->name,marineStatusPointer->Courage);
				}

				if (marineIsNear) {
					state_result=Execute_MNS_Return(sbPtr);
					CentreMarineElevation(sbPtr);
				} else {
					state_result=Execute_MFS_Return(sbPtr);
				}
				PathfinderMission_SwitchState(sbPtr,state_result);
				break;
			}
			case(MBS_Reloading):
			{
				if ((ShowSquadState)||((marineIsNear)&&(ShowNearSquad))) {
					PrintDebuggingText("Pathfinder marine reloading in %s: %d\n",sbPtr->containingModule->name,marineStatusPointer->Courage);
				}

				if(marineIsNear) {
					state_result=Execute_MNS_Reloading(sbPtr);
					CentreMarineElevation(sbPtr);
				} else {
					state_result=Execute_MNS_Reloading(sbPtr);
				}
				PathfinderMission_SwitchState(sbPtr,state_result);
				break;
			}
			case(MBS_PanicReloading):
			{
				if ((ShowSquadState)||((marineIsNear)&&(ShowNearSquad))) {
					PrintDebuggingText("Pathfinder marine panic reloading in %s: %d\n",sbPtr->containingModule->name,marineStatusPointer->Courage);
				}

				if(marineIsNear) {
					state_result=Execute_MNS_PanicReloading(sbPtr);
					CentreMarineElevation(sbPtr);
				} else {
					state_result=Execute_MNS_PanicReloading(sbPtr);
				}
				PathfinderMission_SwitchState(sbPtr,state_result);
				break;
			}
			case(MBS_GetWeapon):
			{
				if ((ShowSquadState)||((marineIsNear)&&(ShowNearSquad))) {
					PrintDebuggingText("Pathfinder marine get weapon in %s: %d\n",sbPtr->containingModule->name,marineStatusPointer->Courage);
				}

				if(marineIsNear) {
					state_result=Execute_MNS_GetWeapon(sbPtr);
					CentreMarineElevation(sbPtr);
				} else {
					state_result=Execute_MNS_GetWeapon(sbPtr);
				}
				PathfinderMission_SwitchState(sbPtr,state_result);
				break;
			}
			case(MBS_AcidAvoidance):
			{
				if ((ShowSquadState)||((marineIsNear)&&(ShowNearSquad))) {
					PrintDebuggingText("Prahfinder marine acid avoidance in %s: %d\n",sbPtr->containingModule->name,marineStatusPointer->Courage);
				}

				if (marineIsNear) {
					state_result=Execute_MNS_AcidAvoidance(sbPtr);
					CentreMarineElevation(sbPtr);
				} else {
					Marine_Enter_Wait_State(sbPtr);
					break;
				}
				PathfinderMission_SwitchState(sbPtr,state_result);
				break;
			}
			default:
			{
				LOGDXFMT(("Marine in unsupported state %d!\n",marineStatusPointer->behaviourState));
				LOCALASSERT(1==0);
			}
		}
	}

	if (!marineIsNear) {

		/* check here to see if marine is in a proximity door - if so, trigger it to open. */
		{
			MODULEDOORTYPE doorType = ModuleIsADoor(sbPtr->containingModule);

			if(doorType == MDT_ProxDoor)
				((PROXDOOR_BEHAV_BLOCK *)sbPtr->containingModule->m_sbptr->SBdataptr)->marineTrigger = 1;
		}

		/* lastly, do a containment test: to make sure that we are inside a module. */
		#if UseLocalAssert
		{
			VECTORCH localCoords;
			MODULE *thisModule = sbPtr->containingModule;

			LOCALASSERT(thisModule);

			localCoords = sbPtr->DynPtr->Position;
			localCoords.vx -= thisModule->m_world.vx;
			localCoords.vy -= thisModule->m_world.vy;
			localCoords.vz -= thisModule->m_world.vz;

			if(PointIsInModule(thisModule, &localCoords)==0)
			{
				textprint("FAR MARINE MODULE CONTAINMENT FAILURE \n");
				LOCALASSERT(1==0);
			}
		}
		#endif
	}
}

// GuardMission_Control: Runs a marine on guard for one frame: the function for his state is run, the near one when he is drawn and the far one when he is not, and GuardMission_SwitchState acts on what it asks for. A guard who is waiting or responding runs his sentry function while he is drawn (he stands at his post and looks about) and asks to wait again when he is not; a state a guard should not be in (returning, pathfinding) is turned into wandering.
void GuardMission_Control(STRATEGYBLOCK *sbPtr) {

	MARINE_STATUS_BLOCK *marineStatusPointer;
	STATE_RETURN_CONDITION state_result;
	int marineIsNear;

	LOCALASSERT(sbPtr);
	LOCALASSERT(sbPtr->containingModule);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
    LOCALASSERT(marineStatusPointer);

	/* Firstly, fix missionmodule. */

	if (marineStatusPointer->missionmodule==NULL) {
		marineStatusPointer->missionmodule=sbPtr->containingModule->m_aimodule;
		marineStatusPointer->my_spot=sbPtr->DynPtr->Position;
	}

	if(sbPtr->SBdptr) {
		marineIsNear=1;
		LOCALASSERT(ModuleCurrVisArray[(sbPtr->containingModule->m_index)]);
	} else {
		marineIsNear=0;
	}

	{

		switch(marineStatusPointer->behaviourState)
		{
			case(MBS_Approaching):
			{
				if ((ShowSquadState)||((marineIsNear)&&(ShowNearSquad))) {
					PrintDebuggingText("Guard marine approaching in %s: %d\n",sbPtr->containingModule->name,marineStatusPointer->Courage);
				}

				GLOBALASSERT(0);
				if (marineIsNear) {
					state_result=Execute_MNS_Approach(sbPtr);
					CentreMarineElevation(sbPtr);
				} else {
					state_result=Execute_MFS_Wander(sbPtr);
				}
				GuardMission_SwitchState(sbPtr,state_result);
				break;
			}
			case(MBS_Firing):
			{
				if ((ShowSquadState)||((marineIsNear)&&(ShowNearSquad))) {
					PrintDebuggingText("Guard marine firing in %s: %d\n",sbPtr->containingModule->name,marineStatusPointer->Courage);
				}

				if (marineIsNear) {
					state_result=(*marineStatusPointer->My_Weapon->WeaponFireFunction)(sbPtr);
					SetMarineElevation(sbPtr);
				} else {
					state_result=Execute_MFS_Firing(sbPtr);
				}
				GuardMission_SwitchState(sbPtr,state_result);
				break;
			}
			case(MBS_PumpAction):
			{
				if ((ShowSquadState)||((marineIsNear)&&(ShowNearSquad))) {
					PrintDebuggingText("Guard marine pump action in %s: %d\n",sbPtr->containingModule->name,marineStatusPointer->Courage);
				}

				if (marineIsNear) {
					state_result=Execute_MNS_PumpAction(sbPtr);
					CentreMarineElevation(sbPtr);
				} else {
					state_result=Execute_MNS_PumpAction(sbPtr);
				}
				GuardMission_SwitchState(sbPtr,state_result);
				break;
			}
			case(MBS_PanicFire):
			{
				if ((ShowSquadState)||((marineIsNear)&&(ShowNearSquad))) {
					PrintDebuggingText("Guard marine panic firing in %s: %d\n",sbPtr->containingModule->name,marineStatusPointer->Courage);
				}

				if (marineIsNear) {
					state_result=(*marineStatusPointer->My_Weapon->WeaponPanicFireFunction)(sbPtr);
					CentreMarineElevation(sbPtr);
				} else {
					state_result=Execute_MFS_Firing(sbPtr);
				}
				GuardMission_SwitchState(sbPtr,state_result);
				break;
			}
			case(MBS_Avoidance):
			{
				if ((ShowSquadState)||((marineIsNear)&&(ShowNearSquad))) {
					PrintDebuggingText("Guard marine ");
					switch (marineStatusPointer->avoidanceManager.substate) {
						default:
						case AvSS_FreeMovement:
							PrintDebuggingText("Avoidance Level 0");
							break;
						case AvSS_FirstAvoidance:
							PrintDebuggingText("Avoidance Level 1");
							break;
						case AvSS_SecondAvoidance:
							PrintDebuggingText("Avoidance Level 2");
							break;
						case AvSS_ThirdAvoidance:
							PrintDebuggingText("Avoidance Level 3");
							break;
					}
					PrintDebuggingText(" in %s: %d\n",sbPtr->containingModule->name,marineStatusPointer->Courage);
				}

				if (marineIsNear) {
					state_result=Execute_MNS_Avoidance(sbPtr);
					CentreMarineElevation(sbPtr);
				} else {
					state_result=Execute_MFS_Avoidance(sbPtr);
				}
				GuardMission_SwitchState(sbPtr,state_result);
				break;
			}
			case(MBS_Wandering):
			{
				if ((ShowSquadState)||((marineIsNear)&&(ShowNearSquad))) {
					PrintDebuggingText("Guard marine wandering in %s: %d\n",sbPtr->containingModule->name,marineStatusPointer->Courage);
				}

				if (marineIsNear) {
					state_result=Execute_MNS_Wander(sbPtr);
					CentreMarineElevation(sbPtr);
				} else {
					state_result=Execute_MFS_Wait(sbPtr);
				}
				GuardMission_SwitchState(sbPtr,state_result);
				break;
			}
			case(MBS_Retreating):
			{
				if ((ShowSquadState)||((marineIsNear)&&(ShowNearSquad))) {
					PrintDebuggingText("Guard marine retreating in %s: %d\n",sbPtr->containingModule->name,marineStatusPointer->Courage);
				}

				/* Real men never retreat! */
				if (marineIsNear) {
					state_result=Execute_MNS_Retreat(sbPtr);
					CentreMarineElevation(sbPtr);
				} else {
					state_result=Execute_MFS_Retreat(sbPtr);
				}
				GuardMission_SwitchState(sbPtr,state_result);
				break;
			}
			case(MBS_Waiting):
			{
				if ((ShowSquadState)||((marineIsNear)&&(ShowNearSquad))) {
					PrintDebuggingText("Guard marine waiting in %s: %d\n",sbPtr->containingModule->name,marineStatusPointer->Courage);
				}

				if (marineIsNear) {
					state_result=Execute_MNS_SentryMode(sbPtr);
					CentreMarineElevation(sbPtr);
				} else {
					state_result=Execute_MFS_SentryMode(sbPtr);
				}
				state_result=SRC_Request_Wait; /* Go back to sentry. */
				GuardMission_SwitchState(sbPtr,state_result);
				break;
			}
			case(MBS_Responding):
			case(MBS_Sentry):
			{
				if ((ShowSquadState)||((marineIsNear)&&(ShowNearSquad))) {
					PrintDebuggingText("Guard marine sentry in %s: %d\n",sbPtr->containingModule->name,marineStatusPointer->Courage);
				}

				if (marineIsNear) {
					state_result=Execute_MNS_SentryMode(sbPtr);
					CentreMarineElevation(sbPtr);
				} else {
					state_result=Execute_MFS_SentryMode(sbPtr);
				}
				GuardMission_SwitchState(sbPtr,state_result);
				break;
			}
			case(MBS_Dying):
			{
				if ((ShowSquadState)||((marineIsNear)&&(ShowNearSquad))) {
					PrintDebuggingText("Guard marine dying in %s\n",sbPtr->containingModule->name);
				}

				Execute_Dying(sbPtr);
/*
				if (marineIsNear) {
					Execute_Dying(sbPtr);
				} else {
					Execute_Dying(sbPtr);
				}
*/
				break;
			}
			case(MBS_Taunting):
			{
				if ((ShowSquadState)||((marineIsNear)&&(ShowNearSquad))) {
					PrintDebuggingText("Guard marine taunt in %s: %d\n",sbPtr->containingModule->name,marineStatusPointer->Courage);
				}

				if(marineIsNear) {
					state_result=Execute_MNS_Taunting(sbPtr);
					CentreMarineElevation(sbPtr);
				} else {
					state_result=Execute_MNS_Taunting(sbPtr);
				}
				GuardMission_SwitchState(sbPtr,state_result);
				break;
			}
			case(MBS_Reloading):
			{
				if ((ShowSquadState)||((marineIsNear)&&(ShowNearSquad))) {
					PrintDebuggingText("Guard marine reloading in %s: %d\n",sbPtr->containingModule->name,marineStatusPointer->Courage);
				}

				if(marineIsNear) {
					state_result=Execute_MNS_Reloading(sbPtr);
					CentreMarineElevation(sbPtr);
				} else {
					state_result=Execute_MNS_Reloading(sbPtr);
				}
				GuardMission_SwitchState(sbPtr,state_result);
				break;
			}
			case(MBS_PanicReloading):
			{
				if ((ShowSquadState)||((marineIsNear)&&(ShowNearSquad))) {
					PrintDebuggingText("Guard marine panic reloading in %s: %d\n",sbPtr->containingModule->name,marineStatusPointer->Courage);
				}

				if(marineIsNear) {
					state_result=Execute_MNS_PanicReloading(sbPtr);
					CentreMarineElevation(sbPtr);
				} else {
					state_result=Execute_MNS_PanicReloading(sbPtr);
				}
				GuardMission_SwitchState(sbPtr,state_result);
				break;
			}
			case(MBS_GetWeapon):
			{
				if ((ShowSquadState)||((marineIsNear)&&(ShowNearSquad))) {
					PrintDebuggingText("Guard marine get weapon in %s: %d\n",sbPtr->containingModule->name,marineStatusPointer->Courage);
				}

				if(marineIsNear) {
					state_result=Execute_MNS_GetWeapon(sbPtr);
					CentreMarineElevation(sbPtr);
				} else {
					state_result=Execute_MNS_GetWeapon(sbPtr);
				}
				GuardMission_SwitchState(sbPtr,state_result);
				break;
			}
			case MBS_Returning:
			case MBS_Pathfinding:
			{
				/* How the hell did you get here?!? */
				Marine_Enter_Wander_State(sbPtr);
				break;
			}
			case(MBS_AcidAvoidance):
			{
				if ((ShowSquadState)||((marineIsNear)&&(ShowNearSquad))) {
					PrintDebuggingText("Guard marine acid avoidance in %s: %d\n",sbPtr->containingModule->name,marineStatusPointer->Courage);
				}

				if (marineIsNear) {
					state_result=Execute_MNS_AcidAvoidance(sbPtr);
					CentreMarineElevation(sbPtr);
				} else {
					Marine_Enter_Wait_State(sbPtr);
					break;
				}
				GuardMission_SwitchState(sbPtr,state_result);
				break;
			}
			default:
			{
				LOGDXFMT(("Guard marine in unsupported state %d!\n",marineStatusPointer->behaviourState));
				LOCALASSERT(1==0);
			}
		}
	}

	if (!marineIsNear) {

		/* check here to see if marine is in a proximity door - if so, trigger it to open. */
		{
			MODULEDOORTYPE doorType = ModuleIsADoor(sbPtr->containingModule);

			if(doorType == MDT_ProxDoor)
				((PROXDOOR_BEHAV_BLOCK *)sbPtr->containingModule->m_sbptr->SBdataptr)->marineTrigger = 1;
		}

		/* lastly, do a containment test: to make sure that we are inside a module. */
		#if UseLocalAssert
		{
			VECTORCH localCoords;
			MODULE *thisModule = sbPtr->containingModule;

			LOCALASSERT(thisModule);

			localCoords = sbPtr->DynPtr->Position;
			localCoords.vx -= thisModule->m_world.vx;
			localCoords.vy -= thisModule->m_world.vy;
			localCoords.vz -= thisModule->m_world.vz;

			if(PointIsInModule(thisModule, &localCoords)==0)
			{
				textprint("FAR MARINE MODULE CONTAINMENT FAILURE \n");
				LOCALASSERT(1==0);
			}
		}
		#endif
	}

}

// LocalGuardMission_Control: Runs a marine who guards his own module for one frame: the function for his state is run, the near one when he is drawn and the far one when he is not, and LocalGuardMission_SwitchState acts on what it asks for. He can respond to something and return to his module; a pathfinding state, which he should not be in, becomes returning.
void LocalGuardMission_Control(STRATEGYBLOCK *sbPtr) {

	MARINE_STATUS_BLOCK *marineStatusPointer;
	STATE_RETURN_CONDITION state_result;
	int marineIsNear;

	LOCALASSERT(sbPtr);
	LOCALASSERT(sbPtr->containingModule);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
    LOCALASSERT(marineStatusPointer);

	/* Firstly, fix missionmodule. */

	if (marineStatusPointer->missionmodule==NULL) {
		marineStatusPointer->missionmodule=sbPtr->containingModule->m_aimodule;
	}

	if(sbPtr->SBdptr) {
		marineIsNear=1;
		LOCALASSERT(ModuleCurrVisArray[(sbPtr->containingModule->m_index)]);
	} else {
		marineIsNear=0;
	}

	{

		switch(marineStatusPointer->behaviourState)
		{
			case(MBS_Approaching):
			{
				if ((ShowSquadState)||((marineIsNear)&&(ShowNearSquad))) {
					PrintDebuggingText("Local Guard marine approaching in %s: %d\n",sbPtr->containingModule->name,marineStatusPointer->Courage);
				}

				if (marineIsNear) {
					state_result=Execute_MNS_Approach(sbPtr);
					CentreMarineElevation(sbPtr);
				} else {
					state_result=Execute_MFS_Wander(sbPtr);
				}
				LocalGuardMission_SwitchState(sbPtr,state_result);
				break;
			}
			case(MBS_Firing):
			{
				if ((ShowSquadState)||((marineIsNear)&&(ShowNearSquad))) {
					PrintDebuggingText("Local Guard marine firing in %s: %d\n",sbPtr->containingModule->name,marineStatusPointer->Courage);
				}

				if (marineIsNear) {
					state_result=(*marineStatusPointer->My_Weapon->WeaponFireFunction)(sbPtr);
					SetMarineElevation(sbPtr);
				} else {
					state_result=Execute_MFS_Firing(sbPtr);
				}
				LocalGuardMission_SwitchState(sbPtr,state_result);
				break;
			}
			case(MBS_PumpAction):
			{
				if ((ShowSquadState)||((marineIsNear)&&(ShowNearSquad))) {
					PrintDebuggingText("Local Guard marine pump action in %s: %d\n",sbPtr->containingModule->name,marineStatusPointer->Courage);
				}

				if (marineIsNear) {
					state_result=Execute_MNS_PumpAction(sbPtr);
					CentreMarineElevation(sbPtr);
				} else {
					state_result=Execute_MNS_PumpAction(sbPtr);
				}
				LocalGuardMission_SwitchState(sbPtr,state_result);
				break;
			}
			case(MBS_PanicFire):
			{
				if ((ShowSquadState)||((marineIsNear)&&(ShowNearSquad))) {
					PrintDebuggingText("Local Guard marine panic firing in %s: %d\n",sbPtr->containingModule->name,marineStatusPointer->Courage);
				}

				if (marineIsNear) {
					state_result=(*marineStatusPointer->My_Weapon->WeaponPanicFireFunction)(sbPtr);
					CentreMarineElevation(sbPtr);
				} else {
					state_result=Execute_MFS_Firing(sbPtr);
				}
				LocalGuardMission_SwitchState(sbPtr,state_result);
				break;
			}
			case(MBS_Avoidance):
			{
				if ((ShowSquadState)||((marineIsNear)&&(ShowNearSquad))) {
					PrintDebuggingText("Local Guard marine ");
					switch (marineStatusPointer->avoidanceManager.substate) {
						default:
						case AvSS_FreeMovement:
							PrintDebuggingText("Avoidance Level 0");
							break;
						case AvSS_FirstAvoidance:
							PrintDebuggingText("Avoidance Level 1");
							break;
						case AvSS_SecondAvoidance:
							PrintDebuggingText("Avoidance Level 2");
							break;
						case AvSS_ThirdAvoidance:
							PrintDebuggingText("Avoidance Level 3");
							break;
					}
					PrintDebuggingText(" in %s: %d\n",sbPtr->containingModule->name,marineStatusPointer->Courage);
				}

				if (marineIsNear) {
					state_result=Execute_MNS_Avoidance(sbPtr);
					CentreMarineElevation(sbPtr);
				} else {
					state_result=Execute_MFS_Avoidance(sbPtr);
				}
				LocalGuardMission_SwitchState(sbPtr,state_result);
				break;
			}
			case(MBS_Wandering):
			{
				if ((ShowSquadState)||((marineIsNear)&&(ShowNearSquad))) {
					PrintDebuggingText("Local Guard marine wandering in %s: %d\n",sbPtr->containingModule->name,marineStatusPointer->Courage);
				}

				if (marineIsNear) {
					state_result=Execute_MNS_Wander(sbPtr);
					CentreMarineElevation(sbPtr);
				} else {
					state_result=Execute_MFS_Wait(sbPtr);
				}
				LocalGuardMission_SwitchState(sbPtr,state_result);
				break;
			}
			case(MBS_Retreating):
			{
				if ((ShowSquadState)||((marineIsNear)&&(ShowNearSquad))) {
					PrintDebuggingText("Local Guard marine retreating in %s: %d\n",sbPtr->containingModule->name,marineStatusPointer->Courage);
				}

				/* Real men never retreat! */
				if (marineIsNear) {
					state_result=Execute_MNS_Retreat(sbPtr);
					CentreMarineElevation(sbPtr);
				} else {
					state_result=Execute_MFS_Retreat(sbPtr);
				}
				LocalGuardMission_SwitchState(sbPtr,state_result);
				break;
			}
			case(MBS_Waiting):
			{
				if ((ShowSquadState)||((marineIsNear)&&(ShowNearSquad))) {
					PrintDebuggingText("Local Guard marine waiting in %s: %d\n",sbPtr->containingModule->name,marineStatusPointer->Courage);
				}

				if (marineIsNear) {
					state_result=Execute_MNS_Wait(sbPtr);
					CentreMarineElevation(sbPtr);
				} else {
					state_result=Execute_MFS_Wait(sbPtr);
				}
				LocalGuardMission_SwitchState(sbPtr,state_result);
				break;
			}
			case(MBS_Responding):
			{
				/* Well, it *might* happen... */
				if ((ShowSquadState)||((marineIsNear)&&(ShowNearSquad))) {
					PrintDebuggingText("Local Guard marine responding in %s: %d\n",sbPtr->containingModule->name,marineStatusPointer->Courage);
				}

				if (marineIsNear) {
					state_result=Execute_MNS_Respond(sbPtr);
					CentreMarineElevation(sbPtr);
				} else {
					state_result=Execute_MFS_Respond(sbPtr);
				}
				LocalGuardMission_SwitchState(sbPtr,state_result);
				break;
			}
			case(MBS_Returning):
			{
				if ((ShowSquadState)||((marineIsNear)&&(ShowNearSquad))) {
					PrintDebuggingText("Local Guard marine returning in %s: %d\n",sbPtr->containingModule->name,marineStatusPointer->Courage);
				}

				if (marineIsNear) {
					state_result=Execute_MNS_Return(sbPtr);
					CentreMarineElevation(sbPtr);
				} else {
					state_result=Execute_MFS_Return(sbPtr);
				}
				LocalGuardMission_SwitchState(sbPtr,state_result);
				break;
			}
			case(MBS_Sentry):
			{
				if ((ShowSquadState)||((marineIsNear)&&(ShowNearSquad))) {
					PrintDebuggingText("Local Guard marine sentry in %s: %d\n",sbPtr->containingModule->name,marineStatusPointer->Courage);
				}

				if (marineIsNear) {
					state_result=Execute_MNS_SentryMode(sbPtr);
					CentreMarineElevation(sbPtr);
				} else {
					state_result=Execute_MFS_Wait(sbPtr);
				}
				LocalGuardMission_SwitchState(sbPtr,state_result);
				break;
			}
			case(MBS_Taunting):
			{
				if ((ShowSquadState)||((marineIsNear)&&(ShowNearSquad))) {
					PrintDebuggingText("Local Guard marine taunt in %s: %d\n",sbPtr->containingModule->name,marineStatusPointer->Courage);
				}

				if(marineIsNear) {
					state_result=Execute_MNS_Taunting(sbPtr);
					CentreMarineElevation(sbPtr);
				} else {
					state_result=Execute_MNS_Taunting(sbPtr);
				}
				LocalGuardMission_SwitchState(sbPtr,state_result);
				break;
			}
			case(MBS_Reloading):
			{
				if ((ShowSquadState)||((marineIsNear)&&(ShowNearSquad))) {
					PrintDebuggingText("Local Guard marine reloading in %s: %d\n",sbPtr->containingModule->name,marineStatusPointer->Courage);
				}

				if(marineIsNear) {
					state_result=Execute_MNS_Reloading(sbPtr);
					CentreMarineElevation(sbPtr);
				} else {
					state_result=Execute_MNS_Reloading(sbPtr);
				}
				LocalGuardMission_SwitchState(sbPtr,state_result);
				break;
			}
			case(MBS_PanicReloading):
			{
				if ((ShowSquadState)||((marineIsNear)&&(ShowNearSquad))) {
					PrintDebuggingText("Local Guard marine panic reloading in %s: %d\n",sbPtr->containingModule->name,marineStatusPointer->Courage);
				}

				if(marineIsNear) {
					state_result=Execute_MNS_PanicReloading(sbPtr);
					CentreMarineElevation(sbPtr);
				} else {
					state_result=Execute_MNS_PanicReloading(sbPtr);
				}
				LocalGuardMission_SwitchState(sbPtr,state_result);
				break;
			}
			case(MBS_Dying):
			{
				if ((ShowSquadState)||((marineIsNear)&&(ShowNearSquad))) {
					PrintDebuggingText("Local Guard marine dying in %s\n",sbPtr->containingModule->name);
				}

				Execute_Dying(sbPtr);
/*
				if (marineIsNear) {
					Execute_Dying(sbPtr);
				} else {
					Execute_Dying(sbPtr);
				}
*/
				break;
			}
			case(MBS_GetWeapon):
			{
				if ((ShowSquadState)||((marineIsNear)&&(ShowNearSquad))) {
					PrintDebuggingText("Local Guard marine get weapon in %s: %d\n",sbPtr->containingModule->name,marineStatusPointer->Courage);
				}

				if(marineIsNear) {
					state_result=Execute_MNS_GetWeapon(sbPtr);
					CentreMarineElevation(sbPtr);
				} else {
					state_result=Execute_MNS_GetWeapon(sbPtr);
				}
				LocalGuardMission_SwitchState(sbPtr,state_result);
				break;
			}
			case MBS_Pathfinding:
			{
				/* How the hell did you get here?!? */
				Marine_Enter_Return_State(sbPtr);
				break;
			}
			case(MBS_AcidAvoidance):
			{
				if ((ShowSquadState)||((marineIsNear)&&(ShowNearSquad))) {
					PrintDebuggingText("Local Guard marine acid avoidance in %s: %d\n",sbPtr->containingModule->name,marineStatusPointer->Courage);
				}

				if (marineIsNear) {
					state_result=Execute_MNS_AcidAvoidance(sbPtr);
					CentreMarineElevation(sbPtr);
				} else {
					Marine_Enter_Wait_State(sbPtr);
					break;
				}
				LocalGuardMission_SwitchState(sbPtr,state_result);
				break;
			}
			default:
			{
				LOGDXFMT(("Local Guard marine in unsupported state %d!\n",marineStatusPointer->behaviourState));
				LOCALASSERT(1==0);
			}
		}
	}

	if (!marineIsNear) {

		/* check here to see if marine is in a proximity door - if so, trigger it to open. */
		{
			MODULEDOORTYPE doorType = ModuleIsADoor(sbPtr->containingModule);

			if(doorType == MDT_ProxDoor)
				((PROXDOOR_BEHAV_BLOCK *)sbPtr->containingModule->m_sbptr->SBdataptr)->marineTrigger = 1;
		}

		/* lastly, do a containment test: to make sure that we are inside a module. */
		#if UseLocalAssert
		{
			VECTORCH localCoords;
			MODULE *thisModule = sbPtr->containingModule;

			LOCALASSERT(thisModule);

			localCoords = sbPtr->DynPtr->Position;
			localCoords.vx -= thisModule->m_world.vx;
			localCoords.vy -= thisModule->m_world.vy;
			localCoords.vz -= thisModule->m_world.vz;

			if(PointIsInModule(thisModule, &localCoords)==0)
			{
				textprint("FAR MARINE MODULE CONTAINMENT FAILURE \n");
				LOCALASSERT(1==0);
			}
		}
		#endif
	}
}

// LoiterMission_Control: Runs a marine with the mission of having nothing to do (an unarmed marine, a scientist or a civilian) for one frame: the function for his state is run, the near one when he is drawn and the far one when he is not, and LoiterMission_SwitchState acts on what it asks for. A state he should not be in (returning, pathfinding) is turned into wandering.
void LoiterMission_Control(STRATEGYBLOCK *sbPtr) {

	MARINE_STATUS_BLOCK *marineStatusPointer;
	STATE_RETURN_CONDITION state_result;
	int marineIsNear;

	LOCALASSERT(sbPtr);
	LOCALASSERT(sbPtr->containingModule);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
    LOCALASSERT(marineStatusPointer);

	/* Fleeing Behaviour. */

	if(sbPtr->SBdptr) {
		marineIsNear=1;
		LOCALASSERT(ModuleCurrVisArray[(sbPtr->containingModule->m_index)]);
	} else {
		marineIsNear=0;
	}

	{

		switch(marineStatusPointer->behaviourState)
		{
			case(MBS_Approaching):
			{
				if ((ShowSquadState)||((marineIsNear)&&(ShowNearSquad))) {
					PrintDebuggingText("Noncombatant approaching in %s: %d\n",sbPtr->containingModule->name,marineStatusPointer->Courage);
				}

				if (marineIsNear) {
					state_result=Execute_MNS_Approach(sbPtr);
					CentreMarineElevation(sbPtr);
				} else {
					state_result=Execute_MFS_Wait(sbPtr);
				}
				LoiterMission_SwitchState(sbPtr,state_result);
				break;
			}
			case(MBS_Firing):
			{

				if ((ShowSquadState)||((marineIsNear)&&(ShowNearSquad))) {
					PrintDebuggingText("Noncombatant firing in %s: %d\n",sbPtr->containingModule->name,marineStatusPointer->Courage);
				}

				if (marineIsNear) {
					GLOBALASSERT(0);
					state_result=(*marineStatusPointer->My_Weapon->WeaponFireFunction)(sbPtr);
					SetMarineElevation(sbPtr);
				} else {
					state_result=Execute_MFS_Firing(sbPtr);
				}
				LoiterMission_SwitchState(sbPtr,state_result);
				break;
			}
			case(MBS_PumpAction):
			{
				if ((ShowSquadState)||((marineIsNear)&&(ShowNearSquad))) {
					PrintDebuggingText("Noncombatant marine pump action in %s: %d\n",sbPtr->containingModule->name,marineStatusPointer->Courage);
				}

				if (marineIsNear) {
					state_result=Execute_MNS_PumpAction(sbPtr);
					CentreMarineElevation(sbPtr);
				} else {
					state_result=Execute_MNS_PumpAction(sbPtr);
				}
				LoiterMission_SwitchState(sbPtr,state_result);
				break;
			}
			case(MBS_PanicFire):
			{
				if ((ShowSquadState)||((marineIsNear)&&(ShowNearSquad))) {
					PrintDebuggingText("Noncombatant panic firing in %s: %d\n",sbPtr->containingModule->name,marineStatusPointer->Courage);
				}

				if (marineIsNear) {
					state_result=(*marineStatusPointer->My_Weapon->WeaponPanicFireFunction)(sbPtr);
					CentreMarineElevation(sbPtr);
				} else {
					state_result=Execute_MFS_Firing(sbPtr);
				}
				LoiterMission_SwitchState(sbPtr,state_result);
				break;
			}
			case(MBS_Avoidance):
			{

				if ((ShowSquadState)||((marineIsNear)&&(ShowNearSquad))) {
					PrintDebuggingText("Noncombatant ");
					switch (marineStatusPointer->avoidanceManager.substate) {
						default:
						case AvSS_FreeMovement:
							PrintDebuggingText("Avoidance Level 0");
							break;
						case AvSS_FirstAvoidance:
							PrintDebuggingText("Avoidance Level 1");
							break;
						case AvSS_SecondAvoidance:
							PrintDebuggingText("Avoidance Level 2");
							break;
						case AvSS_ThirdAvoidance:
							PrintDebuggingText("Avoidance Level 3");
							break;
					}
					PrintDebuggingText(" in %s: %d\n",sbPtr->containingModule->name,marineStatusPointer->Courage);
				}

				if (marineIsNear) {
					state_result=Execute_MNS_Avoidance(sbPtr);
					CentreMarineElevation(sbPtr);
				} else {
					state_result=Execute_MFS_Avoidance(sbPtr);
				}
				LoiterMission_SwitchState(sbPtr,state_result);
				break;
			}
			case(MBS_Responding):
			case(MBS_Wandering):
			{

				if ((ShowSquadState)||((marineIsNear)&&(ShowNearSquad))) {
					PrintDebuggingText("Noncombatant wandering in %s: %d\n",sbPtr->containingModule->name,marineStatusPointer->Courage);
				}

				if (marineIsNear) {
					state_result=Execute_MNS_Wander(sbPtr);
					CentreMarineElevation(sbPtr);
				} else {
					state_result=Execute_MFS_Wander(sbPtr);
				}
				LoiterMission_SwitchState(sbPtr,state_result);
				break;
			}
			case(MBS_Retreating):
			{

				if ((ShowSquadState)||((marineIsNear)&&(ShowNearSquad))) {
					PrintDebuggingText("Noncombatant retreating in %s: %d\n",sbPtr->containingModule->name,marineStatusPointer->Courage);
				}

				/* Wusses, now: they retreat. */
				if (marineIsNear) {
					state_result=Execute_MNS_Retreat(sbPtr);
					CentreMarineElevation(sbPtr);
				} else {
					state_result=Execute_MFS_Retreat(sbPtr);
				}
				LoiterMission_SwitchState(sbPtr,state_result);
				break;
			}
			case(MBS_Waiting):
			{

				if ((ShowSquadState)||((marineIsNear)&&(ShowNearSquad))) {
					PrintDebuggingText("Noncombatant waiting in %s: %d\n",sbPtr->containingModule->name,marineStatusPointer->Courage);
				}

				if (marineIsNear) {
					state_result=Execute_MNS_Wait(sbPtr);
					CentreMarineElevation(sbPtr);
				} else {
					state_result=Execute_MFS_Wait(sbPtr);
				}
				LoiterMission_SwitchState(sbPtr,state_result);
				break;
			}
			case(MBS_Sentry):
			{
				GLOBALASSERT(0);

				if ((ShowSquadState)||((marineIsNear)&&(ShowNearSquad))) {
					PrintDebuggingText("Noncombatant sentry in %s: %d\n",sbPtr->containingModule->name,marineStatusPointer->Courage);
				}

				if (marineIsNear) {
					state_result=Execute_MNS_SentryMode(sbPtr);
					CentreMarineElevation(sbPtr);
				} else {
					state_result=Execute_MFS_Wait(sbPtr);
				}
				LoiterMission_SwitchState(sbPtr,state_result);
				break;
			}
			case(MBS_Reloading):
			{
				if ((ShowSquadState)||((marineIsNear)&&(ShowNearSquad))) {
					PrintDebuggingText("Noncombatant reloading in %s: %d\n",sbPtr->containingModule->name,marineStatusPointer->Courage);
				}

				if(marineIsNear) {
					state_result=Execute_MNS_Reloading(sbPtr);
					CentreMarineElevation(sbPtr);
				} else {
					state_result=Execute_MNS_Reloading(sbPtr);
				}
				LoiterMission_SwitchState(sbPtr,state_result);
				break;
			}
			case(MBS_PanicReloading):
			{
				if ((ShowSquadState)||((marineIsNear)&&(ShowNearSquad))) {
					PrintDebuggingText("Noncombatant panic reloading in %s: %d\n",sbPtr->containingModule->name,marineStatusPointer->Courage);
				}

				if(marineIsNear) {
					state_result=Execute_MNS_PanicReloading(sbPtr);
					CentreMarineElevation(sbPtr);
				} else {
					state_result=Execute_MNS_PanicReloading(sbPtr);
				}
				LoiterMission_SwitchState(sbPtr,state_result);
				break;
			}
			case(MBS_Dying):
			{

				if ((ShowSquadState)||((marineIsNear)&&(ShowNearSquad))) {
					PrintDebuggingText("Noncombatant dying in %s\n",sbPtr->containingModule->name);
				}

				Execute_Dying(sbPtr);
				break;
			}
			case MBS_Returning:
			case MBS_Pathfinding:
			{
				/* How the hell did you get here?!? */
				Marine_Enter_Wander_State(sbPtr);
				break;
			}
			case(MBS_AcidAvoidance):
			{
				if ((ShowSquadState)||((marineIsNear)&&(ShowNearSquad))) {
					PrintDebuggingText("Noncombatant acid avoidance in %s: %d\n",sbPtr->containingModule->name,marineStatusPointer->Courage);
				}

				if (marineIsNear) {
					state_result=Execute_MNS_AcidAvoidance(sbPtr);
					CentreMarineElevation(sbPtr);
				} else {
					Marine_Enter_Wait_State(sbPtr);
					break;
				}
				LoiterMission_SwitchState(sbPtr,state_result);
				break;
			}
			default:
			{
				/* NonComs can't taunt. */
				LOGDXFMT(("Marine in unsupported state %d!\n",marineStatusPointer->behaviourState));
				LOCALASSERT(1==0);
			}
		}
	}

	if (!marineIsNear) {

		/* check here to see if marine is in a proximity door - if so, trigger it to open. */
		{
			MODULEDOORTYPE doorType = ModuleIsADoor(sbPtr->containingModule);

			if(doorType == MDT_ProxDoor)
				((PROXDOOR_BEHAV_BLOCK *)sbPtr->containingModule->m_sbptr->SBdataptr)->marineTrigger = 1;
		}

		/* lastly, do a containment test: to make sure that we are inside a module. */
		#if UseLocalAssert
		{
			VECTORCH localCoords;
			MODULE *thisModule = sbPtr->containingModule;

			LOCALASSERT(thisModule);

			localCoords = sbPtr->DynPtr->Position;
			localCoords.vx -= thisModule->m_world.vx;
			localCoords.vy -= thisModule->m_world.vy;
			localCoords.vz -= thisModule->m_world.vz;

			if(PointIsInModule(thisModule, &localCoords)==0)
			{
				textprint("FAR MARINE MODULE CONTAINMENT FAILURE \n");
				LOCALASSERT(1==0);
			}
		}
		#endif
	}
}

// WanderMission_SwitchState: Acts on what a wandering marine's state asked for. A request to fire or approach becomes a retreat, with the gun flash taken away, if he loses his nerve (MarineRetreatsInTheFaceOfDanger); then the state asked for is entered (Marine_Enter_*_State), and no change leaves him as he is.
void WanderMission_SwitchState(STRATEGYBLOCK *sbPtr,STATE_RETURN_CONDITION state_result) {

	STATE_RETURN_CONDITION real_state_result;
	/* Experiment: override result? */
	switch (state_result) {
		case (SRC_Request_Fire):
		case (SRC_Request_Approach):
			if (MarineRetreatsInTheFaceOfDanger(sbPtr)) {
				real_state_result=SRC_Request_Retreat;
				EndMarineMuzzleFlash(sbPtr);
			} else {
				real_state_result=state_result;
			}
			break;
		default:
			real_state_result=state_result;
			break;
	}

	switch (real_state_result) {
		case (SRC_No_Change):
		{
			/* No action. */
			break;
		}
		case (SRC_Request_Taunt):
		{
			Marine_Enter_Taunt_State(sbPtr);
			break;
		}
		case (SRC_Request_Wait):
		{
			Marine_Enter_Wait_State(sbPtr);
			break;
		}
		case (SRC_Request_Fire):
		{
			Marine_Enter_Firing_State(sbPtr);
			break;
		}
		case (SRC_Request_PanicFire):
		{
			Marine_Enter_PanicFire_State(sbPtr);
			break;
		}
		case (SRC_Request_Avoidance):
		{
			Marine_Enter_Avoidance_State(sbPtr);
			break;
		}
		case (SRC_Request_Approach):
		{
			Marine_Enter_Approach_State(sbPtr);
			break;
		}
		case (SRC_Request_Wander):
		{
			Marine_Enter_Wander_State(sbPtr);
			break;
		}
		case (SRC_Request_Retreat):
		{
			Marine_Enter_Retreat_State(sbPtr);
			break;
		}
		case (SRC_Request_Respond):
		{
			Marine_Enter_Respond_State(sbPtr);
			break;
		}
		case (SRC_Request_Reload):
		{
			Marine_Enter_Reload_State(sbPtr);
			break;
		}
		case (SRC_Request_PanicReload):
		{
			Marine_Enter_PanicReload_State(sbPtr);
			break;
		}
		case (SRC_Request_PumpAction):
		{
			Marine_Enter_PumpAction_State(sbPtr);
			break;
		}
		case (SRC_Request_PullPistol):
		{
			Marine_Enter_PullPistol_State(sbPtr);
			break;
		}
		default:
		{
			/* How did we end up here? */
			GLOBALASSERT(0);
			break;
		}

}

}

// PathfinderMission_SwitchState: Acts on what a pathfinding marine's state asked for. A request to fire or approach becomes a retreat, with the gun flash taken away, if he loses his nerve (MarineRetreatsInTheFaceOfDanger); then the state asked for is entered, and no change leaves him as he is. He may also be asked to return, which the wandering mission cannot ask for.
void PathfinderMission_SwitchState(STRATEGYBLOCK *sbPtr,STATE_RETURN_CONDITION state_result) {

	STATE_RETURN_CONDITION real_state_result;
	/* Experiment: override result? */
	switch (state_result) {
		case (SRC_Request_Fire):
		case (SRC_Request_Approach):
			if (MarineRetreatsInTheFaceOfDanger(sbPtr)) {
				real_state_result=SRC_Request_Retreat;
				EndMarineMuzzleFlash(sbPtr);
			} else {
				real_state_result=state_result;
			}
			break;
		default:
			real_state_result=state_result;
			break;
	}

	switch (real_state_result) {
		case (SRC_No_Change):
		{
			/* No action. */
			break;
		}
		case (SRC_Request_Taunt):
		{
			Marine_Enter_Taunt_State(sbPtr);
			break;
		}
		case (SRC_Request_Wait):
		{
			Marine_Enter_Pathfinder_State(sbPtr);
			break;
		}
		case (SRC_Request_Fire):
		{
			Marine_Enter_Firing_State(sbPtr);
			break;
		}
		case (SRC_Request_PanicFire):
		{
			Marine_Enter_PanicFire_State(sbPtr);
			break;
		}
		case (SRC_Request_Avoidance):
		{
			Marine_Enter_Avoidance_State(sbPtr);
			break;
		}
		case (SRC_Request_Approach):
		{
			Marine_Enter_Approach_State(sbPtr);
			break;
		}
		case (SRC_Request_Wander):
		{
			Marine_Enter_Wander_State(sbPtr);
			break;
		}
		case (SRC_Request_Retreat):
		{
			Marine_Enter_Retreat_State(sbPtr);
			break;
		}
		case (SRC_Request_Respond):
		{
			Marine_Enter_Respond_State(sbPtr);
			break;
		}
		case (SRC_Request_Return):
		{
			Marine_Enter_Return_State(sbPtr);
			break;
		}
		case (SRC_Request_Reload):
		{
			Marine_Enter_Reload_State(sbPtr);
			break;
		}
		case (SRC_Request_PanicReload):
		{
			Marine_Enter_PanicReload_State(sbPtr);
			break;
		}
		case (SRC_Request_PumpAction):
		{
			Marine_Enter_PumpAction_State(sbPtr);
			break;
		}
		case (SRC_Request_PullPistol):
		{
			Marine_Enter_PullPistol_State(sbPtr);
			break;
		}
		default:
		{
			/* How did we end up here? */
			GLOBALASSERT(0);
			break;
		}
	}
}

// GuardMission_SwitchState: Acts on what a guard's state asked for. A request to fire or approach becomes panic fire, with the gun flash taken away, if he loses his nerve (MarineRetreatsInTheFaceOfDanger), because a guard stands his ground; then the state asked for is entered, and no change leaves him as he is.
void GuardMission_SwitchState(STRATEGYBLOCK *sbPtr,STATE_RETURN_CONDITION state_result) {

	STATE_RETURN_CONDITION real_state_result;
	MARINE_STATUS_BLOCK *marineStatusPointer;

	LOCALASSERT(sbPtr);
	LOCALASSERT(sbPtr->containingModule);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
    LOCALASSERT(marineStatusPointer);

	/* Experiment: override result? */
	switch (state_result) {
		case (SRC_Request_Fire):
		case (SRC_Request_Approach):
			if (MarineRetreatsInTheFaceOfDanger(sbPtr)) {
				real_state_result=SRC_Request_PanicFire;
				EndMarineMuzzleFlash(sbPtr);
			} else {
				real_state_result=state_result;
			}
			break;
		default:
			real_state_result=state_result;
			break;
	}

	switch (real_state_result) {
		case (SRC_No_Change):
		{
			/* No action. */
			break;
		}
		case (SRC_Request_Taunt):
		{
			Marine_Enter_Taunt_State(sbPtr);
			break;
		}
		case (SRC_Request_Wait):
		{
			Marine_Enter_SentryMode_State(sbPtr);
			break;
		}
		case (SRC_Request_Fire):
		{
			Marine_Enter_Firing_State(sbPtr);
			break;
		}
		case (SRC_Request_PanicFire):
		{
			Marine_Enter_PanicFire_State(sbPtr);
			break;
		}
		case (SRC_Request_Avoidance):
		{
			Marine_Enter_SentryMode_State(sbPtr);
			break;
		}
		case (SRC_Request_Approach):
		{
			Marine_Enter_SentryMode_State(sbPtr);
			break;
		}
		case (SRC_Request_Wander):
		{
			Marine_Enter_SentryMode_State(sbPtr);
			break;
		}
		case (SRC_Request_Retreat):
		{
			Marine_Enter_Retreat_State(sbPtr);
			break;
		}
		case (SRC_Request_Reload):
		{
			Marine_Enter_Reload_State(sbPtr);
			break;
		}
		case (SRC_Request_PanicReload):
		{
			Marine_Enter_PanicReload_State(sbPtr);
			break;
		}
		case (SRC_Request_PumpAction):
		{
			Marine_Enter_PumpAction_State(sbPtr);
			break;
		}
		case (SRC_Request_PullPistol):
		{
			Marine_Enter_PullPistol_State(sbPtr);
			break;
		}
		default:
		{
			/* How did we end up here? */
			GLOBALASSERT(0);
			break;
		}

}

}

// LocalGuardMission_SwitchState: Acts on what a local guard's state asked for. A request to fire or approach becomes a retreat, with the gun flash taken away, if he loses his nerve (MarineRetreatsInTheFaceOfDanger); a request to wait makes him wait if he is in his own module and return to it if not; the other requests enter their states.
void LocalGuardMission_SwitchState(STRATEGYBLOCK *sbPtr,STATE_RETURN_CONDITION state_result) {

	STATE_RETURN_CONDITION real_state_result;
	MARINE_STATUS_BLOCK *marineStatusPointer;

	LOCALASSERT(sbPtr);
	LOCALASSERT(sbPtr->containingModule);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
    LOCALASSERT(marineStatusPointer);

	/* Experiment: override result? */
	switch (state_result) {
		case (SRC_Request_Fire):
		case (SRC_Request_Approach):
			if (MarineRetreatsInTheFaceOfDanger(sbPtr)) {
				real_state_result=SRC_Request_Retreat;
				EndMarineMuzzleFlash(sbPtr);
			} else {
				real_state_result=state_result;
			}
			break;
		default:
			real_state_result=state_result;
			break;
	}

	switch (real_state_result) {
		case (SRC_No_Change):
		{
			/* No action. */
			break;
		}
		case (SRC_Request_Taunt):
		{
			Marine_Enter_Taunt_State(sbPtr);
			break;
		}
		case (SRC_Request_Wait):
		{
			if (marineStatusPointer->missionmodule==sbPtr->containingModule->m_aimodule) {
				Marine_Enter_Wait_State(sbPtr);
			} else {
				Marine_Enter_Return_State(sbPtr);
			}
			break;
		}
		case (SRC_Request_Fire):
		{
			Marine_Enter_Firing_State(sbPtr);
			break;
		}
		case (SRC_Request_PanicFire):
		{
			Marine_Enter_PanicFire_State(sbPtr);
			break;
		}
		case (SRC_Request_Avoidance):
		{
			Marine_Enter_Avoidance_State(sbPtr);
			break;
		}
		case (SRC_Request_Approach):
		{
			Marine_Enter_Approach_State(sbPtr);
			break;
		}
		case (SRC_Request_Wander):
		{
			Marine_Enter_Wander_State(sbPtr);
			break;
		}
		case (SRC_Request_Retreat):
		{
			Marine_Enter_Retreat_State(sbPtr);
			break;
		}
		case (SRC_Request_Return):
		{
			Marine_Enter_Return_State(sbPtr);
			break;
		}
		case (SRC_Request_Reload):
		{
			Marine_Enter_Reload_State(sbPtr);
			break;
		}
		case (SRC_Request_PanicReload):
		{
			Marine_Enter_PanicReload_State(sbPtr);
			break;
		}
		case (SRC_Request_PumpAction):
		{
			Marine_Enter_PumpAction_State(sbPtr);
			break;
		}
		case (SRC_Request_PullPistol):
		{
			Marine_Enter_PullPistol_State(sbPtr);
			break;
		}
		default:
		{
			/* How did we end up here? */
			GLOBALASSERT(0);
			break;
		}
	}
}

// LoiterMission_SwitchState: Acts on what the state of a marine with nothing to do asked for. A request to fire or approach becomes a retreat, with the gun flash taken away, if he has a target and loses his nerve; asking to fire, reload or pump the gun (which an unarmed marine should never do) makes him retreat, and so does asking to approach a target, while approaching because he is only suspicious is allowed; the other requests enter their states.
void LoiterMission_SwitchState(STRATEGYBLOCK *sbPtr,STATE_RETURN_CONDITION state_result) {

	STATE_RETURN_CONDITION real_state_result;

	MARINE_STATUS_BLOCK *marineStatusPointer;

	LOCALASSERT(sbPtr);
	LOCALASSERT(sbPtr->containingModule);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
    LOCALASSERT(marineStatusPointer);

	/* Experiment: override result? */
	switch (state_result) {
		case (SRC_Request_Fire):
		case (SRC_Request_Approach):
			if ((MarineRetreatsInTheFaceOfDanger(sbPtr))&&(marineStatusPointer->Target)) {
				real_state_result=SRC_Request_Retreat;
				EndMarineMuzzleFlash(sbPtr);
			} else {
				real_state_result=state_result;
			}
			break;
		default:
			real_state_result=state_result;
			break;
	}

	switch (real_state_result) {
		case (SRC_No_Change):
		{
			/* No action. */
			break;
		}
		case (SRC_Request_Taunt):
		{
			Marine_Enter_Taunt_State(sbPtr);
			break;
		}
		case (SRC_Request_Wait):
		{
			Marine_Enter_Wait_State(sbPtr);
			break;
		}
		case (SRC_Request_Fire):
		case (SRC_Request_Reload):
		case (SRC_Request_PanicReload):
		case (SRC_Request_PumpAction):
		{
			Marine_Enter_Retreat_State(sbPtr);
			break;
		}
		case (SRC_Request_Avoidance):
		{
			Marine_Enter_Avoidance_State(sbPtr);
			break;
		}
		case (SRC_Request_Approach):
		{
			if (marineStatusPointer->Target) {
				/* Approach?  You must be mad! */
				Marine_Enter_Retreat_State(sbPtr);
			} else {
				/* We must be just suspicious. */
				Marine_Enter_Approach_State(sbPtr);
			}
			break;
		}
		case (SRC_Request_Retreat):
		{
			Marine_Enter_Retreat_State(sbPtr);
			break;
		}
		case (SRC_Request_Wander):
		{
			Marine_Enter_Wander_State(sbPtr);
			break;
		}
		case (SRC_Request_PanicFire):
		{
			Marine_Enter_PanicFire_State(sbPtr);
			break;
		}
		default:
		{
			/* How did we end up here? */
			GLOBALASSERT(0);
			break;
		}

}

}

// MakeMarineNear: Makes the marine drawn: when too many generated marines are already drawn he is destroyed and a generator is asked for another one in his place; otherwise a display block is made for him at his place and turn, with his model, sized as a marine (CollisionExtents), and he starts with no speed. His elevation is centred and his waypoints cleared; he crouches if he should crawl; one that was firing begins firing again if the target is still there, and waits if not; a marine waiting to wander becomes a wanderer; a pathfinder gets a new module to head for. If no display block can be made he stays far.
void MakeMarineNear(STRATEGYBLOCK *sbPtr)
{
	extern MODULEMAPBLOCK AlienDefaultMap;

	MODULE tempModule;
	DISPLAYBLOCK *dPtr;
	DYNAMICSBLOCK *dynPtr;
	MARINE_STATUS_BLOCK *marineStatusPointer;

	LOCALASSERT(sbPtr);
	LOCALASSERT(sbPtr->SBdptr == NULL);
	dynPtr = sbPtr->DynPtr;
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
    LOCALASSERT(marineStatusPointer);
    LOCALASSERT(dynPtr);

	/* first of all, see how many marines are currently near: if there are too many,
	destroy this one, and try to force a generator to make a replacement */
	if(sbPtr->I_SBtype==I_BehaviourMarine)
	{
		if(NumGeneratorNPCsVisible() >= NearNpcLimit())
		{
			DestroyAnyStrategyBlock(sbPtr);
			ForceAGenerator();
		}
	}

	AlienDefaultMap.MapShape = sbPtr->shapeIndex;
	tempModule.m_mapptr = &AlienDefaultMap;
	tempModule.m_sbptr = (STRATEGYBLOCK*)NULL;
	tempModule.m_numlights = 0;
	tempModule.m_lightarray = (struct lightblock *)0;
	tempModule.m_extraitemdata = (struct extraitemdata *)0;
	tempModule.m_dptr = NULL;
	AllocateModuleObject(&tempModule);
	dPtr = tempModule.m_dptr;
	if(dPtr==NULL) return; /* cannot allocate displayblock, so leave far */

	sbPtr->SBdptr = dPtr;
	dPtr->ObStrategyBlock = sbPtr;
	dPtr->ObMyModule = NULL;

	/* need to initialise positional information in the new display block */
	dPtr->ObWorld = dynPtr->Position;
	dPtr->ObEuler = dynPtr->OrientEuler;
	dPtr->ObMat = dynPtr->OrientMat;

	/* marine data block init */
	marineStatusPointer->weaponTarget.vx = marineStatusPointer->weaponTarget.vy = marineStatusPointer->weaponTarget.vz = 0;

	/* zero linear velocity in dynamics block */
	sbPtr->DynPtr->LinVelocity.vx = 0;
	sbPtr->DynPtr->LinVelocity.vy = 0;
	sbPtr->DynPtr->LinVelocity.vz = 0;

	/* state and sequence initialisation */
	//dPtr->ShapeAnimControlBlock = &marineStatusPointer->ShpAnimCtrl;

	dPtr->HModelControlBlock=&marineStatusPointer->HModelController;

	/* Just in case. */
	CentreMarineElevation(sbPtr);
	InitWaypointManager(&marineStatusPointer->waypointManager);

	ProveHModel(dPtr->HModelControlBlock,dPtr);

	if(MarineShouldBeCrawling(sbPtr)) marineStatusPointer->IAmCrouched = 1;
	else marineStatusPointer->IAmCrouched = 0;

	if (marineStatusPointer->behaviourState==MBS_Firing) {
		/* The player he was firing at may have left since he last looked */
		if (Validate_Target(marineStatusPointer->Target,marineStatusPointer->Target_SBname)) {
			Marine_Enter_Firing_State(sbPtr);
		} else {
			marineStatusPointer->Target=NULL;
			Marine_Enter_Wait_State(sbPtr);
		}
		/* To avoid negative volleys */
	}

	/*Copy extents from the collision extents in extents.c*/
	dPtr->ObMinX=-CollisionExtents[CE_MARINE].CollisionRadius;
	dPtr->ObMaxX=CollisionExtents[CE_MARINE].CollisionRadius;
	dPtr->ObMinZ=-CollisionExtents[CE_MARINE].CollisionRadius;
	dPtr->ObMaxZ=CollisionExtents[CE_MARINE].CollisionRadius;
	dPtr->ObMinY=CollisionExtents[CE_MARINE].CrouchingTop;
	dPtr->ObMaxY=CollisionExtents[CE_MARINE].Bottom;
	dPtr->ObRadius = 1000;

	marineStatusPointer->gotapoint=0;

	/* Once they become near, Wait_Then_Hunt marines become Wander marines. */

	if (marineStatusPointer->Mission==MM_Wait_Then_Wander) {
		marineStatusPointer->Mission=MM_Wander;
	}

	/* And force pathfinders to get a new module? */
	if (marineStatusPointer->Mission==MM_Pathfinder) {
		if (marineStatusPointer->behaviourState==MBS_Pathfinding) {
			marineStatusPointer->wanderData.currentModule=NPC_NOWANDERMODULE;
		}
	}

	marineStatusPointer->lastframe_fallingspeed=-1;
}

// MakeMarineFar: Takes the marine's display block away, with a velocity of 0 and a new move time; his gun flash and sounds are stopped. A dying marine is removed here. For the others the state is chosen for being out of sight (what he was doing is kept where a far state can do it).
void MakeMarineFar(STRATEGYBLOCK *sbPtr)
{
	MARINE_STATUS_BLOCK *marineStatusPointer;
	int i;

	LOCALASSERT(sbPtr);
	LOCALASSERT(sbPtr->SBdptr != NULL);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	/* get rid of the displayblock */
	i = DestroyActiveObject(sbPtr->SBdptr);
	LOCALASSERT(i==0);
	sbPtr->SBdptr = NULL;

	marineStatusPointer->stateTimer = MARINE_FAR_MOVE_TIME;

	/* zero linear velocity in dynamics block */
	sbPtr->DynPtr->LinVelocity.vx = 0;
	sbPtr->DynPtr->LinVelocity.vy = 0;
	sbPtr->DynPtr->LinVelocity.vz = 0;

	/* if we have a gun flash, get rid of it */
	if(marineStatusPointer->myGunFlash)
	{
		RemoveNPCGunFlashEffect(marineStatusPointer->myGunFlash);
		marineStatusPointer->myGunFlash = NULL;
	}
	/* stop sound, if we have one */
	if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) Sound_Stop(marineStatusPointer->soundHandle);
	if(marineStatusPointer->soundHandle2!=SOUND_NOACTIVEINDEX) Sound_Stop(marineStatusPointer->soundHandle2);

	/* set the correct state(s) or remove, if we're dying */
	if(marineStatusPointer->behaviourState == MBS_Dying)
	{
	   /* if we're dying, we can be removed at this point */
	   DestroyAnyStrategyBlock(sbPtr);
	   return;
	}

}

// KillMarine: Kills the marine: a real marine takes 10000 off the squad's morale and the alarm is raised in his module (level 3); his voice is stopped; what the level wanted done at his death is requested (his death target) and the level is told; his gun flash and sound go. How he dies is worked out from the damage: a hard enough explosion or a fast heavy hit gibs him, and fire and electricity matter. His scream is chosen (burning, electrocuted, a grunt for a hit in the middle of the body by a predator's rifle, or a death scream), the death animation is chosen from his wounds, the side of the hit and his posture (GetMarineDeathSequence), and he turns into a corpse (Convert_Marine_To_Corpse). Every marine who can see where he died loses courage (more if he was gibbed or lost his head, less if not; not androids) and becomes suspicious of the place.
void KillMarine(STRATEGYBLOCK *sbPtr, DAMAGE_PROFILE *damage, int multiple, int wounds,SECTION_DATA *Section,VECTORCH *incoming) {

	int deathtype,gibbFactor;
	int a;
	STRATEGYBLOCK *candidate;

	MARINE_STATUS_BLOCK *marineStatusPointer;
	SECTION_DATA *head;

	LOCALASSERT(sbPtr);
	LOCALASSERT(sbPtr->containingModule);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	/* Morale. */
	if (marineStatusPointer->My_Weapon->ARealMarine) {
		/* Only marine deaths get 'spotted' everywhere, by the APC guy! */
		NpcSquad.Nextframe_Squad_Delta_Morale-=10000;
		/* So, warn the squad? */
		ZoneAlert(3,sbPtr->containingModule->m_aimodule);
	}

	Marine_MuteVoice(sbPtr);

	/*notify death target ,if marine has one*/
	if(marineStatusPointer->death_target_sbptr)
	{
		RequestState(marineStatusPointer->death_target_sbptr,marineStatusPointer->death_target_request, 0);
		LevelEvents_Happened(NpcNameInTheLevel(sbPtr));
	}

	/* get rid of the gun flash, if we've got it */
	if(marineStatusPointer->myGunFlash)
	{
		RemoveNPCGunFlashEffect(marineStatusPointer->myGunFlash);
		marineStatusPointer->myGunFlash = NULL;
	}

	/* stop sound, if we have one, and it's not the fire */
	if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) {
		if (ActiveSounds[marineStatusPointer->soundHandle].soundIndex!=SID_FIRE) {
			Sound_Stop(marineStatusPointer->soundHandle);
		}
	}

	/* Set GibbFactor */
	{
		int tkd;

		tkd=TotalKineticDamage(damage);
		deathtype=0;

		if (damage->ExplosivePower==1)
		{
			if (MUL_FIXED(tkd,(multiple&((ONE_FIXED<<1)-1)))>20)
			{
				/* Okay, you can gibb now. */
				marineStatusPointer->GibbFactor=ONE_FIXED>>1;
				marineStatusPointer->mtracker_timer=-1;
				deathtype=2;
			}
		}
		else if ((tkd>60)&&((multiple>>16)>1))
		{
			int newmult;

			newmult=DIV_FIXED(multiple,NormalFrameTime);
			if (MUL_FIXED(tkd,newmult)>(500)) {
				/* Loadsabullets! */
				marineStatusPointer->GibbFactor=-(ONE_FIXED>>2);
				marineStatusPointer->mtracker_timer=-1;
				deathtype=2;
			}
		}

		if ((damage->ExplosivePower==2)||(damage->ExplosivePower==6))
		{
			/* Basically SADARS only. */
			marineStatusPointer->GibbFactor=ONE_FIXED;
			marineStatusPointer->mtracker_timer=-1;
			deathtype=3;
		}
	}
	gibbFactor=marineStatusPointer->GibbFactor;

	if (damage->ForceBoom)
	{
		deathtype+=damage->ForceBoom;
	}

	{
		SECTION_DATA *chest;

		chest=GetThisSectionData(marineStatusPointer->HModelController.section_data,"chest");

		if (chest==NULL)
		{
			/* I'm impressed. */
			deathtype+=2;
		}
		else if ((chest->flags&section_data_notreal) && (chest->flags&section_data_terminate_here))
		{
			/* That's gotta hurt. */
			deathtype++;
		}
	}

	/* make a sound... if you have a head. */
	head=GetThisSectionData(marineStatusPointer->HModelController.section_data,"head");

	/* Is it still attached? */
	if (head)
	{
		if (head->flags&section_data_notreal)
		{
			head=NULL;
		}
	}

	if (marineStatusPointer->GibbFactor)
	{
		/* Probably want to make some sort of splatting noise... */
	}
	else if (head)
	{
		if (marineStatusPointer->Expression!=3)
		{
			/* Expression 3 just looks too peaceful. */
			if (marineStatusPointer->Mission==MM_RunAroundOnFire)
			{
				/* More burning screams. */
				Marine_BurningDeathScream(sbPtr);
			}
			else if ((damage->Impact==0)
				&&(damage->Cutting==0)
				&&(damage->Penetrative==0)
				&&(damage->Fire==0)
				&&(damage->Electrical>0)
				&&(damage->Acid==0)
				) {
				Marine_ElectrocutionScream(sbPtr);
			} else if ((Section)&&(damage->Id==AMMO_PRED_RIFLE)) {
				/* Hit in the chest or pelvis by a speargun? */
				if( (strcmp(Section->sempai->Section_Name,"pelvis")==0)
					||(strcmp(Section->sempai->Section_Name,"pelvis presley")==0)
					||(strcmp(Section->sempai->Section_Name,"chest")==0) ){
					Marine_OoophSound(sbPtr);
				} else {
					Marine_DeathScream(sbPtr);
				}
			} else {
				Marine_DeathScream(sbPtr);
			}
		}
	}

	/* Now final stage. */
	{
		DEATH_DATA *this_death;
		HIT_FACING facing;
		SECTION *root;
		int burning,electrical;

		root=GetNamedHierarchyFromLibrary(marineStatusPointer->My_Weapon->Riffname,marineStatusPointer->My_Weapon->TemplateName);

		facing.Front=0;
		facing.Back=0;
		facing.Left=0;
		facing.Right=0;

		if (incoming) {
			if (incoming->vz>0) {
				facing.Back=1;
			} else {
				facing.Front=1;
			}
			if (incoming->vx>0) {
				facing.Right=1;
			} else {
				facing.Left=1;
			}
		}

		if ((marineStatusPointer->Mission==MM_RunAroundOnFire)
			&&(damage->Impact==0)
			&&(damage->Cutting==0)
			&&(damage->Penetrative==0)
			&&(damage->Fire>0)
			&&(damage->Electrical==0)
			&&(damage->Acid==0)
			) {
			burning=1;
		} else {
			burning=0;
		}

		if ((damage->Impact==0)
			&&(damage->Cutting==0)
			&&(damage->Penetrative==0)
			&&(damage->Fire==0)
			&&(damage->Electrical>0)
			&&(damage->Acid==0)
			) {
			electrical=1;
		} else {
			electrical=0;
		}

		this_death=GetMarineDeathSequence(&marineStatusPointer->HModelController,root,marineStatusPointer->Wounds,marineStatusPointer->Wounds,
			deathtype,&facing,burning,marineStatusPointer->IAmCrouched,electrical);

		GLOBALASSERT(this_death);

		Remove_Delta_Sequence(&marineStatusPointer->HModelController,"Elevation");
		Remove_Delta_Sequence(&marineStatusPointer->HModelController,"HitDelta");
		Remove_Delta_Sequence(&marineStatusPointer->HModelController,"Minigun");
		Remove_Delta_Sequence(&marineStatusPointer->HModelController,"sprintheaddelta");

		Convert_Marine_To_Corpse(sbPtr,this_death);
	}

	/* See if anyone saw that? */
	for (a=0; a<NumActiveStBlocks; a++) {
		candidate=ActiveStBlockList[a];
		GLOBALASSERT(candidate);

		if (candidate->I_SBtype==I_BehaviourMarine) {
			/* Are you already suspicious? */
			marineStatusPointer = (MARINE_STATUS_BLOCK *)(candidate->SBdataptr);

			/* Did you see that? */
			if (NPCCanSeeTarget(candidate,sbPtr,MARINE_NEAR_VIEW_WIDTH)) {

				if (marineStatusPointer->Android==0) {
					if (gibbFactor) {
						marineStatusPointer->Courage-=20000;
					} else if (head==NULL) {
						marineStatusPointer->Courage-=15000;
					} else {
						marineStatusPointer->Courage-=10000;
					}
				}

				if ((marineStatusPointer->suspicious==0)||(marineStatusPointer->using_squad_suspicion)) {
					/* Okay, react. */
					marineStatusPointer->suspicious=MARINE_PARANOIA_TIME;
					marineStatusPointer->suspect_point=sbPtr->DynPtr->Position;
					/* Set this to zero when you get a *new* suspicion. */
					marineStatusPointer->previous_suspicion=0;
					marineStatusPointer->using_squad_suspicion=0;
				}
			}
		}
	}
}

// MarineIsDamaged: Deals with a hit on a marine. A marine that is dying, or that is not drawn when it is not a network game, is not hurt further (the one that is not drawn is destroyed). Wounds are added up; if he is still alive he screams (burning, acid or wounded; acid makes him step away from it), looks panicked, and forgets his target; an android loses its health if both hands are gone. When his health has run out his face changes, the kill is counted for the game's statistics unless the player is a marine, and KillMarine is called. Otherwise the part of his body that was hit chooses a hit animation (for the side of the hit), the alarm is raised in his module, and he suspects the place the hit came from; an android with a hand shot off takes his one-handed weapon.
void MarineIsDamaged(STRATEGYBLOCK *sbPtr, DAMAGE_PROFILE *damage, int multiple, int wounds,SECTION_DATA *Section,VECTORCH *incoming)
{

	MARINE_STATUS_BLOCK *marineStatusPointer;

	if (HudsonWorldIsLive) {
		Hudson_HeWasHit(sbPtr, damage->Id);
	}

	LOCALASSERT(sbPtr);
	LOCALASSERT(sbPtr->containingModule);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	/* if we're dying, do nothing */
	if(marineStatusPointer->behaviourState==MBS_Dying)
	{
		/* MFS should be dying, too */
		return;
	}

	/* In a network game a far marine can be hit by a player who's near him, and he has a corpse and a death target like any other */
	if((!(sbPtr->SBdptr))&&(AvP.Network==I_No_Network))
	{
		DestroyAnyStrategyBlock(sbPtr);
		return;
	}

	marineStatusPointer->Wounds|=wounds;

	if (sbPtr->SBDamageBlock.Health > 0) {

		if (marineStatusPointer->Mission==MM_RunAroundOnFire) {
			Marine_BurningScream(sbPtr);
		} else if ((damage->Impact==0)
			&&(damage->Cutting==0)
			&&(damage->Penetrative==0)
			&&(damage->Fire==0)
			&&(damage->Electrical==0)
			&&(damage->Acid>0)
			) {
			Marine_AcidScream(sbPtr);
			if ((marineStatusPointer->behaviourState!=MBS_AcidAvoidance)
				&&(marineStatusPointer->behaviourState!=MBS_Firing)
				&&(marineStatusPointer->behaviourState!=MBS_Avoidance)
				&&(marineStatusPointer->behaviourState!=MBS_Dying)
				&&(marineStatusPointer->behaviourState!=MBS_PanicFire)
				&&(marineStatusPointer->behaviourState!=MBS_Reloading)
				&&(marineStatusPointer->behaviourState!=MBS_PumpAction)
				&&(marineStatusPointer->behaviourState!=MBS_GetWeapon)
				&&(marineStatusPointer->behaviourState!=MBS_PanicReloading))
			{
				Marine_Activate_AcidAvoidance_State(sbPtr,incoming);
			}
		} else {
			Marine_WoundedScream(sbPtr);
		}
		/* Open the mouth? */
		Marine_AssumePanicExpression(sbPtr);
	}

	/* Might want to get a new target? */

	marineStatusPointer->Target=NULL;

	if (marineStatusPointer->Android) {
		/* Kill non-functional androids. */
		if ((marineStatusPointer->Wounds&section_flag_left_hand)
			&&(marineStatusPointer->Wounds&section_flag_right_hand)) {
			sbPtr->SBDamageBlock.Health=0;
		}
	}

	/* reduce marine health */
	if(sbPtr->SBDamageBlock.Health <= 0) {
		/* marine experiences death */
		int dice=FastRandom()&65535;
		if (marineStatusPointer->Android) {
			Marine_SwitchExpression(sbPtr,3);
		} else if (dice<32768) {
			Marine_SwitchExpression(sbPtr,5);
		} else {
			Marine_SwitchExpression(sbPtr,4);
		}
		if (AvP.PlayerType!=I_Marine) {
			CurrentGameStats_CreatureKilled(sbPtr,Section);
		}
		KillMarine(sbPtr,damage,multiple,wounds,Section,incoming);
	} else {
		/* If not dead, play a hit delta. */
		DELTA_CONTROLLER *hitdelta;
		int frontback;

		hitdelta=Get_Delta_Sequence(&marineStatusPointer->HModelController,"HitDelta");

		if (incoming) {
			if (incoming->vz>=0) {
				frontback=0;
			} else {
				frontback=1;
			}
		} else {
			/* Default to front. */
			frontback=1;
		}

		if (hitdelta) {
			/* A hierarchy with hit deltas! */
			int CrouchSubSequence;
			int StandSubSequence;

			if (Section==NULL) {
				if (frontback==0) {
					CrouchSubSequence=MCrSS_HitChestBack;
					StandSubSequence=MSSS_HitChestBack;
				} else {
					CrouchSubSequence=MCrSS_HitChestFront;
					StandSubSequence=MSSS_HitChestFront;
				}
			} else if (Section->sempai->flags&section_flag_head) {
				if (frontback==0) {
					CrouchSubSequence=MCrSS_HitHeadBack;
					StandSubSequence=MSSS_HitHeadBack;
				} else {
					CrouchSubSequence=MCrSS_HitHeadFront;
					StandSubSequence=MSSS_HitHeadFront;
				}
			} else if ((Section->sempai->flags&section_flag_left_arm)
				||(Section->sempai->flags&section_flag_left_hand)) {
				if (frontback==0) {
					CrouchSubSequence=MCrSS_HitRightArm;
					StandSubSequence=MSSS_HitRightArm;
				} else {
					CrouchSubSequence=MCrSS_HitLeftArm;
					StandSubSequence=MSSS_HitLeftArm;
				}
			} else if ((Section->sempai->flags&section_flag_right_arm)
				||(Section->sempai->flags&section_flag_right_hand)) {
				if (frontback==0) {
					CrouchSubSequence=MCrSS_HitLeftArm;
					StandSubSequence=MSSS_HitLeftArm;
				} else {
					CrouchSubSequence=MCrSS_HitRightArm;
					StandSubSequence=MSSS_HitRightArm;
				}
			} else if ((Section->sempai->flags&section_flag_left_leg)
				||(Section->sempai->flags&section_flag_left_foot)) {
				if (frontback==0) {
					CrouchSubSequence=MCrSS_HitRightLeg;
					StandSubSequence=MSSS_HitRightLeg;
				} else {
					CrouchSubSequence=MCrSS_HitLeftLeg;
					StandSubSequence=MSSS_HitLeftLeg;
				}
			} else if ((Section->sempai->flags&section_flag_right_leg)
				||(Section->sempai->flags&section_flag_right_foot)) {
				if (frontback==0) {
					CrouchSubSequence=MCrSS_HitLeftLeg;
					StandSubSequence=MSSS_HitLeftLeg;
				} else {
					CrouchSubSequence=MCrSS_HitRightLeg;
					StandSubSequence=MSSS_HitRightLeg;
				}
			} else {
				/* Chest or misc. hit. */
				if (frontback==0) {
					CrouchSubSequence=MCrSS_HitChestBack;
					StandSubSequence=MSSS_HitChestBack;
				} else {
					CrouchSubSequence=MCrSS_HitChestFront;
					StandSubSequence=MSSS_HitChestFront;
				}
			}


			if(marineStatusPointer->IAmCrouched) {
				if (HModelSequence_Exists(&marineStatusPointer->HModelController,(int)HMSQT_MarineCrouch,CrouchSubSequence)) {
					Start_Delta_Sequence(hitdelta,(int)HMSQT_MarineCrouch,CrouchSubSequence,-1); /* Was (ONE_FIXED>>2) */
				}
			} else {
				if (HModelSequence_Exists(&marineStatusPointer->HModelController,(int)HMSQT_MarineStand,StandSubSequence)) {
					Start_Delta_Sequence(hitdelta,(int)HMSQT_MarineStand,StandSubSequence,-1); /* Was (ONE_FIXED>>2) */
				}
			}
			hitdelta->Playing=1;
			/* Not looped. */

		}

		/* Finally, warn the squad. */
		ZoneAlert(3,sbPtr->containingModule->m_aimodule);
		/* And become suspicious. */
		marineStatusPointer->suspicious=MARINE_PARANOIA_TIME;
		/* Set this to zero when you get a *new* suspicion. */
		marineStatusPointer->previous_suspicion=0;
		marineStatusPointer->using_squad_suspicion=0;
		if (incoming) {
			marineStatusPointer->suspect_point=*incoming;
			/* Flip it round! */
			marineStatusPointer->suspect_point.vx=-marineStatusPointer->suspect_point.vx;
			marineStatusPointer->suspect_point.vy=-marineStatusPointer->suspect_point.vy;
			marineStatusPointer->suspect_point.vz=-marineStatusPointer->suspect_point.vz;
			Normalise(&marineStatusPointer->suspect_point);
			marineStatusPointer->suspect_point.vx>>=5;
			marineStatusPointer->suspect_point.vy>>=5;
			marineStatusPointer->suspect_point.vz>>=5;
		} else {
			marineStatusPointer->suspect_point.vx=0;
			marineStatusPointer->suspect_point.vy=0;
			marineStatusPointer->suspect_point.vz=-2000;
		}
		RotateVector(&marineStatusPointer->suspect_point,&sbPtr->DynPtr->OrientMat);

		marineStatusPointer->suspect_point.vx+=sbPtr->DynPtr->Position.vx;
		marineStatusPointer->suspect_point.vy+=sbPtr->DynPtr->Position.vy;
		marineStatusPointer->suspect_point.vz+=sbPtr->DynPtr->Position.vz;

		/* Switch wounded androids into an appropriate state. */
		if (marineStatusPointer->Android) {
			if (marineStatusPointer->Wounds&section_flag_left_hand) {
				if (marineStatusPointer->My_Weapon->id!=MNPCW_AndroidSpecial) {
					Marine_Enter_OneArmShotgun_State(sbPtr);
				}
			} else if (marineStatusPointer->Wounds&section_flag_right_hand) {
				if (marineStatusPointer->My_Weapon->id!=MNPCW_Android_Pistol_Special) {
					Marine_Enter_OneArmPistol_State(sbPtr);
				}
			}

		}

	}

}



/*------------------------Patrick 24/2/97-----------------------------
  Marine far state behaviour functions
  --------------------------------------------------------------------*/

// Execute_MFS_Firing: Runs a marine out of sight that was firing: a marine out of sight cannot fire, so his gun flash is taken away, his firing sound is stopped with the one that ends it, and he is asked to wait.
static STATE_RETURN_CONDITION Execute_MFS_Firing(STRATEGYBLOCK *sbPtr)
{

	MARINE_STATUS_BLOCK *marineStatusPointer;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
    LOCALASSERT(marineStatusPointer);

	/* I can't deal with this right now.  Better wait instead. */

	/* Remove the gunflash */
	if(marineStatusPointer->myGunFlash)
	{
		RemoveNPCGunFlashEffect(marineStatusPointer->myGunFlash);
		marineStatusPointer->myGunFlash = NULL;
	}
	/* .... and stop the sound */
	if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) {
		Sound_Stop(marineStatusPointer->soundHandle);
		Sound_Play(marineStatusPointer->My_Weapon->EndSound,"d",&(sbPtr->DynPtr->Position));
	}

	return(SRC_Request_Wait);

}

// Execute_MFS_Avoidance: Runs a marine out of sight that was getting round something: nothing blocks a marine out of sight, so the avoidance is reset and he is asked to go back to the state he came from (retreating, returning, responding, approaching), or to wander if it was another.
static STATE_RETURN_CONDITION Execute_MFS_Avoidance(STRATEGYBLOCK *sbPtr) {

	MARINE_STATUS_BLOCK *marineStatusPointer;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
    LOCALASSERT(marineStatusPointer);

	/* High on the list of Things Not To Be Doing. */

	#if ALL_NEW_AVOIDANCE
	Initialise_AvoidanceManager(sbPtr,&marineStatusPointer->avoidanceManager);
	#endif

	switch (marineStatusPointer->lastState) {
		case MBS_Retreating:
			return(SRC_Request_Retreat);
			break;
		case MBS_Returning:
			return(SRC_Request_Return);
			break;
		case MBS_Responding:
			return(SRC_Request_Respond);
			break;
		case MBS_Approaching:
			/* Go directly to approach.  Do not pass GO.  Do not collect 200 zorkmids. */
			return(SRC_Request_Approach);
			break;
		default:
			return(SRC_Request_Wander);
			break;
	}
	/* Still here? */
	return(SRC_Request_Wander);

}

// Execute_MFS_Wait: Runs a marine out of sight that is waiting: he turns to face what he is suspicious of, or, if he has nothing to face, picks a point to look at (GetPointToFaceMarineTowards) and turns to it. A marine who waits to wander, and a guard, answer no alerts; of the others, all but a marine who guards his own module and one with nothing to do ask to respond when the squad's alert is in another module he can get to. When his move time has run out, he asks to wander now and then (about 1 time in 32), otherwise he waits on.
static STATE_RETURN_CONDITION Execute_MFS_Wait(STRATEGYBLOCK *sbPtr)
{

	MARINE_STATUS_BLOCK *marineStatusPointer;
	AIMODULE *targetModule=0;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
    LOCALASSERT(marineStatusPointer);

	if (marineStatusPointer->suspicious) {
		int correctlyOrientated;
		VECTORCH orientationDirn;

		orientationDirn.vx =  marineStatusPointer->suspect_point.vx - sbPtr->DynPtr->Position.vx;
		orientationDirn.vy = 0;
		orientationDirn.vz = marineStatusPointer->suspect_point.vz - sbPtr->DynPtr->Position.vz;
		correctlyOrientated = NPCOrientateToVector(sbPtr, &orientationDirn,NPC_TURNRATE,NULL);
		marineStatusPointer->gotapoint=0;
	}

	/* Might want to spin on the spot. */
	if (marineStatusPointer->gotapoint==1) {

		VECTORCH orientationDirn;
		int correctlyOrientated;

		orientationDirn.vx = marineStatusPointer->wanderData.worldPosition.vx - sbPtr->DynPtr->Position.vx;
		orientationDirn.vy = 0;
		orientationDirn.vz = marineStatusPointer->wanderData.worldPosition.vz - sbPtr->DynPtr->Position.vz;

		correctlyOrientated = NPCOrientateToVector(sbPtr, &orientationDirn,ONE_FIXED,NULL);

		if (correctlyOrientated) {
			marineStatusPointer->gotapoint=2;
			/* Done. */
		}

	} else if (marineStatusPointer->gotapoint==0) {
		GetPointToFaceMarineTowards(sbPtr,&marineStatusPointer->wanderData.worldPosition);
	}


	/* See if you're allowed to respond. */

	if (
		(marineStatusPointer->Mission==MM_Wait_Then_Wander)
		||(marineStatusPointer->Mission==MM_Guard)
		) {
		return(SRC_No_Change);
	}

	/* Possible response?  LocalGuarders are allowed to wander. */

	if ((NpcSquad.alertZone)&&(marineStatusPointer->Mission!=MM_LocalGuard)
		&&(marineStatusPointer->Mission!=MM_NonCom)) {
		if (sbPtr->containingModule->m_aimodule!=NpcSquad.alertZone) {
			if (NpcSquad.responseLevel>0) {
				/* Picked up a target.  Can we move to respond? */
				targetModule = FarNPC_GetTargetAIModuleForMarineRespond(sbPtr);
				if (targetModule) {
					NpcSquad.responseLevel--;
					return(SRC_Request_Respond);
				}
			}
		}
	}

	/* Decrement the Far state timer */
	marineStatusPointer->stateTimer -= NormalFrameTime;
	/* check if far state timer has timed-out. If so, it is time
	to do something. Otherwise just return. */
	if(marineStatusPointer->stateTimer > 0) return(SRC_No_Change);

	/* Might want to wander. */

	if ((FastRandom()&65535)<2048)
	{
		/* we should be wandering... we're bored of waiting. */
		return(SRC_Request_Wander);
	}

	/* reset timer */
	marineStatusPointer->stateTimer = MARINE_FAR_MOVE_TIME;
	return(SRC_No_Change);

}

// Execute_MFS_SentryMode: Runs a guard out of sight that is on sentry duty. In the module of his post he turns to face what he is suspicious of, or looks about (like a marine waiting), and if he has been pushed off his spot, he is put back on it when it is further than SENTRY_SENSITIVITY away. In any other module, he moves, when his move time has run out, to the next module on the way to his post (or wanders if there is none), and never engages or answers the squad.
static STATE_RETURN_CONDITION Execute_MFS_SentryMode(STRATEGYBLOCK *sbPtr)
{
	MARINE_STATUS_BLOCK *marineStatusPointer;
	AIMODULE *targetModule = 0;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
    LOCALASSERT(marineStatusPointer);

	/* Okay, so you're a Sentry who's been pushed off his spot. */

	if ((sbPtr->containingModule->m_aimodule==marineStatusPointer->missionmodule)
		||(marineStatusPointer->missionmodule==NULL)) {

		if (marineStatusPointer->missionmodule!=NULL) {
			int dist;
			VECTORCH offset;
			/* Relocate? */

			offset.vx=sbPtr->DynPtr->Position.vx-marineStatusPointer->my_spot.vx;
			offset.vy=sbPtr->DynPtr->Position.vy-marineStatusPointer->my_spot.vy;
			offset.vz=sbPtr->DynPtr->Position.vz-marineStatusPointer->my_spot.vz;
			/* Fix for midair start points, grrrr. */
			offset.vy>>=2;

			dist=Approximate3dMagnitude(&offset);

			if (dist>SENTRY_SENSITIVITY) {
				sbPtr->DynPtr->Position=marineStatusPointer->my_spot;
				// the spot comes from the level and may be outside every module. Then it keeps the module it has
				{
					MODULE *spotModule = ModuleFromPosition(&(sbPtr->DynPtr->Position), sbPtr->containingModule);
					if (spotModule)
					{
						sbPtr->containingModule = spotModule;
					}
				}

			}
		}

		if (marineStatusPointer->suspicious) {
			int correctlyOrientated;
			VECTORCH orientationDirn;

			orientationDirn.vx = marineStatusPointer->suspect_point.vx - sbPtr->DynPtr->Position.vx;
			orientationDirn.vy = 0;
			orientationDirn.vz = marineStatusPointer->suspect_point.vz - sbPtr->DynPtr->Position.vz;
			correctlyOrientated = NPCOrientateToVector(sbPtr, &orientationDirn,NPC_TURNRATE,NULL);
			marineStatusPointer->gotapoint=0;
		}

		/* Might want to spin on the spot. */
		if (marineStatusPointer->gotapoint==1) {

			VECTORCH orientationDirn;
			int correctlyOrientated;

			orientationDirn.vx = marineStatusPointer->wanderData.worldPosition.vx - sbPtr->DynPtr->Position.vx;
			orientationDirn.vy = 0;
			orientationDirn.vz = marineStatusPointer->wanderData.worldPosition.vz - sbPtr->DynPtr->Position.vz;

			correctlyOrientated = NPCOrientateToVector(sbPtr, &orientationDirn,ONE_FIXED,NULL);

			if (correctlyOrientated) {
				marineStatusPointer->gotapoint=2;
				/* Done. */
			}

		} else if (marineStatusPointer->gotapoint==0) {
			GetPointToFaceMarineTowards(sbPtr,&marineStatusPointer->wanderData.worldPosition);
		}

	} else {

		/* Decrement the Far state timer */
		marineStatusPointer->stateTimer -= NormalFrameTime;
		/* check if far state timer has timed-out. If so, it is time
		to do something. Otherwise just return. */
		if(marineStatusPointer->stateTimer > 0) return(SRC_No_Change);

		/* Never engage, and ignore alerts. */

		if (sbPtr->containingModule->m_aimodule==marineStatusPointer->missionmodule) {
			/* Same state next frame. */
			return(SRC_No_Change);
		}

		/* get the target module... */

		targetModule = GetNextModuleForLink(sbPtr->containingModule->m_aimodule,marineStatusPointer->missionmodule,7,0);

		/* If there is no target module, we're way out there.  Better wander a bit more. */
		if(!targetModule)
		{
			targetModule = FarNPC_GetTargetAIModuleForWander(sbPtr, marineStatusPointer->lastmodule, 0);
		}
		/* Examine target, and decide what to do */
		GLOBALASSERT(AIModuleIsPhysical(targetModule));
		ProcessFarMarineTargetModule(sbPtr, targetModule);
		/* reset timer */
		marineStatusPointer->stateTimer = MARINE_FAR_MOVE_TIME;
	}
	return(SRC_No_Change);
}
#if 0
// Execute_MFS_Hunt: Runs a marine out of sight that is hunting: when his move time has run out, he asks to wander if he is not aware of a target; otherwise he moves towards the module of his target (FarNPC_GetTargetAIModuleForHunt), or asks to wait if there is no way to it. Nothing calls it.
static STATE_RETURN_CONDITION Execute_MFS_Hunt(STRATEGYBLOCK *sbPtr)
{
	MARINE_STATUS_BLOCK *marineStatusPointer;
	AIMODULE *targetModule = 0;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
    LOCALASSERT(marineStatusPointer);

	/* Decrement the Far state timer */
	marineStatusPointer->stateTimer -= NormalFrameTime;
	/* check if far state timer has timed-out. If so, it is time
	to do something. Otherwise just return. */
	if(marineStatusPointer->stateTimer > 0) return(SRC_No_Change);

	/* check for state changes */

	if ((!MarineIsAwareOfTarget(sbPtr))
		||(marineStatusPointer->Target!=Player->ObStrategyBlock))
	{
		/* we should be wandering... can't hunt other NPCs */
		return(SRC_Request_Wander);
	}

	/* get the target module... */
	targetModule = FarNPC_GetTargetAIModuleForHunt(sbPtr,0);

	/* if there is no target module, it means that the pred is trapped in an
	unlinked module. In this case, reset the timer and return. */
	if(!targetModule)
	{
		marineStatusPointer->stateTimer = MARINE_FAR_MOVE_TIME;
		return(SRC_Request_Wait);
	}
	/* Examine target, and decide what to do */
	GLOBALASSERT(AIModuleIsPhysical(targetModule));
	ProcessFarMarineTargetModule(sbPtr, targetModule);
	/* reset timer */
	marineStatusPointer->stateTimer = MARINE_FAR_MOVE_TIME;
	return(SRC_No_Change);
}
#endif

// Execute_MFS_Approach: Runs a marine out of sight that is approaching a target: he wanders if he is not aware of a target; asks to fire if the module of the target can be seen from his; otherwise he moves one module on the way to the target, and asks to return (a pathfinder) or wait if there is none.
static STATE_RETURN_CONDITION Execute_MFS_Approach(STRATEGYBLOCK *sbPtr) {

	MARINE_STATUS_BLOCK *marineStatusPointer;
	AIMODULE *targetModule = 0;
	MODULE *tcm;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
    LOCALASSERT(marineStatusPointer);

	if (!MarineIsAwareOfTarget(sbPtr))
	{
		/* we should be wandering... can't hunt other NPCs */
		return(SRC_Request_Wander);
	}

	/* See if we can fire? */

	if (marineStatusPointer->Target) {
		if (marineStatusPointer->Target->containingModule) {
			if (IsModuleVisibleFromModule(marineStatusPointer->Target->containingModule,sbPtr->containingModule)) {
				/* Take the shot? */
				return(SRC_Request_Fire);
			}
		}
	}

	/* Can't fire.  We want to get closer, then. */

	if (marineStatusPointer->Target->containingModule) {
		tcm=marineStatusPointer->Target->containingModule;
	} else {
		tcm=ModuleFromPosition(&marineStatusPointer->Target->DynPtr->Position,sbPtr->containingModule);
	}

	if (tcm) {
		targetModule=GetNextModuleForLink(sbPtr->containingModule->m_aimodule,tcm->m_aimodule,7,0);
	}

	if (targetModule) {
		/* We have somewhere to go. */
		GLOBALASSERT(AIModuleIsPhysical(targetModule));
		ProcessFarMarineTargetModule(sbPtr, targetModule);
		/* reset timer */
		marineStatusPointer->stateTimer = MARINE_FAR_MOVE_TIME;
		marineStatusPointer->destinationmodule=targetModule;
		return(SRC_No_Change);
	}

	/* Can't do nothin.  Better wait, then.  Everything else will see to itself. */
	if (marineStatusPointer->Mission==MM_Pathfinder) {
		return(SRC_Request_Return);
	} else {
		return(SRC_Request_Wait);
	}
}


// Execute_MFS_Respond: Runs a marine out of sight that is answering an alert: when his move time has run out, he approaches if he is aware of a target; waits when he has arrived in the alert zone (the alert is then deprioritised) or when there is no way there; otherwise he moves one module on the way.
static STATE_RETURN_CONDITION Execute_MFS_Respond(STRATEGYBLOCK *sbPtr)
{
	MARINE_STATUS_BLOCK *marineStatusPointer;
	AIMODULE *targetModule = 0;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
    LOCALASSERT(marineStatusPointer);

	/* Decrement the Far state timer */
	marineStatusPointer->stateTimer -= NormalFrameTime;

	if (ShowSquadState) {
		if (marineStatusPointer->destinationmodule==NULL) {
			PrintDebuggingText("Target module is NULL\n");
		} else {
			PrintDebuggingText("Target module is %s\n",(*(marineStatusPointer->destinationmodule->m_module_ptrs))->name);
		}
	}

	/* check if far state timer has timed-out. If so, it is time
	to do something. Otherwise just return. */
	if(marineStatusPointer->stateTimer > 0) {
		return(SRC_No_Change);
	}

	/* check for state changes */

	if (MarineIsAwareOfTarget(sbPtr)) {
		/* Picked up a target. */
		return(SRC_Request_Approach);
	}

	/* get the target module... */
	targetModule = FarNPC_GetTargetAIModuleForMarineRespond(sbPtr);

	if (targetModule==sbPtr->containingModule->m_aimodule) {
		/* We've arrived. */
		DeprioritiseAlert(sbPtr->containingModule->m_aimodule);
		/* Hey, if it's real, there'll be a new one soon enough. */
		return(SRC_Request_Wait);
	}

	/* if there is no target module, it means that the pred is trapped in an
	unlinked module. In this case, reset the timer and return. */
	if(!targetModule)
	{
		/* We can't do it. */
		return(SRC_Request_Wait);
	}
	/* Examine target, and decide what to do */
	GLOBALASSERT(AIModuleIsPhysical(targetModule));
	ProcessFarMarineTargetModule(sbPtr, targetModule);
	/* reset timer */
	marineStatusPointer->stateTimer = MARINE_FAR_MOVE_TIME;
	marineStatusPointer->destinationmodule=targetModule;
	return(SRC_No_Change);

}

// Execute_MFS_Wander: Runs a marine out of sight that is wandering: when his move time has run out, he approaches if he is aware of a target; responds to an alert in another module he can get to (not a marine who guards his own module); sometimes (about 1 time in 32) asks to wait; and otherwise moves to a module to wander to (FarNPC_GetTargetAIModuleForWander).
static STATE_RETURN_CONDITION Execute_MFS_Wander(STRATEGYBLOCK *sbPtr)
{
	MARINE_STATUS_BLOCK *marineStatusPointer;
	AIMODULE *targetModule = 0;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
    LOCALASSERT(marineStatusPointer);

	/* Decrement the Far state timer */
	marineStatusPointer->stateTimer -= NormalFrameTime;
	/* check if far state timer has timed-out. If so, it is time
	to do something. Otherwise just return. */
	if(marineStatusPointer->stateTimer > 0) {
		return(SRC_No_Change);
	}

	/* check for state changes */
	if(MarineIsAwareOfTarget(sbPtr))
	/* Hack! */
	{
		/* we should be hunting */
		return(SRC_Request_Approach);
	}

	/* New alert? */
	if ((NpcSquad.alertZone)&&(marineStatusPointer->Mission!=MM_LocalGuard)
		&&(marineStatusPointer->Mission!=MM_NonCom)) {
		if (sbPtr->containingModule->m_aimodule!=NpcSquad.alertZone) {
			if (NpcSquad.responseLevel>0) {
				/* Picked up a target.  Can we move to respond? */
				targetModule = FarNPC_GetTargetAIModuleForMarineRespond(sbPtr);
				if (targetModule) {
					NpcSquad.responseLevel--;
					return(SRC_Request_Respond);
				}
			}
		}
	}

	/* Bored of wandering?  How about we wait a while? */
	if ((FastRandom()&65535)<2048)
	{
		/* we should be wandering... we're bored of waiting. */
		return(SRC_Request_Wait);
	}

	/* get the target module... */
	targetModule = FarNPC_GetTargetAIModuleForWander(sbPtr, marineStatusPointer->lastmodule, 0);

	/* if there is no target module, it means that the pred is trapped in an
	unlinked module. In this case, reset the timer and return. */
	if(!targetModule)
	{
		marineStatusPointer->stateTimer = MARINE_FAR_MOVE_TIME;
		return(SRC_No_Change);
	}
	/* Examine target, and decide what to do */
	GLOBALASSERT(AIModuleIsPhysical(targetModule));
	ProcessFarMarineTargetModule(sbPtr, targetModule);
	/* reset timer */
	marineStatusPointer->stateTimer = MARINE_FAR_MOVE_TIME;
	return(SRC_No_Change);
}

// Execute_MFS_Return: Runs a guard of his own module, or a pathfinder, that is out of sight and on his way back to his post: when his move time has run out, he approaches if he is aware of a target; waits when he has got back; otherwise he moves one module on the way to the module of his mission, or wanders if there is none. If that module is not a real place, a wandering mission replaces his mission (not for a marine with nothing to do) and he waits.
static STATE_RETURN_CONDITION Execute_MFS_Return(STRATEGYBLOCK *sbPtr)
{
	MARINE_STATUS_BLOCK *marineStatusPointer;
	AIMODULE *targetModule = 0;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
    LOCALASSERT(marineStatusPointer);

	/* Okay, so you're a LocalGuard or Pathfinder who's gotten lost. */

	/* Decrement the Far state timer */
	marineStatusPointer->stateTimer -= NormalFrameTime;
	/* check if far state timer has timed-out. If so, it is time
	to do something. Otherwise just return. */
	if(marineStatusPointer->stateTimer > 0) return(SRC_No_Change);

	/* check for state changes */
	if(MarineIsAwareOfTarget(sbPtr))
	/* Hack! */
	{
		/* we should be engaging */
		return(SRC_Request_Approach);
	}

	/* Ignore alerts? */
	#if 0
	if ((NpcSquad.alertZone)&&(marineStatusPointer->Mission!=MM_LocalGuard)
		&&(marineStatusPointer->Mission!=MM_NonCom)) {
		if (sbPtr->containingModule->m_aimodule!=NpcSquad.alertZone) {
			if (NpcSquad.responseLevel>0) {
				/* Picked up a target.  Can we move to respond? */
				targetModule = FarNPC_GetTargetAIModuleForMarineRespond(sbPtr);
				if (targetModule) {
					NpcSquad.responseLevel--;
					return(SRC_Request_Respond);
				}
			}
		}
	}
	#endif

	/* Never break out of return unless your life is in danger! */

	/* Or unless we're back. */

	if (sbPtr->containingModule->m_aimodule==marineStatusPointer->missionmodule) {
		return(SRC_Request_Wait);
	}

	/* get the target module... */

	targetModule = GetNextModuleForLink(sbPtr->containingModule->m_aimodule,marineStatusPointer->missionmodule,7,0);

	/* If there is no target module, we're way out there.  Better wander a bit more. */
	if(!targetModule)
	{
		targetModule = FarNPC_GetTargetAIModuleForWander(sbPtr, marineStatusPointer->lastmodule, 0);
	}
	/* Examine target, and decide what to do */
	if (AIModuleIsPhysical(targetModule)==0) {
		#if 0
		/* No longer a straight assert: not it's breakpointable. */
		GLOBALASSERT(0);
		#else
		/* We're probably fubared.  Change to Wander. */
		if (marineStatusPointer->Mission!=MM_NonCom) {
			/* Dunno what a NonCom is doing here, but Code Defensively! */
			marineStatusPointer->Mission=MM_Wander;
		}
		return(SRC_Request_Wait);
		#endif
	}
	ProcessFarMarineTargetModule(sbPtr, targetModule);
	/* reset timer */
	marineStatusPointer->stateTimer = MARINE_FAR_MOVE_TIME;
	return(SRC_No_Change);
}

// Execute_MFS_Pathfinder: Runs a pathfinder that is out of sight, following his path: when his move time has run out, he approaches if he is aware of a target; wanders if he has no path or step, or the step is not in the level; asks to return if he is not in the module of his step (it becomes his mission module); otherwise he moves to the next module of the path and the step number moves on with him.
static STATE_RETURN_CONDITION Execute_MFS_Pathfinder(STRATEGYBLOCK *sbPtr)
{
	MARINE_STATUS_BLOCK *marineStatusPointer;
	AIMODULE *targetModule = 0;
	int nextModuleIndex;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
    LOCALASSERT(marineStatusPointer);

	/* Okay, so you're a LocalGuard or Pathfinder who's gotten lost. */

	/* Decrement the Far state timer */
	marineStatusPointer->stateTimer -= NormalFrameTime;
	/* check if far state timer has timed-out. If so, it is time
	to do something. Otherwise just return. */
	if(marineStatusPointer->stateTimer > 0) return(SRC_No_Change);

	/* check for state changes */
	if(MarineIsAwareOfTarget(sbPtr))
	/* Hack! */
	{
		/* we should be engaging */
		return(SRC_Request_Approach);
	}

	/* Ignore alerts. */

	/* Never break out of pathfinder unless your life is in danger! */

	/* Okay, so where are we exactly? */

	if ((marineStatusPointer->stepnumber<0)||(marineStatusPointer->path<0)) {
		/* Get OUT! */
		return(SRC_Request_Wander);
	}

	targetModule = TranslatePathIndex(marineStatusPointer->stepnumber,marineStatusPointer->path);

	if (targetModule==NULL) {
		/* Oh, to heck with this.  Try to wander. */
		return(SRC_Request_Wander);
	}

	/* Right, so there is a somewhere to get to. */

	if (targetModule!=sbPtr->containingModule->m_aimodule) {
		/* But we're nowhere near it.  Geeze... */
		marineStatusPointer->missionmodule=targetModule;
		return(SRC_Request_Return);
	}

	/* Okay, so now we need to know where to go now. */

	nextModuleIndex=GetNextModuleInPath(marineStatusPointer->stepnumber,marineStatusPointer->path);
	GLOBALASSERT(nextModuleIndex>=0);
	/* If that fires, it's Richard's fault. */
	targetModule=TranslatePathIndex(nextModuleIndex,marineStatusPointer->path);
	GLOBALASSERT(targetModule);
	/* Ditto. */
	marineStatusPointer->stepnumber=nextModuleIndex;

	/* Examine target, and decide what to do */
	GLOBALASSERT(AIModuleIsPhysical(targetModule));
	ProcessFarMarineTargetModule(sbPtr, targetModule);
	/* reset timer */
	marineStatusPointer->stateTimer = MARINE_FAR_MOVE_TIME;
	return(SRC_No_Change);
}

// Execute_MFS_Retreat: Runs a marine out of sight that is running away: the module he fears is the one of his target if he is aware of one (otherwise where he is); he picks a module away from it (General_GetAIModuleForRetreat) and moves one module on the way there each time his move time runs out; he asks to wait if there is no way.
static STATE_RETURN_CONDITION Execute_MFS_Retreat(STRATEGYBLOCK *sbPtr)
{
	MARINE_STATUS_BLOCK *marineStatusPointer;
	AIMODULE *targetModule = 0;
	AIMODULE *old_fearmod;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
    LOCALASSERT(marineStatusPointer);

	/* Decrement the Far state timer */
	marineStatusPointer->stateTimer -= (NormalFrameTime<<1);
	/* Double speed, remember? */

	/* check if far state timer has timed-out. If so, it is time
	to do something. Otherwise just return. */
	if(marineStatusPointer->stateTimer > 0) {
		return(SRC_No_Change);
	}

	old_fearmod=marineStatusPointer->fearmodule;

	/* From where am I running? */
	if(MarineIsAwareOfTarget(sbPtr)) {
		marineStatusPointer->fearmodule=marineStatusPointer->Target->containingModule->m_aimodule;
	} else if (marineStatusPointer->fearmodule==NULL) {
		marineStatusPointer->fearmodule=sbPtr->containingModule->m_aimodule;
	}

	if (marineStatusPointer->fearmodule!=old_fearmod) {
		marineStatusPointer->destinationmodule = General_GetAIModuleForRetreat(sbPtr,marineStatusPointer->fearmodule,5);
	}

	targetModule = GetNextModuleForLink(sbPtr->containingModule->m_aimodule,marineStatusPointer->destinationmodule,6,0);

	if(!targetModule)
	{
		/* We can't do it. */
		return(SRC_Request_Wait);
	}
	/* Examine target, and decide what to do */
	GLOBALASSERT(AIModuleIsPhysical(targetModule));
	ProcessFarMarineTargetModule(sbPtr, targetModule);
	/* reset timer */
	marineStatusPointer->stateTimer = MARINE_FAR_MOVE_TIME;
	marineStatusPointer->destinationmodule=targetModule;
	return(SRC_No_Change);

}

// ProcessFarMarineTargetModule: Acts on how a marine out of sight can get into targetModule (GetTargetAIModuleStatus): he moves into a room, an air duct, an open lift door, an open proximity door or an open security door (LocateFarNPCInAIModule); he triggers a closed proximity or security door so as to catch it open next time; and at a lift or a closed lift door, or with no way in, he turns round.
static void ProcessFarMarineTargetModule(STRATEGYBLOCK *sbPtr, AIMODULE* targetModule)
{
	NPC_TARGETMODULESTATUS targetStatus;
	MARINE_STATUS_BLOCK *marineStatusPointer;

	LOCALASSERT(sbPtr);
	LOCALASSERT(targetModule);
	LOCALASSERT(sbPtr->I_SBtype == I_BehaviourMarine);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	targetStatus = GetTargetAIModuleStatus(sbPtr, targetModule, 0); // added 3rd parameter. assume its correct?
	switch(targetStatus)
	{
		case(NPCTM_NoEntryPoint):
		{
			/* do nothing */
			FarNpc_FlipAround(sbPtr);
			break;
		}
		case(NPCTM_NormalRoom):
		{
			/* locate to target	*/
			LocateFarNPCInAIModule(sbPtr, targetModule);
			break;
		}
		case(NPCTM_AirDuct):
		{
			/* loacate to target */
			LocateFarNPCInAIModule(sbPtr, targetModule);
			break;
		}
		case(NPCTM_LiftTeleport):
		{
			/* do nothing */
			FarNpc_FlipAround(sbPtr);
			break;
		}
		case(NPCTM_ProxDoorOpen):
		{
			LocateFarNPCInAIModule(sbPtr, targetModule);
			break;
		}
		case(NPCTM_ProxDoorNotOpen):
		{
			MODULE *renderModule;
			renderModule=*(targetModule->m_module_ptrs);
			/* trigger the door, and set timer to quick so we can catch the door when it's open */
			((PROXDOOR_BEHAV_BLOCK *)renderModule->m_sbptr->SBdataptr)->marineTrigger = 1;
			break;
		}
		case(NPCTM_LiftDoorOpen):
		{
			///* do nothing - can't use lifts	*/
			//FarNpc_FlipAround(sbPtr);
			/* What the hell!!! */
			LocateFarNPCInAIModule(sbPtr, targetModule);
			break;
		}
		case(NPCTM_LiftDoorNotOpen):
		{
		   	/*  do nothing - can't open lift doors */
			FarNpc_FlipAround(sbPtr);
		   	break;
		}
		case(NPCTM_SecurityDoorOpen):
		{
			/* locate to target, and move thro' quick as we can't retrigger	*/
			LocateFarNPCInAIModule(sbPtr, targetModule);
			break;
		}
		case(NPCTM_SecurityDoorNotOpen):
		{
			MODULE *renderModule;
			renderModule=*(targetModule->m_module_ptrs);
			/* do some door opening stuff here. Door should stay open for long enough
			for us to catch it open next time */
			RequestState((renderModule->m_sbptr),1,0);
		   	break;
		}
		default:
		{
			LOCALASSERT(1==0);
		}
	}
}


/*------------------------Patrick 24/2/97-----------------------------
  Marine near state behaviour functions
  --------------------------------------------------------------------*/

// Marine_Enter_SentryMode_State: Puts a marine on sentry duty: he stands still with a neutral face, plays his waiting animation and picks a point to look at.
void Marine_Enter_SentryMode_State(STRATEGYBLOCK *sbPtr) {

	MARINE_STATUS_BLOCK *marineStatusPointer;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	marineStatusPointer->gotapoint=0;

	marineStatusPointer->volleySize = 0;
	marineStatusPointer->lastState=marineStatusPointer->behaviourState;
	marineStatusPointer->behaviourState = MBS_Sentry;
	marineStatusPointer->stateTimer = ONE_FIXED; /* Ignored anyway... */

	Marine_QueueNeutralExpression(sbPtr);

	#if 0
	if(marineStatusPointer->IAmCrouched) {
		SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineCrouch,MCSS_Standard,ONE_FIXED,(ONE_FIXED>>3));
	} else {
		if (marineStatusPointer->suspicious) {
			if (HModelSequence_Exists(&marineStatusPointer->HModelController,HMSQT_MarineStand,MSSS_Wait_Alert)) {
				SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineStand,MSSS_Wait_Alert,(ONE_FIXED<<2),(ONE_FIXED>>3));
			} else {
				SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineStand,MSSS_Standard,ONE_FIXED,(ONE_FIXED>>3));
			}
		} else {
			SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineStand,MSSS_Standard,ONE_FIXED,(ONE_FIXED>>3));
		}
	}
	#else
	HandleWaitingAnimations(sbPtr);
	#endif

	GetPointToFaceMarineTowards(sbPtr,&marineStatusPointer->wanderData.worldPosition);

}

// Marine_Enter_Wait_State: Makes a marine wait: he stands with a neutral face, plays his waiting animation, picks a point to look at, and waits for a time of between 1 and 2 seconds before he decides anything else.
void Marine_Enter_Wait_State(STRATEGYBLOCK *sbPtr) {

	MARINE_STATUS_BLOCK *marineStatusPointer = NULL;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	marineStatusPointer->gotapoint = 0;

	marineStatusPointer->internalState = 0;
	marineStatusPointer->volleySize = 0;
	marineStatusPointer->lastState = marineStatusPointer->behaviourState;
	marineStatusPointer->behaviourState = MBS_Waiting;
	marineStatusPointer->stateTimer = MARINE_NEARWAITTIME;

	Marine_QueueNeutralExpression(sbPtr);

	#if 0
	if(marineStatusPointer->IAmCrouched) {
		SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineCrouch,MCSS_Standard,ONE_FIXED,(ONE_FIXED>>3));
	} else {
		if (HModelSequence_Exists(&marineStatusPointer->HModelController,(int)HMSQT_MarineStand,(int)MSSS_Stand_To_Fidget)) {
			SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineStand,MSSS_Stand_To_Fidget,((ONE_FIXED*3)/2),(ONE_FIXED>>3));
			marineStatusPointer->HModelController.LoopAfterTweening=0;
		} else {
			SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineStand,MSSS_Standard,ONE_FIXED,(ONE_FIXED>>3));
		}
	}
	#else
	HandleWaitingAnimations(sbPtr);
	#endif

	GetPointToFaceMarineTowards(sbPtr,&marineStatusPointer->wanderData.worldPosition);

}

// Marine_Enter_Firing_State: Makes a marine start firing at his target: his volley is cleared, his firing time is that of his weapon and his weapon aims at the target's place. He may crouch (more likely when the target is near or well above him; never an android), and may fire from the hip, if his model has that animation (less likely the more courage he has, and never for a guard). The animation for the posture is started, his face is a grimace (a wink for a pulse rifle fired standing), and a grenade launcher or shotgun starts in its first stage.
void Marine_Enter_Firing_State(STRATEGYBLOCK *sbPtr) {

	MARINE_STATUS_BLOCK *marineStatusPointer;
	int range;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	marineStatusPointer->gotapoint=0;
	range=VectorDistance((&marineStatusPointer->Target->DynPtr->Position),(&sbPtr->DynPtr->Position));

	marineStatusPointer->lastState=marineStatusPointer->behaviourState;
	marineStatusPointer->behaviourState = MBS_Firing;
	marineStatusPointer->volleySize = 0;

	if (marineStatusPointer->My_Weapon->id!=MNPCW_MPistol) {
		marineStatusPointer->lastroundhit=0;
	}
	if ((marineStatusPointer->My_Weapon->id==MNPCW_Flamethrower)||
		(marineStatusPointer->My_Weapon->id==MNPCW_MFlamer)) {
		marineStatusPointer->weapon_variable=0;
	}

	marineStatusPointer->lasthitsection=NULL;
	marineStatusPointer->stateTimer = marineStatusPointer->My_Weapon->FiringTime;
	GLOBALASSERT(marineStatusPointer->Target);
	NPCGetTargetPosition(&(marineStatusPointer->weaponTarget),marineStatusPointer->Target);

	{
		DELTA_CONTROLLER *delta;
		/* There should be NO head turn delta. */
		delta=Get_Delta_Sequence(&marineStatusPointer->HModelController,"sprintheaddelta");
		if (delta) {
			Remove_Delta_Sequence(&marineStatusPointer->HModelController,"sprintheaddelta");
		}
	}

	/* Arbitrarily decide to crouch? */
	if (marineStatusPointer->Android) {
		marineStatusPointer->IAmCrouched=0;
	} else {
		int prob;

		prob=20000;

		if (range<6000) {
			prob+=10000;
		}

		if ((marineStatusPointer->Target->DynPtr->Position.vy-sbPtr->DynPtr->Position.vy)>3000) {
			prob+=20000;
		}

		if ((FastRandom()&65535)<prob) {
			marineStatusPointer->IAmCrouched=1;
		}
	}

	if (HModelSequence_Exists(&marineStatusPointer->HModelController,HMSQT_MarineStand,MSSS_FireFromHips)) {
		int target;

		target=(marineStatusPointer->Courage>>1);
		if (marineStatusPointer->Mission==MM_Guard) {
			target+=32767;
		}

		if ((FastRandom()&((ONE_FIXED<<1)-1))>target) {
			marineStatusPointer->FiringAnim=1;
		} else {
			marineStatusPointer->FiringAnim=0;
		}
	} else {
		marineStatusPointer->FiringAnim=0;
	}

	if(marineStatusPointer->IAmCrouched) {
		SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineCrouch,MCrSS_Attack_Primary,-1,(ONE_FIXED>>3));
	} else {
		if (marineStatusPointer->FiringAnim==1) {
			SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineStand,MSSS_FireFromHips,-1,(ONE_FIXED>>3));
		} else {
			if (marineStatusPointer->My_Weapon->id!=MNPCW_TwoPistols) {
				SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineStand,MSSS_Attack_Primary,-1,(ONE_FIXED>>3));
			} else {
				/* Two Pistols uses Stand Standard. */
				SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineStand,MSSS_Standard,-1,(ONE_FIXED>>3));
			}
		}
	}

	if (marineStatusPointer->My_Weapon->id==MNPCW_PulseRifle) {
		if ((marineStatusPointer->FiringAnim==0)&&(marineStatusPointer->IAmCrouched==0)) {
			/* Wink 2. */
			Marine_QueueWink2Expression(sbPtr);
		} else {
			Marine_QueueGrimaceExpression(sbPtr);
		}
	} else {
		Marine_QueueGrimaceExpression(sbPtr);
	}

	/* This next for firing only! */
	marineStatusPointer->HModelController.StopAfterTweening=1;

	if (marineStatusPointer->My_Weapon->id==MNPCW_GrenadeLauncher) {
		/* Why do we need internalState 1 here again? */
		marineStatusPointer->internalState=1;
		marineStatusPointer->HModelController.Looped=0;
		marineStatusPointer->HModelController.LoopAfterTweening=0;

		/* Put loft in now? */
		{
			int range;
			range=VectorDistance((&marineStatusPointer->weaponTarget),(&sbPtr->DynPtr->Position));

			marineStatusPointer->weaponTarget.vy-=(range/8);
		}
	}

	if ((marineStatusPointer->My_Weapon->id==MNPCW_MShotgun)
		||(marineStatusPointer->My_Weapon->id==MNPCW_Android)
		||(marineStatusPointer->My_Weapon->id==MNPCW_AndroidSpecial)) {
		marineStatusPointer->internalState=1;
		marineStatusPointer->HModelController.Looped=0;
		marineStatusPointer->HModelController.LoopAfterTweening=0;
	}

}

// Marine_Enter_Avoidance_State: Makes a marine get round whatever blocks him: the way to go is worked out from what is in the way (NPCGetAvoidanceDirection), his waypoints are cleared, the moving animation is played, and the time for it is NPC_AVOIDTIME. The state he came from is remembered.
void Marine_Enter_Avoidance_State(STRATEGYBLOCK *sbPtr) {

	MARINE_STATUS_BLOCK *marineStatusPointer;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	/* Make sure obstruction is set! */

	marineStatusPointer->gotapoint=0;

	NPC_InitMovementData(&(marineStatusPointer->moveData));
	InitWaypointManager(&marineStatusPointer->waypointManager);
	NPCGetAvoidanceDirection(sbPtr, &(marineStatusPointer->moveData.avoidanceDirn),&marineStatusPointer->obstruction);
	marineStatusPointer->volleySize = 0;
	marineStatusPointer->lastState=marineStatusPointer->behaviourState;
	marineStatusPointer->behaviourState = MBS_Avoidance;
	marineStatusPointer->stateTimer = NPC_AVOIDTIME;

	#if 0
	if(marineStatusPointer->IAmCrouched) {
		SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineCrawl,MCrSS_Standard,ONE_FIXED,(ONE_FIXED>>3));
	} else {
		SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineRun,MRSS_Standard,ONE_FIXED,(ONE_FIXED>>3));
	}
	#else
	HandleMovingAnimations(sbPtr);
	#endif

	/* Don't interfere with expression... */

}

// Marine_Enter_Wander_State: Makes a marine wander: his movement, wander place and waypoints are cleared, he has a neutral face and plays his moving animation. The state he came from is remembered.
void Marine_Enter_Wander_State(STRATEGYBLOCK *sbPtr) {

	MARINE_STATUS_BLOCK *marineStatusPointer;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	marineStatusPointer->gotapoint=0;

	NPC_InitMovementData(&(marineStatusPointer->moveData));
	NPC_InitWanderData(&(marineStatusPointer->wanderData));
	InitWaypointManager(&marineStatusPointer->waypointManager);
	marineStatusPointer->volleySize = 0;
	marineStatusPointer->lastState=marineStatusPointer->behaviourState;
	marineStatusPointer->behaviourState = MBS_Wandering;
	marineStatusPointer->stateTimer = MARINE_NEAR_TIMEBETWEENFIRING;

	Marine_QueueNeutralExpression(sbPtr);

	#if 0
	if(marineStatusPointer->IAmCrouched) {
		SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineCrawl,MCrSS_Standard,ONE_FIXED,(ONE_FIXED>>3));
	} else {
		if (HModelSequence_Exists(&marineStatusPointer->HModelController,HMSQT_MarineRun,MRSS_Mooch_Bored)) {
			SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineRun,MRSS_Mooch_Bored,ONE_FIXED,(ONE_FIXED>>3));
		} else {
			SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineRun,MRSS_Standard,ONE_FIXED,(ONE_FIXED>>3));
		}
	}
	#else
	HandleMovingAnimations(sbPtr);
	#endif

}

// Marine_Enter_Approach_State: Makes a marine approach the place he is going to (a target or a place he suspects): his movement and waypoints are cleared, he has a neutral face and plays his moving animation. The state he came from is remembered.
void Marine_Enter_Approach_State(STRATEGYBLOCK *sbPtr) {

	MARINE_STATUS_BLOCK *marineStatusPointer;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	marineStatusPointer->gotapoint=0;

	marineStatusPointer->volleySize = 0;
	NPC_InitMovementData(&(marineStatusPointer->moveData));
	InitWaypointManager(&marineStatusPointer->waypointManager);
	marineStatusPointer->lastState=marineStatusPointer->behaviourState;
	marineStatusPointer->behaviourState = MBS_Approaching;

	marineStatusPointer->stateTimer = MARINE_NEAR_TIMEBETWEENFIRING;

	/* Neutral??? */
	Marine_QueueNeutralExpression(sbPtr);

	#if 0
	if(marineStatusPointer->IAmCrouched) {
		SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineCrawl,MCrSS_Standard,ONE_FIXED,(ONE_FIXED>>3));
	} else {
		if (marineStatusPointer->Target==NULL) {
			if (HModelSequence_Exists(&marineStatusPointer->HModelController,HMSQT_MarineRun,MRSS_Mooch_Alert)) {
				SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineRun,MRSS_Mooch_Alert,ONE_FIXED,(ONE_FIXED>>3));
			} else {
				SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineRun,MRSS_Standard,ONE_FIXED,(ONE_FIXED>>3));
			}
		} else {
			SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineRun,MRSS_Standard,ONE_FIXED,(ONE_FIXED>>3));
		}
	}
	#else
	HandleMovingAnimations(sbPtr);
	#endif

	marineStatusPointer->destinationmodule=NULL;

}

// Marine_Enter_Hunt_State: Makes a marine go and look for his target: his movement and waypoints are cleared, he has a neutral face and runs (or crawls, if crouched). The state of the marine is set to wandering, so that it is the wandering function that runs him. Nothing calls it.
void Marine_Enter_Hunt_State(STRATEGYBLOCK *sbPtr) {

	MARINE_STATUS_BLOCK *marineStatusPointer;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	marineStatusPointer->gotapoint=0;

	marineStatusPointer->volleySize = 0;
	NPC_InitMovementData(&(marineStatusPointer->moveData));
	InitWaypointManager(&marineStatusPointer->waypointManager);
	marineStatusPointer->lastState=marineStatusPointer->behaviourState;
	marineStatusPointer->behaviourState = MBS_Wandering; /* CHANGE ME!!! */

	marineStatusPointer->stateTimer = MARINE_NEAR_TIMEBETWEENFIRING;

	/* This really shouldn't be called, should it? */
	Marine_QueueNeutralExpression(sbPtr);

	if(marineStatusPointer->IAmCrouched) {
		SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineCrawl,MCrSS_Standard,ONE_FIXED,(ONE_FIXED>>3));
	} else {
		SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineRun,MRSS_Standard,ONE_FIXED,(ONE_FIXED>>3));
	}

}

// Marine_Enter_Respond_State: Makes a marine answer the squad's alert: one is taken off the number of marines still needed (NpcSquad.responseLevel); his movement is cleared; he has a neutral face; he is suspicious of the place of the alert (or of the squad's own suspect point if there is none), and plays his moving animation. The state he came from is remembered.
void Marine_Enter_Respond_State(STRATEGYBLOCK *sbPtr) {

	MARINE_STATUS_BLOCK *marineStatusPointer;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	marineStatusPointer->gotapoint=0;

	marineStatusPointer->volleySize = 0;
	NPC_InitMovementData(&(marineStatusPointer->moveData));
	marineStatusPointer->lastState=marineStatusPointer->behaviourState;
	marineStatusPointer->behaviourState = MBS_Responding;

	if (NpcSquad.responseLevel) {
		NpcSquad.responseLevel--;
	}

	marineStatusPointer->stateTimer = MARINE_NEAR_TIMEBETWEENFIRING;

	/* Determined! */
	Marine_QueueNeutralExpression(sbPtr);

	/* We must now be suspicious. */
	marineStatusPointer->suspicious=MARINE_PARANOIA_TIME;
	marineStatusPointer->suspect_point=NpcSquad.squad_suspect_point;
	/* That'll do as a default. */
	if (NpcSquad.alertZone) {
		/* Gotta have a point. */
		marineStatusPointer->suspect_point=NpcSquad.alertZone->m_world;
	}
	/* Set this to zero when you get a *new* suspicion. */
	marineStatusPointer->previous_suspicion=0;
	marineStatusPointer->using_squad_suspicion=1;

	#if 0
	if(marineStatusPointer->IAmCrouched) {
		SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineCrawl,MCrSS_Standard,ONE_FIXED,(ONE_FIXED>>3));
	} else {
		SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineRun,MRSS_Standard,ONE_FIXED,(ONE_FIXED>>3));
	}
	#else
	HandleMovingAnimations(sbPtr);
	#endif

}

// Marine_Enter_Return_State: Makes a marine go back to his post or module: his movement and waypoints are cleared, he has a neutral face and plays his moving animation. The state he came from is remembered.
void Marine_Enter_Return_State(STRATEGYBLOCK *sbPtr) {

	MARINE_STATUS_BLOCK *marineStatusPointer;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	marineStatusPointer->gotapoint=0;

	marineStatusPointer->volleySize = 0;
	NPC_InitMovementData(&(marineStatusPointer->moveData));
	InitWaypointManager(&marineStatusPointer->waypointManager);
	marineStatusPointer->lastState=marineStatusPointer->behaviourState;
	marineStatusPointer->behaviourState = MBS_Returning;

	marineStatusPointer->destinationmodule=NULL;

	marineStatusPointer->stateTimer = MARINE_NEAR_TIMEBETWEENFIRING;

	Marine_QueueNeutralExpression(sbPtr);

	#if 0
	if(marineStatusPointer->IAmCrouched) {
		SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineCrawl,MCrSS_Standard,ONE_FIXED,(ONE_FIXED>>3));
	} else {
		SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineRun,MRSS_Standard,ONE_FIXED,(ONE_FIXED>>3));
	}
	#else
	HandleMovingAnimations(sbPtr);
	#endif

}

// Marine_Enter_Pathfinder_State: Makes a marine follow his path: his movement and waypoints are cleared, he has a neutral face and plays his moving animation. The state he came from is remembered.
void Marine_Enter_Pathfinder_State(STRATEGYBLOCK *sbPtr) {

	MARINE_STATUS_BLOCK *marineStatusPointer;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	marineStatusPointer->gotapoint=0;

	marineStatusPointer->volleySize = 0;
	NPC_InitMovementData(&(marineStatusPointer->moveData));
	InitWaypointManager(&marineStatusPointer->waypointManager);
	marineStatusPointer->lastState=marineStatusPointer->behaviourState;
	marineStatusPointer->behaviourState = MBS_Pathfinding;

	marineStatusPointer->destinationmodule=NULL;

	marineStatusPointer->stateTimer = MARINE_NEAR_TIMEBETWEENFIRING;

	Marine_QueueNeutralExpression(sbPtr);

	#if 0
	if(marineStatusPointer->IAmCrouched) {
		SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineCrawl,MCrSS_Standard,ONE_FIXED,(ONE_FIXED>>3));
	} else {
		SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineRun,MRSS_Standard,ONE_FIXED,(ONE_FIXED>>3));
	}
	#else
	HandleMovingAnimations(sbPtr);
	#endif

}

// Marine_Enter_Retreat_State: Makes a marine run away: his movement and waypoints are cleared, the module he fears is forgotten, and half the time he looks panicked and screams, otherwise he grimaces. He plays his moving animation. The state he came from is remembered.
void Marine_Enter_Retreat_State(STRATEGYBLOCK *sbPtr) {

	MARINE_STATUS_BLOCK *marineStatusPointer;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	marineStatusPointer->gotapoint=0;

	marineStatusPointer->volleySize = 0;
	NPC_InitMovementData(&(marineStatusPointer->moveData));
	InitWaypointManager(&marineStatusPointer->waypointManager);
	marineStatusPointer->lastState=marineStatusPointer->behaviourState;
	marineStatusPointer->behaviourState = MBS_Retreating;

	marineStatusPointer->stateTimer = MARINE_NEAR_TIMEBETWEENFIRING;

	marineStatusPointer->fearmodule=NULL;
	/* It'll get set on state execution. */

	if ((FastRandom()&65535)<32767) {
		Marine_QueuePanicExpression(sbPtr);
		Marine_PanicScream(sbPtr);
	} else {
		Marine_QueueGrimaceExpression(sbPtr);
	}

	#if 0
	if(marineStatusPointer->IAmCrouched) {
		SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineCrawl,MCrSS_Standard,ONE_FIXED,(ONE_FIXED>>3));
	} else {
		SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineRun,MRSS_Standard,ONE_FIXED,(ONE_FIXED>>3));
	}
	#endif
	/* Actually, sequence change is done in the function now. */

}

// Marine_Enter_Taunt_State: Makes a marine taunt: if his model has a taunt animation, it is played with a shout and sometimes a wink, for a time of 1 to 2 seconds; if not, he waits instead.
void Marine_Enter_Taunt_State(STRATEGYBLOCK *sbPtr) {

	MARINE_STATUS_BLOCK *marineStatusPointer;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	{
		DELTA_CONTROLLER *delta;
		/* There should be NO head turn delta. */
		delta=Get_Delta_Sequence(&marineStatusPointer->HModelController,"sprintheaddelta");
		if (delta) {
			Remove_Delta_Sequence(&marineStatusPointer->HModelController,"sprintheaddelta");
		}
	}

	if (HModelSequence_Exists(&marineStatusPointer->HModelController,(int)HMSQT_MarineStand,(int)MSSS_Taunt_One)) {

		marineStatusPointer->gotapoint=0;
		marineStatusPointer->internalState=0;
		marineStatusPointer->volleySize = 0;
		marineStatusPointer->lastState=marineStatusPointer->behaviourState;
		marineStatusPointer->behaviourState = MBS_Taunting;
		marineStatusPointer->stateTimer = MARINE_NEARWAITTIME;

		SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineStand,MSSS_Taunt_One,-1,(ONE_FIXED>>3));
		marineStatusPointer->HModelController.LoopAfterTweening=0;
	} else {
		/* Aw, forget it. */
		Marine_Enter_Wait_State(sbPtr);
		return;
	}

	if ((FastRandom()&65535)<32767) {
		Marine_QueueWink1Expression(sbPtr);
	}

	Marine_TauntShout(sbPtr);

}

// Marine_Enter_Reload_State: Makes a marine reload: his gun flash and firing sound are stopped, he grimaces and plays the reload animation of his weapon.
void Marine_Enter_Reload_State(STRATEGYBLOCK *sbPtr) {

	MARINE_STATUS_BLOCK *marineStatusPointer;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	GLOBALASSERT(HModelSequence_Exists(&marineStatusPointer->HModelController,(int)HMSQT_MarineStand,marineStatusPointer->My_Weapon->Reload_Sequence));

	marineStatusPointer->gotapoint=0;
	marineStatusPointer->internalState=0;
	marineStatusPointer->volleySize = 0;
	marineStatusPointer->lastState=marineStatusPointer->behaviourState;
	marineStatusPointer->behaviourState = MBS_Reloading;
	marineStatusPointer->stateTimer = MARINE_NEARWAITTIME;

	{
		DELTA_CONTROLLER *delta;
		/* There should be NO head turn delta. */
		delta=Get_Delta_Sequence(&marineStatusPointer->HModelController,"sprintheaddelta");
		if (delta) {
			Remove_Delta_Sequence(&marineStatusPointer->HModelController,"sprintheaddelta");
		}
	}

	/* Dunno if this is right. */
	Marine_QueueGrimaceExpression(sbPtr);

	/* Remove the gunflash */
	if(marineStatusPointer->myGunFlash)
	{
		RemoveNPCGunFlashEffect(marineStatusPointer->myGunFlash);
		marineStatusPointer->myGunFlash = NULL;
	}
	/* .... and stop the sound */
	if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) {
		Sound_Stop(marineStatusPointer->soundHandle);
		Sound_Play(marineStatusPointer->My_Weapon->EndSound,"d",&(sbPtr->DynPtr->Position));
	}

	SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineStand,marineStatusPointer->My_Weapon->Reload_Sequence,-1,(ONE_FIXED>>3));
	marineStatusPointer->HModelController.LoopAfterTweening=0;

}

// Marine_Enter_PanicReload_State: Makes a marine reload in a panic: half the time he looks panicked and screams (angrily, if he has a weapon), and his gun flash and firing sound are stopped. He plays the panic reload animation if his model has one, and the reload animation of his weapon if not.
void Marine_Enter_PanicReload_State(STRATEGYBLOCK *sbPtr) {

	MARINE_STATUS_BLOCK *marineStatusPointer;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	GLOBALASSERT(HModelSequence_Exists(&marineStatusPointer->HModelController,(int)HMSQT_MarineStand,marineStatusPointer->My_Weapon->Reload_Sequence));

	marineStatusPointer->gotapoint=0;
	marineStatusPointer->internalState=0;
	marineStatusPointer->volleySize = 0;
	marineStatusPointer->lastState=marineStatusPointer->behaviourState;
	marineStatusPointer->behaviourState = MBS_PanicReloading;
	marineStatusPointer->stateTimer = MARINE_NEARWAITTIME;

	{
		DELTA_CONTROLLER *delta;
		/* There should be NO head turn delta. */
		delta=Get_Delta_Sequence(&marineStatusPointer->HModelController,"sprintheaddelta");
		if (delta) {
			Remove_Delta_Sequence(&marineStatusPointer->HModelController,"sprintheaddelta");
		}
	}

	if ((FastRandom()&65535)<32767) {
		Marine_QueuePanicExpression(sbPtr);
		if (marineStatusPointer->My_Weapon->id==MNPCW_MUnarmed) {
			Marine_PanicScream(sbPtr);
		} else {
			Marine_AngryScream(sbPtr);
		}
	} else {
		Marine_QueueGrimaceExpression(sbPtr);
	}

	/* Remove the gunflash */
	if(marineStatusPointer->myGunFlash)
	{
		RemoveNPCGunFlashEffect(marineStatusPointer->myGunFlash);
		marineStatusPointer->myGunFlash = NULL;
	}
	/* .... and stop the sound */
	if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) {
		Sound_Stop(marineStatusPointer->soundHandle);
		Sound_Play(marineStatusPointer->My_Weapon->EndSound,"d",&(sbPtr->DynPtr->Position));
	}

	if (HModelSequence_Exists(&marineStatusPointer->HModelController,(int)HMSQT_MarineStand,MSSS_Panic_Reload)) {
		SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineStand,MSSS_Panic_Reload,-1,(ONE_FIXED>>3));
	} else {
		SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineStand,marineStatusPointer->My_Weapon->Reload_Sequence,-1,(ONE_FIXED>>3));
	}
	marineStatusPointer->HModelController.LoopAfterTweening=0;

}

// Marine_Enter_PumpAction_State: Makes a marine pump his gun (a shotgun between two shots): his gun flash and firing sound are stopped, he grimaces and plays the pumping animation, crouched or standing.
void Marine_Enter_PumpAction_State(STRATEGYBLOCK *sbPtr) {

	MARINE_STATUS_BLOCK *marineStatusPointer;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	GLOBALASSERT(HModelSequence_Exists(&marineStatusPointer->HModelController,(int)HMSQT_MarineStand,MSSS_PumpAction));

	/* Maintain many things from fire. */
	marineStatusPointer->gotapoint=0;
	marineStatusPointer->lastState=marineStatusPointer->behaviourState;
	marineStatusPointer->behaviourState = MBS_PumpAction;

	{
		DELTA_CONTROLLER *delta;
		/* There should be NO head turn delta. */
		delta=Get_Delta_Sequence(&marineStatusPointer->HModelController,"sprintheaddelta");
		if (delta) {
			Remove_Delta_Sequence(&marineStatusPointer->HModelController,"sprintheaddelta");
		}
	}

	/* Dunno if this is right. */
	Marine_QueueGrimaceExpression(sbPtr);

	/* Remove the gunflash */
	if(marineStatusPointer->myGunFlash)
	{
		RemoveNPCGunFlashEffect(marineStatusPointer->myGunFlash);
		marineStatusPointer->myGunFlash = NULL;
	}
	/* .... and stop the sound */
	if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) {
		Sound_Stop(marineStatusPointer->soundHandle);
		Sound_Play(marineStatusPointer->My_Weapon->EndSound,"d",&(sbPtr->DynPtr->Position));
	}

	if (marineStatusPointer->IAmCrouched) {
		SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineCrouch,MCrSS_PumpAction,-1,(ONE_FIXED>>5));
		marineStatusPointer->HModelController.LoopAfterTweening=0;
	} else {
		SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineStand,MSSS_PumpAction,-1,(ONE_FIXED>>5));
		marineStatusPointer->HModelController.LoopAfterTweening=0;
	}

}

// Marine_Enter_PanicFire_State: Makes a marine fire wildly. A marine with a SADAR or a skeeter pulls his pistol instead (Marine_Enter_PullPistol_State), and one with a molotov goes to firing if he has a target and waits if not. For the others, the volley and firing time are cleared, the gun aims at his target, and half the time he looks panicked and screams, otherwise he grimaces. If his model has no wild fire animation, he retreats instead and is suspicious for MARINE_PANIC_TIME.
void Marine_Enter_PanicFire_State(STRATEGYBLOCK *sbPtr) {

	MARINE_STATUS_BLOCK *marineStatusPointer;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	marineStatusPointer->gotapoint=0;

	{
		DELTA_CONTROLLER *delta;
		/* There should be NO head turn delta. */
		delta=Get_Delta_Sequence(&marineStatusPointer->HModelController,"sprintheaddelta");
		if (delta) {
			Remove_Delta_Sequence(&marineStatusPointer->HModelController,"sprintheaddelta");
		}
	}

	if (marineStatusPointer->My_Weapon->id==MNPCW_SADAR) {
		#if 0
		if (marineStatusPointer->Target) {
			Marine_Enter_Firing_State(sbPtr);
			return;
		} else {
			Marine_Enter_Wait_State(sbPtr);
			return;
		}
		#else
		Marine_Enter_PullPistol_State(sbPtr);
		return;
		#endif
	} else if (marineStatusPointer->My_Weapon->id==MNPCW_Skeeter) {
		Marine_Enter_PullPistol_State(sbPtr);
		return;
	} else if (marineStatusPointer->My_Weapon->id==MNPCW_MMolotov) {
		if (marineStatusPointer->Target) {
			Marine_Enter_Firing_State(sbPtr);
			return;
		} else {
			Marine_Enter_Wait_State(sbPtr);
			return;
		}
	}

	marineStatusPointer->internalState=0;
	marineStatusPointer->lastState=marineStatusPointer->behaviourState;
	marineStatusPointer->behaviourState = MBS_PanicFire;
	marineStatusPointer->volleySize = 0;

	if (marineStatusPointer->My_Weapon->id!=MNPCW_MPistol) {
		marineStatusPointer->lastroundhit=0;
	}
	if ((marineStatusPointer->My_Weapon->id==MNPCW_Flamethrower)||
		(marineStatusPointer->My_Weapon->id==MNPCW_MFlamer)) {
		marineStatusPointer->weapon_variable=0;
	}

	marineStatusPointer->lasthitsection=NULL;
	marineStatusPointer->stateTimer = marineStatusPointer->My_Weapon->FiringTime;
	if (marineStatusPointer->Target) {
		NPCGetTargetPosition(&(marineStatusPointer->weaponTarget),marineStatusPointer->Target);
	}

	if ((FastRandom()&65535)<32767) {
		Marine_QueuePanicExpression(sbPtr);
		if (marineStatusPointer->My_Weapon->id==MNPCW_MUnarmed) {
			Marine_PanicScream(sbPtr);
		} else {
			Marine_AngryScream(sbPtr);
		}
	} else {
		Marine_QueueGrimaceExpression(sbPtr);
	}

	if (HModelSequence_Exists(&marineStatusPointer->HModelController,(int)HMSQT_MarineStand,(int)MSSS_WildFire_0)) {
		/* *can* enter wild fire... */
		#if 0
		SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineStand,MSSS_WildFire_0,-1,(ONE_FIXED>>3));
		marineStatusPointer->HModelController.LoopAfterTweening=1;
		#endif
		/* Sequence will be set in the function. */
	} else {
		/* Aw, forget it. */
		Marine_Enter_Retreat_State(sbPtr);
		marineStatusPointer->suspicious=MARINE_PANIC_TIME;
	}

}

// Marine_Enter_PullPistol_State: Makes a marine put away his weapon and pull a pistol: his model is changed to the one of a marine with a pistol, with a full clip, and the animation of getting the weapon is played, while the gun flash and sound of the old weapon stop.
void Marine_Enter_PullPistol_State(STRATEGYBLOCK *sbPtr) {

	MARINE_STATUS_BLOCK *marineStatusPointer;
	SECTION *root;
	MARINE_WEAPON_DATA *pistol_data;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	GLOBALASSERT(marineStatusPointer->My_Weapon->ARealMarine);

	marineStatusPointer->gotapoint=0;
	marineStatusPointer->internalState=0;
	marineStatusPointer->volleySize = 0;
	marineStatusPointer->lastState=marineStatusPointer->behaviourState;
	marineStatusPointer->behaviourState = MBS_GetWeapon;
	marineStatusPointer->stateTimer = MARINE_NEARWAITTIME;

	{
		DELTA_CONTROLLER *delta;
		/* There should be NO head turn delta... */
		delta=Get_Delta_Sequence(&marineStatusPointer->HModelController,"sprintheaddelta");
		if (delta) {
			Remove_Delta_Sequence(&marineStatusPointer->HModelController,"sprintheaddelta");
		}
		/* ...and NO Minigun delta... */
		delta=Get_Delta_Sequence(&marineStatusPointer->HModelController,"Minigun");
		if (delta) {
			Remove_Delta_Sequence(&marineStatusPointer->HModelController,"Minigun");
		}
		/* ...and strip out HitDelta for now, too. */
		delta=Get_Delta_Sequence(&marineStatusPointer->HModelController,"HitDelta");
		if (delta) {
			Remove_Delta_Sequence(&marineStatusPointer->HModelController,"HitDelta");
		}
	}

	/* Now, try to be clever... */
	/* Turn into a pistol guy! */
	pistol_data=GetThisNPCMarineWeapon(MNPCW_PistolMarine);
	GLOBALASSERT(pistol_data);

	root=GetNamedHierarchyFromLibrary(pistol_data->Riffname,pistol_data->HierarchyName);
	GLOBALASSERT(root);

	marineStatusPointer->HModelController.Sequence_Type=HMSQT_MarineStand;
	marineStatusPointer->HModelController.Sub_Sequence=MSSS_Get_Weapon;
	/* That's to put the pistol in the right place... */
	Transmogrify_HModels(sbPtr,&marineStatusPointer->HModelController,root, 1, 1,0);
	marineStatusPointer->My_Weapon=pistol_data;
	marineStatusPointer->My_Gunflash_Section=GetThisSectionData(marineStatusPointer->HModelController.section_data,marineStatusPointer->My_Weapon->GunflashName);
	marineStatusPointer->My_Elevation_Section=GetThisSectionData(marineStatusPointer->HModelController.section_data,marineStatusPointer->My_Weapon->ElevationSection);
	/* Start loaded! */
	marineStatusPointer->clipammo=marineStatusPointer->My_Weapon->clip_size;

	/* Dunno if this is right. */
	Marine_QueueGrimaceExpression(sbPtr);

	/* Remove the gunflash */
	if(marineStatusPointer->myGunFlash)
	{
		RemoveNPCGunFlashEffect(marineStatusPointer->myGunFlash);
		marineStatusPointer->myGunFlash = NULL;
	}
	/* .... and stop the sound */
	if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) {
		Sound_Stop(marineStatusPointer->soundHandle);
		Sound_Play(marineStatusPointer->My_Weapon->EndSound,"d",&(sbPtr->DynPtr->Position));
	}

	SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineStand,MSSS_Get_Weapon,-1,(ONE_FIXED>>3));
	marineStatusPointer->HModelController.LoopAfterTweening=0;

	/* Attempt to put the hitdelta back? */
	if (HModelSequence_Exists(&marineStatusPointer->HModelController,(int)HMSQT_MarineStand,(int)MSSS_HitChestFront)) {
		DELTA_CONTROLLER *delta;
		delta=Add_Delta_Sequence(&marineStatusPointer->HModelController,"HitDelta",(int)HMSQT_MarineStand,(int)MSSS_HitChestFront,(ONE_FIXED>>2));
		GLOBALASSERT(delta);
		delta->Playing=0;
	}

	DeInitialise_HModel(&marineStatusPointer->HModelController);
	ProveHModel_Far(&marineStatusPointer->HModelController,sbPtr);

}

// Marine_Enter_OneArmShotgun_State: Makes an android that has lost a hand carry on with the weapon of a one-handed android (MNPCW_AndroidSpecial): his model is changed to it and he waits.
void Marine_Enter_OneArmShotgun_State(STRATEGYBLOCK *sbPtr) {

	MARINE_STATUS_BLOCK *marineStatusPointer;
	SECTION *root;
	MARINE_WEAPON_DATA *pistol_data;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	GLOBALASSERT(marineStatusPointer->Android);

	marineStatusPointer->gotapoint=0;
	marineStatusPointer->internalState=0;
	marineStatusPointer->volleySize = 0;
	marineStatusPointer->lastState=marineStatusPointer->behaviourState;
	marineStatusPointer->behaviourState = MBS_Waiting;
	marineStatusPointer->stateTimer = MARINE_NEARWAITTIME;

	{
		DELTA_CONTROLLER *delta;
		/* There should be NO head turn delta... */
		delta=Get_Delta_Sequence(&marineStatusPointer->HModelController,"sprintheaddelta");
		if (delta) {
			Remove_Delta_Sequence(&marineStatusPointer->HModelController,"sprintheaddelta");
		}
		/* ...and NO Minigun delta... */
		delta=Get_Delta_Sequence(&marineStatusPointer->HModelController,"Minigun");
		if (delta) {
			Remove_Delta_Sequence(&marineStatusPointer->HModelController,"Minigun");
		}
		/* ...and strip out HitDelta for now, too. */
		delta=Get_Delta_Sequence(&marineStatusPointer->HModelController,"HitDelta");
		if (delta) {
			Remove_Delta_Sequence(&marineStatusPointer->HModelController,"HitDelta");
		}
	}

	/* Now, try to be clever... */
	/* Turn into an Android Special!  */
	pistol_data=GetThisNPCMarineWeapon(MNPCW_AndroidSpecial);
	GLOBALASSERT(pistol_data);

	root=GetNamedHierarchyFromLibrary(pistol_data->Riffname,pistol_data->HierarchyName);
	GLOBALASSERT(root);

	marineStatusPointer->HModelController.Sequence_Type=HMSQT_MarineStand;
	marineStatusPointer->HModelController.Sub_Sequence=MSSS_Standard;
	/* That's to put the pistol in the right place... */
	Transmogrify_HModels(sbPtr,&marineStatusPointer->HModelController,root, 1, 1,0);
	marineStatusPointer->My_Weapon=pistol_data;
	marineStatusPointer->My_Gunflash_Section=GetThisSectionData(marineStatusPointer->HModelController.section_data,marineStatusPointer->My_Weapon->GunflashName);
	marineStatusPointer->My_Elevation_Section=GetThisSectionData(marineStatusPointer->HModelController.section_data,marineStatusPointer->My_Weapon->ElevationSection);

	/* Retain clipammo from the old shotgun. */

	/* Remove the gunflash */
	if(marineStatusPointer->myGunFlash)
	{
		RemoveNPCGunFlashEffect(marineStatusPointer->myGunFlash);
		marineStatusPointer->myGunFlash = NULL;
	}
	/* .... and stop the sound */
	if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) {
		Sound_Stop(marineStatusPointer->soundHandle);
		Sound_Play(marineStatusPointer->My_Weapon->EndSound,"d",&(sbPtr->DynPtr->Position));
	}

	SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineStand,MSSS_Standard,-1,(ONE_FIXED>>3));
	marineStatusPointer->HModelController.LoopAfterTweening=0;

	/* Attempt to put the hitdelta back? */
	if (HModelSequence_Exists(&marineStatusPointer->HModelController,(int)HMSQT_MarineStand,(int)MSSS_HitChestFront)) {
		DELTA_CONTROLLER *delta;
		delta=Add_Delta_Sequence(&marineStatusPointer->HModelController,"HitDelta",(int)HMSQT_MarineStand,(int)MSSS_HitChestFront,(ONE_FIXED>>2));
		GLOBALASSERT(delta);
		delta->Playing=0;
	}

	DeInitialise_HModel(&marineStatusPointer->HModelController);
	ProveHModel_Far(&marineStatusPointer->HModelController,sbPtr);

}

// Marine_Enter_OneArmPistol_State: Makes an android that has lost a hand carry on with the pistol of a one-handed android (MNPCW_Android_Pistol_Special): his model is changed to it and he waits.
void Marine_Enter_OneArmPistol_State(STRATEGYBLOCK *sbPtr) {

	MARINE_STATUS_BLOCK *marineStatusPointer;
	SECTION *root;
	MARINE_WEAPON_DATA *pistol_data;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	GLOBALASSERT(marineStatusPointer->Android);

	marineStatusPointer->gotapoint=0;
	marineStatusPointer->internalState=0;
	marineStatusPointer->volleySize = 0;
	marineStatusPointer->lastState=marineStatusPointer->behaviourState;
	marineStatusPointer->behaviourState = MBS_GetWeapon;
	marineStatusPointer->stateTimer = MARINE_NEARWAITTIME;

	{
		DELTA_CONTROLLER *delta;
		/* There should be NO head turn delta... */
		delta=Get_Delta_Sequence(&marineStatusPointer->HModelController,"sprintheaddelta");
		if (delta) {
			Remove_Delta_Sequence(&marineStatusPointer->HModelController,"sprintheaddelta");
		}
		/* ...and NO Minigun delta... */
		delta=Get_Delta_Sequence(&marineStatusPointer->HModelController,"Minigun");
		if (delta) {
			Remove_Delta_Sequence(&marineStatusPointer->HModelController,"Minigun");
		}
		/* ...and strip out HitDelta for now, too. */
		delta=Get_Delta_Sequence(&marineStatusPointer->HModelController,"HitDelta");
		if (delta) {
			Remove_Delta_Sequence(&marineStatusPointer->HModelController,"HitDelta");
		}
	}

	/* Now, try to be clever... */
	/* Turn into an Android Special!  */
	pistol_data=GetThisNPCMarineWeapon(MNPCW_Android_Pistol_Special);
	GLOBALASSERT(pistol_data);

	root=GetNamedHierarchyFromLibrary(pistol_data->Riffname,pistol_data->HierarchyName);
	GLOBALASSERT(root);

	marineStatusPointer->HModelController.Sequence_Type=HMSQT_MarineStand;
	marineStatusPointer->HModelController.Sub_Sequence=MSSS_Get_Weapon;
	/* That's to put the pistol in the right place... */
	Transmogrify_HModels(sbPtr,&marineStatusPointer->HModelController,root, 1, 1,0);
	marineStatusPointer->My_Weapon=pistol_data;
	marineStatusPointer->My_Gunflash_Section=GetThisSectionData(marineStatusPointer->HModelController.section_data,marineStatusPointer->My_Weapon->GunflashName);
	marineStatusPointer->My_Elevation_Section=GetThisSectionData(marineStatusPointer->HModelController.section_data,marineStatusPointer->My_Weapon->ElevationSection);
	/* Start loaded! */
	marineStatusPointer->clipammo=marineStatusPointer->My_Weapon->clip_size;

	/* Remove the gunflash */
	if(marineStatusPointer->myGunFlash)
	{
		RemoveNPCGunFlashEffect(marineStatusPointer->myGunFlash);
		marineStatusPointer->myGunFlash = NULL;
	}
	/* .... and stop the sound */
	if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) {
		Sound_Stop(marineStatusPointer->soundHandle);
		Sound_Play(marineStatusPointer->My_Weapon->EndSound,"d",&(sbPtr->DynPtr->Position));
	}

	SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineStand,MSSS_Get_Weapon,-1,(ONE_FIXED>>3));
	marineStatusPointer->HModelController.LoopAfterTweening=0;

	/* Attempt to put the hitdelta back? */
	if (HModelSequence_Exists(&marineStatusPointer->HModelController,(int)HMSQT_MarineStand,(int)MSSS_HitChestFront)) {
		DELTA_CONTROLLER *delta;
		delta=Add_Delta_Sequence(&marineStatusPointer->HModelController,"HitDelta",(int)HMSQT_MarineStand,(int)MSSS_HitChestFront,(ONE_FIXED>>2));
		GLOBALASSERT(delta);
		delta->Playing=0;
	}

	DeInitialise_HModel(&marineStatusPointer->HModelController);
	ProveHModel_Far(&marineStatusPointer->HModelController,sbPtr);

}

// Execute_MNS_Approach: Runs a drawn marine that is approaching a target or a place he suspects. He plays his moving animation. With no target in mind and nothing suspected he waits. With a target he asks to fire when it is closer than his weapon's ForceFireRange, or, each time his time between shots runs out, when he can see it and it is in the weapon's range. Otherwise he walks (nearSpeed) towards the module on the way to it, using the waypoints in the module, and in the module of the target to the target itself; towards a suspected place he goes the same way and, when he is within SUSPECT_SENSITIVITY of it, he stops suspecting it and waits (a pathfinder returns). A way that is blocked, or one he cannot reach, asks for avoidance; an obstacle that can be destroyed is damaged.
static STATE_RETURN_CONDITION Execute_MNS_Approach(STRATEGYBLOCK *sbPtr)
{
	MARINE_STATUS_BLOCK *marineStatusPointer;
	VECTORCH velocityDirection = {0,0,0};
	VECTORCH targetPosition;
	int targetIsAirduct = 0;
	int range;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	HandleMovingAnimations(sbPtr);

	/* now check for state changes... firstly, if we can no longer attack the target, go
	to wander */
	if(!(MarineIsAwareOfTarget(sbPtr)))
	{
		if (marineStatusPointer->suspicious==0) {
			/* Return to wait.  Nothing to worry about. */
			return(SRC_Request_Wait);
		}

	} else {

		/* We have a target that we are aware of. */

		range=VectorDistance((&marineStatusPointer->Target->DynPtr->Position),(&sbPtr->DynPtr->Position));

		/* if we are close... go directly to firing */
		if(range < marineStatusPointer->My_Weapon->ForceFireRange)
		{
			/* switch directly to firing, at this distance */

			return(SRC_Request_Fire);
		}

		/* if our state timer has run out in approach state, see if we can fire*/
		if(marineStatusPointer->stateTimer > 0) marineStatusPointer->stateTimer -= NormalFrameTime;
		if(marineStatusPointer->stateTimer <= 0)
		{
			/* it is time to fire, if we can see the target  */
   			if((MarineCanSeeTarget(sbPtr))
			   &&((marineStatusPointer->My_Weapon->MaxRange==-1)
			   ||(range<marineStatusPointer->My_Weapon->MaxRange))) {

				/* we are going to fire then */

				return(SRC_Request_Fire);
			}
			else
			{
			   	/* renew approach state */
			   	marineStatusPointer->stateTimer = MARINE_NEAR_TIMEBETWEENFIRING;

			}
		}
	}

	/* Kick them out of the stupid state? */

	/* See which way we want to go. */
	if ((marineStatusPointer->destinationmodule==sbPtr->containingModule->m_aimodule)
		||(marineStatusPointer->destinationmodule==NULL)) {

		AIMODULE *targetModule;
		MODULE *tcm;
		FARENTRYPOINT *thisEp = (FARENTRYPOINT *)0;

		if (marineStatusPointer->Target==NULL) {
			/* Must be approaching a suspect point. */
			GLOBALASSERT(marineStatusPointer->suspicious);
			tcm=ModuleFromPosition(&marineStatusPointer->suspect_point,sbPtr->containingModule);
		} else {
			if (marineStatusPointer->Target->containingModule) {
				tcm=marineStatusPointer->Target->containingModule;
			} else {
				tcm=ModuleFromPosition(&marineStatusPointer->Target->DynPtr->Position,sbPtr->containingModule);
			}
		}

		if (tcm) {
			targetModule=GetNextModuleForLink(sbPtr->containingModule->m_aimodule,tcm->m_aimodule,7,0);
		} else {
			targetModule=NULL;
		}

		if (targetModule==sbPtr->containingModule->m_aimodule) {
			/* Try going for it, we still can't see them. */
			if (marineStatusPointer->Target) {
				NPCGetMovementTarget(sbPtr, marineStatusPointer->Target, &targetPosition, &targetIsAirduct, 0);
			} else {
				int range2;
				VECTORCH relTargetPosition;
				/* Just use the target point? */
				targetPosition=marineStatusPointer->suspect_point;

				#if 0
				range2=VectorDistance(&targetPosition,(&sbPtr->DynPtr->Position));
				#else

				relTargetPosition=targetPosition;

				relTargetPosition.vx-=sbPtr->DynPtr->Position.vx;
				relTargetPosition.vy-=sbPtr->DynPtr->Position.vy;
				relTargetPosition.vz-=sbPtr->DynPtr->Position.vz;

				/* Let's try doing this. */
				relTargetPosition.vy>>=2;

				range2=Approximate3dMagnitude(&relTargetPosition);
				#endif

				if (range2<SUSPECT_SENSITIVITY) {
					/* That's probably close enough. */
					marineStatusPointer->suspicious=MARINE_PARANOIA_TIME;
					/* Used to unset suspicion at that point. */
					if (marineStatusPointer->Mission==MM_Pathfinder) {
						/* Get back to business! */
						return(SRC_Request_Return);
					} else {
						return(SRC_Request_Wait);
					}
				}

			}
			NPCGetMovementDirection(sbPtr, &velocityDirection, &targetPosition,&marineStatusPointer->waypointManager);
		} else if (!targetModule) {
			/* Must be inaccessible.  Time out suspicion. */
			marineStatusPointer->suspicious-=NormalFrameTime;
			/* To fix the next trap... */
			if (marineStatusPointer->suspicious==0) {
				marineStatusPointer->suspicious=-1;
			}
			if (marineStatusPointer->suspicious<0) {
				marineStatusPointer->suspicious=0;
				/* Set to zero on natural timeout, too. */
				marineStatusPointer->previous_suspicion=0;
				marineStatusPointer->using_squad_suspicion=0;
				if ((marineStatusPointer->behaviourState==MBS_Waiting)
					||(marineStatusPointer->behaviourState==MBS_Sentry)) {
					/* We might concievably want to do this for all states. */
					marineStatusPointer->gotapoint=0;
				}
			}

			if (ShowSquadState) {
				if (marineStatusPointer->Target) {
					if (marineStatusPointer->Target->containingModule) {
						PrintDebuggingText("I can see you, but I can't get there!\n");
					} else {
						PrintDebuggingText("Hey, you've got no Containing Module!\n");
					}
				} else {
					PrintDebuggingText("Can't get to the suspect point!\n");
					/* Yuck.  Stop it. */
					#if 0
					marineStatusPointer->suspicious=MARINE_PARANOIA_TIME;
					/* Used to unset suspicion at that point. */
					#else
					marineStatusPointer->suspicious=1;
					/* Just this once, let's unset it... We can't do anything about it. */
					#endif
					return(SRC_Request_Wait);
				}
			}
			return(SRC_No_Change);
		} else {

			thisEp=GetAIModuleEP(targetModule,sbPtr->containingModule->m_aimodule);
			if (!thisEp) {
				LOGDXFMT(("This assert is a busted adjacency!\nNo EP between %s and %s.",
					(*(targetModule->m_module_ptrs))->name,
					sbPtr->containingModule->name));
				//LOGDXFMT(("This assert is a busted adjacency!"));
				GLOBALASSERT(thisEp);
			}
			/* If that fired, there's a farped adjacency. */
			GLOBALASSERT(thisEp->alien_only==0);
			/* If that fired, GetNextModuleForLink went wrong. */

			marineStatusPointer->wanderData.worldPosition=thisEp->position;
			marineStatusPointer->wanderData.worldPosition.vx+=targetModule->m_world.vx;
			marineStatusPointer->wanderData.worldPosition.vy+=targetModule->m_world.vy;
			marineStatusPointer->wanderData.worldPosition.vz+=targetModule->m_world.vz;

			NPCGetMovementDirection(sbPtr, &velocityDirection, &(marineStatusPointer->wanderData.worldPosition),&marineStatusPointer->waypointManager);

		}

	} else if (marineStatusPointer->destinationmodule!=NULL) {
		/* Go towards next module. */
		NPCGetMovementDirection(sbPtr, &velocityDirection, &(marineStatusPointer->wanderData.worldPosition),&marineStatusPointer->waypointManager);
	} else {
		/*  we are still in approach state: target the target, and move */
		if (marineStatusPointer->Target) {
			NPCGetMovementTarget(sbPtr, marineStatusPointer->Target, &targetPosition, &targetIsAirduct, 0);
		} else {
			/* How did we get here, anyway? */
			targetPosition=marineStatusPointer->suspect_point;
		}
		NPCGetMovementDirection(sbPtr, &velocityDirection, &targetPosition,&marineStatusPointer->waypointManager);
	}

	/* Should have a velocity set now. */

	NPCSetVelocity(sbPtr, &velocityDirection, marineStatusPointer->nearSpeed);

	/* test here for impeding collisions, and not being able to reach target... */
	#if ALL_NEW_AVOIDANCE
	{
		if (New_NPC_IsObstructed(sbPtr,&marineStatusPointer->avoidanceManager)) {
			/* Go to all new avoidance. */
			return(SRC_Request_Avoidance);
		}
	}
	#else
	{
		STRATEGYBLOCK *destructableObject = NULL;

		NPC_IsObstructed(sbPtr,&(marineStatusPointer->moveData),&marineStatusPointer->obstruction,&destructableObject);
		if(marineStatusPointer->obstruction.environment)
		{
			/* go to avoidance */
			return(SRC_Request_Avoidance);
		}
		if(marineStatusPointer->obstruction.destructableObject)
		{
			LOCALASSERT(destructableObject);
			CauseDamageToObject(destructableObject,&TemplateAmmo[AMMO_NPC_OBSTACLE_CLEAR].MaxDamage[AvP.Difficulty], ONE_FIXED,NULL);
		}
	}

	if(NPC_CannotReachTarget(&(marineStatusPointer->moveData), &targetPosition, &velocityDirection))
	{

		marineStatusPointer->obstruction.environment=1;
		marineStatusPointer->obstruction.destructableObject=0;
		marineStatusPointer->obstruction.otherCharacter=0;
		marineStatusPointer->obstruction.anySingleObstruction=0;

		return(SRC_Request_Avoidance);
	}
	#endif

	return(SRC_No_Change);
}


/* this function is specifically for marines, and creates a gun flash
pointing in the direction of the target point */
static void MaintainMarineGunFlash(STRATEGYBLOCK *sbPtr)
{
	VECTORCH firingDirn,firingPoint;
	MARINE_STATUS_BLOCK *marineStatusPointer;
	int firingOffsetUp;
	int firingOffsetInfront;
	int firingOffsetAcross;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	GLOBALASSERT(marineStatusPointer->My_Gunflash_Section);

	/* get the firing point offsets:*/
	if(marineStatusPointer->IAmCrouched)
	{
		firingOffsetUp = MARINE_FIRINGPOINT_UP;
		firingOffsetInfront = MARINE_FIRINGPOINT_INFRONT;
		firingOffsetAcross = MARINE_FIRINGPOINT_ACROSS;
	}
	else
	{
		firingOffsetUp = MARINE_FIRINGPOINT_UP_CROUCHED;
		firingOffsetInfront = MARINE_FIRINGPOINT_INFRONT_CROUCHED;
		firingOffsetAcross = MARINE_FIRINGPOINT_ACROSS_CROUCHED;
	}

	/* find the firing direction */
	firingDirn.vx = marineStatusPointer->weaponTarget.vx - sbPtr->DynPtr->Position.vx;
	firingDirn.vy = marineStatusPointer->weaponTarget.vy - sbPtr->DynPtr->Position.vy;
	firingDirn.vz = marineStatusPointer->weaponTarget.vz - sbPtr->DynPtr->Position.vz;
	Normalise(&firingDirn);
	{
		VECTORCH yNormal = {0,-65536,0};
		VECTORCH tempDirn;
		VECTORCH acrossDirn;

		/* now find firing point (conceptually, the end of the weapon muzzle)... */
		firingPoint = sbPtr->DynPtr->Position;
		firingPoint.vx += MUL_FIXED(firingDirn.vx,firingOffsetInfront);
		firingPoint.vz += MUL_FIXED(firingDirn.vz,firingOffsetInfront);

		tempDirn = firingDirn;
		tempDirn.vy = 0;
		Normalise(&tempDirn);
		CrossProduct(&tempDirn,&yNormal,&acrossDirn);
		Normalise(&acrossDirn);
		firingPoint.vx += MUL_FIXED(tempDirn.vx,firingOffsetAcross);
		firingPoint.vz += MUL_FIXED(tempDirn.vz,firingOffsetAcross);
		firingPoint.vy += MUL_FIXED(yNormal.vy,firingOffsetUp);
	}
	LOCALASSERT(marineStatusPointer->myGunFlash!=NULL);

	MaintainNPCGunFlashEffect(marineStatusPointer->myGunFlash,&marineStatusPointer->My_Gunflash_Section->World_Offset,
		 &marineStatusPointer->My_Gunflash_Section->SecMat);
}

/* NB this shouldn't be called if :
1. we are close to the target
2. we are crouched */
static void LobAGrenade(STRATEGYBLOCK *sbPtr)
{
	MARINE_STATUS_BLOCK *marineStatusPointer;
	//VECTORCH firingPoint;
	//VECTORCH firingDirn;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	/* first, find the firing direction */
	//firingDirn.vx = marineStatusPointer->weaponTarget.vx - sbPtr->DynPtr->Position.vx;
	//firingDirn.vy = marineStatusPointer->weaponTarget.vy - sbPtr->DynPtr->Position.vz;
	//firingDirn.vz = marineStatusPointer->weaponTarget.vz - sbPtr->DynPtr->Position.vz;
	//Normalise(&firingDirn);

	if((sbPtr->DynPtr->Position.vy - marineStatusPointer->weaponTarget.vy) > 2500)
	{
		/* too high */
		return;
	}

	#if 0
	{
		VECTORCH yNormal = {0,-65536,0};
		VECTORCH tempDirn;
		VECTORCH acrossDirn;

		/* now find firing point (conceptually, the end of the weapon muzzle + a bit)... */
		firingPoint = sbPtr->DynPtr->Position;
		firingPoint.vx += MUL_FIXED(firingDirn.vx,(MARINE_FIRINGPOINT_INFRONT+400));
		firingPoint.vz += MUL_FIXED(firingDirn.vz,(MARINE_FIRINGPOINT_INFRONT+400));

		tempDirn = firingDirn;
		tempDirn.vy = 0;
		Normalise(&tempDirn);
		CrossProduct(&tempDirn,&yNormal,&acrossDirn);
		Normalise(&acrossDirn);
		firingPoint.vx += MUL_FIXED(tempDirn.vx,MARINE_FIRINGPOINT_ACROSS);
		firingPoint.vz += MUL_FIXED(tempDirn.vz,MARINE_FIRINGPOINT_ACROSS);
		firingPoint.vy += MUL_FIXED(yNormal.vy,MARINE_FIRINGPOINT_UP);
	}
	#endif

	/* this bit nicked from player grenade creation	fn. in bh_weap.c :
	actually, it is now a pulse rifle grenade */
	{
		DISPLAYBLOCK *dispPtr;
		DYNAMICSBLOCK *dynPtr;

		dispPtr = MakeObject(I_BehaviourPulseGrenade,&marineStatusPointer->My_Gunflash_Section->World_Offset);
		if(!dispPtr) return;
		LOCALASSERT(dispPtr->ObStrategyBlock);
		AddLightingEffectToObject(dispPtr,LFX_ROCKETJET);
		dynPtr = AllocateDynamicsBlock(DYNAMICS_TEMPLATE_ROCKET);
		if(!dynPtr)
		{
			RemoveBehaviourStrategy(dispPtr->ObStrategyBlock);
			return;
		}
		dispPtr->ObStrategyBlock->DynPtr = dynPtr;
		dispPtr->ObStrategyBlock->SBdataptr=AllocateMem(sizeof(PREDPISTOL_BEHAV_BLOCK));
		if(!dispPtr->ObStrategyBlock->SBdataptr)
		{
			RemoveBehaviourStrategy(dispPtr->ObStrategyBlock);
			return;
		}
		((PREDPISTOL_BEHAV_BLOCK *)dispPtr->ObStrategyBlock->SBdataptr)->counter = 5*ONE_FIXED;
		((PREDPISTOL_BEHAV_BLOCK *)dispPtr->ObStrategyBlock->SBdataptr)->player = 0;

		GLOBALASSERT(marineStatusPointer->My_Gunflash_Section);

	    #define PULSEGRENADE_SPEED 100000 // Was 30000
		dynPtr->Position = marineStatusPointer->My_Gunflash_Section->World_Offset;
		dynPtr->OrientMat = marineStatusPointer->My_Gunflash_Section->SecMat;
		dynPtr->PrevOrientMat = dynPtr->OrientMat; /* stops mis-alignment if dynamics problem */

	    dynPtr->LinVelocity.vx = dynPtr->OrientMat.mat31;
	    dynPtr->LinVelocity.vy = dynPtr->OrientMat.mat32;
	    dynPtr->LinVelocity.vz = dynPtr->OrientMat.mat33;

	    dynPtr->LinVelocity.vx = MUL_FIXED(dynPtr->LinVelocity.vx, PULSEGRENADE_SPEED);
	    dynPtr->LinVelocity.vy = MUL_FIXED(dynPtr->LinVelocity.vy, PULSEGRENADE_SPEED);
	    dynPtr->LinVelocity.vz = MUL_FIXED(dynPtr->LinVelocity.vz, PULSEGRENADE_SPEED);

	    //dynPtr->LinImpulse.vx = MUL_FIXED(firingDirn.vx,PULSEGRENADE_SPEED);
	    //dynPtr->LinImpulse.vy = MUL_FIXED(firingDirn.vy,PULSEGRENADE_SPEED);
	    //dynPtr->LinImpulse.vz = MUL_FIXED(firingDirn.vz,PULSEGRENADE_SPEED);
	}
}

/*NB avoidance state behaviour function probabaly doesn't need to check
for crouching, or for target becoming cloaked.  Only when we exit the state
do we need to check these behaviour parameters to pick a new state and sequence*/
static STATE_RETURN_CONDITION Execute_MNS_Avoidance(STRATEGYBLOCK *sbPtr)
{
	MARINE_STATUS_BLOCK *marineStatusPointer;
	int terminateState = 0;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	#if 1
	HandleMovingAnimations(sbPtr);
	#endif

	#if ALL_NEW_AVOIDANCE
	/* New avoidance kernel. */

	NPCSetVelocity(sbPtr, &(marineStatusPointer->avoidanceManager.avoidanceDirection), (marineStatusPointer->nearSpeed));
	/* Velocity CANNOT be zero, unless deliberately so! */
	{
		AVOIDANCE_RETURN_CONDITION rc;

		rc=AllNewAvoidanceKernel(sbPtr,&marineStatusPointer->avoidanceManager);

		if (rc!=AvRC_Avoidance) {
			terminateState=1;
		}
		/* Should put in a test for AvRC_Failure here. */
	}

	#if 0
	{
		VECTORCH point;
		/* Wacky test. */
		GetTargetingPointOfObject_Far(sbPtr,&point);
		MakeParticle(&point,&sbPtr->DynPtr->LinVelocity,PARTICLE_NONCOLLIDINGFLAME);

		MakeParticle(&point,&(marineStatusPointer->avoidanceManager.avoidanceDirection),PARTICLE_PREDATOR_BLOOD);
		MakeParticle(&point,&(marineStatusPointer->avoidanceManager.aggregateNormal),PARTICLE_ALIEN_BLOOD);

	}
	#endif

	#else
	/* set velocity */
	LOCALASSERT((marineStatusPointer->moveData.avoidanceDirn.vx!=0)||
				(marineStatusPointer->moveData.avoidanceDirn.vy!=0)||
				(marineStatusPointer->moveData.avoidanceDirn.vz!=0));
	NPCSetVelocity(sbPtr, &(marineStatusPointer->moveData.avoidanceDirn), (marineStatusPointer->nearSpeed));

	/* decrement state timer */
	marineStatusPointer->stateTimer -= NormalFrameTime;
	if(marineStatusPointer->stateTimer <= 0) terminateState = 1;

	{
		STRATEGYBLOCK *destructableObject = NULL;
		NPC_OBSTRUCTIONREPORT obstruction;
		NPC_IsObstructed(sbPtr,&(marineStatusPointer->moveData),&obstruction,&destructableObject);
		if(obstruction.anySingleObstruction)
		{
			terminateState = 1;
		}
	}
	#endif

	if(terminateState)
	{
		/* switch to approach */
		if(MarineIsAwareOfTarget(sbPtr))
		{
			/* go to approach */

			return(SRC_Request_Approach);
			/* Was fire! */
		}
		else
		{
			/* go to an appropriate state */
			switch (marineStatusPointer->lastState) {
				case MBS_Retreating:
					return(SRC_Request_Retreat);
					break;
				case MBS_Returning:
					return(SRC_Request_Return);
					break;
				case MBS_Responding:
					return(SRC_Request_Respond);
					break;
				case MBS_Approaching:
					/* Go directly to approach.  Do not pass GO.  Do not collect 200 zorkmids. */
					return(SRC_Request_Approach);
					break;
				case MBS_Sentry:
					/* Go back to sentry. */
					return(SRC_Request_Wait);
					break;
				default:
					return(SRC_Request_Wander);
					break;
			}
			/* Still here? */
			return(SRC_Request_Wander);
		}
	}
	return(SRC_No_Change);
}

// Execute_MNS_Wander: Runs a drawn marine that is wandering: he plays his moving animation; asks to approach if he is aware of a target or suspicious; asks to respond to an alert in another module he can get to (not a marine who guards his own module); and, when his time runs out, asks to wait now and then (1 time in 8). Otherwise he walks (nearSpeed) to a place to wander to, one in another module (NPC_FindAIWanderTarget) or, in a module with no way to leave, one in the module itself (NPC_GetBimbleTarget). A blocked way asks for avoidance, and an obstacle that can be destroyed is damaged.
static STATE_RETURN_CONDITION Execute_MNS_Wander(STRATEGYBLOCK *sbPtr)
{
	MARINE_STATUS_BLOCK *marineStatusPointer;
	DYNAMICSBLOCK *dynPtr;
	VECTORCH velocityDirection = {0,0,0};

	LOCALASSERT(sbPtr);
	marineStatusPointer=(MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	dynPtr = sbPtr->DynPtr;
	LOCALASSERT(marineStatusPointer);
	LOCALASSERT(dynPtr);

	HandleMovingAnimations(sbPtr);

	/* should we change to approach state? */
	if ((MarineIsAwareOfTarget(sbPtr))||(marineStatusPointer->suspicious))
	{
		/* doesn't require a sequence change */
		return(SRC_Request_Approach);
	}

	/* Is there a new alert? */
	if ((NpcSquad.alertZone)&&(marineStatusPointer->Mission!=MM_LocalGuard)
		&&(marineStatusPointer->Mission!=MM_NonCom)) {
		/* Are we already there? */
		if (sbPtr->containingModule->m_aimodule!=NpcSquad.alertZone) {
			if (NpcSquad.responseLevel>0) {
				/* Picked up a target.  Can we move to respond? */
				AIMODULE *targetModule=0;
				targetModule = FarNPC_GetTargetAIModuleForMarineRespond(sbPtr);
				if (targetModule) {
					return(SRC_Request_Respond);
				}
			}
		}
	}

	/* Are we bored of wandering yet? */

	marineStatusPointer->stateTimer-=NormalFrameTime;

	if (marineStatusPointer->stateTimer<=0) {
		/* Time to make a decision. */
		marineStatusPointer->stateTimer = MARINE_NEARWAITTIME;
		if ((FastRandom()&65535)<8192)
		{
			/* This is too tiring... let's just wait around a while. */
			return(SRC_Request_Wait);
		}
	}

	/* Are we using bimble rules? */

	if (marineStatusPointer->wanderData.currentModule==NPC_BIMBLINGINMODULE) {

		int range;

		/* Range to target... */

		range=VectorDistance((&marineStatusPointer->wanderData.worldPosition),(&sbPtr->DynPtr->Position));

		if (range<2000) {

			/* Reset system, try again. */
			marineStatusPointer->wanderData.currentModule=NPC_NOWANDERMODULE;
			marineStatusPointer->moveData.lastModule=NULL;

		}

	} else {

		/* wander target aquisition: if no target, or moved module */
		LOCALASSERT(sbPtr->containingModule);
		if(marineStatusPointer->wanderData.currentModule==NPC_NOWANDERMODULE)
		{
			NPC_InitMovementData(&(marineStatusPointer->moveData));
			marineStatusPointer->moveData.lastModule=marineStatusPointer->lastmodule;
			NPC_FindAIWanderTarget(sbPtr,&(marineStatusPointer->wanderData),&(marineStatusPointer->moveData),0);

		}
		else if(marineStatusPointer->wanderData.currentModule!=sbPtr->containingModule->m_aimodule->m_index)
		{
			NPC_FindAIWanderTarget(sbPtr,&(marineStatusPointer->wanderData),&(marineStatusPointer->moveData),0);

		}

		/* if we still haven't got one, bimble about in this one for a bit. */
		if(marineStatusPointer->wanderData.currentModule==NPC_NOWANDERMODULE)
		{
			NPC_GetBimbleTarget(sbPtr,&marineStatusPointer->wanderData.worldPosition);
			marineStatusPointer->wanderData.currentModule=NPC_BIMBLINGINMODULE;

		}

	}

	/* ok: should have a current target at this stage... */
	NPCGetMovementDirection(sbPtr, &velocityDirection, &(marineStatusPointer->wanderData.worldPosition),&marineStatusPointer->waypointManager);
	NPCSetVelocity(sbPtr, &velocityDirection, marineStatusPointer->nearSpeed);

	/* test here for impeding collisions, and not being able to reach target... */
	#if ALL_NEW_AVOIDANCE
	{
		if (New_NPC_IsObstructed(sbPtr,&marineStatusPointer->avoidanceManager)) {
			/* Go to all new avoidance. */
			return(SRC_Request_Avoidance);
		}
	}
	#else
	{
		STRATEGYBLOCK *destructableObject = NULL;
		NPC_IsObstructed(sbPtr,&(marineStatusPointer->moveData),&marineStatusPointer->obstruction,&destructableObject);
		if((marineStatusPointer->obstruction.environment)||(marineStatusPointer->obstruction.otherCharacter))
		{
			/* go to avoidance */
			return(SRC_Request_Avoidance);
		}
		if(marineStatusPointer->obstruction.destructableObject)
		{
			LOCALASSERT(destructableObject);
			CauseDamageToObject(destructableObject,&TemplateAmmo[AMMO_NPC_OBSTACLE_CLEAR].MaxDamage[AvP.Difficulty], ONE_FIXED,NULL);
		}
	}

	if(NPC_CannotReachTarget(&(marineStatusPointer->moveData), &(marineStatusPointer->wanderData.worldPosition), &velocityDirection))
	{
		/* go to avoidance */
		/* no sequence change required */

		marineStatusPointer->obstruction.environment=1;
		marineStatusPointer->obstruction.destructableObject=0;
		marineStatusPointer->obstruction.otherCharacter=0;
		marineStatusPointer->obstruction.anySingleObstruction=0;

		return(SRC_Request_Avoidance);
	}
	#endif

	return(SRC_No_Change);
}

// Execute_MNS_Return: Runs a drawn marine going back to his post or module: he plays his moving animation; asks to approach if he is aware of a target; asks to wait when he is in the module of his mission; otherwise he walks (nearSpeed) to the module on the way there; with no way, he asks to wander. A blocked way asks for avoidance, and an obstacle that can be destroyed is damaged.
static STATE_RETURN_CONDITION Execute_MNS_Return(STRATEGYBLOCK *sbPtr)
{
	MARINE_STATUS_BLOCK *marineStatusPointer;
	DYNAMICSBLOCK *dynPtr;
	AIMODULE *targetModule;
	VECTORCH velocityDirection = {0,0,0};

	LOCALASSERT(sbPtr);
	marineStatusPointer=(MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	dynPtr = sbPtr->DynPtr;
	LOCALASSERT(marineStatusPointer);
	LOCALASSERT(dynPtr);

	HandleMovingAnimations(sbPtr);

	/* should we change to approach state? */
	if(MarineIsAwareOfTarget(sbPtr))
	{
		/* doesn't require a sequence change */
		return(SRC_Request_Approach);
	}

	#if 0
	/* Ignore alerts. */
	if ((NpcSquad.alertZone)&&(marineStatusPointer->Mission!=MM_LocalGuard)
		&&(marineStatusPointer->Mission!=MM_NonCom)) {
		/* Are we already there? */
		if (sbPtr->containingModule->m_aimodule!=NpcSquad.alertZone) {
			if (NpcSquad.responseLevel>0) {
				/* Picked up a target.  Can we move to respond? */
				AIMODULE *targetModule=0;
				targetModule = FarNPC_GetTargetAIModuleForMarineRespond(sbPtr);
				if (targetModule) {
					return(SRC_Request_Respond);
				}
			}
		}
	}
	#endif

	marineStatusPointer->stateTimer-=NormalFrameTime;

	/* Are we there yet? */
	if (sbPtr->containingModule->m_aimodule==marineStatusPointer->missionmodule) {
		return(SRC_Request_Wait);
	}

	/* Target module aquisition. */

	LOCALASSERT(sbPtr->containingModule);

	if(marineStatusPointer->wanderData.currentModule==NPC_NOWANDERMODULE)
	{
		NPC_InitMovementData(&(marineStatusPointer->moveData));
	}
	if ((marineStatusPointer->wanderData.currentModule==NPC_NOWANDERMODULE)
		||(marineStatusPointer->wanderData.currentModule!=sbPtr->containingModule->m_aimodule->m_index)) {

		targetModule = GetNextModuleForLink(sbPtr->containingModule->m_aimodule,marineStatusPointer->missionmodule,7,0);

		if (targetModule) {
			FARENTRYPOINT *thisEp = GetAIModuleEP(targetModule, sbPtr->containingModule->m_aimodule);
			if(thisEp) {
				/* aha. an ep!... */
				VECTORCH thisEpWorld = thisEp->position;

				thisEpWorld.vx += targetModule->m_world.vx;
				thisEpWorld.vy += targetModule->m_world.vy;
				thisEpWorld.vz += targetModule->m_world.vz;

				marineStatusPointer->wanderData.currentModule = sbPtr->containingModule->m_aimodule->m_index;
		 		marineStatusPointer->wanderData.worldPosition = thisEpWorld;

				GLOBALASSERT(thisEp->alien_only==0);
				/* If that fired, GetNextModuleForLink went wrong. */
			} else {
				/* Failure case. */
				marineStatusPointer->wanderData.currentModule=NPC_NOWANDERMODULE;
			}

		} else {
			/* Another failure case. */
			marineStatusPointer->wanderData.currentModule=NPC_NOWANDERMODULE;
		}
	}

	/* if we still haven't got one, bimble about in this one for a bit. */
	if(marineStatusPointer->wanderData.currentModule==NPC_NOWANDERMODULE)
	{
		NPC_InitMovementData(&(marineStatusPointer->moveData));
		marineStatusPointer->moveData.lastModule=marineStatusPointer->lastmodule;
		NPC_FindAIWanderTarget(sbPtr,&(marineStatusPointer->wanderData),&(marineStatusPointer->moveData),0);
	}

	if(marineStatusPointer->wanderData.currentModule==NPC_NOWANDERMODULE) {
		/* STILL broken!  Okay, just... wander, then. */
		return(SRC_Request_Wander);
	}

	/* ok: should have a current target at this stage... */
	NPCGetMovementDirection(sbPtr, &velocityDirection, &(marineStatusPointer->wanderData.worldPosition),&marineStatusPointer->waypointManager);
	NPCSetVelocity(sbPtr, &velocityDirection, marineStatusPointer->nearSpeed);

	/* test here for impeding collisions, and not being able to reach target... */
	#if ALL_NEW_AVOIDANCE
	{
		if (New_NPC_IsObstructed(sbPtr,&marineStatusPointer->avoidanceManager)) {
			/* Go to all new avoidance. */
			return(SRC_Request_Avoidance);
		}
	}
	#else
	{
		STRATEGYBLOCK *destructableObject = NULL;
		NPC_IsObstructed(sbPtr,&(marineStatusPointer->moveData),&marineStatusPointer->obstruction,&destructableObject);
		if((marineStatusPointer->obstruction.environment)||(marineStatusPointer->obstruction.otherCharacter))
		{
			/* go to avoidance */
			return(SRC_Request_Avoidance);
		}
		if(marineStatusPointer->obstruction.destructableObject)
		{
			LOCALASSERT(destructableObject);
			CauseDamageToObject(destructableObject,&TemplateAmmo[AMMO_NPC_OBSTACLE_CLEAR].MaxDamage[AvP.Difficulty], ONE_FIXED,NULL);
		}
	}

	if(NPC_CannotReachTarget(&(marineStatusPointer->moveData), &(marineStatusPointer->wanderData.worldPosition), &velocityDirection))
	{
		/* go to avoidance */
		/* no sequence change required */

		marineStatusPointer->obstruction.environment=1;
		marineStatusPointer->obstruction.destructableObject=0;
		marineStatusPointer->obstruction.otherCharacter=0;
		marineStatusPointer->obstruction.anySingleObstruction=0;

		return(SRC_Request_Avoidance);
	}
	#endif

	return(SRC_No_Change);
}

// Execute_MNS_Pathfinder: Runs a drawn pathfinder, who follows a path of modules from the level: he plays his moving animation; asks to approach if he is aware of a target, or to approach (or wait, if he loses his nerve) if he is suspicious of a place in a module that can be seen from his; wanders if he has no path or step, or the step is not in the level; asks to return if he is not in the module of his step; otherwise he walks (nearSpeed) to the module of the next step of the path, and the step number moves on. A blocked way asks for avoidance, and an obstacle that can be destroyed is damaged.
static STATE_RETURN_CONDITION Execute_MNS_Pathfinder(STRATEGYBLOCK *sbPtr)
{
	MARINE_STATUS_BLOCK *marineStatusPointer;
	DYNAMICSBLOCK *dynPtr;
	AIMODULE *targetModule;
	VECTORCH velocityDirection = {0,0,0};

	LOCALASSERT(sbPtr);
	marineStatusPointer=(MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	dynPtr = sbPtr->DynPtr;
	LOCALASSERT(marineStatusPointer);
	LOCALASSERT(dynPtr);

	#if 0
	/* check if we should be crouched or standing up */
	if(marineStatusPointer->IAmCrouched)
	{
		/* curently crouched */
		if(!(MarineShouldBeCrawling(sbPtr)))
		{
			/* should be running*/
			marineStatusPointer->IAmCrouched = 0;
			SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineRun,MRSS_Standard,ONE_FIXED,(ONE_FIXED>>3));
		}
	}
	else
	{
		/* currently standing */
		if(MarineShouldBeCrawling(sbPtr))
		{
			/* should be crawling */
			marineStatusPointer->IAmCrouched = 1;
			SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineCrawl,MCrSS_Standard,ONE_FIXED,(ONE_FIXED>>3));
		}
	}
	#else
	HandleMovingAnimations(sbPtr);
	#endif

	/* should we change to approach state? */
	if(MarineIsAwareOfTarget(sbPtr))
	{
		/* doesn't require a sequence change */
		return(SRC_Request_Approach);
	}

	if (marineStatusPointer->suspicious) {
		MODULE *targetModule;
		/* Are we allowed to check it out? */
		targetModule=ModuleFromPosition(&marineStatusPointer->suspect_point,sbPtr->containingModule);
		if (targetModule) {
			if (IsModuleVisibleFromModule(targetModule,sbPtr->containingModule)) {
				/* I suppose we'd better go, then. */
				if (MarineRetreatsInTheFaceOfDanger(sbPtr)) {
					return(SRC_Request_Wait);
				} else {
					return(SRC_Request_Approach);
				}
			}
		}
	}

	/* Ignore alerts. */

	marineStatusPointer->stateTimer-=NormalFrameTime;

	if(marineStatusPointer->wanderData.currentModule==NPC_NOWANDERMODULE)
	{
		NPC_InitMovementData(&(marineStatusPointer->moveData));
	}
	if ((marineStatusPointer->wanderData.currentModule==NPC_NOWANDERMODULE)
		||(marineStatusPointer->wanderData.currentModule!=sbPtr->containingModule->m_aimodule->m_index)) {

		FARENTRYPOINT *thisEp;
		int nextModuleIndex;
		/* Okay, so where are we exactly? */

		if ((marineStatusPointer->stepnumber<0)||(marineStatusPointer->path<0)) {
			/* Get OUT! */
			return(SRC_Request_Wander);
		}

		targetModule = TranslatePathIndex(marineStatusPointer->stepnumber,marineStatusPointer->path);

		if (targetModule==NULL) {
			/* Oh, to heck with this.  Try to wander. */
			return(SRC_Request_Wander);
		}

		/* Right, so there is a somewhere to get to. */

		if (targetModule!=sbPtr->containingModule->m_aimodule) {
			/* But we're nowhere near it.  Geeze... */
			marineStatusPointer->missionmodule=targetModule;
			return(SRC_Request_Return);
		}

		/* Okay, so now we need to know where to go now. */

		nextModuleIndex=GetNextModuleInPath(marineStatusPointer->stepnumber,marineStatusPointer->path);
		GLOBALASSERT(nextModuleIndex>=0);
		/* If that fires, it's Richard's fault. */
		targetModule=TranslatePathIndex(nextModuleIndex,marineStatusPointer->path);
		GLOBALASSERT(targetModule);
		/* Ditto. */
		marineStatusPointer->stepnumber=nextModuleIndex;

		thisEp = GetAIModuleEP(targetModule, sbPtr->containingModule->m_aimodule);
		if(thisEp) {
			/* aha. an ep!... */
			VECTORCH thisEpWorld = thisEp->position;

			thisEpWorld.vx += targetModule->m_world.vx;
			thisEpWorld.vy += targetModule->m_world.vy;
			thisEpWorld.vz += targetModule->m_world.vz;

			marineStatusPointer->wanderData.currentModule = sbPtr->containingModule->m_aimodule->m_index;
			marineStatusPointer->wanderData.worldPosition = thisEpWorld;
			GLOBALASSERT(thisEp->alien_only==0);
			/* If that fired, the path goes through an alien-only link. */

		} else {
			/* Failure case. */
			marineStatusPointer->wanderData.currentModule=NPC_NOWANDERMODULE;
		}

	}

	/* if we still haven't got one, wander for a bit. */
	if(marineStatusPointer->wanderData.currentModule==NPC_NOWANDERMODULE)
	{
		NPC_InitMovementData(&(marineStatusPointer->moveData));
		marineStatusPointer->moveData.lastModule=marineStatusPointer->lastmodule;
		NPC_FindAIWanderTarget(sbPtr,&(marineStatusPointer->wanderData),&(marineStatusPointer->moveData),0);
	}

	if(marineStatusPointer->wanderData.currentModule==NPC_NOWANDERMODULE) {
		/* STILL broken!  Okay, just... wander forever, then. */
		return(SRC_Request_Wander);
	}

	/* ok: should have a current target at this stage... */
	NPCGetMovementDirection(sbPtr, &velocityDirection, &(marineStatusPointer->wanderData.worldPosition),&marineStatusPointer->waypointManager);
	NPCSetVelocity(sbPtr, &velocityDirection, marineStatusPointer->nearSpeed);

	/* test here for impeding collisions, and not being able to reach target... */
	#if ALL_NEW_AVOIDANCE
	{
		if (New_NPC_IsObstructed(sbPtr,&marineStatusPointer->avoidanceManager)) {
			/* Go to all new avoidance. */
			return(SRC_Request_Avoidance);
		}
	}
	#else
	{
		STRATEGYBLOCK *destructableObject = NULL;
		NPC_IsObstructed(sbPtr,&(marineStatusPointer->moveData),&marineStatusPointer->obstruction,&destructableObject);
		if((marineStatusPointer->obstruction.environment)||(marineStatusPointer->obstruction.otherCharacter))
		{
			/* go to avoidance */
			return(SRC_Request_Avoidance);
		}
		if(marineStatusPointer->obstruction.destructableObject)
		{
			LOCALASSERT(destructableObject);
			CauseDamageToObject(destructableObject,&TemplateAmmo[AMMO_NPC_OBSTACLE_CLEAR].MaxDamage[AvP.Difficulty], ONE_FIXED,NULL);
		}
	}

	if(NPC_CannotReachTarget(&(marineStatusPointer->moveData), &(marineStatusPointer->wanderData.worldPosition), &velocityDirection))
	{
		/* go to avoidance */
		/* no sequence change required */

		marineStatusPointer->obstruction.environment=1;
		marineStatusPointer->obstruction.destructableObject=0;
		marineStatusPointer->obstruction.otherCharacter=0;
		marineStatusPointer->obstruction.anySingleObstruction=0;

		return(SRC_Request_Avoidance);
	}
	#endif

	return(SRC_No_Change);
}

// NPC_GetBimbleTarget: Picks a place for a marine to wander to in the module he is in, and writes it into output: a place chosen at random until it is inside the module's bounds and, where the module has waypoints, in a place they allow (if they say it is not, the nearest place they give is used).
void NPC_GetBimbleTarget(STRATEGYBLOCK *sbPtr,VECTORCH *output) {

	MODULE *my_module;
	VECTORCH alternate;
	int success;

	/* Get a random position in the same module. */

	my_module=sbPtr->containingModule;
	success=0;

	while (success==0) {

		do {
			output->vx=FastRandom()&65535;
			output->vx+=my_module->m_minx;
		} while (!( (output->vx>my_module->m_minx)&&(output->vx<my_module->m_maxx) ));

		do {
			output->vz=FastRandom()&65535;
			output->vz+=my_module->m_minz;
		} while (!( (output->vz>my_module->m_minz)&&(output->vz<my_module->m_maxz) ));

		output->vy=sbPtr->DynPtr->Position.vy;
		output->vy-=my_module->m_world.vy;

		if (!( (output->vy>my_module->m_miny)&&(output->vy<my_module->m_maxy) )) {
			do {
				output->vy=FastRandom()&65535;
				output->vy+=my_module->m_miny;
			} while (!( (output->vy>my_module->m_miny)&&(output->vy<my_module->m_maxy) ));
		}

		GLOBALASSERT(PointIsInModule(my_module,output));

		output->vx+=my_module->m_world.vx;
		output->vy+=my_module->m_world.vy;
		output->vz+=my_module->m_world.vz;

		/* Check for waypoints? */

		if (my_module->m_waypoints) {
			if (GetPositionValidity(my_module,output,&alternate)==NULL) {
				/* Failure! */
				success=0;
			} else {
				if ( (alternate.vx!=output->vx)
					|| (alternate.vy!=output->vy)
					|| (alternate.vz!=output->vz) ) {
					*output=alternate;
					/* Success! */
					success=1;
				} else {
					/* Success! */
					success=1;
				}
			}
		} else {
			/* Success! */
			success=1;
		}
	}
}

// HandleFidgetAnimations: Plays an idle animation for a standing marine: a crouched one plays his crouching animation; a standing one fidgets, going from his stance into a fidget animation, and, each time one has ended, picks another of his fidgets at random (or goes on standing) if his model has them.
static void HandleFidgetAnimations(STRATEGYBLOCK *sbPtr) {

	MARINE_STATUS_BLOCK *marineStatusPointer;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	/* A sub function for simplicity. */

	if(marineStatusPointer->IAmCrouched) {
		/* No crouch fidget yet. */
		if ((marineStatusPointer->HModelController.Sequence_Type!=HMSQT_MarineCrouch)
			||(marineStatusPointer->HModelController.Sub_Sequence!=MCrSS_Standard)) {
			SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineCrouch,MCrSS_Standard,ONE_FIXED,(ONE_FIXED>>3));
		}
	} else {
		/* Are we in some sort of fidget anim? */
		if ((marineStatusPointer->HModelController.Sequence_Type!=HMSQT_MarineStand)||(
			(marineStatusPointer->HModelController.Sub_Sequence!=MSSS_Stand_To_Fidget)
			&&(marineStatusPointer->HModelController.Sub_Sequence!=MSSS_Fidget_A)
			&&(marineStatusPointer->HModelController.Sub_Sequence!=MSSS_Fidget_B)
			&&(marineStatusPointer->HModelController.Sub_Sequence!=MSSS_Fidget_C)
			)) {

			if ((marineStatusPointer->HModelController.Sequence_Type==HMSQT_MarineRun)
				&&(marineStatusPointer->HModelController.Sub_Sequence==MRSS_Mooch_Bored)) {
				/* Mooch bored does not require Stand_To_Fidget - go directly to Fidget_A. */
				if (HModelSequence_Exists(&marineStatusPointer->HModelController,(int)HMSQT_MarineStand,(int)MSSS_Fidget_A)) {
					SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineStand,MSSS_Fidget_A,ONE_FIXED<<3,(ONE_FIXED>>3));
					marineStatusPointer->internalState=0;
				} else {
					/* No fidgets at all! */
					SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineStand,MSSS_Standard,ONE_FIXED,(ONE_FIXED>>3));
				}
			} else if (HModelSequence_Exists(&marineStatusPointer->HModelController,(int)HMSQT_MarineStand,(int)MSSS_Stand_To_Fidget)) {
				/* Not in any kind of fidget anim: run Stand_To_Fidget if poss. */
				SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineStand,MSSS_Stand_To_Fidget,((ONE_FIXED*3)/2),(ONE_FIXED>>3));
				marineStatusPointer->HModelController.LoopAfterTweening=0;
			} else if (HModelSequence_Exists(&marineStatusPointer->HModelController,(int)HMSQT_MarineStand,(int)MSSS_Fidget_A)) {
				SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineStand,MSSS_Fidget_A,ONE_FIXED<<3,(ONE_FIXED>>3));
			} else {
				/* No fidgets at all! */
				SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineStand,MSSS_Standard,ONE_FIXED,(ONE_FIXED>>3));
			}

		} else {
			if (HModelSequence_Exists(&marineStatusPointer->HModelController,(int)HMSQT_MarineStand,(int)MSSS_Stand_To_Fidget)) {
				/* We must have gone through StandToFidget, or at least be in it. */
				if (((marineStatusPointer->HModelController.Tweening==Controller_NoTweening)
					&&(marineStatusPointer->HModelController.sequence_timer==(ONE_FIXED-1))
					&&(marineStatusPointer->HModelController.Looped==0))
				||((marineStatusPointer->HModelController.keyframe_flags)&&(marineStatusPointer->internalState))) {
					/* End of old sequence. */
					/* Go back to normal. */
					if (HModelSequence_Exists(&marineStatusPointer->HModelController,(int)HMSQT_MarineStand,(int)MSSS_Fidget_A)) {
						SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineStand,MSSS_Fidget_A,ONE_FIXED<<3,(ONE_FIXED>>3));
						marineStatusPointer->internalState=0;
					}
				} else if (marineStatusPointer->HModelController.keyframe_flags) {
					if ((FastRandom()&65535)<21846) {
						if ((FastRandom()&65535)<32767) {
							if (HModelSequence_Exists(&marineStatusPointer->HModelController,(int)HMSQT_MarineStand,(int)MSSS_Fidget_B)) {
								SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineStand,MSSS_Fidget_B,-1,(ONE_FIXED>>3));
								marineStatusPointer->HModelController.LoopAfterTweening=0;
								marineStatusPointer->internalState=1;
							} else if (HModelSequence_Exists(&marineStatusPointer->HModelController,(int)HMSQT_MarineStand,(int)MSSS_Fidget_C)) {
								SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineStand,MSSS_Fidget_C,-1,(ONE_FIXED>>3));
								marineStatusPointer->HModelController.LoopAfterTweening=0;
								marineStatusPointer->internalState=2;
							}
						} else {
							if (HModelSequence_Exists(&marineStatusPointer->HModelController,(int)HMSQT_MarineStand,(int)MSSS_Fidget_C)) {
								SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineStand,MSSS_Fidget_C,-1,(ONE_FIXED>>3));
								marineStatusPointer->HModelController.LoopAfterTweening=0;
								marineStatusPointer->internalState=2;
							} else if (HModelSequence_Exists(&marineStatusPointer->HModelController,(int)HMSQT_MarineStand,(int)MSSS_Fidget_B)) {
								SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineStand,MSSS_Fidget_B,-1,(ONE_FIXED>>3));
								marineStatusPointer->HModelController.LoopAfterTweening=0;
								marineStatusPointer->internalState=1;
							}
						}
					}
					/* Else do nothing, I guess. */
				}
			} else {
				/* No stand to fidget. */
			}
		}
	}
}

// HandleWaitingAnimations: Plays the animation for a marine that is waiting: his jump animation if he is in the air and moving, and otherwise, after deciding whether he should be crouched (MarineShouldBeCrawling), his crouching animation, his alert stance if he is suspicious and his model has it, or his fidgets.
static void HandleWaitingAnimations(STRATEGYBLOCK *sbPtr) {

	MARINE_STATUS_BLOCK *marineStatusPointer;
	int tweeningtime;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	#if 0
	/* If you get here, you look stationary, so BE stationary! */
	sbPtr->DynPtr->LinVelocity.vx = 0;
	sbPtr->DynPtr->LinVelocity.vy = 0;
	sbPtr->DynPtr->LinVelocity.vz = 0;
	#endif

	{
		DELTA_CONTROLLER *delta;
		/* There should be NO head turn delta. */
		delta=Get_Delta_Sequence(&marineStatusPointer->HModelController,"sprintheaddelta");
		if (delta) {
			Remove_Delta_Sequence(&marineStatusPointer->HModelController,"sprintheaddelta");
		}
	}

	/* First test to see if we're in midair. */
	if (HModelSequence_Exists(&marineStatusPointer->HModelController,HMSQT_MarineStand,MSSS_Jump)) {
		if (!sbPtr->DynPtr->IsInContactWithFloor) {
			VECTORCH offset;

			offset.vx=sbPtr->DynPtr->Position.vx-sbPtr->DynPtr->PrevPosition.vx;
			offset.vy=sbPtr->DynPtr->Position.vy-sbPtr->DynPtr->PrevPosition.vy;
			offset.vz=sbPtr->DynPtr->Position.vz-sbPtr->DynPtr->PrevPosition.vz;

			if ((offset.vx!=0)||(offset.vy!=0)||(offset.vz!=0)) {
				if ((marineStatusPointer->HModelController.Sequence_Type!=HMSQT_MarineStand)
					||(marineStatusPointer->HModelController.Sub_Sequence!=MSSS_Jump)) {
					SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineStand,MSSS_Jump,-1,(ONE_FIXED>>4));
				}
			}
		}
	}

	/* Get a random tweening time... */

	tweeningtime=((FastRandom()&65535)+32767)>>3;

	/* Figure out what we should be playing, and do it. */

	if (MarineShouldBeCrawling(sbPtr)) {
		marineStatusPointer->IAmCrouched=1;
	} else {
		marineStatusPointer->IAmCrouched=0;
	}

	if(marineStatusPointer->IAmCrouched) {
		if ((marineStatusPointer->HModelController.Sequence_Type!=HMSQT_MarineCrouch)
			||(marineStatusPointer->HModelController.Sub_Sequence!=MCSS_Standard)) {
			SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineCrouch,MCSS_Standard,ONE_FIXED,tweeningtime);
		}
	} else {
		if (marineStatusPointer->suspicious) {
			/* Go directly to wait alert, if you can. */
			if (HModelSequence_Exists(&marineStatusPointer->HModelController,HMSQT_MarineStand,MSSS_Wait_Alert)) {
				if ((marineStatusPointer->HModelController.Sequence_Type!=HMSQT_MarineStand)
					||(marineStatusPointer->HModelController.Sub_Sequence!=MSSS_Wait_Alert)) {
					SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineStand,MSSS_Wait_Alert,(MUL_FIXED((ONE_FIXED<<2),((FastRandom()&32767)+65536))),tweeningtime);
				}
			} else {
				HandleFidgetAnimations(sbPtr);
			}
		} else {
			HandleFidgetAnimations(sbPtr);
		}
	}
}

// HandleMovingAnimations: Plays the animation for a marine that is moving, and sets how fast he moves. A marine in the air plays his jump animation. The style of movement is chosen from his state, his target and suspicion (MMS_Bored, MMS_Alert, MMS_Sprint, MMS_Combat), and is combat for the marine who hurries (Marine_Hurry) and stationary when he is hardly moving. The animation for the style is played (a crawl if he is crouched), and nearSpeed and acceleration are taken from the table of movement data for it (MDI_Marine_* for a marine, MDI_Civilian_* for a civilian), scaled by his own speed and acceleration constants; the speed of the animation is matched to the speed he is really moving at. A civilian sprinting away looks over his shoulder now and then.
static void HandleMovingAnimations(STRATEGYBLOCK *sbPtr) 
{
	MARINE_STATUS_BLOCK *marineStatusPointer;
	MARINE_MOVEMENT_STYLE style;
	MARINE_BHSTATE baseState;
	const MOVEMENT_DATA *movementData;
	VECTORCH offset;
	int can_mooch_bored;
	int can_mooch_alert;
	int can_sprint;
	int speed,animfactor;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	//style=-1;
	style = MMS_Stationary;

	/* First test to see if we're in midair. */
	if (HModelSequence_Exists(&marineStatusPointer->HModelController,HMSQT_MarineStand,MSSS_Jump)) 
	{
		if (!sbPtr->DynPtr->IsInContactWithFloor) 
		{
			VECTORCH offset;

			offset.vx=sbPtr->DynPtr->Position.vx-sbPtr->DynPtr->PrevPosition.vx;
			offset.vy=sbPtr->DynPtr->Position.vy-sbPtr->DynPtr->PrevPosition.vy;
			offset.vz=sbPtr->DynPtr->Position.vz-sbPtr->DynPtr->PrevPosition.vz;

			if ((offset.vx!=0)||(offset.vy!=0)||(offset.vz!=0)) 
			{
				if ((marineStatusPointer->HModelController.Sequence_Type!=HMSQT_MarineStand)
					||(marineStatusPointer->HModelController.Sub_Sequence!=MSSS_Jump)) 
				{
					SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineStand,MSSS_Jump,-1,(ONE_FIXED>>4));
				}
			}
		}
	}

	can_mooch_bored=HModelSequence_Exists(&marineStatusPointer->HModelController,HMSQT_MarineRun,MRSS_Mooch_Bored);
	can_mooch_alert=HModelSequence_Exists(&marineStatusPointer->HModelController,HMSQT_MarineRun,MRSS_Mooch_Alert);
	can_sprint=HModelSequence_Exists(&marineStatusPointer->HModelController,HMSQT_MarineRun,MRSS_Sprint);

	/* Figure out what we should be playing... */

	if (marineStatusPointer->behaviourState==MBS_Avoidance) 
	{
		baseState=marineStatusPointer->lastState;
	} else 
	{
		baseState=marineStatusPointer->behaviourState;
	}

	switch (baseState) 
	{
		case MBS_Waiting:
			/* Why am I here? */
			style=MMS_Alert;
			break;
		case MBS_Wandering:
			style=MMS_Bored;
			break;
		case MBS_Retreating:
			style=MMS_Sprint;
			break;
		case MBS_Sentry:
		case MBS_Returning:
		case MBS_Pathfinding:
			if (marineStatusPointer->Target==NULL) 
			{
				if (marineStatusPointer->suspicious) 
				{
					style=MMS_Alert;
				} else {
					style=MMS_Bored;
				}
			} else {
				style=MMS_Combat;
			}
		case MBS_Approaching:
		case MBS_Responding:
			if (marineStatusPointer->Target==NULL) {
				style=MMS_Alert;
			} else {
				style=MMS_Combat;
			}
			break;
		case MBS_Firing:
			/* Shouldn't really be here. */
			style=MMS_Combat;
			break;
		case MBS_Avoidance:
		case MBS_Dying:
			/* Definitely shouldn't be here! */
			GLOBALASSERT(0);
			break;
		default:
			/* Shouldn't really be here. */
			style=MMS_Combat;
			break;
	}

	if (sbPtr==marineWhoHurries) {
		style=MMS_Combat;
	}

	/* Finally... */
	offset.vx=sbPtr->DynPtr->Position.vx-sbPtr->DynPtr->PrevPosition.vx;
	offset.vy=sbPtr->DynPtr->Position.vy-sbPtr->DynPtr->PrevPosition.vy;
	offset.vz=sbPtr->DynPtr->Position.vz-sbPtr->DynPtr->PrevPosition.vz;
	{
		/* ...compute speed factor... */
		speed=Magnitude(&offset);
		if (speed<(MUL_FIXED(NormalFrameTime,50))) {
			/* Not moving much, are we? */
			style=MMS_Stationary;
		}
		speed=DIV_FIXED(speed,NormalFrameTime);
	}

	/* Fix crouching. */
	if(marineStatusPointer->IAmCrouched)
	{
		/* currently crouched */
		if(!(MarineShouldBeCrawling(sbPtr))) {
			marineStatusPointer->IAmCrouched=0;
		}
	} else {
		/* currently standing */
		if(MarineShouldBeCrawling(sbPtr)) {
			marineStatusPointer->IAmCrouched=1;
		}
	}

	/* Now, pre-emptive reject of unavailable cases. */
	if (style==MMS_Bored) {
		if (!can_mooch_bored) {
			style=MMS_Combat;
		}
	}

	if (style==MMS_Alert) {
		if (!can_mooch_alert) {
			style=MMS_Combat;
		}
	}

	if (style==MMS_Sprint) {
		if (!can_sprint) {
			style=MMS_Combat;
		}
	}

	if (speed==0) {
		style=MMS_Stationary;
		animfactor=ONE_FIXED;
	} else {
		animfactor=DIV_FIXED(625,speed); // Was 512!  Difference to correct for rounding down...
	}
	GLOBALASSERT(animfactor>0);

	/* ...and do it. */
	switch (style) {

		case -1:
			/* Whoops! */
			GLOBALASSERT(0);
			break;
		case MMS_Stationary:
			{
				/* Ouch. */
				HandleWaitingAnimations(sbPtr);
			}
			break;
		case MMS_Bored:
			{
				if(marineStatusPointer->IAmCrouched) {
					if ((marineStatusPointer->HModelController.Sequence_Type!=HMSQT_MarineCrawl)
						||(marineStatusPointer->HModelController.Sub_Sequence!=MCSS_Standard)) {
						SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineCrawl,MCSS_Standard,ONE_FIXED,(ONE_FIXED>>4));
					}

					if (marineStatusPointer->My_Weapon->ARealMarine) {
						movementData=GetThisMovementData(MDI_Marine_Combat);
					} else {
						movementData=GetThisMovementData(MDI_Civilian_Combat);
					}
					GLOBALASSERT(movementData);
					marineStatusPointer->nearSpeed = MUL_FIXED(movementData->maxSpeed,marineStatusPointer->speedConstant);
					marineStatusPointer->acceleration = MUL_FIXED(movementData->acceleration,marineStatusPointer->accelerationConstant);

				} else {
					/* If we're here, we must be able to mooch bored. */
					if ((marineStatusPointer->HModelController.Sequence_Type!=HMSQT_MarineRun)
						||(marineStatusPointer->HModelController.Sub_Sequence!=MRSS_Mooch_Bored)) {
						SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineRun,MRSS_Mooch_Bored,((ONE_FIXED*7)/5),(ONE_FIXED>>4));
					}

					if (marineStatusPointer->My_Weapon->ARealMarine) {
						movementData=GetThisMovementData(MDI_Marine_Mooch_Bored);
					} else {
						movementData=GetThisMovementData(MDI_Civilian_Mooch_Bored);
					}
					GLOBALASSERT(movementData);
					marineStatusPointer->nearSpeed = MUL_FIXED(movementData->maxSpeed,marineStatusPointer->speedConstant);
					marineStatusPointer->acceleration = MUL_FIXED(movementData->acceleration,marineStatusPointer->accelerationConstant);

					//marineStatusPointer->nearSpeed=MARINE_NEAR_SPEED>>2;
				}
			}
			break;
		case MMS_Alert:
			{
				if(marineStatusPointer->IAmCrouched) {
					if ((marineStatusPointer->HModelController.Sequence_Type!=HMSQT_MarineCrawl)
						||(marineStatusPointer->HModelController.Sub_Sequence!=MCSS_Standard)) {
							SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineCrawl,MCSS_Standard,ONE_FIXED,(ONE_FIXED>>4));
					}

					if (marineStatusPointer->My_Weapon->ARealMarine) {
						movementData=GetThisMovementData(MDI_Marine_Combat);
					} else {
						movementData=GetThisMovementData(MDI_Civilian_Combat);
					}
					GLOBALASSERT(movementData);
					marineStatusPointer->nearSpeed = MUL_FIXED(movementData->maxSpeed,marineStatusPointer->speedConstant);
					marineStatusPointer->acceleration = MUL_FIXED(movementData->acceleration,marineStatusPointer->accelerationConstant);
				} else {
					/* If we're here, we must be able to mooch alert. */
					if ((marineStatusPointer->HModelController.Sequence_Type!=HMSQT_MarineRun)
						||(marineStatusPointer->HModelController.Sub_Sequence!=MRSS_Mooch_Alert)) {
						SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineRun,MRSS_Mooch_Alert,((ONE_FIXED*23)/10),(ONE_FIXED>>4));
					}
					if (marineStatusPointer->My_Weapon->ARealMarine) {
						movementData=GetThisMovementData(MDI_Marine_Mooch_Alert);
					} else {
						movementData=GetThisMovementData(MDI_Civilian_Mooch_Alert);
					}
					GLOBALASSERT(movementData);
					marineStatusPointer->nearSpeed = MUL_FIXED(movementData->maxSpeed,marineStatusPointer->speedConstant);
					marineStatusPointer->acceleration = MUL_FIXED(movementData->acceleration,marineStatusPointer->accelerationConstant);
				}
			}
			break;
		case MMS_Sprint:
			{
				if(marineStatusPointer->IAmCrouched) {
					if ((marineStatusPointer->HModelController.Sequence_Type!=HMSQT_MarineCrawl)
						||(marineStatusPointer->HModelController.Sub_Sequence!=MCSS_Standard)) {
							SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineCrawl,MCSS_Standard,ONE_FIXED,(ONE_FIXED>>4));
					}
					if (marineStatusPointer->My_Weapon->ARealMarine) {
						movementData=GetThisMovementData(MDI_Marine_Combat);
					} else {
						movementData=GetThisMovementData(MDI_Civilian_Combat);
					}
					GLOBALASSERT(movementData);
					marineStatusPointer->nearSpeed = MUL_FIXED(movementData->maxSpeed,marineStatusPointer->speedConstant);
					marineStatusPointer->acceleration = MUL_FIXED(movementData->acceleration,marineStatusPointer->accelerationConstant);
				} else {
					/* If we're here, we must be able to sprint. */
					if ((marineStatusPointer->HModelController.Sequence_Type!=HMSQT_MarineRun)
						||(marineStatusPointer->HModelController.Sub_Sequence!=MRSS_Sprint)) {
						SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineRun,MRSS_Sprint,((ONE_FIXED*7)/10),(ONE_FIXED>>4));
					}
					if (marineStatusPointer->My_Weapon->ARealMarine) {
						movementData=GetThisMovementData(MDI_Marine_Sprint);
					} else {
						movementData=GetThisMovementData(MDI_Civilian_Sprint);
					}
					GLOBALASSERT(movementData);
					marineStatusPointer->nearSpeed = MUL_FIXED(movementData->maxSpeed,marineStatusPointer->speedConstant);
					marineStatusPointer->acceleration = MUL_FIXED(movementData->acceleration,marineStatusPointer->accelerationConstant);
				}
			}
			break;
		case MMS_Combat:
		default:
			{
				if(marineStatusPointer->IAmCrouched) {
					if ((marineStatusPointer->HModelController.Sequence_Type!=HMSQT_MarineCrawl)
						||(marineStatusPointer->HModelController.Sub_Sequence!=MCSS_Standard)) {
							SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineCrawl,MCSS_Standard,ONE_FIXED,(ONE_FIXED>>4));
					}
					if (marineStatusPointer->My_Weapon->ARealMarine) {
						movementData=GetThisMovementData(MDI_Marine_Combat);
					} else {
						movementData=GetThisMovementData(MDI_Civilian_Combat);
					}
					GLOBALASSERT(movementData);
					marineStatusPointer->nearSpeed = MUL_FIXED(movementData->maxSpeed,marineStatusPointer->speedConstant);
					marineStatusPointer->acceleration = MUL_FIXED(movementData->acceleration,marineStatusPointer->accelerationConstant);
				} else {
					if ((marineStatusPointer->HModelController.Sequence_Type!=HMSQT_MarineRun)
						||(marineStatusPointer->HModelController.Sub_Sequence!=MRSS_Standard)) {
						SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineRun,MRSS_Standard,ONE_FIXED,(ONE_FIXED>>4));
					}
					if (marineStatusPointer->My_Weapon->ARealMarine) {
						movementData=GetThisMovementData(MDI_Marine_Combat);
					} else {
						movementData=GetThisMovementData(MDI_Civilian_Combat);
					}
					GLOBALASSERT(movementData);
					marineStatusPointer->nearSpeed = MUL_FIXED(movementData->maxSpeed,marineStatusPointer->speedConstant);
					marineStatusPointer->acceleration = MUL_FIXED(movementData->acceleration,marineStatusPointer->accelerationConstant);
				}
			}
			break;

	}
	if (marineStatusPointer->HModelController.Tweening==0) {
		HModel_SetToolsRelativeSpeed(&marineStatusPointer->HModelController,animfactor);
	}

	/* Finally, civilians sprinting away look over their shoulders... */
	{
		int crs;
		DELTA_CONTROLLER *delta;

		crs=0;

		if (marineStatusPointer->My_Weapon->ARealMarine==0) {
			if (style==MMS_Sprint) {
				if (marineStatusPointer->IAmCrouched==0) {
					if (marineStatusPointer->behaviourState==MBS_Retreating) {
						if (HModelSequence_Exists(&marineStatusPointer->HModelController,HMSQT_MarineRun,MRSS_SprintHeadDelta)) {
							crs=1;
						}
					}
				}
			}
		}

		if (crs) {
			delta=Get_Delta_Sequence(&marineStatusPointer->HModelController,"sprintheaddelta");
			if (!delta) {
				/* Add it. */
				delta=Add_Delta_Sequence(&marineStatusPointer->HModelController,"sprintheaddelta",(int)HMSQT_MarineRun,(int)MRSS_SprintHeadDelta,-1);
				GLOBALASSERT(delta);
				delta->Playing=0;
				delta->Looped=0;
			}
			/* Now we must have it... */
			if (delta->Playing==0) {
				if (marineStatusPointer->incidentFlag) {
					/* Start it. */
					Start_Delta_Sequence(delta,(int)HMSQT_MarineRun,(int)MRSS_SprintHeadDelta,-1);
					delta->Playing=1;
				}
			} else {
				if (DeltaAnimation_IsFinished(delta)) {
					delta->Playing=0;
				}
			}
		} else {
			/* There should be NO such delta. */
			delta=Get_Delta_Sequence(&marineStatusPointer->HModelController,"sprintheaddelta");
			if (delta) {
				Remove_Delta_Sequence(&marineStatusPointer->HModelController,"sprintheaddelta");
			}
		}
	}
}

// Execute_MNS_SentryMode: Runs a drawn guard on sentry duty. On his spot (within SENTRY_SENSITIVITY of it, in the module of his post) he plays his waiting animation and turns to face the target he is aware of, or the place he is suspicious of (turning to look at a wall near the head, if one is that close, as if it were a mirror: Marine_MirrorSuspectPoint), or a point picked to look at; he asks to fire when he can see the target and it is in his weapon's range. Not on his spot, he plays his moving animation and walks back to it, along the way through the modules; a blocked way asks for avoidance and one that can be destroyed is damaged.
static STATE_RETURN_CONDITION Execute_MNS_SentryMode(STRATEGYBLOCK *sbPtr) {

	MARINE_STATUS_BLOCK *marineStatusPointer;
	VECTORCH orientationDirn,offset,velocityDirection;
	int correctlyOrientated,range;
	int dist;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	offset.vx=sbPtr->DynPtr->Position.vx-marineStatusPointer->my_spot.vx;
	offset.vy=sbPtr->DynPtr->Position.vy-marineStatusPointer->my_spot.vy;
	offset.vz=sbPtr->DynPtr->Position.vz-marineStatusPointer->my_spot.vz;
	/* Fix for midair start points, grrrr. */
	offset.vy>>=2;

	/* Find distance off spot. */
	dist=Approximate3dMagnitude(&offset);

	if ((dist<SENTRY_SENSITIVITY)&&(sbPtr->containingModule->m_aimodule==marineStatusPointer->missionmodule)) {

		/* On the spot. */

		/* zero velocity */
		LOCALASSERT(sbPtr->DynPtr);
		sbPtr->DynPtr->LinVelocity.vx = 0;
		sbPtr->DynPtr->LinVelocity.vy = 0;
		sbPtr->DynPtr->LinVelocity.vz = 0;

		HandleWaitingAnimations(sbPtr);

		correctlyOrientated=0;

		if(MarineIsAwareOfTarget(sbPtr)) {

			GLOBALASSERT(marineStatusPointer->Target);
			NPCGetTargetPosition(&(marineStatusPointer->weaponTarget),marineStatusPointer->Target);

			/* orientate to firing point first */
			orientationDirn.vx = marineStatusPointer->weaponTarget.vx - sbPtr->DynPtr->Position.vx;
			orientationDirn.vy = 0;
			orientationDirn.vz = marineStatusPointer->weaponTarget.vz - sbPtr->DynPtr->Position.vz;
			correctlyOrientated = NPCOrientateToVector(sbPtr, &orientationDirn,NPC_TURNRATE,NULL);

		} else if (marineStatusPointer->suspicious) {
			/* Orientate to suspect point? */
			orientationDirn.vx = marineStatusPointer->suspect_point.vx - sbPtr->DynPtr->Position.vx;
			orientationDirn.vy = 0;
			orientationDirn.vz = marineStatusPointer->suspect_point.vz - sbPtr->DynPtr->Position.vz;
			correctlyOrientated = NPCOrientateToVector(sbPtr, &orientationDirn,NPC_TURNRATE,NULL);

			if (correctlyOrientated) {
				/* Please don't be staring at a wall... */
    			SECTION_DATA *head_sec;
				VECTORCH sight_vec;

				head_sec=GetThisSectionData(marineStatusPointer->HModelController.section_data,"head");

				sight_vec.vx=sbPtr->DynPtr->OrientMat.mat31;
				sight_vec.vy=sbPtr->DynPtr->OrientMat.mat32;
				sight_vec.vz=sbPtr->DynPtr->OrientMat.mat33;

				// a part of a model can be gone. Without a head there's nothing to look from
				if (head_sec) {
					FindPolygonInLineOfSight(&sight_vec,&head_sec->World_Offset,0,sbPtr->SBdptr);
					if (LOS_ObjectHitPtr) {
						if (SBIsEnvironment(LOS_ObjectHitPtr->ObStrategyBlock)) {
							if (LOS_Lambda<2000) {
								Marine_MirrorSuspectPoint(sbPtr);
							}
						}
					}
				}
			}
			marineStatusPointer->gotapoint=0;
		} else {
			if (marineStatusPointer->gotapoint) {
				VECTORCH orientationDirn;
				int correctlyOrientated;

				orientationDirn.vx = marineStatusPointer->wanderData.worldPosition.vx - sbPtr->DynPtr->Position.vx;
				orientationDirn.vy = 0;
				orientationDirn.vz = marineStatusPointer->wanderData.worldPosition.vz - sbPtr->DynPtr->Position.vz;
				correctlyOrientated = NPCOrientateToVector(sbPtr, &orientationDirn,NPC_TURNRATE,NULL);
			} else {
				GetPointToFaceMarineTowards(sbPtr,&marineStatusPointer->wanderData.worldPosition);
			}
		}

		if(!correctlyOrientated) {

			return(SRC_No_Change);

		}

		if (marineStatusPointer->Target==NULL) {
			/* Must be suspicious? */
			if (marineStatusPointer->suspicious) {
				return(SRC_No_Change);
			}
			/* Else drop through? */
		} else {
			/* We have a target, and should be correctly orientated. */

			if (MarineCanSeeTarget(sbPtr)) {
				/* I can see! */
				range=VectorDistance((&marineStatusPointer->Target->DynPtr->Position),(&sbPtr->DynPtr->Position));

				if ((marineStatusPointer->My_Weapon->MaxRange==-1) ||
					(range<marineStatusPointer->My_Weapon->MaxRange)) {

				   return(SRC_Request_Fire);

				}
			} else {
				/* Eh? */
				if (marineStatusPointer->suspicious) {
					return(SRC_No_Change);
				}
			}
		}

		/* Well, we're stuck with sentrymode. */
		if (marineStatusPointer->gotapoint) {

			VECTORCH orientationDirn;
			int correctlyOrientated;

			orientationDirn.vx = marineStatusPointer->wanderData.worldPosition.vx - sbPtr->DynPtr->Position.vx;
			orientationDirn.vy = 0;
			orientationDirn.vz = marineStatusPointer->wanderData.worldPosition.vz - sbPtr->DynPtr->Position.vz;

			correctlyOrientated = NPCOrientateToVector(sbPtr, &orientationDirn,NPC_TURNRATE,NULL);

		} else {
			GetPointToFaceMarineTowards(sbPtr,&marineStatusPointer->wanderData.worldPosition);
		}

		return(SRC_No_Change);

	}

	/* If you got here, you're lost. */

	if (marineStatusPointer->missionmodule==NULL) {
		/* Fused! */
		return(SRC_No_Change);
	}

	HandleMovingAnimations(sbPtr);

	if (sbPtr->containingModule->m_aimodule!=marineStatusPointer->missionmodule) {

		AIMODULE *targetModule;
		/* Not even in the same module! */

		if(marineStatusPointer->wanderData.currentModule==NPC_NOWANDERMODULE)
		{
			NPC_InitMovementData(&(marineStatusPointer->moveData));
		}
		if ((marineStatusPointer->wanderData.currentModule==NPC_NOWANDERMODULE)
			||(marineStatusPointer->wanderData.currentModule!=sbPtr->containingModule->m_aimodule->m_index)) {

			targetModule = GetNextModuleForLink(sbPtr->containingModule->m_aimodule,marineStatusPointer->missionmodule,7,0);

			if (targetModule) {
				FARENTRYPOINT *thisEp = GetAIModuleEP(targetModule, sbPtr->containingModule->m_aimodule);
				if(thisEp) {
					/* aha. an ep!... */
					VECTORCH thisEpWorld = thisEp->position;

					thisEpWorld.vx += targetModule->m_world.vx;
					thisEpWorld.vy += targetModule->m_world.vy;
					thisEpWorld.vz += targetModule->m_world.vz;

					marineStatusPointer->wanderData.currentModule = sbPtr->containingModule->m_aimodule->m_index;
			 		marineStatusPointer->wanderData.worldPosition = thisEpWorld;

					GLOBALASSERT(thisEp->alien_only==0);
					/* If that fired, GetNextModuleForLink went wrong. */

				} else {
					/* Failure case. */
					marineStatusPointer->wanderData.currentModule=NPC_NOWANDERMODULE;
				}

			} else {
				/* Another failure case. */
				marineStatusPointer->wanderData.currentModule=NPC_NOWANDERMODULE;
			}
		}

		/* if we still haven't got one, bimble about in this one for a bit. */
		if(marineStatusPointer->wanderData.currentModule==NPC_NOWANDERMODULE)
		{
			NPC_InitMovementData(&(marineStatusPointer->moveData));
			marineStatusPointer->moveData.lastModule=marineStatusPointer->lastmodule;
			NPC_FindAIWanderTarget(sbPtr,&(marineStatusPointer->wanderData),&(marineStatusPointer->moveData),0);
		}

		if(marineStatusPointer->wanderData.currentModule==NPC_NOWANDERMODULE) {
			/* STILL broken!  We're in a lot of trouble. */
			return(SRC_No_Change);
		}

		/* Should have a legal target. */
		NPCGetMovementDirection(sbPtr, &velocityDirection, &(marineStatusPointer->wanderData.worldPosition),&marineStatusPointer->waypointManager);

	} else {
		/* Same module, wrong place.  Just go for it.  */
		// A marine being steered goes straight where he's told. The level's waypoints would take him to them first, and that can turn him sideways into a wall.
		NPCGetMovementDirection(sbPtr, &velocityDirection, &(marineStatusPointer->my_spot),(sbPtr==marineBeingSteered) ? NULL : &marineStatusPointer->waypointManager);

	}

	NPCSetVelocity(sbPtr, &velocityDirection, marineStatusPointer->nearSpeed);

	/* test here for impeding collisions, and not being able to reach target... */
	#if ALL_NEW_AVOIDANCE
	{
		if (New_NPC_IsObstructed(sbPtr,&marineStatusPointer->avoidanceManager)) {
			/* Go to all new avoidance. */
			return(SRC_Request_Avoidance);
		}
	}
	#else
	{
		STRATEGYBLOCK *destructableObject = NULL;
		NPC_IsObstructed(sbPtr,&(marineStatusPointer->moveData),&marineStatusPointer->obstruction,&destructableObject);
		if((marineStatusPointer->obstruction.environment)||(marineStatusPointer->obstruction.otherCharacter))
		{
			/* go to avoidance */
			return(SRC_Request_Avoidance);
		}
		if(marineStatusPointer->obstruction.destructableObject)
		{
			LOCALASSERT(destructableObject);
			CauseDamageToObject(destructableObject,&TemplateAmmo[AMMO_NPC_OBSTACLE_CLEAR].MaxDamage[AvP.Difficulty], ONE_FIXED,NULL);
		}
	}

	if(NPC_CannotReachTarget(&(marineStatusPointer->moveData), &(marineStatusPointer->wanderData.worldPosition), &velocityDirection))
	{
		/* go to avoidance */
		/* no sequence change required */

		marineStatusPointer->obstruction.environment=1;
		marineStatusPointer->obstruction.destructableObject=0;
		marineStatusPointer->obstruction.otherCharacter=0;
		marineStatusPointer->obstruction.anySingleObstruction=0;

		return(SRC_Request_Avoidance);
	}
	#endif

	return(SRC_No_Change);


}

// Execute_MNS_Wait: Runs a drawn marine that is waiting. If he is aware of a target, he asks to approach or to fire (half and half). If he is suspicious, he asks to approach a place further than SUSPECT_SENSITIVITY away, or turns to face the place; a burning marine does not turn. He plays his waiting animation; asks to respond to an alert in another module he can get to (not a marine who guards his own module); and, when his time runs out, asks to wander now and then (about 1 time in 32). Otherwise he faces a point picked to look at.
static STATE_RETURN_CONDITION Execute_MNS_Wait(STRATEGYBLOCK *sbPtr)
{
	/* wait until near state timer runs out, then wander:
	alternatively, if we can attack the target, go straight to approach */
	MARINE_STATUS_BLOCK *marineStatusPointer;
	DYNAMICSBLOCK *dynPtr;

	LOCALASSERT(sbPtr);
	marineStatusPointer=(MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	dynPtr = sbPtr->DynPtr;
	LOCALASSERT(marineStatusPointer);
	LOCALASSERT(dynPtr);

	/* zero velocity */
	LOCALASSERT(sbPtr->DynPtr);
	sbPtr->DynPtr->LinVelocity.vx = 0;
	sbPtr->DynPtr->LinVelocity.vy = 0;
	sbPtr->DynPtr->LinVelocity.vz = 0;

	/* test for attack */
	if (MarineIsAwareOfTarget(sbPtr))
	{
		if ((FastRandom()&65535)<32767) {
			return(SRC_Request_Approach);
		} else {
			return(SRC_Request_Fire);
		}
	}

	if (marineStatusPointer->suspicious) {
		int range;

		#if 0
		range=VectorDistance(&marineStatusPointer->suspect_point,(&sbPtr->DynPtr->Position));
		#else
		VECTORCH targetPosition;

		targetPosition=marineStatusPointer->suspect_point;

		targetPosition.vx-=sbPtr->DynPtr->Position.vx;
		targetPosition.vy-=sbPtr->DynPtr->Position.vy;
		targetPosition.vz-=sbPtr->DynPtr->Position.vz;

		/* Let's try doing this. */
		targetPosition.vy>>=2;

		range=Approximate3dMagnitude(&targetPosition);
		#endif

		if (range>SUSPECT_SENSITIVITY) {
			/* Too far away! */
			marineStatusPointer->suspicious=MARINE_PARANOIA_TIME;
			/* Used to unset suspicion at that point. */
			return(SRC_Request_Approach);
		} else {
			/* We could at least turn to face it. */
			VECTORCH orientationDirn;
			int correctlyOrientated;

			orientationDirn.vx = marineStatusPointer->suspect_point.vx - sbPtr->DynPtr->Position.vx;
			orientationDirn.vy = 0;
			orientationDirn.vz = marineStatusPointer->suspect_point.vz - sbPtr->DynPtr->Position.vz;

			if (sbPtr->SBDamageBlock.IsOnFire) {
				/* Can't handle 'suspect points' stuck to them! */
				correctlyOrientated = 1;
			} else {
				correctlyOrientated = NPCOrientateToVector(sbPtr, &orientationDirn,NPC_TURNRATE,NULL);
			}

			/* For when suspicion times out. */
			marineStatusPointer->gotapoint=0;

			if (correctlyOrientated) {
				/* Please don't be staring at a wall... */
    			SECTION_DATA *head_sec;
				VECTORCH sight_vec;

				head_sec=GetThisSectionData(marineStatusPointer->HModelController.section_data,"head");

				sight_vec.vx=sbPtr->DynPtr->OrientMat.mat31;
				sight_vec.vy=sbPtr->DynPtr->OrientMat.mat32;
				sight_vec.vz=sbPtr->DynPtr->OrientMat.mat33;

				// a part of a model can be gone. Without a head there's nothing to look from
				if (head_sec) {
					FindPolygonInLineOfSight(&sight_vec,&head_sec->World_Offset,0,sbPtr->SBdptr);
					if (LOS_ObjectHitPtr) {
						if (SBIsEnvironment(LOS_ObjectHitPtr->ObStrategyBlock)) {
							if (LOS_Lambda<2000) {
								Marine_MirrorSuspectPoint(sbPtr);
							}
						}
					}
				}
			}

		}

	}

	/* Think Sequences. */

	HandleWaitingAnimations(sbPtr);

	if ((NpcSquad.alertZone)&&(marineStatusPointer->Mission!=MM_LocalGuard)
		&&(marineStatusPointer->Mission!=MM_NonCom)) {
		/* Are we already there? */
		if (sbPtr->containingModule->m_aimodule!=NpcSquad.alertZone) {
			if (NpcSquad.responseLevel>0) {
				/* Picked up a target.  Can we move to respond? */
				AIMODULE *targetModule=0;
				targetModule = FarNPC_GetTargetAIModuleForMarineRespond(sbPtr);
				if (targetModule) {
					return(SRC_Request_Respond);
				}
			}
		}
	}

	/* still waiting: decrement timer */
	marineStatusPointer->stateTimer-=NormalFrameTime;

	if(marineStatusPointer->stateTimer<=0)
	{

		/* Might want to wander. */

		if ((FastRandom()&65535)<2048)
		{
			/* we should be wandering... we're bored of waiting. */
			return(SRC_Request_Wander);
		}

		/* No, I'm happy waiting. */
		marineStatusPointer->stateTimer=MARINE_NEARWAITTIME;
		return(SRC_No_Change);
	}

	/* Well, we're stuck with waiting. */

	if (marineStatusPointer->suspicious) {
		/* Stay facing the suspect point. */
		return(SRC_No_Change);
	}

	if (marineStatusPointer->gotapoint) {

		VECTORCH orientationDirn;
		int correctlyOrientated;

		orientationDirn.vx = marineStatusPointer->wanderData.worldPosition.vx - sbPtr->DynPtr->Position.vx;
		orientationDirn.vy = 0;
		orientationDirn.vz = marineStatusPointer->wanderData.worldPosition.vz - sbPtr->DynPtr->Position.vz;

		correctlyOrientated = NPCOrientateToVector(sbPtr, &orientationDirn,NPC_TURNRATE,NULL);

	} else {
		GetPointToFaceMarineTowards(sbPtr,&marineStatusPointer->wanderData.worldPosition);
	}

	return(SRC_No_Change);
}

/*----------------------- Patrick 16/6/97 ------------------------
  Special state for dying:
  NB once we have entered this state, we are locked into it until
  we are dead.
  ----------------------------------------------------------------*/
static void Execute_Dying(STRATEGYBLOCK *sbPtr)
{
	MARINE_STATUS_BLOCK *marineStatusPointer;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	#if 0
	sbPtr->DynPtr->LinVelocity.vx = 0;
	sbPtr->DynPtr->LinVelocity.vy = 0;
	sbPtr->DynPtr->LinVelocity.vz = 0;

	sbPtr->DynPtr->LinImpulse.vx = 0;
	sbPtr->DynPtr->LinImpulse.vy = 0;
	sbPtr->DynPtr->LinImpulse.vz = 0;
	#endif

	{
		DISPLAYBLOCK *dispPtr = sbPtr->SBdptr;
		/* do we have a displayblock? */
		if (dispPtr)
		{
			dispPtr->SpecialFXFlags |= SFXFLAG_MELTINGINTOGROUND;
			dispPtr->ObFlags2 = marineStatusPointer->stateTimer/2;

		}
	}

	marineStatusPointer->stateTimer -= NormalFrameTime;

	#if 0
	if ( (sbPtr->DynPtr->Position.vx=sbPtr->DynPtr->PrevPosition.vx)
		|| (sbPtr->DynPtr->Position.vx=sbPtr->DynPtr->PrevPosition.vy)
		|| (sbPtr->DynPtr->Position.vx=sbPtr->DynPtr->PrevPosition.vz)) {

		/* Now, turn off collisions? */
		if(sbPtr->DynPtr)
		{
			sbPtr->DynPtr->IsStatic	= 1;
			sbPtr->DynPtr->DynamicsType	= DYN_TYPE_NO_COLLISIONS;
			sbPtr->DynPtr->GravityOn = 0;
		}

	}
	#endif


	/* Did marine die with the trigger held down? */
	if (marineStatusPointer->lastroundhit==-2) {
		/* Is there a gunflash? */
		if(marineStatusPointer->My_Gunflash_Section) {
			/* But is it still attached? */
			if (marineStatusPointer->My_Gunflash_Section->my_controller==&(marineStatusPointer->HModelController)) {
				/* Keep firing! */
				LOCALASSERT(marineStatusPointer->My_Weapon->WeaponMisfireFunction);
				/* Shouldn't be doing this without knowing why. */
				(*marineStatusPointer->My_Weapon->WeaponMisfireFunction)(marineStatusPointer->My_Gunflash_Section,&marineStatusPointer->weapon_variable);
			}
		}
	}

	/* Do we want to trim off the weapons? */

	if (marineStatusPointer->HModelController.keyframe_flags) {
		SECTION *root;

		root=GetNamedHierarchyFromLibrary(marineStatusPointer->My_Weapon->Riffname,marineStatusPointer->My_Weapon->TemplateName);

		TrimToTemplate(sbPtr,&marineStatusPointer->HModelController,
			root, 1);
	}

}

// MarineFireFlameThrower: Fires the marine's flame thrower from the section of his gun flash: the flame goes forward from the muzzle, and the timer of the weapon (weapon_variable) is kept.
static void MarineFireFlameThrower(STRATEGYBLOCK *sbPtr) {

	VECTORCH null_vec;
	MARINE_STATUS_BLOCK *marineStatusPointer;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	null_vec.vx=0;
	null_vec.vy=0;
	null_vec.vz=0;

	GLOBALASSERT(marineStatusPointer->My_Gunflash_Section);

	FireFlameThrower(&marineStatusPointer->My_Gunflash_Section->World_Offset,&null_vec,
		&marineStatusPointer->My_Gunflash_Section->SecMat,0,&marineStatusPointer->weapon_variable);

}

// MarineMisfireFlameThrower: Sends out the flame of a flame thrower from the muzzle section of a marine's weapon, and keeps its timer in timer; it is what a dying marine, or a corpse, does with the trigger still held.
void MarineMisfireFlameThrower(SECTION_DATA *muzzle, int *timer) {

	VECTORCH null_vec;

	null_vec.vx=0;
	null_vec.vy=0;
	null_vec.vz=0;

	FireFlameThrower(&muzzle->World_Offset,&null_vec,&muzzle->SecMat,0,timer);

}

/*----------------------- Patrick 18/4/97 ------------------------
  Support for gunflash objects. These are for use by AI marines
  and also network ghosted players
  ----------------------------------------------------------------*/

/* this function is specifically for marines, and creates a gun flash
pointing in the direction of the target point */
static void CreateMarineGunFlash(STRATEGYBLOCK *sbPtr)
{
	VECTORCH firingDirn,firingPoint;
	MARINE_STATUS_BLOCK *marineStatusPointer;
	int	firingOffsetUp,firingOffsetInfront,firingOffsetAcross;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	/* get the firing point offsets:*/
	if(marineStatusPointer->IAmCrouched)
	{
		firingOffsetUp = MARINE_FIRINGPOINT_UP;
		firingOffsetInfront = MARINE_FIRINGPOINT_INFRONT;
		firingOffsetAcross = MARINE_FIRINGPOINT_ACROSS;
	}
	else
	{
		firingOffsetUp = MARINE_FIRINGPOINT_UP_CROUCHED;
		firingOffsetInfront = MARINE_FIRINGPOINT_INFRONT_CROUCHED;
		firingOffsetAcross = MARINE_FIRINGPOINT_ACROSS_CROUCHED;
	}

	/* find the firing direction */
	firingDirn.vx = marineStatusPointer->weaponTarget.vx - sbPtr->DynPtr->Position.vx;
	firingDirn.vy = marineStatusPointer->weaponTarget.vy - sbPtr->DynPtr->Position.vy;
	firingDirn.vz = marineStatusPointer->weaponTarget.vz - sbPtr->DynPtr->Position.vz;
	Normalise(&firingDirn);
	{
		VECTORCH yNormal = {0,-65536,0};
		VECTORCH tempDirn;
		VECTORCH acrossDirn;

		/* now find firing point (conceptually, the end of the weapon muzzle)... */
		firingPoint = sbPtr->DynPtr->Position;
		firingPoint.vx += MUL_FIXED(firingDirn.vx,firingOffsetInfront);
		firingPoint.vz += MUL_FIXED(firingDirn.vz,firingOffsetInfront);

		tempDirn = firingDirn;
		tempDirn.vy = 0;
		Normalise(&tempDirn);
		CrossProduct(&tempDirn,&yNormal,&acrossDirn);
		Normalise(&acrossDirn);
		firingPoint.vx += MUL_FIXED(tempDirn.vx,firingOffsetAcross);
		firingPoint.vz += MUL_FIXED(tempDirn.vz,firingOffsetAcross);
		firingPoint.vy += MUL_FIXED(yNormal.vy,firingOffsetUp);
	}


	LOCALASSERT(marineStatusPointer->myGunFlash==NULL);
	GLOBALASSERT(marineStatusPointer->My_Gunflash_Section);
	marineStatusPointer->myGunFlash = AddNPCGunFlashEffect
 						  (
 						  	&marineStatusPointer->My_Gunflash_Section->World_Offset,
 							&marineStatusPointer->My_Gunflash_Section->SecMat,
 							marineStatusPointer->My_Weapon->SfxID
 						  );
}

/* Add a gun flash at the given position & orientation */
DISPLAYBLOCK* AddNPCGunFlashEffect(VECTORCH *position, MATRIXCH* orientation, enum SFX_ID sfxID)
{
	DISPLAYBLOCK *dPtr;

	dPtr = CreateSFXObject(sfxID);

	if(dPtr)
	{
		dPtr->ObMyModule = NULL;
		dPtr->ObWorld = *position;
		dPtr->ObMat = *orientation;
		//CreateEulerMatrix(orientation, &dPtr->ObMat);
		//TransposeMatrixCH(&dPtr->ObMat);
		AddLightingEffectToObject(dPtr,LFX_MUZZLEFLASH);
		GLOBALASSERT(dPtr->SfxPtr);
		dPtr->SfxPtr->EffectDrawnLastFrame=0;
	}
	return dPtr;
}

/* Remove the gunflash */
void RemoveNPCGunFlashEffect(DISPLAYBLOCK* dPtr)
{
	DestroyActiveObject(dPtr);
}

/* Update the gunflash effect given a new position and orientation */
void MaintainNPCGunFlashEffect(DISPLAYBLOCK* dPtr, VECTORCH *position, MATRIXCH* orientation)
{
	dPtr->ObWorld = *position;
	dPtr->ObMat = *orientation;

	/* oh, oh, and re-add the lighting effect  */
	AddLightingEffectToObject(dPtr,LFX_MUZZLEFLASH);
}



/* Patrick: 2/7/97 --------------------------------------------------------
   Some marine support functions
   -------------------------------------------------------------------------*/
static void SetMarineAnimationSequence(STRATEGYBLOCK *sbPtr,HMODEL_SEQUENCE_TYPES type, int subtype, int length, int tweening)
{

	MARINE_STATUS_BLOCK *marineStatusPointer;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	GLOBALASSERT(length!=0);

	if (tweening<=0) {
		InitHModelSequence(&marineStatusPointer->HModelController,(int)type,subtype,length);
	} else {
		InitHModelTweening(&marineStatusPointer->HModelController, tweening, (int)type,subtype,length, 1);
	}

	ProveHModel_Far(&marineStatusPointer->HModelController,sbPtr);
}

// SetMarineAnimationSequence_Null: Plays an animation on the marine's model as SetMarineAnimationSequence does, when the old animation system is in use; the new animation system has nothing to do here.
static void SetMarineAnimationSequence_Null(STRATEGYBLOCK *sbPtr,HMODEL_SEQUENCE_TYPES type, int subtype, int length, int tweening) {
	/* Ha! */
	#if (NEW_ANIM_SYSTEM==0)
	SetMarineAnimationSequence(sbPtr,type,subtype,length,tweening);
	#endif

}

// A Predator playing on another machine is a ghost here. The ghost's own code keeps its cloak up to date.
static int TargetIsACloakedGhost(STRATEGYBLOCK *target)
{
	if (target->I_SBtype!=I_BehaviourNetGhost) {
		return 0;
	}

	NETGHOSTDATABLOCK const *const ghost=(NETGHOSTDATABLOCK const *)target->SBdataptr;

	return (ghost&&(ghost->type==I_BehaviourPredatorPlayer)&&ghost->CloakingEffectiveness)?1:0;
}

// MarineCanSeeTarget: Says whether the marine sees his target now (1) or not (0). Not if there is none; not if a cloaked player or predator (or a cloaked predator's ghost) is not given away, or an alien player is not visible. When he is suspicious, a chance each incident (made smaller with distance, MakeModifiedTargetNum) or being within MARINE_AUTODETECT_RANGE makes him see through a cloak. A target he saw last frame may be lost, the sooner the faster it moves; a burning one is always seen. Then it must be in his view (NPCCanSeeTarget with MARINE_NEAR_VIEW_WIDTH): if not, but he saw it last frame, he becomes suspicious of where it was. A player who has just taunted is found if within 16834.
static int MarineCanSeeTarget(STRATEGYBLOCK *sbPtr)
{
	MARINE_STATUS_BLOCK *marineStatusPointer;
	int targetIsCloaked,targetTaunted;
	VECTORCH offset;
	int dist;
	PLAYER_STATUS *playerStatusPtr= (PLAYER_STATUS *) (Player->ObStrategyBlock->SBdataptr);

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	if (marineStatusPointer->Target==NULL) {
		/* You can't see nothin. */
		return(0);
	}

	targetIsCloaked=0;
	targetTaunted=0;

	if (marineStatusPointer->Target==Player->ObStrategyBlock) {
		/* test for player being cloaked */
		LOCALASSERT(playerStatusPtr);
		if (AvP.PlayerType==I_Predator) {

			if((playerStatusPtr->cloakOn==1)&&(playerStatusPtr->cloakPositionGivenAway==0)) {
				targetIsCloaked=1;
			}
		}
		if (playerStatusPtr->tauntTimer) {
			/* Idiot. */
			targetIsCloaked=0;
			/* On the other hand, */
			targetTaunted=1;
		}

	} else {
		if (TargetIsACloakedGhost(marineStatusPointer->Target)) {
			targetIsCloaked=1;
		}

		/* Test for NPC predators being cloaked, or aliens hiding? */
		if (marineStatusPointer->Target->I_SBtype==I_BehaviourPredator) {
			PREDATOR_STATUS_BLOCK *predStatus=(PREDATOR_STATUS_BLOCK *)marineStatusPointer->Target->SBdataptr;
			GLOBALASSERT(predStatus);
			if (predStatus->CloakStatus==PCLOAK_On) {
				targetIsCloaked=1;
			}
		}
	}

	offset.vx=sbPtr->DynPtr->Position.vx-marineStatusPointer->Target->DynPtr->Position.vx;
	offset.vy=sbPtr->DynPtr->Position.vy-marineStatusPointer->Target->DynPtr->Position.vy;
	offset.vz=sbPtr->DynPtr->Position.vz-marineStatusPointer->Target->DynPtr->Position.vz;
	dist=Approximate3dMagnitude(&offset);

	/* If a marine is suspicious, and the target is within 2m of the suspect_point... */
	if (marineStatusPointer->suspicious) {
		/* Detect on the incidentFlag? */
		if (marineStatusPointer->incidentFlag) {
			int dice,targetnum;

			dice=(FastRandom()&65535);
			targetnum=(marineStatusPointer->Skill);

			targetnum=MakeModifiedTargetNum(targetnum,dist);

			if (marineStatusPointer->Target==Player->ObStrategyBlock) {
				if (AvP.PlayerType==I_Predator) {
					if (playerStatusPtr->cloakOn==1) {
						dice=MUL_FIXED(dice,playerStatusPtr->CloakingEffectiveness);
					}
				}
			} else if (marineStatusPointer->Target->I_SBtype==I_BehaviourPredator) {
				PREDATOR_STATUS_BLOCK *predStatus=(PREDATOR_STATUS_BLOCK *)marineStatusPointer->Target->SBdataptr;
				GLOBALASSERT(predStatus);
				if (predStatus->CloakStatus==PCLOAK_On) {
					dice=MUL_FIXED(dice,predStatus->CloakingEffectiveness);
				}
			}

			if (dice<targetnum) {
				targetIsCloaked=0;
			}
		}
		if (dist<MARINE_AUTODETECT_RANGE) {
			/* Too close to fool anyone. */
			targetIsCloaked=0;
		}
	}

	if (marineStatusPointer->Target==Player->ObStrategyBlock) {
		/* Alien test is now here, since it uses probability differently. */
		if (AvP.PlayerType==I_Alien) {
			if (!AlienPCIsCurrentlyVisible(marineStatusPointer->incidentFlag,sbPtr)) {
				if (playerStatusPtr->tauntTimer) {
					/* Idiot. */
					targetIsCloaked=0;
					/* Taunted flag should already be set. */
				} else {
					targetIsCloaked=1;
				}
			}
		}
	}

	if (marineStatusPointer->sawlastframe) {
		if (marineStatusPointer->incidentFlag) {
			/* Chance of losing target. */
			VECTORCH offset;
			int speed;

			offset.vx=marineStatusPointer->Target->DynPtr->Position.vx-marineStatusPointer->Target->DynPtr->PrevPosition.vx;
			offset.vy=marineStatusPointer->Target->DynPtr->Position.vy-marineStatusPointer->Target->DynPtr->PrevPosition.vy;
			offset.vz=marineStatusPointer->Target->DynPtr->Position.vz-marineStatusPointer->Target->DynPtr->PrevPosition.vz;

			/* ...compute speed factor... */
			speed=Magnitude(&offset);
			speed=DIV_FIXED(speed,NormalFrameTime);

			if (speed>50) {
				/* The faster you move, the more likely to be lost. */
				speed<<=1;
				if ((FastRandom()&65535)>speed) {
					/* Retain target! */
					targetIsCloaked=0;
				}
			} else {
				/* Can't lose them if they're still. */
				targetIsCloaked=0;
			}
		} else {
			targetIsCloaked=0;
		}
	}

	if (marineStatusPointer->Target->SBDamageBlock.IsOnFire) {
		/* Oh come ON. */
		targetIsCloaked=0;
	}

	if(!(NPCCanSeeTarget(sbPtr,marineStatusPointer->Target, MARINE_NEAR_VIEW_WIDTH))) {
		if (marineStatusPointer->sawlastframe) {
			marineStatusPointer->sawlastframe=2;
			/* I'm suspicious now. */
			marineStatusPointer->suspicious=MARINE_PARANOIA_TIME;
			marineStatusPointer->suspect_point=marineStatusPointer->Target->DynPtr->Position;
			/* And unset previous_suspicion. */
			marineStatusPointer->previous_suspicion=0;
			marineStatusPointer->using_squad_suspicion=0;
		}
		return(0);
	}

	if (targetIsCloaked) {
		return(0);
	}
	marineStatusPointer->sawlastframe=1;

	if ((targetTaunted)&&(marineStatusPointer->Target)&&(marineStatusPointer->Android==0)) {

		if (dist<16834) {
			dist=16384-dist;
			dist<<=2;
			marineStatusPointer->Courage-=MUL_FIXED((NormalFrameTime<<1),dist);
		}
	}
	return(1);
}

// MarineCanSeeObject: Says whether the marine sees the creature target (1) or not (0), the way MarineCanSeeTarget does for his target (cloaks, chance of seeing through them when suspicious, being lost when moving fast, burning ones always seen, then NPCCanSeeTarget), except that nothing is remembered from the last frame and a marine that did not have a target is surprised (a sound) when something that was cloaked is seen.
static int MarineCanSeeObject(STRATEGYBLOCK *sbPtr,STRATEGYBLOCK *target)
{
	MARINE_STATUS_BLOCK *marineStatusPointer;
	int targetIsCloaked, targetTaunted, targetWasCloaked;
	PLAYER_STATUS *playerStatusPtr= (PLAYER_STATUS *) (Player->ObStrategyBlock->SBdataptr);
	VECTORCH offset;
	int dist;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	if (target==NULL) {
		/* You can't see nothin. */
		return(0);
	}

	targetIsCloaked=0;
	targetTaunted=0;
	targetWasCloaked=0;

	if (target==Player->ObStrategyBlock) {
		/* test for player being cloaked */
		LOCALASSERT(playerStatusPtr);
		if (AvP.PlayerType==I_Predator) {

			if((playerStatusPtr->cloakOn==1)&&(playerStatusPtr->cloakPositionGivenAway==0)) {
				targetIsCloaked=1;
				targetWasCloaked=1;
			}
		}
		if (playerStatusPtr->tauntTimer) {
			/* Idiot. */
			targetIsCloaked=0;
			/* On the other hand, */
			targetTaunted=1;
		}

	} else {
		if (TargetIsACloakedGhost(target)) {
			targetIsCloaked=1;
			targetWasCloaked=1;
		}

		/* Test for NPC predators being cloaked, or aliens hiding? */
		if (target->I_SBtype==I_BehaviourPredator) {
			PREDATOR_STATUS_BLOCK *predStatus=(PREDATOR_STATUS_BLOCK *)target->SBdataptr;
			GLOBALASSERT(predStatus);
			if (predStatus->CloakStatus==PCLOAK_On) {
				targetIsCloaked=1;
				targetWasCloaked=1;
			}
		}
	}

	offset.vx=sbPtr->DynPtr->Position.vx-target->DynPtr->Position.vx;
	offset.vy=sbPtr->DynPtr->Position.vy-target->DynPtr->Position.vy;
	offset.vz=sbPtr->DynPtr->Position.vz-target->DynPtr->Position.vz;
	dist=Approximate3dMagnitude(&offset);

	/* If a marine is suspicious, and the target is within 2m of the suspect_point... */
	if (marineStatusPointer->suspicious) {
		/* Detect on the incidentFlag? */
		if (marineStatusPointer->incidentFlag) {
			int dice,targetnum;

			dice=(FastRandom()&65535);
			targetnum=(marineStatusPointer->Skill);

			targetnum=MakeModifiedTargetNum(targetnum,dist);

			if (target==Player->ObStrategyBlock) {
				if (AvP.PlayerType==I_Predator) {
					if (playerStatusPtr->cloakOn==1) {
						dice=MUL_FIXED(dice,playerStatusPtr->CloakingEffectiveness);
					}
				}
			} else if (target->I_SBtype==I_BehaviourPredator) {
				PREDATOR_STATUS_BLOCK *predStatus=(PREDATOR_STATUS_BLOCK *)target->SBdataptr;
				GLOBALASSERT(predStatus);
				if (predStatus->CloakStatus==PCLOAK_On) {
					dice=MUL_FIXED(dice,predStatus->CloakingEffectiveness);
				}
			}

			if (dice<targetnum) {
				targetIsCloaked=0;
			}
		}
		if (dist<MARINE_AUTODETECT_RANGE) {
			/* Too close to fool anyone. */
			targetIsCloaked=0;
		}
	}

	if (target==Player->ObStrategyBlock) {
		/* Alien test is now here, since it uses probability differently. */
		if (AvP.PlayerType==I_Alien) {
			if (!AlienPCIsCurrentlyVisible(marineStatusPointer->incidentFlag,sbPtr)) {
				if (playerStatusPtr->tauntTimer) {
					/* Idiot. */
					targetIsCloaked=0;
					/* Taunted flag should already be set. */
				} else {
					targetIsCloaked=1;
					targetWasCloaked=1;
				}
			}
		}
	}

	if (marineStatusPointer->sawlastframe) {
		if (marineStatusPointer->incidentFlag) {
			/* Chance of losing target. */
			VECTORCH offset;
			int speed;

			offset.vx=target->DynPtr->Position.vx-target->DynPtr->PrevPosition.vx;
			offset.vy=target->DynPtr->Position.vy-target->DynPtr->PrevPosition.vy;
			offset.vz=target->DynPtr->Position.vz-target->DynPtr->PrevPosition.vz;

			/* ...compute speed factor... */
			speed=Magnitude(&offset);
			speed=DIV_FIXED(speed,NormalFrameTime);

			if (speed>50) {
				/* The faster you move, the more likely to be lost. */
				speed<<=1;
				if ((FastRandom()&65535)>speed) {
					/* Retain target! */
					targetIsCloaked=0;
				}
			} else {
				/* Can't lose them if they're still. */
				targetIsCloaked=0;
			}
		} else {
			targetIsCloaked=0;
		}
	}

	if (target->SBDamageBlock.IsOnFire) {
		/* Oh come ON. */
		targetIsCloaked=0;
	}

	/* NO saw last frame usage! */

	if (targetIsCloaked) {
		return(0);
	}

	if(!(NPCCanSeeTarget(sbPtr,target, MARINE_NEAR_VIEW_WIDTH))) {
		return(0);
	}

	if ((targetWasCloaked)&&(marineStatusPointer->Target==NULL)) {
		/* Exhibit suprise? */
		if ((FastRandom()&65535)<16384) {
			Marine_SurpriseSound(sbPtr);
		}
	}

	if ((targetTaunted)&&(marineStatusPointer->Target)&&(marineStatusPointer->Android==0)) {
		/* It must be the player. */
		if (dist<16834) {
			dist=16384-dist;
			dist<<=2;
			marineStatusPointer->Courage-=MUL_FIXED((NormalFrameTime<<1),dist);
		}
	}
	return(1);
}

// WarnMarineOfAttack: Tells the marine that attacker is attacking: if he can see it, it becomes his target, what he suspected before is kept, he is suspicious and the squad is alerted (level 2) of where it is. A marine in a watched Hudson fight who holds fire is not told.
void WarnMarineOfAttack(STRATEGYBLOCK *marine,STRATEGYBLOCK *attacker) {

	MARINE_STATUS_BLOCK *marineStatusPointer;

	GLOBALASSERT(marine);

	GLOBALASSERT(marine->I_SBtype==I_BehaviourMarine);

	marineStatusPointer = (MARINE_STATUS_BLOCK *)(marine->SBdataptr);
	GLOBALASSERT(marineStatusPointer);

	GLOBALASSERT(attacker);

	// A watched fight with holdfire=yes (see Marine_TargetFilter): an alien that starts to charge him warns him here, and this would make it his target
	// without asking the filter. On 2026-11-08 that had him shoot the watched alien dead, once it charged where he could see it.
	if (HudsonMarineIsOn && HudsonMarineHoldsFire) {
		return;
	}

	/* Test? */

	if(MarineCanSeeObject(marine,attacker)) {

		/* Remember your suspicion! */
		marineStatusPointer->previous_suspicion=marineStatusPointer->suspicious;
		marineStatusPointer->suspicious=1; /* It's right there! */
		marineStatusPointer->Target=attacker;
		marineStatusPointer->lasthitsection=NULL;

		COPY_NAME(marineStatusPointer->Target_SBname,marineStatusPointer->Target->SBname);

		PointAlert(2,&attacker->DynPtr->Position);
	}

}

// MarineIsAwareOfTarget: Says whether the marine knows of his target, seen or not, near or out of sight (1) or not (0). A target in front of him on the motion tracker, within MOTIONTRACKER_RANGE, makes him suspicious of its place and wheeps the tracker. Otherwise it is the same as for MarineCanSeeTarget (cloaks, suspicion, being lost); then a marine out of sight knows of a target if its module can be seen from his, a drawn one if he sees it (MarineCanSeeTarget). With nothing seen, a suspicious marine out of sight looks into the module of the place he suspects, and if he can see that module he lets his suspicion run out (it is set to 1), drops the target and gives 0; a drawn one does the same when the place is inside his cone of view (MarineSight_FrustumReject) and in sight.
static int MarineIsAwareOfTarget(STRATEGYBLOCK *sbPtr)
{
	MARINE_STATUS_BLOCK *marineStatusPointer;
	int targetIsCloaked;
	PLAYER_STATUS *playerStatusPtr= (PLAYER_STATUS *) (Player->ObStrategyBlock->SBdataptr);
	VECTORCH offset;
	int dist;

	/* Like MarineCanSeeTarget, but the 'Far' version:  should it hunt? */

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	if (marineStatusPointer->Target!=NULL) {

		/* Okay, let's try this sense malarky. */

		/* Motion tracker, only when scanning. */

		if (marineStatusPointer->mtracker_timer==0) {
			if (marineStatusPointer->Target->DynPtr) {
				DYNAMICSBLOCK *tDynPtr;
				MATRIXCH WtoL;
				VECTORCH offset;
				/* Arc reject. */

				tDynPtr=marineStatusPointer->Target->DynPtr;

				offset.vx=sbPtr->DynPtr->Position.vx-marineStatusPointer->Target->DynPtr->Position.vx;
				offset.vy=sbPtr->DynPtr->Position.vy-marineStatusPointer->Target->DynPtr->Position.vy;
				offset.vz=sbPtr->DynPtr->Position.vz-marineStatusPointer->Target->DynPtr->Position.vz;

				WtoL=sbPtr->DynPtr->OrientMat;
				TransposeMatrixCH(&WtoL);
				RotateVector(&offset,&WtoL);

				if (offset.vz<=0) {
					if (ObjectShouldAppearOnMotionTracker(marineStatusPointer->Target)) {
						int range;

						range=VectorDistance((&marineStatusPointer->Target->DynPtr->Position),(&sbPtr->DynPtr->Position));

						if (range<=MOTIONTRACKER_RANGE) {
							marineStatusPointer->suspicious=MARINE_PARANOIA_TIME; /* It might be there. */
							marineStatusPointer->suspect_point=marineStatusPointer->Target->DynPtr->Position;
							/* Set this to zero when you get a *new* suspicion. */
							marineStatusPointer->previous_suspicion=0;
							marineStatusPointer->using_squad_suspicion=0;
							tracker_noise=2; /* Wheep! */
							return(1);
						}
					}
				}
			}
		}

		/* So, there's nothing on the scanner. */

		targetIsCloaked=0;

		/* Far visibility. */

		if (marineStatusPointer->Target==Player->ObStrategyBlock) {
			/* test for player being cloaked */
			LOCALASSERT(playerStatusPtr);
			if (AvP.PlayerType==I_Predator) {

				if((playerStatusPtr->cloakOn==1)&&(playerStatusPtr->cloakPositionGivenAway==0)) {
					targetIsCloaked=1;
				}
			}
			if (playerStatusPtr->tauntTimer) {
				/* Idiot. */
				targetIsCloaked=0;
			}

		} else {
			if (TargetIsACloakedGhost(marineStatusPointer->Target)) {
				targetIsCloaked=1;
			}

			/* Test for NPC predators being cloaked, or aliens hiding? */
			if (marineStatusPointer->Target->I_SBtype==I_BehaviourPredator) {
				PREDATOR_STATUS_BLOCK *predStatus=(PREDATOR_STATUS_BLOCK *)marineStatusPointer->Target->SBdataptr;
				GLOBALASSERT(predStatus);
				if (predStatus->CloakStatus==PCLOAK_On) {
					targetIsCloaked=1;
				}
			}
		}

		offset.vx=sbPtr->DynPtr->Position.vx-marineStatusPointer->Target->DynPtr->Position.vx;
		offset.vy=sbPtr->DynPtr->Position.vy-marineStatusPointer->Target->DynPtr->Position.vy;
		offset.vz=sbPtr->DynPtr->Position.vz-marineStatusPointer->Target->DynPtr->Position.vz;
		dist=Approximate3dMagnitude(&offset);

		/* If a marine is suspicious, and the target is within 2m of the suspect_point... */
		if (marineStatusPointer->suspicious) {
			/* Detect on the incidentFlag? */
			if (marineStatusPointer->incidentFlag) {
				int dice,targetnum;

				dice=(FastRandom()&65535);
				targetnum=(marineStatusPointer->Skill);

				targetnum=MakeModifiedTargetNum(targetnum,dist);

				if (marineStatusPointer->Target==Player->ObStrategyBlock) {
					if (AvP.PlayerType==I_Predator) {
						if (playerStatusPtr->cloakOn==1) {
							dice=MUL_FIXED(dice,playerStatusPtr->CloakingEffectiveness);
						}
					}
				} else if (marineStatusPointer->Target->I_SBtype==I_BehaviourPredator) {
					PREDATOR_STATUS_BLOCK *predStatus=(PREDATOR_STATUS_BLOCK *)marineStatusPointer->Target->SBdataptr;
					GLOBALASSERT(predStatus);
					if (predStatus->CloakStatus==PCLOAK_On) {
						dice=MUL_FIXED(dice,predStatus->CloakingEffectiveness);
					}
				}

				if (dice<targetnum) {
					targetIsCloaked=0;
				}
			}
			if (dist<MARINE_AUTODETECT_RANGE) {
				/* Too close to fool anyone. */
				targetIsCloaked=0;
			}
		}

		if (marineStatusPointer->Target==Player->ObStrategyBlock) {
			/* Alien test is now here, since it uses probability differently. */
			if (AvP.PlayerType==I_Alien) {
				if (!AlienPCIsCurrentlyVisible(marineStatusPointer->incidentFlag,sbPtr)) {
					if (playerStatusPtr->tauntTimer) {
						/* Idiot. */
						targetIsCloaked=0;
					} else {
						targetIsCloaked=1;
					}
				}
			}
		}

		if (marineStatusPointer->sawlastframe) {
			if (marineStatusPointer->incidentFlag) {
				/* Chance of losing target. */
				VECTORCH offset;
				int speed;

				offset.vx=marineStatusPointer->Target->DynPtr->Position.vx-marineStatusPointer->Target->DynPtr->PrevPosition.vx;
				offset.vy=marineStatusPointer->Target->DynPtr->Position.vy-marineStatusPointer->Target->DynPtr->PrevPosition.vy;
				offset.vz=marineStatusPointer->Target->DynPtr->Position.vz-marineStatusPointer->Target->DynPtr->PrevPosition.vz;

				/* ...compute speed factor... */
				speed=Magnitude(&offset);
				speed=DIV_FIXED(speed,NormalFrameTime);

				if (speed>50) {
					/* The faster you move, the more likely to be lost. */
					speed<<=1;
					if ((FastRandom()&65535)>speed) {
						/* Retain target! */
						targetIsCloaked=0;
					}
				} else {
					/* Can't lose them if they're still. */
					targetIsCloaked=0;
				}
			} else {
				targetIsCloaked=0;
			}
		}

		if (marineStatusPointer->Target->SBDamageBlock.IsOnFire) {
			/* Oh come ON. */
			targetIsCloaked=0;
		}

		if (targetIsCloaked==0) {
			if (!sbPtr->SBdptr) {
				if (marineStatusPointer->Target->containingModule) {
					if (IsModuleVisibleFromModule(marineStatusPointer->Target->containingModule,sbPtr->containingModule)) {
						/* Remember your suspicion! */
						marineStatusPointer->previous_suspicion=marineStatusPointer->suspicious;
						/* Seen, unset suspicion. */
						marineStatusPointer->suspicious=1;
						return(1);
					}
				}
			} else {
				if (MarineCanSeeTarget(sbPtr)) {
					/* Remember your suspicion! */
					marineStatusPointer->previous_suspicion=marineStatusPointer->suspicious;
					/* Near visibility - seen target, unset suspicion. */
					marineStatusPointer->suspicious=1;
					return(1);
				}
			}
		}
	}

	/* Lastly, is there something we want to investigate? */

	if (marineStatusPointer->suspicious) {
		if (!sbPtr->SBdptr) {
			MODULE *targetModule;
			/* Far case. */
			targetModule=ModuleFromPosition(&marineStatusPointer->suspect_point,sbPtr->containingModule);
			/* Target isn't guaranteed, is it? */
			if (targetModule) {
				if (IsModuleVisibleFromModule(targetModule,sbPtr->containingModule)) {
					/* Seen the point, unset suspicion?  Maybe not. */
					#if 0
					/* Remember your suspicion! */
					marineStatusPointer->previous_suspicion=marineStatusPointer->suspicious;
					marineStatusPointer->suspicious=1;
					/* Just let it time out instead. */
					#endif
					/* Shouldn't have a target now. */
					marineStatusPointer->Target=NULL;
					return(0);
					/* If there was something there, we should have picked it up by now. */
				}
			}
			/* Still suspicious. */
		} else {
			/* Near case. */
			VECTORCH offset;
			MATRIXCH WtoL;
			/* Arc reject. */

			offset.vx=sbPtr->DynPtr->Position.vx-marineStatusPointer->suspect_point.vx;
			offset.vy=sbPtr->DynPtr->Position.vy-marineStatusPointer->suspect_point.vy;
			offset.vz=sbPtr->DynPtr->Position.vz-marineStatusPointer->suspect_point.vz;

			WtoL=sbPtr->DynPtr->OrientMat;
			TransposeMatrixCH(&WtoL);
			RotateVector(&offset,&WtoL);
			/* Do reject. */
			if (MarineSight_FrustumReject(sbPtr,&offset,NULL)) {
				if (IsThisObjectVisibleFromThisPosition(sbPtr->SBdptr,&marineStatusPointer->suspect_point,NPC_MAX_VIEWRANGE)) {
					/* I know what you're going to say.  That's backwards. */
					#if 0
					/* Remember your suspicion! */
					marineStatusPointer->previous_suspicion=marineStatusPointer->suspicious;
					marineStatusPointer->suspicious=1; /* Flag for unsetting nicely. */
					/* Now, let's try just timing it out. */
					#endif
					/* By this point I would have thought there's no valid target. */
					marineStatusPointer->Target=NULL;
					return(0);
					/* Well, show me 'IsThisPositionVisibleFromThisObject' and I'll be happy to change it. */
				}
			}
		}
	}

	return(0);
}

// MarineShouldBeCrawling: Says whether the marine should crawl, which is whether the module he is in is an air duct.
static int MarineShouldBeCrawling(STRATEGYBLOCK *sbPtr)
{
	if(sbPtr->containingModule->m_flags & MODULEFLAG_AIRDUCT) return 1;
	return 0;
}

// Execute_MNS_DischargeFlamethrower: Runs a drawn marine firing a flame thrower: the gun flash is taken away (the flame is the effect); if he cannot see his target the flame stops and he asks to wait; he aims at the target, alerts the squad where it is, asks to approach if it is out of range, and turns to face it, holding fire (and the flame sound) until he is facing it and no animation is tweening. With an empty clip he asks to reload; otherwise the flame goes out from the muzzle (MarineFireFlameThrower), with its start and loop sounds, and the clip count goes down. When his firing time runs out he asks to approach.
static STATE_RETURN_CONDITION Execute_MNS_DischargeFlamethrower(STRATEGYBLOCK *sbPtr)
{
	MARINE_STATUS_BLOCK *marineStatusPointer;
	VECTORCH orientationDirn;
	int correctlyOrientated;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	marineStatusPointer->HModelController.Playing=1;

	/* zero velocity */
	LOCALASSERT(sbPtr->DynPtr);
	sbPtr->DynPtr->LinVelocity.vx = 0;
	sbPtr->DynPtr->LinVelocity.vy = 0;
	sbPtr->DynPtr->LinVelocity.vz = 0;

	/* look after the gun flash */
	if(marineStatusPointer->myGunFlash) {
		/* No gunflash, neither. */
		RemoveNPCGunFlashEffect(marineStatusPointer->myGunFlash);
	}

	/* first of all, validate this state: if the target suddenly becomes cloaked, then
	we should switch immediately to wait state*/
	if(!MarineCanSeeTarget(sbPtr))
	{

		/* .... and stop the sound */
		if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) {
			Sound_Stop(marineStatusPointer->soundHandle);
			Sound_Play(marineStatusPointer->My_Weapon->EndSound,"d",&(sbPtr->DynPtr->Position));
		}
		return(SRC_Request_Wait);
	}

	GLOBALASSERT(marineStatusPointer->Target);
	NPCGetTargetPosition(&(marineStatusPointer->weaponTarget),marineStatusPointer->Target);
	/* Fix weapon target! */
	if (marineStatusPointer->My_Weapon->TargetCallibrationShift) {
		marineStatusPointer->weaponTarget.vx-=MUL_FIXED(sbPtr->DynPtr->OrientMat.mat11,
			marineStatusPointer->My_Weapon->TargetCallibrationShift);
		marineStatusPointer->weaponTarget.vy-=MUL_FIXED(sbPtr->DynPtr->OrientMat.mat12,
			marineStatusPointer->My_Weapon->TargetCallibrationShift);
		marineStatusPointer->weaponTarget.vz-=MUL_FIXED(sbPtr->DynPtr->OrientMat.mat13,
			marineStatusPointer->My_Weapon->TargetCallibrationShift);
	}

	/* Here we must have a target.  Renew suspicion for new arrivals. */
	if (NpcSquad.Squad_Suspicion==0) {
		PointAlert(2,&marineStatusPointer->weaponTarget);
	}

	/* Are we out of range? */
	{
		int range;

		range=VectorDistance((&marineStatusPointer->Target->DynPtr->Position),(&sbPtr->DynPtr->Position));

		if ((marineStatusPointer->My_Weapon->MaxRange!=-1) &&
			(range>=marineStatusPointer->My_Weapon->MaxRange)) {

			/* .... and stop the sound */
			if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) {
				Sound_Stop(marineStatusPointer->soundHandle);
				Sound_Play(marineStatusPointer->My_Weapon->EndSound,"d",&(sbPtr->DynPtr->Position));
			}
			return(SRC_Request_Approach);
		}
	}

	/* orientate to firing point first */
	orientationDirn.vx =  marineStatusPointer->weaponTarget.vx - sbPtr->DynPtr->Position.vx;
	orientationDirn.vy = 0;
	orientationDirn.vz = marineStatusPointer->weaponTarget.vz - sbPtr->DynPtr->Position.vz;
	correctlyOrientated = NPCOrientateToVector(sbPtr, &orientationDirn,NPC_TURNRATE,NULL);

	/* I have a cunning plan... */
	{
		DELTA_CONTROLLER *delta;

		delta=Get_Delta_Sequence(&marineStatusPointer->HModelController,"HitDelta");
		if (delta) {
			if (!(DeltaAnimation_IsFinished(delta))) {
				correctlyOrientated=0;
			}
		}
	}

	/* we are not correctly orientated to the target: this could happen because we have
	just entered this state, or the target has moved during firing*/

	if((!correctlyOrientated)||(marineStatusPointer->HModelController.Tweening!=Controller_NoTweening)) {

		if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) {
			Sound_Stop(marineStatusPointer->soundHandle);
		}
		return(SRC_No_Change);
	}

	if (marineStatusPointer->clipammo==0) {
		return(SRC_Request_Reload);
	}

	/* at this point we are correctly orientated: if we have no gunflash yet,
	and our state timer is set to marine_near_firetime then we have either
	just started firing, or have become dis-orienated between bursts. This is a good
	time to consider firing a grenade... */

	/* No grenades with FT. */

	/* look after the sound */
	if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) Sound_Update3d(marineStatusPointer->soundHandle,&(sbPtr->DynPtr->Position));
	else
	{
		/* SID_INCIN_LOOP? */
		Sound_Play(marineStatusPointer->My_Weapon->StartSound,"d",&(sbPtr->DynPtr->Position));
		Sound_Play(marineStatusPointer->My_Weapon->LoopSound,"del",&(sbPtr->DynPtr->Position),&(marineStatusPointer->soundHandle));
	}

	marineStatusPointer->stateTimer -= NormalFrameTime;

	MarineFireFlameThrower(sbPtr);

	/* Lighting? */
	if (sbPtr->SBdptr) {
		AddLightingEffectToObject(sbPtr->SBdptr,LFX_MUZZLEFLASH);
	}

	if (marineStatusPointer->clipammo>0) {
		marineStatusPointer->clipammo-=NormalFrameTime;
		if (marineStatusPointer->clipammo<0) {
			marineStatusPointer->clipammo=0;
		}
	}

	if(marineStatusPointer->stateTimer > 0)	return(SRC_No_Change);


	{
		/* we are far enough away, so return to approach */

		/* ... and remove the gunflash */
		if(marineStatusPointer->myGunFlash)
		{
			RemoveNPCGunFlashEffect(marineStatusPointer->myGunFlash);
			marineStatusPointer->myGunFlash = NULL;
		}

		/* .... and stop the sound */
		if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) {
			Sound_Stop(marineStatusPointer->soundHandle);
			Sound_Play(marineStatusPointer->My_Weapon->EndSound,"d",&(sbPtr->DynPtr->Position));
		}
		return(SRC_Request_Approach);
	}
}

// DischargeLOSWeapon_Core: Does the shooting of a marine's rifle, for the volley of the frame: the gun flash and firing sound are kept up; the number of rounds the time and the firing rate give since the last frame is worked out (no more than the clip has), and each round either hits or misses by a roll made from his skill, the weapon's accuracy, the target's speed and range (SpeedRangeMods) and, against an alien or a cloaked predator player, the light on the player; a hit damages the part of the target that the roll picked (CauseDamageToHModel) or the whole of it (CauseDamageToObject), when nothing is in the way (VerifyHitShot). Rounds that miss are sent past the target (ProjectNPCShot), or straight ahead when there is no target.
static void DischargeLOSWeapon_Core(STRATEGYBLOCK *sbPtr)
{
	MARINE_STATUS_BLOCK *marineStatusPointer;
	VECTORCH relPos,relPos2;
	int mod,hitroll,range,volleytime,volleyrounds;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	/* Snipped from DischargeLOSWeapon. */

	if (marineStatusPointer->Target) {
		relPos.vx=(marineStatusPointer->Target->DynPtr->Position.vx)-(sbPtr->DynPtr->Position.vx);
		relPos.vy=(marineStatusPointer->Target->DynPtr->Position.vy)-(sbPtr->DynPtr->Position.vy);
		relPos.vz=(marineStatusPointer->Target->DynPtr->Position.vz)-(sbPtr->DynPtr->Position.vz);

		relPos2.vx=(marineStatusPointer->Target->DynPtr->Position.vx)-(marineStatusPointer->Target->DynPtr->PrevPosition.vx);
		relPos2.vy=(marineStatusPointer->Target->DynPtr->Position.vy)-(marineStatusPointer->Target->DynPtr->PrevPosition.vy);
		relPos2.vz=(marineStatusPointer->Target->DynPtr->Position.vz)-(marineStatusPointer->Target->DynPtr->PrevPosition.vz);

		range=VectorDistance((&marineStatusPointer->Target->DynPtr->Position),(&sbPtr->DynPtr->Position));
	} else {
		/* Just a number. */
		range=10000;
	}

	/* look after the gun flash */
	if(marineStatusPointer->myGunFlash) {
		MaintainMarineGunFlash(sbPtr);
	} else {
		CreateMarineGunFlash(sbPtr);
	}

	/* look after the sound */
	if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) Sound_Update3d(marineStatusPointer->soundHandle,&(sbPtr->DynPtr->Position));
	else
	{
		Sound_Play(marineStatusPointer->My_Weapon->StartSound,"d",&(sbPtr->DynPtr->Position));
		Sound_Play(marineStatusPointer->My_Weapon->LoopSound,"del",&(sbPtr->DynPtr->Position),&(marineStatusPointer->soundHandle));
	}

	marineStatusPointer->stateTimer -= NormalFrameTime;

	/* Volleysize is now rounds fired this state. */

	volleytime=marineStatusPointer->My_Weapon->FiringTime-marineStatusPointer->stateTimer;
	/* It was that or reverse the state timer for this state. */
	volleyrounds=MUL_FIXED(volleytime,marineStatusPointer->My_Weapon->FiringRate);
	volleyrounds>>=ONE_FIXED_SHIFT;

	volleyrounds-=marineStatusPointer->volleySize;
	marineStatusPointer->volleySize+=volleyrounds;

	LOCALASSERT(volleyrounds>=0);

	if (marineStatusPointer->clipammo!=-1) {
		/* We're counting ammo. */
		if (volleyrounds>marineStatusPointer->clipammo) {
			volleyrounds=marineStatusPointer->clipammo;
		}
		marineStatusPointer->clipammo-=volleyrounds;
		LOCALASSERT(marineStatusPointer->clipammo>=0);
	}

	marineStatusPointer->roundsForThisTarget+=volleyrounds;

	/* Now hit the target with volleyrounds bullets. */

	/* relPos and relPos2 are only set above when there's a target, so with none there's no aim to work out. */
	mod = marineStatusPointer->Target ? SpeedRangeMods(&relPos,&relPos2) : 0;

	hitroll=marineStatusPointer->Skill; /* Marine skill... */
	if (marineStatusPointer->Target==Player->ObStrategyBlock) {
		PLAYER_STATUS *playerStatusPtr= (PLAYER_STATUS *) (Player->ObStrategyBlock->SBdataptr);
		LOCALASSERT(playerStatusPtr);
		if ( (AvP.PlayerType==I_Alien)
			||((AvP.PlayerType==I_Predator)&&(playerStatusPtr->cloakOn==1))) {
			/* Vs the player, lighting effects on aliens and cloaked preds. */
			hitroll=MUL_FIXED(hitroll,((CurrentLightAtPlayer>>1)+32767));
		}
	}
	hitroll-=mod;
	hitroll+=marineStatusPointer->My_Weapon->Accuracy;

	/* Here we go... */
	{
		#define SUSTAINMOD (ONE_FIXED>>3)
		int a,hits;

		hits=0;

		for (a=0; a<volleyrounds; a++) {

			int realhitroll;

			if (marineStatusPointer->lastroundhit) {
				realhitroll=hitroll+SUSTAINMOD;
			} else {
				realhitroll=hitroll;
			}

			if (marineStatusPointer->Target) {
				/* A player on another machine can change gun at any moment, and that throws his model away, and the part this points at with it */
				if (marineStatusPointer->Target->I_SBtype==I_BehaviourNetGhost) {
					marineStatusPointer->lasthitsection=NULL;
				}

				if (marineStatusPointer->lasthitsection) {
					/* Verify this section is valid? */
					HMODELCONTROLLER *tctrl=NULL;

					if (marineStatusPointer->Target->SBdptr) {
						tctrl=marineStatusPointer->Target->SBdptr->HModelControlBlock;
					}

					if ((marineStatusPointer->lasthitsection->flags&section_data_notreal)
						|| (marineStatusPointer->lasthitsection->flags&section_data_terminate_here)
						|| ( (tctrl!=NULL)&&(tctrl!=marineStatusPointer->lasthitsection->my_controller)) ) {
						/* Invalid. */
						marineStatusPointer->lasthitsection=NULL;
					}
				}

				if ( (marineStatusPointer->lastroundhit==0)||(marineStatusPointer->lasthitsection==NULL)) {
					marineStatusPointer->lasthitsection=HitLocationRoll(marineStatusPointer->Target,sbPtr);
				}
			}

			if ((FastRandom()&65535)<realhitroll) {
				hits++;
				marineStatusPointer->lastroundhit=1;
			} else {
				marineStatusPointer->lastroundhit=0;
			}

			if (marineStatusPointer->Target==NULL) {
				hits=0;
			}
		}

		/* Handle Damage. */
		{
			VECTORCH attack_dir,rel_pos;
			VECTORCH shotvector;

			shotvector.vx=0;
			shotvector.vy=0;
			shotvector.vz=65535;
			RotateVector(&shotvector,&marineStatusPointer->My_Gunflash_Section->SecMat);

			/* DO DAMAGE TO TARGET HERE */
			#if MARINE_STATE_PRINT
			textprint("Hits = %d\n",hits);
			#endif

			if (hits!=0) {

				int range2;

				GLOBALASSERT(marineStatusPointer->Target);

				rel_pos.vx=marineStatusPointer->Target->DynPtr->Position.vx-sbPtr->DynPtr->Position.vx;
				rel_pos.vy=marineStatusPointer->Target->DynPtr->Position.vy-sbPtr->DynPtr->Position.vy;
				rel_pos.vz=marineStatusPointer->Target->DynPtr->Position.vz-sbPtr->DynPtr->Position.vz;
				range2=Approximate3dMagnitude(&rel_pos);

				if (VerifyHitShot(sbPtr,marineStatusPointer->Target,&marineStatusPointer->My_Gunflash_Section->World_Offset,&shotvector, marineStatusPointer->My_Weapon->Ammo_Type, hits,range2)) {
					/* If 0, hits have been dealt with. */
					GetDirectionOfAttack(marineStatusPointer->Target,&rel_pos,&attack_dir);

					if (marineStatusPointer->lasthitsection) {
						CauseDamageToHModel(marineStatusPointer->lasthitsection->my_controller, marineStatusPointer->Target,&TemplateAmmo[marineStatusPointer->My_Weapon->Ammo_Type].MaxDamage[AvP.Difficulty], ONE_FIXED*hits, marineStatusPointer->lasthitsection,&attack_dir,NULL,0);
					} else {
						CauseDamageToObject(marineStatusPointer->Target,&TemplateAmmo[marineStatusPointer->My_Weapon->Ammo_Type].MaxDamage[AvP.Difficulty], ONE_FIXED*hits,&attack_dir);
					}
				}

			}

			if ((volleyrounds-hits)>0) {
				GLOBALASSERT(marineStatusPointer->My_Gunflash_Section);

				if (marineStatusPointer->Target) {
					ProjectNPCShot(sbPtr, marineStatusPointer->Target, &marineStatusPointer->My_Gunflash_Section->World_Offset,&marineStatusPointer->My_Gunflash_Section->SecMat, marineStatusPointer->My_Weapon->Ammo_Type, (volleyrounds-hits));
				} else {
					/* Like a miss, so it's inaccurate. */
					CastLOSProjectile(sbPtr,&marineStatusPointer->My_Gunflash_Section->World_Offset,&shotvector, marineStatusPointer->My_Weapon->Ammo_Type, volleyrounds,1);
				}
			}

		}

	}

}

// Execute_MNS_DischargeLOSWeapon: Runs a drawn marine firing a rifle that hits by line of sight (the pulse rifle, smartgun and the like). Until his minimum burst is fired, he fires on; after it, if he cannot see his target he stops and asks to wait. With an empty clip he asks to reload; he aims at the target, alerts the squad where it is, and turns to it, stopping fire while he turns. Sometimes (when a roll of MARINE_CHANCEOFGRENADE comes up, standing, beyond MARINE_TOO_CLOSE_TO_GRENADE_FOOL, with a weapon that allows it) he lobs a grenade (LobAGrenade) and asks to approach. Otherwise the round is fired (DischargeLOSWeapon_Core); a marine whose target is dead takes a new one or taunts, and when the firing time runs out he fires again if the target is within MARINE_CLOSE_APPROACH_DISTANCE and asks to approach if not.
static STATE_RETURN_CONDITION Execute_MNS_DischargeLOSWeapon(STRATEGYBLOCK *sbPtr)
{
	MARINE_STATUS_BLOCK *marineStatusPointer;
	VECTORCH orientationDirn,relPos,relPos2;
	int correctlyOrientated,range;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	marineStatusPointer->HModelController.Playing=1;

	#if MARINE_STATE_PRINT
	textprint("Marine firing... ");
	#endif

	/* zero velocity */
	LOCALASSERT(sbPtr->DynPtr);
	sbPtr->DynPtr->LinVelocity.vx = 0;
	sbPtr->DynPtr->LinVelocity.vy = 0;
	sbPtr->DynPtr->LinVelocity.vz = 0;

	/* first of all, validate this state: if the target suddenly becomes cloaked, then
	we should switch immediately to wait state*/
	if (marineStatusPointer->volleySize<marineStatusPointer->My_Weapon->MinimumBurstSize) {
		/* Keep firing! */
	} else {
		if(!MarineCanSeeTarget(sbPtr))
		{
			#if 1
			EndMarineMuzzleFlash(sbPtr);
			#else
			/* ... and remove the gunflash */
			if(marineStatusPointer->myGunFlash)
			{
				RemoveNPCGunFlashEffect(marineStatusPointer->myGunFlash);
				marineStatusPointer->myGunFlash = NULL;
			}

			/* .... and stop the sound */
			if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) {
				Sound_Stop(marineStatusPointer->soundHandle);
				Sound_Play(marineStatusPointer->My_Weapon->EndSound,"d",&(sbPtr->DynPtr->Position));
			}
			#endif

			#if MARINE_STATE_PRINT
			textprint("Returning no target.\n");
			#endif
			marineStatusPointer->lastroundhit=0;
			marineStatusPointer->lasthitsection=NULL;
			return(SRC_Request_Wait);
		}
	}

	if (marineStatusPointer->clipammo==0) {
		/* Reload here. */
		EndMarineMuzzleFlash(sbPtr);
		return(SRC_Request_Reload);
	}


	if (marineStatusPointer->Target) {
		GLOBALASSERT(marineStatusPointer->Target);
		NPCGetTargetPosition(&(marineStatusPointer->weaponTarget),marineStatusPointer->Target);
		/* Fix weapon target! */
		if (marineStatusPointer->My_Weapon->TargetCallibrationShift) {
			marineStatusPointer->weaponTarget.vx-=MUL_FIXED(sbPtr->DynPtr->OrientMat.mat11,
				marineStatusPointer->My_Weapon->TargetCallibrationShift);
			marineStatusPointer->weaponTarget.vy-=MUL_FIXED(sbPtr->DynPtr->OrientMat.mat12,
				marineStatusPointer->My_Weapon->TargetCallibrationShift);
			marineStatusPointer->weaponTarget.vz-=MUL_FIXED(sbPtr->DynPtr->OrientMat.mat13,
				marineStatusPointer->My_Weapon->TargetCallibrationShift);
		}

		/* Here we must have a target.  Renew suspicion for new arrivals. */
		if (NpcSquad.Squad_Suspicion==0) {
			PointAlert(2,&marineStatusPointer->weaponTarget);
		}
	}
	/* Otherwise, stay facing the same way. */

	/* orientate to firing point first */
	orientationDirn.vx =  marineStatusPointer->weaponTarget.vx - sbPtr->DynPtr->Position.vx;
	orientationDirn.vy = 0;
	orientationDirn.vz = marineStatusPointer->weaponTarget.vz - sbPtr->DynPtr->Position.vz;
	correctlyOrientated = NPCOrientateToVector(sbPtr, &orientationDirn,NPC_TURNRATE,NULL);

	/* I have a cunning plan... */
	{
		DELTA_CONTROLLER *delta;

		delta=Get_Delta_Sequence(&marineStatusPointer->HModelController,"HitDelta");
		if (delta) {
			if (!(DeltaAnimation_IsFinished(delta))) {
				correctlyOrientated=0;
			}
		}
	}
	/* I have another cunning plan... */
	if ((marineStatusPointer->volleySize>0)&&
		(marineStatusPointer->volleySize<marineStatusPointer->My_Weapon->MinimumBurstSize)) {
		correctlyOrientated=1;
	}


	/* we are not correctly orientated to the target: this could happen because we have
	just entered this state, or the target has moved during firing*/
	if((!correctlyOrientated)||(marineStatusPointer->HModelController.Tweening!=Controller_NoTweening)) {

		/* stop visual and audio cues: technically, we're not firing at this moment */
		#if 1
		EndMarineMuzzleFlash(sbPtr);
		#else
		if(marineStatusPointer->myGunFlash)
		{
			RemoveNPCGunFlashEffect(marineStatusPointer->myGunFlash);
			marineStatusPointer->myGunFlash = NULL;
		}

		if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) {
			Sound_Stop(marineStatusPointer->soundHandle);
			Sound_Play(marineStatusPointer->My_Weapon->EndSound,"d",&(sbPtr->DynPtr->Position));
		}
		#endif

		#if MARINE_STATE_PRINT
		textprint("Turning to face.\n");
		#endif
		marineStatusPointer->lastroundhit=0;
		marineStatusPointer->lasthitsection=NULL;
		return(SRC_No_Change);
	}

	if (marineStatusPointer->Target) {
		relPos.vx=(marineStatusPointer->Target->DynPtr->Position.vx)-(sbPtr->DynPtr->Position.vx);
		relPos.vy=(marineStatusPointer->Target->DynPtr->Position.vy)-(sbPtr->DynPtr->Position.vy);
		relPos.vz=(marineStatusPointer->Target->DynPtr->Position.vz)-(sbPtr->DynPtr->Position.vz);

		relPos2.vx=(marineStatusPointer->Target->DynPtr->Position.vx)-(marineStatusPointer->Target->DynPtr->PrevPosition.vx);
		relPos2.vy=(marineStatusPointer->Target->DynPtr->Position.vy)-(marineStatusPointer->Target->DynPtr->PrevPosition.vy);
		relPos2.vz=(marineStatusPointer->Target->DynPtr->Position.vz)-(marineStatusPointer->Target->DynPtr->PrevPosition.vz);

		range=VectorDistance((&marineStatusPointer->Target->DynPtr->Position),(&sbPtr->DynPtr->Position));
	}

	/* Test for grenading! */
	if ((marineStatusPointer->myGunFlash==NULL)&&(marineStatusPointer->stateTimer == MARINE_NEAR_FIRE_TIME)
		&&(marineStatusPointer->Target))
	{

		/* NB don't fire grenades in air ducts */
		if ((FastRandom()&MARINE_CHANCEOFGRENADE) == 0) {
			if (!(marineStatusPointer->IAmCrouched)) {
				if (range > MARINE_TOO_CLOSE_TO_GRENADE_FOOL) {
					if (marineStatusPointer->My_Weapon->EnableGrenades) {

						GLOBALASSERT(marineStatusPointer->Target);
						NPCGetTargetPosition(&(marineStatusPointer->weaponTarget),marineStatusPointer->Target);
						LobAGrenade(sbPtr);
						marineStatusPointer->stateTimer = MARINE_NEAR_TIMEBETWEENFIRING;
						marineStatusPointer->volleySize = 0;


						#if MARINE_STATE_PRINT
						textprint("fired a grenade.\n");
						#endif

						return(SRC_Request_Approach);
					}
				}
			}
		}
	}

	DischargeLOSWeapon_Core(sbPtr);

	if (marineStatusPointer->Target==NULL) {
		/* Getting out of here! */
		return(SRC_No_Change);
	}

	/* Did we get him? */
	if ((NPC_IsDead(marineStatusPointer->Target))
		&&(marineStatusPointer->volleySize>=marineStatusPointer->My_Weapon->MinimumBurstSize)) {
		if (MarineRetreatsInTheFaceOfDanger(sbPtr)) {
			if (Marine_GetNewTarget(&sbPtr->DynPtr->Position,sbPtr)==NULL) {
				/* Huzzah! */
				#if 1
				EndMarineMuzzleFlash(sbPtr);
				#else
				if(marineStatusPointer->myGunFlash)
				{
					RemoveNPCGunFlashEffect(marineStatusPointer->myGunFlash);
					marineStatusPointer->myGunFlash = NULL;
				}
				if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) {
					Sound_Stop(marineStatusPointer->soundHandle);
					Sound_Play(marineStatusPointer->My_Weapon->EndSound,"d",&(sbPtr->DynPtr->Position));
				}
				#endif
				marineStatusPointer->lastroundhit=0;
				marineStatusPointer->lasthitsection=NULL;
				return(SRC_Request_Taunt);
			}
		}
	}

	if(marineStatusPointer->stateTimer > 0)	{
		#if MARINE_STATE_PRINT
		textprint("Returning continue at range %d.\n",range);
		#endif
		return(SRC_No_Change);
	}

	if(range < MARINE_CLOSE_APPROACH_DISTANCE)
	{
		/* renew firing, as we are still too close to approach */
		marineStatusPointer->stateTimer = marineStatusPointer->My_Weapon->FiringTime;
		marineStatusPointer->volleySize = 0;
		GLOBALASSERT(marineStatusPointer->Target);
		NPCGetTargetPosition(&(marineStatusPointer->weaponTarget),marineStatusPointer->Target);
		#if MARINE_STATE_PRINT
		textprint("Returning too close renewal at range %d.\n",range);
		#endif
		#if 1
		/* stop visual and audio cues: technically, we're not firing at this moment */
		#if 1
		EndMarineMuzzleFlash(sbPtr);
		#else
		if(marineStatusPointer->myGunFlash)
		{
			RemoveNPCGunFlashEffect(marineStatusPointer->myGunFlash);
			marineStatusPointer->myGunFlash = NULL;
		}

		if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) {
			Sound_Stop(marineStatusPointer->soundHandle);
			Sound_Play(marineStatusPointer->My_Weapon->EndSound,"d",&(sbPtr->DynPtr->Position));
		}
		#endif
		#endif

		if (marineStatusPointer->Android==0) {
			marineStatusPointer->Courage-=(ONE_FIXED>>3);
		}
		return(SRC_Request_Fire);
	}
	else
	{
		/* we are far enough away, so return to approach */

		#if 1
		/* ... and remove the gunflash */
		#if 1
		EndMarineMuzzleFlash(sbPtr);
		#else
		if(marineStatusPointer->myGunFlash)
		{
			RemoveNPCGunFlashEffect(marineStatusPointer->myGunFlash);
			marineStatusPointer->myGunFlash = NULL;
		}
		/* .... and stop the sound */
		if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) {
			Sound_Stop(marineStatusPointer->soundHandle);
			Sound_Play(marineStatusPointer->My_Weapon->EndSound,"d",&(sbPtr->DynPtr->Position));
		}
		#endif
		#endif

		#if MARINE_STATE_PRINT
		textprint("Returning too far termination at range %d.\n",range);
		#endif
		return(SRC_Request_Approach);
	}
	return(SRC_No_Change);
}

// SpeedRangeMods: Gives a number from the speed and the distance of a target (a vector range from the marine and the speed of it), which makes a marine miss more the further the target is and the faster it crosses his line of fire: a quarter of the distance, plus eight times the part of the speed that is across the line of fire (0 when the distance is 0).
int SpeedRangeMods(VECTORCH *range,VECTORCH *speed) {

	int dot,theta,sinthet,rmod;
	int magrange,magspeed;

	/* Should return between 0 and ONE_FIXED... */

	magrange=Approximate3dMagnitude(range);

	/* A target can be standing exactly here, and the sum below divides by this distance. A player on another machine says where he is, so he can be. */
	if (magrange==0) return(0);

	rmod=magrange>>2;

	magspeed=Approximate3dMagnitude(speed);
	dot=DotProduct(range,speed);
	if (dot<0) dot=-dot;
	{
		int ab=MUL_FIXED(magrange,magspeed);
		ab<<=1;

		if (ab==0) dot=0; else dot=DIV_FIXED(dot,ab);

		if (dot>ONE_FIXED) {
			dot=ONE_FIXED;
			/* Well, I suppose it could happen. */
			/* Accuracy errors... */
			LOCALASSERT(dot<=ONE_FIXED);
		}

		theta=ArcCos(dot);
		sinthet=GetSin(theta);

		dot=WideMulNarrowDiv(sinthet,magspeed,magrange);

	}
	dot<<=3;

	return(dot+rmod);

}

// Validate_Target: Says whether target (a strategy block that was kept, with its name in SBname) can still be a marine's target (1) or not (0): it must still be there with that name (it may have been removed and the block used for another), it must not be the player while the player is only observing, and it must not be dead.
int Validate_Target(STRATEGYBLOCK *target,char *SBname) {
	/* General purpose function. */

	if (target==NULL) return(0);

	if (target==Player->ObStrategyBlock) {
		if (Observer) {
			return(0);
		}
	}

	if (!NAME_ISEQUAL(target->SBname,SBname)) {
		return(0);
	} else {
		if (NPC_IsDead(target)) {
			return(0);
		} else {
			return(1);
		}
	}
}

// Validate_Strategy: Says whether target (a strategy block that was kept, with its name in SBname) is still the same one (1) or not (0): it must still be there with that name, and it must not be the player while the player is only observing. A dead one still counts.
int Validate_Strategy(STRATEGYBLOCK *target,char *SBname) {
	/* General purpose function Too. */

	if (target==NULL) return(0);

	if (target==Player->ObStrategyBlock) {
		if (Observer) {
			return(0);
		}
	}

	if (!NAME_ISEQUAL(target->SBname,SBname)) {
		return(0);
	} else {
		return(1);
	}
}

// Marine_TargetFilter: Says whether a marine should make candidate his target (1) or not (0): the player and other players when they are an alien or a predator (not another marine, nor an observer), aliens that are alive and awake, queens, face huggers, predators, xenoborgs, seals and predator-aliens, and the ghosts of players on other machines that are aliens or predators. Another marine is a target only on the ANARCHY setting. In a Hudson run marines take nothing as a target unless the run is a live fight where they may fire.
int Marine_TargetFilter(STRATEGYBLOCK *candidate) {

	// The others in a Hudson run aren't running, so they can't fight back, and a marine would just stand there shooting them.
	// A run set up as a fight has everyone running, and this is what it's for. A watched fight with holdfire=yes is the
	// exception: he's there to be reached, so the alien's way to him can be filmed, and he takes nothing as a target.
	if (HudsonMarineIsOn && (!HudsonWorldIsLive || HudsonMarineHoldsFire)) {
		return(0);
	}

	switch (candidate->I_SBtype) {
		case I_BehaviourMarinePlayer:
		case I_BehaviourAlienPlayer:
		case I_BehaviourPredatorPlayer:
			{
				if (Observer) {
					return(0);
				}

				// In a network game the player on this machine can be waiting to come back, and a marine shouldn't stay after him
				if (AvP.Network != I_No_Network && NPC_IsDead(candidate)) {
					return(0);
				}

				switch(AvP.PlayerType)
				{
					case I_Alien:
					case I_Predator:
						return(1);
						break;
					case I_Marine:
						return(0);
						break;
					default:
						GLOBALASSERT(0);
						return(0);
						break;
				}
				break;
			}
		case I_BehaviourDummy:
			{
				DUMMY_STATUS_BLOCK *dummyStatusPointer;
				dummyStatusPointer = (DUMMY_STATUS_BLOCK *)(candidate->SBdataptr);
			    LOCALASSERT(dummyStatusPointer);
				switch (dummyStatusPointer->PlayerType) {
					case I_Alien:
					case I_Predator:
						return(1);
						break;
					case I_Marine:
						return(0);
						break;
					default:
						GLOBALASSERT(0);
						return(0);
						break;
				}
				break;
			}
		case I_BehaviourAlien:
			{
				ALIEN_STATUS_BLOCK *alienStatusPointer;
				LOCALASSERT(candidate);
				LOCALASSERT(candidate->DynPtr);

				alienStatusPointer=(ALIEN_STATUS_BLOCK *)(candidate->SBdataptr);

				if (NPC_IsDead(candidate)) {
					return(0);
				} else {
					if ((alienStatusPointer->BehaviourState==ABS_Dormant)||
						(alienStatusPointer->BehaviourState==ABS_Awakening)) {
						return(0);
					} else {
						return(1);
					}
				}
				break;
			}
		case I_BehaviourQueenAlien:
		case I_BehaviourFaceHugger:
		case I_BehaviourPredator:
		case I_BehaviourXenoborg:
		case I_BehaviourSeal:
		case I_BehaviourPredatorAlien:
			/* Valid. */
			return(1);
			break;
		case I_BehaviourMarine:
			#if ANARCHY
			return(1);
			#else
			return(0);
			#endif
			break;
		case I_BehaviourNetGhost:
			{
				NETGHOSTDATABLOCK *dataptr = static_cast<NETGHOSTDATABLOCK*>(candidate->SBdataptr);
				// A player on another machine goes by his own species, as the player on this one does above.
				// A dead one's ghost has already turned into a corpse, so it isn't one of these.
				switch (dataptr->type) {
					case I_BehaviourAlienPlayer:
					case I_BehaviourPredatorPlayer:
						return(1);
						break;
					case I_BehaviourMarinePlayer:
						return(0);
						break;
					default:
						return(0);
						break;
				}
			}
			break;
		default:
			return(0);
			break;
	}
}

// Marine_GetNewTarget: Picks a new target for a marine at marinepos: of the creatures that pass the filter (Marine_TargetFilter) and are in front of him, the nearest he can see (a drawn one he can see, MarineCanSeeObject, or one in a module he can see into, IsModuleVisibleFromModule). One that shows on his motion tracker, when it is scanning, makes him suspicious and the tracker wheeps, though it is not a target. He alerts the squad where the target is (level 2) or where a blip was (level 1), and may be startled with a sound. It gives the target, or 0.
STRATEGYBLOCK *Marine_GetNewTarget(VECTORCH *marinepos, STRATEGYBLOCK *me)
{
	int neardist, newblip;
	STRATEGYBLOCK *nearest;
	#if 1
	int a;
	STRATEGYBLOCK *candidate;
	#endif
	MODULE *dmod;
	MARINE_STATUS_BLOCK *marineStatusPointer;
	int dist;
	VECTORCH offset;

	LOCALASSERT(me);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(me->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	dmod=ModuleFromPosition(marinepos,playerPherModule);

	LOCALASSERT(dmod);

	nearest=NULL;
	neardist=ONE_FIXED;
	newblip=0;

	for (a=0; a<NumActiveStBlocks; a++) {
		candidate=ActiveStBlockList[a];

		if (candidate!=me) {
			if (candidate->DynPtr) {
				/* Arc reject. */
				MATRIXCH WtoL;

				offset.vx=marinepos->vx-candidate->DynPtr->Position.vx;
				offset.vy=marinepos->vy-candidate->DynPtr->Position.vy;
				offset.vz=marinepos->vz-candidate->DynPtr->Position.vz;

				WtoL=me->DynPtr->OrientMat;
				TransposeMatrixCH(&WtoL);
				RotateVector(&offset,&WtoL);

				if (offset.vz<=0) {

					/* It'll wheep, anyway. */
					if (marineStatusPointer->mtracker_timer==0) {
						if (ObjectShouldAppearOnMotionTracker(candidate)) {

							dist=Approximate3dMagnitude(&offset);
							if (dist<MOTIONTRACKER_RANGE) {
								tracker_noise=2;
							}
						}
					}

					if (Marine_TargetFilter(candidate)) {

						dist=Approximate3dMagnitude(&offset);

						if (dist<neardist) {
							/* Check visibility? */
							if ((candidate->SBdptr)&&(me->SBdptr)) {
								/* Near case. */
								if ((!NPC_IsDead(candidate))
									||(candidate->I_SBtype==I_BehaviourMarinePlayer)
									||(candidate->I_SBtype==I_BehaviourDummy)) {
									if ((MarineCanSeeObject(me,candidate))) {
										nearest=candidate;
										neardist=dist;
									}
								}
							} else {
								if ((!NPC_IsDead(candidate))
									||(candidate->I_SBtype==I_BehaviourMarinePlayer)
									||(candidate->I_SBtype==I_BehaviourDummy)) {
									if ((IsModuleVisibleFromModule(dmod,candidate->containingModule))) {
										nearest=candidate;
										neardist=dist;
									}
								}
							}

							if (marineStatusPointer->mtracker_timer==0) {
								/* Hey, the tracker's on. */
								if (dist<MOTIONTRACKER_RANGE) {
									if (ObjectShouldAppearOnMotionTracker(candidate)) {
										newblip=1;
										marineStatusPointer->suspect_point=candidate->DynPtr->Position;
										/* Set this to zero when you get a *new* suspicion. */
										marineStatusPointer->previous_suspicion=0;
										marineStatusPointer->using_squad_suspicion=0;
									}
								}
							}
						}
					}
				}
			}
		}
	}

	if (nearest==NULL) {
		if (newblip) {
			marineStatusPointer->suspicious=MARINE_PARANOIA_TIME;
			tracker_noise=2;
			PointAlert(1,&marineStatusPointer->suspect_point);
		}
	} else {
		PointAlert(2,&nearest->DynPtr->Position);
	}

	if (nearest) {
		/* Must have seen them. */
		marineStatusPointer->roundsForThisTarget=0;
		marineStatusPointer->sawlastframe=1;

		if (((marineStatusPointer->suspicious==0)&&((FastRandom()&65535)<16384))
			||(neardist<((FastRandom()&4095)+1000))) {
			/* Exhibit suprise? */
			Marine_SurpriseSound(me);
		}
	}

	return(nearest);

}

// FakeTrackerWheepGenerator: Lets a marine's motion tracker wheep, when its scan comes round, if any creature in front of him that shows on a tracker is within MOTIONTRACKER_RANGE, though it is not his target.
void FakeTrackerWheepGenerator(VECTORCH *marinepos, STRATEGYBLOCK *me) {

	int a,dist;
	STRATEGYBLOCK *candidate;
	MARINE_STATUS_BLOCK *marineStatusPointer;
	VECTORCH offset;

	LOCALASSERT(me);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(me->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	if (marineStatusPointer->mtracker_timer==0) {
		for (a=0; a<NumActiveStBlocks; a++) {
			candidate=ActiveStBlockList[a];
			if (candidate!=me) {
				if (candidate->DynPtr) {
					/* Arc reject. */
					MATRIXCH WtoL;

					offset.vx=marinepos->vx-candidate->DynPtr->Position.vx;
					offset.vy=marinepos->vy-candidate->DynPtr->Position.vy;
					offset.vz=marinepos->vz-candidate->DynPtr->Position.vz;

					WtoL=me->DynPtr->OrientMat;
					TransposeMatrixCH(&WtoL);
					RotateVector(&offset,&WtoL);

					if (offset.vz<=0) {
						/* It'll wheep, anyway. */
						if (ObjectShouldAppearOnMotionTracker(candidate)) {
							dist=Approximate3dMagnitude(&offset);
							if (dist<MOTIONTRACKER_RANGE) {
								tracker_noise=2;
							}
						}
					}
				}
			}
		}
	}
}

#if 0
// Execute_MNS_Hunt: Runs a drawn marine that is hunting: he plays his moving animation, approaches if he sees his target and waits if he is not aware of one; otherwise he walks (nearSpeed) to the module on the way to it, and asks for avoidance when he is blocked, damaging an obstacle that can be destroyed. Nothing calls it.
static STATE_RETURN_CONDITION Execute_MNS_Hunt(STRATEGYBLOCK *sbPtr)
{
	MARINE_STATUS_BLOCK *marineStatusPointer;
	DYNAMICSBLOCK *dynPtr;
	VECTORCH velocityDirection = {0,0,0};

	/* Your mission: to advance into the players module, even if near. */

	LOCALASSERT(sbPtr);
	marineStatusPointer=(MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	dynPtr = sbPtr->DynPtr;
	LOCALASSERT(marineStatusPointer);
	LOCALASSERT(dynPtr);

	/* check if we should be crouched or standing up */
	if(marineStatusPointer->IAmCrouched)
	{
		/* curently crouched */
		if(!(MarineShouldBeCrawling(sbPtr)))
		{
			/* should be running*/
			marineStatusPointer->IAmCrouched = 0;
			SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineRun,MRSS_Standard,ONE_FIXED,(ONE_FIXED>>3));
		}
	}
	else
	{
		/* currently standing */
		if(MarineShouldBeCrawling(sbPtr))
		{
			/* should be crawling */
			marineStatusPointer->IAmCrouched = 1;
			SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineCrawl,MCrSS_Standard,ONE_FIXED,(ONE_FIXED>>3));
		}
	}

	/* should we change to approach state? */
	if(MarineCanSeeTarget(sbPtr))
	{
		return(SRC_Request_Approach);
	} else if(!(MarineIsAwareOfTarget(sbPtr))) {
		return(SRC_Request_Wait);
	}

	{
		AIMODULE *targetModule;
		FARENTRYPOINT *thisEp = (FARENTRYPOINT *)0;

		targetModule = FarNPC_GetTargetAIModuleForHunt(sbPtr,0);

		if (targetModule) {
		//	textprint("Target module is %s\n",targetModule->name);
			#if MARINE_STATE_PRINT
			textprint("Target module is... an AI module...\n");
			#endif
		} else {
			#if MARINE_STATE_PRINT
			textprint("Target module is NULL!\n");
			#endif
		}

		if (targetModule==sbPtr->containingModule->m_aimodule) {
			/* Hey, it'll drop through. */
			return(SRC_Request_Approach);
		}

		if (!targetModule) {
			#if 1
			/* Must be sealed off. */
			return(SRC_Request_Wait);
			#else

			LOGDXFMT(("Jules's bug: marine is in %s, player is in %s",sbPtr->containingModule->name,playerPherModule->name));
			GLOBALASSERT(targetModule);
			#endif
		}

		thisEp=GetAIModuleEP(targetModule,sbPtr->containingModule->m_aimodule);
		if (!thisEp) {
			//LOGDXFMT(("This assert is a busted adjacency!\nNo EP between %s and %s.",targetModule->name,sbPtr->containingModule->name));
			LOGDXFMT(("This assert is a busted adjacency!"));
			GLOBALASSERT(thisEp);
		}
		/* If that fired, there's a farped adjacency. */
		GLOBALASSERT(thisEp->alien_only==0);
		/* If that fired, Get...ModuleForHunt went wrong. */

		marineStatusPointer->wanderData.worldPosition=thisEp->position;
		marineStatusPointer->wanderData.worldPosition.vx+=targetModule->m_world.vx;
		marineStatusPointer->wanderData.worldPosition.vy+=targetModule->m_world.vy;
		marineStatusPointer->wanderData.worldPosition.vz+=targetModule->m_world.vz;

	}

	/* ok: should have a current target at this stage... */
	NPCGetMovementDirection(sbPtr, &velocityDirection, &(marineStatusPointer->wanderData.worldPosition),&marineStatusPointer->waypointManager);
	NPCSetVelocity(sbPtr, &velocityDirection, marineStatusPointer->nearSpeed);

	/* test here for impeding collisions, and not being able to reach target... */
	#if ALL_NEW_AVOIDANCE
	{
		if (New_NPC_IsObstructed(sbPtr,&marineStatusPointer->avoidanceManager)) {
			/* Go to all new avoidance. */
			return(SRC_Request_Avoidance);
		}
	}
	#else
	{
		STRATEGYBLOCK *destructableObject = NULL;

		NPC_IsObstructed(sbPtr,&(marineStatusPointer->moveData),&marineStatusPointer->obstruction,&destructableObject);
		if((marineStatusPointer->obstruction.environment)||(marineStatusPointer->obstruction.otherCharacter))
		{
			return(SRC_Request_Avoidance);
		}
		if(marineStatusPointer->obstruction.destructableObject)
		{
			LOCALASSERT(destructableObject);
			CauseDamageToObject(destructableObject,&TemplateAmmo[AMMO_NPC_OBSTACLE_CLEAR].MaxDamage[AvP.Difficulty], ONE_FIXED,NULL);
		}
	}

	if(NPC_CannotReachTarget(&(marineStatusPointer->moveData), &(marineStatusPointer->wanderData.worldPosition), &velocityDirection))
	{
		/* go to avoidance */
		/* no sequence change required */

		marineStatusPointer->obstruction.environment=1;
		marineStatusPointer->obstruction.destructableObject=0;
		marineStatusPointer->obstruction.otherCharacter=0;
		marineStatusPointer->obstruction.anySingleObstruction=0;

		return(SRC_Request_Avoidance);
	}
	#endif

	return(SRC_No_Change);
}
#endif

// Execute_MNS_Respond: Runs a drawn marine that is answering an alert: he plays his moving animation; approaches if he is aware of a target, or when he has arrived in the alert zone (the alert is then deprioritised); waits if there is no way there; otherwise he walks (nearSpeed) to the module on the way to the alert, asking for avoidance when he is blocked and damaging an obstacle that can be destroyed.
static STATE_RETURN_CONDITION Execute_MNS_Respond(STRATEGYBLOCK *sbPtr)
{
	MARINE_STATUS_BLOCK *marineStatusPointer;
	DYNAMICSBLOCK *dynPtr;
	VECTORCH velocityDirection = {0,0,0};

	/* Your mission: to advance into the alert zone, even if near. */

	LOCALASSERT(sbPtr);
	marineStatusPointer=(MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	dynPtr = sbPtr->DynPtr;
	LOCALASSERT(marineStatusPointer);
	LOCALASSERT(dynPtr);

	#if 0
	/* check if we should be crouched or standing up */
	if(marineStatusPointer->IAmCrouched)
	{
		/* curently crouched */
		if(!(MarineShouldBeCrawling(sbPtr)))
		{
			/* should be running*/
			marineStatusPointer->IAmCrouched = 0;
			SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineRun,MRSS_Standard,ONE_FIXED,(ONE_FIXED>>3));
		}
	}
	else
	{
		/* currently standing */
		if(MarineShouldBeCrawling(sbPtr))
		{
			/* should be crawling */
			marineStatusPointer->IAmCrouched = 1;
			SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineCrawl,MCrSS_Standard,ONE_FIXED,(ONE_FIXED>>3));
		}
	}
	#else
	HandleMovingAnimations(sbPtr);
	#endif

	/* should we change to approach state? */
	if((MarineIsAwareOfTarget(sbPtr))) {
		return(SRC_Request_Approach);
	}
	/* If we've picked up a new target, go for it. */

	if (sbPtr->containingModule->m_aimodule==NpcSquad.alertZone) {
		/* We're here! */
		DeprioritiseAlert(sbPtr->containingModule->m_aimodule);
		/* Hey, if it's real, there'll be a new one soon enough. */
		return(SRC_Request_Approach);
	}

	{
		AIMODULE *targetModule;
		FARENTRYPOINT *thisEp = (FARENTRYPOINT *)0;

		targetModule = FarNPC_GetTargetAIModuleForMarineRespond(sbPtr);

		if (targetModule) {
		//	textprint("Target module is %s\n",targetModule->name);
			#if MARINE_STATE_PRINT
			textprint("Target module is... an AI module...\n");
			#endif
		} else {
			#if MARINE_STATE_PRINT
			textprint("Target module is NULL!\n");
			#endif
		}

		if (targetModule==sbPtr->containingModule->m_aimodule) {
			/* Looks like we've arrived. */
			/* Hey, it'll drop through. */
			return(SRC_Request_Approach);
		}

		if (!targetModule) {
			#if 1
			/* Must be sealed off. */
			return(SRC_Request_Wait);
			#else

			LOGDXFMT(("Jules's bug: marine is in %s, player is in %s",sbPtr->containingModule->name,playerPherModule->name));
			GLOBALASSERT(targetModule);
			#endif
		}

		thisEp=GetAIModuleEP(targetModule,sbPtr->containingModule->m_aimodule);
		if (!thisEp) {
			//LOGDXFMT(("This assert is a busted adjacency!\nNo EP between %s and %s.",targetModule->name,sbPtr->containingModule->name));
			LOGDXFMT(("This assert is a busted adjacency!"));
			GLOBALASSERT(thisEp);
		}
		/* If that fired, there's a farped adjacency. */
		GLOBALASSERT(thisEp->alien_only==0);
		/* If that fired, GetNextModuleForLink went wrong. */

		marineStatusPointer->wanderData.worldPosition=thisEp->position;
		marineStatusPointer->wanderData.worldPosition.vx+=targetModule->m_world.vx;
		marineStatusPointer->wanderData.worldPosition.vy+=targetModule->m_world.vy;
		marineStatusPointer->wanderData.worldPosition.vz+=targetModule->m_world.vz;

	}

	/* ok: should have a current target at this stage... */
	NPCGetMovementDirection(sbPtr, &velocityDirection, &(marineStatusPointer->wanderData.worldPosition),&marineStatusPointer->waypointManager);
	NPCSetVelocity(sbPtr, &velocityDirection, marineStatusPointer->nearSpeed);

	/* test here for impeding collisions, and not being able to reach target... */
	#if ALL_NEW_AVOIDANCE
	{
		if (New_NPC_IsObstructed(sbPtr,&marineStatusPointer->avoidanceManager)) {
			/* Go to all new avoidance. */
			return(SRC_Request_Avoidance);
		}
	}
	#else
	{
		STRATEGYBLOCK *destructableObject = NULL;

		NPC_IsObstructed(sbPtr,&(marineStatusPointer->moveData),&marineStatusPointer->obstruction,&destructableObject);
		if((marineStatusPointer->obstruction.environment)||(marineStatusPointer->obstruction.otherCharacter))
		{
			return(SRC_Request_Avoidance);
		}
		if(marineStatusPointer->obstruction.destructableObject)
		{
			LOCALASSERT(destructableObject);
			CauseDamageToObject(destructableObject,&TemplateAmmo[AMMO_NPC_OBSTACLE_CLEAR].MaxDamage[AvP.Difficulty], ONE_FIXED,NULL);
		}
	}

	if(NPC_CannotReachTarget(&(marineStatusPointer->moveData), &(marineStatusPointer->wanderData.worldPosition), &velocityDirection))
	{
		/* go to avoidance */
		/* no sequence change required */

		marineStatusPointer->obstruction.environment=1;
		marineStatusPointer->obstruction.destructableObject=0;
		marineStatusPointer->obstruction.otherCharacter=0;
		marineStatusPointer->obstruction.anySingleObstruction=0;

		return(SRC_Request_Avoidance);
	}
	#endif

	return(SRC_No_Change);
}

// MarineRetreatsInTheFaceOfDanger: Says (1) or not (0) whether a marine loses his nerve: never an android, and, for a marine with any mission but running about on fire, when a roll against his courage beats it (the less courage, the more often).
static int MarineRetreatsInTheFaceOfDanger(STRATEGYBLOCK *sbPtr)
{
	MARINE_STATUS_BLOCK *marineStatusPointer;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	/* This depends on mission, armament, and whether he's cornered. */

	if (marineStatusPointer->Android) {
		return(0);
	}

	switch (marineStatusPointer->Mission) {
		case MM_NonCom:
			#if 0
			/* Err... runferrit! */
			return(1);
			break;
			#endif
		case MM_Guard:
		case MM_Wander:
		case MM_Wait_Then_Wander:
		case MM_LocalGuard:
		case MM_Pathfinder:
			{
				if ((FastRandom()&65535)>marineStatusPointer->Courage) {
					return(1);
				} else {
					return(0);
				}
				break;
			}
		default:
			return(0);
			break;
	}

	return(0);
}

// Execute_MNS_Retreat: Runs a drawn marine that is running away: he plays his moving animation; the module he fears is the one of his target, and he runs (nearSpeed) to a module away from it (General_GetAIModuleForRetreat), but not in the direction of the target; he asks to panic fire when there is nowhere to run, or the target is in his way, and to wait when there is no target; he screams in panic now and then; and a blocked way asks for avoidance and damages an obstacle that can be destroyed.
static STATE_RETURN_CONDITION Execute_MNS_Retreat(STRATEGYBLOCK *sbPtr)
{
	MARINE_STATUS_BLOCK *marineStatusPointer;
	DYNAMICSBLOCK *dynPtr;
	VECTORCH velocityDirection = {0,0,0};
	AIMODULE *old_fearmod;

	/* Your mission: to advance out of trouble, even if near. */

	LOCALASSERT(sbPtr);
	marineStatusPointer=(MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	dynPtr = sbPtr->DynPtr;
	LOCALASSERT(marineStatusPointer);
	LOCALASSERT(dynPtr);

	old_fearmod=marineStatusPointer->fearmodule;

	/* From where am I running? */
	if(MarineIsAwareOfTarget(sbPtr)) {
		marineStatusPointer->fearmodule=marineStatusPointer->Target->containingModule->m_aimodule;
	} else if (marineStatusPointer->fearmodule==NULL) {
		marineStatusPointer->fearmodule=sbPtr->containingModule->m_aimodule;

		if (TERROR_MODE) {
			/* Better correct... */
			marineStatusPointer->fearmodule=Player->ObStrategyBlock->containingModule->m_aimodule;
		}
	}

	if (marineStatusPointer->fearmodule!=old_fearmod) {
		marineStatusPointer->destinationmodule = General_GetAIModuleForRetreat(sbPtr,marineStatusPointer->fearmodule,5);
	}

	{
		AIMODULE *targetModule;
		FARENTRYPOINT *thisEp = (FARENTRYPOINT *)0;

		targetModule = GetNextModuleForLink(sbPtr->containingModule->m_aimodule,marineStatusPointer->destinationmodule,6,0);

		#if 0
		if (targetModule) {
			//textprint("Target module is %s\n",targetModule->name);
			#if MARINE_STATE_PRINT
			textprint("Target AI module found.\n");
			#endif
		} else {
			#if MARINE_STATE_PRINT
			textprint("Target module is NULL!\n");
			#endif
			return(SRC_Request_Wait);
		}
		#endif

		if ((targetModule==sbPtr->containingModule->m_aimodule)
			|| (targetModule==NULL)) {
			/* There's no-where to run! */
			if (marineStatusPointer->Target) {
				return(SRC_Request_PanicFire);
			} else {
				return(SRC_Request_Wait);
			}
		}

		GLOBALASSERT(targetModule);

		thisEp=GetAIModuleEP(targetModule,sbPtr->containingModule->m_aimodule);
		if (!thisEp) {
			//LOGDXFMT(("This assert is a busted adjacency!\nNo EP between %s and %s.",targetModule->name,sbPtr->containingModule->name));
			LOGDXFMT(("This assert is a busted adjacency!"));
			GLOBALASSERT(thisEp);
		}
		/* If that fired, there's a farped adjacency. */
		GLOBALASSERT(thisEp->alien_only==0);
		/* If that fired, GetNextModuleForLink went wrong. */

		marineStatusPointer->wanderData.worldPosition=thisEp->position;
		marineStatusPointer->wanderData.worldPosition.vx+=targetModule->m_world.vx;
		marineStatusPointer->wanderData.worldPosition.vy+=targetModule->m_world.vy;
		marineStatusPointer->wanderData.worldPosition.vz+=targetModule->m_world.vz;

	}

	/* Ok: should have a current target at this stage... */
	NPCGetMovementDirection(sbPtr, &velocityDirection, &(marineStatusPointer->wanderData.worldPosition),&marineStatusPointer->waypointManager);
	if (marineStatusPointer->Target) {
		int dp;
		VECTORCH vectotarget;
		/* Are we running in a stupid direction? */
		vectotarget.vx=marineStatusPointer->Target->DynPtr->Position.vx-sbPtr->DynPtr->Position.vx;
		vectotarget.vy=marineStatusPointer->Target->DynPtr->Position.vy-sbPtr->DynPtr->Position.vy;
		vectotarget.vz=marineStatusPointer->Target->DynPtr->Position.vz-sbPtr->DynPtr->Position.vz;
		Normalise(&vectotarget);

		dp=DotProduct(&vectotarget,&velocityDirection);

		if (dp>55000) {
			/* Argh!  He's in the way! */
			return(SRC_Request_PanicFire);
		}
	}
	NPCSetVelocity(sbPtr, &velocityDirection, marineStatusPointer->nearSpeed);

	HandleMovingAnimations(sbPtr);
	/* ...so we must be here for the duration. */

	/* Scream handling. */
	if (marineStatusPointer->soundHandle2==SOUND_NOACTIVEINDEX) {
		if (marineStatusPointer->incidentFlag) {
			if (Marine_HasHisMouthOpen(sbPtr)) {
				if (marineStatusPointer->My_Weapon->id==MNPCW_MUnarmed) {
					Marine_PanicScream(sbPtr);
				}
			}
		}
	}

	/* test here for impeding collisions, and not being able to reach target... */
	#if ALL_NEW_AVOIDANCE
	{
		if (New_NPC_IsObstructed(sbPtr,&marineStatusPointer->avoidanceManager)) {
			/* Go to all new avoidance. */
			return(SRC_Request_Avoidance);
		}
	}
	#else
	{
		STRATEGYBLOCK *destructableObject = NULL;

		NPC_IsObstructed(sbPtr,&(marineStatusPointer->moveData),&marineStatusPointer->obstruction,&destructableObject);
		if((marineStatusPointer->obstruction.environment)||(marineStatusPointer->obstruction.otherCharacter))
		{
			return(SRC_Request_Avoidance);
		}
		if(marineStatusPointer->obstruction.destructableObject)
		{
			LOCALASSERT(destructableObject);
			CauseDamageToObject(destructableObject,&TemplateAmmo[AMMO_NPC_OBSTACLE_CLEAR].MaxDamage[AvP.Difficulty], ONE_FIXED,NULL);
		}
	}

	#if 1
	if(NPC_CannotReachTarget(&(marineStatusPointer->moveData), &(marineStatusPointer->wanderData.worldPosition), &velocityDirection))
	{
		/* go to avoidance */
		/* no sequence change required */

		marineStatusPointer->obstruction.environment=1;
		marineStatusPointer->obstruction.destructableObject=0;
		marineStatusPointer->obstruction.otherCharacter=0;
		marineStatusPointer->obstruction.anySingleObstruction=0;

		return(SRC_Request_Avoidance);
	}
	#endif
	#endif

	return(SRC_No_Change);
}

// Execute_MNS_DischargeShotgun: Runs a drawn marine firing a shotgun, in two stages (internalState): he turns to the target and, when he can see it, fires a shot, which is one round from each of the pellet directions of ShotgunBlast (CastLOSProjectile), with the clip count down by 1; when the shot is over and its animation has finished, he asks to pump the action. With an empty clip he asks to reload, and without a view of the target he stops and asks to wait.
static STATE_RETURN_CONDITION Execute_MNS_DischargeShotgun(STRATEGYBLOCK *sbPtr)
{
	MARINE_STATUS_BLOCK *marineStatusPointer;
	VECTORCH orientationDirn,relPos,relPos2;
	int correctlyOrientated,range;
	int hitroll;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	/* zero velocity */
	LOCALASSERT(sbPtr->DynPtr);
	sbPtr->DynPtr->LinVelocity.vx = 0;
	sbPtr->DynPtr->LinVelocity.vy = 0;
	sbPtr->DynPtr->LinVelocity.vz = 0;

	#if MARINE_STATE_PRINT
	textprint("Firing shotgun... ");
	#endif

	/* first of all, validate this state: if the target suddenly becomes cloaked, then
	we should switch immediately to wait state.*/

	if(!MarineCanSeeTarget(sbPtr))
	{

		/* Remove the gunflash */
		if(marineStatusPointer->myGunFlash)
		{
			RemoveNPCGunFlashEffect(marineStatusPointer->myGunFlash);
			marineStatusPointer->myGunFlash = NULL;
		}
		/* .... and stop the sound */
		if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) {
			Sound_Stop(marineStatusPointer->soundHandle);
			Sound_Play(marineStatusPointer->My_Weapon->EndSound,"d",&(sbPtr->DynPtr->Position));
		}
		return(SRC_Request_Wait);
	}

	if (marineStatusPointer->clipammo==0) {
		return(SRC_Request_Reload);
	}

	/* Here we must have a target.  Renew suspicion for new arrivals. */
	if (NpcSquad.Squad_Suspicion==0) {
		PointAlert(2,&marineStatusPointer->weaponTarget);
	}

	/* Deal with tweening part. */
	if (marineStatusPointer->internalState) {
		if (marineStatusPointer->HModelController.Tweening==Controller_NoTweening) {
			marineStatusPointer->HModelController.Playing=0;
			marineStatusPointer->HModelController.sequence_timer=0;
			marineStatusPointer->internalState=0;
		}
		return(SRC_No_Change);
	}

	if (marineStatusPointer->HModelController.Playing==0) {

		/* Only terminate if you haven't fired yet... */
		if(!MarineCanSeeTarget(sbPtr))
		{

			/* ... and remove the gunflash */
			if(marineStatusPointer->myGunFlash)
			{
				RemoveNPCGunFlashEffect(marineStatusPointer->myGunFlash);
				marineStatusPointer->myGunFlash = NULL;
			}

			/* .... and stop the sound */
			if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) {
				Sound_Stop(marineStatusPointer->soundHandle);
				Sound_Play(marineStatusPointer->My_Weapon->EndSound,"d",&(sbPtr->DynPtr->Position));
			}

			#if MARINE_STATE_PRINT
			textprint("Returning no target.\n");
			#endif
			return(SRC_Request_Wait);
		}

		GLOBALASSERT(marineStatusPointer->Target);
		NPCGetTargetPosition(&(marineStatusPointer->weaponTarget),marineStatusPointer->Target);
		/* Fix weapon target! */
		if (marineStatusPointer->My_Weapon->TargetCallibrationShift) {
			marineStatusPointer->weaponTarget.vx-=MUL_FIXED(sbPtr->DynPtr->OrientMat.mat11,
				marineStatusPointer->My_Weapon->TargetCallibrationShift);
			marineStatusPointer->weaponTarget.vy-=MUL_FIXED(sbPtr->DynPtr->OrientMat.mat12,
				marineStatusPointer->My_Weapon->TargetCallibrationShift);
			marineStatusPointer->weaponTarget.vz-=MUL_FIXED(sbPtr->DynPtr->OrientMat.mat13,
				marineStatusPointer->My_Weapon->TargetCallibrationShift);
		}

		/* orientate to firing point first */
		orientationDirn.vx =  marineStatusPointer->weaponTarget.vx - sbPtr->DynPtr->Position.vx;
		orientationDirn.vy = 0;
		orientationDirn.vz = marineStatusPointer->weaponTarget.vz - sbPtr->DynPtr->Position.vz;
		correctlyOrientated = NPCOrientateToVector(sbPtr, &orientationDirn,NPC_TURNRATE,NULL);

		/* we are not correctly orientated to the target: this could happen because we have
		just entered this state, or the target has moved during firing*/
		if((!correctlyOrientated)||(marineStatusPointer->HModelController.Tweening!=Controller_NoTweening)) {

			/* stop visual and audio cues: technically, we're not firing at this moment */
			if(marineStatusPointer->myGunFlash)
			{
				RemoveNPCGunFlashEffect(marineStatusPointer->myGunFlash);
				marineStatusPointer->myGunFlash = NULL;
			}

			if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) {
				Sound_Stop(marineStatusPointer->soundHandle);
				Sound_Play(marineStatusPointer->My_Weapon->EndSound,"d",&(sbPtr->DynPtr->Position));
			}
			#if MARINE_STATE_PRINT
			textprint("Turning to face.\n");
			#endif
			return(SRC_No_Change);
		}

		/* If you are correctly oriented, you can now fire! */

		marineStatusPointer->HModelController.Playing=1;
		marineStatusPointer->HModelController.sequence_timer=0;

		relPos.vx=(marineStatusPointer->Target->DynPtr->Position.vx)-(sbPtr->DynPtr->Position.vx);
		relPos.vy=(marineStatusPointer->Target->DynPtr->Position.vy)-(sbPtr->DynPtr->Position.vy);
		relPos.vz=(marineStatusPointer->Target->DynPtr->Position.vz)-(sbPtr->DynPtr->Position.vz);

		relPos2.vx=(marineStatusPointer->Target->DynPtr->Position.vx)-(marineStatusPointer->Target->DynPtr->PrevPosition.vx);
		relPos2.vy=(marineStatusPointer->Target->DynPtr->Position.vy)-(marineStatusPointer->Target->DynPtr->PrevPosition.vy);
		relPos2.vz=(marineStatusPointer->Target->DynPtr->Position.vz)-(marineStatusPointer->Target->DynPtr->PrevPosition.vz);

		range=VectorDistance((&marineStatusPointer->Target->DynPtr->Position),(&sbPtr->DynPtr->Position));

		/* at this point we are correctly orientated: if we have no gunflash yet,
		and our state timer is set to marine_near_firetime then we have either
		just started firing, or have become dis-orienated between bursts. This is a good
		time to consider firing a grenade... */

		/* look after the gun flash */
		if(marineStatusPointer->myGunFlash) {
			MaintainMarineGunFlash(sbPtr);
		} else {
			CreateMarineGunFlash(sbPtr);
		}

		/* look after the sound */
		if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) Sound_Update3d(marineStatusPointer->soundHandle,&(sbPtr->DynPtr->Position));
		else
		{
			Sound_Play(marineStatusPointer->My_Weapon->StartSound,"d",&(sbPtr->DynPtr->Position));
			Sound_Play(marineStatusPointer->My_Weapon->LoopSound,"del",&(sbPtr->DynPtr->Position),&(marineStatusPointer->soundHandle));
		}

		/* Now hit the target with a shotgun blast. */

		hitroll=0;

		while (ShotgunBlast[hitroll].vz>0) {
			VECTORCH world_vec;

			RotateAndCopyVector(&ShotgunBlast[hitroll],&world_vec,&marineStatusPointer->My_Gunflash_Section->SecMat);
			CastLOSProjectile(sbPtr,&marineStatusPointer->My_Gunflash_Section->World_Offset,&world_vec, marineStatusPointer->My_Weapon->Ammo_Type, 1,0);

			hitroll++;
		}
		if (marineStatusPointer->clipammo>0) {
			marineStatusPointer->clipammo--;
		}

	} else {

		/* Remove the gunflash */
		if(marineStatusPointer->myGunFlash)
		{
			RemoveNPCGunFlashEffect(marineStatusPointer->myGunFlash);
			marineStatusPointer->myGunFlash = NULL;
		}
		/* .... and stop the sound */
		if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) {
			Sound_Stop(marineStatusPointer->soundHandle);
			Sound_Play(marineStatusPointer->My_Weapon->EndSound,"d",&(sbPtr->DynPtr->Position));
		}
	}

	marineStatusPointer->stateTimer -= NormalFrameTime;

	/* You must have fired already. */
	#if 1
	GLOBALASSERT(marineStatusPointer->HModelController.Looped==0);
	if (HModelAnimation_IsFinished(&marineStatusPointer->HModelController)) {
		return(SRC_Request_PumpAction);
	}
	return(SRC_No_Change);
	#else
	if(marineStatusPointer->stateTimer > 0)	{
		#if MARINE_STATE_PRINT
		textprint("Returning continue at range %d.\n",range);
		#endif
		return(SRC_No_Change);
	}

	if(range < MARINE_CLOSE_APPROACH_DISTANCE)
	{
		/* renew firing, as we are still too close to approach */
		marineStatusPointer->stateTimer = marineStatusPointer->My_Weapon->FiringTime;
		marineStatusPointer->volleySize = 0;
		GLOBALASSERT(marineStatusPointer->Target);
		NPCGetTargetPosition(&(marineStatusPointer->weaponTarget),marineStatusPointer->Target);
		#if MARINE_STATE_PRINT
		textprint("Returning too close renewal at range %d.\n",range);
		#endif
		if (marineStatusPointer->Android==0) {
			marineStatusPointer->Courage-=(ONE_FIXED>>3);
		}
		return(SRC_No_Change);
	}
	else
	{
		/* we are far enough away, so return to approach */

		#if MARINE_STATE_PRINT
		textprint("Returning too far termination at range %d.\n",range);
		#endif
		return(SRC_Request_Approach);
	}
	return(SRC_No_Change);
	#endif
}

#define PISTOL_RELOAD_TIME 65536

// Execute_MNS_DischargePistol: Runs a drawn marine firing a pistol: he turns to his target and fires one round at a time, each hit or miss rolled as for the rifle (the damage of a hit goes to a part of the target chosen by the roll), the clip count goes down, and the shot is sent past when it misses (ProjectNPCShot). With an empty clip he asks to reload; without a view of the target he stops and asks to wait; after the first round, or if he loses his nerve, he takes a new target or taunts; when the firing time runs out he asks to approach.
static STATE_RETURN_CONDITION Execute_MNS_DischargePistol(STRATEGYBLOCK *sbPtr)
{
	MARINE_STATUS_BLOCK *marineStatusPointer;
	VECTORCH orientationDirn,relPos,relPos2;
	int correctlyOrientated,range;
	int mod,hitroll;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	LOCALASSERT((marineStatusPointer->My_Weapon->id==MNPCW_MPistol)
		||(marineStatusPointer->My_Weapon->id==MNPCW_PistolMarine)
		||(marineStatusPointer->My_Weapon->id==MNPCW_Android_Pistol_Special));

	/* zero velocity */
	LOCALASSERT(sbPtr->DynPtr);
	sbPtr->DynPtr->LinVelocity.vx = 0;
	sbPtr->DynPtr->LinVelocity.vy = 0;
	sbPtr->DynPtr->LinVelocity.vz = 0;

	if(!MarineCanSeeTarget(sbPtr))
	{
		/* Remove the gunflash */
		if(marineStatusPointer->myGunFlash)
		{
			RemoveNPCGunFlashEffect(marineStatusPointer->myGunFlash);
			marineStatusPointer->myGunFlash = NULL;
		}
		/* .... and stop the sound */
		if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) {
			Sound_Stop(marineStatusPointer->soundHandle);
			Sound_Play(marineStatusPointer->My_Weapon->EndSound,"d",&(sbPtr->DynPtr->Position));
		}
		return(SRC_Request_Wait);
	}

	if (marineStatusPointer->clipammo==0) {
		/* Remove the gunflash */
		if(marineStatusPointer->myGunFlash)
		{
			RemoveNPCGunFlashEffect(marineStatusPointer->myGunFlash);
			marineStatusPointer->myGunFlash = NULL;
		}
		return(SRC_Request_Reload);
	}

	#if MARINE_STATE_PRINT
	textprint("Firing pistol... ");
	#endif

	/* Here we must have a target.  Renew suspicion for new arrivals. */
	if (NpcSquad.Squad_Suspicion==0) {
		PointAlert(2,&marineStatusPointer->weaponTarget);
	}

	relPos.vx=(marineStatusPointer->Target->DynPtr->Position.vx)-(sbPtr->DynPtr->Position.vx);
	relPos.vy=(marineStatusPointer->Target->DynPtr->Position.vy)-(sbPtr->DynPtr->Position.vy);
	relPos.vz=(marineStatusPointer->Target->DynPtr->Position.vz)-(sbPtr->DynPtr->Position.vz);

	relPos2.vx=(marineStatusPointer->Target->DynPtr->Position.vx)-(marineStatusPointer->Target->DynPtr->PrevPosition.vx);
	relPos2.vy=(marineStatusPointer->Target->DynPtr->Position.vy)-(marineStatusPointer->Target->DynPtr->PrevPosition.vy);
	relPos2.vz=(marineStatusPointer->Target->DynPtr->Position.vz)-(marineStatusPointer->Target->DynPtr->PrevPosition.vz);

	range=VectorDistance((&marineStatusPointer->Target->DynPtr->Position),(&sbPtr->DynPtr->Position));

	/* first of all, validate this state: if the target suddenly becomes cloaked, then
	we should switch immediately to wait state.*/

	if ((marineStatusPointer->HModelController.keyframe_flags)
		||(marineStatusPointer->HModelController.Playing==0)) {

		marineStatusPointer->HModelController.Playing=0;
		marineStatusPointer->HModelController.sequence_timer=0;

		/* Only terminate if you haven't fired yet... */
		if(!MarineCanSeeTarget(sbPtr))
		{
			#if 1
			/* ... and remove the gunflash */
			if(marineStatusPointer->myGunFlash)
			{
				RemoveNPCGunFlashEffect(marineStatusPointer->myGunFlash);
				marineStatusPointer->myGunFlash = NULL;
			}
			#endif

			/* .... and stop the sound */
			if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) {
				Sound_Stop(marineStatusPointer->soundHandle);
				Sound_Play(marineStatusPointer->My_Weapon->EndSound,"d",&(sbPtr->DynPtr->Position));
			}

			#if MARINE_STATE_PRINT
			textprint("Returning no target.\n");
			#endif
			return(SRC_Request_Wait);
		}

		GLOBALASSERT(marineStatusPointer->Target);
		NPCGetTargetPosition(&(marineStatusPointer->weaponTarget),marineStatusPointer->Target);
		/* Fix weapon target! */
		if (marineStatusPointer->My_Weapon->TargetCallibrationShift) {
			marineStatusPointer->weaponTarget.vx-=MUL_FIXED(sbPtr->DynPtr->OrientMat.mat11,
				marineStatusPointer->My_Weapon->TargetCallibrationShift);
			marineStatusPointer->weaponTarget.vy-=MUL_FIXED(sbPtr->DynPtr->OrientMat.mat12,
				marineStatusPointer->My_Weapon->TargetCallibrationShift);
			marineStatusPointer->weaponTarget.vz-=MUL_FIXED(sbPtr->DynPtr->OrientMat.mat13,
				marineStatusPointer->My_Weapon->TargetCallibrationShift);
		}

		/* orientate to firing point first */
		orientationDirn.vx =  marineStatusPointer->weaponTarget.vx - sbPtr->DynPtr->Position.vx;
		orientationDirn.vy = 0;
		orientationDirn.vz = marineStatusPointer->weaponTarget.vz - sbPtr->DynPtr->Position.vz;
		correctlyOrientated = NPCOrientateToVector(sbPtr, &orientationDirn,NPC_TURNRATE,NULL);

		/* we are not correctly orientated to the target: this could happen because we have
		just entered this state, or the target has moved during firing*/
		if((!correctlyOrientated)||(marineStatusPointer->HModelController.Tweening==Controller_Tweening)) {

			#if 1
			/* stop visual and audio cues: technically, we're not firing at this moment */
			if(marineStatusPointer->myGunFlash)
			{
				RemoveNPCGunFlashEffect(marineStatusPointer->myGunFlash);
				marineStatusPointer->myGunFlash = NULL;
			}
			#endif
			if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) {
				Sound_Stop(marineStatusPointer->soundHandle);
				Sound_Play(marineStatusPointer->My_Weapon->EndSound,"d",&(sbPtr->DynPtr->Position));
			}
			#if MARINE_STATE_PRINT
			textprint("Turning to face.\n");
			#endif
			return(SRC_No_Change);
		}

		/* If you are correctly oriented, you can now fire! */

		marineStatusPointer->HModelController.Playing=1;
		if (marineStatusPointer->clipammo>0) {
			marineStatusPointer->clipammo--;
		}
		marineStatusPointer->roundsForThisTarget++;

		/* at this point we are correctly orientated: if we have no gunflash yet,
		and our state timer is set to marine_near_firetime then we have either
		just started firing, or have become dis-orienated between bursts. This is a good
		time to consider firing a grenade... */

		#if 1
		/* look after the gun flash */
		if(marineStatusPointer->myGunFlash) MaintainMarineGunFlash(sbPtr);
		else CreateMarineGunFlash(sbPtr);
		#else
		/* KJL 15:50:48 05/01/98 - draw muzzleflash */
		GLOBALASSERT(marineStatusPointer->My_Gunflash_Section);
		{
			VECTORCH direction;

			direction.vx = marineStatusPointer->My_Gunflash_Section->SecMat.mat31;
			direction.vy = marineStatusPointer->My_Gunflash_Section->SecMat.mat32;
			direction.vz = marineStatusPointer->My_Gunflash_Section->SecMat.mat33;

			DrawMuzzleFlash(&marineStatusPointer->My_Gunflash_Section->World_Offset,&direction,MUZZLE_FLASH_AMORPHOUS);
		}
		#endif

		/* look after the sound */
		if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) Sound_Update3d(marineStatusPointer->soundHandle,&(sbPtr->DynPtr->Position));
		else
		{
			Sound_Play(marineStatusPointer->My_Weapon->StartSound,"d",&(sbPtr->DynPtr->Position));
			Sound_Play(marineStatusPointer->My_Weapon->LoopSound,"del",&(sbPtr->DynPtr->Position),&(marineStatusPointer->soundHandle));
		}

		/* Now hit the target with one bullet. */

		mod=SpeedRangeMods(&relPos,&relPos2);

		hitroll=marineStatusPointer->Skill; /* Marine skill... */
		if (marineStatusPointer->Target==Player->ObStrategyBlock) {
			PLAYER_STATUS *playerStatusPtr= (PLAYER_STATUS *) (Player->ObStrategyBlock->SBdataptr);
			LOCALASSERT(playerStatusPtr);
			if ( (AvP.PlayerType==I_Alien)
				||((AvP.PlayerType==I_Predator)&&(playerStatusPtr->cloakOn==1))) {
				/* Vs the player, lighting effects on aliens and cloaked preds. */
				hitroll=MUL_FIXED(hitroll,((CurrentLightAtPlayer>>1)+32767));
			}
		}
		hitroll-=mod;
		hitroll+=marineStatusPointer->My_Weapon->Accuracy;

		{

			/* Handle Damage. */
			if ((FastRandom()&65535)<hitroll) {
				/* DO DAMAGE TO TARGET HERE */

				VECTORCH rel_pos,attack_dir;
				int dist;
				VECTORCH shotvector;

				shotvector.vx=0;
				shotvector.vy=0;
				shotvector.vz=65535;
				RotateVector(&shotvector,&marineStatusPointer->My_Gunflash_Section->SecMat);

				rel_pos.vx=marineStatusPointer->Target->DynPtr->Position.vx-sbPtr->DynPtr->Position.vx;
				rel_pos.vy=marineStatusPointer->Target->DynPtr->Position.vy-sbPtr->DynPtr->Position.vy;
				rel_pos.vz=marineStatusPointer->Target->DynPtr->Position.vz-sbPtr->DynPtr->Position.vz;

				dist=Approximate3dMagnitude(&rel_pos);

				if (VerifyHitShot(sbPtr,marineStatusPointer->Target,&marineStatusPointer->My_Gunflash_Section->World_Offset,&shotvector, marineStatusPointer->My_Weapon->Ammo_Type, 1,dist)) {

					GetDirectionOfAttack(marineStatusPointer->Target,&rel_pos,&attack_dir);
					/* Get hit location? */

					marineStatusPointer->lasthitsection=HitLocationRoll(marineStatusPointer->Target,sbPtr);

					if (marineStatusPointer->lasthitsection) {
						CauseDamageToHModel(marineStatusPointer->lasthitsection->my_controller, marineStatusPointer->Target,&TemplateAmmo[marineStatusPointer->My_Weapon->Ammo_Type].MaxDamage[AvP.Difficulty], ONE_FIXED, marineStatusPointer->lasthitsection,&attack_dir,NULL,0);
					} else {
						CauseDamageToObject(marineStatusPointer->Target,&TemplateAmmo[marineStatusPointer->My_Weapon->Ammo_Type].MaxDamage[AvP.Difficulty], ONE_FIXED,&attack_dir);
					}
				}
			} else {
				GLOBALASSERT(marineStatusPointer->My_Gunflash_Section);
				ProjectNPCShot(sbPtr, marineStatusPointer->Target, &marineStatusPointer->My_Gunflash_Section->World_Offset,&marineStatusPointer->My_Gunflash_Section->SecMat, marineStatusPointer->My_Weapon->Ammo_Type, 1);
			}

			/* Did we get him? */
			if ((NPC_IsDead(marineStatusPointer->Target))&&(marineStatusPointer->My_Weapon->ARealMarine)) {
				/* Only real marines taunt. */
				if ((marineStatusPointer->roundsForThisTarget==1)||(MarineRetreatsInTheFaceOfDanger(sbPtr))) {
					if (Marine_GetNewTarget(&sbPtr->DynPtr->Position,sbPtr)==NULL) {
						/* Huzzah! */
						if(marineStatusPointer->myGunFlash)
						{
							RemoveNPCGunFlashEffect(marineStatusPointer->myGunFlash);
							marineStatusPointer->myGunFlash = NULL;
						}
						if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) {
							Sound_Stop(marineStatusPointer->soundHandle);
							Sound_Play(marineStatusPointer->My_Weapon->EndSound,"d",&(sbPtr->DynPtr->Position));
						}
						marineStatusPointer->lastroundhit=0;
						marineStatusPointer->lasthitsection=NULL;
						return(SRC_Request_Taunt);
					}
				}
			}
		}
	} else {
		/* Remove the gunflash */
		if(marineStatusPointer->myGunFlash)
		{
			RemoveNPCGunFlashEffect(marineStatusPointer->myGunFlash);
			marineStatusPointer->myGunFlash = NULL;
		}
		/* .... and stop the sound */
		if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) {
			Sound_Stop(marineStatusPointer->soundHandle);
			Sound_Play(marineStatusPointer->My_Weapon->EndSound,"d",&(sbPtr->DynPtr->Position));
		}
	}

	marineStatusPointer->stateTimer -= NormalFrameTime;

	/* You must have fired already. */

	if(marineStatusPointer->stateTimer > 0)	{
		#if MARINE_STATE_PRINT
		textprint("Returning continue at range %d.\n",range);
		#endif
		return(SRC_No_Change);
	}

	if ((range < MARINE_CLOSE_APPROACH_DISTANCE)||(marineStatusPointer->Android))
	{
		/* renew firing, as we are still too close to approach */
		marineStatusPointer->stateTimer = marineStatusPointer->My_Weapon->FiringTime;
		marineStatusPointer->volleySize = 0;
		GLOBALASSERT(marineStatusPointer->Target);
		NPCGetTargetPosition(&(marineStatusPointer->weaponTarget),marineStatusPointer->Target);
		#if MARINE_STATE_PRINT
		textprint("Returning too close renewal at range %d.\n",range);
		#endif
		if (marineStatusPointer->Android==0) {
			marineStatusPointer->Courage-=(ONE_FIXED>>3);
		}
		return(SRC_No_Change);
	}
	else
	{
		/* we are far enough away, so return to approach */

		#if MARINE_STATE_PRINT
		textprint("Returning too far termination at range %d.\n",range);
		#endif
		/* Remove the gunflash */
		if(marineStatusPointer->myGunFlash)
		{
			RemoveNPCGunFlashEffect(marineStatusPointer->myGunFlash);
			marineStatusPointer->myGunFlash = NULL;
		}
		return(SRC_Request_Approach);
	}
	return(SRC_No_Change);
}

// Execute_MNS_ThrowMolotov: Runs a drawn civilian with a molotov cocktail: he turns to his target, plays the throwing animation, and at the keyframe throws it (SpawnMolotovCocktail); then he has no weapon, his mission is to do nothing and his model is changed to an unarmed one, and he asks to retreat. Without a view of the target he stops and asks to wait.
static STATE_RETURN_CONDITION Execute_MNS_ThrowMolotov(STRATEGYBLOCK *sbPtr)
{
	MARINE_STATUS_BLOCK *marineStatusPointer;
	VECTORCH orientationDirn;
	int correctlyOrientated;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	/* zero velocity */
	LOCALASSERT(sbPtr->DynPtr);
	sbPtr->DynPtr->LinVelocity.vx = 0;
	sbPtr->DynPtr->LinVelocity.vy = 0;
	sbPtr->DynPtr->LinVelocity.vz = 0;

	/* first of all, validate this state: if the target suddenly becomes cloaked, then
	we should switch immediately to wait state.*/

	if (marineStatusPointer->stateTimer==marineStatusPointer->My_Weapon->FiringTime) {
		marineStatusPointer->HModelController.Playing=0;
		marineStatusPointer->HModelController.sequence_timer=0;
		marineStatusPointer->stateTimer--;
	}

	{
		if (marineStatusPointer->Target) {
			/* Only terminate if you haven't fired yet... */
			if(!MarineCanSeeTarget(sbPtr))
			{

				/* .... and stop the sound */
				if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) {
					Sound_Stop(marineStatusPointer->soundHandle);
					Sound_Play(marineStatusPointer->My_Weapon->EndSound,"d",&(sbPtr->DynPtr->Position));
				}

				#if MARINE_STATE_PRINT
				textprint("Returning no target.\n");
				#endif
				return(SRC_Request_Wait);
			}

			GLOBALASSERT(marineStatusPointer->Target);
			NPCGetTargetPosition(&(marineStatusPointer->weaponTarget),marineStatusPointer->Target);
			/* Fix weapon target! */
			if (marineStatusPointer->My_Weapon->TargetCallibrationShift) {
				marineStatusPointer->weaponTarget.vx-=MUL_FIXED(sbPtr->DynPtr->OrientMat.mat11,
					marineStatusPointer->My_Weapon->TargetCallibrationShift);
				marineStatusPointer->weaponTarget.vy-=MUL_FIXED(sbPtr->DynPtr->OrientMat.mat12,
					marineStatusPointer->My_Weapon->TargetCallibrationShift);
				marineStatusPointer->weaponTarget.vz-=MUL_FIXED(sbPtr->DynPtr->OrientMat.mat13,
					marineStatusPointer->My_Weapon->TargetCallibrationShift);
			}

			/* Here we must have a target.  Renew suspicion for new arrivals. */
			if (NpcSquad.Squad_Suspicion==0) {
				PointAlert(2,&marineStatusPointer->weaponTarget);
			}

		}

		/* orientate to firing point first */
		orientationDirn.vx =  marineStatusPointer->weaponTarget.vx - sbPtr->DynPtr->Position.vx;
		orientationDirn.vy = 0;
		orientationDirn.vz = marineStatusPointer->weaponTarget.vz - sbPtr->DynPtr->Position.vz;
		correctlyOrientated = NPCOrientateToVector(sbPtr, &orientationDirn,NPC_TURNRATE,NULL);

		/* we are not correctly orientated to the target: this could happen because we have
		just entered this state, or the target has moved during firing*/
		if(!correctlyOrientated)
		{
			if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) {
				Sound_Stop(marineStatusPointer->soundHandle);
				Sound_Play(marineStatusPointer->My_Weapon->EndSound,"d",&(sbPtr->DynPtr->Position));
			}
			#if MARINE_STATE_PRINT
			textprint("Turning to face.\n");
			#endif
			return(SRC_No_Change);
		}

		/* If you are correctly oriented, you can now fire! */

		marineStatusPointer->HModelController.Playing=1;

		/* at this point we are correctly orientated: if we have no gunflash yet,
		and our state timer is set to marine_near_firetime then we have either
		just started firing, or have become dis-orienated between bursts. This is a good
		time to consider firing a grenade... */

		/* No muzzle flash. */

		/* look after the sound */
		if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) Sound_Update3d(marineStatusPointer->soundHandle,&(sbPtr->DynPtr->Position));
		else
		{
			Sound_Play(marineStatusPointer->My_Weapon->StartSound,"d",&(sbPtr->DynPtr->Position));
			Sound_Play(marineStatusPointer->My_Weapon->LoopSound,"del",&(sbPtr->DynPtr->Position),&(marineStatusPointer->soundHandle));
		}

		if(marineStatusPointer->My_Gunflash_Section) {

			if (marineStatusPointer->HModelController.keyframe_flags) {

				SECTION *root;
				MARINE_WEAPON_DATA *noncom;

				/* Throw! */
				SpawnMolotovCocktail(marineStatusPointer->My_Gunflash_Section, &sbPtr->DynPtr->OrientMat);
				marineStatusPointer->My_Gunflash_Section=NULL;
				marineStatusPointer->Mission=MM_NonCom;
				/* Turn into a noncom! */

				{
					/* Remove hitdelta, if there is one. */
					DELTA_CONTROLLER *delta;
					delta=Get_Delta_Sequence(&marineStatusPointer->HModelController,"HitDelta");
					if (delta) {
						Remove_Delta_Sequence(&marineStatusPointer->HModelController,"HitDelta");
					}
				}

				noncom=GetThisNPCMarineWeapon(MNPCW_MUnarmed);

				root=GetNamedHierarchyFromLibrary(noncom->Riffname,noncom->HierarchyName);
				Transmogrify_HModels(sbPtr,&marineStatusPointer->HModelController,root, 1, 0,0);
				marineStatusPointer->My_Weapon=noncom;

				/* Attempt to put the hitdelta back? */
				if (HModelSequence_Exists(&marineStatusPointer->HModelController,(int)HMSQT_MarineStand,(int)MSSS_HitChestFront)) {
					DELTA_CONTROLLER *delta;
					delta=Add_Delta_Sequence(&marineStatusPointer->HModelController,"HitDelta",(int)HMSQT_MarineStand,(int)MSSS_HitChestFront,(ONE_FIXED>>2));
					GLOBALASSERT(delta);
					delta->Playing=0;
				}

				return(SRC_Request_Retreat);
			}
		}
	}

	return(SRC_No_Change);
}

#if 0
// Execute_MNS_DischargeGL: Runs a drawn marine with a grenade launcher, the older version of Execute_MNS_NewDischargeGL, which the weapon table now uses instead: he turns to the target and, when he can see it, fires a grenade (CreateGrenadeKernel) from the muzzle section, and the clip count goes down. If the target is closer than the weapon's MinRange, he pulls his pistol (or retreats if he loses his nerve). With an empty clip he asks to reload; without a view of the target he stops and asks to wait; when his firing time runs out he fires again if the target is close, and asks to approach if not. Nothing calls it.
static STATE_RETURN_CONDITION Execute_MNS_DischargeGL(STRATEGYBLOCK *sbPtr)
{
	MARINE_STATUS_BLOCK *marineStatusPointer;
	VECTORCH orientationDirn,relPos,relPos2;
	int correctlyOrientated,range;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	#if MARINE_STATE_PRINT
	textprint("Firing grenade launcher... ");
	#endif

	/* zero velocity */
	LOCALASSERT(sbPtr->DynPtr);
	sbPtr->DynPtr->LinVelocity.vx = 0;
	sbPtr->DynPtr->LinVelocity.vy = 0;
	sbPtr->DynPtr->LinVelocity.vz = 0;

	/* first of all, validate this state: if the target suddenly becomes cloaked, then
	we should switch immediately to wait state.*/

	if (marineStatusPointer->HModelController.keyframe_flags&2) {
		marineStatusPointer->internalState=1;
	}
	if (marineStatusPointer->HModelController.keyframe_flags&1) {
		marineStatusPointer->internalState=0;
	}

	if(!MarineCanSeeTarget(sbPtr))
	{
		/* Remove the gunflash */
		if(marineStatusPointer->myGunFlash)
		{
			RemoveNPCGunFlashEffect(marineStatusPointer->myGunFlash);
			marineStatusPointer->myGunFlash = NULL;
		}
		/* .... and stop the sound */
		if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) {
			Sound_Stop(marineStatusPointer->soundHandle);
			Sound_Play(marineStatusPointer->My_Weapon->EndSound,"d",&(sbPtr->DynPtr->Position));
		}
		return(SRC_Request_Wait);
	}

	if (marineStatusPointer->clipammo==0) {
		/* Reload here. */
		return(SRC_Request_Reload);
	}

	/* Here we must have a target.  Renew suspicion for new arrivals. */
	if (NpcSquad.Squad_Suspicion==0) {
		PointAlert(2,&marineStatusPointer->weaponTarget);
	}

	if (marineStatusPointer->stateTimer==marineStatusPointer->My_Weapon->FiringTime) {

		if (marineStatusPointer->HModelController.Tweening==Controller_NoTweening) {
			marineStatusPointer->HModelController.Playing=0;
		}

		/* Only terminate if you haven't fired yet... */
		if(!MarineCanSeeTarget(sbPtr))
		{
			#if 1
			/* ... and remove the gunflash */
			if(marineStatusPointer->myGunFlash)
			{
				RemoveNPCGunFlashEffect(marineStatusPointer->myGunFlash);
				marineStatusPointer->myGunFlash = NULL;
			}
			#endif

			/* .... and stop the sound */
			if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) {
				Sound_Stop(marineStatusPointer->soundHandle);
				Sound_Play(marineStatusPointer->My_Weapon->EndSound,"d",&(sbPtr->DynPtr->Position));
			}

			#if MARINE_STATE_PRINT
			textprint("Returning no target.\n");
			#endif
			return(SRC_Request_Wait);
		}

		GLOBALASSERT(marineStatusPointer->Target);
		NPCGetTargetPosition(&(marineStatusPointer->weaponTarget),marineStatusPointer->Target);
		/* Fix weapon target! */
		if (marineStatusPointer->My_Weapon->TargetCallibrationShift) {
			marineStatusPointer->weaponTarget.vx-=MUL_FIXED(sbPtr->DynPtr->OrientMat.mat11,
				marineStatusPointer->My_Weapon->TargetCallibrationShift);
			marineStatusPointer->weaponTarget.vy-=MUL_FIXED(sbPtr->DynPtr->OrientMat.mat12,
				marineStatusPointer->My_Weapon->TargetCallibrationShift);
			marineStatusPointer->weaponTarget.vz-=MUL_FIXED(sbPtr->DynPtr->OrientMat.mat13,
				marineStatusPointer->My_Weapon->TargetCallibrationShift);
		}

		/* Aim up a little? */
		range=VectorDistance((&marineStatusPointer->weaponTarget),(&sbPtr->DynPtr->Position));

		marineStatusPointer->weaponTarget.vy-=(range/6);

		/* orientate to firing point first */
		orientationDirn.vx =  marineStatusPointer->weaponTarget.vx - sbPtr->DynPtr->Position.vx;
		orientationDirn.vy = 0;
		orientationDirn.vz = marineStatusPointer->weaponTarget.vz - sbPtr->DynPtr->Position.vz;
		correctlyOrientated = NPCOrientateToVector(sbPtr, &orientationDirn,NPC_TURNRATE,NULL);

		/* we are not correctly orientated to the target: this could happen because we have
		just entered this state, or the target has moved during firing*/
		if((!correctlyOrientated)||(marineStatusPointer->HModelController.Tweening!=Controller_NoTweening)) {

			#if 1
			/* stop visual and audio cues: technically, we're not firing at this moment */
			if(marineStatusPointer->myGunFlash)
			{
				RemoveNPCGunFlashEffect(marineStatusPointer->myGunFlash);
				marineStatusPointer->myGunFlash = NULL;
			}
			#endif
			if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) {
				Sound_Stop(marineStatusPointer->soundHandle);
				Sound_Play(marineStatusPointer->My_Weapon->EndSound,"d",&(sbPtr->DynPtr->Position));
			}
			#if MARINE_STATE_PRINT
			textprint("Turning to face.\n");
			#endif
			return(SRC_No_Change);
		}

		/* If you are correctly oriented, you can now fire! */

		marineStatusPointer->HModelController.Playing=1;
		marineStatusPointer->HModelController.sequence_timer=0;

		#if 0
		/* Can't afford to have the jam! */
		if (marineStatusPointer->internalState!=0) {
			/* Just in case. */
			return(SRC_No_Change);
		}
		#endif

		relPos.vx=(marineStatusPointer->Target->DynPtr->Position.vx)-(sbPtr->DynPtr->Position.vx);
		relPos.vy=(marineStatusPointer->Target->DynPtr->Position.vy)-(sbPtr->DynPtr->Position.vy);
		relPos.vz=(marineStatusPointer->Target->DynPtr->Position.vz)-(sbPtr->DynPtr->Position.vz);

		relPos2.vx=(marineStatusPointer->Target->DynPtr->Position.vx)-(marineStatusPointer->Target->DynPtr->PrevPosition.vx);
		relPos2.vy=(marineStatusPointer->Target->DynPtr->Position.vy)-(marineStatusPointer->Target->DynPtr->PrevPosition.vy);
		relPos2.vz=(marineStatusPointer->Target->DynPtr->Position.vz)-(marineStatusPointer->Target->DynPtr->PrevPosition.vz);

		range=VectorDistance((&marineStatusPointer->Target->DynPtr->Position),(&sbPtr->DynPtr->Position));

		/* Are they, by some chance, really close? */
		if (range<marineStatusPointer->My_Weapon->MinRange) {
			if (!(MarineRetreatsInTheFaceOfDanger(sbPtr))) {
				/* Stay cool. */
				return(SRC_Request_PullPistol);
			} else {
				if (MarineRetreatsInTheFaceOfDanger(sbPtr)) {
					/* Fail twice, then flee... else continue. */
					return(SRC_Request_Retreat);
				}
			}
		}

		#if 1
		/* look after the gun flash */
		if(marineStatusPointer->myGunFlash) MaintainMarineGunFlash(sbPtr);
		else CreateMarineGunFlash(sbPtr);
		#else
		/* KJL 15:50:48 05/01/98 - draw muzzleflash */
		GLOBALASSERT(marineStatusPointer->My_Gunflash_Section);
		{
			VECTORCH direction;

			direction.vx = marineStatusPointer->My_Gunflash_Section->SecMat.mat31;
			direction.vy = marineStatusPointer->My_Gunflash_Section->SecMat.mat32;
			direction.vz = marineStatusPointer->My_Gunflash_Section->SecMat.mat33;

			DrawMuzzleFlash(&marineStatusPointer->My_Gunflash_Section->World_Offset,&direction,MUZZLE_FLASH_AMORPHOUS);
		}
		#endif

		/* look after the sound */
		if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) Sound_Update3d(marineStatusPointer->soundHandle,&(sbPtr->DynPtr->Position));
		else
		{
			Sound_Play(marineStatusPointer->My_Weapon->StartSound,"d",&(sbPtr->DynPtr->Position));
			Sound_Play(marineStatusPointer->My_Weapon->LoopSound,"del",&(sbPtr->DynPtr->Position),&(marineStatusPointer->soundHandle));
		}

		/* Now fire a grenade. */


		{
			LOCALASSERT(marineStatusPointer->My_Gunflash_Section);
			//LOCALASSERT(marineStatusPointer->internalState==0);

			CreateGrenadeKernel(I_BehaviourGrenade, &marineStatusPointer->My_Gunflash_Section->World_Offset, &marineStatusPointer->My_Gunflash_Section->SecMat,0);

			if (marineStatusPointer->clipammo>0) {
				marineStatusPointer->clipammo--;
			}
		}
	}

	if (marineStatusPointer->stateTimer<marineStatusPointer->My_Weapon->FiringTime) {
		/* Remove the gunflash */
		if(marineStatusPointer->myGunFlash)
		{
			RemoveNPCGunFlashEffect(marineStatusPointer->myGunFlash);
			marineStatusPointer->myGunFlash = NULL;
		}
		/* .... and stop the sound */
		if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) {
			Sound_Stop(marineStatusPointer->soundHandle);
			Sound_Play(marineStatusPointer->My_Weapon->EndSound,"d",&(sbPtr->DynPtr->Position));
		}
	}

	marineStatusPointer->stateTimer -= NormalFrameTime;

	/* You must have fired already. */

	if(marineStatusPointer->stateTimer > 0)	{
		#if MARINE_STATE_PRINT
		textprint("Returning continue at range %d.\n",range);
		#endif
		return(SRC_No_Change);
	}

	if(range < MARINE_CLOSE_APPROACH_DISTANCE)
	{
		/* renew firing, as we are still too close to approach */
		marineStatusPointer->stateTimer = marineStatusPointer->My_Weapon->FiringTime;
		marineStatusPointer->volleySize = 0;
		GLOBALASSERT(marineStatusPointer->Target);
		NPCGetTargetPosition(&(marineStatusPointer->weaponTarget),marineStatusPointer->Target);
		#if MARINE_STATE_PRINT
		textprint("Returning too close renewal at range %d.\n",range);
		#endif
		return(SRC_No_Change);
	}
	else
	{
		/* we are far enough away, so return to approach */

		#if MARINE_STATE_PRINT
		textprint("Returning too far termination at range %d.\n",range);
		#endif
		return(SRC_Request_Approach);
	}
	return(SRC_No_Change);
}
#endif

// Execute_MNS_NewDischargeGL: Runs a drawn marine with a grenade launcher, the newer version: he turns to the target and, when he can see it, fires a grenade (CreateGrenadeKernel) from the muzzle section and the clip count goes down; when the shot is over he asks to pump the action. If the target is closer than the weapon's MinRange, he pulls his pistol (or retreats if he loses his nerve). With an empty clip he asks to reload; without a view of the target he stops and asks to wait.
static STATE_RETURN_CONDITION Execute_MNS_NewDischargeGL(STRATEGYBLOCK *sbPtr)
{
	MARINE_STATUS_BLOCK *marineStatusPointer;
	VECTORCH orientationDirn,relPos,relPos2;
	int correctlyOrientated,range;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	/* zero velocity */
	LOCALASSERT(sbPtr->DynPtr);
	sbPtr->DynPtr->LinVelocity.vx = 0;
	sbPtr->DynPtr->LinVelocity.vy = 0;
	sbPtr->DynPtr->LinVelocity.vz = 0;

	/* first of all, validate this state: if the target suddenly becomes cloaked, then
	we should switch immediately to wait state.*/

	if(!MarineCanSeeTarget(sbPtr))
	{

		/* Remove the gunflash */
		if(marineStatusPointer->myGunFlash)
		{
			RemoveNPCGunFlashEffect(marineStatusPointer->myGunFlash);
			marineStatusPointer->myGunFlash = NULL;
		}
		/* .... and stop the sound */
		if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) {
			Sound_Stop(marineStatusPointer->soundHandle);
			Sound_Play(marineStatusPointer->My_Weapon->EndSound,"d",&(sbPtr->DynPtr->Position));
		}
		return(SRC_Request_Wait);
	}

	if (marineStatusPointer->clipammo==0) {
		return(SRC_Request_Reload);
	}

	/* Here we must have a target.  Renew suspicion for new arrivals. */
	if (NpcSquad.Squad_Suspicion==0) {
		PointAlert(2,&marineStatusPointer->weaponTarget);
	}

	/* Deal with tweening part. */
	if (marineStatusPointer->internalState) {
		if (marineStatusPointer->HModelController.Tweening==Controller_NoTweening) {
			marineStatusPointer->HModelController.Playing=0;
			marineStatusPointer->HModelController.sequence_timer=0;
			marineStatusPointer->internalState=0;
		}
		return(SRC_No_Change);
	}

	if (marineStatusPointer->HModelController.Playing==0) {

		/* Only terminate if you haven't fired yet... */
		if(!MarineCanSeeTarget(sbPtr))
		{

			/* ... and remove the gunflash */
			if(marineStatusPointer->myGunFlash)
			{
				RemoveNPCGunFlashEffect(marineStatusPointer->myGunFlash);
				marineStatusPointer->myGunFlash = NULL;
			}

			/* .... and stop the sound */
			if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) {
				Sound_Stop(marineStatusPointer->soundHandle);
				Sound_Play(marineStatusPointer->My_Weapon->EndSound,"d",&(sbPtr->DynPtr->Position));
			}

			#if MARINE_STATE_PRINT
			textprint("Returning no target.\n");
			#endif
			return(SRC_Request_Wait);
		}

		GLOBALASSERT(marineStatusPointer->Target);
		NPCGetTargetPosition(&(marineStatusPointer->weaponTarget),marineStatusPointer->Target);
		/* Fix weapon target! */
		if (marineStatusPointer->My_Weapon->TargetCallibrationShift) {
			marineStatusPointer->weaponTarget.vx-=MUL_FIXED(sbPtr->DynPtr->OrientMat.mat11,
				marineStatusPointer->My_Weapon->TargetCallibrationShift);
			marineStatusPointer->weaponTarget.vy-=MUL_FIXED(sbPtr->DynPtr->OrientMat.mat12,
				marineStatusPointer->My_Weapon->TargetCallibrationShift);
			marineStatusPointer->weaponTarget.vz-=MUL_FIXED(sbPtr->DynPtr->OrientMat.mat13,
				marineStatusPointer->My_Weapon->TargetCallibrationShift);
		}

		/* Aim up a little? */
		range=VectorDistance((&marineStatusPointer->weaponTarget),(&sbPtr->DynPtr->Position));

		marineStatusPointer->weaponTarget.vy-=(range/8);

		/* orientate to firing point first */
		orientationDirn.vx =  marineStatusPointer->weaponTarget.vx - sbPtr->DynPtr->Position.vx;
		orientationDirn.vy = 0;
		orientationDirn.vz = marineStatusPointer->weaponTarget.vz - sbPtr->DynPtr->Position.vz;
		correctlyOrientated = NPCOrientateToVector(sbPtr, &orientationDirn,NPC_TURNRATE,NULL);

		/* we are not correctly orientated to the target: this could happen because we have
		just entered this state, or the target has moved during firing*/
		if((!correctlyOrientated)||(marineStatusPointer->HModelController.Tweening!=Controller_NoTweening)) {

			/* stop visual and audio cues: technically, we're not firing at this moment */
			if(marineStatusPointer->myGunFlash)
			{
				RemoveNPCGunFlashEffect(marineStatusPointer->myGunFlash);
				marineStatusPointer->myGunFlash = NULL;
			}

			if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) {
				Sound_Stop(marineStatusPointer->soundHandle);
				Sound_Play(marineStatusPointer->My_Weapon->EndSound,"d",&(sbPtr->DynPtr->Position));
			}
			#if MARINE_STATE_PRINT
			textprint("Turning to face.\n");
			#endif
			return(SRC_No_Change);
		}

		/* If you are correctly oriented, you can now fire! */

		marineStatusPointer->HModelController.Playing=1;
		marineStatusPointer->HModelController.sequence_timer=0;

		relPos.vx=(marineStatusPointer->Target->DynPtr->Position.vx)-(sbPtr->DynPtr->Position.vx);
		relPos.vy=(marineStatusPointer->Target->DynPtr->Position.vy)-(sbPtr->DynPtr->Position.vy);
		relPos.vz=(marineStatusPointer->Target->DynPtr->Position.vz)-(sbPtr->DynPtr->Position.vz);

		relPos2.vx=(marineStatusPointer->Target->DynPtr->Position.vx)-(marineStatusPointer->Target->DynPtr->PrevPosition.vx);
		relPos2.vy=(marineStatusPointer->Target->DynPtr->Position.vy)-(marineStatusPointer->Target->DynPtr->PrevPosition.vy);
		relPos2.vz=(marineStatusPointer->Target->DynPtr->Position.vz)-(marineStatusPointer->Target->DynPtr->PrevPosition.vz);

		range=VectorDistance((&marineStatusPointer->Target->DynPtr->Position),(&sbPtr->DynPtr->Position));

		/* Are they, by some chance, really close? */
		if (range<marineStatusPointer->My_Weapon->MinRange) {
			if (!(MarineRetreatsInTheFaceOfDanger(sbPtr))) {
				/* Stay cool. */
				return(SRC_Request_PullPistol);
			} else {
				if (MarineRetreatsInTheFaceOfDanger(sbPtr)) {
					/* Fail twice, then flee... else continue. */
					return(SRC_Request_Retreat);
				}
			}
		}

		/* at this point we are correctly orientated: if we have no gunflash yet,
		and our state timer is set to marine_near_firetime then we have either
		just started firing, or have become dis-orienated between bursts. This is a good
		time to consider firing a grenade... */

		/* look after the gun flash */
		if(marineStatusPointer->myGunFlash) {
			MaintainMarineGunFlash(sbPtr);
		} else {
			CreateMarineGunFlash(sbPtr);
		}

		/* look after the sound */
		if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) Sound_Update3d(marineStatusPointer->soundHandle,&(sbPtr->DynPtr->Position));
		else
		{
			Sound_Play(marineStatusPointer->My_Weapon->StartSound,"d",&(sbPtr->DynPtr->Position));
			Sound_Play(marineStatusPointer->My_Weapon->LoopSound,"del",&(sbPtr->DynPtr->Position),&(marineStatusPointer->soundHandle));
		}

		/* Now fire a grenade. */
		{
			LOCALASSERT(marineStatusPointer->My_Gunflash_Section);

			CreateGrenadeKernel(I_BehaviourGrenade, &marineStatusPointer->My_Gunflash_Section->World_Offset, &marineStatusPointer->My_Gunflash_Section->SecMat,0);

			if (marineStatusPointer->clipammo>0) {
				marineStatusPointer->clipammo--;
			}
		}

	} else {

		/* Remove the gunflash */
		if(marineStatusPointer->myGunFlash)
		{
			RemoveNPCGunFlashEffect(marineStatusPointer->myGunFlash);
			marineStatusPointer->myGunFlash = NULL;
		}
		/* .... and stop the sound */
		if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) {
			Sound_Stop(marineStatusPointer->soundHandle);
			Sound_Play(marineStatusPointer->My_Weapon->EndSound,"d",&(sbPtr->DynPtr->Position));
		}
	}

	marineStatusPointer->stateTimer -= NormalFrameTime;

	/* You must have fired already. */

	GLOBALASSERT(marineStatusPointer->HModelController.Looped==0);
	if (HModelAnimation_IsFinished(&marineStatusPointer->HModelController)) {
		return(SRC_Request_PumpAction);
	}
	return(SRC_No_Change);

}

// Execute_MNS_DischargeSADAR: Runs a drawn marine with a SADAR rocket launcher: he turns to the target and, when he can see it, fires a rocket (CreateRocketKernel) from the rocket section of his model, and the clip count goes down. If the target is closer than the weapon's MinRange, he pulls his pistol (or retreats if he loses his nerve). With an empty clip he asks to reload; without a view of the target he stops and asks to wait; when his firing time runs out he fires again if the target is close, and asks to approach if not.
static STATE_RETURN_CONDITION Execute_MNS_DischargeSADAR(STRATEGYBLOCK *sbPtr)
{
	MARINE_STATUS_BLOCK *marineStatusPointer;
	VECTORCH orientationDirn,relPos,relPos2;
	int correctlyOrientated,range;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	#if MARINE_STATE_PRINT
	textprint("Firing SADAR... ");
	#endif

	/* zero velocity */
	LOCALASSERT(sbPtr->DynPtr);
	sbPtr->DynPtr->LinVelocity.vx = 0;
	sbPtr->DynPtr->LinVelocity.vy = 0;
	sbPtr->DynPtr->LinVelocity.vz = 0;

	/* first of all, validate this state: if the target suddenly becomes cloaked, then
	we should switch immediately to wait state.*/

	if(!MarineCanSeeTarget(sbPtr))
	{

		/* Remove the gunflash */
		if(marineStatusPointer->myGunFlash)
		{
			RemoveNPCGunFlashEffect(marineStatusPointer->myGunFlash);
			marineStatusPointer->myGunFlash = NULL;
		}
		/* .... and stop the sound */
		if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) {
			Sound_Stop(marineStatusPointer->soundHandle);
			Sound_Play(marineStatusPointer->My_Weapon->EndSound,"d",&(sbPtr->DynPtr->Position));
		}
		return(SRC_Request_Wait);
	}

	if (marineStatusPointer->clipammo==0) {
		/* Reload here. */
		return(SRC_Request_Reload);
	}

	/* Here we must have a target.  Renew suspicion for new arrivals. */
	if (NpcSquad.Squad_Suspicion==0) {
		PointAlert(2,&marineStatusPointer->weaponTarget);
	}

	if (marineStatusPointer->stateTimer==marineStatusPointer->My_Weapon->FiringTime) {

		if (marineStatusPointer->HModelController.Tweening==Controller_NoTweening) {
			marineStatusPointer->HModelController.Playing=0;
		}

		/* Only terminate if you haven't fired yet... */
		if(!MarineCanSeeTarget(sbPtr))
		{
			#if 1
			/* ... and remove the gunflash */
			if(marineStatusPointer->myGunFlash)
			{
				RemoveNPCGunFlashEffect(marineStatusPointer->myGunFlash);
				marineStatusPointer->myGunFlash = NULL;
			}
			#endif

			/* .... and stop the sound */
			if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) {
				Sound_Stop(marineStatusPointer->soundHandle);
				Sound_Play(marineStatusPointer->My_Weapon->EndSound,"d",&(sbPtr->DynPtr->Position));
			}

			#if MARINE_STATE_PRINT
			textprint("Returning no target.\n");
			#endif
			return(SRC_Request_Wait);
		}

		GLOBALASSERT(marineStatusPointer->Target);
		NPCGetTargetPosition(&(marineStatusPointer->weaponTarget),marineStatusPointer->Target);
		/* Fix weapon target! */
		if (marineStatusPointer->My_Weapon->TargetCallibrationShift) {
			marineStatusPointer->weaponTarget.vx-=MUL_FIXED(sbPtr->DynPtr->OrientMat.mat11,
				marineStatusPointer->My_Weapon->TargetCallibrationShift);
			marineStatusPointer->weaponTarget.vy-=MUL_FIXED(sbPtr->DynPtr->OrientMat.mat12,
				marineStatusPointer->My_Weapon->TargetCallibrationShift);
			marineStatusPointer->weaponTarget.vz-=MUL_FIXED(sbPtr->DynPtr->OrientMat.mat13,
				marineStatusPointer->My_Weapon->TargetCallibrationShift);
		}

		/* orientate to firing point first */
		orientationDirn.vx =  marineStatusPointer->weaponTarget.vx - sbPtr->DynPtr->Position.vx;
		orientationDirn.vy = 0;
		orientationDirn.vz = marineStatusPointer->weaponTarget.vz - sbPtr->DynPtr->Position.vz;
		correctlyOrientated = NPCOrientateToVector(sbPtr, &orientationDirn,NPC_TURNRATE,NULL);

		/* we are not correctly orientated to the target: this could happen because we have
		just entered this state, or the target has moved during firing*/
		if((!correctlyOrientated)||(marineStatusPointer->HModelController.Tweening!=Controller_NoTweening)) {

			#if 1
			/* stop visual and audio cues: technically, we're not firing at this moment */
			if(marineStatusPointer->myGunFlash)
			{
				RemoveNPCGunFlashEffect(marineStatusPointer->myGunFlash);
				marineStatusPointer->myGunFlash = NULL;
			}
			#endif
			if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) {
				Sound_Stop(marineStatusPointer->soundHandle);
				Sound_Play(marineStatusPointer->My_Weapon->EndSound,"d",&(sbPtr->DynPtr->Position));
			}
			#if MARINE_STATE_PRINT
			textprint("Turning to face.\n");
			#endif
			return(SRC_No_Change);
		}

		/* If you are correctly oriented, you can now fire! */

		marineStatusPointer->HModelController.Playing=1;
		marineStatusPointer->HModelController.sequence_timer=0;

		relPos.vx=(marineStatusPointer->Target->DynPtr->Position.vx)-(sbPtr->DynPtr->Position.vx);
		relPos.vy=(marineStatusPointer->Target->DynPtr->Position.vy)-(sbPtr->DynPtr->Position.vy);
		relPos.vz=(marineStatusPointer->Target->DynPtr->Position.vz)-(sbPtr->DynPtr->Position.vz);

		relPos2.vx=(marineStatusPointer->Target->DynPtr->Position.vx)-(marineStatusPointer->Target->DynPtr->PrevPosition.vx);
		relPos2.vy=(marineStatusPointer->Target->DynPtr->Position.vy)-(marineStatusPointer->Target->DynPtr->PrevPosition.vy);
		relPos2.vz=(marineStatusPointer->Target->DynPtr->Position.vz)-(marineStatusPointer->Target->DynPtr->PrevPosition.vz);

		range=VectorDistance((&marineStatusPointer->Target->DynPtr->Position),(&sbPtr->DynPtr->Position));

		/* Are they, by some chance, really close? */
		if (range<marineStatusPointer->My_Weapon->MinRange) {
			if (!(MarineRetreatsInTheFaceOfDanger(sbPtr))) {
				/* Stay cool. */
				return(SRC_Request_PullPistol);
			} else {
				if (MarineRetreatsInTheFaceOfDanger(sbPtr)) {
					/* Fail twice, then flee... else continue. */
					return(SRC_Request_Retreat);
				}
			}
		}

		/* at this point we are correctly orientated: if we have no gunflash yet,
		and our state timer is set to marine_near_firetime then we have either
		just started firing, or have become dis-orienated between bursts. This is a good
		time to consider firing a grenade... */

		#if 1
		/* look after the gun flash */
		if(marineStatusPointer->myGunFlash) MaintainMarineGunFlash(sbPtr);
		else CreateMarineGunFlash(sbPtr);
		#else
		/* KJL 15:50:48 05/01/98 - draw muzzleflash */
		GLOBALASSERT(marineStatusPointer->My_Gunflash_Section);
		{
			VECTORCH direction;

			direction.vx = marineStatusPointer->My_Gunflash_Section->SecMat.mat31;
			direction.vy = marineStatusPointer->My_Gunflash_Section->SecMat.mat32;
			direction.vz = marineStatusPointer->My_Gunflash_Section->SecMat.mat33;

			DrawMuzzleFlash(&marineStatusPointer->My_Gunflash_Section->World_Offset,&direction,MUZZLE_FLASH_AMORPHOUS);
		}
		#endif

		/* look after the sound */
		if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) Sound_Update3d(marineStatusPointer->soundHandle,&(sbPtr->DynPtr->Position));
		else
		{
			Sound_Play(marineStatusPointer->My_Weapon->StartSound,"d",&(sbPtr->DynPtr->Position));
			Sound_Play(marineStatusPointer->My_Weapon->LoopSound,"del",&(sbPtr->DynPtr->Position),&(marineStatusPointer->soundHandle));
		}

		/* Now fire a rocket. */

		{
			SECTION_DATA *rocket_section;

			rocket_section=GetThisSectionData(marineStatusPointer->HModelController.section_data,"dum flash");

			// the muzzle is a named part of the model. It may be missing, and then nothing is fired
			if (rocket_section)
			{
				CreateRocketKernel(&rocket_section->World_Offset, &rocket_section->SecMat,0);
			}

			if (marineStatusPointer->clipammo>0) {
				marineStatusPointer->clipammo--;
			}
		}
	}

	if (marineStatusPointer->stateTimer<marineStatusPointer->My_Weapon->FiringTime) {
		/* Remove the gunflash */
		if(marineStatusPointer->myGunFlash)
		{
			RemoveNPCGunFlashEffect(marineStatusPointer->myGunFlash);
			marineStatusPointer->myGunFlash = NULL;
		}
		/* .... and stop the sound */
		if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) {
			Sound_Stop(marineStatusPointer->soundHandle);
			Sound_Play(marineStatusPointer->My_Weapon->EndSound,"d",&(sbPtr->DynPtr->Position));
		}
	}

	marineStatusPointer->stateTimer -= NormalFrameTime;

	/* You must have fired already. */

	if(marineStatusPointer->stateTimer > 0)	{
		#if MARINE_STATE_PRINT
		textprint("Returning continue at range %d.\n",range);
		#endif
		return(SRC_No_Change);
	}

	if(range < MARINE_CLOSE_APPROACH_DISTANCE)
	{
		/* renew firing, as we are still too close to approach */
		marineStatusPointer->stateTimer = marineStatusPointer->My_Weapon->FiringTime;
		marineStatusPointer->volleySize = 0;
		GLOBALASSERT(marineStatusPointer->Target);
		NPCGetTargetPosition(&(marineStatusPointer->weaponTarget),marineStatusPointer->Target);
		#if MARINE_STATE_PRINT
		textprint("Returning too close renewal at range %d.\n",range);
		#endif
		return(SRC_No_Change);
	}
	else
	{
		/* we are far enough away, so return to approach */

		#if MARINE_STATE_PRINT
		textprint("Returning too far termination at range %d.\n",range);
		#endif
		return(SRC_Request_Approach);
	}
	return(SRC_No_Change);
}

// GetNewRandomDirection: Picks a new angle at random for a marine running about on fire to turn towards, keeping it in the upper half of his lastroundhit (the lower half holds the angle he is facing now).
void GetNewRandomDirection(MARINE_STATUS_BLOCK *marineStatusPointer) {

	int rnum;

	rnum=FastRandom()&65535;

	marineStatusPointer->lastroundhit&=65535;
	marineStatusPointer->lastroundhit|=(rnum<<16);

}

// GetFirstRandomDirection: Picks the first direction for a marine that has just caught fire: an angle at random, written as a vector into output, and kept in his lastroundhit as both the angle he faces and the one he is turning to.
void GetFirstRandomDirection(MARINE_STATUS_BLOCK *marineStatusPointer,VECTORCH *output) {

	int rnum;
	MATRIXCH tempmat;
	EULER tempeul;
	VECTORCH tempvec;

	rnum=FastRandom()&65535;

	rnum>>=4;

	tempeul.EulerX=0;
	tempeul.EulerY=rnum;
	tempeul.EulerZ=0;

	CreateEulerMatrix(&tempeul,&tempmat);

	tempvec.vx=0;
	tempvec.vy=0;
	tempvec.vz=65535;

	RotateAndCopyVector(&tempvec,output,&tempmat);

	marineStatusPointer->lastroundhit=(rnum<<20)+(rnum<<4);

}

// TurnToFaceRandomDirection: Turns a burning marine a little towards the angle he has picked (the higher half of lastroundhit, from the lower half), without overshooting, and writes the direction he now faces as a vector into output.
void TurnToFaceRandomDirection(MARINE_STATUS_BLOCK *marineStatusPointer,VECTORCH *output) {

	int currentangle,targetangle,deltaangle,deltaangle2;
	MATRIXCH tempmat;
	EULER tempeul;
	VECTORCH tempvec;

	currentangle=(marineStatusPointer->lastroundhit)&(65535);
	targetangle=(marineStatusPointer->lastroundhit>>16)&(65535);

	deltaangle=targetangle-currentangle;
	deltaangle2=deltaangle;
	if (deltaangle<0) deltaangle+=65536;

	if (deltaangle>32767) {
		currentangle-=(NormalFrameTime>>1);
		if (currentangle<0) currentangle+=65536;
	} else {
		currentangle+=(NormalFrameTime>>1);
		if (currentangle>65535) currentangle-=65536;
	}
	/* Overshoot test. */
	deltaangle=targetangle-currentangle;
	if ((deltaangle*deltaangle2)<=0) {
		currentangle=targetangle;
	}

	LOCALASSERT(currentangle<65536);
	marineStatusPointer->lastroundhit&=~65535;
	marineStatusPointer->lastroundhit|=currentangle;

	currentangle>>=4;

	tempeul.EulerX=0;
	tempeul.EulerY=currentangle;
	tempeul.EulerZ=0;

	CreateEulerMatrix(&tempeul,&tempmat);

	tempvec.vx=0;
	tempvec.vy=0;
	tempvec.vz=65535;

	RotateAndCopyVector(&tempvec,output,&tempmat);

}

// Convert_To_RunningOnFire: Makes a marine run about on fire: his motion tracker is burnt off, he screams, the gun flash goes, the parts he carries are trimmed to those of a model without a weapon, the animation of running on fire is played, he picks a first direction, his speed is half of MARINE_NEAR_SPEED, and his mission becomes MM_RunAroundOnFire. Nothing is done to one who is dying.
void Convert_To_RunningOnFire(STRATEGYBLOCK *sbPtr) {

	SECTION *root;
	MARINE_STATUS_BLOCK *marineStatusPointer;

	LOCALASSERT(sbPtr);
	LOCALASSERT(sbPtr->containingModule);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
    LOCALASSERT(marineStatusPointer);

	/* Burn off tracker. */
	marineStatusPointer->mtracker_timer=-1;

	/* Grimace. */
	Marine_SwitchExpression(sbPtr,5);

	if (marineStatusPointer->behaviourState == MBS_Dying) {
		/* Just die. */
		return;
	}

	/* get rid of the gun flash, if we've got it */
	if(marineStatusPointer->myGunFlash)
	{
		RemoveNPCGunFlashEffect(marineStatusPointer->myGunFlash);
		marineStatusPointer->myGunFlash = NULL;
	}

	/* Switch to template. */
	root=GetNamedHierarchyFromLibrary(marineStatusPointer->My_Weapon->Riffname,marineStatusPointer->My_Weapon->TemplateName);

	/* Remove all deltas. */
	Remove_Delta_Sequence(&marineStatusPointer->HModelController,"Elevation");
	Remove_Delta_Sequence(&marineStatusPointer->HModelController,"HitDelta");
	Remove_Delta_Sequence(&marineStatusPointer->HModelController,"Minigun");
	Remove_Delta_Sequence(&marineStatusPointer->HModelController,"sprintheaddelta");

	Transmogrify_HModels(sbPtr,&marineStatusPointer->HModelController,
		root, 1, 0,0);

	SetMarineAnimationSequence(sbPtr,HMSQT_MarineRun,MRSS_Tem_Run_On_Fire,
		(ONE_FIXED*3),(ONE_FIXED>>2));

	GetFirstRandomDirection(marineStatusPointer,&(marineStatusPointer->wanderData.worldPosition));
	/* Hey, it's a spare vector. */
	marineStatusPointer->nearSpeed=MARINE_NEAR_SPEED>>1;
	NPCSetVelocity(sbPtr, &(marineStatusPointer->wanderData.worldPosition), marineStatusPointer->nearSpeed);

	InitMission(sbPtr,MM_RunAroundOnFire);

	marineStatusPointer->stateTimer=(ONE_FIXED);

	/* Add crackling sound. */

	if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) Sound_Stop(marineStatusPointer->soundHandle);

 	Sound_Play(SID_FIRE,"dlev",&(sbPtr->DynPtr->Position),&marineStatusPointer->soundHandle,127);

}

// Execute_MNS_RunAroundOnFire: Runs a drawn marine that is running about on fire: while he is on fire he stays in the state; he crouches or stands (a crawl) as the module he is in needs; once a second he picks a new direction, and he turns to it and runs (NPCSetVelocity); his fire sound follows him; hitting a wall or another creature makes him pick a new direction and asks for avoidance; an obstacle that can be destroyed is damaged.
static STATE_RETURN_CONDITION Execute_MNS_RunAroundOnFire(STRATEGYBLOCK *sbPtr)
{
	MARINE_STATUS_BLOCK *marineStatusPointer;
	DYNAMICSBLOCK *dynPtr;

	LOCALASSERT(sbPtr);
	marineStatusPointer=(MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	dynPtr = sbPtr->DynPtr;
	LOCALASSERT(marineStatusPointer);
	LOCALASSERT(dynPtr);

	if (sbPtr->SBDamageBlock.IsOnFire==0) {
		/* Stay on fire! */
		sbPtr->SBDamageBlock.IsOnFire=1;
	}

	/* check if we should be crouched or standing up */
	if(marineStatusPointer->IAmCrouched)
	{
		/* curently crouched */
		if(!(MarineShouldBeCrawling(sbPtr)))
		{
			/* should be running*/
			marineStatusPointer->IAmCrouched = 0;
			SetMarineAnimationSequence(sbPtr,HMSQT_MarineRun,MRSS_Tem_Run_On_Fire,ONE_FIXED,(ONE_FIXED>>3));
		}
	}
	else
	{
		/* currently standing */
		if(MarineShouldBeCrawling(sbPtr))
		{
			/* should be crawling, I guess... */
			marineStatusPointer->IAmCrouched = 1;
			SetMarineAnimationSequence(sbPtr,HMSQT_MarineCrawl,MCrSS_Standard,ONE_FIXED,(ONE_FIXED>>3));
		}
	}

	/* Set velocity for this frame. */
	marineStatusPointer->stateTimer-=NormalFrameTime;
	if (marineStatusPointer->stateTimer<0) {
		marineStatusPointer->stateTimer=0;
		//if (FastRandom()&15==0)
		{
			GetNewRandomDirection(marineStatusPointer);
			marineStatusPointer->stateTimer=(ONE_FIXED);
		}
	}
	TurnToFaceRandomDirection(marineStatusPointer,&(marineStatusPointer->wanderData.worldPosition));
	NPCSetVelocity(sbPtr, &(marineStatusPointer->wanderData.worldPosition), marineStatusPointer->nearSpeed);

	/* Handle sound... */
	if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) Sound_Update3d(marineStatusPointer->soundHandle,&(sbPtr->DynPtr->Position));

	/* test here for impeding collisions, and not being able to reach target... */
	#if ALL_NEW_AVOIDANCE
	{
		if (New_NPC_IsObstructed(sbPtr,&marineStatusPointer->avoidanceManager)) {
			/* Go to all new avoidance. */
			return(SRC_Request_Avoidance);
		}
	}
	#else
	{
		STRATEGYBLOCK *destructableObject = NULL;

		NPC_IsObstructed(sbPtr,&(marineStatusPointer->moveData),&marineStatusPointer->obstruction,&destructableObject);
		if((marineStatusPointer->obstruction.environment)||(marineStatusPointer->obstruction.otherCharacter))
		{
			/* go to avoidance */
			GetNewRandomDirection(marineStatusPointer);
			TurnToFaceRandomDirection(marineStatusPointer,&(marineStatusPointer->wanderData.worldPosition));
			NPCSetVelocity(sbPtr, &(marineStatusPointer->wanderData.worldPosition), marineStatusPointer->nearSpeed);
			return(SRC_Request_Avoidance);
		}
		if(marineStatusPointer->obstruction.destructableObject)
		{
			LOCALASSERT(destructableObject);
			CauseDamageToObject(destructableObject,&TemplateAmmo[AMMO_NPC_OBSTACLE_CLEAR].MaxDamage[AvP.Difficulty], ONE_FIXED,NULL);
		}
	}
	#endif

	return(SRC_No_Change);
}

// RunAroundOnFireMission_Control: Runs a marine on the mission of running about on fire for one frame: a dying one plays his death; otherwise the drawn marine runs the function above, and one that is not drawn waits. One not drawn also opens a proximity door he is in.
void RunAroundOnFireMission_Control(STRATEGYBLOCK *sbPtr) {

	MARINE_STATUS_BLOCK *marineStatusPointer;
	STATE_RETURN_CONDITION state_result;
	int marineIsNear;

	LOCALASSERT(sbPtr);
	LOCALASSERT(sbPtr->containingModule);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
    LOCALASSERT(marineStatusPointer);

	/* Current Behaviour. */

	if(sbPtr->SBdptr) {
		marineIsNear=1;
		LOCALASSERT(ModuleCurrVisArray[(sbPtr->containingModule->m_index)]);
	} else {
		marineIsNear=0;
	}

	{

		switch(marineStatusPointer->behaviourState)
		{
			case(MBS_Dying):
			{
				if ((ShowSquadState)||((sbPtr->SBdptr)&&(ShowNearSquad))) {
					PrintDebuggingText("RAOF marine dying in %s\n",sbPtr->containingModule->name);
				}

				Execute_Dying(sbPtr);
				break;
			}
			default:
			{
				if ((ShowSquadState)||((sbPtr->SBdptr)&&(ShowNearSquad))) {
					PrintDebuggingText("RAOF marine running in %s\n",sbPtr->containingModule->name);
				}

				if (marineIsNear) {
					state_result=Execute_MNS_RunAroundOnFire(sbPtr);
				} else {
					Execute_MFS_Wait(sbPtr);
				}
				break;
			}
		}
	}

	if (!marineIsNear) {

		/* check here to see if marine is in a proximity door - if so, trigger it to open. */
		{
			MODULEDOORTYPE doorType = ModuleIsADoor(sbPtr->containingModule);

			if(doorType == MDT_ProxDoor)
				((PROXDOOR_BEHAV_BLOCK *)sbPtr->containingModule->m_sbptr->SBdataptr)->marineTrigger = 1;
		}

		/* lastly, do a containment test: to make sure that we are inside a module. */
		#if UseLocalAssert
		{
			VECTORCH localCoords;
			MODULE *thisModule = sbPtr->containingModule;

			LOCALASSERT(thisModule);

			localCoords = sbPtr->DynPtr->Position;
			localCoords.vx -= thisModule->m_world.vx;
			localCoords.vy -= thisModule->m_world.vy;
			localCoords.vz -= thisModule->m_world.vz;

			if(PointIsInModule(thisModule, &localCoords)==0)
			{
				textprint("FAR MARINE MODULE CONTAINMENT FAILURE \n");
				LOCALASSERT(1==0);
			}
		}
		#endif
	}
}

// GetPointToFaceMarineTowards: Picks a point for a marine to look at and writes it into output, and says (gotapoint) whether it is one he chose: when he is suspicious, the place he suspects if it is in his module or in sight, or else the entry point of the module on the way to it; a guard looks at the point he was set to face; when there is an alert, the entry point of the module on the way to it; otherwise the entry point of one of the adjacent modules (not air ducts) that a marine can use, chosen at random. With none of these, gotapoint stays 0 and the marine looks about at random.
void GetPointToFaceMarineTowards(STRATEGYBLOCK *sbPtr,VECTORCH *output) {

	MARINE_STATUS_BLOCK *marineStatusPointer = NULL;
	AIMODULE *targetModule = NULL;
	AIMODULE **AdjModuleRefPtr;
	AIMODULE* chosenModule = NULL;
	VECTORCH chosenEpWorld;
	int numFound = 0;

	LOCALASSERT(sbPtr);
	if (sbPtr->containingModule==NULL) {
		return;
	}
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
    LOCALASSERT(marineStatusPointer);

	/* First trap... are you suspicious? */
	if (marineStatusPointer->suspicious) {
		MODULE *suspect_module;

		suspect_module=ModuleFromPosition(&marineStatusPointer->suspect_point,sbPtr->containingModule);

		if (suspect_module==NULL) {
			/* Gordon Bennet. */
		 	*output = marineStatusPointer->suspect_point;
			marineStatusPointer->gotapoint=1;
			/* Congratulations. */
			return;
		}

		/* In the same module? */
		if (sbPtr->containingModule->m_aimodule==suspect_module->m_aimodule) {
		 	*output = marineStatusPointer->suspect_point;
			marineStatusPointer->gotapoint=1;
			/* Congratulations. */
			return;
		}

		/* Can you see the suspect point? */
		if (sbPtr->SBdptr!=NULL) {
			if (IsThisObjectVisibleFromThisPosition(sbPtr->SBdptr,&marineStatusPointer->suspect_point,NPC_MAX_VIEWRANGE)) {
			 	*output = marineStatusPointer->suspect_point;
				marineStatusPointer->gotapoint=1;
				/* Congratulations. */
				return;
			}
		}

		{
			/* Try to face towards the most appropriate EP. */
			targetModule=GetNextModuleForLink(sbPtr->containingModule->m_aimodule,suspect_module->m_aimodule,7,0);
			if ((targetModule==NULL)||(targetModule==sbPtr->containingModule->m_aimodule)) {
			 	*output = marineStatusPointer->suspect_point;
				marineStatusPointer->gotapoint=1;
				/* Congratulations. */
				return;
			} else {
				/* Get the EP. */
				FARENTRYPOINT *thisEp = GetAIModuleEP(targetModule, sbPtr->containingModule->m_aimodule);
				if(thisEp) {
					VECTORCH thisEpWorld = thisEp->position;

					thisEpWorld.vx += targetModule->m_world.vx;
					thisEpWorld.vy += targetModule->m_world.vy;
					thisEpWorld.vz += targetModule->m_world.vz;

			 		*output = thisEpWorld;
					marineStatusPointer->gotapoint=1;
					/* Congratulations. */
					return;

				}
				/* Still here?  Can't you get anything right? */
			 	*output = marineStatusPointer->suspect_point;
				marineStatusPointer->gotapoint=1;
				/* Congratulations. */
				return;
			}
		}
	}

	/* We know your module, don't we? */

	marineStatusPointer->gotapoint=0;
	targetModule=NULL;

	/* Okay.  If you're a guard, do your job. */
	if (marineStatusPointer->Mission==MM_Guard) {

 		*output = marineStatusPointer->my_facing_point;
		marineStatusPointer->gotapoint=1;
		/* Congratulations. */
		return;
	}

	if (NpcSquad.alertZone) {
		/* Might want to face towards trouble. */
		if (sbPtr->containingModule->m_aimodule!=NpcSquad.alertZone) {
			AIMODULE *targetModule=0;
			targetModule = FarNPC_GetTargetAIModuleForMarineRespond(sbPtr);
		}
	}

	/* Did that work? */

	if (targetModule) {
		FARENTRYPOINT *thisEp = GetAIModuleEP(targetModule, sbPtr->containingModule->m_aimodule);
		if(thisEp) {
			VECTORCH thisEpWorld = thisEp->position;

			thisEpWorld.vx += targetModule->m_world.vx;
			thisEpWorld.vy += targetModule->m_world.vy;
			thisEpWorld.vz += targetModule->m_world.vz;

	 		*output = thisEpWorld;
			marineStatusPointer->gotapoint=1;
			/* Congratulations. */
			return;

		}
	}

	AdjModuleRefPtr = sbPtr->containingModule->m_aimodule->m_link_ptrs;
	/* check if there is a module adjacency list */
	if(!AdjModuleRefPtr) {
		/* Just be random, then. */
		return;
	}

	if(!(*AdjModuleRefPtr)) {
		/* Just be random, then. */
		return;
	}

	while(*AdjModuleRefPtr != 0)
	{
		AIMODULE *nextAdjModule = *AdjModuleRefPtr;
		if (((*(nextAdjModule->m_module_ptrs))->m_flags&MODULEFLAG_AIRDUCT)==0)
		{
			/* Overlook airducts :-) */
			FARENTRYPOINT *thisEp = GetAIModuleEP(nextAdjModule, sbPtr->containingModule->m_aimodule);
			if(thisEp)
			{
				if (thisEp->alien_only==0) {
					/* aha. an ep!... */
					VECTORCH thisEpWorld = thisEp->position;

					thisEpWorld.vx += nextAdjModule->m_world.vx;
					thisEpWorld.vy += nextAdjModule->m_world.vy;
					thisEpWorld.vz += nextAdjModule->m_world.vz;

					numFound++;
					if(FastRandom()%numFound==0)
					{
						/* take this one */
						chosenModule = nextAdjModule;
						chosenEpWorld = thisEpWorld;
					}
				}
			}
		}
		AdjModuleRefPtr++;
	}

	if(chosenModule)
	{
		LOCALASSERT(numFound>=1);
 		*output = chosenEpWorld;
		marineStatusPointer->gotapoint=1;
		/* Congratulations. */
		return;
	}

	/* else... return? */

	return;
}

// MarineSight_FrustumReject: Says whether a target is inside a marine's cone of view (1) or not (0), given localOffset, the offset between the marine's head and the target in the marine's own directions (a target in front of him has a negative z). With no target of his own, the half in front of him, less the 45 degrees cut off at the top; for anything that is not his own target, the half in front of him; for his own target, all round him except a 90 degree cone straight behind him.
int MarineSight_FrustumReject(STRATEGYBLOCK *sbPtr,VECTORCH *localOffset,STRATEGYBLOCK *target)
{

	MARINE_STATUS_BLOCK *marineStatusPointer;

	LOCALASSERT(sbPtr);
	LOCALASSERT(sbPtr->containingModule);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
    LOCALASSERT(marineStatusPointer);

	if (marineStatusPointer->Target==NULL)
	{
		/* Chop off the top 45 degrees. */
		if ( (localOffset->vz <0) && (
			((localOffset->vy-100)>=0)||(((localOffset->vy-100)<0)&&((-(localOffset->vy-100)) < (-localOffset->vz)))
			)) {
			/* 180 horizontal, 180 vertical. */
			return(1);
		} else {
			return(0);
		}
	}
	else if (marineStatusPointer->Target!=target)
	{
		if ( (localOffset->vz <0)
	//		&& (localOffset->vz <  (localOffset->vy+500))
	// 		&& (localOffset->vz > -(localOffset->vy+500))
			) {
			/* 180 horizontal, 180 vertical. */
			return(1);
		} else {
			return(0);
		}
	} else {
		/* Slightly different now, for error correction. */
		if (localOffset->vz <0) {
			return(1);
		} else {
			/* 270 horizontal, 180 vertical. */
			if ( ((localOffset->vx>0)&&(localOffset->vx<localOffset->vz))
				||((localOffset->vx<0)&&((-localOffset->vx)<localOffset->vz)) ) {
				return(0);
			} else {
				return(1);
			}
		}
	}
}

// Marine_SoundInterest: Gives how much a marine takes notice of a sound, as a number on a scale from 0 to ONE_FIXED<<1: 0 is ignored; a smaller number is more interesting (the sounds of aliens, predators, deaths and weapons are more so than others).
int Marine_SoundInterest(SOUNDINDEX soundIndex)
{
	/* Returns 0->ONE_FIXED scale.  0 is ignored.  Otherwise, larger value means
	lower priority. */

	switch (soundIndex) {
		case SID_ALIEN_HISS:
		case SID_ALIEN_HISS1:
		case SID_ALIEN_SCREAM:
		case SID_SWIPE:
		case SID_SWISH:
		case SID_TAIL:
		case SID_PRED_LAUNCHER:
		case SID_PRED_FRISBEE:
		case SID_PRED_PISTOL:
		case SID_PRED_SNARL:
		case SID_PRED_SCREAM1:
		case SID_PRED_LASER:
		case SID_SWIPE2:
		case SID_SWIPE3:
		case SID_SWIPE4:
		case SID_PRED_HISS:
		case SID_HIT_FLESH:
		case SID_ALIEN_HIT:
		case SID_ALIEN_KILL:
		case SID_FHUG_ATTACKLOOP:
		case SID_FHUG_MOVE:
		case SID_BUGDIE1:
		case SID_BUGDIE2:
		case SID_BUGDIE3:
		case SID_MARINE_DEATH1:
		case SID_MARINE_DEATH2:
		case SID_PRED_LOUDROAR:
		case SID_MARINE_HIT:
		case SID_ALIEN_HIT2:
		case SID_PRED_SHORTROAR:
		case SID_PRED_SLASH:
		case SID_RIP:
		case SID_PRED_NEWROAR:
		case SID_PLASMABOLT_DISSIPATE:
		case SID_PLASMABOLT_HIT:
		case SID_ALIEN_JAW_ATTACK:
		case SID_BODY_BEING_HACKED_UP_0:
		case SID_BODY_BEING_HACKED_UP_1:
		case SID_BODY_BEING_HACKED_UP_2:
		case SID_BODY_BEING_HACKED_UP_3:
		case SID_BODY_BEING_HACKED_UP_4:
		case SID_PREDATOR_PICKUP_FIELDCHARGE:
		case SID_PREDATOR_PICKUP_WEAPON:
		case SID_PREDATOR_CLOAKING_ACTIVE:
		case SID_PREDATOR_CLOAKING_DAMAGED:
		case SID_PREDATOR_SPEARGUN_EMPTY:
		case SID_PREDATOR_PLASMACASTER_TARGET_FOUND:
		case SID_PREDATOR_PLASMACASTER_TARGET_LOCKED:
		case SID_PREDATOR_PLASMACASTER_TARGET_LOST:
		case SID_PREDATOR_PLASMACASTER_CHARGING:
		case SID_PREDATOR_PLASMACASTER_EMPTY:
		case SID_PREDATOR_DISK_TARGET_LOCKED:
		case SID_PREDATOR_DISK_FLYING:
		case SID_PREDATOR_DISK_HITTING_TARGET:
		case SID_PREDATOR_DISK_HITTING_WALL:
		case SID_PREDATOR_DISK_BEING_CAUGHT:
		case SID_PREDATOR_DISK_RECOVERED:
		case SID_PREDATOR_VOCAL_SNARL_1:
		case SID_PREDATOR_VOCAL_SNARL_2:
		case SID_ALIEN_TAILUNFURL:
		case SID_ALIEN_TAUNT_1:
		case SID_ALIEN_TAUNT_2:
		case SID_PRED_JUMP_START_1:
		case SID_PRED_JUMP_START_2:
		case SID_PRED_JUMP_START_3:
		case SID_PRED_CLOAKON:
		case SID_PRED_CLOAKOFF:
		case SID_PRED_SMALLLANDING:
		case SID_ED_FACEHUGGERSLAP:
		case SID_GRAPPLE_HIT_WALL:
		case SID_GRAPPLE_THROW:
		case SID_ED_ELEC_DEATH:
			/* Enemy sounds. */
			return(ONE_FIXED>>2);
			break;
		case SID_SWITCH1:
		case SID_SWITCH2:
		case SID_PULSE_START:
		case SID_PULSE_LOOP:
		case SID_PULSE_END:
		case SID_LIFT_START:
		case SID_LIFT_LOOP:
		case SID_LIFT_END:
		case SID_VISION_ON:
		case SID_VISION_LOOP:
		case SID_FIRE:
		case SID_PICKUP:
		case SID_SPLASH1:
		case SID_SPLASH2:
		case SID_SPLASH3:
		case SID_SPLASH4:
		case SID_POWERUP:
		case SID_POWERDN:
		case SID_ACID_SPRAY:
		case SID_DOORSTART:
		case SID_DOORMID:
		case SID_DOOREND:
		case SID_BORGON:
		case SID_SPARKS:
		case SID_STOMP:
		case SID_LOADMOVE:
		case SID_NOAMMO:
		case SID_LONGLOAD:
		case SID_NADELOAD:
		case SID_NADEFIRE:
		case SID_NADEEXPLODE:
		case SID_SHRTLOAD:
		case SID_INCIN_START:
		case SID_INCIN_LOOP:
		case SID_INCIN_END:
		case SID_ROCKFIRE:
		case SID_SHOTGUN:
		case SID_SMART1:
		case SID_SMART2:
		case SID_SMART3:
		case SID_SENTRY_GUN:
		case SID_SENTRY_END:
		case SID_NICE_EXPLOSION:
		case SID_EXPLOSION:
		case SID_MINIGUN_END:
		case SID_MINIGUN_LOOP:
		case SID_FRAG_RICOCHETS:
		case SID_SPEARGUN_HITTING_WALL:
		case SID_DISC_STICKSINWALL:
		case SID_PREDATOR_PLASMACASTER_REDTRIANGLES:
		case SID_WIL_PRED_PISTOL_EXPLOSION:
		case SID_PROX_GRENADE_READYTOBLOW:
		case SID_PROX_GRENADE_ACTIVE:
		case SID_ED_GRENADE_EXPLOSION:
		case SID_ED_GRENADE_PROXEXPLOSION:
		case SID_ED_MOLOTOV_EXPLOSION:
		case SID_SENTRYGUNDEST:
			return(ONE_FIXED);
			break;
		case SID_ARMSTART:
		case SID_ARMMID:
		case SID_ARMEND:
		case SID_TRACKER_CLICK:
		case SID_TRACKER_WHEEP:
		case SID_RICOCH1:
		case SID_RICOCH2:
		case SID_RICOCH3:
		case SID_RICOCH4:
		case SID_TELETEXT:
		case SID_TRACKER_WHEEP_HIGH:
		case SID_TRACKER_WHEEP_LOW:
		case SID_PULSE_RIFLE_FIRING_EMPTY:
		case SID_THROW_FLARE:
		case SID_CONSOLE_ACTIVATES:
		case SID_CONSOLE_DEACTIVATES:
		case SID_CONSOLE_MARINEMESSAGE:
		case SID_CONSOLE_ALIENMESSAGE:
		case SID_CONSOLE_PREDATORMESSAGE:
		case SID_MINIGUN_READY:
		case SID_MINIGUN_EMPTY:
		case SID_SMART_MODESWITCH:
		case SID_GRENADE_BOUNCE:
		case SID_BURNING_FLARE:
		case SID_FLAMETHROWER_PILOT_LIGHT:
		case SID_MARINE_JUMP_START:
		case SID_MARINE_JUMP_END:
		case SID_MARINE_PICKUP_WEAPON:
		case SID_MARINE_PICKUP_AMMO:
		case SID_MARINE_PICKUP_ARMOUR:
		case SID_SENTRYGUN_LOCK:
		case SID_SENTRYGUN_SHUTDOWN:
		case SID_WIL_MINIGUN_READY:
		case SID_SADAR_FIRE:
		case SID_MARINE_JUMP_START_2:
		case SID_MARINE_JUMP_START_3:
		case SID_MARINE_JUMP_START_4:
		case SID_ED_LARGEWEAPONDROP:
		case SID_MENUS_SELECT_ITEM:
		case SID_MENUS_CHANGE_ITEM:
		case SID_PRED_ZOOM_IN:
		case SID_PRED_ZOOM_OUT:
		case SID_MARINE_SMALLLANDING:
		case SID_LIGHT_FLICKER_ON:
		case SID_ED_SENTRYTURN01:
		case SID_PULSE_SWIPE01:
		case SID_PULSE_SWIPE02:
		case SID_PULSE_SWIPE03:
		case SID_PULSE_SWIPE04:
		case SID_ED_JETPACK_START:
		case SID_ED_JETPACK_MID:
		case SID_ED_JETPACK_END:
		case SID_IMAGE:
		case SID_IMAGE_OFF:
			/* Basic marine sounds, and the sentrygun. */
			return(0);
			break;
		case SID_STARTOF_LOADSLOTS:
		case SID_UNUSED_125:
		case SID_UNUSED_126:
		case SID_UNUSED_127:
		case SID_UNUSED_128:
		case SID_UNUSED_129:
		case SID_UNUSED_130:
		case SID_UNUSED_131:
		case SID_UNUSED_132:
		case SID_UNUSED_133:
		case SID_UNUSED_134:
		case SID_UNUSED_135:
		case SID_UNUSED_136:
		case SID_UNUSED_137:
		case SID_UNUSED_138:
		case SID_UNUSED_139:
		case SID_UNUSED_140:
		case SID_UNUSED_141:
		case SID_UNUSED_142:
		case SID_UNUSED_143:
		case SID_UNUSED_144:
		case SID_UNUSED_145:
		case SID_UNUSED_146:
		case SID_UNUSED_147:
		case SID_UNUSED_148:
		case SID_UNUSED_149:
		case SID_ENDOF_LOADSLOTS:
			/* Environment sounds. */
			return(ONE_FIXED<<1);
			break;
		default:
			/* Eh?  Could be a scream... */
			return(ONE_FIXED<<1);
			break;
	}

}

// Marine_SoundCourageBonus: Gives how much a sound changes a marine's courage in this frame, to be added to it: mostly negative (scaled by the frame time; scary sounds are about -3000, environment sounds -300, others -1500), and a few are positive (+300).
int Marine_SoundCourageBonus(SOUNDINDEX soundIndex) {

	/* Returns a FRI value. + is GOOD! */

	switch (soundIndex) {
		case SID_ALIEN_HISS:
		case SID_ALIEN_HISS1:
		case SID_ALIEN_SCREAM:
		case SID_SWIPE:
		case SID_SWISH:
		case SID_TAIL:
		case SID_PRED_LAUNCHER:
		case SID_PRED_FRISBEE:
		case SID_PRED_PISTOL:
		case SID_PRED_SNARL:
		case SID_PRED_SCREAM1:
		case SID_PRED_LASER:
		case SID_SWIPE2:
		case SID_SWIPE3:
		case SID_SWIPE4:
		case SID_PRED_HISS:
		case SID_HIT_FLESH:
		case SID_ALIEN_HIT:
		case SID_ALIEN_KILL:
		case SID_FHUG_ATTACKLOOP:
		case SID_FHUG_MOVE:
		case SID_BUGDIE1:
		case SID_BUGDIE2:
		case SID_BUGDIE3:
		case SID_MARINE_DEATH1:
		case SID_MARINE_DEATH2:
		case SID_PRED_LOUDROAR:
		case SID_MARINE_HIT:
		case SID_ALIEN_HIT2:
		case SID_PRED_SHORTROAR:
		case SID_PRED_SLASH:
		case SID_RIP:
		case SID_PRED_NEWROAR:
		case SID_PLASMABOLT_DISSIPATE:
		case SID_PLASMABOLT_HIT:
		case SID_ALIEN_JAW_ATTACK:
		case SID_BODY_BEING_HACKED_UP_0:
		case SID_BODY_BEING_HACKED_UP_1:
		case SID_BODY_BEING_HACKED_UP_2:
		case SID_BODY_BEING_HACKED_UP_3:
		case SID_BODY_BEING_HACKED_UP_4:
		case SID_PREDATOR_PICKUP_FIELDCHARGE:
		case SID_PREDATOR_PICKUP_WEAPON:
		case SID_PREDATOR_CLOAKING_ACTIVE:
		case SID_PREDATOR_CLOAKING_DAMAGED:
		case SID_PREDATOR_SPEARGUN_EMPTY:
		case SID_PREDATOR_PLASMACASTER_TARGET_FOUND:
		case SID_PREDATOR_PLASMACASTER_TARGET_LOCKED:
		case SID_PREDATOR_PLASMACASTER_TARGET_LOST:
		case SID_PREDATOR_PLASMACASTER_CHARGING:
		case SID_PREDATOR_PLASMACASTER_EMPTY:
		case SID_PREDATOR_DISK_TARGET_LOCKED:
		case SID_PREDATOR_DISK_FLYING:
		case SID_PREDATOR_DISK_HITTING_TARGET:
		case SID_PREDATOR_DISK_HITTING_WALL:
		case SID_PREDATOR_DISK_BEING_CAUGHT:
		case SID_PREDATOR_DISK_RECOVERED:
		case SID_PREDATOR_VOCAL_SNARL_1:
		case SID_PREDATOR_VOCAL_SNARL_2:
		case SID_ALIEN_TAILUNFURL:
		case SID_ALIEN_TAUNT_1:
		case SID_ALIEN_TAUNT_2:
		case SID_PRED_JUMP_START_1:
		case SID_PRED_JUMP_START_2:
		case SID_PRED_JUMP_START_3:
		case SID_PRED_CLOAKON:
		case SID_PRED_CLOAKOFF:
		case SID_PRED_SMALLLANDING:
		case SID_ED_FACEHUGGERSLAP:
		case SID_GRAPPLE_HIT_WALL:
		case SID_GRAPPLE_THROW:
		case SID_ED_ELEC_DEATH:
			/* Enemy sounds! */
			return(MUL_FIXED(NormalFrameTime,-3000));
			break;
		case SID_MINIGUN_END:
		case SID_MINIGUN_LOOP:
		case SID_INCIN_START:
		case SID_INCIN_LOOP:
		case SID_INCIN_END:
		case SID_ROCKFIRE:
		case SID_PULSE_START:
		case SID_PULSE_LOOP:
		case SID_PULSE_END:
		case SID_SHOTGUN:
		case SID_SMART1:
		case SID_SMART2:
		case SID_SMART3:
		case SID_TRACKER_WHEEP_HIGH:
		case SID_TRACKER_WHEEP_LOW:
		case SID_PULSE_RIFLE_FIRING_EMPTY:
		case SID_THROW_FLARE:
		case SID_CONSOLE_ACTIVATES:
		case SID_CONSOLE_DEACTIVATES:
		case SID_CONSOLE_MARINEMESSAGE:
		case SID_CONSOLE_ALIENMESSAGE:
		case SID_CONSOLE_PREDATORMESSAGE:
		case SID_MINIGUN_READY:
		case SID_MINIGUN_EMPTY:
		case SID_SMART_MODESWITCH:
		case SID_GRENADE_BOUNCE:
		case SID_BURNING_FLARE:
		case SID_FLAMETHROWER_PILOT_LIGHT:
		case SID_MARINE_JUMP_START:
		case SID_MARINE_JUMP_END:
		case SID_MARINE_PICKUP_WEAPON:
		case SID_MARINE_PICKUP_AMMO:
		case SID_MARINE_PICKUP_ARMOUR:
		case SID_SENTRYGUN_LOCK:
		case SID_SENTRYGUN_SHUTDOWN:
		case SID_WIL_MINIGUN_READY:
		case SID_SADAR_FIRE:
		case SID_MARINE_JUMP_START_2:
		case SID_MARINE_JUMP_START_3:
		case SID_MARINE_JUMP_START_4:
		case SID_ED_GRENADE_EXPLOSION:
		case SID_ED_GRENADE_PROXEXPLOSION:
		case SID_ED_MOLOTOV_EXPLOSION:
		case SID_ED_LARGEWEAPONDROP:
		case SID_MENUS_SELECT_ITEM:
		case SID_MENUS_CHANGE_ITEM:
		case SID_IMAGE:
		case SID_IMAGE_OFF:
			/* Marine type sounds. */
			return(MUL_FIXED(NormalFrameTime,300));
			break;
		case SID_SWITCH1:
		case SID_SWITCH2:
		case SID_LIFT_START:
		case SID_LIFT_LOOP:
		case SID_LIFT_END:
		case SID_VISION_ON:
		case SID_VISION_LOOP:
		case SID_FIRE:
		case SID_PICKUP:
		case SID_SPLASH1:
		case SID_SPLASH2:
		case SID_SPLASH3:
		case SID_SPLASH4:
		case SID_POWERUP:
		case SID_POWERDN:
		case SID_ACID_SPRAY:
		case SID_DOORSTART:
		case SID_DOORMID:
		case SID_DOOREND:
		case SID_BORGON:
		case SID_SPARKS:
		case SID_STOMP:
		case SID_LOADMOVE:
		case SID_NOAMMO:
		case SID_LONGLOAD:
		case SID_NADELOAD:
		case SID_NADEFIRE:
		case SID_NADEEXPLODE:
		case SID_SHRTLOAD:
		case SID_SENTRY_GUN:
		case SID_SENTRY_END:
		case SID_NICE_EXPLOSION:
		case SID_EXPLOSION:
		case SID_FRAG_RICOCHETS:
		case SID_SPEARGUN_HITTING_WALL:
		case SID_DISC_STICKSINWALL:
		case SID_PREDATOR_PLASMACASTER_REDTRIANGLES:
		case SID_WIL_PRED_PISTOL_EXPLOSION:
		case SID_PROX_GRENADE_READYTOBLOW:
		case SID_PROX_GRENADE_ACTIVE:
		case SID_SENTRYGUNDEST:
			/* Weird sounds. */
			return(ONE_FIXED);
			break;
		case SID_ARMSTART:
		case SID_ARMMID:
		case SID_ARMEND:
		case SID_TRACKER_CLICK:
		case SID_TRACKER_WHEEP:
		case SID_TELETEXT:
		case SID_RICOCH1:
		case SID_RICOCH2:
		case SID_RICOCH3:
		case SID_RICOCH4:
		case SID_NOSOUND:
		case SID_PRED_ZOOM_IN:
		case SID_PRED_ZOOM_OUT:
		case SID_MARINE_SMALLLANDING:
		case SID_LIGHT_FLICKER_ON:
		case SID_ED_SENTRYTURN01:
		case SID_PULSE_SWIPE01:
		case SID_PULSE_SWIPE02:
		case SID_PULSE_SWIPE03:
		case SID_PULSE_SWIPE04:
		case SID_ED_JETPACK_START:
		case SID_ED_JETPACK_MID:
		case SID_ED_JETPACK_END:
			/* Basic marine sounds, and the sentrygun. */
			return(0);
			break;
		case SID_STARTOF_LOADSLOTS:
		case SID_UNUSED_125:
		case SID_UNUSED_126:
		case SID_UNUSED_127:
		case SID_UNUSED_128:
		case SID_UNUSED_129:
		case SID_UNUSED_130:
		case SID_UNUSED_131:
		case SID_UNUSED_132:
		case SID_UNUSED_133:
		case SID_UNUSED_134:
		case SID_UNUSED_135:
		case SID_UNUSED_136:
		case SID_UNUSED_137:
		case SID_UNUSED_138:
		case SID_UNUSED_139:
		case SID_UNUSED_140:
		case SID_UNUSED_141:
		case SID_UNUSED_142:
		case SID_UNUSED_143:
		case SID_UNUSED_144:
		case SID_UNUSED_145:
		case SID_UNUSED_146:
		case SID_UNUSED_147:
		case SID_UNUSED_148:
		case SID_UNUSED_149:
		case SID_ENDOF_LOADSLOTS:
			/* Environment sounds. */
			return(MUL_FIXED(NormalFrameTime,-300));
			break;
		default:
			/* Eh?  Could be a scream... */
			return(MUL_FIXED(NormalFrameTime,-1500));
			break;
	}
}

// DoMarineHearing: Makes a marine hear: each sound that is playing in the world, in a place, not a loop and not one marines ignore, changes his courage (not an android's) and, if it interests him (Marine_SoundInterest), within its range, counts towards the one that interests him most for its distance. The player, when making a noise within 100000, and in a network game any other player whose gun flash is on, are counted as well. What he hears makes him suspicious of its place, and alerts the squad there, at a level that comes from how much it interested him.
void DoMarineHearing(STRATEGYBLOCK *sbPtr) {

	int a,nearest,neardist,dist,priority;
	MARINE_STATUS_BLOCK *marineStatusPointer;
	VECTORCH offset;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
    LOCALASSERT(marineStatusPointer);

	#if 0
	/* Hearing is low priority. */
	if (marineStatusPointer->suspicious) {
		return;
	}
	#endif

	nearest=-1;
	neardist=10000000;
	/* Hence, if you're still interested in something else, return. */

	for(a=0;a<SOUND_MAXACTIVE;a++)
	{
		/* Ignore sounds with no position. */
		if ((ActiveSounds[a].threedee) && (ActiveSounds[a].loop == 0) && (ActiveSounds[a].marine_ignore == 0)
			&& (ActiveSounds[a].soundIndex != SID_NOSOUND)) {
			priority = Marine_SoundInterest(ActiveSounds[a].soundIndex);
			if (marineStatusPointer->Android==0) {
				marineStatusPointer->Courage+=Marine_SoundCourageBonus(ActiveSounds[a].soundIndex);
			}
			if (priority) {
				int test_dist;
				/* Interesting sound... */
				offset.vx = sbPtr->DynPtr->Position.vx - ActiveSounds[a].threedeedata.position.vx;
				offset.vy = sbPtr->DynPtr->Position.vy - ActiveSounds[a].threedeedata.position.vy;
				offset.vz = sbPtr->DynPtr->Position.vz - ActiveSounds[a].threedeedata.position.vz;

				dist = Approximate3dMagnitude(&offset);

				if (ActiveSounds[a].threedeedata.outer_range == -1) {
					test_dist = 100000;
					/* 100 m. */
				} else {
					test_dist=ActiveSounds[a].threedeedata.outer_range;
				}

				if (dist <= test_dist) {
					/* In range.  Modify by priority. */
					dist = MUL_FIXED(dist,priority);

					if (dist < neardist) {
						/* Got one! */
						nearest = a;
						neardist = dist;
					}
				}
			}
		}
	}

	/* Finally, test the player. */
	VECTORCH playerHeardAt=Player->ObStrategyBlock->DynPtr->Position;

	// Every other player, in a network game. All this machine knows is when his gun is flashing, so that's what can be heard of him.
	if (AvP.Network!=I_No_Network) {
		int other;

		for (other=0; other<NumActiveStBlocks; other++) {
			STRATEGYBLOCK *const otherPlayer=ActiveStBlockList[other];

			if (otherPlayer->I_SBtype==I_BehaviourNetGhost && otherPlayer->DynPtr && NPC_IsAPlayer(otherPlayer)
				&& ((NETGHOSTDATABLOCK *)otherPlayer->SBdataptr)->myGunFlash) {

				offset.vx=sbPtr->DynPtr->Position.vx-otherPlayer->DynPtr->Position.vx;
				offset.vy=sbPtr->DynPtr->Position.vy-otherPlayer->DynPtr->Position.vy;
				offset.vz=sbPtr->DynPtr->Position.vz-otherPlayer->DynPtr->Position.vz;

				dist=Approximate3dMagnitude(&offset);

				/* The same range and priority as the player here, below. */
				if (dist<=100000 && dist<neardist) {
					nearest=-2;
					neardist=dist;
					playerHeardAt=otherPlayer->DynPtr->Position;
				}
			}
		}
	}

	{
		extern int playerNoise;

		if (playerNoise) {

			offset.vx=sbPtr->DynPtr->Position.vx-Player->ObStrategyBlock->DynPtr->Position.vx;
			offset.vy=sbPtr->DynPtr->Position.vy-Player->ObStrategyBlock->DynPtr->Position.vy;
			offset.vz=sbPtr->DynPtr->Position.vz-Player->ObStrategyBlock->DynPtr->Position.vz;

			dist=Approximate3dMagnitude(&offset);

			if (dist<=100000) {
				/* In range.  Assume priority is ONE_FIXED. */
				if (dist<neardist) {
					/* Got one! */
					nearest=-2;
					neardist=dist;
					playerHeardAt=Player->ObStrategyBlock->DynPtr->Position;
				}
			}
		}
	}

	if (nearest!=-1) {
		int level,priority;

		if (nearest==-2) {
			/* Heard the player! */

			marineStatusPointer->suspicious=MARINE_PARANOIA_TIME;
			marineStatusPointer->suspect_point=playerHeardAt;
			/* Set this to zero when you get a *new* suspicion. */
			marineStatusPointer->previous_suspicion=0;
			marineStatusPointer->using_squad_suspicion=0;

			level=2;

		} else {

			marineStatusPointer->suspicious=MARINE_PARANOIA_TIME;
			marineStatusPointer->suspect_point=ActiveSounds[nearest].threedeedata.position;
			/* Set this to zero when you get a *new* suspicion. */
			marineStatusPointer->previous_suspicion=0;
			marineStatusPointer->using_squad_suspicion=0;

			priority=Marine_SoundInterest(ActiveSounds[nearest].soundIndex);
			if (priority>ONE_FIXED) {
				level=1;
			} else if (priority<ONE_FIXED) {
				level=3;
			} else {
				level=2;
			}
		}
		PointAlert(level,&marineStatusPointer->suspect_point);
	}
}

// Execute_MNS_Taunting: Runs a drawn marine that is taunting: he plays the taunt animation and, when it has finished, asks to wait.
static STATE_RETURN_CONDITION Execute_MNS_Taunting(STRATEGYBLOCK *sbPtr)
{

	MARINE_STATUS_BLOCK *marineStatusPointer;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
    LOCALASSERT(marineStatusPointer);

	/* zero velocity */
	LOCALASSERT(sbPtr->DynPtr);
	sbPtr->DynPtr->LinVelocity.vx = 0;
	sbPtr->DynPtr->LinVelocity.vy = 0;
	sbPtr->DynPtr->LinVelocity.vz = 0;

	if (!sbPtr->SBdptr) {
		/* We're far... do the timer! */
		ProveHModel_Far(&marineStatusPointer->HModelController,sbPtr);
	}

	if (HModelAnimation_IsFinished(&marineStatusPointer->HModelController)) {
		return(SRC_Request_Wait);
	} else {
		return(SRC_No_Change);
	}

}

// Execute_MNS_Reloading: Runs a drawn marine that is reloading: he plays the reload animation of his weapon; at its keyframes the used clip vanishes from his gun (flag 4), it is thrown off as debris (flag 1), and a new one is put back (flag 2; a SADAR or skeeter has the model put back together instead); when the animation has finished, the clip is full again (clip_size) and he asks to approach.
static STATE_RETURN_CONDITION Execute_MNS_Reloading(STRATEGYBLOCK *sbPtr)
{

	MARINE_STATUS_BLOCK *marineStatusPointer;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
    LOCALASSERT(marineStatusPointer);

	/* zero velocity */
	LOCALASSERT(sbPtr->DynPtr);
	sbPtr->DynPtr->LinVelocity.vx = 0;
	sbPtr->DynPtr->LinVelocity.vy = 0;
	sbPtr->DynPtr->LinVelocity.vz = 0;

	if (!sbPtr->SBdptr) {
		/* We're far... do the timer! */
		ProveHModel_Far(&marineStatusPointer->HModelController,sbPtr);
	}

	/* Clip management. */
	if (marineStatusPointer->My_Weapon->ClipName) {
		SECTION_DATA *clip;
		clip=GetThisSectionData(marineStatusPointer->HModelController.section_data,marineStatusPointer->My_Weapon->ClipName);
		if (clip) {
			/* Now, check keyframe flags. */
			if (marineStatusPointer->HModelController.keyframe_flags&4) {
				/* Vanish it. */
				clip->flags|=(section_data_terminate_here|section_data_notreal);
			}

			if (marineStatusPointer->HModelController.keyframe_flags&1) {
				/* Trim it off. */
				MakeHierarchicalDebris(NULL,clip, &clip->World_Offset, &clip->SecMat,NULL,0);
			}

			if (marineStatusPointer->HModelController.keyframe_flags&2) {
				/* Put it back. */
				if ((marineStatusPointer->My_Weapon->id==MNPCW_SADAR)
					||(marineStatusPointer->My_Weapon->id==MNPCW_Skeeter)) {
					SECTION *root_section;
					/* Heaven help us. */
					clip->flags&=(~(section_data_terminate_here|section_data_notreal));

					root_section=GetNamedHierarchyFromLibrary(marineStatusPointer->My_Weapon->Riffname,marineStatusPointer->My_Weapon->HierarchyName);
					GLOBALASSERT(root_section);

					Transmogrify_HModels(sbPtr,&marineStatusPointer->HModelController,root_section,0,1,1);
					ProveHModel_Far(&marineStatusPointer->HModelController,sbPtr);
					marineStatusPointer->My_Gunflash_Section=GetThisSectionData(marineStatusPointer->HModelController.section_data,marineStatusPointer->My_Weapon->GunflashName);
					marineStatusPointer->My_Elevation_Section=GetThisSectionData(marineStatusPointer->HModelController.section_data,marineStatusPointer->My_Weapon->ElevationSection);
				} else {
					clip->flags&=(~(section_data_terminate_here|section_data_notreal));
				}
			}
		}
	}

	if (HModelAnimation_IsFinished(&marineStatusPointer->HModelController)) {
		marineStatusPointer->clipammo=marineStatusPointer->My_Weapon->clip_size;
		return(SRC_Request_Approach);
	} else {
		return(SRC_No_Change);
	}

}

// Execute_MNS_PanicReloading: Runs a drawn marine that is reloading in a panic: he reloads as Execute_MNS_Reloading does, and now and then, when he is not already speaking, he screams (in anger if his mouth is open, otherwise in panic with a panic face); when the animation has finished, the clip is full again and he asks to approach.
static STATE_RETURN_CONDITION Execute_MNS_PanicReloading(STRATEGYBLOCK *sbPtr)
{

	MARINE_STATUS_BLOCK *marineStatusPointer;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
    LOCALASSERT(marineStatusPointer);

	/* zero velocity */
	LOCALASSERT(sbPtr->DynPtr);
	sbPtr->DynPtr->LinVelocity.vx = 0;
	sbPtr->DynPtr->LinVelocity.vy = 0;
	sbPtr->DynPtr->LinVelocity.vz = 0;

	if (!sbPtr->SBdptr) {
		/* We're far... do the timer! */
		ProveHModel_Far(&marineStatusPointer->HModelController,sbPtr);
	}

	/* Scream handling. */
	if (marineStatusPointer->soundHandle2==SOUND_NOACTIVEINDEX) {
		if (marineStatusPointer->incidentFlag) {
			if (Marine_HasHisMouthOpen(sbPtr)) {
				if (marineStatusPointer->My_Weapon->id==MNPCW_MUnarmed) {
					Marine_PanicScream(sbPtr);
				} else {
					Marine_AngryScream(sbPtr);
				}
			} else {
				/* Scream anyway? */
				Marine_PanicScream(sbPtr);
				/* Open the mouth? */
				Marine_AssumePanicExpression(sbPtr);
			}
		}
	}

	/* Clip management. */
	if (marineStatusPointer->My_Weapon->ClipName) {
		SECTION_DATA *clip;
		clip=GetThisSectionData(marineStatusPointer->HModelController.section_data,marineStatusPointer->My_Weapon->ClipName);
		if (clip) {
			/* Now, check keyframe flags. */
			if (marineStatusPointer->HModelController.keyframe_flags&4) {
				/* Vanish it. */
				clip->flags|=(section_data_terminate_here|section_data_notreal);
			}

			if (marineStatusPointer->HModelController.keyframe_flags&1) {
				/* Trim it off. */
				MakeHierarchicalDebris(NULL,clip, &clip->World_Offset, &clip->SecMat,NULL,0);
			}

			if (marineStatusPointer->HModelController.keyframe_flags&2) {
				/* Put it back. */
				if (marineStatusPointer->My_Weapon->id==MNPCW_SADAR) {
					SECTION *root_section;
					/* Heaven help us. */
					clip->flags&=(~(section_data_terminate_here|section_data_notreal));

					root_section=GetNamedHierarchyFromLibrary(marineStatusPointer->My_Weapon->Riffname,marineStatusPointer->My_Weapon->HierarchyName);
					GLOBALASSERT(root_section);

					Transmogrify_HModels(sbPtr,&marineStatusPointer->HModelController,root_section,0,1,1);
					ProveHModel_Far(&marineStatusPointer->HModelController,sbPtr);
					marineStatusPointer->My_Gunflash_Section=GetThisSectionData(marineStatusPointer->HModelController.section_data,marineStatusPointer->My_Weapon->GunflashName);
					marineStatusPointer->My_Elevation_Section=GetThisSectionData(marineStatusPointer->HModelController.section_data,marineStatusPointer->My_Weapon->ElevationSection);
				} else {
					clip->flags&=(~(section_data_terminate_here|section_data_notreal));
				}
			}
		}
	}

	if (HModelAnimation_IsFinished(&marineStatusPointer->HModelController)) {
		marineStatusPointer->clipammo=marineStatusPointer->My_Weapon->clip_size;
		return(SRC_Request_Approach);
	} else {
		return(SRC_No_Change);
	}

}

// Execute_MNS_GetWeapon: Runs a drawn marine that is pulling out his pistol: when the animation has finished, he asks to wait.
static STATE_RETURN_CONDITION Execute_MNS_GetWeapon(STRATEGYBLOCK *sbPtr)
{

	MARINE_STATUS_BLOCK *marineStatusPointer;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
    LOCALASSERT(marineStatusPointer);

	/* zero velocity */
	LOCALASSERT(sbPtr->DynPtr);
	sbPtr->DynPtr->LinVelocity.vx = 0;
	sbPtr->DynPtr->LinVelocity.vy = 0;
	sbPtr->DynPtr->LinVelocity.vz = 0;

	if (!sbPtr->SBdptr) {
		/* We're far... do the timer! */
		ProveHModel_Far(&marineStatusPointer->HModelController,sbPtr);
	}

	if (HModelAnimation_IsFinished(&marineStatusPointer->HModelController)) {
		return(SRC_Request_Wait);
	} else {
		return(SRC_No_Change);
	}

}

// NPCFireMinigun_Core: Fires a marine's minigun for a frame if it has spun up to MINIGUN_MAX_SPEED (then it fires as a rifle does, DischargeLOSWeapon_Core, and it gives 1); if not, nothing is fired and it gives 0.
int NPCFireMinigun_Core(STRATEGYBLOCK *sbPtr) {

	MARINE_STATUS_BLOCK *marineStatusPointer;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
    LOCALASSERT(marineStatusPointer);

	marineStatusPointer->weapon_variable+=(NormalFrameTime<<7);

	if (marineStatusPointer->weapon_variable>=MINIGUN_MAX_SPEED) {

		marineStatusPointer->weapon_variable=MINIGUN_MAX_SPEED;

		/* Fire! */
		DischargeLOSWeapon_Core(sbPtr);

		return(1);
	}

	/* Maintain_Minigun called anyway. */

	return(0);

}


// NPC_Maintain_Minigun: Keeps the barrels of a minigun turning for the frame: when the marine is not firing, the spin slows to MINIGUN_IDLE_SPEED; the animation mgd of the barrels is sped up or slowed down to follow his weapon's spin when it has changed.
void NPC_Maintain_Minigun(STRATEGYBLOCK *sbPtr, DELTA_CONTROLLER *mgd) {

	MARINE_STATUS_BLOCK *marineStatusPointer;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
    LOCALASSERT(marineStatusPointer);

	if (mgd==NULL) {
		return;
	}

   	if ((marineStatusPointer->behaviourState!=MBS_Firing)
   		||(marineStatusPointer->HModelController.Tweening!=Controller_NoTweening)
   		||(marineStatusPointer->HModelController.Playing==0)) {
		/* Not firing. */
		marineStatusPointer->weapon_variable-=(NormalFrameTime<<3);
		if (marineStatusPointer->weapon_variable<MINIGUN_IDLE_SPEED) {
			marineStatusPointer->weapon_variable=MINIGUN_IDLE_SPEED;
		}
	}

	if (marineStatusPointer->weapon_variable!=marineStatusPointer->weapon_variable2) {
		int hmspinrate;

		if (marineStatusPointer->weapon_variable) {

			hmspinrate=DIV_FIXED(ONE_FIXED,marineStatusPointer->weapon_variable);

			Delta_Sequence_ChangeSpeed(mgd,hmspinrate);
			mgd->Playing=1;
		} else {
			mgd->Playing=0;
		}
	}

	marineStatusPointer->weapon_variable2=marineStatusPointer->weapon_variable;

}

// Execute_MNS_DischargeMinigun: Runs a drawn marine firing a minigun: if he cannot see his target after the minimum burst he stops and asks to wait; the barrels spin up first (weapon_variable), and he turns to the target and fires only once they are up to speed (NPCFireMinigun_Core); a marine whose target is dead takes a new one or taunts; when his firing time runs out he asks to fire again if the target is close and approaches if not.
static STATE_RETURN_CONDITION Execute_MNS_DischargeMinigun(STRATEGYBLOCK *sbPtr)
{
	MARINE_STATUS_BLOCK *marineStatusPointer;
	VECTORCH orientationDirn,relPos,relPos2;
	int correctlyOrientated,range;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	/* zero velocity */
	LOCALASSERT(sbPtr->DynPtr);
	sbPtr->DynPtr->LinVelocity.vx = 0;
	sbPtr->DynPtr->LinVelocity.vy = 0;
	sbPtr->DynPtr->LinVelocity.vz = 0;

	marineStatusPointer->HModelController.Playing=1;

	#if MARINE_STATE_PRINT
	textprint("Marine firing... ");
	#endif

	/* first of all, validate this state: if the target suddenly becomes cloaked, then
	we should switch immediately to wait state*/

	if (marineStatusPointer->volleySize<marineStatusPointer->My_Weapon->MinimumBurstSize) {
		/* Keep firing! */
	} else {

		if(!MarineCanSeeTarget(sbPtr))
		{

			/* ... and remove the gunflash */
			if(marineStatusPointer->myGunFlash)
			{
				RemoveNPCGunFlashEffect(marineStatusPointer->myGunFlash);
				marineStatusPointer->myGunFlash = NULL;
			}

			/* .... and stop the sound */
			if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) {
				Sound_Stop(marineStatusPointer->soundHandle);
				Sound_Play(marineStatusPointer->My_Weapon->EndSound,"d",&(sbPtr->DynPtr->Position));
			}

			#if MARINE_STATE_PRINT
			textprint("Returning no target.\n");
			#endif
			marineStatusPointer->lastroundhit=0;
			marineStatusPointer->lasthitsection=NULL;
			return(SRC_Request_Wait);
		}
	}

	if (marineStatusPointer->Target) {
		GLOBALASSERT(marineStatusPointer->Target);
		NPCGetTargetPosition(&(marineStatusPointer->weaponTarget),marineStatusPointer->Target);
		/* Fix weapon target! */
		if (marineStatusPointer->My_Weapon->TargetCallibrationShift) {
			marineStatusPointer->weaponTarget.vx-=MUL_FIXED(sbPtr->DynPtr->OrientMat.mat11,
				marineStatusPointer->My_Weapon->TargetCallibrationShift);
			marineStatusPointer->weaponTarget.vy-=MUL_FIXED(sbPtr->DynPtr->OrientMat.mat12,
				marineStatusPointer->My_Weapon->TargetCallibrationShift);
			marineStatusPointer->weaponTarget.vz-=MUL_FIXED(sbPtr->DynPtr->OrientMat.mat13,
				marineStatusPointer->My_Weapon->TargetCallibrationShift);
		}

		/* Here we must have a target.  Renew suspicion for new arrivals. */
		if (NpcSquad.Squad_Suspicion==0) {
			PointAlert(2,&marineStatusPointer->weaponTarget);
		}
	}
	/* Otherwise, stay facing the same way. */

	/* orientate to firing point first */
	orientationDirn.vx =  marineStatusPointer->weaponTarget.vx - sbPtr->DynPtr->Position.vx;
	orientationDirn.vy = 0;
	orientationDirn.vz = marineStatusPointer->weaponTarget.vz - sbPtr->DynPtr->Position.vz;
	correctlyOrientated = NPCOrientateToVector(sbPtr, &orientationDirn,NPC_TURNRATE,NULL);

	/* I have a cunning plan... */
	{
		DELTA_CONTROLLER *delta;

		delta=Get_Delta_Sequence(&marineStatusPointer->HModelController,"HitDelta");
		if (delta) {
			if (!(DeltaAnimation_IsFinished(delta))) {
				correctlyOrientated=0;
			}
		}
	}
	/* I have another cunning plan... */
	if ((marineStatusPointer->volleySize>0)&&
		(marineStatusPointer->volleySize<marineStatusPointer->My_Weapon->MinimumBurstSize)) {
		correctlyOrientated=1;
	}

	/* we are not correctly orientated to the target: this could happen because we have
	just entered this state, or the target has moved during firing */
	if((!correctlyOrientated)||(marineStatusPointer->HModelController.Tweening!=Controller_NoTweening)) {

		/* stop visual and audio cues: technically, we're not firing at this moment */
		if(marineStatusPointer->myGunFlash)
		{
			RemoveNPCGunFlashEffect(marineStatusPointer->myGunFlash);
			marineStatusPointer->myGunFlash = NULL;
		}

		if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) {
			Sound_Stop(marineStatusPointer->soundHandle);
			Sound_Play(marineStatusPointer->My_Weapon->EndSound,"d",&(sbPtr->DynPtr->Position));
		}
		#if MARINE_STATE_PRINT
		textprint("Turning to face.\n");
		#endif
		marineStatusPointer->lastroundhit=0;
		marineStatusPointer->lasthitsection=NULL;
		return(SRC_No_Change);
	}

	NPCFireMinigun_Core(sbPtr);

	if (marineStatusPointer->Target==NULL) {
		/* Getting out of here! */
		return(SRC_No_Change);
	}

	relPos.vx=(marineStatusPointer->Target->DynPtr->Position.vx)-(sbPtr->DynPtr->Position.vx);
	relPos.vy=(marineStatusPointer->Target->DynPtr->Position.vy)-(sbPtr->DynPtr->Position.vy);
	relPos.vz=(marineStatusPointer->Target->DynPtr->Position.vz)-(sbPtr->DynPtr->Position.vz);

	relPos2.vx=(marineStatusPointer->Target->DynPtr->Position.vx)-(marineStatusPointer->Target->DynPtr->PrevPosition.vx);
	relPos2.vy=(marineStatusPointer->Target->DynPtr->Position.vy)-(marineStatusPointer->Target->DynPtr->PrevPosition.vy);
	relPos2.vz=(marineStatusPointer->Target->DynPtr->Position.vz)-(marineStatusPointer->Target->DynPtr->PrevPosition.vz);

	range=VectorDistance((&marineStatusPointer->Target->DynPtr->Position),(&sbPtr->DynPtr->Position));

	/* Did we get him? */
	if ((NPC_IsDead(marineStatusPointer->Target))
		&&(marineStatusPointer->volleySize>=marineStatusPointer->My_Weapon->MinimumBurstSize)) {
		if (MarineRetreatsInTheFaceOfDanger(sbPtr)) {
			if (Marine_GetNewTarget(&sbPtr->DynPtr->Position,sbPtr)==NULL) {
				/* Huzzah! */
				if(marineStatusPointer->myGunFlash)
				{
					RemoveNPCGunFlashEffect(marineStatusPointer->myGunFlash);
					marineStatusPointer->myGunFlash = NULL;
				}
				if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) {
					Sound_Stop(marineStatusPointer->soundHandle);
					Sound_Play(marineStatusPointer->My_Weapon->EndSound,"d",&(sbPtr->DynPtr->Position));
				}
				marineStatusPointer->lastroundhit=0;
				marineStatusPointer->lasthitsection=NULL;
				return(SRC_Request_Taunt);
			}
		}
	}

	if(marineStatusPointer->stateTimer > 0)	{
		#if MARINE_STATE_PRINT
		textprint("Returning continue at range %d.\n",range);
		#endif
		return(SRC_No_Change);
	}

	if(range < MARINE_CLOSE_APPROACH_DISTANCE)
	{
		/* renew firing, as we are still too close to approach */
		marineStatusPointer->stateTimer = marineStatusPointer->My_Weapon->FiringTime;
		marineStatusPointer->volleySize = 0;
		GLOBALASSERT(marineStatusPointer->Target);
		NPCGetTargetPosition(&(marineStatusPointer->weaponTarget),marineStatusPointer->Target);
		#if MARINE_STATE_PRINT
		textprint("Returning too close renewal at range %d.\n",range);
		#endif

		/* stop visual and audio cues: technically, we're not firing at this moment */
		if(marineStatusPointer->myGunFlash)
		{
			RemoveNPCGunFlashEffect(marineStatusPointer->myGunFlash);
			marineStatusPointer->myGunFlash = NULL;
		}

		if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) {
			Sound_Stop(marineStatusPointer->soundHandle);
			Sound_Play(marineStatusPointer->My_Weapon->EndSound,"d",&(sbPtr->DynPtr->Position));
		}
		if (marineStatusPointer->Android==0) {
			marineStatusPointer->Courage-=(ONE_FIXED>>3);
		}
		return(SRC_Request_Fire);
	}
	else
	{
		/* we are far enough away, so return to approach */

		/* ... and remove the gunflash */
		if(marineStatusPointer->myGunFlash)
		{
			RemoveNPCGunFlashEffect(marineStatusPointer->myGunFlash);
			marineStatusPointer->myGunFlash = NULL;
		}

		/* .... and stop the sound */
		if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) {
			Sound_Stop(marineStatusPointer->soundHandle);
			Sound_Play(marineStatusPointer->My_Weapon->EndSound,"d",&(sbPtr->DynPtr->Position));
		}
		#if MARINE_STATE_PRINT
		textprint("Returning too far termination at range %d.\n",range);
		#endif
		return(SRC_Request_Approach);
	}
	return(SRC_No_Change);
}

// Execute_MNS_NullPanicFire: The panic fire of a weapon that has none: the marine stops and asks to wait.
static STATE_RETURN_CONDITION Execute_MNS_NullPanicFire(STRATEGYBLOCK *sbPtr) {

	/* This MUST exist to redirect weapons with no panic fire. */

	/* zero velocity */
	LOCALASSERT(sbPtr->DynPtr);
	sbPtr->DynPtr->LinVelocity.vx = 0;
	sbPtr->DynPtr->LinVelocity.vy = 0;
	sbPtr->DynPtr->LinVelocity.vz = 0;

	return(SRC_Request_Wait);

}

// Execute_MNS_PanicFireLOSWeapon: Runs a drawn marine firing a rifle in a panic: he stands still and plays the wild fire animation that fits the angle between his gun and his target (0, 22, 45, 67 or 90 degrees, as far as his model has them), and fires volleys as the rifle does, but they are sent along the way his gun points (CastLOSProjectile) with no aim at the target. He asks to reload (in a panic) when the clip is empty, to wait when he has no target and keeps his nerve at an incident (he is then suspicious of where he aimed), and to retreat when his firing time runs out.
static STATE_RETURN_CONDITION Execute_MNS_PanicFireLOSWeapon(STRATEGYBLOCK *sbPtr)
{
	MARINE_STATUS_BLOCK *marineStatusPointer;
	VECTORCH orientationDirn;
	int correctlyOrientated;
	int volleytime,volleyrounds;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	marineStatusPointer->HModelController.Playing=1;

	/* zero velocity */
	LOCALASSERT(sbPtr->DynPtr);
	sbPtr->DynPtr->LinVelocity.vx = 0;
	sbPtr->DynPtr->LinVelocity.vy = 0;
	sbPtr->DynPtr->LinVelocity.vz = 0;

	#if MARINE_STATE_PRINT
	textprint("Marine panic firing... ");
	#endif

	/* Stabilise sequence. */
	if (marineStatusPointer->Target==NULL) {
		if ((marineStatusPointer->HModelController.Sequence_Type!=HMSQT_MarineStand)
			||(marineStatusPointer->HModelController.Sub_Sequence!=MSSS_WildFire_0)) {

			SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineStand,MSSS_WildFire_0,-1,(ONE_FIXED>>3));
		}
	} else {
		int offsetx,offsety,offsetz,offseta,angle1;
		VECTORCH *gunpos;
		int sequence=0;
		/* Pick a sequence based on angle. */

		if (marineStatusPointer->My_Elevation_Section) {
			gunpos=&marineStatusPointer->My_Elevation_Section->World_Offset;
		} else {
			gunpos=&sbPtr->DynPtr->Position;
		}
		/* Aim at Target. */

		offsetx=(marineStatusPointer->Target->DynPtr->Position.vx)-(gunpos->vx);
		offsety=(marineStatusPointer->Target->DynPtr->Position.vz)-(gunpos->vz);
		offseta=-((marineStatusPointer->Target->DynPtr->Position.vy)-(gunpos->vy));

		while( (offsetx>(ONE_FIXED>>2))
			||(offsety>(ONE_FIXED>>2))
			||(offseta>(ONE_FIXED>>2))
			||(offsetx<-(ONE_FIXED>>2))
			||(offsety<-(ONE_FIXED>>2))
			||(offseta<-(ONE_FIXED>>2))) {

			offsetx>>=1;
			offsety>>=1;
			offseta>>=1;

		}

		offsetz=SqRoot32((offsetx*offsetx)+(offsety*offsety));
		angle1=ArcTan(offseta,offsetz);

		if (angle1>=3072) angle1-=4096;
		if (angle1>=2048) angle1=angle1-3072;
		if (angle1>1024) angle1=2048-angle1;

		GLOBALASSERT(angle1>=-1024);
		GLOBALASSERT(angle1<=1024);

		sequence=0;
		/* Now correct for hysteresis... */
		{
			int threshold22,threshold45,threshold67,threshold90,ideal_sequence;

			if (marineStatusPointer->HModelController.Sub_Sequence==MSSS_WildFire_90) {
				threshold22=70;
				threshold45=220;
				threshold67=490;
				threshold90=730;
			} else if (marineStatusPointer->HModelController.Sub_Sequence==MSSS_WildFire_67) {
				threshold22=70;
				threshold45=220;
				threshold67=490;
				threshold90=768;
			} else if (marineStatusPointer->HModelController.Sub_Sequence==MSSS_WildFire_45) {
				threshold22=70;
				threshold45=220;
				threshold67=512;
				threshold90=768;
			} else if (marineStatusPointer->HModelController.Sub_Sequence==MSSS_WildFire_22) {
				threshold22=70;
				threshold45=256;
				threshold67=512;
				threshold90=768;
			} else {
				threshold22=90;
				threshold45=256;
				threshold67=512;
				threshold90=768;
			}

			if (angle1>threshold90) {
				ideal_sequence=4;
			} else if (angle1>threshold67) {
				ideal_sequence=3;
			} else if (angle1>threshold45) {
				ideal_sequence=2;
			} else if (angle1>threshold22) {
				ideal_sequence=1;
			} else {
				ideal_sequence=0;
			}

			sequence=-1;
			while (sequence==-1) {
				switch (ideal_sequence) {
					case 0:
					default:
						sequence=0;
						break;
					case 1:
						if (HModelSequence_Exists(&marineStatusPointer->HModelController,HMSQT_MarineStand,MSSS_WildFire_22)) {
							sequence=1;
						} else {
							ideal_sequence=0;
						}
						break;
					case 2:
						if (HModelSequence_Exists(&marineStatusPointer->HModelController,HMSQT_MarineStand,MSSS_WildFire_45)) {
							sequence=2;
						} else {
							ideal_sequence=1;
						}
						break;
					case 3:
						if (HModelSequence_Exists(&marineStatusPointer->HModelController,HMSQT_MarineStand,MSSS_WildFire_67)) {
							sequence=3;
						} else {
							ideal_sequence=2;
						}
						break;
					case 4:
						if (HModelSequence_Exists(&marineStatusPointer->HModelController,HMSQT_MarineStand,MSSS_WildFire_90)) {
							sequence=4;
						} else {
							ideal_sequence=3;
						}
						break;
				}
			}
		}

		switch (sequence) {
			case 4:
				if ((marineStatusPointer->HModelController.Sequence_Type!=HMSQT_MarineStand)
					||(marineStatusPointer->HModelController.Sub_Sequence!=MSSS_WildFire_90)) {
					SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineStand,MSSS_WildFire_90,-1,(ONE_FIXED>>3));
				}
				break;
			case 3:
				if ((marineStatusPointer->HModelController.Sequence_Type!=HMSQT_MarineStand)
					||(marineStatusPointer->HModelController.Sub_Sequence!=MSSS_WildFire_67)) {
					SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineStand,MSSS_WildFire_67,-1,(ONE_FIXED>>3));
				}
				break;
			case 2:
				if ((marineStatusPointer->HModelController.Sequence_Type!=HMSQT_MarineStand)
					||(marineStatusPointer->HModelController.Sub_Sequence!=MSSS_WildFire_45)) {
					SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineStand,MSSS_WildFire_45,-1,(ONE_FIXED>>3));
				}
				break;
			case 1:
				if ((marineStatusPointer->HModelController.Sequence_Type!=HMSQT_MarineStand)
					||(marineStatusPointer->HModelController.Sub_Sequence!=MSSS_WildFire_22)) {
					SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineStand,MSSS_WildFire_22,-1,(ONE_FIXED>>3));
				}
				break;
			case 0:
			default:
				if ((marineStatusPointer->HModelController.Sequence_Type!=HMSQT_MarineStand)
					||(marineStatusPointer->HModelController.Sub_Sequence!=MSSS_WildFire_0)) {
					SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineStand,MSSS_WildFire_0,-1,(ONE_FIXED>>3));
				}
				break;
		}
	}

	if (marineStatusPointer->clipammo==0) {
		return(SRC_Request_PanicReload);
	}

	/* Scream handling. */
	if (marineStatusPointer->soundHandle2==SOUND_NOACTIVEINDEX) {
		if (marineStatusPointer->incidentFlag) {
			if (Marine_HasHisMouthOpen(sbPtr)) {
				if (marineStatusPointer->My_Weapon->id==MNPCW_MUnarmed) {
					Marine_AngryScream(sbPtr);
				}
			}
		}
	}

	if (marineStatusPointer->Target==NULL) {
		if (marineStatusPointer->incidentFlag) {
			/* Courage roll to stop. */
			if (MarineRetreatsInTheFaceOfDanger(sbPtr)==0) {
				/* Okay, calm down a bit. */
				if(marineStatusPointer->myGunFlash)
				{
					RemoveNPCGunFlashEffect(marineStatusPointer->myGunFlash);
					marineStatusPointer->myGunFlash = NULL;
				}

				if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) {
					Sound_Stop(marineStatusPointer->soundHandle);
					Sound_Play(marineStatusPointer->My_Weapon->EndSound,"d",&(sbPtr->DynPtr->Position));
				}
				/* Try to be suspicious? */
				marineStatusPointer->suspicious=MARINE_PANIC_TIME;
				marineStatusPointer->suspect_point=marineStatusPointer->weaponTarget;
				/* Set this to zero when you get a *new* suspicion. */
				marineStatusPointer->previous_suspicion=0;
				marineStatusPointer->using_squad_suspicion=0;

				return(SRC_Request_Wait);
			}
		}
	} else {
		GLOBALASSERT(marineStatusPointer->Target);

		NPCGetTargetPosition(&(marineStatusPointer->weaponTarget),marineStatusPointer->Target);

		/* orientate to firing point first */
		orientationDirn.vx =  marineStatusPointer->weaponTarget.vx - sbPtr->DynPtr->Position.vx;
		orientationDirn.vy = 0;
		orientationDirn.vz = marineStatusPointer->weaponTarget.vz - sbPtr->DynPtr->Position.vz;
		correctlyOrientated = NPCOrientateToVector(sbPtr, &orientationDirn,NPC_TURNRATE,NULL);
		if (correctlyOrientated) {
			if (MarineCanSeeTarget(sbPtr)) {
				/* Lost target... */
				marineStatusPointer->Target=NULL;
			}
		}
	}

	if (NpcSquad.Squad_Suspicion==0) {
		if (marineStatusPointer->Target) {
			/* Here we must have a target.  Renew suspicion for new arrivals. */
			PointAlert(2,&marineStatusPointer->weaponTarget);
		} else {
			PointAlert(1,&sbPtr->DynPtr->Position);
		}
	}

	/* Wait for end of tweening before we proceed. */
	if (marineStatusPointer->HModelController.Tweening!=Controller_NoTweening) {
		#if 1
		/* stop visual and audio cues: technically, we're not firing at this moment */
		if(marineStatusPointer->myGunFlash)
		{
			RemoveNPCGunFlashEffect(marineStatusPointer->myGunFlash);
			marineStatusPointer->myGunFlash = NULL;
		}
		#endif
		if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) {
			Sound_Stop(marineStatusPointer->soundHandle);
			Sound_Play(marineStatusPointer->My_Weapon->EndSound,"d",&(sbPtr->DynPtr->Position));
		}
		return(SRC_No_Change);
	}

	/* Right.  Correctly orientated or not, we blaze away. */

	/* look after the gun flash */
	if(marineStatusPointer->myGunFlash) {
		MaintainMarineGunFlash(sbPtr);
	} else {
		CreateMarineGunFlash(sbPtr);
	}

	/* look after the sound */
	if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) Sound_Update3d(marineStatusPointer->soundHandle,&(sbPtr->DynPtr->Position));
	else
	{
		Sound_Play(marineStatusPointer->My_Weapon->StartSound,"d",&(sbPtr->DynPtr->Position));
		Sound_Play(marineStatusPointer->My_Weapon->LoopSound,"del",&(sbPtr->DynPtr->Position),&(marineStatusPointer->soundHandle));
	}

	marineStatusPointer->stateTimer -= NormalFrameTime;

	/* Volleysize is now rounds fired this state. */

	volleytime=marineStatusPointer->My_Weapon->FiringTime-marineStatusPointer->stateTimer;
	/* It was that or reverse the state timer for this state. */
	volleyrounds=MUL_FIXED(volleytime,marineStatusPointer->My_Weapon->FiringRate);
	volleyrounds>>=ONE_FIXED_SHIFT;

	volleyrounds-=marineStatusPointer->volleySize;
	marineStatusPointer->volleySize+=volleyrounds;

	LOCALASSERT(volleyrounds>=0);

	if (marineStatusPointer->clipammo!=-1) {
		/* We're counting ammo. */
		if (volleyrounds>marineStatusPointer->clipammo) {
			volleyrounds=marineStatusPointer->clipammo;
		}
		marineStatusPointer->clipammo-=volleyrounds;
		LOCALASSERT(marineStatusPointer->clipammo>=0);
	}

	/* Now fire volleyrounds bullets. */
	if (volleyrounds>0) {
		VECTORCH shotvector;

		shotvector.vx=0;
		shotvector.vy=0;
		shotvector.vz=65535;
		RotateVector(&shotvector,&marineStatusPointer->My_Gunflash_Section->SecMat);

		CastLOSProjectile(sbPtr,&marineStatusPointer->My_Gunflash_Section->World_Offset,&shotvector, marineStatusPointer->My_Weapon->Ammo_Type, volleyrounds,1);

	}

	/* Now, consider termination. */

	if (marineStatusPointer->incidentFlag) {
		if (MarineRetreatsInTheFaceOfDanger(sbPtr)) {
			/* Two consecutive tests... */
			if (MarineRetreatsInTheFaceOfDanger(sbPtr)) {

				/* stop visual and audio cues: technically, we're not firing at this moment */
				if(marineStatusPointer->myGunFlash)
				{
					RemoveNPCGunFlashEffect(marineStatusPointer->myGunFlash);
					marineStatusPointer->myGunFlash = NULL;
				}

				if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) {
					Sound_Stop(marineStatusPointer->soundHandle);
					Sound_Play(marineStatusPointer->My_Weapon->EndSound,"d",&(sbPtr->DynPtr->Position));
				}
				return(SRC_Request_Retreat);
			}
		}
	}

	return(SRC_No_Change);

}

// Execute_MNS_PanicFireFlamethrower: Runs a drawn marine firing a flame thrower in a panic: he stands still, plays the wild fire animation, and the flame goes where his gun points. He asks to pull his pistol or reload in a panic when the clip is empty, to wait when he has no target and keeps his nerve at an incident (he is then suspicious of where he aimed), and to retreat when his firing time runs out.
static STATE_RETURN_CONDITION Execute_MNS_PanicFireFlamethrower(STRATEGYBLOCK *sbPtr)
{
	MARINE_STATUS_BLOCK *marineStatusPointer;
	VECTORCH orientationDirn;
	int correctlyOrientated;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	marineStatusPointer->HModelController.Playing=1;

	/* zero velocity */
	LOCALASSERT(sbPtr->DynPtr);
	sbPtr->DynPtr->LinVelocity.vx = 0;
	sbPtr->DynPtr->LinVelocity.vy = 0;
	sbPtr->DynPtr->LinVelocity.vz = 0;

	#if MARINE_STATE_PRINT
	textprint("Marine panic firing... ");
	#endif

	/* Stabilise sequence. */
	if (marineStatusPointer->Target==NULL) {
		if ((marineStatusPointer->HModelController.Sequence_Type!=HMSQT_MarineStand)
			||(marineStatusPointer->HModelController.Sub_Sequence!=MSSS_WildFire_0)) {

			SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineStand,MSSS_WildFire_0,-1,(ONE_FIXED>>3));
		}
	} else {
		int offsetx,offsety,offsetz,offseta,angle1;
		VECTORCH *gunpos;
		int sequence=0;
		/* Pick a sequence based on angle. */

		if (marineStatusPointer->My_Elevation_Section) {
			gunpos=&marineStatusPointer->My_Elevation_Section->World_Offset;
		} else {
			gunpos=&sbPtr->DynPtr->Position;
		}
		/* Aim at Target. */

		offsetx=(marineStatusPointer->Target->DynPtr->Position.vx)-(gunpos->vx);
		offsety=(marineStatusPointer->Target->DynPtr->Position.vz)-(gunpos->vz);
		offseta=-((marineStatusPointer->Target->DynPtr->Position.vy)-(gunpos->vy));

		while( (offsetx>(ONE_FIXED>>2))
			||(offsety>(ONE_FIXED>>2))
			||(offseta>(ONE_FIXED>>2))
			||(offsetx<-(ONE_FIXED>>2))
			||(offsety<-(ONE_FIXED>>2))
			||(offseta<-(ONE_FIXED>>2))) {

			offsetx>>=1;
			offsety>>=1;
			offseta>>=1;

		}

		offsetz=SqRoot32((offsetx*offsetx)+(offsety*offsety));
		angle1=ArcTan(offseta,offsetz);

		if (angle1>=3072) angle1-=4096;
		if (angle1>=2048) angle1=angle1-3072;
		if (angle1>1024) angle1=2048-angle1;

		GLOBALASSERT(angle1>=-1024);
		GLOBALASSERT(angle1<=1024);

		sequence=0;
		/* Now correct for hysteresis... */
		{
			int highthreshold,topthreshold;

			if (marineStatusPointer->HModelController.Sub_Sequence==MSSS_WildFire_90) {
				highthreshold=90;
				topthreshold=(1024-300);
			} else if (marineStatusPointer->HModelController.Sub_Sequence==MSSS_WildFire_45) {
				highthreshold=90;
				topthreshold=(1024-256);
			} else {
				highthreshold=128;
				topthreshold=(1024-256);
			}

			if (angle1>topthreshold) {
				if (HModelSequence_Exists(&marineStatusPointer->HModelController,HMSQT_MarineStand,MSSS_WildFire_90)) {
					sequence=2;
				} else {
					sequence=0;
				}
			} else if (angle1>highthreshold) { //Was 256!
				if (HModelSequence_Exists(&marineStatusPointer->HModelController,HMSQT_MarineStand,MSSS_WildFire_45)) {
					sequence=1;
				} else {
					sequence=0;
				}
			} else {
				sequence=0;
			}
		}

		switch (sequence) {
			case 2:
				/* Escape for civvie flamethrower here? */
				if ((marineStatusPointer->HModelController.Sequence_Type!=HMSQT_MarineStand)
					||(marineStatusPointer->HModelController.Sub_Sequence!=MSSS_WildFire_90)) {
					SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineStand,MSSS_WildFire_90,-1,(ONE_FIXED>>3));
				}
				break;
			case 1:
				if ((marineStatusPointer->HModelController.Sequence_Type!=HMSQT_MarineStand)
					||(marineStatusPointer->HModelController.Sub_Sequence!=MSSS_WildFire_45)) {
					SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineStand,MSSS_WildFire_45,-1,(ONE_FIXED>>3));
				}
				break;
			case 0:
			default:
				if ((marineStatusPointer->HModelController.Sequence_Type!=HMSQT_MarineStand)
					||(marineStatusPointer->HModelController.Sub_Sequence!=MSSS_WildFire_0)) {
					SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineStand,MSSS_WildFire_0,-1,(ONE_FIXED>>3));
				}
				break;
		}
	}

	if (marineStatusPointer->Target==NULL) {
		if (marineStatusPointer->incidentFlag) {
			/* Courage roll to stop. */
			if (MarineRetreatsInTheFaceOfDanger(sbPtr)==0) {
				/* Okay, calm down a bit. */
				if(marineStatusPointer->myGunFlash)
				{
					RemoveNPCGunFlashEffect(marineStatusPointer->myGunFlash);
					marineStatusPointer->myGunFlash = NULL;
				}

				if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) {
					Sound_Stop(marineStatusPointer->soundHandle);
					Sound_Play(marineStatusPointer->My_Weapon->EndSound,"d",&(sbPtr->DynPtr->Position));
				}
				/* Try to be suspicious? */
				marineStatusPointer->suspicious=MARINE_PANIC_TIME;
				marineStatusPointer->suspect_point=marineStatusPointer->weaponTarget;
				/* Set this to zero when you get a *new* suspicion. */
				marineStatusPointer->previous_suspicion=0;
				marineStatusPointer->using_squad_suspicion=0;

				return(SRC_Request_Wait);
			}
		}
	} else {
		GLOBALASSERT(marineStatusPointer->Target);

		NPCGetTargetPosition(&(marineStatusPointer->weaponTarget),marineStatusPointer->Target);

		/* orientate to firing point first */
		orientationDirn.vx =  marineStatusPointer->weaponTarget.vx - sbPtr->DynPtr->Position.vx;
		orientationDirn.vy = 0;
		orientationDirn.vz = marineStatusPointer->weaponTarget.vz - sbPtr->DynPtr->Position.vz;
		correctlyOrientated = NPCOrientateToVector(sbPtr, &orientationDirn,NPC_TURNRATE,NULL);

		if (correctlyOrientated) {
			if (MarineCanSeeTarget(sbPtr)) {
				/* Lost target... */
				marineStatusPointer->Target=NULL;
			}
		}
	}

	if (marineStatusPointer->clipammo==0) {
		if (MarineRetreatsInTheFaceOfDanger(sbPtr)) {
			if (marineStatusPointer->My_Weapon->ARealMarine) {
				return(SRC_Request_PullPistol);
			} else {
				return(SRC_Request_PanicReload);
			}
		} else {
			return(SRC_Request_PanicReload);
		}
	}

	/* Scream handling. */
	if (marineStatusPointer->soundHandle2==SOUND_NOACTIVEINDEX) {
		if (marineStatusPointer->incidentFlag) {
			if (Marine_HasHisMouthOpen(sbPtr)) {
				if (marineStatusPointer->My_Weapon->id==MNPCW_MUnarmed) {
					Marine_AngryScream(sbPtr);
				}
			}
		}
	}

	if (NpcSquad.Squad_Suspicion==0) {
		if (marineStatusPointer->Target) {
			/* Here we must have a target.  Renew suspicion for new arrivals. */
			PointAlert(2,&marineStatusPointer->weaponTarget);
		} else {
			PointAlert(1,&sbPtr->DynPtr->Position);
		}
	}

	/* Wait for end of tweening before we proceed. */
	if (marineStatusPointer->HModelController.Tweening!=Controller_NoTweening) {
		#if 1
		/* stop visual and audio cues: technically, we're not firing at this moment */
		if(marineStatusPointer->myGunFlash)
		{
			RemoveNPCGunFlashEffect(marineStatusPointer->myGunFlash);
			marineStatusPointer->myGunFlash = NULL;
		}
		#endif
		if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) {
			Sound_Stop(marineStatusPointer->soundHandle);
			Sound_Play(marineStatusPointer->My_Weapon->EndSound,"d",&(sbPtr->DynPtr->Position));
		}
		return(SRC_No_Change);
	}

	/* Right.  Correctly orientated or not, we blaze away. */

	/* look after the gun flash */
	if(marineStatusPointer->myGunFlash) {
		/* No gunflash, neither. */
		RemoveNPCGunFlashEffect(marineStatusPointer->myGunFlash);
	}

	/* look after the sound */
	if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) Sound_Update3d(marineStatusPointer->soundHandle,&(sbPtr->DynPtr->Position));
	else
	{
		Sound_Play(marineStatusPointer->My_Weapon->StartSound,"d",&(sbPtr->DynPtr->Position));
		Sound_Play(marineStatusPointer->My_Weapon->LoopSound,"del",&(sbPtr->DynPtr->Position),&(marineStatusPointer->soundHandle));
	}

	marineStatusPointer->stateTimer -= NormalFrameTime;

	MarineFireFlameThrower(sbPtr);

	/* Lighting? */
	if (sbPtr->SBdptr) {
		AddLightingEffectToObject(sbPtr->SBdptr,LFX_MUZZLEFLASH);
	}

	if (marineStatusPointer->clipammo>0) {
		marineStatusPointer->clipammo-=NormalFrameTime;
		if (marineStatusPointer->clipammo<0) {
			marineStatusPointer->clipammo=0;
		}
	}

	/* Now, consider termination. */

	if (marineStatusPointer->incidentFlag) {
		if (MarineRetreatsInTheFaceOfDanger(sbPtr)) {
			/* Two consecutive tests... */
			if (MarineRetreatsInTheFaceOfDanger(sbPtr)) {

				/* stop visual and audio cues: technically, we're not firing at this moment */
				if(marineStatusPointer->myGunFlash)
				{
					RemoveNPCGunFlashEffect(marineStatusPointer->myGunFlash);
					marineStatusPointer->myGunFlash = NULL;
				}

				if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) {
					Sound_Stop(marineStatusPointer->soundHandle);
					Sound_Play(marineStatusPointer->My_Weapon->EndSound,"d",&(sbPtr->DynPtr->Position));
				}
				return(SRC_Request_Retreat);
			}
		}
	}

	return(SRC_No_Change);

}

// Marine_SwitchExpression: Changes the face of a marine to expression number state (0 neutral, 1 grimace, 2 panic, 3 to 5 the same with the eyes shut, 6 and 7 the winks) by changing the animation of the texture on his head, and ends any blink.
void Marine_SwitchExpression(STRATEGYBLOCK *sbPtr,int state) {

	MARINE_STATUS_BLOCK *marineStatusPointer;
	SECTION_DATA *head;
	TXACTRLBLK *tacb;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	head=GetThisSectionData(marineStatusPointer->HModelController.section_data,"head");

	marineStatusPointer->Expression=state;
	marineStatusPointer->Blink=-1;

	if (head) {
		if ((head->flags&section_data_notreal)==0) {

			tacb=head->tac_ptr;

			while (tacb) {
				tacb->tac_sequence = state ;
				tacb->tac_txah_s = GetTxAnimHeaderFromShape(tacb, head->ShapeNum);

				tacb=tacb->tac_next;
			}
		}
	}
}

// Execute_MNS_PanicFireGL: Runs a drawn marine firing a grenade launcher in a panic: he stands still, plays the wild fire animation, and shoots grenades (CreateGrenadeKernel) from his muzzle where his gun points. He asks to reload in a panic or pull his pistol when the clip is empty, to wait when he has no target and keeps his nerve at an incident (he is then suspicious of where he aimed), and to retreat when his firing time runs out.
static STATE_RETURN_CONDITION Execute_MNS_PanicFireGL(STRATEGYBLOCK *sbPtr)
{
	MARINE_STATUS_BLOCK *marineStatusPointer;
	VECTORCH orientationDirn;
	int correctlyOrientated;
	int keyframeflags,a;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	/* zero velocity */
	LOCALASSERT(sbPtr->DynPtr);
	sbPtr->DynPtr->LinVelocity.vx = 0;
	sbPtr->DynPtr->LinVelocity.vy = 0;
	sbPtr->DynPtr->LinVelocity.vz = 0;

	marineStatusPointer->HModelController.Playing=1;

	#if MARINE_STATE_PRINT
	textprint("Marine panic firing... ");
	#endif

	/* Stabilise sequence. */
	if (marineStatusPointer->Target==NULL) {
		if ((marineStatusPointer->HModelController.Sequence_Type!=HMSQT_MarineStand)
			||(marineStatusPointer->HModelController.Sub_Sequence!=MSSS_WildFire_0)) {

			SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineStand,MSSS_WildFire_0,-1,(ONE_FIXED>>3));
		}
	} else {
		int offsetx,offsety,offsetz,offseta,angle1;
		VECTORCH *gunpos;
		int sequence=0;
		/* Pick a sequence based on angle. */

		if (marineStatusPointer->My_Elevation_Section) {
			gunpos=&marineStatusPointer->My_Elevation_Section->World_Offset;
		} else {
			gunpos=&sbPtr->DynPtr->Position;
		}
		/* Aim at Target. */

		offsetx=(marineStatusPointer->Target->DynPtr->Position.vx)-(gunpos->vx);
		offsety=(marineStatusPointer->Target->DynPtr->Position.vz)-(gunpos->vz);
		offseta=-((marineStatusPointer->Target->DynPtr->Position.vy)-(gunpos->vy));

		while( (offsetx>(ONE_FIXED>>2))
			||(offsety>(ONE_FIXED>>2))
			||(offseta>(ONE_FIXED>>2))
			||(offsetx<-(ONE_FIXED>>2))
			||(offsety<-(ONE_FIXED>>2))
			||(offseta<-(ONE_FIXED>>2))) {

			offsetx>>=1;
			offsety>>=1;
			offseta>>=1;

		}

		offsetz=SqRoot32((offsetx*offsetx)+(offsety*offsety));
		angle1=ArcTan(offseta,offsetz);

		if (angle1>=3072) angle1-=4096;
		if (angle1>=2048) angle1=angle1-3072;
		if (angle1>1024) angle1=2048-angle1;

		GLOBALASSERT(angle1>=-1024);
		GLOBALASSERT(angle1<=1024);

		sequence=0;
		/* Now correct for hysteresis... */
		{
			int highthreshold,topthreshold;

			if (marineStatusPointer->HModelController.Sub_Sequence==MSSS_WildFire_90) {
				highthreshold=90;
				topthreshold=(1024-300);
			} else if (marineStatusPointer->HModelController.Sub_Sequence==MSSS_WildFire_45) {
				highthreshold=90;
				topthreshold=(1024-256);
			} else {
				highthreshold=128;
				topthreshold=(1024-256);
			}

			if (angle1>topthreshold) {
				if (HModelSequence_Exists(&marineStatusPointer->HModelController,HMSQT_MarineStand,MSSS_WildFire_90)) {
					sequence=2;
				} else {
					sequence=0;
				}
			} else if (angle1>highthreshold) { //Was 256!
				if (HModelSequence_Exists(&marineStatusPointer->HModelController,HMSQT_MarineStand,MSSS_WildFire_45)) {
					sequence=1;
				} else {
					sequence=0;
				}
			} else {
				sequence=0;
			}
		}

		switch (sequence) {
			case 2:
				/* Escape for civvie flamethrower here? */
				if ((marineStatusPointer->HModelController.Sequence_Type!=HMSQT_MarineStand)
					||(marineStatusPointer->HModelController.Sub_Sequence!=MSSS_WildFire_90)) {
					SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineStand,MSSS_WildFire_90,-1,(ONE_FIXED>>3));
				}
				break;
			case 1:
				if ((marineStatusPointer->HModelController.Sequence_Type!=HMSQT_MarineStand)
					||(marineStatusPointer->HModelController.Sub_Sequence!=MSSS_WildFire_45)) {
					SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineStand,MSSS_WildFire_45,-1,(ONE_FIXED>>3));
				}
				break;
			case 0:
			default:
				if ((marineStatusPointer->HModelController.Sequence_Type!=HMSQT_MarineStand)
					||(marineStatusPointer->HModelController.Sub_Sequence!=MSSS_WildFire_0)) {
					SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineStand,MSSS_WildFire_0,-1,(ONE_FIXED>>3));
				}
				break;
		}
	}

	if (marineStatusPointer->Target==NULL) {
		if (marineStatusPointer->incidentFlag) {
			/* Courage roll to stop. */
			if (MarineRetreatsInTheFaceOfDanger(sbPtr)==0) {
				/* Okay, calm down a bit. */
				if(marineStatusPointer->myGunFlash)
				{
					RemoveNPCGunFlashEffect(marineStatusPointer->myGunFlash);
					marineStatusPointer->myGunFlash = NULL;
				}

				if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) {
					Sound_Stop(marineStatusPointer->soundHandle);
					Sound_Play(marineStatusPointer->My_Weapon->EndSound,"d",&(sbPtr->DynPtr->Position));
				}
				/* Try to be suspicious? */
				marineStatusPointer->suspicious=MARINE_PANIC_TIME;
				marineStatusPointer->suspect_point=marineStatusPointer->weaponTarget;
				/* Set this to zero when you get a *new* suspicion. */
				marineStatusPointer->previous_suspicion=0;
				marineStatusPointer->using_squad_suspicion=0;

				return(SRC_Request_Wait);
			}
		}
	} else {
		GLOBALASSERT(marineStatusPointer->Target);

		NPCGetTargetPosition(&(marineStatusPointer->weaponTarget),marineStatusPointer->Target);

		/* orientate to firing point first */
		orientationDirn.vx =  marineStatusPointer->weaponTarget.vx - sbPtr->DynPtr->Position.vx;
		orientationDirn.vy = 0;
		orientationDirn.vz = marineStatusPointer->weaponTarget.vz - sbPtr->DynPtr->Position.vz;
		correctlyOrientated = NPCOrientateToVector(sbPtr, &orientationDirn,NPC_TURNRATE,NULL);

		if (correctlyOrientated) {
			if (MarineCanSeeTarget(sbPtr)) {
				/* Lost target... */
				marineStatusPointer->Target=NULL;
			}
		}
	}

	if (marineStatusPointer->clipammo==0) {
		/* Reload here. */
		return(SRC_Request_PanicReload);
	}

	/* Scream handling. */
	if (marineStatusPointer->soundHandle2==SOUND_NOACTIVEINDEX) {
		if (marineStatusPointer->incidentFlag) {
			if (Marine_HasHisMouthOpen(sbPtr)) {
				if (marineStatusPointer->My_Weapon->id==MNPCW_MUnarmed) {
					Marine_AngryScream(sbPtr);
				}
			}
		}
	}

	if (NpcSquad.Squad_Suspicion==0) {
		if (marineStatusPointer->Target) {
			/* Here we must have a target.  Renew suspicion for new arrivals. */
			PointAlert(2,&marineStatusPointer->weaponTarget);
		} else {
			PointAlert(1,&sbPtr->DynPtr->Position);
		}
	}

	/* Wait for end of tweening before we proceed. */
	if (marineStatusPointer->HModelController.Tweening!=Controller_NoTweening) {
		#if 1
		/* stop visual and audio cues: technically, we're not firing at this moment */
		if(marineStatusPointer->myGunFlash)
		{
			RemoveNPCGunFlashEffect(marineStatusPointer->myGunFlash);
			marineStatusPointer->myGunFlash = NULL;
		}
		#endif
		if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) {
			Sound_Stop(marineStatusPointer->soundHandle);
			Sound_Play(marineStatusPointer->My_Weapon->EndSound,"d",&(sbPtr->DynPtr->Position));
		}
		return(SRC_No_Change);
	}

	/* Stop cues anyway? */
	if(marineStatusPointer->myGunFlash) {
		RemoveNPCGunFlashEffect(marineStatusPointer->myGunFlash);
		marineStatusPointer->myGunFlash = NULL;
	}
	if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) {
		Sound_Stop(marineStatusPointer->soundHandle);
		Sound_Play(marineStatusPointer->My_Weapon->EndSound,"d",&(sbPtr->DynPtr->Position));
	}

	if (marineStatusPointer->Target) {
		int range;

		range=VectorDistance((&marineStatusPointer->Target->DynPtr->Position),(&sbPtr->DynPtr->Position));

		/* Are they, by some chance, really close? */
		if (range<marineStatusPointer->My_Weapon->MinRange) {
			if (!(MarineRetreatsInTheFaceOfDanger(sbPtr))) {
				/* Stay cool. */
				return(SRC_Request_PullPistol);
			}
			/* Probably can't flee... :-) */
		}
	}

	/* Right.  Correctly orientated or not, we blaze away. */

	keyframeflags=marineStatusPointer->HModelController.keyframe_flags>>1;

	/* I know there are only four firing points... */
	for (a=0; a<4; a++) {
		if (keyframeflags&1) {
			/* Fire a grenade! */

			/* look after the gun flash */
			if(marineStatusPointer->myGunFlash) MaintainMarineGunFlash(sbPtr);
			else CreateMarineGunFlash(sbPtr);

			/* look after the sound */
			if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) Sound_Update3d(marineStatusPointer->soundHandle,&(sbPtr->DynPtr->Position));
			else {
				Sound_Play(marineStatusPointer->My_Weapon->StartSound,"d",&(sbPtr->DynPtr->Position));
				Sound_Play(marineStatusPointer->My_Weapon->LoopSound,"del",&(sbPtr->DynPtr->Position),&(marineStatusPointer->soundHandle));
			}

			LOCALASSERT(marineStatusPointer->My_Gunflash_Section);
			CreateGrenadeKernel(I_BehaviourGrenade, &marineStatusPointer->My_Gunflash_Section->World_Offset, &marineStatusPointer->My_Gunflash_Section->SecMat,0);
			if (marineStatusPointer->clipammo>0) {
				marineStatusPointer->clipammo--;
			}
		}
		keyframeflags>>=1;
	}
	/* ...and they are all identical. */

	/* Now, consider termination. */

	if (marineStatusPointer->incidentFlag) {
		if (MarineRetreatsInTheFaceOfDanger(sbPtr)) {
			/* Two consecutive tests... */
			if (MarineRetreatsInTheFaceOfDanger(sbPtr)) {

				/* stop visual and audio cues: technically, we're not firing at this moment */
				if(marineStatusPointer->myGunFlash)
				{
					RemoveNPCGunFlashEffect(marineStatusPointer->myGunFlash);
					marineStatusPointer->myGunFlash = NULL;
				}

				if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) {
					Sound_Stop(marineStatusPointer->soundHandle);
					Sound_Play(marineStatusPointer->My_Weapon->EndSound,"d",&(sbPtr->DynPtr->Position));
				}
				return(SRC_Request_Retreat);
			}
		}
	}

	return(SRC_No_Change);

}

// Execute_MNS_PanicFireMinigun: Runs a drawn marine firing a minigun in a panic: he stands still, plays the wild fire animation and fires when the barrels are up to speed. He asks to pull his pistol or reload in a panic when the clip is empty, to wait when he has no target and keeps his nerve at an incident (he is then suspicious of where he aimed), and to retreat when his firing time runs out.
static STATE_RETURN_CONDITION Execute_MNS_PanicFireMinigun(STRATEGYBLOCK *sbPtr)
{
	MARINE_STATUS_BLOCK *marineStatusPointer;
	VECTORCH orientationDirn;
	int correctlyOrientated;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	marineStatusPointer->HModelController.Playing=1;

	#if MARINE_STATE_PRINT
	textprint("Marine panic firing... ");
	#endif

	/* zero velocity */
	LOCALASSERT(sbPtr->DynPtr);
	sbPtr->DynPtr->LinVelocity.vx = 0;
	sbPtr->DynPtr->LinVelocity.vy = 0;
	sbPtr->DynPtr->LinVelocity.vz = 0;

	/* Stabilise sequence. */
	if (marineStatusPointer->Target==NULL) {
		if ((marineStatusPointer->HModelController.Sequence_Type!=HMSQT_MarineStand)
			||(marineStatusPointer->HModelController.Sub_Sequence!=MSSS_WildFire_0)) {

			SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineStand,MSSS_WildFire_0,-1,(ONE_FIXED>>3));
		}
	} else {
		int offsetx,offsety,offsetz,offseta,angle1;
		VECTORCH *gunpos;
		int sequence=0;
		/* Pick a sequence based on angle. */

		if (marineStatusPointer->My_Elevation_Section) {
			gunpos=&marineStatusPointer->My_Elevation_Section->World_Offset;
		} else {
			gunpos=&sbPtr->DynPtr->Position;
		}
		/* Aim at Target. */

		offsetx=(marineStatusPointer->Target->DynPtr->Position.vx)-(gunpos->vx);
		offsety=(marineStatusPointer->Target->DynPtr->Position.vz)-(gunpos->vz);
		offseta=-((marineStatusPointer->Target->DynPtr->Position.vy)-(gunpos->vy));

		while( (offsetx>(ONE_FIXED>>2))
			||(offsety>(ONE_FIXED>>2))
			||(offseta>(ONE_FIXED>>2))
			||(offsetx<-(ONE_FIXED>>2))
			||(offsety<-(ONE_FIXED>>2))
			||(offseta<-(ONE_FIXED>>2))) {

			offsetx>>=1;
			offsety>>=1;
			offseta>>=1;

		}

		offsetz=SqRoot32((offsetx*offsetx)+(offsety*offsety));
		angle1=ArcTan(offseta,offsetz);

		if (angle1>=3072) angle1-=4096;
		if (angle1>=2048) angle1=angle1-3072;
		if (angle1>1024) angle1=2048-angle1;

		GLOBALASSERT(angle1>=-1024);
		GLOBALASSERT(angle1<=1024);

		sequence=0;
		/* Now correct for hysteresis... */
		{
			int highthreshold,topthreshold;

			if (marineStatusPointer->HModelController.Sub_Sequence==MSSS_WildFire_90) {
				highthreshold=90;
				topthreshold=(1024-300);
			} else if (marineStatusPointer->HModelController.Sub_Sequence==MSSS_WildFire_45) {
				highthreshold=90;
				topthreshold=(1024-256);
			} else {
				highthreshold=128;
				topthreshold=(1024-256);
			}

			if (angle1>topthreshold) {
				if (HModelSequence_Exists(&marineStatusPointer->HModelController,HMSQT_MarineStand,MSSS_WildFire_90)) {
					sequence=2;
				} else {
					sequence=0;
				}
			} else if (angle1>highthreshold) { //Was 256!
				if (HModelSequence_Exists(&marineStatusPointer->HModelController,HMSQT_MarineStand,MSSS_WildFire_45)) {
					sequence=1;
				} else {
					sequence=0;
				}
			} else {
				sequence=0;
			}
		}

		switch (sequence) {
			case 2:
				if ((marineStatusPointer->HModelController.Sequence_Type!=HMSQT_MarineStand)
					||(marineStatusPointer->HModelController.Sub_Sequence!=MSSS_WildFire_90)) {
					SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineStand,MSSS_WildFire_90,-1,(ONE_FIXED>>3));
				}
				break;
			case 1:
				if ((marineStatusPointer->HModelController.Sequence_Type!=HMSQT_MarineStand)
					||(marineStatusPointer->HModelController.Sub_Sequence!=MSSS_WildFire_45)) {
					SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineStand,MSSS_WildFire_45,-1,(ONE_FIXED>>3));
				}
				break;
			case 0:
			default:
				if ((marineStatusPointer->HModelController.Sequence_Type!=HMSQT_MarineStand)
					||(marineStatusPointer->HModelController.Sub_Sequence!=MSSS_WildFire_0)) {
					SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineStand,MSSS_WildFire_0,-1,(ONE_FIXED>>3));
				}
				break;
		}
	}

	if (marineStatusPointer->clipammo==0) {
		if (MarineRetreatsInTheFaceOfDanger(sbPtr)) {
			return(SRC_Request_PullPistol);
		} else {
			return(SRC_Request_PanicReload);
		}
	}

	/* Scream handling. */
	if (marineStatusPointer->soundHandle2==SOUND_NOACTIVEINDEX) {
		if (marineStatusPointer->incidentFlag) {
			if (Marine_HasHisMouthOpen(sbPtr)) {
				if (marineStatusPointer->My_Weapon->id==MNPCW_MUnarmed) {
					Marine_AngryScream(sbPtr);
				}
			}
		}
	}

	if ((marineStatusPointer->Target==NULL)&&(marineStatusPointer->volleySize>=marineStatusPointer->My_Weapon->MinimumBurstSize)) {
		if (marineStatusPointer->incidentFlag) {
			/* Courage roll to stop. */
			if (MarineRetreatsInTheFaceOfDanger(sbPtr)==0) {
				/* Okay, calm down a bit. */
				if(marineStatusPointer->myGunFlash)
				{
					RemoveNPCGunFlashEffect(marineStatusPointer->myGunFlash);
					marineStatusPointer->myGunFlash = NULL;
				}

				if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) {
					Sound_Stop(marineStatusPointer->soundHandle);
					Sound_Play(marineStatusPointer->My_Weapon->EndSound,"d",&(sbPtr->DynPtr->Position));
				}
				/* Try to be suspicious? */
				marineStatusPointer->suspicious=MARINE_PANIC_TIME;
				marineStatusPointer->suspect_point=marineStatusPointer->weaponTarget;
				/* Set this to zero when you get a *new* suspicion. */
				marineStatusPointer->previous_suspicion=0;
				marineStatusPointer->using_squad_suspicion=0;

				return(SRC_Request_Wait);
			}
		}
	} else {
		if (marineStatusPointer->Target) {

			NPCGetTargetPosition(&(marineStatusPointer->weaponTarget),marineStatusPointer->Target);

			/* orientate to firing point first */
			orientationDirn.vx =  marineStatusPointer->weaponTarget.vx - sbPtr->DynPtr->Position.vx;
			orientationDirn.vy = 0;
			orientationDirn.vz = marineStatusPointer->weaponTarget.vz - sbPtr->DynPtr->Position.vz;
			correctlyOrientated = NPCOrientateToVector(sbPtr, &orientationDirn,NPC_TURNRATE,NULL);

			if (correctlyOrientated) {
				if (MarineCanSeeTarget(sbPtr)) {
					/* Lost target... */
					marineStatusPointer->Target=NULL;
				}
			}
		} else {
			/* Who cares! */
			correctlyOrientated=1;
		}
	}

	if (NpcSquad.Squad_Suspicion==0) {
		if (marineStatusPointer->Target) {
			/* Here we must have a target.  Renew suspicion for new arrivals. */
			PointAlert(2,&marineStatusPointer->weaponTarget);
		} else {
			PointAlert(1,&sbPtr->DynPtr->Position);
		}
	}

	/* Wait for end of tweening before we proceed. */
	if (marineStatusPointer->HModelController.Tweening!=Controller_NoTweening) {
		#if 1
		/* stop visual and audio cues: technically, we're not firing at this moment */
		if(marineStatusPointer->myGunFlash)
		{
			RemoveNPCGunFlashEffect(marineStatusPointer->myGunFlash);
			marineStatusPointer->myGunFlash = NULL;
		}
		#endif
		if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) {
			Sound_Stop(marineStatusPointer->soundHandle);
			Sound_Play(marineStatusPointer->My_Weapon->EndSound,"d",&(sbPtr->DynPtr->Position));
		}
		return(SRC_No_Change);
	}

	/* Right.  Correctly orientated or not, we blaze away. */

	NPCFireMinigun_Core(sbPtr);

	/* Now, consider termination. */

	if (marineStatusPointer->volleySize<MINIGUN_MINIMUM_BURST) {
		/* Can't terminate yet. */
		return(SRC_No_Change);
	}

	if (marineStatusPointer->incidentFlag) {
		if (MarineRetreatsInTheFaceOfDanger(sbPtr)) {
			/* Two consecutive tests... */
			if (MarineRetreatsInTheFaceOfDanger(sbPtr)) {

				/* stop visual and audio cues: technically, we're not firing at this moment */
				if(marineStatusPointer->myGunFlash)
				{
					RemoveNPCGunFlashEffect(marineStatusPointer->myGunFlash);
					marineStatusPointer->myGunFlash = NULL;
				}

				if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) {
					Sound_Stop(marineStatusPointer->soundHandle);
					Sound_Play(marineStatusPointer->My_Weapon->EndSound,"d",&(sbPtr->DynPtr->Position));
				}
				return(SRC_Request_Retreat);
			}
		}
	}

	return(SRC_No_Change);

}

// Execute_MNS_PanicFirePistol: Runs a drawn marine firing a pistol in a panic: he stands still, plays the wild fire animation and fires one round at a time where his gun points (CastLOSProjectile). He asks to reload in a panic when the clip is empty, to wait when he has no target and keeps his nerve at an incident (he is then suspicious of where he aimed), and to retreat when his firing time runs out.
static STATE_RETURN_CONDITION Execute_MNS_PanicFirePistol(STRATEGYBLOCK *sbPtr)
{
	MARINE_STATUS_BLOCK *marineStatusPointer;
	VECTORCH orientationDirn;
	int correctlyOrientated;
	int a,keyframeflags;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	marineStatusPointer->HModelController.Playing=1;

	#if MARINE_STATE_PRINT
	textprint("Marine panic firing... ");
	#endif

	/* zero velocity */
	LOCALASSERT(sbPtr->DynPtr);
	sbPtr->DynPtr->LinVelocity.vx = 0;
	sbPtr->DynPtr->LinVelocity.vy = 0;
	sbPtr->DynPtr->LinVelocity.vz = 0;

	/* Stabilise sequence. */
	if (marineStatusPointer->Target==NULL) {
		if ((marineStatusPointer->HModelController.Sequence_Type!=HMSQT_MarineStand)
			||(marineStatusPointer->HModelController.Sub_Sequence!=MSSS_WildFire_0)) {

			SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineStand,MSSS_WildFire_0,-1,(ONE_FIXED>>3));
		}
	} else {
		int offsetx,offsety,offsetz,offseta,angle1;
		VECTORCH *gunpos;
		int sequence=0;
		/* Pick a sequence based on angle. */

		if (marineStatusPointer->My_Elevation_Section) {
			gunpos=&marineStatusPointer->My_Elevation_Section->World_Offset;
		} else {
			gunpos=&sbPtr->DynPtr->Position;
		}
		/* Aim at Target. */

		offsetx=(marineStatusPointer->Target->DynPtr->Position.vx)-(gunpos->vx);
		offsety=(marineStatusPointer->Target->DynPtr->Position.vz)-(gunpos->vz);
		offseta=-((marineStatusPointer->Target->DynPtr->Position.vy)-(gunpos->vy));

		while( (offsetx>(ONE_FIXED>>2))
			||(offsety>(ONE_FIXED>>2))
			||(offseta>(ONE_FIXED>>2))
			||(offsetx<-(ONE_FIXED>>2))
			||(offsety<-(ONE_FIXED>>2))
			||(offseta<-(ONE_FIXED>>2))) {

			offsetx>>=1;
			offsety>>=1;
			offseta>>=1;

		}

		offsetz=SqRoot32((offsetx*offsetx)+(offsety*offsety));
		angle1=ArcTan(offseta,offsetz);

		if (angle1>=3072) angle1-=4096;
		if (angle1>=2048) angle1=angle1-3072;
		if (angle1>1024) angle1=2048-angle1;

		GLOBALASSERT(angle1>=-1024);
		GLOBALASSERT(angle1<=1024);

		sequence=0;
		/* Now correct for hysteresis... */
		{
			int highthreshold,topthreshold;

			if (marineStatusPointer->HModelController.Sub_Sequence==MSSS_WildFire_90) {
				highthreshold=90;
				topthreshold=(1024-300);
			} else if (marineStatusPointer->HModelController.Sub_Sequence==MSSS_WildFire_45) {
				highthreshold=90;
				topthreshold=(1024-256);
			} else {
				highthreshold=128;
				topthreshold=(1024-256);
			}

			if (angle1>topthreshold) {
				if (HModelSequence_Exists(&marineStatusPointer->HModelController,HMSQT_MarineStand,MSSS_WildFire_90)) {
					sequence=2;
				} else {
					sequence=0;
				}
			} else if (angle1>highthreshold) { //Was 256!
				if (HModelSequence_Exists(&marineStatusPointer->HModelController,HMSQT_MarineStand,MSSS_WildFire_45)) {
					sequence=1;
				} else {
					sequence=0;
				}
			} else {
				sequence=0;
			}
		}

		switch (sequence) {
			case 2:
				/* Escape for civvie flamethrower here? */
				if ((marineStatusPointer->HModelController.Sequence_Type!=HMSQT_MarineStand)
					||(marineStatusPointer->HModelController.Sub_Sequence!=MSSS_WildFire_90)) {
					SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineStand,MSSS_WildFire_90,-1,(ONE_FIXED>>3));
				}
				break;
			case 1:
				if ((marineStatusPointer->HModelController.Sequence_Type!=HMSQT_MarineStand)
					||(marineStatusPointer->HModelController.Sub_Sequence!=MSSS_WildFire_45)) {
					SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineStand,MSSS_WildFire_45,-1,(ONE_FIXED>>3));
				}
				break;
			case 0:
			default:
				if ((marineStatusPointer->HModelController.Sequence_Type!=HMSQT_MarineStand)
					||(marineStatusPointer->HModelController.Sub_Sequence!=MSSS_WildFire_0)) {
					SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineStand,MSSS_WildFire_0,-1,(ONE_FIXED>>3));
				}
				break;
		}
	}

	if (marineStatusPointer->clipammo==0) {
		return(SRC_Request_PanicReload);
	}

	/* Scream handling. */
	if (marineStatusPointer->soundHandle2==SOUND_NOACTIVEINDEX) {
		if (marineStatusPointer->incidentFlag) {
			if (Marine_HasHisMouthOpen(sbPtr)) {
				if (marineStatusPointer->My_Weapon->id==MNPCW_MUnarmed) {
					Marine_AngryScream(sbPtr);
				}
			}
		}
	}

	if (marineStatusPointer->Target==NULL) {
		if (marineStatusPointer->incidentFlag) {
			/* Courage roll to stop. */
			if (MarineRetreatsInTheFaceOfDanger(sbPtr)==0) {
				/* Okay, calm down a bit. */
				if(marineStatusPointer->myGunFlash)
				{
					RemoveNPCGunFlashEffect(marineStatusPointer->myGunFlash);
					marineStatusPointer->myGunFlash = NULL;
				}

				if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) {
					Sound_Stop(marineStatusPointer->soundHandle);
					Sound_Play(marineStatusPointer->My_Weapon->EndSound,"d",&(sbPtr->DynPtr->Position));
				}
				/* Try to be suspicious? */
				marineStatusPointer->suspicious=MARINE_PANIC_TIME;
				marineStatusPointer->suspect_point=marineStatusPointer->weaponTarget;
				/* Set this to zero when you get a *new* suspicion. */
				marineStatusPointer->previous_suspicion=0;
				marineStatusPointer->using_squad_suspicion=0;

				return(SRC_Request_Wait);
			}
		}
	} else {
		GLOBALASSERT(marineStatusPointer->Target);

		NPCGetTargetPosition(&(marineStatusPointer->weaponTarget),marineStatusPointer->Target);
		/* Fix weapon target! */
		if (marineStatusPointer->My_Weapon->TargetCallibrationShift) {
			marineStatusPointer->weaponTarget.vx-=MUL_FIXED(sbPtr->DynPtr->OrientMat.mat11,
				marineStatusPointer->My_Weapon->TargetCallibrationShift);
			marineStatusPointer->weaponTarget.vy-=MUL_FIXED(sbPtr->DynPtr->OrientMat.mat12,
				marineStatusPointer->My_Weapon->TargetCallibrationShift);
			marineStatusPointer->weaponTarget.vz-=MUL_FIXED(sbPtr->DynPtr->OrientMat.mat13,
				marineStatusPointer->My_Weapon->TargetCallibrationShift);
		}

		/* orientate to firing point first */
		orientationDirn.vx =  marineStatusPointer->weaponTarget.vx - sbPtr->DynPtr->Position.vx;
		orientationDirn.vy = 0;
		orientationDirn.vz = marineStatusPointer->weaponTarget.vz - sbPtr->DynPtr->Position.vz;
		correctlyOrientated = NPCOrientateToVector(sbPtr, &orientationDirn,NPC_TURNRATE,NULL);

		if (correctlyOrientated) {
			if (MarineCanSeeTarget(sbPtr)) {
				/* Lost target... */
				marineStatusPointer->Target=NULL;
			}
		}
	}

	if (NpcSquad.Squad_Suspicion==0) {
		if (marineStatusPointer->Target) {
			/* Here we must have a target.  Renew suspicion for new arrivals. */
			PointAlert(2,&marineStatusPointer->weaponTarget);
		} else {
			PointAlert(1,&sbPtr->DynPtr->Position);
		}
	}

	/* Wait for end of tweening before we proceed. */
	if (marineStatusPointer->HModelController.Tweening!=Controller_NoTweening) {
		#if 1
		/* stop visual and audio cues: technically, we're not firing at this moment */
		if(marineStatusPointer->myGunFlash)
		{
			RemoveNPCGunFlashEffect(marineStatusPointer->myGunFlash);
			marineStatusPointer->myGunFlash = NULL;
		}
		#endif
		if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) {
			Sound_Stop(marineStatusPointer->soundHandle);
			Sound_Play(marineStatusPointer->My_Weapon->EndSound,"d",&(sbPtr->DynPtr->Position));
		}
		return(SRC_No_Change);
	}

	/* Stop cues anyway? */
	if(marineStatusPointer->myGunFlash) {
		RemoveNPCGunFlashEffect(marineStatusPointer->myGunFlash);
		marineStatusPointer->myGunFlash = NULL;
	}
	if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) {
		Sound_Stop(marineStatusPointer->soundHandle);
		Sound_Play(marineStatusPointer->My_Weapon->EndSound,"d",&(sbPtr->DynPtr->Position));
	}

	/* Right.  Correctly orientated or not, we blaze away. */

	keyframeflags=marineStatusPointer->HModelController.keyframe_flags>>1;

	/* I know there are only six possible firing points... */
	for (a=0; a<6; a++) {
		if ((keyframeflags&1)||((a==0)&&(marineStatusPointer->HModelController.Tweening==Controller_EndTweening))) {
			/* Fire a shot. */

			/* look after the gun flash */
			if(marineStatusPointer->myGunFlash) MaintainMarineGunFlash(sbPtr);
			else CreateMarineGunFlash(sbPtr);

			/* look after the sound */
			if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) Sound_Update3d(marineStatusPointer->soundHandle,&(sbPtr->DynPtr->Position));
			else {
				Sound_Play(marineStatusPointer->My_Weapon->StartSound,"d",&(sbPtr->DynPtr->Position));
				Sound_Play(marineStatusPointer->My_Weapon->LoopSound,"del",&(sbPtr->DynPtr->Position),&(marineStatusPointer->soundHandle));
			}

			{
				VECTORCH shotvector;

				shotvector.vx=0;
				shotvector.vy=0;
				shotvector.vz=65535;
				RotateVector(&shotvector,&marineStatusPointer->My_Gunflash_Section->SecMat);

				CastLOSProjectile(sbPtr,&marineStatusPointer->My_Gunflash_Section->World_Offset,&shotvector, marineStatusPointer->My_Weapon->Ammo_Type, 1,1);
				if (marineStatusPointer->clipammo>0) {
					marineStatusPointer->clipammo--;
				}
			}
		}
		keyframeflags>>=1;
	}
	/* ...and they are all identical. */

	/* Now, consider termination. */

	if (marineStatusPointer->incidentFlag) {
		if (MarineRetreatsInTheFaceOfDanger(sbPtr)) {
			/* Two consecutive tests... */
			if (MarineRetreatsInTheFaceOfDanger(sbPtr)) {

				/* stop visual and audio cues: technically, we're not firing at this moment */
				if(marineStatusPointer->myGunFlash)
				{
					RemoveNPCGunFlashEffect(marineStatusPointer->myGunFlash);
					marineStatusPointer->myGunFlash = NULL;
				}

				if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) {
					Sound_Stop(marineStatusPointer->soundHandle);
					Sound_Play(marineStatusPointer->My_Weapon->EndSound,"d",&(sbPtr->DynPtr->Position));
				}
				return(SRC_Request_Retreat);
			}
		}
	}

	return(SRC_No_Change);

}

// Execute_MNS_PanicFireShotgun: Runs a drawn marine firing a shotgun in a panic: he stands still, plays the wild fire animation and fires the pellets of ShotgunBlast where his gun points. He asks to reload in a panic when the clip is empty, to wait when he has no target and keeps his nerve at an incident (he is then suspicious of where he aimed), and to retreat when his firing time runs out.
static STATE_RETURN_CONDITION Execute_MNS_PanicFireShotgun(STRATEGYBLOCK *sbPtr)
{
	MARINE_STATUS_BLOCK *marineStatusPointer;
	VECTORCH orientationDirn;
	int correctlyOrientated;
	int keyframeflags,a,b;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	marineStatusPointer->HModelController.Playing=1;

	#if MARINE_STATE_PRINT
	textprint("Marine panic firing... ");
	#endif

	/* zero velocity */
	LOCALASSERT(sbPtr->DynPtr);
	sbPtr->DynPtr->LinVelocity.vx = 0;
	sbPtr->DynPtr->LinVelocity.vy = 0;
	sbPtr->DynPtr->LinVelocity.vz = 0;

	/* Stabilise sequence. */
	if (marineStatusPointer->Target==NULL) {
		if ((marineStatusPointer->HModelController.Sequence_Type!=HMSQT_MarineStand)
			||(marineStatusPointer->HModelController.Sub_Sequence!=MSSS_WildFire_0)) {

			SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineStand,MSSS_WildFire_0,-1,(ONE_FIXED>>3));
		}
	} else {
		int offsetx,offsety,offsetz,offseta,angle1;
		VECTORCH *gunpos;
		int sequence=0;
		/* Pick a sequence based on angle. */

		if (marineStatusPointer->My_Elevation_Section) {
			gunpos=&marineStatusPointer->My_Elevation_Section->World_Offset;
		} else {
			gunpos=&sbPtr->DynPtr->Position;
		}
		/* Aim at Target. */

		offsetx=(marineStatusPointer->Target->DynPtr->Position.vx)-(gunpos->vx);
		offsety=(marineStatusPointer->Target->DynPtr->Position.vz)-(gunpos->vz);
		offseta=-((marineStatusPointer->Target->DynPtr->Position.vy)-(gunpos->vy));

		while( (offsetx>(ONE_FIXED>>2))
			||(offsety>(ONE_FIXED>>2))
			||(offseta>(ONE_FIXED>>2))
			||(offsetx<-(ONE_FIXED>>2))
			||(offsety<-(ONE_FIXED>>2))
			||(offseta<-(ONE_FIXED>>2))) {

			offsetx>>=1;
			offsety>>=1;
			offseta>>=1;

		}

		offsetz=SqRoot32((offsetx*offsetx)+(offsety*offsety));
		angle1=ArcTan(offseta,offsetz);

		if (angle1>=3072) angle1-=4096;
		if (angle1>=2048) angle1=angle1-3072;
		if (angle1>1024) angle1=2048-angle1;

		GLOBALASSERT(angle1>=-1024);
		GLOBALASSERT(angle1<=1024);

		sequence=0;
		/* Now correct for hysteresis... */
		{
			int highthreshold,topthreshold;

			if (marineStatusPointer->HModelController.Sub_Sequence==MSSS_WildFire_90) {
				highthreshold=90;
				topthreshold=(1024-300);
			} else if (marineStatusPointer->HModelController.Sub_Sequence==MSSS_WildFire_45) {
				highthreshold=90;
				topthreshold=(1024-256);
			} else {
				highthreshold=128;
				topthreshold=(1024-256);
			}

			if (angle1>topthreshold) {
				if (HModelSequence_Exists(&marineStatusPointer->HModelController,HMSQT_MarineStand,MSSS_WildFire_90)) {
					sequence=2;
				} else {
					sequence=0;
				}
			} else if (angle1>highthreshold) { //Was 256!
				if (HModelSequence_Exists(&marineStatusPointer->HModelController,HMSQT_MarineStand,MSSS_WildFire_45)) {
					sequence=1;
				} else {
					sequence=0;
				}
			} else {
				sequence=0;
			}
		}

		switch (sequence) {
			case 2:
				/* Escape for civvie flamethrower here? */
				if ((marineStatusPointer->HModelController.Sequence_Type!=HMSQT_MarineStand)
					||(marineStatusPointer->HModelController.Sub_Sequence!=MSSS_WildFire_90)) {
					SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineStand,MSSS_WildFire_90,-1,(ONE_FIXED>>3));
				}
				break;
			case 1:
				if ((marineStatusPointer->HModelController.Sequence_Type!=HMSQT_MarineStand)
					||(marineStatusPointer->HModelController.Sub_Sequence!=MSSS_WildFire_45)) {
					SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineStand,MSSS_WildFire_45,-1,(ONE_FIXED>>3));
				}
				break;
			case 0:
			default:
				if ((marineStatusPointer->HModelController.Sequence_Type!=HMSQT_MarineStand)
					||(marineStatusPointer->HModelController.Sub_Sequence!=MSSS_WildFire_0)) {
					SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineStand,MSSS_WildFire_0,-1,(ONE_FIXED>>3));
				}
				break;
		}
	}

	if (marineStatusPointer->clipammo==0) {
		return(SRC_Request_PanicReload);
	}

	/* Scream handling. */
	if (marineStatusPointer->soundHandle2==SOUND_NOACTIVEINDEX) {
		if (marineStatusPointer->incidentFlag) {
			if (Marine_HasHisMouthOpen(sbPtr)) {
				if (marineStatusPointer->My_Weapon->id==MNPCW_MUnarmed) {
					Marine_AngryScream(sbPtr);
				}
			}
		}
	}

	if (marineStatusPointer->Target==NULL) {
		if (marineStatusPointer->incidentFlag) {
			/* Courage roll to stop. */
			if (MarineRetreatsInTheFaceOfDanger(sbPtr)==0) {
				/* Okay, calm down a bit. */
				if(marineStatusPointer->myGunFlash)
				{
					RemoveNPCGunFlashEffect(marineStatusPointer->myGunFlash);
					marineStatusPointer->myGunFlash = NULL;
				}

				if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) {
					Sound_Stop(marineStatusPointer->soundHandle);
					Sound_Play(marineStatusPointer->My_Weapon->EndSound,"d",&(sbPtr->DynPtr->Position));
				}
				/* Try to be suspicious? */
				marineStatusPointer->suspicious=MARINE_PANIC_TIME;
				marineStatusPointer->suspect_point=marineStatusPointer->weaponTarget;
				/* Set this to zero when you get a *new* suspicion. */
				marineStatusPointer->previous_suspicion=0;
				marineStatusPointer->using_squad_suspicion=0;

				return(SRC_Request_Wait);
			}
		}
	} else {
		GLOBALASSERT(marineStatusPointer->Target);

		NPCGetTargetPosition(&(marineStatusPointer->weaponTarget),marineStatusPointer->Target);

		/* orientate to firing point first */
		orientationDirn.vx =  marineStatusPointer->weaponTarget.vx - sbPtr->DynPtr->Position.vx;
		orientationDirn.vy = 0;
		orientationDirn.vz = marineStatusPointer->weaponTarget.vz - sbPtr->DynPtr->Position.vz;
		correctlyOrientated = NPCOrientateToVector(sbPtr, &orientationDirn,NPC_TURNRATE,NULL);

		if (correctlyOrientated) {
			if (MarineCanSeeTarget(sbPtr)) {
				/* Lost target... */
				marineStatusPointer->Target=NULL;
			}
		}
	}

	if (NpcSquad.Squad_Suspicion==0) {
		if (marineStatusPointer->Target) {
			/* Here we must have a target.  Renew suspicion for new arrivals. */
			PointAlert(2,&marineStatusPointer->weaponTarget);
		} else {
			PointAlert(1,&sbPtr->DynPtr->Position);
		}
	}

	/* Wait for end of tweening before we proceed. */
	if (marineStatusPointer->HModelController.Tweening!=Controller_NoTweening) {
		#if 1
		/* stop visual and audio cues: technically, we're not firing at this moment */
		if(marineStatusPointer->myGunFlash)
		{
			RemoveNPCGunFlashEffect(marineStatusPointer->myGunFlash);
			marineStatusPointer->myGunFlash = NULL;
		}
		#endif
		if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) {
			Sound_Stop(marineStatusPointer->soundHandle);
			Sound_Play(marineStatusPointer->My_Weapon->EndSound,"d",&(sbPtr->DynPtr->Position));
		}
		return(SRC_No_Change);
	}

	/* Stop cues anyway? */
	if(marineStatusPointer->myGunFlash) {
		RemoveNPCGunFlashEffect(marineStatusPointer->myGunFlash);
		marineStatusPointer->myGunFlash = NULL;
	}
	if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) {
		Sound_Stop(marineStatusPointer->soundHandle);
		Sound_Play(marineStatusPointer->My_Weapon->EndSound,"d",&(sbPtr->DynPtr->Position));
	}

	/* Right.  Correctly orientated or not, we blaze away. */

	keyframeflags=marineStatusPointer->HModelController.keyframe_flags>>1;

	/* I know there are only three firing points... */
	for (a=0; a<3; a++) {
		if (keyframeflags&1) {

			/* look after the gun flash */
			if(marineStatusPointer->myGunFlash) MaintainMarineGunFlash(sbPtr);
			else CreateMarineGunFlash(sbPtr);

			/* look after the sound */
			if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) Sound_Update3d(marineStatusPointer->soundHandle,&(sbPtr->DynPtr->Position));
			else {
				Sound_Play(marineStatusPointer->My_Weapon->StartSound,"d",&(sbPtr->DynPtr->Position));
				Sound_Play(marineStatusPointer->My_Weapon->LoopSound,"del",&(sbPtr->DynPtr->Position),&(marineStatusPointer->soundHandle));
			}

			/* Now hit the target with a shotgun blast. */

			b=0;

			while (ShotgunBlast[b].vz>0) {
				VECTORCH world_vec;

				RotateAndCopyVector(&ShotgunBlast[b],&world_vec,&marineStatusPointer->My_Gunflash_Section->SecMat);
				CastLOSProjectile(sbPtr,&marineStatusPointer->My_Gunflash_Section->World_Offset,&world_vec, marineStatusPointer->My_Weapon->Ammo_Type, 1,0);

				b++;
			}
			if (marineStatusPointer->clipammo>0) {
				marineStatusPointer->clipammo--;
			}
		}
		keyframeflags>>=1;
	}
	/* ...and they are all identical. */

	/* Now, consider termination. */

	if (marineStatusPointer->incidentFlag) {
		if (MarineRetreatsInTheFaceOfDanger(sbPtr)) {
			/* Two consecutive tests... */
			if (MarineRetreatsInTheFaceOfDanger(sbPtr)) {

				/* stop visual and audio cues: technically, we're not firing at this moment */
				if(marineStatusPointer->myGunFlash)
				{
					RemoveNPCGunFlashEffect(marineStatusPointer->myGunFlash);
					marineStatusPointer->myGunFlash = NULL;
				}

				if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) {
					Sound_Stop(marineStatusPointer->soundHandle);
					Sound_Play(marineStatusPointer->My_Weapon->EndSound,"d",&(sbPtr->DynPtr->Position));
				}
				return(SRC_Request_Retreat);
			}
		}
	}

	return(SRC_No_Change);

}

// Marine_EnterExtremePanicAnimation: Starts a panic animation of a marine who has lost his nerve, the sort that fires wildly: the wild fire at 90 degrees, 45 degrees or straight ahead, one in three each.
static void Marine_EnterExtremePanicAnimation(STRATEGYBLOCK *sbPtr) {

	if ((FastRandom()&65535)<21845) {
		SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineStand,MSSS_WildFire_90,-1,(ONE_FIXED>>1));
	} else if ((FastRandom()&65535)<21845) {
		SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineStand,MSSS_WildFire_45,-1,(ONE_FIXED>>1));
	} else {
		SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineStand,MSSS_WildFire_0,-1,(ONE_FIXED>>1));
	}

}

// Marine_EnterLesserPanicAnimation: Starts a lesser panic animation, for a marine with nothing to fire (one of two, half and half).
static void Marine_EnterLesserPanicAnimation(STRATEGYBLOCK *sbPtr) {

	if ((FastRandom()&65535)<32767) {
		SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineStand,MSSS_Panic_One,-1,(ONE_FIXED>>1));
	} else {
		SetMarineAnimationSequence_Null(sbPtr,HMSQT_MarineStand,MSSS_Panic_Two,-1,(ONE_FIXED>>1));
	}

}

// Execute_MNS_PanicFireUnarmed: Runs a drawn marine with no weapon who is in a panic: he stands still and plays panic animations, a wild one (fire in the air) if he loses his nerve (MarineRetreatsInTheFaceOfDanger) or a threat is closer than 3000 (his courage drops), a lesser one if not. He turns to face his target, and the squad is alerted where it is; he sobs when his mouth is open and looks panicked otherwise. With no target, at an incident he becomes suspicious of where he last aimed, and asks to wait once a lesser panic animation has played; and at an incident, once the lesser panic animation is playing, he asks to retreat (his courage drops if he had just started it).
static STATE_RETURN_CONDITION Execute_MNS_PanicFireUnarmed(STRATEGYBLOCK *sbPtr)
{
	MARINE_STATUS_BLOCK *marineStatusPointer;
	VECTORCH orientationDirn;

	/* Also known as... gibber in terror. */

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	marineStatusPointer->HModelController.Playing=1;

	#if MARINE_STATE_PRINT
	textprint("Marine panic firing... ");
	#endif

	/* zero velocity */
	LOCALASSERT(sbPtr->DynPtr);
	sbPtr->DynPtr->LinVelocity.vx = 0;
	sbPtr->DynPtr->LinVelocity.vy = 0;
	sbPtr->DynPtr->LinVelocity.vz = 0;

	/* Firstly, are we trying to retreat? */
	if (marineStatusPointer->internalState==1) {
		/* Wait for tweening to finish... */
		if (marineStatusPointer->HModelController.Tweening==Controller_NoTweening) {
			/* Then the first incidentFlag we get, we're outta here. */
			if (marineStatusPointer->incidentFlag) {
				return(SRC_Request_Retreat);
			}
		}
		return(SRC_No_Change);
	}

	/* Stabilise sequence. */
	if ((marineStatusPointer->HModelController.Sequence_Type!=HMSQT_MarineStand)
		||((marineStatusPointer->HModelController.Sub_Sequence!=MSSS_WildFire_0)
			&&(marineStatusPointer->HModelController.Sub_Sequence!=MSSS_WildFire_45)
			&&(marineStatusPointer->HModelController.Sub_Sequence!=MSSS_WildFire_90))) {

		/* If we're not in one of the 'extreme panic' animations, are we in one of the others? */
		if ((marineStatusPointer->HModelController.Sequence_Type!=HMSQT_MarineStand)
			||((marineStatusPointer->HModelController.Sub_Sequence!=MSSS_Panic_One)
				&&(marineStatusPointer->HModelController.Sub_Sequence!=MSSS_Panic_Two))) {
			/* No, we're not.  See which level of panic to go into... */
			if (MarineRetreatsInTheFaceOfDanger(sbPtr)) {
				/* It's PaNiC tImE! */
				Marine_EnterExtremePanicAnimation(sbPtr);
			} else {
				/* Just look worried. */
				Marine_EnterLesserPanicAnimation(sbPtr);
			}
		} else {
			/* Yes, we are.  Is it getting worse? */
			int range;
			STRATEGYBLOCK *threat;

			if (marineStatusPointer->incidentFlag) {

				threat=Marine_GetNewTarget(&sbPtr->DynPtr->Position,sbPtr);
				if (threat) {
					range=VectorDistance(&sbPtr->DynPtr->Position,&threat->DynPtr->Position);
				} else {
					range=100000;
				}

				if ((MarineRetreatsInTheFaceOfDanger(sbPtr))||(range<3000)) {
					if (range<3000) {
						if (marineStatusPointer->Android==0) {
							marineStatusPointer->Courage-=5000;
						}
					}
					Marine_EnterExtremePanicAnimation(sbPtr);
				} else {
					/* Feeling really brave? */
					if (MarineRetreatsInTheFaceOfDanger(sbPtr)==0) {
						Marine_QueueGrimaceExpression(sbPtr);
					}
				}
			}
			/* Else remain as you were. */
		}
	} else {
		/* We are in extreme panic.  Is it getting better? */
		if (marineStatusPointer->incidentFlag) {
			if ((FastRandom()&65535)<13107) {
				if (!(MarineRetreatsInTheFaceOfDanger(sbPtr))) {
					if (!(MarineRetreatsInTheFaceOfDanger(sbPtr))) {
						/* Two consecutive tests. */
						Marine_EnterLesserPanicAnimation(sbPtr);
					}
				}
			}
		}
		/* Enforce panic expression, too. */
		Marine_QueuePanicExpression(sbPtr);
	}

	if (marineStatusPointer->Target==NULL) {
		/* Civvies with courage 0 get a bonus to shut up... */
		if (marineStatusPointer->Courage==0) {
			/* No reason to block this for Androids. */
			marineStatusPointer->Courage=5000;
		}

		if (marineStatusPointer->incidentFlag) {
			/* Courage roll to stop. */
			if (MarineRetreatsInTheFaceOfDanger(sbPtr)==0) {
				/* Okay, calm down a bit. */
				if(marineStatusPointer->myGunFlash)
				{
					RemoveNPCGunFlashEffect(marineStatusPointer->myGunFlash);
					marineStatusPointer->myGunFlash = NULL;
				}

				if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) {
					Sound_Stop(marineStatusPointer->soundHandle);
					Sound_Play(marineStatusPointer->My_Weapon->EndSound,"d",&(sbPtr->DynPtr->Position));
				}
				/* Try to be suspicious? */
				marineStatusPointer->suspicious=MARINE_PANIC_TIME;
				marineStatusPointer->suspect_point=marineStatusPointer->weaponTarget;
				/* Set this to zero when you get a *new* suspicion. */
				marineStatusPointer->previous_suspicion=0;
				marineStatusPointer->using_squad_suspicion=0;

				if ((marineStatusPointer->HModelController.Sequence_Type!=HMSQT_MarineStand)
					||((marineStatusPointer->HModelController.Sub_Sequence!=MSSS_Panic_One)
						&&(marineStatusPointer->HModelController.Sub_Sequence!=MSSS_Panic_Two))) {
					Marine_EnterLesserPanicAnimation(sbPtr);
					return(SRC_No_Change);
				} else {
					return(SRC_Request_Wait);
				}
			}
		}
	} else {
		GLOBALASSERT(marineStatusPointer->Target);
		NPCGetTargetPosition(&(marineStatusPointer->weaponTarget),marineStatusPointer->Target);

		/* May as well keep an eye out. */
		orientationDirn.vx =  marineStatusPointer->weaponTarget.vx - sbPtr->DynPtr->Position.vx;
		orientationDirn.vy = 0;
		orientationDirn.vz = marineStatusPointer->weaponTarget.vz - sbPtr->DynPtr->Position.vz;
		#if 0
		correctlyOrientated = NPCOrientateToVector(sbPtr, &orientationDirn,NPC_TURNRATE,NULL);
		#endif
	}

	/* Scream handling. */
	if (marineStatusPointer->soundHandle2==SOUND_NOACTIVEINDEX) {
		if (marineStatusPointer->incidentFlag) {
			if (Marine_HasHisMouthOpen(sbPtr)) {
				Marine_Sobbing(sbPtr);
			} else {
				/* Start yelling again? */
				if (MarineRetreatsInTheFaceOfDanger(sbPtr)) {
					Marine_QueuePanicExpression(sbPtr);
				}
			}
		}
	}

	if (NpcSquad.Squad_Suspicion==0) {
		if (marineStatusPointer->Target) {
			/* Here we must have a target.  Renew suspicion for new arrivals. */
			PointAlert(2,&marineStatusPointer->weaponTarget);
		} else {
			PointAlert(1,&sbPtr->DynPtr->Position);
		}
	}

	/* Wait for end of tweening before we proceed. */
	if (marineStatusPointer->HModelController.Tweening!=Controller_NoTweening) {
		#if 1
		/* stop visual and audio cues: technically, we're not firing at this moment */
		if(marineStatusPointer->myGunFlash)
		{
			RemoveNPCGunFlashEffect(marineStatusPointer->myGunFlash);
			marineStatusPointer->myGunFlash = NULL;
		}
		#endif
		if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) {
			Sound_Stop(marineStatusPointer->soundHandle);
			Sound_Play(marineStatusPointer->My_Weapon->EndSound,"d",&(sbPtr->DynPtr->Position));
		}
		return(SRC_No_Change);
	}

	/* No functionality in here... */

	marineStatusPointer->stateTimer -= NormalFrameTime;

	/* Now, consider termination. */

	if (marineStatusPointer->incidentFlag) {
		if ((FastRandom()&65535)<13107) {
			if ((!(MarineRetreatsInTheFaceOfDanger(sbPtr)))
				||(!(MarineRetreatsInTheFaceOfDanger(sbPtr)))) {
				/* Two chances... */

				/* stop visual and audio cues: technically, we're not firing at this moment */
				if(marineStatusPointer->myGunFlash)
				{
					RemoveNPCGunFlashEffect(marineStatusPointer->myGunFlash);
					marineStatusPointer->myGunFlash = NULL;
				}

				if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) {
					Sound_Stop(marineStatusPointer->soundHandle);
					Sound_Play(marineStatusPointer->My_Weapon->EndSound,"d",&(sbPtr->DynPtr->Position));
				}
				if ((marineStatusPointer->HModelController.Sequence_Type!=HMSQT_MarineStand)
					||((marineStatusPointer->HModelController.Sub_Sequence!=MSSS_Panic_One)
						&&(marineStatusPointer->HModelController.Sub_Sequence!=MSSS_Panic_Two))) {
					Marine_EnterLesserPanicAnimation(sbPtr);
					marineStatusPointer->internalState=1;
					/* This is a bit pre-emptive, but never mind. */
					if (marineStatusPointer->Android==0) {
						marineStatusPointer->Courage-=5000;
					}
					return(SRC_No_Change);
				} else {
					return(SRC_Request_Retreat);
				}
			}
		}
	}

	return(SRC_No_Change);
}

// Marine_AssumeNeutralExpression: Puts a marine's face to neutral, or, if he is blinking, to the neutral blink.
void Marine_AssumeNeutralExpression(STRATEGYBLOCK *sbPtr) {

	MARINE_STATUS_BLOCK *marineStatusPointer;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	if ((marineStatusPointer->Expression>2)&&(marineStatusPointer->Expression<6)) {
		/* In a blink. */
		Marine_SwitchExpression(sbPtr,3);
		if (marineStatusPointer->Blink<0) {
			/* Dunno why, but you never know. */
			marineStatusPointer->Blink=0;
		}
	} else {
		/* Not in a blink. */
		Marine_SwitchExpression(sbPtr,0);
	}
}

// Marine_AssumeGrimaceExpression: Puts a marine's face to a grimace, or, if he is blinking, to the grimace blink.
void Marine_AssumeGrimaceExpression(STRATEGYBLOCK *sbPtr) {

	MARINE_STATUS_BLOCK *marineStatusPointer;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	if ((marineStatusPointer->Expression>2)&&(marineStatusPointer->Expression<6)) {
		/* In a blink. */
		Marine_SwitchExpression(sbPtr,4);
		if (marineStatusPointer->Blink<0) {
			/* Dunno why, but you never know. */
			marineStatusPointer->Blink=0;
		}
	} else {
		/* Not in a blink. */
		Marine_SwitchExpression(sbPtr,1);
	}
}

// Marine_AssumePanicExpression: Puts a marine's face to panic (his mouth open), or, if he is blinking, to the panic blink.
void Marine_AssumePanicExpression(STRATEGYBLOCK *sbPtr) {

	MARINE_STATUS_BLOCK *marineStatusPointer;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	if ((marineStatusPointer->Expression>2)&&(marineStatusPointer->Expression<6)) {
		/* In a blink. */
		Marine_SwitchExpression(sbPtr,5);
		if (marineStatusPointer->Blink<0) {
			/* Dunno why, but you never know. */
			marineStatusPointer->Blink=0;
		}
	} else {
		/* Not in a blink. */
		Marine_SwitchExpression(sbPtr,2);
	}
}

// Marine_AssumeWink1Expression: Puts a marine's face to the first wink.
void Marine_AssumeWink1Expression(STRATEGYBLOCK *sbPtr) {

	MARINE_STATUS_BLOCK *marineStatusPointer;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	/* Who cares about blinking? */
	Marine_SwitchExpression(sbPtr,6);
	marineStatusPointer->Blink=-1;
}

// Marine_AssumeWink2Expression: Puts a marine's face to the second wink.
void Marine_AssumeWink2Expression(STRATEGYBLOCK *sbPtr) {

	MARINE_STATUS_BLOCK *marineStatusPointer;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	/* Who cares about blinking? */
	Marine_SwitchExpression(sbPtr,7);
	marineStatusPointer->Blink=-1;
}

// Execute_MNS_PumpAction: Runs a drawn marine that is pumping his gun: he stands still while the animation plays. When it has finished, he asks to wait if he has no target; asks to fire while his firing time lasts, or if he is within MARINE_CLOSE_APPROACH_DISTANCE (when it is renewed); and asks to approach if the target is further, or to fire if he is an android.
static STATE_RETURN_CONDITION Execute_MNS_PumpAction(STRATEGYBLOCK *sbPtr)
{

	MARINE_STATUS_BLOCK *marineStatusPointer;
	int range;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
    LOCALASSERT(marineStatusPointer);

	/* zero velocity */
	LOCALASSERT(sbPtr->DynPtr);
	sbPtr->DynPtr->LinVelocity.vx = 0;
	sbPtr->DynPtr->LinVelocity.vy = 0;
	sbPtr->DynPtr->LinVelocity.vz = 0;

	if (!sbPtr->SBdptr) {
		/* We're far... do the timer! */
		ProveHModel_Far(&marineStatusPointer->HModelController,sbPtr);
	}

	if (!(HModelAnimation_IsFinished(&marineStatusPointer->HModelController))) {
		return(SRC_No_Change);
	}

	/* Exit procedure... same as firing was. */

	if (marineStatusPointer->Target==NULL) {
		return(SRC_Request_Wait);
	}

	range=VectorDistance((&marineStatusPointer->Target->DynPtr->Position),(&sbPtr->DynPtr->Position));

	/* State timer should be continuous from fire state. */
	if(marineStatusPointer->stateTimer > 0)	{
		#if MARINE_STATE_PRINT
		textprint("Returning firing at range %d.\n",range);
		#endif
		return(SRC_Request_Fire);
	}

	if(range < MARINE_CLOSE_APPROACH_DISTANCE)
	{
		/* renew firing, as we are still too close to approach */
		marineStatusPointer->stateTimer = marineStatusPointer->My_Weapon->FiringTime;
		marineStatusPointer->volleySize = 0;
		GLOBALASSERT(marineStatusPointer->Target);
		NPCGetTargetPosition(&(marineStatusPointer->weaponTarget),marineStatusPointer->Target);
		#if MARINE_STATE_PRINT
		textprint("Returning too close firing at range %d.\n",range);
		#endif
		return(SRC_Request_Fire);
	}
	else
	{
		/* we are far enough away, so return to approach */

		if (marineStatusPointer->Android) {
			return(SRC_Request_Fire);
		} else {
			#if MARINE_STATE_PRINT
			textprint("Returning too far termination at range %d.\n",range);
			#endif
			return(SRC_Request_Approach);
		}
	}
	return(SRC_Request_Fire);
}

// Marine_CorpseSightingTest: Called for a corpse: each marine who has no target, who is not suspicious (or whose suspicion is the squad's), and who is at an incident of his own, becomes suspicious of the corpse's place if he can see it.
void Marine_CorpseSightingTest(STRATEGYBLOCK *corpse) {

	int a;
	STRATEGYBLOCK *candidate;
	MARINE_STATUS_BLOCK *marineStatusPointer;

	/* This is called from CORPSE behaviour. */
	for (a=0; a<NumActiveStBlocks; a++) {
		candidate=ActiveStBlockList[a];
		GLOBALASSERT(candidate);

		if (candidate->I_SBtype==I_BehaviourMarine) {
			/* Are you already suspicious? */
			marineStatusPointer = (MARINE_STATUS_BLOCK *)(candidate->SBdataptr);

			if (((marineStatusPointer->suspicious==0)||(marineStatusPointer->using_squad_suspicion))
				/* As if we'd care... */
				&&(marineStatusPointer->Target==NULL)
				/* To make the tests a bit rarer. */
				&&(marineStatusPointer->incidentFlag)) {
				/* Did you see that? */
				if (NPCCanSeeTarget(candidate,corpse,MARINE_NEAR_VIEW_WIDTH)) {
					/* Okay, react. */
					marineStatusPointer->suspicious=MARINE_PARANOIA_TIME;
					marineStatusPointer->suspect_point=corpse->DynPtr->Position;
					/* Set this to zero when you get a *new* suspicion. */
					marineStatusPointer->previous_suspicion=0;
					marineStatusPointer->using_squad_suspicion=0;
				}
			}
		}
	}
}

// Marine_MuteVoice: Stops the marine's voice (his scream, shout or whisper), if one is playing.
void Marine_MuteVoice(STRATEGYBLOCK *sbPtr) {

	MARINE_STATUS_BLOCK *marineStatusPointer;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	if(marineStatusPointer->soundHandle2!=SOUND_NOACTIVEINDEX) {
		/* Cut them off! */
		Sound_Stop(marineStatusPointer->soundHandle2);
	}
}

// One of his voice's sounds, here and, in a game that plays as single player, on every other machine, where only a ghost of him is.
// A sound already playing on this handle isn't played again, so it isn't told again either.
static void MarineScreamOnEveryMachine(int voice, int category, int pitch, int *handle, VECTORCH *place)
{
	if (!handle || *handle == SOUND_NOACTIVEINDEX)
	{
		AddNetMsg_NpcSound(kNpcSoundMarine, voice, category, pitch, place);
	}

	PlayMarineScream(voice, category, pitch, handle, place);
}

// Marine_OoophSound: Plays the marine's grunt of being hit hard in the body (SC_Oooph), when his voice is not already playing. An android does not.
void Marine_OoophSound(STRATEGYBLOCK *sbPtr) {

	MARINE_STATUS_BLOCK *marineStatusPointer;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	if (marineStatusPointer->Android) {
		return;
	}

	if (marineStatusPointer->soundHandle2==SOUND_NOACTIVEINDEX) {
		MarineScreamOnEveryMachine(marineStatusPointer->Voice,SC_Oooph,marineStatusPointer->VoicePitch,
			&marineStatusPointer->soundHandle2,&sbPtr->DynPtr->Position);
	}
}

// Marine_SurpriseSound: Plays the marine's cry of surprise (SC_Surprise) when his voice is not already playing, which takes 5000 off his courage, and makes his face panic. An android does not.
void Marine_SurpriseSound(STRATEGYBLOCK *sbPtr) {

	MARINE_STATUS_BLOCK *marineStatusPointer;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	if (marineStatusPointer->Android) {
		return;
	}

	if (marineStatusPointer->soundHandle2==SOUND_NOACTIVEINDEX) {
		MarineScreamOnEveryMachine(marineStatusPointer->Voice,SC_Surprise,marineStatusPointer->VoicePitch,
			&marineStatusPointer->soundHandle2,&sbPtr->DynPtr->Position);
		if (marineStatusPointer->Android==0) {
			marineStatusPointer->Courage-=5000;
		}
	}

	/* Open the mouth? */
	Marine_AssumePanicExpression(sbPtr);
}

// Marine_WoundedScream: Plays the marine's scream of pain (SC_Pain), when his voice is not already playing. An android does not.
void Marine_WoundedScream(STRATEGYBLOCK *sbPtr) {

	MARINE_STATUS_BLOCK *marineStatusPointer;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	if (marineStatusPointer->Android) {
		return;
	}

	if (marineStatusPointer->soundHandle2==SOUND_NOACTIVEINDEX) {
		MarineScreamOnEveryMachine(marineStatusPointer->Voice,SC_Pain,marineStatusPointer->VoicePitch,
			&marineStatusPointer->soundHandle2,&sbPtr->DynPtr->Position);
	}
}

// Marine_AcidScream: Plays the marine's scream of being burnt by acid (SC_Acid), when his voice is not already playing. An android does not.
void Marine_AcidScream(STRATEGYBLOCK *sbPtr) {

	MARINE_STATUS_BLOCK *marineStatusPointer;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	if (marineStatusPointer->Android) {
		return;
	}

	if (marineStatusPointer->soundHandle2==SOUND_NOACTIVEINDEX) {
		MarineScreamOnEveryMachine(marineStatusPointer->Voice,SC_Acid,marineStatusPointer->VoicePitch,
			&marineStatusPointer->soundHandle2,&sbPtr->DynPtr->Position);
	}
}

// Marine_BurningScream: Plays the marine's scream of burning (SC_OnFire), when his voice is not already playing. An android does not.
void Marine_BurningScream(STRATEGYBLOCK *sbPtr) {

	MARINE_STATUS_BLOCK *marineStatusPointer;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	if (marineStatusPointer->Android) {
		return;
	}

	if (marineStatusPointer->soundHandle2==SOUND_NOACTIVEINDEX) {
		MarineScreamOnEveryMachine(marineStatusPointer->Voice,SC_OnFire,marineStatusPointer->VoicePitch,
			&marineStatusPointer->soundHandle2,&sbPtr->DynPtr->Position);
	}
	/* Urgh, that was really grim. */
}

// Marine_DeathScream: Plays the marine's scream of dying (SC_Death), when his voice is not already playing. An android does not.
void Marine_DeathScream(STRATEGYBLOCK *sbPtr) {

	MARINE_STATUS_BLOCK *marineStatusPointer;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	if (marineStatusPointer->Android) {
		return;
	}

	if (marineStatusPointer->soundHandle2==SOUND_NOACTIVEINDEX) {
		/* I figure if you're screaming already, forget it. */
		MarineScreamOnEveryMachine(marineStatusPointer->Voice,SC_Death,marineStatusPointer->VoicePitch,
			&marineStatusPointer->soundHandle2,&sbPtr->DynPtr->Position);
	}

}

// Marine_ElectrocutionScream: Plays the marine's scream of being electrocuted (SC_Electrocution), when his voice is not already playing. An android does not.
void Marine_ElectrocutionScream(STRATEGYBLOCK *sbPtr) {

	MARINE_STATUS_BLOCK *marineStatusPointer;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	if (marineStatusPointer->Android) {
		return;
	}

	if (marineStatusPointer->soundHandle2==SOUND_NOACTIVEINDEX) {
		/* I figure if you're screaming already, forget it. */
		MarineScreamOnEveryMachine(marineStatusPointer->Voice,SC_Electrocution,marineStatusPointer->VoicePitch,
			&marineStatusPointer->soundHandle2,&sbPtr->DynPtr->Position);
	}
}

// Marine_BurningDeathScream: Plays the marine's scream of dying in flames (SC_OnFire), when his voice is not already playing. An android does not.
void Marine_BurningDeathScream(STRATEGYBLOCK *sbPtr) {

	MARINE_STATUS_BLOCK *marineStatusPointer;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	if (marineStatusPointer->Android) {
		return;
	}

	if (marineStatusPointer->soundHandle2==SOUND_NOACTIVEINDEX) {
		/* I figure if you're screaming already, forget it. */
		MarineScreamOnEveryMachine(marineStatusPointer->Voice,SC_OnFire,marineStatusPointer->VoicePitch,
			&marineStatusPointer->soundHandle2,&sbPtr->DynPtr->Position);
	}
	/* That too was really quite unpleasant. */
}

// Marine_AngryScream: Plays the marine's angry shout (SC_Angry), when his voice is not already playing. An android does not.
void Marine_AngryScream(STRATEGYBLOCK *sbPtr) {

	MARINE_STATUS_BLOCK *marineStatusPointer;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	if (marineStatusPointer->Android) {
		return;
	}

	if (marineStatusPointer->soundHandle2==SOUND_NOACTIVEINDEX) {
		MarineScreamOnEveryMachine(marineStatusPointer->Voice,SC_Angry,marineStatusPointer->VoicePitch,
			&marineStatusPointer->soundHandle2,&sbPtr->DynPtr->Position);
	}
}

// Marine_PanicScream: Plays the marine's scream of panic (SC_Panic), when his voice is not already playing. An android does not.
void Marine_PanicScream(STRATEGYBLOCK *sbPtr) {

	MARINE_STATUS_BLOCK *marineStatusPointer;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	if (marineStatusPointer->Android) {
		return;
	}

	if (marineStatusPointer->soundHandle2==SOUND_NOACTIVEINDEX) {
		MarineScreamOnEveryMachine(marineStatusPointer->Voice,SC_Panic,marineStatusPointer->VoicePitch,
			&marineStatusPointer->soundHandle2,&sbPtr->DynPtr->Position);
	}
}

// Marine_Sobbing: Plays the marine's sobbing (SC_Sobbing), when his voice is not already playing. An android does not.
void Marine_Sobbing(STRATEGYBLOCK *sbPtr) {

	MARINE_STATUS_BLOCK *marineStatusPointer;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	if (marineStatusPointer->Android) {
		return;
	}

	/* This is getting quite upsetting... */

	if (marineStatusPointer->soundHandle2==SOUND_NOACTIVEINDEX) {
		MarineScreamOnEveryMachine(marineStatusPointer->Voice,SC_Sobbing,marineStatusPointer->VoicePitch,
			&marineStatusPointer->soundHandle2,&sbPtr->DynPtr->Position);
	}
}

// Marine_TauntShout: Plays the marine's taunting shout (SC_Taunt), when his voice is not already playing. An android does not.
void Marine_TauntShout(STRATEGYBLOCK *sbPtr) {

	MARINE_STATUS_BLOCK *marineStatusPointer;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	if (marineStatusPointer->Android) {
		return;
	}

	if (marineStatusPointer->soundHandle2==SOUND_NOACTIVEINDEX) {
		MarineScreamOnEveryMachine(marineStatusPointer->Voice,SC_Taunt,marineStatusPointer->VoicePitch,
			&marineStatusPointer->soundHandle2,&sbPtr->DynPtr->Position);
	}
}

// Marine_HasHisMouthOpen: Says whether the marine's face is one with his mouth open (the panic face, or its blink), which is 1, or not, which is 0.
int Marine_HasHisMouthOpen(STRATEGYBLOCK *sbPtr) {

	MARINE_STATUS_BLOCK *marineStatusPointer;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	if ((marineStatusPointer->Expression==2)||(marineStatusPointer->Expression==5)) {
		/* yeah, okay, it's hard coded. */
		return(1);
	} else {
		return(0);
	}
}

// Marine_QueueNeutralExpression: Asks for the marine's face to go to neutral when Marine_UpdateFace next can change it.
void Marine_QueueNeutralExpression(STRATEGYBLOCK *sbPtr) {

	MARINE_STATUS_BLOCK *marineStatusPointer;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	marineStatusPointer->Target_Expression=0;
}

// Marine_QueueGrimaceExpression: Asks for the marine's face to go to a grimace when Marine_UpdateFace next can change it.
void Marine_QueueGrimaceExpression(STRATEGYBLOCK *sbPtr) {

	MARINE_STATUS_BLOCK *marineStatusPointer;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	marineStatusPointer->Target_Expression=1;
}

// Marine_QueuePanicExpression: Asks for the marine's face to go to panic when Marine_UpdateFace next can change it.
void Marine_QueuePanicExpression(STRATEGYBLOCK *sbPtr) {

	MARINE_STATUS_BLOCK *marineStatusPointer;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	marineStatusPointer->Target_Expression=2;
}

// Marine_QueueWink1Expression: Asks for the marine's face to go to the first wink when Marine_UpdateFace next can change it.
void Marine_QueueWink1Expression(STRATEGYBLOCK *sbPtr) {

	MARINE_STATUS_BLOCK *marineStatusPointer;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	marineStatusPointer->Target_Expression=6;
}

// Marine_QueueWink2Expression: Asks for the marine's face to go to the second wink when Marine_UpdateFace next can change it.
void Marine_QueueWink2Expression(STRATEGYBLOCK *sbPtr) {

	MARINE_STATUS_BLOCK *marineStatusPointer;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	marineStatusPointer->Target_Expression=7;
}

// Marine_UpdateFace: Changes the marine's face to the one that was asked for (Target_Expression), unless it is the one he has, he has his mouth open and is speaking, or he is in the middle of a blink of that face.
void Marine_UpdateFace(STRATEGYBLOCK *sbPtr) {

	MARINE_STATUS_BLOCK *marineStatusPointer;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	if (marineStatusPointer->Expression!=marineStatusPointer->Target_Expression) {
		/* Right, consider this. */
		if (Marine_HasHisMouthOpen(sbPtr)) {
			/* Does the target expression also have it's mouth open? */
			if (!((marineStatusPointer->Target_Expression==2)||(marineStatusPointer->Target_Expression==5))) {
				/* Are we screaming? */
				if (marineStatusPointer->soundHandle2!=SOUND_NOACTIVEINDEX) {
					/* Can't close our mouth yet. */
					return;
				}
			}
		}
	}
	/* Also ignore if you're in the wink counterpart of the target. */
	switch (marineStatusPointer->Target_Expression) {
		case 0:
			if (marineStatusPointer->Expression==3) {
				return;
			}
			break;
		case 1:
			if (marineStatusPointer->Expression==4) {
				return;
			}
			break;
		case 2:
			if (marineStatusPointer->Expression==5) {
				return;
			}
			break;
		default:
			break;
	}
	/* Exit if current==target? */
	if (marineStatusPointer->Expression==marineStatusPointer->Target_Expression) {
		return;
	}

	/* If we got here, it must be okay... but do it properly! */
	switch (marineStatusPointer->Target_Expression) {
		case 0:
		case 3:
			Marine_AssumeNeutralExpression(sbPtr);
			break;
		case 1:
		case 4:
			Marine_AssumeGrimaceExpression(sbPtr);
			break;
		case 2:
		case 5:
			Marine_AssumePanicExpression(sbPtr);
			break;
		case 6:
			Marine_AssumeWink1Expression(sbPtr);
			break;
		case 7:
			Marine_AssumeWink2Expression(sbPtr);
			break;
		default:
			GLOBALASSERT(0);
			break;
	}
}

// Marine_MirrorSuspectPoint: Turns the place a marine suspects round to the other side of him, as far from him as it was, so that he looks away from a wall that he looked at.
static void	Marine_MirrorSuspectPoint(STRATEGYBLOCK *sbPtr) {

	MARINE_STATUS_BLOCK *marineStatusPointer;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	{
		VECTORCH offset;

		offset.vx=marineStatusPointer->suspect_point.vx-sbPtr->DynPtr->Position.vx;
		offset.vy=marineStatusPointer->suspect_point.vy-sbPtr->DynPtr->Position.vy;
		offset.vz=marineStatusPointer->suspect_point.vz-sbPtr->DynPtr->Position.vz;

		marineStatusPointer->suspect_point.vx=sbPtr->DynPtr->Position.vx-offset.vx;
		marineStatusPointer->suspect_point.vy=sbPtr->DynPtr->Position.vy-offset.vy;
		marineStatusPointer->suspect_point.vz=sbPtr->DynPtr->Position.vz-offset.vz;
	}
}

// SendRequestToMarine: Acts on a request from the level to a marine. When bit 0 of extended_data is set and state is true, it gives him a new mission: wait then wander, wander, guard (the module of his post, where his spot is, becomes his mission module), local guard, or pathfinder (on the path the request gives, if it can be followed, starting at the step nearest him); the mission number is in bits 7 to 14 and the path in bits 15 to 22. A marine with nothing to do, or one running about on fire, is left alone.
void SendRequestToMarine(STRATEGYBLOCK* sbPtr,BOOL state,int extended_data)
{
	//handle RequestState (from switches etc.)

	MARINE_STATUS_BLOCK *marineStatusPointer;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	if(extended_data & 1)
	{
		//change mission type
		MARINE_MISSION new_mission=MM_Wait_Then_Wander;
		int new_path=-1;
		int new_stepnumber=-1;
		//state must be 1
		if(!state) return;

		//can't change mission type if non-combatant or if on fire
		if(marineStatusPointer->Mission==MM_NonCom ||
		   marineStatusPointer->Mission==MM_RunAroundOnFire)
			return;

		switch((extended_data>>7)&0xff)
		{
			case 0:
				new_mission=MM_Wait_Then_Wander;
				break;
			case 1:
				new_mission=MM_Wander;
				break;
			case 2:
				new_mission=MM_Guard;
				//need to cacluculate mission module from 'myspot' guard location
				{
					MODULE* module=ModuleFromPosition(&marineStatusPointer->my_spot,0);

					// a marine placed outside every module has nowhere to guard, so it carries on as it was
					if(!module) return;

					marineStatusPointer->missionmodule=module->m_aimodule;
				}
				break;
			case 3:
				new_mission=MM_LocalGuard;
				break;
			case 4:
				new_mission=MM_Pathfinder;
				break;

		}
		if(new_mission==MM_Pathfinder)
		{
			//find the path and stepnumber
			new_path=(extended_data>>15)&0xff;

			// this number comes from a switch in the level file, so it may name no path at all, and then the marine carries on as it was
			if(!PathCanBeFollowed(new_path)) return;

			new_stepnumber=GetClosestStepInPath(new_path,sbPtr->containingModule);
		}

		marineStatusPointer->path=new_path;
		marineStatusPointer->stepnumber=new_stepnumber;
		InitMission(sbPtr,new_mission);

	}

}

// Marine_ConsiderFallingDamage: Each frame, keeps the marine's falling speed; when he lands from a fall faster than Marine_Terminal_Velocity, he is hurt (FallingDamage), with a burst of blood. In a Hudson run it only reports what the landing would do.
static void	Marine_ConsiderFallingDamage(STRATEGYBLOCK *sbPtr) {

	MARINE_STATUS_BLOCK *marineStatusPointer;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	if (sbPtr->DynPtr->IsInContactWithFloor) {
		if (marineStatusPointer->lastframe_fallingspeed>0) {

			bool const wouldKillHim = marineStatusPointer->lastframe_fallingspeed>Marine_Terminal_Velocity;

			// In a run a fall hurts nobody, so that it can't splash blood across what's being looked at. Hudson's told instead, by this same
			// rule, so that a fall he couldn't have survived can't go unnoticed. Outside a run, it's the game's own fall, exactly as it was.
			if (HudsonMarineIsOn) {
				Hudson_MarineLanded(sbPtr, marineStatusPointer->lastframe_fallingspeed, wouldKillHim);
			} else if (wouldKillHim) {
				VECTORCH point,point2;
				enum PARTICLE_ID blood_type;

				/* Kill marine... */
				CauseDamageToObject(sbPtr,&FallingDamage, (50*ONE_FIXED), NULL);
				/* Experiment with blood. */
				GetTargetingPointOfObject_Far(sbPtr,&point);
				point2=sbPtr->DynPtr->Position;
				point2.vy-=200;
				blood_type=GetBloodType(sbPtr);
				MakeBloodExplosion(&point2,127,&point,50,blood_type);
				/* Crunching sound optional. */
			}
		}
		marineStatusPointer->lastframe_fallingspeed=0;
	} else {
		/* Compute falling speed. */
		if (marineStatusPointer->lastframe_fallingspeed>=0) {
			int offset;

			offset=sbPtr->DynPtr->Position.vy-sbPtr->DynPtr->PrevPosition.vy;

			marineStatusPointer->lastframe_fallingspeed=DIV_FIXED(offset,NormalFrameTime);
			if (marineStatusPointer->lastframe_fallingspeed<0) {
				marineStatusPointer->lastframe_fallingspeed=0;
			}
		} else {
			marineStatusPointer->lastframe_fallingspeed=0;
		}
	}
}

// Execute_MNS_DischargeSmartgun: Runs a drawn marine firing a smartgun: he turns to his target and, when he can see it, fires volleys as the rifle does (DischargeLOSWeapon_Core), with the clip count going down. He asks to reload when the clip is empty, to wait when he can no longer see the target, to approach when it is out of range; a marine whose target is dead takes a new one or taunts.
static STATE_RETURN_CONDITION Execute_MNS_DischargeSmartgun(STRATEGYBLOCK *sbPtr)
{
	MARINE_STATUS_BLOCK *marineStatusPointer;
	VECTORCH orientationDirn,relPos,relPos2;
	int correctlyOrientated,range;

	/* Alternative smartgun function? */

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	marineStatusPointer->HModelController.Playing=1;

	#if MARINE_STATE_PRINT
	textprint("Marine firing... ");
	#endif

	/* zero velocity */
	LOCALASSERT(sbPtr->DynPtr);
	sbPtr->DynPtr->LinVelocity.vx = 0;
	sbPtr->DynPtr->LinVelocity.vy = 0;
	sbPtr->DynPtr->LinVelocity.vz = 0;

	/* first of all, validate this state: if the target suddenly becomes cloaked, then
	we should switch immediately to wait state*/
	if (marineStatusPointer->volleySize<marineStatusPointer->My_Weapon->MinimumBurstSize) {
		/* Keep firing! */
	} else {
		if(!MarineCanSeeTarget(sbPtr))
		{

			/* ... and remove the gunflash */
			if(marineStatusPointer->myGunFlash)
			{
				RemoveNPCGunFlashEffect(marineStatusPointer->myGunFlash);
				marineStatusPointer->myGunFlash = NULL;
			}

			/* .... and stop the sound */
			if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) {
				Sound_Stop(marineStatusPointer->soundHandle);
				Sound_Play(marineStatusPointer->My_Weapon->EndSound,"d",&(sbPtr->DynPtr->Position));
			}

			#if MARINE_STATE_PRINT
			textprint("Returning no target.\n");
			#endif
			marineStatusPointer->lastroundhit=0;
			marineStatusPointer->lasthitsection=NULL;
			return(SRC_Request_Wait);
		}
	}

	if (marineStatusPointer->clipammo==0) {
		/* Reload here. */
		return(SRC_Request_Reload);
	}


	if (marineStatusPointer->Target) {
		GLOBALASSERT(marineStatusPointer->Target);
		NPCGetTargetPosition(&(marineStatusPointer->weaponTarget),marineStatusPointer->Target);
		/* Fix weapon target! */
		if (marineStatusPointer->My_Weapon->TargetCallibrationShift) {
			marineStatusPointer->weaponTarget.vx-=MUL_FIXED(sbPtr->DynPtr->OrientMat.mat11,
				marineStatusPointer->My_Weapon->TargetCallibrationShift);
			marineStatusPointer->weaponTarget.vy-=MUL_FIXED(sbPtr->DynPtr->OrientMat.mat12,
				marineStatusPointer->My_Weapon->TargetCallibrationShift);
			marineStatusPointer->weaponTarget.vz-=MUL_FIXED(sbPtr->DynPtr->OrientMat.mat13,
				marineStatusPointer->My_Weapon->TargetCallibrationShift);
		}

		/* Here we must have a target.  Renew suspicion for new arrivals. */
		if (NpcSquad.Squad_Suspicion==0) {
			PointAlert(2,&marineStatusPointer->weaponTarget);
		}
	}
	/* Otherwise, stay facing the same way. */

	/* orientate to firing point first */
	orientationDirn.vx =  marineStatusPointer->weaponTarget.vx - sbPtr->DynPtr->Position.vx;
	orientationDirn.vy = 0;
	orientationDirn.vz = marineStatusPointer->weaponTarget.vz - sbPtr->DynPtr->Position.vz;
	correctlyOrientated = NPCOrientateToVector(sbPtr, &orientationDirn,NPC_TURNRATE,NULL);

	/* I have a cunning plan... */
	{
		DELTA_CONTROLLER *delta;

		delta=Get_Delta_Sequence(&marineStatusPointer->HModelController,"HitDelta");
		if (delta) {
			if (!(DeltaAnimation_IsFinished(delta))) {
				correctlyOrientated=0;
			}
		}
	}
	/* I have another cunning plan... */
	if ((marineStatusPointer->volleySize>0)&&
		(marineStatusPointer->volleySize<marineStatusPointer->My_Weapon->MinimumBurstSize)) {
		correctlyOrientated=1;
	}


	/* we are not correctly orientated to the target: this could happen because we have
	just entered this state, or the target has moved during firing*/
	if((!correctlyOrientated)||(marineStatusPointer->HModelController.Tweening!=Controller_NoTweening)) {

		/* stop visual and audio cues: technically, we're not firing at this moment */
		if(marineStatusPointer->myGunFlash)
		{
			RemoveNPCGunFlashEffect(marineStatusPointer->myGunFlash);
			marineStatusPointer->myGunFlash = NULL;
		}

		if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) {
			Sound_Stop(marineStatusPointer->soundHandle);
			Sound_Play(marineStatusPointer->My_Weapon->EndSound,"d",&(sbPtr->DynPtr->Position));
		}
		#if MARINE_STATE_PRINT
		textprint("Turning to face.\n");
		#endif
		marineStatusPointer->lastroundhit=0;
		marineStatusPointer->lasthitsection=NULL;
		return(SRC_No_Change);
	}

	if (marineStatusPointer->Target) {
		relPos.vx=(marineStatusPointer->Target->DynPtr->Position.vx)-(sbPtr->DynPtr->Position.vx);
		relPos.vy=(marineStatusPointer->Target->DynPtr->Position.vy)-(sbPtr->DynPtr->Position.vy);
		relPos.vz=(marineStatusPointer->Target->DynPtr->Position.vz)-(sbPtr->DynPtr->Position.vz);

		relPos2.vx=(marineStatusPointer->Target->DynPtr->Position.vx)-(marineStatusPointer->Target->DynPtr->PrevPosition.vx);
		relPos2.vy=(marineStatusPointer->Target->DynPtr->Position.vy)-(marineStatusPointer->Target->DynPtr->PrevPosition.vy);
		relPos2.vz=(marineStatusPointer->Target->DynPtr->Position.vz)-(marineStatusPointer->Target->DynPtr->PrevPosition.vz);

		range=VectorDistance((&marineStatusPointer->Target->DynPtr->Position),(&sbPtr->DynPtr->Position));
	}

	#if 0
	DischargeLOSWeapon_Core(sbPtr);
	#else
	{
		int volleytime,volleyrounds;

		/* look after the gun flash */
		if(marineStatusPointer->myGunFlash) {
			MaintainMarineGunFlash(sbPtr);
		} else {
			CreateMarineGunFlash(sbPtr);
		}

		/* look after the sound */
		if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) Sound_Update3d(marineStatusPointer->soundHandle,&(sbPtr->DynPtr->Position));
		else
		{
			Sound_Play(marineStatusPointer->My_Weapon->StartSound,"d",&(sbPtr->DynPtr->Position));
			Sound_Play(marineStatusPointer->My_Weapon->LoopSound,"del",&(sbPtr->DynPtr->Position),&(marineStatusPointer->soundHandle));
		}

		marineStatusPointer->stateTimer -= NormalFrameTime;

		/* Volleysize is now rounds fired this state. */

		volleytime=marineStatusPointer->My_Weapon->FiringTime-marineStatusPointer->stateTimer;
		/* It was that or reverse the state timer for this state. */
		volleyrounds=MUL_FIXED(volleytime,marineStatusPointer->My_Weapon->FiringRate);
		volleyrounds>>=ONE_FIXED_SHIFT;

		volleyrounds-=marineStatusPointer->volleySize;
		marineStatusPointer->volleySize+=volleyrounds;

		LOCALASSERT(volleyrounds>=0);

		if (marineStatusPointer->clipammo!=-1) {
			/* We're counting ammo. */
			if (volleyrounds>marineStatusPointer->clipammo) {
				volleyrounds=marineStatusPointer->clipammo;
			}
			marineStatusPointer->clipammo-=volleyrounds;
			LOCALASSERT(marineStatusPointer->clipammo>=0);
		}

		marineStatusPointer->roundsForThisTarget+=volleyrounds;

		/* Now hit the target with volleyrounds bullets. */

		{
			VECTORCH shotvector;

			shotvector.vx=0;
			shotvector.vy=0;
			shotvector.vz=65535;
			RotateVector(&shotvector,&marineStatusPointer->My_Gunflash_Section->SecMat);

			CastLOSProjectile(sbPtr,&marineStatusPointer->My_Gunflash_Section->World_Offset,&shotvector, marineStatusPointer->My_Weapon->Ammo_Type, volleyrounds,1);
		}
	}
	#endif

	if (marineStatusPointer->Target==NULL) {
		/* Getting out of here! */
		return(SRC_No_Change);
	}

	/* Did we get him? */
	if ((NPC_IsDead(marineStatusPointer->Target))
		&&(marineStatusPointer->volleySize>=marineStatusPointer->My_Weapon->MinimumBurstSize)) {
		if (MarineRetreatsInTheFaceOfDanger(sbPtr)) {
			if (Marine_GetNewTarget(&sbPtr->DynPtr->Position,sbPtr)==NULL) {
				/* Huzzah! */
				if(marineStatusPointer->myGunFlash)
				{
					RemoveNPCGunFlashEffect(marineStatusPointer->myGunFlash);
					marineStatusPointer->myGunFlash = NULL;
				}
				if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) {
					Sound_Stop(marineStatusPointer->soundHandle);
					Sound_Play(marineStatusPointer->My_Weapon->EndSound,"d",&(sbPtr->DynPtr->Position));
				}
				marineStatusPointer->lastroundhit=0;
				marineStatusPointer->lasthitsection=NULL;
				return(SRC_Request_Taunt);
			}
		}
	}

	if(marineStatusPointer->stateTimer > 0)	{
		#if MARINE_STATE_PRINT
		textprint("Returning continue at range %d.\n",range);
		#endif
		return(SRC_No_Change);
	}

	if(range < MARINE_CLOSE_APPROACH_DISTANCE)
	{
		/* renew firing, as we are still too close to approach */
		marineStatusPointer->stateTimer = marineStatusPointer->My_Weapon->FiringTime;
		marineStatusPointer->volleySize = 0;
		GLOBALASSERT(marineStatusPointer->Target);
		NPCGetTargetPosition(&(marineStatusPointer->weaponTarget),marineStatusPointer->Target);
		#if MARINE_STATE_PRINT
		textprint("Returning too close renewal at range %d.\n",range);
		#endif
		#if 1
		/* stop visual and audio cues: technically, we're not firing at this moment */
		if(marineStatusPointer->myGunFlash)
		{
			RemoveNPCGunFlashEffect(marineStatusPointer->myGunFlash);
			marineStatusPointer->myGunFlash = NULL;
		}
		#endif
		if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) {
			Sound_Stop(marineStatusPointer->soundHandle);
			Sound_Play(marineStatusPointer->My_Weapon->EndSound,"d",&(sbPtr->DynPtr->Position));
		}
		if (marineStatusPointer->Android==0) {
			marineStatusPointer->Courage-=(ONE_FIXED>>3);
		}
		return(SRC_Request_Fire);
	}
	else
	{
		/* we are far enough away, so return to approach */

		#if 1
		/* ... and remove the gunflash */
		if(marineStatusPointer->myGunFlash)
		{
			RemoveNPCGunFlashEffect(marineStatusPointer->myGunFlash);
			marineStatusPointer->myGunFlash = NULL;
		}
		#endif
		/* .... and stop the sound */
		if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) {
			Sound_Stop(marineStatusPointer->soundHandle);
			Sound_Play(marineStatusPointer->My_Weapon->EndSound,"d",&(sbPtr->DynPtr->Position));
		}
		#if MARINE_STATE_PRINT
		textprint("Returning too far termination at range %d.\n",range);
		#endif
		return(SRC_Request_Approach);
	}
	return(SRC_No_Change);
}

// MakeModifiedTargetNum: Makes a chance of seeing something smaller the further it is: beyond 10000 units the number targetnum is multiplied by a factor that falls to an eighth at 110000 units, and within 10000 it is not changed.
int MakeModifiedTargetNum(int targetnum,int dist) {

	/* Adjust targetnum by range? */
	if (dist>10000) {
		int factor,tdist;

		tdist=dist-10000;
		if (tdist>100000) {
			tdist=100000;
		}
		factor=DIV_FIXED(tdist,100000);
		factor=ONE_FIXED-factor;
		if (factor<(ONE_FIXED>>3)) {
			factor=(ONE_FIXED>>3);
		}

		return(MUL_FIXED(factor,targetnum));
	}
	return(targetnum);
}





/*--------------------**
** Loading and Saving **
**--------------------*/
#include "savegame.h"
#include "save_layout_map.h"   // the save file's layout of this block (added 2026-12-22 for the AvP port)
// The marine as a saved game keeps it: the header, his health, volley, states, mission, post and the point he faces, speeds, motion tracker, suspicion, falling, path and step, timers, where his weapon aims, his obstruction report, wander data, whether he is crouched, his hit and wound record, incident flag and timer, weapon values and clip, his looks, voice, courage, skill, firing animation, expression and blink, the indexes of the modules he remembers, the names of his target and generator, the number of his weapon, and the damage and dynamics blocks.
typedef struct marine_save_block
{
	SAVE_BLOCK_STRATEGY_HEADER header;

 //from marine status block
 	signed int health;
 	signed int volleySize;
 	signed int primaryWeaponDamage;

 	MARINE_BHSTATE behaviourState;
 	MARINE_BHSTATE lastState;

	MARINE_MISSION Mission;

	VECTORCH my_spot;
	VECTORCH my_facing_point;

	/* Movement data. */
	signed int nearSpeed;
	int acceleration;
	int speedConstant;
	int accelerationConstant;
	/* Sense data */
	int mtracker_timer;
	VECTORCH suspect_point;
	int suspicious;
	int previous_suspicion;
	int using_squad_suspicion;
	int sawlastframe;
	int gotapoint;
	int lastframe_fallingspeed;
	/* Pathfinder parameters */
	int path;
	int stepnumber;
	/* Pathfinder parameters */
	int stateTimer;
	int internalState;

	VECTORCH weaponTarget;		/* position for firing weapon at */

	NPC_OBSTRUCTIONREPORT obstruction;
	NPC_WANDERDATA wanderData;

	int IAmCrouched;

	int lastroundhit;

	int GibbFactor;
	int Wounds;

	int incidentFlag;
	int incidentTimer;

	int weapon_variable;
	int weapon_variable2;
	int clipammo;
	int roundsForThisTarget;

	int Female;
	int Android;
	int Skill;
	int Courage;
	int Voice;
	int VoicePitch;

	int FiringAnim;
	int Expression;
	int Target_Expression;
	int Blink;
	int SpotFlag;


//annoying pointer related things
	int lastmodule_index;
	int destinationmodule_index;
	int missionmodule_index;
	int fearmodule_index;


	char Target_SBname[SB_NAME_LENGTH];
	char Generator_SBname[SB_NAME_LENGTH];

	int weapon_id;

	//strategyblock stuff
	int integrity;
	DAMAGEBLOCK SBDamageBlock;
	DYNAMICSBLOCK dynamics;
}MARINE_SAVE_BLOCK;
static_assert(sizeof(MARINE_SAVE_BLOCK) == (sizeof(void *) == 4 ? 640 : 648), "MARINE_SAVE_BLOCK is kept in a file or sent over the network: its size is part of the format");   // a 32-bit build, a 64-bit build

// THE SAVE FILE'S LAYOUT of this block (save_layout_map.h): the Windows 32-bit one, 640 bytes, on every build. What differs on a 64-bit build is the dynamics block
// (its collision pointer) and the padding that goes with it. What is padding on every build: the unused bits of the obstruction report and of the damage block's
// bit-fields (inside their own maps). Offsets: MSVC x86, /d1reportSingleClassLayout of marine_save_block.
static constexpr SaveLayoutRegion kMarineRegions[] =
{
	SAVE_LAYOUT_NEST(MARINE_SAVE_BLOCK, obstruction, 152, kSaveLayoutObstructionKind, kSaveLayoutObstructionFileSize),
	SAVE_LAYOUT_NEST(MARINE_SAVE_BLOCK, SBDamageBlock, 296, kSaveLayoutDamageKind, kSaveLayoutDamageFileSize),
	SAVE_LAYOUT_DYNAMICS(MARINE_SAVE_BLOCK, dynamics, 312),
};
// The layout of the marine block in a save file (save_layout_map.h): the 32-bit Windows layout, 640 bytes, on every build.
static constexpr SaveLayoutKind kSaveLayoutMarineLocal = SAVE_LAYOUT_KIND(MARINE_SAVE_BLOCK, 640, kMarineRegions);
// kSaveLayoutMarine is kSaveLayoutMarineLocal, named here so that the code that checks the save format can use it.
extern const SaveLayoutKind kSaveLayoutMarine = kSaveLayoutMarineLocal;
static_assert(SaveLayout_KindIsSound(kSaveLayoutMarineLocal), "MARINE_SAVE_BLOCK's save layout map is not sound");

//defines for load/save macros
#define SAVELOAD_BLOCK block
#define SAVELOAD_BEHAV marineStatusPointer


// Can a marine carry this weapon, in this level? Each level only loads the model files it uses, and the save file can
// name any number at all.
static BOOL Marine_Weapon_Is_Usable(int weapon_id)
{
	MARINE_WEAPON_DATA *weapon = GetThisNPCMarineWeapon(static_cast<enum marine_npc_weapons>(weapon_id));

	return weapon && GetNamedHierarchyFromLibrary(weapon->Riffname, weapon->HierarchyName);
}

// Can this marine carry on with what a save file left it? The code that fires a gun uses the tip of the gun without
// checking. In the game that's safe, for three reasons:
// - A limb that holds a gun kills a marine or civilian when it's cut off. Androids survive that, but the game moves them
//   to a model with the gun in the other hand straight away.
// - A marine with a SADAR or Skeeter takes the gun apart to reload, and the tip goes with it until the reload puts it back
//   (see Execute_MNS_Reloading). A game saved in between loads without the tip, so it's put back here, the way the reload
//   does it. The marine then finishes reloading with the gun already whole.
// - The only model with no gun at all is the weapon's plain model, which a marine wears while burning to death, and
//   nothing a burning marine does fires a weapon (see RunAroundOnFireMission_Control).
static BOOL Marine_Can_Carry_On(STRATEGYBLOCK *sbPtr, MARINE_STATUS_BLOCK *marineStatusPointer)
{
	HMODELCONTROLLER *controller = &marineStatusPointer->HModelController;
	SECTION *model = controller->Root_Section;
	MARINE_WEAPON_DATA *weapon = marineStatusPointer->My_Weapon;

	if (!model || !weapon)
	{
		return FALSE;
	}

	// Someone with no firing code must never reach it, and every mission's firing state calls it unchecked. In the game
	// they're always a non-combatant, or on fire, and never in that state.
	if (weapon->WeaponFireFunction == NULL
		&& ((marineStatusPointer->Mission != MM_NonCom && marineStatusPointer->Mission != MM_RunAroundOnFire)
			|| marineStatusPointer->behaviourState == MBS_Firing))
	{
		return FALSE;
	}

	if (_stricmp(model->Rif_Name, weapon->Riffname) != 0)
	{
		return FALSE;
	}

	if (strcmp(model->Hierarchy_Name, weapon->HierarchyName) != 0)
	{
		return (strcmp(model->Hierarchy_Name, weapon->TemplateName) == 0) && (marineStatusPointer->Mission == MM_RunAroundOnFire);
	}

	if (weapon->GunflashName == NULL)
	{
		return TRUE;
	}

	if (marineStatusPointer->My_Gunflash_Section == NULL)
	{
		SECTION_DATA *clip = GetThisSectionData(controller->section_data, weapon->ClipName);

		if (clip)
		{
			clip->flags &= ~(section_data_terminate_here|section_data_notreal);
		}

		// the first of these only tells the model code which object it's working on
		ProveHModel_Far(controller, sbPtr);
		Transmogrify_HModels(sbPtr, controller, model, 0, 1, 1);
		ProveHModel_Far(controller, sbPtr);

		marineStatusPointer->My_Gunflash_Section = GetThisSectionData(controller->section_data, weapon->GunflashName);
		marineStatusPointer->My_Elevation_Section = GetThisSectionData(controller->section_data, weapon->ElevationSection);
	}

	return (marineStatusPointer->My_Gunflash_Section != NULL);
}

// LoadStrategy_Marine: Puts a saved marine back: a block of the wrong size is ignored, and so is one that names a weapon not on the list or one this level has no model for. A marine that is already in the level is the one that gets the saved values; if not, one is made at the saved place, which must be in a module. His numbers, the modules he remembers, his target (only if it has a place in the world), his generator, his weapon, his dynamics, his model and his sounds are put back. A marine that cannot carry on with what the save left him is removed again.
void LoadStrategy_Marine(SAVE_BLOCK_STRATEGY_HEADER* header)
{
	STRATEGYBLOCK* sbPtr;
	MARINE_STATUS_BLOCK* marineStatusPointer;
	MARINE_SAVE_BLOCK* block = (MARINE_SAVE_BLOCK*) header;

	//check the size of the save block
	if(header->size!=sizeof(*block)) return;

	// His weapon decides his model, and everything below reads it, so a number that isn't on the list refuses his part of the
	// save before anything is changed. He stays as the level made him, or isn't made, as when the block is the wrong size.
	if (!NpcFile_WeaponNumberIsOnList(block->weapon_id, MNPCW_End) || !GetThisNPCMarineWeapon(static_cast<enum marine_npc_weapons>(block->weapon_id)))
	{
		NoteRefusedFromAFile("a save named a marine weapon that isn't on the list, so that marine's part of the save is left out");
		return;
	}

	// And this level has to have loaded that weapon's model: each level only loads the model files it uses. He stays as the level made him.
	if(!Marine_Weapon_Is_Usable(block->weapon_id)) return;

	//find the existing strategy block
	sbPtr = FindSBWithName(header->SBname);

	if(sbPtr)
	{
		//make sure the strategy found is of the right type
		if(sbPtr->I_SBtype != I_BehaviourMarine) return;
	}
	else
	{
		//we will have to generate an alien then
		TOOLS_DATA_MARINE tdm;

		if(!Save_DynamicsHasARealPlace(&block->dynamics)) return; // made at its saved place, facing its saved turn: both must be within the level's reach (save_checks.h)
		//make sure the marine is in a module
		if(!ModuleFromPosition(&block->dynamics.Position,NULL)) return;

		sbPtr = CreateActiveStrategyBlock();
		if(!sbPtr) return;

		sbPtr->I_SBtype = I_BehaviourMarine;
		sbPtr->shapeIndex = 0;
		sbPtr->maintainVisibility = 1;
		COPY_NAME(sbPtr->SBname,block->header.SBname);

		//create using a fake tools data
		memset(&tdm,0,sizeof(TOOLS_DATA_MARINE));

		tdm.position = block->dynamics.Position;
		COPY_NAME(tdm.nameID,block->header.SBname);
		tdm.marine_type = static_cast<enum marine_npc_weapons>(block->weapon_id);

 		EnableBehaviourType(sbPtr,I_BehaviourMarine, &tdm);
 	}


	marineStatusPointer = (MARINE_STATUS_BLOCK*) sbPtr->SBdataptr;

	//start copying stuff

 	COPYELEMENT_LOAD(health)
 	COPYELEMENT_LOAD(volleySize)
 	COPYELEMENT_LOAD(primaryWeaponDamage)
 	COPYELEMENT_LOAD(behaviourState)
 	COPYELEMENT_LOAD(lastState)
	COPYELEMENT_LOAD(Mission)
	HOLDPLACE_LOAD(my_spot)
	HOLDPLACE_LOAD(my_facing_point)
	COPYELEMENT_LOAD(nearSpeed)
	COPYELEMENT_LOAD(acceleration)
	COPYELEMENT_LOAD(speedConstant)
	COPYELEMENT_LOAD(accelerationConstant)
	COPYELEMENT_LOAD(mtracker_timer)
	HOLDPLACE_LOAD(suspect_point)
	COPYELEMENT_LOAD(suspicious)
	COPYELEMENT_LOAD(previous_suspicion)
	COPYELEMENT_LOAD(using_squad_suspicion)
	COPYELEMENT_LOAD(sawlastframe)
	COPYELEMENT_LOAD(gotapoint)
	COPYELEMENT_LOAD(lastframe_fallingspeed)
	COPYELEMENT_LOAD(path)
	COPYELEMENT_LOAD(stepnumber)
	NPC_CheckSavedPath(&marineStatusPointer->path, &marineStatusPointer->stepnumber);
	COPYELEMENT_LOAD(stateTimer)
	COPYELEMENT_LOAD(internalState)
	HOLDPLACE_LOAD(weaponTarget)		/* position for firing weapon at */
	COPYELEMENT_LOAD(obstruction)
	COPYELEMENT_LOAD(wanderData.currentModule)
	HOLDPLACE_LOAD(wanderData.worldPosition)   // THE LEVEL'S REACH (save_checks.h)
	COPYELEMENT_LOAD(IAmCrouched)
	COPYELEMENT_LOAD(lastroundhit)
	COPYELEMENT_LOAD(GibbFactor)
	COPYELEMENT_LOAD(Wounds)

	COPYELEMENT_LOAD(incidentFlag)
	COPYELEMENT_LOAD(incidentTimer)

	COPYELEMENT_LOAD(weapon_variable)
	COPYELEMENT_LOAD(weapon_variable2)
	COPYELEMENT_LOAD(clipammo)
	COPYELEMENT_LOAD(roundsForThisTarget)

	COPYELEMENT_LOAD(Female)
	COPYELEMENT_LOAD(Android)
	COPYELEMENT_LOAD(Skill)
	COPYELEMENT_LOAD(Courage)
	COPYELEMENT_LOAD(Voice)
	COPYELEMENT_LOAD(VoicePitch)

	COPYELEMENT_LOAD(FiringAnim)
	COPYELEMENT_LOAD(Expression)
	COPYELEMENT_LOAD(Target_Expression)
	COPYELEMENT_LOAD(Blink)
	COPYELEMENT_LOAD(SpotFlag)


	//load ai module pointers
	marineStatusPointer->lastmodule = GetPointerFromAIModuleIndex(block->lastmodule_index);
	marineStatusPointer->destinationmodule = GetPointerFromAIModuleIndex(block->destinationmodule_index);
	marineStatusPointer->missionmodule = GetPointerFromAIModuleIndex(block->missionmodule_index);
	marineStatusPointer->fearmodule = GetPointerFromAIModuleIndex(block->fearmodule_index);

	//load target
	COPY_NAME(marineStatusPointer->Target_SBname,block->Target_SBname);
	//the target's name comes from the save file, and can be anything in the level's: only one with a place in the world is kept
	marineStatusPointer->Target = Save_TargetWithAPlace(FindSBWithName(marineStatusPointer->Target_SBname));


	//find the marine's generator
	marineStatusPointer->generator_sbptr = FindSBWithName(block->Generator_SBname);

	//get marine's weapon
	marineStatusPointer->My_Weapon = GetThisNPCMarineWeapon(static_cast<enum marine_npc_weapons>(block->weapon_id));

	//copy strategy block stuff
	Save_RestoreDynamics(sbPtr->DynPtr, &block->dynamics, kSaveHoldsGravityOff);
	sbPtr->integrity = block->integrity;
	sbPtr->SBDamageBlock = block->SBDamageBlock;

	//load hierarchy
	{
		SAVE_BLOCK_HEADER* hier_header = GetNextBlockIfOfType(SaveBlock_Hierarchy);
		if(hier_header)
		{
			LoadHierarchy(hier_header,&marineStatusPointer->HModelController);
		}
	}

	//get section data pointers
	if(marineStatusPointer->My_Weapon)
	{
		marineStatusPointer->My_Gunflash_Section=GetThisSectionData(marineStatusPointer->HModelController.section_data,marineStatusPointer->My_Weapon->GunflashName);
		marineStatusPointer->My_Elevation_Section=GetThisSectionData(marineStatusPointer->HModelController.section_data,marineStatusPointer->My_Weapon->ElevationSection);
	}

	Load_SoundState(&marineStatusPointer->soundHandle);
	Load_SoundState(&marineStatusPointer->soundHandle2);

	//a marine that can't work with what the save file gave it is left out of the game
	if(!Marine_Can_Carry_On(sbPtr, marineStatusPointer))
	{
		DestroyAnyStrategyBlock(sbPtr);
	}
}

// SaveStrategy_Marine: Saves a marine: his numbers, the modules he remembers, the name of his target and of his generator, his weapon, his damage and dynamics blocks, then his model and sounds.
void SaveStrategy_Marine(STRATEGYBLOCK* sbPtr)
{
	MARINE_SAVE_BLOCK *block;
	MARINE_STATUS_BLOCK* marineStatusPointer;

	GET_STRATEGY_SAVE_BLOCK(MARINE_SAVE_BLOCK,block,sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK*) sbPtr->SBdataptr;

	//start copying stuff

 	COPYELEMENT_SAVE(health)
 	COPYELEMENT_SAVE(volleySize)
 	COPYELEMENT_SAVE(primaryWeaponDamage)
 	COPYELEMENT_SAVE(behaviourState)
 	COPYELEMENT_SAVE(lastState)
	COPYELEMENT_SAVE(Mission)
	COPYELEMENT_SAVE(my_spot)
	COPYELEMENT_SAVE(my_facing_point)
	COPYELEMENT_SAVE(nearSpeed)
	COPYELEMENT_SAVE(acceleration)
	COPYELEMENT_SAVE(speedConstant)
	COPYELEMENT_SAVE(accelerationConstant)
	COPYELEMENT_SAVE(mtracker_timer)
	COPYELEMENT_SAVE(suspect_point)
	COPYELEMENT_SAVE(suspicious)
	COPYELEMENT_SAVE(previous_suspicion)
	COPYELEMENT_SAVE(using_squad_suspicion)
	COPYELEMENT_SAVE(sawlastframe)
	COPYELEMENT_SAVE(gotapoint)
	COPYELEMENT_SAVE(lastframe_fallingspeed)
	COPYELEMENT_SAVE(path)
	COPYELEMENT_SAVE(stepnumber)
	COPYELEMENT_SAVE(stateTimer)
	COPYELEMENT_SAVE(internalState)
	COPYELEMENT_SAVE(weaponTarget)		/* position for firing weapon at */
	COPYELEMENT_SAVE(obstruction)
	COPYELEMENT_SAVE(wanderData)
	COPYELEMENT_SAVE(IAmCrouched)
	COPYELEMENT_SAVE(lastroundhit)
	COPYELEMENT_SAVE(GibbFactor)
	COPYELEMENT_SAVE(Wounds)

	COPYELEMENT_SAVE(incidentFlag)
	COPYELEMENT_SAVE(incidentTimer)

	COPYELEMENT_SAVE(weapon_variable)
	COPYELEMENT_SAVE(weapon_variable2)
	COPYELEMENT_SAVE(clipammo)
	COPYELEMENT_SAVE(roundsForThisTarget)

	COPYELEMENT_SAVE(Female)
	COPYELEMENT_SAVE(Android)
	COPYELEMENT_SAVE(Skill)
	COPYELEMENT_SAVE(Courage)
	COPYELEMENT_SAVE(Voice)
	COPYELEMENT_SAVE(VoicePitch)

	COPYELEMENT_SAVE(FiringAnim)
	COPYELEMENT_SAVE(Expression)
	COPYELEMENT_SAVE(Target_Expression)
	COPYELEMENT_SAVE(Blink)
	COPYELEMENT_SAVE(SpotFlag)

	//save ai module pointers
	block->lastmodule_index = GetIndexFromAIModulePointer(marineStatusPointer->lastmodule);
	block->destinationmodule_index = GetIndexFromAIModulePointer(marineStatusPointer->destinationmodule);
	block->missionmodule_index = GetIndexFromAIModulePointer(marineStatusPointer->missionmodule);
	block->fearmodule_index = GetIndexFromAIModulePointer(marineStatusPointer->fearmodule);

	//save target
	COPY_NAME(block->Target_SBname,marineStatusPointer->Target_SBname);

	//save the marine's generator name
	if(marineStatusPointer->generator_sbptr)
	{
		COPY_NAME(block->Generator_SBname,marineStatusPointer->generator_sbptr->SBname);
	}
	else
	{
		COPY_NAME(block->Generator_SBname,Null_Name);
	}

	//save marine's weapon
	if(marineStatusPointer->My_Weapon)
		block->weapon_id = marineStatusPointer->My_Weapon->id;
	else
		block->weapon_id = -1;

	//copy strategy block stuff
	block->dynamics = *sbPtr->DynPtr;
	block->dynamics.CollisionReportPtr=0;

	block->integrity = sbPtr->integrity;
	block->SBDamageBlock = sbPtr->SBDamageBlock;

	//save the hierarchy
	SaveHierarchy(&marineStatusPointer->HModelController);

	Save_SoundState(&marineStatusPointer->soundHandle);
	Save_SoundState(&marineStatusPointer->soundHandle2);

}



/*----------------------------**
** And now the squad state... **
**----------------------------*/


// The marines' shared state as a saved game keeps it: the header, the alert, response level and priority, the squad's suspicion and where it points, the counts of marines, the morale and the index of the alert zone.
typedef struct marine_squad_save_block
{
	SAVE_BLOCK_HEADER header;

	int alertStatus;
	int responseLevel;
	int alertPriority;

	int Squad_Suspicion;
	VECTORCH squad_suspect_point;

	/* Now some stats. */
	int RespondingMarines;
	int Alt_RespondingMarines;

	int NearUnpanickedMarines;
	int Alt_NearUnpanickedMarines;

	int NearPanickedMarines;
	int Alt_NearPanickedMarines;

	int NearBurningMarines;
	int Alt_NearBurningMarines;

	int Squad_Delta_Morale;
	int Nextframe_Squad_Delta_Morale;

	int alertZone_index;

}MARINE_SQUAD_SAVE_BLOCK;
static_assert(sizeof(MARINE_SQUAD_SAVE_BLOCK) == 80, "MARINE_SQUAD_SAVE_BLOCK is kept in a file or sent over the network: its size is part of the format");

#undef SAVELOAD_BEHAV
//defines for load/save macros
#define SAVELOAD_BEHAV (&NpcSquad)


// LoadMarineSquadState: Puts back the saved shared state of the marines (NpcSquad): a block of the wrong size is ignored.
void LoadMarineSquadState(SAVE_BLOCK_HEADER* header)
{
	MARINE_SQUAD_SAVE_BLOCK *block = (MARINE_SQUAD_SAVE_BLOCK*) header;

	//check the size of the save block
	if(header->size!=sizeof(*block)) return;

	//copy stuff

	COPYELEMENT_LOAD(alertStatus)
	COPYELEMENT_LOAD(responseLevel)
	COPYELEMENT_LOAD(alertPriority)
	COPYELEMENT_LOAD(Squad_Suspicion)
	HOLDPLACE_LOAD(squad_suspect_point)
	COPYELEMENT_LOAD(RespondingMarines)
	COPYELEMENT_LOAD(Alt_RespondingMarines)
	COPYELEMENT_LOAD(NearUnpanickedMarines)
	COPYELEMENT_LOAD(Alt_NearUnpanickedMarines)
	COPYELEMENT_LOAD(NearPanickedMarines)
	COPYELEMENT_LOAD(Alt_NearPanickedMarines)
	COPYELEMENT_LOAD(NearBurningMarines)
	COPYELEMENT_LOAD(Alt_NearBurningMarines)
	COPYELEMENT_LOAD(Squad_Delta_Morale)
	COPYELEMENT_LOAD(Nextframe_Squad_Delta_Morale)

	//and an aimodule
	NpcSquad.alertZone = GetPointerFromAIModuleIndex(block->alertZone_index);

}

// SaveMarineSquadState: Saves the shared state of the marines (NpcSquad).
void SaveMarineSquadState()
{
	MARINE_SQUAD_SAVE_BLOCK *block;

	GET_SAVE_BLOCK_POINTER(MARINE_SQUAD_SAVE_BLOCK, block);

	//fill in the header
	block->header.type = SaveBlock_MarineSquad;
	block->header.size = sizeof(*block);

	//copy stuff

	COPYELEMENT_SAVE(alertStatus)
	COPYELEMENT_SAVE(responseLevel)
	COPYELEMENT_SAVE(alertPriority)
	COPYELEMENT_SAVE(Squad_Suspicion)
	COPYELEMENT_SAVE(squad_suspect_point)
	COPYELEMENT_SAVE(RespondingMarines)
	COPYELEMENT_SAVE(Alt_RespondingMarines)
	COPYELEMENT_SAVE(NearUnpanickedMarines)
	COPYELEMENT_SAVE(Alt_NearUnpanickedMarines)
	COPYELEMENT_SAVE(NearPanickedMarines)
	COPYELEMENT_SAVE(Alt_NearPanickedMarines)
	COPYELEMENT_SAVE(NearBurningMarines)
	COPYELEMENT_SAVE(Alt_NearBurningMarines)
	COPYELEMENT_SAVE(Squad_Delta_Morale)
	COPYELEMENT_SAVE(Nextframe_Squad_Delta_Morale)

	//and an aimodule
	block->alertZone_index = GetIndexFromAIModulePointer(NpcSquad.alertZone);
}

// Execute_MNS_DischargeTwoPistols: Runs a drawn marine firing two pistols: he turns to his target and fires one round at a time, each hit or miss rolled as for the pistol, with the clip count going down. He asks to reload when the clip is empty, to wait when he cannot see the target, and to approach when his firing time is over; after the first round, or if he loses his nerve, he takes a new target or taunts.
static STATE_RETURN_CONDITION Execute_MNS_DischargeTwoPistols(STRATEGYBLOCK *sbPtr)
{
	MARINE_STATUS_BLOCK *marineStatusPointer;
	VECTORCH orientationDirn,relPos,relPos2;
	int correctlyOrientated,range;
	int mod,hitroll;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	LOCALASSERT(marineStatusPointer->My_Weapon->id==MNPCW_TwoPistols);

	/* zero velocity */
	LOCALASSERT(sbPtr->DynPtr);
	sbPtr->DynPtr->LinVelocity.vx = 0;
	sbPtr->DynPtr->LinVelocity.vy = 0;
	sbPtr->DynPtr->LinVelocity.vz = 0;

	if(!MarineCanSeeTarget(sbPtr))
	{
		/* Remove the gunflash */
		if(marineStatusPointer->myGunFlash)
		{
			RemoveNPCGunFlashEffect(marineStatusPointer->myGunFlash);
			marineStatusPointer->myGunFlash = NULL;
		}
		/* .... and stop the sound */
		if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) {
			Sound_Stop(marineStatusPointer->soundHandle);
			Sound_Play(marineStatusPointer->My_Weapon->EndSound,"d",&(sbPtr->DynPtr->Position));
		}
		return(SRC_Request_Wait);
	}

	if (marineStatusPointer->clipammo==0) {
		/* Remove the gunflash */
		if(marineStatusPointer->myGunFlash)
		{
			RemoveNPCGunFlashEffect(marineStatusPointer->myGunFlash);
			marineStatusPointer->myGunFlash = NULL;
		}
		return(SRC_Request_Reload);
	}

	#if MARINE_STATE_PRINT
	textprint("Firing pistol... ");
	#endif

	/* Here we must have a target.  Renew suspicion for new arrivals. */
	if (NpcSquad.Squad_Suspicion==0) {
		PointAlert(2,&marineStatusPointer->weaponTarget);
	}

	/* first of all, validate this state: if the target suddenly becomes cloaked, then
	we should switch immediately to wait state.*/

	//if ((marineStatusPointer->HModelController.keyframe_flags)
	//	||(marineStatusPointer->HModelController.Playing==0)) {

	relPos.vx=(marineStatusPointer->Target->DynPtr->Position.vx)-(sbPtr->DynPtr->Position.vx);
	relPos.vy=(marineStatusPointer->Target->DynPtr->Position.vy)-(sbPtr->DynPtr->Position.vy);
	relPos.vz=(marineStatusPointer->Target->DynPtr->Position.vz)-(sbPtr->DynPtr->Position.vz);

	relPos2.vx=(marineStatusPointer->Target->DynPtr->Position.vx)-(marineStatusPointer->Target->DynPtr->PrevPosition.vx);
	relPos2.vy=(marineStatusPointer->Target->DynPtr->Position.vy)-(marineStatusPointer->Target->DynPtr->PrevPosition.vy);
	relPos2.vz=(marineStatusPointer->Target->DynPtr->Position.vz)-(marineStatusPointer->Target->DynPtr->PrevPosition.vz);

	range=VectorDistance((&marineStatusPointer->Target->DynPtr->Position),(&sbPtr->DynPtr->Position));

	if (marineStatusPointer->volleySize==0) {

		//marineStatusPointer->HModelController.Playing=0;
		//marineStatusPointer->HModelController.sequence_timer=0;

		/* Only terminate if you haven't fired yet... */
		if(!MarineCanSeeTarget(sbPtr))
		{
			#if 1
			/* ... and remove the gunflash */
			if(marineStatusPointer->myGunFlash)
			{
				RemoveNPCGunFlashEffect(marineStatusPointer->myGunFlash);
				marineStatusPointer->myGunFlash = NULL;
			}
			#endif

			/* .... and stop the sound */
			if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) {
				Sound_Stop(marineStatusPointer->soundHandle);
				Sound_Play(marineStatusPointer->My_Weapon->EndSound,"d",&(sbPtr->DynPtr->Position));
			}

			#if MARINE_STATE_PRINT
			textprint("Returning no target.\n");
			#endif
			return(SRC_Request_Wait);
		}

		GLOBALASSERT(marineStatusPointer->Target);
		NPCGetTargetPosition(&(marineStatusPointer->weaponTarget),marineStatusPointer->Target);
		/* Fix weapon target! */
		if (marineStatusPointer->My_Weapon->TargetCallibrationShift) {
			marineStatusPointer->weaponTarget.vx-=MUL_FIXED(sbPtr->DynPtr->OrientMat.mat11,
				marineStatusPointer->My_Weapon->TargetCallibrationShift);
			marineStatusPointer->weaponTarget.vy-=MUL_FIXED(sbPtr->DynPtr->OrientMat.mat12,
				marineStatusPointer->My_Weapon->TargetCallibrationShift);
			marineStatusPointer->weaponTarget.vz-=MUL_FIXED(sbPtr->DynPtr->OrientMat.mat13,
				marineStatusPointer->My_Weapon->TargetCallibrationShift);
		}

		/* orientate to firing point first */
		orientationDirn.vx =  marineStatusPointer->weaponTarget.vx - sbPtr->DynPtr->Position.vx;
		orientationDirn.vy = 0;
		orientationDirn.vz = marineStatusPointer->weaponTarget.vz - sbPtr->DynPtr->Position.vz;
		correctlyOrientated = NPCOrientateToVector(sbPtr, &orientationDirn,NPC_TURNRATE,NULL);

		/* we are not correctly orientated to the target: this could happen because we have
		just entered this state, or the target has moved during firing*/
		//if((!correctlyOrientated)||(marineStatusPointer->HModelController.Tweening==Controller_Tweening)) {
		if (!correctlyOrientated) {

			#if 1
			/* stop visual and audio cues: technically, we're not firing at this moment */
			if(marineStatusPointer->myGunFlash)
			{
				RemoveNPCGunFlashEffect(marineStatusPointer->myGunFlash);
				marineStatusPointer->myGunFlash = NULL;
			}
			#endif
			if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) {
				Sound_Stop(marineStatusPointer->soundHandle);
				Sound_Play(marineStatusPointer->My_Weapon->EndSound,"d",&(sbPtr->DynPtr->Position));
			}
			#if MARINE_STATE_PRINT
			textprint("Turning to face.\n");
			#endif
			return(SRC_No_Change);
		}

		/* If you are correctly oriented, you can now fire! */

		marineStatusPointer->volleySize++;
		marineStatusPointer->HModelController.Playing=1;
		if (marineStatusPointer->clipammo>0) {
			marineStatusPointer->clipammo--;
		}
		marineStatusPointer->roundsForThisTarget++;

		/* Alternate gun flash. */
		// the other muzzle is a named part of the model. If it's missing, the marine goes on firing from this one
		{
			SECTION_DATA *otherFlash;

			if (strcmp(marineStatusPointer->My_Gunflash_Section->sempai->Section_Name,"dum flash")==0) {
				otherFlash=GetThisSectionData(marineStatusPointer->HModelController.section_data,"dum L flash");
			} else {
				otherFlash=GetThisSectionData(marineStatusPointer->HModelController.section_data,"dum flash");
			}

			if (otherFlash) {
				marineStatusPointer->My_Gunflash_Section=otherFlash;
			}
		}

		/* look after the gun flash */
		if(marineStatusPointer->myGunFlash) MaintainMarineGunFlash(sbPtr);
		else CreateMarineGunFlash(sbPtr);

		/* look after the sound */
		if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) Sound_Update3d(marineStatusPointer->soundHandle,&(sbPtr->DynPtr->Position));
		else
		{
			Sound_Play(marineStatusPointer->My_Weapon->StartSound,"d",&(sbPtr->DynPtr->Position));
			Sound_Play(marineStatusPointer->My_Weapon->LoopSound,"del",&(sbPtr->DynPtr->Position),&(marineStatusPointer->soundHandle));
		}

		/* Now hit the target with one bullet. */

		mod=SpeedRangeMods(&relPos,&relPos2);

		hitroll=marineStatusPointer->Skill; /* Marine skill... */
		if (marineStatusPointer->Target==Player->ObStrategyBlock) {
			PLAYER_STATUS *playerStatusPtr= (PLAYER_STATUS *) (Player->ObStrategyBlock->SBdataptr);
			LOCALASSERT(playerStatusPtr);
			if ( (AvP.PlayerType==I_Alien)
				||((AvP.PlayerType==I_Predator)&&(playerStatusPtr->cloakOn==1))) {
				/* Vs the player, lighting effects on aliens and cloaked preds. */
				hitroll=MUL_FIXED(hitroll,((CurrentLightAtPlayer>>1)+32767));
			}
		}
		hitroll-=mod;
		hitroll+=marineStatusPointer->My_Weapon->Accuracy;

		{

			/* Handle Damage. */
			if ((FastRandom()&65535)<hitroll) {
				/* DO DAMAGE TO TARGET HERE */

				VECTORCH rel_pos,attack_dir;
				int dist;
				VECTORCH shotvector;

				shotvector.vx=0;
				shotvector.vy=0;
				shotvector.vz=65535;
				RotateVector(&shotvector,&marineStatusPointer->My_Gunflash_Section->SecMat);

				rel_pos.vx=marineStatusPointer->Target->DynPtr->Position.vx-sbPtr->DynPtr->Position.vx;
				rel_pos.vy=marineStatusPointer->Target->DynPtr->Position.vy-sbPtr->DynPtr->Position.vy;
				rel_pos.vz=marineStatusPointer->Target->DynPtr->Position.vz-sbPtr->DynPtr->Position.vz;

				dist=Approximate3dMagnitude(&rel_pos);

				if (VerifyHitShot(sbPtr,marineStatusPointer->Target,&marineStatusPointer->My_Gunflash_Section->World_Offset,&shotvector, marineStatusPointer->My_Weapon->Ammo_Type, 1,dist)) {

					GetDirectionOfAttack(marineStatusPointer->Target,&rel_pos,&attack_dir);
					/* Get hit location? */

					marineStatusPointer->lasthitsection=HitLocationRoll(marineStatusPointer->Target,sbPtr);

					if (marineStatusPointer->lasthitsection) {
						CauseDamageToHModel(marineStatusPointer->lasthitsection->my_controller, marineStatusPointer->Target,&TemplateAmmo[marineStatusPointer->My_Weapon->Ammo_Type].MaxDamage[AvP.Difficulty], ONE_FIXED, marineStatusPointer->lasthitsection,&attack_dir,NULL,0);
					} else {
						CauseDamageToObject(marineStatusPointer->Target,&TemplateAmmo[marineStatusPointer->My_Weapon->Ammo_Type].MaxDamage[AvP.Difficulty], ONE_FIXED,&attack_dir);
					}
				}
			} else {
				GLOBALASSERT(marineStatusPointer->My_Gunflash_Section);
				ProjectNPCShot(sbPtr, marineStatusPointer->Target, &marineStatusPointer->My_Gunflash_Section->World_Offset,&marineStatusPointer->My_Gunflash_Section->SecMat, marineStatusPointer->My_Weapon->Ammo_Type, 1);
			}

			/* Did we get him? */
			if ((NPC_IsDead(marineStatusPointer->Target))&&(marineStatusPointer->My_Weapon->ARealMarine)) {
				/* Only real marines taunt. */
				if ((marineStatusPointer->roundsForThisTarget==1)||(MarineRetreatsInTheFaceOfDanger(sbPtr))) {
					if (Marine_GetNewTarget(&sbPtr->DynPtr->Position,sbPtr)==NULL) {
						/* Huzzah! */
						if(marineStatusPointer->myGunFlash)
						{
							RemoveNPCGunFlashEffect(marineStatusPointer->myGunFlash);
							marineStatusPointer->myGunFlash = NULL;
						}
						if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) {
							Sound_Stop(marineStatusPointer->soundHandle);
							Sound_Play(marineStatusPointer->My_Weapon->EndSound,"d",&(sbPtr->DynPtr->Position));
						}
						marineStatusPointer->lastroundhit=0;
						marineStatusPointer->lasthitsection=NULL;
						return(SRC_Request_Taunt);
					}
				}
			}
		}
	} else {
		/* Remove the gunflash */
		if(marineStatusPointer->myGunFlash)
		{
			RemoveNPCGunFlashEffect(marineStatusPointer->myGunFlash);
			marineStatusPointer->myGunFlash = NULL;
		}
		/* .... and stop the sound */
		if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) {
			Sound_Stop(marineStatusPointer->soundHandle);
			Sound_Play(marineStatusPointer->My_Weapon->EndSound,"d",&(sbPtr->DynPtr->Position));
		}
	}

	marineStatusPointer->stateTimer -= (NormalFrameTime);

	/* You must have fired already. */

	if(marineStatusPointer->stateTimer > 0)	{
		#if MARINE_STATE_PRINT
		textprint("Returning continue at range %d.\n",range);
		#endif
		return(SRC_No_Change);
	}

	if ((range < MARINE_CLOSE_APPROACH_DISTANCE)||(marineStatusPointer->Android)
		//||(marineStatusPointer->volleySize<marineStatusPointer->My_Weapon->MinimumBurstSize))
		)
	{
		/* renew firing, as we are still too close to approach */
		marineStatusPointer->stateTimer = marineStatusPointer->My_Weapon->FiringTime;
		marineStatusPointer->volleySize = 0;
		GLOBALASSERT(marineStatusPointer->Target);
		NPCGetTargetPosition(&(marineStatusPointer->weaponTarget),marineStatusPointer->Target);
		#if MARINE_STATE_PRINT
		textprint("Returning too close renewal at range %d.\n",range);
		#endif
		if (marineStatusPointer->Android==0) {
		//	marineStatusPointer->Courage-=(ONE_FIXED>>3);
		}
		return(SRC_No_Change);
	}
	else
	{
		/* we are far enough away, so return to approach */

		#if MARINE_STATE_PRINT
		textprint("Returning too far termination at range %d.\n",range);
		#endif
		/* Remove the gunflash */
		if(marineStatusPointer->myGunFlash)
		{
			RemoveNPCGunFlashEffect(marineStatusPointer->myGunFlash);
			marineStatusPointer->myGunFlash = NULL;
		}
		marineStatusPointer->volleySize = 0;
		return(SRC_Request_Approach);
	}
	return(SRC_No_Change);
}

// Execute_MNS_DischargeSkeeter: Runs a drawn marine with a skeeter (a launcher of discs): he turns to the target and, when he can see it, throws one (CreateFrisbeeKernel) from the section of the model for it, with the clip count going down. If the target is closer than MinRange, he pulls his pistol. He asks to reload when the clip is empty and to wait when he cannot see the target; when his firing time is over he asks to approach.
static STATE_RETURN_CONDITION Execute_MNS_DischargeSkeeter(STRATEGYBLOCK *sbPtr)
{
	MARINE_STATUS_BLOCK *marineStatusPointer;
	VECTORCH orientationDirn,relPos,relPos2;
	int correctlyOrientated = 0;
	int range = 0;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	#if MARINE_STATE_PRINT
	textprint("Firing Skeeter... ");
	#endif

	/* zero velocity */
	LOCALASSERT(sbPtr->DynPtr);
	sbPtr->DynPtr->LinVelocity.vx = 0;
	sbPtr->DynPtr->LinVelocity.vy = 0;
	sbPtr->DynPtr->LinVelocity.vz = 0;

	/* If a skeeter launcher has started firing, he can't stop! */

	if (marineStatusPointer->clipammo==0) {
		/* Reload here. */
		return(SRC_Request_Reload);
	}

	if (marineStatusPointer->Target) {
		/* Here we must have a target.  Renew suspicion for new arrivals. */
		if (NpcSquad.Squad_Suspicion==0) {
			PointAlert(2,&marineStatusPointer->weaponTarget);
		}
	}

	if (marineStatusPointer->stateTimer==marineStatusPointer->My_Weapon->FiringTime) {

		/* First cycle. */
		if (marineStatusPointer->HModelController.Tweening==Controller_NoTweening) {
			marineStatusPointer->HModelController.Playing=0;
		}

		/* Only terminate if you haven't begun firing yet... */

		if (marineStatusPointer->Target==NULL) {
			#if MARINE_STATE_PRINT
			textprint("Returning no target.\n");
			#endif
			return(SRC_Request_Wait);
		}

		if(!MarineCanSeeTarget(sbPtr))
		{
			#if 1
			/* ... and remove the gunflash */
			if(marineStatusPointer->myGunFlash)
			{
				RemoveNPCGunFlashEffect(marineStatusPointer->myGunFlash);
				marineStatusPointer->myGunFlash = NULL;
			}
			#endif

			/* .... and stop the sound */
			if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) {
				Sound_Stop(marineStatusPointer->soundHandle);
				Sound_Play(marineStatusPointer->My_Weapon->EndSound,"d",&(sbPtr->DynPtr->Position));
			}

			#if MARINE_STATE_PRINT
			textprint("Returning no target.\n");
			#endif
			return(SRC_Request_Wait);
		}

		GLOBALASSERT(marineStatusPointer->Target);
		NPCGetTargetPosition(&(marineStatusPointer->weaponTarget),marineStatusPointer->Target);
		/* Fix weapon target! */
		if (marineStatusPointer->My_Weapon->TargetCallibrationShift) {
			marineStatusPointer->weaponTarget.vx-=MUL_FIXED(sbPtr->DynPtr->OrientMat.mat11,
				marineStatusPointer->My_Weapon->TargetCallibrationShift);
			marineStatusPointer->weaponTarget.vy-=MUL_FIXED(sbPtr->DynPtr->OrientMat.mat12,
				marineStatusPointer->My_Weapon->TargetCallibrationShift);
			marineStatusPointer->weaponTarget.vz-=MUL_FIXED(sbPtr->DynPtr->OrientMat.mat13,
				marineStatusPointer->My_Weapon->TargetCallibrationShift);
		}

		/* orientate to firing point first */
		orientationDirn.vx =  marineStatusPointer->weaponTarget.vx - sbPtr->DynPtr->Position.vx;
		orientationDirn.vy = 0;
		orientationDirn.vz = marineStatusPointer->weaponTarget.vz - sbPtr->DynPtr->Position.vz;
		correctlyOrientated = NPCOrientateToVector(sbPtr, &orientationDirn,NPC_TURNRATE,NULL);

		/* Consider range. */

		relPos.vx=(marineStatusPointer->Target->DynPtr->Position.vx)-(sbPtr->DynPtr->Position.vx);
		relPos.vy=(marineStatusPointer->Target->DynPtr->Position.vy)-(sbPtr->DynPtr->Position.vy);
		relPos.vz=(marineStatusPointer->Target->DynPtr->Position.vz)-(sbPtr->DynPtr->Position.vz);

		relPos2.vx=(marineStatusPointer->Target->DynPtr->Position.vx)-(marineStatusPointer->Target->DynPtr->PrevPosition.vx);
		relPos2.vy=(marineStatusPointer->Target->DynPtr->Position.vy)-(marineStatusPointer->Target->DynPtr->PrevPosition.vy);
		relPos2.vz=(marineStatusPointer->Target->DynPtr->Position.vz)-(marineStatusPointer->Target->DynPtr->PrevPosition.vz);

		range=VectorDistance((&marineStatusPointer->Target->DynPtr->Position),(&sbPtr->DynPtr->Position));

		/* Are they, by some chance, really close? */
		if (range<marineStatusPointer->My_Weapon->MinRange) {
			/* Even a complete idiot wouldn't fire this thing by reflex. */
			return(SRC_Request_PullPistol);
		}

		if (correctlyOrientated) {
			/* If you are correctly oriented, you can now fire! */
			marineStatusPointer->HModelController.Playing=1;
			marineStatusPointer->HModelController.sequence_timer=0;
			marineStatusPointer->stateTimer-=NormalFrameTime;

			if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) {
				Sound_Stop(marineStatusPointer->soundHandle);
			}
			if(marineStatusPointer->soundHandle==SOUND_NOACTIVEINDEX) {
				Sound_Play(marineStatusPointer->My_Weapon->StartSound,"de",&(sbPtr->DynPtr->Position),&(marineStatusPointer->soundHandle));
			}
		}
		return(SRC_No_Change);
	} else if (marineStatusPointer->stateTimer>0) {

		/* We must be in the build up. */
		if (marineStatusPointer->Target) {
			NPCGetTargetPosition(&(marineStatusPointer->weaponTarget),marineStatusPointer->Target);
			/* Fix weapon target! */
			if (marineStatusPointer->My_Weapon->TargetCallibrationShift) {
				marineStatusPointer->weaponTarget.vx-=MUL_FIXED(sbPtr->DynPtr->OrientMat.mat11,
					marineStatusPointer->My_Weapon->TargetCallibrationShift);
				marineStatusPointer->weaponTarget.vy-=MUL_FIXED(sbPtr->DynPtr->OrientMat.mat12,
					marineStatusPointer->My_Weapon->TargetCallibrationShift);
				marineStatusPointer->weaponTarget.vz-=MUL_FIXED(sbPtr->DynPtr->OrientMat.mat13,
					marineStatusPointer->My_Weapon->TargetCallibrationShift);
			}

			/* orientate to firing point first */
			orientationDirn.vx =  marineStatusPointer->weaponTarget.vx - sbPtr->DynPtr->Position.vx;
			orientationDirn.vy = 0;
			orientationDirn.vz = marineStatusPointer->weaponTarget.vz - sbPtr->DynPtr->Position.vz;
			correctlyOrientated = NPCOrientateToVector(sbPtr, &orientationDirn,NPC_TURNRATE,NULL);
		} else {
			/* Tough! */
			correctlyOrientated = 1;
		}

		/* look after the gun flash */
		if(marineStatusPointer->myGunFlash) {
			MaintainMarineGunFlash(sbPtr);
		} else {
			CreateMarineGunFlash(sbPtr);
		}

		/* look after the sound */
		if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) {
			Sound_Update3d(marineStatusPointer->soundHandle,&(sbPtr->DynPtr->Position));
		}

		marineStatusPointer->stateTimer -= NormalFrameTime;

		#if MARINE_STATE_PRINT
		textprint("Turning to face.\n");
		#endif
		return(SRC_No_Change);

	} else {
		/* Now fire a skeeter. */

		/* Remove the gunflash */
		if(marineStatusPointer->myGunFlash)
		{
			RemoveNPCGunFlashEffect(marineStatusPointer->myGunFlash);
			marineStatusPointer->myGunFlash = NULL;
		}
		/* .... and stop the sound */
		if(marineStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX) {
			Sound_Stop(marineStatusPointer->soundHandle);
			Sound_Play(marineStatusPointer->My_Weapon->EndSound,"d",&(sbPtr->DynPtr->Position));
		}

		{
			SECTION_DATA *rocket_section;

			rocket_section=GetThisSectionData(marineStatusPointer->HModelController.section_data,"dum flash");

			// the muzzle is a named part of the model. It may be missing, and then nothing is fired
			if (rocket_section)
			{
				CreateFrisbeeKernel(&rocket_section->World_Offset, &rocket_section->SecMat,0);
			}

			if (marineStatusPointer->clipammo>0) {
				marineStatusPointer->clipammo--;
			}
		}

		/* You must have fired already. */

		if(range < MARINE_CLOSE_APPROACH_DISTANCE)
		{
			/* renew firing, as we are still too close to approach */
			marineStatusPointer->stateTimer = marineStatusPointer->My_Weapon->FiringTime;
			marineStatusPointer->volleySize = 0;
			GLOBALASSERT(marineStatusPointer->Target);
			NPCGetTargetPosition(&(marineStatusPointer->weaponTarget),marineStatusPointer->Target);
			#if MARINE_STATE_PRINT
			textprint("Returning too close renewal at range %d.\n",range);
			#endif
			return(SRC_No_Change);
		}
		else
		{
			/* we are far enough away, so return to approach */

			#if MARINE_STATE_PRINT
			textprint("Returning too far termination at range %d.\n",range);
			#endif
			return(SRC_Request_Approach);
		}

	}

	return(SRC_No_Change);
}

// Execute_MNS_AcidAvoidance: Runs a drawn marine that is getting away from acid: he moves away from it (nearSpeed) with his moving animation until a second has passed, then asks to approach; a blocked way asks for avoidance.
static STATE_RETURN_CONDITION Execute_MNS_AcidAvoidance(STRATEGYBLOCK *sbPtr)
{
	MARINE_STATUS_BLOCK *marineStatusPointer;
	DYNAMICSBLOCK *dynPtr;
	VECTORCH velocityDirection = {0,0,0};

	/* Your mission: to advance out of the acid. */

	LOCALASSERT(sbPtr);
	marineStatusPointer=(MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	dynPtr = sbPtr->DynPtr;
	LOCALASSERT(marineStatusPointer);
	LOCALASSERT(dynPtr);

	/* Where are we going? */

	marineStatusPointer->stateTimer-=NormalFrameTime;
	if (marineStatusPointer->stateTimer<0) {
		return(SRC_Request_Approach);
	}

	/* Ok: should have a current target at this stage... */
	NPCGetMovementDirection(sbPtr, &velocityDirection, &(marineStatusPointer->wanderData.worldPosition),&marineStatusPointer->waypointManager);
	NPCSetVelocity(sbPtr, &velocityDirection, marineStatusPointer->nearSpeed);
	HandleMovingAnimations(sbPtr);

	if (New_NPC_IsObstructed(sbPtr,&marineStatusPointer->avoidanceManager)) {
		/* Go to all new avoidance. */
		return(SRC_Request_Avoidance);
	}
	return(SRC_No_Change);

}

// Marine_Activate_AcidAvoidance_State: Makes a marine get away from acid: the state is acid avoidance for a second, and he moves along the direction the acid was travelling (incidence), or, if there is none, along the way his own orientation matrix gives, flattened to the floor (AlignVelocityToGravity); he plays his moving animation.
void Marine_Activate_AcidAvoidance_State(STRATEGYBLOCK *sbPtr, VECTORCH *incidence) {

	MARINE_STATUS_BLOCK *marineStatusPointer;

	LOCALASSERT(sbPtr);
	marineStatusPointer = (MARINE_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(marineStatusPointer);

	marineStatusPointer->gotapoint=0;

	NPC_InitMovementData(&(marineStatusPointer->moveData));
	NPC_InitWanderData(&(marineStatusPointer->wanderData));
	InitWaypointManager(&marineStatusPointer->waypointManager);
	marineStatusPointer->volleySize = 0;
	marineStatusPointer->lastState=marineStatusPointer->behaviourState;
	marineStatusPointer->behaviourState = MBS_AcidAvoidance;
	marineStatusPointer->stateTimer = ONE_FIXED;

	/* Get a destination. */
	{
		VECTORCH dest;
		if (incidence) {
			dest=*incidence;
		} else {
			/* Boo. */
			dest.vx=sbPtr->DynPtr->OrientMat.mat11;
			dest.vy=sbPtr->DynPtr->OrientMat.mat12;
			dest.vy=sbPtr->DynPtr->OrientMat.mat13; // BJD - FIXME
		}
		AlignVelocityToGravity(sbPtr,&dest);
		if (Approximate3dMagnitude(&dest)==0) {
			/* Boo. */
			dest.vx=sbPtr->DynPtr->OrientMat.mat11;
			dest.vy=sbPtr->DynPtr->OrientMat.mat12;
			dest.vy=sbPtr->DynPtr->OrientMat.mat13; // BJD - FIXME
		}
		marineStatusPointer->wanderData.worldPosition=sbPtr->DynPtr->Position;

		marineStatusPointer->wanderData.worldPosition.vx+=(dest.vx>>6);
		marineStatusPointer->wanderData.worldPosition.vy+=(dest.vy>>6);
		marineStatusPointer->wanderData.worldPosition.vz+=(dest.vz>>6);

	}

	/* Not sure we need an expression for this one. */
	#if 0
	Marine_QueueNeutralExpression(sbPtr);
	#endif

	HandleMovingAnimations(sbPtr);

}
