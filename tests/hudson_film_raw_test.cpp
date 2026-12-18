// The test of the raw film the Linux game films itself into: its file, and the writer that makes it. Written 2026-12-15 for the AvP port.
//
// WHAT IT'S FOR: a film of the Linux game is a raw file (avpx/testing/hudson/hudson_film_raw.h) that a program on Windows turns into an MP4. If the file is wrong the film is wrong,
// and a file from outside (the converter is given any file at all) must never make the converter read past what it was given. This tries:
// - the header: what is written is what is read, and every number that is outside what the film writer takes, a magic that isn't ours, a kind of pixel that
//   isn't RGB and a rate that isn't 30 are each refused, with a reason;
// - ON LINUX, the writer (avpx/platform/linux/hudson_film_raw_posix.cpp, included here whole, since the Windows project has no use for it): a film of pictures with known pixels is
//   written and read back, each byte as it should be (the game's blue, green, red come out red, green, blue), the count of pictures is in the header and agrees
//   with the file's length, a moment the game drew nothing for is held (the picture before it is written again) and counted, a size that can't be filmed and a
//   file that is there already are refused, and a file that reaches the most it may hold stops there and can still be read.
// It makes its files in the folder it runs in, new ones only, and takes them away.
#include "hudson_film_raw.h"
#include "hudson_film_raw_read.h"
#include "hudson_video.h"

#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>

#ifndef _WIN32
// What the writer asks of the game's log and nothing else of the game
#include "logstring.h"
void LogString(const std::string &) {}
void LogErrorString(const std::string &) {}
void LogErrorString(const std::string &, int, const char *) {}
#include "hudson_film_raw_posix.cpp"
#include <chrono>
#include <thread>
#include <unistd.h>
#endif

static int checksRun = 0;
static int checksFailed = 0;

static void Check(bool passed, const std::string &what)
{
	checksRun++;
	printf("  %s  %s\n", passed ? "ok    " : "FAILED", what.c_str());

	if (!passed)
	{
		checksFailed++;
	}
}

static HudsonFilmRawHeader GoodHeader()
{
	HudsonFilmRawHeader header;

	header.width = 640;
	header.height = 480;
	header.perSecond = 30;
	header.pictures = 123;
	header.flags = 0;
	return header;
}

