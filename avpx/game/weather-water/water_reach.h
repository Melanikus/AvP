// water_reach.h: ONLY WHAT WATER CAN REACH IS A PLACE OF THE FIELD. Written 2026-12-29 for the AvP port.
//
// WHY. A level is full of floors no water ever comes to: the inside of a closed box, a room behind walls up to its ceiling, a ledge over a hall whose
// ceiling is lower than the ledge. Each of them given a place costs a cell of every picture the card keeps and a corner of the surface that is drawn,
// and a place that can never be wet is where a fault shows as water standing where none goes. So the field is made of the places water CAN come to.
//
// THE RULE. A WALK over the LIST OF WAYS (water_pairs.h; the list, never the four slots: the slots may leave ways out) from the SEEDS, the places
// where water can begin. Whoever calls gives them: every place the rain falls on, every source the level has (on or off at its start), every door's
// face that lies over a floor. From a place that is reached the walk passes a way WHEN THAT PLACE CAN SEND OVER IT: when its own room reaches the way's
// crest, as the way itself says (fromA, fromB). So it goes down a fall and across level ground always, over a kerb or a sill, and up a fall only where
// the lower place's ceiling is at or over the brink: a pool can rise no higher than its ceiling. A place no walk reaches is not a place of the field.
// What is reached does not depend on the order the seeds are given in: it is the one smallest set that holds the seeds and is closed under that step.
//
// IT ERRS WET, KNOWINGLY. A place under open sky reaches any crest, so the walk goes over a yard's wall however tall. The place beyond is under the
// sky too and the rain's own, so nothing is added that was not a seed. A tighter rule (a pool rises only to its lowest way out) is never needed to
// keep a wet place; it is not taken here.
//
// ONE COUNT BESIDE IT. A way that only ONE of its ends can send over is passed toward a place whose own room does not reach the crest: a fall onto a
// floor whose ceiling is under the brink. That is right for a basement under a stair, and it is also where a ceiling told coarsely could let water into
// a room it cannot enter. So the places reached ONLY over such ways are counted: those the walk reaches, less those a second walk reaches that passes
// only the ways both ends can send over. A small number says the coarse case does not matter on a level; a large one says it must be looked at.
//
// DOORS. A shut door in a doorway stops water while it is shut, but the room behind it is wet when it opens. So the ways this walk is given are made
// with every door OPEN (no door's face among the walls); shutting a way while its door is shut is the step's work, not the field's.
//
// THE WAYS ARE CHECKED TOO (Tao 3, and Tao 1: no position is used before it is measured). A way that names a place past the count given, or one place
// twice, is not walked and is counted; a seed that is no place is refused alone and counted. Every list here is as long as the places and the ways
// given need, counted first. Nothing of the game is in here, so a test reaches it (tests/water_reach_test.cpp).

#ifndef WATER_REACH_H
#define WATER_REACH_H

#include <stddef.h>
#include <stdint.h>

#include <vector>

#include "water_pairs.h"

// WHAT THE WALK FOUND
struct AvPxReachMade
{
	std::vector<uint8_t> reached;      // for each place: 1 when water can come to it
	long long reachedCount = 0;        // how many are
	long long onlyOverOneWayWays = 0;  // of them, those reached only over ways one end alone can send over (the count beside the rule, above)
	long long seedsRefused = 0;        // seeds that named no place
	long long waysRefused = 0;         // ways that named a place past the count, or one place twice
	long long oneWayWays = 0;          // ways one end alone can send over (of the ways walked)
};

