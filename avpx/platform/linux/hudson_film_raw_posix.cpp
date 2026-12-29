// The film writer of a Linux run: the pictures as they are, in a raw file of our own. Written 2026-12-15 for the AvP port.
//
// It is hudson_video_writer.cpp's twin (the same functions, the same promises: hudson_video_writer.h, hudson_video.h) with a different file. Windows' writer
// hands each picture to Media Foundation, which makes an MP4; this writes it to a raw film (hudson_film_raw.h), and a program on Windows makes the MP4 from that
// with the game's own writer. Nothing is downloaded and nothing is added to what the game needs.
//
// HOW IT WORKS, as the Windows one: whoever has a picture copies it into a place in a small queue, and a thread of the writer's own takes pictures out
// and writes them, so when the disk is slow only that thread waits and the game's frame time doesn't change. A full queue drops the picture and counts it.
// The file is made in the run's own folder, as a new file only and never through a link (plain_write.h), and nothing is written to the data folder.
//
// THE DISK. A raw picture is 3 bytes a pixel. The writer stops, and says so, when the file reaches the most it was given, or when the disk would be left
// with less than hudson_video.h says to leave, and it never starts on a disk that won't say how much room is left. When it ends it says how big the file is.
//
// PARTS (added 2026-12-15 for a film too long for one file: a whole level at 1920 x 1080 is about 50 GB). With AVPX_FILM_PARTS=<n> in the environment (2 to 8) the
// film does not stop at the most a file may hold: it goes on in a new file, hudson-video-<when>-part2.avpxraw and so on (hudson_film_raw.h, HudsonFilmRaw_PartPath),
// and the file it leaves says so in its header (the flag kHudsonFilmRawFlagContinues). At most <n> parts are on disk at once: a part is made only when the part
// <n> before it is gone, which is the converter taking it out of the way once it has encoded it; until then the writer waits, and the pictures the game gives
// meanwhile are waited for by the game (a film in parts is for a run that does not measure time: no picture is dropped, the game waits up to ten minutes for a place in the
// queue), and after two minutes of the writer waiting the film stops, and says so. Without the word the film is
// one file and stops at the most a file may hold, as before.

#include "hudson_video_writer.h"
#include "hudson_video.h"
#include "hudson_film_raw.h"
#include "plain_write.h"
#include "logstring.h"

#include <sys/stat.h>
#include <sys/statvfs.h>
#include <stdlib.h>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <new>
#include <string>
#include <system_error>
#include <thread>
#include <vector>

#include <stdio.h>
#include <string.h>

// What the film writer keeps for itself: the one recording, its queue and its numbers
namespace
{
	// There's only ever one film, so there's only one of these. It is made once and never given back, because the end of a run can come from another
	// thread while a picture is being copied, and this way there's nothing to pull out from under it.
	struct Recording
	{
		std::mutex lock;                       // looks after queue, bytes, stopped, why and done
		std::condition_variable wake;          // tells the writer's thread there's something to do
		std::condition_variable doneSignal;    // tells Finish the thread is through
		HudsonVideoQueue queue;
		std::vector<uint8_t> pictures;         // kHudsonVideoRingFrames of them, one after another, as the game gives them (4 bytes a pixel)
		int slots[kHudsonVideoRingFrames];
		int width, height, pictureBytes;
		int breakAtPicture;
		long long mostBytes;
		long long bytes;
		std::string path;
		std::string folder;
		FILE *file;
		std::thread thread;
		int lastSlot;                          // only the thread that adds pictures uses this
		int slotWritten;                       // the writer thread's: the moment of the last picture it wrote, -1 before the first
		std::vector<uint8_t> lastBlock;        // the last picture written, held for a moment the game drew nothing for
		uint32_t picturesInFile;               // how many pictures the file being written holds, the held ones too
		int part;                              // the file being written is this part of the film: 1 for the first
		int partsOnDisk;                       // 0: one file, which stops at the most a file may hold; 2 to 8: parts, with this many on disk at most
		long long closedBytes;                 // the bytes of the parts already closed
		long long closedPictures;              // the pictures of the parts already closed
		char stopped[16];
		char why[256];
		bool started;
		bool finishedInTime;
		bool done;
		std::atomic<int> goingOn;
		std::atomic<int> finishAsked;
		std::atomic<long> written;
		std::atomic<long> dropped;
		std::atomic<long> noPicture;

