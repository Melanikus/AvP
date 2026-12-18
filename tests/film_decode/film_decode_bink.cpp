// film_decode_bink.cpp: the Bink half of the film decode probe (film_decode_probe.cpp says what it is for). Written 2026-12-15 for the AvP port.

#include "film_decode_common.h"
#include "BinkDecoder.h"

#include <stdlib.h>

void DecodeBink(const std::string &path)
{
	BinkHandle handle = Bink_Open(path.c_str());

	if (!handle.isValid)
	{
		printf("%s  CANNOT BE OPENED\n", path.c_str());
		return;
	}

	uint32_t width = 0;
	uint32_t height = 0;

	Bink_GetFrameSize(handle, width, height);

	uint32_t const tracks = Bink_GetNumAudioTracks(handle);
	uint32_t const frames = Bink_GetNumFrames(handle);
	float const rate = Bink_GetFrameRate(handle);
	std::vector<uint8_t> sound;

	if (tracks)
	{
		AudioInfo const info = Bink_GetAudioTrackDetails(handle, 0);

		sound.resize((size_t)info.idealBufferSize * 2 + 4096);
	}

	// FILM_DECODE_DUMP_SOUND set (to anything) writes the film's decoded sound, as it came, to film_decode_sound.raw in the folder the probe runs in (to compare two systems' sound sample
	// by sample). The name of the file is the one written here: nothing from the environment names a file.
	bool const wantsTheSound = getenv("FILM_DECODE_DUMP_SOUND") != NULL;
	FILE *dump = (wantsTheSound && tracks) ? fopen("film_decode_sound.raw", "wb") : NULL;

	if (dump)
	{
		AudioInfo const info = Bink_GetAudioTrackDetails(handle, 0);

		fprintf(stderr, "sound: %u channels, %u Hz, 16 bits\n", info.nChannels, info.sampleRate);   // Bink's sound is always 16 bits (BinkPlayback.cpp gives the stream 16)
	}

	YUVbuffer yuv;
	Fnv video;
	Fnv audio;
	uint64_t audioBytes = 0;
	uint32_t decoded = 0;

	while (Bink_GetCurrentFrameNum(handle) < frames)
	{
		Bink_GetNextFrame(handle, yuv);
		decoded++;

		for (int plane = 0; plane < 3; plane++)
		{
			uint32_t const w = plane == 0 ? width : width / 2;
			uint32_t const h = plane == 0 ? height : height / 2;

			for (uint32_t y = 0; y < h; y++)
			{
				video.Add(yuv[plane].data + (size_t)y * yuv[plane].pitch, w);
			}
		}

		if (tracks)
		{
			uint32_t const got = Bink_GetAudioData(handle, 0, (int16_t *)&sound[0]);
			uint32_t const kept = got > sound.size() ? (uint32_t)sound.size() : got;

			audio.Add(&sound[0], kept);
			audioBytes += kept;

			if (dump && kept > 0)
			{
				fwrite(&sound[0], 1, kept, dump);
			}
		}
	}

	printf("%s  bik  frames %u  size %ux%u  rate %.3f  tracks %u  video %016llx  sound %llu %016llx\n", path.c_str(), decoded, width, height, rate, tracks, (unsigned long long)video.value,
		(unsigned long long)audioBytes, (unsigned long long)audio.value);

	if (dump)
	{
		fclose(dump);
	}

	(void)frames;
	Bink_Close(handle);
}
