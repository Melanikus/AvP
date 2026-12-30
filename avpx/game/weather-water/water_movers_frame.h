// water_movers_frame.h: WHICH MOVER'S WINDOW OF THE WATER'S MAP IS MADE AGAIN THIS FRAME. Written 2026-12-29 for the AvP port (the movers made part of the map).
//
// WHY. A mover (a door, a lift: a track object) is listed on the water's map with its faces where it stood when its window was last made (avpx_weather_buildup.cpp,
// the movers' list). Each frame the build-up asks every listed mover where it stands and how it is turned now (AvPxBuildUp_MoversFrame); one that has gone far
// enough from where its window was made has MOVED, and its window of the map is made again (AvPxBuildUp_RemakeWindow), so the water meets it where it is.
// FAR ENOUGH IS A QUARTER OF THE MAP'S CELL (AvPxMoversFrame_Reach). A side between two cells is asked along three lines a quarter of a cell apart
// (water_under_cover.h AvPxUnderCover_OfThreeLines), so a move smaller than that changes no width the map can tell. Without it a crown that sways in the
// wind by less than that has its window made again every frame for no change of the water's map. A crown that sways by more is followed like any mover.
// AND ONE LAST WINDOW AT REST. A door that stops within the reach of its last window (a slide of 1,520 makes windows at 250, 500 ... 1,500 and rests at 1,520)
// would keep a map up to a reach off the place it stays at, and a door that stays is the dam the water stands against. So a mover AT REST (its place and turn
// the very same for kAvPxMoversFrameRestFrames frames running) that differs at all from where its window was made has moved too. A crown that sways never
// rests, so this makes none for it.
// AT MOST ONE WINDOW A FRAME. A window costs the processor a great deal (the window check's line says how much), so no frame waits on several: the movers that
// moved take their turns round, starting after the one made last. One left waiting is made at its newest place when its turn comes.
//
// WHAT, each a sum here with its rows in tests/water_movers_frame_test.cpp. Nothing of the game is in here.

#ifndef WATER_MOVERS_FRAME_H
#define WATER_MOVERS_FRAME_H

#include <math.h>
#include <stddef.h>

#include <string>
#include <vector>

int const kAvPxMoversFrameOne = 65536;   // ONE in the game's fixed point: what a turn's matrix numbers are counted in
int const kAvPxMoversFrameRestFrames = 8;   // (ours) frames a mover keeps the very same place and turn to be AT REST: a track object that has stopped keeps them
                                            // exactly every frame, and a few frames' wait keeps a one-frame pause inside a move from counting

// WHETHER A MOVER KEPT ITS PLACE AND TURN since the frame before, the very same numbers (the count of such frames running says whether it is at rest)
inline bool AvPxMoversFrame_Kept(int const place[3], int const turn[9], int const lastPlace[3], int const lastTurn[9])
{
	for (int i = 0; i < 3; i++)
	{
		if (place[i] != lastPlace[i])
		{
			return false;
		}
	}

	for (int i = 0; i < 9; i++)
	{
		if (turn[i] != lastTurn[i])
		{
			return false;
		}
	}

	return true;
}

// THE REACH: how far a mover must go before its window is made again, world units: a quarter of the map's cell (above). A cell that is no size: 0
inline double AvPxMoversFrame_Reach(double cellSize)
{
	return (cellSize > 0.0 && cellSize < 1.0e9) ? cellSize * 0.25 : 0.0;
}

// HOW FAR A CHANGE OF TURN CAN CARRY A CORNER along any one axis, world units, the corner being radius from the mover's place: the corner's way along an axis is
// one line of the change of the turn's matrix times the corner, so it is never more than that line's length times radius. The longest of the three rows and the
// three columns is taken, so it holds whichever way round the game turns a corner by its matrix. For a turn about one axis it is the true way of the farthest
// corner (a turn of a tenth of a radian carries a corner 3,000 out by 300), so a sway is not taken for more than it is. A radius that is no number: 0
inline double AvPxMoversFrame_Carried(int const turn[9], int const madeTurn[9], double radius)
{
	double longest = 0.0;

	for (int line = 0; line < 3; line++)
	{
		double row = 0.0, column = 0.0;

		for (int i = 0; i < 3; i++)
		{
			double const inRow = ((double)turn[3 * line + i] - (double)madeTurn[3 * line + i]) / (double)kAvPxMoversFrameOne;
			double const inColumn = ((double)turn[3 * i + line] - (double)madeTurn[3 * i + line]) / (double)kAvPxMoversFrameOne;

			row += inRow * inRow;
			column += inColumn * inColumn;
		}

		longest = row > longest ? row : longest;
		longest = column > longest ? column : longest;
	}

	return (radius >= 0.0 && radius < 1.0e9) ? sqrt(longest) * radius : 0.0;
}

// A MOVER'S NAME FOR THE LOG: the level's own words, so plain characters only (any other is a '?', so a name can't make a line of the log look like another) and
// at most 40 of them; none: "(no name)"
inline std::string AvPxMoversFrame_NameForTheLog(char const *name)
{
	std::string plain;

	for (char const *c = name; c && *c && plain.size() < 40u; c++)
	{
		plain += (*c >= ' ' && *c <= '~') ? *c : '?';
	}

	return plain.empty() ? std::string("(no name)") : plain;
}

// WHETHER A MOVER IS ONE OF THE ASKED (a developer's word that follows only the movers it names): asked holds whole names with a '/' between two, a '_' standing
// for a space, as a command line's word can hold none. A mover with no name is none of them
inline bool AvPxMoversFrame_Named(char const *name, std::string const &asked)
{
	if (!name || !*name)
	{
		return false;
	}

	size_t from = 0;

	while (from <= asked.size())
	{
		size_t const slash = asked.find('/', from);
		size_t const end = slash == std::string::npos ? asked.size() : slash;
		size_t i = from;
		char const *c = name;

		while (i < end && *c && (*c == ' ' ? '_' : *c) == (asked[i] == ' ' ? '_' : asked[i]))
		{
			i++;
			c++;
		}

		if (i == end && !*c)
		{
			return true;
		}

		from = end + 1u;
	}

	return false;
}

// WHETHER A MOVER MOVED FAR ENOUGH: its place (x, y, z, world units) is the reach or more from the one its window was made with, along some axis; or its turn
// (the nine numbers of its turn's matrix, as the game keeps them) carries some corner of its shape that far along some axis (AvPxMoversFrame_Carried). A
// swinging door turns without its place changing, so the turn is asked too. A reach of 0 or less counts any change. A radius that is no number counts none
inline bool AvPxMoversFrame_Moved(int const place[3], int const turn[9], int const madePlace[3], int const madeTurn[9], double radius, double reach)
{
	for (int i = 0; i < 3; i++)
	{
		double const moved = fabs((double)place[i] - (double)madePlace[i]);

		if (reach > 0.0 ? moved >= reach : moved > 0.0)
		{
			return true;
		}
	}

	if (reach > 0.0)
	{
		return AvPxMoversFrame_Carried(turn, madeTurn, radius) >= reach;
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
