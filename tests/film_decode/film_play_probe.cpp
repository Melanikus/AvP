// film_play_probe.cpp: plays a film with the game's own players (BinkPlayback.cpp, SmackerPlayback.cpp) and the game's own sound stream (openal_stream.cpp), through OpenAL Soft
// as the game plays it, and says how it went. Written 2026-12-15 for the AvP port (the Linux build's films), and made to play through OpenAL the same day (the Linux build's sound).
//
//   film_play_probe <film.bik|film.smk> [stop after this many milliseconds [music]]
//
// The film is the plain name of a file in the folder the probe runs in (plain_file_here.h): what is opened is the name the folder itself lists, never a path made of the command line.
// The sound system is chosen as the game chooses it for a player (a card if ALSA has one, else OpenAL Soft's null system), or as ALSOFT_DRIVERS says; no word of the command line is
// given to that choice.
//
// With the word music after the time, a .bik is opened as the game opens a level's music (MusicPlayer.cpp): its sound only, no picture, its frames by their own clock.
//
// WHAT IT TRIES. The players are the game's threads and rings and clocks (a decoding thread that waits for the film's own time, a sound thread, a ring between them, and a sound stream
// that gives the sound to OpenAL piece by piece). This opens a film as the game does, takes each frame the decoding thread has ready as the game's drawing does (ConvertFrame, into
// textures that are only memory here), and says: how many frames the film has, how many came, how long it took against how long the film is (its frames over its rate), and how much
// sound was given to the stream and how much OpenAL played. A film that plays right takes about as long as the film is and comes to the end of its frames; one stopped part way (the
// second number) stops at once and lets go of everything. The textures are made by the stand-ins below.
//
// THE SOUND. The sound system is chosen as the game chooses it (avpx/platform/linux/platform_sound_posix.cpp), then OpenAL Soft's device is made with the FILM'S sample rate, so OpenAL does no
// resampling and the sound it plays is the film's sound, sample for sample (tests/linux/run-sound-tests.sh holds that to the decoder's own sound). The three functions the game's sound
// system (openal_audio.cpp) gives its streams are stand-ins below, as in tests/audio_stream_test.cpp, so the probe needs none of the game's sound world: a source, the sound being on,
// and a volume. When the film has ended, the probe waits until everything given to OpenAL has been played and a little after, so the device's last sound is out before it closes.
// The line it prints ends with the sound system's own name for what it played through ("OpenAL Soft" on ALSA, and the same for its null system: the lines above it say which).
//
#include "BinkPlayback.h"
#include "SmackerPlayback.h"
#include "FmvPlayback.h"
#include "AudioStreaming.h"
#include "TextureManager.h"
#include "platform_time.h"
#include "openal_shared.h"
#include "platform_sound_posix.h"
#include "plain_file_here.h"

#include <AL/alc.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <map>
#include <string>
#include <vector>

// ---- the game's textures, as memory only
texID_t MISSING_TEXTURE = 0;

struct StandInTexture
{
	uint32_t width, height, bits;
	std::vector<uint8_t> bytes;
};

static std::map<texID_t, StandInTexture> textures;
static texID_t nextTexture = 1;

texID_t Tex_Create(const std::string &, uint32_t width, uint32_t height, uint32_t bitsPerPixel, enum TextureUsage)
{
	StandInTexture t;

	t.width = width;
	t.height = height;
	t.bits = bitsPerPixel;
	t.bytes.assign((size_t)width * height * (bitsPerPixel / 8), 0);
	textures[nextTexture] = t;
	return nextTexture++;
}

void Tex_GetDimensions(texID_t id, uint32_t &width, uint32_t &height)
{
	width = textures[id].width;
	height = textures[id].height;
}

bool Tex_Lock(texID_t id, uint8_t **data, uint32_t *pitch, enum TextureLock)
{
	*data = &textures[id].bytes[0];
	*pitch = textures[id].width * (textures[id].bits / 8);
	return true;
}

bool Tex_Unlock(texID_t)
{
	return true;
}

void Tex_Release(texID_t id)
{
	textures.erase(id);
}

// ---- the game's small helpers
namespace Util
{
	std::string IntToString(int value)
	{
		return std::to_string(value);
	}
}

// ---- what the game's sound system (openal_audio.cpp) gives a stream (openal_shared.h): a source, the sound being on, and a volume
static const int kSourceCount = 4;
static sndSource sources[kSourceCount];
static bool soundIsOn = false;

bool OpenAL_SoundIsOn()
{
	return soundIsOn;
}

sndSource *OpenAL_FindFreeSource()
{
	for (int each = 0; each < kSourceCount; each++)
	{
		if (sources[each]._isFree && sources[each]._alSource != 0)
		{
			sources[each]._isFree = false;
			return &sources[each];
		}
	}

	return NULL;
}