static void TestTheHeader()
{
	printf("The header\n");

	uint8_t bytes[kHudsonFilmRawHeaderBytes];
	HudsonFilmRawHeader read;

	HudsonFilmRaw_PutHeader(bytes, GoodHeader());
	Check(memcmp(bytes, "AVPXRAW1", 8) == 0, "it begins with AVPXRAW1");
	Check(HudsonFilmRaw_WhyNotHeader(bytes, &read) == 0 && read.width == 640 && read.height == 480 && read.perSecond == 30 && read.pictures == 123, "a good one is read as it was written");
	Check(bytes[8] == 0x80 && bytes[9] == 0x02 && bytes[10] == 0 && bytes[11] == 0, "and its numbers are 4 bytes each, the least significant first (640 is 80 02 00 00)");
	Check(HudsonFilmRaw_PictureBytes(640, 480) == 640 * 480 * 3, "a picture is 3 bytes a pixel");
	Check(HudsonFilmRaw_PictureBytes(16384, 16384) == (uint64_t)16384 * 16384 * 3, "and the largest is worked out in 64 bits");

	struct Case { const char *what; int at; uint32_t value; bool magic; };
	Case const cases[] =
	{
		{ "a magic that isn't ours", 0, 0, true },
		{ "no width", 8, 0, false },
		{ "no height", 12, 0, false },
		{ "a width past the most", 8, 16385, false },
		{ "a height past the most", 12, 16385, false },
		{ "the largest number as a width", 8, 0xFFFFFFFFu, false },
		{ "a rate of 0", 16, 0, false },
		{ "a rate of 121", 16, 121, false },
		{ "more pictures than an hour of film at 30 a second", 20, 30 * 3600 + 1, false },
		{ "flags the reader doesn't know", 24, 4, false },
		{ "flags of every bit", 24, 0xFFFFFFFFu, false },
		{ "something kept for later that isn't 0", 28, 1, false },
	};

	for (size_t at = 0; at < sizeof(cases) / sizeof(cases[0]); at++)
	{
		uint8_t changed[kHudsonFilmRawHeaderBytes];

		HudsonFilmRaw_PutHeader(changed, GoodHeader());

		if (cases[at].magic)
		{
			changed[0] = 'X';
		}
		else
		{
			HudsonFilmRaw_Put32(changed + cases[at].at, cases[at].value);
		}

		HudsonFilmRawHeader unused;
		char const *const why = HudsonFilmRaw_WhyNotHeader(changed, &unused);

		Check(why != 0 && why[0] != 0, std::string(cases[at].what) + " is refused" + (why ? std::string(": ") + why : std::string()));
	}

	// the sizes the film writer takes at both ends
	HudsonFilmRawHeader smallest = GoodHeader();
	HudsonFilmRawHeader largest = GoodHeader();

	smallest.width = 1;
	smallest.height = 1;
	largest.width = 16384;
	largest.height = 16384;
	HudsonFilmRaw_PutHeader(bytes, smallest);
	Check(HudsonFilmRaw_WhyNotHeader(bytes, &read) == 0, "1 x 1 is taken");
	HudsonFilmRaw_PutHeader(bytes, largest);
	Check(HudsonFilmRaw_WhyNotHeader(bytes, &read) == 0, "and 16384 x 16384 is");

	// the bottom-up flag is known
	HudsonFilmRawHeader bottomUp = GoodHeader();

	bottomUp.flags = kHudsonFilmRawFlagBottomUp;
	HudsonFilmRaw_PutHeader(bytes, bottomUp);
	Check(HudsonFilmRaw_WhyNotHeader(bytes, &read) == 0 && read.flags == kHudsonFilmRawFlagBottomUp, "the flag that says the rows run from the bottom up is read");

	// the flag that says the film goes on in another file is known, alone and with the bottom-up one, and the parts have names
	HudsonFilmRawHeader continues = GoodHeader();

	continues.flags = kHudsonFilmRawFlagContinues;
	HudsonFilmRaw_PutHeader(bytes, continues);
	Check(HudsonFilmRaw_WhyNotHeader(bytes, &read) == 0 && read.flags == kHudsonFilmRawFlagContinues, "the flag that says the film goes on in the next file is read");
	continues.flags = kHudsonFilmRawFlagContinues | kHudsonFilmRawFlagBottomUp;
	HudsonFilmRaw_PutHeader(bytes, continues);
	Check(HudsonFilmRaw_WhyNotHeader(bytes, &read) == 0 && read.flags == 3, "and with the bottom-up flag too");
	Check(HudsonFilmRaw_PartPath("a/hudson-video-1.avpxraw", 1) == "a/hudson-video-1.avpxraw", "the first file of a film keeps its name");
	Check(HudsonFilmRaw_PartPath("a/hudson-video-1.avpxraw", 2) == "a/hudson-video-1-part2.avpxraw" && HudsonFilmRaw_PartPath("a/hudson-video-1.avpxraw", 12) == "a/hudson-video-1-part12.avpxraw",
		"a later part's name has -part and its number before .avpxraw");
	Check(HudsonFilmRaw_PartPath("a/film.mp4", 2).empty() && HudsonFilmRaw_PartPath(".avpxraw", 2).empty() && HudsonFilmRaw_PartPath("a/hudson-video-1.avpxraw", 0).empty(),
		"a name that is not a raw film's, or part 0, has no part name");

	// the length of a file against what the header says
	HudsonFilmRawHeader small = GoodHeader();
	uint32_t count = 0;

	small.width = 4;
	small.height = 2;
	small.pictures = 5;
	Check(HudsonFilmRaw_WhyNotLength(small, 32 + 5 * 24, &count) == 0 && count == 5, "a file of the header and 5 pictures, as it says, is agreed with");
	Check(HudsonFilmRaw_WhyNotLength(small, 32 + 5 * 24 + 1, &count) != 0, "a byte too many is not");
	Check(HudsonFilmRaw_WhyNotLength(small, 32 + 4 * 24, &count) != 0, "a picture too few is not");
	Check(HudsonFilmRaw_WhyNotLength(small, 31, &count) != 0, "a file shorter than its header is not");
	small.pictures = 0;
	Check(HudsonFilmRaw_WhyNotLength(small, 32 + 3 * 24 + 10, &count) == 0 && count == 3, "a file the game didn't end (a count of 0) is the whole pictures that are there");
	Check(HudsonFilmRaw_WhyNotLength(small, 32, &count) == 0 && count == 0, "and a header with no picture is a film of none");
	small.pictures = 0xFFFFFFFFu;
	Check(HudsonFilmRaw_WhyNotLength(small, 32 + 24, &count) != 0, "a count the file is too short for is not agreed with, whatever it says (no sum overflows)");
}

#ifndef _WIN32

