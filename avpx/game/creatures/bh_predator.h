/*--------------Patrick 21/1/97-----------------------
  Header file for predator AI & NPC support functions
  ---------------------------------------------------*/
// AvP port by Barry Duncan.
// Modified 2026-11-04 for the AvP port:
//   a dormant predator keeps its own copy of its level data, not a pointer to it

#ifndef _bhpred_h_
#define _bhpred_h_ 1

#include "bh_ais.h"
#include "decal.h"

/*-----------------------------
Predator Specific Support
-------------------------------*/
/* predator animation sequences */
typedef enum predatorsequence
{
	PredSQ_Run=0,
	PredSQ_Crawl,
	PredSQ_Stand,
	PredSQ_Crouch,
	PredSQ_StandDie,
	PredSQ_StandDead,
	PredSQ_CrouchDie,
	PredSQ_CrouchDead,
	PredSQ_StandingSwipe,
	PredSQ_CrouchedSwipe,
	PredSQ_RunningSwipe,
	PredSQ_CrawlingSwipe,
	PredSQ_Jump,
	PredSQ_Taunt,
	PredSQ_Run_Backwards,
	PredSQ_Crawl_Backwards,
	PredSQ_RunningSwipe_Backwards,
	PredSQ_CrawlingSwipe_Backwards,
	PredSQ_BaseOfStaffAttacks=20,
	PredSQ_BaseOfWristbladeAttacks=40,
}PREDATOR_SEQUENCE;

// What a computer-played predator is doing: wandering, hunting, avoiding something in its way, withdrawing (to recover), dying, recovering (its health), swapping its weapon, engaging (closing in), attacking, pathfinding (following its path from the level), returning to its route, taunting, or self-destructing.
typedef enum pred_bhstate {
	PBS_Wandering,
	PBS_Hunting,
	PBS_Avoidance,
	PBS_Withdrawing,
	PBS_Dying,
	PBS_Recovering,
	PBS_SwapWeapon,
	PBS_Engaging,
	PBS_Attacking,
	PBS_Pathfinding,
	PBS_Returning,
	PBS_Taunting,
	PBS_SelfDestruct,
} PRED_BHSTATE;

// What a predator's state function asks for when it runs: no change, or to engage, attack, wander, avoid something, hunt, withdraw, recover, swap weapons, return to its route, pathfind, taunt, or self-destruct. Predator_SwitchState does what was asked.
typedef enum pred_return_condition {
	PRC_No_Change,
	PRC_Request_Engage,
	PRC_Request_Attack,
	PRC_Request_Wander,
	PRC_Request_Avoidance,
	PRC_Request_Hunt,
	PRC_Request_Withdraw,
	PRC_Request_Recover,
	PRC_Request_Swap,
	PRC_Request_Return,
	PRC_Request_Pathfind,
	PRC_Request_Taunt,
	PRC_Request_SelfDestruct,
} PRED_RETURN_CONDITION;

/* cloaking states */
typedef enum pred_cloakstate
{
	PCLOAK_Off,
	PCLOAK_Activating,
	PCLOAK_On,
	PCLOAK_Deactivating,
}PRED_CLOAKSTATE;

// What differs from one predator to another (kept in the table predatorCV): its starting health, running speed, the health below which it defends, whether it shoots with the shoulder cannon or the disc, the time between ranged attacks and between shots, the most shots in a ranged attack, its close attack damage, the health it recovers when it is made visible, and its chance of cloaking (from 0 to 8, out of 8).
typedef struct predatorPersonalParameters
{
	int startingHealth;				/* initial health */
	int speed;						/* running speed */
	int defenceHealth;			 	/* health level below which defensive behaviour is used */
	int useShoulderCannon;		 	/* 1 = shouldercannon, 0 = disc */
	int timeBetweenRangedAttacks;
	int maxShotsPerRangedAttack;
	int timeBetweenShots;
	int closeAttackDamage;
	int regenerationUnit;			/* health recovered when made visible */
	int chanceOfCloaking;			/* 0-8, chance in 8 */
} PREDATOR_PERSONALPARAMETERS;

// The weapons a computer-played predator can hold: pistol, wristblade, plasma caster, staff, medicomp, speargun and the strong plasma caster. PNPCW_End ends a list of them.
typedef enum predator_npc_weapons {

	PNPCW_Pistol,
	PNPCW_Wristblade,
	PNPCW_PlasmaCaster,
	PNPCW_Staff,
	PNPCW_Medicomp,
	PNPCW_Speargun,
	PNPCW_SeriousPlasmaCaster,
	PNPCW_End,

} PREDATOR_NPC_WEAPONS;

