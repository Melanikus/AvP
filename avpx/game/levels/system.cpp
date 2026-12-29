/* inits the system and controls environment and player loading */
// AvP port by Barry Duncan.
// Modified 2026-11-03 by Melanikus for the AvP port:
//   a level starts with its whole allowance of pictures;
//   the level file path is built with a size limit; a path that does not fit counts as a missing file
// Modified 2026-11-07 by Melanikus for the AvP port:
//   what the game says while a level loads goes in the level's own log, beside it, when the level can't be loaded or has things
//   refused (level_log.h)
// Modified 2026-11-08 by Melanikus for the AvP port:
//   a level's restart forgets the aliens' ways, and a level's end stops the alien ways map's build and lets the map go (alien_ways.h);
//   the log says which level file was loaded, with its size and MD5 sum (level_file_sum.h)
//   ChangeEnvironmentToEnv and IntegrateNewEnvironment are taken out (#135): only the lift's change of environment called them, and
//   it could never run

#include "3dc.h"
#include "alien_ways.h"
#include "level_file_sum.h"
#include "level_log.h"
#include "texture_relief.h"
#include "RimLoader.h"
#include "module.h"
#include "strategy_def.h"
#include "gamedef.h"
#include "bh_types.h"
#include "gameplat.h"
#define UseLocalAssert TRUE
#include "ourasert.h"
#include "bh_far.h"
#include "pheromone.h"
#include "huddefs.h"
#include "hudson.h"
#include "hud_gfx.h"
#include "bh_generator.h"
#include "pvisible.h"
#include "projload.hpp" // c++ header which ignores class definitions/member functions if __cplusplus is not defined ?
#include "menus.h"

/*------------Patrick 1/6/97---------------
New sound system 
-------------------------------------------*/
#include "psndplat.h"
#include "progress_bar.h"
#include "bh_rubberduck.h"
#include "game_statistics.h"
#include "MusicPlayer.h"
#include "logstring.h"
#include "savegame.h"   // SaveGame_NoteTheLevel: the level a save records (added 2026-11-10)
#include "save_level_record.h"   // kSaveLevelCustomMapName (AvP #419, 2026-12-08)
#include "custom_maps.h"   // CustomMaps_Playing: a custom map's record names it kSaveLevelCustomMapName (AvP #419, 2026-12-08)
#include "avpx_data.h"   // AvPxData_ForgetLevel: AvPx's tables of the level, forgotten at its end (added 2026-12-06 for the AvP port)
#include "avpx_weather_buildup.h"   // AvPxWeather_LetGoOfTheLevel: the weather's own state, let go of at the level's end (added 2026-12-29 for the AvP port)
#include "avpx_parent.h"   // AvPxParent_BindAtLevelStart: a restart binds Set Parent's links again (added 2026-12-18 for the AvP port, AvP #468)


// EXTERNS


extern int WindowMode;
extern int VideoMode;

extern SCREENDESCRIPTORBLOCK ScreenDescriptorBlock;

extern SHAPEHEADER** mainshapelist;

extern int NumActiveBlocks;
extern int NumOnScreenBlocks;
extern DISPLAYBLOCK *ActiveBlockList[];

extern MODULEMAPBLOCK AvpCompiledMaps[];
extern MAPHEADER TestMap[];
extern MAPHEADER Map[];
extern MAPHEADER * staticmaplist[];
extern MAPBLOCK8 Player_and_Camera_Type8[];

extern void create_strategies_from_list();
extern void AssignAllSBNames();

extern SCENEMODULE **Global_ModulePtr;
extern SCENEMODULE *MainSceneArray[];

extern int Resolution;
extern void SetupVision(void);
extern void ReInitHUD(void);
void InitSquad(void);
void InitialiseParticleSystem(void);
void InitialiseSfxBlocks(void);
void InitialiseLightElementSystem(void);
extern void InitialiseTriggeredFMVs();
void MessageHistory_Initialise(void);
void TeleportNetPlayerToAStartingPosition(STRATEGYBLOCK *playerSbPtr, int startOfGame);
void TimeStampedMessage(char *stringPtr);

