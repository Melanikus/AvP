// AvP port by Barry Duncan.
// Modified 2026-11-11 for the AvP port:
//   a save keeps the queen's walls and gravity as it says, as she turns both off climbing out of her pit
//   (Save_RestoreDynamics, save_checks.h)
// Modified 2026-11-03 for the AvP port:
//   a level without the hangar airlock or locker doors no longer crashes the queen's code: those doors are
//   simply skipped;
//   a swipe the game does not know is skipped, instead of using a pointer that was never set
//   the Queen copes with a model missing a foot or a swiping hand; her hit animation is the
//   one set to not playing when she is made, where the attack was set twice
//   a Queen left without her two animations by a save file is left out of the game
//   her hand is checked before use; a game saved while she carries something no longer indexes the list with -1
// Modified 2026-11-04 for the AvP port:
//   a saved dynamics block is put back through Save_RestoreDynamics, which keeps out what a save must not set.
//   the object a saved Queen is holding has to be one of the objects in the level
//   a saved Queen's biases are divided by, so they have to be 1 or more
//   a value a save has refused is counted for the log
// Modified 2026-11-06 for the AvP port:
//   an NPC's voice is heard on other machines in a game that plays as single player;
//   a network game that plays the same as single player has a queen, on the host
//   when this dies on the host, its death target reaches the other machines
//   in a network game the queen goes after the nearest player on any machine, leaves one who has gone, and the hangar ends when every living player is in the locker
// Modified 2026-11-07 for the AvP port:
//   a queen whose model isn't loaded isn't made, and the log says which model (found through Bobblen's
//   avp-forever, commit 207704e)
#define DB_LEVEL 2

/*------------------------ChrisF 17/3/98-------------------------------
  Source file for Queen AI behaviour functions.  One year 30 days after bh_paq.
  --------------------------------------------------------------------*/
#include "3dc.h"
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
#include "pheromone.h"
#include "bh_far.h"
#include "bh_predator.h"
#include "bh_paq.h"
#include "bh_queen.h"
#include "pldghost.h"
#include "bh_ais.h"
#include "bh_debris.h"
#define UseLocalAssert TRUE
#include "ourasert.h"
#include "psnd.h"
#include "weapons.h"
#include "extents.h"
#include "sequences.h"
#include "showcmds.h"
#include "targeting.h"
#include "dxlog.h"
#include <math.h>
#include "io.h"
#include "los.h"
#include "bh_track.h"
#include "scream.h"
#include "npc_kinds.h"
#include "pldnet.h"

// logString.cpp; declared here rather than by including logString.h, whose C++ headers would change which sqrt
// overload this file's float code calls
extern void LogErrorStringC(const char *errorString);

/* external global variables used in this file */
extern int ModuleArraySize;
// Defined in view.cpp: one byte for each module, not 0 when that module can be seen this frame.
extern char *ModuleCurrVisArray;
// GetNamedHierarchyFromLibrary: Defined in the level loader (projload.cpp): the root of the model hierarchy called hier_name in the hierarchies of the level file rif_name, or 0 if it is not there.
extern SECTION * GetNamedHierarchyFromLibrary(const char * rif_name, const char * hier_name);
// Defined in the level loader: the name of the level that is loaded.
extern char LevelName[];
// Defined in game.cpp: an eight-byte name of no thing, which creatures use to say they have no target.
extern unsigned char Null_Name[8];

#define QueenAttackRange 3500

/*minimum time for flamethrower before queen takes notice*/
#define QueenMinimumFireTime ONE_FIXED/8

// Whether the player is in the trench of the level that has one (set each frame).
static BOOL PlayerInTrench=FALSE;
// Whether the player is in the locker room of the level that has one (set each frame).
static BOOL PlayerInLocker=FALSE;
// How long the upper airlock door has been open.
static int AirlockTimeOpen=0;



/*special hangar airlock state stuff*/
static BOOL UpperAirlockDoorOpen=FALSE;
// Whether the lower door of the hangar's airlock is open.
static BOOL LowerAirlockDoorOpen=FALSE;
// The strategy block of the upper door of the hangar's airlock (found by FindQueenObjects), or 0.
static STRATEGYBLOCK* UpperAirlockDoorSbptr=0;
// Where the upper airlock door started.
static VECTORCH UpperAirlockDoorStart;
// The strategy block of the lower door of the hangar's airlock (found by FindQueenObjects), or 0.
static STRATEGYBLOCK* LowerAirlockDoorSbptr=0;
// Where the lower airlock door started.
static VECTORCH LowerAirlockDoorStart;
// The strategy block of the locker door (found by FindQueenObjects), or 0.
static STRATEGYBLOCK* LockerDoorSbptr=0;


#define QUEEN_MAX_OBJECT 10
// How many things the queen can throw, in QueenObjectList (-1 before they are looked for).
int NumQueenObjects;
// The things the queen can pick up and throw, found when the level starts (FindQueenObjects), QUEEN_MAX_OBJECT at most.
STRATEGYBLOCK* QueenObjectList[QUEEN_MAX_OBJECT];
static VECTORCH QueenObjectLastSaidAt[QUEEN_MAX_OBJECT]; // where the other machines were last told each one is
// AddNetMsg_NpcThrownObject: Defined in pldnet.cpp: tells the other machines where a thing the queen throws now is, from the host that runs her.
extern void AddNetMsg_NpcThrownObject(STRATEGYBLOCK *object);


// SetQueenShapeAnimSequence_Core: Starts the queen's animation: sequence set type, animation subtype, of length length, tweened over tweeningtime (none if it is 0 or less) (defined further down).
void SetQueenShapeAnimSequence_Core(STRATEGYBLOCK *sbPtr,HMODEL_SEQUENCE_TYPES type, int subtype, int length, int tweeningtime);
// Queen_SetTarget: Makes target the queen's target, and keeps its name so that a block that is gone is noticed (defined further down).
static void Queen_SetTarget(QUEEN_STATUS_BLOCK *queenStatusPointer, STRATEGYBLOCK *target);
// QueenMove_Standby: Runs one frame of the queen standing: still, with no velocity, in the standing animation of the stance she is in, unless she is playing the stun animation (defined further down).
void QueenMove_Standby(STRATEGYBLOCK *sbPtr);
// QueenMove_StepForward: Runs one frame of the queen's step forward: the step animation of her stance, moving her from the planted foot; at the end she is standing in the other stance (defined further down).
void QueenMove_StepForward(STRATEGYBLOCK *sbPtr);
// QueenMove_StepBack: Runs one frame of the queen's step back: the step animation of her stance, moving her from the planted foot; at the end she is standing in the other stance (defined further down).
void QueenMove_StepBack(STRATEGYBLOCK *sbPtr);
// QueenMove_TurnLeft: Runs one frame of the queen turning left: the turn animation of her stance, turning her on the spot at Queen_Turn_Rate; at the end she is standing (defined further down).
void QueenMove_TurnLeft(STRATEGYBLOCK *sbPtr);
// QueenMove_TurnRight: Runs one frame of the queen turning right: the turn animation of her stance, turning her on the spot at Queen_Turn_Rate; at the end she is standing (defined further down).
void QueenMove_TurnRight(STRATEGYBLOCK *sbPtr);
// QueenMove_Walk: Runs one frame of the queen walking to a place (TargetPos) (defined further down).
void QueenMove_Walk(STRATEGYBLOCK *sbPtr);
// QueenMove_Taunt: Runs one frame of the queen taunting: the taunt animation of her stance; at the end she is standing, in the same stance (defined further down).
void QueenMove_Taunt(STRATEGYBLOCK *sbPtr);
// QueenMove_Hiss: Runs one frame of the queen hissing: the hiss animation of her stance, with a hiss sound; at the end she is standing, in the same stance (defined further down).
void QueenMove_Hiss(STRATEGYBLOCK *sbPtr);
// QueenMove_LeftSwipe: Runs one frame of the queen swiping with her left hand: the swipe animation of her stance, and (Queen_Do_Swipe) the swipe hurts what her hand reaches; at the end she is standing (defined further down).
void QueenMove_LeftSwipe(STRATEGYBLOCK *sbPtr);
// QueenMove_RightSwipe: Runs one frame of the queen swiping with her right hand: the swipe animation of her stance, and (Queen_Do_Swipe) the swipe hurts what her hand reaches; at the end she is standing (defined further down).
void QueenMove_RightSwipe(STRATEGYBLOCK *sbPtr);
// QueenMove_Charge: Runs one frame of the queen charging at her target (defined further down).
void QueenMove_Charge(STRATEGYBLOCK *sbPtr);
// QueenMove_Close: Runs one frame of the queen closing in on her target (defined further down).
void QueenMove_Close(STRATEGYBLOCK *sbPtr);
// Execute_Queen_Dying: Runs a dying queen: nothing; a queen never melts away (defined further down).
void Execute_Queen_Dying(STRATEGYBLOCK *sbPtr);
// KillQueen: Kills the queen: plays the kill sound; her state becomes dead; the death target is asked to change state; she plays the face-death animation, does not tear apart, drops what she was carrying (putting gravity back on it), and stops her sounds (defined further down).
void KillQueen(STRATEGYBLOCK *sbPtr,DAMAGE_PROFILE *damage, int multiple,SECTION_DATA *Section, VECTORCH *incoming);
// QueenForceReconsider: Makes the queen drop what she is doing and think again (the reconsider state); if she was carrying an object she drops it and gravity is put back on it (defined further down).
void QueenForceReconsider(STRATEGYBLOCK *sbPtr);
// TargetIsFiringFlamethrowerAtQueen: Whether the player is firing a flamethrower at the queen (defined further down).
static BOOL TargetIsFiringFlamethrowerAtQueen(STRATEGYBLOCK *sbPtr);
// MakeNonFragable: Marks every part of the model as not able to be torn off (defined further down).
static void MakeNonFragable(HMODELCONTROLLER *controller);
// QueenCalculateTargetInfo: calculate target's relative position (defined further down).
static void QueenCalculateTargetInfo(STRATEGYBLOCK *sbPtr);
// HandleHangarAirlock: In the hangar level, works out how far the two pairs of airlock doors are open and, as a wind, damages with the vacuum (VacuumDamage) and turns the gravity off of what stands outside; the queen is damaged faster (defined further down).
void HandleHangarAirlock();
// LockerDoorIsClosed: Whether the locker door is closed: false if the level has no locker door or one without its track data (defined further down).
static BOOL LockerDoorIsClosed();

// The manoeuvre an in-game console command has told the queen to do next.
QUEEN_MANOEUVRE Queen_Next_Command;

// Which of Queen_Waypoints the queen heads for next; -1 for none and -2 for the route command.
int Queen_Next_Waypoint=0;

// A tuning number for her walk, 100000; only code that is commented out reads it.
int Queen_Walk_Rate=100000;
// A tuning number for her walk, a fraction of ONE_FIXED; only code that is commented out reads it.
int Queen_Walk_Step_Speed=ONE_FIXED/4.5;

// A tuning number for her charge, 45000; the game's variables (cconvars.cpp) list it, and nothing in this file reads it.
int Queen_Charge_Rate=45000;
// A tuning number for her butt charge, 30000; only code that is commented out reads it.
int Queen_ButtCharge_Rate=30000;
// How long the animation of one step of the queen takes, 50000; the game's variables (cconvars.cpp) can change it.
int Queen_Step_Time=50000;
int Queen_Step_Speed=10000; //16000;
// A tuning number for her charge, 7500; only code that is commented out reads it.
int Queen_Charge_Step_Speed=7500;
// A switch, 1; the game's variables (cconvars.cpp) list it, and nothing in this file reads it.
int Queen_Step_Mode=1;
// How fast the queen turns: a quarter of NPC_TURNRATE; the game's variables (cconvars.cpp) can change it.
int Queen_Turn_Rate=(NPC_TURNRATE>>2);

#define QUEEN_BUTTCHARGE_SPEED 16000
#define QUEEN_CHARGE_SPEED 12000

#define QUEEN_CLOSE_SPEED 3000

#define QUEEN_WALK_SPEED 7000

#define QUEEN_THROWN_OBJECT_SPEED 60000

// Defined in the weapons code: the damage of the queen's butt attack.
extern DAMAGE_PROFILE QueenButtDamage;
// Defined in the weapons code: the damage of what the queen throws, on hitting something.
extern DAMAGE_PROFILE QueenImpactDamage; 
// Defined in the weapons code: the damage that the thin air outside the airlock does.
extern DAMAGE_PROFILE VacuumDamage;

// The place the queen has been told to go to by an in-game console command (heel or charge): the player's place at that time.
VECTORCH Queen_Target_Point={0,0,0};

// The places the queen goes to when told to follow her route (QComm_Route), ending with a place of -1, -1, -1.
VECTORCH Queen_Waypoints[] = {
	{37361,2900,-51942},
	{32937,2900,-19959},
	{62809,2900,-28509},
	{64658,2900,-13328},
	{64658,0,-13328},
	{64991,2900,-50362},
	{32239,2900,-53578},
	{-1,-1,-1}
};

#if defined(_MSC_VER)
#define stricmp		_stricmp
#endif

// QComm_Stop: In-game console command: the queen stands still, and forgets her route.
void QComm_Stop(void) {
	Queen_Next_Command=QM_Standby;
	Queen_Next_Waypoint=-1;
}

// QComm_StepForward: In-game console command: the queen steps forward.
void QComm_StepForward(void) {
	Queen_Next_Command=QM_StepForward;
}

// QComm_StepBack: In-game console command: the queen steps back.
void QComm_StepBack(void) {
	Queen_Next_Command=QM_StepBack;
}

// QComm_TurnLeft: In-game console command: the queen turns left.
void QComm_TurnLeft(void) {
	Queen_Next_Command=QM_TurnLeft;
}

// QComm_TurnRight: In-game console command: the queen turns right.
void QComm_TurnRight(void) {
	Queen_Next_Command=QM_TurnRight;
}

// QComm_Heel: In-game console command: the queen comes to the place where the player is now.
void QComm_Heel(void) {
	Queen_Next_Command=QM_ComeToPoint;
	Queen_Target_Point=Player->ObStrategyBlock->DynPtr->Position;
}

// QComm_Taunt: In-game console command: the queen taunts.
void QComm_Taunt(void) {
	Queen_Next_Command=QM_Taunt;
}

// QComm_Hiss: In-game console command: the queen hisses.
void QComm_Hiss(void) {
	Queen_Next_Command=QM_Hiss;
}

// QComm_LeftSwipe: In-game console command: the queen swipes with her left hand.
void QComm_LeftSwipe(void) {
	Queen_Next_Command=QM_LeftSwipe;
}

// QComm_RightSwipe: In-game console command: the queen swipes with her right hand.
void QComm_RightSwipe(void) {
	Queen_Next_Command=QM_RightSwipe;
}

// QComm_Route: In-game console command: the queen goes round her route (Queen_Waypoints).
void QComm_Route(void) {
	Queen_Next_Command=QM_Standby;
	Queen_Next_Waypoint=-2;
}

// QComm_Charge: In-game console command: the queen charges at the place where the player is now.
void QComm_Charge(void) {
	Queen_Next_Command=QM_Charge;
	Queen_Target_Point=Player->ObStrategyBlock->DynPtr->Position;
}

// One of his voice's sounds, here and, in a game that plays as single player, on every other machine, where only a ghost of him is.
// A sound already playing on this handle isn't played again, so it isn't told again either.
static void QueenSoundOnEveryMachine(int voice, int category, int pitch, int *handle, VECTORCH *place)
{
	if (!handle || *handle == SOUND_NOACTIVEINDEX)
	{
		AddNetMsg_NpcSound(kNpcSoundQueen, voice, category, pitch, place);
	}

	PlayQueenSound(voice, category, pitch, handle, place);
}

// QueenSoundHiss: Makes the queen hiss, unless a sound of hers is already playing, on this machine and the others.
static void QueenSoundHiss(STRATEGYBLOCK* sbPtr)
{
	QUEEN_STATUS_BLOCK *queenStatusPointer;
	GLOBALASSERT(sbPtr);
	queenStatusPointer=(QUEEN_STATUS_BLOCK *)(sbPtr->SBdataptr);    

	if(queenStatusPointer->soundHandle==SOUND_NOACTIVEINDEX)
	{
		QueenSoundOnEveryMachine(0,QSC_Hiss,0,&queenStatusPointer->soundHandle,&sbPtr->DynPtr->Position);
		queenStatusPointer->lastSoundCategory=QSC_Hiss;		
	}
}

// QueenSoundHurt: Makes the queen scream with pain, stopping a sound of hers that is not a scream of pain, unless one is already playing, on this machine and the others.
static void QueenSoundHurt(STRATEGYBLOCK* sbPtr)
{
	QUEEN_STATUS_BLOCK *queenStatusPointer;
	GLOBALASSERT(sbPtr);
	queenStatusPointer=(QUEEN_STATUS_BLOCK *)(sbPtr->SBdataptr);    

	/*
	If the queen is currently playing a non-hurt sound then cancel it.
	*/
	if(queenStatusPointer->soundHandle!=SOUND_NOACTIVEINDEX)
	{
		if(queenStatusPointer->lastSoundCategory!=QSC_Scream_Hurt)
		{
			Sound_Stop(queenStatusPointer->soundHandle);
		}
	}
	
	if(queenStatusPointer->soundHandle==SOUND_NOACTIVEINDEX)
	{
		QueenSoundOnEveryMachine(0,QSC_Scream_Hurt,0,&queenStatusPointer->soundHandle,&sbPtr->DynPtr->Position);
		queenStatusPointer->lastSoundCategory=QSC_Scream_Hurt;		
	}
}

// ThrownObjectBounceNoise: Plays the sound of a thrown object bouncing, at location, unless the one for that object is already playing.
static void ThrownObjectBounceNoise(int object_index,VECTORCH* location)
{
	static int QueenObjectSoundHandles[QUEEN_MAX_OBJECT]={SOUND_NOACTIVEINDEX,SOUND_NOACTIVEINDEX,SOUND_NOACTIVEINDEX,SOUND_NOACTIVEINDEX,SOUND_NOACTIVEINDEX,SOUND_NOACTIVEINDEX,SOUND_NOACTIVEINDEX,SOUND_NOACTIVEINDEX,SOUND_NOACTIVEINDEX,SOUND_NOACTIVEINDEX};
	GLOBALASSERT(location);

	QueenSoundOnEveryMachine(0,QSC_Object_Bounce,0,&QueenObjectSoundHandles[object_index],location);
}

// InitQueenBehaviour: Sets up a queen from the level file's data (bhdata): her command interface is cleared; a network game has no queen unless it plays the same as single player; she takes her shape and name from the data, gets a dynamics block, the NPC data of a queen, a data block starting in the command state, her model and her animations for hits and attacks, and her death target; if any part cannot be made she is removed.
void InitQueenBehaviour(void* bhdata, STRATEGYBLOCK *sbPtr)
{
	TOOLS_DATA_QUEEN *toolsData; 
	QUEEN_STATUS_BLOCK *queenStatus;
	int i;

	LOCALASSERT(sbPtr);
	LOCALASSERT(bhdata);
	toolsData = (TOOLS_DATA_QUEEN *)bhdata; 

	/* Reset command interface. */

	Queen_Next_Command=QM_Standby;

	/* A network game has no queen, unless it plays the same as single player */
	if(!SameAsSinglePlayer())
	{
		RemoveBehaviourStrategy(sbPtr);
		return;
	}

	/* make the assumption that the loader has initialised the strategy
	block sensibly...
	so just set the shapeIndex from the tools data & copy the name id*/
	sbPtr->shapeIndex = toolsData->shapeIndex;
	NameFromTheLevel(sbPtr, toolsData->nameID);

	/* create, initialise and attach a dynamics block */
	sbPtr->DynPtr = AllocateDynamicsBlock(DYNAMICS_TEMPLATE_SPRITE_NPC);
	if(sbPtr->DynPtr)
	{
		EULER zeroEuler = {0,0,0};
		DYNAMICSBLOCK *dynPtr = sbPtr->DynPtr;
      	dynPtr->PrevPosition = dynPtr->Position = toolsData->position;
		dynPtr->OrientEuler = zeroEuler;
		CreateEulerMatrix(&dynPtr->OrientEuler, &dynPtr->OrientMat);
		TransposeMatrixCH(&dynPtr->OrientMat);      		
		/* zero linear velocity in dynamics block */
		dynPtr->LinVelocity.vx = 0;
		dynPtr->LinVelocity.vy = 0;
		dynPtr->LinVelocity.vz = 0;
	
		dynPtr->UseDisplacement = 1;

		dynPtr->Displacement.vx = 0;
		dynPtr->Displacement.vy = 0;
		dynPtr->Displacement.vz = 0;

		dynPtr->Mass=60000; /* No knockback, please. */
	}
	else
	{
		RemoveBehaviourStrategy(sbPtr);
		return;
	}

	/* Initialise alien's stats */
	{
		NPC_DATA *NpcData;

		NpcData=GetThisNpcData(I_NPC_AlienQueen);
		LOCALASSERT(NpcData);
		sbPtr->SBDamageBlock.Health=NpcData->StartingStats.Health<<ONE_FIXED_SHIFT;
		sbPtr->SBDamageBlock.Armour=NpcData->StartingStats.Armour<<ONE_FIXED_SHIFT;
		sbPtr->SBDamageBlock.SB_H_flags=NpcData->StartingStats.SB_H_flags;

		
	}
	/* create, initialise and attach a predator-alien/queen data block */
	sbPtr->SBdataptr = (void *)AllocateMem(sizeof(QUEEN_STATUS_BLOCK));
	if(sbPtr->SBdataptr)
	{
		SECTION *root_section;
		
		queenStatus = (QUEEN_STATUS_BLOCK *)sbPtr->SBdataptr;

		// New memory holds whatever was there before
		memset(queenStatus, 0, sizeof(QUEEN_STATUS_BLOCK));
		NPC_InitMovementData(&(queenStatus->moveData));
		NPC_InitWanderData(&(queenStatus->wanderData));

   		sbPtr->integrity = QUEEN_STARTING_HEALTH;
		
		queenStatus->QueenState=QBS_Reconsider;
		queenStatus->current_move=QM_Standby;
		queenStatus->next_move=QM_Standby;
		queenStatus->fixed_foot=RightFoot;
		queenStatus->fixed_foot_section=NULL; //Stupid, but I wouldn't want in uninitialised.
		queenStatus->fixed_foot_oldpos.vx=0;
		queenStatus->fixed_foot_oldpos.vy=0;
		queenStatus->fixed_foot_oldpos.vz=0;

		queenStatus->TargetPos.vx=0;
		queenStatus->TargetPos.vy=0;
		queenStatus->TargetPos.vz=0;


		queenStatus->moveTimer = 0;

		for(i=0;i<SB_NAME_LENGTH;i++) queenStatus->death_target_ID[i] = toolsData->death_target_ID[i];
		queenStatus->death_target_sbptr=0;
		queenStatus->death_target_request=toolsData->death_target_request;

		// Nothing of her model is made yet, and she makes no sound yet, so if she's taken out below, there's nothing to
		// free or stop. (Her sound is set again further down, the same way.)
		queenStatus->HModelController.section_data=NULL;
		queenStatus->HModelController.Deltas=NULL;
		queenStatus->soundHandle=SOUND_NOACTIVEINDEX;

		root_section=GetNamedHierarchyFromLibrary("queen","Template");

		if (!NpcModelIsLoaded(root_section, "a queen the level places", "queen", "Template"))
		{
			RemoveBehaviourStrategy(sbPtr);
			return;
		}

		Create_HModel(&queenStatus->HModelController,root_section);
		InitHModelSequence(&queenStatus->HModelController,
			(int)HMSQT_QueenRightStanceTemplate,
			(int)QRSTSS_Standard,
			ONE_FIXED);
		queenStatus->HModelController.Looped=1;

		queenStatus->attack_delta=Add_Delta_Sequence(&queenStatus->HModelController,"attack",
			(int)HMSQT_QueenRightStanceTemplate,(int)QRSTSS_LeftSwipe,Queen_Step_Time);
		if (queenStatus->attack_delta) {
			queenStatus->attack_delta->Playing=0;
		}

		queenStatus->hit_delta=Add_Delta_Sequence(&queenStatus->HModelController,"hit",
			(int)HMSQT_QueenRightStanceTemplate,(int)QRSTSS_LeftHit,Queen_Step_Time);
		if (queenStatus->hit_delta) {
			queenStatus->hit_delta->Playing=0;
		}

		queenStatus->TempTarget=FALSE;
		queenStatus->CurrentQueenObject=-1;
		queenStatus->QueenObjectBias=1;
		if(!stricmp(LevelName,"hangar"))
		{
			queenStatus->QueenPlayerBias=1;
		}
		else
		{
			//int he predator version , make it more likely for the queen to go after the player
			queenStatus->QueenPlayerBias=5;
		}
		Queen_SetTarget(queenStatus, Player->ObStrategyBlock);
		queenStatus->QueenTauntTimer=0;
		queenStatus->QueenFireTimer=0;
		
		queenStatus->LastVelocity.vx=0;
		queenStatus->LastVelocity.vy=0;
		queenStatus->LastVelocity.vz=0;

		queenStatus->BeenInAirlock=FALSE;
		queenStatus->QueenActivated=FALSE;

		queenStatus->soundHandle=SOUND_NOACTIVEINDEX;

		
		NumQueenObjects=-1;

		if(AvP.PlayerType==I_Marine)
		{
				MakeNonFragable(&queenStatus->HModelController);
		}

		queenStatus->AttackDoneItsDamage = FALSE;
	
	}		   	   	   	   
	else
	{
		GLOBALASSERT(0);
		RemoveBehaviourStrategy(sbPtr);
		return;
	}

}

// QueenPlayingStunAnimation: Whether the queen is still playing the animation of being stunned by an explosion.
static BOOL QueenPlayingStunAnimation(HMODELCONTROLLER* HModelController)
{
	GLOBALASSERT(HModelController);

	return(HModelController->Sequence_Type==HMSQT_QueenGeneral &&
		   HModelController->Sub_Sequence==QGSS_Explosion_Stun &&
		   !HModelAnimation_IsFinished(HModelController));
	
}

