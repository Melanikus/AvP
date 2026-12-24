// AvP port by Barry Duncan.
// Modified 2026-11-06 by Melanikus for the AvP port:
//   in the same-as-single-player mode, a track object can be broken, for everyone; the code that was switched off is gone
// Modified 2026-12-02 by Melanikus (Dietrich) for the AvP port:
//   a track object a level flags to carry its riders (track_carry.h) is moved by the dynamics, and the points it passes are told from
//   there once its move is kept (TrackObject_NotifyPassedPoints)
// Modified 2026-12-06 for the AvP port:
//   a track that can break gets its health times the level's integrity held to what an int holds, where a big integrity ran it
//   past an int (level_numbers.h)
#include "3dc.h"
#include "inline.h"
#include "module.h"
#include "dynblock.h"
#include "strategy_def.h"
#include "gamedef.h"
#include "bh_types.h"
#include "bh_track.h"
#include "water_rings.h"   // a static track object's frame begins (added 2026-12-05 for the AvP port)
#include "pldnet.h"
#include "net_checks.h"
#include "level_numbers.h"

extern int InanimateDamageFromNetHost;
#include "dynamics.h"
#include "io.h"
#define UseLocalAssert TRUE
#include "ourasert.h"
#include "plat_shp.h"
#include "pvisible.h"
#include "bh_debris.h"

void NotifyTargetsForTrackPoint(TRACK_OBJECT_BEHAV_BLOCK* to_bhv,int point_num,int reversing);

