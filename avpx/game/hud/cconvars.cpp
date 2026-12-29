/* KJL 11:10:15 28/01/98 - 

	This file contains game-specific console variables
	
 */
#include "3dc.h"
#include "inline.h"
#include "module.h"
#include "strategy_def.h"
#include "gamedef.h"
#include "davehook.h"
#include "r2base.h"
#include "gadget.h"
#include "daemon.h"
#include "reentrant_queue.h"
#include "player.h"
#include "bh_types.h"
#include "console_variable.hpp"
#include "console_command.hpp"
#include "equipment.h"
#include "inline.h"
#include "module.h"
#include "strategy_def.h"
#include "weapons.h"
#include "bh_queen.h"
#include "bh_generator.h"
#include "dxlog.h"
#include "menus.h"
#include "pheromone.h"
#include "showcmds.h"
#include "pfarlocs.h"

#define UseLocalAssert TRUE
#include "ourasert.h"

#include "game_statistics.h"
#include "env_info.h"
#include "user_profile.h"

// Defined in hmodel.cpp: not 0 when models are drawn simplified (as shells); a console command switches it.
extern int Simplify_HModel_Rendering;

// Defined in player.cpp: how fast the predator's field charge fills by itself, a second's worth (halved on the harder difficulties).
extern int TrickleCharge;
// Defined in player.cpp: how much field charge the predator's cloak uses up each second.
extern int CloakDrain;
// Defined in player.cpp: the field charge the predator must have more than to switch the cloak on.
extern int CloakThreshold;
// Defined in player.cpp: the field charge it costs the predator to switch the cloak on.
extern int CloakPowerOnDrain;
// Defined in hmodel.cpp: how much gore a hit makes, in fixed point; 0 is none.
extern int GlobalGoreRate;
// Defined in weapons.cpp: the field charge one shot of the predator's pistol costs.
extern int PredPistol_ShotCost;
// Defined in bh_weapon.cpp: what the predator pistol bolt's push is multiplied by to give its speed, in fixed point.
extern int PredPistolBoltSpeed;
// Defined in bh_weapon.cpp: the gravity that pulls on a predator pistol bolt.
extern int PredPistolBoltGravity;
// Defined in weapons.cpp: the charge the plasma caster is brought up to at once, from the predator's field charge, when it is fired with less.
extern int Caster_Jumpstart;
// Defined in weapons.cpp: a number for how long the plasma caster takes to charge.
extern int Caster_Chargetime;
// Defined in weapons.cpp: how fast the plasma caster charges by itself while its charge is below Caster_TrickleLevel; 0 is not at all.
extern int Caster_TrickleRate;
// Defined in weapons.cpp: the charge below which the plasma caster charges by itself.
extern int Caster_TrickleLevel;
// Defined in weapons.cpp: how much field charge one unit of the plasma caster's charge costs.
extern int Caster_ChargeRatio;
// Defined in weapons.cpp: the plasma caster's charge that kills a creature the computer plays.
extern int Caster_NPCKill;
// Defined in weapons.cpp: the plasma caster's charge that kills a player.
extern int Caster_PCKill;
// Defined in bh_weapon.cpp: the radius of a plasma caster blast at full charge; a smaller charge makes a smaller one.
extern int Caster_BlastRadius;
// Defined in weapons.cpp: the least charge the plasma caster counts, 0 as built.
extern int Caster_MinCharge;
// Defined in inventory.cpp: the field charge it costs to call the disc back.
extern int RecallDisc_Charge;
// Recall_Disc: Defined in inventory.cpp: calls the predator's thrown disc back, when the predator has none in hand.
extern void Recall_Disc(void);

// Defined in bh_marine.cpp: how good the marines' aim is.
extern int Marine_Skill;
// Defined in bh_marine.cpp: the falling speed above which landing hurts a marine badly.
extern int Marine_Terminal_Velocity;

// Defined in player.cpp: not 0 when text about the predator is shown.
extern int ShowPredoStats;
// Defined in bh_marine.cpp: not 0 when the marines' shared state is shown.
extern int ShowSquadState;
// Defined in bh_marine.cpp: not 0 when the drawn marines' state is shown.
extern int ShowNearSquad;
// Defined in bh_generator.cpp: not 0 when the state of the alien hive is shown.
extern int ShowHiveState;
// Defined in bh_xeno.cpp: not 0 when text about the xenoborg is shown.
extern int ShowXenoStats;
// Defined in bh_generator.cpp: not 0 when how much slack the creatures' movement has is shown.
extern int ShowSlack;
// ActivateHive: Defined in bh_generator.cpp: starts the alien hive with the limits the level's hive data gives.
extern void ActivateHive(void);
// DeActivateHive: Defined in bh_generator.cpp: stops the alien hive.
extern void DeActivateHive(void);
// ForceAGenerator_Shell: Defined in bh_generator.cpp: says on the screen that a generator is being forced, and makes one make a creature now.
extern void ForceAGenerator_Shell(void);
// StrikeTime: Defined in weapons.cpp: sets how long the predator's wrist blade strike takes, to the time given; below 1 says the present time on the screen.
extern void StrikeTime(int time);
// AlienStrikeTime: Defined in weapons.cpp: sets the speed factor of the alien's claw attack, to the time given (below 1 changes nothing).
extern void AlienStrikeTime(int time);
// CastSentrygun: Defined in bh_agun.cpp: makes a sentry gun in front of the player.
extern void CastSentrygun(void);
// CastDummy: Defined in bh_dummy.cpp: makes a dummy in front of the player.
extern void CastDummy(void);
// StartPlayerTaunt: Defined in pmove.cpp: makes the player taunt.
extern void StartPlayerTaunt(void);
// Console_ZoneAlert: Defined in bh_marine.cpp: raises a level 3 alarm for the marines in the module with the number given.
extern void Console_ZoneAlert(int input);
// ZapSlack: Defined in bh_generator.cpp: clears the counts of how much slack the creatures' movement has.
extern void ZapSlack(void);
/* Queen commands */
extern int Queen_Charge_Rate;
// Defined in bh_queen.cpp: how long one step of the queen takes.
extern int Queen_Step_Time;
// Defined in bh_queen.cpp: how fast the queen moves in a step.
extern int Queen_Step_Speed;
// Defined in bh_queen.cpp: a switch for the queen's steps that nothing in that file reads.
extern int Queen_Step_Mode;
// Defined in bh_queen.cpp: how fast the queen turns, a quarter of the usual turn rate.
extern int Queen_Turn_Rate;
// QComm_Stop: Defined in bh_queen.cpp: the in-game console command that makes the queen stand still.
extern void QComm_Stop(void);
// QComm_StepForward: Defined in bh_queen.cpp: the in-game console command that makes the queen step forward.
extern void QComm_StepForward(void);
// QComm_StepBack: Defined in bh_queen.cpp: the in-game console command that makes the queen step back.
extern void QComm_StepBack(void);
// QComm_TurnLeft: Defined in bh_queen.cpp: the in-game console command that makes the queen turn left.
extern void QComm_TurnLeft(void);
// QComm_TurnRight: Defined in bh_queen.cpp: the in-game console command that makes the queen turn right.
extern void QComm_TurnRight(void);
// QComm_Heel: Defined in bh_queen.cpp: the in-game console command that makes the queen come to where the player is.
extern void QComm_Heel(void);
// QComm_Taunt: Defined in bh_queen.cpp: the in-game console command that makes the queen taunt.
extern void QComm_Taunt(void);
// QComm_Hiss: Defined in bh_queen.cpp: the in-game console command that makes the queen hiss.
extern void QComm_Hiss(void);
// QComm_LeftSwipe: Defined in bh_queen.cpp: the in-game console command that makes the queen swipe with her left hand.
extern void QComm_LeftSwipe(void);
// QComm_RightSwipe: Defined in bh_queen.cpp: the in-game console command that makes the queen swipe with her right hand.
extern void QComm_RightSwipe(void);
// QComm_Route: Defined in bh_queen.cpp: the in-game console command that makes the queen go round her route.
extern void QComm_Route(void);
// QComm_Charge: Defined in bh_queen.cpp: the in-game console command that makes the queen charge at where the player is.
extern void QComm_Charge(void);
/* Tail calibration */
extern int tail_xcal;
// Defined in weapons.cpp: the alien tail's calibration number for how far down it is drawn.
extern int tail_ycal;
/* Molotov Callibration! */
extern int mx,my,mz;