// SetQueenFoot: Plants one of the queen's feet (left or right): its place is remembered, and the queen's walking is worked out from how far it moves from there (SetQueenMovement_FromFoot).
void SetQueenFoot(STRATEGYBLOCK *sbPtr, QUEEN_FOOT foot) {

	QUEEN_STATUS_BLOCK *queenStatusPointer;
	DISPLAYBLOCK *dPtr;

	queenStatusPointer=(QUEEN_STATUS_BLOCK *)(sbPtr->SBdataptr);    
	dPtr=sbPtr->SBdptr;
	GLOBALASSERT(dPtr);

	ProveHModel(dPtr->HModelControlBlock,dPtr);

	switch (foot) {
		case (LeftFoot):
			queenStatusPointer->fixed_foot=LeftFoot;
			queenStatusPointer->fixed_foot_section=GetThisSectionData(queenStatusPointer->HModelController.section_data,
				"left foot");
			// the foot is a named part of the model and may be missing: SetQueenMovement_FromFoot allows for that too
			if (queenStatusPointer->fixed_foot_section) {
				queenStatusPointer->fixed_foot_oldpos=queenStatusPointer->fixed_foot_section->World_Offset;
			}
			break;
		case (RightFoot):
			queenStatusPointer->fixed_foot=RightFoot;
			queenStatusPointer->fixed_foot_section=GetThisSectionData(queenStatusPointer->HModelController.section_data,
				"right foot");
			// the foot is a named part of the model and may be missing: SetQueenMovement_FromFoot allows for that too
			if (queenStatusPointer->fixed_foot_section) {
				queenStatusPointer->fixed_foot_oldpos=queenStatusPointer->fixed_foot_section->World_Offset;
			}
			break;
		default:
			GLOBALASSERT(0);
			break;
	}
	
}


// MakeQueenNear: Makes the queen drawn: a display block for it, at her place and turn, with her model; if none can be made she stays far.
void MakeQueenNear(STRATEGYBLOCK *sbPtr)
{
	extern MODULEMAPBLOCK AlienDefaultMap;
	MODULE tempModule;
	DISPLAYBLOCK *dPtr;
	DYNAMICSBLOCK *dynPtr = sbPtr->DynPtr;
	QUEEN_STATUS_BLOCK *queenStatusPointer= (QUEEN_STATUS_BLOCK *)(sbPtr->SBdataptr);    

	/* This should only be called once! */

    LOCALASSERT(queenStatusPointer);
    LOCALASSERT(dynPtr);
	LOCALASSERT(sbPtr->SBdptr == NULL);

	AlienDefaultMap.MapShape = sbPtr->shapeIndex;
	tempModule.m_mapptr = &AlienDefaultMap;
	tempModule.m_sbptr = (STRATEGYBLOCK*)NULL;
	tempModule.m_numlights = 0;
	tempModule.m_lightarray = (struct lightblock *)0;	
	tempModule.m_extraitemdata = (struct extraitemdata *)0;
	tempModule.m_dptr=NULL;
	AllocateModuleObject(&tempModule); 
	dPtr = tempModule.m_dptr;

	// The game can run out of room for things to draw. Like every other NPC, she stays far and it tries again next frame.
	if(dPtr==NULL) return;
		
	sbPtr->SBdptr = dPtr;
	dPtr->ObStrategyBlock = sbPtr;
	dPtr->ObMyModule = NULL;					
                            
	
	/*Copy extents from the collision extents in extents.c*/
	dPtr->ObMinX=-CollisionExtents[CE_QUEEN].CollisionRadius;
	dPtr->ObMaxX=CollisionExtents [CE_QUEEN].CollisionRadius;
	dPtr->ObMinZ=-CollisionExtents[CE_QUEEN].CollisionRadius;
	dPtr->ObMaxZ=CollisionExtents [CE_QUEEN].CollisionRadius;
	dPtr->ObMinY=CollisionExtents [CE_QUEEN].CrouchingTop;
	dPtr->ObMaxY=CollisionExtents [CE_QUEEN].Bottom;
	dPtr->ObRadius = 1000;
	/* also need to initialise positional information in the new display block, 
	from the existing dynamics block.
	NB this necessary because this function is (usually) called between the 
	dynamics and rendering systems so it is not initialised by the dynamics 
	system the first frame it is drawn. */
	dPtr->ObWorld = dynPtr->Position;
	dPtr->ObEuler = dynPtr->OrientEuler;
	dPtr->ObMat = dynPtr->OrientMat;

	/* init state timers */

	/* zero linear velocity in dynamics block */
	dynPtr->LinVelocity.vx = 0;
	dynPtr->LinVelocity.vy = 0;
	dynPtr->LinVelocity.vz = 0;

	/* initialise our sequence data */
	dPtr->HModelControlBlock=&queenStatusPointer->HModelController;

	SetQueenFoot(sbPtr,RightFoot);

	/* Calls ProveHModel. */

}  

// MakeQueenFar: Takes the queen's display block away and sets her velocity to 0.
void MakeQueenFar(STRATEGYBLOCK *sbPtr) {

	/* get the queen's status block */
	int i;
	QUEEN_STATUS_BLOCK *queenStatusPointer= (QUEEN_STATUS_BLOCK *)(sbPtr->SBdataptr);    

	LOCALASSERT(sbPtr);
    LOCALASSERT(queenStatusPointer);
	LOCALASSERT(sbPtr->SBdptr != NULL);

	/* get rid of the displayblock */
	if(sbPtr->SBdptr)
	{
		i = DestroyActiveObject(sbPtr->SBdptr);
		LOCALASSERT(i==0);
		sbPtr->SBdptr = NULL;
	}

	/* zero linear velocity in dynamics block */
	LOCALASSERT(sbPtr->DynPtr);
	sbPtr->DynPtr->LinVelocity.vx = 0;
	sbPtr->DynPtr->LinVelocity.vy = 0;
	sbPtr->DynPtr->LinVelocity.vz = 0;

}


// SetQueenMovement_FromFoot: Sets the queen's velocity from how far her planted foot has moved since last frame: she is moved the other way so that the foot stays still. A model with no such foot gives her nothing to move by.
void SetQueenMovement_FromFoot(STRATEGYBLOCK *sbPtr) {

	QUEEN_STATUS_BLOCK *queenStatusPointer;
	VECTORCH delta_offset,real_pos;
	DISPLAYBLOCK *dPtr;
	
	
	queenStatusPointer=(QUEEN_STATUS_BLOCK *)(sbPtr->SBdataptr);    

	dPtr=sbPtr->SBdptr;
	GLOBALASSERT(dPtr);

	// a model with no foot gives her nothing to move by, and this also covers one read from a save
	if (!queenStatusPointer->fixed_foot_section) {
		return;
	}

	real_pos=queenStatusPointer->fixed_foot_section->World_Offset;

	ProveHModel(dPtr->HModelControlBlock,dPtr);

	delta_offset.vx=queenStatusPointer->fixed_foot_oldpos.vx-queenStatusPointer->fixed_foot_section->World_Offset.vx;
	delta_offset.vy=0;//queenStatusPointer->fixed_foot_oldpos.vy-queenStatusPointer->fixed_foot_section->World_Offset.vy;
	delta_offset.vz=queenStatusPointer->fixed_foot_oldpos.vz-queenStatusPointer->fixed_foot_section->World_Offset.vz;

	#if 1	
	delta_offset.vx=DIV_FIXED(delta_offset.vx,NormalFrameTime);
	delta_offset.vy=0;//DIV_FIXED(delta_offset.vy,NormalFrameTime);
	delta_offset.vz=DIV_FIXED(delta_offset.vz,NormalFrameTime);

	sbPtr->DynPtr->LinVelocity.vx=delta_offset.vx;
	sbPtr->DynPtr->LinVelocity.vy=delta_offset.vy;
	sbPtr->DynPtr->LinVelocity.vz=delta_offset.vz;

	{
		int facex;
		int facez;
		facex=sbPtr->DynPtr->OrientMat.mat31;
		facez=sbPtr->DynPtr->OrientMat.mat33;

		if((MUL_FIXED(facex,sbPtr->DynPtr->LinVelocity.vx)+MUL_FIXED(facez,sbPtr->DynPtr->LinVelocity.vz))<0)
		{
			//don't want queen to move backwards
			sbPtr->DynPtr->LinVelocity.vx = 0;		
			sbPtr->DynPtr->LinVelocity.vy = 0;
			sbPtr->DynPtr->LinVelocity.vz = 0;
			
			switch (queenStatusPointer->fixed_foot) 
			{
				case (LeftFoot):
					SetQueenFoot(sbPtr,LeftFoot);
					break;
				case (RightFoot):
					SetQueenFoot(sbPtr,RightFoot);
 					break;
				default:
					GLOBALASSERT(0);
					break;
			}
				
		}
		
	}
	#elif 1
	sbPtr->DynPtr->Displacement.vx = delta_offset.vx;
	sbPtr->DynPtr->Displacement.vy = delta_offset.vy;
	sbPtr->DynPtr->Displacement.vz = delta_offset.vz;

	//PrintDebuggingText("Displacement = %d %d %d\n",delta_offset.vx,delta_offset.vy,delta_offset.vz);
	//
	//LOGDXFMT(("New Foot Frame.\nFoot OldPos = %d %d %d.\nFoot NewPos = %d %d %d\nFoot Current Pos = %d %d %d.\nDisplacement = %d %d %d.\n\n",
	//	queenStatusPointer->fixed_foot_oldpos.vx,queenStatusPointer->fixed_foot_oldpos.vy,queenStatusPointer->fixed_foot_oldpos.vz,
	//	real_pos.vx,real_pos.vy,real_pos.vz,
	//	queenStatusPointer->fixed_foot_section->World_Offset.vx,queenStatusPointer->fixed_foot_section->World_Offset.vy,
	//	queenStatusPointer->fixed_foot_section->World_Offset.vz,delta_offset.vx,delta_offset.vy,delta_offset.vz));
	//
	//sbPtr->DynPtr->Displacement.vx = 0;
	//sbPtr->DynPtr->Displacement.vy = 0;
	//sbPtr->DynPtr->Displacement.vz = 200;

	#else
	sbPtr->DynPtr->Position.vx += delta_offset.vx;
	sbPtr->DynPtr->Position.vy += delta_offset.vy;
	sbPtr->DynPtr->Position.vz += delta_offset.vz;
	
	#endif
}

// QueenMove_Standby: Runs one frame of the queen standing: still, with no velocity, in the standing animation of the stance she is in, unless she is playing the stun animation.
void QueenMove_Standby(STRATEGYBLOCK *sbPtr) {

	QUEEN_STATUS_BLOCK *queenStatusPointer;

	/* Verify correct sequence. */

	queenStatusPointer=(QUEEN_STATUS_BLOCK *)(sbPtr->SBdataptr);    
	
	sbPtr->DynPtr->LinVelocity.vx = 0;
	sbPtr->DynPtr->LinVelocity.vy = 0;
	sbPtr->DynPtr->LinVelocity.vz = 0;

	if(queenStatusPointer->PlayingHitDelta)
	{
		if(QueenPlayingStunAnimation(&queenStatusPointer->HModelController))
		{
			//queen is in the process of playing stun animation
			return;
		}
	}
	
	if(queenStatusPointer->moveTimer==0)
	{
		//start tweening to standing position
		switch(queenStatusPointer->fixed_foot)
		{
			case (LeftFoot) :
				SetQueenShapeAnimSequence_Core(sbPtr,HMSQT_QueenLeftStanceTemplate,
					(int)QLSTSS_Standard,-1,ONE_FIXED>>2);
				break;
			case (RightFoot) :
				SetQueenShapeAnimSequence_Core(sbPtr,HMSQT_QueenRightStanceTemplate,
					(int)QRSTSS_Standard,-1,ONE_FIXED>>2);
				break;
			default:
				GLOBALASSERT(0);
				break;
		}
		queenStatusPointer->moveTimer=1;
	}

}

// QueenMove_StepForward: Runs one frame of the queen's step forward: the step animation of her stance, moving her from the planted foot; at the end she is standing in the other stance.
void QueenMove_StepForward(STRATEGYBLOCK *sbPtr) {

	QUEEN_STATUS_BLOCK *queenStatusPointer;

	/* First movement function. */

	queenStatusPointer=(QUEEN_STATUS_BLOCK *)(sbPtr->SBdataptr);    

	GLOBALASSERT(queenStatusPointer->current_move==QM_StepForward);	

	if (queenStatusPointer->moveTimer==0) {
		/* Do setup. */
		int tweeiningtime=(ONE_FIXED>>3);
				
		switch (queenStatusPointer->fixed_foot) {
			case (LeftFoot):
				SetQueenFoot(sbPtr,LeftFoot);
				SetQueenShapeAnimSequence_Core(sbPtr,HMSQT_QueenLeftStanceTemplate,
					(int)QLSTSS_Forward_L2R,Queen_Step_Time,tweeiningtime);
				break;
			case (RightFoot):
				SetQueenFoot(sbPtr,RightFoot);
				SetQueenShapeAnimSequence_Core(sbPtr,HMSQT_QueenRightStanceTemplate,
					(int)QRSTSS_Forward_R2L,Queen_Step_Time,tweeiningtime);
				break;
			default:
				GLOBALASSERT(0);
				break;
		}
	}
	
	if (queenStatusPointer->HModelController.Tweening==Controller_NoTweening) {
		GLOBALASSERT(queenStatusPointer->HModelController.Looped==0);
	}

	/* Now... move forward? */

	SetQueenMovement_FromFoot(sbPtr);

	if ((queenStatusPointer->HModelController.Tweening==Controller_NoTweening)
		&&(queenStatusPointer->HModelController.sequence_timer==(ONE_FIXED-1))) {
		queenStatusPointer->current_move=QM_Standby;
		switch (queenStatusPointer->fixed_foot) {
			case (LeftFoot):
				SetQueenFoot(sbPtr,RightFoot);
				break;
			case (RightFoot):
				SetQueenFoot(sbPtr,LeftFoot);
				break;
			default:
				GLOBALASSERT(0);
				break;
		}
	}

	queenStatusPointer->moveTimer+=NormalFrameTime;

}

// QueenMove_StepBack: Runs one frame of the queen's step back: the step animation of her stance, moving her from the planted foot; at the end she is standing in the other stance.
void QueenMove_StepBack(STRATEGYBLOCK *sbPtr) {

	QUEEN_STATUS_BLOCK *queenStatusPointer;

	/* First movement function. */

	queenStatusPointer=(QUEEN_STATUS_BLOCK *)(sbPtr->SBdataptr);    

	GLOBALASSERT(queenStatusPointer->current_move==QM_StepBack);	

	if (queenStatusPointer->moveTimer==0) {
		/* Do setup. */
		int tweeiningtime=(ONE_FIXED>>3);
				
		switch (queenStatusPointer->fixed_foot) {
			case (LeftFoot):
				SetQueenFoot(sbPtr,RightFoot);
				/* Wrong Foot w.r.t. Forward. */
				SetQueenShapeAnimSequence_Core(sbPtr,HMSQT_QueenLeftStanceFull,
					(int)QLSFSS_Backward_L2R,Queen_Step_Time,tweeiningtime);
				break;
			case (RightFoot):
				SetQueenFoot(sbPtr,LeftFoot);
				/* Wrong Foot w.r.t. Forward. */
				SetQueenShapeAnimSequence_Core(sbPtr,HMSQT_QueenRightStanceFull,
					(int)QRSFSS_Backward_R2L,Queen_Step_Time,tweeiningtime);
				break;
			default:
				GLOBALASSERT(0);
				break;
		}
	}
	
	if (queenStatusPointer->HModelController.Tweening==Controller_NoTweening) {
		GLOBALASSERT(queenStatusPointer->HModelController.Looped==0);
	}

	/* Now... move forward? */

	SetQueenMovement_FromFoot(sbPtr);

	queenStatusPointer->moveTimer+=NormalFrameTime;

	if ((queenStatusPointer->HModelController.Tweening==Controller_NoTweening)
		&&(queenStatusPointer->HModelController.sequence_timer==(ONE_FIXED-1))) {
	 	queenStatusPointer->current_move=QM_Standby;
		/* Already changed foot. */
	}


}

// QueenMove_TurnLeft: Runs one frame of the queen turning left: the turn animation of her stance, turning her on the spot at Queen_Turn_Rate; at the end she is standing.
void QueenMove_TurnLeft(STRATEGYBLOCK *sbPtr) {

	QUEEN_STATUS_BLOCK *queenStatusPointer;

	/* First movement function. */

	queenStatusPointer=(QUEEN_STATUS_BLOCK *)(sbPtr->SBdataptr);    

	GLOBALASSERT(queenStatusPointer->current_move==QM_TurnLeft);	

	if (queenStatusPointer->moveTimer==0) {
		/* Do setup. */
		int tweeiningtime=(ONE_FIXED>>3);
				
		switch (queenStatusPointer->fixed_foot) {
			case (LeftFoot):
				SetQueenFoot(sbPtr,LeftFoot);
				SetQueenShapeAnimSequence_Core(sbPtr,HMSQT_QueenLeftStanceFull,
					(int)QLSFSS_Forward_L2R,Queen_Step_Time,tweeiningtime);
				break;
			case (RightFoot):
				SetQueenFoot(sbPtr,RightFoot);
				SetQueenShapeAnimSequence_Core(sbPtr,HMSQT_QueenRightStanceFull,
					(int)QRSFSS_Forward_R2L,Queen_Step_Time,tweeiningtime);
				break;
			default:
				GLOBALASSERT(0);
				break;
		}
	}
	
	if (queenStatusPointer->HModelController.Tweening==Controller_NoTweening) {
		GLOBALASSERT(queenStatusPointer->HModelController.Looped==0);
	}

	/* Now... turn left. */

	{

		VECTORCH left90;
		DISPLAYBLOCK *dPtr;

		dPtr=sbPtr->SBdptr;
		GLOBALASSERT(dPtr);

		ProveHModel(dPtr->HModelControlBlock,dPtr);

		left90.vx=-sbPtr->DynPtr->OrientMat.mat11;
		left90.vy=-sbPtr->DynPtr->OrientMat.mat12;
		left90.vz=-sbPtr->DynPtr->OrientMat.mat13;

		#if 1
		NPCOrientateToVector(sbPtr, &left90,Queen_Turn_Rate,NULL);

		SetQueenMovement_FromFoot(sbPtr);
		#else
		{
			VECTORCH localOffset;
			VECTORCH version1,version2;
			//MATRIXCH WtoL;
	
			ProveHModel(dPtr->HModelControlBlock,dPtr);

			localOffset.vx=queenStatusPointer->fixed_foot_section->World_Offset.vx-sbPtr->DynPtr->Position.vx;
			localOffset.vy=queenStatusPointer->fixed_foot_section->World_Offset.vy-sbPtr->DynPtr->Position.vy;
			localOffset.vz=queenStatusPointer->fixed_foot_section->World_Offset.vz-sbPtr->DynPtr->Position.vz;
		
			//WtoL=sbPtr->DynPtr->OrientMat;
			//TransposeMatrixCH(&WtoL);
			
			//RotateVector(&localOffset,&WtoL);

			PrintDebuggingText("localOffset = %d %d %d\n",localOffset.vx,
				localOffset.vy,localOffset.vz);

			NPCOrientateToVector(sbPtr, &left90,Queen_Turn_Rate,&localOffset);

			//version1=sbPtr->DynPtr->Displacement;
			//SetQueenMovement_FromFoot(sbPtr);
			//version2=sbPtr->DynPtr->Displacement;
			// 
			//LOGDXFMT(("Displacement V1 = %d %d %d\nDisplacement V2 = %d %d %d\n",
			//	version1.vx,version1.vy,version1.vz,
			//	version2.vx,version2.vy,version2.vz));
		}
		#endif

	}

	if ((queenStatusPointer->HModelController.Tweening==Controller_NoTweening)
		&&(queenStatusPointer->HModelController.sequence_timer==(ONE_FIXED-1))) {

		queenStatusPointer->current_move=QM_Standby;

		switch (queenStatusPointer->fixed_foot) {
			case (LeftFoot):
				SetQueenFoot(sbPtr,RightFoot);
				break;
			case (RightFoot):
				SetQueenFoot(sbPtr,LeftFoot);
				break;
			default:
				GLOBALASSERT(0);
				break;
		}
	}

	queenStatusPointer->moveTimer+=NormalFrameTime;

}

// QueenMove_TurnRight: Runs one frame of the queen turning right: the turn animation of her stance, turning her on the spot at Queen_Turn_Rate; at the end she is standing.
void QueenMove_TurnRight(STRATEGYBLOCK *sbPtr) {

	QUEEN_STATUS_BLOCK *queenStatusPointer;

	/* First movement function. */

	queenStatusPointer=(QUEEN_STATUS_BLOCK *)(sbPtr->SBdataptr);    

	GLOBALASSERT(queenStatusPointer->current_move==QM_TurnRight);	

	if (queenStatusPointer->moveTimer==0) {
		/* Do setup. */
		int tweeiningtime=(ONE_FIXED>>3);
				
		switch (queenStatusPointer->fixed_foot) {
			case (LeftFoot):
				SetQueenFoot(sbPtr,LeftFoot);
				SetQueenShapeAnimSequence_Core(sbPtr,HMSQT_QueenLeftStanceFull,
					(int)QLSFSS_Forward_L2R,Queen_Step_Time,tweeiningtime);
				break;
			case (RightFoot):
				SetQueenFoot(sbPtr,RightFoot);
				SetQueenShapeAnimSequence_Core(sbPtr,HMSQT_QueenRightStanceFull,
					(int)QRSFSS_Forward_R2L,Queen_Step_Time,tweeiningtime);
				break;
			default:
				GLOBALASSERT(0);
				break;
		}
	}
	
	if (queenStatusPointer->HModelController.Tweening==Controller_NoTweening) {
		GLOBALASSERT(queenStatusPointer->HModelController.Looped==0);
	}

	/* Now... turn right. */

	{

		VECTORCH right90;
		DISPLAYBLOCK *dPtr;

		dPtr=sbPtr->SBdptr;
		GLOBALASSERT(dPtr);

		ProveHModel(dPtr->HModelControlBlock,dPtr);

		right90.vx=sbPtr->DynPtr->OrientMat.mat11;
		right90.vy=sbPtr->DynPtr->OrientMat.mat12;
		right90.vz=sbPtr->DynPtr->OrientMat.mat13;

		NPCOrientateToVector(sbPtr, &right90,Queen_Turn_Rate,NULL);

		SetQueenMovement_FromFoot(sbPtr);

	}

	if ((queenStatusPointer->HModelController.Tweening==Controller_NoTweening)
		&&(queenStatusPointer->HModelController.sequence_timer==(ONE_FIXED-1))) {

		queenStatusPointer->current_move=QM_Standby;

		switch (queenStatusPointer->fixed_foot) {
			case (LeftFoot):
				SetQueenFoot(sbPtr,RightFoot);
				break;
			case (RightFoot):
				SetQueenFoot(sbPtr,LeftFoot);
				break;
			default:
				GLOBALASSERT(0);
				break;
		}
	}

	queenStatusPointer->moveTimer+=NormalFrameTime;

}

// SetQueenShapeAnimSequence_Core: Starts the queen's animation: sequence set type, animation subtype, of length length, tweened over tweeningtime (none if it is 0 or less).
void SetQueenShapeAnimSequence_Core(STRATEGYBLOCK *sbPtr,HMODEL_SEQUENCE_TYPES type, int subtype, int length, int tweeningtime)
{

	QUEEN_STATUS_BLOCK *queenStatus=(QUEEN_STATUS_BLOCK *)(sbPtr->SBdataptr);

	GLOBALASSERT(length!=0);

	if (tweeningtime<=0) {
		InitHModelSequence(&queenStatus->HModelController,(int)type,subtype,length);
		queenStatus->HModelController.Looped=0;
	} else {
		InitHModelTweening(&queenStatus->HModelController, tweeningtime, (int)type,subtype,length, 0);
		queenStatus->HModelController.Looped=0;
	}
}

// QueenMove_ComeToPoint: Runs one frame of the queen coming to a place (TargetPos): she turns to face it and takes steps towards it; when she is there she stands.
void QueenMove_ComeToPoint(STRATEGYBLOCK *sbPtr) {

	QUEEN_STATUS_BLOCK *queenStatusPointer;
	VECTORCH vectotarget;

	/* Complex movement function. */

	queenStatusPointer=(QUEEN_STATUS_BLOCK *)(sbPtr->SBdataptr);    

	GLOBALASSERT(queenStatusPointer->current_move==QM_ComeToPoint);	

	if (queenStatusPointer->moveTimer==0) {
		/* Do setup. */
		int tweeiningtime=0;
				
		switch (queenStatusPointer->fixed_foot) {
			case (LeftFoot):
				SetQueenFoot(sbPtr,LeftFoot);
				SetQueenShapeAnimSequence_Core(sbPtr,HMSQT_QueenLeftStanceFull,
					(int)QLSFSS_Forward_L2R,Queen_Step_Time,tweeiningtime);
				break;
			case (RightFoot):
				SetQueenFoot(sbPtr,RightFoot);
				SetQueenShapeAnimSequence_Core(sbPtr,HMSQT_QueenRightStanceFull,
					(int)QRSFSS_Forward_R2L,Queen_Step_Time,tweeiningtime);
				break;
			default:
				GLOBALASSERT(0);
				break;
		}
	}
	
	if (queenStatusPointer->HModelController.Tweening==Controller_NoTweening) {
		GLOBALASSERT(queenStatusPointer->HModelController.Looped==0);
	}
	
	vectotarget.vx=queenStatusPointer->TargetPos.vx-sbPtr->DynPtr->Position.vx;
	vectotarget.vy=queenStatusPointer->TargetPos.vy-sbPtr->DynPtr->Position.vy;
	vectotarget.vz=queenStatusPointer->TargetPos.vz-sbPtr->DynPtr->Position.vz;

	/* Now... turn to face. */

	{

		DISPLAYBLOCK *dPtr;

		dPtr=sbPtr->SBdptr;
		GLOBALASSERT(dPtr);

		ProveHModel(dPtr->HModelControlBlock,dPtr);

		NPCOrientateToVector(sbPtr, &vectotarget,Queen_Turn_Rate,NULL);

		SetQueenMovement_FromFoot(sbPtr);

	}


	queenStatusPointer->moveTimer+=NormalFrameTime;

	if ((queenStatusPointer->HModelController.Tweening==Controller_NoTweening)
		&&(queenStatusPointer->HModelController.sequence_timer==(ONE_FIXED-1))) {

		int range;
		/* Comsider next step. */
		
		range=Approximate3dMagnitude(&vectotarget);

		if (range<5000) {
			queenStatusPointer->current_move=QM_Standby;
		} else {
			queenStatusPointer->moveTimer=0;
		}

		switch (queenStatusPointer->fixed_foot) {
			case (LeftFoot):
				SetQueenFoot(sbPtr,RightFoot);
				break;
			case (RightFoot):
				SetQueenFoot(sbPtr,LeftFoot);
				break;
			default:
				GLOBALASSERT(0);
				break;
		}
	}

}

