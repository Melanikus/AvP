// WHICH OTHER PLAYERS a Hudson in a network game goes by and fights. Written 2026-12-04 for the AvP port, so that
// hudson_play_steps_test can try every case without the game.
//
// Each machine knows the other players' IDs, and the host's ID as it was told it (0 on the host itself, and on a joiner before it's
// told). A run says whether the host's own marine stands idle: idlehost=yes on a joiner (hudson_plan.h), for a dedicated server's game,
// whose marine nobody plays.
//   - A pair, a host and one joiner, as every pair test has been: each goes by the only other player there is.
//   - A dedicated server hosting (idlehost=yes): two joiners go by each other, and never by the server's idle marine, and fight each
//     other in a deathmatch.
//   - A Hudson host that plays, and two joiners (three marines): each joiner goes by the host, as in every pair; the host goes by the
//     first joiner; in a deathmatch each fights whoever he sees nearest.

#ifndef HUDSON_NET_OTHER_H
#define HUDSON_NET_OTHER_H

#include <stdint.h>

// The place in ids (count of them) of the player he goes by: the one he waits for, looks at in the smoke test, and follows (play=yes),
// or -1 if there's none. With the host's marine idle, the first that isn't the host's, and nobody while it's the only body there (he
// waits for another joiner) or before he's told which body is the host's. With a host that plays, the host, wherever he's listed; on
// the host, and before a joiner is told who hosts, the first. Modified 2026-12-04 for the AvP port: an idle host's marine, alone, was
// gone by, and a joiner's smoke test went over to it.
inline int HudsonNet_TheOtherOne(const uint32_t *ids, int count, uint32_t hostId, bool hostIsIdle)
{
	if (!ids || count <= 0)
	{
		return -1;
	}

	if (hostIsIdle)
	{
		for (int i = 0; hostId != 0 && i < count; i++)
		{
			if (ids[i] != hostId)
			{
				return i;
			}
		}

		return -1;
	}

	for (int i = 0; hostId != 0 && i < count; i++)
	{
		if (ids[i] == hostId)
		{
			return i;
		}
	}

	return 0;
}

// Whether another player is against him, so he fights him (hudson_play.cpp, IsAgainstHim). Only in a deathmatch, where every player is
// against every other (everyoneForHimself); never in co-op, where they're on the same side. Never an idle host's marine: nobody plays
// it, and it stands where it started; and with an idle host, before he's told which body is the host's, nobody. playerId is the other
// player's ID; hostId and hostIsIdle as above.
inline bool HudsonNet_FightsThisPlayer(bool everyoneForHimself, uint32_t playerId, uint32_t hostId, bool hostIsIdle)
{
	if (!everyoneForHimself || playerId == 0)
	{
		return false;
	}

	return !hostIsIdle || (hostId != 0 && playerId != hostId);
}

// Whether he is the one who goes over beside the other player for the smoke test, when they started too far apart to see each other
// (hudson.cpp, Hudson_SmokeGoOver). A joiner goes over to the host, as in every pair. Two joiners would both go at once, each to where
// the other was, and neither would see the other: so of two joiners only the one with the higher player ID goes, and the other waits
// where he started. myId is his own ID, otherId the other player's, hostId as above (0 before he's told: he goes, as before).
inline bool HudsonNet_GoesOverForTheLook(uint32_t myId, uint32_t otherId, uint32_t hostId)
{
	return hostId == 0 || otherId == hostId || myId > otherId;
}

// THE PLAY GATE (hudson.cpp, Hudson_PlayInput): a Hudson that plays (play=yes) in a network game does nothing until the other player's
// body is in his game and the two have looked at each other (the smoke test), and gives up a minute after he could first have set off.
// Whether that minute has started: for a joiner at once, as his host is in the game before him; for a host only once another player is
// in the game, as a host may wait a long time alone for its first joiner (a dedicated server's joiners come from another machine), and
// nothing is wrong with that: the smoke test's own clock waits the same way. Added 2026-12-04 for the AvP port: a host's minute started
// at its own level start, so a host that plays, started before its joiners, ended before they came.
inline bool HudsonNet_PlayGateMinuteHasStarted(bool isHost, bool someoneElseIsHere)
{
	return !isHost || someoneElseIsHere;
}

#endif