// One weapon of a computer-played predator: its id, the function that fires it and the one that engages with it, its model (the file and the hierarchy), the gun and elevation parts of the model, the table of the body parts that can be hit, its ranges (the nearest it fires at, the range inside which it fires at once, the furthest), its firing rate, volley size and swapping time, and whether it elevates.
typedef struct predator_weapon_data {

	PREDATOR_NPC_WEAPONS id;
	// The function that fires the weapon: it runs while the predator attacks and says what the predator should do next.
	PRED_RETURN_CONDITION (*WeaponFireFunction)(STRATEGYBLOCK *);
	// The function that closes in with the weapon: it runs while the predator engages and says what the predator should do next.
	PRED_RETURN_CONDITION (*WeaponEngageFunction)(STRATEGYBLOCK *);
	char *Riffname;
	char *HierarchyName;
	char *GunName;
	char *ElevationName;
	char *HitLocationTableName;
	int MinRange;
	int ForceFireRange;
	int MaxRange;
	int FiringRate;
	int VolleySize;
	int SwappingTime;
	int UseElevation	:1;

}PREDATOR_WEAPON_DATA;

// The data of a computer-played predator: its health, state and the state before it, timers, internal state, patience, the switches for swapping weapons and taunting, where its weapon aims, the volley, what blocked it, its movement, wander, avoidance and waypoint data, whether it is crouched, which predator it is (its personal number), speed and gibbing, the incident flag and timer, its weapons (the one it holds, its primary, its secondary and the one it changes to), its current attack, its target (the block and its name), its sound and model, the parts of the model that carry the gun and the elevation, its cloak (state, effectiveness and timer), its laser sight, whether it explodes, its path and step and the modules of its mission and fear, and its death target.
typedef struct predatorStatusBlock
{
	signed int health;
	PRED_BHSTATE behaviourState;
	PRED_BHSTATE lastState;

	int stateTimer;
	int internalState;
	int patience;
	int enableSwap;
	int enableTaunt;
	VECTORCH weaponTarget;			/* target position for firing weapon at */
	int volleySize;					/* used for weapon control */
	NPC_OBSTRUCTIONREPORT obstruction;
	NPC_MOVEMENTDATA moveData;
	NPC_WANDERDATA wanderData;

	NPC_AVOIDANCEMANAGER avoidanceManager;
	WAYPOINT_MANAGER waypointManager;

	int IAmCrouched;
	int personalNumber;				/* for predator personalisation */
	int nearSpeed;
	int GibbFactor;

	int incidentFlag;
	int incidentTimer;

	PREDATOR_WEAPON_DATA *Selected_Weapon;
	PREDATOR_NPC_WEAPONS PrimaryWeapon;
	PREDATOR_NPC_WEAPONS SecondaryWeapon;
	PREDATOR_NPC_WEAPONS ChangeToWeapon;
	ATTACK_DATA *current_attack;

	STRATEGYBLOCK *Target;
	char Target_SBname[SB_NAME_LENGTH];
	int soundHandle;

	HMODELCONTROLLER HModelController;
	SECTION_DATA *My_Gun_Section; /* For template computation. */
	SECTION_DATA *My_Elevation_Section; /* For elevation computation. */

	/* these are for cloaking... */
	PRED_CLOAKSTATE CloakStatus;
	int CloakingEffectiveness;
	int CloakTimer;

	/* And these for the laser dots. */
	THREE_LASER_DOT_DESC Pred_Laser_Sight;
	int Pred_Laser_On	:1;
	int Explode			:1;
	/* Pathfinder parameters */
	int path;
	int stepnumber;
	AIMODULE *missionmodule;
	AIMODULE *fearmodule;
	/* Pathfinder parameters */

	char death_target_ID[SB_NAME_LENGTH]; //another strategy can be notified of the marine's death
	STRATEGYBLOCK* death_target_sbptr;
	int death_target_request;

}PREDATOR_STATUS_BLOCK;

/* Tools data template */
typedef struct tools_data_predator
{
	struct vectorch position;
	int shapeIndex;
	int predator_number;
	char nameID[SB_NAME_LENGTH];
	PREDATOR_NPC_WEAPONS primary;
	PREDATOR_NPC_WEAPONS secondary;
	int path;
	int stepnumber;

	char death_target_ID[SB_NAME_LENGTH];
	int death_target_request;

}TOOLS_DATA_PREDATOR;

/* A predator that is waiting to be woken. It keeps its own copy of the level's data for it, for the day it wakes. */
typedef struct dormantPredatorStatusBlock
{
	AVP_BEHAVIOUR_TYPE bhvr_type;
	TOOLS_DATA_PREDATOR toolsData;
}DORMANT_PREDATOR_STATUS_BLOCK;

