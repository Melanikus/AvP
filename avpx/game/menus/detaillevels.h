#ifndef _detaillevels_h_
#define _detaillevels_h_ 1
// The detail the game draws with: how many decals, the alien's energy view, the smoke of explosions, and which effects are on.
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

extern DETAIL_LEVELS LocalDetailLevels;   // Defined in detaillevels.cpp: the detail the game draws with
// The detail page's choices, as a profile keeps them: each a slider's place.
typedef struct
{
	int DecalNumber;
	int LightCoronas;
	int DecalsOnCharacters;
	int DeformableExplosions;
	int CharacterComplexity;
	int ParticleComplexity;

} MENU_DETAIL_LEVEL_OPTIONS;

extern MENU_DETAIL_LEVEL_OPTIONS MenuDetailLevelOptions;   // Defined in detaillevels.cpp: the detail page's choices


extern void SetToDefaultDetailLevels(void);   // the default detail: everything on
extern void SetToMinimalDetailLevels(void);   // the least detail: everything off or at its lowest

extern void SetDetailLevelsFromMenu(void);   // puts the detail page's choices into use

#endif