// Defined in bh_xeno.cpp: a number added to the right arm's pan angle when the xenoborg aims.
extern int RATweak;

// Defined in weapons.cpp: the table of the weapons' fixed data, one row for each weapon.
extern TEMPLATE_WEAPON_DATA	TemplateWeapon[MAX_NO_OF_WEAPON_TEMPLATES];
// NewOnScreenMessage: Defined in hud.cpp: shows the text messagePtr on the screen for ON_SCREEN_MESSAGE_LIFETIME, in place of any message still showing.
extern void NewOnScreenMessage(char *messagePtr);

// Defined in view.cpp: the level's ambient light, added to every polygon's.
extern int GlobalAmbience;
// The ambient light that Toggle_Ambience swaps with GlobalAmbience: the other one of the two.
int Old_GlobalAmbience=ONE_FIXED;

// Not 0 when the adjacency of the modules is shown; a console command toggles it.
int ShowAdj=0;

// The room the console commands write their screen messages in.
char ccv_tempstring[128];

// Toggle_Ambience: Swaps the level's ambient light with the one kept aside (Old_GlobalAmbience), so that one command switches between them.
void Toggle_Ambience(void) {

	int buffer;

	buffer=GlobalAmbience;
	GlobalAmbience=Old_GlobalAmbience;
	Old_GlobalAmbience=buffer;	

}

// ActivateAllGenerators: Switches on every creature generator in the level.
void ActivateAllGenerators(void) {
	int a;
	STRATEGYBLOCK *candidate;

	for (a=0; a<NumActiveStBlocks; a++) {
		candidate=ActiveStBlockList[a];
		if (candidate->I_SBtype==I_BehaviourGenerator) {
			GENERATOR_BLOCK *genBlock;

			genBlock=(GENERATOR_BLOCK *)candidate->SBdataptr;
			genBlock->Active=1;
		}
	}
}

// KillAllInanimates: Destroys every inanimate object in the active list.
void KillAllInanimates(void) {
	int a;
	STRATEGYBLOCK *candidate;

	for (a=0; a<NumActiveStBlocks; a++) {
		candidate=ActiveStBlockList[a];
		if (candidate->I_SBtype==I_BehaviourInanimateObject) {
			candidate->SBflags.please_destroy_me=1;
		}
	}
}

// KillAllMarines: Kills every marine in the active list.
void KillAllMarines(void) {
	int a;
	STRATEGYBLOCK *candidate;

	for (a=0; a<NumActiveStBlocks; a++) {
		candidate=ActiveStBlockList[a];
		if ((candidate->I_SBtype==I_BehaviourMarine)
		 ||(candidate->I_SBtype==I_BehaviourSeal)) {
			CauseDamageToObject(candidate,&console_nuke,ONE_FIXED,NULL);
		}
	}
}

// KillAllAliens: Kills every alien in the active list.
void KillAllAliens(void) {
	int a;
	STRATEGYBLOCK *candidate;

	for (a=0; a<NumActiveStBlocks; a++) {
		candidate=ActiveStBlockList[a];
		if (candidate->I_SBtype==I_BehaviourAlien) {
			CauseDamageToObject(candidate,&console_nuke,ONE_FIXED,NULL);
		}
	}
}

// KillAllPreds: Kills every predator in the active list.
void KillAllPreds(void) {
	int a;
	STRATEGYBLOCK *candidate;

	for (a=0; a<NumActiveStBlocks; a++) {
		candidate=ActiveStBlockList[a];
		if (candidate->I_SBtype==I_BehaviourPredator) {
			CauseDamageToObject(candidate,&console_nuke,ONE_FIXED,NULL);
		}
	}
}

// KillAllDummies: Removes every dummy from the level.
void KillAllDummies(void) {
	int a;
	STRATEGYBLOCK *candidate;

	for (a=0; a<NumActiveStBlocks; a++) {
		candidate=ActiveStBlockList[a];
		if (candidate->I_SBtype==I_BehaviourDummy) {
			DestroyAnyStrategyBlock(candidate);
		}
	}
}

// ToggleShapeRender: Switches the simplified drawing of models on and off.
void ToggleShapeRender(void) {
	Simplify_HModel_Rendering=(~Simplify_HModel_Rendering);
}

// Show_PredOStats: Switches the showing of text about the predator on and off.
void Show_PredOStats(void) {
	ShowPredoStats=(~ShowPredoStats);
}

// Show_XenoStats: Switches the showing of text about the xenoborg on and off.
void Show_XenoStats(void) {
	ShowXenoStats=(~ShowXenoStats);
}

