// pcm_compare.cpp: compares what the game played, as ALSA kept it in a file, with what the film's decoder gave it (written 2026-12-15 by Melanikus for the AvP port).
//
//   pcm_compare <channels of the film> <rate of the film> <bits of a sample: 8 or 16> <bytes the game's stream was given | all-played | matching> [gain|measure] [search]
//
// THE TWO FILES, which have fixed names and are read in the folder the program is run in (played.pcm and decoded.pcm: tests/linux/run-sound-tests.sh links them there).
//  - The played file is what OpenAL Soft's ALSA backend wrote to ALSA's "file" PCM (tests/linux/run-sound-tests.sh): 32-bit floats, 2 channels interleaved, little-endian, at the
//    device's rate, which the test makes the film's rate. Before the sound and after it the device plays silence (exact zeros).
//  - The decoded file is what the film's decoder (tests/film_decode/film_decode_probe, FILM_DECODE_DUMP_SOUND) made of the film's sound track: the film's channels interleaved, in
//    samples of 16 bits (signed) or 8 (unsigned, silence at 128, as OpenAL's 8-bit formats have them): the film's whole sound.
//  - <bytes the game's stream was given> is what the game's players reported, "sound given N bytes": the stream is given the film's sound in order, from its start, and the
//    film's end can leave the last of it in the players' ring, never given (the audio thread stops with the video thread), so that is the first part of the decoded sound.
//    For a run that was stopped while a film still played (the game itself, run for a time), the word "all-played" stands for it: the given sound is all of it that was played,
//    but for its last 128 frames. A source OpenAL Soft stops fades out over its last 64 frames or so (its way of never making a click), so the very end of a stopped film is not the
//    decoder's, and is left out. A film that played to its end is not stopped, and has no such end.
//    For the game itself, which plays other sound before and after a film and does not say how much of it was given, the word "matching" stands for it: the given sound is all
//    of the film's sound, from its start, that the played file holds unchanged. That has to be all of the film but its last 0.3 s: the film's ring holds the last part of its sound when
//    its video ends, and it is never played (BinkPlayback.cpp, SmackerPlayback.cpp: the audio thread ends with the video thread).
//  - The word "search" finds the film's start in the played file by its first loud sound (the first 64 frames from where the decoded sound first passes 0.05, matching to 1e-6 at the gain
//    given; "measure" can't be used with it) instead of by the first sound of the file, for a file that holds other sound first.
//
// WHAT IT SAYS AND HOLDS. The played sound is found in the played file by its first sound (the first frame that isn't silence, in both files). From there, over the whole of what
// the stream was given: each played float must be the decoder's sample as OpenAL makes it (a 16-bit sample over 32768, an 8-bit one minus 128 over 128, times the gain), to within
// 1e-6 (a float's rounding: the largest difference is printed); and after it the played file is silence, so nothing more was played than was given. It says the film's sound and what
// was given in seconds, how much of the film's end was not given (and so not played), and the stretch that isn't silence in the played file.
//
// THE GAIN. A film of two channels comes out of OpenAL's stereo device at a gain of 1. A film of one channel is placed in the middle of it, so it comes out of both channels at a
// gain of its own. The caller gives the gain, or the word "measure", and then it is worked out from the sound itself (the one number that fits the played sound to the decoder's best, over
// both channels, by least squares) and printed, and every sample is held to THAT gain: a played sound that is not the decoder's, times one number, still fails. 1 over the square root
// of 2 (0.7071) is the gain of the middle of a stereo pair at constant power.
//
// THE RESULT IS ITS EXIT CODE: 0 when every sample over what was given is the decoder's (to 1e-6) and nothing was played after it, 1 otherwise, 2 for files that can't be read.

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <vector>

#include "counted_number.h"

static char const *const kPlayedName = "played.pcm";
static char const *const kDecodedName = "decoded.pcm";
static unsigned long long const kMostRate = 384000;                 // twice the highest rate of sound there is
static unsigned long long const kMostGivenBytes = 4000000000ULL;   // far more than any film's sound is

static bool ReadPcmFile(const char *name, std::vector<unsigned char> *bytes)
{
	FILE *const file = fopen(name, "rb");

	if (file == NULL)
	{
		return false;
	}

	unsigned char block[65536];
	size_t got;

	while ((got = fread(block, 1, sizeof(block), file)) > 0)
	{
		bytes->insert(bytes->end(), block, block + got);
	}

	fclose(file);
	return true;
}

