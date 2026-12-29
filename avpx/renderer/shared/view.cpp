// AvP port by Barry Duncan.
// Modified 2026-11-14 for the AvP port:
//   a light whose range is 0 or less has no brightness over its range, and nothing is divided by it
// Modified 2026-11-03 for the AvP port:
//   angles from a save file are kept between 0 and 4095 before a sine or cosine lookup, and an object's light
//   list has room for every light;
//   Global_ShapePoints is declared as what it holds, a list of VECTORCH
// Modified 2026-11-05 for the AvP port:
//   says when the weapon goes without a flare's light, now that LIGHTING can keep lights in the game's own sum
//   in a Hudson run with a marine, the camera follows him
#include "3dc.h"
#include "inline.h"
#include "module.h"
#include "gamedef.h"
#include "strategy_def.h"
#include "hudson.h"
#include "dynblock.h"
#include "bh_types.h"
#include "view.h"
#include "io.h"
#include "kshape.h"
#include "pixel_lights.h"
#include "kzsort.h"
#include "frustum.h"
#include "vision.h"
#include "lighting.h"
#include "weapons.h"
#include "sfx.h"
/* character extents data so you know where the player's eyes are */
#include "extents.h"
#include "user_profile.h"
#include "tables.h"
#define UseLocalAssert TRUE
#include "ourasert.h"
#include "pheromone.h"
#include "vdb.h"
#include <assert.h>

/* KJL 13:59:05 04/19/97 - avpview.c
 *
 *	This is intended to be an AvP-specific streamlined version of view.c.
 */

// AllNewModuleHandler: marks which modules can be seen this frame (avpx/engine/world/module.cpp).
extern void AllNewModuleHandler(void);
// ScreenDescriptorBlock: the screen's size and middle, as the game reads them.
extern SCREENDESCRIPTORBLOCK ScreenDescriptorBlock;

// OnScreenBlockList: the objects to draw this frame, NumOnScreenBlocks of them (AVPGetInViewVolumeList).
DISPLAYBLOCK *OnScreenBlockList[maxdisplayblocks];
int NumOnScreenBlocks;   // how many of OnScreenBlockList are filled

// ActiveBlockList: every object in play, NumActiveBlocks of them.
extern DISPLAYBLOCK *ActiveBlockList[];
extern int NumActiveBlocks;   // how many of ActiveBlockList are filled

// MultiplayerObservedPlayer: the player a dead player is watching in a network game, or none.
extern NetID MultiplayerObservedPlayer;

#if SupportMorphing
// MorphDisplay: the morph of the shape being drawn now, if it has one.
MORPHDISPLAY MorphDisplay;
#endif

#if SupportModules
// Global_ModulePtr: the level's scenes, each with its list of modules; 0 before a level loads.
SCENEMODULE **Global_ModulePtr = 0;
// Global_MotherModule: the module that holds the others.
MODULE *Global_MotherModule;
// ModuleCurrVisArray, ModulePrevVisArray: which modules can be seen this frame and the last, one byte a module, ModuleArraySize of them.
char *ModuleCurrVisArray = 0;
char *ModulePrevVisArray = 0;   // which modules could be seen last frame
// ModuleTempArray: no code reads it now.
char *ModuleTempArray = 0;
// ModuleLocalVisArray: no code reads it now (avpx/engine/maths/plspecfn.cpp only names it).
char *ModuleLocalVisArray = 0;
// ModuleArraySize: how many modules the level has, and so how long each of those lists is.
int ModuleArraySize = 0;
#endif

/* KJL 11:12:10 06/06/97 - orientation */
MATRIXCH LToVMat;
// LToVMat_Euler: LToVMat's angles.
EULER LToVMat_Euler;
// WToLMat: from the world to the shape being drawn's own space.
MATRIXCH WToLMat = {1,};
// LocalView: the camera's place in that space.
VECTORCH LocalView;

/* KJL 11:16:37 06/06/97 - lights */
int NumLightSourcesForObject;
// room for every light that can reach an object: up to MaxLightsPerObject lights attached to objects (the first loop
// of LightSourcesInRangeOfObject stops there) plus every light element (at most MAX_NO_OF_LIGHTELEMENTS are active)
LIGHTBLOCK *LightSourcesForObject[MaxLightsPerObject + MAX_NO_OF_LIGHTELEMENTS];
// GlobalAmbience: the level's ambient light, added to every polygon's.
int GlobalAmbience;
// LightScale: what every light is multiplied by, 1 (ONE_FIXED) as built.
int LightScale = ONE_FIXED;
// DrawingAReflection: the mirror's reflection is being drawn now, so a light is placed on the mirror's far side.
int DrawingAReflection;

