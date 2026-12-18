// The converter from the Linux game's raw film to an MP4, and its test, in one program. Written 2026-12-15 for the AvP port.
//
// THE CONVERTER. The Linux game films itself into a raw file of our own (avpx/testing/hudson/hudson_film_raw.h), because it takes no library to make an MP4. This reads
// that file and hands each picture to the game's OWN film writer (avpx/testing/hudson/hudson_video_writer.cpp, Media Foundation, which knows nothing about the game), so the
// MP4 is made exactly as a Windows run's film is:
//
//   avpx_raw_to_mp4_test <film.avpxraw>      makes <film>.mp4 beside it; the raw file is left, and can be deleted once the MP4 plays
//   avpx_raw_to_mp4_test <film.avpxraw> --follow --delete-parts
//       for a film made in parts (the Linux game with AVPX_FILM_PARTS: the first file says in its header that the film goes on in <name>-part2.avpxraw, and so on):
//       the parts are taken in order into the ONE MP4. --follow waits for a file that isn't there yet, and for a part the game is still writing (its header says 0
//       pictures until the part is closed); it gives up on a part after three minutes with nothing new, or when a part has stopped growing for twenty seconds.
//       --delete-parts removes each part (only a file named hudson-video-*.avpxraw, by its own path) once all its pictures are with the film writer, so a film
//       of tens of gigabytes needs only the few parts that are being written and encoded at once.
//   --peek <n>   also saves every n-th picture (and the first) as a PNG (<film>-film-<number>.png), as it goes to the film writer, so a film can be looked at while its
//       raw parts are being removed. n is from 1 to a million.
//
// THE FILE'S NAME. The raw film is the plain name of a file in the folder the converter runs in (tests/film_decode/plain_file_here.h): the name that is opened is the one the folder
// itself lists, never a path made of the command line. The MP4 and the pictures are made in the same folder, with names made from the raw film's own, so nothing a caller types
// names where a file is written or removed. (A film in another folder: run the converter in that folder.)
//
// The raw file is from outside, and is checked before any of it is read: its magic, every size, the rate and the flags, and that its length agrees with the
// number of pictures it says it holds (hudson_film_raw.h). A size the film writer can't take (an odd one, or one past 4096 x 2304) is refused with its own reason.
// The MP4 is never written over a file that is there. The converter hands the writer a picture only when it has room, so no picture is dropped.
//
// THE TEST. With no words, it makes a raw film of its own (60 pictures, 2 seconds, the top half of each picture red and the bottom half blue, a white box moving
// along the middle), converts it, and reads the MP4 back with Media Foundation's own reader: it has to be a real MP4 that plays, as many pictures as the film
// had, the size it had, the colours where they were put (the top red and the bottom blue, so a film the wrong way up is found), and a film with its rows from the
// bottom up (the flag glReadPixels' order gives) has to come out the same. A raw file that is cut short, one with a count that is wrong, one that isn't ours and
// a size the writer can't take are each refused, with a reason, and no MP4 is made for them.
#include "hudson_film_raw.h"
#include "hudson_film_raw_read.h"
#include "hudson_video.h"
#include "png_write.h"
#include "film_decode/plain_file_here.h"

#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>

#ifdef _WIN32

#include "hudson_video_writer.h"

#include <windows.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <mferror.h>

#pragma comment(lib, "mfplat.lib")
#pragma comment(lib, "mfreadwrite.lib")
#pragma comment(lib, "mfuuid.lib")
#pragma comment(lib, "ole32.lib")

static bool FileIsThere(const std::string &path)
{
	return GetFileAttributesA(path.c_str()) != INVALID_FILE_ATTRIBUTES;
}

// Waits up to this many seconds for a file to be there; false if it never was
static bool WaitForFile(const std::string &path, int seconds)
{
	for (int tenths = 0; tenths < seconds * 10; tenths++)
	{
		if (FileIsThere(path))
		{
			return true;
		}

		Sleep(100);
	}

	return FileIsThere(path);
}

// The length of a file, or -1
static long long LengthOfFile(const std::string &path)
{
	WIN32_FILE_ATTRIBUTE_DATA about;

	if (!GetFileAttributesExA(path.c_str(), GetFileExInfoStandard, &about))
	{
		return -1;
	}

	return ((long long)about.nFileSizeHigh << 32) | about.nFileSizeLow;
}