#if 1
// QueenMove_Walk: Runs one frame of the queen walking to a place (TargetPos): she turns to face it and walks, planting one foot and moving from it, changing foot when the animation says so, and she can only start from the left foot (from the right she first closes in). She goes into a charge when the place is far, and stops when she is there.
void QueenMove_Walk(STRATEGYBLOCK *sbPtr) {

	QUEEN_STATUS_BLOCK *queenStatusPointer;
	BOOL ChangingFoot=FALSE;

	/* Very complex movement function... */

	queenStatusPointer=(QUEEN_STATUS_BLOCK *)(sbPtr->SBdataptr);    

	GLOBALASSERT(queenStatusPointer->current_move==QM_ComeToPoint);	

	if (queenStatusPointer->moveTimer==0) {
		/* Do setup. */
		int tweeiningtime=(Queen_Step_Time>>2);
				
		switch (queenStatusPointer->fixed_foot) {
			case (LeftFoot):
				SetQueenFoot(sbPtr,LeftFoot);
				SetQueenShapeAnimSequence_Core(sbPtr,HMSQT_QueenGeneral,
					(int)QGSS_Walk,-1,tweeiningtime);
				queenStatusPointer->HModelController.LoopAfterTweening=1;
				queenStatusPointer->moveTimer=1; /* It's something of a state flag here. */

				break;
			case (RightFoot):
				/* Argh! Can't start from right foot! */
				queenStatusPointer->current_move=QM_Close;
				queenStatusPointer->moveTimer=0;
				queenStatusPointer->next_move=QM_ComeToPoint;
				return;
				break;
			default:
				GLOBALASSERT(0);
				break;
		}
	}
	

	/* Check for change foot? */

	if (queenStatusPointer->HModelController.Tweening==Controller_NoTweening) {
		if (queenStatusPointer->HModelController.keyframe_flags) 
		{
			if (queenStatusPointer->HModelController.keyframe_flags & 1) 
			{
				SetQueenFoot(sbPtr,LeftFoot);
				ChangingFoot=TRUE;
			}
			if (queenStatusPointer->HModelController.keyframe_flags & 2) 
			{
				SetQueenFoot(sbPtr,RightFoot);
				ChangingFoot=TRUE;
			}
			if(queenStatusPointer->moveTimer==1) queenStatusPointer->moveTimer=3;
		}
		
		HModel_SetToolsRelativeSpeed(&queenStatusPointer->HModelController,(512*ONE_FIXED)/QUEEN_WALK_SPEED);

	}

	/* Now... turn to face. */

	{

		DISPLAYBLOCK *dPtr;

		dPtr=sbPtr->SBdptr;
		GLOBALASSERT(dPtr);

		//ProveHModel(dPtr->HModelControlBlock,dPtr);

		NPCOrientateToVector(sbPtr, &queenStatusPointer->VectToTarget,Queen_Turn_Rate,NULL);

		//SetQueenMovement_FromFoot(sbPtr);
		
		if (queenStatusPointer->moveTimer!=2) 
		{
			if(queenStatusPointer->moveTimer==1)
			{
				SetQueenMovement_FromFoot(sbPtr);
			}
			else
			{
				VECTORCH velocity;
	
				velocity.vx=sbPtr->DynPtr->OrientMat.mat31;
				velocity.vy=0;
				velocity.vz=sbPtr->DynPtr->OrientMat.mat33;

				if ( (velocity.vx==0) && (velocity.vy==0) && (velocity.vz==0) ) {
					sbPtr->DynPtr->LinVelocity.vx = 0;		
					sbPtr->DynPtr->LinVelocity.vy = 0;
					sbPtr->DynPtr->LinVelocity.vz = 0;
					return;			
				}

				Normalise(&velocity);
		
				//walkSpeed=DIV_FIXED(Queen_Walk_Step_Speed,Queen_Walk_Rate);

				sbPtr->DynPtr->LinVelocity.vx = MUL_FIXED(velocity.vx,QUEEN_WALK_SPEED);
				sbPtr->DynPtr->LinVelocity.vy = MUL_FIXED(velocity.vy,QUEEN_WALK_SPEED);
				sbPtr->DynPtr->LinVelocity.vz = MUL_FIXED(velocity.vz,QUEEN_WALK_SPEED);
			}

		}
		

	}

	/* Consider exit state. */

	if ((queenStatusPointer->HModelController.Tweening==Controller_NoTweening)
		&&(queenStatusPointer->moveTimer==2)) {
		
		/* Finished coming to a stop. */

		queenStatusPointer->current_move=QM_Standby;
		queenStatusPointer->next_move=QM_Standby;
		queenStatusPointer->moveTimer=0;

		switch (queenStatusPointer->fixed_foot) {
			case (RightFoot):
				SetQueenFoot(sbPtr,RightFoot);
				break;
			case (LeftFoot):
				SetQueenFoot(sbPtr,LeftFoot);
				break;
			default:
				GLOBALASSERT(0);
				break;
		}

		/* Would you believe the end's in the middle? :-) */

	}
	

	//only check for exiting charge , when changing foot
	{
		int range;
		QueenCalculateTargetInfo(sbPtr);
		range=queenStatusPointer->TargetDistance;

		if(range<3000)
		{
			queenStatusPointer->next_move=QM_Close;
		}
		if(ChangingFoot)
		{
			if(queenStatusPointer->PlayingHitDelta)
			{
				queenStatusPointer->HModelController.Playing=0;
				queenStatusPointer->current_move=QM_Standby;
				queenStatusPointer->moveTimer=0;
				queenStatusPointer->next_move=QM_Standby;
				return;
			}
			
			if(queenStatusPointer->moveTimer!=2)
			{

				if (queenStatusPointer->next_move!=QM_Standby && queenStatusPointer->next_move!=QM_ComeToPoint) 
				{
					//exit without tweening to stopped position
					queenStatusPointer->HModelController.Playing=0;
					queenStatusPointer->current_move=queenStatusPointer->next_move;
					queenStatusPointer->next_move=QM_Standby;
					queenStatusPointer->moveTimer=0;

				}
				#if 0
				else if(range<3000)
				{
					//come to a stop
					/* Begin exit. */
					int tweeiningtime=(Queen_Step_Time>>2);
	
					queenStatusPointer->moveTimer=2; /* It's something of a state flag here. */
	
					switch (queenStatusPointer->fixed_foot) {
						case (RightFoot):
							SetQueenShapeAnimSequence_Core(sbPtr,HMSQT_QueenRightStanceTemplate,
								(int)QRSTSS_Standard,(Queen_Step_Time<<1),tweeiningtime);
							break;
						case (LeftFoot):
							SetQueenShapeAnimSequence_Core(sbPtr,HMSQT_QueenLeftStanceTemplate,
								(int)QLSTSS_Standard,(Queen_Step_Time<<1),tweeiningtime);
							break;
						default:
							GLOBALASSERT(0);
							break;
					}
			
					queenStatusPointer->HModelController.LoopAfterTweening=0;
				}
				#endif
				else if(range>10000 && queenStatusPointer->fixed_foot==LeftFoot && !PlayerInTrench)
				{
					//go into a charge
					queenStatusPointer->current_move=QM_Charge;
					queenStatusPointer->next_move=QM_Standby;
					queenStatusPointer->moveTimer=0;
				
				}
				if(range<5000)
				{
					/*if the queen is near but facing the wrong way need to go into close mode
					(turning circle is too large in walk mode)  */


					if (queenStatusPointer->TargetDirection.vz<queenStatusPointer->TargetDirection.vx || 
					    queenStatusPointer->TargetDirection.vz<-queenStatusPointer->TargetDirection.vx) 
					{

						//need to switch to close mode
						queenStatusPointer->HModelController.Playing=0;
						queenStatusPointer->current_move=QM_Close;
						queenStatusPointer->moveTimer=0;
						queenStatusPointer->next_move=QM_Standby;
						return;
					}
				}

			}
		}
	}

}
#else
// QueenMove_Walk: An older version of QueenMove_Walk, left out of the build by the #if above it.
void QueenMove_Walk(STRATEGYBLOCK *sbPtr) {

	QUEEN_STATUS_BLOCK *queenStatusPointer;
	VECTORCH vectotarget;

	/* Very complex movement function... */

	queenStatusPointer=(QUEEN_STATUS_BLOCK *)(sbPtr->SBdataptr);    

	GLOBALASSERT(queenStatusPointer->current_move==QM_ComeToPoint);	

	if (queenStatusPointer->moveTimer==0) {
		/* Do setup. */
		int tweeiningtime=(Queen_Step_Time>>2);
				
		switch (queenStatusPointer->fixed_foot) {
			case (LeftFoot):
				SetQueenFoot(sbPtr,LeftFoot);
				SetQueenShapeAnimSequence_Core(sbPtr,HMSQT_QueenGeneral,
					(int)QGSS_Walk,(Queen_Step_Time<<1),tweeiningtime);
				queenStatusPointer->HModelController.LoopAfterTweening=1;
				queenStatusPointer->moveTimer=1; /* It's something of a state flag here. */
				break;
			case (RightFoot):
				/* Argh! Can't start from right foot! */
				queenStatusPointer->current_move=QM_StepForward;
				queenStatusPointer->moveTimer=0;
				queenStatusPointer->next_move=QM_ComeToPoint;
				return;
				break;
			default:
				GLOBALASSERT(0);
				break;
		}
	}
	
	vectotarget.vx=queenStatusPointer->TargetPos.vx-sbPtr->DynPtr->Position.vx;
	vectotarget.vy=queenStatusPointer->TargetPos.vy-sbPtr->DynPtr->Position.vy;
	vectotarget.vz=queenStatusPointer->TargetPos.vz-sbPtr->DynPtr->Position.vz;

	/* Check for change foot? */

	if (queenStatusPointer->HModelController.Tweening==Controller_NoTweening) {
		if (queenStatusPointer->HModelController.keyframe_flags) {
			switch (queenStatusPointer->fixed_foot) {
				case (LeftFoot):
					SetQueenFoot(sbPtr,RightFoot);
					break;
				case (RightFoot):
					SetQueenFoot(sbPtr,LeftFoot);
					break;
				default:
					GLOBALASSERT(0);
					break;
			}
		}
	}

	/* Now... turn to face. */

	{

		DISPLAYBLOCK *dPtr;

		dPtr=sbPtr->SBdptr;
		GLOBALASSERT(dPtr);

		ProveHModel(dPtr->HModelControlBlock,dPtr);

		NPCOrientateToVector(sbPtr, &vectotarget,Queen_Turn_Rate,NULL);

		SetQueenMovement_FromFoot(sbPtr);

	}

	/* Consider exit state. */

	if ((queenStatusPointer->HModelController.Tweening==Controller_NoTweening)
		&&(queenStatusPointer->moveTimer==2)) {
		
		/* We must have finished. */

		queenStatusPointer->current_move=QM_Standby;

		switch (queenStatusPointer->fixed_foot) {
			case (LeftFoot):
				SetQueenFoot(sbPtr,RightFoot);
				break;
			case (RightFoot):
				SetQueenFoot(sbPtr,LeftFoot);
				break;
			default:
				GLOBALASSERT(0);
				break;
		}

		/* Would you believe the end's in the middle? :-) */

	}
	

	{
		int range;
		
		range=Approximate3dMagnitude(&vectotarget);

		if ((range<5000)&&(queenStatusPointer->moveTimer!=2)) {
			/* Begin exit. */
			int tweeiningtime=(Queen_Step_Time>>2);
	
			queenStatusPointer->moveTimer=2; /* It's something of a state flag here. */
	
			switch (queenStatusPointer->fixed_foot) {
				case (LeftFoot):
					SetQueenShapeAnimSequence_Core(sbPtr,HMSQT_QueenRightStanceTemplate,
						(int)QRSTSS_Standard,(Queen_Step_Time<<1),tweeiningtime);
					break;
				case (RightFoot):
					SetQueenShapeAnimSequence_Core(sbPtr,HMSQT_QueenLeftStanceTemplate,
						(int)QLSTSS_Standard,(Queen_Step_Time<<1),tweeiningtime);
					break;
				default:
					GLOBALASSERT(0);
					break;
			}
		
			queenStatusPointer->HModelController.LoopAfterTweening=0;
		} else if (queenStatusPointer->moveTimer!=2) {
			queenStatusPointer->moveTimer=1; /* It's something of a state flag here. */
		}
	}

	#if 0
	if ((queenStatusPointer->HModelController.Tweening==Controller_NoTweening)
		&&(queenStatusPointer->HModelController.sequence_timer==(ONE_FIXED-1))) {

		int range;
		/* Comsider next step. */
		
		range=Approximate3dMagnitude(&vectotarget);

		if (range<5000) {
			queenStatusPointer->current_move=QM_Standby;
		} else {
			queenStatusPointer->moveTimer=0;
		}

	}
	#endif

}
#endif

// QueenMove_Taunt: Runs one frame of the queen taunting: the taunt animation of her stance; at the end she is standing, in the same stance.
void QueenMove_Taunt(STRATEGYBLOCK *sbPtr) {

	QUEEN_STATUS_BLOCK *queenStatusPointer;

	/* First movement function. */

	queenStatusPointer=(QUEEN_STATUS_BLOCK *)(sbPtr->SBdataptr);    

	GLOBALASSERT(queenStatusPointer->current_move==QM_Taunt);	

	if (queenStatusPointer->moveTimer==0) {
		/* Do setup. */
		int tweeiningtime=(ONE_FIXED>>3);
				
		switch (queenStatusPointer->fixed_foot) {
			case (LeftFoot):
				SetQueenFoot(sbPtr,LeftFoot);
				SetQueenShapeAnimSequence_Core(sbPtr,HMSQT_QueenLeftStanceFull,
					(int)QLSFSS_Taunt,-1,tweeiningtime);
				break;
			case (RightFoot):
				SetQueenFoot(sbPtr,RightFoot);
				SetQueenShapeAnimSequence_Core(sbPtr,HMSQT_QueenRightStanceFull,
					(int)QRSFSS_Taunt,-1,tweeiningtime);
				break;
			default:
				GLOBALASSERT(0);
				break;
		}


	}
	
	if (queenStatusPointer->HModelController.Tweening==Controller_NoTweening) {
		GLOBALASSERT(queenStatusPointer->HModelController.Looped==0);
	}

	/* Now... move forward? */

	SetQueenMovement_FromFoot(sbPtr);

	if ((queenStatusPointer->HModelController.Tweening==Controller_NoTweening)
		&&(queenStatusPointer->HModelController.sequence_timer==(ONE_FIXED-1))) {
		
		queenStatusPointer->current_move=QM_Standby;
		
		/* Same foot. */

	}

	queenStatusPointer->moveTimer+=NormalFrameTime;

}

// QueenMove_Hiss: Runs one frame of the queen hissing: the hiss animation of her stance, with a hiss sound; at the end she is standing, in the same stance.
void QueenMove_Hiss(STRATEGYBLOCK *sbPtr) {

	QUEEN_STATUS_BLOCK *queenStatusPointer;

	/* First movement function. */


	queenStatusPointer=(QUEEN_STATUS_BLOCK *)(sbPtr->SBdataptr);    

	GLOBALASSERT(queenStatusPointer->current_move==QM_Hiss);	

	if (queenStatusPointer->moveTimer==0) {
		/* Do setup. */
		int tweeiningtime=(ONE_FIXED>>3);
				
		switch (queenStatusPointer->fixed_foot) {
			case (LeftFoot):
				SetQueenFoot(sbPtr,LeftFoot);
				SetQueenShapeAnimSequence_Core(sbPtr,HMSQT_QueenLeftStanceFull,
					(int)QLSFSS_Standard_Hiss,Queen_Step_Time,tweeiningtime);
				queenStatusPointer->HModelController.LoopAfterTweening=1;
				break;
			case (RightFoot):
				SetQueenFoot(sbPtr,RightFoot);
				SetQueenShapeAnimSequence_Core(sbPtr,HMSQT_QueenRightStanceFull,
					(int)QRSFSS_Standard_Hiss,Queen_Step_Time,tweeiningtime);
				queenStatusPointer->HModelController.LoopAfterTweening=1;
				break;
			default:
				GLOBALASSERT(0);
				break;
		}
	}
	
	/*
	if (queenStatusPointer->HModelController.Tweening==Controller_NoTweening) 
	{
		GLOBALASSERT(queenStatusPointer->HModelController.Looped==0);
	}
	*/
	

	
	/* Now... move forward? */

	SetQueenMovement_FromFoot(sbPtr);

	#if 0
	if ((queenStatusPointer->HModelController.Tweening==Controller_NoTweening)
		&&(queenStatusPointer->HModelController.sequence_timer==(ONE_FIXED-1))) {
		
		queenStatusPointer->current_move=QM_Hiss;
		
		/* Same foot. */

	}
	#endif
	queenStatusPointer->moveTimer+=NormalFrameTime;

}

// QueenMove_LeftSwipe: Runs one frame of the queen swiping with her left hand: the swipe animation of her stance, and (Queen_Do_Swipe) the swipe hurts what her hand reaches; at the end she is standing.
void QueenMove_LeftSwipe(STRATEGYBLOCK *sbPtr) {

	QUEEN_STATUS_BLOCK *queenStatusPointer;

	/* First movement function. */

	queenStatusPointer=(QUEEN_STATUS_BLOCK *)(sbPtr->SBdataptr);    

	GLOBALASSERT(queenStatusPointer->current_move==QM_LeftSwipe);	

	if (queenStatusPointer->moveTimer==0) {
		/* Do setup. */
		int tweeiningtime=(ONE_FIXED>>3);
				
		switch (queenStatusPointer->fixed_foot) {
			case (LeftFoot):
				SetQueenFoot(sbPtr,LeftFoot);
				//SetQueenShapeAnimSequence_Core(sbPtr,HMSQT_QueenLeftStanceTemplate,
				//	(int)QLSTSS_Forward_L2R,Queen_Step_Time,tweeiningtime);
				SetQueenShapeAnimSequence_Core(sbPtr,HMSQT_QueenLeftStanceFull,
					(int)QLSFSS_Standard_Hiss,Queen_Step_Time,tweeiningtime);

				Start_Delta_Sequence(queenStatusPointer->attack_delta,
					(int)HMSQT_QueenLeftStanceTemplate,(int)QLSTSS_LeftSwipe,Queen_Step_Time);
				queenStatusPointer->attack_delta->Playing=1;
				
				break;
			case (RightFoot):
				SetQueenFoot(sbPtr,RightFoot);
				//SetQueenShapeAnimSequence_Core(sbPtr,HMSQT_QueenRightStanceTemplate,
				//	(int)QRSTSS_Forward_R2L,Queen_Step_Time,tweeiningtime);
				SetQueenShapeAnimSequence_Core(sbPtr,HMSQT_QueenRightStanceFull,
					(int)QRSFSS_Standard_Hiss,Queen_Step_Time,tweeiningtime);

				Start_Delta_Sequence(queenStatusPointer->attack_delta,
					(int)HMSQT_QueenRightStanceTemplate,(int)QRSTSS_LeftSwipe,Queen_Step_Time);
				queenStatusPointer->attack_delta->Playing=1;

				break;
			default:
				GLOBALASSERT(0);
				break;
		}
	}
	
	if (queenStatusPointer->HModelController.Tweening==Controller_NoTweening) {
		GLOBALASSERT(queenStatusPointer->HModelController.Looped==0);
	}

	/* Now... move forward? */

	SetQueenMovement_FromFoot(sbPtr);

	if ((queenStatusPointer->HModelController.Tweening==Controller_NoTweening)
		&&(queenStatusPointer->HModelController.sequence_timer==(ONE_FIXED-1))) {
		
		queenStatusPointer->current_move=QM_Standby;
		
	}

	queenStatusPointer->moveTimer+=NormalFrameTime;

}

// QueenMove_RightSwipe: Runs one frame of the queen swiping with her right hand: the swipe animation of her stance, and (Queen_Do_Swipe) the swipe hurts what her hand reaches; at the end she is standing.
void QueenMove_RightSwipe(STRATEGYBLOCK *sbPtr) {

	QUEEN_STATUS_BLOCK *queenStatusPointer;

	/* First movement function. */

	queenStatusPointer=(QUEEN_STATUS_BLOCK *)(sbPtr->SBdataptr);    

	GLOBALASSERT(queenStatusPointer->current_move==QM_RightSwipe);	

	if (queenStatusPointer->moveTimer==0) {
		/* Do setup. */
		int tweeiningtime=(ONE_FIXED>>3);
				
		switch (queenStatusPointer->fixed_foot) {
			case (LeftFoot):
				SetQueenFoot(sbPtr,LeftFoot);
				SetQueenShapeAnimSequence_Core(sbPtr,HMSQT_QueenLeftStanceFull,
					(int)QLSFSS_Standard_Hiss,Queen_Step_Time,tweeiningtime);

				Start_Delta_Sequence(queenStatusPointer->attack_delta,
					(int)HMSQT_QueenLeftStanceTemplate,(int)QLSTSS_RightSwipe,Queen_Step_Time);
				queenStatusPointer->attack_delta->Playing=1;
				
				break;
			case (RightFoot):
				SetQueenFoot(sbPtr,RightFoot);
				SetQueenShapeAnimSequence_Core(sbPtr,HMSQT_QueenRightStanceFull,
					(int)QRSFSS_Standard_Hiss,Queen_Step_Time,tweeiningtime);

				Start_Delta_Sequence(queenStatusPointer->attack_delta,
					(int)HMSQT_QueenRightStanceTemplate,(int)QRSTSS_RightSwipe,Queen_Step_Time);
				queenStatusPointer->attack_delta->Playing=1;

				break;
			default:
				GLOBALASSERT(0);
				break;
		}
	}
	
	if (queenStatusPointer->HModelController.Tweening==Controller_NoTweening) {
		GLOBALASSERT(queenStatusPointer->HModelController.Looped==0);
	}

	/* Now... move forward? */

	SetQueenMovement_FromFoot(sbPtr);

	if ((queenStatusPointer->HModelController.Tweening==Controller_NoTweening)
		&&(queenStatusPointer->HModelController.sequence_timer==(ONE_FIXED-1))) {
		
		queenStatusPointer->current_move=QM_Standby;
		
	}

	queenStatusPointer->moveTimer+=NormalFrameTime;

}

