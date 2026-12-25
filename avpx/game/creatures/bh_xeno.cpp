// Modified 2026-11-11 for the AvP port:
//   a save can't turn the level's walls or its gravity off for a xenoborg (Save_RestoreDynamics, save_checks.h)
// Modified 2026-11-07 for the AvP port:
//   a xenoborg's block starts cleared, and the pointers to its moving parts are set as soon as it's made, not on its
//   first turn, so waking it before then can't write through whatever the memory last held
//   a xenoborg whose model isn't loaded isn't made, and the log says which model (found through
//   Bobblen's avp-forever, commit 207704e)
// Modified 2026-11-06 for the AvP port:
//   a network game that plays the same as single player has xenoborgs, on the host
//   when this dies on the host, its death target reaches the other machines
//   a xenoborg that has just been killed no longer has its freed block read and written
//   a xenoborg only goes after the players on other machines, not everything they throw and leave behind
/* Patrick 4/7/97 ----------------------------------------------------
  Source file for Xenoborg AI behaviour functions....
  --------------------------------------------------------------------*/
// AvP port by Barry Duncan.
// Modified 2026-11-03 for the AvP port:
//   deleted an old, switched-off (#if 0) version of a few lines of the head-turning code, which was never
//   compiled, so code scanners can read the file; the game runs the same code as before;
//   a pointer the compiler could not prove was set now starts at a safe value; the game runs the same as before
//   a Xenoborg placed outside every module is left out, instead of crashing
//   a Xenoborg left without its animations by a save file is left out of the game
//   the neck is checked before use, because a save file can leave it out
// Modified 2026-11-04 for the AvP port:
//   a saved dynamics block is put back through Save_RestoreDynamics, which keeps out what a save must not set.

/* ChrisF 6/7/98.  Hopeless.  I'll have to take off and nuke the
 entire site from orbit. */
#include "3dc.h"
#include "io.h"
#include "inline.h"
#include "module.h"
#include "strategy_def.h"
#include "gamedef.h"
#include "bh_types.h"
#include "compiled_shapes.h"
#include "dynblock.h"
#include "save_checks.h"
#include "dynamics.h"
#include "pfarlocs.h"
#include "pvisible.h"
#include "bh_predator.h"
#include "bh_xeno.h"
#include "lighting.h"
#include "bh_weapon.h"
#include "weapons.h"
#include "bh_debris.h"
#include "plat_shp.h"
#include "particle.h"
#include "ai_sight.h"
#include "sequences.h"
#include "huddefs.h"
#include "showcmds.h"
#include "sfx.h"
#include "bh_marine.h"
#include "bh_far.h"
#include "pldghost.h"
#include "pheromone.h"
#include "targeting.h"
#include "dxlog.h"
#include "los.h"
#include "bh_alien.h"
#include "bh_corpse.h"
#include "bh_dummy.h"
#include "player.h"
#define UseLocalAssert TRUE
#include "ourasert.h"
#include "psnd.h"

#define XENO_SENTRYTIME	(20)
#define FAR_XENO_ACTIVITY	0
#define FAR_XENO_FIRING		0

#define XENO_WALKING_ANIM_SPEED	(ONE_FIXED<<1)
#define XENO_TURNING_ANIM_SPEED	(ONE_FIXED<<1)

/* external global variables used in this file */
extern int ModuleArraySize;
// Defined in view.cpp: one byte for each module, not 0 when that module can be seen this frame.
extern char *ModuleCurrVisArray;
// Defined in game.cpp: an eight-byte name of no thing, which creatures use to say they have no target.
extern unsigned char Null_Name[8];

// A vector of no length, (0, 0, 0).
VECTORCH null_vec={0,0,0};

// GetHierarchyAlternateShapeSetFromLibrary: Defined in the level loader (projload.cpp): the alternative shapes a model hierarchy can have, found by the level file name and the name of the shape set.
extern HIERARCHY_SHAPE_REPLACEMENT* GetHierarchyAlternateShapeSetFromLibrary(const char* rif_name,const char* shape_set_name);
// GetNamedHierarchyFromLibrary: Defined in the level loader (projload.cpp): the root of the model hierarchy called hier_name in the hierarchies of the level file rif_name, or 0 if it is not there.
extern SECTION * GetNamedHierarchyFromLibrary(const char * rif_name, const char * hier_name);
// HandleWeaponImpact: Defined in the weapons code (weapons.cpp): what happens where a shot of the ammunition AmmoID hits sbPtr at positionPtr, coming along directionPtr, multiple times over.
extern void HandleWeaponImpact(VECTORCH *positionPtr, STRATEGYBLOCK *sbPtr, enum AMMO_ID AmmoID, VECTORCH *directionPtr, int multiple, SECTION_DATA *section_pointer);
// PrintDebuggingText: Defined in io.cpp: writes a formatted line to the debugging text.
int PrintDebuggingText(const char* t, ...);
// CurrentGameStats_CreatureKilled: Defined in the game statistics code: counts the kill of the creature sbPtr (and the part sectionDataPtr that was hit) in the game's statistics.
extern void CurrentGameStats_CreatureKilled(STRATEGYBLOCK *sbPtr, SECTION_DATA *sectionDataPtr);

// A debugging switch; when it is on, text about the xenoborgs is shown.
int ShowXenoStats=0;

// A number added to the right arm's pan angle when it aims (in Xeno_RightArmMovement_TrackToAngles), 40 to start with; the game's variables (cconvars.cpp) can change it.
int RATweak=40;

// EnforceXenoborgShapeAnimSequence_Core: Starts the xenoborg's animation only if it is not already playing that sequence and animation (defined further down).
void EnforceXenoborgShapeAnimSequence_Core(STRATEGYBLOCK *sbPtr,HMODEL_SEQUENCE_TYPES type, int subtype, int length, int tweeningtime);
// SetXenoborgShapeAnimSequence_Core: Starts the xenoborg's animation: sequence set type, animation subtype, of length length, tweened over tweeningtime (none if it is 0 or less), and playing (defined further down).
void SetXenoborgShapeAnimSequence_Core(STRATEGYBLOCK *sbPtr,HMODEL_SEQUENCE_TYPES type, int subtype, int length, int tweeningtime);
// SetXenoborgShapeAnimSequence: Starts the xenoborg's animation, tweened from the last pose over a quarter of a second (defined further down).
void SetXenoborgShapeAnimSequence(STRATEGYBLOCK *sbPtr,HMODEL_SEQUENCE_TYPES type, int subtype, int length);
// XenoborgHandleMovingAnimation: Plays the xenoborg's walking animation at the speed it is really moving at (fast or slow), or its standing animation when it is hardly moving (defined further down).
void XenoborgHandleMovingAnimation(STRATEGYBLOCK *sbPtr);

// ComputeDeltaValues: Turns the xenoborg's head pan and tilt, arm pans and tilts and torso twist (kept in the status block as angles) into the positions of its seven delta animations, kept within each part's limits (defined further down).
static void ComputeDeltaValues(STRATEGYBLOCK *sbPtr);
// KillXeno: Defined further down in this file.
static void KillXeno(STRATEGYBLOCK *sbPtr,int wounds,DAMAGE_PROFILE *damage, int multiple,VECTORCH *incoming);
// CreateXenoborg: Makes a xenoborg at Position, as the game's command does (defined further down).
void CreateXenoborg(VECTORCH *Position,int type);
// VerifyDeltaControllers: Looks up the xenoborg's seven delta animations (HeadPan, HeadTilt, LeftArmPan, LeftArmTilt, RightArmPan, RightArmTilt, TorsoTwist) and keeps pointers to them in its data (defined further down).
static void VerifyDeltaControllers(STRATEGYBLOCK *sbPtr);
// Xenoborg_ActivateAllDeltas: Marks all seven delta animations of the xenoborg's moving parts as active (defined further down).
void Xenoborg_ActivateAllDeltas(STRATEGYBLOCK *sbPtr);
// Xenoborg_DeactivateAllDeltas: Marks all seven delta animations of the xenoborg's moving parts as not active (defined further down).
void Xenoborg_DeactivateAllDeltas(STRATEGYBLOCK *sbPtr);
// Xenoborg_GetNewTarget: Picks the nearest target for a xenoborg at xenopos (defined further down).
STRATEGYBLOCK *Xenoborg_GetNewTarget(VECTORCH *xenopos, STRATEGYBLOCK *me);
// Xenoborg_GetRelativeAngles: Works out the angles anglex (sideways) and angley (up) at which the target's tracking point lies from pivotPoint, in the xenoborg's own directions (defined further down).
void Xenoborg_GetRelativeAngles(STRATEGYBLOCK *sbPtr, int *anglex, int *angley, VECTORCH *pivotPoint);
// Xeno_UpdateTargetTrackPos: Records where the target is now (its targeting point) in targetTrackPos; with no target it leaves it (defined further down).
void Xeno_UpdateTargetTrackPos(STRATEGYBLOCK *sbPtr);
// Xeno_Activation_Test: Whether a xenoborg should wake (defined further down).
int Xeno_Activation_Test(STRATEGYBLOCK *sbPtr);

// Xeno_HeadMovement_ScanLeftRight: Swings the xenoborg's head from side to side between its pan limits (XENO_HEADPAN_GIMBALL), by NormalFrameTime shifted right by rate each frame; headpandir says which way it goes now (defined further down).
void Xeno_HeadMovement_ScanLeftRight(STRATEGYBLOCK *sbPtr,int rate);
// Xeno_HeadMovement_ScanUpDown: Swings the xenoborg's head up and down between its tilt limits (XENO_HEADTILT_GIMBALL), by NormalFrameTime shifted right by rate each frame; headtiltdir says which way it goes now (defined further down).
void Xeno_HeadMovement_ScanUpDown(STRATEGYBLOCK *sbPtr,int rate);
// Xeno_LeftArmMovement_TrackLeftRight: Swings the left arm from side to side between its pan limits (XENO_LEFTARM_CW_GIMBALL and XENO_LEFTARM_ACW_GIMBALL), by NormalFrameTime shifted right by rate each frame (defined further down).
void Xeno_LeftArmMovement_TrackLeftRight(STRATEGYBLOCK *sbPtr,int rate);
// Xeno_LeftArmMovement_TrackUpDown: Swings the left arm up and down between its tilt limits, by NormalFrameTime shifted right by rate each frame (defined further down).
void Xeno_LeftArmMovement_TrackUpDown(STRATEGYBLOCK *sbPtr,int rate);
// Xeno_RightArmMovement_TrackLeftRight: Swings the right arm from side to side between its pan limits (XENO_RIGHTARM_CW_GIMBALL and XENO_RIGHTARM_ACW_GIMBALL), by NormalFrameTime shifted right by rate each frame (defined further down).
void Xeno_RightArmMovement_TrackLeftRight(STRATEGYBLOCK *sbPtr,int rate);
// Xeno_RightArmMovement_TrackUpDown: Swings the right arm up and down between its tilt limits, by NormalFrameTime shifted right by rate each frame (defined further down).
void Xeno_RightArmMovement_TrackUpDown(STRATEGYBLOCK *sbPtr,int rate);
// Xeno_TorsoMovement_TrackLeftRight: Twists the torso from side to side between its limits (XENO_TORSO_GIMBALL), by NormalFrameTime shifted right by rate each frame, and marks the torso as moving, and the right arm's tilt animation as active (defined further down).
void Xeno_TorsoMovement_TrackLeftRight(STRATEGYBLOCK *sbPtr,int rate);
// Xeno_LeftArmMovement_WaveUp: Waves the left arm up and down between the head tilt limit and the arm pitch limit (XENO_ARM_PITCH_GIMBALL), by NormalFrameTime shifted right by rate each frame (defined further down).
void Xeno_LeftArmMovement_WaveUp(STRATEGYBLOCK *sbPtr,int rate);
// Xeno_RightArmMovement_WaveUp: Waves the right arm up and down between the head tilt limit and the arm pitch limit (XENO_ARM_PITCH_GIMBALL), by NormalFrameTime shifted right by rate each frame (defined further down).
void Xeno_RightArmMovement_WaveUp(STRATEGYBLOCK *sbPtr,int rate);
// Xeno_TorsoMovement_TrackToAngle: Turns the torso's twist towards in_anglex, by NormalFrameTime shifted right by rate each frame, kept to the torso's limit (XENO_TORSO_GIMBALL) (defined further down).
void Xeno_TorsoMovement_TrackToAngle(STRATEGYBLOCK *sbPtr,int rate,int in_anglex);

// Xenoborg_MaintainLeftGun: Fires the left gun while it is firing (defined further down).
void Xenoborg_MaintainLeftGun(STRATEGYBLOCK *sbPtr);
// Xenoborg_MaintainRightGun: Fires the right gun while it is firing (defined further down).
void Xenoborg_MaintainRightGun(STRATEGYBLOCK *sbPtr);
// Xeno_MaintainLasers: Keeps the three targeting lasers (head and two arms) going (defined further down).
void Xeno_MaintainLasers(STRATEGYBLOCK *sbPtr);
// Xeno_SwitchLED: Sets the animation of the xenoborg's light section ("led") to state, which turns the light on or off (defined further down).
void Xeno_SwitchLED(STRATEGYBLOCK *sbPtr,int state);
// Xeno_Stomp: Plays the sound of a footstep at the right or left foot when the walking animation says one has come down (defined further down).
void Xeno_Stomp(STRATEGYBLOCK *sbPtr);
// Xeno_MaintainSounds: Keeps the sounds of the xenoborg's moving parts: for the head, each arm and the torso, a start sound and a looping whirr while it moves, and an end sound when it stops (defined further down).
void Xeno_MaintainSounds(STRATEGYBLOCK *sbPtr);

// Xeno_HeadMovement_TrackToAngles: Turns the head's pan (counted from the torso's twist) and tilt towards in_anglex and in_angley, by NormalFrameTime shifted right by rate each frame, kept to the head's limits (defined further down).
int Xeno_HeadMovement_TrackToAngles(STRATEGYBLOCK *sbPtr,int rate,int in_anglex,int in_angley);
// Xeno_TorsoMovement_TrackToAngles: Nothing defines it, and nothing calls it.
void Xeno_TorsoMovement_TrackToAngles(STRATEGYBLOCK *sbPtr,int rate,int in_anglex);
// Xeno_LeftArmMovement_TrackToAngles: Turns the left arm's pan (counted from the torso's twist) and tilt towards in_anglex and in_angley, by NormalFrameTime shifted right by rate each frame, kept to the arm's limits (defined further down).
int Xeno_LeftArmMovement_TrackToAngles(STRATEGYBLOCK *sbPtr,int rate,int in_anglex,int in_angley);
// Xeno_RightArmMovement_TrackToAngles: Turns the right arm's pan (counted from the torso's twist) and tilt towards in_anglex and in_angley, by NormalFrameTime shifted right by rate each frame, kept to the arm's limits (defined further down).
int Xeno_RightArmMovement_TrackToAngles(STRATEGYBLOCK *sbPtr,int rate,int in_anglex,int in_angley);
// Xeno_TorsoMovement_Centre: Brings the torso's twist back to the middle, by NormalFrameTime shifted right by rate each frame (defined further down).
void Xeno_TorsoMovement_Centre(STRATEGYBLOCK *sbPtr,int rate);
// Xeno_LeftArmMovement_Centre: Brings the left arm's pan and tilt back to the middle, by NormalFrameTime shifted right by rate each frame (defined further down).
void Xeno_LeftArmMovement_Centre(STRATEGYBLOCK *sbPtr,int rate);
// Xeno_RightArmMovement_Centre: Brings the right arm's pan and tilt back to the middle, by NormalFrameTime shifted right by rate each frame (defined further down).
void Xeno_RightArmMovement_Centre(STRATEGYBLOCK *sbPtr,int rate);
// Xeno_Limbs_ShootTheRoof: Raises both arms and sets both to fire, so that the xenoborg shoots into the air (defined further down).
void Xeno_Limbs_ShootTheRoof(STRATEGYBLOCK *sbPtr);

// Xeno_Enter_PowerUp_State: Starts the xenoborg powering up (only from the inactive state) (defined further down).
void Xeno_Enter_PowerUp_State(STRATEGYBLOCK *sbPtr);
// Xeno_Enter_PowerDown_State: Starts the xenoborg powering down (not when it is already inactive) (defined further down).
void Xeno_Enter_PowerDown_State(STRATEGYBLOCK *sbPtr);
// Xeno_Enter_ActiveWait_State: Puts the xenoborg in the active waiting state: the powered-up standing animation, no velocity, its power sounds stopped (defined further down).
void Xeno_Enter_ActiveWait_State(STRATEGYBLOCK *sbPtr);
// Xeno_Enter_Dormant_State: Puts the xenoborg in the inactive state: the powered-down standing animation, no velocity, and its sounds stopped (defined further down).
void Xeno_Enter_Dormant_State(STRATEGYBLOCK *sbPtr);
// Xeno_Enter_TurnToFace_State: Puts the xenoborg in the turning state (the animation is chosen as it turns), with no velocity and its sounds stopped (defined further down).
void Xeno_Enter_TurnToFace_State(STRATEGYBLOCK *sbPtr);
// Xeno_Enter_Following_State: Puts the xenoborg in the following state, in which it follows its target (defined further down).
void Xeno_Enter_Following_State(STRATEGYBLOCK *sbPtr);
// Xeno_Enter_Returning_State: Puts the xenoborg in the returning state, in which it goes back to its own place; it forgets its target (defined further down).
void Xeno_Enter_Returning_State(STRATEGYBLOCK *sbPtr);
// Xeno_Enter_ShootingTheRoof_State: Puts the xenoborg in the shooting-the-roof state, with no velocity and its sounds stopped (defined further down).
void Xeno_Enter_ShootingTheRoof_State(STRATEGYBLOCK *sbPtr);

// Execute_Xeno_Dying: Runs a dying xenoborg: it keeps still and counts its dying time down; if it is drawn it melts into the ground (defined further down).
void Execute_Xeno_Dying(STRATEGYBLOCK *sbPtr);
// Execute_Xeno_Inactive: Runs an inactive xenoborg (defined further down).
void Execute_Xeno_Inactive(STRATEGYBLOCK *sbPtr);
// Execute_Xeno_PowerUp: Runs a xenoborg that is powering up (defined further down).
void Execute_Xeno_PowerUp(STRATEGYBLOCK *sbPtr);
// Execute_Xeno_PowerDown: Runs a xenoborg that is powering down: it waits for the animation to finish (out of sight it counts the time itself), then goes to the inactive state (defined further down).
void Execute_Xeno_PowerDown(STRATEGYBLOCK *sbPtr);
// Execute_Xeno_ActiveWait: Runs a drawn xenoborg that is waiting, powered up (defined further down).
void Execute_Xeno_ActiveWait(STRATEGYBLOCK *sbPtr);
// Execute_Xeno_TurnToFace: Runs a drawn xenoborg that is turning to face its target (defined further down).
void Execute_Xeno_TurnToFace(STRATEGYBLOCK *sbPtr);
// Execute_Xeno_Follow: Runs a drawn xenoborg that is following a target it cannot see (defined further down).
void Execute_Xeno_Follow(STRATEGYBLOCK *sbPtr);
// Execute_Xeno_Return: Runs a drawn xenoborg that is going back to its own place (defined further down).
void Execute_Xeno_Return(STRATEGYBLOCK *sbPtr);
// Execute_Xeno_Avoidance: Runs a drawn xenoborg that is getting round something that blocked it (defined further down).
void Execute_Xeno_Avoidance(STRATEGYBLOCK *sbPtr);
// Execute_Xeno_ShootTheRoof: Runs a drawn xenoborg that is shooting at a target above it (defined further down).
void Execute_Xeno_ShootTheRoof(STRATEGYBLOCK *sbPtr);

// Execute_Xeno_ActiveWait_Far: Runs a xenoborg out of sight that is waiting, powered up (defined further down).
void Execute_Xeno_ActiveWait_Far(STRATEGYBLOCK *sbPtr);
// Execute_Xeno_TurnToFace_Far: Runs a xenoborg out of sight that is turning to face its target: with no target it goes back to waiting; otherwise it turns quickly, and goes back to waiting when it faces it (defined further down).
void Execute_Xeno_TurnToFace_Far(STRATEGYBLOCK *sbPtr);
// Execute_Xeno_Follow_Far: Runs a xenoborg out of sight that is following a target it cannot see (defined further down).
void Execute_Xeno_Follow_Far(STRATEGYBLOCK *sbPtr);
// Execute_Xeno_Return_Far: Runs a xenoborg out of sight that is going back to its own place (defined further down).
void Execute_Xeno_Return_Far(STRATEGYBLOCK *sbPtr);
// Execute_Xeno_Avoidance_Far: Runs a xenoborg out of sight that was avoiding something: far xenoborgs meet no obstacles, so it goes straight back to the state it came from (defined further down).
void Execute_Xeno_Avoidance_Far(STRATEGYBLOCK *sbPtr);

// XenoActivation_FrustumReject: Whether a target is inside the xenoborg's cone for waking up (defined further down).
int XenoActivation_FrustumReject(VECTORCH *localOffset);

/* Begin Code! */

// CastXenoborg: Makes a xenoborg 2000 units in front of the player, in the direction the player faces. In a multiplayer game it makes none and the screen says so.
void CastXenoborg(void) {

	#define BOTRANGE 2000

	VECTORCH position;

	if (AvP.Network!=I_No_Network) {
		NewOnScreenMessage("NO XENOBORGS IN MULTIPLAYER MODE");
		return;
	}

	position=Player->ObStrategyBlock->DynPtr->Position;
	position.vx+=MUL_FIXED(Player->ObStrategyBlock->DynPtr->OrientMat.mat31,BOTRANGE);
	position.vy+=MUL_FIXED(Player->ObStrategyBlock->DynPtr->OrientMat.mat32,BOTRANGE);
	position.vz+=MUL_FIXED(Player->ObStrategyBlock->DynPtr->OrientMat.mat33,BOTRANGE);

	CreateXenoborg(&position, 0);

}

// CreateXenoborg: Makes a xenoborg at Position, as the game's command does: a strategy block with a dynamics block (mass 500), the NPC data of a xenoborg, inactive, with its model and seven delta animations (head, arms, torso); it must be inside a module, else it is removed again. Then it is made near.
void CreateXenoborg(VECTORCH *Position,int type)
{
	STRATEGYBLOCK* sbPtr;
	int i;

	/* create and initialise a strategy block */
	sbPtr = CreateActiveStrategyBlock();
	if(!sbPtr) {
		NewOnScreenMessage("FAILED TO CREATE BOT: SB CREATION FAILURE");
		return; /* failure */
	}
	InitialiseSBValues(sbPtr);

	sbPtr->I_SBtype = I_BehaviourXenoborg;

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

		dynPtr->Mass=500; /* As opposed to 160. */
	}
	else
	{
		/* dynamics block allocation failed... */
		RemoveBehaviourStrategy(sbPtr);
		NewOnScreenMessage("FAILED TO CREATE BOT: DYNBLOCK CREATION FAILURE");
		return;
	}

	sbPtr->shapeIndex = 0;

	sbPtr->maintainVisibility = 1;
	sbPtr->containingModule = ModuleFromPosition(&(sbPtr->DynPtr->Position), (MODULE*)0);
	if (!sbPtr->containingModule)
	{
		/* it isn't inside any module, and the lines below need one, so it can't be placed */
		RemoveBehaviourStrategy(sbPtr);
		return;
	}

	/* create, initialise and attach an alien data block */
	sbPtr->SBdataptr = (void *)AllocateMem(sizeof(XENO_STATUS_BLOCK));
	if(sbPtr->SBdataptr)
	{
		SECTION *root_section;
		XENO_STATUS_BLOCK *xenoStatus = (XENO_STATUS_BLOCK *)sbPtr->SBdataptr;

		// The memory comes as it was last left, so every field starts at nothing before the ones below are set. Anything
		// missed is then an empty pointer, which fails plainly, not an old one that writes over something else.
		memset(xenoStatus, 0, sizeof(*xenoStatus));

		NPC_InitMovementData(&(xenoStatus->moveData));
		NPC_InitWanderData(&(xenoStatus->wanderData));
		InitWaypointManager(&xenoStatus->waypointManager);

		/* Initialise xenoborg's stats */
		{
			NPC_DATA *NpcData;

			NpcData=GetThisNpcData(I_NPC_Xenoborg);
			LOCALASSERT(NpcData);
			sbPtr->SBDamageBlock.Health=NpcData->StartingStats.Health<<ONE_FIXED_SHIFT;
			sbPtr->SBDamageBlock.Armour=NpcData->StartingStats.Armour<<ONE_FIXED_SHIFT;
			sbPtr->SBDamageBlock.SB_H_flags=NpcData->StartingStats.SB_H_flags;
		}

		xenoStatus->behaviourState=XS_Inactive;
		xenoStatus->lastState=XS_Inactive;
		xenoStatus->Target=NULL;
		COPY_NAME(xenoStatus->Target_SBname,Null_Name);
		xenoStatus->targetTrackPos.vx=0;
		xenoStatus->targetTrackPos.vy=0;
		xenoStatus->targetTrackPos.vz=0;

		xenoStatus->Wounds=0;
		xenoStatus->GibbFactor=0;
		xenoStatus->stateTimer=XENO_POWERDOWN_TIME;
		xenoStatus->my_module=sbPtr->containingModule->m_aimodule;
		xenoStatus->my_spot_therin=sbPtr->DynPtr->Position;
		{
			/* Pull out my_orientdir_therin. */
			xenoStatus->my_orientdir_therin.vx=0;
			xenoStatus->my_orientdir_therin.vy=0;
			xenoStatus->my_orientdir_therin.vz=1000;

			RotateVector(&xenoStatus->my_orientdir_therin,&sbPtr->DynPtr->OrientMat);
		}
		xenoStatus->module_range=7;
		xenoStatus->UpTime=XENO_SENTRYTIME*ONE_FIXED;
		xenoStatus->Head_Pan=0;
		xenoStatus->Head_Tilt=0;
		xenoStatus->Left_Arm_Pan=0;
		xenoStatus->Left_Arm_Tilt=0;
		xenoStatus->Right_Arm_Pan=0;
		xenoStatus->Right_Arm_Tilt=0;
		xenoStatus->Torso_Twist=0;

		xenoStatus->headpandir=0;
		xenoStatus->headtiltdir=0;
		xenoStatus->leftarmpandir=0;
		xenoStatus->leftarmtiltdir=0;
		xenoStatus->rightarmpandir=0;
		xenoStatus->rightarmtiltdir=0;
		xenoStatus->torsotwistdir=0;

		xenoStatus->Old_Head_Pan=0;
		xenoStatus->Old_Head_Tilt=0;
		xenoStatus->Old_Left_Arm_Pan=0;
		xenoStatus->Old_Left_Arm_Tilt=0;
		xenoStatus->Old_Right_Arm_Pan=0;
		xenoStatus->Old_Right_Arm_Tilt=0;
		xenoStatus->Old_Torso_Twist=0;

		xenoStatus->headLock=0;
		xenoStatus->leftArmLock=0;
		xenoStatus->rightArmLock=0;
		xenoStatus->targetSightTest=0;
		xenoStatus->IAmFar=1;
		xenoStatus->ShotThisFrame=0;

		xenoStatus->obstruction.environment=0;
		xenoStatus->obstruction.destructableObject=0;
		xenoStatus->obstruction.otherCharacter=0;
		xenoStatus->obstruction.anySingleObstruction=0;

		/* Init beams. */
		xenoStatus->LeftMainBeam.BeamIsOn = 0;
		xenoStatus->RightMainBeam.BeamIsOn = 0;
		xenoStatus->TargetingLaser[0].SourcePosition=null_vec;
		xenoStatus->TargetingLaser[0].TargetPosition=null_vec;
		xenoStatus->TargetingLaser[0].BeamHasHitPlayer=0;
		xenoStatus->TargetingLaser[0].BeamIsOn=0;

		xenoStatus->TargetingLaser[1].SourcePosition=null_vec;
		xenoStatus->TargetingLaser[1].TargetPosition=null_vec;
		xenoStatus->TargetingLaser[1].BeamHasHitPlayer=0;
		xenoStatus->TargetingLaser[1].BeamIsOn=0;

		xenoStatus->TargetingLaser[2].SourcePosition=null_vec;
		xenoStatus->TargetingLaser[2].TargetPosition=null_vec;
		xenoStatus->TargetingLaser[2].BeamHasHitPlayer=0;
		xenoStatus->TargetingLaser[2].BeamIsOn=0;

		xenoStatus->FiringLeft=0;
		xenoStatus->FiringRight=0;

		xenoStatus->UseHeadLaser=0;
		xenoStatus->UseLALaser=0;
		xenoStatus->UseRALaser=0;

		xenoStatus->head_moving=0;
		xenoStatus->la_moving=0;
		xenoStatus->ra_moving=0;
		xenoStatus->torso_moving=0;

		xenoStatus->HeadLaserOnTarget=0;
		xenoStatus->LALaserOnTarget=0;
		xenoStatus->RALaserOnTarget=0;

		xenoStatus->soundHandle1=SOUND_NOACTIVEINDEX;
		xenoStatus->soundHandle2=SOUND_NOACTIVEINDEX;

		xenoStatus->incidentFlag=0;
		xenoStatus->incidentTimer=0;

		xenoStatus->head_whirr=SOUND_NOACTIVEINDEX;
		xenoStatus->left_arm_whirr=SOUND_NOACTIVEINDEX;
		xenoStatus->right_arm_whirr=SOUND_NOACTIVEINDEX;
		xenoStatus->torso_whirr=SOUND_NOACTIVEINDEX;

		xenoStatus->HModelController.section_data=NULL;
		xenoStatus->HModelController.Deltas=NULL;

		for(i=0;i<SB_NAME_LENGTH;i++) xenoStatus->death_target_ID[i] =0;
		xenoStatus->death_target_sbptr=0;
		xenoStatus->death_target_request=0;

		root_section=GetNamedHierarchyFromLibrary("hnpc_xenoborg","xenobasic");

		if (!root_section) {
			RemoveBehaviourStrategy(sbPtr);
			NewOnScreenMessage("FAILED TO CREATE BOT: NO HMODEL");
			return;
		}
		Create_HModel(&xenoStatus->HModelController,root_section);
		InitHModelSequence(&xenoStatus->HModelController,HMSQT_Xenoborg,XBSS_Powered_Down_Standard,ONE_FIXED);

		{
			DELTA_CONTROLLER *delta;

			delta=Add_Delta_Sequence(&xenoStatus->HModelController,"HeadTilt",(int)HMSQT_Xenoborg,(int)XBSS_Head_Vertical_Delta,0);
			GLOBALASSERT(delta);
			delta->timer=32767;
			delta->Active=0;

			delta=Add_Delta_Sequence(&xenoStatus->HModelController,"HeadPan",(int)HMSQT_Xenoborg,(int)XBSS_Head_Horizontal_Delta,0);
			GLOBALASSERT(delta);
			delta->timer=32767;
			delta->Active=0;

			delta=Add_Delta_Sequence(&xenoStatus->HModelController,"LeftArmTilt",(int)HMSQT_Xenoborg,(int)XBSS_LeftArm_Vertical_Delta,0);
			GLOBALASSERT(delta);
			delta->timer=32767;
			delta->Active=0;

			delta=Add_Delta_Sequence(&xenoStatus->HModelController,"LeftArmPan",(int)HMSQT_Xenoborg,(int)XBSS_LeftArm_Horizontal_Delta,0);
			GLOBALASSERT(delta);
			delta->timer=32767;
			delta->Active=0;

			delta=Add_Delta_Sequence(&xenoStatus->HModelController,"RightArmTilt",(int)HMSQT_Xenoborg,(int)XBSS_RightArm_Vertical_Delta,0);
			GLOBALASSERT(delta);
			delta->timer=32767;
			delta->Active=0;

			delta=Add_Delta_Sequence(&xenoStatus->HModelController,"RightArmPan",(int)HMSQT_Xenoborg,(int)XBSS_RightArm_Horizontal_Delta,0);
			GLOBALASSERT(delta);
			delta->timer=32767;
			delta->Active=0;

			delta=Add_Delta_Sequence(&xenoStatus->HModelController,"TorsoTwist",(int)HMSQT_Xenoborg,(int)XBSS_Torso_Delta,0);
			GLOBALASSERT(delta);
			delta->timer=32767;
			delta->Active=0;

		}

		// Keep the moving parts where the rest of the code looks for them. XenoborgBehaviour does this at the start of each
		// turn, but something can wake a xenoborg before its first one, such as a level's switch, and waking it moves them.
		VerifyDeltaControllers(sbPtr);

		/* Containment test NOW! */
		if(!(sbPtr->containingModule))
		{
			/* no containing module can be found... abort*/
			RemoveBehaviourStrategy(sbPtr);
			NewOnScreenMessage("FAILED TO CREATE BOT: MODULE CONTAINMENT FAILURE");
			return;
		}
		LOCALASSERT(sbPtr->containingModule);
		Xeno_SwitchLED(sbPtr,0);

		MakeXenoborgNear(sbPtr);

		NewOnScreenMessage("XENOBORG CREATED");
	}
	else
	{
		/* no data block can be allocated */
		RemoveBehaviourStrategy(sbPtr);
		NewOnScreenMessage("FAILED TO CREATE BOT: MALLOC FAILURE");
		return;
	}
}