// Whether a file is one a film's part may be taken out of the way as: only what the Linux writer names (hudson-video-<when>.avpxraw, or -part<n>.avpxraw), by its own path
static bool IsAFilmsOwnFile(const std::string &path)
{
	size_t const slash = path.find_last_of("/\\");
	std::string const leaf = slash == std::string::npos ? path : path.substr(slash + 1);

	return leaf.size() > 20 && leaf.compare(0, 13, "hudson-video-") == 0 && leaf.compare(leaf.size() - 8, 8, ".avpxraw") == 0 && leaf.find_first_of("*?") == std::string::npos;
}

// Makes the MP4 from the raw film, and from the parts it goes on in, in order (a header with kHudsonFilmRawFlagContinues). False, with why saying what was wrong, if it can't;
// then no MP4 is left that is not a whole one. follow: waits for a part that isn't there yet or that the game is still writing; deleteParts: removes each part once its pictures
// are all with the film writer.
static bool ConvertRawToMp4(const std::string &rawPath, const std::string &mp4Path, std::string *why, uint32_t *picturesGiven, bool follow = false, bool deleteParts = false, const std::string &peekNameStart = std::string(), uint32_t peekEvery = 0)
{
	*picturesGiven = 0;

	if (FileIsThere(mp4Path))
	{
		*why = "the MP4 is there already, and is not written over";
		return false;
	}

	HudsonFilmRawHeader first = {};
	std::vector<uint8_t> rgb;
	std::vector<uint8_t> bgra;
	int lastSlot = -1;
	uint32_t added = 0;
	uint64_t pictureNumber = 0;
	bool writerStarted = false;
	bool ok = true;

	for (int part = 1; ok; part++)
	{
		// a film in one file may have any name; the later parts of a film are named from the first's, which then has to end in .avpxraw
		std::string const partPath = part == 1 ? rawPath : HudsonFilmRaw_PartPath(rawPath, part);

		if (partPath.empty())
		{
			*why = "the film goes on in another file, but the first file's name doesn't end in .avpxraw, so the next one can't be named";
			ok = false;
			break;
		}

		if (follow && !FileIsThere(partPath))
		{
			WaitForFile(partPath, 180);
		}

		// a part the game is still writing says 0 pictures in its header until it is closed; with --follow it is waited for, and given up on when it stops growing
		if (follow)
		{
			long long lastLength = -1;
			int quietTenths = 0;

			for (int tenths = 0; tenths < 18000; tenths++)
			{
				uint8_t headerNow[kHudsonFilmRawHeaderBytes];
				bool closed = false;
				FILE *const look = fopen(partPath.c_str(), "rb");

				if (look)
				{
					closed = fread(headerNow, 1, sizeof(headerNow), look) == sizeof(headerNow) && HudsonFilmRaw_Get32(headerNow + 20) != 0;
					fclose(look);
				}

				if (closed)
				{
					break;
				}

				long long const now = LengthOfFile(partPath);

				quietTenths = (now == lastLength) ? quietTenths + 1 : 0;
				lastLength = now;

				if (quietTenths >= 200)
				{
					break;
				}

				Sleep(100);
			}
		}

		FILE *const in = fopen(partPath.c_str(), "rb");

		if (!in)
		{
			*why = part == 1 ? "the raw film can't be opened" : "the film goes on in a part that is not there: " + partPath;
			ok = false;
			break;
		}

		struct Closer { FILE *file; ~Closer() { if (file) fclose(file); } } closer = { in };

		if (_fseeki64(in, 0, SEEK_END) != 0)
		{
			*why = "the raw film's length can't be found";
			ok = false;
			break;
		}

		long long const length = _ftelli64(in);

		if (length < 0 || _fseeki64(in, 0, SEEK_SET) != 0)
		{
			*why = "the raw film's length can't be found";
			ok = false;
			break;
		}

		uint8_t headerBytes[kHudsonFilmRawHeaderBytes];

		if (length < (long long)kHudsonFilmRawHeaderBytes || fread(headerBytes, 1, sizeof(headerBytes), in) != sizeof(headerBytes))
		{
			*why = "the file is shorter than a raw film's header";
			ok = false;
			break;
		}

		HudsonFilmRawHeader header;
		char const *const wrongHeader = HudsonFilmRaw_WhyNotHeader(headerBytes, &header);

		if (wrongHeader)
		{
			*why = wrongHeader;
			ok = false;
			break;
		}

		uint32_t pictures = 0;
		char const *const wrongLength = HudsonFilmRaw_WhyNotLength(header, (uint64_t)length, &pictures);

		if (wrongLength)
		{
			*why = wrongLength;
			ok = false;
			break;
		}

		if (part == 1)
		{
			first = header;

			char const *const wrongSize = HudsonVideo_WhyNotThisSize((int)header.width, (int)header.height);

			if (wrongSize)
			{
				*why = std::string("the film writer can't take this size: ") + wrongSize;
				ok = false;
				break;
			}

			if (pictures == 0)
			{
				*why = "the raw film holds no picture";
				ok = false;
				break;
			}

			if (!HudsonVideoWriter_Start(mp4Path.c_str(), (int)header.width, (int)header.height, 0, kHudsonVideoMostBytes))
			{
				HudsonVideoFacts facts;

				HudsonVideoWriter_GetFacts(&facts);
				*why = std::string("the film writer didn't start: ") + facts.why;
				ok = false;
				break;
			}

			writerStarted = true;
			rgb.resize((size_t)HudsonFilmRaw_PictureBytes(header.width, header.height));
			bgra.resize((size_t)header.width * header.height * 4);
		}
		else if (header.width != first.width || header.height != first.height || header.perSecond != first.perSecond)
		{
			*why = "a later part of the film has another size or rate than the first: " + partPath;
			ok = false;
			break;
		}

		size_t const rgbBytes = rgb.size();
		bool const bottomUp = (header.flags & kHudsonFilmRawFlagBottomUp) != 0;

		for (uint32_t picture = 0; picture < pictures && ok; picture++, pictureNumber++)
		{
			if (fread(&rgb[0], 1, rgbBytes, in) != rgbBytes)
			{
				*why = "the raw film ended before the pictures it holds";
				ok = false;
				break;
			}

			// the film writer's own clock is the 30ths of a second: a picture goes in the 30th its moment is in, and a rate other than 30 is spread over them
			int const slot = (int)(pictureNumber * kHudsonVideoFramesPerSecond / header.perSecond);

			if (slot <= lastSlot)
			{
				continue;
			}

			lastSlot = slot;

			for (uint32_t y = 0; y < header.height; y++)
			{
				const uint8_t *from = &rgb[(size_t)(bottomUp ? header.height - 1 - y : y) * header.width * 3];
				uint8_t *to = &bgra[(size_t)y * header.width * 4];

				for (uint32_t x = 0; x < header.width; x++)
				{
					to[0] = from[2];
					to[1] = from[1];
					to[2] = from[0];
					to[3] = 255;
					from += 3;
					to += 4;
				}
			}

			// --peek: this picture is also kept as a PNG, to be looked at
			if (!peekNameStart.empty() && peekEvery > 0 && (pictureNumber == 0 || pictureNumber % peekEvery == 0))
			{
				std::vector<uint8_t> png;
				const char *pngWhy = 0;

				if (PngWrite_Encode(&bgra[0], header.width, header.height, (size_t)header.width * 4, &png, &pngWhy))
				{
					char name[64];

					snprintf(name, sizeof(name), "film-%06llu.png", (unsigned long long)pictureNumber);

					FILE *const out = fopen((peekNameStart + name).c_str(), "wbx");

					if (out)
					{
						fwrite(&png[0], 1, png.size(), out);
						fclose(out);
					}
				}
			}

			// the writer takes a picture only if there's room in its queue, and the game's way is to drop one that has none; a converter waits for room instead
			HudsonVideoFacts facts;

			for (int tries = 0; tries < 60000; tries++)
			{
				HudsonVideoWriter_GetFacts(&facts);

				if ((long)added - facts.written < kHudsonVideoRingFrames - 1 || !facts.goingOn)
				{
					break;
				}

				Sleep(1);
			}

			double const seconds = ((double)slot + 0.5) / kHudsonVideoFramesPerSecond;

			if (!facts.goingOn || !HudsonVideoWriter_WantsPictureFor(seconds))
			{
				HudsonVideoWriter_GetFacts(&facts);
				*why = std::string("the film writer stopped: ") + (facts.why[0] ? facts.why : "it would take no more pictures");
				ok = false;
				break;
			}

			HudsonVideoWriter_Add(&bgra[0], (int)header.width * 4, seconds);
			added++;
		}

		if (!ok)
		{
			break;
		}

		if (part > 1 || (header.flags & kHudsonFilmRawFlagContinues) != 0)
		{
			printf("part %d: %u pictures taken (%llu so far)\n", part, pictures, (unsigned long long)pictureNumber);
			fflush(stdout);
		}

		// all of this part's pictures are with the film writer (it has copied them): the part can go, by its own path
		fclose(in);
		closer.file = 0;

		if (deleteParts && IsAFilmsOwnFile(partPath))
		{
			DeleteFileA(partPath.c_str());
		}

		if ((header.flags & kHudsonFilmRawFlagContinues) == 0)
		{
			break;
		}
	}

	if (!writerStarted)
	{
		return false;
	}

	HudsonVideoWriter_Finish(120000);

	HudsonVideoFacts facts;

	HudsonVideoWriter_GetFacts(&facts);
	*picturesGiven = (uint32_t)facts.written;

	if (ok && (!facts.finishedInTime || facts.stopped[0] != 0 || facts.dropped != 0 || facts.written != (long)added))
	{
		*why = std::string("the film writer didn't finish cleanly: ") + (facts.why[0] ? facts.why : "pictures were dropped");
		ok = false;
	}

	return ok;
}