float OpenAL_StreamGain(uint32_t volume)
{
	return (volume > 127 ? 127 : volume) / 127.0f;
}

ALenum AlCheckError()
{
	return alGetError();
}

// ---- the game's console and log
void Con_PrintError(const std::string &text)
{
	printf("  (console error: %s)\n", text.c_str());
}

void Con_PrintMessage(const std::string &)
{
}

void LogString(const std::string &text)
{
	// the text is written by its length (a std::string knows it), the fixed words as they are: nothing here reads to a zero
	fputs("  (log: ", stdout);
	fwrite(text.data(), 1, text.size(), stdout);
	fputs(")\n", stdout);
}

void LogErrorString(const std::string &text)
{
	fputs("  (log error: ", stdout);
	fwrite(text.data(), 1, text.size(), stdout);
	fputs(")\n", stdout);
}

// Whether a film's name ends in this ending: the name is walked from its last letter back, and a name too short for the ending runs out first. No arithmetic is done on the name's length.
static bool NameEndsInThis(const std::string &name, const char *ending)
{
	std::string::const_reverse_iterator at = name.rbegin();

	for (size_t left = strlen(ending); left > 0; left--, ++at)
	{
		if (at == name.rend() || *at != ending[left - 1])
		{
			return false;
		}
	}

	return true;
}

// The sound the film's first sound track holds: its rate and its channels. False for a film with no sound.
static bool SoundOf(const std::string &path, uint32_t *rate, uint32_t *channels)
{
	if (NameEndsInThis(path, ".bik"))
	{
		BinkHandle handle = Bink_Open(path.c_str());

		if (!handle.isValid)
		{
			return false;
		}

		bool const has = Bink_GetNumAudioTracks(handle) > 0;

		if (has)
		{
			AudioInfo const info = Bink_GetAudioTrackDetails(handle, 0);

			*rate = info.sampleRate;
			*channels = info.nChannels;
		}

		Bink_Close(handle);
		return has;
	}

	SmackerHandle handle = Smacker_Open(path.c_str());

	if (!handle.isValid)
	{
		return false;
	}

	bool const has = Smacker_GetNumAudioTracks(handle) > 0;

	if (has)
	{
		SmackerAudioInfo const info = Smacker_GetAudioTrackDetails(handle, 0);

		*rate = info.sampleRate;
		*channels = info.nChannels;
	}

	Smacker_Close(handle);
	return has;
}

// A film that played to its end still has its last pieces on OpenAL's queue (three pieces of 4096 bytes), and closing the film stops the source. The probe waits until OpenAL has
// played everything it was given, and a little more, so the last of the film's sound is out of the device. (The game does not wait: the last tenth of a second of a film
// is not played, as on Windows.) A film stopped part way is not waited for.
static void LetItPlayOut(AudioStream *stream, bool stoppedPartWay)
{
	if (stream == NULL || stoppedPartWay)
	{
		return;
	}

	uint32_t const until = Platform_Milliseconds() + 3000;

	while (stream->GetBytesHeard() < stream->GetBytesFed() && Platform_Milliseconds() < until)
	{
		Platform_Sleep(10);
	}

	Platform_Sleep(300);
}

static ALCdevice *device = NULL;
static ALCcontext *context = NULL;

// The sound system, as the game starts it for a player (openal_audio.cpp: PlatStartSoundSys), with the device's rate the film's, so nothing is resampled. The game gives its choice of
// driver its command line, to find a Hudson run's word; this probe is no Hudson run and has no game words, so it gives none.
static bool StartSound(uint32_t rate)
{
	PlatformSound_ChooseDriver(std::string());

	device = alcOpenDevice(NULL);

	if (device == NULL)
	{
		printf("  (no sound device: alcOpenDevice gave none)\n");
		return false;
	}

	ALCint const attributes[] = { ALC_FREQUENCY, (ALCint)rate, 0 };

	context = alcCreateContext(device, attributes);

	if (context == NULL || !alcMakeContextCurrent(context))
	{
		printf("  (no sound context)\n");
		return false;
	}

	for (int each = 0; each < kSourceCount; each++)
	{
		alGenSources(1, &sources[each]._alSource);
		sources[each]._isFree = true;
	}

	alGetError();
	soundIsOn = true;
	return true;
}

static void StopSound()
{
	soundIsOn = false;
	AudioStream_LetGoOfSources();

	for (int each = 0; each < kSourceCount; each++)
	{
		if (sources[each]._alSource != 0)
		{
			alDeleteSources(1, &sources[each]._alSource);
		}
	}

	alcMakeContextCurrent(NULL);

	if (context != NULL)
	{
		alcDestroyContext(context);
	}

	if (device != NULL)
	{
		alcCloseDevice(device);
	}
}