// Show_SquadState: Switches the showing of the marines' shared state on and off.
void Show_SquadState(void) {
	ShowSquadState=(~ShowSquadState);
}

// Show_NearSquad: Switches the showing of the drawn marines' state on and off.
void Show_NearSquad(void) {
	ShowNearSquad=(~ShowNearSquad);
}

// Show_HiveState: Switches the showing of the alien hive's state on and off.
void Show_HiveState(void) {
	ShowHiveState=(~ShowHiveState);
}

// Show_Slack: Switches the showing of the creatures' movement slack on and off.
void Show_Slack(void) {
	ShowSlack=(~ShowSlack);
}

// Show_Adj: Switches the showing of the adjacency of the modules on and off.
void Show_Adj(void) {
	ShowAdj=(~ShowAdj);
}

// Toggle_Observer: Switches the observer mode on and off.
void Toggle_Observer(void) {
	Observer=(~Observer);
}

// ShowRecoilMaxXTilt: Says on the screen how far the weapon in hand tips up at most when it recoils.
void ShowRecoilMaxXTilt(void) {

	PLAYER_WEAPON_DATA *weaponPtr;
	TEMPLATE_WEAPON_DATA *twPtr;
	PLAYER_STATUS *playerStatusPtr= (PLAYER_STATUS *) (Player->ObStrategyBlock->SBdataptr);
    GLOBALASSERT(playerStatusPtr);
    weaponPtr = &(playerStatusPtr->WeaponSlot[playerStatusPtr->SelectedWeaponSlot]);
    twPtr = &TemplateWeapon[weaponPtr->WeaponIDNumber];
	
	sprintf(ccv_tempstring,"RECOILMAXXTILT = %d\n",twPtr->RecoilMaxXTilt);

	NewOnScreenMessage(&ccv_tempstring[0]);
}

// ShowRecoilMaxYTilt: Says on the screen how far the weapon in hand turns sideways at most when it recoils.
void ShowRecoilMaxYTilt(void) {

	PLAYER_WEAPON_DATA *weaponPtr;
	TEMPLATE_WEAPON_DATA *twPtr;
	PLAYER_STATUS *playerStatusPtr= (PLAYER_STATUS *) (Player->ObStrategyBlock->SBdataptr);
    GLOBALASSERT(playerStatusPtr);
    weaponPtr = &(playerStatusPtr->WeaponSlot[playerStatusPtr->SelectedWeaponSlot]);
    twPtr = &TemplateWeapon[weaponPtr->WeaponIDNumber];

	sprintf(ccv_tempstring,"RECOILMAXYTILT = %d\n",twPtr->RecoilMaxYTilt);

	NewOnScreenMessage(&ccv_tempstring[0]);
}

// ShowRecoilMaxZ: Says on the screen how far the weapon in hand kicks back at most when it recoils.
void ShowRecoilMaxZ(void) {

	PLAYER_WEAPON_DATA *weaponPtr;
	TEMPLATE_WEAPON_DATA *twPtr;
	PLAYER_STATUS *playerStatusPtr= (PLAYER_STATUS *) (Player->ObStrategyBlock->SBdataptr);
    GLOBALASSERT(playerStatusPtr);
    weaponPtr = &(playerStatusPtr->WeaponSlot[playerStatusPtr->SelectedWeaponSlot]);
    twPtr = &TemplateWeapon[weaponPtr->WeaponIDNumber];

	sprintf(ccv_tempstring,"RECOILMAXZ = %d\n",twPtr->RecoilMaxZ);

	NewOnScreenMessage(&ccv_tempstring[0]);
}

// ShowRecoilMaxRandomZ: Says on the screen how much random extra kick back the weapon in hand's recoil can have.
void ShowRecoilMaxRandomZ(void) {

	PLAYER_WEAPON_DATA *weaponPtr;
	TEMPLATE_WEAPON_DATA *twPtr;
	PLAYER_STATUS *playerStatusPtr= (PLAYER_STATUS *) (Player->ObStrategyBlock->SBdataptr);
    GLOBALASSERT(playerStatusPtr);
    weaponPtr = &(playerStatusPtr->WeaponSlot[playerStatusPtr->SelectedWeaponSlot]);
    twPtr = &TemplateWeapon[weaponPtr->WeaponIDNumber];

	sprintf(ccv_tempstring,"RECOILMAXRANDOMZ = %d\n",twPtr->RecoilMaxRandomZ);

	NewOnScreenMessage(&ccv_tempstring[0]);
}

// SetRecoilMaxXTilt: Sets how far the weapon in hand tips up at most when it recoils, and says it on the screen.
void SetRecoilMaxXTilt(int value) {

	PLAYER_WEAPON_DATA *weaponPtr;
	TEMPLATE_WEAPON_DATA *twPtr;
	PLAYER_STATUS *playerStatusPtr= (PLAYER_STATUS *) (Player->ObStrategyBlock->SBdataptr);
    GLOBALASSERT(playerStatusPtr);
    weaponPtr = &(playerStatusPtr->WeaponSlot[playerStatusPtr->SelectedWeaponSlot]);
    twPtr = &TemplateWeapon[weaponPtr->WeaponIDNumber];
	
	twPtr->RecoilMaxXTilt=value;

	sprintf(ccv_tempstring,"RECOILMAXXTILT = %d\n",twPtr->RecoilMaxXTilt);

	NewOnScreenMessage(&ccv_tempstring[0]);
}

// SetRecoilMaxYTilt: Sets how far the weapon in hand turns sideways at most when it recoils, and says it on the screen.
void SetRecoilMaxYTilt(int value) {

	PLAYER_WEAPON_DATA *weaponPtr;
	TEMPLATE_WEAPON_DATA *twPtr;
	PLAYER_STATUS *playerStatusPtr= (PLAYER_STATUS *) (Player->ObStrategyBlock->SBdataptr);
    GLOBALASSERT(playerStatusPtr);
    weaponPtr = &(playerStatusPtr->WeaponSlot[playerStatusPtr->SelectedWeaponSlot]);
    twPtr = &TemplateWeapon[weaponPtr->WeaponIDNumber];

	twPtr->RecoilMaxYTilt=value;

	sprintf(ccv_tempstring,"RECOILMAXYTILT = %d\n",twPtr->RecoilMaxYTilt);

	NewOnScreenMessage(&ccv_tempstring[0]);
}

