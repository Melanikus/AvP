// Modified 2026-11-06 for the AvP port:
//   two questions for an NPC in a game that plays the same as single player: is this any player, on this machine or another, and how far away is the nearest one
/* CDF 11/6/98 - AI support functions moved out of bh_pred. */

#ifndef _bhais_h_
#define _bhais_h_ 1

/*-----------------------------
General AI Support
-------------------------------*/
typedef struct npc_obstructionreport
{
	unsigned int environment :1; /* x consecutive obstructive colls against env or indestructible object */
	unsigned int destructableObject :1;	/* x consecutive obstructive colls against destructible object */
	unsigned int otherCharacter :1;	/* single collison with other npc of same type */
	unsigned int anySingleObstruction :1; /* any single collision of above types */
}NPC_OBSTRUCTIONREPORT;

// The stages of getting round an obstacle: not avoiding anything, first avoidance (one step away from what was hit), second avoidance (a second try that adds the new surface to the old) and third avoidance (the creature stops and looks in 16 directions all round for a way out).
typedef enum avoidance_substate {
	AvSS_FreeMovement=0,
	AvSS_FirstAvoidance,
	AvSS_SecondAvoidance,
	AvSS_ThirdAvoidance,
} AVOIDANCE_SUBSTATE;

// What the avoidance code tells a creature each frame: clear (it is free again), still avoiding, or failure (third avoidance found no way out).
typedef enum avoidance_return_condition {
	AvRC_Clear=0,
	AvRC_Avoidance,
	AvRC_Failure,
} AVOIDANCE_RETURN_CONDITION;

// Everything one creature remembers while it gets round an obstacle: the direction to move in to avoid it, the direction and the point it was hit at, the sum of the surfaces it hit, how far to go (recommendedDistance), a timer, the first thing it hit, which stage it is in (substate), the damage it may do to clear destructible things away (ClearanceDamage), and the working numbers of the third stage: a base vector and point, the direction being tried, the turn that steps it round by 22.5 degrees, and the best direction found with its distance and stage.
typedef struct npc_avoidancemanager {
	/* New structure for super-avoidance system - expand at will! */
	VECTORCH avoidanceDirection;
	VECTORCH incidenceDirection;
	VECTORCH incidentPoint;

	VECTORCH aggregateNormal;

	int recommendedDistance;
	int timer;
	STRATEGYBLOCK *primaryCollision;
	AVOIDANCE_SUBSTATE substate;
	enum AMMO_ID ClearanceDamage;
	/* Third avoidance parameters! */
	int stage;
	VECTORCH baseVector;
	VECTORCH basePoint;
	VECTORCH currentVector;
	MATRIXCH rotationMatrix;
	VECTORCH bestVector;
	int bestDistance;
	int bestStage;

} NPC_AVOIDANCEMANAGER;

#define STANDARD_AVOIDANCE_TIME	(ONE_FIXED*5)
#define THIRD_AVOIDANCE_MINDIST	(2000)

// What a creature remembers between frames about its movement: how many frames in a row it was blocked, the direction to avoid in, its last target and velocity, how many times it turned right round, and the module it was last in.
typedef struct npc_movementdata
{
	int numObstructiveCollisions;
	VECTORCH avoidanceDirn;
	VECTORCH lastTarget;
	VECTORCH lastVelocity;
	int numReverses;
	AIMODULE *lastModule;
}NPC_MOVEMENTDATA;

// Where a wandering creature is heading: the index of the module it has picked (NPC_NOWANDERMODULE for none, NPC_BIMBLINGINMODULE for wandering inside its own module) and the world position it is going to.
typedef struct npc_wanderdata
{
 	int currentModule;
	VECTORCH worldPosition;
}NPC_WANDERDATA;

#define NPC_AVOIDTIME				(ONE_FIXED<<1)
#define NPC_GMD_NOPOLY				(-1)
#define NPC_MIN_MOVEFROMPOLYDIST	(650)
#define NPC_IMPEDING_COL_THRESHOLD	(10) /* Was 10 */
#define NPC_JUMPSPEED				(55) /* mm/s */
#define NPC_JUMPHEIGHT				(1000)
//#define NPC_TURNRATE				(ONE_FIXED) /* thro' 360 degrees */
#define NPC_TURNRATE				(4096)
#define NPC_DEATHTIME				(ONE_FIXED>>1)
#define NPC_TARGETPOINTELEVATION	(-400)
#define NPC_INANIMATEOBJECTDAMAGE	(10000)
#define NPC_NOWANDERMODULE			(-1)
#define NPC_BIMBLINGINMODULE 		(-2)

