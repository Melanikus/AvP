// What the game's tables need to know about the revolver. Include equipment.h first. Written 2026-11-06 for the AvP port.

#pragma once

#include "revolver.h"

// Its own states. See weapon_revolver.cpp for what happens in each.
enum
{
	kRevolverState_ThrowOut = WEAPONSTATE_OWN_1,
	kRevolverState_Open = WEAPONSTATE_OWN_2,
	kRevolverState_LoadRound = WEAPONSTATE_OWN_3,
	kRevolverState_Close = WEAPONSTATE_OWN_4,
	kRevolverState_ScopeStartsUp = WEAPONSTATE_OWN_5,
	kRevolverState_ScopeRises = WEAPONSTATE_OWN_6,
	kRevolverState_ScopeComesDown = WEAPONSTATE_OWN_7,
	kRevolverState_ScopeLastBitDown = WEAPONSTATE_OWN_8
};

// Fires the gun: a shot that hits a thing in the level, not a wall and not a creature, makes a loud crack where it lands, and then it fires as any gun that fires one shot at a time.
int FireRevolver(PLAYER_WEAPON_DATA *weaponPtr);

// Runs each time the gun's model is made, when the gun is brought up and when a game is loaded: keeps the round count to what a magazine holds, puts the scope away, finds the animation that turns the cylinder and makes the model show the chambers as they are.
void Revolver_ModelIsReady(PLAYER_WEAPON_DATA *weaponPtr);

// The idle state of the gun: puts the model back to the marine's kind of animation if the scope's moves changed it, and then it fidgets the way the pulse rifle's does.
void Revolver_Idle(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// The state after a shot: at its start, plays the model's firing move again from the beginning.
void Revolver_Recoil(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// The state of bringing the gun up: plays the model's move for coming in.
void Revolver_SwapIn(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// The state of putting the gun away: plays the model's move for going out.
void Revolver_SwapOut(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// The state of throwing out what is in the chambers: plays the move, and at the frame the model marks, the spent cases and live rounds fly out and the chambers are emptied.
void Revolver_ThrowOut(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// The state of opening the gun to load it: plays the move of the cylinder swinging out.
void Revolver_Open(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// The state of loading rounds: follows the hand's move by the state's clock, shows each round in its chamber as the hand gets there and the round in the hand until it goes in.
void Revolver_LoadRound(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// The state of closing the gun after loading: hides the round in the hand and plays the move of the cylinder swinging back in.
void Revolver_Close(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// The state of the scope starting to come up: plays the model's pulling-back move, which the gun borrows for it.
void Revolver_ScopeStartsUp(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// The last part of the scope coming down: plays the model's last move for it.
void Revolver_ScopeLastBitDown(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);

// What the revolver gives the common weapon code: its start, its every-frame part, its state-began and state-ended parts, how the gun and the scope are drawn, its own numbers and their size for a save and the check of a saved set. Its spares are single rounds.
extern const WEAPON_HOOKS Revolver_Hooks;
