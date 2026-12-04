#include "detaillevels.h"
#include "logString.h"   // the test switch's line (SetDetailLevelsFromMenu)
#include <string>

DETAIL_LEVELS LocalDetailLevels;
MENU_DETAIL_LEVEL_OPTIONS MenuDetailLevelOptions;

extern int GlobalLevelOfDetail_Hierarchical;

// The options menu's detail settings as the game starts them (SetToDefaultDetailLevels) and at their lowest (SetToMinimalDetailLevels), in
// MENU_DETAIL_LEVEL_OPTIONS's order: decals, light coronas, marks on characters, explosions shaped by the walls, character detail, particle
// detail. Added 2026-12-03 for the AvP port (they were written out in the two functions below).
static const MENU_DETAIL_LEVEL_OPTIONS kDefaultDetailMenu = { 3, 1, 1, 1, 3, 1 };
static const MENU_DETAIL_LEVEL_OPTIONS kMinimalDetailMenu = { 0, 0, 0, 0, 0, 0 };


extern void SetToDefaultDetailLevels(void)
{
	MenuDetailLevelOptions = kDefaultDetailMenu;
	SetDetailLevelsFromMenu();
}

extern void SetToMinimalDetailLevels(void)
{
	MenuDetailLevelOptions = kMinimalDetailMenu;
	SetDetailLevelsFromMenu();
}


// What a menu's settings mean: the detail levels the game reads, and the model detail the drawing reads. 1999's SetDetailLevelsFromMenu,
// unchanged, made a function of the menu it reads and the two things it fills, so the game's own detail (GameDetailLevels, below) can be
// worked out from the starting setting without touching this machine's. Modified 2026-12-03 for the AvP port.
static void DetailLevelsFromMenu(const MENU_DETAIL_LEVEL_OPTIONS &menu, DETAIL_LEVELS *levels, int *hierarchical)
{
	switch (menu.DecalNumber)
	{
		default:
		case 0:
		{
			levels->MaximumAllowedNumberOfDecals = 16;
			break;
		}
		case 1:
		{
			levels->MaximumAllowedNumberOfDecals = 128;
			break;
		}
		case 2:
		{
			levels->MaximumAllowedNumberOfDecals = 512;
			break;
		}
		case 3:
		{
			levels->MaximumAllowedNumberOfDecals = 1024;
			break;
		}
	}

	levels->DrawLightCoronas = menu.LightCoronas;
	levels->DrawHierarchicalDecals = menu.DecalsOnCharacters;
	levels->ExplosionsDeformToEnvironment = menu.DeformableExplosions;
	
	switch (menu.CharacterComplexity)
	{
		default:
		case 0:
		{
			*hierarchical = 65536*128;
			break;
		}
		case 1:
		{
			*hierarchical = 65536*4;
			break;
		}
		case 2:
		{
			*hierarchical = 65536*2;
			break;
		}
		case 3:
		{
			*hierarchical = 65536;
			break;
		}
	}
	
	switch (menu.ParticleComplexity)
	{
		default:
		case 0:
		{
			levels->BloodCollidesWithEnvironment=0;
			levels->AlienEnergyViewThreshold = 300;
			levels->NumberOfSmokeParticlesFromLargeExplosion=5;
			levels->NumberOfSmokeParticlesFromSmallExplosion=2;
			levels->GhostFlameThrowerCollisions=0;
			break;
		}
		case 1:
		{
			levels->BloodCollidesWithEnvironment=1;
			levels->AlienEnergyViewThreshold = 0;
			levels->NumberOfSmokeParticlesFromLargeExplosion=10;
			levels->NumberOfSmokeParticlesFromSmallExplosion=5;
			levels->GhostFlameThrowerCollisions=1;
			break;
		}
	}
}

// Fills this machine's detail from the options menu, as 1999 did. With -renderdetailminimal (a test's switch, render_seam.h) the game's
// effects then take the lowest setting instead, as a player on a weak machine would set them, so one PC can play the game two machines
// with different settings would; the drawing's model detail stays as asked. Modified 2026-12-03 for the AvP port.
extern void SetDetailLevelsFromMenu(void)
{
	extern bool RenderSeam_DetailMinimal;

	DetailLevelsFromMenu(MenuDetailLevelOptions, &LocalDetailLevels, &GlobalLevelOfDetail_Hierarchical);

	if (RenderSeam_DetailMinimal)
	{
		int drawingDetail = 0;

		DetailLevelsFromMenu(kMinimalDetailMenu, &LocalDetailLevels, &drawingDetail);
		LogString("render seam: this copy's effects take the lowest detail setting (-renderdetailminimal)");
	}
}

// The game's own detail (detaillevels.h): this machine's, unless -renderfixeddetail asks for the starting setting on every machine. Its
// control, -renderfixeddetailwrong=F: from frame F, this machine's again. The starting setting is worked out once, the first time it's
// asked for. Added 2026-12-03 for the AvP port.
const DETAIL_LEVELS &GameDetailLevels(void)
{
	extern bool RenderSeam_FixedDetail;
	extern int RenderSeam_FixedDetailWrongFrom;
	extern int GlobalFrameCounter;
	static DETAIL_LEVELS startingLevels;
	static bool workedOut = false;

	if (!RenderSeam_FixedDetail || (RenderSeam_FixedDetailWrongFrom > 0 && GlobalFrameCounter >= RenderSeam_FixedDetailWrongFrom))
	{
		return LocalDetailLevels;
	}

	if (!workedOut)
	{
		int drawingDetail = 0;

		DetailLevelsFromMenu(kDefaultDetailMenu, &startingLevels, &drawingDetail);
		workedOut = true;
	}

	return startingLevels;
}