void* TrackObjectBehaveInit(void* bhdata,STRATEGYBLOCK* sbptr)
{
	TRACK_OBJECT_BEHAV_BLOCK* to_bhv;
	TRACK_OBJECT_TOOLS_TEMPLATE* to_tt;
	int i;
	
	GLOBALASSERT(sbptr);
	GLOBALASSERT(bhdata);

	to_bhv=(TRACK_OBJECT_BEHAV_BLOCK*)AllocateMem(sizeof(TRACK_OBJECT_BEHAV_BLOCK));
	if(!to_bhv)
	{
		memoryInitialisationFailure = 1;
		return ((void *)NULL);
	}
	to_bhv->bhvr_type=I_BehaviourTrackObject;

	to_tt=(TRACK_OBJECT_TOOLS_TEMPLATE*)bhdata;

	sbptr->shapeIndex = to_tt->shape_num;
	COPY_NAME(sbptr->SBname, to_tt->nameID);

	GLOBALASSERT(to_tt->track);
	
	to_bhv->to_track=to_tt->track;
	to_bhv->to_track->sbptr=sbptr;

	GLOBALASSERT(sbptr->DynPtr);
	
	sbptr->DynPtr->Position = sbptr->DynPtr->PrevPosition = to_tt->position;
	sbptr->DynPtr->OrientEuler = to_tt->orientation;
	CreateEulerMatrix(&sbptr->DynPtr->OrientEuler, &sbptr->DynPtr->OrientMat);
	TransposeMatrixCH(&sbptr->DynPtr->OrientMat);	




	/*check to see if object is animated.*/
	{
		TXACTRLBLK **pptxactrlblk;		
		int item_num;
		SHAPEHEADER *shptr = GetShapeData(to_tt->shape_num);
		pptxactrlblk = &to_bhv->to_tac;
		for(item_num = 0; item_num < shptr->numitems; item_num ++)
		{
			POLYHEADER *poly =  (POLYHEADER*)(shptr->items[item_num]);
			LOCALASSERT(poly);
				
			if((Request_PolyFlags((void *)poly)) & iflag_txanim)
				{
					TXACTRLBLK *pnew_txactrlblk;

					pnew_txactrlblk = (TXACTRLBLK*)AllocateMem(sizeof(TXACTRLBLK));
					if(pnew_txactrlblk)
					{
						pnew_txactrlblk->tac_flags = 0;										
						pnew_txactrlblk->tac_item = item_num;										
						pnew_txactrlblk->tac_sequence = 0;										
						pnew_txactrlblk->tac_node = 0;										
						pnew_txactrlblk->tac_txarray = GetTxAnimArrayZ(to_tt->shape_num, item_num);										
						pnew_txactrlblk->tac_txah_s = GetTxAnimHeaderFromShape(pnew_txactrlblk, to_tt->shape_num);

						*pptxactrlblk = pnew_txactrlblk;
						pptxactrlblk = &pnew_txactrlblk->tac_next;
					}
					else *pptxactrlblk = NULL; 
				}
		}
		*pptxactrlblk=0;
	}

	to_bhv->request=track_no_request;
	to_bhv->broken=FALSE;
	to_bhv->carriesRiders = to_tt->carriesRiders;
	to_bhv->carryReady = FALSE;
	to_bhv->carryStill = FALSE;
	to_bhv->carryPointsSection = 0;
	to_bhv->carryPointsReversing = 0;
	to_bhv->carryWaitFrames = 30;
	to_bhv->carryTime = 0;

	// a level's carrying track starts with nobody having stood on any carrying track (Drake's NIT on b9f2f00c)
	if (to_bhv->carriesRiders)
	{
		CarryingTrack_ForgetWhoStood();
	}


	to_bhv->num_special_track_points=to_tt->num_special_track_points;
	to_bhv->special_track_points=to_tt->special_track_points;

	to_bhv->destruct_target_request=to_tt->destruct_target_request;
	for(i=0;i<SB_NAME_LENGTH;i++)
	{
		to_bhv->destruct_target_ID[i]=to_tt->destruct_target_ID[i];
	}
	to_bhv->destruct_target_sbptr=0;

	/* Initialise object's stats */
	{
		NPC_DATA *NpcData;
   
		NpcData=GetThisNpcData(I_NPC_DefaultInanimate);
		LOCALASSERT(NpcData);
		sbptr->SBDamageBlock.Health=NpcData->StartingStats.Health<<ONE_FIXED_SHIFT;
		sbptr->SBDamageBlock.Armour=NpcData->StartingStats.Armour<<ONE_FIXED_SHIFT;
		sbptr->SBDamageBlock.SB_H_flags=NpcData->StartingStats.SB_H_flags;
	}

	// times the track's integrity from the level file, held to what an int holds (level_numbers.h says why)
	sbptr->SBDamageBlock.Health = LevelNumbers_TrackHealth(sbptr->SBDamageBlock.Health, to_tt->integrity);
	
	if (to_tt->integrity > 20)
	{
		to_bhv->Indestructable = TRUE;
		sbptr->integrity = DEFAULT_OBJECT_INTEGRITY;
	}
	else if (to_tt->integrity < 1)
	{
		to_bhv->Indestructable = FALSE;
		sbptr->integrity = 1; // die immediately
	}	  
	else
	{
		to_bhv->Indestructable = FALSE;
		sbptr->integrity = (DEFAULT_OBJECT_INTEGRITY)*(to_tt->integrity);
	}

	
	Update_Track_Position_Only(to_bhv->to_track);

	to_bhv->TimeUntilNetSynchAllowed=0;
	
	return ((void*)to_bhv);
}

void NotifyTargetsForTrackPoint(TRACK_OBJECT_BEHAV_BLOCK* to_bhv,int point_num,int reversing)
{
	int i;
	GLOBALASSERT(to_bhv);

	for(i=0;i<to_bhv->num_special_track_points;i++)
	{
		if(to_bhv->special_track_points[i].track_point_no==point_num)
		{
			SPECIAL_TRACK_POINT* stp=&to_bhv->special_track_points[i];
			int j;
			
			for(j=0;j<stp->num_targets;j++)
			{
				TRACK_POINT_TARGET* tpt=&stp->targets[j];
				if(reversing)
				{
					if(tpt->flags & TrackRequestFlag_ActiveBackward)
					{
						if(tpt->flags & TrackRequestFlag_OppositeBackward)
						{
							RequestState(tpt->target_sbptr,!tpt->request,0);
						}
						else
						{
							RequestState(tpt->target_sbptr,tpt->request,0);
						}
					}
				 }
				else
				{
					if(tpt->flags & TrackRequestFlag_ActiveForward)
					{
						RequestState(tpt->target_sbptr,tpt->request,0);
					}
				}
			}
			
			break;
		}
	}
}

