// Modified 2026-12-01 for the AvP port:
//   idle= is gone: no run waits for the machine to be left alone, so an idle= word is refused as one the run doesn't know
// Modified 2026-11-06 for the AvP port:
//   the players of a pair run face each other at each level's start, and a fight's idle player looks at the fight
//   a run's window goes on the second screen by the game's own doing, with a part of it for each game
//   killkind=, killat= and killer= have one machine really kill a level's own named NPC
//   a run is held to 60 frames a second unless it asks for another rate, or for none, by name
//   levelfilms= and filmskip= play a level's own films in a run, and stop one partway
//   listplace=, meets=, dieat=, difficulty=, and species=alien
//   coop=yes plays a net= run as a campaign, and coopend= reaches each level's end after so many seconds
//   gunmarine=yes stands a marine holding that gun in front of him on a gun= run
//   gunalien=yes makes an alien in front of him on a gun= run
//   class= starts a gun= run as a skirmish as that marine class
//   gun= tries a marine's gun
//   visionmode= and visionat= put one of the game's vision modes on at a frame, with no key
//   species=predator lets a gun= run play as a Predator
//   botfight= has the host make an NPC beside the joiner in a network test
//   friendlyfire=off has the host of a network test turn friendly fire off
// Modified 2026-11-11 for the AvP port:
//   floorislava=off has the run play 1999's aliens, as the console's FLOORISLAVA OFF does, for the other side of a film (#109's flip)
// Modified 2026-11-07 for the AvP port:
//   custommap= plays a custom map made for single player, by the name the Custom maps page lists it under
// Modified 2026-11-09 for the AvP port:
//   access= and accesswait= press the Online access page's rows, and answer= and answerafter= the host's answer to a player asking to join
// Modified 2026-11-10 for the AvP port:
//   yespage= shows an access run the yes page and presses one of its rows, and hostrow= hosts through the Multiplayer page's Host row
// Modified 2026-11-11 for the AvP port:
//   hoston= names the server a host through the rows chooses on the Host on row, and joinon= the server whose game a Find games run joins
// Modified 2026-11-18 for the AvP port:
//   meetsagain= has a meets=yes run say where he is a second time, that many seconds in
// Modified 2026-11-27 for the AvP port (#229, RIF-HOSTILE-1: broken copies of levels tried through a player's own custom-map path):
//   menuread=all, with custommap=, has the Custom maps page read every map it lists, as a player's menu does: its size and sum, and its picture
//   levelstart= ends a run that hasn't reached its level's first frame within that many seconds (kHudsonExitNeverInLevel), saying how far it got
// Modified 2026-12-23 for the AvP port:
//   mapstarts=any, with custommap= and the game's -dev word, lets custommap= name a map that has multiplayer starts, played in single player
// Modified 2026-12-29 for the AvP port:
//   holdat= holds him at one place (a walk that never walks), any species, and holdon=ceiling holds an alien on the ceiling there
// What a Hudson run has been asked to do, read from the command line. Written 2026-11-04 for the AvP port.
//
// Hudson is a marine the camera follows, so that the game can be measured with nobody at the keyboard: see hudson.cpp. A run is asked for like this:
//
//   AvPx.exe -dev -hudson level=derelict frames=300 seconds=600
//
// or, with a marine for the camera to follow, standing in one room and looking two ways. Then frames= is the most it may take, and it ends sooner if it's done:
//
//   AvPx.exe -dev -hudson level=derelict frames=5000 rooms=1 views=2
//
// A run can also say how the world is drawn, and ask for a picture of each view. Saving a picture stops the game for a moment, so a run with pictures is no use for timings:
//
//   AvPx.exe -dev -hudson level=derelict frames=5000 rooms=1 lighting=normals shadows=on record=pictures
//
// A run that says machine=shared also makes a film of itself, an mp4 in its folder, unless it says film=no or record=numbers. record=pictures keeps a film as well. Taking a film's pictures slows the frames, so a run that measures time has no film,
// and asking for one by name, with record=video, is refused. film=menus starts the film at the menus instead of the level, cut into a clip for each page the menus picture, and pagehold=4 holds each
// of those pages 4 seconds first, so the film shows it (added 2026-11-10 for the AvP port):
//
//   AvPx.exe -dev -hudson level=derelict frames=400000 seconds=1200 rooms=40 views=2 holdseconds=2 machine=shared
//
// Or, to judge how the world is drawn: he stands in front of the biggest wall showing one picture, and without him moving, the same view is drawn each way there is, with a picture of each. wallrank=2 is the next
// biggest wall, and wallroom=hole only looks in the room of that name, because the biggest walls can all be in one dim room:
//
// Or, to see the level's strategies work: strategies=list writes them all to the log. strategy= stands him in front of the one
// of that name, looks at it, and asks it to go on the way a switch would. A space in a name is written as _ here:
//
//   AvPx.exe -dev -hudson level=derelict frames=500000 rooms=1 strategies=list strategy=DR-VAENT01 strategyseconds=12
//
// To see a chain work, strategylook= says what to stand in front of, when that isn't the thing being asked: here he watches
// a door while the switch that opens it is asked. The log has every strategy that changes, so the whole chain can be read.
//
//   AvPx.exe -dev -hudson level=derelict frames=500000 rooms=1 strategy=swch-ALCK1 strategylook=DR-VAENT01 strategyseconds=30
//
// To shut something and open it again, strategyagain= asks the same strategy a second time, at the latest that many seconds after the first, the way a second press of
// a switch would; strategyagainwater= asks it sooner, once the first place of waterwatch= holds that many mm of water. waterwatch= writes the water at up to four
// places (world x,z, with a / between two) to the log each time the developer's measure reads the card (avpx_data.h AvPxSnowCard_MeasuredWaterAt: every 300 frames of
// a run made with -rendersnowprobe=), with the seconds since the first ask. strategyseconds= then counts from the second ask. Here the doors are shut, the water
// outside climbs to a metre, and they are opened again:
//
//   AvPx.exe -dev -rendersnowprobe=0,10500 -hudson level=invasion frames=100000 rooms=1 strategy=switch_1 strategylook=Door_01 strategyseconds=75 strategyagain=150
//            strategyagainwater=1000 waterwatch=500,11500/500,9500/500,5500
//
// watersoon=<every>,<frames> asks the developer's measure itself, at waterwatch='s first place, every that many frames for that many frames after each ask, so
// the first frames after a door opens are measured too (each is one copy off the card, as the console's WATERPROBE makes: a developer's run only).
// It is asked once before the first ask too, so there is a measure of the water before the strategy is touched.
//
// PICTURES OF WHAT IT DOES (shotplaces=, shotsfirst=, shotsagain=): at each second listed in shotsfirst= after the first ask, and in shotsagain= after the second (0: at
// the moment the second is due, just before it is asked), he stands at each place of shotplaces= in turn (x,y,z, then the point he looks at, x,y,z; y is
// where his feet are put, and the camera is his eye, 1750 mm above it: for an eye 2 m over a floor at 200, y is about -50) and two pictures are taken there: the normal view, and the same place in the colour test view (snow_tint.h AvPxSnowAlphaTest_On: the level red by its
// distance, every snow and water pass blue). Then he goes back to where the strategy stood him:
//
//   ... strategyagain=150 strategyagainwater=1000 shotplaces=0,-288,14000,0,-958,10622/0,-288,6500,0,-958,10622 shotsfirst=3 shotsagain=0/2/5/10/30
//
//   AvPx.exe -dev -hudson level=derelict frames=20000 rooms=1 views=3 wall=hive01 wallroom=hole compare=relief record=pictures lighting=relief shadows=off
//
// Or, to watch a fight: the world runs with nothing held back, an alien is made in front of him, and he deals with it his own way. aliens=5 makes five, one after another, because one is over in about a second.
// The run ends a few seconds after the last one dies, or when frames= runs out.
//
//   AvPx.exe -dev -hudson level=derelict frames=20000 seconds=600 rooms=1 views=1 combat=alien aliens=5
//
// The command line comes from outside the game, so nothing on it is believed. A level's name is only ever compared with the game's own list, and it's never used as a path. Every number has
// limits. Anything that isn't exactly right stops the run before it starts, and says which thing was wrong. Nothing here is a guess at what someone meant.
//
// This file knows nothing about the game, so tests/hudson_plan_test.cpp can run it on its own.

#ifndef HUDSON_PLAN_H
#define HUDSON_PLAN_H

#include "custom_map_name.h"

// The limits and defaults of the plan's numbers: the longest level name, the most frames, the frame rates, seconds, rooms and views, and what each defaults to
enum
{
	kHudsonLongestLevelName = 31,
	kHudsonMostFrames = 1000000,
	kHudsonDefaultFramesPerSecond = 60, // what most players see, so a run tests the game they play. A bot can behave differently much faster than this
	kHudsonFewestFramesPerSecond = 10,
	kHudsonMostFramesPerSecond = 1000,
	kHudsonFewestSeconds = 10,
	kHudsonMostSeconds = 14400,        // four hours
	kHudsonDefaultSeconds = 1800,
	kHudsonWalkWaitMs = 3000,         // a walk starts this long after the level starts, unless walkwait= says another time (HudsonPlan_WalkStartsAfterMs)
	kHudsonWalkLongestMs = 30000,     // a walk that has not got there by now is given up (hudson.cpp WalkHim)
	kHudsonMostRooms = 1000,           // more than any level has
	kHudsonMostViews = 8,
	kHudsonMostAliens = 50,
	kHudsonDefaultViews = 2,
	kHudsonDefaultWidth = 1280,        // what a measured run and a picture always use, so that they compare with the last one
	kHudsonDefaultHeight = 720,
	kHudsonWatchedWidth = 1920,        // what a run sharing the machine uses if nothing's asked, because someone may be watching
	kHudsonWatchedHeight = 1080,
	kHudsonRoomForTheWindowsFrame = 80,   // a window is bigger than its picture, by a title bar and edges
	kHudsonMostHoldSeconds = 3600,
	kHudsonMostPlotFilm = 999,   // plotfilm=: the game's own plot messages are numbered well under this (FMVs/message<number>.smk)
	kHudsonDefaultHoldFrames = 300,    // as long as one of the game's reports
	kHudsonFewestHoldFrames = 30,      // long enough that a picture comes after anything new has settled in
	kHudsonMostHoldFrames = 100000,
	kHudsonFewestNavModules = 1,
	kHudsonMostNavModules = 1000,      // far more modules than any level has, and he stops when there are no more
	kHudsonLongestRouteName = 32,
	kHudsonViewDistance = 3000,        // how far away the point he faces is: three metres
	kHudsonLongestWallName = 31,
	kHudsonLongestRelayAddress = 15,   // remoterelay=: an IPv4 address is at most 15 letters, 255.255.255.255 (modified 2026-11-10, #175: never a name)
	kHudsonLongestStrategyName = 59,
	kHudsonMostTogether = 8,       // together=: the most aliens a watched fight has at once. Each is followed once a second
	kHudsonDefaultStrategySeconds = 12,
	kHudsonMostStrategySeconds = 300,
	kHudsonMostStrategyAgainSeconds = 600,   // strategyagain=: ten minutes, longer than any water takes to climb in a run
	kHudsonMostStrategyAgainWaterMm = 100000,   // strategyagainwater=: 100 m of water, deeper than any level
	kHudsonMostWaterWatches = 4,   // waterwatch=: the most places its line gives
	kHudsonFewestWaterSoonEvery = 10,   // watersoon=: a measure at most every 10 frames (each copies the card's water off it)
	kHudsonMostWaterSoonEvery = 300,    // and at least every 300, the measure's own beat
	kHudsonMostWaterSoonFrames = 3000,  // for at most 3000 frames after an ask
	kHudsonMostShotPlaces = 4,          // shotplaces=: the most places a set of pictures is taken from
	kHudsonMostShots = 8,               // shotsfirst=, shotsagain=: the most moments each lists
	kHudsonMostShotSeconds = 600,       // and the latest, in seconds after its ask
	kHudsonMostWallRank = 1000,
	kHudsonWallDistance = 2000,        // how far from a wall he stands: two metres
	kHudsonSmallestWallSide = 500      // a polygon narrower or shorter than this, half a metre, is no wall to judge anything by
};

// How the world is drawn. As it is means the game's own start, whatever that is, so a run that compares anything should say.
enum HudsonLightingWord
{
	kHudsonLightingAsItIs,
	kHudsonLightingGouraud,
	kHudsonLightingPerPixel,
	kHudsonLightingNormals,
	kHudsonLightingRelief
};

// What shadows= says: leave them as they are, off or on
enum HudsonShadowsWord
{
	kHudsonShadowsAsTheyAre,
	kHudsonShadowsOff,
	kHudsonShadowsOn
};

// botfight=: which kind of NPC the host makes beside the joiner
enum
{
	kHudsonBotWeaponNone = 0,
	kHudsonBotWeaponBlades = 1,
	kHudsonBotWeaponPlasma = 2,
	kHudsonRateTestNone = 0,
	kHudsonRateTestFall = 1,
	kHudsonRateTestFlame = 2,
	kHudsonBotFightNone = 0,
	kHudsonBotFightAlien,
	kHudsonBotFightMarine,
	kHudsonBotFightPredator,
	kHudsonBotFightXenoborg,
	kHudsonBotFightQueen,
	kHudsonBotFightFacehugger,
	kHudsonBotFightSentry,
	kHudsonBotFightPlasma,    // a Predator with a plasma caster. "predator" alone has blades.
	kHudsonBotFightFlame      // a marine with a flamethrower. "marine" alone has a pulse rifle.
};

// net=: this run is one of two games on this machine, one hosting and one joining. tools/hudson/run-net-pair.ps1 runs both.
enum
{
	kHudsonNetNone = 0,
	kHudsonNetHost,
	kHudsonNetJoin
};

