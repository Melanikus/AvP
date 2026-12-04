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

#endif