// The shape being drawn. These two are lists of VECTORCH, one entry for each point in the shape. The shape's own data
// keeps them as int **, so they are turned into what they really are once, where they are set, in kshape.cpp.
VECTORCH *Global_ShapePoints = 0;
// Global_ShapeItems: the shape being drawn's polygons.
int **Global_ShapeItems = 0;
// Global_ShapeNormals: its polygons' normals.
int *Global_ShapeNormals = 0;
// Global_ShapeVNormals: its corners' normals.
VECTORCH *Global_ShapeVNormals = 0;
// Global_ShapeTextures: its pictures.
int **Global_ShapeTextures = 0;
// Global_VDB_Ptr: the view being drawn (InitCameraValues makes it the first).
VIEWDESCRIPTORBLOCK *Global_VDB_Ptr = 0;
// Global_ODB_Ptr: the object being drawn now.
DISPLAYBLOCK *Global_ODB_Ptr = 0;
// Global_ShapeHeaderPtr: its shape.
SHAPEHEADER *Global_ShapeHeaderPtr = 0;
// Global_EID_Ptr: the shape's extra data for each polygon, if it has any.
EXTRAITEMDATA *Global_EID_Ptr = 0;
// Global_EID_IPtr: the same, read as numbers (a corner's packed light, kshape.cpp).
int *Global_EID_IPtr = 0;

// CameraZoomScale: how much the view is zoomed, 1 for none.
extern float CameraZoomScale;
// CameraZoomLevel: the zoom's step in avpx/game/hud/hud.cpp's ZoomLevels.
extern int CameraZoomLevel;
// AlienBiteAttackInProgress: the Alien's jaw bite is being shown (AlienBiteAttackHasHappened).
bool AlienBiteAttackInProgress = false;
// AlienTongueOffset: how far out the bite's tongue is.
extern int AlienTongueOffset;
// AlienTeethOffset: how far closed the bite's teeth are.
extern int AlienTeethOffset;
// deathFadeLevel: how far the screen has faded at the player's death.
extern int deathFadeLevel;
// LightElementStorage: the light elements (lights that are not an object's, such as a flash), NumActiveLightElements of them.
extern LIGHTELEMENT LightElementStorage[];
extern int NumActiveLightElements;   // how many light elements are in play
// NumberOfLandscapePolygons: the polygons of the level's shapes put on the lists to draw, added up (AVPGetInViewVolumeList); no code reads it now.
extern int NumberOfLandscapePolygons;
// LevelName: the level's file name, as CheckIfMirroringIsRequired reads it.
extern char LevelName[];
// LeanScale: how strongly the player's view leans (avpx/game/hud/gamevars.cpp sets it, 1 or 3 times ONE_FIXED).
int LeanScale;
// deathTargetOrientation: the way the dead player's view turns to.
EULER deathTargetOrientation = {0,0,0};

// CheckIfMirroringIsRequired: defined below.
void CheckIfMirroringIsRequired(void);
// ModifyHeadOrientation: defined below.
static void ModifyHeadOrientation(void);
// UpdateAllFMVTextures: the next frame of every film shown on a screen in the level.
void UpdateAllFMVTextures();
// D3D_DrawBackdrop: the sky behind the level (avpx/renderer/shared/d3d_render.cpp).
void D3D_DrawBackdrop(void);
int AVPViewVolumePlaneTest(CLIPPLANEBLOCK *cpb, DISPLAYBLOCK *dblockptr, int obr);   // (Modified 2026-12-15 for the AvP port: the last name was or, a word of C++ itself that gcc refuses)

#define TILT_THRESHOLD 128

#if defined(_MSC_VER)
#define stricmp		_stricmp
#endif

// UpdateRunTimeLights: each frame, every object's lights moved to where it is (and a burning object given its fire's light), then the
// light elements.
void UpdateRunTimeLights(void)
{
	int numberOfObjects = NumActiveBlocks;

	while (numberOfObjects--)
	{
		DISPLAYBLOCK *dispPtr = ActiveBlockList[numberOfObjects];

		if ((dispPtr->SpecialFXFlags & SFXFLAG_ONFIRE)
		  ||((dispPtr->ObStrategyBlock) && (dispPtr->ObStrategyBlock->SBDamageBlock.IsOnFire)))
			AddLightingEffectToObject(dispPtr,LFX_OBJECTONFIRE);

		UpdateObjectLights(dispPtr);
	}

	HandleLightElementSystem();
}

// ToyShadowsLightsByPixel: chosen lights are added per pixel this frame, not in the game's own sum.
extern int ToyShadowsLightsByPixel;
// ToyShadowsInMirror: the mirror's reflection is drawn with them too.
extern int ToyShadowsInMirror;
// gunLayer: the player's weapon is being drawn now.
extern bool gunLayer;
// ToyBlockIsFlare: whether an object is a flare (avpx/renderer/shared/d3d_render.cpp).
bool ToyBlockIsFlare(const DISPLAYBLOCK *block);
// ToyShadows_LightIsByPixel: whether a light is one of those added per pixel this frame.
bool ToyShadows_LightIsByPixel(const LIGHTBLOCK *light);
// ToyShadows_ChooseLights: chooses this frame's lights to add per pixel.
void ToyShadows_ChooseLights();