		// Starts a recording with nothing started, nothing queued and no room used
		Recording() : file(0), lastSlot(-1), slotWritten(-1), picturesInFile(0), part(1), partsOnDisk(0), closedBytes(0), closedPictures(0), started(false), finishedInTime(false), done(false), goingOn(0), finishAsked(0), written(0), dropped(0), noPicture(0)
		{
			queue.first = queue.waiting = 0;
			width = height = pictureBytes = breakAtPicture = 0;
			mostBytes = bytes = 0;
			stopped[0] = why[0] = 0;
			slots[0] = 0;
		}
	};

	// The one recording, made once and never given back
	Recording &video = *new Recording;

	// Bytes free where the file goes, or -1 if the disk won't say
	long long BytesFreeOnTheDisk()
	{
		struct statvfs about;

		if (statvfs(video.folder.empty() ? "." : video.folder.c_str(), &about) != 0)
		{
			return -1;
		}

		return (long long)about.f_bavail * (long long)about.f_frsize;
	}

	// How far the game has got: the pictures a slot missed are counted, and the film holds the picture before them
	void ReachedSlot(int slot)
	{
		int const missed = slot - video.lastSlot - 1;

		if (missed > 0)
		{
			video.noPicture += missed;
		}

		video.lastSlot = slot;
	}

	// The most pictures held for one moment the game drew nothing for: two seconds of film. A longer stop is shorter in the film than it was, and that is said.
	static const int kMostHeld = 2 * kHudsonVideoFramesPerSecond;

	// Writes bytes to the film's file; false, and the film stops (the run goes on), when the file cannot be written
	bool WriteBytes(const uint8_t *bytes, size_t count)
	{
		if (fwrite(bytes, 1, count, video.file) != count)
		{
			HudsonVideoWriter_StopBecause("write", "the file couldn't be written, so the film stops here and the run goes on");
			return false;
		}

		{
			std::lock_guard<std::mutex> hold(video.lock);
			video.bytes += (long long)count;
		}

		return true;
	}

	// A film made in parts is for a run that does not measure time (at 1920 x 1080 the game draws slower than the film is made, and the converter slower still): the game waits for
	// a place in the queue, up to ten minutes, and no picture is dropped, instead of the usual way (a full queue drops the picture and counts it). -1 if there is still no place.
	int WaitForAPlace()
	{
		int place = -1;

		for (int waited = 0; waited < 600000; waited++)
		{
			{
				std::lock_guard<std::mutex> hold(video.lock);
				place = HudsonVideoQueue_PlaceToAdd(video.queue);
			}

			if (place >= 0 || !video.goingOn || video.finishAsked)
			{
				break;
			}

			std::this_thread::sleep_for(std::chrono::milliseconds(1));
		}

		return place;
	}

	// The header of the file being written, with its own count of pictures; continues says the film goes on in the next file
	bool WriteTheHeader(bool continues)
	{
		HudsonFilmRawHeader header;
		uint8_t bytes[kHudsonFilmRawHeaderBytes];

		header.width = (uint32_t)video.width;
		header.height = (uint32_t)video.height;
		header.perSecond = (uint32_t)kHudsonVideoFramesPerSecond;
		header.pictures = video.picturesInFile;
		header.flags = continues ? kHudsonFilmRawFlagContinues : 0;
		HudsonFilmRaw_PutHeader(bytes, header);
		return fseek(video.file, 0, SEEK_SET) == 0 && fwrite(bytes, 1, sizeof(bytes), video.file) == sizeof(bytes);
	}

	// Whether part n of the film still has its file (the converter takes a part out of the way once it has encoded it)
	bool PartIsStillThere(int part)
	{
		std::string const name = HudsonFilmRaw_PartPath(video.path, part);
		struct stat about;

		return !name.empty() && stat(name.c_str(), &about) == 0;
	}

	// The most the writer waits for a part to be taken, in tenths of a second: two minutes
	static const int kMostTenthsWaitingForAPart = 1200;

