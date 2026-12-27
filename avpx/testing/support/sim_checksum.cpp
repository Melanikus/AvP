// The sim's checksum: the game's world read into sim_checksum.h's sums, and the control's nudge. See sim_checksum.h for what it counts and
// why. Added 2026-12-03 for the AvP port.
#include "3dc.h"
#include "inline.h"
#include "module.h"
#include "strategy_def.h"
#include "gamedef.h"
#include "logstring.h"
#include "bh_types.h"
#include "dynblock.h"
#include "bh_alien.h"
#include "bh_marine.h"
#include "bh_predator.h"
#include "bh_xeno.h"
#include "bh_agun.h"
#include "fast_random.h"
#include "sim_checksum.h"

#include <stdio.h>
#include <string>

// How many frames the game has drawn
extern int GlobalFrameCounter;
extern char LevelName[];   // winmain.cpp: the level being played, by the name it was loaded by
extern int CurrentLightAtPlayer;   // player.cpp: the light at the player, worked out in the tick

// Every how many frames the checksum is written to the log; 0 for never
int SimChecksum_Every = 0;
// The frame at which the control moves one thing 1 mm, to show the checksum notices; 0 for none
int SimChecksum_NudgeAt = 0;
// The frame at which every active thing gets a line of its own in the log; 0 for none
int SimChecksum_ListAt = 0;

// What the checksum keeps for itself: telling the player apart, reading a creature's state, the control and the list
namespace
{
	// Whether this thing is the player, whatever species they play
	bool IsThePlayer(const STRATEGYBLOCK *block)
	{
		return block->I_SBtype == I_BehaviourMarinePlayer || block->I_SBtype == I_BehaviourPredatorPlayer ||
			block->I_SBtype == I_BehaviourAlienPlayer;
	}

	// The state a creature's behaviour is in, for the kinds that have one; false for anything else. The data behind SBdataptr is the kind's
	// own status block, as the kind's behaviour makes it (bh_alien.cpp and the rest).
	bool BehaviourStateOf(const STRATEGYBLOCK *block, int32_t *state)
	{
		if (!block->SBdataptr)
		{
			return false;
		}

		switch (block->I_SBtype)
		{
		case I_BehaviourAlien:
			*state = (int32_t)((const ALIEN_STATUS_BLOCK *)block->SBdataptr)->BehaviourState;
			return true;
		case I_BehaviourMarine:
			*state = (int32_t)((const MARINE_STATUS_BLOCK *)block->SBdataptr)->behaviourState;
			return true;
		case I_BehaviourPredator:
			*state = (int32_t)((const PREDATOR_STATUS_BLOCK *)block->SBdataptr)->behaviourState;
			return true;
		case I_BehaviourXenoborg:
			*state = (int32_t)((const XENO_STATUS_BLOCK *)block->SBdataptr)->behaviourState;
			return true;
		case I_BehaviourAutoGun:
			*state = (int32_t)((const AUTOGUN_STATUS_BLOCK *)block->SBdataptr)->behaviourState;
			return true;
		default:
			return false;
		}
	}

	// Every active thing, into the four parts
	SimChecksumParts SumTheWorld()
	{
		SimChecksumParts parts = SimChecksum_Empty();

		for (int i = 0; i < NumActiveStBlocks; i++)
		{
			const STRATEGYBLOCK *const block = ActiveStBlockList[i];

			if (!block)
			{
				continue;
			}

			parts.blocks++;

			parts.positions = SimChecksum_AddNumber(parts.positions, (int32_t)block->I_SBtype);
			parts.positions = SimChecksum_Add(parts.positions, block->SBname, SB_NAME_LENGTH);

			if (const DYNAMICSBLOCK *const body = block->DynPtr)
			{
				int32_t const numbers[] = { body->Position.vx, body->Position.vy, body->Position.vz, body->OrientEuler.EulerX,
					body->OrientEuler.EulerY, body->OrientEuler.EulerZ, body->LinVelocity.vx, body->LinVelocity.vy, body->LinVelocity.vz };

				for (int32_t const number : numbers)
				{
					parts.positions = SimChecksum_AddNumber(parts.positions, number);
				}
			}

			parts.health = SimChecksum_AddNumber(parts.health, block->SBDamageBlock.Health);
			parts.health = SimChecksum_AddNumber(parts.health, block->SBDamageBlock.Armour);
			parts.health = SimChecksum_AddNumber(parts.health, block->SBDamageBlock.IsOnFire ? 1 : 0);
			parts.health = SimChecksum_AddNumber(parts.health, block->integrity);

			int32_t state = 0;
			parts.behaviour = SimChecksum_AddNumber(parts.behaviour, (int32_t)block->I_SBtype);

			if (BehaviourStateOf(block, &state))
			{
				parts.behaviour = SimChecksum_AddNumber(parts.behaviour, state);
			}

			// An NPC marine's lamp, which he decides from the light where he stands (sim_checksum.h)
			if (block->I_SBtype == I_BehaviourMarine && block->SBdataptr)
			{
				parts.behaviour = SimChecksum_AddNumber(parts.behaviour, ((const MARINE_STATUS_BLOCK *)block->SBdataptr)->lampOn);
			}
		}

		// The light at the player, once (sim_checksum.h)
		parts.behaviour = SimChecksum_AddNumber(parts.behaviour, CurrentLightAtPlayer);

		uint8_t randomState[kFastRandomStateBytes];
		size_t const randomBytes = FastRandom_StateBytes(randomState, sizeof(randomState));
		parts.random = SimChecksum_Add(parts.random, randomState, randomBytes);

		return parts;
	}

