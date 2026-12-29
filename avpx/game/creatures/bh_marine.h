// Modified 2026-11-05 for the AvP port:
//   CreateMarineBot, Marine_GuardAndFace and Marine_GuardThisSpot can be called from other files
//   so can Marine_TakesNoNoticeOfTheSquad and Marine_WhatHeAndHisSquadSuspect, for a test
/*--------------Patrick 14/2/97----------------
  Header file for marine support functions
  ---------------------------------------------*/

#ifndef _bhmarin_h_
	#define _bhmarin_h_ 1

	#include "bh_predator.h"
	#include "psndproj.h"
	#include "sfx.h"
	/*--------------------------------------------
   	enums of marine far and near behaviour states
   	--------------------------------------------*/
	typedef enum marine_bhstate
	{
		MBS_Waiting,
		/* Waiting - stand and do nothing,
		 until you get a call, see an enemy,
		 or begin to fidget. */
		MBS_Wandering,
		/* Go from module to module around the environment. */
		MBS_Retreating,
		MBS_Sentry,
		MBS_Approaching,
		MBS_Firing,
		MBS_Avoidance,
		MBS_Dying,
		MBS_Responding,
		MBS_Returning,
		MBS_Pathfinding,
		MBS_Taunting,
		MBS_PanicFire,
		MBS_Reloading,
		MBS_PumpAction,
		MBS_GetWeapon,
		MBS_PanicReloading,
		MBS_AcidAvoidance,
	} MARINE_BHSTATE;

	// How a marine moves while he is moving: standing still, bored (slow), alert, in combat, or sprinting. HandleMovingAnimations picks one, and it picks the animation and the speed.
	typedef enum marine_movement_style {
		MMS_Stationary=0,
		MMS_Bored,
		MMS_Alert,
		MMS_Combat,
		MMS_Sprint,
	} MARINE_MOVEMENT_STYLE;

	// What the function that runs a marine's state asks for when it is done: no change, or to go into another state (approach, fire, wander, avoidance, wait, retreat, respond, return, taunt, panic fire, reload, pump the gun, pull the pistol, reload in a panic). The function for his mission acts on it (the mission's SwitchState function).
	typedef enum state_return_condition {
		SRC_No_Change,
		SRC_Request_Approach,
		SRC_Request_Fire,
		SRC_Request_Wander,
		SRC_Request_Avoidance,
		SRC_Request_Wait,
		SRC_Request_Retreat,
		SRC_Request_Respond,
		SRC_Request_Return,
		SRC_Request_Taunt,
		SRC_Request_PanicFire,
		SRC_Request_Reload,
		SRC_Request_PumpAction,
		SRC_Request_PullPistol,
		SRC_Request_PanicReload,
	} STATE_RETURN_CONDITION;

	/*--------------------------------------------
	 Enum of marine animation sequences
	 --------------------------------------------*/

	// The animations of a marine that the code asks for by name (the numbers of the sequences of his model): walking, dying (standing or crouched, front or back), firing (standing, running, with the second weapon), crouching, crawling, standing, jumping, taunting and walking backwards. MSQ_BaseOfCudgelAttacks starts the numbers of the melee attacks.
	typedef enum MarineSequence
	{
		MSQ_Walk,
		MSQ_StandDieFront,
		MSQ_StandDieBack,
		MSQ_StartStandingFire,
		MSQ_StandingFire,
		MSQ_StandDeadFront,
		MSQ_StandDeadBack,
		MSQ_Crawl,
		MSQ_CrouchDie,
		MSQ_CrouchDead,
		MSQ_RunningFire,
		MSQ_Crouch,
		MSQ_Stand,
		MSQ_Jump,
		MSQ_Taunt,
		MSQ_Walk_Backwards,
		MSQ_Crawl_Backwards,
		MSQ_RunningFire_Backwards,

		MSQ_StandingFireSecondary,
		MSQ_RunningFireSecondary,
		MSQ_RunningFireSecondary_Backwards,

		MSQ_BaseOfCudgelAttacks=40,
	}MARINE_SEQUENCE;

	// What a marine is doing with his life, which chooses how he behaves in each state: wait until seen and then wander, wander, guard a post, guard his own module, do nothing (civilians, scientists, unarmed marines), follow a path, and run about on fire.
	typedef enum MarineMissions {
		MM_Wait_Then_Wander, // Should do nothing until visible.
		MM_Wander,
		MM_Guard,
		MM_LocalGuard,
		MM_NonCom,
		MM_Pathfinder,
		MM_RunAroundOnFire,
	}MARINE_MISSION;

	/***** Marine squad command state *****/

	// What the marines share: how alarmed they are and where (alertStatus, responseLevel, the zone and its priority), what the squad suspects and for how long, and counts of marines answering, calm, panicked and burning, each kept twice, for this frame and the next one being counted (the Alt_ ones), with the morale to add or take that follows.
	typedef struct squadcommand {
		int alertStatus;
		int responseLevel;
		AIMODULE *alertZone;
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

	} SQUAD_COMMAND_STATE;

	/*--------------------------------------------
  	Data for civilian accoutement stuff
  	--------------------------------------------*/

	struct hierarchy_shape_replacement;
	// One look for a marine or civilian from the model's file: the shapes that replace the ones of the basic model, the number of his voice, and whether the look is female.
	typedef struct hierarchy_variant_data
	{
		struct hierarchy_shape_replacement * replacements;
		int voice;
		unsigned int female :1;
	} HIERARCHY_VARIANT_DATA;

	/*--------------------------------------------
  	Marine behaviour data block
  	--------------------------------------------*/
 	typedef struct marineStatusBlock
 	{
		signed int health;
		signed int volleySize;
		signed int primaryWeaponDamage;

		MARINE_BHSTATE behaviourState;
		MARINE_BHSTATE lastState;

		STRATEGYBLOCK *Target;
		MARINE_MISSION Mission;
		char Target_SBname[SB_NAME_LENGTH];

		char death_target_ID[SB_NAME_LENGTH]; //another strategy can be notified of the marine's death
		STRATEGYBLOCK* death_target_sbptr;
		int death_target_request;

		STRATEGYBLOCK* generator_sbptr;//0 unless created by a generator

		AIMODULE *lastmodule;
		AIMODULE *destinationmodule;
		AIMODULE *missionmodule;
		AIMODULE *fearmodule;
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
		HMODELCONTROLLER HModelController;
		VECTORCH weaponTarget;		/* position for firing weapon at */
		DISPLAYBLOCK *myGunFlash;
		int soundHandle;
		int soundHandle2;
		NPC_OBSTRUCTIONREPORT obstruction;
		NPC_MOVEMENTDATA moveData;
		NPC_WANDERDATA wanderData;
		int IAmCrouched;
		/* CDF 15/12/97 */
		struct marine_weapon_data *My_Weapon;
		SECTION_DATA *My_Gunflash_Section;
		SECTION_DATA *My_Elevation_Section; /* For elevation computation. */
		int lastroundhit;
		SECTION_DATA *lasthitsection;

		int GibbFactor;
		int Wounds;

		int incidentFlag;
		int incidentTimer;

		int weapon_variable;
		int weapon_variable2;
		int clipammo;
		int roundsForThisTarget;

		int Female;
		int ClothesSet;		/* which of his model's sets of clothes and faces he has, to tell other machines */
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

		NPC_AVOIDANCEMANAGER avoidanceManager;
		WAYPOINT_MANAGER waypointManager;

		// Whether his shoulder lamp is on. It isn't saved, so a loaded game starts with it off. It isn't sent either: every machine decides it
		// for the marines it shows, from the light where it shows them (LampPick_MarineWantsItOn in lamp_pick.h).
		int lampOn;
		int lampDecideIn;   // how long until he next decides whether it's dark enough for his lamp, with 65536 for a second
		int lampLightTimes; // how many times in a row he's found it clearly light: see LampPick_MarineWantsItOn

 	}MARINE_STATUS_BLOCK;

	// The kinds of marine and civilian the game can make, each named for what he carries: the pulse rifle, flamethrower, smartgun, SADAR, grenade launcher, minigun, shotgun, pistol, civilians with a flamer, unarmed or with a molotov, the marine with a pistol that others change to, androids, scientists, two pistols and the skeeter. MNPCW_End ends the list.
	typedef enum marine_npc_weapons 
	{
		MNPCW_PulseRifle,
		MNPCW_Flamethrower,
		MNPCW_Smartgun,
		MNPCW_SADAR,
		MNPCW_GrenadeLauncher,
		MNPCW_Minigun,
		MNPCW_MShotgun,
		MNPCW_MPistol,
		MNPCW_MFlamer,
		MNPCW_MUnarmed,
		MNPCW_MMolotov,
		MNPCW_PistolMarine,
		MNPCW_Android,
		MNPCW_AndroidSpecial,
		MNPCW_Android_Pistol_Special,
		MNPCW_Scientist_A,
		MNPCW_Scientist_B,
		MNPCW_TwoPistols,
		MNPCW_Skeeter,
		MNPCW_End,

	} MARINE_NPC_WEAPONS;

 	/*--------------------------------------------
  	Tools data template
 	--------------------------------------------*/
 	typedef struct tools_data_marine
 	{
		struct vectorch position;
		struct vectorch facing_point;
		int shapeIndex;
		char nameID[SB_NAME_LENGTH];
		MARINE_MISSION Mission;
		char death_target_ID[SB_NAME_LENGTH];
		int death_target_request;

		enum marine_npc_weapons marine_type;

		int path;
		int stepnumber;

		int textureID;

 	}TOOLS_DATA_MARINE;

	/*--------------------------------------------
	Weapon Behaviour Type.
   	--------------------------------------------*/


	// What a kind of marine or civilian carries and does, one row of NPC_Marine_Weapons: its id and flash effect, the functions that run its firing, misfiring and panic firing, the names of the file, model, gun flash, aiming section, hit table, template and clip it uses, its ranges, accuracy and firing rate and time, the smallest burst, the ammunition, clip size, reload animation, calibration shift and sounds, and whether it throws grenades, aims up and down, has a motion tracker, is a real marine, or is an android.
	typedef struct marine_weapon_data {

		MARINE_NPC_WEAPONS id;
		enum SFX_ID SfxID;
		// The function that runs a marine drawn and firing this weapon, which gives what the state asks for next. Nothing (0) for those who never fire.
		STATE_RETURN_CONDITION (*WeaponFireFunction)(STRATEGYBLOCK *);
		// The function that a dying marine or a corpse calls to keep the weapon going with the trigger held (the flame thrower's); 0 for the others.
		void (*WeaponMisfireFunction)(SECTION_DATA *, int *);
		// The function that runs a marine drawn and firing this weapon in a panic, which gives what the state asks for next.
		STATE_RETURN_CONDITION (*WeaponPanicFireFunction)(STRATEGYBLOCK *);
		char *Riffname;
		char *HierarchyName;
		char *GunflashName;
		char *ElevationSection;
		char *HitLocationTableName;
		char *TemplateName;
		char *ClipName;
		int MinRange;
		int ForceFireRange;
		int MaxRange;
		int Accuracy;
		int FiringRate;
		int FiringTime;
		int MinimumBurstSize;
		enum AMMO_ID Ammo_Type;
		int clip_size;
		int Reload_Sequence;
		int TargetCallibrationShift;
		SOUNDINDEX StartSound;
		SOUNDINDEX LoopSound;
		SOUNDINDEX EndSound;
		unsigned int EnableGrenades	:1;
		unsigned int UseElevation	:1;
		unsigned int EnableTracker	:1;
		unsigned int ARealMarine 	:1;
		unsigned int Android		:1;

	}MARINE_WEAPON_DATA;

	/*--------------------------------------------
   	Some defines....
   	--------------------------------------------*/
	#define MARINE_STATE_PRINT					0
	#define MARINE_STARTING_HEALTH				30
  	#define NO_OF_FRAGMENTS_FROM_DEAD_MARINE	10