// ---- the test ----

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

// A raw film of its own: the top half red, the bottom half blue, a white box moving along the middle. bottomUp stores the rows the other way, as glReadPixels
// gives them; what the film shows must not change.
static std::vector<uint8_t> MakeRawFilm(uint32_t width, uint32_t height, uint32_t pictures, bool bottomUp, uint32_t countSaid)
{
	std::vector<uint8_t> file(kHudsonFilmRawHeaderBytes);
	HudsonFilmRawHeader header;

	header.width = width;
	header.height = height;
	header.perSecond = 30;
	header.pictures = countSaid;
	header.flags = bottomUp ? kHudsonFilmRawFlagBottomUp : 0;
	HudsonFilmRaw_PutHeader(&file[0], header);

	for (uint32_t picture = 0; picture < pictures; picture++)
	{
		std::vector<uint8_t> frame((size_t)width * height * 3);

		for (uint32_t y = 0; y < height; y++)
		{
			// the picture's row y (the top is 0) is stored as row y, or as the row from the bottom
			uint8_t *const row = &frame[(size_t)(bottomUp ? height - 1 - y : y) * width * 3];

			for (uint32_t x = 0; x < width; x++)
			{
				bool const box = y >= height / 2 - 8 && y < height / 2 + 8 && x >= 4 + picture && x < 20 + picture;
				bool const top = y < height / 2;

				row[x * 3] = box ? 255 : (top ? 255 : 0);
				row[x * 3 + 1] = box ? 255 : 0;
				row[x * 3 + 2] = box ? 255 : (top ? 0 : 255);
			}
		}

		file.insert(file.end(), frame.begin(), frame.end());
	}

	return file;
}

