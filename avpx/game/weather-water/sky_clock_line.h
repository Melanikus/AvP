// sky_clock_line.h: THE STAR SYSTEM'S CLOCK AS A LINE OF THE LOG (-dev -renderskyclock). Written 2026-12-28 for the AvP port. Pure: no renderer, no game state.
//
// WHY. Whether a saved game brings the sky back where it was saved depends on the star system's clock, and the game writes none of it down. With the word asked (and -dev on), the log says the clock
// (in the system's own steps, star_system.h ClockAt), whether it is held or running, and the system's name: every 10 s of the machine's clock while a system is on, at every SunLight_SetSystem (the
// unload, and the put-on), and right after a saved game is loaded (savegame.cpp). Without the word nothing is written and nothing changes. It is a developer's line: nothing reads it back, and nothing
// of it is in a player's game (the word is read only through winmain.cpp's devSwitch, which needs -dev).
//
// THE LINE: "sky clock: <clock> held|running, system <name> (<when>)", or "sky clock: off, no system (<when>)" when no system is on. The name is the record's own bytes, kept to the letters, digits,
// spaces and a few signs a log line can hold (any other byte is a '?'), at most the record's own length.
#pragma once

#include <stdint.h>
#include <string.h>

#include <string>

namespace SkyClockLine
{
	// The seconds between two lines while a system is on
	static int const kEverySeconds = 10;

	// Whether the word was asked: set once, at the start, by winmain.cpp
	inline bool &AskedFlag()
	{
		static bool asked = false;

		return asked;
	}

	inline void Ask(bool asked)
	{
		AskedFlag() = asked;
	}

	inline bool Asked()
	{
		return AskedFlag();
	}

	// Whether a line is due this frame. now is the machine's clock (ms), lastAt its value at the last line (0 before any, and made 0 again by a put-on, so a system's first frame says the clock); a clock
	// that went back counts as due (a line is never held back for a time that has not come)
	inline bool Due(bool asked, uint64_t now, uint64_t lastAt)
	{
		if (!asked)
		{
			return false;
		}

		if (lastAt == 0 || now < lastAt)
		{
			return true;
		}

		return now - lastAt >= (uint64_t)kEverySeconds * 1000u;
	}

	// The name's bytes as a log line can hold them, up to the first 0 and no further than nameBytes
	inline std::string SafeName(const char *name, size_t nameBytes)
	{
		std::string text;

		for (size_t at = 0; name && at < nameBytes && name[at] != 0; at++)
		{
			unsigned char const letter = (unsigned char)name[at];

			text += (letter >= 32 && letter <= 126) ? (char)letter : '?';
		}

		return text;
	}

	// The line itself. when says the place: "unload", "put on", "every 10 s", "right after the saved game was loaded", ...
	inline std::string Line(bool systemOn, int64_t clock, bool held, const char *name, size_t nameBytes, const char *when)
	{
		std::string const place = std::string(" (") + when + ")";

		if (!systemOn)
		{
			return "sky clock: off, no system" + place;
		}

		return "sky clock: " + std::to_string((long long)clock) + (held ? " held" : " running") + ", system " + SafeName(name, nameBytes) + place;
	}
}