extern void DeallocateSoundsAndPoolAllocatedMemory();


/*Globals */
WINSCALEXY TopLeftSubWindow;
WINSCALEXY ExtentXYSubWindow;


// static 

static int ReadModuleMapList(MODULEMAPBLOCK *mmbptr);
RIFFHANDLE env_rif = INVALID_RIFFHANDLE;
RIFFHANDLE player_rif = INVALID_RIFFHANDLE;
RIFFHANDLE alien_weapon_rif = INVALID_RIFFHANDLE;
RIFFHANDLE marine_weapon_rif = INVALID_RIFFHANDLE;
RIFFHANDLE predator_weapon_rif = INVALID_RIFFHANDLE;

void ProcessSystemObjects();

/*******************************************************************************************/
/*******************************************************************************************/
/***************		   GAME AND ENIVROMENT CONTROL			  **************************/

void InitCharacter()
{
	/*** RWH cleans up the character initialisation 
			 it would be nice if this can be called when
			 we load up a game of a different character
	***/
	
	// load charcater specific rif and sounds

	if (player_rif != INVALID_RIFFHANDLE)
	{
		// we already have a player loaded - delete the bastard
		avp_undo_rif_load(player_rif);
	}
	if (alien_weapon_rif != INVALID_RIFFHANDLE)
	{
		// we already have a player loaded - delete the bastard
		avp_undo_rif_load(alien_weapon_rif);
	}
	if (marine_weapon_rif != INVALID_RIFFHANDLE)
	{
		// we already have a player loaded - delete the bastard
		avp_undo_rif_load(marine_weapon_rif);
	}
	if (predator_weapon_rif != INVALID_RIFFHANDLE)
	{
		// we already have a player loaded - delete the bastard
		avp_undo_rif_load(predator_weapon_rif);
	}

	Start_Progress_Bar();

	Set_Progress_Bar_Position(PBAR_HUD_START);

	switch (AvP.Network)
	{
		case I_No_Network:
		{
			// set up the standard single player game
			switch (AvP.PlayerType)
			{
				case I_Marine:
				{
					marine_weapon_rif = avp_load_rif("avp_huds/marwep.rif");
					Set_Progress_Bar_Position(PBAR_HUD_START+PBAR_HUD_INTERVAL*.25);
					player_rif = avp_load_rif("avp_huds/marine.rif");
					break;
				}
				case I_Predator:
				{
					predator_weapon_rif = avp_load_rif("avp_huds/pred_hud.rif");
					Set_Progress_Bar_Position(PBAR_HUD_START+PBAR_HUD_INTERVAL*.25);
					player_rif = avp_load_rif("avp_huds/predator.rif");
					break;
				}
				case I_Alien:
				{
					#if ALIEN_DEMO
					alien_weapon_rif = avp_load_rif("alienavp_huds/alien_hud.rif");
					Set_Progress_Bar_Position(PBAR_HUD_START+PBAR_HUD_INTERVAL*.25);
					player_rif = avp_load_rif("alienavp_huds/alien.rif");
					#else
					alien_weapon_rif = avp_load_rif("avp_huds/alien_hud.rif");
					Set_Progress_Bar_Position(PBAR_HUD_START+PBAR_HUD_INTERVAL*.25);
					player_rif = avp_load_rif("avp_huds/alien.rif");
					#endif
					break;
				}
				default:
				{
					GLOBALASSERT(2<1);
				}
			}
			break;
		}
		default:
		{
			// set up a multiplayer game - here becuse we might end
			// up with a cooperative game
			//load all weapon rifs
			marine_weapon_rif = avp_load_rif("avp_huds/marwep.rif");
			predator_weapon_rif = avp_load_rif("avp_huds/pred_hud.rif");
			alien_weapon_rif = avp_load_rif("avp_huds/alien_hud.rif");

			Set_Progress_Bar_Position(PBAR_HUD_START+PBAR_HUD_INTERVAL*.25);
			player_rif = avp_load_rif("avp_huds/multip.rif");
		}
	}
	Set_Progress_Bar_Position(PBAR_HUD_START+PBAR_HUD_INTERVAL*.5);

	copy_rif_data(player_rif,CCF_IMAGEGROUPSET,PBAR_HUD_START+PBAR_HUD_INTERVAL*.5,PBAR_HUD_INTERVAL*.25);

	Set_Progress_Bar_Position(PBAR_HUD_START+PBAR_HUD_INTERVAL*.75);

	if (alien_weapon_rif != INVALID_RIFFHANDLE)
		copy_rif_data(alien_weapon_rif, CCF_LOAD_AS_HIERARCHY_IF_EXISTS|CCF_IMAGEGROUPSET|CCF_DONT_INITIALISE_TEXTURES, PBAR_HUD_START+PBAR_HUD_INTERVAL*.5, PBAR_HUD_INTERVAL*.25);

	if (marine_weapon_rif != INVALID_RIFFHANDLE)
		copy_rif_data(marine_weapon_rif,CCF_LOAD_AS_HIERARCHY_IF_EXISTS|CCF_IMAGEGROUPSET|CCF_DONT_INITIALISE_TEXTURES, PBAR_HUD_START+PBAR_HUD_INTERVAL*.5, PBAR_HUD_INTERVAL*.25);

	if (predator_weapon_rif != INVALID_RIFFHANDLE)
		copy_rif_data(predator_weapon_rif, CCF_LOAD_AS_HIERARCHY_IF_EXISTS|CCF_IMAGEGROUPSET|CCF_DONT_INITIALISE_TEXTURES, PBAR_HUD_START+PBAR_HUD_INTERVAL*.5, PBAR_HUD_INTERVAL*.25);

	Set_Progress_Bar_Position(PBAR_HUD_START+PBAR_HUD_INTERVAL);
	//copy_chunks_from_environment(0);

	/*KJL*************************************
	*   Setup generic data for weapons etc   *
	*************************************KJL*/

	InitialiseEquipment();

	InitHUD();
}