// SetRecoilMaxZ: Sets how far the weapon in hand kicks back at most when it recoils, and says it on the screen.
void SetRecoilMaxZ(int value) {

	PLAYER_WEAPON_DATA *weaponPtr;
	TEMPLATE_WEAPON_DATA *twPtr;
	PLAYER_STATUS *playerStatusPtr= (PLAYER_STATUS *) (Player->ObStrategyBlock->SBdataptr);
    GLOBALASSERT(playerStatusPtr);
    weaponPtr = &(playerStatusPtr->WeaponSlot[playerStatusPtr->SelectedWeaponSlot]);
    twPtr = &TemplateWeapon[weaponPtr->WeaponIDNumber];

	twPtr->RecoilMaxZ=value;

	sprintf(ccv_tempstring,"RECOILMAXZ = %d\n",twPtr->RecoilMaxZ);

	NewOnScreenMessage(&ccv_tempstring[0]);
}

// SetRecoilMaxRandomZ: Sets how much random extra kick back the weapon in hand's recoil can have, and says it on the screen.
void SetRecoilMaxRandomZ(int value) {

	PLAYER_WEAPON_DATA *weaponPtr;
	TEMPLATE_WEAPON_DATA *twPtr;
	PLAYER_STATUS *playerStatusPtr= (PLAYER_STATUS *) (Player->ObStrategyBlock->SBdataptr);
    GLOBALASSERT(playerStatusPtr);
    weaponPtr = &(playerStatusPtr->WeaponSlot[playerStatusPtr->SelectedWeaponSlot]);
    twPtr = &TemplateWeapon[weaponPtr->WeaponIDNumber];

	twPtr->RecoilMaxRandomZ=value;

	sprintf(ccv_tempstring,"RECOILMAXRANDOMZ = %d\n",twPtr->RecoilMaxRandomZ);

	NewOnScreenMessage(&ccv_tempstring[0]);
}

// SetPredPistolRecoilTime: Sets how long the predator's pistol takes to recover from a shot; 0 says the present time on the screen.
void SetPredPistolRecoilTime(int value) {

	TEMPLATE_WEAPON_DATA *twPtr;
	int timeOutRate;

    twPtr = &TemplateWeapon[WEAPON_PRED_PISTOL];

	if (value==0) {
		int time;

		GLOBALASSERT(twPtr->TimeOutRateForState[WEAPONSTATE_RECOIL_PRIMARY]);
		time=DIV_FIXED(ONE_FIXED,twPtr->TimeOutRateForState[WEAPONSTATE_RECOIL_PRIMARY]);
		sprintf(ccv_tempstring,"PREDPISTOL_RECOILTIME = %d\n",time);

		NewOnScreenMessage(&ccv_tempstring[0]);
		return;
	}

	timeOutRate=DIV_FIXED(ONE_FIXED,value);

   	twPtr->TimeOutRateForState[WEAPONSTATE_RECOIL_PRIMARY]=timeOutRate;

}

// SetPredPistolMaxDamage: Sets the electrical damage of a predator pistol blast at this difficulty (up to 1000); below 0 says it on the screen.
void SetPredPistolMaxDamage(int value) {

	if (value<0) {
		sprintf(ccv_tempstring,"PREDPISTOL_BLASTDAMAGE = %d\n",TemplateAmmo[AMMO_PRED_PISTOL].MaxDamage[AvP.Difficulty].Electrical);

		NewOnScreenMessage(&ccv_tempstring[0]);
		return;
	}

	if (value>1000) return;

	TemplateAmmo[AMMO_PRED_PISTOL].MaxDamage[AvP.Difficulty].Electrical=value;

}

// SetPredPistolBlastRange: Sets the range of a predator pistol blast (up to 65536); below 0 says it on the screen.
void SetPredPistolBlastRange(int value) {

	if (value<0) {
		sprintf(ccv_tempstring,"PREDPISTOL_BLASTRANGE = %d\n",TemplateAmmo[AMMO_PRED_PISTOL].MaxRange);

		NewOnScreenMessage(&ccv_tempstring[0]);
		return;
	}

	if (value>65536) return;

	TemplateAmmo[AMMO_PRED_PISTOL].MaxRange=value;

}

// SetPredPistolStrikeDamage: Sets the electrical damage of a predator pistol strike at this difficulty (up to 1000); below 0 says it on the screen.
void SetPredPistolStrikeDamage(int value) {

	if (value<0) {
		sprintf(ccv_tempstring,"PREDPISTOL_STRIKEDAMAGE = %d\n",TemplateAmmo[AMMO_PREDPISTOL_STRIKE].MaxDamage[AvP.Difficulty].Electrical);

		NewOnScreenMessage(&ccv_tempstring[0]);
		return;
	}

	if (value>1000) return;

	TemplateAmmo[AMMO_PREDPISTOL_STRIKE].MaxDamage[AvP.Difficulty].Electrical=value;

}

// PredPistol_FullAuto: Makes the predator's pistol fire again and again while the button is held.
void PredPistol_FullAuto(void) {

	TEMPLATE_WEAPON_DATA *twPtr;

    twPtr = &TemplateWeapon[WEAPON_PRED_PISTOL];

   	twPtr->PrimaryIsAutomatic=1;

}

// PredPistol_SemiAuto: Makes the predator's pistol fire once for each press of the button.
void PredPistol_SemiAuto(void) {

	TEMPLATE_WEAPON_DATA *twPtr;

    twPtr = &TemplateWeapon[WEAPON_PRED_PISTOL];

   	twPtr->PrimaryIsAutomatic=0;

}

