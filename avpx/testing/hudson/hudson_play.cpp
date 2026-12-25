// Hudson playing a level on foot. hudson_play.h says what it's for, and hudson_play_steps.h holds the thinking that needs no game.
//
// HOW IT GOES. He has a list of steps for the level. For each one he finds his way on the 300 mm grid, walks there, and does what the step says, the way
// anyone would: the use key, looking at a switch; walking onto something; firing the gun in his hands. If something that can hurt him comes into sight, he deals
// with that first. The level ends when the game says so, and nothing here ever says so.
//
// HOW HE WALKS. The way is a line, and he follows the line: each frame he finds where he is along it and heads for a place a metre further on, with forward and sidestep together, so that his
// feet go where the line goes whichever way he's facing, and his view swings round after them. Only a way that's far from him is looked for again.
//
// WHAT NEVER HAPPENS HERE: no switch or door is ever told anything directly. If he gets through a level with no cheats, a player can.
//
// CHEATS. The point of watching him is to see the whole level work, so he's kept going when a player's feet or aim wouldn't be enough. He's hopped along his way when he's
// stuck, or put at the step when the grid knows no way there or a step takes too long. He's kept alive when his health runs out. What he can't kill in time is killed for him.
// Each of these is a "play: cheat" line in the log, saying where he was and why, and the run's result counts them. A level finished with any cheats ends with its own exit
// code, because it doesn't show a player can finish it. It does show where a player, or this walker, would have stopped. Being stuck isn't proof a player would be.
//
// A STEP THAT DOESN'T WORK doesn't stop him, because there may be another way. It's counted, and the log says why, and the end of the run says how many there were.

#include "3dc.h"
#include "inline.h"
#include "module.h"
#include "strategy_def.h"
#include "gamedef.h"
#include "logstring.h"
#include "bh_types.h"
#include "bh_lift_door.h"     // doorwalls=yes: a lift door's state
#include "bh_switch_door.h"   // and a switch door's
#include "dynblock.h"
#include "dynamics.h"
#include "bh_alien.h"
#include "bh_facehugger.h"   // facehuggers as targets, and one on his face
#include "pvisible.h"
#include "weapons.h"
#include "pldghost.h"
#include "bh_platform_lift.h"
#include "hudson.h"
#include "hudson_grid.h"
#include "hudson_nav.h"
#include "hudson_strategies.h"
#include "hudson_play.h"
#include "hudson_play_steps.h"
#include "hudson_play_ribbon.h"
#include "pmove.h"   // ThrowAFlare: the player's own flare action, as the key (flares=yes)

#include <stdio.h>
#include <map>
#include <string>
#include <vector>
#include "platform_time.h"
#include "render_seam.h"   // RenderSeam_FixedTime

// The game's own count of frames since the level started.
extern int GlobalFrameCounter;

// The clock every one of his timers runs on (how long a step has taken, how long he has looked for a way, how long an alien has been after him). It is the wall clock, except
// under -renderfixedtime, where every frame counts as 16 ms whatever the clock says (render_seam.h): then it is the frames, so a busy or slow machine can not make a timer run
// out at another frame, and two runs of the same level decide the same things at the same frames. (Only what he decides by is on it: the milliseconds a grid took, said in
// the log, stay on the wall clock.)
static DWORD HisClock()
{
	if (!RenderSeam_FixedTime)
	{
		return Platform_TickCount();
	}

	// never back, if the frame count were ever set back
	static DWORD last = 0;
	DWORD const frames = (DWORD)(GlobalFrameCounter > 0 ? GlobalFrameCounter : 0) * 16;

	last = frames > last ? frames : last;
	return last;
}

// The game's record of the player's body in the level.
extern DISPLAYBLOCK *Player;
// How long the last frame took, in the game's own units, where 65536 is a second.
extern int NormalFrameTime;
// How many things (creatures, doors, switches and the like) are active in the level now: the length of ActiveStBlockList.
extern int NumActiveStBlocks;
// The game's list of every active thing in the level, each as a strategy block.
extern STRATEGYBLOCK *ActiveStBlockList[];
// The game's description of the view being drawn: where the camera is and which way it looks.
extern VIEWDESCRIPTORBLOCK *Global_VDB_Ptr;
// The game's test of whether an object can be seen from a position within maxRange, with one other object not counted as being in the way.
extern int IsThisObjectVisibleFromThisPosition_WithIgnore(DISPLAYBLOCK *objectPtr, DISPLAYBLOCK *ignoredObjectPtr, VECTORCH *positionPtr, int maxRange);
extern void GetTargetingPointOfObject_Far(STRATEGYBLOCK *sbPtr, VECTORCH *targetPtr); // targeting.cpp: where the game's own soldiers aim at someone, the chest if there is one
extern void Hudson_MoveHimOnFoot(const VECTORCH &place); // hudson.cpp
extern DAMAGE_PROFILE certainDeath; // equipment.cpp: more damage than anything can take
extern bool Coop_LevelChangeIsDue(void); // pldnet.cpp
// The game's co-op code (pldnet.cpp): tells it that the change to the next level has begun.
extern void Coop_LevelChangeHasStarted(void);

// pmove.cpp's TURNSCALE: how fast he turns with the control at full
static const int kTurnsAtFull = 2000;

// The use key works on what's near the middle of his view, up to 3 m ahead and 1 m to either side (triggers.cpp). If that's further, the log says so.
static const int kUseKeyReachesAhead = 3000;

// How close counts as there, in mm
static const int kPickedUpFrom = 400;
// How near, in millimetres, he has to be to shoot at what a step names, with it in sight.
static const int kShootFrom = 6000;
// How far, in millimetres, he looks for something that can hurt him, which he deals with before the step.
static const int kFightsFrom = 12000;
// How near, in millimetres, he walks up to something before he uses claws or blades on it.
static const int kClawsReach = 2500;

// How long each thing gets, in milliseconds
static const DWORD kWaitForTheLevelToEnd = 60000;
// How long, in milliseconds, a kill step may go on shooting before he gives it up. It is the patience DoTheShooting is given for a kill step.
static const DWORD kGiveUpOnAKill = 30000;
// How long, in milliseconds, he fights one thing before it is killed for him, a cheat the log names.
static const DWORD kGiveUpOnAFight = 30000;
// How long, in milliseconds, a step that shoots at something may go on before he gives it up. It is the patience DoTheShooting is given for such a step.
static const DWORD kGiveUpOnShootingSomething = 20000;
// How long, in milliseconds, one step may take before he is moved to it, which is a cheat. stepseconds= can change it (aStepHasTakenTooLong).
static const DWORD kAStepHasTakenTooLong = 180000;
static DWORD aStepHasTakenTooLong = kAStepHasTakenTooLong;   // the same, or stepseconds='s (HudsonPlay_SetStepSeconds)
// The least time, in milliseconds, between two times his health is filled when it has run out, each of which is a cheat.
static const DWORD kLeastTimeBetweenFillingHisHealth = 1000;
// How long, in milliseconds, he stands on the place of a walk-into step for its switch to go off.
static const DWORD kStandOnAPlaceFor = 1500;
// How long, in milliseconds, a pick-up step waits for the thing to be picked up.
static const DWORD kWaitToPickUp = 6000;
// The time, in milliseconds, between two presses of the use key on the same switch.
static const DWORD kTimeBetweenPresses = 2000;
// How many times he presses the same switch before he goes on, whatever state it is in.
static const int kMostPresses = 3;
// How long, in milliseconds, a rescue move for a stuck marine goes on, other than a nudge, which has its own time.
static const DWORD kRescueLasts = 500;
static const DWORD kNudgeLasts = 150;   // a nudge left or right, or a back-up, at half his speed: about half a metre 
// How often, in milliseconds, the log says where he is while he plays.
static const DWORD kSayWhereHeIsEvery = 10000;
// How many places of the grid a search for a way looks at in one frame, so that a long search is spread over many frames.
static const int kPlacesToSearchEachFrame = 3000;

// How far above the floor he's put when he's moved, in mm, so that he's never put through it. He drops the rest of the way.
static const int kPutAboveTheFloor = 100;

// How far off his way he has to be, in mm, before he looks for a new way from where he is, and how often he does that. A fight or a fall can leave him far from it.
static const int kLookAgainIfThisFarOff = 3000;
// The most often, in milliseconds, that he may look for a new way because he is far off the one he has.
static const DWORD kLookAgainNoMoreOftenThan = 2000;

// The game's angle for a quarter of a circle, and for an eighth: past the first he's turned a long way from where he's going, and it's over when he's back within the second
static const int kBigTurnIsOver = 1024;
// A big turn is over once he is back within this much of where he is going: an eighth of a circle in the game's angle.
static const int kBigTurnEndsWithin = 512;

// What the ribbon shows. hudson_play_ribbon.h says what it is. The route is where he means to walk and the trail is where he's been. A step he's done goes dark.
static const HudsonPlayRibbonColour kRouteColour = { 255, 170, 30 };
// The colour of the trail on the ribbon: where he has been.
static const HudsonPlayRibbonColour kTrailColour = { 40, 200, 255 };
// The colour of the block that marks a step still to do.
static const HudsonPlayRibbonColour kStepToDoColour = { 60, 255, 90 };
// The colour of the block that marks a step that is done.
static const HudsonPlayRibbonColour kStepDoneColour = { 30, 110, 50 };
// The colour of the post that marks where a cheat was used.
static const HudsonPlayRibbonColour kCheatColour = { 255, 30, 30 };
static const int kRouteOffTheFloor = 90;   // above the trail, so that the route shows where they lie together
static const int kTrailOffTheFloor = 50;   // high enough off the floor that the two never fight over which is in front
// How far he walks, in millimetres, between two points of the trail.
static const int kTrailPointEvery = 500;
// The most points the trail keeps. A long run does not grow it past this.
static const size_t kTrailMostPoints = 8000;
// Half the width, in millimetres, of the block the ribbon shows at a step's place.
static const int kStepBlockHalfWidth = 300;
// The height, in millimetres, of the block the ribbon shows at a step's place.
static const int kStepBlockHeight = 1000;
// Half the width, in millimetres, of the post the ribbon shows where a cheat was used.
static const int kCheatPostHalfWidth = 200;
// The height, in millimetres, of the post the ribbon shows where a cheat was used.
static const int kCheatPostHeight = 2500;

// A second Hudson, following the first, side by side: two players side by side completing the map. How close is close enough, in mm, how often he looks for him again,
// and how far behind he has to be before he can be moved up to him, which is a cheat. When the first is moved, by a cheat of his own, the second comes too at once: a jump in where the first is,
// further than anyone runs in a frame, is that.
static const int kCloseEnoughToHim = 2500;
// How far behind the first, in millimetres, the second may be before he can be moved up to him, which is a cheat.
static const int kTooFarBehind = 12000;
// How often, in milliseconds, the second looks for where the first is.
static const DWORD kLookForHimEvery = 1500;
// A message that comes late, or several that come at once, makes the first Hudson jump on this machine as well, by as far as he ran meanwhile. In the first lift pair a stall made one of
// 8.7 m, and a hop of 18 m came after he'd stood still, so neither speed nor a small distance tells the two apart. Only a jump bigger than any stall makes counts.
static const int kHeWasMovedFurtherThan = 15000;

// The follower stays close but never on top of the first. The second aims for a spot this far behind the first and this far to one side, so that he can see past
// him. He stops walking when he's at that spot or this near the first, and if he's ever nearer than kNeverNearerThan, he steps back. A hop puts him at the same spot, on floor the grid has.
static const int kBehindHimBy = 2000;
// How far to one side of the first, in millimetres, the second aims to stand.
static const int kToOneSideBy = 800;
// How near, across the floor and in millimetres, the second has to be to the spot he aims for to count as there.
static const int kAtTheSpotWithin = 600;
// How near the first, in millimetres, the second stops walking.
static const int kStopsWithin = 1500;
// The nearest, in millimetres, the second may be to the first before he steps back.
static const int kNeverNearerThan = 1000;

// On a lift's car the two keep a metre between their squares. The first stands on the far side of the middle from where he got on, and the second gets on only if there's room for that.
static const int kGapOnACar = 1000;

// The second gets on a car with the first only if he's this near its edge when the first is wholly on it. The car goes 1.5 seconds after the first touches it, so from further away he
// wouldn't be on before it went, and he waits for the next trip instead.
static const int kJoinTheRideFromWithin = 3000;

// When the grid knows no way from the second to the first, but the first is this near and on much the same level, the second walks straight at him, as a player would. A lift's car is such a place.
static const int kWalkStraightAtHimWithin = 8000;
// How near in height, in millimetres, two places have to be to count as the same level.
static const int kSameLevelWithin = 1000;

// Waiting for each other, with the rule that they cheat the least amount possible and, if not hard, wait for each other. The first stops for the second when the second is
// far behind, and before a switch, until the second is beside him, so that both go through together. He waits this long at most and then goes on. The second is only moved up to him after
// being too far behind for longer than that, so that a wait always comes first.
static const int kWaitWhenFurtherThan = 8000;
static const int kBesideHim = 4000;    // within about 4 m, before each new leg
// How near, in millimetres, the first must be to a press or walk-into step for the wait for the second before its switch to apply.
static const int kWaitBeforeTheStepWithin = 6000;
// The longest, in milliseconds, the first waits for the second before he goes on.
static const DWORD kWaitAtMost = 20000;
// How long, in milliseconds, after a wait ran out the first may wait again.
static const DWORD kWaitAgainAfter = 10000;
// How long, in milliseconds, the second may be too far behind before he is moved up to the first: longer than the first waits, so that a wait always comes first.
static const DWORD kCatchUpAfter = kWaitAtMost + 5000;

// How often each machine looks at the step's switches and the lifts, to say when one changes. The two logs say the same if the two games agree.
static const DWORD kLookAtWhatsWatchedEvery = 250;

// A fall further than this is said, because a fall down a lift's shaft is what the lift test looks for
static const int kSayAFallOfMoreThan = 2000;

// Riding a lift. See "Riding a lift" further down for how it goes.
static const int kMostLifts = 64;                    // more than any stock level has: invasion has 5
static const int kLandingWithin = 500;               // how near in height a landing's floor has to be to where the top of the car stops
// How far past the edge of a lift's car, in millimetres, the landing beside it is looked for.
static const int kLookForTheLandingPastTheEdge = 700;
static const int kLandingClearOfTheCar = 200;        // between his square and the car's, on a landing
static const int kTheCarIsLevelWithin = 60;          // how near its end the car has to be to count as stopped there. It snaps to its end when it stops
static const int kMostLiftsInARow = 3;               // how many lifts one plan can chain together
// The most rides on lifts one step may take.
static const int kMostRidesForAStep = 6;
// The longest, in milliseconds, he waits for a lift's car to come before he gives up the ride.
static const DWORD kWaitForTheCarAtMost = 40000;
// The longest, in milliseconds, he takes to get onto the car before he waits for it again.
static const DWORD kGetOnAtMost = 6000;
// The longest, in milliseconds, a ride may take before he gives it up.
static const DWORD kRideAtMost = 30000;
// The longest, in milliseconds, he takes to get off the car before he gives the ride up.
static const DWORD kGetOffAtMost = 6000;
// How often, in milliseconds, the second looks again for a lift that helps him.
static const DWORD kTheSecondPlansNoMoreOftenThan = 5000;

// The lift test's lines: one for each body near a lift this often. Near is above its shaft with this much to spare on every side, and from this far over its top stop to this far
// under its bottom one. They're what a reader of the two machines' logs needs for the lift test's rules, set on 2026-11-07: nobody falls down a shaft (no fall damage near a
// lift, and no drop of more than a metre between two of these lines while off the car), nobody is moved by a cheat near a lift, he steps on only when the car is level with
// his landing, and the car stops at the same heights on both machines. That reader isn't in the repository yet: tools/hudson/read-play-pair.js reads the other lift lines and
// leaves these out.
static const DWORD kSayWhereEachIsNearALiftEvery = 100;
// How far past the sides of a lift's shaft, in millimetres, a body counts as near it.
static const int kNearALiftAcross = 3000;
// How far above the car's top stop and below its bottom one, in millimetres, a body counts as near the lift.
static const int kNearALiftUpOrDown = 2000;

// What he is doing with the step he is on: waiting for the grid, starting a step, finding the way, walking, doing the step, having finished the list, or stopped.
enum Phase
{
	kWaitingForTheGrid,
	kStartingAStep,
	kFindingTheWay,
	kWalking,
	kDoingTheStep,
	kFinishedTheList,
	kStopped
};

// The level's list of steps, in the order he does them.
static std::vector<HudsonPlayStep> steps;
// Which of the steps he is on.
static size_t stepAt = 0;
// Which Phase he is in.
static Phase phase = kWaitingForTheGrid;
// The way he follows now: the points of the grid from where he was to where the step is, or as far as the grid knows.
static std::vector<HudsonGridPoint> way;
// How far along way he has got.
static size_t wayAt = 0;
// True when way reaches the step's place, and false when it only goes as far as the grid knows a way.
static bool wayGoesAllTheWay = false;
// When the present phase began, by his clock.
static DWORD phaseStartedAt = 0;
// When he began to shoot at what the step names, or 0 before.
static DWORD shootingStartedAt = 0;
// How the thing the step is about was before he did the step, in words, to say whether it changed.
static std::string stateBefore;
// How many times he has pressed the use key for this step.
static int pressesTried = 0;
// When he last pressed the use key, by his clock.
static DWORD lastPressAt = 0;
// How many steps have worked so far, for the result.
static int stepsThatWorked = 0;

// Where he was when he was last seen to move any distance, so that standing still can be told.
static VECTORCH placeLastSeenAt = { 0, 0, 0 };
// When he last moved far enough from placeLastSeenAt, by his clock.
static DWORD placeLastChangedAt = 0;
// How many times in a row he has been stuck at the same place, which decides how the next rescue goes.
static int timesStuckHere = 0;
// The move that is being used to get him unstuck now.
static HudsonPlayRescue rescue = kHudsonPlayFindTheWayAgain;
// When the present rescue move ends, by his clock.
static DWORD rescueUntil = 0;
// When the log last said where he is.
static DWORD saidWhereAt = 0;

// True for the second of two Hudsons, who follows the first and has no steps of his own.
static bool following = false;
// The other Hudson's body, when this one is the second and has found it, or 0.
static const STRATEGYBLOCK *otherPlayer = 0;
// When the second last looked for the first, by his clock.
static DWORD lookedForHimAt = 0;
static DWORD farBehindSince = 0;      // 0 while he isn't too far behind
// True while the second walks straight at the first because the grid has no way to him.
static bool walkingStraightAtHim = false;
static bool lookAgainNextFrame = false;   // he's been moved, at the end of this frame, and the way on is looked for from where he lands

// The first Hudson waiting for the second. waitingSince is 0 while he isn't. After a wait that ran out he doesn't wait again until the second has been beside him, or he'd wait for ever.
static DWORD waitingSince = 0;
static bool legWaitIsDue = false;        // the first waits for the second to be beside him before he sets off on a new leg: each step, after a ride, after he's moved
static bool switchWaitIsDue = false;     // and before the step's switch, once
static DWORD firstLastMovedAt = 0;       // when the first Hudson last moved, as this machine sees him
static VECTORCH rideSpot = { 0, 0, 0 };  // where on the car he stands to ride
// False after a wait ran out, until the second has been beside him, so that the first does not wait for ever.
static bool mayWaitAgain = true;
// When the last wait for the second ran out, by his clock.
static DWORD waitRanOutAt = 0;
// How many times the first has waited for the second, for the result.
static int waitsDone = 0;
// How long the first has waited for the second in all, in milliseconds, for the result.
static DWORD waitedMilliseconds = 0;

// What each machine watches, to say when it changes: the switch or whatever else each step is about, and every lift. The second Hudson has the list only for this.
static std::vector<HudsonPlayStep> watchedSteps;
// How each thing that is watched was the last time anyone looked, by its name, so that a change is said once.
static std::map<std::string, std::string> watchedStates;
// When the watched things were last looked at, by the tick clock.
static DWORD lookedAtWhatsWatchedAt = 0;
// True once the log has said that he is on a lift, so it is said once for each time.
static bool saidHesOnALift = false;
static bool heWasJustMoved = false;   // the first Hudson was moved by a cheat, and the second hasn't done anything about it yet
static int gunToHold = 0;             // playgun=: the slot of the gun he's given, or 0
static bool holdingFire = false;      // HudsonPlay_HoldFire: under the lane probe's watch he never fights (probe v3)
static bool throwingFlares = false;   // HudsonPlay_ThrowFlares: flares=yes
static int flaresAtAliens = 0;        // the flares that went, at aliens
static bool aimingAtTheNearest = false;      // HudsonPlay_AimAtTheNearest: aimnearest=yes
static bool holdingHisGround = false;        // HudsonPlay_HoldHisGround: holdground=yes
static bool crouchingAnywhere = false;       // HudsonPlay_CrouchAnywhere: crouchanywhere=yes
static bool doorWalls = false;               // HudsonPlay_DoorWalls: doorwalls=yes
static bool ribbonOff = false;               // HudsonPlay_RibbonOff: ribbon=off
static bool showingStatus = false;           // HudsonPlay_ShowStatus: status=on
static int rearGuardWithin = 0;              // HudsonPlay_RearGuard: rearguard=MM
static char statusLine[200] = "";            // what it says this frame
static DWORD waitingForAWayAt = 0;           // the last frame WaitForAWay ran, for the status line
static std::string shutDoorsSaid;           // the shut doors as last given to his grid, so a change is seen
static STRATEGYBLOCK const *aimedAt = 0;     // the alien his view is on, for the lane probe's AIM line
// How far, in millimetres, the alien his view is on is from him, for the lane probe's AIM line.
static int aimedAtDistance = 0;
// Whether he sees the alien his view is on, for the lane probe's AIM line.
static bool aimedAtSeen = false;
static char const *holdWord = "-";           // "-", "stand" or "back", for the AIM line
// How many times he has held his ground against an alien ahead of him (holdground=).
static int holdsMade = 0;
static int shootingWithin = 0;               // HudsonPlay_ShootWithin: shootwithin=
static unsigned long shootingDelay = 0;      // shootdelay=
static bool bursting = false, burstWaiting = false;   // a burst going on; one ended and not yet taken for the SHOT line
// The thing the present or last burst of fire was at.
static STRATEGYBLOCK const *burstAt = 0;
static char burstName[SB_NAME_LENGTH];         // its strategy name: SB_NAME_LENGTH bytes, not text, compared as bytes only
static std::string burstTitle;                // what the log calls it (HudsonStrategies_Title), taken when the burst began
static bool burstAtAHugger = false;           // and whether it was at a facehugger, for the SHOT line
// The present or last burst: how far, in millimetres, the thing was when it began, and its health then and at the burst's last frame (the game's 16.16).
static int burstDistance = 0, burstHealthBefore = 0, burstHealthAfter = 0;
// True when the thing the last burst was at died.
static bool burstDied = false;
// True once the gun that playgun= names has been given to him.
static bool gunGiven = false;
// True once that gun is the one he holds.
static bool gunInHand = false;
// The weapon slot the log last said he holds, so that a change is said once.
static int gunSlotSaid = -2;

// Each platform lift in the level, as the riding needs it. Its car's x and z never change, only its height (bh_platform_lift.cpp). The end at the top is 0 and the bottom 1.
struct LiftEnd
{
	int carY;                     // the car's own y when it's stopped at this end
	int standY;                   // where his feet are on top of it then: the car's y plus the top of its shape
	bool hasLanding;
	HudsonGridPoint landing;      // the floor beside the shaft at this end
};

// A platform lift in the level as riding needs it: its car, where the car's middle is, its size, and what each end of the shaft is like.
struct Lift
{
	STRATEGYBLOCK const *car;
	int middleX, middleZ;         // the middle of the car seen from above, from its shape. Its turn, if it has one, is left out
	int halfWidth;                // half of its narrower side
	int halfX, halfZ;             // half of each of its sides: a car is a box, so its corners reach further than halfWidth
	LiftEnd ends[2];
};

// Every lift in the level, found once.
static std::vector<Lift> lifts;

// Further down, with the rest of the lifts
static bool OverTheCar(Lift const &lift, VECTORCH const &place, int toSpare = 0);
// Whether a place is over a lift's car that is not level with the given height of feet. Declared here, defined further down.
static bool OverACarThatIsntLevelWith(VECTORCH const &place, int feetY);
// Whether he is standing on a car that is moving. Declared here, defined further down.
static bool OnACarThatsMoving();
// True once the level's lifts have been found.
static bool liftsAreKnown = false;
static std::map<int, std::vector<uint8_t> > reachedFromALanding;   // what can be walked to from each landing, by lift number times 2 plus the end. The grid never changes, so neither does this

// Where a ride on a lift has got to: not riding, walking to the lift, waiting for the car, getting on, riding, or getting off.
enum RideStage
{
	kNotRiding,
	kWalkingToTheLift,
	kWaitingForTheCar,
	kGettingOn,
	kRiding,
	kGettingOff
};

// Which RideStage he is in.
static RideStage rideStage = kNotRiding;
// Which of the lifts he rides, or -1 for none.
static int rideLift = -1;
static int rideFrom = 0;              // the end he gets on at
// When the present RideStage began, by his clock.
static DWORD rideStageAt = 0;
static bool noLiftHelps = false;      // the last plan found none. The first doesn't plan again on this step, and the second waits a while
// When a ride was last planned, by his clock, so that a plan is not made again at once.
static DWORD plannedARideAt = 0;
// How many rides this step has taken so far.
static int ridesThisStep = 0;
// How many rides he has finished in all, for the result.
static int ridesDone = 0;

// True when the ribbon is shown: the route he means to walk, the trail he has walked and the blocks for the steps.
static bool ribbonIsOn = false;
// Where he has been, as points on the grid, for the ribbon.
static std::vector<HudsonGridPoint> trail;
// Where each cheat was used, for the ribbon's posts.
static std::vector<HudsonGridPoint> cheatPlaces;

