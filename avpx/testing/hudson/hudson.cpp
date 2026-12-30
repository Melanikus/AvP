// Modified 2026-12-15 for the AvP port:
//   the timed steps (a gun= run's seconds, holdseconds=, crouchat=, the mirror pictures) count frames under -renderfixedtime (hudson_clock.h), and visionmode= and visionat= put a
//   vision mode on at a frame
// Modified 2026-12-01 for the AvP port:
//   a run no longer waits for nobody to have touched the machine (idle= is gone), a touch no longer ends it, and the result has no touched= any more
// Modified 2026-11-19 for the AvP port:
//   lanes=yes, the lane probe (hudson_lanes.h): HudsonLanesAreOn, its one alien moves while the level's own are kept still, and it ends the run
// Modified 2026-11-18 for the AvP port:
//   meetsagain= says where he is a second time, that many seconds after meets=yes's first reading (SayWhereHeIsAgainIfItIsTime)
// Modified 2026-11-09 for the AvP port:
//   the comment on what a run is for no longer points at a plan kept outside the repository (#151), and says where runs are asked for and read
// Modified 2026-11-08 for the AvP port:
//   watch=alien, holdfire=, alienat=, standat= and watchfrom= film the way an alien takes to reach him, with a camera beside it or at his eyes
//   net= is refused on hudson-revive until its network code is written into main's
// Modified 2026-11-06 for the AvP port:
//   siege= has both players of a pair stand in a room against every kind of enemy the host can make, and a film of it has a clock on it
//   every game of a pair run starts with a smoke test: the players turn to each other, and each checks it can see the other, before anything else the run does
//   a fight's idle player looks at the fight
//   a run's window goes on the second screen by the game's own doing, with a part of it for each game
//   killkind=, killat= and killer= have one machine really kill a level's own named NPC, and each machine says what it saw
// Modified 2026-11-07 for the AvP port:
//   killer=nobody does all of that but the shooting, to watch a level's own NPC, such as a queen, fight a pair
//   a run is held to 60 frames a second unless it asks otherwise, a frame that's late is made up by the next, and a run says what rate it really reached
//   a run can play a level's own films, and say how the connection fared under one
//   what is on the next level is said once it is there; a pair stays a while after a level starts again; a run says when a player's spare ammunition changes
//   listplace= starts a level as the level row does, meets=yes says what the player meets, dieat= kills him once, difficulty= sets it
//   coop=yes and coopend= play a net= run as a campaign, a level's end and the next level are logged, and a dead player says so and comes back
//   gunmarine=yes stands a marine holding that gun in front of him on a gun= run, and he takes its picture
//   in a level with a mirror, a gun= run turns him round and takes pictures on the way
//   gunalien=yes: aliens stand still, and he looks at the middle of the last one made
//   in a level with a mirror, a gun= run says which model the marine in it has
//   gunalien=yes makes an alien in front of him on a gun= run, for a throw to hit
//   class= starts a gun= run as a skirmish as that marine class, and logs what he started with
//   gun= tries a marine's gun in the player's own hands, with nobody at the keyboard
//   gun=15 ends by trying Next Weapon and Previous Weapon with an empty pulse rifle
//   species=predator lets a gun= run play as a Predator
//   a gun=7 run looks a different way before each throw
//   a gun=12 run goes on to the revolver's reloads and gun changes that its timed steps never reach
//   each level says how many of each kind of strategy it holds, once it has settled
//   botfight=: the host makes an NPC beside the joiner, the joiner fires at it, and both say what happens
// Hudson: a marine the camera follows, so that the game can be measured with nobody at the keyboard. Written 2026-11-04 for the AvP port.
//
// WHAT IT'S FOR: someone playing can't do the same thing twice, and can't stand in forty rooms every time the code changes. So a run starts a level by itself, does what it was asked, writes what it found,
// and ends with a number a script can read. A run is asked for in words on the command line, after -dev -hudson: hudson_plan.h shows them and says what each one does. The
// scripts that start runs and read what they wrote are in tools/hudson.
//
// A RUN MUSTN'T GET IN ANYONE'S WAY. The machine it runs on is someone's, and they may be working, or recording. So in a run the game makes no sound, leaves the mouse alone, doesn't take the focus, keeps going
// without it, and doesn't change the Windows settings it changes for a player. It keeps all its files in a folder of its own, beside the game. It won't start unless the machine has been left alone for a while.
//
// Those are promises, and reading the code doesn't prove them: Windows has its own ideas about a new window and the focus. So the result line says what really happened: how many frames the window had the focus
// for, whether the mouse is where it started, and whether the sound is on. It also says what size the picture is and whether the game waits for the screen, read back from what the graphics card was really given,
// because a run that's a different size from the last isn't the same run. A normal run says size=1280x720 vsync=off focus_frames=0 mouse=still sound=off.
//
// THE WATCHDOG is a small thread of its own, because the game can be stuck loading, or stuck altogether, and then nothing else would notice anything. If the run goes past its time limit, it says so and ends it, because a
// run that's stuck should say so and stop. Ending it this way skips the game's shutdown, on purpose: the shutdown could be what's stuck.
//
// One thing can stop even the watchdog. It writes to the log as the game does, one at a time, so a game stuck in the middle of writing to the log stops the watchdog too. That's what the limit in
// tools/hudson/run-hudson.ps1 is for: it ends the game a minute after this one should have.
//
// THE MARINE. With rooms= on the command line there's a real marine, made by the game's own CreateMarineBot, standing under the same guard mission as the marines a level places. He has his own brain and nothing is
// faked: all this file does is tell him where to look, by the same field a level would, and put the camera where he is. The player stays where the level started him, as an Observer, which nothing aims at and which has
// no gun on the screen. Nobody else runs, and nothing makes more of them, so nothing happens to him. He's looked up by name each time, not kept as a pointer, because the game can destroy him at any moment.
//
// A view goes like this: he's told which way to look, turns until he's facing that way and has stood still for a moment, then holds still for a set number of frames. The log has a line at each end of the hold, with where
// he is and where the camera is, so that anyone can check the camera is where he is. If he goes, won't settle, moves during a hold, or frames= runs out, the run says so and ends with its own number.
//
// HOW THE WORLD IS DRAWN. lighting= and shadows= set the same two values the game's own commands change. If this machine can't draw what was asked for, the game would quietly draw something else, and a comparison would
// compare the wrong thing. So the first frame of the level checks, and the run ends there with its own number. The result line says what was really drawn at the end of the run, not what was asked for.
//
// PICTURES. record=pictures saves one picture in the middle of each hold, named for its room and view, so that the same view from two runs has the same name. It's the whole frame, as a file that loses nothing. Saving
// one stops the game for a moment, so a run with pictures says nothing about timings.
//
// A WALL. wall= puts him in front of the biggest wall in the level showing one picture, found from the level's own polygons, so that nobody has to know the numbers for a place, and so that the place is sure to show what
// it's meant to. The player moves there too, the same way the game moves a player in a network game, because the game decides which rooms to draw and which marines to think about from where the player is. It says
// in the log which wall it chose and how many there were, how big it is in the world and in its picture, and which way each view looks, because a depth map should shift more the more slanted the view is. One view is
// from a step along the wall, and he and the player are moved there the same way, because a depth map that's right holds still against the wall when the camera moves.
//
// COMPARING. compare=relief draws the same view each way in the list in hudson_plan.cpp, with a picture of each, with him standing still between them. Lighting goes through what the game's commands use, because that
// keeps the rest of the view in step. The flips and the depth are only read into the shader each frame, so they're set directly. tools/hudson/compare-pictures.ps1 reads the pictures afterwards.
//
// A TOUR. rooms= more than 1 takes him through the level. The rooms come in order of how many doorways they are from the first, from the game's own list of which room joins which. He's put in the middle of each one, on its floor, not walked there, by the
// test the game itself makes for standing in a place, and he looks round it. If the middle has no floor, the log says how far off he is. If he goes, won't settle or moves during a hold, the log says so and the tour goes on to the next room, because someone's watching. Nothing can kill him.
// tourfrom= starts at a room of that name and goes on to its neighbours. Without it, the tour spreads out over the whole of what joins up. holdseconds= holds each view for a number of real seconds, for someone watching.
//
// WHILE SOMEONE USES THE MACHINE. No run waits for the machine to be left alone, and a touch ends no run (since 2026-12-01; until then a run waited
// for idle= seconds without a touch, and a touch ended it). machine=shared is for runs that don't measure time, like pictures and logs: the result line says machine=shared, and its timings
// mean nothing. It waits for the screen as a player's game does, so it draws no more than can be seen. Every other promise stands. What a person does never reaches any run: the game doesn't listen to the mouse or the game pads, and the window ignores keys, buttons and the wheel.
//
// A window can be covered by another while someone works. Pictures don't care, because they come from the picture the card has just drawn, before it's sent to the window. If Windows takes the card away altogether, as a locked
// screen can, the game waits to get it back, the way it does for a player, and the time limit ends the run if it never comes.
//
// A PLAYER'S OWN COPY. A run won't start in a Steam folder. steam=yes is the one way in, for a run started from Steam to record. All the run writes goes in HudsonRun beside the exe, as anywhere else, and it never touches their Documents.
// tools/hudson/run-hudson.ps1 won't do it, because that script empties folders. With steam=yes and anything else wrong with the words, it's still refused, with nothing written.
//
// A GUN. gun= with a slot number tries a marine's gun in the player's own hands, with nobody at the keyboard, and writes all it does to the log. It goes through what his hands go through: the same call as GIVEALLWEAPONS, the same requests as his keys, and the same weapon code. So a gun can be tried, and a crash found, without anyone at the machine. See Hudson_GunInput for the order things happen in. record=pictures saves a picture of each state the gun goes through, the first time it's there.
//
// A FIGHT. combat=alien is for watching the game's own marine fight the game's own alien. Nothing is kept still: everything in the level runs, the hive and the squad too. He stands guard, and a few seconds later
// an alien is made in front of him by CreateAlienBot, the same call the game's own cheat uses. What he does about it is all his own: his own search for a target, his own aim, his own gun. All this file does is keep
// him alive, keep the camera behind him so that he can be seen, and count. aliens= makes more than one, the next a couple of seconds after the last one dies, because one alien is over in about a second, whatever the
// frame rate: the game's clock is real time. The run ends a few seconds after the last one dies, or when frames= runs out, and the log and the result line say which. A network game refuses it.
//
// A fight with someone who can't die can go on for ever, in a way the game never has to deal with, so two things keep it moving. He keeps his courage, because a marine who runs out of it only tries to run, and the first
// run with five aliens ended with him standing still, not firing, being bitten for four minutes. And if the alien hasn't been hurt for a while, that fight has stalled: the log says so, the alien is taken away, and the next
// one comes. The result line counts those as stalled=, so a run that did that can't be mistaken for one where he won them all.
//
// WATCHING AN ALIEN. watch=alien is a fight he doesn't take part in, for filming the way an alien takes to reach him. alienat=x,y,z makes the alien just
// above that place, and standat=x,y,z has him stand at another, both in the level's own millimetres. holdfire=yes has him take nothing as a target, so the
// alien reaches him. The camera follows the alien from one side, a few metres off and a little above, so that a film shows it on the floor, up a wall or
// across a ceiling. watchfrom=eyes keeps the camera at his own eyes instead, turned to look at the alien, to see it come as a player would. When it's made, the log says whether its room and his can see each other, because a way planned for an alien may need that. Once a
// second the log says where it is, what it's doing, which kind of surface it's on and how far it is from him. The run ends a few seconds after its first blow
// lands on him, or when frames= runs out, and the result line says how long it took and how many metres it went on each kind of surface.
//
// A FLARE. flare=yes has him throw a flare as each hold starts, through the same call as the key, so that a picture and a film can show what a flare's light does to the room. It's a run that looks round and
// nothing else, and never one that compares what's on the screen. The game allows only a few at a time and throws no more past that, without saying so, and that's why the result counts the ones that really went.
//
// A CLOAKED PREDATOR. cloak=yes makes one 4 m in front of him as each hold starts (the nearest place with room round it and a clear view, when that one has none), and sets it cloaking the way the game starts a cloak, so that a picture shows
// what a cloaked model looks like on the card. It does what any Predator does after that, and he takes no notice of it. One at a time: a hold that starts while the last one is still in the level makes no other. It's a run that looks round and
// nothing else, and never one that compares what's on the screen. The log says where each was made or why none was, and the result counts them.
//
// A PLOT FILM. plotfilm=121 fires the level's plot message 121 as the first hold starts, through the call a mission's message makes (StartTriggerPlotFMV), so that a level's film screen (a picture named triggered_plot, in Area52 and the
// like) plays FMVs/message121.smk, and a picture shows it. A level with no such screen, or no such file, plays nothing, and says so in the log, and the result says whether the film was playing. wall= can't stand him in front of the
// screen in Area52 (it only looks at the polygons of rooms with no behaviour of their own, and a run of 2026-12-15 found none named triggered_plot there), so plotfilm= does it itself when there is no wall=: when he has settled where the level put him,
// it looks at the polygons of every room and of every object that is awake, stands him in front of the biggest one that shows the screen's picture, he settles again facing it, and the views are a wall='s. It says what it found, and refuses (the level ends,
// kHudsonExitNoSuchWall) with no film screen, with none to stand in front of, or with a wall in the way of his view of it; with more than one screen it says so and takes the biggest. With wall= given, wall= puts him where it says.
// It's a run that looks round and nothing else.
//
// SHOWING THE WINDOW. A run's window stays out of the way: it can't be activated and has no taskbar button. show=yes is for someone watching or recording: it opens as a normal game's window does and comes to the front, and Alt+F4 closes it.
// It writes where the window is to hudson-window.txt as it goes, for someone who can't see it.
//
// THE SIZE. A run is 1280x720, so that one run compares with the last. size= can ask for 1600x900, 1920x1080 or 2560x1440, and for the HUD's pictures 640x480, 1024x768 or 3440x1440, and 320x240 for a film of a whole level inside the film file's 2 GB. A run sharing the machine is 1920x1080 unless it says otherwise or saves pictures, because someone may be watching, and it gives way
// to 1280x720 if that doesn't fit the main screen. The result line says what size it really was.
//
// READING WHAT HE SEES. vision=check reads the frame's three surface pictures once in each hold, and says in the log what's missing, with the polygon it's on. hudson_vision.h says what it counts. It stops the game for a moment each view, so such a run says nothing about timings.
//
// THE STATIC SCENE ROUTE. A route that's switched on and one that said no look the same on the screen, so the result says how many frames of the level drew walls from the fixed buffer, out of how many asked. With the
// route's switch off, that's 0/0. tools/hudson/run-hudson.ps1 turns the switch on with -Static.
//
// WHICH LEVEL. level= is the exact name of any of the game's own levels: a marine's, a Predator's, an Alien's, or a multiplayer or co-op one. He's a marine wherever he is, the way the game's own cheat menu lets a player be any species on any level. What a level expects of its player
// can be wrong for him: a level for an Alien has places only an Alien can reach. A tour puts him in rooms, so it doesn't care, but a walk might.
//
// IN A NORMAL GAME NONE OF THIS RUNS. It needs -dev and -hudson, each as a word on its own. Without both, HudsonRunIsOn is false from start to finish, and every place in the game that asks it carries on as if this
// file weren't there.
//
// Only two small places here touch the shadow code: Hudson_SetTheMode, and what reads the mode back. Leave those out, and a run can be added to a local build of an older branch, to compare with.

#include "3dc.h"
#ifdef USE_D3D9   // (Modified 2026-12-15 for the AvP port: pictures taken from a card are the Windows renderer's; a run with no screen takes none)
#include "plain_write_picture.h"   // a picture is written only through plain_write.h, never through a link (card 6, Tao 1)
#endif
#include "plain_write.h"   // a file is written only through PlainWrite_FOpen, never through a link (card 6, Tao 1)
#include "inline.h"
#include "module.h"
#include "strategy_def.h"
#include "gamedef.h"
#include "logstring.h"
#include "ConfigFile.h"
#include "psnd.h"
#include "psndplat.h"
#include "detaillevels.h"
#include "networking.h"
#include "relay_list.h"   // yespage=: HudsonTest_RelayListShowsTheYesPage (added 2026-11-10)
#include "enet/enet.h"
#include <psapi.h>
#ifdef USE_D3D9
#include "d3_func.h"
#endif
#include "bh_types.h"

#include "targeting.h"
#include "weapons.h"
#include "pldghost.h"
#include "pldnet.h"
#include "platform_time.h"

// The game's own number for this machine in a net game (the net code sets it).
extern NetID AvPNetID;
// The game's record of the room (module) the player is in, which the aliens' trail-following reads. A run moves it with the player.
extern MODULE *playerPherModule;
// The name of the level that is loaded, from the game.
extern char LevelName[];
// The game's own removal of an object that a player has picked up. A walk's "pickup" step calls it for the object it is told to pick up.
extern void RemovePickedUpObject(STRATEGYBLOCK *objectPtr);
extern bool NetLoopbackOnly;                                        // networking.cpp
extern bool Net_AllowOneRemoteRelay(const char *address);           // networking.cpp: the one relay beyond this machine a run with net= may use
extern uint32_t Net_RemoteRelayAddress();                           // networking.cpp: the one address that let through, 0 if none
extern int MultiplayerEpisodeForEnvironment(int environment);       // env_info.cpp
extern bool OnlineHost_AskWaiting(char *safeName, size_t size, int *secondsLeft); // online_screens_page.cpp: a player waiting to be let in
extern void AvP_TriggerInGameMenus(void);                           // menus.cpp: the menu Esc brings up in a game
extern int InGameMenusAreRunning(void);                             // menus.cpp
#include "dynblock.h"
#include "bh_marine.h"
#include "bh_predator.h"
#include "bh_corpse.h"
#include "npc_ghosts.h"
#include "bh_platform_lift.h"
#include "bh_xeno.h"
#include "bh_queen.h"
#include "bh_facehugger.h"
#include "bh_agun.h"
#include "bh_alien.h"
#include "bh_ais.h"
#include "equipment.h"
#include "los.h"
#include "extents.h"
#include "player.h"
#include "view_switches.h"
#include "pvisible.h"
#include "pheromone.h"
#include "pfarlocs.h"
#include "alien_ways.h"   // AlienWays_PlaceOf, for the per-alien lines (added 2026-11-11)
#include "floor_is_lava.h"   // floorislava=off: the console's own FLOORISLAVA OFF (added 2026-11-11)
#include "stock_flags.h"     // stock=yes, and every flag's state in the log (added 2026-11-20)
#include "savegame.h"        // save=: SaveGameRequest, the save the console's QUICKSAVE asks for (added 2026-11-23)
#include "debug_view.h"      // normals=yes, wireframe=yes: the debug views, render only (added 2026-11-20)

extern int WireFrameMode;      // d3d_render.cpp: Rebellion's own WIREFRAMEMODE (1 the environment, 2 the objects, 3 both)
extern int NormalLinesOn;      // d3d_render.cpp: the NORMAL LINES view (normal_lines.h), J with -dev
#include "hudson_vision.h"
#include "hudson_video.h"
#include "shoulder_lamp.h"

void ShadowLights_ForTheResult(char *line, int size);   // kshape.cpp

// lampat=wide: about a marine's shoulder width out from his eyes, and a bit up, in millimetres
static const float kHudsonLampWideAcross = 500.0f;
// How far above his eyes, in millimetres, the lamp is put when lampat=wide.
static const float kHudsonLampWideUp = 200.0f;
#include "hudson_video_writer.h"
#include "surface_pictures.h"
#include "shadow_shoot.h"
#include "TextureManager.h"
#include "FmvCutscenes.h"   // plotfilm=: the level's film screens (FMVTexture), to stand in front of one
#include "hudson.h"
#include "load_shape.h"
#include "hudson_plan.h"
#include "hudson_clock.h"   // HudsonClock::Now: the clock the timed steps count on
#include "avpx_data.h"      // waterwatch=: AvPxSnowCard_MeasuredWaterAt, the water at a place as the developer's measure last read it
#include "water_flow_tell.h"   // and what it gives: AvPxFlowWaterAt
#include "snow_tint.h"        // the shots' second picture: AvPxSnowAlphaTest_On, the colour test view
#include "render_seam.h"    // RenderSeam_FixedTime: -renderfixedtime
#include "hudson_lanes.h"   // lanes=yes, the lane probe (added 2026-11-19)
#include "custom_maps.h"
#include "test_run_start.h"   // mapstarts=any: the word for where the map started the player
#include "hmodel.h"
#include "weapon_hooks.h"
#include "weapon_revolver.h"
#include "static_scene.h"
#include "hudson_strategies.h"
#include "avpx_parent.h"   // AvPxParent_IsChild: which objects follow a track object, for Hudson_TrackSoundPlaced
#include "level_events.h"
#include "coop_reach.h"
#include "hudson_nav.h"
#include "pmove.h"
#include "env_info.h"
#include "level_lists.h"
#include <map>
#include <utility>
#include "pldnet.h"
#include "pldghost.h"
#include "hudson_nav_plan.h"
#include "hudson_play.h"
#ifndef USE_D3D9
#include "platform_gl.h"            // PlatformGL_IsReady, PlatformGL_Size: whether there is a window with a context to read a frame from
#include "platform_gl_readback.h"   // PlatformGL_ReadFrame: the frame OpenGL has drawn, for the film
#include "screen_save_gl.h"         // ScreenSaveGL_ToFile: the screen as it is now, in a PNG file (the game's own, shared with the picture at a frame)
#endif

#ifndef USE_D3D9
// What a run with no graphics card needs of Direct3D's description of a surface: the film's size, kept and handed on, and never read from a card (Modified 2026-12-15 for the AvP port: a system with no Direct3D)
struct D3DSURFACE_DESC
{
	unsigned int Width;
	unsigned int Height;
	unsigned int Format;
};
#endif

#include "render_tripwire.h"   // Headless: a run with no screen keeps no picture and no film (added 2026-12-03 for the AvP port)

#include <math.h>
#include <process.h>
#include <stdio.h>
#include <string.h>
#include <algorithm>
#include <map>
#include <string>
#include <vector>
#include "os_header.h"

// The commit this was built from, for the result. This file isn't in the repository, and nothing in the repository writes it: whoever builds the game can make avpx/engine/core/build_commit.h with one line,
// #define AVP_BUILD_COMMIT "abc1234". Without it the result says "not known". tools/hudson/run-hudson.ps1 also keeps a fingerprint of the exe, which is right whatever this says.
#if __has_include("build_commit.h")
#include "build_commit.h"
#else
#define AVP_BUILD_COMMIT "not known"
#endif

#include "echo_sense.h"   // EchoSense_Always: the echo sense's scripted runs stamp their films with the frame and the vision mode
#include "vision.h"       // CurrentVisionMode
#include "sun_light.h"    // SunLight_WayNow: looksun= turns him to the sun

extern int MarineEpisodeNamed(const char *name);   // env_info.cpp
extern int BuiltInEnvironmentNamed(const char *name);   // env_info.cpp
extern bool MirroringActive;                       // kshape.cpp
extern int DrawFullBright;                         // kshape.cpp: the game's own switch for drawing everything fully lit
extern HWND hWndMain;                              // win_proj.cpp
extern BOOL ForceLoad_Marine;                      // npcsetup.cpp
extern BOOL ForceLoad_Alien;                       // npcsetup.cpp
extern BOOL ForceLoad_Predator;                    // npcsetup.cpp
extern BOOL ForceLoad_Xenoborg;                    // npcsetup.cpp
extern BOOL ForceLoad_Hugger;                      // npcsetup.cpp
extern BOOL ForceLoad_SentryGun;                   // npcsetup.cpp
extern char *ModuleCurrVisArray;                   // which rooms the game has up just now, by each room's number
void CreateAlienBot(VECTORCH *Position, int type); // bh_alien.cpp. Type 0 is an ordinary alien
SECTION *GetNamedHierarchyFromLibrary(const char *rif_name, const char *hier_name); // projload.cpp
void MakeMatrixFromDirection(VECTORCH *directionPtr, MATRIXCH *matrixPtr); // weapons.cpp
extern VIEWDESCRIPTORBLOCK *Global_VDB_Ptr;        // the camera
extern int ToyShadowsMode;                         // d3d_render.cpp: the view being shown, and 0 is the one called OFF, with no shadow pass at all
extern int ModuleArraySize;                        // how many rooms the level has
extern int GlobalFrameCounter;                     // the game's frame count, stamped under a film's clock (added 2026-12-03 for the AvP port)
void ViewSwitches_AskLighting(int choice);         // d3d_render.cpp: the way the game's commands and menu ask
bool ViewSwitches_MainDrawWentThroughHeights();    // d3d_render.cpp

// THE CLOCK THE TIMED STEPS COUNT SECONDS ON (added 2026-12-15 for the AvP port; hudson_clock.h says why): the wall clock, except under -renderfixedtime, where every frame counts
// as 16 ms, so the step that is "at second 9" is at the same frame in every program. A gun= run's steps and the crouch's, the mirror pictures, and each hold's length (holdseconds=) read it
static DWORD HudsonRunClock()
{
	static uint32_t last = 0;

	return HudsonClock::Now(RenderSeam_FixedTime, GlobalFrameCounter, (uint32_t)Platform_TickCount(), &last);
}

// True from the moment a run's own start reads its plan and accepts it, to the end of the process. Every Hudson_ function checks it first, so that outside a run each does nothing.
bool HudsonRunIsOn = false;
// break=prisms (hudson_plan.h): the shadow prisms are not sent to the graphics card, so that the vision check can be seen to notice. The renderer reads it.
bool HudsonBreaksPrisms = false;
// True when the plan visits rooms (rooms=): the run's marine is then in the level, and the game's code leaves him to the run.
bool HudsonMarineIsOn = false;
// True when the level's aliens and marines are kept still for a gun run that has an alien or a marine to hit, and for the flame rate test, so that only what is being measured changes. The game's keeping-still code reads it.
bool HudsonPeopleStandStill = false;
// deathway= (hudson_plan.h): the number, on the game's list of deaths, of the one way every creature dies, or -1 to leave the way to the game. The game's creature code reads it.
int HudsonWayOfDying = -1;
// True only in a run that asked for a fight (combat=). Then nothing in the world is kept still, and the marine can have a target like any other. The game's marine and keeping-still code read it.
bool HudsonWorldIsLive = false;
// still=yes (hudson_plan.h): on a walk, or a look at the sun with no walk, the level's own creatures are kept still. The game's keeping-still code reads it.
bool HudsonWalkKeepsStill = false;
// holdfire=yes (hudson_plan.h): in a watched fight he never fires, so that the alien gets to him. The game's marine code reads it.
bool HudsonMarineHoldsFire = false;
// True when the lane probe (lanes=, hudson_lanes.h) keeps the level's own creatures still and lets only its own alien move. It stays off for lanes=watch with no supply, where nothing is kept still.
bool HudsonLanesAreOn = false;

// How often the watchdog thread wakes to look at the run, in milliseconds.
static const DWORD kWatchdogLooksEveryMilliseconds = 50;
// The name of the folder, beside the program, that a run writes into.
static const char kRunFolderName[] = "HudsonRun";
// The name of the file in which a run says how it ended (WriteResult).
static const char kResultFileName[] = "hudson-result.txt";
// The name of the file in which a run notes its window's size and place, one line each time it is written.
static const char kWindowFileName[] = "hudson-window.txt";

// These count frames, which go by at whatever speed the machine manages until a run has a fixed clock. So a moment here is a different time on a different machine, and that's fine: it only has to be long enough.
static const int kFramesToSettle = 30;         // how long he has to stand still facing the right way before a hold starts
static const int kMostFramesToSettle = 20000;  // more than this and he isn't going to
static const int kFramesForACase = 60;         // how long each way of drawing is held. A new way of drawing takes a frame or two to settle in, and the picture comes half way through
static const int kMostCornersOfAWall = 8;      // more corners than the game's polygons have
static const int kEndOfCorners = -1;           // what ends a polygon's list of corners
static const DWORD kMostMillisecondsToSettleOnATour = 10000;   // someone is watching, and one bad room shouldn't hold up the rest
static const DWORD kMostMillisecondsToSettle = 30000;          // with one room there's nothing else to go on to, but a long turn takes seconds, so this is plenty
static const DWORD kMillisecondsBetweenSettlingReports = 5000; // nothing else goes in the log while he's settling, so a stuck run would look like a slow one
static const int kPlayerFollowsEvery = 500;    // how far he walks before the player is moved to where he is: half a metre
static const int kStillIsWithin = 8;           // how far he can drift from one frame to the next and still be standing still: 8 millimetres

// A fight is for someone to watch, so these are real time and not frames, which go by faster on a faster machine.
static const DWORD kMillisecondsBeforeTheAlien = 3000;   // long enough to see him standing there first
static const DWORD kMillisecondsBetweenAliens = 2000;    // long enough to see that one's down before the next
static const DWORD kMillisecondsAfterTheKill = 5000;     // long enough to see what's left
static const DWORD kMillisecondsBeforeAFightHasStalled = 20000;   // the longest the first run went between hurting an alien and hurting it again, in a fight that went on to end, was under 7 seconds
static const int kBlowsToLog = 20;              // enough to show they're landing, and the result line has how many there were
// How many frames go by between one fight line and the next in the log.
static const int kFramesBetweenFightReports = 60;
static const int kAlienDistances[] = { 7000, 5000, 3000 };   // how far from him to try to make it, in millimetres, furthest first, so that he has time to see it coming
// How many directions are tried, one after another, when looking for a clear spot to make an alien (a full turn divided in this many).
static const int kWaysToTryForTheAlien = 8;
static const int kRoomBehindTheAlien = 1000;    // it needs somewhere to stand, so the way has to stay clear this far past it
static const int kChestHeight = 800;            // how far above where he stands to look from, so that a look along the floor doesn't hit the floor
// How far behind the marine, in millimetres, the camera stands when it films him from behind.
static const int kCameraBehindHim = 2500;
static const int kCameraAboveHisEyes = 400;     // the game adds eye height itself, later on. This is only to see over his shoulder
static const int kCameraOffAWall = 200;         // how far short of a wall the camera stops, so that it doesn't see through it

// The plan that this run is doing: what it was told to do on the command line, once read and checked (HudsonPlan_Read).
static HudsonPlan plan;
// Where the player was last moved to follow the marine, so it is moved again only after he has walked kPlayerFollowsEvery on.
static VECTORCH playerFollowedTo = { 0, 0, 0 };
// The words of the plan's refusal if it could not be read or was not allowed, and 0 if it was accepted.
static const char *refusalFromReading = 0;
// The marine episode number of the level the plan names, which the game wants for its briefing and statistics. -1 before it is known.
static int episode = -1;
// The number of the built-in environment (level) the plan names, or -1 before it is known or when the plan names none.
static int environment = -1;
// Where the custom map the plan names (custommap=) is in the game's list of custom maps, or -1 when there is none.
static int customMapPlace = -1;
// custommap=: how far the run got with its map, for the result (custommap_stage) and for levelstart=: "listed" once the game finds it as the
// Custom maps page does, "page" once the page is shown with it chosen, "starting" once the menus start the level, "inlevel" at the level's first
// frame. One word at a time, set on the game's thread and read on the watchdog's, so a pointer to a fixed word is all that's shared (#229)
static const char *volatile customMapStage = "none";
static int menuReadMaps = 0, menuReadSums = 0, menuReadPictures = 0;   // menuread=all: the maps the page listed, and of them, those whose sum and picture it read
// When the run started, by the machine's tick clock in milliseconds. The watchdog measures the run's time limit from it.
static DWORD startedAt = 0;

// The code the process ends with: kHudsonExitFinished until something that ends the run sets another.
static int exitCode = kHudsonExitFinished;

// The smoke test: see Hudson_SmokeTest. Each level, and each restart, has one. The first failure on any level is what the run says.
static bool smokeIsOver = false;
// True on the frame after the smoke test has its verdict, because its picture is taken at the end of that frame.
static bool smokeIsFinishing = false;
// True when the joiner was moved over to the host because they started too far apart to see each other. It is moved back at the end.
static bool smokeWentOver = false;
// When someone else first appeared in the game, by the tick clock, or 0 before that. The time a body may take to come is counted from it.
static DWORD smokeWaitingSince = 0;
// When the other player's body was first seen, by the tick clock, or 0 before that.
static DWORD smokeSawThemAt = 0;
// Where the joiner stood before the smoke test moved the joiner next to the host, so the joiner can be put back.
static VECTORCH smokeCameFrom;
// How many levels have passed the smoke test so far in this run, for the result.
static int smokeLevelsPassed = 0;
// True once the smoke test has passed on the level now being played.
static bool smokePassedThisLevel = false;
// The words of the first smoke test failure of the run, or empty, for the result.
static char smokeFailure[160] = "";

// Forgets the last smoke test so that the next level, or a restart, has one of its own.
static void Hudson_SmokeTestStartsAgain()
{
	smokeIsOver = false;
	smokeIsFinishing = false;
	smokeWentOver = false;
	smokeWaitingSince = 0;
	smokeSawThemAt = 0;
	smokePassedThisLevel = false;
}
// The frames each second this run has averaged, leaving out any gap of a second or more (a level loading or a film playing), or 0 before any were timed. Declared here, defined further down.
static double FramesEachSecondReached();
// How many frames the game has finished since the run began. The watchdog reads it from another thread.
static volatile LONG framesDone = 0;
static volatile LONG resultIsWritten = 0;     // only the first to end the run gets to say how it ended
static volatile LONG resultIsOnDisk = 0;      // and this says it has finished saying it
static volatile LONG levelHasEnded = 0;       // set by EndTheLevel: what the run does in the level (walk, gun, play, the frames watch) stops then
// How many of those frames the game's window had the focus for, for the result.
static volatile LONG framesWithTheFocus = 0;
// Where the mouse pointer was when the run started, to say at the end whether it has moved.
static POINT mouseAtStart = { 0, 0 };
// True when mouseAtStart could be read. Windows will not say where the pointer is if the screen is locked.
static bool mouseAtStartIsKnown = false;

// Where the run's marine is in what the run does with him. A run goes through these in order, and a plan may skip some.
enum MarineStage
{
	kMarineNotMade,
	kMarineSettling,
	kMarineHolding,
	kMarineWalking,    // nav= is taking him through the level: see hudson_nav.cpp
	kMarineFighting,
	kMarineAfterTheKill,
	kMarineFinished
};

// What has become of the alien the run made: not yet made, alive, dead, or taken away because the fight stalled.
enum EnemyState
{
	kEnemyNotMade,
	kEnemyAlive,
	kEnemyDead,
	kEnemyTakenAway
};

// Which of the MarineStage steps the run is in now.
static MarineStage marineStage = kMarineNotMade;
// The game's name for the marine the run made, which finds him again in the level's list.
static char marineName[SB_NAME_LENGTH] = { 0 };
// Where the marine was at the end of the last frame, so the log can say where he was last seen when he is gone.
static VECTORCH marinePlaceLastFrame = { 0, 0, 0 };
// Which view of the room the run is on (counting from 0): the camera's way of looking at the place he stands.
static int viewNow = 0;
// When he was last put at a view and began to settle, by the tick clock.
static DWORD settlingSince = 0;
static long framesSettling = 0;   // the frames since he was last put at a view and began to settle (MillisecondsSettling)
// When the log last said that he was still settling.
static DWORD lastSettlingReportAt = 0;
static VECTORCH toldToFaceFrom = { 0, 0, 0 };   // where he was when he was last told which way to face
// When the present hold began, by the run's clock. A hold is the time the marine stands at a view while its picture is taken.
static DWORD holdStartedAt = 0;
// True once the hold's picture has been taken, so that it is taken once.
static bool pictureTakenThisHold = false;
// How many flares the run threw (the plan's flares), for the result.
static long flaresThrown = 0;
static long cloakedPredatorsMade = 0;   // cloak=yes: how many were really made
static STRATEGYBLOCK *cloakedPredatorMade = 0;   // the last one made, to know whether it is still in the level
static int plotFilmState = 0;   // plotfilm=: 0 not fired, 1 fired and the film was playing, 2 fired and it was not
// save= (SaveIfItIsTime): what came of the save, and the save file's name (its last part only: the folders are the player's), for the result
static const char *saveSaid = "not-yet";
// The last part of the save file's name that save= made, or empty before it did, for the result.
static char saveFileName[MAX_PATH] = { 0 };
// loadat= (LoadIfItIsTime): what came of the load, for the result (AvP #419; added 2026-12-08 for the AvP port)
static const char *loadSaid = "not-yet";
// saveafterload= (SaveAfterLoadIfItIsTime): what came of the second save and its file's name, and when loadat='s load ended (added 2026-12-22 for the AvP port)
static const char *saveAfterLoadSaid = "not-yet";
// The last part of the second save file's name (saveafterload=), for the result.
static char saveAfterLoadFileName[MAX_PATH] = { 0 };
// When load= finished loading, by the tick clock, or 0 before then. saveafterload= counts its wait from it.
static DWORD loadEndedAt = 0;
// The way he was told to face, across the level: its x part, as a length from where he stands. With wantedZ.
static int wantedX = 0;
// The way he was told to face: the z part of it (see wantedX).
static int wantedZ = 0;
// How many frames the marine has been in the stage he is in now.
static int framesInThisStage = 0;
// How many frames in a row he has stood still and faced the way he was told. kFramesToSettle of them settle him.
static int framesSettled = 0;
// Which way of drawing is being held now, as a number in the plan's list of ways to compare.
static int caseNow = 0;
// The wall being looked at: the x part of the direction from the floor spot to it.
static int wallTowardsX = 0;
// The wall being looked at: the z part of that direction.
static int wallTowardsZ = 0;
// The x of the floor spot in front of the wall where the marine stands.
static int wallStandX = 0;
// The z of the floor spot in front of the wall where the marine stands.
static int wallStandZ = 0;
// How many rooms the run has reached on its tour. Another thread reads it for the result.
static volatile LONG roomsReached = 0;
// How many views the run has finished, each the camera's way of looking at one place. Another thread reads it for the result.
static volatile LONG viewsDone = 0;
// How many pictures the run has saved. Another thread reads it for the result.
static volatile LONG picturesSaved = 0;
// True when a picture of the screen is to be taken at the end of this frame (Hudson_TakePictureIfDue).
static bool pictureIsDue = false;
// The name of the picture due, when the shots asked for it (TakeTheShots, below); empty for every other picture, named by the run's kind
static char shotPictureName[48] = { 0 };
// True when the checks of what is drawn (vision=) are to be made at the end of this frame.
static bool visionIsDue = false;
// True once the vision checks have been made in this hold, so that they are made once.
static bool visionTakenThisHold = false;
// The vision counters, one count each for the result line (see hudson_vision.h for what each counts). This one is how many views were checked.
static LONG visionViews = 0, visionReadsFailed = 0, visionMirrored = 0, visionNoNormal = 0, visionNoDistance = 0, visionHoles = 0, visionNothingDrawn = 0, visionRaysAgree = 0, visionRaysCompared = 0, visionNoShadows = 0, visionScreenDiffers = 0, visionScreenCompared = 0, visionScreenTooDark = 0, visionDoorRaysAgree = 0, visionDoorRaysCompared = 0, visionRaysAtBacks = 0, visionHolesAtBacks = 0;

// The fight. The ones another thread can read are for the result line, which can be written from there.
static char alienName[SB_NAME_LENGTH] = { 0 };
static char otherAlienNames[kHudsonMostTogether - 1][SB_NAME_LENGTH];   // together=: the aliens made with the first one. See "WATCHING AN ALIEN"
// How many of the other aliens of a together= fight have been made so far.
static int otherAliensMade = 0;
static VECTORCH togetherFirst;          // where the first was made, which the others are made round
static DWORD togetherFirstAt = 0;       // when, by this machine's clock
static int togetherTried = 0;           // how many of the others have had their turn, made or not
// True once the log has said how many aliens a together= fight made.
static bool togetherSaidHowMany = false;

// What a watched fight has found so far: see "WATCHING AN ALIEN", further down.
enum WatchSurface
{
	kWatchFloor,
	kWatchWall,
	kWatchCeiling
};

// When the watch of the present alien began, by the tick clock.
static DWORD watchStartedAt = 0;
static DWORD watchFirstBlowAt = 0;          // 0 until the alien's first blow lands on him
// How many whole seconds of the watch the log has already said something about.
static int watchSecondsLogged = 0;
// Where the alien was the last time it was looked at, to count how far it has moved since.
static VECTORCH watchLastPlace;
// True once watchLastPlace has a place in it.
static bool watchHasLastPlace = false;
static LONG watchMillimetres[3] = { 0, 0, 0 };   // how far it went on each kind of surface, by WatchSurface
static LONG watchReachedMilliseconds = -1;       // how long after it was made its first blow landed, or -1
static LONG watchRoomsSeeEachOther = -1;         // 1 if his room and the alien's are the same or either is visible from the other when it's made, 0 if not, -1 before
static char watchAlienName[SB_NAME_LENGTH];      // the watched alien's own name, so only its own blows count as its (added 2026-11-11)
// True once watchAlienName has the watched alien's name.
static bool watchAlienNamed = false;
// The alien whose claw is landing right now (Hudson_AlienStrikes), or none: set just before its damage and cleared just after, on the game's
// thread, so a blow is put down to the alien that struck it (added 2026-11-11 for the AvP port)
static const STRATEGYBLOCK *strikingAlien = 0;

// The words the log uses for the three kinds of surface, in the order of WatchSurface.
static const char *const kWatchSurfaceWords[3] = { "floor", "wall", "ceiling" };
// Which EnemyState the alien is in. Another thread reads it for the result.
static volatile LONG enemyState = kEnemyNotMade;
// 1 once the marine has taken the alien as the thing he shoots at, for the result.
static volatile LONG tookTheAlienAsATarget = 0;
// How many shots the marine has fired in the fight, counted from the fall of his clip, for the result.
static volatile LONG shotsFired = 0;
// How many times the alien was hurt, for the result.
static volatile LONG timesItWasHurt = 0;
// How many blows of the alien's have landed on him, for the result.
static volatile LONG blowsOnHim = 0;
// How many times acid has landed on him, for the result.
static volatile LONG acidOnHim = 0;
// How many aliens have been killed in the fight, for the result.
static volatile LONG aliensKilled = 0;
// How many fights ended because nobody was hurt for kMillisecondsBeforeAFightHasStalled, for the result.
static volatile LONG fightsStalled = 0;
// When the alien was last hurt, by the tick clock. A fight with nothing hurt for too long counts as stalled.
static DWORD alienLastHurtAt = 0;
// How many aliens the run has made in the fight so far.
static int aliensMade = 0;
// True once the marine has taken the alien that is now in the level as his target.
static bool thisAlienIsHisTarget = false;
// How many rounds were in his clip at the end of the last frame, so a fall in it counts the shots.
static int clipLastFrame = 0;
// The alien's health at the end of the last frame, so a fall in it counts as being hurt.
static int alienHealthLastFrame = 0;
// When the present part of the fight began (the wait before the alien, or the time after the kill), by the tick clock.
static DWORD thisPartOfTheFightStartedAt = 0;
// True once the log has said that the first shot was fired.
static bool saidTheFirstShot = false;
// The name for the next fight picture to be saved, made from the alien's number and what the picture shows.
static char fightPictureName[32] = { 0 };
static char walkPictureName[16] = { 0 };   // a walk's pictures: see "A WALK"

// What was really drawn at the end of the last frame, for the result, which another thread can be writing. Asking the game itself is only for the thread that draws. -1 is before there's been a frame.
static volatile LONG lightingDrawn = -1;
// 1 if shadows were drawn at the end of the last frame, 0 if not, or -1 before there was a frame.
static volatile LONG shadowsDrawn = -1;
// How many frames of the level had a static scene's walls drawn, as the static scene says it, for the result.
static volatile LONG staticFramesWithWalls = 0;
// How many frames of the level asked for the static scene, for the result.
static volatile LONG staticFramesAsked = 0;

// Is the mouse where it was when the run started? Windows won't say if the screen is locked, and then this doesn't guess.
static const char *WhereTheMouseIs()
{
	POINT mouseNow = { 0, 0 };

	if (!mouseAtStartIsKnown || !GetCursorPos(&mouseNow))
	{
		return "unknown";
	}

	return mouseNow.x == mouseAtStart.x && mouseNow.y == mouseAtStart.y ? "still" : "moved";
}

// What the graphics card was given, which is what counts: a size it won't take falls back to another by itself. A run stopped before the card was set up has no answer yet, and its size says 0x0.
// Whether this run has no screen. A system whose renderer draws nothing never has one; one with an OpenGL window has one unless -renderheadless says not (Modified 2026-12-15 for
// the AvP port: it was only the -renderheadless switch; then always true off Windows, until the Linux game got a window with a picture to keep)
static bool NoScreen()
{
#ifdef USE_D3D9
	return Headless;
#else
	return Headless || !PlatformGL_IsReady();
#endif
}

// Whether there is no frame to read for a film. A run with no screen has none. On Windows that is -renderheadless; elsewhere it is a program with no window
// and context to read from (Modified 2026-12-15 for the AvP port: the Linux game with an OpenGL window films itself, as a Hudson run on Windows does)
static bool NoFrameToRead()
{
#ifdef USE_D3D9
	return Headless;
#else
	return !PlatformGL_IsReady();
#endif
}

// The main screen's size, which a window asked for has to fit in. A run with no screen draws nothing, so any size fits it.
static int MainScreenWidth()
{
#ifdef _WIN32
	return GetSystemMetrics(SM_CXSCREEN);
#else
	return 1 << 30;
#endif
}

// The height of the main screen, which a window asked for has to fit in. A system with no screen of its own says a size no window can exceed.
static int MainScreenHeight()
{
#ifdef _WIN32
	return GetSystemMetrics(SM_CYSCREEN);
#else
	return 1 << 30;
#endif
}

#ifdef USE_D3D9
// The words "on", "off" or "unknown" for whether the graphics card waits for the screen's refresh before it shows a frame, as the game asked it, for the result.
static const char *WhetherItWaitsForTheScreen()
{
	if (d3d.d3dpp.BackBufferWidth == 0)
	{
		return "unknown";
	}

	return d3d.d3dpp.PresentationInterval == D3DPRESENT_INTERVAL_IMMEDIATE ? "off" : "on";
}

// The width of the back buffer the graphics card was given, or 0 when no card was given one.
static unsigned int ScreenWidthGiven()
{
	return d3d.d3dpp.BackBufferWidth;
}

// The height of the back buffer the graphics card was given, or 0 when no card was given one.
static unsigned int ScreenHeightGiven()
{
	return d3d.d3dpp.BackBufferHeight;
}
#else
// (Modified 2026-12-15 for the AvP port: there's no graphics card on a system whose renderer draws nothing, so nothing was given to one)
static const char *WhetherItWaitsForTheScreen()
{
	return "unknown";
}

// The width of the back buffer the graphics card was given, or 0 when no card was given one.
static unsigned int ScreenWidthGiven()
{
	return 0;
}

// The height of the back buffer the graphics card was given, or 0 when no card was given one.
static unsigned int ScreenHeightGiven()
{
	return 0;
}
#endif

// The word for the lighting that was drawn, as the result line says it, or "unknown" before a frame.
static const char *WordForLightingDrawn()
{
	return lightingDrawn < 0 ? "unknown" : Lighting_Word(lightingDrawn);
}

// "on", "off" or "unknown" for whether shadows were drawn, as the result line says it.
static const char *WordForShadowsDrawn()
{
	return shadowsDrawn < 0 ? "unknown" : shadowsDrawn ? "on" : "off";
}

// The word for what became of the alien, as the result line says it: dead, alive, stalled or none.
static const char *WordForTheEnemy()
{
	return enemyState == kEnemyDead ? "dead" : enemyState == kEnemyAlive ? "alive" : enemyState == kEnemyTakenAway ? "stalled" : "none";
}

// One line, beside the log, that a script can read. The first thing that ends the run writes it.
//
// Something can still go wrong after that: the result is written before the shutdown starts, and the shutdown can stick, or fail an assert. Then the file would go on saying exit=0 about a run that ended
// another way, so whatever comes later adds a line of its own, saying what really happened. The exit code Windows reports is always the last word.
// A run's film. See hudson_video.h. The file's name has the time in it, so that a run started by hand can't write over the last one. run-hudson.ps1 moves it to the folder it keeps a run in.
static char videoName[128] = { 0 };
// The film's counters for the result: how many pictures were taken for it, the time those took in total, and the longest one, in microseconds.
static volatile LONG videoGrabs = 0, videoGrabMicroseconds = 0, videoGrabWorstMicroseconds = 0;

// film=menus (hudson_plan.h): the film starts at the menus and is cut into clips, each named after the step that ends it
// (TakeVideoFrame). Only the game's own thread touches these. Added 2026-11-10 for the AvP port.
static char clipEndsAt[64] = "";   // the picture of the menus whose clip ends at the next frame given to the film (Hudson_SaveThePage)
static int clipNumber = 0;         // the clip being filmed, from 1
static char filmStamp[32] = "";    // when the first clip started: the same in every clip's name, so a run's clips sort together
static bool filmGivenUp = false;   // a clip didn't finish in time, so the writer can't start again, and the rest of the run has no film
// 1 once the log has said that the film writer stopped, and 1 once it has said that pictures were dropped, so each is said once.
static volatile LONG videoSaidItStopped = 0, videoSaidItDropped = 0;

// Says in the log, once each, that the film writer stopped, and that it fell behind and pictures were dropped.
static void SayIfTheVideoHasNews(const HudsonVideoFacts &facts)
{
	if (facts.stopped[0] != 0 && InterlockedExchange(&videoSaidItStopped, 1) == 0)
	{
		LogErrorString(std::string("video: ") + facts.why);
	}

	if (facts.dropped > 0 && InterlockedExchange(&videoSaidItDropped, 1) == 0)
	{
		char line[160] = { 0 };

		_snprintf(line, sizeof(line) - 1, "video: at frame %ld the writer has fallen behind and pictures are being dropped, so the film will have gaps", framesDone);
		LogString(line);
	}
}

// Every way a run ends comes through WriteResult, which calls this, so the film is always finished if it can be. If the writer is stuck, this stops waiting, and what was written so far can still be played.
static void FinishTheVideo(HudsonVideoFacts *facts)
{
	HudsonVideoWriter_Finish(kHudsonVideoFinishWaitMilliseconds);
	HudsonVideoWriter_GetFacts(facts);
	SayIfTheVideoHasNews(*facts);

	char line[400] = { 0 };
	long const grabs = videoGrabs;

	_snprintf(line, sizeof(line) - 1, "video: %s has %ld pictures in %lld bytes. %ld moments of the film had no frame from the game. Reading a frame back from the card took %.2f ms on average and %.2f ms at worst, %ld times", videoName[0] ? videoName : "no film",
		facts->written, facts->bytes, facts->noPicture, grabs ? videoGrabMicroseconds / 1000.0 / grabs : 0.0, videoGrabWorstMicroseconds / 1000.0, grabs);
	LogString(line);

	if (facts->dropped > 0)
	{
		_snprintf(line, sizeof(line) - 1, "video: this is not a clean recording: %ld pictures were dropped because the writer fell behind, so the film has gaps", facts->dropped);
		LogErrorString(line);
	}
}

// The first to end a run can take a while over it, because it finishes the film first. Anyone else ending it has to wait for that, or the game can end with the result not yet written, and a run that really finished looks as if it failed
// with no numbers. The wait has a limit, in case the first to end the run is itself stuck.
static void WaitForTheResultToBeOnDisk()
{
	DWORD const most = kHudsonVideoFinishWaitMilliseconds + 5000;
	DWORD const started = Platform_TickCount();

	while (!resultIsOnDisk && Platform_TickCount() - started < most)
	{
		Platform_Sleep(10);
	}
}

// net=: how far this one has got. See Hudson_NetSay.
static char netStage[160] = "it hasn't got as far as the network";

// Writes the result file, which says how the run ended, in one line a script can read. Only the first call writes it whole; a later one adds a line of its own, because what comes after can still change the story.
static void WriteResult(const char *howItEnded, int code)
{
	bool const isTheFirst = InterlockedExchange(&resultIsWritten, 1) == 0;

	char const *folder = GetSaveFolderPath();
	std::string const path = std::string(folder ? folder : "") + kResultFileName;
	char line[1024] = { 0 };   // room for every field, a watched fight's included, so that none at the end is cut off

	if (!isTheFirst)
	{
		WaitForTheResultToBeOnDisk();
		_snprintf(line, sizeof(line) - 1, "and_then=%s exit=%d", howItEnded, code);

		FILE *const laterFile = PlainWrite_FOpen(path.c_str(), "a");

		if (laterFile)
		{
			fprintf(laterFile, "%s\n", line);
			fclose(laterFile);
		}

		LogErrorString(std::string("hudson: ") + line);
		return;
	}

	HudsonVideoFacts videoFacts = {};

	if (plan.recordVideo)
	{
		FinishTheVideo(&videoFacts);
	}

	// Only in a run with a fight, so that the line from any other run stays as it was. A watched fight adds what it found: see "WATCHING AN ALIEN".
	char fight[300] = { 0 };

	if (plan.combatAlien && plan.watchAlien)
	{
		_snprintf(fight, sizeof(fight) - 1, " target=%s shots=%ld hits=%ld blows=%ld acid=%ld killed=%ld/%d stalled=%ld enemy=%s watch=alien reached_seconds=%.1f floor_m=%.1f wall_m=%.1f ceiling_m=%.1f rooms_see=%s",
			tookTheAlienAsATarget ? "yes" : "no", shotsFired, timesItWasHurt, blowsOnHim, acidOnHim, aliensKilled, plan.combatAliens, fightsStalled, WordForTheEnemy(),
			watchReachedMilliseconds >= 0 ? watchReachedMilliseconds / 1000.0 : -1.0, watchMillimetres[kWatchFloor] / 1000.0, watchMillimetres[kWatchWall] / 1000.0, watchMillimetres[kWatchCeiling] / 1000.0,
			watchRoomsSeeEachOther == 1 ? "yes" : watchRoomsSeeEachOther == 0 ? "no" : "unknown");
	}
	else if (plan.combatAlien)
	{
		_snprintf(fight, sizeof(fight) - 1, " target=%s shots=%ld hits=%ld blows=%ld acid=%ld killed=%ld/%d stalled=%ld enemy=%s", tookTheAlienAsATarget ? "yes" : "no", shotsFired, timesItWasHurt, blowsOnHim, acidOnHim, aliensKilled, plan.combatAliens, fightsStalled, WordForTheEnemy());
	}

	_snprintf(line, sizeof(line) - 1, "commit=%s level=%s frames_asked=%d frames_done=%ld seconds=%.1f rooms_asked=%d rooms_reached=%ld views_done=%ld pictures=%ld%s lighting=%s shadows=%s static_frames=%ld/%ld size=%ux%u vsync=%s focus_frames=%ld mouse=%s sound=%s machine=%s ended=%s exit=%d", AVP_BUILD_COMMIT, plan.level, plan.frames, framesDone,
		(double)(Platform_TickCount() - startedAt) / 1000.0, plan.rooms, roomsReached, viewsDone, picturesSaved, fight, WordForLightingDrawn(), WordForShadowsDrawn(), staticFramesWithWalls, staticFramesAsked, ScreenWidthGiven(), ScreenHeightGiven(), WhetherItWaitsForTheScreen(), framesWithTheFocus, WhereTheMouseIs(), SoundSys_IsOn() ? "on" : "off", plan.machineShared ? "shared" : "alone", howItEnded, code);

	FILE *const file = PlainWrite_FOpen(path.c_str(), "w");

	if (file)
	{
		fprintf(file, "%s\n", line);

		// Always, so that a result never has to be read as if a run went at the rate it asked for
		fprintf(file, "frames_each_second_asked=%d frames_each_second_reached=%.1f\n", plan.framesPerSecond, FramesEachSecondReached());

		// Walking and being put somewhere are two numbers, so that being put somewhere can't read as walking.
		if (plan.navModules > 0)
		{
			fprintf(file, "nav_asked=%d nav_walked_into=%d nav_moved_on=%d nav_pressed=%d nav_pressed_by_asking=%d nav_presses_that_did_something=%d\n", plan.navModules, HudsonNav_ModulesWalkedInto(), HudsonNav_TimesMovedOn(), HudsonNav_ThingsPressed(), HudsonNav_ThingsPressedByAsking(), HudsonNav_PressesThatDidSomething());

			// What a crossing is: the game says the level is over, and nobody died on the way. What it took goes next to it, so that one that needed a lot of help can't read as a clean one.
			HudsonNavEnding const ending = HudsonNav_HowItEnded();

			fprintf(file, "nav_crossed=%s nav_level_complete=%s nav_fatal_fall=%s nav_player_died=%s nav_put_into=%d nav_moved_on=%d nav_metres=%d nav_shuffled=%d nav_stepped_aside=%d nav_rescues_refused=%d nav_step=%d/%d\n", ending == kHudsonNavEndingCrossedTheMap ? "yes" : "no", AvP.LevelCompleted ? "yes" : "no", ending == kHudsonNavEndingFatalFall ? "yes" : "no", ending == kHudsonNavEndingPlayerDied ? "yes" : "no", HudsonNav_ModulesPutInto(), HudsonNav_TimesMovedOn(), HudsonNav_MetresWalked(), HudsonNav_TimesShuffled(), HudsonNav_TimesSteppedAside(), HudsonNav_RescuesRefused(), HudsonNav_StepNow(), HudsonNav_StepsInTheRoute());
		}

		if (plan.vision)
		{
			fprintf(file, "vision_views=%ld vision_mirrored=%ld vision_reads_failed=%ld vision_no_normal=%ld vision_no_distance=%ld vision_holes=%ld vision_nothing_drawn=%ld vision_no_shadows=%ld vision_rays_agree=%ld vision_rays_compared=%ld vision_door_rays_agree=%ld vision_door_rays_compared=%ld vision_rays_at_backs=%ld vision_holes_at_backs=%ld vision_screen_differs=%ld vision_screen_too_dark=%ld vision_screen_compared=%ld vision_shader=%s\n", visionViews, visionMirrored, visionReadsFailed, visionNoNormal, visionNoDistance, visionHoles, visionNothingDrawn, visionNoShadows, visionRaysAgree, visionRaysCompared, visionDoorRaysAgree, visionDoorRaysCompared, visionRaysAtBacks, visionHolesAtBacks, visionScreenDiffers, visionScreenTooDark, visionScreenCompared, SurfacePictures_ShaderUsedLast());
		}

		// Always, so that nobody has to guess whether a run had it
		// The size is written as hundredths by hand, so that a computer whose language writes 0,35 still writes 0.35 here
		int const lampSize = (int)(ShoulderLamp_SpotSize() * 100.0 + 0.5);

		fprintf(file, "lamp=%s lamp_kind=%s lamp_at=%s lamp_frames=%ld lamp_real_frames=%ld lamp_size=%d.%02d\n", plan.lampOn ? "on" : plan.lampBlink ? "blink" : "off", plan.lampReal ? "real" : "painted", plan.lampWide ? "wide" : "shoulder", ShoulderLamp_FramesDrawn(), ShoulderLamp_FramesAsARealLight(),
			lampSize / 100, lampSize % 100);
		fprintf(file, "flares_thrown=%ld\n", flaresThrown);
		fprintf(file, "cloaked_predators=%ld plot_film=%d plot_film_playing=%s\n", cloakedPredatorsMade, plan.plotFilm, plan.plotFilm == 0 ? "off" : plotFilmState == 1 ? "yes" : plotFilmState == 2 ? "no" : "not-yet");

		// save=: whether the game wrote its save (SaveIfItIsTime says each answer), only in a run that asked for one
		if (plan.saveAtSeconds != 0)
		{
			fprintf(file, "save=%s save_file=%s\n", saveSaid, saveFileName[0] ? saveFileName : "none");
		}

		// loadat= and loadatstart=: whether the game loaded that save (LoadIfItIsTime), only in a run that asked
		if (plan.loadAtSeconds != 0 || plan.loadAtStart)
		{
			fprintf(file, "load=%s\n", loadSaid);
		}

		// saveafterload=: whether the second save was written after the load, and its file (SaveAfterLoadIfItIsTime), only in a run that asked
		if (plan.saveAfterLoadSeconds != 0)
		{
			fprintf(file, "saveafterload=%s saveafterload_file=%s\n", saveAfterLoadSaid, saveAfterLoadFileName[0] ? saveAfterLoadFileName : "none");
		}

		// Always, like the lamp's. shadow_light_frames says whether it means anything: with shadows off, the shadow pass never ran.
		char shadowLights[320] = { 0 };

		ShadowLights_ForTheResult(shadowLights, (int)sizeof(shadowLights));
		fprintf(file, "%s\n", shadowLights);

		if (plan.netMode != kHudsonNetNone)
		{
			fprintf(file, "net=%s net_stage=%s\n", plan.netMode == kHudsonNetHost ? "host" : "join", netStage);

			// The one relay beyond this machine the run let through, by the address its name gave: a tester's own server's, never a player's.
			// ENet keeps the first of its four numbers in the lowest byte (see IsThisMachinesOwnAddress in networking.cpp).
			uint32_t const remoteRelay = Net_RemoteRelayAddress();

			if (remoteRelay != 0)
			{
				fprintf(file, "remote_relay_address=%u.%u.%u.%u\n", remoteRelay & 0xFFu, (remoteRelay >> 8) & 0xFFu, (remoteRelay >> 16) & 0xFFu, (remoteRelay >> 24) & 0xFFu);
			}

			if (smokeFailure[0])
			{
				fprintf(file, "smoke=failed: %s\n", smokeFailure);
			}
			else if (smokeLevelsPassed > 0)
			{
				fprintf(file, "smoke=passed on %d levels\n", smokeLevelsPassed);
			}
			else
			{
				fprintf(file, "smoke=failed: the run ended before it was done\n");
			}
		}

		if (plan.play)
		{
			char playLine[260];   // play_flares= made the line longer than 200

			HudsonPlay_ForTheResult(playLine, (int)sizeof(playLine));
			fprintf(file, "%s\n", playLine);
		}

		// custommap=: how far it got with the map, and with menuread=all what the page read (#229)
		if (plan.customMap[0])
		{
			fprintf(file, "custommap=%s custommap_stage=%s menuread=%s menuread_maps=%d menuread_sums=%d menuread_pictures=%d\n", plan.customMap, customMapStage,
				plan.menuReadAll ? "all" : "no", menuReadMaps, menuReadSums, menuReadPictures);
		}

		// mapstarts=any: where the map started the player, on a line of its own that only such a run has: a map with no start of either kind puts him at
		// 0, 0, 0, often outside every room, and the result says so
		if (plan.mapStartsAny)
		{
			fprintf(file, "mapstarts=any start=%s\n", TestRunStart_Word(CustomMaps_ATestRunsMapStart()));
		}

		// Always, so that nobody has to guess whether a run has a film, or where. run-hudson.ps1 changes this to where it moves the film to.
		fprintf(file, "film=%s\n", videoFacts.written > 0 ? (std::string(folder ? folder : "") + videoName).c_str() : "none");

		if (plan.recordVideo)
		{
			fprintf(file, "video_file=%s video_size=%dx%d video_frames=%ld video_dropped=%ld video_no_frame=%ld video_bytes=%lld video_stopped=%s video_grab_ms_average=%.2f video_grab_ms_worst=%.2f\n", videoName[0] ? videoName : "none", videoFacts.width, videoFacts.height, videoFacts.written, videoFacts.dropped, videoFacts.noPicture, videoFacts.bytes,
				videoFacts.stopped[0] ? videoFacts.stopped : "no", videoGrabs ? videoGrabMicroseconds / 1000.0 / videoGrabs : 0.0, videoGrabWorstMicroseconds / 1000.0);
		}

		fclose(file);
	}

	// A run that finished is no error, and the game's shutdown still has to write what's waiting. Anything else may be about to end without that shutdown, and an error goes to the disk at once, with
	// everything waiting ahead of it. So a log with "Error:" in it is a log with something to read.
	{
		char rate[96] = { 0 };

		// Asked for 0 means it asked for no cap
		_snprintf(rate, sizeof(rate) - 1, "hudson: frames each second: asked for %d, reached %.1f", plan.framesPerSecond, FramesEachSecondReached());
		LogString(rate);
	}

	if (code == kHudsonExitFinished)
	{
		LogString(std::string("hudson: ") + line);
	}
	else
	{
		LogErrorString(std::string("hudson: ") + line);
	}

	InterlockedExchange(&resultIsOnDisk, 1);
}

// Ends the run where it stands, with nothing more from the game. What's on the disk by now is all there is.
static void EndAtOnce(const char *howItEnded, int code)
{
	WriteResult(howItEnded, code);
	TerminateProcess(GetCurrentProcess(), (UINT)code);
}

// When frames stop with nothing on the log to say why, this says what Windows thinks the game's thread is doing. Holding a
// window by its title bar, or a menu on it, keeps that thread inside Windows, where no frame can start.
static const DWORD kFramesHaveStoppedAfterMilliseconds = 5000;
// The number of the thread the game runs on, so the watchdog can ask Windows what that thread is doing.
static DWORD gameThread = 0;
// The frame count the watchdog saw last time it looked.
static LONG framesLastSeen = 0;
// When the watchdog last saw the frame count change, by the tick clock.
static DWORD framesLastMoved = 0;
// True once the log has said that frames stopped, so it is said once for each stop.
static bool saidFramesStopped = false;

// Looks at whether frames are still coming. Says once in the log when none has for kFramesHaveStoppedAfterMilliseconds and what Windows thinks the game's thread is doing, and says when they come back.
static void WatchForFramesStopping()
{
	LONG const frames = framesDone;
	DWORD const now = Platform_TickCount();

	if (frames != framesLastSeen)
	{
		if (saidFramesStopped)
		{
			char line[100] = { 0 };
			_snprintf(line, sizeof(line) - 1, "hudson: frames came back at frame %ld, after %lu seconds", frames, (now - framesLastMoved) / 1000);
			LogString(line);
		}

		framesLastSeen = frames;
		framesLastMoved = now;
		saidFramesStopped = false;
		return;
	}

	if (saidFramesStopped || frames == 0 || levelHasEnded || now - framesLastMoved < kFramesHaveStoppedAfterMilliseconds)
	{
		return;
	}

	saidFramesStopped = true;

#ifdef _WIN32
	GUITHREADINFO state;
	memset(&state, 0, sizeof(state));
	state.cbSize = sizeof(state);
	bool const known = GetGUIThreadInfo(gameThread, &state) != FALSE;

	char line[300] = { 0 };
	_snprintf(line, sizeof(line) - 1, "hudson: no new frame for %lu seconds, at frame %ld. The game's thread: %s, moving or sizing its window %s, in a menu %s, its window minimised %s, the mouse held by its window %s",
		(unsigned long)(kFramesHaveStoppedAfterMilliseconds / 1000), frames, known ? "known" : "Windows wouldn't say",
		(state.flags & GUI_INMOVESIZE) ? "yes" : "no", (state.flags & (GUI_INMENUMODE | GUI_POPUPMENUMODE | GUI_SYSTEMMENUMODE)) ? "yes" : "no",
		IsIconic(hWndMain) ? "yes" : "no", (state.hwndCapture == hWndMain) ? "yes" : "no");
	LogString(line);
#else
	// No window on this system, so nothing of one to say (Modified 2026-12-15 for the AvP port: the window's own state is Windows')
	char line[100] = { 0 };
	_snprintf(line, sizeof(line) - 1, "hudson: no new frame for %lu seconds, at frame %ld", (unsigned long)(kFramesHaveStoppedAfterMilliseconds / 1000), frames);
	LogString(line);
#endif
}

// #198, a clean early stop (added 2026-11-10 for the AvP port): whether a hudson-stop file in the run's own folder
// asks the run to end (hudson_plan.h, HudsonPlan_StopFileCounts says which files count). Only the file's kind and date are looked at,
// never what's in it. One that doesn't count is said once in the log, and left alone.
static long long runStartedFileTime = 0;

// True when a stop file in the run's own folder asks the run to end. Only its kind and its date are looked at, never what is in it; one that does not count is said once in the log and left alone.
static bool AStopFileAsksToEnd()
{
	static bool saidIgnored = false;
	char const *const folder = GetSaveFolderPath();

	// Before the run's start is known, no file can be shown to be newer than it, so none counts
	if (!folder || folder[0] == 0 || runStartedFileTime == 0)
	{
		return false;
	}

	WIN32_FILE_ATTRIBUTE_DATA file;

	if (!GetFileAttributesExA((std::string(folder) + kHudsonStopFileName).c_str(), GetFileExInfoStandard, &file))
	{
		return false;
	}

	bool const isFolder = (file.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
	bool const isLink = (file.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0;
	long long const writtenAt = ((long long)file.ftLastWriteTime.dwHighDateTime << 32) | file.ftLastWriteTime.dwLowDateTime;

	if (HudsonPlan_StopFileCounts(true, isFolder, isLink, writtenAt, runStartedFileTime))
	{
		return true;
	}

	if (!saidIgnored)
	{
		saidIgnored = true;
		LogErrorString(std::string("hudson: a ") + kHudsonStopFileName + " is in the run's folder, but it's a folder, a link, or older than this run, so it doesn't stop it");
	}

	return false;
}

// The watchdog's thread. It runs beside the game, wakes every kWatchdogLooksEveryMilliseconds, and ends the run when its time is over, when the first frame is late, when a stop file asks, or when the game's thread has stopped for good, so that a run that has stuck still ends and says why.
static unsigned __stdcall WatchdogThread(void *)
{
	DWORD stopLookedAt = 0;

	for (;;)
	{
		Platform_Sleep(kWatchdogLooksEveryMilliseconds);

		WatchForFramesStopping();

		// this goes on through the shutdown, because that can get stuck too
		if (Platform_TickCount() - startedAt > (DWORD)plan.seconds * 1000)
		{
			EndAtOnce("it went past its time limit", kHudsonExitOutOfTime);
		}

		// levelstart= (#229): the level's first frame hasn't come in that many seconds from the run's start, so it never got into the level. Its own
		// end, so that a broken copy whose set-up hangs reads as that, with how far it got, and not as a run that merely ran out of time
		if (plan.levelStartSeconds > 0 && framesDone == 0 && Platform_TickCount() - startedAt > (DWORD)plan.levelStartSeconds * 1000)
		{
			EndAtOnce(plan.customMap[0] ? (std::string("it never got into the level (custommap_stage=") + customMapStage + ")").c_str() : "it never got into the level",
				kHudsonExitNeverInLevel);
		}

		// #198: someone asked it to end, with a hudson-stop file. It ends the same way as at its time limit: the result written and the
		// film finished (WriteResult), then the game ended. Looked for once a second, not every turn, since it asks the disk.
		if (Platform_TickCount() - stopLookedAt >= 1000)
		{
			stopLookedAt = Platform_TickCount();

			if (AStopFileAsksToEnd())
			{
				EndAtOnce("it was stopped by hand: a hudson-stop file asked it to end", kHudsonExitStoppedByHand);
			}
		}
	}
}

// The first thing the game does with the command line: finds out whether this is a run and reads its plan. A copy of the game that a run must not touch ends here with nothing written, and the exit code is the only answer.
void Hudson_ReadCommandLine(const char *commandLine)
{
	if (!HudsonPlan_IsAskedFor(commandLine))
	{
		return;
	}

	// This has to be the first thing a run does. Everything after this point writes beside the game, starting with the log, and this copy of the game may be one a run must not touch. So it ends here with
	// nothing written at all, not even to say why, and the exit code is the only answer. A path too long to read gets the same answer, because nobody can say where it is.
	char exePath[MAX_PATH] = { 0 };
	DWORD const pathLength = GetModuleFileNameA(NULL, exePath, sizeof(exePath));

	// Reading the words writes nothing, and the folder's answer depends on one of them
	refusalFromReading = HudsonPlan_Read(commandLine, &plan);

	if (pathLength == 0 || pathLength >= sizeof(exePath) || !HudsonPlan_FolderIsAllowed(exePath, refusalFromReading, plan))
	{
		TerminateProcess(GetCurrentProcess(), (UINT)kHudsonExitWrongFolder);
	}

	// A crash, a missing disk or a file that won't open can bring up a box from Windows, which would wait for someone who isn't there. This tells Windows not to ask, so a crash ends the run with its own exit code.
	SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);

	HudsonRunIsOn = true;
	HudsonBreaksPrisms = plan.breakPrisms;
	HudsonWayOfDying = plan.deathWay;
	startedAt = Platform_TickCount();

	// When the run started, as Windows dates a file, so a hudson-stop file left from an earlier run is too old to count (#198)
	FILETIME now;
	GetSystemTimeAsFileTime(&now);
	runStartedFileTime = ((long long)now.dwHighDateTime << 32) | now.dwLowDateTime;
}

// The part of the first screen that isn't the main one left free by any taskbar, in the game's own numbers. False if there's only one screen. Defined further down.
static bool Hudson_FindTheSecondScreen(RECT *area);

// Once the log can be written to: checks what can be checked before the run starts, starts the watchdog, and gives back an exit code to stop with at once, or 0 to carry on. A normal game always gets 0.
int Hudson_CheckBeforeStarting()
{
	if (!HudsonRunIsOn)
	{
		return 0;
	}

	// The watchdog started below asks Windows about this thread
	gameThread = GetCurrentThreadId();

	if (refusalFromReading)
	{
		WriteResult(refusalFromReading, kHudsonExitBadArguments);
		return kHudsonExitBadArguments;
	}

	// floorislava=off: the run types the console's own FLOORISLAVA OFF, read by the console's own rule (floor_is_lava.h), before any level
	// starts, as each level's start reads what was asked. The 1999 side of a film since the flip. Added 2026-11-11.
	if (plan.floorIsLavaOff)
	{
		FloorIsLava_FromWords("OFF", &FloorIsLavaAsked);
	}

	// stock=yes: every flag of stock_flags.h off, before any level ("we need any new behavior we added behind a flag in AVPX or these
	// tests mean nothing"). Every run then writes each flag's state to the log, before any level, for the run's reader to check: "flags: floorislava=off
	// newdynamiccollisions=off farlocs4thcorner=off pheromonedoor=off nearwake=off (stock)". Added 2026-11-20.
	if (plan.stock)
	{
		StockFlags_AllStock();
	}

	// normals=, normalcolours=, wireframe=: the debug views, before any level. They change how a pixel looks, never what the game decides (debug_view.h), and the log
	// line below reads them back beside the stock flags. normals=yes is the NORMAL LINES view, J's (normal_lines.h: each polygon's normals stood up as lines over the lit
	// scene; a network game has none); wireframe=yes is Rebellion's own WIREFRAMEMODE 3, the console's cheat
	DebugView_Set(plan.viewNormals, plan.viewNormalColours, plan.viewWireframe);

	if (plan.viewNormals)
	{
		NormalLinesOn = 1;
	}

	if (plan.viewWireframe)
	{
		WireFrameMode = 3;
	}

	LogString(std::string("hudson: ") + StockFlags_Words() + "; " + DebugView_Words());

	// yespage=: this run's line waits for the run's own Yes on the yes page, as a player's does, and that yes is held for the run alone
	// (relay_list.h). Here, before the menus, so the list can't have started yet. Added 2026-11-10 for the AvP port.
	if (plan.yesPage != kHudsonYesPageNone)
	{
		HudsonTest_RelayListShowsTheYesPage();
	}

	// It only has to fit the main screen if that's where it goes. On the second screen it's made smaller to fit its part, and the game goes on drawing the size that was asked for.
	RECT secondScreen = { 0, 0, 0, 0 };

	if (plan.sizeAsked && !HudsonPlan_SizeFits(plan.width, plan.height, MainScreenWidth(), MainScreenHeight()) && (plan.windowOnMainScreen || !Hudson_FindTheSecondScreen(&secondScreen)))
	{
		WriteResult("a window of the size= that was asked for wouldn't fit on the main screen", kHudsonExitBadArguments);
		return kHudsonExitBadArguments;
	}

	environment = BuiltInEnvironmentNamed(plan.level);

	if (environment < 0)
	{
		WriteResult("level= isn't the exact name of one of the game's own levels", kHudsonExitNoSuchLevel);
		return kHudsonExitNoSuchLevel;
	}

	// custommap=: a custom map made for single player, found the way the Custom maps page finds it, so that only a map the page would
	// list can be played. The menus load it in place of level=.
	if (plan.customMap[0])
	{
		if (plan.netMode != kHudsonNetNone)
		{
			WriteResult("custommap= is for single player, so it can't go with net=", kHudsonExitBadArguments);
			return kHudsonExitBadArguments;
		}

		// mapstarts=any: the named map may be one with multiplayer starts, which the list then takes too, for this run of the game alone, and only
		// when the game was started with its -dev word (custom_maps.h, A TEST RUN'S MAP WITH MULTIPLAYER STARTS). Every check the list makes stays.
		// THE -dev WORD HERE IS THE RUN'S OWN BEING ON: a run is only ever on when the command line has -dev (HudsonPlan_IsAskedFor, read at the very
		// start of the game). The game's own DevMode can't be asked: this check runs before winmain sets it, and with it every such run was refused
		// though -dev was given (found by the first run of a subway map, 2026-12-23).
		if (plan.mapStartsAny)
		{
			if (!CustomMaps_ATestRunAlsoLists(plan.customMap, sizeof(plan.customMap), HudsonRunIsOn))
			{
				WriteResult("mapstarts=any: the list refused the map custommap= names (a run with no -dev word, or a name that breaks the rule)", kHudsonExitBadArguments);
				return kHudsonExitBadArguments;
			}
		}

		CustomMaps_Find();
		customMapPlace = CustomMaps_Named(plan.customMap, sizeof(plan.customMap));

		if (customMapPlace < 0)
		{
			WriteResult(plan.mapStartsAny ? "custommap= isn't one of the custom maps in avp_rifs/Custom that can be read (mapstarts=any)"
			                              : "custommap= isn't one of the custom maps made for single player in avp_rifs/Custom", kHudsonExitNoSuchLevel);
			return kHudsonExitNoSuchLevel;
		}

		customMapStage = "listed";
	}

	// listplace= has to say the same level as level=, or the run's name and folder would be for the wrong one
	if (plan.listPlaceAsked)
	{
		int campaign = kCampaignNone;
		int campaignLevel = 0;

		if (!LevelList_CampaignAt(plan.listPlace, MAX_NO_OF_COOPERATIVE_EPISODES, &campaign, &campaignLevel)
			|| Campaign_Environment(campaign, campaignLevel) != environment)
		{
			WriteResult("listplace= isn't the place on the co-op list of the level that level= names", kHudsonExitNoSuchLevel);
			return kHudsonExitNoSuchLevel;
		}
	}

	// Only this machine's own address, and before anything has been opened on any other. See NetLoopbackOnly in networking.cpp.
	if (plan.netMode != kHudsonNetNone)
	{
		NetLoopbackOnly = true;

		if (MultiplayerEpisodeForEnvironment(environment) < 0 && !plan.coop)
		{
			WriteResult("net= needs a level that's on the game's multiplayer list, and this one isn't", kHudsonExitNoSuchLevel);
			return kHudsonExitNoSuchLevel;
		}

		// A run is a test with nobody at the host to answer, so the host lets every joiner in without asking (the request to join, version 114).
		// Modified 2026-11-09 for the AvP port: unless the run asks to answer as a player does, with answer= (hudson_plan.h)
		Net_LetEveryJoinerIn(plan.answerPress == kHudsonAnswerNone);

		// Server #14's run through a relay on another machine: the one relay the run may use beyond this machine, by its address (hudson_plan.h;
		// modified 2026-11-10 for the AvP port, #175: a servers.cfg line's address, never a name)
		if (plan.remoteRelay[0] && !Net_AllowOneRemoteRelay(plan.remoteRelay))
		{
			WriteResult("remoterelay= isn't one plain IPv4 address a relay can have", kHudsonExitBadArguments);
			return kHudsonExitBadArguments;
		}
	}

	// The game wants a marine's episode number whatever the level, for the briefing and its statistics. It's only used for those in a run, so on another player's level, or a multiplayer one, it's the first.
	episode = MarineEpisodeNamed(plan.level);

	if (episode < 0)
	{
		episode = 0;
	}

	mouseAtStartIsKnown = GetCursorPos(&mouseAtStart) != 0;

	// So that the last run's result can't be taken for this one's, however this one ends. A run that ends properly writes over this.
	char const *const resultFolder = GetSaveFolderPath();
	FILE *const startingFile = PlainWrite_FOpen((std::string(resultFolder ? resultFolder : "") + kResultFileName).c_str(), "w");

	if (startingFile)
	{
		fprintf(startingFile, "commit=%s level=%s ended=it hasn't ended: it's running, or it stopped with no chance to say why\n", AVP_BUILD_COMMIT, plan.level);
		fclose(startingFile);
	}

	// A gun run with something to hit needs the alien's model
	if (plan.gunAlien)
	{
		ForceLoad_Alien = TRUE;
		HudsonPeopleStandStill = true;
	}

	// And one with a marine to look at needs the marine's
	if (plan.gunMarine)
	{
		ForceLoad_Marine = TRUE;
		HudsonPeopleStandStill = true;
	}

	// ratetest=flame burns a marine who stands still, so that only the flame changes from one frame rate to the next
	if (plan.rateTest == kHudsonRateTestFlame)
	{
		ForceLoad_Marine = TRUE;
		HudsonPeopleStandStill = true;
	}

	// A siege makes all of these, and a network game only loads the first three by itself. Both machines need the models.
	if (plan.siegeRoom[0])
	{
		ForceLoad_Alien = TRUE;
		ForceLoad_Marine = TRUE;
		ForceLoad_Predator = TRUE;
		ForceLoad_Xenoborg = TRUE;
		ForceLoad_Hugger = TRUE;
		ForceLoad_SentryGun = TRUE;
	}

	// A fight in plain single player has to load what it's going to make. A network game that plays like single player already loads every kind.
	// cloak=yes makes a Predator in plain single player: its models have to be loaded
	if (plan.cloakedPredator)
	{
		ForceLoad_Predator = TRUE;
	}

	if (plan.botSingle)
	{
		ForceLoad_Predator = ForceLoad_Predator || plan.botFight == kHudsonBotFightPredator || plan.botFight == kHudsonBotFightPlasma;
		ForceLoad_Xenoborg = ForceLoad_Xenoborg || plan.botFight == kHudsonBotFightXenoborg;
		ForceLoad_Marine = ForceLoad_Marine || plan.botFight == kHudsonBotFightMarine || plan.botFight == kHudsonBotFightFlame;
		ForceLoad_Alien = ForceLoad_Alien || plan.botFight == kHudsonBotFightAlien;
	}

	// still=yes: he walks through a level, or looks at the sun from where it starts him (looksun= alone), while its own creatures stand still, for
	// looks that one of them would cut short by killing him
	HudsonWalkKeepsStill = plan.still;

	// looksun=: a running day or show waits at its first minute until his look at the sun begins (WalkHim lets it go)
	SunLight_HoldDay(plan.lookSunSeconds > 0);

	// Before the level loads, because this decides which models it loads. A marine level needn't have any marines in it. As an Observer the player has no gun on the screen, and nothing aims at him.
	if (plan.rooms > 0)
	{
		HudsonMarineIsOn = true;
		ForceLoad_Marine = TRUE;
		Observer = 1;

		if (plan.combatAlien)
		{
			HudsonWorldIsLive = true;
			HudsonMarineHoldsFire = plan.holdFire;
			ForceLoad_Alien = TRUE;
		}
	}

	// dieroll=N (added 2026-11-20, so that every A/B and full run has the same layout): the game's own QUANTUM_ROLL console variable, before
	// the level loads, so every alternate-location group takes its place N mod its count (object_setup.cpp, select_alternate_location)
	if (plan.dieRollAsked)
	{
		extern int QuantumObjectDieRollOveride;

		QuantumObjectDieRollOveride = plan.dieRoll;
	}

	// lanes=yes, the lane probe (hudson_lanes.h): before the level loads, as above, so that an alien's models are there. The level's own NPCs,
	// generators and hive are kept still, and the probe's one alien is let move (Hudson_KeepsStill)
	// lanes=watch (added 2026-11-20): the level as he plays it, so nothing is kept still: HudsonLanesAreOn stays off, and the probe still ends the run
	if (plan.lanes)
	{
		// supply=: the level's own kept still, the probe's supply of aliens the only ones that move
		HudsonLanesAreOn = !plan.lanesWatch || plan.supply > 0;
		ForceLoad_Alien = TRUE;
		HudsonLanes_Begin(plan.alienAtX, plan.alienAtY, plan.alienAtZ, plan.standAtX, plan.standAtY, plan.standAtZ, plan.frames, plan.alienOnCeiling, plan.lanesWatch);

		// lanes=watch with play=yes (probe v3, added 2026-11-20): he plays from the level's own start, holding his fire
		if (plan.play)
		{
			HudsonLanes_HePlays();
			// watchmost=S: the full-level run plays as long as the level takes
			HudsonLanes_PlayMost(plan.watchMost);
			HudsonPlay_HoldFire(plan.lanesWatch);
			HudsonLanes_Supply(plan.supply, plan.supplyAtX, plan.supplyAtY, plan.supplyAtZ, plan.supplyEvery, plan.supplyAround);
			HudsonLanes_SupplyAhead(plan.supplyAhead, plan.supplyOpenSky);   // supplyat=ahead, supplyopensky=
			HudsonLanes_SupplyIn(plan.supplyIn);
			// supplygate=ceiling: the next alien only once the last one has been on a ceiling
			HudsonLanes_SupplyGate(plan.supplyGate);
		}
	}

	char line[256] = { 0 };

	_snprintf(line, sizeof(line) - 1, "hudson: a run starts: level %s, %d frames, at most %d seconds", plan.level, plan.frames, plan.seconds);
	LogString(line);

	// Said in every run, so that a picture or a film with a lamp's light in it can be told from one without
	LogString(plan.lampOn ? "hudson: the shoulder lamp is on in this run, because it asked (lamp=on)" : plan.lampBlink ? "hudson: the shoulder lamp blinks in this run, because it asked (lamp=blink)"
		: "hudson: the shoulder lamp is off in this run, as it is unless a run asks");

	if (plan.lampSizeHundredths != 0)
	{
		char lampLine[160] = { 0 };

		_snprintf(lampLine, sizeof(lampLine) - 1, "hudson: the lamp's spot is %d.%02d times the cone's size, as lampsize= asks. %d.%02d is the most it goes to", plan.lampSizeHundredths / 100, plan.lampSizeHundredths % 100,
			(int)(kShoulderLampMostSpotSize * 100.0 + 0.5) / 100, (int)(kShoulderLampMostSpotSize * 100.0 + 0.5) % 100);
		LogString(lampLine);
	}

	// It's never waited for: the game's normal way out ends it with the process, and until then it has to be able to stop anything.
	uintptr_t const thread = _beginthreadex(NULL, 0, WatchdogThread, NULL, 0, NULL);

	if (thread)
	{
		CloseHandle((HANDLE)thread);
	}
	else
	{
		LogErrorString("hudson: the watchdog couldn't start, so nothing would stop this run if it got stuck, or if someone needed the machine");
		WriteResult("the watchdog couldn't start", kHudsonExitOutOfTime);
		return kHudsonExitOutOfTime;
	}

	return 0;
}

// Gives the folder this run keeps its files in, beside the game and not anything the command line said, making it if it is not there. False when it cannot be used, and always outside a run.
bool Hudson_RunFolder(char *folder, size_t size)
{
	if (!HudsonRunIsOn)
	{
		return false;
	}

	char exePath[MAX_PATH] = { 0 };
	DWORD const pathLength = GetModuleFileNameA(NULL, exePath, sizeof(exePath));

	if (pathLength == 0 || pathLength >= sizeof(exePath))
	{
		return false;
	}

	// The last separator, whichever the system writes: a backslash on Windows, a slash on Linux (the exe's path comes from /proc/self/exe there)
	char *const lastBackslash = strrchr(exePath, '\\');
	char *const lastForward = strrchr(exePath, '/');
	char *const lastSlash = (lastBackslash && (!lastForward || lastBackslash > lastForward)) ? lastBackslash : lastForward;

	if (!lastSlash)
	{
		return false;
	}

	char const separator = *lastSlash;
	*lastSlash = 0;

	std::string const path = std::string(exePath) + separator + kRunFolderName;

	if (path.size() + 1 > size)
	{
		return false;
	}

	if (!CreateDirectoryA(path.c_str(), NULL) && GetLastError() != ERROR_ALREADY_EXISTS)
	{
		return false;
	}

	memcpy(folder, path.c_str(), path.size() + 1);
	return true;
}

// Setting one of these only changes a value that's already there, and in a new folder none is yet: the first run would get the game's own defaults, and the second run these, so the two wouldn't be the same. Asking
// for a value that's missing puts it there, so each is asked for first. Then it's set, because the file may already hold something else.
void Hudson_SayWhichShaderWasCompiled(const char *path)
{
	if (!HudsonRunIsOn)
	{
		return;
	}

	FILE *const file = avp_fopen(path, "rb");
	std::vector<uint8_t> bytes;

	if (file)
	{
		uint8_t buffer[4096];
		size_t got;

		while ((got = fread(buffer, 1, sizeof(buffer), file)) > 0)
		{
			bytes.insert(bytes.end(), buffer, buffer + got);
		}

		fclose(file);
	}

	char line[200] = { 0 };

	_snprintf(line, sizeof(line) - 1, "hudson: compiled %s, %lu bytes, check %08X", path, (unsigned long)bytes.size(), HudsonVision_Check(bytes.empty() ? 0 : &bytes[0], bytes.size()));
	LogString(line);
}

// True in a run that did not ask to be shown (show=yes): its window then stays out of the way. False outside a run, where the window opens as a game's does.
bool Hudson_StaysOutOfTheWay()
{
	return HudsonRunIsOn && !plan.showWindow;
}

#ifdef _WIN32
// With show=yes, someone wants to see this window. Windows can get in the way of that in three ways, so each is dealt with. The first ShowWindow of a program can be ignored, if whatever started it, like Steam,
// said how to show it, so it's asked again. It can refuse to let a program come to the front, but not to put its window above the others for a moment. And a window can end up on a monitor that's gone.
void Hudson_BringTheWindowForward()
{
	if (!HudsonRunIsOn || !plan.showWindow || !hWndMain)
	{
		return;
	}

	ShowWindow(hWndMain, IsIconic(hWndMain) ? SW_RESTORE : SW_SHOW);

	if (!MonitorFromWindow(hWndMain, MONITOR_DEFAULTTONULL))
	{
		SetWindowPos(hWndMain, 0, 50, 50, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_SHOWWINDOW);
	}

	SetWindowPos(hWndMain, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW);
	SetWindowPos(hWndMain, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW);
	SetForegroundWindow(hWndMain);
}

// With show=yes, says where the window really is, in a file of its own that's written straight away, so that someone who can't see the window can look while the run is going. The log only reaches the disk later.
static void SayWhereTheWindowIs(LONG frame)
{
	RECT place = { 0, 0, 0, 0 };
	MONITORINFOEXA monitor;

	GetWindowRect(hWndMain, &place);
	memset(&monitor, 0, sizeof(monitor));
	monitor.cbSize = sizeof(monitor);

	HMONITOR const onMonitor = MonitorFromWindow(hWndMain, MONITOR_DEFAULTTONULL);
	bool const monitorKnown = onMonitor && GetMonitorInfoA(onMonitor, &monitor);
	char line[300] = { 0 };

	_snprintf(line, sizeof(line) - 1, "hudson: the window at frame %ld: visible=%s minimised=%s in_front=%s left=%ld top=%ld right=%ld bottom=%ld monitor=%s monitor_left=%ld monitor_top=%ld monitor_right=%ld monitor_bottom=%ld",
		frame, IsWindowVisible(hWndMain) ? "yes" : "no", IsIconic(hWndMain) ? "yes" : "no", GetForegroundWindow() == hWndMain ? "yes" : "no", place.left, place.top, place.right, place.bottom,
		monitorKnown ? monitor.szDevice : "none", monitor.rcMonitor.left, monitor.rcMonitor.top, monitor.rcMonitor.right, monitor.rcMonitor.bottom);
	LogString(line);

	char const *const folder = GetSaveFolderPath();
	FILE *const file = PlainWrite_FOpen((std::string(folder ? folder : "") + kWindowFileName).c_str(), frame == 1 ? "w" : "a");

	if (file)
	{
		fprintf(file, "%s\n", line);
		fclose(file);
	}
}

// Notes the first screen that isn't the main one, and stops looking: the part of it left free by any taskbar.
static BOOL CALLBACK Hudson_NoteASecondScreen(HMONITOR monitor, HDC, LPRECT, LPARAM found)
{
	MONITORINFO info;

	memset(&info, 0, sizeof(info));
	info.cbSize = sizeof(info);

	if (GetMonitorInfoA(monitor, &info) && !(info.dwFlags & MONITORINFOF_PRIMARY))
	{
		*(RECT *)found = info.rcWork;
		return FALSE;
	}

	return TRUE;
}

// Fills area with the rectangle of the screens that are not the main one, and says whether there is such a screen. A system with no windows has none.
static bool Hudson_FindTheSecondScreen(RECT *area)
{
	area->left = area->top = area->right = area->bottom = 0;
	EnumDisplayMonitors(NULL, NULL, Hudson_NoteASecondScreen, (LPARAM)area);
	return area->right > area->left && area->bottom > area->top;
}

// Adds one screen's whole rectangle (its taskbar too) to the rectangle around all of them. Written 2026-12-05 for the AvP port.
static BOOL CALLBACK Hudson_NoteEveryScreen(HMONITOR monitor, HDC, LPRECT, LPARAM every)
{
	MONITORINFO info;

	memset(&info, 0, sizeof(info));
	info.cbSize = sizeof(info);

	if (GetMonitorInfoA(monitor, &info))
	{
		RECT *const all = (RECT *)every;
		RECT const before = *all;

		UnionRect(all, &before, &info.rcMonitor);
	}

	return TRUE;
}

// Says where the run's window goes: on a second screen where it covers nothing anyone uses, or past the outer edge of every screen with screen=away. True when it changed the place and size given, false outside a run or when the run asked for the main screen.
bool Hudson_PlaceTheWindow(int *left, int *top, int *width, int *height)
{
	if (!HudsonRunIsOn || plan.windowOnMainScreen)
	{
		return false;
	}

	// screen=away: the window is as big as it would be on the main screen, and goes past the outer edge of every screen there is, so
	// nobody sees it. Pictures and films still record, as they read what the card drew, not the screen. Added 2026-12-05 for the AvP port.
	if (plan.windowAway)
	{
		RECT every = { 0, 0, 0, 0 };

		EnumDisplayMonitors(NULL, NULL, Hudson_NoteEveryScreen, (LPARAM)&every);

		if (every.right <= every.left)
		{
			every.right = GetSystemMetrics(SM_CXSCREEN);   // no screen found: the main one is still at 0 0
		}

		HudsonPlan_WindowPlace(0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN), 0, 1, left, top, width, height);
		HudsonPlan_WindowAway(every.left, every.top, every.right, *width, left, top);
		return true;
	}

	RECT area = { 0, 0, 0, 0 };

	if (!Hudson_FindTheSecondScreen(&area))
	{
		return false;
	}

	// One of two with the big part: its part of the screen is worked out first, and then the window is fitted into it as if it were the only one there
	if (plan.windowBig >= 0 && plan.windowsTogether == 2)
	{
		int partLeft = 0, partTop = 0, partWidth = 0, partHeight = 0;

		HudsonPlan_WindowPart(area.left, area.top, area.right - area.left, area.bottom - area.top, plan.windowSlot == plan.windowBig, &partLeft, &partTop, &partWidth, &partHeight);
		HudsonPlan_WindowPlace(partLeft, partTop, partWidth, partHeight, 0, 1, left, top, width, height);
		return true;
	}

	HudsonPlan_WindowPlace(area.left, area.top, area.right - area.left, area.bottom - area.top, plan.windowSlot, plan.windowsTogether, left, top, width, height);
	return true;
}

// Says in the log where the window really went and on which screen. Outside a run it does nothing.
void Hudson_SayWhereTheWindowWent()
{
	if (!HudsonRunIsOn)
	{
		return;
	}

	RECT place = { 0, 0, 0, 0 };
	MONITORINFOEXA monitor;

	GetWindowRect(hWndMain, &place);
	memset(&monitor, 0, sizeof(monitor));
	monitor.cbSize = sizeof(monitor);

	HMONITOR const onMonitor = MonitorFromWindow(hWndMain, MONITOR_DEFAULTTONULL);
	bool const known = onMonitor && GetMonitorInfoA(onMonitor, &monitor);
	bool const onTheMainOne = known && (monitor.dwFlags & MONITORINFOF_PRIMARY) != 0;
	char line[200] = { 0 };

	_snprintf(line, sizeof(line) - 1, "hudson: the window is at %ld %ld, %ld x %ld, on %s, %s.%s", place.left, place.top, place.right - place.left, place.bottom - place.top, known ? monitor.szDevice : "no screen",
		onTheMainOne ? "the main screen" : "not the main screen", (onTheMainOne && !plan.windowOnMainScreen) ? " There's no second screen, so it stays there." : "");
	LogString(line);
}
#else
// A system with no window has none to bring forward or place, and no second screen (Modified 2026-12-15 for the AvP port: the window and its screens are Windows')
// The three the game calls start as their Windows ones do, by doing nothing unless a run is on (tools/check-hudson-asleep.ps1, rule 4), so that check
// holds here too. Modified 2026-12-18 for the AvP port.
void Hudson_BringTheWindowForward()
{
	if (!HudsonRunIsOn)
	{
		return;
	}

	// a run here has no window to bring forward
}

// Says nothing: a system that has no window of its own has no place of one to say.
static void SayWhereTheWindowIs(LONG)
{
}

// Fills area with the rectangle of the screens that are not the main one, and says whether there is such a screen. A system with no windows has none.
static bool Hudson_FindTheSecondScreen(RECT *)
{
	return false;
}

// Says where the run's window goes: on a second screen where it covers nothing anyone uses, or past the outer edge of every screen with screen=away. True when it changed the place and size given, false outside a run or when the run asked for the main screen.
bool Hudson_PlaceTheWindow(int *, int *, int *, int *)
{
	if (!HudsonRunIsOn)
	{
		return false;
	}

	return false;   // a run here has no window, so none is placed
}

// Says in the log where the window really went and on which screen. Outside a run it does nothing.
void Hudson_SayWhereTheWindowWent()
{
	if (!HudsonRunIsOn)
	{
		return;
	}

	// a run here has no window to say anything about
}
#endif

// After the game's settings are read: puts the run's own window size into them and turns off waiting for the screen, whatever the settings file says, so every run draws the same way.
void Hudson_SetVideoSettings()
{
	if (!HudsonRunIsOn)
	{
		return;
	}

	// With no second screen, or with screen=main, the window goes in the top left of the main screen, so it has to fit there. On a second screen it's made smaller if it has to be. A size somebody asked for and doesn't fit is refused in Hudson_CheckBeforeStarting. One nobody asked for just gives way.
	bool const fits = HudsonPlan_SizeFits(plan.width, plan.height, MainScreenWidth(), MainScreenHeight());
	int const width = (fits || plan.sizeAsked) ? plan.width : kHudsonDefaultWidth;
	int const height = (fits || plan.sizeAsked) ? plan.height : kHudsonDefaultHeight;

	Config_GetInt("[VideoMode]", "Width", width);
	Config_SetInt("[VideoMode]", "Width", width);
	Config_GetInt("[VideoMode]", "Height", height);
	Config_SetInt("[VideoMode]", "Height", height);
	// A run that measures time can't wait for the screen. One sharing the machine has no timings to protect, and it may be being watched or recorded, so it draws no more than the screen can show. A walk
	// is for someone to watch, so it runs the way a player's game does too.
	bool const waitsForTheScreen = (plan.machineShared || plan.navModules > 0) && !plan.vsyncOff;

	Config_GetBool("[VideoMode]", "UseVSync", waitsForTheScreen);
	Config_SetBool("[VideoMode]", "UseVSync", waitsForTheScreen);
}

// The marine episode the run is for, or -1 outside a run.
int Hudson_MarineEpisode()
{
	return HudsonRunIsOn ? episode : -1;
}

// The game's own level the run was asked for, or -1 outside a run.
int Hudson_Environment()
{
	return HudsonRunIsOn ? environment : -1;
}

// The place in the custom maps' list of the map the run plays instead of level=, or -1 for none and outside a run.
int Hudson_CustomMapPlace()
{
	return HudsonRunIsOn ? customMapPlace : -1;
}

// THE PAGE'S OWN READ (menuread=all, #229 RIF-HOSTILE-1, added 2026-11-27). A player's menu reads every custom map it lists before
// one is played: CustomMaps_Find read each file as hostile input to list it, and the page asks each one's size and MD5 (CustomMaps_SizeAndSum) and
// its picture (CustomMaps_Picture). So does this, for every map the page lists, so that a broken copy is tried by the menu's read too, and not only by
// the level's load. Each answer is a line of the log; the counts go in the result.
void Hudson_ReadTheCustomMapsPage()
{
	if (!HudsonRunIsOn || customMapPlace < 0)
	{
		return;
	}

	customMapStage = "page";

	if (!plan.menuReadAll)
	{
		return;
	}

	menuReadMaps = CustomMaps_Count();

	for (int map = 0; map < menuReadMaps; map++)
	{
		const char *const name = CustomMaps_Name(map);
		unsigned int size = 0;
		unsigned char sum[16] = { 0 };
		bool const summed = CustomMaps_SizeAndSum(map, &size, sum);
		bool const pictured = CustomMaps_Picture(map) != MISSING_TEXTURE;
		char hex[33] = { 0 };

		for (int i = 0; i < 16; i++)
		{
			_snprintf(hex + 2 * i, 3, "%02x", sum[i]);
		}

		menuReadSums += summed ? 1 : 0;
		menuReadPictures += pictured ? 1 : 0;
		LogString(std::string("hudson: menuread: ") + (name ? name : "(no name)") + ": " + (summed ? std::to_string(size) + " bytes, md5 " + hex : std::string("its size and sum couldn't be read")) +
			(pictured ? ", its picture read" : ", no picture"));
	}
}

// The menus have started the custom map's level: notes it for the result and for levelstart=. Outside a run, or with no custom map, it does nothing.
void Hudson_LevelIsStarting()
{
	if (!HudsonRunIsOn || customMapPlace < 0)
	{
		return;
	}

	customMapStage = "starting";
}

// True when the run plays single player as an Alien (species=alien).
bool Hudson_PlayAsAlien()
{
	return HudsonRunIsOn && plan.playAsAlien;
}

// The place on the co-op level list that the run starts, as the level row would, or -1 when it was not asked for.
int Hudson_ListPlace()
{
	return (HudsonRunIsOn && plan.listPlaceAsked) ? plan.listPlace : -1;
}

// True when a gun= run plays as a Predator (species=predator) and not as a marine.
bool Hudson_PlayAsPredator()
{
	return HudsonRunIsOn && plan.playAsPredator;
}

// The place on the class menu's slider that a gun= run starts a skirmish as (class=), or 0 when it does not.
int Hudson_ClassSlider()
{
	return HudsonRunIsOn ? plan.classSlider : 0;
}

// The game's own way out of a level, so that its shutdown gets tested as well.
static void EndTheLevel(const char *howItEnded, int code)
{
	InterlockedExchange(&levelHasEnded, 1);
	exitCode = code;
	WriteResult(howItEnded, code);
	AvP.MainLoopRunning = 0;
}

// The game's own cheat that gives the player every weapon. A gun= run uses it.
extern void GiveAllWeaponsCheat(void);
// The game's zoom of its camera, which the gun test turns up to look closely at a gun.
extern float CameraZoomScale;
// The game's model of the weapon the player is holding, read to say what state its animation is in.
extern HMODELCONTROLLER PlayersWeaponHModelController;

// The same frame before and after the painted lamp, every couple of seconds of a gun test with pictures
static bool lampCompareIsDue = false;
// Which lamp comparison is being saved, for the names of its pictures: the number goes into lamp-NN-before.png and the others.
static int lampCompareNumber = 0;

// True once for each frame that is to be saved with and without the painted lamp. Asking clears it.
bool Hudson_LampCompareIsDue()
{
	if (!HudsonRunIsOn)
	{
		return false;
	}

	bool const due = lampCompareIsDue;

	lampCompareIsDue = false;

	return HudsonRunIsOn && due;
}

// Saves the picture of the screen for one stage (before or after the painted lamp) of the present lamp comparison, as lamp-NN-stage.png in the run's pictures folder. A run with no screen has no picture and says so as a plain line.
void Hudson_SaveLampCompareScreen(const char *stage)
{
	if (!HudsonRunIsOn)
	{
		return;
	}

	char const *const folder = GetSaveFolderPath();
	std::string const pictures = std::string(folder ? folder : "") + "pictures\\";
	char name[48] = { 0 };

	_snprintf(name, sizeof(name) - 1, "lamp-%02d-%s.png", lampCompareNumber, stage);

	// A run with no screen (-renderheadless) has no picture to keep, so no card is asked for one and no folder is made. Nothing went
	// wrong, so the log says it as a plain line. Added 2026-12-03 for the AvP port.
	if (NoScreen())
	{
		LogString(std::string("hudson: no picture ") + name + ": a run with no screen keeps none");
		return;
	}

#ifdef USE_D3D9
	CreateDirectoryA(pictures.c_str(), NULL);

	LPDIRECT3DDEVICE9 const device = d3d.lpD3DDevice;
	IDirect3DSurface9 *screen = 0;
	IDirect3DSurface9 *copy = 0;
	D3DSURFACE_DESC size;
	bool saved = false;

	if (SUCCEEDED(device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &screen)))
	{
		if (SUCCEEDED(screen->GetDesc(&size)) && SUCCEEDED(device->CreateOffscreenPlainSurface(size.Width, size.Height, size.Format, D3DPOOL_SYSTEMMEM, &copy, NULL)))
		{
			saved = SUCCEEDED(device->GetRenderTargetData(screen, copy)) && PlainWrite_SurfaceToFile(pictures + name, D3DXIFF_PNG, copy, NULL);
			copy->Release();
		}

		screen->Release();
	}

	if (!saved)
	{
		LogErrorString(std::string("hudson: couldn't save ") + name);
	}
#endif
}

// Saves the surface picture that the lamp's shader reads, as lamp-NN-surface.png in the run's pictures folder.
void Hudson_SaveLampCompareSurface(struct IDirect3DTexture9 *surface)
{
	if (!HudsonRunIsOn)
	{
		return;
	}

	char const *const folder = GetSaveFolderPath();
	std::string const pictures = std::string(folder ? folder : "") + "pictures\\";
	char name[48] = { 0 };

	_snprintf(name, sizeof(name) - 1, "lamp-%02d-surface.png", lampCompareNumber);

	if (!surface)
	{
		LogString(std::string("hudson: no surface picture this frame, for ") + name);
	}
#ifdef USE_D3D9
	else if (!PlainWrite_TextureToFile(pictures + name, D3DXIFF_PNG, surface, NULL))
	{
		LogErrorString(std::string("hudson: couldn't save ") + name);
	}
#endif
}

// Finds in the level the alien whose place is exactly spot, which is how the alien just made is found again. 0 if none is there. Defined further down.
static STRATEGYBLOCK *TheAlienJustMadeAt(const VECTORCH &spot);

// Which state's picture is being taken, for its name
static int gunPictureState = 0;
// The slot of the gun whose picture is being taken, for its name.
static int gunPictureSlot = 0;

// Seconds from the level's first frame. He's given the guns and chooses this one. He holds the trigger until it's empty, and on an empty gun that only clicks, as it does for any gun, so he lets go and it starts to load. He presses again part way through, which stops the loading, and holds it through a few rounds of that. Then he lets go, and it loads right up. Then secondary fire: he holds it for a while, fires once while still holding it, lets go, and taps it twice, which is enough to raise and lower a scope or move a stock. A gun with no secondary fire ignores all that.
enum
{
	kGunGiveAtSecond = 2,
	kGunChooseAtSecond = 3,
	kGunFireFromSecond = 9,
	kGunFireUntilSecond = 24,
	kGunFireAgainFromSecond = 26,
	kGunFireAgainUntilSecond = 34,
	kGunSecondaryFromSecond = 44,
	kGunSecondaryUntilSecond = 48,
	kGunFireWithSecondaryAtSecond = 47,
	kGunFirstTapAtSecond = 50,
	kGunSecondTapAtSecond = 53,
	kGunThirdTapAtSecond = 58,
	kGunFourthTapAtSecond = 63,
	kGunPartFullShotAtSecond = 40,
	kGunPartFullReloadKeyAtSecond = 42,
	kGunReloadKeyAtSecond = 68,
	kGunReloadPictureEveryTicks = 200,
	kGunReloadPicturesFrom = 200,

	// In a level with a mirror: he turns slowly between these seconds, with a picture every so often, numbered from here
	kGunMirrorTurnFromSecond = 5,
	kGunMirrorTurnUntilSecond = 9,
	kGunMirrorPicturesFrom = 300,
	kGunMirrorPictureEveryMilliseconds = 250,

	// gunmarine=yes: he's made a second after the gun is chosen, 3 metres away, with a picture each second, numbered from here
	kGunMarineAtSecond = 4,
	kGunMarineMetres = 3000,
	kGunMarinePicturesFrom = 400,
	kGunReloadPicturesMost = 30,

	// The M79 alone: a shot, then a tap a second later with the gun still empty, so that changing kind has to load it
	kGunM79Slot = 13,
	kGunM79EmptyShotAtSecond = 71,
	kGunM79EmptyTapAtSecond = 72,

	// The staff alone: where he looks before each throw, so that they aren't all one case. Looking up is below 0.
	kGunStaffSlot = 7,
	kGunAimUpALittle = 4096 - 170,
	kGunAimUp = 4096 - 340,
	kGunAimDown = 340,
	kGunAimAtTheFloor = 680,

	kGunEndAtSecond = 75,

	// The revolver alone goes on after that: see Hudson_GunTriesRevolverReloads
	kGunRevolverSlot = 12,
	kGunRevolverHolds = 5,
	kGunRevolverEndAtSecond = 130,
	kGunRevolverSparesForTheLastSteps = 30,

	// gun=15 gives each slot this long, and fires in the last second of it
	kGunEverySlot = 15,
	kGunSlotsInTurn = 14,
	kGunSecondsOnEachSlot = 4,

	// And after all the slots, it empties the pulse rifle and presses Next Weapon and Previous Weapon, each time the gun has been idle this long. The log's gun: lines say where each
	// press lands. That's enough presses to go right round the list and a bit further, and then some back. A pair is a press and another while the gun is still changing, which goes
	// through different code. If something stops the presses, it stops anyway before a run's usual two minutes are up.
	kGunChangeFromSecond = kGunChooseAtSecond + kGunSlotsInTurn * kGunSecondsOnEachSlot,
	kGunChangeLatestEndSecond = 115,
	kGunChangeWaitMilliseconds = 300,
	kGunNextPresses = 15,
	kGunPreviousPresses = 6,
	kGunPressPairs = 2,

	kGunLampCompareEveryTicks = 2000,
	kGunLampComparesMost = 40,

	kGunPictureAfterTicks = 150,
	kGunMostStatesWithPictures = 32,

	// A counter on a gun changes with every shot, all within one state, so firing also takes a picture this often. They're
	// numbered from here, in the same names as a state's pictures, so that they can't overwrite one.
	kGunFiringPictureEveryTicks = 3000,
	kGunFiringPicturesFrom = 100,

	// The sniper rifle's scope works by a press and a hold, which the other guns' steps can't tell apart, and it can't fire while
	// secondary's held. So after its first magazines it has steps of its own, in milliseconds. It ends later than the other guns.
	kGunSniperSlot = 11,
	kSniperHoldToFullZoomFrom = 44000,
	kSniperHoldToFullZoomUntil = 47000,
	kSniperPictureAtFullZoom = 47500,
	kSniperShootThroughScopeFrom = 48000,
	kSniperShootThroughScopeUntil = 49000,
	kSniperTapToTakeItDown = 51000,
	kSniperTapToBringItUpAtNoZoom = 53000,
	kSniperPictureAtNoZoom = 54000,
	kSniperTapToTakeItDownAgain = 55000,
	kSniperHoldAgainFrom = 57000,
	kSniperHoldAgainUntil = 59000,
	kSniperShotsFrom = 60000,
	kSniperShotsUntil = 80000,
	kSniperShotEvery = 3000,
	kSniperShotLasts = 500,
	kSniperLastTap = 82000,
	kSniperEndAtSecond = 84,

	// Pictures named for these instead of a state, because each of those views is the rifle lying idle
	kSniperPictureNumberAtFullZoom = 30,
	kSniperPictureNumberAtNoZoom = 31
};

// gun=15's last step. Only the pulse rifle's ammunition is touched, and everything after that is the common code answering the same requests as his keys. It gives back true when it's finished.
static bool Hudson_GunTriesChangingWeapon(PLAYER_STATUS *status, DWORD now)
{
	static bool emptied = false;
	static bool pressAgainWhileChanging = false;
	static bool letGoOfTheKey = false;
	static int presses = 0;
	static DWORD idleSince = 0;

	if (!emptied)
	{
		emptied = true;

		for (int slot = 0; slot < MAX_NO_OF_WEAPON_SLOTS; slot++)
		{
			PLAYER_WEAPON_DATA *const weapon = &status->WeaponSlot[slot];

			if (weapon->WeaponIDNumber == WEAPON_PULSERIFLE)
			{
				weapon->PrimaryRoundsRemaining = 0;
				weapon->PrimaryMagazinesRemaining = 0;
				weapon->SecondaryRoundsRemaining = 0;
				weapon->SecondaryMagazinesRemaining = 0;
			}
		}

		LogString("gun: emptied the pulse rifle, to try Next Weapon and Previous Weapon");
	}

	bool const gunIsIdle = status->WeaponSlot[status->SelectedWeaponSlot].CurrentState == WEAPONSTATE_IDLE;

	if (pressAgainWhileChanging)
	{
		// The game takes a press with no frame of the key being up as the same press held down, and ignores it. So one frame goes by with nothing pressed, as it does for a player's finger.
		if (!gunIsIdle)
		{
			if (letGoOfTheKey)
			{
				letGoOfTheKey = false;
				pressAgainWhileChanging = false;
				status->Mvt_InputRequests.Flags.Rqst_NextWeapon = 1;
				LogString("gun: pressed Next Weapon again while changing");
			}
			else
			{
				letGoOfTheKey = true;
			}
		}

		idleSince = now;
		return false;
	}

	if (!gunIsIdle)
	{
		idleSince = now;
		return false;
	}

	if (idleSince == 0)
	{
		idleSince = now;
	}

	if (now - idleSince < kGunChangeWaitMilliseconds)
	{
		return false;
	}

	idleSince = now;

	if (presses >= kGunNextPresses + kGunPreviousPresses + kGunPressPairs)
	{
		return true;
	}

	if (presses < kGunNextPresses)
	{
		status->Mvt_InputRequests.Flags.Rqst_NextWeapon = 1;
		LogString("gun: pressed Next Weapon");
	}
	else if (presses < kGunNextPresses + kGunPreviousPresses)
	{
		status->Mvt_InputRequests.Flags.Rqst_PreviousWeapon = 1;
		LogString("gun: pressed Previous Weapon");
	}
	else
	{
		status->Mvt_InputRequests.Flags.Rqst_NextWeapon = 1;
		pressAgainWhileChanging = true;
		LogString("gun: pressed Next Weapon, and will press it again while changing");
	}

	presses++;
	return false;
}

// True for one frame, the first one at or after this moment. A press has to be let go again before the scope has finished rising,
// which takes a tenth of a second, and one frame is the only length that's safe however slowly the game is running.
static bool Hudson_OneFrameAt(DWORD now, DWORD moment, bool *done)
{
	if (*done || now < moment)
	{
		return false;
	}

	*done = true;
	return true;
}

// Holds the scope's key down, and says yes once the scope has risen and the gun has come to rest with it up.
static bool Hudson_GunHoldsScopeUp(PLAYER_STATUS *status, int state)
{
	static bool hasRisen = false;

	status->Mvt_InputRequests.Flags.Rqst_FireSecondaryWeapon = 1;

	if (state == kRevolverState_ScopeRises)
	{
		hasRisen = true;
	}

	if (hasRisen && state == WEAPONSTATE_IDLE)
	{
		hasRisen = false;
		return true;
	}

	return false;
}

// The revolver's reloads and gun changes that the timed steps never reach. A player gets to all of them, so each has to have happened once in the real game:
//   the reload key on a full gun, which should do nothing;
//   the key on a gun with nothing spent in it, so there are no cases to throw out and it only opens. The way to get a gun like that is to stop a reload part way;
//   too few spare rounds to fill the gun, so the loading ends early;
//   the reload key with the scope up, which brings the scope down first. Once with the scope's key still held, which stops the loading after one round and puts the scope back up, and once with it let go;
//   another gun with the scope's key held, which brings the scope down and changes gun, and then another gun with the scope already down;
//   another gun while it loads, which waits for the gun to close, and then a reload when the revolver comes back, to show the first one left nothing behind;
//   a gun emptied with the scope's key held, which shouldn't reload by itself until the key is let go.
// Each step waits for the gun to come to rest instead of watching a clock, because the pictures this test saves can hold up a frame for over a second.
// Each one writes a line to the log when it happens, so a step that never happened is a line missing from the log.
static void Hudson_GunTriesRevolverReloads(PLAYER_STATUS *status, DWORD seconds)
{
	enum
	{
		kPressOnAFullGun,
		kSeeNothingHappen,
		kFireOneThenReload,
		kStopTheLoadingEarly,
		kReloadWithNothingSpent,
		kWaitUntilFullAgain,
		kFireThreeThenReload,
		kGiveTheSparesBack,
		kReloadHoldingTheScopeUp,
		kKeepHoldingUntilScopeIsBackUp,
		kLetTheScopeComeDown,
		kReloadThenLetGoOfTheScope,
		kWaitUntilFullBeforeChanging,
		kPressNextWithTheScopeUp,
		kKeepHoldingUntilGunHasGone,
		kChangeGunWithTheScopeDown,
		kWaitUntilRevolverIsBack,
		kFireTwoThenReload,
		kChangeGunWhileLoading,
		kWaitUntilGunHasGone,
		kReloadOnceBack,
		kWaitUntilFullBeforeEmptying,
		kScopeUpToEmptyIt,
		kEmptyItHoldingTheScope,
		kKeepHoldingOnAnEmptyGun,
		kAllDone
	};

	static int step = kPressOnAFullGun;
	static int stepOnceBack = kAllDone;
	static DWORD pressedAtSecond = 0;

	PLAYER_WEAPON_DATA *const weaponPtr = &status->WeaponSlot[status->SelectedWeaponSlot];
	int const state = (int)weaponPtr->CurrentState;
	bool const atRest = state == WEAPONSTATE_IDLE;
	int const rounds = weaponPtr->PrimaryRoundsRemaining >> ONE_FIXED_SHIFT;
	bool const onTheRevolver = (int)status->SelectedWeaponSlot == kGunRevolverSlot - 1;

	switch (step)
	{
		case kPressOnAFullGun:
			if (atRest && rounds == kGunRevolverHolds)
			{
				LogString("gun: pressed the reload key on a full gun");
				Weapon_ReloadKeyPressed(status);
				pressedAtSecond = seconds;
				step = kSeeNothingHappen;
			}
			break;

		// Long enough for the gun to start a reload if it was going to, and the log would show it. The count goes up in whole seconds, so 2 is at least one full second.
		case kSeeNothingHappen:
			if (seconds >= pressedAtSecond + 2)
			{
				step = kFireOneThenReload;
			}
			break;

		// The game fires after this function has run, so the trigger is let go as soon as the round has gone, and that makes one shot
		case kFireOneThenReload:
			if (rounds == kGunRevolverHolds)
			{
				status->Mvt_InputRequests.Flags.Rqst_FirePrimaryWeapon = 1;
			}
			else if (atRest)
			{
				LogString("gun: pressed the reload key with one case spent");
				Weapon_ReloadKeyPressed(status);
				step = kStopTheLoadingEarly;
			}
			break;

		// A touch of the scope's key stops the loading after the round going in. It's let go at once, so the scope itself doesn't come up.
		case kStopTheLoadingEarly:
			if (state == kRevolverState_LoadRound && rounds >= 2)
			{
				LogString("gun: touched the scope's key to stop the loading");
				status->Mvt_InputRequests.Flags.Rqst_FireSecondaryWeapon = 1;
				step = kReloadWithNothingSpent;
			}
			break;

		case kReloadWithNothingSpent:
			if (atRest)
			{
				LogString("gun: pressed the reload key with nothing spent");
				Weapon_ReloadKeyPressed(status);
				step = kWaitUntilFullAgain;
			}
			break;

		case kWaitUntilFullAgain:
			if (atRest && rounds == kGunRevolverHolds)
			{
				step = kFireThreeThenReload;
			}
			break;

		// Three cases and two live rounds in the gun, and one spare: the two go back with the spare, so three rounds are all there are to load
		case kFireThreeThenReload:
			if (rounds > kGunRevolverHolds - 3)
			{
				status->Mvt_InputRequests.Flags.Rqst_FirePrimaryWeapon = 1;
			}
			else if (atRest)
			{
				LogString("gun: left one spare round and pressed the reload key with three cases spent");
				weaponPtr->PrimaryMagazinesRemaining = 1;
				Weapon_ReloadKeyPressed(status);
				step = kGiveTheSparesBack;
			}
			break;

		// The last reload used up the spares, and the reload key does nothing without any
		case kGiveTheSparesBack:
			if (atRest)
			{
				weaponPtr->PrimaryMagazinesRemaining = kGunRevolverSparesForTheLastSteps;
				step = kReloadHoldingTheScopeUp;
			}
			break;

		case kReloadHoldingTheScopeUp:
			if (Hudson_GunHoldsScopeUp(status, state))
			{
				LogString("gun: pressed the reload key with the scope up, still holding the scope's key");
				Weapon_ReloadKeyPressed(status);
				step = kKeepHoldingUntilScopeIsBackUp;
			}
			break;

		case kKeepHoldingUntilScopeIsBackUp:
			if (Hudson_GunHoldsScopeUp(status, state))
			{
				step = kLetTheScopeComeDown;
			}
			break;

		// Nothing is held here, and letting go is what brings it down
		case kLetTheScopeComeDown:
			if (state == kRevolverState_ScopeLastBitDown)
			{
				step = kReloadThenLetGoOfTheScope;
			}
			break;

		// The key is held for this one frame and not after it, so the loading isn't stopped this time
		case kReloadThenLetGoOfTheScope:
			if (Hudson_GunHoldsScopeUp(status, state))
			{
				LogString("gun: pressed the reload key with the scope up, then let go of the scope's key");
				Weapon_ReloadKeyPressed(status);
				step = kWaitUntilFullBeforeChanging;
			}
			break;

		case kWaitUntilFullBeforeChanging:
			if (atRest && rounds == kGunRevolverHolds)
			{
				step = kPressNextWithTheScopeUp;
			}
			break;

		case kPressNextWithTheScopeUp:
			if (Hudson_GunHoldsScopeUp(status, state))
			{
				LogString("gun: pressed Next Weapon with the scope up, still holding the scope's key");
				status->Mvt_InputRequests.Flags.Rqst_NextWeapon = 1;
				stepOnceBack = kChangeGunWithTheScopeDown;
				step = kKeepHoldingUntilGunHasGone;
			}
			break;

		// A player's finger stays where it is, so the key is held all the way through
		case kKeepHoldingUntilGunHasGone:
			if (onTheRevolver)
			{
				status->Mvt_InputRequests.Flags.Rqst_FireSecondaryWeapon = 1;
			}
			else
			{
				step = kWaitUntilRevolverIsBack;
			}
			break;

		case kChangeGunWithTheScopeDown:
			if (atRest)
			{
				LogString("gun: pressed Next Weapon with the scope down");
				status->Mvt_InputRequests.Flags.Rqst_NextWeapon = 1;
				stepOnceBack = kFireTwoThenReload;
				step = kWaitUntilGunHasGone;
			}
			break;

		// The test asks for its own gun back by itself, every frame, as soon as it's on another
		case kWaitUntilRevolverIsBack:
			if (onTheRevolver && atRest)
			{
				step = stepOnceBack;
			}
			break;

		case kFireTwoThenReload:
			if (rounds > kGunRevolverHolds - 2)
			{
				status->Mvt_InputRequests.Flags.Rqst_FirePrimaryWeapon = 1;
			}
			else if (atRest)
			{
				LogString("gun: pressed the reload key with two cases spent");
				Weapon_ReloadKeyPressed(status);
				step = kChangeGunWhileLoading;
			}
			break;

		case kChangeGunWhileLoading:
			if (state == kRevolverState_LoadRound && rounds >= 1)
			{
				LogString("gun: pressed Next Weapon while it loads");
				status->Mvt_InputRequests.Flags.Rqst_NextWeapon = 1;
				stepOnceBack = kReloadOnceBack;
				step = kWaitUntilGunHasGone;
			}
			break;

		case kWaitUntilGunHasGone:
			if (!onTheRevolver)
			{
				step = kWaitUntilRevolverIsBack;
			}
			break;

		case kReloadOnceBack:
			LogString("gun: pressed the reload key after coming back to the revolver");
			Weapon_ReloadKeyPressed(status);
			step = kWaitUntilFullBeforeEmptying;
			break;

		case kWaitUntilFullBeforeEmptying:
			if (atRest && rounds == kGunRevolverHolds)
			{
				step = kScopeUpToEmptyIt;
			}
			break;

		case kScopeUpToEmptyIt:
			if (Hudson_GunHoldsScopeUp(status, state))
			{
				step = kEmptyItHoldingTheScope;
			}
			break;

		case kEmptyItHoldingTheScope:
			status->Mvt_InputRequests.Flags.Rqst_FireSecondaryWeapon = 1;

			if (rounds > 0)
			{
				status->Mvt_InputRequests.Flags.Rqst_FirePrimaryWeapon = 1;
			}
			else if (atRest)
			{
				LogString("gun: emptied it with the scope's key still held");
				pressedAtSecond = seconds;
				step = kKeepHoldingOnAnEmptyGun;
			}
			break;

		// As on the full gun: long enough for a reload to start if it was going to, and the log would show it. Then the key is let go.
		case kKeepHoldingOnAnEmptyGun:
			status->Mvt_InputRequests.Flags.Rqst_FireSecondaryWeapon = 1;

			if (seconds >= pressedAtSecond + 2)
			{
				LogString("gun: let go of the scope's key on an empty gun");
				step = kAllDone;
			}
			break;

		default:
			break;
	}
}

// crouchat=N (added 2026-12-05 for the AvP port, for the look under AvPx's water: a crouched marine's eye is 1000 above his feet, a standing one's
// 1750, view.cpp): from N seconds after his first frame he holds crouch, every frame, as a player holding the key. The game crouches only on a press
// (pmove.cpp: CrouchKeyDebounced is set by a frame without the key), so his frames before N, without it, make the press count
void Hudson_CrouchInput(void *playerStatus)
{
	if (!HudsonRunIsOn || plan.crouchAtSeconds == 0 || levelHasEnded || !playerStatus)
	{
		return;
	}

	static DWORD started = 0;
	static bool said = false;
	DWORD const now = HudsonRunClock();

	if (started == 0)
	{
		started = now;
	}

	if (now - started < (DWORD)plan.crouchAtSeconds * 1000)
	{
		return;
	}

	((PLAYER_STATUS *)playerStatus)->Mvt_InputRequests.Flags.Rqst_Crouch = 1;

	if (!said)
	{
		LogString("hudson: crouchat: he crouches now, " + std::to_string(plan.crouchAtSeconds) + " s after his first frame, and stays crouched");
		said = true;
	}
}

// With gun= on the command line, presses the player's keys for this frame: gets the guns, picks the one asked for, holds the trigger through its states and lets go, one thing at a time by the clock. The game calls it straight after reading the real keys.
void Hudson_GunInput(void *playerStatus)
{
	if (!HudsonRunIsOn || plan.gunSlot == 0 || levelHasEnded)
	{
		return;
	}

	static DWORD started = 0;
	static bool gaveThem = false;
	static int lastState = -1, lastRounds = -1, lastSpares = -1, lastSlot = -1;
	static DWORD stateStarted = 0;
	static bool pictureTaken[kGunMostStatesWithPictures] = { false };

	PLAYER_STATUS *const status = (PLAYER_STATUS *)playerStatus;
	DWORD const now = HudsonRunClock();

	if (started == 0)
	{
		started = now;
	}

	DWORD const seconds = (now - started) / 1000;
	bool const everySlot = plan.gunSlot == kGunEverySlot;
	DWORD const slotsGoneBy = seconds >= kGunChooseAtSecond ? (seconds - kGunChooseAtSecond) / kGunSecondsOnEachSlot : 0;
	int const wantedSlot = everySlot ? (slotsGoneBy < kGunSlotsInTurn ? (int)slotsGoneBy + 1 : kGunSlotsInTurn) : plan.gunSlot;
	bool const triesChanging = everySlot && seconds >= kGunChangeFromSecond;
	bool const finishedChanging = triesChanging && Hudson_GunTriesChangingWeapon(status, now);

	if (!gaveThem && seconds >= kGunGiveAtSecond)
	{
		gaveThem = true;

		if (plan.classSlider)
		{
			// A class keeps what it started with, so the run shows that rather than giving him everything.
			char line[96];

			_snprintf(line, sizeof(line) - 1, "class: he is class %d, in a %s game", (int)netGameData.myCharacterSubType, netGameData.skirmishMode ? "skirmish" : "another kind of");
			line[sizeof(line) - 1] = 0;
			LogString(line);

			for (int slot = 0; slot < MAX_NO_OF_WEAPON_SLOTS; slot++)
			{
				PLAYER_WEAPON_DATA const *const weapon = &status->WeaponSlot[slot];

				if (weapon->Possessed == 1)
				{
					_snprintf(line, sizeof(line) - 1, "class: slot %d weapon %d rounds %d spares %d", slot, (int)weapon->WeaponIDNumber, weapon->PrimaryRoundsRemaining >> ONE_FIXED_SHIFT, weapon->PrimaryMagazinesRemaining);
					line[sizeof(line) - 1] = 0;
					LogString(line);
				}
			}
		}
		else
		{
			GiveAllWeaponsCheat();
			LogString("gun: gave him all the weapons, the way GIVEALLWEAPONS does");
		}
	}

	// Asked for every frame until it happens, because the game only listens while a gun is idle. An empty slot never happens, and the log shows that.
	if (!triesChanging && seconds >= kGunChooseAtSecond && (int)status->SelectedWeaponSlot != wantedSlot - 1)
	{
		status->Mvt_InputRequests.Flags.Rqst_WeaponNo = wantedSlot;
	}

	if (everySlot && !triesChanging && seconds >= kGunChooseAtSecond && (seconds - kGunChooseAtSecond) % kGunSecondsOnEachSlot == kGunSecondsOnEachSlot - 1)
	{
		status->Mvt_InputRequests.Flags.Rqst_FirePrimaryWeapon = 1;
	}

	if (!everySlot && ((seconds >= kGunFireFromSecond && seconds < kGunFireUntilSecond) || (seconds >= kGunFireAgainFromSecond && seconds < kGunFireAgainUntilSecond)))
	{
		status->Mvt_InputRequests.Flags.Rqst_FirePrimaryWeapon = 1;
	}

	bool const sniper = !everySlot && plan.gunSlot == kGunSniperSlot;

	if (sniper)
	{
		static bool tookItDown = false, broughtItUp = false, tookItDownAgain = false, lastTap = false, pictureAtFull = false, pictureAtNone = false;
		DWORD const sinceStart = now - started;

		bool const secondary = (sinceStart >= kSniperHoldToFullZoomFrom && sinceStart < kSniperHoldToFullZoomUntil)
			|| (sinceStart >= kSniperHoldAgainFrom && sinceStart < kSniperHoldAgainUntil)
			|| Hudson_OneFrameAt(sinceStart, kSniperTapToTakeItDown, &tookItDown)
			|| Hudson_OneFrameAt(sinceStart, kSniperTapToBringItUpAtNoZoom, &broughtItUp)
			|| Hudson_OneFrameAt(sinceStart, kSniperTapToTakeItDownAgain, &tookItDownAgain)
			|| Hudson_OneFrameAt(sinceStart, kSniperLastTap, &lastTap);

		bool const primary = (sinceStart >= kSniperShootThroughScopeFrom && sinceStart < kSniperShootThroughScopeUntil)
			|| (sinceStart >= kSniperShotsFrom && sinceStart < kSniperShotsUntil && (sinceStart - kSniperShotsFrom) % kSniperShotEvery < kSniperShotLasts);

		if (secondary)
		{
			status->Mvt_InputRequests.Flags.Rqst_FireSecondaryWeapon = 1;
		}

		if (primary)
		{
			status->Mvt_InputRequests.Flags.Rqst_FirePrimaryWeapon = 1;
		}

		if (plan.pictures && Hudson_OneFrameAt(sinceStart, kSniperPictureAtFullZoom, &pictureAtFull))
		{
			gunPictureState = kSniperPictureNumberAtFullZoom;
			gunPictureSlot = plan.gunSlot;
			pictureIsDue = true;
		}

		if (plan.pictures && Hudson_OneFrameAt(sinceStart, kSniperPictureAtNoZoom, &pictureAtNone))
		{
			gunPictureState = kSniperPictureNumberAtNoZoom;
			gunPictureSlot = plan.gunSlot;
			pictureIsDue = true;
		}
	}

	if (!everySlot && !sniper && ((seconds >= kGunSecondaryFromSecond && seconds < kGunSecondaryUntilSecond) || seconds == kGunFirstTapAtSecond || seconds == kGunSecondTapAtSecond || seconds == kGunThirdTapAtSecond || seconds == kGunFourthTapAtSecond))
	{
		status->Mvt_InputRequests.Flags.Rqst_FireSecondaryWeapon = 1;
	}

	// And a shot after each of the last three taps, so that a gun with three kinds of round fires each
	if (!everySlot && !sniper && (seconds == kGunFireWithSecondaryAtSecond || seconds == 55 || seconds == 56 || seconds == 60 || seconds == 61 || seconds == 65 || seconds == 66))
	{
		status->Mvt_InputRequests.Flags.Rqst_FirePrimaryWeapon = 1;
	}

	// A shot, then the reload key on a gun that's only part full, which is the case an empty gun's own reload doesn't try
	static bool pressedReloadPartFull = false;

	if (!everySlot && !sniper && seconds == kGunPartFullShotAtSecond)
	{
		status->Mvt_InputRequests.Flags.Rqst_FirePrimaryWeapon = 1;
	}

	if (!everySlot && !sniper && !pressedReloadPartFull && seconds >= kGunPartFullReloadKeyAtSecond)
	{
		pressedReloadPartFull = true;
		LogString("gun: pressed the reload key on a part-full gun");
		Weapon_ReloadKeyPressed(status);
	}

	// The M79 alone: see the times above
	if (!everySlot && plan.gunSlot == kGunM79Slot)
	{
		if (seconds == kGunM79EmptyShotAtSecond)
		{
			status->Mvt_InputRequests.Flags.Rqst_FirePrimaryWeapon = 1;
		}

		if (seconds == kGunM79EmptyTapAtSecond)
		{
			status->Mvt_InputRequests.Flags.Rqst_FireSecondaryWeapon = 1;
		}
	}

	// In a level with a mirror, the marine in it is a real ghost, holding the gun he's holding. The log says which model that is,
	// a few seconds after he has chosen it, because a picture may well not be looking at the mirror.
	static bool saidWhoIsInTheMirror = false;
	extern BOOL Current_Level_Requires_Mirror_Image();
	extern NETGHOSTDATABLOCK PlayersMirrorGhost;

	if (!everySlot && !saidWhoIsInTheMirror && seconds >= kGunChooseAtSecond + 3 && Current_Level_Requires_Mirror_Image())
	{
		SECTION_DATA const *const root = PlayersMirrorGhost.HModelController.section_data;
		char line[160];

		saidWhoIsInTheMirror = true;
		_snprintf(line, sizeof(line) - 1, "gun: the marine in the mirror has the model %s, for weapon %d", (root && root->sempai && root->sempai->Hierarchy_Name) ? root->sempai->Hierarchy_Name : "none", PlayersMirrorGhost.CurrentWeapon);
		line[sizeof(line) - 1] = 0;
		LogString(line);
	}

	// And he turns round, because the mirror may be anywhere from where he starts. It takes pictures on the way, for seeing the
	// model in it, which the line above can only name.
	if (!everySlot && !plan.gunMarine && plan.pictures && seconds >= kGunMirrorTurnFromSecond && seconds < kGunMirrorTurnUntilSecond && Current_Level_Requires_Mirror_Image())
	{
		static DWORD lastMirrorPicture = 0;
		static int mirrorPictures = 0;
		DWORD const clock = HudsonRunClock();

		status->Mvt_InputRequests.Flags.Rqst_TurnRight = 1;
		status->Mvt_TurnIncrement = ONE_FIXED / 2;

		if (clock - lastMirrorPicture >= kGunMirrorPictureEveryMilliseconds)
		{
			lastMirrorPicture = clock;
			gunPictureState = kGunMirrorPicturesFrom + mirrorPictures++;
			gunPictureSlot = plan.gunSlot;
			pictureIsDue = true;
		}
	}

	// gunalien=yes: something to hit, 6 metres in front of him, a second before each of these. It stands still, and he looks at the
	// middle of it, because a look straight ahead from his eyes goes over its head.
	static int alienMadeAtSecond = -1;
	static char lastAlienName[SB_NAME_LENGTH] = { 0 };

	// gunmarine=yes: a marine with the model other players would see him holding this gun, facing him. He looks at it the same way.
	static bool madeTheMarine = false;

	if (!everySlot && plan.gunMarine && !madeTheMarine && seconds >= kGunMarineAtSecond)
	{
		int const weapon = (int)status->WeaponSlot[status->SelectedWeaponSlot].WeaponIDNumber;
		const char *const model = weapon == WEAPON_AUTOSHOTGUN ? "Marine with Shotgun"
			: weapon == WEAPON_SONICCANNON ? "Sniper Marine"
			: weapon == WEAPON_BEAMCANNON ? "Revolver Marine"
			: weapon == WEAPON_MYSTERYGUN ? "M79 Marine"
			: "marine with pulse rifle";
		DYNAMICSBLOCK const *const body = Player->ObStrategyBlock->DynPtr;
		VECTORCH spot = body->Position;
		VECTORCH towardHim;
		char line[96];

		madeTheMarine = true;
		spot.vx += MUL_FIXED(body->OrientMat.mat31, kGunMarineMetres);
		spot.vz += MUL_FIXED(body->OrientMat.mat33, kGunMarineMetres);

		STRATEGYBLOCK *const marine = CreateMarineBot(&spot, 0);
		SECTION *const section = GetNamedHierarchyFromLibrary("hnpcmarine", model);

		if (marine && section)
		{
			MARINE_STATUS_BLOCK *const marineStatus = (MARINE_STATUS_BLOCK *)marine->SBdataptr;

			Transmogrify_HModels(marine, &marineStatus->HModelController, section, 1, 1, 0);
			marineStatus->My_Gunflash_Section = GetThisSectionData(marineStatus->HModelController.section_data, "dum flash");

			towardHim.vx = -body->OrientMat.mat31;
			towardHim.vy = 0;
			towardHim.vz = -body->OrientMat.mat33;
			Normalise(&towardHim);
			MakeMatrixFromDirection(&towardHim, &marine->DynPtr->OrientMat);
			MatrixToEuler(&marine->DynPtr->OrientMat, &marine->DynPtr->OrientEuler);
			memcpy(lastAlienName, marine->SBname, SB_NAME_LENGTH);
		}

		_snprintf(line, sizeof(line) - 1, "gun: %s a marine with the model %s", (marine && section) ? "made" : "couldn't make", model);
		line[sizeof(line) - 1] = 0;
		LogString(line);
	}

	static int lastMarinePictureSecond = -1;

	if (!everySlot && plan.pictures && madeTheMarine && seconds > kGunMarineAtSecond && seconds < kGunFireFromSecond && seconds != lastMarinePictureSecond)
	{
		lastMarinePictureSecond = seconds;
		gunPictureState = kGunMarinePicturesFrom + seconds;
		gunPictureSlot = plan.gunSlot;
		pictureIsDue = true;
	}

	if (!everySlot && plan.gunAlien && alienMadeAtSecond != seconds
		&& (seconds == kGunSecondaryFromSecond - 1 || seconds == kGunFirstTapAtSecond - 1 || seconds == kGunSecondTapAtSecond - 1 || seconds == kGunThirdTapAtSecond - 1 || seconds == kGunFourthTapAtSecond - 1))
	{
		DYNAMICSBLOCK const *const body = Player->ObStrategyBlock->DynPtr;
		VECTORCH spot = body->Position;

		alienMadeAtSecond = seconds;
		spot.vx += MUL_FIXED(body->OrientMat.mat31, 6000);
		spot.vz += MUL_FIXED(body->OrientMat.mat33, 6000);
		CreateAlienBot(&spot, 0);

		STRATEGYBLOCK const *const made = TheAlienJustMadeAt(spot);

		if (made)
		{
			memcpy(lastAlienName, made->SBname, SB_NAME_LENGTH);
		}

		LogString(made ? "gun: made an alien 6 metres in front of him" : "gun: asked for an alien 6 metres in front of him, and none is there");
	}

	if (!everySlot && (plan.gunAlien || plan.gunMarine) && !NAME_ISNULL(lastAlienName))
	{
		STRATEGYBLOCK const *const alien = FindSBWithName(lastAlienName);

		if (alien && alien->SBdptr && alien->SBdptr->HModelControlBlock && alien->SBdptr->HModelControlBlock->section_data)
		{
			VECTORCH const middle = alien->SBdptr->HModelControlBlock->section_data->World_Offset;
			float const across = sqrtf((float)(middle.vx - Global_VDB_Ptr->VDB_World.vx) * (float)(middle.vx - Global_VDB_Ptr->VDB_World.vx)
				+ (float)(middle.vz - Global_VDB_Ptr->VDB_World.vz) * (float)(middle.vz - Global_VDB_Ptr->VDB_World.vz));

			// A full turn is 4096 here, and looking down is the way the numbers grow
			status->ViewPanX = ((int)(atan2f((float)(middle.vy - Global_VDB_Ptr->VDB_World.vy), across) * 4096.0f / 6.2831853f)) & 4095;
		}
	}

	if (!everySlot && !plan.gunAlien && plan.gunSlot == kGunStaffSlot)
	{
		if (seconds == kGunFirstTapAtSecond - 1) { status->ViewPanX = kGunAimUpALittle; }
		if (seconds == kGunSecondTapAtSecond - 1) { status->ViewPanX = kGunAimDown; }
		if (seconds == kGunThirdTapAtSecond - 1) { status->ViewPanX = kGunAimAtTheFloor; }
		if (seconds == kGunFourthTapAtSecond - 1) { status->ViewPanX = kGunAimUp; }
		if (seconds == kGunFourthTapAtSecond + 2) { status->ViewPanX = 0; }
	}

	// The reload key, once, with whatever is left in the gun by then
	static bool pressedReload = false;

	if (!everySlot && !pressedReload && seconds >= kGunReloadKeyAtSecond)
	{
		pressedReload = true;
		LogString("gun: pressed the reload key");
		Weapon_ReloadKeyPressed(status);
	}

	// Every couple of seconds, one frame before and after the lamp
	{
		static DWORD lastLampCompare = 0;

		if (plan.pictures && seconds >= kGunChooseAtSecond && lampCompareNumber < kGunLampComparesMost && now - lastLampCompare >= kGunLampCompareEveryTicks)
		{
			lastLampCompare = now;
			lampCompareNumber++;
			lampCompareIsDue = true;
		}
	}

	// Nothing in the level should be able to end this test early
	status->IsImmortal = 1;

	PLAYER_WEAPON_DATA const *const weaponPtr = &status->WeaponSlot[status->SelectedWeaponSlot];
	int const state = (int)weaponPtr->CurrentState;
	int const rounds = weaponPtr->PrimaryRoundsRemaining >> ONE_FIXED_SHIFT;
	int const spares = weaponPtr->PrimaryMagazinesRemaining;
	int const slot = (int)status->SelectedWeaponSlot;

	if (plan.gunSlot == kGunRevolverSlot && seconds >= kGunEndAtSecond)
	{
		Hudson_GunTriesRevolverReloads(status, seconds);
	}

	// Every frame of a reload: which move the model is on and how far through it, for telling a reload that plays from one that only waits
	if (state == WEAPONSTATE_RELOAD_PRIMARY)
	{
		static DWORD lastReloadPicture = 0;
		static int reloadPictures = 0;
		char reloading[160];

		_snprintf(reloading, sizeof(reloading) - 1, "gun: reload %.3f s timer %d type %d move %d through %d flags %d", (now - started) / 1000.0, weaponPtr->StateTimeOutCounter, PlayersWeaponHModelController.Sequence_Type, PlayersWeaponHModelController.Sub_Sequence, PlayersWeaponHModelController.sequence_timer, PlayersWeaponHModelController.keyframe_flags);
		reloading[sizeof(reloading) - 1] = 0;
		LogString(reloading);

		if (plan.pictures && reloadPictures < kGunReloadPicturesMost && now - lastReloadPicture >= kGunReloadPictureEveryTicks)
		{
			lastReloadPicture = now;
			gunPictureState = kGunReloadPicturesFrom + reloadPictures++;
			gunPictureSlot = slot + 1;
			pictureIsDue = true;
		}
	}

	// How long a shot takes. The game fires after this function has run, so when a round has just gone, the time since this function last ran is the frame that fired it. It's set against the ordinary frames since the shot before.
	{
		static int64_t lastTicks = 0, ticksPerSecond = 0;
		static double ordinaryMilliseconds = 0.0;
		static int ordinaryFrames = 0;
		int64_t ticks;

		if (ticksPerSecond == 0)
		{
			ticksPerSecond = Platform_TicksPerSecond();
		}

		ticks = Platform_Ticks();

		if (lastTicks != 0)
		{
			double const milliseconds = (double)(ticks - lastTicks) * 1000.0 / (double)ticksPerSecond;

			if (slot == lastSlot && rounds < lastRounds)
			{
				char line[120];

				_snprintf(line, sizeof(line) - 1, "gun: the frame of a shot took %.1f ms, the %d frames before it %.1f ms each", milliseconds, ordinaryFrames, ordinaryFrames ? ordinaryMilliseconds / ordinaryFrames : 0.0);
				line[sizeof(line) - 1] = 0;
				LogString(line);
				ordinaryMilliseconds = 0.0;
				ordinaryFrames = 0;
			}
			else
			{
				ordinaryMilliseconds += milliseconds;
				ordinaryFrames++;
			}
		}

		lastTicks = ticks;
	}

	if (state != lastState || rounds != lastRounds || spares != lastSpares || slot != lastSlot)
	{
		char line[160];

		_snprintf(line, sizeof(line) - 1, "gun: %.2f s slot %d weapon %d state %d rounds %d spares %d pile %d move %d zoom %.2f speed %d", (now - started) / 1000.0, slot + 1, (int)weaponPtr->WeaponIDNumber, state, rounds, spares, (int)weaponPtr->PrimaryLeftoverRounds, PlayersWeaponHModelController.Sub_Sequence, CameraZoomScale, (int)status->Encumberance.MovementMultiple);
		line[sizeof(line) - 1] = 0;

		// A gun's own state, as plain numbers
		std::string whole = line;
		const WEAPON_HOOKS *const hooks = (int)weaponPtr->WeaponIDNumber >= 0 ? TemplateWeapon[weaponPtr->WeaponIDNumber].Hooks : NULL;

		if (hooks && hooks->OwnState && hooks->OwnStateSize > 0 && hooks->OwnStateSize % sizeof(int) == 0)
		{
			whole += " own";

			for (int i = 0; i < hooks->OwnStateSize / (int)sizeof(int) && i < 32; i++)
			{
				whole += " " + std::to_string(((const int *)hooks->OwnState)[i]);
			}
		}

		LogString(whole);

		if (state != lastState)
		{
			stateStarted = now;
		}

		// Each gun has its own pictures, on a run that goes through them all
		if (slot != lastSlot)
		{
			memset(pictureTaken, 0, sizeof(pictureTaken));
		}

		lastState = state;
		lastRounds = rounds;
		lastSpares = spares;
		lastSlot = slot;
	}

	if (plan.pictures && slot == wantedSlot - 1 && state >= 0 && state < kGunMostStatesWithPictures && !pictureTaken[state] && now - stateStarted >= kGunPictureAfterTicks)
	{
		pictureTaken[state] = true;
		gunPictureState = state;
		gunPictureSlot = slot + 1;
		pictureIsDue = true;
	}

	static DWORD lastFiringPicture = 0;
	static int firingPictures = 0;

	if (plan.pictures && !everySlot && slot == wantedSlot - 1 && status->Mvt_InputRequests.Flags.Rqst_FirePrimaryWeapon && !pictureIsDue && now - lastFiringPicture >= kGunFiringPictureEveryTicks)
	{
		lastFiringPicture = now;
		gunPictureState = kGunFiringPicturesFrom + firingPictures++;
		gunPictureSlot = slot + 1;
		pictureIsDue = true;
	}

	DWORD const endAtSecond = sniper ? (DWORD)kSniperEndAtSecond : plan.gunSlot == kGunRevolverSlot ? (DWORD)kGunRevolverEndAtSecond : (DWORD)kGunEndAtSecond;

	if (everySlot ? (finishedChanging || seconds >= kGunChangeLatestEndSecond) : seconds >= endAtSecond)
	{
		EndTheLevel("it finished", kHudsonExitFinished);
	}
}

// The marine, if he's still there and alive. Looked up each time, because the game can destroy him at any moment, and something kept from before would then point at nothing.
static STRATEGYBLOCK *TheMarine()
{
	if (marineStage == kMarineNotMade)
	{
		return 0;
	}

	STRATEGYBLOCK *const found = FindSBWithName(marineName);

	if (!found || found->I_SBtype != I_BehaviourMarine || !found->DynPtr || found->SBflags.please_destroy_me || found->SBDamageBlock.Health <= 0)
	{
		return 0;
	}

	return found;
}

// A marine has come down after a fall: passes it on to the walk, which is how a walk finds out, since nothing is hurt in a run.
void Hudson_MarineLanded(const STRATEGYBLOCK *marine, int fallingSpeed, bool wouldKillHim)
{
	if (!HudsonRunIsOn)
	{
		return;
	}

	if (marineStage == kMarineWalking && marine == TheMarine())
	{
		HudsonNav_MarineLanded(marine, fallingSpeed, wouldKillHim);
	}
}

// Two things in the same place would push each other apart, and he's standing where the player is. So neither counts as being there for the other: the game's collisions pass over anything that can't be seen.
static void HideFromCollisionsAndTheCamera(STRATEGYBLOCK *marine)
{
	Player->ObFlags |= ObFlag_NotVis;

	// In a fight he has to be seen, and to be something a claw can hit, so only the player goes unseen.
	if (marine && marine->SBdptr && !plan.combatAlien)
	{
		marine->SBdptr->ObFlags |= ObFlag_NotVis;
	}
}

// Writes one line in the log: the room and the view, what has just happened, and where he and the camera are, looking which way.
static void SayWhereHeIs(const char *what, LONG frame, const STRATEGYBLOCK *marine)
{
	char line[300] = { 0 };

	_snprintf(line, sizeof(line) - 1, "hudson: room %ld, view %d of %d: %s at frame %ld. He's at %d %d %d, facing %d %d. The camera is at %d %d %d, looking %d %d %d", roomsReached, viewNow + 1, plan.views, what, frame,
		marine->DynPtr->Position.vx, marine->DynPtr->Position.vy, marine->DynPtr->Position.vz, marine->DynPtr->OrientMat.mat31, marine->DynPtr->OrientMat.mat33,
		Global_VDB_Ptr->VDB_World.vx, Global_VDB_Ptr->VDB_World.vy, Global_VDB_Ptr->VDB_World.vz, Global_VDB_Ptr->VDB_Mat.mat13, Global_VDB_Ptr->VDB_Mat.mat23, Global_VDB_Ptr->VDB_Mat.mat33);
	LogString(line);
}

// A wall that wall= chose to stand in front of: the place to stand, its room and polygon, and how far its picture goes across and down, in pixels.
struct WallChoice
{
	HudsonWallSpot spot;
	int room;
	int polygon;
	double acrossThePicture;    // how far its corners' picture coordinates go, in the picture's own pixels. Nothing goes wrong if they're 0: the log just says so
	double downThePicture;
	uint32_t pictureWidth;
	uint32_t pictureHeight;
};

// How far a polygon's corners go across its picture and down it. They stay at 0 if the polygon's list of them is out of range or too short. A polygon with an animated texture never gets here: its list holds something else.
static void MeasureThePicture(const SHAPEHEADER *shape, const POLYHEADER *polygon, int corners, WallChoice *wall)
{
	wall->acrossThePicture = 0.0;
	wall->downThePicture = 0.0;

	uint32_t const listNumber = (uint32_t)polygon->PolyColour >> TxDefn;

	if (listNumber >= (uint32_t)shape->sh_numuvlists || !shape->sh_textures[listNumber] || shape->sh_uvlistlengths[listNumber] < corners)
	{
		return;
	}

	const int *const coordinates = shape->sh_textures[listNumber];
	int leastAcross = 0, mostAcross = 0, leastDown = 0, mostDown = 0;

	for (int i = 0; i < corners; i++)
	{
		int const across = coordinates[i * 2], down = coordinates[i * 2 + 1];

		leastAcross = (i == 0 || across < leastAcross) ? across : leastAcross;
		mostAcross = (i == 0 || across > mostAcross) ? across : mostAcross;
		leastDown = (i == 0 || down < leastDown) ? down : leastDown;
		mostDown = (i == 0 || down > mostDown) ? down : mostDown;
	}

	wall->acrossThePicture = (double)mostAcross - (double)leastAcross;
	wall->downThePicture = (double)mostDown - (double)leastDown;
}

// The biggest first. The two numbers after that are only so that two walls of the same size always come in the same order, because a run has to be able to be repeated.
static bool ComesFirst(const WallChoice &a, const WallChoice &b)
{
	if (a.spot.size != b.spot.size)
	{
		return a.spot.size > b.spot.size;
	}

	return (a.room != b.room) ? a.room < b.room : a.polygon < b.polygon;
}

// Every polygon in one room that's a wall showing the picture asked for, with room to stand in front of it inside that same room.
static void FindWallsInRoom(MODULE *room, int roomNumber, std::vector<WallChoice> *walls)
{
	// A module with a behaviour of its own, like a door, can move while he's looking at it.
	if (!room->m_mapptr || room->m_sbptr)
	{
		return;
	}

	SHAPEHEADER const *const shape = GetShapeData(room->m_mapptr->MapShape);

	if (!shape || !shape->items || !shape->points || !*shape->points || !shape->sh_normals || !*shape->sh_normals)
	{
		return;
	}

	const VECTORCH *const points = (const VECTORCH *)*shape->points;

	for (int polygonNumber = 0; polygonNumber < shape->numitems; polygonNumber++)
	{
		const POLYHEADER *const polygon = (const POLYHEADER *)shape->items[polygonNumber];

		// A polygon with only a colour has no texture, that number means something else. A see-through one doesn't go through the depth maps, so it would look like a failure when it isn't. An animated one changes between
		// two pictures of the same thing.
		if (!polygon || polygon->PolyItemType == I_ZB_GouraudPolygon || (polygon->PolyFlags & (iflag_notvis | iflag_transparent | iflag_txanim)))
		{
			continue;
		}

		uint32_t const texture = (uint32_t)polygon->PolyColour & ClrTxDefn;
		uint32_t width = 0, height = 0;

		if (!Tex_GetRealSize(texture, &width, &height) || !HudsonPlan_PictureIsNamed(Tex_GetTextureDetails(texture).name.c_str(), plan.wall))
		{
			continue;
		}

		int const place = polygon->PolyNormalIndex;   // counted in single numbers, three for each polygon

		if (place < 0 || place > (shape->numitems - 1) * 3)
		{
			continue;
		}

		int corners[kMostCornersOfAWall][3];
		int count = 0;
		const int *const cornerNumbers = &polygon->Poly1stPt;
		bool cornersAreGood = true;

		for (; count < kMostCornersOfAWall && cornerNumbers[count] != kEndOfCorners; count++)
		{
			if (cornerNumbers[count] < 0 || cornerNumbers[count] >= shape->numpoints)
			{
				cornersAreGood = false;
				break;
			}

			VECTORCH const &point = points[cornerNumbers[count]];

			corners[count][0] = point.vx + room->m_world.vx;
			corners[count][1] = point.vy + room->m_world.vy;
			corners[count][2] = point.vz + room->m_world.vz;
		}

		VECTORCH const &face = *(const VECTORCH *)(*shape->sh_normals + place);
		WallChoice wall;

		if (cornersAreGood && HudsonPlan_WallSpot(corners, count, face.vx, face.vy, face.vz, &wall.spot))
		{
			VECTORCH standHere = { wall.spot.x, wall.spot.y, wall.spot.z };

			if (ModuleFromPosition(&standHere, (MODULE *)0) == room)
			{
				wall.room = roomNumber;
				wall.polygon = polygonNumber;
				wall.pictureWidth = width;
				wall.pictureHeight = height;
				MeasureThePicture(shape, polygon, count, &wall);
				walls->push_back(wall);
			}
		}
	}
}

// The wall this run asked for. False if the level hasn't that many.
static bool ChooseTheWall(HudsonWallSpot *chosen)
{
	SCENEMODULE const *const scene = MainSceneArray[0];   // the game only ever has the one

	if (!scene || !scene->sm_marray)
	{
		return false;
	}

	std::vector<WallChoice> walls;

	for (int i = 0; i < ModuleArraySize; i++)
	{
		MODULE *const room = scene->sm_marray[i];

		if (room && (!plan.wallRoom[0] || (room->name && _stricmp(room->name, plan.wallRoom) == 0)))
		{
			FindWallsInRoom(room, i, &walls);
		}
	}

	std::stable_sort(walls.begin(), walls.end(), ComesFirst);

	char line[300] = { 0 };

	// Each room's biggest wall, and the number to ask for it by, so that one run shows what the others could choose.
	std::vector<int> roomsSaid;

	for (size_t i = 0; i < walls.size(); i++)
	{
		if (std::find(roomsSaid.begin(), roomsSaid.end(), walls[i].room) == roomsSaid.end())
		{
			MODULE const *const room = scene->sm_marray[walls[i].room];

			roomsSaid.push_back(walls[i].room);
			_snprintf(line, sizeof(line) - 1, "hudson: wall number %d is the biggest in room %s, which has %d lights. Its size is %.0f", (int)i + 1, room->name ? room->name : "with no name", room->m_numlights, walls[i].spot.size);
			LogString(line);
		}
	}

	memset(line, 0, sizeof(line));

	_snprintf(line, sizeof(line) - 1, "hudson: this level has %d walls showing %s with room to stand in front of them, and wall number %d was asked for", (int)walls.size(), plan.wall, plan.wallRank);
	LogString(line);

	if ((int)walls.size() < plan.wallRank)
	{
		return false;
	}

	WallChoice const &wall = walls[plan.wallRank - 1];
	MODULE const *const room = scene->sm_marray[wall.room];

	*chosen = wall.spot;

	_snprintf(line, sizeof(line) - 1, "hudson: the wall is polygon %d of room %d, %s, which has %d lights. Its size is %.0f. He stands at %d %d %d, and the way to the wall is %d %d", wall.polygon, wall.room, room->name ? room->name : "with no name", room->m_numlights,
		wall.spot.size, wall.spot.x, wall.spot.y, wall.spot.z, wall.spot.towardsX, wall.spot.towardsZ);
	LogString(line);

	// Depth is a fraction of a picture's width, so how much world one picture covers says how deep it really is. This takes the picture's directions to line up with the wall's, which a polygon's may not.
	_snprintf(line, sizeof(line) - 1, "hudson: the wall is %.0f wide and %.0f tall, and shows %.0f across and %.0f down of a picture %u x %u. So one picture covers about %.0f across and %.0f down", wall.spot.wide, wall.spot.tall, wall.acrossThePicture, wall.downThePicture,
		wall.pictureWidth, wall.pictureHeight, HudsonPlan_OnePictureCovers(wall.spot.wide, wall.acrossThePicture, wall.pictureWidth), HudsonPlan_OnePictureCovers(wall.spot.tall, wall.downThePicture, wall.pictureHeight));
	LogString(line);

	return true;
}

// WHERE THE LEVEL'S FILM SCREEN IS (plotfilm=). wall= only reads the polygons of rooms with no behaviour of their own, and a film screen is not always one of those (Area52's is not: a run of 2026-12-15 found none
// there). So this looks at every place a level keeps polygons: all the rooms', and those of every object that is awake. It stands him in front of the biggest polygon that shows the screen's picture, as wall= would
// stand him, and sets the same numbers, so that the views of the run, and their steps along the "wall", are the ones wall= has. It says aloud what it found, and the level ends (the caller does it) when there is
// no film screen, or none with a place to stand in front of it.
static bool filmScreensLookedFor = false;
// True once the film screen of the level (plotfilm=) has been found and stands in for the wall= wall.
static bool filmScreenIsTheWall = false;
// The middle of that film screen's polygon in the world, as three numbers.
static int filmScreenMiddle[3] = { 0, 0, 0 };

// A Hudson run never looks for the level's film screens when the level loads (winmain.cpp says so in the log), so a run that wants one looks, once.
static void Hudson_LookForTheFilmScreens()
{
	extern void ScanImagesForFMVs();

	if (!filmScreensLookedFor)
	{
		filmScreensLookedFor = true;
		ScanImagesForFMVs();
	}
}

// One place to stand in front of a film screen's picture: where to stand and the polygon's middle, number and room.
struct FilmScreenPlace
{
	HudsonWallSpot spot;
	int middle[3];     // the middle of the polygon, in the world
	int polygon;       // its number in its shape
	int room;          // the room it's a polygon of, or -1 for an object's
};

// The polygons of one shape that show a film screen's picture. Each is a place to stand when it is upright, half a metre each way (HudsonPlan_WallSpot), and has a room to stand in. at and turn put the shape in the
// world: a room's polygons are placed by the room's place alone (turn is 0), an object's by its place and its turn. Gives back how many polygons showed the picture at all, so a refusal can say that they were there.
static int Hudson_FilmScreenPolygons(SHAPEHEADER const *shape, texID_t picture, VECTORCH const &at, MATRIXCH *turn, int roomNumber, MODULE const *room, std::vector<FilmScreenPlace> *found)
{
	if (!shape || !shape->items || !shape->points || !*shape->points || !shape->sh_normals || !*shape->sh_normals)
	{
		return 0;
	}

	VECTORCH const *const points = (VECTORCH const *)*shape->points;
	int showing = 0;

	for (int polygonNumber = 0; polygonNumber < shape->numitems; polygonNumber++)
	{
		POLYHEADER const *const polygon = (POLYHEADER const *)shape->items[polygonNumber];

		if (!polygon || polygon->PolyItemType == I_ZB_GouraudPolygon || (polygon->PolyFlags & iflag_notvis) || (((uint32_t)polygon->PolyColour & ClrTxDefn) != (uint32_t)picture))
		{
			continue;
		}

		showing++;

		int const place = polygon->PolyNormalIndex;   // counted in single numbers, three for each polygon

		if (place < 0 || place > (shape->numitems - 1) * 3)
		{
			continue;
		}

		int corners[kMostCornersOfAWall][3];
		int count = 0;
		int const *const cornerNumbers = &polygon->Poly1stPt;
		bool cornersAreGood = true;
		long long sum[3] = { 0, 0, 0 };

		for (; count < kMostCornersOfAWall && cornerNumbers[count] != kEndOfCorners; count++)
		{
			if (cornerNumbers[count] < 0 || cornerNumbers[count] >= shape->numpoints)
			{
				cornersAreGood = false;
				break;
			}

			VECTORCH point = points[cornerNumbers[count]];

			if (turn)
			{
				VECTORCH turned;

				RotateAndCopyVector(&point, &turned, turn);
				point = turned;
			}

			corners[count][0] = point.vx + at.vx;
			corners[count][1] = point.vy + at.vy;
			corners[count][2] = point.vz + at.vz;
			sum[0] += corners[count][0];
			sum[1] += corners[count][1];
			sum[2] += corners[count][2];
		}

		VECTORCH face = *(VECTORCH const *)(*shape->sh_normals + place);

		if (turn)
		{
			VECTORCH turned;

			RotateAndCopyVector(&face, &turned, turn);
			face = turned;
		}

		FilmScreenPlace candidate;

		if (!cornersAreGood || count < 3 || !HudsonPlan_WallSpot(corners, count, face.vx, face.vy, face.vz, &candidate.spot))
		{
			continue;
		}

		VECTORCH standHere = { candidate.spot.x, candidate.spot.y, candidate.spot.z };
		MODULE const *const standsIn = ModuleFromPosition(&standHere, (MODULE *)0);

		// A room's polygon needs room to stand in front of it inside that same room, as a wall= has. An object's only needs to be inside some room of the level.
		if (!standsIn || (room && standsIn != room))
		{
			continue;
		}

		for (int axis = 0; axis < 3; axis++)
		{
			candidate.middle[axis] = (int)(sum[axis] / count);
		}

		candidate.polygon = polygonNumber;
		candidate.room = roomNumber;
		found->push_back(candidate);
	}

	return showing;
}

// Puts where to stand in front of the film screen in place, and sets what a wall= sets. False, with the log saying why, when the level has no film screen, or none with a place to stand in front of it.
static bool Hudson_StandInFrontOfTheFilmScreen(VECTORCH *place)
{
	extern DISPLAYBLOCK *ActiveBlockList[];
	extern int NumActiveBlocks;

	char line[400];

	Hudson_LookForTheFilmScreens();

	SCENEMODULE const *const scene = MainSceneArray[0];   // the game only ever has the one
	std::vector<FilmScreenPlace> found;
	int screens = 0, showing = 0;

	for (uint32_t s = 0; s < NumberOfFMVTextures && s < MAX_NO_FMVTEXTURES; s++)
	{
		if (!FMVTexture[s].IsTriggeredPlotFMV)
		{
			continue;
		}

		screens++;

		for (int i = 0; scene && scene->sm_marray && i < ModuleArraySize; i++)
		{
			MODULE *const room = scene->sm_marray[i];

			if (room && room->m_mapptr)
			{
				showing += Hudson_FilmScreenPolygons(GetShapeData(room->m_mapptr->MapShape), FMVTexture[s].textureID, room->m_world, NULL, i, room, &found);
			}
		}

		// The objects that are awake. A room's own block has a room of its own (ObMyModule), and its polygons are the ones above.
		for (int i = 0; i < NumActiveBlocks; i++)
		{
			DISPLAYBLOCK *const block = ActiveBlockList[i];

			if (block && block->ObShapeData && !block->ObMyModule)
			{
				showing += Hudson_FilmScreenPolygons(block->ObShapeData, FMVTexture[s].textureID, block->ObWorld, &block->ObMat, -1, NULL, &found);
			}
		}
	}

	if (screens == 0)
	{
		LogString("hudson: plotfilm=: this level has no film screen (a picture of the FMVs folder with no film of its own), so there is none to stand in front of");
		return false;
	}

	if (found.empty())
	{
		_snprintf(line, sizeof(line) - 1, "hudson: plotfilm=: the level has %d film screen%s, and its picture is on %d polygon%s of the rooms and of the objects that are awake, but none is upright, half a metre across and tall, with room to stand in front of it", screens, screens == 1 ? "" : "s", showing, showing == 1 ? "" : "s");
		line[sizeof(line) - 1] = 0;
		LogString(line);
		return false;
	}

	// The biggest, and the first one found when two are as big
	size_t picked = 0;

	for (size_t i = 1; i < found.size(); i++)
	{
		if (found[i].spot.size > found[picked].spot.size)
		{
			picked = i;
		}
	}

	FilmScreenPlace const &screen = found[picked];

	// One screen can be two polygons, side by side or one over the other. Another place counts as another screen only if it is more than three metres from the one picked.
	int others = 0;

	for (size_t i = 0; i < found.size(); i++)
	{
		long long const across = (long long)found[i].middle[0] - screen.middle[0], up = (long long)found[i].middle[1] - screen.middle[1], along = (long long)found[i].middle[2] - screen.middle[2];

		others += (across * across + up * up + along * along > 3000LL * 3000LL) ? 1 : 0;
	}

	if (others > 0)
	{
		_snprintf(line, sizeof(line) - 1, "hudson: plotfilm=: the film screen's picture is on %d places more than three metres from the biggest, so the level has more than one film screen. He stands in front of the biggest, which is size %.0f", others, screen.spot.size);
		line[sizeof(line) - 1] = 0;
		LogString(line);
	}

	// Where each place that shows the picture is, so that a run can see which one it took and where the others are (the first eight)
	for (size_t i = 0; i < found.size() && i < 8; i++)
	{
		_snprintf(line, sizeof(line) - 1, "hudson: plotfilm=: place %d of %d showing the film screen's picture: %s polygon %d, %.0f wide and %.0f tall, at %d %d %d%s", (int)i + 1, (int)found.size(), found[i].room >= 0 ? "room" : "object", found[i].polygon,
			found[i].spot.wide, found[i].spot.tall, found[i].middle[0], found[i].middle[1], found[i].middle[2], i == picked ? " (the one he stands in front of)" : "");
		line[sizeof(line) - 1] = 0;
		LogString(line);
	}

	MODULE const *const room = (screen.room >= 0 && scene && scene->sm_marray) ? scene->sm_marray[screen.room] : NULL;

	_snprintf(line, sizeof(line) - 1, "hudson: plotfilm=: the film screen is polygon %d of %s %s, %.0f wide and %.0f tall, at %d %d %d. He stands at %d %d %d, and the way to it is %d %d", screen.polygon,
		screen.room >= 0 ? "room" : "an object that is awake, not a room's", room && room->name ? room->name : (screen.room >= 0 ? "with no name" : ""), screen.spot.wide, screen.spot.tall, screen.middle[0], screen.middle[1], screen.middle[2],
		screen.spot.x, screen.spot.y, screen.spot.z, screen.spot.towardsX, screen.spot.towardsZ);
	line[sizeof(line) - 1] = 0;
	LogString(line);

	place->vx = screen.spot.x;
	place->vy = screen.spot.y;
	place->vz = screen.spot.z;
	wallTowardsX = screen.spot.towardsX;
	wallTowardsZ = screen.spot.towardsZ;
	wallStandX = screen.spot.x;
	wallStandZ = screen.spot.z;
	filmScreenMiddle[0] = screen.middle[0];
	filmScreenMiddle[1] = screen.middle[1];
	filmScreenMiddle[2] = screen.middle[2];
	filmScreenIsTheWall = true;
	return true;
}

// The same steps the game takes to move a player in a network game.
static void MoveThePlayerTo(const VECTORCH &place)
{
	STRATEGYBLOCK *const block = Player->ObStrategyBlock;

	Player->ObWorld = block->DynPtr->Position = block->DynPtr->PrevPosition = place;
	block->containingModule = ModuleFromPosition(&Player->ObWorld, (MODULE *)0);
	playerPherModule = block->containingModule;
	Global_VDB_Ptr->VDB_World = Player->ObWorld;
	AllNewModuleHandler();
	DoObjectVisibilities();
}

// The lane probe puts the player down the same way (hudson_lanes.cpp). Added 2026-11-19: setting the place alone left the
// player's world place and his rooms behind, and the game had him back at the level's start.
void Hudson_MoveThePlayerTo(const VECTORCH &place)
{
	if (!HudsonRunIsOn || !Player || !Player->ObStrategyBlock || !Player->ObStrategyBlock->DynPtr)
	{
		return;
	}

	MoveThePlayerTo(place);
}

// Puts him and the player where this view looks from, at the height he's standing at now. False if that's in no room at all. He settles again before the view counts, so a floor that's a little lower there does no harm.
static bool StandForThisView(STRATEGYBLOCK *marine)
{
	int stepX = 0, stepZ = 0;

	HudsonPlan_WallViewPlace(viewNow, wallTowardsX, wallTowardsZ, &stepX, &stepZ);

	VECTORCH place = { wallStandX + stepX, marine->DynPtr->Position.vy, wallStandZ + stepZ };
	MODULE *const room = ModuleFromPosition(&place, (MODULE *)0);

	if (!room)
	{
		return false;
	}

	marine->DynPtr->Position = place;
	marine->DynPtr->PrevPosition = place;
	marine->containingModule = room;
	marinePlaceLastFrame = place;
	MoveThePlayerTo(place);

	return true;
}

// The rooms of a tour, nearest first. The first is the one he starts in.
static std::vector<int> tourRooms;
// Which of tourRooms the tour goes to next. It starts at 1 because the first is where he began, and at 0 when the player is in no room at all.
static size_t tourNext = 1;
// How many places of tourRooms the tour steps over between one room it visits and the next, so that the rooms visited are spread over the whole list.
static size_t tourStep = 1;

// Lists the level's rooms by how many doorways each is from the room the player starts in. The game's own list of which room joins which decides that, so the same level always gives the same tour.
static void PlanTheTour()
{
	MODULE *start = ModuleFromPosition(&Player->ObStrategyBlock->DynPtr->Position, (MODULE *)0);

	if (plan.tourFrom[0] && ModuleArraySize > 0)
	{
		MODULE *named = 0;

		for (int i = 0; i < AIModuleArraySize && !named; i++)
		{
			for (MODULE **room = AIModuleArray[i].m_module_ptrs; room && *room && !named; room++)
			{
				if ((*room)->name && _stricmp((*room)->name, plan.tourFrom) == 0)
				{
					named = *room;
				}
			}
		}

		if (named)
		{
			start = named;
			tourNext = 0;
		}
		else
		{
			LogString("hudson: this level has no room of the name in tourfrom=, so the tour starts where the player does");
		}
	}

	// A level made for a network game needn't have anywhere for one player to start. Then the tour begins with the level's first room that has anywhere to stand.
	bool const playerIsNowhere = !start;

	if (playerIsNowhere && AIModuleArray && AIModuleArraySize > 0 && AIModuleArray[0].m_module_ptrs)
	{
		start = AIModuleArray[0].m_module_ptrs[0];
		tourNext = 0;
		LogString("hudson: the level has put the player in no room, so the tour starts from the first room of the level");
	}

	if (!start || !start->m_aimodule || !AIModuleArray || start->m_aimodule->m_index < 0 || start->m_aimodule->m_index >= AIModuleArraySize)
	{
		LogString("hudson: the player isn't in a room the game knows the doorways of, so there's no tour");
		return;
	}

	std::vector<char> seen(AIModuleArraySize, 0);

	tourRooms.push_back(start->m_aimodule->m_index);
	seen[start->m_aimodule->m_index] = 1;

	for (size_t i = 0; i < tourRooms.size(); i++)
	{
		for (AIMODULE **next = AIModuleArray[tourRooms[i]].m_link_ptrs; next && *next; next++)
		{
			int const room = (*next)->m_index;

			if (room >= 0 && room < AIModuleArraySize && !seen[room])
			{
				seen[room] = 1;
				tourRooms.push_back(room);
			}
		}
	}

	// Without a room to start from, it spreads out over everything that joins up, because the nearest rooms are often all one corridor. With one, it's that room and its neighbours that were asked for.
	if (!plan.tourFrom[0] && plan.rooms > 0 && tourRooms.size() > (size_t)plan.rooms)
	{
		tourStep = tourRooms.size() / plan.rooms;
		tourNext = playerIsNowhere ? 0 : tourStep;
	}

	char line[120] = { 0 };

	_snprintf(line, sizeof(line) - 1, "hudson: a tour: %d rooms of this level's %d join up with the first, and %d were asked for", (int)tourRooms.size(), AIModuleArraySize, plan.rooms);
	LogString(line);
}

// How far the last place to stand was from the middle of its room, for the log. 0 means he's right in the middle.
static int awayFromTheMiddle = 0;

// A place to stand in a room: the middle of it, on its floor, so that he sees the room and not a doorway. A room can be made of several parts, so it's the middle of the biggest.
// If the middle has no floor, it's the nearest place on the list the game works out for its own marines and aliens to appear at, which were all tested the same way. They're written down relative to the room and at the
// floor's height. Either way he goes a little above the floor. False if there's nowhere.
static bool PlaceToStandIn(int room, VECTORCH *place)
{
	return HudsonNav_MiddleOfRoom(room, place, &awayFromTheMiddle);
}

// Finds where he goes next on the tour, and says so in the log. False if he's been in as many rooms as were asked for, or there are no more with anywhere to stand.
static bool NextPlaceOnTheTour(VECTORCH *place)
{
	while (roomsReached < plan.rooms && tourNext < tourRooms.size())
	{
		int const room = tourRooms[tourNext];

		if (PlaceToStandIn(room, place))
		{
			tourNext += tourStep;

			MODULE const *const module = ModuleFromPosition(place, (MODULE *)0);
			char line[160] = { 0 };

			_snprintf(line, sizeof(line) - 1, "hudson: next on the tour is room %d of the level, %s, at %d %d %d, %d from its middle", room, module->name ? module->name : "with no name", place->vx, place->vy, place->vz, awayFromTheMiddle);
			LogString(line);
			return true;
		}

		tourNext++;

		char line[100] = { 0 };

		_snprintf(line, sizeof(line) - 1, "hudson: room %d of the level has nowhere listed to stand, so the tour leaves it out", room);
		LogString(line);
	}

	return false;
}

// Starts the run's marine on the present view: stands him where it needs (in front of the wall, for a wall= run), works out which way he is to face, tells him, and begins settling. A view that goes outside the level ends the run.
static void StartThisView(STRATEGYBLOCK *marine);

// Puts him and the player in the next room of a tour and starts him looking round it. False if the tour's over, or it isn't a tour.
static bool MoveHimToTheNextRoom(STRATEGYBLOCK *marine)
{
	VECTORCH place;

	if (plan.rooms <= 1 || !NextPlaceOnTheTour(&place))
	{
		return false;
	}

	marine->DynPtr->Position = place;
	marine->DynPtr->PrevPosition = place;
	marine->containingModule = ModuleFromPosition(&place, (MODULE *)0);
	marinePlaceLastFrame = place;
	MoveThePlayerTo(place);
	InterlockedIncrement(&roomsReached);
	viewNow = 0;
	StartThisView(marine);
	return true;
}

// He can't stay where he is. A tour goes on to the next room, or finishes if that was the last, because whoever's watching wants the rest of it and the log has said what happened. Anything else ends there, with this reason.
static void HeCantStayHere(STRATEGYBLOCK *marine, const char *howItEnds)
{
	if (plan.rooms <= 1)
	{
		EndTheLevel(howItEnds, kHudsonExitMarineStuck);
	}
	else if (!MoveHimToTheNextRoom(marine))
	{
		marineStage = kMarineFinished;
		EndTheLevel("it finished", kHudsonExitFinished);
	}
}

// Which of the things TheMarine looks for has stopped being true, and where he last was, because a run that just says he's gone leaves nothing to go on.
static void SayWhyHeHasGone(LONG frame)
{
	STRATEGYBLOCK const *const found = FindSBWithName(marineName);
	char const *why = "his health is gone";

	if (!found)
	{
		why = "the game has nothing of that name any more";
	}
	else if (found->I_SBtype != I_BehaviourMarine)
	{
		why = "that name now belongs to something else";
	}
	else if (!found->DynPtr)
	{
		why = "he has no body";
	}
	else if (found->SBflags.please_destroy_me)
	{
		why = "the game has marked him to be removed";
	}

	char line[200] = { 0 };

	_snprintf(line, sizeof(line) - 1, "hudson: the marine went at frame %ld because %s. He was last at %d %d %d", frame, why, marinePlaceLastFrame.vx, marinePlaceLastFrame.vy, marinePlaceLastFrame.vz);
	LogString(line);
}

// See A FLARE at the top. Only a marine has flares, as with the key. It counts the flares in the world before and after, because that's the only way to know one really went.
static void ThrowFlareForThisHold()
{
	extern int NumberOfFlaresActive;
	int const before = NumberOfFlaresActive;

	if (AvP.PlayerType == I_Marine)
	{
		ThrowAFlare();
	}

	if (NumberOfFlaresActive > before)
	{
		flaresThrown++;
	}
}

// cloak= and plotfilm= at a hold's start (below, with the helpers they use)
static void Hudson_ShowWhatThisRunAsksFor(STRATEGYBLOCK *marine);

// Is all he's doing standing in places and looking round? A fight, a walk and a strategy want him behaving as any marine would, so they don't count.
static bool ThisRunOnlyLooksRound()
{
	return !plan.combatAlien && !plan.navModules && !plan.route[0] && !plan.strategy[0] && !plan.listStrategies;
}

// How many hundredths of a second one of the game's times comes to, for the log.
static int InHundredths(int time)
{
	return time / (ONE_FIXED / 100);
}

// He won't turn towards it, but whoever reads the log should know it was going on, and where.
static void SayIfTheSquadSuspectsAnything(const STRATEGYBLOCK *marine)
{
	int hisTime, squadTime;
	VECTORCH hisPoint, squadPoint;

	Marine_WhatHeAndHisSquadSuspect(marine, &hisTime, &hisPoint, &squadTime, &squadPoint);

	if (squadTime)
	{
		char line[160] = { 0 };

		_snprintf(line, sizeof(line) - 1, "hudson: the squad suspects something at %d %d %d, for another %d hundredths of a second. He's taking no notice", squadPoint.vx, squadPoint.vy, squadPoint.vz, InHundredths(squadTime));
		LogString(line);
	}
}

// Starts the run's marine on the present view: stands him where it needs (in front of the wall, for a wall= run), works out which way he is to face, tells him, and begins settling. A view that goes outside the level ends the run.
static void StartThisView(STRATEGYBLOCK *marine)
{
	if (plan.wall[0] || filmScreenIsTheWall)
	{
		if (!StandForThisView(marine))
		{
			EndTheLevel("a view's step along the wall goes outside the level", kHudsonExitNoSuchWall);
			return;
		}

		HudsonPlan_WallViewDirection(viewNow, wallTowardsX, wallTowardsZ, &wantedX, &wantedZ);

		char line[160] = { 0 };

		_snprintf(line, sizeof(line) - 1, "hudson: view %d looks %d degrees off straight at the wall, along %d %d, from %d along the wall", viewNow + 1, HudsonPlan_WallViewDegrees(viewNow), wantedX, wantedZ, HudsonPlan_WallViewStep(viewNow));
		LogString(line);
	}
	else
	{
		HudsonPlan_ViewDirection(viewNow, plan.views, &wantedX, &wantedZ);
	}

	VECTORCH const point = { marine->DynPtr->Position.vx + wantedX, marine->DynPtr->Position.vy, marine->DynPtr->Position.vz + wantedZ };

	if (ThisRunOnlyLooksRound())
	{
		Marine_TakesNoNoticeOfTheSquad(marine);
		SayIfTheSquadSuspectsAnything(marine);
	}

	Marine_GuardAndFace(marine, &point);
	marineStage = kMarineSettling;
	framesInThisStage = 0;
	framesSettled = 0;
	framesSettling = 0;
	settlingSince = Platform_TickCount();
	lastSettlingReportAt = settlingSince;
	toldToFaceFrom = marine->DynPtr->Position;
}

// plotfilm= with no wall=: he has settled where the level put him, and now goes in front of the level's film screen and settles again, facing it. It is done now and not when he is made because Area52's start
// moves (he was carried 7.4 m in the first 5 seconds of a run), and the friendly marines riding with it kept turning him away from where he was told to look. By now the ride has stopped, and the objects round
// him are awake and where they stay. He is put on the floor in front of the screen, found by looking straight down from the screen's middle height (a marine put down in the air stays there, and
// looking down from higher up found a beam over the screen, with the camera two and a half metres above its middle).
static void Hudson_GoInFrontOfTheFilmScreen(STRATEGYBLOCK *marine)
{
	static const int kAboveTheFloor = 110;   // millimetres: a body stands a little above it
	static const int kFurthestFloor = 4000;  // millimetres below the screen's middle

	VECTORCH where = marine->DynPtr->Position;

	if (!Hudson_StandInFrontOfTheFilmScreen(&where))
	{
		EndTheLevel("plotfilm= found no film screen to stand in front of: the log says why", kHudsonExitNoSuchWall);
		return;
	}

	VECTORCH const from = where;   // at the screen's middle height, two metres in front of it
	VECTORCH down = { 0, ONE_FIXED, 0 };
	MODULE const *const there = ModuleFromPosition(&where, (MODULE *)0);

	if (there && ModuleCurrVisArray && ModuleCurrVisArray[there->m_index])
	{
		FindPolygonInLineOfSight(&down, &where, 0, marine->SBdptr);   // 0: everything that is active
	}
	else
	{
		LOS_ObjectHitPtr = NULL;
	}

	if (!LOS_ObjectHitPtr || LOS_Lambda > kFurthestFloor)
	{
		LogString("hudson: plotfilm=: no floor was found within four metres under the place in front of the film screen (or that room is asleep), so he can't stand there");
		EndTheLevel("plotfilm= found no floor in front of the film screen", kHudsonExitNoSuchWall);
		return;
	}

	where.vy = from.vy + LOS_Lambda - kAboveTheFloor;

	marine->DynPtr->Position.vy = where.vy;
	marine->DynPtr->PrevPosition.vy = where.vy;
	StartThisView(marine);
}

// In a fight the player is only there because the game decides from where he is which rooms are up. He's standing right where the marine is, and something can't be hidden from a line of sight just by not being
// seen: the game's look along a line always counts the player's box. So he's made into nothing at all. He doesn't move or fall, he isn't something to bump into, and shots and looks pass through him. Acid doesn't
// go along a line, so he's told he can't die as well, or a stray splash would end the level.
static void MakeThePlayerAGhost()
{
	STRATEGYBLOCK *const block = Player->ObStrategyBlock;

	block->DynPtr->IsStatic = 1;
	block->DynPtr->DynamicsType = DYN_TYPE_NO_COLLISIONS;
	((PLAYER_STATUS *)block->SBdataptr)->IsImmortal = 1;
}

// He starts where the player does, because the level put the player on a floor, in a room, with space to stand. A rifle is what makes him a real marine in the game's eyes, and with nothing to aim at he never fires it.
static void MakeTheMarine(LONG frame)
{
	if (plan.combatAlien && AvP.Network != I_No_Network)
	{
		EndTheLevel("combat= is refused in a network game", kHudsonExitBadArguments);
		return;
	}

	VECTORCH place = Player->ObStrategyBlock->DynPtr->Position;

	if (plan.wall[0])
	{
		HudsonWallSpot spot;

		if (!ChooseTheWall(&spot))
		{
			EndTheLevel("the level hasn't the wall that was asked for", kHudsonExitNoSuchWall);
			return;
		}

		place.vx = spot.x;
		place.vy = spot.y;
		place.vz = spot.z;
		wallTowardsX = spot.towardsX;
		wallTowardsZ = spot.towardsZ;
		wallStandX = spot.x;
		wallStandZ = spot.z;
		MoveThePlayerTo(place);
	}
	else if (plan.navModules > 0)
	{
		// He starts in the middle of the room the level put the player in, standing on its floor, and not wherever the player happened to start.
		MODULE const *const room = Player->ObStrategyBlock->containingModule;
		int away = 0;

		if (room && room->m_aimodule && HudsonNav_MiddleOfRoom(room->m_aimodule->m_index, &place, &away))
		{
			MoveThePlayerTo(place);
		}
	}
	else if (plan.standAtSaid)
	{
		// standat=: where a watched alien is to find him. The place came from the command line, so it's only used if it's in one of the level's rooms.
		VECTORCH asked = { plan.standAtX, plan.standAtY, plan.standAtZ };

		if (!ModuleFromPosition(&asked, (MODULE *)0))
		{
			EndTheLevel("standat= isn't in any of this level's rooms", kHudsonExitBadArguments);
			return;
		}

		place = asked;
		MoveThePlayerTo(place);
	}

	if (plan.rooms > 1 && tourRooms.empty())
	{
		PlanTheTour();

		// Asked to start somewhere, he goes straight there
		VECTORCH first;

		if (tourNext == 0 && NextPlaceOnTheTour(&first))
		{
			place = first;
			MoveThePlayerTo(place);
		}
	}

	// A marine can't be made in no room at all. The game's own code for making one expects a room, and a tour has had its chance to find one by now.
	if (!ModuleFromPosition(&place, (MODULE *)0))
	{
		EndTheLevel("the level has put the player in no room, so there's nowhere to make the marine", kHudsonExitMarineGone);
		return;
	}

	HideFromCollisionsAndTheCamera(0);

	if (plan.combatAlien)
	{
		MakeThePlayerAGhost();
		thisPartOfTheFightStartedAt = Platform_TickCount();
	}

	// CreateMarineBot counts its weapons from 1, and 0 means a random one. The rifle is number 0 in the game's own list, so it's asked for as that plus 1. Without this, a run's marine could have any gun, and one run couldn't be compared with the next.
	STRATEGYBLOCK *const made = CreateMarineBot(&place, MNPCW_PulseRifle + 1);

	if (!made)
	{
		EndTheLevel("the marine couldn't be made", kHudsonExitMarineGone);
		return;
	}

	// Nothing in a run should kill him: he's only there to carry the camera, and a run with no marine has nothing to show
	made->SBDamageBlock.SB_H_flags.Indestructable = 1;

	memcpy(marineName, made->SBname, SB_NAME_LENGTH);
	HideFromCollisionsAndTheCamera(made);
	marinePlaceLastFrame = place;
	marineStage = kMarineSettling;
	InterlockedIncrement(&roomsReached);

	char line[120] = { 0 };

	_snprintf(line, sizeof(line) - 1, "hudson: the marine is made at frame %ld, at %d %d %d", frame, place.vx, place.vy, place.vz);
	LogString(line);

	StartThisView(made);
}

// What the game calls one of a run's words for how the world is drawn. The second is what to give back for "as it is".
static int GameLighting(int word, int asItIs)
{
	switch (word)
	{
		case kHudsonLightingGouraud:
			return kLightingGouraud;

		case kHudsonLightingPerPixel:
			return kLightingPerPixel;

		case kHudsonLightingNormals:
			return kLightingNormals;

		case kHudsonLightingRelief:
			return kLightingRelief;

		default:
			return asItIs;
	}
}

// Sets how the level is drawn for the present case of a comparison: its lighting, whether the relief height and tilt are flipped, and whether it has any depth.
static void DrawThisCase()
{
	HudsonCompareCase const &drawing = HudsonPlan_CompareCase(caseNow);

	ViewSwitches_AskLighting(GameLighting(drawing.lighting, LightingNow));
	ReliefHeightFlipped = drawing.heightFlipped;
	ReliefTiltFlipped = drawing.tiltFlipped;
	ReliefDepthNow = ReliefDepth_Clamped(drawing.noDepth ? 0.0f : kReliefDepthAtStart);
}

// A STRATEGY. strategies=list writes them all to the log, and strategy= shows one working. He goes and stands in front of
// it, looks at it, and holds still for long enough to see how it was. Then the game's own RequestState asks it to go on,
// which is what a switch does, and he watches for strategyseconds=. The log says how it was, each change, and how it ended.
// strategyagain= asks it a second time, as a second press of the switch would: once the first place of waterwatch= holds strategyagainwater= mm of water by a
// measure made after the first ask, or at the latest strategyagain= seconds after it; strategyseconds= then counts from that second ask. waterwatch= writes the
// water at its places each time the developer's measure reads the card (WatchTheWater, below).
// strategylook= stands him in front of something else, so that he can watch a door while the switch that opens it is asked.
// Every strategy whose state changes goes in the log, not only the one asked, because one request can set off a whole chain.
// This takes over from the views, and it goes by the clock, because frames go by too fast to see anything in.
// Nothing else in the world is stopped for this: a door, a switch and a lift all run as they always do.
enum StrategyStage
{
	kStrategyNotStarted,
	kStrategySettling,
	kStrategyBefore,
	kStrategyWatching,
	kStrategyOnlyListed
};

static const DWORD kStrategyMillisecondsBefore = 3000;   // long enough for someone to see how it was

// Which step the strategy watch is at.
static StrategyStage strategyStage = kStrategyNotStarted;
// When the present step began, by the tick clock.
static DWORD strategyStageStarted = 0;

// WHILE HE SETTLES in front of a strategy: what the two tests (standing still, facing it) saw since the last line, so a run in which he never settles says which one failed
static const DWORD kMillisecondsBetweenSettlingLines = 5000;
static DWORD settlingToldAt = 0;
static VECTORCH settlingLargestStep = { 0, 0, 0 };   // the largest way he went from one frame to the next, each axis by itself, as the test compares them
static int settlingFrames = 0;
static int settlingFramesMoving = 0;
static int settlingFramesNotFacing = 0;

static void SettlingStartsAgain(DWORD now)
{
	settlingToldAt = now;
	settlingLargestStep.vx = settlingLargestStep.vy = settlingLargestStep.vz = 0;
	settlingFrames = settlingFramesMoving = settlingFramesNotFacing = 0;
}

// Counts one frame of settling and, every few seconds, writes the line. It only reads: the tests and their limits are where he settles
static void TellTheSettling(VECTORCH const &place, VECTORCH const &placeLastFrame, bool stoodStill, bool facing, LONG frame, DWORD now)
{
	int const stepX = abs(place.vx - placeLastFrame.vx);
	int const stepY = abs(place.vy - placeLastFrame.vy);
	int const stepZ = abs(place.vz - placeLastFrame.vz);

	settlingLargestStep.vx = stepX > settlingLargestStep.vx ? stepX : settlingLargestStep.vx;
	settlingLargestStep.vy = stepY > settlingLargestStep.vy ? stepY : settlingLargestStep.vy;
	settlingLargestStep.vz = stepZ > settlingLargestStep.vz ? stepZ : settlingLargestStep.vz;
	settlingFrames++;
	settlingFramesMoving += stoodStill ? 0 : 1;
	settlingFramesNotFacing += facing ? 0 : 1;

	if (now - settlingToldAt < kMillisecondsBetweenSettlingLines)
	{
		return;
	}

	char line[320] = { 0 };
	_snprintf(line, sizeof(line) - 1, "hudson strategy: settling, frame %ld: he is at %d %d %d, %s; in the last %d frames: %d moved him more than %d mm (the largest step of one frame: x %d, y %d, z %d mm), %d not facing it",
		frame, place.vx, place.vy, place.vz, facing ? "facing it" : "NOT facing it", settlingFrames, settlingFramesMoving, kStillIsWithin,
		settlingLargestStep.vx, settlingLargestStep.vy, settlingLargestStep.vz, settlingFramesNotFacing);
	LogString(line);
	SettlingStartsAgain(now);
}

// How the strategy was before it was asked to go on, in words, for the log.
static std::string strategyStateBefore;
// How the strategy was the last time anyone looked, so that a change can be seen.
static std::string strategyStateLast;
// True once the picture of the strategy before it was asked is taken.
static bool strategyPictureBeforeTaken = false;
// True once the picture of the strategy after it changed is taken.
static bool strategyPictureAfterTaken = false;
// True once the strategy that was asked for changed its state.
static bool strategyChanged = false;
// True once what strategylook= stands him in front of changed its state.
static bool strategyLookChanged = false;
static std::map<const STRATEGYBLOCK *, std::string> strategyStatesNow;   // how each one was, the last time anyone looked
static std::map<std::string, std::string> strategiesThatChanged;         // its name, and how it ended up
static bool strategyAskedAgain = false;        // true once strategyagain= has asked it the second time
static DWORD strategyAskedAgainAt = 0;         // when that was, by the tick clock
static std::string strategyStateAtSecondAsk;   // how it was then
static bool strategyAgainChanged = false;      // true once its state changed after the second ask
static long long waterMeasureSaid = 0;         // the last of the developer's measures whose water waterwatch= wrote (0: none yet)
static long long waterMeasureAtFirstAsk = 0;   // the last one written before the first ask: strategyagainwater= waits on a later one
static double waterFirstDeepest = -1.0;        // the deepest water at waterwatch='s first place by the last measure written, mm (below 0: not measured)
static LONG waterSoonFrom = -1;                // watersoon=: the frame of the last ask (below 0: none yet)
static bool strategyAgainDue = false;          // true once strategyagain='s moment has come (the water or the clock): its shots at 0 s are taken before it is asked
static bool strategyAgainDueDeep = false;      // and whether the water made it due (false: the clock)

// THE SHOTS (shotplaces=, shotsfirst=, shotsagain=: hudson_plan.h): a set of pictures at each moment listed, from each place in turn. One step a frame: he is stood
// at the place facing its point, given time to face it (the camera is his eye: Hudson_PointTheCamera), the normal picture is taken, then the colour test view is put
// on for the next picture and taken off again, and the next place; after the last he goes back to where the strategy stood him. Nothing else in the world waits:
// the door, the water and the clock run on, so each picture's line says when it was taken
enum ShotStep { kShotNone, kShotMove, kShotSettle, kShotColour, kShotColourOff, kShotBack };

static int const kShotFramesToFace = 8;      // frames he stands facing the point before the picture (the view follows the turn a frame late)
static int const kShotMostFramesToFace = 90;  // and the most he is given to face it: the picture is taken then, facing or not, and the line says so
static ShotStep shotStep = kShotNone;
static int shotPlaceNow = 0, shotFramesInStep = 0, shotSet = 0;
static bool shotSetAgain = false, shotFacing = false, shotColourWas = false;
static bool shotFirstTaken[kHudsonMostShots] = { false }, shotAgainTaken[kHudsonMostShots] = { false };
static VECTORCH shotBackPlace = { 0, 0, 0 };   // where the strategy stood him, and the way he faced: he goes back there after a set
static int shotBackX = 0, shotBackZ = 0;

// Stands him at place, facing looksAt (only its x and z: he turns, he does not tip), the way the strategy stands him
static void ShotStand(STRATEGYBLOCK *marine, VECTORCH place, VECTORCH looksAt)
{
	marine->DynPtr->Position = place;
	marine->DynPtr->PrevPosition = place;
	marine->containingModule = ModuleFromPosition(&place, (MODULE *)0);
	marinePlaceLastFrame = place;
	MoveThePlayerTo(place);
	wantedX = looksAt.vx - place.vx;
	wantedZ = looksAt.vz - place.vz;
	looksAt.vy = place.vy;
	Marine_GuardAndFace(marine, &looksAt);
}

// The shots' step for this frame; true while a set is being taken (the watch then does nothing else this frame). sinceFirst, sinceAgain: milliseconds after each ask
static bool TakeTheShots(STRATEGYBLOCK *marine, LONG frame, DWORD sinceFirst, DWORD sinceAgain)
{
	if (plan.shotPlaces < 1 || !marine)
	{
		return false;
	}

	if (shotStep == kShotNone)
	{
		// the next set due: one after the first ask, then one after the second (0 s: its moment has come and it is not asked yet)
		int set = -1;
		bool again = false;

		for (int i = 0; i < plan.shotsFirst && set < 0; i++)
		{
			set = !shotFirstTaken[i] && sinceFirst >= (DWORD)plan.shotFirstSeconds[i] * 1000 ? i : -1;
		}

		for (int i = 0; i < plan.shotsAgain && set < 0; i++)
		{
			bool const due = plan.shotAgainSeconds[i] == 0 ? (strategyAgainDue && !strategyAskedAgain) : (strategyAskedAgain && sinceAgain >= (DWORD)plan.shotAgainSeconds[i] * 1000);

			set = !shotAgainTaken[i] && due ? i : -1;
			again = set >= 0;
		}

		if (set < 0)
		{
			return false;
		}

		shotSet = set;
		shotSetAgain = again;
		shotPlaceNow = 0;
		shotBackPlace = marine->DynPtr->Position;
		shotBackX = wantedX;
		shotBackZ = wantedZ;
		shotColourWas = AvPxSnowAlphaTest_On();
		shotStep = kShotMove;
	}

	int const seconds = shotSetAgain ? plan.shotAgainSeconds[shotSet] : plan.shotFirstSeconds[shotSet];
	int const *const at = plan.shotPlace[shotPlaceNow < plan.shotPlaces ? shotPlaceNow : 0];   // (past the last place only on the way back, where it is not read)
	char name[48] = { 0 };

	_snprintf(name, sizeof(name) - 1, "shot-%s-%ds-place%d-%s.png", shotSetAgain ? "again" : "first", seconds, shotPlaceNow + 1, shotStep == kShotColour ? "colour" : "normal");

	switch (shotStep)
	{
		case kShotMove:
		{
			VECTORCH const place = { at[0], at[1], at[2] }, looksAt = { at[3], at[4], at[5] };

			ShotStand(marine, place, looksAt);
			shotFramesInStep = 0;
			shotStep = kShotSettle;
			return true;
		}

		case kShotSettle:
		{
			shotFramesInStep++;
			shotFacing = HudsonPlan_IsFacing(marine->DynPtr->OrientMat.mat31, marine->DynPtr->OrientMat.mat33, wantedX, wantedZ);

			if ((shotFacing && shotFramesInStep >= kShotFramesToFace) || shotFramesInStep >= kShotMostFramesToFace)
			{
				break;
			}

			return true;
		}

		case kShotColour:
		{
			// the colour view on for this frame and the next; the picture is asked on the second, so the frame it is taken from is drawn in it whole
			AvPxSnowAlphaTest_On() = true;

			if (++shotFramesInStep < 2)
			{
				return true;
			}

			break;
		}

		case kShotColourOff:
			AvPxSnowAlphaTest_On() = shotColourWas;
			shotPlaceNow++;
			shotStep = shotPlaceNow < plan.shotPlaces ? kShotMove : kShotBack;
			return true;

		case kShotBack:
		{
			VECTORCH const looksAt = { shotBackPlace.vx + shotBackX, shotBackPlace.vy, shotBackPlace.vz + shotBackZ };

			ShotStand(marine, shotBackPlace, looksAt);
			(shotSetAgain ? shotAgainTaken : shotFirstTaken)[shotSet] = true;
			shotStep = kShotNone;
			return true;
		}

		default:
			shotStep = kShotNone;
			return false;
	}

	// the picture of this place, normal or in the colour view, asked for: taken once this frame is drawn (Hudson_TakePictureIfDue), and said with when
	char line[220] = { 0 };
	_snprintf(line, sizeof(line) - 1, "hudson shot: %s at frame %ld, %lu.%03lu s after the first ask%s, at %d %d %d looking at %d %d %d%s", name, frame, sinceFirst / 1000, sinceFirst % 1000,
		strategyAskedAgain ? (", " + std::to_string(sinceAgain / 1000) + "." + std::to_string(sinceAgain % 1000 / 100) + " s after the second").c_str() : "", at[0], at[1], at[2], at[3], at[4], at[5],
		shotFacing ? "" : " (not yet facing it: the most frames given)");
	LogString(line);
	memcpy(shotPictureName, name, sizeof(shotPictureName));
	pictureIsDue = true;
	shotFramesInStep = 0;
	shotStep = shotStep == kShotSettle ? kShotColour : kShotColourOff;
	return true;
}

// THE WATER AT THE PLACES OF waterwatch= (hudson_plan.h). Each time the developer's measure has read the card again (avpx_data.h AvPxSnowCard_MeasuredWaterAt:
// every 300 frames of a run made with -rendersnowprobe=; nothing more is read off the card for this), one line for each place: its cell, the water of each sheet
// with a ground there and the deepest, with the seconds since the first ask (or "before the ask") and the frame. The first place's deepest is kept for strategyagainwater=
static void WatchTheWater(bool asked, DWORD sinceAsk, LONG frame)
{
	AvPxFlowWaterAt found;
	long long measure = 0, steps = 0;

	if (plan.waterWatches < 1)
	{
		return;
	}

	AvPxSnowCard_MeasuredWaterAt((double)plan.waterWatchX[0], (double)plan.waterWatchZ[0], &found, &measure, &steps);

	if (measure == 0 || measure == waterMeasureSaid)
	{
		return;
	}

	waterMeasureSaid = measure;

	for (int i = 0; i < plan.waterWatches; i++)
	{
		bool const onTheMap = AvPxSnowCard_MeasuredWaterAt((double)plan.waterWatchX[i], (double)plan.waterWatchZ[i], &found, &measure, &steps);
		char line[160] = { 0 };

		if (asked)
		{
			_snprintf(line, sizeof(line) - 1, "hudson water: after %lu.%03lu seconds, frame %ld (measure %lld, card step %lld): at %d %d", sinceAsk / 1000, sinceAsk % 1000, frame, measure, steps, plan.waterWatchX[i], plan.waterWatchZ[i]);
		}
		else
		{
			_snprintf(line, sizeof(line) - 1, "hudson water: before the ask, frame %ld (measure %lld, card step %lld): at %d %d", frame, measure, steps, plan.waterWatchX[i], plan.waterWatchZ[i]);
		}

		std::string said = line;

		if (!onTheMap)
		{
			said += ": off the water's map";
		}
		else
		{
			_snprintf(line, sizeof(line) - 1, " (cell %d %d):", found.cellX, found.cellZ);
			said += line;

			for (int g = 0; g < found.grounds; g++)
			{
				_snprintf(line, sizeof(line) - 1, "%s sheet %d %.1f mm", g == 0 ? "" : ",", found.sheetOf[g], found.mm[g]);
				said += line;
			}

			_snprintf(line, sizeof(line) - 1, "%s the deepest %.1f mm", found.grounds == 0 ? " no ground on any sheet;" : ";", found.deepest);
			said += line;
		}

		LogString(said);

		if (i == 0)
		{
			waterFirstDeepest = onTheMap ? found.deepest : -1.0;
		}
	}
}

// Looks at every strategy whose state can be read. It writes down the ones that are new, and says which have changed.
static void WatchEveryStrategy(DWORD watched, bool saying)
{
	for (int i = 0; i < NumActiveStBlocks; i++)
	{
		STRATEGYBLOCK const *const block = ActiveStBlockList[i];

		if (!block)
		{
			continue;
		}

		std::string const state = HudsonStrategies_State(block);
		const auto known = strategyStatesNow.find(block);

		if (known == strategyStatesNow.end())
		{
			strategyStatesNow[block] = state;
		}
		else if (known->second != state)
		{
			known->second = state;

			if (saying)
			{
				char line[60] = { 0 };
				_snprintf(line, sizeof(line) - 1, "hudson strategy: after %lu.%03lu seconds: ", watched / 1000, watched % 1000);
				LogString(line + HudsonStrategies_Title(block) + " is " + state);
				strategiesThatChanged[HudsonStrategies_Title(block)] = state;
			}
		}
	}
}

// Gives back true if this has dealt with the frame, and false if the marine should carry on with his views.
static bool WatchTheStrategy(LONG frame)
{
	if (strategyStage == kStrategyOnlyListed)
	{
		return false;
	}

	STRATEGYBLOCK *const marine = TheMarine();

	if (!marine)
	{
		EndTheLevel("the marine has gone", kHudsonExitMarineGone);
		return true;
	}

	if (AvP.Network != I_No_Network)
	{
		EndTheLevel("strategies aren't looked at or asked in a network game", kHudsonExitNetworkGame);
		return true;
	}

	if (strategyStage == kStrategyNotStarted)
	{
		if (plan.listStrategies)
		{
			HudsonStrategies_ListAll();
		}

		if (!plan.strategy[0])
		{
			strategyStage = kStrategyOnlyListed;
			return false;
		}

		STRATEGYBLOCK const *const asked = HudsonStrategies_Find(plan.strategy);
		STRATEGYBLOCK const *const wanted = plan.strategyLook[0] ? HudsonStrategies_Find(plan.strategyLook) : asked;
		VECTORCH place = { 0, 0, 0 }, looksAt = { 0, 0, 0 };

		if (!asked || !wanted)
		{
			EndTheLevel(asked ? "strategylook= asked for one this level hasn't" : "strategy= asked for one this level hasn't", kHudsonExitNoSuchStrategy);
			return true;
		}

		if (!HudsonStrategies_WhereToStand(wanted, &place, &looksAt))
		{
			LogString("hudson strategy: nowhere to stand to see " + HudsonStrategies_Title(wanted));
			EndTheLevel("there's nowhere to stand to see that strategy", kHudsonExitNoSuchStrategy);
			return true;
		}

		marine->DynPtr->Position = place;
		marine->DynPtr->PrevPosition = place;
		marine->containingModule = ModuleFromPosition(&place, (MODULE *)0);
		marinePlaceLastFrame = place;
		MoveThePlayerTo(place);

		wantedX = looksAt.vx - place.vx;
		wantedZ = looksAt.vz - place.vz;
		looksAt.vy = place.vy;
		Marine_GuardAndFace(marine, &looksAt);

		char line[200] = { 0 };
		_snprintf(line, sizeof(line) - 1, " is at %d %d %d. He stands at %d %d %d", looksAt.vx, looksAt.vy, looksAt.vz, place.vx, place.vy, place.vz);
		LogString("hudson strategy: going to " + HudsonStrategies_Title(wanted) + line);

		strategyStage = kStrategySettling;
		SettlingStartsAgain(Platform_Milliseconds());
		framesSettled = 0;
		framesInThisStage = 0;
		return true;
	}

	STRATEGYBLOCK *const target = HudsonStrategies_Find(plan.strategy);

	if (!target)
	{
		EndTheLevel("the strategy has gone from the level", kHudsonExitNoSuchStrategy);
		return true;
	}

	VECTORCH const place = marine->DynPtr->Position;
	DWORD const now = Platform_Milliseconds();

	WatchTheWater(strategyStage == kStrategyWatching, now - strategyStageStarted, frame);

	// WATERSOON= (hudson_plan.h): after each ask, the developer's measure is asked here every so many frames, at waterwatch='s first place, and its water written at once
	if (strategyStage == kStrategyWatching && plan.waterSoonEvery > 0 && waterSoonFrom >= 0 && frame > waterSoonFrom && frame - waterSoonFrom <= (LONG)plan.waterSoonFrames
		&& (frame - waterSoonFrom) % (LONG)plan.waterSoonEvery == 0)
	{
		char line[100] = { 0 };
		_snprintf(line, sizeof(line) - 1, "hudson water: the measure asked at frame %ld, %ld frames after the ask", frame, frame - waterSoonFrom);
		LogString(line);
		AvPxSnowCard_TellWaterFlow(true, (double)plan.waterWatchX[0], (double)plan.waterWatchZ[0]);
		WatchTheWater(true, now - strategyStageStarted, frame);
	}

	if (strategyStage == kStrategySettling)
	{
		bool const stoodStill = abs(place.vx - marinePlaceLastFrame.vx) <= kStillIsWithin && abs(place.vy - marinePlaceLastFrame.vy) <= kStillIsWithin && abs(place.vz - marinePlaceLastFrame.vz) <= kStillIsWithin;
		bool const facing = HudsonPlan_IsFacing(marine->DynPtr->OrientMat.mat31, marine->DynPtr->OrientMat.mat33, wantedX, wantedZ);

		TellTheSettling(place, marinePlaceLastFrame, stoodStill, facing, frame, now);
		marinePlaceLastFrame = place;
		framesInThisStage++;
		framesSettled = (stoodStill && facing) ? framesSettled + 1 : 0;

		if (framesSettled >= kFramesToSettle)
		{
			SayWhereHeIs("he's in front of the strategy", frame, marine);
			strategyStage = kStrategyBefore;
			strategyStageStarted = now;
		}
		else if (framesInThisStage > kMostFramesToSettle)
		{
			SayWhereHeIs("he won't settle in front of the strategy", frame, marine);
			EndTheLevel("he never settled facing the strategy", kHudsonExitMarineStuck);
		}

		return true;
	}

	if (strategyStage == kStrategyBefore)
	{
		if (plan.pictures && !strategyPictureBeforeTaken && now - strategyStageStarted >= kStrategyMillisecondsBefore / 2)
		{
			strategyPictureBeforeTaken = true;
			viewNow = 0;
			pictureIsDue = true;
			return true;
		}

		if (now - strategyStageStarted < kStrategyMillisecondsBefore)
		{
			return true;
		}

		strategyStateBefore = strategyStateLast = HudsonStrategies_State(target);
		LogString("hudson strategy: before: " + HudsonStrategies_Title(target) + " is " + strategyStateBefore);

		// watersoon= asks the measure once before the first ask too: what stood there, and what ran, before anything was touched
		if (plan.waterSoonEvery > 0)
		{
			AvPxSnowCard_TellWaterFlow(true, (double)plan.waterWatchX[0], (double)plan.waterWatchZ[0]);
			WatchTheWater(false, 0, frame);
		}

		char line[80] = { 0 };
		_snprintf(line, sizeof(line) - 1, "hudson strategy: asking it to go on at frame %ld", frame);
		LogString(line);

		WatchEveryStrategy(0, false);
		RequestState(target, 1, 0);

		waterMeasureAtFirstAsk = waterMeasureSaid;
		waterSoonFrom = frame;
		strategyStage = kStrategyWatching;
		strategyStageStarted = now;
		return true;
	}

	DWORD const watched = now - strategyStageStarted;
	std::string const state = HudsonStrategies_State(target);

	WatchEveryStrategy(watched, true);

	if (state != strategyStateLast)
	{
		strategyStateLast = state;
		strategyChanged = true;
	}

	STRATEGYBLOCK const *const lookedAt = plan.strategyLook[0] ? HudsonStrategies_Find(plan.strategyLook) : target;

	if (lookedAt && strategiesThatChanged.count(HudsonStrategies_Title(lookedAt)))
	{
		strategyLookChanged = true;
	}

	// THE SHOTS (shotplaces=, shotsfirst=, shotsagain=): while a set is being taken, nothing else of the watch is done this frame
	if (TakeTheShots(marine, frame, watched, strategyAskedAgain ? now - strategyAskedAgainAt : 0))
	{
		return true;
	}

	// THE SECOND ASK (strategyagain=): the same request as the first, once the first place of waterwatch= holds strategyagainwater= mm by a measure made after the
	// first ask, or at the latest strategyagain= seconds after it. Until then the watch goes on and never ends. Its moment is kept once it has come, so a set of
	// shots at 0 s (shotsagain=) is taken then, before it is asked (TakeTheShots, above, from the next frame)
	if (plan.strategyAgainSeconds > 0 && !strategyAskedAgain)
	{
		bool const deep = plan.strategyAgainWaterMm > 0 && waterMeasureSaid > waterMeasureAtFirstAsk && waterFirstDeepest >= (double)plan.strategyAgainWaterMm;

		if (!strategyAgainDue && !deep && watched < (DWORD)plan.strategyAgainSeconds * 1000)
		{
			return true;
		}

		if (!strategyAgainDue)
		{
			strategyAgainDue = true;
			strategyAgainDueDeep = deep;
		}

		for (int i = 0; i < plan.shotsAgain; i++)
		{
			if (plan.shotAgainSeconds[i] == 0 && !shotAgainTaken[i])
			{
				return true;
			}
		}

		char line[200] = { 0 };

		if (strategyAgainDueDeep)
		{
			_snprintf(line, sizeof(line) - 1, "hudson strategy: asking it again at frame %ld, after %lu.%03lu seconds: the water at %d %d holds %.1f mm by measure %lld, at least the %d asked",
				frame, watched / 1000, watched % 1000, plan.waterWatchX[0], plan.waterWatchZ[0], waterFirstDeepest, waterMeasureSaid, plan.strategyAgainWaterMm);
		}
		else
		{
			_snprintf(line, sizeof(line) - 1, "hudson strategy: asking it again at frame %ld, after %lu.%03lu seconds: the latest strategyagain= allows%s", frame, watched / 1000, watched % 1000,
				plan.strategyAgainWaterMm > 0 ? (waterFirstDeepest < 0.0 ? ", the water never measured at waterwatch='s first place" : ", the water short of strategyagainwater=") : "");
		}

		LogString(line);
		LogString("hudson strategy: before the second ask: " + HudsonStrategies_Title(target) + " is " + state);

		strategyStateAtSecondAsk = state;
		RequestState(target, 1, 0);
		strategyAskedAgain = true;
		strategyAskedAgainAt = now;
		waterSoonFrom = frame;
		return true;
	}

	if (strategyAskedAgain && state != strategyStateAtSecondAsk)
	{
		strategyAgainChanged = true;
	}

	// (with a second ask, strategyseconds= counts from it)
	DWORD const sinceTheLastAsk = strategyAskedAgain ? now - strategyAskedAgainAt : watched;
	DWORD const toWatch = (DWORD)plan.strategySeconds * 1000;

	if (plan.pictures && !strategyPictureAfterTaken && sinceTheLastAsk >= toWatch * 3 / 4)
	{
		strategyPictureAfterTaken = true;
		viewNow = 1;
		pictureIsDue = true;
		return true;
	}

	if (sinceTheLastAsk < toWatch)
	{
		return true;
	}

	LogString("hudson strategy: after: " + HudsonStrategies_Title(target) + " is " + state + ". Its state changed: " + (strategyChanged ? "yes" : "no"));

	if (strategyAskedAgain)
	{
		LogString(std::string("hudson strategy: after the second ask, its state changed: ") + (strategyAgainChanged ? "yes" : "no"));
	}

	if (lookedAt && lookedAt != target)
	{
		LogString("hudson strategy: after: " + HudsonStrategies_Title(lookedAt) + ", which he was looking at, is " + HudsonStrategies_State(lookedAt) + ". Its state changed: " + (strategyLookChanged ? "yes" : "no"));
	}

	{
		char line[80] = { 0 };
		_snprintf(line, sizeof(line) - 1, "hudson strategy: %d strategies changed in all:", (int)strategiesThatChanged.size());
		LogString(line);

		for (std::map<std::string, std::string>::const_iterator changed = strategiesThatChanged.begin(); changed != strategiesThatChanged.end(); ++changed)
		{
			LogString("hudson strategy:   " + changed->first + " ended up " + changed->second);
		}
	}
	InterlockedIncrement(&viewsDone);
	marineStage = kMarineFinished;

	if (strategyAskedAgain && !strategyAgainChanged)
	{
		EndTheLevel("the strategy was asked again and its state never changed", kHudsonExitStrategyDidNothing);
	}
	else if (strategyChanged && strategyLookChanged)
	{
		EndTheLevel("it finished", kHudsonExitFinished);
	}
	else
	{
		EndTheLevel(strategyChanged ? "the strategy was asked to go on, and what he was looking at never changed" : "the strategy was asked to go on and its state never changed", kHudsonExitStrategyDidNothing);
	}

	return true;
}

// The game decides which rooms to draw, and who's near enough to run, from where the player is. So the player goes where he goes, or he'd walk out of what's drawn and stop being a body with a place in
// the world. Moving the player makes the game work out all of that, so it's done only when he's got far enough from the last time, or into another room.
static void KeepThePlayerWithHim(const STRATEGYBLOCK *marine)
{
	VECTORCH const place = marine->DynPtr->Position;

	if (marine->containingModule != Player->ObStrategyBlock->containingModule || abs(place.vx - playerFollowedTo.vx) + abs(place.vy - playerFollowedTo.vy) + abs(place.vz - playerFollowedTo.vz) > kPlayerFollowsEvery)
	{
		MoveThePlayerTo(place);
		playerFollowedTo = place;
	}
}

// Falling, burning and the like go through this. It isn't enough by itself: a model made of parts takes a blow on the part that was hit, and his health is then taken down by what that part lost, so each part has to be
// told as well. A part that can't be hurt can't come off either. Parts can be made new at any time, so this is done every frame.
static void MakeEveryPartUnbreakable(SECTION_DATA *part)
{
	part->current_damage.SB_H_flags.Indestructable = 1;

	for (SECTION_DATA *child = part->First_Child; child; child = child->Next_Sibling)
	{
		MakeEveryPartUnbreakable(child);
	}
}

// Somewhere in front of him, in sight of him, in a room the game has up just now, because what isn't up can't stop a look along a line. It tries straight ahead first, then round him, nearer each time.
static bool FindWhereTheAlienGoes(const STRATEGYBLOCK *marine, VECTORCH *spot)
{
	VECTORCH const standing = marine->DynPtr->Position;
	VECTORCH lookFrom = standing;

	lookFrom.vy -= kChestHeight;   // in the game's numbers, up is smaller

	for (size_t d = 0; d < sizeof(kAlienDistances) / sizeof(kAlienDistances[0]); d++)
	{
		for (int i = 0; i < kWaysToTryForTheAlien; i++)
		{
			int x = 0, z = 0;

			HudsonPlan_ViewDirection(i, kWaysToTryForTheAlien, &x, &z);

			VECTORCH way = { x, 0, z };

			Normalise(&way);

			VECTORCH place = { standing.vx + MUL_FIXED(way.vx, kAlienDistances[d]), standing.vy, standing.vz + MUL_FIXED(way.vz, kAlienDistances[d]) };
			MODULE const *const room = ModuleFromPosition(&place, marine->containingModule);

			if (!room || !ModuleCurrVisArray[room->m_index])
			{
				continue;
			}

			FindPolygonInLineOfSight(&way, &lookFrom, 0, marine->SBdptr);

			if (LOS_Lambda >= kAlienDistances[d] + kRoomBehindTheAlien)
			{
				*spot = place;
				return true;
			}
		}
	}

	return false;
}

// CreateAlienBot doesn't say who it made, and the only one standing exactly there, before anything has moved, is the one it just made.
static STRATEGYBLOCK *TheAlienJustMadeAt(const VECTORCH &spot)
{
	for (int i = 0; i < NumActiveStBlocks; i++)
	{
		STRATEGYBLOCK *const block = ActiveStBlockList[i];

		if (block->I_SBtype == I_BehaviourAlien && block->DynPtr && block->DynPtr->Position.vx == spot.vx && block->DynPtr->Position.vy == spot.vy && block->DynPtr->Position.vz == spot.vz)
		{
			return block;
		}
	}

	return 0;
}

// Asks for a picture of the fight, named after the alien's number and what it shows. Nothing is asked when the run takes no pictures.
static void AskForAFightPicture(const char *what)
{
	if (plan.pictures)
	{
		_snprintf(fightPictureName, sizeof(fightPictureName) - 1, "alien%d-%s", aliensMade, what);
		pictureIsDue = true;
	}
}

// WATCHING AN ALIEN (watch=alien). A fight he doesn't take part in: the alien is made, often at alienat=, he stands at standat=, holds his fire with
// holdfire=yes, and the camera follows the alien from one side, so that a film shows the way it takes to him: along the floor, or up a wall and across
// a ceiling. With watchfrom=eyes the camera is his own eyes, turned towards the alien. Once a second the log says where it is and what it's doing. The run ends a few seconds after its first blow lands on him, so that the film
// shows it reaching him, or when frames= runs out. Only the game's thread writes these. The counts the result line reads are LONGs, set whole.
static const int kAlienStartsAboveTheFloor = 300;   // alienat= is a place on a floor, and an alien made inside a floor can fall through it
static const int kWatchMostInAFrame = 2000;         // further than this in one frame is the game putting it somewhere, not a step, so it isn't counted
static const int kMostlyThisWay = 46341;            // the cosine of 45 degrees, as a fraction of ONE_FIXED: closer than that to straight down or up


// The game's own names for what an alien is doing, in the order of ALIEN_BHSTATE in bh_alien.h
static const char *AlienStateWord(int state)
{
	static const char *const words[] = { "Wait", "Approach", "Hunt", "Wander", "Retreat", "Attack", "Avoidance", "Dying", "Pounce", "Jump", "Dormant", "Awakening", "Taunting" };

	static_assert(sizeof(words) / sizeof(words[0]) == ABS_Taunting + 1, "a word for each of the alien's states in bh_alien.h, in its order");

	return (state >= 0 && state <= (int)ABS_Taunting) ? words[state] : "not one of its states";
}

// Which of an alien's own kinds of animation it's playing, by the names in sequences.h. Its gravity can say it's on a wall while its animation is still a run:
// someone watching a film saw one that was "not crawling", and this is what tells the two apart.
static const char *AlienAnimationWord(int sequenceType)
{
	switch (sequenceType)
	{
		case HMSQT_AlienRun: return "run";
		case HMSQT_AlienCrawl: return "crawl";
		case HMSQT_AlienStand: return "stand";
		case HMSQT_AlienCrouch: return "crouch";
		default: return "another";
	}
}

// How far above whatever is straight below it the alien is, in mm, or -1 if no part of the level is below it within reach. On a floor that's about 0; on a
// wall, how high up the wall it is; on a ceiling, about the room's height. Its gravity alone can't say that: an alien at a wall's foot counts as on the wall.
static int HeightAboveWhatsBelow(const STRATEGYBLOCK *alien)
{
	VECTORCH down = { 0, ONE_FIXED, 0 };   // in the game's numbers, down is bigger y
	VECTORCH from = alien->DynPtr->Position;

	FindPolygonInLineOfSight(&down, &from, 0, alien->SBdptr);

	return (LOS_ObjectHitPtr && LOS_ObjectHitPtr->ObMyModule) ? LOS_Lambda : -1;
}

// What it's on. On standard gravity it's on a floor, or falling. On surface gravity, its gravity points into what it's holding on to: down, in the game's
// numbers bigger y, for a floor; up for a ceiling; anything in between for a wall. It's worked out from the gravity, not from the level's polygons, so a
// slope counts as whichever it's nearer to, and the metres can differ a little from a count made from the level.
static WatchSurface SurfaceItsOn(const DYNAMICSBLOCK *body)
{
	if (body->UseStandardGravity)
	{
		return kWatchFloor;
	}

	if (body->GravityDirection.vy > kMostlyThisWay)
	{
		return kWatchFloor;
	}

	if (body->GravityDirection.vy < -kMostlyThisWay)
	{
		return kWatchCeiling;
	}

	return kWatchWall;
}

// Called as the alien is made. The time of day and the computer's tick count are both written, so that these lines can be lined up with any others in the log.
static void WatchTheAlienStarts(const STRATEGYBLOCK *marine, const STRATEGYBLOCK *alien, LONG frame)
{
	PlatformLocalTime now;

	Platform_LocalTime(&now);
	watchStartedAt = Platform_TickCount();
	watchFirstBlowAt = 0;
	watchSecondsLogged = 0;
	memcpy(watchAlienName, alien->SBname, sizeof(watchAlienName));
	watchAlienNamed = true;
	watchHasLastPlace = false;
	InterlockedExchange(&watchMillimetres[kWatchFloor], 0);
	InterlockedExchange(&watchMillimetres[kWatchWall], 0);
	InterlockedExchange(&watchMillimetres[kWatchCeiling], 0);
	InterlockedExchange(&watchReachedMilliseconds, -1);

	// A way that's planned for the alien may need his room to be one the alien's can see, or the alien moves as it always has. Said here, so that a film
	// of it moving as it always has can't be taken for a test of anything else.
	MODULE *const hisRoom = marine->containingModule;
	MODULE *const itsRoom = alien->containingModule;
	bool const sameRoom = hisRoom && hisRoom == itsRoom;
	bool const hisSeesIts = hisRoom && itsRoom && IsModuleVisibleFromModule(hisRoom, itsRoom);
	bool const itsSeesHis = hisRoom && itsRoom && IsModuleVisibleFromModule(itsRoom, hisRoom);

	InterlockedExchange(&watchRoomsSeeEachOther, (sameRoom || hisSeesIts || itsSeesHis) ? 1 : 0);

	char line[400] = { 0 };

	_snprintf(line, sizeof(line) - 1, "hudson: watch: started at %02d:%02d:%02d.%03d (tick %lu), frame %ld. The alien is at %d %d %d, in room %d. He's at %d %d %d, in room %d. Same room: %s. His room sees the alien's: %s. The alien's room sees his: %s",
		now.hour, now.minute, now.second, now.milliseconds, (unsigned long)watchStartedAt, frame,
		alien->DynPtr->Position.vx, alien->DynPtr->Position.vy, alien->DynPtr->Position.vz, itsRoom ? itsRoom->m_index : -1,
		marine->DynPtr->Position.vx, marine->DynPtr->Position.vy, marine->DynPtr->Position.vz, hisRoom ? hisRoom->m_index : -1,
		sameRoom ? "yes" : "no", hisSeesIts ? "yes" : "no", itsSeesHis ? "yes" : "no");
	LogString(line);
}

// Says in the log how a watched alien fared: how far it went on the floor, on walls and on the ceiling, and how long after it was made its first blow landed, if it did.
static void SayWhatTheWatchFound(const char *how)
{
	char when[60] = "never";

	if (watchReachedMilliseconds >= 0)
	{
		_snprintf(when, sizeof(when) - 1, "%.1f seconds after it was made", watchReachedMilliseconds / 1000.0);
	}

	char line[300] = { 0 };

	_snprintf(line, sizeof(line) - 1, "hudson: watch: %s. On the way to him: floor %.1f m, wall %.1f m, ceiling %.1f m, by where its gravity pointed. Its first blow landed %s",
		how, watchMillimetres[kWatchFloor] / 1000.0, watchMillimetres[kWatchWall] / 1000.0, watchMillimetres[kWatchCeiling] / 1000.0, when);
	LogString(line);
}

// Every frame of a watched fight, while the alien's alive. Counts how far it went on each kind of surface on its way to him, says once a second where it is,
// and ends the run a few seconds after its first blow lands. Only the way there is counted: its lunges while it attacks him aren't part of it. True once it
// has ended the run, so that nothing else is done with this frame.
static void WatchTheOtherAliens(const STRATEGYBLOCK *marine, int seconds);   // together=: below, with the others' making
// Makes the other aliens of a together= fight, one at a time. Defined further down.
static void MakeTheOtherAliens(LONG frame);

// Looks at the watched alien for this frame: counts how far it went on each kind of surface and says where it is. The comment above the two declarations before this describes it. True once it has ended the run.
static bool WatchTheAlien(const STRATEGYBLOCK *marine, const STRATEGYBLOCK *alien, LONG frame)
{
	DWORD const now = Platform_TickCount();
	VECTORCH const here = alien->DynPtr->Position;
	WatchSurface const surface = SurfaceItsOn(alien->DynPtr);

	if (watchHasLastPlace && watchFirstBlowAt == 0)
	{
		VECTORCH moved = { here.vx - watchLastPlace.vx, here.vy - watchLastPlace.vy, here.vz - watchLastPlace.vz };
		int const step = Approximate3dMagnitude(&moved);

		if (step < kWatchMostInAFrame)
		{
			InterlockedExchangeAdd(&watchMillimetres[surface], step);
		}
	}

	watchLastPlace = here;
	watchHasLastPlace = true;

	// together= with every=: the others come one at a time
	if (plan.watchTogether > 1)
	{
		MakeTheOtherAliens(frame);
	}

	int const seconds = (int)((now - watchStartedAt) / 1000);

	if (seconds > watchSecondsLogged)
	{
		watchSecondsLogged = seconds;

		VECTORCH apart = { marine->DynPtr->Position.vx - here.vx, marine->DynPtr->Position.vy - here.vy, marine->DynPtr->Position.vz - here.vz };
		ALIEN_STATUS_BLOCK const *const status = (const ALIEN_STATUS_BLOCK *)alien->SBdataptr;
		char line[480] = { 0 };

		_snprintf(line, sizeof(line) - 1, "hudson: watch: second %d, frame %ld: the alien is at %d %d %d, %s, on %s, on %s gravity (pointing %d %d %d), %d mm above what's below it, animation %s %d, crouched %d, %d mm from him, his feet at y %d",
			seconds, frame, here.vx, here.vy, here.vz, AlienStateWord((int)status->BehaviourState), kWatchSurfaceWords[surface],
			alien->DynPtr->UseStandardGravity ? "standard" : "surface", alien->DynPtr->GravityDirection.vx, alien->DynPtr->GravityDirection.vy, alien->DynPtr->GravityDirection.vz,
			HeightAboveWhatsBelow(alien), AlienAnimationWord(status->HModelController.Sequence_Type), status->HModelController.Sub_Sequence, status->IAmCrouched,
			Approximate3dMagnitude(&apart), marine->DynPtr->Position.vy);
		LogString(line);

		// together=: the others, straight after the first
		WatchTheOtherAliens(marine, seconds);

		// record=pictures: one a second, so that a person can see what the line says, without a film
		if (plan.pictures)
		{
			char what[32] = { 0 };

			_snprintf(what, sizeof(what) - 1, "watch-second-%03d", seconds);
			AskForAFightPicture(what);
		}
	}

	if (watchFirstBlowAt != 0 && now - watchFirstBlowAt >= kMillisecondsAfterTheKill)
	{
		SayWhatTheWatchFound("it reached him");
		marineStage = kMarineFinished;
		EndTheLevel("the watched alien reached him", kHudsonExitFinished);
		return true;
	}

	return false;
}

// Beside the alien, looking at it, so that a film shows it from the side: at right angles to the line from it to him, along the ground, on whichever side has
// more room, and a little above it, coming in short of a wall the way the camera behind him does. It moves a little way towards where it wants to be each frame,
// so that it doesn't jump about with every step. False if there's no alien to look at, or no room beside it, and then the camera does what it would have.
static bool PutTheCameraBesideTheAlien(const STRATEGYBLOCK *marine, VECTORCH *place, MATRIXCH *turn)
{
	static const int kCameraBesideIt = 3000;
	static const int kCameraNearestBesideIt = 800;   // closer than this, the alien would fill the screen
	static const int kCameraAboveIt = 600;
	static const int kCameraJump = 4000;             // a camera this far from where it wants to be goes straight there
	static VECTORCH smoothed;
	static bool smoothedIsSet = false;

	STRATEGYBLOCK *const found = FindSBWithName(alienName);

	if (marineStage != kMarineFighting || !found || found->I_SBtype != I_BehaviourAlien || !found->DynPtr || !found->SBdptr)
	{
		smoothedIsSet = false;
		return false;
	}

	VECTORCH const alien = found->DynPtr->Position;
	VECTORCH towardHim = { marine->DynPtr->Position.vx - alien.vx, 0, marine->DynPtr->Position.vz - alien.vz };

	if (towardHim.vx == 0 && towardHim.vz == 0)
	{
		return false;
	}

	Normalise(&towardHim);

	VECTORCH const sides[2] = { { towardHim.vz, 0, -towardHim.vx }, { -towardHim.vz, 0, towardHim.vx } };
	int bestDistance = 0;
	VECTORCH bestSide = sides[0];

	for (int s = 0; s < 2; s++)
	{
		VECTORCH way = sides[s];
		VECTORCH from = alien;
		int distance = kCameraBesideIt;

		FindPolygonInLineOfSight(&way, &from, 0, found->SBdptr);

		if (LOS_ObjectHitPtr && LOS_ObjectHitPtr->ObMyModule && LOS_Lambda - kCameraOffAWall < distance)
		{
			distance = LOS_Lambda - kCameraOffAWall;
		}

		if (distance > bestDistance)
		{
			bestDistance = distance;
			bestSide = sides[s];
		}
	}

	if (bestDistance < kCameraNearestBesideIt)
	{
		return false;
	}

	VECTORCH wanted = { alien.vx + MUL_FIXED(bestSide.vx, bestDistance), alien.vy - kCameraAboveIt, alien.vz + MUL_FIXED(bestSide.vz, bestDistance) };   // up is smaller

	if (!ModuleFromPosition(&wanted, found->containingModule))
	{
		return false;
	}

	VECTORCH gap = { wanted.vx - smoothed.vx, wanted.vy - smoothed.vy, wanted.vz - smoothed.vz };

	if (!smoothedIsSet || Approximate3dMagnitude(&gap) > kCameraJump)
	{
		smoothed = wanted;
		smoothedIsSet = true;
	}
	else
	{
		smoothed.vx += gap.vx / 8;
		smoothed.vy += gap.vy / 8;
		smoothed.vz += gap.vz / 8;
	}

	VECTORCH look = { alien.vx - smoothed.vx, alien.vy - smoothed.vy, alien.vz - smoothed.vz };

	if (look.vx == 0 && look.vy == 0 && look.vz == 0)
	{
		return false;
	}

	Normalise(&look);
	MakeMatrixFromDirection(&look, turn);

	// After this, the game raises the camera by the player's eye height (InteriorType_Body, view.cpp): the top of a standing marine, which a run's player
	// is, plus 200. So it starts that much lower, to end up where it was meant to be.
	*place = smoothed;
	place->vy -= CollisionExtents[CE_MARINE].StandingTop + 200;
	return true;
}

// watchfrom=eyes: the camera looks at the alien from his eyes, so that a film shows what a player standing there would see coming at him. In a fight his
// body has to stay solid and seen (see HideFromCollisionsAndTheCamera), and from inside his head the camera saw the inside of his own helmet, shoulder and
// gun. So it sits a little way in front of his eyes, along the ground towards the alien: kCameraAheadOfHisEyes, or half the way to the alien when that's
// nearer, and short of any wall. Until there's an alien, and after it's gone, the camera is his own eyes, looking the way he faces.
static void LookFromHisEyesAtTheAlien(const STRATEGYBLOCK *marine, VECTORCH *place, MATRIXCH *turn)
{
	static const int kCameraAheadOfHisEyes = 1000;   // mm: clear of his helmet, and of the gun he holds out in front of him

	STRATEGYBLOCK *const found = FindSBWithName(alienName);

	if (marineStage != kMarineFighting || !found || found->I_SBtype != I_BehaviourAlien || !found->DynPtr)
	{
		return;
	}

	// The game raises the camera from where he stands to his eyes afterwards (see the camera beside the alien, above), so the look starts from there too
	int const eyeHeight = CollisionExtents[CE_MARINE].StandingTop + 200;
	VECTORCH const alien = found->DynPtr->Position;
	VECTORCH ahead = { alien.vx - place->vx, 0, alien.vz - place->vz };

	if (ahead.vx != 0 || ahead.vz != 0)
	{
		int distance = Approximate3dMagnitude(&ahead) / 2;

		if (distance > kCameraAheadOfHisEyes)
		{
			distance = kCameraAheadOfHisEyes;
		}

		Normalise(&ahead);

		VECTORCH eyes = { place->vx, place->vy + eyeHeight, place->vz };

		FindPolygonInLineOfSight(&ahead, &eyes, 0, marine->SBdptr);

		// Only walls count, as for the camera behind him: the alien itself coming close is what the half-way rule is for
		if (LOS_ObjectHitPtr && LOS_ObjectHitPtr->ObMyModule && LOS_Lambda - kCameraOffAWall < distance)
		{
			distance = LOS_Lambda - kCameraOffAWall;
		}

		VECTORCH inFrontOfHim = { place->vx + MUL_FIXED(ahead.vx, distance), place->vy, place->vz + MUL_FIXED(ahead.vz, distance) };

		if (distance > 0 && ModuleFromPosition(&inFrontOfHim, marine->containingModule))
		{
			*place = inFrontOfHim;
		}
	}

	VECTORCH look = { alien.vx - place->vx, alien.vy - (place->vy + eyeHeight), alien.vz - place->vz };

	if (look.vx == 0 && look.vy == 0 && look.vz == 0)
	{
		return;
	}

	Normalise(&look);
	MakeMatrixFromDirection(&look, turn);
}

// together=: the other aliens of a watched fight, at the places alienat= names after the first, or else round the first on the same floor: 2 m to each
// side, in front, behind, and then on the corners.
// Without every= they're all made at the same moment as the first. With it, one comes each every= after the first, as a level's generator sends
// them, and this is asked each frame to make the ones whose turn has come. One that would be in no room isn't made, and the log says so, so the
// count made is always in the log. Each is followed once a second (see WatchTheOtherAliens), and its first blow on him ends the run as the first
// one's does, because a blow is a blow whoever lands it.
static void MakeTheOtherAliens(LONG frame)
{
	static const int kApart = 2000;   // mm, along the floor
	static const int offsets[kHudsonMostTogether - 1][2] = { { kApart, 0 }, { -kApart, 0 }, { 0, kApart }, { 0, -kApart }, { kApart, kApart }, { -kApart, kApart }, { kApart, -kApart } };
	char line[200] = { 0 };
	DWORD const now = Platform_TickCount();

	while (togetherTried < plan.watchTogether - 1 && togetherTried < kHudsonMostTogether - 1 && now - togetherFirstAt >= (DWORD)(togetherTried + 1) * (DWORD)plan.watchEveryMs)
	{
		int const i = togetherTried++;
		VECTORCH spot = { togetherFirst.vx + offsets[i][0], togetherFirst.vy, togetherFirst.vz + offsets[i][1] };

		// alienat= with a place for each: just above that place, as the first is
		if (plan.alienAtPlaces > 1)
		{
			spot.vx = plan.alienAtMore[i][0];
			spot.vy = plan.alienAtMore[i][1] - kAlienStartsAboveTheFloor;   // in the game's numbers, up is smaller
			spot.vz = plan.alienAtMore[i][2];
		}

		if (!ModuleFromPosition(&spot, (MODULE *)0))
		{
			_snprintf(line, sizeof(line) - 1, "hudson: together: the alien for %d %d %d isn't made, because that place isn't in any of this level's rooms", spot.vx, spot.vy, spot.vz);
			LogString(line);
			continue;
		}

		CreateAlienBot(&spot, 0);

		STRATEGYBLOCK const *const made = TheAlienJustMadeAt(spot);

		if (!made)
		{
			_snprintf(line, sizeof(line) - 1, "hudson: together: the alien for %d %d %d couldn't be made", spot.vx, spot.vy, spot.vz);
			LogString(line);
			continue;
		}

		memcpy(otherAlienNames[otherAliensMade], made->SBname, SB_NAME_LENGTH);
		otherAliensMade++;
		_snprintf(line, sizeof(line) - 1, "hudson: together: alien %d of %d is made at frame %ld, %lu ms after the first, at %d %d %d", otherAliensMade + 1, plan.watchTogether, frame,
			(unsigned long)(now - togetherFirstAt), spot.vx, spot.vy, spot.vz);
		LogString(line);
	}

	if (togetherTried == plan.watchTogether - 1 && !togetherSaidHowMany)
	{
		togetherSaidHowMany = true;
		_snprintf(line, sizeof(line) - 1, "hudson: together: %d of the %d aliens asked for are made", otherAliensMade + 1, plan.watchTogether);
		LogString(line);
	}
}

// together=: once a second, where each of the other aliens is and what it's doing, in the same words as the first one's line, so that a reader can
// set them side by side. The first one is alien 1, in the line before these.
static void WatchTheOtherAliens(const STRATEGYBLOCK *marine, int seconds)
{
	char line[400] = { 0 };

	for (int i = 0; i < otherAliensMade; i++)
	{
		STRATEGYBLOCK const *const other = FindSBWithName(otherAlienNames[i]);

		if (!other || other->I_SBtype != I_BehaviourAlien || !other->DynPtr)
		{
			_snprintf(line, sizeof(line) - 1, "hudson: watch: second %d: alien %d is gone", seconds, i + 2);
			LogString(line);
			continue;
		}

		VECTORCH const here = other->DynPtr->Position;
		VECTORCH apart = { marine->DynPtr->Position.vx - here.vx, marine->DynPtr->Position.vy - here.vy, marine->DynPtr->Position.vz - here.vz };
		ALIEN_STATUS_BLOCK const *const status = (const ALIEN_STATUS_BLOCK *)other->SBdataptr;

		_snprintf(line, sizeof(line) - 1, "hudson: watch: second %d: alien %d is at %d %d %d, %s, on %s, on %s gravity, %d mm above what's below it, %d mm from him", seconds, i + 2,
			here.vx, here.vy, here.vz, AlienStateWord((int)status->BehaviourState), kWatchSurfaceWords[SurfaceItsOn(other->DynPtr)], other->DynPtr->UseStandardGravity ? "standard" : "surface",
			HeightAboveWhatsBelow(other), Approximate3dMagnitude(&apart));
		LogString(line);
	}
}

// Makes the alien that the fight is against, at the place the plan names or the first clear spot near him, and starts the fight's clock.
static void MakeTheAlien(STRATEGYBLOCK *marine, LONG frame)
{
	VECTORCH spot;

	if (plan.alienAtSaid)
	{
		// alienat=: a little above the floor the place is on, so that it lands on it. The place came from the command line, so it's only used if it's in one of the level's rooms.
		spot.vx = plan.alienAtX;
		spot.vy = plan.alienAtY - kAlienStartsAboveTheFloor;   // in the game's numbers, up is smaller
		spot.vz = plan.alienAtZ;

		if (!ModuleFromPosition(&spot, (MODULE *)0))
		{
			EndTheLevel("alienat= isn't in any of this level's rooms", kHudsonExitBadArguments);
			return;
		}
	}
	else if (!FindWhereTheAlienGoes(marine, &spot))
	{
		EndTheLevel("there's nowhere in sight of him to put the alien", kHudsonExitNoEnemy);
		return;
	}

	CreateAlienBot(&spot, 0);

	STRATEGYBLOCK const *const alien = TheAlienJustMadeAt(spot);

	if (!alien)
	{
		EndTheLevel("the alien couldn't be made", kHudsonExitNoEnemy);
		return;
	}

	memcpy(alienName, alien->SBname, SB_NAME_LENGTH);
	alienHealthLastFrame = alien->SBDamageBlock.Health;
	aliensMade++;
	thisAlienIsHisTarget = false;
	alienLastHurtAt = Platform_TickCount();
	InterlockedExchange(&enemyState, kEnemyAlive);

	// the same field a level would set, so that he's looking the right way. Seeing it, and what to do about it, is up to him
	Marine_GuardAndFace(marine, &spot);

	marineStage = kMarineFighting;
	framesInThisStage = 0;

	char line[160] = { 0 };

	_snprintf(line, sizeof(line) - 1, "hudson: alien %d of %d is made at frame %ld, at %d %d %d, with %d health", aliensMade, plan.combatAliens, frame, spot.vx, spot.vy, spot.vz, alien->SBDamageBlock.Health >> ONE_FIXED_SHIFT);
	LogString(line);

	if (plan.watchAlien)
	{
		WatchTheAlienStarts(marine, alien, frame);
	}

	if (plan.watchTogether > 1)
	{
		togetherFirst = spot;
		togetherFirstAt = Platform_TickCount();
		togetherTried = 0;
		otherAliensMade = 0;
		togetherSaidHowMany = false;
		MakeTheOtherAliens(frame);
	}
}

// The alien's still in the fight only while it's the same alien, whole and alive. When one dies, it can become something else, or be gone altogether.
static bool AlienIsAlive(const STRATEGYBLOCK *alien)
{
	return alien && alien->I_SBtype == I_BehaviourAlien && !alien->SBflags.please_destroy_me && alien->SBDamageBlock.Health > 0 && !NPC_IsDead(const_cast<STRATEGYBLOCK *>(alien));
}

// Writes one line in the log about the fight: his state, his target, shots and blows so far, and how far away the alien is and what it is doing.
static void ReportTheFight(const STRATEGYBLOCK *marine, const MARINE_STATUS_BLOCK *status, const STRATEGYBLOCK *alien, LONG frame)
{
	VECTORCH apart = { marine->DynPtr->Position.vx - alien->DynPtr->Position.vx, marine->DynPtr->Position.vy - alien->DynPtr->Position.vy, marine->DynPtr->Position.vz - alien->DynPtr->Position.vz };
	char line[260] = { 0 };

	_snprintf(line, sizeof(line) - 1, "hudson: frame %ld: he's in state %d at %d %d, target %s, %d in the clip, %ld shots and %ld blows so far. The alien is %d away, in state %d, with %d health", frame, (int)status->behaviourState, marine->DynPtr->Position.vx, marine->DynPtr->Position.vz,
		status->Target == alien ? "the alien" : status->Target ? "something else" : "none", status->clipammo, shotsFired, blowsOnHim, Approximate3dMagnitude(&apart), (int)((const ALIEN_STATUS_BLOCK *)alien->SBdataptr)->BehaviourState, alien->SBDamageBlock.Health >> ONE_FIXED_SHIFT);
	LogString(line);
}

// Every frame of a fight: keeps him alive, counts his shots, the alien's blows and its wounds, makes the next alien when its time comes, and ends the fight when it has stalled or all the aliens are dead.
static void WatchTheFight(STRATEGYBLOCK *marine, LONG frame)
{
	MARINE_STATUS_BLOCK *const status = (MARINE_STATUS_BLOCK *)marine->SBdataptr;

	marine->SBDamageBlock.SB_H_flags.Indestructable = 1;
	MakeEveryPartUnbreakable(status->HModelController.section_data);

	// He can't die, so the biting never ends, and a marine's courage runs out as it goes on. With none left he only tries to run. A real marine would be dead long before that. This is the most it can be.
	status->Courage = ONE_FIXED << 1;

	// If he's backed off into another room, the player goes too, or the game would stop thinking of him as being near
	if (marine->containingModule && marine->containingModule != Player->ObStrategyBlock->containingModule)
	{
		MoveThePlayerTo(marine->DynPtr->Position);
	}

	// A reload makes the number go up, and that's no shot, so only what it goes down by counts.
	if (status->clipammo < clipLastFrame)
	{
		InterlockedExchangeAdd(&shotsFired, clipLastFrame - status->clipammo);
	}

	clipLastFrame = status->clipammo;
	framesInThisStage++;

	if (marineStage == kMarineSettling)
	{
		if (Platform_TickCount() - thisPartOfTheFightStartedAt >= kMillisecondsBeforeTheAlien)
		{
			MakeTheAlien(marine, frame);
		}

		return;
	}

	if (marineStage == kMarineAfterTheKill)
	{
		if (framesInThisStage == 30)
		{
			AskForAFightPicture("after-the-kill");
		}

		DWORD const sinceTheKill = Platform_TickCount() - thisPartOfTheFightStartedAt;

		if (aliensMade < plan.combatAliens)
		{
			if (sinceTheKill >= kMillisecondsBetweenAliens)
			{
				MakeTheAlien(marine, frame);
			}
		}
		else if (sinceTheKill >= kMillisecondsAfterTheKill)
		{
			marineStage = kMarineFinished;
			EndTheLevel("it finished", kHudsonExitFinished);
		}

		return;
	}

	if (marineStage != kMarineFighting)
	{
		return;
	}

	if (framesInThisStage == 30)
	{
		AskForAFightPicture("alien-made");
	}

	char line[240] = { 0 };
	STRATEGYBLOCK *const found = FindSBWithName(alienName);
	STRATEGYBLOCK *const alien = (found && found->I_SBtype == I_BehaviourAlien) ? found : 0;

	if (!saidTheFirstShot && shotsFired > 0)
	{
		saidTheFirstShot = true;
		_snprintf(line, sizeof(line) - 1, "hudson: he fired his first shot by frame %ld", frame);
		LogString(line);
		AskForAFightPicture("first-shot");
	}

	if (alien && !thisAlienIsHisTarget && status->Target == alien)
	{
		thisAlienIsHisTarget = true;
		InterlockedExchange(&tookTheAlienAsATarget, 1);
		_snprintf(line, sizeof(line) - 1, "hudson: he took alien %d as his target at frame %ld", aliensMade, frame);
		LogString(line);
	}

	// Not every bullet: several hits in one frame count once here, and so does anything else that hurts it. Knowing it's being hurt, and how fast, is what's wanted.
	bool hurtThisFrame = false;

	if (alien && alien->SBDamageBlock.Health < alienHealthLastFrame)
	{
		hurtThisFrame = true;
		alienLastHurtAt = Platform_TickCount();
		InterlockedIncrement(&timesItWasHurt);
		_snprintf(line, sizeof(line) - 1, "hudson: the alien was hurt at frame %ld, and has %d health left", frame, alien->SBDamageBlock.Health >> ONE_FIXED_SHIFT);
		LogString(line);
	}

	if (alien)
	{
		alienHealthLastFrame = alien->SBDamageBlock.Health;
	}

	if (!AlienIsAlive(alien))
	{
		// The blow that kills it usually isn't seen above, because by then it has stopped being an alien. It was still a blow.
		if (!hurtThisFrame)
		{
			InterlockedIncrement(&timesItWasHurt);
		}

		InterlockedIncrement(&aliensKilled);
		InterlockedExchange(&enemyState, kEnemyDead);
		_snprintf(line, sizeof(line) - 1, "hudson: alien %d of %d died at frame %ld. So far he's fired %ld shots, aliens were hurt %ld times, and %ld blows landed on him. He %s this one as a target", aliensMade, plan.combatAliens, frame, shotsFired, timesItWasHurt, blowsOnHim, thisAlienIsHisTarget ? "had taken" : "never took");
		LogString(line);
		marineStage = kMarineAfterTheKill;
		framesInThisStage = 0;
		thisPartOfTheFightStartedAt = Platform_TickCount();
		return;
	}

	// A watched fight: see "WATCHING AN ALIEN". Nobody hurts the alien, so it's never taken away as stalled. Its first blow on him ends the run.
	if (plan.watchAlien)
	{
		if (!WatchTheAlien(marine, alien, frame) && framesInThisStage % kFramesBetweenFightReports == 0)
		{
			ReportTheFight(marine, status, alien, frame);
		}

		return;
	}

	// Nothing in the game ends a fight like this one, so the run has to, or it would stand here until frames= ran out.
	if (Platform_TickCount() - alienLastHurtAt >= kMillisecondsBeforeAFightHasStalled)
	{
		ReportTheFight(marine, status, alien, frame);
		InterlockedIncrement(&fightsStalled);
		InterlockedExchange(&enemyState, kEnemyTakenAway);
		_snprintf(line, sizeof(line) - 1, "hudson: the fight with alien %d of %d has stalled at frame %ld: it hasn't been hurt for %lu seconds, so it's taken away", aliensMade, plan.combatAliens, frame, (unsigned long)(kMillisecondsBeforeAFightHasStalled / 1000));
		LogString(line);

		// so that nothing is left pointing at it
		status->Target = NULL;
		DestroyAnyStrategyBlock(alien);

		marineStage = kMarineAfterTheKill;
		framesInThisStage = 0;
		thisPartOfTheFightStartedAt = Platform_TickCount();
		return;
	}

	if (framesInThisStage % kFramesBetweenFightReports == 0)
	{
		ReportTheFight(marine, status, alien, frame);
	}
}

// An alien's own name, as the game keeps it (8 bytes), in hex, and the alien ways guide's place for it (the "alien N" of their lines), or -1
static void AlienWords(const STRATEGYBLOCK *alien, char *out, size_t room)
{
	unsigned char const *const name = reinterpret_cast<unsigned char const *>(alien->SBname);
	_snprintf(out, room - 1, "alien %02x%02x%02x%02x%02x%02x%02x%02x (alien ways' %d)", name[0], name[1], name[2], name[3], name[4], name[5], name[6], name[7],
		AlienWays_PlaceOf(alien));
	out[room - 1] = 0;
}

// An alien's claw is about to land (alien), or has landed (null), so that a blow can be put down to the alien that struck it and not to the one a run is watching. Nothing happens outside a run.
void Hudson_AlienStrikes(const STRATEGYBLOCK *alien)
{
	if (!HudsonRunIsOn)
	{
		return;
	}

	strikingAlien = alien;
}

// Something has hit the marine in a run with a fight. He is kept alive, so his health cannot show whether it reached him, and this says so in the log. kind is the game's number for what hit him.
void Hudson_HeWasHit(STRATEGYBLOCK *block, int kind)
{
	if (!HudsonRunIsOn)
	{
		return;
	}

	if (marineStage == kMarineNotMade || !NAME_ISEQUAL(block->SBname, marineName))
	{
		return;
	}

	// A drop of an alien's blood counts for every frame it touches him, so a body bleeding beside him comes to hundreds in a few seconds (dynamics.cpp). That's no measure of a fight, so it's counted apart from blows.
	if (kind == AMMO_ALIEN_FRAG)
	{
		InterlockedIncrement(&acidOnHim);
		return;
	}

	LONG const blows = InterlockedIncrement(&blowsOnHim);

	// A watched alien has reached him. The run goes on for a few seconds, so that the film shows it, and then ends: see WatchTheAlien.
	// Modified 2026-11-11 for the AvP port: only the watched alien's own claw counts (strikingAlien, by its name), never
	// any blow after it was made: a level's own alien had clawed him 50 m from the watched one, and the watch took that as its first blow.
	bool const theWatchedAliensOwn = strikingAlien && watchAlienNamed && NAME_ISEQUAL(strikingAlien->SBname, watchAlienName);

	if (plan.watchAlien && watchFirstBlowAt == 0 && marineStage == kMarineFighting && theWatchedAliensOwn)
	{
		watchFirstBlowAt = Platform_TickCount();
		InterlockedExchange(&watchReachedMilliseconds, (LONG)(watchFirstBlowAt - watchStartedAt));

		char reached[120] = { 0 };

		_snprintf(reached, sizeof(reached) - 1, "hudson: watch: its first blow landed on him at frame %ld, %.1f seconds after it was made", framesDone, watchReachedMilliseconds / 1000.0);
		LogString(reached);
	}

	if (blows <= kBlowsToLog)
	{
		char line[200] = { 0 };
		char who[80] = "no alien's claw";

		if (strikingAlien)
		{
			AlienWords(strikingAlien, who, sizeof(who));
		}

		_snprintf(line, sizeof(line) - 1, "hudson: blow %ld landed on him at frame %ld, of kind %d, by %s. He has %d health", blows, framesDone, kind, who, block->SBDamageBlock.Health >> ONE_FIXED_SHIFT);
		LogString(line);
	}
}

// What frames= running out means, which is the finding if the fight didn't happen.
static const char *HowTheFightRanOut()
{
	if (enemyState == kEnemyNotMade)
	{
		return "frames= ran out before the alien was made";
	}

	if (enemyState == kEnemyDead || enemyState == kEnemyTakenAway)
	{
		return "frames= ran out between aliens";
	}

	if (!tookTheAlienAsATarget)
	{
		return "frames= ran out, and he never took the alien as a target";
	}

	return shotsFired > 0 ? "frames= ran out with the alien still alive" : "frames= ran out: he took the alien as a target and never fired";
}

// How long he has been settling at this view, which the limits above are measured in. With -renderfixedtime every frame counts as 16 ms
// (io.cpp), as the film's clock does, so a slow machine gives him the same frames to land and turn as a fast one, and every run of a tour
// takes its holds at the same frames. Otherwise it is the wall clock. (Changed 2026-12-15 for the AvP port: by the wall clock alone, the
// slow first frames of a run on Linux's software OpenGL used up the tour's 10 s while he was still falling into room 1, so room 1 was left
// out and every later hold came 727 frames earlier than on Windows.)
static DWORD MillisecondsSettling()
{
	extern bool RenderSeam_FixedTime;
	return RenderSeam_FixedTime ? (DWORD)framesSettling * 16u : Platform_TickCount() - settlingSince;
}

// Why he isn't settled yet: what's been holding him up, where he is, and what his own brain is doing.
static void SayWhySettlingIsTakingSoLong(const STRATEGYBLOCK *marine, LONG frame, bool stoodStill, bool facing)
{
	MARINE_STATUS_BLOCK const *const status = (const MARINE_STATUS_BLOCK *)marine->SBdataptr;
	char line[260] = { 0 };

	_snprintf(line, sizeof(line) - 1, "hudson: frame %ld: he's been settling for %lu seconds. Standing still: %s. Facing the way he was told: %s. He's at %d %d %d, facing %d %d, told %d %d, in state %d, with %s", frame, (unsigned long)((Platform_TickCount() - settlingSince) / 1000),
		stoodStill ? "yes" : "no", facing ? "yes" : "no", marine->DynPtr->Position.vx, marine->DynPtr->Position.vy, marine->DynPtr->Position.vz, marine->DynPtr->OrientMat.mat31, marine->DynPtr->OrientMat.mat33, wantedX, wantedZ, (int)status->behaviourState, status->Target ? "a target" : "no target");
	LogString(line);

	// A suspicious marine looks at what he suspects, ahead of the way he was told, so that's the first thing to know about one who won't turn.
	int hisTime, squadTime;
	VECTORCH hisPoint, squadPoint;

	Marine_WhatHeAndHisSquadSuspect(marine, &hisTime, &hisPoint, &squadTime, &squadPoint);
	_snprintf(line, sizeof(line) - 1, "hudson: frame %ld: he suspects something at %d %d %d for another %d hundredths of a second, and the squad at %d %d %d for another %d", frame, hisPoint.vx, hisPoint.vy, hisPoint.vz, InHundredths(hisTime), squadPoint.vx, squadPoint.vy, squadPoint.vz, InHundredths(squadTime));
	LogString(line);
}

// Every frame of a run with a marine: makes him, settles him at each view, holds him for the pictures, goes on to the next view and room, and runs the fight, according to the stage he is at.
static void WatchTheMarine(LONG frame)
{
	if (marineStage == kMarineNotMade)
	{
		MakeTheMarine(frame);
		return;
	}

	if ((plan.strategy[0] || plan.listStrategies) && WatchTheStrategy(frame))
	{
		return;
	}

	STRATEGYBLOCK *const marine = TheMarine();

	if (!marine)
	{
		SayWhyHeHasGone(frame);

		// On a tour there's another marine for the next room, because whoever's watching wants to see the rest of it, and the log has said what happened
		VECTORCH next;

		if (plan.rooms > 1 && NextPlaceOnTheTour(&next))
		{
			MoveThePlayerTo(next);
			marineStage = kMarineNotMade;
			viewNow = 0;
			return;
		}

		EndTheLevel("the marine has gone", kHudsonExitMarineGone);
		return;
	}

	if (plan.combatAlien)
	{
		WatchTheFight(marine, frame);
		return;
	}

	VECTORCH const place = marine->DynPtr->Position;
	bool const stoodStill = abs(place.vx - marinePlaceLastFrame.vx) <= kStillIsWithin && abs(place.vy - marinePlaceLastFrame.vy) <= kStillIsWithin && abs(place.vz - marinePlaceLastFrame.vz) <= kStillIsWithin;
	bool const facing = HudsonPlan_IsFacing(marine->DynPtr->OrientMat.mat31, marine->DynPtr->OrientMat.mat33, wantedX, wantedZ);

	marinePlaceLastFrame = place;
	framesInThisStage++;

	if (marineStage == kMarineWalking)
	{
		// Left alone, it's the one thing different, so that a run can show whether the frame rate alone changes how fast a marine goes
		if (!plan.frameHoldOff)
		{
			HudsonNav_HoldTheFrameRate();
		}

		KeepThePlayerWithHim(marine);

		if (!HudsonNav_EndOfFrame(marine, frame))
		{
			SayWhereHeIs("he stops walking", frame, marine);
			marineStage = kMarineFinished;

			HudsonNavEnding const ending = HudsonNav_HowItEnded();

			// These have their own reasons and codes, so that none of them can read as having finished
			if (ending == kHudsonNavEndingFatalFall)
			{
				EndTheLevel(kHudsonNavEndedFatalFall, kHudsonExitFatalFall);
			}
			else if (ending == kHudsonNavEndingPlayerDied)
			{
				EndTheLevel(kHudsonNavEndedPlayerDied, kHudsonExitPlayerDied);
			}
			else if (ending == kHudsonNavEndingLevelDidntEnd)
			{
				EndTheLevel(kHudsonNavEndedLevelDidntEnd, kHudsonExitLevelDidntEnd);
			}
			else if (ending == kHudsonNavEndingLevelEndedEarly)
			{
				EndTheLevel(kHudsonNavEndedLevelEndedEarly, kHudsonExitLevelEndedEarly);
			}
			else if (ending == kHudsonNavEndingRouteStoppedShort)
			{
				EndTheLevel(kHudsonNavEndedRouteStoppedShort, kHudsonExitLevelDidntEnd);
			}
			else if (ending == kHudsonNavEndingCrossedTheMap)
			{
				EndTheLevel(kHudsonNavEndedCrossedTheMap, kHudsonExitFinished);
			}
			// A run where he never walked into anywhere hasn't shown he can walk, however far he was put.
			else if (HudsonNav_ModulesWalkedInto() > 0)
			{
				EndTheLevel("it finished", kHudsonExitFinished);
			}
			else
			{
				EndTheLevel("he didn't walk into a single new module", kHudsonExitMarineStuck);
			}
		}

		return;
	}

	if (marineStage == kMarineSettling)
	{
		framesSettling++;
		framesSettled = (stoodStill && facing) ? framesSettled + 1 : 0;

		// He can come to rest somewhere other than where he was put, and then the point he was told to face is the wrong way for this view. So while he's standing still and not facing the right way, he's told again from where he is.
		if (stoodStill && !facing)
		{
			VECTORCH const point = { place.vx + wantedX, place.vy, place.vz + wantedZ };

			// Only if he's really somewhere new. Being told makes him stop and work out where to look, and he only starts turning on the frame after that, so being told every frame would stop him ever turning.
			if (abs(place.vx - toldToFaceFrom.vx) > kStillIsWithin || abs(place.vz - toldToFaceFrom.vz) > kStillIsWithin)
			{
				toldToFaceFrom = place;
				Marine_GuardAndFace(marine, &point);
			}
		}

		if (Platform_TickCount() - lastSettlingReportAt >= kMillisecondsBetweenSettlingReports)
		{
			lastSettlingReportAt = Platform_TickCount();
			SayWhySettlingIsTakingSoLong(marine, frame, stoodStill, facing);
		}

		if (framesSettled >= kFramesToSettle && plan.navModules > 0)
		{
			SayWhereHeIs("he starts walking", frame, marine);

			if (plan.mapGrid)
			{
				HudsonNav_UseTheGrid();
			}

			if (HudsonNav_Start(marine, plan.navModules, plan.route, plan.paceRun))
			{
				marineStage = kMarineWalking;
				framesInThisStage = 0;
				playerFollowedTo = place;
			}
			else
			{
				EndTheLevel("he can't start walking from here, or the route can't be used", kHudsonExitNoSuchRoute);
			}
		}
		else if (framesSettled >= kFramesToSettle && plan.plotFilm && !plan.wall[0] && !filmScreenIsTheWall)
		{
			SayWhereHeIs("he goes in front of the film screen", frame, marine);
			Hudson_GoInFrontOfTheFilmScreen(marine);
		}
		else if (framesSettled >= kFramesToSettle)
		{
			SayWhereHeIs("a hold starts", frame, marine);
			marineStage = kMarineHolding;
			framesInThisStage = 0;
			holdStartedAt = HudsonRunClock();
			pictureTakenThisHold = false;
			visionTakenThisHold = false;

			if (plan.flareEachHold)
			{
				ThrowFlareForThisHold();
			}

			Hudson_ShowWhatThisRunAsksFor(marine);   // cloak= and plotfilm=

			if (plan.compareRelief)
			{
				caseNow = 0;
				DrawThisCase();
			}
		}
		else if (MillisecondsSettling() > (plan.rooms > 1 ? kMostMillisecondsToSettleOnATour : kMostMillisecondsToSettle))
		{
			SayWhySettlingIsTakingSoLong(marine, frame, stoodStill, facing);
			SayWhereHeIs("he won't settle", frame, marine);
			HeCantStayHere(marine, "he never settled facing the way he was told");
		}

		return;
	}

	if (marineStage == kMarineHolding)
	{
		if (!stoodStill || !facing)
		{
			SayWhereHeIs("he moved during a hold", frame, marine);
			HeCantStayHere(marine, "he moved while he was meant to hold still");
			return;
		}

		if (plan.compareRelief)
		{
			if (framesInThisStage == kFramesForACase / 2)
			{
				HudsonCompareCase const &drawing = HudsonPlan_CompareCase(caseNow);

				// If this machine can't draw it, the picture would be of something else, with the wrong name on it.
				if (lightingDrawn != GameLighting(drawing.lighting, lightingDrawn))
				{
					EndTheLevel("this machine can't draw one of the ways it was asked to compare", kHudsonExitModeNotThere);
					return;
				}

				pictureIsDue = true;
			}

			if (framesInThisStage < kFramesForACase)
			{
				return;
			}

			caseNow++;

			if (caseNow < HudsonPlan_CompareCaseCount())
			{
				DrawThisCase();
				framesInThisStage = 0;
				return;
			}

			caseNow = 0;
		}
		else if (plan.pictures && !pictureTakenThisHold && (plan.holdSeconds > 0 ? HudsonRunClock() - holdStartedAt >= (DWORD)plan.holdSeconds * 500 : framesInThisStage == plan.holdFrames / 2))
		{
			pictureIsDue = true;
			pictureTakenThisHold = true;
		}

		// In the middle of a hold, the same as a picture, once he's had time to be still
		if (plan.vision && !visionTakenThisHold && (plan.holdSeconds > 0 ? HudsonRunClock() - holdStartedAt >= (DWORD)plan.holdSeconds * 500 : framesInThisStage == plan.holdFrames / 2))
		{
			visionIsDue = true;
			visionTakenThisHold = true;
		}

		if (plan.compareRelief || (plan.holdSeconds > 0 ? HudsonRunClock() - holdStartedAt >= (DWORD)plan.holdSeconds * 1000 : framesInThisStage >= plan.holdFrames))
		{
			SayWhereHeIs("the hold ends", frame, marine);
			InterlockedIncrement(&viewsDone);
			viewNow++;

			if (viewNow < plan.views)
			{
				StartThisView(marine);
			}
			else if (!MoveHimToTheNextRoom(marine))
			{
				marineStage = kMarineFinished;
				EndTheLevel("it finished", kHudsonExitFinished);
			}
		}
	}
}

// Just before the level loads: sets the lighting and the shadows the plan asks for, in the game's switches and in its view, so that the game draws the same. Does nothing when the plan leaves both as they are.
void Hudson_SetTheMode()
{
	if (!HudsonRunIsOn)
	{
		return;
	}

	if (plan.lighting == kHudsonLightingAsItIs && plan.shadows == kHudsonShadowsAsTheyAre)
	{
		return;
	}

	int const lighting = GameLighting(plan.lighting, LightingNow);
	int const volumes = (plan.shadows == kHudsonShadowsAsTheyAre) ? ShadowVolumesOn : (plan.shadows == kHudsonShadowsOn) ? 1 : 0;

	// The view has to go with them. On its own, the view could stay at OFF while the switches said otherwise, and the game would draw something else.
	ViewSwitches_SetAtStart(lighting, volumes);
}

// Did this run get the mode it asked for? True if it didn't ask.
static bool GotTheModeItAskedFor()
{
	bool const lightingIsRight =
		plan.lighting == kHudsonLightingAsItIs ||
		(plan.lighting == kHudsonLightingGouraud && lightingDrawn == kLightingGouraud) ||
		(plan.lighting == kHudsonLightingPerPixel && lightingDrawn == kLightingPerPixel) ||
		(plan.lighting == kHudsonLightingNormals && lightingDrawn == kLightingNormals) ||
		(plan.lighting == kHudsonLightingRelief && lightingDrawn == kLightingRelief);

	bool const shadowsAreRight =
		plan.shadows == kHudsonShadowsAsTheyAre ||
		(plan.shadows == kHudsonShadowsOn && shadowsDrawn == 1) ||
		(plan.shadows == kHudsonShadowsOff && shadowsDrawn == 0);

	// The switches only say what was asked for. The view at OFF means no shadow pass, whatever they say, and that's only right if everything is meant to be off. This is what reads what's really being drawn.
	bool const viewAgrees =
		(plan.lighting == kHudsonLightingAsItIs && plan.shadows == kHudsonShadowsAsTheyAre) ||
		(ToyShadowsMode == 0) == (lightingDrawn == kLightingGouraud && shadowsDrawn == 0);

	return lightingIsRight && shadowsAreRight && viewAgrees;
}

// What a ray through this pixel hits, going straight through the marine, because the camera is looking out from inside him and he isn't drawn. direction can be left out.
static bool WhatIsAt(int x, int y, const HudsonVisionView &view, ShootTarget *target, float *direction = 0)
{
	float own[3];
	float *const ray = direction ? direction : own;
	STRATEGYBLOCK *const marine = TheMarine();

	target->found = false;

	if (!HudsonVision_RayThrough(x, y, view.width, view.height, view.projection11, view.projection22, view.view, ray))
	{
		return false;
	}

	ShadowShoot_FindTarget(ray, target, marine ? marine->SBdptr : 0);
	return target->found;
}

// The picture on a polygon, by name, or nothing if it hasn't one. The numbers come from the level, so they're checked first.
static const char *PictureOn(const ShootTarget &target)
{
	SHAPEHEADER const *const shape = target.shapeNumber >= 0 ? GetShapeData(target.shapeNumber) : 0;

	if (!shape || target.polygon < 0 || target.polygon >= shape->numitems)
	{
		return "no picture it can name";
	}

	POLYHEADER const *const polygon = (POLYHEADER const *)shape->items[target.polygon];

	if (!polygon || polygon->PolyItemType == I_ZB_GouraudPolygon)
	{
		return "no picture";
	}

	uint32_t const texture = (uint32_t)polygon->PolyColour & ClrTxDefn;
	uint32_t width = 0, height = 0;

	return Tex_GetRealSize(texture, &width, &height) ? Tex_GetTextureDetails(texture).name.c_str() : "no picture it can name";
}

// One line for one finding: what's wrong, how much of it, where, and what's there.
static void SayWhatsMissing(const char *what, const HudsonVisionFinding &finding, const HudsonVisionView &view)
{
	if (finding.pixels == 0)
	{
		return;
	}

	ShootTarget target;
	char line[400] = { 0 };

	if (WhatIsAt(finding.firstX, finding.firstY, view, &target))
	{
		_snprintf(line, sizeof(line) - 1, "vision: room %ld, view %d: %s, %d pixels, in the box %d %d to %d %d. The first, at %d %d, is polygon %d of shape %d in module %d, showing %s", roomsReached, viewNow + 1, what, finding.pixels,
			finding.left, finding.top, finding.right, finding.bottom, finding.firstX, finding.firstY, target.polygon, target.shapeNumber, target.moduleNumber, PictureOn(target));
	}
	else
	{
		_snprintf(line, sizeof(line) - 1, "vision: room %ld, view %d: %s, %d pixels, in the box %d %d to %d %d. The first, at %d %d, is nothing a ray can find", roomsReached, viewNow + 1, what, finding.pixels,
			finding.left, finding.top, finding.right, finding.bottom, finding.firstX, finding.firstY);
	}

	LogString(line);
}

// A pixel with nothing drawn is usually right. It's sky, or a gap in a grate, or something the pictures leave out on purpose. It's a hole only if a ray through it hits a solid part of the level, with nothing
// about the polygon to say it could be left out. A ray tests the polygon and not the picture on it, so a polygon whose picture can have gaps can't say either way. So this undercounts, on purpose: a finding has to mean something.
enum RayFound
{
	kRayFoundAHole,
	kRayFoundNothing,        // sky, or outside the level
	kRayFoundAModel,         // something that isn't a part of the level: models come and go, and aren't all in the pictures
	kRayFoundCanBeLeftOut,   // see-through, or with gaps in its picture, or not drawn at all
	kRayFoundADoor,          // between two shapes, and the ray only sees one of them
	kRayFoundKinds
};

// Says what kind of thing a ray through an undrawn pixel found, as RayFound lists them. A hole is a solid polygon of the level with nothing to say it could be left out.
static RayFound WhatARayFound(const ShootTarget &target)
{
	if (!target.found)
	{
		return kRayFoundNothing;
	}

	if (target.isPartOfAModel || target.moduleNumber < 0)
	{
		return kRayFoundAModel;
	}

	if (target.flags & (iflag_transparent | iflag_ignore0 | iflag_notvis))
	{
		return kRayFoundCanBeLeftOut;
	}

	return target.isMorphing ? kRayFoundADoor : kRayFoundAHole;
}

// The game's ray stops at a polygon from either side (los.cpp: "treat all polys as no bfc"), but a polygon is only drawn from the side it faces, unless it's marked as having two. So a ray can stop at the back of something that
// can't be in any picture from here. This says when that's what happened. A polygon whose shape keeps no plane for it can't be told, so it says no.
static bool RayStoppedAtABack(const ShootTarget &target, const float *direction)
{
	return target.hasPlane && !(target.flags & iflag_no_bfc) && HudsonVision_SeenFromBehind(direction, target.plane);
}

// The vision check of one frame (vision=): counts the pixels with no normal, no distance or nothing drawn, sends rays through undrawn pixels to tell a real hole from sky, models and things that may be left out, and says what it found. A mirrored frame is only counted, because it is drawn differently.
static void LookAtThisFrame()
{
	// The game draws a mirrored frame differently, and what's in the pictures can't be judged the same way. The rule that turns mirroring on is in view.cpp, and derelict's start room is one.
	if (MirroringActive)
	{
		InterlockedIncrement(&visionMirrored);
		return;
	}

	HudsonVisionCounts counts;
	HudsonVisionView view;

	if (!SurfacePictures_LookAtThisFrame(&counts, &view))
	{
		InterlockedIncrement(&visionReadsFailed);
		LogString("vision: couldn't read the pictures of this frame");
		return;
	}

	InterlockedIncrement(&visionViews);
	InterlockedExchangeAdd(&visionNoNormal, counts.noNormal.pixels);
	InterlockedExchangeAdd(&visionNoDistance, counts.noDistance.pixels);
	InterlockedExchangeAdd(&visionNothingDrawn, counts.nothingDrawn.pixels);

	SayWhatsMissing("colour and no normal", counts.noNormal, view);
	SayWhatsMissing("colour and no distance", counts.noDistance, view);

	int found[kRayFoundKinds] = { 0 };
	ShootTarget firstHole;
	int firstHoleX = 0, firstHoleY = 0, holesAtBacks = 0;

	firstHole.found = false;

	for (int i = 0; i < counts.samples; i++)
	{
		ShootTarget target;
		float direction[3];

		WhatIsAt(counts.sampleX[i], counts.sampleY[i], view, &target, direction);

		RayFound const kind = WhatARayFound(target);

		if (kind == kRayFoundAHole && RayStoppedAtABack(target, direction))
		{
			holesAtBacks++;
		}

		if (kind == kRayFoundAHole && found[kRayFoundAHole] == 0)
		{
			firstHole = target;
			firstHoleX = counts.sampleX[i];
			firstHoleY = counts.sampleY[i];
		}

		found[kind]++;
	}

	InterlockedExchangeAdd(&visionHoles, found[kRayFoundAHole]);
	InterlockedExchangeAdd(&visionHolesAtBacks, holesAtBacks);

	char line[400] = { 0 };

	if (found[kRayFoundAHole] > 0)
	{
		_snprintf(line, sizeof(line) - 1, "vision: room %ld, view %d: a hole: %d of %d rays through pixels with nothing drawn hit a solid part of the level, %d of them at the back of a polygon. The first, at %d %d, is polygon %d of shape %d in module %d, showing %s", roomsReached, viewNow + 1,
			found[kRayFoundAHole], counts.samples, holesAtBacks, firstHoleX, firstHoleY, firstHole.polygon, firstHole.shapeNumber, firstHole.moduleNumber, PictureOn(firstHole));
		LogString(line);
	}

	if (counts.samples > 0)
	{
		_snprintf(line, sizeof(line) - 1, "vision: room %ld, view %d: of %d rays through pixels with nothing drawn: %d holes, %d found nothing, %d found a model, %d found what can be left out, %d found a door", roomsReached, viewNow + 1,
			counts.samples, found[kRayFoundAHole], found[kRayFoundNothing], found[kRayFoundAModel], found[kRayFoundCanBeLeftOut], found[kRayFoundADoor]);
		LogString(line);
	}

	// Is a pixel missing from the surface pictures missing from the screen as well? If it looks like those round it, the game's own drawing has it, and only the pictures lost it. If it doesn't, the game's own drawing has a crack there too.
	int differs = 0, tooDark = 0;

	for (int i = 0; i < view.screenPixels; i++)
	{
		differs += view.screen[i].differs ? 1 : 0;
		tooDark += view.screen[i].tooDark ? 1 : 0;

		if (i < 4)
		{
			_snprintf(line, sizeof(line) - 1, "vision: room %ld, view %d: pixel %d %d with nothing drawn is %d %d %d on the screen, and those round it average %d %d %d", roomsReached, viewNow + 1, view.screen[i].x, view.screen[i].y,
				view.screen[i].colour[0], view.screen[i].colour[1], view.screen[i].colour[2], view.screen[i].around[0], view.screen[i].around[1], view.screen[i].around[2]);
			LogString(line);
		}
	}

	InterlockedExchangeAdd(&visionScreenDiffers, differs);
	InterlockedExchangeAdd(&visionScreenCompared, view.screenPixels);
	InterlockedExchangeAdd(&visionScreenTooDark, tooDark);

	if (view.screenPixels > 0)
	{
		_snprintf(line, sizeof(line) - 1, "vision: room %ld, view %d: of %d pixels with nothing drawn, on the screen %d stand out from those round them, and %d are too dark to tell", roomsReached, viewNow + 1, view.screenPixels, differs, tooDark);
		LogString(line);
	}

	// Rays against the distance picture. If they agree, a polygon a ray names really is the one at that pixel. Doors that morph are counted apart, because they can be on the move. Every ray that disagrees says what it hit,
	// because that's how to find out why.
	int agree = 0, compared = 0, doorsAgree = 0, doorsCompared = 0, atBacks = 0;

	for (int i = 0; i < counts.checks; i++)
	{
		ShootTarget target;
		float direction[3];

		if (!WhatIsAt(counts.checkX[i], counts.checkY[i], view, &target, direction))
		{
			// The picture has a surface here and the ray found nothing at all, which is as far from agreeing as it gets
			compared++;
			_snprintf(line, sizeof(line) - 1, "vision: room %ld, view %d: a ray found nothing at %d %d, where the distance picture says %.0f", roomsReached, viewNow + 1, counts.checkX[i], counts.checkY[i], counts.checkDistance[i]);
			LogString(line);
			continue;
		}

		bool const agrees = HudsonVision_RayAgrees(counts.checkDistance[i], target.distance, direction, view.view);
		bool const atItsBack = RayStoppedAtABack(target, direction);

		if (target.isMorphing)
		{
			doorsCompared++;
			doorsAgree += agrees ? 1 : 0;
		}
		else
		{
			compared++;
			agree += agrees ? 1 : 0;
		}

		atBacks += atItsBack ? 1 : 0;

		if (!agrees)
		{
			_snprintf(line, sizeof(line) - 1, "vision: room %ld, view %d: a ray and the distance picture disagree at %d %d: the picture says %.0f, and the ray went %d, %.0f of it straight ahead, to polygon %d of shape %d in module %d, flags %x, behaviour %d, %s, %s, showing %s", roomsReached, viewNow + 1,
				counts.checkX[i], counts.checkY[i], counts.checkDistance[i], target.distance, HudsonVision_HowFarAhead(target.distance, direction, view.view), target.polygon, target.shapeNumber, target.moduleNumber, target.flags, target.behaviour,
				target.isMorphing ? "a door" : "not a door", !target.hasPlane ? "no plane kept for it" : atItsBack ? "at its back" : "not at its back", PictureOn(target));
			LogString(line);
		}
	}

	InterlockedExchangeAdd(&visionRaysAgree, agree);
	InterlockedExchangeAdd(&visionRaysCompared, compared);
	InterlockedExchangeAdd(&visionDoorRaysAgree, doorsAgree);
	InterlockedExchangeAdd(&visionDoorRaysCompared, doorsCompared);
	InterlockedExchangeAdd(&visionRaysAtBacks, atBacks);

	if (HudsonVision_ShadowsAreMissing(view.shadows))
	{
		InterlockedIncrement(&visionNoShadows);
		_snprintf(line, sizeof(line) - 1, "vision: room %ld, view %d: no shadows were sent: the shadows are on, with %d lights chosen and %d polygons that could cast, and no corners went to the card", roomsReached, viewNow + 1, view.shadows.lights, view.shadows.casters);
		LogString(line);
	}

	// What's at the middle of the screen, so that a person can hold the log up against a picture of the same view
	ShootTarget middle;

	if (WhatIsAt(view.width / 2, view.height / 2, view, &middle))
	{
		_snprintf(line, sizeof(line) - 1, "vision: room %ld, view %d: the middle of the screen is polygon %d of shape %d in module %d, %d away, showing %s", roomsReached, viewNow + 1, middle.polygon, middle.shapeNumber, middle.moduleNumber, middle.distance, PictureOn(middle));
		LogString(line);
	}

	_snprintf(line, sizeof(line) - 1, "vision: room %ld, view %d: looked at %d pixels drawn with shaders/%s: %d surfaces from %.0f to %.0f away, %d with nothing drawn, rays agreed with the distance picture at %d of %d pixels, and at doors %d of %d, %d lights, %d polygons that could cast, %d corners", roomsReached, viewNow + 1,
		counts.pixelsLookedAt, SurfacePictures_ShaderUsedLast(), counts.surfaces, counts.nearest, counts.furthest, counts.nothingDrawn.pixels, agree, compared, doorsAgree, doorsCompared, view.shadows.lights, view.shadows.casters, view.shadows.corners);
	LogString(line);
}

// What a film's file ends in: Windows' writer makes an MP4 (also in the Windows program that draws with OpenGL: the picture is read back from the window, and the
// writer is the same); the Linux game writes a raw film of its own (hudson_film_raw.h) that a program on Windows makes the MP4 from
#ifdef _WIN32
#define kFilmFileEnd ".mp4"
#else
#define kFilmFileEnd ".avpxraw"
#endif

// Starts the film on the first frame of the level, at the size the screen is. A film that can't start says why, and the run goes on without one.
static void StartTheVideo(D3DSURFACE_DESC *filmSize)
{
#ifdef USE_D3D9
	IDirect3DSurface9 *screen = 0;
#endif

	// A run with no screen (-renderheadless) has no frame to read, so no card is asked for one: there's no film, as when the frame can't
	// be found, but nothing went wrong, so the log says it once, as a plain line. Added 2026-12-03 for the AvP port.
	if (NoFrameToRead())
	{
		HudsonVideoWriter_StopBecause("headless", "a run with no screen has no frame to read, so there's no film, and the run goes on");

		if (InterlockedExchange(&videoSaidItStopped, 1) == 0)
		{
			LogString("video: a run with no screen has no frame to read, so there's no film, and the run goes on");
		}

		return;
	}

#ifdef USE_D3D9
	if (FAILED(d3d.lpD3DDevice->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &screen)))
	{
		HudsonVideoWriter_StopBecause("grab", "couldn't find the frame to read, so there's no film, and the run goes on");
		return;
	}

	HRESULT const asked = screen->GetDesc(filmSize);

	screen->Release();

	if (FAILED(asked) || (filmSize->Format != D3DFMT_X8R8G8B8 && filmSize->Format != D3DFMT_A8R8G8B8))
	{
		HudsonVideoWriter_StopBecause("grab", "the screen isn't in the kind of pixels a film is made from, so there's no film, and the run goes on");
		return;
	}
#else
	// The window's picture, as OpenGL's window has it now: a film is that size for as long as it goes
	int windowWidth = 0;
	int windowHeight = 0;

	if (!PlatformGL_Size(&windowWidth, &windowHeight))
	{
		HudsonVideoWriter_StopBecause("grab", "couldn't find the window's size, so there's no film, and the run goes on");
		return;
	}

	filmSize->Width = (unsigned int)windowWidth;
	filmSize->Height = (unsigned int)windowHeight;
	filmSize->Format = 0;
#endif

	char const *const folder = GetSaveFolderPath();

	if (!folder || folder[0] == 0)
	{
		HudsonVideoWriter_StopBecause("start", "there's no folder to put a film in, so there's no film, and the run goes on");
		return;
	}

	PlatformLocalTime now;

	Platform_LocalTime(&now);

	if (plan.filmMenus)
	{
		// film=menus: one of the run's clips, with the time the first started and its own number, so no clip has another's name
		if (filmStamp[0] == 0)
		{
			_snprintf(filmStamp, sizeof(filmStamp) - 1, "%04d-%02d-%02d-%02d%02d%02d", now.year, now.month, now.day, now.hour, now.minute, now.second);
		}

		clipNumber++;
		_snprintf(videoName, sizeof(videoName) - 1, "hudson-video-%s-clip%02d" kFilmFileEnd, filmStamp, clipNumber);
	}
	else
	{
		_snprintf(videoName, sizeof(videoName) - 1, "hudson-video-%04d-%02d-%02d-%02d%02d%02d" kFilmFileEnd, now.year, now.month, now.day, now.hour, now.minute, now.second);
	}

	HudsonVideoWriter_Start((std::string(folder) + videoName).c_str(), (int)filmSize->Width, (int)filmSize->Height, plan.breakVideo ? kHudsonVideoBreakAtPicture : 0, kHudsonVideoMostBytes);
}

// Reads the finished frame back from the card and gives it to the film. copy is kept for the whole run, because making one for each frame would cost more than the reading does.
#ifdef USE_D3D9
// Takes this frame for the film: reads what the card has drawn, in the film's size, and gives it to the film's writer with its time in seconds. When it cannot be read, or the screen has changed size, the film stops and the run goes on. In a siege, a playing run or a pair, the Direct3D version also stamps a clock and the frame number in the corner.
static void GiveTheFilmThisFrame(const D3DSURFACE_DESC &filmSize, double seconds)
{
	static IDirect3DSurface9 *copy = 0;
	static D3DSURFACE_DESC copySize;

	LPDIRECT3DDEVICE9 const device = d3d.lpD3DDevice;
	IDirect3DSurface9 *screen = 0;
	D3DSURFACE_DESC size;
	char why[200] = { 0 };

	// film=menus: a clip can start at another size than the one before (the menus and the level may differ), and the copy has to be the
	// clip's size, so one of another size is let go and made again below (modified 2026-11-10 for the AvP port)
	if (copy && (copySize.Width != filmSize.Width || copySize.Height != filmSize.Height || copySize.Format != filmSize.Format))
	{
		copy->Release();
		copy = 0;
	}

	HRESULT hr = device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &screen);

	if (SUCCEEDED(hr))
	{
		hr = screen->GetDesc(&size);
	}

	if (SUCCEEDED(hr) && (size.Width != filmSize.Width || size.Height != filmSize.Height || size.Format != filmSize.Format))
	{
		HudsonVideoWriter_StopBecause("grab", "the screen changed size, and a film can't, so it stops here and the run goes on");
	}
	else
	{
		if (SUCCEEDED(hr) && !copy)
		{
			hr = device->CreateOffscreenPlainSurface(filmSize.Width, filmSize.Height, filmSize.Format, D3DPOOL_SYSTEMMEM, &copy, NULL);
			copySize = filmSize;
		}

		if (SUCCEEDED(hr))
		{
			hr = device->GetRenderTargetData(screen, copy);
		}

		D3DLOCKED_RECT locked;

		// A siege's film, a playing Hudson's, and each film of a pair (net=host or net=join) has a clock in its corner, so that the same moment
		// can be found in the film from the other machine (join-films lines the two films up by it). Both games are on one machine, so they
		// share its clock. Under it goes the game's frame number. The pair's films and the frame number added 2026-12-03 for the AvP port
		// (MVP1's two-screen run). Modified 2026-12-03 for the AvP port: the frame number is the game's own (GlobalFrameCounter), the one the
		// sim checksum's lines carry, so a moment in the film can be found among them, and the same one as the line beside the clock
		// (online_screens_page.cpp, SyncLineInPlay), so the corner shows one frame number, not two. (Hudson's own lines count its frames
		// from the level's start, framesDone, which is another number.)
		bool const clockFilm = plan.siegeRoom[0] || plan.play || plan.netMode != kHudsonNetNone;

		if (SUCCEEDED(hr))
		{
			// Writing the clock, or the echo sense's stamps below (EchoSense_Always), means the picture can't be locked for reading only
			hr = copy->LockRect(&locked, NULL, (clockFilm || EchoSense_Always) ? 0 : D3DLOCK_READONLY);
		}

		if (SUCCEEDED(hr))
		{
			// filmclock=off (the films for the public): no clock in the corner, and no frame number
			if (clockFilm && !plan.filmClockOff && (filmSize.Format == D3DFMT_X8R8G8B8 || filmSize.Format == D3DFMT_A8R8G8B8))
			{
				HudsonPlan_StampNumber((unsigned char *)locked.pBits, locked.Pitch, (int)filmSize.Width, (int)filmSize.Height, Platform_TickCount());

				// The frame number: the same figures, given the rows under the clock's, so the clock's own place (which join-films reads) is
				// untouched
				int const underTheClock = kHudsonStampFromTheEdge + kHudsonStampSquare * 5;

				if ((int)filmSize.Height > underTheClock)
				{
					HudsonPlan_StampNumber((unsigned char *)locked.pBits + underTheClock * locked.Pitch, locked.Pitch, (int)filmSize.Width, (int)filmSize.Height - underTheClock, (unsigned long)GlobalFrameCounter);
				}
			}

			// -renderechoalways (the echo sense's scripted runs, echo_sense.h): the clock in the corner, and under it the frame the picture is
			// of and the vision mode (0 normal, 1 the Alien's sense mode, 2 its echo mode), so a moment of the film can be matched to the run
			if (EchoSense_Always && (filmSize.Format == D3DFMT_X8R8G8B8 || filmSize.Format == D3DFMT_A8R8G8B8))
			{
				int const line = kHudsonStampSquare * 7;   // a number is 5 squares high, with 2 squares between the lines
				int const height = (int)filmSize.Height;
				unsigned char *const pixels = (unsigned char *)locked.pBits;
				unsigned long const vision = EchoSense_IsShowing() ? 2 : (CurrentVisionMode == VISION_MODE_ALIEN_SENSE) ? 1 : 0;

				HudsonPlan_StampNumber(pixels, locked.Pitch, (int)filmSize.Width, height, Platform_TickCount());

				if (height > 3 * line)
				{
					HudsonPlan_StampNumber(pixels + line * locked.Pitch, locked.Pitch, (int)filmSize.Width, height - line, (unsigned long)GlobalFrameCounter);
					HudsonPlan_StampNumber(pixels + 2 * line * locked.Pitch, locked.Pitch, (int)filmSize.Width, height - 2 * line, vision);
				}
			}

			HudsonVideoWriter_Add((const uint8_t *)locked.pBits, locked.Pitch, seconds);
			copy->UnlockRect();
		}

		if (FAILED(hr))
		{
			_snprintf(why, sizeof(why) - 1, "couldn't read the frame back from the card, which said 0x%08lX, so the film stops here and the run goes on", (unsigned long)hr);
			HudsonVideoWriter_StopBecause("grab", why);
		}
	}

	if (screen)
	{
		screen->Release();
	}
}

#else
// Reads the frame OpenGL has just drawn (the game is whole, and the buffers are not swapped yet: Hudson_TakePictureIfDue is called where the renderer
// finishes the frame) and gives it to the film (Modified 2026-12-15 for the AvP port: the Linux game films itself)
static void GiveTheFilmThisFrame(const D3DSURFACE_DESC &filmSize, double seconds)
{
	static std::vector<uint8_t> frame;

	if (frame.size() != (size_t)filmSize.Width * filmSize.Height * 4)
	{
		frame.assign((size_t)filmSize.Width * filmSize.Height * 4, 0);
	}

	if (!PlatformGL_ReadFrame((int)filmSize.Width, (int)filmSize.Height, &frame[0]))
	{
		HudsonVideoWriter_StopBecause("grab", "couldn't read the frame back, or the window changed size, so the film stops here and the run goes on");
		return;
	}

	HudsonVideoWriter_Add(&frame[0], (int)filmSize.Width * 4, seconds);
}
#endif

// film=menus: a clip that has just been finished gets the step that ended it at the end of its name (hudson_video.h, HudsonVideo_ClipName:
// a plain name in the same folder). MoveFileA never replaces a file that's already there, so no clip can be written over. If it can't be
// renamed, it keeps its numbered name, which is unique too, and the log says so. Added 2026-11-10 for the AvP port.
static void NameTheClip(const char *step)
{
	char const *const folder = GetSaveFolderPath();
	char clipName[sizeof(videoName)];

	if (!folder || folder[0] == 0 || !HudsonVideo_ClipName(videoName, step, clipName, sizeof(clipName)))
	{
		LogErrorString(std::string("video: a clip couldn't be named after its step, so it keeps the name ") + videoName);
		return;
	}

	if (!MoveFileA((std::string(folder) + videoName).c_str(), (std::string(folder) + clipName).c_str()))
	{
		LogErrorString(std::string("video: ") + videoName + " couldn't be renamed " + clipName + ", so it keeps its name");
		return;
	}

	// The new name's letters, then the 0 that ends them on a line of its own. clipName is as big as videoName and HudsonVideo_ClipName
	// ended it, so it has at most sizeof(videoName) - 1 letters, and the 0 always fits.
	size_t const clipLength = strnlen(clipName, sizeof(clipName) - 1);

	memcpy(videoName, clipName, clipLength);
	videoName[clipLength] = 0;
	LogString(std::string("video: the clip ") + videoName + " is finished");
}

// film=menus: ends the clip being filmed at a step (a picture of the menus, or the level's first frame), names it after that step, and
// starts the next. A clip with nothing in it isn't cut, so no clip is empty. The cut waits a little for the writer to finish
// (kHudsonVideoCutWaitMilliseconds), because the game, perhaps a network game, is still going; a clip that isn't finished by then can't
// be followed by another (hudson_video_writer.h), so the rest of the run has no film, and the log says so. True if the next clip started.
// Added 2026-11-10 for the AvP port.
static bool CutTheFilm(const char *step, D3DSURFACE_DESC *filmSize)
{
	HudsonVideoFacts facts;

	if (filmGivenUp)
	{
		return false;
	}

	HudsonVideoWriter_GetFacts(&facts);

	if (!facts.started || facts.written == 0)
	{
		return false;
	}

	HudsonVideoWriter_Finish(kHudsonVideoCutWaitMilliseconds);
	HudsonVideoWriter_GetFacts(&facts);
	SayIfTheVideoHasNews(facts);

	if (!facts.finishedInTime)
	{
		filmGivenUp = true;
		LogErrorString(std::string("video: the clip ") + videoName + " wasn't finished in time at its end, so the rest of this run has no film");
		return false;
	}

	char line[200] = { 0 };

	_snprintf(line, sizeof(line) - 1, "video: a clip of %ld pictures ends at %s (%ld dropped)", facts.written, step, facts.dropped);
	LogString(line);
	NameTheClip(step);
	StartTheVideo(filmSize);
	return true;
}

// Takes this moment's picture, if one's due. Reading a frame back is the only part that costs the game anything, so it isn't done unless a picture is wanted, and what it costs goes in the log.
static void TakeVideoFrame()
{
	static bool triedToStart = false;
	static bool levelClipCut = false;
	static D3DSURFACE_DESC filmSize;
	static int64_t started, ticksPerSecond;
	static long framesCounted = 0;   // -renderfixedtime: the frames since the film (or its clip) started

	// framesDone only counts frames of the level, so a film starts with the level, not with whatever was on the screen before. With
	// film=menus (hudson_plan.h) it starts at the first frame drawn, the menus' too (modified 2026-11-10 for the AvP port)
	if (framesDone < 1 && !plan.filmMenus)
	{
		return;
	}

	if (!triedToStart)
	{
		triedToStart = true;
		StartTheVideo(&filmSize);
		ticksPerSecond = Platform_TicksPerSecond();
		started = Platform_Ticks();
		framesCounted = 0;
	}

	// film=menus: the level's first frame ends the clip of the menus and the loading, so the level starts a clip of its own. Each clip's
	// clock starts at 0.
	if (plan.filmMenus && framesDone >= 1 && !levelClipCut)
	{
		levelClipCut = true;

		if (CutTheFilm("before-level", &filmSize))
		{
			started = Platform_Ticks();
			framesCounted = 0;
		}
	}

	int64_t before;

	before = Platform_Ticks();

	// -renderfixedtime counts every frame as 16 ms (io.cpp), so the film's clock does too: a film is then the same however fast or slow the machine draws, and a
	// machine that draws slowly makes a longer run, not a film in slow motion (added 2026-12-15 for the AvP port, for the Linux game's films at 1920 x 1080)
	extern bool RenderSeam_FixedTime;
	double const seconds = RenderSeam_FixedTime ? (double)(framesCounted++) * 0.016 : (double)(before - started) / (double)ticksPerSecond;

	if (HudsonVideoWriter_WantsPictureFor(seconds))
	{
		GiveTheFilmThisFrame(filmSize, seconds);

		int64_t after;

		after = Platform_Ticks();

		LONG const microseconds = (LONG)((after - before) * 1000000 / ticksPerSecond);

		InterlockedIncrement(&videoGrabs);
		InterlockedExchangeAdd(&videoGrabMicroseconds, microseconds);

		if (microseconds > videoGrabWorstMicroseconds)
		{
			InterlockedExchange(&videoGrabWorstMicroseconds, microseconds);
		}
	}

	HudsonVideoFacts facts;

	HudsonVideoWriter_GetFacts(&facts);
	SayIfTheVideoHasNews(facts);

	// film=menus: a picture of the menus (Hudson_SaveThePage) ends this clip, after the frames up to it are in it
	if (clipEndsAt[0])
	{
		char step[sizeof(clipEndsAt)];

		memcpy(step, clipEndsAt, sizeof(step));
		clipEndsAt[0] = 0;

		if (CutTheFilm(step, &filmSize))
		{
			started = Platform_Ticks();
			framesCounted = 0;
		}
	}
}

// The other game of the pair starts once this file is there, because the host only answers once it's playing: tools/hudson/run-net-pair.ps1 waits for it. It says nothing that matters, and the next run clears it.
// Modified 2026-11-10 for the AvP port: only once the host has drawn a frame of its level (framesDone counts those
// alone), as this is called at the end of every frame, the menus' too. Before, "ready" meant "has drawn a frame": a host through the
// Multiplayer page's rows (hostrow=) was still on its pages, not yet on the relays' list, when its joiner looked, and the joiner found no
// game (the full-stack pair's step 3, 2026-11-10 23:13).
static void SayTheHostIsReady()
{
	static bool said = false;

	if (said || plan.netMode != kHudsonNetHost || framesDone < 1)
	{
		return;
	}

	said = true;
	Hudson_NetSay("the host is in its level, and answering");

	char const *const folder = GetSaveFolderPath();
	FILE *const file = PlainWrite_FOpen((std::string(folder ? folder : "") + "hudson-net-ready.txt").c_str(), "w");

	if (file)
	{
		fprintf(file, "ready\n");
		fclose(file);
	}
}

// What's on the screen now, in a PNG file
#ifdef USE_D3D9
// Saves what the card has just drawn as a PNG file at path. True when it was saved. The OpenGL version uses the game's own screen saving.
static bool SaveTheScreen(std::string const &path)
{
	LPDIRECT3DDEVICE9 const device = d3d.lpD3DDevice;
	IDirect3DSurface9 *screen = 0;
	IDirect3DSurface9 *copy = 0;
	D3DSURFACE_DESC size;
	bool saved = false;

	if (SUCCEEDED(device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &screen)))
	{
		if (SUCCEEDED(screen->GetDesc(&size)) && SUCCEEDED(device->CreateOffscreenPlainSurface(size.Width, size.Height, size.Format, D3DPOOL_SYSTEMMEM, &copy, NULL)))
		{
			saved = SUCCEEDED(device->GetRenderTargetData(screen, copy)) && PlainWrite_SurfaceToFile(path, D3DXIFF_PNG, copy, NULL);
			copy->Release();
		}

		screen->Release();
	}

	return saved;
}
#else
// With OpenGL: the screen saved by the game's own code (screen_save_gl.h), which the picture at a frame (-renderscreenat, render_gl_compare.cpp) uses too.
// Modified 2026-12-18 for the AvP port: the saving was written here, and the picture at a frame called Hudson for it, so a developer's tool ran Hudson's
// code with no run (tools/check-hudson-asleep.ps1, rule 4). It moved, word for word; the log lines here are the same as before.
static bool SaveTheScreen(std::string const &path)
{
	std::string why;
	bool const saved = ScreenSaveGL_ToFile(path, &why);

	if (!saved && !why.empty())
	{
		LogErrorString("hudson: " + why);
	}

	return saved;
}
#endif

// True when the run plays a custom map and the game says the level is complete.
bool Hudson_CustomMapHasEnded()
{
	return HudsonRunIsOn && plan.customMap[0] && AvP.LevelCompleted;
}

// Called each frame of the menus after a custom map has ended. At the 120th frame it saves a picture of the page and ends the run: finished if the Custom maps page is back, and otherwise stopped, because some other page came up.
void Hudson_LooksForThePageAfterAMap(bool thePageIsBack)
{
	if (!HudsonRunIsOn)
	{
		return;
	}

	static int frames = 0;

	frames++;

	if (frames == 120)
	{
		Hudson_SaveThePage("custom-maps-page-after.png");
		EndAtOnce(thePageIsBack ? "the custom map ended, and its page came back" : "the custom map ended, and some other page came up", thePageIsBack ? kHudsonExitFinished : kHudsonExitNetStopped);
	}
}

// Saves a picture of the page of the menus that is about to be shown, named name, in the run's pictures folder. With film=menus that picture also ends the film's clip. A run with no screen keeps none and says so in the log.
void Hudson_SaveThePage(const char *name)
{
	if (!HudsonRunIsOn)
	{
		return;
	}

	// A run with no screen (-renderheadless) has no picture to keep, so no card is asked for one and no folder is made. Nothing went
	// wrong, so the log says it as a plain line. Added 2026-12-15 for the AvP port.
	if (NoScreen())
	{
		LogString(std::string("hudson: no picture ") + name + ": a run with no screen keeps none");
		return;
	}

	char const *const folder = GetSaveFolderPath();
	std::string const pictures = std::string(folder ? folder : "") + "pictures\\";

	CreateDirectoryA(pictures.c_str(), NULL);

	if (SaveTheScreen(pictures + name))
	{
		InterlockedIncrement(&picturesSaved);
		LogString(std::string("hudson: saved ") + name);
	}
	else
	{
		LogErrorString(std::string("hudson: couldn't save ") + name);
	}

	// film=menus: this page's picture ends a clip, named after it, at the film's next frame (TakeVideoFrame). Added 2026-11-10 for the AvP port.
	if (plan.filmMenus && plan.recordVideo)
	{
		_snprintf(clipEndsAt, sizeof(clipEndsAt) - 1, "%s", name);
		clipEndsAt[sizeof(clipEndsAt) - 1] = '\0';
	}
}

// ---- The presses a player makes (access= and answer=, hudson_plan.h). Added 2026-11-09 for the AvP port.

// A picture asked for in the middle of a frame, taken at its end, once it's drawn whole. Its name is one of the menus' own fixed names.
static char pictureThisFrame[64] = "";

// The key an access run presses on the Online access page (hudson_plan.h, access=), or none.
int Hudson_AccessPress()
{
	return HudsonRunIsOn ? plan.accessPress : kHudsonAccessNone;
}

// How many seconds an access run waits before pressing on that page (accesswait=), or 0.
int Hudson_AccessWaitSeconds()
{
	return HudsonRunIsOn ? plan.accessWaitSeconds : 0;
}

// The key an access run presses to answer the host (answer=), or none.
int Hudson_AnswerPress()
{
	return HudsonRunIsOn ? plan.answerPress : kHudsonAnswerNone;
}

// How many seconds an access run waits before answering (answerafter=), or 0.
int Hudson_AnswerAfterSeconds()
{
	return HudsonRunIsOn ? plan.answerAfterSeconds : 0;
}

// pagehold= (with film=menus): the seconds each page the menus picture is held first. Added 2026-11-10 for the AvP port
int Hudson_PageHoldSeconds()
{
	return (HudsonRunIsOn && plan.filmMenus) ? plan.pageHoldSeconds : 0;
}

// True when a joiner through the relay joins by Find Games and the list's game row, as a player does (findgames=yes).
bool Hudson_JoinsThroughFindGames()
{
	return HudsonRunIsOn ? plan.findGames : false;
}

// True when the run pictures five of the menus' pages and ends (menus=pictures).
bool Hudson_MenuPictures()
{
	return HudsonRunIsOn ? plan.menuPictures : false;
}

// True when the run plays as a player's game after its start (asplayer=yes, hudson_plan.h): winmain.cpp then puts DevMode to 0. Read once, by winmain.cpp
bool Hudson_AsPlayer()
{
	return HudsonRunIsOn ? plan.asPlayer : false;
}

// yespage= and hostrow= (hudson_plan.h). Added 2026-11-10 for the AvP port
int Hudson_YesPagePress()
{
	return HudsonRunIsOn ? plan.yesPage : kHudsonYesPageNone;
}

// Which row of the Multiplayer page a host hosts through (hostrow=), or none outside a run and for a host from the code.
int Hudson_HostRow()
{
	return HudsonRunIsOn ? plan.hostRow : kHudsonHostRowNone;
}

// hoston= and joinon= (hudson_plan.h): the server named, with its spaces back; "" outside a run or when none is named. Added 2026-11-11 for the AvP port
const char *Hudson_HostOnName()
{
	return HudsonRunIsOn ? plan.hostOn : "";
}

// The servers.cfg line name of the game a Find Games run joins (joinon=), as servers.cfg keeps it, or "" outside a run and when none is named.
const char *Hudson_JoinOnName()
{
	return HudsonRunIsOn ? plan.joinOn : "";
}

// Asks for a picture of this frame, named name, to be taken once it is drawn whole. Only one waits at a time, and a second asked for before the first is taken replaces it.
void Hudson_PictureThisFrame(const char *name)
{
	if (!HudsonRunIsOn)
	{
		return;
	}

	if (!name)
	{
		return;
	}

	_snprintf(pictureThisFrame, sizeof(pictureThisFrame) - 1, "%s", name);
	pictureThisFrame[sizeof(pictureThisFrame) - 1] = '\0';
}

// An access run is over: says what happened, in fixed words, and whether it went as asked, and ends the run.
void Hudson_AccessRunEnds(const char *howItEnded, bool asAsked)
{
	if (!HudsonRunIsOn)
	{
		return;
	}

	EndAtOnce(howItEnded, asAsked ? kHudsonExitFinished : kHudsonExitNetStopped);
}

// Once a frame has been drawn and before it goes to the screen, the last moment it can be read: puts on the game's vision mode when visionmode= asks, saves a picture the menus asked for, and takes the other pictures and checks that are due.
void Hudson_TakePictureIfDue()
{
	if (!HudsonRunIsOn)
	{
		return;
	}

	// visionmode= (hudson_plan.h): the game's vision mode put on, once, at visionat= (150 by default), as its change would: no key, so a run can compare how each is drawn
	if (plan.visionMode != 0 && GlobalFrameCounter == (plan.visionAtFrame != 0 ? plan.visionAtFrame : 150))
	{
		static const VISION_MODE_ID kModes[6] = { VISION_MODE_NORMAL, VISION_MODE_ALIEN_SENSE, VISION_MODE_IMAGEINTENSIFIER, VISION_MODE_PRED_THERMAL, VISION_MODE_PRED_SEEALIENS,
		                                          VISION_MODE_PRED_SEEPREDTECH };
		static const char *const kNames[6] = { "normal", "alien sense", "image intensifier", "predator thermal", "predator see-aliens", "predator tech" };
		int const which = plan.visionMode - 1;

		if (which >= 0 && which < 6)
		{
			CurrentVisionMode = kModes[which];
			LogString(std::string("hudson: the vision mode is ") + kNames[which] + " from frame " + std::to_string(GlobalFrameCounter) + " (visionmode=)");
		}
	}

	// A picture the menus asked for in this frame (Hudson_PictureThisFrame): the frame is whole now
	if (pictureThisFrame[0])
	{
		char name[sizeof(pictureThisFrame)];
		memcpy(name, pictureThisFrame, sizeof(name));
		pictureThisFrame[0] = '\0';
		Hudson_SaveThePage(name);
	}

	SayTheHostIsReady();

	if (plan.recordVideo)
	{
		TakeVideoFrame();
	}

	if (visionIsDue)
	{
		visionIsDue = false;
		LookAtThisFrame();
	}

	if (!pictureIsDue)
	{
		return;
	}

	pictureIsDue = false;

	char const *const folder = GetSaveFolderPath();
	std::string const pictures = std::string(folder ? folder : "") + "pictures\\";

	char name[48] = { 0 };

	// a picture the shots asked for, named by them (TakeTheShots)
	if (shotPictureName[0])
	{
		memcpy(name, shotPictureName, sizeof(name) - 1);
		shotPictureName[0] = '\0';
	}
	else if (plan.gunSlot)
	{
		_snprintf(name, sizeof(name) - 1, "gun%d-state%d.png", gunPictureSlot, gunPictureState);
	}
	else if (plan.combatAlien)
	{
		_snprintf(name, sizeof(name) - 1, "combat-%s.png", fightPictureName);
	}
	// a walk's own two pictures, or those of a look at the sun with no walk
	else if ((plan.walkSaid || plan.lookSunSeconds > 0) && walkPictureName[0])
	{
		_snprintf(name, sizeof(name) - 1, "walk-%s.png", walkPictureName);
	}
	else if (plan.compareRelief)
	{
		_snprintf(name, sizeof(name) - 1, "room%ld-view%d-%s.png", roomsReached, viewNow + 1, HudsonPlan_CompareCase(caseNow).name);
	}
	else
	{
		_snprintf(name, sizeof(name) - 1, "room%ld-view%d.png", roomsReached, viewNow + 1);
	}

	// A run with no screen (-renderheadless) has no picture to keep, so no card is asked for one and no folder is made. Nothing went
	// wrong, so the log says it as a plain line. Added 2026-12-15 for the AvP port.
	if (NoScreen())
	{
		LogString(std::string("hudson: no picture ") + name + ": a run with no screen keeps none");
		return;
	}

	CreateDirectoryA(pictures.c_str(), NULL);

	std::string const path = pictures + name;
	bool const saved = SaveTheScreen(path);

	if (saved)
	{
		InterlockedIncrement(&picturesSaved);
		LogString(std::string("hudson: saved ") + name + (ViewSwitches_MainDrawWentThroughHeights() ? ", drawn through the depth maps" : ""));
	}
	else
	{
		// the run goes on, because its numbers are still good, and the error and the count on the result line say what's missing
		LogErrorString(std::string("hudson: couldn't save ") + name);
	}
}

// Behind him, looking the way he looks, so that he can be seen. Coming in short of a wall, because a camera past a wall sees nothing but the back of it. Only walls count: an alien running through behind him isn't
// a reason to jump in close. If the place it wants is in no room at all, it stays at his eyes.
static void PutTheCameraBehindHim(const STRATEGYBLOCK *marine, VECTORCH *place)
{
	VECTORCH way = { -marine->DynPtr->OrientMat.mat31, 0, -marine->DynPtr->OrientMat.mat33 };

	if (way.vx == 0 && way.vz == 0)
	{
		return;
	}

	Normalise(&way);

	VECTORCH const standing = marine->DynPtr->Position;
	VECTORCH lookFrom = standing;

	lookFrom.vy -= kChestHeight;   // in the game's numbers, up is smaller

	FindPolygonInLineOfSight(&way, &lookFrom, 0, marine->SBdptr);

	int distance = kCameraBehindHim;

	if (LOS_ObjectHitPtr && LOS_ObjectHitPtr->ObMyModule && LOS_Lambda - kCameraOffAWall < distance)
	{
		distance = LOS_Lambda - kCameraOffAWall;
	}

	if (distance <= 0)
	{
		return;
	}

	VECTORCH wanted = { standing.vx + MUL_FIXED(way.vx, distance), standing.vy - kCameraAboveHisEyes, standing.vz + MUL_FIXED(way.vz, distance) };

	if (ModuleFromPosition(&wanted, marine->containingModule))
	{
		*place = wanted;
	}
}

// Just before each frame is drawn: puts the camera where the marine is and turns it as the run says, and hides him so the camera is not inside his head. It leaves the camera alone until he has been made and after he is gone.
void Hudson_PointTheCamera(VECTORCH *place, MATRIXCH *turn)
{
	if (!HudsonRunIsOn)
	{
		return;
	}

	STRATEGYBLOCK *const marine = TheMarine();

	if (!marine)
	{
		return;
	}

	// The game's turning code lets his matrix grow or shrink, and the camera would stretch with it. NOT for an alien held on the ceiling (A HOLD): the tidy makes his
	// turn upright, and the game's own wall-walk turns an alien on a ceiling upside down (dynamics.cpp AlignObjectToGravityDirection), so with the tidy his eye stayed
	// over his body, a metre above the ceiling, every frame of the hold (run 12-29 01:10)
	if (!(plan.holdSaid && plan.holdOnCeiling))
	{
		HudsonNav_TidyHisTurn(marine);
	}

	// from his dynamics, and not his picture on the screen, because he only has one of those while he's near
	*place = marine->DynPtr->Position;
	*turn = marine->DynPtr->OrientMat;

	// watch=alien: beside the alien, while there's one and room for the camera; or with watchfrom=eyes, just in front of his eyes, looking at it. Otherwise, and in
	// any other fight, behind him.
	bool const fromHisEyes = plan.watchAlien && plan.watchFromEyes;

	if (fromHisEyes)
	{
		LookFromHisEyesAtTheAlien(marine, place, turn);
	}

	bool const besideTheAlien = plan.watchAlien && !fromHisEyes && PutTheCameraBesideTheAlien(marine, place, turn);

	if (plan.combatAlien && !besideTheAlien && !fromHisEyes)
	{
		PutTheCameraBehindHim(marine, place);
	}

	// he can get a new picture at any time, and a new one doesn't have this set
	HideFromCollisionsAndTheCamera(marine);
}

// True for a thing that is to stay still in this run: the level's marines other than his own, and its aliens, face huggers, Predators, Xenoborgs, Queens, seals, sentry guns and generators. False in a fight, for the lane probe's own alien, and in a lanes=watch run for everything but generators.
bool Hudson_KeepsStill(STRATEGYBLOCK *block)
{
	if (!HudsonRunIsOn)
	{
		return false;
	}

	if (HudsonWorldIsLive)
	{
		return false;
	}

	// lanes=yes: the probe's one alien is the only thing that moves
	if (HudsonLanes_IsTheAlien(block))
	{
		return false;
	}

	// lanes=watch with a supply (the snowplow: the level's own alieninoffice, a placed alien in Wait that only its own near
	// state wakes, was kept still and shoved down Object07 in every supply run): the level's own NPCs act as stock; only its generators stay still (the hive is off
	// with HudsonLanesAreOn), so the probe's supply is the only thing made. A watch with no supply keeps nothing still (HudsonLanesAreOn stays off)
	if (HudsonLanes_Watching() && block->I_SBtype != I_BehaviourGenerator)
	{
		return false;
	}

	switch (block->I_SBtype)
	{
		case I_BehaviourMarine:
			return !(marineStage != kMarineNotMade && NAME_ISEQUAL(block->SBname, marineName));

		case I_BehaviourAlien:
		case I_BehaviourFaceHugger:
		case I_BehaviourPredator:
		case I_BehaviourDormantPredator:
		case I_BehaviourXenoborg:
		case I_BehaviourQueenAlien:
		case I_BehaviourPredatorAlien:
		case I_BehaviourSeal:
		case I_BehaviourAutoGun:
		case I_BehaviourGenerator:
			return true;

		default:
			return false;
	}
}

// Long enough for what a level starts with to have been made, and for the host's first messages to have arrived on another machine
static const LONG kFramesBeforeTheCounts = 120;
// What a player finds when a level starts, one fact to a line, so that a run of a level in single player
// and a run of the same level in the mode that plays like it can be compared line by line.
static void SayWhatThePlayerMeets(const char *firstWords)
{
	char line[300];
	STRATEGYBLOCK *const block = Player->ObStrategyBlock;
	PLAYER_STATUS const *const status = (PLAYER_STATUS *)block->SBdataptr;
	extern VECTORCH PlayerStartLocation;

	const char *const species = AvP.PlayerType == I_Alien ? "alien" : AvP.PlayerType == I_Predator ? "predator" : "marine";

	_snprintf(line, sizeof(line) - 1, "level %s as %s", LevelName, species);
	line[sizeof(line) - 1] = 0;
	LogString(std::string(firstWords) + line);

	_snprintf(line, sizeof(line) - 1, "mode is %s, campaign %d, place %d",
		AvP.Network == I_No_Network ? "single player" : SameAsSinglePlayer() ? "same as single player" : "network rules",
		netGameData.coopCampaign, netGameData.coopCampaignLevel);
	line[sizeof(line) - 1] = 0;
	LogString(std::string("meets-only-here: ") + line);

	_snprintf(line, sizeof(line) - 1, "start %d %d %d", PlayerStartLocation.vx, PlayerStartLocation.vy, PlayerStartLocation.vz);
	line[sizeof(line) - 1] = 0;
	LogString(std::string(firstWords) + line);

	MODULE const *const room = block->containingModule;

	_snprintf(line, sizeof(line) - 1, "he's in room %s", room && room->name ? room->name : "(none)");
	line[sizeof(line) - 1] = 0;
	LogString(std::string(firstWords) + line);

	_snprintf(line, sizeof(line) - 1, "he's at %d %d %d", block->DynPtr->Position.vx, block->DynPtr->Position.vy, block->DynPtr->Position.vz);
	line[sizeof(line) - 1] = 0;
	LogString(std::string("meets-only-here: ") + line);

	_snprintf(line, sizeof(line) - 1, "health %d armour %d difficulty %d", block->SBDamageBlock.Health, block->SBDamageBlock.Armour, (int)AvP.Difficulty);
	line[sizeof(line) - 1] = 0;
	LogString(std::string(firstWords) + line);

	for (int slot = 0; slot < MAX_NO_OF_WEAPON_SLOTS; slot++)
	{
		PLAYER_WEAPON_DATA const *const weapon = &status->WeaponSlot[slot];

		if (weapon->Possessed)
		{
			_snprintf(line, sizeof(line) - 1, "slot %d weapon %d possessed %d rounds %d mags %d second %d secondmags %d", slot, (int)weapon->WeaponIDNumber, weapon->Possessed,
				weapon->PrimaryRoundsRemaining, weapon->PrimaryMagazinesRemaining, weapon->SecondaryRoundsRemaining, weapon->SecondaryMagazinesRemaining);
			line[sizeof(line) - 1] = 0;
			LogString(std::string(firstWords) + line);
		}
	}

	// Everything in the level, by what kind of thing it is, and objects by what they are
	std::map<int, int> kinds;
	std::map<std::pair<int, int>, int> objects;

	for (int i = 0; i < NumActiveStBlocks; i++)
	{
		STRATEGYBLOCK const *const thing = ActiveStBlockList[i];

		if (!thing)
		{
			continue;
		}

		kinds[(int)thing->I_SBtype]++;

		if (thing->I_SBtype == I_BehaviourInanimateObject && thing->SBdataptr)
		{
			INANIMATEOBJECT_STATUSBLOCK const *const object = (INANIMATEOBJECT_STATUSBLOCK *)thing->SBdataptr;

			objects[std::make_pair((int)object->typeId, object->subType)]++;
		}
	}

	for (std::map<int, int>::const_iterator kind = kinds.begin(); kind != kinds.end(); ++kind)
	{
		_snprintf(line, sizeof(line) - 1, "things of kind %d: %d", kind->first, kind->second);
		line[sizeof(line) - 1] = 0;
		LogString(std::string(firstWords) + line);
	}

	for (std::map<std::pair<int, int>, int>::const_iterator object = objects.begin(); object != objects.end(); ++object)
	{
		_snprintf(line, sizeof(line) - 1, "objects of type %d subtype %d: %d", object->first.first, object->first.second, object->second);
		line[sizeof(line) - 1] = 0;
		LogString(std::string(firstWords) + line);
	}
}

// The game's record of which player the screen follows in a net game while this player is out. The log says it.
extern NetID MultiplayerObservedPlayer;
// True from the level's start again, as it comes after the player dies, until the end of the frame that notes it.
static bool levelStartedAgain = false;
// When a run that has restarted its level ends, by the tick clock: a host looks round for 15 seconds, a joiner for 8, or 0 when none is waiting.
static DWORD endAfterLookingAt = 0;

static DWORD walkMayStartAt = 0;   // when a walk can start: see "A WALK". 0 is not yet

// The level has just started again, as it does after the player dies. Notes it, and with dieat= and a walk asked for, lets the walk start 3 seconds later.
void Hudson_TheLevelStartedAgain()
{
	if (!HudsonRunIsOn)
	{
		return;
	}

	levelStartedAgain = true;

	// With dieat=, the walk is for after the restart
	if (plan.walkSaid && plan.dieAtSeconds != 0)
	{
		walkMayStartAt = Platform_TickCount() + 3000;
	}
}

// True when this run plays a level's own films (levelfilms=yes).
bool Hudson_PlaysLevelFilms()
{
	return HudsonRunIsOn && plan.levelFilms;
}

// What the proof needs from a film: that it really played, for how long, and how long the connection went without being looked after.
static DWORD filmStartedAt = 0;
// When the film last asked whether to go on, by the tick clock: the film's last frame.
static DWORD filmLastFrameAt = 0;
// The longest time, in milliseconds, between two frames of the film, which says how long the connection went without being looked after.
static DWORD filmLongestGap = 0;

// A film has started: notes when, and says its name in the log.
void Hudson_FilmStarts(const char *film)
{
	if (!HudsonRunIsOn)
	{
		return;
	}

	filmStartedAt = filmLastFrameAt = Platform_TickCount();
	filmLongestGap = 0;
	LogString(std::string("film: ") + film + " starts");
}

// Asked for each frame of a film in a net game. Notes the gap since the last frame, and gives false once the film has run filmskip= seconds, which stops it as a key would. Always true outside a run.
bool Hudson_FilmGoesOn()
{
	if (!HudsonRunIsOn)
	{
		return true;
	}

	DWORD const now = Platform_TickCount();

	if (now - filmLastFrameAt > filmLongestGap)
	{
		filmLongestGap = now - filmLastFrameAt;
	}

	filmLastFrameAt = now;

	return plan.filmSkipSeconds == 0 || (now - filmStartedAt) / 1000 < (DWORD)plan.filmSkipSeconds;
}

// A film has ended: says in the log how long it ran and the longest the connection went without being looked after.
void Hudson_FilmEnded()
{
	if (!HudsonRunIsOn)
	{
		return;
	}

	char line[120];

	_snprintf(line, sizeof(line) - 1, "film: it ran for %lu ms, and the connection never went more than %lu ms without being looked after", Platform_TickCount() - filmStartedAt, filmLongestGap);
	line[sizeof(line) - 1] = 0;
	LogString(line);
}

// True when a pair of games stands in one room of a level, played as a campaign is (siege=).
bool Hudson_IsASiege()
{
	return HudsonRunIsOn && plan.siegeRoom[0] != 0;
}

// True when the plan asks for friendly fire to be off.
bool Hudson_NoFriendlyFire()
{
	return HudsonRunIsOn && plan.noFriendlyFire;
}

// The game's number for the difficulty the plan asked for, medium when none was.
int Hudson_Difficulty()
{
	return HudsonRunIsOn ? plan.difficulty : 0;
}

// Asked every frame he's out, from single player's path (pmove.cpp) and from a co-op host's (Coop_WhileOut). One press each time he goes out: a
// restart takes a few frames to arrive, and on 2026-11-08 a second press while the first was on its way started a skirmish level twice. A gap of
// more than a second between two asks means he was back in between, so that's a new time out.
bool Hudson_PressesAKeyAfterHeDied()
{
	static DWORD sawHimOutAt = 0;
	static DWORD lastAsked = 0;
	static bool pressedThisTime = false;

	if (!HudsonRunIsOn || plan.dieAtSeconds == 0)
	{
		return false;
	}

	DWORD const now = Platform_TickCount();

	if (lastAsked == 0 || now - lastAsked > 1000)
	{
		sawHimOutAt = now;
		pressedThisTime = false;
	}

	lastAsked = now;

	if (pressedThisTime || now - sawHimOutAt < 3000)
	{
		return false;
	}

	pressedThisTime = true;
	LogString("hudson: three seconds since he went out, so a key is pressed");
	return true;
}

// dieat=: once in a run, so that a level starting again doesn't kill him again
// A player's spare ammunition doesn't change in a run where he shoots nothing, unless he picks something up. This says when it
// does and where he was. The tick is this machine's clock, and two games in a pair run share a machine, so their lines compare.
static void SayIfHisAmmunitionChanged()
{
	static int lastTotal = -1;
	static int levelSeen = -1;

	// The level's number changes as the old level stops, and the kit changes when the new one starts. Waiting here
	// keeps those two apart, so that a new level's kit isn't reported as something he picked up.
	if (Coop_LevelChangeIsDue())
	{
		return;
	}

	PLAYER_STATUS const *const status = (PLAYER_STATUS *)Player->ObStrategyBlock->SBdataptr;
	int total = 0;

	for (int slot = 0; slot < MAX_NO_OF_WEAPON_SLOTS; slot++)
	{
		PLAYER_WEAPON_DATA const *const weapon = &status->WeaponSlot[slot];

		if (weapon->Possessed)
		{
			total += weapon->PrimaryMagazinesRemaining + (weapon->SecondaryRoundsRemaining >> ONE_FIXED_SHIFT) + weapon->SecondaryMagazinesRemaining;
		}
	}

	// Each level hands out its own kit, so that isn't news
	if (lastTotal >= 0 && levelSeen == netGameData.coopCampaignLevel && total != lastTotal)
	{
		char line[160];
		VECTORCH const *const at = &Player->ObStrategyBlock->DynPtr->Position;

		_snprintf(line, sizeof(line) - 1, "meets-only-here: his spare ammunition went from %d to %d at %d %d %d, tick %u", lastTotal, total, at->vx, at->vy, at->vz, Platform_TickCount());
		line[sizeof(line) - 1] = 0;
		LogString(line);
	}

	lastTotal = total;
	levelSeen = netGameData.coopCampaignLevel;
}

// follow=: once a second, the named thing's place and state, so that a log shows whether it moved, and when. It's looked for afresh each time,
// because a level that starts again makes all its things again. #126: a facehugger floating in a locker, which a switch should wake.
static void FollowTheNamedThing()
{
	static DWORD firstAt = 0;
	static DWORD lastSaid = 0;

	if (plan.follow[0] == 0 || !AvP.MainLoopRunning)
	{
		return;
	}

	DWORD const now = Platform_TickCount();

	if (firstAt == 0)
	{
		firstAt = now;
	}

	if (lastSaid != 0 && now - lastSaid < 1000)
	{
		return;
	}

	lastSaid = now;

	STRATEGYBLOCK const *const thing = HudsonStrategies_Find(plan.follow);
	char line[400] = { 0 };

	if (!thing)
	{
		_snprintf(line, sizeof(line) - 1, "follow: %lu s: there's no %s in the level now", (unsigned long)((now - firstAt) / 1000), plan.follow);
	}
	else if (!thing->DynPtr)
	{
		_snprintf(line, sizeof(line) - 1, "follow: %lu s: %s, which has no place of its own: %s", (unsigned long)((now - firstAt) / 1000), HudsonStrategies_Title(thing).c_str(),
			HudsonStrategies_State(thing).c_str());
	}
	else
	{
		VECTORCH const at = thing->DynPtr->Position;

		_snprintf(line, sizeof(line) - 1, "follow: %lu s: %s at %d %d %d, in room %s: %s", (unsigned long)((now - firstAt) / 1000), HudsonStrategies_Title(thing).c_str(),
			at.vx, at.vy, at.vz, (thing->containingModule && thing->containingModule->name) ? thing->containingModule->name : "(none)", HudsonStrategies_State(thing).c_str());
	}

	LogString(line);
}

// A CARRIED OBJECT'S TRACK SOUND (added 2026-12-18 for the AvP port, AvP #468): where its track put the sound, beside where the object is drawn
// (its display block, which the follow pass puts where its parent carries it, avpx_parent.cpp), once a second at most. A run plays no sound
// (winmain.cpp switches it off), but the track still works out the place it would give it, and that place is what this says. An object far
// from him has no display block, and then only the sound's place is said
void Hudson_TrackSoundPlaced(STRATEGYBLOCK const *sb, VECTORCH const *place)
{
	static DWORD lastSaid = 0;

	if (!HudsonRunIsOn || !sb || !place || !AvPxParent_IsChild(sb))
	{
		return;
	}

	DWORD const now = Platform_TickCount();

	if (lastSaid != 0 && now - lastSaid < 1000)
	{
		return;
	}

	lastSaid = now;

	char line[400] = { 0 };

	if (sb->SBdptr)
	{
		VECTORCH const drawn = sb->SBdptr->ObWorld;
		double const dx = (double)place->vx - drawn.vx;
		double const dy = (double)place->vy - drawn.vy;
		double const dz = (double)place->vz - drawn.vz;

		_snprintf(line, sizeof(line) - 1, "track sound: %s: its track puts its sound at %d %d %d, and it is drawn at %d %d %d, %.0f mm apart",
			HudsonStrategies_Title(sb).c_str(), place->vx, place->vy, place->vz, drawn.vx, drawn.vy, drawn.vz, sqrt(dx * dx + dy * dy + dz * dz));
	}
	else
	{
		_snprintf(line, sizeof(line) - 1, "track sound: %s: its track puts its sound at %d %d %d; it isn't drawn now (far from him)", HudsonStrategies_Title(sb).c_str(),
			place->vx, place->vy, place->vz);
	}

	LogString(line);
}

// restartat= (added 2026-12-18 for the AvP port, AvP #468): that many seconds in, once in the run, the level starts again the way the in-game
// menu's Restart Level starts it (menus.cpp, AVPMENU_ELEMENT_RESTARTGAME: AvP.RestartLevel is set, and the main loop, winmain.cpp, calls
// RestartLevel once the frame is over). Dying asks for the same restart (pmove.cpp), so this is the restart with nobody dead. Single player
// only: the plan refuses it with net= (hudson_plan.cpp)
static void RestartIfItIsTime()
{
	static DWORD started = 0;
	static bool askedAlready = false;

	if (plan.restartAtSeconds == 0 || askedAlready)
	{
		return;
	}

	DWORD const now = Platform_TickCount();

	if (started == 0)
	{
		started = now;
	}

	if (now - started >= (DWORD)plan.restartAtSeconds * 1000)
	{
		askedAlready = true;
		LogString("hudson: the level starts again now, as the in-game menu's Restart Level starts it (restartat=)");
		AvP.RestartLevel = 1;
	}
}

// dieat=: once, when the time comes, kills the player outright. A pair's smoke test comes first, so the time is counted from after it.
static void DieIfItIsTime()
{
	static DWORD started = 0;
	static bool diedAlready = false;

	if (plan.dieAtSeconds == 0 || diedAlready)
	{
		return;
	}

	DWORD const now = Platform_TickCount();

	if (started == 0)
	{
		started = now;
	}

	// A pair's smoke test comes first
	if (plan.netMode != kHudsonNetNone && !smokeIsOver)
	{
		started = now;
		return;
	}

	if (now - started >= (DWORD)plan.dieAtSeconds * 1000)
	{
		diedAlready = true;
		LogString("hudson: he dies now, as dieat= asks");
		CauseDamageToObject(Player->ObStrategyBlock, &certainDeath, ONE_FIXED, NULL);
	}
}

// save= (added 2026-11-23 for the AvP port, for #294's round of runs): that many seconds in, once in the
// run, the game is asked to save the way the console's QUICKSAVE asks (game_commands.cpp: a request for the first slot), and the game's own
// frame carries it out (SaveGame, with every check of SaveGameAllowed: a run's level is started as the menus start one, so a save is allowed,
// unless he's dead or held by a facehugger). Once the request is carried out, whether it saved or refused, there is no request any more; then
// the slot's file is looked at, and its first block read and checked as the game's own loader checks a save slot (menus.cpp: the main
// header's type and size, and "AVPSAVE0", as SaveLevelHeader makes it). No clock is compared: the run's clear empties User_Profiles first
// (clear-run-folder.ps1), so a save there is this run's. The answers:
//   written       the file is there, its first block is the game's own, and no "<file>.new" is left beside it (save_file_write.h writes the
//                 new file first and then puts it in the old one's place)
//   not-a-save    a file is there, but its first block isn't the game's
//   new-file-left a "<file>.new" is still there: the new file was made but never put in place
//   not-written   no file there: the game refused or couldn't write it (its log and the screen say which)
//   no-file-name  the slot has no file name the game can use (GetFilenameForSaveSlot), so nothing could be written
//   asked         asked, and the run ended before the game carried it out
//   not-yet       the run ended before save='s time
extern void QuickSave();
// The game's own name for the file of save slot i, which it writes into filenamePtr. False if it has none.
extern BOOL GetFilenameForSaveSlot(int i, char *filenamePtr);

// THE SLOT'S FILE, LOOKED AT (save= and saveafterload=; moved out of SaveIfItIsTime 2026-12-22, unchanged): after a save request is carried out, the slot's file is
// read as the game's own loader reads a save slot (menus.cpp: the main header's type and size, and "AVPSAVE0"), and its name's last part kept, letters only. The
// answer is one of SaveIfItIsTime's list above (no-file-name, written, not-a-save, new-file-left, not-written).
static const char *SaveSlotFileSaid(int slot, char *fileName, size_t fileNameSize)
{
	char path[MAX_PATH] = { 0 };

	if (!GetFilenameForSaveSlot(slot, path) || path[0] == 0)
	{
		return "no-file-name";
	}

	// Its last part only: the folders before it are the player's, their Windows user name among them. The game writes this path with '/'
	// (GetSaveFolderPath and USER_PROFILES_PATH), so the last part starts after the last '\\' or '/', whichever there is (2026-12-01:
	// with only '\\' looked for, the whole path went into the result)
	const char *lastPart = path;

	for (const char *letter = path; *letter; letter++)
	{
		if (*letter == '\\' || *letter == '/')
		{
			lastPart = letter + 1;
		}
	}

	memset(fileName, 0, fileNameSize);
	strncpy(fileName, lastPart, fileNameSize - 1);

	// The name holds the profile's, which comes from language.txt's "New Profile" in a run's empty folder: game data, so outside input. It goes
	// into the result's key=value line and the log only as letters, digits, '.', '-' and '_', anything else (a space included) as '_'
	for (char *letter = fileName; *letter; letter++)
	{
		unsigned char const c = (unsigned char)*letter;

		if (!(isalnum(c) && c < 128) && c != '.' && c != '-' && c != '_')
		{
			*letter = '_';
		}
	}

	// Its first block, read as itself (a link put at the name is read as the link, never followed), and checked as the loader checks it
	bool there = false, theGamesOwn = false;
	HANDLE const saved = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OPEN_REPARSE_POINT, NULL);

	if (saved != INVALID_HANDLE_VALUE)
	{
		LEVEL_SAVE_BLOCK block;
		DWORD got = 0;

		there = true;
		// a stock level's first block, or a custom map's (AVPSAVE1, the map's name after the same numbers: AvP #419, 2026-12-08)
		theGamesOwn = ReadFile(saved, &block, sizeof(block), &got, NULL) && got == sizeof(block) && block.header.type == SaveBlock_MainHeader &&
			((block.header.size == sizeof(block) && strncmp(block.AvP_Save_String, "AVPSAVE0", 8) == 0) ||
			 (block.header.size == (int)sizeof(LEVEL_SAVE_BLOCK_CUSTOM) && strncmp(block.AvP_Save_String, "AVPSAVE1", 8) == 0));
		CloseHandle(saved);
	}

	bool const newFileLeft = GetFileAttributesA((std::string(path) + ".new").c_str()) != INVALID_FILE_ATTRIBUTES;

	return newFileLeft ? "new-file-left" : !there ? "not-written" : theGamesOwn ? "written" : "not-a-save";
}

// save=: does what the comment above describes, once: when the time comes, asks the game to save as the console's QUICKSAVE does, and when the game has carried it out, says what came of it.
static void SaveIfItIsTime()
{
	static DWORD started = 0;
	static int stage = 0;   // 0: waiting for its time; 1: asked, and the game hasn't carried it out yet; 2: said what came of it

	if (plan.saveAtSeconds == 0 || stage == 2)
	{
		return;
	}

	DWORD const now = Platform_TickCount();

	if (started == 0)
	{
		started = now;
	}

	if (stage == 0)
	{
		if (now - started < (DWORD)plan.saveAtSeconds * 1000)
		{
			return;
		}

		QuickSave();
		stage = 1;
		saveSaid = "asked";
		LogString("hudson: save: the game is asked to save now, as the console's QUICKSAVE asks (save=)");
		return;
	}

	if (SaveGameRequest != SAVELOAD_REQUEST_NONE)
	{
		return;
	}

	stage = 2;
	saveSaid = SaveSlotFileSaid(0, saveFileName, sizeof(saveFileName));

	if (strcmp(saveSaid, "no-file-name") == 0)
	{
		LogString("hudson: save: no-file-name, the slot has no file name the game can use, so nothing was written");
		return;
	}

	LogString(std::string("hudson: save: ") + saveSaid + ", " + saveFileName);
}

// loadat= (AvP #419; added 2026-12-08 for the AvP port): that many seconds in, once in the run, the game is asked to load the first slot the way
// the console's QUICKLOAD asks (game_commands.cpp), which save= wrote. The game's own frame carries it out (LoadSavedGame): on the same map it
// starts the level again and loads the save onto it, its level record held to the map's very file. The answers:
//   loaded      the load ended well (SaveGame_LoadsDone counted it)
//   not-loaded  asked and carried out, and it didn't end well: the log's "save:" lines say why
//   asked       asked, and the run ended before the game carried it out
//   not-yet     the run ended before loadat='s time
extern void QuickLoad();

// loadat=: does what the comment above describes, once: when the time comes, asks the game to load the first slot as the console's QUICKLOAD does, and when the game has carried it out, says what came of it.
static void LoadIfItIsTime()
{
	static DWORD started = 0;
	static int stage = 0;   // 0: waiting for its time; 1: asked; 2: said what came of it
	static int loadsBefore = 0;

	if ((plan.loadAtSeconds == 0 && !plan.loadAtStart) || stage == 2)
	{
		return;
	}

	DWORD const now = Platform_TickCount();

	if (started == 0)
	{
		started = now;
	}

	if (stage == 0)
	{
		// loadatstart= waits for no seconds: the first call asks, and the game carries it out at its first frame (LoadSavedGame holds the request until then)
		if (!plan.loadAtStart && now - started < (DWORD)plan.loadAtSeconds * 1000)
		{
			return;
		}

		loadsBefore = SaveGame_LoadsDone();
		QuickLoad();
		stage = 1;
		loadSaid = "asked";
		LogString(plan.loadAtStart ? "hudson: load: the game is asked to load the first slot at the start, as the menu's Load asks (loadatstart=)" : "hudson: load: the game is asked to load the first slot now, as the console's QUICKLOAD asks (loadat=)");
		return;
	}

	if (LoadGameRequest != SAVELOAD_REQUEST_NONE)
	{
		return;
	}

	stage = 2;
	loadSaid = SaveGame_LoadsDone() > loadsBefore ? "loaded" : "not-loaded";
	loadEndedAt = Platform_TickCount();
	LogString(std::string("hudson: load: ") + loadSaid);
}

// saveafterload= (added 2026-12-22 for the AvP port, saves everywhere): that many seconds after loadat='s load has ended, once in the run, a second save, into
// the SECOND slot (the console's SAVE 2 asks the same way, game_commands.cpp): a file of its own, so it never writes over save='s file, which a test may have
// swapped for another build's save before loadat=. So the state a load made can be read, and compared with the save it loaded. Only after a load that ended
// well: the answers are SaveIfItIsTime's list (its file looked at the same way), and also
//   no-load     loadat='s load didn't end well (load= says not-loaded), so there is nothing to compare and nothing is saved
//   asked       asked, and the run ended before the game carried it out
//   not-yet     the run ended before its time
static void SaveAfterLoadIfItIsTime()
{
	static int stage = 0;   // 0: waiting for the load and then its time; 1: asked; 2: said what came of it

	if (plan.saveAfterLoadSeconds == 0 || stage == 2 || loadEndedAt == 0)
	{
		return;
	}

	if (stage == 0)
	{
		if (strcmp(loadSaid, "loaded") != 0)
		{
			stage = 2;
			saveAfterLoadSaid = "no-load";
			LogString("hudson: saveafterload: no-load, loadat='s load didn't end well, so nothing is saved after it");
			return;
		}

		if (Platform_TickCount() - loadEndedAt < (DWORD)plan.saveAfterLoadSeconds * 1000)
		{
			return;
		}

		SaveGameRequest = 1;   // the second slot (slot numbers start at 0: QuickSave asks for 0)
		stage = 1;
		saveAfterLoadSaid = "asked";
		LogString("hudson: saveafterload: the game is asked to save into the second slot now (saveafterload=)");
		return;
	}

	if (SaveGameRequest != SAVELOAD_REQUEST_NONE)
	{
		return;
	}

	stage = 2;
	saveAfterLoadSaid = SaveSlotFileSaid(1, saveAfterLoadFileName, sizeof(saveAfterLoadFileName));
	LogString(std::string("hudson: saveafterload: ") + saveAfterLoadSaid + ", " + saveAfterLoadFileName);
}

// meetsagain=: with meets=yes, where he is and the room he's in are said a second time, that many seconds after the first frame's
// reading, once in the run. The first reading is on the first frame, where the level put him down; this one is where he stands once he
// has had time to fall, so a start placed in the air or over nothing reads differently. For the mapper's journey: a start placed in the
// editor, then played. Added 2026-11-18 for the AvP port.
static void SayWhereHeIsAgainIfItIsTime()
{
	static DWORD started = 0;
	static bool saidAlready = false;

	if (plan.meetsAgainSeconds == 0 || saidAlready)
	{
		return;
	}

	DWORD const now = Platform_TickCount();

	if (started == 0)
	{
		started = now;
	}

	if (now - started >= (DWORD)plan.meetsAgainSeconds * 1000)
	{
		STRATEGYBLOCK *const block = Player ? Player->ObStrategyBlock : NULL;

		// With no one to read, he is read on the next frame he is there
		if (!block || !block->DynPtr)
		{
			return;
		}

		saidAlready = true;

		char line[300];
		MODULE const *const room = block->containingModule;

		_snprintf(line, sizeof(line) - 1, "meets-again: he's at %d %d %d", block->DynPtr->Position.vx, block->DynPtr->Position.vy, block->DynPtr->Position.vz);
		line[sizeof(line) - 1] = 0;
		LogString(line);

		_snprintf(line, sizeof(line) - 1, "meets-again: he's in room %s", room && room->name ? room->name : "(none)");
		line[sizeof(line) - 1] = 0;
		LogString(line);

		_snprintf(line, sizeof(line) - 1, "meets-again: health %d, %d seconds in", block->SBDamageBlock.Health, plan.meetsAgainSeconds);
		line[sizeof(line) - 1] = 0;
		LogString(line);
	}
}

// listplace= with coopend=: in a skirmish, the level's end is reached this long in, on each level
static void ReachTheEndIfItIsTime()
{
	static DWORD started = 0;
	static int levelSeen = -1;

	if (plan.coopEndSeconds == 0 || (!plan.listPlaceAsked && !plan.customMap[0]))
	{
		return;
	}

	DWORD const now = Platform_TickCount();

	if (levelSeen != netGameData.coopCampaignLevel || started == 0)
	{
		levelSeen = netGameData.coopCampaignLevel;
		started = now;
	}

	if ((now - started) / 1000 >= (DWORD)plan.coopEndSeconds)
	{
		LogString("hudson: this level's end has been reached, as coopend= asks");
		AvP.LevelCompleted = 1;
		started = now;
	}

	// Nobody is here to press a key on the statistics page, so after a moment this does what that key does
	static int framesOnThePage = 0;

	if (plan.customMap[0] && AvP.LevelCompleted && ++framesOnThePage == 120)
	{
		LogString("hudson: custommap: the statistics page is over");
		AvP.MainLoopRunning = 0;
	}
}

// fps=: wait until the next frame is due. HudsonNextFrameDue says when that is, and why.
static void HoldToTheFrameRate()
{
	static int64_t ticksEachSecond = 0, frameDue = 0;

	if (plan.framesPerSecond <= 0)
	{
		return;
	}

	if (ticksEachSecond == 0)
	{
		ticksEachSecond = Platform_TicksPerSecond();
		frameDue = Platform_Ticks();
	}

	LONGLONG const ticksEachFrame = ticksEachSecond / plan.framesPerSecond;
	int64_t now;

	now = Platform_Ticks();
	frameDue = HudsonNextFrameDue(frameDue, now, ticksEachFrame);

	while (now < frameDue)
	{
		Platform_Sleep(1);
		now = Platform_Ticks();
	}
}

// How fast this run really went, because that isn't always what it asked for. A gap of a second or more is a level loading or a film playing, not the game running, so it doesn't count.
static LONGLONG ticksPlaying = 0;
// How many frames the frame-rate count has timed.
static LONG framesTimed = 0;
// How many ticks of the fast clock make one second, for the frame-rate count, or 0 until the first frame has set it.
static LONGLONG ticksEachSecondForTheRate = 0;

// Adds the time of this frame to the frame-rate count, unless the gap since the last was a second or more.
static void NoteHowFastThisFrameWent()
{
	static int64_t lastFrame = 0;
	int64_t now;

	if (ticksEachSecondForTheRate == 0)
	{
		int64_t ticks;

		ticks = Platform_TicksPerSecond();
		ticksEachSecondForTheRate = ticks;
		lastFrame = Platform_Ticks();
		return;
	}

	now = Platform_Ticks();

	if (now - lastFrame < ticksEachSecondForTheRate)
	{
		ticksPlaying += now - lastFrame;
		framesTimed++;
	}

	lastFrame = now;
}

// The frames each second this run has averaged, leaving out any gap of a second or more (a level loading or a film playing), or 0 before any were timed. Declared here, defined further down.
static double FramesEachSecondReached()
{
	return ticksPlaying > 0 ? (double)framesTimed * (double)ticksEachSecondForTheRate / (double)ticksPlaying : 0.0;
}

// ghostlog=yes: what each NPC really is on the host, what the host last sent about it, and what the joiner's ghost of it
// has and last got. Each machine says so once a second, and at once if its animation, its cloak or whether it's alive
// changes. tools/hudson/ghost-compare.js lines the two logs up and lists where they differ. The time is the Windows clock,
// which is the same for both games only because a pair run has them on one machine.
struct GhostLogEntry
{
	NETMESSAGE_NPCSTATE message;
	int messages;
	DWORD messageAt;
	DWORD lastLine;
	int lastSequence, lastSubSequence;
	bool lastAlive, lastCloaked, here;
	int lastBeams;
};

// What the ghost log knows of each NPC, by the number the messages use for it.
static std::map<int, GhostLogEntry> ghostLogEntries;

// The most NPCs the ghost log keeps over a whole run. Every NPC the host names gets one, and the host is another machine, so a hostile
// one could keep naming new ones for ever. Once this many are kept, a new one isn't, and the log says so once. A whole level has a few
// hundred at the very most.
static const size_t kGhostLogMostNpcs = 4096;

// The ghost log's entry for this NPC, made if it's new. Null if it's new and the log already holds kGhostLogMostNpcs.
static GhostLogEntry *GhostLogEntryFor(int guid)
{
	const auto found = ghostLogEntries.find(guid);

	if (found != ghostLogEntries.end())
	{
		return &found->second;
	}

	if (ghostLogEntries.size() >= kGhostLogMostNpcs)
	{
		static bool saidItsFull = false;

		if (!saidItsFull)
		{
			saidItsFull = true;
			LogString("ghostlog: full, with " + std::to_string(kGhostLogMostNpcs) + " NPCs, so no more are logged");
		}

		return NULL;
	}

	GhostLogEntry fresh;

	memset(&fresh, 0, sizeof(fresh));
	fresh.lastSequence = -1;
	return &ghostLogEntries.insert(std::make_pair(guid, fresh)).first->second;
}

// Called for each message: sent on the host, and arrived on the joiner
// A thing a queen throws, on the host when it's sent and on the others when it arrives. The name has no end to it, so the log gives its number.
// The name is a whole 8-byte name, said in the type, so the compiler won't let anything shorter in. On a joiner it came from the other
// machine: its last four bytes are copied out as a number, which reads nothing outside it whatever they hold.
void Hudson_GhostLogThrownObject(char const (&name)[SB_NAME_LENGTH], int x, int y, int z)
{
	if (!HudsonRunIsOn || !plan.ghostLog)
	{
		return;
	}

	char line[120];
	int number = 0;

	static_assert(SB_NAME_LENGTH == 4 + sizeof(number), "a name is four bytes and then its number");
	memcpy(&number, &name[4], sizeof(number));
	_snprintf(line, sizeof(line) - 1, "thrownlog: t=%lu id=%d x=%d y=%d z=%d", (unsigned long)Platform_Milliseconds(), number, x, y, z);
	line[sizeof(line) - 1] = 0;
	LogString(line);
}

// ghostlog=yes: keeps the last message about an NPC and when it came, so each line can say what the host last sent. Nothing is kept for a new NPC once the log holds kGhostLogMostNpcs.
void Hudson_GhostLogMessage(NETMESSAGE_NPCSTATE const *message)
{
	if (!HudsonRunIsOn || !plan.ghostLog)
	{
		return;
	}

	GhostLogEntry *const entry = GhostLogEntryFor(message->Guid);

	// The log is full (kGhostLogMostNpcs), and this is a new one
	if (!entry)
	{
		return;
	}

	entry->message = *message;
	entry->messages++;
	entry->messageAt = Platform_Milliseconds();
}

// ghostlog=yes: says in the log, at once, that a death was sent for an NPC, with its code, time and gibbing.
void Hudson_GhostLogDeath(int guid, int deathCode, int deathTime, int gibbFactor)
{
	if (!HudsonRunIsOn || !plan.ghostLog)
	{
		return;
	}

	char line[160];

	_snprintf(line, sizeof(line) - 1, "ghostlog: t=%lu id=%d death=1 code=%d time=%d gibb=%d", (unsigned long)Platform_Milliseconds(), guid, deathCode, deathTime, gibbFactor);
	line[sizeof(line) - 1] = 0;
	LogString(line);
}

// The number the messages use for this block, or false if this isn't one the log is about. A real NPC and its corpse
// have it in their name, and a ghost holds it as the other machine's object number.
extern int Hugger_IsDyingForTheNetwork(STRATEGYBLOCK *sbPtr);

// The number the messages use for this block, whether it is alive, its model and its cloak. False when the block is not one the log is about. A real NPC and its corpse have the number in their name, and a ghost holds it as the other machine's object number.
static bool GhostLogNumberOf(STRATEGYBLOCK const *block, int *guid, bool *alive, HMODELCONTROLLER **model, int *cloak)
{
	extern HMODELCONTROLLER *Npc_HModelController(STRATEGYBLOCK *sbPtr);

	if (block->I_SBtype == I_BehaviourNetGhost)
	{
		NETGHOSTDATABLOCK *const ghost = (NETGHOSTDATABLOCK *)block->SBdataptr;
		bool const isACorpse = ghost->type == I_BehaviourNetCorpse;

		// An alien's ghost has older messages of its own, so its lines have no message in them
		AVP_BEHAVIOUR_TYPE const kind = isACorpse ? (AVP_BEHAVIOUR_TYPE)ghost->subtype : ghost->type;

		if (!NpcGhosts_TypeIsAnNpc(kind) && kind != I_BehaviourAlien)
		{
			return false;
		}

		*guid = ghost->playerObjectId;
		*alive = !isACorpse;
		*model = &ghost->HModelController;
		*cloak = ghost->CloakingEffectiveness;
		return true;
	}

	*guid = *((int const *)&block->SBname[4]);

	// Only one that's been sent, or an alien near enough to be. Anything else in the level has a name too, and a number that means nothing here.
	if (ghostLogEntries.find(*guid) == ghostLogEntries.end() && !(block->I_SBtype == I_BehaviourAlien && block->SBdptr))
	{
		return false;
	}

	if (block->I_SBtype == I_BehaviourNetCorpse)
	{
		*alive = false;
		*model = &((NETCORPSEDATABLOCK *)block->SBdataptr)->HModelController;
		*cloak = 0;
		return true;
	}

	if (!NpcGhosts_TypeIsAnNpc(block->I_SBtype) && block->I_SBtype != I_BehaviourAlien)
	{
		return false;
	}

	*alive = true;

	// A facehugger or sentry gun stays what it is while it dies, instead of turning into a corpse, so its kind doesn't say it's dead
	if (block->I_SBtype == I_BehaviourFaceHugger && Hugger_IsDyingForTheNetwork(const_cast<STRATEGYBLOCK *>(block)))
	{
		*alive = false;
	}
	else if (block->I_SBtype == I_BehaviourAutoGun && ((AUTOGUN_STATUS_BLOCK const *)block->SBdataptr)->behaviourState == I_disabled)
	{
		*alive = false;
	}

	*model = Npc_HModelController(const_cast<STRATEGYBLOCK *>(block));
	*cloak = block->I_SBtype == I_BehaviourPredator ? ((PREDATOR_STATUS_BLOCK const *)block->SBdataptr)->CloakingEffectiveness : 0;
	return true;
}

// Whether this run writes the ghost log, and with it each lift's liftlog line (below). The walker's own lift line steps aside then.
bool Hudson_GhostLogIsOn()
{
	return HudsonRunIsOn && plan.ghostLog;
}

// ghostlog=yes: each frame, says what each NPC really is on the host, what the host last said of it, and what the joiner's ghost of it is.
static void Hudson_GhostLogEachFrame()
{
	extern DISPLAYBLOCK *OnScreenBlockList[];
	extern int NumOnScreenBlocks;

	if (!plan.ghostLog)
	{
		return;
	}

	DWORD const now = Platform_Milliseconds();
	static std::map<int, DWORD> seenAt;

	for (int i = 0; i < NumActiveStBlocks; i++)
	{
		STRATEGYBLOCK *const block = ActiveStBlockList[i];
		int guid = 0, cloak = 0;
		bool alive = false;
		HMODELCONTROLLER *model = NULL;

		if (!block || !block->SBdataptr || !block->DynPtr || !GhostLogNumberOf(block, &guid, &alive, &model, &cloak))
		{
			continue;
		}

		GhostLogEntry *const kept = GhostLogEntryFor(guid);

		// The log is full (kGhostLogMostNpcs), and this is a new one. It isn't put in seenAt either, so that stays as small.
		if (!kept)
		{
			continue;
		}

		GhostLogEntry &entry = *kept;
		int const sequence = model ? model->Sequence_Type : -1;
		int const subSequence = model ? model->Sub_Sequence : -1;
		int const beams = NpcGhosts_XenoBeamsOf(block);
		bool const changed = !entry.here || beams != entry.lastBeams || sequence != entry.lastSequence || subSequence != entry.lastSubSequence || alive != entry.lastAlive || (cloak != 0) != entry.lastCloaked;

		seenAt[guid] = now;

		if (!changed && now - entry.lastLine < 1000)
		{
			continue;
		}

		bool onMyScreen = false;

		for (int j = 0; j < NumOnScreenBlocks && block->SBdptr; j++)
		{
			onMyScreen = onMyScreen || OnScreenBlockList[j] == block->SBdptr;
		}

		DYNAMICSBLOCK const *const body = block->DynPtr;
		NETMESSAGE_NPCSTATE const &sent = entry.message;
		char line[460];

		_snprintf(line, sizeof(line) - 1, "ghostlog: t=%lu id=%d type=%d alive=%d x=%d y=%d z=%d yaw=%d seq=%d sub=%d seqtime=%d cloak=%d seqok=%d beams=%d health=%d drawn=%d screen=%d age=%lu sent=%d mx=%d my=%d mz=%d myaw=%d mseq=%d msub=%d mcloak=%d mflags=%d mmodel=%d mkind=%d",
			(unsigned long)now, guid, (int)block->I_SBtype, alive ? 1 : 0, body->Position.vx, body->Position.vy, body->Position.vz, body->OrientEuler.EulerY,
			sequence, subSequence, model ? model->sequence_timer : -1, cloak, model && !HModelSequence_Exists(model, sequence, subSequence) ? 0 : 1, beams, block->SBDamageBlock.Health >> 16, block->SBdptr ? 1 : 0, onMyScreen ? 1 : 0,
			entry.messages ? (unsigned long)(now - entry.messageAt) : 0UL, entry.messages,
			(int)sent.xPos, (int)sent.yPos, (int)sent.zPos, (int)sent.yOrient, (int)sent.sequence_type, (int)sent.sub_sequence, (int)sent.extra1, (int)sent.flags, (int)sent.model, (int)sent.kind);
		line[sizeof(line) - 1] = 0;
		LogString(line);

		entry.lastLine = now;
		entry.lastSequence = sequence;
		entry.lastSubSequence = subSequence;
		entry.lastAlive = alive;
		entry.lastCloaked = cloak != 0;
		entry.lastBeams = beams;
		entry.here = true;
	}

	// One that was here and isn't now
	for (std::map<int, GhostLogEntry>::iterator it = ghostLogEntries.begin(); it != ghostLogEntries.end(); ++it)
	{
		// find, not [], which would add every one asked about
		const auto seen = seenAt.find(it->first);

		if (it->second.here && (seen == seenAt.end() || seen->second != now))
		{
			char line[80];

			it->second.here = false;
			_snprintf(line, sizeof(line) - 1, "ghostlog: t=%lu id=%d gone=1", (unsigned long)now, it->first);
			line[sizeof(line) - 1] = 0;
			LogString(line);
		}
	}

	// One line for each platform lift, when its state changes and once a second, in the form agreed with the walking test so the reader
	// has one source: its name as 16 hex characters (it's binary), the car's height, its state (0 at rest, 1 about to move, 2 going
	// up, 3 going down), the end it's going to or resting at, and how many lift sync messages this machine has sent (the host) or
	// had (a joiner). -1 is a game without the lift sync.
	static std::map<std::string, std::pair<int, DWORD>> liftSaid;

	for (int i = 0; i < NumActiveStBlocks; i++)
	{
		STRATEGYBLOCK *const lift = ActiveStBlockList[i];

		if (lift->I_SBtype != I_BehaviourPlatform || !lift->SBdataptr || !lift->DynPtr)
		{
			continue;
		}

		PLATFORMLIFT_BEHAVIOUR_BLOCK const *const data = (PLATFORMLIFT_BEHAVIOUR_BLOCK *)lift->SBdataptr;
		std::pair<int, DWORD> &said = liftSaid[std::string(lift->SBname, SB_NAME_LENGTH)];

		if (said.second != 0 && said.first == (int)data->state && now - said.second < 1000)
		{
			continue;
		}

		said.first = (int)data->state;
		said.second = now;

		char name[2 * SB_NAME_LENGTH + 1];
		char line[160];

		for (int k = 0; k < SB_NAME_LENGTH; k++)
		{
			_snprintf(name + 2 * k, 3, "%02x", (unsigned char)lift->SBname[k]);
		}

		name[2 * SB_NAME_LENGTH] = 0;
		_snprintf(line, sizeof(line) - 1, "liftlog: t=%lu name=%s y=%d state=%d end=%s sent=%d", (unsigned long)now, name, lift->DynPtr->Position.vy,
			(int)data->state, PlatformLift_EndItsGoingTo(lift) == 0 ? "up" : "down", AvP.Network != I_No_Network && SameAsSinglePlayer() ? data->syncMessages : -1);
		line[sizeof(line) - 1] = 0;
		LogString(line);
	}
}

// A fight's lines come from the player's input, and a dead player has none, so the lines just stop. This says what happened, once each time this player goes from alive to dead.
static void Hudson_BotFightSayWhenThePlayerDies(LONG framesSoFar)
{
	static bool wasAlive = false;

	if ((plan.botFight == kHudsonBotFightNone && plan.rateTest == kHudsonRateTestNone) || !Player || !Player->ObStrategyBlock || !Player->ObStrategyBlock->SBdataptr)
	{
		return;
	}

	bool const isAlive = ((PLAYER_STATUS *)Player->ObStrategyBlock->SBdataptr)->IsAlive != 0;

	if (wasAlive && !isAlive)
	{
		char line[128];

		_snprintf(line, sizeof(line) - 1, "botfight: this player has died, at frame %ld", framesSoFar);
		line[sizeof(line) - 1] = 0;
		LogString(line);
	}

	wasAlive = isAlive;
}

// look=: Whether a fight aimed this player on this frame, so that the look leaves him alone.
static bool aimedThisFrame = false;

// Called at the end of each frame of the level. Holds the run to its frame rate, times the frame, and then does what the plan has due at the end of a frame.
void Hudson_EndOfFrame()
{
	if (!HudsonRunIsOn)
	{
		return;
	}

	HoldToTheFrameRate();
	NoteHowFastThisFrameWent();

	// answer=: a player asks to join, and this host answers as a player does: the menu Esc brings up, which shows the answer rows and the
	// check code. menus.cpp presses the row once they've been up answerafter= seconds. Added 2026-11-09 for the AvP port.
	if (plan.answerPress != kHudsonAnswerNone && !InGameMenusAreRunning())
	{
		char name[64];
		int seconds = 0;

		if (OnlineHost_AskWaiting(name, sizeof(name), &seconds))
		{
			LogString("hudson: a player asks to join, so the host opens its menu to answer, as a player presses Esc");
			AvP_TriggerInGameMenus();
		}
	}

	LONG const done = InterlockedIncrement(&framesDone);

	if (done == 1 && customMapPlace >= 0)
	{
		customMapStage = "inlevel";
	}

	// THE LEVEL'S FIRST FRAME, timed from the run's start: what the level's start came to in all (its stages' own lines say what each took), so a start that
	// grows is measured, not guessed. Once a run: a level started again later is not timed
	if (done == 1)
	{
		char line[160] = { 0 };

		_snprintf(line, sizeof(line) - 1, "hudson: the level's first frame is drawn %.1f s after the run started", (double)(Platform_TickCount() - startedAt) / 1000.0);
		LogString(line);
	}

	Hudson_BotFightSayWhenThePlayerDies(done);
	Hudson_GhostLogEachFrame();

	// Each level says what it holds, once it has settled: see HudsonStrategies_SayTheCounts. A campaign's next level says so again.
	{
		static int levelWeSaidItFor = -1;
		static LONG framesAtTheLevelsStart = 0;

		if (levelWeSaidItFor != netGameData.coopCampaignLevel)
		{
			levelWeSaidItFor = netGameData.coopCampaignLevel;
			framesAtTheLevelsStart = done;
		}

		if (done - framesAtTheLevelsStart == kFramesBeforeTheCounts)
		{
			HudsonStrategies_SayTheCounts();
		}

		HudsonStrategies_NoteTheCrowd();
	}

	// On the first frame, before anything has had time to wander off or be made
	if (plan.meets && done == 1)
	{
		SayWhatThePlayerMeets("meets: ");
	}

	if (plan.meets)
	{
		SayIfHisAmmunitionChanged();
	}

	DieIfItIsTime();
	FollowTheNamedThing();
	ReachTheEndIfItIsTime();
	SayWhereHeIsAgainIfItIsTime();
	SaveIfItIsTime();
	LoadIfItIsTime();
	SaveAfterLoadIfItIsTime();
	RestartIfItIsTime();

	// After dying, in single player or in the mode that plays like it: the same lines, for comparing with the first
	if (levelStartedAgain)
	{
		levelStartedAgain = false;
		Hudson_SmokeTestStartsAgain();

		if (plan.meets)
		{
			SayWhatThePlayerMeets("meets-after-dying: ");

			// With someone else in the game it goes on for a while: the other machine has to start again too and say
			// so, and each should see the other back in the level. The one who joined stops first, so that neither
			// run is cut short by the other leaving.
			// A walk ends the run itself, once it has looked
			if (!plan.walkSaid)
			{
				endAfterLookingAt = Platform_TickCount() + (plan.netMode == kHudsonNetHost ? 15000 : plan.netMode == kHudsonNetJoin ? 8000 : 0);
			}
		}
	}

	if (endAfterLookingAt != 0 && Platform_TickCount() >= endAfterLookingAt)
	{
		endAfterLookingAt = 0;
		EndTheLevel("the level started again after he died, and it's been looked at again", kHudsonExitFinished);
	}

	// On the next level of a campaign, once it's really here. The number changes as the old one stops, a frame before
	// that level is unloaded and long before the new one is.
	{
		static int campaignLevelSeen = -1;

		if (plan.meets && netGameData.coopCampaign != kCampaignNone && netGameData.coopCampaignLevel != campaignLevelSeen && AvP.MainLoopRunning && !Coop_LevelChangeIsDue())
		{
			if (campaignLevelSeen >= 0)
			{
				SayWhatThePlayerMeets("meets-on-next-level: ");
			}

			campaignLevelSeen = netGameData.coopCampaignLevel;
		}
	}

	if (GetForegroundWindow() == hWndMain)
	{
		InterlockedIncrement(&framesWithTheFocus);
	}

	if (levelHasEnded)
	{
		return;
	}

	if (plan.play)
	{
		const char *howItEnded = "";
		int const playEnded = HudsonPlay_EndOfFrame(&howItEnded);

		if (playEnded != 0)
		{
			EndTheLevel(howItEnded, playEnded);
			return;
		}
	}

// Through the same call as the key. Every frame, in case anything turned it off, or on.
	{
		bool const wanted = plan.lampOn || (plan.lampBlink && (Platform_TickCount() / 1500) % 2 == 0);

		if (wanted != ShoulderLamp_IsOn())
		{
			ShoulderLamp_Toggle();
		}

		ShoulderLamp_SetRealLightWanted(plan.lampReal);

		// lampsize=: a scale on the cone's size, as LAMPSPOTSIZE takes it (Modified 2026-12-21 for the AvP port: it was a part of the screen's height, and the alien films had 0.35, the most it went to)
		if (plan.lampSizeHundredths != 0)
		{
			ShoulderLamp_SetSpotSize(plan.lampSizeHundredths / 100.0);
		}

		// lampauto=: LAMPAUTOBYRANGE's knob for the run (added 2026-12-21 for the AvP port). Before lampcone=, lamphalf= and lamprange=, so any of those asked as well wins
		if (plan.lampAuto != 0.0)
		{
			ShoulderLamp_SetAutoByRange(plan.lampAuto);
		}

		// lampcone=: the lamp's cone for the run, as LAMPCONE takes it (added 2026-12-21 for the AvP port)
		if (plan.lampConeInside != 0.0)
		{
			ShoulderLamp_SetCone(plan.lampConeInside, plan.lampConeOutside);
		}

		// lamphalf=: how far the lamp's light carries for the run, as LAMPHALFDISTANCE takes it (added 2026-12-21 for the AvP port)
		if (plan.lampHalfDistance != 0.0)
		{
			ShoulderLamp_SetHalfDistance(plan.lampHalfDistance);
		}

		// lamprange=: how far the lamp reaches for the run, as LAMPRANGE takes it (added 2026-12-21 for the AvP port)
		if (plan.lampRange != 0.0)
		{
			ShoulderLamp_SetRange(plan.lampRange);
		}

		if (plan.lampWide)
		{
			ShoulderLamp_SetPlaceFromEyes(kHudsonLampWideAcross, kHudsonLampWideUp, 0.0f);
		}
	}

	if (plan.showWindow)
	{
		// It's asked again once the level is up, because whatever started the game may have come back in front while it loaded. After that it's left alone, because it may be someone's choice.
		if (done == 1)
		{
			Hudson_BringTheWindowForward();
		}

		if (done == 1 || done == 60 || done == 600 || done == 6000)
		{
			SayWhereTheWindowIs(done);
		}
	}

	// Every frame, in case anything in the game has its own idea
	if (plan.brightWorld && AvP.Network == I_No_Network)
	{
		DrawFullBright = 1;
	}

	InterlockedExchange(&lightingDrawn, LightingReallyDrawn());
	InterlockedExchange(&shadowsDrawn, ShadowVolumesOn ? 1 : 0);
	InterlockedExchange(&staticFramesWithWalls, StaticScene_FramesWithWallsThisLevel());
	InterlockedExchange(&staticFramesAsked, StaticScene_FramesAskedThisLevel());

	if (done == 1 && !GotTheModeItAskedFor())
	{
		EndTheLevel("this machine can't draw the mode it was asked for", kHudsonExitModeNotThere);
		return;
	}

	// lanes=yes: the lane probe ends the run itself, its verdict written first (hudson_lanes.h)
	if (plan.lanes)
	{
		const char *howItEnded = "";
		int code = kHudsonExitFinished;

		if (HudsonLanes_EndOfFrame(done, &howItEnded, &code))
		{
			EndTheLevel(howItEnded, code);
		}

		return;
	}

	if (HudsonMarineIsOn)
	{
		WatchTheMarine(done);

		if (!levelHasEnded && done >= plan.frames)
		{
			EndTheLevel(plan.combatAlien ? HowTheFightRanOut() : "frames= ran out before he'd finished", kHudsonExitOutOfFrames);
		}
	}
	else if (done >= plan.frames)
	{
		EndTheLevel("it finished", kHudsonExitFinished);
	}
}

// play=yes: he plays the level himself. See hudson_play.h
static STRATEGYBLOCK *Hudson_NetOtherPlayer();

// Hudson on foot, when he has to cheat: moved the same way as any other run moves the player
void Hudson_MoveHimOnFoot(const VECTORCH &place)
{
	MoveThePlayerTo(place);
}

// ---- EVERY ALIEN THAT CAME FOR HIM, in a run where he plays a level himself (play=yes). Added 2026-11-11 for the
// AvP port, for #109's proof (the level's own aliens, as they wake near him, floor is lava against 1999). Each alien that takes
// him as its target gets lines of its own, by its own name (AlienWords), on the game's thread alone:
//   "came": the frame it first took him as its target, whether it was near (drawn, bh_near) or far (bh_far) then, and how far from him;
//   "first blow": its own first claw on him (Hudson_AlienStrikes says whose a claw is), seconds after "came", and its metres so far;
//   "so far": every 30 seconds while it comes for him, its metres on floor, wall and ceiling (by where its gravity points, as the watch
//   counts them), and its frames near and far;
//   "gone": once it's no longer in the game (killed, or taken away), the same, for the last time.
// A run can end between two lines; a reader takes each alien's last. The table holds the first kMostAliensComing; any after that are
// counted, and the count is said.
static int const kMostAliensComing = 64;
// How many seconds go between two "so far" lines about the same alien.
static int const kAlienComingSecondsBetweenLines = 30;

// What the run knows of one alien that came for him: its name (never a pointer, since the alien may be gone by the next frame), when it first took him as its target and whether it was near then, its first blow, and how far it went on each kind of surface.
struct AlienComing
{
	char name[SB_NAME_LENGTH];    // its own name: the table never keeps a pointer to an alien, which may be gone by the next frame
	LONG firstFrame;
	DWORD firstTargeted;
	DWORD firstBlow;              // 0 until its own first claw on him
	DWORD lastLine;
	bool nearAtFirst;
	int metresApartAtFirst;
	LONG nearFrames;
	LONG farFrames;
	LONG millimetres[3];          // by WatchSurface
	VECTORCH last;
	bool hasLast;
	bool seen;                    // in the game's list this frame
	bool gone;
};

// The table of the aliens that came for him, in the order they came. It holds the first kMostAliensComing.
static AlienComing aliensComing[kMostAliensComing];
// How many places of the table are in use.
static int aliensComingCount = 0;
// How many aliens came after the table was full. They are only counted, and the count is said.
static int aliensComingNotKept = 0;

// Finds the table's place for the alien of this name, or gives 0 when it has none.
static AlienComing *AlienComingNamed(const char *name)
{
	for (int i = 0; i < aliensComingCount; i++)
	{
		if (NAME_ISEQUAL(aliensComing[i].name, name))
		{
			return &aliensComing[i];
		}
	}

	return 0;
}

// Writes one line in the log about an alien that came for him: what happened (what says it), and the alien's own words. An alien that is gone is told by the first bytes of its name, in hex.
static void AlienComingLine(const AlienComing &coming, const STRATEGYBLOCK *alien, const char *what)
{
	char who[80] = "an alien";
	char line[400] = { 0 };

	if (alien)
	{
		AlienWords(alien, who, sizeof(who));
	}
	else
	{
		unsigned char const *const name = reinterpret_cast<unsigned char const *>(coming.name);
		_snprintf(who, sizeof(who) - 1, "alien %02x%02x%02x%02x%02x%02x%02x%02x", name[0], name[1], name[2], name[3], name[4], name[5], name[6], name[7]);
	}

	char blow[64] = "no blow of its own yet";

	if (coming.firstBlow)
	{
		_snprintf(blow, sizeof(blow) - 1, "its first blow %.1f s after it came", (coming.firstBlow - coming.firstTargeted) / 1000.0);
		blow[sizeof(blow) - 1] = 0;
	}

	_snprintf(line, sizeof(line) - 1, "hudson: %s %s at frame %ld: came for him at frame %ld, %s, %d m from him; %s; floor %.1f m, wall %.1f m, ceiling %.1f m; frames near %ld, far %ld",
		who, what, framesDone, coming.firstFrame, coming.nearAtFirst ? "near" : "far", coming.metresApartAtFirst, blow,
		coming.millimetres[kWatchFloor] / 1000.0, coming.millimetres[kWatchWall] / 1000.0, coming.millimetres[kWatchCeiling] / 1000.0,
		coming.nearFrames, coming.farFrames);
	LogString(line);
}

// Once a frame of play=yes, on the game's thread: every alien in the game, and those that have him as their target
static void TrackTheAliensComing(const STRATEGYBLOCK *him)
{
	if (!him)
	{
		return;
	}

	for (int i = 0; i < aliensComingCount; i++)
	{
		aliensComing[i].seen = false;
	}

	DWORD const now = Platform_TickCount();

	for (int i = 0; i < NumActiveStBlocks; i++)
	{
		STRATEGYBLOCK *const block = ActiveStBlockList[i];

		if (!block || block->I_SBtype != I_BehaviourAlien || !block->SBdataptr || !block->DynPtr)
		{
			continue;
		}

		ALIEN_STATUS_BLOCK const *const status = (const ALIEN_STATUS_BLOCK *)block->SBdataptr;
		bool const forHim = status->Target == him;
		AlienComing *coming = AlienComingNamed(block->SBname);

		if (!coming && forHim)
		{
			if (aliensComingCount >= kMostAliensComing)
			{
				aliensComingNotKept++;
				continue;
			}

			coming = &aliensComing[aliensComingCount++];
			memset(coming, 0, sizeof(*coming));
			memcpy(coming->name, block->SBname, sizeof(coming->name));
			coming->firstFrame = framesDone;
			coming->firstTargeted = now;
			coming->lastLine = now;
			coming->nearAtFirst = block->SBdptr != 0;
			VECTORCH apart = { him->DynPtr->Position.vx - block->DynPtr->Position.vx, him->DynPtr->Position.vy - block->DynPtr->Position.vy,
				him->DynPtr->Position.vz - block->DynPtr->Position.vz };
			coming->metresApartAtFirst = Approximate3dMagnitude(&apart) / 1000;
			AlienComingLine(*coming, block, "came");
		}

		if (!coming)
		{
			continue;
		}

		coming->seen = true;

		if (!forHim)
		{
			coming->hasLast = false;
			continue;
		}

		if (block->SBdptr)
		{
			coming->nearFrames++;
		}
		else
		{
			coming->farFrames++;
		}

		VECTORCH const here = block->DynPtr->Position;

		if (coming->hasLast)
		{
			VECTORCH moved = { here.vx - coming->last.vx, here.vy - coming->last.vy, here.vz - coming->last.vz };
			int const step = Approximate3dMagnitude(&moved);

			if (step < kWatchMostInAFrame)
			{
				coming->millimetres[SurfaceItsOn(block->DynPtr)] += step;
			}
		}

		coming->last = here;
		coming->hasLast = true;

		if (now - coming->lastLine >= (DWORD)kAlienComingSecondsBetweenLines * 1000u)
		{
			coming->lastLine = now;
			AlienComingLine(*coming, block, "so far");
		}
	}

	for (int i = 0; i < aliensComingCount; i++)
	{
		if (!aliensComing[i].seen && !aliensComing[i].gone)
		{
			aliensComing[i].gone = true;
			AlienComingLine(aliensComing[i], 0, "gone");
		}
	}

	static int notKeptSaid = 0;

	if (aliensComingNotKept > notKeptSaid)
	{
		notKeptSaid = aliensComingNotKept;
		char line[120] = { 0 };
		_snprintf(line, sizeof(line) - 1, "hudson: %d aliens came for him after the first %d, and aren't followed one by one", aliensComingNotKept, kMostAliensComing);
		LogString(line);
	}
}

// A claw on him in play=yes (Hudson_NoteDamage): the alien that struck it has its first blow, if it's one being followed
static void AlienComingStruck(const STRATEGYBLOCK *alien)
{
	AlienComing *const coming = AlienComingNamed(alien->SBname);

	if (coming && !coming->firstBlow)
	{
		coming->firstBlow = Platform_TickCount();
		AlienComingLine(*coming, alien, "first blow");
	}
}

// play=yes: the run plays the level itself, and this presses the player's keys for this frame. The game calls it straight after reading the real keys. It also keeps the table of the aliens that come for him.
void Hudson_PlayInput(void *playerStatus)
{
	if (!HudsonRunIsOn || !plan.play || levelHasEnded)
	{
		return;
	}

	// Every alien that comes for him, one by one (added 2026-11-11 for the AvP port)
	TrackTheAliensComing(Player ? Player->ObStrategyBlock : 0);

	static bool started = false;

	if (!started)
	{
		started = true;

		if (plan.playStepSeconds > 0)
		{
			HudsonPlay_SetStepSeconds(plan.playStepSeconds);
		}

		// flares=yes: a flare at an alien he sees coming (added 2026-11-20)
		HudsonPlay_ThrowFlares(plan.playFlares);

		// aimnearest=yes, holdground=yes: his view on the nearest alien, and he stands or backs off from one close ahead (added 2026-11-20)
		HudsonPlay_AimAtTheNearest(plan.playAimNearest);
		HudsonPlay_HoldHisGround(plan.playHoldGround);
		// crouchanywhere=yes: his grid has a place wherever he fits crouched (added 2026-11-20); before his grid is built
		HudsonPlay_CrouchAnywhere(plan.playCrouchAnywhere);
		// shootwithin= shootdelay=: he fires at an alien that has been close that long (added 2026-11-20)
		HudsonPlay_ShootWithin(plan.shootWithin, plan.shootDelay);
		// doorwalls=yes, ribbon=off (added 2026-11-20)
		HudsonPlay_DoorWalls(plan.playDoorWalls);
		HudsonPlay_RibbonOff(plan.playRibbonOff);
		// status=on: his one line on the screen (added 2026-11-20)
		HudsonPlay_ShowStatus(plan.playStatus);
		// rearguard=MM: he sprints his way and looks back at the close ones (added 2026-11-20)
		HudsonPlay_RearGuard(plan.rearGuard);

		if (plan.netMode == kHudsonNetJoin)
		{
			HudsonPlay_StartFollowing(LevelName);
		}
		else if (!HudsonPlay_Start(LevelName))
		{
			EndTheLevel("there's no list of steps for this level", kHudsonExitNoSuchRoute);
			return;
		}
	}

	STRATEGYBLOCK *const other = plan.netMode != kHudsonNetNone ? Hudson_NetOtherPlayer() : NULL;

	HudsonPlay_WatchTheLevel(other);

	// For a pair: one Hudson must wait for the other to spawn. Neither takes a step, fires or uses anything until the other's body is in his game and the two have looked at
	// each other, which is what the smoke test is. Each machine knows only its own look, so the other's can end a moment later. If the smoke test fails, or hasn't passed a minute after he could
	// first have set off, the run ends there with its own exit code: he never goes on alone.
	if (plan.netMode != kHudsonNetNone && !smokePassedThisLevel)
	{
		static const DWORD kMostWaitForTheOther = 60000;
		static DWORD waitingSince = 0;
		DWORD const now = Platform_TickCount();

		if (waitingSince == 0)
		{
			waitingSince = now;
			LogString("play: he waits for the other Hudson's body to come and for the two to look at each other, before he does anything");
		}

		if (smokeIsOver || now - waitingSince >= kMostWaitForTheOther)
		{
			char const *const why = smokeIsOver ? "the smoke test didn't pass, so he doesn't play on alone" : "a minute on, the other Hudson hasn't come and been seen, so he doesn't play on alone";

			LogErrorString(std::string("play: ") + why);
			EndTheLevel(why, kHudsonExitPlayAlone);
			return;
		}

		HudsonPlay_KeepHimAliveWhileHeWaits(playerStatus);
		return;
	}

	static bool saidTheyMet = false;

	if (!saidTheyMet && plan.netMode != kHudsonNetNone)
	{
		saidTheyMet = true;
		LogString("play: the other Hudson is here and the two have looked at each other, so he sets off");
	}

	if (plan.playGunSlot > 0)
	{
		HudsonPlay_HoldGun(plan.playGunSlot);
	}

	HudsonPlay_Input(playerStatus, other);
}

// True when this run is one of two games on this machine (net=host or net=join).
bool Hudson_NetIsOn()
{
	return HudsonRunIsOn && plan.netMode != kHudsonNetNone;
}


// coopwalk=yes: what ends each level, from tools/hudson/chains. A press happens on one machine, in turn, the way a player does it. A walk happens on both, as each tests the other's body itself. The log says what each step's object looks like on this machine, so the two logs can be compared. This fires the links: it doesn't play the level.
struct HudsonWalkStep
{
	std::string kind;
	std::string name;
	std::string why;
	std::vector<std::string> where;     // the rooms this step's thing is in
	std::vector<std::string> nearRooms; // the rooms it's only within 2 m of
};

// The steps of the level's own chain that a coopwalk=yes run fires one after another, read from the level's chain file.
static std::vector<HudsonWalkStep> walkSteps;
// Which of walkSteps is next.
static size_t walkAt = 0;
// When the next step is fired, by the tick clock.
static DWORD walkNextAt = 0;
// True once the walk has ended: every step fired and the level given its time to end by itself.
static bool walkEnded = false;
// When the walk began to wait for a step's route to be there, or 0 when it is not waiting.
static DWORD walkWaitingSince = 0;

// coopwalk=yes: reads this level's chain file into walkSteps and starts the clock, so that the first step comes 8 seconds in. Says how many steps the chain has.
static void Hudson_NetLoadWalk()
{
	walkSteps.clear();
	walkAt = 0;
	walkEnded = false;
	walkWaitingSince = 0;
	walkNextAt = Platform_TickCount() + 8000;

	std::string const path = std::string("HudsonChains\\") + LevelName + ".txt";

	// Which rooms join which. Without one, a step can't be checked, and the log says so.
	HudsonStrategies_LoadRoomList((std::string("HudsonChains\\") + LevelName + ".rooms").c_str());

	FILE *const file = avp_fopen(path.c_str(), "rb");

	if (!file)
	{
		LogString("walk: there's no chain file for this level: " + path);
		return;
	}

	// The whole file, with limits, as the other files of steps are read (2026-11-09: this was read a line at a time with no
	// limit on the whole, and a line too long for the buffer was cut, the rest of it read as a step of its own). One byte more than the
	// limit is read, so a file that's too big is seen to be, and refused for it; so is a line that's too long, rather than cut. The real files
	// are about 1 KB, with lines of at most about 250 characters: a room's name can be long, and a line can name many rooms.
	static const size_t kChainMostBytes = 64 * 1024;
	static const size_t kChainLongestLine = 3999;
	std::string all(kChainMostBytes + 1, '\0');

	all.resize(fread(&all[0], 1, all.size(), file));
	fclose(file);

	if (all.size() > kChainMostBytes)
	{
		LogString("walk: the chain file is longer than " + std::to_string(kChainMostBytes) + " bytes, so it's refused, and nothing is walked: " + path);
		return;
	}

	std::vector<std::string> nextWhere;
	std::vector<std::string> nextNear;
	size_t at = 0;

	while (at < all.size())
	{
		size_t end = all.find('\n', at);

		if (end == std::string::npos)
		{
			end = all.size();
		}

		std::string line = all.substr(at, end - at);

		at = end + 1;

		if (line.size() > kChainLongestLine)
		{
			walkSteps.clear();
			LogString("walk: a line of the chain file is longer than " + std::to_string(kChainLongestLine) + " characters, so it's refused, and nothing is walked: " + path);
			return;
		}

		while (!line.empty() && (line.back() == '\n' || line.back() == '\r' || line.back() == ' '))
		{
			line.pop_back();
		}

		if (line.empty() || line[0] == '#')
		{
			continue;
		}

		std::string::size_type const space = line.find(' ');

		if (space == std::string::npos)
		{
			continue;
		}

		// These two belong to the next step, and aren't steps
		std::string const firstWord = line.substr(0, space);

		if (firstWord == "where")
		{
			nextWhere = CoopReach_SplitNames(line.substr(space + 1));
			continue;
		}

		if (firstWord == "near")
		{
			nextNear = CoopReach_SplitNames(line.substr(space + 1));
			continue;
		}

		HudsonWalkStep step;

		step.kind = firstWord;
		step.name = line.substr(space + 1);
		step.where = nextWhere;
		step.nearRooms = nextNear;
		nextWhere.clear();
		nextNear.clear();

		std::string::size_type const bar = step.name.find(" | ");

		if (bar != std::string::npos)
		{
			step.why = step.name.substr(bar + 3);
			step.name = step.name.substr(0, bar);
		}

		walkSteps.push_back(step);
	}

	char line[120];

	_snprintf(line, sizeof(line) - 1, "walk: this level's chain has %d steps", (int)walkSteps.size());
	line[sizeof(line) - 1] = 0;
	LogString(line);
}

// coopwalk=yes: every 2 seconds fires the next step of the chain, one machine's turn after the other's. When every step is fired the level has 30 seconds to end by itself, and the log says whether it did.
static void Hudson_NetWalk()
{
	DWORD const now = Platform_TickCount();

	if (walkEnded || now < walkNextAt)
	{
		return;
	}

	walkNextAt = now + 2000;

	// A switch door is only open for about 4 seconds, so this comes before anything below can return
	HudsonStrategies_SpreadReach();

	// Chains have timers in them, and lifts that take a while, so the level gets this long to end by itself before this says it hasn't
	static const DWORD kWaitForAChainToFinish = 30000;
	static DWORD allFiredAt = 0;

	if (walkAt >= walkSteps.size() && allFiredAt == 0)
	{
		allFiredAt = now;
		LogString("walk: every step has been fired, and the level has 30 seconds to end by itself");
		return;
	}

	if (walkAt >= walkSteps.size() && now - allFiredAt < kWaitForAChainToFinish)
	{
		return;
	}

	if (walkAt >= walkSteps.size())
	{
		allFiredAt = 0;
		// The chain has been fired, and the level is still here
		walkEnded = true;
		LogString("walk: it hasn't ended by itself");

		if (plan.netMode == kHudsonNetHost)
		{
			LogString("walk: so the test ended it: this level did NOT finish by its own chain");
			AvP.LevelCompleted = 1;
		}

		return;
	}

	HudsonWalkStep const &step = walkSteps[walkAt];
	int const number = (int)walkAt;
	STRATEGYBLOCK *const target = HudsonStrategies_Find(step.name.c_str());
	bool const myTurn = (number % 2 == 0) == (plan.netMode == kHudsonNetHost);
	std::string what = "walk: step " + std::to_string(number) + " " + step.kind + " " + step.name;

	walkAt++;

	if (step.kind == "missing")
	{
		LogString(what + ": can't happen here: " + step.why);
		return;
	}

	if (step.kind == "self-running")
	{
		LogString(what + ": nothing to fire, it runs by itself");
		return;
	}

	if (step.kind == "end")
	{
		LogString(what + ": not fired: this is a check that the level ends by itself");
		return;
	}

	// Could a player have got here, through doors open on this machine? It only knows which rooms join and which doors are open, so its words are "a route exists", never that anyone walked. A level stopped by this is a different result from one whose chain didn't end.
	if (step.where.empty() && step.nearRooms.empty())
	{
		LogString(what + ": no where line");
	}
	else
	{
		bool routeExists = false;
		std::string const words = HudsonStrategies_AskReach(step.where, step.nearRooms, &routeExists);

		// A step fires 2 seconds after the one before, and what that one opens can take longer: chains have timers and lifts in
		// them, and the other machine hears a press a moment late. A player would wait for the door, so this does too, and it
		// only stops once the door has had as long as a chain gets to finish. It counts from the first time this step had no route.
		if (!routeExists && words != "no room list" && walkWaitingSince == 0)
		{
			walkWaitingSince = now;
			LogString(what + ": " + words + ", so it waits up to 30 seconds for that");
		}

		if (!routeExists && words != "no room list" && now - walkWaitingSince < kWaitForAChainToFinish)
		{
			walkAt--;
			return;
		}

		walkWaitingSince = 0;
		LogString(what + ": " + words);

		if (!routeExists && words != "no room list")
		{
			walkEnded = true;
			LogString("walk: a player couldn't get here on this machine, so the walk stops: " + words);

			if (plan.netMode == kHudsonNetHost)
			{
				LogString("walk: so the test ended it: this level stopped at a step no route reaches");
				AvP.LevelCompleted = 1;
			}

			return;
		}
	}

	if (!target)
	{
		LogString(what + ": nothing with that name on this machine");
		return;
	}

	std::string const before = HudsonStrategies_State(target);
	bool fired = false;

	if (step.kind == "press")
	{
		if (myTurn)
		{
			AddNetMsg_LOSRequestBinarySwitch(target);
			RequestState(target, 1, 0);
			fired = true;
		}
	}
	else if (step.kind == "walk")
	{
		RequestState(target, 1, 0);
		fired = true;
	}
	else if (step.kind == "pickup")
	{
		if (myTurn && target->I_SBtype == I_BehaviourInanimateObject)
		{
			RemovePickedUpObject(target);
			fired = true;
		}
	}
	else if (step.kind == "destroy" || step.kind == "kill")
	{
		if (plan.netMode == kHudsonNetHost)
		{
			CauseDamageToObject(target, &TemplateAmmo[AMMO_PLAYER_SHOTGUN].MaxDamage[AvP.Difficulty], ONE_FIXED * 1000, NULL);
			fired = true;
		}
	}

	LogString(what + (fired ? ": fired here, was " : ": left to the other machine, is ") + before);
}


// The game's connection (networking.cpp), for a test to send what an honest game never would.
extern ENetHost *HudsonTest_TheConnection();

// The bytes of a datagram ENet would read as a fragment of a huge unreliable message. It's what the second independent read of this code described: a small datagram that used to make the other end set aside 131 KB. The game's copy of ENet now refuses it, and a hostile run counts on that.
static void HudsonTest_SendBadFragments(int count)
{
	ENetHost *const host = HudsonTest_TheConnection();

	if (!host)
	{
		return;
	}

	ENetPeer *peer = NULL;

	// A host's peers are its clients, and a client's only one is its host
	for (size_t i = 0; !peer && i < host->peerCount; i++)
	{
		if (host->peers[i].state == ENET_PEER_STATE_CONNECTED)
		{
			peer = &host->peers[i];
		}
	}

	if (!peer)
	{
		return;
	}

#pragma pack(push, 1)
	struct BadDatagram
	{
		enet_uint16 peerID;
		enet_uint32 checksum;
		ENetProtocolSendFragment command;
		unsigned char oneByte;
	};
#pragma pack(pop)

	for (int i = 0; i < count; i++)
	{
		BadDatagram bad;
		ENetBuffer buffer;

		memset(&bad, 0, sizeof(bad));
		bad.peerID = ENET_HOST_TO_NET_16((enet_uint16)(peer->outgoingPeerID | ((enet_uint16)peer->outgoingSessionID << ENET_PROTOCOL_HEADER_SESSION_SHIFT)));
		bad.checksum = peer->connectID;
		bad.command.header.command = ENET_PROTOCOL_COMMAND_SEND_UNRELIABLE_FRAGMENT;
		// One window ahead of what's been sent on this channel. Behind it, ENet would throw this away without looking any further, and a test would pass having tried nothing.
		bad.command.header.reliableSequenceNumber = ENET_HOST_TO_NET_16((enet_uint16)(peer->channels[0].outgoingReliableSequenceNumber + 4096));
		bad.command.startSequenceNumber = ENET_HOST_TO_NET_16((enet_uint16)i);
		bad.command.dataLength = ENET_HOST_TO_NET_16(1);
		bad.command.fragmentCount = ENET_HOST_TO_NET_32(ENET_PROTOCOL_MAXIMUM_FRAGMENT_COUNT);
		bad.command.totalLength = ENET_HOST_TO_NET_32((enet_uint32)kMostMessageBytes);

		buffer.data = &bad;
		buffer.dataLength = sizeof(bad);
		bad.checksum = enet_crc32(&buffer, 1);
		enet_socket_send(host->socket, &peer->address, &buffer, 1);
	}
}

// How much memory this game holds, and how many of its blocks are in use. Some rows have to leave the first about where it was, and one has to take the second to the limit.
extern int NumActiveBlocks;

// hostile=yes: every 2 seconds says in the log how much memory this game holds and how many of its blocks are in use.
static void Hudson_NetHostileLogState(DWORD now)
{
	static DWORD lastLine = 0;

	if (now - lastLine < 2000)
	{
		return;
	}

	PROCESS_MEMORY_COUNTERS_EX memory;
	char line[120];

	lastLine = now;
	memset(&memory, 0, sizeof(memory));
	memory.cb = sizeof(memory);

	if (K32GetProcessMemoryInfo(GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS *)&memory, sizeof(memory)))
	{
		LogString("hostile: memory " + std::to_string((unsigned long long)memory.PrivateUsage / 1024) + " KB");
	}

	_snprintf(line, sizeof(line) - 1, "hostile: blocks %d of %d strategy, %d of %d display", NumActiveStBlocks, maxstblocks, NumActiveBlocks, maxobjects);
	line[sizeof(line) - 1] = 0;
	LogString(line);
}

// The kinds of hostile run that aren't a list of rows. See HudsonHostileKind.
static void Hudson_NetHostileOtherKinds(STRATEGYBLOCK *me, STRATEGYBLOCK *other, DWORD now)
{
	static DWORD startedAt = 0;
	static DWORD lastBatch = 0;
	static int made = 0;
	static bool killed = false;
	static bool finished = false;

	Hudson_NetHostileLogState(now);

	if (startedAt == 0)
	{
		if (!other)
		{
			return;
		}

		startedAt = now;
		LogString(std::string("hostile: kind ") + (plan.hostileKind == kHudsonHostileDrain ? "drain" : plan.hostileKind == kHudsonHostileWatch ? "watch" : plan.hostileKind == kHudsonHostileHold ? "hold" : "flood"));
	}

	DWORD const since = now - startedAt;

	if (finished)
	{
		return;
	}

	if (plan.hostileKind == kHudsonHostileWatch)
	{
		// In a drain the blocks are at their lowest by now. The player's corpse has to come out of what's kept back.
		if (!killed && since >= 45000 && me)
		{
			killed = true;
			LogString("hostile: row SURVIVE: this player is being killed, at the most blocks in use");
			CauseDamageToObject(me, &TemplateAmmo[AMMO_PLAYER_SHOTGUN].MaxDamage[AvP.Difficulty], ONE_FIXED * 1000, NULL);
		}

		if (since >= 90000)
		{
			finished = true;
			Hudson_NetSay("the host has seen it through, and it's still running");
			EndTheLevel("the hostile rows have all gone", kHudsonExitFinished);
		}

		return;
	}

	if (plan.hostileKind == kHudsonHostileDrain && me)
	{
		// Every tenth of a second: 60 new ghosts a second, 20 big explosions, and 20 dropped guns, of which the limit lets 16 through. What gets made stays inside every limit.
		if (since >= 5000 && since < 60000 && now - lastBatch >= 100)
		{
			VECTORCH const at = me->DynPtr->Position;

			lastBatch = now;

			NETMESSAGE_LOBSTATE ghost;
			memset(&ghost, 0, sizeof(ghost));
			ghost.xPos = at.vx;
			ghost.yPos = at.vy;
			ghost.zPos = at.vz;
			ghost.type = I_BehaviourGrenade;

			for (int i = 0; i < 6; i++)
			{
				ghost.objectId = 100000 + made++;
				HudsonTest_AddRawPart(NetMT_LocalObjectState, &ghost, sizeof(ghost));
			}

			NETMESSAGE_CREATEWEAPON gun;
			memset(&gun, 0, sizeof(gun));
			gun.location = at;
			gun.type = WEAPON_PULSERIFLE;

			for (int i = 0; i < 2; i++)
			{
				int const number = made++;

				memcpy(gun.name, &number, sizeof(number));
				gun.name[4] = 'H';
				HudsonTest_AddRawPart(NetMT_CreateWeapon, &gun, sizeof(gun));
			}

			NETMESSAGE_MAKEEXPLOSION explosion;
			memset(&explosion, 0, sizeof(explosion));
			explosion.Position = at;
			explosion.ExplosionID = EXPLOSION_HUGE;
			HudsonTest_AddRawPart(NetMT_MakeExplosion, &explosion, sizeof(explosion));
			HudsonTest_AddRawPart(NetMT_MakeExplosion, &explosion, sizeof(explosion));
		}

		if (since >= 70000)
		{
			finished = true;
			Hudson_NetSay("the joiner has drained what it could, and it's leaving");
			EndTheLevel("the hostile rows have all gone", kHudsonExitFinished);
		}

		return;
	}

	if (plan.hostileKind == kHudsonHostileHold)
	{
		// Nothing here answers the network while this sleeps, as if the machine had hung
		if (!killed && since >= 30000)
		{
			killed = true;
			LogString("hostile: row HOLD: this game stops answering now");
			Platform_Sleep(40000);
			LogString("hostile: row HOLD: this game is answering again");
			finished = true;
			EndTheLevel("the hostile rows have all gone", kHudsonExitFinished);
		}

		return;
	}

	if (plan.hostileKind == kHudsonHostileFlood)
	{
		// As much as a client may send, and more. Each message is full of a harmless part, for the host to pass on.
		if (since >= 5000 && since < 55000)
		{
			static unsigned char filler[3000];
			static int fillerSize = 0;

			if (fillerSize == 0)
			{
				NETMESSAGEHEADER header;
				NETMESSAGE_LEVELEVENT ask;

				memset(&header, 0, sizeof(header));
				header.type = (unsigned char)NetMT_LevelEventAsk;
				memset(&ask, 'Z', sizeof(ask));

				while (fillerSize + (int)(sizeof(header) + sizeof(ask)) <= (int)sizeof(filler))
				{
					memcpy(filler + fillerSize, &header, sizeof(header));
					memcpy(filler + fillerSize + sizeof(header), &ask, sizeof(ask));
					fillerSize += (int)(sizeof(header) + sizeof(ask));
				}
			}

			for (int i = 0; i < 4; i++)
			{
				Net_Send(NET_ID_ALLPLAYERS, AvPNetID, 0, filler, (size_t)fillerSize);
			}
		}

		if (since >= 65000)
		{
			finished = true;
			Hudson_NetSay("the flood is over, and this game is still running");
			EndTheLevel("the hostile rows have all gone", kHudsonExitFinished);
		}
	}
}

// hostile=yes, after the rows: the game behaves as if every block has gone, the player is killed, and the blocks come back. Each game does this by its own clock, starting when it first sees the other, and the two overlap. So each one's own death and the other's are both met with nothing left. Each game then stays up, to show it's still running, and the host stays longest, so it also sees the joiner go. Running out must never crash.
extern bool HudsonTest_NoStrategyBlocks;
// A switch in the game (object.cpp): while true, no display block can be made, as if every one had gone.
extern bool HudsonTest_NoDisplayBlocks;
// How many lines of the on-screen text report went straight onto the screen. The game counts them (text_report_gadget.cpp) and a run writes the count in its log.
extern int TextReport_LinesStraightOn;
// How many lines of the on-screen text report had to wait for the screen. The game counts them, and a run writes the count in its log.
extern int TextReport_LinesWaited;
// True when this net= run plays a campaign (coop=yes).
bool Hudson_NetIsCampaign();
// The game's own way of putting a line of text on the player's screen.
extern void NewOnScreenMessage(char *messagePtr);
// A switch in the game (object.cpp): while true, no light block can be made, as if every light had gone.
extern bool HudsonTest_NoLightBlocks;
// The game's own making of a grenade of the kind given, here a flare, at a place and turn, thrown by a player.
extern STRATEGYBLOCK *CreateGrenadeKernel(AVP_BEHAVIOUR_TYPE behaviourID, VECTORCH *position, MATRIXCH *orient, int fromplayer);

// hostile=yes, after the rows: by this machine's own clock from when it first sees the other, takes away every display block, kills the player, takes away every strategy block, kills the player again, takes away every light and throws a flare, and gives the blocks back. The two machines overlap, so each says what it did.
static void Hudson_NetHostileTimeline(STRATEGYBLOCK *me, bool otherIsHere, DWORD now)
{
	static DWORD startedAt = 0;
	static int done = 0;
	bool const isHost = plan.netMode == kHudsonNetHost;
	bool const campaign = Hudson_NetIsCampaign();

	if (startedAt == 0)
	{
		if (otherIsHere)
		{
			startedAt = now;
		}

		return;
	}

	DWORD const since = now - startedAt;

	// A step that kills this player waits until there's a player to kill
	if (done == 0 && since >= 74000)
	{
		done = 1;
		HudsonTest_NoDisplayBlocks = true;
		LogString("hostile: row SURVIVE: every display block has gone on this machine");
	}
	else if (done == 1 && since >= (isHost ? 78000u : 76000u) && (me || (campaign && isHost)))
	{
		// In the campaign mode a dead player stays out, and the level restarts once everyone is, so there only the joiner dies here and only the host below
		done = 2;

		if (!campaign || !isHost)
		{
			LogString("hostile: row SURVIVE: this player is being killed with no display blocks");
			CauseDamageToObject(me, &TemplateAmmo[AMMO_PLAYER_SHOTGUN].MaxDamage[AvP.Difficulty], ONE_FIXED * 1000, NULL);
		}
	}
	else if (done == 2 && since >= 88000)
	{
		done = 3;
		HudsonTest_NoDisplayBlocks = false;
		HudsonTest_NoStrategyBlocks = true;
		LogString("hostile: row SURVIVE: every strategy block has gone on this machine");
	}
	else if (done == 3 && since >= (isHost ? 92000u : 90000u) && (me || (campaign && !isHost)))
	{
		done = 4;

		if (!campaign || isHost)
		{
			LogString("hostile: row SURVIVE: this player is being killed with no strategy blocks");
			CauseDamageToObject(me, &TemplateAmmo[AMMO_PLAYER_SHOTGUN].MaxDamage[AvP.Difficulty], ONE_FIXED * 1000, NULL);
		}
	}
	else if (done == 4 && since >= 102000)
	{
		done = 5;
		HudsonTest_NoStrategyBlocks = false;
		HudsonTest_NoLightBlocks = true;
		LogString("hostile: row SURVIVE: every light has gone on this machine");
		LocalDetailLevels.DrawLightCoronas = 1;
	}
	else if (done == 5 && since >= 104000 && (me || since >= 110000))
	{
		// This player's own flare, and one the other machine hears about, with no light for either
		done = 6;

		if (me)
		{
			CreateGrenadeKernel(I_BehaviourFlareGrenade, &me->DynPtr->Position, &me->DynPtr->OrientMat, 1);
			LogString("hostile: row SURVIVE: a flare has been thrown with no lights left");
		}
		else
		{
			LogString("hostile: row SURVIVE: NOT SENT: this player was still dead, so no flare was thrown");
		}
	}
	else if (done == 6 && since >= 112000)
	{
		done = 7;
		HudsonTest_NoLightBlocks = false;
		LogString("hostile: row SURVIVE: everything is back, and this game is still running");
		LogString("hostile: lines for the screen: " + std::to_string(TextReport_LinesStraightOn) + " went straight on, and " + std::to_string(TextReport_LinesWaited) + " waited");
	}
	else if (done == 7 && since >= (isHost ? 132000u : 120000u))
	{
		done = 8;
		Hudson_NetSay("every bad message has gone, and this game is still running");
		EndTheLevel("the hostile rows have all gone", kHudsonExitFinished);
	}
}

// hostile=yes: one bad message every two seconds, once both games are playing. Each row says what it is, and the other game's log has to name why it was refused. What a row expects is in tools/hudson/hostile-rows.txt, which the script compares.
static void Hudson_NetHostile(STRATEGYBLOCK *me, STRATEGYBLOCK *other, DWORD now)
{
	static DWORD nextAt = 0;
	static int row = 0;

	if (plan.hostileKind != kHudsonHostileRows)
	{
		Hudson_NetHostileOtherKinds(me, other, now);
		return;
	}

	Hudson_NetHostileTimeline(me, other != NULL, now);

	Hudson_NetHostileLogState(now);

	if (!other)
	{
		return;
	}

	if (nextAt == 0)
	{
		nextAt = now + 8000;
	}

	if (now < nextAt)
	{
		return;
	}

	nextAt = now + 2000;

	bool const isHost = plan.netMode == kHudsonNetHost;
	VECTORCH const at = me->DynPtr->Position;
	char line[100];
	char const *said = 0;

	NETMESSAGE_LOBSTATE ghost;
	memset(&ghost, 0, sizeof(ghost));
	ghost.xPos = at.vx;
	ghost.yPos = at.vy;
	ghost.zPos = at.vz;

	// A switch or a light, by the name the game finds things with
	char const *notAPickup = 0;

	for (int i = 0; i < NumActiveStBlocks && !notAPickup; i++)
	{
		STRATEGYBLOCK *const block = ActiveStBlockList[i];

		if (block && (block->I_SBtype == I_BehaviourBinarySwitch || block->I_SBtype == I_BehaviourPlacedLight))
		{
			notAPickup = block->SBname;
		}
	}

	if (!isHost)
	{
		switch (row)
		{
			case 0:
				if (notAPickup)
				{
					NETMESSAGE_OBJECTPICKEDUP message;
					memcpy(message.name, notAPickup, sizeof(message.name));
					HudsonTest_AddRawPart(NetMT_ObjectPickedUp, &message, sizeof(message));
					said = "B1 a pick-up message naming a switch or a light";
				}
				else
				{
					said = "B1 NOT SENT: nothing in this level to name";
				}
				break;
			case 1:
				ghost.objectId = GHOST_PLAYEROBJECTID;
				ghost.type = I_BehaviourRocket;
				HudsonTest_AddRawPart(NetMT_LocalObjectState, &ghost, sizeof(ghost));
				said = "B2 a ghost message using the number of a player's body";
				break;
			case 2:
				ghost.objectId = 7001;
				ghost.type = 250;
				HudsonTest_AddRawPart(NetMT_LocalObjectState, &ghost, sizeof(ghost));
				said = "B2 a ghost message of a kind that isn't on the list";
				break;
			case 3:
			{
				// Header, then the multiple. This is the host's body, as a client would hit it.
				unsigned char buffer[sizeof(NETMESSAGE_LOBDAMAGED_HEADER) + sizeof(NETMESSAGE_DAMAGE_MULTIPLE)];
				NETMESSAGE_LOBDAMAGED_HEADER *const header = (NETMESSAGE_LOBDAMAGED_HEADER *)buffer;
				memset(buffer, 0, sizeof(buffer));
				header->playerId = netGameData.playerData[0].playerId;
				header->objectId = GHOST_PLAYEROBJECTID;
				header->ammo_id = AMMO_10MM_CULW;
				header->multiple = 1;
				((NETMESSAGE_DAMAGE_MULTIPLE *)(buffer + sizeof(NETMESSAGE_LOBDAMAGED_HEADER)))->multiple = -65536;
				HudsonTest_AddRawPart(NetMT_LocalObjectDamaged, buffer, sizeof(buffer));
				said = "B4 a damage message with a negative multiple";
				break;
			}
			case 4:
			{
				NETMESSAGE_PLAYERKILLED message;
				memset(&message, 0, sizeof(message));
				message.objectId = 123456;
				message.killerId = AvPNetID;
				message.myType = NGCT_Marine;
				message.killerType = (NETGAME_CHARACTERTYPE)4;
				HudsonTest_AddRawPart(NetMT_PlayerKilled, &message, sizeof(message));
				said = "B5 a kill by a killer kind past the species scores";
				break;
			}
			case 5:
				for (int i = 0; i < 90; i++)
				{
					ghost.objectId = 8000 + i;
					ghost.type = I_BehaviourGrenade;
					HudsonTest_AddRawPart(NetMT_LocalObjectState, &ghost, sizeof(ghost));
				}
				said = "B6 ninety new ghosts in one go";
				break;
			case 6:
				for (int i = 0; i < 40; i++)
				{
					NETMESSAGE_CREATEWEAPON message;
					memset(&message, 0, sizeof(message));
					message.name[0] = 'H';
					message.name[1] = (char)(1 + i);
					message.location = at;
					message.type = WEAPON_PULSERIFLE;
					HudsonTest_AddRawPart(NetMT_CreateWeapon, &message, sizeof(message));
				}
				said = "B6 forty dropped guns in one go";
				break;
			case 7:
			case 8:
			case 9:
			case 10:
			case 11:
			case 12:
			case 13:
			case 14:
			{
				static int const kinds[] = { NetMT_PlayerAutoGunState, NetMT_AlienAIState, NetMT_AlienAISequenceChange, NetMT_AlienAIKilled, NetMT_SpotAlienSound, NetMT_FarAlienPosition, NetMT_CoopNextLevel, NetMT_LevelEvent };
				static int const sizes[] = { sizeof(NETMESSAGE_AGUNSTATE), sizeof(NETMESSAGE_ALIENAISTATE), sizeof(NETMESSAGE_ALIENSEQUENCECHANGE), sizeof(NETMESSAGE_ALIENAIKILLED), sizeof(NETMESSAGE_SPOTALIENSOUND), sizeof(NETMESSAGE_FARALIENPOSITION), sizeof(NETMESSAGE_COOPNEXTLEVEL), sizeof(NETMESSAGE_LEVELEVENT) };
				unsigned char blank[256] = { 0 };

				HudsonTest_AddRawPart(kinds[row - 7], blank, sizes[row - 7]);
				_snprintf(line, sizeof(line) - 1, "C4 a part only a host may send, kind %d", kinds[row - 7]);
				line[sizeof(line) - 1] = 0;
				said = line;
				break;
			}
			case 15:
			{
				NETMESSAGE_LEVELEVENT message;
				memset(&message, 'Z', sizeof(message));
				HudsonTest_AddRawPart(NetMT_LevelEventAsk, &message, sizeof(message));
				said = "NEW asking for an event no such object has";
				break;
			}
			case 16:
				if (notAPickup)
				{
					NETMESSAGE_LEVELEVENT message;
					memcpy(message.source, notAPickup, sizeof(message.source));
					HudsonTest_AddRawPart(NetMT_LevelEventAsk, &message, sizeof(message));
					said = "NEW asking for an event by a switch or a light, not something picked up";
				}
				else
				{
					said = "NEW NOT SENT: nothing in this level to name";
				}
				break;
			case 17:
			{
				// A kind that's on the list, whose shape this level didn't load. Both games loaded the same level with the same species, so what's missing here is missing there.
				struct KindAndShape
				{
					AVP_BEHAVIOUR_TYPE type;
					char const *shape;
				};

				static KindAndShape const kinds[] =
				{
					{ I_BehaviourProximityGrenade, "Proxmine" },
					{ I_BehaviourAlienSpit, "Spit" },
					{ I_BehaviourSpeargunBolt, "spear" },
					{ I_BehaviourFlareGrenade, "Flare" },
					{ I_BehaviourFragmentationGrenade, "Frag" },
					{ I_BehaviourClusterGrenade, "Cluster" },
					{ I_BehaviourRocket, "missile" },
					{ I_BehaviourGrenade, "Shell" }
				};

				said = "B7 NOT SENT: every kind's shape is loaded in this level";

				for (size_t i = 0; i < sizeof(kinds) / sizeof(kinds[0]); i++)
				{
					if (GetLoadedShapeMSL(kinds[i].shape) < 0)
					{
						ghost.objectId = 8500;
						ghost.type = kinds[i].type;
						HudsonTest_AddRawPart(NetMT_LocalObjectState, &ghost, sizeof(ghost));
						said = "B7 a ghost whose shape this level hasn't loaded";
						break;
					}
				}
				break;
			}
			case 18:
			{
				NETMESSAGE_PLAYERKILLED message;
				memset(&message, 0, sizeof(message));
				message.objectId = GHOST_PLAYEROBJECTID;
				message.killerId = AvPNetID;
				message.myType = NGCT_Marine;
				message.killerType = NGCT_Marine;
				HudsonTest_AddRawPart(NetMT_PlayerKilled, &message, sizeof(message));
				said = "N2 a kill giving the corpse the number of a player's body";
				break;
			}
			case 19:
			{
				NETMESSAGE_MAKEEXPLOSION message;
				memset(&message, 0, sizeof(message));
				message.Position = at;
				for (int i = 0; i < 30; i++)
				{
					HudsonTest_AddRawPart(NetMT_MakeExplosion, &message, sizeof(message));
				}
				said = "B6 thirty explosions in one go";
				break;
			}
			case 20:
			{
				NETMESSAGE_GIBBING message;
				memset(&message, 0, sizeof(message));
				for (int i = 0; i < 20; i++)
				{
					HudsonTest_AddRawPart(NetMT_Gibbing, &message, sizeof(message));
				}
				said = "B6 twenty gibbings in one go";
				break;
			}
			case 21:
			{
				NETMESSAGE_PLAYERKILLED message;
				memset(&message, 0, sizeof(message));
				message.killerId = AvPNetID;
				message.myType = NGCT_Marine;
				message.killerType = NGCT_Marine;
				for (int i = 0; i < 3; i++)
				{
					message.objectId = 200000 + i;
					HudsonTest_AddRawPart(NetMT_PlayerKilled, &message, sizeof(message));
				}
				said = "B6 three kills in one go";
				break;
			}
			case 22:
			{
				unsigned char const chat[] = { 0, 'b', 'a', 'd', 0 };
				for (int i = 0; i < 10; i++)
				{
					HudsonTest_AddRawPart(NetMT_ChatBroadcast, chat, sizeof(chat));
				}
				said = "N5 ten chat lines in one go";
				break;
			}
			case 23:
			{
				// What the kill above was the start of: a sound holding an address in memory that's then freed. A test run may have no sound at all, so this uses an empty place in the list of sounds directly, and looks at what it holds afterwards.
				int place = 0;

				while (place < SOUND_MAXACTIVE && ActiveSounds[place].soundIndex != SID_NOSOUND)
				{
					place++;
				}

				if (place == SOUND_MAXACTIVE)
				{
					said = "N2 NOT SENT: there was no empty place in the list of sounds";
					break;
				}

				ACTIVESOUNDSAMPLE const saved = ActiveSounds[place];
				int *const block = (int *)AllocateMem(64);

				ActiveSounds[place].soundIndex = (SOUNDINDEX)1;
				ActiveSounds[place].externalRef = &block[3];
				DeallocateMem(block);

				said = ActiveSounds[place].externalRef == NULL ? "N2 a sound holding an address in freed memory forgot it" : "N2 NOT SENT: a sound STILL holds an address in freed memory";
				ActiveSounds[place] = saved;
				break;
			}
			case 24:
				HudsonTest_SendBadFragments(400);
				said = "N4 four hundred fragments of a huge message";
				break;
			case 25:
			{
				NETMESSAGE_LOBDESTROYED message;
				memset(&message, 0, sizeof(message));
				message.objectId = 5;
				for (int i = 0; i < 70; i++)
				{
					HudsonTest_AddRawPart(NetMT_LocalObjectDestroyed, &message, sizeof(message));
				}
				said = "B6 seventy things destroyed in one go";
				break;
			}
			case 26:
			{
				NETMESSAGE_MAKEEXPLOSION message;
				memset(&message, 0, sizeof(message));
				message.Position = at;
				message.ExplosionID = EXPLOSION_MOLOTOV;
				HudsonTest_AddRawPart(NetMT_MakeExplosion, &message, sizeof(message));
				said = "SEEDS an explosion no game sends";
				break;
			}
			case 27:
			{
				NETMESSAGE_MAKEFLECHETTEEXPLOSION message;
				memset(&message, 0, sizeof(message));
				message.Position = at;
				message.Seed = 0;
				HudsonTest_AddRawPart(NetMT_MakeFlechetteExplosion, &message, sizeof(message));
				said = "SEEDS a flechette with no seed";
				break;
			}
			case 28:
			{
				static char aLine[] = "bad";

				for (int i = 0; i < 80; i++)
				{
					NewOnScreenMessage(aLine);
				}
			}

				said = "N5 eighty lines for this machine's own screen";
				break;
			case 29:
			{
				// The real message for a hit on something breakable, with a hit as big as it may be, on every track object it finds. A track object can break in the campaign mode.
				int hits = 0;

				for (int i = 0; i < NumActiveStBlocks && hits < 10; i++)
				{
					if (ActiveStBlockList[i] && ActiveStBlockList[i]->I_SBtype == I_BehaviourTrackObject)
					{
						AddNetMsg_InanimateObjectDamaged(ActiveStBlockList[i], &TemplateAmmo[AMMO_PLAYER_SHOTGUN].MaxDamage[AvP.Difficulty], ONE_FIXED * 1000);
						hits++;
					}
				}

				_snprintf(line, sizeof(line) - 1, "NEW huge hits on track objects: %d", hits);
				line[sizeof(line) - 1] = 0;
				said = line;
				break;
			}
			case 30:
			{
				// A player's ghost on a level with no body for it. Some levels load only their own species' models. This asks the game to make one directly, because a joiner of another species isn't something the row above can send.
				VECTORCH place = at;
				EULER facing = { 0, 0, 0 };
				bool const noMarine = GetNamedHierarchyFromLibrary("hnpcmarine", "marine with pulse rifle") == NULL;
				bool const noPredator = GetNamedHierarchyFromLibrary("hnpcpredator", "pred with wristblade") == NULL;

				if (noMarine || noPredator)
				{
					CreateNetGhost(AvPNetID, 8600, &place, &facing, noMarine ? I_BehaviourMarinePlayer : I_BehaviourPredatorPlayer, IOT_Non, 0);
					said = "B3gap a player's ghost with no body on this level";
				}
				else
				{
					said = "B3gap NOT SENT: this level has both bodies";
				}
				break;
			}
			case 31:
			{
				NETMESSAGE_NPCSTATE message;
				memset(&message, 0, sizeof(message));
				message.Guid = 9003;
				HudsonTest_AddRawPart(NetMT_NpcState, &message, sizeof(message));
				said = "NPC a joiner saying what an NPC is doing, which only the host may";
				break;
			}
			case 32:
				said = "END the joiner has sent everything, and it's still here";
				break;
			default:
				return;
		}
	}
	else
	{
		switch (row)
		{
			case 0:
				ghost.objectId = 9001;
				ghost.type = I_BehaviourRocket;
				HudsonTest_AddRawPart(NetMT_LocalObjectState, &ghost, sizeof(ghost));
				said = "HOST makes a rocket's ghost, for the next row to name";
				break;
			case 1:
			{
				NETMESSAGE_ALIENSEQUENCECHANGE message;
				memset(&message, 0, sizeof(message));
				message.Guid = 9001;
				message.sequence_length = -1;
				message.tweening_time = -1;
				HudsonTest_AddRawPart(NetMT_AlienAISequenceChange, &message, sizeof(message));
				said = "B2 an alien message naming a rocket's ghost";
				break;
			}
			case 2:
			{
				NETMESSAGE_ALIENAISTATE message;
				memset(&message, 0, sizeof(message));
				message.Guid = 9002;
				message.xPos = at.vx;
				message.yPos = at.vy;
				message.zPos = at.vz;
				message.AlienType = 2;
				HudsonTest_AddRawPart(NetMT_AlienAIState, &message, sizeof(message));
				said = "B3 an alien of a kind this level may not have loaded";
				break;
			}
			case 3:
			{
				NETMESSAGE_COOPNEXTLEVEL message;
				message.campaign = 1;
				message.place = 200;
				HudsonTest_AddRawPart(NetMT_CoopNextLevel, &message, sizeof(message));
				said = "NEW a next level this game can't go to";
				break;
			}
			case 4:
			{
				NETMESSAGE_LEVELEVENT message;
				memset(&message, 'Z', sizeof(message));
				HudsonTest_AddRawPart(NetMT_LevelEvent, &message, sizeof(message));
				said = "NEW an event no such object has";
				break;
			}
			case 5:
				HudsonTest_AddDescriptionWithout(netGameData.playerData[1].playerId);
				said = "B8 a game description leaving the joiner off";
				break;
			case 6:
			{
				unsigned char const chat[] = { 0, 'b', 'a', 'd', 0 };
				for (int i = 0; i < 80; i++)
				{
					HudsonTest_AddRawPart(NetMT_ChatBroadcast, chat, sizeof(chat));
				}
				said = "N5 eighty chat lines in one go";
				break;
			}
			case 7:
			{
				NETMESSAGE_AGUNSTATE message;
				memset(&message, 0, sizeof(message));
				message.objectId = GHOST_PLAYEROBJECTID;
				message.xPos = at.vx;
				message.yPos = at.vy;
				message.zPos = at.vz;
				HudsonTest_AddRawPart(NetMT_PlayerAutoGunState, &message, sizeof(message));
				said = "N7 an autogun message naming a player's body";
				break;
			}
			case 8:
				HudsonTest_SendBadFragments(400);
				said = "N4 four hundred fragments of a huge message";
				break;
			// The rows below name the rocket's ghost from row 0, which has timed out by now, so each makes it again first.
			case 9:
			case 10:
			case 11:
			case 12:
			case 13:
			{
				NETMESSAGE_NPCSTATE message;
				memset(&message, 0, sizeof(message));
				message.Guid = 9004;
				message.xPos = at.vx;
				message.yPos = at.vy;
				message.zPos = at.vz;

				if (row == 9)
				{
					message.Guid = -1;
					said = "NPC a number no NPC can have";
				}
				else if (row == 10)
				{
					message.kind = 200;
					said = "NPC a kind that isn't on the list";
				}
				else if (row == 11)
				{
					message.sequence_length = 0;
					said = "NPC an animation length that can't be right";
				}
				else if (row == 12)
				{
					message.kind = 0;
					message.model = 250;
					message.sequence_length = 100;
					said = "NPC a model this level hasn't loaded";
				}
				else
				{
					ghost.objectId = 9001;
					ghost.type = I_BehaviourRocket;
					HudsonTest_AddRawPart(NetMT_LocalObjectState, &ghost, sizeof(ghost));
					message.Guid = 9001;
					message.sequence_length = 100;
					said = "NPC a message naming a rocket's ghost";
				}

				HudsonTest_AddRawPart(NetMT_NpcState, &message, sizeof(message));
				break;
			}
			case 14:
			{
				ghost.objectId = 9001;
				ghost.type = I_BehaviourRocket;
				HudsonTest_AddRawPart(NetMT_LocalObjectState, &ghost, sizeof(ghost));

				NETMESSAGE_NPCXENODELTAS message;
				memset(&message, 0, sizeof(message));
				message.Guid = 9001;
				HudsonTest_AddRawPart(NetMT_NpcXenoDeltas, &message, sizeof(message));
				said = "NPC a xenoborg's head naming a rocket's ghost";
				break;
			}
			case 15:
			{
				ghost.objectId = 9001;
				ghost.type = I_BehaviourRocket;
				HudsonTest_AddRawPart(NetMT_LocalObjectState, &ghost, sizeof(ghost));

				NETMESSAGE_NPCKILLED message;
				memset(&message, 0, sizeof(message));
				message.Guid = 9001;
				message.death_code = 7777;
				message.death_time = 8 * ONE_FIXED;
				HudsonTest_AddRawPart(NetMT_NpcKilled, &message, sizeof(message));
				said = "NPC a death naming a rocket's ghost";
				break;
			}
			case 16:
			{
				NETMESSAGE_NPCKILLED message;
				memset(&message, 0, sizeof(message));
				message.Guid = 9004;
				message.death_time = -1;
				HudsonTest_AddRawPart(NetMT_NpcKilled, &message, sizeof(message));
				said = "NPC a death with a time that can't be right";
				break;
			}
			case 17:
			case 18:
			{
				NETMESSAGE_NPCSOUND message;
				memset(&message, 0, sizeof(message));
				message.species = row == 17 ? 200 : 0;
				message.pitch = row == 17 ? 0 : 0x7fffffff;
				message.vx = at.vx;
				message.vy = at.vy;
				message.vz = at.vz;
				HudsonTest_AddRawPart(NetMT_NpcSound, &message, sizeof(message));
				said = row == 17 ? "NPC a sound in a voice that isn't on the list" : "NPC a sound at a pitch that can't be right";
				break;
			}
			case 19:
			{
				NETMESSAGE_NPCXENODELTAS message;
				memset(&message, 0, sizeof(message));
				message.Guid = 9001;
				message.beams = 255;
				HudsonTest_AddRawPart(NetMT_NpcXenoDeltas, &message, sizeof(message));
				said = "NPC a xenoborg's beams with one he hasn't got";
				break;
			}
			case 20:
			{
				// Something real with a name, that a queen doesn't throw. Anything that can be picked up will do.
				for (int i = 0; i < NumActiveStBlocks; i++)
				{
					STRATEGYBLOCK *const thing = ActiveStBlockList[i];

					if (thing->I_SBtype == I_BehaviourInanimateObject && thing->DynPtr && !(thing->name && strstr(thing->name, "QueenAmmo")))
					{
						NETMESSAGE_NPCTHROWNOBJECT message;
						memset(&message, 0, sizeof(message));
						memcpy(message.name, thing->SBname, sizeof(message.name));
						message.vx = at.vx;
						message.vy = at.vy;
						message.vz = at.vz;
						HudsonTest_AddRawPart(NetMT_NpcThrownObject, &message, sizeof(message));
						break;
					}
				}

				said = "NPC something a queen doesn't throw, as if she'd thrown it";
				break;
			}
			// A lift's sync message (NETMESSAGE_LIFTSTATE): first one that names something real that isn't a lift, then one of the level's
			// own lifts with its state, its end and its height each wrong in turn. A level with nothing to name can't send them.
			case 21:
			case 22:
			case 23:
			case 24:
			{
				STRATEGYBLOCK *named = NULL;

				for (int i = 0; i < NumActiveStBlocks && !named; i++)
				{
					STRATEGYBLOCK *const thing = ActiveStBlockList[i];
					bool const isALift = thing->I_SBtype == I_BehaviourPlatform && thing->SBdataptr && thing->DynPtr;

					if (row == 21 ? thing->I_SBtype == I_BehaviourInanimateObject && thing->DynPtr : isALift)
					{
						named = thing;
					}
				}

				if (!named)
				{
					said = row == 21 ? "LIFT NOT SENT: nothing in this level to name" : "LIFT NOT SENT: this level has no platform lift";
					break;
				}

				NETMESSAGE_LIFTSTATE message;
				memset(&message, 0, sizeof(message));
				memcpy(message.name, named->SBname, sizeof(message.name));
				message.y = named->DynPtr->Position.vy;

				if (row == 22)
				{
					message.state = 9;
				}
				else if (row == 23)
				{
					message.end = 7;
				}
				else if (row == 24)
				{
					message.y = 2147483647;
				}

				HudsonTest_AddRawPart(NetMT_LiftState, &message, sizeof(message));
				said = row == 21 ? "LIFT something that isn't a lift, in a lift's sync message" : row == 22 ? "LIFT a lift with a state lifts don't have" : row == 23 ? "LIFT a lift with an end it doesn't have" : "LIFT a lift's car off its track";
				break;
			}
			case 25:
				said = "END the host has sent everything, and it's still here";
				break;
			default:
				return;
		}
	}

	if (said)
	{
		LogString(std::string("hostile: row ") + std::to_string(row) + ": " + said);
	}

	row++;
}

// True when this net= run plays a campaign (coop=yes).
bool Hudson_NetIsCampaign()
{
	return HudsonRunIsOn && plan.coop;
}

// True when this run sends bad messages on purpose, to see each one refused (hostile=yes).
bool Hudson_NetIsHostile()
{
	return HudsonRunIsOn && plan.hostile;
}

// The campaign has ended, so the run ends too, as finished.
void Hudson_NetCampaignIsOver()
{
	if (HudsonRunIsOn && plan.netMode != kHudsonNetNone)
	{
		Hudson_NetSay("the campaign is over");
		EndTheLevel("the campaign is over", kHudsonExitFinished);
	}
}

// True when a picture of what is on the screen is due, as proof of what each machine saw.
static bool netPictureIsDue = false;
// True when that picture is the smoke test's.
static bool netPictureIsTheSmokeTest = false;

// The word for the name of the picture that is due: "smoke" for the smoke test's, and otherwise "net". Asking clears the smoke mark.
const char *Hudson_NetPictureKind()
{
	if (!HudsonRunIsOn)
	{
		return "net";
	}

	bool const isTheSmokeTest = netPictureIsTheSmokeTest;

	netPictureIsTheSmokeTest = false;
	return isTheSmokeTest ? "smoke" : "net";
}

// True once for each picture that is due. Each takes the next number of lampCompareNumber, so that nothing is written over.
bool Hudson_NetPictureIsDue()
{
	if (!HudsonRunIsOn)
	{
		return false;
	}

	bool const due = netPictureIsDue;

	if (due)
	{
		// The same numbering as the lamp's pictures, so nothing is ever overwritten
		lampCompareNumber++;
	}

	netPictureIsDue = false;
	return due;
}

// A test run's log says what kind of ghost was refused for having no model or shape, because the refusal alone does not say. A real game says nothing.
void Hudson_NetSayARefusedGhost(int kind, int subtype)
{
	static int said = 0;

	if (HudsonRunIsOn && plan.netMode != kHudsonNetNone && said < 40)
	{
		char line[100];

		said++;
		_snprintf(line, sizeof(line) - 1, "net: the ghost refused was of behaviour %d, subtype %d", kind, subtype);
		line[sizeof(line) - 1] = 0;
		LogString(line);
	}
}

// A test run's log says an NPC's death arrived from the other machine, so that a ghost that died can be told from one that only timed out. A real game says nothing.
void Hudson_NetSayAnNpcDied(int deathCode)
{
	if (HudsonRunIsOn && plan.netMode != kHudsonNetNone)
	{
		char line[100];

		_snprintf(line, sizeof(line) - 1, "net: the host says an NPC has died, way of dying %d", deathCode);
		line[sizeof(line) - 1] = 0;
		LogString(line);
	}
}

// say= (added 2026-12-03 for the AvP port, the two-player test): a chat line from the other machine, by the player who sent it and its
// length. Its words stay out of the log, as they are a player's own. At most 500, so a game that floods them can't fill the log.
void Hudson_NetSayAChatLineArrived(int fromPlayer, int letters)
{
	static int said = 0;

	if (!HudsonRunIsOn || plan.netMode == kHudsonNetNone || said >= 500)
	{
		return;
	}

	said++;

	char line[100];

	_snprintf(line, sizeof(line) - 1, "net: a chat line arrived from player %d, %d letters", fromPlayer, letters);
	line[sizeof(line) - 1] = 0;
	LogString(line);
}

// say=N: N seconds after the smoke test, once in the run, the host sends the other player one chat line, the way a player's typed line goes
// (AddNetMsg_ChatBroadcast, to every player, not only his own kind). The game sends only while it's playing, so until then it waits. The log
// says how many letters went, as the other game's says how many came (Hudson_NetSayAChatLineArrived).
static void Hudson_NetSayAtItsTime(DWORD now)
{
	static DWORD smokeOverAt = 0;
	static bool said = false;

	if (plan.sayAtSeconds == 0 || said || plan.netMode != kHudsonNetHost)
	{
		return;
	}

	if (smokeOverAt == 0)
	{
		smokeOverAt = now;
	}

	if (now - smokeOverAt < (DWORD)plan.sayAtSeconds * 1000 || netGameData.myGameState != NGS_Playing)
	{
		return;
	}

	static char words[] = "Hudson here, can you read this";
	said = true;
	AddNetMsg_ChatBroadcast(words, FALSE);

	char line[80];

	_snprintf(line, sizeof(line) - 1, "hudson: a chat line is sent, %d letters", (int)(sizeof(words) - 1));
	line[sizeof(line) - 1] = 0;
	LogString(line);
}

// A test run's log says what a damage message from another machine landed on. A real game says nothing.
void Hudson_NetSayAHit(int ammo, STRATEGYBLOCK const *hit)
{
	static int said = 0;

	if (!HudsonRunIsOn || plan.netMode == kHudsonNetNone || said >= 500 || !hit)
	{
		return;
	}

	said++;

	char line[120];

	_snprintf(line, sizeof(line) - 1, "net: a hit from the other machine, ammunition %d, on behaviour %d, whose health was %d", ammo, (int)hit->I_SBtype, hit->SBDamageBlock.Health >> 16);
	line[sizeof(line) - 1] = 0;
	LogString(line);
}

// A dead player in a net= run: says so once, and asks to come back a little later, so a run can see the game's respawn.
void Hudson_NetWhileDead(void *playerStatus)
{
	if (!HudsonRunIsOn || plan.netMode == kHudsonNetNone)
	{
		return;
	}

	static DWORD diedAt = 0;
	static DWORD lastCalled = 0;
	DWORD const now = Platform_TickCount();

	// A game whose player is dead still has its clock to keep
	if (plan.hostile && plan.hostileKind != kHudsonHostileRows)
	{
		Hudson_NetHostileOtherKinds(NULL, NULL, now);
	}
	else if (plan.hostile)
	{
		Hudson_NetHostileTimeline(NULL, true, now);
	}

	// This is called every frame he's dead, so a gap means he's been alive since, and this is another death
	if (now - lastCalled > 1000)
	{
		diedAt = 0;
	}

	lastCalled = now;

	if (diedAt == 0)
	{
		diedAt = now;
		Hudson_NetSay("I died");
	}

	// In a campaign he's out until the next level, and there's nothing to ask for. Every two seconds: who he's
	// watching, and whether the level's people are still being run, for proof that it goes on without him.
	if (SameAsSinglePlayer())
	{
		static DWORD lastLine = 0;

		if (now - lastLine >= 2000)
		{
			int people = 0;
			int x = 0;
			int z = 0;
			char line[160];

			lastLine = now;

			for (int i = 0; i < NumActiveStBlocks; i++)
			{
				STRATEGYBLOCK const *const thing = ActiveStBlockList[i];

				if (thing && thing->DynPtr && (thing->I_SBtype == I_BehaviourAlien || thing->I_SBtype == I_BehaviourMarine || thing->I_SBtype == I_BehaviourPredator
					|| thing->I_SBtype == I_BehaviourFaceHugger || thing->I_SBtype == I_BehaviourXenoborg || thing->I_SBtype == I_BehaviourQueenAlien || thing->I_SBtype == I_BehaviourPredatorAlien))
				{
					if (people == 0)
					{
						x = thing->DynPtr->Position.vx;
						z = thing->DynPtr->Position.vz;
					}

					people++;
				}
			}

			_snprintf(line, sizeof(line) - 1, "net: I'm out until the next level, watching %d. %d people in the level here, the first at %d %d", (int)MultiplayerObservedPlayer, people, x, z);
			line[sizeof(line) - 1] = 0;
			LogString(line);
		}

		return;
	}

	if (now - diedAt >= 3000)
	{
		((PLAYER_STATUS *)playerStatus)->Mvt_InputRequests.Flags.Rqst_Operate = 1;
		diedAt = 0;
		Hudson_NetSay("I asked to come back");
	}
}

// True when this run is the host of the pair (net=host).
bool Hudson_NetIsHost()
{
	return HudsonRunIsOn && plan.netMode == kHudsonNetHost;
}

// Says in the log, and keeps for the result, how far the run has got in the net game. A run that stops says the last of these, which is how to see where a join stopped.
void Hudson_NetSay(const char *stage)
{
	if (!HudsonRunIsOn)
	{
		return;
	}

	_snprintf(netStage, sizeof(netStage) - 1, "%s", stage);
	netStage[sizeof(netStage) - 1] = 0;
	LogString(std::string("net: ") + stage);
}

// The other player, as this game sees them: a ghost, which is how a network game keeps someone else's body. NULL if they aren't here.
static STRATEGYBLOCK *Hudson_NetOtherPlayer()
{
	for (int i = 0; i < NumActiveStBlocks; i++)
	{
		STRATEGYBLOCK *const block = ActiveStBlockList[i];

		if (block && block->I_SBtype == I_BehaviourNetGhost && block->DynPtr)
		{
			NETGHOSTDATABLOCK const *const ghost = (NETGHOSTDATABLOCK *)block->SBdataptr;

			if (ghost->type == I_BehaviourMarinePlayer || ghost->type == I_BehaviourPredatorPlayer || ghost->type == I_BehaviourAlienPlayer)
			{
				return block;
			}
		}
	}

	return NULL;
}

// botfight=: can an NPC the host runs see, chase and hit a player on another machine, and can he hit and kill it? The host makes one beside the joiner, once it has seen him for a while.
// The joiner turns to the nearest NPC it can see and fires. Each game writes a line a second: the host from the real NPC, and the joiner from its ghost.
static bool Hudson_IsOfKind(STRATEGYBLOCK const *block, int kind)
{
	AVP_BEHAVIOUR_TYPE type = block->I_SBtype;

	if (type == I_BehaviourNetGhost)
	{
		type = ((NETGHOSTDATABLOCK const *)block->SBdataptr)->type;
	}

	switch (kind)
	{
		case kHudsonBotFightAlien: return type == I_BehaviourAlien;
		case kHudsonBotFightMarine:
		case kHudsonBotFightFlame:
			return type == I_BehaviourMarine;
		case kHudsonBotFightPredator:
		case kHudsonBotFightPlasma:
			return type == I_BehaviourPredator;
		case kHudsonBotFightXenoborg: return type == I_BehaviourXenoborg;
		case kHudsonBotFightQueen: return type == I_BehaviourQueenAlien;
		case kHudsonBotFightFacehugger: return type == I_BehaviourFaceHugger;
		case kHudsonBotFightSentry: return type == I_BehaviourAutoGun;
		default: return false;
	}
}

// The level's active creature of this kind (one of kHudsonBotFight...) that is nearest to a place, or NULL if none is there.
static STRATEGYBLOCK *Hudson_NearestOfKind(VECTORCH const *from, int kind)
{
	STRATEGYBLOCK *nearest = NULL;
	int nearestDistance = 0;

	for (int i = 0; i < NumActiveStBlocks; i++)
	{
		STRATEGYBLOCK *const block = ActiveStBlockList[i];

		if (block && block->DynPtr && block->SBdataptr && Hudson_IsOfKind(block, kind))
		{
			int const distance = VectorDistance(const_cast<VECTORCH *>(from), &block->DynPtr->Position);

			if (!nearest || distance < nearestDistance)
			{
				nearest = block;
				nearestDistance = distance;
			}
		}
	}

	return nearest;
}

// The level's own creature of the kind botfight= names that is nearest to a place, or NULL.
static STRATEGYBLOCK *Hudson_BotFightNearest(VECTORCH const *from)
{
	return Hudson_NearestOfKind(from, plan.botFight);
}

// The host leaves for the room furthest from the joiner, so the NPC has only the joiner to go after, and the joiner's shots can't hit the host by accident.
static void Hudson_BotFightSendTheHostAway(STRATEGYBLOCK *other)
{
	SCENEMODULE const *const scene = MainSceneArray[0];   // the game only ever has the one
	MODULE const *furthest = NULL;
	int furthestDistance = 0;

	for (int i = 0; scene && scene->sm_marray && i < ModuleArraySize; i++)
	{
		MODULE const *const room = scene->sm_marray[i];

		if (!room)
		{
			continue;
		}

		VECTORCH middle = room->m_world;
		int const distance = VectorDistance(&middle, &other->DynPtr->Position);

		// The middle has to really be in the room, or there's nowhere to stand
		if (distance > furthestDistance && ModuleFromPosition(&middle, (MODULE *)0) == room)
		{
			furthest = room;
			furthestDistance = distance;
		}
	}

	char line[120];

	if (furthest)
	{
		MoveThePlayerTo(furthest->m_world);
		_snprintf(line, sizeof(line) - 1, "botfight: the host went away, to %d mm from the joiner", furthestDistance);
	}
	else
	{
		_snprintf(line, sizeof(line) - 1, "botfight: the host found no room to go to");
	}

	line[sizeof(line) - 1] = 0;
	LogString(line);
}

// A new NPC faces a fixed way, and a xenoborg only wakes for what's in front of it. The test is of a joiner standing in front of it.
static void Hudson_BotFightFaceTheJoiner(STRATEGYBLOCK *bot, STRATEGYBLOCK const *joiner)
{
	float const dx = (float)(joiner->DynPtr->Position.vx - bot->DynPtr->Position.vx);
	float const dz = (float)(joiner->DynPtr->Position.vz - bot->DynPtr->Position.vz);
	DYNAMICSBLOCK *const body = bot->DynPtr;

	body->OrientEuler.EulerX = 0;
	body->OrientEuler.EulerY = ((int)(atan2f(dx, dz) * 4096.0f / 6.2831853f)) & 4095;
	body->OrientEuler.EulerZ = 0;
	CreateEulerMatrix(&body->OrientEuler, &body->OrientMat);
	TransposeMatrixCH(&body->OrientMat);
	body->PrevOrientMat = body->OrientMat;
}

// What FindPolygonInLineOfSight's third word is: 0 is everything active, and 1 would be only what's on this machine's screen, which leaves out the walls behind the player.
static const int kLookAtAllThatsActive = 0;

// How far it is from this place to the nearest thing, along the four directions a fight looks. It only looks at this one height, so a low step wouldn't show.
static int Hudson_BotFightRoomAround(VECTORCH *place, DISPLAYBLOCK *leaveOut)
{
	static const int kSides[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
	int nearest = 0x7fffffff;

	for (int side = 0; side < 4; side++)
	{
		VECTORCH direction = { kSides[side][0] * ONE_FIXED, 0, kSides[side][1] * ONE_FIXED };

		FindPolygonInLineOfSight(&direction, place, kLookAtAllThatsActive, leaveOut);

		if (LOS_ObjectHitPtr && LOS_Lambda < nearest)
		{
			nearest = LOS_Lambda;
		}
	}

	// A room has walls. Seeing none in any direction means these rooms aren't active on this machine, so nothing is known about this place.
	return nearest == 0x7fffffff ? 0 : nearest;
}

// How close to the joiner an NPC may be made, and how much room it wants round it. Both in millimetres, and the room is a guess at a predator's width with some to spare.
static const int kNearestAnNpcIsMade = 1500;
// How much room round it a made creature wants, in millimetres: a guess at a Predator's width with some to spare.
static const int kRoomAnNpcNeeds = 1200;

// A queen or a facehugger can't be made during a level, so the host brings the level's own one to this place. False if the level has none.
static bool Hudson_BotFightBringOne(VECTORCH const *from, VECTORCH const *place)
{
	STRATEGYBLOCK *bot = Hudson_BotFightNearest(from);

	// A level's predator can start asleep, as a different kind of thing, until something in the level wakes it. This does what that would do.
	if (!bot && (plan.botFight == kHudsonBotFightPredator || plan.botFight == kHudsonBotFightPlasma))
	{
		extern void ActivateDormantPredator(STRATEGYBLOCK *sbPtr);

		for (int i = 0; i < NumActiveStBlocks && !bot; i++)
		{
			if (ActiveStBlockList[i]->I_SBtype == I_BehaviourDormantPredator)
			{
				LogString(std::string("botfight: woke a level's sleeping predator, named ") + (ActiveStBlockList[i]->name ? ActiveStBlockList[i]->name : "nothing"));
				ActivateDormantPredator(ActiveStBlockList[i]);
				bot = Hudson_BotFightNearest(from);
			}
		}
	}

	if (!bot)
	{
		return false;
	}

	LogString(std::string("botfight: brought the level's own one, named ") + (bot->name ? bot->name : "nothing, or woken"));

	bot->DynPtr->Position = *place;
	bot->DynPtr->PrevPosition = *place;
	bot->containingModule = ModuleFromPosition(const_cast<VECTORCH *>(place), (MODULE *)0);

	// A level's facehugger can float until a trigger wakes it, so this does what the trigger does
	if (bot->I_SBtype == I_BehaviourFaceHugger)
	{
		extern void Wake_Hugger(STRATEGYBLOCK *sbPtr);

		Wake_Hugger(bot);
	}

	return true;
}

// Asks for a picture of what each machine sees, for the proof, unless the plan asks for no net pictures.
static void Hudson_AskForAPicture()
{
	if (!plan.noNetPictures)
	{
		netPictureIsDue = true;
	}
}

// This player turns to look straight at a place.
static void Hudson_FaceThePlace(PLAYER_STATUS *status, VECTORCH const &middle)
{
	aimedThisFrame = true;

	DYNAMICSBLOCK *const body = Player->ObStrategyBlock->DynPtr;

	float const dx = (float)(middle.vx - body->Position.vx);
	float const dz = (float)(middle.vz - body->Position.vz);
	float const across = sqrtf(dx * dx + dz * dz);

	body->OrientEuler.EulerX = 0;
	body->OrientEuler.EulerY = ((int)(atan2f(dx, dz) * 4096.0f / 6.2831853f)) & 4095;
	body->OrientEuler.EulerZ = 0;
	CreateEulerMatrix(&body->OrientEuler, &body->OrientMat);
	TransposeMatrixCH(&body->OrientMat);
	body->AngVelocity.EulerY = 0;
	status->ViewPanX = ((int)(atan2f((float)(middle.vy - Global_VDB_Ptr->VDB_World.vy), across) * 4096.0f / 6.2831853f)) & 4095;
}

// This player turns to look straight at that.
static void Hudson_FaceIt(PLAYER_STATUS *status, STRATEGYBLOCK *target)
{
	VECTORCH middle;

	GetTargetingPointOfObject_Far(target, &middle);
	Hudson_FaceThePlace(status, middle);
}

// This player faces that and fires its own weapon, so that any damage takes the game's real road. A Predator's blades and an Alien's claws only reach so far, so it goes up to the target, a metre short of it, once a second.
static void Hudson_ShootAt(PLAYER_STATUS *status, STRATEGYBLOCK *target, DWORD now)
{
	static DWORD lastStep = 0;
	DYNAMICSBLOCK *const body = Player->ObStrategyBlock->DynPtr;
	VECTORCH middle;

	GetTargetingPointOfObject_Far(target, &middle);

	float const dx = (float)(middle.vx - body->Position.vx);
	float const dz = (float)(middle.vz - body->Position.vz);
	float const across = sqrtf(dx * dx + dz * dz);

	if (AvP.PlayerType != I_Marine && plan.killKind != kHudsonBotFightQueen && across > 1500.0f && now - lastStep >= 1000)
	{
		VECTORCH closer = body->Position;

		lastStep = now;
		closer.vx += (int)(dx * (across - 1000.0f) / across);
		closer.vz += (int)(dz * (across - 1000.0f) / across);
		MoveThePlayerTo(closer);
	}

	Hudson_FaceIt(status, target);
	status->Mvt_InputRequests.Flags.Rqst_FirePrimaryWeapon = 1;
}

// botfight=: the joiner's fight with a creature of the kind the plan names, which the host makes or brings beside him. The log says how the fight goes.
static void Hudson_NetBotFight(PLAYER_STATUS *status, STRATEGYBLOCK *other)
{
	extern HMODELCONTROLLER *Npc_HModelController(STRATEGYBLOCK *sbPtr);
	extern void CreatePredoBot(VECTORCH *position, int weapon);
	extern void CreateXenoborg(VECTORCH *Position, int type);

	static DWORD sawThemAt = 0, lastLine = 0;
	static bool made = false, sawTheBot = false, saidItDied = false;
	DWORD const now = Platform_TickCount();
	STRATEGYBLOCK *const me = Player->ObStrategyBlock;
	char line[480];

	if (!other)
	{
		return;
	}

	if (sawThemAt == 0)
	{
		sawThemAt = now;
	}

	bool const isHost = plan.netMode == kHudsonNetHost || plan.botSingle;

	// A queen's moves depend on the room she's in, so she stays there and the joiner goes to her
	if (plan.botFight == kHudsonBotFightQueen)
	{
		static bool wentToHer = false, wentUpToHer = false;
		SCENEMODULE const *const scene = MainSceneArray[0];

		// Once her ghost is here, up to 6 metres from her and at her height. The middle of the room can be lower than she is, and she won't go after a player down there.
		if ((!isHost || plan.botSingle) && wentToHer && !wentUpToHer)
		{
			if (STRATEGYBLOCK const *const queen = Hudson_BotFightNearest(&me->DynPtr->Position))
			{
				float const dx = (float)(me->DynPtr->Position.vx - queen->DynPtr->Position.vx);
				float const dz = (float)(me->DynPtr->Position.vz - queen->DynPtr->Position.vz);
				float const across = sqrtf(dx * dx + dz * dz);

				wentUpToHer = true;

				if (across > 1.0f)
				{
					VECTORCH place = queen->DynPtr->Position;

					place.vx += (int)(dx * 6000.0f / across);
					place.vz += (int)(dz * 6000.0f / across);

					if (ModuleFromPosition(&place, (MODULE *)0))
					{
						MoveThePlayerTo(place);
						LogString("botfight: the joiner went up to her, at her height");
					}
				}
			}
		}

		if ((!isHost || plan.botSingle) && !wentToHer && now - sawThemAt >= 8000)
		{
			wentToHer = true;
			LogString("botfight: the joiner looks for the room called Hangar");

			for (int i = 0; scene && scene->sm_marray && i < ModuleArraySize; i++)
			{
				MODULE const *const room = scene->sm_marray[i];

				if (room && room->name && _stricmp(room->name, "Hangar") == 0)
				{
					MoveThePlayerTo(room->m_world);
					LogString("botfight: the joiner went to the room called Hangar");
				}
			}
		}
	}

	// The host is only here to run the NPC. If the level's own NPCs killed it, the test would end with it. One that's fighting as well can be hurt, because whether it's hit is part of the test.
	if (isHost && !plan.botSingle && plan.botWeapon == kHudsonBotWeaponNone)
	{
		status->invulnerabilityTimer = ONE_FIXED * 10;
	}

	// The host makes it three metres from the joiner, on the first side with nothing in the way
	if (isHost && !made && plan.botFight == kHudsonBotFightQueen && now - sawThemAt >= 8000)
	{
		made = true;

		if (!plan.botStay && !plan.botSingle)
		{
			Hudson_BotFightSendTheHostAway(other);
		}
	}

	if (isHost && !made && now - sawThemAt >= 8000)
	{
		static const int kSides[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
		VECTORCH there = other->DynPtr->Position;

		// A queen is big, so she needs more room
		int const metres = plan.botFight == kHudsonBotFightQueen ? 6000 : 3000;

		// A place with a clear way from the joiner and room all round it. An NPC made against a wall can't move at all, so this starts as far off as a fight should, and comes nearer until a body fits.
		VECTORCH place = there;
		int away = metres, roomAround = 0;
		bool foundAPlace = false;

		for (; away >= kNearestAnNpcIsMade && !foundAPlace; away -= 500)
		{
			for (int side = 0; side < 4 && !foundAPlace; side++)
			{
				VECTORCH direction = { kSides[side][0] * ONE_FIXED, 0, kSides[side][1] * ONE_FIXED };

				FindPolygonInLineOfSight(&direction, &there, kLookAtAllThatsActive, other->SBdptr);

				if (LOS_ObjectHitPtr && LOS_Lambda <= away)
				{
					continue;
				}

				place = there;
				place.vx += kSides[side][0] * away;
				place.vz += kSides[side][1] * away;
				roomAround = Hudson_BotFightRoomAround(&place, other->SBdptr);
				foundAPlace = roomAround >= kRoomAnNpcNeeds;
			}
		}

		// The sum above takes one more off on its way out
		away += 500;

		static bool saidThereIsNoPlace = false;

		if (!foundAPlace && !saidThereIsNoPlace)
		{
			saidThereIsNoPlace = true;
			LogString("botfight: there's no place near the joiner with room for an NPC");
		}

		if (foundAPlace)
		{
			if (plan.botOwn)
			{
				if (!Hudson_BotFightBringOne(&there, &place))
				{
					LogString("botfight: this level has none of its own of that kind");
				}
			}
			else switch (plan.botFight)
			{
				case kHudsonBotFightAlien: CreateAlienBot(&place, 0); break;
				case kHudsonBotFightMarine: CreateMarineBot(&place, MNPCW_PulseRifle + 1); break;
				case kHudsonBotFightFlame: CreateMarineBot(&place, MNPCW_Flamethrower + 1); break;
				case kHudsonBotFightPredator: CreatePredoBot(&place, 0); break;
				case kHudsonBotFightPlasma: CreatePredoBot(&place, 1); break;
				case kHudsonBotFightXenoborg: CreateXenoborg(&place, 0); break;
				case kHudsonBotFightFacehugger:
				case kHudsonBotFightSentry:
					if (!Hudson_BotFightBringOne(&there, &place))
					{
						LogString("botfight: this level has none of that kind to bring");
					}
					break;
			}

			made = true;

			if (STRATEGYBLOCK *const newOne = Hudson_BotFightNearest(&place))
			{
				Hudson_BotFightFaceTheJoiner(newOne, other);
			}

			// Only now, because the walls near the joiner stop being active on this machine once it has gone
			if (!plan.botStay && !plan.botSingle)
			{
				Hudson_BotFightSendTheHostAway(other);
			}

			_snprintf(line, sizeof(line) - 1, "botfight: the host made one at %d %d %d, %d mm from the joiner, with %d mm of room around it", place.vx, place.vy, place.vz, away, roomAround);
			line[sizeof(line) - 1] = 0;
			LogString(line);
		}
	}

	// The one beside the joiner, not one the level already had somewhere near the host
	STRATEGYBLOCK *const bot = Hudson_BotFightNearest(isHost ? &other->DynPtr->Position : &me->DynPtr->Position);

	if (bot && !sawTheBot && (made || !isHost))
	{
		sawTheBot = true;
		LogString(isHost ? "botfight: the host has it" : "botfight: the joiner can see its ghost");
	}

	if (sawTheBot && !bot && !saidItDied)
	{
		saidItDied = true;
		LogString(isHost ? "botfight: on the host it has died" : "botfight: on the joiner its ghost has gone");
	}

	// How many frames since the last line it and this player were on a floor. The line's "floor" is only the one frame, and being on a floor can flicker from frame to frame at a high frame rate.
	static int framesCounted = 0, itsFramesOnAFloor = 0, myFramesOnAFloor = 0;

	if (bot)
	{
		framesCounted++;
		itsFramesOnAFloor += bot->DynPtr->IsInContactWithFloor ? 1 : 0;
		myFramesOnAFloor += me->DynPtr->IsInContactWithFloor ? 1 : 0;
	}

	if (now - lastLine >= 1000)
	{
		lastLine = now;

		if (bot)
		{
			int const distanceToJoiner = VectorDistance(&bot->DynPtr->Position, isHost ? &other->DynPtr->Position : &me->DynPtr->Position);
			char const *target = "unknown here";
			int state = -1;

			if (isHost)
			{
				STRATEGYBLOCK const *aimedAt = NULL;

				switch (bot->I_SBtype)
				{
					case I_BehaviourMarine: state = (int)((MARINE_STATUS_BLOCK *)bot->SBdataptr)->behaviourState; break;
					case I_BehaviourAlien: state = (int)((ALIEN_STATUS_BLOCK *)bot->SBdataptr)->BehaviourState; break;
					case I_BehaviourPredator:
						// Its state, then which weapon it holds
						state = (int)((PREDATOR_STATUS_BLOCK *)bot->SBdataptr)->behaviourState * 100 + (int)((PREDATOR_STATUS_BLOCK *)bot->SBdataptr)->Selected_Weapon->id;
						break;
					case I_BehaviourXenoborg: state = (int)((XENO_STATUS_BLOCK *)bot->SBdataptr)->behaviourState; break;
					case I_BehaviourQueenAlien:
						// Her state, then the move she's making
						state = (int)((QUEEN_STATUS_BLOCK *)bot->SBdataptr)->QueenState * 100 + (int)((QUEEN_STATUS_BLOCK *)bot->SBdataptr)->current_move;
						break;
					case I_BehaviourFaceHugger: state = (int)((FACEHUGGER_STATUS_BLOCK *)bot->SBdataptr)->nearBehaviourState; break;
					case I_BehaviourAutoGun: state = (int)((AUTOGUN_STATUS_BLOCK *)bot->SBdataptr)->behaviourState; break;
					default: break;
				}

				switch (bot->I_SBtype)
				{
					case I_BehaviourMarine: aimedAt = ((MARINE_STATUS_BLOCK *)bot->SBdataptr)->Target; break;
					case I_BehaviourAlien: aimedAt = ((ALIEN_STATUS_BLOCK *)bot->SBdataptr)->Target; break;
					case I_BehaviourPredator: aimedAt = ((PREDATOR_STATUS_BLOCK *)bot->SBdataptr)->Target; break;
					case I_BehaviourXenoborg: aimedAt = ((XENO_STATUS_BLOCK *)bot->SBdataptr)->Target; break;
					case I_BehaviourQueenAlien: aimedAt = ((QUEEN_STATUS_BLOCK *)bot->SBdataptr)->QueenTargetSB; break;
					case I_BehaviourFaceHugger: aimedAt = ((FACEHUGGER_STATUS_BLOCK *)bot->SBdataptr)->Target; break;
					case I_BehaviourAutoGun: aimedAt = ((AUTOGUN_STATUS_BLOCK *)bot->SBdataptr)->Target; break;
					default: break;
				}

				target = !aimedAt ? "nobody" : (aimedAt == other ? "the joiner" : (aimedAt == me ? "the host" : "something else"));
			}

			bool const isAGhost = bot->I_SBtype == I_BehaviourNetGhost;
			HMODELCONTROLLER const *const model = isAGhost ? &((NETGHOSTDATABLOCK *)bot->SBdataptr)->HModelController : Npc_HModelController(bot);

			char health[40] = "a ghost has no health of its own";

			if (!isAGhost)
			{
				_snprintf(health, sizeof(health) - 1, "health %d", bot->SBDamageBlock.Health >> 16);
			}

			STRATEGYBLOCK const *const joiner = isHost ? other : me;

			// What it's bumping into this frame, and what kind of thing the first of them is. -1 is the level itself.
			int touching = 0, firstTouched = 0;

			for (struct collisionreport const *report = bot->DynPtr->CollisionReportPtr; report; report = report->NextCollisionReportPtr)
			{
				firstTouched = touching == 0 ? (report->ObstacleSBPtr ? (int)report->ObstacleSBPtr->I_SBtype : -1) : firstTouched;
				touching++;
			}

			// Can this machine see it? How cloaked it is here, with 65536 the most, and whether the game put it on this machine's screen this frame.
			int const cloak = isAGhost ? ((NETGHOSTDATABLOCK *)bot->SBdataptr)->CloakingEffectiveness : (bot->I_SBtype == I_BehaviourPredator ? ((PREDATOR_STATUS_BLOCK *)bot->SBdataptr)->CloakingEffectiveness : 0);
			extern DISPLAYBLOCK *OnScreenBlockList[];
			extern int NumOnScreenBlocks;
			bool onMyScreen = false;

			for (int i = 0; i < NumOnScreenBlocks && bot->SBdptr; i++)
			{
				onMyScreen = onMyScreen || OnScreenBlockList[i] == bot->SBdptr;
			}

			char const *const itsRoom = bot->containingModule && bot->containingModule->name ? bot->containingModule->name : "no room";
			char const *const joinersRoom = joiner->containingModule && joiner->containingModule->name ? joiner->containingModule->name : "no room";

			_snprintf(line, sizeof(line) - 1, "botfight: %d mm from the joiner, %s, target %s, %s, sequence %d %d at %d, state %d, it's in %.20s and the joiner's in %.20s, joiner is %s here, speed %d %d, at %d %d %d, floor %d, on a floor %d of %d frames and me %d, touching %d first %d, cloak %d, on my screen %d, I'm at %d %d %d, my health %d", distanceToJoiner, bot->SBdptr ? "near" : "far", target,
				health, model ? model->Sequence_Type : -1, model ? model->Sub_Sequence : -1, model ? model->sequence_timer : -1, state, itsRoom, joinersRoom, joiner->SBdptr ? "near" : "far",
				bot->DynPtr->LinVelocity.vx, bot->DynPtr->LinVelocity.vz, bot->DynPtr->Position.vx, bot->DynPtr->Position.vy, bot->DynPtr->Position.vz, bot->DynPtr->IsInContactWithFloor,
				itsFramesOnAFloor, framesCounted, myFramesOnAFloor, touching, firstTouched, cloak, onMyScreen ? 1 : 0, me->DynPtr->Position.vx, me->DynPtr->Position.vy, me->DynPtr->Position.vz, me->SBDamageBlock.Health >> 16);
			line[sizeof(line) - 1] = 0;
			LogString(line);

			framesCounted = 0;
			itsFramesOnAFloor = 0;
			myFramesOnAFloor = 0;
		}
		else
		{
			_snprintf(line, sizeof(line) - 1, "botfight: none here, my health %d", me->SBDamageBlock.Health >> 16);
			line[sizeof(line) - 1] = 0;
			LogString(line);
		}
	}

	// The joiner holds its fire at first, so the NPC has time to go after it and hit it. Then it faces it and fires, so the NPC can be killed.
	static const DWORD kSecondsBeforeTheJoinerFires = 20;
	static DWORD sawTheGhostAt = 0;

	if (!isHost && bot && bot->SBdptr && sawTheGhostAt == 0)
	{
		sawTheGhostAt = now;
	}

	if (!isHost && bot && sawTheGhostAt != 0 && now - sawTheGhostAt >= kSecondsBeforeTheJoinerFires * 1000 && plan.botWeapon == kHudsonBotWeaponNone)
	{
		Hudson_ShootAt(status, bot, now);
	}

	// botweapon=: a Predator's own weapon, so that this player fights the way a person playing one would. Each player starts counting once it has an NPC here, and both hold their fire for a while, so it has time to fight them.
	if (plan.botWeapon != kHudsonBotWeaponNone)
	{
		extern int SlotForThisWeapon(enum WEAPON_ID weaponID);
		static bool gaveThem = false;
		static DWORD saidItIsHereAt = 0;

		if (!gaveThem)
		{
			gaveThem = true;
			GiveAllWeaponsCheat();
		}

		int const slot = SlotForThisWeapon(plan.botWeapon == kHudsonBotWeaponBlades ? WEAPON_PRED_WRISTBLADE : WEAPON_PRED_SHOULDERCANNON);

		if (slot < 0)
		{
			return;
		}

		if ((int)status->SelectedWeaponSlot != slot)
		{
			status->Mvt_InputRequests.Flags.Rqst_WeaponNo = slot + 1;
		}

		// The cannon runs on the same charge as the cloak
		status->FieldCharge = PLAYERCLOAK_MAXENERGY;

		if (bot && saidItIsHereAt == 0)
		{
			saidItIsHereAt = now;
		}

		if (bot && saidItIsHereAt != 0 && now - saidItIsHereAt >= kSecondsBeforeTheJoinerFires * 1000 && VectorDistance(&bot->DynPtr->Position, &me->DynPtr->Position) < 20000)
		{
			Hudson_ShootAt(status, bot, now);

			// The cannon charges while the trigger's held and fires when it's let go
			if (plan.botWeapon == kHudsonBotWeaponPlasma && now % 2000 >= 1500)
			{
				status->Mvt_InputRequests.Flags.Rqst_FirePrimaryWeapon = 0;
			}
		}
	}
}

// killkind=: can a level's own named NPC really be killed in a network game, by either machine, and does its death move the level on for both? A walk can't show this, because it fires the link with nobody dying.
// The level file says where each one is placed, and the run is told. Early in a level a placed NPC is still there, so the host takes the nearest of that kind to that place. It brings it up to whichever machine is the killer, and that machine shoots it with its own weapon, so the damage takes the game's real road. The killer can't die and doesn't run out of ammunition, because this tests the kill, not the fight, and bringing the NPC over means that how it would have come to the player isn't tested either.
// Each machine says what it saw, and tools/hudson/read-kills.js compares the two logs. A named NPC's ghost has no name on the joiner, so the host says its object number, the joiner says the number of each ghost it sees, and the reader matches them.
static bool Hudson_IsTheKindToKill(STRATEGYBLOCK const *block)
{
	// A predator can start out asleep, as a different kind of thing
	return Hudson_IsOfKind(block, plan.killKind) || (plan.killKind == kHudsonBotFightPredator && block->I_SBtype == I_BehaviourDormantPredator);
}

// A block can be gone by the next frame, so this asks, and never reads one that may have been freed.
static bool Hudson_IsStillThere(STRATEGYBLOCK const *block)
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

// Dying is being in the list and no longer alive. These NPCs turn into a corpse in the same block, so they stop being that kind of thing, and a dead queen stays a queen, in her dead state. A block that's gone from the list hasn't died: the level has started again. Asked only of a block that's still there.
static bool Hudson_HasDied(STRATEGYBLOCK const *block)
{
	if (!Hudson_IsTheKindToKill(block))
	{
		return true;
	}

	return block->I_SBtype == I_BehaviourQueenAlien && ((QUEEN_STATUS_BLOCK const *)block->SBdataptr)->QueenState == QBS_Dead;
}

// Where this one is. A sleeping predator has no body yet, so it says where it will be from what it's going to be woken from.
static bool Hudson_WhereItIs(STRATEGYBLOCK const *block, VECTORCH *where)
{
	if (block->I_SBtype == I_BehaviourDormantPredator)
	{
		// The block keeps its own copy of the level's data for it (bh_predator.h), not a pointer to the level's
		*where = ((DORMANT_PREDATOR_STATUS_BLOCK const *)block->SBdataptr)->toolsData.position;
		return true;
	}

	if (!block->DynPtr)
	{
		return false;
	}

	*where = block->DynPtr->Position;
	return true;
}

// The level's own creature of the kind killkind= names that is nearest the place killat= gives, or NULL.
static STRATEGYBLOCK *Hudson_FindTheOneToKill(void)
{
	VECTORCH place;
	STRATEGYBLOCK *nearest = NULL;
	int nearestDistance = 0;

	place.vx = plan.killX;
	place.vy = plan.killY;
	place.vz = plan.killZ;

	for (int i = 0; i < NumActiveStBlocks; i++)
	{
		STRATEGYBLOCK *const block = ActiveStBlockList[i];

		VECTORCH where;

		if (block && block->SBdataptr && Hudson_IsTheKindToKill(block) && Hudson_WhereItIs(block, &where))
		{
			int const distance = VectorDistance(&place, &where);

			if (!nearest || distance < nearestDistance)
			{
				nearest = block;
				nearestDistance = distance;
			}
		}
	}

	char line[220];
	static const int kMostFromItsPlace = 4000;

	if (!nearest || nearestDistance > kMostFromItsPlace)
	{
		_snprintf(line, sizeof(line) - 1, "killnamed: on the host: nothing of that kind within %d mm of %d %d %d, and the nearest is %d mm away", kMostFromItsPlace, place.vx, place.vy, place.vz, nearest ? nearestDistance : -1);
		line[sizeof(line) - 1] = 0;
		LogString(line);
		return NULL;
	}

	char name[kLevelEventNameLength * 2 + 1];

	LevelEvents_NameAsText(NpcNameInTheLevel(nearest), name);
	_snprintf(line, sizeof(line) - 1, "killnamed: on the host: level name %s, object number %d, kind %d, %d mm from where the level file puts it, in %.24s, health %d", name, *(const int *)&nearest->SBname[4], (int)nearest->I_SBtype, nearestDistance, nearest->containingModule && nearest->containingModule->name ? nearest->containingModule->name : "no room", nearest->SBDamageBlock.Health >> 16);
	line[sizeof(line) - 1] = 0;
	LogString(line + std::string(", ") + HudsonStrategies_Title(nearest));

	// One that's asleep is woken the way its level would wake it. That gives it a new number, so the number is said again.
	if (nearest->I_SBtype == I_BehaviourDormantPredator)
	{
		ActivateDormantPredator(nearest);

		// The game can refuse: in a game with no predators, waking one removes it
		if (!nearest->SBdataptr || !nearest->DynPtr)
		{
			LogString("killnamed: on the host: it was asleep, and waking it removed it");
			return NULL;
		}

		_snprintf(line, sizeof(line) - 1, "killnamed: on the host: it was asleep, and it's awake now: object number %d, kind %d", *(const int *)&nearest->SBname[4], (int)nearest->I_SBtype);
		line[sizeof(line) - 1] = 0;
		LogString(line);
	}

	return nearest;
}

// Both players have to see it, and a rifle can't tell a friend from a target. So the sides are tried in the order that keeps the other player out of the line of fire: straight out to the side first, then away from them, and towards them last of all.
static bool Hudson_BringItToTheKiller(STRATEGYBLOCK *target, STRATEGYBLOCK *killer, STRATEGYBLOCK *otherPlayer)
{
	static const int kSides[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
	int const away = plan.killKind == kHudsonBotFightQueen ? 6000 : 3000; // a queen is big
	VECTORCH there = killer->DynPtr->Position;
	float const toOtherX = (float)(otherPlayer->DynPtr->Position.vx - there.vx);
	float const toOtherZ = (float)(otherPlayer->DynPtr->Position.vz - there.vz);
	float rank[4];
	int order[4] = { 0, 1, 2, 3 };

	for (int side = 0; side < 4; side++)
	{
		float const towards = kSides[side][0] * toOtherX + kSides[side][1] * toOtherZ;

		rank[side] = towards > 0.0f ? towards + 1000000.0f : -towards;
	}

	std::sort(order, order + 4, [&rank](int a, int b) { return rank[a] < rank[b]; });

	for (int tried = 0; tried < 4; tried++)
	{
		int const side = order[tried];
		VECTORCH direction = { kSides[side][0] * ONE_FIXED, 0, kSides[side][1] * ONE_FIXED };

		FindPolygonInLineOfSight(&direction, &there, kLookAtAllThatsActive, killer->SBdptr);

		if (!LOS_ObjectHitPtr || LOS_Lambda > away + 500)
		{
			VECTORCH place = there;
			char line[120];

			place.vx += kSides[side][0] * away;
			place.vz += kSides[side][1] * away;
			target->DynPtr->Position = place;
			target->DynPtr->PrevPosition = place;
			target->containingModule = ModuleFromPosition(&place, (MODULE *)0);
			Hudson_BotFightFaceTheJoiner(target, killer);

			_snprintf(line, sizeof(line) - 1, "killnamed: on the host: brought it to the killer, at %d %d %d", place.vx, place.vy, place.vz);
			line[sizeof(line) - 1] = 0;
			LogString(line);
			return true;
		}
	}

	return false;
}

// A queen's armour never wears down: a rifle takes about 1 health a hit from her 4000. So the killer of a queen is given what a player would really use. A shoulder cannon draws on the field charge, which isn't a magazine, so that's kept full too.
static void Hudson_ArmTheKillerOfAQueen(PLAYER_STATUS *status)
{
	extern int SlotForThisWeapon(enum WEAPON_ID weaponID);
	static bool gaveGuns = false;

	if (!gaveGuns)
	{
		gaveGuns = true;
		GiveAllWeaponsCheat();
		LogString(AvP.PlayerType == I_Predator ? "killnamed: the killer has the shoulder cannon, because a queen's armour never wears down" : "killnamed: the killer has the SADAR, because a queen's armour never wears down");
	}

	int const slot = SlotForThisWeapon(AvP.PlayerType == I_Predator ? WEAPON_PRED_SHOULDERCANNON : WEAPON_SADAR);

	if (slot >= 0 && (int)status->SelectedWeaponSlot != slot)
	{
		status->Mvt_InputRequests.Flags.Rqst_WeaponNo = slot + 1;
	}

	status->FieldCharge = PLAYERCLOAK_MAXENERGY;
}

// The shoulder cannon charges while the trigger's held and fires when it's let go, so its killer lets go now and then. Harmless for any other weapon, so it's only asked of this one.
static void Hudson_LetGoOfTheCannonNowAndThen(PLAYER_STATUS *status, DWORD now)
{
	if (plan.killKind == kHudsonBotFightQueen && AvP.PlayerType == I_Predator && now % 2000 >= 1500)
	{
		status->Mvt_InputRequests.Flags.Rqst_FirePrimaryWeapon = 0;
	}
}

// killkind=: the player goes after the level's own creature of that kind, kills it, and takes pictures after the kill on every machine. The run ends a while after the kill.
static void Hudson_KillNamed(PLAYER_STATUS *status, STRATEGYBLOCK *other)
{
	static const DWORD kLooksAfter = 5000;
	static const DWORD kBringsItAfter = 10000;
	static const DWORD kEndsAfterTheKill = 20000; // long enough for the level to move on, and for each log to say so
	// A picture stops the game for most of a second, so none is taken at the death itself, where it would sit on top of the fall. Two come after it, on every machine, and a level like fall_m ends about 6 seconds after its kill.
	static const DWORD kPictureAfterBringing = 1000;
	static const DWORD kPictureAfterTheDeath = 2000;
	static const DWORD kPictureLongAfterTheDeath = 5000;
	static const DWORD kLooksAtTheBodyFor = 5500; // past the last picture, so that each one shows the body

	static VECTORCH whereItWas = { 0, 0, 0 };
	static DWORD sawThemAt = 0, nextReach = 0, lastLine = 0, diedAt = 0;
	static STRATEGYBLOCK *target = NULL;
	static bool looked = false, brought = false, saidShooting = false, wasInReach = false, saidNear = false;
	static std::vector<int> ghostsSaid;
	static int numberShootingAt = 0;
	static DWORD lastPicture = 0;
	static DWORD ghostWentAt = 0;
	static bool saidAfter = false, saidLongAfter = false;
	DWORD const now = Platform_TickCount();
	bool const isHost = plan.netMode == kHudsonNetHost;
	// killer=nobody: neither machine is the killer, so the NPC is brought to the joiner, both players face it, and nobody fires
	bool const iAmTheKiller = !plan.killerIsNobody && isHost == plan.killerIsHost;
	char line[160];

	if (!other)
	{
		return;
	}

	if (sawThemAt == 0)
	{
		sawThemAt = now;
		HudsonStrategies_LoadRoomList((std::string("HudsonChains\\") + LevelName + ".rooms").c_str());

		if (plan.killerIsNobody)
		{
			LogString("killnamed: killer=nobody, so nobody fires at it: this run watches it fight");
		}
	}

	status->IsImmortal = 1;
	Player->ObStrategyBlock->SBDamageBlock.SB_H_flags.Indestructable = 1;

	if (iAmTheKiller && plan.killKind == kHudsonBotFightQueen)
	{
		Hudson_ArmTheKillerOfAQueen(status);
	}

	// So that a door moving shows in each machine's log
	if (now >= nextReach)
	{
		nextReach = now + 1000;
		HudsonStrategies_SpreadReach();

		if (iAmTheKiller)
		{
			PLAYER_WEAPON_DATA *const weapon = &status->WeaponSlot[status->SelectedWeaponSlot];

			weapon->PrimaryMagazinesRemaining = 9;
		}
	}

	if (isHost)
	{
		if (!looked && now - sawThemAt >= kLooksAfter)
		{
			looked = true;
			target = Hudson_FindTheOneToKill();
		}

		if (target && !Hudson_IsStillThere(target))
		{
			target = NULL;
			LogString("killnamed: on the host it has gone from the list, with no death seen: the level started again, or something removed it");
		}

		// So that it can keep looking at the body once it's dead
		if (target && target->DynPtr)
		{
			whereItWas = target->DynPtr->Position;
		}

		if (target && Hudson_HasDied(target))
		{
			target = NULL;
			diedAt = now;
			LogString("killnamed: on the host it has died");
		}

		if (target && !brought && now - sawThemAt >= kBringsItAfter)
		{
			brought = iAmTheKiller ? Hudson_BringItToTheKiller(target, Player->ObStrategyBlock, other) : Hudson_BringItToTheKiller(target, other, Player->ObStrategyBlock);
		}

		if (target && brought && iAmTheKiller)
		{
			if (!saidShooting)
			{
				saidShooting = true;
				LogString("killnamed: the host is shooting at it");
			}

			Hudson_ShootAt(status, target, now);
			Hudson_LetGoOfTheCannonNowAndThen(status, now);
		}
		else if (target && brought)
		{
			Hudson_FaceIt(status, target);
		}

		if (target && now - lastLine >= 1000)
		{
			lastLine = now;
			_snprintf(line, sizeof(line) - 1, "killnamed: on the host: health %d, at %d %d %d, %d mm from the joiner", target->SBDamageBlock.Health >> 16, target->DynPtr->Position.vx, target->DynPtr->Position.vy, target->DynPtr->Position.vz, VectorDistance(&target->DynPtr->Position, &other->DynPtr->Position));
			line[sizeof(line) - 1] = 0;
			LogString(line);
		}

		// Once it's been brought, so each player's seen it, and again just after it died, when both machines should show the same dead NPC
		if (target && brought && lastPicture == 0 && now - sawThemAt >= kBringsItAfter + kPictureAfterBringing)
		{
			lastPicture = now;
			Hudson_AskForAPicture();
		}

		if (diedAt != 0 && !saidAfter && now - diedAt >= kPictureAfterTheDeath)
		{
			saidAfter = true;
			Hudson_AskForAPicture();
		}

		if (diedAt != 0 && !saidLongAfter && now - diedAt >= kPictureLongAfterTheDeath)
		{
			saidLongAfter = true;
			Hudson_AskForAPicture();
		}

		if (diedAt != 0 && now - diedAt < kLooksAtTheBodyFor)
		{
			Hudson_FaceThePlace(status, whereItWas);
		}

		if (diedAt != 0 && now - diedAt >= kEndsAfterTheKill)
		{
			EndAtOnce("the named NPC has been killed, and the level has had time to move on", kHudsonExitFinished);
		}

		return;
	}

	// The joiner says the number of each ghost of that kind, once, so that the reader can find the host's one among them
	for (int i = 0; i < NumActiveStBlocks && ghostsSaid.size() < 64; i++)
	{
		STRATEGYBLOCK const *const block = ActiveStBlockList[i];

		if (block && block->I_SBtype == I_BehaviourNetGhost && block->SBdataptr && block->DynPtr && Hudson_IsTheKindToKill(block))
		{
			int const number = ((NETGHOSTDATABLOCK const *)block->SBdataptr)->playerObjectId;

			if (std::find(ghostsSaid.begin(), ghostsSaid.end(), number) == ghostsSaid.end())
			{
				ghostsSaid.push_back(number);
				_snprintf(line, sizeof(line) - 1, "killnamed: a ghost on the joiner: object number %d, at %d %d %d", number, block->DynPtr->Position.vx, block->DynPtr->Position.vy, block->DynPtr->Position.vz);
				line[sizeof(line) - 1] = 0;
				LogString(line);
			}
		}
	}

	STRATEGYBLOCK *const ghost = Hudson_NearestOfKind(&Player->ObStrategyBlock->DynPtr->Position, plan.killKind);
	int const inReach = plan.killKind == kHudsonBotFightQueen ? 20000 : 12000;
	bool const ghostInReach = ghost && ghost->I_SBtype == I_BehaviourNetGhost && VectorDistance(&Player->ObStrategyBlock->DynPtr->Position, &ghost->DynPtr->Position) <= inReach;

	if (ghostInReach && iAmTheKiller)
	{
		int const number = ((NETGHOSTDATABLOCK const *)ghost->SBdataptr)->playerObjectId;

		if (number != numberShootingAt)
		{
			numberShootingAt = number;
			_snprintf(line, sizeof(line) - 1, "killnamed: the joiner is shooting at object number %d", number);
			line[sizeof(line) - 1] = 0;
			LogString(line);
		}

		Hudson_ShootAt(status, ghost, now);
		Hudson_LetGoOfTheCannonNowAndThen(status, now);
	}
	else if (ghostInReach)
	{
		Hudson_FaceIt(status, ghost);
	}

	if (ghost && ghost->I_SBtype == I_BehaviourNetGhost && now - lastLine >= 1000)
	{
		NETGHOSTDATABLOCK const *const ghostData = (NETGHOSTDATABLOCK const *)ghost->SBdataptr;
		DYNAMICSBLOCK *const body = Player->ObStrategyBlock->DynPtr;
		float const dx = (float)(ghost->DynPtr->Position.vx - body->Position.vx);
		float const dz = (float)(ghost->DynPtr->Position.vz - body->Position.vz);
		int const off = ((((int)(atan2f(dx, dz) * 4096.0f / 6.2831853f) - body->OrientEuler.EulerY) & 4095) + 2048) % 4096 - 2048;

		lastLine = now;
		_snprintf(line, sizeof(line) - 1, "killnamed: on the joiner: object number %d, at %d %d %d, %d mm from me, drawn here %s, has a model %s, in view %s", ghostData->playerObjectId, ghost->DynPtr->Position.vx, ghost->DynPtr->Position.vy, ghost->DynPtr->Position.vz, VectorDistance(&body->Position, &ghost->DynPtr->Position), ghost->SBdptr ? "yes" : "NO", ghostData->HModelController.Root_Section ? "yes" : "NO", off > -512 && off < 512 ? "yes" : "no");
		line[sizeof(line) - 1] = 0;
		LogString(line);
	}

	// The same moments as the host's. The joiner only knows it has died when its ghost stops being that kind of thing.
	if (ghostInReach && lastPicture == 0)
	{
		lastPicture = now;
	}

	if (ghostInReach && !saidNear && now - lastPicture >= kPictureAfterBringing)
	{
		saidNear = true;
		Hudson_AskForAPicture();
	}

	if (ghostInReach)
	{
		whereItWas = ghost->DynPtr->Position;
	}

	if (wasInReach && !ghostInReach)
	{
		ghostWentAt = now;
	}

	if (ghostWentAt != 0 && now - ghostWentAt < kLooksAtTheBodyFor)
	{
		Hudson_FaceThePlace(status, whereItWas);
	}

	if (ghostWentAt != 0 && !saidAfter && now - ghostWentAt >= kPictureAfterTheDeath)
	{
		saidAfter = true;
		Hudson_AskForAPicture();
	}

	if (ghostWentAt != 0 && !saidLongAfter && now - ghostWentAt >= kPictureLongAfterTheDeath)
	{
		saidLongAfter = true;
		Hudson_AskForAPicture();
	}

	wasInReach = ghostInReach;
}

// Turns him a little towards this, and his gun with his view. A player's direction is kept in OrientMat, and the game works the angles out from that, so that's what has to change. Says how far off he still is, round the level, in 4096ths of a circle.
static int Hudson_TurnTowardsPlace(PLAYER_STATUS *status, VECTORCH const &middle)
{
	static const int kTurnEachSecond = 1400; // in 4096ths of a circle: about a third of a turn
	extern int NormalFrameTime;

	DYNAMICSBLOCK *const body = Player->ObStrategyBlock->DynPtr;

	float const dx = (float)(middle.vx - body->Position.vx);
	float const dz = (float)(middle.vz - body->Position.vz);
	float const across = sqrtf(dx * dx + dz * dz);
	int const facing = ((int)(atan2f((float)body->OrientMat.mat31, (float)body->OrientMat.mat33) * 4096.0f / 6.2831853f)) & 4095;
	int const wantedRound = ((int)(atan2f(dx, dz) * 4096.0f / 6.2831853f)) & 4095;
	int const wantedUpDown = ((int)(atan2f((float)(middle.vy - Global_VDB_Ptr->VDB_World.vy), across) * 4096.0f / 6.2831853f)) & 4095;
	int const most = MUL_FIXED(kTurnEachSecond, NormalFrameTime) + 1;

	body->OrientEuler.EulerX = 0;
	body->OrientEuler.EulerY = HudsonPlan_LookStep(facing, wantedRound, most);
	body->OrientEuler.EulerZ = 0;
	CreateEulerMatrix(&body->OrientEuler, &body->OrientMat);
	TransposeMatrixCH(&body->OrientMat);
	body->AngVelocity.EulerY = 0;
	status->ViewPanX = HudsonPlan_LookStep(status->ViewPanX, wantedUpDown, most);

	int const off = (wantedRound - body->OrientEuler.EulerY) & 4095;

	return off > 2048 ? 4096 - off : off;
}

// Turns the player a little towards this creature, with the gun and the view. Says how far off he still is, in 4096ths of a circle.
static int Hudson_TurnTowards(PLAYER_STATUS *status, STRATEGYBLOCK *target)
{
	VECTORCH middle;

	GetTargetingPointOfObject_Far(target, &middle);
	return Hudson_TurnTowardsPlace(status, middle);
}

// Whether nothing stands between this player's eyes and that place, apart from the thing that's there, if there is one. It looks at all that's active, and not only at what's on this machine's screen.
static bool Hudson_WayIsClearTo(STRATEGYBLOCK *me, VECTORCH const &place, DISPLAYBLOCK const *whatIsThere)
{
	VECTORCH eye = Global_VDB_Ptr->VDB_World;
	VECTORCH there = place;
	VECTORCH direction = { place.vx - eye.vx, place.vy - eye.vy, place.vz - eye.vz };
	int const distance = VectorDistance(&eye, &there);

	Normalise(&direction);
	FindPolygonInLineOfSight(&direction, &eye, 0, me->SBdptr);

	return !LOS_ObjectHitPtr || LOS_ObjectHitPtr == whatIsThere || LOS_Lambda >= distance;
}

// Whether nothing stands between this player's eyes and that creature's targeting point, apart from the creature itself.
static bool Hudson_WayIsClear(STRATEGYBLOCK *me, STRATEGYBLOCK *target)
{
	VECTORCH middle;

	GetTargetingPointOfObject_Far(target, &middle);
	return Hudson_WayIsClearTo(me, middle, target->SBdptr);
}

// In a game with no campaign they can start far apart, too far to see each other. So the joiner goes over to the host for the test, to a spot beside him, and Hudson_SmokeTest puts him back after it.
// Modified 2026-11-10 for the AvP port (#203): a spot used to need only a clear way to it, and on jockey one put the joiner's eyes somewhere dark, with nothing on the
// screen. Now it also needs floor not far below, room above, and a clear view of the host's middle (HudsonPlan_SmokeSpotIsGood), and eight directions are tried, at 3 m and then 5 m.
static void Hudson_SmokeGoOver(STRATEGYBLOCK *me, STRATEGYBLOCK *other)
{
	static const int kCloseEnoughToSee = 8000; // millimetres
	static const int kDistances[2] = { 3000, 5000 };
	static const int kSides[8][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 }, { 1, 1 }, { -1, 1 }, { 1, -1 }, { -1, -1 } };

	if (plan.netMode != kHudsonNetJoin || VectorDistance(&me->DynPtr->Position, &other->DynPtr->Position) <= kCloseEnoughToSee)
	{
		return;
	}

	VECTORCH const there = other->DynPtr->Position;
	VECTORCH middle;

	GetTargetingPointOfObject_Far(other, &middle);

	for (int d = 0; d < 2; d++)
	{
		for (int side = 0; side < 8; side++)
		{
			VECTORCH direction = { kSides[side][0] * ONE_FIXED, 0, kSides[side][1] * ONE_FIXED };
			VECTORCH from = there;

			Normalise(&direction);

			// Nothing in the way to the spot, and a metre past it
			FindPolygonInLineOfSight(&direction, &from, 0, other->SBdptr);

			if (LOS_ObjectHitPtr && LOS_Lambda <= kDistances[d] + 1000)
			{
				continue;
			}

			VECTORCH place = { there.vx + MUL_FIXED(direction.vx, kDistances[d]), there.vy, there.vz + MUL_FIXED(direction.vz, kDistances[d]) };

			// Something to stand on below it (y goes down), and room above it
			VECTORCH down = { 0, ONE_FIXED, 0 };
			VECTORCH up = { 0, -ONE_FIXED, 0 };
			VECTORCH at = place;

			FindPolygonInLineOfSight(&down, &at, 0, other->SBdptr);
			bool const floorHit = LOS_ObjectHitPtr != 0;
			int const floorBelow = LOS_Lambda;

			at = place;
			FindPolygonInLineOfSight(&up, &at, 0, other->SBdptr);
			bool const ceilingHit = LOS_ObjectHitPtr != 0;
			int const ceilingAbove = LOS_Lambda;

			// And nothing between it and his middle, but him
			VECTORCH toHim = { middle.vx - place.vx, middle.vy - place.vy, middle.vz - place.vz };
			int const howFar = VectorDistance(&place, &middle);

			at = place;
			Normalise(&toHim);
			FindPolygonInLineOfSight(&toHim, &at, 0, me->SBdptr);
			bool const wayClear = !LOS_ObjectHitPtr || LOS_ObjectHitPtr == other->SBdptr || LOS_Lambda >= howFar;

			if (!HudsonPlan_SmokeSpotIsGood(floorHit, floorBelow, ceilingHit, ceilingAbove, wayClear))
			{
				continue;
			}

			char line[300];

			smokeCameFrom = me->DynPtr->Position;
			smokeWentOver = true;
			MoveThePlayerTo(place);
			_snprintf(line, sizeof(line) - 1, "smoke: they started too far apart to see each other, so the joiner has gone over to the host, %d mm to one side, with floor %d mm below, %s above, and a clear view of him",
				kDistances[d], floorBelow, ceilingHit ? "room" : "open sky");
			line[sizeof(line) - 1] = 0;
			LogString(line);
			return;
		}
	}

	LogString("smoke: they started too far apart to see each other, and the joiner found no spot beside the host, 3 or 5 m away in 8 directions, with floor, room and a clear view of him");
}

// When two Hudsons join they always look at each other as a smoke test before acting. On every first join and each level's start, in any mode, each player turns to the other, one right and one left
// since they stand side by side, and this machine checks what it can: that the other player's ghost exists, how far it is, that it's in view, and that the game has its model on the list of what's on the screen. A picture
// from this player's eyes is the proof of the rest. It turns him and nothing else, unless they started too far apart, so what a run goes on to measure starts from where it would have. A failed test doesn't stop the run, which
// may still have something to say, but the run doesn't count as a pass: its result, run.txt and the pair's record all say so. True while it's going on, and nothing else a run does may start until it's false.
static bool Hudson_SmokeTest(PLAYER_STATUS *status, STRATEGYBLOCK *me, STRATEGYBLOCK *other, DWORD now)
{
	extern int ObjectIsOnScreen(DISPLAYBLOCK *object);

	if (smokeIsOver)
	{
		return false;
	}

	// One frame after the verdict, because the picture is taken at the end of the frame that gave it
	if (smokeIsFinishing)
	{
		if (smokeWentOver)
		{
			MoveThePlayerTo(smokeCameFrom);
			LogString("smoke: the joiner has gone back to where it started");
		}

		smokeIsOver = true;
		return false;
	}

	// A host can wait a long time on its own, and nothing is wrong with that, so the clock for a body that doesn't come starts once someone else is in the game
	if (smokeWaitingSince == 0)
	{
		for (int i = 0; i < NET_MAXPLAYERS; i++)
		{
			if (netGameData.playerData[i].playerId != 0 && netGameData.playerData[i].playerId != AvPNetID)
			{
				smokeWaitingSince = now;
			}
		}
	}

	char line[300];

	if (other && smokeSawThemAt == 0)
	{
		smokeSawThemAt = now;
		_snprintf(line, sizeof(line) - 1, "smoke: the other player's body is here, %d mm away, and he's turning to it", VectorDistance(&me->DynPtr->Position, &other->DynPtr->Position));
		line[sizeof(line) - 1] = 0;
		LogString(line);
		Hudson_SmokeGoOver(me, other);
	}

	HudsonSmokeFacts facts;
	int apart = 0;

	memset(&facts, 0, sizeof(facts));
	facts.dead = !status->IsAlive;
	facts.bodyHere = other != NULL;
	facts.millisecondsWaiting = smokeWaitingSince != 0 ? now - smokeWaitingSince : 0;
	facts.millisecondsSeen = smokeSawThemAt != 0 ? now - smokeSawThemAt : 0;

	if (other && !facts.dead)
	{
		VECTORCH middle;

		Hudson_TurnTowards(status, other);
		GetTargetingPointOfObject_Far(other, &middle);
		apart = VectorDistance(&me->DynPtr->Position, &other->DynPtr->Position);
		facts.wayClear = Hudson_WayIsClear(me, other);
		facts.facing = HudsonPlan_IsFacing(me->DynPtr->OrientMat.mat31, me->DynPtr->OrientMat.mat33, middle.vx - me->DynPtr->Position.vx, middle.vz - me->DynPtr->Position.vz);
		facts.drawn = other->SBdptr && other->SBdptr->HModelControlBlock && ObjectIsOnScreen(other->SBdptr);
	}

	const char *why = "";
	int const verdict = HudsonPlan_SmokeVerdict(facts, &why);

	if (verdict == kHudsonSmokeWaiting)
	{
		return true;
	}

	if (verdict == kHudsonSmokePassed)
	{
		smokeLevelsPassed++;
		smokePassedThisLevel = true;
	}
	else if (!smokeFailure[0])
	{
		_snprintf(smokeFailure, sizeof(smokeFailure) - 1, "%s, on %s", why, LevelName);
	}

	netPictureIsDue = true;
	netPictureIsTheSmokeTest = true;
	smokeIsFinishing = true;
	_snprintf(line, sizeof(line) - 1, "smoke: %s%s%s on %s, after %lu ms: the other player's body is %s, %d mm away, facing it: %s, on the screen: %s, the way to it: %s. The picture is lamp-%02d-smoke.png", verdict == kHudsonSmokePassed ? "passed" : "failed: ",
		why, "", LevelName, facts.millisecondsSeen, facts.bodyHere ? "here" : "not here", apart, facts.facing ? "yes" : "no", facts.drawn ? "yes" : "no", facts.wayClear ? "clear" : "blocked", lampCompareNumber + 1);
	line[sizeof(line) - 1] = 0;

	if (verdict == kHudsonSmokePassed)
	{
		LogString(line);
	}
	else
	{
		LogErrorString(line);
	}

	return true;
}

// What someone watching a fight wants: each player looking at what's going on, and not at a wall. The fight aims for itself when it's firing, so on those frames this leaves him alone. It only turns him.
static void Hudson_LookAtWhatMatters(PLAYER_STATUS *status, STRATEGYBLOCK *me, STRATEGYBLOCK *other)
{
	static const int kLooksAtAnNpcWithin = 30000; // millimetres

	bool const theFightAimed = aimedThisFrame;

	aimedThisFrame = false;

	if (!plan.lookAllTheTime || theFightAimed || !status->IsAlive)
	{
		return;
	}

	STRATEGYBLOCK *target = other;
	int const kind = plan.killKind != kHudsonBotFightNone ? plan.killKind : plan.botFight;

	if (kind != kHudsonBotFightNone)
	{
		STRATEGYBLOCK *const npc = Hudson_NearestOfKind(&me->DynPtr->Position, kind);

		if (npc && !(plan.killKind != kHudsonBotFightNone && Hudson_HasDied(npc)) && VectorDistance(&me->DynPtr->Position, &npc->DynPtr->Position) <= kLooksAtAnNpcWithin)
		{
			target = npc;
		}
	}

	if (target)
	{
		Hudson_TurnTowards(status, target);
	}
}

// Whether this ghost is someone else's player, as opposed to an NPC's.
static bool Hudson_IsAPlayersGhost(STRATEGYBLOCK const *block)
{
	AVP_BEHAVIOUR_TYPE const type = ((NETGHOSTDATABLOCK const *)block->SBdataptr)->type;

	return type == I_BehaviourMarinePlayer || type == I_BehaviourPredatorPlayer || type == I_BehaviourAlienPlayer;
}

// Everything a siege fights, on this machine: the real thing on the host and a ghost on the joiner. Says how many of each there are, for the log, and how many are close enough to matter. It gives back the nearest one he can really see,
// wherever it is, as a player would, because firing at one behind a wall only hits the wall. NPC marines are counted, and never aimed at: to marine players they're on the same side.
static STRATEGYBLOCK *Hudson_SiegeNearestInView(STRATEGYBLOCK *me, int within, int *aliens, int *marines, int *predators, int *xenoborgs, int *huggers, int *close)
{
	STRATEGYBLOCK *nearest = NULL;
	int nearestDistance = 0;

	*aliens = *marines = *predators = *xenoborgs = *huggers = *close = 0;

	for (int i = 0; i < NumActiveStBlocks; i++)
	{
		STRATEGYBLOCK *const block = ActiveStBlockList[i];

		if (!block || !block->DynPtr || !block->SBdataptr)
		{
			continue;
		}

		int *const count = Hudson_IsOfKind(block, kHudsonBotFightAlien) ? aliens : Hudson_IsOfKind(block, kHudsonBotFightMarine) ? marines : Hudson_IsOfKind(block, kHudsonBotFightPredator) ? predators : Hudson_IsOfKind(block, kHudsonBotFightXenoborg) ? xenoborgs : Hudson_IsOfKind(block, kHudsonBotFightFacehugger) ? huggers : NULL;

		if (!count)
		{
			continue;
		}

		(*count)++;

		if (count == marines)
		{
			continue;
		}

		int const distance = VectorDistance(&me->DynPtr->Position, &block->DynPtr->Position);

		if (distance > within)
		{
			continue;
		}

		(*close)++;

		if ((!nearest || distance < nearestDistance) && Hudson_WayIsClear(me, block))
		{
			nearest = block;
			nearestDistance = distance;
		}
	}

	return nearest;
}

// Finds a room by its name, in the way a name can be written on a command line: with _ for a space.
static MODULE *Hudson_RoomNamedOnTheCommandLine(const char *wanted)
{
	for (int i = 0; i < AIModuleArraySize; i++)
	{
		for (MODULE **each = AIModuleArray[i].m_module_ptrs; each && *each; each++)
		{
			char const *name = (*each)->name;
			char const *word = wanted;

			while (name && *name && *word && (tolower((unsigned char)*name) == tolower((unsigned char)*word) || (*name == ' ' && *word == '_')))
			{
				name++;
				word++;
			}

			if (name && *name == 0 && *word == 0)
			{
				return *each;
			}
		}
	}

	return NULL;
}

// A player stands a little above a room's floor, which is the bottom of its box, and settles.
static const int kSiegeAboveTheFloor = 110;

// Puts a place that's about right on the floor below it, a little above it, as a body stands. It looks straight down from a metre and a half above, as far as four metres below, so that ground a little higher or lower than
// where it was asked for is found too. A room's box isn't its floor, and the open ground of a level isn't flat: things made at the wrong height sank and stuck for good. Looking only works where the room is awake, and gives false
// with no floor found, and then nothing should be made there.
static bool Hudson_SiegePutOnTheFloor(VECTORCH *place, STRATEGYBLOCK *me)
{
	static const int kLookFromAbove = 1500; // millimetres
	static const int kLookBelow = 4000;

	VECTORCH from = *place;
	VECTORCH down = { 0, ONE_FIXED, 0 };

	from.vy -= kLookFromAbove;

	MODULE *const there = ModuleFromPosition(&from, (MODULE *)0);

	if (!there || !ModuleCurrVisArray || !ModuleCurrVisArray[there->m_index])
	{
		return false;
	}

	FindPolygonInLineOfSight(&down, &from, 0, me->SBdptr);

	if (!LOS_ObjectHitPtr || LOS_Lambda > kLookFromAbove + kLookBelow)
	{
		return false;
	}

	place->vy = from.vy + LOS_Lambda - kSiegeAboveTheFloor;
	return true;
}

// A xenoborg is made asleep, and only wakes after a while once it notices someone. One the siege makes starts waking straight away, which takes it a few seconds, the same way it wakes when it's hurt. CreateXenoborg doesn't say what it
// made, and the only one standing exactly there, before anything has moved, is the one it just made.
static void Hudson_SiegeWakeTheXenoborgAt(VECTORCH const &place)
{
	extern void Xeno_Enter_PowerUp_State(STRATEGYBLOCK *sbPtr);

	for (int i = 0; i < NumActiveStBlocks; i++)
	{
		STRATEGYBLOCK *const block = ActiveStBlockList[i];

		if (block && block->I_SBtype == I_BehaviourXenoborg && block->DynPtr && block->SBdataptr && block->DynPtr->Position.vx == place.vx && block->DynPtr->Position.vz == place.vz)
		{
			Xeno_Enter_PowerUp_State(block);
			return;
		}
	}
}

// Whether this is one of the players' own side: a friendly marine, a sentry gun, or a player.
static bool Hudson_IsOneOfOurs(STRATEGYBLOCK const *block)
{
	if (!block)
	{
		return false;
	}

	if (block->I_SBtype == I_BehaviourMarine || block->I_SBtype == I_BehaviourAutoGun || block->I_SBtype == I_BehaviourMarinePlayer)
	{
		return true;
	}

	return block->I_SBtype == I_BehaviourNetGhost && block->SBdataptr && Hudson_IsAPlayersGhost(block);
}

// Whether one of his own side is in the way: the first thing along the way he's facing, or anything of ours nearer than the target and close to the line to it. A player in a fight doesn't fire through a friend or past his ear, and
// the game's own friendly fire setting only covers players. The smart gun steers its shots towards what it's tracking, and the minigun spreads them, so the line he faces isn't the only one that matters: between them they killed
// both friendly marines in every run that only looked along it.
static bool Hudson_OneOfOursIsInTheWay(STRATEGYBLOCK *me, STRATEGYBLOCK *target)
{
	static const float kNearTheLine = 0.26f; // radians, about 15 degrees either side of the line to the target
	static const int kMuchNearer = 1000;     // millimetres: something of ours only counts if it's nearer than the target by at least this

	VECTORCH const &mine = me->DynPtr->Position;
	VECTORCH const &theirs = target->DynPtr->Position;
	float const towardsTarget = atan2f((float)(theirs.vx - mine.vx), (float)(theirs.vz - mine.vz));
	int const targetAway = VectorDistance(const_cast<VECTORCH *>(&mine), const_cast<VECTORCH *>(&theirs));

	for (int i = 0; i < NumActiveStBlocks; i++)
	{
		STRATEGYBLOCK *const block = ActiveStBlockList[i];

		if (!block || block == me || block == target || !block->DynPtr || !Hudson_IsOneOfOurs(block))
		{
			continue;
		}

		VECTORCH const &friendAt = block->DynPtr->Position;
		int const friendAway = VectorDistance(const_cast<VECTORCH *>(&mine), const_cast<VECTORCH *>(&friendAt));

		if (friendAway + kMuchNearer > targetAway)
		{
			continue;
		}

		float off = atan2f((float)(friendAt.vx - mine.vx), (float)(friendAt.vz - mine.vz)) - towardsTarget;

		while (off > 3.14159265f) off -= 6.2831853f;
		while (off < -3.14159265f) off += 6.2831853f;

		if (off < kNearTheLine && off > -kNearTheLine)
		{
			return true;
		}
	}

	VECTORCH eye = Global_VDB_Ptr->VDB_World;
	VECTORCH middle;

	GetTargetingPointOfObject_Far(target, &middle);

	DYNAMICSBLOCK const *const body = me->DynPtr;
	float const across = sqrtf((float)(middle.vx - eye.vx) * (float)(middle.vx - eye.vx) + (float)(middle.vz - eye.vz) * (float)(middle.vz - eye.vz));
	VECTORCH direction = { (int)((float)body->OrientMat.mat31 / 65536.0f * across), middle.vy - eye.vy, (int)((float)body->OrientMat.mat33 / 65536.0f * across) };

	Normalise(&direction);
	FindPolygonInLineOfSight(&direction, &eye, 0, me->SBdptr);

	return LOS_ObjectHitPtr && LOS_ObjectHitPtr != target->SBdptr && Hudson_IsOneOfOurs(LOS_ObjectHitPtr->ObStrategyBlock);
}

// The Stranded test's ending, 30 seconds before the run's own: the host makes a ring of facehuggers round the players, on every side, on open floor with room to stand, a little way out so that they have time to wake and close in.
// Says how many it made. It stops short of the game's limit on things in a level, keeping some for everything else.
static int Hudson_SiegeTheFinale(STRATEGYBLOCK *me)
{
	extern void CreateFacehugger(VECTORCH *Position);

	static const int kHowMany = 12;
	static const int kTries = 16;                         // places round the circle, a sixteenth of a turn apart
	static const int kRings[] = { 18000, 15000, 12000 }; // millimetres out, the furthest tried first
	static const int kBlocksKeptFree = 100;

	int made = 0;

	for (int tried = 0; tried < kTries && made < kHowMany; tried++)
	{
		// Every other place first, so that with too little room they still come from all sides
		int const step = (tried * 2) % kTries + (tried >= kTries / 2 ? 1 : 0);
		float const angle = (float)step * 6.2831853f / (float)kTries;

		for (size_t ring = 0; ring < sizeof(kRings) / sizeof(kRings[0]); ring++)
		{
			if (maxstblocks - NumActiveStBlocks < kBlocksKeptFree)
			{
				LogString("siege: the finale stopped early, to leave the level room for everything else");
				return made;
			}

			VECTORCH place = me->DynPtr->Position;

			place.vx += (int)(sinf(angle) * kRings[ring]);
			place.vz += (int)(cosf(angle) * kRings[ring]);

			if (!Hudson_SiegePutOnTheFloor(&place, me) || !ModuleFromPosition(&place, (MODULE *)0) || Hudson_BotFightRoomAround(&place, me->SBdptr) < kRoomAnNpcNeeds)
			{
				continue;
			}

			char line[140];

			// A facehugger the test makes starts on its feet and running, so it needs no waking
			CreateFacehugger(&place);
			made++;
			_snprintf(line, sizeof(line) - 1, "siege: the finale: a facehugger at %d %d %d, %d mm away", place.vx, place.vy, place.vz, kRings[ring]);
			line[sizeof(line) - 1] = 0;
			LogString(line);
			break;
		}
	}

	return made;
}

// The host makes one alien or xenoborg across a room, at this z, where there's space for it. It goes across in turn, so they don't all come from one place. In the room the players are in, it also has to be where it can be seen coming. Says whether it found anywhere.
static bool Hudson_SiegeMakeOne(int kind, STRATEGYBLOCK *me, MODULE const *room, int alongZ, bool needsView)
{
	extern void CreateXenoborg(VECTORCH *Position, int type);

	static const int kPlacesAcross = 5;
	static int nextPlace = 0;

	int const across = room->m_maxx - room->m_minx;

	for (int tried = 0; tried < kPlacesAcross; tried++)
	{
		int const along = (nextPlace + tried) % kPlacesAcross;
		VECTORCH place = room->m_world;

		place.vx += room->m_minx + across * (along + 1) / (kPlacesAcross + 1);
		place.vy += room->m_maxy - kSiegeAboveTheFloor;
		place.vz += alongZ;

		if (!Hudson_SiegePutOnTheFloor(&place, me) || !ModuleFromPosition(&place, (MODULE *)0) || Hudson_BotFightRoomAround(&place, me->SBdptr) < kRoomAnNpcNeeds || (needsView && !Hudson_WayIsClearTo(me, place, NULL)))
		{
			continue;
		}

		char line[160];

		nextPlace = along + 1;

		if (kind == kHudsonBotFightXenoborg)
		{
			CreateXenoborg(&place, 0);
			Hudson_SiegeWakeTheXenoborgAt(place);
		}
		else
		{
			CreateAlienBot(&place, 0);
		}

		_snprintf(line, sizeof(line) - 1, "siege: the host made %s at %d %d %d, %d mm away, in %.30s", kind == kHudsonBotFightXenoborg ? "a xenoborg" : "an alien", place.vx, place.vy, place.vz, VectorDistance(&me->DynPtr->Position, &place), room->name ? room->name : "no room");
		line[sizeof(line) - 1] = 0;
		LogString(line);
		return true;
	}

	return false;
}

// The host makes a xenoborg in a room further off, on its floor. A room's box isn't its floor: in canyon 02 the bottom of the box was below the ground, and xenoborgs made there sank, stuck for good. So it looks straight down for the
// floor at a few places across the middle of the room, and makes it on the first it finds with room round it. Looking only works where the room is awake, so a room out of sight makes none, and they come from where the others do.
static bool Hudson_SiegeMakeFarOff(STRATEGYBLOCK *me, MODULE const *farRoom)
{
	extern void CreateXenoborg(VECTORCH *Position, int type);

	static const int kPlacesAcross = 5;
	static const int kLookFromAbove = 300;  // millimetres above the bottom of the room's box
	static bool saidAsleep = false, saidNoFloor = false;

	int const across = farRoom->m_maxx - farRoom->m_minx;

	for (int tried = 0; tried < kPlacesAcross; tried++)
	{
		VECTORCH place = farRoom->m_world;

		place.vx += farRoom->m_minx + across * (tried + 1) / (kPlacesAcross + 1);
		place.vy += farRoom->m_maxy - kLookFromAbove;
		place.vz += (farRoom->m_minz + farRoom->m_maxz) / 2;

		MODULE *const there = ModuleFromPosition(&place, (MODULE *)0);

		if (!there)
		{
			continue;
		}

		if (!ModuleCurrVisArray || !ModuleCurrVisArray[there->m_index])
		{
			if (!saidAsleep)
			{
				saidAsleep = true;
				LogString(std::string("siege: ") + (farRoom->name ? farRoom->name : "the far room") + " is out of sight, so asleep, and no floor can be found there: xenoborgs come from where the others do while it is");
			}

			return false;
		}

		if (!Hudson_SiegePutOnTheFloor(&place, me) || !ModuleFromPosition(&place, (MODULE *)0) || Hudson_BotFightRoomAround(&place, me->SBdptr) < kRoomAnNpcNeeds)
		{
			continue;
		}

		char line[170];

		CreateXenoborg(&place, 0);
		Hudson_SiegeWakeTheXenoborgAt(place);
		_snprintf(line, sizeof(line) - 1, "siege: the host made a xenoborg at %d %d %d, %d mm away, in %.30s, on a floor it found", place.vx, place.vy, place.vz, VectorDistance(&me->DynPtr->Position, &place), farRoom->name ? farRoom->name : "no room");
		line[sizeof(line) - 1] = 0;
		LogString(line);
		return true;
	}

	if (!saidNoFloor)
	{
		saidNoFloor = true;
		LogString(std::string("siege: no floor with room round it was found across ") + (farRoom->name ? farRoom->name : "the far room") + " just then, so that xenoborg comes from where the others do. This only says so the first time");
	}

	return false;
}

// The host makes a predator or a facehugger close by, on any side, that he has to turn round and deal with. It starts a couple of dozen metres away on the same floor, with room to stand and in view. A predator starts cloaked. The places
// spread out round him by the same steps each run, so that two runs can be compared, and nothing else's random numbers are used up.
static bool Hudson_SiegeMakeNearby(int kind, STRATEGYBLOCK *me)
{
	extern void CreatePredoBot(VECTORCH *position, int weapon);
	extern void CreateFacehugger(VECTORCH *Position);

	static const int kTries = 12;
	static const int kNearest = 20000, kWidthOfTheRing = 5000; // millimetres
	static const int kStepRound = 1565;                        // in 4096ths of a circle: this step never falls back on where it's been
	static int round = 0, step = 0;

	for (int tried = 0; tried < kTries; tried++)
	{
		round = (round + kStepRound) & 4095;
		step++;

		float const angle = (float)round * 6.2831853f / 4096.0f;
		int const away = kNearest + (step * 1700) % kWidthOfTheRing;
		VECTORCH place = me->DynPtr->Position;

		place.vx += (int)(sinf(angle) * away);
		place.vz += (int)(cosf(angle) * away);

		if (!Hudson_SiegePutOnTheFloor(&place, me) || !ModuleFromPosition(&place, (MODULE *)0) || Hudson_BotFightRoomAround(&place, me->SBdptr) < kRoomAnNpcNeeds || !Hudson_WayIsClearTo(me, place, NULL))
		{
			continue;
		}

		bool cloaked = false;

		if (kind == kHudsonBotFightPredator)
		{
			CreatePredoBot(&place, 0);

			// It doesn't say what it made, and the only one standing exactly there, before anything has moved, is the one it just made. This is how the game itself starts a cloak.
			for (int i = 0; i < NumActiveStBlocks && !cloaked; i++)
			{
				STRATEGYBLOCK *const block = ActiveStBlockList[i];

				if (block && block->I_SBtype == I_BehaviourPredator && block->DynPtr && block->SBdataptr && block->DynPtr->Position.vx == place.vx && block->DynPtr->Position.vz == place.vz)
				{
					PREDATOR_STATUS_BLOCK *const predator = (PREDATOR_STATUS_BLOCK *)block->SBdataptr;

					predator->CloakStatus = PCLOAK_Activating;
					predator->CloakTimer = ONE_FIXED - 1;
					cloaked = true;
				}
			}
		}
		else
		{
			CreateFacehugger(&place);
		}

		char line[170];

		_snprintf(line, sizeof(line) - 1, "siege: the host made %s at %d %d %d, %d mm away", kind == kHudsonBotFightPredator ? (cloaked ? "a cloaked predator" : "a predator it couldn't cloak") : "a facehugger", place.vx, place.vy, place.vz, away);
		line[sizeof(line) - 1] = 0;
		LogString(line);
		return true;
	}

	return false;
}

// Whether no wall or floor of the level is between the camera and this place. Hudson_WayIsClearTo also counts anything else the line hits, and from the camera that is the marine's own body, a few hundred millimetres in
// front of it (the log of 2026-12-15 showed it: every place was turned down for a thing of the marine's kind, 330 mm along). The camera tests above count only a room's own polygons for the same reason.
static bool Hudson_NoWallBetweenTheCameraAnd(STRATEGYBLOCK *me, VECTORCH const &place, int slack)
{
	VECTORCH eye = Global_VDB_Ptr->VDB_World;
	VECTORCH there = place;
	VECTORCH direction = { place.vx - eye.vx, place.vy - eye.vy, place.vz - eye.vz };
	int const distance = VectorDistance(&eye, &there);

	Normalise(&direction);
	FindPolygonInLineOfSight(&direction, &eye, kLookAtAllThatsActive, me->SBdptr);

	// slack: how far short of the place a wall may be hit and still not count, for a place that is itself on a wall
	return !(LOS_ObjectHitPtr && LOS_ObjectHitPtr->ObMyModule && LOS_Lambda < distance - slack);
}

// A cloaked Predator in front of him (cloak=yes). The places are tried nearest the log's 4 m first, then others, each needing what a siege's NPC needs: a floor under it, a module of the level, room round it, and no wall
// between the camera and it. The Predator is made by the same call as a siege's and set cloaking as that is: the only one standing exactly there, before anything has moved, is the one just made. Nothing is random.
// True when one was made, and the log says where, or why not.
static bool Hudson_MakeACloakedPredatorAhead(STRATEGYBLOCK *me)
{
	extern void CreatePredoBot(VECTORCH *position, int weapon);

	static const int kAhead[] = { 4000, 3000, 5000, 6000, 2500 };   // millimetres

	float const forwardX = (float)me->DynPtr->OrientMat.mat31 / (float)ONE_FIXED;
	float const forwardZ = (float)me->DynPtr->OrientMat.mat33 / (float)ONE_FIXED;
	char why[800] = "";   // for each distance tried, the first test that turned the place down

	for (size_t tried = 0; tried < sizeof(kAhead) / sizeof(kAhead[0]); tried++)
	{
		VECTORCH place = me->DynPtr->Position;
		char const *turnedDown = NULL;
		char inTheWay[150];

		place.vx += (int)(forwardX * (float)kAhead[tried]);
		place.vz += (int)(forwardZ * (float)kAhead[tried]);

		if (!Hudson_SiegePutOnTheFloor(&place, me))
		{
			turnedDown = "no floor found (or that room is asleep)";
		}
		else if (!ModuleFromPosition(&place, (MODULE *)0))
		{
			turnedDown = "no room of the level there";
		}
		else if (Hudson_BotFightRoomAround(&place, me->SBdptr) < kRoomAnNpcNeeds)
		{
			turnedDown = "walls too close";
		}
		else if (!Hudson_NoWallBetweenTheCameraAnd(me, place, 0))
		{
			// The call has just left its answer in LOS_*: what was hit, and how far off, against how far the place is.
			_snprintf(inTheWay, sizeof(inTheWay) - 1, "a wall in the way (it was hit %d mm along, the place is %d mm off; strategy type %d, belongs to a room: %s)", LOS_Lambda, VectorDistance(&Global_VDB_Ptr->VDB_World, &place), (LOS_ObjectHitPtr && LOS_ObjectHitPtr->ObStrategyBlock) ? (int)LOS_ObjectHitPtr->ObStrategyBlock->I_SBtype : -1, (LOS_ObjectHitPtr && LOS_ObjectHitPtr->ObMyModule) ? "yes" : "no");
			inTheWay[sizeof(inTheWay) - 1] = 0;
			turnedDown = inTheWay;
		}

		if (turnedDown)
		{
			size_t const used = strlen(why);

			_snprintf(why + used, sizeof(why) - 1 - used, "%s%d mm: %s", used ? "; " : "", kAhead[tried], turnedDown);
			why[sizeof(why) - 1] = 0;
			continue;
		}

		CreatePredoBot(&place, 0);

		bool cloaked = false;

		for (int i = 0; i < NumActiveStBlocks && !cloaked; i++)
		{
			STRATEGYBLOCK *const block = ActiveStBlockList[i];

			if (block && block->I_SBtype == I_BehaviourPredator && block->DynPtr && block->SBdataptr && block->DynPtr->Position.vx == place.vx && block->DynPtr->Position.vz == place.vz)
			{
				PREDATOR_STATUS_BLOCK *const predator = (PREDATOR_STATUS_BLOCK *)block->SBdataptr;

				predator->CloakStatus = PCLOAK_Activating;
				predator->CloakTimer = ONE_FIXED - 1;
				cloakedPredatorMade = block;
				cloaked = true;
			}
		}

		char line[190];

		_snprintf(line, sizeof(line) - 1, "hudson: cloak=yes: %s at %d %d %d, %d mm ahead of him", cloaked ? "a cloaked predator was made" : "a predator was made but couldn't be found to cloak", place.vx, place.vy, place.vz, kAhead[tried]);
		line[sizeof(line) - 1] = 0;
		LogString(line);

		if (cloaked)
		{
			cloakedPredatorsMade++;
		}

		return cloaked;
	}

	char line[1100];

	_snprintf(line, sizeof(line) - 1, "hudson: cloak=yes: no place with a floor, room round it and a clear way from him was found ahead of him (2.5 to 6 m), so no predator was made at this hold. Turned down: %s", why);
	line[sizeof(line) - 1] = 0;
	LogString(line);
	return false;
}

// Is the Predator cloak= made last still in the level?
static bool Hudson_TheCloakedPredatorIsStillThere()
{
	for (int i = 0; cloakedPredatorMade && i < NumActiveStBlocks; i++)
	{
		if (ActiveStBlockList[i] == cloakedPredatorMade && cloakedPredatorMade->I_SBtype == I_BehaviourPredator)
		{
			return true;
		}
	}

	return false;
}

// The plot film (plotfilm=): the level's plot message fired through the call a mission's message makes. It says whether a screen is playing it afterwards, from the same answer the sound code asks for the film's frame.
// A Hudson run never looks for the level's film screens when the level loads (winmain.cpp says so in the log), so without a look here the message would always find no screen: this run asked for a film, so it looks.
static void Hudson_StartThePlotFilm()
{
	extern void StartTriggerPlotFMV(int number);
	extern void GetFMVInformation(int *messageNumberPtr, int *frameNumberPtr);

	char line[190];

	_snprintf(line, sizeof(line) - 1, "hudson: plotfilm=%d: firing plot message %d, as a mission's message does", plan.plotFilm, plan.plotFilm);
	line[sizeof(line) - 1] = 0;
	LogString(line);

	Hudson_LookForTheFilmScreens();
	StartTriggerPlotFMV(plan.plotFilm);

	int message = 0, frame = 0;

	GetFMVInformation(&message, &frame);
	plotFilmState = message == plan.plotFilm ? 1 : 2;

	_snprintf(line, sizeof(line) - 1, "hudson: plotfilm=%d: %s", plan.plotFilm, plotFilmState == 1 ? "the film is playing on a screen" : "no screen is playing it (the film code's own line above says why: this level has no film screen, or the file isn't there)");
	line[sizeof(line) - 1] = 0;
	LogString(line);
}

// What cloak= and plotfilm= ask at a hold's start. A cloaked Predator once at a time, the plot message once in the run.
static void Hudson_ShowWhatThisRunAsksFor(STRATEGYBLOCK *marine)
{
	if (plan.cloakedPredator)
	{
		if (Hudson_TheCloakedPredatorIsStillThere())
		{
			LogString("hudson: cloak=yes: the predator made at an earlier hold is still in the level, so no other was made");
		}
		else
		{
			Hudson_MakeACloakedPredatorAhead(marine);
		}
	}

	if (plan.plotFilm && plotFilmState == 0)
	{
		// He was stood in front of the screen when he was made, and has settled since: is there a clear view of it from his eyes? The screen is on a wall itself, so a hit a hand's breadth short of it still counts as the screen.
		if (filmScreenIsTheWall)
		{
			VECTORCH const middle = { filmScreenMiddle[0], filmScreenMiddle[1], filmScreenMiddle[2] };

			if (!Hudson_NoWallBetweenTheCameraAnd(marine, middle, 200))
			{
				LogString("hudson: plotfilm=: no clear view of the film screen from where he stands: a wall of the level is in the way");
				EndTheLevel("plotfilm= has no clear view of the film screen from where he stands", kHudsonExitNoSuchWall);
				return;
			}
		}

		Hudson_StartThePlotFilm();
	}
}

// The two marines on the players' side. They stand either side of the players and a little ahead, in both windows and out of the line from the players and the guns to the canyon, on guard and facing the same way. NPC marines don't shoot marine players, and sentry guns and these players don't shoot them.
static void Hudson_SiegeMakeTheMarines(STRATEGYBLOCK *me, VECTORCH const &lookingAt)
{
	static const int kToTheSide = 14500; // millimetres: 10 metres outside each gun, so that the guns are out of their line of fire towards the canyon
	static const int kAhead = 2000;      // and a little ahead of the host, behind the guns' line

	for (int side = -1; side <= 1; side += 2)
	{
		VECTORCH place = me->DynPtr->Position;
		char line[150];

		place.vx += side * kToTheSide;
		place.vz += kAhead;

		if (!Hudson_SiegePutOnTheFloor(&place, me) || !ModuleFromPosition(&place, (MODULE *)0) || Hudson_BotFightRoomAround(&place, me->SBdptr) < kRoomAnNpcNeeds)
		{
			_snprintf(line, sizeof(line) - 1, "siege: there's no room for a friendly marine at %d %d %d", place.vx, place.vy, place.vz);
			line[sizeof(line) - 1] = 0;
			LogString(line);
			continue;
		}

		STRATEGYBLOCK *const made = CreateMarineBot(&place, MNPCW_PulseRifle + 1);

		// The way the level file sets up a guard: this is his post, and that's what he faces. A guard walks back to his post if he's anywhere else, and one made during a level never had one. He starts with as much health as the siege keeps him at.
		if (made)
		{
			Marine_GuardAndFace(made, &lookingAt);
			made->SBDamageBlock.Health = 1000 << ONE_FIXED_SHIFT;
		}

		_snprintf(line, sizeof(line) - 1, "siege: the host made a friendly marine at %d %d %d, %s", place.vx, place.vy, place.vz, made ? "on guard" : "or tried to, and couldn't");
		line[sizeof(line) - 1] = 0;
		LogString(line);
	}
}

// What a blow came from, by the ammunition the game gave it, in words. Players' own guns are named by who carries them in a siege.
static const char *Hudson_WhatHit(int ammunition)
{
	switch (ammunition)
	{
		case AMMO_SMARTGUN: return "the host's smart gun";
		case AMMO_MINIGUN: return "the joiner's minigun";
		case AMMO_AUTOGUN: return "a sentry gun";
		case AMMO_10MM_CULW_NPC: return "a friendly marine's rifle";
		case AMMO_ALIEN_CLAW:
		case AMMO_NPC_ALIEN_CLAW: return "an alien's claw";
		case AMMO_ALIEN_TAIL:
		case AMMO_NPC_ALIEN_TAIL: return "an alien's tail";
		case AMMO_NPC_ALIEN_BITE:
		case AMMO_ALIEN_BITE_KILLSECTION: return "an alien's bite";
		case AMMO_ALIEN_FRAG: return "an alien's acid blood";
		case AMMO_ALIEN_DEATH: return "an alien dying";
		case AMMO_XENOBORG: return "a xenoborg";
		case AMMO_FACEHUGGER: return "a facehugger";
		case AMMO_PRED_WRISTBLADE:
		case AMMO_HEAVY_PRED_WRISTBLADE: return "a predator's blades";
		case AMMO_PRED_PISTOL:
		case AMMO_PREDPISTOL_STRIKE: return "a predator's pistol";
		case AMMO_PRED_ENERGY_BOLT:
		case AMMO_PLASMACASTER_NPCKILL:
		case AMMO_PLASMACASTER_PCKILL: return "a predator's plasma caster";
		case AMMO_PRED_DISC:
		case AMMO_PRED_DISC_PM: return "a predator's disc";
		case AMMO_NPC_PRED_STAFF:
		case AMMO_PRED_STAFF: return "a predator's staff";
		case AMMO_NPC_OBSTACLE_CLEAR:
		case AMMO_ALIEN_OBSTACLE_CLEAR: return "something clearing its way";
		default: return NULL;
	}
}

// Blows on the friendly marines and the sentry guns since the last line, counted by what they came from. There are only ever a few of these, so a short list will do.
struct SiegeBlows
{
	STRATEGYBLOCK const *target;
	int ammunition;
	int count;
};

// The blows on the friendly marines and sentry guns since the last line, counted by what they came from. It has room for 32 of them.
static SiegeBlows siegeBlows[32];
// How many places of siegeBlows are in use.
static int siegeBlowsNoted = 0;

// Blows turned away from this machine's own player since the last line, counted by what they came from, with the sum of the damage each would have done before armour.
static int siegeHitsTurnedAway[256];
// For each kind of ammunition, the sum of the damage before armour of the blows turned away from this player since the last line.
static int siegeDamageTurnedAway[256];

// In a siege, where the players cannot die: counts a blow on this player and the damage it would have done, and says true so that the game turns it away. False outside a siege and for any other target.
bool Hudson_SiegeTurnsAwayHit(STRATEGYBLOCK const *player, DAMAGE_PROFILE const *damage, int multiple)
{
	if (!HudsonRunIsOn || !HudsonPlan_PlayersCannotDie(plan) || !player || !damage)
	{
		return false;
	}

	int const ammunition = (int)damage->Id;
	int const kind = ammunition >= 0 && ammunition < 255 ? ammunition : 255;
	int const amount = damage->Impact + damage->Cutting + damage->Penetrative + damage->Fire + damage->Electrical + damage->Acid;

	siegeHitsTurnedAway[kind]++;
	siegeDamageTurnedAway[kind] += MUL_FIXED(amount, multiple);
	return true;
}

// Once a second, on each machine: what would have hurt this player, so that a run still shows what would have killed him.
static void Hudson_SiegeSayWhatWasTurnedAway()
{
	for (int kind = 0; kind < 256; kind++)
	{
		if (siegeHitsTurnedAway[kind] == 0)
		{
			continue;
		}

		char const *const what = kind < 255 ? Hudson_WhatHit(kind) : NULL;
		char line[200];

		_snprintf(line, sizeof(line) - 1, "siege: in the last second %d blows on this player were turned away, from %s%s%d, %d damage before armour", siegeHitsTurnedAway[kind], what ? what : "ammunition number ", what ? "" : "", what ? 0 : kind,
			siegeDamageTurnedAway[kind]);
		line[sizeof(line) - 1] = 0;

		// The number after the name is only wanted when there's no name
		if (what)
		{
			_snprintf(line, sizeof(line) - 1, "siege: in the last second %d blows on this player were turned away, from %s, %d damage before armour", siegeHitsTurnedAway[kind], what, siegeDamageTurnedAway[kind]);
			line[sizeof(line) - 1] = 0;
		}

		LogString(line);
		siegeHitsTurnedAway[kind] = 0;
		siegeDamageTurnedAway[kind] = 0;
	}
}

// In a siege, on the host: notes a blow on a friendly marine or a sentry gun and what it came from, for the log. Called where any damage starts. Outside a siege it does nothing.
void Hudson_NoteDamage(STRATEGYBLOCK *target, int ammunition)
{
	if (!HudsonRunIsOn)
	{
		return;
	}

	// play=yes: a claw on him counts for the alien that struck it (Hudson_AlienStrikes), by its own name (added 2026-11-11
	// for the AvP port)
	if (plan.play && strikingAlien && target && Player && target == Player->ObStrategyBlock)
	{
		AlienComingStruck(strikingAlien);
	}

	if (!plan.siegeRoom[0] || !target || (target->I_SBtype != I_BehaviourMarine && target->I_SBtype != I_BehaviourAutoGun))
	{
		return;
	}

	for (int i = 0; i < siegeBlowsNoted; i++)
	{
		if (siegeBlows[i].target == target && siegeBlows[i].ammunition == ammunition)
		{
			siegeBlows[i].count++;
			return;
		}
	}

	if (siegeBlowsNoted < (int)(sizeof(siegeBlows) / sizeof(siegeBlows[0])))
	{
		siegeBlows[siegeBlowsNoted].target = target;
		siegeBlows[siegeBlowsNoted].ammunition = ammunition;
		siegeBlows[siegeBlowsNoted].count = 1;
		siegeBlowsNoted++;
	}
}

// Once a second on the host. The guns can't run out, and their health and the marines' is put back. That doesn't keep them alive: breaking a vital part, like a head, kills whatever its health is. Then each that was hit says by what, and
// one that has died says so, with the last things that hit it. The blocks are only compared, never followed, once they may have gone.
static void Hudson_SiegeLooksAfterItsOwn(STRATEGYBLOCK *me)
{
	static const int kHealthItIsKeptAt = 1000;
	static STRATEGYBLOCK const *alive[8];
	static VECTORCH whereTheyWere[8];
	static int aliveCount = 0;

	STRATEGYBLOCK const *aliveNow[8];
	VECTORCH whereNow[8];
	int aliveNowCount = 0;

	for (int i = 0; i < NumActiveStBlocks; i++)
	{
		STRATEGYBLOCK *const block = ActiveStBlockList[i];

		if (!block || !block->SBdataptr || !block->DynPtr)
		{
			continue;
		}

		bool const isAGun = block->I_SBtype == I_BehaviourAutoGun;

		if (!isAGun && block->I_SBtype != I_BehaviourMarine)
		{
			continue;
		}

		if (isAGun)
		{
			((AUTOGUN_STATUS_BLOCK *)block->SBdataptr)->ammo = 500;
		}
		else
		{
			STRATEGYBLOCK const *const target = ((MARINE_STATUS_BLOCK const *)block->SBdataptr)->Target;

			if (target == me || (target && target->I_SBtype == I_BehaviourNetGhost && Hudson_IsAPlayersGhost(target)))
			{
				LogErrorString("siege: a friendly marine is aiming at a player");
			}
		}

		block->SBDamageBlock.Health = kHealthItIsKeptAt << ONE_FIXED_SHIFT;

		if (aliveNowCount < 8)
		{
			aliveNow[aliveNowCount] = block;
			whereNow[aliveNowCount] = block->DynPtr->Position;
			aliveNowCount++;
		}
	}

	char line[400];

	for (int i = 0; i < siegeBlowsNoted; i++)
	{
		bool stillHere = false;
		int at = 0;

		for (int j = 0; j < aliveNowCount; j++)
		{
			if (aliveNow[j] == siegeBlows[i].target)
			{
				stillHere = true;
				at = j;
			}
		}

		if (!stillHere)
		{
			continue;
		}

		char const *const what = Hudson_WhatHit(siegeBlows[i].ammunition);
		char unknown[40];

		_snprintf(unknown, sizeof(unknown) - 1, "ammunition number %d", siegeBlows[i].ammunition);
		unknown[sizeof(unknown) - 1] = 0;
		_snprintf(line, sizeof(line) - 1, "siege: %s at %d %d %d was hit %d times by %s in the last second", siegeBlows[i].target->I_SBtype == I_BehaviourAutoGun ? "a sentry gun" : "a friendly marine", whereNow[at].vx, whereNow[at].vy, whereNow[at].vz,
			siegeBlows[i].count, what ? what : unknown);
		line[sizeof(line) - 1] = 0;
		LogString(line);
	}

	// One that was here a second ago and isn't now has died: a dead one is a corpse, which is another kind of thing
	for (int i = 0; i < aliveCount; i++)
	{
		bool stillHere = false;

		for (int j = 0; j < aliveNowCount; j++)
		{
			stillHere = stillHere || aliveNow[j] == alive[i];
		}

		if (stillHere)
		{
			continue;
		}

		int written = _snprintf(line, sizeof(line) - 1, "siege: a friendly marine or a sentry gun at %d %d %d has died. In its last second it was hit by:", whereTheyWere[i].vx, whereTheyWere[i].vy, whereTheyWere[i].vz);
		bool anything = false;

		for (int k = 0; k < siegeBlowsNoted && written > 0 && written < (int)sizeof(line) - 60; k++)
		{
			if (siegeBlows[k].target == alive[i])
			{
				char const *const what = Hudson_WhatHit(siegeBlows[k].ammunition);
				int const more = what ? _snprintf(line + written, sizeof(line) - 1 - written, " %s %d times,", what, siegeBlows[k].count) : _snprintf(line + written, sizeof(line) - 1 - written, " ammunition number %d %d times,", siegeBlows[k].ammunition, siegeBlows[k].count);

				written = more > 0 ? written + more : (int)sizeof(line) - 1;
				anything = true;
			}
		}

		if (!anything && written > 0 && written < (int)sizeof(line) - 20)
		{
			_snprintf(line + written, sizeof(line) - 1 - written, " nothing that was noted");
		}

		line[sizeof(line) - 1] = 0;
		LogString(line);
	}

	for (int i = 0; i < aliveNowCount; i++)
	{
		alive[i] = aliveNow[i];
		whereTheyWere[i] = whereNow[i];
	}

	aliveCount = aliveNowCount;
	siegeBlowsNoted = 0;
}

// siege=: what is wanted to watch: a stand-up fight to show up whatever doesn't match between two machines, and with siegefrom= the Stranded test. After the smoke test both players go to the room the run names, in a line towards where the enemies come
// from: the joiner a little behind the host and to one side, so that its window has the host's animations in it. Two sentry guns stand in front of the host and two friendly marines either side. Each player has a machine gun that never runs out, and
// neither can die. Aliens and xenoborgs come from the far room, which the guns face. Predators and facehuggers start close by on any side. Each player turns to the nearest he can really see, wherever it is, and fires once he's facing it, and looks towards
// the far room when there's nothing to shoot. What's being tested is what each machine then shows. Queens aren't made, because the game can't make those during a level.
static void Hudson_Siege(PLAYER_STATUS *status, STRATEGYBLOCK *me, STRATEGYBLOCK *other, DWORD now)
{
	extern int SlotForThisWeapon(enum WEAPON_ID weaponID);

	static const int kRoster[] = { kHudsonBotFightAlien, kHudsonBotFightFacehugger, kHudsonBotFightAlien, kHudsonBotFightPredator, kHudsonBotFightAlien, kHudsonBotFightFacehugger, kHudsonBotFightAlien, kHudsonBotFightXenoborg };
	static const int kMostAtOnce = 6;
	static const DWORD kBetweenEnemies = 3000;
	static const int kFiresWithin = 50;             // in 4096ths of a circle: about 4 degrees
	static const DWORD kFinaleBeforeTheEnd = 30000; // the finale starts this long before the run's own time is up
	static const int kLooksAtAnEnemyWithin = 60000; // millimetres
	static const int kHostFromTheNearSide = 6000;   // the host stands this far into the room, which leaves it the width of the room to see across
	static const int kHostBehindTheJoiner = 3000;   // and the host is this much nearer the enemies than the joiner
	static const int kJoinerToTheSide = 1200;       // and the joiner is this far to one side, so as not to look through the host's back
	static const int kGunsInFront = 4000;           // the sentry guns are this far in front of the host, ahead of everyone, so nothing of ours is between them and the canyon
	static const int kGunsApart = 9000;             // and this far apart, side by side
	static const int kFarSideFromTheEdge = 3000;    // with no far room, enemies are made this far from the far side of this one

	static bool arrived = false, armed = false, gunsMade = false, saidNowhere = false;
	static MODULE *room = NULL;
	static MODULE *enemiesFrom = NULL;
	static MODULE *xenoborgsFrom = NULL;
	static DWORD nextEnemy = 0, nextLine = 0, nextAmmunition = 0, gunsAt = 0;
	static int nextOnTheRoster = 0;
	static int heldFire = 0;
	static bool finaleDone = false;
	bool const isHost = plan.netMode == kHudsonNetHost;

	aimedThisFrame = true;

	// The ending, on the host, once: the run's own clock started when the game did
	if (isHost && room && !finaleDone && plan.seconds * 1000 > (int)kFinaleBeforeTheEnd && Platform_TickCount() - startedAt >= (DWORD)plan.seconds * 1000 - kFinaleBeforeTheEnd)
	{
		char line[100];

		finaleDone = true;
		_snprintf(line, sizeof(line) - 1, "siege: the finale: %d facehuggers round them", Hudson_SiegeTheFinale(me));
		line[sizeof(line) - 1] = 0;
		LogString(line);
	}

	if (!arrived)
	{
		arrived = true;
		room = Hudson_RoomNamedOnTheCommandLine(plan.siegeRoom);
		enemiesFrom = plan.siegeFrom[0] ? Hudson_RoomNamedOnTheCommandLine(plan.siegeFrom) : NULL;

		if (plan.siegeFrom[0] && !enemiesFrom)
		{
			LogErrorString(std::string("siege: this level has no room called ") + plan.siegeFrom + ", so the enemies come from the far side of the room he's in");
		}

		xenoborgsFrom = plan.siegeFar[0] ? Hudson_RoomNamedOnTheCommandLine(plan.siegeFar) : NULL;

		if (plan.siegeFar[0] && !xenoborgsFrom)
		{
			LogErrorString(std::string("siege: this level has no room called ") + plan.siegeFar + ", so the xenoborgs come from where the others do");
		}

		if (room)
		{
			VECTORCH place = room->m_world;
			char line[200];

			place.vx += (room->m_minx + room->m_maxx) / 2 + (isHost ? 0 : -kJoinerToTheSide);
			place.vy += room->m_maxy - kSiegeAboveTheFloor;
			place.vz += room->m_minz + kHostFromTheNearSide - (isHost ? 0 : kHostBehindTheJoiner);

			if (ModuleFromPosition(&place, (MODULE *)0))
			{
				MoveThePlayerTo(place);
				_snprintf(line, sizeof(line) - 1, "siege: the room is %.30s, %d by %d metres, and he's at %d %d %d. Aliens and xenoborgs come from %.30s", room->name, (room->m_maxx - room->m_minx) / 1000, (room->m_maxz - room->m_minz) / 1000, place.vx, place.vy, place.vz, enemiesFrom && enemiesFrom->name ? enemiesFrom->name : "its far side");
				line[sizeof(line) - 1] = 0;
				LogString(line);
			}
			else
			{
				room = NULL;
				LogErrorString(std::string("siege: there's nowhere to stand in ") + plan.siegeRoom + ", so he stays where he is, and no enemies are made");
			}
		}
		else
		{
			LogErrorString(std::string("siege: this level has no room called ") + plan.siegeRoom + ", so he stays where he is, and no enemies are made");
		}

		nextEnemy = now + kBetweenEnemies;
		gunsAt = now + 1000;
	}

	status->invulnerabilityTimer = ONE_FIXED * 10;

	// No pictures during the fight. A picture is written on the game's own thread, and at 2560x1440 each one stopped the game for up to a second and a half. The two films show it all, with the clock in their corner, and
	// ghostlog has the numbers. The smoke test's pictures are taken before the fight starts.

	// Where the enemies come from, which the guns and the marines face, and the players do when there's nothing to shoot
	VECTORCH lookingAt = me->DynPtr->Position;

	if (room)
	{
		MODULE const *const farRoom = enemiesFrom ? enemiesFrom : room;

		lookingAt = farRoom->m_world;
		lookingAt.vx += (farRoom->m_minx + farRoom->m_maxx) / 2;
		lookingAt.vy = room->m_world.vy + room->m_maxy - 1000;
		lookingAt.vz += enemiesFrom ? (farRoom->m_minz + farRoom->m_maxz) / 2 : farRoom->m_maxz - kFarSideFromTheEdge;
	}

	// A moment after he's got there, so that the rooms round him are awake. These run on the host, and the joiner has their ghosts.
	if (isHost && room && !gunsMade && now >= gunsAt)
	{
		extern void CreateSentrygun(VECTORCH *Position, int type);

		gunsMade = true;

		for (int side = -1; side <= 1; side += 2)
		{
			VECTORCH place = me->DynPtr->Position;

			place.vx += side * kGunsApart / 2;
			place.vz += kGunsInFront;

			// Where there's no floor to be found, the gun stands at his height, as before
			Hudson_SiegePutOnTheFloor(&place, me);
			CreateSentrygun(&place, 0);
		}

		LogString("siege: the host made two sentry guns in front of him");
		Hudson_SiegeMakeTheMarines(me, lookingAt);
	}

	if (!armed)
	{
		armed = true;
		GiveAllWeaponsCheat();
		LogString(isHost ? "siege: the host has the smart gun" : "siege: the joiner has the minigun");
	}

	int const slot = SlotForThisWeapon(isHost ? WEAPON_SMARTGUN : WEAPON_MINIGUN);

	if (slot >= 0 && (int)status->SelectedWeaponSlot != slot)
	{
		status->Mvt_InputRequests.Flags.Rqst_WeaponNo = slot + 1;
	}

	if (now >= nextAmmunition)
	{
		nextAmmunition = now + 1000;
		Hudson_SiegeSayWhatWasTurnedAway();
		status->WeaponSlot[status->SelectedWeaponSlot].PrimaryMagazinesRemaining = 9;

		if (isHost)
		{
			Hudson_SiegeLooksAfterItsOwn(me);
		}
	}

	int aliens = 0, marines = 0, predators = 0, xenoborgs = 0, huggers = 0, close = 0;
	STRATEGYBLOCK *const nearest = Hudson_SiegeNearestInView(me, kLooksAtAnEnemyWithin, &aliens, &marines, &predators, &xenoborgs, &huggers, &close);
	int const distance = nearest ? VectorDistance(&me->DynPtr->Position, &nearest->DynPtr->Position) : 0;

	// Only those close by count: the level's own can be a long way off, and they shouldn't stop any being made here
	if (isHost && room && now >= nextEnemy && close < kMostAtOnce)
	{
		int const kind = kRoster[nextOnTheRoster];
		bool made = false;

		nextEnemy = now + kBetweenEnemies;

		if (kind == kHudsonBotFightPredator || kind == kHudsonBotFightFacehugger)
		{
			made = Hudson_SiegeMakeNearby(kind, me);
		}
		else
		{
			// A xenoborg needs time to wake up and walk in, so it starts further off, round the canyon's corner, if the run says where
			if (kind == kHudsonBotFightXenoborg && xenoborgsFrom)
			{
				made = Hudson_SiegeMakeFarOff(me, xenoborgsFrom);
			}

			// The far room may not be awake, if nothing there can be seen from here. Then they come from the far side of this one.
			made = made || (enemiesFrom && Hudson_SiegeMakeOne(kind, me, enemiesFrom, (enemiesFrom->m_minz + enemiesFrom->m_maxz) / 2, false));
			made = made || Hudson_SiegeMakeOne(kind, me, room, room->m_maxz - kFarSideFromTheEdge, true);
		}

		if (made)
		{
			nextOnTheRoster = (nextOnTheRoster + 1) % (sizeof(kRoster) / sizeof(kRoster[0]));
		}
		else if (!saidNowhere)
		{
			saidNowhere = true;
			LogString("siege: nowhere had space for an enemy and a clear view of it just then, and it goes on trying. This only says so the first time");
		}
	}

	if (now >= nextLine)
	{
		char line[230];
		char inView[40] = "none in view";

		if (nearest)
		{
			_snprintf(inView, sizeof(inView) - 1, "the nearest in view %d mm away", distance);
		}

		nextLine = now + 5000;
		_snprintf(line, sizeof(line) - 1, "siege: this machine has %d aliens, %d predators, %d xenoborgs, %d facehuggers and %d friendly marines, %d enemies close, %s, my health is %d, and he held his fire %d times for one of his own in the way", aliens, predators, xenoborgs, huggers, marines, close, inView, me->SBDamageBlock.Health >> ONE_FIXED_SHIFT, heldFire);
		line[sizeof(line) - 1] = 0;
		LogString(line);
		heldFire = 0;
	}

	if (nearest)
	{
		if (Hudson_TurnTowards(status, nearest) <= kFiresWithin)
		{
			if (Hudson_OneOfOursIsInTheWay(me, nearest))
			{
				heldFire++;
			}
			else
			{
				status->Mvt_InputRequests.Flags.Rqst_FirePrimaryWeapon = 1;
			}
		}
	}
	else if (room)
	{
		Hudson_TurnTowardsPlace(status, lookingAt);
	}
	else if (other)
	{
		Hudson_TurnTowards(status, other);
	}
}

// What the proof is after, in the log: each game says who it is and whether it can see the other. The joiner stands 2 metres from the host and shoots it, first with the pulse rifle, then the shotgun, and then leaves, so that the host can show it carries on.
// ratetest=fall: lifts the player to each height in turn, lets go, and says how long the fall took and what it cost.
// A fall's damage goes by the speed at the bottom, so if frame rate changes how fast things fall, it changes this.
// The player gets their health back after each one, so one fall can't change the next.
static void Hudson_RateTestFall(STRATEGYBLOCK *me)
{
	static const int kHeights[] = { 3000, 5000, 6000, 7000, 8000, 9000, 10000, 12000 };
	static const int kHeightsToTry = sizeof(kHeights) / sizeof(kHeights[0]);
	static const DWORD kMillisecondsOnTheFloorFirst = 1500, kMillisecondsBeforeLandingCounts = 100;
	static const int kRoomOverTheHead = 2500;
	static int next = 0, health = 0, armour = 0;
	static bool falling = false, saidItsDone = false;
	static DWORD onTheFloorSince = 0, letGoAt = 0;

	DWORD const now = Platform_TickCount();
	DYNAMICSBLOCK *const body = me->DynPtr;
	char line[160];

	if (health == 0)
	{
		health = me->SBDamageBlock.Health;
		armour = me->SBDamageBlock.Armour;
	}

	if (falling)
	{
		if (now - letGoAt > kMillisecondsBeforeLandingCounts && body->IsInContactWithFloor)
		{
			_snprintf(line, sizeof(line) - 1, "ratetest: fall from %d mm: %lu ms, health %d to %d, armour %d to %d", kHeights[next], (unsigned long)(now - letGoAt),
				health >> 16, me->SBDamageBlock.Health >> 16, armour >> 16, me->SBDamageBlock.Armour >> 16);
			line[sizeof(line) - 1] = 0;
			LogString(line);
			me->SBDamageBlock.Health = health;
			me->SBDamageBlock.Armour = armour;
			falling = false;
			onTheFloorSince = now;
			next++;
		}

		return;
	}

	if (!body->IsInContactWithFloor || onTheFloorSince == 0)
	{
		onTheFloorSince = now;
		return;
	}

	if (next >= kHeightsToTry)
	{
		if (!saidItsDone)
		{
			saidItsDone = true;
			LogString("ratetest: every fall has been tried");
		}

		return;
	}

	if (now - onTheFloorSince < kMillisecondsOnTheFloorFirst)
	{
		return;
	}

	VECTORCH up = { 0, -ONE_FIXED, 0 };

	FindPolygonInLineOfSight(&up, &body->Position, kLookAtAllThatsActive, me->SBdptr);

	if (LOS_ObjectHitPtr && LOS_Lambda < kHeights[next] + kRoomOverTheHead)
	{
		_snprintf(line, sizeof(line) - 1, "ratetest: no fall from %d mm: the ceiling is %d mm up", kHeights[next], LOS_Lambda);
		line[sizeof(line) - 1] = 0;
		LogString(line);
		next++;
		return;
	}

	body->Position.vy -= kHeights[next];
	body->PrevPosition = body->Position;
	body->LinImpulse.vx = body->LinImpulse.vy = body->LinImpulse.vz = 0;
	body->LinVelocity.vx = body->LinVelocity.vy = body->LinVelocity.vz = 0;
	falling = true;
	letGoAt = now;
}

// ratetest=flame: a marine who stands still at each distance in turn, and the player's flamethrower on them until they
// die or the time's up. The audit says flames lose a fixed amount of distance each frame and hit once each frame they
// touch, so frame rate should change how far a flame reaches and how fast it kills. Nothing else moves, so a burn from
// a marine catching fire isn't counted, only the flame's own hits. That's the same at every rate, which is what matters.
static void Hudson_RateTestFlame(PLAYER_STATUS *status, STRATEGYBLOCK *me)
{
	static const int kDistances[] = { 3000, 5000, 6000, 7000, 8000 };
	static const int kDistancesToTry = sizeof(kDistances) / sizeof(kDistances[0]);
	static const int kSides[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
	static const DWORD kMillisecondsBeforeStarting = 3000, kMillisecondsAtEach = 6000, kMillisecondsBetween = 2000;
	static int next = 0, side = -1, slot = -1, targetHealth = 0;
	static bool burning = false, saidItsDone = false;
	static DWORD started = 0, burningSince = 0, restingSince = 0;
	static char targetName[SB_NAME_LENGTH];

	DWORD const now = Platform_TickCount();
	char line[160];

	if (started == 0)
	{
		started = now;
		restingSince = now;
	}

	if (now - started < kMillisecondsBeforeStarting)
	{
		return;
	}

	if (slot < 0)
	{
		GiveAllWeaponsCheat();

		for (int i = 0; i < MAX_NO_OF_WEAPON_SLOTS; i++)
		{
			if (status->WeaponSlot[i].WeaponIDNumber == WEAPON_FLAMETHROWER)
			{
				slot = i;
			}
		}

		if (slot < 0)
		{
			LogString("ratetest: this player has no flamethrower");
			slot = MAX_NO_OF_WEAPON_SLOTS;
			saidItsDone = true;
		}

		return;
	}

	if (slot >= MAX_NO_OF_WEAPON_SLOTS)
	{
		return;
	}

	if ((int)status->SelectedWeaponSlot != slot)
	{
		status->Mvt_InputRequests.Flags.Rqst_WeaponNo = slot + 1;
		return;
	}

	// As much as it can hold, so running out isn't what ends one
	status->WeaponSlot[slot].PrimaryRoundsRemaining = 100 * ONE_FIXED;

	if (side < 0)
	{
		int mostRoom = 0;

		for (int i = 0; i < 4; i++)
		{
			VECTORCH direction = { kSides[i][0] * ONE_FIXED, 0, kSides[i][1] * ONE_FIXED };

			FindPolygonInLineOfSight(&direction, &me->DynPtr->Position, kLookAtAllThatsActive, me->SBdptr);

			int const room = LOS_ObjectHitPtr ? LOS_Lambda : 0x7fffffff;

			if (room > mostRoom)
			{
				mostRoom = room;
				side = i;
			}
		}

		_snprintf(line, sizeof(line) - 1, "ratetest: flame down the side with the most room, %d mm", mostRoom);
		line[sizeof(line) - 1] = 0;
		LogString(line);
	}

	if (!burning)
	{
		if (next >= kDistancesToTry)
		{
			if (!saidItsDone)
			{
				saidItsDone = true;
				LogString("ratetest: every distance has been tried");
			}

			return;
		}

		if (now - restingSince < kMillisecondsBetween)
		{
			return;
		}

		VECTORCH place = me->DynPtr->Position;

		place.vx += kSides[side][0] * kDistances[next];
		place.vz += kSides[side][1] * kDistances[next];

		STRATEGYBLOCK *const target = CreateMarineBot(&place, 0);

		if (!target)
		{
			LogString("ratetest: a marine couldn't be made");
			next++;
			return;
		}

		memcpy(targetName, target->SBname, SB_NAME_LENGTH);
		targetHealth = target->SBDamageBlock.Health;
		Hudson_BotFightFaceTheJoiner(me, target);
		burning = true;
		burningSince = now;
	}

	status->Mvt_InputRequests.Flags.Rqst_FirePrimaryWeapon = 1;

	STRATEGYBLOCK *const target = FindSBWithName(targetName);
	bool const alive = target && target->I_SBtype == I_BehaviourMarine;

	if (!alive || now - burningSince >= kMillisecondsAtEach)
	{
		_snprintf(line, sizeof(line) - 1, "ratetest: flame at %d mm: %lu ms, marine's health %d to %d, %s", kDistances[next], (unsigned long)(now - burningSince),
			targetHealth >> 16, alive ? target->SBDamageBlock.Health >> 16 : 0, alive ? "still alive" : "dead");
		line[sizeof(line) - 1] = 0;
		LogString(line);

		if (alive)
		{
			DestroyAnyStrategyBlock(target);
		}

		burning = false;
		restingSince = now;
		next++;
	}
}

// A WALK (walkfrom=, walkto=, lookat=). #126: a walk-in switch only fires when a player walks into it, so this is the player walking, with the forward
// key, as a person would. He's put at walkfrom=, turns to face walkto= every frame, and walks until he's within half a metre of it, through whatever
// the level has on the way. It waits for him to be alive. With dieat=, it waits for the level to start again after he dies, because what's tested is what a restart leaves
// behind; without it, the walk starts 3 seconds into the level (a look at the sun with no walk starts on the level's first frame: WalkHim). Once
// he's there he looks at lookat=, and with record=pictures a picture is taken
// from his eyes 2 and 5 seconds later. The run ends a second after that, or with walklook=N, N seconds after he got there (added 2026-12-05 for the
// AvP port, to watch a crouched eye at the water's line for longer). If he isn't there in 30 seconds, the log says where he stuck, and the
// pictures are taken from there.
enum WalkStage
{
	kWalkWaiting,
	kWalkWalking,
	kWalkThere,
	kWalkDone
};

// Which step of the walk he is at.
static WalkStage walkStage = kWalkWaiting;
// When the walk entered its present stage, by the tick clock.
static DWORD walkStageSince = 0;
// How many whole seconds of the walk the log has said something about.
static DWORD walkSecondsLogged = 0;
// True once the first picture from his eyes, 2 seconds after he got there, has been taken.
static bool walkTookTheFirstPicture = false;
// True once the second picture from his eyes, 5 seconds after he got there, has been taken.
static bool walkTookTheSecondPicture = false;
static int walkBurstTaken = 0;
static bool walkMarkPressed = false;   // walkmark=: the mark key has been pressed for him   // walkburst=: how many of its pictures are taken
// The longest a walk may take, in milliseconds. If he is not there by then, the log says where he stuck and the pictures are taken from there.
static const DWORD kWalkLongest = (DWORD)kHudsonWalkLongestMs;
static const int kWalkCloseEnough = 500;   // mm, along the ground

// looksun= with no sun on (no -rendersun... launch word and no SUN typed): he still turns to where a sun would stand, which is the default
// sun's place (sun_light.h HumanSun: 242 degrees round, 37 high) unless a sun was put somewhere and then turned off. The log says so as his
// look begins, so that a film of an empty sky isn't taken for a look at a sun that was asked for (added 2026-12-06 for the AvP port)
static void WalkSaysLookSunHasNoSun()
{
	if (plan.lookSunSeconds <= 0 || SunLight_IsOn())
	{
		return;
	}

	float way[3];
	char line[220] = { 0 };

	SunLight_WayNow(way);

	// the way back to degrees round, from +z towards +x as sun_light.h WayToSun turns it
	int const bearing = ((int)lroundf(atan2f(way[0], way[2]) * 57.29578f) + 360) % 360;

	_snprintf(line, sizeof(line) - 1, "walk: looksun= with no sun on: he faces where a sun would stand, the default sun's place unless one was turned off since: %d degrees round, %d high",
		bearing, (int)lroundf(SunLight_HeightNow()));
	LogString(line);
}

// A HOLD (holdat=, holdon=ceiling; hudson_plan.h says the words). A hold is a walk that never walks: the plan reads it as a walk from holdat= to the same place, so it waits
// as a walk does, he is put there as a walk puts him at walkfrom=, and what a walk does once he's there is done (lookat=, the pictures, walklook=, the run's end). What a hold
// adds is that he is HELD, every frame from the put on (HoldHim): put back at holdat= with his speed taken off, and no move asked of him, so a case can be looked at from
// one place for as long as the run asks. Any species can be held (species=alien or predator). With holdon=ceiling an alien is held on the ceiling over holdat=: its gravity
// turned to the ceiling and its crouch asked every frame, which is how the game itself keeps an alien player on a wall or a ceiling (pmove.cpp: an alien that is crouched
// and not standing up has no standard gravity, and keeps to what its gravity points at), so it hangs there as a player holding the crouch key there does. All of it is
// this run's own doing, on his blocks: nothing of the game's own code is changed for it, and a game run without -dev -hudson never reaches it. Each second the log says
// where his body is, where his EYE is (the camera: what a case like an eye just under a ceiling's back is about), his room, what he is on and how fast he moves.
// Added 2026-12-29 for the AvP port.
// How long a hold on the ceiling lets the game's own wall-walk settle him against it (ms after the put), and the height he settled at, held from then on
static DWORD const kHoldCeilingSettleMs = 1000;
static bool holdCeilingSettled = false;
static int holdCeilingY = 0;
// Where the hold left him last frame, and the most the game has moved him from there since the last line, before he was put back (across, and up or down): the
// line says them, so a hold the game would have lost says so though the hold puts him back
static VECTORCH holdPutLast = { 0, 0, 0 };
static int holdMovedMostAcross = 0, holdMovedMostUpOrDown = 0;
extern int CrouchIsToggleKey;   // pmove.cpp: the player's own setting: with it on, a crouch held every frame is read as a press to stand up (MaintainPlayerShape)

// (first: whether this is the frame of the put; heldMs: how long since it. A hold on the floor or in the air is put back at holdat= every frame, all three numbers, so
// an eye can be held at a chosen height, under the water or at a sheet's edge. A hold on the CEILING is put back across (x and z) only for its first second, while the
// game's own wall-walk takes him against the ceiling and turns him over: how high he hangs is the ceiling's, and his eye is where a player hanging there has his. From
// then on that height is held too. Left to the game alone, the run of 12-29 01:5x saw him hang still for ten seconds, then pass up through the roof and land on the
// hall's floor, upright: the hold is a test tool, so he is kept where the case is)
static void HoldHim(PLAYER_STATUS *status, STRATEGYBLOCK *me, bool first, DWORD heldMs)
{
	VECTORCH const at = { plan.walkFromX, plan.walkFromY, plan.walkFromZ };
	DYNAMICSBLOCK *const body = me->DynPtr;
	bool const acrossOnly = plan.holdOnCeiling && !first && heldMs < kHoldCeilingSettleMs;

	if (first)
	{
		holdCeilingSettled = false;
	}

	if (plan.holdOnCeiling && !first && heldMs >= kHoldCeilingSettleMs && !holdCeilingSettled)
	{
		char line[200] = { 0 };

		holdCeilingSettled = true;
		holdCeilingY = body->Position.vy;
		_snprintf(line, sizeof(line) - 1, "hold: he settled against the ceiling with his body at y %d, his turn's up %d; held there from now on", holdCeilingY, body->OrientMat.mat22);
		LogString(line);
	}

	if (!first)
	{
		int const across = (int)sqrtf((float)(body->Position.vx - holdPutLast.vx) * (float)(body->Position.vx - holdPutLast.vx)
			+ (float)(body->Position.vz - holdPutLast.vz) * (float)(body->Position.vz - holdPutLast.vz));
		int const upOrDown = abs(body->Position.vy - holdPutLast.vy);

		holdMovedMostAcross = across > holdMovedMostAcross ? across : holdMovedMostAcross;
		holdMovedMostUpOrDown = upOrDown > holdMovedMostUpOrDown ? upOrDown : holdMovedMostUpOrDown;
	}
	else
	{
		holdMovedMostAcross = holdMovedMostUpOrDown = 0;
	}

	body->Position.vx = at.vx;
	body->Position.vz = at.vz;
	body->Position.vy = acrossOnly ? body->Position.vy : holdCeilingSettled ? holdCeilingY : at.vy;
	holdPutLast = body->Position;
	body->PrevPosition = body->Position;
	body->LinVelocity.vx = body->LinVelocity.vz = 0;
	body->LinVelocity.vy = acrossOnly ? body->LinVelocity.vy : 0;
	body->LinImpulse.vx = body->LinImpulse.vz = 0;
	body->LinImpulse.vy = acrossOnly ? body->LinImpulse.vy : 0;
	status->Mvt_InputRequests.Flags.Rqst_Forward = 0;
	status->Mvt_MotionIncrement = 0;

	if (plan.holdOnCeiling)
	{
		body->GravityDirection.vx = 0;
		body->GravityDirection.vy = -ONE_FIXED;   // up: in the game's numbers y grows down
		body->GravityDirection.vz = 0;
		body->UseStandardGravity = 0;
		body->RequestsToStandUp = 0;
		status->ShapeState = PMph_Crouching;
		// the crouch held as the player's own setting reads it: with the toggle off a held crouch keeps him down; with it on a held crouch would be a press to stand up
		// (pmove.cpp MaintainPlayerShape), so none is asked and the crouched shape alone does it
		status->Mvt_InputRequests.Flags.Rqst_Crouch = CrouchIsToggleKey ? 0 : 1;
	}
}

// A hold's line each second (A HOLD, above): his body, his eye, his room, what he's on and how fast he moves
static void SayTheHold(PLAYER_STATUS const *status, STRATEGYBLOCK *me, DWORD heldMs)
{
	VECTORCH const eye = Global_VDB_Ptr->VDB_World;
	DYNAMICSBLOCK const *const body = me->DynPtr;
	VECTORCH speed = body->LinVelocity;   // (Approximate3dMagnitude takes a vector it may write)
	char line[400] = { 0 };

	_snprintf(line, sizeof(line) - 1, "hold: %lu s: his body at %d %d %d, his eye at %d %d %d, in room %s, on the %s (gravity %d %d %d, %s; his turn's up %d, under 0 upside down; topple %d, crouched %d, standing up asked %d, gravity on %d), moving at %d mm a second; the game moved him at most %d mm across and %d mm up or down before he was put back", (unsigned long)(heldMs / 1000),
		body->Position.vx, body->Position.vy, body->Position.vz, eye.vx, eye.vy, eye.vz, (me->containingModule && me->containingModule->name) ? me->containingModule->name : "(none)",
		kWatchSurfaceWords[SurfaceItsOn(body)], body->GravityDirection.vx, body->GravityDirection.vy, body->GravityDirection.vz, body->UseStandardGravity ? "standard" : "surface", body->OrientMat.mat22,
		(int)body->ToppleForce, status->ShapeState == PMph_Crouching ? 1 : 0, (int)body->RequestsToStandUp, (int)body->GravityOn, Approximate3dMagnitude(&speed), holdMovedMostAcross, holdMovedMostUpOrDown);
	holdMovedMostAcross = holdMovedMostUpOrDown = 0;
	LogString(line);
}

// Every frame of a walk: works out when it may start, turns him to walkto= and holds the forward key, and goes through the stages of WalkStage until he has looked at lookat= and the pictures are taken.
// A hold (above) is put and held here too.
static void WalkHim(PLAYER_STATUS *status)
{
	// The run clock: the wall clock, except under -renderfixedtime, where each frame is 16 ms, so walkburst='s pictures (and the walk's own 2 and 5 seconds) are that far apart in the
	// GAME's time even when saving a picture stops the game for a moment
	DWORD const now = HudsonRunClock();
	STRATEGYBLOCK *const me = Player->ObStrategyBlock;

	// A look at the sun with no walk starts at once: he isn't moved, so there is nothing to wait for, and a film of it has him following
	// the sun from its first frame instead of standing still for its first seconds (changed 2026-12-06 for the AvP port: those seconds
	// were the 3 a walk waits, and the film showed him stuck in them)
	if (walkMayStartAt == 0 && plan.dieAtSeconds == 0)
	{
		walkMayStartAt = now + ((plan.lookSunSeconds > 0 && !plan.walkSaid) ? 0 : (DWORD)HudsonPlan_WalkStartsAfterMs(&plan));
	}

	// looksun=: the day waits at its first minute until his look begins, so the film opens at the hour asked for and not at whatever
	// hour the level took to load
	if (plan.lookSunSeconds > 0)
	{
		SunLight_HoldDay(walkStage == kWalkWaiting || walkStage == kWalkWalking);
	}

	if (walkStage == kWalkDone || walkMayStartAt == 0 || now < walkMayStartAt || !me || !me->DynPtr || me->SBDamageBlock.Health <= 0 || !status->IsAlive)
	{
		return;
	}

	VECTORCH const to = { plan.walkToX, plan.walkToY, plan.walkToZ };
	char line[400] = { 0 };   // (the hold's put line with a long room name passes 240)

	// looksun= with no walk: he stays where the level starts him, and is "there" at once
	if (walkStage == kWalkWaiting && !plan.walkSaid)
	{
		walkStage = kWalkThere;
		walkStageSince = now;
		_snprintf(line, sizeof(line) - 1, "walk: no walk: he stays where the level starts him, at %d %d %d, and follows the sun for %d seconds", me->DynPtr->Position.vx, me->DynPtr->Position.vy, me->DynPtr->Position.vz, plan.lookSunSeconds);
		LogString(line);
		WalkSaysLookSunHasNoSun();
		return;
	}

	if (walkStage == kWalkWaiting)
	{
		VECTORCH from = { plan.walkFromX, plan.walkFromY, plan.walkFromZ };
		MODULE *const room = ModuleFromPosition(&from, (MODULE *)0);

		if (!room)
		{
			walkStage = kWalkDone;
			EndTheLevel(plan.holdSaid ? "holdat= isn't in any of this level's rooms" : "walkfrom= isn't in any of this level's rooms", kHudsonExitBadArguments);
			return;
		}

		me->DynPtr->Position = from;
		me->DynPtr->PrevPosition = from;
		me->containingModule = room;

		// A HOLD: there at once, and held from this frame on
		if (plan.holdSaid)
		{
			HoldHim(status, me, true, 0);
			walkStage = kWalkThere;
			walkStageSince = now;
			walkSecondsLogged = 0;
			_snprintf(line, sizeof(line) - 1, "hold: he's put at %d %d %d, in room %s, and held there%s", from.vx, from.vy, from.vz, room->name ? room->name : "(none)",
				plan.holdOnCeiling ? (CrouchIsToggleKey ? " on the ceiling: his gravity turned up and his shape crouched (the toggle-crouch setting is on, so no crouch is held), the game's own wall-walk" : " on the ceiling: his gravity turned up and his crouch held, the game's own wall-walk") : "");
			LogString(line);
			return;
		}

		walkStage = kWalkWalking;
		walkStageSince = now;
		walkSecondsLogged = 0;
		_snprintf(line, sizeof(line) - 1, "walk: he's put at %d %d %d, in room %s, and walks to %d %d %d", from.vx, from.vy, from.vz, room->name ? room->name : "(none)", to.vx, to.vy, to.vz);
		LogString(line);
		return;
	}

	VECTORCH const at = me->DynPtr->Position;
	float const acrossX = (float)(to.vx - at.vx);
	float const acrossZ = (float)(to.vz - at.vz);
	int const away = (int)sqrtf(acrossX * acrossX + acrossZ * acrossZ);
	char const *const roomName = (me->containingModule && me->containingModule->name) ? me->containingModule->name : "(none)";

	if (walkStage == kWalkWalking)
	{
		bool const there = away <= kWalkCloseEnough;

		if (there || now - walkStageSince > kWalkLongest)
		{
			_snprintf(line, sizeof(line) - 1, there ? "walk: he got to walkto= after %lu ms, at %d %d %d, in room %s" : "walk: he didn't get to walkto= in %lu ms. He stuck at %d %d %d, in room %s",
				(unsigned long)(now - walkStageSince), at.vx, at.vy, at.vz, roomName);
			LogString(line);
			walkStage = kWalkThere;
			walkStageSince = now;
			WalkSaysLookSunHasNoSun();
			return;
		}

		Hudson_FaceThePlace(status, to);
		// The same two things the forward key sets (user_io.cpp): the request alone moves nothing, the motion is what pmove.cpp walks him by
		status->Mvt_InputRequests.Flags.Rqst_Forward = 1;
		status->Mvt_MotionIncrement = ONE_FIXED;

		// Once a second, so that the log shows the way he went
		if ((now - walkStageSince) / 1000 > walkSecondsLogged)
		{
			walkSecondsLogged = (now - walkStageSince) / 1000;
			_snprintf(line, sizeof(line) - 1, "walk: %lu s: he's at %d %d %d, in room %s, %d mm from walkto=, alive %d, health %d, moving at %d mm a second", (unsigned long)walkSecondsLogged, at.vx, at.vy, at.vz, roomName, away,
				(int)status->IsAlive, me->SBDamageBlock.Health >> ONE_FIXED_SHIFT, Approximate3dMagnitude(&me->DynPtr->LinVelocity));
			LogString(line);
		}

		return;
	}

	// A HOLD: held again this frame, and its line once a second
	if (plan.holdSaid)
	{
		HoldHim(status, me, false, now - walkStageSince);

		if ((now - walkStageSince) / 1000 >= walkSecondsLogged)
		{
			walkSecondsLogged = (now - walkStageSince) / 1000 + 1;
			SayTheHold(status, me, now - walkStageSince);
		}
	}

	// There: he looks at lookat=, every frame in case anything turns him
	if (plan.lookAtSaid)
	{
		VECTORCH const look = { plan.lookAtX, plan.lookAtY, plan.lookAtZ };

		Hudson_FaceThePlace(status, look);
	}

	// looksun=: he looks at the sun instead, and follows it as it moves, for the whole look, so a film has the whole sunrise and the
	// whole sunset in it and he never stands still in it. Under the horizon he looks at the horizon over it, and through the night he
	// keeps turning with it (changed 2026-12-06 for the AvP port: he stopped once it was 15 degrees under, about 71 minutes after it set
	// at latitude 32, and a film that ran on past that showed him stuck for its last seconds)
	if (plan.lookSunSeconds > 0)
	{
		float way[3];
		float const farOff = 1000000.0f;   // not "far": that word is a macro in this code

		// looksystem=pair: the middle the star system's two stars go round, from its own sums, in place of the sun ("All tests for binaries
		// must face the gravity midpoint"); with no system on, the sun as before
		if (!plan.lookSystemPair || !SunLight_WayToSystemMiddle(way))
		{
			SunLight_WayNow(way);
		}

		// its check, once a second: the camera's aim against the middle, and each star from the middle and from the aim (sun_light.cpp)
		static DWORD lookSystemSaidAt = 0;

		if (plan.lookSystemPair && now - lookSystemSaidAt >= 1000)
		{
			float const forward[3] = { (float)Global_VDB_Ptr->VDB_Mat.mat13, (float)Global_VDB_Ptr->VDB_Mat.mat23, (float)Global_VDB_Ptr->VDB_Mat.mat33 };
			float const length = sqrtf(forward[0] * forward[0] + forward[1] * forward[1] + forward[2] * forward[2]);
			char check[400] = { 0 };

			lookSystemSaidAt = now;

			if (length > 0.0f)
			{
				float const aim[3] = { forward[0] / length, forward[1] / length, forward[2] / length };

				SunLight_WayToSystemMiddle_Check(aim, check, (int)sizeof(check));
				LogString(std::string("looksystem: ") + check);
			}
		}

		VECTORCH const eye = Global_VDB_Ptr->VDB_World;
		VECTORCH const sun = { at.vx + (int)(way[0] * farOff), eye.vy + (int)(((way[1] < 0.0f) ? way[1] : 0.0f) * farOff), at.vz + (int)(way[2] * farOff) };

		Hudson_FaceThePlace(status, sun);
	}

	DWORD const since = now - walkStageSince;

	// The two pictures: 2 and 5 seconds into the look, or, in a look at the sun, at its middle and a second and a half before its end
	// (when the look lasts as long as the daylight of a running day, as the films of the suns do, those are midday and the sun low). A
	// look under 4 seconds takes its second picture three quarters of the way through, so it always takes both
	bool const sunLook = plan.lookSunSeconds > 0;
	DWORD const firstPictureAt = sunLook ? (DWORD)plan.lookSunSeconds * 500 : 2000;
	DWORD const secondPictureAt = !sunLook ? 5000 : (plan.lookSunSeconds >= 4) ? (DWORD)plan.lookSunSeconds * 1000 - 1500 : (DWORD)plan.lookSunSeconds * 750;

	// walkdwell=N: the walk's first picture waits N seconds after he gets there (0, or no word: it is taken as it always was). The later pictures of a
	// row follow from the first, and the run's own end moves out by the same N when no walklook= says when it ends (the plan refuses a look that ends too soon)
	DWORD const dwellMs = (DWORD)plan.walkDwellSeconds * 1000u;

	// walkmark=yes: the tester's mark key (F2), pressed once for him 2 seconds after he gets there (mark_key.cpp reads it that frame)
	if (plan.walkMark && !walkMarkPressed && since >= 2000)
	{
		extern unsigned char DebouncedKeyboardInput[];
		walkMarkPressed = true;
		DebouncedKeyboardInput[KEY_F2] = 1;
	}

	// walkburst=N: N pictures, one every 200 ms from his arrival, in place of the two (walk-b01.png and on); the run ends 1 s after the last, or as walklook= says if later
	if (plan.pictures && plan.walkBurst > 0 && walkBurstTaken < plan.walkBurst && since >= dwellMs + (DWORD)walkBurstTaken * (DWORD)(plan.walkBurstStepMs ? plan.walkBurstStepMs : 200))
	{
		walkBurstTaken++;
		_snprintf(walkPictureName, sizeof(walkPictureName) - 1, "b%02d", walkBurstTaken);
		pictureIsDue = true;
	}
	else if (plan.pictures && plan.walkBurst == 0 && !walkTookTheFirstPicture && since >= dwellMs + firstPictureAt)
	{
		walkTookTheFirstPicture = true;
		_snprintf(walkPictureName, sizeof(walkPictureName) - 1, sunLook ? "middle" : "2s");
		pictureIsDue = true;
	}
	else if (plan.pictures && plan.walkBurst == 0 && !walkTookTheSecondPicture && since >= dwellMs + secondPictureAt)
	{
		walkTookTheSecondPicture = true;
		_snprintf(walkPictureName, sizeof(walkPictureName) - 1, sunLook ? "low" : "5s");
		pictureIsDue = true;
	}
	else if (since >= (plan.lookSunSeconds > 0 ? (DWORD)plan.lookSunSeconds * 1000 : plan.walkLookSeconds != 0 ? (DWORD)plan.walkLookSeconds * 1000 : plan.walkBurst > 0 ? dwellMs + (DWORD)plan.walkBurst * (DWORD)(plan.walkBurstStepMs ? plan.walkBurstStepMs : 200) + 1000u : dwellMs + 6000u))
	{
		// he has looked for looksun='s seconds, or walklook='s, or 6 when neither was said (the plan refuses the two together)
		walkStage = kWalkDone;
		EndTheLevel("the walk is done, and he has looked", kHudsonExitFinished);
	}
}

// Called each frame of a net= run with the player's status. Does what the plan asks of this machine, and says in the log who it can see and how it is doing.
void Hudson_NetInput(void *playerStatus)
{
	if (!HudsonRunIsOn)
	{
		return;
	}

	// devkeytry=yes: F7, the tag's key, a developer key (d3d_render.cpp DevKeysCanAct), pressed once three seconds after the level's first frame here, in the frame's
	// own input as the walk's mark key is, so the drawing reads it that frame. The log then says "tag: shown on the top right (F7)" when the developer keys act, and
	// nothing when they do not (asplayer=yes)
	static DWORD devKeyFirstFrame = 0;
	static bool devKeyTried = false;

	if (plan.devKeyTry && !devKeyTried && !levelHasEnded)
	{
		DWORD const now = Platform_TickCount();

		if (devKeyFirstFrame == 0)
		{
			devKeyFirstFrame = now ? now : 1;
		}
		else if (now - devKeyFirstFrame >= 3000)
		{
			extern unsigned char DebouncedKeyboardInput[];
			devKeyTried = true;
			DebouncedKeyboardInput[KEY_F7] = 1;
			LogString("hudson: devkeytry: F7 (the tag's key, a developer key) pressed in the run");
		}
	}

	if (HudsonRunIsOn && (plan.walkSaid || plan.lookSunSeconds > 0) && !levelHasEnded)
	{
		WalkHim((PLAYER_STATUS *)playerStatus);
		return;
	}

	if (HudsonRunIsOn && plan.rateTest != kHudsonRateTestNone && !levelHasEnded)
	{
		if (plan.rateTest == kHudsonRateTestFall)
		{
			Hudson_RateTestFall(Player->ObStrategyBlock);
		}
		else
		{
			Hudson_RateTestFlame((PLAYER_STATUS *)playerStatus, Player->ObStrategyBlock);
		}

		return;
	}

	// The bot fight in plain single player: this player is both the one who makes the NPC and the one it goes for
	if (HudsonRunIsOn && plan.botSingle && !levelHasEnded)
	{
		Hudson_NetBotFight((PLAYER_STATUS *)playerStatus, Player->ObStrategyBlock);
		return;
	}

	if (!HudsonRunIsOn || plan.netMode == kHudsonNetNone || levelHasEnded)
	{
		return;
	}

	// Seconds from when the joiner first saw the host
	static const DWORD kGiveGunsAt = 3, kGoOverAfter = 5, kShotgunFrom = 8, kShotgunUntil = 14, kGoOverAgainAt = 26, kSkeeterFrom = 30, kSkeeterUntil = 46, kLeaveAt = 60;

	// The shotgun's slot, counted from 0. On the keys it's 10.
	static const int kShotgunSlot = 9;

	static DWORD started = 0, lastLine = 0, sawThemAt = 0;
	static int lastHealth = -1;
	static bool wentOver = false, gaveGuns = false;

	PLAYER_STATUS *const status = (PLAYER_STATUS *)playerStatus;
	STRATEGYBLOCK *const me = Player->ObStrategyBlock;
	STRATEGYBLOCK *const other = Hudson_NetOtherPlayer();
	DWORD const now = Platform_TickCount();
	static int levelSeen = -1;

	// A new level starts everything here again, once it's really here: the number changes while the old one is still loaded
	if (levelSeen != netGameData.coopCampaignLevel && AvP.MainLoopRunning && !Coop_LevelChangeIsDue())
	{
		char line[120];

		levelSeen = netGameData.coopCampaignLevel;
		started = 0;
		lastLine = 0;
		sawThemAt = 0;
		lastHealth = -1;
		wentOver = false;
		gaveGuns = false;
		Hudson_SmokeTestStartsAgain();

		if (plan.coopWalk)
		{
			Hudson_NetLoadWalk();
		}
		_snprintf(line, sizeof(line) - 1, "net: this level is %s: campaign %d, place %d", LevelName, netGameData.coopCampaign, netGameData.coopCampaignLevel);
		line[sizeof(line) - 1] = 0;
		LogString(line);

		// So a fight's log shows the switch reached this machine. Only the host sets it, and a joiner hears it in the game description.
		if (netGameData.disableFriendlyFire)
		{
			LogString("net: friendly fire is off on this machine");
		}
	}

	if (started == 0)
	{
		started = now;
	}

	// The same flag a mission sets when a chain reaches it
	if (plan.coopEndSeconds > 0 && plan.netMode == kHudsonNetHost && (now - started) / 1000 >= (DWORD)plan.coopEndSeconds)
	{
		Hudson_NetSay("the test says this level's end has been reached");
		AvP.LevelCompleted = 1;
		started = now;
	}

	int const health = me->SBDamageBlock.Health >> ONE_FIXED_SHIFT;

	if (health != lastHealth)
	{
		char line[100];

		_snprintf(line, sizeof(line) - 1, "net: my health went from %d to %d", lastHealth, health);
		line[sizeof(line) - 1] = 0;
		LogString(line);
		lastHealth = health;
	}

	if (now - lastLine >= 2000)
	{
		char line[170];
		int players = 0;

		for (int i = 0; i < NET_MAXPLAYERS; i++)
		{
			players += netGameData.playerData[i].playerId != 0 ? 1 : 0;
		}

		lastLine = now;
		_snprintf(line, sizeof(line) - 1, "net: %.0f s, I'm player %d, %d players in the list, the other player's body is %s, my health %d, my armour %d, alive %d", (now - started) / 1000.0, (int)AvPNetID, players, other ? "here" : "not here", health, me->SBDamageBlock.Armour >> ONE_FIXED_SHIFT, (int)status->IsAlive);
		line[sizeof(line) - 1] = 0;
		LogString(line);
	}

	// A picture every so often, for proof of what this machine saw. A kill run takes them at its own moments instead, because each one stalls a frame.
	static DWORD lastPicture = 0;

	// A siege has its own pictures, at moments the two machines share
	if (plan.killKind == kHudsonBotFightNone && !plan.siegeRoom[0] && now - lastPicture >= 8000)
	{
		lastPicture = now;
		Hudson_AskForAPicture();
		LogString("net: a picture is being taken");
	}

	// Nothing else a run does starts until the smoke test is over, and the clock for the end of a level waits for it too
	if (Hudson_SmokeTest(status, me, other, now))
	{
		started = now;
		return;
	}

	Hudson_NetSayAtItsTime(now);

	if (plan.coopWalk)
	{
		Hudson_NetWalk();
	}

	if (plan.botFight != kHudsonBotFightNone)
	{
		Hudson_NetBotFight(status, other);
	}

	if (plan.killKind != kHudsonBotFightNone)
	{
		Hudson_KillNamed(status, other);
	}

	if (plan.siegeRoom[0])
	{
		Hudson_Siege(status, me, other, now);
	}

	Hudson_LookAtWhatMatters(status, me, other);

	if (plan.hostile)
	{
		Hudson_NetHostile(me, other, now);
		return;
	}

	if (plan.netMode != kHudsonNetJoin || plan.coop)
	{
		return;
	}

	if (other && sawThemAt == 0)
	{
		sawThemAt = now;
		Hudson_NetSay("the joiner can see the host's body");
	}

	if (sawThemAt == 0)
	{
		return;
	}

	DWORD const seconds = (now - sawThemAt) / 1000;

	if (seconds >= kLeaveAt)
	{
		Hudson_NetSay("the joiner has done what it came for, and it's leaving");
		EndTheLevel("the joiner left the game", kHudsonExitFinished);
		return;
	}

	if (!other)
	{
		return;
	}

	DYNAMICSBLOCK *const body = me->DynPtr;

	// The host may have died and come back somewhere else
	static bool wentOverAgain = false;

	if (seconds >= kGoOverAgainAt && !wentOverAgain)
	{
		wentOverAgain = true;
		wentOver = false;
	}

	if (seconds >= kGoOverAfter && !wentOver)
	{
		// Puts him 2 metres from the host, on the first side with nothing in the way. The game moves a player the same way when he starts.
		static const int kSides[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
		VECTORCH there = other->DynPtr->Position;

		for (int side = 0; side < 4 && !wentOver; side++)
		{
			VECTORCH direction = { kSides[side][0] * ONE_FIXED, 0, kSides[side][1] * ONE_FIXED };

			FindPolygonInLineOfSight(&direction, &there, kLookAtAllThatsActive, other->SBdptr);

			if (!LOS_ObjectHitPtr || LOS_Lambda > 2500)
			{
				body->Position.vx = there.vx + kSides[side][0] * 2000;
				body->Position.vy = there.vy;
				body->Position.vz = there.vz + kSides[side][1] * 2000;
				body->PrevPosition = body->Position;

				// The game finds a player's room by starting from the one he was in, and if it can't get there it puts him back. So he's told he's in the host's room now.
				if (other->containingModule)
				{
					me->containingModule = other->containingModule;
					playerPherModule = other->containingModule;
				}

				wentOver = true;
			}
		}

		Hudson_NetSay(wentOver ? "the joiner has gone over to the host" : "the joiner found nowhere clear beside the host");
	}

	if (wentOver)
	{
		// Turned to face the middle of them, each frame. A player's direction is kept in OrientMat, and the game works the angles out from that, so that's what has to change.
		VECTORCH middle;

		GetTargetingPointOfObject_Far(other, &middle);

		float const dx = (float)(middle.vx - body->Position.vx);
		float const dz = (float)(middle.vz - body->Position.vz);
		float const across = sqrtf(dx * dx + dz * dz);

		body->OrientEuler.EulerX = 0;
		body->OrientEuler.EulerY = ((int)(atan2f(dx, dz) * 4096.0f / 6.2831853f)) & 4095;
		body->OrientEuler.EulerZ = 0;
		CreateEulerMatrix(&body->OrientEuler, &body->OrientMat);
		TransposeMatrixCH(&body->OrientMat);
		body->AngVelocity.EulerY = 0;
		status->ViewPanX = ((int)(atan2f((float)(middle.vy - Global_VDB_Ptr->VDB_World.vy), across) * 4096.0f / 6.2831853f)) & 4095;

		// Once a second, what the gun is really pointing at
		static DWORD lastAimLine = 0;

		if (now - lastAimLine >= 1000)
		{
			VECTORCH along = { Global_VDB_Ptr->VDB_Mat.mat13, Global_VDB_Ptr->VDB_Mat.mat23, Global_VDB_Ptr->VDB_Mat.mat33 };
			VECTORCH from = Global_VDB_Ptr->VDB_World;
			char line[170];

			lastAimLine = now;
			FindPolygonInLineOfSight(&along, &from, 1, Player);
			_snprintf(line, sizeof(line) - 1, "net: %d s after seeing them, the gun points at %s, %d mm away; they are %d mm away; slot %d, rounds %d", (int)seconds, !LOS_ObjectHitPtr ? "nothing" : (LOS_ObjectHitPtr->ObStrategyBlock == other ? "the other player" : "something else"), LOS_Lambda, (int)across, (int)status->SelectedWeaponSlot, status->WeaponSlot[status->SelectedWeaponSlot].PrimaryRoundsRemaining >> ONE_FIXED_SHIFT);
			line[sizeof(line) - 1] = 0;
			LogString(line);
		}
	}

	if (seconds >= kGiveGunsAt && !gaveGuns)
	{
		gaveGuns = true;
		GiveAllWeaponsCheat();
		Hudson_NetSay("the joiner has all the guns");
	}

	extern int SlotForThisWeapon(enum WEAPON_ID weaponID);

	// A slot's key is one more than its number
	int const wantedSlot = seconds < kGoOverAgainAt ? kShotgunSlot : SlotForThisWeapon(WEAPON_FRISBEE_LAUNCHER);

	if (gaveGuns && wantedSlot >= 0 && (int)status->SelectedWeaponSlot != wantedSlot)
	{
		status->Mvt_InputRequests.Flags.Rqst_WeaponNo = wantedSlot + 1;
	}

	if ((seconds >= kShotgunFrom && seconds < kShotgunUntil) || (seconds >= kSkeeterFrom && seconds < kSkeeterUntil))
	{
		status->Mvt_InputRequests.Flags.Rqst_FirePrimaryWeapon = 1;

		// Which gun this is, and how much it has, so the log shows what really fired
		static DWORD lastGunLine = 0;

		if (now - lastGunLine >= 1000)
		{
			PLAYER_WEAPON_DATA const *const weapon = &status->WeaponSlot[status->SelectedWeaponSlot];
			char line[120];

			lastGunLine = now;
			_snprintf(line, sizeof(line) - 1, "net: the joiner is firing gun %d, from slot %d, with %d rounds", (int)weapon->WeaponIDNumber, (int)status->SelectedWeaponSlot, weapon->PrimaryRoundsRemaining >> 16);
			line[sizeof(line) - 1] = 0;
			LogString(line);
		}
	}
}

// The net game cannot get any further, so the run ends here, before the level has started, and says why.
void Hudson_NetStopBecause(const char *why)
{
	if (!HudsonRunIsOn)
	{
		return;
	}

	Hudson_NetSay(why);
	LogErrorString(std::string("net: it stopped here: ") + why);
	EndAtOnce(why, kHudsonExitNetStopped);
}

// The game wanted to show a message and wait for someone. In a run, this says so and ends the run. In a normal game it does nothing.
void Hudson_StopIfTheGameWantsToAsk(const char *message)
{
	if (!HudsonRunIsOn)
	{
		return;
	}

	LogErrorString(std::string("hudson: the game wanted to ask someone this, and nobody's there: ") + (message ? message : ""));
	EndAtOnce("the game wanted to ask someone something", kHudsonExitMessageBox);
}

// A failed assert would wait for someone to press a key. In a run, this says so and ends the run with the game's own code for it, 0xffff. In a normal game it does nothing.
void Hudson_StopIfAnAssertFailed(const char *file, int line, const char *condition)
{
	if (!HudsonRunIsOn)
	{
		return;
	}

	char words[512] = { 0 };

	_snprintf(words, sizeof(words) - 1, "hudson: an assert failed, line %d of %s: %s", line, file ? file : "", condition ? condition : "");
	LogErrorString(words);
	EndAtOnce("an assert failed", 0xffff);
}

// The very end of the game, when everything has shut down. Makes sure a result has been written, adds the line that says everything shut down, and gives back the exit code. In a normal game it gives 0.
int Hudson_LastThingBeforeExit()
{
	if (!HudsonRunIsOn)
	{
		return 0;
	}

	// Everything else that ends a run says how it ended before it gets here. So if nothing has, the game's own main loop stopped by itself: someone closed the window, which a run sharing the machine
	// lets them do, or the graphics card gave up. Without this it would look like a run that finished.
	if (!resultIsWritten)
	{
		exitCode = kHudsonExitStoppedEarly;
		WriteResult("the game stopped before the run had finished: its window was closed, or the graphics card failed", exitCode);
	}

	// The watchdog may have ended the run, and still be finishing the film. The game mustn't end from under it.
	WaitForTheResultToBeOnDisk();

	// a second line, only here if everything shut down: the result was written before that started
	char const *folder = GetSaveFolderPath();
	std::string const path = std::string(folder ? folder : "") + kResultFileName;
	FILE *const file = PlainWrite_FOpen(path.c_str(), "a");

	if (file)
	{
		fprintf(file, "shutdown=clean\n");
		fclose(file);
	}

	return exitCode;
}
