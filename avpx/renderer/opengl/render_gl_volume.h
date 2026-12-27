// render_gl_volume.h: the bounds of a volume (a cube of bytes, a 3D picture) the card layer will make (render_gl_card.h, RenderGLCard::Volume). Written 2026-12-15 for the AvP port.
// On its own, with nothing to include, so that a test can try the rule with no card (Tao 3: what comes in is held to its bounds before a byte is made).
#pragma once

#include <stddef.h>
#include <stdint.h>

// The bounds of a volume, held before a byte of it is made
namespace RenderGLCard
{
	// The most texels each way, and the least: a volume is one of ours (the star globe's noise is 32 each way), never a size from outside
	size_t const kMostVolumeTexels = 64;
	// The least texels each way a volume has
	size_t const kLeastVolumeTexels = 4;

	// Whether a cube of this many texels each way, with this many bytes, is one the card layer takes: between the least and the most, a multiple of four (so a row is a whole number of the card's
	// four-byte steps and no setting of the card's is changed), and the bytes exactly the texels cubed (one byte a texel)
	inline bool VolumeSizeIsRight(uint32_t texels, size_t byteCount)
	{
		if (texels < kLeastVolumeTexels || texels > kMostVolumeTexels || texels % 4 != 0)
		{
			return false;
		}

		return byteCount == (size_t)texels * (size_t)texels * (size_t)texels;
	}
}