// True when he walked on the last frame, which is what the count of straying counts from.
static bool walkedLastFrame = false;
// How far, in millimetres, he is now from the way he follows.
static int offTheWayNow = 0;
// True when he is on the way he follows, and not on the other side of something from it.
static bool onTheWayNow = true;
// How many big turns (more than a quarter of a circle off where he is going) he has made, for the result.
static int bigTurns = 0;
// True while a big turn is going on.
static bool inABigTurn = false;
// When he last looked for a new way because he was far off his way, by his clock.
static DWORD lookedAgainBecauseOffAt = 0;
// How well he's following his way, for the run's result
static double strayAdded = 0.0;
// How many frames he has been walking, for the average of how far he strays.
static int strayFrames = 0;
// The farthest, in millimetres, he has been from his way.
static int strayMost = 0;
// How many times he has been stuck, for the result.
static int stuckTimes = 0;
// How long he has been stuck in all, in milliseconds, for the result.
static DWORD stuckMilliseconds = 0;
// When the last frame was, by his clock, so that a frame's length can be told.
static DWORD lastFrameAt = 0;

// When the log last said something every second, by his clock.
static DWORD saidThisSecondAt = 0;
// How many of those once-a-second lines have been said.
static int secondsSaid = 0;
static int movedEachWay[3] = { 0, 0, 0 };     // SayHisSpeeds: mm walked forwards, sideways and backwards of his facing, by HudsonPlayMoveKind
static int secondsEachWay[3] = { 0, 0, 0 };   // and the seconds of it
static int secondsBackTurning = 0, movedBackTurning = 0;   // the backward seconds with a turn over 90 degrees, and how far they went (inertia; the run 235943)
static int facingXASecondAgo = 0, facingZASecondAgo = 65536;   // his facing at the last second's line, for its turn
// Where he was at the last of those lines, for how far he moved in a second.
static VECTORCH placeASecondAgo = { 0, 0, 0 };

// How many cheats have been used, for the result.
static int cheatsUsed = 0;
// When the present step began, by his clock.
static DWORD stepStartedAt = 0;
static int targetHealthAtStart = 0;   // the step's target's health when the step began (HudsonPlay_TargetIsGone)
// True when he has been moved to this step by a cheat.
static bool movedToThisStep = false;
// True when he is to be moved, at the end of this frame, to moveHimTo.
static bool moveIsWanted = false;
// Where he is to be moved at the end of the frame.
static VECTORCH moveHimTo = { 0, 0, 0 };
// His health when he started, which is what is filled back when it runs out.
static int healthAtTheStart = 0;
// When his health was last filled, by his clock.
static DWORD filledHisHealthAt = 0;

// The exit code he stopped with.
static int endCode = 0;
// The words that say why he stopped.
static const char *endWords = "";

// The name of the room a thing is in, or a word that says it is in none.
static std::string RoomOf(const STRATEGYBLOCK *block)
{
	return block && block->containingModule && block->containingModule->name ? block->containingModule->name : "(no room)";
}

// A place in the log's words, millimetres, y down
static std::string PlaceWords(VECTORCH const &v)
{
	return std::to_string(v.vx) + " " + std::to_string(v.vy) + " " + std::to_string(v.vz);
}

// Writes one line in the log about the step he is on: its number, where he is, and what is said.
static void SayAboutTheStep(std::string const &what)
{
	char line[300];
	VECTORCH const here = Player->ObStrategyBlock->DynPtr->Position;
	int const stepNumber = stepAt < steps.size() ? (int)stepAt + 1 : (int)steps.size();

	if (following)
	{
		_snprintf(line, sizeof(line) - 1, "play: following: %s, at %d %d %d in room ", what.c_str(), here.vx, here.vy, here.vz);
	}
	else
	{
		_snprintf(line, sizeof(line) - 1, "play: step %d of %d: %s, at %d %d %d in room ", stepNumber, (int)steps.size(), what.c_str(), here.vx, here.vy, here.vz);
	}

	line[sizeof(line) - 1] = 0;
	LogString(std::string(line) + RoomOf(Player->ObStrategyBlock));
}

// The words for a kind of step, as the log says it (press, walk into, pick up, destroy and so on).
static char const *KindWord(HudsonPlayKind kind)
{
	switch (kind)
	{
		case kHudsonPlayPress: return "press";
		case kHudsonPlayWalkInto: return "walk into";
		case kHudsonPlayPickUp: return "pick up";
		case kHudsonPlayDestroy: return "destroy";
		case kHudsonPlayGoTo: return "go to";
		case kHudsonPlayMoveTo: return "be moved to";
		case kHudsonPlayDrop: return "drop to";
		case kHudsonPlayJumpUp: return "jump up onto";
		default: return "kill";
	}
}

// The words for the step he is on, for the log: its kind and its name. For the second, the other Hudson.
static std::string StepTitle()
{
	if (following)
	{
		return "the other Hudson";
	}

	return std::string(KindWord(steps[stepAt].kind)) + " " + steps[stepAt].name;
}

// Stops him: remembers the exit code and the words that say why.
static void Stop(int code, const char *words)
{
	phase = kStopped;
	endCode = code;
	endWords = words;
}

// Goes on to the next step, counting the one just finished as having worked if it did.
static void NextStep(bool itWorked)
{
	if (itWorked)
	{
		stepsThatWorked++;
	}

	stepAt++;
	phase = stepAt < steps.size() ? kStartingAStep : kFinishedTheList;
	phaseStartedAt = HisClock();
}

// The straight distance, in millimetres, between two places.
static int DistanceTo(VECTORCH const &from, VECTORCH const &to)
{
	double const x = (double)to.vx - from.vx, y = (double)to.vy - from.vy, z = (double)to.vz - from.vz;

	return (int)sqrt(x * x + y * y + z * z);
}

// The place of the step he is on, as a point.
static VECTORCH StepPlace()
{
	HudsonPlayStep const &step = steps[stepAt];
	VECTORCH const place = { step.x, step.y, step.z };

	return place;
}

// Where something is now. What's being drawn has an exact place, what can move has one in the game's sums, and failing both there's the place on the list.
static VECTORCH WhereItIs(const STRATEGYBLOCK *target, VECTORCH const &fromTheList)
{
	if (target && target->SBdptr)
	{
		return target->SBdptr->ObWorld;
	}

	if (target && target->DynPtr)
	{
		return target->DynPtr->Position;
	}

	return fromTheList;
}

// ---- Cheats. Each one is counted and logged, with where he was and why.

// Counts and logs a cheat, with where he was and why, and keeps the place for the ribbon.
static void SayTheCheat(std::string const &what, std::string const &why)
{
	char number[20];
	VECTORCH const placeNow = Player->ObStrategyBlock->DynPtr->Position;
	HudsonGridPoint const cheatPlace = { placeNow.vx, placeNow.vy, placeNow.vz };

	cheatPlaces.push_back(cheatPlace);
	cheatsUsed++;
	_snprintf(number, sizeof(number) - 1, "%d", cheatsUsed);
	number[sizeof(number) - 1] = 0;
	SayAboutTheStep(std::string("cheat ") + number + ": " + what + ", because " + why + ", t=" + std::to_string((unsigned long)Platform_Milliseconds()));
}

// Asks for him to be moved to a place on the floor. It happens at the end of the frame, because moving him changes which rooms are loaded, and that can't happen while
// the game is part way through running everything in them.
static void MoveHimToTheFloorAt(HudsonGridPoint const &point, std::string const &why, DWORD now)
{
	VECTORCH const place = { point.x, point.y - kPutAboveTheFloor, point.z };

	SayTheCheat("he's moved " + std::to_string(DistanceTo(Player->ObStrategyBlock->DynPtr->Position, place)) + " mm to " + std::to_string(place.vx) + " " + std::to_string(place.vy) + " " + std::to_string(place.vz), why);
	moveHimTo = place;
	moveIsWanted = true;
	legWaitIsDue = true;
	placeLastSeenAt = place;
	placeLastChangedAt = now;
	rescueUntil = 0;
}

// Finds the floor nearest a place: asked for a way from there to itself, the grid gives back that bit of floor. False if it has none near. It's there already, so this takes one look, and
// the limit is only so that nothing here can run for ever.
static bool FindTheFloorNear(VECTORCH const &place, HudsonGridPoint *floor)
{
	HudsonGrid &grid = HudsonNav_TheGridToSearch();
	HudsonGridSearch search = kHudsonGridSearching;

	grid.StartSearch(place.vx, place.vy, place.vz, place.vx, place.vy, place.vz);

	for (int tries = 0; tries < 100 && search == kHudsonGridSearching; tries++)
	{
		search = grid.Work(kPlacesToSearchEachFrame);
	}

	if (search != kHudsonGridFound || grid.Way().empty())
	{
		return false;
	}

	*floor = grid.Way().back();
	return true;
}

// Puts him on the floor nearest the step, once for each step. If there's none, he's left where he is, because being put at the place on the list could put him inside a wall. A walk-in
// switch is different: it's a box of air, and that place is inside it, as long as it's in a room. He just falls from there.
// Is there floor behind him to back up onto: a grid floor about 700 mm behind him, at his height (a step up or down at most)?
static bool FloorBehindHim()
{
	DYNAMICSBLOCK const *const dyn = Player->ObStrategyBlock->DynPtr;
	VECTORCH const behind = { dyn->Position.vx - (int)((double)dyn->OrientMat.mat31 * 700.0 / 65536.0), dyn->Position.vy,
		dyn->Position.vz - (int)((double)dyn->OrientMat.mat33 * 700.0 / 65536.0) };
	HudsonGridPoint floor;

	if (!FindTheFloorNear(behind, &floor))
	{
		return false;
	}

	double const acrossX = (double)floor.x - behind.vx, acrossZ = (double)floor.z - behind.vz;

	return sqrt(acrossX * acrossX + acrossZ * acrossZ) <= 400.0 && floor.y - dyn->Position.vy <= kHudsonPlayPointReachedUpOrDown &&
		dyn->Position.vy - floor.y <= kHudsonPlayPointReachedUpOrDown;
}

// A floor of his grid by a switch, within the use key's reach and not under or on it: of 8 places 1.2 m round it, the floors 0.5 to 2.5 m across from it and
// at or under its height (2.5 m at most), the nearest to him. The 22:26 run's step limit put him at opslev01's own point, in its console
static bool NearTheSwitchNotOnIt(VECTORCH const &place, HudsonGridPoint *best)
{
	static const int kRound[8][2] = { { 10, 0 }, { -10, 0 }, { 0, 10 }, { 0, -10 }, { 7, 7 }, { 7, -7 }, { -7, 7 }, { -7, -7 } };
	VECTORCH const here = Player->ObStrategyBlock->DynPtr->Position;
	bool found = false;
	double nearest = 0.0;

	for (int i = 0; i < 8; i++)
	{
		VECTORCH const probe = { place.vx + kRound[i][0] * 120, place.vy, place.vz + kRound[i][1] * 120 };
		HudsonGridPoint floor;

		if (!FindTheFloorNear(probe, &floor))
		{
			continue;
		}

		double const acrossX = (double)floor.x - place.vx, acrossZ = (double)floor.z - place.vz;
		double const across = sqrt(acrossX * acrossX + acrossZ * acrossZ);
		int const under = floor.y - place.vy;   // y goes down: the floor under the switch is the larger

		if (across < 500.0 || across > 2500.0 || under < -500 || under > 2500)
		{
			continue;
		}

		double const toHimX = (double)floor.x - here.vx, toHimZ = (double)floor.z - here.vz;
		double const toHim = sqrt(toHimX * toHimX + toHimZ * toHimZ);

		if (!found || toHim < nearest)
		{
			found = true;
			nearest = toHim;
			*best = floor;
		}
	}

	return found;
}

// A cheat: moves him to the place of the step, or to where the thing it names is, on a floor point of his grid, and says why.
static void MoveHimToTheStep(std::string const &why, DWORD now)
{
	movedToThisStep = true;

	HudsonPlayStep const &step = steps[stepAt];
	VECTORCH place = step.kind == kHudsonPlayWalkInto || step.kind == kHudsonPlayGoTo ? StepPlace() : WhereItIs(HudsonStrategies_Find(step.name.c_str()), StepPlace());
	HudsonGridPoint floor;

	// a switch: on the floor by it, within the use key's reach, not on it
	if (step.kind == kHudsonPlayPress && NearTheSwitchNotOnIt(place, &floor))
	{
		MoveHimToTheFloorAt(floor, why + ", for " + StepTitle() + " (by it, not on it)", now);
	}
	else if (FindTheFloorNear(place, &floor))
	{
		MoveHimToTheFloorAt(floor, why + ", for " + StepTitle(), now);
	}
	else if (step.kind == kHudsonPlayWalkInto && ModuleFromPosition(&place, (MODULE *)0))
	{
		// The height is given as if it were a floor, because being put above a floor is taken off again
		HudsonGridPoint const insideTheBox = { place.vx, place.vy + kPutAboveTheFloor, place.vz };

		MoveHimToTheFloorAt(insideTheBox, why + ", and into " + StepTitle() + ", which has no floor near it", now);
	}
	else
	{
		SayAboutTheStep("he'd have been moved to " + StepTitle() + ", because " + why + ", but the grid has no floor near it");
		return;
	}

	way.clear();
	wayAt = 0;
	wayGoesAllTheWay = true;
}

// Stuck, and everything else has failed: a hop along his way. He's only stuck while he has a way to walk, so there's always a point to hop to.
static void HopHimAlongHisWay(std::string const &why, DWORD now)
{
	wayAt = HudsonPlay_PointToHopTo(way, wayAt, kHudsonPlayHopAtLeast);
	MoveHimToTheFloorAt(way[wayAt], why, now);
}

// Kills it where it stands
static void KillItForHim(STRATEGYBLOCK *target, std::string const &name, std::string const &why)
{
	SayTheCheat(name + " is killed for him", why);
	CauseDamageToObject(target, &certainDeath, ONE_FIXED, NULL);
}

// Is a facehugger on his face (FHNS_Attack, after him)? It kills him there, again each FACEHUGGER_NEARATTACKTIME, and in the real game that's his death whatever his
// health. For the refill's cause and the lane probe's LATCH line
bool HudsonPlay_AHuggerIsOnHim()
{
	if (!Player || !Player->ObStrategyBlock)
	{
		return false;
	}

	for (int i = 0; i < NumActiveStBlocks; i++)
	{
		STRATEGYBLOCK const *const block = ActiveStBlockList[i];

		if (block && block->I_SBtype == I_BehaviourFaceHugger && block->SBdataptr)
		{
			FACEHUGGER_STATUS_BLOCK const *const hugger = (FACEHUGGER_STATUS_BLOCK const *)block->SBdataptr;

			if (hugger->nearBehaviourState == FHNS_Attack && (!hugger->Target || hugger->Target == Player->ObStrategyBlock))
			{
				return true;
			}
		}
	}

	return false;
}

// He can't die in this run. A player would have, so every time his health runs out it's counted and logged, and it's filled up again. In something that kills every frame, it's
// only counted once a second, so that the log can still be read.
static void KeepHimAlive(PLAYER_STATUS *status, DWORD now)
{
	STRATEGYBLOCK *const me = Player->ObStrategyBlock;

	status->IsImmortal = 1;

	if (healthAtTheStart <= 0)
	{
		healthAtTheStart = me->SBDamageBlock.Health;
	}

	if (me->SBDamageBlock.Health <= 0 && now - filledHisHealthAt >= kLeastTimeBetweenFillingHisHealth)
	{
		filledHisHealthAt = now;
		SayTheCheat("his health is filled up again", HudsonPlay_AHuggerIsOnHim() ? "a facehugger is on his face, and a player would be dead here" :
			"it ran out, and a player would be dead here");
		me->SBDamageBlock.Health = healthAtTheStart;
		status->Health = healthAtTheStart;
	}
}

// ---- What he does with his hands and feet. These are the fields the keyboard and mouse fill in.

// Turns him a little towards a place across the floor, with the turning control the keyboard and mouse would fill in.
static void TurnTowards(PLAYER_STATUS *status, DYNAMICSBLOCK const *dyn, int toX, int toZ)
{
	int const angle = HudsonPlay_AngleToTurn(dyn->OrientMat.mat31, dyn->OrientMat.mat33, toX, toZ);
	int const control = HudsonPlay_TurnControl(angle, kTurnsAtFull, NormalFrameTime);

	status->Mvt_TurnIncrement = control;

	if (control > 0)
	{
		status->Mvt_InputRequests.Flags.Rqst_TurnRight = 1;
	}
	else if (control < 0)
	{
		status->Mvt_InputRequests.Flags.Rqst_TurnLeft = 1;
	}
}

// Tilts his view at a point, measured from the camera, which is where the use key and the gun look from. The game keeps the view's tilt in this one number, the same way a mouse moves it.
static void LookUpOrDownAt(PLAYER_STATUS *status, VECTORCH const &point)
{
	VECTORCH const eyes = Global_VDB_Ptr->VDB_World;
	float const acrossX = (float)(point.vx - eyes.vx), acrossZ = (float)(point.vz - eyes.vz);
	float const across = sqrtf(acrossX * acrossX + acrossZ * acrossZ);

	status->ViewPanX = ((int)(atan2f((float)(point.vy - eyes.vy), across) * (float)kHudsonPlayWholeTurn / 6.2831853f)) & (kHudsonPlayWholeTurn - 1);
}

// He crouches where only a crouched marine fits, measured on his grid (HudsonGrid::OnlyCrouchedFits) where he is and a stride ahead, the way he's going. Not by a room's
// airduct flag:, "hudson doesn't need to follow
// that flag". The game's own marines still crawl by it (bh_marine.cpp, unchanged). Changed 2026-11-20 for the AvP port.
static const int kLowCeilingLookAhead = 600;   // mm

// Makes him crouch where only a crouched marine fits, at his place or a little way ahead of him.
static void CrouchWhereItsLow(PLAYER_STATUS *status)
{
	HudsonGrid const &grid = HudsonNav_TheGrid();
	DYNAMICSBLOCK const *const dyn = Player->ObStrategyBlock->DynPtr;

	if (!dyn || !grid.Ready())
	{
		return;
	}

	// the way he's going: his speed's, or, standing, the way he faces
	VECTORCH const here = dyn->Position;
	double wayX = (double)dyn->LinVelocity.vx, wayZ = (double)dyn->LinVelocity.vz;
	double length = sqrt(wayX * wayX + wayZ * wayZ);

	if (length < 100.0)
	{
		wayX = (double)dyn->OrientMat.mat31;
		wayZ = (double)dyn->OrientMat.mat33;
		length = sqrt(wayX * wayX + wayZ * wayZ);
	}

	int const aheadX = length > 0.0 ? here.vx + (int)(wayX * kLowCeilingLookAhead / length) : here.vx;
	int const aheadZ = length > 0.0 ? here.vz + (int)(wayZ * kLowCeilingLookAhead / length) : here.vz;

	if (grid.OnlyCrouchedFits(here.vx, here.vy, here.vz) || grid.OnlyCrouchedFits(aheadX, here.vy, aheadZ))
	{
		status->Mvt_InputRequests.Flags.Rqst_Crouch = 1;
	}
}

// The game walks at a run unless a key says otherwise, so this is all a walk needs. How hard: see HudsonPlay_WalkControl.
static void WalkForward(PLAYER_STATUS *status, int howHard = ONE_FIXED)
{
	status->Mvt_InputRequests.Flags.Rqst_Forward = 1;
	status->Mvt_MotionIncrement = howHard;
	walkedLastFrame = true;
	CrouchWhereItsLow(status);
}

// He goes where the way goes, with forward and sidestep together, whichever way he's facing, and his view swings round after him. So putting his feet right doesn't need him to look round.
static void SteerAlongTheWay(PLAYER_STATUS *status, DYNAMICSBLOCK const *dyn, HudsonPlayAim const &aim)
{
	double const toX = (double)aim.x - dyn->Position.vx, toZ = (double)aim.z - dyn->Position.vz;
	double const length = sqrt(toX * toX + toZ * toZ);

	if (length < 1.0)
	{
		return;
	}

	// How much of the direction is in front of him and how much to his right, from which way his body points. The game's sums use 65536 for one.
	double const ahead = (toX * dyn->OrientMat.mat31 + toZ * dyn->OrientMat.mat33) / (65536.0 * length);
	double const side = (toX * dyn->OrientMat.mat11 + toZ * dyn->OrientMat.mat13) / (65536.0 * length);

	// He slows for a bend coming up, by how far the way ahead turns from where he's heading now
	int const bend = HudsonPlay_AngleToTurn((int)(toX * 65536.0 / length), (int)(toZ * 65536.0 / length), aim.furtherX - aim.x, aim.furtherZ - aim.z);
	int forwardControl = 0, sideControl = 0;

	// rearguard=: he sprints, with no slowing for bends 
	HudsonPlay_WalkControls(ahead, side, rearGuardWithin > 0 ? ONE_FIXED : HudsonPlay_WalkControl(bend), &forwardControl, &sideControl);

	status->Mvt_MotionIncrement = forwardControl;
	status->Mvt_SideStepIncrement = sideControl;

	if (forwardControl > 0)
	{
		status->Mvt_InputRequests.Flags.Rqst_Forward = 1;
	}
	else if (forwardControl < 0)
	{
		status->Mvt_InputRequests.Flags.Rqst_Backward = 1;
	}

	if (sideControl > 0)
	{
		status->Mvt_InputRequests.Flags.Rqst_SideStepRight = 1;
	}
	else if (sideControl < 0)
	{
		status->Mvt_InputRequests.Flags.Rqst_SideStepLeft = 1;
	}

	CrouchWhereItsLow(status);
	walkedLastFrame = true;

	// His view goes after where the way is heading, a share each frame
	int const lookX = aim.furtherX - dyn->Position.vx, lookZ = aim.furtherZ - dyn->Position.vz;
	int const toLook = HudsonPlay_AngleToTurn(dyn->OrientMat.mat31, dyn->OrientMat.mat33, lookX, lookZ);
	int const control = HudsonPlay_TurnControl(toLook / kHudsonPlayViewTurnsOneIn, kTurnsAtFull, NormalFrameTime);

	status->Mvt_TurnIncrement = control;

	if (control > 0)
	{
		status->Mvt_InputRequests.Flags.Rqst_TurnRight = 1;
	}
	else if (control < 0)
	{
		status->Mvt_InputRequests.Flags.Rqst_TurnLeft = 1;
	}

	status->ViewPanX = 0;

	// For the run's result: how many times he's been facing more than a quarter of a circle from where he's going
	int const offHeading = toLook < 0 ? -toLook : toLook;

	if (!inABigTurn && offHeading > kBigTurnIsOver)
	{
		inABigTurn = true;
		bigTurns++;
	}
	else if (inABigTurn && offHeading < kBigTurnEndsWithin)
	{
		inABigTurn = false;
	}
}

// ---- A fight. Anything that could hurt him, that he can see, comes before the step.

// What a second player sees of anything the host runs is a ghost of it, and the ghost knows what it's a ghost of
static AVP_BEHAVIOUR_TYPE WhatItReallyIs(const STRATEGYBLOCK *block)
{
	return block->I_SBtype == I_BehaviourNetGhost && block->SBdataptr ? ((NETGHOSTDATABLOCK const *)block->SBdataptr)->type : block->I_SBtype;
}

// True when a thing is something that can hurt him: an alien, a facehugger, a queen and so on, as the thing really is even when it is a ghost.
static bool IsAgainstHim(const STRATEGYBLOCK *block)
{
	switch (WhatItReallyIs(block))
	{
		case I_BehaviourAlien:
		case I_BehaviourPredatorAlien:
		case I_BehaviourFaceHugger:
		case I_BehaviourQueenAlien:
			return AvP.PlayerType != I_Alien;

		case I_BehaviourMarine:
		case I_BehaviourSeal:
			return AvP.PlayerType != I_Marine;

		case I_BehaviourPredator:
			return AvP.PlayerType != I_Predator;

		case I_BehaviourXenoborg:
		case I_BehaviourAutoGun:
			return true;

		default:
			return false;
	}
}

// True when a thing is gone, or has no health left, or is an alien that is dormant or awakening. A ghost counts as up for as long as it is there, because how it is doing is known on the host.
static bool IsAsleepOrDead(const STRATEGYBLOCK *block)
{
	if (block->SBflags.please_destroy_me)
	{
		return true;
	}

	// How a ghost is doing is known on the host, so as long as it's there it counts as up
	if (block->I_SBtype == I_BehaviourNetGhost)
	{
		return false;
	}

	if (block->SBDamageBlock.Health <= 0)
	{
		return true;
	}

	if (block->I_SBtype == I_BehaviourAlien)
	{
		ALIEN_STATUS_BLOCK const *const alien = (ALIEN_STATUS_BLOCK *)block->SBdataptr;

		return alien->BehaviourState == ABS_Dormant || alien->BehaviourState == ABS_Awakening;
	}

	return false;
}

// A facehugger he can shoot: not one on his face already (bh_facehugger.cpp stops drawing it there), dying or gone
static bool HuggerHeCanShoot(STRATEGYBLOCK const *block)
{
	if (block->I_SBtype != I_BehaviourFaceHugger || !block->SBdataptr || IsAsleepOrDead(block))
	{
		return false;
	}

	FACEHUGGER_STATUS_BLOCK const *const hugger = (FACEHUGGER_STATUS_BLOCK const *)block->SBdataptr;

	return hugger->nearBehaviourState != FHNS_Attack && hugger->nearBehaviourState != FHNS_Dying;
}

