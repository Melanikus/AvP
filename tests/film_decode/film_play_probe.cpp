// film_play_probe.cpp: plays a film with the game's own players (BinkPlayback.cpp, SmackerPlayback.cpp), with nothing drawn and no sound heard, and says how it went. Written
// 2026-12-15 for the AvP port (the Linux build's films).
//
//   film_play_probe <film.bik|film.smk> [stop after this many milliseconds]
//
// WHAT IT TRIES. The players are the game's threads and rings and clocks (a decoding thread that waits for the film's own time, a sound thread, a ring between them, a stream that
// takes the sound), and the Linux game gives them a stream that takes the sound and plays none (posix/silent_stream_posix.cpp). This opens a film as the game does, takes each frame
// the decoding thread has ready as the game's drawing does (ConvertFrame, into textures that are only memory here), and says: how many frames the film has, how many came, how long it
// took against how long the film is (its frames over its rate), and how much sound was given to the stream and how much was "heard". A film that plays right takes about as long as
// the film is and comes to the end of its frames; one stopped part way (the second number) stops at once and lets go of everything. The textures are made by the stand-ins below.

#include "BinkPlayback.h"
#include "SmackerPlayback.h"
#include "FmvPlayback.h"
#include "AudioStreaming.h"
#include "TextureManager.h"
#include "platform_time.h"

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

std::string AudioStream_RanDryWords(AudioStream_RanDry const &)
{
	return "ran dry";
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
	printf("  (log: %s)\n", text.c_str());
}

void LogErrorString(const std::string &text)
{
	printf("  (log error: %s)\n", text.c_str());
}

static bool EndsWith(const std::string &text, const char *ending)
{
	size_t const length = strlen(ending);

	return text.size() >= length && text.compare(text.size() - length, length, ending) == 0;
}

int main(int argc, char **argv)
{
	if (argc < 2)
	{
		printf("usage: film_play_probe <film.bik|film.smk> [stop after this many milliseconds]\n");
		return 2;
	}

	std::string const path = argv[1];
	uint32_t const stopAfter = argc > 2 ? (uint32_t)atoi(argv[2]) : 0;
	uint32_t const start = Platform_Milliseconds();
	uint32_t picturesTaken = 0;
	uint32_t framesInFile = 0;
	uint32_t framesDecoded = 0;
	double rate = 0;
	std::string line;

	if (EndsWith(path, ".bik"))
	{
		BinkPlayback *film = new BinkPlayback();

		if (film->Open(path) != FMV_OK)
		{
			printf("%s  COULD NOT BE OPENED\n", path.c_str());
			delete film;
			return 1;
		}

		framesInFile = Bink_GetNumFrames(film->_handle);
		rate = film->_frameRate;

		while (film->IsPlaying() && (stopAfter == 0 || Platform_Milliseconds() - start < stopAfter))
		{
			if (film->_frameReady && film->ConvertFrame())
			{
				picturesTaken++;
			}

			Platform_Sleep(3);
		}

		framesDecoded = Bink_GetCurrentFrameNum(film->_handle);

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

		uint64_t const fed = film->_audioStream ? film->_audioStream->GetBytesFed() : 0;
		uint64_t const heard = film->_audioStream ? film->_audioStream->GetBytesHeard() : 0;

		film->Close();
		delete film;

		char text[300];

		snprintf(text, sizeof(text), "sound given %llu bytes, heard %llu", (unsigned long long)fed, (unsigned long long)heard);
		line = text;
	}

	uint32_t const took = Platform_Milliseconds() - start;
	double const filmSeconds = rate >= 1.0 ? framesInFile / rate : 0;

	printf("%s  frames in the file %u, decoded %u, taken for drawing %u; took %.2f s, the film is %.2f s long; %s; textures left: %zu\n", path.c_str(), framesInFile, framesDecoded, picturesTaken,
		took / 1000.0, filmSeconds, line.c_str(), textures.size());
	return 0;
}