// QueenMove_Charge: Runs one frame of the queen charging at her target: she sprints, turning towards it, planting a foot and moving from it; it ends when she is close (and then she closes in) or when she is told to stop.
void QueenMove_Charge(STRATEGYBLOCK *sbPtr) {

	QUEEN_STATUS_BLOCK *queenStatusPointer;
	BOOL ChangingFoot=FALSE;

	/* Very different movement function... */

	queenStatusPointer=(QUEEN_STATUS_BLOCK *)(sbPtr->SBdataptr);    

	GLOBALASSERT(queenStatusPointer->current_move==QM_Charge);

	/* Charge at the player. */
	if(!queenStatusPointer->TempTarget)
	{
	//	queenStatusPointer->TargetPos=Player->ObStrategyBlock->DynPtr->Position;
		queenStatusPointer->TargetPos=queenStatusPointer->QueenTargetSB->DynPtr->Position;
	}
	


	if (queenStatusPointer->moveTimer==0) 
	{
		/* Do setup. */
		int tweeiningtime=(Queen_Step_Time>>2);

		sbPtr->DynPtr->LinVelocity.vx = 0;
		sbPtr->DynPtr->LinVelocity.vy = 0;
		sbPtr->DynPtr->LinVelocity.vz = 0;
				
		switch (queenStatusPointer->fixed_foot) {
			case (LeftFoot):
				SetQueenFoot(sbPtr,LeftFoot);
				
				{
					//which version of sprint should we use
					if(DeltaAnimation_IsFinished(queenStatusPointer->attack_delta))
						SetQueenShapeAnimSequence_Core(sbPtr,HMSQT_QueenGeneral,
							(int)QGSS_Sprint_Full,-1,tweeiningtime);
					else
						SetQueenShapeAnimSequence_Core(sbPtr,HMSQT_QueenGeneral,
							(int)QGSS_Sprint,-1,tweeiningtime);

					queenStatusPointer->HModelController.LoopAfterTweening=1;
					queenStatusPointer->moveTimer=1; /* It's something of a state flag here. */
				}

				break;
			case (RightFoot):
				/* Argh! Can't start from right foot! */
				queenStatusPointer->current_move=QM_Close;
				queenStatusPointer->moveTimer=0;
				queenStatusPointer->next_move=QM_Charge;
				return;
				break;
			default:
				GLOBALASSERT(0);
				break;
		}

		queenStatusPointer->SwerveTimer=(ONE_FIXED/2)+(FastRandom() & 0xffff)*2;
		return;
	}

	/* Check for change foot? */

	if (queenStatusPointer->HModelController.Tweening==Controller_NoTweening) {
		if (queenStatusPointer->HModelController.keyframe_flags) 
		{
			if (queenStatusPointer->HModelController.keyframe_flags & 1) 
			{
				SetQueenFoot(sbPtr,LeftFoot);
				ChangingFoot=TRUE;
			}
			if (queenStatusPointer->HModelController.keyframe_flags & 2) 
			{
				SetQueenFoot(sbPtr,RightFoot);
				ChangingFoot=TRUE;
			}
		
			if(queenStatusPointer->moveTimer==1) queenStatusPointer->moveTimer=3;
		}	
		HModel_SetToolsRelativeSpeed(&queenStatusPointer->HModelController,(512*ONE_FIXED)/QUEEN_CHARGE_SPEED);

	}

	/* Now... turn to face. */

	if (queenStatusPointer->moveTimer!=2) {

		DISPLAYBLOCK *dPtr;

		dPtr=sbPtr->SBdptr;
		GLOBALASSERT(dPtr);

		ProveHModel(dPtr->HModelControlBlock,dPtr);

		#if 1
		{
			VECTORCH v;
			if(NPC_IsAPlayer(queenStatusPointer->QueenTargetSB) && !queenStatusPointer->TempTarget && queenStatusPointer->TargetDistance>5000)
			{
				//if charging at player don't go in a straight line
				#define QUEEN_COS 63302
				#define QUEEN_SIN 16961
				if(queenStatusPointer->SwerveDirection)
				{
					v.vx=MUL_FIXED(queenStatusPointer->VectToTarget.vx,QUEEN_COS)+MUL_FIXED(queenStatusPointer->VectToTarget.vz,QUEEN_SIN);
					v.vy=0;
					v.vz=MUL_FIXED(queenStatusPointer->VectToTarget.vz,QUEEN_COS)-MUL_FIXED(queenStatusPointer->VectToTarget.vx,QUEEN_SIN);
				}
				else
				{
					v.vx=MUL_FIXED(queenStatusPointer->VectToTarget.vx,QUEEN_COS)-MUL_FIXED(queenStatusPointer->VectToTarget.vz,QUEEN_SIN);
					v.vy=0;
					v.vz=MUL_FIXED(queenStatusPointer->VectToTarget.vz,QUEEN_COS)+MUL_FIXED(queenStatusPointer->VectToTarget.vx,QUEEN_SIN);
				}
			
				queenStatusPointer->SwerveTimer-=NormalFrameTime;
				if(queenStatusPointer->SwerveTimer<=0)
				{
					//alter swerve direction , and keep it for the next .5 to 2.5 seconds
					queenStatusPointer->SwerveTimer=(ONE_FIXED/2)+(FastRandom() & 0xffff)*2;
					queenStatusPointer->SwerveDirection=!queenStatusPointer->SwerveDirection;
				}
			}
			else
			{
				v=queenStatusPointer->VectToTarget;
			}
			NPCOrientateToVector(sbPtr, &v,Queen_Turn_Rate,NULL);

			//NPCOrientateToVector(sbPtr, &queenStatusPointer->VectToTarget,Queen_Turn_Rate,NULL);
		}
		/* Now, just a normal lin velocity. */
		{
			if(queenStatusPointer->moveTimer==1)
			{
				SetQueenMovement_FromFoot(sbPtr);
			}
			else
			{
				VECTORCH velocity;
		
				velocity.vx=sbPtr->DynPtr->OrientMat.mat31;
				velocity.vy=0;
				velocity.vz=sbPtr->DynPtr->OrientMat.mat33;

				if ( (velocity.vx==0) && (velocity.vy==0) && (velocity.vz==0) ) {
					sbPtr->DynPtr->LinVelocity.vx = 0;		
					sbPtr->DynPtr->LinVelocity.vy = 0;
					sbPtr->DynPtr->LinVelocity.vz = 0;
					return;			
				}
			
		
				Normalise(&velocity);
		

				sbPtr->DynPtr->LinVelocity.vx = MUL_FIXED(velocity.vx,QUEEN_CHARGE_SPEED);
				sbPtr->DynPtr->LinVelocity.vy = MUL_FIXED(velocity.vy,QUEEN_CHARGE_SPEED);
				sbPtr->DynPtr->LinVelocity.vz = MUL_FIXED(velocity.vz,QUEEN_CHARGE_SPEED);
			}
		}

		#else
		NPCOrientateToVector(sbPtr, &vectotarget,Queen_Turn_Rate,NULL);
		SetQueenMovement_FromFoot(sbPtr);
		#endif
	}

	/* Consider exit state. */

	if ((queenStatusPointer->HModelController.Tweening==Controller_NoTweening)
		&&(queenStatusPointer->moveTimer==2)) {
		
		/* We must have finished. */

		queenStatusPointer->current_move=QM_Standby;

		switch (queenStatusPointer->fixed_foot) {
			case (LeftFoot):
				SetQueenFoot(sbPtr,RightFoot);
				break;
			case (RightFoot):
				SetQueenFoot(sbPtr,LeftFoot);
				break;
			default:
				GLOBALASSERT(0);
				break;
		}

		/* Would you believe the end's in the middle? :-) */

	}
	

	if(ChangingFoot)
	{
		
		QueenCalculateTargetInfo(sbPtr);
		
		if(queenStatusPointer->PlayingHitDelta)
		{
			queenStatusPointer->HModelController.Playing=0;
			queenStatusPointer->current_move=QM_Standby;
			queenStatusPointer->moveTimer=0;
			queenStatusPointer->next_move=QM_Standby;
			return;
		}
		//only check for exiting charge , when changing foot
		{
			/* Only charge if we're facing the right way. */


			if (queenStatusPointer->TargetDirection.vz<queenStatusPointer->TargetDirection.vx || 
				queenStatusPointer->TargetDirection.vz<-queenStatusPointer->TargetDirection.vx)
			{
				/* Spin round a bit more. */
				queenStatusPointer->HModelController.Playing=0;
				queenStatusPointer->current_move=QM_Close;
				queenStatusPointer->moveTimer=0;
				queenStatusPointer->next_move=QM_Charge;
				return;
			}
		}
		
		if (((queenStatusPointer->TargetDistance<8000 && queenStatusPointer->fixed_foot==LeftFoot && queenStatusPointer->TargetRelSpeed<QUEEN_CLOSE_SPEED) ||queenStatusPointer->next_move!=QM_Standby)&&(queenStatusPointer->moveTimer!=2)) 
		{
			queenStatusPointer->HModelController.Playing=0;
			queenStatusPointer->current_move=queenStatusPointer->next_move;
			queenStatusPointer->moveTimer=0;
			if(queenStatusPointer->current_move==QM_Standby)
			{
				if(NPC_IsAPlayer(queenStatusPointer->QueenTargetSB) && !queenStatusPointer->TempTarget)
					queenStatusPointer->current_move=QM_Close;
				else
					queenStatusPointer->current_move=QM_ComeToPoint;
			}
			queenStatusPointer->next_move=QM_Standby;
			return;
			#if 0
			/* Begin exit. */
			int tweeiningtime=(Queen_Step_Time>>2);
	
			queenStatusPointer->moveTimer=2; /* It's something of a state flag here. */
	
			switch (queenStatusPointer->fixed_foot) {
				case (LeftFoot):
					SetQueenShapeAnimSequence_Core(sbPtr,HMSQT_QueenGeneral,
						(int)QGSS_Stop_To_Right,(Queen_Step_Time),tweeiningtime);
					break;
				case (RightFoot):
					SetQueenShapeAnimSequence_Core(sbPtr,HMSQT_QueenGeneral,
						(int)QGSS_Stop_To_Left,(Queen_Step_Time),tweeiningtime);
					break;
				default:
					GLOBALASSERT(0);
					break;
			}
		
			queenStatusPointer->HModelController.LoopAfterTweening=0;
			#endif
		}

		//check to see if queen should change between sprints
		if(queenStatusPointer->fixed_foot==LeftFoot)
		{
			if(DeltaAnimation_IsFinished(queenStatusPointer->attack_delta))
			{
				//switch to full sprint if not already doing it
				if(queenStatusPointer->HModelController.Sub_Sequence!=QGSS_Sprint_Full)
				{
					SetQueenShapeAnimSequence_Core(sbPtr,HMSQT_QueenGeneral,
						(int)QGSS_Sprint_Full,-1,ONE_FIXED>>3);
					queenStatusPointer->HModelController.LoopAfterTweening=1;
					
				}
			}
			else
			{
				//switch to template sprint if not already doing it
				if(queenStatusPointer->HModelController.Sub_Sequence!=QGSS_Sprint)
				{
					SetQueenShapeAnimSequence_Core(sbPtr,HMSQT_QueenGeneral,
						(int)QGSS_Sprint,-1,ONE_FIXED>>3);
					queenStatusPointer->HModelController.LoopAfterTweening=1;
					
				}
			}
		}
	}

}

// QueenMove_ButtAttack: Runs one frame of the queen's butt attack, the swing of her tail end at her target: the attack animation, and at the end she goes back to reconsidering.
void QueenMove_ButtAttack(STRATEGYBLOCK* sbPtr)
{
	QUEEN_STATUS_BLOCK *queenStatusPointer;

	/* First movement function. */

	queenStatusPointer=(QUEEN_STATUS_BLOCK *)(sbPtr->SBdataptr);    

	GLOBALASSERT(queenStatusPointer->current_move==QM_ButtAttack);	

	if (queenStatusPointer->moveTimer==0) {
		/* Do setup. */
		int tweeiningtime=(ONE_FIXED>>3);
				
		SetQueenShapeAnimSequence_Core(sbPtr,HMSQT_QueenGeneral,
				(int)QGSS_ButtConnect,-1,tweeiningtime);
		
	}
	
	if (queenStatusPointer->HModelController.Tweening==Controller_NoTweening) {
		GLOBALASSERT(queenStatusPointer->HModelController.Looped==0);
	}


	if ((queenStatusPointer->HModelController.Tweening==Controller_NoTweening)
		&&(queenStatusPointer->HModelController.sequence_timer==(ONE_FIXED-1))) 
	{
		
		queenStatusPointer->current_move=QM_Standby;
		//finished attack switch back to reconsider
		queenStatusPointer->QueenState=QBS_Reconsider;

		//queen ends this sequence with right foot forward
		SetQueenFoot(sbPtr,RightFoot);
		
	}

	sbPtr->DynPtr->LinVelocity.vx = 0;		
	sbPtr->DynPtr->LinVelocity.vy = 0;
	sbPtr->DynPtr->LinVelocity.vz = 0;
	

	queenStatusPointer->moveTimer+=NormalFrameTime;
}

// QueenMove_ButtCharge: Runs one frame of the queen charging backwards at her target with her tail end first, fast: she turns and sprints, and when she has hit it she changes to the butt attack.
void QueenMove_ButtCharge(STRATEGYBLOCK* sbPtr)
{

	QUEEN_STATUS_BLOCK *queenStatusPointer;
	BOOL ChangingFoot=FALSE;

	/* Very different movement function... */

	queenStatusPointer=(QUEEN_STATUS_BLOCK *)(sbPtr->SBdataptr);    

	GLOBALASSERT(queenStatusPointer->current_move==QM_ButtCharge);

	/* Charge at the player. */
	//queenStatusPointer->TargetPos=queenStatusPointer->QueenTargetSB->DynPtr->Position;

	if (queenStatusPointer->moveTimer==0) 
	{
		/* Do setup. */
		int tweeiningtime=(Queen_Step_Time>>2);

		sbPtr->DynPtr->LinVelocity.vx = 0;
		sbPtr->DynPtr->LinVelocity.vy = 0;
		sbPtr->DynPtr->LinVelocity.vz = 0;
				
		switch (queenStatusPointer->fixed_foot) {
			case (LeftFoot):
				SetQueenFoot(sbPtr,LeftFoot);
				SetQueenShapeAnimSequence_Core(sbPtr,HMSQT_QueenGeneral,
					(int)QGSS_RunButtAttack,-1,tweeiningtime);
				queenStatusPointer->HModelController.LoopAfterTweening=1;
				queenStatusPointer->moveTimer=1; /* It's something of a state flag here. */
				
				break;
			case (RightFoot):
				/* Argh! Can't start from right foot! */
				queenStatusPointer->current_move=QM_Close;
				queenStatusPointer->moveTimer=0;
				queenStatusPointer->next_move=QM_Charge;
				return;
				break;
			default:
				GLOBALASSERT(0);
				break;
		}
		return;
	}

	/* Check for change foot? */

	if (queenStatusPointer->HModelController.Tweening==Controller_NoTweening) {
		if (queenStatusPointer->HModelController.keyframe_flags) 
		{
			if (queenStatusPointer->HModelController.keyframe_flags & 1) 
			{
				SetQueenFoot(sbPtr,LeftFoot);
				ChangingFoot=TRUE;
			}
			if (queenStatusPointer->HModelController.keyframe_flags & 2) 
			{
				SetQueenFoot(sbPtr,RightFoot);
				ChangingFoot=TRUE;
			}
			if(queenStatusPointer->moveTimer==1) queenStatusPointer->moveTimer=3;
		}
		HModel_SetToolsRelativeSpeed(&queenStatusPointer->HModelController,(512*ONE_FIXED)/QUEEN_BUTTCHARGE_SPEED);
	}

	/* Now... turn to face. */

	if (queenStatusPointer->moveTimer!=2) {

		DISPLAYBLOCK *dPtr;

		dPtr=sbPtr->SBdptr;
		GLOBALASSERT(dPtr);

		ProveHModel(dPtr->HModelControlBlock,dPtr);

		NPCOrientateToVector(sbPtr, &queenStatusPointer->VectToTarget,Queen_Turn_Rate,NULL);
		
		
		/* Now, just a normal lin velocity. */
		if(queenStatusPointer->moveTimer==1)
		{
			SetQueenMovement_FromFoot(sbPtr);
		}
		else
		{
			VECTORCH velocity;
		
			velocity.vx=sbPtr->DynPtr->OrientMat.mat31;
			velocity.vy=0;
			velocity.vz=sbPtr->DynPtr->OrientMat.mat33;

			if ( (velocity.vx==0) && (velocity.vy==0) && (velocity.vz==0) ) {
				sbPtr->DynPtr->LinVelocity.vx = 0;		
				sbPtr->DynPtr->LinVelocity.vy = 0;
				sbPtr->DynPtr->LinVelocity.vz = 0;
				return;			
			}
			
		
			Normalise(&velocity);
		
			//runSpeed=DIV_FIXED(Queen_Charge_Step_Speed,Queen_ButtCharge_Rate);

			sbPtr->DynPtr->LinVelocity.vx = MUL_FIXED(velocity.vx,QUEEN_BUTTCHARGE_SPEED);
			sbPtr->DynPtr->LinVelocity.vy = MUL_FIXED(velocity.vy,QUEEN_BUTTCHARGE_SPEED);
			sbPtr->DynPtr->LinVelocity.vz = MUL_FIXED(velocity.vz,QUEEN_BUTTCHARGE_SPEED);
		}

	}

	

	if(ChangingFoot)
	{
		
		int range;
		QueenCalculateTargetInfo(sbPtr);
		range=queenStatusPointer->TargetDistance;
		//only check for exiting charge , when changing foot
		
		if(queenStatusPointer->PlayingHitDelta)
		{
			queenStatusPointer->HModelController.Playing=0;
			queenStatusPointer->current_move=QM_Standby;
			queenStatusPointer->moveTimer=0;
			queenStatusPointer->next_move=QM_Standby;
			return;
		}

		if(PlayerInLocker)
		{
			//stop using butt charge , since the queen can't actually get to the player
			queenStatusPointer->moveTimer=0;
			queenStatusPointer->current_move=QM_Charge;
			queenStatusPointer->next_move=QM_Standby;
			return;

		}
		
		
		if (queenStatusPointer->TargetDirection.vz<queenStatusPointer->TargetDirection.vx || 
			queenStatusPointer->TargetDirection.vz<-queenStatusPointer->TargetDirection.vx)
		{
			/* Spin round a bit more. */
			queenStatusPointer->HModelController.Playing=0;
			queenStatusPointer->current_move=QM_Close;
			queenStatusPointer->moveTimer=0;
			queenStatusPointer->next_move=QM_Standby;
			return;
		}
		

		if (queenStatusPointer->moveTimer!=2 && queenStatusPointer->next_move!=QM_Standby) 
		{
			queenStatusPointer->HModelController.Playing=0;
			queenStatusPointer->current_move=queenStatusPointer->next_move;
			queenStatusPointer->next_move=QM_Standby;
			queenStatusPointer->moveTimer=0;
			return;
		} 
	}


}

// QueenMove_Climb: Runs one frame of the queen climbing out of the airlock: the climbing animation, with gravity and collisions off, from the place she started (ClimbStartPosition); at the end she is out and standing.
void QueenMove_Climb(STRATEGYBLOCK* sbPtr)
{
	
	QUEEN_STATUS_BLOCK *queenStatusPointer;
	queenStatusPointer=(QUEEN_STATUS_BLOCK *)(sbPtr->SBdataptr);    
	GLOBALASSERT(queenStatusPointer->current_move==QM_Climbing);

	if (queenStatusPointer->moveTimer==0) 
	{
		//just starting to climb out , so start the animation sequence
		int tweeiningtime=(Queen_Step_Time>>2);
		SetQueenShapeAnimSequence_Core(sbPtr,HMSQT_QueenGeneral,
			(int)QGSS_ClimbOut,-1,tweeiningtime);

		queenStatusPointer->HModelController.Playing=1;
		
		//set the start position of this maneuver
		queenStatusPointer->ClimbStartPosition=sbPtr->DynPtr->Position;

		//while climbing out queen needs to ignore gravity and collisions
		sbPtr->DynPtr->GravityOn=0;
		sbPtr->DynPtr->OnlyCollideWithObjects=1;	
	
		/*moveTimer is being used as a state flag again*/
		queenStatusPointer->moveTimer=1;
	}

	/*Adjust the queen's facing*/
	{
		VECTORCH direction={-ONE_FIXED,0,0};
		NPCOrientateToVector(sbPtr, &direction,Queen_Turn_Rate,NULL);
	}

	
	/*If the queen has stopped tweening , then we need to deal with her movement*/
	if (queenStatusPointer->HModelController.Tweening==Controller_NoTweening)
	{
		#define QueenClimbTime1 7598
		#define QueenClimbTime2 16146
		#define QueenClimbTime3 42740
		
		ProveHModel(sbPtr->SBdptr->HModelControlBlock,sbPtr->SBdptr);
		{
			VECTORCH StageOneMovement={0,-6771,0};		
			VECTORCH StageTwoMovement={-3266,0,-372};		

			//work out where the queen should be
			VECTORCH newPosition=queenStatusPointer->ClimbStartPosition;
			int timer=queenStatusPointer->HModelController.sequence_timer;

			if(timer<QueenClimbTime1)
			{
				//no movement
			}
			else if(timer<QueenClimbTime2)
			{
				int scale=DIV_FIXED(timer-QueenClimbTime1,QueenClimbTime2-QueenClimbTime1);

				newPosition.vx+=MUL_FIXED(StageOneMovement.vx,scale);
				newPosition.vy+=MUL_FIXED(StageOneMovement.vy,scale);
				newPosition.vz+=MUL_FIXED(StageOneMovement.vz,scale);
			}
			else if(timer<QueenClimbTime3)
			{
				int scale=DIV_FIXED(timer-QueenClimbTime2,QueenClimbTime3-QueenClimbTime2);
				AddVector(&StageOneMovement,&newPosition);
				
				newPosition.vx+=MUL_FIXED(StageTwoMovement.vx,scale);
				newPosition.vy+=MUL_FIXED(StageTwoMovement.vy,scale);
				newPosition.vz+=MUL_FIXED(StageTwoMovement.vz,scale);

			}							 
			else
			{
				AddVector(&StageOneMovement,&newPosition);
				AddVector(&StageTwoMovement,&newPosition);
			}

			sbPtr->DynPtr->Displacement=newPosition;
			SubVector(&sbPtr->DynPtr->Position,&sbPtr->DynPtr->Displacement);
		}
	
		if(queenStatusPointer->HModelController.sequence_timer>62000)
		{
			//the queen has finished getting out
			queenStatusPointer->current_move=QM_Standby;
			queenStatusPointer->next_move=QM_Standby;
			queenStatusPointer->moveTimer=0;

			QueenForceReconsider(sbPtr);

			sbPtr->DynPtr->GravityOn=1;
			sbPtr->DynPtr->OnlyCollideWithObjects=0;	

			//the queen ends in right stance
			queenStatusPointer->fixed_foot=RightFoot;
			
		}
		
	}

	
}


#define Queen_Swipe_Left 0
#define Queen_Swipe_Right 1
#define Queen_Swipe_Left_Low 2
#define Queen_Swipe_Right_Low 3

// The player she's after: the nearest one still alive, on this machine or another. In single player that's always the one player. If they're all dead, it's the one on this machine, as it
// always was.
static STRATEGYBLOCK *Queen_PickPlayer(STRATEGYBLOCK *sbPtr)
{
	STRATEGYBLOCK *nearest = Player->ObStrategyBlock;

	if (AvP.Network == I_No_Network)
	{
		return nearest;
	}

	int nearestDistance = NPC_IsDead(nearest) ? -1 : VectorDistance(&sbPtr->DynPtr->Position, &nearest->DynPtr->Position);

	for (int i = 0; i < NumActiveStBlocks; i++)
	{
		STRATEGYBLOCK *const other = ActiveStBlockList[i];

		if (other->I_SBtype == I_BehaviourNetGhost && other->DynPtr && NPC_IsAPlayer(other) && !NPC_IsDead(other)
			&& ((NETGHOSTDATABLOCK *)other->SBdataptr)->type != I_BehaviourAlienPlayer)
		{
			int const distance = VectorDistance(&sbPtr->DynPtr->Position, &other->DynPtr->Position);

			if (nearestDistance < 0 || distance < nearestDistance)
			{
				nearest = other;
				nearestDistance = distance;
			}
		}
	}

	return nearest;
}

// Queen_SetTarget: Makes target the queen's target, and keeps its name so that a block that is gone is noticed.
static void Queen_SetTarget(QUEEN_STATUS_BLOCK *queenStatusPointer, STRATEGYBLOCK *target)
{
	queenStatusPointer->QueenTargetSB = target;

	if (target)
	{
		COPY_NAME(queenStatusPointer->QueenTarget_SBname, target->SBname);
	}
}

// Where a player is. The display block's place for the one on this machine, as she has always used, and the dynamics block's for a ghost, which may have no display block.
static VECTORCH Queen_PlaceOfPlayer(STRATEGYBLOCK *player)
{
	return player == Player->ObStrategyBlock ? Player->ObWorld : player->DynPtr->Position;
}

// Queen_Do_Swipe: Does the queen's swipe on side (left or right): it starts the swipe animation if she is not already swiping, and when the animation has got far enough, once, the hand's place is taken and anything the hand reaches is hurt with the queen's claw damage.
void Queen_Do_Swipe(STRATEGYBLOCK *sbPtr,int side)
{
	QUEEN_STATUS_BLOCK *queenStatusPointer;
	VECTORCH vectohand,targetpos;
	int range_to_player;
	SECTION_DATA *hand_section = NULL;


	
	queenStatusPointer=(QUEEN_STATUS_BLOCK *)(sbPtr->SBdataptr);    

	/*Is the queen already doing a swipe?*/
	if ((queenStatusPointer->attack_delta->timer==(ONE_FIXED-1))
		||(queenStatusPointer->attack_delta->timer==0)) 
	{
		/* She isn't , so start it */
		switch (side)
		{
			case Queen_Swipe_Left :
				Start_Delta_Sequence(queenStatusPointer->attack_delta,
					(int)HMSQT_QueenRightStanceTemplate,(int)QRSTSS_LeftSwipe,ONE_FIXED);
				break;

			case Queen_Swipe_Right :
				Start_Delta_Sequence(queenStatusPointer->attack_delta,
					(int)HMSQT_QueenRightStanceTemplate,(int)QRSTSS_RightSwipe,ONE_FIXED);
				break;

			case Queen_Swipe_Left_Low :
				Start_Delta_Sequence(queenStatusPointer->attack_delta,
					(int)HMSQT_QueenRightStanceTemplate,(int)QRSTSS_LeftSwipe_Low,ONE_FIXED);
				break;

			case Queen_Swipe_Right_Low :
				Start_Delta_Sequence(queenStatusPointer->attack_delta,
					(int)HMSQT_QueenRightStanceTemplate,(int)QRSTSS_RightSwipe_Low,ONE_FIXED);
				break;
			
			
			default :
				LOCALASSERT(1==0);
			
		}
		queenStatusPointer->attack_delta->Playing=1;
		queenStatusPointer->attack_delta->Looped=0;

		queenStatusPointer->AttackDoneItsDamage=FALSE;
	
	}

	if(queenStatusPointer->attack_delta->timer>37000 && !queenStatusPointer->AttackDoneItsDamage)
	{
		queenStatusPointer->AttackDoneItsDamage=TRUE;
		
		//get the hand corresponding to the currently playing swipe
		switch(queenStatusPointer->attack_delta->sub_sequence)
		{
			case QRSTSS_RightSwipe:
			case QRSTSS_RightSwipe_Low:
				hand_section=GetThisSectionData(queenStatusPointer->HModelController.section_data,"right hand");
				break;
			
			case QRSTSS_LeftSwipe:
			case QRSTSS_LeftSwipe_Low:
				hand_section=GetThisSectionData(queenStatusPointer->HModelController.section_data,"left hand");
				break;

			default :
				// no other swipe has a hand to reach with
				LOCALASSERT(1==0);
				return;
		}
			

		// the hand is a named part of the model and may be missing. The rest of this function needs it, so the swipe does nothing
		if (!hand_section) {
			return;
		}

		{
			STRATEGYBLOCK *const swipedAt = Queen_PickPlayer(sbPtr);

			if (swipedAt == Player->ObStrategyBlock)
			{
				GetTargetingPointOfObject(Player,&targetpos);
			}
			else
			{
				GetTargetingPointOfObject_Far(swipedAt,&targetpos);
			}
		}
		vectohand.vx=targetpos.vx-hand_section->World_Offset.vx;
		vectohand.vy=0;//targetpos.vy-hand_section->World_Offset.vy;
		vectohand.vz=targetpos.vz-hand_section->World_Offset.vz;

		range_to_player=Approximate3dMagnitude(&vectohand);
	
		//see if queen hit an intervening object
		{
			VECTORCH direction;

			direction.vx=targetpos.vx-hand_section->World_Offset.vx;
			direction.vy=targetpos.vy-hand_section->World_Offset.vy;
			direction.vz=targetpos.vz-hand_section->World_Offset.vz;

			Normalise(&direction);
			
			LOS_ObjectHitPtr=0;
			FindPolygonInLineOfSight(&direction,&hand_section->World_Offset,1,sbPtr->SBdptr);
	
			if(LOS_ObjectHitPtr)
			{
				if(LOS_ObjectHitPtr->ObStrategyBlock)
				{
					if(LOS_ObjectHitPtr->ObStrategyBlock->I_SBtype==I_BehaviourInanimateObject || 
					   LOS_ObjectHitPtr->ObStrategyBlock->I_SBtype==I_BehaviourTrackObject)
					{
						//damage the object instead of the player
						//if(LOS_Lambda<QueenAttackRange)
						{
							CauseDamageToObject(LOS_ObjectHitPtr->ObStrategyBlock,&TemplateAmmo[AMMO_NPC_PAQ_CLAW].MaxDamage[AvP.Difficulty], ONE_FIXED,NULL);
						}
						return;
					}
				}
			}
		}
		
		/* ATM, target is always player. */

		if (range_to_player<QueenAttackRange) 
		{
			//do from .75 to 1.25 times base damage
			CauseDamageToObject(Queen_PickPlayer(sbPtr),&TemplateAmmo[AMMO_NPC_PAQ_CLAW].MaxDamage[AvP.Difficulty],(ONE_FIXED*.75)+(FastRandom()&0x7fff),NULL);
			//set the taunt timer
			queenStatusPointer->QueenTauntTimer=ONE_FIXED/2;						
		}
	}

}


