// alsa_file_sink.cpp: a stand-in for a sound card that keeps what is played to it in a file (written 2026-12-15 by Melanikus for the AvP port).
//
//   alsa_file_sink <bytes a second>      (run in the folder it works in: the named pipe is card.pipe there, and what it keeps is played.pcm)
//
// WHY IT EXISTS. There is no sound card behind ALSA in WSL, in a container or on a build machine, and the test of the Linux game's sound has to hear what
// the game plays anyway. ALSA can write what is played to it into a file, with its own "file" PCM (built into libasound: no plugin package), and
// tests/linux/run-sound-tests.sh points the game's "default" device at it. But a file PCM on top of ALSA's "null" PCM, which is what a card-less machine has,
// takes sound as fast as it is given, and OpenAL Soft's mixer then makes silence as fast as the disk takes it: one run of 40 seconds wrote 6 GB (12-15). A real
// card takes sound at the pace it plays. So the "file" PCM here writes into a NAMED PIPE, and this program reads the pipe at the pace of a card (the bytes a
// second the test says: the device's rate times its bytes a sample times its channels) and keeps the first 200,000,000 bytes of it in the file. A mixer that
// writes faster than that waits in its write, as with a card, and the game's films and music are held to the pace they would play at. After those the
// pipe is still read, and the rest is thrown away, so nothing ever fills the disk, whatever plays.
//
// ALSA opens the pipe and closes it again more than once in a start (the game asks whether the device opens before it hands OpenAL Soft the device:
// avpx/platform/linux/platform_sound_posix.cpp), so the end of one writer isn't the end: the pipe is opened again, and the sound of the next writer follows the sound of
// the last in the file. The program stops when it is told to (SIGTERM or SIGINT), after it has written what it kept.

#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "counted_number.h"

// THE NAMES ARE FIXED, not given on the command line: a program that opens what the command line names is a path traversal waiting for a caller who is not the test. It works in the
// folder it is run in, where tests/linux/run-sound-tests.sh made the pipe.
static char const *const kPipeName = "card.pipe";
static char const *const kKeptName = "played.pcm";
static unsigned long long const kMostBytesToKeep = 200000000ULL;   // what run-sound-tests.sh has always asked, and its ulimit -f is above it
static unsigned long long const kMostBytesASecond = 100000000ULL;  // far above any sound: 192000 Hz of 8 bytes is 1,536,000

static volatile sig_atomic_t told_to_stop = 0;

static void Stop(int)
{
	told_to_stop = 1;
}

static double Now()
{
	timespec t;

	clock_gettime(CLOCK_MONOTONIC, &t);
	return (double)t.tv_sec + (double)t.tv_nsec * 1e-9;
}

int main(int argc, char **argv)
{
	if (argc != 2)
	{
		fprintf(stderr, "usage: alsa_file_sink <bytes a second>   (in the folder with card.pipe; keeps played.pcm there)\n");
		return 2;
	}

	char const *const pipe_name = kPipeName;
	char const *const file_name = kKeptName;
	unsigned long long const most = kMostBytesToKeep;
	unsigned long long counted_per_second = 0;

	if (!CountedNumber(argv[1], kMostBytesASecond, &counted_per_second) || counted_per_second < 1)
	{
		fprintf(stderr, "alsa_file_sink: the bytes a second must be a whole number from 1 to %llu\n", kMostBytesASecond);
		return 2;
	}

	double const per_second = (double)counted_per_second;

	// not through the signal's default, which would end the program before the file is closed
	struct sigaction action;

	memset(&action, 0, sizeof(action));
	action.sa_handler = Stop;
	sigaction(SIGTERM, &action, NULL);
	sigaction(SIGINT, &action, NULL);

	FILE *const kept = fopen(file_name, "wb");

	if (kept == NULL)
	{
		fprintf(stderr, "alsa_file_sink: cannot make %s: %s\n", file_name, strerror(errno));
		return 1;
	}

	unsigned long long read_in_all = 0;
	unsigned long long kept_in_all = 0;
	unsigned writers = 0;

	while (!told_to_stop)
	{
		// opened for reading with no wait (a writer that is not there yet is no reason to stop), then waited for in half-second turns, so a stop is heard
		int const fd = open(pipe_name, O_RDONLY | O_NONBLOCK);

		if (fd < 0)
		{
			fprintf(stderr, "alsa_file_sink: cannot open %s: %s\n", pipe_name, strerror(errno));
			break;
		}

		bool seen_a_writer = false;
		double started = 0;
		unsigned long long read_this_time = 0;

		for (;;)
		{
			if (told_to_stop)
			{
				break;
			}

			unsigned char block[4096];
			ssize_t const got = read(fd, block, sizeof(block));

			if (got > 0)
			{
				if (!seen_a_writer)
				{
					seen_a_writer = true;
					writers++;
					started = Now();
				}

				read_in_all += (unsigned long long)got;
				read_this_time += (unsigned long long)got;

				if (kept_in_all < most)
				{
					// what is still wanted is the room left (most - kept_in_all, more than 0 here), and what was read is kept up to it: no sum of the two is ever made, so nothing can wrap
					unsigned long long const room = most - kept_in_all;
					size_t const keep = (unsigned long long)got <= room ? (size_t)got : (size_t)room;

					fwrite(block, 1, keep, kept);
					kept_in_all += keep;
				}

				// the pace of a card: the bytes read so far in this writer's turn are due this long after it began
				double const due = started + (double)read_this_time / per_second;
				double const wait = due - Now();

				if (wait > 0)
				{
					timespec nap;

					nap.tv_sec = (time_t)wait;
					nap.tv_nsec = (long)((wait - (double)nap.tv_sec) * 1e9);
					nanosleep(&nap, NULL);
				}

				continue;
			}

			if (got == 0 && seen_a_writer)
			{
				break;   // the writer closed the pipe: the next writer starts a new turn
			}

			// nothing to read yet (no writer, or a writer that has not written): look again soon
			timespec nap;

			nap.tv_sec = 0;
			nap.tv_nsec = 20 * 1000 * 1000;
			nanosleep(&nap, NULL);
		}

		close(fd);
	}

	fclose(kept);
	fprintf(stderr, "alsa_file_sink: %u writers, %llu bytes read, %llu kept in %s\n", writers, read_in_all, kept_in_all, file_name);
	return 0;
}