// access=: an access run stays at the menus and presses the Online access page's rows as a player does: Multiplayer's Online access row,
// then Request access (request), or the same and Check again after accesswait= (check). Each press
// is one fixed line in the log, and the page is pictured once the server's answer is on it. For the local rehearsal of beta.2's flow
// (2026-11-09). Added 2026-11-09 for the AvP port.
// (Modified 2026-12-03 for the AvP port, version 118: newid, Make a new identity and Yes, went with the identity file.)
enum
{
	kHudsonAccessNone = 0,
	kHudsonAccessRequest,
	kHudsonAccessCheck
};

// answer=: a net=host run doesn't let every joiner in by itself, as runs do. When a player asks, it opens its menu, as a host presses
// Esc, and after answerafter= seconds presses Let in (letin) or Say no (no), with a picture of the asking line, the check code and the
// rows just before. Added 2026-11-09 for the AvP port.
enum
{
	kHudsonAnswerNone = 0,
	kHudsonAnswerLetIn,
	kHudsonAnswerSayNo
};

// yespage=: an access run sees the yes page, as a player does the first time a way online would use servers.cfg's line. Hudson pictures it
// (server-yes.png) and presses "Yes, use this server" (yes) or "No, not now" (no). The yes holds for that run alone and is never kept
// anywhere (relay_list.h, HudsonTest_RelayListShowsTheYesPage). Without yespage=, a Hudson run's line needs no yes, as nobody is there to
// give it. Added 2026-11-10 for the AvP port, for a rehearsal of beta.2's screens.
enum
{
	kHudsonYesPageNone = 0,
	kHudsonYesPageYes,
	kHudsonYesPageNo
};

// hostrow=: a net=host run hosts as a player does, online (hostrow=online; athome went with the Host row, 2026-11-10):
// the Multiplayer page
// pictured (multiplayer.png), then Start game, the game's page (host-config.png), the species page (host-species.png) and its Start row. Online, a server that hasn't answered
// yet is waited for on that page as a player's is: "Asking the server..." (host-asking.png), then hosted, or after 30 s the words for no
// answer (host-gaveup.png), and the run stops there. Without hostrow=, a host hosts from the code, as before. Added 2026-11-10
// for the AvP port.
enum
{
	kHudsonHostRowNone = 0,
	kHudsonHostRowOnline
};

// hoston= and joinon=: the server a run hosts on, or joins a game on, named as servers.cfg names its line. Players choose their friends' server, and nothing is chosen for them. So a host through the rows (hostrow=online) must name its
// server, and nothing is ever chosen for it. hoston= waits, up to kHudsonMostHostOnSeconds, for that server to be on the Multiplayer page's
// Host on row (a server is there only once it has approved this copy), chooses it, and pictures the page. joinon= makes a Find games run
// (findgames=yes) press a game listed by that server, and no other. A plan's words are split at spaces, so a space in the name is written
// as _ (New_York for "New York"); the name is then compared with the line's own, letter for letter. So a name with an _ of its own can't be
// named, and no line is chosen by a guess. The name is 1 to kHudsonLongestServerName letters, digits, - and ., with single _ between them.
// Added 2026-11-11 for the AvP port, for a picture of a New York and a Frankfurt game.
int const kHudsonLongestServerName = 31;          // servers.cfg's own most (servers_cfg.h, kServersCfgNameLetters); menus.cpp checks they agree
int const kHudsonMostHostOnSeconds = 90;          // past the list's first visit to every line, at the menus' start

int const kHudsonDefaultAccessWaitSeconds = 70;   // past the list's one call a minute from one address
// The least accesswait= may be: just past the list's one call a minute
int const kHudsonLeastAccessWaitSeconds = 61;
// The most accesswait= may be, in seconds
int const kHudsonMostAccessWaitSeconds = 3600;
// How many seconds the host takes to answer a player asking to join, when answerafter= does not say
int const kHudsonDefaultAnswerAfterSeconds = 3;
int const kHudsonMostAnswerAfterSeconds = 15;     // well inside the 20 s a Hudson joiner waits for the host's word (menus.cpp)
int const kHudsonMostPageHoldSeconds = 10;        // pagehold=: well inside the joiner's 40 s for the host's word, and the list's 15 s patience

// What a hostile run does, beyond sending each bad message in turn.
// drain: this client uses up the other machine's blocks with messages, inside every limit.
// watch: the host of a drain, hold or flood run. It logs what's left, and in a drain its player is killed at the peak.
// hold: this client stops answering, so the host has to hold a queue for it.
// flood: this client sends as much as it's allowed, for the host to pass on to the one that stopped.
enum HudsonHostileKind
{
	kHudsonHostileRows = 0,
	kHudsonHostileDrain,
	kHudsonHostileWatch,
	kHudsonHostileHold,
	kHudsonHostileFlood
};

