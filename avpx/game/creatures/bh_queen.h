// Modified 2026-11-06 for the AvP port:
//   the name of what the queen is after
/* ChrisF 17/3/98 ------------------------------------------------
  Header file for alien queen support functions
  -----------------------------------------------------------------*/

#ifndef _bhqueen_h_
#define _bhqueen_h_ 1

#include "bh_predator.h"
#include "scream.h"

// What the queen is doing: obeying an in-game console command, following her waypoints, engaging (going for the player), going for an object to throw, carrying one, reconsidering what to do, climbing out of the airlock (in the hangar), or dead.
typedef enum queen_behaviour_state {

	QBS_Command,
	QBS_Waypoints,
	QBS_Engagement,
	QBS_GoingForObject,
	QBS_CarryingObject,
	QBS_Reconsider,
	QBS_ClimbingOutOfAirlock,
	QBS_Dead,

} QUEEN_BEHAVIOUR_STATE;

// The manoeuvres the queen can run, each one an animation that moves her: standing, stepping forward or back, turning left or right, coming to a point, taunting, hissing, swiping with the left or right hand, charging, closing in on a target, jumping, a butt charge and a butt attack, being stunned, climbing, changing the way she faces, and approaching a wall.
typedef enum queen_manoeuvre {
	QM_Standby,
	QM_StepForward,
	QM_StepBack,
	QM_TurnLeft,
	QM_TurnRight,
	QM_ComeToPoint,
	QM_Taunt,
	QM_Hiss,
	QM_LeftSwipe,
	QM_RightSwipe,
	QM_Charge,
	QM_Close,
	QM_Jump,
	QM_ButtCharge,
	QM_ButtAttack,
	QM_Stun,
	QM_Climbing,
	QM_ChangeFacing,
	QM_ApproachWall,
} QUEEN_MANOEUVRE;

// Which of the queen's feet is planted while she moves: the left or the right.
typedef enum queen_foot {
	LeftFoot,
	RightFoot,
} QUEEN_FOOT;

// What the level file holds for the queen: her place, her shape, her name, and the name and request of her death target.
typedef struct tools_data_queen
{
	struct vectorch position;
	int shapeIndex;
	char nameID[SB_NAME_LENGTH];
	char death_target_ID[SB_NAME_LENGTH]; 
	int death_target_request;
}TOOLS_DATA_QUEEN;

// The data of the queen: her state, the manoeuvre she is doing and the one after it, which foot is planted (its section and where it was), her hit and attack animations, her target place, her movement and wander data, her model, her death target, whether she is going for an intermediate point, the object she goes for or carries and her biases towards objects and the player, her taunt and fire timers, her right hand, her target (the block and its name) and what she knows of it (its distance, speed and direction), whether she has been in the airlock, whether she has been woken, the swerve, the place she climbs out of the airlock from, whether the attack has done its damage, the airlock doors and their starting places, her sound and the kind she played last.
typedef struct queenStatusBlock
{
	QUEEN_BEHAVIOUR_STATE QueenState;
	QUEEN_MANOEUVRE current_move;
	QUEEN_MANOEUVRE next_move;

	QUEEN_FOOT fixed_foot;
	SECTION_DATA *fixed_foot_section;
	VECTORCH fixed_foot_oldpos;

	DELTA_CONTROLLER *attack_delta;
	DELTA_CONTROLLER *hit_delta;
	VECTORCH TargetPos;

	int moveTimer;

	NPC_MOVEMENTDATA moveData;
	NPC_WANDERDATA wanderData;
	HMODELCONTROLLER HModelController;

	char death_target_ID[SB_NAME_LENGTH];
	STRATEGYBLOCK* death_target_sbptr;
	int death_target_request;

	BOOL TempTarget;//going for an intermediate point
	int TempTargetTimer;//time before queen gives up going for intermediate point

	int CurrentQueenObject;
	int QueenStateTimer;
	int QueenObjectBias;
	int QueenPlayerBias;
	int QueenTauntTimer;
	int QueenFireTimer;
	VECTORCH LastVelocity;
	SECTION_DATA* QueenRightHand;
	STRATEGYBLOCK* QueenTargetSB;
	char QueenTarget_SBname[SB_NAME_LENGTH];	/* the name it had when she chose it: a block that's gone doesn't have it any more */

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

	VECTORCH ClimbStartPosition; //used when climing out of the airlock
	BOOL AttackDoneItsDamage;

	/*special hangar airlock state stuff*/
	STRATEGYBLOCK* upper_airlockdoor_sbptr;
	VECTORCH upper_airlockdoor_start;
	STRATEGYBLOCK* lower_airlockdoor_sbptr;
	VECTORCH lower_airlockdoor_start;

	int soundHandle;
	QUEEN_SOUND_CATEGORY lastSoundCategory;


} QUEEN_STATUS_BLOCK;

 
// Defined in bh_queen.cpp: sets up the queen from the level file's data.
void InitQueenBehaviour(void* bhdata, STRATEGYBLOCK *sbPtr);
// Runs the queen each frame (see QueenBehaviour in bh_queen.cpp): she goes for objects to throw at the player, and for the player, running a manoeuvre at a time.
void QueenBehaviour(STRATEGYBLOCK *sbPtr);
// Makes the queen drawn: a display block for her, at her place and turn, with her model; if none can be made she stays far.
void MakeQueenNear(STRATEGYBLOCK *sbPtr);
// Takes the queen's display block away and sets her velocity to 0.
void MakeQueenFar(STRATEGYBLOCK *sbPtr);
// Deals with a hit on the queen: with no health left she is killed; otherwise she screams, and an explosion or a hit makes her play a stun or a hit animation and think again; Section is the part that was hit, incoming the direction of the hit and point the place.
void QueenIsDamaged(STRATEGYBLOCK *sbPtr, DAMAGE_PROFILE *damage, int multiple,SECTION_DATA *Section, VECTORCH *incoming, VECTORCH *point);

#endif
