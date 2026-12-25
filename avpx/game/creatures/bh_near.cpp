// AvP port by Barry Duncan.
// Modified 2026-11-20 for the AvP port:
//   a Hudson lane probe is told what a near alien reads, before and after its state runs (HudsonLanes_AlienBefore / _AlienAfter, hudson_lanes.h); the calls only read
// Modified 2026-11-11 for the AvP port:
//   a wandering alien's crouching changes only for a standard alien on a way, or clinging between ways, so predaliens, praetorians
//   and any alien off the ways wander as they did in 1999 (the floor-is-lava plan, F4)
// Modified 2026-11-03 for the AvP port:
//   deleted an old, switched-off (#if 0) version of one if-statement in the alien's jump code, which was never
//   compiled, and the "#if 1" lines around its closing bracket, so code scanners can read the file; the game runs
//   the same code as before;
//   the debug text names an unknown state "Unknown", instead of using a pointer that was never set
// Modified 2026-11-08 for the AvP port:
//   a standard alien coming for its target follows its way up the walls and along the ceilings, when the alien ways map
//   has one for it (alien_ways.h), and crawls while it does; without one it moves as it always has (#109);
//   a standard alien that's hunting, or wandering from module to module, follows its way across the walls and ceilings too, to the
//   point the game picked for it, and a wandering alien crawls when it should, as a hunting one does (#109);
//   on a frame its way steers it, in any of those states, the tests that would send it off to avoid something don't act, since running
//   into a wall is how it climbs;
//   an alien coming for its target measures how far away the target is only once it knows it has one
#include "3dc.h"
#include "io.h"
#include "inline.h"
#include "module.h"
#include "strategy_def.h"
#include "gamedef.h"
#include "bh_types.h"
#include "tables.h"
#include "dynblock.h"
#include "pheromone.h"
#include "bh_predator.h"
#include "bh_alien.h"
#include "bh_near.h"
#include "bh_far.h"
#include "bh_marine.h"
#include "pfarlocs.h"
#include "targeting.h"
#include "weapons.h"
#define UseLocalAssert TRUE
#include "ourasert.h"
#include "psnd.h"
#include "psndplat.h"
#include "dxlog.h"
#include "showcmds.h"
#include "ai_sight.h"
#include "los.h"
#include "bh_generator.h"
#include "pldnet.h"
#include "particle.h"
#include "scream.h"
#include "alien_ways.h"
#include "hudson_lanes.h"   // the lane probe's two calls in NearAlienBehaviour (added 2026-11-20)
#include "hudson.h"   // Hudson_AlienStrikes: which alien a claw is, in Hudson's runs only (added 2026-11-11)

// Defined in bh_generator.cpp: a debugging switch; when it is on, text about the aliens is shown.
extern int ShowHiveState;
// Defined in the sound code (openal_audio.cpp): the table of the sounds that are playing.
extern ACTIVESOUNDSAMPLE ActiveSounds[];

/* Patrick 27/6/97 *********************************
Prototypes for behaviour functions
****************************************************/
static void AlienNearState_Approach(STRATEGYBLOCK *sbPtr);
// AlienNearState_Attack: Runs a drawn alien that is attacking (defined further down).
static void AlienNearState_Attack(STRATEGYBLOCK *sbPtr);
// AlienNearState_Wander: Runs a drawn alien that is wandering (defined further down).
static void AlienNearState_Wander(STRATEGYBLOCK *sbPtr);
// AlienNearState_Wait: Runs a drawn alien that is waiting: if it should attack the target it approaches; if it is aware of it, it hunts; when its wait (NearStateTimer) runs out it wanders (defined further down).
static void AlienNearState_Wait(STRATEGYBLOCK *sbPtr);
// AlienNearState_Avoidance: Runs a drawn alien that is getting round something that blocked it (the avoidance kernel, AllNewAvoidanceKernel) (defined further down).
static void AlienNearState_Avoidance(STRATEGYBLOCK *sbPtr);
// AlienNearState_Hunt: Runs a drawn alien that is hunting a target out of sight (defined further down).
static void AlienNearState_Hunt(STRATEGYBLOCK *sbPtr);
// AlienNearState_Retreat: Runs a drawn alien that is retreating (defined further down).
static void AlienNearState_Retreat(STRATEGYBLOCK *sbPtr);
// AlienNearState_Pounce: Runs a drawn alien that is pouncing (defined further down).
static void AlienNearState_Pounce(STRATEGYBLOCK *sbPtr);
// AlienNearState_Jump: Runs a drawn alien that is jumping (defined further down).
static void AlienNearState_Jump(STRATEGYBLOCK *sbPtr);
// AlienNearState_Taunting: Runs an alien that is taunting, near or far (defined further down).
void AlienNearState_Taunting(STRATEGYBLOCK *sbPtr);
// AlienNearState_Dormant: Runs a dormant alien, near or far (defined further down).
void AlienNearState_Dormant(STRATEGYBLOCK *sbPtr);
// AlienNearState_Awakening: Runs an alien that is waking, near or far: it keeps still, and when its unfurling animation has finished it goes to approaching (Alien_GoToApproach) (defined further down).
void AlienNearState_Awakening(STRATEGYBLOCK *sbPtr);
// GoToJump: Starts the alien's jump if it can (CheckJumpingAbility): the animation, a push towards its target, and its state is jumping; gives 1 if it did, 0 if it could not (defined further down).
static int GoToJump(STRATEGYBLOCK *sbPtr);
// TargetIsFiringFlamethrowerAtAlien: Whether the alien's target is firing a flamethrower at it (defined further down).
int TargetIsFiringFlamethrowerAtAlien(STRATEGYBLOCK *sbPtr);
// StartAlienTaunt: Starts a taunt: a crouching alien that cannot stand uses its crouch taunt if the model has one; a standing one picks at random one of the standing taunts the model has (AlienStandingTauntList) (defined further down).
static int StartAlienTaunt(STRATEGYBLOCK *sbPtr);
// StartAlienMovementSequence: Starts the alien's moving animation: the crawl if it is crouched, else the run, then works out its speed again (RecomputeAlienSpeed) (defined further down).
void StartAlienMovementSequence(STRATEGYBLOCK *sbPtr);
// PrintDebuggingText: Defined in io.cpp: writes a formatted line to the debugging text.
int PrintDebuggingText(const char* t, ...);
// Execute_Alien_Dying: Defined in bh_alien.cpp: what a dying alien does each frame.
extern void Execute_Alien_Dying(STRATEGYBLOCK *sbPtr);

// AlienIsAbleToClimb: Whether the alien can climb: not a praetorian, and not one that has lost a hand (defined further down).
int AlienIsAbleToClimb(STRATEGYBLOCK *sbPtr);
// AlienIsAbleToStand: Whether the alien can stand: not if its wounds hold either leg or both feet (defined further down).
int AlienIsAbleToStand(STRATEGYBLOCK *sbPtr);
// StartAlienPounce: Starts the alien's pounce if it is able to (AlienIsAbleToPounce) and gives 1; gives 0 if it cannot (defined further down).
static int StartAlienPounce(STRATEGYBLOCK *sbPtr);
static int StartAlienWaysPounce(STRATEGYBLOCK *sbPtr, int distanceToTarget);   // THE POUNCE (alien_ways.h; added 2026-11-11)
// BeginAlienPounce: 1999's pounce, begun with the attack it plays (split out of StartAlienPounce 2026-11-11 for the AvP port, #109) (defined further down).
static void BeginAlienPounce(STRATEGYBLOCK *sbPtr, ATTACK_DATA *thisAttack);
// AlienPounceAttackIfAble: 1999's rules for a pounce after its flat floor: not in an air duct, its legs, not badly hurt, the target near and in a clear line of sight, and a pounce sequence to play (defined further down).
static ATTACK_DATA *AlienPounceAttackIfAble(STRATEGYBLOCK *sbPtr);
// AlienHasPathToTarget: Whether the alien has a way to its target: for the player, unless the player is an alien; for other targets, if the target's module can be seen from the alien's (with no target, 0) (defined further down).
static int AlienHasPathToTarget(STRATEGYBLOCK *sbPtr);

// Defined in deaths.cpp: the attack an alien makes while it grips its victim.
extern ATTACK_DATA Alien_Special_Gripping_Attack;

/* Patrick 27/6/97 *********************************
Functions...
****************************************************/

// The animations an alien standing may taunt with, tried in this order (a model that lacks one is skipped), ending with -1.
int AlienStandingTauntList[] = {
	(int)ASSS_Taunt,
	(int)ASSS_Taunt2,
	(int)ASSS_Taunt3,
	(int)ASSS_Fear,
	-1,
};