void TrackObjectBehaveFun(STRATEGYBLOCK* sbptr)
{
	TRACK_OBJECT_BEHAV_BLOCK *to_bhv;
	TRACK_CONTROLLER* track;
	int current_section;
	int reversing;
 	GLOBALASSERT(sbptr);
	to_bhv = (TRACK_OBJECT_BEHAV_BLOCK*)sbptr->SBdataptr;
	GLOBALASSERT((to_bhv->bhvr_type == I_BehaviourTrackObject));
	GLOBALASSERT(to_bhv->to_track);
	track=to_bhv->to_track;

	// ITS FRAME BEGINS, before its track moves it (added 2026-12-05 for the AvP port): a static track object's PrevPosition is where it stands
	// now, as the dynamics make it for everything they move (they leave a static thing alone). Before this it kept the place it had when the
	// level was made, so from the moment its track took it from its start it had "moved" on every frame, and one whose start and place were
	// on two sides of the water rang on every frame, moving or not (water_rings.h). A carrying track isn't static: the dynamics keep its own
	WaterRings_StaticFrameBegins(sbptr->DynPtr);

	// Broken in a network game, where it stays on the list of strategies but does nothing more. See TrackObjectIsDamaged.
	if (to_bhv->broken)
	{
		return;
	}

	// A track that carries its riders (track_carry.h): where it is and how it faces as the frame starts, no move until the track says where it
	// goes, and its place on its track as the frame starts, which a crush puts back (dynamics.cpp, MoveCarryingTrack)
	VECTORCH const carryFrom = sbptr->DynPtr->Position;
	MATRIXCH const carryFromMat = sbptr->DynPtr->OrientMat;

	if (to_bhv->carriesRiders)
	{
		if (to_bhv->carryTime < 0x40000000 - 65536)
		{
			to_bhv->carryTime += NormalFrameTime;
		}

		// a frame whose move the dynamics never took: its points are told now, so none is lost
		if (to_bhv->carryReady && !to_bhv->carryStill)
		{
			TrackObject_NotifyPassedPoints(to_bhv, to_bhv->carryPointsSection, to_bhv->carryPointsReversing);
		}

		sbptr->DynPtr->Displacement.vx = sbptr->DynPtr->Displacement.vy = sbptr->DynPtr->Displacement.vz = 0;
		sbptr->DynPtr->DistanceLeftToMove = 0;
		to_bhv->carryReady = FALSE;
		to_bhv->carryHeld = *track;
	}

	//update texture animation if object has one
	if(to_bhv->to_tac)
	{
		DISPLAYBLOCK* dptr = sbptr->SBdptr;

		if(dptr)
		{
			if(!dptr->ObTxAnimCtrlBlks)
				{ 
					dptr->ObTxAnimCtrlBlks = to_bhv->to_tac;
				}
		}
		
	}

	//check to see if any request have come through.

	if(AvP.Network != I_No_Network)
	{
		if(to_bhv->request == track_no_request)
		{
			to_bhv->TimeUntilNetSynchAllowed-=RealFrameTime;
			if(to_bhv->TimeUntilNetSynchAllowed<0)
			{
				to_bhv->TimeUntilNetSynchAllowed=0;
			}
		}
		else
		{
			to_bhv->TimeUntilNetSynchAllowed=5*ONE_FIXED;
		}
	}

	switch(to_bhv->request)
	{
		case track_request_start :
		{
			Start_Track_Playing(track);

			to_bhv->request=track_no_request;
		}
		break;
	
		case track_request_startforward :
		{
			track->reverse=0;
			Start_Track_Playing(track);

			to_bhv->request=track_no_request;
		}
		break;

		case track_request_startbackward :
		{
			track->reverse=1;
			Start_Track_Playing(track);

			to_bhv->request=track_no_request;
		}
		break;
		
		case track_request_stop :
		{
 			Stop_Track_Playing(track);
			
			to_bhv->request=track_no_request;
		}
		break;

		default: ;
	}

	// A carrying track that isn't playing still gives the dynamics its frame, one that stays where it is: its riders feel it stop the frame it
	// stops (track_carry.h rule 6: the track's velocity at them drops to nothing, and what they had throws them on) and start the frame it
	// starts. It passes no points (carryStill)
	if (!track->playing)
	{
		if (to_bhv->carriesRiders && sbptr->SBdptr)
		{
			to_bhv->carryToPosition = sbptr->DynPtr->Position;
			to_bhv->carryToMat = sbptr->DynPtr->OrientMat;
			to_bhv->carryStill = TRUE;
			to_bhv->carryReady = TRUE;
		}

		return;
	}

	current_section=track->current_section;
	reversing=track->reverse;

	Update_Track_Position(track);

	// A track that carries its riders goes back to where it was, and where the track put it is kept for the dynamics, which take it there in
	// small steps, carrying what stands on it and pushing what it meets (dynamics.cpp, MoveCarryingTrack; avpx_ride.h). The dynamics move
	// only what has a display block, so one out of sight is put where the track says, as stock, carrying nothing there
	// A carrying track with no display block yet waits where it is, for its first 30 frames at most (half a second): the level's first frame
	// has none (the view makes it after the behaviours run), and a move then would carry nothing, leaving the riders a step back (Drake's
	// runs: about 120 mm, enough for a rider standing at the back wall to be hit by it). Once it has one, or the wait is over, it runs as the
	// track says, seen or not
	if (to_bhv->carriesRiders)
	{
		if (sbptr->SBdptr)
		{
			to_bhv->carryWaitFrames = 0;
		}
		else if (to_bhv->carryWaitFrames > 0)
		{
			to_bhv->carryWaitFrames--;
			*track = to_bhv->carryHeld;
			sbptr->DynPtr->Position = carryFrom;
			sbptr->DynPtr->OrientMat = carryFromMat;
		}
	}

	if (to_bhv->carriesRiders && sbptr->SBdptr)
	{
		DYNAMICSBLOCK *const carrier = sbptr->DynPtr;

		to_bhv->carryToPosition = carrier->Position;
		to_bhv->carryToMat = carrier->OrientMat;
		to_bhv->carryStill = FALSE;
		to_bhv->carryReady = TRUE;
		carrier->Position = carryFrom;
		carrier->OrientMat = carryFromMat;
	}

	// A carrying track's passed points wait for the dynamics: a crush puts its place on its track back, and the next frame would pass the same
	// point again, so its targets hear of a point only once the move that passed it is kept (dynamics.cpp, MoveCarryingTrack; Drake's review)
	if (to_bhv->carriesRiders && sbptr->SBdptr)
	{
		to_bhv->carryPointsSection = current_section;
		to_bhv->carryPointsReversing = reversing;
		return;
	}

	TrackObject_NotifyPassedPoints(to_bhv, current_section, reversing);
}

