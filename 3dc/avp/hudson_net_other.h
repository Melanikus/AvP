// WHICH OTHER PLAYER a Hudson in a network game goes by: the one he waits for, looks at in the smoke test, follows (play=yes) and fights
// (a deathmatch joiner without play=yes). Written 2026-12-04 for the AvP port, so that hudson_play_steps_test can try every case without
// the game.
//
// He is given the other players in his game, in the order the game keeps them, each by its player ID, and the host's ID as this game
// was told it (0 on the host itself, and on a joiner before it's told). The one he goes by is the first that ISN'T the host; if the
// host is the only other one, it's the host.
//   - A pair, a host and one joiner, as every pair test has been: the joiner's only other player is the host, so he goes by the host,
//     as before; and the host, told no host's ID, goes by the first, the joiner, as before.
//   - A dedicated server hosting (-dedicatedserver): its own marine stands idle at the start, and nobody plays it. Two joiners each go
//     by the other joiner, never by the server's marine, so each finds his way to the other from where he started.

#ifndef HUDSON_NET_OTHER_H
#define HUDSON_NET_OTHER_H

#include <stdint.h>

// The place in ids (count of them) of the player he goes by, or -1 if there's none
inline int HudsonNet_TheOtherOne(const uint32_t *ids, int count, uint32_t hostId)
{
	if (!ids || count <= 0)
	{
		return -1;
	}

	for (int i = 0; i < count; i++)
	{
		if (hostId == 0 || ids[i] != hostId)
		{
			return i;
		}
	}

	return 0;
}

// Whether another player is against him, so he fights him (hudson_play.cpp, IsAgainstHim). Only in a deathmatch, where every player is
// against every other (everyoneForHimself); never in co-op, where they're on the same side. Never the host's own marine: with a
// dedicated server hosting, nobody plays it and it stands idle where it started. playerId is the other player's ID, and hostId the
// host's as this game was told it: 0 on the host itself, and on a joiner before it's told, and then he fights nobody.
inline bool HudsonNet_FightsThisPlayer(bool everyoneForHimself, uint32_t playerId, uint32_t hostId)
{
	return everyoneForHimself && playerId != 0 && hostId != 0 && playerId != hostId;
}

// Whether he is the one who goes over beside the other player for the smoke test, when they started too far apart to see each other
// (hudson.cpp, Hudson_SmokeGoOver). A joiner goes over to the host, as in every pair. Two joiners would both go at once, each to where
// the other was, and neither would see the other: so of two joiners only the one with the higher player ID goes, and the other waits
// where he started. myId is his own ID, otherId the other player's, hostId as above (0 before he's told: he goes, as before).
inline bool HudsonNet_GoesOverForTheLook(uint32_t myId, uint32_t otherId, uint32_t hostId)
{
	return hostId == 0 || otherId == hostId || myId > otherId;
}

#endif