#define NUM_ATTACKFLAGS				(3)

/* Death Structures */

// The sides a hit came from, one bit each: front, back, left and right. A hit can set more than one.
typedef struct hit_facing {
	int Front:	1;
	int Back:	1;
	int Left:	1;
	int Right:	1;
} HIT_FACING;

// One way a creature can die: the animation (Sequence_Type and Sub_Sequence), how long it tweens in (TweeningTime) and how long it runs, a code for other machines (Multiplayer_Code), a code unique among all deaths for saved games (Unique_Code), the wounds the creature must have (wound_flags) and the wounds that decide first (priority_wounds), whether the animation is on the template model (Template), the sides of a hit it fits (Facing), and whether it is for burning, an electrical death, a crouching creature, a minor explosion or a major one. A list of deaths ends with a row whose Sequence_Type is below 0.
typedef struct death_data {
	int Sequence_Type;
	int Sub_Sequence;
	int TweeningTime;
	int Sequence_Length;
	int Multiplayer_Code;
	int Unique_Code; //unique across all deaths - for saving
	int wound_flags; /* HModel wound flags */
	int priority_wounds;
	int Template:	1;
	HIT_FACING Facing;
	int Burning:	1;
	int Electrical:	1;
	int Crouching:	1;
	int MinorBoom:	1;
	int MajorBoom:	1;
} DEATH_DATA;

// One way a creature can attack: the animation (Sequence_Type and Sub_Sequence), how long it tweens in and how long it runs, a code for other machines, a code unique among all attacks for saved games, the wounds that rule it out (wound_flags), the ammunition that each of the NUM_ATTACKFLAGS animation flags damages with (flag_damage), and whether it is for a crouching creature or a pounce. A list of attacks ends with a row whose Sequence_Type is below 0.
typedef struct attack_data {
	int Sequence_Type;
	int Sub_Sequence;
	int TweeningTime;
	int Sequence_Length;
	int Multiplayer_Code;
	int Unique_Code; //unique across all attacks - for saving
	int wound_flags;
	enum AMMO_ID flag_damage[NUM_ATTACKFLAGS];
	int Crouching:	1;
	int Pouncing:	1;
} ATTACK_DATA;

// The kinds of movement that have a top speed and an acceleration in movement.cpp: a marine's and a civilian's mooching about bored or alert, fighting and sprinting, a predator, a predator at ease, and a xenoborg. MDI_End ends the table.
typedef enum movement_data_index {
	MDI_Marine_Mooch_Bored=0,
	MDI_Marine_Mooch_Alert,
	MDI_Marine_Combat,
	MDI_Marine_Sprint,
	MDI_Civilian_Mooch_Bored,
	MDI_Civilian_Mooch_Alert,
	MDI_Civilian_Combat,
	MDI_Civilian_Sprint,
	MDI_Predator,
	MDI_Casual_Predator,
	MDI_Xenoborg,
	MDI_End,
} MOVEMENT_DATA_INDEX;

// One row of the movement table: the kind of movement, its top speed in mm/s and its acceleration in mm/s^2.
typedef struct movement_data {
	MOVEMENT_DATA_INDEX index;
	unsigned int maxSpeed;
	unsigned int acceleration;
} MOVEMENT_DATA;

/* Function Declarations */

// Whether a creature may go from the AI module source into the AI module target: 0 if there is no entry point between them, or if the only one is for aliens and the creature is not an alien (alien is 0), else 1.
extern int CheckAdjacencyValidity(AIMODULE *target,AIMODULE *source,int alien);
// Whether any of the modules that make up the AI module is in the list of modules seen this frame (ModuleCurrVisArray): 1 if one is, else 0.
extern int AIModuleIsVisible(AIMODULE *aimodule);