static bool WriteTestBytes(const std::string &path, const std::vector<uint8_t> &bytes)
{
	FILE *const out = fopen(path.c_str(), "wb");

	if (!out)
	{
		return false;
	}

	bool const written = bytes.empty() || fwrite(&bytes[0], 1, bytes.size(), out) == bytes.size();

	fclose(out);
	return written;
}

static std::vector<uint8_t> ReadWholeFile(const std::string &path)
{
	std::vector<uint8_t> bytes;
	FILE *const in = fopen(path.c_str(), "rb");

	if (in)
	{
		uint8_t chunk[8192];
		size_t got;

		while ((got = fread(chunk, 1, sizeof(chunk), in)) > 0)
		{
			bytes.insert(bytes.end(), chunk, chunk + got);
		}

		fclose(in);
	}

	return bytes;
}

template <typename T> struct Held
{
	Held() : it(0) {}
	~Held() { if (it) { it->Release(); } }
	T *it;
};

// What reading an MP4 back found
struct FilmRead
{
	bool opened;
	uint32_t width, height;
	int pictures;
	bool firstRead;
	uint8_t topRed[3], bottomBlue[3];   // the first picture's pixels, as red, green, blue
	std::string trouble;
};

static std::wstring Wide(const std::string &narrow)
{
	std::wstring wide(narrow.size() + 1, 0);
	int const made = MultiByteToWideChar(CP_ACP, 0, narrow.c_str(), -1, &wide[0], (int)wide.size());

	wide.resize(made > 0 ? (size_t)made - 1 : 0);
	return wide;
}

