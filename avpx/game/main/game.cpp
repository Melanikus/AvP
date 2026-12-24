// AvP port by Barry Duncan.
// Modified 2026-11-19 by Melanikus (Frost) for the AvP port:
//   a Hudson lane probe (lanes=yes) keeps the hive still, as a Hudson run with a marine does (hudson_lanes.h)
// Modified 2026-11-06 by Melanikus for the AvP port:
//   in a network game of the same-as-single-player mode, a level's end goes to the host, who moves everyone on
// Modified 2026-11-05 by Melanikus for the AvP port:
//   in a Hudson run with a marine, the hive and the squad don't run, unless the run asked for a fight
// Modified 2026-11-08 by Melanikus for the AvP port:
//   at a game's start the alien ways map is built for the level, and each frame the log hears once how that went (alien_ways.h);
//   a level's start asks d3d_hud.cpp how big the HUD is drawn, for every species, in place of the motion tracker's width / 640
//   (HUD-SCALE-1). Reported by Bobblen; follows his avp-forever (commit a53f482), rewritten
//   the lift's change of environment, which could never be asked for, is no longer looked for each frame (#135)
#include "3dc.h"
#include <math.h>
#include "inline.h"
#include "module.h"
#include "io.h"
#include "strategy_def.h"
#include "gamedef.h"
#include "dynblock.h"
#include "dynamics.h"
#include "alien_ways.h"
#include "avpx_rain_roofs.h"   // AvPx's rain: its roof maps, made at the level's start (Drake 2026-11-29)
#include "frame_timing.h"   // the weather's build-up step has a clock of its own
#include "avpx_weather_buildup.h"   // the rain and snow proof: how deep the water and the snow lie on each open cell (2026-12-22)
#include "sky_volumes.h"   // the sky's shadow volumes, for the snow's cover by the stencil (2026-12-22)
#include "snow_area.h"     // the exact cut of the snowed ground, and its mesh (2026-12-22)
#include "snow_cover.h"    // whether the stencil decides where the snow lies
#include "avpx_weather_ask.h"   // whether the level snows
#include "avpx_water_edges.h"   // AvPx's water: where it meets the level, made at the level's start (added 2026-12-05 for the AvP port)
#include "avpx_water_stream.h"  // and its per-corner stream, planned and made on the card at the level's start (added 2026-12-05 for the AvP port)
#include "avpx_data.h"   // AvPx's rain: its buffer on the card, made at the level's start too (Frost 2026-11-30)
#include "underwater_view.h"   // the look under AvPx's water: each water's own tone again at the level's start (added 2026-12-05 for the AvP port)
#include "tables.h"
#include "bh_types.h"
#include "bh_alien.h"
#include "pheromone.h"
#include "pfarlocs.h"
#include "bh_generator.h"
#include "pvisible.h"
#include "lighting.h"
#include "bh_predator.h"
#include "bh_lift.h"
#include "view.h"
#include "psnd.h"
#include "psndplat.h"
#include "particle.h"
#include "sfx.h"
#include "version.h"
#include "bh_rubberduck.h"
#include "bh_marine.h"
#include "hudson.h"
#include "dxlog.h"
#include "menus.h"
#include "user_profile.h"
#include "davehook.h"
#include "MusicPlayer.h"
#include "savegame.h"
// Added 18/11/97 by DHM: all hooks for my code
#define UseLocalAssert TRUE
#include "ourasert.h"
#include "vision.h"
#include "cheat.h"	
#include "pldnet.h"								 
#include "kshape.h"
#define	VERSION_DisableStartupMenus 	TRUE
#define VERSION_DisableStartupCredits	TRUE
#include "menus.h"
#include "FileStream.h"
#include "console.h"
#include "ConfigFile.h"
#include "avpx_parent.h"   // Set Parent: placed objects that follow a track object (added 2026-12-08 for the AvP port)
#include "platform_time.h"

// extern Varibles
extern int VideoMode;
extern int FrameRate;
extern int FrameRate;
extern int Resolution;
extern int PlaySounds;
extern void HUD_FollowTheScreen(bool evenIfUnchanged);
extern int LeanScale;
extern SCREENDESCRIPTORBLOCK ScreenDescriptorBlock;