// QueenMove_Close: Runs one frame of the queen closing in on her target: she turns towards it and walks at QUEEN_CLOSE_SPEED, more slowly when it is close and not in front of her (to keep her turning circle small).
void QueenMove_Close(STRATEGYBLOCK *sbPtr) {

	QUEEN_STATUS_BLOCK *queenStatusPointer;

	/* First movement function. */

	queenStatusPointer=(QUEEN_STATUS_BLOCK *)(sbPtr->SBdataptr);    

	GLOBALASSERT(queenStatusPointer->current_move==QM_Close);

	if (queenStatusPointer->moveTimer==0) 
	{
		
		/* Do setup. */
		int tweeiningtime=(ONE_FIXED>>3);
				
		sbPtr->DynPtr->LinVelocity.vx = 0;
		sbPtr->DynPtr->LinVelocity.vy = 0;
		sbPtr->DynPtr->LinVelocity.vz = 0;
		
		switch (queenStatusPointer->fixed_foot) {
			case (LeftFoot):
				SetQueenFoot(sbPtr,LeftFoot);
				SetQueenShapeAnimSequence_Core(sbPtr,HMSQT_QueenLeftStanceTemplate,
					(int)QLSTSS_Forward_L2R,-1,tweeiningtime);
				queenStatusPointer->HModelController.LoopAfterTweening=0;

				break;
			case (RightFoot):
				SetQueenFoot(sbPtr,RightFoot);
				SetQueenShapeAnimSequence_Core(sbPtr,HMSQT_QueenRightStanceTemplate,
					(int)QRSTSS_Forward_R2L,-1,tweeiningtime);
				queenStatusPointer->HModelController.LoopAfterTweening=0;
				
				break;
			default:
				GLOBALASSERT(0);
				break;
		}
		/* Go! */
		queenStatusPointer->moveTimer++;
		GLOBALASSERT(queenStatusPointer->HModelController.Looped==0);
		return;
	}
	
	if (queenStatusPointer->HModelController.Tweening==Controller_NoTweening) 
	{
		BOOL moveHalfSpeed=FALSE;
		if (queenStatusPointer->HModelController.Looped!=0) {
			/* Quirkafleeg */
			GLOBALASSERT(queenStatusPointer->HModelController.Looped==0);
		}

		QueenCalculateTargetInfo(sbPtr);
		//if the queen is close to her target , and the target is not in front of her
		//then she needs to slow down to reduce her turning circle
		if(queenStatusPointer->TargetDistance<3000)
		{
			if(queenStatusPointer->TargetDirection.vz<queenStatusPointer->TargetDirection.vx ||
			   queenStatusPointer->TargetDirection.vz<-queenStatusPointer->TargetDirection.vx)
			{
				moveHalfSpeed=TRUE;
			}
		}
		if(moveHalfSpeed)
			HModel_SetToolsRelativeSpeed(&queenStatusPointer->HModelController,(512*ONE_FIXED)/(QUEEN_CLOSE_SPEED/2));
		else
			HModel_SetToolsRelativeSpeed(&queenStatusPointer->HModelController,(512*ONE_FIXED)/QUEEN_CLOSE_SPEED);

	}


	/* Now... turn to face. */

	{

		DISPLAYBLOCK *dPtr;

		dPtr=sbPtr->SBdptr;
		GLOBALASSERT(dPtr);

		NPCOrientateToVector(sbPtr,&queenStatusPointer->VectToTarget,Queen_Turn_Rate,NULL);

		#if 1
		SetQueenMovement_FromFoot(sbPtr);

		#else
		{
			VECTORCH velocity;
			int dotProduct;
			int runSpeed;
		
			velocity.vx=sbPtr->DynPtr->OrientMat.mat31;
			velocity.vy=0;
			velocity.vz=sbPtr->DynPtr->OrientMat.mat33;

			if ( (velocity.vx==0) && (velocity.vy==0) && (velocity.vz==0) ) {
				sbPtr->DynPtr->LinVelocity.vx = 0;		
				sbPtr->DynPtr->LinVelocity.vy = 0;
				sbPtr->DynPtr->LinVelocity.vz = 0;
				return;			
			}
			
		
			Normalise(&velocity);
		

			sbPtr->DynPtr->LinVelocity.vx = MUL_FIXED(velocity.vx,QUEEN_CLOSE_SPEED);
			sbPtr->DynPtr->LinVelocity.vy = MUL_FIXED(velocity.vy,QUEEN_CLOSE_SPEED);
			sbPtr->DynPtr->LinVelocity.vz = MUL_FIXED(velocity.vz,QUEEN_CLOSE_SPEED);
		}
		#endif

	}

	queenStatusPointer->moveTimer+=NormalFrameTime;
	
	if ((queenStatusPointer->HModelController.Tweening==Controller_NoTweening)
		&&(queenStatusPointer->HModelController.sequence_timer==(ONE_FIXED-1))) {

		queenStatusPointer->current_move=QM_Standby;

		switch (queenStatusPointer->fixed_foot) {
			case (LeftFoot):
				SetQueenFoot(sbPtr,RightFoot);
				break;
			case (RightFoot):
				SetQueenFoot(sbPtr,LeftFoot);
				break;
			default:
				GLOBALASSERT(0);
				break;
		}
		queenStatusPointer->moveTimer=0;
		queenStatusPointer->current_move=queenStatusPointer->next_move;
		queenStatusPointer->next_move=QM_Standby;

	}


}

// QueenIsDamaged: Deals with a hit on the queen: with no health left she is killed (KillQueen); otherwise she screams with pain; an explosion knocks her over (a big one, as a rocket's, stuns her and she ends on her right foot) or plays a hit animation from the side it came from, and she reconsiders what she is doing; a marine's shot cannot destroy a part of her completely (it leaves it 1 health).
void QueenIsDamaged(STRATEGYBLOCK *sbPtr, DAMAGE_PROFILE *damage, int multiple,SECTION_DATA *Section, VECTORCH *incoming, VECTORCH *point) {

	QUEEN_STATUS_BLOCK *queenStatusPointer;

	GLOBALASSERT(sbPtr);
	queenStatusPointer=(QUEEN_STATUS_BLOCK *)(sbPtr->SBdataptr);    
	GLOBALASSERT(queenStatusPointer);

	/* Ouch. */
	if (sbPtr->SBDamageBlock.Health <= 0) {
		if (queenStatusPointer->QueenState!=QBS_Dead) {
			KillQueen(sbPtr,damage,multiple,Section,incoming);
		}
		return;
	}

	//scream a bit
	QueenSoundHurt(sbPtr);

	GLOBALASSERT(damage);
	if(damage->ExplosivePower && incoming)
	{
		/*
		Don't allow the queen to be stunned if she is climbing out of the airlock.
		This would screw up the sequence to much.
		*/
		if(queenStatusPointer->current_move!=QM_Climbing)
		{
			if(!QueenPlayingStunAnimation(&queenStatusPointer->HModelController))
			{
				if((damage->ExplosivePower==2)||(damage->ExplosivePower==6))
				{
					//big explosion, play fall over anim
					SetQueenShapeAnimSequence_Core(sbPtr,HMSQT_QueenGeneral,(int)QGSS_Explosion_Stun,-1,ONE_FIXED>>3);
					queenStatusPointer->HModelController.LoopAfterTweening=0;

					queenStatusPointer->current_move=QM_Stun;

					queenStatusPointer->PlayingHitDelta=TRUE;
					QueenForceReconsider(sbPtr);

					//the queen ends in right stance
					queenStatusPointer->fixed_foot=RightFoot;
					
				}
				else
				{
					//play a hit delta if not already doing so
					if ((queenStatusPointer->hit_delta->timer==(ONE_FIXED-1))
						||(queenStatusPointer->hit_delta->timer==0)) 
					{
						VECTORCH dir=*incoming;
						MATRIXCH WtoL=sbPtr->DynPtr->OrientMat;
						TransposeMatrixCH(&WtoL);
						RotateVector(&dir,&WtoL);

						if(dir.vx>0)
						{
							Start_Delta_Sequence(queenStatusPointer->hit_delta,
								(int)HMSQT_QueenRightStanceTemplate,(int)QRSTSS_RightHit,-1);
							queenStatusPointer->hit_delta->Playing=1;
						}
						else
						{
							Start_Delta_Sequence(queenStatusPointer->hit_delta,
								(int)HMSQT_QueenRightStanceTemplate,(int)QRSTSS_LeftHit,-1);
							queenStatusPointer->hit_delta->Playing=1;
						}

						queenStatusPointer->PlayingHitDelta=TRUE;
						QueenForceReconsider(sbPtr);
						
	
					}
				}
			}
		}
	}

	if(AvP.PlayerType==I_Marine && Section)
	{
		//don't allow the marine to completely destroy a section
		if(Section->current_damage.Health<=0)
		{
			Section->current_damage.Health=1;
		}
	}

}

// Execute_Queen_Dying: Runs a dying queen: nothing; a queen never melts away.
void Execute_Queen_Dying(STRATEGYBLOCK *sbPtr) {

	QUEEN_STATUS_BLOCK *queenStatusPointer;

	GLOBALASSERT(sbPtr);
	queenStatusPointer=(QUEEN_STATUS_BLOCK *)(sbPtr->SBdataptr);    
	GLOBALASSERT(queenStatusPointer);

	/* Here for completeness.  Queens never melt away. */

}

// KillQueen: Kills the queen: plays the kill sound; her state becomes dead; the death target is asked to change state; she plays the face-death animation, does not tear apart, drops what she was carrying (putting gravity back on it), and stops her sounds.
void KillQueen(STRATEGYBLOCK *sbPtr,DAMAGE_PROFILE *damage, int multiple,SECTION_DATA *Section, VECTORCH *incoming)
{	
	QUEEN_STATUS_BLOCK *queenStatusPointer;
	int tkd;

	/* Oh my God!  They've killed Queenie! */

	GLOBALASSERT(sbPtr);
	queenStatusPointer=(QUEEN_STATUS_BLOCK *)(sbPtr->SBdataptr);    
	GLOBALASSERT(queenStatusPointer);

	/* make a sound.  Just this once without a check. */
	Sound_Play(SID_ALIEN_KILL,"d",&sbPtr->DynPtr->Position);

	/*If queen has a death target ,send a request*/
	if(queenStatusPointer->death_target_sbptr)
	{
		RequestState(queenStatusPointer->death_target_sbptr,queenStatusPointer->death_target_request, 0);
		LevelEvents_Happened(NpcNameInTheLevel(sbPtr));
	}
	/* Queens never gibb, they're that hard. */
	
	tkd=TotalKineticDamage(damage);

	/* Deal with sequence. */
	RemoveAllDeltas(&queenStatusPointer->HModelController);

	SetQueenShapeAnimSequence_Core(sbPtr,HMSQT_QueenGeneral,QGSS_FaceDeath,(ONE_FIXED),(ONE_FIXED>>2));

	//if the queen is carrying an object , release it and reset gravity on it
	if(queenStatusPointer->QueenState==QBS_CarryingObject)
	{
		if(!QueenObjectList[queenStatusPointer->CurrentQueenObject]->SBflags.destroyed_but_preserved)
		{
			QueenObjectList[queenStatusPointer->CurrentQueenObject]->DynPtr->GravityOn=1;
			QueenObjectList[queenStatusPointer->CurrentQueenObject]->DynPtr->OnlyCollideWithEnvironment=0;	
			queenStatusPointer->CurrentQueenObject=-1;
		}
	}
	
	
	/* More restrained death than before... */
	{

		queenStatusPointer->QueenState=QBS_Dead;

		/* stop motion */
		LOCALASSERT(sbPtr->DynPtr);
		sbPtr->DynPtr->Friction	= 400000;
		sbPtr->DynPtr->LinImpulse.vx+=sbPtr->DynPtr->LinVelocity.vx;
		sbPtr->DynPtr->LinImpulse.vy+=sbPtr->DynPtr->LinVelocity.vy;
		sbPtr->DynPtr->LinImpulse.vz+=sbPtr->DynPtr->LinVelocity.vz;
		sbPtr->DynPtr->LinVelocity.vx = sbPtr->DynPtr->LinVelocity.vy = sbPtr->DynPtr->LinVelocity.vz = 0;
		sbPtr->DynPtr->IgnoreSameObjectsAsYou = 1;
		/* Experiment... */
		sbPtr->DynPtr->UseStandardGravity=1;

	}


}


// FindQueenObjects: Looks through the level for the things the queen can throw and keeps them in QueenObjectList, and finds the doors of the hangar's airlock; the queen asks for it the first frame she runs.
void FindQueenObjects()
{
	int sbIndex = 0;
	STRATEGYBLOCK *sbPtr;
	
	
	NumQueenObjects=0;
		
	//search through all the strategies for the throwable objects
	//also look for the special airlock doors
	UpperAirlockDoorSbptr=0;
	LowerAirlockDoorSbptr=0;
	LockerDoorSbptr=0;
	UpperAirlockDoorOpen=FALSE;
	LowerAirlockDoorOpen=FALSE;

	while(sbIndex < NumActiveStBlocks)
	{	
		sbPtr = ActiveStBlockList[sbIndex++];
		if(sbPtr->name)
		{	
			if(strstr(sbPtr->name,"QueenAmmo"))
			{
				//the queen moves these through their DynPtr (GLOBALASSERT is empty in Release): skip one without
				if(NumQueenObjects<QUEEN_MAX_OBJECT && sbPtr->DynPtr)
				{
					QueenObjectLastSaidAt[NumQueenObjects]=sbPtr->DynPtr->Position;
					QueenObjectList[NumQueenObjects++]=sbPtr;
					GLOBALASSERT(sbPtr->DynPtr);
					sbPtr->SBflags.preserve_until_end_of_level=1;
				}
			}
			else if(!strcmp(sbPtr->name,"a1door"))
			{
				//the airlock code reads the door's position: a door without a DynPtr is left out
				//(HandleHangarAirlock then skips the airlock)
				if(sbPtr->DynPtr)
				{
					UpperAirlockDoorSbptr=sbPtr;
					UpperAirlockDoorStart=sbPtr->DynPtr->Position;
				}
			}
			else if(!strcmp(sbPtr->name,"a3door"))
			{
				if(sbPtr->DynPtr)
				{
					LowerAirlockDoorSbptr=sbPtr;
					LowerAirlockDoorStart=sbPtr->DynPtr->Position;
				}
			}
			else if(!strcmp(sbPtr->name,"locker door"))
			{
				LockerDoorSbptr=sbPtr;	
				sbPtr->SBflags.preserve_until_end_of_level=1;
			}
		}
	}
}


// CalculateTrajectory: Works out the velocity to throw an object from start with, at obj_speed, to hit dest: it gives 1 and puts the velocity in velocity (and the time it takes in the other argument) when it can hit, and 0 when it cannot or would take too long.
BOOL CalculateTrajectory(VECTORCH* start,VECTORCH* dest,VECTORCH* velocity,int obj_speed,VECTORCH* result)
{
	VECTORCH normal;
	VECTORCH rotated_vel;
	VECTORCH rotated_result;
	int closing_speed;
	int distance;
	int vertical_distance;
	int time_to_target;
	
	//get a normalised vector from start to destination
	normal=*dest;
	SubVector(start,&normal);

	vertical_distance=normal.vy-1000;
	normal.vy=0;	
	
	if(!normal.vx && !normal.vz)
		return FALSE;

	distance=Magnitude(&normal);
		
	Normalise(&normal);

	//apply rotation to velocity that would rotate the normal to (ONE_FIXED,0,0)
	rotated_vel.vx=MUL_FIXED(velocity->vx,normal.vx)+MUL_FIXED(velocity->vz,normal.vz);
	rotated_vel.vy=0;
	rotated_vel.vz=MUL_FIXED(velocity->vx,-normal.vz)+MUL_FIXED(velocity->vz,normal.vx);

	if(rotated_vel.vz>=obj_speed || -rotated_vel.vz>=obj_speed)
	{
		//no hope of hitting
		return FALSE;
	}

	rotated_result.vz=rotated_vel.vz;
	
	//calculate x component using floats
	{
		float z=(float)rotated_result.vz;
		float speed=(float)obj_speed;

		float x=sqrt(speed*speed-z*z);

		rotated_result.vx=x;
	}

	closing_speed=rotated_result.vx-rotated_vel.vx;
	if(closing_speed<=0)
	{
		//can't hit
		return FALSE;
	}

	time_to_target=DIV_FIXED(distance,closing_speed);
	
	if(time_to_target>(3*ONE_FIXED))
	{
		//take to long to hit target
		return FALSE;
	}

	//rotate result back
	result->vx=MUL_FIXED(rotated_result.vx,normal.vx)+MUL_FIXED(rotated_result.vz,-normal.vz);
	result->vy=0;
	result->vz=MUL_FIXED(rotated_result.vx,normal.vz)+MUL_FIXED(rotated_result.vz,normal.vx);

	//calculate required up component
	//u=s/t - a*t/2
	result->vy=DIV_FIXED(vertical_distance,time_to_target)-MUL_FIXED(time_to_target,GRAVITY_STRENGTH/2);

	//we have a targeting solution.
	return TRUE;
}


//calculate target's relative position
static void QueenCalculateTargetInfo(STRATEGYBLOCK *sbPtr)
{
	QUEEN_STATUS_BLOCK *queenStatusPointer;
	GLOBALASSERT(sbPtr);

	queenStatusPointer=(QUEEN_STATUS_BLOCK *)(sbPtr->SBdataptr);    
	GLOBALASSERT(queenStatusPointer);

	if(queenStatusPointer->TargetInfoValid) return;

	{
		MATRIXCH WtoL;

		//get vector from queen to target
		queenStatusPointer->VectToTarget=queenStatusPointer->TargetPos;
		SubVector(&sbPtr->DynPtr->Position,&queenStatusPointer->VectToTarget);

		queenStatusPointer->VectToTarget.vy=0;

		//get length of vector, and then normalise it
		queenStatusPointer->TargetDistance=Approximate3dMagnitude(&queenStatusPointer->VectToTarget);
		Normalise(&queenStatusPointer->VectToTarget);
		
		//rotate vector to queen's local space to get relative direction
		queenStatusPointer->TargetDirection=queenStatusPointer->VectToTarget;
		WtoL=sbPtr->DynPtr->OrientMat;
		TransposeMatrixCH(&WtoL);
		RotateVector(&queenStatusPointer->TargetDirection,&WtoL);



		queenStatusPointer->TargetRelSpeed=0;
		if(!queenStatusPointer->TempTarget && queenStatusPointer->QueenTargetSB)
		{
			if(queenStatusPointer->QueenTargetSB->DynPtr)
			{
				VECTORCH facing;
				facing.vx=sbPtr->DynPtr->OrientMat.mat31;
				facing.vy=sbPtr->DynPtr->OrientMat.mat32;
				facing.vz=sbPtr->DynPtr->OrientMat.mat33;


				queenStatusPointer->TargetRelSpeed=DotProduct(&facing,&queenStatusPointer->QueenTargetSB->DynPtr->LinVelocity);		
			}
		}
	}

	queenStatusPointer->TargetInfoValid=TRUE;
}

// QueenForceReconsider: Makes the queen drop what she is doing and think again (the reconsider state); if she was carrying an object she drops it and gravity is put back on it.
void QueenForceReconsider(STRATEGYBLOCK* sbPtr)
{
	QUEEN_STATUS_BLOCK *queenStatusPointer;
	queenStatusPointer=(QUEEN_STATUS_BLOCK *)(sbPtr->SBdataptr);    

	if(queenStatusPointer->QueenState==QBS_Reconsider) return;

	if(queenStatusPointer->QueenState==QBS_CarryingObject)
	{
		//need to drop the object
		if(queenStatusPointer->CurrentQueenObject!=-1)
		{
			//if the object has been destroyed anywa, don't need to worry about dropping it
			if(!QueenObjectList[queenStatusPointer->CurrentQueenObject]->SBflags.destroyed_but_preserved)
			{
				//put gravity back on
				QueenObjectList[queenStatusPointer->CurrentQueenObject]->DynPtr->GravityOn=1;
				QueenObjectList[queenStatusPointer->CurrentQueenObject]->DynPtr->OnlyCollideWithEnvironment=0;	
				
				{
					MATRIXCH id_mat={ONE_FIXED,0,0,0,ONE_FIXED,0,0,0,ONE_FIXED};
					QueenObjectList[queenStatusPointer->CurrentQueenObject]->DynPtr->OrientMat=id_mat;

				}
				
				//give the object a slight impulse away from the queen
				QueenObjectList[queenStatusPointer->CurrentQueenObject]->DynPtr->LinImpulse.vx+=sbPtr->DynPtr->OrientMat.mat31/10;
				QueenObjectList[queenStatusPointer->CurrentQueenObject]->DynPtr->LinImpulse.vz+=sbPtr->DynPtr->OrientMat.mat33/10;
			}
		}
	}

	queenStatusPointer->CurrentQueenObject=-1;
	queenStatusPointer->QueenState=QBS_Reconsider;
	Queen_SetTarget(queenStatusPointer, Queen_PickPlayer(sbPtr));
	queenStatusPointer->TempTarget=FALSE;
	queenStatusPointer->TargetInfoValid=FALSE;
	queenStatusPointer->TargetPos=queenStatusPointer->QueenTargetSB->DynPtr->Position;					
	
}


#define AirlockMinX 33882
#define AirlockMaxX 45542
#define AirlockMinZ -13936
#define AirlockMaxZ -6266
#define AirlockCentreX ((AirlockMinX+AirlockMaxX)/2)
#define AirlockCentreZ ((AirlockMinZ+AirlockMaxZ)/2)
#define AirlockY   12000
#define HangarFloorLevel 3950

#define AirlockOpeningDistance 2500

#define AirlockOffset 1000
// QueenCheckForAvoidAirlock: In the hangar, keeps the queen from walking into the open airlock: if the upper airlock door is open and she is heading for it she is turned away, unless she has already been in it or is climbing out.
void QueenCheckForAvoidAirlock(STRATEGYBLOCK *sbPtr)
{
	//only need to look out for the airlock in hangar
	if(!stricmp(LevelName,"hangar"))
	{
		QUEEN_STATUS_BLOCK *queenStatusPointer =(QUEEN_STATUS_BLOCK *)(sbPtr->SBdataptr);
		VECTORCH* qpos=&sbPtr->DynPtr->Position;
		VECTORCH* tpos=&queenStatusPointer->TargetPos;

		if(!UpperAirlockDoorOpen) return;
		if(PlayerInTrench) return;

		if(queenStatusPointer->QueenState==QBS_ClimbingOutOfAirlock)
		{
			//not much point in trying to avoid airlock now!
			return;
		}
		if(!queenStatusPointer->BeenInAirlock)
		{
			//if the queen hasn't fallen in yet , then she isn't careful while
			//charging at the player
			if(queenStatusPointer->current_move==QM_ButtCharge)
			{
				return;
			}
		}
		
		if(qpos->vx>AirlockMaxX-1000)
		{
			if(tpos->vx<AirlockMaxX-1000)
			{
				//queen and target are on opposite sides of the max X side
				//find out where the queen's path will intersect the side
				int scale=DIV_FIXED((AirlockMaxX-1000)-qpos->vx,tpos->vx-qpos->vx);
				int zintercept=MUL_FIXED(tpos->vz-qpos->vz,scale)+qpos->vz;

				if(zintercept>=AirlockMinZ && zintercept<=AirlockMaxZ)
				{
								
//					textprint("Airlock Max X\n");
//					return;
					//head for the corner that is closest to the current target
					queenStatusPointer->TargetPos.vx=AirlockMaxX;
					if(abs(AirlockMinZ-tpos->vz)<abs(AirlockMaxZ-tpos->vz))
					{
						queenStatusPointer->TargetPos.vz=AirlockMinZ;
					}
					else
					{
						queenStatusPointer->TargetPos.vz=AirlockMaxZ;
					}
					queenStatusPointer->TempTarget=TRUE;
					queenStatusPointer->TempTargetTimer=ONE_FIXED;
					queenStatusPointer->TargetInfoValid=FALSE;
					return;
				}
			}
		}
		else if(qpos->vx<AirlockMinX+1000)
		{
			if(tpos->vx>AirlockMinX+1000)
			{
				//queen and target are on opposite sides of the min X side
				//find out where the queen's path will intersect the side
				int scale=DIV_FIXED(AirlockMinX+1000-qpos->vx,tpos->vx-qpos->vx);
				int zintercept=MUL_FIXED(tpos->vz-qpos->vz,scale)+qpos->vz;

				if(zintercept>=AirlockMinZ && zintercept<=AirlockMaxZ)
				{
//					textprint("Airlock Min X\n");
//					return;
					//head for the corner that is closest to the current target
					queenStatusPointer->TargetPos.vx=AirlockMinX;
					if(abs(AirlockMinZ-tpos->vz)<abs(AirlockMaxZ-tpos->vz))
					{
						queenStatusPointer->TargetPos.vz=AirlockMinZ;
					}
					else
					{
						queenStatusPointer->TargetPos.vz=AirlockMaxZ;
					}
					queenStatusPointer->TempTarget=TRUE;
					queenStatusPointer->TempTargetTimer=ONE_FIXED;
					queenStatusPointer->TargetInfoValid=FALSE;
					return;
				}
			}
		}
	
		if(qpos->vz>AirlockMaxZ-1000)
		{
			if(tpos->vz<AirlockMaxZ-1000)
			{
				//queen and target are on opposite sides of the max Z side
				//find out where the queen's path will intersect the side
				int scale=DIV_FIXED((AirlockMaxZ-1000)-qpos->vz,tpos->vz-qpos->vz);
				int xintercept=MUL_FIXED(tpos->vx-qpos->vx,scale)+qpos->vx;

				if(xintercept>=AirlockMinX && xintercept<=AirlockMaxX)
				{
//					textprint("Airlock Max Z\n");
//					return;
					//head for the corner that is closest to the current target
					queenStatusPointer->TargetPos.vz=AirlockMaxZ;
					if(abs(AirlockMinX-tpos->vx)<abs(AirlockMaxX-tpos->vx))
					{
						queenStatusPointer->TargetPos.vx=AirlockMinX;
					}
					else
					{
						queenStatusPointer->TargetPos.vx=AirlockMaxX;
					}
					queenStatusPointer->TempTarget=TRUE;
					queenStatusPointer->TempTargetTimer=ONE_FIXED;
					queenStatusPointer->TargetInfoValid=FALSE;
					return;
				}
			}
		}
		else if(qpos->vz<AirlockMinZ+1000)
		{
			if(tpos->vz>AirlockMinZ+1000)
			{
				//queen and target are on opposite sides of the min Z side
				//find out where the queen's path will intersect the side
				int scale=DIV_FIXED(AirlockMinZ+1000-qpos->vz,tpos->vz-qpos->vz);
				int xintercept=MUL_FIXED(tpos->vx-qpos->vx,scale)+qpos->vx;

				if(xintercept>=AirlockMinX && xintercept<=AirlockMaxX)
				{
//					textprint("Airlock Min Z\n");
//					return;
					//head for the corner that is closest to the current target
					queenStatusPointer->TargetPos.vz=AirlockMinZ;
					if(abs(AirlockMinX-tpos->vx)<abs(AirlockMaxX-tpos->vx))
					{
						queenStatusPointer->TargetPos.vx=AirlockMinX;
					}
					else
					{
						queenStatusPointer->TargetPos.vx=AirlockMaxX;
					}
					queenStatusPointer->TempTarget=TRUE;
					queenStatusPointer->TempTargetTimer=ONE_FIXED;
					queenStatusPointer->TargetInfoValid=FALSE;
					return;
				}
			}
		}
  		textprint("Airlock not in the way\n");
	}
}