// See bh_track.h. The stock code, moved here from TrackObjectBehaveFun so a carrying track can call it once its move is kept
void TrackObject_NotifyPassedPoints(TRACK_OBJECT_BEHAV_BLOCK *to_bhv, int current_section, int reversing)
{
	TRACK_CONTROLLER *track = to_bhv->to_track;

	if (!track)
	{
		return;
	}

	if(to_bhv->special_track_points)
	{
		//see which track points the track has gone through, and notify the
		//targets for those points
		
		/*
		if(reversing)
		{
			while(current_section!=track->current_section)
			{
				NotifyTargetsForTrackPoint(to_bhv,current_section,1);
				current_section--;
				if(current_section<0)
				{
					//looped to end , so passed last point
					current_section=track->num_sections-1;
					NotifyTargetsForTrackPoint(to_bhv,track->num_sections,1);
				}
			}
			if(current_section==0 && !track->playing)
			{
				//stopped at start , so passed point 0
				NotifyTargetsForTrackPoint(to_bhv,0,1);
			}
		}
		else
		{
			while(current_section!=track->current_section)
			{
				NotifyTargetsForTrackPoint(to_bhv,current_section+1,0);
				current_section++;
				if(current_section>=track->num_sections)
				{
					//looped to start , so passed first point
					current_section=0;
					NotifyTargetsForTrackPoint(to_bhv,0,0);
				}
			}
			if(current_section==(track->num_sections-1) && !track->playing)
			{
				//stopped at end , so passed last point
				NotifyTargetsForTrackPoint(to_bhv,track->num_sections,0);
			}
		
		}
		*/
		while(reversing!=track->reverse || current_section!=track->current_section)
		{
			if(reversing)
			{
				NotifyTargetsForTrackPoint(to_bhv,current_section,1);
				current_section--;
				if(current_section<0)
				{
					if(track->loop)
					{
						//looped to end , so passed last point
						current_section=track->num_sections-1;
						NotifyTargetsForTrackPoint(to_bhv,track->num_sections,1);
					}
					else
					{
						current_section=0;
						reversing=0;
					}


				}
				
			}
			else
			{
				NotifyTargetsForTrackPoint(to_bhv,current_section+1,0);
				current_section++;
				if(current_section>=track->num_sections)
				{
					if(track->loop)
					{
						//looped to start , so passed first point
						current_section=0;
						NotifyTargetsForTrackPoint(to_bhv,0,0);
					}
					else
					{
						current_section=track->num_sections-1;
						reversing=1;
					}


				}
			}
		}
		if(!track->playing)
		{
			if(track->reverse)
			{
				//stopped at end , so passed last point
				NotifyTargetsForTrackPoint(to_bhv,track->num_sections,0);
			}
			else
			{
				//stopped at start , so passed point 0
				NotifyTargetsForTrackPoint(to_bhv,0,1);
			}

		}
	}
	

}