void RestartLevel()
{
	// A test run may be pretending the blocks have run out. A restart really does give every block back, so that stops here.
	extern bool HudsonTest_NoStrategyBlocks;
	extern bool HudsonTest_NoDisplayBlocks;
	extern bool HudsonTest_NoLightBlocks;

	HudsonTest_NoStrategyBlocks = false;
	HudsonTest_NoDisplayBlocks = false;
	HudsonTest_NoLightBlocks = false;

	//get the music to start again at the beginning of the play list.
	Music_ResetForLevel();

	CleanUpPheromoneSystem();
	// now deallocate the module vis array
	DeallocateModuleVisArrays();

	/* destroy the VDB list */
	InitialiseVDBs();
	InitialiseTxAnimBlocks();


	// deallocate strategy and display blocks
	{
		int i ;

		i = maxstblocks;
		DestroyAllStrategyBlocks();
		while(i--)
		{
			ActiveStBlockList[i] = NULL;
		}

		// Modified 2026-11-08 by Melanikus for the AvP port:
		//   the aliens' ways go with the aliens; the alien ways map stays, as the level's shape does (alien_ways.h)
		AlienWays_LevelRestarts();

		i = maxdisplayblocks;
		InitialiseObjectBlocks();
		while (i --)
		{
			ActiveBlockList[i] = NULL;
		}
	}

	//stop all sound
	SoundSys_StopAll();

	//reset the displayblock for modules to 0
	{
		int i=2;
		while (MainScene.sm_module[i].m_type!=mtype_term)
		{
			MainScene.sm_module[i].m_dptr=0;
			i++;
		}
	}

	// set the Onscreenbloock lsit to zero
	NumOnScreenBlocks = 0;

	//start reinitialising stuff

	/* surely we should init squad data here?
	* funtion calls in create_strategies_from_list(); test data in squad struct
	* but if this hasn't been initialised, it surely just contains garbage?
	* keep an eye on this! 
	*/
	InitSquad();
	
	ProcessSystemObjects();

	create_strategies_from_list();
	AssignAllSBNames();
	// AvPx's Set Parent (avpx_parent.h): the links the level gave bound again to the objects just made, as the level's first start binds them
	// (game.cpp). A load then puts the save on top (savegame.cpp, AvPxParent_AfterLoad). Added 2026-12-18 for the AvP port, AvP #468
	AvPxParent_BindAtLevelStart();

	SetupVision();
	InitObjectVisibilities();
	InitPheromoneSystem();
	InitHive();
//	InitSquad();

	/* KJL 14:22:41 17/11/98 - reset HUD data, such as where the crosshair is,
	whether the Alien jaw is on-screen, and so on */
	ReInitHUD();

	InitialiseParticleSystem();
	InitialiseSfxBlocks();
	InitialiseLightElementSystem();
	CreateRubberDucks();
	InitialiseTriggeredFMVs();

//	CheckCDStatus(); // CHECKME

	/*Make sure we don't get a slow frame when we restart , since this can cause problems*/
	ResetFrameCounter();

	CurrentGameStats_Initialise();
	MessageHistory_Initialise();

	if (HudsonRunIsOn)
	{
		Hudson_TheLevelStartedAgain();
	}

	if (AvP.Network!=I_No_Network)
	{
		TeleportNetPlayerToAStartingPosition(Player->ObStrategyBlock,1);
	}
	else
	{
		//make sure the visibilities are up to date
		extern VIEWDESCRIPTORBLOCK* Global_VDB_Ptr;
		Global_VDB_Ptr->VDB_World = Player->ObWorld;
		AllNewModuleHandler();
		DoObjectVisibilities();
	}
}

