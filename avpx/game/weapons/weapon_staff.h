// What the game's tables need to know about the Predator's staff. Include equipment.h first. Written 2026-11-06 for the AvP port.

#pragma once

// A press of secondary fire asks the gun whether it can start: the staff always can. The throw itself comes later, at
// the moment the model marks in its move.
int PredStaff_StartThrow(PLAYER_WEAPON_DATA *weaponPtr);

// The idle state of the staff: the Predator stands with it, and now and then, by chance, does something with the hands. The model has no running move.
void PredStaff_Idle(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// The state of a swing: plays the jab or the second swing, picked by chance, and when the move reaches its mark, harms what is in front by the staff's damage and range.
void PredStaff_Swing(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// The state of throwing: plays the throwing move, and when it reaches its mark with a staff to throw, lets the staff go from the hands.
void PredStaff_Throw(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// The state of bringing the staff up: at its start, plays the model's move for coming in.
void PredStaff_SwapIn(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);
// The state of putting the staff away: at its start, glides the model into its move for going out.
void PredStaff_SwapOut(void *playerStatus, PLAYER_WEAPON_DATA *weaponPtr);

// The staff the player has thrown, each frame of its life
void ThrownStaffBehaviour(STRATEGYBLOCK *sbPtr);