// What a run has been asked to do: every word read from the command line, with the numbers and flags each one sets
struct HudsonPlan
{
	char level[kHudsonLongestLevelName + 1];
	int frames;        // how many frames to run for. With a marine, the most it may take
	int seconds;       // the most it may take in real time, however many frames it's reached
	int rooms;         // how many rooms the marine stands in. 0 means there's no marine, and the level just runs
	int views;         // how many ways he looks in each room
	int navModules;    // how many new modules he walks to, instead of holding still. 0 means he doesn't walk. See hudson_nav.cpp
	char route[kHudsonLongestRouteName + 1];   // the name of a route for him to follow. Nothing means he goes wherever's new
	bool paceRun;      // he goes at the marine's combat speed, and not his walk
	bool mapGrid;      // map=grid: he finds his way with the 3D grid (hudson_grid.h), and not by feeling about with rays
	bool frameHoldOff; // a walk isn't held at 60 frames a second
	int holdFrames;    // how many frames he holds still for each view. One of the game's reports covers 300 frames and isn't lined up with a hold, so 600 is sure to have a whole one inside it
	int lighting;      // one of HudsonLightingWord
	int shadows;       // one of HudsonShadowsWord
	bool pictures;     // save a picture in the middle of each hold
	bool listStrategies;   // write every strategy in the level to the log
	char strategy[kHudsonLongestStrategyName + 1];   // the name of the strategy to stand in front of and ask to go on. Nothing means none
	int strategySeconds;   // how long to watch it for afterwards
	char strategyLook[kHudsonLongestStrategyName + 1];   // the name of the strategy to stand in front of instead. Nothing means the one being asked
	int strategyAgainSeconds;   // strategyagain=: ask the strategy a second time, at the latest this many seconds after the first. 0 means it is asked once
	int strategyAgainWaterMm;   // strategyagainwater=: ask it again sooner, once the first place of waterwatch= holds this much water, in mm. 0 means by the clock alone
	int waterWatches;           // waterwatch=: how many places the log gives the water of at each measure, up to kHudsonMostWaterWatches
	int waterWatchX[kHudsonMostWaterWatches], waterWatchZ[kHudsonMostWaterWatches];   // and those places, world mm
	int waterSoonEvery, waterSoonFrames;   // watersoon=: the measure asked every this many frames for this many after each ask. 0 means only the measure's own beat
	int shotPlaces;                        // shotplaces=: how many places the pictures are taken from, up to kHudsonMostShotPlaces
	int shotPlace[kHudsonMostShotPlaces][6];   // and each: where he stands (x, y, z) and the point he looks at (x, y, z), world mm
	int shotsFirst, shotFirstSeconds[kHudsonMostShots];   // shotsfirst=: the seconds after the first ask a set of pictures is taken
	int shotsAgain, shotAgainSeconds[kHudsonMostShots];   // shotsagain=: the seconds after the second ask (0: at its moment, before it is asked)
	char wall[kHudsonLongestWallName + 1];   // the name of the picture on the wall to stand in front of. Nothing means where the level starts him
	int wallRank;      // which wall showing it: 1 is the biggest
	char wallRoom[kHudsonLongestWallName + 1];   // only look in the room of this name. Nothing means every room
	int holdSeconds;      // holdseconds=: how long he holds still for each view in real seconds, for someone watching. 0 means hold= counts frames instead
	char tourFrom[kHudsonLongestWallName + 1];   // tourfrom=: the room a tour starts from, by name. Nothing means the room the player starts in
	bool steamFolderAllowed;   // steam=yes: this run may go in a folder that's otherwise refused. See HudsonPlan_FolderIsAllowed
	bool brightWorld;     // bright=yes: draw the whole world fully lit, the game's own way, so that a crack shows up against it. It needs vision=
	bool lampOn;          // the marine's shoulder lamp is on for the whole run, switched the way the key does. A run has it off unless it says lamp=on, and a run the lamp would spoil can't: see HudsonPlan_Read
	bool lampBlink;       // lamp=blink: it goes on and off every second and a half, so that a film shows the difference in the same view
	bool lampReal;        // lampkind=real: the lamp is a real light with real shadows, rather than the painted version. See shoulder_lamp.h
	bool lampWide;        // lampat=wide: the real lamp sits further from his eyes, where more of its shadows show
	int lampSizeHundredths; // lampsize=0.25 to 2: how big the lamp's spot is, as LAMPSPOTSIZE says it (a scale on the cone's size, 1 as built), in hundredths. 0 means as built
	double lampConeInside, lampConeOutside; // lampcone=IN,OUT: the lamp's cone, as LAMPCONE takes it (two cosines, inside then outside). 0 means as built. Added 2026-12-21 for the AvP port
	double lampHalfDistance; // lamphalf=MM: how far the lamp's light has fallen to half, in millimetres, as LAMPHALFDISTANCE takes it. 0 means as built. Added 2026-12-21 for the AvP port
	double lampRange; // lamprange=MM: how far the lamp reaches, in millimetres, as LAMPRANGE takes it. 0 means as built. Added 2026-12-21 for the AvP port
	double lampAuto; // lampauto=M: LAMPAUTOBYRANGE's knob, in metres. 0 means off. Added 2026-12-21 for the AvP port
	bool playAsAlien;     // species=alien: a meets=yes run plays as an Alien, for comparing with a campaign's level
	bool levelFilms;      // levelfilms=yes: a level's own films play, which a run otherwise skips, to prove a network game stays up under one
	int filmSkipSeconds;  // filmskip=: a film stops this many seconds in, as if a key had been pressed. Needs levelfilms=yes
	int dieAtSeconds;     // dieat=: he dies this many seconds in, once in the run, and three seconds later "presses a key", for trying what dying does
	int sayAtSeconds;     // say=: with net=host, the host sends the other player one chat line this many seconds after the smoke test, once in the
	                      // run, 1 to 600 (added 2026-12-03, for the two-player test). 0: nothing is said
	int saveAtSeconds;    // save=: this many seconds in, once in the run, the game is saved as the console's QUICKSAVE saves it (1 to 3600), for trying
	                      // what saving writes on the real game (for #294's round of runs). 0: nothing is saved
	int loadAtSeconds;    // loadat=: this many seconds in, once in the run, the save save= made is loaded as the console's QUICKLOAD loads it (after
	                      // save='s time, up to 3600), for trying a save's round trip, a custom map's included (AvP #419; added 2026-12-08 for the
	                      // AvP port). 0: nothing is loaded
	bool loadAtStart;     // loadatstart=yes: at the run's first frame, the save an EARLIER run made (in the first slot, put there by run-hudson's -LoadSaveFile) is loaded as the menu's Load
	                      // loads it (hudson.cpp, LoadIfItIsTime; added 2026-12-29 for the AvP port, so a run can show what a load made from a fresh start brings back). Single player only; it
	                      // can't go with save=, loadat=, saveafterload= or restartat=. false: no load at the start
	int saveAfterLoadSeconds; // saveafterload=: this many seconds after loadat='s load has ended, once in the run, a second save, into the second slot (a file of its
	                      // own, never over save='s), so the state a load made can be read (1 to 3600; needs loadat=; added 2026-12-22 for the AvP port, saves
	                      // everywhere). 0: no second save
	int restartAtSeconds; // restartat=: this many seconds in (1 to 3600), once in the run, the level starts again as the in-game menu's Restart Level
	                      // starts it (hudson.cpp, RestartIfItIsTime; added 2026-12-18 for the AvP port, AvP #468). Single player only. 0: no restart
	int crouchAtSeconds;  // crouchat=: from this many seconds after his first frame he holds crouch and stays crouched (1 to 600), as a player holding
	                      // the key, for a look at what a crouched marine's eye sees (the look under AvPx's water). 0: he never crouches by it.
	                      // Added 2026-12-05 for the AvP port
	int visionMode;       // visionmode=: the game's vision mode put on at a frame (visionat=), as a number: 1 normal, 2 alien sense, 3 the marine's image intensifier, 4 the predator's
	                      // thermal (heat), 5 the predator's see-aliens (electrical), 6 the predator's see-predator-tech. 0: none is asked, and the run's own stays. It puts the mode on
	                      // as the game's change would, for a run to compare how each is drawn, with no key. Added 2026-12-15 for the AvP port
	int visionAtFrame;    // visionat=: the frame visionmode= puts its mode on (1 to 100000). 0: 150
	int walkLookSeconds;  // walklook=: once he's at walkto=, he looks this many seconds before the run ends (6 to 600), so what he sees there (a
	                      // crouched eye at the water's line, crouchat=) can be watched for longer. 0: 6 seconds, as before. Needs walkfrom= and
	                      // walkto=. Added 2026-12-05 for the AvP port
	int walkBurst;        // walkburst=N: a row of N pictures, one every 200 ms by the game's clock from the moment he gets to walkto=, named walk-b01.png and on (1 to 30, so at most 6 s of them),
	                      // for the look at something that takes a second (a drop of snow). Needs walkfrom=, walkto= and record=pictures; stands in for the two pictures at 2 and 5 seconds. 0: the two, as before
	bool walkMark;        // walkmark=yes: once, 2 seconds after he gets to walkto=, the tester's mark key (F2) is pressed for him, so a run can try the mark and its picture. Needs walkfrom= and walkto=
	int walkBurstStepMs;  // walkburststep=: the milliseconds between walkburst='s pictures (50 to 1000). 0: 200
	int walkDwellSeconds; // walkdwell=N: the walk's first picture is taken N whole seconds after he gets to walkto=, not when he gets there (0 to 600); the later pictures of walkburst=
	                      // follow from that first one as they do from the moment he gets there. 0, or no word: the pictures are taken as before. Needs walkfrom=, walkto= and record=pictures
	                      // when it is more than 0
	bool walkDwellSaid;   // walkdwell= was said (so saying it twice is refused, even when the first said 0)
	int walkWaitSeconds;  // walkwait=N: the walk starts N whole seconds after the level starts, not 3 (0 to 600), so he walks through water that has had time to stand. Needs walkfrom= and walkto=
	bool walkWaitSaid;    // walkwait= was said (so saying it twice is refused, even when the first said 0)
	int difficulty;       // difficulty=: the game's number for it. Medium unless asked.
	bool windowOnMainScreen; // screen=main: the window stays on the main screen. Otherwise, or with screen=second, it goes on the first screen that isn't the main one, if there is one
	bool windowAway;      // screen=away: the window goes past every screen, so nobody sees it; pictures and films still record, as they read
	                      // what the card drew, not the screen (Hudson_PlaceTheWindow). It sets vsyncOff too: on no screen there's none to
	                      // wait for, and waiting halves the frames. Added 2026-12-05 for the AvP port
	int windowSlot;       // windowslot=: which part of that screen this game's window has, when several run together, counted from 0
	int windowsTogether;  // windowsof=: how many games share that screen, from 1 to 4. Unless a run asks, 1
	int windowBig;        // windowbig=: with two windows, the number of the one that has the big part of the screen, the left three quarters. Unless a run asks, -1, and they share it half and half
	bool meets;           // meets=yes: the log says what the player meets when the level starts, in lines made for comparing runs
	int meetsAgainSeconds; // meetsagain=: with meets=yes, where he is and his room are said again this many seconds after the first frame's reading, once in the run, to see that he stands where the level put him down (a start in the air or over nothing reads differently). 0 means not asked
	char siegeRoom[kHudsonLongestWallName + 1]; // siege=: after the smoke test both players go to the room of this name, armed and unable to die, and the host keeps enemies coming. Nothing means none
	char siegeFar[kHudsonLongestWallName + 1];  // siegefar=: the room a siege's xenoborgs are made in, further off, so that they have time to wake. Nothing means where the others come from
	char customMap[kCustomMapNameMost + 1]; // custommap=: a custom map made for single player, played instead of level=, which still says who plays. Nothing means none
	bool mapStartsAny;    // mapstarts=any, with custommap= and the game's -dev word: the map may be one with multiplayer starts, which the single-player list leaves out (custom_maps.h, A TEST RUN'S MAP WITH MULTIPLAYER STARTS). The run plays it in single player
	bool menuReadAll;     // menuread=all, with custommap=: the Custom maps page reads every map it lists (its size and sum, its picture), each said in the run's lines
	int levelStartSeconds; // levelstart=: the run ends, kHudsonExitNeverInLevel, if the level's first frame hasn't come within this many seconds, 10 to 600. 0: no such limit
	char siegeFrom[kHudsonLongestWallName + 1]; // siegefrom=: the room a siege's enemies are made in, with _ for a space in its name. Nothing means the far side of siegeRoom
	char remoteRelay[kHudsonLongestRelayAddress + 1]; // remoterelay=: the one relay beyond this machine a run with net= may use, by its address, as its server's servers.cfg line gives it (server #14's run through a relay on another machine, 2026-11-09; an address since 2026-11-10, #175). Nothing means none: this machine only
	bool lookAllTheTime;  // look=yes or look=no: after the smoke test, a player the fight isn't aiming goes on looking at the nearest of what's being fought, or else at the other player. Unless a run asks, a fight or a kill on the campaign does
	bool listPlaceAsked;  // listplace= was given
	int listPlace;        // listplace=: a skirmish on this place of the co-op level list, started the way the level row does it
	bool playAsPredator;  // species=predator: a gun= run plays as a Predator, for trying the staff. Nothing else can ask for it.
	bool play;            // play=yes: he plays the level on foot, as a player would. See hudson_play.h
	bool gunAlien;        // gunalien=yes: a gun= run makes an alien in front of him before the throws and shots that it times, for them to hit
	bool noFriendlyFire;  // friendlyfire=off: the host of a net= run with coop=yes turns friendly fire off, as its menu row would
	bool stock;           // stock=yes: every flag of stock_flags.h off before any level starts (FLOORISLAVA, NEWDYNAMICCOLLISIONS, FARLOCS4THCORNER, PHEROMONEDOOR, NEARWAKE): 1999's aliens
	bool floorIsLavaOff;  // floorislava=off: the run types the console's FLOORISLAVA OFF before any level starts, for 1999's aliens
	int framesPerSecond;  // fps=: a run goes no faster than this many frames a second. Unless it asks, that's kHudsonDefaultFramesPerSecond. 0, from fps=uncapped, is as fast as it can.
	int killKind;         // killkind=: this run kills the level's own NPC of this kind, the one placed nearest killat=, from kHudsonBotFight.... 0 for none
	int killX, killY, killZ; // killat=x,y,z: where the level file places it
	bool killAtSaid;
	bool killerIsHost;    // killer=host or killer=join: which machine kills it
	bool killerIsNobody;  // killer=nobody: the same, but nobody fires, to watch it fight
	bool killerSaid;
	bool noNetPictures;   // pictures=no: a pair run takes none of its own pictures. Each stalls a frame for most of a second, so this is how to see what's left without them
	bool botSingle;       // botsingle=yes: the same fight in plain single player, as the thing to compare the network's with
	bool vsyncOff;        // vsync=off: this run doesn't wait for the screen, even sharing the machine. The screen's refresh would set the rate when a run is measuring what the rate changes.
	int rateTest;         // ratetest=: fall or flame, from kHudsonRateTest. What a fall or a flamethrower does at this frame rate, to choose the game's frame cap.
	int deathWay;         // deathway=: every NPC dies this way, the number on its list in deaths.cpp, so that one way can be looked at on both machines. -1 if not asked.
	bool ghostLog;        // ghostlog=yes: every machine logs each NPC it runs or has a ghost of. tools/hudson/ghost-compare.js lines up the two logs.
	bool botOwn;          // botown=yes: a bot fight brings the level's own NPC of that kind to the joiner, and makes none.
	int botWeapon;        // botweapon=: blades or plasma, from kHudsonBotWeapon. Both players in a fight with botstay=yes fight it with that Predator's weapon. 0 is whatever they hold, and only the joiner fights.
	bool botStay;         // botstay=yes: the host stays beside the joiner in a bot fight, instead of going to the far end of the level
	int botFight;         // botfight=: which kind the host makes beside the joiner, from kHudsonBotFight..., or 0 for none
	int classSlider;      // class=: a gun= run starts as a skirmish, as this marine class, by its place on the menu's slider. 0 if not asked.
	bool gunMarine;       // gunmarine=yes: a gun= run stands a marine holding that gun in front of him, for pictures of what other players see
	int gunSlot;          // gun=: the slot of a marine's gun to try, from 1 to 14, or 15 to try each in turn. 0 means no gun is tried. See hudson.cpp
	int playGunSlot;      // playgun=: with play=yes, the slot of the gun he's given and holds, from 1 to 14. 0 leaves him what the level gives him
	int playStepSeconds;  // stepseconds=: with play=yes, how long one step may take before he's moved to it, a logged cheat: 10 to 600. 0 is the usual 180
	bool flareEachHold;   // flare=yes: he throws a flare as each hold starts, for seeing what a flare's light does. See hudson.cpp
	bool cloakedPredator; // cloak=yes: a cloaked Predator is made in front of him as each hold starts, for a picture of one. See hudson.cpp
	int plotFilm;         // plotfilm=: the number of a plot message the first hold fires, so the level's film screen plays its film: 1 to 999. 0 means none is fired. See hudson.cpp
	bool playFlares;      // flares=yes: with play=yes, he throws a flare at an alien he sees coming within 8 m (hudson_play.h)
	bool playAimNearest;  // aimnearest=yes: with play=yes, his view and gun on the nearest alien, never firing (hudson_play.h)
	bool playHoldGround;  // holdground=yes: with play=yes, an alien close ahead on his way and he stands or backs off (hudson_play.h, the snowplow)
	bool playDoorWalls;   // doorwalls=yes: with play=yes, a shut door is a wall on his grid till it opens, and a prop he breaks gets him a new grid (hudson_play.h)
	int rearGuard;        // rearguard=MM: with play=yes, he sprints his way, and with an alien within MM (1000 to 20000) turns 3x as fast to the nearest on a ceiling,
	                      //   then a wall, then the floor, running his way backwards; shootwithin= then fires at that one (hudson_play.h)
	bool playStatus;      // status=on: with play=yes, one line on the screen: his step, its kind and target, and what he's doing (hudson_play.h)
	bool filmClockOff;    // filmclock=off: no machine clock stamped in the film's corner (it's for join-films; the public films)
	bool playRibbonOff;   // ribbon=off: with play=yes, his route isn't drawn on the floor (the public films)
	bool playCrouchAnywhere;  // crouchanywhere=yes: with play=yes, his grid has a place wherever a crouched marine fits (hudson_grid.h, shft21)
	int shootWithin;      // shootwithin=MM: with play=yes, he fires at the nearest alien once one has been nearer than this (1000 to 20000) for shootdelay= (hudson_play.h;
	int shootDelay;       // shootdelay=MS: how long he waits before firing, 0 to 5000. 0: he holds his fire as before
	bool shootDelayAsked;
	int dieRoll;          // dieroll=N: the game's own QUANTUM_ROLL (QuantumObjectDieRollOveride) before the level loads, 0 to 65535: every alternate place N mod its count
	bool dieRollAsked;    //   (the same layout on every A/B and full run). Without it, the game's own random roll
	int watchMost;        // watchmost=S: with lanes=watch, his play is watched for at most S s of game time, 60 to 7200, not 3 minutes (the full-level run). 0: 3 minutes
	bool viewNormals;     // normals=yes: the normals view, each polygon coloured by its facing at full brightness (avpx/renderer/shared/debug_view.h; render only)
	bool viewNormalColours; // normalcolours=yes: each polygon coloured by its facing at full brightness (avpx/renderer/shared/debug_view.h; render only)
	bool viewWireframe;   // wireframe=yes: everything drawn as lines, Rebellion's own WIREFRAMEMODE 3 (avpx/renderer/shared/debug_view.h; render only)
	bool asPlayer;        // asplayer=yes: a run that plays as a PLAYER'S GAME after its start: winmain.cpp puts DevMode to 0 once the start's -dev words are read, so no developer
	                      // key, view, console command or -dev-only path is reachable, but the two that read -dev from the command line itself, -windowed's window and
	                      // -secondcopy's save folder (winmain.cpp), which the log names when said. The driver's gate (-dev and -hudson, HudsonPlan_IsAskedFor) is not touched. It grants nothing,
	                      // and it takes none of the driver's debug views (normals=, normalcolours=, wireframe=): a player has none. What the start set from -dev keeps
	                      // what it set and is named in the log: the launch words, and RelayAuto and OnlinePlay, which read -dev with the command line (winmain.cpp) and so
	                      // keep a dev network word (-relayhost, -relayjoin, -syncline) for the whole run
	bool devKeyTry;       // devkeytry=yes: three seconds into the level the driver presses F7 once, the tag's key, a developer key (d3d_render.cpp DevKeysCanAct), so the log
	                      // says whether the developer keys act ("tag: shown on the top right (F7)") or not: with asplayer=yes, the proof that a player's game has them off
	int supply;           // supply=N: with lanes=watch play=yes, the probe makes N aliens (1 to 8) at supplyat=, one every supplyEvery seconds; the level's own are kept still
	int supplyAtX, supplyAtY, supplyAtZ;
	int supplyEvery;      // supplyevery=: seconds between them, 1 to 120; 10 when not said
	bool supplyAhead;     // supplyat=ahead: made in rooms by his way 15 to 40 m along it, the room list moving with him (hudson_supply.h)
	bool supplyAround;    // supplyat=around: made around him as he moves, each in a room he can't see 15 to 25 m from him, while fewer than supply= are alive
	bool supplyGate;      // supplygate=ceiling: the supply's next alien only once the last one made has been on a ceiling, or is dead (hudson_lanes.h)
	char supplyOpenSky[512];   // supplyopensky=room,room,...: the open-sky rooms, where the supply gate times out at 30 s (hudson_supply.h)
	char supplyIn[512];   // supplyin=room,room,...: made only in these rooms (the corridors of his route), out of his sight, on his level (hudson_supply.h)
	bool recordVideo;     // a film of what's drawn, in the run's folder. See hudson_video.h. machine=shared has one unless it says film=no or record=numbers. Nothing else can, because reading frames back slows them
	bool filmMenus;       // film=menus: the film starts at the first frame drawn, the menus' too, not at the level's, and is cut into clips, one for each picture of the menus (hudson.cpp,
	                      // TakeVideoFrame). It needs a run with a film. Added 2026-11-10 for the AvP port, for showcase films
	int pageHoldSeconds;  // pagehold=: with film=menus, each page the menus picture is held this many seconds first, 1 to 10, so the film shows it. 0 for none
	bool breakVideo;      // break=video: the encoder fails for real part way, to prove that a run survives it. It needs a run with a film
	bool breakPrisms;     // break=prisms: don't send the shadow prisms to the card, so that vision=check can be seen to notice. It needs vision=
	bool vision;          // vision=check: read the frame's pictures once a view, and say what's missing. See hudson_vision.h
	int width;            // how big the picture is. size= says, from a short list
	int height;
	bool sizeAsked;       // size= said so. A size nobody asked for gives way if it doesn't fit the screen, and one somebody asked for is refused
	bool showWindow;      // show=yes: the window opens as a normal game's does, in front, for someone watching or recording. It needs machine=shared
	bool machineShared;   // machine=shared: someone may use the machine during the run, so its timings mean nothing
	bool hostile;         // hostile=yes: a net= run sends each bad message in turn, to see it refused
	int hostileKind;      // hostile= can also be drain, watch, hold or flood: see HudsonHostileKind
	bool coopWalk;        // coopwalk=yes: each level's chain file is walked on both machines
	bool coop;            // coop=yes: a net= run plays the campaign its level is on
	int coopEndSeconds;   // coopend=: on the host, each level's end is reached this long after it starts
	int netMode;          // net=host or net=join: one of two games on this machine, talking over its own address, 127.0.0.1, and open to nothing else. It needs machine=shared and a multiplayer level, and it can't go with anything that needs a game to itself
	bool compareRelief;   // draw each view every way in the list below, with a picture of each
	bool combatAlien;     // run the world, and make an alien in front of him to fight
	int combatAliens;     // aliens=: how many to make, one after another. 1 unless it says
	bool watchAlien;      // watch=alien: in a fight, the camera follows the alien from the side, and the log says where it goes once a second. See "WATCHING AN ALIEN" in hudson.cpp
	int watchEveryMs;     // every=0.1 to 10 seconds: with together=, the others come one at a time this long apart, as a level's generator sends them. 0 is all at once
	int watchTogether;    // together=2 to 8: a watched fight has this many aliens at once, made a few metres apart round the first, each with its own line once a second. 0 or 1 is one
	bool watchFromEyes;   // watchfrom=eyes: in a watched fight, the camera stays at his own eyes, as a player would see the alien come. watchfrom=side is the camera beside the alien, as without it
	int lookSunSeconds;   // looksun=: he looks at the sun and follows it by day for this many seconds, 1 to 1800, before the run ends: at the end of a walk, or with no walk from where the level starts him. 0: he looks at lookat= for six
	bool lookSystemPair;  // looksystem=pair (added 2026-12-08 for the AvP port): looksun= follows the middle the level's star system's two stars go round, not the sun ("All tests for binaries must face the gravity midpoint")
	bool still;           // still=yes: on a walk, or a look at the sun with no walk (looksun= alone), the level's own aliens and other creatures are kept still, so a look at the level isn't cut short by one of them killing him
	bool holdFire;        // holdfire=yes: in a watched fight, he never fires, so that the alien gets to him
	bool alienAtSaid;     // alienat=x,y,z: the alien is made 300 mm above this place, instead of somewhere in sight of him
	int alienAtX, alienAtY, alienAtZ;
	int alienAtPlaces;    // alienat= can name up to kHudsonMostTogether places with / between them: the first is the watched alien's, the rest together='s, in order
	int alienAtMore[kHudsonMostTogether - 1][3];
	bool standAtSaid;     // standat=x,y,z: he stands here, instead of where the level starts the player
	int standAtX, standAtY, standAtZ;
	bool alienOnCeiling;  // alienon=ceiling: with lanes=yes, the alien is made hanging from the ceiling at alienat=, its own gravity up, for a run of the lane alone. alienon=floor is the default. Added 2026-11-19
	bool lanes;           // lanes=yes: the lane probe (hudson_lanes.h): the player stands still at standat=, one alien is made at alienat=, 1999's aliens, and hudson-lanes.txt has a line a frame of the alien's route and whether it stays on the ceiling. Added 2026-11-19
	bool lanesWatch;      // lanes=watch: the lane probe on the level as he plays it: the player stands still at standat=, nothing is kept still and no alien is made, and hudson-lanes.txt has a line a frame for every near alien (what it read and why its gravity is as it is). Added 2026-11-20
	char follow[kHudsonLongestStrategyName + 1];   // follow=: the name of one thing in the level, often an NPC, whose place and state the log says once a second. Nothing means none. For #126's floating facehugger
	bool walkSaid;        // walkfrom=x,y,z and walkto=x,y,z: he's put at walkfrom= and walks to walkto= as a player does, with the forward key. With dieat=, only once the level has started again. See "A WALK" in hudson.cpp
	int walkFromX, walkFromY, walkFromZ;
	int walkToX, walkToY, walkToZ;
	bool lookAtSaid;      // lookat=x,y,z: once he's at walkto=, he looks at this place, and with record=pictures a picture is taken 2 and 5 seconds later
	int lookAtX, lookAtY, lookAtZ;
	bool holdSaid;        // holdat=x,y,z: A HOLD, a walk that never walks. He's put at holdat= as a walk puts him at walkfrom= (walkFrom and walkTo are both that place, so walkSaid is
	                      // true and every rule of a walk is the hold's), and held there: no move is asked and his speed is taken off every frame. What a walk does once he's
	                      // there is done (lookat=, walklook=, still=, walkwait=, the pictures). Any species (species=alien or predator). Added 2026-12-29 for the AvP port, for
	                      // the cases a unit row alone held until then (an eye just under a ceiling's back). See "A HOLD" in hudson.cpp
	bool holdOnCeiling;   // holdon=ceiling: an alien held on the ceiling over holdat=: its gravity turned to the ceiling and its crouch held, which is the game's own way an alien
	                      // player keeps to a wall or a ceiling (pmove.cpp: crouched and not standing up, standard gravity off). Needs holdat= and species=alien
	int accessPress;      // access=: from kHudsonAccess...: an access run stays at the menus and presses the Online access page's rows. 0 for none
	int accessWaitSeconds; // accesswait=: with access=check, the seconds from the request to Check again, 61 to 3600. Unless asked, 70
	int answerPress;      // answer=: from kHudsonAnswer...: a net=host run answers a player asking to join with that row. 0 for none: every joiner is let in, as before
	int answerAfterSeconds; // answerafter=: the seconds the host's answer rows are up before the press, 1 to 15. Unless asked, 3
	bool findGames;       // findgames=yes: a net=join run through the relay joins as a player does: Find Games, then the list's game's row, with pictures of the joining page asking (its check code) and let in. Otherwise the list's game is joined from the code, as before
	bool menuPictures;    // menus=pictures: a run that stays at the menus, pictures five pages (main, Multiplayer, Online access, Options, Load Game) and the intro's copyright screen and logo, and ends, pressing nothing that sends. For seeing how the menus are drawn at a screen size (menu_shape.h). Added 2026-11-10 for the AvP port
	int yesPage;          // yespage=: from kHudsonYesPage...: an access run sees the yes page and presses that row. 0 for none: the line needs no yes, as before (added 2026-11-10)
	int hostRow;          // hostrow=: from kHudsonHostRow...: a net=host run hosts through the Multiplayer page's Host row, as a player does. 0 for none: it hosts from the code, as before (added 2026-11-10)
	char hostOn[kHudsonLongestServerName + 1];   // hoston=: the server's name, each _ turned back into a space; "" for none (added 2026-11-11)
	char joinOn[kHudsonLongestServerName + 1];   // joinon=: the same, for the game a Find games run presses; "" for any (added 2026-11-11)
};

