// AvP port by Barry Duncan.
// Modified 2026-11-03 by Melanikus for the AvP port:
//   angles from a save file are kept between 0 and 4095 before a sine or cosine lookup, and an object's light
//   list has room for every light;
//   Global_ShapePoints is declared as what it holds, a list of VECTORCH
// Modified 2026-11-05 by Melanikus for the AvP port:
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
#include "fast_random.h"   // FastRandom_SimsTurn: the player's weapon draws from the sim's rings (-renderplayerrandom)
#include <assert.h>

/* KJL 13:59:05 04/19/97 - avpview.c
 *
 *	This is intended to be an AvP-specific streamlined version of view.c.
 */

extern void AllNewModuleHandler(void);
extern SCREENDESCRIPTORBLOCK ScreenDescriptorBlock;

DISPLAYBLOCK *OnScreenBlockList[maxdisplayblocks];
int NumOnScreenBlocks;

extern DISPLAYBLOCK *ActiveBlockList[];
extern int NumActiveBlocks;

extern NetID MultiplayerObservedPlayer;

#if SupportMorphing
MORPHDISPLAY MorphDisplay;
#endif

#if SupportModules
SCENEMODULE **Global_ModulePtr = 0;
MODULE *Global_MotherModule;
char *ModuleCurrVisArray = 0;
char *ModulePrevVisArray = 0;
char *ModuleTempArray = 0;
char *ModuleLocalVisArray = 0;
int ModuleArraySize = 0;
#endif

/* KJL 11:12:10 06/06/97 - orientation */
MATRIXCH LToVMat;
EULER LToVMat_Euler;
MATRIXCH WToLMat = {1,};
VECTORCH LocalView;

/* KJL 11:16:37 06/06/97 - lights */
int NumLightSourcesForObject;
// room for every light that can reach an object: up to MaxLightsPerObject lights attached to objects (the first loop
// of LightSourcesInRangeOfObject stops there) plus every light element (at most MAX_NO_OF_LIGHTELEMENTS are active)
LIGHTBLOCK *LightSourcesForObject[MaxLightsPerObject + MAX_NO_OF_LIGHTELEMENTS];
int GlobalAmbience;
int LightScale = ONE_FIXED;
int DrawingAReflection;

// The shape being drawn. These two are lists of VECTORCH, one entry for each point in the shape. The shape's own data
// keeps them as int **, so they are turned into what they really are once, where they are set, in kshape.cpp.
VECTORCH *Global_ShapePoints = 0;
int **Global_ShapeItems = 0;
int *Global_ShapeNormals = 0;
VECTORCH *Global_ShapeVNormals = 0;
int **Global_ShapeTextures = 0;
VIEWDESCRIPTORBLOCK *Global_VDB_Ptr = 0;
DISPLAYBLOCK *Global_ODB_Ptr = 0;
SHAPEHEADER *Global_ShapeHeaderPtr = 0;
EXTRAITEMDATA *Global_EID_Ptr = 0;
int *Global_EID_IPtr = 0;

extern float CameraZoomScale;
extern int CameraZoomLevel;
bool AlienBiteAttackInProgress = false;
extern int AlienTongueOffset;
extern int AlienTeethOffset;
extern int deathFadeLevel;
extern LIGHTELEMENT LightElementStorage[];
extern int NumActiveLightElements;
extern int NumberOfLandscapePolygons;
extern char LevelName[];
int LeanScale;
EULER deathTargetOrientation = {0,0,0};

void CheckIfMirroringIsRequired(void);
static void ModifyHeadOrientation(void);
void UpdateAllFMVTextures();
void D3D_DrawBackdrop(void);
int AVPViewVolumePlaneTest(CLIPPLANEBLOCK *cpb, DISPLAYBLOCK *dblockptr, int or);

#define TILT_THRESHOLD 128

#if defined(_MSC_VER)
#define stricmp		_stricmp
#endif

// With -dev -renderlightsinthetick (render_seam.h) the sim's step has placed every light already (UpdateRunTimeLights_InTheTick,
// below), so here only a burning thing's lights are placed, as its glow was just made. Modified 2026-12-03 for the AvP port.
extern bool RenderSeam_LightsInTheTick;

void UpdateRunTimeLights(void)
{
	int numberOfObjects = NumActiveBlocks;

	while (numberOfObjects--)
	{
		DISPLAYBLOCK *dispPtr = ActiveBlockList[numberOfObjects];
		bool const onFire = (dispPtr->SpecialFXFlags & SFXFLAG_ONFIRE)
		  ||((dispPtr->ObStrategyBlock) && (dispPtr->ObStrategyBlock->SBDamageBlock.IsOnFire));

		// With -renderfireinthetick (render_seam.h) the sim's step gave a burning thing its glow and put it in place. Modified
		// 2026-12-03 for the AvP port.
		extern bool RenderSeam_FireInTheTick;
		bool const glowHere = onFire && !RenderSeam_FireInTheTick;

		if (glowHere)
			AddLightingEffectToObject(dispPtr,LFX_OBJECTONFIRE);

		if (glowHere || !RenderSeam_LightsInTheTick)
			UpdateObjectLights(dispPtr);
	}

	HandleLightElementSystem();
}