// The nearest he can see, but he stays on the one he's fighting for as long as he can see it. Someone who keeps swapping between two hits neither, and the time he's allowed on one would never run out.
static STRATEGYBLOCK *NearestThreat(const STRATEGYBLOCK *leftAlone, const STRATEGYBLOCK *fightingNow)
{
	VECTORCH const here = Player->ObStrategyBlock->DynPtr->Position;
	STRATEGYBLOCK *nearest = 0;
	int nearestDistance = kFightsFrom;

	for (int i = 0; i < NumActiveStBlocks; i++)
	{
		STRATEGYBLOCK *const block = ActiveStBlockList[i];

		if (!block || block == leftAlone || !block->SBdptr || !block->DynPtr || !IsAgainstHim(block) || IsAsleepOrDead(block))
		{
			continue;
		}

		int const distance = DistanceTo(here, block->DynPtr->Position);
		bool const isTheOneHesFighting = block == fightingNow;

		if (distance >= nearestDistance && !isTheOneHesFighting)
		{
			continue;
		}

		// Seen from their chest, because a line from where they stand starts at their feet and can hit the floor
		VECTORCH chest;

		GetTargetingPointOfObject_Far(block, &chest);

		if (IsThisObjectVisibleFromThisPosition_WithIgnore(Player, block->SBdptr, &chest, kFightsFrom))
		{
			if (isTheOneHesFighting)
			{
				return block;
			}

			nearest = block;
			nearestDistance = distance;
		}
	}

	return nearest;
}

// True when the weapon he holds fires by claws or blades and not by shooting.
static bool GunInHandIsMelee(PLAYER_STATUS const *status)
{
	PLAYER_WEAPON_DATA const *const weapon = &status->WeaponSlot[status->SelectedWeaponSlot];

	return (int)weapon->WeaponIDNumber >= 0 && TemplateWeapon[weapon->WeaponIDNumber].PrimaryIsMeleeWeapon;
}

// Turns to it and fires, and for claws or blades walks up to it first
static void FireAt(PLAYER_STATUS *status, VECTORCH const &point)
{
	DYNAMICSBLOCK const *const dyn = Player->ObStrategyBlock->DynPtr;
	int const toX = point.vx - dyn->Position.vx, toZ = point.vz - dyn->Position.vz;
	int const angle = HudsonPlay_AngleToTurn(dyn->OrientMat.mat31, dyn->OrientMat.mat33, toX, toZ);
	bool const melee = GunInHandIsMelee(status);
	int const distance = DistanceTo(dyn->Position, point);

	TurnTowards(status, dyn, toX, toZ);
	LookUpOrDownAt(status, point);

	if (melee && distance > kClawsReach && HudsonPlay_MayWalk(angle))
	{
		WalkForward(status);
	}

	if (HudsonPlay_AimedWell(angle) && (!melee || distance <= kClawsReach))
	{
		status->Mvt_InputRequests.Flags.Rqst_FirePrimaryWeapon = 1;
	}
}

// True if he's fighting this frame. Something he can't hurt can't hold him for ever: if firing at it hasn't hurt it at all after a while, he
// can't hit it from here, and he leaves it alone and walks on (hudson_play_steps.h, HudsonPlay_CantHurtIt). Something he does hurt, but
// that won't go down, is killed for him after longer, and if even that doesn't work he leaves it alone.
static bool Fighting(PLAYER_STATUS *status, DWORD now)
{
	// lanes=watch (probe v3, HudsonPlay_HoldFire): he holds his fire, so nothing is a fight and he walks on; the aliens are what is watched
	if (holdingFire)
	{
		return false;
	}

	static const STRATEGYBLOCK *lastThreat = 0;
	static const STRATEGYBLOCK *leftAlone = 0;
	static DWORD fightingItSince = 0;
	static DWORD lastSawItAt = 0;     // when he last saw the one he's fighting, so a moment out of sight doesn't start the fight again
	static int healthAtStart = 0;     // its health when the fight began, to tell whether he's hurting it at all
	STRATEGYBLOCK *const threat = NearestThreat(leftAlone, lastThreat);

	if (!threat)
	{
		// Out of sight for a moment is still the same fight, on the same clock: only after a while is it over. Meanwhile he walks.
		if (lastThreat && !HudsonPlay_IsTheSameFight(true, now - lastSawItAt))
		{
			SayAboutTheStep("nothing he can see is against him now");
			lastThreat = 0;
		}

		return false;
	}

	if (!HudsonPlay_IsTheSameFight(threat == lastThreat, now - lastSawItAt))
	{
		lastThreat = threat;
		fightingItSince = now;
		healthAtStart = threat->SBDamageBlock.Health;
		SayAboutTheStep("he fights " + HudsonStrategies_Title(threat));
	}

	lastSawItAt = now;

	if (HudsonPlay_CantHurtIt(now - fightingItSince, healthAtStart, threat->SBDamageBlock.Health))
	{
		SayAboutTheStep("he's fired at " + HudsonStrategies_Title(threat) + " for " + std::to_string((int)(kHudsonPlayCantHurtItAfter / 1000)) +
			" seconds and it isn't hurt at all, so he can't hit it from here: he leaves it alone and walks on");
		leftAlone = threat;
		lastThreat = 0;
		return false;
	}

	if (now - fightingItSince >= kGiveUpOnAFight)
	{
		// What a second player sees is only a ghost, and killing it is up to the host
		if (threat->I_SBtype == I_BehaviourNetGhost)
		{
			SayAboutTheStep("he's fought " + HudsonStrategies_Title(threat) + " for a long while and it's still up, so he leaves it to the host");
		}
		else
		{
			KillItForHim(threat, HudsonStrategies_Title(threat), "he's fought it for " + std::to_string((int)(kGiveUpOnAFight / 1000)) + " seconds and it's still up");
		}

		leftAlone = threat;
		lastThreat = 0;
		return false;
	}

	VECTORCH chest;

	GetTargetingPointOfObject_Far(threat, &chest);
	FireAt(status, chest);

	// While he's fighting, the time he's standing still doesn't count against him
	placeLastChangedAt = now;
	return true;
}

// ---- Walking

// Starts looking for the way. A switch stays where the list says, but something that's been moved or has moved is looked for where it is now.
// Where the second wants to be: behind the first and a little to one side. The way the first faces is the third row of his body's turn, and his side the first row, with 65536 for one.
static VECTORCH TheSpotBehindHim()
{
	DYNAMICSBLOCK const *const his = otherPlayer->DynPtr;
	VECTORCH spot = his->Position;

	spot.vx += MUL_FIXED(his->OrientMat.mat11, kToOneSideBy) - MUL_FIXED(his->OrientMat.mat31, kBehindHimBy);
	spot.vz += MUL_FIXED(his->OrientMat.mat13, kToOneSideBy) - MUL_FIXED(his->OrientMat.mat33, kBehindHimBy);
	return spot;
}

// How far apart two places are, seen from above
static int AcrossBetween(VECTORCH const &one, VECTORCH const &other)
{
	double const acrossX = (double)one.vx - other.vx, acrossZ = (double)one.vz - other.vz;

	return (int)sqrt(acrossX * acrossX + acrossZ * acrossZ);
}

// Starts a search for the way from where he is to the step, or to a lift's landing when he is on his way to a lift.
static void StartFindingTheWay(VECTORCH const &here)
{
	// On his way to a lift's landing, that's where the way goes, whoever he is
	if (rideStage == kWalkingToTheLift && rideLift >= 0 && rideLift < (int)lifts.size())
	{
		HudsonGridPoint const &landing = lifts[(size_t)rideLift].ends[rideFrom].landing;

		lookedForHimAt = HisClock();
		HudsonNav_TheGridToSearch().StartSearch(here.vx, here.vy, here.vz, landing.x, landing.y, landing.z);
		phase = kFindingTheWay;
		return;
	}

	if (following)
	{
		VECTORCH const there = TheSpotBehindHim();

		lookedForHimAt = HisClock();
		HudsonNav_TheGridToSearch().StartSearch(here.vx, here.vy, here.vz, there.vx, there.vy, there.vz);
		phase = kFindingTheWay;
		return;
	}

	HudsonPlayStep const &step = steps[stepAt];
	bool const staysPut = step.kind == kHudsonPlayPress || step.kind == kHudsonPlayWalkInto || step.kind == kHudsonPlayGoTo;
	VECTORCH const place = staysPut ? StepPlace() : WhereItIs(HudsonStrategies_Find(step.name.c_str()), StepPlace());

	HudsonNav_TheGridToSearch().StartSearch(here.vx, here.vy, here.vz, place.vx, place.vy, place.vz);
	phase = kFindingTheWay;
}

// Writes in the log what his body is touching, up to four things, when he is stuck.
static void SayWhatsHoldingHim()
{
	DYNAMICSBLOCK const *const dyn = Player->ObStrategyBlock->DynPtr;
	int shown = 0;

	for (COLLISIONREPORT const *report = dyn->CollisionReportPtr; report && shown < 4; report = report->NextCollisionReportPtr, shown++)
	{
		std::string what = report->ObstacleSBPtr ? HudsonStrategies_Title(report->ObstacleSBPtr) + ", which is " + HudsonStrategies_State(report->ObstacleSBPtr) : std::string("the level itself");
		char line[100];

		_snprintf(line, sizeof(line) - 1, ", facing %d %d %d", report->ObstacleNormal.vx, report->ObstacleNormal.vy, report->ObstacleNormal.vz);
		line[sizeof(line) - 1] = 0;
		LogString("play: stuck, touching " + what + line);
	}

	if (shown == 0)
	{
		LogString("play: stuck, touching nothing");
	}
}

// Has he got anywhere lately? He's stuck if he hasn't, and what he tries next depends how many times that's happened here.
// The steps he couldn't get onto, left out of his grid with the shut doors (LookAtTheDoors), and the way point he's been stuck at (HudsonPlay_ShutsTheStepAhead).
//
static std::vector<HudsonGridBox> learnedShut;
// The words the log last said about the shut places it has learned, so that a change is said once.
static std::string learnedShutSaid;
// The point of the way where he has been stuck.
static HudsonGridPoint stuckPoint = { 0, 0, 0 };
// How many times he has been stuck at that point.
static int stucksAtThePoint = 0;

// After he has been stuck at the same point of his way several times, makes a box round that point that his grid leaves out, and looks for the way again.
static void LearnAShutStep(HudsonGridPoint const &point, DWORD now)
{
	HudsonGridBox const box = { point.x - 350, point.y - 300, point.z - 350, point.x + 350, point.y + 300, point.z + 350 };
	VECTORCH const goal = !following && stepAt < steps.size() ? StepPlace() : VECTORCH{ 0, 0, 0 };
	bool const holdsTheGoal = !following && stepAt < steps.size() && goal.vx >= box.minX && goal.vx <= box.maxX && goal.vy >= box.minY && goal.vy <= box.maxY &&
		goal.vz >= box.minZ && goal.vz <= box.maxZ;

	(void)now;

	// not the step's own place, and a few at most
	if (holdsTheGoal || learnedShut.size() >= 16)
	{
		return;
	}

	learnedShut.push_back(box);
	learnedShutSaid += ", the step he couldn't get onto at " + std::to_string(point.x) + " " + std::to_string(point.y) + " " + std::to_string(point.z);
	SayAboutTheStep("he couldn't get up onto the step at " + std::to_string(point.x) + " " + std::to_string(point.y) + " " + std::to_string(point.z) +
		" in " + std::to_string(kHudsonPlayStucksBeforeShutting) + " tries, so his grid leaves it out (a learned shut box) and he looks for the way again");
}

// Looks at whether he has moved far enough since the last look. When he has not for long enough he is stuck: it counts it and chooses the next rescue move, and a step he keeps getting stuck at is left out of his grid.
static void CheckHesGettingSomewhere(DWORD now)
{
	VECTORCH const here = Player->ObStrategyBlock->DynPtr->Position;

	if (DistanceTo(here, placeLastSeenAt) > kHudsonPlayStuckWithin)
	{
		placeLastSeenAt = here;
		placeLastChangedAt = now;
		timesStuckHere = 0;
		return;
	}

	if (now - placeLastChangedAt < kHudsonPlayStuckAfter)
	{
		return;
	}

	placeLastChangedAt = now;
	stuckTimes++;
	rescue = HudsonPlay_NextRescue(timesStuckHere++);

	// the same way point ahead, stuck again: a step up he can't get onto is left out of his grid (HudsonPlay_ShutsTheStepAhead)
	if (!following && wayAt < way.size())
	{
		HudsonGridPoint const point = way[wayAt];
		double const acrossX = (double)point.x - here.vx, acrossZ = (double)point.z - here.vz;

		stucksAtThePoint = point.x == stuckPoint.x && point.y == stuckPoint.y && point.z == stuckPoint.z ? stucksAtThePoint + 1 : 1;
		stuckPoint = point;

		if (HudsonPlay_ShutsTheStepAhead(stucksAtThePoint, (int)sqrt(acrossX * acrossX + acrossZ * acrossZ), here.vy - point.y))
		{
			LearnAShutStep(point, now);
			stucksAtThePoint = 0;
		}
	}

	// a back-up only with floor behind him: not over a lift's shaft or a ledge (the 22:26 run fell 15.6 m twice)
	if (rescue == kHudsonPlayBackUp && !FloorBehindHim())
	{
		SayAboutTheStep("no floor behind him to back up onto, so he looks for the way again instead");
		rescue = kHudsonPlayFindTheWayAgain;
	}

	SayAboutTheStep(std::string("stuck, on the way to ") + StepTitle() + ", so " + HudsonPlay_RescueWords(rescue));
	SayWhatsHoldingHim();

	if (rescue == kHudsonPlayTeleport)
	{
		HopHimAlongHisWay("he's stuck, and nothing else got him out", now);
		return;
	}

	if (rescue == kHudsonPlayFindTheWayAgain)
	{
		StartFindingTheWay(here);
		return;
	}

	rescueUntil = now + (rescue == kHudsonPlayStepLeft || rescue == kHudsonPlayStepRight || rescue == kHudsonPlayBackUp ? kNudgeLasts : kRescueLasts);
}

// What he's trying to get out of being stuck by doing, for as long as it lasts
static bool DoingARescue(PLAYER_STATUS *status, DWORD now)
{
	if (now >= rescueUntil)
	{
		return false;
	}

	switch (rescue)
	{
		case kHudsonPlayBackUp:
			status->Mvt_InputRequests.Flags.Rqst_Backward = 1;
			status->Mvt_MotionIncrement = -ONE_FIXED / 2;
			break;

		case kHudsonPlayStepLeft:
			status->Mvt_InputRequests.Flags.Rqst_SideStepLeft = 1;
			status->Mvt_SideStepIncrement = -ONE_FIXED / 2;
			break;

		case kHudsonPlayStepRight:
			status->Mvt_InputRequests.Flags.Rqst_SideStepRight = 1;
			status->Mvt_SideStepIncrement = ONE_FIXED / 2;
			break;

		case kHudsonPlayCrouch:
			status->Mvt_InputRequests.Flags.Rqst_Crouch = 1;
			WalkForward(status);
			break;

		case kHudsonPlayJump:
			status->Mvt_InputRequests.Flags.Rqst_Jump = 1;
			WalkForward(status);
			break;

		default:
			break;
	}

	return true;
}

// A walk-in switch is a box of air, and the place on the list is only its middle, which may be somewhere nobody can stand. So what counts is the switch going off, the
// moment it does, wherever he is. True if it has, and he's moved on.
static bool TheWalkInSwitchWentOff()
{
	HudsonPlayStep const &step = steps[stepAt];

	if (step.kind != kHudsonPlayWalkInto)
	{
		return false;
	}

	STRATEGYBLOCK const *const target = HudsonStrategies_Find(step.name.c_str());

	if (!target)
	{
		return false;
	}

	std::string const state = HudsonStrategies_State(target);

	if (state == stateBefore)
	{
		return false;
	}

	SayAboutTheStep(step.name + " went off: it was " + stateBefore + ", and is now " + state);
	NextStep(true);
	return true;
}

// Someone to kill or something to destroy only has to be in sight and in range, and it isn't wise to walk right up to what might blow up
static bool ItsInSightAndRange(STRATEGYBLOCK *target)
{
	if (!target || !target->SBdptr)
	{
		return false;
	}

	VECTORCH place;

	GetTargetingPointOfObject_Far(target, &place);

	return DistanceTo(Player->ObStrategyBlock->DynPtr->Position, place) <= kShootFrom && IsThisObjectVisibleFromThisPosition_WithIgnore(Player, target->SBdptr, &place, kShootFrom);
}

// He has got to the step: starts doing it, and says why.
static void GetToDoingTheStep(DWORD now, std::string const &why)
{
	phase = kDoingTheStep;
	phaseStartedAt = now;
	pressesTried = 0;
	lastPressAt = 0;
	SayAboutTheStep(why + StepTitle());
}

// Is this alien attacking him: in its Attack state (bh_near.cpp's, the one that claws)? Only those are shot, and only those hold him
static bool AttackingHim(STRATEGYBLOCK const *alien)
{
	return alien && alien->I_SBtype == I_BehaviourAlien && alien->SBdataptr && ((ALIEN_STATUS_BLOCK const *)alien->SBdataptr)->BehaviourState == ABS_Attack;
}

// HOLD HIS GROUND (holdground=yes; hudson_play_steps.h says when; added 2026-11-20, the snowplow): an alien close ahead on his
// way, and he stands, or backs off straight away from it, instead of walking through it. True: he held this frame and his feet are set here. Hudson's code only: nothing
// of the game or of an alien changes.
static bool HoldingHisGround(PLAYER_STATUS *status, DYNAMICSBLOCK const *dyn, HudsonPlayAim const &aim, DWORD now)
{
	static DWORD holdStartedAt = 0, holdEndedAt = 0;
	static bool holding = false, heldBefore = false;

	if (!holdingHisGround)
	{
		return false;
	}

	STRATEGYBLOCK const *nearest = 0;
	int nearestDistance = kHudsonPlayHoldWithin + 1;

	for (int i = 0; i < NumActiveStBlocks; i++)
	{
		STRATEGYBLOCK const *const block = ActiveStBlockList[i];

		if (!block || block->I_SBtype != I_BehaviourAlien || !block->DynPtr || IsAsleepOrDead(block))
		{
			continue;
		}

		int const distance = DistanceTo(dyn->Position, block->DynPtr->Position);

		if (distance < nearestDistance)
		{
			nearest = block;
			nearestDistance = distance;
		}
	}

	int const toX = nearest ? nearest->DynPtr->Position.vx - dyn->Position.vx : 0, toZ = nearest ? nearest->DynPtr->Position.vz - dyn->Position.vz : 0;
	bool const ahead = nearest && AttackingHim(nearest) && HudsonPlay_AlienAheadOnHisWay(toX, toZ, aim.x - dyn->Position.vx, aim.z - dyn->Position.vz, nearestDistance);
	unsigned long const heldFor = holding ? (now - holdStartedAt > 0 ? now - holdStartedAt : 1) : 0;
	unsigned long const sinceTheLast = heldBefore ? now - holdEndedAt : 0xffffffffUL;
	HudsonPlayHold const hold = HudsonPlay_Hold(ahead, nearestDistance, heldFor, sinceTheLast);

	if (hold == kHudsonPlayWalkOn)
	{
		if (holding)
		{
			holding = false;
			heldBefore = true;
			holdEndedAt = now;
			LogString("play: hold " + std::to_string(holdsMade) + " ended after " + std::to_string(heldFor) + " ms (" + (ahead ? "4 s at most, so he walks on" : "nothing close ahead now") + ")");
		}

		holdWord = "-";
		return false;
	}

	if (!holding)
	{
		holding = true;
		holdStartedAt = now;
		holdsMade++;
		LogString("play: hold " + std::to_string(holdsMade) + ": " + HudsonStrategies_Title(nearest) + " " + std::to_string(nearestDistance) + " mm ahead on his way, so he " +
			(hold == kHudsonPlayBackOff ? "backs off" : "stands") + ", " + RoomOf(Player->ObStrategyBlock));
	}

	holdWord = hold == kHudsonPlayBackOff ? "back" : "stand";
	status->Mvt_InputRequests.Flags.Rqst_Forward = 0;
	status->Mvt_InputRequests.Flags.Rqst_Backward = 0;
	status->Mvt_InputRequests.Flags.Rqst_SideStepLeft = 0;
	status->Mvt_InputRequests.Flags.Rqst_SideStepRight = 0;
	status->Mvt_MotionIncrement = 0;
	status->Mvt_SideStepIncrement = 0;

	double const across = sqrt((double)toX * toX + (double)toZ * toZ);

	if (hold == kHudsonPlayBackOff && across >= 1.0)
	{
		// straight away from it, with forward and sidestep together as SteerAlongTheWay goes, whichever way he faces
		double const forward = -((double)toX * dyn->OrientMat.mat31 + (double)toZ * dyn->OrientMat.mat33) / (65536.0 * across);
		double const side = -((double)toX * dyn->OrientMat.mat11 + (double)toZ * dyn->OrientMat.mat13) / (65536.0 * across);
		int forwardControl = 0, sideControl = 0;

		HudsonPlay_WalkControls(forward, side, ONE_FIXED, &forwardControl, &sideControl);
		status->Mvt_MotionIncrement = forwardControl;
		status->Mvt_SideStepIncrement = sideControl;
		status->Mvt_InputRequests.Flags.Rqst_Forward = forwardControl > 0 ? 1 : 0;
		status->Mvt_InputRequests.Flags.Rqst_Backward = forwardControl < 0 ? 1 : 0;
		status->Mvt_InputRequests.Flags.Rqst_SideStepRight = sideControl > 0 ? 1 : 0;
		status->Mvt_InputRequests.Flags.Rqst_SideStepLeft = sideControl < 0 ? 1 : 0;
	}

	return true;
}

// The drop step's start (DoTheDrop)
static DWORD dropStartedAt = 0;
// The height he was at when a drop step began, to tell how far he has fallen.
static int dropStartY = 0;

// The jump step's start, and his last jump (DoTheJump)
static DWORD jumpStartedAt = 0;
// When he last jumped, by his clock.
static DWORD jumpedAt = 0;

// His grid knows no way to the step yet: he stands at the end of the way it has, and looks again every 10 s (a door can open: doorwalls=yes looks again at once).
// Not being stuck, in place of the lift rescue's long moves
static void WaitForAWay(DWORD now)
{
	static DWORD lookedAt = 0;
	static size_t saidForStep = (size_t)-1;

	placeLastChangedAt = now;
	waitingForAWayAt = now;

	if (saidForStep != stepAt)
	{
		saidForStep = stepAt;
		lookedAt = now;
		SayAboutTheStep("his grid knows no way there yet: he waits at the end of his way and looks again every 10 s and when a door changes; the step limit moves him at " +
			std::to_string((int)(aStepHasTakenTooLong / 1000)) + " s");
		return;
	}

	if (now - lookedAt >= 10000)
	{
		lookedAt = now;
		StartFindingTheWay(Player->ObStrategyBlock->DynPtr->Position);
	}
}

// One frame of walking along the way. False if he's at the end of it.
static bool WalkOn(PLAYER_STATUS *status, DWORD now)
{
	DYNAMICSBLOCK const *const dyn = Player->ObStrategyBlock->DynPtr;

	if (DoingARescue(status, now))
	{
		return true;
	}

	HudsonPlayAim const aim = HudsonPlay_AimAlongTheWay(way, wayAt, dyn->Position.vx, dyn->Position.vy, dyn->Position.vz);

	wayAt = aim.nextPoint;
	offTheWayNow = aim.off;
	onTheWayNow = aim.onTheWay;

	if (wayAt >= way.size())
	{
		return false;
	}

	// A fall or a fight can leave him well off the way, and then the sensible way on starts from where he is
	if ((!aim.onTheWay || aim.off > kLookAgainIfThisFarOff) && now - lookedAgainBecauseOffAt >= kLookAgainNoMoreOftenThan)
	{
		lookedAgainBecauseOffAt = now;
		StartFindingTheWay(dyn->Position);
		return true;
	}

	// The grid has the bottom of a lift's shaft as floor, and dropping into it as a way, so a way can go over the edge where a car isn't. Where it does, he stands at the edge, and that isn't
	// being stuck. Once the car is there and level with him, the way's fine: he walks onto it.
	VECTORCH const aimingAt = { aim.x, dyn->Position.vy, aim.z };

	if (OverACarThatIsntLevelWith(aimingAt, dyn->Position.vy))
	{
		placeLastChangedAt = now;
		return true;
	}

	// On a platform lift's car while it moves, he stays put on it: walking would take him off it part way (the full Genshd1 run: he steered
	// off liftplt's moving car into hole02, a vent halfway up its shaft). Riding isn't being stuck
	if (OnACarThatsMoving())
	{
		placeLastChangedAt = now;
		return true;
	}

	// holdground=yes: an alien close ahead on his way, and he stands or backs off instead of walking through it; that isn't being stuck
	if (HoldingHisGround(status, dyn, aim, now))
	{
		placeLastChangedAt = now;
		return true;
	}

	SteerAlongTheWay(status, dyn, aim);
	CheckHesGettingSomewhere(now);
	return true;
}

// Further down, with the rest of the waiting and the lifts
static bool WaitingForTheOther(PLAYER_STATUS *status, DWORD now, bool wantsHimBeside);

// Walks him along the way for this frame: he finds where he is along it and heads for a place further on, with forward and sidestep together, so that his feet go where the line goes.
static void WalkAlongTheWay(PLAYER_STATUS *status, DWORD now)
{
	HudsonPlayStep const &step = steps[stepAt];

	if (TheWalkInSwitchWentOff())
	{
		return;
	}

	// He was moved at the end of the last frame, so the way on starts from where he is now
	if (lookAgainNextFrame)
	{
		lookAgainNextFrame = false;
		StartFindingTheWay(Player->ObStrategyBlock->DynPtr->Position);
		return;
	}

	if ((step.kind == kHudsonPlayDestroy || step.kind == kHudsonPlayKill) && ItsInSightAndRange(HudsonStrategies_Find(step.name.c_str())))
	{
		GetToDoingTheStep(now, "it's in sight, for ");
		return;
	}

	bool const aSwitchIsNear = (step.kind == kHudsonPlayPress || step.kind == kHudsonPlayWalkInto) && DistanceTo(Player->ObStrategyBlock->DynPtr->Position, StepPlace()) <= kWaitBeforeTheStepWithin;
	bool const wantsHimBeside = legWaitIsDue || (switchWaitIsDue && aSwitchIsNear);

	if (WaitingForTheOther(status, now, wantsHimBeside))
	{
		return;
	}

	// Done with, whether he came or the wait ran out
	if (wantsHimBeside)
	{
		legWaitIsDue = false;
		switchWaitIsDue = switchWaitIsDue && !aSwitchIsNear;
	}

	if (!movedToThisStep && now - stepStartedAt >= aStepHasTakenTooLong)
	{
		MoveHimToTheStep("this step has taken " + std::to_string((int)(aStepHasTakenTooLong / 1000)) + " seconds", now);
		return;
	}

	if (WalkOn(status, now))
	{
		return;
	}

	if (!wayGoesAllTheWay && !movedToThisStep)
	{
		// No way on his grid: he doesn't go to a lift he never walked to. He waits at the end of
		// his way and looks again, every 10 s and at a door's change; the 90 s step limit above is the one long move
		WaitForAWay(now);
		return;
	}

	GetToDoingTheStep(now, wayGoesAllTheWay ? "he's there, for " : "he's got as near as the grid knows, for ");
}

