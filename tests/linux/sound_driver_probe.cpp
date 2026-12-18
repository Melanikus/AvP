// sound_driver_probe.cpp: which sound system does the Linux game pick? (written 2026-12-15 by Melanikus for the AvP port)
//
//   sound_driver_probe [game words ...]
//
// Does what the game's start does before its first sound (avpx/platform/linux/platform_sound_posix.cpp, PlatformSound_ChooseDriver, with the words given as the game's one line), then opens
// OpenAL Soft's default device the way the game does, and says on one line what it chose and what it got:
//
//   chose <ALSOFT_DRIVERS after the choice, or "-" if unset>; device <the device's name, or "none">
//
// tests/linux/run-sound-tests.sh runs it with a "default" device that opens (ALSA's file PCM) and with none, with and without -hudson, and with ALSOFT_DRIVERS already set, and holds each
// line to what the choice is meant to be. It also checks, here, the one part of the choice that needs no machine: which lines are a Hudson run (the self-test: "self-test ok").

#include "platform_sound_posix.h"

#include <AL/al.h>
#include <AL/alc.h>

#include <stdio.h>
#include <stdlib.h>
#include <string>

static int checksFailed = 0;

static void Check(bool passed, const char *what)
{
	if (!passed)
	{
		printf("FAILED  %s\n", what);
		checksFailed++;
	}
}

int main(int argc, char **argv)
{
	// a Hudson run is a line with the word -hudson in it: as a word, never part of one
	Check(PlatformSound_LineIsAHudsonRun("-dev -hudson level=genshd1"), "a line with -hudson is a Hudson run");
	Check(PlatformSound_LineIsAHudsonRun("-hudson"), "-hudson alone is a Hudson run");
	Check(PlatformSound_LineIsAHudsonRun("-dev -statusoff -hudson"), "-hudson at the end of the line is a Hudson run");
	Check(!PlatformSound_LineIsAHudsonRun(""), "no words is not a Hudson run");
	Check(!PlatformSound_LineIsAHudsonRun("-dev -hudsonx"), "-hudsonx is not -hudson");
	Check(!PlatformSound_LineIsAHudsonRun("-dev x-hudson"), "x-hudson is not -hudson");
	Check(!PlatformSound_LineIsAHudsonRun("-dev  -hudso"), "-hudso is not -hudson");
	Check(!PlatformSound_LineIsAHudsonRun("-dev -hud son"), "-hud son is not -hudson");

	if (checksFailed == 0)
	{
		printf("self-test ok\n");
	}

	std::string line;

	for (int each = 1; each < argc; each++)
	{
		line += (each > 1 ? " " : "") + std::string(argv[each]);
	}

	PlatformSound_ChooseDriver(line);

	char const *const chosen = getenv("ALSOFT_DRIVERS");
	ALCdevice *const device = alcOpenDevice(NULL);

	printf("chose %s; device %s\n", chosen ? chosen : "-", device ? alcGetString(device, ALC_DEVICE_SPECIFIER) : "none");

	if (device != NULL)
	{
		alcCloseDevice(device);
	}

	return checksFailed == 0 ? 0 : 1;
}