void TrackObjectIsDamaged(STRATEGYBLOCK *sbPtr, DAMAGE_PROFILE *damage, int multiple)
{
	TRACK_OBJECT_BEHAV_BLOCK* to_bhv = static_cast<TRACK_OBJECT_BEHAV_BLOCK*>(sbPtr->SBdataptr);
	LOCALASSERT(to_bhv);

	// A network game keeps every machine's track objects in step by their place in the list of strategies, so outside the
	// mode that plays as single player does, they can't be broken at all. In that mode the host decides, as it does for other
	// breakable things, and a machine that hits one tells the host.
	switch (NetBreakableHitGoes(AvP.Network != I_No_Network, SameAsSinglePlayer(), AvP.Network == I_Peer, InanimateDamageFromNetHost != 0))
	{
		case kNetHitIsIgnored:
			return;

		case kNetHitGoesToTheHost:
			AddNetMsg_InanimateObjectDamaged(sbPtr, damage, multiple);
			return;

		case kNetHitCounts:
			break;
	}

	if (to_bhv->broken)
	{
		return;
	}
		
	if (!to_bhv->Indestructable)
	{
		
		if(sbPtr->SBDamageBlock.Health <= 0) 
		{
			
			//notify target of destruction
			if(to_bhv->destruct_target_sbptr)
			{
				RequestState(to_bhv->destruct_target_sbptr,to_bhv->destruct_target_request,0);
			}
				
			MakeFragments(sbPtr);

			if (AvP.Network == I_No_Network)
			{
				DestroyAnyStrategyBlock(sbPtr);
				return;
			}

			// Taking it off the list would put the later ones out of step with the other machines. So it stays on the list:
			// nobody can see it or hit it, and it never moves again.
			if (AvP.Network == I_Host)
			{
				AddNetMsg_InanimateObjectDestroyed(sbPtr);
			}

			to_bhv->broken = TRUE;
			Stop_Track_Playing(to_bhv->to_track);
			sbPtr->maintainVisibility = 0;

			if (sbPtr->SBdptr)
			{
				MakeObjectFar(sbPtr);
			}
		}
	}
}

#define TRACKSYNCH_ON_FORWARD 0
#define TRACKSYNCH_OFF_FORWARD 1
#define TRACKSYNCH_ON_REVERSE 2
#define TRACKSYNCH_OFF_REVERSE 3

int TrackObjectGetSynchData(STRATEGYBLOCK* sbPtr)
{
	TRACK_OBJECT_BEHAV_BLOCK* to_bhv = static_cast<TRACK_OBJECT_BEHAV_BLOCK*>(sbPtr->SBdataptr);
	LOCALASSERT(to_bhv);

	if(to_bhv->to_track->playing)	
	{
		if(to_bhv->to_track->reverse)
			return TRACKSYNCH_ON_REVERSE;
		else
			return TRACKSYNCH_ON_FORWARD;
	}
	else
	{
		if(to_bhv->to_track->reverse)
			return TRACKSYNCH_OFF_REVERSE;
		else
			return TRACKSYNCH_OFF_FORWARD;
	}
}