// One way of drawing a view, in a run with compare=relief. Each says everything about itself, so that none depends on the one before.
struct HudsonCompareCase
{
	const char *name;     // this goes in the picture's file name
	int lighting;         // one of HudsonLightingWord
	bool heightFlipped;   // what the RELIEFFLIP command changes
	bool tiltFlipped;     // what the TILTFLIP command changes
	bool noDepth;         // what RELIEFDEPTH 0 does. Otherwise it's the depth the game starts with
};

// How many cases the compare run goes through
int HudsonPlan_CompareCaseCount();
// One case of the compare run, by its number; a number past the end gives the last
const HudsonCompareCase &HudsonPlan_CompareCase(int number);

// Where to stand to look at a polygon, and how good a wall it is.
struct HudsonWallSpot
{
	double wide, tall;        // how wide the polygon is along the wall, and how tall
	double size;              // how big it is: one of those times the other
	int x, y, z;              // where to stand: straight out from its middle, at its middle's height
	int towardsX, towardsZ;   // from there, the way to the wall, kHudsonViewDistance long
};

// Is this polygon a wall to stand in front of, and if so, where? corners holds x, y and z for each corner, in the world's numbers. The face numbers are the way it faces, of any length: the side it can be seen from.
// It's not one if it leans more than 30 degrees, because then it's more a floor or a ceiling, or if it's too small to judge anything by.
bool HudsonPlan_WallSpot(const int (*corners)[3], int count, double faceX, double faceY, double faceZ, HudsonWallSpot *spot);

// Is this level's strategy called word? In capitals or not, and a _ in the word also stands for a space, because a word on the
// command line can't hold one.
bool HudsonPlan_NameMatches(const char *levelName, const char *word);

// Is this the picture called word? Only the last part of the path counts, without its ending, in capitals or not, so hive01 is graphics/Envrnmts/Derelict/Hive01.RIM.
bool HudsonPlan_PictureIsNamed(const char *path, const char *word);

// In front of a wall, where each view looks from, and which way. The first looks straight at it. The second is turned, to see it on the slant, where a depth map should shift more. The third looks straight at it again
// from a step along the wall, because a depth map that's right holds still against the wall when the camera moves, and one that's wrong slides. The rest are the same again the other way round, and then further.
int HudsonPlan_WallViewDegrees(int view);
// How far along the wall, in millimetres, this wall view is from where he first stood
int HudsonPlan_WallViewStep(int view);
// Which way this wall view looks, as a distance along the world's two level directions, turned from the direction to the wall
void HudsonPlan_WallViewDirection(int view, int towardsX, int towardsZ, int *x, int *z);

// How far that view's step is from where he first stood, along the world's two level directions. It's square to the way to the wall, so he stays the same distance from it.
void HudsonPlan_WallViewPlace(int view, int towardsX, int towardsZ, int *x, int *z);

// How much of the wall one whole picture covers, along one direction: how far the wall goes, over how much of the picture it shows. 0 if it shows none.
double HudsonPlan_OnePictureCovers(double wallLength, double pictureCoordinatesRange, double pictureSize);

// Is a run being asked for? It needs both words, each on its own. Without them, none of this exists.
bool HudsonPlan_IsAskedFor(const char *commandLine);

// #198, a clean early stop (added 2026-11-10 for the AvP port). A file of this name in the run's own folder
// (HudsonRun\My Games\Aliens versus Predator, or the second copy's) asks the run to end, as if it had reached its time: so its result is
// written and its film finished, which closing the window doesn't promise. tools\hudson\stop-run.ps1 makes it.
static const char *const kHudsonStopFileName = "hudson-stop";

// Whether a hudson-stop file ends the run. It has to be there, a plain file (never a folder, and never a link, which could be anyone's
// file), and written after the run started (in the same units as runStartedAt), so one left from an earlier run can't end this one at
// once. Only that it's there counts, never what's in it, so nothing in it is ever read.
bool HudsonPlan_StopFileCounts(bool there, bool isFolder, bool isLink, long long writtenAt, long long runStartedAt);

// Reads what comes after -hudson, up to the next word starting with a dash. Gives back 0 if it's all good, or one of the reasons below.
const char *HudsonPlan_Read(const char *commandLine, HudsonPlan *plan);

// How long after the level starts a walk may start, in milliseconds: walkwait= seconds when it was said, else kHudsonWalkWaitMs. hudson.cpp WalkHim reads its time here
int HudsonPlan_WalkStartsAfterMs(const HudsonPlan *plan);