// Is this chosen light added per pixel on what's being drawn now, instead of here? The surface pictures come from the main list, so
// that's what has to leave the light out, or it would be lit twice. The player's weapon isn't in those pictures, and keeps its light. Nor
// is a reflection, which keeps it too. There are two kinds, and neither is in a picture. For a piece of the level or an object,
// DrawingAReflection is set, and the code below works out the light's place on the far side of the mirror. For a body part only
// ToyShadowsInMirror is set, and the game lights it from the light's real place, as it always has (kzsort.cpp).
static bool ToyLightIsAddedLater(const LIGHTBLOCK *light)
{
	return !gunLayer && !DrawingAReflection && !ToyShadowsInMirror && ToyShadows_LightIsByPixel(light);
}

// One live light for the table surfaceScene.vsh reads. It leaves out the same lights LightSourcesInRangeOfObject leaves out of a wall: one with no light in it, one
// that's added per pixel, and one of the level's own, which is already baked into a wall. The second line of numbers is the light's brightness and colour
// together, already taken down to what 1 means in the shader: the game multiplies these by 65536 twice over, and then divides by 256 and by 255.
static bool AddLightToWallTable(const LIGHTBLOCK *light, float *table, int place, int mostLights)
{
	if (place >= mostLights || !light->LightBright || !(light->RedScale || light->GreenScale || light->BlueScale))
	{
		return false;
	}

	if ((light->LightFlags & LFlag_PreLitSource) || ToyShadows_LightIsByPixel(light))
	{
		return false;
	}

	float const scale = (float)light->BrightnessOverRange / 65536.0f / 65536.0f / (256.0f * 255.0f);
	float *numbers = table + place * 8;

	numbers[0] = (float)light->LightWorld.vx;
	numbers[1] = (float)light->LightWorld.vy;
	numbers[2] = (float)light->LightWorld.vz;
	numbers[3] = (float)light->LightRange;
	numbers[4] = (float)light->RedScale * scale;
	numbers[5] = (float)light->GreenScale * scale;
	numbers[6] = (float)light->BlueScale * scale;
	numbers[7] = (light->LightFlags & LFlag_NoSpecular) ? 0.0f : 1.0f;

	return true;
}

// Fills the table, eight numbers for each light, and gives back how many there are. Past the limit the rest go without, and passedLimit says so. Light elements
// go first, because they're what the player's own actions make, like a muzzle flash, and they're the ones that would be missed.
int StaticScene_GatherLights(float *table, int mostLights, bool *passedLimit)
{
	int count = 0;
	int wanted = 0;

	for (int i = 0; i < NumActiveLightElements; i++)
	{
		LIGHTBLOCK const *light = &LightElementStorage[i].LightBlock;

		if (AddLightToWallTable(light, table, count, mostLights))
		{
			count++;
		}
		else if (count == mostLights)
		{
			wanted++;
		}
	}

	for (int i = 0; i < NumActiveBlocks; i++)
	{
		DISPLAYBLOCK const *block = ActiveBlockList[i];

		for (int j = 0; j < block->ObNumLights; j++)
		{
			if (AddLightToWallTable(block->ObLights[j], table, count, mostLights))
			{
				count++;
			}
			else if (count == mostLights)
			{
				wanted++;
			}
		}
	}

	*passedLimit = wanted > 0;
	return count;
}