int main(int argc, char **argv)
{
	if (argc < 2)
	{
		printf("usage: film_play_probe <film.bik|film.smk> [stop after this many milliseconds [music]]   (the film is the name of a file in this folder)\n");
		return 2;
	}

	// the word from the command line only says which file of this folder to take: the name that is opened is the one the folder lists
	std::string path;
	std::string notUsable;

	if (!PlainFileHere_Find(argv[1], &path, &notUsable))
	{
		printf("the film's name can't be used: %s\n", notUsable.c_str());
		return 2;
	}

	bool const asMusic = argc > 3 && std::string(argv[3]) == "music" && NameEndsInThis(path, ".bik");

	// the sound system starts first, as the game's does: the film's sound stream takes its source from it when the film opens
	uint32_t soundRate = 0;
	uint32_t soundChannels = 0;
	bool const filmHasSound = SoundOf(path, &soundRate, &soundChannels);

	if (filmHasSound)
	{
		if (!StartSound(soundRate))
		{
			return 1;
		}

		printf("  sound: %u channels, %u Hz; played through \"%s\" at %u Hz\n", soundChannels, soundRate, alcGetString(device, ALC_DEVICE_SPECIFIER), soundRate);
	}

	uint32_t const stopAfter = argc > 2 ? (uint32_t)atoi(argv[2]) : 0;
	uint32_t const start = Platform_Milliseconds();
	uint32_t picturesTaken = 0;
	uint32_t framesInFile = 0;
	uint32_t framesDecoded = 0;
	double rate = 0;
	std::string line;

	if (NameEndsInThis(path, ".bik"))
	{
		BinkPlayback *film = new BinkPlayback();

		// a level's music: the volume MusicPlayer gives a track is the menus' music volume, at most 127, which OpenAL_StreamGain makes a gain of 1 here
		if ((asMusic ? film->Open(path, false, true, 127) : film->Open(path)) != FMV_OK)
		{
			printf("%s  COULD NOT BE OPENED\n", path.c_str());
			delete film;
			return 1;
		}

		framesInFile = Bink_GetNumFrames(film->_handle);
		rate = film->_frameRate;

		while (film->IsPlaying() && (stopAfter == 0 || Platform_Milliseconds() - start < stopAfter))
		{
			if (!asMusic && film->_frameReady && film->ConvertFrame())
			{
				picturesTaken++;
			}

			Platform_Sleep(3);
		}

		framesDecoded = Bink_GetCurrentFrameNum(film->_handle);
		LetItPlayOut(film->_audioStream, stopAfter != 0);

		uint64_t const fed = film->_audioStream ? film->_audioStream->GetBytesFed() : 0;
		uint64_t const heard = film->_audioStream ? film->_audioStream->GetBytesHeard() : 0;

		film->Close();
		delete film;

		char text[300];

		snprintf(text, sizeof(text), "sound given %llu bytes, heard %llu", (unsigned long long)fed, (unsigned long long)heard);
		line = text;
	}
	else
	{
		SmackerPlayback *film = new SmackerPlayback();

		if (film->Open(path) != FMV_OK)
		{
			printf("%s  COULD NOT BE OPENED\n", path.c_str());
			delete film;
			return 1;
		}

		framesInFile = film->_frameCount;
		rate = film->_frameRate;

		uint32_t width = 0;
		uint32_t height = 0;

		Smacker_GetFrameSize(film->_handle, width, height);

		std::vector<uint8_t> picture((size_t)width * height * 4 + 16);

		while (film->IsPlaying() && (stopAfter == 0 || Platform_Milliseconds() - start < stopAfter))
		{
			if (film->_frameReady && film->ConvertFrame(width, height, &picture[0], width * 4))
			{
				picturesTaken++;
			}

			Platform_Sleep(3);
		}

		framesDecoded = film->_currentFrame;
		LetItPlayOut(film->_audioStream, stopAfter != 0);

		uint64_t const fed = film->_audioStream ? film->_audioStream->GetBytesFed() : 0;
		uint64_t const heard = film->_audioStream ? film->_audioStream->GetBytesHeard() : 0;

		film->Close();
		delete film;

		char text[300];

		snprintf(text, sizeof(text), "sound given %llu bytes, heard %llu", (unsigned long long)fed, (unsigned long long)heard);
		line = text;
	}

	uint32_t const took = Platform_Milliseconds() - start;

	if (filmHasSound)
	{
		// the device writes its last sound out before it is closed
		Platform_Sleep(500);
		StopSound();
	}

	double const filmSeconds = rate >= 1.0 ? framesInFile / rate : 0;

	printf("%s  frames in the file %u, decoded %u, taken for drawing %u; took %.2f s, the film is %.2f s long; %s; textures left: %zu\n", path.c_str(), framesInFile, framesDecoded, picturesTaken,
		took / 1000.0, filmSeconds, line.c_str(), textures.size());
	return 0;
}
