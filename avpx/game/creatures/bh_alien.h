/*--------------Patrick 7/11/96----------------
  Header file for Alien AI support functions
  ---------------------------------------------*/

#ifndef _bhalien_h_
	#define _bhalien_h_ 1

#include "bh_predator.h"

 /*--------------------------------------------
   Enum of alien behaviour states
   --------------------------------------------*/

 // What an alien is doing: waiting, approaching its target, hunting (moving from room to room, out of sight), wandering, retreating, attacking, avoiding something in its way, dying, pouncing, jumping, dormant (asleep until woken), awakening or taunting. Some are only for when it is near the player, some only for when it is far.
 typedef enum AlienBhState
 {
   ABS_Wait,
   ABS_Approach,
   ABS_Hunt,
   ABS_Wander,
   ABS_Retreat,
   ABS_Attack,
   ABS_Avoidance,
   ABS_Dying,
   ABS_Pounce,
   ABS_Jump,
   ABS_Dormant,
   ABS_Awakening,
   ABS_Taunting,
 }ALIEN_BHSTATE;

 /*--------------------------------------------
  Enum of alien animation sequences
  --------------------------------------------*/

 // The animations of the alien's old shape-animation system, numbered from 0: run, claws and tail attacks standing, crouched, running, crawling and jumping, crawling, standing, crouching, pain, jump, eating, pounce, taunt, scamper, and the same run, crawl, attack and scamper animations backwards.
 typedef enum AlienSequence
 {
	ASQ_Run,
 	ASQ_StandingAttack_Claw,
 	ASQ_Crawl,
	ASQ_Stand,
	ASQ_Crouch,
	ASQ_CrouchedAttack_Claw,
	ASQ_CrawlingAttack_Claw,
	ASQ_RunningAttack_Claw,
	ASQ_Pain,
	ASQ_Jump,
	/* Additions by ChrisF, 20/4/98 */
	ASQ_StandingTailPoise,
	ASQ_StandingTailStrike,
	ASQ_CrouchedTailPoise,
	ASQ_CrouchedTailStrike,
	ASQ_RunningTailPoise,
	ASQ_RunningTailStrike,
	ASQ_CrawlingTailPoise,
	ASQ_CrawlingTailStrike,
	ASQ_Eat,
	ASQ_Pounce,
	ASQ_JumpingTailPoise,
	ASQ_JumpingTailStrike,
	ASQ_Taunt,
	ASQ_CrouchEat,
	ASQ_Scamper,
	/* More additions for reversing, 8/5/98 */
	ASQ_Run_Backwards,
 	ASQ_Crawl_Backwards,
	ASQ_RunningAttack_Claw_Backwards,
	ASQ_RunningTailPoise_Backwards,
	ASQ_RunningTailStrike_Backwards,
	ASQ_CrawlingTailPoise_Backwards,
	ASQ_CrawlingTailStrike_Backwards,
	ASQ_CrawlingAttack_Claw_Backwards,
	ASQ_Scamper_Backwards,
 }ALIEN_SEQUENCE;

 #include "sequences.h"

 // What an alien is after: nothing (it does nothing), to hunt (towards the player's smell) or to hunt by the smell every alien leaves (a global hunt).
 typedef enum AlienMissions {
 	AM_UndefinedBehaviour, // Should do nothing.
 	AM_Hunt,
 	AM_GlobalHunt,
 } ALIEN_MISSION;

 // The kinds of alien: standard, predalien and praetorian.
 typedef enum AlienType {
 	AT_Standard=0,
	AT_Predalien,
	AT_Praetorian,
 } ALIEN_TYPE;

 /*--------------------------------------------
  Alien behaviour data block
  --------------------------------------------*/
 typedef struct alienStatusBlock
 {
	ALIEN_TYPE Type;
	signed char Health;
	int GibbFactor;
	int MaxSpeed;
	int Wounds;
	int last_anim_length;
	ALIEN_BHSTATE BehaviourState;
	ATTACK_DATA *current_attack;
	int PounceDetected;
	int JumpDetected;
	int EnablePounce;
	int EnableWaypoints;
	int PreferToCrouch;

	MODULE *my_containing_module;
	AIMODULE *huntingModule;

	int incidentFlag;
	int incidentTimer;

	STRATEGYBLOCK *Target;
	char Target_SBname[SB_NAME_LENGTH];
	ALIEN_MISSION Mission;

	int CurveRadius;
	int CurveLength;
	int CurveTimeOut;
	int FarStateTimer;
	int NearStateTimer;
	int IAmCrouched;
	NPC_MOVEMENTDATA moveData;
	NPC_WANDERDATA wanderData;

	NPC_AVOIDANCEMANAGER avoidanceManager;
	WAYPOINT_MANAGER waypointManager;

	HMODELCONTROLLER HModelController;

	char death_target_ID[SB_NAME_LENGTH]; //another strategy can be notified of the alien's death
	STRATEGYBLOCK* death_target_sbptr;

	STRATEGYBLOCK* generator_sbptr;//0 unless created by a generator

	NetID aliensIgniterId;//Which player in a multiplayer game toasted this poor beast?

	int soundHandle;
	int soundHandle2;

	/*The following three values are used by the extrapolation code for network games.
	It doesn't particularly matter if they aren't initialised*/
	int timeOfLastSend;
	VECTORCH lastFacingSent;
	VECTORCH lastVelocitySent;

 }ALIEN_STATUS_BLOCK;


 /*--------------------------------------------
  Tools data template
  --------------------------------------------*/
 typedef struct tools_data_alien
 {
	struct vectorch position;
	int shapeIndex;
	char nameID[SB_NAME_LENGTH];
	char death_target_ID[SB_NAME_LENGTH];
	ALIEN_TYPE type;
	int start_inactive;
	struct euler starteuler;
 }TOOLS_DATA_ALIEN;



