// Modified 2026-11-08 for the AvP port:
//   UpdateWeaponShape's declaration goes with it
/*KJL***********************************************************************
* WEAPONS.H                                                                *
* 			- this file contains prototypes for the functions in weapons.c *
* 			which can be called	externally.                                *
***********************************************************************KJL*/
#ifndef _weapons_h_
	#define _weapons_h_ 1

/*KJL****************************************************************************************
* 										D E F I N E S 										*
****************************************************************************************KJL*/

// The places a hit can land on a body, as the hit-location table names them: the centre, the front, the back, the top, the base, the left, the right and the four corners.
typedef enum HitAreaMatrix {
	HAM_Centre = 0,
	HAM_Front,
	HAM_Back,
	HAM_Top,
	HAM_Base,
	HAM_Left,
	HAM_Right,
	HAM_TopLeft,
	HAM_TopRight,
	HAM_BaseLeft,
	HAM_BaseRight,
	HAM_end,
} HITAREAMATRIX;

/*KJL****************************************************************************************
*                                    P R O T O T Y P E S	                                *
****************************************************************************************KJL*/
extern void UpdateWeaponStateMachine(void);

// Defined in weapons.cpp: whether the two pistols are firing (including the single pistol's reflection), which the marine's model animation needs to know.
extern int AreTwoPistolsInTertiaryFire(void);

// Defined in weapons.cpp: damages every active object within maxRange of an explosion at centrePtr that can be seen from it, less the further it is (or the same for all when flat is set), and ignores the object that caused it.
extern void HandleEffectsOfExplosion(STRATEGYBLOCK *objectToIgnorePtr, VECTORCH *centrePtr, int maxRange, DAMAGE_PROFILE *maxDamage, int flat);
/*KJL*******************************************************************************
* centrePtr - is a pointer to the explosion's position vector in world space.      *
*                                                                                  *
* maxRange  - is the distance away from the explosion's centre an object has to be *
*             for no damage to be incurred.                                        *
*                                                                                  *
* maxDamage - is the damage an object would incur if it were zero distance away    *
*             from the explosion.                                                  *
*******************************************************************************KJL*/


// Defined in weapons.cpp: does nothing: its body is left out.
extern void FireAutoGun(STRATEGYBLOCK *sbPtr);
/*KJL********
* bang bang *
********KJL*/

// Defined in weapons.cpp: makes the orientation matrix of an object pointing in a normalised direction; for no direction, the matrix that turns nothing.
extern void MakeMatrixFromDirection(VECTORCH *directionPtr, MATRIXCH *matrixPtr);
/*KJL******************************************************************************
* directionPtr - is a pointer to a NORMALISED vector in world space (input)       *
* matrixPtr    - is a pointer to a matrix that will contain the function's output *
*                                                                                 *
*                                                                                 *
* The output matrix is the OrientMat an object would have if it were pointing in  * 
* in the given direction.                                                         *
******************************************************************************KJL*/

// Defined in weapons.cpp: sets up the player's gun's display block from the shape the weapon's row names; no shape name leaves it as it is, and a shape that is not loaded is logged.
extern void GrabWeaponShape(PLAYER_WEAPON_DATA *weaponPtr);
// Defined in weapons.cpp: what a bullet or other shot does where it hits: damages the object (or the part of its model) by the ammunition's damage, pushes it, and marks the wall with a bullet hole, sparks sometimes.
void HandleWeaponImpact(VECTORCH *positionPtr, STRATEGYBLOCK *sbPtr, enum AMMO_ID AmmoID, VECTORCH *directionPtr, int multiple, SECTION_DATA *this_section_data);
// Defined in weapons.cpp: what a thrown spear does where it hits: damages the object, may knock a part of a model off, and leaves a spear in the thing hit.
void HandleSpearImpact(VECTORCH *positionPtr, STRATEGYBLOCK *sbPtr, enum AMMO_ID AmmoID, VECTORCH *directionPtr, int multiple, SECTION_DATA *this_section_data);
// Defined in weapons.cpp: does nothing: its body is left out.
extern void GrabMuzzleFlashShape(TEMPLATE_WEAPON_DATA *twPtr);
// Defined in weapons.cpp: finds the front end of a gun's shape, where the muzzle is; a shape that is not there gives the shape's own centre.
extern void FindEndOfShape(VECTORCH* endPositionPtr, int shapeIndex);
// Defined in weapons.cpp: sets up a weapon slot's gun as it is when the gun is first held: its animation, its shape and its state.
extern void InitThisWeapon(PLAYER_WEAPON_DATA *pwPtr);