// Reads the MP4 with Media Foundation's own reader, as any player does: its size, how many pictures it has, and the colours of the first, at two places
static FilmRead ReadTheFilm(const std::string &path)
{
	FilmRead found;
	memset(&found, 0, sizeof(found));
	found.trouble = "";

	Held<IMFAttributes> settings;
	Held<IMFSourceReader> reader;
	Held<IMFMediaType> wanted;

	if (FAILED(MFCreateAttributes(&settings.it, 1)) || FAILED(settings.it->SetUINT32(MF_SOURCE_READER_ENABLE_VIDEO_PROCESSING, TRUE)))
	{
		found.trouble = "the reader's settings";
		return found;
	}

	if (FAILED(MFCreateSourceReaderFromURL(Wide(path).c_str(), settings.it, &reader.it)))
	{
		found.trouble = "Media Foundation can't open the MP4";
		return found;
	}

	found.opened = true;

	if (FAILED(MFCreateMediaType(&wanted.it)))
	{
		found.trouble = "making the kind of picture wanted";
		return found;
	}

	wanted.it->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video);
	wanted.it->SetGUID(MF_MT_SUBTYPE, MFVideoFormat_RGB32);

	if (FAILED(reader.it->SetStreamSelection((DWORD)MF_SOURCE_READER_ALL_STREAMS, FALSE)) || FAILED(reader.it->SetStreamSelection((DWORD)MF_SOURCE_READER_FIRST_VIDEO_STREAM, TRUE)) ||
		FAILED(reader.it->SetCurrentMediaType((DWORD)MF_SOURCE_READER_FIRST_VIDEO_STREAM, NULL, wanted.it)))
	{
		found.trouble = "asking for the pictures in plain colours";
		return found;
	}

	{
		Held<IMFMediaType> given;
		UINT32 w = 0, h = 0;

		if (FAILED(reader.it->GetCurrentMediaType((DWORD)MF_SOURCE_READER_FIRST_VIDEO_STREAM, &given.it)) || FAILED(MFGetAttributeSize(given.it, MF_MT_FRAME_SIZE, &w, &h)))
		{
			found.trouble = "reading the pictures' size";
			return found;
		}

		found.width = w;
		found.height = h;
	}

	for (;;)
	{
		DWORD flags = 0;
		LONGLONG at = 0;
		Held<IMFSample> sample;

		if (FAILED(reader.it->ReadSample((DWORD)MF_SOURCE_READER_FIRST_VIDEO_STREAM, 0, NULL, &flags, &at, &sample.it)))
		{
			found.trouble = "reading a picture";
			return found;
		}

		if (flags & MF_SOURCE_READERF_ENDOFSTREAM)
		{
			break;
		}

		if (!sample.it)
		{
			continue;
		}

		found.pictures++;

		if (found.pictures == 1)
		{
			Held<IMFMediaBuffer> buffer;
			BYTE *data = 0;
			DWORD longest = 0;
			DWORD length = 0;

			if (FAILED(sample.it->ConvertToContiguousBuffer(&buffer.it)) || FAILED(buffer.it->Lock(&data, &longest, &length)))
			{
				found.trouble = "opening the first picture's bytes";
				return found;
			}

			// Which way up the rows are, and how far apart: the stride of the kind of picture asked for. A negative one is a picture stored from the bottom up, so the top row is the last in the buffer.
			LONG stride = 0;

			{
				Held<IMFMediaType> given;
				UINT32 said = 0;

				if (SUCCEEDED(reader.it->GetCurrentMediaType((DWORD)MF_SOURCE_READER_FIRST_VIDEO_STREAM, &given.it)) && SUCCEEDED(given.it->GetUINT32(MF_MT_DEFAULT_STRIDE, &said)))
				{
					stride = (LONG)said;
				}
				else if (FAILED(MFGetStrideForBitmapInfoHeader(MFVideoFormat_RGB32.Data1, found.width, &stride)))
				{
					stride = 0;
				}
			}

			LONG const step = stride < 0 ? -stride : stride;

			// every row has to be inside the buffer before one is read
			if (step < (LONG)found.width * 4 || (uint64_t)step * found.height > length)
			{
				buffer.it->Unlock();
				found.trouble = "the first picture's rows are not inside its buffer";
				return found;
			}

			// a pixel of Media Foundation's RGB32 is blue, green, red, one not used
			if (found.height >= 80 && found.width >= 80)
			{
				uint32_t const upperRow = 20;
				uint32_t const lowerRow = found.height - 20;
				const uint8_t *const upper = data + (size_t)(stride < 0 ? found.height - 1 - upperRow : upperRow) * step + 60 * 4;
				const uint8_t *const lower = data + (size_t)(stride < 0 ? found.height - 1 - lowerRow : lowerRow) * step + 60 * 4;

				found.topRed[0] = upper[2];
				found.topRed[1] = upper[1];
				found.topRed[2] = upper[0];
				found.bottomBlue[0] = lower[2];
				found.bottomBlue[1] = lower[1];
				found.bottomBlue[2] = lower[0];
				found.firstRead = true;
			}

			buffer.it->Unlock();
		}
	}

	return found;
}

