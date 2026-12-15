// The converter from the Linux game's raw film to an MP4, and its test, in one program. Written 2026-12-15 for the AvP port.
//
// THE CONVERTER. The Linux game films itself into a raw file of our own (3dc/avp/hudson_film_raw.h), because it takes no library to make an MP4. This reads
// that file and hands each picture to the game's OWN film writer (3dc/avp/hudson_video_writer.cpp, Media Foundation, which knows nothing about the game), so the
// MP4 is made exactly as a Windows run's film is:
//
//   avpx_raw_to_mp4_test <film.avpxraw> <film.mp4>      makes the MP4; the raw file is left, and can be deleted once the MP4 plays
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
#include "hudson_video.h"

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

// Makes the MP4 from the raw film. False, with why saying what was wrong, if it can't; then no MP4 is left that is not a whole one.
static bool ConvertRawToMp4(const std::string &rawPath, const std::string &mp4Path, std::string *why, uint32_t *picturesGiven)
{
	*picturesGiven = 0;

	if (FileIsThere(mp4Path))
	{
		*why = "the MP4 is there already, and is not written over";
		return false;
	}

	FILE *const in = fopen(rawPath.c_str(), "rb");

	if (!in)
	{
		*why = "the raw film can't be opened";
		return false;
	}

	struct Closer { FILE *file; ~Closer() { fclose(file); } } closer = { in };

	if (_fseeki64(in, 0, SEEK_END) != 0)
	{
		*why = "the raw film's length can't be found";
		return false;
	}

	long long const length = _ftelli64(in);

	if (length < 0 || _fseeki64(in, 0, SEEK_SET) != 0)
	{
		*why = "the raw film's length can't be found";
		return false;
	}

	uint8_t headerBytes[kHudsonFilmRawHeaderBytes];

	if (length < (long long)kHudsonFilmRawHeaderBytes || fread(headerBytes, 1, sizeof(headerBytes), in) != sizeof(headerBytes))
	{
		*why = "the file is shorter than a raw film's header";
		return false;
	}

	HudsonFilmRawHeader header;
	char const *const wrongHeader = HudsonFilmRaw_WhyNotHeader(headerBytes, &header);

	if (wrongHeader)
	{
		*why = wrongHeader;
		return false;
	}

	uint32_t pictures = 0;
	char const *const wrongLength = HudsonFilmRaw_WhyNotLength(header, (uint64_t)length, &pictures);

	if (wrongLength)
	{
		*why = wrongLength;
		return false;
	}

	char const *const wrongSize = HudsonVideo_WhyNotThisSize((int)header.width, (int)header.height);

	if (wrongSize)
	{
		*why = std::string("the film writer can't take this size: ") + wrongSize;
		return false;
	}

	if (pictures == 0)
	{
		*why = "the raw film holds no picture";
		return false;
	}

	if (!HudsonVideoWriter_Start(mp4Path.c_str(), (int)header.width, (int)header.height, 0, kHudsonVideoMostBytes))
	{
		HudsonVideoFacts facts;

		HudsonVideoWriter_GetFacts(&facts);
		*why = std::string("the film writer didn't start: ") + facts.why;
		return false;
	}

	size_t const rgbBytes = (size_t)HudsonFilmRaw_PictureBytes(header.width, header.height);
	std::vector<uint8_t> rgb(rgbBytes);
	std::vector<uint8_t> bgra((size_t)header.width * header.height * 4);
	bool const bottomUp = (header.flags & kHudsonFilmRawFlagBottomUp) != 0;
	int lastSlot = -1;
	uint32_t added = 0;
	bool ok = true;

	for (uint32_t picture = 0; picture < pictures && ok; picture++)
	{
		if (fread(&rgb[0], 1, rgbBytes, in) != rgbBytes)
		{
			*why = "the raw film ended before the pictures it holds";
			ok = false;
			break;
		}

		// the film writer's own clock is the 30ths of a second: a picture goes in the 30th its moment is in, and a rate other than 30 is spread over them
		int const slot = (int)((uint64_t)picture * kHudsonVideoFramesPerSecond / header.perSecond);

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

static bool WriteFile(const std::string &path, const std::vector<uint8_t> &bytes)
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

	Check(WriteFile(raw, MakeRawFilm(128, 96, 60, bottomUp, 60)), "a raw film of 60 pictures, 128 x 96, is made");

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
		WriteFile(raw, cases[at].bytes);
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

	// the converter: the raw film and the MP4 to make
	if (argc == 3)
	{
		std::string why;
		uint32_t given = 0;

		if (!ConvertRawToMp4(argv[1], argv[2], &why, &given))
		{
			printf("FAILED to convert %s: %s\n", argv[1], why.c_str());
			return 1;
		}

		printf("%u pictures went to the film writer, and are in %s\n", given, argv[2]);

		// and the MP4 is read back, as any player reads it, so the one who converts knows it plays
		HRESULT const com = CoInitializeEx(NULL, COINIT_MULTITHREADED);
		HRESULT const startup = MFStartup(MF_VERSION, MFSTARTUP_LITE);
		FilmRead const read = ReadTheFilm(argv[2]);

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
		printf("how to use it: avpx_raw_to_mp4_test <film.avpxraw> <film.mp4>, or no words to try it\n");
		return 2;
	}

	printf("The raw film converter\n");

	// Media Foundation for the reader that reads the MP4 back (the converter's own writer starts and ends it for itself)
	HRESULT const com = CoInitializeEx(NULL, COINIT_MULTITHREADED);
	HRESULT const startup = MFStartup(MF_VERSION, MFSTARTUP_LITE);

	Check(SUCCEEDED(startup), "Media Foundation starts for the reader");

	TestAFilm("A film with the top row first", false);
	TestAFilm("A film with the rows from the bottom up", true);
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
