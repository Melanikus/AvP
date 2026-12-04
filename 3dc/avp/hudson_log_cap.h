// A cap on how many lines of one kind a Hudson run writes to its log, for the lines that another machine's messages make. Written
// 2026-12-04 for the AvP port.
//
// WHY. In a Hudson run with a network plan, some log lines are written because of what another machine sent: an NPC's death, a thing
// a queen throws, and, with ghostlog=, the lines each frame for every NPC, NPC that went, and lift. A machine that kept sending such
// messages would make the log grow for as long as the run goes on. The log keeps at most 4 MB waiting in memory (logString.cpp), but the
// file it writes has no such limit, so the disk could fill. So each kind of line stops at a count of its own, and says once that it
// did, as the hits' line (Hudson_NetSayAHit, 500) always has.
//
// A count is for one run: the caps are the game's own (hudson.cpp), and a Hudson run is one game.

#ifndef HUDSON_LOG_CAP_H
#define HUDSON_LOG_CAP_H

#include <string>

struct HudsonLogCap
{
	const char *what;   // the lines' name, for the line that says the cap was reached
	int most;           // how many of them a run writes
	int said;           // how many it has written, and one more once the cap was said: it never goes higher, so it can't run over
};

// Whether one more line of this kind may be written. While fewer than most were written, yes. The first one past the cap is not
// written: in its place, once, capped is given the line that says the cap was reached. Every later one is neither. capped is empty
// whenever there is nothing to say.
inline bool HudsonLogCap_Take(HudsonLogCap *cap, std::string *capped)
{
	capped->clear();

	if (cap->said < cap->most)
	{
		cap->said++;
		return true;
	}

	if (cap->said == cap->most)
	{
		cap->said++;
		*capped = std::string("hudson: ") + cap->what + ": " + std::to_string(cap->most) +
			" lines written, the most a run writes of them, so no more are";
	}

	return false;
}

#endif