// The door nearest the straight line between two places, within a few metres of it and between them, and what it is on this machine now. A door shut here and open on the host is what
// would leave the second Hudson behind, and a catch-up past it would hide that, so every catch-up says this. It's only what lies along a straight line: the way round can be longer.
static const int kADoorIsOnTheLineWithin = 3000;

// The name of the door nearest to the straight line between two places, so that a catch-up can say what lay between. It is only what lies along the line: the way round can be longer.
static std::string TheDoorBetween(VECTORCH const &from, VECTORCH const &to)
{
	double const lineX = (double)to.vx - from.vx, lineZ = (double)to.vz - from.vz;
	double const lengthSquared = lineX * lineX + lineZ * lineZ;
	STRATEGYBLOCK const *nearest = 0;
	double nearestOff = 0.0;

	for (int i = 0; i < NumActiveStBlocks; i++)
	{
		STRATEGYBLOCK const *const block = ActiveStBlockList[i];

		if (!block || !block->DynPtr || (block->I_SBtype != I_BehaviourProximityDoor && block->I_SBtype != I_BehaviourLiftDoor && block->I_SBtype != I_BehaviourSwitchDoor))
		{
			continue;
		}

		VECTORCH const place = WhereItIs(block, block->DynPtr->Position);
		double const hisX = (double)place.vx - from.vx, hisZ = (double)place.vz - from.vz;
		double const along = lengthSquared > 0.0 ? (hisX * lineX + hisZ * lineZ) / lengthSquared : 0.0;

		if (along < 0.0 || along > 1.0)
		{
			continue;
		}

		double const offX = hisX - along * lineX, offZ = hisZ - along * lineZ;
		double const off = sqrt(offX * offX + offZ * offZ);

		if (off <= kADoorIsOnTheLineWithin && (!nearest || off < nearestOff))
		{
			nearest = block;
			nearestOff = off;
		}
	}

	if (!nearest)
	{
		return "no door near the straight line between them";
	}

	return HudsonStrategies_Title(nearest) + ", which is " + HudsonStrategies_State(nearest) + " here, " + std::to_string((int)nearestOff) + " mm off the straight line between them";
}

// ---- Riding a lift. The grid leaves every lift's car out, because a car is never where the level file has it (hudson_grid_level.cpp). So when the grid knows no way, he looks for a lift
// that joins where he is to where he's going: one whose landing he can walk to, and from whose other landing he can walk on, or take another lift. Then he walks to the landing, waits for the
// car to be stopped level with it, gets on, stands still while it moves, and gets off at the other end. A car goes to its other end 1.5 seconds after someone stands on it, or when someone
// waits at that end, and it never stops part way (bh_platform_lift.cpp). He only walks onto it while it's stopped level with his landing, so he never walks into the shaft. On a joiner's
// machine his copy of the car can lag the host's, or be at the wrong end, and then he just waits. Every lift line also goes in the log as "lift:", for the lift test.

// The words for a lift car's state: stopped, about to move, going up or going down.
static char const *LiftStateWords(int state)
{
	switch (state)
	{
		case PLBS_AtRest: return "stopped";
		case PLBS_Activating: return "about to move";
		case PLBS_GoingUp: return "going up";
		case PLBS_GoingDown: return "going down";
		default: return "in a state this can't read";
	}
}

// How far across the floor, in millimetres, he is from a place.
static int AcrossTo(int x, int z)
{
	DYNAMICSBLOCK const *const dyn = Player->ObStrategyBlock->DynPtr;
	double const acrossX = (double)x - dyn->Position.vx, acrossZ = (double)z - dyn->Position.vz;

	return (int)sqrt(acrossX * acrossX + acrossZ * acrossZ);
}

// "top" or "bottom" for an end of a lift's shaft.
static char const *EndWord(int end)
{
	return end == 0 ? "top" : "bottom";
}

// Writes one line in the log about a lift, with the time and the lift's name.
static void SayAboutTheLift(Lift const &lift, std::string const &what)
{
	char line[60];

	_snprintf(line, sizeof(line) - 1, "lift: t=%lu me ", (unsigned long)Platform_Milliseconds());
	line[sizeof(line) - 1] = 0;
	LogString(std::string(line) + HudsonStrategies_Title(lift.car) + ": " + what);
}

// The floor beside the shaft at one end: looked for a little past the car's edge all the way round, at the height his feet would be on the car. False if there's none there.
static bool FindTheLanding(Lift const &lift, int standY, HudsonGridPoint *landing)
{
	static const int kRound[8][2] = { { 10, 0 }, { -10, 0 }, { 0, 10 }, { 0, -10 }, { 7, 7 }, { 7, -7 }, { -7, 7 }, { -7, -7 } };
	int const out = (lift.halfX > lift.halfZ ? lift.halfX : lift.halfZ) + kHudsonGridMarineHalfWidth + kLookForTheLandingPastTheEdge;
	bool found = false;
	int nearest = 0;

	for (int i = 0; i < 8; i++)
	{
		VECTORCH const probe = { lift.middleX + kRound[i][0] * out / 10, standY - kPutAboveTheFloor, lift.middleZ + kRound[i][1] * out / 10 };
		HudsonGridPoint floor;

		if (!FindTheFloorNear(probe, &floor) || floor.y - standY > kLandingWithin || standY - floor.y > kLandingWithin)
		{
			continue;
		}

		double const acrossX = (double)floor.x - lift.middleX, acrossZ = (double)floor.z - lift.middleZ;
		int const across = (int)sqrt(acrossX * acrossX + acrossZ * acrossZ);

		// He stands on a landing with his own square clear of the car's: anywhere nearer, the car would carry him off, which in the first lift pair it did. A floor under the car is
		// the bottom of the shaft, and not a landing either.
		VECTORCH const standing = { floor.x, floor.y, floor.z };

		if (OverTheCar(lift, standing, kHudsonGridMarineHalfWidth + kLandingClearOfTheCar))
		{
			continue;
		}

		if (!found || across < nearest)
		{
			found = true;
			nearest = across;
			*landing = floor;
		}
	}

	return found;
}

// Finds each platform lift once, with its two landings, and says what it found
static void FindTheLifts()
{
	if (liftsAreKnown || !HudsonNav_TheGrid().Ready())
	{
		return;
	}

	liftsAreKnown = true;
	lifts.clear();

	for (int i = 0; i < NumActiveStBlocks && (int)lifts.size() < kMostLifts; i++)
	{
		STRATEGYBLOCK const *const block = ActiveStBlockList[i];

		if (!block || block->I_SBtype != I_BehaviourPlatform || !block->SBdataptr || !block->DynPtr)
		{
			continue;
		}

		PLATFORMLIFT_BEHAVIOUR_BLOCK const *const data = (PLATFORMLIFT_BEHAVIOUR_BLOCK const *)block->SBdataptr;
		SHAPEHEADER const *const shape = GetShapeData(block->shapeIndex);

		if (!shape)
		{
			continue;
		}

		Lift lift;
		int const width = shape->shapemaxx - shape->shapeminx, depth = shape->shapemaxz - shape->shapeminz;

		lift.car = block;
		lift.middleX = block->DynPtr->Position.vx + (shape->shapeminx + shape->shapemaxx) / 2;
		lift.middleZ = block->DynPtr->Position.vz + (shape->shapeminz + shape->shapemaxz) / 2;
		lift.halfWidth = (width < depth ? width : depth) / 2;
		lift.halfX = width / 2;
		lift.halfZ = depth / 2;
		lift.ends[0].carY = data->upHeight;
		lift.ends[1].carY = data->downHeight;

		std::string said = "found: the car's middle at " + std::to_string(lift.middleX) + " " + std::to_string(lift.middleZ) + ", " + std::to_string(lift.halfWidth * 2) + " mm across at its narrowest";

		for (int end = 0; end < 2; end++)
		{
			LiftEnd &at = lift.ends[end];

			at.standY = at.carY + HudsonPlay_CarStandOffset(shape->shapeminy, shape->shapemaxy);
			at.hasLanding = FindTheLanding(lift, at.standY, &at.landing);
			said += std::string(", the ") + EndWord(end) + " stop with its top at " + std::to_string(at.standY) + (at.hasLanding ? " and a landing at " + std::to_string(at.landing.x) + " " + std::to_string(at.landing.y) + " " + std::to_string(at.landing.z) : std::string(" and no landing beside it"));
		}

		lifts.push_back(lift);
		SayAboutTheLift(lift, said + (data->Enabled ? "" : ", and it's switched off for now"));
	}
}

// The behaviour record of a lift's car.
static PLATFORMLIFT_BEHAVIOUR_BLOCK const *CarOf(Lift const &lift)
{
	return (PLATFORMLIFT_BEHAVIOUR_BLOCK const *)lift.car->SBdataptr;
}

// True when the lift's car is at rest, or about to move, and level with the given end of its shaft to within kTheCarIsLevelWithin.
static bool CarIsStoppedAt(Lift const &lift, int end)
{
	PLATFORMLIFT_BEHAVIOUR_BLOCK const *const car = CarOf(lift);
	int const off = lift.car->DynPtr->Position.vy - lift.ends[end].carY;

	return (car->state == PLBS_AtRest || car->state == PLBS_Activating) && off <= kTheCarIsLevelWithin && off >= -kTheCarIsLevelWithin;
}

// True when the game's collision report for his body names the lift's car.
static bool TouchingTheCar(Lift const &lift)
{
	for (COLLISIONREPORT const *report = Player->ObStrategyBlock->DynPtr->CollisionReportPtr; report; report = report->NextCollisionReportPtr)
	{
		if (report->ObstacleSBPtr == lift.car)
		{
			return true;
		}
	}

	return false;
}

// Is a place over a lift's car, seen from above, with this much to spare round its edge? The car is a box, so this is a square. Its turn, if it has one, is left out.
static bool OverTheCar(Lift const &lift, VECTORCH const &place, int toSpare)
{
	int const acrossX = place.vx - lift.middleX, acrossZ = place.vz - lift.middleZ;

	return acrossX <= lift.halfX + toSpare && acrossX >= -lift.halfX - toSpare && acrossZ <= lift.halfZ + toSpare && acrossZ >= -lift.halfZ - toSpare;
}

// The lift whose car he's standing on now, or -1
static int TheLiftHesOn()
{
	for (size_t n = 0; n < lifts.size(); n++)
	{
		if (TouchingTheCar(lifts[n]) && OverTheCar(lifts[n], Player->ObStrategyBlock->DynPtr->Position))
		{
			return (int)n;
		}
	}

	return -1;
}

// Is he standing on a platform lift's car while it goes up or down?
// Is he on this lift's car now: touching it, or over it with his feet within 600 mm of its top? A frame can come with no collision report with the car (the full
// run's try 5: that read as "the car went before he was on it", and he walked off the rising car into hole02)
static bool OnTheCarNow(Lift const &lift)
{
	VECTORCH const here = Player->ObStrategyBlock->DynPtr->Position;
	int const carTop = lift.car->DynPtr->Position.vy + (lift.ends[0].standY - lift.ends[0].carY);

	return TouchingTheCar(lift) || (OverTheCar(lift, here) && here.vy - carTop <= 600 && carTop - here.vy <= 600);
}

// Whether he is standing on a car that is moving. Declared here, defined further down.
static bool OnACarThatsMoving()
{
	for (Lift const &lift : lifts)
	{
		if (OnTheCarNow(lift) && (CarOf(lift)->state == PLBS_GoingUp || CarOf(lift)->state == PLBS_GoingDown))
		{
			return true;
		}
	}

	return false;
}

// Is a place over a car that isn't stopped level with this height? Walking there would be walking into the shaft.
static bool OverACarThatIsntLevelWith(VECTORCH const &place, int feetY)
{
	for (Lift const &lift : lifts)
	{
		if (!OverTheCar(lift, place, kHudsonGridMarineHalfWidth))
		{
			continue;
		}

		for (int end = 0; end < 2; end++)
		{
			if (CarIsStoppedAt(lift, end) && lift.ends[end].standY - feetY <= kSameLevelWithin && feetY - lift.ends[end].standY <= kSameLevelWithin)
			{
				return false;
			}
		}

		return true;
	}

	return false;
}

// What can be walked to from a lift's landing at an end: the grid never changes, so this is worked out once for each landing and kept.
static std::vector<uint8_t> const &ReachedFromTheLanding(int liftNumber, int end)
{
	int const key = liftNumber * 2 + end;
	const auto known = reachedFromALanding.find(key);

	if (known != reachedFromALanding.end())
	{
		return known->second;
	}

	std::vector<uint8_t> &marks = reachedFromALanding[key];
	HudsonGridPoint const &landing = lifts[(size_t)liftNumber].ends[end].landing;

	HudsonNav_TheGrid().MarkWhatCanBeReachedFrom(landing.x, landing.y, landing.z, &marks);
	return marks;
}

// Which lift to take first, to get from here to there, and at which end to get on. It looks one lift further at a time, up to kMostLiftsInARow, so the plan with the fewest lifts wins. False if no
// lift joins the two, and then what's said says why.
static bool PlanARide(VECTORCH const &here, VECTORCH const &there, std::string *said)
{
	FindTheLifts();

	HudsonGrid const &grid = HudsonNav_TheGrid();
	std::vector<uint8_t> fromHere;

	if (lifts.empty())
	{
		*said = "there are no lifts in this level";
		return false;
	}

	if (!grid.MarkWhatCanBeReachedFrom(here.vx, here.vy, here.vz, &fromHere))
	{
		*said = "there's no floor where he is";
		return false;
	}

	if (grid.IsMarked(fromHere, there.vx, there.vy, there.vz))
	{
		*said = "he can walk there without a lift, though the way didn't get there";
		return false;
	}

	struct Reached
	{
		std::vector<uint8_t> const *marks;
		int firstLift, firstEnd;
		std::string how;
	};

	std::vector<Reached> reached(1);
	std::vector<bool> used(lifts.size(), false);

	reached[0].marks = &fromHere;
	reached[0].firstLift = -1;
	reached[0].firstEnd = 0;

	for (int inARow = 0; inARow < kMostLiftsInARow && !reached.empty(); inARow++)
	{
		std::vector<Reached> further;

		for (Reached const &from : reached)
		{
			for (size_t n = 0; n < lifts.size(); n++)
			{
				Lift const &lift = lifts[n];

				if (used[n] || !CarOf(lift)->Enabled || !lift.ends[0].hasLanding || !lift.ends[1].hasLanding)
				{
					continue;
				}

				for (int on = 0; on < 2; on++)
				{
					HudsonGridPoint const &landing = lift.ends[on].landing;

					if (!grid.IsMarked(*from.marks, landing.x, landing.y, landing.z))
					{
						continue;
					}

					Reached next;

					used[n] = true;
					next.marks = &ReachedFromTheLanding((int)n, 1 - on);
					next.firstLift = from.firstLift < 0 ? (int)n : from.firstLift;
					next.firstEnd = from.firstLift < 0 ? on : from.firstEnd;
					next.how = from.how + (from.how.empty() ? "" : ", then ") + HudsonStrategies_Title(lift.car) + " from its " + EndWord(on) + " to its " + EndWord(1 - on);

					if (grid.IsMarked(*next.marks, there.vx, there.vy, there.vz))
					{
						rideLift = next.firstLift;
						rideFrom = next.firstEnd;
						*said = "the grid knows no way, but a lift joins them: " + next.how;
						return true;
					}

					further.push_back(next);
					break;
				}
			}
		}

		reached.swap(further);
	}

	*said = "the grid knows no way, and no lift that's switched on joins where he is to where he's going";
	return false;
}

// Moves the ride to another RideStage, and says what in the lift lines of the log.
static void SetRideStage(RideStage stage, std::string const &what, DWORD now)
{
	rideStage = stage;
	rideStageAt = now;
	SayAboutTheLift(lifts[(size_t)rideLift], what);
}

// Starts a ride that's been planned: first, the way to the landing
// THE LIFT RULE (hudson_play_steps.h, HudsonPlay_RideFailed)
static int boardFailures = 0;
// When he got to the lift, by his clock.
static DWORD atTheLiftSince = 0;
// True once he has ridden the lift since he got to it.
static bool rodeOnce = false;

// Starts a ride that has been planned: counts it, notes when he got to the lift, sets the stage to walking to the landing at the end he gets on at, and starts finding the way there.
static void StartTheRide(VECTORCH const &here, DWORD now)
{
	boardFailures = 0;
	atTheLiftSince = now;
	rodeOnce = false;
	ridesThisStep++;
	farBehindSince = 0;
	SetRideStage(kWalkingToTheLift, std::string("walks to its landing at the ") + EndWord(rideFrom), now);
	StartFindingTheWay(here);
}

// The ride didn't work. What he does instead is what he'd have done without a lift: the first walks as near as the grid gets and is put at the step, and the second is moved up in time.
// He has failed the lift (HudsonPlay_RideFailed): he's put on the landing of the stop he needed, a logged cheat naming the lift, and his way is looked for from there
static void MoveHimPastTheLift(std::string const &why, DWORD now)
{
	Lift const &lift = lifts[(size_t)rideLift];
	int const needed = 1 - rideFrom;

	SayAboutTheLift(lift, "he failed it (" + why + "), so he's put on the landing at its " + EndWord(needed));
	rideStage = kNotRiding;
	plannedARideAt = now;

	if (lift.ends[needed].hasLanding)
	{
		MoveHimToTheFloorAt(lift.ends[needed].landing, "he failed " + HudsonStrategies_Title(lift.car) + ": " + why, now);
		lookAgainNextFrame = true;
	}
	else
	{
		noLiftHelps = true;
		StartFindingTheWay(Player->ObStrategyBlock->DynPtr->Position);
	}
}

// Gives up the ride for a reason the log says. When the other end has a landing he is put on it, as a failed lift. Otherwise the ride ends, no lift is thought to help, and he finds the way again from where he is.
static void GiveUpTheRide(std::string const &why, DWORD now)
{
	// the lift rule: a give-up is a failed lift, so he's put on the landing he needed
	if (rideLift >= 0 && rideLift < (int)lifts.size() && lifts[(size_t)rideLift].ends[1 - rideFrom].hasLanding)
	{
		MoveHimPastTheLift(why, now);
		return;
	}

	SayAboutTheLift(lifts[(size_t)rideLift], "gives up and hops, because " + why + ". The hop is the cheat he'd have had without the lift");
	rideStage = kNotRiding;
	noLiftHelps = true;
	plannedARideAt = now;
	StartFindingTheWay(Player->ObStrategyBlock->DynPtr->Position);
}

// One frame of riding. True if that's what he did this frame.
static bool RidingALift(PLAYER_STATUS *status, DWORD now)
{
	if (rideStage == kNotRiding || rideLift < 0 || rideLift >= (int)lifts.size())
	{
		return false;
	}

	Lift const &lift = lifts[(size_t)rideLift];
	DYNAMICSBLOCK const *const dyn = Player->ObStrategyBlock->DynPtr;
	int const rideTo = 1 - rideFrom;
	DWORD const inThisStage = now - rideStageAt;

	// Waiting at a landing or standing on the car isn't being stuck
	if (rideStage != kWalkingToTheLift)
	{
		placeLastChangedAt = now;
	}

	// On the car at the stop he needs: he steps off (the 22:12 run: on liftplt's car at its top, he counted "couldn't get onto the car" three times)
	if (rideStage != kGettingOff && rideStage != kWalkingToTheLift && OnTheCarNow(lift) && CarIsStoppedAt(lift, rideTo))
	{
		rodeOnce = true;
		SetRideStage(kGettingOff, std::string("he's on the car at the ") + EndWord(rideTo) + ", where he's going, so he steps off", now);
		return true;
	}

	// THE LIFT RULE: failed it (3 boardings, a minute at it, or a ride already and waiting again), so he's put on the landing he needed. Riding and getting off
	// have their own limits
	if (rideStage != kWalkingToTheLift && rideStage != kRiding && rideStage != kGettingOff &&
		HudsonPlay_RideFailed(boardFailures, now - atTheLiftSince, rodeOnce, false))
	{
		MoveHimPastTheLift(boardFailures >= kHudsonPlayMostBoardings ? std::to_string(boardFailures) + " failed boardings" :
			rodeOnce ? std::string("he rode it, and is waiting for it again") : std::string("a minute at it without riding"), now);
		return false;
	}

	switch (rideStage)
	{
		case kWalkingToTheLift:
			if (WalkOn(status, now))
			{
				return true;
			}

			atTheLiftSince = now;   // at the lift from here: the lift rule's minute

			if (!wayGoesAllTheWay)
			{
				GiveUpTheRide("the grid's way to its landing didn't get there", now);
				return false;
			}

			SetRideStage(kWaitingForTheCar, std::string("waits for the car at the ") + EndWord(rideFrom), now);
			return true;

		case kWaitingForTheCar:
			TurnTowards(status, dyn, lift.middleX - dyn->Position.vx, lift.middleZ - dyn->Position.vz);

			if (inThisStage >= kWaitForTheCarAtMost)
			{
				GiveUpTheRide("the car didn't come in " + std::to_string((int)(kWaitForTheCarAtMost / 1000)) + " seconds", now);
				return false;
			}

			// Standing at the landing calls it, the same as for anyone (bh_platform_lift.cpp). Until it's stopped level with him, he stays where he is.
			if (!CarIsStoppedAt(lift, rideFrom))
			{
				return true;
			}

			// The first takes the second with him, so he waits until the second is beside him, as he does before a switch
			if (WaitingForTheOther(status, now, true))
			{
				return true;
			}

			// He rides on the far side of the middle from his landing, along whichever way the car is longer, so that the near side is left for the second
			{
				HudsonGridPoint const &landing = lift.ends[rideFrom].landing;
				int const roomX = lift.halfX - kHudsonGridMarineHalfWidth - 150, roomZ = lift.halfZ - kHudsonGridMarineHalfWidth - 150;

				rideSpot.vx = lift.middleX;
				rideSpot.vy = dyn->Position.vy;
				rideSpot.vz = lift.middleZ;

				if (roomX > 0 && roomX >= roomZ)
				{
					rideSpot.vx += landing.x < lift.middleX ? roomX : -roomX;
				}
				else if (roomZ > 0)
				{
					rideSpot.vz += landing.z < lift.middleZ ? roomZ : -roomZ;
				}
			}

			SetRideStage(kGettingOn, std::string("steps on at the ") + EndWord(rideFrom) + ", the car stopped at height " + std::to_string(lift.car->DynPtr->Position.vy) + ", his feet at " + std::to_string(dyn->Position.vy) + ", for the far side of the car at " + std::to_string(rideSpot.vx) + " " + std::to_string(rideSpot.vz), now);
			return true;

		case kGettingOn:
		{
			// At the far side, where his whole square is on the car
			int const onWithin = 300;

			// On the car as it moves: he's riding, wherever on it he is, and stands still
			if (!CarIsStoppedAt(lift, rideFrom) && OnTheCarNow(lift))
			{
				SetRideStage(kRiding, "rides, the car going with him on it", now);
				return true;
			}

			if (!CarIsStoppedAt(lift, rideFrom) && !OnTheCarNow(lift))
			{
				// It went before he was on it. He stops at once, which leaves him on the landing, and waits for it to come back.
				boardFailures++;
				SetRideStage(kWaitingForTheCar, "the car went before he was on it, so he stops, and waits for the car again (" + std::to_string(boardFailures) + " of " +
					std::to_string(kHudsonPlayMostBoardings) + " failed boardings)", now);
				return true;
			}

			if (AcrossTo(rideSpot.vx, rideSpot.vz) <= onWithin)
			{
				SetRideStage(kRiding, "rides, standing still on the car", now);
				return true;
			}

			if (inThisStage >= kGetOnAtMost)
			{
				boardFailures++;
				SetRideStage(kWaitingForTheCar, "couldn't get onto the car in " + std::to_string((int)(kGetOnAtMost / 1000)) + " seconds, so he waits for the car again (" +
					std::to_string(boardFailures) + " of " + std::to_string(kHudsonPlayMostBoardings) + " failed boardings)", now);
				return true;
			}

			// At full speed now, because the second has to get on behind him before it goes. It only goes 1.5 seconds after he first touches it, so he's on long before.
			TurnTowards(status, dyn, rideSpot.vx - dyn->Position.vx, rideSpot.vz - dyn->Position.vz);
			WalkForward(status);
			return true;
		}

		case kRiding:
			rodeOnce = true;

			// No keys at all: he stands where he is on top of it
			if (CarIsStoppedAt(lift, rideTo) && inThisStage > 500)
			{
				SetRideStage(kGettingOff, std::string("steps off at the ") + EndWord(rideTo), now);
				return true;
			}

			// It never went, and he isn't touching it, so he isn't on it after all
			if (CarIsStoppedAt(lift, rideFrom) && inThisStage > 4000 && !TouchingTheCar(lift))
			{
				SetRideStage(kWaitingForTheCar, "isn't on the car after all, so he waits for the car again", now);
				return true;
			}

			if (inThisStage >= kRideAtMost)
			{
				GiveUpTheRide("the ride took longer than " + std::to_string((int)(kRideAtMost / 1000)) + " seconds", now);
				return false;
			}

			return true;

		case kGettingOff:
		{
			HudsonGridPoint const &landing = lift.ends[rideTo].landing;

			if (!OverTheCar(lift, dyn->Position, kHudsonGridMarineHalfWidth) && (!TouchingTheCar(lift) || AcrossTo(landing.x, landing.z) < 400))
			{
				ridesDone++;
				rideStage = kNotRiding;
				farBehindSince = 0;
				legWaitIsDue = true;
				SayAboutTheLift(lift, std::string("is off, having ridden it from its ") + EndWord(rideFrom) + " to its " + EndWord(rideTo) + ", at " + std::to_string(dyn->Position.vx) + " " + std::to_string(dyn->Position.vy) + " " + std::to_string(dyn->Position.vz));
				StartFindingTheWay(dyn->Position);
				return true;
			}

			// It went back with him still on it, so he rides it back, and gets off at the end he got on at
			if (!CarIsStoppedAt(lift, rideTo))
			{
				// the lift rule: one ride and no getting off at his stop is a failed lift
				MoveHimPastTheLift(std::string("he rode it and didn't get off at its ") + EndWord(rideTo), now);
				return false;
			}

			if (inThisStage >= kGetOffAtMost)
			{
				GiveUpTheRide("he couldn't get off in " + std::to_string((int)(kGetOffAtMost / 1000)) + " seconds", now);
				return false;
			}

			TurnTowards(status, dyn, landing.x - dyn->Position.vx, landing.z - dyn->Position.vz);
			WalkForward(status);
			return true;
		}

		default:
			return false;
	}
}