// LightSourcesInRangeOfObject: the lights that can reach an object (its own, other objects' and the light elements), into
// LightSourcesForObject, never past its room; a light added per pixel is left out of the game's sum.
void LightSourcesInRangeOfObject(DISPLAYBLOCK *dptr)
{
	DISPLAYBLOCK **aptr;
	DISPLAYBLOCK *dptr2;
	LIGHTBLOCK *lptr;
	VECTORCH llocal;
	int i, j;

	aptr = ActiveBlockList;

	NumLightSourcesForObject = 0;
	PixelLights_ForgetLeftOut();

	/*

	Light Sources attached to other objects

	*/

	for(i = NumActiveBlocks; i!=0 && NumLightSourcesForObject < MaxLightsPerObject; i--)
	{
		dptr2 = *aptr++;

		// While lights are added per pixel, the weapon gets no flare light at all: the shadow pass doesn't draw it, and the game's flare is a
		// bright white, not the dim red chosen for it. Everything else goes on below. A chosen flare leaves there, like any light
		// added per pixel, and one that wasn't chosen stays, held to that dim red by ToyShadows_ChooseLights.
		if (ToyShadowsLightsByPixel && gunLayer && ToyBlockIsFlare(dptr2))
		{
			continue;
		}

		if (dptr2->ObNumLights)
		{
			for(j = 0; j < dptr2->ObNumLights && NumLightSourcesForObject < MaxLightsPerObject; j++)
			{
				lptr = dptr2->ObLights[j];

				if (!lptr->LightBright || !(lptr->RedScale||lptr->GreenScale||lptr->BlueScale))
				{
					 continue;
				}

				if ((CurrentVisionMode == VISION_MODE_IMAGEINTENSIFIER) && (lptr->LightFlags & LFlag_PreLitSource))
					 continue;
//				lptr->LightFlags |= LFlag_NoSpecular;

		   		if(!(dptr->ObFlags3 & ObFlag3_PreLit &&
					lptr->LightFlags & LFlag_PreLitSource))
				{
					{
						VECTORCH vertexToLight;
						int distanceToLight;

						if (DrawingAReflection)
						{
							vertexToLight.vx = (MirroringAxis - lptr->LightWorld.vx) - dptr->ObWorld.vx;
						}
						else
						{
							vertexToLight.vx = lptr->LightWorld.vx - dptr->ObWorld.vx;
						}
						vertexToLight.vy = lptr->LightWorld.vy - dptr->ObWorld.vy;
						vertexToLight.vz = lptr->LightWorld.vz - dptr->ObWorld.vz;

						distanceToLight = Approximate3dMagnitude(&vertexToLight);

						if (distanceToLight < (lptr->LightRange + dptr->ObRadius))
						{
							if (ToyLightIsAddedLater(lptr))
							{
								PixelLights_NoteLeftOut(lptr);
							}
							else
							{
								LightSourcesForObject[NumLightSourcesForObject] = lptr;
								NumLightSourcesForObject++;
							}

							/* Transform the light position to local space */
							llocal = vertexToLight;

							RotateAndCopyVector(&llocal, &lptr->LocalLP, &WToLMat);
						}
					}
				}
			}
		}
	}

	{
		int i = NumActiveLightElements;
		LIGHTELEMENT *lightElementPtr = LightElementStorage;
		// bounded by the size of LightSourcesForObject, which has room for every active light element after the
		// object lights, so no light in range is left out
		while (i-- && NumLightSourcesForObject < (int)(sizeof(LightSourcesForObject) / sizeof(LightSourcesForObject[0])))
		{
			LIGHTBLOCK *lptr = &(lightElementPtr->LightBlock);
			VECTORCH vertexToLight;
			int distanceToLight;

			vertexToLight.vx = lptr->LightWorld.vx - dptr->ObWorld.vx;
			vertexToLight.vy = lptr->LightWorld.vy - dptr->ObWorld.vy;
			vertexToLight.vz = lptr->LightWorld.vz - dptr->ObWorld.vz;

			distanceToLight = Approximate3dMagnitude(&vertexToLight);

			if (distanceToLight < (lptr->LightRange + dptr->ObRadius))
			{
				if (ToyLightIsAddedLater(lptr))
				{
					PixelLights_NoteLeftOut(lptr);
				}
				else
				{
					LightSourcesForObject[NumLightSourcesForObject] = lptr;
					NumLightSourcesForObject++;
				}

				/* Transform the light position to local space */
				llocal = vertexToLight;
				RotateAndCopyVector(&llocal, &lptr->LocalLP, &WToLMat);
			}

			lightElementPtr++;
		}
	}
}

// HeadOrientation: how the player's head is turned from the body's way (a dead player's falls).
EULER HeadOrientation = {0,0,0};

// ModifyHeadOrientation: turns the head: a dead player's view sinks toward deathTargetOrientation.
static void ModifyHeadOrientation(void)
{
	PLAYER_STATUS *playerStatusPtr;

	/* get the player status block ... */
	playerStatusPtr = (PLAYER_STATUS *) (Player->ObStrategyBlock->SBdataptr);
    GLOBALASSERT(playerStatusPtr);

    if (!playerStatusPtr->IsAlive && !MultiplayerObservedPlayer)
	{
		int decay = NormalFrameTime>>6;

		HeadOrientation.EulerX &= 4095;
	   	HeadOrientation.EulerX -= decay;
		if (HeadOrientation.EulerX < 3072)
			HeadOrientation.EulerX = 3072;
	}
	else
	{
		int decay = NormalFrameTime>>8;
		if (HeadOrientation.EulerX > 2048)
		{
			if (HeadOrientation.EulerX < 4096 - TILT_THRESHOLD)
				HeadOrientation.EulerX = 4096 - TILT_THRESHOLD;

		   	HeadOrientation.EulerX += decay;
			if (HeadOrientation.EulerX > 4095)
				HeadOrientation.EulerX =0;
		}
		else
		{
			if (HeadOrientation.EulerX > TILT_THRESHOLD)
				HeadOrientation.EulerX = TILT_THRESHOLD;

		   	HeadOrientation.EulerX -= decay;
			if (HeadOrientation.EulerX < 0)
				HeadOrientation.EulerX =0;
		}

		if (HeadOrientation.EulerY > 2048)
		{
			if (HeadOrientation.EulerY < 4096 - TILT_THRESHOLD)
				HeadOrientation.EulerY = 4096 - TILT_THRESHOLD;

		   	HeadOrientation.EulerY += decay;
			if (HeadOrientation.EulerY > 4095)
				HeadOrientation.EulerY =0;
		}
		else
		{
			if (HeadOrientation.EulerY > TILT_THRESHOLD)
				HeadOrientation.EulerY = TILT_THRESHOLD;

		   	HeadOrientation.EulerY -= decay;
			if (HeadOrientation.EulerY < 0)
				HeadOrientation.EulerY =0;
		}

		if (HeadOrientation.EulerZ > 2048)
		{
			if (HeadOrientation.EulerZ < 4096 - TILT_THRESHOLD)
				HeadOrientation.EulerZ = 4096 - TILT_THRESHOLD;

		   	HeadOrientation.EulerZ += decay;
			if (HeadOrientation.EulerZ > 4095)
				HeadOrientation.EulerZ =0;
		}
		else
		{
			if (HeadOrientation.EulerZ > TILT_THRESHOLD)
				HeadOrientation.EulerZ = TILT_THRESHOLD;

		   	HeadOrientation.EulerZ -= decay;
			if (HeadOrientation.EulerZ < 0)
				HeadOrientation.EulerZ =0;
		}
	}
}