/*--------------------------------------------
  Defines
  --------------------------------------------*/

	#define ULTRAVIOLENCE						0
	#define ALIEN_STATE_PRINT					0
	#define WOUNDING_SPEED_EFFECTS				1

  	#define ALIEN_STARTING_HEALTH				(30)
  	#define NO_OF_FRAGMENTS_FROM_DEAD_ALIEN (10)
  	/* random time between 1.5 and 2 seconds,in fixed point, with granularity 1/32th second */
	#if ULTRAVIOLENCE
  	#define ALIEN_FAR_MOVE_TIME					((48+(FastRandom()&0xF))*(ONE_FIXED>>7))
	#else
  	#define ALIEN_FAR_MOVE_TIME					((48+(FastRandom()&0xF))*(ONE_FIXED>>5))
	#endif
	/* random time between 1.5 and 2 seconds,in fixed point, with granularity 1/32th second */
  	#define ALIEN_FAR_RETREAT_TIME				((48+(FastRandom()&0xF))*(ONE_FIXED>>5))
	#define ALIEN_JUMPVELOCITY 					(8000)
	#define ALIEN_FORWARDVELOCITY 				(12000)
	#define ALIEN_CURVEDISTANCE 				(8000)
	#define ALIEN_ATTACKDISTANCE_MIN			(2000)
	/* Above (1500) for Ken: reduced from 2000 */
	/* 1/6/98, changed back to 2000.  It was well bust. */
	#define ALIEN_ATTACKDISTANCE_MAX			(4000)
	#define ALIEN_ATTACKRANGE 					(3000)
	/* Range check for damage validity. */
	#define ALIEN_ATTACKTIME 					(ONE_FIXED>>1)
	/* random time between 1 and 2 seconds,in fixed point,with granularity 1/8th second */
	#define ALIEN_NEARWAITTIME					(ONE_FIXED+((FastRandom()&0x7)*(ONE_FIXED>>3)))

	#define PREDALIEN_SPEED_FACTOR				((ONE_FIXED*8)/10)
	#define PRAETORIAN_SPEED_FACTOR				((ONE_FIXED*8)/10)
	#define PRAETORIAN_WALKSPEED_FACTOR			((ONE_FIXED*6)/5)
	#define PRAETORIAN_CRAWLSPEED_FACTOR		(ONE_FIXED*2)

	#define ALIEN_POUNCE_MAXRANGE 				(12000)
	#define ALIEN_POUNCE_STARTMAXRANGE 			(8000)
	#define ALIEN_POUNCE_MINRANGE 				(3000)
	#define ALIEN_JUMP_SPEED					(25000)
	#define PREDALIEN_JUMP_SPEED				(25000)
	#define PRAETORIAN_JUMP_SPEED				(25000)

	#define ALIEN_JUMPINESS						(13106)
	#define PREDALIEN_JUMPINESS					(13106)
	#define PRAETORIAN_JUMPINESS				(13106)

	#define ALIEN_MASS							(160)
	#define PREDALIEN_MASS						(200)
	#define PRAETORIAN_MASS						(250)

	#define ALL_NEW_AVOIDANCE_ALIEN				0