// extern functions
extern void CreateGameSpecificConsoleVariables(void);
extern void CreateGameSpecificConsoleCommands(void);
extern void CreateMoreGameSpecificConsoleVariables(void);
extern void create_strategies_from_list ();
extern void AssignAllSBNames();
extern BOOL Current_Level_Requires_Mirror_Image();
extern void InitialiseTriggeredFMVs();
void check_preplaced_decal_modules();

enum GameVersion
{
	eRetailStandard,
	eRetailGold,
	ePredatorDemo,
	eMarineDemo,
	eAlienDemo
};

static GameVersion gameVersion = eRetailGold; // default to retail Gold edition

/*******************************
EXPORTED GLOBALS
*******************************/

AVP_GAME_DESC AvP;		 /* game description */

char projectsubdirectory[] = {"avp/"};
int SavedFrameRate;
int SavedNormalFrameTime;

unsigned char Null_Name[8];


/* Andy 13/10/97

   This global is set by any initialisation routine if a call to AllocateMem fails.
   It can be checked during debugging after all game and level initialisation to see
   if we have run out of memory.
*/
int memoryInitialisationFailure = 0;


/* start inits for the game*/

void ProcessSystemObjects();

/*runtime maintainance*/

void FindObjectOfFocus();
void MaintainPlayer(void);
void CreatePlayersImageInMirror(void);
void CreateStarArray(void);
void MessageHistory_Initialise();
void TimeScaleThingy();
void MessageHistory_Maintain(void);

bool bTurnSpeedAdjust = true; // when true, players turn speed will half when crouched or walking

void DetermineGameVersion()
{
	// test for demo versions first
	if (DoesFileExist("ENGLISH.TXT")) {
		gameVersion = ePredatorDemo;
		Con_PrintMessage("Detected Predator Demo");
	}
	else if (DoesFileExist("AENGLISH.TXT")) {
		gameVersion = eAlienDemo;
		Con_PrintMessage("Detected Alien Demo");
	}
	else if (DoesFileExist("MENGLISH.TXT")) {
		gameVersion = eMarineDemo;
		Con_PrintMessage("Detected Marine Demo");
	}

	// retail standard or Gold?
	else if (DoesFileExist("avp_huds/mdisk.rif")) {
		gameVersion = eRetailGold;
		Con_PrintMessage("Detected Gold edition");
	}
	else {
		gameVersion = eRetailStandard;
		Con_PrintMessage("Detected Standard edition");
	}
}

bool IsDemoVersion()
{
	if ((gameVersion == eRetailStandard) || (gameVersion == eRetailGold)) {
		return false;
	} else {
		return true;
	}
}

/* bjd - check for game specific variables from the use config file */
void SetConfigGameVariables()
{
	bTurnSpeedAdjust = Config_GetBool("[Gameplay]", "TurnSpeedAdjust", true);
}

/*********************************************

Init Game and Start Game

*********************************************/

void InitGame(void)
{
	/*
		RWH 
		InitGame is to be used only to set platform independent
		varibles. It will be called ONCE only by the game
	*/

	/***** Set up default game settings*/

	AvP.Language = I_English;
	AvP.GameMode = I_GM_Playing;
	AvP.Network = I_No_Network;
	AvP.Difficulty = I_Medium;

 	// Modified by Edmond for Mplayer demo
 	#ifdef MPLAYER_DEMO
 		AvP.StartingEnv = I_Dml1;
 	#else
 		AvP.StartingEnv = I_Entrance;
 	#endif
	AvP.CurrentEnv = AvP.StartingEnv;
	AvP.PlayerType = I_Marine;

	AvP.ElapsedSeconds = 0;
	AvP.ElapsedMinutes = 0;
	AvP.ElapsedHours = 0;
	
	AvP.NetworkAIServer = 0;

	// Added by DHM 18/11/97: Hook for my initialisation code:
	DAVEHOOK_Init();

	/* KJL 12:03:18 30/01/98 - Init console variables and commands */
	CreateGameSpecificConsoleVariables();
	CreateGameSpecificConsoleCommands();
	
	/* Next one is CDF's */
	CreateMoreGameSpecificConsoleVariables();

	#if DEATHMATCH_DEMO
	SetToMinimalDetailLevels();
	#else
	SetToDefaultDetailLevels();
	#endif

	SetConfigGameVariables();
}