// VerifyDeltaControllers: Looks up the xenoborg's seven delta animations (HeadPan, HeadTilt, LeftArmPan, LeftArmTilt, RightArmPan, RightArmTilt, TorsoTwist) and keeps pointers to them in its data.
static void VerifyDeltaControllers(STRATEGYBLOCK *sbPtr) {

	XENO_STATUS_BLOCK *xenoStatusPointer;

	LOCALASSERT(sbPtr);
	xenoStatusPointer = (XENO_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(xenoStatusPointer);

	/* Nothing has deltas like a xenoborg does. */

	xenoStatusPointer->head_pan=Get_Delta_Sequence(&xenoStatusPointer->HModelController,"HeadPan");
	GLOBALASSERT(xenoStatusPointer->head_pan);

	xenoStatusPointer->head_tilt=Get_Delta_Sequence(&xenoStatusPointer->HModelController,"HeadTilt");
	GLOBALASSERT(xenoStatusPointer->head_tilt);

	xenoStatusPointer->left_arm_pan=Get_Delta_Sequence(&xenoStatusPointer->HModelController,"LeftArmPan");
	GLOBALASSERT(xenoStatusPointer->left_arm_pan);

	xenoStatusPointer->left_arm_tilt=Get_Delta_Sequence(&xenoStatusPointer->HModelController,"LeftArmTilt");
	GLOBALASSERT(xenoStatusPointer->left_arm_tilt);

	xenoStatusPointer->right_arm_pan=Get_Delta_Sequence(&xenoStatusPointer->HModelController,"RightArmPan");
	GLOBALASSERT(xenoStatusPointer->right_arm_pan);

	xenoStatusPointer->right_arm_tilt=Get_Delta_Sequence(&xenoStatusPointer->HModelController,"RightArmTilt");
	GLOBALASSERT(xenoStatusPointer->right_arm_tilt);

	xenoStatusPointer->torso_twist=Get_Delta_Sequence(&xenoStatusPointer->HModelController,"TorsoTwist");
	GLOBALASSERT(xenoStatusPointer->torso_twist);

}

/* Patrick 4/7/97 ----------------------------------------------------
  Xenoborg initialiser, visibility management, behaviour shell, and
  damage functions

 ChrisF 6/7/98.  I don't think so...
  --------------------------------------------------------------------*/
void InitXenoborgBehaviour(void* bhdata, STRATEGYBLOCK *sbPtr)
{
	TOOLS_DATA_XENO *toolsData;
	int i;

	LOCALASSERT(bhdata);
	toolsData = (TOOLS_DATA_XENO *)bhdata;
	LOCALASSERT(sbPtr);

	/* A network game has no xenoborgs, unless it plays the same as single player */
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
		DYNAMICSBLOCK *dynPtr = sbPtr->DynPtr;
		GLOBALASSERT(dynPtr);
      	dynPtr->PrevPosition = dynPtr->Position = toolsData->position;
		dynPtr->OrientEuler = toolsData->starteuler;
		CreateEulerMatrix(&dynPtr->OrientEuler, &dynPtr->OrientMat);
		TransposeMatrixCH(&dynPtr->OrientMat);

		dynPtr->Mass=1000; /* As opposed to 160. */
	}
	else
	{
		/* dynamics block allocation failed... */
		RemoveBehaviourStrategy(sbPtr);
		return;
	}

	sbPtr->maintainVisibility = 1;
	sbPtr->containingModule = ModuleFromPosition(&(sbPtr->DynPtr->Position), (MODULE*)0);
	if (!sbPtr->containingModule)
	{
		/* it isn't inside any module, and the lines below need one, so it can't be placed */
		RemoveBehaviourStrategy(sbPtr);
		return;
	}

	/* create, initialise and attach a xeno data block */
	sbPtr->SBdataptr = (void *)AllocateMem(sizeof(XENO_STATUS_BLOCK));
	if(sbPtr->SBdataptr)
	{
		SECTION *root_section;
		XENO_STATUS_BLOCK *xenoStatus = (XENO_STATUS_BLOCK *)sbPtr->SBdataptr;

		// The memory comes as it was last left, so every field starts at nothing before the ones below are set. Anything
		// missed is then an empty pointer, which fails plainly, not an old one that writes over something else.
		memset(xenoStatus, 0, sizeof(*xenoStatus));

		NPC_InitMovementData(&(xenoStatus->moveData));
		NPC_InitWanderData(&(xenoStatus->wanderData));
		InitWaypointManager(&xenoStatus->waypointManager);

		/* Initialise xenoborg's stats */
		{
			NPC_DATA *NpcData;

			NpcData=GetThisNpcData(I_NPC_Xenoborg);
			LOCALASSERT(NpcData);
			sbPtr->SBDamageBlock.Health=NpcData->StartingStats.Health<<ONE_FIXED_SHIFT;
			sbPtr->SBDamageBlock.Armour=NpcData->StartingStats.Armour<<ONE_FIXED_SHIFT;
			sbPtr->SBDamageBlock.SB_H_flags=NpcData->StartingStats.SB_H_flags;
		}

		xenoStatus->behaviourState=XS_Inactive;
		xenoStatus->lastState=XS_Inactive;
		xenoStatus->Target=NULL;
		COPY_NAME(xenoStatus->Target_SBname,Null_Name);
		xenoStatus->targetTrackPos.vx=0;
		xenoStatus->targetTrackPos.vy=0;
		xenoStatus->targetTrackPos.vz=0;

		xenoStatus->Wounds=0;
		xenoStatus->GibbFactor=0;
		xenoStatus->stateTimer=XENO_POWERDOWN_TIME;
		xenoStatus->my_module=sbPtr->containingModule->m_aimodule;
		xenoStatus->my_spot_therin=sbPtr->DynPtr->Position;
		{
			/* Pull out my_orientdir_therin. */
			xenoStatus->my_orientdir_therin.vx=0;
			xenoStatus->my_orientdir_therin.vy=0;
			xenoStatus->my_orientdir_therin.vz=1000;

			RotateVector(&xenoStatus->my_orientdir_therin,&sbPtr->DynPtr->OrientMat);
		}
		xenoStatus->module_range=toolsData->ModuleRange;
		xenoStatus->UpTime=toolsData->UpTime*ONE_FIXED;
		xenoStatus->Head_Pan=0;
		xenoStatus->Head_Tilt=0;
		xenoStatus->Left_Arm_Pan=0;
		xenoStatus->Left_Arm_Tilt=0;
		xenoStatus->Right_Arm_Pan=0;
		xenoStatus->Right_Arm_Tilt=0;
		xenoStatus->Torso_Twist=0;

		xenoStatus->headpandir=0;
		xenoStatus->headtiltdir=0;
		xenoStatus->leftarmpandir=0;
		xenoStatus->leftarmtiltdir=0;
		xenoStatus->rightarmpandir=0;
		xenoStatus->rightarmtiltdir=0;
		xenoStatus->torsotwistdir=0;

		xenoStatus->Old_Head_Pan=0;
		xenoStatus->Old_Head_Tilt=0;
		xenoStatus->Old_Left_Arm_Pan=0;
		xenoStatus->Old_Left_Arm_Tilt=0;
		xenoStatus->Old_Right_Arm_Pan=0;
		xenoStatus->Old_Right_Arm_Tilt=0;
		xenoStatus->Old_Torso_Twist=0;

		xenoStatus->headLock=0;
		xenoStatus->leftArmLock=0;
		xenoStatus->rightArmLock=0;
		xenoStatus->targetSightTest=0;
		xenoStatus->IAmFar=1;
		xenoStatus->ShotThisFrame=0;

		xenoStatus->obstruction.environment=0;
		xenoStatus->obstruction.destructableObject=0;
		xenoStatus->obstruction.otherCharacter=0;
		xenoStatus->obstruction.anySingleObstruction=0;

		/* Init beams. */
		xenoStatus->LeftMainBeam.BeamIsOn = 0;
		xenoStatus->RightMainBeam.BeamIsOn = 0;
		xenoStatus->TargetingLaser[0].SourcePosition=null_vec;
		xenoStatus->TargetingLaser[0].TargetPosition=null_vec;
		xenoStatus->TargetingLaser[0].BeamHasHitPlayer=0;
		xenoStatus->TargetingLaser[0].BeamIsOn=0;

		xenoStatus->TargetingLaser[1].SourcePosition=null_vec;
		xenoStatus->TargetingLaser[1].TargetPosition=null_vec;
		xenoStatus->TargetingLaser[1].BeamHasHitPlayer=0;
		xenoStatus->TargetingLaser[1].BeamIsOn=0;

		xenoStatus->TargetingLaser[2].SourcePosition=null_vec;
		xenoStatus->TargetingLaser[2].TargetPosition=null_vec;
		xenoStatus->TargetingLaser[2].BeamHasHitPlayer=0;
		xenoStatus->TargetingLaser[2].BeamIsOn=0;

		xenoStatus->FiringLeft=0;
		xenoStatus->FiringRight=0;

		xenoStatus->UseHeadLaser=0;
		xenoStatus->UseLALaser=0;
		xenoStatus->UseRALaser=0;

		xenoStatus->head_moving=0;
		xenoStatus->la_moving=0;
		xenoStatus->ra_moving=0;
		xenoStatus->torso_moving=0;

		xenoStatus->HeadLaserOnTarget=0;
		xenoStatus->LALaserOnTarget=0;
		xenoStatus->RALaserOnTarget=0;


		xenoStatus->soundHandle1=SOUND_NOACTIVEINDEX;
		xenoStatus->soundHandle2=SOUND_NOACTIVEINDEX;

		xenoStatus->incidentFlag=0;
		xenoStatus->incidentTimer=0;

		xenoStatus->head_whirr=SOUND_NOACTIVEINDEX;
		xenoStatus->left_arm_whirr=SOUND_NOACTIVEINDEX;
		xenoStatus->right_arm_whirr=SOUND_NOACTIVEINDEX;
		xenoStatus->torso_whirr=SOUND_NOACTIVEINDEX;

		xenoStatus->HModelController.section_data=NULL;
		xenoStatus->HModelController.Deltas=NULL;

		for(i=0;i<SB_NAME_LENGTH;i++) xenoStatus->death_target_ID[i] = toolsData->death_target_ID[i];
		xenoStatus->death_target_sbptr=0;
		xenoStatus->death_target_request=toolsData->death_target_request;

		root_section=GetNamedHierarchyFromLibrary("hnpc_xenoborg","xenobasic");

		// Its model's parts and its sounds were set to none above, so taking it out here frees and stops nothing
		if (!NpcModelIsLoaded(root_section, "a xenoborg the level places", "hnpc_xenoborg", "xenobasic"))
		{
			RemoveBehaviourStrategy(sbPtr);
			return;
		}

		Create_HModel(&xenoStatus->HModelController,root_section);
		InitHModelSequence(&xenoStatus->HModelController,HMSQT_Xenoborg,XBSS_Powered_Down_Standard,ONE_FIXED);

		{
			DELTA_CONTROLLER *delta;

			delta=Add_Delta_Sequence(&xenoStatus->HModelController,"HeadTilt",(int)HMSQT_Xenoborg,(int)XBSS_Head_Vertical_Delta,0);
			GLOBALASSERT(delta);
			delta->timer=32767;
			delta->Active=0;

			delta=Add_Delta_Sequence(&xenoStatus->HModelController,"HeadPan",(int)HMSQT_Xenoborg,(int)XBSS_Head_Horizontal_Delta,0);
			GLOBALASSERT(delta);
			delta->timer=32767;
			delta->Active=0;

			delta=Add_Delta_Sequence(&xenoStatus->HModelController,"LeftArmTilt",(int)HMSQT_Xenoborg,(int)XBSS_LeftArm_Vertical_Delta,0);
			GLOBALASSERT(delta);
			delta->timer=32767;
			delta->Active=0;

			delta=Add_Delta_Sequence(&xenoStatus->HModelController,"LeftArmPan",(int)HMSQT_Xenoborg,(int)XBSS_LeftArm_Horizontal_Delta,0);
			GLOBALASSERT(delta);
			delta->timer=32767;
			delta->Active=0;

			delta=Add_Delta_Sequence(&xenoStatus->HModelController,"RightArmTilt",(int)HMSQT_Xenoborg,(int)XBSS_RightArm_Vertical_Delta,0);
			GLOBALASSERT(delta);
			delta->timer=32767;
			delta->Active=0;

			delta=Add_Delta_Sequence(&xenoStatus->HModelController,"RightArmPan",(int)HMSQT_Xenoborg,(int)XBSS_RightArm_Horizontal_Delta,0);
			GLOBALASSERT(delta);
			delta->timer=32767;
			delta->Active=0;

			delta=Add_Delta_Sequence(&xenoStatus->HModelController,"TorsoTwist",(int)HMSQT_Xenoborg,(int)XBSS_Torso_Delta,0);
			GLOBALASSERT(delta);
			delta->timer=32767;
			delta->Active=0;

		}

		// Keep the moving parts where the rest of the code looks for them. XenoborgBehaviour does this at the start of each
		// turn, but something can wake a xenoborg before its first one, such as a level's switch, and waking it moves them.
		VerifyDeltaControllers(sbPtr);

		/* Containment test NOW! */
		GLOBALASSERT(sbPtr->containingModule);
		Xeno_SwitchLED(sbPtr,0);

	}
	else
	{
		/* no data block can be allocated */
		RemoveBehaviourStrategy(sbPtr);
		return;
	}

}