// THE WALK. `placeCount` places; `ways` as AvPxPairs_Make made them, with the doors open; `seeds` the places where water can begin, in any order, any of
// them more than once. False (and nothing reached) only when there is nowhere to put the answer, or more places or ways than a 32-bit number names
inline bool AvPxReach_Walk(size_t placeCount, std::vector<AvPxPairsWay> const &ways, std::vector<int32_t> const &seeds, AvPxReachMade *made)
{
	if (!made)
	{
		return false;
	}

	*made = AvPxReachMade();

	if (placeCount > (size_t)INT32_MAX || ways.size() > (size_t)INT32_MAX)
	{
		return false;
	}

	// THE STEPS OUT OF EACH PLACE: for each way, a step from each end that can send over it, to the other end. Counted first for each place, then laid:
	// stepTo[stepFrom[p] .. stepFrom[p + 1]) are the places p passes to, and stepBoth says of each whether BOTH ends can send over its way. The ways are
	// asked here, once: one that names no place of the count, or one place twice, gives no step and is counted
	std::vector<size_t> stepFrom(placeCount + 1u, 0);

	for (AvPxPairsWay const &way : ways)
	{
		if (way.a < 0 || way.b < 0 || (size_t)way.a >= placeCount || (size_t)way.b >= placeCount || way.a == way.b)
		{
			made->waysRefused++;
			continue;
		}

		stepFrom[(size_t)way.a + 1u] += way.fromA ? 1u : 0u;
		stepFrom[(size_t)way.b + 1u] += way.fromB ? 1u : 0u;
		made->oneWayWays += (way.fromA != 0) != (way.fromB != 0) ? 1 : 0;
	}

	for (size_t p = 0; p < placeCount; p++)
	{
		stepFrom[p + 1u] += stepFrom[p];
	}

	std::vector<int32_t> stepTo(stepFrom[placeCount]);
	std::vector<uint8_t> stepBoth(stepFrom[placeCount], 0);

	{
		std::vector<size_t> next(stepFrom.begin(), stepFrom.end() - 1);

		for (AvPxPairsWay const &way : ways)
		{
			if (way.a < 0 || way.b < 0 || (size_t)way.a >= placeCount || (size_t)way.b >= placeCount || way.a == way.b)
			{
				continue;
			}

			uint8_t const both = (way.fromA && way.fromB) ? 1 : 0;

			if (way.fromA && next[(size_t)way.a] < stepFrom[(size_t)way.a + 1u])
			{
				stepBoth[next[(size_t)way.a]] = both;
				stepTo[next[(size_t)way.a]++] = way.b;
			}

			if (way.fromB && next[(size_t)way.b] < stepFrom[(size_t)way.b + 1u])
			{
				stepBoth[next[(size_t)way.b]] = both;
				stepTo[next[(size_t)way.b]++] = way.a;
			}
		}
	}

	// TWO WALKS from the same seeds: the rule's (every step), and the second for the count (only steps over ways both ends can send over). A place goes
	// on a walk's list once, when it is first reached, so the list is never longer than the places
	std::vector<uint8_t> byBoth(placeCount, 0);
	std::vector<int32_t> list;
	long long reachedByBoth = 0;

	made->reached.assign(placeCount, 0);
	list.reserve(placeCount);

	for (int walk = 0; walk < 2; walk++)
	{
		std::vector<uint8_t> &reached = walk == 0 ? made->reached : byBoth;

		list.clear();

		for (int32_t const seed : seeds)
		{
			if (seed < 0 || (size_t)seed >= placeCount)
			{
				made->seedsRefused += walk == 0 ? 1 : 0;
			}
			else if (!reached[(size_t)seed])
			{
				reached[(size_t)seed] = 1;
				list.push_back(seed);
			}
		}

		for (size_t at = 0; at < list.size(); at++)
		{
			size_t const p = (size_t)list[at];

			for (size_t s = stepFrom[p]; s < stepFrom[p + 1u]; s++)
			{
				size_t const q = (size_t)stepTo[s];

				if ((walk == 0 || stepBoth[s]) && q < placeCount && !reached[q])
				{
					reached[q] = 1;
					list.push_back((int32_t)q);
				}
			}
		}

		(walk == 0 ? made->reachedCount : reachedByBoth) = (long long)list.size();
	}

	made->onlyOverOneWayWays = made->reachedCount - reachedByBoth;   // (the second walk's places are all the first's: it takes fewer steps from the same seeds)
	return true;
}

#endif