// Whether the creature is dead: 1 for a block that is to be destroyed; for a player, when the player is not alive; for a predator, marine or seal, alien, queen and predator-alien, when it is in its dying (or, for the queen, dead) state; for a corpse and for the ghost of a player who has died on another machine; and for a sentry gun, when it is disabled. Any other kind gives 0.
extern int NPC_IsDead(STRATEGYBLOCK *sbPtr);

// Is this any player: the one on this machine, or a living one on another machine?
extern bool NPC_IsAPlayer(const STRATEGYBLOCK *sbPtr);

// How far away the nearest player is, on this machine or any other
extern int NPC_DistanceToNearestPlayer(const VECTORCH *place);
// Clears a creature's movement memory: no blocked frames, no reverses, no last target or velocity, no last module.
extern void NPC_InitMovementData(NPC_MOVEMENTDATA *moveData);
// Looks through the collisions the creature had this frame for one that blocks it and fills in details. A creature with no velocity is never blocked. Collisions with its own kind and with players are not walls (its own kind sets otherCharacter). A collision whose surface faces against its movement, or any collision with another object, counts, and when that has happened more than NPC_IMPEDING_COL_THRESHOLD frames in a row details says the environment is in the way: or, if it is an inanimate object that can be destroyed, that object is given in destructableObject. A frame with none starts the count again.
extern void NPC_IsObstructed(STRATEGYBLOCK *sbPtr, NPC_MOVEMENTDATA *moveData, NPC_OBSTRUCTIONREPORT *details, STRATEGYBLOCK **destructableObject);
// Whether the creature is stuck going to and fro: it compares the velocity it now wants with the last one it had for the same target, and when they point against each other (dot product below -56000) twice in a row the answer is 1. A new target, or a zero velocity, starts the count again.
extern int NPC_CannotReachTarget(NPC_MOVEMENTDATA *moveData, VECTORCH* thisTarget, VECTORCH* thisVelocity);
// Gives in velocityDirection a way round what is blocking the creature: if details says anything is in the way, it takes the creature's own x axis both ways, each with a quarter of its z axis taken off, looks how far it could go each way inside its module, and gives the one with more room. With nothing in the way the direction is zero.
extern void NPCGetAvoidanceDirection(STRATEGYBLOCK *sbPtr, VECTORCH *velocityDirection, NPC_OBSTRUCTIONREPORT *details);
// Gives the point to aim at on the target: its targeting point when it is drawn, else its position.
extern void NPCGetTargetPosition(VECTORCH *targetPoint,STRATEGYBLOCK *target);
// Sets the creature's velocity to move in the direction targetDirn at in_speed and turns it that way (NPCOrientateToVector); the answer is 1 once it is facing the way it moves. A zero direction stops it. A marine, predator or xenoborg is only moved by as much as its acceleration allows each frame (a marine's own acceleration, the others from movement.cpp), and a predator that is wandering uses the casual predator's top speed; every other kind gets the velocity at once, with the up and down part taken out when it uses standard gravity. targetDirn's y part is set to 0.
extern int NPCSetVelocity(STRATEGYBLOCK *sbPtr, VECTORCH* targetDirn, int in_speed);
// Turns the creature about its up axis so that its z axis points along zAxisVector, by at most turnspeed (times the frame time) in one frame. The answer is 1 when it already faces that way or the vector is zero, else 0. If offset is not 0, the creature is also moved sideways by how much the turn moved that point (Displacement), so it can turn on one foot.
extern int NPCOrientateToVector(STRATEGYBLOCK *sbPtr, VECTORCH *zAxisVector, int turnspeed, VECTORCH *offset);
// Gives in targetPosition where the creature should head to reach the target. For the player, when the creature is in another module than the player, it heads for the entry point towards the strongest smell among the visible modules next to it (NPCFindTargetEP), and *targetIsAirduct says whether that module is an air duct; otherwise, and for any other target, it is the target's targeting point. alien says whether entry points for aliens only may be used.
extern void NPCGetMovementTarget(STRATEGYBLOCK *sbPtr, STRATEGYBLOCK *target, VECTORCH *targetPosition, int* targetIsAirduct, int alien);
// Whether path number path can be followed: it has to be a number in the level's list of paths, and the path has to have at least one module.
extern bool PathCanBeFollowed(int path);
// Gives in velocityDirection the direction the creature should walk to get to targetPosition. First it asks the waypoints of its module (waypointManager, NPCGetWaypointDirection); if they have no answer it heads for the target on the flat. In stairs, in no module, or on the polygon the player is on, that is the whole answer. Elsewhere it works from the floor polygon it stands on: the middle of each edge, how far it can go through each, and picks an edge to curve towards (NPCFindCurveToEdgePoint) so it does not walk into a wall. A direction of 0 means it has none.
extern void NPCGetMovementDirection(STRATEGYBLOCK *sbPtr, VECTORCH *velocityDirection, VECTORCH* target, WAYPOINT_MANAGER *waypointManager);
// Clears wander data: no module chosen and a position of 0.
extern void NPC_InitWanderData(NPC_WANDERDATA *wanderData);
// Not defined anywhere and not called by anything; NPC_FindAIWanderTarget does this job.
extern void NPC_FindWanderTarget(STRATEGYBLOCK *sbPtr, NPC_WANDERDATA *wanderData, NPC_MOVEMENTDATA *moveData);
// Picks where a wandering creature goes next and fills in wanderData: of the visible modules next to the creature's, other than air ducts, it takes at random one that has an entry point it may use (alien says whether entry points for aliens only count), and puts the entry point in wanderData. The one that is most backwards, against the velocity in moveData, is only chosen if there is nothing else. If there is none, wanderData stays cleared.
extern void NPC_FindAIWanderTarget(STRATEGYBLOCK *sbPtr, NPC_WANDERDATA *wanderData, NPC_MOVEMENTDATA *moveData, int alien);
// Fires a shot from a creature at target: the shot goes along the muzzle's own forward direction (muzzleorient) for as far as the target is, with a random spread of a quarter of that distance, and the first thing it hits, other than the shooter and the target, is struck by the ammunition AmmoID (multiple times its damage).
extern void ProjectNPCShot(STRATEGYBLOCK *sbPtr, STRATEGYBLOCK *target, VECTORCH *muzzlepos, MATRIXCH *muzzleorient,enum AMMO_ID AmmoID, int multiple);
// Fires a shot from muzzlepos along in_shotvector, as a creature's shot: with inaccurate it is shaken by a random amount. The first thing it hits, other than the shooter (sbPtr, which may be 0), is struck by the ammunition AmmoID, multiple times over.
extern void CastLOSProjectile(STRATEGYBLOCK *sbPtr, VECTORCH *muzzlepos, VECTORCH *in_shotvector, enum AMMO_ID AmmoID, int multiple, int inaccurate);
// Checks that a shot would not be wasted: it is fired from muzzlepos along in_shotvector, ignoring only the shooter. The answer is 1 if nothing is hit within maxrange, or what it hits is the target or the level's scenery. If it hits anything else, the ammunition AmmoID strikes it (multiple times over) and the answer is 0.
extern int VerifyHitShot(STRATEGYBLOCK *sbPtr, STRATEGYBLOCK *target, VECTORCH *muzzlepos, VECTORCH *in_shotvector, enum AMMO_ID AmmoID, int multiple, int maxrange);
// Gives the module next to source to move into to get to target, within max_depth steps: the same as GetNextModuleForLink_Core with no check of visibility.
extern AIMODULE *GetNextModuleForLink(AIMODULE *source,AIMODULE *target,int max_depth,int alien);
// Searches outwards from source, a module at a time up to a queue of 100 steps, through the modules next to each that can be walked in and take scent (and, if visibility_check is set, that source can see), and that the creature may enter (CheckAdjacencyValidity), until it reaches target. It gives the first module on the way, or target itself when it is next to source, or 0 if there is no way. It gives source when source is target.
extern AIMODULE *GetNextModuleForLink_Core(AIMODULE *source,AIMODULE *target,int max_depth,int visibility_check,int alien);
// Makes a path and a step number read from a saved game safe: a path that is not a place in the list of paths, or a step that is not a place in that path, becomes -1 for both, which means no path.
extern void NPC_CheckSavedPath(int *path, int *stepnumber);
// Gives the next step along a path after the module number current_module, going back to the first after the last.
extern int GetNextModuleInPath(int current_module, int path);
// Gives the AI module at place current_module of path.
extern AIMODULE *TranslatePathIndex(int current_module, int path);
// Gives the step of the path that is nearest to current_module: the step whose module is the one the creature is in, if there is one, else the step whose module is closest to it.
extern int GetClosestStepInPath(int path,MODULE* current_module);

