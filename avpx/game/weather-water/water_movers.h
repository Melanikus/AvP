// water_movers.h: A MOVING THING ACROSS A DOORWAY HOLDS THE WATER: a track object or a morph door as a dam. Written 2026-12-29 for the AvP port.
//
// WHY. The water's table of neighbours (water_under_cover.h) asks three lines across each pair's side what stands there. A door's face at its shut place
// stopped the pair for ever, so a door that opened later let nothing through; and a track object (a sliding door made of moving parts) was never asked at all,
// so a shut one let everything through. The rule here, one for both: a MOVER across a doorway is a DAM. Shut, the ways it closes pass nothing; on its way, they
// pass by how open it is; open, the water goes as if it were not there.
//
// THIS HEADER holds the two sums the rule needs, with nothing of the game in them, so a test reaches them (tests/water_movers_test.cpp):
//   1. HOW OPEN A MOVER IS, from 0 (shut) to 1 (open), from the game's own numbers: its place now against its places at its track's two ends, or, where the
//      two ends are one place (a door that turns, it does not slide), its track controller's share of the way;
//   2. WHAT A PAIR IS TOLD OF ITS THREE LINES when a mover closes some of them: the share of its side the water has with the movers away, the share the movers
//      alone close, and which mover (the table makes the pair, marked with the mover; the step passes the marked share by how open that mover is).
//
// A MOVER'S SLOT: its number among the level's movers, 0 to kAvPxMoversMost - 1. A line a mover closes is answered kAvPxMoverFirst + its slot, past every
// answer water_under_cover.h knows, so a reader that does not know movers reads that line as a wall (its own rule for an answer it does not know).
//
// A LEVEL IS OUTSIDE INPUT (Tao 3): every place and share is checked. A number that is no number, a place past the world's range, a track with no section, a
// section's time that is not over 0, a section or a timer outside its track: the mover reads SHUT, and the sum says which, for its caller to say once.

#ifndef WATER_MOVERS_H
#define WATER_MOVERS_H

#include <math.h>

#include "real_numbers.h"       // IsRealNumber: a number told by its bits (the game is built with /fp:fast, where no comparison is promised to catch a none)
#include "water_under_cover.h"  // the answers a line can have, and the rule of three lines

int const kAvPxMoversMost = kAvPxUnderCoverMoversMost;   // movers a level can have (water_under_cover.h: one a strategy block at most)
int const kAvPxMoverFirst = kAvPxUnderCoverMoverFirst;   // a line a mover closes is answered kAvPxMoverFirst + the mover's slot (water_under_cover.h)
double const kAvPxMoversFarthest = 2147483647.0; // the world's range on any axis (its places are 32-bit whole numbers): past it a place is no place
double const kAvPxMoversOnePlace = 1.0;          // mm: a track whose two ends are nearer than this has one place: it turns, and its controller is read
double const kAvPxMoversLongestSection = 2147483647.0; // a section's time at most (the game's fixed-point time, 65536 a second): past it, no time

// THE ANSWER OF A LINE A MOVER CLOSES, and back. A slot outside 0..kAvPxMoversMost - 1 is no mover: the line reads as a wall
inline int AvPxMovers_Answer(int slot)
{
	(void)slot;
	return (int)kAvPxUnderCoverWall;   // (a stub: the rows come first)
}

inline bool AvPxMovers_IsMover(int answer)
{
	return AvPxUnderCover_MoverOf(answer) >= 0;
}

inline int AvPxMovers_Slot(int answer)
{
	return AvPxUnderCover_MoverOf(answer);
}

// ---- 1. HOW OPEN A MOVER IS ----

// Which end of its track a mover is SHUT at: the end at which its faces cross a line of the table
enum AvPxMoverShutEnd
{
	kAvPxMoverShutAtStart = 0,   // shut at its track's first point (every door starts shut there): it opens as it plays
	kAvPxMoverShutAtEnd = 1      // shut at its track's last point: it closes as it plays
};

// What the game knows of a mover this frame: its place now and its places at its track's two ends (world mm, y down), and its track controller's share of
// the way (0 at the first point, 1 at the last; AvPxMovers_TrackShare), read only where the two ends are one place
struct AvPxMoverTrack
{
	double now[3] = { 0.0, 0.0, 0.0 };
	double start[3] = { 0.0, 0.0, 0.0 };
	double end[3] = { 0.0, 0.0, 0.0 };
	double controllerShare = 0.0;
	int shutEnd = kAvPxMoverShutAtStart;
};

// THE TRACK CONTROLLER'S SHARE OF THE WAY: (the times of the sections before the current one, plus the time into it) over the whole track's time, 0 at the
// first point and 1 at the last. sectionTimes: each section's time (the game's fixed point), count of them. -1 for a track that tells nothing: no section, a
// section's time that is not over 0 or past kAvPxMoversLongestSection, a current section outside the track, a time into it under 0 or past its time
inline double AvPxMovers_TrackShare(double const *sectionTimes, int count, int currentSection, double timer)
{
	(void)sectionTimes;
	(void)count;
	(void)currentSection;
	(void)timer;
	return -1.0;   // (a stub: the rows come first)
}

// HOW OPEN A MOVER IS, 0 shut to 1 open. Its place now against its places at its track's two ends: the share of the way from its SHUT end toward the other,
// along the line between them (a place off that line is taken where it lies across from it), held to 0..1. Where the two ends are one place (nearer than
// kAvPxMoversOnePlace: it turns), its controller's share is read, from its shut end. Anything that cannot be read reads SHUT, 0, with *why (when given) saying
// which; else *why is left as it was
inline float AvPxMovers_HowOpen(AvPxMoverTrack const &t, char const **why = nullptr)
{
	(void)t;
	(void)why;
	return 0.0f;   // (a stub: the rows come first)
}

// ---- 2. WHAT A PAIR IS TOLD OF ITS THREE LINES, WITH MOVERS ----

struct AvPxMoverSide
{
	int stands = kAvPxUnderCoverClear;   // what the pair is told: water_under_cover.h's answer, or a mover's (AvPxMovers_Answer) where only movers let it pass
	float width = 0.0f;                  // the share of its side the water has WITH THE MOVERS AWAY: a third, two thirds, all, or 0 (no way)
	float moverShare = 0.0f;             // of that, the share the movers alone close: passed by how open the mover is
	int mover = -1;                      // the mover's slot (the middle line's where it is one, else the first line's that is), -1 where none closes a line
};

// THE THREE LINES' ANSWERS WITH MOVERS: each line as the table's asker gives it, a mover's line as AvPxMovers_Answer gives it. The rule of three lines
// (water_under_cover.h AvPxUnderCover_OfThreeLines) is asked twice, once with every mover away (its lines clear) and once with every mover shut (its lines
// walls): the first gives the side's width, the second what passes with the movers shut, and the movers' share is the difference. Lines with no mover give
// exactly the rule's own answer and width. Where a mover closes any share of the side, the pair is told the mover's answer, so the table makes it and marks it
// (water_under_cover.h AvPxUnderCover_LinkFloors); the share and the width are its caller's to keep for the step
inline AvPxMoverSide AvPxMovers_OfThreeLines(int middle, int oneSide, int otherSide)
{
	AvPxMoverSide side;

	side.stands = AvPxUnderCover_OfThreeLines(middle, oneSide, otherSide, &side.width);   // (a stub: the rows come first)
	return side;
}

#endif
