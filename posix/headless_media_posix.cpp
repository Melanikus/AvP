// No music, no sound: the Linux run's stand-ins for MusicPlayer.cpp and what is left of openal_stream.cpp (written 2026-12-15 by Melanikus for the AvP port, for the proof of
// concept).
//
// The Linux game plays no sound yet, and this file says so in every answer: music is never started. Nothing here pretends a sound happened. The Windows files stay as they
// are and are not built on Linux. When the real sound code is built here, this file goes.
// (Modified 2026-12-15 for the AvP port: the films are the game's own now, FmvCutscenes.cpp and the two players, and their stand-ins are gone from here. The sound stream
// that the films' sound goes to is posix/silent_stream_posix.cpp.)
//
// What is here, by the file it stands in for:
// - MusicPlayer.cpp: the music calls the game makes (winmain.cpp, game.cpp, psnd.cpp) and the menus' music volume.
// - openal_stream.cpp: the words for a stream that ran dry, and letting go of sources.

#include "MusicPlayer.h"
#include "AudioStreaming.h"

#include <string>

// ---- Music (MusicPlayer.cpp): there is none
int musicVolume = 0;

bool Music_Init()
{
	return false;
}

void Music_Deinit()
{
}

bool Music_Start()
{
	return false;
}

void Music_Stop()
{
}

bool Music_IsPlaying()
{
	return false;
}

void Music_Check()
{
}

void Music_CheckVolume()
{
}

void Music_ResetForLevel()
{
}

// ---- Sound streams (openal_stream.cpp): the AudioStream itself is posix/silent_stream_posix.cpp's
std::string AudioStream_RanDryWords(AudioStream_RanDry const &)
{
	return "no sound: this run has no sound device, so nothing ran dry";
}

void AudioStream_LetGoOfSources()
{
}
