// Modified 2026-11-06 for the AvP port:
//   a facehugger keeps which player it is after
/* Patrick 27/2/97 --------------------------------------------
  Header file for facehugger support functions
  -------------------------------------------------------------*/

#ifndef _bhfhug_h_
#define _bhfhug_h_ 1

#include "bh_predator.h"

/* ------------------------------------------------------------
  Some enums
  -------------------------------------------------------------*/
typedef enum FhugSequence
{
	FhSQ_Run,
	FhSQ_Attack,
	FhSQ_Stand,
	FhSQ_Jump,
}FHUG_SEQUENCE;

// The first five animations of the facehugger's model (set HMSQT_Hugger), numbered from 0: stand, run, dies, jump and attack (HuggerSubSequences in sequences.h has the whole list).
typedef enum FhugHModelSequence {
	FhSSQ_Stand	= 0,
	FhSSQ_Run,
	FhSSQ_Dies,
	FhSSQ_Jump,
	FhSSQ_Attack,
} FHUG_HMODEL_SEQUENCE;

#include "sequences.h"

// What a facehugger is doing: approaching the player, attacking (it is on the player's face), waiting, getting round something, dying, floating (before it is woken), jumping (in the air), or about to jump (turning to face its target first).
typedef enum facehugger_near_bhstate
{
	FHNS_Approach,
	FHNS_Attack,
	FHNS_Wait,
	FHNS_Avoidance,
	FHNS_Dying,
	FHNS_Floating,
	FHNS_Jumping,
	FHNS_AboutToJump,
}FACEHUGGER_NEAR_BHSTATE;

/* ------------------------------------------------------------
  Some structures
  -------------------------------------------------------------*/
typedef struct facehuggerStatusBlock
{
	signed int health;
	FACEHUGGER_NEAR_BHSTATE nearBehaviourState;
	int stateTimer;
	int DoomTimer;
	int CurveRadius;
	int CurveLength;
	int CurveTimeOut;
  	unsigned int jumping :1;
	NPC_MOVEMENTDATA moveData;
	HMODELCONTROLLER HModelController;
	STRATEGYBLOCK *Target;					/* the player it's after */
	char Target_SBname[SB_NAME_LENGTH];		/* the name it had when it chose them: a block that's gone doesn't have it any more */
	int soundHandle;
	int soundHandle2;

	char death_target_ID[SB_NAME_LENGTH];
	STRATEGYBLOCK* death_target_sbptr;
	int death_target_request;
}FACEHUGGER_STATUS_BLOCK;

// What the level file holds for one facehugger: its place, its shape, its name, whether it starts inactive (floating), and the name and request of its death target.
typedef struct tools_data_facehugger
{
	struct vectorch position;
	int shapeIndex;
	char nameID[SB_NAME_LENGTH];
	int startInactive;

	char death_target_ID[SB_NAME_LENGTH];
	int death_target_request;
}TOOLS_DATA_FACEHUGGER;

/* ------------------------------------------------------------
  Some structures
  -------------------------------------------------------------*/
#define FACEHUGGER_STARTING_HEALTH			5
#define NO_OF_FRAGMENTS_FROM_DEAD_FHUGA	 	10
#define FACEHUGGER_NEAR_SPEED				4000/* 8000 */
#define FACEHUGGER_JUMPSPEED				6000/* 10000 */
#define FACEHUGGER_JUMPDISTANCE				3000
#define FACEHUGGER_ATTACKYOFFSET			(-300)/*300*/
#define FACEHUGGER_ATTACKZOFFSET			(325)/*2000*/
#define	FACEHUGGER_NEARATTACKTIME			(ONE_FIXED>>2)
#define	FACEHUGGER_NEARATTACKDAMAGE			10
#define FACEHUGGER_DYINGTIME				(ONE_FIXED<<2)
#define FACEHUGGER_EXPIRY_TIME				5
#define FACEHUGGER_JUMP_SPEED				(15000)

/* ------------------------------------------------------------
  Some prototypes
  -------------------------------------------------------------*/
void InitFacehuggerBehaviour(void* bhdata, STRATEGYBLOCK *sbPtr);
// Runs a facehugger each frame: with no module it destroys itself; it has only near behaviour, so, when it is drawn, it runs the function for its state (approach, attack, wait, avoidance, dying, float, jumping or about to jump). A fire on it hurts it and plays the fire sound. When it has died (its dying time has run out) it is destroyed, and one that has lived longer than FACEHUGGER_EXPIRY_TIME seconds is killed.
void FacehuggerBehaviour(STRATEGYBLOCK *sbPtr);
// Makes the facehugger drawn: a display block for it, at its place and turn, with its model and a velocity of 0. Unless it is floating it chooses a target (Hugger_ChooseTarget): with one, it approaches (running), without, it waits (standing). If no display block can be made it stays far.
void MakeFacehuggerNear(STRATEGYBLOCK *sbPtr);
// Takes the facehugger's display block away and sets its velocity to 0.
void MakeFacehuggerFar(STRATEGYBLOCK *sbPtr);
// Deals with a hit on a facehugger: a floating one wakes up; and when its health has run out and it is not dying, the kill is counted for the game's statistics and it is killed (KillFaceHugger).
void FacehuggerIsDamaged(STRATEGYBLOCK *sbPtr, DAMAGE_PROFILE *damage, int multiple);
// Wakes a floating facehugger: it starts approaching, with gravity on and its running animation. Any other state is left alone.
void Wake_Hugger(STRATEGYBLOCK *sbPtr);

#endif