static ELO JunkEnv; /* This is not needed */
ELO* Env_List[I_Num_Environments] = { &JunkEnv };

/**** Construct filename and go for it ***************/
void DestroyActiveBlockList(void);
void InitialiseObjectBlocks(void);

char EnvFileName[100];
char LevelDir[100];

void ProcessSystemObjects()
{
	int i;

	MODULEMAPBLOCK* mmbptr = &AvpCompiledMaps[0];
	STRATEGYBLOCK* sbptr;

	/* PC Loading.
		 1 LoadRif File 
		 			a sets up precompiled shapes
					b	sets up other loaded shapes
					c sets maps ans SBs for loaded maps
					
		 2 
	*/


	#if TestRiffLoaders
	ReadMap(Map);							 /* for chunck loader*/
	ReadModuleMapList(mmbptr);
	#else
	#if SupportModules
	ReadModuleMapList(mmbptr);
	#endif /*SupportModules*/
	ReadMap(Map);	
	#endif

	/*HACK HACK*/

	sbptr = AttachNewStratBlock((MODULE*)NULL,
				(MODULEMAPBLOCK*)&Player_and_Camera_Type8[0],
				Player);

	AssignRunTimeBehaviours(sbptr);

	#if SupportModules

	Global_ModulePtr = MainSceneArray;
	PreprocessAllModules();
	i = GetModuleVisArrays();
	if (i == FALSE) 
	{
		textprint("GetModuleVisArrays() failed\n");
	}

	#endif
}

static int ReadModuleMapList(MODULEMAPBLOCK *mmbptr)
{
	MODULE m_temp;

	DISPLAYBLOCK *dptr;
	STRATEGYBLOCK *sbptr;
	/* this automatically attaches sbs to dbs */

	while (mmbptr->MapType != MapType_Term)
	{
		m_temp.m_mapptr = mmbptr;
		m_temp.m_sbptr = (STRATEGYBLOCK*)NULL;
		m_temp.m_dptr = NULL;
		AllocateModuleObject(&m_temp); 
		dptr = m_temp.m_dptr;
		LOCALASSERT(dptr); /* if this fires, cannot allocate displayblock */
		dptr->ObMyModule = NULL;
		sbptr = AttachNewStratBlock((MODULE*)NULL, mmbptr, dptr);
		/* enable compile in behaviours here */
		AssignRunTimeBehaviours(sbptr);

		mmbptr++;
	}

	return 0;
}

void UnloadRifFile()
{
	unload_rif(env_rif);
}