// SetPlayerStartingHealth: Sets the starting health of the player's species at this difficulty (up to 1000), and the player's health to it at once; 0 or below says the present number on the screen.
void SetPlayerStartingHealth(int value) {

	NPC_DATA *NpcData = NULL;
	PLAYER_STATUS *playerStatusPtr= (PLAYER_STATUS *) (Player->ObStrategyBlock->SBdataptr);
	
	switch (AvP.PlayerType)
	{
		case I_Marine:
			switch (AvP.Difficulty) {
				case I_Easy:
					NpcData=GetThisNpcData(I_PC_Marine_Easy);
					break;
				default:
				case I_Medium:
					NpcData=GetThisNpcData(I_PC_Marine_Medium);
					break;
				case I_Hard:
					NpcData=GetThisNpcData(I_PC_Marine_Hard);
					break;
				case I_Impossible:
					NpcData=GetThisNpcData(I_PC_Marine_Impossible);
					break;
			}
			break;
		case I_Alien:
			switch (AvP.Difficulty) {
				case I_Easy:
					NpcData=GetThisNpcData(I_PC_Alien_Easy);
					break;
				default:
				case I_Medium:
					NpcData=GetThisNpcData(I_PC_Alien_Medium);
					break;
				case I_Hard:
					NpcData=GetThisNpcData(I_PC_Alien_Hard);
					break;
				case I_Impossible:
					NpcData=GetThisNpcData(I_PC_Alien_Impossible);
					break;
			}
			break;
		default:
			LOCALASSERT(0);
	}
	GLOBALASSERT(NpcData);

	if (value<=0) {
		sprintf(ccv_tempstring,"PLAYER STARTING HEALTH = %d\n",NpcData->StartingStats.Health);

		NewOnScreenMessage(&ccv_tempstring[0]);
		return;
	}

	if (value>1000) return;

	NpcData->StartingStats.Health=value;

	Player->ObStrategyBlock->SBDamageBlock.Health=NpcData->StartingStats.Health<<ONE_FIXED_SHIFT;
	playerStatusPtr->Health=Player->ObStrategyBlock->SBDamageBlock.Health;

}

// SetPlayerStartingArmour: Sets the starting armour of the player's species at this difficulty (up to 1000), and the player's armour to it at once; 0 or below says the present number on the screen.
void SetPlayerStartingArmour(int value) {

	NPC_DATA *NpcData = NULL;
	PLAYER_STATUS *playerStatusPtr= (PLAYER_STATUS *) (Player->ObStrategyBlock->SBdataptr);
	
	switch (AvP.PlayerType)
	{
		case I_Marine:
			switch (AvP.Difficulty) {
				case I_Easy:
					NpcData=GetThisNpcData(I_PC_Marine_Easy);
					break;
				default:
				case I_Medium:
					NpcData=GetThisNpcData(I_PC_Marine_Medium);
					break;
				case I_Hard:
					NpcData=GetThisNpcData(I_PC_Marine_Hard);
					break;
				case I_Impossible:
					NpcData=GetThisNpcData(I_PC_Marine_Impossible);
					break;
			}
			break;
		case I_Alien:
			switch (AvP.Difficulty) {
				case I_Easy:
					NpcData=GetThisNpcData(I_PC_Alien_Easy);
					break;
				default:
				case I_Medium:
					NpcData=GetThisNpcData(I_PC_Alien_Medium);
					break;
				case I_Hard:
					NpcData=GetThisNpcData(I_PC_Alien_Hard);
					break;
				case I_Impossible:
					NpcData=GetThisNpcData(I_PC_Alien_Impossible);
					break;
			}
			break;
		default:
			LOCALASSERT(0);
	}
	GLOBALASSERT(NpcData);

	if (value<=0) {
		sprintf(ccv_tempstring,"PLAYER STARTING ARMOUR = %d\n",NpcData->StartingStats.Armour);

		NewOnScreenMessage(&ccv_tempstring[0]);
		return;
	}

	if (value>1000) return;

	NpcData->StartingStats.Armour=value;

	Player->ObStrategyBlock->SBDamageBlock.Armour=NpcData->StartingStats.Armour<<ONE_FIXED_SHIFT;
	playerStatusPtr->Armour=Player->ObStrategyBlock->SBDamageBlock.Armour;

}

// ResetPersonalBests: Puts the player's personal best results for every difficulty and level back to the default.
void ResetPersonalBests(void) 
{
	int a,b;

	for (a=0; a<I_MaxDifficulties; a++) {
		for (b=0; b<AVP_ENVIRONMENT_END_OF_LIST; b++) {
			UserProfilePtr->PersonalBests[a][b]=DefaultLevelGameStats;
		}
	}
}

