/* Patrick 18/2/97 ------------------------------------------------
  Header file for alien queen and predator-alien support functions
  -----------------------------------------------------------------*/

#ifndef _bhpaq_h_
#define _bhpaq_h_ 1

#include "bh_predator.h"

/* Patrick 18/2/97 ------------------------------------------------
  Some enumerations
-----------------------------------------------------------------*/
typedef enum PaqSequence
{
	PaqSQ_Run,
	PaqSQ_Attack,
	PaqSQ_Stand,
	PaqSQ_Dying,
	PaqSQ_Dead,
	PaqSQ_Attack2,
}PAQ_SEQUENCE;

// What a predator-alien or queen does while out of sight: wait, hunt, wander or die.
typedef enum paq_far_bhstate
{
	PAQFS_Wait,
	PAQFS_Hunt,
	PAQFS_Wander,
	PAQFS_Dying,
}PAQ_FAR_BHSTATE;

// What a predator-alien or queen does while near (drawn): wait, approach, attack, wander, avoid something in its way, or die.
typedef enum paq_near_bhstate
{
	PAQNS_Wait,
	PAQNS_Approach,
	PAQNS_Attack,
	PAQNS_Wander,
	PAQNS_Avoidance,
	PAQNS_Dying,
}PAQ_NEAR_BHSTATE;

/* Patrick 18/2/97 ------------------------------------------------
  Some structures
-----------------------------------------------------------------*/
typedef struct paqStatusBlock
{
	signed int health;
	signed int nearSpeed;
	signed int damageInflicted;
	PAQ_FAR_BHSTATE FarBehaviourState;
	PAQ_NEAR_BHSTATE NearBehaviourState;
	int stateTimer;
	SHAPEANIMATIONCONTROLLER ShpAnimCtrl;
	HMODELCONTROLLER HModelController;
	NPC_MOVEMENTDATA moveData;
	NPC_WANDERDATA wanderData;
}PAQ_STATUS_BLOCK;

// What the level file holds for one predator-alien or queen: its place, its shape and its name.
typedef struct tools_data_paq
{
	struct vectorch position;
	int shapeIndex;
	char nameID[SB_NAME_LENGTH];
}TOOLS_DATA_PAQ;

/* Patrick 18/2/97 ------------------------------------------------
  Some defines
-----------------------------------------------------------------*/
#define PRAL_STARTING_HEALTH			700
#define QUEEN_STARTING_HEALTH			1400
#define NO_OF_FRAGMENTS_FROM_DEAD_PAQ	10
#define PRAL_NEAR_SPEED					10000 	/* mm/s */
#define QUEEN_NEAR_SPEED				12000 	/* mm/s */
#define PRAL_NEAR_DAMAGE				20 		/* mm/s */
#define QUEEN_NEAR_DAMAGE				40 		/* mm/s */
#define PAQ_CLOSE_ATTACK_RANGE			1500 	/* mm */
#define PAQ_NEAR_VIEW_WIDTH				500		/* mm */
/* 1-1.5 seconds in 16ths of a second */
#define PAQ_FAR_MOVE_TIME			((16+(FastRandom()&0x07))*(ONE_FIXED>>4))
#define PAQ_NEAR_CLOSEATTACK_TIME	(ONE_FIXED>>1)	/* 1/2 second */
/* random time between 1 and 2 seconds,in fixed point,with granularity 1/8th second */
#define PAQ_NEARWAITTIME			(ONE_FIXED+((FastRandom()&0x7)*(ONE_FIXED>>3)))
#define PAQ_DIETIME					(ONE_FIXED<<4)

/* Patrick 18/2/97 ------------------------------------------------
  Some prototypes
-----------------------------------------------------------------*/
void InitPredAlBehaviour(void* bhdata, STRATEGYBLOCK *sbPtr);
// Defined in bh_queen.cpp: sets up the queen's data (the same job InitPredAlBehaviour does for a predator-alien).
void InitQueenBehaviour(void* bhdata, STRATEGYBLOCK *sbPtr);
// Runs a predator-alien or queen each frame: with no module it destroys itself; its velocity is set to 0, then, according to its near state if it is drawn and its far state if it is not, it runs the function for that state; a predator-alien in a proximity door opens it; and a dead one (near state dying, timer run out) is destroyed.
void PAQBehaviour(STRATEGYBLOCK *sbPtr);
// Makes the creature drawn: a display block for it, at its place and turn, with a velocity of 0; its state becomes approaching (running) when it should attack the player, else waiting (standing) for a random one to two seconds. If no display block can be made it stays far.
void MakePAQNear(STRATEGYBLOCK *sbPtr);
// Makes the creature not drawn: takes its display block away, with a velocity of 0; one that was dying is destroyed; otherwise its far state is hunting if it should attack the player, else wandering.
void MakePAQFar(STRATEGYBLOCK *sbPtr);
// Deals with a hit on a creature: one that is dying, or not drawn, is not affected (a creature not drawn is destroyed); a random sound of pain is played (the queen's are lower, and a predator-alien's mix a predator's with an alien's); and when its health is gone it starts dying (both states dying, PAQ_DIETIME on the timer, the dying animation), stops moving and stops colliding.
void PAQIsDamaged(STRATEGYBLOCK *sbPtr, DAMAGE_PROFILE *damage, int multiple);

#endif