// Why a plan was refused.
extern const char *const kHudsonRefusedNotNameAndValue;
// The words a run is refused with: "botfight= is alien, marine, flame, predator, plasma, xenoborg, queen, facehugger or sentry"
extern const char *const kHudsonRefusedBotFightUnknown;
// The words a run is refused with: "fps= is a number from 10 to 1000, or uncapped"
extern const char *const kHudsonRefusedFramesPerSecond;
// The words a run is refused with: "killkind= (marine, predator, xenoborg or queen), killat=x,y,z and killer= (host or join) go together, on a net= run with coop=yes"
extern const char *const kHudsonRefusedKillWords;
// The words a run is refused with: "pictures= can only be no, and only on a net= run"
extern const char *const kHudsonRefusedPicturesWord;
// The words a run is refused with: "ratetest= can only be fall or flame"
extern const char *const kHudsonRefusedRateTest;
// The words a run is refused with: "access= can only be request or check"
extern const char *const kHudsonRefusedAccessWord;
// The words a run is refused with: "access= stays at the menus to press the Online access page, so it can't be a net= run"
extern const char *const kHudsonRefusedAccessWithNet;
// The words a run is refused with: "accesswait= is a number of seconds"
extern const char *const kHudsonRefusedAccessWaitNotANumber;
// The words a run is refused with: "accesswait= is from 61 seconds, past the list's minute between calls, to 3600"
extern const char *const kHudsonRefusedAccessWaitOutOfRange;
// The words a run is refused with: "accesswait= says when Check again is pressed, so it needs access=check"
extern const char *const kHudsonRefusedAccessWaitWithoutCheck;
// The words a run is refused with: "menus= can only be pictures"
extern const char *const kHudsonRefusedMenusWord;
// The words a run is refused with: "menus=pictures stays at the menus and pictures them, so it can't be a net= or an access= run"
extern const char *const kHudsonRefusedMenusWithOthers;
// The words a run is refused with: "answer= can only be letin or no"
extern const char *const kHudsonRefusedAnswerWord;
// The words a run is refused with: "answer= is the host's answer to a player asking to join, so it needs net=host"
extern const char *const kHudsonRefusedAnswerWithoutHost;
// The words a run is refused with: "answerafter= is a number of seconds"
extern const char *const kHudsonRefusedAnswerAfterNotANumber;
// The words a run is refused with: "answerafter= is from 1 to 15 seconds, well inside the joiner's 20 s wait"
extern const char *const kHudsonRefusedAnswerAfterOutOfRange;
// The words a run is refused with: "answerafter= says when the host answers, so it needs answer="
extern const char *const kHudsonRefusedAnswerAfterWithoutAnswer;
// The words a run is refused with: "answer= presses the host's rows when a player asks to join, and -relayhost lets every joiner in without asking, so they'd never come: start the host with -askjoiners"
extern const char *const kHudsonRefusedAnswerWithRelayHost;
// The words a run is refused with: "findgames= can only be yes"
extern const char *const kHudsonRefusedFindGamesWord;
// The words a run is refused with: "findgames= is a joiner's way in, through Find Games, so it needs net=join"
extern const char *const kHudsonRefusedFindGamesWithoutJoin;
// The words a run is refused with: "yespage= can only be yes or no"
extern const char *const kHudsonRefusedYesPageWord;
// The words a run is refused with: "yespage= is the yes page an access run's first press opens, so it needs access=request or access=check"
extern const char *const kHudsonRefusedYesPageWithoutAccess;
// The words a run is refused with: "hostrow= can only be online: beta.2 hosts online only, through a server's relay"
extern const char *const kHudsonRefusedHostRowWord;
// The words a run is refused with: "hostrow= is a host's way in, through the Multiplayer page's Host row, so it needs net=host"
extern const char *const kHudsonRefusedHostRowWithoutHost;
// The words a run is refused with: "hostrow= hosts through the Multiplayer page's rows, and -relayhost or -askjoiners host by themselves as the menus start, so the rows would never be pressed"
extern const char *const kHudsonRefusedHostRowWithRelayAuto;
// The words a run is refused with: "hostrow= presses Start game, a deathmatch's way in, so it can't be a coop=yes run"
extern const char *const kHudsonRefusedHostRowWithCoop;
// The words a run is refused with: "hostrow=online needs hoston=, the server to choose on the Host on row: nothing is chosen for a player, so a run names its own"
extern const char *const kHudsonRefusedHostRowWithoutHostOn;
// The words a run is refused with: "hoston= is a servers.cfg line's name: 1 to 31 letters, digits, - and ., with a single _ for each space between them"
extern const char *const kHudsonRefusedHostOnName;
// The words a run is refused with: "hoston= chooses on the Multiplayer page's Host on row, which only hostrow=online goes through, so it needs hostrow=online"
extern const char *const kHudsonRefusedHostOnWithoutHostRow;
// The words a run is refused with: "joinon= is a servers.cfg line's name: 1 to 31 letters, digits, - and ., with a single _ for each space between them"
extern const char *const kHudsonRefusedJoinOnName;
// The words a run is refused with: "joinon= chooses among Find games' games, so it needs findgames=yes"
extern const char *const kHudsonRefusedJoinOnWithoutFindGames;
// The words a run is refused with: "botweapon= can only be blades or plasma"
extern const char *const kHudsonRefusedBotWeapon;
// The words a run is refused with: "deathway= has to be a number from 0 to 99"
extern const char *const kHudsonRefusedDeathWay;
// The words a run is refused with: "vsync= can only be off"
extern const char *const kHudsonRefusedVsync;

