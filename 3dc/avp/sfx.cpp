#include "3dc.h"
#include "module.h"
#include "inline.h"
#include "io.h"
#include "strategy_def.h"
#include "gamedef.h"
#include "dynblock.h"
#include "particle.h"
#include "sfx.h"
#include "detaillevels.h"
#include "bh_types.h"
#include "bh_ais.h"
#include "bh_predator.h"
#include "bh_corpse.h"
#include "lighting.h"
#include "hmodel.h"   // a model's parts, for a burning model's fire (Fire_UpdateInTheSimStep)
#define UseLocalAssert TRUE
#include "ourasert.h"

static SFXBLOCK SfxBlockStorage[MAX_NO_OF_SFX_BLOCKS];
static int NumFreeSfxBlocks;
static SFXBLOCK *FreeSfxBlockList[MAX_NO_OF_SFX_BLOCKS];
static SFXBLOCK **FreeSfxBlockListPtr;

void DrawFrisbeePlasmaBolt(VECTORCH *positionPtr,VECTORCH *directionPtr);
void DrawPredatorPlasmaBolt(VECTORCH *positionPtr,VECTORCH *directionPtr);
void DrawSmallPredatorPlasmaBolt(VECTORCH *positionPtr,VECTORCH *directionPtr);


/*KJL***************************************************************************
* FUNCTIONS TO ALLOCATE AND DEALLOCATE SFX BLOCKS - KJL 12:02:14 11/13/96 *
***************************************************************************KJL*/
void InitialiseSfxBlocks(void)
{
	SFXBLOCK *freeBlockPtr = SfxBlockStorage;
	int blk;

	for(blk=0; blk < MAX_NO_OF_SFX_BLOCKS; blk++) 
	{
		FreeSfxBlockList[blk] = freeBlockPtr++;
	}

	FreeSfxBlockListPtr = &FreeSfxBlockList[MAX_NO_OF_SFX_BLOCKS-1];
	NumFreeSfxBlocks = MAX_NO_OF_SFX_BLOCKS;
}


SFXBLOCK* AllocateSfxBlock(void)
{
	SFXBLOCK *sfxPtr = 0; /* Default to null ptr */

	if (NumFreeSfxBlocks) 
	{
		sfxPtr = *FreeSfxBlockListPtr--;
		NumFreeSfxBlocks--;
	}
	else
	{
		/* unable to allocate a sfxamics block I'm afraid; 
		   MAX_NO_OF_SFX_BLOCKS is too low */
	  //LOCALASSERT(NumFreeSfxBlocks);
		textprint("No Free SFX blocks!\n");
	}

	return sfxPtr;
}


void DeallocateSfxBlock(SFXBLOCK *sfxPtr)
{
	GLOBALASSERT(sfxPtr);
	*(++FreeSfxBlockListPtr) = sfxPtr;
	NumFreeSfxBlocks++;
}



DISPLAYBLOCK *CreateSFXObject(enum SFX_ID sfxID)
{
	DISPLAYBLOCK *dispPtr = CreateActiveObject();
	
	if (dispPtr)
	{
		SFXBLOCK *sfxPtr = AllocateSfxBlock();

		if (sfxPtr)
		{
			dispPtr->SfxPtr = sfxPtr;
			sfxPtr->SfxID = sfxID;
		}
		else
		{
			/* damn, we've got a DISPLAYBLOCK, but were unable to get a SFXBLOCK;
			   this means we must dealloc the DISPLAYBLOCK and return NULL to indicate 
			   failure.
			*/
			DestroyActiveObject(dispPtr);
			dispPtr = 0;
		}
	}

	return dispPtr;
}