// InteriorType_Body: the camera inside the player's body: the eyes' place and the tilt as the body moves.
void InteriorType_Body()
{
	DISPLAYBLOCK *subjectPtr = Player;

	static int verticalSpeed = 0;
	static int zAxisTilt = 0;
	STRATEGYBLOCK *sbPtr;
	DYNAMICSBLOCK *dynPtr;

	sbPtr = subjectPtr->ObStrategyBlock;
	LOCALASSERT(sbPtr);
	dynPtr = sbPtr->DynPtr;
	LOCALASSERT(dynPtr);

	ModifyHeadOrientation();
	{
		/* eye offset */
		VECTORCH eyeOffset;
		COLLISION_EXTENTS *extentsPtr = 0;
		PLAYER_STATUS *playerStatusPtr = (PLAYER_STATUS *)(sbPtr->SBdataptr);

		switch (AvP.PlayerType)
		{
			case I_Marine:
				extentsPtr = &CollisionExtents[CE_MARINE];
				break;

			case I_Alien:
				extentsPtr = &CollisionExtents[CE_ALIEN];
				break;

			case I_Predator:
				extentsPtr = &CollisionExtents[CE_PREDATOR];
				break;
		}

		/* set player state */
		if (playerStatusPtr->ShapeState == PMph_Standing)
		{
			eyeOffset.vy = extentsPtr->StandingTop;
		}
		else
		{
			eyeOffset.vy = extentsPtr->CrouchingTop;
		}

		if (LANDOFTHEGIANTS_CHEATMODE)
		{
			eyeOffset.vy/=4; //sets player eye level to the floor level
		}
		if (!playerStatusPtr->IsAlive && !MultiplayerObservedPlayer)
		{
			eyeOffset.vy = MUL_FIXED(deathFadeLevel*4-3*ONE_FIXED, eyeOffset.vy);

			if (eyeOffset.vy > -100)
			{
				eyeOffset.vy = -100;
			}
		}

		eyeOffset.vx = 0;
		eyeOffset.vz = 0;//-extentsPtr->CollisionRadius*2;
		eyeOffset.vy += verticalSpeed/16+200;

		RotateVector(&eyeOffset, &subjectPtr->ObMat);
		AddVector(&eyeOffset, &Global_VDB_Ptr->VDB_World);
	}
	{
		EULER orientation;
		MATRIXCH matrix;

		orientation = HeadOrientation;

		orientation.EulerZ += (zAxisTilt>>8);
		orientation.EulerZ &= 4095;

		if (NAUSEA_CHEATMODE)
		{
			orientation.EulerZ = (orientation.EulerZ+GetSin((CloakingPhase/2)&4095)/256)&4095;
			orientation.EulerX = (orientation.EulerX+GetSin((CloakingPhase/2+500)&4095)/512)&4095;
			orientation.EulerY = (orientation.EulerY+GetSin((CloakingPhase/3+800)&4095)/512)&4095;
		}
		// The next test drops the matrix multiply if the orientation is close to zero
		// There is an inaccuracy problem with the Z angle at this point
		if (orientation.EulerX != 0 || orientation.EulerY != 0 ||
					(orientation.EulerZ > 1 && orientation.EulerZ <	4095))
		{
			CreateEulerMatrix(&orientation, &matrix);
			MatrixMultiply(&Global_VDB_Ptr->VDB_Mat, &matrix, &Global_VDB_Ptr->VDB_Mat);
	 	}
	}

	{
		VECTORCH relativeVelocity;

		/* get subject's total velocity */
		{
			MATRIXCH worldToLocalMatrix;

			/* make world to local matrix */
			worldToLocalMatrix = subjectPtr->ObMat;
			TransposeMatrixCH(&worldToLocalMatrix);

			relativeVelocity.vx = dynPtr->Position.vx - dynPtr->PrevPosition.vx;
			relativeVelocity.vy = dynPtr->Position.vy - dynPtr->PrevPosition.vy;
			relativeVelocity.vz = dynPtr->Position.vz - dynPtr->PrevPosition.vz;

			/* rotate into object space */
			RotateVector(&relativeVelocity, &worldToLocalMatrix);
		}
		{
			int targetingSpeed = 10*NormalFrameTime;

			/* KJL 14:08:50 09/20/96 - the targeting is FRI, but care has to be taken
			   at very low frame rates to ensure that you can't overshoot */
			if (targetingSpeed > 65536)
				targetingSpeed = 65536;

			zAxisTilt += MUL_FIXED
				(
					DIV_FIXED
					(
						MUL_FIXED(relativeVelocity.vx,LeanScale),
						NormalFrameTime
					)-zAxisTilt,
					targetingSpeed
				);

			{
				static int previousVerticalSpeed = 0;
				int difference;

				if (relativeVelocity.vy >= 0)
				{
					difference = DIV_FIXED
					(
						previousVerticalSpeed - relativeVelocity.vy,
						NormalFrameTime
					);
				}
				else difference = 0;

				if (verticalSpeed < difference)
					verticalSpeed = difference;

			 	if (verticalSpeed > 150*16)
					verticalSpeed = 150*16;

				verticalSpeed -= NormalFrameTime>>2;

				if (verticalSpeed < 0)
					verticalSpeed = 0;

				previousVerticalSpeed = relativeVelocity.vy;
			}
	 	}
	}
}

