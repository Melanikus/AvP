// hudson_lanes.h: the lane probe, a Hudson run that watches one alien come for a player who stands still, frame by frame, to see whether
// it keeps to the ceiling across modules. Written 2026-11-19 for the AvP port, to test the concept of an alien finishing a module on the ceiling when the next module has a ceiling box connecting to it, so that it
// never chooses to drop down.
//
// ASKED FOR with -dev -hudson level=<name> frames=<n> lanes=yes alienat=x,y,z standat=x,y,z (run-hudson.ps1 -Lanes -AlienAt -StandAt).
// The player is put at standat= and can't die; he has no hands on the keys, so he never moves or fires. One standard alien is made at
// alienat= (CreateAlienBot, as the console's own cheat makes one: its waypoints on, as a generator's are). Everything else the level has
// that moves (its NPCs, its generators, the hive) is kept still, so the alien is the only thing using the waypoint code.
//
// AS 1999's GAME. lanes=yes turns the alien ways off (floorislava=off) and NEWDYNAMICCOLLISIONS off, and changes nothing in the alien's
// code: everything here only READS what the game's own code left (the alien's state and gravity, the waypoint code's Global_Route and
// each box's contains_npc / contains_target flags from its last sweep, bh_waypoint.cpp). What AvPx still does differently from
// Rebellion's 1999 code with those two off (an audit of 2026-11-19, against 8674a888): pfarlocs.cpp's fourth-corner height fix (#161)
// moves the far aux locations a far alien lands on; pheromone.cpp's door test differs when the door is not its AI module's first module;
// near_wake.cpp wakes placed sleeping aliens near the player (not this run's alien). The header of hudson-lanes.txt says so too.
//
// LANES=WATCH (added 2026-11-20, after a play of the whole level in which the aliens ran at the walls and never reached a ceiling):
// lanes=watch standat=x,y,z (run-hudson.ps1 -LanesWatch -StandAt) is the level as he plays it: nothing is kept still and no alien is made; the player is put at
// standat= and can't die, as above. It ends after three minutes of game time, or at frames=.
//
// EVERY ALIEN'S LINE (both kinds of probe, 2026-11-20): the near alien's own code tells the probe what it read at the moment it read it, through the three calls
// below, because Global_Route is one for every NPC (at the end of a frame it is the route of whichever NPC searched last). hudson-lanes.txt then has an A line a
// frame for each near alien (its state, gravity, target, route, links, and why its gravity is as it is by Rebellion's lines), an F line when a far one's AI module
// changes, and at the end an ALIEN line for each (did it ever reach a ceiling, and if not the reason that kept gravity on most) and BY STATE totals.
//
// WHAT IT WRITES: hudson-lanes.txt in the save folder, a line a frame (f=, t=, near=, mod=, ai=, wps=, state=, dist=, pos=, ceil=, on=,
// std=, down=, nocontact=, crouch=, enc=, in=, corners=, tgt=, route=, link=, pmod=), a line for each event (CLIMBS, ON THE CEILING,
// DOORWAY, DROP, FAR, NEAR, IN THE PLAYER'S MODULE, ATTACK), and at the end the VERDICT: STAYED UP, DROPPED (the frame, the module, the
// box and the reason, by its row in the alien drop audit, a document kept outside this repository), or NEVER WENT UP.

#pragma once

struct strategyblock;
struct vectorch;

// Before the level: what the plan asked for. Only stores it.
// onCeiling (alienon=ceiling): the alien is made hanging from the ceiling at alienat=, its own gravity up, for a run of the lane alone
// watch (lanes=watch): the level as he plays it, no alien made
void HudsonLanes_Begin(int alienAtX, int alienAtY, int alienAtZ, int standAtX, int standAtY, int standAtZ, int mostFrames, bool onCeiling, bool watch);

// lanes=watch with play=yes (probe v3, added 2026-11-20): he plays the level from its own start (hudson_play.h), so he is neither put anywhere nor
// kept anywhere; the watch ends when his list is done, or when he makes no headway (1 m) for 15 s
void HudsonLanes_HePlays();