void DrawSfxObject(DISPLAYBLOCK *dispPtr)
{
	SFXBLOCK *sfxPtr;
	
	GLOBALASSERT(dispPtr);
	
	sfxPtr = dispPtr->SfxPtr;
	GLOBALASSERT(sfxPtr);

	switch(sfxPtr->SfxID)
	{
		case SFX_MUZZLE_FLASH_AMORPHOUS:
		{
			if (!sfxPtr->EffectDrawnLastFrame)
			{
				VECTORCH direction;

				direction.vx = dispPtr->ObMat.mat31;
				direction.vy = dispPtr->ObMat.mat32;
				direction.vz = dispPtr->ObMat.mat33;
				DrawMuzzleFlash(&dispPtr->ObWorld, &direction, MUZZLE_FLASH_AMORPHOUS);
			}
			sfxPtr->EffectDrawnLastFrame=!sfxPtr->EffectDrawnLastFrame;

			break;
		}
		case SFX_MUZZLE_FLASH_SMARTGUN:
		{
			VECTORCH direction;

			direction.vx = dispPtr->ObMat.mat31;
			direction.vy = dispPtr->ObMat.mat32;
			direction.vz = dispPtr->ObMat.mat33;
			DrawMuzzleFlash(&dispPtr->ObWorld,&direction,MUZZLE_FLASH_SMARTGUN);
			break;
		}
		case SFX_MUZZLE_FLASH_SKEETER:
		{
			if (!sfxPtr->EffectDrawnLastFrame)
			{
				VECTORCH direction;

				direction.vx = dispPtr->ObMat.mat31;
				direction.vy = dispPtr->ObMat.mat32;
				direction.vz = dispPtr->ObMat.mat33;
				DrawMuzzleFlash(&dispPtr->ObWorld,&direction,MUZZLE_FLASH_SKEETER);
			}
			sfxPtr->EffectDrawnLastFrame=!sfxPtr->EffectDrawnLastFrame;

			break;
		}
		case SFX_FRISBEE_PLASMA_BOLT:
		{
			VECTORCH direction;
			direction.vx = dispPtr->ObMat.mat31;
			direction.vy = dispPtr->ObMat.mat32;
			direction.vz = dispPtr->ObMat.mat33;
			DrawFrisbeePlasmaBolt(&dispPtr->ObWorld,&direction);

			break;
		}
		case SFX_PREDATOR_PLASMA_BOLT:
		{
			VECTORCH direction;
			direction.vx = dispPtr->ObMat.mat31;
			direction.vy = dispPtr->ObMat.mat32;
			direction.vz = dispPtr->ObMat.mat33;
			DrawPredatorPlasmaBolt(&dispPtr->ObWorld,&direction);

			break;
		}
		case SFX_SMALL_PREDATOR_PLASMA_BOLT:
		{
			VECTORCH direction;
			direction.vx = dispPtr->ObMat.mat31;
			direction.vy = dispPtr->ObMat.mat32;
			direction.vz = dispPtr->ObMat.mat33;
			DrawSmallPredatorPlasmaBolt(&dispPtr->ObWorld,&direction);

			break;
		}

		default:
		{
			GLOBALASSERT(0);
			break;
		}
	}
}

void HandleSfxForObject(DISPLAYBLOCK *dispPtr)
{
	STRATEGYBLOCK *sbPtr = dispPtr->ObStrategyBlock;

	if (dispPtr->SpecialFXFlags & SFXFLAG_ONFIRE)
	{
		HandleObjectOnFire(dispPtr);
	}

	if (sbPtr)
	{
		if(sbPtr->I_SBtype == I_BehaviourNetCorpse)
		{
			NETCORPSEDATABLOCK *corpseDataPtr = (NETCORPSEDATABLOCK *)sbPtr->SBdataptr;
		
			if(!( (dispPtr->SpecialFXFlags & SFXFLAG_MELTINGINTOGROUND)&&(dispPtr->ObFlags2 < ONE_FIXED) )
				&& corpseDataPtr->This_Death->Electrical && ((FastRandom()&255)==0))
			{
				VECTORCH velocity;
				velocity.vx = (FastRandom()&2047)-1024;
				velocity.vy = (FastRandom()&2047)-1024;
				velocity.vz = (FastRandom()&2047)-1024;
				MakeParticle(&dispPtr->ObWorld,&velocity,PARTICLE_SPARK);
				velocity.vx = (FastRandom()&2047)-1024;
				velocity.vy = (FastRandom()&2047)-1024;
				velocity.vz = (FastRandom()&2047)-1024;
				MakeParticle(&dispPtr->ObWorld,&velocity,PARTICLE_SPARK);
				MakeLightElement(&dispPtr->ObWorld,LIGHTELEMENT_ELECTRICAL_SPARKS);
			}
		}
	}
}