void StartGame(void)
{
	ProcessorStageClock levelStart(kProcessorMakeAll);   // the whole of the level's start here, in the stall list's making line (frame_timing.h)

	/* called whenever we start a game (NOT when we change */
	/* environments - destroy anything from a previous game*/

	/*
	Temporarily disable sounds while loading. Largely to avoid 
	some irritating teletext sounds starting up
	*/

	int playSoundsStore=PlaySounds;
	PlaySounds=0;

	// bjd 08/02/10 - crash fix. Re-check this?
	/*	surely we should init squad data here?
	*	funtion calls in create_strategies_from_list(); test data in squad struct
	*	but if this hasn't been initialised, it surely just contains garbage?
	*	keep an eye on this! 
	*/
	InitSquad();

	//get the music to start again at the beginning of the play list.
	Music_ResetForLevel();

	ProcessSystemObjects();
	
	create_strategies_from_list();
	AssignAllSBNames();
	// AvPx's Set Parent (avpx_parent.h): each link's two objects found now they are made and named, and the child's offset from its parent taken
	// from where the level placed the two
	AvPxParent_BindAtLevelStart();
	
	SetupVision();
	/*-------------- Patrick 11/1/97 ----------------
	  Initialise visibility system and NPC behaviour 
	  systems for new level.	  
	  -----------------------------------------------*/
	
	InitObjectVisibilities();
	InitPheromoneSystem();
	BuildFarModuleLocs();
	// The map of walls and ceilings an alien can find its way along, unless the console's FLOORISLAVA OFF asked for 1999's aliens. It's
	// built on a thread of its own.
	{
		ProcessorStageClock clock(kProcessorMakeAlienWays);
		AlienWays_LevelStart();
	}

	// AvPx's rain (avpx_rain_roofs.h): where it can fall in each ticked module, from the same list of the level's polygons the alien ways make
	{
		ProcessorStageClock clock(kProcessorMakeRoofs);
		AvPxRain_BuildRoofs();
	}

	// the rain and snow proof (avpx_weather_buildup.h): a build-up map on every weathered module's roof map, all dry, when the launch words asked for weather
	{
		ProcessorStageClock clock(kProcessorMakeBuildUp);
		AvPxBuildUp_Make();
	}

	// the sky's shadow volumes, for the stencil's way of deciding where the snow lies (snow_cover.h): made once here, from the level's polygons and the
	// build-up's floors, whenever the level snows, so J's SNOW STENCIL place can turn the stencil on while playing (their cost is in their log line)
	if (AvPxSnowCover_Stencil() || AvPxWeather_Ask().kind == AvPxWeatherAsk::Snow || AvPxCardWater_On())
	{
		ProcessorStageClock clock(kProcessorMakeSkyVolumes);
		AvPxSkyVolumes_Build();
	}

	// and the exact cut of the snowed ground (snow_area.h): each snowed floor cut by the polygons above it, the ground's mesh from the pieces, made once whenever the level snows,
	// so the cut way of covering the snow can be turned on while playing
	// (water on the card, card_material.h, is rain over the snow's machinery: it needs the cut's ground and its sky volumes as the snow does)
	if (AvPxWeather_Ask().kind == AvPxWeatherAsk::Snow || AvPxCardWater_On())
	{
		ProcessorStageClock clock(kProcessorMakeSnowCut);
		AvPxSnowCut_Make();
	}
	// and the flood's and the snow's one-time parts on the card (their ground, light and pictures), from those maps, while the level loads
	{
		ProcessorStageClock clock(kProcessorMakeFloodSnow);
		AvPxFloodSnow_MakeOnCard();
	}

	// and its drops on the card, from those roof maps, while the level loads rather than on the first frame the rain is seen
	{
		ProcessorStageClock clock(kProcessorMakeRain);
		AvPxRain_MakeOnCard();
	}

	// AvPx's water (avpx_water_edges.h): for each surface, the lines where the level meets it, its calm under roofs and its rooms
	{
		ProcessorStageClock clock(kProcessorMakeWater);   // the water's edges, its stream and the look under it: the three together
		AvPxWater_BuildEdges();
		// and its per-corner stream (avpx_water_stream.h): which buffer each of its tiles reads, and those buffers made on the card while the level loads
		AvPxWater_PlanStream();
		AvPxWater_MakeStreamOnCard();
		// and the look under it (underwater_view.h): what the console's UNDERWATERTONE said in the last level let go, so each water's own tone counts
		Underwater_LevelStarts();
	}

	InitHive();
//	InitSquad();

	InitialiseParticleSystem();
	InitialiseSfxBlocks();
	InitialiseLightElementSystem();

	AvP.DestructTimer=-1;

	// DHM 18/11/97: I've put hooks for screen mode changes here for the moment:
	DAVEHOOK_ScreenModeChange_Setup();
	DAVEHOOK_ScreenModeChange_Cleanup();

	/* KJL 11:46:42 30/03/98 - I thought it'd be nice to display the version details
	when you start a game */
	#if PREDATOR_DEMO||MARINE_DEMO||ALIEN_DEMO
	#else
//	GiveVersionDetails();
	#endif

	#if MIRRORING_ON
	if (Current_Level_Requires_Mirror_Image())
	{
		CreatePlayersImageInMirror();
	}
	#endif

	/* KJL 16:13:30 01/05/98 - rubber ducks! */
	CreateRubberDucks();

	if (AvP.PlayerType==I_Alien)
	{
		LeanScale=ONE_FIXED*3;
	}
	else
	{
		LeanScale=ONE_FIXED;
	}
	
	// How big the HUD is drawn, for every species: see HUD_FollowTheScreen, in d3d_hud.cpp
	HUD_FollowTheScreen(true);

	InitialiseTriggeredFMVs();
	CreateStarArray();

	//check the containing modules for preplaced decals
	check_preplaced_decal_modules();

	CurrentGameStats_Initialise();
	MessageHistory_Initialise();

	if (DISCOINFERNO_CHEATMODE || TRIPTASTIC_CHEATMODE)
	{
		MakeLightElement(&Player->ObWorld,LIGHTELEMENT_ROTATING);
	}

	//restore the play sounds setting
	PlaySounds=playSoundsStore;

  	//make sure the visibilities are up to date
  	Global_VDB_Ptr->VDB_World = Player->ObWorld;
  	AllNewModuleHandler();
  	DoObjectVisibilities();
}