// Chooses a way for a creature to die from the list that starts at FirstDeath. The deaths that fit (CheckDeathValidity: crouching, burning, electrical, how hurt it was, which sides were hit, the wounds, and that the animation exists in the model) are counted and one is chosen at random. If none fits, the conditions are given up one at a time, priority wounds first, then wound flags, facing, hurtiness, electrical, burning and crouching, and if none ever fits the first death is given. hurtiness is 0 for pain, 1 for a minor explosion and 2 for a major one. In a test run one way of dying can be forced (HudsonWayOfDying).
extern DEATH_DATA *GetDeathSequence(HMODELCONTROLLER *controller,SECTION *TemplateRoot,DEATH_DATA *FirstDeath,int wound_flags,int priority_wounds,
	int hurtiness,HIT_FACING *facing,int burning,int crouching,int electrical);
// Chooses an alien's death from Alien_Deaths (GetDeathSequence).
extern DEATH_DATA *GetAlienDeathSequence(HMODELCONTROLLER *controller,SECTION *TemplateRoot,int wound_flags,int priority_wounds,
	int hurtiness,HIT_FACING *facing,int burning,int crouching,int electrical);
// Chooses a marine's death from Marine_Deaths (GetDeathSequence).
extern DEATH_DATA *GetMarineDeathSequence(HMODELCONTROLLER *controller,SECTION *TemplateRoot,int wound_flags,int priority_wounds,
	int hurtiness,HIT_FACING *facing,int burning,int crouching,int electrical);