// Alien_ElectToCrawl: Decides at random whether this alien prefers to crouch (crawl) when it can: a standard alien does 1 time in 4, a predalien never, and a praetorian turns its preference over 1 time in 4.
void Alien_ElectToCrawl(STRATEGYBLOCK *sbPtr) {

	ALIEN_STATUS_BLOCK *alienStatusPointer;

	LOCALASSERT(sbPtr);
	alienStatusPointer = (ALIEN_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(alienStatusPointer);

	switch(alienStatusPointer->Type) {
		case AT_Standard:
		default:
			if ((FastRandom()%65535)<16384) {
				alienStatusPointer->PreferToCrouch=1;
			} else {
				alienStatusPointer->PreferToCrouch=0;
			}
			break;
		case AT_Predalien:
			alienStatusPointer->PreferToCrouch=0;
			break;
		case AT_Praetorian:
			if ((FastRandom()%65535)<16384) {
				alienStatusPointer->PreferToCrouch=~alienStatusPointer->PreferToCrouch;
			}
			break;
	}

}

// Alien_ElectToPounce: Decides whether this alien may pounce: not if it has no pounce animation (PounceDetected); a standard alien chooses to 1 time in 4, a predalien 3 times in 4, and a praetorian always when it prefers to crouch, otherwise 3 times in 4. The answer is kept in EnablePounce.
void Alien_ElectToPounce(STRATEGYBLOCK *sbPtr) {

	ALIEN_STATUS_BLOCK *alienStatusPointer;

	LOCALASSERT(sbPtr);
	alienStatusPointer = (ALIEN_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(alienStatusPointer);

	if (alienStatusPointer->PounceDetected==0) {
		/* Can't pounce, won't pounce. */
		alienStatusPointer->EnablePounce=0;
		return;
	}

	switch(alienStatusPointer->Type) {
		case AT_Standard:
		default:
			if ((FastRandom()%65535)<16384) {
				alienStatusPointer->EnablePounce=1;
			} else {
				alienStatusPointer->EnablePounce=0;
			}
			break;
		case AT_Predalien:
			if ((FastRandom()%65535)<16384) {
				alienStatusPointer->EnablePounce=0;
			} else {
				alienStatusPointer->EnablePounce=1;
			}
			break;
		case AT_Praetorian:
			if (alienStatusPointer->PreferToCrouch) {
				/* Why not? */
				alienStatusPointer->EnablePounce=1;
			} else if ((FastRandom()%65535)<16384) {
				alienStatusPointer->EnablePounce=0;
			} else {
				alienStatusPointer->EnablePounce=1;
			}
			break;
	}
}

// NearAlienBehaviour: Runs a drawn alien each frame: its velocity is set to 0 and the function for its state is run (wait, approach, jump, hunt, wander, retreat, attack, pounce, avoidance, dying, dormant, awakening or taunting; see AlienBhState). An alien that is following a way across the walls and ceilings (AlienWays) is kept on it for a frame in which its state did not ask. When the hive debugging switch is on, text about the alien is shown.
void NearAlienBehaviour(STRATEGYBLOCK *sbPtr)
{
	ALIEN_STATUS_BLOCK *alienStatusPointer;
	char *descriptor = "Unknown";

	LOCALASSERT(sbPtr);
	alienStatusPointer = (ALIEN_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(alienStatusPointer);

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

	/* zero alien's velocity */
	{
		DYNAMICSBLOCK *dynPtr = sbPtr->DynPtr;
		dynPtr->LinVelocity.vx = dynPtr->LinVelocity.vy = dynPtr->LinVelocity.vz = 0;
	}

	InitWaypointSystem(alienStatusPointer->EnableWaypoints);

	if (alienStatusPointer->incidentFlag) {
		Alien_ElectToPounce(sbPtr);
		Alien_ElectToCrawl(sbPtr);
	}

	HudsonLanes_AlienBefore(sbPtr);   // the lane probe reads what this alien is about to read (hudson_lanes.h; only reads)

	switch (alienStatusPointer->BehaviourState)
	{
		case ABS_Wait:
		{
			AlienNearState_Wait(sbPtr);
			descriptor="Waiting";
			break;
		}
		case ABS_Approach:
		{
			AlienNearState_Approach(sbPtr);
			descriptor="Approaching";
			break;
		}
		case ABS_Jump:
		{
			AlienNearState_Jump(sbPtr);
			descriptor="Jumping";
			break;
		}
		case ABS_Hunt:
		{
			AlienNearState_Hunt(sbPtr);
			descriptor="Hunting";
			break;
		}
		case ABS_Wander:
		{
			AlienNearState_Wander(sbPtr);
			descriptor="Wandering";
			break;
		}
		case ABS_Retreat:
		{
			AlienNearState_Retreat(sbPtr);
			descriptor="Retreating";
			break;
		}
		case ABS_Attack:
		{
			AlienNearState_Attack(sbPtr);
			descriptor="Attacking";
			break;
		}
		case ABS_Pounce:
		{
			AlienNearState_Pounce(sbPtr);
			descriptor="Pouncing";
			break;
		}
		case ABS_Avoidance:
		{
			AlienNearState_Avoidance(sbPtr);
			descriptor="Avoiding";
			break;
		}
		case ABS_Dying:
		{
			Execute_Alien_Dying(sbPtr);
			descriptor="Dying";
			break;
		}
		case ABS_Dormant:
		{
			AlienNearState_Dormant(sbPtr);
			descriptor="Dormant";
			break;
		}
		case ABS_Awakening:
		{
			AlienNearState_Awakening(sbPtr);
			descriptor="Awakening";
			break;
		}
		case ABS_Taunting:
		{
			AlienNearState_Taunting(sbPtr);
			descriptor="Taunting";
			break;
		}
		default:
		{
			GLOBALASSERT(1==0);
  			break;
  		}
  	}

	// Modified 2026-11-08 for the AvP port: an alien on its way keeps going on a frame its state didn't ask (#109).
	// A hunting alien that finds no next module by the marine scent goes to Wander for a frame, and Wander sends it straight back to Hunt.
	// On the Hunt frame nothing asks the alien ways for its way, so its speed stays at the 0 it was given above, and its grip goes. A step
	// onto another surface needs it to cling for a few frames running, so it never got made: the 37e6ba96 film had 23 of those stuck.
	// So when its state didn't ask this frame, the guide drives it along the way it already has, for as long as the guide keeps it (half a
	// second since it last asked, alien_ways_guide.h), and it keeps hold of what it's on. Its state still decides everything else, as in
	// 1999: this only stops it standing still and letting go between two frames that both want it on its way.
	{
		VECTORCH keepGoing = {0,0,0};
		bool keptDriving = false;

		if ((alienStatusPointer->Type == AT_Standard) && AlienIsAbleToClimb(sbPtr) && AlienWays_KeepDriving(sbPtr, &keepGoing))
		{
			sbPtr->DynPtr->UseStandardGravity = 0;
			NPCSetVelocity(sbPtr, &keepGoing, alienStatusPointer->MaxSpeed);
			keptDriving = true;
		}

		// The watch on one alien, if it was asked for (-alienwayswatch): one line for this frame
		AlienWays_WatchLine(sbPtr, alienStatusPointer->Target != NULL, keptDriving);
	}

	HudsonLanes_AlienAfter(sbPtr);   // and what its state decided (hudson_lanes.h; only reads)

	if (ShowHiveState)
	{
		/* Alien position print. */

		MODULE *thisModule = sbPtr->containingModule;

		LOCALASSERT(thisModule);

		PrintDebuggingText("Near %s alien is in module %d, %s\n",descriptor,thisModule->m_index,thisModule->name);
	}

	#if 0
	//now dealt with in AddPlayerAndObjectUpdateMessages
	/*  */
	if (AvP.Network != I_No_Network)
	{
		AddNetMsg_AlienAIState(sbPtr);
	}
	/*  */
	#endif
}

// GetAlienCrawlMode: Gives the animation an alien that is crouched crawls with: the standard crawl on a wall or ceiling, the hurt crawl if its wounds mean it lost a leg or both feet, else the scamper, when the model has it (the standard crawl when it does not).
int GetAlienCrawlMode(STRATEGYBLOCK *sbPtr) {

	ALIEN_STATUS_BLOCK *alienStatusPointer;

	LOCALASSERT(sbPtr);
	alienStatusPointer=(ALIEN_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(alienStatusPointer);

	/* Are we on a ceiling or wall? */
	if(sbPtr->DynPtr->OrientMat.mat22<63000) {
		return((int)ACSS_Standard);
	}

	/* Wounding! */
	/* Crawl Hurt if you've lost any leg sections, or both feet. */
	if ((alienStatusPointer->Wounds&(section_flag_left_leg|section_flag_right_leg))
		||((alienStatusPointer->Wounds&section_flag_left_foot)
		&&(alienStatusPointer->Wounds&section_flag_right_foot))) {

		if (HModelSequence_Exists(&alienStatusPointer->HModelController,HMSQT_AlienCrawl,ACSS_Crawl_Hurt)) {
			return((int)ACSS_Crawl_Hurt);
		} else {
			return((int)ACSS_Standard);
		}
	}
	/* Else, try to scamper. */

	if (HModelSequence_Exists(&alienStatusPointer->HModelController,HMSQT_AlienCrawl,ACSS_Scamper)) {
		return((int)ACSS_Scamper);
	} else {
		return((int)ACSS_Standard);
	}

}

// AlienHandleStandingAnimation: Makes sure the alien is playing its standing-still animation (standard for the crouched or the upright posture), tweening to it if not.
void AlienHandleStandingAnimation(STRATEGYBLOCK *sbPtr) {

	ALIEN_STATUS_BLOCK *alienStatusPointer;

	LOCALASSERT(sbPtr);
	alienStatusPointer=(ALIEN_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(alienStatusPointer);
	/* Make sure we're playing a 'standing still' sequence. */

	if (alienStatusPointer->IAmCrouched) {
		if ((alienStatusPointer->HModelController.Sequence_Type!=HMSQT_AlienCrouch)
			||(alienStatusPointer->HModelController.Sub_Sequence!=ACSS_Standard)) {
			SetAlienShapeAnimSequence_Core(sbPtr,HMSQT_AlienCrouch,ACSS_Standard,-1,(ONE_FIXED>>3));
		}
	} else {
		if ((alienStatusPointer->HModelController.Sequence_Type!=HMSQT_AlienStand)
			||(alienStatusPointer->HModelController.Sub_Sequence!=ASSS_Standard)) {
			SetAlienShapeAnimSequence_Core(sbPtr,HMSQT_AlienStand,ASSS_Standard,-1,(ONE_FIXED>>3));
		}
	}

}

// AlienHandleMovingAnimation: Makes sure a moving alien plays the animation for moving: if it has moved much less than 100 a second since last frame it stands still instead, else it plays the crawl (by GetAlienCrawlMode) or the run, starting it if it is not already playing.
void AlienHandleMovingAnimation(STRATEGYBLOCK *sbPtr) {

	ALIEN_STATUS_BLOCK *alienStatusPointer;
	VECTORCH offset;
	int crawlMode,speed;

	LOCALASSERT(sbPtr);
	alienStatusPointer=(ALIEN_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(alienStatusPointer);
	/* Make sure we're playing a 'moving' sequence, if we're actually moving. */

	offset.vx=sbPtr->DynPtr->Position.vx-sbPtr->DynPtr->PrevPosition.vx;
	offset.vy=sbPtr->DynPtr->Position.vy-sbPtr->DynPtr->PrevPosition.vy;
	offset.vz=sbPtr->DynPtr->Position.vz-sbPtr->DynPtr->PrevPosition.vz;

	/* ...compute speed factor... */
	speed=Magnitude(&offset);
	if (speed<(MUL_FIXED(NormalFrameTime,100))) {
		/* Not moving much, are we? */
		AlienHandleStandingAnimation(sbPtr);
		return;
	}
	speed=DIV_FIXED(speed,NormalFrameTime);
	/* Right, now play the correct sort of sequence. */

	if(alienStatusPointer->IAmCrouched) {
		crawlMode=GetAlienCrawlMode(sbPtr);
		if ((alienStatusPointer->HModelController.Sequence_Type!=HMSQT_AlienCrawl)
			||(alienStatusPointer->HModelController.Sub_Sequence!=crawlMode)) {
			/* Replace this when I implement speed properly! */
			StartAlienMovementSequence(sbPtr);
		}
	} else {
		if ((alienStatusPointer->HModelController.Sequence_Type!=HMSQT_AlienRun)
			||(alienStatusPointer->HModelController.Sub_Sequence!=ARSS_Standard)) {
			/* Replace this when I implement speed properly! */
			StartAlienMovementSequence(sbPtr);
		}
	}

}

// StartAlienMovementSequence: Starts the alien's moving animation: the crawl if it is crouched, else the run, then works out its speed again (RecomputeAlienSpeed).
void StartAlienMovementSequence(STRATEGYBLOCK *sbPtr) {

	ALIEN_STATUS_BLOCK *alienStatusPointer;
	int crawlMode;

	LOCALASSERT(sbPtr);
	alienStatusPointer=(ALIEN_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(alienStatusPointer);

	if(alienStatusPointer->IAmCrouched) {
		crawlMode=GetAlienCrawlMode(sbPtr);
		SetAlienShapeAnimSequence(sbPtr,HMSQT_AlienCrawl,crawlMode,ONE_FIXED>>2);
	} else {
		SetAlienShapeAnimSequence(sbPtr,HMSQT_AlienRun,(int)ARSS_Standard,ONE_FIXED>>1);
	}
	RecomputeAlienSpeed(sbPtr);

}

// Force_Alien_Running_Sequence: Makes sure an alien that should be running is playing its moving animation, starting it again if it is playing the wrong crawl or run, or is standing or crouching.
void Force_Alien_Running_Sequence(STRATEGYBLOCK *sbPtr) {

	int redo;
	ALIEN_STATUS_BLOCK *alienStatusPointer;

	LOCALASSERT(sbPtr);
	alienStatusPointer=(ALIEN_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(alienStatusPointer);

	redo=0;

	switch(alienStatusPointer->HModelController.Sequence_Type) {
		case ((int)HMSQT_AlienCrawl):
		{
			int crawlMode;

			crawlMode=GetAlienCrawlMode(sbPtr);

			if (alienStatusPointer->HModelController.Sub_Sequence!=crawlMode) {
				redo=1;
			}
			break;
		}
		case ((int)HMSQT_AlienRun):
		{
			if (alienStatusPointer->HModelController.Sub_Sequence!=(int)ARSS_Standard) {
				redo=1;
			}
			break;
		}
		case ((int)HMSQT_AlienStand):
		{
			//if (alienStatusPointer->HModelController.Sub_Sequence!=(int)ASSS_Standard) {
				redo=1;
			//}
			break;
		}
		case ((int)HMSQT_AlienCrouch):
		{
			//if (alienStatusPointer->HModelController.Sub_Sequence!=(int)ACrSS_Standard) {
				redo=1;
			//}
			break;
		}
		default:
		{
			GLOBALASSERT(0);
			break;
		}
	}

	if (redo) {

		StartAlienMovementSequence(sbPtr);

	}

	GLOBALASSERT(alienStatusPointer->HModelController.Playing);

}

// StartAlienAttackSequence: Starts an alien's attack: the gripping attack when the model has one, the target is within about 75 degrees of the alien's gravity direction and the alien is touching it; otherwise one of the attacks that fit its wounds and posture (GetAlienAttackSequence). The animation is started and the attack is remembered in current_attack.
void StartAlienAttackSequence(STRATEGYBLOCK *sbPtr) {

	ALIEN_STATUS_BLOCK *alienStatusPointer;
	ATTACK_DATA *thisAttack;
	int collidingWithTarget;

	LOCALASSERT(sbPtr);
	alienStatusPointer=(ALIEN_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(alienStatusPointer);

	LOCALASSERT(alienStatusPointer->Target);

	/* Test for gripping attack! */
	collidingWithTarget=0;
	{
		struct collisionreport *nextReport;
		nextReport = sbPtr->DynPtr->CollisionReportPtr;

		while(nextReport)
		{
 			if(nextReport->ObstacleSBPtr)
 			{
				if (nextReport->ObstacleSBPtr==alienStatusPointer->Target) {
					collidingWithTarget=1;
				}
			}
 			nextReport = nextReport->NextCollisionReportPtr;
		}
	}

	if (HModelSequence_Exists(&alienStatusPointer->HModelController,Alien_Special_Gripping_Attack.Sequence_Type,
		Alien_Special_Gripping_Attack.Sub_Sequence)) {
		VECTORCH offset,mypos;
		int dot;

		GetTargetingPointOfObject_Far(alienStatusPointer->Target,&offset);
		GetTargetingPointOfObject_Far(sbPtr,&mypos);
		offset.vx-=mypos.vx;
		offset.vy-=mypos.vy;
		offset.vz-=mypos.vz;
		Normalise(&offset);

		if (sbPtr->DynPtr->UseStandardGravity) {
			sbPtr->DynPtr->GravityDirection.vx=0;
			sbPtr->DynPtr->GravityDirection.vy=65536;
			sbPtr->DynPtr->GravityDirection.vz=0;
		}

		dot=DotProduct(&offset,&sbPtr->DynPtr->GravityDirection);

		if ((dot>16962)&&(collidingWithTarget)) { /* 75 degs... */
			thisAttack=&Alien_Special_Gripping_Attack;
		} else {
			thisAttack=GetAlienAttackSequence(&alienStatusPointer->HModelController,alienStatusPointer->Wounds,
				alienStatusPointer->IAmCrouched);
		}
	} else {
		thisAttack=GetAlienAttackSequence(&alienStatusPointer->HModelController,alienStatusPointer->Wounds,
			alienStatusPointer->IAmCrouched);
	}

	GLOBALASSERT(thisAttack);

	SetAlienShapeAnimSequence_Core(sbPtr, static_cast<enum HModelSequenceTypes>(thisAttack->Sequence_Type), thisAttack->Sub_Sequence,
		thisAttack->Sequence_Length, thisAttack->TweeningTime);

	alienStatusPointer->current_attack=thisAttack;

}

// GetAttackDamageType: Gives the ammunition that the attack animation flag flagnum of this alien's kind hurts with: a standard alien's as the attack says; a predalien's and a praetorian's claw, tail and bite are changed to their own kinds.
static enum AMMO_ID GetAttackDamageType(STRATEGYBLOCK *sbPtr,int flagnum) {

	ALIEN_STATUS_BLOCK *alienStatusPointer;

	LOCALASSERT(sbPtr);
	alienStatusPointer=(ALIEN_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(alienStatusPointer);

	if (alienStatusPointer->current_attack==NULL) {
		return(AMMO_NONE);
	}

	/* Fix praetorian damage here! */

	switch (alienStatusPointer->Type) {
		case AT_Standard:
		default:
			/* No change. */
			return(alienStatusPointer->current_attack->flag_damage[flagnum]);
			break;
		case AT_Predalien:
			{
				switch (alienStatusPointer->current_attack->flag_damage[flagnum]) {
					case AMMO_NPC_ALIEN_CLAW:
					default:
						return(AMMO_NPC_PREDALIEN_CLAW);
						break;
					case AMMO_NPC_ALIEN_TAIL:
						return(AMMO_NPC_PREDALIEN_TAIL);
						break;
					case AMMO_NPC_ALIEN_BITE:
						return(AMMO_NPC_PREDALIEN_BITE);
						break;
				}
			}
			break;
		case AT_Praetorian:
			{
				switch (alienStatusPointer->current_attack->flag_damage[flagnum]) {
					case AMMO_NPC_ALIEN_CLAW:
					default:
						return(AMMO_NPC_PRAETORIAN_CLAW);
						break;
					case AMMO_NPC_ALIEN_TAIL:
						return(AMMO_NPC_PRAETORIAN_TAIL);
						break;
					case AMMO_NPC_ALIEN_BITE:
						return(AMMO_NPC_PRAETORIAN_BITE);
						break;
				}
			}
			break;
	}

	/* What? */
	return(AMMO_NONE);

}

#if 0
// DoAlienAIAttackSound: Plays the sound of an alien swiping, at its place.
static void DoAlienAIAttackSound(STRATEGYBLOCK *sbPtr) {

	DYNAMICSBLOCK *dynPtr;
	SOUNDINDEX soundIndex;
	ALIEN_STATUS_BLOCK *alienStatusPointer;

	GLOBALASSERT(sbPtr);
	alienStatusPointer = (ALIEN_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(alienStatusPointer);
	dynPtr = sbPtr->DynPtr;
	LOCALASSERT(dynPtr);

	/* This one is for ALIEN SWIPE SOUND. */

	soundIndex=SID_NOSOUND;

	PlayAlienSound((int)alienStatusPointer->Type,ASC_Swipe,0,
		NULL,&sbPtr->DynPtr->Position);

	#if 0
	if (AvP.Network != I_No_Network)
	{
		soundIndex=ActiveSounds[alienStatusPointer->soundHandle2].soundIndex;
		if (soundIndex!=SID_NOSOUND) {
			AddNetMsg_SpotAlienSound(soundIndex,pitch,&dynPtr->Position);
		}
	}
	#endif

}
#endif

// DoAlienAIRandomHiss: Plays a general scream of the alien's type at its place, unless one of its sounds is already playing; in a network game the others are told.
static void DoAlienAIRandomHiss(STRATEGYBLOCK *sbPtr) {

	DYNAMICSBLOCK *dynPtr;
	SOUNDINDEX soundIndex;
	ALIEN_STATUS_BLOCK *alienStatusPointer;

	GLOBALASSERT(sbPtr);
	alienStatusPointer = (ALIEN_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(alienStatusPointer);
	dynPtr = sbPtr->DynPtr;
	LOCALASSERT(dynPtr);

	/* This one is for ALIEN GENERAL SCREAM. */
	soundIndex=SID_NOSOUND;

	if (alienStatusPointer->soundHandle2==SOUND_NOACTIVEINDEX) {
		PlayAlienSound((int)alienStatusPointer->Type,ASC_Scream_General,0,
			&alienStatusPointer->soundHandle2,&sbPtr->DynPtr->Position);

		if (AvP.Network != I_No_Network)
		{
			AddNetMsg_SpotAlienSound((int)ASC_Scream_General,(int)alienStatusPointer->Type,0,&dynPtr->Position);
		}
	}

}

// DoAlienAITauntHiss: Plays a taunt of the alien's type at its place, unless one of its sounds is already playing; in a network game the others are told.
static void DoAlienAITauntHiss(STRATEGYBLOCK *sbPtr) {

	DYNAMICSBLOCK *dynPtr;
	SOUNDINDEX soundIndex;
	ALIEN_STATUS_BLOCK *alienStatusPointer;

	GLOBALASSERT(sbPtr);
	alienStatusPointer = (ALIEN_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(alienStatusPointer);
	dynPtr = sbPtr->DynPtr;
	LOCALASSERT(dynPtr);

	/* This one is for ALIEN TAUNT. */
	soundIndex=SID_NOSOUND;

	if (alienStatusPointer->soundHandle2==SOUND_NOACTIVEINDEX) {
		PlayAlienSound((int)alienStatusPointer->Type,ASC_Taunt,0,
			&alienStatusPointer->soundHandle2,&sbPtr->DynPtr->Position);

		if (AvP.Network != I_No_Network)
		{
			AddNetMsg_SpotAlienSound((int)ASC_Taunt,(int)alienStatusPointer->Type,0,&dynPtr->Position);
		}
	}
}


// AlienNearDamageShell: Does the damage of the alien's attack: for each attack flag the animation has set this frame, and if the target is within ALIEN_ATTACKRANGE, the target is hurt with the ammunition for that flag (GetAttackDamageType), by body part when it has a model that can be hit by part (HtoHDamageToHModel).
static void AlienNearDamageShell(STRATEGYBLOCK *sbPtr)
{
	ALIEN_STATUS_BLOCK *alienStatusPointer;
	DYNAMICSBLOCK *dynPtr;
	int workingflags,flagnum,a;
	int dist,dodamage;

	LOCALASSERT(sbPtr);
	alienStatusPointer=(ALIEN_STATUS_BLOCK *)(sbPtr->SBdataptr);
	dynPtr = sbPtr->DynPtr;
	LOCALASSERT(alienStatusPointer);
	LOCALASSERT(dynPtr);

	/* Damage shell! */
	workingflags=alienStatusPointer->HModelController.keyframe_flags>>1;
	flagnum=0;

	dist = VectorDistance(&(dynPtr->Position),&(alienStatusPointer->Target->DynPtr->Position));
	if (dist<ALIEN_ATTACKRANGE) {
		dodamage=1;
	} else {
		dodamage=0;
	}

	for (a=0; a<NUM_ATTACKFLAGS; a++) {

		if (workingflags&1) {

	    	/* Do the alien attack sound */
			#if 0 /* There are now sounds on the sequences. */
			DoAlienAIAttackSound(sbPtr);
			#endif

			/* Oops, check range first. */
			if (dodamage) {
				extern DISPLAYBLOCK *HtoHDamageToHModel(STRATEGYBLOCK *sbPtr, DAMAGE_PROFILE *damage, int multiple, STRATEGYBLOCK *source, VECTORCH *attack_dir);

				if (alienStatusPointer->Target->SBdptr) {
					VECTORCH rel_pos,attack_dir;

					rel_pos.vx=alienStatusPointer->Target->DynPtr->Position.vx-sbPtr->DynPtr->Position.vx;
					rel_pos.vy=alienStatusPointer->Target->DynPtr->Position.vy-sbPtr->DynPtr->Position.vy;
					rel_pos.vz=alienStatusPointer->Target->DynPtr->Position.vz-sbPtr->DynPtr->Position.vz;

					GetDirectionOfAttack(alienStatusPointer->Target,&rel_pos,&attack_dir);

					// Hudson's runs only: which alien this claw is, so his log puts the blow down to it (hudson.h; nothing outside a run).
					// Added 2026-11-11 for the AvP port
					Hudson_AlienStrikes(sbPtr);

					if (alienStatusPointer->Target->SBdptr->HModelControlBlock) {
						HtoHDamageToHModel(alienStatusPointer->Target,&TemplateAmmo[GetAttackDamageType(sbPtr,flagnum)].MaxDamage[AvP.Difficulty], ONE_FIXED, sbPtr, &attack_dir);
					} else {

						CauseDamageToObject(alienStatusPointer->Target,&TemplateAmmo[GetAttackDamageType(sbPtr,flagnum)].MaxDamage[AvP.Difficulty], ONE_FIXED,&attack_dir);
					}

					Hudson_AlienStrikes(NULL);
				} else {
					VECTORCH rel_pos,attack_dir;

					rel_pos.vx=alienStatusPointer->Target->DynPtr->Position.vx-sbPtr->DynPtr->Position.vx;
					rel_pos.vy=alienStatusPointer->Target->DynPtr->Position.vy-sbPtr->DynPtr->Position.vy;
					rel_pos.vz=alienStatusPointer->Target->DynPtr->Position.vz-sbPtr->DynPtr->Position.vz;

					GetDirectionOfAttack(alienStatusPointer->Target,&rel_pos,&attack_dir);

					Hudson_AlienStrikes(sbPtr);   // Hudson's runs only, as above (added 2026-11-11)
					CauseDamageToObject(alienStatusPointer->Target,&TemplateAmmo[GetAttackDamageType(sbPtr,flagnum)].MaxDamage[AvP.Difficulty], ONE_FIXED,&attack_dir);
					Hudson_AlienStrikes(NULL);
				}
			}
		}
		/* Prepare next flag. */
		workingflags>>=1;
		flagnum++;
	}

}

// Alien_Special_Pounce_Condition: Whether an alien with no waypoints in its module may pounce at once: it may when its target is directly above it.
int Alien_Special_Pounce_Condition(STRATEGYBLOCK *sbPtr) {

	ALIEN_STATUS_BLOCK *alienStatusPointer;
	DYNAMICSBLOCK *dynPtr;

	LOCALASSERT(sbPtr);
	alienStatusPointer=(ALIEN_STATUS_BLOCK *)(sbPtr->SBdataptr);
	dynPtr=sbPtr->DynPtr;
	LOCALASSERT(alienStatusPointer);
	LOCALASSERT(dynPtr);
	LOCALASSERT(alienStatusPointer->Target);

	if (sbPtr->containingModule->m_aimodule->m_waypoints==NULL) {
		/* If in an unwaypointed module... */
		if ((alienStatusPointer->Target->DynPtr->Position.vy-dynPtr->Position.vy)<(-2000)) {
			/* And the target is directly above us... */
			return(1);
		}
	}

	return(0);
}

#define ALIEN_CURVETOPLAYERDIST 8000
// AlienNearState_Approach: Runs a drawn alien that is approaching its target: it hunts if it has none; an alien that follows a way across walls pounces at the right moment (AlienWays_PounceNow); it moves towards the target, curving to it on a random arc when it is not in a waypoint module, or along the waypoints or the standard direction finding (NPCGetMovementDirection) otherwise, and clings to what it touches; it crouches or stands up as its position says; it pounces, jumps, taunts at a flamethrower, or attacks when the target is near enough (StartAlienPounce, GoToJump, StartAlienTaunt, StartAlienAttackSequence); and goes to avoidance when it is blocked or cannot reach the target.
static void AlienNearState_Approach(STRATEGYBLOCK *sbPtr)
{
	ALIEN_STATUS_BLOCK *alienStatusPointer;
	DYNAMICSBLOCK *dynPtr;
	VECTORCH targetPos;
	int approachingAirDuct = 0;
	int curveToPlayer = 0;
	int distanceToPlayer;

	LOCALASSERT(sbPtr);
	alienStatusPointer=(ALIEN_STATUS_BLOCK *)(sbPtr->SBdataptr);
	dynPtr=sbPtr->DynPtr;
	LOCALASSERT(alienStatusPointer);
	LOCALASSERT(dynPtr);

	if (alienStatusPointer->Target==NULL) {
		/* Approach what? */
		AlienHandleMovingAnimation(sbPtr);
		alienStatusPointer->BehaviourState = ABS_Hunt;
		InitWaypointManager(&alienStatusPointer->waypointManager);
		alienStatusPointer->NearStateTimer = ALIEN_NEARWAITTIME;
		return;
	}

	// Modified 2026-11-08 for the AvP port:
	//   this used to come before the check above, so an alien with no target read through an empty pointer and the game crashed
	distanceToPlayer = VectorDistance(&(dynPtr->Position),&(alienStatusPointer->Target->DynPtr->Position));

	/* Update sequence! */
	AlienHandleMovingAnimation(sbPtr);

	// THE POUNCE (alien_ways.h; 2026-11-11: an alien in range should pounce instead of
	// following its path). A standard alien with the alien ways on pounces at its target the moment it's close, in a clear line
	// of sight, from the floor, a wall or a ceiling (a leap down: THE CEILING LEAP): before its way, and before 1999's own pounce below.
	// Added 2026-11-11 for
	// the AvP port, #109.
	if ((alienStatusPointer->Type == AT_Standard) && AlienWays_PounceNow(sbPtr, distanceToPlayer) && StartAlienWaysPounce(sbPtr, distanceToPlayer)) {
		return;
	}

 	/* target acquisition ? */
	{
		if(VectorDistance(&(alienStatusPointer->Target->DynPtr->Position),&(dynPtr->Position)) < ALIEN_CURVETOPLAYERDIST)
		{
			curveToPlayer = 1;
			//targetPos = alienStatusPointer->Target->DynPtr->Position;
			GetTargetingPointOfObject_Far(alienStatusPointer->Target, &targetPos);
			/* do climb on walls, etc */
			if (AlienIsAbleToClimb(sbPtr)) {
				dynPtr->UseStandardGravity=0;
			} else {
				dynPtr->UseStandardGravity=1;
			}
		}
		else
		{
			curveToPlayer = 0;
			NPCGetMovementTarget(sbPtr, alienStatusPointer->Target, &targetPos, &approachingAirDuct, 1);
			/* don't climb on walls, etc */
			dynPtr->UseStandardGravity=1;
		}
	}

	if (sbPtr->containingModule->m_aimodule->m_waypoints!=NULL) {
		/* Never curve in a waypoint module, you might hurt yourself. */
		curveToPlayer=0;
	}

	// Modified 2026-11-08 for the AvP port:
	//   a standard alien that can climb, and is further away than it attacks from, follows its way across the walls and ceilings
	//   to the point picked above, when the alien ways map has one for it. The floor is dear on that map, so the way keeps off it.
	//   Without one, it's steered below as it always was. The last stretch, the attack and the pounce stay as they were.
	VECTORCH wayDirection;
	bool onAWay = false;

	if ((alienStatusPointer->Type == AT_Standard) && (distanceToPlayer > ALIEN_ATTACKDISTANCE_MIN) && AlienIsAbleToClimb(sbPtr)
		&& AlienWays_Steer(sbPtr, alienStatusPointer->Target, &targetPos, &wayDirection))
	{
		/* Stick to whatever it's touching, and go along it towards the way's next point */
		dynPtr->UseStandardGravity=0;
		NPCSetVelocity(sbPtr, &wayDirection, alienStatusPointer->MaxSpeed);
		AlienWays_Slide(sbPtr);   // a stuck one slides past what stopped it (alien_ways.h; added 2026-11-11, #109)
		alienStatusPointer->CurveTimeOut=0; /* forces curve init next time curving is used */
		onAWay = true;
	}
	else if(curveToPlayer)
	{
		/* curve to the player... */
		/* translate target into alien's local space */

		//textprint("curving alien \n");

		{
			MATRIXCH toLocalSpaceMatrix = dynPtr->OrientMat;
			TransposeMatrixCH(&toLocalSpaceMatrix);

			targetPos.vx -= dynPtr->Position.vx;
			targetPos.vy -= dynPtr->Position.vy;
			targetPos.vz -= dynPtr->Position.vz;
			RotateVector(&targetPos,&toLocalSpaceMatrix);
		}

		/* tracking movement */
		{
			int distanceToTarget = Magnitude(&targetPos);

		    if (dynPtr->IsInContactWithFloor)
	        {
				int offset;

				if (alienStatusPointer->CurveTimeOut<=0)
				{
					alienStatusPointer->CurveLength = distanceToTarget;
					alienStatusPointer->CurveRadius = ((FastRandom()&16383)-8192)*2;
					alienStatusPointer->CurveTimeOut= ONE_FIXED*3;
				}
				else alienStatusPointer->CurveTimeOut-=NormalFrameTime;

				offset =
					MUL_FIXED
					(
						alienStatusPointer->CurveRadius,
						GetCos((1024*(distanceToTarget)/alienStatusPointer->CurveLength)&4095)
					);

				dynPtr->LinVelocity.vx =
					WideMulNarrowDiv
					(
						alienStatusPointer->MaxSpeed,
						targetPos.vx,
						distanceToTarget
					)
					-WideMulNarrowDiv
					(
						offset,
						targetPos.vz,
						distanceToTarget
					);


				dynPtr->LinVelocity.vz =
					WideMulNarrowDiv
					(
						alienStatusPointer->MaxSpeed,
						targetPos.vz,
						distanceToTarget
					)+
					WideMulNarrowDiv
					(
						offset,
						targetPos.vx,
						distanceToTarget
					);
				if ((dynPtr->UseStandardGravity==0)&&(sbPtr->containingModule==playerPherModule)) {
					int dot;
					//VECTORCH velocityDirection=dynPtr->LinVelocity;
					VECTORCH velocityDirection;
					GetTargetingPointOfObject_Far(alienStatusPointer->Target, &velocityDirection);
					velocityDirection.vx -= dynPtr->Position.vx;
					velocityDirection.vy -= dynPtr->Position.vy;
					velocityDirection.vz -= dynPtr->Position.vz;

					Normalise(&velocityDirection);
					dot=DotProduct(&dynPtr->GravityDirection,&velocityDirection);
					if (dot<-60000)
				{
					/* patrick 29/7/97: I have added the extra condition of not being in the same module as
					the player, so that alien does not jump at entry-points */
					dynPtr->TimeNotInContactWithFloor = 0;
					dynPtr->UseStandardGravity=1;
					dynPtr->LinImpulse.vx -= MUL_FIXED(dynPtr->GravityDirection.vx,ALIEN_JUMPVELOCITY);
					dynPtr->LinImpulse.vy -= MUL_FIXED(dynPtr->GravityDirection.vy,ALIEN_JUMPVELOCITY);
					dynPtr->LinImpulse.vz -= MUL_FIXED(dynPtr->GravityDirection.vz,ALIEN_JUMPVELOCITY);
				}
				}
			 	RotateVector(&dynPtr->LinVelocity,&dynPtr->OrientMat);

				/* align to velocity */
				NPCOrientateToVector(sbPtr,&dynPtr->LinVelocity,NPC_TURNRATE,NULL);
			}
		}
	}
	else
	{
		/* use standard NPC direction finding... */
		VECTORCH velocityDirection = {0,0,0};

		//textprint("non curving alien \n");

		NPCGetMovementDirection(sbPtr, &velocityDirection, &targetPos,&alienStatusPointer->waypointManager);
		if (AlienIsEncouragedToCrawl()&&(alienStatusPointer->EnableWaypoints)) {
			if (AlienIsAbleToClimb(sbPtr)) {
				dynPtr->UseStandardGravity=0;
			} else {
				dynPtr->UseStandardGravity=1;
			}
		}
		NPCSetVelocity(sbPtr, &velocityDirection, alienStatusPointer->MaxSpeed);
		alienStatusPointer->CurveTimeOut=0; /* forces curve init next time curving is used */

		/* Consider ripping off the wall. */
		if ((dynPtr->UseStandardGravity==0)&&(sbPtr->containingModule==playerPherModule)) {
			int dot;

			dot=DotProduct(&dynPtr->GravityDirection,&velocityDirection);

			if (dot<-60000) {

				dynPtr->TimeNotInContactWithFloor = 0;
				dynPtr->UseStandardGravity=1;
				dynPtr->LinImpulse.vx -= MUL_FIXED(dynPtr->GravityDirection.vx,ALIEN_JUMPVELOCITY);
				dynPtr->LinImpulse.vy -= MUL_FIXED(dynPtr->GravityDirection.vy,ALIEN_JUMPVELOCITY);
				dynPtr->LinImpulse.vz -= MUL_FIXED(dynPtr->GravityDirection.vz,ALIEN_JUMPVELOCITY);
			}
		}
	}


	/* state change and sequence change tests must go here, because they test the approaching
	airduct flag, which is set during target aquisition */

	/* check if we should be crouched or standing up */
	{
		int redo=0;

		if(alienStatusPointer->IAmCrouched)
		{
			/* curently crouched */
			if((!approachingAirDuct)&&(!AlienShouldBeCrawling(sbPtr)))
			{
				/* should be running*/
				alienStatusPointer->IAmCrouched = 0;
				redo=1;
			}
		}
		else
		{
			/* currently standing */
			if((approachingAirDuct)||(AlienShouldBeCrawling(sbPtr)))
			{
				/* should be crawling */
				alienStatusPointer->IAmCrouched = 1;
				redo=1;
			}
		}

		if (redo) {
			StartAlienMovementSequence(sbPtr);
		}
	}

	/* Hang on, should we be doing this? */
	if (sbPtr->SBDamageBlock.IsOnFire==0) {
		if ((distanceToPlayer<30000)
			&&(sbPtr->DynPtr->OrientMat.mat22>=63000)
			&&(sbPtr->DynPtr->IsInContactWithFloor)
			) {

			/* 150% flamethrower 'range'. */
			if (TargetIsFiringFlamethrowerAtAlien(sbPtr)) {
				/* Pause and taunt. */
				if (StartAlienTaunt(sbPtr)) {
					/* My work is done. */
					return;
				}
			}
		}
	}

	/* should we change back to attack, maybe? */
	{

		if ((distanceToPlayer<=ALIEN_POUNCE_STARTMAXRANGE)
			&&(distanceToPlayer>=ALIEN_POUNCE_MINRANGE)) {
			/* Might want to pounce. */
			if ((alienStatusPointer->EnablePounce)||(Alien_Special_Pounce_Condition(sbPtr))) {
				if (StartAlienPounce(sbPtr)) {
					/* Success. */
					return;
				}
			}
		} else if (distanceToPlayer>ALIEN_POUNCE_STARTMAXRANGE) {
			if (alienStatusPointer->incidentFlag) {
				int prob;

				switch (alienStatusPointer->Type) {
					case AT_Standard:
					default:
						prob=ALIEN_JUMPINESS;
						break;
					case AT_Predalien:
						prob=PREDALIEN_JUMPINESS;
						break;
					case AT_Praetorian:
						prob=PRAETORIAN_JUMPINESS;
						break;
				}

				if ((FastRandom()&65535)<prob) {
					if (GoToJump(sbPtr)) {
						/* Boop! */
						return;
					}
				}
			}
		}

		if(distanceToPlayer<=ALIEN_ATTACKDISTANCE_MIN) {

			if (AlienIsAllowedToAttack(sbPtr)) {

				/* state and sequence change */
				alienStatusPointer->BehaviourState = ABS_Attack;
				alienStatusPointer->NearStateTimer=ALIEN_ATTACKTIME;
				/* Can alien stand up? */
				if(alienStatusPointer->IAmCrouched) {
					if (!AlienShouldBeCrawling(sbPtr)) {
						/* Better stand up now then. */
						alienStatusPointer->IAmCrouched = 0;
					}
				}
				/* Now, */

				StartAlienAttackSequence(sbPtr);

				/* this is because we have already set a velocity this frame */
				dynPtr->LinVelocity.vx = dynPtr->LinVelocity.vy = dynPtr->LinVelocity.vz = 0;
				return;
			}
		}
	}

	/* is player visible?: if not, go to timed wait... */
	if(!AlienIsAwareOfTarget(sbPtr))
	{
		alienStatusPointer->BehaviourState = ABS_Wait;
		alienStatusPointer->NearStateTimer = ALIEN_NEARWAITTIME;
		InitWaypointManager(&alienStatusPointer->waypointManager);
		if(alienStatusPointer->IAmCrouched) SetAlienShapeAnimSequence(sbPtr,HMSQT_AlienCrouch,(int)ACrSS_Standard,ONE_FIXED>>1);
		else SetAlienShapeAnimSequence(sbPtr,HMSQT_AlienStand,(int)ASSS_Standard,ONE_FIXED>>1);
		/* this is because we have already set a velocity this frame */
		dynPtr->LinVelocity.vx = dynPtr->LinVelocity.vy = dynPtr->LinVelocity.vz = 0;
		return;
	} else if (!AlienHasPathToTarget(sbPtr)) {
		/* Go to hunt. */
		alienStatusPointer->BehaviourState = ABS_Hunt;
		alienStatusPointer->NearStateTimer = ALIEN_NEARWAITTIME;
		InitWaypointManager(&alienStatusPointer->waypointManager);
	}

	// Modified 2026-11-11 for the AvP port (#109): resting after it was found stuck, or waiting for a re-plan's way, an
	// alien is held back from avoiding as well, so 1999's Avoidance can't carry it off from its target in that rest (in placed runs:
	// from 19 m out to 37 m). The game's own code still moves it, and the guide ends the rest early when it doesn't get on (THE REST, HELD
	// FROM AVOIDING, alien_ways_guide.h). Only with the alien ways on.
	// And it keeps clinging to what it's on then, as do an alien waiting for its next way and one handed over but not yet near its target, so
	// 1999's far branch above can't drop it off a wall or a ceiling (7 of 16 stuck aliens fell so). Only the game's
	// own curve at its target, near it and in clear sight, decides its gravity, as in 1999 (KeepsClinging, alien_ways_guide.h; added
	// 2026-11-11 for the AvP port, #109).
	if (!onAWay && AlienIsAbleToClimb(sbPtr) && AlienWays_KeepsClinging(sbPtr))
	{
		dynPtr->UseStandardGravity=0;
	}

	onAWay = onAWay || AlienWays_HoldsBackAvoiding(sbPtr);

	/* test here for impeding collisions, and not being able to reach target... */
	// Modified 2026-11-08 for the AvP port:
	//   on a frame its way steers it (onAWay), these tests still run, but they don't send the alien off to avoid anything. To climb, an alien on
	//   a way runs straight into the foot of a wall, and its body takes a few frames to turn onto it. These tests count that as being blocked,
	//   or as turning back, and would send it off for 2 s before it could climb: the films showed an alien 9 seconds in 10 in Avoidance. When
	//   one would have acted, the log says which (AlienWays_WouldHaveAvoided), so a film still shows whether it's real. An alien on a way that
	//   really can't get on is handed back by the alien ways' own rule (no headway for 1.5 s, then 3 s of the game's own steering), and these
	//   tests act again then. While on a way it also doesn't break a breakable thing it presses against, or give up its target for one; that's
	//   only with the alien ways on. In the other avoidance, switched off in this game (ALL_NEW_AVOIDANCE_ALIEN is 0), the test isn't called at all
	//   while on a way, so its counts would stand still till the alien is off it: harmless while it's off, and worth knowing if it's ever on.
	#if ALL_NEW_AVOIDANCE_ALIEN
	if (!onAWay)
	{
		if (New_NPC_IsObstructed(sbPtr,&alienStatusPointer->avoidanceManager)) {
			/* Go to all new avoidance. */
			alienStatusPointer->BehaviourState = ABS_Avoidance;
			alienStatusPointer->NearStateTimer = NPC_AVOIDTIME;
			InitWaypointManager(&alienStatusPointer->waypointManager);
			return;
		}
	}
	#else
	{
		STRATEGYBLOCK *destructableObject = NULL;
		NPC_OBSTRUCTIONREPORT obstruction;
		NPC_IsObstructed(sbPtr,&(alienStatusPointer->moveData),&obstruction,&destructableObject);
		if (onAWay)
		{
			if (obstruction.environment || obstruction.destructableObject)
			{
				AlienWays_WouldHaveAvoided(sbPtr, false);
			}
		}
		else if(obstruction.environment)
		{
			#if 1
			NPC_InitMovementData(&(alienStatusPointer->moveData));
			NPCGetAvoidanceDirection(sbPtr, &(alienStatusPointer->moveData.avoidanceDirn),&obstruction);
			alienStatusPointer->BehaviourState = ABS_Avoidance;
			alienStatusPointer->NearStateTimer = NPC_AVOIDTIME;
			return;
			#endif
		} else if(obstruction.destructableObject) {
			LOCALASSERT(destructableObject);
			CauseDamageToObject(destructableObject,&TemplateAmmo[AMMO_ALIEN_OBSTACLE_CLEAR].MaxDamage[AvP.Difficulty], ONE_FIXED,NULL);
		} else if ((obstruction.anySingleObstruction)&&(!obstruction.otherCharacter)) {
			/* Try for a nearer target? */
			alienStatusPointer->Target=NULL;
		}
	}

	{
		VECTORCH velocityDirection = dynPtr->LinVelocity;
		Normalise(&velocityDirection);

		if (onAWay && NPC_CannotReachTarget(&(alienStatusPointer->moveData), &targetPos, &velocityDirection))
		{
			AlienWays_WouldHaveAvoided(sbPtr, true);
		}
		else if(!onAWay && NPC_CannotReachTarget(&(alienStatusPointer->moveData), &targetPos, &velocityDirection))
		{
			/* go to avoidance */
			NPC_OBSTRUCTIONREPORT obstruction = {1,0,0};
			NPC_InitMovementData(&(alienStatusPointer->moveData));
			NPCGetAvoidanceDirection(sbPtr, &(alienStatusPointer->moveData.avoidanceDirn),&obstruction);
			alienStatusPointer->BehaviourState = ABS_Avoidance;
			alienStatusPointer->NearStateTimer = NPC_AVOIDTIME;
			/* no sequence change required */
			return;
		}
	}
	#endif

	/* still here?... make some noise */
	if ((FastRandom()&127)<20) {
		DoAlienAIRandomHiss(sbPtr);
	}
}

// AlienNearState_Attack: Runs a drawn alien that is attacking: it hunts if it has no target; it turns to face the target; when the target is out of reach it goes back to approaching, and so it does when it has been hurt so that it must fall over; each time the attack animation sets a damage flag the target is hurt (AlienNearDamageShell); and at the end of the attack it goes back to approaching if the target has moved out of range.
static void AlienNearState_Attack(STRATEGYBLOCK *sbPtr)
{
	ALIEN_STATUS_BLOCK *alienStatusPointer;
	DYNAMICSBLOCK *dynPtr;

	LOCALASSERT(sbPtr);
	alienStatusPointer=(ALIEN_STATUS_BLOCK *)(sbPtr->SBdataptr);
	dynPtr = sbPtr->DynPtr;
	LOCALASSERT(alienStatusPointer);
	LOCALASSERT(dynPtr);

	/* The following should be #if 0, but I'll not check that in until the player is unclimbable. */
	#if 1
	/* don't climb on walls, etc */
	dynPtr->UseStandardGravity=1;
	#endif
	/* Nowadays, other things can be stuck to walls... sigh. */

	if (alienStatusPointer->Target==NULL) {
		/* Attack what? */
		alienStatusPointer->BehaviourState = ABS_Hunt;
		alienStatusPointer->NearStateTimer = ALIEN_NEARWAITTIME;
		InitWaypointManager(&alienStatusPointer->waypointManager);
		return;
	}

	/* patrick 13/6/97: a little addition:
	Orientate towards player, just to make sure we're facing */
	if (dynPtr->UseStandardGravity) {
		VECTORCH orientationDirn;
		int i;
		orientationDirn.vx = alienStatusPointer->Target->DynPtr->Position.vx - sbPtr->DynPtr->Position.vx;
		orientationDirn.vy = 0;
		orientationDirn.vz = alienStatusPointer->Target->DynPtr->Position.vz - sbPtr->DynPtr->Position.vz;
		i = NPCOrientateToVector(sbPtr, &orientationDirn,NPC_TURNRATE,NULL);
	} else {
		/* Replace this! */
		VECTORCH orientationDirn;
		int i,dot;
		orientationDirn.vx = alienStatusPointer->Target->DynPtr->Position.vx - sbPtr->DynPtr->Position.vx;
		orientationDirn.vy = alienStatusPointer->Target->DynPtr->Position.vy - sbPtr->DynPtr->Position.vy;
		orientationDirn.vz = alienStatusPointer->Target->DynPtr->Position.vz - sbPtr->DynPtr->Position.vz;

		dot = -(DotProduct(&dynPtr->GravityDirection,&orientationDirn));
		/* Hold that thought. */
		orientationDirn.vx -= MUL_FIXED(dot,dynPtr->GravityDirection.vx);
		orientationDirn.vy -= MUL_FIXED(dot,dynPtr->GravityDirection.vy);
		orientationDirn.vz -= MUL_FIXED(dot,dynPtr->GravityDirection.vz);

		#if 0
		{
			VECTORCH point;
			/* Wacky test. */
			GetTargetingPointOfObject_Far(sbPtr,&point);
			Normalise(&orientationDirn);
			MakeParticle(&point,&orientationDirn,PARTICLE_PREDATOR_BLOOD);

		}
		#endif

		i = NPCOrientateToVector(sbPtr, &orientationDirn,NPC_TURNRATE,NULL);
	}

	/* change back to approach?: don't need to directly test if we should go to wander, as
	approach state will do this... */
	{
		int distanceToPlayer = VectorDistance(&(dynPtr->Position),&(alienStatusPointer->Target->DynPtr->Position));
		if((distanceToPlayer>ALIEN_ATTACKDISTANCE_MAX))
		{
			NPC_InitMovementData(&(alienStatusPointer->moveData));
			alienStatusPointer->BehaviourState = ABS_Approach;

			StartAlienMovementSequence(sbPtr);
			InitWaypointManager(&alienStatusPointer->waypointManager);

			alienStatusPointer->NearStateTimer = 0;
			alienStatusPointer->CurveTimeOut = 0;
			return;
		}
	}

	/* Fall over check? */

	if(!(alienStatusPointer->IAmCrouched)) {
		if (AlienShouldBeCrawling(sbPtr)) {
			/* Something has changed.  Fall over. */

			/* That implies going back to approach, btw. */
			NPC_InitMovementData(&(alienStatusPointer->moveData));
			alienStatusPointer->BehaviourState = ABS_Approach;

			StartAlienMovementSequence(sbPtr);
			InitWaypointManager(&alienStatusPointer->waypointManager);

			alienStatusPointer->NearStateTimer = 0;
			alienStatusPointer->CurveTimeOut = 0;
			return;
		}
	}

	/* alien can inflict nastiness on the target */
	alienStatusPointer->NearStateTimer-=NormalFrameTime;

	AlienNearDamageShell(sbPtr);

	if (alienStatusPointer->HModelController.keyframe_flags&1) {

		/* Retest for moving closer? */
		int distanceToPlayer = VectorDistance(&(dynPtr->Position),&(alienStatusPointer->Target->DynPtr->Position));
		if((distanceToPlayer>ALIEN_ATTACKDISTANCE_MIN))
		{
			NPC_InitMovementData(&(alienStatusPointer->moveData));
			alienStatusPointer->BehaviourState = ABS_Approach;

			StartAlienMovementSequence(sbPtr);
			InitWaypointManager(&alienStatusPointer->waypointManager);

			alienStatusPointer->NearStateTimer = 0;
			alienStatusPointer->CurveTimeOut = 0;
			return;
		}

		StartAlienAttackSequence(sbPtr);
		alienStatusPointer->NearStateTimer = ALIEN_ATTACKTIME;
		/* Shrug. */
	}

	if ((FastRandom()&127)<20) {
		DoAlienAIRandomHiss(sbPtr);
	}

}


// AlienNearState_Wander: Runs a drawn alien that is wandering: it crouches or stands up as its position says; if it is aware of its target it hunts, and if it should attack the player it approaches; it picks a place to go (NPC_FindAIWanderTarget) and waits if there is none; it moves along the waypoints or the way to that place; and it goes to avoidance when it is blocked or cannot reach its target, damaging a destructible object in its way.
static void AlienNearState_Wander(STRATEGYBLOCK *sbPtr)
{
	ALIEN_STATUS_BLOCK *alienStatusPointer;
	DYNAMICSBLOCK *dynPtr;
	VECTORCH velocityDirection = {0,0,0};

	LOCALASSERT(sbPtr);
	alienStatusPointer=(ALIEN_STATUS_BLOCK *)(sbPtr->SBdataptr);
	dynPtr = sbPtr->DynPtr;
	LOCALASSERT(alienStatusPointer);
	LOCALASSERT(dynPtr);

	/* don't climb on walls, etc */
	dynPtr->UseStandardGravity=1;

	/* check if we should be crouched or standing up */
	// Modified 2026-11-08 for the AvP port:
	//   until now nothing was here, and a wandering alien never changed whether it was crouched. Now it does as a hunting one does
	//   (AlienNearState_Hunt): it crawls when AlienShouldBeCrawling says so, which it does for an alien on its way across the walls and
	//   ceilings (alien_ways.h), as well as for the reasons it always had (not upright, in an air duct, too wounded to stand, told to
	//   crawl, or a praetorian that prefers to), and it stands up again when that stops.
	//   So an alien on a way crawls in every state that steers it, rather than climbing the walls upright. Wandering has no air duct to
	//   head for, so that's all it asks.
	//   Modified 2026-11-11 for the AvP port (#109; the floor-is-lava plan, F4): only for a standard alien
	//   on a way, or clinging between ways (KeepsClinging, alien_ways.h). Wander runs for every kind of alien, and the plan is
	//   standard aliens only (predaliens keep today's paths); and an alien off the ways is left as it was in 1999, since
	//   those older reasons would otherwise change the game for every alien, ways or no ways. Its last Steer says whether it's on a way
	//   (AlienWays_Following), as this comes before Wander asks for its way this frame. It used to be only "the ways switched on", which
	//   after the flip would have been every alien of every kind.
	if (alienStatusPointer->Type == AT_Standard && (AlienWays_Following(sbPtr) || AlienWays_KeepsClinging(sbPtr)))
	{
		int redo=0;

		if(alienStatusPointer->IAmCrouched)
		{
			/* curently crouched: should it be running? */
			if(!AlienShouldBeCrawling(sbPtr))
			{
				alienStatusPointer->IAmCrouched = 0;
				redo=1;
			}
		}
		else
		{
			/* currently standing: should it be crawling? */
			if(AlienShouldBeCrawling(sbPtr))
			{
				alienStatusPointer->IAmCrouched = 1;
				redo=1;
			}
		}

		if (redo) {
			StartAlienMovementSequence(sbPtr);
		}
	}

	/* Update sequence! */
	AlienHandleMovingAnimation(sbPtr);

	/* Do something else? */

	#if 0
	if (alienStatusPointer->Mission==AM_GlobalHunt) {

		alienStatusPointer->BehaviourState = ABS_Hunt;
		alienStatusPointer->NearStateTimer = 0;
		InitWaypointManager(&alienStatusPointer->waypointManager);
		/* no sequence change required */
		return;

	}
	#endif

	// Modified 2026-11-08 for the AvP port: the target this frame's way heads for, when the alien knows where its target is.
	// See below, where it's kept, and the call to AlienWays_Steer that it's given to.
	STRATEGYBLOCK *huntedTarget = 0;

	/* should we change to approach state? */
	if(AlienHasPathToTarget(sbPtr))
	{
		/* doesn't require a sequence change */
		NPC_InitMovementData(&(alienStatusPointer->moveData));
		alienStatusPointer->BehaviourState = ABS_Approach;
		alienStatusPointer->CurveTimeOut = 0;
		InitWaypointManager(&alienStatusPointer->waypointManager);
		if (alienStatusPointer->Target->I_SBtype==I_BehaviourMarine) {
			WarnMarineOfAttack(alienStatusPointer->Target,sbPtr);
		}
		return;
	} else if (AlienIsAwareOfTarget(sbPtr)) {
		/* Go to hunt. */
		alienStatusPointer->BehaviourState = ABS_Hunt;
		alienStatusPointer->NearStateTimer = ALIEN_NEARWAITTIME;
		InitWaypointManager(&alienStatusPointer->waypointManager);
		AlienWays_WatchNote(sbPtr, "Wander knows of its target, so it goes back to Hunt");

		// Modified 2026-11-08 for the AvP port:
		//   the target is kept here, before it's let go just below, so that this frame's way heads where Hunt's does. The 1999 code
		//   sends an alien that knows where its target is back and forth between Hunt and Wander, one frame each, and Hunt's way is given
		//   the target (AlienNearState_Hunt). Without this, the two frames asked for different places, the target and the wander point,
		//   and the way changed its mind every frame, so hunting aliens never got anywhere (seen in a 5-alien film).
		//   It's only used during this frame: the game checks each frame, before any state runs, that an alien's target is still the
		//   same live thing (Validate_Target in bh_alien.cpp), and AlienIsAwareOfTarget is never true of no target at all.
		huntedTarget = alienStatusPointer->Target;
	}

	/* Try to reaquire target? */
	alienStatusPointer->Target=NULL;

	/* wander target aquisition: if no target, or moved module */
	LOCALASSERT(sbPtr->containingModule);
	if(alienStatusPointer->wanderData.currentModule==NPC_NOWANDERMODULE)
	{
		NPC_InitMovementData(&(alienStatusPointer->moveData));
		NPC_FindAIWanderTarget(sbPtr,&(alienStatusPointer->wanderData),&(alienStatusPointer->moveData),1);
	}
	else if(alienStatusPointer->wanderData.currentModule!=sbPtr->containingModule->m_aimodule->m_index)
	{
		NPC_FindAIWanderTarget(sbPtr,&(alienStatusPointer->wanderData),&(alienStatusPointer->moveData),1);
	}

	/* if we still haven't got one, go to wait */
	if(alienStatusPointer->wanderData.currentModule==NPC_NOWANDERMODULE)
	{
		alienStatusPointer->BehaviourState = ABS_Wait;
		alienStatusPointer->NearStateTimer = ALIEN_NEARWAITTIME;
		if(alienStatusPointer->IAmCrouched) SetAlienShapeAnimSequence(sbPtr,HMSQT_AlienCrouch,(int)ACrSS_Standard,ONE_FIXED>>1);
		else SetAlienShapeAnimSequence(sbPtr,HMSQT_AlienStand,(int)ASSS_Standard,ONE_FIXED>>1);
	}

	/* ok: should have a current target at this stage... */
	// Modified 2026-11-08 for the AvP port:
	//   a standard alien that can climb, and is further from its wander point than it attacks from, follows its way across the walls and
	//   ceilings to that point, when the alien ways map has one for it, as one coming for its target does (AlienNearState_Approach). The
	//   point is the way into a module next to this one, picked above, so the way changes only how it gets there, never where. Without a
	//   way, without a point, or within that distance of it, it's steered as it always was. Either way the direction goes through the same
	//   checks below. On a way it crawls: see the start of this state.
	// Modified again, 2026-11-08: an alien that knows where its target is, and is going back to Hunt (above), gives its way that target,
	//   as Hunt does, so its way heads for the target itself when the target's module can be seen from the alien's, and for the wander
	//   point otherwise, the same in both of its frames. Any other wandering alien has let its target go, and gives none.
	if ((alienStatusPointer->Type == AT_Standard) && AlienIsAbleToClimb(sbPtr)
		&& (alienStatusPointer->wanderData.currentModule != NPC_NOWANDERMODULE)
		&& (VectorDistance(&(dynPtr->Position), &(alienStatusPointer->wanderData.worldPosition)) > ALIEN_ATTACKDISTANCE_MIN)
		&& AlienWays_Steer(sbPtr, huntedTarget, &(alienStatusPointer->wanderData.worldPosition), &velocityDirection))
	{
		/* Stick to whatever it's touching, and go along it towards the way's next point */
		dynPtr->UseStandardGravity=0;
	}
	else
	{
		NPCGetMovementDirection(sbPtr, &velocityDirection, &(alienStatusPointer->wanderData.worldPosition),&alienStatusPointer->waypointManager);
	}
	NPCSetVelocity(sbPtr, &velocityDirection, alienStatusPointer->MaxSpeed);

	// As in Approach: a climbing alien the alien ways have keeps clinging when no way steers it, so Wander's "don't climb on walls" above
	// can't drop it off a wall or a ceiling in its rest (KeepsClinging; S4; added 2026-11-11, #109)
	if (!AlienWays_GuidedThisFrame(sbPtr) && AlienIsAbleToClimb(sbPtr) && AlienWays_KeepsClinging(sbPtr))
	{
		dynPtr->UseStandardGravity=0;
	}

	bool const onAWay = AlienWays_GuidedThisFrame(sbPtr) || AlienWays_HoldsBackAvoiding(sbPtr);   // its way steers it this frame, or it rests after a stuck (Wander; modified 2026-11-11, #109): the way's branch above ran, and never with the switch off

	/* test here for impeding collisions, and not being able to reach target... */
	// Modified 2026-11-08 for the AvP port:
	//   in Wander, as in Approach: on a frame its way steers it (onAWay), these tests still run, but they don't send the alien off to avoid
	//   anything, because running into a wall's foot is how it climbs onto it. When one would have, the log says which
	//   (AlienWays_WouldHaveAvoided). The alien ways' own rule hands back an alien that really can't get on (no headway for 1.5 s), and
	//   these tests act again then. Bumping into another alien is held back the same way. A breakable thing is still broken.
	#if ALL_NEW_AVOIDANCE_ALIEN
	if (!onAWay)   // Wander
	{
		if (New_NPC_IsObstructed(sbPtr,&alienStatusPointer->avoidanceManager)) {
			/* Go to all new avoidance. */
			alienStatusPointer->BehaviourState = ABS_Avoidance;
			alienStatusPointer->NearStateTimer = NPC_AVOIDTIME;
			InitWaypointManager(&alienStatusPointer->waypointManager);
			return;
		}
	}
	#else
	{
		STRATEGYBLOCK *destructableObject = NULL;
		NPC_OBSTRUCTIONREPORT obstruction;
		NPC_IsObstructed(sbPtr,&(alienStatusPointer->moveData),&obstruction,&destructableObject);
		if (onAWay && ((obstruction.environment)||(obstruction.otherCharacter)))   // Wander
		{
			AlienWays_WouldHaveAvoided(sbPtr, false);
		}
		else if((obstruction.environment)||(obstruction.otherCharacter))
		{
			#if 1
			/* go to avoidance */
			NPC_InitMovementData(&(alienStatusPointer->moveData));
			NPCGetAvoidanceDirection(sbPtr, &(alienStatusPointer->moveData.avoidanceDirn),&obstruction);
			alienStatusPointer->BehaviourState = ABS_Avoidance;
			alienStatusPointer->NearStateTimer = NPC_AVOIDTIME;
			/* no sequence change required */
			return;
			#endif
		}
		if(obstruction.destructableObject)
		{
			LOCALASSERT(destructableObject);
			CauseDamageToObject(destructableObject,&TemplateAmmo[AMMO_ALIEN_OBSTACLE_CLEAR].MaxDamage[AvP.Difficulty], ONE_FIXED,NULL);
		}
	}

	if (onAWay && NPC_CannotReachTarget(&(alienStatusPointer->moveData), &(alienStatusPointer->wanderData.worldPosition), &velocityDirection))   // Wander
	{
		AlienWays_WouldHaveAvoided(sbPtr, true);
	}
	else if(!onAWay && NPC_CannotReachTarget(&(alienStatusPointer->moveData), &(alienStatusPointer->wanderData.worldPosition), &velocityDirection))
	{
		/* go to avoidance */
		NPC_OBSTRUCTIONREPORT obstruction = {1,0,0};
		NPC_InitMovementData(&(alienStatusPointer->moveData));
		NPCGetAvoidanceDirection(sbPtr, &(alienStatusPointer->moveData.avoidanceDirn),&obstruction);
		alienStatusPointer->BehaviourState = ABS_Avoidance;
		alienStatusPointer->NearStateTimer = NPC_AVOIDTIME;
		/* no sequence change required */
		return;
	}
	#endif
}

// AlienNearState_Wait: Runs a drawn alien that is waiting: if it should attack the target it approaches; if it is aware of it, it hunts; when its wait (NearStateTimer) runs out it wanders.
static void AlienNearState_Wait(STRATEGYBLOCK *sbPtr)
{
	/* wait until near state timer runs out, then wander:
	alternatively, if we can attack the player, go straight to approach */
	ALIEN_STATUS_BLOCK *alienStatusPointer;
	DYNAMICSBLOCK *dynPtr;

	LOCALASSERT(sbPtr);
	alienStatusPointer=(ALIEN_STATUS_BLOCK *)(sbPtr->SBdataptr);
	dynPtr = sbPtr->DynPtr;
	LOCALASSERT(alienStatusPointer);
	LOCALASSERT(dynPtr);

	/* do climb on walls, etc */
	if (AlienIsAbleToClimb(sbPtr)) {
		dynPtr->UseStandardGravity=0;
	} else {
		dynPtr->UseStandardGravity=1;
	}

	AlienHandleStandingAnimation(sbPtr);

	/* test for attack */
	if(AlienHasPathToTarget(sbPtr))
	{
		NPC_InitMovementData(&(alienStatusPointer->moveData));
		alienStatusPointer->BehaviourState = ABS_Approach;
		InitWaypointManager(&alienStatusPointer->waypointManager);

		StartAlienMovementSequence(sbPtr);

		alienStatusPointer->CurveTimeOut = 0;
		alienStatusPointer->NearStateTimer = 0;
		if (alienStatusPointer->Target->I_SBtype==I_BehaviourMarine) {
			WarnMarineOfAttack(alienStatusPointer->Target,sbPtr);
		}
		return;
	} else if (AlienIsAwareOfTarget(sbPtr)) {
		/* Go to hunt. */
		alienStatusPointer->BehaviourState = ABS_Hunt;
		alienStatusPointer->NearStateTimer = ALIEN_NEARWAITTIME;
		InitWaypointManager(&alienStatusPointer->waypointManager);
	}

	/* still waiting: decrement timer */
	alienStatusPointer->NearStateTimer-=NormalFrameTime;

	if(alienStatusPointer->NearStateTimer<=0)
	{
		/* waiting has expired: go to wander */
		NPC_InitMovementData(&(alienStatusPointer->moveData));
		NPC_InitWanderData(&(alienStatusPointer->wanderData));
		alienStatusPointer->BehaviourState = ABS_Wander;
		InitWaypointManager(&alienStatusPointer->waypointManager);

		StartAlienMovementSequence(sbPtr);

		alienStatusPointer->NearStateTimer = 0;
	}
}

// AlienNearState_Avoidance: Runs a drawn alien that is getting round something that blocked it (the avoidance kernel, AllNewAvoidanceKernel): it moves in the direction found, and when the avoiding is over it goes back to approaching, or to hunting if it is aware of the target and has not got to approach, or to wandering.
static void AlienNearState_Avoidance(STRATEGYBLOCK *sbPtr)
{
	int terminateState = 0;
	ALIEN_STATUS_BLOCK *alienStatusPointer;

	LOCALASSERT(sbPtr);
	alienStatusPointer = (ALIEN_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(alienStatusPointer);

	#if ALL_NEW_AVOIDANCE_ALIEN
	/* New avoidance kernel. */

	/* Update sequence! */
	AlienHandleMovingAnimation(sbPtr);

	NPCSetVelocity(sbPtr, &(alienStatusPointer->avoidanceManager.avoidanceDirection), (alienStatusPointer->MaxSpeed));
	/* Velocity CANNOT be zero, unless deliberately so! */
	{
		AVOIDANCE_RETURN_CONDITION rc;

		rc=AllNewAvoidanceKernel(sbPtr,&alienStatusPointer->avoidanceManager);

		if (rc!=AvRC_Avoidance) {
			terminateState=1;
		}
	}
	#else
	/* set velocity */
	LOCALASSERT((alienStatusPointer->moveData.avoidanceDirn.vx!=0)||
				(alienStatusPointer->moveData.avoidanceDirn.vy!=0)||
				(alienStatusPointer->moveData.avoidanceDirn.vz!=0));

	NPCSetVelocity(sbPtr, &(alienStatusPointer->moveData.avoidanceDirn), (alienStatusPointer->MaxSpeed));

	/* Update sequence! */
	AlienHandleMovingAnimation(sbPtr);

	/* next, decrement state timer */
	alienStatusPointer->NearStateTimer -= NormalFrameTime;
	if(alienStatusPointer->NearStateTimer <= 0) terminateState = 1;
	/* and check for an impeding collision */
	{
		STRATEGYBLOCK *destructableObject;
		NPC_OBSTRUCTIONREPORT obstruction;
		NPC_IsObstructed(sbPtr,&(alienStatusPointer->moveData),&obstruction,&destructableObject);
		if(obstruction.anySingleObstruction)
		{
			/* return to approach */
			terminateState = 1;
		}
	}
	#endif

	if(terminateState)
	{
		if(AlienHasPathToTarget(sbPtr))
		{
			/* switch to approach */
			NPC_InitMovementData(&(alienStatusPointer->moveData));
			alienStatusPointer->BehaviourState = ABS_Approach;
			InitWaypointManager(&alienStatusPointer->waypointManager);
			alienStatusPointer->NearStateTimer = 0;
			if (alienStatusPointer->Target->I_SBtype==I_BehaviourMarine) {
				WarnMarineOfAttack(alienStatusPointer->Target,sbPtr);
			}
			/* no sequence change required */
		} else if (AlienIsAwareOfTarget(sbPtr)) {
			/* Go to hunt. */
			alienStatusPointer->BehaviourState = ABS_Hunt;
			InitWaypointManager(&alienStatusPointer->waypointManager);
			alienStatusPointer->NearStateTimer = ALIEN_NEARWAITTIME;
		}
		else
		{
			/* switch to wander */
			NPC_InitMovementData(&(alienStatusPointer->moveData));
			NPC_InitWanderData(&(alienStatusPointer->wanderData));
			alienStatusPointer->BehaviourState = ABS_Wander;
			alienStatusPointer->NearStateTimer = 0;
			InitWaypointManager(&alienStatusPointer->waypointManager);
			/* no sequence change required */
		}
	}
}

// AlienNearState_Retreat: Runs a drawn alien that is retreating: it approaches again as soon as it is aware of its target; otherwise it picks a module to retreat to (NearNPC_GetTargetAIModuleForRetreat), moves there, and goes to avoidance when it is blocked or cannot reach it, damaging a destructible object in its way.
static void AlienNearState_Retreat(STRATEGYBLOCK *sbPtr)
{
	ALIEN_STATUS_BLOCK *alienStatusPointer;
	DYNAMICSBLOCK *dynPtr;
	VECTORCH velocityDirection = {0,0,0};

	LOCALASSERT(sbPtr);
	alienStatusPointer=(ALIEN_STATUS_BLOCK *)(sbPtr->SBdataptr);
	dynPtr = sbPtr->DynPtr;
	LOCALASSERT(alienStatusPointer);
	LOCALASSERT(dynPtr);

	/* don't climb on walls, etc */
	dynPtr->UseStandardGravity=1;

	/* check if we should be crouched or standing up */

	/* Update sequence! */
	AlienHandleMovingAnimation(sbPtr);

	/* should we change to approach state? */
	if(AlienIsAwareOfTarget(sbPtr))
	{
		/* doesn't require a sequence change */
		NPC_InitMovementData(&(alienStatusPointer->moveData));
		alienStatusPointer->BehaviourState = ABS_Approach;
		InitWaypointManager(&alienStatusPointer->waypointManager);
		alienStatusPointer->CurveTimeOut = 0;
		if (alienStatusPointer->Target->I_SBtype==I_BehaviourMarine) {
			WarnMarineOfAttack(alienStatusPointer->Target,sbPtr);
		}
		/* Bloodthirsty, these aliens... */
		return;
	}

	/* Retreat target aquisition. */
	{
		AIMODULE *targetModule;
		FARENTRYPOINT *thisEp = (FARENTRYPOINT *)0;

		targetModule = NearNPC_GetTargetAIModuleForRetreat(sbPtr, &(alienStatusPointer->moveData));

		if (targetModule) {
			//textprint("Target module is %s\n",targetModule->name);
//			textprint("Target AI module found, %x.\n",(int)targetModule);
		} else {
//			textprint("Target module is NULL!\n");
		}

		if ((targetModule==sbPtr->containingModule->m_aimodule)
			|| (targetModule==NULL)) {
			/* Hey, it'll drop through. */
			alienStatusPointer->BehaviourState = ABS_Hunt;
			alienStatusPointer->CurveTimeOut = 0;
			InitWaypointManager(&alienStatusPointer->waypointManager);
			return;
		}

		GLOBALASSERT(targetModule);

		thisEp=GetAIModuleEP(targetModule,sbPtr->containingModule->m_aimodule);
		if (!thisEp) {
			//LOGDXFMT(("This assert is a busted adjacency!\nNo EP between %s and %s.",targetModule->name,sbPtr->containingModule->name));
			LOGDXFMT(("This assert is a busted adjacency!"));
			GLOBALASSERT(thisEp);
		}
		/* If that fired, there's a farped adjacency. */

		alienStatusPointer->wanderData.worldPosition=thisEp->position;
		alienStatusPointer->wanderData.worldPosition.vx+=targetModule->m_world.vx;
		alienStatusPointer->wanderData.worldPosition.vy+=targetModule->m_world.vy;
		alienStatusPointer->wanderData.worldPosition.vz+=targetModule->m_world.vz;

	}

	/* ok: should have a current target at this stage... */
	NPCGetMovementDirection(sbPtr, &velocityDirection, &(alienStatusPointer->wanderData.worldPosition),&alienStatusPointer->waypointManager);
	NPCSetVelocity(sbPtr, &velocityDirection, alienStatusPointer->MaxSpeed);

	/* test here for impeding collisions, and not being able to reach target... */
	#if ALL_NEW_AVOIDANCE_ALIEN
	{
		if (New_NPC_IsObstructed(sbPtr,&alienStatusPointer->avoidanceManager)) {
			/* Go to all new avoidance. */
			alienStatusPointer->BehaviourState = ABS_Avoidance;
			alienStatusPointer->NearStateTimer = NPC_AVOIDTIME;
			InitWaypointManager(&alienStatusPointer->waypointManager);
			return;
		}
	}
	#else
	{
		STRATEGYBLOCK *destructableObject = NULL;
		NPC_OBSTRUCTIONREPORT obstruction;
		NPC_IsObstructed(sbPtr,&(alienStatusPointer->moveData),&obstruction,&destructableObject);
		if((obstruction.environment)||(obstruction.otherCharacter))
		{
			#if 1
			/* go to avoidance */
			NPC_InitMovementData(&(alienStatusPointer->moveData));
			NPCGetAvoidanceDirection(sbPtr, &(alienStatusPointer->moveData.avoidanceDirn),&obstruction);
			alienStatusPointer->BehaviourState = ABS_Avoidance;
			alienStatusPointer->NearStateTimer = NPC_AVOIDTIME;
			/* no sequence change required */
			return;
			#endif
		}
		if(obstruction.destructableObject)
		{
			LOCALASSERT(destructableObject);
			CauseDamageToObject(destructableObject,&TemplateAmmo[AMMO_ALIEN_OBSTACLE_CLEAR].MaxDamage[AvP.Difficulty], ONE_FIXED,NULL);
		}
	}

	if(NPC_CannotReachTarget(&(alienStatusPointer->moveData), &(alienStatusPointer->wanderData.worldPosition), &velocityDirection))
	{
		/* go to avoidance */
		NPC_OBSTRUCTIONREPORT obstruction = {1,0,0};
		NPC_InitMovementData(&(alienStatusPointer->moveData));
		NPCGetAvoidanceDirection(sbPtr, &(alienStatusPointer->moveData.avoidanceDirn),&obstruction);
		alienStatusPointer->BehaviourState = ABS_Avoidance;
		alienStatusPointer->NearStateTimer = NPC_AVOIDTIME;
		/* no sequence change required */
		return;
	}
	#endif
}

// AlienNearState_Hunt: Runs a drawn alien that is hunting a target out of sight: it crouches or stands up as its position says, approaches as soon as it should attack the target, otherwise it picks the module to hunt in (a target module from the smell, or the wander if there is none), walks to it along the waypoints or the standard direction finding, and goes to avoidance when it is blocked or cannot reach it.
static void AlienNearState_Hunt(STRATEGYBLOCK *sbPtr)
{
	ALIEN_STATUS_BLOCK *alienStatusPointer;
	DYNAMICSBLOCK *dynPtr;
	int approachingAirDuct = 0;
	VECTORCH velocityDirection = {0,0,0};

	LOCALASSERT(sbPtr);
	alienStatusPointer=(ALIEN_STATUS_BLOCK *)(sbPtr->SBdataptr);
	dynPtr = sbPtr->DynPtr;
	LOCALASSERT(alienStatusPointer);
	LOCALASSERT(dynPtr);

	/* don't climb on walls, etc */
	dynPtr->UseStandardGravity=1;

	/* check if we should be crouched or standing up */

	{
		int redo=0;

		if(alienStatusPointer->IAmCrouched)
		{
			/* curently crouched */
			if((!approachingAirDuct)&&(!AlienShouldBeCrawling(sbPtr)))
			{
				/* should be running*/
				alienStatusPointer->IAmCrouched = 0;
				redo=1;
			}
		}
		else
		{
			/* currently standing */
			if((approachingAirDuct)||(AlienShouldBeCrawling(sbPtr)))
			{
				/* should be crawling */
				alienStatusPointer->IAmCrouched = 1;
				redo=1;
			}
		}

		if (redo) {
			StartAlienMovementSequence(sbPtr);
		}
	}

	AlienHandleMovingAnimation(sbPtr);

	if (alienStatusPointer->IAmCrouched) {
		/* Are we climbing? */
		if (AlienIsAbleToClimb(sbPtr)) {
			dynPtr->UseStandardGravity=0;
		} else {
			dynPtr->UseStandardGravity=1;
		}
	} else {
		dynPtr->UseStandardGravity=1;
	}

	/* should we change to approach state? */
	if(AlienHasPathToTarget(sbPtr))
	{
		/* doesn't require a sequence change */
		NPC_InitMovementData(&(alienStatusPointer->moveData));
		alienStatusPointer->BehaviourState = ABS_Approach;
		InitWaypointManager(&alienStatusPointer->waypointManager);
		alienStatusPointer->CurveTimeOut = 0;
		if (alienStatusPointer->Target->I_SBtype==I_BehaviourMarine) {
			WarnMarineOfAttack(alienStatusPointer->Target,sbPtr);
		}
		/* Bloodthirsty, these aliens... */
		return;
	}

	/* Hunting target aquisition. */
	if (sbPtr->containingModule!=alienStatusPointer->my_containing_module) {
		alienStatusPointer->huntingModule=NULL;
	}
	/* Check again. */
	if (alienStatusPointer->huntingModule!=NULL) {
		FARENTRYPOINT *thisEp = (FARENTRYPOINT *)0;

		thisEp=GetAIModuleEP(alienStatusPointer->huntingModule,sbPtr->containingModule->m_aimodule);
		if (!thisEp) {
			alienStatusPointer->huntingModule=NULL;
		}
	}

	if (alienStatusPointer->huntingModule==NULL) {
		AIMODULE *targetModule;

		targetModule = FarNPC_GetTargetAIModuleForGlobalHunt(sbPtr);

		if (targetModule) {
			//textprint("Target module is %s\n",targetModule->name);
//			textprint("Target AI module for hunt found, %x.\n",(int)targetModule);
		} else {
//			textprint("Target module is NULL!\n");
		}

		if (targetModule==NULL) {
			/* Better have a handler for this. */
			#if 0
			alienStatusPointer->BehaviourState = ABS_Dormant;
			alienStatusPointer->CurveTimeOut = 0;
			if (HModelSequence_Exists(&alienStatusPointer->HModelController,HMSQT_AlienStand,ASSS_Dormant)) {
				SetAlienShapeAnimSequence_Core(sbPtr,HMSQT_AlienStand,ASSS_Dormant,-1,ONE_FIXED);
			} else {
				SetAlienShapeAnimSequence_Core(sbPtr,HMSQT_AlienStand,ASSS_Standard,ONE_FIXED,(ONE_FIXED>>2));
			}
			#else
			alienStatusPointer->BehaviourState = ABS_Wander;
			alienStatusPointer->CurveTimeOut = 0;
			#endif
			// Modified 2026-11-08 for the AvP port: the watch on one alien says which way Hunt left (-alienwayswatch, alien_ways.h)
			AlienWays_WatchNote(sbPtr, "Hunt found no next module by the marine scent, so it goes to Wander");
			HudsonLanes_HuntWent(sbPtr, kHudsonHuntWander);   // the lane probe is told which way Hunt went (only tells; 2026-11-21)
			return;
		}

		if (targetModule==sbPtr->containingModule->m_aimodule) {
			/* We should have arrived - get a new target? */
			if (alienStatusPointer->Target==NULL) {
				/* Oops - nobody about. */
				NPC_InitMovementData(&(alienStatusPointer->moveData));
				NPC_InitWanderData(&(alienStatusPointer->wanderData));
				alienStatusPointer->BehaviourState = ABS_Wander;
				alienStatusPointer->CurveTimeOut = 0;
				InitWaypointManager(&alienStatusPointer->waypointManager);
				AlienWays_WatchNote(sbPtr, "Hunt is in the module with the most marine scent and has no target, so it goes to Wander");
				HudsonLanes_HuntWent(sbPtr, kHudsonHuntWander);
			} else {
				alienStatusPointer->Target=NULL;
				alienStatusPointer->BehaviourState = ABS_Hunt;
				InitWaypointManager(&alienStatusPointer->waypointManager);
				alienStatusPointer->CurveTimeOut = 0;
				AlienWays_WatchNote(sbPtr, "Hunt is in the module with the most marine scent, so it lets its target go and stays in Hunt");
				HudsonLanes_HuntWent(sbPtr, kHudsonHuntArrived);   // it has "arrived": it stands, and does this again next frame
			}
			return;
		}

		GLOBALASSERT(targetModule);

		alienStatusPointer->huntingModule=targetModule;
	}

	{
		FARENTRYPOINT *thisEp = (FARENTRYPOINT *)0;

		thisEp=GetAIModuleEP(alienStatusPointer->huntingModule,sbPtr->containingModule->m_aimodule);
		if (!thisEp) {
			LOGDXFMT(("This assert is a busted adjacency!\nNo EP between %s and %s.",(*(alienStatusPointer->huntingModule->m_module_ptrs))->name,sbPtr->containingModule->name));
			//LOGDXFMT(("This assert is a busted adjacency!"));
			GLOBALASSERT(thisEp);
		}
		/* If that fired, there's a farped adjacency. */

		alienStatusPointer->wanderData.worldPosition=thisEp->position;
		alienStatusPointer->wanderData.worldPosition.vx+=alienStatusPointer->huntingModule->m_world.vx;
		alienStatusPointer->wanderData.worldPosition.vy+=alienStatusPointer->huntingModule->m_world.vy;
		alienStatusPointer->wanderData.worldPosition.vz+=alienStatusPointer->huntingModule->m_world.vz;

	}

	HudsonLanes_HuntWent(sbPtr, kHudsonHuntTarget);   // it goes for a module

	/* ok: should have a current target at this stage... */
	// Modified 2026-11-08 for the AvP port:
	//   a standard alien that can climb, and is further from the point picked above than it attacks from, follows its way across the
	//   walls and ceilings, when the alien ways map has one for it, as one coming for its target does (AlienNearState_Approach). Without
	//   a way, or within that distance of the point, it's steered as it always was. Either way the direction goes through the same checks
	//   below.
	//   Its target is given, so when the target's module can be seen from the alien's, the way goes all the way to the target, and not
	//   only to the point, the way into the next module, a few metres off. Over a few metres the floor always wins, so given only the point,
	//   a hunting alien never climbed (a 5-alien film, 2026-11-08). When the target's module can't be seen, or there's no target,
	//   the way goes to the point, as before.
	if ((alienStatusPointer->Type == AT_Standard) && AlienIsAbleToClimb(sbPtr)
		&& (VectorDistance(&(dynPtr->Position), &(alienStatusPointer->wanderData.worldPosition)) > ALIEN_ATTACKDISTANCE_MIN)
		&& AlienWays_Steer(sbPtr, alienStatusPointer->Target, &(alienStatusPointer->wanderData.worldPosition), &velocityDirection))
	{
		/* Stick to whatever it's touching, and go along it towards the way's next point */
		dynPtr->UseStandardGravity=0;
	}
	else
	{
		NPCGetMovementDirection(sbPtr, &velocityDirection, &(alienStatusPointer->wanderData.worldPosition),&alienStatusPointer->waypointManager);
	}
	NPCSetVelocity(sbPtr, &velocityDirection, alienStatusPointer->MaxSpeed);
	// Not read from gravity: this state's own 1999 code turns gravity off for a crouched alien that can climb, with no way at all
	bool const onAWay = AlienWays_GuidedThisFrame(sbPtr) || AlienWays_HoldsBackAvoiding(sbPtr);   // its way steers it this frame, or it rests after a stuck (Hunt; modified 2026-11-11, #109): the way's branch above ran, and never with the switch off

	/* test here for impeding collisions, and not being able to reach target... */
	// Modified 2026-11-08 for the AvP port:
	//   in Hunt, as in Approach: on a frame its way steers it (onAWay), these tests still run, but they don't send the alien off to avoid
	//   anything, because running into a wall's foot is how it climbs onto it. When one would have, the log says which
	//   (AlienWays_WouldHaveAvoided). The alien ways' own rule hands back an alien that really can't get on (no headway for 1.5 s), and
	//   these tests act again then. Bumping into another alien is held back the same way. A breakable thing is still broken.
	#if ALL_NEW_AVOIDANCE_ALIEN
	if (!onAWay)   // Hunt
	{
		if (New_NPC_IsObstructed(sbPtr,&alienStatusPointer->avoidanceManager)) {
			/* Go to all new avoidance. */
			alienStatusPointer->BehaviourState = ABS_Avoidance;
			alienStatusPointer->NearStateTimer = NPC_AVOIDTIME;
			InitWaypointManager(&alienStatusPointer->waypointManager);
			return;
		}
	}
	#else
	{
		STRATEGYBLOCK *destructableObject = NULL;
		NPC_OBSTRUCTIONREPORT obstruction;
		NPC_IsObstructed(sbPtr,&(alienStatusPointer->moveData),&obstruction,&destructableObject);
		if (onAWay && ((obstruction.environment)||(obstruction.otherCharacter)))   // Hunt
		{
			AlienWays_WouldHaveAvoided(sbPtr, false);
		}
		else if((obstruction.environment)||(obstruction.otherCharacter))
		{
			#if 1
			/* go to avoidance */
			NPC_InitMovementData(&(alienStatusPointer->moveData));
			NPCGetAvoidanceDirection(sbPtr, &(alienStatusPointer->moveData.avoidanceDirn),&obstruction);
			alienStatusPointer->BehaviourState = ABS_Avoidance;
			alienStatusPointer->NearStateTimer = NPC_AVOIDTIME;
			/* no sequence change required */
			return;
			#endif
		}
		if(obstruction.destructableObject)
		{
			LOCALASSERT(destructableObject);
			CauseDamageToObject(destructableObject,&TemplateAmmo[AMMO_ALIEN_OBSTACLE_CLEAR].MaxDamage[AvP.Difficulty], ONE_FIXED,NULL);
		}
	}

	if (onAWay && NPC_CannotReachTarget(&(alienStatusPointer->moveData), &(alienStatusPointer->wanderData.worldPosition), &velocityDirection))   // Hunt
	{
		AlienWays_WouldHaveAvoided(sbPtr, true);
	}
	else if(!onAWay && NPC_CannotReachTarget(&(alienStatusPointer->moveData), &(alienStatusPointer->wanderData.worldPosition), &velocityDirection))
	{
		/* go to avoidance */
		NPC_OBSTRUCTIONREPORT obstruction = {1,0,0};
		NPC_InitMovementData(&(alienStatusPointer->moveData));
		NPCGetAvoidanceDirection(sbPtr, &(alienStatusPointer->moveData.avoidanceDirn),&obstruction);
		alienStatusPointer->BehaviourState = ABS_Avoidance;
		alienStatusPointer->NearStateTimer = NPC_AVOIDTIME;
		/* no sequence change required */
		return;
	}
	#endif
}

/* Patrick 27/6/97 *********************************
Some support functions for the alien:
Hopefully, these are fairly obvious...
****************************************************/
void SetAlienShapeAnimSequence_Core(STRATEGYBLOCK *sbPtr, HMODEL_SEQUENCE_TYPES type, int subtype, int length, int tweeningtime)
{
	ALIEN_STATUS_BLOCK *alienStatus=(ALIEN_STATUS_BLOCK *)(sbPtr->SBdataptr);

	GLOBALASSERT(length!=0);

	alienStatus->last_anim_length=length;
	if (alienStatus->last_anim_length==-1) {
		/* Stops divisions by zero. */
		alienStatus->last_anim_length=ONE_FIXED;
	}

	/* Consider wounding. */
	#if WOUNDING_SPEED_EFFECTS
	{
		int factor;

		factor=GetAlienSpeedFactor_ForSequence(sbPtr,type,subtype);

		if (factor!=ONE_FIXED) {
			length=DIV_FIXED(length,factor);
		}

	}
	#endif

	if (tweeningtime<=0) {
		InitHModelSequence(&alienStatus->HModelController,(int)type,subtype,length);
	} else {
		InitHModelTweening(&alienStatus->HModelController, tweeningtime, (int)type,subtype,length, 1);
	}

	if (AvP.Network != I_No_Network)
	{
		AddNetMsg_AlienAISeqChange(sbPtr,type,subtype,length,tweeningtime);
	}

	alienStatus->HModelController.Playing=1;
	/* Might be unset... */
}

// SetAlienShapeAnimSequence: Starts the alien's animation: sequence set type, animation subtype, of length length, tweened from the last pose over a quarter of a second (SetAlienShapeAnimSequence_Core).
void SetAlienShapeAnimSequence(STRATEGYBLOCK *sbPtr,HMODEL_SEQUENCE_TYPES type, int subtype, int length) {

	SetAlienShapeAnimSequence_Core(sbPtr,type,subtype,length,(ONE_FIXED>>2));

}

// AlienHasNoArms: Whether the alien has lost both arms (its wounds hold the left and the right arm).
int AlienHasNoArms(STRATEGYBLOCK *sbPtr) {

	ALIEN_STATUS_BLOCK *alienStatus=(ALIEN_STATUS_BLOCK *)(sbPtr->SBdataptr);
	/* Check wounds. */

	/* Crawl if you've lost both arm sections. */
	if (alienStatus->Wounds&(section_flag_left_arm)) {
		if (alienStatus->Wounds&(section_flag_right_arm)) {
			return(1);
		}
	}
	return(0);
}

// AlienIsAbleToStand: Whether the alien can stand: not if its wounds hold either leg or both feet.
int AlienIsAbleToStand(STRATEGYBLOCK *sbPtr) {

	ALIEN_STATUS_BLOCK *alienStatus=(ALIEN_STATUS_BLOCK *)(sbPtr->SBdataptr);
	/* Check wounds. */

	/* Crawl if you've lost any leg sections. */
	if (alienStatus->Wounds&(section_flag_left_leg|section_flag_right_leg)) return(0);
	/* Also crawl if you've lost both feet. */
	if ((alienStatus->Wounds&section_flag_left_foot)
		&&(alienStatus->Wounds&section_flag_right_foot)) return(0);

	return(1);
}

// AlienShouldBeCrawling: Whether the alien should crawl. Yes when its body is tilted off upright, in an air duct, and when its wounds mean it cannot stand. No when it is attacking, and when it has lost both arms. Yes when it is following a way across walls and ceilings, when it is encouraged to crawl and uses waypoints, or when it prefers to crouch.
int AlienShouldBeCrawling(STRATEGYBLOCK *sbPtr)
{
	ALIEN_STATUS_BLOCK *alienStatus=(ALIEN_STATUS_BLOCK *)(sbPtr->SBdataptr);

	if(sbPtr->DynPtr->OrientMat.mat22<63000) return 1;
	if(sbPtr->containingModule->m_flags & MODULEFLAG_AIRDUCT) return 1;
	/* Wounding! */

	if (AlienIsAbleToStand(sbPtr)==0) {
		return(1);
	}

	if (alienStatus->BehaviourState==ABS_Attack) {
		return(0);
		/* Second lowest priority. */
	}

	/* New thing, 22/6/99 CDF. */
	if (AlienHasNoArms(sbPtr)) {
		/* This just looks silly. */
		return(0);
	}

	// Modified 2026-11-08 for the AvP port:
	//   an alien following its way across the walls and ceilings crawls all the way along it (alien_ways.h)
	if (AlienWays_Following(sbPtr)) {
		return(1);
	}

	if ((AlienIsEncouragedToCrawl())&&(alienStatus->EnableWaypoints)) {
		return(1);
	}

	/* Does a praetorian just feel like it? */
	if (alienStatus->PreferToCrouch) {
		return(1);
	}

	return(0);
}

// AlienIsAbleToClimb: Whether the alien can climb: not a praetorian, and not one that has lost a hand.
int AlienIsAbleToClimb(STRATEGYBLOCK *sbPtr) {

	ALIEN_STATUS_BLOCK *alienStatus=(ALIEN_STATUS_BLOCK *)(sbPtr->SBdataptr);

	if (alienStatus->Type==AT_Praetorian) {
		/* Praetorian Guard can't climb.  Sorry. */
		return(0);
	}

	/* Can only climb if alien has both hands... */
	if ((alienStatus->Wounds&section_flag_left_hand)
		||(alienStatus->Wounds&section_flag_right_hand)) {
		return(0);
	}

	return 1;

}

// AlienIsAwareOfTarget: Whether the alien knows where its target is: when the target is the player, unless the player is an alien; for any other target, when the target's module can be seen from the alien's (with no target, no).
int AlienIsAwareOfTarget(STRATEGYBLOCK *sbPtr) {

	ALIEN_STATUS_BLOCK *alienStatusPointer=(ALIEN_STATUS_BLOCK *)(sbPtr->SBdataptr);

	GLOBALASSERT(sbPtr->containingModule);
	/* test for player being cloaked */
	if (alienStatusPointer->Target==Player->ObStrategyBlock)
	{
		GLOBALASSERT(alienStatusPointer->Target->containingModule);
		#if 0
		{
			PLAYER_STATUS *playerStatusPtr= (PLAYER_STATUS *) (Player->ObStrategyBlock->SBdataptr);
			LOCALASSERT(playerStatusPtr);

			if((playerStatusPtr->cloakOn==1)&&(playerStatusPtr->cloakPositionGivenAway==0)) {
				return 0;
			}
		}
		#endif
		/* test for player being an alien */
		if(AvP.PlayerType==I_Alien) {
			return 0;
		}
		#if 0
		/* Expensive path test? */
		if (GetNextModuleForLink_Core(sbPtr->containingModule->m_aimodule,
			alienStatusPointer->Target->containingModule->m_aimodule,4,1,1)) {
			return(1);
		} else {
			return(0);
		}
		#endif
	} else {
		/* NPCs test... */
		if (alienStatusPointer->Target==NULL) {
			/* Can't be aware of nothing! */
			return 0;
		} else {
			GLOBALASSERT(alienStatusPointer->Target->containingModule);
			/* Module visibility test? */
			#if 1
			if ((IsModuleVisibleFromModule(sbPtr->containingModule,
				alienStatusPointer->Target->containingModule))) {
				return(1);
			} else {
				return(0);
			}
			#else
			if (GetNextModuleForLink_Core(sbPtr->containingModule->m_aimodule,
				alienStatusPointer->Target->containingModule->m_aimodule,4,1,1)) {
				return(1);
			} else {
				return(0);
			}
			#endif
		}
	}

	return 1;
}

// AlienHasPathToTarget: Whether the alien has a way to its target: for the player, unless the player is an alien; for other targets, if the target's module can be seen from the alien's (with no target, 0).
static int AlienHasPathToTarget(STRATEGYBLOCK *sbPtr) {

	ALIEN_STATUS_BLOCK *alienStatusPointer=(ALIEN_STATUS_BLOCK *)(sbPtr->SBdataptr);

	GLOBALASSERT(sbPtr->containingModule);
	/* test for player being cloaked */
	if (alienStatusPointer->Target==Player->ObStrategyBlock)
	{
		GLOBALASSERT(alienStatusPointer->Target->containingModule);
		{
			#if 0
			PLAYER_STATUS *playerStatusPtr= (PLAYER_STATUS *) (Player->ObStrategyBlock->SBdataptr);
			LOCALASSERT(playerStatusPtr);

			if((playerStatusPtr->cloakOn==1)&&(playerStatusPtr->cloakPositionGivenAway==0)) {
				return 0;
			}
			#endif
		}
		/* test for player being an alien */
		if(AvP.PlayerType==I_Alien) {
			return 0;
		}
		/* Expensive path test? */
		if (GetNextModuleForLink_Core(sbPtr->containingModule->m_aimodule,
			alienStatusPointer->Target->containingModule->m_aimodule,4,1,1)) {
			return(1);
		} else {
			return(0);
		}

	} else {
		/* NPCs test... */
		if (alienStatusPointer->Target==NULL) {
			/* Can't be aware of nothing! */
			return 0;
		} else {
			GLOBALASSERT(alienStatusPointer->Target->containingModule);
			/* Module visibility test? */
			#if 0
			if ((IsModuleVisibleFromModule(sbPtr->containingModule,
				alienStatusPointer->Target->containingModule))) {
				return(1);
			} else {
				return(0);
			}
			#else
			if (GetNextModuleForLink_Core(sbPtr->containingModule->m_aimodule,
				alienStatusPointer->Target->containingModule->m_aimodule,4,1,1)) {
				return(1);
			} else {
				return(0);
			}
			#endif
		}
	}

	return 1;
}

// AlienIsAbleToPounce: Whether the alien can pounce now, and with which attack: it has to be on a flat floor, then AlienPounceAttackIfAble decides; gives 0 if it cannot.
ATTACK_DATA *AlienIsAbleToPounce(STRATEGYBLOCK *sbPtr) {

	LOCALASSERT(sbPtr);

	/* First rule.  Must be on a flat floor. */
	if(sbPtr->DynPtr->OrientMat.mat22<63000) {
		return(NULL);
	}
	if(sbPtr->DynPtr->IsInContactWithFloor==0) {
		return(NULL);
	}

	// The rest of 1999's rules, which THE POUNCE asks too (modified 2026-11-11 for the AvP port, #109: they were here)
	return AlienPounceAttackIfAble(sbPtr);
}

// 1999's rules for a pounce after its flat floor: not in an air duct, its legs, not badly hurt, the target near and in a clear line of
// sight, and a pounce sequence to play. Gives back the attack, or NULL. AlienIsAbleToPounce asks them after the flat floor; THE POUNCE
// (alien_ways.h) asks them from a wall too. (Split out of AlienIsAbleToPounce 2026-11-11 for the AvP port, #109.)
static ATTACK_DATA *AlienPounceAttackIfAble(STRATEGYBLOCK *sbPtr) {

	ALIEN_STATUS_BLOCK *alienStatusPointer;
	ATTACK_DATA *thisAttack;
	VECTORCH targetPoint;

	LOCALASSERT(sbPtr);
	alienStatusPointer=(ALIEN_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(alienStatusPointer);

	/* And not in an airduct. */
	if(sbPtr->containingModule->m_flags & MODULEFLAG_AIRDUCT) {
		return(NULL);
	}
	/* Wounding! */

	/* Can't pounce if you've lost any leg sections. */
	if (alienStatusPointer->Wounds&(section_flag_left_leg|section_flag_right_leg)) {
		return(NULL);
	}
	/* Also not if you've lost both feet. */
	if ((alienStatusPointer->Wounds&section_flag_left_foot)
		&&(alienStatusPointer->Wounds&section_flag_right_foot)) {
		return(NULL);
	}

	/* Also not if you're badly hurt. */
	{
		int factor;

		factor=GetAlienSpeedFactor_ForSequence(sbPtr,HMSQT_AlienRun,(int)ARSS_Standard);

		if (factor<((ONE_FIXED*3)/4)) {
			return(NULL);
		}
	}
	/* Status of target? */
	if (alienStatusPointer->Target==NULL) {
		/* Don't waste my time. */
		return(NULL);
	}
	if (alienStatusPointer->Target->SBdptr==NULL) {
		/* Ditto.  Target is far. */
		return(NULL);
	}

	GetTargetingPointOfObject(alienStatusPointer->Target->SBdptr,&targetPoint);

	/* Do we have a clear line of sight? */

	if (!(IsThisObjectVisibleFromThisPosition_WithIgnore(sbPtr->SBdptr,alienStatusPointer->Target->SBdptr,&targetPoint,NPC_MAX_VIEWRANGE))) {
		return(NULL);
	}


	/* Finally, test the sequence. */
	thisAttack=GetAlienPounceAttack(&alienStatusPointer->HModelController,alienStatusPointer->Wounds,
		alienStatusPointer->IAmCrouched);

	if ((thisAttack==NULL)&&(alienStatusPointer->IAmCrouched==0)) {
		/* Try again crouched. Pook. */
	thisAttack=GetAlienPounceAttack(&alienStatusPointer->HModelController,alienStatusPointer->Wounds,
		1);
	}

	return(thisAttack);

}

// StartAlienPounce: Starts the alien's pounce if it is able to (AlienIsAbleToPounce) and gives 1; gives 0 if it cannot.
static int StartAlienPounce(STRATEGYBLOCK *sbPtr) {

	ATTACK_DATA *thisAttack;

	LOCALASSERT(sbPtr);

	/* Check validity, and do it. */

	thisAttack=AlienIsAbleToPounce(sbPtr);

	if (thisAttack==NULL) {
		/* Can't do it. */
		return(0);
	}

	BeginAlienPounce(sbPtr, thisAttack);
	return(1);
}

// THE POUNCE's start (alien_ways.h): 1999's pounce, without its 25% election and without its flat-floor rule, so that it can start
// from a wall too. 1999's other rules hold (AlienPounceAttackIfAble). Its slide ends first and the guide lets it go (AlienWays_PounceStarts),
// then it's 1999's own pounce state: gravity back, the body righting itself, turning to face its target, and one leap. Added 2026-11-11
// for the AvP port, #109.
static int StartAlienWaysPounce(STRATEGYBLOCK *sbPtr, int distanceToTarget) {

	ATTACK_DATA *const thisAttack = AlienPounceAttackIfAble(sbPtr);

	if (thisAttack == NULL) {
		return 0;
	}

	AlienWays_PounceStarts(sbPtr, distanceToTarget);
	BeginAlienPounce(sbPtr, thisAttack);
	return 1;
}

// 1999's pounce, begun with the attack it plays (split out of StartAlienPounce 2026-11-11 for the AvP port, #109)
static void BeginAlienPounce(STRATEGYBLOCK *sbPtr, ATTACK_DATA *thisAttack) {

	ALIEN_STATUS_BLOCK *alienStatusPointer;

	alienStatusPointer=(ALIEN_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(alienStatusPointer);

	SetAlienShapeAnimSequence_Core(sbPtr, static_cast<enum HModelSequenceTypes>(thisAttack->Sequence_Type), thisAttack->Sub_Sequence,
		thisAttack->Sequence_Length, thisAttack->TweeningTime);

	alienStatusPointer->HModelController.Looped=0;
	alienStatusPointer->HModelController.LoopAfterTweening=0;

	alienStatusPointer->current_attack=thisAttack;

	alienStatusPointer->BehaviourState = ABS_Pounce;
	alienStatusPointer->NearStateTimer=0;
}

// CheckPounceIntegrity: Checks a pouncing alien is still in a state to pounce, and goes back to approaching if not: no target, a target that is far or too far below, no clear line to the target, the target out of reach, or a new wound that means it cannot stand. It turns to face the target.
static void CheckPounceIntegrity(STRATEGYBLOCK *sbPtr) {

	ALIEN_STATUS_BLOCK *alienStatusPointer;
	DYNAMICSBLOCK *dynPtr;
	VECTORCH targetPoint;

	LOCALASSERT(sbPtr);
	alienStatusPointer=(ALIEN_STATUS_BLOCK *)(sbPtr->SBdataptr);
	dynPtr = sbPtr->DynPtr;
	LOCALASSERT(alienStatusPointer);
	LOCALASSERT(dynPtr);

	if (alienStatusPointer->Target==NULL) {
		/* Attack what? */
		alienStatusPointer->BehaviourState = ABS_Hunt;
		alienStatusPointer->NearStateTimer = ALIEN_NEARWAITTIME;
		return;
	}

	// THE POUNCE (alien_ways.h): from a wall its target is often below it, so an alien ways pounce isn't dropped for that (added 2026-11-11
	// for the AvP port, #109)
	if ((alienStatusPointer->Target->SBdptr==NULL)
		||(((alienStatusPointer->Target->DynPtr->Position.vy-sbPtr->DynPtr->Position.vy)>1000)
			&&!AlienWays_PounceIsOurs(sbPtr))) {

		/* Yuck.  Target is far, or too far below you. */
		NPC_InitMovementData(&(alienStatusPointer->moveData));
		alienStatusPointer->BehaviourState = ABS_Approach;

		StartAlienMovementSequence(sbPtr);

		alienStatusPointer->NearStateTimer = 0;
		alienStatusPointer->CurveTimeOut = 0;
		return;
	}

	GetTargetingPointOfObject(alienStatusPointer->Target->SBdptr,&targetPoint);

	/* Do we have a clear line of sight? */

	if (!(IsThisObjectVisibleFromThisPosition_WithIgnore(sbPtr->SBdptr,alienStatusPointer->Target->SBdptr,&targetPoint,NPC_MAX_VIEWRANGE))) {
		/* Can't see! */
		NPC_InitMovementData(&(alienStatusPointer->moveData));
		alienStatusPointer->BehaviourState = ABS_Approach;

		StartAlienMovementSequence(sbPtr);

		alienStatusPointer->NearStateTimer = 0;
		alienStatusPointer->CurveTimeOut = 0;
		return;
	}


	/* Orientate towards player, just to make sure we're facing */
	{
		VECTORCH orientationDirn;
		int i;
		orientationDirn.vx = alienStatusPointer->Target->DynPtr->Position.vx - sbPtr->DynPtr->Position.vx;
		orientationDirn.vy = 0;
		orientationDirn.vz = alienStatusPointer->Target->DynPtr->Position.vz - sbPtr->DynPtr->Position.vz;
		i = NPCOrientateToVector(sbPtr, &orientationDirn,NPC_TURNRATE,NULL);

		if (i==0) {
			/* Still not right.  Be careful. */
			alienStatusPointer->HModelController.StopAfterTweening=1;
		} else {
			/* Okay for the moment. */
			alienStatusPointer->HModelController.StopAfterTweening=0;
		}

	}

	/* change back to approach?: don't need to directly test if we should go to wander, as
	approach state will do this... */
	{
		int distanceToPlayer = VectorDistance(&(dynPtr->Position),&(alienStatusPointer->Target->DynPtr->Position));
		if((distanceToPlayer>ALIEN_POUNCE_MAXRANGE)) {

			NPC_InitMovementData(&(alienStatusPointer->moveData));
			alienStatusPointer->BehaviourState = ABS_Approach;

			StartAlienMovementSequence(sbPtr);

			alienStatusPointer->NearStateTimer = 0;
			alienStatusPointer->CurveTimeOut = 0;
			return;
		}
	}

	/* Are we still able to pounce? */

	/* Not if you've lost any leg sections. */
	if ( (alienStatusPointer->Wounds&(section_flag_left_leg|section_flag_right_leg))
		/* Also not if you've lost both feet. */
		|| ((alienStatusPointer->Wounds&section_flag_left_foot)
		&&(alienStatusPointer->Wounds&section_flag_right_foot)) ) {

		/* Can't stand either.  Fall over. */
		/* That implies going back to approach, btw. */
		NPC_InitMovementData(&(alienStatusPointer->moveData));
		alienStatusPointer->BehaviourState = ABS_Approach;

		StartAlienMovementSequence(sbPtr);

		alienStatusPointer->NearStateTimer = 0;
		alienStatusPointer->CurveTimeOut = 0;
	}

}

// ApplyPounceImpulse: Gives the pouncing alien its push: a velocity of the alien's jump speed (scaled by the speed factor of its running animation) towards its target's middle, corrected for the distance and always at least a little upwards.
static void ApplyPounceImpulse(STRATEGYBLOCK *sbPtr) {

	ALIEN_STATUS_BLOCK *alienStatusPointer;
	DYNAMICSBLOCK *dynPtr;
	VECTORCH pounceVector,targetPoint;
	int dist,speed,factor;

	LOCALASSERT(sbPtr);
	alienStatusPointer=(ALIEN_STATUS_BLOCK *)(sbPtr->SBdataptr);
	dynPtr = sbPtr->DynPtr;
	LOCALASSERT(alienStatusPointer);
	LOCALASSERT(dynPtr);
	LOCALASSERT(alienStatusPointer->Target);

	GetTargetingPointOfObject(alienStatusPointer->Target->SBdptr,&targetPoint);

	dist = VectorDistance(&(dynPtr->Position),&targetPoint);

	/* Apply a correction based on range. */
	targetPoint.vy-=(dist>>3);

	pounceVector.vx=targetPoint.vx-dynPtr->Position.vx;
	pounceVector.vy=targetPoint.vy-dynPtr->Position.vy;
	pounceVector.vz=targetPoint.vz-dynPtr->Position.vz;

	Normalise(&pounceVector);
	/* Must jump at least a little bit upwards. */
	if (pounceVector.vy>-10000) {
		pounceVector.vy=-10000;
	}

	switch (alienStatusPointer->Type) {
		case AT_Standard:
		default:
			speed=ALIEN_JUMP_SPEED;
			break;
		case AT_Predalien:
			speed=PREDALIEN_JUMP_SPEED;
			break;
		case AT_Praetorian:
			speed=PRAETORIAN_JUMP_SPEED;
			break;
	}

	factor=GetAlienSpeedFactor_ForSequence(sbPtr,HMSQT_AlienRun,(int)ARSS_Standard);
	speed=MUL_FIXED(speed,factor);

	pounceVector.vx=MUL_FIXED(speed,pounceVector.vx);
	pounceVector.vy=MUL_FIXED(speed,pounceVector.vy);
	pounceVector.vz=MUL_FIXED(speed,pounceVector.vz);

	sbPtr->DynPtr->LinImpulse=pounceVector;

}

// THE CEILING LEAP's impulse (alien_ways.h): 1999's speed for a standard alien's leap, by how fast it can run (as ApplyPounceImpulse
// has it), along the line to its target's middle, with none of it up (AlienWays_CeilingLeapImpulse). Added 2026-11-11
// for the AvP port, #109.
static void ApplyCeilingLeapImpulse(STRATEGYBLOCK *sbPtr) {

	ALIEN_STATUS_BLOCK *alienStatusPointer=(ALIEN_STATUS_BLOCK *)(sbPtr->SBdataptr);
	DYNAMICSBLOCK *dynPtr = sbPtr->DynPtr;
	VECTORCH targetPoint;
	int speed;

	GetTargetingPointOfObject(alienStatusPointer->Target->SBdptr,&targetPoint);
	speed=MUL_FIXED(ALIEN_JUMP_SPEED,GetAlienSpeedFactor_ForSequence(sbPtr,HMSQT_AlienRun,(int)ARSS_Standard));
	AlienWays_CeilingLeapImpulse(&dynPtr->Position, &targetPoint, speed, &dynPtr->LinImpulse);
}

// AlienNearState_Pounce: Runs a drawn alien that is pouncing: it keeps checking it may (CheckPounceIntegrity), applies the push when its animation reaches it (ApplyPounceImpulse), flies until it lands, then attacks the target if it hit it and goes back to approaching.
static void AlienNearState_Pounce(STRATEGYBLOCK *sbPtr)
{
	ALIEN_STATUS_BLOCK *alienStatusPointer;
	DYNAMICSBLOCK *dynPtr;

	LOCALASSERT(sbPtr);
	alienStatusPointer=(ALIEN_STATUS_BLOCK *)(sbPtr->SBdataptr);
	dynPtr = sbPtr->DynPtr;
	LOCALASSERT(alienStatusPointer);
	LOCALASSERT(dynPtr);

	/* don't climb on walls, etc */
	dynPtr->UseStandardGravity=1;

	/* Firstly, are we actually pouncing yet? */
	/* NearStateTimer is a status flag. */

	if (alienStatusPointer->NearStateTimer==0) {
		// THE CEILING LEAP (alien_ways.h): from a ceiling the alien ways' pounce leaps at once, down at its target, without waiting to face
		// it, as 1999's leap would go up into the ceiling. Added 2026-11-11 for the AvP port, #109.
		if (alienStatusPointer->Target && alienStatusPointer->Target->SBdptr && AlienWays_LeapsFromTheCeiling(sbPtr)) {
			ApplyCeilingLeapImpulse(sbPtr);
			alienStatusPointer->HModelController.Playing=1;
			alienStatusPointer->NearStateTimer=1;
			return;
		}

		/* Still tweening? */
		if (alienStatusPointer->HModelController.Tweening==Controller_NoTweening) {
			/* We've finished!  Are we facing right? */
			VECTORCH orientationDirn;
			int i;

			orientationDirn.vx = alienStatusPointer->Target->DynPtr->Position.vx - sbPtr->DynPtr->Position.vx;
			orientationDirn.vy = 0;
			orientationDirn.vz = alienStatusPointer->Target->DynPtr->Position.vz - sbPtr->DynPtr->Position.vz;
			i = NPCOrientateToVector(sbPtr, &orientationDirn,NPC_TURNRATE,NULL);

			if (i==0) {
				/* Still not right!  Wait for proper facing. */
				alienStatusPointer->HModelController.Playing=0;
				CheckPounceIntegrity(sbPtr);
				return;
			} else {
				/* Okay, pounce! */

				ApplyPounceImpulse(sbPtr);

				alienStatusPointer->HModelController.Playing=1;
				alienStatusPointer->NearStateTimer=1;
			}
		} else {
			/* Yup, still tweening.  Check state validity. */
			CheckPounceIntegrity(sbPtr);
		}
	} else {
		// THE CEILING LEAP turns to face its target in the air, as its body rights itself (added 2026-11-11, #109)
		if (alienStatusPointer->Target && AlienWays_LeapsFromTheCeiling(sbPtr)) {
			VECTORCH towards;
			towards.vx = alienStatusPointer->Target->DynPtr->Position.vx - sbPtr->DynPtr->Position.vx;
			towards.vy = 0;
			towards.vz = alienStatusPointer->Target->DynPtr->Position.vz - sbPtr->DynPtr->Position.vz;
			NPCOrientateToVector(sbPtr, &towards, NPC_TURNRATE, NULL);
		}

		/* We must be in the pounce.  Can't break out of this until the anim finishes. */

		if ((alienStatusPointer->HModelController.Tweening==Controller_NoTweening)
			&&(alienStatusPointer->HModelController.sequence_timer==(ONE_FIXED-1))) {
			/* You know what?  Just did! */
			NPC_InitMovementData(&(alienStatusPointer->moveData));
			alienStatusPointer->BehaviourState = ABS_Approach;

			StartAlienMovementSequence(sbPtr);
			InitWaypointManager(&alienStatusPointer->waypointManager);

			alienStatusPointer->NearStateTimer = 0;
			alienStatusPointer->CurveTimeOut = 0;
			/* Choose whether to pounce again. */
			Alien_ElectToPounce(sbPtr);
			return;

		}

		AlienNearDamageShell(sbPtr);

	}

}

// CheckJumpingAbility: Whether the alien can jump: it needs a jump animation, to be upright and not to have lost a leg.
static int CheckJumpingAbility(STRATEGYBLOCK *sbPtr) {

	ALIEN_STATUS_BLOCK *alienStatusPointer;

	LOCALASSERT(sbPtr);
	alienStatusPointer=(ALIEN_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(alienStatusPointer);

	if (alienStatusPointer->JumpDetected==0) {
		/* No jump sequence.  Always a bad start. */
		return(0);
	}

	/* Must be upright. */
	if(sbPtr->DynPtr->OrientMat.mat22<63000) {
		return(0);
	}

	/* Only the leg test here, so far. */
	if ( (alienStatusPointer->Wounds&(section_flag_left_leg|section_flag_right_leg))
		|| ((alienStatusPointer->Wounds&section_flag_left_foot)
		&&(alienStatusPointer->Wounds&section_flag_right_foot)) ) {
		return(0);
	} else {
		return(1);
	}

}

// GoToJump: Starts the alien's jump if it can (CheckJumpingAbility): the animation, a push towards its target, and its state is jumping; gives 1 if it did, 0 if it could not.
static int GoToJump(STRATEGYBLOCK *sbPtr) {

	ALIEN_STATUS_BLOCK *alienStatusPointer;
	DYNAMICSBLOCK *dynPtr;
	int speed,factor;

	LOCALASSERT(sbPtr);
	alienStatusPointer=(ALIEN_STATUS_BLOCK *)(sbPtr->SBdataptr);
	dynPtr = sbPtr->DynPtr;
	LOCALASSERT(alienStatusPointer);
	LOCALASSERT(dynPtr);

	if (CheckJumpingAbility(sbPtr)==0) {
		/* bleah. */
		return(0);
	}

	/* Should be able to jump now! */

	dynPtr->LinVelocity.vx=0;
	dynPtr->LinVelocity.vy=0;
	dynPtr->LinVelocity.vz=0;

	dynPtr->LinImpulse.vx=0;
	dynPtr->LinImpulse.vy=-10000;
	dynPtr->LinImpulse.vz=20000;

	RotateVector(&dynPtr->LinImpulse,&dynPtr->OrientMat);
	Normalise(&dynPtr->LinImpulse);

	switch (alienStatusPointer->Type) {
		case AT_Standard:
		default:
			speed=ALIEN_JUMP_SPEED;
			break;
		case AT_Predalien:
			speed=PREDALIEN_JUMP_SPEED;
			break;
		case AT_Praetorian:
			speed=PRAETORIAN_JUMP_SPEED;
			break;
	}
	factor=GetAlienSpeedFactor_ForSequence(sbPtr,HMSQT_AlienRun,(int)ARSS_Standard);
	speed=MUL_FIXED(speed,factor);

	dynPtr->LinImpulse.vx=MUL_FIXED(speed,dynPtr->LinImpulse.vx);
	dynPtr->LinImpulse.vy=MUL_FIXED(speed,dynPtr->LinImpulse.vy);
	dynPtr->LinImpulse.vz=MUL_FIXED(speed,dynPtr->LinImpulse.vz);

	alienStatusPointer->BehaviourState = ABS_Jump;
	alienStatusPointer->NearStateTimer = 0;
	SetAlienShapeAnimSequence(sbPtr,HMSQT_AlienRun,(int)ARSS_Jump,ONE_FIXED>>1);

	return(1);
}

// AlienNearState_Jump: Runs a drawn alien that is jumping: it flies until it hits something (the environment, or a thing), then it clings to a surface it hit if it should crawl, and goes back to approaching.
static void AlienNearState_Jump(STRATEGYBLOCK *sbPtr)
{
	ALIEN_STATUS_BLOCK *alienStatusPointer;
	DYNAMICSBLOCK *dynPtr;
	struct collisionreport *nextReport;
	int terminateState=0;

	LOCALASSERT(sbPtr);
	alienStatusPointer=(ALIEN_STATUS_BLOCK *)(sbPtr->SBdataptr);
	dynPtr = sbPtr->DynPtr;
	LOCALASSERT(alienStatusPointer);
	LOCALASSERT(dynPtr);
	nextReport = dynPtr->CollisionReportPtr;

	/* Pretty simple one, this.  Just fly through the air, until you hit something. */

	dynPtr->UseStandardGravity=1;
	/* Just to be on the safe side. */

	while (nextReport)
	{
		if (nextReport->ObstacleSBPtr==NULL) 
		{
			/* This is the environment. */
			terminateState=1;
		} 
		else 
		{
			switch (nextReport->ObstacleSBPtr->I_SBtype) 
			{
				/* Futureproofing. */
				default:
					/* Oh, what the heck. */
					terminateState=1;
					break;
			}
		}
		nextReport = nextReport->NextCollisionReportPtr;
	}

	if (dynPtr->IsInContactWithFloor) {
		terminateState=1;
	}

	if (terminateState) {
		/* should be crawling. */
		alienStatusPointer->IAmCrouched = 1;

		StartAlienMovementSequence(sbPtr);
		InitWaypointManager(&alienStatusPointer->waypointManager);

		/* Hang on for dear life... */
		if (AlienIsAbleToClimb(sbPtr)) {
			dynPtr->UseStandardGravity=0;
		} else {
			dynPtr->UseStandardGravity=1;
		}
		/* And change back to approach. */
		NPC_InitMovementData(&(alienStatusPointer->moveData));
		alienStatusPointer->BehaviourState = ABS_Approach;
		alienStatusPointer->NearStateTimer = 0;
		alienStatusPointer->CurveTimeOut = 0;
		return;
	}
}

// AlienNearState_Dormant: Runs a dormant alien, near or far: it stays still with gravity on; out of sight its animation goes on only until it has finished tweening; and it wakes (Alien_Awaken) when it is touched by a marine, an alien, predator or net player (the player only if the player is not an alien), a xenoborg, predator-alien, queen or facehugger.
void AlienNearState_Dormant(STRATEGYBLOCK *sbPtr)
{
	/* wait until near state timer runs out, then wander:
	alternatively, if we can attack the player, go straight to approach */
	ALIEN_STATUS_BLOCK *alienStatusPointer;
	DYNAMICSBLOCK *dynPtr;

	/* Also used for FAR! */

	LOCALASSERT(sbPtr);
	alienStatusPointer=(ALIEN_STATUS_BLOCK *)(sbPtr->SBdataptr);
	dynPtr = sbPtr->DynPtr;
	LOCALASSERT(alienStatusPointer);
	LOCALASSERT(dynPtr);

	/* don't climb on walls, etc */
	dynPtr->UseStandardGravity=1;
	/* Zero velocity. */
	dynPtr->LinVelocity.vx = 0;
	dynPtr->LinVelocity.vy = 0;
	dynPtr->LinVelocity.vz = 0;

	if (!sbPtr->SBdptr) {
		if (alienStatusPointer->HModelController.Playing) {
			/* Try to call this as little as possible. */
			ProveHModel_Far(&alienStatusPointer->HModelController,sbPtr);
			if (alienStatusPointer->HModelController.Tweening==0) {
				alienStatusPointer->HModelController.Playing=0;
			}
		}
	} else {
		alienStatusPointer->HModelController.Playing=1;
	}

	/* Brushing Test. */
	{
		struct collisionreport *nextReport;
		nextReport = sbPtr->DynPtr->CollisionReportPtr;

		while(nextReport)
		{
 			if(nextReport->ObstacleSBPtr)
 			{
				if((nextReport->ObstacleSBPtr->I_SBtype==I_BehaviourMarine)||
				   ((nextReport->ObstacleSBPtr->I_SBtype==I_BehaviourMarinePlayer)
				   &&(AvP.PlayerType!=I_Alien))||
				   (nextReport->ObstacleSBPtr->I_SBtype==I_BehaviourAlienPlayer)||
				   (nextReport->ObstacleSBPtr->I_SBtype==I_BehaviourPredatorPlayer)||
				   (nextReport->ObstacleSBPtr->I_SBtype==I_BehaviourNetGhost)||
				   (nextReport->ObstacleSBPtr->I_SBtype==I_BehaviourXenoborg)||
				   (nextReport->ObstacleSBPtr->I_SBtype==I_BehaviourPredatorAlien)||
				   (nextReport->ObstacleSBPtr->I_SBtype==I_BehaviourQueenAlien)||
				   (nextReport->ObstacleSBPtr->I_SBtype==I_BehaviourFaceHugger))
					{
					Alien_Awaken(sbPtr);
				}
			}
 			nextReport = nextReport->NextCollisionReportPtr;
		}
	}


}

// AlienNearState_Awakening: Runs an alien that is waking, near or far: it keeps still, and when its unfurling animation has finished it goes to approaching (Alien_GoToApproach).
void AlienNearState_Awakening(STRATEGYBLOCK *sbPtr)
{
	/* wait until near state timer runs out, then wander:
	alternatively, if we can attack the player, go straight to approach */
	ALIEN_STATUS_BLOCK *alienStatusPointer;
	DYNAMICSBLOCK *dynPtr;

	/* Also used for FAR! */

	LOCALASSERT(sbPtr);
	alienStatusPointer=(ALIEN_STATUS_BLOCK *)(sbPtr->SBdataptr);
	dynPtr = sbPtr->DynPtr;
	LOCALASSERT(alienStatusPointer);
	LOCALASSERT(dynPtr);

	if (!sbPtr->SBdptr) {
		ProveHModel_Far(&alienStatusPointer->HModelController,sbPtr);
	}

	/* don't climb on walls, etc */
	dynPtr->UseStandardGravity=1;
	/* Zero velocity. */
	dynPtr->LinVelocity.vx = 0;
	dynPtr->LinVelocity.vy = 0;
	dynPtr->LinVelocity.vz = 0;

	if ((alienStatusPointer->HModelController.Tweening==Controller_NoTweening)
		&&(alienStatusPointer->HModelController.sequence_timer==(ONE_FIXED-1))) {

		Alien_GoToApproach(sbPtr);
	}


}

// AlienNearState_Taunting: Runs an alien that is taunting, near or far: it turns to face its target; when the taunt has finished, or the alien is on fire, it goes to approaching if it has a way to the target (and warns a marine that is its target), to hunting if it is aware of the target, else to wandering.
void AlienNearState_Taunting(STRATEGYBLOCK *sbPtr)
{

	ALIEN_STATUS_BLOCK *alienStatusPointer;
	DYNAMICSBLOCK *dynPtr;

	LOCALASSERT(sbPtr);
	alienStatusPointer=(ALIEN_STATUS_BLOCK *)(sbPtr->SBdataptr);
	dynPtr=sbPtr->DynPtr;
	LOCALASSERT(alienStatusPointer);
	LOCALASSERT(dynPtr);

	if (!sbPtr->SBdptr) {
		ProveHModel_Far(&alienStatusPointer->HModelController,sbPtr);
	}

	/* Orientate towards target, to avoid looking stupid */
	if (alienStatusPointer->Target) {

		VECTORCH orientationDirn;
		orientationDirn.vx = alienStatusPointer->Target->DynPtr->Position.vx - sbPtr->DynPtr->Position.vx;
		orientationDirn.vy = 0;
		orientationDirn.vz = alienStatusPointer->Target->DynPtr->Position.vz - sbPtr->DynPtr->Position.vz;
		NPCOrientateToVector(sbPtr, &orientationDirn,NPC_TURNRATE,NULL);
	}

	/* If finished, exit.  If on fire, go mental. */
	if ((HModelAnimation_IsFinished(&alienStatusPointer->HModelController))
		||(sbPtr->SBDamageBlock.IsOnFire)) {
		/* Exit state somehow. */
		InitWaypointManager(&alienStatusPointer->waypointManager);

		if(AlienHasPathToTarget(sbPtr))
		{
			/* Go to approach. */
			StartAlienMovementSequence(sbPtr);
			NPC_InitMovementData(&(alienStatusPointer->moveData));
			alienStatusPointer->BehaviourState = ABS_Approach;
			alienStatusPointer->CurveTimeOut = 0;
			if (alienStatusPointer->Target->I_SBtype==I_BehaviourMarine) {
				WarnMarineOfAttack(alienStatusPointer->Target,sbPtr);
			}
			return;
		} else if (AlienIsAwareOfTarget(sbPtr)) {
			/* Go to hunt. */
			StartAlienMovementSequence(sbPtr);
			alienStatusPointer->BehaviourState = ABS_Hunt;
			alienStatusPointer->NearStateTimer = ALIEN_NEARWAITTIME;
			return;
		} else {

			/* Go to wander */
			NPC_InitMovementData(&(alienStatusPointer->moveData));
			NPC_InitWanderData(&(alienStatusPointer->wanderData));
			alienStatusPointer->BehaviourState = ABS_Wander;

			StartAlienMovementSequence(sbPtr);

			alienStatusPointer->NearStateTimer = 0;
			return;
		}
	} else {
		return;
	}

}

// TargetIsFiringFlamethrowerAtAlien: Whether the alien's target is firing a flamethrower at it: the target has to be the player as a marine with the flamethrower firing, or a marine with a flamethrower in its firing state; and the alien and the target each have to be inside the other's forward 90-degree view. A network ghost never counts.
int TargetIsFiringFlamethrowerAtAlien(STRATEGYBLOCK *sbPtr)
{
	ALIEN_STATUS_BLOCK *alienStatusPointer;

	LOCALASSERT(sbPtr);
	alienStatusPointer = (ALIEN_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(alienStatusPointer);

	if (alienStatusPointer->Target==NULL) {
		return(0);
	}

	/* First, let's see what the target is. */
	if (alienStatusPointer->Target->I_SBtype==I_BehaviourMarinePlayer) {
		/* Is the player firing a flamethrower? */
		PLAYER_WEAPON_DATA *weaponPtr;
		PLAYER_STATUS *playerStatusPtr= (PLAYER_STATUS *) (Player->ObStrategyBlock->SBdataptr);
	    GLOBALASSERT(playerStatusPtr);

		if (AvP.PlayerType!=I_Marine) {
			return(0);
		}
	    weaponPtr = &(playerStatusPtr->WeaponSlot[playerStatusPtr->SelectedWeaponSlot]);

		if (weaponPtr->WeaponIDNumber != WEAPON_FLAMETHROWER) {
			return(0);
		}
		if (weaponPtr->CurrentState != WEAPONSTATE_FIRING_PRIMARY) {
			return(0);
		}
	} else if (alienStatusPointer->Target->I_SBtype==I_BehaviourMarine) {
		MARINE_STATUS_BLOCK *marineStatusPointer;

		LOCALASSERT(sbPtr);
		marineStatusPointer = (MARINE_STATUS_BLOCK *)(alienStatusPointer->Target->SBdataptr);
		LOCALASSERT(marineStatusPointer);

		if ((marineStatusPointer->My_Weapon->id!=MNPCW_Flamethrower)
			&&(marineStatusPointer->My_Weapon->id!=MNPCW_MFlamer)) {
			return(0);
		}
		if (marineStatusPointer->behaviourState!=MBS_Firing) {
			return(0);
		}
	} else {
		/* Gotta insert a case for netghosts. */
		return(0);
	}

	/* Next, let's see if the alien and the target are both in the other's front arc. */

	{

		VECTORCH sourcepos,targetpos,offset;
		MATRIXCH WtoL;

		WtoL=sbPtr->DynPtr->OrientMat;
		GetTargetingPointOfObject_Far(sbPtr,&sourcepos);
		GetTargetingPointOfObject_Far(alienStatusPointer->Target,&targetpos);

		offset.vx=sourcepos.vx-targetpos.vx;
		offset.vy=sourcepos.vy-targetpos.vy;
		offset.vz=sourcepos.vz-targetpos.vz;

		TransposeMatrixCH(&WtoL);
		RotateVector(&offset,&WtoL);

		if ( (offset.vz <0)
			&& (offset.vz <  offset.vx)
			&& (offset.vz < -offset.vx)
			&& (offset.vz <  offset.vy)
			&& (offset.vz < -offset.vy) ) {

			/* 90 horizontal, 90 vertical... continue. */
		} else {
			return(0);
		}

		/* Now test it for the other way round. */

		WtoL=alienStatusPointer->Target->DynPtr->OrientMat;
		GetTargetingPointOfObject_Far(alienStatusPointer->Target,&sourcepos);
		GetTargetingPointOfObject_Far(sbPtr,&targetpos);

		offset.vx=sourcepos.vx-targetpos.vx;
		offset.vy=sourcepos.vy-targetpos.vy;
		offset.vz=sourcepos.vz-targetpos.vz;

		TransposeMatrixCH(&WtoL);
		RotateVector(&offset,&WtoL);

		if ( (offset.vz <0)
			&& (offset.vz <  offset.vx)
			&& (offset.vz < -offset.vx)
			&& (offset.vz <  offset.vy)
			&& (offset.vz < -offset.vy) ) {

			/* 90 horizontal, 90 vertical... continue. */
		} else {
			return(0);
		}

	}

	/* If here, then it must be true! */
	return(1);
}

// StartAlienTaunt: Starts a taunt: a crouching alien that cannot stand uses its crouch taunt if the model has one; a standing one picks at random one of the standing taunts the model has (AlienStandingTauntList). The animation is started, not looping, the state becomes taunting, and now and then a taunt hiss plays. Gives 1 if it started, 0 if the model has no taunt.
static int StartAlienTaunt(STRATEGYBLOCK *sbPtr) {

	ALIEN_STATUS_BLOCK *alienStatusPointer;
	int a,b,numTaunts,sub_sequence;

	LOCALASSERT(sbPtr);
	alienStatusPointer=(ALIEN_STATUS_BLOCK *)(sbPtr->SBdataptr);
	LOCALASSERT(alienStatusPointer);

	/* Check validity, and do it. */

	if ((AlienIsAbleToStand(sbPtr))==0) {
		/* First the crouch case. */
		if (HModelSequence_Exists(&alienStatusPointer->HModelController,(int)HMSQT_AlienCrouch, ACrSS_Taunt)) 
		{
			SetAlienShapeAnimSequence_Core(sbPtr, HMSQT_AlienCrouch, ACrSS_Taunt,-1,(ONE_FIXED>>3));

			alienStatusPointer->HModelController.Looped=0;
			alienStatusPointer->HModelController.LoopAfterTweening=0;

			alienStatusPointer->BehaviourState = ABS_Taunting;
			alienStatusPointer->NearStateTimer=0;

			if ((FastRandom()&127)<10) {
				DoAlienAITauntHiss(sbPtr);
			}
			return(1);
		} else {
			/* No sequence - can't do it. */
			return(0);
		}
	}

	/* By this point, we must be able to stand. */
	numTaunts=0;

	/* How many taunts are there? */

	a=0;
	while (AlienStandingTauntList[a]!=-1) {
		if (HModelSequence_Exists(&alienStatusPointer->HModelController,(int)HMSQT_AlienStand,AlienStandingTauntList[a])) {
			numTaunts++;
		}
		a++;
	}

	if (numTaunts<1) {
		/* Can't do it. */
		return(0);
	}

	b=FastRandom()%numTaunts;
	sub_sequence=-1;
	a=0;

	while (sub_sequence==-1) {
		if (HModelSequence_Exists(&alienStatusPointer->HModelController,(int)HMSQT_AlienStand,AlienStandingTauntList[a])) {
			if (b==0) {
				/* This one! */
				sub_sequence=AlienStandingTauntList[a];
			} else {
				b--;
			}
		}
		a++;
		GLOBALASSERT(AlienStandingTauntList[a]!=-1);
		GLOBALASSERT(b>=0);
	}
	/* The things I do for transparent code... */

	SetAlienShapeAnimSequence_Core(sbPtr,HMSQT_AlienStand, sub_sequence,-1,(ONE_FIXED>>3));

	alienStatusPointer->HModelController.Looped=0;
	alienStatusPointer->HModelController.LoopAfterTweening=0;

	alienStatusPointer->BehaviourState = ABS_Taunting;
	alienStatusPointer->NearStateTimer=0;

	if ((FastRandom()&127)<10) {
		DoAlienAITauntHiss(sbPtr);
	}

	return(1);
}