#define FIXED_MINUTE ONE_FIXED*60

void DealWithElapsedTime()
{
	AvP.ElapsedSeconds += NormalFrameTime;
	
	if(AvP.ElapsedSeconds  >= FIXED_MINUTE)
	{
		AvP.ElapsedSeconds -= FIXED_MINUTE;
		AvP.ElapsedMinutes ++;
	}
	
	if(AvP.ElapsedMinutes >= 60)
	{
		AvP.ElapsedMinutes -= 60;
		AvP.ElapsedHours ++;
	}		
}


/**********************************************

 Main Loop Game Functions

**********************************************/
void UpdateGame(void)
{
	/* Read Keyboard, Keypad, Joystick etc. */
	ReadUserInput();

	/* DHM 18/11/97: hook for my code */
	DAVEHOOK_Maintain();

	/*-------------- Patrick 14/11/96 ----------------
	 call the pheronome system maintainence functions
	-------------------------------------------------*/
	PlayerPheromoneSystem();
	AiPheromoneSystem();

	// The alien ways, before any alien moves: the log hears how the map's build went, aliens no longer on a way get their usual
	// gravity back, and the searches for ways carry on. It does nothing with FLOORISLAVA OFF.
	{
		ProcessorStageClock clock(kProcessorAlienWaysFrame);   // a frame's own part of the alien ways: the grid that was asked for at the level's start may be finished in it
		AlienWays_Frame();
	}

	// the rain and snow proof: the water and snow build up, run off and fall from edges, by this frame's game time
	{
		ProcessorStageClock clock(kProcessorBuildUpStep);   // (its time is in the log's weather line; frame_timing.h)
		AvPxBuildUp_Step((double)NormalFrameTime / (double)ONE_FIXED);
	}

	/*-------------- Patrick 11/1/97 ----------------
	Call the alien hive management function
	-------------------------------------------------*/
	// a Hudson run with a marine keeps everything else still, so nothing new turns up, unless it asked for a fight; and so does a lane probe
	if ((!HudsonMarineIsOn && !HudsonLanesAreOn && !HudsonWalkKeepsStill) || HudsonWorldIsLive)
	{
		DoHive();
		DoSquad();
	}

	AvPxParent_BehavioursBegin();
	ObjectBehaviours();
	AvPxParent_BehavioursEnd();

	/* KJL 10:32:55 09/24/96 - update player */
	MaintainPlayer();

	/* KJL 12:54:08 21/04/98 - make sure the player's matrix is always normalised */
	MNormalise(&(Player->ObStrategyBlock->DynPtr->OrientMat));

	/* netgame support: it seems necessary to collect all our messages here, as some
	things depend on the player's behaviour running before anything else... 
	including firing the player's weapon */
	if (AvP.Network != I_No_Network) {
		NetCollectMessages();
	}

	RemoveDestroyedStrategyBlocks();
	{
		if (SaveGameRequest != SAVELOAD_REQUEST_NONE) {
			SaveGame();
		}
		else if (LoadGameRequest != SAVELOAD_REQUEST_NONE) {
			LoadSavedGame();
		}
	}

	ObjectDynamics();

	// AvPx's Set Parent (avpx_parent.h): each child put at its offset from where its track object is now, after the dynamics have moved it
	AvPxParent_Follow();

	/* netgame support */
	if (AvP.Network != I_No_Network) {
		NetSendMessages();
	}

	/* KJL 11:50:18 03/21/97 - cheat modes */
	HandleCheatModes();

	/*------------Patrick 1/6/97---------------
	New sound system
	-------------------------------------------*/
	
	if (playerPherModule) {
		PlatSetEnviroment(playerPherModule->m_sound_env_index, playerPherModule->m_sound_reverb);
	}

	SoundSys_Management();
	DoPlayerSounds();

	MessageHistory_Maintain();

	// However the end was reached, this is the one place that decides what happens next. In a network game of this mode it isn't this machine's to finish alone.
	if (AvP.LevelCompleted && AvP.Network != I_No_Network && SameAsSinglePlayer())
	{
		AvP.LevelCompleted = 0;
		Coop_LevelEndReached();
	}

	if (AvP.LevelCompleted)
	{
		/*
		If player is dead and has also completed level , then cancel
		level completion.
		*/
		PLAYER_STATUS* PlayerStatusPtr = (PLAYER_STATUS*) Player->ObStrategyBlock->SBdataptr;
		if (!PlayerStatusPtr->IsAlive) {
			AvP.LevelCompleted=0;
		}
	}

	if (TRIPTASTIC_CHEATMODE)
	{
		int a = GetSin(CloakingPhase&4095);
		TripTasticPhase = MUL_FIXED(MUL_FIXED(a,a),128)+64;
	}
	if (JOHNWOO_CHEATMODE)
	{
		TimeScaleThingy();
		
		//in john woo mode leanscale is dependent on the TimeScale
		if (AvP.PlayerType == I_Alien) {
			LeanScale=ONE_FIXED*3;
		}
		else {
			LeanScale = ONE_FIXED;
		}

		LeanScale += (ONE_FIXED - TimeScale) * 5;
	}
}





/* MODULE CALL BACK FUNCTIONS .... */



void ModuleObjectJustAllocated(MODULE *mptr)
{
}


void ModuleObjectAboutToBeDeallocated(MODULE *mptr)
{
}

void NewAndOldModules(int num_new, MODULE **m_new, int num_old, MODULE **m_old, char *m_currvis)
{
	/* this is the important bit */
	DoObjectVisibilities();
}

void TimeStampedMessage(char *stringPtr)
{
	static int time=0;
	int t = Platform_Milliseconds();
	LOGDXFMT(("%s %fs\n",stringPtr,(float)(t-time)/1000.0f ));
	time = t;
}
