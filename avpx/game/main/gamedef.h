// Modified 2026-11-06 for the AvP port:
//   two declarations: whether this game plays the same as single player, and the call that tells the other machines an NPC's death has happened
// Modified 2026-11-08 for the AvP port:
//   ChangeEnvironmentToEnv's declaration goes with it (#135)
#ifndef GAMEDEF_INCLUDED

/*
	Contains game specific defininitions of structures
*/

#include "module.h"

/***********************************************

							AVP game description stuff

***********************************************/

/* game modes*/

// Which part of the game is going on: playing, the database, the menus or paused.
typedef enum gamemode
{
	I_GM_Playing,
	I_GM_DataBase,
	I_GM_Menus,
	I_GM_Paused,

} I_GAME_MODE;
	
// What a frame is doing: the game's operations, drawing the world, drawing the HUD, or flipping the buffers.
typedef enum gamedrawmode
{
	I_GDM_GameOperations,
	I_GDM_DrawWorld,
	I_GDM_DrawHud,
	I_GDM_Flippin,

} I_GAMEDRAW_MODE;

/* Languages*/

// The languages of the game's text.
typedef enum languages
{
	I_English, 
	I_French, 
	I_Spanish, 
	I_German, 
	I_Italian,
	I_Swedish,
	I_MAX_NO_OF_LANGUAGES

}I_LANGUAGE;	
 
// Declared here and defined nowhere in the program.
extern char* LanguageDirNames[];


// The species a player can be: marine, Predator or alien.
typedef enum playertypes
{
	I_Marine,
	I_Predator,
	I_Alien,

}I_PLAYER_TYPE;

// Declared here and defined nowhere in the program.
extern char* PlayerNames[];


// What this game is in a network: none, host, peer or dedicated server.
typedef enum networktype
{
	I_No_Network,
	I_Host,
	I_Peer,
	I_DedicatedServer,

}I_NETWORK;


// The difficulties: easy, medium, hard and impossible.
typedef enum gamedifficulty
{
	I_Easy = 0,
	I_Medium,
	I_Hard,
	I_Impossible,
	I_MaxDifficulties

}I_HARDANUFF;

// Every level of the game, single player and multiplayer, by number.
typedef enum environments
{
 //#ifndef MPLAYER_DEMO
  	I_Gen1 = 0,
  	I_Gen2,
  	I_Gen3,
  	I_Gen4,
 	I_Medlab,	// 5
  	I_Cmc1,
  	I_Cmc2,
  	I_Cmc3,
  	I_Cmc4,
 	I_Cmc5,		// 10
  	I_Cmc6,
  	I_Sp1,
  	I_Sp2,
  	I_Sp3,
 	I_Rnd1,		// 15
  	I_Rnd2,
  	I_Rnd3,
  	I_Rnd4,
  	I_Mps1,
 	I_Mps2,		// 20
  	I_Mps3,
  	I_Mps4,
  	I_Surface,
  	I_Entrance,

 	I_Dml1,	// 25- Vertigo.rif for Al
 // #ifndef MPLAYER_DEMO
 	I_Dml2, // KJL 16:59:58 05/1/97 - fruitbat.rif for Al 
 	I_Dml3, // KJL 16:59:58 05/19/97 - kipper.rif for George 
 	I_Dml4, // KJL 16:59:58 05/19/97 - mu.rif for Jake 
 	I_Dml5, // KJL 16:59:58 05/19/97 - mu.rif for Jake 
 	I_Dml6, // 30- KJL 16:59:58 05/19/97 - mu.rif for Jake 
 	I_Dml7, // KJL 16:59:58 05/19/97 - mu.rif for Jake 
 	I_Dml8, // KJL 16:59:58 05/19/97 - mu.rif for Jake 
 	I_Dml9, // KJL 16:59:58 05/19/97 - mu.rif for Jake 
 	I_Dml10, // KJL 16:59:58 05/19/97 - mu.rif for Jake 
 // #endif

 	I_Num_Environments  // 34

}I_AVP_ENVIRONMENTS;