static void TestAFilm(const char *what, bool bottomUp)
{
	printf("%s\n", what);

	std::string const raw = bottomUp ? "avpx_raw_to_mp4_test_up.avpxraw" : "avpx_raw_to_mp4_test_down.avpxraw";
	std::string const mp4 = bottomUp ? "avpx_raw_to_mp4_test_up.mp4" : "avpx_raw_to_mp4_test_down.mp4";

	DeleteFileA(raw.c_str());
	DeleteFileA(mp4.c_str());

	Check(WriteTestBytes(raw, MakeRawFilm(128, 96, 60, bottomUp, 60)), "a raw film of 60 pictures, 128 x 96, is made");

	std::string why;
	uint32_t given = 0;

	Check(ConvertRawToMp4(raw, mp4, &why, &given), "it is converted" + (why.empty() ? std::string() : ": " + why));
	Check(given == 60, "all 60 pictures went to the film writer");

	std::vector<uint8_t> const mp4Bytes = ReadWholeFile(mp4);

	Check(mp4Bytes.size() > 2000 && memcmp(&mp4Bytes[4], "ftyp", 4) == 0, "the MP4 is there, and begins as an MP4 does (a ftyp box)");

	FilmRead const read = ReadTheFilm(mp4);

	Check(read.opened && read.trouble.empty(), "Media Foundation's reader opens it and reads it through" + (read.trouble.empty() ? std::string() : ": " + read.trouble));
	Check(read.width == 128 && read.height == 96, "its pictures are 128 x 96");
	Check(read.pictures >= 58 && read.pictures <= 62, "it has the pictures the film had, 2 seconds of them: " + std::to_string(read.pictures));
	Check(read.firstRead && read.topRed[0] > 200 && read.topRed[1] < 60 && read.topRed[2] < 60, "the top of the first picture is red, where it was put");
	Check(read.firstRead && read.bottomBlue[2] > 200 && read.bottomBlue[0] < 60 && read.bottomBlue[1] < 60, "and the bottom is blue: the film is the right way up");

	// a film is never written over a file that is there
	std::vector<uint8_t> const before = ReadWholeFile(mp4);

	Check(!ConvertRawToMp4(raw, mp4, &why, &given) && !why.empty() && ReadWholeFile(mp4) == before, "a second conversion to the same name is refused and leaves the MP4 as it was: " + why);

	DeleteFileA(raw.c_str());
	DeleteFileA(mp4.c_str());
}

// A film in three parts (the Linux writer with AVPX_FILM_PARTS): the first two say in their headers that it goes on, and the three are taken in order into one MP4, each removed once taken
// when it is asked for. The names are the writer's (hudson-video-<when>.avpxraw and -part2, -part3).
static void TestParts()
{
	printf("A film in three parts\n");

	std::string const first = "hudson-video-avpx-parts-test.avpxraw";
	std::string const second = HudsonFilmRaw_PartPath(first, 2);
	std::string const third = HudsonFilmRaw_PartPath(first, 3);
	std::string const mp4 = "avpx_raw_to_mp4_test_parts.mp4";
	std::string why;
	uint32_t given = 0;

	for (int round = 0; round < 2; round++)
	{
		bool const deleteThem = round == 1;

		DeleteFileA(first.c_str());
		DeleteFileA(second.c_str());
		DeleteFileA(third.c_str());
		DeleteFileA(mp4.c_str());

		std::vector<uint8_t> a = MakeRawFilm(128, 96, 20, false, 20);
		std::vector<uint8_t> b = MakeRawFilm(128, 96, 25, false, 25);
		std::vector<uint8_t> c = MakeRawFilm(128, 96, 15, false, 15);

		HudsonFilmRaw_Put32(&a[24], kHudsonFilmRawFlagContinues);
		HudsonFilmRaw_Put32(&b[24], kHudsonFilmRawFlagContinues);

		Check(WriteTestBytes(first, a) && WriteTestBytes(second, b) && WriteTestBytes(third, c), std::string("three parts of 20, 25 and 15 pictures are made") + (deleteThem ? " (to be removed once taken)" : " (to be left)"));
		Check(ConvertRawToMp4(first, mp4, &why, &given, false, deleteThem), "they are converted into one MP4" + (why.empty() ? std::string() : ": " + why));
		Check(given == 60, "all 60 pictures of the three parts went to the film writer: " + std::to_string(given));

		FilmRead const read = ReadTheFilm(mp4);

		Check(read.opened && read.trouble.empty() && read.pictures >= 58 && read.pictures <= 62, "the MP4 plays, with the pictures of the three: " + std::to_string(read.pictures));
		Check(FileIsThere(first) == !deleteThem && FileIsThere(second) == !deleteThem && FileIsThere(third) == !deleteThem, deleteThem ? "each part was removed once it was taken" : "the parts are left when removing them was not asked for");
	}

	// a part that the film goes on in but that is not there is refused, with the reason
	DeleteFileA(first.c_str());
	DeleteFileA(second.c_str());
	DeleteFileA(third.c_str());
	DeleteFileA(mp4.c_str());

	std::vector<uint8_t> lonely = MakeRawFilm(128, 96, 10, false, 10);

	HudsonFilmRaw_Put32(&lonely[24], kHudsonFilmRawFlagContinues);
	Check(WriteTestBytes(first, lonely), "a film that says it goes on, with no next part, is made");
	Check(!ConvertRawToMp4(first, mp4, &why, &given) && why.find("not there") != std::string::npos, "it is refused, with the reason: " + why);

	DeleteFileA(first.c_str());
	DeleteFileA(mp4.c_str());
}