#define HangarLockerMinX 17104
#define HangarLockerMaxX 19680
#define HangarLockerMinZ -32700
#define HangarLockerMaxZ -29661
#define HangarLockerCentreZ ((HangarLockerMinZ+HangarLockerMaxZ)/2)


// ObjectIsInAirlock: Whether the object's place is inside the airlock's box.
BOOL ObjectIsInAirlock(STRATEGYBLOCK* sbPtr)
{
	GLOBALASSERT(sbPtr);
	GLOBALASSERT(sbPtr->DynPtr);
	
	if(sbPtr->DynPtr->Position.vx>AirlockMinX && sbPtr->DynPtr->Position.vx<AirlockMaxX &&
	   sbPtr->DynPtr->Position.vz>AirlockMinZ && sbPtr->DynPtr->Position.vz<AirlockMaxZ &&
	   sbPtr->DynPtr->Position.vy>(HangarFloorLevel+1000))
	{
		return TRUE;
	}
	return FALSE;

}

// QueenPickupTargetObject: Makes the queen take hold of the object she is going for: its gravity is switched off and collisions with her stopped, her state becomes carrying it, and she heads for the player.
void QueenPickupTargetObject(STRATEGYBLOCK *sbPtr)
{
	QUEEN_STATUS_BLOCK *queenStatusPointer;
	queenStatusPointer=(QUEEN_STATUS_BLOCK *)(sbPtr->SBdataptr);    

	//queen must be going for an object
	if(queenStatusPointer->QueenState!=QBS_GoingForObject) return;

	//disable gravity for object , while it is being carried
	queenStatusPointer->QueenTargetSB->DynPtr->GravityOn=0;
	//also stop it colliding with the queen
	queenStatusPointer->QueenTargetSB->DynPtr->OnlyCollideWithEnvironment=1;

	//change queen's state
	queenStatusPointer->QueenState=QBS_CarryingObject;
	queenStatusPointer->QueenStateTimer=0;
									
	//now heading for the player
	Queen_SetTarget(queenStatusPointer, Queen_PickPlayer(sbPtr));
	queenStatusPointer->TargetPos=queenStatusPointer->QueenTargetSB->DynPtr->Position;					
	queenStatusPointer->TargetInfoValid=FALSE;
	queenStatusPointer->next_move=QM_Close;
	
}

// For the end of the hangar level: are all the players still alive inside the locker? In single player that's just the one.
static BOOL Queen_EveryPlayerIsInLocker(void)
{
	if (AvP.Network == I_No_Network || !NPC_IsDead(Player->ObStrategyBlock))
	{
		if (!(Player->ObWorld.vx > HangarLockerMinX && Player->ObWorld.vx < HangarLockerMaxX && Player->ObWorld.vz > HangarLockerMinZ && Player->ObWorld.vz < HangarLockerMaxZ))
		{
			return FALSE;
		}
	}

	if (AvP.Network != I_No_Network)
	{
		for (int i = 0; i < NumActiveStBlocks; i++)
		{
			STRATEGYBLOCK *const other = ActiveStBlockList[i];

			if (other->I_SBtype == I_BehaviourNetGhost && other->DynPtr && NPC_IsAPlayer(other) && !NPC_IsDead(other))
			{
				VECTORCH const *const place = &other->DynPtr->Position;

				if (!(place->vx > HangarLockerMinX && place->vx < HangarLockerMaxX && place->vz > HangarLockerMinZ && place->vz < HangarLockerMaxZ))
				{
					return FALSE;
				}
			}
		}
	}

	return TRUE;
}

