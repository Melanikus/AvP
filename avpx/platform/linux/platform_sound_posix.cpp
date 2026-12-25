// platform_sound_posix.cpp: which sound system the Linux game plays through (written 2026-12-15 for the AvP port). avpx/platform/linux/platform_sound_posix.h says what and why.
//
// HOW IT TELLS THAT ALSA HAS A PLAYBACK DEVICE. It asks ALSA the question OpenAL Soft's ALSA backend asks first: can the PCM named "default" be opened for playback?
// libasound is opened here with dlopen, the same way OpenAL Soft opens it, so the game needs no ALSA header or library to be built, and a machine with no libasound
// at all gets the same answer as one with no card: no. Only two of its functions are used, snd_pcm_open and snd_pcm_close, and the two numbers they take (a stream of
// playback, and "don't wait") are ALSA's, written out below with the names ALSA gives them. The device is opened and closed again at once: nothing is played.
//
// WHY NOT LET OPENAL SOFT FIND OUT. Its sound systems are chosen when its first call is made, once. A machine whose ALSA fails to open "default" leaves it with
// ALSA chosen and no way to the null one after, so the answer has to be known before the game's first call to it.

#include "platform_sound_posix.h"

#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <sstream>

// What the sound choice keeps for itself: ALSA's own numbers and calls, found with dlopen
namespace
{
	// ALSA's own numbers (alsa/pcm.h: SND_PCM_STREAM_PLAYBACK, SND_PCM_NONBLOCK). They are part of ALSA's interface, which doesn't change.
	int const kAlsaStreamPlayback = 0;
	// ALSA's number for "don't wait" when opening a device
	int const kAlsaOpenWithoutWaiting = 1;

	// ALSA's call that opens a PCM device
	typedef int (*AlsaPcmOpen)(void **pcm, const char *name, int stream, int mode);
	// ALSA's call that closes it
	typedef int (*AlsaPcmClose)(void *pcm);
	// ALSA's error handler call
	typedef void (*AlsaErrorHandler)(const char *file, int line, const char *function, int err, const char *format, ...);
	// ALSA's call that sets the error handler
	typedef int (*AlsaSetErrorHandler)(AlsaErrorHandler handler);

	// ALSA says on stderr why each open failed, in several lines. For this question the answer is all that is wanted, and the line below says it.
	void AlsaErrorsAreNotWanted(const char *, int, const char *, int, const char *, ...)
	{
	}

	// True when ALSA's "default" playback device opens. False for no libasound, no such device, or any other refusal.
	bool AlsaHasAPlaybackDevice()
	{
		void *const library = dlopen("libasound.so.2", RTLD_NOW | RTLD_LOCAL);

		if (library == NULL)
		{
			return false;
		}

		AlsaPcmOpen const pcmOpen = reinterpret_cast<AlsaPcmOpen>(dlsym(library, "snd_pcm_open"));
		AlsaPcmClose const pcmClose = reinterpret_cast<AlsaPcmClose>(dlsym(library, "snd_pcm_close"));
		AlsaSetErrorHandler const setErrorHandler = reinterpret_cast<AlsaSetErrorHandler>(dlsym(library, "snd_lib_error_set_handler"));
		bool opened = false;

		if (pcmOpen != NULL && pcmClose != NULL)
		{
			void *pcm = NULL;

			if (setErrorHandler != NULL)
			{
				setErrorHandler(AlsaErrorsAreNotWanted);
			}

			opened = pcmOpen(&pcm, "default", kAlsaStreamPlayback, kAlsaOpenWithoutWaiting) == 0 && pcm != NULL;

			if (opened)
			{
				pcmClose(pcm);
			}

			if (setErrorHandler != NULL)
			{
				setErrorHandler(NULL);   // ALSA's own messages again, for OpenAL Soft's use of it
			}
		}

		// libasound stays loaded (no dlclose): OpenAL Soft opens it again in a moment, and it is the same copy
		return opened;
	}
}

// Whether the command line carries the run tool's word -hudson, as the game reads its words (split at spaces)
bool PlatformSound_LineIsAHudsonRun(const std::string &commandLine)
{
	// A word of the line, as the game reads its words (avpx/engine/text/command_line_word.h): split at spaces. The words are read one after the other, so no place in the line is worked out by hand
	std::istringstream words(commandLine);
	std::string word;

	while (std::getline(words, word, ' '))
	{
		if (word == "-hudson")
		{
			return true;
		}
	}

	return false;
}

// Chooses OpenAL Soft's sound system before the game's first sound call: keeps one already set in ALSOFT_DRIVERS, else the null one (no sound) for a run of the run tool or a machine whose ALSA has no playback device, else ALSA; says which on stderr
void PlatformSound_ChooseDriver(const std::string &commandLine)
{
	char const *const already = getenv("ALSOFT_DRIVERS");

	if (already != NULL && already[0] != '\0')
	{
		fprintf(stderr, "[sound] ALSOFT_DRIVERS is \"%s\": OpenAL Soft plays through that\n", already);
		return;
	}

	if (PlatformSound_LineIsAHudsonRun(commandLine))
	{
		setenv("ALSOFT_DRIVERS", "null", 1);
		fprintf(stderr, "[sound] a Hudson run makes no sound: OpenAL Soft's null sound system is used, and no sound card is opened\n");
		return;
	}

	if (!AlsaHasAPlaybackDevice())
	{
		setenv("ALSOFT_DRIVERS", "null", 1);
		fprintf(stderr, "[sound] ALSA has no playback device (\"default\" doesn't open): OpenAL Soft's null sound system is used, so the game plays silent\n");
		return;
	}

	setenv("ALSOFT_DRIVERS", "alsa", 1);
	fprintf(stderr, "[sound] ALSA has a playback device: OpenAL Soft plays through ALSA\n");
}