// When is the frame after this one due, given when this one was due and what the clock says now? It counts from when this frame was due, not from when it really went. A short sleep and the screen's own refresh can both make a frame late, and if each frame counted from when it really went, every late frame would be lost for good: a run asked for 60 on a 240 Hz screen comes out near 48. Counting this way, the next frame makes up for a late one, and the average holds. Very late is different, like a level loading: making that up would be a burst of frames as fast as they can go, so the count starts again from now.
inline long long HudsonNextFrameDue(long long thisFrameWasDue, long long now, long long ticksEachFrame)
{
	long long const next = thisFrameWasDue + ticksEachFrame;

	return now - next > ticksEachFrame ? now : next;
}
// The words a run is refused with: "botfight= is for a net= run with coop=yes"
extern const char *const kHudsonRefusedBotFightWithoutCoop;
// The words a run is refused with: "friendlyfire= can only be off"
extern const char *const kHudsonRefusedFriendlyFireNotOff;
// The words a run is refused with: "friendlyfire= is for a net= run with coop=yes"
extern const char *const kHudsonRefusedFriendlyFireWithoutCoop;
// The words a run is refused with: "stock= can only be yes: without it, every flag is on, as for every player"
extern const char *const kHudsonRefusedStockNotYes;
// The words a run is refused with: "floorislava= can only be off: without it, the alien ways are on, as for every player"
extern const char *const kHudsonRefusedFloorIsLavaNotOff;
// The words a run is refused with: "lanes= is yes (one alien made for the player standing still) or watch (the level as he plays it)"
extern const char *const kHudsonRefusedLanesNotYes;
// The words a run is refused with: "lanes=yes needs one alienat= place for its alien and a standat= place for the player"
extern const char *const kHudsonRefusedLanesNeedsPlaces;
// The words a run is refused with: "a lane probe (lanes=yes or watch) is the player standing still while aliens come for him: it can't go with rooms=, combat=, watch=, holdfire=, watchfrom=, together=, play= (lanes=yes; lanes=watch takes it: he plays from the level's start), net=, gun=, a walk, a nav, a route or a strategy"
extern const char *const kHudsonRefusedLanesNotAlone;
// The words a run is refused with: "lanes=watch needs a standat= place for the player, or play=yes (he plays from the level's own start)"
extern const char *const kHudsonRefusedLanesWatchNeedsStand;
// The words a run is refused with: "lanes=watch with play=yes has him play from the level's own start, so it can't go with standat="
extern const char *const kHudsonRefusedLanesPlayNoStand;
// The words a run is refused with: "lanes=watch is the level as he plays it: it makes no alien of its own, so it can't go with alienat= or alienon="
extern const char *const kHudsonRefusedLanesWatchNoAlien;
// The words a run is refused with: "alienon= is floor or ceiling"
extern const char *const kHudsonRefusedAlienOnNotFloorOrCeiling;
// The words a run is refused with: "alienon= says where the lane probe's alien is made, so it needs lanes=yes"
extern const char *const kHudsonRefusedAlienOnWithoutLanes;
// The words a run is refused with: "a word after -hudson has a name it doesn't know"
extern const char *const kHudsonRefusedUnknownName;
// The words a run is refused with: "something after -hudson is there twice"
extern const char *const kHudsonRefusedAskedTwice;
// The words a run is refused with: "level= is missing"
extern const char *const kHudsonRefusedNoLevel;
// The words a run is refused with: "level= is too long"
extern const char *const kHudsonRefusedLevelTooLong;
// The words a run is refused with: "level= has a character no level's name has"
extern const char *const kHudsonRefusedLevelCharacter;
// The words a run is refused with: "frames= is missing"
extern const char *const kHudsonRefusedNoFrames;
// The words a run is refused with: "frames= isn't a number"
extern const char *const kHudsonRefusedFramesNotANumber;
// The words a run is refused with: "frames= is out of its range"
extern const char *const kHudsonRefusedFramesOutOfRange;
// The words a run is refused with: "seconds= isn't a number"
extern const char *const kHudsonRefusedSecondsNotANumber;
// The words a run is refused with: "seconds= is out of its range"
extern const char *const kHudsonRefusedSecondsOutOfRange;
// The words a run is refused with: "rooms= isn't a number"
extern const char *const kHudsonRefusedRoomsNotANumber;
// The words a run is refused with: "rooms= is out of its range"
extern const char *const kHudsonRefusedRoomsOutOfRange;
// The words a run is refused with: "views= isn't a number"
extern const char *const kHudsonRefusedViewsNotANumber;
// The words a run is refused with: "views= is out of its range"
extern const char *const kHudsonRefusedViewsOutOfRange;
// The words a run is refused with: "views= means nothing without rooms="
extern const char *const kHudsonRefusedViewsWithoutRooms;
// The words a run is refused with: "hold= isn't a number"
extern const char *const kHudsonRefusedHoldNotANumber;
// The words a run is refused with: "hold= is out of its range"
extern const char *const kHudsonRefusedHoldOutOfRange;
// The words a run is refused with: "nav= isn't a number"
extern const char *const kHudsonRefusedNavNotANumber;
// The words a run is refused with: "nav= is out of its range"
extern const char *const kHudsonRefusedNavOutOfRange;
// The words a run is refused with: "nav= needs a marine who starts in one room: rooms=1"
extern const char *const kHudsonRefusedNavWithoutOneRoom;
// The words a run is refused with: "nav= walks away, so it can't go with wall="
extern const char *const kHudsonRefusedNavWithWall;
// The words a run is refused with: "route= is empty"
extern const char *const kHudsonRefusedRouteEmpty;
// The words a run is refused with: "route= is too long"
extern const char *const kHudsonRefusedRouteTooLong;
// The words a run is refused with: "route= can only have letters, digits, - and _"
extern const char *const kHudsonRefusedRouteCharacter;
// The words a run is refused with: "route= needs a marine who starts in one room: rooms=1"
extern const char *const kHudsonRefusedRouteWithoutOneRoom;
// The words a run is refused with: "route= walks away, so it can't go with wall="
extern const char *const kHudsonRefusedRouteWithWall;
// The words a run is refused with: "pace= can only be walk or run"
extern const char *const kHudsonRefusedPaceUnknown;
// The words a run is refused with: "pace= is how fast he walks, so it needs nav= or route="
extern const char *const kHudsonRefusedPaceWithoutWalking;
// The words a run is refused with: "map= can only be grid or rays"
extern const char *const kHudsonRefusedMapUnknown;
// The words a run is refused with: "map= is how he finds his way, so it needs nav= or route="
extern const char *const kHudsonRefusedMapWithoutWalking;
// The words a run is refused with: "framehold= can only be off"
extern const char *const kHudsonRefusedFrameHoldNotOff;
// The words a run is refused with: "framehold= is about a walk, so it needs nav= or route="
extern const char *const kHudsonRefusedFrameHoldWithoutWalking;
// The words a run is refused with: "hold= means nothing without rooms="
extern const char *const kHudsonRefusedHoldWithoutRooms;
// The words a run is refused with: "lighting= isn't gouraud, perpixel, normals or relief"
extern const char *const kHudsonRefusedLightingUnknown;
// The words a run is refused with: "shadows= isn't on or off"
extern const char *const kHudsonRefusedShadowsUnknown;
// The words a run is refused with: "record= isn't numbers, pictures or video"
extern const char *const kHudsonRefusedRecordUnknown;
// The words a run is refused with: "record=pictures means nothing without rooms=, a gun, a walk or looksun="
extern const char *const kHudsonRefusedPicturesWithoutRooms;
// The words a run is refused with: "holdseconds= isn't a number"
extern const char *const kHudsonRefusedHoldSecondsNotANumber;
// The words a run is refused with: "holdseconds= is out of its range"
extern const char *const kHudsonRefusedHoldSecondsOutOfRange;
// The words a run is refused with: "hold= and holdseconds= are two answers to one question"
extern const char *const kHudsonRefusedHoldTwoWays;
// The words a run is refused with: "tourfrom= has no name"
extern const char *const kHudsonRefusedTourFromEmpty;
// The words a run is refused with: "tourfrom= is too long"
extern const char *const kHudsonRefusedTourFromTooLong;
// The words a run is refused with: "tourfrom= has a character no room's name has"
extern const char *const kHudsonRefusedTourFromCharacter;
// The words a run is refused with: "tourfrom= means nothing without more than one room"
extern const char *const kHudsonRefusedTourFromWithoutATour;
// The words a run is refused with: "steam= can only be yes"
extern const char *const kHudsonRefusedSteamNotYes;
// The words a run is refused with: "strategy=, combat=, nav= and more than one room each take over what he does, so a run can only ask for one of them"
extern const char *const kHudsonRefusedOneJobAtATime;
// The words a run is refused with: "bright= can only be yes"
extern const char *const kHudsonRefusedBrightNotYes;
// The words a run is refused with: "bright= is for seeing what vision= finds, so it needs vision="
extern const char *const kHudsonRefusedBrightWithoutVision;
// The words a run is refused with: "gun= has to be a weapon slot, from 1 to 14, or 15 for each in turn"
extern const char *const kHudsonRefusedGunNotASlot;
// The words a run is refused with: "species= can only be predator or alien"
extern const char *const kHudsonRefusedSpeciesNotPredator;
// The words a run is refused with: "species= plays the run as a Predator or an Alien, so it needs gun=, meets=yes, play=yes or holdat="
extern const char *const kHudsonRefusedSpeciesWithoutGun;
// The words a run is refused with: "gunalien= can only be yes"
extern const char *const kHudsonRefusedGunAlienNotYes;
// The words a run is refused with: "gunmarine= can only be yes"
extern const char *const kHudsonRefusedGunMarineNotYes;
// The words a run is refused with: "gunmarine= shows the model for a gun, so it needs gun="
extern const char *const kHudsonRefusedGunMarineWithoutGun;
// The words a run is refused with: "gunalien= makes something for a gun to hit, so it needs gun="
extern const char *const kHudsonRefusedGunAlienWithoutGun;
// The words a run is refused with: "play= can only be yes"
extern const char *const kHudsonRefusedPlayNotYes;
// The words a run is refused with: "play= is him playing the level himself, so it can't go with rooms=, gun= or botfight="
extern const char *const kHudsonRefusedPlayWithSomethingElse;
// The words a run is refused with: "play= with net= is two Hudsons playing a level of a campaign together, so it needs coop=yes"
extern const char *const kHudsonRefusedPlayNetWithoutCoop;
// The words a run is refused with: "class= can only be shotgun, revolver or m79"
extern const char *const kHudsonRefusedClassNotOne;
// The words a run is refused with: "class= is for trying a gun as that class, so it needs gun="
extern const char *const kHudsonRefusedClassWithoutGun;
// The words a run is refused with: "class= is a marine's class, so it can't go with species=predator"
extern const char *const kHudsonRefusedClassAsPredator;
// The words a run is refused with: "coop= and coopend= are for a net= run"
extern const char *const kHudsonRefusedCoopWithoutNet;
// The words a run is refused with: "meets= can only be yes"
extern const char *const kHudsonRefusedMeetsNotYes;
// The words a run is refused with: "meetsagain= isn't a number of seconds from 1 to 3600"
extern const char *const kHudsonRefusedMeetsAgainNotANumber;
// The words a run is refused with: "meetsagain= needs meets=yes, whose first reading it is the second of"
extern const char *const kHudsonRefusedMeetsAgainWithoutMeets;
// The words a run is refused with: "dieat= isn't a number of seconds from 1 to 3600"
extern const char *const kHudsonRefusedDieAtNotANumber;
// The words a run is refused with: "say= isn't a number of seconds from 1 to 600"
extern const char *const kHudsonRefusedSayAtNotANumber;
// The words a run is refused with: "say= is the host's chat line to the other player, so it needs net=host"
extern const char *const kHudsonRefusedSayAtWithoutHost;
// The words a run is refused with: "save= isn't a number of seconds from 1 to 3600"
extern const char *const kHudsonRefusedSaveNotANumber;
// The words a run is refused with: "save= saves a single-player game: the game saves none in a network game (savegame.cpp, SaveGameAllowed)"
extern const char *const kHudsonRefusedSaveInANetGame;
// The words a run is refused with: "loadat= loads the save save= made: it needs save=, and a time after save='s, up to 3600 seconds"
extern const char *const kHudsonRefusedLoadAtWithoutSave;
// The words a run is refused with: "saveafterload= isn't a number of seconds from 1 to 3600"
extern const char *const kHudsonRefusedSaveAfterLoadNotANumber;
// The words a run is refused with: "saveafterload= saves again after loadat='s load: it needs loadat= (and so save=)"
extern const char *const kHudsonRefusedSaveAfterLoadWithoutLoad;
// The words a run is refused with: "restartat= isn't a number of seconds from 1 to 3600"
extern const char *const kHudsonRefusedRestartAtNotANumber;
// The words a run is refused with: "restartat= is single player's Restart Level, so it can't go with net="
extern const char *const kHudsonRefusedRestartAtInANetGame;
// The words a run is refused with: "save= saves a single-player game: class= and listplace= start a skirmish, which the game plays as a network game of one (InitAVPNetGameForHost) and saves none in"
extern const char *const kHudsonRefusedSaveInASkirmish;
// The words a run is refused with: "loadatstart= can only be yes"
extern const char *const kHudsonRefusedLoadAtStartNotYes;
// The words a run is refused with: loadatstart= with save=, loadat=, saveafterload= or restartat=
extern const char *const kHudsonRefusedLoadAtStartWithOtherSave;
// The words a run is refused with: loadatstart= in a network game or a skirmish
extern const char *const kHudsonRefusedLoadAtStartInAGame;
// The words a run is refused with: "levelfilms= can only be yes"
extern const char *const kHudsonRefusedLevelFilmsNotYes;
// The words a run is refused with: "screen= is second, main or away"
extern const char *const kHudsonRefusedScreenWord;
// The words a run is refused with: "windowslot= is a number from 0 to 3, and less than windowsof="
extern const char *const kHudsonRefusedWindowSlot;
// The words a run is refused with: "windowsof= is a number from 1 to 4"
extern const char *const kHudsonRefusedWindowsOf;
// The words a run is refused with: "windowslot= and windowsof= share out the second screen, so they mean nothing with screen=main"
extern const char *const kHudsonRefusedWindowPartsOnMain;
extern const char *const kHudsonRefusedWindowPartsAway;   // added 2026-12-05 for the AvP port
extern const char *const kHudsonRefusedShowAway;          // added 2026-12-05 for the AvP port
// The words a run is refused with: "windowbig= is the number of the window with the big part of the second screen, and it needs windowsof=2"
extern const char *const kHudsonRefusedWindowBig;
// The words a run is refused with: "look= is yes or no"
extern const char *const kHudsonRefusedLookNotYesOrNo;
// The words a run is refused with: "siege= has no room name"
extern const char *const kHudsonRefusedSiegeEmpty;
// The words a run is refused with: "siege= has a room name that's too long"
extern const char *const kHudsonRefusedSiegeTooLong;
// The words a run is refused with: "siege= has a character a room name can't have here"
extern const char *const kHudsonRefusedSiegeCharacter;
// The words a run is refused with: "siege= is for a pair of games with coop=yes, and it's a fight of its own, so it has no other fight, kill, walk or hostile test"
extern const char *const kHudsonRefusedSiegeNeedsAPair;
// The words a run is refused with: "siegefrom= has no room name"
extern const char *const kHudsonRefusedSiegeFromEmpty;
// The words a run is refused with: "siegefrom= has a room name that's too long"
extern const char *const kHudsonRefusedSiegeFromTooLong;
// The words a run is refused with: "siegefrom= has a character a room name can't have here: write a space as _"
extern const char *const kHudsonRefusedSiegeFromCharacter;
// The words a run is refused with: "siegefrom= says where a siege's enemies come from, so it needs siege="
extern const char *const kHudsonRefusedSiegeFromWithoutSiege;
// The words a run is refused with: "remoterelay= has no address"
extern const char *const kHudsonRefusedRemoteRelayEmpty;
// The words a run is refused with: "remoterelay= is longer than an IPv4 address can be"
extern const char *const kHudsonRefusedRemoteRelayTooLong;
// The words a run is refused with: "remoterelay= has a character an IPv4 address can't have: digits and . only"
extern const char *const kHudsonRefusedRemoteRelayCharacter;
// The words a run is refused with: "remoterelay= says which relay a network run may use, so it needs net="
extern const char *const kHudsonRefusedRemoteRelayWithoutNet;
// The words a run is refused with: "remoterelay= takes a run beyond this machine, where the other end could be anybody's game, so it can't be a hostile= run"
extern const char *const kHudsonRefusedRemoteRelayHostile;
// The words a run is refused with: "stepseconds= is a whole number of seconds, from 10 to 600"
extern const char *const kHudsonRefusedStepSeconds;
// The words a run is refused with: "stepseconds= is how long a step of play=yes may take, so it needs play=yes"
extern const char *const kHudsonRefusedStepSecondsWithoutPlay;
// The words a run is refused with: "siegefar= has no room name"
extern const char *const kHudsonRefusedSiegeFarEmpty;
// The words a run is refused with: "siegefar= has a room name that's too long"
extern const char *const kHudsonRefusedSiegeFarTooLong;
// The words a run is refused with: "siegefar= has a character a room name can't have here: write a space as _"
extern const char *const kHudsonRefusedSiegeFarCharacter;
// The words a run is refused with: "custommap= has no map name"
extern const char *const kHudsonRefusedCustomMapEmpty;
// The words a run is refused with: "custommap= isn't a name a custom map can have (see custom_map_name.h)"
extern const char *const kHudsonRefusedCustomMapName;
// The words a run is refused with: "menuread= can only be all"
extern const char *const kHudsonRefusedMenuReadValue;
extern const char *const kHudsonRefusedMapStartsValue;
extern const char *const kHudsonRefusedMapStartsWithoutCustomMap;
// The words a run is refused with: "menuread=all reads the Custom maps page, so it needs custommap="
extern const char *const kHudsonRefusedMenuReadWithoutCustomMap;
// The words a run is refused with: "levelstart= is a whole number of seconds from 10 to 600"
extern const char *const kHudsonRefusedLevelStart;
// The words a run is refused with: "siegefar= says where a siege's xenoborgs come from, so it needs siege="
extern const char *const kHudsonRefusedSiegeFarWithoutSiege;
// The words a run is refused with: "look= is for a pair of games playing the campaign, with no walk or hostile test of its own"
extern const char *const kHudsonRefusedLookNeedsAPair;
// The words a run is refused with: "filmskip= isn't a number of seconds from 1 to 3600"
extern const char *const kHudsonRefusedFilmSkipNotANumber;
// The words a run is refused with: "filmskip= needs levelfilms=yes, or there's no film for it to stop"
extern const char *const kHudsonRefusedFilmSkipWithoutFilms;
// The words a run is refused with: "difficulty= can only be easy, medium or hard"
extern const char *const kHudsonRefusedDifficultyUnknown;
// The words a run is refused with: "listplace= isn't a place on the list"
extern const char *const kHudsonRefusedListPlaceNotANumber;
// The words a run is refused with: "listplace= chooses the species along with the level, so it can't go with species="
extern const char *const kHudsonRefusedListPlaceWithSpecies;
// The words a run is refused with: "listplace= chooses what he plays, so it can't go with class="
extern const char *const kHudsonRefusedListPlaceWithClass;
// The words a run is refused with: "listplace= is a skirmish, which is one machine, so it can't go with net="
extern const char *const kHudsonRefusedListPlaceWithNet;
// The words a run is refused with: "gun= tries a marine's or a Predator's gun, so it can't go with species=alien"
extern const char *const kHudsonRefusedAlienWithGun;
// The words a run is refused with: "gun= tries a gun in the player's own hands, so a run with a marine for the camera to follow can't do it too"
extern const char *const kHudsonRefusedGunWithAMarine;
// The words a run is refused with: "flare= can only be yes"
extern const char *const kHudsonRefusedFlareNotYes;
// The words a run is refused with: "a flare changes what's on the screen, so a run that compares it, with vision= or compare=, can't have flare="
extern const char *const kHudsonRefusedFlareSpoilsComparing;
// The words a run is refused with: "flare= throws one as each hold starts, so it needs a run that stands in rooms and looks round"
extern const char *const kHudsonRefusedFlareWithoutHolds;
// The words a run is refused with: "cloak= can only be yes"
extern const char *const kHudsonRefusedCloakNotYes;
// The words a run is refused with: "a cloaked Predator changes what's on the screen, so a run that compares it, with vision= or compare=, can't have cloak="
extern const char *const kHudsonRefusedCloakSpoilsComparing;
// The words a run is refused with: "cloak= makes one as each hold starts, so it needs a run that stands in rooms and looks round"
extern const char *const kHudsonRefusedCloakWithoutHolds;
// The words a run is refused with: "plotfilm= isn't a number"
extern const char *const kHudsonRefusedPlotFilmNotANumber;
// The words a run is refused with: "plotfilm= is out of its range"
extern const char *const kHudsonRefusedPlotFilmOutOfRange;
// The words a run is refused with: "plotfilm= fires its message as the first hold starts, so it needs a run that stands in rooms and looks round"
extern const char *const kHudsonRefusedPlotFilmWithoutHolds;
// The words a run is refused with: "flares= can only be yes"
extern const char *const kHudsonRefusedFlaresNotYes;
// The words a run is refused with: "flares= has him throw flares at aliens as he plays, so it needs play=yes"
extern const char *const kHudsonRefusedFlaresWithoutPlay;
// The words a run is refused with: "aimnearest= can only be yes"
extern const char *const kHudsonRefusedAimNearestNotYes;
// The words a run is refused with: "aimnearest= has his view on the nearest alien as he plays, so it needs play=yes"
extern const char *const kHudsonRefusedAimNearestWithoutPlay;
// The words a run is refused with: "holdground= can only be yes"
extern const char *const kHudsonRefusedHoldGroundNotYes;
// The words a run is refused with: "holdground= has him stand or back off from an alien close ahead as he plays, so it needs play=yes"
extern const char *const kHudsonRefusedHoldGroundWithoutPlay;
// The words a run is refused with: "crouchanywhere= can only be yes"
extern const char *const kHudsonRefusedCrouchAnywhereNotYes;
// The words a run is refused with: "crouchanywhere= lets his way go wherever he fits crouched as he plays, so it needs play=yes"
extern const char *const kHudsonRefusedCrouchAnywhereWithoutPlay;
// The words a run is refused with: "crouchat= isn't a number of seconds from 1 to 600"
extern const char *const kHudsonRefusedCrouchAtNotANumber;
// The words a run is refused with: "crouchat= holds crouch from then on, and play=yes crouches as his way needs, so they can't go together"
extern const char *const kHudsonRefusedCrouchAtWithPlay;
// The words a run is refused with: "walklook= isn't a number of seconds from 6 to 600"
extern const char *const kHudsonRefusedWalkLookNotANumber;
extern const char *const kHudsonRefusedWalkDwellNotANumber;
extern const char *const kHudsonRefusedWalkDwellWithoutWalk;
extern const char *const kHudsonRefusedWalkDwellWithLookSun;
extern const char *const kHudsonRefusedWalkDwellPastLook;
extern const char *const kHudsonRefusedWalkWaitNotANumber;
extern const char *const kHudsonRefusedWalkWaitWithoutWalk;
extern const char *const kHudsonRefusedWalkWaitWithDieAt;
// The words a run is refused with: "walklook= is how long he looks once he has walked, so it needs walkfrom= and walkto="
extern const char *const kHudsonRefusedWalkLookWithoutWalk;
// The words a run is refused with: "watchmost= is the most seconds of game time the watch plays, from 60 to 7200"
extern const char *const kHudsonRefusedWatchMostOutOfRange;
// The words a run is refused with: "dieroll= is the game's QUANTUM_ROLL, a whole number from 0 to 65535"
extern const char *const kHudsonRefusedDieRollOutOfRange;
// The words a run is refused with: "watchmost= is how long the lane probe's watch plays, so it needs lanes=watch"
extern const char *const kHudsonRefusedWatchMostWithoutWatch;
// The words a run is refused with: "normals= can only be yes"
extern const char *const kHudsonRefusedNormalsNotYes;
extern const char *const kHudsonRefusedAsPlayerNotYes;
extern const char *const kHudsonRefusedAsPlayerWithDebugView;
extern const char *const kHudsonRefusedDevKeyTryNotYes;
// The words a run is refused with: "wireframe= can only be yes"
extern const char *const kHudsonRefusedWireframeNotYes;
// The words a run is refused with: "normalcolours= can only be yes"
extern const char *const kHudsonRefusedNormalColoursNotYes;
// The words a run is refused with: "supply= is the lane probe's own aliens while he plays, so it needs lanes=watch and play=yes"
extern const char *const kHudsonRefusedSupplyWithoutPlay;
// The words a run is refused with: "supply= and supplyat= go together: how many aliens, and the place they're made at"
extern const char *const kHudsonRefusedSupplyNeedsPlace;
// The words a run is refused with: "supply= is 1 to 8 aliens, supplyevery= 1 to 120 seconds"
extern const char *const kHudsonRefusedSupplyOutOfRange;
// The words a run is refused with: "supplygate= can only be ceiling"
extern const char *const kHudsonRefusedSupplyGateNotCeiling;
// The words a run is refused with: "doorwalls= can only be yes"
extern const char *const kHudsonRefusedDoorWallsNotYes;
// The words a run is refused with: "doorwalls= keeps his way to open doors as he plays, so it needs play=yes"
extern const char *const kHudsonRefusedDoorWallsWithoutPlay;
// The words a run is refused with: "ribbon= can only be off"
extern const char *const kHudsonRefusedRibbonNotOff;
// The words a run is refused with: "filmclock= can only be off"
extern const char *const kHudsonRefusedFilmClockNotOff;
// The words a run is refused with: "status= can only be on"
extern const char *const kHudsonRefusedStatusNotOn;
// The words a run is refused with: "rearguard= is how near an alien has to be for him to turn to it, from 1000 to 20000 mm"
extern const char *const kHudsonRefusedRearGuardOutOfRange;
// The words a run is refused with: "rearguard= has him look back at close aliens as he plays, so it needs play=yes"
extern const char *const kHudsonRefusedRearGuardWithoutPlay;
// The words a run is refused with: "shootwithin= is how near an alien has to be for him to fire, from 1000 to 20000 mm"
extern const char *const kHudsonRefusedShootWithinOutOfRange;
// The words a run is refused with: "shootdelay= is how long it has to be that near first, from 0 to 5000 ms"
extern const char *const kHudsonRefusedShootDelayOutOfRange;
// The words a run is refused with: "shootdelay= is the wait before he fires at a close alien, so it needs shootwithin="
extern const char *const kHudsonRefusedShootDelayWithoutWithin;
// The words a run is refused with: "shootwithin= has him fire at close aliens as he plays, so it needs play=yes"
extern const char *const kHudsonRefusedShootWithinWithoutPlay;
// The words a run is refused with: "supplygate= waits for the supply's last alien to reach a ceiling, so it needs supply="
extern const char *const kHudsonRefusedSupplyGateWithoutSupply;
// The words a run is refused with: "supplyin= and supplyat= both say where the supply's aliens are made: one of them"
extern const char *const kHudsonRefusedSupplyInAndAt;
// The words a run is refused with: "supplyin= is room names (letters, digits, _ - ?) with commas between them"
extern const char *const kHudsonRefusedSupplyInName;
// The words a run is refused with: "lamp= isn't on, off or blink"
extern const char *const kHudsonRefusedLampUnknown;
// The words a run is refused with: "the lamp changes what's on the screen, so a run that compares it, with vision= or compare=, can't have lamp=on or lamp=blink"
extern const char *const kHudsonRefusedLampSpoilsComparing;
// The words a run is refused with: "lampkind= isn't real or painted"
extern const char *const kHudsonRefusedLampKindUnknown;
// The words a run is refused with: "lampat= isn't shoulder or wide"
extern const char *const kHudsonRefusedLampAtUnknown;
// The words a run is refused with: "lampat= is about the real lamp, so it needs lampkind=real"
extern const char *const kHudsonRefusedLampWordsWithoutReal;
// The words a run is refused with: "record=video slows the frames it records, so a run that measures time can't have it: it needs machine=shared"
extern const char *const kHudsonRefusedVideoMeasuresTime;
// The words a run is refused with: "net= isn't host or join"
extern const char *const kHudsonRefusedNetUnknown;
// The words a run is refused with: "net= is two games at once on one machine, so it can't measure time: it needs machine=shared"
extern const char *const kHudsonRefusedNetMeasuresTime;
// The words a run is refused with: "net= can't go with rooms=, nav=, route=, strategies=, strategy=, wall=, vision=, compare= or combat=, which all need a game to themselves"
extern const char *const kHudsonRefusedNetNotAlone;
// The words a run is refused with: "film= can only say no or menus: a run that shares the machine has a film anyway, and one that measures time can't"
extern const char *const kHudsonRefusedFilmUnknown;
// The words a run is refused with: "record=video asks for a film and film=no says not to"
extern const char *const kHudsonRefusedFilmBothWays;
// The words a run is refused with: "film=menus starts the film at the menus, so it needs a run with a film: machine=shared, and not record=numbers"
extern const char *const kHudsonRefusedFilmMenusWithoutFilm;
// The words a run is refused with: "pagehold= is a number of seconds"
extern const char *const kHudsonRefusedPageHoldNotANumber;
// The words a run is refused with: "pagehold= is from 1 to 10 seconds, well inside what the joiner and the list wait for"
extern const char *const kHudsonRefusedPageHoldOutOfRange;
// The words a run is refused with: "pagehold= holds the menus' pages for the film, so it needs film=menus"
extern const char *const kHudsonRefusedPageHoldWithoutFilmMenus;
// The words a run is refused with: "break=video breaks the film, so the run has to have one"
extern const char *const kHudsonRefusedBreakVideoWithoutVideo;
// The words a run is refused with: "break= isn't prisms or video"
extern const char *const kHudsonRefusedBreakUnknown;
// The words a run is refused with: "break= is for seeing that vision= notices, so it needs vision="
extern const char *const kHudsonRefusedBreakWithoutVision;
// The words a run is refused with: "vision= isn't check"
extern const char *const kHudsonRefusedVisionUnknown;
// The words a run is refused with: "vision= means nothing without rooms="
extern const char *const kHudsonRefusedVisionWithoutRooms;
// The words a run is refused with: "vision= reads the pictures only perpixel, normals and relief draw, so it needs lighting= to say one of them"
extern const char *const kHudsonRefusedVisionWithoutPictures;
// The words a run is refused with: "vision= looks once in each view he holds still for, so it doesn't go with compare=, strategy=, combat=, nav= or route="
extern const char *const kHudsonRefusedVisionWithoutViews;
// The words a run is refused with: "size= isn't 320x240, 640x480, 1024x768, 1280x720, 1600x900, 1920x1080, 2560x1440 or 3440x1440"
extern const char *const kHudsonRefusedSizeUnknown;
// The words a run is refused with: "show= can only be yes"
extern const char *const kHudsonRefusedShowNotYes;
// The words a run is refused with: "show=yes takes the focus, so it needs machine=shared, a run whose timings mean nothing"
extern const char *const kHudsonRefusedShowWithoutSharing;
// The words a run is refused with: "machine= isn't alone or shared"
extern const char *const kHudsonRefusedMachineUnknown;
// The words a run is refused with: "wall= is one place, so it can't go with more than one room"
extern const char *const kHudsonRefusedWallInManyRooms;
// The words a run is refused with: "wall= has no name"
extern const char *const kHudsonRefusedWallEmpty;
// The words a run is refused with: "wall= is too long"
extern const char *const kHudsonRefusedWallTooLong;
// The words a run is refused with: "wall= has a character no picture's name has"
extern const char *const kHudsonRefusedWallCharacter;
// The words a run is refused with: "wall= means nothing without rooms="
extern const char *const kHudsonRefusedWallWithoutRooms;
// The words a run is refused with: "wallrank= isn't a number"
extern const char *const kHudsonRefusedWallRankNotANumber;
// The words a run is refused with: "wallrank= is out of its range"
extern const char *const kHudsonRefusedWallRankOutOfRange;
// The words a run is refused with: "wallrank= means nothing without wall="
extern const char *const kHudsonRefusedWallRankWithoutWall;
// The words a run is refused with: "wallroom= has no name"
extern const char *const kHudsonRefusedWallRoomEmpty;
// The words a run is refused with: "wallroom= is too long"
extern const char *const kHudsonRefusedWallRoomTooLong;
// The words a run is refused with: "wallroom= has a character no room's name has"
extern const char *const kHudsonRefusedWallRoomCharacter;
// The words a run is refused with: "wallroom= means nothing without wall="
extern const char *const kHudsonRefusedWallRoomWithoutWall;
// The words a run is refused with: "strategies= isn't list"
extern const char *const kHudsonRefusedStrategiesUnknown;
// The words a run is refused with: "strategies= means nothing without rooms="
extern const char *const kHudsonRefusedStrategiesWithoutRooms;
// The words a run is refused with: "strategy= has no name"
extern const char *const kHudsonRefusedStrategyEmpty;
// The words a run is refused with: "strategy= is too long"
extern const char *const kHudsonRefusedStrategyTooLong;
// The words a run is refused with: "strategy= has a character this can't take: write a space as _"
extern const char *const kHudsonRefusedStrategyCharacter;
// The words a run is refused with: "strategy= means nothing without rooms="
extern const char *const kHudsonRefusedStrategyWithoutRooms;
// The words a run is refused with: "strategy= and wall= each say where he stands"
extern const char *const kHudsonRefusedStrategyWithWall;
// The words a run is refused with: "strategylook= has no name"
extern const char *const kHudsonRefusedStrategyLookEmpty;
// The words a run is refused with: "strategylook= is too long"
extern const char *const kHudsonRefusedStrategyLookTooLong;
// The words a run is refused with: "strategylook= has a character this can't take: write a space as _"
extern const char *const kHudsonRefusedStrategyLookCharacter;
// The words a run is refused with: "strategylook= means nothing without strategy="
extern const char *const kHudsonRefusedStrategyLookWithoutStrategy;
// The words a run is refused with: "strategyseconds= isn't a number"
extern const char *const kHudsonRefusedStrategySecondsNotANumber;
// The words a run is refused with: "strategyseconds= is out of range"
extern const char *const kHudsonRefusedStrategySecondsOutOfRange;
// The words a run is refused with: "strategyseconds= means nothing without strategy="
extern const char *const kHudsonRefusedStrategySecondsWithoutStrategy;
// The words a run is refused with: "strategyagain= isn't a number"
extern const char *const kHudsonRefusedStrategyAgainNotANumber;
// The words a run is refused with: "strategyagain= is out of range"
extern const char *const kHudsonRefusedStrategyAgainOutOfRange;
// The words a run is refused with: "strategyagain= means nothing without strategy="
extern const char *const kHudsonRefusedStrategyAgainWithoutStrategy;
// The words a run is refused with: "strategyagainwater= isn't a number"
extern const char *const kHudsonRefusedStrategyAgainWaterNotANumber;
// The words a run is refused with: "strategyagainwater= is out of range"
extern const char *const kHudsonRefusedStrategyAgainWaterOutOfRange;
// The words a run is refused with: "strategyagainwater= means nothing without strategyagain=, the latest it may wait"
extern const char *const kHudsonRefusedStrategyAgainWaterWithoutAgain;
// The words a run is refused with: "strategyagainwater= needs waterwatch=: it waits on the water at its first place"
extern const char *const kHudsonRefusedStrategyAgainWaterWithoutWatch;
// The words a run is refused with: "waterwatch= is places x,z, with a / between two"
extern const char *const kHudsonRefusedWaterWatchNotPlaces;
// The words a run is refused with: "waterwatch= takes at most 4 places"
extern const char *const kHudsonRefusedWaterWatchTooMany;
// The words a run is refused with: "waterwatch= means nothing without strategy="
extern const char *const kHudsonRefusedWaterWatchWithoutStrategy;
// The words a run is refused with: "watersoon= is two numbers, every,frames"
extern const char *const kHudsonRefusedWaterSoonNotNumbers;
// The words a run is refused with: "watersoon= is out of range: every 10 to 300 frames, for that up to 3000"
extern const char *const kHudsonRefusedWaterSoonOutOfRange;
// The words a run is refused with: "watersoon= needs waterwatch=: it measures at its first place"
extern const char *const kHudsonRefusedWaterSoonWithoutWatch;
// The words a run is refused with: "shotplaces= is places x,y,z,lookx,looky,lookz, with a / between two"
extern const char *const kHudsonRefusedShotPlacesNotPlaces;
// The words a run is refused with: "shotplaces= takes at most 4 places"
extern const char *const kHudsonRefusedShotPlacesTooMany;
// The words a run is refused with: "shotplaces= means nothing without strategy="
extern const char *const kHudsonRefusedShotPlacesWithoutStrategy;
// The words a run is refused with: "shotsfirst= and shotsagain= are seconds, with a / between two"
extern const char *const kHudsonRefusedShotsNotSeconds;
// The words a run is refused with: "shotsfirst= and shotsagain= take at most 8 moments"
extern const char *const kHudsonRefusedShotsTooMany;
// The words a run is refused with: "shotsfirst= and shotsagain= are 0 to 600 seconds"
extern const char *const kHudsonRefusedShotsOutOfRange;
// The words a run is refused with: "shotsfirst= and shotsagain= need shotplaces=: where he stands for them"
extern const char *const kHudsonRefusedShotsWithoutPlaces;
// The words a run is refused with: "shotsagain= means nothing without strategyagain="
extern const char *const kHudsonRefusedShotsAgainWithoutAgain;
// The words a run is refused with: "compare= isn't relief"
extern const char *const kHudsonRefusedCompareUnknown;
// The words a run is refused with: "compare= means nothing without record=pictures"
extern const char *const kHudsonRefusedCompareWithoutPictures;
// The words a run is refused with: "combat= isn't alien"
extern const char *const kHudsonRefusedCombatUnknown;
// The words a run is refused with: "combat= means nothing without rooms="
extern const char *const kHudsonRefusedCombatWithoutRooms;
// The words a run is refused with: "combat= is one fight where he stands, so it doesn't go with wall=, compare=, hold=, holdseconds=, more than one room or more than one view"
extern const char *const kHudsonRefusedCombatNotAlone;
// The words a run is refused with: "aliens= isn't a number"
extern const char *const kHudsonRefusedAliensNotANumber;
// The words a run is refused with: "aliens= is out of its range"
extern const char *const kHudsonRefusedAliensOutOfRange;
// The words a run is refused with: "aliens= means nothing without combat="
extern const char *const kHudsonRefusedAliensWithoutCombat;
// The words a run is refused with: "watch= isn't alien"
extern const char *const kHudsonRefusedWatchUnknown;
// The words a run is refused with: "holdfire= can only be yes"
extern const char *const kHudsonRefusedHoldFireNotYes;
// The words a run is refused with: "still= can only be yes"
extern const char *const kHudsonRefusedStillNotYes;
// The words a run is refused with: "looksun= takes the seconds he follows the sun, 1 to 1800"
extern const char *const kHudsonRefusedLookSun;
// The words a run is refused with: "looksystem= can only be pair: the middle a star system's two stars go round"
extern const char *const kHudsonRefusedLookSystem;
// The words a run is refused with: "looksystem= says what looksun= follows, so it needs looksun="
extern const char *const kHudsonRefusedLookSystemWithoutLookSun;
// The words a run is refused with: "still= keeps the level's creatures still on a walk or a look at the sun, so it needs walkfrom= and walkto=, or looksun="
extern const char *const kHudsonRefusedStillWithoutWalk;
// The words a run is refused with: "walklook= and looksun= both say how long he looks at the end of his walk: say one of them"
extern const char *const kHudsonRefusedWalkLookWithLookSun;
// The words a run is refused with: "alienat= and standat= are three whole numbers with commas between them, x,y,z in mm, as the level has them"
extern const char *const kHudsonRefusedPlaceNotThreeNumbers;
// The words a run is refused with: "watch=, holdfire=, alienat= and standat= are for a fight, so they need combat=alien"
extern const char *const kHudsonRefusedWatchWordsWithoutCombat;
// The words a run is refused with: "holdfire= is for watching where an alien goes, so it needs watch=alien: in a fight he isn't watching, an alien nobody hurts is taken away as stalled"
extern const char *const kHudsonRefusedHoldFireWithoutWatch;
// The words a run is refused with: "watch=alien follows one alien, and its first blow ends the run, so it doesn't go with aliens="
extern const char *const kHudsonRefusedWatchWithAliens;
// The words a run is refused with: "watchfrom= is side or eyes"
extern const char *const kHudsonRefusedWatchFromUnknown;
// The words a run is refused with: "watchfrom= says where the camera watches the alien from, so it needs watch=alien"
extern const char *const kHudsonRefusedWatchFromWithoutWatch;
// The words a run is refused with: "lampsize= is a number from 0.25 to 2, as LAMPSPOTSIZE takes it, written like 1.5"
extern const char *const kHudsonRefusedLampSizeNotANumber;
// The words a run is refused with: "lampsize= is the size of the lamp's spot, so it needs lamp=on or lamp=blink"
extern const char *const kHudsonRefusedLampSizeWithoutLamp;
// The words a run is refused with: "lampcone= is two numbers with a comma between them, inside then outside, as LAMPCONE takes them, written like 0.96,0.94"
extern const char *const kHudsonRefusedLampConeNotTwoNumbers;
// The words a run is refused with: "lampcone= is how wide the lamp is, so it needs lamp=on or lamp=blink"
extern const char *const kHudsonRefusedLampConeWithoutLamp;
// The words a run is refused with: "lamphalf= is millimetres from 1000 to 20000, as LAMPHALFDISTANCE takes them, written like 18000"
extern const char *const kHudsonRefusedLampHalfNotANumber;
// The words a run is refused with: "lamphalf= is how far the lamp's light carries, so it needs lamp=on or lamp=blink"
extern const char *const kHudsonRefusedLampHalfWithoutLamp;
// The words a run is refused with: "lamprange= is millimetres from 5000 to 40000, as LAMPRANGE takes them, written like 40000"
extern const char *const kHudsonRefusedLampRangeNotANumber;
// The words a run is refused with: "lamprange= is how far the lamp reaches, so it needs lamp=on or lamp=blink"
extern const char *const kHudsonRefusedLampRangeWithoutLamp;
// The words a run is refused with: "lampauto= is whole metres from 1 to 40, as LAMPAUTOBYRANGE takes them, written like 20"
extern const char *const kHudsonRefusedLampAutoNotANumber;
// The words a run is refused with: "lampauto= is the lamp's knob, so it needs lamp=on or lamp=blink"
extern const char *const kHudsonRefusedLampAutoWithoutLamp;
// The words a run is refused with: "follow= is a name from the level: 1 to 59 letters, digits, _ (for a space) or -"
extern const char *const kHudsonRefusedFollowName;
// The words a run is refused with: "walkfrom=, walkto= and lookat= are three whole numbers with commas between them, x,y,z in mm, as the level has them"
extern const char *const kHudsonRefusedWalkPlaceNotThreeNumbers;
// The words a run is refused with: "walkfrom= and walkto= go together: one says where he starts, the other where he walks to"
extern const char *const kHudsonRefusedWalkNeedsBoth;
// The words a run is refused with: "lookat= is where he looks once he has walked, so it needs walkfrom= and walkto="
extern const char *const kHudsonRefusedLookAtWithoutWalk;
// The words a run is refused with: "walkfrom= has the player walk, so it doesn't go with combat=, strategy=, nav=, route= or rooms=: with rooms= the camera goes to a marine who isn't the player"
extern const char *const kHudsonRefusedWalkNotAlone;
// The words a run is refused with: "holdat= holds him at one place, so it doesn't go with walkfrom= or walkto="
extern const char *const kHudsonRefusedHoldWithWalk;
// The words a run is refused with: "holdon= can only say ceiling"
extern const char *const kHudsonRefusedHoldOn;
// The words a run is refused with: "holdon= says where he is held, so it needs holdat="
extern const char *const kHudsonRefusedHoldOnWithoutHold;
// The words a run is refused with: "holdon=ceiling is an alien's way to hold on, so it needs species=alien"
extern const char *const kHudsonRefusedHoldOnNotAlien;
// The words a run is refused with: "together= is how many aliens at once, from 2 to 8"
extern const char *const kHudsonRefusedTogetherNotANumber;
// The words a run is refused with: "together= is how many aliens a watched fight has at once, so it needs watch=alien"
extern const char *const kHudsonRefusedTogetherWithoutWatch;
// The words a run is refused with: "every= is seconds from 0.1 to 10, with at most one figure after the dot, like 0.5"
extern const char *const kHudsonRefusedEveryNotASecond;
// The words a run is refused with: "every= is how long between the aliens of together=, so it needs together= or several places in alienat="
extern const char *const kHudsonRefusedEveryWithoutTogether;
// The words a run is refused with: "alienat= has at most 8 places, with / between them"
extern const char *const kHudsonRefusedTooManyPlaces;
// The words a run is refused with: "alienat= with more than one place is for the aliens of a watched fight, so it needs watch=alien"
extern const char *const kHudsonRefusedPlacesWithoutWatch;
// The words a run is refused with: "together= and the number of places in alienat= say different numbers of aliens"
extern const char *const kHudsonRefusedTogetherNotThePlaces;

