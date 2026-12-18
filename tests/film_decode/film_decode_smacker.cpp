// film_decode_smacker.cpp: the Smacker half of the film decode probe (film_decode_probe.cpp says what it is for). Written 2026-12-15 for the AvP port.

#include "film_decode_common.h"
#include "SmackerDecoder.h"

void DecodeSmacker(const std::string &path)
{
	SmackerHandle handle = Smacker_Open(path.c_str());

	if (!handle.isValid)
	{
		printf("%s  CANNOT BE OPENED\n", path.c_str());
		return;
	}

	uint32_t width = 0;
	uint32_t height = 0;

	Smacker_GetFrameSize(handle, width, height);

	uint32_t const tracks = Smacker_GetNumAudioTracks(handle);
	uint32_t const frames = Smacker_GetNumFrames(handle);
	float const rate = Smacker_GetFrameRate(handle);
	std::vector<uint8_t> sound;
	std::vector<uint8_t> picture((size_t)width * height + 16);
	uint8_t palette[1024];

	memset(palette, 0, sizeof(palette));

	if (tracks)
	{
		SmackerAudioInfo const info = Smacker_GetAudioTrackDetails(handle, 0);

		sound.resize((size_t)info.idealBufferSize * 2 + 4096);
	}

	// FILM_DECODE_DUMP_SOUND set (to anything) writes the film's decoded sound, as it came, to film_decode_sound.raw in the folder the probe runs in (as the Bink half does), and says its
	// channels and rate on stderr. The name of the file is the one written here: nothing from the environment names a file.
	bool const wantsTheSound = getenv("FILM_DECODE_DUMP_SOUND") != NULL;
	FILE *dump = (wantsTheSound && tracks) ? fopen("film_decode_sound.raw", "wb") : NULL;

	if (dump)
	{
		SmackerAudioInfo const info = Smacker_GetAudioTrackDetails(handle, 0);

		fprintf(stderr, "sound: %u channels, %u Hz, %u bits\n", info.nChannels, info.sampleRate, info.bitsPerSample);
	}

	Fnv video;
	Fnv audio;
	uint64_t audioBytes = 0;
	uint32_t decoded = 0;

	for (uint32_t frame = 0; frame < frames; frame++)
	{
		Smacker_GetNextFrame(handle);
		decoded++;

		Smacker_GetPalette(handle, palette);
		Smacker_GetFrame(handle, &picture[0]);

		video.Add(palette, 768);
		video.Add(&picture[0], (size_t)width * height);

		if (tracks)
		{
			uint32_t const got = Smacker_GetAudioData(handle, 0, (int16_t *)&sound[0]);
			uint32_t const kept = got > sound.size() ? (uint32_t)sound.size() : got;

			audio.Add(&sound[0], kept);
			audioBytes += kept;

			if (dump && kept > 0)
			{
				fwrite(&sound[0], 1, kept, dump);
			}
		}
	}

	printf("%s  smk  frames %u  size %ux%u  rate %.3f  tracks %u  video %016llx  sound %llu %016llx\n", path.c_str(), decoded, width, height, rate, tracks, (unsigned long long)video.value,
		(unsigned long long)audioBytes, (unsigned long long)audio.value);

	if (dump)
	{
		fclose(dump);
	}

	Smacker_Close(handle);
}