	// The film goes on in a new file: the one being written is finished (its header counts its own pictures and says another follows), and the next part is made, as
	// a new file only. False, with the film stopped and why said, if that can't be done.
	bool RollToTheNextPart()
	{
		int const next = video.part + 1;

		// at most partsOnDisk parts at once: the one that would be one too many has to be gone
		for (int waited = 0; video.goingOn && PartIsStillThere(next - video.partsOnDisk) && waited < kMostTenthsWaitingForAPart; waited++)
		{
			std::this_thread::sleep_for(std::chrono::milliseconds(100));
		}

		if (!video.goingOn)
		{
			return false;
		}

		if (PartIsStillThere(next - video.partsOnDisk))
		{
			HudsonVideoWriter_StopBecause("part_not_taken", "the earlier part of the film was not taken away in two minutes, so the film stops here and the run goes on");
			return false;
		}

		std::string const name = HudsonFilmRaw_PartPath(video.path, next);

		if (name.empty() || !WriteTheHeader(true))
		{
			HudsonVideoWriter_StopBecause("finish", "couldn't finish a part of the film, so the film stops here and the run goes on");
			return false;
		}

		fclose(video.file);
		video.file = 0;

		{
			std::lock_guard<std::mutex> hold(video.lock);
			video.closedBytes += video.bytes;
			video.bytes = 0;
		}

		video.closedPictures += video.picturesInFile;
		video.picturesInFile = 0;

		std::string refused;

		video.file = PlainWrite_FOpen(name, "wbx", &refused);

		if (!video.file)
		{
			HudsonVideoWriter_StopBecause("part", "couldn't make the next part of the film (it may be there already, or be a link), so the film stops here and the run goes on");
			return false;
		}

		video.part = next;

		// the new part's header place, written whole now and again when it is closed
		if (!WriteTheHeader(false))
		{
			HudsonVideoWriter_StopBecause("part", "couldn't write the first bytes of the next part of the film, so the film stops here and the run goes on");
			return false;
		}

		{
			std::lock_guard<std::mutex> hold(video.lock);
			video.bytes = (long long)kHudsonFilmRawHeaderBytes;
		}

		return true;
	}

	// Writes the picture in a place of the queue as red, green, blue, the top row first, after the picture before it again for each moment between that the
	// game drew nothing for (the film is held, so it plays at real speed). False if it can't be written.
	bool WriteOnePicture(int place)
	{
		static std::vector<uint8_t> block;
		size_t const bytesInBlock = (size_t)HudsonFilmRaw_PictureBytes((uint32_t)video.width, (uint32_t)video.height);

		// a film made in parts goes on in a new file when this one has reached the most a file may hold (made now, so no part is made that stays empty)
		if (video.partsOnDisk > 0 && video.bytes >= video.mostBytes && !RollToTheNextPart())
		{
			return false;
		}

		long const number = video.written + 1;

		if (video.breakAtPicture > 0 && number == video.breakAtPicture)
		{
			HudsonVideoWriter_StopBecause("break", "the film was made to fail here to prove that a run survives it (break=video), so the film stops and the run goes on");
			return false;
		}

		block.resize(bytesInBlock);

		uint8_t const *from = &video.pictures[(size_t)place * video.pictureBytes];
		uint8_t *to = &block[0];

		for (int pixel = 0; pixel < video.width * video.height; pixel++)
		{
			// the game's pixel is blue, green, red, then one byte that is not used
			to[0] = from[2];
			to[1] = from[1];
			to[2] = from[0];
			from += 4;
			to += 3;
		}

		// the moments between this picture and the last that the game drew nothing for: the last picture held, up to the most
		if (video.slotWritten >= 0 && !video.lastBlock.empty())
		{
			int held = video.slots[place] - video.slotWritten - 1;

			for (; held > 0 && held <= kMostHeld; held--)
			{
				if (!WriteBytes(&video.lastBlock[0], bytesInBlock))
				{
					return false;
				}

				video.picturesInFile++;
			}

			if (held > kMostHeld)
			{
				for (int again = 0; again < kMostHeld; again++)
				{
					if (!WriteBytes(&video.lastBlock[0], bytesInBlock))
					{
						return false;
					}

					video.picturesInFile++;
				}
			}
		}

		if (!WriteBytes(&block[0], bytesInBlock))
		{
			return false;
		}

		video.picturesInFile++;
		video.written++;
		video.slotWritten = video.slots[place];
		video.lastBlock.swap(block);
		return true;
	}