//	#define MARINE_NEAR_SPEED					6000 	/* mm/s */
	/* Experiment.  Can they take the ramps? */
	#define MARINE_NEAR_SPEED					6000 	/* mm/s */
	#define MARINE_NEAR_VIEW_WIDTH				500		/* mm */
	#define MARINE_WEAPON_DAMAGE				5
	#define MARINE_CLOSE_APPROACH_DISTANCE		3000	/* mm */
	#define MARINE_FIRINGPOINT_INFRONT			3000		/* 900 mm */
	#define MARINE_FIRINGPOINT_ACROSS			300 	/* 300 mm */
	#define MARINE_FIRINGPOINT_UP				200 	/* 200 mm */
	#define MARINE_FIRINGPOINT_INFRONT_CROUCHED	900		/* mm */
	#define MARINE_FIRINGPOINT_ACROSS_CROUCHED	200 	/* mm */
	#define MARINE_FIRINGPOINT_UP_CROUCHED		100 	/* mm */
	#define MARINE_WEAPON_VOLLEYSIZE			(1+(FastRandom()&0x02))	/* 1,2 or 3 1/4 second bursts */
	#define MARINE_CHANCEOFGRENADE				(3)
	#define MARINE_TOO_CLOSE_TO_GRENADE_FOOL	3000
	#define MARINE_PARANOIA_TIME				(ONE_FIXED*10)
	#define MARINE_PANIC_TIME					(ONE_FIXED*120)
	#define SQUAD_PARANOIA_TIME					(ONE_FIXED)

	/* 1.5-2 seconds in 1/16 second. NB DO NOT INCREASE THIS */
	#define MARINE_FAR_MOVE_TIME ((24+(FastRandom()&0x07))*(ONE_FIXED>>4))
	/* 1-2 seconds in 1/8ths of a second */
	#define MARINE_NEAR_TIMEBETWEENFIRING	((8+(FastRandom()&0x07))*(ONE_FIXED>>3))
