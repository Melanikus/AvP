// water_movers_frame.h: WHICH MOVER'S WINDOW OF THE WATER'S MAP IS MADE AGAIN THIS FRAME. Written 2026-12-29 for the AvP port (the movers made part of the map).
//
// WHY. A mover (a door, a lift: a track object) is listed on the water's map with its faces where it stood when its window was last made (avpx_weather_buildup.cpp,
// the movers' list). Each frame the build-up asks every listed mover where it stands and how it is turned now (AvPxBuildUp_MoversFrame); one that stands or
// turns otherwise has MOVED, and its window of the map is made again (AvPxBuildUp_RemakeWindow), so the water meets it where it is.
// AT MOST ONE WINDOW A FRAME. A window costs the processor a great deal (the window check's line says how much), so no frame waits on several: the movers that
// moved take their turns round, starting after the one made last. One left waiting is made at its newest place when its turn comes.
//
// WHAT, each a sum here with its rows in tests/water_movers_frame_test.cpp. Nothing of the game is in here.

#ifndef WATER_MOVERS_FRAME_H
#define WATER_MOVERS_FRAME_H

#include <stddef.h>

#include <vector>

// WHETHER A MOVER MOVED: its place (x, y, z, world units) or its turn (the nine numbers of its turn's matrix, as the game keeps them) is not the one its window was
// made with. A swinging door turns without its place changing, so the turn is asked too
inline bool AvPxMoversFrame_Moved(int const place[3], int const turn[9], int const madePlace[3], int const madeTurn[9])
{
	for (int i = 0; i < 3; i++)
	{
		if (place[i] != madePlace[i])
		{
			return true;
		}
	}

	for (int i = 0; i < 9; i++)
	{
		if (turn[i] != madeTurn[i])
		{
			return true;
		}
	}

	return false;
}

// THE MOVER WHOSE WINDOW IS MADE AGAIN THIS FRAME: of those that moved (moved[i]), the first after lastMade, going round (lastMade under 0 or past the list: from
// the first); -1 when none moved
inline int AvPxMoversFrame_Next(std::vector<bool> const &moved, int lastMade)
{
	size_t const count = moved.size();
	size_t const start = (lastMade >= 0 && (size_t)lastMade < count) ? (size_t)lastMade + 1u : 0u;

	for (size_t k = 0; k < count; k++)
	{
		size_t const i = (start + k) % count;

		if (moved[i])
		{
			return (int)i;
		}
	}

	return -1;
}

#endif