// UpdateCamera: puts the view at the player's eyes: the place, the turn, and the look up or down.
void UpdateCamera(void)
{
	PLAYER_STATUS *playerStatusPtr = (PLAYER_STATUS *) (Player->ObStrategyBlock->SBdataptr);
	int cos = GetCos(playerStatusPtr->ViewPanX & wrap360); // the looking up/down value that used to be in displayblock
	int sin = GetSin(playerStatusPtr->ViewPanX & wrap360);

	DISPLAYBLOCK *dptr_s = Player;

	// update the two globals
	Global_VDB_Ptr->VDB_World = dptr_s->ObWorld; // world space location
	Global_VDB_Ptr->VDB_Mat = dptr_s->ObMat;	 // local -> world orientation matrix

	// A run with a marine sees what he sees. Everything from here on reads the camera, so which rooms are drawn and which lights are chosen follow him as well. His eye height comes from the player's, a little further down, and
	// both are the same marine standing up.
	if (HudsonMarineIsOn)
	{
		Hudson_PointTheCamera(&Global_VDB_Ptr->VDB_World, &Global_VDB_Ptr->VDB_Mat);
	}

	// world position
/*
	sprintf(buf, "player world location - x: %d y: %d z: %d\n", Global_VDB_Ptr->VDB_World.vx, Global_VDB_Ptr->VDB_World.vy, Global_VDB_Ptr->VDB_World.vz);
	OutputDebugString(buf);

	sprintf(buf,
	"\t %d \t %d \t %d\n"
	"\t %d \t %d \t %d\n"
	"\t %d \t %d \t %d\n",
	Global_VDB_Ptr->VDB_Mat.mat11, Global_VDB_Ptr->VDB_Mat.mat12, Global_VDB_Ptr->VDB_Mat.mat13,
	Global_VDB_Ptr->VDB_Mat.mat21, Global_VDB_Ptr->VDB_Mat.mat22, Global_VDB_Ptr->VDB_Mat.mat23,
	Global_VDB_Ptr->VDB_Mat.mat31, Global_VDB_Ptr->VDB_Mat.mat32, Global_VDB_Ptr->VDB_Mat.mat33);
//	OutputDebugString(buf);
*/
	MATRIXCH mat;
	mat.mat11 = ONE_FIXED;
	mat.mat12 = 0;
	mat.mat13 = 0;
	mat.mat21 = 0;
	mat.mat22 = cos;
	mat.mat23 = -sin;
	mat.mat31 = 0;
	mat.mat32 = sin;
	mat.mat33 = cos;
	MatrixMultiply(&Global_VDB_Ptr->VDB_Mat, &mat, &Global_VDB_Ptr->VDB_Mat);

	InteriorType_Body();
}

