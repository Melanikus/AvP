// See hudson_video.h. Written 2026-11-05 for the AvP port. This file knows nothing about the game, the graphics card or the video writer.
#include "hudson_video.h"

#include <string.h>

// Which picture of the film a moment belongs to, counting seconds from when recording started. A picture goes in the slot its moment belongs to, so that the film plays at real speed whatever the game's frame rate was.
int HudsonVideo_SlotAt(double seconds)
{
	if (seconds <= 0.0)
	{
		return 0;
	}

	// The limit is only there so that a number too big for an int can't turn into nonsense. It's about two years of film.
	double const slot = seconds * kHudsonVideoFramesPerSecond;

	return slot >= 2000000000.0 ? 2000000000 : (int)slot;
}

// When a slot starts in the film, in the video writer's units of 100 nanoseconds.
long long HudsonVideo_TimeOfSlot(int slot)
{
	return (long long)slot * 10000000LL / kHudsonVideoFramesPerSecond;
}

// How long a slot lasts, in the video writer's units of 100 nanoseconds.
long long HudsonVideo_SlotLength()
{
	return 10000000LL / kHudsonVideoFramesPerSecond;
}

// Where the next picture goes in the ring, or -1 if the ring is full.
int HudsonVideoQueue_PlaceToAdd(const HudsonVideoQueue &q)
{
	return q.waiting < kHudsonVideoRingFrames ? (q.first + q.waiting) % kHudsonVideoRingFrames : -1;
}

// Counts a picture as added to the ring.
void HudsonVideoQueue_Added(HudsonVideoQueue *q)
{
	q->waiting++;
}

// The place of the oldest picture waiting, or -1 if there are none.
int HudsonVideoQueue_PlaceToWrite(const HudsonVideoQueue &q)
{
	return q.waiting > 0 ? q.first : -1;
}

// Counts the oldest picture as written and moves on to the next.
void HudsonVideoQueue_Written(HudsonVideoQueue *q)
{
	q->first = (q->first + 1) % kHudsonVideoRingFrames;
	q->waiting--;
}

// Whether a film being written should stop here: when the file is full, the disk is full, or the disk will not say how much room is left.
HudsonVideoStop HudsonVideo_ShouldStop(long long bytesSoFar, long long mostBytes, long long bytesFree)
{
	if (bytesSoFar >= mostBytes)
	{
		return kHudsonVideoFileIsFull;
	}

	if (bytesFree < 0)
	{
		return kHudsonVideoDiskWontSay;
	}

	if (bytesFree < kHudsonVideoDiskToLeave)
	{
		return kHudsonVideoDiskIsFull;
	}

	return kHudsonVideoGoOn;
}

// Whether there is room to start a film: room for the largest it might be as well as what is left alone. Not knowing is not room.
bool HudsonVideo_DiskHasRoom(long long bytesFree, long long mostBytes)
{
	return bytesFree >= 0 && bytesFree - kHudsonVideoDiskToLeave >= mostBytes;
}

// Why a picture of this size cannot be recorded, in words, or nothing if it can.
const char *HudsonVideo_WhyNotThisSize(int width, int height)
{
	if (width <= 0 || height <= 0)
	{
		return "the picture has no size";
	}

	if (width % 2 != 0 || height % 2 != 0)
	{
		return "H.264 can only take a picture whose width and height are even";
	}

	if (width > kHudsonVideoMostWidth || height > kHudsonVideoMostHeight)
	{
		return "the picture is bigger than this will record";
	}

	return 0;
}

// How many bits a second to ask the encoder for: six for each pixel of the picture.
int HudsonVideo_BitsPerSecond(int width, int height)
{
	return width * height * 6;
}

// Copies a picture's rows, four bytes a pixel, from a source with the given pitch into a packed buffer. False if the pitch is too small for the width.
bool HudsonVideo_CopyPicture(uint8_t *to, int width, int height, const uint8_t *from, int pitch)
{
	if (pitch < width * 4)
	{
		return false;
	}

	for (int y = 0; y < height; y++)
	{
		memcpy(to + y * width * 4, from + y * pitch, width * 4);
	}

	return true;
}

// A letter that may be in a film's or a step's name: small letters, digits and '-' (see hudson_video.h)
static bool IsANameLetter(char c)
{
	return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-';
}

// Makes the name of a clip from the film's name (hudson-video-, then its letters, then .mp4) and the step that ended it, which may have only small letters, digits and '-'. False if either does not fit.
bool HudsonVideo_ClipName(const char *filmName, const char *step, char *out, size_t outSize)
{
	static const char kStart[] = "hudson-video-";
	static const char kEnd[] = ".mp4";
	static const char kPicture[] = ".png";
	size_t const startLength = sizeof(kStart) - 1;
	size_t const endLength = sizeof(kEnd) - 1;
	size_t const pictureLength = sizeof(kPicture) - 1;

	if (!filmName || !step || !out || outSize == 0)
	{
		return false;
	}

	// The film's name: "hudson-video-", then only the name's letters, then ".mp4"
	size_t const filmLength = strlen(filmName);

	if (filmLength <= startLength + endLength || strncmp(filmName, kStart, startLength) != 0 || strcmp(filmName + filmLength - endLength, kEnd) != 0)
	{
		return false;
	}

	size_t const baseLength = filmLength - endLength;

	for (size_t i = 0; i < baseLength; i++)
	{
		if (!IsANameLetter(filmName[i]))
		{
			return false;
		}
	}

	// The step: a picture's name loses its ".png"; then it's 1 to kHudsonVideoLongestStep of the name's letters
	size_t stepLength = strlen(step);

	if (stepLength > pictureLength && strcmp(step + stepLength - pictureLength, kPicture) == 0)
	{
		stepLength -= pictureLength;
	}

	if (stepLength == 0 || stepLength > kHudsonVideoLongestStep)
	{
		return false;
	}

	for (size_t i = 0; i < stepLength; i++)
	{
		if (!IsANameLetter(step[i]))
		{
			return false;
		}
	}

	// The film's name without ".mp4", '-', the step, ".mp4", and the 0 that ends it
	if (baseLength + 1 + stepLength + endLength + 1 > outSize)
	{
		return false;
	}

	memcpy(out, filmName, baseLength);
	out[baseLength] = '-';
	memcpy(out + baseLength + 1, step, stepLength);
	memcpy(out + baseLength + 1 + stepLength, kEnd, endLength);

	// The 0 that ends the name, on a line of its own: the check above counted room for it
	out[baseLength + 1 + stepLength + endLength] = 0;
	return true;
}