// QueenBehaviour: Runs the queen each frame: the first frame she finds the things she can throw (FindQueenObjects); she has no far behaviour, and is not run until she is in a visible module; she checks for the player winning in the marine level; she recovers from a stun, smashes what is in her way, jumps over obstacles, and then, by her state (QBS_Command, Waypoints, Engagement, GoingForObject, CarryingObject, Reconsider, ClimbingOutOfAirlock), chooses the manoeuvre to run (QueenMove_...): she goes for an object to throw at the player, or for the player, with the flamethrower taken into account; at the end of every move she chooses the next.
void QueenBehaviour(STRATEGYBLOCK *sbPtr)
{
	QUEEN_STATUS_BLOCK *queenStatusPointer;
	DYNAMICSBLOCK *dynPtr = sbPtr->DynPtr;
	int DistanceToPlayer;
	BOOL JumpDesired=FALSE;
	BOOL ConsiderJumping=FALSE;
	
	queenStatusPointer=(QUEEN_STATUS_BLOCK *)(sbPtr->SBdataptr);    
	
	if(NumQueenObjects==-1)
	{
		//first frame...
		//find all objects that the queen can chuck
		FindQueenObjects();
		queenStatusPointer->CurrentQueenObject=-1;
		//she starts with nothing in her hand, even in a game saved while she was carrying something, so she can't go on
		//carrying it: the code for that uses the number just cleared to pick the object, and -1 isn't one
		if(queenStatusPointer->QueenState==QBS_CarryingObject)
		{
			queenStatusPointer->QueenState=QBS_Reconsider;
		}
		//get the queens hand section
		queenStatusPointer->QueenRightHand=GetThisSectionData(queenStatusPointer->HModelController.section_data,"rrrr fing");
	}

	// In a network game a player can leave at any time, and his block goes with him. A block that's gone doesn't have the name it had, so this can't read one that has gone. The same goes for
	// one who has died: she chooses again. In single player her target has never needed this.
	if(AvP.Network!=I_No_Network && queenStatusPointer->QueenTargetSB)
	{
		STRATEGYBLOCK *const target=queenStatusPointer->QueenTargetSB;

		if(!NAME_ISEQUAL(target->SBname,queenStatusPointer->QueenTarget_SBname) || (NPC_IsAPlayer(target) && NPC_IsDead(target)))
		{
			Queen_SetTarget(queenStatusPointer, Queen_PickPlayer(sbPtr));
			queenStatusPointer->TempTarget=FALSE;
			queenStatusPointer->QueenState=QBS_Reconsider;
		}
	}

	if(!queenStatusPointer->QueenActivated)
	{
		//is the queen in a visible module?
		GLOBALASSERT(sbPtr->containingModule);
		// 2 is what this machine's player can see. In a network game another player seeing her counts as well.
		if(ModuleCurrVisArray[sbPtr->containingModule->m_index]==2 ||
		   (AvP.Network!=I_No_Network && ModuleCurrVisArray[sbPtr->containingModule->m_index]!=0))
		{
			queenStatusPointer->QueenActivated=TRUE;
		}
		else
		{
			return;
		}
	}


	HandleHangarAirlock();	
	

	if(queenStatusPointer->QueenState==QBS_Dead)
	{
		//check for victory on marine level.
		if(!stricmp(LevelName,"hangar"))
		{
			//is the player in the locker ('hangar')
			PlayerInLocker=Queen_EveryPlayerIsInLocker();

			//In the marine level the player can only win if he is inside the locker room area ,and 
			//the locker door is shut
			if((PlayerInLocker && LockerDoorIsClosed()) ||
			   !(LowerAirlockDoorOpen && UpperAirlockDoorOpen))	
			{
				AvP.LevelCompleted=1;
			}
		} 

		
		Execute_Queen_Dying(sbPtr);
		return;
	}

			/*----------------------------------**
			** 	Check state of delta animations **
			**----------------------------------*/
	if(queenStatusPointer->PlayingHitDelta)
	{
		//check to see if the queen is still stunned from an explosion
		if (!QueenPlayingStunAnimation(&queenStatusPointer->HModelController) && DeltaAnimation_IsFinished(queenStatusPointer->hit_delta)) 
		{
			queenStatusPointer->hit_delta->Playing=0;
			queenStatusPointer->hit_delta->timer=0;
			
			queenStatusPointer->PlayingHitDelta=FALSE;
			queenStatusPointer->current_move=QM_Close;
			queenStatusPointer->next_move=QM_Standby;
			queenStatusPointer->moveTimer=0;
		}
	}

	if(DeltaAnimation_IsFinished(queenStatusPointer->attack_delta))
	{
		queenStatusPointer->attack_delta->Playing=0;
		queenStatusPointer->attack_delta->timer=0;
	}
	
	queenStatusPointer->TargetInfoValid=FALSE;

	if(queenStatusPointer->CurrentQueenObject!=-1)
	{
		if(QueenObjectList[queenStatusPointer->CurrentQueenObject]->SBflags.destroyed_but_preserved)
		{
			//the object that the queen was going for has been destroyed
			queenStatusPointer->CurrentQueenObject=-1;
			queenStatusPointer->QueenState=QBS_Reconsider;
		}
	}
	
	
	if (sbPtr->SBdptr==NULL) {
		/* No far behaviour. */
		return;
	}

	if(!dynPtr->IsInContactWithFloor && queenStatusPointer->current_move!=QM_Jump && queenStatusPointer->current_move!=QM_Climbing)
	{
		//if queen is not on the ground , and not currently jumping 
		//switch to standby
		queenStatusPointer->current_move=QM_Standby;
	}

	if(dynPtr->IsInContactWithFloor)
	{
		
		if(!stricmp(LevelName,"hangar"))
		{
			//is the player in the trench
			if((dynPtr->Position.vy+1500)<Queen_PlaceOfPlayer(Queen_PickPlayer(sbPtr)).vy)
			{
				PlayerInTrench=TRUE;
				if(queenStatusPointer->QueenState!=QBS_Engagement)
				{
					QueenForceReconsider(sbPtr);
				}
			}
			else
			{
				PlayerInTrench=FALSE;
			}
			//is the player in the locker ('hangar')
			VECTORCH const placeOfPlayer = Queen_PlaceOfPlayer(Queen_PickPlayer(sbPtr));

			if(placeOfPlayer.vx> HangarLockerMinX && placeOfPlayer.vx < HangarLockerMaxX &&
			   placeOfPlayer.vz> HangarLockerMinZ && placeOfPlayer.vz < HangarLockerMaxZ)
				PlayerInLocker=TRUE;
			else
				PlayerInLocker=FALSE;


			//is the queen in the airlock?
			if(UpperAirlockDoorOpen && !LowerAirlockDoorOpen)
			{
				//has the queen fallen into the airlock
				if(ObjectIsInAirlock(sbPtr) && !ObjectIsInAirlock(Queen_PickPlayer(sbPtr)) && queenStatusPointer->QueenState!=QBS_ClimbingOutOfAirlock)
				{
					QueenForceReconsider(sbPtr);
				}
			}

				
		}
	}

	queenStatusPointer->QueenStateTimer+=NormalFrameTime;

	{
		VECTORCH pos=Queen_PlaceOfPlayer(Queen_PickPlayer(sbPtr));
		SubVector(&dynPtr->Position,&pos);
		DistanceToPlayer=Approximate3dMagnitude(&pos);
	}
	
					/*-------------------------------------------------------**
					** 	Check collision reports , and check for need to jump **
					**-------------------------------------------------------*/
	JumpDesired=FALSE;
	
	{
	
		BOOL ignore_obstacles=FALSE;
		if(queenStatusPointer->LastVelocity.vx || queenStatusPointer->LastVelocity.vz ||
		   queenStatusPointer->current_move==QM_Climbing)
		{
		/* Now, smash stuff. */
	
			COLLISIONREPORT *nextReport;

			nextReport = dynPtr->CollisionReportPtr;

			while(nextReport) 
			{
				int normalDotWithVelocity;
				BOOL ConsiderJumpingForThisObject=FALSE;

				{
					VECTORCH normVelocity = sbPtr->DynPtr->LinVelocity;
					normVelocity.vy=0;
					Normalise(&normVelocity);
					normalDotWithVelocity = DotProduct(&(nextReport->ObstacleNormal),&(normVelocity));
				}

				if(normalDotWithVelocity<-20000)//is the object in the way
				{
					if(nextReport->ObstacleNormal.vy<20000 && nextReport->ObstacleNormal.vy>-20000)
					{
						//obstacle is reasonably vertical , may need to jump
						ConsiderJumpingForThisObject=TRUE;
					}
					
					if (nextReport->ObstacleSBPtr) 
					{

						if(nextReport->ObstacleSBPtr->I_SBtype==I_BehaviourInanimateObject)
						{
							INANIMATEOBJECT_STATUSBLOCK* objectstatusptr = static_cast<INANIMATEOBJECT_STATUSBLOCK*>(nextReport->ObstacleSBPtr->SBdataptr);
							if((objectstatusptr)&&(objectstatusptr->Indestructable == 0))
							{
								int i;
								BOOL AllowedToDestroy=TRUE;
								//is this one of the queen's objects?
								for(i=0;i<NumQueenObjects;i++)
								{
									if(QueenObjectList[i]==nextReport->ObstacleSBPtr)
									{
										AllowedToDestroy=FALSE;
									}
								}

								if(AllowedToDestroy)
								{
									/* aha: an object which the queen can destroy... */
									CauseDamageToObject(nextReport->ObstacleSBPtr,&TemplateAmmo[AMMO_NPC_PAQ_CLAW].MaxDamage[AvP.Difficulty], ONE_FIXED,NULL);
									//no need to jump over this
									ConsiderJumpingForThisObject=FALSE;
								}
							}
						}
						else if(nextReport->ObstacleSBPtr->I_SBtype==I_BehaviourTrackObject)
						{
							/* aha: an object which the queen can destroy... */
							CauseDamageToObject(nextReport->ObstacleSBPtr,&TemplateAmmo[AMMO_NPC_PAQ_CLAW].MaxDamage[AvP.Difficulty], ONE_FIXED,NULL);
							//no need to jump over this
							ConsiderJumpingForThisObject=FALSE;
						}
						else
						{
							ConsiderJumpingForThisObject=FALSE;
						}
						
						
						if(queenStatusPointer->QueenState==QBS_GoingForObject)
						{
							//is this the object that the queen was heading for?
							if(nextReport->ObstacleSBPtr==queenStatusPointer->QueenTargetSB)
							{
								QueenPickupTargetObject(sbPtr);

								//no need to jump over this
								ConsiderJumpingForThisObject=FALSE;
								
							}
						}
						else if(queenStatusPointer->QueenState==QBS_CarryingObject)
						{
							//if the queen is colliding with the object she is carrying , ignore it
							if(QueenObjectList[queenStatusPointer->CurrentQueenObject]==nextReport->ObstacleSBPtr)
							{
								//no need to jump over this
								ConsiderJumpingForThisObject=FALSE;
								
							}
						}

						if(NPC_IsAPlayer(nextReport->ObstacleSBPtr))
						{
							ConsiderJumpingForThisObject=FALSE;

							//have we connected with a butt attack
							if(queenStatusPointer->current_move==QM_ButtCharge)
							{
								queenStatusPointer->current_move=QM_ButtAttack;
								queenStatusPointer->next_move=QM_Standby;
								queenStatusPointer->moveTimer=0;

								{
									//knock the player back
									VECTORCH* player_impulse;
									player_impulse=&Player->ObStrategyBlock->DynPtr->LinImpulse;

									if(nextReport->ObstacleSBPtr==Player->ObStrategyBlock)
									{
										player_impulse->vx+=dynPtr->OrientMat.mat31/4;
										player_impulse->vy-=6000;
										player_impulse->vz+=dynPtr->OrientMat.mat33/4;
									}
								}
								{
									//do some damage
									CauseDamageToObject(nextReport->ObstacleSBPtr,&QueenButtDamage, ONE_FIXED,NULL);

								}
							}
							else if(queenStatusPointer->current_move==QM_Climbing)
							{
								//need to push he player out of the way
								if(nextReport->ObstacleSBPtr==Player->ObStrategyBlock)
								{
									Player->ObStrategyBlock->DynPtr->LinImpulse.vx=min(Player->ObStrategyBlock->DynPtr->LinImpulse.vx,-3000);
								}
							}
							else if(queenStatusPointer->QueenState!=QBS_Engagement &&
							   queenStatusPointer->QueenState!=QBS_CarryingObject)
							{
								QueenForceReconsider(sbPtr);
							}

						}
					}
					
					/*Queen climbing out of the airlock?*/
					if(queenStatusPointer->QueenState==QBS_ClimbingOutOfAirlock &&
					   queenStatusPointer->current_move!=QM_Climbing)	

					{
						QueenCalculateTargetInfo(sbPtr);
						if((dynPtr->Position.vx-AirlockMinX)<2800)		
						{
							//queen has hit the end wall , so start climbing
							queenStatusPointer->current_move=QM_Climbing;
							queenStatusPointer->moveTimer=0;
						}
					}


				}
				if(ConsiderJumpingForThisObject) ConsiderJumping=TRUE;
				nextReport = nextReport->NextCollisionReportPtr;
			}
	
		}
		
		//if the queen is approaching the player in the locker
		//ignore obstacles to allow the quuen to get to the player
		if(PlayerInLocker && !queenStatusPointer->TempTarget &&
		   NPC_IsAPlayer(queenStatusPointer->QueenTargetSB))
		{
			QueenCalculateTargetInfo(sbPtr);
			if(queenStatusPointer->TargetDistance<12000)	
			{
				ignore_obstacles=TRUE;
			}
		}
	
		/*If the queen is trying to get out of the airlock , then we don't want to deviate because 
		 of walls getting in the way*/
		if(queenStatusPointer->QueenState==QBS_ClimbingOutOfAirlock)
		{
			ignore_obstacles=TRUE;
		}

		//check for nearby obstacles , and decide whether to jump.
		if(!ignore_obstacles)
		{
			VECTORCH direction;
			VECTORCH position=sbPtr->SBdptr->ObWorld;
			
			QueenCalculateTargetInfo(sbPtr);
			
			direction.vx=dynPtr->OrientMat.mat31;
			direction.vy=0;
			direction.vz=dynPtr->OrientMat.mat33;
			Normalise(&direction);

			
			//only bother to think of jumping if the queen is facing her target

			if(queenStatusPointer->TargetDirection.vz>(queenStatusPointer->TargetDirection.vx*2) && 
			   queenStatusPointer->TargetDirection.vz>-(queenStatusPointer->TargetDirection.vx*2))
			{
				int left_dist,centre_dist,right_dist;
				VECTORCH left_point,centre_point,right_point;
				int distance;

				//do several line of sight tests one metre above ground , in front of queen.
				//if there is nothing near by , then queen should be able to jump over
			
				position.vy-=1000;
				

				LOS_ObjectHitPtr=0;
				FindPolygonInLineOfSight(&queenStatusPointer->VectToTarget,&position,1,sbPtr->SBdptr);
				centre_dist=LOS_Lambda;
				centre_point=LOS_Point;
				if(LOS_ObjectHitPtr && LOS_ObjectHitPtr->ObStrategyBlock)
				{
					if(LOS_ObjectHitPtr->ObStrategyBlock->I_SBtype==I_BehaviourInanimateObject ||
					   LOS_ObjectHitPtr->ObStrategyBlock->I_SBtype==I_BehaviourTrackObject ||
					   LOS_ObjectHitPtr==Player || NPC_IsAPlayer(LOS_ObjectHitPtr->ObStrategyBlock))
					{
						//not an obstacle
						centre_dist=1000000;
					}
				}

				//check on the right
				position.vx+=dynPtr->OrientMat.mat11/32;
				position.vy+=dynPtr->OrientMat.mat12/32;
				position.vz+=dynPtr->OrientMat.mat13/32;
				
				LOS_ObjectHitPtr=0;
				FindPolygonInLineOfSight(&queenStatusPointer->VectToTarget,&position,1,sbPtr->SBdptr);
				right_dist=LOS_Lambda;
				right_point=LOS_Point;
				if(LOS_ObjectHitPtr && LOS_ObjectHitPtr->ObStrategyBlock)
				{
					if(LOS_ObjectHitPtr->ObStrategyBlock->I_SBtype==I_BehaviourInanimateObject ||
					   LOS_ObjectHitPtr->ObStrategyBlock->I_SBtype==I_BehaviourTrackObject ||
					   LOS_ObjectHitPtr==Player || NPC_IsAPlayer(LOS_ObjectHitPtr->ObStrategyBlock))
					{
						//not an obstacle
						right_dist=1000000;
					}
				}
	

				//check on the left
				position.vx-=dynPtr->OrientMat.mat11/16;
				position.vy-=dynPtr->OrientMat.mat12/16;
				position.vz-=dynPtr->OrientMat.mat13/16;
				
				LOS_ObjectHitPtr=0;
				FindPolygonInLineOfSight(&queenStatusPointer->VectToTarget,&position,1,sbPtr->SBdptr);
				left_dist=LOS_Lambda;
				left_point=LOS_Point;
				if(LOS_ObjectHitPtr && LOS_ObjectHitPtr->ObStrategyBlock)
				{
					if(LOS_ObjectHitPtr->ObStrategyBlock->I_SBtype==I_BehaviourInanimateObject ||
					   LOS_ObjectHitPtr->ObStrategyBlock->I_SBtype==I_BehaviourTrackObject ||
					   LOS_ObjectHitPtr==Player || NPC_IsAPlayer(LOS_ObjectHitPtr->ObStrategyBlock))
					{
						//not an obstacle
						left_dist=1000000;
					}
				}

				distance=queenStatusPointer->TargetDistance;
				
				if(distance>10000) distance=10000;
				
				if(right_dist<distance || centre_dist<distance || left_dist<distance)
				{
					if(centre_dist<left_dist && centre_dist<right_dist)
					{
						queenStatusPointer->TargetPos=centre_point;		
					}
					else if(right_dist<left_dist)
					{
						queenStatusPointer->TargetPos=right_point;		
					}
					else
					{
						queenStatusPointer->TargetPos=left_point;		
					}
					/*
					if(right_dist<left_dist)
					{
						queenStatusPointer->TargetPos.vx-=dynPtr->OrientMat.mat11/8;
						queenStatusPointer->TargetPos.vz-=dynPtr->OrientMat.mat13/8;
					}
					else
					{
						queenStatusPointer->TargetPos.vx+=dynPtr->OrientMat.mat11/8;
						queenStatusPointer->TargetPos.vz+=dynPtr->OrientMat.mat13/8;
					}
					queenStatusPointer->TempTarget=TRUE;
					queenStatusPointer->TempTargetTimer=6*ONE_FIXED;
					queenStatusPointer->TargetInfoValid=FALSE;
					*/
				}
				else if(ConsiderJumping)
				{
					JumpDesired=TRUE;
				}
			
			}
		}
		
	}
	

	if(queenStatusPointer->QueenState==QBS_GoingForObject)
	{
		//if the queen is close enought to the object she is going for
		//pick it up even without a collision
		QueenCalculateTargetInfo(sbPtr);

		if(queenStatusPointer->TargetDistance<1000)
		{
			QueenPickupTargetObject(sbPtr);
		}
		
	}
	
	
						/*---------------------------------------------------**
						** 	consider if queen should change her current plan **
						**---------------------------------------------------*/
	{
		
		switch(queenStatusPointer->QueenState)
		{
			case QBS_Reconsider :
			{
				//find closest object that is on the ground
				int closest=-1;
				int DistanceToObject=1000000000;
				int i;

				textprint("Queen Reconsider\n");
				if(queenStatusPointer->PlayingHitDelta)
				{
					break;
				}
				
				if(UpperAirlockDoorOpen && !LowerAirlockDoorOpen)
				{
					
					//has the queen fallen into the airlock
					if(ObjectIsInAirlock(sbPtr))
					{
						//the queen is in the airlock
						if(ObjectIsInAirlock(Queen_PickPlayer(sbPtr)))
						{
							//player is in the airlock with the queen
							//splat him
							queenStatusPointer->QueenState=QBS_Engagement;
							Queen_SetTarget(queenStatusPointer, Queen_PickPlayer(sbPtr));
							queenStatusPointer->TargetPos=queenStatusPointer->QueenTargetSB->DynPtr->Position;					
						}
						else
						{
							//go into get out of airlock mode in that case
							queenStatusPointer->QueenState=QBS_ClimbingOutOfAirlock;
							queenStatusPointer->TempTarget=TRUE;
							queenStatusPointer->TempTargetTimer=50*ONE_FIXED;

							queenStatusPointer->TargetPos.vx=AirlockMinX-6000;
							queenStatusPointer->TargetPos.vz=AirlockCentreZ;

							queenStatusPointer->BeenInAirlock=TRUE;
						}
						queenStatusPointer->QueenStateTimer=0;
						queenStatusPointer->TargetInfoValid=FALSE;
						break;
					}
				}


				for(i=0;i<NumQueenObjects;i++)
				{
					if(!QueenObjectList[i]->SBflags.destroyed_but_preserved)
					{
						if(QueenObjectList[i]->DynPtr->IsInContactWithFloor)
						{
							VECTORCH pos=QueenObjectList[i]->DynPtr->Position;
							int dist;
							SubVector(&dynPtr->Position,&pos);

							if(!stricmp(LevelName,"battle"))
							{
								//In battle , the objects near the egg sack are hard for the queen to get to.
								//So best ignore them.
								if(QueenObjectList[i]->DynPtr->Position.vz>0) continue;
							}
							
							
							//if the y distance is more than 1500 , the object is probably inaccesible
							if(pos.vy<=1500)
							{
								dist=Approximate3dMagnitude(&pos);

								if(dist<DistanceToObject)
								{
									DistanceToObject=dist;
									closest=i;
								}
							}
						}
					}
				}

				{
					int player_value=MUL_FIXED(FastRandom()& 0xffff,DistanceToPlayer/queenStatusPointer->QueenPlayerBias);
					int object_value=MUL_FIXED(FastRandom()& 0xffff,DistanceToObject/queenStatusPointer->QueenObjectBias);

					if(object_value<player_value && closest!=-1 && !PlayerInTrench)
					{
						//go for the object
						queenStatusPointer->QueenState=QBS_GoingForObject;
						queenStatusPointer->CurrentQueenObject=closest;
						Queen_SetTarget(queenStatusPointer, QueenObjectList[queenStatusPointer->CurrentQueenObject]);

						if(!stricmp(LevelName,"hangar"))
						{
							queenStatusPointer->QueenPlayerBias++;
						}
						else
						{
							//int he predator version , make it more likely for the queen to go after the player
							queenStatusPointer->QueenPlayerBias+=3;
						}
						queenStatusPointer->QueenObjectBias--;
						if(queenStatusPointer->QueenObjectBias==0) queenStatusPointer->QueenObjectBias=1;

					}
					else
					{
						//go for the player
						queenStatusPointer->QueenState=QBS_Engagement;
						queenStatusPointer->CurrentQueenObject=-1;
						Queen_SetTarget(queenStatusPointer, Queen_PickPlayer(sbPtr));
						queenStatusPointer->QueenObjectBias++;
						queenStatusPointer->QueenPlayerBias--;
						if(queenStatusPointer->QueenPlayerBias==0)queenStatusPointer->QueenPlayerBias=1;
					}

					queenStatusPointer->TargetPos=queenStatusPointer->QueenTargetSB->DynPtr->Position;					
					queenStatusPointer->QueenStateTimer=0;
					queenStatusPointer->TargetInfoValid=FALSE;
					
				}
				
			
			}
			
			break;

			case QBS_Engagement :
			{
				if(queenStatusPointer->QueenStateTimer>10*ONE_FIXED && DistanceToPlayer>4000)
				{
					queenStatusPointer->QueenState=QBS_Reconsider;
					queenStatusPointer->QueenStateTimer=0;
				}
			}
			textprint("Queen Engagement\n");
			break;

			case QBS_GoingForObject :
			{
				if(queenStatusPointer->QueenStateTimer>15*ONE_FIXED)
				{
					QueenForceReconsider(sbPtr);
				}
			}
			textprint("Queen Going for object\n");
			break;

			case QBS_CarryingObject :
			{
				
				if(queenStatusPointer->QueenStateTimer>15*ONE_FIXED)
				{
					QueenForceReconsider(sbPtr);
				}
				
			}
			textprint("Queen Carrying object\n");
			break;

			case QBS_ClimbingOutOfAirlock :
				textprint("Queen climbing out of airlock\n");
			break;
			
			default: ;
		}	
	}
	textprint("Queen Bias - Object %d  Player %d\n",queenStatusPointer->QueenObjectBias,queenStatusPointer->QueenPlayerBias);
	textprint("Queen Health %d\n",sbPtr->SBDamageBlock.Health>>16);	
	
						/*--------------------**
						** 	Can queen attack? **
						**--------------------*/

	//queen must be in engagement mode , and not avoiding stuff
	if(!queenStatusPointer->TempTarget && queenStatusPointer->QueenState==QBS_Engagement)
	{
		//player must be close enough and in front 90 degree arc
		QueenCalculateTargetInfo(sbPtr);
		if (queenStatusPointer->TargetDistance<4000 ||
		    (queenStatusPointer->TargetDistance<8000 && queenStatusPointer->TargetRelSpeed<1000))  
		{
			if(queenStatusPointer->current_move==QM_Standby ||
			   queenStatusPointer->current_move==QM_Close ||
			   queenStatusPointer->current_move==QM_Charge)
			{

				if(queenStatusPointer->TargetDirection.vz>queenStatusPointer->TargetDirection.vx &&
				   queenStatusPointer->TargetDirection.vz>-queenStatusPointer->TargetDirection.vx)
				{
					int x=queenStatusPointer->TargetDirection.vx;
					x+=(FastRandom() % 80000);
					x-=40000;
					if (x>0) 
					{
						if(PlayerInTrench)
							Queen_Do_Swipe(sbPtr,Queen_Swipe_Right_Low);
						else
							Queen_Do_Swipe(sbPtr,Queen_Swipe_Right);

					} 
					else 
					{
						if(PlayerInTrench)
							Queen_Do_Swipe(sbPtr,Queen_Swipe_Left_Low);
						else
							Queen_Do_Swipe(sbPtr,Queen_Swipe_Left);
					}
				}
			}
		}
	}
	
	 

			/*------------------------------------------**
			** Decide if new movement state is required **
			**------------------------------------------*/


	if(queenStatusPointer->QueenState==QBS_CarryingObject)
	{
		//Queen is lining up to throw object
		QueenCalculateTargetInfo(sbPtr);
		if(queenStatusPointer->TargetDirection.vz>(queenStatusPointer->TargetDirection.vx*2) && 
		   queenStatusPointer->TargetDirection.vz>-(queenStatusPointer->TargetDirection.vx*2) && !queenStatusPointer->TempTarget)
		{
			//Time to throw object at player.
			VECTORCH impulse;
			if(CalculateTrajectory(&QueenObjectList[queenStatusPointer->CurrentQueenObject]->DynPtr->Position,
								   &Queen_PickPlayer(sbPtr)->DynPtr->Position,
								   &Queen_PickPlayer(sbPtr)->DynPtr->LinVelocity,
								   QUEEN_THROWN_OBJECT_SPEED,
								   &impulse))
			{
				//give the object an impulse ,and reinstate gravity
				QueenObjectList[queenStatusPointer->CurrentQueenObject]->DynPtr->LinImpulse=impulse;
				QueenObjectList[queenStatusPointer->CurrentQueenObject]->DynPtr->GravityOn=1;
				QueenObjectList[queenStatusPointer->CurrentQueenObject]->DynPtr->OnlyCollideWithEnvironment=0;	
				{
					MATRIXCH id_mat={ONE_FIXED,0,0,0,ONE_FIXED,0,0,0,ONE_FIXED};
					QueenObjectList[queenStatusPointer->CurrentQueenObject]->DynPtr->OrientMat=id_mat;

				}
				//queen will need to choose a new objective
				queenStatusPointer->QueenState=QBS_Reconsider;
				Queen_SetTarget(queenStatusPointer, Queen_PickPlayer(sbPtr));
				queenStatusPointer->TargetInfoValid=FALSE;
				
			}
			else
			{
				//continue heading for target
				if(queenStatusPointer->current_move==QM_Standby)
				{
					queenStatusPointer->next_move=QM_Close;
				}
			}
  		

		}
		else
		{
			//Queen needs to turn some more
			if(queenStatusPointer->current_move==QM_Standby)
			{
				queenStatusPointer->next_move=QM_Close;
			}
		}
	}
	//if in standby , need to choose a move
	else if(queenStatusPointer->current_move==QM_Standby && queenStatusPointer->QueenState!=QBS_Reconsider)
	{
		QueenCalculateTargetInfo(sbPtr);
		//queen is heading towards object , or player
		if(((queenStatusPointer->TargetDistance>8000)||(queenStatusPointer->TargetDistance>2000 && queenStatusPointer->TargetRelSpeed>QUEEN_CLOSE_SPEED))  &&
		   queenStatusPointer->TargetDirection.vz>queenStatusPointer->TargetDirection.vx &&
		   queenStatusPointer->TargetDirection.vz>-queenStatusPointer->TargetDirection.vx)
		{
			queenStatusPointer->next_move=QM_Charge;
			if(NPC_IsAPlayer(queenStatusPointer->QueenTargetSB))
			{
				//going for player. possibility of butting player
				//Nb. queen can't actually colide with player , if the player is in the locker area
				if((FastRandom()&0xffff)<(ONE_FIXED/2) && !PlayerInLocker)
				{
					queenStatusPointer->next_move=QM_ButtCharge;
				}
			}
			if(PlayerInTrench)
			{
				queenStatusPointer->next_move=QM_ComeToPoint;
			}
		} 
		else if (queenStatusPointer->TargetDistance>3000 || queenStatusPointer->TargetRelSpeed>0) 
		{
			if(NPC_IsAPlayer(queenStatusPointer->QueenTargetSB) && !queenStatusPointer->TempTarget)
				queenStatusPointer->next_move=QM_Close;
			else
				queenStatusPointer->next_move=QM_ComeToPoint;
		} 
		else 
		{
			if(queenStatusPointer->QueenState!=QBS_ClimbingOutOfAirlock)
			{
				if(queenStatusPointer->TempTarget)
				{
					queenStatusPointer->TempTarget=FALSE;
					queenStatusPointer->TargetInfoValid=FALSE;
				}
			}			
			if(queenStatusPointer->QueenState==QBS_GoingForObject)
			{
				//have to keep going until queen hits object
				queenStatusPointer->next_move=QM_Close;
			}
			else
			{
				//queen right next to target now , so wait
				queenStatusPointer->next_move=QM_Standby;
				//assuming queen is facing her target , that is. 
				if(queenStatusPointer->TargetDirection.vz<queenStatusPointer->TargetDirection.vx*2 ||
				   queenStatusPointer->TargetDirection.vz<-queenStatusPointer->TargetDirection.vx*2)
				{
					//queen isn't facing target , so she needs to continue closing after all
					queenStatusPointer->next_move=QM_Close;

				}

			}
		}

	}
	textprint("Queen target distance %d\n",queenStatusPointer->TargetDistance);
	textprint("Queen target position %d : %d : %d\n",queenStatusPointer->TargetPos.vx,queenStatusPointer->TargetPos.vy,queenStatusPointer->TargetPos.vz);
///////////////////////////////////////////////////////////////////////	
				/*--------------------**
				** 	Airlock avoidance **
				**--------------------*/

	QueenCheckForAvoidAirlock(sbPtr);

	if(queenStatusPointer->TempTarget)
	{
		QueenCalculateTargetInfo(sbPtr);
		if(queenStatusPointer->TargetDistance<4000)
		{
			queenStatusPointer->TempTarget=FALSE;
			queenStatusPointer->TargetInfoValid=FALSE;
			
		}
		queenStatusPointer->TempTargetTimer-=NormalFrameTime;
		if(queenStatusPointer->TempTargetTimer<0)
		{
			queenStatusPointer->TempTarget=FALSE;
			queenStatusPointer->TargetInfoValid=FALSE;
		}
	}

	

		/*-------------------------------------------------------------------**
		** 	check for redirecting the queen , if the player is in the locker **
		**-------------------------------------------------------------------*/

	if(!queenStatusPointer->TempTarget && 
		NPC_IsAPlayer(queenStatusPointer->QueenTargetSB) &&
		PlayerInLocker)
	{
		//is the queen in line with the locker area?
		if((dynPtr->Position.vz-HangarLockerMaxZ)*2>dynPtr->Position.vx-HangarLockerMaxX ||
		   (HangarLockerMinZ-dynPtr->Position.vz)*2>dynPtr->Position.vx-HangarLockerMaxX)
		{
			//nope
			queenStatusPointer->TempTarget=TRUE;
			queenStatusPointer->TempTargetTimer=2*ONE_FIXED;
			queenStatusPointer->TargetInfoValid=FALSE;
			
			//move the queen so that she is lined up with the locker
			queenStatusPointer->TargetPos.vx=dynPtr->Position.vx;
			queenStatusPointer->TargetPos.vy=dynPtr->Position.vy;
			queenStatusPointer->TargetPos.vz=HangarLockerCentreZ;
		}	
	}
	
					/*---------------------**
					** 	check for taunting **
					**---------------------*/

	if(queenStatusPointer->QueenTauntTimer>0 )
	{
		queenStatusPointer->QueenTauntTimer-=NormalFrameTime;
		if(NPC_IsAPlayer(queenStatusPointer->QueenTargetSB) && DistanceToPlayer>10000)
		{
			QueenCalculateTargetInfo(sbPtr);
	   		if(queenStatusPointer->TargetDirection.vz>queenStatusPointer->TargetDirection.vx &&
			   queenStatusPointer->TargetDirection.vz>-queenStatusPointer->TargetDirection.vx)
			{
				queenStatusPointer->QueenTauntTimer=0;
				//Queen has recently hit player , and is facing player
				//time to taunt
				queenStatusPointer->next_move=QM_Taunt;
			}
		}
	}
	
				/*-------------------------------**
				** 	Flamethrower avoidance stuff **
				**-------------------------------*/

	//only if queen is trying to attack the player in close combat
	if(queenStatusPointer->QueenState==QBS_Engagement)
	{
		
		
		if(queenStatusPointer->QueenFireTimer>QueenMinimumFireTime)
		{
			/*stop and hiss for a bit*/
			if(queenStatusPointer->current_move==QM_Standby ||
			   queenStatusPointer->current_move==QM_ComeToPoint ||	
			   queenStatusPointer->current_move==QM_ButtCharge ||	
			   queenStatusPointer->current_move==QM_Charge ||	
			   queenStatusPointer->current_move==QM_Close)
			{
				queenStatusPointer->current_move=QM_Hiss;
				queenStatusPointer->moveTimer=0;
			}	
			
		}
		else if(queenStatusPointer->QueenFireTimer==0)
		{
			if(queenStatusPointer->next_move==QM_Hiss)
			{
				queenStatusPointer->next_move=QM_Standby;
			}
			
			if(queenStatusPointer->current_move==QM_Hiss)
			{
				queenStatusPointer->moveTimer=0;
				queenStatusPointer->current_move=queenStatusPointer->next_move;
				queenStatusPointer->next_move=QM_Standby;
					
			}

		}
		//update the timer
		if(TargetIsFiringFlamethrowerAtQueen(sbPtr))
		{
			queenStatusPointer->QueenFireTimer+=NormalFrameTime;
			if(queenStatusPointer->QueenFireTimer>2*ONE_FIXED)
			{
				queenStatusPointer->QueenFireTimer=2*ONE_FIXED;
			}
		}
		else
		{
			queenStatusPointer->QueenFireTimer-=NormalFrameTime;
			if(queenStatusPointer->QueenFireTimer<0)
			{
				queenStatusPointer->QueenFireTimer=0;
			}
		}
	}
	else
	{
		//make sure queen isn't hissing
		if(queenStatusPointer->next_move==QM_Hiss)
		{
			queenStatusPointer->next_move=QM_Standby;
		}
		
		if(queenStatusPointer->current_move==QM_Hiss)
		{
			queenStatusPointer->moveTimer=0;
			queenStatusPointer->current_move=queenStatusPointer->next_move;
			queenStatusPointer->next_move=QM_Standby;
				
		}
		queenStatusPointer->QueenFireTimer=0;
	}
	


	if(!queenStatusPointer->TempTarget)
	{
		//update target location
		queenStatusPointer->TargetPos=queenStatusPointer->QueenTargetSB->DynPtr->Position;					
	}
	
	
	
						/*---------------------------**
						** 	Handle Queeen's movement **
						**---------------------------*/
	
	
	dynPtr->Displacement.vx = 0;
	dynPtr->Displacement.vy = 0;
	dynPtr->Displacement.vz = 0;

	
	if (queenStatusPointer->QueenState!=QBS_Dead) 
	{
		switch (queenStatusPointer->current_move) 
		{
			case (QM_Standby):
			{
				
				textprint("Queen State: Standby\n");
//				db_log3(("Queen State: Standby\n"));
				
				if (queenStatusPointer->next_move==QM_Standby || queenStatusPointer->PlayingHitDelta) 
				{
					/* Do not much. */
					QueenMove_Standby(sbPtr);
				}
				else
				{
					queenStatusPointer->current_move=queenStatusPointer->next_move;
					queenStatusPointer->next_move=QM_Standby;
					queenStatusPointer->moveTimer=0;
					//queenStatusPointer->TargetPos=Queen_Target_Point;
				}
				
				break;
			}
			case (QM_Stun) :
			{
				textprint("Queen State: Stunned\n");
				//don't do anything
				sbPtr->DynPtr->LinVelocity.vx = 0;
				sbPtr->DynPtr->LinVelocity.vy = 0;
				sbPtr->DynPtr->LinVelocity.vz = 0;
				break;
			}

			case (QM_StepForward):
			{
				textprint("Queen State: Step Forward\n");
				/* Move function. */
		   //		QueenMove_StepForward(sbPtr);
				break;
			}
			case (QM_StepBack):
			{
				textprint("Queen State: Step Back\n");
				/* Move function. */
		   		QueenMove_StepBack(sbPtr);
				break;
			}
			case (QM_TurnLeft):
			{
				textprint("Queen State: Turn Left\n");
				/* Move function. */
			//	QueenMove_TurnLeft(sbPtr);
				break;
			}
			case (QM_TurnRight):
			{
				textprint("Queen State: Turn Right\n");
				/* Move function. */
			//	QueenMove_TurnRight(sbPtr);
				break;
			}
			case (QM_ComeToPoint):
			{
				textprint("Queen State: Come To Point\n");
//				db_log3(("Queen State: Come To Point\n"));
				/* Move function. */
			
				if(JumpDesired)
				{
					textprint("Jumping\n");
					sbPtr->DynPtr->LinImpulse.vy-=10000;
					queenStatusPointer->next_move=QM_Standby;
					queenStatusPointer->current_move=QM_Jump;
				}
				else
				{
					QueenMove_Walk(sbPtr);
				}
			
				break;
			}
			case (QM_Taunt):
			{
				textprint("Queen State: Taunt\n");
//				db_log3(("Queen State: Taunt\n"));
				/* Move function. */
				QueenMove_Taunt(sbPtr);
				break;
			}
			case (QM_Hiss):
			{
				textprint("Queen State: Hiss\n");
				/* Move function. */
				QueenMove_Hiss(sbPtr);
				break;
			}
			case (QM_LeftSwipe):
			{
				textprint("Queen State: Left Swipe\n");
			//	QueenMove_LeftSwipe(sbPtr);
				break;
			}
			case (QM_RightSwipe):
			{
				textprint("Queen State: Right Swipe\n");
			//	QueenMove_RightSwipe(sbPtr);
				break;
			}
			
			case (QM_ButtAttack):
			{
				textprint("Queen State: Butt attack\n");
//				db_log3(("Queen State: Butt attack\n"));
				QueenMove_ButtAttack(sbPtr);
				break;
			}
			
			case (QM_Charge):
			{
				textprint("Queen State: Charging\n");
//				db_log3(("Queen State: Charging\n"));
				/* Move function. */
				
				if(JumpDesired)
				{
					textprint("Jumping\n");
					sbPtr->DynPtr->LinImpulse.vy-=10000;
					queenStatusPointer->next_move=QM_Standby;
					queenStatusPointer->current_move=QM_Jump;
				}
				else
				{
				   	QueenMove_Charge(sbPtr);
				}
				
				break;
			}
						
			case (QM_Close):
			{
				textprint("Queen State: Closing\n");
//				db_log3(("Queen State: Closing\n"));
				/* Move function. */


				if(JumpDesired)
				{
					textprint("Jumping\n");
					sbPtr->DynPtr->LinImpulse.vy-=10000;
					queenStatusPointer->next_move=QM_Standby;
					queenStatusPointer->current_move=QM_Jump;
				}
				else
				{
					QueenMove_Close(sbPtr);
				}
				
				break;
			}

			case (QM_ButtCharge) :
			{
				textprint("Queen State: Butt charging\n");
//				db_log3(("Queen State: Butt charging\n"));
				/* Move function. */


				if(JumpDesired)
				{
					textprint("Jumping\n");
					sbPtr->DynPtr->LinImpulse.vy-=10000;
					queenStatusPointer->next_move=QM_Standby;
					queenStatusPointer->current_move=QM_Jump;
				}
				else
				{
					QueenMove_ButtCharge(sbPtr);
				}
				
				break;
			}

			case (QM_Jump):
			{
				textprint("Queen State: Jumping\n");
//				db_log3(("Queen State: Jumping\n"));
				//stay in jump mode until queen hits the floor again
				if(!dynPtr->IsInContactWithFloor)
				{
					sbPtr->DynPtr->LinVelocity.vx=sbPtr->DynPtr->OrientMat.mat31/10;
					sbPtr->DynPtr->LinVelocity.vy=0;
					sbPtr->DynPtr->LinVelocity.vz=sbPtr->DynPtr->OrientMat.mat33/10;
				}
				else
				{
					queenStatusPointer->current_move=queenStatusPointer->next_move;
					queenStatusPointer->next_move=QM_Standby;
					queenStatusPointer->moveTimer=0;
				}
				
				break;
			}

			case (QM_Climbing):
			{
				textprint("Queen State: Climbing\n");
				sbPtr->DynPtr->LinVelocity.vx = 0;
				sbPtr->DynPtr->LinVelocity.vy = 0;
				sbPtr->DynPtr->LinVelocity.vz = 0;
				QueenMove_Climb(sbPtr);
			}
			break;
			
			default:
			{
				GLOBALASSERT(0);
				return;
			}
		}
		HModel_Regen(&queenStatusPointer->HModelController,(20*ONE_FIXED));

	}

	queenStatusPointer->LastVelocity=dynPtr->LinVelocity;
	

				/*----------------------------------**
				** 	Update object queen is carrying **
				**----------------------------------*/
	
	//the hand is a named part of the model, and may be missing
	if(queenStatusPointer->QueenState==QBS_CarryingObject && queenStatusPointer->QueenRightHand)
	{
		ProveHModel(sbPtr->SBdptr->HModelControlBlock,sbPtr->SBdptr);
				
		QueenObjectList[queenStatusPointer->CurrentQueenObject]->DynPtr->Position=queenStatusPointer->QueenRightHand->World_Offset;
		QueenObjectList[queenStatusPointer->CurrentQueenObject]->DynPtr->PrevPosition=queenStatusPointer->QueenRightHand->World_Offset;
		QueenObjectList[queenStatusPointer->CurrentQueenObject]->DynPtr->OrientMat=queenStatusPointer->QueenRightHand->SecMat;
	}

	sbPtr->SBDamageBlock.IsOnFire=0;
	/* That would be silly. */

/*----------------------------------------------------------------------------------------**
** 	Monitor the queen's objects , and check for any high speed collisions with the player **
**----------------------------------------------------------------------------------------*/
	{
		int i;
		for(i=0;i<NumQueenObjects;i++)
		{
			if(!QueenObjectList[i]->SBflags.destroyed_but_preserved)
			{
				BOOL doneBounceNoise=FALSE;

				// Only this machine runs her, so the others are told when it moves. That's only while she has it or it's flying.
				{
					VECTORCH const *const place=&QueenObjectList[i]->DynPtr->Position;
					VECTORCH *const saidAt=&QueenObjectLastSaidAt[i];

					if(place->vx!=saidAt->vx || place->vy!=saidAt->vy || place->vz!=saidAt->vz)
					{
						AddNetMsg_NpcThrownObject(QueenObjectList[i]);
						*saidAt=*place;
					}
				}

				COLLISIONREPORT *nextReport;

				nextReport = QueenObjectList[i]->DynPtr->CollisionReportPtr;

				while(nextReport) 
				{
					int impulse=Approximate3dMagnitude(&QueenObjectList[i]->DynPtr->LinImpulse);
					if(impulse>10000)
					{
						//object hit something while moving quickly , so play a bounce sound
						if(!doneBounceNoise)
						{
							ThrownObjectBounceNoise(i,&nextReport->ObstaclePoint);
							doneBounceNoise=TRUE;
						}
																	
						if(nextReport->ObstacleSBPtr)
						{
							
							if(NPC_IsAPlayer(nextReport->ObstacleSBPtr) ||
							   nextReport->ObstacleSBPtr->I_SBtype==I_BehaviourInanimateObject ||
							   (nextReport->ObstacleSBPtr->name && !strcmp(nextReport->ObstacleSBPtr->name,"locker door")))
							{
								
								//object has hit the player at speed.

								DAMAGE_PROFILE impact_damage=QueenImpactDamage;
								VECTORCH direction;
								VECTORCH hit_object_direction;
								int dotproduct;
								

								//adjust the object's position so it is ear the player 
								//back in the direction that it came from
								direction=QueenObjectList[i]->DynPtr->Position;
								SubVector(&QueenObjectList[i]->DynPtr->PrevPosition,&direction);
								if(direction.vx || direction.vy || direction.vz)
								{
									Normalise(&direction);
								}

								hit_object_direction=nextReport->ObstacleSBPtr->DynPtr->Position;
								SubVector(&nextReport->ObstacleSBPtr->DynPtr->PrevPosition,&hit_object_direction);
								if(hit_object_direction.vx || hit_object_direction.vy || hit_object_direction.vz)
								{
									Normalise(&hit_object_direction);
								}

								dotproduct=Dot(&direction,&hit_object_direction);

								//damage the player
								impact_damage.Impact=40+MUL_FIXED(15,dotproduct);
								CauseDamageToObject(nextReport->ObstacleSBPtr,&impact_damage, ONE_FIXED,NULL);

								//damage the thrown object as well (almost certainly destroying it)
								impact_damage.Impact*=10;
								CauseDamageToObject(QueenObjectList[i],&impact_damage, ONE_FIXED,NULL);
								
								
								{
									//knock the object back
									VECTORCH* impulse;
									impulse=&nextReport->ObstacleSBPtr->DynPtr->LinImpulse;
									impulse->vx+=direction.vx/4;
									impulse->vz+=direction.vz/4;
								}
														
								
								QueenObjectList[i]->DynPtr->Position.vx=nextReport->ObstacleSBPtr->DynPtr->Position.vx+direction.vx/100;
								QueenObjectList[i]->DynPtr->Position.vz=nextReport->ObstacleSBPtr->DynPtr->Position.vz+direction.vz/100;
								QueenObjectList[i]->DynPtr->PrevPosition.vx=QueenObjectList[i]->DynPtr->Position.vx;
								QueenObjectList[i]->DynPtr->PrevPosition.vz=QueenObjectList[i]->DynPtr->Position.vz;

								//set the taunt timer
								queenStatusPointer->QueenTauntTimer=ONE_FIXED/2;						

								break;
							}
						}
					}
					nextReport = nextReport->NextCollisionReportPtr;
				}
	
			}
		}
	}

	QueenSoundHiss(sbPtr);

}


// LockerDoorIsClosed: Whether the locker door is closed: false if the level has no locker door or one without its track data.
static BOOL LockerDoorIsClosed()
{
	TRACK_OBJECT_BEHAV_BLOCK* door;
	static BOOL logged = FALSE;
	GLOBALASSERT(LockerDoorSbptr);
	//GLOBALASSERT is empty in Release: with no "locker door" in the level (or one without its track data) there is
	//no closed locker door, instead of a NULL dereference
	if(!LockerDoorSbptr)
	{
		if(!logged) { LogErrorStringC("LockerDoorIsClosed - the level has no \"locker door\""); logged = TRUE; }
		return FALSE;
	}
	if(LockerDoorSbptr->SBflags.destroyed_but_preserved) return FALSE;
	GLOBALASSERT(LockerDoorSbptr->SBdataptr);
	
	door=(TRACK_OBJECT_BEHAV_BLOCK*)LockerDoorSbptr->SBdataptr;

	GLOBALASSERT(door->to_track);
	if(!door || !door->to_track)
	{
		if(!logged) { LogErrorStringC("LockerDoorIsClosed - the \"locker door\" has no track"); logged = TRUE; }
		return FALSE;
	}

	if(door->to_track->reverse && !door->to_track->playing) return TRUE;

	return FALSE;

}

