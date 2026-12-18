// The test of keeping the star system's log lines out of the log for a while (avpx/game/weather-water/sun_light_quiet.h). Written 2026-12-14 by Melanikus for
// the AvP port.
//
// WHAT IT TESTS. While a SunLight_SystemQuiet stands, the lines about the system being put on aren't written. It goes with its block however
// the block ends: after a throw inside it (putting a system on can run out of memory) the next line is written, so a failed drag step
// doesn't leave the log without its "sun:" lines for the rest of the run. One made inside another leaves the outer one quiet.
//
// HOW IT RUNS. tests/build.ps1 compiles it alone: the header is all there is to it. The call into the log is stood in, and every line is
// kept to be counted.

#include "sun_light_quiet.h"

#include <stdio.h>
#include <new>
#include <string>
#include <vector>

static std::vector<std::string> said;

void LogString(const std::string &logString)
{
	said.push_back(logString);
}

static int checks = 0;
static int checksFailed = 0;

static void Check(bool ok, const char *what)
{
	checks++;

	if (!ok)
	{
		checksFailed++;
	}

	printf("  %s  %s\n", ok ? "ok" : "FAILED", what);
}

int main()
{
	puts("the star system's lines, kept out of the log for a while");

	SunLight_SayOfTheSystem("before");
	Check(said.size() == 1 && said[0] == "before", "with nothing quieting it, a line is written");

	said.clear();
	{
		SunLight_SystemQuiet const quiet;
		SunLight_SayOfTheSystem("inside");
	}
	Check(said.empty(), "inside a quiet block it isn't");

	SunLight_SayOfTheSystem("after");
	Check(said.size() == 1 && said[0] == "after", "and after the block it is again");

	said.clear();
	bool thrown = false;

	try
	{
		SunLight_SystemQuiet const quiet;
		SunLight_SayOfTheSystem("inside");
		throw std::bad_alloc();
	}
	catch (std::bad_alloc const &)
	{
		thrown = true;
	}

	SunLight_SayOfTheSystem("after the throw");
	Check(thrown && said.size() == 1 && said[0] == "after the throw", "after a throw inside a quiet block, the next line is written");

	said.clear();
	{
		SunLight_SystemQuiet const outer;
		{
			SunLight_SystemQuiet const inner;
		}
		SunLight_SayOfTheSystem("inside the outer one");
	}
	Check(said.empty(), "a quiet block inside another leaves the outer one quiet");

	printf("%d checks, %d failed\n", checks, checksFailed);
	return checksFailed ? 1 : 0;
}
