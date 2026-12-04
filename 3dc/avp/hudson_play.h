// Hudson playing a level on foot: play=yes. Written 2026-11-06 by Melanikus for the AvP port.
//
// It's the real player, driven through the same fields the keyboard fills in, in a level running as it does for anyone. Nothing is set off except by what a player does there. If he
// can't get on he cheats, and each cheat is logged and counted, so a level finished that way doesn't show a player can. hudson_play.cpp says how.

#ifndef HUDSON_PLAY_H
#define HUDSON_PLAY_H

#include <vector>
#include <string>

struct HudsonPlayRibbonCorner;

// Reads the level's list of what to do. False means it isn't there or was refused, and the log says why.
bool HudsonPlay_Start(const char *levelName);

// For the second of two Hudsons in a game: he has no steps to do. He follows the first, and fights what he sees. The level's list is read only so that his machine can say what becomes of each step.
void HudsonPlay_StartFollowing(const char *levelName);

// Once a frame, straight after the game has read the keyboard: decides what he does this frame. otherPlayer is the other Hudson's body, a STRATEGYBLOCK, or null if there's none: the second
// follows it, and the first waits for it.
void HudsonPlay_Input(void *playerStatus, const void *otherPlayer);

// Once a frame at its end: has this come to an end? Gives back 0 to carry on, or else one of the run's exit codes, with what to say about it.
int HudsonPlay_EndOfFrame(const char **howItEnded);

// The ribbon, which shows where he means to walk and where he's been, on every run he plays. The drawing code asks the first once a frame, and the second makes the frame's shapes.
bool HudsonPlay_RibbonIsOn();
void HudsonPlay_RibbonCorners(std::vector<HudsonPlayRibbonCorner> &corners);

// Once a frame, from the moment the level's loaded, even while he waits for the other Hudson: says what's become of each step's switch and of each lift, what's near a lift, and any fall.
// None of it changes what he does. theOtherPlayer is as for HudsonPlay_Input.
void HudsonPlay_WatchTheLevel(const void *theOtherPlayer);

// While a Hudson in a pair waits for the other, he may not fight, so something that finds him then could kill him. He's kept alive the same way as while he plays, and each time is a cheat.
void HudsonPlay_KeepHimAliveWhileHeWaits(void *playerStatus);

// playgun=: the slot of the gun he's given and holds, from 1 to 14. Asked for before he starts.
void HudsonPlay_HoldGun(int slot);

// stepseconds=: how long one step may take before he's moved to it, a logged cheat, from 10 to 600 (the plan reader checks it). Without it, 180.
void HudsonPlay_SetStepSeconds(int seconds);

// lanes=watch with play=yes (probe v3, added 2026-11-20 by Melanikus (Frost)): he holds his fire, so nothing he sees is a fight and he walks on; asked for before he starts
void HudsonPlay_HoldFire(bool hold);
// How his walk to the other player goes, in words (a deathmatch's smoke test, which walks them to each other; added 2026-12-04 for the AvP port)
std::string HudsonPlay_HowTheWalkGoes();
// mortal=yes (added 2026-12-04 for the AvP port): in a network deathmatch he dies as a player does, and the game brings him back
// (Hudson_NetWhileDead asks it to). Nothing keeps him alive, a death doesn't end his play, and once he's back he finds his way to the
// other player again from wherever the game put him. Asked for before he starts.
void HudsonPlay_Mortal(bool mortal);
// How many times he has come back from a death so far (mortal=yes)
int HudsonPlay_ComeBacks();

// flares=yes (added 2026-11-20 by Melanikus (Frost), the owner: "throwing flares when aliens approach him"): as he plays, a flare at an alien he sees coming within 8 m,
// with the player's own flare action (hudson_play_steps.h says when); asked for before he starts
void HudsonPlay_ThrowFlares(bool throwThem);

// aimnearest=yes (added 2026-11-20 by Melanikus (Frost), the owner: "I want hudson to run backwards pointing (but not firing) always at the nearest alien"): as he plays,
// his view and gun on the nearest alien within 20 m (hudson_play_steps.h says which), his feet on his way; he never fires for it. Asked for before he starts
void HudsonPlay_AimAtTheNearest(bool aim);