void TrackObjectSetSynchData(STRATEGYBLOCK* sbPtr,int status)
{
	TRACK_OBJECT_BEHAV_BLOCK* to_bhv = static_cast<TRACK_OBJECT_BEHAV_BLOCK*>(sbPtr->SBdataptr);
	LOCALASSERT(to_bhv);
	
	if(to_bhv->TimeUntilNetSynchAllowed>0)
	{
		//ignore this attempt to synch the switch
		return;
	}

	if (to_bhv->broken)
	{
		return;
	}

	if(to_bhv->to_track->playing)
	{
		//don't bother stopping moving tracks;
		return;
	}

	switch(status)
	{
		case TRACKSYNCH_ON_FORWARD :
			to_bhv->request=track_request_startforward;
			break;

		case TRACKSYNCH_OFF_FORWARD :
			if(to_bhv->to_track->reverse && !to_bhv->to_track->loop)
			{
				//track is at the end , but should be at the start
				to_bhv->request=track_request_startbackward;
			}
			break;

		case TRACKSYNCH_ON_REVERSE :
			to_bhv->request=track_request_startbackward;
			break;

		case TRACKSYNCH_OFF_REVERSE :
			if(!to_bhv->to_track->reverse && !to_bhv->to_track->loop)
			{
				//track is at the start , but should be at the end
				to_bhv->request=track_request_startforward;
			}
			break;

	}
}



/*--------------------**
** Loading and Saving **
**--------------------*/
#include "savegame.h"
#include "save_checks.h"   // Save_PutDamageBlock (added 2026-12-22 for the AvP port)
typedef struct track_object_save_block
{
	SAVE_BLOCK_STRATEGY_HEADER header;

	BOOL Indestructable;
	TRACK_OBJECT_REQUEST_STATE request;

	//strategyblock stuff
	int integrity;
	DAMAGEBLOCK SBDamageBlock;

}TRACK_OBJECT_SAVE_BLOCK;
static_assert(sizeof(TRACK_OBJECT_SAVE_BLOCK) == 48, "TRACK_OBJECT_SAVE_BLOCK is kept in a file or sent over the network: its size is part of the format");

//defines for load/save macros
#define SAVELOAD_BLOCK block
#define SAVELOAD_BEHAV to_bhv

void LoadStrategy_TrackObject(SAVE_BLOCK_STRATEGY_HEADER* header)
{
	STRATEGYBLOCK* sbPtr;
	TRACK_OBJECT_BEHAV_BLOCK *to_bhv;
	TRACK_OBJECT_SAVE_BLOCK* block = (TRACK_OBJECT_SAVE_BLOCK*) header; 

	//check the size of the save block
	if(header->size!=sizeof(*block)) return;

	//find the existing strategy block
	sbPtr = FindSBWithName(header->SBname);
	if(!sbPtr) return;

	//make sure the strategy found is of the right type
	if(sbPtr->I_SBtype != I_BehaviourTrackObject) return;

	to_bhv = (TRACK_OBJECT_BEHAV_BLOCK*)sbPtr->SBdataptr;

	//start copying stuff
	
	COPYELEMENT_LOAD(Indestructable)
	COPYELEMENT_LOAD(request)

	sbPtr->integrity = block->integrity;
	sbPtr->SBDamageBlock = block->SBDamageBlock;

	//load the track position
	if(to_bhv->to_track)
	{
		SAVE_BLOCK_HEADER* track_header = GetNextBlockIfOfType(SaveBlock_Track);
		if(track_header)
		{
			LoadTrackPosition(track_header,to_bhv->to_track);
		}
	}
	
}

void SaveStrategy_TrackObject(STRATEGYBLOCK* sbPtr)
{
	TRACK_OBJECT_SAVE_BLOCK* block; 
	TRACK_OBJECT_BEHAV_BLOCK *to_bhv;
	
	to_bhv = (TRACK_OBJECT_BEHAV_BLOCK*)sbPtr->SBdataptr;

	GET_STRATEGY_SAVE_BLOCK(TRACK_OBJECT_SAVE_BLOCK,block,sbPtr);

	//start copying stuff
	
	COPYELEMENT_SAVE(Indestructable)
	COPYELEMENT_SAVE(request)
	
	block->integrity = sbPtr->integrity;
	Save_PutDamageBlock(&block->SBDamageBlock, &sbPtr->SBDamageBlock);   // member by member: no bit that isn't one reaches the file (save_checks.h, added 2026-12-22 for the AvP port)

	//save the track position
	if(to_bhv->to_track)
	{
		SaveTrackPosition(to_bhv->to_track);
	}

}
