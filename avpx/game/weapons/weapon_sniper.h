// What the game's tables need to know about the sniper rifle. Include equipment.h first. Written 2026-11-06
// for the AvP port.

#pragma once

// Its own states. See weapon_sniper.cpp for what happens in each, and weapon_sniper_sums.h for how they follow each other.
enum
{
	kSniperState_Bolt = WEAPONSTATE_OWN_1,
	kSniperState_ScopeRising = WEAPONSTATE_OWN_2,
	kSniperState_ScopeLowering = WEAPONSTATE_OWN_3,
	kSniperState_WaitingForTrigger = WEAPONSTATE_OWN_4,
	kSniperState_ZoomingIn = WEAPONSTATE_OWN_5,
	kSniperState_ZoomingBack = WEAPONSTATE_OWN_6,
	kSniperState_ZoomingOut = WEAPONSTATE_OWN_7
};

// Fires the rifle: plays the shot's sound, counts the player as having made a noise, adds the head sound if aimed at a head, and then fires as any gun that fires one shot at a time.
int FireSniperRifle(PLAYER_WEAPON_DATA *weaponPtr);

// The state after a shot: at its start, plays the model's firing move again from the beginning.
void Sniper_Recoil(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// The state of reloading: plays the model's loading move.
void Sniper_Reload(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// The state of bringing the rifle up: plays the model's move for coming in.
void Sniper_SwapIn(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// The state of putting the rifle away: plays the model's move for going out.
void Sniper_SwapOut(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// The state of working the bolt: plays the move, and when it reaches its mark, the spent case flies out if there is one.
void Sniper_Bolt(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// The state of the scope coming up: plays the model's move for it.
void Sniper_ScopeRising(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// The state of the scope coming down: plays the model's move for it.
void Sniper_ScopeLowering(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);

// What the sniper rifle gives the common weapon code: its start, its every-frame part, its state-began, may-leave and state-ended parts, how the gun and the scope are drawn, its state and its size for a save and the check of a saved copy. Its spares are single rounds.
extern const WEAPON_HOOKS Sniper_Hooks;
