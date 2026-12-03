// Modified 2026-11-06 by Melanikus for the AvP port:
//   a track object can be broken in a network game, and then it stays on the list of strategies and does nothing more
// Modified 2026-12-02 by Melanikus (Dietrich) for the AvP port:
//   carriesRiders: a track object a mapper flagged in Open Inteng (AVPXDATA's AVPXRIDE) carries what stands on it and pushes what it meets
//   (track_carry.h)
#ifndef _bh_track_h_
#define _bh_track_h_ 1

#include "track.h"

extern void* TrackObjectBehaveInit(void* bhdata, STRATEGYBLOCK* sbptr);
extern void  TrackObjectBehaveFun(STRATEGYBLOCK* sbptr);
extern void  TrackObjectIsDamaged(STRATEGYBLOCK *sbPtr, DAMAGE_PROFILE *damage, int multiple);

extern int TrackObjectGetSynchData(STRATEGYBLOCK* sbptr);
extern void TrackObjectSetSynchData(STRATEGYBLOCK* sbptr,int status);

typedef enum track_object_req_states
{
	track_no_request,
	track_request_start,
	track_request_stop,
	track_request_startforward,
	track_request_startbackward,
}TRACK_OBJECT_REQUEST_STATE;



#ifndef TrackRequestFlag_ActiveForward
	#define TrackRequestFlag_ActiveForward 0x00000001
	#define TrackRequestFlag_ActiveBackward 0x00000002
	#define TrackRequestFlag_OppositeBackward 0x00000004
#endif
typedef struct track_point_target 
{

	char target_name [SB_NAME_LENGTH];
	STRATEGYBLOCK * target_sbptr;
	int request;
	int flags;

}TRACK_POINT_TARGET;

typedef struct special_track_point
{
	int track_point_no;
	int num_targets;
	
	TRACK_POINT_TARGET* targets;

}SPECIAL_TRACK_POINT;

typedef struct track_object_behav_block
{
	AVP_BEHAVIOUR_TYPE bhvr_type;
	BOOL Indestructable;

	TRACK_CONTROLLER* to_track;

	TRACK_OBJECT_REQUEST_STATE request;

	TXACTRLBLK *to_tac;//for objects with anims on them

	int num_special_track_points;
	SPECIAL_TRACK_POINT* special_track_points;

	int destruct_target_request;
	char destruct_target_ID[SB_NAME_LENGTH];
	STRATEGYBLOCK* destruct_target_sbptr;

	int TimeUntilNetSynchAllowed;

	BOOL broken; // broken in a network game: it stays on the list of strategies, and does nothing more
	BOOL carriesRiders; // flagged to carry its riders (track_carry.h): it moves like a platform lift, its teleport each frame made a move the dynamics sweep
	// a carrying track's frame (bh_track.cpp, then dynamics.cpp MoveCarryingTrack): where its track put it, whether that is this frame's, and its
	// place on its track as the frame began, put back when it crushes something, so it holds still as a platform lift does and never runs ahead
	VECTORCH carryToPosition;
	MATRIXCH carryToMat;
	BOOL carryReady;
	// the frame is a still one: the track isn't playing, and stays where it is. The dynamics still take it, so its riders feel it stop and start
	// (track_carry.h rule 6), but it passes no points
	BOOL carryStill;
	TRACK_CONTROLLER carryHeld;
	// where it was on its track as the frame began (section, reversing): the points it passes are told from there once the dynamics keep its
	// move, never for a frame a crush puts back (TrackObject_NotifyPassedPoints)
	int carryPointsSection;
	int carryPointsReversing;
	// frames a carrying track still waits on its track for its display block (bh_track.cpp): the level's first frame has none, and a track
	// moved then carries nothing (Drake's runs: every rider started a step, about 120 mm, back in the trolley)
	int carryWaitFrames;
	// the track's own time since the level began, in the game's time (65536 a second), held at about four hours: rule 5's first second
	int carryTime;
}TRACK_OBJECT_BEHAV_BLOCK;


typedef struct track_object_tools_template
{
	char nameID[SB_NAME_LENGTH];
	int shape_num;
	
	TRACK_CONTROLLER* track;

	VECTORCH position;
	EULER orientation;

	int num_special_track_points;
	SPECIAL_TRACK_POINT* special_track_points;


	int integrity; // 0-20 (>20 = indestructable)
	int destruct_target_request;
	char destruct_target_ID[SB_NAME_LENGTH];

	// FALSE as a level loads it (add_trackobject); TRUE only for one the level's AVPXRIDE record flags, in single player (AvPxData_ReadLevel)
	BOOL carriesRiders;

}TRACK_OBJECT_TOOLS_TEMPLATE;

// The points of its track a track object passed this frame, from where it was on its track (section, reversing) to where it is now: their
// targets are told. A carrying track's dynamics call it once its move is kept (dynamics.cpp, MoveCarryingTrack); every other track's behaviour
extern void TrackObject_NotifyPassedPoints(TRACK_OBJECT_BEHAV_BLOCK *to_bhv, int current_section, int reversing);

// Forgets who stood on which carrying track (dynamics.cpp, track_carry.h rule 5), as a level sets up its track objects: the record names
// strategy blocks, which a new level reuses
extern void CarryingTrack_ForgetWhoStood();

#endif