// watchmost=S (added 2026-11-20, the full Genshd1 run): his play is watched for at most S s of game time instead of 3 minutes; 0 leaves it
void HudsonLanes_PlayMost(int seconds);

// supplygate=ceiling (added 2026-11-20): the supply makes its next
// alien only once the last one made has been on a ceiling (its on=ceiling frames, the scorecard's reading), or is dead, so a run is never left with none; a SUPPLY
// GATE line each time it holds or opens
void HudsonLanes_SupplyGate(bool gate);

// supply= (added 2026-11-20: a fixed alien supply, so two plots compare fairly in one run each): with lanes=watch play=yes, the probe makes
// count aliens at the place, one every everySeconds of game time from the watch's start, the console's own way; the level's own NPCs, generators and hive are kept still
// around (supplyat=around): made around him as he moves instead, one every everySeconds while fewer than count are alive, each at the middle of a room he
// can't see 15 to 25 m from him
void HudsonLanes_Supply(int count, int atX, int atY, int atZ, int everySeconds, bool around);
// Which way an alien's Hunt went this frame (bh_near.cpp's AlienNearState_Hunt; only tells the probe): the scent's module is its own (arrived), it goes for a module
// (target), or no module by the scent (wander): what a read of SHED04's Hunt freeze needed
enum HudsonHuntWay { kHudsonHuntNone, kHudsonHuntArrived, kHudsonHuntTarget, kHudsonHuntWander };
// From the alien's Hunt state: which way its Hunt went this frame, a HudsonHuntWay. It only tells the probe.
void HudsonLanes_HuntWent(const STRATEGYBLOCK *alien, int way);
void HudsonLanes_SupplyAhead(bool ahead, const char *openSky);   // supplyat=ahead: by his way 15-40 m along it; supplyopensky=: where the gate times out

// supplyin= (added 2026-11-20): the supply's aliens made only in these rooms, names with
// commas between them, as around him otherwise (hudson_supply.h, HudsonSupply_PickIn)
void HudsonLanes_SupplyIn(const char *names);

// Whether the probe watches (lanes=watch): then the level's own NPCs act as stock, and a supply run keeps only its generators (and hive) still (Hudson_KeepsStill;
// the snowplow: the level's own alieninoffice, kept still in Wait, was shoved down Object07 in every supply run)
bool HudsonLanes_Watching();

// Whether this is the probe's alien, the one thing Hudson_KeepsStill lets move
bool HudsonLanes_IsTheAlien(const struct strategyblock *block);

// Each frame, from Hudson_EndOfFrame. True when the probe is over: *howItEnded and *exitCode are what to end the level with.
bool HudsonLanes_EndOfFrame(long frame, const char **howItEnded, int *exitCode);

// From the alien's own code, only while a lane probe runs (they return at once otherwise), and they only read: before and after a near alien's state runs
// (bh_near.cpp NearAlienBehaviour), and after each NPC's waypoint search (bh_ais.cpp NPCGetMovementDirection: the point it headed for, the direction it found, and
// whether it steered)
void HudsonLanes_AlienBefore(const struct strategyblock *alien);
// From the alien's own code, after its near state ran this frame. It only reads.
void HudsonLanes_AlienAfter(const struct strategyblock *alien);
// After each creature's waypoint search: the point it headed for, the direction it found, and whether it steered. It only reads.
void HudsonLanes_Searched(const struct strategyblock *npc, const struct vectorch *target, const struct vectorch *heading, int found);

// SAY MARKS (-dev -saymarks; hudson_saymarks.h): called only by hudson_saymarks.cpp, never by the game, and they only watch:
// each frame of his play, the watch's frame and game time, a new level noticed (its table of aliens started again), say-marks.txt opened once
// (in the game's save folder, added to, never past kSayMarksFileMostBytes); and a MARK of his words (already made safe by say_words.h) with
// every alien within 20 m and the lines of the seconds before it. Nothing here moves, keeps, makes or changes anything of the game's.
void HudsonLanes_SayMarksFrame();
// SAY marks: writes a mark of his words, already made safe by say_words.h, with every alien within 20 m and the lines of the seconds before it.
void HudsonLanes_SayMark(const char *cleanWords);