const char *GameDataDirName = "avp_rifs";
const char *FileNameExtension = ".rif";

// Loads the level the game is set to start (Env_List[AvP.CurrentEnv]), reading its file with "load", one of the two ways below. Gives
// back false if its file can't be loaded: the level's log is written first, and nothing of the level is in.
static bool LoadTheLevel(RIFFHANDLE (*load)(const char *))
{
	char file_and_path[MAX_PATH];
	
	// Every level comes through here, whichever way it was started
	RimLoader_NewLevel();

	Set_Progress_Bar_Position(PBAR_LEVEL_START);
	
	// clear the dir names
	file_and_path[0] = '\0';
	EnvFileName[0] = '\0';
	LevelDir[0] = '\0';

	// From here until the level is in, what the game says is kept for the level's own log as well
	LevelLog_StartGathering();
	bool pathMade = false;

	// Set up the dirname for the Rif load
	// (LevelName can hold up to 259 characters for a custom level, so the whole path may not fit. A path cut short could
	// name a different file, so a path that does not fit counts as a missing file.)
	if (_snprintf(file_and_path, sizeof(file_and_path) - 1, "%s/%s%s", GameDataDirName, Env_List[AvP.CurrentEnv]->main, FileNameExtension) < 0)
	{
		LogErrorString(std::string("level file path too long: ") + GameDataDirName + "/" + Env_List[AvP.CurrentEnv]->main + FileNameExtension);
		env_rif = INVALID_RIFFHANDLE;
	}
	else
	{
		file_and_path[sizeof(file_and_path) - 1] = '\0';
		pathMade = true;
		env_rif = load((const char*)&file_and_path[0]);
	}
	Set_Progress_Bar_Position(PBAR_LEVEL_START+PBAR_LEVEL_INTERVAL*.4);

	if (INVALID_RIFFHANDLE == env_rif)
	{
		// The level can't be loaded, so its log is always written, before the caller hears of it
		LevelLog_Finish(GameDataDirName, Env_List[AvP.CurrentEnv]->main, pathMade ? file_and_path : "", true);
		return false;
	}

	// Which level file this machine loaded, with its size and MD5 sum, as the loader worked them out from its own reads of it. Every
	// machine in a network game should load the same file, and this line lets testers' logs be compared (level_file_sum.h).
	LogString(LevelFileSum_Line(file_and_path, avp_rif_file_sum(env_rif)));

	// The same name, size and sum are what each new save made on this level records, and what a load is held to (savegame.h; added
	// 2026-11-10 by Melanikus for the AvP port, SAVE-HOSTILE-1 part c)
	{
		LevelFileSum const levelSum = avp_rif_file_sum(env_rif);

		// A custom map's level is "Custom/<its name>", which a record can't hold (a '/', and a name of up to 39 letters with spaces): its record
		// names it kSaveLevelCustomMapName, and its file's size and MD5 hold a load to that very file. Which map it is, the save's first block says
		// (savegame.h, LEVEL_SAVE_BLOCK_CUSTOM). AvP #419; modified 2026-12-08 for the AvP port: a custom map's save had no record at all
		SaveGame_NoteTheLevel(CustomMaps_Playing() ? kSaveLevelCustomMapName : Env_List[AvP.CurrentEnv]->main, levelSum.bytes, levelSum.md5);
	}

	copy_rif_data(env_rif, CCF_ENVIRONMENT, PBAR_LEVEL_START+PBAR_LEVEL_INTERVAL*.4, PBAR_LEVEL_INTERVAL*.6);

	// The level is in. Its log is written only if something in it was refused.
	LevelLog_Finish(GameDataDirName, Env_List[AvP.CurrentEnv]->main, file_and_path, false);

	textureRelief.LogWhatIsHeld();
	return true;
}

// The editor's way to start a level: a file the loader refuses comes back as false, with nothing shown (avp_try_load_rif), so the
// mapper is told why instead of the editor ending. (Changed 2026-11-14 by Melanikus for the AvP port: it used to read the file the
// game's way, which shows a message and stops at a refused file before this could give anything back.)
bool TryLoadRifFile()
{
	return LoadTheLevel(avp_try_load_rif);
}