/*--------------------------------------------
  Prototypes
  --------------------------------------------*/

	// Makes an alien of the given type (0 standard, 1 predalien, 2 praetorian numbering is the enum's) at the place of the generator Generator: a strategy block with a dynamics block of the alien NPC kind, shaped like the generator's, with its data block and model, hunting and out of sight (far). If anything cannot be made, nothing is made.
	void CreateAlienDynamic(STRATEGYBLOCK *Generator , ALIEN_TYPE type_of_alien);
	// Sets up an alien from the level file's data (bhdata): in a network game it is removed unless this machine is the AI server; it takes its shape, name and place and turn from the data, gets a dynamics block of the alien NPC kind, the NPC data of its type, and a data block that starts waiting (or dormant if the level says it starts inactive), its model from the library, and its death target. If any part cannot be made it is removed.
	void InitAlienBehaviour(void* bhdata, STRATEGYBLOCK *sbPtr);
	// Runs an alien each frame: with no module it destroys itself; it keeps its incident flag (set for one frame each time a random timer runs out); an alien on fire is hurt, and one that has been gibbed or has no health left is killed (KillAlien); a living alien with no target looks for one when it is near or on an incident (Alien_GetNewTarget) and changes between hunting and wandering from what the hive and the target's module say; it then runs its near behaviour (NearAlienBehaviour) when it is drawn and its far behaviour (FarAlienBehaviour) when it is not; and a dead alien whose dying time has run out is destroyed.
	void AlienBehaviour(STRATEGYBLOCK *sbPtr);
	// Deals with a hit on an alien: the damage is worked out, the alien loses health (a hit that leaves it none kills it, KillAlien), and one that survives is slowed by its wounds (RecomputeAlienSpeed) and plays a hit animation from the side it was hit on. wounds are the parts of the body that were hit; Section is the part, incoming the direction of the hit, and frag a piece that has flown off.
	void AlienIsDamaged(STRATEGYBLOCK *sbPtr, DAMAGE_PROFILE *damage, int multiple, int wounds,SECTION_DATA *Section,VECTORCH *incoming,DISPLAYBLOCK *frag);
 	// Makes the alien drawn: when fewer than NearNpcLimit creatures from generators are visible, a display block is made for it, at its place and turn, sized as an alien (CollisionExtents), with its model; its state is waiting if it was waiting, approaching if it has a target, else hunting. If there are too many, or no display block can be made, it stays far.
 	void MakeAlienNear(STRATEGYBLOCK *sbPtr);
	// Takes the alien's display block away, so it is no longer drawn: its state becomes hunting if it has a target, else wandering (a dying alien stays dying and a waiting one waiting), its timers are set and its velocity is 0.
	void MakeAlienFar(STRATEGYBLOCK *sbPtr);
	// Defined in bh_near.cpp: whether the alien should crawl. Yes when its body is tilted off upright, in an air duct, and when its wounds mean it cannot stand (lost legs, or both feet). No when it is attacking, and when it has lost both arms. Yes when it is following a way across walls and ceilings, when it is encouraged to crawl and uses waypoints, or when it prefers to crouch (praetorians).
	int AlienShouldBeCrawling(STRATEGYBLOCK *sbPtr);
	// Defined in bh_near.cpp: starts the alien's animation: sequence set type, animation subtype, of length length (made longer by how much its wounds slow it), tweened from the last pose over a quarter of a second. In a network game the others are told.
	void SetAlienShapeAnimSequence(STRATEGYBLOCK *sbPtr,HMODEL_SEQUENCE_TYPES type, int subtype, int length);
	// Defined in bh_near.cpp: the same, with the tweening time given (no tweening when it is 0 or less).
	void SetAlienShapeAnimSequence_Core(STRATEGYBLOCK *sbPtr,HMODEL_SEQUENCE_TYPES type, int subtype, int length, int tweeningtime);
	// Defined in bh_near.cpp: whether the alien knows where its target is: when the target is the player, unless the player is an alien; for any other target, when the target's module can be seen from the alien's (with no target, no).
	int AlienIsAwareOfTarget(STRATEGYBLOCK *sbPtr);
	// Declared but not defined anywhere, and nothing uses it.
	int AlienHasPathToOfTarget(STRATEGYBLOCK *sbPtr);
	// How fast the alien's present animation lets it move, as a fraction of the full speed (65536 is all of it): the answer of GetAlienSpeedFactor_ForSequence for the sequence its model is playing now.
	int GetAlienSpeedFactor(STRATEGYBLOCK *sbPtr);
	// How fast an alien may move while playing an animation, as a fraction (65536 is the full speed): 1 for the animations that are not slowed, for a running or crawling alien its type's speed factor (predalien and praetorian are slower), and for the animations that depend on health its type's factor times its health relative to its starting health, with wounds (a missing leg or foot) slowing it more; 0 for the ones that do not move it (dying).
	int GetAlienSpeedFactor_ForSequence(STRATEGYBLOCK *sbPtr, HMODEL_SEQUENCE_TYPES sequence_type,int subsequence);
	// Works out the fastest an alien may move now (MaxSpeed): its type's base speed (praetorians are faster when walking and much faster when crawling) times the speed factor of its running animation.
	void RecomputeAlienSpeed(STRATEGYBLOCK *sbPtr);
	// Sends an alien to approach its target: its movement memory and waypoints are cleared, its state is approaching, its animation is running (or crawling if it is crouched), its speed is recomputed, and its timers are cleared.
	void Alien_GoToApproach(STRATEGYBLOCK *sbPtr);
	// Wakes a dormant alien: its state becomes awakening and its animation unfurling (the standing animation if the model has no unfurl), not looping.
	void Alien_Awaken(STRATEGYBLOCK *sbPtr);
	// Whether the alien is crawling on a surface (it does not use standard gravity): for the aliens only, 0 for any other kind of creature.
	int AlienIsCrawling(STRATEGYBLOCK *sbPtr);
    // Defined in bh_alien.cpp: plays the sound of an alien losing a limb, at position.
    void DoAlienLimbLossSound(VECTORCH *position);

#endif
