// What the game's tables need to know about the M79. Include equipment.h first. Written 2026-11-06 for the AvP port.

#pragma once

#include "m79.h"

// Its own state. See weapon_m79.cpp for what happens in it.
enum
{
	kM79State_ChangeKind = WEAPONSTATE_OWN_1
};

// Fires the gun: makes a grenade of the chosen kind and sends it faster than the game's other grenades, empties the gun, counts the shot for the statistics and shows the spent shape. Gives 1.
int FireM79(PLAYER_WEAPON_DATA *weaponPtr);

// Starts the gun's own part afresh when it is brought up, or after a save is loaded: no change is waiting, the key counts as held, and the model shows a full or a spent grenade.
void M79_WhenBroughtUp(PLAYER_WEAPON_DATA *weaponPtr);

// The idle state of the gun: the model fidgets the way the pulse rifle's does.
void M79_Idle(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// The state after a shot: at its start, plays the model's firing move.
void M79_Recoil(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// The state of loading a grenade: at its start, plays the long loading move, and shows the new grenade when the model marks the moment.
void M79_Reload(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// The state of bringing the gun up: at its start, plays the model's move for coming in.
void M79_SwapIn(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// The state of putting the gun away: at its start, plays the model's move for going out.
void M79_SwapOut(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// The state of changing kind: a full reload if the gun was empty, and otherwise a shorter move that only swaps the grenade.
void M79_ChangingKind(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);

// The player has walked over ammunition for the M79. It gives 1 if the player took it.
int M79_TakeAmmo(enum AMMO_ID ammo, PLAYER_WEAPON_DATA *weaponPtr);

// For GIVEALLWEAPONS: plenty of every kind.
void M79_FillEveryKind(PLAYER_WEAPON_DATA *weaponPtr);

// Sets how many spares the player has of each kind, as a class starts with.
void M79_SetEveryKind(PLAYER_WEAPON_DATA *weaponPtr, int spares);

// What the M79 gives the common weapon code: its start, its every-frame part, its end-of-state part, its own numbers and their size for a save, the check of a saved set and the list drawn on the screen. The parts it does not use are left empty.
extern const WEAPON_HOOKS M79_Hooks;