// When the grid's search has found no way: perhaps a lift joins the two. True if he's set off for one.
static bool TryALift(VECTORCH const &here, VECTORCH const &there, DWORD now)
{
	if (rideStage != kNotRiding || ridesThisStep >= kMostRidesForAStep)
	{
		return false;
	}

	if (following ? now - plannedARideAt < kTheSecondPlansNoMoreOftenThan : noLiftHelps)
	{
		return false;
	}

	std::string said;

	plannedARideAt = now;

	if (!PlanARide(here, there, &said))
	{
		noLiftHelps = true;
		SayAboutTheStep(said);
		return false;
	}

	SayAboutTheStep(said);
	StartTheRide(here, now);
	return true;
}

// ---- What each machine says about the lifts, for the lift test and for comparing the two machines. Both lines use the Windows clock, which both games on one machine share.

// liftlog: the line agreed with the lift's own network code, so that one reader reads both: the car's place and state on every change, and once a second while it moves. name is the car's 8-byte
// name in the level, in hex, because it isn't text. sent is how many lift messages this machine has sent or had for it, and -1 means this build doesn't count them.
static void SayEachLiftsState(DWORD now)
{
	static std::map<STRATEGYBLOCK const *, int> stateSaid;
	static std::map<STRATEGYBLOCK const *, DWORD> saidAt;

	for (int i = 0; i < NumActiveStBlocks; i++)
	{
		STRATEGYBLOCK const *const block = ActiveStBlockList[i];

		if (!block || block->I_SBtype != I_BehaviourPlatform || !block->SBdataptr || !block->DynPtr)
		{
			continue;
		}

		PLATFORMLIFT_BEHAVIOUR_BLOCK const *const car = (PLATFORMLIFT_BEHAVIOUR_BLOCK const *)block->SBdataptr;
		const auto known = stateSaid.find(block);
		bool const moving = car->state == PLBS_GoingUp || car->state == PLBS_GoingDown;
		bool const changed = known == stateSaid.end() || known->second != (int)car->state;

		if (!changed && !(moving && now - saidAt[block] >= 1000))
		{
			continue;
		}

		// The end it's going to while it moves, and the end it's at while it isn't
		bool const up = car->state == PLBS_GoingUp || (car->state != PLBS_GoingDown && block->DynPtr->Position.vy - car->upHeight < car->downHeight - block->DynPtr->Position.vy);
		char name[17];
		char line[200];

		for (int b = 0; b < 8; b++)
		{
			_snprintf(name + b * 2, 3, "%02x", (unsigned char)block->SBname[b]);
		}

		name[16] = 0;
		_snprintf(line, sizeof(line) - 1, "liftlog: t=%lu name=%s y=%d state=%d end=%s sent=-1", (unsigned long)Platform_Milliseconds(), name, block->DynPtr->Position.vy, (int)car->state, up ? "up" : "down");
		line[sizeof(line) - 1] = 0;

		// The first time, which car this is, in words
		if (known == stateSaid.end())
		{
			LogString(std::string("liftlog: name=") + name + " is " + HudsonStrategies_Title(block));
		}

		// With ghostlog=yes the lift sync's own writer (Hudson_GhostLogEachFrame, hudson.cpp) writes this line, with the real count
		// of lift messages, so this one steps aside and the reader isn't given each line twice
		extern bool Hudson_GhostLogIsOn();

		if (!Hudson_GhostLogIsOn())
		{
			LogString(line);
		}
		stateSaid[block] = (int)car->state;
		saidAt[block] = now;
	}
}

// lift: where each body is, every 100 ms while it's near a lift, as this machine sees it: this machine's own player, and the other player's ghost
static void SayOneNearALift(STRATEGYBLOCK const *body, char const *who, bool mine)
{
	if (!body || !body->DynPtr)
	{
		return;
	}

	VECTORCH const place = body->DynPtr->Position;

	for (Lift const &lift : lifts)
	{
		double const acrossX = (double)place.vx - lift.middleX, acrossZ = (double)place.vz - lift.middleZ;
		double const reach = (double)lift.halfWidth + kNearALiftAcross;

		if (acrossX * acrossX + acrossZ * acrossZ > reach * reach || place.vy < lift.ends[0].standY - kNearALiftUpOrDown || place.vy > lift.ends[1].carY + kNearALiftUpOrDown)
		{
			continue;
		}

		// On the car: for his own body, touching it while over it. For the other's, which can't be felt here, over it and within 300 mm of its top.
		int const carTop = lift.car->DynPtr->Position.vy + (lift.ends[0].standY - lift.ends[0].carY);
		bool const onTheCar = mine ? TouchingTheCar(lift) && OverTheCar(lift, place) : OverTheCar(lift, place) && place.vy - carTop <= 300 && carTop - place.vy <= 300;
		char line[300];

		_snprintf(line, sizeof(line) - 1, "lift: t=%lu %s near %s: at %d %d %d, on the floor %d, on the car %d, health %d; the car at height %d, %s", (unsigned long)Platform_Milliseconds(), who, HudsonStrategies_Title(lift.car).c_str(), place.vx, place.vy, place.vz,
			body->DynPtr->IsInContactWithFloor ? 1 : 0, onTheCar ? 1 : 0, body->SBDamageBlock.Health >> ONE_FIXED_SHIFT, lift.car->DynPtr->Position.vy, LiftStateWords(CarOf(lift)->state));
		line[sizeof(line) - 1] = 0;
		LogString(line);
		return;
	}
}

// For the lift test: once in a while, says where each body near a lift is.
static void SayWhereEachIsNearALift(DWORD now)
{
	static DWORD saidAt = 0;

	if (now - saidAt < kSayWhereEachIsNearALiftEvery)
	{
		return;
	}

	saidAt = now;
	FindTheLifts();
	SayOneNearALift(Player->ObStrategyBlock, "me", true);
	SayOneNearALift(otherPlayer, "other", false);
}

// A fall, said when he lands: from the highest he was since he left the floor, to where he landed, and whether he landed on a lift's car
static void WatchForAFall()
{
	static bool wasOnTheFloor = true;
	static int highestSinceTheFloor = 0;   // the game's y goes down, so this is the smallest y
	DYNAMICSBLOCK const *const dyn = Player->ObStrategyBlock->DynPtr;
	bool const onTheFloor = dyn->IsInContactWithFloor != 0;

	if (!onTheFloor)
	{
		highestSinceTheFloor = wasOnTheFloor || dyn->Position.vy < highestSinceTheFloor ? dyn->Position.vy : highestSinceTheFloor;
	}
	else if (!wasOnTheFloor && dyn->Position.vy - highestSinceTheFloor > kSayAFallOfMoreThan)
	{
		int const lift = TheLiftHesOn();

		SayAboutTheStep("he fell " + std::to_string(dyn->Position.vy - highestSinceTheFloor) + " mm, t=" + std::to_string((unsigned long)Platform_Milliseconds()) + (lift >= 0 ? ", onto the car of " + HudsonStrategies_Title(lifts[(size_t)lift].car) : std::string("")));
	}

	wasOnTheFloor = onTheFloor;
}

// Where the first Hudson is, looked at every frame, whatever this one is doing: a fight or a search can last a while, and looked at only then, his ordinary running would look like a jump.
// In one run that moved the second up twice for nothing.
static void WatchWhereTheFirstIs(DWORD now)
{
	static VECTORCH whereHeWas = { 0, 0, 0 };
	static DWORD whenHeGotThere = 0;
	static bool seenHim = false;

	if (!following || !otherPlayer || !otherPlayer->DynPtr)
	{
		seenHim = false;
		return;
	}

	VECTORCH const there = otherPlayer->DynPtr->Position;
	int const jump = DistanceTo(there, whereHeWas);

	if (!seenHim)
	{
		seenHim = true;
		whereHeWas = there;
		whenHeGotThere = now;
		return;
	}

	// Nothing new about him this frame
	if (jump == 0)
	{
		return;
	}

	firstLastMovedAt = now;

	DWORD const took = now - whenHeGotThere;

	if (jump > kHeWasMovedFurtherThan)
	{
		heWasJustMoved = true;
		SayAboutTheStep("the first Hudson went " + std::to_string(jump) + " mm since " + std::to_string((int)took) + " ms ago, further than any late message makes him jump, so he was moved");
	}

	whereHeWas = there;
	whenHeGotThere = now;
}

// playgun=: the gun he's given, once, and asked for until it's in his hands. Every change of gun is said, so the film can be matched to who's firing what. It's the run's choice of gun,
// not something to get him through the level, so it isn't counted as a cheat.
static void SeeToHisGun(PLAYER_STATUS *status)
{
	if (gunToHold > 0 && gunToHold <= MAX_NO_OF_WEAPON_SLOTS && !gunGiven)
	{
		PLAYER_WEAPON_DATA *const weapon = &status->WeaponSlot[gunToHold - 1];

		gunGiven = true;

		if (weapon->WeaponIDNumber == NULL_WEAPON || weapon->Possessed == -1)
		{
			LogString("play: gun: slot " + std::to_string(gunToHold) + " has no gun he may have, so he keeps what he has");
			gunToHold = 0;
		}
		else
		{
			weapon->Possessed = 1;
			weapon->PrimaryMagazinesRemaining = weapon->PrimaryMagazinesRemaining < 50 ? 50 : weapon->PrimaryMagazinesRemaining;
			LogString("play: gun: he's given the gun in slot " + std::to_string(gunToHold) + ", weapon " + std::to_string((int)weapon->WeaponIDNumber) + ", with 50 spare magazines, as playgun= asks");
		}
	}

	if (gunToHold > 0 && !gunInHand)
	{
		if ((int)status->SelectedWeaponSlot == gunToHold - 1)
		{
			gunInHand = true;
		}
		else
		{
			status->Mvt_InputRequests.Flags.Rqst_WeaponNo = gunToHold;
		}
	}

	int const slotNow = (int)status->SelectedWeaponSlot;

	if (slotNow != gunSlotSaid && slotNow >= 0 && slotNow < MAX_NO_OF_WEAPON_SLOTS)
	{
		gunSlotSaid = slotNow;
		LogString("play: gun: t=" + std::to_string((unsigned long)Platform_Milliseconds()) + ", slot " + std::to_string(slotNow + 1) + " is in his hands, weapon " + std::to_string((int)status->WeaponSlot[slotNow].WeaponIDNumber));
	}
}

// ---- Following, for the second of two Hudsons. He has no list to do, because a switch pressed by both goes back to how it was. He keeps up with the first and fights what he sees.

// The floor nearest a place that can be walked to from another: the grid's way from the one towards the other ends there, even when it can't get all the way. False if there's no floor at all.
static bool FindTheFloorTowards(VECTORCH const &from, VECTORCH const &towards, HudsonGridPoint *floor)
{
	HudsonGrid &grid = HudsonNav_TheGridToSearch();
	HudsonGridSearch search = kHudsonGridSearching;

	grid.StartSearch(from.vx, from.vy, from.vz, towards.vx, towards.vy, towards.vz);

	for (int tries = 0; tries < 100 && search == kHudsonGridSearching; tries++)
	{
		search = grid.Work(kPlacesToSearchEachFrame);
	}

	if (search == kHudsonGridSearching || grid.Way().empty())
	{
		return false;
	}

	*floor = grid.Way().back();
	return true;
}

// Moves the second up to the first: to the spot behind him, or failing that, to his other side, ahead of him, or level with him on either side, each 2 m away. It's floor the grid has, that can
// be walked to from where the first stands, so it's on his side of any wall, and it's never within a metre of him or over a lift's car. It's a cheat, and counted as one.
static void MoveHimUpBehindHim(VECTORCH const &there, std::string const &why, DWORD now)
{
	DYNAMICSBLOCK const *const his = otherPlayer->DynPtr;
	// Behind and to one side, behind and to the other, beside him either way, and ahead, in that order
	static const int kTries[5][2] = { { -kBehindHimBy, kToOneSideBy }, { -kBehindHimBy, -kToOneSideBy }, { 0, kBehindHimBy }, { 0, -kBehindHimBy }, { kBehindHimBy, 0 } };

	for (int i = 0; i < 5; i++)
	{
		VECTORCH spot = there;
		HudsonGridPoint floor;

		spot.vx += MUL_FIXED(his->OrientMat.mat31, kTries[i][0]) + MUL_FIXED(his->OrientMat.mat11, kTries[i][1]);
		spot.vz += MUL_FIXED(his->OrientMat.mat33, kTries[i][0]) + MUL_FIXED(his->OrientMat.mat13, kTries[i][1]);

		if (!FindTheFloorTowards(there, spot, &floor))
		{
			continue;
		}

		VECTORCH const landing = { floor.x, floor.y, floor.z };
		bool overACar = false;

		for (Lift const &lift : lifts)
		{
			overACar = overACar || OverTheCar(lift, landing, kHudsonGridMarineHalfWidth);
		}

		if (AcrossBetween(landing, there) < kNeverNearerThan + kHudsonGridMarineHalfWidth || overACar)
		{
			continue;
		}

		MoveHimToTheFloorAt(floor, why, now);
		way.clear();
		wayAt = 0;
		return;
	}

	SayAboutTheStep("he'd have been moved up to the other Hudson, because " + why + ", but the grid has no floor 2 m from him that isn't on a lift");
}

// He's nearer the first than he should ever be, or the first has backed into him: he faces him and steps back, unless that would take him over the edge of a shaft
static void StepBackFrom(PLAYER_STATUS *status, DYNAMICSBLOCK const *dyn, VECTORCH const &there, DWORD now)
{
	static DWORD saidAt = 0;
	VECTORCH behindMe = dyn->Position;

	behindMe.vx -= MUL_FIXED(dyn->OrientMat.mat31, kNeverNearerThan);
	behindMe.vz -= MUL_FIXED(dyn->OrientMat.mat33, kNeverNearerThan);
	placeLastChangedAt = now;
	TurnTowards(status, dyn, there.vx - dyn->Position.vx, there.vz - dyn->Position.vz);

	if (now - saidAt >= 2000)
	{
		saidAt = now;
		SayAboutTheStep("he's within " + std::to_string(kNeverNearerThan) + " mm of the other Hudson, so he steps back");
	}

	if (OverACarThatIsntLevelWith(behindMe, dyn->Position.vy))
	{
		return;
	}

	status->Mvt_InputRequests.Flags.Rqst_Backward = 1;
	status->Mvt_MotionIncrement = -ONE_FIXED;
}

// The lift whose car a place is on: over its square, and within 300 mm of its top. -1 if none.
static int TheCarAPlaceIsOn(VECTORCH const &place)
{
	for (size_t n = 0; n < lifts.size(); n++)
	{
		Lift const &lift = lifts[n];
		int const carTop = lift.car->DynPtr->Position.vy + (lift.ends[0].standY - lift.ends[0].carY);

		if (OverTheCar(lift, place) && place.vy - carTop <= 300 && carTop - place.vy <= 300)
		{
			return (int)n;
		}
	}

	return -1;
}

// Where the second stands on a car the first is already on: on the other side of the middle from him, along whichever way the car is longer, with a metre between their squares. False if
// the car is too small for that.
static bool ASpotOnTheCarAwayFrom(Lift const &lift, VECTORCH const &him, VECTORCH *spot)
{
	int const roomX = lift.halfX - kHudsonGridMarineHalfWidth - 150, roomZ = lift.halfZ - kHudsonGridMarineHalfWidth - 150;

	if (roomX < 0 || roomZ < 0)
	{
		return false;
	}

	spot->vx = lift.middleX;
	spot->vy = him.vy;
	spot->vz = lift.middleZ;

	if (roomX >= roomZ)
	{
		spot->vx += him.vx > lift.middleX ? -roomX : roomX;
	}
	else
	{
		spot->vz += him.vz > lift.middleZ ? -roomZ : roomZ;
	}

	return AcrossBetween(*spot, him) >= kGapOnACar + 2 * kHudsonGridMarineHalfWidth;
}

// Is a car stopped at an end that's level with these feet?
static bool CarIsStoppedLevelWith(Lift const &lift, int feetY)
{
	for (int end = 0; end < 2; end++)
	{
		if (CarIsStoppedAt(lift, end) && lift.ends[end].standY - feetY <= kSameLevelWithin && feetY - lift.ends[end].standY <= kSameLevelWithin)
		{
			return true;
		}
	}

	return false;
}

// One frame of the second Hudson: follows the first, stopping when he is near enough, and being moved up behind him if he stays too far behind for too long.
static void FollowHim(PLAYER_STATUS *status, DWORD now)
{
	if (!otherPlayer)
	{
		return;
	}

	DYNAMICSBLOCK const *const dyn = Player->ObStrategyBlock->DynPtr;
	VECTORCH const there = otherPlayer->DynPtr->Position;
	int const distance = DistanceTo(dyn->Position, there);
	int const upOrDown = there.vy - dyn->Position.vy;
	bool const heWasMoved = heWasJustMoved;

	heWasJustMoved = false;

	if (distance <= kTooFarBehind)
	{
		farBehindSince = 0;
	}
	else if (farBehindSince == 0)
	{
		farBehindSince = now;
	}

	static std::string saidAboutTheCar;
	std::string sayAboutTheCar;
	int const carHesOn = TheLiftHesOn();
	int const carTheFirstIsOn = TheCarAPlaceIsOn(there);
	VECTORCH const spot = TheSpotBehindHim();

	static bool carMovedWithHimOn = false;

	if (carHesOn < 0)
	{
		carMovedWithHimOn = false;
	}

	// On a car that's moving, he stands still, whatever else is going on
	if (carHesOn >= 0 && !CarIsStoppedAt(lifts[(size_t)carHesOn], 0) && !CarIsStoppedAt(lifts[(size_t)carHesOn], 1))
	{
		carMovedWithHimOn = true;
		placeLastChangedAt = now;
		return;
	}

	// Never nearer than a metre: if he is, or the first has backed into him, he steps back
	if (distance < kNeverNearerThan)
	{
		StepBackFrom(status, dyn, there, now);
		return;
	}

	// The first was moved by a cheat, so this one comes too, and it's counted as his own cheat
	if (heWasMoved && distance > kCloseEnoughToHim)
	{
		farBehindSince = 0;
		MoveHimUpBehindHim(there, "the first Hudson was moved, so this one comes too, " + std::to_string(distance) + " mm", now);
		return;
	}

	// He's on a car that has stopped, and the first isn't on it: he gets off at once, towards the spot behind him, before it takes him away
	if (carHesOn >= 0 && carTheFirstIsOn != carHesOn && upOrDown <= kSameLevelWithin && upOrDown >= -kSameLevelWithin)
	{
		placeLastChangedAt = now;
		TurnTowards(status, dyn, spot.vx - dyn->Position.vx, spot.vz - dyn->Position.vz);
		WalkForward(status);
		return;
	}

	// Both on the same car: he stays where he is while it waits to go and while it moves. When it has taken them to the other end, the one nearer the landing there gets off first, so that
	// neither walks into the other. If that's him, he walks off past the landing.
	if (carHesOn >= 0 && carTheFirstIsOn == carHesOn)
	{
		Lift const &lift = lifts[(size_t)carHesOn];
		HudsonGridPoint const &landing = lift.ends[CarIsStoppedAt(lift, 0) ? 0 : 1].landing;
		VECTORCH const landingPlace = { landing.x, landing.y, landing.z };

		placeLastChangedAt = now;

		if (carMovedWithHimOn && AcrossBetween(dyn->Position, landingPlace) < AcrossBetween(there, landingPlace))
		{
			TurnTowards(status, dyn, landing.x - dyn->Position.vx, landing.z - dyn->Position.vz);
			WalkForward(status);
			return;
		}

		TurnTowards(status, dyn, there.vx - dyn->Position.vx, there.vz - dyn->Position.vz);
		return;
	}

	// The first is on a car, and this one isn't. He gets on after him if the car is stopped level with him, the first is wholly on it, there's room for a metre between them, and he's near
	// enough to be on before it goes. Otherwise he waits at the landing for the next trip.
	if (carTheFirstIsOn >= 0)
	{
		Lift const &lift = lifts[(size_t)carTheFirstIsOn];
		VECTORCH onTheCar;
		bool const room = ASpotOnTheCarAwayFrom(lift, there, &onTheCar);
		bool const level = CarIsStoppedLevelWith(lift, dyn->Position.vy);
		bool const firstIsWhollyOn = OverTheCar(lift, there, -kHudsonGridMarineHalfWidth);
		bool const nearEnough = OverTheCar(lift, dyn->Position, kJoinTheRideFromWithin);
		bool const alreadyGettingOn = OverTheCar(lift, dyn->Position, kHudsonGridMarineHalfWidth);

		if (room && (level || alreadyGettingOn) && firstIsWhollyOn && (nearEnough || alreadyGettingOn))
		{
			sayAboutTheCar = "gets on after the first, on the other side of the car from him";

			if (sayAboutTheCar != saidAboutTheCar)
			{
				saidAboutTheCar = sayAboutTheCar;
				SayAboutTheLift(lift, sayAboutTheCar);
			}

			placeLastChangedAt = now;
			TurnTowards(status, dyn, onTheCar.vx - dyn->Position.vx, onTheCar.vz - dyn->Position.vz);

			if (AcrossBetween(dyn->Position, onTheCar) > 300)
			{
				WalkForward(status);
			}

			return;
		}

		sayAboutTheCar = std::string("waits at the landing for the next trip, because ") + (!room ? "the car has no room for both with a metre between them" : !level ? "the car isn't level with him" : !firstIsWhollyOn ? "the first isn't wholly on it yet" : "he's too far from it to be on before it goes");

		if (sayAboutTheCar != saidAboutTheCar && (level || !room))
		{
			saidAboutTheCar = sayAboutTheCar;
			SayAboutTheLift(lift, sayAboutTheCar);
		}

		placeLastChangedAt = now;
		TurnTowards(status, dyn, there.vx - dyn->Position.vx, there.vz - dyn->Position.vz);

		// Waiting at the landing, he still looks for a way every so often, so that once the first has gone up, he plans a ride of his own
		if (now - lookedForHimAt >= kLookForHimEvery * 3)
		{
			StartFindingTheWay(dyn->Position);
		}

		return;
	}

	saidAboutTheCar.clear();

	// At the spot behind him, or as near the first as he ever stops: this is where he wants to be, so standing still here isn't being stuck
	if (distance <= kStopsWithin || AcrossBetween(dyn->Position, spot) <= kAtTheSpotWithin)
	{
		placeLastChangedAt = now;
		timesStuckHere = 0;
		TurnTowards(status, dyn, there.vx - dyn->Position.vx, there.vz - dyn->Position.vz);
		return;
	}

	// Too far behind for longer than the first waits for him. Why he's behind comes first: a door shut on this machine here is a sync failure, and the table looks for these lines.
	if (farBehindSince != 0 && now - farBehindSince >= kCatchUpAfter)
	{
		farBehindSince = 0;
		SayAboutTheStep("fell behind: " + TheDoorBetween(dyn->Position, there));
		SayWhatsHoldingHim();
		MoveHimUpBehindHim(there, "he's been more than " + std::to_string(kTooFarBehind) + " mm behind for " + std::to_string((int)(kCatchUpAfter / 1000)) + " seconds, which is longer than the first waits for him, and is " + std::to_string(distance) + " mm behind now", now);
		return;
	}

	if (now - lookedForHimAt >= kLookForHimEvery)
	{
		StartFindingTheWay(dyn->Position);
		return;
	}

	// The grid knows no way to him, but he's near and on much the same level, so straight at him, the way a player would go. It isn't a cheat: if something's in the way, it stops him. Not onto
	// a lift's car that isn't stopped level with him, though, which would be walking into the shaft: then he stands and waits.
	bool const straightAtHim = !wayGoesAllTheWay && distance <= kWalkStraightAtHimWithin && upOrDown <= kSameLevelWithin && upOrDown >= -kSameLevelWithin;

	if (straightAtHim && OverACarThatIsntLevelWith(there, dyn->Position.vy))
	{
		placeLastChangedAt = now;
		TurnTowards(status, dyn, there.vx - dyn->Position.vx, there.vz - dyn->Position.vz);
		return;
	}

	if (straightAtHim != walkingStraightAtHim)
	{
		walkingStraightAtHim = straightAtHim;
		SayAboutTheStep(straightAtHim ? "the grid knows no way to the other Hudson, " + std::to_string(distance) + " mm away, so he walks straight at him" : "he goes back to the grid's way");
	}

	if (straightAtHim)
	{
		TurnTowards(status, dyn, spot.vx - dyn->Position.vx, spot.vz - dyn->Position.vz);
		WalkForward(status);
		return;
	}

	WalkOn(status, now);
}