// AVPGetInViewVolumeList: makes this frame's list of objects to draw (OnScreenBlockList), from the objects in play that can be seen.
void AVPGetInViewVolumeList(VIEWDESCRIPTORBLOCK *VDB_Ptr)
{
	DISPLAYBLOCK **activeblocksptr;
	int t;
	#if (SupportModules && SupportMultiCamModules)
	bool MVis = false;
	#endif

	/* Initialisation */
	NumOnScreenBlocks = 0;

	/* Scan the Active Blocks List */
	activeblocksptr = &ActiveBlockList[0];

	for (t = NumActiveBlocks; t!=0; t--)
	{
		DISPLAYBLOCK *dptr = *activeblocksptr++;

		if (dptr==Player)
			continue;

		MVis = TRUE;
		if (dptr->ObMyModule)
		{
			MODULE *mptr = dptr->ObMyModule;
			if (ModuleCurrVisArray[mptr->m_index] != 2)
			{
				MVis = false;
			}
			else
			{
				SHAPEHEADER *shapePtr = GetShapeData(dptr->ObShape);
				NumberOfLandscapePolygons += shapePtr->numitems;
			}
		}
		if (!(dptr->ObFlags&ObFlag_NotVis) && MVis)
		{
			MakeVector(&dptr->ObWorld, &VDB_Ptr->VDB_World, &dptr->ObView);
			RotateVector(&dptr->ObView, &VDB_Ptr->VDB_Mat);

			/* Screen Test */
			#if MIRRORING_ON
			if (MirroringActive || dptr->HModelControlBlock || dptr->SfxPtr)
			{
				OnScreenBlockList[NumOnScreenBlocks++] = dptr;
			}
			else if (ObjectWithinFrustum(dptr))
			{
				OnScreenBlockList[NumOnScreenBlocks++] = dptr;
			}
			#else
			if(dptr->SfxPtr || dptr->HModelControlBlock || ObjectWithinFrustum(dptr))
			{
				OnScreenBlockList[NumOnScreenBlocks++] = dptr;
			}
			else
			{
				if(dptr->HModelControlBlock)
				{
					DoHModelTimer(dptr->HModelControlBlock);
				}
			}
			#endif
		}
	}
}

// ReflectObject: mirrors an object across the mirror's axis (x), for the mirror's reflection.
void ReflectObject(DISPLAYBLOCK *dPtr)
{
	dPtr->ObWorld.vx = MirroringAxis - dPtr->ObWorld.vx;
	dPtr->ObMat.mat11 = -dPtr->ObMat.mat11;
	dPtr->ObMat.mat21 = -dPtr->ObMat.mat21;
	dPtr->ObMat.mat31 = -dPtr->ObMat.mat31;
}
// MLK 08-03-2021 - Render()
void AvpShowViews(void)
{
	UpdateAllFMVTextures();

	/* Update attached object positions and orientations etc. */
	UpdateCamera();

	/* Prepare the View Descriptor Block for use in ShowView() */
	PrepareVDBForShowView(Global_VDB_Ptr);
	PlatformSpecificShowViewEntry(Global_VDB_Ptr, &ScreenDescriptorBlock);
	TranslationSetup();

	D3D_DrawBackdrop();

	/* Now we know where the camera is, update the modules */
	#if SupportModules
	AllNewModuleHandler();
	#endif

	#if MIRRORING_ON
	CheckIfMirroringIsRequired();
	#endif

	/* Do lights */
	UpdateRunTimeLights();

	if (AvP.PlayerType==I_Alien)
	{
		MakeLightElement(&Player->ObWorld, LIGHTELEMENT_ALIEN_TEETH);
		MakeLightElement(&Player->ObWorld, LIGHTELEMENT_ALIEN_TEETH2);
	}

	/* Find out which objects are in the View Volume */
	AVPGetInViewVolumeList(Global_VDB_Ptr);

	if (AlienBiteAttackInProgress)
	{
		CameraZoomScale += (float)NormalFrameTime / 65536.0f;
		if (CameraZoomScale > 1.0f)
		{
			AlienBiteAttackInProgress = false;
			CameraZoomScale = 1.0f;
		}
	}

	/* update players weapon */
	UpdateWeaponStateMachine();

	/* lights associated with the player may have changed */
	UpdateObjectLights(Player);

	// every light is in place now, and nothing has been lit yet
	ToyShadows_ChooseLights();

	if (NumOnScreenBlocks)
	{
	 	/* KJL 12:13:26 02/05/97 - divert rendering for AvP */
		KRenderItems(Global_VDB_Ptr);
	}

	PlatformSpecificShowViewExit(Global_VDB_Ptr, &ScreenDescriptorBlock);
}


