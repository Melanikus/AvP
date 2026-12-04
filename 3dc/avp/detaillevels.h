#ifndef _detaillevels_h_
#define _detaillevels_h_ 1
typedef struct
{
	unsigned int MaximumAllowedNumberOfDecals;
	unsigned int AlienEnergyViewThreshold;
	unsigned int NumberOfSmokeParticlesFromLargeExplosion;
	unsigned int NumberOfSmokeParticlesFromSmallExplosion;

	unsigned int BloodCollidesWithEnvironment :1;
	unsigned int DrawLightCoronas :1;
	unsigned int DrawHierarchicalDecals :1;
	unsigned int ExplosionsDeformToEnvironment :1;
	unsigned int GhostFlameThrowerCollisions :1;

} DETAIL_LEVELS;

extern DETAIL_LEVELS LocalDetailLevels;
typedef struct
{
	int DecalNumber;
	int LightCoronas;
	int DecalsOnCharacters;
	int DeformableExplosions;
	int CharacterComplexity;
	int ParticleComplexity;

} MENU_DETAIL_LEVEL_OPTIONS;

extern MENU_DETAIL_LEVEL_OPTIONS MenuDetailLevelOptions;


extern void SetToDefaultDetailLevels(void);
extern void SetToMinimalDetailLevels(void);

extern void SetDetailLevelsFromMenu(void);

// THE GAME'S OWN DETAIL. The detail settings are a player's choice for his own machine, but some of them change the game itself, not only
// the picture: how many marks (decals) the game keeps, which it checks before it adds one; whether a hit on a character leaves a mark
// on him, which draws a random number; how much smoke an explosion makes; whether blood hits the level; whether another player's
// flamethrower flame collides here; and how small a burning part can be and still make fire. All of those are the game's particles and
// numbers, so two machines with different settings would play differently. The game asks for them here. Normally that is this
// machine's own setting (LocalDetailLevels), as in 1999. With the render seam's -renderfixeddetail (render_seam.h) it is the setting the
// game starts with (SetToDefaultDetailLevels) on every machine. What is only drawn (light coronas, explosions shaped by the walls, the
// model detail, the alien's energy view) still follows the machine.
// Added 2026-12-03 for the AvP port.
const DETAIL_LEVELS &GameDetailLevels(void);

#endif