// ---- Waiting, for the first of two Hudsons

// True while he's standing, waiting for the second. He waits when the second is far behind, and, when he's asked to, until the second is beside him: before each new leg, before a switch, and
// before he gets on a lift. The log says why and for how long. The wait ends when the second is beside him, or when it has lasted as long as it may.
static bool WaitingForTheOther(PLAYER_STATUS *status, DWORD now, bool wantsHimBeside)
{
	if (following || !otherPlayer || !otherPlayer->DynPtr)
	{
		return false;
	}

	DYNAMICSBLOCK const *const dyn = Player->ObStrategyBlock->DynPtr;
	VECTORCH const there = otherPlayer->DynPtr->Position;
	int const distance = DistanceTo(dyn->Position, there);
	bool const besideHim = distance <= kBesideHim;

	// After a wait that ran out, he waits again once the second has been beside him, or after a while anyway: in the first lift pair the second was stuck 3.5 m away, and was then left
	// 36 m behind for good
	if (besideHim || (!mayWaitAgain && now - waitRanOutAt >= kWaitAgainAfter))
	{
		mayWaitAgain = true;
	}

	if (waitingSince == 0)
	{
		bool const farBehind = distance > kWaitWhenFurtherThan;
		bool const notBesideHim = wantsHimBeside && !besideHim;

		if (!mayWaitAgain || (!farBehind && !notBesideHim))
		{
			return false;
		}

		waitingSince = now;
		SayAboutTheStep("he waits for the other Hudson, who is " + std::to_string(distance) + " mm away, " + (farBehind ? std::string("too far behind") : "so that both go on to " + StepTitle() + " together"));
	}

	DWORD const waited = now - waitingSince;

	if (besideHim || waited >= kWaitAtMost)
	{
		char seconds[20];

		_snprintf(seconds, sizeof(seconds) - 1, "%.1f", waited / 1000.0);
		seconds[sizeof(seconds) - 1] = 0;
		SayAboutTheStep(besideHim ? std::string("the other Hudson is beside him after a wait of ") + seconds + " seconds, so he goes on"
			: std::string("he waited ") + seconds + " seconds and the other Hudson is still " + std::to_string(distance) + " mm away, so he goes on without him");
		waitingSince = 0;
		waitsDone++;
		waitedMilliseconds += waited;
		mayWaitAgain = besideHim;
		waitRanOutAt = now;

		// Waiting is neither being stuck nor taking too long over the step
		stepStartedAt += waited;
		placeLastChangedAt = now;
		return false;
	}

	placeLastChangedAt = now;
	TurnTowards(status, dyn, there.vx - dyn->Position.vx, there.vz - dyn->Position.vz);
	return true;
}

// A lift's car goes to its other end whenever someone stands on it, again and again, in a game of one too (bh_platform_lift.cpp). So with nothing left to do, he doesn't stand on one: once it
// has stopped, he walks off it, towards where his last step was.
static void StepOffALift(PLAYER_STATUS *status)
{
	DYNAMICSBLOCK const *const dyn = Player->ObStrategyBlock->DynPtr;
	STRATEGYBLOCK const *lift = 0;

	for (COLLISIONREPORT const *report = dyn->CollisionReportPtr; report; report = report->NextCollisionReportPtr)
	{
		if (report->ObstacleSBPtr && report->ObstacleSBPtr->I_SBtype == I_BehaviourPlatform && report->ObstacleSBPtr->SBdataptr)
		{
			lift = report->ObstacleSBPtr;
		}
	}

	if (!lift || steps.empty())
	{
		saidHesOnALift = false;
		return;
	}

	PLATFORMLIFT_BEHAVIOUR_BLOCK const *const car = (PLATFORMLIFT_BEHAVIOUR_BLOCK const *)lift->SBdataptr;

	if (car->state == PLBS_GoingUp || car->state == PLBS_GoingDown)
	{
		return;
	}

	if (!saidHesOnALift)
	{
		saidHesOnALift = true;
		SayAboutTheStep("he's standing on " + HudsonStrategies_Title(lift) + " with nothing left to do, so he walks off it");
	}

	HudsonPlayStep const &last = steps.back();

	TurnTowards(status, dyn, last.x - dyn->Position.vx, last.z - dyn->Position.vz);
	WalkForward(status);
}

// ---- What each machine sees: the step's switches and the lifts, said when they change, with the Windows clock, which is the same for both games on one machine. The two logs line up on it.

// Says what something is now, if that isn't what it was last time. "more" goes on the end of the line, but isn't part of what's compared: a moving car's height would be new every time.
static void SayWhenOneChanges(std::string const &what, std::string const &state, std::string const &more)
{
	const auto known = watchedStates.find(what);

	if (known != watchedStates.end() && known->second == state)
	{
		return;
	}

	char time[20];

	_snprintf(time, sizeof(time) - 1, "%lu", (unsigned long)Platform_Milliseconds());
	time[sizeof(time) - 1] = 0;
	LogString(std::string("play: watch: t=") + time + " " + what + (known == watchedStates.end() ? " is " : " was " + known->second + ", and is now ") + state + more);
	watchedStates[what] = state;
}

// Every kLookAtWhatsWatchedEvery milliseconds: says what has become of each switch the steps are about and of each lift, when one changes.
static void LookAtWhatsWatched(DWORD now)
{
	if (now - lookedAtWhatsWatchedAt < kLookAtWhatsWatchedEvery)
	{
		return;
	}

	lookedAtWhatsWatchedAt = now;

	for (HudsonPlayStep const &step : watchedSteps)
	{
		STRATEGYBLOCK const *const target = HudsonStrategies_Find(step.name.c_str());

		SayWhenOneChanges(step.name, target ? HudsonStrategies_State(target) : std::string("not here"), "");
	}
}

// ---- Doing the step, once he's there

// The drop step: straight at the place, no grid, till he has fallen 2 m or is within 600 mm of it across; 20 s at most, then he goes on
// Walks him straight at a place whichever way he's facing, with forward and sidestep together, as SteerAlongTheWay does, so his aim can be on a chaser meanwhile
// (a jump or a drop step)
static void WalkStraightAt(PLAYER_STATUS *status, DYNAMICSBLOCK const *dyn, int toX, int toZ, int howHard)
{
	double const length = sqrt((double)toX * toX + (double)toZ * toZ);

	if (length < 1.0)
	{
		return;
	}

	double const ahead = ((double)toX * dyn->OrientMat.mat31 + (double)toZ * dyn->OrientMat.mat33) / (65536.0 * length);
	double const side = ((double)toX * dyn->OrientMat.mat11 + (double)toZ * dyn->OrientMat.mat13) / (65536.0 * length);
	int forwardControl = 0, sideControl = 0;

	HudsonPlay_WalkControls(ahead, side, howHard, &forwardControl, &sideControl);
	status->Mvt_MotionIncrement = forwardControl;
	status->Mvt_SideStepIncrement = sideControl;
	status->Mvt_InputRequests.Flags.Rqst_Forward = forwardControl > 0 ? 1 : 0;
	status->Mvt_InputRequests.Flags.Rqst_Backward = forwardControl < 0 ? 1 : 0;
	status->Mvt_InputRequests.Flags.Rqst_SideStepRight = sideControl > 0 ? 1 : 0;
	status->Mvt_InputRequests.Flags.Rqst_SideStepLeft = sideControl < 0 ? 1 : 0;
	walkedLastFrame = true;
	CrouchWhereItsLow(status);
}

// The drop step: he walks on towards the step's place and the step is done once he has fallen 2000 mm or is within 600 mm across of the place.
static void DoTheDrop(PLAYER_STATUS *status, DWORD now)
{
	HudsonPlayStep const &step = steps[stepAt];
	DYNAMICSBLOCK const *const dyn = Player->ObStrategyBlock->DynPtr;
	int const toX = step.x - dyn->Position.vx, toZ = step.z - dyn->Position.vz;
	int const across = (int)sqrt((double)toX * toX + (double)toZ * toZ);
	int const fallen = dyn->Position.vy - dropStartY;

	if (fallen >= 2000 || across <= 600)
	{
		SayAboutTheStep("he dropped to " + step.name + ", falling " + std::to_string(fallen) + " mm, " + std::to_string(across) + " mm across from the place");
		NextStep(true);
		return;
	}

	if (now - dropStartedAt >= 20000)
	{
		SayAboutTheStep("he couldn't drop to " + step.name + " in 20 s, so he goes on");
		NextStep(false);
		return;
	}

	TurnTowards(status, dyn, toX, toZ);
	WalkStraightAt(status, dyn, toX, toZ, ONE_FIXED);
}

// JUMP (bypass rests on a dais in med02, 780 mm tall with four vertical faces and no ramp, and a player jumps up onto it; every full
// run ended that step with the 90 s move): straight at the place, no grid, jumping when he's within 1.2 m of it across and on the floor (once a second at most), till
// he's up there: within 600 mm across, on the floor, a step or less under its height. 15 s at most
static void DoTheJump(PLAYER_STATUS *status, DWORD now)
{
	HudsonPlayStep const &step = steps[stepAt];
	DYNAMICSBLOCK const *const dyn = Player->ObStrategyBlock->DynPtr;
	int const toX = step.x - dyn->Position.vx, toZ = step.z - dyn->Position.vz;
	int const across = (int)sqrt((double)toX * toX + (double)toZ * toZ);
	int const below = dyn->Position.vy - step.y;   // y goes down: how far under the place his feet are

	if (HudsonPlay_JumpedUp(across, below, dyn->IsInContactWithFloor != 0))
	{
		SayAboutTheStep("he jumped up onto " + step.name + ", " + std::to_string(across) + " mm across from the place");
		NextStep(true);
		return;
	}

	if (now - jumpStartedAt >= 15000)
	{
		SayAboutTheStep("he couldn't jump up onto " + step.name + " in 15 s, so he goes on");
		NextStep(false);
		return;
	}

	// flat out, half speed near it, nothing over it: a jump at full speed carries him over a 3.9 m dais (HudsonPlay_JumpWalk)
	TurnTowards(status, dyn, toX, toZ);

	if (HudsonPlay_JumpWalk(across) > 0)
	{
		WalkStraightAt(status, dyn, toX, toZ, HudsonPlay_JumpWalk(across));
	}

	if (dyn->IsInContactWithFloor && across <= 1200 && below > kHudsonGridStepUp && now - jumpedAt >= 1000)
	{
		status->Mvt_InputRequests.Flags.Rqst_Jump = 1;
		jumpedAt = now;
		SayAboutTheStep("he jumps, " + std::to_string(across) + " mm across from " + step.name + " and " + std::to_string(below) + " mm under it");
	}
}

// The press step: faces the switch and presses the use key, up to kMostPresses times, and says what state it was in before and after.
static void DoThePress(PLAYER_STATUS *status, DWORD now)
{
	HudsonPlayStep const &step = steps[stepAt];
	STRATEGYBLOCK *const target = HudsonStrategies_Find(step.name.c_str());
	DYNAMICSBLOCK const *const dyn = Player->ObStrategyBlock->DynPtr;

	if (!target)
	{
		SayAboutTheStep(step.name + " has gone");
		NextStep(false);
		return;
	}

	std::string const state = HudsonStrategies_State(target);

	if (pressesTried > 0 && state != stateBefore)
	{
		SayAboutTheStep("the press worked: " + step.name + " was " + stateBefore + ", and is now " + state);
		NextStep(true);
		return;
	}

	// Before the first press, the other Hudson comes to his side, so that both go on together
	if (pressesTried == 0 && switchWaitIsDue)
	{
		if (WaitingForTheOther(status, now, true))
		{
			return;
		}

		switchWaitIsDue = false;
	}

	if (pressesTried >= kMostPresses && now - lastPressAt >= kTimeBetweenPresses)
	{
		// All of that from too far away says nothing about the switch, so he gets one go at it from close up
		if (!movedToThisStep && DistanceTo(Global_VDB_Ptr->VDB_World, WhereItIs(target, StepPlace())) > kUseKeyReachesAhead)
		{
			MoveHimToTheStep("the use key doesn't reach from here", now);
			pressesTried = 0;
			lastPressAt = 0;
			return;
		}

		SayAboutTheStep("he pressed " + step.name + " " + std::to_string(kMostPresses) + " times and it stayed " + state + ", so he goes on");
		NextStep(false);
		return;
	}

	VECTORCH const place = WhereItIs(target, StepPlace());
	int const toX = place.vx - dyn->Position.vx, toZ = place.vz - dyn->Position.vz;

	TurnTowards(status, dyn, toX, toZ);
	LookUpOrDownAt(status, place);

	bool const facing = HudsonPlay_AimedWell(HudsonPlay_AngleToTurn(dyn->OrientMat.mat31, dyn->OrientMat.mat33, toX, toZ));

	if (facing && pressesTried < kMostPresses && (lastPressAt == 0 || now - lastPressAt >= kTimeBetweenPresses))
	{
		int const distance = DistanceTo(Global_VDB_Ptr->VDB_World, place);

		stateBefore = state;
		lastPressAt = now;
		pressesTried++;
		status->Mvt_InputRequests.Flags.Rqst_Operate = 1;
		SayAboutTheStep("he presses the use key at " + step.name + ", which is " + state + ", from " + std::to_string(distance) + " mm" + (distance > kUseKeyReachesAhead ? ", which is further than it reaches" : ""));
	}
}

// The destroy or kill step: faces what the step names and shoots at it until it is gone, with patience as how long that may take. When it is gone the step has worked, and with doorwalls= a new grid is built without it.
static void DoTheShooting(PLAYER_STATUS *status, DWORD now, DWORD patience)
{
	HudsonPlayStep const &step = steps[stepAt];
	STRATEGYBLOCK *const target = HudsonStrategies_Find(step.name.c_str());

	if (HudsonPlay_TargetIsGone(target != 0, target && target->SBflags.please_destroy_me, targetHealthAtStart, target ? target->SBDamageBlock.Health : 0))
	{
		SayAboutTheStep(step.name + " is gone");
		NextStep(true);

		// doorwalls=yes: the level has changed where it was, so a new grid without it, built on its own thread while he waits (it took 0.7 s on Genshd1)
		if (doorWalls && HudsonNav_StartANewGrid())
		{
			LogString("play: a new grid, because " + step.name + " is gone");
			phase = kWaitingForTheGrid;
		}

		return;
	}

	if (shootingStartedAt == 0)
	{
		shootingStartedAt = now;
	}

	if (now - shootingStartedAt >= patience)
	{
		KillItForHim(target, step.name, "he's been at it for " + std::to_string((int)(patience / 1000)) + " seconds");
		NextStep(false);
		return;
	}

	// He only fires at what he can see. If it's gone somewhere else, he goes after it, the way a player would.
	if (!ItsInSightAndRange(target))
	{
		StartFindingTheWay(Player->ObStrategyBlock->DynPtr->Position);
		return;
	}

	VECTORCH place;

	GetTargetingPointOfObject_Far(target, &place);
	FireAt(status, place);
}

// A pickup that has gone while he's on his way to it: he walked over it or landed on it (the medlab section run 2026-11-20-234549: bypass went as he landed on the
// dais, and his way, with nothing there to walk onto, took him off it and away until the 90 s move). Done, as DoThePickUp says once he's there
static bool PickedUpOnHisWay()
{
	if (following || stepAt >= steps.size() || steps[stepAt].kind != kHudsonPlayPickUp)
	{
		return false;
	}

	STRATEGYBLOCK const *const target = HudsonStrategies_Find(steps[stepAt].name.c_str());

	if (target && !target->SBflags.please_destroy_me)
	{
		return false;
	}

	SayAboutTheStep(steps[stepAt].name + " has gone from where it was, on his way to it: he walked over it");
	NextStep(true);
	return true;
}

// The pick-up step: he keeps walking at the thing, because walking onto it picks it up. The step is done when it is gone from where it was, and after kWaitToPickUp it is given up.
static void DoThePickUp(PLAYER_STATUS *status, DWORD now)
{
	HudsonPlayStep const &step = steps[stepAt];
	STRATEGYBLOCK const *const target = HudsonStrategies_Find(step.name.c_str());

	// Walking onto it is what picks it up, so he keeps walking at it until it goes
	if (!target || target->SBflags.please_destroy_me)
	{
		SayAboutTheStep(step.name + " has gone from where it was");
		NextStep(true);
		return;
	}

	if (now - phaseStartedAt >= kWaitToPickUp)
	{
		if (!movedToThisStep)
		{
			MoveHimToTheStep(step.name + " is still there and he couldn't walk onto it", now);
			phaseStartedAt = now;
			return;
		}

		SayAboutTheStep(step.name + " is still there, so he goes on");
		NextStep(false);
		return;
	}

	DYNAMICSBLOCK const *const dyn = Player->ObStrategyBlock->DynPtr;
	VECTORCH const place = WhereItIs(target, StepPlace());
	int const toX = place.vx - dyn->Position.vx, toZ = place.vz - dyn->Position.vz;

	// Only measured across, because it may be lying on the floor and his middle is well above that
	if (!HudsonPlay_ReachedPoint(toX, toZ, 0, kPickedUpFrom, 1))
	{
		TurnTowards(status, dyn, toX, toZ);
		WalkForward(status);
	}
}

// Does the step he is on, according to its kind.
static void DoTheStep(PLAYER_STATUS *status, DWORD now)
{
	HudsonPlayStep const &step = steps[stepAt];

	switch (step.kind)
	{
		case kHudsonPlayPress:
			DoThePress(status, now);
			break;

		case kHudsonPlayWalkInto:
			if (!TheWalkInSwitchWentOff() && now - phaseStartedAt >= kStandOnAPlaceFor)
			{
				SayAboutTheStep("he got to " + step.name + " and it stayed " + stateBefore + ", so he goes on");
				NextStep(false);
			}
			break;

		case kHudsonPlayPickUp:
			DoThePickUp(status, now);
			break;

		case kHudsonPlayDestroy:
			DoTheShooting(status, now, kGiveUpOnShootingSomething);
			break;

		// a place: done once he's there (the grid's way went all the way), or as near as the grid knows, which doesn't count as done
		case kHudsonPlayDrop:
			DoTheDrop(status, now);
			break;

		case kHudsonPlayJumpUp:
			DoTheJump(status, now);
			break;

		case kHudsonPlayGoTo:
			SayAboutTheStep(wayGoesAllTheWay ? "he got to " + step.name : "he got as near to " + step.name + " as the grid knows, so he goes on");
			NextStep(wayGoesAllTheWay);
			break;

		default:
			DoTheShooting(status, now, kGiveUpOnAKill);
			break;
	}
}

// ---- What's kept for watching him. None of this changes what he does.

// Where he is goes on the trail each time he's gone far enough. A very long run loses its oldest part, rather than going on growing.
static void AddToTheTrail()
{
	VECTORCH const placeNow = Player->ObStrategyBlock->DynPtr->Position;
	HudsonGridPoint const point = { placeNow.vx, placeNow.vy, placeNow.vz };

	if (!trail.empty())
	{
		double const x = (double)point.x - trail.back().x, z = (double)point.z - trail.back().z;

		if (x * x + z * z < (double)kTrailPointEvery * kTrailPointEvery)
		{
			return;
		}
	}

	if (trail.size() >= kTrailMostPoints)
	{
		trail.erase(trail.begin(), trail.begin() + kTrailMostPoints / 8);
	}

	trail.push_back(point);
}

// How far he is from his way this frame, and how long he's been pushing without getting anywhere, for the run's result. Only while he's walking the way: a fight takes him off it on purpose.
static void MeasureHowWellHesFollowing(DWORD now)
{
	DWORD const sinceLastFrame = lastFrameAt ? now - lastFrameAt : 0;

	lastFrameAt = now;

	// Only what was worked out while he was walking on the way last frame
	if (phase != kWalking || !walkedLastFrame || !onTheWayNow)
	{
		return;
	}

	strayAdded += offTheWayNow;
	strayFrames++;
	strayMost = offTheWayNow > strayMost ? offTheWayNow : strayMost;

	// Past half of what counts as stuck, near enough the same place, and trying to walk
	if (walkedLastFrame && now - placeLastChangedAt > kHudsonPlayStuckAfter / 2)
	{
		stuckMilliseconds += sinceLastFrame;
	}
}

// His speeds so far, walked forwards, backwards and sideways of his facing, against what's asked: the marine's 15000 mm/s every way while he sprints (he should move looking at aliens as fast as he can run forward)
static void SayHisSpeeds()
{
	static char const *const kWays[3] = { "forwards", "sideways", "backwards" };
	std::string line = "play: his speeds so far:";

	for (int i = 0; i < 3; i++)
	{
		line += std::string(i ? "," : "") + " " + kWays[i] + " " + std::to_string(secondsEachWay[i] ? movedEachWay[i] / secondsEachWay[i] : 0) + " mm/s over " +
			std::to_string(secondsEachWay[i]) + " s";
	}

	if (secondsBackTurning > 0)
	{
		line += " (" + std::to_string(secondsBackTurning) + " of them turning over 90 deg, at " + std::to_string(movedBackTurning / secondsBackTurning) + " mm/s)";
	}

	LogString(line + "; asked " + std::to_string(rearGuardWithin > 0 ? 15000 : 0) + (rearGuardWithin > 0 ? " mm/s every way (sprinting, MARINE_MOVESCALE)" :
		" (no rear guard: he slows for bends)"));
}

// One line a second, for reading a stall afterwards: where he is, where he's making for, how fast the game is asked to move him and how far he really went, and what he's touching.
static void SayThisSecond(PLAYER_STATUS const *status, DWORD now)
{
	if (now - saidThisSecondAt < 1000)
	{
		return;
	}

	saidThisSecondAt = now;
	secondsSaid++;

	DYNAMICSBLOCK const *const dyn = Player->ObStrategyBlock->DynPtr;
	VECTORCH const placeNow = dyn->Position;
	double const movedX = (double)placeNow.vx - placeASecondAgo.vx, movedZ = (double)placeNow.vz - placeASecondAgo.vz;
	int const moved = (int)sqrt(movedX * movedX + movedZ * movedZ);
	double const speedX = dyn->LinVelocity.vx, speedZ = dyn->LinVelocity.vz;
	char text[300];

	placeASecondAgo = placeNow;

	// how far his facing turned this second (is it inertia on turns, or steering? run 235943)
	int const turned = abs(HudsonPlay_AngleToTurn(dyn->OrientMat.mat31, dyn->OrientMat.mat33, facingXASecondAgo, facingZASecondAgo)) * 360 / kHudsonPlayWholeTurn;

	facingXASecondAgo = dyn->OrientMat.mat31;
	facingZASecondAgo = dyn->OrientMat.mat33;

	// his speeds each way of his facing, for SayHisSpeeds: only a second he was walking, on the floor and not riding
	if (walkedLastFrame && dyn->IsInContactWithFloor && rideStage == kNotRiding && moved < 30000)
	{
		HudsonPlayMoveKind const kind = HudsonPlay_MoveKind(dyn->OrientMat.mat31, dyn->OrientMat.mat33, movedX, movedZ);

		movedEachWay[kind] += moved;
		secondsEachWay[kind]++;

		if (kind == kHudsonPlayMovedBackwards && turned > 90)
		{
			secondsBackTurning++;
			movedBackTurning += moved;
		}
	}

	if (secondsSaid % 30 == 0)
	{
		SayHisSpeeds();
	}

	if (wayAt < way.size())
	{
		HudsonGridPoint const &point = way[wayAt];
		int const toX = point.x - placeNow.vx, toZ = point.z - placeNow.vz;

		_snprintf(text, sizeof(text) - 1, "second %d: at %d %d %d, point %d of %d at %d %d %d, %d mm across, %d up or down, %d off the way, turn off by %d, walk asked %d, speed asked %d, moved %d, turned %d deg, on the floor %d, health %d", secondsSaid, placeNow.vx, placeNow.vy, placeNow.vz, (int)wayAt + 1, (int)way.size(), point.x, point.y, point.z, (int)sqrt((double)toX * toX + (double)toZ * toZ), point.y - placeNow.vy, offTheWayNow,
			HudsonPlay_AngleToTurn(dyn->OrientMat.mat31, dyn->OrientMat.mat33, toX, toZ), walkedLastFrame ? 1 : 0, (int)sqrt(speedX * speedX + speedZ * speedZ), moved, turned, dyn->IsInContactWithFloor ? 1 : 0, Player->ObStrategyBlock->SBDamageBlock.Health >> ONE_FIXED_SHIFT);
	}
	else
	{
		_snprintf(text, sizeof(text) - 1, "second %d: at %d %d %d, no point to walk to, walk asked %d, speed asked %d, moved %d, turned %d deg, on the floor %d, health %d", secondsSaid, placeNow.vx, placeNow.vy, placeNow.vz, walkedLastFrame ? 1 : 0, (int)sqrt(speedX * speedX + speedZ * speedZ), moved, turned, dyn->IsInContactWithFloor ? 1 : 0, Player->ObStrategyBlock->SBDamageBlock.Health >> ONE_FIXED_SHIFT);
	}

	text[sizeof(text) - 1] = 0;

	std::string line = std::string("play: ") + text + ", in room " + RoomOf(Player->ObStrategyBlock);
	int shown = 0;

	for (COLLISIONREPORT const *report = dyn->CollisionReportPtr; report && shown < 3; report = report->NextCollisionReportPtr, shown++)
	{
		char facing[60];

		_snprintf(facing, sizeof(facing) - 1, " facing %d %d %d", report->ObstacleNormal.vx, report->ObstacleNormal.vy, report->ObstacleNormal.vz);
		facing[sizeof(facing) - 1] = 0;
		line += std::string(", touching ") + (report->ObstacleSBPtr ? HudsonStrategies_Title(report->ObstacleSBPtr) : std::string("the level")) + facing;
	}

	LogString(line);
}

// ---- Each frame

// True when the ribbon is shown (hudson_play.h).
bool HudsonPlay_RibbonIsOn()
{
	return HudsonRunIsOn && ribbonIsOn;
}