// Chooses a predator's death from Predator_Deaths (GetDeathSequence).
extern DEATH_DATA *GetPredatorDeathSequence(HMODELCONTROLLER *controller,SECTION *TemplateRoot,int wound_flags,int priority_wounds,
	int hurtiness,HIT_FACING *facing,int burning,int crouching,int electrical);
// Chooses a xenoborg's death from Xenoborg_Deaths (GetDeathSequence).
extern DEATH_DATA *GetXenoborgDeathSequence(HMODELCONTROLLER *controller,SECTION *TemplateRoot,int wound_flags,int priority_wounds,
	int hurtiness,HIT_FACING *facing,int burning,int crouching,int electrical);

// Finds in the list that starts at FirstDeath the death with this multiplayer code. The code can come from another machine, so one that is not in the list gives the first death.
extern DEATH_DATA *GetThisDeath_FromCode(HMODELCONTROLLER *controller,DEATH_DATA *FirstDeath,int code);
// Defined in deaths.cpp: finds a death from the code a saved game kept. The code's top half picks the table (0 aliens, 1 marines, 2 predators, 3 xenoborgs), and the death with that unique code is looked for in it. Gives 0 when the code is in no table.
extern DEATH_DATA *GetThisDeath_FromUniqueCode(int code);

// Finds in the list that starts at FirstAttack the attack with this multiplayer code, or the first attack when there is none.
extern ATTACK_DATA *GetThisAttack_FromCode(HMODELCONTROLLER *controller,ATTACK_DATA *FirstAttack,int code);
// Chooses an attack from the list that starts at FirstAttack: the ones that fit (CheckAttackValidity: crouching, pouncing, none of the wounds the attack rules out, and that the animation exists) are counted and one is chosen at random. If none fits, the wound flags and then crouching are given up. A pounce is never given up: with none the answer is 0; otherwise the first attack is given.
extern ATTACK_DATA *GetAttackSequence(HMODELCONTROLLER *controller,ATTACK_DATA *FirstAttack,int wound_flags,int crouching, int pouncing);
// Chooses an alien's attack from Alien_Attacks (not a pounce).
extern ATTACK_DATA *GetAlienAttackSequence(HMODELCONTROLLER *controller,int wound_flags,int crouching);
// Chooses an alien's pounce attack from Alien_Attacks, or 0 if there is none.
extern ATTACK_DATA *GetAlienPounceAttack(HMODELCONTROLLER *controller,int wound_flags,int crouching);
// Chooses a predator's wristblade attack from Wristblade_Attacks.
extern ATTACK_DATA *GetWristbladeAttackSequence(HMODELCONTROLLER *controller,int wound_flags,int crouching);
// Chooses a predator's staff attack from PredStaff_Attacks.
extern ATTACK_DATA *GetPredStaffAttackSequence(HMODELCONTROLLER *controller,int wound_flags,int crouching);

