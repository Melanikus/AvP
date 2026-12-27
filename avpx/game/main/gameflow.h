// Modified 2026-11-08 for the AvP port:
//   the two types only GetMeThisStrategyBlock used go with it (#135)
#ifndef _gameflow_h
#define _gameflow_h 1

// allow a compile flag to switch system on and off
// otherwise assert frenzy may ensue
#include "gamedef.h"
#include "system.h"

// Whether the flow of the game's missions is on. With it off, every security clearance is given.
extern BOOL GameFlowOn;

// How the game's flow starts: a new game or a game resumed.
typedef enum
{
	IGFT_NewGame,
	IGFT_ResumeGame,
}INITGAMEFLOWTYPE;

// The missions of each species: the marine's, the Predator's and the alien's.
typedef enum
{
	MarineMission_NoneAsYet,
	MarineMission_DisableLifts,
	MarineMission_GoToSP2,
	MarineMission_LeaveRnDs,
	MarineMission_GoToCMC6,
	MarineMission_GoToCMC2,
	MarineMission_DestructBase,
	MarineMission_Won,

	PredMission_DestroyComputers,
	PredMission_GetShipGen3,
	PredMission_GetShipCMC2,
	PredMission_KillPredAlien,
	PredMission_KillQueen,
	PredMission_ReturnToShip,

	AlienMission_DestroyMarines,
	AlienMission_DestroyMarinesWithSpit,
	AlienMission_DestoryOtherBaddies,
	AlienMission_DestroyQueen,

	PlayerMissions_Last,

} PLAYERMISSION;

// The lifts that need a security clearance, one number each.
typedef enum
{
	LS_Gen1_Entrance = 1,
	LS_Gen1_Medlab,
	LS_Gen1_Gen2,
	LS_Gen1_Gen3,
	LS_Gen1_SP3,
	LS_Gen1_CMC6,
	LS_Gen1_CMC2,
	LS_Gen1_RnD4,
	LS_Gen1_SP2,
	LS_Gen2_Gen3,
	LS_CMC2_CMC4,
	LS_CMC4_CMC6,
	LS_SP3_MPS2,
	LS_MPS2_MPS4,
	LS_MPS4_SURFACE,
	LS_SP2_RnD2,
	LS_RnD2_RnD3,
	LS_RnD3_RnD4,
	LS_Gen3Internal,
	LS_MaxLifts,

} LIFTSECURITYNUMBERS;

// The things that change the state of the game when they are used: lift overrides, the self-destruct, the computer system, the Predator ships, some switches and datalogs, and the end of the level.
typedef enum
{
	GOT_LIFTOVERRIDE1,
	GOT_LIFTOVERRIDE2,
	GOT_LIFTOVERRIDE3,
	GOT_LIFTOVERRIDE4,
	GOT_SELFDESTRUCT,
	GOT_COMPUTERSYSTEM,
	GOT_PREDSHIP1,
	GOT_PREDSHIP2,
	/* New stuff for Jules's level: 1/12/97 CDF */
	GOT_FAKESWITCH_IN_GENERATOR,
	GOT_DATALOG_1,
	GOT_DATALOG_2,
	GOT_DATALOG_3,
	GOT_ENDLEVEL_EVENT,

	GOT_LASTGAMEOBJECT,
} GAMESTATECHANGEOBJECTS;

// One thing that changes the state of the game: which it is, and the two numbers of its name.
typedef struct
{
	GAMESTATECHANGEOBJECTS StateChangeObjectNum;
	int id1;
	int id2;
}	GAMEOBJECT;


struct player_status;

// Internal Platform independent fns.
extern int ChangingLevelGameFlowUpdate (I_AVP_ENVIRONMENTS current, I_AVP_ENVIRONMENTS next);
// returns 1 if it is playing an FMV, or 0 otherwise

// Sets the player's mission, state flags and security clearances for the start of a game, by species. With the flow off it gives every clearance.
extern void InitGameFlowSystem (struct player_status * ps, INITGAMEFLOWTYPE igft);

// Internal Platform dependent fns.
// see glfwplat.c
extern void DoStartMissionSequence (PLAYERMISSION mission);


#endif