int main(int argc, char **argv)
{
	if (argc < 5)
	{
		fprintf(stderr, "usage: pcm_compare <channels> <rate> <bits 8|16> <bytes given | all-played | matching> [gain | measure] [search]   (reads played.pcm and decoded.pcm in the folder it is run in)\n");
		return 2;
	}

	// the numbers are counted (counted_number.h), not read: nothing of them comes from the text
	unsigned long long countedChannels = 0, countedRate = 0, countedBits = 0, countedGiven = 0;
	bool const allPlayed = std::string(argv[4]) == "all-played";
	bool const matching = std::string(argv[4]) == "matching";
	bool const numbersRight = CountedNumber(argv[1], 2, &countedChannels) && CountedNumber(argv[2], kMostRate, &countedRate) && CountedNumber(argv[3], 16, &countedBits) &&
		(allPlayed || matching || CountedNumber(argv[4], kMostGivenBytes, &countedGiven));
	unsigned const channels = (unsigned)countedChannels;
	unsigned const rate = (unsigned)countedRate;
	unsigned const bits = (unsigned)countedBits;
	unsigned long long const givenBytes = countedGiven;
	bool const searching = argc > 6 && std::string(argv[6]) == "search";
	bool const measureGain = argc > 5 && std::string(argv[5]) == "measure";
	double gain = (argc > 5 && !measureGain) ? atof(argv[5]) : 1.0;
	std::vector<unsigned char> playedBytes;
	std::vector<unsigned char> decodedBytes;

	if (!numbersRight || channels < 1 || channels > 2 || rate < 1 || (bits != 8 && bits != 16) || !ReadPcmFile(kPlayedName, &playedBytes) || !ReadPcmFile(kDecodedName, &decodedBytes))
	{
		fprintf(stderr, "pcm_compare: the files can't be read, or the channels (1 or 2), the rate or the bits (8 or 16) are wrong\n");
		return 2;
	}

	size_t const bytesAFrame = channels * (bits / 8);
	size_t const playedFrames = playedBytes.size() / 8;
	size_t const decodedFrames = decodedBytes.size() / bytesAFrame;
	size_t givenFrames = (size_t)(givenBytes / bytesAFrame) < decodedFrames ? (size_t)(givenBytes / bytesAFrame) : decodedFrames;
	float const *const played = reinterpret_cast<float const *>(playedBytes.data());

	// one channel of one frame of the decoded sound, as OpenAL makes a float of it (before the gain)
	auto decodedSample = [&](size_t frame, unsigned channel) -> double
	{
		unsigned char const *const at = decodedBytes.data() + frame * bytesAFrame + (channels == 2 ? channel : 0) * (bits / 8);

		if (bits == 8)
		{
			return ((double)at[0] - 128.0) / 128.0;
		}

		int16_t value;

		value = (int16_t)(at[0] | (at[1] << 8));
		return (double)value / 32768.0;
	};

	size_t playedFirst = playedFrames, playedLast = 0;

	for (size_t at = 0; at < playedFrames; at++)
	{
		if (played[2 * at] != 0.0f || played[2 * at + 1] != 0.0f)
		{
			playedFirst = at < playedFirst ? at : playedFirst;
			playedLast = at;
		}
	}

	size_t decodedFirst = decodedFrames;

	for (size_t at = 0; at < decodedFrames && decodedFirst == decodedFrames; at++)
	{
		if (decodedSample(at, 0) != 0.0 || (channels == 2 && decodedSample(at, 1) != 0.0))
		{
			decodedFirst = at;
		}
	}

	if (playedFirst >= playedFrames || decodedFirst >= decodedFrames)
	{
		printf("FAILED  no sound in %s\n", playedFirst >= playedFrames ? "the played file" : "the decoded file");
		return 1;
	}

	size_t start = 0;

	if (searching)
	{
		// the first loud frame of the decoded sound, and 64 frames from it
		size_t loud = decodedFrames;

		for (size_t at = 0; at + 64 <= decodedFrames && loud == decodedFrames; at++)
		{
			if (fabs(decodedSample(at, 0)) > 0.05)
			{
				loud = at;
			}
		}

		bool found = false;

		for (size_t at = 0; loud < decodedFrames && at + 64 <= playedFrames && !found; at++)
		{
			bool same = true;

			for (size_t k = 0; k < 64 && same; k++)
			{
				for (unsigned channel = 0; channel < 2 && same; channel++)
				{
					same = fabs((double)played[2 * (at + k) + channel] - decodedSample(loud + k, channel) * gain) <= 1e-6;
				}
			}

			if (same)
			{
				found = true;
				start = at >= loud ? at - loud : 0;
				if (at < loud)
				{
					found = false;
				}
			}
		}

		if (!found)
		{
			printf("FAILED  the film's first loud sound is nowhere in the played file\n");
			return 1;
		}

		printf("the film's start was found %.3f s into the played file (by its first loud sound)\n", (double)start / rate);
	}
	else
	{
		if (playedFirst < decodedFirst)
		{
			printf("FAILED  the played sound starts %zu frames before the decoder's first sound\n", decodedFirst - playedFirst);
			return 1;
		}

		// where the film's first frame (its silence before its first sound too) would be in the played file
		start = playedFirst - decodedFirst;
	}

	if (allPlayed)
	{
		size_t const playedSpan = playedLast + 1 - start;

		givenFrames = (playedSpan > 128 ? playedSpan - 128 : 0) < decodedFrames ? (playedSpan > 128 ? playedSpan - 128 : 0) : decodedFrames;
	}

	if (matching)
	{
		size_t length = 0;

		while (length < decodedFrames && start + length < playedFrames)
		{
			bool same = true;

			for (unsigned channel = 0; channel < 2 && same; channel++)
			{
				same = fabs((double)played[2 * (start + length) + channel] - decodedSample(length, channel) * gain) <= 1e-6;
			}

			if (!same)
			{
				break;
			}

			length++;
		}

		givenFrames = length;
	}

	if (measureGain)
	{
		double across = 0, along = 0;

		for (size_t at = 0; at < givenFrames && start + at < playedFrames; at++)
		{
			for (unsigned channel = 0; channel < 2; channel++)
			{
				double const decodedValue = decodedSample(at, channel);

				across += (double)played[2 * (start + at) + channel] * decodedValue;
				along += decodedValue * decodedValue;
			}
		}

		gain = along > 0 ? across / along : 0;
		printf("the gain, measured: %.6f\n", gain);
	}

	double largest = 0;
	size_t beyond = 0;
	size_t firstBeyond = 0;

	for (size_t at = 0; at < givenFrames && start + at < playedFrames; at++)
	{
		for (unsigned channel = 0; channel < 2; channel++)
		{
			double const wanted = decodedSample(at, channel) * gain;
			double const difference = fabs((double)played[2 * (start + at) + channel] - wanted);

			if (difference > largest)
			{
				largest = difference;
			}

			if (difference > 1e-6)
			{
				if (beyond == 0)
				{
					firstBeyond = at;
				}

				beyond++;
			}
		}
	}

	// nothing played after what was given (not asked of a run that went on with other sound, or was stopped: "all-played" and "matching")
	size_t const endOfGiven = start + givenFrames;
	size_t after = 0;

	for (size_t at = endOfGiven; at < playedFrames && !allPlayed && !matching; at++)
	{
		if (played[2 * at] != 0.0f || played[2 * at + 1] != 0.0f)
		{
			after++;
		}
	}

	printf("the film's sound is %.3f s (%zu frames); the stream was given %.3f s (%zu frames), so the last %.3f s (%zu frames) of it was not given (%s)\n",
		(double)decodedFrames / rate, decodedFrames, (double)givenFrames / rate, givenFrames, (double)(decodedFrames - givenFrames) / rate, decodedFrames - givenFrames,
		allPlayed ? "the run was stopped while the film still played" : "the film's video ended first, and its sound with it");
	printf("the played file holds sound from %.3f s to %.3f s; the film's first sound is %.3f s into the film's sound\n", (double)playedFirst / rate, (double)playedLast / rate, (double)decodedFirst / rate);
	printf("compared %zu frames of %u channel(s), %u bits, at gain %g: largest difference %.3g, %zu samples beyond 1e-6%s; %zu frames of sound after what was given\n", givenFrames, channels, bits,
		gain, largest, beyond, beyond ? (std::string(", the first at frame ") + std::to_string(firstBeyond)).c_str() : "", after);

	// "matching" has to reach the film's end but for its last 0.3 s (see the top of this file)
	bool const reachesTheEnd = !matching || givenFrames + (size_t)rate * 3 / 10 >= decodedFrames;
	bool const same = beyond == 0 && after == 0 && givenFrames > 0 && start + givenFrames <= playedFrames && reachesTheEnd;

	printf("%s  what was played is %s%s\n", same ? "ok" : "FAILED", same ? "what the decoder gave, sample for sample" : "NOT what the decoder gave", (!reachesTheEnd) ? ": it stops more than 0.3 s before the film's sound ends" : "");
	return same ? 0 : 1;
}