// Makes the corners of the ribbon's shapes for this frame: the route, the trail and the blocks for steps and cheats (hudson_play.h).
void HudsonPlay_RibbonCorners(std::vector<HudsonPlayRibbonCorner> &corners)
{
	if (!HudsonRunIsOn)
	{
		corners.clear();
		return;
	}

	corners.clear();

	// The route goes in first, because that's what's being watched. It starts from the point he last passed.
	HudsonPlayRibbon_AddBand(way, wayAt > 0 ? wayAt - 1 : 0, kRouteOffTheFloor, kRouteColour, corners);

	for (size_t i = 0; i < steps.size(); i++)
	{
		HudsonPlayRibbon_AddBlock(steps[i].x, steps[i].y, steps[i].z, kStepBlockHalfWidth, kStepBlockHeight, i < stepAt ? kStepDoneColour : kStepToDoColour, corners);
	}

	for (HudsonGridPoint const &place : cheatPlaces)
	{
		HudsonPlayRibbon_AddBlock(place.x, place.y, place.z, kCheatPostHalfWidth, kCheatPostHeight, kCheatColour, corners);
	}

	HudsonPlayRibbon_AddBand(trail, 0, kTrailOffTheFloor, kTrailColour, corners);
}

// Reads the level's list of steps from HudsonChains. False if it isn't there or was refused, and the log says why.
static bool ReadTheList(const char *levelName, std::vector<HudsonPlayStep> *into)
{
	std::string const path = std::string("HudsonChains\\") + levelName + ".play";
	FILE *const file = avp_fopen(path.c_str(), "rb");

	if (!file)
	{
		LogString("play: there's no list of steps for this level: " + path);
		return false;
	}

	// One byte more than the limit, so a file that's too big is seen to be, and refused for it
	std::string text(kHudsonPlayMostBytes + 1, '\0');

	text.resize(fread(&text[0], 1, text.size(), file));
	fclose(file);

	std::string whyNot;

	if (!HudsonPlay_ReadSteps(text, into, &whyNot))
	{
		LogString("play: the list of steps was refused: " + whyNot);
		return false;
	}

	return true;
}

// Reads the level's list of steps. False means it is not there or was refused, and the log says why (hudson_play.h).
bool HudsonPlay_Start(const char *levelName)
{
	if (!ReadTheList(levelName, &steps))
	{
		return false;
	}

	LogString("play: this level has " + std::to_string((int)steps.size()) + " steps");
	watchedSteps = steps;

	stepAt = 0;
	stepsThatWorked = 0;
	cheatsUsed = 0;
	ribbonIsOn = !ribbonOff;
	phase = kWaitingForTheGrid;
	HudsonNav_TheGridToSearch().SetCrouchAnywhere(crouchingAnywhere);
	HudsonNav_StartTheGrid();

	return true;
}

// For the second of two Hudsons: he has no steps to do. He follows the first, and fights what he sees. The level's list is read only so that his machine can say what becomes of each step (hudson_play.h).
void HudsonPlay_StartFollowing(const char *levelName)
{
	LogString("play: this is the second Hudson, so he follows the first and fights what he sees");

	// He doesn't do the steps, but this machine says what becomes of each one's switch, so that the two logs can be compared. Without the list, there's only the lifts.
	if (!ReadTheList(levelName, &watchedSteps))
	{
		watchedSteps.clear();
	}

	following = true;
	ribbonIsOn = true;
	cheatsUsed = 0;
	phase = kWaitingForTheGrid;
	HudsonNav_StartTheGrid();
}

// FLARES (flares=yes; added 2026-11-20). An alien he can see
// within kHudsonPlayFlareWithin, and no flare for a while (HudsonPlay_FlareIsDue): he turns his view to it, his feet still on his way (forward and sidestep go wherever
// he faces), and once he faces it (HudsonPlay_FacesItToThrow) he throws one with the player's own flare action, pmove.cpp's ThrowAFlare, which the key calls. The game
// keeps 4 flares in the world at most, so a throw may make none: it's counted only when one went. Hudson's code only: nothing of the game or of an alien changes.
static void FlareAtAnAlien(PLAYER_STATUS *status, DWORD now)
{
	static DWORD lastFlareAt = 0;
	static bool thrownBefore = false;

	if (!throwingFlares || AvP.PlayerType != I_Marine || !Player || !Player->ObStrategyBlock || !Player->ObStrategyBlock->DynPtr)
	{
		return;
	}

	DYNAMICSBLOCK const *const dyn = Player->ObStrategyBlock->DynPtr;
	VECTORCH const here = dyn->Position;
	STRATEGYBLOCK *nearest = 0;
	int nearestDistance = kHudsonPlayFlareWithin;

	for (int i = 0; i < NumActiveStBlocks; i++)
	{
		STRATEGYBLOCK *const block = ActiveStBlockList[i];

		if (!block || block->I_SBtype != I_BehaviourAlien || !block->SBdptr || !block->DynPtr || IsAsleepOrDead(block))
		{
			continue;
		}

		int const distance = DistanceTo(here, block->DynPtr->Position);

		if (distance >= nearestDistance)
		{
			continue;
		}

		// seen from its chest, as a fight sees it
		VECTORCH chest;

		GetTargetingPointOfObject_Far(block, &chest);

		if (IsThisObjectVisibleFromThisPosition_WithIgnore(Player, block->SBdptr, &chest, kHudsonPlayFlareWithin))
		{
			nearest = block;
			nearestDistance = distance;
		}
	}

	if (!nearest || !HudsonPlay_FlareIsDue(nearestDistance, true, now - lastFlareAt, thrownBefore))
	{
		return;
	}

	int const toX = nearest->DynPtr->Position.vx - here.vx, toZ = nearest->DynPtr->Position.vz - here.vz;
	int const angle = HudsonPlay_AngleToTurn(dyn->OrientMat.mat31, dyn->OrientMat.mat33, toX, toZ);

	// his view to it, and nothing else of this frame's turning
	status->Mvt_InputRequests.Flags.Rqst_TurnLeft = 0;
	status->Mvt_InputRequests.Flags.Rqst_TurnRight = 0;
	TurnTowards(status, dyn, toX, toZ);

	if (!HudsonPlay_FacesItToThrow(angle))
	{
		return;
	}

	extern int NumberOfFlaresActive;
	int const before = NumberOfFlaresActive;

	ThrowAFlare();
	lastFlareAt = now;
	thrownBefore = true;

	bool const went = NumberOfFlaresActive > before;

	flaresAtAliens += went ? 1 : 0;
	LogString(std::string("play: flare ") + (went ? std::to_string(flaresAtAliens) + " thrown" : "not thrown (the game's 4 are out)") + " at " + HudsonStrategies_Title(nearest) + ", " +
		std::to_string(nearestDistance) + " mm from him, t=" + std::to_string((unsigned long)Platform_Milliseconds()) + ", " + RoomOf(Player->ObStrategyBlock));
}

// AIM AT THE NEAREST (aimnearest=yes; hudson_play_steps.h says which; added 2026-11-20, so that he runs backwards pointing at the nearest alien without firing): his view, and so his gun, on the nearest alien each frame, his feet still on his way (forward and sidestep go wherever he faces,
// so he backpedals or strafes as it needs). It turns him and tilts his view a share of the way each frame, as his view goes after his way, so a recording isn't jittery.
// AimAtTheNearest never fires: his fire stays held (lanes=watch) and nothing here asks for it. Hudson's code only: nothing of the game or of an alien changes.
// rearguard=: the distance of each alien near him half a second ago and now, for HudsonPlay_IsChasing
struct HudsonChaseSample
{
	int older;       // the distance at the reading before: half a second to a second ago (0: none yet)
	int newer;       // the distance at the last reading
	DWORD newerAt;   // when that was
};

// For each alien near him, two readings of how far it was (HudsonChaseSample), so that it can be told whether the alien is chasing him.
static std::map<STRATEGYBLOCK const *, HudsonChaseSample> chaseSamples;

// Is this alien chasing him: after him (Approach, Hunt or Attack with him its target), or closing in over the last half second?
static bool IsChasingHim(STRATEGYBLOCK const *block, int distance)
{
	DWORD const now = HisClock();
	HudsonChaseSample &sample = chaseSamples[block];

	// new, or not near him for a while (or a dead one's block used again): no reading from before
	if (sample.newerAt == 0 || now - sample.newerAt > 2000)
	{
		sample.older = 0;
		sample.newer = distance;
		sample.newerAt = now;
	}
	else if (now - sample.newerAt >= 500)
	{
		sample.older = sample.newer;
		sample.newer = distance;
		sample.newerAt = now;
	}

	ALIEN_STATUS_BLOCK const *const alien = (ALIEN_STATUS_BLOCK const *)block->SBdataptr;
	bool const afterHim = alien && alien->Target == Player->ObStrategyBlock &&
		(alien->BehaviourState == ABS_Approach || alien->BehaviourState == ABS_Hunt || alien->BehaviourState == ABS_Attack);

	return HudsonPlay_IsChasing(afterHim, distance, sample.older);
}

// Turns his view and gun on the nearest alien within reach, with his feet still on his way (aimnearest=).
static void AimAtTheNearest(PLAYER_STATUS *status)
{
	static float tilt = 0.0f;   // his view's tilt, eased toward the alien's chest, in the game's 4096ths of a turn

	if ((!aimingAtTheNearest && rearGuardWithin <= 0) || !Player || !Player->ObStrategyBlock || !Player->ObStrategyBlock->DynPtr)
	{
		return;
	}

	DYNAMICSBLOCK const *const dyn = Player->ObStrategyBlock->DynPtr;
	int const within = rearGuardWithin > 0 ? rearGuardWithin : kHudsonPlayAimWithin;
	std::vector<HudsonPlayRearCandidate> rear;   // rearguard=: the same aliens, by surface
	std::vector<HudsonPlayAimCandidate> candidates;
	std::vector<STRATEGYBLOCK *> blocks;
	int current = -1;

	for (int i = 0; i < NumActiveStBlocks; i++)
	{
		STRATEGYBLOCK *const block = ActiveStBlockList[i];

		// a facehugger within 10 m comes first, before any alien 
		bool const hugger = block && block->SBdptr && block->DynPtr && HuggerHeCanShoot(block);

		if (!block || (block->I_SBtype != I_BehaviourAlien && !hugger) || !block->SBdptr || !block->DynPtr || IsAsleepOrDead(block))
		{
			continue;
		}

		int const distance = DistanceTo(dyn->Position, block->DynPtr->Position);

		if (distance >= (hugger ? kHudsonPlayHuggerWithin : within))
		{
			continue;
		}

		// rearguard=: only an alien that's chasing him is faced; with none, he faces along his way and sprints
		if (rearGuardWithin > 0 && !hugger && !IsChasingHim(block, distance))
		{
			continue;
		}

		// seen from its chest, as a fight sees it
		VECTORCH chest;

		GetTargetingPointOfObject_Far(block, &chest);

		HudsonPlayAimCandidate const candidate = { (int)blocks.size(), distance, IsThisObjectVisibleFromThisPosition_WithIgnore(Player, block->SBdptr, &chest, kHudsonPlayAimWithin) != 0 };

		// a hugger beyond 3 m only if he can see it: one behind a wall would hold his aim from the aliens after him
		if (hugger && distance > kHudsonPlayHuggerSeenWithin && !candidate.seen)
		{
			continue;
		}

		current = block == aimedAt ? candidate.id : current;
		candidates.push_back(candidate);
		rear.push_back(HudsonPlayRearCandidate{ candidate.id, distance, hugger ? kHudsonPlayHuggerRank : HudsonPlay_SurfaceRank(block->DynPtr->GravityDirection.vy) });
		blocks.push_back(block);
	}

	// rearguard=: the nearest on a ceiling first, then a wall, then the floor; else the aim's own pick
	int const pick = rearGuardWithin > 0 ? HudsonPlay_PickTheRearTarget(rear) : HudsonPlay_PickTheNearest(candidates, current);

	if (pick < 0)
	{
		if (aimedAt)
		{
			LogString("play: aims at nothing now: no alien " + std::string(rearGuardWithin > 0 ? "chasing him " : "") + "within " + std::to_string(within / 1000) + " m, so he faces along his way");
		}

		aimedAt = 0;
		tilt = 0.0f;
		return;
	}

	STRATEGYBLOCK *const it = blocks[pick];

	if (it != aimedAt)
	{
		LogString("play: aims at " + HudsonStrategies_Title(it) + ", " + std::to_string(candidates[pick].distance) + " mm from him" + (candidates[pick].seen ? "" : ", out of his sight") +
			(rearGuardWithin > 0 ? std::string(", ") + (rear[(size_t)pick].rank == kHudsonPlayHuggerRank ? "a facehugger" : rear[(size_t)pick].rank == 0 ? "on the ceiling" :
				rear[(size_t)pick].rank == 1 ? "on a wall" : "on the floor") : std::string()) +
			", " + RoomOf(Player->ObStrategyBlock));
	}

	aimedAt = it;
	aimedAtDistance = candidates[pick].distance;
	aimedAtSeen = candidates[pick].seen;

	// his turn to it, a share each frame, and nothing else of this frame's turning
	int const toX = it->DynPtr->Position.vx - dyn->Position.vx, toZ = it->DynPtr->Position.vz - dyn->Position.vz;
	int const angle = HudsonPlay_AngleToTurn(dyn->OrientMat.mat31, dyn->OrientMat.mat33, toX, toZ);
	int const control = HudsonPlay_AimTurnControl(angle, rearGuardWithin > 0, kTurnsAtFull, NormalFrameTime);

	status->Mvt_InputRequests.Flags.Rqst_TurnLeft = control < 0 ? 1 : 0;
	status->Mvt_InputRequests.Flags.Rqst_TurnRight = control > 0 ? 1 : 0;
	status->Mvt_TurnIncrement = control;

	// his view's tilt to its chest, eased the same way (a ceiling alien is above him)
	VECTORCH chest;

	GetTargetingPointOfObject_Far(it, &chest);

	VECTORCH const eyes = Global_VDB_Ptr->VDB_World;
	float const acrossX = (float)(chest.vx - eyes.vx), acrossZ = (float)(chest.vz - eyes.vz);
	float const wanted = atan2f((float)(chest.vy - eyes.vy), sqrtf(acrossX * acrossX + acrossZ * acrossZ)) * (float)kHudsonPlayWholeTurn / 6.2831853f;

	tilt += (wanted - tilt) * (rearGuardWithin > 0 ? 3.0f : 1.0f) / (float)kHudsonPlayAimTurnsOneIn;
	status->ViewPanX = ((int)tilt) & (kHudsonPlayWholeTurn - 1);
}

// Is this block still one of the game's? A killed alien's block can go, so a burst's alien is looked for before it's read
static bool StillThere(STRATEGYBLOCK const *block)
{
	for (int i = 0; i < NumActiveStBlocks; i++)
	{
		if (ActiveStBlockList[i] == block)
		{
			return true;
		}
	}

	return false;
}

// Ends a burst of fire: reads the thing's health after it, says whether it died, and says so in the log, ready for the lane probe's SHOT line.
static void EndTheBurst()
{
	bool const there = StillThere(burstAt);

	burstHealthAfter = there ? burstAt->SBDamageBlock.Health : burstHealthAfter;
	burstDied = !there || burstHealthAfter <= 0 || IsAsleepOrDead(burstAt);
	bursting = false;
	burstWaiting = true;
	LogString("play: a burst at " + burstTitle + " from " + std::to_string(burstDistance) + " mm: its health " +
		std::to_string(burstHealthBefore >> ONE_FIXED_SHIFT) + " -> " + std::to_string(burstHealthAfter >> ONE_FIXED_SHIFT) + (burstDied ? ", and it died" : ""));
}

// SHOOTING (shootwithin=, shootdelay=; hudson_play_steps.h says when; added 2026-11-20): the nearest alien nearer than
// shootwithin that is attacking him. He turns his crosshair to it, and once it has been on it for more than shootdelay he fires (the fight's own FireAt). He holds
// his fire otherwise, as lanes=watch has him, and keeps moving and observing. Hudson's code only.
// rearguard=: a frame he isn't aimed, with a chaser near (an alien chasing him within the rear guard, or a facehugger within 10 m), once a second, with why
static void SayIfUnaimedWithAChaser(DWORD now, std::string const &why)
{
	static DWORD saidAt = 0;

	if (rearGuardWithin <= 0 || now - saidAt < 1000 || !Player || !Player->ObStrategyBlock || !Player->ObStrategyBlock->DynPtr)
	{
		return;
	}

	VECTORCH const here = Player->ObStrategyBlock->DynPtr->Position;
	STRATEGYBLOCK const *nearest = 0;
	int nearestDistance = 0;

	for (int i = 0; i < NumActiveStBlocks; i++)
	{
		STRATEGYBLOCK const *const block = ActiveStBlockList[i];

		if (!block || !block->SBdptr || !block->DynPtr || IsAsleepOrDead(block))
		{
			continue;
		}

		int const distance = DistanceTo(here, block->DynPtr->Position);
		bool const chaser = (block->I_SBtype == I_BehaviourAlien && distance < rearGuardWithin && IsChasingHim(block, distance)) ||
			(HuggerHeCanShoot(block) && distance < kHudsonPlayHuggerWithin);

		if (chaser && (!nearest || distance < nearestDistance))
		{
			nearest = block;
			nearestDistance = distance;
		}
	}

	if (nearest)
	{
		saidAt = now;
		LogString("play: unaimed, with a chaser " + HudsonStrategies_Title(nearest) + " " + std::to_string(nearestDistance) + " mm from him: " + why);
	}
}

// The shot's crosshair, for the lane probe's AIM line: how far off the alien's chest, in tenths of a degree (-1 with none in
// shooting range), and how long it's been on it (HudsonPlay_AimedWell), in ms
static int crosshairOffBy = -1;
// How long, in milliseconds, the shot's crosshair has been on the thing it is aimed at, for the lane probe's SHOT line.
static int crosshairOnFor = 0;

// For the lane probe's SHOT line: how far off the shot's crosshair is in tenths of a degree (-1 for none in range), for how many milliseconds it has been on it, and the delay (hudson_play.h).
void HudsonPlay_CrosshairFacts(int *offBy, int *onFor, int *delay)
{
	*offBy = shootingWithin > 0 ? crosshairOffBy : -1;
	*onFor = crosshairOnFor;
	*delay = (int)shootingDelay;
}

// Half a target's width, from its display block's extents (the probe's ext=), for HudsonPlay_OnTarget; 200 mm with none
static int HalfWidthOf(STRATEGYBLOCK const *block)
{
	if (!block || !block->SBdptr)
	{
		return 200;
	}

	int const acrossX = block->SBdptr->ObMaxX - block->SBdptr->ObMinX, acrossZ = block->SBdptr->ObMaxZ - block->SBdptr->ObMinZ;
	int const half = (acrossX < acrossZ ? acrossX : acrossZ) / 2;

	return half < 100 ? 100 : half > 600 ? 600 : half;
}

// Fires at the nearest alien once one has been nearer than shootwithin= for shootdelay= milliseconds, and holds his fire otherwise.
static void ShootTheCloseOne(PLAYER_STATUS *status, DWORD now)
{
	static DWORD crosshairOnSince = 0;
	static STRATEGYBLOCK const *crosshairOn = 0;

	if (shootingWithin <= 0 || !Player || !Player->ObStrategyBlock || !Player->ObStrategyBlock->DynPtr)
	{
		return;
	}

	DYNAMICSBLOCK const *const dyn = Player->ObStrategyBlock->DynPtr;
	STRATEGYBLOCK *nearest = 0;
	int nearestDistance = -1;

	// rearguard=: the one his view is on, attacking him or not 
	if (rearGuardWithin > 0 && aimedAt && StillThere(aimedAt) && !IsAsleepOrDead(aimedAt) && aimedAt->DynPtr)
	{
		int const distance = DistanceTo(dyn->Position, aimedAt->DynPtr->Position);

		// a facehugger from 10 m
		if (distance < HudsonPlay_ShootsFrom(aimedAt->I_SBtype == I_BehaviourFaceHugger, shootingWithin))
		{
			nearest = (STRATEGYBLOCK *)aimedAt;
			nearestDistance = distance;
		}
	}

	for (int i = 0; i < NumActiveStBlocks && rearGuardWithin <= 0; i++)
	{
		STRATEGYBLOCK *const block = ActiveStBlockList[i];

		if (!block || block->I_SBtype != I_BehaviourAlien || !block->SBdptr || !block->DynPtr || IsAsleepOrDead(block) || !AttackingHim(block))
		{
			continue;
		}

		int const distance = DistanceTo(dyn->Position, block->DynPtr->Position);

		if (distance < shootingWithin && (nearestDistance < 0 || distance < nearestDistance))
		{
			nearest = block;
			nearestDistance = distance;
		}
	}

	if (!nearest)
	{
		crosshairOn = 0;
		crosshairOnSince = 0;
		crosshairOffBy = -1;
		crosshairOnFor = 0;

		if (bursting)
		{
			EndTheBurst();
		}

		return;
	}

	// his crosshair to it, and how long it has been on it
	VECTORCH chest;

	GetTargetingPointOfObject_Far(nearest, &chest);

	int const toX = chest.vx - dyn->Position.vx, toZ = chest.vz - dyn->Position.vz;
	int const angleToIt = HudsonPlay_AngleToTurn(dyn->OrientMat.mat31, dyn->OrientMat.mat33, toX, toZ);
	bool const onIt = HudsonPlay_OnTarget(angleToIt, nearestDistance, HalfWidthOf(nearest));   // its width at its distance (235943)

	crosshairOnSince = onIt && crosshairOn == nearest ? (crosshairOnSince ? crosshairOnSince : now) : 0;
	crosshairOn = nearest;
	crosshairOffBy = (angleToIt < 0 ? -angleToIt : angleToIt) * 3600 / kHudsonPlayWholeTurn;
	crosshairOnFor = crosshairOnSince ? (int)(now - crosshairOnSince) : 0;

	// rearguard=: AimAtTheNearest has turned him already, three times as fast; the plain turn here put him back to 1x within shooting range, just where it mattered
	bool const turnsHere = rearGuardWithin <= 0;

	if (turnsHere)
	{
		status->Mvt_InputRequests.Flags.Rqst_TurnLeft = 0;
		status->Mvt_InputRequests.Flags.Rqst_TurnRight = 0;
		TurnTowards(status, dyn, toX, toZ);
	}

	LookUpOrDownAt(status, chest);

	// a burst that has begun holds while he's within 3 times the window (HudsonPlay_KeepsFiring; 235943: facer01's lasted one frame)
	if (!HudsonPlay_ShootNow(nearestDistance, true, crosshairOnSince ? now - crosshairOnSince : 0, shootingWithin, shootingDelay) &&
		!HudsonPlay_KeepsFiring(bursting && nearest == burstAt, angleToIt))
	{
		if (bursting)
		{
			EndTheBurst();
		}

		return;
	}

	if (bursting && nearest != burstAt)
	{
		EndTheBurst();
	}

	if (!bursting)
	{
		bursting = true;
		burstAt = nearest;
		memcpy(burstName, nearest->SBname, SB_NAME_LENGTH);
		burstTitle = HudsonStrategies_Title(nearest);
		burstAtAHugger = nearest->I_SBtype == I_BehaviourFaceHugger;
		burstDistance = nearestDistance;
		burstHealthBefore = nearest->SBDamageBlock.Health;
	}

	burstHealthAfter = nearest->SBDamageBlock.Health;
	FireAt(status, chest);
}

// shootwithin= and shootdelay=: he fires at the nearest alien once one has been nearer than within for delay milliseconds. 0 means never (hudson_play.h).
void HudsonPlay_ShootWithin(int within, int delay)
{
	shootingWithin = within;
	shootingDelay = delay > 0 ? (unsigned long)delay : 0;
}

// True when the burst that HudsonPlay_TakeTheBurst gives was at a facehugger.
bool HudsonPlay_LastBurstWasAtAHugger()
{
	return burstAtAHugger;
}

// For the lane probe's SHOT line: true once for each burst that has ended, with its alien's name, how far it was when the burst began, its health then and at the burst's last frame, and whether it died.
bool HudsonPlay_TakeTheBurst(char const **name, int *distance, int *healthBefore, int *healthAfter, bool *died)
{
	if (!burstWaiting)
	{
		return false;
	}

	burstWaiting = false;
	*name = burstName;
	*distance = burstDistance;
	*healthBefore = burstHealthBefore;
	*healthAfter = burstHealthAfter;
	*died = burstDied;
	return true;
}

// DOORS AS WALLS (doorwalls=yes; added 2026-11-20, the full Genshd1 run: his way to the levers ran through shdr01 and his way to opslev01
// through shftdr02, doors that only those switches open). Twice a second: every lift or switch door that isn't open, and every locked proximity door (an unlocked
// one opens as he comes), is a shut box on his grid, its module's extents and 300 mm round. When the list changes, his grid is told and his way looked for again.
static bool InTheBox(HudsonGridBox const &box, VECTORCH const &place)
{
	return place.vx >= box.minX && place.vx <= box.maxX && place.vy >= box.minY && place.vy <= box.maxY && place.vz >= box.minZ && place.vz <= box.maxZ;
}