// Defined in weapons.cpp: does the damage to a thing that has no model of parts: to a network ghost it sends the damage on, a dummy takes none, and anything else loses health and armour.
extern void CauseDamageToObject(STRATEGYBLOCK *sbPtr, DAMAGE_PROFILE *damage, int multiple,VECTORCH *incoming);
// Defined in weapons.cpp: does the damage to one part of a thing's model: the damage goes by the part's own rules, and a part that is shot off may come back as a piece of debris.
extern DISPLAYBLOCK *CauseDamageToHModel(HMODELCONTROLLER *HMC_Ptr, STRATEGYBLOCK *sbPtr, DAMAGE_PROFILE *damage, int multiple, SECTION_DATA *this_section_data, VECTORCH *incoming, VECTORCH *position, int FromHost);
// Defined in weapons.cpp: the sum of a damage's impact, penetrative and cutting parts.
extern int TotalKineticDamage(DAMAGE_PROFILE *damage);
// Defined in weapons.cpp: turns a direction in the world into the direction in an object's own space, normalised; no direction at all for an object with no dynamics.
extern void GetDirectionOfAttack(STRATEGYBLOCK *sbPtr,VECTORCH *WorldVector,VECTORCH *Output);
// Defined in weapons.cpp: the staff's strike: finds what the staff's three sections are touching and damages it.
extern int Staff_Manager(DAMAGE_PROFILE *damage,SECTION_DATA *section1,SECTION_DATA *section2,SECTION_DATA *section3,
	STRATEGYBLOCK *wielder);

/* exported varibles */
extern DISPLAYBLOCK PlayersWeapon;
// Defined in weapons.cpp: the display block of the muzzle flash of the gun in the player's hands.
extern DISPLAYBLOCK PlayersWeaponMuzzleFlash;
// Defined in weapons.cpp: puts the player's gun in the world each frame, where the camera is, with the gun's rest place and recoil added.
extern void PositionPlayersWeapon(void);
// Defined in weapons.cpp: puts the muzzle flash at the gun's muzzle with a random size each frame, or at the model's own flash section when it has one.
extern void PositionPlayersWeaponMuzzleFlash(void);
// Defined in weapons.cpp: asks to change to the Predator's disc when the gun is next idle; nothing for a player who has no disc.
extern void AutoSwapToDisc(void);
// Defined in weapons.cpp: asks to change to the Predator's disc at once, whatever the gun is doing.
extern void AutoSwapToDisc_OutOfSequence(void);
// Defined in weapons.cpp: turns a piece of a model that was shot off into a spear that flies, when it is one.
void CreateSpearPossiblyWithFragment(DISPLAYBLOCK *dispPtr, VECTORCH *spearPositionPtr, VECTORCH *spearDirectionPtr);


// What the player's gun is pointing at: the place, its distance, the thing and the section of its model, if any.
struct Target
{
	VECTORCH Position;
	int Distance;
	DISPLAYBLOCK *DispPtr;
	SECTION_DATA *HModelSection;
};

// Defined in weapons.cpp: what the player's gun is pointing at now.
extern struct Target PlayersTarget;
// Defined in weapons.cpp: picks the part of a creature's model a hit lands on, from the hit-location table; none for a thing with no model or one that is far.
extern SECTION_DATA *HitLocationRoll(STRATEGYBLOCK *sbPtr, STRATEGYBLOCK *source);
// Defined in weapons.cpp: where the gun's muzzle is, from its shape's front end.
extern VECTORCH CentreOfMuzzleOffset;

#define FORCE_MINIGUN_STOP 1

#define SPEARS_PER_PICKUP	30
#define MAX_SPEARS			99

#endif