//	#define MARINE_NEAR_FIRE_TIME			(ONE_FIXED>>2) 	/* 1/4 second */
	#define MARINE_NEAR_FIRE_TIME			(ONE_FIXED) 	/* 1 second */
	/* random time between 1 and 2 seconds,in fixed point,with granularity 1/8th second */
	#define MARINE_NEARWAITTIME					(ONE_FIXED+((FastRandom()&0x7)*(ONE_FIXED>>3)))

	#define SEAL_NEAR_SPEED						7000
	#define SEAL_WEAPON_DAMAGE					15
	#define SEAL_STARTING_HEALTH				150

	//#define MINIGUN_IDLE_SPEED (ONE_FIXED>>2)
	#define MINIGUN_IDLE_SPEED (0)
	#define MINIGUN_MAX_SPEED (ONE_FIXED*20)
	#define MINIGUN_MINIMUM_BURST	(25)

	/*--------------------------------------------
   	Some prototypes...
   	--------------------------------------------*/
	void InitMarineBehaviour(void* bhdata, STRATEGYBLOCK *sbPtr);
	// Makes a marine the same way as InitMarineBehaviour; it only calls it.
	void InitSealBehaviour(void* bhdata, STRATEGYBLOCK *sbPtr);
	// Acts on a request from the level to a marine. When bit 0 of extended_data is set and state is true, it gives him a new mission: wait then wander, wander, guard (at his own place, and in the module he is in), local guard, or pathfinder (on the path the request gives, if it can be followed, starting at the step nearest him); the mission number is in bits 7 to 14 and the path in bits 15 to 22. A marine with nothing to do, or one running about on fire, is left alone.
	void SendRequestToMarine(STRATEGYBLOCK* sbPtr,BOOL state,int extended_data);
	// Runs a marine for one frame, drawn or not. One with no module is destroyed. Otherwise: a real marine that is drawn decides every couple of seconds whether his lamp is on; he forgets a target that is gone and takes a new one when he has none (and the squad is alerted to where it is); his suspicion counts down, and the squad's suspicion can become his; a creature that brushes against him is something to suspect; his motion tracker clicks and wheeps; he blinks and hears (DoMarineHearing); his courage rises when he is left alone and changes with the squad's morale; a gibbed marine is dead and a burning one is hurt and starts running about on fire. Then the function for his mission is run (MM_Wander and MM_Wait_Then_Wander, MM_Guard, MM_LocalGuard, MM_NonCom, MM_Pathfinder, MM_RunAroundOnFire); in terror mode he retreats; a dead one whose time has run out is destroyed; the squad's counts are added to; he heals a little; and his face and fall are looked after.
	void MarineBehaviour(STRATEGYBLOCK *sbPtr);
	// Makes a marine with the weapon at Position, as the game's command does: a strategy block with a dynamics block and the marine's data block (health, skill, courage and so on), his weapon, his model from the library, his expression, a mission (wander, or none if the weapon cannot fire), and makes him drawn. If anything fails, the strategy block is removed again, a message on the screen says which, and the answer is 0.
	STRATEGYBLOCK *CreateMarineBot(VECTORCH *Position, int weapon);
	// Sets a marine to guard the place where he stands, facing point: if he was not on guard it becomes his mission, and either way his post is where he is now and his module is the one he is in.
	void Marine_GuardAndFace(STRATEGYBLOCK *sbPtr, const VECTORCH *point);
	// Gives a marine on guard a new post: spot, in the module module. He walks there by himself from wherever he is.
	void Marine_GuardThisSpot(STRATEGYBLOCK *sbPtr, const VECTORCH *spot, AIMODULE *module);
	// Makes the marine sbPtr the one who always moves at his combat speed. Only one marine can have it; another call takes it from the first.
	void Marine_Hurry(STRATEGYBLOCK *sbPtr);
	// Makes the marine sbPtr the one who takes no notice of what his squad suspects, and clears his own suspicion. Only one marine can have it.
	void Marine_TakesNoNoticeOfTheSquad(STRATEGYBLOCK *sbPtr);
	// Writes into the places given what the marine suspects and for how long still, and what the squad suspects and for how long still. A time of 0 means nothing.
	void Marine_WhatHeAndHisSquadSuspect(const STRATEGYBLOCK *sbPtr, int *hisTime, VECTORCH *hisPoint, int *squadTime, VECTORCH *squadPoint);
	// Makes the marine drawn: when too many generated marines are already drawn he is destroyed and a generator is asked for another one in his place; otherwise a display block is made for him at his place and turn, with his model, sized as a marine (CollisionExtents), and he starts with no speed. His elevation is centred and his waypoints cleared; he crouches if he should crawl; one that was firing begins firing again if the target is still there, and waits if not; a marine waiting to wander becomes a wanderer; a pathfinder gets a new module to head for. If no display block can be made he stays far.
	void MakeMarineNear(STRATEGYBLOCK *sbPtr);
	// Takes the marine's display block away, with a velocity of 0 and a new move time; his gun flash and sounds are stopped. A dying marine is removed here. For the others the state is chosen for being out of sight (what he was doing is kept where a far state can do it).
	void MakeMarineFar(STRATEGYBLOCK *sbPtr);
	// Deals with a hit on a marine. A marine that is dying, or that is not drawn when it is not a network game, is not hurt further (the one that is not drawn is destroyed). Wounds are added up; if he is still alive he screams (burning, acid or wounded; acid makes him step away from it), looks panicked, and forgets his target; an android loses its health if both hands are gone. When his health has run out his face changes, the kill is counted for the game's statistics unless the player is a marine, and KillMarine is called. Otherwise the part of his body that was hit chooses a hit animation (for the side of the hit), the alarm is raised in his module, and he suspects the place the hit came from; an android with a hand shot off takes his one-handed weapon.
	void MarineIsDamaged(STRATEGYBLOCK *sbPtr, DAMAGE_PROFILE *damage, int multiple, int wounds,SECTION_DATA *Section, VECTORCH *incoming);
	// Tells the marine that attacker is attacking: if he can see it, it becomes his target, what he suspected before is kept, he is suspicious and the squad is alerted (level 2) of where it is. A marine in a watched Hudson fight who holds fire is not told.
	void WarnMarineOfAttack(STRATEGYBLOCK *marine,STRATEGYBLOCK *attacker);

	// Makes a gun flash effect of the kind sfxID at position, facing orientation, with a muzzle flash light on it, and gives the display block (0 if none could be made).
	DISPLAYBLOCK* AddNPCGunFlashEffect(VECTORCH *position, MATRIXCH* orientation, enum SFX_ID sfxID);
	// Destroys a gun flash effect.
	void RemoveNPCGunFlashEffect(DISPLAYBLOCK* dPtr);
	// Moves a gun flash effect to position and orientation, and keeps its muzzle flash light on it, each frame it lasts.
	void MaintainNPCGunFlashEffect(DISPLAYBLOCK* dPtr, VECTORCH *position, MATRIXCH* orientation);

	// Says whether target (a strategy block that was kept, with its name in SBname) can still be a marine's target (1) or not (0): it must still be there with that name (it may have been removed and the block used for another), it must not be the player while the player is only observing, and it must not be dead.
	int Validate_Target(STRATEGYBLOCK *target,char *SBname);
	// Says whether target (a strategy block that was kept, with its name in SBname) is still the same one (1) or not (0): it must still be there with that name, and it must not be the player while the player is only observing. A dead one still counts.
	int Validate_Strategy(STRATEGYBLOCK *target,char *SBname);
	// Picks the module a creature near the player retreats to: of the modules next to its own that it has an entry point into, the one with the weakest smell of the player; between equal smells, the one most in the direction it was already going. Gives 0 if it is in no module or has nowhere to go.
	AIMODULE *NearNPC_GetTargetAIModuleForRetreat(STRATEGYBLOCK *sbPtr, NPC_MOVEMENTDATA *moveData);
	// Puts the marines' shared state (NpcSquad) back to calm: no alert, no suspicion, no one answering, no morale to add or take.
	extern void InitSquad(void);
	// Keeps the marines' shared state up for one frame: keeps the alert zone in view (MaintainMarineTargetZone), counts the squad's suspicion down, makes the counts that were gathered during the last frame the current ones, and works out the morale to add or take next frame (marines who are calm give it, panicked and burning ones take it, and in terror mode everyone loses it). It prints the state when ShowSquadState is on.
	extern void DoSquad(void);
	// Raises the alarm in the zone targetModule. An alarm of a lower level than the one that is already set is ignored. Otherwise the zone and level are kept, and the number of marines that should answer is worked out from the alert (1, 3 or 5 for status 1, 2 or 3); if fewer than that are answering, the difference is put in NpcSquad.responseLevel.
	extern void ZoneAlert(int level,AIMODULE *targetModule);
	// Called for a corpse: each marine who has no target, who is not suspicious (or whose suspicion is the squad's), and who is at an incident of his own, becomes suspicious of the corpse's place if he can see it.
	extern void Marine_CorpseSightingTest(STRATEGYBLOCK *corpse);
	// Says whether a target is inside a marine's cone of view (1) or not (0), given localOffset, the offset between the marine's head and the target in the marine's own directions (a target in front of him has a negative z). With no target of his own, the half in front of him, less the 45 degrees cut off at the top; for anything that is not his own target, the half in front of him; for his own target, all round him except a 90 degree cone straight behind him.
	int MarineSight_FrustumReject(STRATEGYBLOCK *sbPtr,VECTORCH *localOffset,STRATEGYBLOCK *target);

#endif
