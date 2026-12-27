// Modified 2026-11-06 for the AvP port:
//   how many NPCs may be near at once comes from NearNpcLimit, which gives each player a share in a game that plays the same as single player

/*------------------------Patrick 26/11/96-----------------------------
  Header file for FAR AI alien behaviour
  --------------------------------------------------------------------*/

#ifndef _bhfar_h_
#define _bhfar_h_ 1

/* enum for far alien target module	status */
typedef	enum fnpc_targetmodulestatus
{
	NPCTM_NoEntryPoint,
	NPCTM_NormalRoom,
	NPCTM_AirDuct,
	NPCTM_LiftTeleport,
	NPCTM_ProxDoorOpen,
	NPCTM_ProxDoorNotOpen,
	NPCTM_LiftDoorOpen,
	NPCTM_LiftDoorNotOpen,
	NPCTM_SecurityDoorOpen,
	NPCTM_SecurityDoorNotOpen,


} NPC_TARGETMODULESTATUS;

/* prototypes */
extern void FarAlienBehaviour(STRATEGYBLOCK *sbPtr);
// Defined in pfarlocs.cpp: builds, for each AI module of the level, the lists of its entry points and of its auxiliary places that creatures out of sight are moved to.
extern void BuildFarModuleLocs(void);
// Defined in pfarlocs.cpp: frees those lists; it has to be called before a level is loaded again.
extern void KillFarModuleLocs(void);

// Moves a creature that is out of sight into the module targetModule: if the module is a visible one, to its entry point from the creature's module; otherwise to a random auxiliary place in it (raised by half the creature's height and a little more), or to the entry point if there are none. An alien or a marine is not moved if the module already holds MAX_GENERATORNPCSPERMODULE of the creatures from the generators, or if it is visible and NearNpcLimit of them can already be seen. The creature is turned to face the way it moved.
extern void LocateFarNPCInModule(STRATEGYBLOCK *sbPtr, MODULE *targetModule);
// The same as LocateFarNPCInModule, for an AI module: the module is the whole AI module, and it counts as visible if any of its modules is (AIModuleIsVisible).
extern void LocateFarNPCInAIModule(STRATEGYBLOCK *sbPtr, AIMODULE *targetModule);
// How a creature can get into the AI module targetModule from the one it is in: NPCTM_NoEntryPoint if there is no entry point (or the only one is for aliens and alien is 0), the state of the door if the module is a proximity, lift or security door (open or not), NPCTM_LiftTeleport if the creature is a lift, NPCTM_AirDuct for an air duct, else NPCTM_NormalRoom.
extern NPC_TARGETMODULESTATUS GetTargetAIModuleStatus(STRATEGYBLOCK *sbPtr, AIMODULE *targetModule, int alien);

// Picks the AI module a far creature should go to while hunting: the neighbouring module (one it may enter, CheckAdjacencyValidity) with the strongest smell of the player, or its own if that is stronger than all of them; 0 if it is in no module.
extern AIMODULE *FarNPC_GetTargetAIModuleForHunt(STRATEGYBLOCK *sbPtr, int alien);
// Picks the AI module a far creature should go to while hunting by the smell that every alien leaves: the neighbouring module with the strongest, or its own if that is stronger; 0 if it is in no module.
extern AIMODULE *FarNPC_GetTargetAIModuleForGlobalHunt(STRATEGYBLOCK *sbPtr);
// Picks the AI module a far creature should go to while wandering: of the neighbouring modules it may enter (and other than exception), the one lying most in the direction it faces; 0 if there is none.
extern AIMODULE *FarNPC_GetTargetAIModuleForWander(STRATEGYBLOCK *sbPtr, AIMODULE *exception, int alien);
// Picks the AI module a far creature should go to while retreating: the neighbouring module with the weakest smell of the player, 0 if it is in no module.
extern AIMODULE *FarNPC_GetTargetAIModuleForRetreat(STRATEGYBLOCK *sbPtr);
// Picks the AI module a far marine should go to when it responds to a call: the neighbouring module with the strongest marine smell; 0 if there is none.
extern AIMODULE *FarNPC_GetTargetAIModuleForMarineRespond(STRATEGYBLOCK *sbPtr);
// Turns a far creature round by between a quarter and a half of a turn, at random, when it can go no further, so that it picks another way next time.
extern void FarNpc_FlipAround(STRATEGYBLOCK *sbPtr);

/* this define to help stop aliens coagulating in the environment */
#define MAX_GENERATORNPCSPERMODULE	5
#define MAX_VISIBLEGENERATORNPCS	8 //12

// How many NPCs may be near at once. That limit is for what one player can see, so a game that plays the same as single player with several players gets it once for each.
int NearNpcLimit(void);

#endif