// CreateMoreGameSpecificConsoleVariables: Makes the console variables of the tuning numbers in this file (the tail and the molotov calibration, the xenoborg's arm, the gore rate, the marines' skill and falling limit and the like), in a build that has the console's debugging commands. game.cpp calls it when a game starts, after DAVEHOOK_Init.
void CreateMoreGameSpecificConsoleVariables(void)
{
	#if CONSOLE_DEBUGGING_COMMANDS_ACTIVATED
	/* Calibrate Tail Hack */

	ConsoleVariable :: MakeSimpleConsoleVariable_Int
	(
		tail_xcal, // int& Value_ToUse,
		"TAIL-XCAL", // ProjChar* pProjCh_ToUse,
		"CLASSIFIED", // ProjChar* pProjCh_Description_ToUse
		0, // int MinVal_New,
		1000  // int MaxVal_New
	);
	ConsoleVariable :: MakeSimpleConsoleVariable_Int
	(
		tail_ycal, // int& Value_ToUse,
		"TAIL-YCAL", // ProjChar* pProjCh_ToUse,
		"CLASSIFIED", // ProjChar* pProjCh_Description_ToUse
		0, // int MinVal_New,
		1000  // int MaxVal_New
	);

	#if 0
	ConsoleVariable :: MakeSimpleConsoleVariable_Int
	(
		RATweak, // int& Value_ToUse,
		"RATWEAK", // ProjChar* pProjCh_ToUse,
		"CLASSIFIED", // ProjChar* pProjCh_Description_ToUse
		-512, // int MinVal_New,
		512  // int MaxVal_New
	);
	#endif

	ConsoleVariable :: MakeSimpleConsoleVariable_Int
	(
		GlobalGoreRate, // int& Value_ToUse,
		"GLOBALGORERATE", // ProjChar* pProjCh_ToUse,
		"(TAKES VALUES 0 -> 65536, LESS IS MORE: 0 = DISABLED)", // ProjChar* pProjCh_Description_ToUse
		0, // int MinVal_New,
		65536  // int MaxVal_New
	);

	ConsoleVariable :: MakeSimpleConsoleVariable_Int
	(
		Marine_Skill, // int& Value_ToUse,
		"MARINE-SKILL", // ProjChar* pProjCh_ToUse,
		"(NPC SKILL, 65536 WILL RARELY MISS)", // ProjChar* pProjCh_Description_ToUse
		0, // int MinVal_New,
		131072  // int MaxVal_New
	);

	ConsoleVariable :: MakeSimpleConsoleVariable_Int
	(
		Marine_Terminal_Velocity, // int& Value_ToUse,
		"MARINE-TERMINAL-VELOCITY", // ProjChar* pProjCh_ToUse,
		"(SPEED WHICH KILLS A FALLING MARINE)", // ProjChar* pProjCh_Description_ToUse
		0, // int MinVal_New,
		131072  // int MaxVal_New
	);

	/* Cloaking */

	ConsoleVariable :: MakeSimpleConsoleVariable_Int
	(
		TrickleCharge, // int& Value_ToUse,
		"TRICKLECHARGE", // ProjChar* pProjCh_ToUse,
		"(PRED TRICKLE CHARGE RATE)", // ProjChar* pProjCh_Description_ToUse
		-131072, // int MinVal_New,
		131072  // int MaxVal_New
	);

	ConsoleVariable :: MakeSimpleConsoleVariable_Int
	(
		CloakDrain, // int& Value_ToUse,
		"CLOAKDRAIN", // ProjChar* pProjCh_ToUse,
		"(PRED CLOAK DRAIN RATE)", // ProjChar* pProjCh_Description_ToUse
		-131072, // int MinVal_New,
		131072  // int MaxVal_New
	);

	ConsoleVariable :: MakeSimpleConsoleVariable_Int
	(
		CloakThreshold, // int& Value_ToUse,
		"CLOAKTHRESHOLD", // ProjChar* pProjCh_ToUse,
		"(CANNOT CLOAK WITHOUT THIS MUCH ENERGY)", // ProjChar* pProjCh_Description_ToUse
		0, // int MinVal_New,
		PLAYERCLOAK_MAXENERGY  // int MaxVal_New
	);

	ConsoleVariable :: MakeSimpleConsoleVariable_Int
	(
		CloakPowerOnDrain, // int& Value_ToUse,
		"CLOAKPOWERONDRAIN", // ProjChar* pProjCh_ToUse,
		"(CLOAKING USES THIS MUCH POWER)", // ProjChar* pProjCh_Description_ToUse
		0, // int MinVal_New,
		PLAYERCLOAK_MAXENERGY  // int MaxVal_New
	);

	/* Pred Pistol */

	ConsoleVariable :: MakeSimpleConsoleVariable_Int
	(
		PredPistol_ShotCost, // int& Value_ToUse,
		"PREDPISTOL_SHOTCOST", // ProjChar* pProjCh_ToUse,
		"(ONE SHOT USES THIS MUCH POWER)", // ProjChar* pProjCh_Description_ToUse
		0, // int MinVal_New,
		PLAYERCLOAK_MAXENERGY  // int MaxVal_New
	);

	ConsoleVariable :: MakeSimpleConsoleVariable_Int
	(
		PredPistolBoltSpeed, // int& Value_ToUse,
		"PREDPISTOL_BOLTSPEED", // ProjChar* pProjCh_ToUse,
		"(SPEED OF BOLT)", // ProjChar* pProjCh_Description_ToUse
		0, // int MinVal_New,
		262144  // int MaxVal_New
	);

	ConsoleVariable :: MakeSimpleConsoleVariable_Int
	(
		PredPistolBoltGravity, // int& Value_ToUse,
		"PREDPISTOL_BOLTGRAVITY", // ProjChar* pProjCh_ToUse,
		"(GGRAVITY APPLIED TO BOLT)", // ProjChar* pProjCh_Description_ToUse
		-131072, // int MinVal_New,
		131072  // int MaxVal_New
	);

	ConsoleCommand :: Make
	(
		"RESET_PERSONAL_BESTS",
		"RESETS PERSONAL BESTS STRUCTURES",
		ResetPersonalBests
	);

	ConsoleCommand :: Make
	(
		"PREDPISTOL_BLASTRANGE",
		"ALTERS PRED PISTOL EXPLOSIVE RANGE",
		SetPredPistolBlastRange
	);

	ConsoleCommand :: Make
	(
		"PREDPISTOL_BLASTDAMAGE",
		"ALTERS PRED PISTOL EXPLOSIVE DAMAGE",
		SetPredPistolMaxDamage
	);

	ConsoleCommand :: Make
	(
		"PREDPISTOL_STRIKEDAMAGE",
		"ALTERS PRED PISTOL DIRECT DAMAGE",
		SetPredPistolStrikeDamage
	);

	ConsoleCommand :: Make
	(
		"PREDPISTOL_RECOILTIME",
		"ALTERS PRED PISTOL RECOIL TIME",
		SetPredPistolRecoilTime
	);

	ConsoleCommand :: Make
	(
		"PREDPISTOL_FULLAUTO",
		"MAKES PRED PISTOL FULLY AUTOMATIC",
		PredPistol_FullAuto
	);

	ConsoleCommand :: Make
	(
		"PREDPISTOL_SEMIAUTO",
		"MAKES PRED PISTOL SEMI AUTOMATIC",
		PredPistol_SemiAuto
	);

	/* Plasmacaster */

	ConsoleVariable :: MakeSimpleConsoleVariable_Int
	(
		Caster_Jumpstart, // int& Value_ToUse,
		"CASTER_JUMPSTART", // ProjChar* pProjCh_ToUse,
		"(INSTANT CHARGE WHEN FIRED)", // ProjChar* pProjCh_Description_ToUse
		0, // int MinVal_New,
		65536  // int MaxVal_New
	);

	ConsoleVariable :: MakeSimpleConsoleVariable_Int
	(
		Caster_Chargetime, // int& Value_ToUse,
		"CASTER_CHARGETIME", // ProjChar* pProjCh_ToUse,
		"(TIME TO CHARGE UP WITH FIRE)", // ProjChar* pProjCh_Description_ToUse
		0, // int MinVal_New,
		(65536*60)  // int MaxVal_New
	);

	ConsoleVariable :: MakeSimpleConsoleVariable_Int
	(
		Caster_TrickleRate, // int& Value_ToUse,
		"CASTER_TRICKLERATE", // ProjChar* pProjCh_ToUse,
		"(ONE FIXED PER SECOND)", // ProjChar* pProjCh_Description_ToUse
		0, // int MinVal_New,
		65536  // int MaxVal_New
	);

	ConsoleVariable :: MakeSimpleConsoleVariable_Int
	(
		Caster_TrickleLevel, // int& Value_ToUse,
		"CASTER_TRICKLELEVEL", // ProjChar* pProjCh_ToUse,
		"(TRICKLES TO THIS LEVEL)", // ProjChar* pProjCh_Description_ToUse
		0, // int MinVal_New,
		65536  // int MaxVal_New
	);

	ConsoleVariable :: MakeSimpleConsoleVariable_Int
	(
		Caster_ChargeRatio, // int& Value_ToUse,
		"CASTER_CHARGERATIO", // ProjChar* pProjCh_ToUse,
		"(FIELD CHARGE FOR A FULL SHOT)", // ProjChar* pProjCh_Description_ToUse
		0, // int MinVal_New,
		(65536*30)  // int MaxVal_New
	);

	ConsoleVariable :: MakeSimpleConsoleVariable_Int
	(
		Caster_NPCKill, // int& Value_ToUse,
		"CASTER_NPCKILL", // ProjChar* pProjCh_ToUse,
		"(CASTER CHARGE TO KILL AN NPC)", // ProjChar* pProjCh_Description_ToUse
		0, // int MinVal_New,
		65536  // int MaxVal_New
	);

	ConsoleVariable :: MakeSimpleConsoleVariable_Int
	(
		Caster_PCKill, // int& Value_ToUse,
		"CASTER_PCKILL", // ProjChar* pProjCh_ToUse,
		"(CASTER CHARGE TO KILL A PC)", // ProjChar* pProjCh_Description_ToUse
		0, // int MinVal_New,
		65536  // int MaxVal_New
	);

	ConsoleVariable :: MakeSimpleConsoleVariable_Int
	(
		Caster_BlastRadius, // int& Value_ToUse,
		"CASTER_BLASTRADIUS", // ProjChar* pProjCh_ToUse,
		"(BLAST RADIUS OF A FULL BOLT)", // ProjChar* pProjCh_Description_ToUse
		0, // int MinVal_New,
		65536  // int MaxVal_New
	);

	ConsoleVariable :: MakeSimpleConsoleVariable_Int
	(
		Caster_MinCharge, // int& Value_ToUse,
		"CASTER_MINCHARGE", // ProjChar* pProjCh_ToUse,
		"(MINIMUM CASTER CHARGE TO FIRE)", // ProjChar* pProjCh_Description_ToUse
		0, // int MinVal_New,
		65536  // int MaxVal_New
	);

	/* Disc */

	ConsoleVariable :: MakeSimpleConsoleVariable_Int
	(
		RecallDisc_Charge, // int& Value_ToUse,
		"RECALL_DISC_CHARGE", // ProjChar* pProjCh_ToUse,
		"(COST TO RECALL A DISC)", // ProjChar* pProjCh_Description_ToUse
		0, // int MinVal_New,
		PLAYERCLOAK_MAXENERGY  // int MaxVal_New
	);

	ConsoleCommand :: Make
	(
		"RECALL_DISC",
		"RECALLS A STUCK DISC",
		Recall_Disc
	);

	/* Player Stats */

	ConsoleCommand :: Make
	(
		"PLAYER_STARTING_HEALTH",
		"CHANGES CURRENT PLAYER STARTING HEALTH",
		SetPlayerStartingHealth
	);

	ConsoleCommand :: Make
	(
		"PLAYER_STARTING_ARMOUR",
		"CHANGES CURRENT PLAYER STARTING ARMOUR",
		SetPlayerStartingArmour
	);

	/* Debugging */
	#if 1
	ConsoleCommand :: Make
	(
		"TOGGLE_SHAPERENDER",
		"SWITCHES ALL HIERARCHY SECTIONS FOR SHELLS",
		ToggleShapeRender
	);
	#endif
	/* TEMPORARY */
	ConsoleCommand :: Make
	(
		"STRIKETIME",
		"ALTERS WRISTBLADE STRIKE TIME",
		StrikeTime
	);

	ConsoleCommand :: Make
	(
		"ALIEN-STRIKETIME",
		"ALTERS ALIEN CLAW STRIKE TIME",
		AlienStrikeTime
	);

	ConsoleCommand :: Make
	(
		"SHOWPREDOSTATS",
		"TOGGLES PREDATOR ENERGY PRINT",
		Show_PredOStats
	);

	ConsoleCommand :: Make
	(
		"SHOWXENOSTATS",
		"TOGGLES XENOBORG BEHAVIOUR PRINT",
		Show_XenoStats
	);


	ConsoleCommand :: Make
	(
		"SHOWSQUADSTATE",
		"TOGGLES MARINE SQUAD STATUS PRINT",
		Show_SquadState
	);

	ConsoleCommand :: Make
	(
		"SHOWNEARSQUAD",
		"TOGGLES NEAR MARINE STATUS PRINT",
		Show_NearSquad
	);

	ConsoleCommand :: Make
	(
		"SHOWHIVESTATE",
		"TOGGLES HIVE STATUS PRINT",
		Show_HiveState
	);
	#if 0
	ConsoleCommand :: Make
	(
		"TOGGLEAMBIENCE",
		"TOGGLES THE AMBIENT LIGHT",
		Toggle_Ambience
	);
	#endif
	ConsoleCommand :: Make
	(
		"SHOWSLACK",
		"TOGGLES SLACK STATUS PRINT",
		Show_Slack
	);

	ConsoleCommand :: Make
	(
		"SHOWADJACENCIES",
		"TOGGLES ADJACENCY STATUS PRINT",
		Show_Adj
	);

	ConsoleCommand :: Make
	(
		"ZAPSLACK",
		"ZEROES SLACK COUNTERS",
		ZapSlack
	);

	ConsoleCommand :: Make
	(
		"ZONEALERT",
		"TRIGGERS A MARINE ALERT",
		Console_ZoneAlert
	);
	/* TEMPORARY */

	ConsoleCommand :: Make
	(
		"TAUNT",
		"STARTS TAUNT SEQUENCE",
		StartPlayerTaunt
	);

	ConsoleCommand :: Make
	(
		"ACTIVATE-HIVE",
		"ACTIVATES ALIEN/NPC HIVE",
		ActivateHive
	);

	ConsoleCommand :: Make
	(
		"DEACTIVATE-HIVE",
		"DEACTIVATES ALIEN/NPC HIVE",
		DeActivateHive
	);

	ConsoleCommand :: Make
	(
		"FORCEGEN",
		"FORCES GENERATION OF AN NPC - SOMEWHERE",
		ForceAGenerator_Shell
	);

	ConsoleCommand :: Make
	(
		"DUMMY",
		"CREATES PLAYER DUMMY.",
		CastDummy
	);

	#if 0
	ConsoleCommand :: Make
	(
		"SENTRYGUN",
		"DROPS A SENTRY GUN",
		CastSentrygun
	);
	#endif
	ConsoleCommand :: Make
	(
		"ACTIVATE_GENERATORS",
		"ACTIVATES ALL GENERATORS.",
		ActivateAllGenerators
	);

	ConsoleCommand :: Make
	(
		"NUKEINANIMATES",
		"DESTROYS ALL INANIMATE OBJECTS.",
		KillAllInanimates
	);

	ConsoleCommand :: Make
	(
		"NUKEMARINES",
		"KILLS ALL MARINES.",
		KillAllMarines
	);

	ConsoleCommand :: Make
	(
		"NUKEALIENS",
		"KILLS ALL ALIENS.",
		KillAllAliens
	);

	ConsoleCommand :: Make
	(
		"NUKEPREDS",
		"KILLS ALL PREDATORS.",
		KillAllPreds
	);

	ConsoleCommand :: Make
	(
		"NUKEDUMMIES",
		"KILLS ALL PLAYER DUMMIES.",
		KillAllDummies
	);

	ConsoleCommand :: Make
	(
		"OBSERVER",
		"TOGGLES OBSERVER MODE.",
		Toggle_Observer
	);

	ConsoleCommand :: Make
	(
		"SHOWRECOILMAXXTILT",
		"SHOWS THAT VALUE.",
		ShowRecoilMaxXTilt
	);

	ConsoleCommand :: Make
	(
		"SHOWRECOILMAXYTILT",
		"SHOWS THAT VALUE.",
		ShowRecoilMaxYTilt
	);

	ConsoleCommand :: Make
	(
		"SHOWRECOILMAXZ",
		"SHOWS THAT VALUE.",
		ShowRecoilMaxZ
	);

	ConsoleCommand :: Make
	(
		"SHOWRECOILMAXRANDOMZ",
		"SHOWS THAT VALUE.",
		ShowRecoilMaxRandomZ
	);

	ConsoleCommand :: Make
	(
		"SETRECOILMAXXTILT",
		"SETS THAT VALUE.",
		SetRecoilMaxXTilt
	);

	ConsoleCommand :: Make
	(
		"SETRECOILMAXYTILT",
		"SETS THAT VALUE.",
		SetRecoilMaxYTilt
	);

	ConsoleCommand :: Make
	(
		"SETRECOILMAXZ",
		"SETS THAT VALUE.",
		SetRecoilMaxZ
	);

	ConsoleCommand :: Make
	(
		"SETRECOILMAXRANDOMZ",
		"SETS THAT VALUE.",
		SetRecoilMaxRandomZ
	);
	
	#if 0
	ConsoleVariable :: MakeSimpleConsoleVariable_Int
	(
		mx,
		"MX",
		"MOLOTOV X IMPULSE",
		-ONE_FIXED,
		ONE_FIXED
	);

	ConsoleVariable :: MakeSimpleConsoleVariable_Int
	(
		my,
		"MY",
		"MOLOTOV Y IMPULSE",
		-ONE_FIXED,
		ONE_FIXED
	);

	ConsoleVariable :: MakeSimpleConsoleVariable_Int
	(
		mz,
		"MZ",
		"MOLOTOV Z IMPULSE",
		-ONE_FIXED,
		ONE_FIXED
	);
	#endif

	#if 0
	/* Queen commands */

	ConsoleVariable :: MakeSimpleConsoleVariable_Int
	(
		Queen_Step_Time,
		"QSTEP-TIME",
		"QUEEN STEP FORWARD TIME",
		0,
		(ONE_FIXED<<8)
	);

	ConsoleVariable :: MakeSimpleConsoleVariable_Int
	(
		Queen_Charge_Rate,
		"QCHARGE_RATE",
		"QUEEN CHARGE PACE",
		0,
		(ONE_FIXED<<8)
	);

	ConsoleVariable :: MakeSimpleConsoleVariable_Int
	(
		Queen_Step_Speed,
		"QSTEP-SPEED",
		"QUEEN STEP FORWARD SPEED",
		0,
		(ONE_FIXED)
	);

	ConsoleVariable :: MakeSimpleConsoleVariable_Int
	(
		Queen_Step_Mode,
		"QSTEP-MODE",
		"QUEEN STEP FORWARD MODE",
		0,
		1
	);

	ConsoleVariable :: MakeSimpleConsoleVariable_Int
	(
		Queen_Turn_Rate,
		"QTURN-RATE",
		"QUEEN TURN RATE",
		0,
		65536
	);

	ConsoleCommand :: Make
	(
		"QCOMM-STOP",
		"STOPS SLAVE QUEEN.",
		QComm_Stop
	);

	ConsoleCommand :: Make
	(
		"QCOMM-SF",
		"ORDERS SLAVE QUEEN ONE STEP FORWARD.",
		QComm_StepForward
	);

	ConsoleCommand :: Make
	(
		"QCOMM-SB",
		"ORDERS SLAVE QUEEN ONE STEP Back.",
		QComm_StepBack
	);

	ConsoleCommand :: Make
	(
		"QCOMM-TL",
		"ORDERS SLAVE QUEEN TO TURN LEFT.",
		QComm_TurnLeft
	);

	ConsoleCommand :: Make
	(
		"QCOMM-TR",
		"ORDERS SLAVE QUEEN TO TURN RIGHT.",
		QComm_TurnRight
	);

	ConsoleCommand :: Make
	(
		"QCOMM-HEEL",
		"ORDERS SLAVE QUEEN TO COME TO PLAYER.",
		QComm_Heel
	);

	ConsoleCommand :: Make
	(
		"QCOMM-TAUNT",
		"ORDERS SLAVE QUEEN TO TAUNT.",
		QComm_Taunt
	);
	
	ConsoleCommand :: Make
	(
		"QCOMM-HISS",
		"ORDERS SLAVE QUEEN TO HISS.",
		QComm_Hiss
	);

	ConsoleCommand :: Make
	(
		"QCOMM-LS",
		"ORDERS SLAVE QUEEN TO SWIPE (LEFT).",
		QComm_LeftSwipe
	);

	ConsoleCommand :: Make
	(
		"QCOMM-RS",
		"ORDERS SLAVE QUEEN TO SWIPE (Right).",
		QComm_RightSwipe
	);

	ConsoleCommand :: Make
	(
		"QCOMM-ROUTE",
		"ORDERS SLAVE QUEEN TO FOLLOW THE PROGRAMMED ROUTE.",
		QComm_Route
	);

	ConsoleCommand :: Make
	(
		"QCOMM-CHARGE",
		"ORDERS SLAVE QUEEN TO CHARGE.",
		QComm_Charge
	);
	#endif

	#endif
}