void HandleObjectOnFire(DISPLAYBLOCK *dispPtr)
{
	int objectIsDisappearing;
	int noRequired = 1;
	int i;
	VECTORCH velocity;
	
	if (!dispPtr->ObShape) return;

	// With -renderfireinthetick (render_seam.h) the fire is the game's, so it doesn't follow this machine's detail setting: every machine
	// takes the default setting's threshold (SetToDefaultDetailLevels, detaillevels.cpp: particle detail 1, a threshold of 0). Without it,
	// as 1999. Modified 2026-12-03 for the AvP port.
	extern bool RenderSeam_FireInTheTick;
	unsigned int const threshold = RenderSeam_FireInTheTick ? 0u : LocalDetailLevels.AlienEnergyViewThreshold;

	if (dispPtr->ObShapeData->shaperadius<=threshold) return;

	{
		DYNAMICSBLOCK *dynPtr;
		STRATEGYBLOCK *sbPtr;
		
		sbPtr = dispPtr->ObStrategyBlock;
		LOCALASSERT(sbPtr);
		dynPtr = sbPtr->DynPtr;
		LOCALASSERT(sbPtr);

		velocity.vx = DIV_FIXED((dynPtr->Position.vx-dynPtr->PrevPosition.vx)*3,NormalFrameTime*4);
		velocity.vy = DIV_FIXED((dynPtr->Position.vy-dynPtr->PrevPosition.vy)*3,NormalFrameTime*4);
		velocity.vz = DIV_FIXED((dynPtr->Position.vz-dynPtr->PrevPosition.vz)*3,NormalFrameTime*4);

		if (dispPtr==sbPtr->SBdptr)	noRequired = 5;
	}
	
	objectIsDisappearing = ( (dispPtr->SpecialFXFlags & SFXFLAG_MELTINGINTOGROUND) &&(dispPtr->ObFlags2 <= ONE_FIXED) )	;

	for (i=0; i<noRequired; i++)
	{
		VECTORCH position;
		position.vx = dispPtr->ObWorld.vx+(FastRandom()&255)-128;
		position.vy = dispPtr->ObWorld.vy+(FastRandom()&255)-128;
		position.vz = dispPtr->ObWorld.vz+(FastRandom()&255)-128;
		#if 0
		MakeParticle(&(position), &velocity, PARTICLE_NONCOLLIDINGFLAME);
		#else
		if (objectIsDisappearing)
		{
			if ((FastRandom()&65535) < dispPtr->ObFlags2)
				MakeParticle(&(position), &velocity, PARTICLE_FIRE);
		}
		else
		{
			MakeParticle(&(position), &velocity, PARTICLE_FIRE);
		}

		if ((FastRandom()&65535) > 32768)
		{
			MakeParticle(&(position), &velocity, PARTICLE_IMPACTSMOKE);
		}
		#endif
	}

}