// doorwalls=yes: twice a second, gives his grid the doors that are shut as walls, leaving out one that holds the step's own place, and looks for his way again when one changes.
static void LookAtTheDoors(DWORD now)
{
	static DWORD lookedAt = 0;

	if (!doorWalls || !HudsonNav_TheGrid().Ready() || now - lookedAt < 500)
	{
		return;
	}

	lookedAt = now;

	std::vector<HudsonGridBox> boxes;
	std::string said;
	// a door whose box holds the step's own place isn't shut for that step: he has to get to it (try 5: RAMP-01AB's switch is beside MNDR01)
	bool const stepHere = !following && stepAt < steps.size();
	VECTORCH const stepPlace = stepHere ? StepPlace() : VECTORCH{ 0, 0, 0 };

	for (int i = 0; i < NumActiveStBlocks; i++)
	{
		STRATEGYBLOCK const *const block = ActiveStBlockList[i];

		if (!block || !block->SBdataptr || !block->SBmoptr)
		{
			continue;
		}

		bool shut = false;

		if (block->I_SBtype == I_BehaviourLiftDoor)
		{
			shut = ((LIFT_DOOR_BEHAV_BLOCK const *)block->SBdataptr)->door_state != I_door_open;
		}
		else if (block->I_SBtype == I_BehaviourSwitchDoor)
		{
			shut = ((SWITCH_DOOR_BEHAV_BLOCK const *)block->SBdataptr)->doorState != I_door_open;
		}
		else if (block->I_SBtype == I_BehaviourProximityDoor)
		{
			PROXDOOR_BEHAV_BLOCK const *const door = (PROXDOOR_BEHAV_BLOCK const *)block->SBdataptr;

			shut = door->door_locked && door->door_state != I_door_open;
		}

		if (!shut)
		{
			continue;
		}

		MODULE const *const module = block->SBmoptr;
		HudsonGridBox const box = { module->m_world.vx + module->m_minx - 300, module->m_world.vy + module->m_miny - 300, module->m_world.vz + module->m_minz - 300,
			module->m_world.vx + module->m_maxx + 300, module->m_world.vy + module->m_maxy + 300, module->m_world.vz + module->m_maxz + 300 };

		if (stepHere && InTheBox(box, stepPlace))
		{
			continue;
		}

		boxes.push_back(box);
		said += (said.empty() ? "" : ", ") + HudsonStrategies_Title(block);
	}

	// and the steps he couldn't get onto (LearnAShutStep)
	boxes.insert(boxes.end(), learnedShut.begin(), learnedShut.end());
	said += learnedShutSaid;

	if (said == shutDoorsSaid)
	{
		return;
	}

	DWORD const startedAt = Platform_TickCount();

	shutDoorsSaid = said;
	HudsonNav_TheGridToSearch().SetShut(boxes);
	reachedFromALanding.clear();   // the doors changed: what each lift landing reaches is worked out again (the 22:20 run stopped at step 15 on old marks)
	noLiftHelps = false;           // and a lift may help now where it didn't
	LogString("play: doors: " + std::to_string((int)boxes.size()) + " shut (" + (said.empty() ? std::string("none") : said) + "), " +
		std::to_string((int)HudsonNav_TheGrid().ShutPlaces()) + " places of his grid left out, in " + std::to_string((unsigned long)(Platform_TickCount() - startedAt)) + " ms");

	if (phase == kWalking && !following)
	{
		StartFindingTheWay(Player->ObStrategyBlock->DynPtr->Position);
	}
}

// doorwalls=yes: a shut door is a wall on his grid until it opens (hudson_play.h).
void HudsonPlay_DoorWalls(bool walls)
{
	doorWalls = walls;
}

// ribbon=off: his route is not drawn on the floor (hudson_play.h).
void HudsonPlay_RibbonOff(bool off)
{
	ribbonOff = off;
}

// rearguard=: he sprints his way and turns fast to any alien within the given distance (hudson_play.h). 0 is off.
void HudsonPlay_RearGuard(int within)
{
	rearGuardWithin = within > 0 ? within : 0;
	chaseSamples.clear();

	if (rearGuardWithin > 0)
	{
		double const fullDegrees = (double)kTurnsAtFull * 360.0 / (double)kHudsonPlayWholeTurn;

		LogString("play: rear guard within " + std::to_string(rearGuardWithin) + " mm: his aim turned a quarter of the angle a frame, at most " +
			std::to_string((int)fullDegrees) + " deg/s (the game's full key turn); now three times that, at most " + std::to_string((int)(3.0 * fullDegrees)) +
			" deg/s. He sprints (no slowing for bends) and runs his way backwards as fast as forwards: a marine's backward run isn't halved (pmove.cpp halves only a" +
			" Predator's), the same " + std::to_string(15000) + " mm/s (MARINE_MOVESCALE). He faces only an alien chasing him (after him in Approach, Hunt or Attack," +
			" or nearer by " + std::to_string(kHudsonPlayClosingBy) + " mm in half a second): on the ceiling first, then a wall, then the floor; with none, he faces his way");
	}
}

// status=on: one line is drawn on the screen saying what he is doing (hudson_play.h).
void HudsonPlay_ShowStatus(bool show)
{
	showingStatus = show;
}

// The game's drawing asks for this every frame (d3d_render.cpp DrawTheStatusLineOfHudsonsPlay), so it starts asleep like every way into Hudson the game
// names (tools/check-hudson-asleep.ps1, rule 4): with no run it gives "" before it reads anything of Hudson's. (Modified 2026-11-21:
// it read showingStatus first, which only a run can set, but the check rightly refused a way in that doesn't say so itself.)
char const *HudsonPlay_StatusLine()
{
	if (!HudsonRunIsOn || !showingStatus || (steps.empty() && !following))
	{
		return "";
	}

	return statusLine;
}

// THE STATUS LINE (status=on): his step of the list, its kind and target, and what he's
// doing now, with the time left before the step limit moves him
static void SayTheStatus(DWORD now)
{
	if (!showingStatus)
	{
		return;
	}

	std::string doing;

	if (phase == kFinishedTheList)
	{
		doing = "done: he has been down his whole list";
	}
	else if (phase == kWaitingForTheGrid)
	{
		doing = HudsonNav_NewGridIsBuilding() ? "a new grid is being made (a prop broke)" : "his grid is being made";
	}
	else if (rideStage != kNotRiding && rideLift >= 0 && rideLift < (int)lifts.size())
	{
		std::string const lift = HudsonStrategies_Title(lifts[(size_t)rideLift].car);

		doing = rideStage == kWalkingToTheLift ? "walking to " + lift : rideStage == kWaitingForTheCar ? "waiting for " + lift + "'s car" :
			rideStage == kGettingOn ? "getting on " + lift : rideStage == kRiding ? "riding " + lift : "getting off " + lift;
	}
	else if (now - waitingForAWayAt < 500)
	{
		doing = "no way on my grid - waiting";
	}
	else if (bursting)
	{
		doing = "shooting " + burstTitle;
	}
	else if (std::string(holdWord) != "-")
	{
		doing = std::string(holdWord) == "back" ? "backing off an alien" : "holding his ground";
	}
	else
	{
		doing = phase == kFindingTheWay ? "looking for a way" : phase == kDoingTheStep ? "doing it" : "walking";
	}

	std::string said = following ? std::string("following: ") + doing : std::to_string((int)(stepAt + 1)) + "/" + std::to_string((int)steps.size()) + " " + StepTitle() + ": " + doing;

	if (!following && stepAt < steps.size() && phase != kFinishedTheList && !movedToThisStep && now - stepStartedAt < aStepHasTakenTooLong)
	{
		said += ", step limit in " + std::to_string((int)((aStepHasTakenTooLong - (now - stepStartedAt)) / 1000)) + " s";
	}

	_snprintf(statusLine, sizeof(statusLine) - 1, "%s", said.c_str());
	statusLine[sizeof(statusLine) - 1] = 0;
}

// aimnearest=yes: his view and gun go to the nearest alien within 20 m while his feet follow his way (hudson_play.h).
void HudsonPlay_AimAtTheNearest(bool aim)
{
	aimingAtTheNearest = aim;
}

// holdground=yes: with an alien close ahead on his way he stands, or backs off, and does not walk through it (hudson_play.h).
void HudsonPlay_HoldHisGround(bool hold)
{
	holdingHisGround = hold;
}

// crouchanywhere=yes: his grid has a place wherever a crouched marine fits, and he crouches there (hudson_play.h).
void HudsonPlay_CrouchAnywhere(bool crouch)
{
	crouchingAnywhere = crouch;
}

// True when aiming at the nearest, or holding his ground, is on (hudson_play.h).
bool HudsonPlay_AimsOrHolds()
{
	return aimingAtTheNearest || holdingHisGround;
}

// For the lane probe's AIM line: the alien his view is on (0 for none), how far it is, whether he sees it, and his hold, "-", "stand" or "back" (hudson_play.h).
void const *HudsonPlay_AimedAt(int *distance, bool *seen, char const **hold)
{
	*distance = aimedAt ? aimedAtDistance : 0;
	*seen = aimedAt ? aimedAtSeen : false;
	*hold = holdWord;
	return aimedAt;
}

// Once a frame, straight after the game has read the keyboard: decides what he does this frame (hudson_play.h). theOtherPlayer is the other Hudson's body, or null.
void HudsonPlay_Input(void *playerStatus, const void *theOtherPlayer)
{
	PLAYER_STATUS *const status = (PLAYER_STATUS *)playerStatus;
	DWORD const now = HisClock();

	otherPlayer = (const STRATEGYBLOCK *)theOtherPlayer;

	if ((steps.empty() && !following) || phase == kStopped || !status->IsAlive)
	{
		return;
	}

	KeepHimAlive(status, now);
	SayTheStatus(now);
	AddToTheTrail();
	SayThisSecond(status, now);
	SeeToHisGun(status);
	WatchWhereTheFirstIs(now);
	MeasureHowWellHesFollowing(now);
	walkedLastFrame = false;

	if (now - saidWhereAt >= kSayWhereHeIsEvery && phase != kWaitingForTheGrid && (following || stepAt < steps.size()))
	{
		saidWhereAt = now;
		SayAboutTheStep(std::string("he's on his way to ") + StepTitle() + ", with health " + std::to_string(Player->ObStrategyBlock->SBDamageBlock.Health >> ONE_FIXED_SHIFT));
	}

	// This comes before anything else, so he isn't left standing there while the grid's being built or the level's ending
	bool const fighting = Fighting(status, now);

	if (phase == kWaitingForTheGrid)
	{
		if (HudsonNav_TheGridIsStillBuilding())
		{
			return;
		}

		// doorwalls=yes: a new grid after a prop broke, swapped in once it's built; the lifts' reach and the shut doors are worked out again for its places
		if (HudsonNav_NewGridIsBuilding())
		{
			unsigned long took = 0;

			if (!HudsonNav_TookTheNewGrid(&took))
			{
				return;
			}

			LogString("play: the new grid is in, after " + std::to_string(took) + " ms");
			liftsAreKnown = false;
			rideStage = kNotRiding;
			shutDoorsSaid.clear();
			reachedFromALanding.clear();   // a new grid: its places are new, so the landings' reach is worked out again
		}

		if (!HudsonNav_TheGrid().Ready())
		{
			LogString("play: there's no grid, so he can't find his way");
			Stop(kHudsonExitPlayStuck, "there was no grid to find his way on");
			return;
		}

		phase = following ? kWalking : kStartingAStep;
		farBehindSince = 0;
	}

	if (phase == kFinishedTheList)
	{
		StepOffALift(status);

		// Nothing's left to do, and the game hasn't ended the level, so it either takes a while or it won't
		if (now - phaseStartedAt >= kWaitForTheLevelToEnd)
		{
			LogString("play: he's been down the whole list, " + std::to_string(stepsThatWorked) + " of " + std::to_string((int)steps.size()) + " steps worked, with " + std::to_string(cheatsUsed) + " cheats, and the level didn't end");
			Stop(kHudsonExitLevelDidntEnd, "he's been down the whole list, and the level didn't end");
		}

		return;
	}

	if (fighting)
	{
		return;
	}

	VECTORCH const here = Player->ObStrategyBlock->DynPtr->Position;

	// doorwalls=yes: shut doors are walls on his grid, and his way is looked for again when one changes
	LookAtTheDoors(now);

	switch (phase)
	{
		case kStartingAStep:
		{
			HudsonPlayStep const &step = steps[stepAt];
			STRATEGYBLOCK const *const target = HudsonStrategies_Find(step.name.c_str());

			phaseStartedAt = now;
			shootingStartedAt = 0;
			placeLastSeenAt = here;
			placeLastChangedAt = now;
			timesStuckHere = 0;
			rescueUntil = 0;
			stepStartedAt = now;
			movedToThisStep = false;
			legWaitIsDue = true;
			switchWaitIsDue = true;
			noLiftHelps = false;
			ridesThisStep = 0;
			SayAboutTheStep(StepTitle());

			// TELEPORT (the full Genshd1 run): he's put on the floor
			// nearest the place, a logged cheat, and goes on; its name says why (liftcar01's car has no landing at its foot, so he can't board it)
			if (step.kind == kHudsonPlayMoveTo)
			{
				HudsonGridPoint floor;
				VECTORCH const place = StepPlace();
				HudsonGridPoint const asGiven = { place.vx, place.vy, place.vz };

				MoveHimToTheFloorAt(FindTheFloorNear(place, &floor) ? floor : asGiven, "the list says so: " + step.name, now);
				NextStep(true);
				break;
			}

			// DROP (the full run: the drop through Genshd1's glass, which his grid didn't join even after its new grid): straight at the place, no
			// grid, till he has fallen 2 m or is there (DoTheDrop)
			if (step.kind == kHudsonPlayDrop)
			{
				dropStartedAt = now;
				dropStartY = here.vy;
				GetToDoingTheStep(now, "he walks straight off the edge, for ");
				break;
			}

			// JUMP (the bypass dais): straight at the place, no grid, jumping up onto it (DoTheJump)
			if (step.kind == kHudsonPlayJumpUp)
			{
				jumpStartedAt = now;
				jumpedAt = 0;
				GetToDoingTheStep(now, "he goes straight at it to jump up, for ");
				break;
			}

			// a goto is a place and nothing else: no object of its name is looked for (the lane probe v3)
			if (!target && step.kind != kHudsonPlayGoTo)
			{
				SayAboutTheStep("there's nothing called " + step.name + " here, so he goes on");
				NextStep(false);
				break;
			}

			stateBefore = target ? HudsonStrategies_State(target) : std::string();
			targetHealthAtStart = target ? target->SBDamageBlock.Health : 0;   // for HudsonPlay_TargetIsGone (a one-hit Static has none)

			// a pickup: where it really is, against the list's place (run 235943: the 90 s move put him 15 m from bypass's listed place)
			if (step.kind == kHudsonPlayPickUp && target && target->DynPtr)
			{
				VECTORCH const where = target->DynPtr->Position;

				SayAboutTheStep(step.name + " is at " + PlaceWords(where) + ", " + std::to_string(DistanceTo(where, StepPlace())) + " mm from the list's place" +
					(target->SBdptr ? std::string() : std::string(", not drawn")));
			}
			StartFindingTheWay(here);
			break;
		}

		case kFindingTheWay:
		{
			HudsonGrid &grid = HudsonNav_TheGridToSearch();
			HudsonGridSearch const search = grid.Work(kPlacesToSearchEachFrame);

			if (search == kHudsonGridSearching)
			{
				break;
			}

			way = grid.Way();
			wayAt = 0;
			wayGoesAllTheWay = search == kHudsonGridFound;
			phase = kWalking;

			// No way on the grid: perhaps a lift joins the two. Not while he's on his way to one already, nor for the second while the first is near and on his level, when he walks straight at him.
			if (!wayGoesAllTheWay && rideStage == kNotRiding && !(following && otherPlayer && DistanceTo(here, otherPlayer->DynPtr->Position) <= kWalkStraightAtHimWithin
				&& otherPlayer->DynPtr->Position.vy - here.vy <= kSameLevelWithin && here.vy - otherPlayer->DynPtr->Position.vy <= kSameLevelWithin))
			{
				HudsonPlayStep const *const step = following ? 0 : &steps[stepAt];
				bool const staysPut = step && (step->kind == kHudsonPlayPress || step->kind == kHudsonPlayWalkInto || step->kind == kHudsonPlayGoTo);
				VECTORCH const there = following ? otherPlayer->DynPtr->Position : staysPut ? StepPlace() : WhereItIs(HudsonStrategies_Find(step->name.c_str()), StepPlace());

				if (TryALift(here, there, now))
				{
					break;
				}
			}

			// Someone following looks again every few seconds, which mustn't count as having got somewhere, or he'd never be found to be stuck
			if (!following)
			{
				placeLastChangedAt = now;
				SayAboutTheStep("the grid's way has " + std::to_string((int)way.size()) + " points, and " + (wayGoesAllTheWay ? "goes all the way" : "only goes as near as it could"));
			}

			break;
		}

		case kWalking:
			if (RidingALift(status, now))
			{
				break;
			}

			// a pickup gone on his way is done (PickedUpOnHisWay)
			if (PickedUpOnHisWay())
			{
				break;
			}

			if (following)
			{
				FollowHim(status, now);
			}
			else
			{
				WalkAlongTheWay(status, now);
			}

			break;

		case kDoingTheStep:
			DoTheStep(status, now);
			break;

		default:
			break;
	}

	// aimnearest=yes: his view on the nearest alien, except while he's doing a step (a press waits until he faces its switch: the full run's try 2 stood at genlev04
	// for 240 s); then a flare that's due turns it to the one it's thrown at, for those frames
	// and not while he gets on a lift's car, rides it or gets off: he has to face the landing. Everywhere else it's on: stuck, unsticking, waiting at a door, walking
	// to a lift or waiting for its car (the 22:36 run's aim was off for the whole walk to liftplt's landing, and 35 of 46 hits on him came then)
	// and through every step but a press's or a destroy's even seconds, when it faces its switch or its glass (HudsonPlay_StepTakesHisView)
	bool const pressOrDestroy = phase == kDoingTheStep && !following && stepAt < steps.size() &&
		(steps[stepAt].kind == kHudsonPlayPress || steps[stepAt].kind == kHudsonPlayDestroy);

	if (rideStage != kGettingOn && rideStage != kRiding && rideStage != kGettingOff && !HudsonPlay_StepTakesHisView(pressOrDestroy, now))
	{
		AimAtTheNearest(status);
	}
	else
	{
		// the step's second: the aim lets go, so the shot doesn't take his view either
		aimedAt = rideStage == kNotRiding ? 0 : aimedAt;
		SayIfUnaimedWithAChaser(now, rideStage != kNotRiding ? std::string("he's on a lift's car") : "this second is the step's, to face " + steps[stepAt].name);
	}

	// shootwithin=: he fires at the close one, after its reaction delay
	ShootTheCloseOne(status, now);

	// last, so that turning to an alien for a flare is what this frame does with his view; his feet still go along his way
	FlareAtAnAlien(status, now);
}

// Once a frame at its end: has this come to an end? Gives back 0 to carry on, or one of the run's exit codes with the words about it (hudson_play.h).
int HudsonPlay_EndOfFrame(const char **howItEnded)
{
	PLAYER_STATUS const *const status = Player && Player->ObStrategyBlock ? (PLAYER_STATUS const *)Player->ObStrategyBlock->SBdataptr : NULL;

	// In a game of two, the game has already dealt with the level's end by now: it clears the flag and calls for the next level. This run is one level, so that call is put off
	// here, or the game would go on and load it with nothing left watching.
	bool const nextLevelWasCalledFor = Coop_LevelChangeIsDue();

	if (nextLevelWasCalledFor)
	{
		Coop_LevelChangeHasStarted();
	}

	if (AvP.LevelCompleted || nextLevelWasCalledFor)
	{
		LogString("play: the game ended the level by itself, with " + std::to_string(stepsThatWorked) + " of " + std::to_string((int)steps.size()) + " steps worked and " + std::to_string(cheatsUsed) + " cheats");

		if (cheatsUsed > 0)
		{
			*howItEnded = "he got to the level's end with cheats, so this doesn't show a player can";
			return kHudsonExitPlayFinishedWithCheats;
		}

		*howItEnded = "he played the level to its end";
		return kHudsonExitPlayFinished;
	}

	// A move asked for during the frame. Nothing is moved outside the level's rooms, because the game can't cope with a player who isn't in one.
	if (moveIsWanted)
	{
		moveIsWanted = false;

		if (ModuleFromPosition(&moveHimTo, (MODULE *)0))
		{
			DYNAMICSBLOCK *const dyn = Player->ObStrategyBlock->DynPtr;

			Hudson_MoveHimOnFoot(moveHimTo);
			dyn->LinVelocity.vx = dyn->LinVelocity.vy = dyn->LinVelocity.vz = 0;
		}
		else
		{
			LogString("play: that place isn't in any room, so he stays where he is");
		}
	}

	if (status && !status->IsAlive && phase != kStopped)
	{
		SayAboutTheStep("he died");
		Stop(kHudsonExitPlayerDied, "he died");
	}

	if (phase == kStopped)
	{
		*howItEnded = endWords;
		return endCode;
	}

	return 0;
}

// Once a frame from the moment the level is loaded: says what has become of each step's switch and of each lift, what is near a lift, and any fall. It changes nothing he does (hudson_play.h).
void HudsonPlay_WatchTheLevel(const void *theOtherPlayer)
{
	DWORD const now = HisClock();

	if (!Player || !Player->ObStrategyBlock || !Player->ObStrategyBlock->DynPtr)
	{
		return;
	}

	otherPlayer = (const STRATEGYBLOCK *)theOtherPlayer;
	LookAtWhatsWatched(now);

	// The two are never on top of each other. Every frame the two bodies touch is said, with the time and whether it's near a lift, and the reader counts them.
	if (otherPlayer)
	{
		for (COLLISIONREPORT const *report = Player->ObStrategyBlock->DynPtr->CollisionReportPtr; report; report = report->NextCollisionReportPtr)
		{
			if (report->ObstacleSBPtr == otherPlayer)
			{
				VECTORCH const here = Player->ObStrategyBlock->DynPtr->Position;
				bool nearALift = false;

				for (Lift const &lift : lifts)
				{
					nearALift = nearALift || OverTheCar(lift, here, kNearALiftAcross);
				}

				LogString("touch: t=" + std::to_string((unsigned long)Platform_Milliseconds()) + " the two touch, at " + std::to_string(here.vx) + " " + std::to_string(here.vy) + " " + std::to_string(here.vz) + (nearALift ? ", near a lift" : ", not near a lift"));
				break;
			}
		}
	}
	SayEachLiftsState(now);
	WatchForAFall();

	if (HudsonNav_TheGrid().Ready())
	{
		SayWhereEachIsNearALift(now);
	}
}

// While a Hudson in a pair waits for the other he may not fight, so he is kept alive the same way as while he plays, and each time is a cheat (hudson_play.h).
void HudsonPlay_KeepHimAliveWhileHeWaits(void *playerStatus)
{
	PLAYER_STATUS *const status = (PLAYER_STATUS *)playerStatus;

	if (status && status->IsAlive && Player && Player->ObStrategyBlock)
	{
		KeepHimAlive(status, HisClock());
	}
}

// lanes=watch with play=yes: he holds his fire, so nothing he sees is a fight (hudson_play.h).
void HudsonPlay_HoldFire(bool hold)
{
	holdingFire = hold;
}

// flares=yes: he throws a flare at an alien he sees coming within 8 m (hudson_play.h).
void HudsonPlay_ThrowFlares(bool throwThem)
{
	throwingFlares = throwThem;
}

// True once he has been down his whole list of steps (hudson_play.h).
bool HudsonPlay_FinishedTheList()
{
	return phase == kFinishedTheList;
}

// The k-th place of his grid's way ahead of him, and how far along the way it is from where he stands (supplyat=ahead, the moving full-run supply)
bool HudsonPlay_WayPointAhead(int k, int *x, int *y, int *z, int *along)
{
	if (k < 0 || !Player || !Player->ObStrategyBlock || !Player->ObStrategyBlock->DynPtr || phase == kStopped || phase == kFinishedTheList || wayAt + (size_t)k >= way.size())
	{
		return false;
	}

	VECTORCH const here = Player->ObStrategyBlock->DynPtr->Position;
	double sum = 0.0, fromX = here.vx, fromZ = here.vz;

	for (size_t i = wayAt; i <= wayAt + (size_t)k; i++)
	{
		double const dx = way[i].x - fromX, dz = way[i].z - fromZ;

		sum += sqrt(dx * dx + dz * dz);
		fromX = way[i].x;
		fromZ = way[i].z;
	}

	*x = way[wayAt + (size_t)k].x;
	*y = way[wayAt + (size_t)k].y;
	*z = way[wayAt + (size_t)k].z;
	*along = (int)sum;
	return true;
}

// The place of the step k after the one he is on now (0 is the one he walks to). False past his list (hudson_play.h).
bool HudsonPlay_PlaceAhead(int k, int *x, int *y, int *z)
{
	size_t const at = stepAt + (size_t)(k < 0 ? 0 : k);

	if (phase == kStopped || phase == kFinishedTheList || at >= steps.size())
	{
		return false;
	}

	*x = steps[at].x;
	*y = steps[at].y;
	*z = steps[at].z;
	return true;
}

// stepseconds=: how long one step may take before he is moved to it, from 10 to 600 seconds (hudson_play.h).
void HudsonPlay_SetStepSeconds(int seconds)
{
	// The plan reader only takes 10 to 600; anything else here keeps the usual limit, so a mistake can't make a step endless or instant
	aStepHasTakenTooLong = seconds >= 10 && seconds <= 600 ? (DWORD)seconds * 1000 : kAStepHasTakenTooLong;
}

// playgun=: the slot of the gun he is given and holds, from 1 to 14 (hudson_play.h).
void HudsonPlay_HoldGun(int slot)
{
	gunToHold = slot;
}

// One line for the run's result: how many steps there were, how many worked, and how many cheats it took, with the counts of straying, stuck times and waits (hudson_play.h).
void HudsonPlay_ForTheResult(char *line, int size)
{
	_snprintf(line, size - 1, "play_steps=%d play_steps_worked=%d play_cheats=%d play_stray_most=%d play_stray_average=%d play_big_turns=%d play_stuck_times=%d play_stuck_seconds=%.1f play_waits=%d play_waited_seconds=%.1f play_rides=%d play_flares=%d", (int)steps.size(), stepsThatWorked, cheatsUsed, strayMost, strayFrames ? (int)(strayAdded / strayFrames) : 0, bigTurns, stuckTimes, stuckMilliseconds / 1000.0, waitsDone, waitedMilliseconds / 1000.0, ridesDone, flaresAtAliens);
	line[size - 1] = 0;
}