// One picture in the game's order: 4 bytes a pixel, blue, green, red, one not used
static std::vector<uint8_t> MakePicture(int width, int height, int number)
{
	std::vector<uint8_t> picture((size_t)width * height * 4);

	for (int y = 0; y < height; y++)
	{
		for (int x = 0; x < width; x++)
		{
			uint8_t *const pixel = &picture[((size_t)y * width + x) * 4];

			pixel[0] = (uint8_t)(x * 5 + number);
			pixel[1] = (uint8_t)(y * 7 + number * 3);
			pixel[2] = (uint8_t)(x + y + number * 11);
			pixel[3] = 0x77;
		}
	}

	return picture;
}

static std::vector<uint8_t> ReadTestBytes(const std::string &path)
{
	std::vector<uint8_t> bytes;
	FILE *const file = fopen(path.c_str(), "rb");

	if (file)
	{
		uint8_t chunk[4096];
		size_t got;

		while ((got = fread(chunk, 1, sizeof(chunk), file)) > 0)
		{
			bytes.insert(bytes.end(), chunk, chunk + got);
		}

		fclose(file);
	}

	return bytes;
}

// Hands the writer pictures, one at a time, waiting for it to take each, so none is dropped for a full queue
static void AddAndWait(const std::vector<uint8_t> &picture, int width, int slot, long added)
{
	double const seconds = (slot + 0.5) / kHudsonVideoFramesPerSecond;

	HudsonVideoFacts facts;

	for (int tries = 0; tries < 5000; tries++)
	{
		HudsonVideoWriter_GetFacts(&facts);

		if (added - facts.written < kHudsonVideoRingFrames - 1 || !facts.goingOn)
		{
			break;
		}

		std::this_thread::sleep_for(std::chrono::milliseconds(1));
	}

	if (HudsonVideoWriter_WantsPictureFor(seconds))
	{
		HudsonVideoWriter_Add(&picture[0], width * 4, seconds);
	}
}