// A run must never touch the player's own copy of the game. So it won't start from anything that looks like a Steam folder. This is against a slip, not against someone determined.
bool HudsonPlan_FolderIsRefused(const char *folder);

// Whether a window with a picture this big fits on a screen this big, title bar and all.
bool HudsonPlan_SizeFits(int width, int height, int screenWidth, int screenHeight);

// Where one game's window goes on a screen, given the part of that screen that's free. One window has the whole of it, two sit side by side, and three or four share a grid.
// *width and *height say how big the window would like to be. It's made smaller if it doesn't fit its part, the same shape and never bigger, and the game goes on drawing the same size of picture, which Windows shrinks to fit.
// A window that doesn't know its size yet, which is any size that isn't more than 0, is given the whole of its part.
void HudsonPlan_WindowPlace(int areaLeft, int areaTop, int areaWidth, int areaHeight, int slot, int together, int *left, int *top, int *width, int *height);

// The part of the screen's free area one of two windows has, when one of them has the big part: that one has the left three quarters, and the other the right quarter, each the whole
// height. A window is then fitted into its part by HudsonPlan_WindowPlace, as the only window there. Three quarters of the second screen here is 1280 wide in the game's own numbers,
// which, because the game isn't told about the screen's 150% scaling, is about 1920 real pixels.
void HudsonPlan_WindowPart(int areaLeft, int areaTop, int areaWidth, int areaHeight, bool big, int *left, int *top, int *width, int *height);