#define PRED_SELF_DESTRUCT_TIMER			(ONE_FIXED*3)
#define PRED_WALKING_SPEED_MAX				(5000)
#define PRED_WALKING_SPEED_MIN				(3000)
#define PRED_PATIENCE_TIME					(6*ONE_FIXED)
#define PRED_REGEN_TIME						(10*ONE_FIXED)
#define PRED_MAXIDENTITY					(4)
#define NO_OF_FRAGMENTS_FROM_DEAD_PREDATOR 	(10)
#define PRED_CLOSE_ATTACK_RANGE				(1500) 	/* mm */
#define PRED_STAFF_ATTACK_RANGE				(2000) 	/* mm */
#define PRED_NEAR_VIEW_WIDTH				(500)	/* mm */
#define PRED_FPPLASMA_INFRONT				(600) 	/* mm */
#define PRED_FPPLASMA_ACROSS				(-500) 	/* mm */
#define PRED_FPPLASMA_UP					(900) 	/* mm */
#define PRED_FPPLASMA_INFRONTCROUCH			(600) 	/* mm */
#define PRED_FPPLASMA_ACROSSCROUCH			(-500) 	/* mm */
#define PRED_FPPLASMA_UPCROUCH				(400) 	/* mm */
#define PRED_FPDISC_INFRONT					(600) 	/* mm */
#define PRED_FPDISC_ACROSS					(500) 	/* mm */
#define PRED_FPDISC_UP						(500) 	/* mm */
#define PRED_FPDISC_INFRONTCROUCH			(600) 	/* mm */
#define PRED_FPDISC_ACROSSCROUCH			(500) 	/* mm */
#define PRED_FPDISC_UPCROUCH				(200) 	/* mm */
#define PRED_PLASBOLTSPEED 					(22000)	/* mm/s */
#define PRED_PLASBOLTDAMAGE					(50)
/* 1.5-2 seconds in 1/16 second. NB DO NOT INCREASE THIS */
#define PRED_FAR_MOVE_TIME			((24+(FastRandom()&0x07))*(ONE_FIXED>>4))
#define PRED_NEAR_CLOSEATTACK_TIME	ONE_FIXED	   /* 1 second */

// Sets up a predator from the level file's data (bhdata): it takes the name, place, weapons, path and step of the data, gets a dynamics block and the NPC data of a predator, a data block that is hunting or wandering, its personal numbers, its model from the library and its death target; it is removed in a network game unless that plays the same as single player, or if any part cannot be made.
extern void InitPredatorBehaviour(void* bhdata, STRATEGYBLOCK *sbPtr);
// Sets up a predator that sleeps until woken: it keeps its own copy of the level's data for it (see DORMANT_PREDATOR_STATUS_BLOCK).
extern void InitDormantPredatorBehaviour(void* bhdata, STRATEGYBLOCK *sbPtr);
// Runs a predator each frame: it looks after its cloak, its target, and runs the function for its state (near when it is drawn, far when it is not), and does what that asks (Predator_SwitchState).
extern void PredatorBehaviour(STRATEGYBLOCK *sbPtr);
// Makes the predator drawn: a display block for it, at its place and turn, with its model and a velocity of 0. If no display block can be made it stays far.
extern void MakePredatorNear(STRATEGYBLOCK *sbPtr);
// Takes the predator's display block away, with a velocity of 0.
extern void MakePredatorFar(STRATEGYBLOCK *sbPtr);
// Deals with a hit on a predator: it loses health; one with none left dies and turns into a corpse; one that survives plays a hit sound and animation, and may decloak or go to another state.
extern void PredatorIsDamaged(STRATEGYBLOCK *sbPtr, DAMAGE_PROFILE *damage, int multiple,SECTION_DATA *Section, VECTORCH *incoming);
// Wakes a dormant predator: the data it kept is turned into a real predator.
extern void ActivateDormantPredator(STRATEGYBLOCK *sbPtr);
// Whether the predator counts as cloaked: yes when its cloak is on, or activating or deactivating while still mostly there.
extern int NPCPredatorIsCloaked(STRATEGYBLOCK *sbPtr);
// Makes the self-destruct explosion: it plays the explosion sound and makes a huge explosion at the place of the player on this machine (not at the predator's), sets that player on fire, and kills with certain-death damage every alien, queen, facehugger, predator, xenoborg, marine, seal, predator-alien and player in the level, and the ghost of every player on another machine.
extern void StartPredatorSelfDestructExplosion(STRATEGYBLOCK *sbPtr);

#endif