// The game's own way to start a level. A file the loader refuses shows its message and stops the game inside avp_load_rif, exactly
// as it always has; a level that can't be loaded otherwise stops the game here, with the same exit code as it always has.
void LoadRifFile()
{
	if (!LoadTheLevel(avp_load_rif))
	{
		exit(0x3421);
	}
}

int Destroy_CurrentEnvironment(void)
{
	// RWH destroys all en specific data

	// function to change environment when we 
	// are playing a game	- environmnet reset
	
	// this stores all info we need

	TimeStampedMessage("Beginning Destroy_CurrentEnvironment");
	//CreateLevelMetablocks(AvP.CurrentEnv);
	TimeStampedMessage("After CreateLevelMetablocks");

	// AvPx's own tables of the level (avpx_data.h): its water, waterfalls, rain and riders name its modules and pictures, which go below.
	// Forgotten first, so a frame drawn before the next level is read (its loading screen) finds none of them. Added 2026-12-06 for the AvP port
	AvPxData_ForgetLevel();

	// and the weather's own state (avpx_weather_buildup.h): the build-up, the cut's meshes, the card's pictures and the flood's buffers, which the next level's
	// start makes again and nothing reads before then; held, the menus kept the last level's (the card stepped and drew its water over them). Added 2026-12-29 for the AvP port
	AvPxWeather_LetGoOfTheLevel();

	/*----------------------Patrick 14/3/97-----------------------
	  Clean up AI systems at end of level
	--------------------------------------------------------------*/

	{
		int i ;

		i = maxstblocks;
		DestroyAllStrategyBlocks();
		while (i--)
		{
			ActiveStBlockList[i] = NULL;
		}

		i = maxdisplayblocks;
		InitialiseObjectBlocks();
		while (i --)
		{
			ActiveBlockList[i] = NULL;
		}
	}
	TimeStampedMessage("After object blocks");
	
	//Get rid of all sounds
	//Deallocate memory for all shapes and hierarchy animations
	DeallocateSoundsAndPoolAllocatedMemory();
	
	// The alien ways map's build only ever reads its own copy of the level, so it can be stopped here. It's waited for before anything goes.
	AlienWays_LevelEnd();
	KillFarModuleLocs();
	TimeStampedMessage("After KillFarModuleLocs");
	CleanUpPheromoneSystem();
	TimeStampedMessage("After CleanUpPheromoneSystem");

	// now deasllocate the module vis array
	DeallocateModuleVisArrays();
	TimeStampedMessage("After DeallocateModuleVisArrays");

	/* destroy the VDB list */
	InitialiseVDBs();
	TimeStampedMessage("After InitialiseVDBs");

	InitialiseTxAnimBlocks(); // RUN THE npcS ON OUR OWN
	TimeStampedMessage("After InitialiseTxAnimBlocks");

	/* frees the memory from the env load*/
	DeallocateModules();
	TimeStampedMessage("After DeallocateModules");

	avp_undo_rif_load(env_rif);
	TimeStampedMessage("After avp_undo_rif_load");

	// set the Onscreenbloock lsit to zero
	NumOnScreenBlocks = 0;

	return 0;
}

// project spec game exit
void ExitGame(void)
{
	if (player_rif != INVALID_RIFFHANDLE)
	{
		avp_undo_rif_load(player_rif);
		player_rif=INVALID_RIFFHANDLE;
	}
	
	if (alien_weapon_rif != INVALID_RIFFHANDLE)
	{
		avp_undo_rif_load(alien_weapon_rif);
		alien_weapon_rif=INVALID_RIFFHANDLE;
	}
	if (marine_weapon_rif != INVALID_RIFFHANDLE)
	{
		avp_undo_rif_load(marine_weapon_rif);
		marine_weapon_rif=INVALID_RIFFHANDLE;
	}
	if (predator_weapon_rif != INVALID_RIFFHANDLE)
	{
		avp_undo_rif_load(predator_weapon_rif);
		predator_weapon_rif=INVALID_RIFFHANDLE;
	}
}
