// What the game's tables need to know about the shotgun. Include equipment.h first. Written 2026-11-06 for the AvP port.

#pragma once

#include "shotgun.h"

// The sub-sequence of the HUD model that opens or closes the stock, if the file has one. M5's has none, and the number is the one M5's code asks for.
enum
{
	kShotgunStockMove = 10
};

// Its own states. See weapon_shotgun.cpp for what happens in each.
enum
{
	kShotgunState_Lift = WEAPONSTATE_OWN_1,
	kShotgunState_LoadShell = WEAPONSTATE_OWN_2,
	kShotgunState_Lower = WEAPONSTATE_OWN_3,
	kShotgunState_Pump = WEAPONSTATE_OWN_4,
	kShotgunState_StockOpening = WEAPONSTATE_OWN_5,
	kShotgunState_ZoomIn = WEAPONSTATE_OWN_6,
	kShotgunState_ZoomOut = WEAPONSTATE_OWN_7,
	kShotgunState_StockClosing = WEAPONSTATE_OWN_8,
	kShotgunState_ZoomOutToLoad = WEAPONSTATE_OWN_9,
	kShotgunState_ZoomInAfterLoad = WEAPONSTATE_OWN_10,
	kShotgunState_ZoomOutToPutAway = WEAPONSTATE_OWN_11,
	kShotgunState_ClosingToPutAway = WEAPONSTATE_OWN_12
};

// Fires one shot: every pellet is turned a little away from where the gun points and looks for what it hits, each pellet doing its own damage. The shot counts once for the statistics, as a hit if any pellet found a creature. Gives 1.
int FireShotgun(PLAYER_WEAPON_DATA *weaponPtr);
// Runs when the gun is brought up, and after a saved game loads with it in the player's hands: sets the view's zoom to match the stock.
void Shotgun_WhenBroughtUp(PLAYER_WEAPON_DATA *weaponPtr);

// The idle state of the gun: the model fidgets the way the pulse rifle's does.
void Shotgun_Idle(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// The state after a shot: at its start, plays the model's firing move again from the beginning, and when the move reaches its mark, the spent shell flies out.
void Shotgun_Recoil(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// The state of bringing the gun up: plays the model's move for coming in.
void Shotgun_SwapIn(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// The state of putting the gun away: plays the model's move for going out.
void Shotgun_SwapOut(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// The state of lifting the gun to load it: plays the move of the right hand going out.
void Shotgun_Lift(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// The state of putting one shell in: plays the loading move, which repeats.
void Shotgun_LoadShell(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// The state of lowering the gun after loading: plays the move of the left hand going out.
void Shotgun_Lower(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// The state of working the pump after loading an empty gun: plays the pumping move.
void Shotgun_Pump(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// The state of the stock moving: plays the model's move for it, if the model file has one.
void Shotgun_StockMoves(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);

// What the shotgun gives the common weapon code: its start, its every-frame part, its state-began and state-ended parts, its own numbers and their size for a save and the check of a saved set. Its spares are single rounds.
extern const WEAPON_HOOKS Shotgun_Hooks;
