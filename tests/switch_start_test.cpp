// The test of how a switch starts: the fields a switch moving along its track goes back to when the track stops (avpx/game/level-objects/bh_binary_switch.cpp,
// avpx/game/level-objects/bh_link_switch.cpp). Written 2026-12-06 for the AvP port.
//
// WHY
//
// While a switch moves along its track, it keeps the mode and the state it goes back to when the track stops, and, for a binary switch,
// the request it sends its targets then (mode_store, new_state, new_request). Only a move wrote them. A link switch also keeps whether
// its last frame had an "on" request (triggered_last), which nothing wrote before its first frame. A switch's block comes from malloc,
// which leaves whatever the memory held. A level file can start a switch "moving" (mode 3) with a track: on its first frame the switch
// finds its track stopped, copies the unwritten mode and state into its own, and a binary switch sends its targets a request whenever
// the unwritten one isn't -1. C++ leaves reading a value nothing wrote undefined. None of the 2,059 switches in the game's own levels
// (the 93 level files of the game on Steam, surveyed 2026-12-06) starts in mode 3.
//
// WHAT IT TESTS
//
// The game's own BinarySwitchBehaveInit and LinkSwitchBehaveInit, each given a block filled with a pattern, then one frame of the game's
// own BinarySwitchBehaveFun and LinkSwitchBehaveFun, with stand-ins for the rest of the game below. Each pattern is tried: 0xA5 in every
// byte, and 0.
// - After Init, every one of those fields is the start a switch that has never moved has: the mode and the state it goes back to are
//   its own, its request is -1 (none), and a link switch's last frame had no "on" request.
// - A binary switch the level starts moving, with a track and a target, off and then on: after its first frame its mode is still
//   moving and its state is the one it started with, and it has sent its target nothing.
// - A link switch the level starts moving, with a track: after its first frame its mode is still moving, and its state the one it
//   started with.
// - A link switch whose first frame has an "on" request takes it, as a switch that had no "on" request the frame before does.
// - The controls, which passed before the fix too: a binary switch that starts as a timer (mode 0), with no track, keeps its mode and
//   state over its first frame and sends nothing.
//
// HOW IT RUNS
//
// tests/build.ps1 compiles this with tests/switch_start_test.args, which builds the two switch files with it, and the program gives back
// a non-zero result if any check failed. It builds the game's own avpx/game/weather-water/water_rings.cpp too, never a stand-in for it: each switch's
// frame begins with WaterRings_StaticFrameBegins (water_rings.h), which does nothing to a switch with no dynamics, as every switch here
// is. (Modified 2026-12-06 for the AvP port: water_rings.cpp built with it, since the switches call it.)

#include "3dc.h"
#include "inline.h"
#include "module.h"
#include "strategy_def.h"
#include "gamedef.h"
#include "bh_types.h"
#include "io.h"
#include "bh_binary_switch.h"
#include "bh_link_switch.h"
#include "dynblock.h"
#include "dynamics.h"
#include "pldghost.h"
#include "pmove.h"
#include "pvisible.h"
#include "plat_shp.h"
#include "psnd.h"
#include "inventory.h"
#include "near_wake_game.h"
#include "stock_flags.h"
#include "savegame.h"
#include "save_checks.h"
#include "track.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int checks = 0;
static int failures = 0;

static void Check(bool good, char const *what)
{
	checks++;

	if (!good)
	{
		failures++;
		printf("  FAILED  %s\n", what);
	}
	else
	{
		printf("  ok  %s\n", what);
	}
}

// ---- the stand-ins for the rest of the game ----

// The byte every block AllocMem gives out is filled with, as malloc leaves memory holding whatever it held
static unsigned char pattern = 0xA5;

void *AllocMem(size_t size)
{
	void *const block = malloc(size);

	if (block)
	{
		memset(block, pattern, size);
	}

	return block;
}

// How many requests the switches have sent their targets
static int requestsSent = 0;

void RequestState(STRATEGYBLOCK *, int, STRATEGYBLOCK *)
{
	requestsSent++;
}

// A track that is asked to move on reaches its end at once and stops, as a track that doesn't loop does at its end
void Update_Track_Position(TRACK_CONTROLLER *track)
{
	track->playing = 0;
}

void Start_Track_Playing(TRACK_CONTROLLER *track)
{
	track->playing = 1;
}

// Everyone has the clearance, and no switch here asks for any
int ReturnPlayerSecurityClearance(STRATEGYBLOCK *, unsigned int)
{
	return 1;
}