	// Stops the film when the disk would be left with less than hudson_video.h says to leave, or the file has reached the most it may hold (a part then starts when parts are on)
	void StopIfThereIsNoRoom()
	{
		long long bytesSoFar;

		{
			std::lock_guard<std::mutex> hold(video.lock);
			bytesSoFar = video.bytes;
		}

		switch (HudsonVideo_ShouldStop(video.partsOnDisk > 0 ? 0 : bytesSoFar, video.mostBytes, BytesFreeOnTheDisk()))
		{
			case kHudsonVideoFileIsFull:
				HudsonVideoWriter_StopBecause("file_full", "the film reached the most a file may hold, so it stops here and the run goes on");
				break;

			case kHudsonVideoDiskIsFull:
				HudsonVideoWriter_StopBecause("disk_full", "the disk is nearly full, so the film stops here and the run goes on");
				break;

			case kHudsonVideoDiskWontSay:
				HudsonVideoWriter_StopBecause("disk_unknown", "the disk won't say how much room is left, so the film stops here and the run goes on");
				break;

			default:
				break;
		}
	}

	// The writer's own thread: takes pictures from the queue and writes them, so a slow disk waits only here; ends when the film is finished
	void WriterThread()
	{
		for (;;)
		{
			bool thatIsTheEnd;

			{
				std::unique_lock<std::mutex> hold(video.lock);

				// It looks now and then even if it isn't woken, so that it can't miss being told something
				video.wake.wait_for(hold, std::chrono::milliseconds(100));

				// This is read before writing what's waiting, so that a picture added just before the end was asked for can't be left behind
				thatIsTheEnd = video.finishAsked != 0;
			}

			for (;;)
			{
				int place;

				{
					std::lock_guard<std::mutex> hold(video.lock);
					place = HudsonVideoQueue_PlaceToWrite(video.queue);
				}

				if (place < 0 || !video.goingOn || !WriteOnePicture(place))
				{
					break;
				}

				{
					std::lock_guard<std::mutex> hold(video.lock);
					HudsonVideoQueue_Written(&video.queue);
				}

				StopIfThereIsNoRoom();
			}

			if (!video.goingOn || thatIsTheEnd)
			{
				break;
			}
		}

		// The count of pictures goes into the header, so a file that ended properly says how many it holds; one that didn't says 0, and what is there is the film. The last
		// file of a film made in parts doesn't say another follows.
		if (video.file)
		{
			if (!WriteTheHeader(false))
			{
				HudsonVideoWriter_StopBecause("finish", "couldn't finish the film's header, though the pictures written can still be read");
			}

			fclose(video.file);
			video.file = 0;
		}

		video.goingOn = 0;

		{
			std::lock_guard<std::mutex> hold(video.lock);
			video.done = true;
		}

		video.doneSignal.notify_all();
	}
}

