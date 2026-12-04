// The sim's checksum: the game's world read into sim_checksum.h's sums, and the control's nudge. See sim_checksum.h for what it counts and
// why. Added 2026-12-03 for the AvP port.
#include "3dc.h"
#include "inline.h"
#include "module.h"
#include "strategy_def.h"
#include "gamedef.h"
#include "logString.h"
#include "bh_types.h"
#include "dynblock.h"
#include "bh_alien.h"
#include "bh_marine.h"
#include "bh_predator.h"
#include "bh_xeno.h"
#include "bh_agun.h"
#include "fast_random.h"
#include "sim_checksum.h"

#include <string>

extern int GlobalFrameCounter;
extern int CurrentLightAtPlayer;   // player.cpp: the light at the player, worked out in the tick

int SimChecksum_Every = 0;
int SimChecksum_NudgeAt = 0;
int SimChecksum_ThingsUpTo = 0;   // modified 2026-12-04 for the AvP port: -simchecksumthings (sim_checksum.h)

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

	// WHICH THING (-simchecksumthings, sim_checksum.h; modified 2026-12-04 for the AvP port): one line for each active thing, with the
	// numbers its part of the sums is made of, read the same way SumTheWorld reads them. A thing with no body says body 0 and zeros.
	// A kind with no behaviour state says state -1, and a thing that isn't an NPC marine says lamp -1.
	void SayEveryThing(int frame)
	{
		static_assert(SB_NAME_LENGTH == 8, "a name is 8 bytes, 16 hex digits on the line");

		for (int i = 0; i < NumActiveStBlocks; i++)
		{
			const STRATEGYBLOCK *const block = ActiveStBlockList[i];

			if (!block)
			{
				continue;
			}

			// The name, as hex, so a name with any bytes in it stays one word on the line
			char name[SB_NAME_LENGTH * 2 + 1] = { 0 };

			for (int b = 0; b < SB_NAME_LENGTH; b++)
			{
				snprintf(name + b * 2, 3, "%02x", (unsigned)(unsigned char)block->SBname[b]);
			}

			const DYNAMICSBLOCK *const body = block->DynPtr;
			int32_t state = -1;
			BehaviourStateOf(block, &state);
			int32_t const lamp = block->I_SBtype == I_BehaviourMarine && block->SBdataptr ? ((const MARINE_STATUS_BLOCK *)block->SBdataptr)->lampOn : -1;

			char line[512] = { 0 };
			int const written = snprintf(line, sizeof(line), "sim thing: frame %d index %d type %d name %s body %d at %d %d %d facing %d %d %d "
				"moving %d %d %d health %d armour %d fire %d integrity %d state %d lamp %d", frame, i, (int)block->I_SBtype, name, body ? 1 : 0,
				body ? body->Position.vx : 0, body ? body->Position.vy : 0, body ? body->Position.vz : 0,
				body ? body->OrientEuler.EulerX : 0, body ? body->OrientEuler.EulerY : 0, body ? body->OrientEuler.EulerZ : 0,
				body ? body->LinVelocity.vx : 0, body ? body->LinVelocity.vy : 0, body ? body->LinVelocity.vz : 0,
				(int)block->SBDamageBlock.Health, (int)block->SBDamageBlock.Armour, block->SBDamageBlock.IsOnFire ? 1 : 0, (int)block->integrity,
				(int)state, (int)lamp);

			// A line that didn't fit isn't written cut short, where it could be read as a different thing's numbers
			if (written > 0 && written < (int)sizeof(line))
			{
				LogString(line);
			}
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

	// Which thing (-simchecksumthings): every frame up to its last, whatever -simchecksum's every-N, after the nudge as the sums are
	if (GlobalFrameCounter > 0 && GlobalFrameCounter <= SimChecksum_ThingsUpTo)
	{
		SayEveryThing(GlobalFrameCounter);
	}

	if (GlobalFrameCounter <= 0 || GlobalFrameCounter % SimChecksum_Every != 0)
	{
		return;
	}

	char line[256] = { 0 };

	if (SimChecksum_Line(line, sizeof(line), GlobalFrameCounter, SumTheWorld()) > 0)
	{
		LogString(line);
	}
}
