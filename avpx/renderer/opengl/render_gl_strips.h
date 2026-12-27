// render_gl_strips.h: where the OpenGL renderer puts each strip it draws from memory (R_DrawStripFromMemory: the tall font's letters, the film's
// picture, the screen passes' and the shadows' squares) in THE STRIPS' STREAM, its one store on the card for them. Written 2026-12-15 for the AvP
// port (the OpenGL build; render_gl.cpp is the file that uses it).
//
// THE STRIPS' STREAM. The store is made once and cut into parts, one a frame in turn (as many as the frames the card may be behind). A frame's
// strips are written one after the other in its part, each where no draw reads, so they are written without a wait; each is drawn from where it
// lies (glDrawArrays' first corner), so the store is never made again inside a frame. A part is written without a wait only when the frame that
// last used it is finished (render_gl.cpp asks the frame's fence); else, and when a part fills, the frame's strips are written the waited-for way.
//
// WHY THEY ARE HERE. The places are plain arithmetic on numbers that come from the game's callers (a strip's size and stride), and a place outside
// the store would make the card write or read past its end (Tao 1). So the arithmetic has no OpenGL in it, and each part of it is tried with
// numbers a program should never be given (tests/render_gl_strips_test.cpp).

#ifndef RENDER_GL_STRIPS_H
#define RENDER_GL_STRIPS_H

#include <stdint.h>

// Where the next strip goes: the frame it is for, and how far into that frame's part the strips have come
struct RenderGLStripStream
{
	uint64_t frame = 0;   // the frame the place is for (0: none yet)
	uint64_t used = 0;    // the bytes of that frame's part used so far, from the part's start
	bool waits = false;   // this frame's strips are written the waited-for way (its part wasn't free, the part filled, or a write failed)
};

// The most parts and the biggest part the arithmetic takes: far past what the renderer asks (3 parts of 2 MB), and small enough that no sum below
// can wrap
uint32_t const kRenderGLStripMostParts = 64;
// The biggest part, in bytes, the strips' sums take
uint64_t const kRenderGLStripBiggestPart = (uint64_t)1 << 40;

// The part a frame writes its strips in: each frame the next one, round and round
inline uint32_t RenderGLStrips_Part(uint64_t frame, uint32_t parts)
{
	return parts == 0 ? 0 : (uint32_t)(frame % parts);
}

// A frame's first strip: the frame's part is used from its start. partFree says whether the frame that last used the part is finished; when it
// isn't, all of this frame's strips are written the waited-for way.
inline void RenderGLStrips_StartFrame(RenderGLStripStream &stream, uint64_t frame, bool partFree)
{
	stream.frame = frame;
	stream.used = 0;
	stream.waits = !partFree;
}

// The place, from the store's start, for a strip of `bytes` bytes, `stride` bytes a corner, in frame `frame`'s part of a store of `parts` parts of
// `partBytes` bytes. The place is a whole number of corners from the store's start, so glDrawArrays can be told its first corner, and that corner's
// number fits glDrawArrays' first (a GLint). It is after the frame's last strip; when the part has no room left for it, it is at the part's start,
// and the frame's strips are written the waited-for way from then on. False, with nothing changed, when the strip can't be put in the part at all:
// no parts or too many, a part too big, no stride, no bytes or not a whole number of corners, more bytes than a part, or a frame not started
// (RenderGLStrips_StartFrame).
inline bool RenderGLStrips_Place(RenderGLStripStream &stream, uint64_t frame, uint32_t parts, uint64_t partBytes, uint64_t bytes, uint32_t stride, uint64_t &place)
{
	if (parts == 0 || parts > kRenderGLStripMostParts || partBytes == 0 || partBytes > kRenderGLStripBiggestPart || stride == 0 || bytes == 0 ||
		bytes % stride != 0 || bytes > partBytes || stream.frame != frame || stream.used > partBytes)
	{
		return false;
	}

	// with at most 64 parts of at most 2^40 bytes, every sum here is below 2^47: none can wrap
	uint64_t const start = (uint64_t)RenderGLStrips_Part(frame, parts) * partBytes;
	uint64_t const end = start + partBytes;
	uint64_t at = start + stream.used;
	bool waits = stream.waits;

	at += (stride - at % stride) % stride;   // up to a whole number of corners

	if (at > end || bytes > end - at)
	{
		// the part is full: back at its start, where this frame's earlier strips are, so written the waited-for way
		at = start + (stride - start % stride) % stride;
		waits = true;

		if (at > end || bytes > end - at)
		{
			return false;
		}
	}

	if (at / stride > (uint64_t)INT32_MAX)
	{
		return false;
	}

	place = at;
	stream.used = at + bytes - start;
	stream.waits = waits;
	return true;
}

#endif