// Starts a film at the path: for a picture size, the picture to break at and the most bytes; refused when a film is not yet finished, the disk will not say how much room is left, or the file cannot be made as a new file
bool HudsonVideoWriter_Start(const char *path, int width, int height, int breakAtPicture, long long mostBytes)
{
	// A film whose thread hasn't finished could still be using all of this, so another can't start
	if (video.started && !video.finishedInTime)
	{
		return false;
	}

	{
		std::lock_guard<std::mutex> hold(video.lock);
		video.queue.first = video.queue.waiting = 0;
		video.bytes = 0;
		video.stopped[0] = video.why[0] = 0;
		video.done = false;
	}

	video.pictures.clear();
	video.lastSlot = -1;
	video.slotWritten = -1;
	video.picturesInFile = 0;
	video.part = 1;
	video.closedBytes = 0;
	video.closedPictures = 0;
	video.partsOnDisk = 0;
	video.lastBlock.clear();
	video.started = video.finishedInTime = false;
	video.goingOn = video.finishAsked = 0;
	video.written = video.dropped = video.noPicture = 0;
	video.width = width;
	video.height = height;
	video.breakAtPicture = breakAtPicture;
	video.mostBytes = mostBytes;

	// parts, when asked for: 2 to 8 on disk at once. The word comes from outside the game (the environment), so it is never turned into a
	// number by working one out from its letters: it is compared, as a whole, with each number from 2 to 8 written out, and the number kept is
	// the one counted here. Any other word is refused, and the log says so; the film is then one file, as when nothing is asked.
	// (Modified 2026-12-17 for the AvP port: the word is compared whole, and a refused word is said.)
	{
		static const int kFewestPartsOnDisk = 2;
		static const int kMostPartsOnDisk = 8;
		char const *const asked = getenv("AVPX_FILM_PARTS");

		if (asked && asked[0])
		{
			for (int parts = kFewestPartsOnDisk; parts <= kMostPartsOnDisk; parts++)
			{
				if (std::to_string(parts) == asked)
				{
					video.partsOnDisk = parts;
				}
			}

			if (video.partsOnDisk == 0)
			{
				LogString("video: AVPX_FILM_PARTS is not a number from 2 to 8, so it is not used: the film is one file, which stops at the most a file may hold");
			}
		}
	}

	const char *const wrongSize = HudsonVideo_WhyNotThisSize(width, height);

	if (wrongSize)
	{
		HudsonVideoWriter_StopBecause("size", wrongSize);
		return false;
	}

	if (!path || !path[0])
	{
		HudsonVideoWriter_StopBecause("start", "the film has no path to be written to");
		return false;
	}

	video.path = path;
	video.folder = video.path;

	size_t const lastSlash = video.folder.find_last_of("/\\");

	video.folder = (lastSlash == std::string::npos) ? std::string() : video.folder.substr(0, lastSlash + 1);

	video.pictureBytes = width * height * 4;

	try
	{
		video.pictures.assign((size_t)video.pictureBytes * kHudsonVideoRingFrames, 0);
	}
	catch (const std::bad_alloc &)
	{
		HudsonVideoWriter_StopBecause("start", "there isn't the memory for the queue of pictures");
		return false;
	}

	long long const bytesFree = BytesFreeOnTheDisk();

	if (bytesFree < 0)
	{
		HudsonVideoWriter_StopBecause("disk_unknown", "the disk won't say how much room is left, so there's no film, because it could fill the disk, and the run goes on");
		return false;
	}

	if (!HudsonVideo_DiskHasRoom(bytesFree, mostBytes))
	{
		char why[256];

		snprintf(why, sizeof(why), "there's no room on the disk for a film of up to %lld bytes and %lld left over, so there's no film, and the run goes on", mostBytes, kHudsonVideoDiskToLeave);
		HudsonVideoWriter_StopBecause("disk_full", why);
		return false;
	}

	// a new file, in the run's own folder, never through a link
	std::string refused;

	video.file = PlainWrite_FOpen(video.path, "wbx", &refused);

	if (!video.file)
	{
		HudsonVideoWriter_StopBecause("start", "couldn't make the file (it may be there already, or be a link), so there's no film, and the run goes on");
		return false;
	}

	// the header's place, written whole now and again at the end with the count
	{
		HudsonFilmRawHeader header;
		uint8_t bytes[kHudsonFilmRawHeaderBytes];

		header.width = (uint32_t)width;
		header.height = (uint32_t)height;
		header.perSecond = (uint32_t)kHudsonVideoFramesPerSecond;
		header.pictures = 0;
		header.flags = 0;
		HudsonFilmRaw_PutHeader(bytes, header);

		if (fwrite(bytes, 1, sizeof(bytes), video.file) != sizeof(bytes))
		{
			fclose(video.file);
			video.file = 0;
			HudsonVideoWriter_StopBecause("start", "couldn't write the file's first bytes, so there's no film, and the run goes on");
			return false;
		}

		video.bytes = (long long)sizeof(bytes);
	}

	video.goingOn = 1;

	try
	{
		video.thread = std::thread(WriterThread);
	}
	catch (const std::system_error &)
	{
		video.goingOn = 0;
		fclose(video.file);
		video.file = 0;
		HudsonVideoWriter_StopBecause("start", "couldn't start the writer's thread");
		return false;
	}

	video.started = true;
	return video.goingOn != 0;
}

// Whether the film wants a picture now: false when it is not going on or is being finished; with parts on, the game waits for a place in the queue, else a picture for a time already had is not wanted
bool HudsonVideoWriter_WantsPictureFor(double seconds)
{
	if (!video.goingOn || video.finishAsked)
	{
		return false;
	}

	int const slot = HudsonVideo_SlotAt(seconds);

	if (slot <= video.lastSlot)
	{
		return false;
	}

	int place;

	{
		std::lock_guard<std::mutex> hold(video.lock);
		place = HudsonVideoQueue_PlaceToAdd(video.queue);
	}

	if (place < 0 && video.partsOnDisk > 0)
	{
		place = WaitForAPlace();
	}

	if (place < 0)
	{
		video.dropped++;
		ReachedSlot(slot);
		return false;
	}

	return true;
}