// XenoborgBehaviour: Runs a xenoborg each frame: with no module it destroys itself; it finds its seven delta animations again, notes whether it is out of sight (far), drops a target that is gone or can no longer be shot at, looks for a new one when it has none, and runs the function for its state, one for near and one for far where they differ (active waiting, turning, following, returning, avoiding), or inactive, powering up or down, dying or shooting the roof. A dying one whose time is out is destroyed; a damaged one at 25% health or less powers down to recover. Then it moves its parts to match, plays its sounds and lasers when it is drawn, and fires its guns.
void XenoborgBehaviour(STRATEGYBLOCK *sbPtr)
{
	XENO_STATUS_BLOCK *xenoStatusPointer;
	NPC_DATA *NpcData;
	int xenoborgIsNear;

	LOCALASSERT(sbPtr);
	xenoStatusPointer = (XENO_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(xenoStatusPointer);

	NpcData=GetThisNpcData(I_NPC_Xenoborg);

	/* test if we've got a containing module: if we haven't, do nothing.
	This is important as the object could have been marked for deletion by the visibility
	management system...*/
	if(!sbPtr->containingModule)
	{
		DestroyAnyStrategyBlock(sbPtr); /* just to make sure */
		return;
	}

	if(sbPtr->SBdptr) {
		xenoborgIsNear=1;
		LOCALASSERT(ModuleCurrVisArray[(sbPtr->containingModule->m_index)]);
	} else {
		xenoborgIsNear=0;
	}

	VerifyDeltaControllers(sbPtr);

	#if 0
	/* zero velocity */
	LOCALASSERT(sbPtr->DynPtr);
	sbPtr->DynPtr->LinVelocity.vx = 0;
	sbPtr->DynPtr->LinVelocity.vy = 0;
	sbPtr->DynPtr->LinVelocity.vz = 0;
	#endif

	InitWaypointSystem(0);

	if (sbPtr->SBdptr) {
		xenoStatusPointer->IAmFar=0;
	} else {
		xenoStatusPointer->IAmFar=1;
	}

	/* Store angles. */
	xenoStatusPointer->Old_Head_Pan			=xenoStatusPointer->Head_Pan;
	xenoStatusPointer->Old_Head_Tilt		=xenoStatusPointer->Head_Tilt;
	xenoStatusPointer->Old_Left_Arm_Pan		=xenoStatusPointer->Left_Arm_Pan;
	xenoStatusPointer->Old_Left_Arm_Tilt	=xenoStatusPointer->Left_Arm_Tilt;
	xenoStatusPointer->Old_Right_Arm_Pan	=xenoStatusPointer->Right_Arm_Pan;
	xenoStatusPointer->Old_Right_Arm_Tilt	=xenoStatusPointer->Right_Arm_Tilt;
	xenoStatusPointer->Old_Torso_Twist		=xenoStatusPointer->Torso_Twist;

	xenoStatusPointer->head_moving=0;
	xenoStatusPointer->la_moving=0;
	xenoStatusPointer->ra_moving=0;
	xenoStatusPointer->torso_moving=0;

	/* Target handling. */
	if (Validate_Target(xenoStatusPointer->Target,xenoStatusPointer->Target_SBname)==0) {
		xenoStatusPointer->Target=NULL;
	}

	xenoStatusPointer->FiringLeft=0;
	xenoStatusPointer->FiringRight=0;

	xenoStatusPointer->UseHeadLaser=0;
	xenoStatusPointer->UseLALaser=0;
	xenoStatusPointer->UseRALaser=0;

	xenoStatusPointer->LeftMainBeam.BeamIsOn = 0;
	xenoStatusPointer->RightMainBeam.BeamIsOn = 0;
	xenoStatusPointer->TargetingLaser[0].BeamIsOn=0;
	xenoStatusPointer->TargetingLaser[1].BeamIsOn=0;
	xenoStatusPointer->TargetingLaser[2].BeamIsOn=0;

	if (xenoStatusPointer->Target==NULL) {
		if ((xenoborgIsNear)||(xenoStatusPointer->incidentFlag)) {
			/* Get new target. */
			xenoStatusPointer->Target=Xenoborg_GetNewTarget(&sbPtr->DynPtr->Position,sbPtr);
			xenoStatusPointer->targetSightTest=0;
			if (xenoStatusPointer->Target) {
				COPY_NAME(xenoStatusPointer->Target_SBname,xenoStatusPointer->Target->SBname);
				xenoStatusPointer->targetSightTest=1;
			}
			Xeno_UpdateTargetTrackPos(sbPtr);
			xenoStatusPointer->headLock=0;
			xenoStatusPointer->leftArmLock=0;
			xenoStatusPointer->rightArmLock=0;
		}
	} else if (NPCCanSeeTarget(sbPtr,xenoStatusPointer->Target,XENO_NEAR_VIEW_WIDTH)) {
		Xeno_UpdateTargetTrackPos(sbPtr);
		xenoStatusPointer->targetSightTest=1;
	} else {
		/* We have a target that we can't see. */
		xenoStatusPointer->headLock=0;
		xenoStatusPointer->leftArmLock=0;
		xenoStatusPointer->rightArmLock=0;
		xenoStatusPointer->targetSightTest=0;
	}

	if (xenoStatusPointer->GibbFactor) {
		/* If you're gibbed, you're dead. */
		sbPtr->SBDamageBlock.Health = 0;
	}

	/* Unset incident flag. */
	xenoStatusPointer->incidentFlag=0;

	xenoStatusPointer->incidentTimer-=NormalFrameTime;

	if (xenoStatusPointer->incidentTimer<0) {
		xenoStatusPointer->incidentFlag=1;
		xenoStatusPointer->incidentTimer=32767+(FastRandom()&65535);
	}

	if (sbPtr->SBDamageBlock.IsOnFire) {

		/* Why not? */
		CauseDamageToObject(sbPtr,&firedamage,NormalFrameTime,NULL);

		if (sbPtr->I_SBtype==I_BehaviourNetCorpse) {
			/* Gettin' out of here... */
			return;
		}

		if (xenoStatusPointer->incidentFlag) {
			if ((FastRandom()&65535)<32767) {
				sbPtr->SBDamageBlock.IsOnFire=0;
			}
		}

	}

	/* Now, switch by state. */

	switch (xenoStatusPointer->behaviourState) {
		case XS_ActiveWait:
			if (xenoStatusPointer->IAmFar) {
				Execute_Xeno_ActiveWait_Far(sbPtr);
			} else {
				Execute_Xeno_ActiveWait(sbPtr);
			}
			break;
		case XS_TurnToFace:
			if (xenoStatusPointer->IAmFar) {
				Execute_Xeno_TurnToFace_Far(sbPtr);
			} else {
				Execute_Xeno_TurnToFace(sbPtr);
			}
			break;
		case XS_Following:
			if (xenoStatusPointer->IAmFar) {
				Execute_Xeno_Follow_Far(sbPtr);
			} else {
				Execute_Xeno_Follow(sbPtr);
			}
			break;
		case XS_Returning:
			if (xenoStatusPointer->IAmFar) {
				Execute_Xeno_Return_Far(sbPtr);
			} else {
				Execute_Xeno_Return(sbPtr);
			}
			break;
		case XS_Avoidance:
			if (xenoStatusPointer->IAmFar) {
				Execute_Xeno_Avoidance_Far(sbPtr);
			} else {
				Execute_Xeno_Avoidance(sbPtr);
			}
			break;
  		case XS_Inactive:
			Execute_Xeno_Inactive(sbPtr);
			break;
		case XS_Activating:
			Execute_Xeno_PowerUp(sbPtr);
			break;
  		case XS_Deactivating:
			Execute_Xeno_PowerDown(sbPtr);
			break;
		case XS_Regenerating:
			break;
		case XS_Dying:
			Execute_Xeno_Dying(sbPtr);
			break;
		case XS_ShootingTheRoof:
			Execute_Xeno_ShootTheRoof(sbPtr);
			break;
		default:
			/* No action? */
			break;
	}

	/* if we have actually died, we need to remove the strategyblock... so
	do this here */
	if((xenoStatusPointer->behaviourState == XS_Dying)&&(xenoStatusPointer->stateTimer <= 0)) {

		DestroyAnyStrategyBlock(sbPtr);
	}

	if ((xenoStatusPointer->behaviourState!=XS_Dying)
		&&(xenoStatusPointer->behaviourState!=XS_Inactive)
		&&(xenoStatusPointer->behaviourState!=XS_Activating)
		&&(xenoStatusPointer->behaviourState!=XS_Deactivating)) {
		/* Time to regenerate? */
		if ((sbPtr->SBDamageBlock.Health<(NpcData->StartingStats.Health<<(ONE_FIXED_SHIFT-2)))
			&&(sbPtr->SBDamageBlock.Health>0)) {
			/* 25% health or less. */
			Xeno_Enter_PowerDown_State(sbPtr);
		}
	}

	ComputeDeltaValues(sbPtr);

	ProveHModel_Far(&xenoStatusPointer->HModelController,sbPtr);

	#if (FAR_XENO_FIRING==0)
	if (xenoStatusPointer->IAmFar) {
		xenoStatusPointer->FiringLeft=0;
		xenoStatusPointer->FiringRight=0;
	}
	#endif

	/* Now lets deal with the sounds. */
	Xeno_MaintainSounds(sbPtr);

	if (xenoStatusPointer->IAmFar) {
		/* No lasers if far. */
		xenoStatusPointer->UseHeadLaser=0;
		xenoStatusPointer->UseLALaser=0;
		xenoStatusPointer->UseRALaser=0;
	}

	/* Now consider the lasers. */
	Xeno_MaintainLasers(sbPtr);
	Xeno_Stomp(sbPtr);

	/* Now, are we firing? */
	Xenoborg_MaintainLeftGun(sbPtr);
	Xenoborg_MaintainRightGun(sbPtr);

	/* Unset shot flag. */
	xenoStatusPointer->ShotThisFrame=0;
}

// MakeXenoborgNear: Makes the xenoborg drawn: a display block for it, at its place and turn, with its model and a velocity of 0, and sized as a xenoborg (CollisionExtents). If no display block can be made it stays far.
void MakeXenoborgNear(STRATEGYBLOCK *sbPtr)
{
	extern MODULEMAPBLOCK AlienDefaultMap;

	MODULE tempModule;
	DISPLAYBLOCK *dPtr;
	DYNAMICSBLOCK *dynPtr;
	XENO_STATUS_BLOCK *xenoStatusPointer;

	LOCALASSERT(sbPtr);
	dynPtr = sbPtr->DynPtr;
	xenoStatusPointer = (XENO_STATUS_BLOCK *)(sbPtr->SBdataptr);
    LOCALASSERT(xenoStatusPointer);
    LOCALASSERT(dynPtr);
	LOCALASSERT(sbPtr->SBdptr == NULL);

	AlienDefaultMap.MapShape = sbPtr->shapeIndex;
	tempModule.m_mapptr = &AlienDefaultMap;
	tempModule.m_sbptr = (STRATEGYBLOCK*)NULL;
	tempModule.m_numlights = 0;
	tempModule.m_lightarray = (struct lightblock *)0;
	tempModule.m_extraitemdata = (struct extraitemdata *)0;
	tempModule.m_dptr = NULL;
	AllocateModuleObject(&tempModule);
	dPtr = tempModule.m_dptr;
	if(dPtr==NULL) return; /* if cannot create displayblock, leave far */

	sbPtr->SBdptr = dPtr;
	dPtr->ObStrategyBlock = sbPtr;
	dPtr->ObMyModule = NULL;

	/* need to initialise positional information in the new display block */
	dPtr->ObWorld = dynPtr->Position;
	dPtr->ObEuler = dynPtr->OrientEuler;
	dPtr->ObMat = dynPtr->OrientMat;
	/* zero linear velocity in dynamics block */
	sbPtr->DynPtr->LinVelocity.vx = 0;
	sbPtr->DynPtr->LinVelocity.vy = 0;
	sbPtr->DynPtr->LinVelocity.vz = 0;

   	/* state and sequence init */
	NPC_InitMovementData(&(xenoStatusPointer->moveData));
	InitWaypointManager(&xenoStatusPointer->waypointManager);

	dPtr->ShapeAnimControlBlock = NULL;
	dPtr->ObTxAnimCtrlBlks = NULL;

	dPtr->HModelControlBlock=&xenoStatusPointer->HModelController;

	ProveHModel(dPtr->HModelControlBlock,dPtr);

	xenoStatusPointer->IAmFar=0;

	/* make a sound */
	//Sound_Play(SID_ALIEN_HISS,"d",&sbPtr->DynPtr->Position);
}

// MakeXenoborgFar: Takes the xenoborg's display block away, with a velocity of 0, and marks it as far.
void MakeXenoborgFar(STRATEGYBLOCK *sbPtr)
{
	XENO_STATUS_BLOCK *xenoStatusPointer;
	int i;

	LOCALASSERT(sbPtr);
	xenoStatusPointer = (XENO_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(xenoStatusPointer);
	LOCALASSERT(sbPtr->SBdptr != NULL);

	/* get rid of the displayblock */
	i = DestroyActiveObject(sbPtr->SBdptr);
	LOCALASSERT(i==0);
	sbPtr->SBdptr = NULL;

	/* xenoborg data block init */
	if(xenoStatusPointer->behaviourState != XS_Dying) {
   		xenoStatusPointer->stateTimer=0;
	}

	/* zero linear velocity in dynamics block */
	sbPtr->DynPtr->LinVelocity.vx = 0;
	sbPtr->DynPtr->LinVelocity.vy = 0;
	sbPtr->DynPtr->LinVelocity.vz = 0;

	xenoStatusPointer->IAmFar=1;

}

// Xenoborg_ActivateAllDeltas: Marks all seven delta animations of the xenoborg's moving parts as active.
void Xenoborg_ActivateAllDeltas(STRATEGYBLOCK *sbPtr)
{
	XENO_STATUS_BLOCK *xenoStatusPointer;

	LOCALASSERT(sbPtr);
	xenoStatusPointer = (XENO_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(xenoStatusPointer);

	if (xenoStatusPointer->head_pan) {
		xenoStatusPointer->head_pan->Active=1;
	}

	if (xenoStatusPointer->head_tilt) {
		xenoStatusPointer->head_tilt->Active=1;
	}

	if (xenoStatusPointer->left_arm_pan) {
		xenoStatusPointer->left_arm_pan->Active=1;
	}

	if (xenoStatusPointer->left_arm_tilt) {
		xenoStatusPointer->left_arm_tilt->Active=1;
	}

	if (xenoStatusPointer->right_arm_pan) {
		xenoStatusPointer->right_arm_pan->Active=1;
	}

	if (xenoStatusPointer->right_arm_tilt) {
		xenoStatusPointer->right_arm_tilt->Active=1;
	}

	if (xenoStatusPointer->torso_twist) {
		xenoStatusPointer->torso_twist->Active=1;
	}

}

// Xenoborg_DeactivateAllDeltas: Marks all seven delta animations of the xenoborg's moving parts as not active.
void Xenoborg_DeactivateAllDeltas(STRATEGYBLOCK *sbPtr)
{
	XENO_STATUS_BLOCK *xenoStatusPointer;

	LOCALASSERT(sbPtr);
	xenoStatusPointer = (XENO_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(xenoStatusPointer);

	if (xenoStatusPointer->head_pan) {
		xenoStatusPointer->head_pan->Active=0;
	}
	xenoStatusPointer->Head_Pan=0;

	if (xenoStatusPointer->head_tilt) {
		xenoStatusPointer->head_tilt->Active=0;
	}
	xenoStatusPointer->Head_Tilt=0;

	if (xenoStatusPointer->left_arm_pan) {
		xenoStatusPointer->left_arm_pan->Active=0;
	}
	xenoStatusPointer->Left_Arm_Pan=0;

	if (xenoStatusPointer->left_arm_tilt) {
		xenoStatusPointer->left_arm_tilt->Active=0;
	}
	xenoStatusPointer->Left_Arm_Tilt=0;

	if (xenoStatusPointer->right_arm_pan) {
		xenoStatusPointer->right_arm_pan->Active=0;
	}
	xenoStatusPointer->Right_Arm_Pan=0;

	if (xenoStatusPointer->right_arm_tilt) {
		xenoStatusPointer->right_arm_tilt->Active=0;
	}
	xenoStatusPointer->Right_Arm_Tilt=0;

	if (xenoStatusPointer->torso_twist) {
		xenoStatusPointer->torso_twist->Active=0;
	}
	xenoStatusPointer->Torso_Twist=0;

}

// XenoborgIsDamaged: Deals with a hit on a xenoborg: when its health has run out and it is not dying yet, the kill is counted for the game's statistics and it is killed (KillXeno, which may free its data); an inactive xenoborg that is hit wakes up.
void XenoborgIsDamaged(STRATEGYBLOCK *sbPtr, DAMAGE_PROFILE *damage, int multiple, int wounds,VECTORCH *incoming)
{

	XENO_STATUS_BLOCK *xenoStatusPointer;
	LOCALASSERT(sbPtr);
	LOCALASSERT(sbPtr->DynPtr);
	xenoStatusPointer = (XENO_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(xenoStatusPointer);

	xenoStatusPointer->Wounds|=wounds;
	xenoStatusPointer->ShotThisFrame=1;

	if (sbPtr->SBDamageBlock.Health <= 0) {

		/* Oh yes, kill them, too. */
		if (xenoStatusPointer->behaviourState!=XS_Dying) {
			CurrentGameStats_CreatureKilled(sbPtr,NULL);
			KillXeno(sbPtr,wounds,damage,multiple,incoming);
			/* KillXeno can free this xenoborg's block, so nothing below may read it */
			return;
		}
	}

	if (xenoStatusPointer->behaviourState==XS_Inactive) {
		if (xenoStatusPointer->stateTimer>=XENO_POWERDOWN_TIME) {
			/* Ow, that hurt. */
			Xeno_Enter_PowerUp_State(sbPtr);
		}
	}

	xenoStatusPointer->Target=NULL;
}

/* patrick 29/7/97 -----------------------------------
Thess functions to be called only from behaviour
------------------------------------------------------*/
static void KillXeno(STRATEGYBLOCK *sbPtr,int wounds,DAMAGE_PROFILE *damage, int multiple,VECTORCH *incoming)
{
	XENO_STATUS_BLOCK *xenoStatusPointer;
	int deathtype,tkd;

	LOCALASSERT(sbPtr);
	xenoStatusPointer = (XENO_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(xenoStatusPointer);

	/* make an explosion sound */
    Sound_Play(SID_SENTRYGUNDEST,"d",&sbPtr->DynPtr->Position);

	xenoStatusPointer->stateTimer=XENO_DYINGTIME;
	xenoStatusPointer->HModelController.Looped=0;
	xenoStatusPointer->HModelController.LoopAfterTweening=0;
	/* switch state */
	xenoStatusPointer->behaviourState=XS_Dying;

	Xenoborg_DeactivateAllDeltas(sbPtr);
	Xeno_SwitchLED(sbPtr,0);

	if(xenoStatusPointer->death_target_sbptr)
	{
		RequestState(xenoStatusPointer->death_target_sbptr,xenoStatusPointer->death_target_request, 0);
		LevelEvents_Happened(NpcNameInTheLevel(sbPtr));
	}


	if (xenoStatusPointer->soundHandle1!=SOUND_NOACTIVEINDEX) {
		/* Well, it shouldn't be! */
		Sound_Stop(xenoStatusPointer->soundHandle1);
	}
	if (xenoStatusPointer->soundHandle2!=SOUND_NOACTIVEINDEX) {
		/* Well, it shouldn't be! */
		Sound_Stop(xenoStatusPointer->soundHandle2);
	}
	if (xenoStatusPointer->head_whirr!=SOUND_NOACTIVEINDEX) {
		/* Well, it shouldn't be! */
		Sound_Stop(xenoStatusPointer->head_whirr);
	}
	if (xenoStatusPointer->left_arm_whirr!=SOUND_NOACTIVEINDEX) {
		/* Well, it shouldn't be! */
		Sound_Stop(xenoStatusPointer->left_arm_whirr);
	}
	if (xenoStatusPointer->right_arm_whirr!=SOUND_NOACTIVEINDEX) {
		/* Well, it shouldn't be! */
		Sound_Stop(xenoStatusPointer->right_arm_whirr);
	}
	if (xenoStatusPointer->torso_whirr!=SOUND_NOACTIVEINDEX) {
		/* Well, it shouldn't be! */
		Sound_Stop(xenoStatusPointer->torso_whirr);
	}

	/* Set up gibb factor. */

	tkd=TotalKineticDamage(damage);
	deathtype=0;

	if (tkd>40) {
	 	/* Explosion case. */
	 	if (MUL_FIXED(tkd,(multiple&((ONE_FIXED<<1)-1)))>20) {
	 		/* Okay, you can gibb now. */
	 		xenoStatusPointer->GibbFactor=-(ONE_FIXED>>3);
			deathtype=2;
	 	}
	} else if ( (multiple>>16)>1 ) {
	 	int newmult;

	 	newmult=DIV_FIXED(multiple,NormalFrameTime);
	 	if (MUL_FIXED(tkd,newmult)>700) {
	 		/* Excessive bullets case 1. */
	 		xenoStatusPointer->GibbFactor=-(ONE_FIXED>>5);
			deathtype=2;
	 	} else if (MUL_FIXED(tkd,newmult)>250) {
	 		/* Excessive bullets case 2. */
	 		//xenoStatusPointer->GibbFactor=ONE_FIXED>>6;
			deathtype=1;
	 	}
	}

	if (tkd>200) {
		/* Basically SADARS only. */
		xenoStatusPointer->GibbFactor=-(ONE_FIXED>>2);

		deathtype=3;
	}

	/* No gibbing for flamethrower. */

	{
		SECTION_DATA *chest=GetThisSectionData(xenoStatusPointer->HModelController.section_data,"chest");

		if (chest==NULL) {
			/* I'm impressed. */
			deathtype+=2;
		} else if ((chest->flags&section_data_notreal)
			&&(chest->flags&section_data_terminate_here)) {
			/* That's gotta hurt. */
			deathtype++;
		}
	}


	{
		DEATH_DATA *this_death;
		HIT_FACING facing;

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

		this_death=GetXenoborgDeathSequence(&xenoStatusPointer->HModelController,NULL,
			xenoStatusPointer->Wounds,(xenoStatusPointer->Wounds&(
			section_flag_left_leg|section_flag_right_leg|section_flag_left_foot|section_flag_right_foot)),
			deathtype,&facing,0,0,0);

		GLOBALASSERT(this_death);

		Convert_Xenoborg_To_Corpse(sbPtr,this_death);
	}

}

// Execute_Xeno_Dying: Runs a dying xenoborg: it keeps still and counts its dying time down; if it is drawn it melts into the ground.
void Execute_Xeno_Dying(STRATEGYBLOCK *sbPtr)
{
	XENO_STATUS_BLOCK *xenoStatusPointer;

	LOCALASSERT(sbPtr);
	xenoStatusPointer = (XENO_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(xenoStatusPointer);

	{
		DISPLAYBLOCK *dispPtr = sbPtr->SBdptr;
		/* do we have a displayblock? */
		if (dispPtr)
		{
			dispPtr->SpecialFXFlags |= SFXFLAG_MELTINGINTOGROUND;
			dispPtr->ObFlags2 = xenoStatusPointer->stateTimer/2;
			if (dispPtr->ObFlags2<ONE_FIXED) {
				xenoStatusPointer->HModelController.DisableBleeding=1;
			}
		}
	}
	xenoStatusPointer->stateTimer -= NormalFrameTime;
}

// EnforceXenoborgShapeAnimSequence_Core: Starts the xenoborg's animation only if it is not already playing that sequence and animation.
void EnforceXenoborgShapeAnimSequence_Core(STRATEGYBLOCK *sbPtr,HMODEL_SEQUENCE_TYPES type, int subtype, int length, int tweeningtime) {

	XENO_STATUS_BLOCK *xenoStatus;

	xenoStatus=(XENO_STATUS_BLOCK *)(sbPtr->SBdataptr);

	if ((xenoStatus->HModelController.Sequence_Type==type)
		&&(xenoStatus->HModelController.Sub_Sequence==subtype)) {
		return;
	} else {
		SetXenoborgShapeAnimSequence_Core(sbPtr,type,subtype,length,tweeningtime);
	}
}

// SetXenoborgShapeAnimSequence_Core: Starts the xenoborg's animation: sequence set type, animation subtype, of length length, tweened over tweeningtime (none if it is 0 or less), and playing.
void SetXenoborgShapeAnimSequence_Core(STRATEGYBLOCK *sbPtr,HMODEL_SEQUENCE_TYPES type, int subtype, int length, int tweeningtime)
{

	XENO_STATUS_BLOCK *xenoStatus=(XENO_STATUS_BLOCK *)(sbPtr->SBdataptr);

	GLOBALASSERT(length!=0);

	if (tweeningtime<=0) {
		InitHModelSequence(&xenoStatus->HModelController,(int)type,subtype,length);
	} else {
		InitHModelTweening(&xenoStatus->HModelController, tweeningtime, (int)type,subtype,length, 1);
		//xenoStatus->HModelController.ElevationTweening=1;
	}

	xenoStatus->HModelController.Playing=1;
	/* Might be unset... */
}

// SetXenoborgShapeAnimSequence: Starts the xenoborg's animation, tweened from the last pose over a quarter of a second.
void SetXenoborgShapeAnimSequence(STRATEGYBLOCK *sbPtr,HMODEL_SEQUENCE_TYPES type, int subtype, int length) {

	SetXenoborgShapeAnimSequence_Core(sbPtr,type,subtype,length,(ONE_FIXED>>2));

}

// Xenoborg_GetRelativeAngles: Works out the angles anglex (sideways) and angley (up) at which the target's tracking point lies from pivotPoint, in the xenoborg's own directions.
void Xenoborg_GetRelativeAngles(STRATEGYBLOCK *sbPtr, int *anglex, int *angley, VECTORCH *pivotPoint) {

	XENO_STATUS_BLOCK *xenoStatusPointer;
	MATRIXCH WtoL;
	VECTORCH targetPos;

	LOCALASSERT(sbPtr);
	xenoStatusPointer = (XENO_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(xenoStatusPointer);

	/* First, extract relative angle. */

	WtoL=sbPtr->DynPtr->OrientMat;
	TransposeMatrixCH(&WtoL);
	targetPos=xenoStatusPointer->targetTrackPos;
	targetPos.vx-=pivotPoint->vx;
	targetPos.vy-=pivotPoint->vy;
	targetPos.vz-=pivotPoint->vz;
	RotateVector(&targetPos,&WtoL);

	/* Now... */
	{
		int offsetx,offsety,offsetz,offseta;

		offsetx=(targetPos.vx);
		offsety=(targetPos.vz);
		offseta=-(targetPos.vy);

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

		if (angley) {
			(*angley)=ArcTan(offseta,offsetz);

			if ((*angley)>=3072) (*angley)-=4096;
			if ((*angley)>=2048) (*angley)=(*angley)-3072;
			if ((*angley)> 1024) (*angley)=2048-(*angley);

		}
		if (anglex) {
			(*anglex)=ArcTan(offsetx,offsety);

			if ((*anglex)>=3072) (*anglex)-=4096;
			if ((*anglex)>=2048) (*anglex)=(*anglex)-4096;

		}
	}

}

// Execute_Xeno_Inactive: Runs an inactive xenoborg: out of sight it keeps its animation going; it heals a little each frame (and its parts grow back, HModel_Regen) over XENO_REGEN_TIME, and once it has rested XENO_POWERDOWN_TIME it wakes (powers up) when Xeno_Activation_Test finds something to shoot at.
void Execute_Xeno_Inactive(STRATEGYBLOCK *sbPtr)
{
	XENO_STATUS_BLOCK *xenoStatusPointer;
	NPC_DATA *NpcData;

	LOCALASSERT(sbPtr);
	xenoStatusPointer = (XENO_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(xenoStatusPointer);

	NpcData=GetThisNpcData(I_NPC_Xenoborg);

	if (ShowXenoStats) {
		PrintDebuggingText("In Inactive.\n");
	}

	if (!sbPtr->SBdptr) {
		/* We're far... do the timer! */
		ProveHModel_Far(&xenoStatusPointer->HModelController,sbPtr);
	}

	/* Regenerate a bit? */

	if (sbPtr->SBDamageBlock.Health>0) {
		int health_increment;

		health_increment=DIV_FIXED((NpcData->StartingStats.Health*NormalFrameTime),XENO_REGEN_TIME);
		sbPtr->SBDamageBlock.Health+=health_increment;

		if (sbPtr->SBDamageBlock.Health>(NpcData->StartingStats.Health<<ONE_FIXED_SHIFT)) {
			sbPtr->SBDamageBlock.Health=(NpcData->StartingStats.Health<<ONE_FIXED_SHIFT);
		}

		HModel_Regen(&xenoStatusPointer->HModelController,XENO_REGEN_TIME);
	}

	if (xenoStatusPointer->stateTimer<XENO_POWERDOWN_TIME) {
		xenoStatusPointer->stateTimer+=NormalFrameTime;
	} else {
		/* Tum te tum te tum. */

		if (Xeno_Activation_Test(sbPtr)) {
			/* Oh well, orange alert. */
			Xeno_Enter_PowerUp_State(sbPtr);
		}
	}
}

// Xeno_Enter_PowerUp_State: Starts the xenoborg powering up (only from the inactive state): it forgets its target, plays the power-up animation and sound, activates its moving parts and switches its light on; the state is activating.
void Xeno_Enter_PowerUp_State(STRATEGYBLOCK *sbPtr)
{
	XENO_STATUS_BLOCK *xenoStatusPointer;

	LOCALASSERT(sbPtr);
	xenoStatusPointer = (XENO_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(xenoStatusPointer);

	if (xenoStatusPointer->behaviourState!=XS_Inactive) {
		/* Ha! */
		return;
	}

	xenoStatusPointer->Target=NULL;
	xenoStatusPointer->stateTimer=0;
	xenoStatusPointer->behaviourState=XS_Activating;

	GLOBALASSERT(xenoStatusPointer->HModelController.Sequence_Type==HMSQT_Xenoborg);
	GLOBALASSERT(xenoStatusPointer->HModelController.Sub_Sequence==XBSS_Powered_Down_Standard);

	SetXenoborgShapeAnimSequence_Core(sbPtr,HMSQT_Xenoborg,XBSS_Power_Up,(ONE_FIXED*4),(ONE_FIXED>>2));

	xenoStatusPointer->HModelController.LoopAfterTweening=0;

	Xenoborg_ActivateAllDeltas(sbPtr);
	Xeno_SwitchLED(sbPtr,1);

	/* Now play with a sound. */

	if (xenoStatusPointer->soundHandle1!=SOUND_NOACTIVEINDEX) {
		/* Well, it shouldn't be! */
		Sound_Stop(xenoStatusPointer->soundHandle1);
	}
	if (xenoStatusPointer->soundHandle2!=SOUND_NOACTIVEINDEX) {
		/* Well, it shouldn't be! */
		Sound_Stop(xenoStatusPointer->soundHandle2);
	}
	Sound_Play(SID_POWERUP,"de",&sbPtr->DynPtr->Position,&xenoStatusPointer->soundHandle1);
}

// Xeno_Enter_PowerDown_State: Starts the xenoborg powering down (not when it is already inactive): it plays the power-down animation, stops its velocity and sounds, and switches its light off; the state is deactivating.
void Xeno_Enter_PowerDown_State(STRATEGYBLOCK *sbPtr)
{
	XENO_STATUS_BLOCK *xenoStatusPointer;

	LOCALASSERT(sbPtr);
	xenoStatusPointer = (XENO_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(xenoStatusPointer);

	if (xenoStatusPointer->behaviourState==XS_Inactive) {
		/* Ha! */
		return;
	}

	xenoStatusPointer->Target=NULL;
	xenoStatusPointer->stateTimer=0;
	xenoStatusPointer->behaviourState=XS_Deactivating;

	SetXenoborgShapeAnimSequence_Core(sbPtr,HMSQT_Xenoborg,XBSS_Power_Down,ONE_FIXED,(ONE_FIXED>>2));

	xenoStatusPointer->HModelController.LoopAfterTweening=0;

	/* zero velocity */
	LOCALASSERT(sbPtr->DynPtr);
	sbPtr->DynPtr->LinVelocity.vx = 0;
	sbPtr->DynPtr->LinVelocity.vy = 0;
	sbPtr->DynPtr->LinVelocity.vz = 0;

	Xenoborg_DeactivateAllDeltas(sbPtr);
	Xeno_SwitchLED(sbPtr,0);

	if (xenoStatusPointer->soundHandle1!=SOUND_NOACTIVEINDEX) {
		/* Well, it shouldn't be! */
		Sound_Stop(xenoStatusPointer->soundHandle1);
	}
	if (xenoStatusPointer->soundHandle2!=SOUND_NOACTIVEINDEX) {
		/* Stop BorgOn. */
		Sound_Stop(xenoStatusPointer->soundHandle2);
	}
	Sound_Play(SID_POWERDN,"de",&sbPtr->DynPtr->Position,&xenoStatusPointer->soundHandle1);

}

// Xeno_Enter_ActiveWait_State: Puts the xenoborg in the active waiting state: the powered-up standing animation, no velocity, its power sounds stopped.
void Xeno_Enter_ActiveWait_State(STRATEGYBLOCK *sbPtr)
{
	XENO_STATUS_BLOCK *xenoStatusPointer;

	LOCALASSERT(sbPtr);
	xenoStatusPointer = (XENO_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(xenoStatusPointer);

	xenoStatusPointer->stateTimer=0;
	xenoStatusPointer->behaviourState=XS_ActiveWait;

	SetXenoborgShapeAnimSequence_Core(sbPtr,HMSQT_Xenoborg,XBSS_Powered_Up_Standard,ONE_FIXED,(ONE_FIXED>>2));

	/* zero velocity */
	LOCALASSERT(sbPtr->DynPtr);
	sbPtr->DynPtr->LinVelocity.vx = 0;
	sbPtr->DynPtr->LinVelocity.vy = 0;
	sbPtr->DynPtr->LinVelocity.vz = 0;

	if (xenoStatusPointer->soundHandle1!=SOUND_NOACTIVEINDEX) {
		/* Well, it shouldn't be! */
		Sound_Stop(xenoStatusPointer->soundHandle1);
	}

}

// Xeno_Enter_TurnToFace_State: Puts the xenoborg in the turning state (the animation is chosen as it turns), with no velocity and its sounds stopped.
void Xeno_Enter_TurnToFace_State(STRATEGYBLOCK *sbPtr)
{
	XENO_STATUS_BLOCK *xenoStatusPointer;

	LOCALASSERT(sbPtr);
	xenoStatusPointer = (XENO_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(xenoStatusPointer);

	xenoStatusPointer->stateTimer=0;
	xenoStatusPointer->behaviourState=XS_TurnToFace;

	/* Sequence handled in the behaviour. */

	if (xenoStatusPointer->soundHandle1!=SOUND_NOACTIVEINDEX) {
		/* Well, it shouldn't be! */
		Sound_Stop(xenoStatusPointer->soundHandle1);
	}
	Sound_Play(SID_LOADMOVE,"del",&sbPtr->DynPtr->Position,&xenoStatusPointer->soundHandle1);

	/* zero velocity */
	LOCALASSERT(sbPtr->DynPtr);
	sbPtr->DynPtr->LinVelocity.vx = 0;
	sbPtr->DynPtr->LinVelocity.vy = 0;
	sbPtr->DynPtr->LinVelocity.vz = 0;

}

// Xeno_Enter_Following_State: Puts the xenoborg in the following state, in which it follows its target.
void Xeno_Enter_Following_State(STRATEGYBLOCK *sbPtr)
{
	XENO_STATUS_BLOCK *xenoStatusPointer;

	LOCALASSERT(sbPtr);
	xenoStatusPointer = (XENO_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(xenoStatusPointer);

	xenoStatusPointer->stateTimer=0;
	xenoStatusPointer->behaviourState=XS_Following;
	InitWaypointManager(&xenoStatusPointer->waypointManager);

	/* Sequence handled in the behaviour. */

	if (xenoStatusPointer->soundHandle1!=SOUND_NOACTIVEINDEX) {
		/* Well, it shouldn't be! */
		Sound_Stop(xenoStatusPointer->soundHandle1);
	}
	Sound_Play(SID_LOADMOVE,"del",&sbPtr->DynPtr->Position,&xenoStatusPointer->soundHandle1);

}

// Xeno_Enter_Returning_State: Puts the xenoborg in the returning state, in which it goes back to its own place; it forgets its target.
void Xeno_Enter_Returning_State(STRATEGYBLOCK *sbPtr)
{
	XENO_STATUS_BLOCK *xenoStatusPointer;

	LOCALASSERT(sbPtr);
	xenoStatusPointer = (XENO_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(xenoStatusPointer);

	xenoStatusPointer->stateTimer=0;
	xenoStatusPointer->behaviourState=XS_Returning;
	InitWaypointManager(&xenoStatusPointer->waypointManager);

	/* Sequence handled in the behaviour. */

	xenoStatusPointer->Target=NULL;
	/* Forget your target, too. */

	if (xenoStatusPointer->soundHandle1!=SOUND_NOACTIVEINDEX) {
		/* Well, it shouldn't be! */
		Sound_Stop(xenoStatusPointer->soundHandle1);
	}
	Sound_Play(SID_LOADMOVE,"del",&sbPtr->DynPtr->Position,&xenoStatusPointer->soundHandle1);

}

// Xeno_Enter_Dormant_State: Puts the xenoborg in the inactive state: the powered-down standing animation, no velocity, and its sounds stopped.
void Xeno_Enter_Dormant_State(STRATEGYBLOCK *sbPtr)
{
	XENO_STATUS_BLOCK *xenoStatusPointer;

	LOCALASSERT(sbPtr);
	xenoStatusPointer = (XENO_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(xenoStatusPointer);

	xenoStatusPointer->stateTimer=0;
	xenoStatusPointer->behaviourState=XS_Inactive;

	SetXenoborgShapeAnimSequence_Core(sbPtr,HMSQT_Xenoborg,XBSS_Powered_Down_Standard,ONE_FIXED,(ONE_FIXED>>2));

	if (xenoStatusPointer->soundHandle2!=SOUND_NOACTIVEINDEX) {
		/* Well, it shouldn't be! */
		Sound_Stop(xenoStatusPointer->soundHandle2);
	}
	/* soundHandle1 might be still powering down. */

	/* zero velocity */
	LOCALASSERT(sbPtr->DynPtr);
	sbPtr->DynPtr->LinVelocity.vx = 0;
	sbPtr->DynPtr->LinVelocity.vy = 0;
	sbPtr->DynPtr->LinVelocity.vz = 0;

}

// Xeno_Enter_Avoidance_State: Puts the xenoborg in the avoidance state to get round something in its way, for NPC_AVOIDTIME (the state it was in is remembered).
void Xeno_Enter_Avoidance_State(STRATEGYBLOCK *sbPtr) {

	XENO_STATUS_BLOCK *xenoStatusPointer;

	LOCALASSERT(sbPtr);
	xenoStatusPointer = (XENO_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(xenoStatusPointer);

	/* Make sure obstruction is set! */

	NPC_InitMovementData(&(xenoStatusPointer->moveData));
	NPCGetAvoidanceDirection(sbPtr, &(xenoStatusPointer->moveData.avoidanceDirn),&xenoStatusPointer->obstruction);
	xenoStatusPointer->lastState=xenoStatusPointer->behaviourState;
	xenoStatusPointer->behaviourState = XS_Avoidance;
	xenoStatusPointer->stateTimer = NPC_AVOIDTIME;
	InitWaypointManager(&xenoStatusPointer->waypointManager);

	if (xenoStatusPointer->soundHandle1!=SOUND_NOACTIVEINDEX) {
		/* Well, it shouldn't be! */
		Sound_Stop(xenoStatusPointer->soundHandle1);
	}
	Sound_Play(SID_LOADMOVE,"del",&sbPtr->DynPtr->Position,&xenoStatusPointer->soundHandle1);

}

// Xeno_Enter_ShootingTheRoof_State: Puts the xenoborg in the shooting-the-roof state, with no velocity and its sounds stopped.
void Xeno_Enter_ShootingTheRoof_State(STRATEGYBLOCK *sbPtr)
{
	XENO_STATUS_BLOCK *xenoStatusPointer;

	LOCALASSERT(sbPtr);
	xenoStatusPointer = (XENO_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(xenoStatusPointer);

	xenoStatusPointer->stateTimer=0;
	xenoStatusPointer->behaviourState=XS_ShootingTheRoof;

	/* Sequence handled in the behaviour. */

	if (xenoStatusPointer->soundHandle1!=SOUND_NOACTIVEINDEX) {
		/* Well, it shouldn't be! */
		Sound_Stop(xenoStatusPointer->soundHandle1);
	}
	Sound_Play(SID_LOADMOVE,"del",&sbPtr->DynPtr->Position,&xenoStatusPointer->soundHandle1);

	/* zero velocity */
	LOCALASSERT(sbPtr->DynPtr);
	sbPtr->DynPtr->LinVelocity.vx = 0;
	sbPtr->DynPtr->LinVelocity.vy = 0;
	sbPtr->DynPtr->LinVelocity.vz = 0;

}

// Xeno_CopeWithLossOfHome: Makes the place the xenoborg is in now its home (my_module and my_spot_therin), for when its old one is lost.
void Xeno_CopeWithLossOfHome(STRATEGYBLOCK *sbPtr) {

	XENO_STATUS_BLOCK *xenoStatusPointer;

	LOCALASSERT(sbPtr);
	xenoStatusPointer = (XENO_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(xenoStatusPointer);

	/* Ooh, yuck. */

	xenoStatusPointer->my_module=sbPtr->containingModule->m_aimodule;
	xenoStatusPointer->my_spot_therin=sbPtr->DynPtr->Position;

}

// Execute_Xeno_PowerUp: Runs a xenoborg that is powering up: it waits for the animation to finish (out of sight it counts the time itself), starts the sound of the power being on, then goes to the active waiting state.
void Execute_Xeno_PowerUp(STRATEGYBLOCK *sbPtr)
{
	XENO_STATUS_BLOCK *xenoStatusPointer;

	LOCALASSERT(sbPtr);
	xenoStatusPointer = (XENO_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(xenoStatusPointer);

	/* Wait to finish, I guess... */

	if (ShowXenoStats) {
		PrintDebuggingText("In PowerUp.\n");
	}

	if (!sbPtr->SBdptr) {
		/* We're far... do the timer! */
		ProveHModel_Far(&xenoStatusPointer->HModelController,sbPtr);
	}

	xenoStatusPointer->Target=NULL;
	xenoStatusPointer->stateTimer+=NormalFrameTime;

	if (xenoStatusPointer->soundHandle2==SOUND_NOACTIVEINDEX) {
		if (xenoStatusPointer->stateTimer>((ONE_FIXED*5)/2)) {
			/* Time to start the BorgOn sound. */
			Sound_Play(SID_BORGON,"del",&sbPtr->DynPtr->Position,&xenoStatusPointer->soundHandle2);
		}
	}
	if ((xenoStatusPointer->HModelController.Tweening==Controller_NoTweening)
		&&(xenoStatusPointer->HModelController.sequence_timer==(ONE_FIXED-1))) {

		Xeno_Enter_ActiveWait_State(sbPtr);
	}


}

// Execute_Xeno_PowerDown: Runs a xenoborg that is powering down: it waits for the animation to finish (out of sight it counts the time itself), then goes to the inactive state.
void Execute_Xeno_PowerDown(STRATEGYBLOCK *sbPtr)
{
	XENO_STATUS_BLOCK *xenoStatusPointer;

	LOCALASSERT(sbPtr);
	xenoStatusPointer = (XENO_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(xenoStatusPointer);

	if (ShowXenoStats) {
		PrintDebuggingText("In PowerDown.\n");
	}

	EnforceXenoborgShapeAnimSequence_Core(sbPtr,HMSQT_Xenoborg,XBSS_Power_Down,ONE_FIXED,(ONE_FIXED>>2));
	xenoStatusPointer->HModelController.LoopAfterTweening=0;
	xenoStatusPointer->HModelController.Looped=0;

	if (!sbPtr->SBdptr) {
		/* We're far... do the timer! */
		ProveHModel_Far(&xenoStatusPointer->HModelController,sbPtr);
	}

	/* Wait to finish, I guess... */

	xenoStatusPointer->Target=NULL;

	if ((xenoStatusPointer->HModelController.Tweening==Controller_NoTweening)
		&&(xenoStatusPointer->HModelController.sequence_timer==(ONE_FIXED-1))) {

		Xeno_Enter_Dormant_State(sbPtr);
	}


}

// Xeno_TurnAndTarget: Turns the xenoborg to face its target and aims its moving parts: it works out the angles from the neck to the target (given in ref_anglex and ref_angley), twists the torso towards it, turns the head, and, once the head is on, each arm that can reach (from its bicep and forearm) turns to the target; it switches the head laser on.
void Xeno_TurnAndTarget(STRATEGYBLOCK *sbPtr, int *ref_anglex,int *ref_angley) {

	XENO_STATUS_BLOCK *xenoStatusPointer;
	int anglex,angley;

	LOCALASSERT(sbPtr);
	xenoStatusPointer = (XENO_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(xenoStatusPointer);

	{
		SECTION_DATA *head_section;

		head_section=GetThisSectionData(xenoStatusPointer->HModelController.section_data,"neck");

		// a part of a model can be missing from a save file. The first part of a model can't, so aim from that
		if (!head_section)
		{
			head_section=xenoStatusPointer->HModelController.section_data;
		}

		Xenoborg_GetRelativeAngles(sbPtr,&anglex,&angley,&head_section->World_Offset);

	}

	*ref_anglex=anglex;
	*ref_angley=angley;

	/* Start turning / targeting procedure. */
	#if 0
	if ((xenoStatusPointer->headLock)
		||(anglex>((((xenoStatusPointer->Torso_Twist>>4)+XENO_HEADPAN_GIMBALL)*7)/8))
		||(anglex<((((xenoStatusPointer->Torso_Twist>>4)-XENO_HEADPAN_GIMBALL)*7)/8))) {

		Xeno_TorsoMovement_TrackToAngle(sbPtr,XENO_TORSO_TWIST_RATE,anglex);

	}
	#else
	/* Always torso twist. */
	Xeno_TorsoMovement_TrackToAngle(sbPtr,XENO_TORSO_TWIST_RATE,anglex);
	#endif
	xenoStatusPointer->headLock=Xeno_HeadMovement_TrackToAngles(sbPtr,XENO_HEAD_LOCK_RATE,anglex,angley);

	/* Now the arm. */

	if ((xenoStatusPointer->headLock)
		&&((anglex<XENO_LEFTARM_ACW_GIMBALL)||(anglex>-XENO_LEFTARM_CW_GIMBALL))) {

		SECTION_DATA *this_section;
		int arm_anglex,arm_angley;

		this_section=GetThisSectionData(xenoStatusPointer->HModelController.section_data,"left bicep");
		if (this_section) {
			Xenoborg_GetRelativeAngles(sbPtr,&arm_anglex,NULL,&this_section->World_Offset);
		} else {
			arm_anglex=0;
		}

		this_section=GetThisSectionData(xenoStatusPointer->HModelController.section_data,"left forearm");
		if (this_section) {
			Xenoborg_GetRelativeAngles(sbPtr,NULL,&arm_angley,&this_section->World_Offset);
		} else {
			arm_angley=0;
		}

		xenoStatusPointer->leftArmLock=Xeno_LeftArmMovement_TrackToAngles(sbPtr,XENO_ARM_LOCK_RATE,arm_anglex,arm_angley);
	}

	if ((xenoStatusPointer->headLock)
		&&((anglex<XENO_RIGHTARM_ACW_GIMBALL)||(anglex>-XENO_RIGHTARM_CW_GIMBALL))) {

		SECTION_DATA *this_section;
		int arm_anglex,arm_angley;

		this_section=GetThisSectionData(xenoStatusPointer->HModelController.section_data,"right bicep");
		if (this_section) {
			Xenoborg_GetRelativeAngles(sbPtr,&arm_anglex,NULL,&this_section->World_Offset);
		} else {
			arm_anglex=0;
		}

		this_section=GetThisSectionData(xenoStatusPointer->HModelController.section_data,"right forearm");
		if (this_section) {
			Xenoborg_GetRelativeAngles(sbPtr,NULL,&arm_angley,&this_section->World_Offset);
		} else {
			arm_angley=0;
		}
		xenoStatusPointer->rightArmLock=Xeno_RightArmMovement_TrackToAngles(sbPtr,XENO_ARM_LOCK_RATE,arm_anglex,arm_angley);
	}
	xenoStatusPointer->UseHeadLaser=1;
}

// Xeno_Limbs_ShootTheRoof: Raises both arms and sets both to fire, so that the xenoborg shoots into the air.
void Xeno_Limbs_ShootTheRoof(STRATEGYBLOCK *sbPtr) {

	XENO_STATUS_BLOCK *xenoStatusPointer;

	LOCALASSERT(sbPtr);
	xenoStatusPointer = (XENO_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(xenoStatusPointer);


	Xeno_TorsoMovement_Centre(sbPtr,XENO_TORSO_TWIST_RATE);
	Xeno_LeftArmMovement_WaveUp(sbPtr,XENO_ARM_LOCK_RATE);
	Xeno_LeftArmMovement_TrackLeftRight(sbPtr,XENO_ARM_LOCK_RATE);
	Xeno_RightArmMovement_WaveUp(sbPtr,XENO_ARM_LOCK_RATE);
	Xeno_RightArmMovement_TrackLeftRight(sbPtr,XENO_ARM_LOCK_RATE);
	#if 0
	Xeno_HeadMovement_ScanLeftRight(sbPtr,XENO_HEAD_SCAN_RATE);
	Xeno_HeadMovement_ScanUpDown(sbPtr,XENO_HEAD_SCAN_RATE+2);
	#else
	Xeno_HeadMovement_TrackToAngles(sbPtr,XENO_HEAD_SCAN_RATE,0,XENO_HEADTILT_GIMBALL);
	#endif
	xenoStatusPointer->UseHeadLaser=0;
	xenoStatusPointer->UseRALaser=1;
	xenoStatusPointer->UseLALaser=1;
	xenoStatusPointer->FiringLeft=1;
	xenoStatusPointer->FiringRight=1;

}

// Execute_Xeno_ActiveWait: Runs a drawn xenoborg that is waiting, powered up: with no target it waves its head about and goes back (Returning) when it is away from its place, or faces the way it should; after UpTime without a target it powers down; with a target it can see it turns to face it; with one it cannot see it follows it, or returns if it is out of range.
void Execute_Xeno_ActiveWait(STRATEGYBLOCK *sbPtr)
{
	XENO_STATUS_BLOCK *xenoStatusPointer;
	int anglex,angley,correctlyOrientated;

	LOCALASSERT(sbPtr);
	xenoStatusPointer = (XENO_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(xenoStatusPointer);

	/* What to do?  Do we have a target? */

	if (ShowXenoStats) {
		PrintDebuggingText("In ActiveWait.\n");
	}

	if (xenoStatusPointer->Target==NULL) {
		/* Let's wave the head around. */
		Xeno_TorsoMovement_Centre(sbPtr,XENO_TORSO_TWIST_RATE);
		Xeno_LeftArmMovement_Centre(sbPtr,XENO_ARM_LOCK_RATE);
		Xeno_RightArmMovement_Centre(sbPtr,XENO_ARM_LOCK_RATE);
		Xeno_HeadMovement_ScanLeftRight(sbPtr,XENO_HEAD_SCAN_RATE);
		Xeno_HeadMovement_ScanUpDown(sbPtr,XENO_HEAD_SCAN_RATE+2);
		xenoStatusPointer->UseHeadLaser=1;
		/* Are we at home? */
		if (sbPtr->containingModule->m_aimodule!=xenoStatusPointer->my_module) {
			Xeno_Enter_Returning_State(sbPtr);
			return;
		}
		/* Are we facing the right way? */

		correctlyOrientated = NPCOrientateToVector(sbPtr, &xenoStatusPointer->my_orientdir_therin,(NPC_TURNRATE>>XENO_FOOT_TURN_RATE),NULL);

		if (!correctlyOrientated) {

			SECTION_DATA *master_section;

			master_section=GetThisSectionData(xenoStatusPointer->HModelController.section_data,"pelvis presley");
			GLOBALASSERT(master_section);

			Xenoborg_GetRelativeAngles(sbPtr,&anglex,&angley,&master_section->World_Offset);

			if (anglex>0) {
				EnforceXenoborgShapeAnimSequence_Core(sbPtr,HMSQT_Xenoborg,XBSS_Turn_Right,XENO_TURNING_ANIM_SPEED,(ONE_FIXED>>2));
			} else {
				EnforceXenoborgShapeAnimSequence_Core(sbPtr,HMSQT_Xenoborg,XBSS_Turn_Left,XENO_TURNING_ANIM_SPEED,(ONE_FIXED>>2));
			}
			if (xenoStatusPointer->soundHandle1==SOUND_NOACTIVEINDEX) {
				Sound_Play(SID_LOADMOVE,"del",&sbPtr->DynPtr->Position,&xenoStatusPointer->soundHandle1);
			}

		} else {

			/* Otherwise just wait? */
			if (xenoStatusPointer->soundHandle1!=SOUND_NOACTIVEINDEX) {
				/* Well, it shouldn't be! */
				Sound_Stop(xenoStatusPointer->soundHandle1);
			}
			EnforceXenoborgShapeAnimSequence_Core(sbPtr,HMSQT_Xenoborg,XBSS_Powered_Up_Standard,ONE_FIXED,(ONE_FIXED>>2));
			xenoStatusPointer->stateTimer+=NormalFrameTime;
			if (xenoStatusPointer->stateTimer>xenoStatusPointer->UpTime) {
				Xeno_Enter_PowerDown_State(sbPtr);
				/* Voluntary powerdown! */
				xenoStatusPointer->stateTimer=XENO_POWERDOWN_TIME;
			}
		}
		return;
	}

	GLOBALASSERT(xenoStatusPointer->Target);
	xenoStatusPointer->stateTimer=0;
	/* Now we have a target.  Can we see it? */
	if (xenoStatusPointer->targetSightTest==0) {
		/* Can't see them.  Are we out of range? */
		if (GetNextModuleForLink(sbPtr->containingModule->m_aimodule,
			xenoStatusPointer->my_module,(xenoStatusPointer->module_range)-1,0)==NULL) {
			Xeno_Enter_Returning_State(sbPtr);
		} else {
			Xeno_Enter_Following_State(sbPtr);
		}
		return;
	}

	Xeno_TurnAndTarget(sbPtr,&anglex,&angley);

	#if 0
	if ((anglex>(((XENO_HEADPAN_GIMBALL)*7)/8))
		||(anglex<-(((XENO_HEADPAN_GIMBALL)*7)/8))) {

		Xeno_Enter_TurnToFace_State(sbPtr);

	}
	#else
	/* Always turn to face too? */
	Xeno_Enter_TurnToFace_State(sbPtr);
	#endif

}

// Execute_Xeno_TurnToFace: Runs a drawn xenoborg that is turning to face its target: with no target it goes back to waiting; otherwise it plays the turn-left or turn-right animation by which side the target is on, turns its body to the target (slowly, by XENO_FOOT_TURN_RATE) and aims its parts at it (Xeno_TurnAndTarget). When the target is above the head tilt limit it goes to shooting the roof; when it faces the target it goes back to waiting.
void Execute_Xeno_TurnToFace(STRATEGYBLOCK *sbPtr)
{
	XENO_STATUS_BLOCK *xenoStatusPointer;
	int correctlyOrientated;
	int anglex,angley;

	LOCALASSERT(sbPtr);
	xenoStatusPointer = (XENO_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(xenoStatusPointer);

	/* Do we have a target? */

	if (ShowXenoStats) {
		PrintDebuggingText("In Turn To Face.\n");
	}

	if (xenoStatusPointer->Target==NULL) {
		Xeno_Enter_ActiveWait_State(sbPtr);
		/* Otherwise just wait? */
		return;
	}

	/* Now we have a target. */
	GLOBALASSERT(xenoStatusPointer->Target);

	/* Set up animation... Which Way? */
	{
		SECTION_DATA *master_section;
		VECTORCH orientationDirn;

		master_section=GetThisSectionData(xenoStatusPointer->HModelController.section_data,"pelvis presley");
		GLOBALASSERT(master_section);

		Xenoborg_GetRelativeAngles(sbPtr,&anglex,&angley,&master_section->World_Offset);

		if (anglex>0) {
			EnforceXenoborgShapeAnimSequence_Core(sbPtr,HMSQT_Xenoborg,XBSS_Turn_Right,XENO_TURNING_ANIM_SPEED,(ONE_FIXED>>2));
		} else {
			EnforceXenoborgShapeAnimSequence_Core(sbPtr,HMSQT_Xenoborg,XBSS_Turn_Left,XENO_TURNING_ANIM_SPEED,(ONE_FIXED>>2));
		}

		/* Then turn to face it, of course. */

		orientationDirn.vx = xenoStatusPointer->targetTrackPos.vx - sbPtr->DynPtr->Position.vx;
		orientationDirn.vy = 0;
		orientationDirn.vz = xenoStatusPointer->targetTrackPos.vz - sbPtr->DynPtr->Position.vz;
		correctlyOrientated = NPCOrientateToVector(sbPtr, &orientationDirn,(NPC_TURNRATE>>XENO_FOOT_TURN_RATE),NULL);

	}

	Xeno_TurnAndTarget(sbPtr,&anglex,&angley);

	if (angley>=XENO_HEADTILT_GIMBALL) {
		Xeno_Enter_ShootingTheRoof_State(sbPtr);
		return;
	}

	if (correctlyOrientated) {
		Xeno_Enter_ActiveWait_State(sbPtr);
	}

}

// Execute_Xeno_ShootTheRoof: Runs a drawn xenoborg that is shooting at a target above it: with no target it goes back to waiting; otherwise it keeps its body turned to the target, raises both arms and fires (Xeno_Limbs_ShootTheRoof), and when the target is below the head tilt limit again it goes back to turning to face it.
void Execute_Xeno_ShootTheRoof(STRATEGYBLOCK *sbPtr)
{
	XENO_STATUS_BLOCK *xenoStatusPointer;
	int correctlyOrientated;
	int anglex,angley;

	LOCALASSERT(sbPtr);
	xenoStatusPointer = (XENO_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(xenoStatusPointer);

	/* Do we have a target? */

	if (ShowXenoStats) {
		PrintDebuggingText("In Shoot The Roof.\n");
	}

	if ((xenoStatusPointer->Target==NULL)||(xenoStatusPointer->IAmFar)) {
		Xeno_Enter_ActiveWait_State(sbPtr);
		/* Otherwise just wait? */
		return;
	}

	/* Now we have a target. */
	GLOBALASSERT(xenoStatusPointer->Target);

	/* Set up animation... Which Way?  Keep TurnToFace functionality? */
	{
		SECTION_DATA *master_section;
		VECTORCH orientationDirn;

		master_section=GetThisSectionData(xenoStatusPointer->HModelController.section_data,"pelvis presley");
		GLOBALASSERT(master_section);

		Xenoborg_GetRelativeAngles(sbPtr,&anglex,&angley,&master_section->World_Offset);

		anglex=512;

		if (anglex>0) {
			EnforceXenoborgShapeAnimSequence_Core(sbPtr,HMSQT_Xenoborg,XBSS_Turn_Right,XENO_TURNING_ANIM_SPEED,(ONE_FIXED>>2));
		} else {
			EnforceXenoborgShapeAnimSequence_Core(sbPtr,HMSQT_Xenoborg,XBSS_Turn_Left,XENO_TURNING_ANIM_SPEED,(ONE_FIXED>>2));
		}

		#if 0
		/* Then turn to face it, of course. */

		orientationDirn.vx = xenoStatusPointer->targetTrackPos.vx - sbPtr->DynPtr->Position.vx;
		orientationDirn.vy = 0;
		orientationDirn.vz = xenoStatusPointer->targetTrackPos.vz - sbPtr->DynPtr->Position.vz;
		#else
		/* Synthesize a new orientationDirn. */
		orientationDirn.vx=sbPtr->DynPtr->OrientMat.mat11;
		orientationDirn.vy=sbPtr->DynPtr->OrientMat.mat12;
		orientationDirn.vz=sbPtr->DynPtr->OrientMat.mat13;
		#endif
		correctlyOrientated = NPCOrientateToVector(sbPtr, &orientationDirn,(NPC_TURNRATE>>XENO_FOOT_TURN_RATE),NULL);

	}

	Xeno_Limbs_ShootTheRoof(sbPtr);

	if (angley<XENO_HEADTILT_GIMBALL) {
		Xeno_Enter_TurnToFace_State(sbPtr);
		return;
	}

}

// Execute_Xeno_Follow: Runs a drawn xenoborg that is following a target it cannot see: it waves its head about; with no target it returns to its place; it follows (towards the next module or the target's last position, along the waypoints or the direction finding) while the target is within the range of its module, otherwise it waits or returns; when it sees the target again it waits (if it is too far from its place) or turns to face it; and it goes to avoidance when it is blocked or cannot reach it.
void Execute_Xeno_Follow(STRATEGYBLOCK *sbPtr)
{
	XENO_STATUS_BLOCK *xenoStatusPointer;
	VECTORCH velocityDirection = {0,0,0};
	VECTORCH targetPosition;
	int targetIsAirduct = 0;
	int anglex,angley;

	LOCALASSERT(sbPtr);
	xenoStatusPointer = (XENO_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(xenoStatusPointer);

	/* In theory, we're following the target, and can't see it. */

	if (ShowXenoStats) {
		PrintDebuggingText("In Follow.\n");
	}

	if (xenoStatusPointer->Target==NULL) {
		/* Let's wave the head around. */
		Xeno_HeadMovement_ScanLeftRight(sbPtr,XENO_HEAD_SCAN_RATE);
		/* Do we want to do this? */
		Xeno_HeadMovement_ScanUpDown(sbPtr,XENO_HEAD_SCAN_RATE+2);
		xenoStatusPointer->UseHeadLaser=1;
		/* And return to my module. */
		Xeno_Enter_Returning_State(sbPtr);
		return;
	}

	GLOBALASSERT(xenoStatusPointer->Target);
	/* Now we know have a target.  Can we see it yet? */

	if (xenoStatusPointer->targetSightTest==0) {

		AIMODULE *targetModule;
		FARENTRYPOINT *thisEp = (FARENTRYPOINT *)0;

		/* Can't see them.  Never mind.  Go to the next module? */
		if (xenoStatusPointer->Target->containingModule==NULL) {
			/* Fall through for now. */
			targetModule=NULL;
		} else if (GetNextModuleForLink(sbPtr->containingModule->m_aimodule,
			xenoStatusPointer->my_module,(xenoStatusPointer->module_range)-1,0)==NULL) {
			/* Too Far! */
			Xeno_Enter_ActiveWait_State(sbPtr);
			return;
		} else {
			/* Still in range: keep going. */
			targetModule=GetNextModuleForLink(sbPtr->containingModule->m_aimodule,
				xenoStatusPointer->Target->containingModule->m_aimodule,xenoStatusPointer->module_range,0);

		}

		if (targetModule==NULL) {
			/* They're way away. */
			Xeno_Enter_Returning_State(sbPtr);
			return;
		}

		if (targetModule==sbPtr->containingModule->m_aimodule) {
			/* Good Grief, Penfold!  He's right there, but I can't see him! */
			NPCGetMovementDirection(sbPtr, &velocityDirection, &xenoStatusPointer->targetTrackPos,&xenoStatusPointer->waypointManager);
			NPCSetVelocity(sbPtr, &velocityDirection, XENO_NEAR_SPEED);
			targetPosition=xenoStatusPointer->targetTrackPos;
			if (ShowXenoStats) {
				PrintDebuggingText("Direct movement - no LOS.\n");
			}
			/* Oh, well. Go to last known position? */
		} else {
			thisEp=GetAIModuleEP(targetModule,sbPtr->containingModule->m_aimodule);
			if (!thisEp) {
				LOGDXFMT(("This assert is a busted adjacency!\nNo EP between %s and %s.",
					(*(targetModule->m_module_ptrs))->name,
					sbPtr->containingModule->name));
				GLOBALASSERT(thisEp);
			}
			/* If that fired, there's a farped adjacency. */

			xenoStatusPointer->wanderData.worldPosition=thisEp->position;
			xenoStatusPointer->wanderData.worldPosition.vx+=targetModule->m_world.vx;
			xenoStatusPointer->wanderData.worldPosition.vy+=targetModule->m_world.vy;
			xenoStatusPointer->wanderData.worldPosition.vz+=targetModule->m_world.vz;

			NPCGetMovementDirection(sbPtr, &velocityDirection, &(xenoStatusPointer->wanderData.worldPosition),&xenoStatusPointer->waypointManager);
			NPCSetVelocity(sbPtr, &velocityDirection, XENO_NEAR_SPEED);
			targetPosition=xenoStatusPointer->wanderData.worldPosition;
		}
	} else {
		/* Re-aquired!  Get a bit closer? */
		int range;

		if (GetNextModuleForLink(sbPtr->containingModule->m_aimodule,
			xenoStatusPointer->my_module,(xenoStatusPointer->module_range)-1,0)==NULL) {
			/* Too Far! */
			Xeno_Enter_ActiveWait_State(sbPtr);
			return;
		}

		range=VectorDistance((&xenoStatusPointer->Target->DynPtr->Position),(&sbPtr->DynPtr->Position));

		if (range>XENO_CLOSE_APPROACH_DISTANCE) {
			NPCGetMovementTarget(sbPtr, xenoStatusPointer->Target, &targetPosition, &targetIsAirduct, 0);
			NPCGetMovementDirection(sbPtr, &velocityDirection, &targetPosition,&xenoStatusPointer->waypointManager);
			NPCSetVelocity(sbPtr, &velocityDirection, XENO_NEAR_SPEED);
			if (ShowXenoStats) {
				PrintDebuggingText("Direct movement - LOS Okay.\n");
			}
		} else {
			/* Return to ActiveWait. */
			Xeno_Enter_ActiveWait_State(sbPtr);
			return;
		}

	}

	#if 0
	EnforceXenoborgShapeAnimSequence_Core(sbPtr,HMSQT_Xenoborg,XBSS_Walking,XENO_WALKING_ANIM_SPEED,(ONE_FIXED>>2));
	#else
	XenoborgHandleMovingAnimation(sbPtr);
	#endif

	if (xenoStatusPointer->targetSightTest==0) {
		Xeno_TorsoMovement_Centre(sbPtr,XENO_TORSO_TWIST_RATE);
		Xeno_LeftArmMovement_Centre(sbPtr,XENO_ARM_LOCK_RATE);
		Xeno_RightArmMovement_Centre(sbPtr,XENO_ARM_LOCK_RATE);
		Xeno_HeadMovement_ScanLeftRight(sbPtr,XENO_HEAD_SCAN_RATE);
		xenoStatusPointer->UseHeadLaser=1;
	} else {
		Xeno_TurnAndTarget(sbPtr,&anglex,&angley);
	}

	/* test here for impeding collisions, and not being able to reach target... */
	{
		STRATEGYBLOCK *destructableObject = NULL;

		NPC_IsObstructed(sbPtr,&(xenoStatusPointer->moveData),&xenoStatusPointer->obstruction,&destructableObject);
		#if 1
		if(xenoStatusPointer->obstruction.environment)
		{
			/* go to avoidance */
			Xeno_Enter_Avoidance_State(sbPtr);
			return;
		}
		#endif
		if(xenoStatusPointer->obstruction.destructableObject)
		{
			LOCALASSERT(destructableObject);
			CauseDamageToObject(destructableObject,&TemplateAmmo[AMMO_NPC_OBSTACLE_CLEAR].MaxDamage[AvP.Difficulty], ONE_FIXED,NULL);
		}
	}

	if(NPC_CannotReachTarget(&(xenoStatusPointer->moveData), &targetPosition, &velocityDirection))
	{

		xenoStatusPointer->obstruction.environment=1;
		xenoStatusPointer->obstruction.destructableObject=0;
		xenoStatusPointer->obstruction.otherCharacter=0;
		xenoStatusPointer->obstruction.anySingleObstruction=0;

		Xeno_Enter_Avoidance_State(sbPtr);
		return;
	}

}

// Execute_Xeno_Return: Runs a drawn xenoborg that is going back to its own place: it goes to waiting as soon as it sees a target; otherwise it walks to its own module and then to its spot, along the waypoints or the direction finding, and goes to waiting when it is near the spot; it goes to avoidance when it is blocked or cannot reach it.
void Execute_Xeno_Return(STRATEGYBLOCK *sbPtr)
{
	XENO_STATUS_BLOCK *xenoStatusPointer;
	VECTORCH velocityDirection = {0,0,0};
	VECTORCH *targetPosition=NULL;

	LOCALASSERT(sbPtr);
	xenoStatusPointer = (XENO_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(xenoStatusPointer);

	/* In theory, we're following the target, and can't see it. */

	if (ShowXenoStats) {
		PrintDebuggingText("In Return.\n");
	}

	if (xenoStatusPointer->Target!=NULL) {
		/* Saw something! */
		/* Go to active wait. */
		Xeno_Enter_ActiveWait_State(sbPtr);
		return;
	}

	GLOBALASSERT(xenoStatusPointer->Target==NULL);
	/* Find our way home. */

	{

		AIMODULE *targetModule;
		FARENTRYPOINT *thisEp = (FARENTRYPOINT *)0;

		/* Go to the next module. */
		targetModule=GetNextModuleForLink(sbPtr->containingModule->m_aimodule,
			xenoStatusPointer->my_module,xenoStatusPointer->module_range+2,0);
		/* Just to be on the safe side. */

		if (targetModule==NULL) {
			/* Emergency! */
			targetModule=GetNextModuleForLink(sbPtr->containingModule->m_aimodule,
				xenoStatusPointer->my_module,xenoStatusPointer->module_range+5,0);
			if (targetModule==NULL) {
				/* Totally broken.  Stay here. */
				Xeno_CopeWithLossOfHome(sbPtr);
				return;
			}
		}

		if (targetModule!=sbPtr->containingModule->m_aimodule) {

			thisEp=GetAIModuleEP(targetModule,sbPtr->containingModule->m_aimodule);
			if (!thisEp) {
				LOGDXFMT(("This assert is a busted adjacency!\nNo EP between %s and %s.",
					(*(targetModule->m_module_ptrs))->name,
					sbPtr->containingModule->name));
				GLOBALASSERT(thisEp);
			}
			/* If that fired, there's a farped adjacency. */

			xenoStatusPointer->wanderData.worldPosition=thisEp->position;
			xenoStatusPointer->wanderData.worldPosition.vx+=targetModule->m_world.vx;
			xenoStatusPointer->wanderData.worldPosition.vy+=targetModule->m_world.vy;
			xenoStatusPointer->wanderData.worldPosition.vz+=targetModule->m_world.vz;

			NPCGetMovementDirection(sbPtr, &velocityDirection, &(xenoStatusPointer->wanderData.worldPosition),&xenoStatusPointer->waypointManager);
			NPCSetVelocity(sbPtr, &velocityDirection, XENO_NEAR_SPEED);
			targetPosition=&(xenoStatusPointer->wanderData.worldPosition);
		} else {
			VECTORCH offset;
			int dist;
			/* In our own home module! */

			offset.vx=sbPtr->DynPtr->Position.vx-xenoStatusPointer->my_spot_therin.vx;
			offset.vy=sbPtr->DynPtr->Position.vy-xenoStatusPointer->my_spot_therin.vy;
			offset.vz=sbPtr->DynPtr->Position.vz-xenoStatusPointer->my_spot_therin.vz;
			/* Fix for midair start points, grrrr. */
			offset.vy>>=2;

			/* Find distance off spot. */
			dist=Approximate3dMagnitude(&offset);

			if (dist<XENO_SENTRY_SENSITIVITY) {
				Xeno_Enter_ActiveWait_State(sbPtr);
				return;
			} else {
				NPCGetMovementDirection(sbPtr, &velocityDirection, &(xenoStatusPointer->my_spot_therin),&xenoStatusPointer->waypointManager);
				NPCSetVelocity(sbPtr, &velocityDirection, XENO_NEAR_SPEED);
				targetPosition=&(xenoStatusPointer->my_spot_therin);
			}
		}
	}

	#if 0
	EnforceXenoborgShapeAnimSequence_Core(sbPtr,HMSQT_Xenoborg,XBSS_Walking,XENO_WALKING_ANIM_SPEED,(ONE_FIXED>>2));
	#else
	XenoborgHandleMovingAnimation(sbPtr);
	#endif

	Xeno_TorsoMovement_Centre(sbPtr,XENO_TORSO_TWIST_RATE);
	Xeno_LeftArmMovement_Centre(sbPtr,XENO_ARM_LOCK_RATE);
	Xeno_RightArmMovement_Centre(sbPtr,XENO_ARM_LOCK_RATE);
	Xeno_HeadMovement_ScanLeftRight(sbPtr,XENO_HEAD_SCAN_RATE);
	xenoStatusPointer->UseHeadLaser=1;

	/* test here for impeding collisions, and not being able to reach target... */
	{
		STRATEGYBLOCK *destructableObject = NULL;

		NPC_IsObstructed(sbPtr,&(xenoStatusPointer->moveData),&xenoStatusPointer->obstruction,&destructableObject);
		#if 1
		if(xenoStatusPointer->obstruction.environment)
		{
			/* go to avoidance */
			Xeno_Enter_Avoidance_State(sbPtr);
			return;
		}
		#endif
		if(xenoStatusPointer->obstruction.destructableObject)
		{
			LOCALASSERT(destructableObject);
			CauseDamageToObject(destructableObject,&TemplateAmmo[AMMO_NPC_OBSTACLE_CLEAR].MaxDamage[AvP.Difficulty], ONE_FIXED,NULL);
		}
	}

	if(NPC_CannotReachTarget(&(xenoStatusPointer->moveData), targetPosition, &velocityDirection))
	{

		xenoStatusPointer->obstruction.environment=1;
		xenoStatusPointer->obstruction.destructableObject=0;
		xenoStatusPointer->obstruction.otherCharacter=0;
		xenoStatusPointer->obstruction.anySingleObstruction=0;

		Xeno_Enter_Avoidance_State(sbPtr);
		return;
	}

}

// Execute_Xeno_Avoidance: Runs a drawn xenoborg that is getting round something that blocked it: it moves in the direction found and counts its timer down; when the avoiding is over it goes back to the state it came from (returning, following, or waiting).
void Execute_Xeno_Avoidance(STRATEGYBLOCK *sbPtr)
{
	XENO_STATUS_BLOCK *xenoStatusPointer;
	int terminateState = 0;
	int anglex,angley;

	LOCALASSERT(sbPtr);
	xenoStatusPointer = (XENO_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(xenoStatusPointer);

	if (ShowXenoStats) {
		PrintDebuggingText("In Avoidance.\n");
	}

	/* Sequences... */
	#if 0
	EnforceXenoborgShapeAnimSequence_Core(sbPtr,HMSQT_Xenoborg,XBSS_Walking,XENO_WALKING_ANIM_SPEED,(ONE_FIXED>>2));
	#else
	XenoborgHandleMovingAnimation(sbPtr);
	#endif

	if (xenoStatusPointer->targetSightTest==0) {
		Xeno_TorsoMovement_Centre(sbPtr,XENO_TORSO_TWIST_RATE);
		Xeno_LeftArmMovement_Centre(sbPtr,XENO_ARM_LOCK_RATE);
		Xeno_RightArmMovement_Centre(sbPtr,XENO_ARM_LOCK_RATE);
		Xeno_HeadMovement_ScanLeftRight(sbPtr,XENO_HEAD_SCAN_RATE);
		xenoStatusPointer->UseHeadLaser=1;
	} else {
		Xeno_TurnAndTarget(sbPtr,&anglex,&angley);
	}

	/* set velocity */
	LOCALASSERT((xenoStatusPointer->moveData.avoidanceDirn.vx!=0)||
				(xenoStatusPointer->moveData.avoidanceDirn.vy!=0)||
				(xenoStatusPointer->moveData.avoidanceDirn.vz!=0));
	NPCSetVelocity(sbPtr, &(xenoStatusPointer->moveData.avoidanceDirn), (XENO_NEAR_SPEED));

	/* decrement state timer */
	xenoStatusPointer->stateTimer -= NormalFrameTime;
	if(xenoStatusPointer->stateTimer <= 0) terminateState = 1;

	{
		STRATEGYBLOCK *destructableObject = NULL;
		NPC_OBSTRUCTIONREPORT obstruction;
		NPC_IsObstructed(sbPtr,&(xenoStatusPointer->moveData),&obstruction,&destructableObject);
		if(obstruction.anySingleObstruction)
		{
			terminateState = 1;
		}
	}

	if(terminateState)
	{

		/* go to an appropriate state */
		switch (xenoStatusPointer->lastState) {
			case XS_Returning:
				Xeno_Enter_Returning_State(sbPtr);
				return;
				break;
			case XS_Following:
				Xeno_Enter_Following_State(sbPtr);
				return;
				break;
			default:
				Xeno_Enter_ActiveWait_State(sbPtr);
				return;
				break;
		}
		/* Still here? */
		return;

	}
	return;
}

// Xenoborg_TargetFilter: Whether a xenoborg may shoot at candidate: it shoots the player (when the player is an alien, a predator or a marine, and not in the observer's view), a dummy of any kind, a living alien that is not dormant, a living queen, facehugger, predator, seal, predator-alien or marine, and the ghost of a marine, alien or predator player on another machine; never another xenoborg.
int Xenoborg_TargetFilter(STRATEGYBLOCK *candidate) {

	/* Let's face it, Xenos shoot everything but other xenos. */
	switch (candidate->I_SBtype) {
		case I_BehaviourMarinePlayer:
		case I_BehaviourAlienPlayer:
		case I_BehaviourPredatorPlayer:
			{
				if (Observer) {
					return(0);
				}

				switch(AvP.PlayerType)
				{
					case I_Alien:
					case I_Predator:
					case I_Marine:
						return(1);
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
					case I_Marine:
					case I_Predator:
					case I_Alien:
						return(1);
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
				if (NPC_IsDead(candidate)) {
					return(0);
				} else {
					/* Are we inactive? */
					ALIEN_STATUS_BLOCK *asb=(ALIEN_STATUS_BLOCK *)candidate->SBdataptr;
					GLOBALASSERT(asb);
					if (asb->BehaviourState==ABS_Dormant) {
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
		case I_BehaviourSeal:
		case I_BehaviourPredatorAlien:
		case I_BehaviourMarine:
			{
				if (NPC_IsDead(candidate)) {
					return(0);
				} else {
					return(1);
				}
				break;
			}
		case I_BehaviourXenoborg:
			return(0);
			break;
		case I_BehaviourNetGhost:
			{
				NETGHOSTDATABLOCK *dataptr = static_cast<NETGHOSTDATABLOCK*>(candidate->SBdataptr);
				switch (dataptr->type) {
					case I_BehaviourMarinePlayer:
					case I_BehaviourAlienPlayer:
					case I_BehaviourPredatorPlayer:
						return(1);
						break;
					default:
						/* A grenade or a corpse isn't a target */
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

// Xenoborg_GetNewTarget: Picks the nearest target for a xenoborg at xenopos: of the creatures that are active and pass Xenoborg_TargetFilter, the nearest within 65536 units that it can see (NPCCanSeeTarget), that is alive, and whose module is visible from its own. Gives 0 if there is none.
STRATEGYBLOCK *Xenoborg_GetNewTarget(VECTORCH *xenopos, STRATEGYBLOCK *me)
{

	int neardist;
	STRATEGYBLOCK *nearest;
	int a;
	STRATEGYBLOCK *candidate;
	MODULE *dmod;

	dmod=ModuleFromPosition(xenopos,playerPherModule);

	LOCALASSERT(dmod);

	nearest=NULL;
	neardist=ONE_FIXED;

	for (a=0; a<NumActiveStBlocks; a++) {
		candidate=ActiveStBlockList[a];
		if (candidate!=me) {
			if (candidate->DynPtr) {
				if (Xenoborg_TargetFilter(candidate)) {
					VECTORCH offset;
					int dist;

					offset.vx=xenopos->vx-candidate->DynPtr->Position.vx;
					offset.vy=xenopos->vy-candidate->DynPtr->Position.vy;
					offset.vz=xenopos->vz-candidate->DynPtr->Position.vz;

					dist=Approximate3dMagnitude(&offset);

					if (dist<neardist) {
						/* Check visibility? */
						if (NPCCanSeeTarget(me,candidate,XENO_NEAR_VIEW_WIDTH)) {
							if (!NPC_IsDead(candidate)) {
								if ((IsModuleVisibleFromModule(dmod,candidate->containingModule))) {
									nearest=candidate;
								}
							}
						}
					}
				}
			}
		}
	}

	#if 0
	if (nearest==NULL) {
		if (Xenoborg_TargetFilter(Player->ObStrategyBlock)) {
			nearest=Player->ObStrategyBlock;
		} else {
			nearest=NULL; /* Erk! */
		}
	}
	#endif

	return(nearest);

}

// ComputeDeltaValues: Turns the xenoborg's head pan and tilt, arm pans and tilts and torso twist (kept in the status block as angles) into the positions of its seven delta animations, kept within each part's limits.
static void ComputeDeltaValues(STRATEGYBLOCK *sbPtr)
{
	XENO_STATUS_BLOCK *xenoStatusPointer;
	int angle;

	LOCALASSERT(sbPtr);
	xenoStatusPointer = (XENO_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(xenoStatusPointer);

	/* Interpret all status block values, and apply to deltas. */
	/* Head Pan first. */

	angle=xenoStatusPointer->Head_Pan>>4;

	if (angle>=3072) angle-=4096;
	if (angle>=2048) angle=angle-4096;

	/* Now, we have an angle. */

	if (angle>XENO_HEADPAN_GIMBALL) {
		angle=XENO_HEADPAN_GIMBALL;
	} else if (angle<-XENO_HEADPAN_GIMBALL) {
		angle=-XENO_HEADPAN_GIMBALL;
	}

	GLOBALASSERT(xenoStatusPointer->head_pan);

	{
		int fake_timer;

		fake_timer=DIV_FIXED(angle,(XENO_HEADPAN_GIMBALL<<1));
		fake_timer+=32767;
		fake_timer=65536-fake_timer;
		if (fake_timer>=65536) fake_timer=65535;
		if (fake_timer<=0) fake_timer=0;


		GLOBALASSERT(fake_timer>=0);
		GLOBALASSERT(fake_timer<65536);

		xenoStatusPointer->head_pan->timer=fake_timer;

	}

	/* Head tilt next. */
	angle=xenoStatusPointer->Head_Tilt>>4;

	if (angle>=3072) angle-=4096;
	if (angle>=2048) angle=angle-3072;
	if (angle> 1024) angle=2048-angle;

	/* Now, we have an angle. */

	if (angle>XENO_HEADTILT_GIMBALL) {
		angle=XENO_HEADTILT_GIMBALL;
	} else if (angle<-XENO_HEADTILT_GIMBALL) {
		angle=-XENO_HEADTILT_GIMBALL;
	}

	angle=angle*2;

	GLOBALASSERT(angle>=-1024);
	GLOBALASSERT(angle<=1024);

	GLOBALASSERT(xenoStatusPointer->head_tilt);

	{
		int fake_timer;

		fake_timer=1024-angle;
		fake_timer<<=5;
		if (fake_timer==65536) fake_timer=65535;

		GLOBALASSERT(fake_timer>=0);
		GLOBALASSERT(fake_timer<65536);

		xenoStatusPointer->head_tilt->timer=fake_timer;

	}

	/* Left Arm Pan now. */

	angle=xenoStatusPointer->Left_Arm_Pan>>4;

	if (angle>=3072) angle-=4096;
	if (angle>=2048) angle=angle-4096;

	GLOBALASSERT(xenoStatusPointer->left_arm_pan);

	/* Now, we have an angle. */

	if (angle>XENO_LEFTARM_ACW_GIMBALL) {
		angle=XENO_LEFTARM_ACW_GIMBALL;
	} else if (angle<-XENO_LEFTARM_CW_GIMBALL) {
		angle=-XENO_LEFTARM_CW_GIMBALL;
	}

	{
		int fake_timer;

		if (angle>0) {

			fake_timer=DIV_FIXED(angle,(XENO_LEFTARM_ACW_GIMBALL<<1));
			fake_timer+=32767;
			fake_timer=65536-fake_timer;
			if (fake_timer>=65536) fake_timer=65535;
			if (fake_timer<=0) fake_timer=0;

		} else {

			fake_timer=DIV_FIXED(angle,(XENO_LEFTARM_CW_GIMBALL<<1));
			fake_timer+=32767;
			fake_timer=65536-fake_timer;
			if (fake_timer>=65536) fake_timer=65535;
			if (fake_timer<=0) fake_timer=0;

		}

		GLOBALASSERT(fake_timer>=0);
		GLOBALASSERT(fake_timer<65536);

		xenoStatusPointer->left_arm_pan->timer=fake_timer;

	}

	/* Left Arm Tilt... */

	angle=xenoStatusPointer->Left_Arm_Tilt>>4;

	if (angle>=3072) angle-=4096;
	if (angle>=2048) angle=angle-3072;
	if (angle> 1024) angle=2048-angle;

	GLOBALASSERT(xenoStatusPointer->left_arm_tilt);

	/* Now, we have an angle. */

	if (angle>XENO_ARM_PITCH_GIMBALL) {
		angle=XENO_ARM_PITCH_GIMBALL;
	} else if (angle<-XENO_ARM_PITCH_GIMBALL) {
		angle=-XENO_ARM_PITCH_GIMBALL;
	}

	GLOBALASSERT(angle>=-1024);
	GLOBALASSERT(angle<=1024);

	{
		int fake_timer;

		fake_timer=1024-angle;
		fake_timer<<=5;
		if (fake_timer==65536) fake_timer=65535;

		GLOBALASSERT(fake_timer>=0);
		GLOBALASSERT(fake_timer<65536);

		xenoStatusPointer->left_arm_tilt->timer=fake_timer;

	}

	/* Right Arm Pan now. */

	angle=xenoStatusPointer->Right_Arm_Pan>>4;

	if (angle>=3072) angle-=4096;
	if (angle>=2048) angle=angle-4096;

	GLOBALASSERT(xenoStatusPointer->right_arm_pan);

	/* Now, we have an angle. */

	if (angle>XENO_RIGHTARM_ACW_GIMBALL) {
		angle=XENO_RIGHTARM_ACW_GIMBALL;
	} else if (angle<-XENO_RIGHTARM_CW_GIMBALL) {
		angle=-XENO_RIGHTARM_CW_GIMBALL;
	}

	{
		int fake_timer;

		if (angle>0) {

			fake_timer=DIV_FIXED(angle,(XENO_RIGHTARM_ACW_GIMBALL<<1));
			fake_timer+=32767;
			if (fake_timer>=65536) fake_timer=65535;

		} else {

			fake_timer=DIV_FIXED(angle,(XENO_RIGHTARM_CW_GIMBALL<<1));
			fake_timer+=32767;
			if (fake_timer<=0) fake_timer=0;

		}

		GLOBALASSERT(fake_timer>=0);
		GLOBALASSERT(fake_timer<65536);

		xenoStatusPointer->right_arm_pan->timer=fake_timer;

	}

	/* Right Arm Tilt... */

	angle=xenoStatusPointer->Right_Arm_Tilt>>4;

	if (angle>=3072) angle-=4096;
	if (angle>=2048) angle=angle-3072;
	if (angle> 1024) angle=2048-angle;

	GLOBALASSERT(xenoStatusPointer->right_arm_pan);

	/* Now, we have an angle. */

	if (angle>XENO_ARM_PITCH_GIMBALL) {
		angle=XENO_ARM_PITCH_GIMBALL;
	} else if (angle<-XENO_ARM_PITCH_GIMBALL) {
		angle=-XENO_ARM_PITCH_GIMBALL;
	}

	GLOBALASSERT(angle>=-1024);
	GLOBALASSERT(angle<=1024);

	{
		int fake_timer;

		fake_timer=1024-angle;
		fake_timer<<=5;
		if (fake_timer==65536) fake_timer=65535;

		GLOBALASSERT(fake_timer>=0);
		GLOBALASSERT(fake_timer<65536);

		xenoStatusPointer->right_arm_tilt->timer=fake_timer;

	}

	/* ... and Torso Twist. */

	angle=xenoStatusPointer->Torso_Twist>>4;

	if (angle>=3072) angle-=4096;
	if (angle>=2048) angle=angle-4096;

	GLOBALASSERT(xenoStatusPointer->torso_twist);

	/* Now, we have an angle. */

	if (angle>XENO_TORSO_GIMBALL) {
		angle=XENO_TORSO_GIMBALL;
	} else if (angle<-XENO_TORSO_GIMBALL) {
		angle=-XENO_TORSO_GIMBALL;
	}

	{
		int fake_timer;

		if (angle>0) {

			fake_timer=DIV_FIXED(angle,(XENO_TORSO_GIMBALL<<1));
			fake_timer+=32767;
			if (fake_timer>=65536) fake_timer=65535;

		} else {

			fake_timer=DIV_FIXED(angle,(XENO_TORSO_GIMBALL<<1));
			fake_timer+=32767;
			if (fake_timer<=0) fake_timer=0;

		}

		GLOBALASSERT(fake_timer>=0);
		GLOBALASSERT(fake_timer<65536);

		xenoStatusPointer->torso_twist->timer=fake_timer;

	}

}

// Xeno_HeadMovement_ScanLeftRight: Swings the xenoborg's head from side to side between its pan limits (XENO_HEADPAN_GIMBALL), by NormalFrameTime shifted right by rate each frame; headpandir says which way it goes now. The head is marked as moving and its pan animation as active.
void Xeno_HeadMovement_ScanLeftRight(STRATEGYBLOCK *sbPtr,int rate)
{
	XENO_STATUS_BLOCK *xenoStatusPointer;

	LOCALASSERT(sbPtr);
	xenoStatusPointer = (XENO_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(xenoStatusPointer);

	/* Let's wave the head around. */
	if (xenoStatusPointer->headpandir) {
		xenoStatusPointer->Head_Pan+=(NormalFrameTime>>rate);
		if (xenoStatusPointer->Head_Pan>(XENO_HEADPAN_GIMBALL<<4)) {
			xenoStatusPointer->Head_Pan=(XENO_HEADPAN_GIMBALL<<4);
			xenoStatusPointer->headpandir=0;
		} else {
			xenoStatusPointer->head_moving=1;
		}
	} else {
		xenoStatusPointer->Head_Pan-=(NormalFrameTime>>rate);
		if (xenoStatusPointer->Head_Pan<-(XENO_HEADPAN_GIMBALL<<4)) {
			xenoStatusPointer->Head_Pan=-(XENO_HEADPAN_GIMBALL<<4);
			xenoStatusPointer->headpandir=1;
		} else {
			xenoStatusPointer->head_moving=1;
		}
	}
	if (xenoStatusPointer->head_pan) {
		xenoStatusPointer->head_pan->Active=1;
	}

}

// Xeno_HeadMovement_ScanUpDown: Swings the xenoborg's head up and down between its tilt limits (XENO_HEADTILT_GIMBALL), by NormalFrameTime shifted right by rate each frame; headtiltdir says which way it goes now. The head is marked as moving and its tilt animation as active.
void Xeno_HeadMovement_ScanUpDown(STRATEGYBLOCK *sbPtr,int rate)
{
	XENO_STATUS_BLOCK *xenoStatusPointer;

	LOCALASSERT(sbPtr);
	xenoStatusPointer = (XENO_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(xenoStatusPointer);

	/* Let's wave the head around. */
	if (xenoStatusPointer->headtiltdir) {
		xenoStatusPointer->Head_Tilt+=(NormalFrameTime>>rate);
		if (xenoStatusPointer->Head_Tilt>(XENO_HEADTILT_GIMBALL<<4)) {
			xenoStatusPointer->Head_Tilt=(XENO_HEADTILT_GIMBALL<<4);
			xenoStatusPointer->headtiltdir=0;
		} else {
			xenoStatusPointer->head_moving=1;
		}
	} else {
		xenoStatusPointer->Head_Tilt-=(NormalFrameTime>>rate);
		if (xenoStatusPointer->Head_Tilt<-(XENO_HEADTILT_GIMBALL<<4)) {
			xenoStatusPointer->Head_Tilt=-(XENO_HEADTILT_GIMBALL<<4);
			xenoStatusPointer->headtiltdir=1;
		} else {
			xenoStatusPointer->head_moving=1;
		}
	}
	if (xenoStatusPointer->head_tilt) {
		xenoStatusPointer->head_tilt->Active=1;
	}

}

// Xeno_LeftArmMovement_TrackLeftRight: Swings the left arm from side to side between its pan limits (XENO_LEFTARM_CW_GIMBALL and XENO_LEFTARM_ACW_GIMBALL), by NormalFrameTime shifted right by rate each frame. The arm is marked as moving and its pan animation as active.
void Xeno_LeftArmMovement_TrackLeftRight(STRATEGYBLOCK *sbPtr,int rate)
{
	XENO_STATUS_BLOCK *xenoStatusPointer;

	LOCALASSERT(sbPtr);
	xenoStatusPointer = (XENO_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(xenoStatusPointer);

	/* Let's wave the left arm around. */
	if (xenoStatusPointer->leftarmpandir) {
		xenoStatusPointer->Left_Arm_Pan+=(NormalFrameTime>>rate);
		if (xenoStatusPointer->Left_Arm_Pan>(XENO_LEFTARM_ACW_GIMBALL<<4)) {
			xenoStatusPointer->Left_Arm_Pan=(XENO_LEFTARM_ACW_GIMBALL<<4);
			xenoStatusPointer->leftarmpandir=0;
		} else {
			xenoStatusPointer->la_moving=1;
		}
	} else {
		xenoStatusPointer->Left_Arm_Pan-=(NormalFrameTime>>rate);
		if (xenoStatusPointer->Left_Arm_Pan<-(XENO_LEFTARM_CW_GIMBALL<<4)) {
			xenoStatusPointer->Left_Arm_Pan=-(XENO_LEFTARM_CW_GIMBALL<<4);
			xenoStatusPointer->leftarmpandir=1;
		} else {
			xenoStatusPointer->la_moving=1;
		}
	}

	if (xenoStatusPointer->left_arm_pan) {
		xenoStatusPointer->left_arm_pan->Active=1;
	}

}

// Xeno_LeftArmMovement_TrackUpDown: Swings the left arm up and down between its tilt limits, by NormalFrameTime shifted right by rate each frame. The arm is marked as moving and its tilt animation as active.
void Xeno_LeftArmMovement_TrackUpDown(STRATEGYBLOCK *sbPtr,int rate)
{
	XENO_STATUS_BLOCK *xenoStatusPointer;

	LOCALASSERT(sbPtr);
	xenoStatusPointer = (XENO_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(xenoStatusPointer);

	/* Let's wave the left arm around. */
	if (xenoStatusPointer->leftarmtiltdir) {
		xenoStatusPointer->Left_Arm_Tilt+=(NormalFrameTime>>rate);
		if (xenoStatusPointer->Left_Arm_Tilt>(XENO_ARM_PITCH_GIMBALL<<4)) {
			xenoStatusPointer->Left_Arm_Tilt=(XENO_ARM_PITCH_GIMBALL<<4);
			xenoStatusPointer->leftarmtiltdir=0;
		} else {
			xenoStatusPointer->la_moving=1;
		}
	} else {
		xenoStatusPointer->Left_Arm_Tilt-=(NormalFrameTime>>rate);
		if (xenoStatusPointer->Left_Arm_Tilt<-(XENO_ARM_PITCH_GIMBALL<<4)) {
			xenoStatusPointer->Left_Arm_Tilt=-(XENO_ARM_PITCH_GIMBALL<<4);
			xenoStatusPointer->leftarmtiltdir=1;
		} else {
			xenoStatusPointer->la_moving=1;
		}
	}

	if (xenoStatusPointer->left_arm_tilt) {
		xenoStatusPointer->left_arm_tilt->Active=1;
	}

}

// Xeno_LeftArmMovement_WaveUp: Waves the left arm up and down between the head tilt limit and the arm pitch limit (XENO_ARM_PITCH_GIMBALL), by NormalFrameTime shifted right by rate each frame. The arm is marked as moving and its tilt animation as active.
void Xeno_LeftArmMovement_WaveUp(STRATEGYBLOCK *sbPtr,int rate)
{
	XENO_STATUS_BLOCK *xenoStatusPointer;

	LOCALASSERT(sbPtr);
	xenoStatusPointer = (XENO_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(xenoStatusPointer);

	/* Let's wave the left arm around. */
	if (xenoStatusPointer->leftarmtiltdir) {
		xenoStatusPointer->Left_Arm_Tilt+=(NormalFrameTime>>rate);
		if (xenoStatusPointer->Left_Arm_Tilt>-(XENO_HEADTILT_GIMBALL<<4)) {
			xenoStatusPointer->Left_Arm_Tilt=-(XENO_HEADTILT_GIMBALL<<4);
			xenoStatusPointer->leftarmtiltdir=0;
		} else {
			xenoStatusPointer->la_moving=1;
		}
	} else {
		xenoStatusPointer->Left_Arm_Tilt-=(NormalFrameTime>>rate);
		if (xenoStatusPointer->Left_Arm_Tilt<-(XENO_ARM_PITCH_GIMBALL<<4)) {
			xenoStatusPointer->Left_Arm_Tilt=-(XENO_ARM_PITCH_GIMBALL<<4);
			xenoStatusPointer->leftarmtiltdir=1;
		} else {
			xenoStatusPointer->la_moving=1;
		}
	}

	if (xenoStatusPointer->left_arm_tilt) {
		xenoStatusPointer->left_arm_tilt->Active=1;
	}

}

// Xeno_RightArmMovement_TrackLeftRight: Swings the right arm from side to side between its pan limits (XENO_RIGHTARM_CW_GIMBALL and XENO_RIGHTARM_ACW_GIMBALL), by NormalFrameTime shifted right by rate each frame. The arm is marked as moving and its pan animation as active.
void Xeno_RightArmMovement_TrackLeftRight(STRATEGYBLOCK *sbPtr,int rate)
{
	XENO_STATUS_BLOCK *xenoStatusPointer;

	LOCALASSERT(sbPtr);
	xenoStatusPointer = (XENO_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(xenoStatusPointer);

	/* Let's wave the Right arm around. */
	if (xenoStatusPointer->rightarmpandir) {
		xenoStatusPointer->Right_Arm_Pan+=(NormalFrameTime>>rate);
		if (xenoStatusPointer->Right_Arm_Pan>(XENO_RIGHTARM_ACW_GIMBALL<<4)) {
			xenoStatusPointer->Right_Arm_Pan=(XENO_RIGHTARM_ACW_GIMBALL<<4);
			xenoStatusPointer->rightarmpandir=0;
		} else {
			xenoStatusPointer->ra_moving=1;
		}
	} else {
		xenoStatusPointer->Right_Arm_Pan-=(NormalFrameTime>>rate);
		if (xenoStatusPointer->Right_Arm_Pan<-(XENO_RIGHTARM_CW_GIMBALL<<4)) {
			xenoStatusPointer->Right_Arm_Pan=-(XENO_RIGHTARM_CW_GIMBALL<<4);
			xenoStatusPointer->rightarmpandir=1;
		} else {
			xenoStatusPointer->ra_moving=1;
		}
	}

	if (xenoStatusPointer->right_arm_pan) {
		xenoStatusPointer->right_arm_pan->Active=1;
	}

}

// Xeno_RightArmMovement_TrackUpDown: Swings the right arm up and down between its tilt limits, by NormalFrameTime shifted right by rate each frame. The arm is marked as moving and its tilt animation as active.
void Xeno_RightArmMovement_TrackUpDown(STRATEGYBLOCK *sbPtr,int rate)
{
	XENO_STATUS_BLOCK *xenoStatusPointer;

	LOCALASSERT(sbPtr);
	xenoStatusPointer = (XENO_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(xenoStatusPointer);

	/* Let's wave the Right arm around. */
	if (xenoStatusPointer->rightarmtiltdir) {
		xenoStatusPointer->Right_Arm_Tilt+=(NormalFrameTime>>rate);
		if (xenoStatusPointer->Right_Arm_Tilt>(XENO_ARM_PITCH_GIMBALL<<4)) {
			xenoStatusPointer->Right_Arm_Tilt=(XENO_ARM_PITCH_GIMBALL<<4);
			xenoStatusPointer->rightarmtiltdir=0;
		} else {
			xenoStatusPointer->ra_moving=1;
		}
	} else {
		xenoStatusPointer->Right_Arm_Tilt-=(NormalFrameTime>>rate);
		if (xenoStatusPointer->Right_Arm_Tilt<-(XENO_ARM_PITCH_GIMBALL<<4)) {
			xenoStatusPointer->Right_Arm_Tilt=-(XENO_ARM_PITCH_GIMBALL<<4);
			xenoStatusPointer->rightarmtiltdir=1;
		} else {
			xenoStatusPointer->ra_moving=1;
		}
	}

	if (xenoStatusPointer->right_arm_tilt) {
		xenoStatusPointer->right_arm_tilt->Active=1;
	}

}

// Xeno_RightArmMovement_WaveUp: Waves the right arm up and down between the head tilt limit and the arm pitch limit (XENO_ARM_PITCH_GIMBALL), by NormalFrameTime shifted right by rate each frame. The arm is marked as moving and its tilt animation as active.
void Xeno_RightArmMovement_WaveUp(STRATEGYBLOCK *sbPtr,int rate)
{
	XENO_STATUS_BLOCK *xenoStatusPointer;

	LOCALASSERT(sbPtr);
	xenoStatusPointer = (XENO_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(xenoStatusPointer);

	/* Let's wave the Right arm around. */
	if (xenoStatusPointer->rightarmtiltdir) {
		xenoStatusPointer->Right_Arm_Tilt+=(NormalFrameTime>>rate);
		if (xenoStatusPointer->Right_Arm_Tilt>-(XENO_HEADTILT_GIMBALL<<4)) {
			xenoStatusPointer->Right_Arm_Tilt=-(XENO_HEADTILT_GIMBALL<<4);
			xenoStatusPointer->rightarmtiltdir=0;
		} else {
			xenoStatusPointer->ra_moving=1;
		}
	} else {
		xenoStatusPointer->Right_Arm_Tilt-=(NormalFrameTime>>rate);
		if (xenoStatusPointer->Right_Arm_Tilt<-(XENO_ARM_PITCH_GIMBALL<<4)) {
			xenoStatusPointer->Right_Arm_Tilt=-(XENO_ARM_PITCH_GIMBALL<<4);
			xenoStatusPointer->rightarmtiltdir=1;
		} else {
			xenoStatusPointer->ra_moving=1;
		}
	}

	if (xenoStatusPointer->right_arm_tilt) {
		xenoStatusPointer->right_arm_tilt->Active=1;
	}

}

// Xeno_TorsoMovement_TrackLeftRight: Twists the torso from side to side between its limits (XENO_TORSO_GIMBALL), by NormalFrameTime shifted right by rate each frame, and marks the torso as moving, and the right arm's tilt animation as active. Nothing calls it.
void Xeno_TorsoMovement_TrackLeftRight(STRATEGYBLOCK *sbPtr,int rate)
{
	XENO_STATUS_BLOCK *xenoStatusPointer;

	LOCALASSERT(sbPtr);
	xenoStatusPointer = (XENO_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(xenoStatusPointer);

	/* Let's twist the torso. */
	if (xenoStatusPointer->torsotwistdir) {
		xenoStatusPointer->Torso_Twist+=(NormalFrameTime>>rate);
		if (xenoStatusPointer->Torso_Twist>(XENO_TORSO_GIMBALL<<4)) {
			xenoStatusPointer->Torso_Twist=(XENO_TORSO_GIMBALL<<4);
			xenoStatusPointer->torsotwistdir=0;
		} else {
			xenoStatusPointer->torso_moving=1;
		}
	} else {
		xenoStatusPointer->Torso_Twist-=(NormalFrameTime>>rate);
		if (xenoStatusPointer->Torso_Twist<-(XENO_TORSO_GIMBALL<<4)) {
			xenoStatusPointer->Torso_Twist=-(XENO_TORSO_GIMBALL<<4);
			xenoStatusPointer->torsotwistdir=1;
		} else {
			xenoStatusPointer->torso_moving=1;
		}
	}

	if (xenoStatusPointer->right_arm_tilt) {
		xenoStatusPointer->right_arm_tilt->Active=1;
	}

}

// Xeno_HeadMovement_TrackToAngles: Turns the head's pan (counted from the torso's twist) and tilt towards in_anglex and in_angley, by NormalFrameTime shifted right by rate each frame, kept to the head's limits. It gives 1 once the head is on those angles or the head laser is on the target, else 0, and marks the head as still moving while it has not got there.
int Xeno_HeadMovement_TrackToAngles(STRATEGYBLOCK *sbPtr,int rate,int in_anglex,int in_angley)
{
	XENO_STATUS_BLOCK *xenoStatusPointer;
	int real_anglex,angley,online;

	LOCALASSERT(sbPtr);
	xenoStatusPointer = (XENO_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(xenoStatusPointer);

	/* Turn the head to face a certain way. */

	real_anglex=in_anglex-(xenoStatusPointer->Torso_Twist>>4);
	angley=in_angley;
	online=0;

	/* Now fix multiples. */
	while ((real_anglex>4095)||(real_anglex<0)) {
		if (real_anglex<0) {
			real_anglex+=4096;
		} else if (real_anglex>4095) {
			real_anglex-=4096;
		}
	}

	if (real_anglex>=3072) real_anglex-=4096;
	if (real_anglex>=2048) real_anglex=real_anglex-3072;
	if (real_anglex> 1024) real_anglex=2048-real_anglex;

	if (angley>=3072) angley-=4096;
	if (angley>=2048) angley=angley-3072;
	if (angley> 1024) angley=2048-angley;

	GLOBALASSERT((real_anglex<=1024)&&(real_anglex>=-1024));
	GLOBALASSERT((angley<=1024)&&(angley>=-1024));

	if (ShowXenoStats) {
		PrintDebuggingText("Target head angles: %d %d\n",real_anglex,angley);
	}

	real_anglex<<=4;
	angley<<=4;

	if (xenoStatusPointer->Head_Pan<real_anglex) {
		xenoStatusPointer->Head_Pan+=(NormalFrameTime>>rate);
		if (xenoStatusPointer->Head_Pan>(XENO_HEADPAN_GIMBALL<<4)) {
			xenoStatusPointer->Head_Pan=(XENO_HEADPAN_GIMBALL<<4);
		} else if (xenoStatusPointer->Head_Pan>real_anglex) {
			xenoStatusPointer->Head_Pan=real_anglex;
			online++;
		}
	} else if (xenoStatusPointer->Head_Pan>real_anglex) {
		xenoStatusPointer->Head_Pan-=(NormalFrameTime>>rate);
		if (xenoStatusPointer->Head_Pan<-(XENO_HEADPAN_GIMBALL<<4)) {
			xenoStatusPointer->Head_Pan=-(XENO_HEADPAN_GIMBALL<<4);
		} else if (xenoStatusPointer->Head_Pan<real_anglex) {
			xenoStatusPointer->Head_Pan=real_anglex;
			online++;
		}
	} else {
		online++;
	}

	if (xenoStatusPointer->head_pan) {
		xenoStatusPointer->head_pan->Active=1;
	}

	/* Now y. */
	angley=-angley;
	/* Oops. */

	if (xenoStatusPointer->Head_Tilt<angley) {
		xenoStatusPointer->Head_Tilt+=(NormalFrameTime>>rate);
		if (xenoStatusPointer->Head_Tilt>(XENO_HEADTILT_GIMBALL<<4)) {
			xenoStatusPointer->Head_Tilt=(XENO_HEADTILT_GIMBALL<<4);
		} else if (xenoStatusPointer->Head_Tilt>angley) {
			xenoStatusPointer->Head_Tilt=angley;
			online++;
		}
	} else if (xenoStatusPointer->Head_Tilt>angley) {
		xenoStatusPointer->Head_Tilt-=(NormalFrameTime>>rate);
		if (xenoStatusPointer->Head_Tilt<-(XENO_HEADTILT_GIMBALL<<4)) {
			xenoStatusPointer->Head_Tilt=-(XENO_HEADTILT_GIMBALL<<4);
		} else if (xenoStatusPointer->Head_Tilt<angley) {
			xenoStatusPointer->Head_Tilt=angley;
			online++;
		}
	} else {
		online++;
	}

	if (xenoStatusPointer->head_tilt) {
		xenoStatusPointer->head_tilt->Active=1;
	}

	if (online<=1) {
		/* Still moving! */
		xenoStatusPointer->head_moving=1;
	}

	if (xenoStatusPointer->HeadLaserOnTarget) {
		online=2;
	}

	if (online>1) {
		return(1);
	} else {
		return(0);
	}
}

// Xeno_TorsoMovement_TrackToAngle: Turns the torso's twist towards in_anglex, by NormalFrameTime shifted right by rate each frame, kept to the torso's limit (XENO_TORSO_GIMBALL).
void Xeno_TorsoMovement_TrackToAngle(STRATEGYBLOCK *sbPtr,int rate,int in_anglex)
{
	XENO_STATUS_BLOCK *xenoStatusPointer;
	int anglex;

	LOCALASSERT(sbPtr);
	xenoStatusPointer = (XENO_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(xenoStatusPointer);

	/* Turn the torso to face a certain way. No angley here. */

	anglex=in_anglex;

	if (anglex>=3072) anglex-=4096;
	if (anglex>=2048) anglex=anglex-3072;
	if (anglex> 1024) anglex=2048-anglex;

	anglex<<=4;

	if (xenoStatusPointer->Torso_Twist<anglex) {
		xenoStatusPointer->Torso_Twist+=(NormalFrameTime>>rate);
		if (xenoStatusPointer->Torso_Twist>(XENO_TORSO_GIMBALL<<4)) {
			xenoStatusPointer->Torso_Twist=(XENO_TORSO_GIMBALL<<4);
		} else if (xenoStatusPointer->Torso_Twist>anglex) {
			xenoStatusPointer->Torso_Twist=anglex;
		} else {
			xenoStatusPointer->torso_moving=1;
		}
	} else if (xenoStatusPointer->Torso_Twist>anglex) {
		xenoStatusPointer->Torso_Twist-=(NormalFrameTime>>rate);
		if (xenoStatusPointer->Torso_Twist<-(XENO_TORSO_GIMBALL<<4)) {
			xenoStatusPointer->Torso_Twist=-(XENO_TORSO_GIMBALL<<4);
		} else if (xenoStatusPointer->Torso_Twist<anglex) {
			xenoStatusPointer->Torso_Twist=anglex;
		} else {
			xenoStatusPointer->torso_moving=1;
		}
	}

	if (xenoStatusPointer->torso_twist) {
		xenoStatusPointer->torso_twist->Active=1;
	}

}

// Xeno_TorsoMovement_Centre: Brings the torso's twist back to the middle, by NormalFrameTime shifted right by rate each frame.
void Xeno_TorsoMovement_Centre(STRATEGYBLOCK *sbPtr,int rate)
{
	XENO_STATUS_BLOCK *xenoStatusPointer;

	LOCALASSERT(sbPtr);
	xenoStatusPointer = (XENO_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(xenoStatusPointer);

	/* Turn the torso to face a certain way. No angley here. */

	if (xenoStatusPointer->Torso_Twist<0) {
		xenoStatusPointer->Torso_Twist+=(NormalFrameTime>>rate);
		if (xenoStatusPointer->Torso_Twist>(XENO_TORSO_GIMBALL<<4)) {
			xenoStatusPointer->Torso_Twist=(XENO_TORSO_GIMBALL<<4);
		} else if (xenoStatusPointer->Torso_Twist>0) {
			xenoStatusPointer->Torso_Twist=0;
		} else {
			xenoStatusPointer->torso_moving=1;
		}
	} else if (xenoStatusPointer->Torso_Twist>0) {
		xenoStatusPointer->Torso_Twist-=(NormalFrameTime>>rate);
		if (xenoStatusPointer->Torso_Twist<-(XENO_TORSO_GIMBALL<<4)) {
			xenoStatusPointer->Torso_Twist=-(XENO_TORSO_GIMBALL<<4);
		} else if (xenoStatusPointer->Torso_Twist<0) {
			xenoStatusPointer->Torso_Twist=0;
		} else {
			xenoStatusPointer->torso_moving=1;
		}
	}

	if (xenoStatusPointer->torso_twist) {
		xenoStatusPointer->torso_twist->Active=1;
	}

}

// Xeno_LeftArmMovement_TrackToAngles: Turns the left arm's pan (counted from the torso's twist) and tilt towards in_anglex and in_angley, by NormalFrameTime shifted right by rate each frame, kept to the arm's limits. It gives 1 once the arm is on those angles or its laser is on the target, and then the arm fires if there is a target; else 0.
int Xeno_LeftArmMovement_TrackToAngles(STRATEGYBLOCK *sbPtr,int rate,int in_anglex,int in_angley)
{
	XENO_STATUS_BLOCK *xenoStatusPointer;
	int real_anglex,angley,online;

	LOCALASSERT(sbPtr);
	xenoStatusPointer = (XENO_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(xenoStatusPointer);

	/* Aim the Left Arm at a point. */

	real_anglex=in_anglex-(xenoStatusPointer->Torso_Twist>>4);
	angley=in_angley;
	online=0;

	/* Now fix multiples. */
	while ((real_anglex>4095)||(real_anglex<0)) {
		if (real_anglex<0) {
			real_anglex+=4096;
		} else if (real_anglex>4095) {
			real_anglex-=4096;
		}
	}

	if (real_anglex>=3072) real_anglex-=4096;
	if (real_anglex>=2048) real_anglex=real_anglex-3072;
	if (real_anglex> 1024) real_anglex=2048-real_anglex;

	if (angley>=3072) angley-=4096;
	if (angley>=2048) angley=angley-3072;
	if (angley> 1024) angley=2048-angley;

	real_anglex<<=4;
	angley<<=4;

	if (xenoStatusPointer->Left_Arm_Pan<real_anglex) {
		xenoStatusPointer->Left_Arm_Pan+=(NormalFrameTime>>rate);
		if (xenoStatusPointer->Left_Arm_Pan>(XENO_LEFTARM_ACW_GIMBALL<<4)) {
			xenoStatusPointer->Left_Arm_Pan=(XENO_LEFTARM_ACW_GIMBALL<<4);
		} else if (xenoStatusPointer->Left_Arm_Pan>real_anglex) {
			xenoStatusPointer->Left_Arm_Pan=real_anglex;
			online++;
		}
	} else if (xenoStatusPointer->Left_Arm_Pan>real_anglex) {
		xenoStatusPointer->Left_Arm_Pan-=(NormalFrameTime>>rate);
		if (xenoStatusPointer->Left_Arm_Pan<-(XENO_LEFTARM_CW_GIMBALL<<4)) {
			xenoStatusPointer->Left_Arm_Pan=-(XENO_LEFTARM_CW_GIMBALL<<4);
		} else if (xenoStatusPointer->Left_Arm_Pan<real_anglex) {
			xenoStatusPointer->Left_Arm_Pan=real_anglex;
			online++;
		}
	} else {
		online++;
	}

	if (xenoStatusPointer->left_arm_pan) {
		xenoStatusPointer->left_arm_pan->Active=1;
	}

	/* Now y. */
	angley=-angley;
	/* Oops. */

	if (xenoStatusPointer->Left_Arm_Tilt<angley) {
		xenoStatusPointer->Left_Arm_Tilt+=(NormalFrameTime>>rate);
		if (xenoStatusPointer->Left_Arm_Tilt>(XENO_ARM_PITCH_GIMBALL<<4)) {
			xenoStatusPointer->Left_Arm_Tilt=(XENO_ARM_PITCH_GIMBALL<<4);
		} else if (xenoStatusPointer->Left_Arm_Tilt>angley) {
			xenoStatusPointer->Left_Arm_Tilt=angley;
			online++;
		}
	} else if (xenoStatusPointer->Left_Arm_Tilt>angley) {
		xenoStatusPointer->Left_Arm_Tilt-=(NormalFrameTime>>rate);
		if (xenoStatusPointer->Left_Arm_Tilt<-(XENO_ARM_PITCH_GIMBALL<<4)) {
			xenoStatusPointer->Left_Arm_Tilt=-(XENO_ARM_PITCH_GIMBALL<<4);
		} else if (xenoStatusPointer->Left_Arm_Tilt<angley) {
			xenoStatusPointer->Left_Arm_Tilt=angley;
			online++;
		}
	} else {
		online++;
	}

	if (xenoStatusPointer->left_arm_tilt) {
		xenoStatusPointer->left_arm_tilt->Active=1;
	}

	if (online<=1) {
		/* Still going! */
		xenoStatusPointer->la_moving=1;
	}

	if (xenoStatusPointer->HeadLaserOnTarget) {
		xenoStatusPointer->UseLALaser=1;
	}

	if (xenoStatusPointer->LALaserOnTarget) {
		online=2;
	}

	if (online>1) {
		if (xenoStatusPointer->Target) {
			/* What the heck! */
			xenoStatusPointer->FiringLeft=1;
		}
		return(1);
	} else {
		return(0);
	}

}

// Xeno_LeftArmMovement_Centre: Brings the left arm's pan and tilt back to the middle, by NormalFrameTime shifted right by rate each frame.
void Xeno_LeftArmMovement_Centre(STRATEGYBLOCK *sbPtr,int rate)
{
	XENO_STATUS_BLOCK *xenoStatusPointer;

	LOCALASSERT(sbPtr);
	xenoStatusPointer = (XENO_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(xenoStatusPointer);

	/* Centre the Left Arm. */

	if (xenoStatusPointer->Left_Arm_Pan<0) {
		xenoStatusPointer->Left_Arm_Pan+=(NormalFrameTime>>rate);
		if (xenoStatusPointer->Left_Arm_Pan>(XENO_LEFTARM_ACW_GIMBALL<<4)) {
			xenoStatusPointer->Left_Arm_Pan=(XENO_LEFTARM_ACW_GIMBALL<<4);
		} else if (xenoStatusPointer->Left_Arm_Pan>0) {
			xenoStatusPointer->Left_Arm_Pan=0;
		} else {
			xenoStatusPointer->la_moving=1;
		}
	} else if (xenoStatusPointer->Left_Arm_Pan>0) {
		xenoStatusPointer->Left_Arm_Pan-=(NormalFrameTime>>rate);
		if (xenoStatusPointer->Left_Arm_Pan<-(XENO_LEFTARM_CW_GIMBALL<<4)) {
			xenoStatusPointer->Left_Arm_Pan=-(XENO_LEFTARM_CW_GIMBALL<<4);
		} else if (xenoStatusPointer->Left_Arm_Pan<0) {
			xenoStatusPointer->Left_Arm_Pan=0;
		} else {
			xenoStatusPointer->la_moving=1;
		}
	}

	if (xenoStatusPointer->left_arm_pan) {
		xenoStatusPointer->left_arm_pan->Active=1;
	}

	/* Now y. */

	if (xenoStatusPointer->Left_Arm_Tilt<0) {
		xenoStatusPointer->Left_Arm_Tilt+=(NormalFrameTime>>rate);
		if (xenoStatusPointer->Left_Arm_Tilt>(XENO_ARM_PITCH_GIMBALL<<4)) {
			xenoStatusPointer->Left_Arm_Tilt=(XENO_ARM_PITCH_GIMBALL<<4);
		} else if (xenoStatusPointer->Left_Arm_Tilt>0) {
			xenoStatusPointer->Left_Arm_Tilt=0;
		} else {
			xenoStatusPointer->la_moving=1;
		}
	} else if (xenoStatusPointer->Left_Arm_Tilt>0) {
		xenoStatusPointer->Left_Arm_Tilt-=(NormalFrameTime>>rate);
		if (xenoStatusPointer->Left_Arm_Tilt<-(XENO_ARM_PITCH_GIMBALL<<4)) {
			xenoStatusPointer->Left_Arm_Tilt=-(XENO_ARM_PITCH_GIMBALL<<4);
		} else if (xenoStatusPointer->Left_Arm_Tilt<0) {
			xenoStatusPointer->Left_Arm_Tilt=0;
		} else {
			xenoStatusPointer->la_moving=1;
		}
	}

	if (xenoStatusPointer->left_arm_tilt) {
		xenoStatusPointer->left_arm_tilt->Active=1;
	}

	return;

}

// Xeno_RightArmMovement_TrackToAngles: Turns the right arm's pan (counted from the torso's twist) and tilt towards in_anglex and in_angley, by NormalFrameTime shifted right by rate each frame, kept to the arm's limits. It gives 1 once the arm is on those angles or its laser is on the target, and then the arm fires if there is a target; else 0.
int Xeno_RightArmMovement_TrackToAngles(STRATEGYBLOCK *sbPtr,int rate,int in_anglex,int in_angley)
{
	XENO_STATUS_BLOCK *xenoStatusPointer;
	int real_anglex,angley,online;

	LOCALASSERT(sbPtr);
	xenoStatusPointer = (XENO_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(xenoStatusPointer);

	/* Aim the Right Arm at a point. */

	real_anglex=in_anglex-(xenoStatusPointer->Torso_Twist>>4)+RATweak;
	angley=in_angley;
	online=0;

	/* Now fix multiples. */
	while ((real_anglex>4095)||(real_anglex<0)) {
		if (real_anglex<0) {
			real_anglex+=4096;
		} else if (real_anglex>4095) {
			real_anglex-=4096;
		}
	}

	if (real_anglex>=3072) real_anglex-=4096;
	if (real_anglex>=2048) real_anglex=real_anglex-3072;
	if (real_anglex> 1024) real_anglex=2048-real_anglex;

	if (angley>=3072) angley-=4096;
	if (angley>=2048) angley=angley-3072;
	if (angley> 1024) angley=2048-angley;

	real_anglex<<=4;
	angley<<=4;

	if (xenoStatusPointer->Right_Arm_Pan<real_anglex) {
		xenoStatusPointer->Right_Arm_Pan+=(NormalFrameTime>>rate);
		if (xenoStatusPointer->Right_Arm_Pan>(XENO_RIGHTARM_ACW_GIMBALL<<4)) {
			xenoStatusPointer->Right_Arm_Pan=(XENO_RIGHTARM_ACW_GIMBALL<<4);
		} else if (xenoStatusPointer->Right_Arm_Pan>real_anglex) {
			xenoStatusPointer->Right_Arm_Pan=real_anglex;
			online++;
		}
	} else if (xenoStatusPointer->Right_Arm_Pan>real_anglex) {
		xenoStatusPointer->Right_Arm_Pan-=(NormalFrameTime>>rate);
		if (xenoStatusPointer->Right_Arm_Pan<-(XENO_RIGHTARM_CW_GIMBALL<<4)) {
			xenoStatusPointer->Right_Arm_Pan=-(XENO_RIGHTARM_CW_GIMBALL<<4);
		} else if (xenoStatusPointer->Right_Arm_Pan<real_anglex) {
			xenoStatusPointer->Right_Arm_Pan=real_anglex;
			online++;
		}
	} else {
		online++;
	}

	if (xenoStatusPointer->right_arm_pan) {
		xenoStatusPointer->right_arm_pan->Active=1;
	}

	/* Now y. */
	angley=-angley;
	/* Oops. */

	if (xenoStatusPointer->Right_Arm_Tilt<angley) {
		xenoStatusPointer->Right_Arm_Tilt+=(NormalFrameTime>>rate);
		if (xenoStatusPointer->Right_Arm_Tilt>(XENO_ARM_PITCH_GIMBALL<<4)) {
			xenoStatusPointer->Right_Arm_Tilt=(XENO_ARM_PITCH_GIMBALL<<4);
		} else if (xenoStatusPointer->Right_Arm_Tilt>angley) {
			xenoStatusPointer->Right_Arm_Tilt=angley;
			online++;
		}
	} else if (xenoStatusPointer->Right_Arm_Tilt>angley) {
		xenoStatusPointer->Right_Arm_Tilt-=(NormalFrameTime>>rate);
		if (xenoStatusPointer->Right_Arm_Tilt<-(XENO_ARM_PITCH_GIMBALL<<4)) {
			xenoStatusPointer->Right_Arm_Tilt=-(XENO_ARM_PITCH_GIMBALL<<4);
		} else if (xenoStatusPointer->Right_Arm_Tilt<angley) {
			xenoStatusPointer->Right_Arm_Tilt=angley;
			online++;
		}
	} else {
		online++;
	}

	if (xenoStatusPointer->right_arm_tilt) {
		xenoStatusPointer->right_arm_tilt->Active=1;
	}

	if (online<=1) {
		/* Still moving! */
		xenoStatusPointer->ra_moving=1;
	}

	if (xenoStatusPointer->HeadLaserOnTarget) {
		xenoStatusPointer->UseRALaser=1;
	}

	if (xenoStatusPointer->RALaserOnTarget) {
		online=2;
	}

	if (online>1) {
		if (xenoStatusPointer->Target) {
			/* What the heck! */
			xenoStatusPointer->FiringRight=1;
		}
		return(1);
	} else {
		return(0);
	}

}

// Xeno_RightArmMovement_Centre: Brings the right arm's pan and tilt back to the middle, by NormalFrameTime shifted right by rate each frame.
void Xeno_RightArmMovement_Centre(STRATEGYBLOCK *sbPtr,int rate)
{
	XENO_STATUS_BLOCK *xenoStatusPointer;

	LOCALASSERT(sbPtr);
	xenoStatusPointer = (XENO_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(xenoStatusPointer);

	/* Centre the Right Arm. */

	if (xenoStatusPointer->Right_Arm_Pan<0) {
		xenoStatusPointer->Right_Arm_Pan+=(NormalFrameTime>>rate);
		if (xenoStatusPointer->Right_Arm_Pan>(XENO_RIGHTARM_ACW_GIMBALL<<4)) {
			xenoStatusPointer->Right_Arm_Pan=(XENO_RIGHTARM_ACW_GIMBALL<<4);
		} else if (xenoStatusPointer->Right_Arm_Pan>0) {
			xenoStatusPointer->Right_Arm_Pan=0;
		} else {
			xenoStatusPointer->ra_moving=1;
		}
	} else if (xenoStatusPointer->Right_Arm_Pan>0) {
		xenoStatusPointer->Right_Arm_Pan-=(NormalFrameTime>>rate);
		if (xenoStatusPointer->Right_Arm_Pan<-(XENO_RIGHTARM_CW_GIMBALL<<4)) {
			xenoStatusPointer->Right_Arm_Pan=-(XENO_RIGHTARM_CW_GIMBALL<<4);
		} else if (xenoStatusPointer->Right_Arm_Pan<0) {
			xenoStatusPointer->Right_Arm_Pan=0;
		} else {
			xenoStatusPointer->ra_moving=1;
		}
	}

	if (xenoStatusPointer->right_arm_pan) {
		xenoStatusPointer->right_arm_pan->Active=1;
	}

	/* Now y. */

	if (xenoStatusPointer->Right_Arm_Tilt<0) {
		xenoStatusPointer->Right_Arm_Tilt+=(NormalFrameTime>>rate);
		if (xenoStatusPointer->Right_Arm_Tilt>(XENO_ARM_PITCH_GIMBALL<<4)) {
			xenoStatusPointer->Right_Arm_Tilt=(XENO_ARM_PITCH_GIMBALL<<4);
		} else if (xenoStatusPointer->Right_Arm_Tilt>0) {
			xenoStatusPointer->Right_Arm_Tilt=0;
		} else {
			xenoStatusPointer->ra_moving=1;
		}
	} else if (xenoStatusPointer->Right_Arm_Tilt>0) {
		xenoStatusPointer->Right_Arm_Tilt-=(NormalFrameTime>>rate);
		if (xenoStatusPointer->Right_Arm_Tilt<-(XENO_ARM_PITCH_GIMBALL<<4)) {
			xenoStatusPointer->Right_Arm_Tilt=-(XENO_ARM_PITCH_GIMBALL<<4);
		} else if (xenoStatusPointer->Right_Arm_Tilt<0) {
			xenoStatusPointer->Right_Arm_Tilt=0;
		} else {
			xenoStatusPointer->ra_moving=1;
		}
	}

	if (xenoStatusPointer->right_arm_tilt) {
		xenoStatusPointer->right_arm_tilt->Active=1;
	}

	return;

}

// XenoActivation_FrustumReject: Whether a target is inside the xenoborg's cone for waking up: 90 degrees across and 90 degrees up and down in front of it, given the offset to the target in the xenoborg's own directions.
int XenoActivation_FrustumReject(VECTORCH *localOffset) {

	if ( (localOffset->vz <0)
		&& (localOffset->vz <  localOffset->vx)
		&& (localOffset->vz < -localOffset->vx)
		&& (localOffset->vz <  localOffset->vy)
		&& (localOffset->vz < -localOffset->vy) ) {

		/* 90 horizontal, 90 vertical. */
		return(1);
	} else {
		return(0);
	}

}

// XenoSight_FrustumReject: Whether a target is inside a xenoborg's cone of view, given the offset to the target in its own directions: everything on its front side (180 by 180 degrees); and everything else when it has a target or has been shot this frame.
int XenoSight_FrustumReject(STRATEGYBLOCK *sbPtr,VECTORCH *localOffset) {

	XENO_STATUS_BLOCK *xenoStatusPointer;

	LOCALASSERT(sbPtr);
	xenoStatusPointer = (XENO_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(xenoStatusPointer);

	if ( (localOffset->vx>0) ) {
		/* 180 horizontal, 180 vertical. */
		return(1);
	} else {
		if ((xenoStatusPointer->Target)||(xenoStatusPointer->ShotThisFrame)) {
			return(1);
		} else {
			return(0);
		}
	}

}

// Xeno_UpdateTargetTrackPos: Records where the target is now (its targeting point) in targetTrackPos; with no target it leaves it.
void Xeno_UpdateTargetTrackPos(STRATEGYBLOCK *sbPtr) {

	XENO_STATUS_BLOCK *xenoStatusPointer;

	LOCALASSERT(sbPtr);
	xenoStatusPointer = (XENO_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(xenoStatusPointer);

	if (xenoStatusPointer->Target==NULL) {
		xenoStatusPointer->targetTrackPos.vx=0;
		xenoStatusPointer->targetTrackPos.vy=0;
		xenoStatusPointer->targetTrackPos.vz=0;
		return;
	}

	GetTargetingPointOfObject_Far(xenoStatusPointer->Target,&xenoStatusPointer->targetTrackPos);

}

// ProcessFarXenoborgTargetModule: Acts on how the xenoborg can get into targetModule (GetTargetAIModuleStatus): it moves into a normal room, an air duct or an open door (LocateFarNPCInAIModule), opens a closed proximity door by triggering it, and does nothing for a lift teleporter, a closed lift door, a closed security door or no entry point.
static void ProcessFarXenoborgTargetModule(STRATEGYBLOCK *sbPtr, AIMODULE* targetModule)
{
	NPC_TARGETMODULESTATUS targetStatus;
	XENO_STATUS_BLOCK *xenoStatusPointer;

	LOCALASSERT(sbPtr);
	LOCALASSERT(targetModule);
	xenoStatusPointer = (XENO_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(xenoStatusPointer);

	targetStatus = GetTargetAIModuleStatus(sbPtr, targetModule, 0);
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
			((PROXDOOR_BEHAV_BLOCK *)renderModule->m_sbptr->SBdataptr)->alienTrigger = 1;
			break;
		}
		case(NPCTM_LiftDoorOpen):
		{
			/* do nothing - can't use lifts	*/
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

// Execute_Xeno_ActiveWait_Far: Runs a xenoborg out of sight that is waiting, powered up: with no target it returns to its place when it is away from it, and powers down after UpTime; with a target it cannot see it follows or returns; one that it can see makes it turn to face it.
void Execute_Xeno_ActiveWait_Far(STRATEGYBLOCK *sbPtr)
{
	XENO_STATUS_BLOCK *xenoStatusPointer;
	int anglex,angley,correctlyOrientated;

	LOCALASSERT(sbPtr);
	xenoStatusPointer = (XENO_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(xenoStatusPointer);

	/* What to do?  Do we have a target? */

	if (ShowXenoStats) {
		PrintDebuggingText("In ActiveWait Far.\n");
	}

	EnforceXenoborgShapeAnimSequence_Core(sbPtr,HMSQT_Xenoborg,XBSS_Powered_Up_Standard,ONE_FIXED,(ONE_FIXED>>2));

	if (xenoStatusPointer->Target==NULL) {
		#if FAR_XENO_ACTIVITY
		/* Let's wave the head around. */
		Xeno_TorsoMovement_Centre(sbPtr,XENO_TORSO_TWIST_RATE);
		Xeno_LeftArmMovement_Centre(sbPtr,XENO_ARM_LOCK_RATE);
		Xeno_RightArmMovement_Centre(sbPtr,XENO_ARM_LOCK_RATE);
		Xeno_HeadMovement_ScanLeftRight(sbPtr,XENO_HEAD_SCAN_RATE);
		Xeno_HeadMovement_ScanUpDown(sbPtr,XENO_HEAD_SCAN_RATE+2);
		#endif

		if (sbPtr->containingModule->m_aimodule!=xenoStatusPointer->my_module) {
			Xeno_Enter_Returning_State(sbPtr);
			return;
		}

		xenoStatusPointer->stateTimer+=NormalFrameTime;
		if (xenoStatusPointer->stateTimer>xenoStatusPointer->UpTime) {
			Xeno_Enter_PowerDown_State(sbPtr);
		}

		/* Are we at home? */
		if (sbPtr->containingModule->m_aimodule!=xenoStatusPointer->my_module) {
			Xeno_Enter_Returning_State(sbPtr);
			return;
		}
		/* Are we facing the right way? */

		correctlyOrientated = NPCOrientateToVector(sbPtr, &xenoStatusPointer->my_orientdir_therin,ONE_FIXED,NULL);

		if (!correctlyOrientated) {

			SECTION_DATA *master_section;

			master_section=GetThisSectionData(xenoStatusPointer->HModelController.section_data,"pelvis presley");
			GLOBALASSERT(master_section);

			Xenoborg_GetRelativeAngles(sbPtr,&anglex,&angley,&master_section->World_Offset);

			if (anglex>0) {
				EnforceXenoborgShapeAnimSequence_Core(sbPtr,HMSQT_Xenoborg,XBSS_Turn_Right,XENO_TURNING_ANIM_SPEED,(ONE_FIXED>>2));
			} else {
				EnforceXenoborgShapeAnimSequence_Core(sbPtr,HMSQT_Xenoborg,XBSS_Turn_Left,XENO_TURNING_ANIM_SPEED,(ONE_FIXED>>2));
			}
			#if FAR_XENO_ACTIVITY
			if (xenoStatusPointer->soundHandle1==SOUND_NOACTIVEINDEX) {
				Sound_Play(SID_LOADMOVE,"del",&sbPtr->DynPtr->Position,&xenoStatusPointer->soundHandle1);
			}
			#endif
		} else {

			/* Otherwise just wait? */
			if (xenoStatusPointer->soundHandle1!=SOUND_NOACTIVEINDEX) {
				/* Well, it shouldn't be! */
				Sound_Stop(xenoStatusPointer->soundHandle1);
			}
			EnforceXenoborgShapeAnimSequence_Core(sbPtr,HMSQT_Xenoborg,XBSS_Powered_Up_Standard,ONE_FIXED,(ONE_FIXED>>2));
			xenoStatusPointer->stateTimer+=NormalFrameTime;
			if (xenoStatusPointer->stateTimer>xenoStatusPointer->UpTime) {
				Xeno_Enter_PowerDown_State(sbPtr);
			}
		}
		return;
	}

	GLOBALASSERT(xenoStatusPointer->Target);
	/* Now we have a target.  Can we see it? */
	if (xenoStatusPointer->targetSightTest==0) {
		/* Can't see them.  Are we out of range? */
		if (GetNextModuleForLink(sbPtr->containingModule->m_aimodule,
			xenoStatusPointer->my_module,(xenoStatusPointer->module_range)-1,0)==NULL) {
			Xeno_Enter_Returning_State(sbPtr);
		} else {
			Xeno_Enter_Following_State(sbPtr);
		}
		return;
	}

	#if FAR_XENO_ACTIVITY
	Xeno_TurnAndTarget(sbPtr,&anglex,&angley);

	if ((anglex>(((XENO_HEADPAN_GIMBALL)*7)/8))
		||(anglex<-(((XENO_HEADPAN_GIMBALL)*7)/8))) {

		Xeno_Enter_TurnToFace_State(sbPtr);

	}
	#endif

	if (ShowXenoStats) {
		PrintDebuggingText("Targets in module....\n");
	}

}

// Execute_Xeno_TurnToFace_Far: Runs a xenoborg out of sight that is turning to face its target: with no target it goes back to waiting; otherwise it turns quickly, and goes back to waiting when it faces it.
void Execute_Xeno_TurnToFace_Far(STRATEGYBLOCK *sbPtr)
{
	XENO_STATUS_BLOCK *xenoStatusPointer;
	int correctlyOrientated;
	int anglex,angley;

	LOCALASSERT(sbPtr);
	xenoStatusPointer = (XENO_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(xenoStatusPointer);

	/* Do we have a target? */

	if (ShowXenoStats) {
		PrintDebuggingText("In Turn To Face Far.\n");
	}

	if (xenoStatusPointer->Target==NULL) {
		Xeno_Enter_ActiveWait_State(sbPtr);
		/* Otherwise just wait? */
		return;
	}

	/* Now we have a target. */
	GLOBALASSERT(xenoStatusPointer->Target);

	/* Set up animation... Which Way? */
	{
		SECTION_DATA *master_section;
		VECTORCH orientationDirn;

		master_section=GetThisSectionData(xenoStatusPointer->HModelController.section_data,"pelvis presley");
		GLOBALASSERT(master_section);

		Xenoborg_GetRelativeAngles(sbPtr,&anglex,&angley,&master_section->World_Offset);

		if (anglex<2048) {
			EnforceXenoborgShapeAnimSequence_Core(sbPtr,HMSQT_Xenoborg,XBSS_Turn_Right,XENO_TURNING_ANIM_SPEED,(ONE_FIXED>>2));
		} else {
			EnforceXenoborgShapeAnimSequence_Core(sbPtr,HMSQT_Xenoborg,XBSS_Turn_Left,XENO_TURNING_ANIM_SPEED,(ONE_FIXED>>2));
		}

		/* Then turn to face it, of course. */

		orientationDirn.vx = xenoStatusPointer->targetTrackPos.vx - sbPtr->DynPtr->Position.vx;
		orientationDirn.vy = 0;
		orientationDirn.vz = xenoStatusPointer->targetTrackPos.vz - sbPtr->DynPtr->Position.vz;
		correctlyOrientated = NPCOrientateToVector(sbPtr, &orientationDirn,ONE_FIXED,NULL);
		/* Spin FAST. */
	}

	#if FAR_XENO_ACTIVITY
	Xeno_TurnAndTarget(sbPtr,&anglex,&angley);
	#endif

	if (correctlyOrientated) {
		Xeno_Enter_ActiveWait_State(sbPtr);
	}

}

// Execute_Xeno_Follow_Far: Runs a xenoborg out of sight that is following a target it cannot see: with no target it returns to its place; when its far timer has run out it picks the module to move to and moves there (ProcessFarXenoborgTargetModule), or waits or returns when the target is out of range; when it sees it again it waits or turns to face it.
void Execute_Xeno_Follow_Far(STRATEGYBLOCK *sbPtr)
{
	XENO_STATUS_BLOCK *xenoStatusPointer;

#if FAR_XENO_ACTIVITY
        int anglex,angley;
#endif

	LOCALASSERT(sbPtr);
	xenoStatusPointer = (XENO_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(xenoStatusPointer);

	/* In theory, we're following the target, and can't see it. */

	if (ShowXenoStats) {
		PrintDebuggingText("In Follow Far.\n");
	}

	if (xenoStatusPointer->Target==NULL) {
		/* Let's wave the head around. */
		#if FAR_XENO_ACTIVITY
		Xeno_HeadMovement_ScanLeftRight(sbPtr,XENO_HEAD_SCAN_RATE);
		Xeno_HeadMovement_ScanUpDown(sbPtr,XENO_HEAD_SCAN_RATE+2);
		#endif
		/* And return to my module. */
		Xeno_Enter_Returning_State(sbPtr);
		return;
	}

	/* Increment the Far state timer */
	xenoStatusPointer->stateTimer += NormalFrameTime;
	/* check if far state timer has timed-out. If so, it is time
	to do something. Otherwise just return. */
	if(xenoStatusPointer->stateTimer < XENO_FAR_MOVE_TIME) {
		#if FAR_XENO_ACTIVITY
		Xeno_TurnAndTarget(sbPtr,&anglex,&angley);
		#endif
		return;
	}

	GLOBALASSERT(xenoStatusPointer->Target);
	/* Now we know have a target.  Can we see it yet? */

	if (xenoStatusPointer->targetSightTest==0) {

		AIMODULE *targetModule;

		/* Can't see them.  Never mind.  Go to the next module? */
		if (xenoStatusPointer->Target->containingModule==NULL) {
			/* Fall through for now. */
			targetModule=NULL;
		} else if (GetNextModuleForLink(sbPtr->containingModule->m_aimodule,
			xenoStatusPointer->my_module,(xenoStatusPointer->module_range)-1,0)==NULL) {
			/* Too Far! */
			Xeno_Enter_ActiveWait_State(sbPtr);
			return;
		} else {
			/* Still in range: keep going. */
			targetModule=GetNextModuleForLink(sbPtr->containingModule->m_aimodule,
				xenoStatusPointer->Target->containingModule->m_aimodule,xenoStatusPointer->module_range,0);

		}

		if (targetModule==NULL) {
			/* They're way away. */
			Xeno_Enter_Returning_State(sbPtr);
			return;
		}

		if (targetModule!=xenoStatusPointer->Target->containingModule->m_aimodule) {

			GLOBALASSERT(targetModule);
			ProcessFarXenoborgTargetModule(sbPtr,targetModule);

		} else {
			/* In our target's module! */

			Xeno_Enter_ActiveWait_State(sbPtr);

		}

	} else {
		/* Re-aquired! */
		Xeno_Enter_ActiveWait_State(sbPtr);
		return;
	}

	xenoStatusPointer->stateTimer=0;

	#if 0
	EnforceXenoborgShapeAnimSequence_Core(sbPtr,HMSQT_Xenoborg,XBSS_Walking,XENO_WALKING_ANIM_SPEED,(ONE_FIXED>>2));
	#else
	XenoborgHandleMovingAnimation(sbPtr);
	#endif

	#if FAR_XENO_ACTIVITY
	if (xenoStatusPointer->targetSightTest==0) {
		Xeno_TorsoMovement_Centre(sbPtr,XENO_TORSO_TWIST_RATE);
		Xeno_LeftArmMovement_Centre(sbPtr,XENO_ARM_LOCK_RATE);
		Xeno_RightArmMovement_Centre(sbPtr,XENO_ARM_LOCK_RATE);
		Xeno_HeadMovement_ScanLeftRight(sbPtr,XENO_HEAD_SCAN_RATE);
	} else {
		Xeno_TurnAndTarget(sbPtr,&anglex,&angley);
	}
	#endif

}

// Execute_Xeno_Return_Far: Runs a xenoborg out of sight that is going back to its own place: it goes to waiting as soon as it sees a target; otherwise it moves to the next module towards its own (ProcessFarXenoborgTargetModule) and, in its own module, to its spot.
void Execute_Xeno_Return_Far(STRATEGYBLOCK *sbPtr)
{
	XENO_STATUS_BLOCK *xenoStatusPointer;

	LOCALASSERT(sbPtr);
	xenoStatusPointer = (XENO_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(xenoStatusPointer);

	/* In theory, we're following the target, and can't see it. */

	if (ShowXenoStats) {
		PrintDebuggingText("In Return Far.\n");
	}

	if (xenoStatusPointer->Target!=NULL) {
		/* Saw something! */
		/* Go to active wait. */
		Xeno_Enter_ActiveWait_State(sbPtr);
		return;
	}

	/* Increment the Far state timer */
	xenoStatusPointer->stateTimer += NormalFrameTime;
	/* check if far state timer has timed-out. If so, it is time
	to do something. Otherwise just return. */
	if(xenoStatusPointer->stateTimer < XENO_FAR_MOVE_TIME) {
		#if FAR_XENO_ACTIVITY
		Xeno_HeadMovement_ScanLeftRight(sbPtr,XENO_HEAD_SCAN_RATE);
		Xeno_TorsoMovement_Centre(sbPtr,XENO_TORSO_TWIST_RATE);
		Xeno_LeftArmMovement_Centre(sbPtr,XENO_ARM_LOCK_RATE);
		Xeno_RightArmMovement_Centre(sbPtr,XENO_ARM_LOCK_RATE);
		#endif
		return;
	}

	GLOBALASSERT(xenoStatusPointer->Target==NULL);
	/* Find our way home. */

	{

		AIMODULE *targetModule;

		/* Go to the next module. */
		targetModule=GetNextModuleForLink(sbPtr->containingModule->m_aimodule,
			xenoStatusPointer->my_module,xenoStatusPointer->module_range+2,0);
		/* Just to be on the safe side. */

		if (targetModule==NULL) {
			/* Emergency! */
			targetModule=GetNextModuleForLink(sbPtr->containingModule->m_aimodule,
				xenoStatusPointer->my_module,xenoStatusPointer->module_range+5,0);
			if (targetModule==NULL) {
				/* Totally broken.  Stay here. */
				Xeno_CopeWithLossOfHome(sbPtr);
				return;
			}
		}

		if (targetModule!=sbPtr->containingModule->m_aimodule) {

			GLOBALASSERT(targetModule);
			ProcessFarXenoborgTargetModule(sbPtr,targetModule);

		} else {
			/* In our own home module! */

			sbPtr->DynPtr->Position=xenoStatusPointer->my_spot_therin;

			Xeno_Enter_ActiveWait_State(sbPtr);

		}
	}

	xenoStatusPointer->stateTimer=0;

	#if 0
	EnforceXenoborgShapeAnimSequence_Core(sbPtr,HMSQT_Xenoborg,XBSS_Walking,XENO_WALKING_ANIM_SPEED,(ONE_FIXED>>2));
	#else
	XenoborgHandleMovingAnimation(sbPtr);
	#endif

	#if FAR_XENO_ACTIVITY
	Xeno_TorsoMovement_Centre(sbPtr,XENO_TORSO_TWIST_RATE);
	Xeno_LeftArmMovement_Centre(sbPtr,XENO_ARM_LOCK_RATE);
	Xeno_RightArmMovement_Centre(sbPtr,XENO_ARM_LOCK_RATE);
	Xeno_HeadMovement_ScanLeftRight(sbPtr,XENO_HEAD_SCAN_RATE);
	#endif

}

// Execute_Xeno_Avoidance_Far: Runs a xenoborg out of sight that was avoiding something: far xenoborgs meet no obstacles, so it goes straight back to the state it came from.
void Execute_Xeno_Avoidance_Far(STRATEGYBLOCK *sbPtr)
{
	XENO_STATUS_BLOCK *xenoStatusPointer;

	LOCALASSERT(sbPtr);
	xenoStatusPointer = (XENO_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(xenoStatusPointer);

	if (ShowXenoStats) {
		PrintDebuggingText("In Avoidance Far.\n");
	}

	/* Sequences... */
	#if 0
	EnforceXenoborgShapeAnimSequence_Core(sbPtr,HMSQT_Xenoborg,XBSS_Walking,XENO_WALKING_ANIM_SPEED,(ONE_FIXED>>2));
	#else
	XenoborgHandleMovingAnimation(sbPtr);
	#endif

	#if FAR_XENO_ACTIVITY
	if (xenoStatusPointer->targetSightTest==0) {
		Xeno_TorsoMovement_Centre(sbPtr,XENO_TORSO_TWIST_RATE);
		Xeno_LeftArmMovement_Centre(sbPtr,XENO_ARM_LOCK_RATE);
		Xeno_RightArmMovement_Centre(sbPtr,XENO_ARM_LOCK_RATE);
		Xeno_HeadMovement_ScanLeftRight(sbPtr,XENO_HEAD_SCAN_RATE);
	} else {
		Xeno_TurnAndTarget(sbPtr,&anglex,&angley);
	}
	#endif

	{

		/* go to an appropriate state */
		switch (xenoStatusPointer->lastState) {
			case XS_Returning:
				Xeno_Enter_Returning_State(sbPtr);
				return;
				break;
			case XS_Following:
				Xeno_Enter_Following_State(sbPtr);
				return;
				break;
			default:
				Xeno_Enter_ActiveWait_State(sbPtr);
				return;
				break;
		}
		/* Still here? */
		return;

	}
	return;
}

#define FIRING_RATE_LEFT	25

// Xenoborg_MaintainLeftGun: Fires the left gun while it is firing: a bolt along the arm's muzzle, shaken by up to XENO_NEAR_ACCURACY, hits the first thing in line (not itself), which is struck with AMMO_XENOBORG; a far target is hit directly. The beam picture is moved to the hit point, or to the end of its range if nothing is hit; when it is not firing the beam is taken away.
void Xenoborg_MaintainLeftGun(STRATEGYBLOCK *sbPtr)
{
	XENO_STATUS_BLOCK *xenoStatusPointer;
	SECTION_DATA *left_dum;
	VECTORCH alpha;
	VECTORCH beta;
	int multiple;

	LOCALASSERT(sbPtr);
	xenoStatusPointer = (XENO_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(xenoStatusPointer);

	left_dum=GetThisSectionData(xenoStatusPointer->HModelController.section_data,"flash dummy A");

	if (xenoStatusPointer->Wounds&section_flag_left_hand) {
		xenoStatusPointer->FiringLeft=0;
	}

	if ((xenoStatusPointer->FiringLeft==0)||(left_dum==NULL)||(xenoStatusPointer->IAmFar)) {
		/* Not firing, go away. */
		xenoStatusPointer->LeftMainBeam.BeamIsOn = 0;
		return;
	}

	/* Okay, must be firing.  Did we get anyone? */

	multiple=FIRING_RATE_LEFT*NormalFrameTime;

	#if 0
	LOS_Lambda = NPC_MAX_VIEWRANGE;
	LOS_ObjectHitPtr = 0;
	LOS_HModel_Section=NULL;
	{
	   	extern int NumActiveBlocks;
		extern DISPLAYBLOCK* ActiveBlockList[];
	   	int numberOfObjects = NumActiveBlocks;

	   	while (numberOfObjects--)
		{
			DISPLAYBLOCK* objectPtr = ActiveBlockList[numberOfObjects];

			alpha = left_dum->World_Offset;

			beta.vx=left_dum->SecMat.mat31;
			beta.vy=left_dum->SecMat.mat32;
			beta.vz=left_dum->SecMat.mat33;

			GLOBALASSERT(objectPtr);

			if (objectPtr!=sbPtr->SBdptr) {
				/* Can't hit self. */
				CheckForVectorIntersectionWith3dObject(objectPtr, &alpha, &beta,1);
			}
		}
	}
	#else
	{
		alpha = left_dum->World_Offset;

		beta.vx=left_dum->SecMat.mat31;
		beta.vy=left_dum->SecMat.mat32;
		beta.vz=left_dum->SecMat.mat33;
		FindPolygonInLineOfSight(&beta,&alpha,0,sbPtr->SBdptr);
	}
	#endif

	/* Now deal with LOS_ObjectHitPtr. */
	if (LOS_ObjectHitPtr) {
		if (LOS_HModel_Section) {
			if (LOS_ObjectHitPtr->ObStrategyBlock) {
				if (LOS_ObjectHitPtr->ObStrategyBlock->SBdptr) {
					GLOBALASSERT(LOS_ObjectHitPtr->ObStrategyBlock->SBdptr->HModelControlBlock==LOS_HModel_Section->my_controller);
				}
			}
		}
		/* this fn needs updating to take amount of damage into account etc. */
		HandleWeaponImpact(&LOS_Point,LOS_ObjectHitPtr->ObStrategyBlock,AMMO_XENOBORG,&beta, multiple, LOS_HModel_Section);
	}

	/* Cheat for killing far targets? */
	if (xenoStatusPointer->Target) {
		if (xenoStatusPointer->Target->SBdptr==NULL) {
			HandleWeaponImpact(&xenoStatusPointer->Target->DynPtr->Position,xenoStatusPointer->Target,AMMO_XENOBORG,&beta, multiple, NULL);
		}
	}

	/* update beam SFX data */
	xenoStatusPointer->LeftMainBeam.BeamIsOn = 1;
	xenoStatusPointer->LeftMainBeam.SourcePosition = left_dum->World_Offset;

	if (LOS_ObjectHitPtr) {
		xenoStatusPointer->LeftMainBeam.TargetPosition = LOS_Point;
	} else {
		/* Must be hitting nothing... */
		xenoStatusPointer->LeftMainBeam.TargetPosition=alpha;
		xenoStatusPointer->LeftMainBeam.TargetPosition.vx+=(beta.vx>>3);
		xenoStatusPointer->LeftMainBeam.TargetPosition.vy+=(beta.vy>>3);
		xenoStatusPointer->LeftMainBeam.TargetPosition.vz+=(beta.vz>>3);
	}

	if (LOS_ObjectHitPtr==Player)
	{
		xenoStatusPointer->LeftMainBeam.BeamHasHitPlayer = 1;
	}
	else
	{
		xenoStatusPointer->LeftMainBeam.BeamHasHitPlayer = 0;
	}
}

#define FIRING_RATE_RIGHT	25

// Xenoborg_MaintainRightGun: Fires the right gun while it is firing: a bolt along the arm's muzzle, shaken by up to XENO_NEAR_ACCURACY, hits the first thing in line (not itself), which is struck with AMMO_XENOBORG; a far target is hit directly. The beam picture is moved to the hit point, or to the end of its range if nothing is hit; when it is not firing the beam is taken away.
void Xenoborg_MaintainRightGun(STRATEGYBLOCK *sbPtr)
{
	XENO_STATUS_BLOCK *xenoStatusPointer;
	SECTION_DATA *right_dum;
	VECTORCH alpha;
	VECTORCH beta;
	int multiple;

	LOCALASSERT(sbPtr);
	xenoStatusPointer = (XENO_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(xenoStatusPointer);

	right_dum=GetThisSectionData(xenoStatusPointer->HModelController.section_data,"flash dummy B");

	if (xenoStatusPointer->Wounds&section_flag_right_hand) {
		xenoStatusPointer->FiringRight=0;
	}

	if ((xenoStatusPointer->FiringRight==0)||(right_dum==NULL)||(xenoStatusPointer->IAmFar)) {
		/* Not firing, go away. */
		xenoStatusPointer->RightMainBeam.BeamIsOn = 0;
		return;
	}

	/* Okay, must be firing.  Did we get anyone? */

	multiple=FIRING_RATE_RIGHT*NormalFrameTime;

	#if 0
	LOS_Lambda = NPC_MAX_VIEWRANGE;
	LOS_ObjectHitPtr = 0;
	LOS_HModel_Section=NULL;
	{
	   	extern int NumActiveBlocks;
		extern DISPLAYBLOCK* ActiveBlockList[];
	   	int numberOfObjects = NumActiveBlocks;

	   	while (numberOfObjects--)
		{
			DISPLAYBLOCK* objectPtr = ActiveBlockList[numberOfObjects];

			alpha = right_dum->World_Offset;

			beta.vx=right_dum->SecMat.mat31;
			beta.vy=right_dum->SecMat.mat32;
			beta.vz=right_dum->SecMat.mat33;

			GLOBALASSERT(objectPtr);

			if (objectPtr!=sbPtr->SBdptr) {
				/* Can't hit self. */
				CheckForVectorIntersectionWith3dObject(objectPtr, &alpha, &beta,1);
			}
		}
	}
	#else
	{
		alpha = right_dum->World_Offset;

		beta.vx=right_dum->SecMat.mat31;
		beta.vy=right_dum->SecMat.mat32;
		beta.vz=right_dum->SecMat.mat33;
		FindPolygonInLineOfSight(&beta,&alpha,0,sbPtr->SBdptr);
	}
	#endif
	/* Now deal with LOS_ObjectHitPtr. */
	if (LOS_ObjectHitPtr) {
		if (LOS_HModel_Section) {
			if (LOS_ObjectHitPtr->ObStrategyBlock) {
				if (LOS_ObjectHitPtr->ObStrategyBlock->SBdptr) {
					GLOBALASSERT(LOS_ObjectHitPtr->ObStrategyBlock->SBdptr->HModelControlBlock==LOS_HModel_Section->my_controller);
				}
			}
		}
		/* this fn needs updating to take amount of damage into account etc. */
		HandleWeaponImpact(&LOS_Point,LOS_ObjectHitPtr->ObStrategyBlock,AMMO_XENOBORG,&beta, multiple, LOS_HModel_Section);
	}

	/* Cheat for killing far targets? */
	if (xenoStatusPointer->Target) {
		if (xenoStatusPointer->Target->SBdptr==NULL) {
			HandleWeaponImpact(&xenoStatusPointer->Target->DynPtr->Position,xenoStatusPointer->Target,AMMO_XENOBORG,&beta, multiple, NULL);
		}
	}

	/* update beam SFX data */
	xenoStatusPointer->RightMainBeam.BeamIsOn = 1;
	xenoStatusPointer->RightMainBeam.SourcePosition = right_dum->World_Offset;

	if (LOS_ObjectHitPtr) {
		xenoStatusPointer->RightMainBeam.TargetPosition = LOS_Point;
	} else {
		/* Must be hitting nothing... */
		xenoStatusPointer->RightMainBeam.TargetPosition=alpha;
		xenoStatusPointer->RightMainBeam.TargetPosition.vx+=(beta.vx>>3);
		xenoStatusPointer->RightMainBeam.TargetPosition.vy+=(beta.vy>>3);
		xenoStatusPointer->RightMainBeam.TargetPosition.vz+=(beta.vz>>3);
	}

	if (LOS_ObjectHitPtr==Player)
	{
		xenoStatusPointer->RightMainBeam.BeamHasHitPlayer = 1;
	}
	else
	{
		xenoStatusPointer->RightMainBeam.BeamHasHitPlayer = 0;
	}

}

// Xeno_Activation_Test: Whether a xenoborg should wake: 1 if there is a creature that it may shoot at (Xenoborg_TargetFilter) inside the waking cone (XenoActivation_FrustumReject), that it can see, that is alive and whose module is visible from its own; else 0.
int Xeno_Activation_Test(STRATEGYBLOCK *sbPtr) {

	XENO_STATUS_BLOCK *xenoStatusPointer;
	STRATEGYBLOCK *candidate;
	MATRIXCH WtoL;
	int a;
	MODULE *dmod;

	dmod=ModuleFromPosition(&sbPtr->DynPtr->Position,playerPherModule);

	LOCALASSERT(dmod);

	LOCALASSERT(sbPtr);
	xenoStatusPointer = (XENO_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(xenoStatusPointer);

	WtoL=sbPtr->DynPtr->OrientMat;
	TransposeMatrixCH(&WtoL);

	for (a=0; a<NumActiveStBlocks; a++) {
		candidate=ActiveStBlockList[a];
		if (candidate!=sbPtr) {
			if (candidate->DynPtr) {
				if (Xenoborg_TargetFilter(candidate)) {
					VECTORCH offset;

					offset.vx=sbPtr->DynPtr->Position.vx-candidate->DynPtr->Position.vx;
					offset.vy=sbPtr->DynPtr->Position.vy-candidate->DynPtr->Position.vy;
					offset.vz=sbPtr->DynPtr->Position.vz-candidate->DynPtr->Position.vz;

					RotateVector(&offset,&WtoL);

					if (XenoActivation_FrustumReject(&offset)) {
						/* Check visibility? */
						if (NPCCanSeeTarget(sbPtr,candidate,XENO_NEAR_VIEW_WIDTH)) {
							if (!NPC_IsDead(candidate)) {
								if ((IsModuleVisibleFromModule(dmod,candidate->containingModule))) {
									return(1);
								}
							}
						}
					}
				}
			}
		}
	}
	return(0);
}

// Xeno_MaintainLasers: Keeps the three targeting lasers (head and two arms) going: each one in use is cast from its part along where it points, the beam is shortened to what it hits, and whether it is on the target is noted; the ones not in use are taken away.
void Xeno_MaintainLasers(STRATEGYBLOCK *sbPtr) {

	XENO_STATUS_BLOCK *xenoStatusPointer;
	SECTION_DATA *dum = 0;
	VECTORCH alpha;
	VECTORCH beta;
	int a,uselaser;

	LOCALASSERT(sbPtr);
	xenoStatusPointer = (XENO_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(xenoStatusPointer);

	xenoStatusPointer->HeadLaserOnTarget=0;
	xenoStatusPointer->LALaserOnTarget=0;
	xenoStatusPointer->RALaserOnTarget=0;

	#if (FAR_XENO_ACTIVITY==0)
	if (xenoStatusPointer->IAmFar) {
		xenoStatusPointer->TargetingLaser[0].BeamIsOn=0;
		xenoStatusPointer->TargetingLaser[1].BeamIsOn=0;
		xenoStatusPointer->TargetingLaser[2].BeamIsOn=0;
		return;
	}
	#endif

	for (a=0; a<3; a++) {

		xenoStatusPointer->TargetingLaser[a].BeamIsOn=0;
		switch (a) {
			case 0:
				dum=GetThisSectionData(xenoStatusPointer->HModelController.section_data,"flash dummyZ");
				if (xenoStatusPointer->UseHeadLaser) {
					uselaser=1;
				} else {
					uselaser=0;
				}
				if (dum==NULL) {
					uselaser=0;
				}
				break;
			case 1:
				dum=GetThisSectionData(xenoStatusPointer->HModelController.section_data,"flash dummy C");
				if (xenoStatusPointer->UseLALaser) {
					uselaser=1;
				} else {
					uselaser=0;
				}
				if (dum==NULL) {
					uselaser=0;
				}
				break;
			case 2:
				dum=GetThisSectionData(xenoStatusPointer->HModelController.section_data,"flash dummy D");
				if (xenoStatusPointer->UseRALaser) {
					uselaser=1;
				} else {
					uselaser=0;
				}
				if (dum==NULL) {
					uselaser=0;
				}
				break;
			default:
				GLOBALASSERT(0);
				break;
		}

		if (uselaser) {

			alpha = dum->World_Offset;

			beta.vx=dum->SecMat.mat31;
			beta.vy=dum->SecMat.mat32;
			beta.vz=dum->SecMat.mat33;

			FindPolygonInLineOfSight(&beta,&alpha,0,sbPtr->SBdptr);

			/* Now deal with LOS_ObjectHitPtr. */
			if (LOS_ObjectHitPtr==Player) {
				xenoStatusPointer->TargetingLaser[a].BeamHasHitPlayer=1;
			} else {
				xenoStatusPointer->TargetingLaser[a].BeamHasHitPlayer=0;
			}

			xenoStatusPointer->TargetingLaser[a].SourcePosition=alpha;
			if (LOS_ObjectHitPtr) {
				xenoStatusPointer->TargetingLaser[a].TargetPosition=LOS_Point;
			} else {
				/* Must be hitting nothing... */
				xenoStatusPointer->TargetingLaser[a].TargetPosition=alpha;
				xenoStatusPointer->TargetingLaser[a].TargetPosition.vx+=(beta.vx>>3);
				xenoStatusPointer->TargetingLaser[a].TargetPosition.vy+=(beta.vy>>3);
				xenoStatusPointer->TargetingLaser[a].TargetPosition.vz+=(beta.vz>>3);

			}
			xenoStatusPointer->TargetingLaser[a].BeamIsOn=1;

			if (LOS_ObjectHitPtr) {
				if (LOS_ObjectHitPtr->ObStrategyBlock==xenoStatusPointer->Target) {
					switch (a) {
						case 0:
							xenoStatusPointer->HeadLaserOnTarget=1;
							break;
						case 1:
							xenoStatusPointer->LALaserOnTarget=1;
							break;
						case 2:
							xenoStatusPointer->RALaserOnTarget=1;
							break;
						default:
							GLOBALASSERT(0);
							break;
					}
				}
			}
		}
	}

}

// Xeno_SwitchLED: Sets the animation of the xenoborg's light section ("led") to state, which turns the light on or off.
void Xeno_SwitchLED(STRATEGYBLOCK *sbPtr,int state) {

	XENO_STATUS_BLOCK *xenoStatusPointer;
	SECTION_DATA *led;

	LOCALASSERT(sbPtr);
	xenoStatusPointer = (XENO_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(xenoStatusPointer);

	led=GetThisSectionData(xenoStatusPointer->HModelController.section_data,"led");

	if (led) {
		if (led->tac_ptr) {
			led->tac_ptr->tac_sequence = state ;
			led->tac_ptr->tac_txah_s = GetTxAnimHeaderFromShape(led->tac_ptr, led->ShapeNum);
		}
	}
}

// Xeno_Stomp: Plays the sound of a footstep at the right or left foot when the walking animation says one has come down.
void Xeno_Stomp(STRATEGYBLOCK *sbPtr) {

	XENO_STATUS_BLOCK *xenoStatusPointer;
	SECTION_DATA *foot;

	LOCALASSERT(sbPtr);
	xenoStatusPointer = (XENO_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(xenoStatusPointer);

	foot=NULL;

	if (xenoStatusPointer->HModelController.keyframe_flags&4) {
		foot=GetThisSectionData(xenoStatusPointer->HModelController.section_data,"right foot");
	} else if (xenoStatusPointer->HModelController.keyframe_flags&8) {
		foot=GetThisSectionData(xenoStatusPointer->HModelController.section_data,"left foot");
	}

	if (foot) {
		Sound_Play(SID_STOMP,"d",&foot->World_Offset);
	}

}

// Xeno_MaintainSounds: Keeps the sounds of the xenoborg's moving parts: for the head, each arm and the torso, a start sound and a looping whirr while it moves, and an end sound when it stops.
void Xeno_MaintainSounds(STRATEGYBLOCK *sbPtr) {

	XENO_STATUS_BLOCK *xenoStatusPointer;
	SECTION_DATA *sec;

	LOCALASSERT(sbPtr);
	xenoStatusPointer = (XENO_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(xenoStatusPointer);

	/* First, the two big system sounds. */
	if (xenoStatusPointer->soundHandle1!=SOUND_NOACTIVEINDEX) {
		Sound_Update3d(xenoStatusPointer->soundHandle1,&sbPtr->DynPtr->Position);
	}
	if (xenoStatusPointer->soundHandle2!=SOUND_NOACTIVEINDEX) {
		Sound_Update3d(xenoStatusPointer->soundHandle2,&sbPtr->DynPtr->Position);
	}

	/* Now, all the lesser sounds: */
	/* Head. */
	sec=GetThisSectionData(xenoStatusPointer->HModelController.section_data,"head");
	if (sec==NULL) {
		/* No sound. */
		if (xenoStatusPointer->head_whirr!=SOUND_NOACTIVEINDEX) {
			Sound_Stop(xenoStatusPointer->head_whirr);
		}
	} else {
		if (xenoStatusPointer->head_moving==0) {
			/* Stationary. */
			if (xenoStatusPointer->head_whirr!=SOUND_NOACTIVEINDEX) {
				Sound_Stop(xenoStatusPointer->head_whirr);
				Sound_Play(SID_ARMEND,"d",&sec->World_Offset);
			}
		} else {
			/* Moving! */
			if (xenoStatusPointer->head_whirr==SOUND_NOACTIVEINDEX) {
				Sound_Play(SID_ARMSTART,"d",&sec->World_Offset);
				Sound_Play(SID_ARMMID,"del",&sec->World_Offset,&xenoStatusPointer->head_whirr);
			} else {
				Sound_Update3d(xenoStatusPointer->head_whirr,&sec->World_Offset);
			}
		}
	}
	/* Left Arm. */
	sec=GetThisSectionData(xenoStatusPointer->HModelController.section_data,"left bicep");
	if (sec==NULL) {
		/* No sound. */
		if (xenoStatusPointer->left_arm_whirr!=SOUND_NOACTIVEINDEX) {
			Sound_Stop(xenoStatusPointer->left_arm_whirr);
		}
	} else {
		if (xenoStatusPointer->la_moving==0) {
			/* Stationary. */
			if (xenoStatusPointer->left_arm_whirr!=SOUND_NOACTIVEINDEX) {
				Sound_Stop(xenoStatusPointer->left_arm_whirr);
				Sound_Play(SID_ARMEND,"d",&sec->World_Offset);
			}
		} else {
			/* Moving! */
			if (xenoStatusPointer->left_arm_whirr==SOUND_NOACTIVEINDEX) {
				Sound_Play(SID_ARMSTART,"d",&sec->World_Offset);
				Sound_Play(SID_ARMMID,"del",&sec->World_Offset,&xenoStatusPointer->left_arm_whirr);
			} else {
				Sound_Update3d(xenoStatusPointer->left_arm_whirr,&sec->World_Offset);
			}
		}
	}
	/* Right Arm. */
	sec=GetThisSectionData(xenoStatusPointer->HModelController.section_data,"right bicep");
	if (sec==NULL) {
		/* No sound. */
		if (xenoStatusPointer->right_arm_whirr!=SOUND_NOACTIVEINDEX) {
			Sound_Stop(xenoStatusPointer->right_arm_whirr);
		}
	} else {
		if (xenoStatusPointer->ra_moving==0) {
			/* Stationary. */
			if (xenoStatusPointer->right_arm_whirr!=SOUND_NOACTIVEINDEX) {
				Sound_Stop(xenoStatusPointer->right_arm_whirr);
				Sound_Play(SID_ARMEND,"d",&sec->World_Offset);
			}
		} else {
			/* Moving! */
			if (xenoStatusPointer->right_arm_whirr==SOUND_NOACTIVEINDEX) {
				Sound_Play(SID_ARMSTART,"d",&sec->World_Offset);
				Sound_Play(SID_ARMMID,"del",&sec->World_Offset,&xenoStatusPointer->right_arm_whirr);
			} else {
				Sound_Update3d(xenoStatusPointer->right_arm_whirr,&sec->World_Offset);
			}
		}
	}
	/* Torso Twist. */
	sec=GetThisSectionData(xenoStatusPointer->HModelController.section_data,"chest");
	if (sec==NULL) {
		/* No sound. */
		if (xenoStatusPointer->torso_whirr!=SOUND_NOACTIVEINDEX) {
			Sound_Stop(xenoStatusPointer->torso_whirr);
		}
	} else {
		if (xenoStatusPointer->torso_moving==0) {
			/* Stationary. */
			if (xenoStatusPointer->torso_whirr!=SOUND_NOACTIVEINDEX) {
				Sound_Stop(xenoStatusPointer->torso_whirr);
				Sound_Play(SID_ARMEND,"d",&sec->World_Offset);
			}
		} else {
			/* Moving! */
			if (xenoStatusPointer->torso_whirr==SOUND_NOACTIVEINDEX) {
				Sound_Play(SID_ARMSTART,"d",&sec->World_Offset);
				Sound_Play(SID_ARMMID,"del",&sec->World_Offset,&xenoStatusPointer->torso_whirr);
			} else {
				Sound_Update3d(xenoStatusPointer->torso_whirr,&sec->World_Offset);
			}
		}
	}
}

// XenoborgHandleMovingAnimation: Plays the xenoborg's walking animation at the speed it is really moving at (fast or slow), or its standing animation when it is hardly moving.
void XenoborgHandleMovingAnimation(STRATEGYBLOCK *sbPtr) {

	XENO_STATUS_BLOCK *xenoStatusPointer;
	VECTORCH offset;
	int speed,animfactor;

	LOCALASSERT(sbPtr);
	xenoStatusPointer = (XENO_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(xenoStatusPointer);

	offset.vx=sbPtr->DynPtr->Position.vx-sbPtr->DynPtr->PrevPosition.vx;
	offset.vy=sbPtr->DynPtr->Position.vy-sbPtr->DynPtr->PrevPosition.vy;
	offset.vz=sbPtr->DynPtr->Position.vz-sbPtr->DynPtr->PrevPosition.vz;

	/* ...compute speed factor... */
	speed=Magnitude(&offset);
	if (speed<(MUL_FIXED(NormalFrameTime,50))) {
		/* Not moving much, are we?  Be stationary! */
		if (ShowXenoStats) {
			PrintDebuggingText("Forced stationary animation!\n");
		}
		EnforceXenoborgShapeAnimSequence_Core(sbPtr,HMSQT_Xenoborg,XBSS_Powered_Up_Standard,ONE_FIXED,(ONE_FIXED>>2));
		return;
	}
	speed=DIV_FIXED(speed,NormalFrameTime);

	if (speed==0) {
		animfactor=ONE_FIXED;
	} else {
		animfactor=DIV_FIXED(625,speed); // Was 512!  Difference to correct for rounding down...
	}
	GLOBALASSERT(animfactor>0);
	if (ShowXenoStats) {
		PrintDebuggingText("Anim Factor %d, Tweening %d\n",animfactor,xenoStatusPointer->HModelController.Tweening);
	}

	/* Start animation. */
	EnforceXenoborgShapeAnimSequence_Core(sbPtr,HMSQT_Xenoborg,XBSS_Walking,XENO_WALKING_ANIM_SPEED,(ONE_FIXED>>2));

	if (xenoStatusPointer->HModelController.Tweening==0) {
		HModel_SetToolsRelativeSpeed(&xenoStatusPointer->HModelController,animfactor);
	}

}


/*--------------------**
** Loading and Saving **
**--------------------*/
#include "savegame.h"
#include "save_layout_map.h"   // the save file's layout of this block (added 2026-12-22 for the AvP port)

// The xenoborg as a saved game keeps it: the header, its health, states, timers, home module and spot, wander and movement data, the angles of its head, arms and torso (and the old ones), its two main beams and three targeting lasers, its flags, the incident flag and timer, its death target, the name of its target, its strategy block's integrity and damage block, and its dynamics block. Its model and sounds follow it in the save.
typedef struct xenoborg_save_block
{
	SAVE_BLOCK_STRATEGY_HEADER header;

//behaviour block stuff
	signed int health;
	XENO_BHSTATE behaviourState;
	XENO_BHSTATE lastState;
	int stateTimer;
	NPC_WANDERDATA wanderData;
	NPC_OBSTRUCTIONREPORT obstruction;
	VECTORCH my_spot_therin;
	VECTORCH my_orientdir_therin;
	int module_range;
	int UpTime;
	int GibbFactor;
	int Wounds;



	VECTORCH targetTrackPos;

	int Head_Pan;
	int Head_Tilt;
	int Left_Arm_Pan;
	int Left_Arm_Tilt;
	int Right_Arm_Pan;
	int Right_Arm_Tilt;
	int Torso_Twist;

	int Old_Head_Pan;
	int Old_Head_Tilt;
	int Old_Left_Arm_Pan;
	int Old_Left_Arm_Tilt;
	int Old_Right_Arm_Pan;
	int Old_Right_Arm_Tilt;
	int Old_Torso_Twist;

 	LASER_BEAM_DESC LeftMainBeam;
 	LASER_BEAM_DESC RightMainBeam;
 	LASER_BEAM_DESC TargetingLaser[3];

	unsigned int headpandir			:1;
	unsigned int headtiltdir		:1;
	unsigned int leftarmpandir		:1;
	unsigned int leftarmtiltdir		:1;
	unsigned int rightarmpandir		:1;
	unsigned int rightarmtiltdir	:1;
	unsigned int torsotwistdir		:1;

	unsigned int headLock			:1;
	unsigned int leftArmLock		:1;
	unsigned int rightArmLock		:1;
	unsigned int targetSightTest	:1;
	unsigned int IAmFar				:1;
	unsigned int ShotThisFrame		:1;

	unsigned int FiringLeft			:1;
	unsigned int FiringRight		:1;

	unsigned int UseHeadLaser		:1;
	unsigned int UseLALaser			:1;
	unsigned int UseRALaser			:1;

	unsigned int HeadLaserOnTarget	:1;
	unsigned int LALaserOnTarget	:1;
	unsigned int RALaserOnTarget	:1;

	unsigned int head_moving		:1;
	unsigned int la_moving			:1;
	unsigned int ra_moving			:1;
	unsigned int torso_moving		:1;

	int incidentFlag;
	int incidentTimer;

	int head_whirr;
	int left_arm_whirr;
	int right_arm_whirr;
	int torso_whirr;


//annoying pointer related things
	int my_module_index;

	char Target_SBname[SB_NAME_LENGTH];

//strategyblock stuff
	int integrity;
	DAMAGEBLOCK SBDamageBlock;
	DYNAMICSBLOCK dynamics;
}XENOBORG_SAVE_BLOCK;
static_assert(sizeof(XENOBORG_SAVE_BLOCK) == (sizeof(void *) == 4 ? 692 : 704), "XENOBORG_SAVE_BLOCK is kept in a file or sent over the network: its size is part of the format");   // a 32-bit build, a 64-bit build

// THE SAVE FILE'S LAYOUT of this block (save_layout_map.h): the Windows 32-bit one, 692 bytes, on every build. What differs on a 64-bit build is the dynamics block
// (its collision pointer) and the padding that goes with it. What is padding on every build: the 2 bytes after the two chars that end each of the five laser
// beams (particle.h's LASER_BEAM_DESC: 26 bytes of members in 28, held below), the unused bits of the unit of 25 flags after TargetingLaser (bits 25 to 31), and
// those of the obstruction report and of the damage block (inside their own maps). Offsets: MSVC x86, /d1reportSingleClassLayout of xenoborg_save_block.
// A laser beam's padding: from the end of its last member, BeamIsOn, to the end of the struct, both from the compiler, so a map can't name a member's byte as padding
static constexpr size_t kBeamPadAt = offsetof(LASER_BEAM_DESC, BeamIsOn) + sizeof(((LASER_BEAM_DESC *)0)->BeamIsOn);
// The number of bytes of padding at the end of a laser beam block in the save, beyond the part the save keeps.
static constexpr size_t kBeamPadBytes = sizeof(LASER_BEAM_DESC) - kBeamPadAt;
static_assert(kBeamPadAt == 26 && kBeamPadBytes == 2 && sizeof(LASER_BEAM_DESC) == 28, "a laser beam's 2 padding bytes are at 26 and 27, as the file offsets below say");
// The regions of the xenoborg's save block that are not plain numbers: the beams' padding, the damage block and the dynamics block.
static constexpr SaveLayoutRegion kXenoborgRegions[] =
{
	SAVE_LAYOUT_NEST(XENOBORG_SAVE_BLOCK, obstruction, 52, kSaveLayoutObstructionKind, kSaveLayoutObstructionFileSize),
	SAVE_LAYOUT_PAD(offsetof(XENOBORG_SAVE_BLOCK, LeftMainBeam) + kBeamPadAt, 190, kBeamPadBytes),
	SAVE_LAYOUT_PAD(offsetof(XENOBORG_SAVE_BLOCK, RightMainBeam) + kBeamPadAt, 218, kBeamPadBytes),
	SAVE_LAYOUT_PAD(offsetof(XENOBORG_SAVE_BLOCK, TargetingLaser) + kBeamPadAt, 246, kBeamPadBytes),
	SAVE_LAYOUT_PAD(offsetof(XENOBORG_SAVE_BLOCK, TargetingLaser) + sizeof(LASER_BEAM_DESC) + kBeamPadAt, 274, kBeamPadBytes),
	SAVE_LAYOUT_PAD(offsetof(XENOBORG_SAVE_BLOCK, TargetingLaser) + 2 * sizeof(LASER_BEAM_DESC) + kBeamPadAt, 302, kBeamPadBytes),
	SAVE_LAYOUT_BITS_AFTER(XENOBORG_SAVE_BLOCK, TargetingLaser, incidentFlag, 304, 0x01FFFFFFu),
	SAVE_LAYOUT_NEST(XENOBORG_SAVE_BLOCK, SBDamageBlock, 348, kSaveLayoutDamageKind, kSaveLayoutDamageFileSize),
	SAVE_LAYOUT_DYNAMICS(XENOBORG_SAVE_BLOCK, dynamics, 364),
};
// The layout of the xenoborg block in a save file (save_layout_map.h): the 32-bit Windows layout, on every build.
static constexpr SaveLayoutKind kSaveLayoutXenoborgLocal = SAVE_LAYOUT_KIND(XENOBORG_SAVE_BLOCK, 692, kXenoborgRegions);
// kSaveLayoutXenoborg is kSaveLayoutXenoborgLocal, named here so that the code that checks the save format can use it.
extern const SaveLayoutKind kSaveLayoutXenoborg = kSaveLayoutXenoborgLocal;
static_assert(SaveLayout_KindIsSound(kSaveLayoutXenoborgLocal), "XENOBORG_SAVE_BLOCK's save layout map is not sound");




//defines for load/save macros
#define SAVELOAD_BLOCK block
#define SAVELOAD_BEHAV xenoStatusPointer


// THE LEVEL'S REACH (save_checks.h; added 2026-11-30 for the AvP port): a saved beam's two ends are
// places, held to the level; a beam with one past it keeps the xenoborg's own, counted
static void HoldBeam(LASER_BEAM_DESC *live, LASER_BEAM_DESC const *saved)
{
	if (Save_PlaceIsInTheLevel(&saved->SourcePosition) && Save_PlaceIsInTheLevel(&saved->TargetPosition))
	{
		*live = *saved;
		return;
	}

	Save_NoteRefused("a place");
}

// LoadStrategy_Xenoborg: Puts a saved xenoborg back: a block of the wrong size is ignored, and so is one that names no xenoborg in the level. It takes the saved numbers (its places and directions held to the level's reach), finds its target by name, restores its two main beams, its dynamics and damage block, its model and sounds from the blocks that follow, and its delta animations; one that lacks any of the seven is destroyed.
void LoadStrategy_Xenoborg(SAVE_BLOCK_STRATEGY_HEADER* header)
{
	int i;
	STRATEGYBLOCK* sbPtr;
	XENO_STATUS_BLOCK* xenoStatusPointer;
	XENOBORG_SAVE_BLOCK* block = (XENOBORG_SAVE_BLOCK*) header;

	//check the size of the save block
	if(header->size!=sizeof(*block)) return;

	//find the existing strategy block
	sbPtr = FindSBWithName(header->SBname);
	if(!sbPtr) return;

	//make sure the strategy found is of the right type
	if(sbPtr->I_SBtype != I_BehaviourXenoborg) return;

	xenoStatusPointer =(XENO_STATUS_BLOCK*) sbPtr->SBdataptr;


	//start copying stuff
	COPYELEMENT_LOAD(health)
	COPYELEMENT_LOAD(behaviourState)
	COPYELEMENT_LOAD(lastState)
	COPYELEMENT_LOAD(stateTimer)
	COPYELEMENT_LOAD(wanderData.currentModule)
	HOLDPLACE_LOAD(wanderData.worldPosition)   // THE LEVEL'S REACH (save_checks.h)
	COPYELEMENT_LOAD(obstruction)
	HOLDPLACE_LOAD(my_spot_therin)
	HOLDDISTANCE_LOAD(my_orientdir_therin)
	COPYELEMENT_LOAD(module_range)
	COPYELEMENT_LOAD(UpTime)
	COPYELEMENT_LOAD(GibbFactor)
	COPYELEMENT_LOAD(Wounds)
	HOLDPLACE_LOAD(targetTrackPos)
	COPYELEMENT_LOAD(Head_Pan)
	COPYELEMENT_LOAD(Head_Tilt)
	COPYELEMENT_LOAD(Left_Arm_Pan)
	COPYELEMENT_LOAD(Left_Arm_Tilt)
	COPYELEMENT_LOAD(Right_Arm_Pan)
	COPYELEMENT_LOAD(Right_Arm_Tilt)
	COPYELEMENT_LOAD(Torso_Twist)
	COPYELEMENT_LOAD(Old_Head_Pan)
	COPYELEMENT_LOAD(Old_Head_Tilt)
	COPYELEMENT_LOAD(Old_Left_Arm_Pan)
	COPYELEMENT_LOAD(Old_Left_Arm_Tilt)
	COPYELEMENT_LOAD(Old_Right_Arm_Pan)
	COPYELEMENT_LOAD(Old_Right_Arm_Tilt)
	COPYELEMENT_LOAD(Old_Torso_Twist)
 	HoldBeam(&SAVELOAD_BEHAV->LeftMainBeam, &SAVELOAD_BLOCK->LeftMainBeam);
 	HoldBeam(&SAVELOAD_BEHAV->RightMainBeam, &SAVELOAD_BLOCK->RightMainBeam);


	COPYELEMENT_LOAD(headpandir)
	COPYELEMENT_LOAD(headtiltdir)
	COPYELEMENT_LOAD(leftarmpandir)
	COPYELEMENT_LOAD(leftarmtiltdir)
	COPYELEMENT_LOAD(rightarmpandir)
	COPYELEMENT_LOAD(rightarmtiltdir)
	COPYELEMENT_LOAD(torsotwistdir)

	COPYELEMENT_LOAD(headLock)
	COPYELEMENT_LOAD(leftArmLock)
	COPYELEMENT_LOAD(rightArmLock)
	COPYELEMENT_LOAD(targetSightTest)
	COPYELEMENT_LOAD(IAmFar)
	COPYELEMENT_LOAD(ShotThisFrame)

	COPYELEMENT_LOAD(FiringLeft)
	COPYELEMENT_LOAD(FiringRight)

	COPYELEMENT_LOAD(UseHeadLaser)
	COPYELEMENT_LOAD(UseLALaser)
	COPYELEMENT_LOAD(UseRALaser)

	COPYELEMENT_LOAD(HeadLaserOnTarget)
	COPYELEMENT_LOAD(LALaserOnTarget)
	COPYELEMENT_LOAD(RALaserOnTarget)

	COPYELEMENT_LOAD(head_moving)
	COPYELEMENT_LOAD(la_moving)
	COPYELEMENT_LOAD(ra_moving)
	COPYELEMENT_LOAD(torso_moving)

	COPYELEMENT_LOAD(incidentFlag)
	COPYELEMENT_LOAD(incidentTimer)

	COPYELEMENT_LOAD(head_whirr)
	COPYELEMENT_LOAD(left_arm_whirr)
	COPYELEMENT_LOAD(right_arm_whirr)
	COPYELEMENT_LOAD(torso_whirr)

 	for(i=0;i<3;i++)
	{
 		HoldBeam(&SAVELOAD_BEHAV->TargetingLaser[i], &SAVELOAD_BLOCK->TargetingLaser[i]);
	}

	//load ai module pointers
	xenoStatusPointer->my_module = GetPointerFromAIModuleIndex(block->my_module_index);

	//load target
	COPY_NAME(xenoStatusPointer->Target_SBname,block->Target_SBname);
	//the target's name comes from the save file, and can be anything in the level's: only one with a place in the world is kept
	xenoStatusPointer->Target = Save_TargetWithAPlace(FindSBWithName(xenoStatusPointer->Target_SBname));

	//copy strategy block stuff
	Save_RestoreDynamics(sbPtr->DynPtr, &block->dynamics, kSaveHoldsNeitherOff);
	sbPtr->integrity = block->integrity;
	sbPtr->SBDamageBlock = block->SBDamageBlock;

	//load hierarchy
	{
		SAVE_BLOCK_HEADER* hier_header = GetNextBlockIfOfType(SaveBlock_Hierarchy);
		if(hier_header)
		{
			LoadHierarchy(hier_header,&xenoStatusPointer->HModelController);
		}
	}


	//finally get the delta controller pointers
	VerifyDeltaControllers(sbPtr);

	Load_SoundState(&xenoStatusPointer->soundHandle1);
	Load_SoundState(&xenoStatusPointer->soundHandle2);

	//these animations are used without checking. They're added when the Xenoborg is made, and nothing removes them, so
	//one without them all comes from a damaged or made-up save file, and is left out of the game
	if(!xenoStatusPointer->head_pan || !xenoStatusPointer->head_tilt
		|| !xenoStatusPointer->left_arm_pan || !xenoStatusPointer->left_arm_tilt
		|| !xenoStatusPointer->right_arm_pan || !xenoStatusPointer->right_arm_tilt
		|| !xenoStatusPointer->torso_twist)
	{
		DestroyAnyStrategyBlock(sbPtr);
	}
}


// SaveStrategy_Xenoborg: Saves a xenoborg: its numbers, the name of its target, its beams, its damage and dynamics blocks (without the collision list), then its model and sounds.
void SaveStrategy_Xenoborg(STRATEGYBLOCK* sbPtr)
{
	int i;
	XENO_STATUS_BLOCK* xenoStatusPointer;
	XENOBORG_SAVE_BLOCK* block;

	GET_STRATEGY_SAVE_BLOCK(XENOBORG_SAVE_BLOCK,block,sbPtr);
	xenoStatusPointer = (XENO_STATUS_BLOCK*) sbPtr->SBdataptr;

	//start copying stuff

	COPYELEMENT_SAVE(health)
	COPYELEMENT_SAVE(behaviourState)
	COPYELEMENT_SAVE(lastState)
	COPYELEMENT_SAVE(stateTimer)
	COPYELEMENT_SAVE(wanderData)
	COPYELEMENT_SAVE(obstruction)
	COPYELEMENT_SAVE(my_spot_therin)
	COPYELEMENT_SAVE(my_orientdir_therin)
	COPYELEMENT_SAVE(module_range)
	COPYELEMENT_SAVE(UpTime)
	COPYELEMENT_SAVE(GibbFactor)
	COPYELEMENT_SAVE(Wounds)
	COPYELEMENT_SAVE(targetTrackPos)
	COPYELEMENT_SAVE(Head_Pan)
	COPYELEMENT_SAVE(Head_Tilt)
	COPYELEMENT_SAVE(Left_Arm_Pan)
	COPYELEMENT_SAVE(Left_Arm_Tilt)
	COPYELEMENT_SAVE(Right_Arm_Pan)
	COPYELEMENT_SAVE(Right_Arm_Tilt)
	COPYELEMENT_SAVE(Torso_Twist)
	COPYELEMENT_SAVE(Old_Head_Pan)
	COPYELEMENT_SAVE(Old_Head_Tilt)
	COPYELEMENT_SAVE(Old_Left_Arm_Pan)
	COPYELEMENT_SAVE(Old_Left_Arm_Tilt)
	COPYELEMENT_SAVE(Old_Right_Arm_Pan)
	COPYELEMENT_SAVE(Old_Right_Arm_Tilt)
	COPYELEMENT_SAVE(Old_Torso_Twist)
 	COPYELEMENT_SAVE(LeftMainBeam)
 	COPYELEMENT_SAVE(RightMainBeam)


	COPYELEMENT_SAVE(headpandir)
	COPYELEMENT_SAVE(headtiltdir)
	COPYELEMENT_SAVE(leftarmpandir)
	COPYELEMENT_SAVE(leftarmtiltdir)
	COPYELEMENT_SAVE(rightarmpandir)
	COPYELEMENT_SAVE(rightarmtiltdir)
	COPYELEMENT_SAVE(torsotwistdir)

	COPYELEMENT_SAVE(headLock)
	COPYELEMENT_SAVE(leftArmLock)
	COPYELEMENT_SAVE(rightArmLock)
	COPYELEMENT_SAVE(targetSightTest)
	COPYELEMENT_SAVE(IAmFar)
	COPYELEMENT_SAVE(ShotThisFrame)

	COPYELEMENT_SAVE(FiringLeft)
	COPYELEMENT_SAVE(FiringRight)

	COPYELEMENT_SAVE(UseHeadLaser)
	COPYELEMENT_SAVE(UseLALaser)
	COPYELEMENT_SAVE(UseRALaser)

	COPYELEMENT_SAVE(HeadLaserOnTarget)
	COPYELEMENT_SAVE(LALaserOnTarget)
	COPYELEMENT_SAVE(RALaserOnTarget)

	COPYELEMENT_SAVE(head_moving)
	COPYELEMENT_SAVE(la_moving)
	COPYELEMENT_SAVE(ra_moving)
	COPYELEMENT_SAVE(torso_moving)

	COPYELEMENT_SAVE(incidentFlag)
	COPYELEMENT_SAVE(incidentTimer)

	COPYELEMENT_SAVE(head_whirr)
	COPYELEMENT_SAVE(left_arm_whirr)
	COPYELEMENT_SAVE(right_arm_whirr)
	COPYELEMENT_SAVE(torso_whirr)

 	for(i=0;i<3;i++)
	{
 		COPYELEMENT_SAVE(TargetingLaser[i])
	}

	//load ai module pointers
	block->my_module_index = GetIndexFromAIModulePointer(xenoStatusPointer->my_module);

	//save target
	COPY_NAME(block->Target_SBname,xenoStatusPointer->Target_SBname);

	//save strategy block stuff
	block->dynamics = *sbPtr->DynPtr;
	block->dynamics.CollisionReportPtr=0;

	block->integrity = sbPtr->integrity;
	block->SBDamageBlock = sbPtr->SBDamageBlock;

	//save the hierarchy
	SaveHierarchy(&xenoStatusPointer->HModelController);

	Save_SoundState(&xenoStatusPointer->soundHandle1);
	Save_SoundState(&xenoStatusPointer->soundHandle2);
}