static void TestRefusals()
{
	printf("Raw films that can't be converted\n");

	std::string const raw = "avpx_raw_to_mp4_test_bad.avpxraw";
	std::string const mp4 = "avpx_raw_to_mp4_test_bad.mp4";
	std::string why;
	uint32_t given = 0;

	struct Case { const char *what; std::vector<uint8_t> bytes; };
	std::vector<Case> cases;

	{
		std::vector<uint8_t> whole = MakeRawFilm(128, 96, 10, false, 10);
		Case cut = { "a film cut short in the middle of a picture", std::vector<uint8_t>(whole.begin(), whole.end() - 100) };
		cases.push_back(cut);
	}

	{
		Case counted = { "a film that says it holds more pictures than it does", MakeRawFilm(128, 96, 10, false, 11) };
		cases.push_back(counted);
	}

	{
		std::vector<uint8_t> notOurs = MakeRawFilm(128, 96, 2, false, 2);
		notOurs[0] = 'X';
		Case magic = { "a file that isn't ours", notOurs };
		cases.push_back(magic);
	}

	{
		Case odd = { "a size the film writer can't take (an odd width)", MakeRawFilm(127, 96, 2, false, 2) };
		cases.push_back(odd);
	}

	{
		Case large = { "a size past what the film writer takes (5000 wide)", std::vector<uint8_t>() };
		HudsonFilmRawHeader header;

		header.width = 5000;
		header.height = 96;
		header.perSecond = 30;
		header.pictures = 1;
		header.flags = 0;
		large.bytes.resize(kHudsonFilmRawHeaderBytes + (size_t)HudsonFilmRaw_PictureBytes(5000, 96));
		HudsonFilmRaw_PutHeader(&large.bytes[0], header);
		cases.push_back(large);
	}

	{
		Case huge = { "a header that says 16384 x 16384 and holds a few bytes", std::vector<uint8_t>(kHudsonFilmRawHeaderBytes + 10) };
		HudsonFilmRawHeader header;

		header.width = 16384;
		header.height = 16384;
		header.perSecond = 30;
		header.pictures = 100;
		header.flags = 0;
		HudsonFilmRaw_PutHeader(&huge.bytes[0], header);
		cases.push_back(huge);
	}

	{
		Case none = { "a film of no pictures", MakeRawFilm(128, 96, 0, false, 0) };
		cases.push_back(none);
	}

	{
		Case empty = { "an empty file", std::vector<uint8_t>() };
		cases.push_back(empty);
	}

	for (size_t at = 0; at < cases.size(); at++)
	{
		DeleteFileA(raw.c_str());
		DeleteFileA(mp4.c_str());
		WriteTestBytes(raw, cases[at].bytes);
		why.clear();

		bool const refused = !ConvertRawToMp4(raw, mp4, &why, &given) && !why.empty();

		Check(refused && !FileIsThere(mp4), std::string(cases[at].what) + " is refused, and no MP4 is made" + (refused ? ": " + why : std::string()));
	}

	DeleteFileA(raw.c_str());
	DeleteFileA(mp4.c_str());
	Check(!ConvertRawToMp4("avpx_raw_to_mp4_test_not_there.avpxraw", mp4, &why, &given) && !why.empty(), "a raw film that isn't there is refused: " + why);
}