static void TestTheWriter()
{
	printf("The writer (Linux)\n");

	std::string const path = "hudson_film_raw_test_made.avpxraw";
	int const width = 64;
	int const height = 48;

	unlink(path.c_str());

	// a film of 20 pictures in 20 places, a gap of 4 moments, then one more
	Check(HudsonVideoWriter_Start(path.c_str(), width, height, 0, kHudsonVideoMostBytes), "a film of 64 x 48 starts");

	long added = 0;

	for (int number = 0; number < 20; number++)
	{
		AddAndWait(MakePicture(width, height, number), width, number, added);
		added++;
	}

	AddAndWait(MakePicture(width, height, 20), width, 24, added);
	added++;
	HudsonVideoWriter_Finish(10000);

	HudsonVideoFacts facts;

	HudsonVideoWriter_GetFacts(&facts);
	Check(facts.finishedInTime && !facts.goingOn && facts.stopped[0] == 0, "it finishes in time and stopped for no reason");
	Check(facts.written == 21 && facts.dropped == 0, "21 pictures were written and none dropped");
	Check(facts.noPicture == 4, "the 4 moments the game drew nothing for are counted");

	std::vector<uint8_t> const file = ReadTestBytes(path);
	size_t const each = (size_t)HudsonFilmRaw_PictureBytes(width, height);

	Check(file.size() == kHudsonFilmRawHeaderBytes + 25 * each, "the file is the header and 25 pictures: the 21 and the 4 held");
	Check(facts.bytes == (long long)file.size(), "and the facts say its size");

	HudsonFilmRawHeader header;
	char const *const refused = file.size() >= kHudsonFilmRawHeaderBytes ? HudsonFilmRaw_WhyNotHeader(&file[0], &header) : "no header";
	uint32_t pictures = 0;

	Check(refused == 0 && header.width == (uint32_t)width && header.height == (uint32_t)height && header.pictures == 25 && header.flags == 0 && header.perSecond == 30,
		"its header is good: 64 x 48, 30 a second, 25 pictures, the top row first");
	Check(refused == 0 && HudsonFilmRaw_WhyNotLength(header, file.size(), &pictures) == 0 && pictures == 25, "and the length of the file agrees with it");

	bool pixelsAreRight = file.size() == kHudsonFilmRawHeaderBytes + 25 * each;

	for (int picture = 0; picture < 25 && pixelsAreRight; picture++)
	{
		const uint8_t *const at = &file[kHudsonFilmRawHeaderBytes + (size_t)picture * each];
		// pictures 0 to 19 are the game's own, 20 to 23 hold the 19th, and 24 is the game's 20th
		int const sentNumber = picture < 20 ? picture : (picture < 24 ? 19 : 20);
		std::vector<uint8_t> const sent = MakePicture(width, height, sentNumber);

		for (int pixel = 0; pixel < width * height && pixelsAreRight; pixel++)
		{
			const uint8_t *const out = at + (size_t)pixel * 3;
			const uint8_t *const in = &sent[(size_t)pixel * 4];

			pixelsAreRight = out[0] == in[2] && out[1] == in[1] && out[2] == in[0];
		}
	}

	Check(pixelsAreRight, "every pixel is the game's, as red, green, blue, and the 4 moments hold the picture before them (25 pictures, 76800 pixels)");

	// the same name again: a file that is there is never written over
	{
		Check(!HudsonVideoWriter_Start(path.c_str(), width, height, 0, kHudsonVideoMostBytes), "a file that is there already is not written over");

		HudsonVideoFacts again;

		HudsonVideoWriter_GetFacts(&again);
		Check(again.stopped[0] != 0 && again.why[0] != 0 && ReadTestBytes(path) == file, "it says why, and the file is as it was");
	}

	unlink(path.c_str());

	// a size that can't be filmed
	Check(!HudsonVideoWriter_Start(path.c_str(), 63, 48, 0, kHudsonVideoMostBytes), "an odd width is refused");
	Check(!HudsonVideoWriter_Start(path.c_str(), 64, 0, 0, kHudsonVideoMostBytes), "and no height");
	Check(!HudsonVideoWriter_Start(path.c_str(), 5000, 48, 0, kHudsonVideoMostBytes), "and a width past the most");
	Check(!HudsonVideoWriter_Start("", width, height, 0, kHudsonVideoMostBytes), "and a film with no path");
	Check(ReadTestBytes(path).empty(), "none of them made a file");

	// a file that reaches the most it may hold stops there, and is still a film
	{
		long long const most = 100000;

		Check(HudsonVideoWriter_Start(path.c_str(), width, height, 0, most), "a film allowed 100000 bytes starts");

		long countAdded = 0;

		for (int number = 0; number < 30; number++)
		{
			AddAndWait(MakePicture(width, height, number), width, number, countAdded);
			countAdded++;
		}

		HudsonVideoWriter_Finish(10000);

		HudsonVideoFacts full;

		HudsonVideoWriter_GetFacts(&full);
		Check(strcmp(full.stopped, "file_full") == 0, std::string("it stops because the file is full: ") + full.stopped);

		std::vector<uint8_t> const stopped = ReadTestBytes(path);
		HudsonFilmRawHeader stoppedHeader;
		uint32_t stoppedPictures = 0;
		bool const headerGood = stopped.size() >= kHudsonFilmRawHeaderBytes && HudsonFilmRaw_WhyNotHeader(&stopped[0], &stoppedHeader) == 0;

		Check(headerGood && HudsonFilmRaw_WhyNotLength(stoppedHeader, stopped.size(), &stoppedPictures) == 0 && stoppedPictures == stoppedHeader.pictures,
			"and what was written is still a film: its header and its length agree");
		Check(full.written > 0 && full.written < 30 && stopped.size() == kHudsonFilmRawHeaderBytes + (size_t)full.written * each, "of whole pictures, fewer than were offered");
		Check(stopped.size() < (size_t)most + each + kHudsonFilmRawHeaderBytes, "that came to no more than the most and one picture over");
	}

	unlink(path.c_str());
}

// The writer in parts (AVPX_FILM_PARTS): a film too long for one file goes on in numbered files, at most so many on disk at once
static bool FileExists(const std::string &name)
{
	return access(name.c_str(), F_OK) == 0;
}