	// -simlist: one line a thing, for every active thing, in the list's own order. A name comes from the level file, so what is printed of it is only letters, digits and a few
	// marks: anything else shows as a ?.
	void ListTheWorld()
	{
		for (int i = 0; i < NumActiveStBlocks; i++)
		{
			const STRATEGYBLOCK *const block = ActiveStBlockList[i];

			if (!block)
			{
				continue;
			}

			char name[SB_NAME_LENGTH + 1] = { 0 };

			for (int at = 0; at < SB_NAME_LENGTH && block->SBname[at]; at++)
			{
				char const letter = block->SBname[at];

				name[at] = ((letter >= '0' && letter <= '9') || (letter >= 'A' && letter <= 'Z') || (letter >= 'a' && letter <= 'z') || letter == '_' || letter == '-') ? letter : '?';
			}

			char line[420] = { 0 };
			char stateWords[40] = { 0 };
			int32_t state = 0;

			if (BehaviourStateOf(block, &state))
			{
				snprintf(stateWords, sizeof(stateWords), " state %d", (int)state);
			}

			if (const DYNAMICSBLOCK *const body = block->DynPtr)
			{
				snprintf(line, sizeof(line), "sim list: frame %d thing %d kind %d name %s at %d %d %d facing %d %d %d moving %d %d %d matrix %d %d %d %d %d %d %d %d %d%s", GlobalFrameCounter, i, (int)block->I_SBtype, name,
					(int)body->Position.vx, (int)body->Position.vy, (int)body->Position.vz, (int)body->OrientEuler.EulerX, (int)body->OrientEuler.EulerY, (int)body->OrientEuler.EulerZ,
					(int)body->LinVelocity.vx, (int)body->LinVelocity.vy, (int)body->LinVelocity.vz,
					(int)body->OrientMat.mat11, (int)body->OrientMat.mat12, (int)body->OrientMat.mat13, (int)body->OrientMat.mat21, (int)body->OrientMat.mat22, (int)body->OrientMat.mat23,
					(int)body->OrientMat.mat31, (int)body->OrientMat.mat32, (int)body->OrientMat.mat33, stateWords);
			}
			else
			{
				snprintf(line, sizeof(line), "sim list: frame %d thing %d kind %d name %s with no body%s", GlobalFrameCounter, i, (int)block->I_SBtype, name, stateWords);
			}

			LogString(line);
		}
	}

	// THE CONTROL (-simnudge): the first active thing that isn't the player and has a body is moved 1 mm along x. Gives back its place in
	// the list, or -1 if there's none.
	int NudgeOne()
	{
		for (int i = 0; i < NumActiveStBlocks; i++)
		{
			STRATEGYBLOCK *const block = ActiveStBlockList[i];

			if (block && block->DynPtr && !IsThePlayer(block))
			{
				block->DynPtr->Position.vx += 1;
				return i;
			}
		}

		return -1;
	}
}

// Once a frame: on the control's frame moves one thing, on the list's frame lists every active thing, and every N frames writes the sum of the world to the log
void SimChecksum_Frame(void)
{
	if (SimChecksum_Every <= 0)
	{
		return;
	}

	if (SimChecksum_NudgeAt > 0 && GlobalFrameCounter == SimChecksum_NudgeAt)
	{
		int const nudged = NudgeOne();
		LogString(nudged >= 0 ? "sim checksum: the control moved thing " + std::to_string(nudged) + " of the active list 1 mm along x at frame " +
			std::to_string(GlobalFrameCounter) + " (-simnudge)" : "sim checksum: the control found nothing to move at frame " +
			std::to_string(GlobalFrameCounter) + " (-simnudge)");
	}

	if (SimChecksum_ListAt > 0 && GlobalFrameCounter == SimChecksum_ListAt)
	{
		ListTheWorld();
	}

	if (GlobalFrameCounter <= 0 || GlobalFrameCounter % SimChecksum_Every != 0)
	{
		return;
	}

	char line[256] = { 0 };

	if (SimChecksum_Line(line, sizeof(line), GlobalFrameCounter, LevelName, SumTheWorld()) > 0)
	{
		LogString(line);
	}
}