// THE LIGHTS, IN THE SIM'S STEP (the render seam's -renderlightsinthetick, render_seam.h): every light of every thing in play put where
// its thing is, with its brightness over its reach, right after the tick instead of in the drawing. The sim reads where the lights are:
// the light at the player sets the marines' aim at him and how soon he's spotted (CurrentLightAtPlayer, player.cpp), and a marine's lamp
// follows the light where he stands (bh_marine.cpp). A game that draws nothing must still move them. wrong is the control
// (-renderlightswrong): every light put 100,000 units above its thing. Added 2026-12-03 for the AvP port.
void UpdateRunTimeLights_InTheTick(bool wrong)
{
	for (int i = 0; i < NumActiveBlocks; i++)
	{
		DISPLAYBLOCK *dispPtr = ActiveBlockList[i];

		UpdateObjectLights(dispPtr);

		for (int j = 0; wrong && j < dispPtr->ObNumLights; j++)
		{
			dispPtr->ObLights[j]->LightWorld = dispPtr->ObWorld;
			dispPtr->ObLights[j]->LightWorld.vy -= 100000;
		}
	}
}

extern int ToyShadowsLightsByPixel;
extern int ToyShadowsInMirror;
extern bool gunLayer;
bool ToyBlockIsFlare(const DISPLAYBLOCK *block);
bool ToyShadows_LightIsByPixel(const LIGHTBLOCK *light);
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
		// bright white, not the dim red the user chose. Everything else goes on below. A chosen flare leaves there, like any light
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

EULER HeadOrientation = {0,0,0};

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

void ReflectObject(DISPLAYBLOCK *dPtr)
{
	dPtr->ObWorld.vx = MirroringAxis - dPtr->ObWorld.vx;
	dPtr->ObMat.mat11 = -dPtr->ObMat.mat11;
	dPtr->ObMat.mat21 = -dPtr->ObMat.mat21;
	dPtr->ObMat.mat31 = -dPtr->ObMat.mat31;
}
// THE PLAYER'S WEAPON ACTS, in AvpShowViews and in AvpShowViews_TheLocalPlayersPart alike: it fires his shots
// (UpdateWeaponStateMachine), the lights it made are put in place, and with -rendergunintick his gun is worked out
// (PlayersGun_InThePlayersPart, weapons.cpp). With -renderplayerrandom (render_seam.h) all of it draws its random numbers from the sim's
// rings, not the drawing's (FastRandom_SimsTurn, fast_random.h). Added 2026-12-03 for the AvP port.
static void ThePlayersWeaponActs(void)
{
	extern bool RenderSeam_PlayerRandom;
	extern int RenderSeam_PlayerRandomWrongFrom;
	extern int GlobalFrameCounter;

	if (RenderSeam_PlayerRandom)
	{
		FastRandom_SimsTurn(true);

		// -renderplayerrandomwrong (the control): one more number from the sim's ring
		if (RenderSeam_PlayerRandomWrongFrom > 0 && GlobalFrameCounter >= RenderSeam_PlayerRandomWrongFrom)
		{
			(void)FastRandom();
		}
	}

	UpdateWeaponStateMachine();
	UpdateObjectLights(Player);
	PlayersGun_InThePlayersPart();

	if (RenderSeam_PlayerRandom)
	{
		FastRandom_SimsTurn(false);
	}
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
	// With -dev -renderroomsinthetick, the sim's step after the tick has decided them already (render_seam.h). Added 2026-12-03
	// for the AvP port.
	extern bool RenderSeam_RoomsInTheTick;

	if (!RenderSeam_RoomsInTheTick)
	{
		AllNewModuleHandler();
	}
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
	/* lights associated with the player may have changed */
	// Both in ThePlayersWeaponActs (above), with the marine's gun worked out here with -rendergunintick, before anything is drawn.
	// Modified 2026-12-03 for the AvP port.
	ThePlayersWeaponActs();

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
// targeting.cpp); the alien bite's zoom runs down; and his weapon acts (ThePlayersWeaponActs: it fires his shots, the lights it made
// are put in place, and with -rendergunintick his gun is worked out). In the same order as AvpShowViews, which does all this between
// its drawing. Added 2026-12-03 for the AvP port.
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

	ThePlayersWeaponActs();
}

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
		LOCALASSERT(lptr->LightRange!=0);
		lptr->BrightnessOverRange = DIV_FIXED(MUL_FIXED(lptr->LightBright,LightScale),lptr->LightRange);
	}
}

/*
	Initialise the Renderer
*/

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

extern void AlienBiteAttackHasHappened(void)
{
	AlienBiteAttackInProgress = true;

	CameraZoomScale = 0.25f;
	AlienTongueOffset = ONE_FIXED;
	AlienTeethOffset = 0;
}