extern ATTACK_DATA *GetThisAttack_FromUniqueCode(int code);//for loading

// Picks the module a creature near the player retreats to: of the modules next to its own that it has an entry point into, the one with the weakest smell of the player; between equal smells, the one most in the direction it was already going (moveData's last velocity). Gives 0 if it is in no module or has nowhere to go.
extern AIMODULE *NearNPC_GetTargetAIModuleForRetreat(STRATEGYBLOCK *sbPtr, NPC_MOVEMENTDATA *moveData);
// Picks a module to retreat to from fearModule. It first searches outwards from fearModule for the creature's own module, through the modules that can be walked in and take scent; if it finds it, it then searches outwards from the creature's module, back to a depth of max_depth, and gives the farthest module it reaches. Gives 0 if fearModule is 0, the creature is not found or there is nowhere to go. RouteFinder_CallsThisFrame has to be set before the call.
extern AIMODULE *General_GetAIModuleForRetreat(STRATEGYBLOCK *sbPtr,AIMODULE *fearModule,int max_depth);
/* All New Avoidance Code! */
extern int New_NPC_IsObstructed(STRATEGYBLOCK *sbPtr, NPC_AVOIDANCEMANAGER *manager);
// Clears the avoidance memory of a creature: no direction, point, surface, distance, timer or first collision, not avoiding (AvSS_FreeMovement), and the third stage cleared (ClearThirdAvoidance). The damage it clears destructible objects with is AMMO_ALIEN_OBSTACLE_CLEAR for an alien or a facehugger (which also destroys explosive objects) and AMMO_NPC_OBSTACLE_CLEAR for the rest.
extern void Initialise_AvoidanceManager(STRATEGYBLOCK *sbPtr, NPC_AVOIDANCEMANAGER *manager);
// Runs one frame of avoiding for a creature and tells whether it is clear, still avoiding or has failed. In first and second avoidance it checks whether it has been blocked again (New_NPC_IsObstructed), is clear once it is further than recommendedDistance from where it was hit, and goes to third avoidance when the timer runs out; in third avoidance it carries on looking for a way out (ExecuteThirdAvoidance). On success or failure the manager is cleared.
extern AVOIDANCE_RETURN_CONDITION AllNewAvoidanceKernel(STRATEGYBLOCK *sbPtr,NPC_AVOIDANCEMANAGER *manager);
/* All New Avoidance Code! */
extern const MOVEMENT_DATA *GetThisMovementData(MOVEMENT_DATA_INDEX index);
// Takes the part of velocity that runs along the creature's gravity out of it, so that it runs along the floor, and makes the result one unit long. If nothing is left, velocity is left at 0.
extern void AlignVelocityToGravity(STRATEGYBLOCK *sbPtr,VECTORCH *velocity);

// NPC_targetIsPlayer is declared but not defined anywhere, and nothing uses it.
extern int NPC_targetIsPlayer;
// NPC_movementTarget is declared but not defined anywhere, and nothing uses it.
extern VECTORCH NPC_movementTarget;
// NPC_myPoly is declared but not defined anywhere, and nothing uses it.
extern int *NPC_myPoly;
// NPC_myLastPoly is declared but not defined anywhere, and nothing uses it.
extern int *NPC_myLastPoly;
// NPC_lastFrameModule is declared but not defined anywhere, and nothing uses it.
extern int *NPC_lastFrameModule;

// One path of the level: how many modules it has and the list of them.
typedef struct pathheader
{
	int path_length;
	AIMODULE** modules_in_path;
}PATHHEADER;

// The number of paths in the level (the length of PathArray); set when the level loads.
extern int PathArraySize;
// The paths of the level, each with its modules; made when the level loads.
extern PATHHEADER* PathArray;

#endif