// A BURNING MODEL'S PARTS (for Fire_UpdateInTheSimStep, below): each part with a shape of its own makes its fire where the part is, as the
// drawing made it for each part it drew (Process_Section's stand-in display block, hmodel.cpp), and in the drawing's order: a part's
// children first, then the part. The part's own shape, not the smaller one the drawing took for a part far from the camera.
// Added 2026-12-03 for the AvP port.
static void Fire_ForTheParts(SECTION_DATA *part, DISPLAYBLOCK *thing)
{
	if (part->First_Child && !(part->flags & section_data_terminate_here))
	{
		for (SECTION_DATA *child = part->First_Child; child; child = child->Next_Sibling)
		{
			Fire_ForTheParts(child, thing);
		}
	}

	if (part->Shape && part->ShapeNum && !(part->flags & section_data_notreal))
	{
		DISPLAYBLOCK standIn = {};

		standIn.ObShape = part->ShapeNum;
		standIn.ObShapeData = part->Shape;
		standIn.ObWorld = part->World_Offset;
		standIn.ObMat = part->SecMat;
		standIn.ObFlags2 = thing->ObFlags2;
		standIn.ObStrategyBlock = thing->ObStrategyBlock;
		standIn.SpecialFXFlags = thing->SpecialFXFlags;
		HandleSfxForObject(&standIn);
	}
}

// A BURNING THING'S FIRE, IN THE SIM'S STEP (the render seam's -renderfireinthetick, render_seam.h), once a frame after the effects have
// moved. First each thing in play is marked burning or not, as the drawing's AddShape marks a thing it draws (SFXFLAG_ONFIRE, from its
// strategy's IsOnFire). Then every burning thing gets its glow, as the drawing's UpdateRunTimeLights gave it, put where the thing is.
// Then every burning thing the drawing would draw (not the player himself, not one marked not visible, not one in a room out of play)
// makes its flames and smoke, a model for each part (Fire_ForTheParts). wrong is the control (-renderfirewrong): no fire at all.
// Added 2026-12-03 for the AvP port.
extern DISPLAYBLOCK *ActiveBlockList[];
extern int NumActiveBlocks;
extern DISPLAYBLOCK *Player;

// In play: in a room some player sees, this machine's camera or, with -renderroomsofeveryplayer, another player (Module_SeenByAPlayer;
// modified 2026-12-03 for the AvP port)
static bool Fire_ThingInPlay(const DISPLAYBLOCK *thing)
{
	return !thing->ObMyModule || Module_SeenByAPlayer(thing->ObMyModule->m_index);
}

void Fire_UpdateInTheSimStep(bool wrong)
{
	if (wrong)
	{
		return;
	}

	for (int i = 0; i < NumActiveBlocks; i++)
	{
		DISPLAYBLOCK *const thing = ActiveBlockList[i];

		if (thing && thing->ObStrategyBlock && Fire_ThingInPlay(thing))
		{
			if (thing->ObStrategyBlock->SBDamageBlock.IsOnFire)
			{
				thing->SpecialFXFlags |= SFXFLAG_ONFIRE;
			}
			else
			{
				thing->SpecialFXFlags &= ~SFXFLAG_ONFIRE;
			}
		}
	}

	for (int i = 0; i < NumActiveBlocks; i++)
	{
		DISPLAYBLOCK *const thing = ActiveBlockList[i];

		if (!thing)
		{
			continue;
		}

		bool const onFire = (thing->SpecialFXFlags & SFXFLAG_ONFIRE)
			|| (thing->ObStrategyBlock && thing->ObStrategyBlock->SBDamageBlock.IsOnFire);

		if (onFire)
		{
			AddLightingEffectToObject(thing, LFX_OBJECTONFIRE);
			UpdateObjectLights(thing);
		}
	}

	for (int i = 0; i < NumActiveBlocks; i++)
	{
		DISPLAYBLOCK *const thing = ActiveBlockList[i];

		if (!thing || thing == Player || (thing->ObFlags & ObFlag_NotVis) || !Fire_ThingInPlay(thing))
		{
			continue;
		}

		if (thing->HModelControlBlock)
		{
			Fire_ForTheParts(thing->HModelControlBlock->section_data, thing);
		}
		else if (thing->ObShape && !thing->ObMorphCtrl)
		{
			// The drawing's AddShape gives the thing its shape's header before it makes the fire; a thing never drawn has none yet
			SHAPEHEADER *const shape = GetShapeData(thing->ObShape);

			if (shape)
			{
				thing->ObShapeData = shape;
				HandleSfxForObject(thing);
			}
		}
	}
}