// holdground=yes (added 2026-11-20 by Melanikus (Frost), Bishop for the owner, the snowplow): an alien within 1.5 m ahead on his way, and he stands, or under 1 m backs
// off, instead of walking through it, 4 s at a time (hudson_play_steps.h says when). Asked for before he starts
void HudsonPlay_HoldHisGround(bool hold);

// crouchanywhere=yes (added 2026-11-20 by Melanikus (Frost): shft21's crouch-only walkway, and no duct marked with Airduct off): his grid has a place wherever a
// crouched marine fits, whatever the floor's mark (HudsonGrid::SetCrouchAnywhere), and he crouches there as before (CrouchWhereItsLow). Asked for before he starts
void HudsonPlay_CrouchAnywhere(bool crouch);

// For the lane probe's AIM line each frame: whether either is on; the alien (a STRATEGYBLOCK) his view is on, 0 for none, how far, whether he sees it, and his hold
// ("-", "stand" or "back")
bool HudsonPlay_AimsOrHolds();

// shootwithin=MM shootdelay=MS (added 2026-11-20 by Melanikus (Frost), the owner: "start shooting only if he's less than 4m away with a delay of 500ms"): he fires at
// the nearest alien once one has been nearer than MM for MS, and holds his fire otherwise (hudson_play_steps.h, HudsonPlay_ShootNow). 0: never. Asked before he starts
void HudsonPlay_ShootWithin(int within, int delay);

// doorwalls=yes (added 2026-11-20 by Melanikus (Frost), the full Genshd1 run): a shut door (a lift or switch door not open, a locked proximity door) is a wall on
// his grid till it opens (HudsonGrid::SetShut), looked at twice a second, and his way is looked for again when one changes; a prop he breaks with a destroy
// step gets him a new grid, built on its own thread while he waits (HudsonNav_StartANewGrid). Asked before he starts
void HudsonPlay_DoorWalls(bool walls);

// ribbon=off (added 2026-11-20 by Melanikus (Frost), the films for the public): his route isn't drawn on the floor. Asked before he starts
void HudsonPlay_RibbonOff(bool off);

// status=on (added 2026-11-20 by Melanikus (Frost), the owner: "He got stuck now and I have no feedback why"): one line on the screen, drawn by the renderer at the
// top left: "15/22 press opslev01: no way on my grid - waiting, step limit in 42 s". Asked before he starts; StatusLine gives "" when it's off or he isn't playing
void HudsonPlay_ShowStatus(bool show);

// rearguard=MM (added 2026-11-20 by Melanikus (Frost), the owner 22:24, 22:27): he sprints his way (no slowing for bends) and, with an alien within MM, turns 3x
// as fast as the aim to the nearest on a ceiling, then a wall, then the floor, his feet still on his way (backwards, as fast as forwards); shootwithin= fires at
// that one. 0: off. Asked before he starts
void HudsonPlay_RearGuard(int within);
char const *HudsonPlay_StatusLine();

// For the lane probe's SHOT line: true once for each burst that has ended, with its alien's strategy name (SB_NAME_LENGTH bytes), how far it was when it began,
// its health then and at the burst's last frame (the game's 16.16), and whether it died
bool HudsonPlay_TakeTheBurst(char const **name, int *distance, int *healthBefore, int *healthAfter, bool *died);
void const *HudsonPlay_AimedAt(int *distance, bool *seen, char const **hold);
bool HudsonPlay_AHuggerIsOnHim();             // a facehugger on his face: a death in the real game (Frost 2026-11-20)
bool HudsonPlay_LastBurstWasAtAHugger();      // the burst HudsonPlay_TakeTheBurst gives was at a facehugger
void HudsonPlay_CrosshairFacts(int *offBy, int *onFor, int *delay);   // the shot's crosshair: tenths of a degree off (-1: none in range), ms on it, the delay

// True once he's been down his whole list (the lane probe's watch ends there: "route done")
bool HudsonPlay_FinishedTheList();

// The place of the step k after the one he is on now (0: the one he is walking to), for the lane probe's supplyat=around (Frost 2026-11-20); false past his list
bool HudsonPlay_PlaceAhead(int k, int *x, int *y, int *z);
bool HudsonPlay_WayPointAhead(int k, int *x, int *y, int *z, int *along);   // the k-th place of his way ahead, and how far along it is from him (Frost 2026-11-21)

// One line for the run's result: how many steps there were, how many worked, and how many cheats it took
void HudsonPlay_ForTheResult(char *line, int size);

#endif