// None of these switches has a shape, a place, a sound or a walk-in box, and nothing here is saved or loaded, so none of these is reached
SHAPEHEADER *GetShapeData(int) { return 0; }
TXANIMHEADER *GetTxAnimHeaderFromShape(TXACTRLBLK *, int) { return 0; }
int *GetTxAnimArrayZ(int, int) { return 0; }
int Request_PolyFlags(void *) { return 0; }
void CreateEulerMatrix(EULER *, MATRIXCH *) {}
void TransposeMatrixCH(MATRIXCH *) {}
void Sound_Play(SOUNDINDEX, char *, ...) {}
STRATEGYBLOCK *FindSBWithName(char *) { return 0; }
void LinkMisses_SwitchWentOnOrOff(STRATEGYBLOCK *, char const *) {}
bool Save_TextureSequenceIsValid(const int *, int) { return false; }
SAVE_BLOCK_HEADER *GetNextBlockIfOfType(SAVE_BLOCK_TYPE) { return 0; }
void *GetPointerForSaveBlock(unsigned int) { return 0; }
void LoadTrackPosition(struct save_block_header *, TRACK_CONTROLLER *) {}
void SaveTrackPosition(TRACK_CONTROLLER *) {}
bool NearWake_ThisMachineRunsNpcs(void) { return false; }
void NearWake_FindSleepers(STRATEGYBLOCK *, VECTORCH const *, VECTORCH const *, NearWakeSleepers *) {}
bool NearWake_BoxOnlyOpensTheWay(STRATEGYBLOCK *, NearWakeSleeper const &) { return false; }
bool NearWake_InTheRoomOrInView(NearWakeSleeper const &, MODULE *) { return false; }
void NearWake_SayBoxSetOff(NearWakeSleeper const &, double) {}
void NearWake_WakeItAlone(STRATEGYBLOCK *, NearWakeSleeper const &, double) {}

int NearWakeOn = 0;
int NormalFrameTime = 0;
int RealFrameTime = 0;
int NumActiveStBlocks = 0;
STRATEGYBLOCK *ActiveStBlockList[1] = { 0 };
AVP_GAME_DESC AvP;
DISPLAYBLOCK *Player = 0;
int memoryInitialisationFailure = 0;

// ---- the switches ----

// One section of track, stopped at its start, as the level loader leaves a switch's track (object_setup.cpp, add_binswitch)
struct OneTrack
{
	TRACK_SECTION_DATA section;
	TRACK_CONTROLLER track;

	OneTrack()
	{
		memset(&section, 0, sizeof(section));
		memset(&track, 0, sizeof(track));
		section.time_for_section = 65536;
		track.num_sections = 1;
		track.sections = &section;
	}
};

// A binary switch made by the game's Init from what the level loader gives it, with one target, and its block's first frame. Gives back
// the block, after that frame.
static BINARY_SWITCH_BEHAV_BLOCK *BinarySwitch(STRATEGYBLOCK *sb, STRATEGYBLOCK *target, int mode, bool startsOn, TRACK_CONTROLLER *track,
	BINARY_SWITCH_BEHAV_BLOCK *afterInit)
{
	static SBNAMEBLOCK targetName;
	static int requestMessage = 1;
	BIN_SWITCH_TOOLS_TEMPLATE made;

	memset(&made, 0, sizeof(made));
	made.mode = mode;
	made.num_targets = 1;
	made.target_names = &targetName;
	made.request_messages = &requestMessage;
	made.shape_num = -1;
	made.track = track;
	made.starts_on = startsOn ? 1 : 0;

	memset(sb, 0, sizeof(*sb));
	BINARY_SWITCH_BEHAV_BLOCK *const block = (BINARY_SWITCH_BEHAV_BLOCK *)BinarySwitchBehaveInit(&made, sb);

	if (!block)
	{
		return 0;
	}

	*afterInit = *block;

	// the target, as the game finds it by its name once every block is made
	block->bs_targets[0] = target;
	sb->SBdataptr = block;
	sb->I_SBtype = I_BehaviourBinarySwitch;
	BinarySwitchBehaveFun(sb);
	return block;
}