// Copies a picture into the queue for the writer; a full queue drops it and counts it
void HudsonVideoWriter_Add(const uint8_t *picture, int pitch, double seconds)
{
	if (!video.goingOn || video.finishAsked)
	{
		return;
	}

	int const slot = HudsonVideo_SlotAt(seconds);

	if (slot <= video.lastSlot)
	{
		return;
	}

	int place;

	{
		std::lock_guard<std::mutex> hold(video.lock);
		place = HudsonVideoQueue_PlaceToAdd(video.queue);
	}

	if (place < 0 && video.partsOnDisk > 0)
	{
		place = WaitForAPlace();
	}

	if (place < 0)
	{
		video.dropped++;
		ReachedSlot(slot);
		return;
	}

	// Only this thread adds, so this place stays free, and the writer's thread won't look at it until it's counted below
	if (!HudsonVideo_CopyPicture(&video.pictures[(size_t)place * video.pictureBytes], video.width, video.height, picture, pitch))
	{
		HudsonVideoWriter_StopBecause("grab", "the frame's rows are shorter than the film's, so the film stops here and the run goes on");
		return;
	}

	video.slots[place] = slot;

	{
		std::lock_guard<std::mutex> hold(video.lock);
		HudsonVideoQueue_Added(&video.queue);
	}

	ReachedSlot(slot);
	video.wake.notify_one();
}

// Stops the film with a word and a reason, the first time only
void HudsonVideoWriter_StopBecause(const char *word, const char *reason)
{
	{
		std::lock_guard<std::mutex> hold(video.lock);

		if (video.stopped[0] == 0)
		{
			snprintf(video.stopped, sizeof(video.stopped), "%s", word);
			snprintf(video.why, sizeof(video.why), "%s", reason);
		}
	}

	video.goingOn = 0;
}

// Asks the film to finish and waits up to the milliseconds given for the writer to end
void HudsonVideoWriter_Finish(unsigned long mostMilliseconds)
{
	if (!video.started || video.finishAsked.exchange(1) != 0)
	{
		return;
	}

	video.wake.notify_one();

	bool finished;

	{
		std::unique_lock<std::mutex> hold(video.lock);
		finished = video.doneSignal.wait_for(hold, std::chrono::milliseconds(mostMilliseconds), [] { return video.done; });
	}

	if (finished)
	{
		video.finishedInTime = true;

		if (video.thread.joinable())
		{
			video.thread.join();
		}

		// how big it came out, said once
		char line[200];

		if (video.part > 1)
		{
			snprintf(line, sizeof(line), "video: the raw film %s and its later parts (%d files, the last one %s) hold %lld pictures (%ld of them the game's own, the rest held for moments it drew nothing for) and are %lld bytes ; the Windows converter makes the MP4 from them in order",
				video.path.c_str(), video.part, HudsonFilmRaw_PartPath(video.path, video.part).c_str(), video.closedPictures + (long long)video.picturesInFile, video.written.load(), video.closedBytes + video.bytes);
		}
		else
		{
			snprintf(line, sizeof(line), "video: the raw film %s holds %u pictures (%ld of them the game's own, the rest held for moments it drew nothing for) and is %lld bytes ; the Windows converter makes the MP4 from it", video.path.c_str(),
				video.picturesInFile, video.written.load(), video.bytes);
	
		}

		LogString(line);
	}
	else
	{
		HudsonVideoWriter_StopBecause("finish", "the writer didn't finish in time, so the run goes on without it. What was written so far can still be read");
	}
}

// Gives the facts of the film: bytes, pictures, dropped pictures, whether it stopped and why
void HudsonVideoWriter_GetFacts(HudsonVideoFacts *facts)
{
	memset(facts, 0, sizeof(*facts));

	{
		std::lock_guard<std::mutex> hold(video.lock);
		facts->bytes = video.closedBytes + video.bytes;
		memcpy(facts->stopped, video.stopped, sizeof(facts->stopped));
		memcpy(facts->why, video.why, sizeof(facts->why));
	}

	facts->started = video.started;
	facts->goingOn = video.goingOn != 0;
	facts->finishedInTime = video.finishedInTime;
	facts->written = video.written;
	facts->width = video.width;
	facts->height = video.height;
	facts->dropped = video.dropped;
	facts->noPicture = video.noPicture;
}