// Declared here and defined nowhere in the program.
extern char* LevelNames[];

#define GAME_NAME_LENGTH 30

// The state of the game as a whole: the language, game mode, network, difficulty, starting and current level, species, the time played, whether the main loop is running, whether the level has to restart, and whether it was completed.
typedef struct avpgamedesc{

	I_LANGUAGE Language;
	I_GAME_MODE GameMode;
	I_GAMEDRAW_MODE GameDrawMode;
	int DatabaseAccessNum;		// to make it easier to pass this around
	I_PLAYER_TYPE PlayerType;
	I_NETWORK Network;
	I_HARDANUFF Difficulty;
	I_AVP_ENVIRONMENTS CurrentEnv;
	I_AVP_ENVIRONMENTS StartingEnv;
	char GameName[GAME_NAME_LENGTH];
	int GameVideoRequestMode;
	int MenuVideoRequestMode;
	int DestructTimer;
	unsigned int ElapsedMinutes;
	unsigned int ElapsedSeconds; 
	unsigned int ElapsedHours;
	/* KJL 15:36:53 03/11/97 - set to zero
	   on death, pressing quit, etc. */
	unsigned char MainLoopRunning :1;
	/* set to 1 when player dies*/
	unsigned char RestartLevel :1; 

	/* set to 1 if you manage to complete the level */
	unsigned char LevelCompleted :1;

	/* If network game, disable generators if unset */
	unsigned char NetworkAIServer	:1;	

}AVP_GAME_DESC;



	
extern AVP_GAME_DESC AvP;	 /*game.c*/

// The game's record of the player's body in the level.
extern DISPLAYBLOCK *Player;

/***************************************************************/
/************************ AVP high level control **************/

/* KJL 15:42:23 10/02/96 - These two are mine. */
extern void MaintainPlayer(void);
// Each frame: looks after the HUD (hud.cpp).
extern void MaintainHUD(void);

// Is this game one that plays the same as single player? True in single player, and in a network game playing a campaign. See pldnet.cpp.
extern bool SameAsSinglePlayer(void);

// That NPC's death has just happened on the host, so its target goes off on the other machines too. See pldnet.h.
extern void LevelEvents_Happened(const char *sourceName);


/*********************************************************/
/*********************** PLAYER CONTROL STUFF ************/
extern bool IDemandGoBackward();
// Whether the forward key or its joystick button is down (platsup.cpp).
extern bool IDemandGoForward();
// Whether the turn right key or its joystick button is down (platsup.cpp).
extern bool IDemandTurnRight();
// Whether the turn left key or its joystick button is down (platsup.cpp).
extern bool IDemandTurnLeft();

/*************************************************
************* ENVIRONMENT STUFF
**************************************************/

/* some old funnier stuff*/
// kept as this struct so we can compile in environmnet 
// changes


// One entry of the list of levels: the name of its main file.
typedef struct environment_list_object{
		char* main;
}ELO;


// The list of levels, one entry for each, in the order of I_AVP_ENVIRONMENTS.
extern ELO* Env_List[];
// Declared here and defined nowhere in the program.
extern int EnvToLoad;

// Lets go of everything that is specific to the level that is loaded, and AvPx's own tables of it (system.cpp).
extern int Destroy_CurrentEnvironment();
// Declared here and defined nowhere in the program.
extern void LoadGameFromFile();
// Declared here and defined nowhere in the program.
extern void SaveGameToFile();
// Does nothing (system.cpp).
extern void InitCharacter();

/****************** MISC Game Externs ****/

// A map of the level's rooms kept while a level loads.
extern MODULEMAPBLOCK TempModuleMap;
// The list of the level's shapes.
extern SHAPEHEADER** mainshapelist;

// Set to 1 by any start-up that could not get the memory it asked for, so that it can be checked after a level has loaded.
extern int memoryInitialisationFailure;

/*******************MISC extern functions ***/

// Adds the last frame's time to the game's clock, moving over to minutes and hours when they are due.
extern void DealWithElapsedTime();

#define GAMEDEF_INCLUDED

#endif



