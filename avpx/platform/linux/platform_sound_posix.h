// platform_sound_posix.h: which sound system the Linux game plays through (written 2026-12-15 for the AvP port).
//
// The game's sound code is OpenAL (avpx/engine/sound/openal_audio.cpp, openal_stream.cpp), the same code on every system. On Linux, OpenAL Soft (built from the
// pinned source of vcpkg-overlay-ports, with ALSA as its one sound system: cmake/openal_soft.cmake) reads at its first call which sound system to use, and it
// cannot change its mind afterwards. So this is called once, from main, BEFORE the game starts, and picks it.

#ifndef PLATFORM_SOUND_POSIX_H
#define PLATFORM_SOUND_POSIX_H

#include <string>

// Chooses what OpenAL Soft plays through, by setting its ALSOFT_DRIVERS (it reads that when it starts), and says what it chose on stderr, in a line that
// starts with "[sound]":
//  - ALSOFT_DRIVERS already set (by whoever started the game): left as it is, whatever it says.
//  - a run of the run tool (hudson.cpp) (its words hold -hudson): "null", OpenAL Soft's own sound system that has no speaker. A run makes no sound and must not take anyone's
//    sound card (avpx/testing/hudson/hudson.cpp). The game's sound code goes on as usual, and a film's sound is used up at the pace it would play.
//  - a machine whose ALSA has no playback device (WSL, a server, a container): "null" too, for the same reason: the game's films have to play, and so does the
//    rest of its sound code, on a machine that can't be heard.
//  - otherwise: "alsa", so what the game plays is heard.
// commandLine is the game's one line of words (main_posix.cpp builds it).
void PlatformSound_ChooseDriver(const std::string &commandLine);

// The part of the choice that needs no machine, so a test can look at it by itself: whether the line asks for a run of the run tool (hudson.cpp). (The test of the whole is
// tests/linux/sound_probe.cpp.)
bool PlatformSound_LineIsAHudsonRun(const std::string &commandLine);

#endif