// A link switch made by the game's Init from what the level loader gives it, with no targets and no linked switches. Gives back the
// block, before its first frame.
static LINK_SWITCH_BEHAV_BLOCK *LinkSwitch(STRATEGYBLOCK *sb, int mode, bool startsOn, TRACK_CONTROLLER *track)
{
	LINK_SWITCH_TOOLS_TEMPLATE made;

	memset(&made, 0, sizeof(made));
	made.rest_state = startsOn ? TRUE : FALSE;
	made.mode = mode;
	made.shape_num = -1;
	made.track = track;

	memset(sb, 0, sizeof(*sb));
	LINK_SWITCH_BEHAV_BLOCK *const block = (LINK_SWITCH_BEHAV_BLOCK *)LinkSwitchBehaveInit(&made, sb);

	if (block)
	{
		sb->SBdataptr = block;
		sb->I_SBtype = I_BehaviourLinkSwitch;
	}

	return block;
}

static void TestBinarySwitches()
{
	for (int on = 0; on <= 1; on++)
	{
		printf("a binary switch the level starts moving, with a track, %s:\n", on ? "on" : "off");

		OneTrack track;
		STRATEGYBLOCK sb;
		STRATEGYBLOCK target;
		BINARY_SWITCH_BEHAV_BLOCK afterInit;
		memset(&target, 0, sizeof(target));
		requestsSent = 0;

		BINARY_SWITCH_BEHAV_BLOCK *const block = BinarySwitch(&sb, &target, I_bswitch_moving, on != 0, &track.track, &afterInit);

		Check(block != 0, "  Init makes it");

		if (!block)
		{
			continue;
		}

		Check(afterInit.mode_store == I_bswitch_moving && afterInit.new_state == on && afterInit.new_request == -1,
			"  after Init, the mode and state it goes back to are its own, and its request is -1");
		Check(block->bs_mode == I_bswitch_moving, "  after its first frame, its mode is still moving");
		Check(block->state == on, "  and its state is the one it started with");
		Check(requestsSent == 0, "  and it has sent its target nothing");
		free(block->target_names);
		free(block->request_messages);
		free(block->bs_targets);
		free(block);
	}

	puts("the control, a binary switch that starts as a timer, off, with no track:");
	{
		STRATEGYBLOCK sb;
		STRATEGYBLOCK target;
		BINARY_SWITCH_BEHAV_BLOCK afterInit;
		memset(&target, 0, sizeof(target));
		requestsSent = 0;

		BINARY_SWITCH_BEHAV_BLOCK *const block = BinarySwitch(&sb, &target, I_bswitch_timer, false, 0, &afterInit);
		Check(block != 0 && block->bs_mode == I_bswitch_timer && block->state == 0 && requestsSent == 0,
			"  after its first frame, it is still a timer, off, and has sent nothing");

		if (block)
		{
			free(block->target_names);
			free(block->request_messages);
			free(block->bs_targets);
			free(block);
		}
	}
}

static void TestLinkSwitches()
{
	for (int on = 0; on <= 1; on++)
	{
		printf("a link switch the level starts moving, with a track, %s:\n", on ? "on" : "off");

		OneTrack track;
		STRATEGYBLOCK sb;
		LINK_SWITCH_BEHAV_BLOCK *const block = LinkSwitch(&sb, I_lswitch_moving, on != 0, &track.track);

		Check(block != 0, "  Init makes it");

		if (!block)
		{
			continue;
		}

		Check(block->mode_store == I_lswitch_moving && block->new_state == on && block->new_request == -1 && block->triggered_last == FALSE,
			"  after Init, the mode and state it goes back to are its own, its request is -1, and its last frame had no \"on\" request");
		LinkSwitchBehaveFun(&sb);
		Check(block->ls_mode == I_lswitch_moving, "  after its first frame, its mode is still moving");
		Check(block->state == on, "  and its state is the one it started with");
		free(block);
	}

	puts("a link switch that waits, off, with no track, whose first frame has an \"on\" request:");
	{
		STRATEGYBLOCK sb;
		LINK_SWITCH_BEHAV_BLOCK *const block = LinkSwitch(&sb, I_lswitch_wait, false, 0);

		Check(block != 0, "  Init makes it");

		if (block)
		{
			block->request = linkswitch_request_on;
			LinkSwitchBehaveFun(&sb);
			Check(block->triggered_last == TRUE, "  it takes the request, as a switch with no \"on\" request the frame before does");
			free(block);
		}
	}
}

int main()
{
	unsigned char const patterns[] = { 0xA5, 0 };

	for (unsigned char const each : patterns)
	{
		pattern = each;
		printf("---- every block filled with 0x%02X ----\n", each);
		TestBinarySwitches();
		TestLinkSwitches();
	}

	printf("%d checks, %d failed\n", checks, failures);
	return failures ? 1 : 0;
}