// THE LOCAL PLAYER'S PART of AvpShowViews, alone, for the render seam's -renderskipdrawing (render_seam.h): what the player's own view
// does for the game when nothing is drawn. The camera follows him (UpdateCamera) and the view's numbers are made from it
// (PrepareVDBForShowView); the list of things in view is made, because his gun finds its target among them (CalculatePlayersTarget,
// targeting.cpp); the alien bite's zoom runs down; his weapon acts (UpdateWeaponStateMachine: it fires his shots); and the lights
// it made are put in place. In the same order as AvpShowViews, which does all this between its drawing. Added 2026-12-03 for the AvP
// port.
void AvpShowViews_TheLocalPlayersPart(void)
{
	UpdateCamera();
	PrepareVDBForShowView(Global_VDB_Ptr);
	AVPGetInViewVolumeList(Global_VDB_Ptr);

	if (AlienBiteAttackInProgress)
	{
		CameraZoomScale += (float)NormalFrameTime / 65536.0f;
		if (CameraZoomScale > 1.0f)
		{
			AlienBiteAttackInProgress = false;
			CameraZoomScale = 1.0f;
		}
	}

	UpdateWeaponStateMachine();
	UpdateObjectLights(Player);
}

// InitCameraValues: the first view, the head straight, and no zoom.
void InitCameraValues(void)
{
	Global_VDB_Ptr = ActiveVDBList[0];

	HeadOrientation.EulerX = 0;
	HeadOrientation.EulerY = 0;
	HeadOrientation.EulerZ = 0;

	CameraZoomScale = 1.0f;
	CameraZoomLevel = 0;
}

/*

 Prepare the View Descriptor Block for use in ShowView() and others.

 If there is a display block attached to the view, update the view location
 and orientation.

*/

// PrepareVDBForShowView: the view's matrix turned over and its angles, ready for drawing.
void PrepareVDBForShowView(VIEWDESCRIPTORBLOCK *VDB_Ptr)
{
	/* Get the View Object Matrix, transposed */
 	TransposeMatrixCH(&VDB_Ptr->VDB_Mat);

	/* Get the Matrix Euler Angles */
	MatrixToEuler(&VDB_Ptr->VDB_Mat, &VDB_Ptr->VDB_MatrixEuler);

	EULER e = VDB_Ptr->VDB_MatrixEuler;

	assert(e.EulerX == VDB_Ptr->VDB_MatrixEuler.EulerX);
	assert(e.EulerY == VDB_Ptr->VDB_MatrixEuler.EulerY);
	assert(e.EulerZ == VDB_Ptr->VDB_MatrixEuler.EulerZ);
}


/*

 This function updates the position and orientation of the lights attached
 to an object.

 It must be called after the object has completed its movements in a frame,
 prior to the call to the renderer.

*/

// UpdateObjectLights: works out where each of an object's lights is in the world this frame (a light fixed in the world stays put).
void UpdateObjectLights(DISPLAYBLOCK *dptr)
{
	LIGHTBLOCK *lptr;
	LIGHTBLOCK **larrayptr = &dptr->ObLights[0];

	for (int i = dptr->ObNumLights; i!=0; i--)
	{
		/* Get a light */
		lptr = *larrayptr++;

		/* Calculate the light's location */
		if (!(lptr->LightFlags & LFlag_AbsPos))
		{
			CopyVector(&dptr->ObWorld, &lptr->LightWorld);
     	}
		// A light whose range is 0 or less reaches nothing, so it has no brightness over its range, and nothing is divided by it. A level
		// that loads can have one: a level at a scale below 1 makes a range of 1 into 0 (the bounds trace, 2026-11-14). So it isn't
		// a mistake to assert on any more. (Changed 2026-11-14 for the AvP port: it divided, and asserted in a debug build.)
		lptr->BrightnessOverRange = BrightnessOverRangeHeld(MUL_FIXED(lptr->LightBright,LightScale), lptr->LightRange); // held: mathline.cpp
	}
}

/*
	Initialise the Renderer
*/

// InitialiseRenderer: makes the game's lists of objects, strategies, picture animations, lights and views, and the lights' stamps.
void InitialiseRenderer(void)
{
	InitialiseObjectBlocks();
	InitialiseStrategyBlocks();

	InitialiseTxAnimBlocks();

	InitialiseLightBlocks();
	InitialiseVDBs();

	/* KJL 14:46:42 09/09/98 */
	InitialiseLightIntensityStamps();
}

#if MIRRORING_ON
// CheckIfMirroringIsRequired: the mirror is on only in the Derelict level's start rooms, with its axis there.
void CheckIfMirroringIsRequired(void)
{
	MirroringActive = false;

	if (!stricmp(LevelName, "derelict"))
	{
		if (playerPherModule && playerPherModule->name)
		{
			if ((!stricmp(playerPherModule->name, "start"))
			  ||(!stricmp(playerPherModule->name, "start-en01")) )
			{
				MirroringActive = true;
				MirroringAxis = -5596*2;
			}
		}
	}
}
#endif

// AlienBiteAttackHasHappened: the Alien's jaw bite: the view zooms to a quarter, and the tongue and teeth start.
extern void AlienBiteAttackHasHappened(void)
{
	AlienBiteAttackInProgress = true;

	CameraZoomScale = 0.25f;
	AlienTongueOffset = ONE_FIXED;
	AlienTeethOffset = 0;
}
