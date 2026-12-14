// The log lines of putting a star system on the sky, and keeping them out of the log for a while. Written 2026-12-14 by Melanikus for the
// AvP port. The level editor's Sky Map puts the system on again at every step of a grip's drag (sun_light.h SunLight_SetSystem), and those
// lines were a good part of a long editing session's log; the editor writes one line of its own when the drag ends.
//
// USE: a SunLight_SystemQuiet made in the block that puts the system on. While it stands, SunLight_SayOfTheSystem writes nothing; when it
// goes, however the block ends (a throw, out of memory, included), the lines are written again. It is in its own header, with no Direct3D
// and no windows.h, so the editor's sky view and a unit test can both use it.

#ifndef SUN_LIGHT_QUIET_H
#define SUN_LIGHT_QUIET_H

#include <string>

void LogString(const std::string &logString);   // logString.cpp

inline bool &SunLight_SystemIsQuiet()
{
	static bool quiet = false;
	return quiet;
}

// A line about the star system being put on (sun_light.cpp's "sun:" lines)
inline void SunLight_SayOfTheSystem(const std::string &words)
{
	if (!SunLight_SystemIsQuiet())
	{
		LogString(words);
	}
}

class SunLight_SystemQuiet
{
public:
	SunLight_SystemQuiet() : was(SunLight_SystemIsQuiet())
	{
		SunLight_SystemIsQuiet() = true;
	}

	~SunLight_SystemQuiet()
	{
		SunLight_SystemIsQuiet() = was;
	}

	SunLight_SystemQuiet(const SunLight_SystemQuiet &) = delete;
	SunLight_SystemQuiet &operator=(const SunLight_SystemQuiet &) = delete;

private:
	bool const was;
};

#endif