static void TestTheWriterInParts()
{
	printf("The writer in parts (Linux)\n");

	std::string const path = "hudson_film_raw_test_parts.avpxraw";
	std::string const second = HudsonFilmRaw_PartPath(path, 2);
	std::string const third = HudsonFilmRaw_PartPath(path, 3);
	std::string const fourth = HudsonFilmRaw_PartPath(path, 4);
	int const width = 64;
	int const height = 48;
	size_t const each = (size_t)HudsonFilmRaw_PictureBytes(width, height);
	long long const most = 100000;

	unlink(path.c_str());
	unlink(second.c_str());
	unlink(third.c_str());
	unlink(fourth.c_str());

	// three parts on disk at most: 30 pictures of 9216 bytes come to three parts of about 100000 bytes, and nothing has to be taken away
	setenv("AVPX_FILM_PARTS", "3", 1);
	Check(HudsonVideoWriter_Start(path.c_str(), width, height, 0, most), "a film allowed 100000 bytes a file, and parts, starts");

	long added = 0;

	for (int number = 0; number < 30; number++)
	{
		AddAndWait(MakePicture(width, height, number), width, number, added);
		added++;
	}

	HudsonVideoWriter_Finish(10000);

	HudsonVideoFacts facts;

	HudsonVideoWriter_GetFacts(&facts);
	Check(facts.finishedInTime && facts.stopped[0] == 0, std::string("it finishes in time, and a full file stopped nothing: ") + facts.stopped);
	Check(facts.written == 30 && facts.dropped == 0, "all 30 pictures were written");

	{
		std::vector<uint8_t> const a = ReadTestBytes(path);
		std::vector<uint8_t> const b = ReadTestBytes(second);
		std::vector<uint8_t> const c = ReadTestBytes(third);
		HudsonFilmRawHeader ha, hb, hc;
		bool const headers = a.size() >= kHudsonFilmRawHeaderBytes && b.size() >= kHudsonFilmRawHeaderBytes && c.size() >= kHudsonFilmRawHeaderBytes &&
			HudsonFilmRaw_WhyNotHeader(&a[0], &ha) == 0 && HudsonFilmRaw_WhyNotHeader(&b[0], &hb) == 0 && HudsonFilmRaw_WhyNotHeader(&c[0], &hc) == 0;

		Check(headers && !FileExists(fourth), "it made three files, the first named as it was given and the others -part2 and -part3");
		Check(headers && ha.flags == kHudsonFilmRawFlagContinues && hb.flags == kHudsonFilmRawFlagContinues && hc.flags == 0, "the first two say that the film goes on, and the last does not");

		uint32_t na = 0, nb = 0, nc = 0;

		Check(headers && HudsonFilmRaw_WhyNotLength(ha, a.size(), &na) == 0 && HudsonFilmRaw_WhyNotLength(hb, b.size(), &nb) == 0 && HudsonFilmRaw_WhyNotLength(hc, c.size(), &nc) == 0 &&
			na == ha.pictures && nb == hb.pictures && nc == hc.pictures && ha.pictures + hb.pictures + hc.pictures == 30 && hc.pictures > 0, "each file's header counts its own pictures, and they come to 30");
		Check(headers && a.size() >= (size_t)most && a.size() < (size_t)most + each + kHudsonFilmRawHeaderBytes && b.size() >= (size_t)most && b.size() < (size_t)most + each + kHudsonFilmRawHeaderBytes,
			"each part but the last reached the most a file may hold, and went over it by no more than one picture");
	}

	unlink(path.c_str());
	unlink(second.c_str());
	unlink(third.c_str());

	// two parts on disk at most: the third part is made only when the first is gone, which a taker (the converter's way) does once it sees the second
	setenv("AVPX_FILM_PARTS", "2", 1);

	std::thread taker([&]
	{
		for (int tenths = 0; tenths < 100; tenths++)
		{
			if (FileExists(second))
			{
				std::this_thread::sleep_for(std::chrono::milliseconds(500));
				unlink(path.c_str());
				break;
			}

			std::this_thread::sleep_for(std::chrono::milliseconds(100));
		}
	});

	Check(HudsonVideoWriter_Start(path.c_str(), width, height, 0, most), "a film with two parts on disk at most starts");
	added = 0;

	for (int number = 0; number < 30; number++)
	{
		AddAndWait(MakePicture(width, height, number), width, number, added);
		added++;
	}

	HudsonVideoWriter_Finish(30000);
	taker.join();
	HudsonVideoWriter_GetFacts(&facts);
	Check(facts.finishedInTime && facts.stopped[0] == 0, std::string("it finishes in time, having waited for the first part to be taken: ") + facts.stopped);
	Check(!FileExists(path) && FileExists(second) && FileExists(third), "the first part is gone, taken, and the second and the third are there");
	Check(facts.written == 30 && facts.dropped == 0, "and no picture was dropped while it waited: the game waited for a place (" + std::to_string(facts.written) + " written, " + std::to_string(facts.dropped) + " dropped)");

	unsetenv("AVPX_FILM_PARTS");
	unlink(path.c_str());
	unlink(second.c_str());
	unlink(third.c_str());
	unlink(fourth.c_str());
}

#endif

int main()
{
	printf("The raw film of the Linux game\n");

	TestTheHeader();

#ifndef _WIN32
	TestTheWriter();
	TestTheWriterInParts();
#else
	printf("  (the writer is Linux's: it is tried on Linux)\n");
#endif

	printf("%d checks, %d failed\n", checksRun, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