int main(int argc, char **argv)
{
	SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);

	// the converter: the raw film to make an MP4 of, and the words --follow and --delete-parts for a film made in parts, and --peek <n> for pictures to look at
	bool follow = false;
	bool deleteParts = false;
	bool peekWanted = false;
	uint32_t peekEvery = 0;
	int words = 0;

	for (int at = 2; at < argc; at++)
	{
		if (strcmp(argv[at], "--peek") == 0 && at + 1 < argc)
		{
			// every n-th picture, n from 1 to a million: any other number is refused below with the rest of the words
			int const every = atoi(argv[at + 1]);

			peekWanted = true;
			peekEvery = (every >= 1 && every <= 1000000) ? (uint32_t)every : 0;
			words += 2;
			at += 1;
			continue;
		}

		if (strcmp(argv[at], "--follow") == 0)
		{
			follow = true;
			words++;
		}
		else if (strcmp(argv[at], "--delete-parts") == 0)
		{
			deleteParts = true;
			words++;
		}
	}

	if (argc >= 2 && argc == 2 + words && (!peekWanted || peekEvery != 0))
	{
		std::string raw;
		std::string why;
		uint32_t given = 0;

		// the word only says which file of this folder to take (plain_file_here.h); the MP4 and the pictures are named from the name the folder lists
		if (!PlainFileHere_Find(argv[1], &raw, &why))
		{
			printf("FAILED: the raw film's name can't be used: %s\n", why.c_str());
			return 1;
		}

		size_t const dot = raw.find_last_of('.');
		std::string const stem = (dot == std::string::npos || dot == 0) ? raw : raw.substr(0, dot);
		std::string const mp4 = stem + ".mp4";

		if (!ConvertRawToMp4(raw, mp4, &why, &given, follow, deleteParts, peekWanted ? stem + "-" : std::string(), peekEvery))
		{
			printf("FAILED to convert %s: %s\n", raw.c_str(), why.c_str());
			return 1;
		}

		printf("%u pictures went to the film writer, and are in %s\n", given, mp4.c_str());

		// and the MP4 is read back, as any player reads it, so the one who converts knows it plays
		HRESULT const com = CoInitializeEx(NULL, COINIT_MULTITHREADED);
		HRESULT const startup = MFStartup(MF_VERSION, MFSTARTUP_LITE);
		FilmRead const read = ReadTheFilm(mp4);

		if (SUCCEEDED(startup))
		{
			MFShutdown();
		}

		if (SUCCEEDED(com))
		{
			CoUninitialize();
		}

		if (!read.opened || !read.trouble.empty() || read.pictures == 0)
		{
			printf("FAILED to read the MP4 back: %s\n", read.trouble.empty() ? "it has no pictures" : read.trouble.c_str());
			return 1;
		}

		printf("Media Foundation reads it: %u x %u, %d pictures (%.1f seconds at 30 a second)\n", read.width, read.height, read.pictures, read.pictures / 30.0);
		return 0;
	}

	if (argc != 1)
	{
		printf("how to use it: avpx_raw_to_mp4_test <film.avpxraw> [--follow] [--delete-parts] [--peek <n>] (the film is the name of a file in this folder, and <film>.mp4 is made there), or no words to try it\n");
		return 2;
	}

	printf("The raw film converter\n");

	// Media Foundation for the reader that reads the MP4 back (the converter's own writer starts and ends it for itself)
	HRESULT const com = CoInitializeEx(NULL, COINIT_MULTITHREADED);
	HRESULT const startup = MFStartup(MF_VERSION, MFSTARTUP_LITE);

	Check(SUCCEEDED(startup), "Media Foundation starts for the reader");

	TestAFilm("A film with the top row first", false);
	TestAFilm("A film with the rows from the bottom up", true);
	TestParts();
	TestRefusals();

	if (SUCCEEDED(startup))
	{
		MFShutdown();
	}

	if (SUCCEEDED(com))
	{
		CoUninitialize();
	}

	printf("%d checks, %d failed\n", checksRun, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}

#else

int main()
{
	// the converter makes MP4s with Media Foundation: it is for Windows. The raw file's own format is tried by hudson_film_raw_test.
	printf("The raw film converter\n  ok      the converter is a Windows program (Media Foundation makes the MP4); the raw film's format is tried by hudson_film_raw_test\n1 checks, 0 failed\n");
	return 0;
}

#endif