// HandleHangarAirlock: In the hangar level, works out how far the two pairs of airlock doors are open and, as a wind, damages with the vacuum (VacuumDamage) and turns the gravity off of what stands outside; the queen is damaged faster.
void HandleHangarAirlock()
{
	//only need to look out for the airlock in hangar
	int wind_multiplier=0;

	if(!stricmp(LevelName,"hangar"))
	{
		GLOBALASSERT(UpperAirlockDoorSbptr);
		GLOBALASSERT(UpperAirlockDoorSbptr->DynPtr);
		GLOBALASSERT(LowerAirlockDoorSbptr);
		GLOBALASSERT(LowerAirlockDoorSbptr->DynPtr);
		
		//GLOBALASSERT is empty in Release: without both airlock doors ("a1door", "a3door") there is no airlock to
		//handle, instead of a NULL dereference (the doors stay "closed", as FindQueenObjects left them)
		if(!UpperAirlockDoorSbptr || !UpperAirlockDoorSbptr->DynPtr || !LowerAirlockDoorSbptr || !LowerAirlockDoorSbptr->DynPtr)
		{
			static BOOL logged = FALSE;
			if(!logged) { LogErrorStringC("HandleHangarAirlock - the level has no airlock doors a1door / a3door"); logged = TRUE; }
			return;
		}


		//check to see which of the airlock doors are open
		{
			VECTORCH* door_pos=&UpperAirlockDoorSbptr->DynPtr->Position;
			int upper_open_amount=0;
			int lower_open_amount=0;
			
			if(door_pos->vz==UpperAirlockDoorStart.vz)
			{
				UpperAirlockDoorOpen=FALSE;
			}
			else
			{
				UpperAirlockDoorOpen=TRUE;
				upper_open_amount=DIV_FIXED(door_pos->vz-UpperAirlockDoorStart.vz,AirlockOpeningDistance);
			}
			
			door_pos=&LowerAirlockDoorSbptr->DynPtr->Position;
			if(door_pos->vz==LowerAirlockDoorStart.vz)
			{
				LowerAirlockDoorOpen=FALSE;
			}
			else
			{
				LowerAirlockDoorOpen=TRUE;
				lower_open_amount=DIV_FIXED(door_pos->vz-LowerAirlockDoorStart.vz,AirlockOpeningDistance);
			}
			
			wind_multiplier=MUL_FIXED(upper_open_amount,lower_open_amount);

			if(wind_multiplier<0) wind_multiplier=-wind_multiplier;
			//get a multiplier for the wind strength , based on how far the two pairs of doors are open
			if(wind_multiplier>ONE_FIXED) wind_multiplier=ONE_FIXED;
			
			if(wind_multiplier>=ONE_FIXED)
			{
				AirlockTimeOpen+=NormalFrameTime;
			}
			else
			{
				AirlockTimeOpen=0;
			}
			
		}
		
		if(LowerAirlockDoorOpen && UpperAirlockDoorOpen)
		{
			extern int NumActiveBlocks;

			int i = NumActiveBlocks;
			extern DISPLAYBLOCK *ActiveBlockList[];
			
			textprint("Wind strength %d\n",wind_multiplier);
			
			
			for(i=0;i<NumActiveBlocks;i++)
			{
				STRATEGYBLOCK *sbPtr = ActiveBlockList[i]->ObStrategyBlock;
				if(sbPtr && sbPtr->DynPtr && !sbPtr->DynPtr->IsStatic)
				{
					VECTORCH* pos=&sbPtr->DynPtr->Position;	
					VECTORCH* cur_impulse=&sbPtr->DynPtr->LinImpulse;
					VECTORCH impulse;
					BOOL above_airlock=FALSE;

					if(pos->vx>HangarLockerMinX && pos->vx<HangarLockerMaxX && pos->vz>HangarLockerMinZ && pos->vz<HangarLockerMaxZ)
					{
						if(LockerDoorIsClosed())
						{
							continue;
						}
					}

					if(pos->vy>20000)
					{
						//outside , so damage this object
						if(sbPtr->I_SBtype==I_BehaviourQueenAlien) 
							//the queen has loads of health , so need to damage her quicker
							CauseDamageToObject(sbPtr,&VacuumDamage,NormalFrameTime*30,NULL);
						else
							CauseDamageToObject(sbPtr,&VacuumDamage,NormalFrameTime,NULL);

						if(pos->vy>21000)
						{
							//turn off gravity
							sbPtr->DynPtr->GravityOn=0;
						}
						continue;
					}
					else if(AirlockTimeOpen> 10*ONE_FIXED)
					{
						/*
						After 10 seconds start doing damage to objects even if they aren't outside yet.
						Scale damage so it increases linearly until 30 seconds have passed
						*/
						
						int multiplier;
						AirlockTimeOpen=max(AirlockTimeOpen,30*ONE_FIXED);
						multiplier=MUL_FIXED(NormalFrameTime,(AirlockTimeOpen-10*ONE_FIXED)/20);
												
						CauseDamageToObject(sbPtr,&VacuumDamage,multiplier,NULL);
					}
					
					
					if(pos->vx>AirlockMinX && pos->vx<AirlockMaxX && pos->vz>AirlockMinZ && pos->vz<AirlockMaxZ) above_airlock=TRUE;
					
					
					impulse.vx=AirlockCentreX-pos->vx;
					impulse.vy=0;
					impulse.vz=AirlockCentreZ-pos->vz;
					
					if(!above_airlock && impulse.vx<0)
					{
						if(impulse.vz*2>impulse.vx && impulse.vz*2<-impulse.vx)
						{
							if(impulse.vz>0)
							{
								impulse.vz-=12000;

							}
							else
							{
								impulse.vz+=12000;
							}
						}

					}
					
					Normalise(&impulse);

					impulse.vx/=2;
					if(above_airlock)
						impulse.vy=30000;
					else
						impulse.vy=0;
					impulse.vz/=2;

					if(wind_multiplier<ONE_FIXED)
					{
						impulse.vx=MUL_FIXED(impulse.vx,wind_multiplier);
						impulse.vy=MUL_FIXED(impulse.vy,wind_multiplier);
						impulse.vz=MUL_FIXED(impulse.vz,wind_multiplier);
					}


					if(impulse.vx>0)
					{
						if(impulse.vx>cur_impulse->vx)
						{
							cur_impulse->vx+=MUL_FIXED(impulse.vx,NormalFrameTime);
							cur_impulse->vx=min(cur_impulse->vx,impulse.vx);
						}
					}
					else
					{
						if(impulse.vx<cur_impulse->vx)
						{
							cur_impulse->vx+=MUL_FIXED(impulse.vx,NormalFrameTime);
							cur_impulse->vx=max(cur_impulse->vx,impulse.vx);
						}
					}

					if(impulse.vy>0)
					{
						if(impulse.vy>cur_impulse->vy)
						{
							cur_impulse->vy+=MUL_FIXED(impulse.vy,NormalFrameTime);
							cur_impulse->vy=min(cur_impulse->vy,impulse.vy);
						}
					}
					else
					{
						if(impulse.vy<cur_impulse->vy)
						{
							cur_impulse->vy+=MUL_FIXED(impulse.vy,NormalFrameTime);
							cur_impulse->vy=max(cur_impulse->vy,impulse.vy);
						}
					}
 

					if(impulse.vz>0)
					{
						if(impulse.vz>cur_impulse->vz)
						{
							cur_impulse->vz+=MUL_FIXED(impulse.vz,NormalFrameTime);
							cur_impulse->vz=min(cur_impulse->vz,impulse.vz);
						}
					}
					else
					{
						if(impulse.vz<cur_impulse->vz)
						{
							cur_impulse->vz+=MUL_FIXED(impulse.vz,NormalFrameTime);
							cur_impulse->vz=max(cur_impulse->vz,impulse.vz);
						}
					}


					if((pos->vy+ActiveBlockList[i]->ObMaxY)>3950 && !above_airlock)
					{
						if(sbPtr->DynPtr->UseStandardGravity)
							cur_impulse->vy-=MUL_FIXED(MUL_FIXED(GRAVITY_STRENGTH+5000,NormalFrameTime),wind_multiplier);
						else
							cur_impulse->vy-=MUL_FIXED(MUL_FIXED(5000,NormalFrameTime),wind_multiplier);

					}

					
				}
			}
		}
	}
}


// TargetIsFiringFlamethrowerAtQueen: Whether the player is firing a flamethrower at the queen: the player has to be a marine with the flamethrower firing, the queen has to be heading for the player, and each has to be inside the other's forward 90-degree view.
static BOOL TargetIsFiringFlamethrowerAtQueen(STRATEGYBLOCK *sbPtr)
{
	QUEEN_STATUS_BLOCK *queenStatusPointer;
	GLOBALASSERT(sbPtr);

	queenStatusPointer=(QUEEN_STATUS_BLOCK *)(sbPtr->SBdataptr);    

	
	//only marine has flamethrower
	if(AvP.PlayerType!=I_Marine) return FALSE;

	//queen must be heading for the player
	if(queenStatusPointer->QueenTargetSB!=Player->ObStrategyBlock) return FALSE;
	if(queenStatusPointer->TempTarget) return FALSE;

	QueenCalculateTargetInfo(sbPtr);

	if(queenStatusPointer->TargetDistance>30000) return FALSE; //queen is too far away to be harmed
	//if(queenStatusPointer->TargetDistance<3000) return FALSE; //queen close enough to attack , so she may as well go ahead
	/*
	if (queenStatusPointer->attack_delta->timer!=(ONE_FIXED-1) &&
		queenStatusPointer->attack_delta->timer!=0)
	{
		//currently attacking
		return FALSE;
	} 
	*/
	{
		/* Is the player firing a flamethrower? */
		PLAYER_WEAPON_DATA *weaponPtr;
		PLAYER_STATUS *playerStatusPtr= (PLAYER_STATUS *) (Player->ObStrategyBlock->SBdataptr);
	    GLOBALASSERT(playerStatusPtr);

	    weaponPtr = &(playerStatusPtr->WeaponSlot[playerStatusPtr->SelectedWeaponSlot]);
	
		if (weaponPtr->WeaponIDNumber != WEAPON_FLAMETHROWER) 
		{
			return(FALSE);
		}
		if (weaponPtr->CurrentState != WEAPONSTATE_FIRING_PRIMARY) 
		{
			return(FALSE);
		}
		
	}

	//The player is firing the flamethrower.
	//are the queen and player facing each other

	{

		VECTORCH offset;
		MATRIXCH WtoL;
		
		WtoL=sbPtr->DynPtr->OrientMat;
 	
		offset=sbPtr->DynPtr->Position;
		SubVector(&Player->ObWorld,&offset);
			
		TransposeMatrixCH(&WtoL);
		RotateVector(&offset,&WtoL);

		if ( (offset.vz <0) 
			&& (offset.vz <  offset.vx) 
			&& (offset.vz < -offset.vx) 
			&& (offset.vz <  offset.vy) 
			&& (offset.vz < -offset.vy) ) {
	
			/* 90 horizontal, 90 vertical... continue. */
		} else {
			return(FALSE);
		}
		
		/* Now test it for the other way round. */

		WtoL=Player->ObMat;
		
		offset=Player->ObWorld;
		SubVector(&sbPtr->DynPtr->Position,&offset);
	
		TransposeMatrixCH(&WtoL);
		RotateVector(&offset,&WtoL);

		if ( (offset.vz <0) 
			&& (offset.vz <  offset.vx) 
			&& (offset.vz < -offset.vx) 
			&& (offset.vz <  offset.vy) 
			&& (offset.vz < -offset.vy) ) {
	
			/* 90 horizontal, 90 vertical... continue. */
		} else {
			return(FALSE);
		}

	}
	
	/* If here, then it must be true! */
	return(TRUE);
	

	
}


// MakeNonFragable_Recursion: Marks this part of the model and all the parts under it as not able to be torn off.
static void MakeNonFragable_Recursion(SECTION_DATA *this_section_data)
{
	SECTION_DATA *sdptr;

	sdptr=NULL;

	/* flag this section. */
	this_section_data->sempai->flags|=section_flag_never_frag;

	/* Now call recursion... */

	if (this_section_data->First_Child!=NULL) {
		
		SECTION_DATA *child_list_ptr;

		child_list_ptr=this_section_data->First_Child;

		while (child_list_ptr!=NULL) {
			MakeNonFragable_Recursion(child_list_ptr);
			child_list_ptr=child_list_ptr->Next_Sibling;
		}
	}
	
	return;
}

// MakeNonFragable: Marks every part of the model as not able to be torn off.
static void MakeNonFragable(HMODELCONTROLLER *controller)
{
	MakeNonFragable_Recursion(controller->section_data);
}



/*--------------------**
** Loading and Saving **
**--------------------*/
#include "savegame.h"
#include "save_layout_map.h"   // the save file's layout of this block (added 2026-12-22 for the AvP port)

// The queen as a saved game keeps it: the header, her state and moves, which foot is planted and where it was, the places and timers of her target and of the object she carries, her biases towards objects and the player, her flags and the airlock state, the name of her target, the integrity and damage block of her strategy block, and her dynamics block. Her model and sounds follow it in the save.
typedef struct queen_save_block
{
	SAVE_BLOCK_STRATEGY_HEADER header;

//behaviour block stuff

	QUEEN_BEHAVIOUR_STATE QueenState;
	QUEEN_MANOEUVRE current_move;
	QUEEN_MANOEUVRE next_move;

	QUEEN_FOOT fixed_foot;
	VECTORCH fixed_foot_oldpos;

	VECTORCH TargetPos;

	int moveTimer;

	NPC_WANDERDATA wanderData;

	BOOL TempTarget;//going for an intermediate point
	int TempTargetTimer;//time before queen gives up going for intermediate point

	int CurrentQueenObject;
	int QueenStateTimer;
	int QueenObjectBias;
	int QueenPlayerBias;
	int QueenTauntTimer;
	int QueenFireTimer;
	VECTORCH LastVelocity;

	BOOL BeenInAirlock;
	BOOL QueenActivated; //queen is inactive until seen

	BOOL TargetInfoValid; //have the next three items been set
	int TargetDistance; //distance of current target from queen
	int TargetRelSpeed; //targets speed in queen's direction
	VECTORCH TargetDirection; //targets direction relative to queen
	VECTORCH VectToTarget;

	unsigned int PlayingHitDelta :1;

	int SwerveTimer;
	BOOL SwerveDirection;

	QUEEN_SOUND_CATEGORY lastSoundCategory;

	VECTORCH ClimbStartPosition; //used when climing out of the airlock
	BOOL AttackDoneItsDamage;

//and now those evil globals...
	BOOL PlayerInTrench;
	BOOL PlayerInLocker;
	int AirlockTimeOpen;
	BOOL UpperAirlockDoorOpen;
	BOOL LowerAirlockDoorOpen;
	VECTORCH UpperAirlockDoorStart;
	VECTORCH LowerAirlockDoorStart;


//annoying pointer related things
	char Target_SBname[SB_NAME_LENGTH];

	SECTION_DATA *fixed_foot_section;
	SECTION_DATA* QueenRightHand;

//strategyblock stuff
	int integrity;
	DAMAGEBLOCK SBDamageBlock;
	DYNAMICSBLOCK dynamics;
}QUEEN_SAVE_BLOCK;
static_assert(sizeof(QUEEN_SAVE_BLOCK) == (sizeof(void *) == 4 ? 608 : 632), "QUEEN_SAVE_BLOCK is kept in a file or sent over the network: its size is part of the format");   // a 32-bit build, a 64-bit build

// THE SAVE FILE'S LAYOUT of this block (save_layout_map.h): the Windows 32-bit one, 608 bytes, on every build. What differs on a 64-bit build: the two pointers to
// sections of the queen's model (fixed_foot_section, QueenRightHand: written as 0; LoadStrategy_Queen never reads them, it finds both again in the model), the
// dynamics block (its collision pointer) and the padding that goes with them. What is padding on every build: the unused bits of the unit of PlayingHitDelta
// (bits 1 to 31), and those of the damage block (inside its map). Offsets: MSVC x86, /d1reportSingleClassLayout of queen_save_block.
static constexpr SaveLayoutRegion kQueenRegions[] =
{
	SAVE_LAYOUT_BITS_AFTER(QUEEN_SAVE_BLOCK, VectToTarget, SwerveTimer, 168, 0x1u),
	SAVE_LAYOUT_PTR(QUEEN_SAVE_BLOCK, fixed_foot_section, 252),
	SAVE_LAYOUT_PTR(QUEEN_SAVE_BLOCK, QueenRightHand, 256),
	SAVE_LAYOUT_NEST(QUEEN_SAVE_BLOCK, SBDamageBlock, 264, kSaveLayoutDamageKind, kSaveLayoutDamageFileSize),
	SAVE_LAYOUT_DYNAMICS(QUEEN_SAVE_BLOCK, dynamics, 280),
};
// The layout of the queen block in a save file (save_layout_map.h): the 32-bit Windows layout, on every build.
static constexpr SaveLayoutKind kSaveLayoutQueenLocal = SAVE_LAYOUT_KIND(QUEEN_SAVE_BLOCK, 608, kQueenRegions);
// kSaveLayoutQueen is kSaveLayoutQueenLocal, named here so that the code that checks the save format can use it.
extern const SaveLayoutKind kSaveLayoutQueen = kSaveLayoutQueenLocal;
static_assert(SaveLayout_KindIsSound(kSaveLayoutQueenLocal), "QUEEN_SAVE_BLOCK's save layout map is not sound");

//defines for load/save macros
#define SAVELOAD_BLOCK block
#define SAVELOAD_BEHAV queenStatusPointer

// LoadStrategy_Queen: Puts a saved queen back: a block of the wrong size is ignored, and so is one that names no queen in the level. It takes the saved numbers (her places held to the level's reach; the object she is carrying only if it is one of those she can throw; her two biases only if they are 1 or more), finds her target by name, restores her dynamics and damage block, then her model, sounds, and her hit and attack animations from the blocks that follow.
void LoadStrategy_Queen(SAVE_BLOCK_STRATEGY_HEADER* header)
{
	STRATEGYBLOCK* sbPtr;
	QUEEN_STATUS_BLOCK* queenStatusPointer;
	QUEEN_SAVE_BLOCK* block = (QUEEN_SAVE_BLOCK*) header; 

	//check the size of the save block
	if(header->size!=sizeof(*block)) return;

	//find the existing strategy block
	sbPtr = FindSBWithName(header->SBname);
	if(!sbPtr) return;

	//make sure the strategy found is of the right type
	if(sbPtr->I_SBtype != I_BehaviourQueenAlien) return;

	queenStatusPointer =(QUEEN_STATUS_BLOCK*) sbPtr->SBdataptr;

	//normally done on first frame , but need to do this here when loading
	FindQueenObjects();
	
	
	//start copying stuff
	COPYELEMENT_LOAD(QueenState)
	COPYELEMENT_LOAD(current_move)
	COPYELEMENT_LOAD(next_move)

	COPYELEMENT_LOAD(fixed_foot)
	HOLDPLACE_LOAD(fixed_foot_oldpos)

	HOLDPLACE_LOAD(TargetPos)

	COPYELEMENT_LOAD(moveTimer)

	COPYELEMENT_LOAD(wanderData.currentModule)
	HOLDPLACE_LOAD(wanderData.worldPosition)   // THE LEVEL'S REACH (save_checks.h)

	COPYELEMENT_LOAD(TempTarget)//going for an intermediate point
	COPYELEMENT_LOAD(TempTargetTimer)//time before queen gives up going for intermediate point

	//this picks an entry in QueenObjectList, and the Queen writes to whatever is there, so it has to be one of them
	queenStatusPointer->CurrentQueenObject = Save_PlaceInListOrNone(block->CurrentQueenObject, NumQueenObjects);
	COPYELEMENT_LOAD(QueenStateTimer)
	//the game divides by these two, and keeps them at 1 or more
	if(block->QueenObjectBias >= 1)
	{
		COPYELEMENT_LOAD(QueenObjectBias)
	}
	else
	{
		Save_NoteRefused("the Queen's bias");
	}
	if(block->QueenPlayerBias >= 1)
	{
		COPYELEMENT_LOAD(QueenPlayerBias)
	}
	else
	{
		Save_NoteRefused("the Queen's bias");
	}
	COPYELEMENT_LOAD(QueenTauntTimer)
	COPYELEMENT_LOAD(QueenFireTimer)
	HOLDSPEED_LOAD(LastVelocity)

	COPYELEMENT_LOAD(BeenInAirlock)
	COPYELEMENT_LOAD(QueenActivated) //queen is inactive until seen

	COPYELEMENT_LOAD(TargetInfoValid) //have the next three items been set
	COPYELEMENT_LOAD(TargetDistance) //distance of current target from queen
	COPYELEMENT_LOAD(TargetRelSpeed) //targets speed in queen's direction
	HOLDDISTANCE_LOAD(TargetDirection) //targets direction relative to queen
	HOLDDISTANCE_LOAD(VectToTarget)

	COPYELEMENT_LOAD(PlayingHitDelta)
	COPYELEMENT_LOAD(SwerveTimer)
	COPYELEMENT_LOAD(SwerveDirection)
	COPYELEMENT_LOAD(lastSoundCategory)

	HOLDPLACE_LOAD(ClimbStartPosition) //used when climing out of the airlock
	COPYELEMENT_LOAD(AttackDoneItsDamage)

	//load globals
	PlayerInTrench = block->PlayerInTrench;
	PlayerInLocker = block->PlayerInLocker;
	AirlockTimeOpen = block->AirlockTimeOpen;
	UpperAirlockDoorOpen = block->UpperAirlockDoorOpen;
	LowerAirlockDoorOpen = block->LowerAirlockDoorOpen;
	Save_HoldPlace(&UpperAirlockDoorStart, &block->UpperAirlockDoorStart);
	Save_HoldPlace(&LowerAirlockDoorStart, &block->LowerAirlockDoorStart);
	

	//load target
	Queen_SetTarget(queenStatusPointer, FindSBWithName(block->Target_SBname));


	//copy strategy block stuff
	Save_RestoreDynamics(sbPtr->DynPtr, &block->dynamics, kSaveHoldsWallsAndGravityOff);
	sbPtr->integrity = block->integrity;
	sbPtr->SBDamageBlock = block->SBDamageBlock;

	//load hierarchy
	{
		SAVE_BLOCK_HEADER* hier_header = GetNextBlockIfOfType(SaveBlock_Hierarchy);
		if(hier_header)
		{
			LoadHierarchy(hier_header,&queenStatusPointer->HModelController);
		}
	}

	//get delta controller pointers
	queenStatusPointer->attack_delta=Get_Delta_Sequence(&queenStatusPointer->HModelController,"attack");
 	queenStatusPointer->hit_delta=Get_Delta_Sequence(&queenStatusPointer->HModelController,"hit");

	

	//get section data pointers

	if(queenStatusPointer->fixed_foot == LeftFoot)
	{
		queenStatusPointer->fixed_foot_section=GetThisSectionData(queenStatusPointer->HModelController.section_data,
				"left foot");
	}
	else
	{
		queenStatusPointer->fixed_foot_section=GetThisSectionData(queenStatusPointer->HModelController.section_data,
				"right foot");

	}

	queenStatusPointer->QueenRightHand=GetThisSectionData(queenStatusPointer->HModelController.section_data,"rrrr fing");

	Load_SoundState(&queenStatusPointer->soundHandle);

	//these two animations are used every frame without checking. They're added when the Queen is made, and nothing
	//removes them, so a Queen without them comes from a damaged or made-up save file, and is left out of the game
	if(!queenStatusPointer->attack_delta || !queenStatusPointer->hit_delta)
	{
		DestroyAnyStrategyBlock(sbPtr);
	}
}

// SaveStrategy_Queen: Saves a queen: her numbers, the name of her target, her damage and dynamics blocks (without the collision list), then her model and sounds.
void SaveStrategy_Queen(STRATEGYBLOCK* sbPtr)
{
	QUEEN_STATUS_BLOCK* queenStatusPointer;
	QUEEN_SAVE_BLOCK* block;

	GET_STRATEGY_SAVE_BLOCK(QUEEN_SAVE_BLOCK,block,sbPtr);
	queenStatusPointer = (QUEEN_STATUS_BLOCK*) sbPtr->SBdataptr;

	//start copying stuff
	COPYELEMENT_SAVE(QueenState)
	COPYELEMENT_SAVE(current_move)
	COPYELEMENT_SAVE(next_move)

	COPYELEMENT_SAVE(fixed_foot)
	COPYELEMENT_SAVE(fixed_foot_oldpos)

	COPYELEMENT_SAVE(TargetPos)

	COPYELEMENT_SAVE(moveTimer)

	COPYELEMENT_SAVE(wanderData)

	COPYELEMENT_SAVE(TempTarget)//going for an intermediate point
	COPYELEMENT_SAVE(TempTargetTimer)//time before queen gives up going for intermediate point

	COPYELEMENT_SAVE(CurrentQueenObject)
	COPYELEMENT_SAVE(QueenStateTimer)
	COPYELEMENT_SAVE(QueenObjectBias)
	COPYELEMENT_SAVE(QueenPlayerBias)
	COPYELEMENT_SAVE(QueenTauntTimer)
	COPYELEMENT_SAVE(QueenFireTimer)
	COPYELEMENT_SAVE(LastVelocity)

	COPYELEMENT_SAVE(BeenInAirlock)
	COPYELEMENT_SAVE(QueenActivated) //queen is inactive until seen

	COPYELEMENT_SAVE(TargetInfoValid) //have the next three items been set
	COPYELEMENT_SAVE(TargetDistance) //distance of current target from queen
	COPYELEMENT_SAVE(TargetRelSpeed) //targets speed in queen's direction
	COPYELEMENT_SAVE(TargetDirection) //targets direction relative to queen
	COPYELEMENT_SAVE(VectToTarget)

	COPYELEMENT_SAVE(PlayingHitDelta)
	COPYELEMENT_SAVE(SwerveTimer)
	COPYELEMENT_SAVE(SwerveDirection)
	COPYELEMENT_SAVE(lastSoundCategory)

	COPYELEMENT_SAVE(ClimbStartPosition) //used when climing out of the airlock
	COPYELEMENT_SAVE(AttackDoneItsDamage)

	//save globals
	block->PlayerInTrench = PlayerInTrench;
	block->PlayerInLocker = PlayerInLocker;
	block->AirlockTimeOpen = AirlockTimeOpen;
	block->UpperAirlockDoorOpen = UpperAirlockDoorOpen;
	block->LowerAirlockDoorOpen = LowerAirlockDoorOpen;
	block->UpperAirlockDoorStart = UpperAirlockDoorStart;
	block->LowerAirlockDoorStart =	LowerAirlockDoorStart;

	//save target
	if(queenStatusPointer->QueenTargetSB)
	{
		COPY_NAME(block->Target_SBname,queenStatusPointer->QueenTargetSB->SBname);
	}
	else
	{
		COPY_NAME(block->Target_SBname,Null_Name);
	}

	//save strategy block stuff
	block->dynamics = *sbPtr->DynPtr;
	block->dynamics.CollisionReportPtr=0;
	
	block->integrity = sbPtr->integrity;
	block->SBDamageBlock = sbPtr->SBDamageBlock;

	//save the hierarchy
	SaveHierarchy(&queenStatusPointer->HModelController);

	Save_SoundState(&queenStatusPointer->soundHandle);
}