// screen=away: where a window this wide goes so that no screen shows any of it. everyLeft, everyTop and everyRight are the outer edges of
// all the screens together. It goes a gap past their right edge, at their top; if that would take it past the largest place Windows can
// give a window (a 16-bit number), it goes the same gap past their left edge instead. Added 2026-12-05 for the AvP port.
void HudsonPlan_WindowAway(int everyLeft, int everyTop, int everyRight, int width, int *left, int *top);

// Whether a run may go in this folder. The one way into a refused folder is steam=yes, on a command line with nothing else wrong with it. It is there so that a run can be recorded
// from a player's own copy of the game (2026-11-05). A run's files all go in its own folder beside the game, wherever that is.
bool HudsonPlan_FolderIsAllowed(const char *folder, const char *refusal, const HudsonPlan &plan);

// Which way this view looks, as a distance along the world's two level directions: kHudsonViewDistance away, spaced evenly from straight along z. The same view of the same number of views always gives the same answer.
void HudsonPlan_ViewDirection(int view, int views, int *x, int *z);

// Is someone facing this way, as near as makes no difference? Each is a direction along the world's two level directions, of any length. A direction with no length isn't facing anywhere.
bool HudsonPlan_IsFacing(int forwardX, int forwardZ, int wantedX, int wantedZ);

// One frame's turn from one angle towards another, the short way round, as someone would turn their head: quickly at first, slowing as it arrives, and never more than mostThisFrame. Angles are 4096ths of a circle.
int HudsonPlan_LookStep(int current, int wanted, int mostThisFrame);

// Whether the players of this run can't be hurt at all. Only siege= says so, and it only ever comes from a run's own command line. The game's own protection, invulnerabilityTimer, ends whenever a player fires, and a siege's players fire nearly all the time.
bool HudsonPlan_PlayersCannotDie(const HudsonPlan &plan);

// Writes a ten figure number in the top left of a picture of four bytes to the pixel, white on a black box, for finding the same moment in two films. What doesn't fit in the picture is left out.
void HudsonPlan_StampNumber(unsigned char *pixels, int pitch, int width, int height, unsigned long number);

// How the clock looks, which HudsonPlan_StampNumber writes and tools/hudson/join_films_reads.cpp reads back. Each figure is 3 squares
// across and 5 down, one row of bits for each line, with the left-hand square as the highest bit. A fourth, dark square after each
// figure is the gap before the next. Changing any of this changes every film's clock, so the reader has to agree.
const unsigned char kHudsonStampFigures[10][5] =
{
	{ 7, 5, 5, 5, 7 }, { 2, 2, 2, 2, 2 }, { 7, 1, 7, 4, 7 }, { 7, 1, 7, 1, 7 }, { 5, 5, 7, 1, 1 },
	{ 7, 4, 7, 1, 7 }, { 7, 4, 7, 5, 7 }, { 7, 1, 1, 1, 1 }, { 7, 5, 7, 5, 7 }, { 7, 5, 7, 1, 7 }
};
// How many figures the stamped number has
int const kHudsonStampFiguresInANumber = 10;
int const kHudsonStampSquare = 4;       // pixels to a square
int const kHudsonStampFromTheEdge = 8;  // pixels from the picture's top and left edges

// The smoke test: what this machine can tell about the other player of a pair, and how long it has been trying.
struct HudsonSmokeFacts
{
	bool dead;      // this player has died
	bool bodyHere;  // the other player's ghost exists on this machine
	bool facing;    // this player is facing it
	bool drawn;     // the game has it on its list of what's on the screen, with a model
	bool wayClear;  // nothing stands between this player's eyes and it
	unsigned long millisecondsWaiting; // since someone else was in the game, for a body that doesn't come
	unsigned long millisecondsSeen;    // since its body first came
};

// The smoke test's three answers: still waiting, passed, failed
enum
{
	kHudsonSmokeWaiting = 0,
	kHudsonSmokePassed,
	kHudsonSmokeFailed
};

// The smoke test's limits: the shortest look, the longest look and the longest wait for the other player's body
enum
{
	kHudsonSmokeLeastLook = 3000,  // they turn, and someone watching has time to see them look at each other
	kHudsonSmokeMostLook = 10000,  // a short limit, so that it can't hang: then it fails, and the run goes on
	kHudsonSmokeMostWaitForABody = 60000 // a joiner can be on its loading screen this long, by the game's own limit, before its body comes
};

// Whether the test is still going on, or has passed or failed. If it failed, *why says what was wrong, the first thing that was. It's only passed when all of it is true at once.
int HudsonPlan_SmokeVerdict(const HudsonSmokeFacts &facts, const char **why);

// #203: when the two start too far apart to see each other (a big deathmatch map), the joiner goes to a spot beside the other player.
// A spot only did if the way to it was clear, and on jockey one put the joiner's eyes somewhere dark, where nothing was on the screen.
// Now a spot also needs something to stand on not far below it, room for a body above it, and nothing between it and the other player's
// middle. Distances are millimetres along a ray from the spot, at the other player's own height; a ray that hit nothing says hit = false.
// Added 2026-11-10 for the AvP port.
enum
{
	kHudsonSmokeMostDrop = 2500,      // the floor at most this far below the spot
	kHudsonSmokeLeastHeadroom = 1000  // and nothing nearer than this above it
};
// Whether a spot beside the other player is good: there is a floor not too far below it, room above it, and nothing between it and the other player's middle
bool HudsonPlan_SmokeSpotIsGood(bool floorHit, int floorBelow, bool ceilingHit, int ceilingAbove, bool wayClear);

#endif
