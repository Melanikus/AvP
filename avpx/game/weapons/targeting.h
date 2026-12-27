#ifndef _targeting_h_
#define _targeting_h_

/* KJL 16:20:20 19/05/98 - targeting externs */

// Defined in targeting.cpp: where to aim at an object that is near: its chest when it has one, or else the middle of its shape.
extern void GetTargetingPointOfObject(DISPLAYBLOCK *objectPtr, VECTORCH *targetPtr);
// Defined in targeting.cpp: where to aim at an object that may be far: the same as for a near one when it has a display block, or else its position a little lower.
extern void GetTargetingPointOfObject_Far(STRATEGYBLOCK *sbPtr, VECTORCH *targetPtr);
// Defined in targeting.cpp: works out what the player's gun is pointing at: the direction of the muzzle, then the first thing along it, its distance and the section of its model, kept in PlayersTarget.
extern void CalculatePlayersTarget(TEMPLATE_WEAPON_DATA *twPtr, PLAYER_WEAPON_DATA *weaponPtr);
// Defined in targeting.cpp: where the smart gun aims at a target, as a place in view space.
void SmartTarget_GetCofM(DISPLAYBLOCK *target,VECTORCH *viewSpaceOutput);

#endif
