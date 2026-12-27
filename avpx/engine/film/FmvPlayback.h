// Modified 2026-11-05 for the AvP port:
//   says how big a film's ring of sound has to be, so a film with very little sound can't freeze
// Modified 2026-11-30 for the AvP port:
//   a film's own clock, which says when each frame is due (FmvPlayback_FrameDueMs)
#ifndef _FmvPlayback_h_
#define _FmvPlayback_h_

#include <stdint.h>


#include "RingBuffer.h"
#include "AudioStreaming.h"
#include "TextureManager.h"

// What a film's calls give back: all well, no such file, or an error.
enum fmvErrors
{
	FMV_OK,
	FMV_INVALID_FILE,
	FMV_ERROR
};

/* structure holds pointers to y, u, v channels */
// A picture as three planes: the pointers, and each plane's width, height and pitch.
typedef struct _OggPlayYUVChannels 
{
	unsigned char * ptry;
	unsigned char * ptru;
	unsigned char * ptrv;
	int				y_width;
	int				y_height;
	int				y_pitch;
	int				uv_width;
	int				uv_height;
	int				uv_pitch;
} OggPlayYUVChannels;

/* structure holds pointers to y, u, v channels */
// A picture as bytes of colour: the pointer, its width, height and pitch.
typedef struct _OggPlayRGBChannels 
{
	unsigned char * ptro;
	int				rgb_width;
	int				rgb_height;
	int				rgb_pitch;
} OggPlayRGBChannels;

// Turns a picture of three planes into bytes of colour, two pixels along a row at a time, each colour held to 0 to 255.
void oggplay_yuv2rgb(OggPlayYUVChannels * yuv, OggPlayRGBChannels * rgb);




// How big a film's ring of sound has to be. One thread puts a frame's sound in, and has to wait until there's room for it. Another takes it out to play, and has to wait until there's
// a whole stream buffer in there. If the ring holds less than one of each, there are times when neither can go on, and the film freezes with both waiting. It's usually three frames' worth,
// which is plenty for the game's own films, but a crafted film can say its frames have hardly any sound. The largest sizes the decoders accept are well short of overflowing a uint32_t.
inline uint32_t FmvPlayback_RingSize(uint32_t frameSoundSize, uint32_t streamBufferSize, uint32_t usualFramesOfSound)
{
	uint32_t const usual = frameSoundSize * usualFramesOfSound;
	uint32_t const least = frameSoundSize + streamBufferSize;
	return (usual < least) ? least : usual;
}

// THE FILM'S OWN CLOCK: when a frame is due, in milliseconds from the film's first frame, at its frame rate. Each frame carries its own time
// of sound (a 15-frames-a-second film's frame, 66.67 ms of it), and the sound plays at its own rate, so the frames have to come at exactly
// that rate on average, or the sound already decoded ahead of what's playing (about a second, at the start) is used up, and the sound runs
// dry while the picture goes on. Before, each frame waited 1000 / (whole frames a second) ms less the time it took to decode, from when it
// started: 66 ms for 66.67 ms of sound, and every wait a little longer than asked for (2026-11-30: a film's sound died at about
// 2:20 in AvPx, its picture on). Waiting until each frame's own time on this clock instead means a late frame is made up on the next one.
// A frame rate below 1 (or not a number) is played at 1 frame a second, as the decoding thread does.
inline uint64_t FmvPlayback_FrameDueMs(uint32_t frame, float frameRate)
{
	double const rate = (frameRate >= 1.0f) ? (double)frameRate : 1.0;

	return (uint64_t)((double)frame * 1000.0 / rate);
}

#endif
